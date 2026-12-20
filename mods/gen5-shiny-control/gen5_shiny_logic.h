#ifndef GEN5_SHINY_LOGIC_H
#define GEN5_SHINY_LOGIC_H

/* Shared, pure Gen 5 PID and random-roll logic. */
#include <stdint.h>

/* Keep a dedicated random stream, independent of the host's calling-mod
 * namespace and the game's deterministic starter RNG. */
static uint32_t gen5_logic_random_next(uint64_t *state)
{
    uint64_t z = (*state += UINT64_C(0x9e3779b97f4a7c15));
    z = (z ^ (z >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    z = (z ^ (z >> 27)) * UINT64_C(0x94d049bb133111eb);
    return (uint32_t)((z ^ (z >> 31)) >> 32);
}

/* Species whose normal Black/White creation paths may request a forced
 * non-shiny PID but which are legitimately obtainable by the player.
 * This includes the three starter choices: Snivy, Tepig and Oshawott. */
static int gen5_logic_is_overridable_species(int species)
{
    switch (species) {
    case 446: /* Munchlax - NPC trade */
    case 479: /* Rotom - NPC trade */
    case 150: /* Mewtwo - Mystery Gift */
    case 491: /* Darkrai - Mystery Gift */
    case 494: /* Victini - Liberty Garden */
    case 495: /* Snivy - starter */
    case 498: /* Tepig - starter */
    case 501: /* Oshawott - starter */
    case 546: /* Cottonee - NPC trade */
    case 548: /* Petilil - NPC trade */
    case 550: /* Basculin - NPC trade */
    case 570: /* Zorua - event Celebi gift */
    case 571: /* Zoroark - event legendary-beast encounter */
    case 587: /* Emolga - NPC trade */
    case 588: /* Karrablast - Mystery Gift */
    case 616: /* Shelmet - Mystery Gift */
    case 643: /* Reshiram */
    case 644: /* Zekrom */
    case 647: /* Keldeo - event gift */
    case 648: /* Meloetta - event gift */
    case 649: /* Genesect - event gift */
        return 1;
    default:
        return 0;
    }
}
static u32 gen5_logic_odds_denominator(int choice)
{
    static const u32 denominators[] = {
        8192u, 4096u, 2048u, 1024u, 512u, 256u,
        128u, 64u, 32u, 16u, 8u, 1u
    };
    if (choice < 0 || choice >= (int)(sizeof(denominators) / sizeof(denominators[0]))) {
        choice = 0;
    }
    return denominators[choice];
}

/* The diagnostic roll is the actual uniform 16-bit draw, not the PID XOR
 * after we have forced the shiny bit. All supported denominators divide
 * 65536 exactly, so roll < threshold has precisely the configured odds. */
static u32 gen5_logic_roll_value(u32 draw)
{
    return draw >> 16;
}

static u32 gen5_logic_roll_threshold(u32 denominator)
{
    return 65536u / denominator;
}

static int gen5_logic_is_shiny(u32 ot_id, u32 personality)
{
    u32 key = (ot_id >> 16) ^ (ot_id & 0xFFFFu);
    return (key ^ (personality >> 16) ^ (personality & 0xFFFFu)) < 8u;
}

/* Change the PID while preserving nature (PID % 25), gender (low byte),
 * and ability slot (PID bit 16). For the supplied OT ID, shiny XOR values
 * 0..7 are shiny and 8..15 are non-shiny. Search the 2,048 candidate
 * combinations that preserve gender and ability, then retain nature too.
 *
 * A fallback retains the original low half and ability slot if no exact
 * nature-preserving candidate exists (the search normally finds one). */
static u32 gen5_logic_set_shiny(u32 ot_id, u32 personality, int shiny)
{
    u32 original_low = personality & 0xFFFFu;
    u32 key = (ot_id >> 16) ^ (ot_id & 0xFFFFu);
    u32 nature = personality % 25u;
    u32 ability = personality & 0x00010000u;
    u32 target;

    for (target = shiny ? 0u : 8u; target < (shiny ? 8u : 16u); ++target) {
        u32 upper_byte;
        for (upper_byte = 0; upper_byte < 256u; ++upper_byte) {
            u32 low = (upper_byte << 8) | (original_low & 0xFFu);
            u32 high = low ^ key ^ target;
            u32 candidate = low | (high << 16);
            if ((candidate & 0x00010000u) == ability &&
                candidate % 25u == nature) {
                return candidate;
            }
        }
    }

    /* Defensive fallback: choose a shiny-XOR target whose low bit also
     * preserves the original ability slot. The target ranges contain four
     * values of each parity, so this keeps both shiny state and ability. */
    {
        u32 low = original_low;
        u32 first = shiny ? 0u : 8u;
        u32 target;
        for (target = first; target < first + 8u; ++target) {
            u32 high = low ^ key ^ target;
            if ((high & 1u) == ((personality >> 16) & 1u)) {
                return low | (high << 16);
            }
        }
    }
    return personality; /* Unreachable: each target range has both parities. */
}

/* Mirror the game's non-shiny-OT sentinel: start at PID + 1 and advance
 * with 32-bit wraparound until the OT ID/PID pair is not shiny. */
static u32 gen5_logic_find_nonshiny_ot_id(u32 personality)
{
    u32 ot_id = personality + 1u;
    while (gen5_logic_is_shiny(ot_id, personality)) {
        ot_id = (ot_id + 1u) & 0xFFFFFFFFu;
    }
    return ot_id;
}

#endif
