/* Court background and text. The display shows 20 × 18 tiles out of a 32 × 32 map. Each
 * entry selects an 8 × 8 pattern in VRAM. Updating one pattern changes every occurrence at
 * once. See sprites.c and objects.s for the actors. */
#include <gb/gb.h>
#include <gb/metasprites.h>
#include <gb/cgb.h>
#include "beach.h"
#include "video.h"
#include "art.h"
#include "sky.h"

static uint8_t text_line[20];
static const uint8_t banner_map[] = {BANNER,      BANNER + 1,  BANNER + 2,  BANNER + 3,
                                     BANNER + 4,  BANNER + 5,  BANNER + 6,  BANNER + 7,
                                     BANNER + 8,  BANNER + 9,  BANNER + 10, BANNER + 11,
                                     BANNER + 12, BANNER + 13, BANNER + 14, BANNER + 15};
static Beach beach;
static uint8_t displayed_wave, displayed_cloud, footer_on;

void beach_step(void) {
    /* A busy scoreboard, a banner or back-to-back 30 Hz steps can leave more than one
     * update pending. Simulate all of them and upload just the final image. When both
     * patterns change, the cloud can wait for the next free refresh. The upload is bounded
     * at 6 × 16 bytes. */
    while (beach_pending) {
        --beach_pending;
        beach_advance(&beach);
    }
    uint8_t level = wave_pattern(&beach);
    uint8_t puff = cloud_pattern(&beach);
    if (displayed_wave != level) {
        displayed_wave = level;
        set_bkg_data(OCEAN, 6, surf + (uint16_t)level * 96u);
    } else if (displayed_cloud != puff) {
        displayed_cloud = puff;
        set_bkg_data(PUFF, 6, clouds + (uint16_t)puff * 96u);
    }
}

/* Only menu strings up to 20 ASCII characters fit. Each letter is a one-byte tile index. */
void text_at(uint8_t x, uint8_t y, const char *s) {
    uint8_t n = 0;
    while (*s) {
        text_line[n++] = letters[(uint8_t)*s++];
    }
    set_bkg_tiles(x, y, n, 1, text_line);
}
void menu_screen(void) {
    DISPLAY_OFF;
    BGP_REG = 0xe4;
    LCDC_REG = LCDCF_WIN9C00 | LCDCF_BGON;
    sky(0);
    HIDE_SPRITES;
    hide_sprites_range(0, 40);
    if (_cpu == CGB_TYPE) {
        set_bkg_palette(0, 7, menu_pal);
        set_bkg_attributes(0, 0, 20, 18, title_attr);
    }
    set_bkg_data(0, TITLE_COUNT, title_tiles);
    set_bkg_tiles(0, 0, 20, 18, title);
    text_at(3, 9, "MODE");
    text_at(3, 11, "SPEED");
    text_at(3, 13, "POINTS");
    text_at(3, 15, "SOUND");
}
/* A banner uses 8 × 2 patterns. Only the first upload needs to change the map and lock the
 * scrolling band. Restore rows (6,5) and (6,6) from the plain court to hide it. */
void banner(uint8_t id) {
    if (id) {
        set_bkg_data(BANNER, 16, &banners[(uint16_t)(id - 1u) << 8]);
        if (!wind_locked) {
            wind_locked = 1;
            set_bkg_tiles(6, 5, 8, 2, banner_map);
        }
    } else if (wind_locked) {
        set_bkg_tiles(6, 5, 8, 1, &scene[5 * 20 + 6]);
        set_bkg_tiles(6, 6, 8, 1, &scene[6 * 20 + 6]);
        wind_locked = 0;
    }
}
/* Each side owns its units digit. The only possible tens digit is 1, so both sides share
 * its four patterns. Insert it when the score reaches ten. */
void points(uint8_t side, uint8_t score) {
    uint8_t x = side ? 17 : 2;
    uint8_t idx = side ? COUNTER + 8 : COUNTER + 4;
    if (score >= 10) {
        if (score == 10) {
            const uint8_t one[] = {COUNTER, COUNTER + 1, COUNTER + 2, COUNTER + 3};
            set_bkg_tiles(x - 2, 0, 2, 2, one);
        }
        score -= 10;
    }
    if (!score) {
        uint8_t data[4] = {idx, idx + 1, idx + 2, idx + 3};
        set_bkg_tiles(x, 0, 2, 2, data);
    }
    set_bkg_data(idx, 4, digits + ((uint16_t)score << 6));
}
void no_points(void) {
    set_bkg_tiles(2, 0, 2, 2, scene);
    set_bkg_tiles(17, 0, 2, 2, scene);
}
void field_screen(uint8_t target) {
    DISPLAY_OFF;
    BGP_REG = 0xe4;
    LCDC_REG = LCDCF_WIN9C00 | LCDCF_BGON;
    sky(0);
    HIDE_SPRITES;
    hide_sprites_range(0, 40);
    /* Signed background addressing puts the first 128 patterns at $9000. The rest start at
     * BG_CONT in the space after the last object tile in $8800..$8fff. See remap in
     * tools/art.mjs. */
#if BG_COUNT > 128
    set_bkg_data(0, 128, bg_tiles);
    set_bkg_data(BG_CONT, BG_COUNT - 128, bg_tiles + 2048);
#else
    set_bkg_data(0, BG_COUNT, bg_tiles);
#endif
    beach_reset(&beach);
    displayed_cloud = displayed_wave = footer_on = wind_locked = 0;
    set_sprite_data(0, OBJ_COUNT, obj_tiles);
    set_bkg_tiles(0, 0, 20, 18, scene);
    /* Fill the twelve initially hidden columns. Scrolling SCX then wraps through all 32
     * columns of sky without moving the rest of the court. */
    for (uint8_t j = 2; j < 10; j++) {
        for (uint8_t i = 0; i < 12; i++) {
            text_line[i] = scene[40];
        }
        if (j == 2 || j == 7) {
            set_bkg_tiles(20, j, 12, 1, sky_ext);
        } else {
            set_bkg_tiles(20, j, 12, 1, (j == 3 || j == 8) ? sky_ext + 12 : text_line);
        }
        if (_cpu == CGB_TYPE) {
            for (uint8_t i = 0; i < 12; i++) {
                text_line[i] = 0;
            }
            set_bkg_attributes(20, j, 12, 1, text_line);
        }
    }
    sky(1);
    if (_cpu == CGB_TYPE) {
        set_bkg_palette(0, 8, field_pal);
        set_sprite_palette(0, 5, sprite_pal);
        set_bkg_attributes(0, 0, 20, 18, scene_attr);
    }
    if (target) {
        points(0, 0);
        points(1, 0);
    }
    light(0);
    SHOW_SPRITES;
}
void footer(uint8_t id) {
    const char *s;
    switch (id) {
    case PAUSE_LABEL:
        s = "PAUSED SELECT - MENU";
        break;
    case LEFT_WINS:
        s = "      P1 WINS       ";
        break;
    case RIGHT_WINS:
        s = "      P2 WINS       ";
        break;
    case WAIT_LINK:
        s = "  WAITING FOR LINK  ";
        break;
    case LOST_LINK:
        s = "     LINK LOST      ";
        break;
    default:
        if (footer_on) {
            set_bkg_tiles(0, 17, 20, 1, scene + 17 * 20);
            footer_on = 0;
        }
        return;
    }
    for (uint8_t i = 0; i < 20; i++) {
        text_line[i] = hud[(uint8_t)s[i]];
    }
    footer_on = 1;
    set_bkg_tiles(0, 17, 20, 1, text_line);
}
