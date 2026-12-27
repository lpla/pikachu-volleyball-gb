#ifndef LANGUAGE_H
#define LANGUAGE_H
#include "opening.h"

/* The text, tile maps and title frames all use this same language index.
 * It survives a trip back to the title. No preference is written to a
 * cartridge or sent to the other player. */
extern uint8_t language;
#define UI_BANK (LANGUAGE_BANK + language)

void change_language(uint8_t forward);
void load_mark(void);
void load_labels(uint8_t show_menu);
void side_tiles(void);
void choice_tiles(uint8_t row, uint8_t selected);

#endif
