#include "draw.h"

static void draw_heading(struct canvas *canvas, const char *title, uint32_t color) {
    const int32_t width = 286, height = 65, scale = 3;
    const int32_t left = (BOD_W - width) / 2, top = (VIEW_H - height) / 2;

    fill_rect(canvas, left, top, width, height, 0x141a24);
    fill_rect(canvas, left, top, width, 2, color);
    text_centered(canvas, BOD_W / 2, top + (height - FONT_HEIGHT * scale) / 2, title, color, scale);
}

static void draw_help(const struct game *game, struct canvas *canvas) {
    char seed[] = "SEED 00000000";
    for (int32_t digit = 0; digit < 8; ++digit) {
        seed[5 + digit] = "0123456789ABCDEF"[(game->seed >> ((7 - digit) * 4)) & 15u];
    }

    const int32_t center_x = BOD_W / 2;
    fill_rect(canvas, 20, 20, 280, 161, 0x141a24);
    fill_rect(canvas, 20, 20, 280, 2, 0xf2a544);
    text_centered(canvas, center_x, 31, "HELP", 0xf2a544, 2);

    text_centered(canvas, center_x, 56, "W/S OR UP/DOWN MOVE", 0xd8e6d9, 1);
    text_centered(canvas, center_x, 68, "A/D OR LEFT/RIGHT TURN", 0xd8e6d9, 1);
    text_centered(canvas, center_x, 80, "SPACE FIRE / E OPEN DOOR", 0xd8e6d9, 1);
    text_centered(canvas, center_x, 92, "M TOGGLE MAP / H CLOSE HELP", 0xd8e6d9, 1);
    text_centered(canvas, center_x, 104, "ESC START WINDOWS AT ANY TIME", 0x73eed2, 1);
    text_centered(canvas, center_x, 116, "ENTER START/RETRY / N NEW MAP", 0xd8e6d9, 1);

    text_centered(canvas, center_x, 131, "PICK UP HEALTH AND AMMO PACKS", 0x73eed2, 1);
    text_centered(canvas, center_x, 143, "CLEAR GUARDS TO BREAK BOSS SHIELD", 0xf2a544, 1);

    text_centered(canvas, center_x, 162, seed, 0x69868f, 1);
}

void draw_menu(const struct game *game, struct canvas *canvas) {
    switch (game->state) {
        case TITLE:
            draw_heading(canvas, "BOOT OR DIE", 0xf2a544);
            break;
        case DEAD:
            draw_heading(canvas, "BOOT DENIED", 0xcb7748);
            break;
        case VICTORY:
            draw_heading(canvas, "BOOT GRANTED", 0x73eed2);
            break;
        case PLAYING:
            break;
    }

    if (game->hud.help_visible) {
        draw_help(game, canvas);
    }
}
