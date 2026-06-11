#include "app.h"
#include <string.h>

#define MAX_LINE 2048

int main(int argc, char *argv[]) {

    if (argc != 3) {
        printf("Usage: grep [PATTERN] [FILE]\n");
        return 1;
    }

    char *pat = argv[1];
    char *fname = argv[2];

    int ino = dir_lookup(workdir_ino, fname);
    if (ino < 0) {
        printf("grep: cannot open file %s\n", fname);
        return 1;
    }

    char blk[BLOCK_SIZE + 1];
    char line[MAX_LINE];

    int idx = 0;          // index in line buffer
    uint off = 0;         // file offset

    while (1) {
        /* Clear block buffer to safely use strlen */
        memset(blk, 0, BLOCK_SIZE + 1);

        int r = file_read(ino, off, blk);

        /* Stop on any read error */
        if (r < 0)
            break;

        /* strlen() gives the amount of valid text data */
        int n = strlen(blk);

        /* End of file */
        if (n == 0)
            break;

        for (int i = 0; i < n; i++) {
            char ch = blk[i];

            if (ch == '\n') {
                /* Close the line and test */
                line[idx] = '\0';

                if (strstr(line, pat))
                    printf("%s\n", line);

                idx = 0;         // reset for next line
            }
            else {
                /* Append safely */
                if (idx < MAX_LINE - 1)
                    line[idx++] = ch;
            }
        }

        /* Stop early if this was a short block */
        if (n < BLOCK_SIZE)
            break;

        off += BLOCK_SIZE;
    }

    /* Final partial line (missing newline) */
    if (idx > 0) {
        line[idx] = '\0';
        if (strstr(line, pat))
            printf("%s\n", line);
    }

    return 0;
}

