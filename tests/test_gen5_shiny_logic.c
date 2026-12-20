#include <stdint.h>
#include <stdio.h>
typedef uint32_t u32;
#include "../mods/gen5-shiny-control/gen5_shiny_logic.h"

int main(void)
{
    u32 ot, pid, checks = 0, nature_fallbacks = 0;
    /* The stream advances through repeated starter attempts, even when
     * vanilla generates the same PID on every reset. */
    {
        uint64_t state = UINT64_C(0x123456789abcdef0);
        uint64_t same = state;
        unsigned i, hits = 0;
        for (i = 0; i < 4096; ++i) {
            uint32_t draw = gen5_logic_random_next(&state);
            if (draw != gen5_logic_random_next(&same)) return 1;
            if (gen5_logic_roll_value(draw) < gen5_logic_roll_threshold(8u)) ++hits;
        }
        if (hits < 400 || hits > 625) {
            fprintf(stderr, "Shiny RNG 1/8 distribution failed: %u/4096\n", hits);
            return 1;
        }
        printf("Shiny RNG 1/8 distribution: %u/4096\n", hits);
    }
    /* Count every possible 16-bit result for each tested odds setting.
     * The printed threshold must describe the exact RNG comparison. */
    {
        int choice;
        for (choice = 0; choice < 12; ++choice) {
            u32 denom = gen5_logic_odds_denominator(choice);
            u32 threshold = gen5_logic_roll_threshold(denom);
            u32 roll, wins = 0;
            for (roll = 0; roll < 65536u; ++roll) {
                if (gen5_logic_roll_value((roll << 16) | 0xFFFFu) < threshold)
                    ++wins;
            }
            if (wins != 65536u / denom || wins * denom != 65536u) return 1;
        }
        if (gen5_logic_roll_threshold(8u) != 8192u ||
            gen5_logic_roll_threshold(512u) != 128u ||
            gen5_logic_roll_threshold(1u) != 65536u) return 1;
    }
    /* The mod-menu choice is zero-based: the twelfth entry is guaranteed. */
    if (gen5_logic_odds_denominator(0) != 8192u ||
        gen5_logic_odds_denominator(10) != 8u ||
        gen5_logic_odds_denominator(11) != 1u ||
        gen5_logic_odds_denominator(-1) != 8192u ||
        gen5_logic_odds_denominator(12) != 8192u) {
        fprintf(stderr, "Shiny odds choice mapping failed\n");
        return 1;
    }
    /* BW's three starter choices must be eligible for the odds override
     * when their creation script requests a forced non-shiny PID. */
    if (!gen5_logic_is_overridable_species(495) ||
        !gen5_logic_is_overridable_species(498) ||
        !gen5_logic_is_overridable_species(501) ||
        gen5_logic_is_overridable_species(1) ||
        gen5_logic_is_overridable_species(386)) {
        fprintf(stderr, "BW obtainable-species allowlist failed\n");
        return 1;
    }
    for (ot = 0; ot < 65536u; ot += 1021u) {
        for (pid = 0; pid < 0x1000000u; pid += 7919u) {
            u32 shiny = gen5_logic_set_shiny(ot, pid, 1);
            u32 plain = gen5_logic_set_shiny(ot, pid, 0);
            if (!gen5_logic_is_shiny(ot, shiny) ||
                gen5_logic_is_shiny(ot, plain) ||
                (shiny & 0xFFu) != (pid & 0xFFu) ||
                (plain & 0xFFu) != (pid & 0xFFu) ||
                ((shiny ^ pid) & 0x00010000u) != 0u ||
                ((plain ^ pid) & 0x00010000u) != 0u) {
                fprintf(stderr, "PID preservation failed: OT=%08x PID=%08x\n",
                        (unsigned)ot, (unsigned)pid);
                return 1;
            }
            if (shiny % 25u != pid % 25u ||
                plain % 25u != pid % 25u) {
                ++nature_fallbacks;
            }
            ++checks;
        }
    }
    /* Boundary coverage for full-width trainer IDs and PID values. */
    {
        static const u32 ots[] = {
            0u, 1u, 0x0000FFFFu, 0x00010000u,
            0x7FFFFFFFu, 0x80000000u, 0xFFFF0000u, 0xFFFFFFFFu
        };
        static const u32 pids[] = {
            0u, 1u, 0x0000FFFFu, 0x00010000u,
            0x00010001u, 0x7FFFFFFFu, 0x80000000u, 0xFFFFFFFFu
        };
        unsigned i, j;
        for (i = 0; i < sizeof(ots) / sizeof(ots[0]); ++i) {
            for (j = 0; j < sizeof(pids) / sizeof(pids[0]); ++j) {
                u32 shiny = gen5_logic_set_shiny(ots[i], pids[j], 1);
                u32 plain = gen5_logic_set_shiny(ots[i], pids[j], 0);
                if (!gen5_logic_is_shiny(ots[i], shiny) ||
                    gen5_logic_is_shiny(ots[i], plain) ||
                    (shiny & 0xFFu) != (pids[j] & 0xFFu) ||
                    (plain & 0xFFu) != (pids[j] & 0xFFu) ||
                    ((shiny ^ pids[j]) & 0x00010000u) != 0u ||
                    ((plain ^ pids[j]) & 0x00010000u) != 0u) {
                    fprintf(stderr,
                            "Boundary PID preservation failed: OT=%08x PID=%08x\\n",
                            (unsigned)ots[i], (unsigned)pids[j]);
                    return 1;
                }
                ++checks;
            }
        }
    }
    /* Verify the original game's PID+1 non-shiny OT sentinel behavior,
     * including wraparound at UINT32_MAX. */
    {
        static const u32 pids[] = {
            0u, 1u, 7u, 0x0000FFFFu, 0x7FFFFFFFu,
            0xFFFFFFF0u, 0xFFFFFFFEu, 0xFFFFFFFFu
        };
        unsigned i;
        for (i = 0; i < sizeof(pids) / sizeof(pids[0]); ++i) {
            u32 ot_id = gen5_logic_find_nonshiny_ot_id(pids[i]);
            if (gen5_logic_is_shiny(ot_id, pids[i]) ||
                ot_id != gen5_logic_find_nonshiny_ot_id(pids[i])) {
                fprintf(stderr, "Non-shiny OT sentinel failed for PID=%08x\\n",
                        (unsigned)pids[i]);
                return 1;
            }
            ++checks;
        }
    }
    if (nature_fallbacks * 100u >= checks) {
        fprintf(stderr, "Nature fallback rate too high: %u/%u\n",
                (unsigned)nature_fallbacks, (unsigned)checks);
        return 1;
    }
    printf("Gen 5 shiny PID logic passed (%u cases; %u rare nature fallbacks).\n",
           (unsigned)checks, (unsigned)nature_fallbacks);
    return 0;
}
