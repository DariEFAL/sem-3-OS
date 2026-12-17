#include "contracts.h"
#include <stdlib.h>

float Square(float a, float b) {
    return 0.5f * a * b;
}

char* translation(long x) {
    if (x < 0) return NULL;

    char* res = (char*)malloc(65 * sizeof(char));
    if (res == NULL) return NULL;

    if (x == 0) {
        res[0] = '0';
        res[1] = '\0';
        return res;
    }

    char buf[65];
    int i = 0;
    while (x > 0) {
        buf[i++] = (char)((x % 3) + '0');
        x /= 3;
    }

    for (int j = 0; j < i; j++) {
        res[j] = buf[i - 1 - j];
    }
    res[i] = '\0';

    return res;
}
