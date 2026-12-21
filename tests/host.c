#include <stdlib.h>
#include "record.h"
#include "round.h"
/* Line protocol for tests/oracle.mjs. Each line contains an operation and six integers.
 * The scalar build never loads the cartridge tables. */
enum { BEGIN, SERVE, STEP, WINNER, PREDICT };
#ifdef SIM_TABLES
uint8_t flight_rom[65536];
uint8_t shot_rom[524288];
static void load_tables(void) {
    FILE *shot = fopen("build/shots.bin", "rb");
    if (!shot || fread(shot_rom, 1, 524288, shot) != 524288) {
        exit(1);
    }
    fclose(shot);
    FILE *lut = fopen("build/flight.bin", "rb");
    if (!lut || fread(flight_rom, 1, 65536, lut) != 65536) {
        exit(1);
    }
    fclose(lut);
}
#endif
int main(void) {
#ifdef SIM_TABLES
    load_tables();
#endif
    int op, a, b, c, d, e, f;
    while (scanf("%d %d %d %d %d %d %d", &op, &a, &b, &c, &d, &e, &f) == 7) {
        if (op == BEGIN) {
            new_match(a, b);
        } else if (op == SERVE) {
            serve(a);
        } else if (op == STEP) {
            in1 = (Input){a, b, c};
            in2 = (Input){d, e, f};
            step();
            record(stdout, on_floor, &ball, &left, &right, &in1, &in2, rng);
            advance_flash();
        } else if (op == WINNER) {
            declare_winner(a);
        } else if (op == PREDICT) {
            ball.x = a;
            ball.y = b;
            printf("%d\n", predict(c, d, e));
        }
    }
    return ferror(stdout);
}
