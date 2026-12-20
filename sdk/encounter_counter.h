/* Host-side shiny-hunt counter, separate from the cartridge save and RNG. */
#ifndef BW_ENCOUNTER_COUNTER_H
#define BW_ENCOUNTER_COUNTER_H
#define BW_ENCOUNTER_COUNT_MAX 999999999u
void bw_encounter_counter_open(const char *save_dir, int track);
int bw_encounter_counter_available(void);
int bw_encounter_counter_enabled(void);
/* Only the battle associated with a counted encounter displays the HUD. */
int bw_encounter_counter_hud_visible(void);
unsigned bw_encounter_counter_count(void);
int bw_encounter_counter_unsaved(void);
int bw_encounter_counter_set_enabled(int enabled);
int bw_encounter_counter_set_text(const char *text);
/* Only completed local events are passed here, never remote events. */
struct BwEvent;
void bw_encounter_counter_event(const struct BwEvent *event);
#endif
