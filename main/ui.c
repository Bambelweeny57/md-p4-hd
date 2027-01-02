#include "ui.h"
#include "audio.h"
#include "display.h"
#include "hdmi.h"
#include "machine.h"
#include "md.h"
#include "menu.h"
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
#define MENU_X          ((VIEW_W - MENU_W * 3 / 2) / 2)      // the menu is shown at one and a half times its size
#define READOUT_W       360
#define READOUT_H       28

extern const uint8_t font_bin[] asm("_binary_font_bin_start"), logo_bin[] asm("_binary_logo_bin_start");

static const char *TAG = "ui";
static menu_t menu;
static uint16_t *readout;
static volatile int press_polls;
static volatile uint32_t press_buttons;
static const char *volatile wanted;             // from ui_load, and what came of it
static const char *volatile wanted_problem;
static volatile bool close_menu;
static unsigned saved;                          // settings_changes() when the settings were as on the card

// ---- Showing. In the show task

void ui_compose(const uint16_t *picture, int stride, int w, int h)
{
    const menu_view_t view = menu.view;
    const bool speed = setting(SET_SPEED);
    display_layout(1 + view + speed * 8 + h * 16);
    if (view > MENU_BAR) {
        display_picture(menu.page.px, MENU_W, MENU_W, MENU_PAGE_H, MENU_X, 0, MENU_W * 3 / 2, VIEW_H);
        return;
    }
    display_picture(picture, stride, w, h, (VIEW_W - 960) / 2, (VIEW_H - 3 * h) / 2, 960, 3 * h);
    if (speed) display_picture(readout, READOUT_W, READOUT_W, READOUT_H, (VIEW_W - READOUT_W) / 2, VIEW_H - READOUT_H, READOUT_W, READOUT_H);
    if (view == MENU_BAR) display_picture(menu.bar.px, MENU_W, MENU_W, MENU_BAR_H, MENU_X, 0, MENU_W * 3 / 2, MENU_BAR_H * 3 / 2);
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
    static int polls;
    if (!setting(SET_SPEED) || polls++ % 200) return;
    gfx_t g = { readout, READOUT_W, READOUT_H };
    gfx_fill(&g, (rect_t){ 0, 0, READOUT_W, READOUT_H }, 0);
    gfx_text(&g, (rect_t){ 0, 0, READOUT_W, READOUT_H }, FONT_SMALL, ALIGN_CENTRE, 0xffffff, machine_speed());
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
                act(menu_key(&menu, keys[i].key));
                break;
            }
    }
    kept &= down;
    return down & ~kept & ~BUTTON_MENU;
}

static void ui_task(void *arg)
{
    unsigned changes = settings_changes();
    int save_polls = 0, tv_polls = 0;
    for (;;) {
        uint32_t from_pc = 0;
        if (press_polls > 0) { press_polls--; from_pc = press_buttons; }
        machine_set_pad(use_buttons(from_pc));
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
        }
        if (++tv_polls == 1000 / POLL_MS) {
            tv_polls = 0;
            hdmi_poll();
        }
        draw_readout();
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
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
