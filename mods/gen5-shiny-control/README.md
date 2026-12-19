# Gen 5 Shiny Control v0.4.4

Native Eidos mod for the pinned Pokemon Black/White ARM9 build.

- Configurable odds from 1/8192 through 1/1.
- Odds are applied when a Pokemon is generated/created, never by changing later shiny checks.
- `POKE_TOOL_CreatePersonalRnd` covers paths that use the game's dedicated personality generator, including wild and scripted encounters. For normal rolls and allowlisted `mode == 0` locks, it asks the vanilla generator for a mode-2 PID and then applies the configured shiny XOR directly, rather than depending on the game's separate mode-1 branch.
- `POKE_TOOL_SetupPartyParamEx` is the central final party-record setup path for supplied personalities. It covers fixed-personality gifts/scripts and daycare eggs; the daycare egg's final personality is supplied here after the vanilla Masuda-method rerolls.
- `POKE_TOOL_Create` is covered for paths that request a fresh random personality through the game's sentinel. The generated record is adjusted immediately after creation.
- `POKE_TOOL_CreateEx` is also wrapped directly (ARM9 entry `0x02017430`). This is important because its implementation calls `POKE_TOOL_SetupPartyParamEx` internally, bypassing the external setup hook; the wrapper now applies the creation policy before forwarding the original arguments. This specifically closes the suspected scripted-starter bypass.
- Explicit force-shiny requests are preserved, and the generator's forced-non-shiny mode is lifted for the 18 known shiny-locked obtainable Black/White species: Mewtwo, Munchlax, Rotom, Darkrai, Victini, Cottonee, Petilil, Basculin, Zorua, Zoroark, Emolga, Karrablast, Reshiram, Zekrom, Shelmet, Keldeo, Meloetta and Genesect. This covers NPC trades, story/static encounters, and the documented Mystery Gift distributions; other forced-non-shiny script paths remain unchanged.
- The hand-off from `CreatePersonalRnd` to final record setup is tracked so the configured odds are not rolled twice. When a supplied PID must be made shiny or non-shiny, the helper searches for a replacement that retains its gender byte and ability slot and normally retains its nature; a very small set of PID/OT combinations has no exact nature-preserving candidate.
- Existing party/box Pokemon are not rewritten when the setting changes.

Masuda-method breeding retains its original extra personality attempts; the configured odds are additionally applied to the final egg personality if those attempts did not produce a shiny.

The mod is pinned to Eidos 0.2.10 / port 0.2.10. It must pass the Windows build and native tests, then be verified in-game before being treated as a playable release.


## v0.4.4 startup and hook diagnostics

The mod now also wraps the declared ARM9 `POKEPARTY_Add` insertion seam. If a
Pokémon from the BW shiny-lock allowlist reaches the player's party without
being marked as already processed by the earlier creation hooks, the mod
applies the selected odds immediately before the party copy. This specifically
covers scripted starter grants even if their creation route bypasses an
earlier constructor hook. Other species are not modified by this fallback.

For troubleshooting, a `mod-start` record is written as soon as Eidos loads the mod, even before a Pokemon is created. Starter/allowlisted-species hook activity is appended to
`%TEMP%\\eidos-gen5-shiny-control.log`. The log records which stage saw the
species, the OT ID, PID, shiny state, and configured odds. It can be deleted
after testing.
