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
    u8 hurt_timer;
    bool active;
} Enemy;

Sprite* player;
Map* bg_map = NULL;
s16 px = 36, py = 136;
s16 camera_x = 0;
s16 level_length = 960;
s16 hp = 100;
u16 invuln_timer = 0;
bool facing_left = FALSE;
u8 current_anim = ANIM_IDLE;
u8 anim_frame = 0;
u8 anim_tick = 0;
u8 action_lock = 0;
u8 current_stage = 0;
bool is_paused = FALSE;

u16 stage_palette[64];
u16 dim_palette[64];

Bullet bullets[MAX_BULLETS];
Enemy enemies[MAX_ENEMIES];

void update_hud() {
    char buf[32];
    if (hp < 0) hp = 0;
    sprintf(buf, "HP: %3d%%  LVL:%d/3", hp, current_stage + 1);
    VDP_setTextPalette(PAL1);
    VDP_drawText(buf, 1, 1);
}

void build_dim_palette() {
    for (u8 i = 0; i < 64; i++) {
        u16 c = stage_palette[i];
        u16 r = (c & 0x000E) >> 1;
        u16 g = (c & 0x00E0) >> 1;
        u16 b = (c & 0x0E00) >> 1;
        dim_palette[i] = (b & 0x0E00) | (g & 0x00E0) | (r & 0x000E);
    }
    dim_palette[16 + 15] = 0x000E;
}

void clear_entities() {
    for (u8 i = 0; i < MAX_BULLETS; i++) {
        bullets[i].active = FALSE;
        if (bullets[i].spr) SPR_setVisibility(bullets[i].spr, HIDDEN);
    }
    for (u8 i = 0; i < MAX_ENEMIES; i++) {
        enemies[i].active = FALSE;
        if (enemies[i].spr) {
            SPR_releaseSprite(enemies[i].spr);
            enemies[i].spr = NULL;
        }
    }
}

void load_stage(u8 stage) {
    clear_entities();
    camera_x = 0;
    px = 36;
    py = 136;

    if (bg_map != NULL) {
        MEM_free(bg_map);
        bg_map = NULL;
    }

    VDP_setHorizontalScroll(BG_B, 0);
    VDP_clearPlane(BG_B, TRUE);
    VDP_clearPlane(BG_A, TRUE);

    if (stage == 0) {
        // 1280px wide panorama of all 5 Yokohama photos (scrolls from 0 to 960px)
        level_length = 960;
        memcpy(&stage_palette[0], pal_city.data, 16 * sizeof(u16));
        PAL_setPalette(PAL0, pal_city.data, DMA);
        VDP_loadTileSet(&ts_city, TILE_USER_INDEX, DMA);
        bg_map = MAP_create(&map_city, BG_B, TILE_ATTR_FULL(PAL0, FALSE, FALSE, FALSE, TILE_USER_INDEX));
        MAP_scrollTo(bg_map, 0, 0);
    } else {
        level_length = 1280;
        const Image* bg_img = (stage == 1) ? &bg_shop : &bg_yokohama;
        memcpy(&stage_palette[0], bg_img->palette->data, 16 * sizeof(u16));
        PAL_setPalette(PAL0, bg_img->palette->data, DMA);
        VDP_drawImageEx(BG_B, bg_img, TILE_ATTR_FULL(PAL0, FALSE, FALSE, FALSE, TILE_USER_INDEX), 0, 0, FALSE, TRUE);
        VDP_drawImageEx(BG_B, bg_img, TILE_ATTR_FULL(PAL0, FALSE, FALSE, FALSE, TILE_USER_INDEX), 40, 0, FALSE, TRUE);
    }

    update_hud();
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
            enemies[i].x = 320;
            enemies[i].y = y;
            enemies[i].vx = (type == 0) ? -2 : -1;
            enemies[i].type = type;
            enemies[i].timer = 0;
            enemies[i].hurt_timer = 0;
            if (enemies[i].spr) SPR_releaseSprite(enemies[i].spr);
            if (type == 0) {
                enemies[i].spr = SPR_addSprite(&spr_pick, 320, y, TILE_ATTR(PAL3, FALSE, FALSE, FALSE));
                SPR_setFrame(enemies[i].spr, random() & 3);
            } else {
                enemies[i].spr = SPR_addSprite(&spr_clerk, 320, y, TILE_ATTR(PAL3, FALSE, FALSE, FALSE));
            }
            break;
        }
    }
}

bool check_overlap(s16 ax1, s16 ay1, s16 ax2, s16 ay2, s16 bx1, s16 by1, s16 bx2, s16 by2) {
    return (ax1 < bx2) && (ax2 > bx1) && (ay1 < by2) && (ay2 > by1);
}

void damage_player(s16 dmg) {
    if (invuln_timer > 0) return;
    hp -= dmg;
    invuln_timer = 45;
    if (hp <= 0) {
        hp = 100;
        current_stage = 0;
        load_stage(current_stage);
    } else {
        update_hud();
    }
}

int main() {
    VDP_setScreenWidth320();
    VDP_setPlaneSize(128, 32, TRUE);
    SPR_init();

    PAL_setPalette(PAL1, spr_cat.palette->data, DMA);
    PAL_setPalette(PAL2, spr_proj.palette->data, DMA);
    PAL_setPalette(PAL3, spr_clerk.palette->data, DMA);

    memcpy(&stage_palette[16], spr_cat.palette->data, 16 * sizeof(u16));
    memcpy(&stage_palette[32], spr_proj.palette->data, 16 * sizeof(u16));
    memcpy(&stage_palette[48], spr_clerk.palette->data, 16 * sizeof(u16));
    stage_palette[16 + 15] = 0x0EEE;
    PAL_setColor(16 + 15, 0x0EEE);

    load_stage(0);

    player = SPR_addSprite(&spr_cat, px, py, TILE_ATTR(PAL1, FALSE, FALSE, FALSE));
    SPR_setAnimAndFrame(player, ANIM_IDLE, 0);

    for (u8 i = 0; i < MAX_BULLETS; i++) {
        bullets[i].active = FALSE;
        bullets[i].spr = SPR_addSprite(&spr_proj, -32, -32, TILE_ATTR(PAL2, FALSE, FALSE, FALSE));
        SPR_setVisibility(bullets[i].spr, HIDDEN);
    }

    u16 spawn_clock = 0;
    u16 prev_joy = 0;

    while(1) {
        u16 joy = JOY_readJoypad(JOY_1);
        u16 pressed = joy & ~prev_joy;
        prev_joy = joy;

        if (pressed & BUTTON_START) {
            is_paused = !is_paused;
            if (is_paused) {
                build_dim_palette();
                PAL_setPalette(PAL0, &dim_palette[0], DMA);
                PAL_setPalette(PAL1, &dim_palette[16], DMA);
                PAL_setPalette(PAL2, &dim_palette[32], DMA);
                PAL_setPalette(PAL3, &dim_palette[48], DMA);
                VDP_setTextPalette(PAL1);
                VDP_drawText("PAUSE", 17, 13);
            } else {
                PAL_setPalette(PAL0, &stage_palette[0], DMA);
                PAL_setPalette(PAL1, &stage_palette[16], DMA);
                PAL_setPalette(PAL2, &stage_palette[32], DMA);
                PAL_setPalette(PAL3, &stage_palette[48], DMA);
                VDP_clearText(17, 13, 5);
                update_hud();
            }
        }

        if (is_paused) {
            SYS_doVBlankProcess();
            continue;
        }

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
                } else {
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
            }
        }

        if (camera_x >= level_length && px >= 250) {
            current_stage = (current_stage + 1) % 3;
            load_stage(current_stage);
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
                anim_frame = (20 - action_lock) / 5;
                if (anim_frame > 3) anim_frame = 3;
            } else if (current_anim == ANIM_SHOOT) {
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

        if (invuln_timer > 0) {
            invuln_timer--;
            SPR_setVisibility(player, (invuln_timer & 2) ? HIDDEN : VISIBLE);
        } else {
            SPR_setVisibility(player, VISIBLE);
        }

        SPR_setHFlip(player, facing_left);
        SPR_setAnimAndFrame(player, current_anim, anim_frame);
        SPR_setPosition(player, px, py);

        for (u8 i = 0; i < MAX_BULLETS; i++) {
            if (!bullets[i].active) continue;
            bullets[i].x += bullets[i].vx + scroll_delta;
            bullets[i].anim_tick++;

            if (bullets[i].type == 0) {
                SPR_setFrame(bullets[i].spr, (bullets[i].anim_tick >> 3) & 1);
            } else {
                u8 wframe = 2 + (bullets[i].anim_tick / 5);
                if (wframe > 4) wframe = 4;
                SPR_setFrame(bullets[i].spr, wframe);
            }

            bool hit = FALSE;
            for (u8 j = 0; j < MAX_ENEMIES; j++) {
                if (!enemies[j].active) continue;
                s16 ew = (enemies[j].type == 0) ? 16 : 48;
                s16 eh = (enemies[j].type == 0) ? 16 : 44;
                if (check_overlap(bullets[i].x, bullets[i].y, bullets[i].x + 20, bullets[i].y + 14,
                                  enemies[j].x + 4, enemies[j].y + 4, enemies[j].x + ew, enemies[j].y + eh)) {
                    hit = TRUE;
                    enemies[j].active = FALSE;
                    SPR_releaseSprite(enemies[j].spr);
                    enemies[j].spr = NULL;
                    break;
                }
            }

            if (hit || bullets[i].x > 328 || bullets[i].x < -24) {
                bullets[i].active = FALSE;
                SPR_setVisibility(bullets[i].spr, HIDDEN);
            } else {
                SPR_setPosition(bullets[i].spr, bullets[i].x, bullets[i].y);
            }
        }

        spawn_clock++;
        if (spawn_clock % 85 == 0) spawn_enemy(0, 128 + (random() % 42));
        if (spawn_clock % 165 == 0) spawn_enemy(1, 134);

        bool smash_active = (current_anim == ANIM_SMASH && action_lock > 0 && action_lock <= 10);
        s16 sx1 = facing_left ? (px - 12) : (px + 36);
        s16 sx2 = facing_left ? (px + 44) : (px + 92);
        s16 sy1 = py + 12;
        s16 sy2 = py + 64;

        s16 px1 = px + 22;
        s16 px2 = px + 54;
        s16 py1 = py + 12;
        s16 py2 = py + 60;

        for (u8 i = 0; i < MAX_ENEMIES; i++) {
            if (!enemies[i].active) continue;
            enemies[i].x += enemies[i].vx + scroll_delta;
            enemies[i].timer++;

            if (enemies[i].type == 1) {
                if ((enemies[i].timer % 60) > 40) SPR_setFrame(enemies[i].spr, 2);
                else SPR_setFrame(enemies[i].spr, (enemies[i].timer >> 3) & 1);
            }

            s16 ew = (enemies[i].type == 0) ? 14 : 44;
            s16 eh = (enemies[i].type == 0) ? 14 : 42;
            s16 ex1 = enemies[i].x + 2;
            s16 ey1 = enemies[i].y + 2;
            s16 ex2 = enemies[i].x + ew;
            s16 ey2 = enemies[i].y + eh;

            if (smash_active && check_overlap(sx1, sy1, sx2, sy2, ex1, ey1, ex2, ey2)) {
                enemies[i].active = FALSE;
                SPR_releaseSprite(enemies[i].spr);
                enemies[i].spr = NULL;
                continue;
            }

            if (check_overlap(px1, py1, px2, py2, ex1, ey1, ex2, ey2)) {
                damage_player((enemies[i].type == 0) ? 5 : 10);
                enemies[i].active = FALSE;
                SPR_releaseSprite(enemies[i].spr);
                enemies[i].spr = NULL;
                continue;
            }

            if (enemies[i].x < -64) {
                enemies[i].active = FALSE;
                SPR_releaseSprite(enemies[i].spr);
                enemies[i].spr = NULL;
            } else {
                SPR_setPosition(enemies[i].spr, enemies[i].x, enemies[i].y);
            }
        }

        SPR_update();
        SYS_doVBlankProcess();
    }
    return 0;
}
