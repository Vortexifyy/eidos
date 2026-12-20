#include "encounter_counter.h"
#include "mod_api.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "counter check failed line %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main(void)
{
    const char *a = "test-encounter-counter-a", *b = "test-encounter-counter-b";
    BwBattleStart battle = {0};
    BwMonReceive receive = {0};
    BwBattleEnd end = {0};
    BwEvent route = {0};
    end.h.kind = BW_EVENT_BATTLE_END;
    end.h.size = sizeof end;
    route.kind = BW_EVENT_ROUTE_CHANGE;
    route.size = sizeof route;
    BwEggHatch hatch = {0};
    remove("test-encounter-counter-a/encounter-counter.txt");
    remove("test-encounter-counter-b/encounter-counter.txt");
    bw_encounter_counter_open(a, 1);
    CHECK(bw_encounter_counter_enabled() && bw_encounter_counter_count() == 0);
    CHECK(!bw_encounter_counter_hud_visible());
    battle.h.kind = BW_EVENT_BATTLE_START;
    battle.h.size = sizeof battle;
    battle.format = BW_FORMAT_SINGLE;
    bw_encounter_counter_event(&battle.h); /* trainer */
    CHECK(bw_encounter_counter_count() == 0 && !bw_encounter_counter_hud_visible());
    bw_encounter_counter_event(&end.h);
    battle.wild = 1;
    bw_encounter_counter_event(&battle.h);
    CHECK(bw_encounter_counter_hud_visible());
    bw_encounter_counter_event(&end.h);
    CHECK(!bw_encounter_counter_hud_visible());
    battle.format = BW_FORMAT_DOUBLE;
    bw_encounter_counter_event(&battle.h);
    CHECK(bw_encounter_counter_count() == 3 && bw_encounter_counter_hud_visible());
    bw_encounter_counter_event(&end.h);
    CHECK(!bw_encounter_counter_hud_visible());
    receive.h.kind = BW_EVENT_MON_RECEIVE;
    receive.h.size = sizeof receive;
    receive.species = 1;
    receive.source = BW_RECEIVE_CATCH;
    bw_encounter_counter_event(&receive.h);
    receive.source = BW_RECEIVE_TRADE;
    bw_encounter_counter_event(&receive.h);
    receive.source = BW_RECEIVE_EGG;
    bw_encounter_counter_event(&receive.h);
    CHECK(bw_encounter_counter_count() == 3);
    receive.source = BW_RECEIVE_GIFT;
    bw_encounter_counter_event(&receive.h);
    hatch.h.kind = BW_EVENT_EGG_HATCH;
    hatch.h.size = sizeof hatch;
    hatch.species = 1;
    bw_encounter_counter_event(&hatch.h);
    CHECK(bw_encounter_counter_count() == 5 && !bw_encounter_counter_hud_visible());
    /* The starter gift is counted once and displayed in its first battle. */
    receive.species = 501;
    receive.level = 5;
    receive.mon.place = BW_MON_PARTY;
    receive.mon.slot = 0;
    bw_encounter_counter_event(&receive.h);
    CHECK(bw_encounter_counter_count() == 6 && !bw_encounter_counter_hud_visible());
    battle.wild = 0;
    bw_encounter_counter_event(&battle.h);
    CHECK(bw_encounter_counter_count() == 6 && bw_encounter_counter_hud_visible());
    bw_encounter_counter_event(&end.h);
    CHECK(!bw_encounter_counter_hud_visible());
    bw_encounter_counter_event(&battle.h);
    CHECK(bw_encounter_counter_count() == 6 && !bw_encounter_counter_hud_visible());
    /* A queued starter cannot make a later unrelated battle show the HUD. */
    bw_encounter_counter_event(&end.h);
    bw_encounter_counter_event(&receive.h);
    bw_encounter_counter_event(&route);
    bw_encounter_counter_event(&battle.h);
    CHECK(bw_encounter_counter_count() == 7 && !bw_encounter_counter_hud_visible());
    bw_encounter_counter_event(&end.h);
    battle.wild = 1;
    CHECK(bw_encounter_counter_set_text("1234") == 0);
    CHECK(bw_encounter_counter_set_text("-1") != 0);
    CHECK(bw_encounter_counter_set_text("9999999999") != 0);
    CHECK(bw_encounter_counter_count() == 1234);
    bw_encounter_counter_open(a, 0); /* preview */
    CHECK(!bw_encounter_counter_hud_visible());
    bw_encounter_counter_event(&battle.h);
    CHECK(bw_encounter_counter_count() == 1234);
    bw_encounter_counter_open(a, 1); /* soft reset */
    bw_encounter_counter_event(&battle.h);
    CHECK(bw_encounter_counter_count() == 1236 && bw_encounter_counter_hud_visible());
    bw_encounter_counter_open(a, 1); /* reset during battle */
    CHECK(bw_encounter_counter_count() == 1236 && !bw_encounter_counter_hud_visible());
    CHECK(bw_encounter_counter_set_enabled(0) == 0);
    bw_encounter_counter_event(&battle.h);
    CHECK(bw_encounter_counter_count() == 1236);
    bw_encounter_counter_open(b, 1); /* different game */
    CHECK(bw_encounter_counter_enabled() && bw_encounter_counter_count() == 0);
    bw_encounter_counter_open(a, 1); /* reload persistent file */
    CHECK(!bw_encounter_counter_enabled() && bw_encounter_counter_count() == 1236);
    CHECK(bw_encounter_counter_set_text("0") == 0);
    CHECK(bw_encounter_counter_set_enabled(1) == 0);
    CHECK(bw_encounter_counter_count() == 0);
    CHECK(bw_encounter_counter_set_text("999999999") == 0);
    bw_encounter_counter_event(&battle.h);
    CHECK(bw_encounter_counter_count() == BW_ENCOUNTER_COUNT_MAX);
    remove("test-encounter-counter-a/encounter-counter.txt");
    remove("test-encounter-counter-b/encounter-counter.txt");
    puts("encounter counter: battle-only HUD, persistence, reset, event filtering, edit and toggle passed");
    return 0;
}
