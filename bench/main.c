/* M1 device benchmark — driver.
 *
 * Runs meminfo, then the sprites bench (60 s), then the map bench (30 s),
 * writing a combined results block to /mnt/SDCARD/App/ROBench/results.txt and
 * echoing it to stdout. The launcher (launch.sh) runs this from the app
 * directory, so the results file lands next to the binary where the host can
 * read it back from E:\ROBench\results.txt.
 */
#include "bench.h"

#include <stdio.h>
#include <stdlib.h>

#define RESULTS_PATH "/mnt/SDCARD/App/ROBench/results.txt"

int main(void)
{
    FILE *out = fopen(RESULTS_PATH, "w");
    if (!out)
        out = stdout; /* fall back if the SD path is not writable */

    fprintf(out, "M1 ROBench results\n");
    fprintf(out, "==================\n\n");

    bench_meminfo(out);
    bench_sprites(out);
    bench_map(out);

    if (out != stdout) {
        fclose(out);
        fprintf(stdout, "results written to %s\n", RESULTS_PATH);
    }
    return 0;
}
