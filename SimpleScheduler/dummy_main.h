#ifndef DUMMY_MAIN_H
#define DUMMY_MAIN_H

#include <signal.h>

int dummy_main(int argc, char **argv);

int main(int argc, char **argv) {
    /* Stop ourselves immediately. Scheduler will SIGCONT us when it's our turn. */
    raise(SIGSTOP);
    int ret = dummy_main(argc, argv);
    return ret;
}

/* Replace 'main' symbol in user program with dummy_main */
#define main dummy_main

#endif
