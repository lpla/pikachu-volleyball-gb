/* Small, self-contained examples. Use human inputs to isolate each rule. Running make unit
 * requires only a C11 compiler. */
#include <assert.h>
#include <stdio.h>
#include "round.h"
#include "beach.h"
#include "timing.h"
#include "remainders.h"

static void place(int16_t x, uint8_t y, int8_t vx, int16_t vy) {
    new_match(HUMAN_PAIR, 42);
    in1 = in2 = (Input){0};
    ball.x = x;
    ball.y = y;
    ball.vx = vx;
    ball.vy = vy;
}

static void net_boundary(void) {
    /* Results from calculateExpectedLandingPointXFor and expectedLandingPointXWhenPowerHit
     * with the same outgoing velocity. At y=192 the real ball still bounces up but the
     * regular predictor expects a side hit. */
    place(200, 191, 10, 4);
    assert(predict(10, 4, 0) == 360);
    place(200, 192, 10, 4);
    assert(predict(10, 4, 0) == 120);
    assert(predict(10, 4, 1) == 360);
    assert(ball.x == 200 && ball.y == 192);
    step();
    assert(ball.x == 210 && ball.y == 188 && ball.vy == -3);
    place(200, 193, 10, 4);
    step();
    assert(ball.x == 190 && ball.y == 197 && ball.vx == -10);

    /* Enter the net from outside and reach y=192 with a cached prediction. The following
     * tick must invalidate it and follow the real ball again. */
    place(190, 188, 10, 4);
    step();
    assert(ball.x == 200 && ball.y == 192 && ball.land == predict(10, 5, 0));
    int16_t stale = ball.land;
    step();
    assert(ball.land != stale && ball.land == predict(ball.vx, ball.vy, 0));
}

static void world_limits(void) {
    place(422, 100, 10, 0);
    step();
    assert(ball.x == 432 && ball.vx == 10);
    step();
    assert(ball.x == 422 && ball.vx == -10);
    place(20, 2, -2, -3);
    step();
    assert(ball.x == 22 && ball.y == 3 && ball.vy == 2);
    place(150, 251, 8, 2);
    step();
    assert(on_floor && ball.x == 150 && ball.y == 252 && ball.vy == -2);
    assert(ball.fx == 150 && ball.fy == 272 && ball.radius == 20 && sound == S_FLOOR);
    advance_flash();
    assert(ball.radius == 18);
}

static void hyper_frame(void) {
    /* 50 is reachable. Using modulo 50 would drop the sixth frame. */
    for (unsigned spin = 0; spin <= 50; ++spin) {
        place(100, 50, 0, 0);
        ball.spin = spin;
        step();
        assert(ball.rot == spin / 10);
    }
    place(90, 60, 2, 1);
    ball.spin = 49;
    step();
    assert(ball.spin == 50 && ball.rot == 5);
    serve(1);
    step();
    assert(ball.x == 376 && ball.rot == 5);
    place(90, 60, -3, 1);
    step();
    assert(ball.spin == 49); /* -3 / 2 truncates towards zero. */
}

static void contact_is_an_edge(void) {
    place(68, 212, 0, 0); /* Exactly 32 units away on both axes. */
    step();
    assert(left.touch && ball.vx == 10 && ball.vy == -15);
    step();
    assert(!left.touch);
    place(31, 244, 5, 0); /* A centered hit preserves horizontal speed. */
    step();
    assert(left.touch && ball.vx == 5);
    step();
    assert(left.touch && ball.vy == -14); /* Still touching, no second hit. */
    place(69, 244, 0, 0);
    step();
    assert(!left.touch);
}

static void actions(void) {
    place(42, 228, 0, 1);
    in1 = (Input){1, -1, 1};
    step();
    assert(left.state == HIT && left.y == 228 && ball.power);
    assert(ball.vx == 20 && ball.vy == -30);
    assert(voice_sound == S_HIT && sound == S_SMASH);

    place(130, 20, 0, 0);
    in1 = (Input){1, 0, 1};
    step();
    assert(left.state == DIVE && left.dive == 1);
    in1 = (Input){0};
    for (unsigned n = 0; n < 16 && left.state == DIVE; ++n) {
        step();
    }
    assert(left.state == DOWN && left.rest == 3);
    for (unsigned n = 0; n < 4; ++n) {
        step();
    }
    assert(left.state == DOWN);
    step();
    assert(left.state == IDLE);
}

static void clocks(void) {
    /* Exactly 4389 seconds elapse over 262144 refreshes. */
    for (unsigned hz = 20; hz <= 30; hz += 5) {
        uint32_t phase = 0, steps = 0;
        for (uint32_t frame = 0; frame < PHASE_LIMIT; ++frame) {
            phase += PHASE_INCREMENT(hz);
            if (phase >= PHASE_LIMIT) {
                phase -= PHASE_LIMIT;
                ++steps;
            }
        }
        assert(phase == 0 && steps == 4389 * hz);
    }
}

static void scenery_does_not_play(void) {
    Beach coast;
    beach_reset(&coast);
    new_match(CPU_BOTH, 42);
    uint16_t before = rng;
    for (unsigned i = 1; i <= 8192; ++i) {
        beach_advance(&coast);
        assert(coast.cloud_phase == i % 11);
        assert(coast.height >= -39 && coast.height <= 32);
        assert(wave_pattern(&coast) <= 8 && cloud_pattern(&coast) <= 2);
        if (i == 16) {
            assert(coast.height == 32 && coast.velocity == 2);
        }
        if (i == 17) {
            assert(coast.height == 32 && coast.velocity == -1);
        }
    }
    assert(rng == before);
}

static void check_remainders(void) {
    for (uint32_t n = 0; n <= UINT16_MAX; ++n) {
        assert(fold_bytes(n) <= 45);
        assert(mod3(n) == n % 3);
        assert(mod5(n) == n % 5);
        assert(multiple_of_20(n) == (n % 20 == 0));
    }
}

int main(void) {
    check_remainders();
    net_boundary();
    world_limits();
    hyper_frame();
    contact_is_an_edge();
    actions();
    clocks();
    scenery_does_not_play();
    puts("OK | net, boundaries, spin, contacts, actions, clock and scenery");
}
