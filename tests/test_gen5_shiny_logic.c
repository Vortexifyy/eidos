#include <stdint.h>
#include <stdio.h>
typedef uint32_t u32;
#include "../mods/gen5-shiny-control/gen5_shiny_logic.h"

int main(void)
{
    u32 ot, low, high;
    unsigned long checks = 0;

    /* Exhaustively cover the low four PID bits and both ability slots over
     * representative trainer IDs and personality lower halves. */
    for (ot = 0; ot < 65536u; ot += 257u) {
        for (low = 0; low < 65536u; low += 251u) {
            for (high = 0; high < 65536u; high += 257u) {
                u32 pid = (high << 16) | low;
                u32 shiny = gen5_logic_set_shiny(ot, pid, 1);
                u32 plain = gen5_logic_set_shiny(ot, pid, 0);

                if (!gen5_logic_is_shiny(ot, shiny) ||
                    gen5_logic_is_shiny(ot, plain) ||
                    (shiny & 0xFFFFu) != low ||
                    (plain & 0xFFFFu) != low ||
                    ((shiny ^ pid) & 0xFFF0FFF0u) != 0u ||
                    ((plain ^ pid) & 0xFFF0FFF0u) != 0u ||
                    ((shiny ^ pid) & 0x00010000u) != 0u ||
                    ((plain ^ pid) & 0x00010000u) != 0u) {
                    fprintf(stderr, "PID preservation failed: OT=%08x PID=%08x\n",
                            (unsigned)ot, (unsigned)pid);
                    return 1;
                }
                ++checks;
            }
        }
    }
    printf("Gen 5 shiny PID logic passed (%lu cases).\n", checks);
    return 0;
}
