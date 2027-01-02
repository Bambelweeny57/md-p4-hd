// The settings. To add one: a line in the enum, a line in the table in settings.c, and whoever
// needs it calls setting(). The Settings screen shows it by itself.
#pragma once
#include <stdbool.h>

typedef enum {
    SET_VOLUME,
    SET_LOUDER,                         // for loudness.h, as the next
    SET_BASS,
    SET_WIDE,                           // the picture 16:9. 2 and 3: smaller, for a TV that cuts the edges off
    SET_PADS,                           // 0: as the pad is, 1: three buttons, 2: six
    SET_REGION,                         // REGION_... of md.h, from the next game or reset on
    SET_SPEED,
    SETTINGS_SHOWN,                     // those above are on the Settings page
    SETTINGS_COUNT = SETTINGS_SHOWN
} setting_id_t;

typedef struct {
    const char *key;                    // its name in the settings file: never change it
    const char *name;                   // on the screen
    const char *icon;                   // ICON_... of gfx.h
    const char *const *choices;         // NULL: the numbers themselves
    int count;                          // values are 0 to count - 1
    int normal;                         // the default
} setting_info_t;

extern const setting_info_t settings_info[SETTINGS_COUNT];

void settings_defaults(void);           // of those on the page. Call it first: before that they are all 0
int setting(setting_id_t id);
void setting_set(setting_id_t id, int value);       // kept within its range
void setting_text(setting_id_t id, char *out, int size);
// A text file, a line "key=value" for each. Lines that make no sense are skipped, and what is not in
// it stays as it was. false: could not read or write it
bool settings_load(const char *path);
bool settings_save(const char *path);
unsigned settings_changes(void);        // goes up with every change
