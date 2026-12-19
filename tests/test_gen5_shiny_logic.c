#include <stdint.h>
#include <stdio.h>
typedef uint32_t u32;
#include "../mods/gen5-shiny-control/gen5_shiny_logic.h"

int main(void)
{
    u32 ot, pid, checks = 0;
    for (ot = 0; ot < 65536u; ot += 257u) {
        for (pid = 0; pid < 0x1000000u; pid += 7919u) {
            u32 shiny = gen5_logic_set_shiny(ot, pid, 1);
            u32 plain = gen5_logic_set_shiny(ot, pid, 0);
            if (!gen5_logic_is_shiny(ot, shiny) ||
                gen5_logic_is_shiny(ot, plain) ||
                shiny % 25u != pid % 25u ||
                plain % 25u != pid % 25u ||
                (shiny & 0xFFu) != (pid & 0xFFu) ||
                (plain & 0xFFu) != (pid & 0xFFu) ||
                ((shiny ^ pid) & 0x00010000u) != 0u ||
                ((plain ^ pid) & 0x00010000u) != 0u) {
                fprintf(stderr, "PID preservation failed: OT=%08x PID=%08x\n",
                        (unsigned)ot, (unsigned)pid);
                return 1;
            }
            ++checks;
        }
    }
    printf("Gen 5 shiny PID logic passed (%u cases).\n", (unsigned)checks);
    return 0;
}
