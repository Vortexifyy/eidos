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
    BwEggHatch hatch = {0};
    remove("test-encounter-counter-a/encounter-counter.txt");
    remove("test-encounter-counter-b/encounter-counter.txt");
    bw_encounter_counter_open(a, 1);
    CHECK(bw_encounter_counter_enabled() && bw_encounter_counter_count() == 0);
    battle.h.kind = BW_EVENT_BATTLE_START;
    battle.h.size = sizeof battle;
    battle.format = BW_FORMAT_SINGLE;
    bw_encounter_counter_event(&battle.h); /* trainer */
    CHECK(bw_encounter_counter_count() == 0);
    battle.wild = 1;
    bw_encounter_counter_event(&battle.h);
    battle.format = BW_FORMAT_DOUBLE;
    bw_encounter_counter_event(&battle.h);
    CHECK(bw_encounter_counter_count() == 3);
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
    CHECK(bw_encounter_counter_count() == 5);
    CHECK(bw_encounter_counter_set_text("1234") == 0);
    CHECK(bw_encounter_counter_set_text("-1") != 0);
    CHECK(bw_encounter_counter_set_text("9999999999") != 0);
    CHECK(bw_encounter_counter_count() == 1234);
    bw_encounter_counter_open(a, 0); /* preview */
    bw_encounter_counter_event(&battle.h);
    CHECK(bw_encounter_counter_count() == 1234);
    bw_encounter_counter_open(a, 1); /* soft reset */
    bw_encounter_counter_event(&battle.h);
    CHECK(bw_encounter_counter_count() == 1236);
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
    puts("encounter counter: persistence, reset, event filtering, edit and toggle passed");
    return 0;
}
