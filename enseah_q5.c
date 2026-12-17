#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define COMMAND_BUFFER_SIZE 256
#define PROMPT_BUFFER_SIZE 64
#define EXEC_FAILURE_STATUS 127
#define NANOSECONDS_PER_SECOND 1000000000LL
#define NANOSECONDS_PER_MILLISECOND 1000000LL

int main(void)
{
    const char welcome_message[] =
        "Bienvenue dans le Shell ENSEA.\n"
        "Pour quitter, tapez 'exit'.\n";
    const char exit_command[] = "exit";
    const char goodbye_message[] = "Bye bye...\n";

    char prompt[PROMPT_BUFFER_SIZE] = "enseash % ";
    char command[COMMAND_BUFFER_SIZE];

    write(STDOUT_FILENO, welcome_message, sizeof welcome_message - 1);

    while (1) {
        write(STDOUT_FILENO, prompt, strnlen(prompt, sizeof prompt));

        // Reserve one byte for the null terminator.
        ssize_t bytes_read = read(STDIN_FILENO, command, sizeof command - 1);
        if (bytes_read < 0) {
            perror("read");
            return 1;
        }

        // Ctrl+D on an empty line signals end-of-input.
        if (bytes_read == 0) {
            break;
        }

        if (command[bytes_read - 1] == '\n') {
            command[bytes_read - 1] = '\0';
        } else {
            command[bytes_read] = '\0';
        }

        if (command[0] == '\0') {
            continue;
        }

        // Handle exit in the parent so it can stop the command loop.
        if (strncmp(command, exit_command, sizeof exit_command) == 0) {
            break;
        }

        struct timespec start_time;
        struct timespec end_time;

        // Use a monotonic clock so wall-clock changes do not affect the duration.
        if (clock_gettime(CLOCK_MONOTONIC, &start_time) == -1) {
            perror("clock_gettime");
            return 1;
        }

        // Run the external command in a child so the shell can keep running.
        pid_t child_pid = fork();
        if (child_pid < 0) {
            perror("fork");
            return 1;
        }

        if (child_pid == 0) {
            execlp(command, command, (char *)NULL);
            perror(command);
            _exit(EXEC_FAILURE_STATUS);
        }

        int status;
        if (waitpid(child_pid, &status, 0) == -1) {
            perror("waitpid");
            return 1;
        }

        if (clock_gettime(CLOCK_MONOTONIC, &end_time) == -1) {
            perror("clock_gettime");
            return 1;
        }

        // Combine seconds and nanoseconds before converting to milliseconds.
        long long elapsed_ns =
            ((long long)end_time.tv_sec - start_time.tv_sec)
                * NANOSECONDS_PER_SECOND
            + (end_time.tv_nsec - start_time.tv_nsec);
        long long elapsed_ms = elapsed_ns / NANOSECONDS_PER_MILLISECOND;

        if (WIFEXITED(status)) {
            snprintf(prompt, sizeof prompt, "enseash [exit:%d|%lldms] %% ",
                     WEXITSTATUS(status), elapsed_ms);
        } else if (WIFSIGNALED(status)) {
            snprintf(prompt, sizeof prompt, "enseash [sign:%d|%lldms] %% ",
                     WTERMSIG(status), elapsed_ms);
        }
    }

    write(STDOUT_FILENO, goodbye_message, sizeof goodbye_message - 1);
    return 0;
}