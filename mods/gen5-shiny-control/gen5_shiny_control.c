/*
 * Gen 5 Shiny Control for Eidos.
 *
 * Both hooks operate at Pokemon creation time. The mod never hooks the
 * shiny-query function, so changing the setting cannot retroactively change
 * an existing Pokemon.
 *
 * CreatePersonalRnd handles normal personality generation. CreateEx also
 * handles scripted creation paths which supply a prebuilt personality
 * directly, including obtainable static/gift/event Pokemon.
 */
#include <stddef.h>
#include "mod_api.h"
#include "mod_state.h"
#include "gen5_shiny_logic.h"
#ifndef EIDOS_GEN5_BUILTIN
#include <windows.h>
#else
#include "mod_slot.h"
#include "mod_menu.h"
#define eidos_mod_start gen5_builtin_start
#define eidos_mod_stop gen5_builtin_stop
/* The built-in runs inside the game address space, including wasm32. */
static const char *gen5_builtin_root;
static const char *gen5_builtin_ns;
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ARM9_REGION 0xFFFFFFFFu
#define CREATE_MON 0x020173F0u
#define CREATE_MON_EX 0x02017430u
#define SETUP_PARTY_PARAM_EX 0x02017588u
#define GET_PARTY_VALUE 0x02017E1Cu
#define SET_PARTY_VALUE 0x02017E40u
#define CREATE_PERSONAL_RND 0x020186C8u
#define PARTY_ADD 0x0201A98Cu
#define TRAINER_BUILD_PARTY 0x0202A4B4u

/* TR_TOOL_BuildParty constructs NPC teams using the same constructors as
 * obtainable Pokemon. Suppress custom odds for its entire call tree. */
static unsigned int g_trainer_party_depth;

typedef void *(*SlotOriginalFn)(unsigned int region, unsigned int addr);
typedef u32 (*CreatePersonalRndFn)(u32 ot_id, int species, u16 form,
                                   int ratio_mode, int shiny_wanted,
                                   int shiny_mode);
typedef void *(*CreateMonFn)(u16 species, u16 level, u64 ot_id, u16 heap_id);
typedef void *(*CreateMonExFn)(u16 species, u16 level, u64 ot_id,
                               u32 ivs, u64 personality, u16 heap_id);
typedef void (*SetupPartyParamExFn)(void *mon, u16 species, u16 level,
                                    u64 ot_id, u32 ivs, u64 personality);
typedef u32 (*GetPartyValueFn)(void *mon, u32 field, u32 arg);
typedef void (*SetPartyValueFn)(void *mon, u32 field, u32 value);
typedef u32 (*PartyAddFn)(void *party, const void *mon);

static void *g_processed_mons[16];
static unsigned int g_processed_next;

static void remember_processed(void *mon)
{
    if (mon == NULL) return;
    g_processed_mons[g_processed_next++ % 16u] = mon;
}

static int consume_processed(void *mon)
{
    unsigned int i;
    for (i = 0; i < 16u; ++i) {
        if (g_processed_mons[i] == mon && mon != NULL) {
            g_processed_mons[i] = NULL;
            return 1;
        }
    }
    return 0;
}

/* A small diagnostic trace makes it possible to tell whether the generator
 * and final party-insertion fallback actually see a starter. */
static u32 odds_denominator(void);

static void trace_starter(const char *stage, u32 species, u32 ot_id,
                          u32 pid, int mode, int changed)
{
#ifdef EIDOS_GEN5_BUILTIN
    loader_diag(gen5_builtin_root, "gen5 %s species=%lu ot=%08lx pid=%08lx shiny=%d mode=%d changed=%d odds=1/%lu",
                stage, (unsigned long)species, (unsigned long)ot_id,
                (unsigned long)pid, gen5_logic_is_shiny(ot_id, pid),
                mode, changed, (unsigned long)odds_denominator());
#else
    char line[512];
    char path[MAX_PATH];
    DWORD n;
    FILE *fp = NULL;

    /* First try a log beside the installed DLL. This makes the diagnostic
     * discoverable even when Windows redirects TEMP/APPDATA or the game is
     * launched from a protected directory. */
    {
        HMODULE module = NULL;
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                               GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               (LPCSTR)trace_starter, &module) &&
            GetModuleFileNameA(module, path, MAX_PATH) != 0) {
            char *slash1 = strrchr(path, '\\');
            char *slash2 = strrchr(path, '/');
            char *slash = slash1;
            if (slash2 != NULL && (slash == NULL || slash2 > slash)) slash = slash2;
            if (slash != NULL && (size_t)(slash - path) + 40u < sizeof(path)) {
                strcpy(slash + 1, "eidos-gen5-shiny-control.log");
                fp = fopen(path, "a");
            }
        }
    }

    /* Send the same record to the debugger and to disk. TEMP and APPDATA
     * remain fallbacks if the mod directory is not writable. */
    snprintf(line, sizeof(line),
             "Eidos Gen5 Shiny Control: %s species=%lu ot=%08lx pid=%08lx shiny=%d mode=%d changed=%d odds=1/%lu\n",
             stage, (unsigned long)species, (unsigned long)ot_id,
             (unsigned long)pid, gen5_logic_is_shiny(ot_id, pid),
             mode, changed, (unsigned long)odds_denominator());
    OutputDebugStringA(line);

    n = 0;
    if (fp == NULL) {
        n = GetTempPathA(MAX_PATH, path);
        if (n != 0 && n < MAX_PATH &&
            lstrlenA(path) + 40 < MAX_PATH) {
            lstrcatA(path, "eidos-gen5-shiny-control.log");
            fp = fopen(path, "a");
        }
    }
    if (fp == NULL) {
        const char *appdata = getenv("APPDATA");
        if (appdata != NULL &&
            snprintf(path, sizeof(path), "%s\\eidos-gen5-shiny-control.log",
                     appdata) < (int)sizeof(path)) {
            fp = fopen(path, "a");
        }
    }
    if (fp != NULL) {
        fputs(line, fp);
        fflush(fp);
        fclose(fp);
    }
#endif
}

static const BwModServices *g_services;

/* Raw overrides execute outside loader_enter_mod(), so host rand_next()
 * would draw from a different namespace than rand_seed() at startup.
 * Keep our own state across mod stop/start and soft resets instead. */
static uint64_t g_shiny_rng;
static int g_shiny_rng_seeded;
static uint64_t g_shiny_roll_count;

static void seed_shiny_rng(void)
{
    uint64_t ticks = 0, utc = 0;
    if (g_shiny_rng_seeded) return;
    if (g_services != NULL && g_services->ticks_ms != NULL)
        ticks = (uint64_t)g_services->ticks_ms();
    if (g_services != NULL && g_services->time_utc != NULL)
        utc = (uint64_t)g_services->time_utc();
#ifndef EIDOS_GEN5_BUILTIN
    ticks ^= (uint64_t)GetTickCount64();
#endif
    g_shiny_rng = (utc * UINT64_C(0x9e3779b97f4a7c15)) ^ ticks
                  ^ UINT64_C(0xd1b54a32d192ed03);
    g_shiny_rng_seeded = 1;
#ifdef EIDOS_GEN5_BUILTIN
    loader_diag(gen5_builtin_root, "gen5 rng-seeded utc=%llu ticks=%llu seed=%016llx",
                (unsigned long long)utc, (unsigned long long)ticks,
                (unsigned long long)g_shiny_rng);
#endif
}

static u32 shiny_random_next(void)
{
    seed_shiny_rng();
    return gen5_logic_random_next(&g_shiny_rng);
}

/* A generated personality is often passed straight into CreateEx. Remember
 * it so the second hook does not apply the odds a second time. */
static int g_pending_valid;
static u32 g_pending_ot;
static u32 g_pending_personality;
static int g_pending_species;
static void *g_last_setup_mon;
static int g_last_setup_valid;

static SlotOriginalFn slot_original(void)
{
#ifdef EIDOS_GEN5_BUILTIN
    return bw_mod_slot_original;
#else
    HMODULE host = GetModuleHandleW(NULL);
    return host != NULL
        ? (SlotOriginalFn)(void *)GetProcAddress(host, "bw_mod_slot_original")
        : NULL;
#endif
}

void gen5_build_trainer_party(u32 trainer_id, void *party, u16 heap_id)
{
    typedef void (*BuildTrainerPartyFn)(u32, void *, u16);
    SlotOriginalFn get_original = slot_original();
    BuildTrainerPartyFn original = get_original != NULL
        ? (BuildTrainerPartyFn)get_original(ARM9_REGION, TRAINER_BUILD_PARTY) : NULL;
    if (original == NULL) return;
    ++g_trainer_party_depth;
    original(trainer_id, party, heap_id);
    --g_trainer_party_depth;
}

static u32 odds_denominator(void)
{
#ifdef EIDOS_GEN5_BUILTIN
    char saved_ns[128];
    int choice;
    snprintf(saved_ns, sizeof(saved_ns), "%s", bw_mod_menu_namespace());
    bw_mod_menu_set_namespace(gen5_builtin_ns);
    choice = bw_mod_menu_setting_get("shiny.odds");
    bw_mod_menu_set_namespace(saved_ns);
#else
    int choice = (g_services != NULL && g_services->setting_get != NULL)
        ? g_services->setting_get("shiny.odds") : 0;
#endif
    return gen5_logic_odds_denominator(choice);
}

static int roll_shiny(void)
{
    u32 denominator = odds_denominator();
    u32 draw = shiny_random_next();
    int shiny = (draw % denominator) == 0u;
    ++g_shiny_roll_count;
#ifdef EIDOS_GEN5_BUILTIN
    loader_diag(gen5_builtin_root, "gen5 shiny-roll n=%llu draw=%08lx odds=1/%lu result=%d",
                (unsigned long long)g_shiny_roll_count, (unsigned long)draw,
                (unsigned long)denominator, shiny);
#endif
    return shiny;
}


static void remember_generated(u32 ot_id, int species, u32 personality)
{
    g_pending_ot = ot_id;
    g_pending_species = species;
    g_pending_personality = personality;
    g_pending_valid = 1;
}

static int consume_generated(u32 ot_id, int species, u32 personality)
{
    int match = g_pending_valid && g_pending_ot == ot_id &&
                g_pending_species == species &&
                g_pending_personality == personality;
    g_pending_valid = 0;
    return match;
}

u32 gen5_create_personal_rnd(u32 ot_id, int species, u16 form,
                             int ratio_mode, int shiny_wanted,
                             int shiny_mode)
{
    SlotOriginalFn get_original = slot_original();
    CreatePersonalRndFn original = get_original != NULL
        ? (CreatePersonalRndFn)get_original(ARM9_REGION, CREATE_PERSONAL_RND)
        : NULL;
    int effective_mode = shiny_mode;
    u32 personality;

    if (original == NULL) return 0;
    if (g_trainer_party_depth != 0)
        return original(ot_id, species, form, ratio_mode, shiny_wanted, shiny_mode);
    g_pending_valid = 0;

    if (gen5_logic_is_overridable_species(species))
        trace_starter("personal-call", (u32)species, ot_id, 0, shiny_mode, 0);

    /* Preserve explicit force-shiny requests from the game. */
    if (shiny_mode == 1) {
        personality = original(ot_id, species, form, ratio_mode,
                               shiny_wanted, 1);
        remember_generated(ot_id, species, personality);
        return personality;
    }

    /* For ordinary rolls, and for explicitly locked-but-obtainable species,
     * ask the game's generator for an unconstrained PID (mode 2), then apply
     * the configured shiny result ourselves. Do not rely on the game's
     * mode-1 force-shiny branch: its extra shinyWanted/bit-16 handling is
     * unrelated to the actual shiny XOR and has caused ambiguous results in
     * scripted creation paths. If RNG services are unavailable, retain the
     * original mode so a vanilla non-shiny lock is never silently removed. */
    if (shiny_mode == 2 ||
        (shiny_mode == 0 && gen5_logic_is_overridable_species(species))) {
        int shiny = roll_shiny();
        if (shiny >= 0) {
            personality = original(ot_id, species, form, ratio_mode,
                                   shiny_wanted, 2);
            personality = gen5_logic_set_shiny(ot_id, personality, shiny);
            remember_generated(ot_id, species, personality);
            return personality;
        }
    }

    personality = original(ot_id, species, form, ratio_mode,
                           shiny_wanted, effective_mode);
    remember_generated(ot_id, species, personality);
    return personality;
}



/* POKE_TOOL_CreateEx calls SetupPartyParamEx directly inside the game
 * executable. That internal call does not pass through the exported hook
 * above. Wrap CreateEx itself so scripted starters and fixed-PID gifts cannot
 * bypass the creation-time shiny policy. Verified ARM9 entry: 0x02017430. */
void *gen5_create_mon_ex(u16 species, u16 level, u64 ot_id, u32 ivs,
                         u64 personality, u16 heap_id)
{
    SlotOriginalFn get_original = slot_original();
    CreateMonExFn original = get_original != NULL
        ? (CreateMonExFn)get_original(ARM9_REGION, CREATE_MON_EX) : NULL;
    const u64 random_personality = 0xFFFFFFFF00000000ull;
    const u64 random_nonshiny_ot = 0xFFFFFFFF00000000ull;
    int locked = gen5_logic_is_overridable_species((int)species);
    u32 trainer_id = (u32)ot_id;
    u32 pid = (u32)personality;

    if (locked)
        trace_starter("create-ex-enter", species, trainer_id, pid, 0, 0);
    if (original == NULL) {
        if (locked)
            trace_starter("create-ex-no-original", species, trainer_id, pid, 0, 0);
        return NULL;
    }

    if (g_trainer_party_depth != 0)
        return original(species, level, ot_id, ivs, personality, heap_id);

    if (personality == random_personality) {
        /* The game's special OT sentinel forces non-shiny generation.
         * Replace it only for an explicitly allowlisted obtainable lock. */
        if (ot_id == random_nonshiny_ot) {
            if (!locked) {
                return original(species, level, ot_id, ivs, personality, heap_id);
            }
            trainer_id = shiny_random_next();
            ot_id = trainer_id;
        }
        pid = gen5_create_personal_rnd(trainer_id, (int)species, 0, 2, 0, 2);
        (void)consume_generated(trainer_id, (int)species, pid);
        personality = (u64)pid;
    } else if (ot_id == random_nonshiny_ot && locked) {
        int shiny = roll_shiny();
        if (shiny > 0) {
            trainer_id = shiny_random_next();
            ot_id = trainer_id;
            pid = gen5_logic_set_shiny(trainer_id, pid, 1);
            personality = (u64)pid;
        } else {
            trainer_id = gen5_logic_find_nonshiny_ot_id(pid);
            ot_id = trainer_id;
        }
    } else if (ot_id != random_nonshiny_ot) {
        trainer_id = (u32)ot_id;
        if (!consume_generated(trainer_id, (int)species, pid) &&
            !gen5_logic_is_shiny(trainer_id, pid)) {
            int shiny = roll_shiny();
            if (shiny > 0) {
                pid = gen5_logic_set_shiny(trainer_id, pid, 1);
                personality = (u64)pid;
            }
        }
    }

    {
        void *mon = original(species, level, ot_id, ivs, personality, heap_id);
        remember_processed(mon);
        if (locked)
            trace_starter("create-ex", species, trainer_id, pid, 2, 0);
        return mon;
    }
}

/* POKE_TOOL_Create uses SetupPartyParam's random-personality sentinel rather
 * than CreatePersonalRnd. Read and update the just-created record through the
 * game's accessors so this common constructor gets the same odds. */
void *gen5_create_mon(u16 species, u16 level, u64 ot_id, u16 heap_id)
{
    SlotOriginalFn get_original = slot_original();
    CreateMonFn original = get_original != NULL
        ? (CreateMonFn)get_original(ARM9_REGION, CREATE_MON) : NULL;
    GetPartyValueFn get_value = get_original != NULL
        ? (GetPartyValueFn)get_original(ARM9_REGION, GET_PARTY_VALUE) : NULL;
    SetPartyValueFn set_value = get_original != NULL
        ? (SetPartyValueFn)get_original(ARM9_REGION, SET_PARTY_VALUE) : NULL;
    void *mon;
    u32 trainer_id;
    u32 pid;

    if (gen5_logic_is_overridable_species((int)species))
        trace_starter("create-enter", species, (u32)ot_id, 0, 0, 0);
    if (original == NULL) {
        if (gen5_logic_is_overridable_species((int)species))
            trace_starter("create-no-original", species, (u32)ot_id, 0, 0, 0);
        return NULL;
    }
    if (g_trainer_party_depth != 0)
        return original(species, level, ot_id, heap_id);
    g_last_setup_valid = 0;
    mon = original(species, level, ot_id, heap_id);
    if (mon == NULL || get_value == NULL || set_value == NULL) {
        return mon;
    }

    if (g_last_setup_valid && g_last_setup_mon == mon) {
        g_last_setup_valid = 0;
        remember_processed(mon);
        return mon;
    }
    g_last_setup_valid = 0;

    /* The all-ones-high OT sentinel is the game's explicit non-shiny path.
     * Only lift that path for the known BW lock species; ordinary constructors
     * still receive the configurable odds. */
    if (ot_id == 0xFFFFFFFF00000000ull &&
        !gen5_logic_is_overridable_species((int)species)) {
        return mon;
    }

    trainer_id = get_value(mon, BW_MON_FIELD_OT_ID, 0);
    pid = get_value(mon, BW_MON_FIELD_PERSONALITY, 0);
    {
        int shiny = roll_shiny();
        if (shiny > 0 || (shiny == 0 && gen5_logic_is_shiny(trainer_id, pid))) {
            set_value(mon, BW_MON_FIELD_PERSONALITY,
                      gen5_logic_set_shiny(trainer_id, pid, shiny));
        }
    }
    remember_processed(mon);
    if (gen5_logic_is_overridable_species((int)species)) {
        u32 final_ot = get_value(mon, BW_MON_FIELD_OT_ID, 0);
        u32 final_pid = get_value(mon, BW_MON_FIELD_PERSONALITY, 0);
        trace_starter("create", species, final_ot, final_pid, 2, 0);
    }
    return mon;
}

/* Central party-record setup hook. This catches fixed-personality script
 * gifts and the daycare egg path: SODATEYA_SetupEggMon supplies its final
 * personality here after the game's Masuda-method rerolls. */
void gen5_setup_party_param_ex(void *mon, u16 species, u16 level,
                               u64 ot_id, u32 ivs, u64 personality)
{
    SlotOriginalFn get_original = slot_original();
    SetupPartyParamExFn original = get_original != NULL
        ? (SetupPartyParamExFn)get_original(ARM9_REGION, SETUP_PARTY_PARAM_EX)
        : NULL;
    u32 trainer_id = (u32)ot_id;
    u32 pid = (u32)personality;
    const u64 random_personality = 0xFFFFFFFF00000000ull;
    const u64 random_nonshiny_ot = 0xFFFFFFFF00000000ull;
    int locked = gen5_logic_is_overridable_species((int)species);

    if (original == NULL) {
        return;
    }

    if (g_trainer_party_depth != 0) {
        trace_starter("trainer-setup-vanilla", species, trainer_id, pid, 0, 0);
        original(mon, species, level, ot_id, ivs, personality);
        return;
    }

    /* A normal personality sentinel is handled here when the OT id is
     * already known. For a locked species, replace the game's special
     * non-shiny OT sentinel with a random OT id so the lock can be lifted. */
    if (personality == random_personality) {
        if (ot_id == random_nonshiny_ot) {
            if (!locked) {
                original(mon, species, level, ot_id, ivs, personality);
                g_last_setup_mon = mon;
                g_last_setup_valid = 1;
                remember_processed(mon);
                return;
            }
            trainer_id = shiny_random_next();
            ot_id = trainer_id;
        }
        pid = gen5_create_personal_rnd(trainer_id, (int)species, 0, 2, 0, 2);
        (void)consume_generated(trainer_id, (int)species, pid);
        personality = (u64)pid;
    } else if (ot_id == random_nonshiny_ot && locked) {
        /* This is the game's explicit shiny-lock route: keep the fixed PID
         * when the selected roll fails, but replace the synthetic OT id with
         * a random one when it succeeds. */
        int shiny = roll_shiny();
        if (shiny > 0) {
            trainer_id = shiny_random_next();
            ot_id = trainer_id;
            /* Keep the personality's lower half (gender and other traits
             * derived from it) and change only the shiny key in its upper
             * half, just as the game's force-shiny path does. */
            pid = gen5_logic_set_shiny(trainer_id, pid, 1);
            personality = (u64)pid;
        } else {
            trainer_id = gen5_logic_find_nonshiny_ot_id(pid);
            ot_id = trainer_id;
        }
    } else if (ot_id != random_nonshiny_ot) {
        trainer_id = (u32)ot_id;

        /* CreatePersonalRnd already applied the selected odds (and explicit
         * force-shiny requests must stay shiny). Other supplied, non-shiny
         * personalities get one creation-time chance; a failed roll leaves
         * their original PID, nature and other PID-derived traits intact. */
        if (!consume_generated(trainer_id, (int)species, pid) &&
            !gen5_logic_is_shiny(trainer_id, pid)) {
            int shiny = roll_shiny();
            if (shiny > 0) {
                /* This is a supplied personality, not a fresh encounter
                 * roll. Preserve its lower half instead of generating a
                 * replacement PID with a potentially different gender. */
                pid = gen5_logic_set_shiny(trainer_id, pid, 1);
                personality = (u64)pid;
            }
        }
    }

    g_last_setup_mon = mon;
    g_last_setup_valid = 1;
    original(mon, species, level, ot_id, ivs, personality);
    remember_processed(mon);
    if (locked)
        trace_starter("setup", species, trainer_id, pid, 2, 0);
}

/* Last-chance creation seam: every Pokemon entering the player's party passes
 * POKEPARTY_Add. This is deliberately restricted to the documented BW
 * obtainable shiny-lock allowlist, so unrelated fixed encounters keep their
 * vanilla behavior. Earlier creation hooks mark records they already handled. */
u32 gen5_party_add(void *party, const void *member)
{
    SlotOriginalFn get_original = slot_original();
    PartyAddFn original = get_original != NULL
        ? (PartyAddFn)get_original(ARM9_REGION, PARTY_ADD) : NULL;
    GetPartyValueFn get_value = get_original != NULL
        ? (GetPartyValueFn)get_original(ARM9_REGION, GET_PARTY_VALUE) : NULL;
    SetPartyValueFn set_value = get_original != NULL
        ? (SetPartyValueFn)get_original(ARM9_REGION, SET_PARTY_VALUE) : NULL;
    u32 species, ot_id, pid;
    int shiny;

    if (original == NULL) return 0;
    if (g_trainer_party_depth != 0) return original(party, member);
    if (member != NULL && !consume_processed((void *)member) &&
        get_value != NULL && set_value != NULL) {
        species = get_value((void *)member, BW_MON_FIELD_SPECIES, 0);
        if (gen5_logic_is_overridable_species((int)species)) {
            ot_id = get_value((void *)member, BW_MON_FIELD_OT_ID, 0);
            pid = get_value((void *)member, BW_MON_FIELD_PERSONALITY, 0);
            if (gen5_logic_is_shiny(ot_id, pid)) {
                shiny = 1;
            } else {
                shiny = roll_shiny();
                if (shiny > 0) {
                    pid = gen5_logic_set_shiny(ot_id, pid, 1);
                    set_value((void *)member, BW_MON_FIELD_PERSONALITY, pid);
                }
            }
            trace_starter("party-add-fallback", species, ot_id, pid, 2, shiny > 0);
        }
    }
    return original(party, member);
}

int eidos_mod_start(const BwModHost *host, void **mod_state)
{
    /* This record is deliberately before every validation branch.  If it is
     * absent, the loader never reached this DLL's entry point (or disk
     * logging itself failed); if rejected, the host fields identify why. */
    trace_starter("mod-start-enter", host != NULL ? host->api : 0u,
                  host != NULL && host->services != NULL ? 1u : 0u, 0, 0, 0);
    if (host == NULL || host->api < 7 || host->services == NULL) {
        trace_starter("mod-start-rejected", host != NULL ? host->api : 0u,
                      host != NULL && host->services != NULL ? 1u : 0u,
                      0, 0, 0);
        return 1;
    }
    g_services = host->services;
    g_pending_valid = 0;
    g_last_setup_valid = 0;
    g_last_setup_mon = NULL;
    memset(g_processed_mons, 0, sizeof(g_processed_mons));
    g_processed_next = 0;
    g_trainer_party_depth = 0;

    /* Always create a startup record. Previously the log was written only
     * when an allowlisted Pokemon reached a hook, so an absent file could not
     * distinguish "mod never loaded" from "starter hook never ran". */
    trace_starter("mod-start", 0, 0, 0, 0, 0);

    seed_shiny_rng();
    if (mod_state != NULL) {
        *mod_state = NULL;
    }
    return 0;
}

void eidos_mod_stop(void *mod_state)
{
    (void)mod_state;
    g_services = NULL;
    g_pending_valid = 0;
    g_last_setup_valid = 0;
    g_last_setup_mon = NULL;
    memset(g_processed_mons, 0, sizeof(g_processed_mons));
    g_processed_next = 0;
    g_trainer_party_depth = 0;
}

#ifdef EIDOS_GEN5_BUILTIN
#undef eidos_mod_start
#undef eidos_mod_stop
#endif
