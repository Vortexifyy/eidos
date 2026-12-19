#ifndef GEN5_SHINY_LOGIC_H
#define GEN5_SHINY_LOGIC_H

/* Shared, pure Gen 5 PID logic. */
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
