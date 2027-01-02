#include "settings.h"
#include "gfx.h"
#include <stdio.h>
#include <string.h>

#define CHOICES(...) (const char *const[]){ __VA_ARGS__ }, sizeof((const char *const[]){ __VA_ARGS__ }) / sizeof(char *)

const setting_info_t settings_info[SETTINGS_COUNT] = {
    [SET_VOLUME] = { "volume", "Speaker", ICON_SPEAKER, NULL, 11, 7 },
    [SET_LOUDER] = { "louder", "Loudness", ICON_NOTES, CHOICES("As the console", "Louder", "Loudest"), 1 },
    [SET_BASS] = { "bass", "Bass", ICON_NOTES, CHOICES("As the console", "More", "Most"), 1 },
    [SET_WIDE] = { "wide", "Picture", ICON_SUN, CHOICES("4:3", "16:9", "16:9, smaller", "16:9, smallest"), 0 },
    [SET_PADS] = { "pads", "Pads", ICON_JOYSTICK, CHOICES("As they are", "3 buttons", "6 buttons"), 0 },
    [SET_REGION] = { "region", "Region", ICON_CHIP, CHOICES("By the game", "Japan", "USA", "Europe (50 Hz)"), 0 },
    [SET_SPEED] = { "speed", "Speed readout", ICON_GAUGE, CHOICES("Off", "On"), 0 },
};

static volatile int values[SETTINGS_COUNT];
static volatile unsigned changes;

int setting(setting_id_t id) { return values[id]; }

void setting_set(setting_id_t id, int value)
{
    if (value < 0) value = 0;
    if (value >= settings_info[id].count) value = settings_info[id].count - 1;
    if (value == values[id]) return;
    values[id] = value;
    changes++;
}

void settings_defaults(void)
{
    for (int i = 0; i < SETTINGS_COUNT; i++) setting_set(i, settings_info[i].normal);
}

void setting_text(setting_id_t id, char *out, int size)
{
    const setting_info_t *s = &settings_info[id];
    if (s->choices) snprintf(out, size, "%s", s->choices[values[id]]);
    else snprintf(out, size, "%d", values[id]);
}

bool settings_load(const char *path)
{
    char line[80], key[32];
    int value;
    FILE *f = fopen(path, "r");
    if (!f) return false;
    while (fgets(line, sizeof line, f)) {
        if (sscanf(line, " %31[^= ] = %d", key, &value) != 2) continue;
        for (int i = 0; i < SETTINGS_COUNT; i++)
            if (!strcmp(key, settings_info[i].key)) setting_set(i, value);
    }
    fclose(f);
    return true;
}

bool settings_save(const char *path)
{
    FILE *f = fopen(path, "w");
    if (!f) return false;
    bool good = true;
    for (int i = 0; i < SETTINGS_COUNT; i++) good &= fprintf(f, "%s=%d\n", settings_info[i].key, values[i]) > 0;
    return !fclose(f) && good;
}

unsigned settings_changes(void) { return changes; }
