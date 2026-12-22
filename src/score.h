#ifndef SCORE_H
#define SCORE_H
#include <gb/gb.h>

/* tools/score.mjs produces register values in write order. The timer
 * only counts down and starts notes. No pitch math on the console. */
typedef struct {
    uint8_t duty_length, envelope, low, high;
} Pulse;

typedef struct {
    uint8_t delay;
    Pulse lead, bass;
    uint8_t drum_page, drum_packets;
    uint8_t cymbal_envelope;
} ScoreRow;

extern const ScoreRow *volatile score_cursor;
extern volatile uint8_t score_delay;
/* Shared by the banked score reader and the fixed-bank timer. */
extern volatile uint8_t drum_left;
extern volatile uint16_t music_cursor;
BANKREF_EXTERN(score)
void play_row(void);
#endif
