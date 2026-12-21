/* Court background and text. The display shows 20 × 18 tiles out of a 32 × 32 map. Each
 * entry selects an 8 × 8 pattern in VRAM. Updating one pattern changes every occurrence at
 * once. See sprites.c and objects.s for the actors. */
#include <gb/gb.h>
#include <gb/metasprites.h>
#include <gb/cgb.h>
#include "beach.h"
#include "video.h"
#include "art.h"
#include "language.h"
#include "sky.h"

static uint8_t text_line[20];
static const uint8_t banner_map[] = {BANNER,      BANNER + 1,  BANNER + 2,  BANNER + 3,
                                     BANNER + 4,  BANNER + 5,  BANNER + 6,  BANNER + 7,
                                     BANNER + 8,  BANNER + 9,  BANNER + 10, BANNER + 11,
                                     BANNER + 12, BANNER + 13, BANNER + 14, BANNER + 15};
static Beach beach;
static uint8_t displayed_wave, displayed_cloud, footer_on;

/* Court updates run with audio and scanline interrupts enabled. An interrupt
 * between reading STAT and writing to VRAM can delay a store until the LCD
 * owns the bus again. The LCD then drops the byte.
 *
 * Only mask interrupts around one test and two writes. STAT bit 1 is clear
 * during HBlank and VBlank. Even at the very end of HBlank, the next 80
 * T-cycles of OAM search still allow VRAM writes. Both writes finish within
 * 56 T-cycles of reading STAT. Let interrupts run between failed attempts
 * too, so the timer can keep streaming audio. Call with IME on.
 */
// clang-format off
static void write_pairs(uint8_t *dest, const uint8_t *source, uint8_t pairs) __sdcccall(0) __naked {
    (void)dest;
    (void)source;
    (void)pairs;
    __asm
        ; Stack arguments start after the saved BC and the return address.
        push bc
        ldhl sp,#4
        ld a,(hl+)
        ld e,a
        ld a,(hl+)
        ld d,a
        ld a,(hl+)
        ld c,a
        ld a,(hl+)
        ld b,(hl)
        ld h,a
        ld l,c
        jr check_lcd
retry_pair:
        ei
        nop
check_lcd:
        di
        ldh a,(_STAT_REG)
        and #2
        jr nz,retry_pair
        ld a,(hl+)
        ld (de),a
        inc de
        ld a,(hl+)
        ld (de),a
        ei
        inc de
        dec b
        jr nz,check_lcd
        pop bc
        ret
    __endasm;
}
// clang-format on

/* All changing patterns use IDs 0..127 at $9000. The court map at $9800
 * has a stride of 32. Each live row update spans an even number of tiles. */
#define WRITE_PATTERNS(first, count, src)                                                          \
    write_pairs((uint8_t *)(0x9000u + (first) * 16u), (src), (count) * 8)
#define WRITE_ROW(x, y, width, src)                                                                \
    write_pairs((uint8_t *)(0x9800u + (y) * 32u + (x)), (src), (width) / 2)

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
        WRITE_PATTERNS(OCEAN, 6, surf + (uint16_t)level * 96u);
    } else if (displayed_cloud != puff) {
        displayed_cloud = puff;
        WRITE_PATTERNS(PUFF, 6, clouds + (uint16_t)puff * 96u);
    }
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
        SWITCH_ROM(2);
        set_bkg_attributes(0, 0, 20, 18, settings_attr);
    }
    SWITCH_ROM(UI_BANK);
    set_bkg_data(0, *UI_SETTINGS_COUNT, UI_SETTINGS);
    set_bkg_tiles(0, 0, 20, 18, UI_SETTINGS_MAP);
    SWITCH_ROM(1);
}
/* A banner uses 8 × 2 patterns. Only the first upload needs to change the map and lock the
 * scrolling band. Restore rows (6,5) and (6,6) from the plain court to hide it. */
void banner(uint8_t id) {
    if (id) {
        SWITCH_ROM(UI_BANK);
        WRITE_PATTERNS(BANNER, 16, UI_BANNERS + ((uint16_t)(id - 1u) << 8));
        SWITCH_ROM(1);
        if (!wind_locked) {
            wind_locked = 1;
            WRITE_ROW(6, 5, 8, banner_map);
            WRITE_ROW(6, 6, 8, banner_map + 8);
        }
    } else if (wind_locked) {
        WRITE_ROW(6, 5, 8, &scene[5 * 20 + 6]);
        WRITE_ROW(6, 6, 8, &scene[6 * 20 + 6]);
        wind_locked = 0;
    }
}
static void score_tiles(uint8_t x, const uint8_t *tiles) {
    WRITE_ROW(x, 0, 2, tiles);
    WRITE_ROW(x, 1, 2, tiles + 2);
}

/* Each side owns its units digit. The only possible tens digit is 1, so both sides share
 * its four patterns. Insert it when the score reaches ten. */
void points(uint8_t side, uint8_t score) {
    uint8_t x = side ? 17 : 2;
    uint8_t idx = side ? COUNTER + 8 : COUNTER + 4;
    if (score >= 10) {
        if (score == 10) {
            const uint8_t one[] = {COUNTER, COUNTER + 1, COUNTER + 2, COUNTER + 3};
            score_tiles(x - 2, one);
        }
        score -= 10;
    }
    if (!score) {
        uint8_t data[4] = {idx, idx + 1, idx + 2, idx + 3};
        score_tiles(x, data);
    }
    WRITE_PATTERNS(idx, 4, digits + ((uint16_t)score << 6));
}
void no_points(void) {
    score_tiles(2, scene);
    score_tiles(17, scene);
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
    set_bkg_data(BANNER, 128 - BANNER, bg_tiles + 16 * BANNER);
    set_bkg_data(BG_CONT, BG_COUNT - 128, bg_tiles + 2048);
#else
    set_bkg_data(BANNER, BG_COUNT - BANNER, bg_tiles + 16 * BANNER);
#endif
    /* Reserve the same 25 glyphs in VRAM for every alphabet. During
     * rallies the court and actors stay in bank 1 regardless of language. */
    SWITCH_ROM(UI_BANK);
    set_bkg_data(HUD, BANNER - HUD, UI_ALPHABET);
    SWITCH_ROM(1);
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
    if (id == CLEAR_FOOTER) {
        if (footer_on) {
            WRITE_ROW(0, 17, 20, scene + 17 * 20);
            footer_on = 0;
        }
        return;
    }
    footer_on = 1;
    SWITCH_ROM(UI_BANK);
    WRITE_ROW(0, 17, 20, UI_MESSAGES + (id - 1) * 20);
    SWITCH_ROM(1);
}
