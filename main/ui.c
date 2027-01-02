#include "ui.h"
#include "audio.h"
#include "display.h"
#include "hdmi.h"
#include "machine.h"
#include "md.h"
#include "menu.h"
#include "pads.h"
#include "settings.h"
#include "storage.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define POLL_MS         5
#define SETTINGS_FILE   STORAGE_ROOT "/md-p4-hd.cfg"
#define GAMES_FOLDER    STORAGE_ROOT "/games"
#define GAME_LIMIT      (10 << 20)
#define ALIGN           128                     // of pictures for the PPA: a cache line
#define ROUND(n)        (((n) + ALIGN - 1) & ~(ALIGN - 1))
#define READOUT_W       640
#define READOUT_H       40
#define READOUT_Y       (VIEW_H - READOUT_H - 24)

extern const uint8_t font_bin[] asm("_binary_font_bin_start"), logo_bin[] asm("_binary_logo_bin_start");

static const char *TAG = "ui";
static menu_t menu;
static uint16_t *readout;
static volatile int press_polls;
static volatile uint32_t press_buttons;
static const char *volatile wanted;             // from ui_load, and what came of it
static const char *volatile wanted_problem;
static volatile bool close_menu;
static volatile int note_polls;                 // the readout shows the speaker's volume for so long
static pad_t pads[2];
static uint32_t switches;
static unsigned saved;                          // settings_changes() when the settings were as on the card

// ---- Showing. In the show task

void ui_compose(const uint16_t *picture, int stride, int w, int h)
{
    const menu_view_t view = menu.view;
    const bool speed = setting(SET_SPEED) || note_polls > 0;
    const int wide = setting(SET_WIDE);
    display_layout(1 + view + speed * 8 + h * 16 + wide * 4096);
    if (view > MENU_BAR) {
        display_picture(menu.page.px, MENU_W, MENU_W, MENU_PAGE_H, 0, 0, VIEW_W, VIEW_H);
        return;
    }
    // The most there is room for. The PPA enlarges in steps of 1/16: 224 lines become 714, 672 or 630
    static const struct { int w, h; } room[] = { { 960, 720 }, { VIEW_W, VIEW_H }, { 1200, 675 }, { 1120, 630 } };
    const int out_w = room[wide].w * 16 / w * w / 16, out_h = wide ? room[wide].h * 16 / h * h / 16 : 3 * h;
    display_picture(picture, stride, w, h, (VIEW_W - out_w) / 2, (VIEW_H - out_h) / 2, out_w, out_h);
    if (speed) display_picture(readout, READOUT_W, READOUT_W, READOUT_H, (VIEW_W - READOUT_W) / 2, READOUT_Y, READOUT_W, READOUT_H);
    if (view == MENU_BAR) display_picture(menu.bar.px, MENU_W, MENU_W, MENU_BAR_H, 0, 0, VIEW_W, MENU_BAR_H);
}

// ---- Settings and the card

static void use_settings(void)
{
    static int volume = -1;
    if (volume != setting(SET_VOLUME)) audio_set_volume(volume = setting(SET_VOLUME));
}

static const char *check_card(void)
{
    bool fresh;
    const char *problem = storage_ready(&fresh);
    if (fresh) {
        settings_load(SETTINGS_FILE);
        use_settings();
        saved = settings_changes();
    }
    menu.no_card = problem;
    return problem;
}

static void save_settings(void)
{
    if (saved == settings_changes()) return;
    if (settings_save(SETTINGS_FILE)) saved = settings_changes();
    else ESP_LOGW(TAG, "settings not saved");
}

static const char *load(const char *path, const uint8_t *state)      // state: to go on from, or NULL
{
    const int64_t start = esp_timer_get_time();
    const int f = open(path, O_RDONLY);
    if (f < 0) return "Cannot read that file";
    struct stat st;
    const char *problem = "Cannot read that file";
    uint8_t *file = NULL;
    if (fstat(f, &st) == 0 && st.st_size > GAME_LIMIT) {
        problem = "That file is too big";
    } else if ((file = heap_caps_aligned_alloc(ALIGN, st.st_size + 4, MALLOC_CAP_SPIRAM)) && read(f, file, st.st_size) == st.st_size) {
        char save[300];
        const char *dot = strrchr(path, '.');
        snprintf(save, sizeof save, "%.*s.srm", dot ? (int)(dot - path) : (int)strlen(path), path);
        problem = machine_insert(file, st.st_size, save, path, state);
        file = NULL;                            // it is not ours any more
    }
    free(file);
    close(f);
    ESP_LOGI(TAG, "%s: %s, %d ms", path, problem ? problem : "loaded", (int)((esp_timer_get_time() - start) / 1000));
    return problem;
}

const char *ui_load(const char *path)
{
    wanted = path;
    while (wanted) vTaskDelay(1);
    return wanted_problem;
}

static void load_chosen(void)
{
    char path[512];
    const char *problem = "That name is too long";
    if (menu_path(&menu, path, sizeof path)) problem = load(path, NULL);
    menu_loaded(&menu, problem);
}

static void draw_readout(void)
{
    static int polls, before = -1;
    char text[48];
    if (before < 0) before = setting(SET_VOLUME);
    if (before != setting(SET_VOLUME) && menu.view == MENU_CLOSED) {
        note_polls = 1500 / POLL_MS;
        polls = 0;
    }
    before = setting(SET_VOLUME);
    if (note_polls > 0 && !--note_polls) polls = 0;
    if ((!setting(SET_SPEED) && !note_polls) || polls++ % 200) return;
    if (note_polls) snprintf(text, sizeof text, "Speaker %d of %d", setting(SET_VOLUME), settings_info[SET_VOLUME].count - 1);
    else snprintf(text, sizeof text, "%s", machine_speed());
    gfx_t g = { readout, READOUT_W, READOUT_H };
    gfx_fill(&g, (rect_t){ 0, 0, READOUT_W, READOUT_H }, 0);
    gfx_text(&g, (rect_t){ 0, 0, READOUT_W, READOUT_H }, FONT_SMALL, ALIGN_CENTRE, 0xffffff, text);
}

// ---- The task

static void act(menu_action_t action)       // what the menu wants done
{
    if (action == MENU_RESET) machine_reset();
    if (action == MENU_OPEN_GAMES) menu_games(&menu, STORAGE_ROOT, GAMES_FOLDER, check_card());
    if (action == MENU_LOAD) load_chosen();
    if (menu.view == MENU_CLOSED) save_settings();
    machine_pause(menu_pauses(&menu));
}

// The switches, besides that for the menu. The volume goes on while one is held
static void use_switches(uint32_t down)
{
    static uint32_t before;
    static int held;
    held = down && down == before ? held + 1 : 0;
    uint32_t fresh = down & ~before;
    before = down;
    if (held == 400 / POLL_MS) {
        fresh = down;
        held -= 120 / POLL_MS;
    }
    if (fresh & BUTTON_QUIETER) setting_set(SET_VOLUME, setting(SET_VOLUME) - 1);
    if (fresh & BUTTON_LOUDER) setting_set(SET_VOLUME, setting(SET_VOLUME) + 1);
    if (fresh & BUTTON_RESET && !held && menu.view == MENU_CLOSED) machine_reset();
}

// Down and Start together for a second open the menu too: for the sofa
static bool menu_from_pad(uint32_t down)
{
    static int held;
    held = (down & 0xfff) == (PAD_DOWN | PAD_START) ? held + 1 : 0;
    return held >= 1000 / POLL_MS && held < 1100 / POLL_MS;
}

// Buttons go to the menu while it is open, else to the game. Returns those for the game
static uint32_t use_buttons(uint32_t down)
{
    static const struct { uint32_t bits; menu_key_t key; } keys[] = {
        { BUTTON_MENU, MENU_KEY_MENU }, { PAD_UP, MENU_KEY_UP }, { PAD_DOWN, MENU_KEY_DOWN }, { PAD_LEFT, MENU_KEY_LEFT },
        { PAD_RIGHT, MENU_KEY_RIGHT }, { PAD_A | PAD_C | PAD_START, MENU_KEY_OK }, { PAD_B, MENU_KEY_BACK },
    };
    static const uint32_t cross = PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT;
    static uint32_t before, kept;           // kept from the game until let go: they were for the menu
    static int held;
    uint32_t fresh = down & ~before;
    held = down & cross && down == before ? held + 1 : 0;
    before = down;
    if (held == 400 / POLL_MS) {            // the cross repeats
        fresh = down & cross;
        held -= 90 / POLL_MS;
    }
    if (menu.view != MENU_CLOSED || fresh & BUTTON_MENU) {
        kept |= down;
        for (int i = 0; i < (int)(sizeof keys / sizeof *keys); i++)
            if (fresh & keys[i].bits) {
                // The game stops before a page is drawn: both at once are too much for the memory, and the sound would break off
                if (menu.view == MENU_BAR && keys[i].key == MENU_KEY_OK) {
                    machine_pause(true);
                    for (int ms = 0; ms < 40 && !machine_waits(); ms++) vTaskDelay(1);
                }
                act(menu_key(&menu, keys[i].key));
                break;
            }
    }
    kept &= down;
    return down & ~kept & 0xfff;
}

static void ui_task(void *arg)
{
    unsigned changes = settings_changes();
    int save_polls = 0, tv_polls = 0;
    for (;;) {
        uint32_t from_pc = 0;
        if (press_polls > 0) { press_polls--; from_pc = press_buttons; }
        pads_read(pads);
        switches = switches_read();
        const uint32_t down[2] = { pads[0].buttons | (from_pc & 0xfff), pads[1].buttons };
        const uint32_t all = down[0] | down[1] | ((switches | from_pc) & BUTTON_MENU) | (menu_from_pad(down[0] | down[1]) ? BUTTON_MENU : 0);
        const uint32_t game = use_buttons(all);
        use_switches((switches | from_pc) & (BUTTON_RESET | BUTTON_QUIETER | BUTTON_LOUDER));
        for (int n = 0; n < 2; n++)
            machine_set_pad(n, down[n] & game, setting(SET_PADS) ? setting(SET_PADS) == 2 : pads[n].six || (!n && from_pc & 0xf00));
        if (wanted) {
            wanted_problem = files_kind_of(wanted) == FILE_GAME ? load(wanted, NULL) : "not a game";
            close_menu |= !wanted_problem;
            wanted = NULL;
        }
        if (close_menu) {
            close_menu = false;
            menu.view = MENU_CLOSED;
            machine_pause(false);
        }
        if (changes != settings_changes()) {
            changes = settings_changes();
            use_settings();
        }
        if (++save_polls == 3000 / POLL_MS) {
            save_polls = 0;
            machine_save();
            if (menu.view == MENU_CLOSED && !menu.no_card) save_settings();      // the volume
        }
        if (++tv_polls == 1000 / POLL_MS) {
            tv_polls = 0;
            hdmi_poll();
        }
        draw_readout();
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
    }
}

void ui_pads(char *out, int size)
{
    static const char *const names[] = { "Up", "Down", "Left", "Right", "B", "C", "A", "Start", "Z", "Y", "X", "Mode",
                                         "MENU", "RESET", "QUIETER", "LOUDER" };
    int n = snprintf(out, size, "@ok");
    for (int i = 0; i < 3; i++) {
        const uint32_t down = i < 2 ? pads[i].buttons : switches;
        if (i < 2) n += snprintf(out + n, size - n, " pad %d (%s):", i + 1, !pads[i].there ? "none" : pads[i].six ? "6 buttons" : "3 buttons");
        else n += snprintf(out + n, size - n, " switches:");
        for (int b = 0; b < 16 && n < size; b++)
            if (down >> b & 1) n += snprintf(out + n, size - n, " %s", names[b]);
        if (i < 2 && n < size) n += snprintf(out + n, size - n, ",");
    }
}

void ui_close_menu(void) { close_menu = true; }

void ui_press(uint32_t b, int ms)
{
    press_buttons = b;
    press_polls = ms / POLL_MS + 1;
}

static void *psram(size_t n) { return heap_caps_aligned_calloc(ALIGN, 1, ROUND(n), MALLOC_CAP_SPIRAM); }

esp_err_t ui_init(void)
{
    settings_defaults();
    gfx_init(font_bin, logo_bin);
    uint16_t *bar = psram(MENU_W * MENU_BAR_H * 2), *page = psram(MENU_W * MENU_PAGE_H * 2);
    files_t *files = psram(sizeof *files);
    readout = psram(READOUT_W * READOUT_H * 2);
    ESP_RETURN_ON_FALSE(bar && page && files && readout, ESP_ERR_NO_MEM, TAG, "no PSRAM");
    menu_init(&menu, bar, page, files);
    use_settings();
    return ESP_OK;
}

void ui_start(void)
{
    // Nothing to play yet: begin with the list of games
    menu_games(&menu, STORAGE_ROOT, GAMES_FOLDER, check_card());
    machine_pause(menu_pauses(&menu));
    xTaskCreatePinnedToCore(ui_task, "ui", 8192, NULL, 4, NULL, 0);
}
