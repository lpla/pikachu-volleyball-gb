/* Title sequence in ROM bank 2. INTRO shows the studio mark, OPENING animates the title,
 * FRONT handles player selection and FADE dims the screen. See intro, menu and
 * afterMenuSelection in pikavolley.js.
 *
 * LCDC bit 4 selects $8000 or $9000 as the base for tile IDs 0..127. IDs 128..255 always
 * address $8800..$8fff. Write the animation into the hidden page, keep text in the shared
 * region, then flip a single bit to show the completed page. */
#pragma bank 2
#include <gb/gb.h>
#include <string.h>
#include <gb/cgb.h>
#include "video.h"
#include <gb/metasprites.h>
#include "front.h"
#include "game.h"
#include "modes.h"
#include "probe.h"
#include "timing.h"
#include "link.h"
#include "sound.h"
#include "physics.h"
#include "sky.h"
#include "language.h"
#include "opening.inc"
uint8_t transition = NO_REQUEST;
static uint8_t prepared, pending_page, step_index, next_mask;
/* Returning from Options restores this row without changing play_mode. */
static uint8_t choice;
static uint8_t brightness, from_link;
static uint16_t page;
static uint32_t clock_phase;
static void title_colors(const uint16_t *palette, uint8_t count, uint8_t burst) {
    fade.backgrounds = count;
    fade.objects = burst;
    memcpy(fade.bg, palette, count * 8u);
    if (burst) {
        memcpy(fade.obj, palette + 4, 8);
    }
    queue_fade();
}

static void shade(uint8_t level, uint8_t logo) {
    /* Each CGB palette holds four 16-bit colors. The precomputed ramps include both
     * endpoints. */
    if (brightness == level) {
        return;
    }
    brightness = level;
    if (_cpu == CGB_TYPE) {
        if (logo) {
            title_colors(logo_ramp + (uint16_t)level * 24u, 6, 0);
        } else if (screen == FADE && from_link) {
            title_colors(settings_ramp + (uint16_t)level * 28, 7, 0);
        } else {
            const uint16_t *palette = front_ramp + ((uint16_t)level << 5);
            title_colors(palette, 8, 1);
        }
    } else {
        uint8_t grey = fade_grey[level];
        fade.grey = grey;
        /* Move the two lightest shades up one slot for transparent OBJ ink 0. */
        fade.ink = 0xc0 | (grey << 2);
        queue_fade();
    }
}
/* Never disable the LCD for a live screen change. With the display off,
 * even a black palette produces white. Hide the objects and keep scanning
 * black while the new map and patterns are installed. */
static void blank_menu(void) {
    sky(0);
    /* Keep the timing check and the blackout together. A cursor sample
     * can still be playing on a quick change of language. */
    for (;;) {
        uint8_t ready;
        __critical {
            uint8_t line = LY_REG;
            ready = line >= 144 && line <= 149;
            if (ready) {
                LCDC_REG = LCDCF_ON | LCDCF_WIN9C00 | LCDCF_BGON;
                black_screen();
            }
        }
        if (ready) {
            break;
        }
        vsync();
    }
    hide_sprites_range(0, 40);
    /* On Color, a hidden OBJ can still shorten HBlank. Empty hardware
     * OAM before relying on a full line for a 16-byte transfer. */
    if (_cpu == CGB_TYPE) {
        ENABLE_OAM_DMA;
        __critical {
            refresh_OAM();
        }
        DISABLE_OAM_DMA;
    }
    brightness = 255;
    prepared = pending_page = 0;
    clock_phase = 0;
}

void hide_menu(uint8_t link) BANKED {
    blank_menu();
    if (_cpu != CGB_TYPE) {
        return;
    }
    VBK_REG = 1;
    field_rows(0, 18, settings_attr);
    if (link) {
        static const uint8_t body[20] = {6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
                                         6, 6, 6, 6, 6, 6, 6, 6, 6, 6};
        static const uint8_t roles[6] = {5, 5, 5, 5, 5, 5};
        for (uint8_t row = 3; row < 16; ++row) {
            uint8_t *dest = (uint8_t *)(0x9800u + row * 32u);
            write_pairs(dest, body, 10);
            if (row >= 4 && row < 8) {
                write_pairs(dest + 7, roles, 3);
            }
        }
    }
    VBK_REG = 0;
}

void reveal_menu(void) BANKED {
    if (_cpu == CGB_TYPE) {
        title_colors(settings_ramp + 16 * 28, 7, 0);
    } else {
        fade.grey = 0xe4;
        fade.ink = 0xe0;
        queue_fade();
    }
    vsync();
}

void boot_screen(void) BANKED {
    probe = SCREEN_LOADING;
    link_stop();
    music(TRACK_OFF);
    paused = 0;
    choice = PLAY_SOLO;
    screen = INTRO;
    step_index = 0;
    DISPLAY_OFF;
    LCDC_REG = LCDCF_WIN9C00 | LCDCF_BGON;
    sky(0);
    hide_sprites_range(0, 40);
    brightness = 255;
    prepared = pending_page = 0;
    clock_phase = 0;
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
    if (_cpu == CGB_TYPE) {
        set_bkg_palette(0, 6, logo_ramp);
    } else {
        BGP_REG = 0xff;
    }
    brightness = 0;
    DISPLAY_ON;
    probe = STUDIO_VISIBLE;
}
/* Update both rows of the label and their color attributes before
 * the LCD reaches the new selection. The first menu row starts at 64. */
static void draw_choice(uint8_t row, uint8_t selected) {
    static const uint8_t active[SIDE_COLUMNS] = {6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6};
    choice_tiles(row, selected);
    if (_cpu == CGB_TYPE) {
        /* English and Spanish already name both players in the label.
         * The other languages keep the label and add two small badges. */
        uint8_t wide = row == PLAY_SOLO && language != 0 && language != 4;
        uint8_t x = wide ? SIDE_X : 5;
        uint8_t y = 8 + row * 2;
        VBK_REG = 1;
        for (uint8_t i = 0; i < 2; ++i) {
            const uint8_t *colors = selected ? active : front_attr + (y + i) * 20 + x;
            write_pairs((uint8_t *)(0x9800u + (uint16_t)(y + i) * 32u + x), colors,
                        wide ? SIDE_COLUMNS / 2 : 5);
        }
        VBK_REG = 0;
    }
}

static void enable_input(void) {
    idle = 0;
    screen = FRONT;
    probe = TITLE_INTERACTIVE;
}
static void show_title(uint8_t skip) {
    blank_menu();
    /* Side belongs to this visit, never to the saved settings. */
    human_right = 0;
    page = skip ? FIRST_MENU_PAGE : 0;
    load_labels(skip);
    prepare_page(page);
    if (skip) {
        held &= joypad();
    }
    finish_page();
    if (skip) {
        held &= joypad();
    }
    /* The next VBlank installs one complete list of 25 objects. The
     * cleared tail keeps old court sprites out of the first menu frame. */
    memcpy((void *)shadow_OAM, burst_oam, sizeof(burst_oam));
    if (_cpu == CGB_TYPE) {
        VBK_REG = 1;
        field_rows(0, 18, skip ? front_attr : opening_attr);
        VBK_REG = 0;
    }
    if (skip) {
        held &= joypad();
        draw_choice(choice, 1);
    } else {
        field_rows(0, 18, opening_map);
    }
    /* Arm the sprite transfer and the colors together. Do not mask
     * a VBlank while copying the 72 bytes of a Color title. */
    if (LY_REG >= 130 && LY_REG < 144) {
        vsync();
    }
    __critical {
        ENABLE_OAM_DMA;
        shade(skip ? 16 : 0, 0);
    }
    vsync();
    DISABLE_OAM_DMA;
    LCDC_REG |= LCDCF_OBJ16 | LCDCF_OBJON;
    if (skip) {
        enable_input();
    } else {
        screen = OPENING;
        probe = TITLE_ANIMATING;
    }
}
void return_to_title(void) BANKED {
    probe = SCREEN_LOADING;
    link_stop();
    paused = 0;
    music(TRACK_OFF);
    show_title(1);
}

void fade_select(uint8_t mask) BANKED {
    next_mask = mask;
    step_index = 0;
    clock_phase = 0;
    pending_page = 0;
    from_link = (screen == PICK_ROLE);
    brightness = 16;
    screen = FADE;
    if (effects && mask != CPU_BOTH) {
        sample(S_PIKACHU);
    }
    probe = TITLE_FADING;
}
static void present_page(void) {
    if (pending_page) {
        LCDC_REG ^= LCDCF_BG8000;
        pending_page = 0;
    }
}
void front_frame(void) BANKED {
    present_page();
    if (screen == INTRO || screen == OPENING) {
        if (edge & (J_START | J_A | J_B)) {
            show_title(1);
            return;
        }
    }
    if (screen == FRONT) {
        if (edge & (J_UP | J_DOWN)) {
            const uint8_t next = edge & J_DOWN ? (choice == SETTINGS ? PLAY_SOLO : choice + 1)
                                               : (choice ? choice - 1 : SETTINGS);
            idle = 0;
            human_right = 0;
            /* The LCD reaches the top row first, even when wrapping. */
            if (choice < next) {
                draw_choice(choice, 0);
                draw_choice(next, 1);
            } else {
                draw_choice(next, 1);
                draw_choice(choice, 0);
            }
            choice = next;
            if (effects) {
                sample(S_PI);
            }
            return;
        }
        uint8_t direction = edge & (J_LEFT | J_RIGHT);
        if (choice == PLAY_SOLO && (direction == J_LEFT || direction == J_RIGHT)) {
            idle = 0;
            uint8_t right_side = direction == J_RIGHT;
            if (human_right != right_side) {
                human_right = right_side;
                side_tiles();
                if (effects && !(edge & (J_A | J_START))) {
                    sample(S_PI);
                }
            }
            if (!(edge & (J_A | J_START))) {
                return;
            }
        }
        if (edge & (J_START | J_A)) {
            if (choice == SETTINGS || choice == PLAY_LINK) {
                transition = choice == SETTINGS ? OPEN_OPTIONS : OPEN_LINK;
                return;
            }
            play_mode = choice == PLAY_STORY ? STORY_PLAYER : SOLO;
            fade_select(choice == PLAY_SOLO && human_right ? CPU_LEFT : CPU_RIGHT);
            return;
        }
        if (++idle >= TITLE_IDLE_REFRESHES) {
            fade_select(CPU_BOTH);
            return;
        }
    }
    /* Both animation transfers sleep until LY=56. Allow time to look
     * up the layer addresses and arm LYC. A delayed call must not sleep
     * through the next VBlank waiting for a line that has passed. */
    if (screen == OPENING || screen == FRONT) {
        uint8_t line = LY_REG;
        if (line >= 40 && line < 144) {
            return;
        }
    }
    /* Read buttons every refresh. The title still runs at 25 steps/s when a different
     * match speed is selected. Each step takes two or three refreshes.
     * Only the hidden background changes on the first refresh. The
     * visible burst can wait until the next step is due. */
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
        if (step_index >= (from_link ? LINK_SELECTION_STEPS : SELECTION_STEPS)) {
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
    finish_page();
    /* Present the new colors and the page on the same refresh. */
    if (screen == OPENING && page <= 55) {
        if (_cpu == CGB_TYPE) {
            title_colors(intro_ramp + (page << 4), 4, 1);
        } else if (page <= 25) {
            shade((page * 16u) / 25u, 0);
        }
    }
    pending_page = 1;
}
