CC=gcc
CFLAGS=-std=c11 -O2 -Wall

all: SimpleShell SimpleScheduler test_prog

SimpleShell: SimpleShell.c
        $(CC) $(CFLAGS) -o SimpleShell SimpleShell.c -lrt -pthread

SimpleScheduler: SimpleScheduler.c
        $(CC) $(CFLAGS) -o SimpleScheduler SimpleScheduler.c -lrt -pthread

test_prog: test_prog.c
        $(CC) $(CFLAGS) -o test_prog test_prog.c

clean:
        rm -f SimpleShell SimpleScheduler test_prog
