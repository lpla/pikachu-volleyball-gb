#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include "physics.h"

/* Keep three independent choices separate.
 *   screen owns the LCD and determines which update routine runs.
 *   play_mode identifies the last confirmed game and distinguishes the two link roles.
 *   cpu_mask in physics.h controls which decisions the CPU makes.
 *
 * An idle demo can temporarily give both players to the CPU without changing the saved
 * menu choice. */
enum { MENU, MATCH, INTRO, OPENING, FRONT, FADE, MODES, PICK_ROLE };
enum { SOLO, LINK_FIRST, LINK_SECOND, STORY_PLAYER };
enum { MATCH_POINTS = 15, STORY_POINTS = 3 };
/* Shared by the options strips, Link handshake and match soundtrack. */
enum { PCM_AUDIO, GB_AUDIO, MUSIC_OFF, MUSIC_COUNT };

/* main.c takes the normal sample each refresh. During solo play, match.c
 * also checks for a brief B press after drawing. Keep taps in pending until
 * the next simulation step. Link owns its separate packet schedule. */
extern uint8_t held, edge, pending, pad;
extern uint8_t screen, play_mode, goal, hz, audio, effects, paused, cursor;
extern uint16_t idle;

void options_screen(uint8_t link);
void options_frame(void);
#ifdef __SDCC
#include <gb/gb.h>
void start_match(uint8_t mask) BANKED;
/* A near call across the $4000 boundary. main always has the atlas
 * mapped, including between frames. See the bank contract in match.c. */
void game_frame(void);
#endif

#endif
