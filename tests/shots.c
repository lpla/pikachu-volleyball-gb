/* Exercise every input to the fast path against the independent,
 * step-by-step predictor. Build physics.c WITHOUT SIM_TABLES or the
 * reference side of the comparison would use the same lookup. */
#include <stdio.h>
#include "physics.h"

void load_tables(void);
int16_t fast_shot(int8_t vx, int16_t vy);

int main(void) {
    load_tables();
    unsigned count = 0;
    for (int vy = -NET_TOP; vy <= NET_TOP; vy += 2) {
        for (int y = 0; y <= BALL_FLOOR; ++y) {
            for (int x = BALL_RADIUS; x <= COURT_WIDTH; ++x) {
                ball.x = x;
                ball.y = y;
                for (int speed = 10; speed <= 20; speed += 10) {
                    int vx = x < NET_X ? speed : -speed;
                    int expected = predict(vx, vy, 1);
                    int actual = fast_shot(vx, vy);
                    if (actual != expected) {
                        fprintf(stderr, "(%d,%d) velocity (%d,%d) expected %d got %d\n", x, y, vx,
                                vy, expected, actual);
                        return 1;
                    }
                    ++count;
                }
            }
        }
    }
    printf("OK | %u smash forecasts\n", count);
    return 0;
}
