# Gen 5 shiny odds and shiny-lock implementation

This is the implementation note for `feature/gen5-shiny-odds-locks`. It is deliberately not a user-facing mod or a test build yet.

## Non-negotiable behavior

- The configured odds apply when a Pokemon is generated, not every time an existing Pokemon is inspected.
- A Pokemon's shiny state is fixed by the personality/OT ID stored at creation. Party, box, summary, battle, and save checks must all agree.
- Changing the configured rate must never turn an already-created non-shiny Pokemon shiny, or turn an existing shiny Pokemon non-shiny.
- The default remains the game's 1/8192 rate.
- Rates to support: 1/8192, 1/4096, 1/2048, 1/1024, 1/512, 1/256, 1/128, 1/64, 1/32, 1/16, 1/8, and 1/1.

## Findings in the current Eidos source

### Why a rule on `mon.shiny` is not the implementation

The stable `mon.shiny` event (ID 116) is bound to `POKE_TOOL_IsShinyOtIdPersonality`. Its payload exposes the trainer ID, personality, calculated XOR value, and a writable threshold. The event documentation says the game considers a Pokemon shiny when `value < threshold`.

That event is a *query*, not a creation-only event. Raising its threshold changes the answer for every Pokemon that is checked, including Pokemon already in the party or boxes. A setting change could therefore make an old, previously non-shiny Pokemon appear shiny. This violates the no-retroactive-change requirement, so a global `mon.shiny` threshold mod must not ship.

The binding also does not catch calls made from inside the same game unit as the shiny-check function. It is not a complete hook for every shiny check.

### The creation path

Eidos already binds `mon.create` at two ARM9 functions:

- `POKE_TOOL_CreateEx` (0x02017430): receives the generated personality and the OT ID, and constructs the Pokemon record.
- `POKE_TOOL_CreatePersonalRnd` (0x020186C8): receives the OT ID, species, form, ratio mode, shiny request, and mode before the personality is generated.

The latter game's mode has three meanings, established by the current Eidos applier comments:
- mode 0: force non-shiny;
- mode 1: force shiny;
- mode 2: leave the game's normal roll alone.

The stable event currently exposes only a boolean `shiny` request. Its applier can force mode 1, but cannot explicitly select mode 0 or preserve/replace the original three-way mode. That event surface is insufficient for an exact configurable odds implementation without changing the ABI or using a version-pinned raw hook.

## Safe implementation plan

1. Extend the `mon.create` payload compatibly (append a field; do not move existing fields) so a handler can choose the creation mode explicitly: preserve the caller's mode, force shiny, or force non-shiny. Raise the mod API version and update its surface hash/tests as required by the ABI rules.
2. Add a creation-only odds handler that draws once per generated Pokemon using the port's random service, then chooses force-shiny or force-non-shiny for that creation. This makes the resulting personality encode the outcome permanently; later shiny checks stay at the game's normal threshold.
3. Add the settings list for the 12 rates, with 1/8192 as the default. At 1/1, always choose force-shiny.
4. Verify every generation source that reaches `POKE_TOOL_CreatePersonalRnd` (wild encounters, starters, gifts, eggs, static/scripted Pokemon, and other creation paths). Audit any path that supplies a pre-generated personality directly to `POKE_TOOL_CreateEx`.
5. Test that a Pokemon generated under one rate keeps its shiny state after changing the setting, saving, reloading, moving to a box, and viewing its summary.
6. Only after the creation odds are stable, audit and remove shiny locks. Keep that work separate so a failed lock-removal test cannot be mistaken for an odds regression.

## Known technical caveats to test

- Some paths may supply a pre-generated personality to `POKE_TOOL_CreateEx` and bypass the random-personality function. Those need a separate creation-time decision that has both the OT ID and the actual personality before the record is finalized.
- Some scripted/static Pokemon may encode a forced non-shiny mode in the caller. The odds feature must deliberately override that only where the user's shiny-lock-removal setting allows it; do not accidentally change story behavior while implementing odds.
- Do not use a per-query random roll in `mon.shiny`: repeated checks for the same Pokemon must always return the same answer.

## Source references

- `docs/mod-events.md`: `mon.shiny` behavior and its current binding limitations.
- `docs/mod-payloads.md`: `BwMonShiny` and `BwMonCreate` payload fields.
- `sdk/mod_event_v6.c`: current `mon.shiny` builder and applier.
- `sdk/mod_event_mon.c`: the two `mon.create` bindings and the three-mode creation behavior.
- `sdk/mod_api.h` and `sdk/mod_event.h`: frozen ABI surface and payload layout.
