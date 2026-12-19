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
#include <windows.h>

#define ARM9_REGION 0xFFFFFFFFu
#define CREATE_MON 0x020173F0u
#define SETUP_PARTY_PARAM_EX 0x02017588u
#define GET_PARTY_VALUE 0x02017E1Cu
#define SET_PARTY_VALUE 0x02017E40u
#define CREATE_PERSONAL_RND 0x020186C8u

typedef void *(*SlotOriginalFn)(unsigned int region, unsigned int addr);
typedef u32 (*CreatePersonalRndFn)(u32 ot_id, int species, u16 form,
                                   int ratio_mode, int shiny_wanted,
                                   int shiny_mode);
typedef void *(*CreateMonFn)(u16 species, u16 level, u64 ot_id, u16 heap_id);
typedef void (*SetupPartyParamExFn)(void *mon, u16 species, u16 level,
                                    u64 ot_id, u32 ivs, u64 personality);
typedef u32 (*GetPartyValueFn)(void *mon, u32 field, u32 arg);
typedef void (*SetPartyValueFn)(void *mon, u32 field, u32 value);

static const BwModServices *g_services;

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
    HMODULE host = GetModuleHandleW(NULL);
    return host != NULL
        ? (SlotOriginalFn)(void *)GetProcAddress(host, "bw_mod_slot_original")
        : NULL;
}

static u32 odds_denominator(void)
{
    static const u32 denominators[] = {
        8192u, 4096u, 2048u, 1024u, 512u, 256u,
        128u, 64u, 32u, 16u, 8u, 1u
    };
    int choice = (g_services != NULL && g_services->setting_get != NULL)
        ? g_services->setting_get("shiny.odds") : 0;

    if (choice < 0 || choice >= (int)(sizeof(denominators) / sizeof(denominators[0]))) {
        choice = 0;
    }
    return denominators[choice];
}

/* These are the six species with shiny-locked obtainable encounters in
 * Black/White. The lock-specific override is limited to this allowlist;
 * configurable odds still apply to other newly generated Pokemon. */
static int is_black_white_shiny_locked_species(int species)
{
    switch (species) {
    case 494: /* Victini */
    case 643: /* Reshiram */
    case 644: /* Zekrom */
    case 647: /* Keldeo */
    case 648: /* Meloetta */
    case 649: /* Genesect */
        return 1;
    default:
        return 0;
    }
}

static int roll_shiny(void)
{
    u32 denominator = odds_denominator();
    if (denominator <= 1u) {
        return 1;
    }
    if (g_services == NULL || g_services->rand_next == NULL) {
        return -1;
    }
    /* Every supported denominator is a power of two, so modulo is unbiased. */
    return (g_services->rand_next() % denominator) == 0u;
}

static int is_shiny(u32 ot_id, u32 personality)
{
    u32 key = (ot_id >> 16) ^ (ot_id & 0xFFFFu);
    u32 value = key ^ (personality >> 16) ^ (personality & 0xFFFFu);
    return value < 8u;
}

/* Change only the PID bits needed for shininess. Preserve bit 16 of the
 * full PID (the upper half's bit 0), which the game also uses for the
 * ability slot, along with the low half (nature/gender). */
static u32 set_shiny_state(u32 ot_id, u32 personality, int shiny)
{
    u32 low = personality & 0xFFFFu;
    u32 high = personality >> 16;
    u32 key = (ot_id >> 16) ^ (ot_id & 0xFFFFu);
    u32 current_xor = key ^ low ^ high;
    u32 target_xor = shiny
        ? (current_xor & 1u)
        : (8u | (current_xor & 1u));
    high = low ^ key ^ target_xor;
    return low | (high << 16);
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

    g_pending_valid = 0;
    if (original == NULL) {
        return 0;
    }

    /* Preserve explicit force-shiny requests from the game. */
    if (shiny_mode == 1) {
        personality = original(ot_id, species, form, ratio_mode,
                               shiny_wanted, 1);
        remember_generated(ot_id, species, personality);
        return personality;
    }

    /* Apply selected odds to ordinary rolls, and lift the game's forced
     * non-shiny mode only for the six known BW shiny-locked species. */
    if (shiny_mode == 2 ||
        (shiny_mode == 0 && is_black_white_shiny_locked_species(species))) {
        {
            int shiny = roll_shiny();
            if (shiny >= 0) {
                effective_mode = shiny ? 1 : 0;
            }
        }
    }

    personality = original(ot_id, species, form, ratio_mode,
                           shiny_wanted, effective_mode);
    remember_generated(ot_id, species, personality);
    return personality;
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

    if (original == NULL) {
        return NULL;
    }
    g_last_setup_valid = 0;
    mon = original(species, level, ot_id, heap_id);
    if (mon == NULL || get_value == NULL || set_value == NULL) {
        return mon;
    }

    if (g_last_setup_valid && g_last_setup_mon == mon) {
        g_last_setup_valid = 0;
        return mon;
    }
    g_last_setup_valid = 0;

    /* The all-ones-high OT sentinel is the game's explicit non-shiny path.
     * Only lift that path for the known BW lock species; ordinary constructors
     * still receive the configurable odds. */
    if (ot_id == 0xFFFFFFFF00000000ull &&
        !is_black_white_shiny_locked_species((int)species)) {
        return mon;
    }

    trainer_id = get_value(mon, BW_MON_FIELD_OT_ID, 0);
    pid = get_value(mon, BW_MON_FIELD_PERSONALITY, 0);
    {
        int shiny = roll_shiny();
        if (shiny > 0 || (shiny == 0 && is_shiny(trainer_id, pid))) {
            set_value(mon, BW_MON_FIELD_PERSONALITY,
                      set_shiny_state(trainer_id, pid, shiny));
        }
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
    int locked = is_black_white_shiny_locked_species((int)species);

    if (original == NULL) {
        return;
    }

    /* A normal personality sentinel is handled here when the OT id is
     * already known. For a locked species, replace the game's special
     * non-shiny OT sentinel with a random OT id so the lock can be lifted. */
    if (personality == random_personality) {
        if (ot_id == random_nonshiny_ot) {
            if (!locked || g_services == NULL || g_services->rand_next == NULL) {
                original(mon, species, level, ot_id, ivs, personality);
                g_last_setup_mon = mon;
                g_last_setup_valid = 1;
                return;
            }
            trainer_id = g_services->rand_next();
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
        if (shiny > 0 && g_services != NULL && g_services->rand_next != NULL) {
            trainer_id = g_services->rand_next();
            ot_id = trainer_id;
            /* Keep the personality's lower half (gender and other traits
             * derived from it) and change only the shiny key in its upper
             * half, just as the game's force-shiny path does. */
            pid = set_shiny_state(trainer_id, pid, 1);
            personality = (u64)pid;
        } else {
            trainer_id = pid + 1u;
            while (is_shiny(trainer_id, pid)) {
                trainer_id++;
            }
            ot_id = trainer_id;
        }
    } else if (ot_id != random_nonshiny_ot) {
        trainer_id = (u32)ot_id;

        /* CreatePersonalRnd already applied the selected odds (and explicit
         * force-shiny requests must stay shiny). Other supplied, non-shiny
         * personalities get one creation-time chance; a failed roll leaves
         * their original PID, nature and other PID-derived traits intact. */
        if (!consume_generated(trainer_id, (int)species, pid) &&
            !is_shiny(trainer_id, pid)) {
            int shiny = roll_shiny();
            if (shiny > 0) {
                /* This is a supplied personality, not a fresh encounter
                 * roll. Preserve its lower half instead of generating a
                 * replacement PID with a potentially different gender. */
                pid = set_shiny_state(trainer_id, pid, 1);
                personality = (u64)pid;
            }
        }
    }

    g_last_setup_mon = mon;
    g_last_setup_valid = 1;
    original(mon, species, level, ot_id, ivs, personality);
}

int eidos_mod_start(const BwModHost *host, void **mod_state)
{
    if (host == NULL || host->api < 7 || host->services == NULL) {
        return 1;
    }
    g_services = host->services;
    g_pending_valid = 0;
    g_last_setup_valid = 0;
    g_last_setup_mon = NULL;
    if (g_services->rand_seed != NULL) {
        g_services->rand_seed((u64)GetTickCount64());
    }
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
}
