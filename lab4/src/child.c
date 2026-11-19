#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <math.h> // HUGE_VAL

#define SHM_LENGTH (1024 * 1024)   // 1 МБ
#define LINE_SIZE 4096

static void report_error(void *shm, size_t offset, const char *msg) {
    if (offset < SHM_LENGTH) {
        snprintf((char *)shm + offset, SHM_LENGTH - offset, "%s", msg);
    }
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <shm_file>\n", argv[0]);
        return 1;
    }

    int fd = open(argv[1], O_RDWR);
    if (fd == -1) {
        fprintf(stderr, "Error: open %s failed: %s\n", argv[1], strerror(errno));
        return 1;
    }

    void *shm = mmap(NULL, SHM_LENGTH, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (shm == MAP_FAILED) {
        fprintf(stderr, "Error: mmap failed: %s\n", strerror(errno));
        close(fd);
        return 1;
    }
    close(fd);

    size_t offset = 0; // текущая позиция записи

    char line[LINE_SIZE];
    int line_number = 0;

    while (fgets(line, sizeof(line), stdin) != NULL) {
        line_number++;

        int only_space = 1;
        for (char *c = line; *c; ++c) { // условие *c - пока не встретили '\0'
            if (*c != ' ' && *c != '\t' && *c != '\n' && *c != '\r') {
                only_space = 0;
                break;
            }
        }
        if (only_space) continue;

        char *p = line; // текущая позиция чтения в строке
        char *end;      // strtod запишет указатель на первый нераспознанный символ

        // первое число
        errno = 0;
        double res = strtod(p, &end);
        if (end == p) { // ничего не прочитано
            char msg[128];
            snprintf(msg, sizeof(msg), "Error: invalid input on line %d\n", line_number);
            report_error(shm, offset, msg);
            munmap(shm, SHM_LENGTH);
            return 3;
        }
        if (errno == ERANGE && (res == HUGE_VAL || res == -HUGE_VAL)) {
            char msg[128];
            snprintf(msg, sizeof(msg), "Error: overflow on line %d\n", line_number);
            report_error(shm, offset, msg);
            munmap(shm, SHM_LENGTH);
            return 3;
        }
        p = end;

        while (1) {
            while (*p == ' ' || *p == '\t') p++;
            if (*p == '\0' || *p == '\n' || *p == '\r') break;

            errno = 0;
            double x = strtod(p, &end);
            if (end == p) { // мусор вместо числа
                char msg[128];
                snprintf(msg, sizeof(msg), "Error: invalid input on line %d\n", line_number);
                report_error(shm, offset, msg);
                munmap(shm, SHM_LENGTH);
                return 3;
            }
            if (errno == ERANGE && (x == HUGE_VAL || x == -HUGE_VAL)) {
                char msg[128];
                snprintf(msg, sizeof(msg), "Error: overflow on line %d\n", line_number);
                report_error(shm, offset, msg);
                munmap(shm, SHM_LENGTH);
                return 3;
            }
            if (x == 0.0) {
                char msg[128];
                snprintf(msg, sizeof(msg), "Error: division by zero on line %d\n", line_number);
                report_error(shm, offset, msg);
                munmap(shm, SHM_LENGTH);
                return 2;
            }
            res /= x;
            p = end;
        }

        char buf[64];
        int n = snprintf(buf, sizeof(buf), "%g\n", res);
        if (n < 0) {
            char msg[128];
            snprintf(msg, sizeof(msg), "Error: formatting failed on line %d\n", line_number);
            report_error(shm, offset, msg);
            munmap(shm, SHM_LENGTH);
            return 3;
        }
        if (offset + (size_t)n > SHM_LENGTH) {
            char msg[128];
            snprintf(msg, sizeof(msg), "Error: shared memory buffer overflow on line %d\n", line_number);
            report_error(shm, offset, msg);
            munmap(shm, SHM_LENGTH);
            return 3;
        }
        memcpy((char *)shm + offset, buf, n);
        offset += n;
    }

    munmap(shm, SHM_LENGTH);
    return 0;
}