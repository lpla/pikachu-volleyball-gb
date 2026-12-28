/* Court background and text. The display shows 20 × 18 tiles out of a 32 × 32 map. Each
 * entry selects an 8 × 8 pattern in VRAM. Updating one pattern changes every occurrence at
 * once. See sprites.c and objects.s for the actors. */
#include <gb/gb.h>
#include <gb/metasprites.h>
#include <gb/cgb.h>
#include "beach.h"
#include "game.h"
#include "video.h"
#include "modes.h"
#include "art.h"
#include "language.h"
#include "sky.h"

/* The title and the court share the same 17 shade levels. Keep these
 * small tables in fixed ROM so DMG never needs the CGB palette bank. */
const uint8_t fade_grey[17] = {0xff, 0xff, 0xff, 0xfe, 0xfe, 0xfe, 0xfa, 0xfa, 0xf9,
                               0xf9, 0xf9, 0xe9, 0xe9, 0xe4, 0xe4, 0xe4, 0xe4};
const uint8_t fade_ink[17] = {0xfc, 0xfc, 0xfc, 0xfc, 0xfc, 0xfc, 0xf8, 0xf8, 0xf4,
                              0xf4, 0xf4, 0xe4, 0xe4, 0xe0, 0xe0, 0xe0, 0xe0};

/* VBlank only, with interrupts masked. A constant color needs no lookup
 * or staging. Clear all eight backgrounds and five object palettes. */
void black_screen(void) {
    if (_cpu == CGB_TYPE) {
        BCPS_REG = OCPS_REG = 0x80;
        // clang-format off
        __asm
            xor a
            ld c,#0x69
            ld b,#8
00951$:
            .rept 8
                ldh (c),a
            .endm
            dec b
            jr nz,00951$
            ; As in copy_colors, play a due packet without mixing yet.
            ; One full VBlank line is enough for the final 40 zeroes.
            ldh a,(_IF_REG)
            and #4
            call nz,_play_due_wave
            ld c,#0x6b
            ldh a,(_LY_REG)
            sub #144
            cp #9
            jr nc,00953$
            xor a
            ld b,#5
00952$:
            .rept 8
                ldh (c),a
            .endm
            dec b
            jr nz,00952$
            jr 00955$
00953$:
            ld b,#20
00954$:
            ldh a,(_STAT_REG)
            and #2
            jr nz,00954$
            xor a
            ldh (c),a
            ldh (c),a
            dec b
            jr nz,00954$
00955$:
        __endasm;
        // clang-format on
    } else {
        BGP_REG = 0xff;
        OBP0_REG = OBP1_REG = 0xfc;
    }
}

static uint8_t text_line[20];
static const uint8_t banner_map[] = {BANNER,      BANNER + 1,  BANNER + 2,  BANNER + 3,
                                     BANNER + 4,  BANNER + 5,  BANNER + 6,  BANNER + 7,
                                     BANNER + 8,  BANNER + 9,  BANNER + 10, BANNER + 11,
                                     BANNER + 12, BANNER + 13, BANNER + 14, BANNER + 15};
static Beach beach;
static uint8_t displayed_wave, displayed_cloud, footer_on, visible_banner;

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
void write_pairs(uint8_t *dest, const uint8_t *source, uint8_t pairs) __sdcccall(0) __naked {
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

/* Use aligned eight-byte blocks for patterns. A banner must fit in
 * the 88 lines left after line 55. The clouds have an even earlier
 * deadline. Copy 3 + 3 + 2 bytes. INC E is safe within the block,
 * since only the last increment can cross a page. From the STAT read
 * to the third store costs 8 + 8 + 3 * (8 + 8) + 2 * 4 = 72 T-cycles,
 * within the 80 above. Call with IME on and a nonzero block count. */
// clang-format off
void write_blocks(uint8_t *dest, const uint8_t *source, uint8_t blocks) __sdcccall(0) __naked {
    (void)dest;
    (void)source;
    (void)blocks;
    __asm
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
next_block:
        ld c,#2
        jr block_three
retry_three:
        ei
        nop
block_three:
        di
        ldh a,(_STAT_REG)
        and #2
        jr nz,retry_three
        ld a,(hl+)
        ld (de),a
        inc e
        ld a,(hl+)
        ld (de),a
        inc e
        ld a,(hl+)
        ld (de),a
        ei
        inc e
        dec c
        jr nz,block_three
        jr block_two
retry_two:
        ei
        nop
block_two:
        di
        ldh a,(_STAT_REG)
        and #2
        jr nz,retry_two
        ld a,(hl+)
        ld (de),a
        inc e
        ld a,(hl+)
        ld (de),a
        ei
        inc de
        dec b
        jr nz,next_block
        pop bc
        ret
    __endasm;
}
// clang-format on

/* All changing patterns use IDs 0..127 at $9000. The court map at $9800
 * has a stride of 32. Each live row update spans an even number of tiles. */
#define WRITE_PATTERNS(first, count, src)                                                          \
    write_blocks((uint8_t *)(0x9000u + (first) * 16u), (src), (count) * 2)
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
        /* Rows 0..4 of all three upper tiles are always plain sky.
         * The last two rows are also sky. End the last contiguous
         * run early to avoid writing after the LCD has read them. */
        const uint8_t *shape = clouds + (uint16_t)puff * 96u;
        uint8_t *base = (uint8_t *)(0x9000u + PUFF * 16u);
        write_pairs(base + 10, shape + 10, 3);
        write_pairs(base + 26, shape + 26, 3);
        write_pairs(base + 42, shape + 42, 3);
        write_blocks(base + 48, shape + 48, 5);
        write_pairs(base + 88, shape + 88, 2);
    }
}

/* A legal VRAM write can still tear a picture if the LCD scans it
 * halfway through the upload. Score digits occupy lines 0..15 and
 * the start banner occupies 40..55. Sleep while the old image is being
 * displayed. The court already requests STAT interrupts at 16 and 56.
 * Test LY with interrupts masked so neither wakeup can be lost.
 * Never call with the LCD or court interrupts disabled. */
// clang-format off
static void after_line(uint8_t first_free) __naked {
    (void)first_free;
    __asm
        ld e,a
wait_for_line:
        di
        ldh a,(_LY_REG)
        cp #144
        jr nc,wait_display
        cp e
        jr nc,line_ready
wait_display:
        halt
        nop
        ei
        nop
        jr wait_for_line
line_ready:
        ei
        ret
    __endasm;
}
// clang-format on

/* The banner covers two rows of eight tiles. Several display refreshes can
 * see the same animation step. Upload a given size only once, and only
 * after the LCD has finished reading the old patterns. */
void banner(uint8_t id) {
    uint8_t previous = visible_banner;
    if (previous == id) {
        return;
    }
    if (id) {
        uint8_t offset = 0, blocks = 32;
        if (previous) {
            after_line(56);
        }
        SWITCH_ROM(UI_BANK);
        /* Only consecutive sizes can reuse the unchanged borders.
         * A first frame or a skipped size always gets a complete copy. */
        if (previous && id == previous + 1) {
            const uint8_t *span = UI_BANNER_SPANS + (id - 1) * 2;
            offset = span[0];
            blocks = span[1];
        }
        write_blocks((uint8_t *)(0x9000u + BANNER * 16u) + offset,
                     UI_BANNERS + ((uint16_t)(id - 1u) << 8) + offset, blocks);
        SWITCH_ROM(1);
        if (!previous) {
            after_line(56);
            WRITE_ROW(6, 5, 8, banner_map);
            WRITE_ROW(6, 6, 8, banner_map + 8);
        }
    } else {
        WRITE_ROW(6, 5, 8, &scene[5 * 20 + 6]);
        WRITE_ROW(6, 6, 8, &scene[6 * 20 + 6]);
    }
    visible_banner = id;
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
    if (LCDC_REG & LCDCF_ON) {
        after_line(16);
    }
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
/* The last four footer glyphs are only needed while waiting for the
 * cable or after a disconnect. During play they can label your side
 * without borrowing the tens digit in a game to fifteen. */
enum { MARKER = HUD + 21 };
static uint8_t marker_column(void) {
    return human_right ? (series == STORY ? 12 : 11) : 4;
}

void place_marker(const uint8_t *tiles) {
    static const uint8_t cells[] = {MARKER, MARKER + 1, MARKER + 2, MARKER + 3};
    WRITE_PATTERNS(MARKER, 4, tiles);
    WRITE_ROW(marker_column(), 0, 4, cells);
}

void clear_marker(void) {
    uint8_t x = marker_column();
    WRITE_ROW(x, 0, 4, scene + x);
    SWITCH_ROM(UI_BANK);
    WRITE_PATTERNS(MARKER, 4, UI_ALPHABET + 21 * 16);
    SWITCH_ROM(1);
}

/* Copy visible rows in pairs, skipping the twelve hidden columns. */
void field_rows(uint8_t y, uint8_t rows, const uint8_t *tiles) {
    while (rows--) {
        WRITE_ROW(0, y, 20, tiles);
        ++y;
        tiles += 20;
    }
}

void field_screen(void) {
    /* A local title selection has already faded to black. Switching
     * off the LCD would flash white before the court fades in. Keep it
     * scanning black during the upload. The Link lobby and the next
     * match of a series still use their own screen change. */
    if (screen != FADE || cpu_mask == HUMAN_PAIR) {
        DISPLAY_OFF;
    }
    sky(0);
    light(0);
    LCDC_REG = (LCDC_REG & LCDCF_ON) | LCDCF_WIN9C00 | LCDCF_BGON;
    hide_sprites_range(0, 40);
    /* Signed background addressing puts the first 128 patterns at $9000. The rest start at
     * BG_CONT in the space after the last object tile in $8800..$8fff. See remap in
     * tools/art.mjs. */
#if BG_COUNT > 128
    WRITE_PATTERNS(BANNER, 128 - BANNER, bg_tiles + 16 * BANNER);
    write_blocks((uint8_t *)(0x8000u + BG_CONT * 16u), bg_tiles + 2048, 2 * (BG_COUNT - 128));
#else
    WRITE_PATTERNS(BANNER, BG_COUNT - BANNER, bg_tiles + 16 * BANNER);
#endif
    /* Reserve the same 25 glyphs in VRAM for every alphabet. During
     * rallies the court and actors stay in bank 1 regardless of language. */
    SWITCH_ROM(UI_BANK);
    WRITE_PATTERNS(HUD, BANNER - HUD, UI_ALPHABET);
    SWITCH_ROM(1);
    beach_reset(&beach);
    displayed_cloud = displayed_wave = footer_on = visible_banner = 0;
    /* A tile occupies two 8-byte blocks. Split the sprite atlas in half
     * so each transfer takes OBJ_COUNT blocks and fits the 8-bit counter. */
    write_blocks((uint8_t *)0x8000u, obj_tiles, OBJ_COUNT);
    write_blocks((uint8_t *)(0x8000u + OBJ_COUNT * 8u), obj_tiles + OBJ_COUNT * 8u, OBJ_COUNT);
    field_rows(0, 18, scene);
    /* Fill the twelve initially hidden columns. Scrolling SCX then wraps through all 32
     * columns of sky without moving the rest of the court. */
    for (uint8_t j = 2; j < 10; j++) {
        for (uint8_t i = 0; i < 12; i++) {
            text_line[i] = scene[40];
        }
        if (j == 2 || j == 7) {
            WRITE_ROW(20, j, 12, sky_ext);
        } else {
            WRITE_ROW(20, j, 12, (j == 3 || j == 8) ? sky_ext + 12 : text_line);
        }
        if (_cpu == CGB_TYPE) {
            for (uint8_t i = 0; i < 12; i++) {
                text_line[i] = 0;
            }
            VBK_REG = 1;
            WRITE_ROW(20, j, 12, text_line);
            VBK_REG = 0;
        }
    }
    sky(1);
    if (_cpu == CGB_TYPE) {
        VBK_REG = 1;
        field_rows(0, 18, scene_attr);
        VBK_REG = 0;
    }
    if (beach_id != NOON) {
        set_scene();
    }
    points(0, 0);
    points(1, 0);
    if (series == STORY || (paired && cpu_mask != HUMAN_PAIR)) {
        mark_score();
    }
    SHOW_SPRITES;
}
/* Neither side can win while paused. Borrow only tiles 0..19 of
 * the message alphabet, keeping the side marker at 21..24 intact.
 * The strip is built off-screen before mapping it on the first pause
 * frame. Switching to the tip only replaces the pattern bytes. */
void pause_strip(const uint8_t *tiles) {
    static const uint8_t cells[] = {0,  1,  2,  3,  4,  5,  6,  7,  8,  9,
                                    10, 11, 12, 13, 14, 15, 16, 17, 18, 19};
    WRITE_PATTERNS(HUD, 20, tiles);
    if (!footer_on) {
        WRITE_ROW(0, 17, 20, cells);
        footer_on = PAUSE_LABEL;
    }
}

void footer(uint8_t id) {
    /* A disconnected cable replaces the pause prompt directly. It
     * needs the original letters just as much as the next rally. */
    if (footer_on == PAUSE_LABEL) {
        SWITCH_ROM(UI_BANK);
        WRITE_PATTERNS(HUD, 20, UI_ALPHABET);
        SWITCH_ROM(1);
    }
    if (id == CLEAR_FOOTER) {
        if (footer_on) {
            WRITE_ROW(0, 17, 20, scene + 17 * 20);
            footer_on = 0;
        }
        return;
    }
    footer_on = id;
    SWITCH_ROM(UI_BANK);
    WRITE_ROW(0, 17, 20, UI_MESSAGES + (id - 1) * 20);
    SWITCH_ROM(1);
}
