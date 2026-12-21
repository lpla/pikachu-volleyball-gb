/* One point with no display. Run make rally or compile directly with
 *   cc -std=c11 -Isrc examples/rally.c src/physics.c -o rally
 *
 * Try changing CPU_BOTH to CPU_RIGHT and writing in1 before step(). A jump press is
 * (Input){0, -1, 0}. */
#include "round.h"
#include <stdio.h>

int main(void) {
    new_match(CPU_BOTH, 42);
    for (unsigned tick = 1; tick <= 10000; ++tick) {
        step();
        if (tick == 1 || left.touch || right.touch || on_floor) {
            printf("%4u  ball (%3d,%3u)  velocity (%3d,%3d)  predicted landing %3d\n", tick, ball.x,
                   ball.y, ball.vx, ball.vy, ball.land);
        }
        if (on_floor) {
            printf("P%d scores on tick %u.\n", ball.fx < NET_X ? 2 : 1, tick);
            return 0;
        }
        advance_flash();
    }
    return 1; /* A limit for this example only. */
}
