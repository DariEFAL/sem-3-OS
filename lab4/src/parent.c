#include <stdio.h>
#include <string.h>
#include <fcntl.h>      // open
#include <unistd.h>
#include <stdlib.h>      // exit
#include <sys/wait.h>   // waitpid, WIFEXITED, WEXITSTATUS
#include <errno.h>
#include <sys/mman.h>

#define MAX_PATH_LEN 4096
#define SHM_LENGTH (1024 * 1024)   // 1 МБ

int main() {
    char path[MAX_PATH_LEN];

    printf("Введите имя файла: ");
    fflush(stdout);
    if (fgets(path, sizeof(path), stdin) == NULL) {
        fprintf(stderr, "Error: invalid file name: \n");
        return 1;
    }

    size_t len = strlen(path);
    if (len > 0 && path[len - 1] == '\n') path[len - 1] = '\0';

    int fdIn = open(path, O_RDONLY);
    if (fdIn == -1) {
        fprintf(stderr, "Error: open failed: %s\n", strerror(errno));
        return 1;
    }

    int fdShm = open("result.bin", O_RDWR | O_CREAT | O_TRUNC, 0600); //0600 - права доступа
    if (fdShm == -1) {
        fprintf(stderr, "Error: open failed: %s\n", strerror(errno));
        close(fdIn);
        return 1;
    }

    if (ftruncate(fdShm, SHM_LENGTH) == -1) {
        fprintf(stderr, "Error: ftruncate failed: %s\n", strerror(errno));
        close(fdIn);
        close(fdShm);
        return 1;
    }

    void* shared_mem = mmap(NULL, SHM_LENGTH, PROT_READ | PROT_WRITE, MAP_SHARED, fdShm, 0);
    if (shared_mem == MAP_FAILED) {
        fprintf(stderr, "Error: mmap failed: %s\n", strerror(errno));
        close(fdIn);
        close(fdShm);
        return 1;
    }

    close(fdShm);

    pid_t pid = fork();
    if (pid == -1) {
        fprintf(stderr, "Error: fork failed: %s\n", strerror(errno));
        close(fdIn);
        munmap(shared_mem, SHM_LENGTH);
        return 1;
    }
    else if (pid == 0) {
        if (dup2(fdIn, 0) == -1) {
            fprintf(stderr, "Error: dup2(fd, 0) failed: %s\n", strerror(errno));
            _exit(1);
        }

        close(fdIn);
        
        execl("./build/child", "child", "result.bin", (char *)NULL);

        fprintf(stderr, "Error: execl failed: %s\n", strerror(errno));
        munmap(shared_mem, SHM_LENGTH);
        _exit(127); //системный вызов, который не делает flush и не вызывает atexit
        
    }
    else {
        close(fdIn);

        int status;
        if (waitpid(pid, &status, 0) == -1) {
            fprintf(stderr, "waitpid failed: %s\n", strerror(errno));
            munmap(shared_mem, SHM_LENGTH);
            unlink("result.bin");
            return 1;
        }

        unlink("result.bin");

        if (WIFEXITED(status)) {
            int code = WEXITSTATUS(status);
            if (code != 0) {
                fprintf(stderr, "%.*s", (int)SHM_LENGTH, (char *)shared_mem);
                fprintf(stderr, "child exited with code %d\n", code);
                munmap(shared_mem, SHM_LENGTH);
                return 1;
            }
        } else if (WIFSIGNALED(status)) {
            fprintf(stderr, "child killed by signal %d\n", WTERMSIG(status));
            munmap(shared_mem, SHM_LENGTH);
            return 1;
        }

        printf("%.*s", (int)SHM_LENGTH, (char *)shared_mem);
        munmap(shared_mem, SHM_LENGTH);
        return 0;
    }
}