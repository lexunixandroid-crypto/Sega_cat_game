#include <genesis.h>
#include "resources.h"

#define MAX_BULLETS 8
#define MAX_ENEMIES 6

typedef struct {
    Sprite* spr;
    s16 x, y;
    s16 vx;
    u8 type;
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
s16 px = 40, py = 140;
u8 anim_timer = 0;
u8 attack_timer = 0;
u8 current_stage = 0;

Bullet bullets[MAX_BULLETS];
Enemy enemies[MAX_ENEMIES];

void load_stage(u8 stage) {
    VDP_clearPlane(BG_B, TRUE);
    if (stage == 0) {
        PAL_setPalette(PAL0, bg_city.palette->data, DMA);
        VDP_drawImageEx(BG_B, &bg_city, TILE_ATTR_FULL(PAL0, FALSE, FALSE, FALSE, TILE_USER_INDEX), 0, 0, FALSE, TRUE);
    } else if (stage == 1) {
        PAL_setPalette(PAL0, bg_shop.palette->data, DMA);
        VDP_drawImageEx(BG_B, &bg_shop, TILE_ATTR_FULL(PAL0, FALSE, FALSE, FALSE, TILE_USER_INDEX), 0, 0, FALSE, TRUE);
    } else {
        PAL_setPalette(PAL0, bg_yokohama.palette->data, DMA);
        VDP_drawImageEx(BG_B, &bg_yokohama, TILE_ATTR_FULL(PAL0, FALSE, FALSE, FALSE, TILE_USER_INDEX), 0, 0, FALSE, TRUE);
    }
}

void spawn_bullet(u8 type) {
    for (u8 i = 0; i < MAX_BULLETS; i++) {
        if (!bullets[i].active) {
            bullets[i].active = TRUE;
            bullets[i].x = px + 48;
            bullets[i].y = py + 24;
            bullets[i].vx = (type == 0) ? 4 : 6;
            bullets[i].type = type;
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
                enemies[i].spr = SPR_addSprite(&spr_pick, 310, y, TILE_ATTR(PAL1, FALSE, FALSE, FALSE));
                SPR_setFrame(enemies[i].spr, random() & 3);
            } else {
                enemies[i].spr = SPR_addSprite(&spr_clerk, 310, y, TILE_ATTR(PAL1, FALSE, FALSE, FALSE));
            }
            break;
        }
    }
}

int main() {
    VDP_setScreenWidth320();
    SPR_init();

    PAL_setPalette(PAL1, spr_cat.palette->data, DMA);
    load_stage(0);

    player = SPR_addSprite(&spr_cat, px, py, TILE_ATTR(PAL1, FALSE, FALSE, FALSE));

    for (u8 i = 0; i < MAX_BULLETS; i++) {
        bullets[i].active = FALSE;
        bullets[i].spr = SPR_addSprite(&spr_proj, -32, -32, TILE_ATTR(PAL1, FALSE, FALSE, FALSE));
        SPR_setVisibility(bullets[i].spr, HIDDEN);
    }

    u16 spawn_clock = 0;

    while(1) {
        u16 joy = JOY_readJoypad(JOY_1);
        bool moving = FALSE;

        if (joy & BUTTON_LEFT && px > 8) { px -= 2; moving = TRUE; }
        if (joy & BUTTON_RIGHT && px < 240) { px += 2; moving = TRUE; }
        if (joy & BUTTON_UP && py > 110) { py -= 2; moving = TRUE; }
        if (joy & BUTTON_DOWN && py < 156) { py += 2; moving = TRUE; }

        if (attack_timer == 0) {
            if (joy & BUTTON_A) {
                attack_timer = 14;
                SPR_setFrame(player, 2);
            } else if (joy & BUTTON_B) {
                attack_timer = 10;
                spawn_bullet(0);
            } else if (joy & BUTTON_C) {
                attack_timer = 12;
                spawn_bullet(1);
            } else if (joy & BUTTON_START) {
                current_stage = (current_stage + 1) % 3;
                load_stage(current_stage);
                waitMs(200);
            }
        }

        if (attack_timer > 0) {
            attack_timer--;
            if (attack_timer == 7) SPR_setFrame(player, 3);
        } else if (moving) {
            anim_timer++;
            SPR_setFrame(player, (anim_timer >> 3) & 1);
        } else {
            SPR_setFrame(player, 0);
        }

        SPR_setPosition(player, px, py);

        for (u8 i = 0; i < MAX_BULLETS; i++) {
            if (bullets[i].active) {
                bullets[i].x += bullets[i].vx;
                if (bullets[i].x > 320) {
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
                enemies[i].x += enemies[i].vx;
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
