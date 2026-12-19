# Gen 5 Shiny Control

Native Eidos mod for the pinned Pokemon Black/White ARM9 build.

- Configurable odds from 1/8192 through 1/1.
- Odds are applied at Pokemon creation, not when the game later checks whether a Pokemon is shiny.
- `POKE_TOOL_Create` is covered for the common constructor that creates a random personality through the game's setup sentinel.
- `POKE_TOOL_CreatePersonalRnd` is covered for wild, starter, gift and scripted paths that use the dedicated personality generator.
- `POKE_TOOL_CreateEx` is covered for scripted creation paths that supply a prebuilt personality.
- A generated personality passed from `CreatePersonalRnd` to `CreateEx` is detected so odds are not rolled twice.
- Explicit force-shiny requests are preserved.
- The six known Black/White shiny-locked obtainable species (Victini, Reshiram, Zekrom, Keldeo, Meloetta and Genesect) are allowed through the forced-non-shiny path.
- Existing party/box Pokemon are not rewritten when the setting changes.

The mod is pinned to Eidos 0.2.10 / port 0.2.10. It must be built and tested against that exact Windows runtime before being treated as a playable release.
