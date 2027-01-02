// The menu on the PC: menu_run ROOT START KEYS. Keys: u d l r, o (OK), b (back), m (menu), and s saves what is on show as shot_N.ppm.
// Says what it asks for
#include "../../main/menu.h"
#include "../../main/settings.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint16_t bar[MENU_W * MENU_BAR_H], page[MENU_W * MENU_PAGE_H];
static files_t files;
static menu_t m;

static uint8_t *whole(const char *path)
{
    FILE *f = fopen(path, "rb");
    uint8_t *p = malloc(1 << 20);
    if (!f || !fread(p, 1, 1 << 20, f)) exit(2);
    fclose(f);
    return p;
}

int main(int argc, char **argv)
{
    if (argc < 6) return 2;
    gfx_init(whole(argv[4]), whole(argv[5]));
    settings_defaults();
    menu_init(&m, bar, page, &files);
    int shots = 0;
    for (const char *k = argv[3]; *k; k++) {
        if (*k == 's') {
            char name[32];
            sprintf(name, "shot_%d.ppm", shots++);
            FILE *f = fopen(name, "wb");
            const gfx_t *g = m.view == MENU_BAR ? &m.bar : &m.page;
            fprintf(f, "P6 %d %d 255\n", g->w, g->h);
            for (int i = 0; i < g->w * g->h; i++) {
                const int c = g->px[i];
                const uint8_t rgb[3] = { (c >> 11) * 255 / 31, (c >> 5 & 63) * 255 / 63, (c & 31) * 255 / 31 };
                fwrite(rgb, 1, 3, f);
            }
            fclose(f);
            printf("%s: view %d\n", name, m.view);
            continue;
        }
        static const char keys[] = "udlrobm";
        const char *at = strchr(keys, *k);
        if (!at) return 2;
        char path[600];
        switch (menu_key(&m, (menu_key_t)(at - keys))) {
        case MENU_OPEN_GAMES: menu_games(&m, argv[1], argv[2], argv[1][0] ? NULL : "No SD card"); break;
        case MENU_LOAD: printf("load %s\n", menu_path(&m, path, sizeof path) ? path : "?"); menu_loaded(&m, NULL); break;
        case MENU_RESET: printf("reset\n"); break;
        default: break;
        }
    }
    return 0;
}
