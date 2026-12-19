#ifndef COMMON_H
#define COMMON_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <zmq.h>

#define MASTER_ID -1
#define MAX_STR_LEN 100005

typedef enum {
    MSG_CREATE,
    MSG_REMOVE,
    MSG_EXEC,
    MSG_PINGALL,
    MSG_REPLY_CREATE,
    MSG_REPLY_REMOVE,
    MSG_REPLY_EXEC,
    MSG_REPLY_PINGALL
} MsgType;

typedef struct {
    MsgType type;
    int target_id;
    int sender_id;
    int new_id;
    pid_t pid;
    int status;
    char text[MAX_STR_LEN];
    char pattern[1024];
    char result[MAX_STR_LEN];
} Message;

static inline void get_socket_addr(int id, char *buf, size_t size) {
    snprintf(buf, size, "ipc:///tmp/os_lab6_node_%d.ipc", id);
}

static inline void clean_socket_file(int id) {
    char path[128];
    snprintf(path, sizeof(path), "/tmp/os_lab6_node_%d.ipc", id);
    unlink(path);
}

#endif