#define _POSIX_C_SOURCE 200809L
#include "scheduler.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

bool init_system_mutexes(Scheduler *sched) {
    for (int i = 0; i < sched->mutex_count; i++) {
        sem_unlink(sched->mutexes[i].sem_path);
        sched->mutexes[i].sem = sem_open(sched->mutexes[i].sem_path, O_CREAT | O_EXCL, 0600, 1);
        if (sched->mutexes[i].sem == SEM_FAILED) {
            perror("Ошибка sem_open");
            return false;
        }
    }
    return true;
}

void cleanup_system_mutexes(Scheduler *sched) {
    for (int i = 0; i < sched->mutex_count; i++) {
        if (sched->mutexes[i].sem != SEM_FAILED && sched->mutexes[i].sem != NULL) {
            sem_close(sched->mutexes[i].sem);
            sem_unlink(sched->mutexes[i].sem_path);
            sched->mutexes[i].sem = SEM_FAILED;
        }
    }
}

//проверяет перешли ли все родители в статус job DOne
static bool are_deps_completed(const Scheduler *sched, int job_idx) {
    const Job *job = &sched->jobs[job_idx];
    for (int k = 0; k < job->dep_count; k++) {
        int parent_idx = job->dep_indices[k];
        if (sched->jobs[parent_idx].state != JOB_DONE) return false;
    }
    return true;
}

static pid_t spawn_job(const Scheduler *sched, const Job *job) {
    sem_t *job_sem = NULL;
    if (job->has_mutex) {
        int m_idx = find_mutex_index(sched, job->mutex_name);
        if (m_idx >= 0) job_sem = sched->mutexes[m_idx].sem;
    }

    pid_t pid = fork();
    if (pid < 0) {
        perror("Ошибка fork");
        return -1;
    }

    if (pid == 0) {
        if (job_sem != NULL) {
            printf("[Job %d | PID %d] Ожидание мьютекса '%s'...\n",
                   job->id, (int)getpid(), job->mutex_name);
            fflush(stdout);
            if (sem_wait(job_sem) != 0) _exit(127);
            printf("[Job %d | PID %d] Захватил мьютекс '%s'\n",
                   job->id, (int)getpid(), job->mutex_name);
            fflush(stdout);
        }

        pid_t cmd_pid = fork();
        if (cmd_pid < 0) {
            if (job_sem != NULL) sem_post(job_sem);
            _exit(127);
        }
        if (cmd_pid == 0) {
            execl("/bin/sh", "sh", "-c", job->cmd, (char *)NULL);
            _exit(127);
        }

        int cmd_status = 0;
        waitpid(cmd_pid, &cmd_status, 0);

        if (job_sem != NULL) {
            printf("[Job %d | PID %d] Освобождает мьютекс '%s'\n",
                   job->id, (int)getpid(), job->mutex_name);
            fflush(stdout);
            sem_post(job_sem);
        }

        if (WIFEXITED(cmd_status)) _exit(WEXITSTATUS(cmd_status));
        _exit(1);
    }

    return pid;
}

static void abort_all_running_jobs(Scheduler *sched) {
    fprintf(stderr, "\n[ABORT] Прерывание всех запущенных джобов!\n");
    for (int i = 0; i < sched->job_count; i++) {
        if (sched->jobs[i].state == JOB_RUNNING && sched->jobs[i].pid > 0) {
            fprintf(stderr, "[ABORT] Отправка SIGKILL процессу job_id=%d (PID %d)\n",
                    sched->jobs[i].id, (int)sched->jobs[i].pid);
            kill(sched->jobs[i].pid, SIGKILL);
        }
    }
    for (int i = 0; i < sched->job_count; i++) {
        if (sched->jobs[i].state == JOB_RUNNING && sched->jobs[i].pid > 0) {
            int st = 0;
            waitpid(sched->jobs[i].pid, &st, 0);
            sched->jobs[i].state = JOB_FAILED;
        }
    }
}

bool run_scheduler(Scheduler *sched) {
    int completed_count = 0;
    int running_count = 0;

    printf("=== Запуск планировщика DAG (макс. параллельных процессов: %d) ===\n",
           sched->max_parallel);

    while (completed_count < sched->job_count) {
        for (int i = 0; i < sched->job_count && running_count < sched->max_parallel; i++) {
            if (sched->jobs[i].state == JOB_PENDING && are_deps_completed(sched, i)) {
                pid_t pid = spawn_job(sched, &sched->jobs[i]);
                if (pid < 0) {
                    abort_all_running_jobs(sched);
                    return false;
                }
                sched->jobs[i].pid = pid;
                sched->jobs[i].state = JOB_RUNNING;
                running_count++;
                printf("[START] Запущена job_id=%d (PID %d): %s\n",
                       sched->jobs[i].id, (int)pid, sched->jobs[i].cmd);
            }
        }

        if (running_count == 0) return false;

        int status = 0;
        pid_t finished_pid = waitpid(-1, &status, 0);
        if (finished_pid < 0) {
            if (errno == EINTR) continue;
            perror("Ошибка waitpid");
            abort_all_running_jobs(sched);
            return false;
        }

        int finished_idx = -1;
        for (int i = 0; i < sched->job_count; i++) {
            if (sched->jobs[i].state == JOB_RUNNING && sched->jobs[i].pid == finished_pid) {
                finished_idx = i;
                break;
            }
        }
        if (finished_idx < 0) continue;

        running_count--;
        Job *fjob = &sched->jobs[finished_idx];

        if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
            fjob->state = JOB_DONE;
            completed_count++;
            printf("[DONE]  Успешно завершилась job_id=%d (PID %d)\n",
                   fjob->id, (int)finished_pid);
        } else {
            int code = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
            fprintf(stderr, "[FAIL]  Джоба job_id=%d (PID %d) упала с ошибкой (код %d)!\n",
                    fjob->id, (int)finished_pid, code);
            fjob->state = JOB_FAILED;
            abort_all_running_jobs(sched);
            return false;
        }
    }

    printf("=== Все джобы DAG успешно выполнены! ===\n");
    return true;
}