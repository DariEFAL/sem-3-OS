#include <stdio.h>
#include <stdlib.h>
#include <dlfcn.h>

typedef float (*SquareFunc)(float, float);
typedef char* (*TransFunc)(long);

int load_library(const char* path, void** handle, SquareFunc* sq, TransFunc* tr) {
    if (*handle != NULL) {
        dlclose(*handle);
        *handle = NULL;
    }

    *handle = dlopen(path, RTLD_LAZY);
    if (*handle == NULL) {
        fprintf(stderr, "dlopen error: %s\n", dlerror());
        return 0;
    }

    dlerror();

    *sq = (SquareFunc)dlsym(*handle, "Square");
    char* err = dlerror();
    if (err != NULL) {
        fprintf(stderr, "dlsym Square error: %s\n", err);
        dlclose(*handle);
        *handle = NULL;
        return 0;
    }

    *tr = (TransFunc)dlsym(*handle, "translation");
    err = dlerror();
    if (err != NULL) {
        fprintf(stderr, "dlsym translation error: %s\n", err);
        dlclose(*handle);
        *handle = NULL;
        return 0;
    }

    return 1;
}

int main() {
    const char* lib_paths[2] = {"./lib1.so", "./lib2.so"};
    int current_lib = 0;

    void* handle = NULL;
    SquareFunc Square = NULL;
    TransFunc translation = NULL;

    if (!load_library(lib_paths[current_lib], &handle, &Square, &translation)) {
        return 1;
    }

    int cmd;
    while (scanf("%d", &cmd) == 1) {
        if (cmd == 0) {
            int next_lib = 1 - current_lib;
            if (load_library(lib_paths[next_lib], &handle, &Square, &translation)) {
                current_lib = next_lib;
                printf("Switched to %s\n", lib_paths[current_lib]);
            } else {
                fprintf(stderr, "Failed to switch library\n");
                return 1;
            }
        } else if (cmd == 1) {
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
            printf("Unknown command (use 0, 1 or 2)\n");
        }
    }

    if (handle != NULL) {
        dlclose(handle);
    }
    return 0;
}