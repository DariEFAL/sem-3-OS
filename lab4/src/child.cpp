#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

#define LINE_SIZE 4096

int main(void) {
    char line[LINE_SIZE];
    int line_number = 0;

    while (fgets(line, sizeof(line), stdin) != NULL) {
        line_number++;

        int only_space = 1;
        for (char *c = line; *c; ++c) { //условие *c - пока не встретили '\0'
            if (*c != ' ' && *c != '\t' && *c != '\n' && *c != '\r') {
                only_space = 0;
                break;
            }
        }
        if (only_space) continue;

        char *p = line; //текущая позиция чтения в строке. Начинаем с начала
        char *end; //strtod запишет указатель на первый нераспознанный символ

        // первое число
        errno = 0;
        double res = strtod(p, &end);
        if (end == p) { // ничего не прочитано
           printf("Error: invalid input on line %d\n", line_number);
            return 3;
        }
        if (errno == ERANGE) {
            //проверка на переполнение
            //Проверка res == ±HUGE_VAL нужна, чтобы отличить переполнение от underflow (там errno == ERANGE, но res близко к нулю, а не к бесконечности)
            //я убрала это проверку
            printf("Error: overflow on line %d\n", line_number);
            return 3;
        }
        p = end;

        while (1) {
            while (*p == ' ' || *p == '\t') p++;
            if (*p == '\0' || *p == '\n' || *p == '\r') break;

            errno = 0;
            double x = strtod(p, &end);
            if (end == p) { // мусор вместо числа
                printf("Error: invalid input on line %d\n", line_number);
                return 3;
            }
            if (errno == ERANGE) {
                printf("Error: overflow on line %d\n", line_number);
                return 3;
            }
            if (x == 0.0) {
                printf("Error: division by zero on line %d\n", line_number);
                return 2;
            }
            res /= x;
            p = end;
        }

        printf("%g\n", res);
        fflush(stdout);
    }

    return 0;
}