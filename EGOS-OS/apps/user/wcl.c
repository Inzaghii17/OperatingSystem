#include "app.h"
#include <string.h>

#define BUFSZ (BLOCK_SIZE + 1)

int main(int argc, char *argv[]) {

    if (argc < 2) {
        printf("Usage: wcl [FILE1] [FILE2] ...\n");
        return 1;
    }

    int grand_total = 0;

    /* Process each file argument */
    for (int a = 1; a < argc; a++) {

        char *fname = argv[a];
        int ino = dir_lookup(workdir_ino, fname);

        if (ino < 0) {
            printf("wcl: cannot open file %s\n", fname);
            continue;
        }

        char block[BUFSZ];
        uint off = 0;
        int seen_data = 0;
        char tail = '\n';   /* treat "no data" as newline */

        while (1) {
            /* clear block to allow strlen to measure text length */
            memset(block, 0, BUFSZ);

            int r = file_read(ino, off, block);
            if (r < 0)
                break;

            int n = strlen(block);
            if (n == 0)
                break;      /* EOF */

            seen_data = 1;

            /* count newline characters */
            for (int i = 0; i < n; i++) {
                if (block[i] == '\n')
                    grand_total++;
                tail = block[i];
            }

            /* if short block, stop reading further */
            if (n < BLOCK_SIZE)
                break;

            off += BLOCK_SIZE;
        }

        /* file does not end with newline ΓåÆ count last line */
        if (seen_data && tail != '\n')
            grand_total++;
    }

    printf("%d\n", grand_total);
    return 0;
}

