#include <genesis.h>
#include "resources.h"

#define MAX_BULLETS 8
#define MAX_ENEMIES 6

#define ANIM_IDLE  0
#define ANIM_RUN   1
#define ANIM_SMASH 2
#define ANIM_SHOOT 3

typedef struct {
    Sprite* spr;
    s16 x, y;
    s16 vx;
    u8 type;
    u8 anim_tick;
    bool active;
} Bullet;

typedef struct {
    Sprite* spr;
    s16 x, y;
    s16 vx;
    u8 type;
    u8 timer;
    bool active;
} Enemy;

Sprite* player;
Map* bg_map = NULL;
s16 px = 36, py = 136;
s16 camera_x = 0;
s16 level_length = 960;
bool facing_left = FALSE;
u8 current_anim = ANIM_IDLE;
u8 anim_frame = 0;
u8 anim_tick = 0;
u8 action_lock = 0;
u8 current_stage = 0;

Bullet bullets[MAX_BULLETS];
Enemy enemies[MAX_ENEMIES];

void load_stage(u8 stage) {
    camera_x = 0;
    px = 36;
    py = 136;

    if (bg_map != NULL) {
        MEM_free(bg_map);
        bg_map = NULL;
    }

    VDP_setHorizontalScroll(BG_B, 0);
    VDP_clearPlane(BG_B, TRUE);

    if (stage == 0) {
        level_length = 960;
        PAL_setPalette(PAL0, pal_city.data, DMA);
        VDP_loadTileSet(&ts_city, TILE_USER_INDEX, DMA);
        bg_map = MAP_create(&map_city, BG_B, TILE_ATTR_FULL(PAL0, FALSE, FALSE, FALSE, TILE_USER_INDEX));
        MAP_scrollTo(bg_map, 0, 0);
    } else if (stage == 1) {
        level_length = 1280;
        PAL_setPalette(PAL0, bg_shop.palette->data, DMA);
        VDP_drawImageEx(BG_B, &bg_shop, TILE_ATTR_FULL(PAL0, FALSE, FALSE, FALSE, TILE_USER_INDEX), 0, 0, FALSE, TRUE);
        VDP_drawImageEx(BG_B, &bg_shop, TILE_ATTR_FULL(PAL0, FALSE, FALSE, FALSE, TILE_USER_INDEX), 40, 0, FALSE, TRUE);
    } else {
        level_length = 1280;
        PAL_setPalette(PAL0, bg_yokohama.palette->data, DMA);
        VDP_drawImageEx(BG_B, &bg_yokohama, TILE_ATTR_FULL(PAL0, FALSE, FALSE, FALSE, TILE_USER_INDEX), 0, 0, FALSE, TRUE);
        VDP_drawImageEx(BG_B, &bg_yokohama, TILE_ATTR_FULL(PAL0, FALSE, FALSE, FALSE, TILE_USER_INDEX), 40, 0, FALSE, TRUE);
    }
}

void spawn_bullet(u8 type) {
    for (u8 i = 0; i < MAX_BULLETS; i++) {
        if (!bullets[i].active) {
            bullets[i].active = TRUE;
            bullets[i].x = facing_left ? (px - 8) : (px + 56);
            bullets[i].y = py + 24;
            bullets[i].vx = facing_left ? ((type == 0) ? -4 : -6) : ((type == 0) ? 4 : 6);
            bullets[i].type = type;
            bullets[i].anim_tick = 0;
            SPR_setHFlip(bullets[i].spr, facing_left);
            SPR_setAnimAndFrame(bullets[i].spr, 0, (type == 0) ? 0 : 2);
            SPR_setVisibility(bullets[i].spr, VISIBLE);
            break;
        }
    }
}

void spawn_enemy(u8 type, s16 y) {
    for (u8 i = 0; i < MAX_ENEMIES; i++) {
        if (!enemies[i].active) {
            enemies[i].active = TRUE;
            enemies[i].x = 310;
            enemies[i].y = y;
            enemies[i].vx = (type == 0) ? -2 : -1;
            enemies[i].type = type;
            enemies[i].timer = 0;
            if (enemies[i].spr) SPR_releaseSprite(enemies[i].spr);
            if (type == 0) {
                enemies[i].spr = SPR_addSprite(&spr_pick, 310, y, TILE_ATTR(PAL3, FALSE, FALSE, FALSE));
                SPR_setFrame(enemies[i].spr, random() & 3);
            } else {
                enemies[i].spr = SPR_addSprite(&spr_clerk, 310, y, TILE_ATTR(PAL3, FALSE, FALSE, FALSE));
            }
            break;
        }
    }
}

int main() {
    VDP_setScreenWidth320();
    VDP_setPlaneSize(128, 32, TRUE);
    SPR_init();

    PAL_setPalette(PAL1, spr_cat.palette->data, DMA);
    PAL_setPalette(PAL2, spr_proj.palette->data, DMA);
    PAL_setPalette(PAL3, spr_clerk.palette->data, DMA);
    load_stage(0);

    player = SPR_addSprite(&spr_cat, px, py, TILE_ATTR(PAL1, FALSE, FALSE, FALSE));
    SPR_setAnimAndFrame(player, ANIM_IDLE, 0);

    for (u8 i = 0; i < MAX_BULLETS; i++) {
        bullets[i].active = FALSE;
        bullets[i].spr = SPR_addSprite(&spr_proj, -32, -32, TILE_ATTR(PAL2, FALSE, FALSE, FALSE));
        SPR_setVisibility(bullets[i].spr, HIDDEN);
    }

    u16 spawn_clock = 0;

    while(1) {
        u16 joy = JOY_readJoypad(JOY_1);
        bool moving = FALSE;
        s16 scroll_delta = 0;

        if (action_lock == 0) {
            if (joy & BUTTON_LEFT) {
                moving = TRUE;
                facing_left = TRUE;
                if (px > 16) {
                    px -= 2;
                } else if (camera_x > 0) {
                    camera_x -= 2;
                    scroll_delta = 2;
                }
            }
            if (joy & BUTTON_RIGHT) {
                moving = TRUE;
                facing_left = FALSE;
                if (px < 140) {
                    px += 2;
                } else if (camera_x < level_length) {
                    camera_x += 2;
                    scroll_delta = -2;
                } else if (px < 236) {
                    px += 2;
                }
            }
            if (joy & BUTTON_UP && py > 106) {
                py -= 2;
                moving = TRUE;
            }
            if (joy & BUTTON_DOWN && py < 154) {
                py += 2;
                moving = TRUE;
            }

            if (joy & BUTTON_A) {
                current_anim = ANIM_SMASH;
                anim_frame = 0;
                anim_tick = 0;
                action_lock = 20;
            } else if (joy & BUTTON_B) {
                current_anim = ANIM_SHOOT;
                anim_frame = 0;
                anim_tick = 0;
                action_lock = 15;
                spawn_bullet(0);
            } else if (joy & BUTTON_C) {
                current_anim = ANIM_SHOOT;
                anim_frame = 0;
                anim_tick = 0;
                action_lock = 15;
                spawn_bullet(1);
            } else if (joy & BUTTON_START) {
                current_stage = (current_stage + 1) % 3;
                load_stage(current_stage);
                waitMs(200);
            }
        }

        if (current_stage == 0 && bg_map != NULL) {
            MAP_scrollTo(bg_map, camera_x, 0);
        } else {
            VDP_setHorizontalScroll(BG_B, -(camera_x & 319));
        }

        if (action_lock > 0) {
            action_lock--;
            anim_tick++;
            if (current_anim == ANIM_SMASH) {
                // 4 frames across 20 ticks (5 ticks per frame)
                anim_frame = (20 - action_lock) / 5;
                if (anim_frame > 3) anim_frame = 3;
            } else if (current_anim == ANIM_SHOOT) {
                // 3 frames across 15 ticks (5 ticks per frame)
                anim_frame = (15 - action_lock) / 5;
                if (anim_frame > 2) anim_frame = 2;
            }
        } else {
            u8 next_anim = moving ? ANIM_RUN : ANIM_IDLE;
            if (next_anim != current_anim) {
                current_anim = next_anim;
                anim_frame = 0;
                anim_tick = 0;
            } else {
                anim_tick++;
                if (current_anim == ANIM_IDLE) {
                    if (anim_tick >= 10) {
                        anim_tick = 0;
                        anim_frame = (anim_frame + 1) % 3;
                    }
                } else if (current_anim == ANIM_RUN) {
                    if (anim_tick >= 6) {
                        anim_tick = 0;
                        anim_frame = (anim_frame + 1) % 4;
                    }
                }
            }
        }

        SPR_setHFlip(player, facing_left);
        SPR_setAnimAndFrame(player, current_anim, anim_frame);
        SPR_setPosition(player, px, py);

        for (u8 i = 0; i < MAX_BULLETS; i++) {
            if (bullets[i].active) {
                bullets[i].x += bullets[i].vx + scroll_delta;
                bullets[i].anim_tick++;
                if (bullets[i].type == 0) {
                    // Alternate single note (0) and double note (1)
                    SPR_setFrame(bullets[i].spr, (bullets[i].anim_tick >> 3) & 1);
                } else {
                    // Grow wave: small (2) -> medium (3) -> big blast (4)
                    u8 wframe = 2 + (bullets[i].anim_tick / 5);
                    if (wframe > 4) wframe = 4;
                    SPR_setFrame(bullets[i].spr, wframe);
                }
                if (bullets[i].x > 328 || bullets[i].x < -24) {
                    bullets[i].active = FALSE;
                    SPR_setVisibility(bullets[i].spr, HIDDEN);
                } else {
                    SPR_setPosition(bullets[i].spr, bullets[i].x, bullets[i].y);
                }
            }
        }

        spawn_clock++;
        if (spawn_clock % 90 == 0) spawn_enemy(0, 130 + (random() % 40));
        if (spawn_clock % 170 == 0) spawn_enemy(1, 135);

        for (u8 i = 0; i < MAX_ENEMIES; i++) {
            if (enemies[i].active) {
                enemies[i].x += enemies[i].vx + scroll_delta;
                enemies[i].timer++;
                if (enemies[i].type == 1) {
                    if ((enemies[i].timer % 60) > 40) SPR_setFrame(enemies[i].spr, 2);
                    else SPR_setFrame(enemies[i].spr, (enemies[i].timer >> 3) & 1);
                }
                if (enemies[i].x < -48) {
                    enemies[i].active = FALSE;
                    SPR_releaseSprite(enemies[i].spr);
                    enemies[i].spr = NULL;
                } else {
                    SPR_setPosition(enemies[i].spr, enemies[i].x, enemies[i].y);
                }
            }
        }

        SPR_update();
        SYS_doVBlankProcess();
    }
    return 0;
}
