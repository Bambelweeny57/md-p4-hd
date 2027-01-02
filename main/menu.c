#include "menu.h"
#include "settings.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

// Black glass and silver, like the console
#define BACK_TOP    0x000000
#define BACK_BOTTOM 0x1c1d20
#define TEXT        0xffffff
#define DIM         0x55575c
#define SOFT        0xaeb2b9
#define WARN        0xffc864
static const glass_t PANEL = { 0x303135, 0x1e1f22, 0x0d0e0f, 0x18191b, 0xd0d4dc, 5, TEXT };
static const glass_t BUTTON = { 0x74777e, 0x3c3e43, 0x131416, 0x303237, 0xf4f6fa, 10, TEXT };
static const glass_t FOCUS = { 0x9cccff, 0x3a84e6, 0x123f94, 0x2c72dc, 0xffffff, 12, TEXT };     // where the pad is
static const glass_t DANGER = { 0xf48a80, 0xcc362e, 0x98120e, 0xd4342c, 0xffffff, 9, TEXT };

#define EDGE        56                  // a TV may not show the outermost part
#define HEAD_Y      28
#define HEAD_H      84
#define FOOT_Y      654
#define FOOT_H      40

static void back(gfx_t *g, rect_t r) { gfx_gradient(g, r, 0, g->h, BACK_TOP, BACK_BOTTOM); }

// The American name for American consoles
static void draw_logo(gfx_t *g, int y) { gfx_logo(g, MENU_W - EDGE - LOGO_W, y, setting(SET_REGION) == 2); }

// What the buttons do: pairs of a button's name and its use
static void draw_hints(gfx_t *g, const char *const *hints, const char *message)
{
    int x = EDGE;
    back(g, (rect_t){ 0, FOOT_Y, MENU_W, FOOT_H });
    for (; *hints; hints += 2) {
        const int w = gfx_text_width(FONT_SMALL, hints[0]) + 24, t = gfx_text_width(FONT_SMALL, hints[1]);
        gfx_glass(g, (rect_t){ x, FOOT_Y, w, FOOT_H }, 12, &BUTTON);
        gfx_text(g, (rect_t){ x, FOOT_Y, w, FOOT_H }, FONT_SMALL, ALIGN_CENTRE, TEXT, hints[0]);
        gfx_text(g, (rect_t){ x + w + 10, FOOT_Y, t, FOOT_H }, FONT_SMALL, ALIGN_LEFT, SOFT, hints[1]);
        x += w + 10 + t + 32;
    }
    if (message) gfx_text(g, (rect_t){ x, FOOT_Y, MENU_W - EDGE - x, FOOT_H }, FONT_SMALL, ALIGN_RIGHT, WARN, message);
}

static void draw_head(gfx_t *g, const char *icon, const char *title)
{
    back(g, (rect_t){ 0, 0, MENU_W, MENU_PAGE_H });
    draw_logo(g, HEAD_Y);
    gfx_text(g, (rect_t){ EDGE, HEAD_Y, 60, HEAD_H }, FONT_ICONS, ALIGN_LEFT, TEXT, icon);
    gfx_text(g, (rect_t){ EDGE + 66, HEAD_Y, 640, HEAD_H }, FONT_BIG, ALIGN_LEFT, TEXT, title);
}

// ---- The bar

enum { GAMES, SETTINGS, RESET, BAR_BUTTONS };

static void draw_bar_button(menu_t *m, int b)
{
    static const char *const names[BAR_BUTTONS] = { "Games", "Settings", "Reset" };
    static const char *const icons[BAR_BUTTONS] = { ICON_PLAY, ICON_GEAR, ICON_RESET };
    gfx_t *g = &m->bar;
    const rect_t r = { EDGE + b * 322, 28, 306, 92 };
    const bool sure = b == RESET && m->sure;
    const glass_t *look = sure ? &DANGER : m->button == b ? &FOCUS : &BUTTON;
    back(g, r);
    gfx_glass(g, r, 18, look);
    const char *name = sure ? "Sure?" : names[b];
    const int w = 48 + 14 + gfx_text_width(FONT_SMALL, name), x = r.x + (r.w - w) / 2;
    gfx_text(g, (rect_t){ x, r.y, 60, r.h }, FONT_ICONS, ALIGN_LEFT, look->ink, icons[b]);
    gfx_text(g, (rect_t){ x, r.y, w, r.h }, FONT_SMALL, ALIGN_RIGHT, look->ink, name);
}

static void draw_bar(menu_t *m)
{
    gfx_t *g = &m->bar;
    back(g, (rect_t){ 0, 0, MENU_W, MENU_BAR_H });
    draw_logo(g, 32);
    gfx_fill(g, (rect_t){ 0, MENU_BAR_H - 3, MENU_W, 2 }, 0xb4b8c0);       // its lower edge catches the light
    gfx_fill(g, (rect_t){ 0, MENU_BAR_H - 1, MENU_W, 1 }, 0);
    for (int b = 0; b < BAR_BUTTONS; b++) draw_bar_button(m, b);
}

// ---- The Settings page: a row for each, then these

enum { DEFAULTS = SETTINGS_SHOWN, DONE, SETTINGS_ROWS };
#define ROW_H       76

static void draw_setting(menu_t *m, int row)
{
    gfx_t *g = &m->page;
    const bool here = m->row == row;
    const rect_t r = { EDGE, 136 + row * ROW_H, MENU_W - 2 * EDGE, ROW_H - 10 };
    const glass_t *look = here ? &FOCUS : &PANEL;
    const setting_info_t *s = row < SETTINGS_SHOWN ? &settings_info[row] : NULL;
    back(g, r);
    gfx_glass(g, r, 16, look);
    gfx_text(g, (rect_t){ r.x + 24, r.y, 60, r.h }, FONT_ICONS, ALIGN_LEFT, here ? TEXT : SOFT, s ? s->icon : row == DONE ? ICON_TICK : ICON_RESET);
    gfx_text(g, (rect_t){ r.x + 96, r.y, 500, r.h }, FONT_SMALL, ALIGN_LEFT, TEXT, s ? s->name : row == DONE ? "Done" : "Defaults");
    if (!s) return;
    char value[32];
    const rect_t v = { r.x + 660, r.y, 480, r.h };
    setting_text(row, value, sizeof value);
    gfx_text(g, v, FONT_SMALL, ALIGN_CENTRE, TEXT, value);
    if (!here) return;
    gfx_text(g, v, FONT_ICONS, ALIGN_LEFT, setting(row) > 0 ? TEXT : DIM, ICON_LEFT);
    gfx_text(g, v, FONT_ICONS, ALIGN_RIGHT, setting(row) < s->count - 1 ? TEXT : DIM, ICON_RIGHT);
}

static void draw_settings(menu_t *m)
{
    static const char *const hints[] = { CH_LEFT " " CH_RIGHT, "Change", "B", "Done", NULL };
    draw_head(&m->page, ICON_GEAR, "Settings");
    for (int row = 0; row < SETTINGS_ROWS; row++) draw_setting(m, row);
    draw_hints(&m->page, hints, m->no_card ? "No SD card: these will not be kept" : NULL);
}

static menu_action_t settings_key(menu_t *m, menu_key_t key)
{
    const int was = m->row;
    if (key == MENU_KEY_BACK || (key == MENU_KEY_OK && was == DONE)) {
        m->view = MENU_CLOSED;
    } else if (key == MENU_KEY_UP || key == MENU_KEY_DOWN) {
        m->row = (was + (key == MENU_KEY_UP ? SETTINGS_ROWS - 1 : 1)) % SETTINGS_ROWS;
        draw_setting(m, was);
        draw_setting(m, m->row);
    } else if (was == DEFAULTS) {
        if (key == MENU_KEY_OK) settings_defaults();
        draw_settings(m);
    } else if (was < SETTINGS_SHOWN) {
        const int n = settings_info[was].count;
        setting_set(was, key == MENU_KEY_OK ? (setting(was) + 1) % n : setting(was) + (key == MENU_KEY_LEFT ? -1 : 1));
        draw_setting(m, was);
        if (was == SET_REGION) {
            back(&m->page, (rect_t){ MENU_W - EDGE - LOGO_W, HEAD_Y, LOGO_W, LOGO_H });
            draw_logo(&m->page, HEAD_Y);
        }
    }
    return MENU_NOTHING;
}

// ---- The Games page: the letters, and under them the list

#define ROWS        10
#define LIST_Y      166
#define LINE_H      48
#define LETTERS     27                  // # for folders and digits, then A to Z
#define LETTER_Y    118

static int extra(const menu_t *m) { return m->folder[m->root] != 0; }       // "Up a folder" comes first
static int rows(const menu_t *m) { return m->files->count + extra(m); }

static int letter_of(const menu_t *m, int row)
{
    const int i = row - extra(m);
    if (i < 0 || files_kind(m->files, i) == FILE_FOLDER) return 0;
    const int c = toupper((unsigned char)m->files->name[i][0]);
    return c >= 'A' && c <= 'Z' ? c - 'A' + 1 : 0;
}

static void draw_letters(menu_t *m)
{
    gfx_t *g = &m->page;
    bool has[LETTERS] = { false };
    for (int i = 0; i < rows(m); i++) has[letter_of(m, i)] = true;
    const int w = (MENU_W - 2 * EDGE) / LETTERS, now = letter_of(m, m->item);
    back(g, (rect_t){ EDGE, LETTER_Y, MENU_W - 2 * EDGE, 40 });
    for (int i = 0; i < LETTERS; i++) {
        const rect_t r = { EDGE + i * w, LETTER_Y, w, 40 };
        const char s[2] = { i ? 'A' + i - 1 : '#' };
        if (i == now) gfx_glass(g, r, 10, &FOCUS);
        gfx_text(g, r, FONT_SMALL, ALIGN_CENTRE, i == now ? TEXT : has[i] ? SOFT : 0x303236, s);
    }
}

static void draw_line(menu_t *m, int row)
{
    gfx_t *g = &m->page;
    const rect_t r = { EDGE, LIST_Y + (row - m->top) * LINE_H, MENU_W - 2 * EDGE - 24, LINE_H };
    const bool here = row == m->item;
    const int i = row - extra(m);
    back(g, r);
    if (row >= rows(m)) return;
    if (here) gfx_glass(g, (rect_t){ r.x, r.y + 1, r.w, r.h - 2 }, 12, &FOCUS);
    char name[256] = "Up a folder";
    const bool folder = i < 0 || files_kind(m->files, i) == FILE_FOLDER;
    if (i >= 0) snprintf(name, sizeof name, "%s", m->files->name[i]);
    char *dot = folder ? NULL : strrchr(name, '.');
    if (dot) *dot = 0;
    if (here || folder) gfx_text(g, (rect_t){ r.x + 10, r.y, 56, r.h }, FONT_ICONS, ALIGN_LEFT, TEXT, i < 0 ? ICON_UP : folder ? ICON_FOLDER : ICON_PLAY);
    gfx_text(g, (rect_t){ r.x + 72, r.y, r.w - 90, r.h }, FONT_SMALL, ALIGN_LEFT, here ? TEXT : 0xd8dade, name);
}

static void draw_list(menu_t *m)
{
    gfx_t *g = &m->page;
    const int n = rows(m), h = ROWS * LINE_H;
    for (int i = 0; i < ROWS; i++) draw_line(m, m->top + i);
    const rect_t way = { MENU_W - EDGE - 10, LIST_Y, 6, h };                // how far down the list this is
    back(g, way);
    if (n > ROWS) {
        const int bar = h * ROWS / n > 30 ? h * ROWS / n : 30;
        gfx_fill(g, way, 0x28292c);
        gfx_fill(g, (rect_t){ way.x, way.y + (h - bar) * m->top / (n - ROWS), way.w, bar }, SOFT);
    }
    char s[48] = "";
    if (m->files->count) snprintf(s, sizeof s, "%d of %d%s", m->item + 1, n, m->files->more ? " (not all)" : "");
    const rect_t at = { 780, HEAD_Y, MENU_W - EDGE - LOGO_W - 30 - 780, HEAD_H };
    back(g, at);
    gfx_text(g, at, FONT_SMALL, ALIGN_RIGHT, SOFT, s);
}

static void draw_foot(menu_t *m)
{
    static const char *const hints[] = { "A", "Play", CH_LEFT " " CH_RIGHT, "Letter", "B", "Close", NULL };
    static const char *const no_hints[] = { "A", "Look again", "B", "Close", NULL };
    draw_hints(&m->page, rows(m) ? hints : no_hints, rows(m) ? m->message : NULL);
}

static void draw_games(menu_t *m)
{
    gfx_t *g = &m->page;
    draw_head(g, ICON_PLAY, m->folder[m->root] && (int)strlen(m->folder) != m->home ? strrchr(m->folder, '/') + 1 : extra(m) ? "Games" : "SD card");
    if (rows(m)) {
        draw_letters(m);
        draw_list(m);
    }
    if (!m->files->count)
        gfx_text(g, (rect_t){ 0, 300, MENU_W, 80 }, FONT_BIG, ALIGN_CENTRE, SOFT, m->message ? m->message : "No games in here");
    draw_foot(m);
}

static void go_to(menu_t *m, int row)       // and keep it in the middle, where there is list on both sides
{
    const int n = rows(m);
    m->item = row < 0 ? 0 : row >= n ? (n ? n - 1 : 0) : row;
    m->top = m->item - ROWS / 2;
    if (m->top > n - ROWS) m->top = n - ROWS;
    if (m->top < 0) m->top = 0;
}

static void open_folder(menu_t *m, const char *from)    // m->folder has changed. from: the folder just left, or NULL
{
    m->message = files_read(m->files, m->folder) ? NULL : "Cannot read the SD card";
    int row = m->files->count ? extra(m) : 0;
    for (int i = 0; from && i < m->files->count; i++)
        if (!strcmp(m->files->name[i], from)) row = i + extra(m);
    go_to(m, row);
}

void menu_games(menu_t *m, const char *root, const char *start, const char *problem)
{
    m->view = MENU_GAMES;
    m->message = problem;
    m->root = strlen(root);
    m->home = strlen(start);
    if (problem) {
        m->files->count = 0;
        snprintf(m->folder, sizeof m->folder, "%s", root);      // the next card may be another one
        go_to(m, 0);
    } else if (m->folder[0] && m->folder[m->root] && files_read(m->files, m->folder)) {
        go_to(m, m->item);                                      // as it was
    } else {
        snprintf(m->folder, sizeof m->folder, "%s", start);
        open_folder(m, NULL);
        if (m->message) {                                       // there is no such folder on this card
            snprintf(m->folder, sizeof m->folder, "%s", root);
            open_folder(m, NULL);
        }
    }
    draw_games(m);
}

bool menu_path(const menu_t *m, char *out, int size)
{
    return snprintf(out, size, "%s/%s", m->folder, m->files->name[m->item - extra(m)]) < size;
}

void menu_loaded(menu_t *m, const char *problem)
{
    m->message = problem;
    if (problem) draw_games(m);
    else m->view = MENU_CLOSED;
}

static menu_action_t up_a_folder(menu_t *m)
{
    char from[sizeof m->folder];
    char *last = strrchr(m->folder, '/');
    strcpy(from, last + 1);
    *last = 0;
    open_folder(m, from);
    draw_games(m);
    return MENU_NOTHING;
}

static menu_action_t games_key(menu_t *m, menu_key_t key)
{
    const int n = rows(m), now = m->item;
    if (key == MENU_KEY_BACK) {
        if ((int)strlen(m->folder) > m->home) return up_a_folder(m);    // the way it came
        m->view = MENU_CLOSED;
        return MENU_NOTHING;
    }
    if (!n) return key == MENU_KEY_OK ? MENU_OPEN_GAMES : MENU_NOTHING;
    if (key == MENU_KEY_OK) {
        const int i = now - extra(m);
        if (i < 0) return up_a_folder(m);
        if (files_kind(m->files, i) != FILE_FOLDER) return MENU_LOAD;
        const int length = strlen(m->folder);
        if (snprintf(m->folder + length, sizeof m->folder - length, "/%s", m->files->name[i]) >= (int)sizeof m->folder - length) {
            m->folder[length] = 0;
            m->message = "That name is too long";
        } else {
            open_folder(m, NULL);
        }
        draw_games(m);
        return MENU_NOTHING;
    }
    int to = now;
    const int letter = letter_of(m, now);
    if (key == MENU_KEY_UP) to = now ? now - 1 : n - 1;
    if (key == MENU_KEY_DOWN) to = now < n - 1 ? now + 1 : 0;
    if (key == MENU_KEY_RIGHT) {                            // the next letter's first, at the end the last of all
        while (to < n && letter_of(m, to) == letter) to++;
        if (to == n) to = n - 1;
    }
    if (key == MENU_KEY_LEFT) {                             // this letter's first, then that of the one before
        while (to > 0 && letter_of(m, to - 1) == letter) to--;
        if (to == now && to > 0)
            for (const int before = letter_of(m, --to); to > 0 && letter_of(m, to - 1) == before;) to--;
    }
    const int top = m->top;
    go_to(m, to);
    if (m->message) {
        m->message = NULL;
        draw_foot(m);
    }
    if (letter_of(m, m->item) != letter) draw_letters(m);
    if (m->top != top || n > ROWS) {
        draw_list(m);
    } else {
        draw_line(m, now);
        draw_line(m, m->item);
    }
    return MENU_NOTHING;
}

// ---- The buttons

static menu_action_t bar_key(menu_t *m, menu_key_t key)
{
    const int was = m->button;
    const bool was_sure = m->sure;
    m->sure = false;
    if (key == MENU_KEY_BACK) {
        m->view = MENU_CLOSED;
    } else if (key == MENU_KEY_LEFT || key == MENU_KEY_RIGHT) {
        m->button = (was + (key == MENU_KEY_LEFT ? BAR_BUTTONS - 1 : 1)) % BAR_BUTTONS;
        draw_bar_button(m, was);
        draw_bar_button(m, m->button);
    } else if (key == MENU_KEY_OK && was == RESET && !was_sure) {       // it asks first
        m->sure = true;
        draw_bar_button(m, RESET);
    } else if (key == MENU_KEY_OK) {
        m->view = MENU_CLOSED;
        if (was == SETTINGS) {
            m->view = MENU_SETTINGS;
            m->row = 0;
            draw_settings(m);
        }
        return was == GAMES ? MENU_OPEN_GAMES : was == RESET ? MENU_RESET : MENU_NOTHING;
    } else if (was_sure) {
        draw_bar_button(m, RESET);
    }
    return MENU_NOTHING;
}

menu_action_t menu_key(menu_t *m, menu_key_t key)
{
    if (m->view == MENU_CLOSED) {
        if (key != MENU_KEY_MENU) return MENU_NOTHING;
        m->sure = false;
        m->button = 0;
        draw_bar(m);
        m->view = MENU_BAR;
        return MENU_NOTHING;
    }
    if (key == MENU_KEY_MENU) {
        m->view = MENU_CLOSED;
        return MENU_NOTHING;
    }
    return m->view == MENU_BAR ? bar_key(m, key) : m->view == MENU_SETTINGS ? settings_key(m, key) : games_key(m, key);
}

void menu_init(menu_t *m, uint16_t *bar, uint16_t *page, files_t *files)
{
    *m = (menu_t){ .bar = { bar, MENU_W, MENU_BAR_H }, .page = { page, MENU_W, MENU_PAGE_H }, .files = files };
}
