#include "draw.h"

#include <stddef.h>

void render_game(const struct game *game, struct canvas *canvas) {
    fixed depth[BOD_W];

    clear_canvas(canvas, 0x0d1521);
    render_world(game, canvas, depth);
    render_sprites(game, canvas, depth);

    if (game->state == PLAYING && game->hud.map_visible) {
        draw_minimap(game, canvas);
    }

    const struct enemy *boss = game->boss_awake ? find_boss(game) : NULL;
    if (boss &&
        fixed_abs(boss->x - game->player.x) + fixed_abs(boss->y - game->player.y) < 16 * ONE) {
        draw_boss_bar(boss, canvas);
    }

    draw_reticle(game, canvas);
    draw_weapon(game, canvas);

    if (game->hud.damage_flash) {
        draw_damage(game, canvas);
    }

    draw_notices(game, canvas);
    draw_status_bar(game, canvas);

    draw_menu(game, canvas);
}
