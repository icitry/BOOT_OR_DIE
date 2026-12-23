#include "rules.h"

static void count_down(int32_t *ticks) {
    if (*ticks > 0) {
        --*ticks;
    }
}

static void tick_feedback(struct game *game) {
    struct hud *hud = &game->hud;

    count_down(&game->player.fire_cooldown);
    count_down(&hud->recoil);
    count_down(&hud->damage_flash);
    count_down(&hud->hit_flash);
    count_down(&hud->pickup_flash);
    count_down(&hud->empty_flash);
    count_down(&hud->shield_flash);
}

static void play_tick(struct game *game, input_bits input) {
    ++game->ticks;
    tick_feedback(game);

    if ((input & IN_USE) && open_door(game)) {
        update_navigation(game);
    }

    move_player(game, input);
    collect_pickups(game);

    if (game->ticks % 6 == 0) {
        update_navigation(game);
    }

    if (input & IN_FIRE) {
        fire_weapon(game);
    }

    update_boss(game);
    if (game->state == VICTORY) {
        return;
    }

    update_enemies(game);
    update_bolts(game);

    if (game->player.health <= 0) {
        game->state = DEAD;
        game->player.move_ticks = 0;
    }
}

static void toggle_overlays(struct game *game, input_bits input) {
    struct hud *hud = &game->hud;

    count_down(&hud->help_debounce);
    count_down(&hud->map_debounce);

    if ((input & IN_HELP) && !hud->help_debounce) {
        hud->help_visible = !hud->help_visible;
        hud->help_debounce = 10;
        game->player.move_ticks = 0;
    }

    if (!hud->help_visible && (input & IN_MAP) && !hud->map_debounce) {
        hud->map_visible = !hud->map_visible;
        hud->map_debounce = 10;
    }
}

static enum game_action menu_tick(struct game *game, input_bits input) {
    if (input & IN_NEW_MAP) {
        uint32_t seed = next_random(game);
        if (!game_init(game, seed)) {
            return GAME_ERROR;
        }
    } else if (input & IN_ENTER) {
        if (game->state == DEAD && !game_init(game, game->seed)) {
            return GAME_ERROR;
        }

        game->state = PLAYING;
    }

    return CONTINUE_GAME;
}

enum game_action game_tick(struct game *game, input_bits input) {
    if (input & IN_ESCAPE) {
        return START_WINDOWS;
    }

    toggle_overlays(game, input);
    if (game->hud.help_visible) {
        return CONTINUE_GAME;
    }

    switch (game->state) {
        case TITLE:
        case DEAD:
            return menu_tick(game, input);
        case PLAYING:
            play_tick(game, input);
            break;
        case VICTORY:
            if (++game->victory_ticks >= 60 || (input & IN_ENTER)) {
                return START_WINDOWS;
            }
            break;
    }

    return CONTINUE_GAME;
}
