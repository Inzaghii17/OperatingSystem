#include <stdio.h>
#include <stdlib.h>

long long fib(int n) {
    if (n <= 1) return n;
    return fib(n-1) + fib(n-2);
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        printf("error has occured");
        return 1;
    }

    int n = atoi(argv[1]);

    
    printf("fib(%d) = %lld\n", n, fib(n));
    return 0;
    
}
