/* Included twice from physics.c, deliberately without a guard. Each expansion knows its
 * side, player, opponent and input. Keep CONTACT separate from MOVE to preserve the order
 * of physicsEngine.
 *
 * letComputerDecideUserInput (FUN_00402360). The waiting target can change without
 * altering the real landing position used for dives. */
static void DECIDE(void) {
    int16_t target = ball.land;
    int16_t distance = magnitude(ball.x - player->x);
    int16_t court_left = side ? NET_X : 0, court_right = side ? COURT_WIDTH : NET_X;
    uint8_t bold = player->bold;
    int8_t vx = horizontal_speed(ball.vx);
    input->hit = 0;
    input->x = input->y = 0;
    /* The original upper waiting bound for P2 is 432 + 216. The dive decision below uses
     * the actual right edge, 432. */
    if (distance > 100 && vx < bold + 5 && !player->stand &&
        (target <= court_left || target >= (side ? COURT_WIDTH + NET_X : NET_X))) {
        target = court_left + NET_X / 2;
    }
    if (anticipation) {
        /* Repeated centered contacts can juggle the ball forever near
         * a wall. Move behind the next landing to send it toward the net.
         * Leave 12 units for the largest dead zone (bold + 8) inside
         * the normal 32-unit hitbox. Only the movement target changes. */
        if (self_passes == SELF_PASS_LIMIT) {
            target += side ? 20 : -20;
        }
        if (follow_ticks) {
            --follow_ticks;
            target = ball.x;
        }
        /* Recover while the ball is out of blocking range. */
        if (side ? (ball.land < NET_X && ball.x < NET_X - PLAYER_HALF)
                 : (ball.land >= NET_X && ball.x > NET_X + PLAYER_HALF)) {
            target = recovery_x;
        }
    }
    if (magnitude(target - player->x) > bold + 8) {
        input->x = player->x < target ? 1 : -1;
    } else if (multiple_of_20(random15())) {
        player->stand = random15() & 1;
    }
    if (player->state == IDLE) {
        /* Reject distant blocks and high balls before the longer tests.
         * Reading rng does not consume a draw, so these checks can be
         * reordered without changing a single Classic decision. */
        if (distance < PLAYER_HALF && vx < jump_limit[side] &&
            (!anticipation || !opening_shot || (rng & 15) < anticipation) &&
            ball.y < 10 * bold + 84 && ball.vy > 0) {
            input->y = -1;
        }
        if (ball.y > 174 && ball.land > court_left && ball.land < court_right &&
            ball.x > court_left && ball.x < court_right && distance > 5 * bold + 2 * PLAYER_HALF) {
            input->hit = 1;
            input->x = player->x < ball.x ? 1 : -1;
        }
    } else if (player->state == JUMP || player->state == HIT) {
        if (distance > 8) {
            input->x = player->x < ball.x ? 1 : -1;
        }
        if (distance < 48 && magnitude((int16_t)ball.y - player->y) < 48) {
            best_hit(player, opponent, input, side);
        }
    }
}

/* processPlayerMovementAndSetPlayerPosition (FUN_00401fc0). Decide jumps before gravity
 * and smashes after it. This allows a jump and a smash on the same tick. */
static void MOVE(void) {
    int16_t x = player->x;
    int16_t y;
    /* Starting at 3 consumes five ticks without control (2,1,0,-1,-2). The last restores
     * IDLE. Movement resumes on the following tick. */
    if (player->state == DOWN) {
        if (--player->rest < -1) {
            player->state = IDLE;
        }
        return;
    }
    if (player->state < DIVE) {
        x += input->x * 6;
    } else if (player->state < WIN) {
        x += player->dive * 8;
    }
#if side
    player->x = x < NET_X + PLAYER_HALF
                    ? NET_X + PLAYER_HALF
                    : (x > COURT_WIDTH - PLAYER_HALF ? COURT_WIDTH - PLAYER_HALF : x);
#else
    player->x = x < PLAYER_HALF ? PLAYER_HALF : (x > NET_X - PLAYER_HALF ? NET_X - PLAYER_HALF : x);
#endif
    if (player->state < DIVE && input->y == -1 && player->y == PLAYER_FLOOR) {
        player->vy = -16;
        player->state = JUMP;
        player->frame = 0;
        voice_sound = S_JUMP;
    }
    /* Landing exactly at floor height still allows a chained jump. Resolve landing only
     * after crossing the floor. */
    y = player->y + player->vy;
    if (y < PLAYER_FLOOR) {
        ++player->vy;
    } else if (y > PLAYER_FLOOR) {
        y = PLAYER_FLOOR;
        player->vy = 0;
        player->frame = 0;
        if (player->state == DIVE) {
            player->state = DOWN;
            player->rest = 3;
        } else {
            player->state = IDLE;
        }
    }
    player->y = (uint8_t)y;
    if (input->hit) {
        if (player->state == JUMP) {
            player->delay = 5;
            player->frame = 0;
            player->state = HIT;
            voice_sound = S_HIT;
        } else if (player->state == IDLE && input->x) {
            player->state = DIVE;
            player->frame = 0;
            player->dive = input->x;
            player->vy = -5;
            voice_sound = S_JUMP;
        }
    }
    /* Three animation clocks. JUMP loops, HIT waits five steps, IDLE swings
     * 0,1,2,3,4,3,2,1 without repeating the endpoints. */
    if (player->state == JUMP) {
        if (++player->frame >= 3) {
            player->frame -= 3;
        }
    } else if (player->state == HIT) {
        if (player->delay) {
            --player->delay;
        } else if (++player->frame > 4) {
            player->frame = 0;
            player->state = JUMP;
        }
    } else if (player->state == IDLE && ++player->delay > 3) {
        player->delay = 0;
        if ((!player->frame && player->swing < 0) || (player->frame >= 4 && player->swing > 0)) {
            player->swing = -player->swing;
        }
        player->frame += player->swing;
    }
    /* processGameEndFrameFor (FUN_004025e0). Victory or defeat waits for an idle player
     * and holds the last pose at frame 4. */
    if (player->ended) {
        if (player->state == IDLE) {
            player->state = player->won ? WIN : LOSE;
            if (player->won) {
                voice_sound = S_CHEER;
            }
            player->delay = player->frame = 0;
        }
        if (player->frame < 4 && ++player->delay > 4) {
            player->delay = 0;
            ++player->frame;
        }
    }
}

/* isCollisionBetweenBallAndPlayerHappened (FUN_00403070) and
 * processCollisionBetweenBallAndPlayer (FUN_004030a0). Use an inclusive square hitbox. A
 * radial distance test would miss the corners. */
static void CONTACT(void) {
    int16_t offset = ball.x - player->x;
    if (magnitude(offset) > PLAYER_HALF || magnitude((int16_t)ball.y - player->y) > PLAYER_HALF) {
        player->touch = 0;
        return;
    }
    if (player->touch) {
        return;
    }
    player->touch = 1;
    /* A centered contact preserves vx. An offset of one or two truncates to zero. Only a
     * zero vx consumes a random number, even when a smash will immediately replace that
     * velocity. */
    if (offset < 0) {
        ball.vx = -third[-offset];
    } else if (offset > 0) {
        ball.vx = third[offset];
    }
    if (!ball.vx) {
        ball.vx = (int8_t)mod3(random15()) - 1;
    }
    ball.vy = -magnitude(ball.vy);
    if (ball.vy > -15) {
        ball.vy = -15;
    }
    if (player->state == HIT) {
        ball.vx = input->x ? 20 : 10;
        if (ball.x >= NET_X) {
            ball.vx = -ball.vx;
        }
        ball.fx = ball.x;
        ball.fy = ball.y;
        ball.vy = input->y ? (input->y < 0 ? ball.vy * 2 : -ball.vy * 2) : 0;
        ball.radius = BALL_RADIUS;
        ball.power = 1;
        sound = S_SMASH;
    } else {
        ball.power = 0;
    }
    /* Count a contact only once. A return by the human restarts the
     * decision about where to receive and clears the self-pass count. */
    if (anticipation && !(cpu_mask & (side ? CPU_RIGHT : CPU_LEFT))) {
        self_passes = 0;
        uint8_t early = (random15() & 15) < anticipation;
        /* A receiver knows when service starts. Cut the maximum delay
         * from 15 to 7 ticks on a power serve, whichever way it travels. */
        follow_ticks = early ? 0 : opening_shot && ball.power ? (rng & 7) : 15;
    } else if (anticipation && self_passes < SELF_PASS_LIMIT) {
        ++self_passes;
    }
    opening_shot = 0;
    ball.land = predict(ball.vx, ball.vy, 0);
    landing_known = 1;
}

#undef player
#undef input
#undef side
#undef opponent
#undef DECIDE
#undef MOVE
#undef CONTACT
