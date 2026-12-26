#include "scheduler.h"
#include <stdio.h>
#include <string.h>

int find_job_index_by_id(const Scheduler *sched, int id) {
    for (int i = 0; i < sched->job_count; i++) {
        if (sched->jobs[i].id == id) return i;
    }
    return -1;
}

int find_mutex_index(const Scheduler *sched, const char *name) {
    for (int i = 0; i < sched->mutex_count; i++) {
        if (strcmp(sched->mutexes[i].name, name) == 0) return i;
    }
    return -1;
}

static bool dfs_cycle(const Scheduler *sched, int u, int *color) {
    color[u] = 1; /* Серый: вершина в текущем пути обхода */
    for (int v = 0; v < sched->job_count; v++) {
        for (int k = 0; k < sched->jobs[v].dep_count; k++) {
            if (sched->jobs[v].dep_indices[k] == u) {
                if (color[v] == 1) return true;
                if (color[v] == 0 && dfs_cycle(sched, v, color)) return true;
            }
        }
    }
    color[u] = 2; /* Черный: вершина проверена */
    return false;
}

static void dfs_undirected(const Scheduler *sched, int u, bool *visited) {
    visited[u] = true;
    for (int k = 0; k < sched->jobs[u].dep_count; k++) {
        int parent = sched->jobs[u].dep_indices[k];
        if (!visited[parent]) dfs_undirected(sched, parent, visited);
    }
    for (int v = 0; v < sched->job_count; v++) {
        for (int k = 0; k < sched->jobs[v].dep_count; k++) {
            if (sched->jobs[v].dep_indices[k] == u && !visited[v]) {
                dfs_undirected(sched, v, visited);
            }
        }
    }
}

bool validate_dag(Scheduler *sched) {
    if (sched->max_parallel <= 0 || sched->job_count == 0) {
        fprintf(stderr, "[Ошибка валидации] Некорректный max_parallel или пустой список джобов\n");
        return false;
    }

    for (int i = 0; i < sched->job_count; i++) {
        for (int j = i + 1; j < sched->job_count; j++) {
            if (sched->jobs[i].id == sched->jobs[j].id) {
                fprintf(stderr, "[Ошибка валидации] Дублирующийся job_id=%d\n", sched->jobs[i].id);
                return false;
            }
        }
        if (sched->jobs[i].cmd[0] == '\0') {
            fprintf(stderr, "[Ошибка валидации] У job_id=%d пустая команда\n", sched->jobs[i].id);
            return false;
        }
        if (sched->jobs[i].has_mutex && find_mutex_index(sched, sched->jobs[i].mutex_name) < 0) {
            fprintf(stderr, "[Ошибка валидации] Неизвестный мьютекс '%s'\n", sched->jobs[i].mutex_name);
            return false;
        }
    }

    for (int i = 0; i < sched->job_count; i++) {
        for (int k = 0; k < sched->jobs[i].dep_count; k++) {
            int dep_id = sched->jobs[i].deps[k];
            int idx = find_job_index_by_id(sched, dep_id);
            if (idx < 0) {
                fprintf(stderr, "[Ошибка валидации] job_id=%d ссылается на несуществующий job_id=%d\n",
                        sched->jobs[i].id, dep_id);
                return false;
            }
            sched->jobs[i].dep_indices[k] = idx;
            sched->jobs[idx].out_degree++;
        }
    }

    int start_jobs = 0, end_jobs = 0;
    for (int i = 0; i < sched->job_count; i++) {
        if (sched->jobs[i].dep_count == 0) start_jobs++;
        if (sched->jobs[i].out_degree == 0) end_jobs++;
    }
    if (start_jobs == 0 || end_jobs == 0) {
        fprintf(stderr, "[Ошибка валидации] Нет стартовых или завершающих джобов\n");
        return false;
    }

    int color[MAX_JOBS] = {0};
    for (int i = 0; i < sched->job_count; i++) {
        if (color[i] == 0 && dfs_cycle(sched, i, color)) {
            fprintf(stderr, "[Ошибка валидации] В графе обнаружен цикл!\n");
            return false;
        }
    }

    bool visited[MAX_JOBS] = {false};
    dfs_undirected(sched, 0, visited);
    for (int i = 0; i < sched->job_count; i++) {
        if (!visited[i]) {
            fprintf(stderr, "[Ошибка валидации] Граф несвязный (недостижим job_id=%d)\n",
                    sched->jobs[i].id);
            return false;
        }
    }

    return true;
}