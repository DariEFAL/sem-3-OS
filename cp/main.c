#include "scheduler.h"

#include <stdio.h>
#include <stdlib.h>

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Использование: %s <config.yaml> [max_parallel]\n", argv[0]);
        return EXIT_FAILURE;
    }

    Scheduler sched;
    if (!parse_yaml_config(argv[1], &sched)) {
        return EXIT_FAILURE;
    }

    if (argc >= 3) {
        sched.max_parallel = atoi(argv[2]);
    }

    if (!validate_dag(&sched)) {
        return EXIT_FAILURE;
    }
    printf("[OK] Проверка DAG пройдена: циклов нет, 1 компонента связности, джоб: %d\n",
           sched.job_count);

    if (!init_system_mutexes(&sched)) {
        cleanup_system_mutexes(&sched);
        return EXIT_FAILURE;
    }

    bool ok = run_scheduler(&sched);
    cleanup_system_mutexes(&sched);

    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}