#include "common.h"
#include <pthread.h>
#include <signal.h>
#include <sys/wait.h>

typedef struct Node {
    int id;
    int alive;
    struct Node *left;
    struct Node *right;
} Node;

Node *tree_root = NULL;
pthread_mutex_t tree_mutex = PTHREAD_MUTEX_INITIALIZER;

int root_id = -1;
pid_t root_pid = -1;
void *root_sock = NULL;

void *ctx = NULL;
void *in_sock = NULL;
volatile int running = 1; //запрещает оптимизировать чтение переменной

int is_root_alive() {
    if (root_pid <= 0) return 0;
    int status;
    pid_t res = waitpid(root_pid, &status, WNOHANG);
    return (res == 0);
}

Node *bst_find(Node *cur, int id) {
    if (!cur) return NULL;
    if (id == cur->id) return cur;
    if (id < cur->id) return bst_find(cur->left, id);
    return bst_find(cur->right, id);
}

Node *bst_insert(Node *cur, int id) {
    if (!cur) {
        Node *n = (Node *)malloc(sizeof(Node));
        n->id = id;
        n->alive = 1;
        n->left = n->right = NULL;
        return n;
    }
    if (id < cur->id) cur->left = bst_insert(cur->left, id);
    else if (id > cur->id) cur->right = bst_insert(cur->right, id);
    return cur;
}

void bst_free_all(Node *cur) {
    if (!cur) return;
    bst_free_all(cur->left);
    bst_free_all(cur->right);
    free(cur);
}

Node *bst_remove_subtree(Node *cur, int target_id) {
    if (!cur) return NULL;
    if (cur->id == target_id) {
        bst_free_all(cur);
        return NULL;
    }
    if (target_id < cur->id) cur->left = bst_remove_subtree(cur->left, target_id);
    else cur->right = bst_remove_subtree(cur->right, target_id);
    return cur;
}

void bst_reset_alive(Node *cur) {
    if (!cur) return;
    cur->alive = 0;
    bst_reset_alive(cur->left);
    bst_reset_alive(cur->right);
}

void bst_collect_dead(Node *cur, int *first) {
    if (!cur) return;
    bst_collect_dead(cur->left, first);
    if (!cur->alive) {
        printf("%s%d", (*first) ? "" : ";", cur->id);
        *first = 0;
    }
    bst_collect_dead(cur->right, first);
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

pid_t spawn_root_worker(int child_id) {
    clean_socket_file(child_id);
    pid_t pid = fork();
    if (pid == 0) {
        char id_str[32], par_str[32];
        snprintf(id_str, sizeof(id_str), "%d", child_id);
        snprintf(par_str, sizeof(par_str), "%d", MASTER_ID);
        execl("./worker", "worker", id_str, par_str, NULL);
        perror("execl");
        exit(1);
    }
    return pid;
}

void *receiver_thread(void *arg) {
    (void)arg;
    Message msg;
    while (running) {
        int rc = zmq_recv(in_sock, &msg, sizeof(msg), 0);
        if (rc <= 0) continue;

        if (msg.type == MSG_REPLY_CREATE) {
            if (msg.status == 1) {
                pthread_mutex_lock(&tree_mutex);
                tree_root = bst_insert(tree_root, msg.target_id);
                pthread_mutex_unlock(&tree_mutex);
                printf("Ok: %d\n", msg.pid);
            } else if (msg.status == -1) {
                printf("Error: Parent is unavailable\n");
            } else {
                printf("Error: Failed to create worker\n");
            }
            fflush(stdout);
        } else if (msg.type == MSG_REPLY_REMOVE) {
            if (msg.status == 1) {
                pthread_mutex_lock(&tree_mutex);
                tree_root = bst_remove_subtree(tree_root, msg.target_id);
                pthread_mutex_unlock(&tree_mutex);
                printf("Ok\n");
            } else {
                printf("Error: Node is unavailable\n");
            }
            fflush(stdout);
        } else if (msg.type == MSG_REPLY_EXEC) {
            if (msg.status == 1) {
                printf("Ok:%d: %s\n", msg.target_id, msg.result);
            } else {
                printf("Error:%d: Node is unavailable\n", msg.target_id);
            }
            fflush(stdout);
        } else if (msg.type == MSG_REPLY_PINGALL) {
            pthread_mutex_lock(&tree_mutex);
            Node *n = bst_find(tree_root, msg.target_id);
            if (n) n->alive = 1;
            pthread_mutex_unlock(&tree_mutex);
        }
    }
    return NULL;
}

void trim_newline(char *s) {
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r')) {
        s[--len] = '\0';
    }
}

int main() {
    clean_socket_file(MASTER_ID);
    ctx = zmq_ctx_new();
    in_sock = zmq_socket(ctx, ZMQ_PULL);

    int rcvtimeo = 100;
    zmq_setsockopt(in_sock, ZMQ_RCVTIMEO, &rcvtimeo, sizeof(rcvtimeo));

    char master_addr[128];
    get_socket_addr(MASTER_ID, master_addr, sizeof(master_addr));
    if (zmq_bind(in_sock, master_addr) != 0) {
        perror("master zmq_bind");
        return 1;
    }

    pthread_t recv_tid;
    pthread_create(&recv_tid, NULL, receiver_thread, NULL);

    char line[MAX_STR_LEN];
    while (fgets(line, sizeof(line), stdin)) {
        trim_newline(line);
        if (strlen(line) == 0) continue;

        char cmd[32];
        int id = 0, parent = -1;
        int parsed = sscanf(line, "%31s %d %d", cmd, &id, &parent);

        if (strcmp(cmd, "create") == 0 && parsed >= 2) {
            pthread_mutex_lock(&tree_mutex);
            int exists = (bst_find(tree_root, id) != NULL);
            Node *par_node = (parsed >= 3 && parent != -1) ? bst_find(tree_root, parent) : NULL;
            pthread_mutex_unlock(&tree_mutex);

            if (exists) {
                printf("Error: Already exists\n");
                continue;
            }
            if (parsed >= 3 && parent != -1 && !par_node) {
                printf("Error: Parent not found\n");
                continue;
            }

            if (root_id == -1) {
                pid_t pid = spawn_root_worker(id);
                if (pid > 0) {
                    root_id = id;
                    root_pid = pid;
                    root_sock = connect_push(id);
                    pthread_mutex_lock(&tree_mutex);
                    tree_root = bst_insert(tree_root, id);
                    pthread_mutex_unlock(&tree_mutex);
                    printf("Ok: %d\n", pid);
                } else {
                    printf("Error: Fork failed\n");
                }
            } else {
                if (!is_root_alive()) {
                    printf("Error: Parent is unavailable\n");
                    continue;
                }
                Message msg;
                memset(&msg, 0, sizeof(msg));
                msg.type = MSG_CREATE;
                msg.new_id = id;
                msg.sender_id = MASTER_ID;
                zmq_send(root_sock, &msg, sizeof(msg), 0);
            }
        } else if (strcmp(cmd, "remove") == 0 && parsed >= 2) {
            pthread_mutex_lock(&tree_mutex);
            int exists = (bst_find(tree_root, id) != NULL);
            pthread_mutex_unlock(&tree_mutex);

            if (!exists) {
                printf("Error: Not found\n");
                continue;
            }

            if (id == root_id) {
                if (is_root_alive()) {
                    Message msg;
                    memset(&msg, 0, sizeof(msg));
                    msg.type = MSG_REMOVE;
                    msg.target_id = id;
                    msg.sender_id = MASTER_ID;
                    zmq_send(root_sock, &msg, sizeof(msg), 0);
                    waitpid(root_pid, NULL, 0);
                }
                zmq_close(root_sock);
                clean_socket_file(root_id);
                root_id = -1;
                root_pid = -1;
                root_sock = NULL;
                pthread_mutex_lock(&tree_mutex);
                bst_free_all(tree_root);
                tree_root = NULL;
                pthread_mutex_unlock(&tree_mutex);
                printf("Ok\n");
            } else {
                if (!is_root_alive()) {
                    printf("Error: Node is unavailable\n");
                    continue;
                }
                Message msg;
                memset(&msg, 0, sizeof(msg));
                msg.type = MSG_REMOVE;
                msg.target_id = id;
                msg.sender_id = MASTER_ID;
                zmq_send(root_sock, &msg, sizeof(msg), 0);
            }
        } else if (strcmp(cmd, "exec") == 0 && parsed >= 2) {
            static char text_buf[MAX_STR_LEN];
            static char pat_buf[1024];

            if (!fgets(text_buf, sizeof(text_buf), stdin)) break;
            if (!fgets(pat_buf, sizeof(pat_buf), stdin)) break;
            trim_newline(text_buf);
            trim_newline(pat_buf);

            pthread_mutex_lock(&tree_mutex);
            int exists = (bst_find(tree_root, id) != NULL);
            pthread_mutex_unlock(&tree_mutex);

            if (!exists) {
                printf("Error:%d: Not found\n", id);
                continue;
            }
            if (root_id == -1 || !is_root_alive()) {
                printf("Error:%d: Node is unavailable\n", id);
                continue;
            }

            Message msg;
            memset(&msg, 0, sizeof(msg));
            msg.type = MSG_EXEC;
            msg.target_id = id;
            msg.sender_id = MASTER_ID;
            snprintf(msg.text, sizeof(msg.text), "%s", text_buf);
            snprintf(msg.pattern, sizeof(msg.pattern), "%s", pat_buf);
            zmq_send(root_sock, &msg, sizeof(msg), 0);
        } else if (strcmp(cmd, "pingall") == 0) {
            pthread_mutex_lock(&tree_mutex);
            int empty = (tree_root == NULL);
            bst_reset_alive(tree_root);
            pthread_mutex_unlock(&tree_mutex);

            if (empty) {
                printf("Ok: -1\n");
                continue;
            }

            if (root_id != -1 && is_root_alive()) {
                Message msg;
                memset(&msg, 0, sizeof(msg));
                msg.type = MSG_PINGALL;
                msg.sender_id = MASTER_ID;
                zmq_send(root_sock, &msg, sizeof(msg), 0);
                usleep(200000);
            }

            pthread_mutex_lock(&tree_mutex);
            printf("Ok: ");
            int first = 1;
            bst_collect_dead(tree_root, &first);
            if (first) {
                printf("-1");
            }
            printf("\n");
            pthread_mutex_unlock(&tree_mutex);
        } else {
            printf("Error: Unknown command\n");
        }
    }

    running = 0;
    pthread_join(recv_tid, NULL);

    if (root_id != -1) {
        if (is_root_alive()) {
            Message msg;
            memset(&msg, 0, sizeof(msg));
            msg.type = MSG_REMOVE;
            msg.target_id = root_id;
            msg.sender_id = MASTER_ID;
            zmq_send(root_sock, &msg, sizeof(msg), 0);
            waitpid(root_pid, NULL, 0);
        }
        zmq_close(root_sock);
        clean_socket_file(root_id);
    }

    pthread_mutex_lock(&tree_mutex);
    bst_free_all(tree_root);
    tree_root = NULL;
    pthread_mutex_unlock(&tree_mutex);

    zmq_close(in_sock);
    clean_socket_file(MASTER_ID);
    zmq_ctx_destroy(ctx);
    return 0;
}