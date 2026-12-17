#include <stdio.h>
#include <stdlib.h>
#include "contracts.h"

int main() {
    int cmd;
    while (scanf("%d", &cmd) == 1) {
        if (cmd == 1) {
            float a, b;
            if (scanf("%f %f", &a, &b) == 2) {
                printf("Square: %f\n", Square(a, b));
            }
        } else if (cmd == 2) {
            long x;
            if (scanf("%ld", &x) == 1) {
                char* res = translation(x);
                if (res != NULL) {
                    printf("Translation: %s\n", res);
                    free(res);
                } else {
                    printf("Error: invalid input or memory allocation failed\n");
                }
            }
        } else {
            printf("Unknown command (use 1 or 2)\n");
        }
    }
    return 0;
}