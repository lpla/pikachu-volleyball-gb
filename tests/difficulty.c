/* Compare Story opponents using reproducible inputs on both sides.
 * The controller follows a landing and swings when close. Two other
 * trials add a flat or high power serve followed by straight smashes.
 * The controller cannot see the CPU's inputs or choose a winning future. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "round.h"
#include "timing.h"

enum { FOLLOW, FLAT, HIGH };
enum { MATCHES = 2000, TIME_LIMIT = 50000 };
typedef struct {
    unsigned losses, sweeps, serves, aces, unfinished;
} Results;

static void drive(unsigned human, unsigned style, unsigned serving, unsigned tick) {
    const Player *p = human ? &right : &left;
    Input *input = human ? &in2 : &in1;
    int toward_net = human ? -1 : 1;
    int target = (ball.land >= NET_X) == human ? ball.land : human ? COURT_WIDTH - 150 : 150;
    int distance = abs(ball.x - p->x);
    input->x = p->x < target - 8 ? 1 : p->x > target + 8 ? -1 : 0;
    input->y = distance < 30 && ball.y < 112 && ball.vy > 0 ? -1 : 0;
    input->hit = p->state == JUMP && distance < 34 && abs(ball.y - p->y) < 44;
    if (style == FOLLOW) {
        return;
    }
    if (serving == human && tick <= 13) {
        /* Jump on tick three, tap B on tick twelve, keep holding the
         * horizontal direction through contact. The high serve adds Up. */
        input->x = tick >= 12 ? toward_net : 0;
        input->y = tick == 3 || (tick >= 12 && style == HIGH) ? -1 : 0;
        input->hit = tick == 12;
    } else if (p->state == HIT || input->hit) {
        input->x = toward_net;
        input->y = 0;
    }
}

static void match(unsigned human, unsigned style, unsigned round, uint16_t seed, Results *results) {
    const Player *player = human ? &right : &left;
    const Player *opponent = human ? &left : &right;
    unsigned points[2] = {0, 0};
    unsigned server = 1, tick = 0, contacts = 0, returned = 0;
    new_match(human ? CPU_LEFT : CPU_RIGHT, seed);
    story_opponent(round);
    ball.x = COURT_WIDTH - 56;
    for (unsigned t = 0; t < TIME_LIMIT; ++t) {
        drive(human, style, server, ++tick);
        unsigned previous = player->touch;
        step();
        advance_flash();
        contacts += !previous && player->touch;
        returned |= opponent->touch;
        if (!on_floor) {
            continue;
        }

        unsigned winner = ball.fx < NET_X;
        if (server == human) {
            results->serves++;
            results->aces += winner == human && !returned && contacts == 1;
        }
        if (++points[winner] == 3) {
            results->losses += winner != human;
            results->sweeps += winner == human && !points[!human];
            return;
        }
        /* Slow motion still advances the shared random stream. */
        for (int j = 0; j < SLOW_STEPS; ++j) {
            drive(human, style, server, ++tick);
            step();
            advance_flash();
        }
        server ^= 1;
        serve(server);
        tick = contacts = returned = 0;
    }
    results->unfinished++;
}

int main(void) {
    static const char *profiles[] = {"follow", "flat", "high"};
    for (unsigned human = 0; human < 2; ++human) {
        for (unsigned style = FOLLOW; style <= HIGH; ++style) {
            unsigned previous = 0;
            for (unsigned round = 1; round <= STORY_LENGTH; ++round) {
                Results r = {0};
                for (unsigned i = 0; i < MATCHES; ++i) {
                    match(human, style, round, (uint16_t)(1307u * i + 0x59d5u) | 1u, &r);
                }
                printf("P%u %s round %u CPU %u/%u sweeps %u aces %u/%u unfinished %u\n", human + 1,
                       profiles[style], round, r.losses, MATCHES, r.sweeps, r.aces, r.serves,
                       r.unfinished);
                /* A computer juggling its own returns indefinitely used
                 * to get stuck near the wall, even with no human input. */
                assert(!r.unfinished);
                assert(r.losses > previous);
                previous = r.losses;
                if (style == FLAT) {
                    assert(2 * r.aces < r.serves);
                }
                /* A defense against a flat serve can leave the line
                 * open to a high one. Test both sides and both shots. */
                if (style != FOLLOW && round == STORY_LENGTH) {
                    assert(2 * r.losses > MATCHES);
                }
            }
        }
    }
    return 0;
}
