#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include "physics.h"

/* Keep three independent choices separate.
 *   screen owns the LCD and determines which update routine runs.
 *   play_mode is the menu selection and distinguishes the two link roles.
 *   cpu_mask in physics.h controls which decisions the CPU makes.
 *
 * An idle demo can temporarily give both players to the CPU without changing the saved
 * menu choice. */
enum { MENU, MATCH, INTRO, OPENING, FRONT, FADE };
enum { HUMAN_LEFT, HUMAN_RIGHT, LINK_FIRST, LINK_SECOND, DEMONSTRATION };
enum { ALL_AUDIO, EFFECTS_ONLY, MUSIC_ONLY, MUTED };

/* main.c samples the buttons once per refresh. Keep short presses in pending until match.c
 * or link.c consumes them. */
extern uint8_t held, edge, pending, pad;
extern uint8_t screen, play_mode, goal, hz, audio, paused;
extern uint16_t idle;

void options_screen(void);
void options_frame(void);
void start_match(uint8_t mask);
void game_frame(void);

#endif
