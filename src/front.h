#ifndef FRONT_H
#define FRONT_H

/* tools/opening.mjs packs the four 8 x 2 labels at the end of the
 * shared VRAM page, immediately after the two 1 x 2 arrows. */
enum { PLAY_SOLO, PLAY_LINK, PLAY_STORY, SETTINGS, TITLE_ROWS };
enum { TITLE_LABEL_TILE = 256 - TITLE_ROWS * 16, TITLE_ARROW_TILE = TITLE_LABEL_TILE - 4 };

#ifdef __SDCC
#include <gb/gb.h>

/* The title runs in bank 2. A request returns control to fixed ROM so loading the next
 * screen can safely switch banks. */
enum { NO_REQUEST, OPEN_OPTIONS, OPEN_LINK, START_WITH_MASK };
extern uint8_t transition;
void boot_screen(void) BANKED;
void front_frame(void) BANKED;
void return_to_title(void) BANKED;
void fade_select(uint8_t mask) BANKED;
#endif

/* Upload the first page with the LCD off. Stream later pages into the hidden half and flip
 * LCDC bit 4 on the following refresh. */
enum { LOAD_INITIAL, LOAD_9000, LOAD_8000 };
enum { FIRST_MENU_PAGE = 72, OPENING_PAGES = 432, DYNAMIC_TILES = 126 };
#ifdef __SDCC
void prepare_page(uint16_t page);
void upload_page(uint8_t destination);
#endif

#endif
