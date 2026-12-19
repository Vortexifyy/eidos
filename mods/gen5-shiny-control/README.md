# Gen 5 Shiny Control

This native Eidos mod is intended for the pinned Pokemon Black ARM9 build.

- The odds setting is evaluated when a Pokemon's personality is generated.
- Changing the setting does not alter already-generated Pokemon.
- Explicit force-shiny requests from the game remain force-shiny.
- Explicit force-non-shiny requests remain unchanged except for the six
  known Black/White shiny-locked species listed in the source.
- The odds choices are 1/8192 through 1/1.

## Important build status

The source and manifest are checked in, but this directory is not yet a
ready-to-install mod: the native DLL must be compiled for the Windows Eidos
runtime and the exact port-version pin must be verified against the target
build. In-game validation is also still required for wild, gift, starter,
static and event encounters. Do not distribute this source as a completed
binary release.
