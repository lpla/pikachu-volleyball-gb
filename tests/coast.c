/* Trace the scenery model without an LCD. Supply the same seed to cloud_and_wave.js to
 * test identical wave delays. */
#include <stdio.h>
#include "beach.h"
int main(void) {
    Beach beach;
    beach_reset(&beach);
    for (unsigned step = 0; step < 8192; ++step) {
        beach_advance(&beach);
        printf("%d %d %u %u %u\n", beach.height, beach.velocity, cloud_pattern(&beach),
               wave_pattern(&beach), beach.seed);
    }
}
