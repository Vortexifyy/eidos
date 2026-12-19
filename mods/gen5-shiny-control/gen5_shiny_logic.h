#ifndef GEN5_SHINY_LOGIC_H
#define GEN5_SHINY_LOGIC_H

/* Shared, pure Gen 5 PID logic. Keep the same helpers in the mod and tests. */
static int gen5_logic_is_shiny(u32 ot_id, u32 personality)
{
    u32 key = (ot_id >> 16) ^ (ot_id & 0xFFFFu);
    return (key ^ (personality >> 16) ^ (personality & 0xFFFFu)) < 8u;
}

/* The low PID half carries nature/gender. Bit 16 selects the ability slot.
 * Adjust only PID bits 16..19 to enter or leave the shiny XOR range while
 * preserving that ability bit and every other personality bit. */
static u32 gen5_logic_set_shiny(u32 ot_id, u32 personality, int shiny)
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

#endif
