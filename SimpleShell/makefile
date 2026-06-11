CC = gcc
CFLAGS = -Wall

# Targets
all: simpleshell fib helloworld

simpleshell: simpleshell.c
	$(CC) $(CFLAGS) -o simpleshell simpleshell.c

fib: fib.c
	$(CC) $(CFLAGS) -o fib fib.c

helloworld: helloworld.c
	$(CC) $(CFLAGS) -o helloworld helloworld.c

# Clean target
clean:
	rm -f simpleshell fib helloworld


