/* One tick of PikaPhysics. The names from physics.js and the FUN_ addresses recorded by
 * Kyutae Lee in revision 6bc096a identify the source of each rule. Game coordinates and
 * tick counts are independent of display hardware. */
#include "physics.h"
#include "remainders.h"
#include <stddef.h>

/* The assembly predictor reads two bytes at X and one at Y. Fail at compile time if a
 * layout change would make those loads unsafe. */
_Static_assert(offsetof(Ball, x) == 0 && offsetof(Ball, y) == 13, "predict.s: Ball.x / Ball.y");
#ifdef __SDCC
_Static_assert(sizeof(Player) == 15 && sizeof(Ball) == 22 && sizeof(Input) == 3,
               "Check WRAM layout in tests/cartridge.h");
#endif

Player left, right;
Ball ball;
Input in1, in2;
uint16_t rng;
uint8_t sound, voice_sound, cpu_mask, on_floor;
static uint8_t landing_known;
/* floor(abs(ball.x - player.x) / 3). The collision box bounds the index at PLAYER_HALF. A
 * lookup saves a division on the SM83. */
static const uint8_t third[] = {0, 0, 0, 1, 1, 1, 2, 2, 2, 3, 3, 3, 4, 4,  4,  5, 5,
                                5, 6, 6, 6, 7, 7, 7, 8, 8, 8, 9, 9, 9, 10, 10, 10};
/* Integer division by ten on every tick. The SM83 has no divide instruction. A 51-byte
 * table avoids calling __divuchar. Its final entry selects the special frame in the
 * original game. */
static const uint8_t rotation_for_spin[51] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1,
                                              1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3,
                                              3, 3, 3, 3, 3, 3, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 5};

/* This 16-bit xorshift matches the function installed with setCustomRng by
 * tests/oracle.mjs. Both players share it. Even an extra call for a cloud could
 * desynchronize the two ends of a cable. */
static uint16_t random15(void) {
    uint16_t a = rng;
    a ^= (uint16_t)(a << 7);
    a ^= a >> 9;
    rng = a ^ (uint16_t)(a << 8);
    return rng >> 1;
}
static inline int16_t magnitude(int16_t v) {
    return v < 0 ? -v : v;
}
static inline int8_t horizontal_speed(int8_t v) {
    return v < 0 ? -v : v;
}

/* Story uses one skill value, in sixteenths, for early jumps on
 * serve and for recognizing the landing point on each new return.
 * Zero means the original CPU, including its original random stream. */
enum { SELF_PASS_LIMIT = 4, FIRST_ROUND_CHANCE = 1 };
static uint8_t anticipation, follow_ticks, opening_shot, self_passes;
static int8_t jump_limit[2];
static int16_t recovery_x;

/* Roll boldness once per serve as in the original. Cache both thresholds
 * here so the CPU only compares velocities during the rally. Later Story
 * opponents also try to block shots moving three units per tick faster. */
static void set_jump_limits(void) {
    uint8_t base = anticipation > FIRST_ROUND_CHANCE ? 6 : 3;
    jump_limit[0] = left.bold + base;
    jump_limit[1] = right.bold + base;
}

void story_opponent(uint8_t round) {
    static const uint8_t chances[STORY_LENGTH + 1] = {0, FIRST_ROUND_CHANCE, 9, 12, 14, 16};
    anticipation = round <= STORY_LENGTH ? chances[round] : 0;
    /* Story has exactly one CPU. Mirror its waiting position on the
     * return leg. From round two, wait four walking steps nearer the net. */
    int16_t depth = NET_X / 2 + (anticipation > FIRST_ROUND_CHANCE ? 24 : 0);
    recovery_x = cpu_mask == CPU_LEFT ? depth : COURT_WIDTH - depth;
    set_jump_limits(); /* new_match has already served the first ball. */
}

/* Player and Ball initializeForNewRound. Rotation, trail history and the CPU's waiting
 * preference survive a serve. Clearing the entire struct would lose them. */
void serve(uint8_t to_right) {
    follow_ticks = 0;
    opening_shot = 1;
    self_passes = 0;
    left.x = 36;
    right.x = COURT_WIDTH - 36;
    left.y = right.y = PLAYER_FLOOR;
    left.vy = right.vy = left.touch = right.touch = 0;
    left.frame = right.frame = left.state = right.state = 0;
    left.swing = right.swing = 1;
    left.delay = right.delay = 0;
    /* This draw only runs between rallies. Keep ordinary division here.
     * Its timing at match setup affects the phase of the audio interrupt
     * during the first palette fade. The fast remainders are for step(). */
    left.bold = (uint8_t)(random15() % 5u);
    right.bold = (uint8_t)(random15() % 5u);
    set_jump_limits();
    ball.x = to_right ? COURT_WIDTH - 56 : 56;
    ball.y = 0;
    ball.vy = 1;
    ball.vx = 0;
    ball.radius = ball.power = landing_known = on_floor = sound = 0;
}

void new_match(uint8_t mask, uint16_t seed) {
    anticipation = 0;
    cpu_mask = mask;
    rng = seed ? seed : 1;
    left.dive = right.dive = 0;
    left.rest = right.rest = -1;
    left.ended = right.ended = left.won = right.won = left.stand = right.stand = 0;
    ball.prev = ball.older = ball.fx = ball.fy = ball.land = 0;
    ball.py = ball.oy = ball.spin = ball.rot = 0;
    serve(0);
}

/* Scratch space shared with _regular. Assembly runs on a WRAM copy and leaves the actual
 * ball untouched. */
int16_t px, pv;
int8_t dx;
uint8_t py, power_path;
static uint16_t budget;

/* The cartridge tries six shots in _six. A desktop build can use the same tables with
 * SIM_TABLES or evaluate every step in C. */
#ifdef __SDCC
int16_t regular(void);
#elif defined(SIM_TABLES)
int16_t fast_shot(int8_t vx, int16_t vy);
#endif

/* calculateExpectedLandingPointXFor (FUN_004031b0) and expectedLandingPointXWhenPowerHit
 * (FUN_00402870).
 *
 * Simulate just the ball, without player contacts. For x = 192..240 and y > 176 there are
 * THREE net rules. A top hit reverses descent. A side hit pushes X away from the net. Test
 * the position before moving.
 *
 *                           177..191     192      193..252
 *    advance_ball              top       top        side
 *    predict(..., 0)           top       side       side
 *    predict(..., 1)           top       top        top
 *
 * Unifying these rules would remove the original CPU's mistakes. This scalar
 * implementation also specifies what _regular in predict.s must compute. */
int16_t predict(int8_t vx, int16_t vy, uint8_t smash) {
    int16_t t;
#ifdef SIM_TABLES
    if (smash) {
        t = fast_shot(vx, vy);
        if (t >= 0) {
            return t;
        }
    }
#endif
    px = ball.x;
    py = ball.y;
    pv = vy;
    dx = vx;
#ifdef __SDCC
    power_path = smash;
    /* _regular holds vy in a signed 8-bit register. */
    if (vy >= -127 && vy <= 127) {
        return regular();
    }
#endif
    budget = PREDICTION_LIMIT;
    for (;;) {
        t = px + dx;
        if (t < BALL_RADIUS || t > COURT_WIDTH) {
            dx = -dx;
        }
        if (py + pv < 0) {
            pv = 1;
        }
        if (px >= NET_LEFT && px <= NET_RIGHT && py > NET_TOP) {
            if (smash || py < NET_RIM) {
                if (pv > 0) {
                    pv = -pv;
                }
            } else {
                dx = px < NET_X ? -horizontal_speed(dx) : horizontal_speed(dx);
            }
        }
        t = py + pv;
        if (t > BALL_FLOOR || !--budget) {
            return px;
        }
        py = (uint8_t)t;
        px += dx;
        ++pv;
    }
}

/* processCollisionBetweenBallAndWorldAndSetBallPosition (FUN_00402dc0). The walls are
 * asymmetric. The center can reach 432 on the right, leaving part of the drawing off
 * screen. */
static void advance_ball(void) {
    int16_t t;
    int8_t spin;
    on_floor = 0;
    ball.older = ball.prev;
    ball.oy = ball.py;
    ball.prev = ball.x;
    ball.py = ball.y;
    /* Signed division truncates towards zero. Keeping 50 even across a serve reproduces
     * the hyper frame from view.js. Using spin % 50 would remove that sixth frame. */
    spin = ball.spin + ball.vx / 2;
    if (spin < 0) {
        spin += 50;
    } else if (spin > 50) {
        spin -= 50;
    }
    ball.spin = (uint8_t)spin;
    ball.rot = rotation_for_spin[ball.spin];
    t = ball.x + ball.vx;
    if (t < BALL_RADIUS || t > COURT_WIDTH) {
        ball.vx = -ball.vx;
    }
    if (ball.y + ball.vy < 0) {
        ball.vy = 1;
    }
    if (ball.x >= NET_LEFT && ball.x <= NET_RIGHT && ball.y > NET_TOP) {
        if (ball.y == NET_RIM) {
            landing_known = 0;
        }
        if (ball.y <= NET_RIM) {
            if (ball.vy > 0) {
                ball.vy = -ball.vy;
            }
        } else {
            ball.vx = ball.x < NET_X ? -horizontal_speed(ball.vx) : horizontal_speed(ball.vx);
        }
    }
    t = ball.y + ball.vy;
    /* A ground hit stops horizontal travel at the current X. Save it before processing
     * player contacts on this same tick. */
    if (t > BALL_FLOOR) {
        sound = S_FLOOR;
        on_floor = 1;
        landing_known = 0;
        ball.vy = -ball.vy;
        ball.y = BALL_FLOOR;
        ball.fx = ball.x;
        ball.fy = BALL_FLOOR + BALL_RADIUS;
        ball.radius = BALL_RADIUS;
        return;
    }
    ball.y = (uint8_t)t;
    ball.x += ball.vx;
    ++ball.vy;
}

#ifdef __SDCC
/* decideWhetherInputPowerHit (FUN_00402630). Place the common operands in WRAM once so
 * _six can reuse them for all six trials. A result of -1 from _fast_shot requests the
 * scalar path when a shot falls outside the table domain. */
int16_t trial_v, rival_x;
int8_t trial_y, trial_x, trial_dir;
uint8_t trial_side;
uint8_t six(void);
int16_t fallback_shot(void) {
    int8_t v = trial_x ? 20 : 10;
    return predict(ball.x >= NET_X ? -v : v, trial_y ? (trial_y < 0 ? -trial_v : trial_v) : 0, 1);
}
static uint8_t best_hit(Player *player, const Player *opponent, Input *input, uint8_t side) {
    trial_v = magnitude(ball.vy) * 2;
    rival_x = opponent->x;
    trial_dir = (random15() & 1) ? 1 : -1;
    trial_side = side;
    if (!six()) {
        return 0;
    }
    input->hit = 1;
    input->x = trial_x;
    input->y = magnitude(opponent->x - player->x) < 80 ? -1 : trial_y;
    return 1;
}
#else
static uint8_t best_hit(Player *player, const Player *opponent, Input *input, uint8_t side) {
    /* Test speed 20 first, then 10. A single coin toss determines which vertical direction
     * starts both groups of three. Accept the first good shot. */
    int16_t rival, target;
    int16_t vertical, trial;
    int8_t dir, v, y;
    uint8_t j, wide;
    rival = opponent->x;
    vertical = magnitude(ball.vy) * 2;
    dir = (random15() & 1) ? -1 : 1;
    wide = 1;
    do {
        v = wide ? 20 : 10;
        if (ball.x >= NET_X) {
            v = -v;
        }
        y = -dir;
        for (j = 0; j != 3; j++) {
            trial = !y ? 0 : (y < 0 ? -vertical : vertical);
            target = predict(v, trial, 1);
            /* Landings are in [20,432]. The comparisons against 0 and 648 in the reference
             * can never succeed here. */
            if ((side ? target <= NET_X : target >= NET_X) &&
                magnitude(target - rival) > 2 * PLAYER_HALF) {
                input->x = wide;
                input->y = magnitude(opponent->x - player->x) < 80 ? -1 : y;
                input->hit = 1;
                return 1;
            }
            y += dir;
        }
    } while (wide--);
    return 0;
}

#endif

/* Instantiating the rules twice lets SDCC resolve player addresses and each half's bounds
 * at compile time. */
#define side 0
#define player (&left)
#define input (&in1)
#define opponent (&right)
#define DECIDE decide_left
#define MOVE move_left
#define CONTACT contact_left
#include "player.inc"

#define side 1
#define player (&right)
#define input (&in2)
#define opponent (&left)
#define DECIDE decide_right
#define MOVE move_right
#define CONTACT contact_right
#include "player.inc"

void step(void) {
    voice_sound = sound = 0;
    advance_ball();
    /* As long as the ball follows the suffix of the predicted path its landing position
     * stays the same. Invalidate the cache at a serve, at y=192 on the net and at the
     * floor. A new hit replaces the prediction immediately. */
    if (!landing_known) {
        ball.land = predict(ball.vx, ball.vy, 0);
        landing_known = 1;
    }
    /* physicsEngine (FUN_00403dd0). P2 sees P1's new position. Both decide before either
     * touches the ball. Reordering these calls changes the AI. */
    if (cpu_mask & CPU_LEFT) {
        decide_left();
    }
    move_left();
    if (cpu_mask & CPU_RIGHT) {
        decide_right();
    }
    move_right();
    contact_left();
    contact_right();
}
