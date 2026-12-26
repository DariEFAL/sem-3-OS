#define _POSIX_C_SOURCE 200809L
#include "scheduler.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static char *trim(char *s) {
    if (!s) return s;
    while (isspace((unsigned char)*s)) s++;
    if (*s == '\0') return s;
    char *end = s + strlen(s) - 1;
    while (end > s && isspace((unsigned char)*end)) {
        *end = '\0';
        end--;
    }
    return s;
}

static void strip_quotes(char *s) {
    size_t len = strlen(s);
    if (len >= 2 && ((s[0] == '"' && s[len - 1] == '"') ||
                     (s[0] == '\'' && s[len - 1] == '\''))) {
        memmove(s, s + 1, len - 2);
        s[len - 2] = '\0';
    }
}

static void parse_deps_list(const char *raw, Job *job) {
    char buf[MAX_LINE];
    strncpy(buf, raw, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    char *p = trim(buf);
    if (p[0] == '[') p++;
    size_t len = strlen(p);
    if (len > 0 && p[len - 1] == ']') p[len - 1] = '\0';

    char *token = strtok(p, ",");
    while (token != NULL) {
        char *num_str = trim(token);
        if (*num_str != '\0' && job->dep_count < MAX_DEPS) {
            job->deps[job->dep_count++] = atoi(num_str);
        }
        token = strtok(NULL, ",");
    }
}

bool parse_yaml_config(const char *filename, Scheduler *sched) {
    FILE *fp = fopen(filename, "r");
    if (!fp) {
        perror("Ошибка открытия конфигурационного файла");
        return false;
    }

    memset(sched, 0, sizeof(Scheduler));
    sched->max_parallel = 2;

    enum { SEC_NONE, SEC_MUTEXES, SEC_JOBS } section = SEC_NONE;
    char line[MAX_LINE];
    int current_job = -1;

    while (fgets(line, sizeof(line), fp) != NULL) {
        char *comment = strchr(line, '#');
        if (comment) *comment = '\0';

        char *t = trim(line);
        if (*t == '\0') continue;

        if (strncmp(t, "max_parallel:", 13) == 0) {
            sched->max_parallel = atoi(trim(t + 13));
            continue;
        }
        if (strcmp(t, "mutexes:") == 0) {
            section = SEC_MUTEXES;
            continue;
        }
        if (strcmp(t, "jobs:") == 0) {
            section = SEC_JOBS;
            continue;
        }

        if (section == SEC_MUTEXES && t[0] == '-') {
            char *mname = trim(t + 1);
            strip_quotes(mname);
            if (*mname != '\0' && sched->mutex_count < MAX_MUTEXES) {
                MutexEntry *m = &sched->mutexes[sched->mutex_count++];
                strncpy(m->name, mname, MAX_STR - 1);
                snprintf(m->sem_path, MAX_STR, "/dag_mtx_%d_%s", (int)getpid(), mname);
                m->sem = SEM_FAILED;
            }
            continue;
        }

        if (section == SEC_JOBS) {
            if (t[0] == '-') {
                if (sched->job_count >= MAX_JOBS) {
                    fprintf(stderr, "Превышено максимальное число джобов (%d)\n", MAX_JOBS);
                    fclose(fp);
                    return false;
                }
                current_job = sched->job_count++;
                memset(&sched->jobs[current_job], 0, sizeof(Job));
                t = trim(t + 1);
                if (*t == '\0') continue;
            }

            if (current_job < 0) continue;
            Job *job = &sched->jobs[current_job];

            char *colon = strchr(t, ':');
            if (!colon) continue;

            *colon = '\0';
            char *key = trim(t);
            char *val = trim(colon + 1);
            strip_quotes(val);

            if (strcmp(key, "id") == 0) {
                job->id = atoi(val);
            } else if (strcmp(key, "cmd") == 0) {
                strncpy(job->cmd, val, MAX_STR - 1);
            } else if (strcmp(key, "deps") == 0) {
                parse_deps_list(val, job);
            } else if (strcmp(key, "mutex") == 0 && *val != '\0') {
                strncpy(job->mutex_name, val, MAX_STR - 1);
                job->has_mutex = true;
            }
        }
    }

    fclose(fp);
    return true;
}