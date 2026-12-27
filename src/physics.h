#ifndef PHYSICS_H
#define PHYSICS_H

#include <stdint.h>

/* One match, with no display or operating system dependency. See examples/rally.c to run
 * it on a desktop.
 *
 * Coordinates follow PikaPhysics in gorisanson/pikachu-volleyball, revision 6bc096a,
 * src/resources/js/physics.js. Positions are centers on a 432 × 304 court. X increases to
 * the right, Y increases downwards. Velocity is in court units per tick at every game
 * speed. Round to the nearest LCD pixel only when drawing.
 *
 * Field order is shared with predict.s and the WRAM reader in tests/cartridge.h. Use
 * explicit byte fields in memory. physics.c checks the offsets and sizes at compile time. */
/* SDCC emits extra signed comparisons for some 16-bit enum constants. Literal bounds keep
 * the narrower comparisons in the hot path. */
#define COURT_WIDTH 432
#define NET_X 216
#define BALL_RADIUS 20
#define BALL_FLOOR 252
#define PLAYER_HALF 32
#define PLAYER_FLOOR 244
/* abs(x - 216) < 25 covers exactly 49 positions. */
#define NET_LEFT 192
#define NET_RIGHT 240
#define NET_TOP 176
#define NET_RIM 192
#define PREDICTION_LIMIT 1000

enum { HUMAN_PAIR = 0, CPU_LEFT = 1, CPU_RIGHT = 2, CPU_BOTH = CPU_LEFT | CPU_RIGHT };
/* Matches pikachu_<state>_<frame> in the atlas. Comparisons with DIVE and WIN rely on this
 * ordering. */
enum { IDLE, JUMP, HIT, DIVE, DOWN, WIN, LOSE };
/* WAVE140..146 in assets_path.js. S_NONE means no event on this tick. */
enum { S_NONE, S_CHEER, S_HIT, S_JUMP, S_PI, S_PIKACHU, S_SMASH, S_FLOOR };

typedef struct {
    int16_t x;
    uint8_t y;
    int8_t vy;
    int8_t dive;   /* Direction latched when a dive starts. */
    int8_t rest;   /* Stay down while the countdown is at least -1. */
    int8_t swing;  /* Arm swing direction in IDLE, either +1 or -1. */
    uint8_t touch; /* One hit per uninterrupted overlap. */
    uint8_t state, frame, delay;
    uint8_t bold;  /* computerBoldness, drawn from 0..4 on each serve. */
    uint8_t stand; /* computerWhereToStandBy, retained by seat in Classic. */
    uint8_t ended, won;
} Player;

typedef struct {
    int16_t x, vy;       /* A smash doubles the magnitude of vy. */
    int16_t land;        /* expectedLandingPointX used by the CPU player. */
    int16_t prev, older; /* Trail X positions one and two ticks ago. */
    int16_t fx;          /* Last impact X, also used to award the point. */
    int8_t vx;
    uint8_t y, py, oy; /* Current and two previous Y positions. */
    uint8_t spin, rot; /* fineRotation 0..50, rotation 0..5. */
    uint8_t power, radius;
    int16_t fy; /* A ground impact at 252 + 20 needs more than a byte. */
} Ball;

typedef struct {
    int8_t x, y; /* Each axis is -1, 0 or +1. Up is -1. */
    uint8_t hit; /* Set for one press, even if the button stays down. */
} Input;

/* One static match avoids passing state pointers on the SM83 stack. The engine is
 * allocation-free and non-reentrant. */
extern Player left, right;
extern Ball ball;
extern Input in1, in2;
extern uint16_t rng;
extern uint8_t sound, voice_sound, cpu_mask, on_floor;

/* Start with a left serve. Each mask bit hands one player to the CPU. Seed zero maps to
 * one. */
void new_match(uint8_t mask, uint16_t seed);
void serve(uint8_t to_right);

/* Optional CPU opponent on either side in Story. Select 1..5 after new_match.
 * The next new_match restores the original CPU on both sides. */
enum { STORY_LENGTH = 5 };
void story_opponent(uint8_t round);

/* Supply the human inputs before calling. The CPU fills its own inputs. Read on_floor and
 * both sound events afterwards. The caller handles scoring and advances the impact effect
 * after presenting the frame. */
void step(void);
/* Predict from ball.x/y without moving the ball. With smash=1 the CPU tests a hypothetical
 * hit at speed 10 or 20 towards the other court with even vy. See predict.s and
 * tools/flight.mjs. */
int16_t predict(int8_t vx, int16_t vy, uint8_t smash);
#endif
