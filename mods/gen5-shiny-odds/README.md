# Gen 5 Shiny Odds (prototype)

This data-only Eidos mod adds a selectable shiny threshold for Pokemon Black and White.

## Install

Copy this folder into the Eidos user mods directory, then enable **Gen 5 Shiny Odds** in the in-game Mods screen. Open the mod's settings and choose a rate. The default is 1/8192.

## Rates

The mod uses the game's deterministic shiny value (the XOR of the trainer-ID and personality halves) and changes only the comparison threshold:

| Rate | Threshold |
|---:|---:|
| 1/8192 | 8 |
| 1/4096 | 16 |
| 1/2048 | 32 |
| 1/1024 | 64 |
| 1/512 | 128 |
| 1/256 | 256 |
| 1/128 | 512 |
| 1/64 | 1,024 |
| 1/32 | 2,048 |
| 1/16 | 4,096 |
| 1/8 | 8,192 |
| 1/1 | 65,536 |

The 1/1 setting is always shiny because the game's value is 0 through 65,535.

## Current limitation — not yet a complete shiny overhaul

This prototype uses Eidos' stable `mon.shiny` event. Eidos' current binding notes that calls made inside the same game unit as the shiny-check function do not pass through the event slot; only calls from other units are intercepted. This means the prototype must be tested against encounters, starters, gifts, eggs, static Pokemon, and party/summary checks before it can be called complete.

It does not yet remove game-specific shiny locks, alter Pokemon creation, or retroactively change Pokemon already saved. The next implementation step is to close the missing call paths and audit scripted/static encounters. Do not treat this prototype as the finished shiny system.
