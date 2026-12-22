/* Called from wave_isr with this bank mapped. Do not call banked functions
 * here. The interrupt borrows the ROM window without changing CURRENT_BANK. */
#pragma bank 124
#include "score.h"
BANKREF(score)

static const ScoreRow song[] = {
#include "score.inc"
};

const ScoreRow *volatile score_cursor;
volatile uint8_t score_delay;
volatile uint8_t drum_left;

void play_row(void) {
    static uint8_t fraction;
    const ScoreRow *row = score_cursor;
    if (!row) {
        row = song;
        fraction = 0;
    }
    /* A zero envelope means leave the channel running. A pitch bend
     * only writes the low byte, preserving the phase and envelope. */
    if (row->lead.envelope) {
        NR11_REG = row->lead.duty_length;
        NR12_REG = row->lead.envelope;
        NR13_REG = row->lead.low;
        NR14_REG = row->lead.high;
    } else if (row->lead.low) {
        NR13_REG = row->lead.low;
    }
    if (row->bass.envelope) {
        NR21_REG = row->bass.duty_length;
        NR22_REG = row->bass.envelope;
        NR23_REG = row->bass.low;
        NR24_REG = row->bass.high;
    }
    /* A drum starts on a 256-byte boundary. The next wave interrupt
     * plays the packet prepared now. A rest lets the previous hit decay. */
    if (row->cymbal_envelope) {
        NR42_REG = row->cymbal_envelope;
        NR43_REG = 0x02; /* Long noise sequence, clocked at 131072 Hz. */
        NR44_REG = 0x80;
    }
    if (row->drum_packets) {
        music_cursor = (uint16_t)row->drum_page << 8;
        drum_left = row->drum_packets;
    }
    score_delay = row->delay;
    ++row;
    if (row == song + sizeof song / sizeof *song) {
        /* 26 bars at 150 BPM take 10649.6 ticks. Each table spans
         * 10650 ticks. Shorten two of every five loops by one. */
        row = song;
        fraction += 2;
        if (fraction >= 5) {
            fraction -= 5;
            --score_delay;
        }
    }
    score_cursor = row;
}
