/* drawPlayersAndBall in view.js uses center coordinates. Apply the same 10/27 scale to
 * both axes, shift the court down 16 pixels and subtract half the sprite size. Hardware
 * sprite coordinates add another (+8,+16), even off screen.
 *
 *   Object        Size       X offset      Y offset
 *   Player       24 × 24      8-12         16+16-12
 *   Ball         16 × 16      8- 8         16+16- 8
 *   Spark         8 ×  8      8- 4         16+16- 4
 *
 * Object Attribute Memory (OAM) order determines which sprites survive a full scanline.
 * Each player takes three rows of 8 × 8 sprites. Background tiles never count against this
 * limit. */
#include <gb/gb.h>
#include <gb/metasprites.h>
#include "physics.h"
#include "video.h"
#include "art.h"

enum {
    LIVE_BALL = 0,
    LEFT_PLAYER = 4,
    RIGHT_PLAYER = 13,
    LEFT_SHADOW = 22,
    RIGHT_SHADOW = 24,
    BALL_SHADOW = 26,
    FIRST_TRAIL = 28,
    SECOND_TRAIL = 32,
    AFTER_EFFECTS = 36
};
enum { HYPER = 5, TRAIL = 6, FLASH = 7 };
enum { BALL_PAL = 1, TRAIL_PAL = 2, SHADOW_PAL = 3, FLASH_PAL = 4 };

/* First pose for each state, in atlas order. */
static const uint8_t frames[] = {0, 5, 10, 15, 17, 18, 23};

/* Interface to objects.s. obj_dst is a byte offset in the WRAM copy of OAM. tile_ptr
 * points into ROM bank 1. The audio interrupt restores that bank before returning. */
const uint8_t *tile_ptr;
uint8_t attr, obj_y, obj_x, obj_dst;
void put_player(void);
void put_orb(void);
void put_shadow(void);
static void draw_player(uint8_t slot, const Player *p, uint8_t flip) {
    uint8_t pose = frames[p->state] + p->frame;
    obj_dst = slot * 4;
    obj_x = scale[p->x] - 4;
    obj_y = scale[p->y] + 20;
    if (p->state == DIVE || p->state == DOWN) {
        flip = p->dive == -1;
    }
    attr = flip ? S_FLIPX : 0;
    if (pose > 27) {
        pose = 27;
    }
    /* The second index list reverses columns. S_FLIPX mirrors pixels within each column. */
    if (flip) {
        pose += 28;
    }
    tile_ptr = &poses[(uint16_t)pose * 9u];
    put_player();
}
#define ORB(slot, x, y, shape, pal)                                                                \
    do {                                                                                           \
        obj_dst = (slot) * 4;                                                                      \
        obj_x = scale[x];                                                                          \
        obj_y = scale[y] + 24;                                                                     \
        tile_ptr = balls + 4 * (shape);                                                            \
        attr = (pal);                                                                              \
        put_orb();                                                                                 \
    } while (0)
#define SHADOW(slot, x)                                                                            \
    do {                                                                                           \
        obj_dst = (slot) * 4;                                                                      \
        obj_x = scale[x];                                                                          \
        put_shadow();                                                                              \
    } while (0)
/* Five vertical spans can overload a line only where ALL overlap.
 * Dropping either player leaves 9 sprites, dropping one orb leaves 10.
 * Ground shadows start at OAM Y=134, one line below the lowest player,
 * and even the lowest ball ends at 132. Intersect half-open spans using
 * the OAM coordinates we just wrote. Include sprites that are offscreen
 * in X because the LCD still counts them. */
static uint8_t room_for_trail(uint8_t y) {
    uint8_t top = shadow_OAM[LEFT_PLAYER].y;
    uint8_t bottom = top + 24;
#define CLIP(start, height)                                                                        \
    do {                                                                                           \
        uint8_t t = (start);                                                                       \
        if (t > top)                                                                               \
            top = t;                                                                               \
        if (t + (height) < bottom)                                                                 \
            bottom = t + (height);                                                                 \
        if (top >= bottom)                                                                         \
            return 1;                                                                              \
    } while (0)
    CLIP(shadow_OAM[RIGHT_PLAYER].y, 24);
    CLIP(shadow_OAM[LIVE_BALL].y, 16);
    CLIP(shadow_OAM[FIRST_TRAIL].y, 16);
    CLIP(y, 16);
#undef CLIP
    return 0;
}

void draw(void) {
    draw_player(LEFT_PLAYER, &left, 0);
    draw_player(RIGHT_PLAYER, &right, 1);
    ORB(LIVE_BALL, ball.x, ball.y, ball.rot, BALL_PAL);
    tile_ptr = shade;
    obj_y = 134;
    attr = SHADOW_PAL;
    SHADOW(LEFT_SHADOW, left.x);
    SHADOW(RIGHT_SHADOW, right.x);
    SHADOW(BALL_SHADOW, ball.x);
    if (ball.power) {
        /* After a smash the two trail images pass through the impact position. Reuse those
         * slots for the flash. */
        if (ball.radius == 18) {
            ORB(FIRST_TRAIL, ball.prev, ball.py, FLASH, FLASH_PAL);
        } else {
            ORB(FIRST_TRAIL, ball.prev, ball.py, HYPER, BALL_PAL);
        }
        if (room_for_trail(scale[ball.oy] + 24)) {
            if (ball.radius == 16) {
                ORB(SECOND_TRAIL, ball.older, ball.oy, FLASH, FLASH_PAL);
            } else {
                ORB(SECOND_TRAIL, ball.older, ball.oy, TRAIL, TRAIL_PAL);
            }
        } else {
            hide_sprites_range(SECOND_TRAIL, AFTER_EFFECTS);
        }
    } else if (ball.radius >= 14) {
        ORB(FIRST_TRAIL, ball.fx, ball.fy, FLASH, FLASH_PAL);
        hide_sprites_range(SECOND_TRAIL, AFTER_EFFECTS);
    } else if (ball.radius > 2) {
        move_sprite(FIRST_TRAIL, scale[ball.fx] + 4, scale[ball.fy] + 28);
        set_sprite_tile(FIRST_TRAIL, glint[ball.radius > 8 ? 0 : ball.radius > 4 ? 1 : 2]);
        set_sprite_prop(FIRST_TRAIL, FLASH_PAL);
        hide_sprites_range(FIRST_TRAIL + 1, AFTER_EFFECTS);
    } else {
        hide_sprites_range(FIRST_TRAIL, AFTER_EFFECTS);
    }
    /* Commit the completed shadow table on the next VBlank. */
    ENABLE_OAM_DMA;
}
