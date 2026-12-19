#include "common.h"
#include <signal.h>
#include <sys/wait.h>

int my_id;
int parent_id;

int left_id = -1;
pid_t left_pid = -1;
void *left_sock = NULL;

int right_id = -1;
pid_t right_pid = -1;
void *right_sock = NULL;

void *ctx = NULL;
void *in_sock = NULL;
void *parent_sock = NULL;

int is_child_alive(pid_t pid) {
    if (pid <= 0) return 0;
    int status;
    pid_t res = waitpid(pid, &status, WNOHANG);
    if (res == 0) return 1;
    return 0;
}

void *connect_push(int id) {
    void *sock = zmq_socket(ctx, ZMQ_PUSH);
    int linger = 0;
    zmq_setsockopt(sock, ZMQ_LINGER, &linger, sizeof(linger));
    char addr[128];
    get_socket_addr(id, addr, sizeof(addr));
    zmq_connect(sock, addr);
    return sock;
}

pid_t spawn_worker(int child_id) {
    clean_socket_file(child_id);
    pid_t pid = fork();
    if (pid == 0) {
        char id_str[32], par_str[32];
        snprintf(id_str, sizeof(id_str), "%d", child_id);
        snprintf(par_str, sizeof(par_str), "%d", my_id);
        execl("./worker", "worker", id_str, par_str, NULL);
        perror("execl");
        exit(1);
    }
    return pid;
}

void find_substrings(const char *text, const char *pattern, char *out) {
    size_t plen = strlen(pattern);
    size_t tlen = strlen(text);
    if (plen == 0 || plen > tlen) {
        strcpy(out, "-1");
        return;
    }
    out[0] = '\0';
    int found = 0;
    size_t pos_out = 0;
    for (size_t i = 0; i <= tlen - plen; i++) {
        if (strncmp(text + i, pattern, plen) == 0) {
            int written = snprintf(out + pos_out, MAX_STR_LEN - pos_out, "%s%zu", found ? ";" : "", i);
            if (written > 0) pos_out += written;
            found = 1;
        }
    }
    if (!found) {
        strcpy(out, "-1");
    }
}

void destroy_subtree() {
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.type = MSG_REMOVE;
    msg.sender_id = my_id;

    if (left_id != -1) {
        if (is_child_alive(left_pid)) {
            msg.target_id = left_id;
            zmq_send(left_sock, &msg, sizeof(msg), 0);
            waitpid(left_pid, NULL, 0);
        }
        zmq_close(left_sock);
        clean_socket_file(left_id);
    }
    if (right_id != -1) {
        if (is_child_alive(right_pid)) {
            msg.target_id = right_id;
            zmq_send(right_sock, &msg, sizeof(msg), 0);
            waitpid(right_pid, NULL, 0);
        }
        zmq_close(right_sock);
        clean_socket_file(right_id);
    }
}

int main(int argc, char *argv[]) {
    if (argc < 3) return 1;
    my_id = atoi(argv[1]);
    parent_id = atoi(argv[2]);

    ctx = zmq_ctx_new();
    in_sock = zmq_socket(ctx, ZMQ_PULL);
    char my_addr[128];
    get_socket_addr(my_id, my_addr, sizeof(my_addr));
    if (zmq_bind(in_sock, my_addr) != 0) {
        perror("worker zmq_bind");
        return 1;
    }

    parent_sock = connect_push(parent_id);

    Message msg;
    while (1) {
        int rc = zmq_recv(in_sock, &msg, sizeof(msg), 0);
        if (rc <= 0) continue;

        if (msg.type == MSG_REPLY_CREATE || msg.type == MSG_REPLY_REMOVE ||
            msg.type == MSG_REPLY_EXEC || msg.type == MSG_REPLY_PINGALL) {
            zmq_send(parent_sock, &msg, sizeof(msg), 0);
            continue;
        }

        if (msg.type == MSG_CREATE) {
            if (msg.new_id < my_id) {
                if (left_id == -1) {
                    left_id = msg.new_id;
                    left_pid = spawn_worker(left_id);
                    left_sock = connect_push(left_id);
                    Message rep = { .type = MSG_REPLY_CREATE, .target_id = left_id, .pid = left_pid, .status = (left_pid > 0 ? 1 : 0) };
                    zmq_send(parent_sock, &rep, sizeof(rep), 0);
                } else if (is_child_alive(left_pid)) {
                    zmq_send(left_sock, &msg, sizeof(msg), 0);
                } else {
                    Message rep = { .type = MSG_REPLY_CREATE, .target_id = msg.new_id, .status = -1 };
                    zmq_send(parent_sock, &rep, sizeof(rep), 0);
                }
            } else {
                if (right_id == -1) {
                    right_id = msg.new_id;
                    right_pid = spawn_worker(right_id);
                    right_sock = connect_push(right_id);
                    Message rep = { .type = MSG_REPLY_CREATE, .target_id = right_id, .pid = right_pid, .status = (right_pid > 0 ? 1 : 0) };
                    zmq_send(parent_sock, &rep, sizeof(rep), 0);
                } else if (is_child_alive(right_pid)) {
                    zmq_send(right_sock, &msg, sizeof(msg), 0);
                } else {
                    Message rep = { .type = MSG_REPLY_CREATE, .target_id = msg.new_id, .status = -1 };
                    zmq_send(parent_sock, &rep, sizeof(rep), 0);
                }
            }
        } else if (msg.type == MSG_REMOVE) {
            if (msg.target_id == my_id) {
                destroy_subtree();
                Message rep = { .type = MSG_REPLY_REMOVE, .target_id = my_id, .status = 1 };
                zmq_send(parent_sock, &rep, sizeof(rep), 0);
                break;
            } else if (msg.target_id < my_id) {
                if (left_id == msg.target_id) {
                    int alive = is_child_alive(left_pid);
                    if (alive) {
                        zmq_send(left_sock, &msg, sizeof(msg), 0);
                        waitpid(left_pid, NULL, 0);
                    }
                    zmq_close(left_sock);
                    clean_socket_file(left_id);
                    left_id = -1;
                    left_pid = -1;
                    left_sock = NULL;
                    if (!alive) {
                        Message rep = { .type = MSG_REPLY_REMOVE, .target_id = msg.target_id, .status = 1 };
                        zmq_send(parent_sock, &rep, sizeof(rep), 0);
                    }
                } else if (left_id != -1 && is_child_alive(left_pid)) {
                    zmq_send(left_sock, &msg, sizeof(msg), 0);
                } else {
                    Message rep = { .type = MSG_REPLY_REMOVE, .target_id = msg.target_id, .status = -1 };
                    zmq_send(parent_sock, &rep, sizeof(rep), 0);
                }
            } else {
                if (right_id == msg.target_id) {
                    int alive = is_child_alive(right_pid);
                    if (alive) {
                        zmq_send(right_sock, &msg, sizeof(msg), 0);
                        waitpid(right_pid, NULL, 0);
                    }
                    zmq_close(right_sock);
                    clean_socket_file(right_id);
                    right_id = -1;
                    right_pid = -1;
                    right_sock = NULL;
                    if (!alive) {
                        Message rep = { .type = MSG_REPLY_REMOVE, .target_id = msg.target_id, .status = 1 };
                        zmq_send(parent_sock, &rep, sizeof(rep), 0);
                    }
                } else if (right_id != -1 && is_child_alive(right_pid)) {
                    zmq_send(right_sock, &msg, sizeof(msg), 0);
                } else {
                    Message rep = { .type = MSG_REPLY_REMOVE, .target_id = msg.target_id, .status = -1 };
                    zmq_send(parent_sock, &rep, sizeof(rep), 0);
                }
            }
        } else if (msg.type == MSG_EXEC) {
            if (msg.target_id == my_id) {
                Message rep;
                memset(&rep, 0, sizeof(rep));
                rep.type = MSG_REPLY_EXEC;
                rep.target_id = my_id;
                rep.status = 1;
                find_substrings(msg.text, msg.pattern, rep.result);
                zmq_send(parent_sock, &rep, sizeof(rep), 0);
            } else if (msg.target_id < my_id) {
                if (left_id != -1 && is_child_alive(left_pid)) {
                    zmq_send(left_sock, &msg, sizeof(msg), 0);
                } else {
                    Message rep = { .type = MSG_REPLY_EXEC, .target_id = msg.target_id, .status = -1 };
                    zmq_send(parent_sock, &rep, sizeof(rep), 0);
                }
            } else {
                if (right_id != -1 && is_child_alive(right_pid)) {
                    zmq_send(right_sock, &msg, sizeof(msg), 0);
                } else {
                    Message rep = { .type = MSG_REPLY_EXEC, .target_id = msg.target_id, .status = -1 };
                    zmq_send(parent_sock, &rep, sizeof(rep), 0);
                }
            }
        } else if (msg.type == MSG_PINGALL) {
            Message rep = { .type = MSG_REPLY_PINGALL, .target_id = my_id, .status = 1 };
            zmq_send(parent_sock, &rep, sizeof(rep), 0);

            if (left_id != -1 && is_child_alive(left_pid)) {
                zmq_send(left_sock, &msg, sizeof(msg), 0);
            }
            if (right_id != -1 && is_child_alive(right_pid)) {
                zmq_send(right_sock, &msg, sizeof(msg), 0);
            }
        }
    }

    zmq_close(in_sock);
    zmq_close(parent_sock);
    clean_socket_file(my_id);
    zmq_ctx_destroy(ctx);
    return 0;
}
