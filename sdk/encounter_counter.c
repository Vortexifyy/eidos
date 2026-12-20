/* Persistent per-profile count. No game RAM or RNG is used. */
#include "encounter_counter.h"
#include "mod_api.h"
#include "save.h"
#include <stdio.h>
#include <string.h>

static char g_path[2048];
static unsigned g_count;
static int g_ready, g_enabled = 1, g_track, g_unsaved;
static int g_battle_visible, g_pending_starter;

static int persist(void)
{
    char data[48];
    int len = snprintf(data, sizeof data, "%u\n%d\n", g_count, g_enabled);
    g_unsaved = !g_path[0] || len < 0 ||
        bw_save_write_atomic(g_path, data, (u32)len) != 0;
    if (g_unsaved) fprintf(stderr, "eidos: encounter counter could not save\n");
    return g_unsaved ? -1 : 0;
}

void bw_encounter_counter_open(const char *save_dir, int track)
{
    char path[sizeof g_path] = "";
    int n;
    if (save_dir && *save_dir) {
        n = snprintf(path, sizeof path, "%s/encounter-counter.txt", save_dir);
        if (n < 0 || (size_t)n >= sizeof path) path[0] = '\0';
    }
    g_track = track != 0;
    g_battle_visible = g_pending_starter = 0;
    /* A reset of the game must not reset a hunt in the host. */
    if (g_ready && strcmp(g_path, path) == 0) return;
    snprintf(g_path, sizeof g_path, "%s", path);
    g_ready = 1;
    g_count = 0;
    g_enabled = 1;
    g_unsaved = 0;
    if (g_path[0]) {
        char data[64] = {0};
        unsigned count;
        int enabled = 1;
        long size = bw_save_read(g_path, (u8 *)data, sizeof data - 1);
        if (size > 0 && size < (long)sizeof data &&
            sscanf(data, "%u%d", &count, &enabled) >= 1 && count <= BW_ENCOUNTER_COUNT_MAX) {
            g_count = count;
            g_enabled = enabled != 0;
        }
    }
}

int bw_encounter_counter_available(void) { return g_ready; }
int bw_encounter_counter_enabled(void) { return g_ready && g_enabled; }
int bw_encounter_counter_hud_visible(void)
{
    return g_ready && g_track && g_enabled && g_battle_visible;
}
unsigned bw_encounter_counter_count(void) { return g_count; }
int bw_encounter_counter_unsaved(void) { return g_unsaved; }

int bw_encounter_counter_set_enabled(int enabled)
{
    g_enabled = enabled != 0;
    if (!g_enabled) g_battle_visible = g_pending_starter = 0;
    return persist();
}

int bw_encounter_counter_set_text(const char *text)
{
    unsigned count = 0;
    if (!text || !*text) return -1;
    for (; *text; ++text) {
        unsigned digit;
        if (*text < '0' || *text > '9') return -1;
        digit = (unsigned)(*text - '0');
        if (count > (BW_ENCOUNTER_COUNT_MAX - digit) / 10u) return -1;
        count = count * 10u + digit;
    }
    g_count = count;
    return persist();
}

void bw_encounter_counter_event(const struct BwEvent *event)
{
    unsigned n = 0;
    const BwEvent *h = (const BwEvent *)event;
    if (!g_ready || !g_track || !h) return;
    /* End the display even if the counter was toggled off mid-battle. */
    if (h->kind == BW_EVENT_BATTLE_END || h->kind == BW_EVENT_WHITEOUT ||
        h->kind == BW_EVENT_ROUTE_CHANGE) {
        g_battle_visible = g_pending_starter = 0;
        return;
    }
    if (!g_enabled) return;
    /* Count the opposing Pokemon once when their encounter begins, not
     * when a shiny PID is evaluated or again when a catch is stored. */
    if (h->kind == BW_EVENT_BATTLE_START && h->size == sizeof(BwBattleStart)) {
        const BwBattleStart *b = (const BwBattleStart *)h;
        if (b->wild) n = b->format == BW_FORMAT_DOUBLE ? 2u :
                         b->format == BW_FORMAT_TRIPLE ? 3u : 1u;
        /* A starter is counted when received, just before the first rival
         * battle. Show that already-counted encounter once, not the rival's
         * Pokemon or later trainer battles. */
        g_battle_visible = n != 0 || g_pending_starter;
        g_pending_starter = 0;
    } else if (h->kind == BW_EVENT_MON_RECEIVE && h->size == sizeof(BwMonReceive)) {
        const BwMonReceive *m = (const BwMonReceive *)h;
        /* The starter is a scripted gift; do not count trades or captures.
         * Eggs count when hatched (when their shiny is revealed). */
        if (m->species && m->source == BW_RECEIVE_GIFT) {
            n = 1;
            g_pending_starter = !m->to_box && m->mon.place == BW_MON_PARTY &&
                m->mon.slot == 0 && m->level == 5 &&
                (m->species == 495 || m->species == 498 || m->species == 501);
        }
    } else if (h->kind == BW_EVENT_EGG_HATCH && h->size == sizeof(BwEggHatch)) {
        n = ((const BwEggHatch *)h)->species != 0;
    }
    if (!n) return;
    if (n > BW_ENCOUNTER_COUNT_MAX - g_count) g_count = BW_ENCOUNTER_COUNT_MAX;
    else g_count += n;
    (void)persist();
}
