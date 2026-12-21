/* Title sequence in ROM bank 2. INTRO shows the studio mark, OPENING animates the title,
 * FRONT handles player selection and FADE dims the screen. See intro, menu and
 * afterMenuSelection in pikavolley.js.
 *
 * LCDC bit 4 selects $8000 or $9000 as the base for tile IDs 0..127. IDs 128..255 always
 * address $8800..$8fff. Write the animation into the hidden page, keep text in the shared
 * region, then flip a single bit to show the completed page. */
#pragma bank 2
#include <gb/gb.h>
#include <gb/cgb.h>
#include "video.h"
#include <gb/metasprites.h>
#include "front.h"
#include "game.h"
#include "probe.h"
#include "timing.h"
#include "link.h"
#include "sound.h"
#include "physics.h"
#include "sky.h"
#include "language.h"
#include "opening.inc"
uint8_t transition = NO_REQUEST;
static uint8_t prepared, pending_page, step_index, next_mask, link_selected, brightness,
    from_options;
static uint16_t page;
static uint32_t clock_phase;
static const uint8_t dmg_fade[17] = {0xff, 0xff, 0xff, 0xfe, 0xfe, 0xfe, 0xfa, 0xfa, 0xf9,
                                     0xf9, 0xf9, 0xe9, 0xe9, 0xe4, 0xe4, 0xe4, 0xe4};
static void shade(uint8_t level, uint8_t logo) {
    /* Each CGB palette holds four 16-bit colors. The precomputed ramps include both
     * endpoints. */
    if (brightness == level) {
        return;
    }
    brightness = level;
    if (_cpu == CGB_TYPE) {
        if (logo) {
            fade_colors(BG_INDEX, 24, logo_ramp + (uint16_t)level * 24u);
        } else if (screen == FADE && from_options) {
            fade_colors(BG_INDEX, 28, settings_ramp + (uint16_t)level * 28);
        } else {
            fade_colors(BG_INDEX, 32, front_ramp + ((uint16_t)level << 5));
        }
    } else {
        BGP_REG = dmg_fade[level];
    }
}
static void reset_display(void) {
    DISPLAY_OFF;
    LCDC_REG = LCDCF_WIN9C00 | LCDCF_BGON;
    sky(0);
    hide_sprites_range(0, 40);
    brightness = 255;
    BGP_REG = 0xe4;
    prepared = pending_page = 0;
    clock_phase = 0;
}
void boot_screen(void) BANKED {
    probe = SCREEN_LOADING;
    link_stop();
    music(0);
    paused = 0;
    screen = INTRO;
    step_index = 0;
    reset_display();
    uint8_t base[16];
    for (uint8_t i = 0; i < 16; i++) {
        base[i] = 255;
    }
    set_bkg_data(0, 1, base);
    fill_bkg_rect(0, 0, 20, 18, 0);
    if (_cpu == CGB_TYPE) {
        VBK_REG = 1;
        fill_bkg_rect(0, 0, 20, 18, 0);
        VBK_REG = 0;
    }
    load_mark();
    for (uint8_t i = 0; i < 36; i++) {
        set_bkg_tile_xy(7 + i % 6, 6 + i / 6, 1 + i);
    }
    shade(0, 1);
    DISPLAY_ON;
    probe = STUDIO_VISIBLE;
}
/* Only the attributes are shared by all translations. The tile IDs come
 * from the language bank because each alphabet has different duplicates. */
static void draw_choice(void) {
    choice_tiles(link_selected);
    if (_cpu == CGB_TYPE) {
        for (uint8_t row = 0; row < 4; ++row) {
            const uint8_t *colors =
                link_selected ? second_attr + row * 10 : front_attr + (9 + row) * 20 + 5;
            __critical {
                set_bkg_attributes(5, 9 + row, 10, 1, colors);
            }
        }
    }
}

static void enable_input(void) {
    idle = 0;
    link_selected = (play_mode == LINK_FIRST || play_mode == LINK_SECOND);
    screen = FRONT;
    probe = TITLE_INTERACTIVE;
}
static void show_title(uint8_t skip) {
    reset_display();
    page = skip ? FIRST_MENU_PAGE : 0;
    load_labels(skip);
    prepare_page(page);
    upload_page(LOAD_INITIAL);
    if (_cpu == CGB_TYPE) {
        set_bkg_attributes(0, 0, 20, 18, skip ? front_attr : opening_attr);
    }
    if (!skip) {
        set_bkg_tiles(0, 0, 20, 18, opening_map);
    }
    shade(skip ? 16 : 0, 0);
    if (skip) {
        enable_input();
        if (link_selected) {
            draw_choice();
        }
    } else {
        screen = OPENING;
        probe = TITLE_ANIMATING;
    }
    DISPLAY_ON;
}
void return_to_title(void) BANKED {
    probe = SCREEN_LOADING;
    music(0);
    show_title(1);
}

void fade_select(uint8_t mask) BANKED {
    next_mask = mask;
    step_index = 0;
    clock_phase = 0;
    pending_page = 0;
    from_options = (screen == MENU);
    brightness = 16;
    screen = FADE;
    if (audio <= EFFECTS_ONLY && mask != CPU_BOTH) {
        sample(S_PIKACHU);
    }
    probe = TITLE_FADING;
}
static void present_page(void) {
    if (pending_page) {
        LCDC_REG ^= LCDCF_BG8000;
        pending_page = 0;
        if (screen == OPENING && page <= 55) {
            if (_cpu == CGB_TYPE) {
                fade_colors(BG_INDEX, 16, intro_ramp + (page << 4));
            } else if (page <= 25) {
                shade((page * 16u) / 25u, 0);
            }
        }
    }
}
void front_frame(void) BANKED {
    present_page();
    if (screen != FADE && (edge & (J_LEFT | J_RIGHT))) {
        change_language(edge & J_RIGHT);
        /* Restart at the studio logo if the player wants the whole intro. */
        if (screen == INTRO) {
            boot_screen();
        } else {
            return_to_title();
        }
        return;
    }
    if (screen != FADE && (edge & J_SELECT)) {
        transition = OPEN_OPTIONS;
        return;
    }
    if (screen == INTRO || screen == OPENING) {
        if (edge & (J_START | J_A | J_B)) {
            show_title(1);
            return;
        }
    }
    if (screen == FRONT) {
        if (edge & J_B) {
            transition = OPEN_OPTIONS;
            return;
        }
        if (edge & (J_UP | J_DOWN)) {
            uint8_t next = !!(edge & J_DOWN);
            idle = 0;
            if (link_selected != next) {
                link_selected = next;
                play_mode = link_selected ? LINK_FIRST : HUMAN_LEFT;
                draw_choice();
                if (audio <= EFFECTS_ONLY) {
                    sample(S_PI);
                }
                return;
            }
        }
        if (edge & (J_START | J_A)) {
            if (link_selected) {
                transition = OPEN_OPTIONS;
                return;
            }
            fade_select(play_mode == HUMAN_RIGHT ? CPU_LEFT : CPU_RIGHT);
            return;
        }
        if (++idle >= TITLE_IDLE_REFRESHES) {
            fade_select(CPU_BOTH);
            return;
        }
    }
    /* Read buttons every refresh. The title still runs at 25 steps/s when a different
     * match speed is selected. Each step takes two or three refreshes.
     * Decode the next picture on the first spare refresh so that only
     * the upload remains when the next step is due. */
    if ((screen == OPENING || screen == FRONT) && !prepared && !audio_busy()) {
        uint16_t next = page + 1;
        prepare_page(next == OPENING_PAGES ? FIRST_MENU_PAGE : next);
        prepared = 1;
        clock_phase += NORMAL_INCREMENT;
        return;
    }
    clock_phase += NORMAL_INCREMENT;
    if (clock_phase < PHASE_LIMIT) {
        return;
    }
    clock_phase -= PHASE_LIMIT;
    if (screen == FADE) {
        ++step_index;
        if (step_index <= 15) {
            shade(16 - step_index, 0);
        }
        if (step_index == 16) {
            shade(0, 0);
        }
        if (step_index >= SELECTION_STEPS) {
            transition = next_mask + START_WITH_MASK;
        }
        return;
    }
    if (screen == INTRO) {
        if (++step_index >= STUDIO_STEPS) {
            show_title(0);
            return;
        }
        if (step_index <= 25) {
            shade((step_index * 16u) / 25u, 1);
        } else if (step_index >= 100 && step_index <= 124) {
            shade(((124 - step_index) * 16u) / 25u, 1);
        }
        return;
    }
    /* A page transfer masks interrupts for long enough to interrupt a sound. Let the
     * cursor sample finish before preparing another page. */
    if (!prepared || audio_busy()) {
        return;
    }
    /* Each tile needs one HBlank. If another interrupt delayed the main
     * loop, 126 transfers may cross the next VBlank. Keep this tick in
     * the accumulator and use the next refresh instead. At 25 Hz there
     * is always at least one spare refresh before the next page is due.
     * Sample LY once. In VBlank (144..153) the full next frame is free. */
    uint8_t line = LY_REG;
    if (line >= 8 && line < 144) {
        clock_phase += PHASE_LIMIT;
        return;
    }
    if (++page == OPENING_PAGES) {
        page = FIRST_MENU_PAGE;
    }
    if (screen == OPENING) {
        if (page == FIRST_MENU_PAGE) {
            show_title(1);
            return;
        }
    }
    prepared = 0;
    upload_page((LCDC_REG & LCDCF_BG8000) ? LOAD_9000 : LOAD_8000);
    pending_page = 1;
}
