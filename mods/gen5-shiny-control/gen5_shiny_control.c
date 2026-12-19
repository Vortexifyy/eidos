/*
 * Gen 5 Shiny Control for Eidos.
 *
 * This is a creation-time hook. It never hooks the shiny-query function, so
 * changing the setting cannot retroactively change an existing Pokemon.
 *
 * Target: the pinned Black/White ARM9 POKE_TOOL_CreatePersonalRnd at
 * 0x020186C8. Its final argument is:
 *   0 = force non-shiny, 1 = force shiny, 2 = game's normal roll.
 */
#include <stddef.h>
#include "mod_api.h"
#include "mod_state.h"
#include <windows.h>

#define ARM9_REGION 0xFFFFFFFFu
#define CREATE_PERSONAL_RND 0x020186C8u

typedef void *(*SlotOriginalFn)(unsigned int region, unsigned int addr);
typedef u32 (*CreatePersonalRndFn)(u32 ot_id, int species, int form,
                                   int gender_mode, int gender_ratio,
                                   int shiny_mode);

static const BwModServices *g_services;

/* Raw-hook helpers are exported by the Eidos host. Resolve them at runtime
 * so the mod DLL does not need a link-time import library for the EXE. */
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

/* Gen V Black/White's documented shiny-locked encounter species.
 * The hook only lifts the game's forced-non-shiny mode for this allowlist;
 * all other explicit non-shiny requests remain untouched. */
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
        return 0; /* fail closed to the game's non-shiny path */
    }
    return (g_services->rand_next() % denominator) == 0u;
}

u32 gen5_create_personal_rnd(u32 ot_id, int species, int form,
                             int gender_mode, int gender_ratio,
                             int shiny_mode)
{
    SlotOriginalFn get_original = slot_original();
    CreatePersonalRndFn original = get_original != NULL
        ? (CreatePersonalRndFn)get_original(ARM9_REGION, CREATE_PERSONAL_RND)
        : NULL;
    int effective_mode = shiny_mode;

    if (original == NULL) {
        return 0;
    }

    /* Keep explicit forced-shiny behavior from the game. */
    if (shiny_mode == 1) {
        return original(ot_id, species, form, gender_mode, gender_ratio, 1);
    }

    /* A normal roll is replaced with the selected odds. A forced-non-shiny
     * request is only relaxed for the known BW lock species. */
    if (shiny_mode == 2 ||
        (shiny_mode == 0 && is_black_white_shiny_locked_species(species))) {
        effective_mode = roll_shiny() ? 1 : 0;
    }

    return original(ot_id, species, form, gender_mode, gender_ratio,
                    effective_mode);
}

int eidos_mod_start(const BwModHost *host, void **mod_state)
{
    if (host == NULL || host->api < 7 || host->services == NULL) {
        return 1;
    }
    g_services = host->services;
    if (g_services->rand_seed != NULL) {
        /* Avoid the service's documented fixed default seed across runs. */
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
}
