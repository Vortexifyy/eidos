# Gen 5 Shiny Control v0.4.4

Native Eidos mod for the pinned Pokemon Black/White ARM9 build.

- Fixed odds of 1/512 for normal custom shiny rolls. The previous testing choices are no longer exposed.
- Odds are applied when a Pokemon is generated/created, never by changing later shiny checks.
- `POKE_TOOL_CreatePersonalRnd` covers paths that use the game's dedicated personality generator, including wild and scripted encounters. For normal rolls and allowlisted `mode == 0` locks, it asks the vanilla generator for a mode-2 PID and then applies the configured shiny XOR directly, rather than depending on the game's separate mode-1 branch.
- `POKE_TOOL_SetupPartyParamEx` is the central final party-record setup path for supplied personalities. It covers fixed-personality gifts/scripts and daycare eggs; the daycare egg's final personality is supplied here after the vanilla Masuda-method rerolls.
- `POKE_TOOL_Create` is covered for paths that request a fresh random personality through the game's sentinel. The generated record is adjusted immediately after creation.
- `POKE_TOOL_CreateEx` is also wrapped directly (ARM9 entry `0x02017430`). This is important because its implementation calls `POKE_TOOL_SetupPartyParamEx` internally, bypassing the external setup hook; the wrapper now applies the creation policy before forwarding the original arguments. This specifically closes the suspected scripted-starter bypass.
- Explicit force-shiny requests are preserved, and the generator's forced-non-shiny mode is lifted for the 18 known shiny-locked obtainable Black/White species: Mewtwo, Munchlax, Rotom, Darkrai, Victini, Cottonee, Petilil, Basculin, Zorua, Zoroark, Emolga, Karrablast, Reshiram, Zekrom, Shelmet, Keldeo, Meloetta and Genesect. This covers NPC trades, story/static encounters, and the documented Mystery Gift distributions; other forced-non-shiny script paths remain unchanged.
- The hand-off from `CreatePersonalRnd` to final record setup is tracked so the fixed odds are not rolled twice. When a supplied PID must be made shiny or non-shiny, the helper searches for a replacement that retains its gender byte and ability slot and normally retains its nature; a very small set of PID/OT combinations has no exact nature-preserving candidate.
- Existing party/box Pokemon are not rewritten when the setting changes.

Masuda-method breeding retains its original extra personality attempts; the configured odds are additionally applied to the final egg personality if those attempts did not produce a shiny.

The mod is pinned to Eidos 0.2.10 / port 0.2.10. It must pass the Windows build and native tests, then be verified in-game before being treated as a playable release.


## v0.4.4 startup and hook diagnostics

The mod now also wraps the declared ARM9 `POKEPARTY_Add` insertion seam. If a
Pokémon from the BW shiny-lock allowlist reaches the player's party without
being marked as already processed by the earlier creation hooks, the mod
applies the fixed odds immediately before the party copy. This specifically
covers scripted starter grants even if their creation route bypasses an
earlier constructor hook. Other species are not modified by this fallback.

Diagnostics are recorded beside the mod's manifest in `eidos-loader-diagnostics.log`. Every custom roll reports `odds=1/512` and `threshold=128`.

# Gen 5 Shiny Control — fixed 1/512 (configuration update)

This is a configuration-only update for the tested Eidos 0.2.10
battle-counter/reset-fix Windows build. No executable rebuild is needed.

1. Close Eidos completely.
2. Extract the ZIP into any folder (or into the existing Eidos folder).
3. Double-click `Apply-1-512.bat`. It updates Black and White profile
   configurations and prepares any missing Gen 5 mod from an installed
   copy of the working mod. If White is not yet enabled, enable Gen 5
   Shiny Control from the title screen's Mods menu.
4. Open the same Eidos executable you already use. The odds selector is
   hidden; every custom shiny roll uses 1/512 (threshold 128 out of 65536).
   The encounter counter and existing saves are untouched.

The mod's settings and manifest are backed up once beside each modified file.
You can restore those .before-1-512.bak files if you ever need the test odds
again. The mod still uses the existing creation-time shiny policy. The
normal in-game shiny-lock allowlist includes Reshiram and Zekrom and the
other documented BW static/story event locks. Mystery Gifts and other
outside-source distributions have not all been validated; those are not
required for the normal-play scope. The Black starter, reset and count HUD
were tested in-game, but White and every distinct encounter path have not
been individually tested.

The fixed integer is intentionally 4 — the existing executable maps choice
index 4 to 1/512. Its minimum, maximum and default are all 4, so older
saved odds values are rejected by the setting loader. The self-condition
hides the non-editable row. No new game code or assets are included.
