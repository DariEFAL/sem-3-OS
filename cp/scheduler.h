#ifndef SCHEDULER_H
#define SCHEDULER_H

#include <semaphore.h>
#include <stdbool.h>
#include <sys/types.h>

#define MAX_JOBS 128
#define MAX_DEPS 32
#define MAX_MUTEXES 64
#define MAX_STR 256
#define MAX_LINE 512

typedef enum {
    JOB_PENDING = 0,
    JOB_RUNNING = 1,
    JOB_DONE = 2,
    JOB_FAILED = 3
} JobState;

typedef struct {
    int id;
    char cmd[MAX_STR];
    int deps[MAX_DEPS];
    int dep_count;
    char mutex_name[MAX_STR];
    bool has_mutex;

    int dep_indices[MAX_DEPS];
    int out_degree;
    JobState state;
    pid_t pid;
} Job;

typedef struct {
    ///dag_mtx_<pid>_mutex_1
    char name[MAX_STR];
    char sem_path[MAX_STR];
    sem_t *sem;
} MutexEntry;

typedef struct {
    int max_parallel;
    Job jobs[MAX_JOBS];
    int job_count;
    MutexEntry mutexes[MAX_MUTEXES];
    int mutex_count;
} Scheduler;

/* Общие функции поиска */
int find_job_index_by_id(const Scheduler *sched, int id);
int find_mutex_index(const Scheduler *sched, const char *name);

/* Модуль парсинга (parser.c) */
bool parse_yaml_config(const char *filename, Scheduler *sched);

/* Модуль проверки графа (validator.c) */
bool validate_dag(Scheduler *sched);

/* Модуль исполнения и синхронизации (runner.c) */
bool init_system_mutexes(Scheduler *sched);
void cleanup_system_mutexes(Scheduler *sched);
bool run_scheduler(Scheduler *sched);

#endif