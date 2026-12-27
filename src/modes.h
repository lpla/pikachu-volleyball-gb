#ifndef MODES_H
#define MODES_H

/* Story chooses the opponent. The format is independent: paired means
 * play both sides and compare aggregate scores. leg and round_index
 * advance independently, and both start at zero. */
enum { CLASSIC, STORY };
enum { NOON, DAWN, SUNSET, DUSK, NIGHT };
enum { GAME_OVER, NEXT_ROUND, SWITCH_SIDES, COMPLETE, CREDITS };

#ifdef __SDCC
#include <gb/gb.h>
extern uint8_t series, round_index, beach_id;
extern uint8_t two_legs, paired, leg, human_right;
void begin_series(uint8_t mask) BANKED;
void modes_frame(void) BANKED;
void show_result(uint8_t left_points, uint8_t right_points) BANKED;
void leave_modes(void) BANKED;

void set_scene(void) BANKED;
void load_header(uint8_t beach) BANKED;
void load_font(void) BANKED;
void mark_score(void) BANKED;
void show_pause(uint8_t tip) BANKED;
#endif
#endif
