#include <stdio.h>
#include <string.h>
#include <fcntl.h>      // open
#include <unistd.h>
#include <stdlib.h>      // exit
#include <sys/wait.h>   // waitpid, WIFEXITED, WEXITSTATUS
#include <errno.h>
#include <string.h>      // std::strerror

#define MAX_PATH_LEN 4096

int main() {
    char path[MAX_PATH_LEN];

    printf("Введите имя файла: ");
    fflush(stdout);
    if (fgets(path, sizeof(path), stdin) == NULL) {
        fprintf(stderr, "Error: не удалось прочитать имя файла\n");
        return 1;
    }

    size_t len = strlen(path);
    if (len > 0 && path[len - 1] == '\n') path[len - 1] = '\0';

    int fd = open(path, O_RDONLY);
    if (fd == -1) {
        fprintf(stderr, "Error: open failed: %s\n", strerror(errno));
        return 1;
    }

    int pipefd[2];
    if (pipe(pipefd) == -1) {
        fprintf(stderr, "Error: pipe failed: %s\n", strerror(errno));
        close(fd);
        return 1;
    }

    pid_t pid = fork();
    if (pid == -1) {
        fprintf(stderr, "Error: fork failed: %s\n", strerror(errno));
        close(fd);
        close(pipefd[0]);
        close(pipefd[1]);
        return 1;
    }
    else if (pid == 0) {
        if (dup2(fd, 0) == -1) {
            fprintf(stderr, "Error: dup2(fd, 0) failed: %s\n", strerror(errno));
            _exit(1);
        }
        if (dup2(pipefd[1], 1) == -1) {
            fprintf(stderr, "Error: dup2(pipe, 1) failed: %s\n", strerror(errno));
            _exit(1);
        }

        close(pipefd[0]);
        close(fd);
        close(pipefd[1]);

        execl("./build/child", "child", (char *)NULL);

        fprintf(stderr, "Error: execl failed: %s\n", strerror(errno));
        _exit(127); //системный вызов, который не делает flush и не вызывает atexit
        
    }
    else {
        close(pipefd[1]);
        close(fd);

        char buf[4096];
        ssize_t n;
        while ((n = read(pipefd[0], buf, sizeof(buf))) > 0) {
            fwrite(buf, 1, n, stdout);
            fflush(stdout);
        }
        if (n == -1) {
            fprintf(stderr, "read failed: %s\n", strerror(errno));
        }
        close(pipefd[0]);

        int status;
        if (waitpid(pid, &status, 0) == -1) {
            fprintf(stderr, "waitpid failed: %s\n", strerror(errno));
            return 1;
        }
        if (WIFEXITED(status)) {
            int code = WEXITSTATUS(status);
            if (code != 0) {
                fprintf(stderr, "child exited with code %d\n", code);
                return 1;
            }
        } else if (WIFSIGNALED(status)) {
            fprintf(stderr, "child killed by signal %d\n", WTERMSIG(status));
            return 1;
        }
        return 0;
    }
}