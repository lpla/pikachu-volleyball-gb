#ifndef PHYSICS_H
#define PHYSICS_H
#include <stdint.h>
/* State uses original coordinates. Byte fields are signed explicitly on SM83. */
typedef struct {
    int16_t x;
    uint8_t y;
    int8_t vy, dive, rest, swing;
    uint8_t touch, state, frame, delay, bold, stand, ended, won;
} Player;
typedef struct {
    int16_t x, vy, land, prev, older, fx;
    int8_t vx;
    uint8_t y, py, oy, spin, rot, power, radius;
    int16_t fy;
} Ball;
typedef struct { int8_t x,y; uint8_t hit; } Input;
enum { IDLE, JUMP, HIT, DIVE, DOWN, WIN, LOSE };
enum { S_NONE, S_CHEER, S_HIT, S_JUMP, S_PI, S_PIKACHU, S_SMASH, S_FLOOR };
extern Player left, right;
extern Ball ball;
extern Input in1,in2;
extern uint16_t rng;
extern uint8_t sound, voice_sound, cpu_mask, on_floor;
void new_match(uint8_t mask, uint16_t seed);
void serve(uint8_t to_right);
void step(void);
int16_t predict(int8_t vx,int16_t vy,uint8_t smash);
#endif
