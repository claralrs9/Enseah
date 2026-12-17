#define _POSIX_C_SOURCE 200809L

#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define COMMAND_BUFFER_SIZE 256
#define ARGUMENT_VECTOR_SIZE (COMMAND_BUFFER_SIZE / 2 + 1)
#define PROMPT_BUFFER_SIZE 64
#define EXEC_FAILURE_STATUS 127
#define OUTPUT_FILE_MODE 0666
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

        char *arguments[ARGUMENT_VECTOR_SIZE];
        size_t argument_count = 0;
        char *cursor = command;

        // Store pointers to each word and split the input buffer in place.
        while (*cursor != '\0') {
            while (*cursor == ' ' || *cursor == '\t') {
                cursor++;
            }

            if (*cursor == '\0') {
                break;
            }

            arguments[argument_count++] = cursor;

            while (*cursor != '\0' && *cursor != ' ' && *cursor != '\t') {
                cursor++;
            }

            if (*cursor != '\0') {
                *cursor = '\0';
                cursor++;
            }
        }

        if (argument_count == 0) {
            continue;
        }

        // Handle exit in the parent so it can stop the command loop.
        if (argument_count == 1
            && strncmp(arguments[0], exit_command, sizeof exit_command) == 0) {
            break;
        }

        const char *input_file = NULL;
        const char *output_file = NULL;
        size_t program_argument_count = 0;
        int invalid_redirection = 0;

        // Keep only the words that must be passed to the external program.
        for (size_t i = 0; i < argument_count; i++) {
            int is_input = strncmp(arguments[i], "<", sizeof "<") == 0;
            int is_output = strncmp(arguments[i], ">", sizeof ">") == 0;

            if (!is_input && !is_output) {
                arguments[program_argument_count++] = arguments[i];
                continue;
            }

            if (i + 1 == argument_count
                || strncmp(arguments[i + 1], "<", sizeof "<") == 0
                || strncmp(arguments[i + 1], ">", sizeof ">") == 0) {
                invalid_redirection = 1;
                break;
            }

            const char *filename = arguments[++i];
            if (is_input) {
                input_file = filename;
            } else {
                output_file = filename;
            }
        }

        if (invalid_redirection || program_argument_count == 0) {
            const char message[] = "Invalid redirection\n";
            write(STDERR_FILENO, message, sizeof message - 1);
            continue;
        }

        arguments[program_argument_count] = NULL;

        struct timespec start_time;
        struct timespec end_time;

        // Use a monotonic clock to measure elapsed time.
        if (clock_gettime(CLOCK_MONOTONIC, &start_time) == -1) {
            perror("clock_gettime");
            return 1;
        }

        pid_t child_pid = fork();
        if (child_pid < 0) {
            perror("fork");
            return 1;
        }

        if (child_pid == 0) {
            // Apply redirections in the child so the shell keeps its terminal.
            if (input_file != NULL) {
                int input_fd = open(input_file, O_RDONLY);
                if (input_fd == -1) {
                    perror(input_file);
                    _exit(1);
                }

                if (input_fd != STDIN_FILENO) {
                    if (dup2(input_fd, STDIN_FILENO) == -1) {
                        perror("dup2");
                        _exit(1);
                    }
                    close(input_fd);
                }
            }

            if (output_file != NULL) {
                int output_fd = open(output_file, O_WRONLY | O_CREAT | O_TRUNC,
                                     OUTPUT_FILE_MODE);
                if (output_fd == -1) {
                    perror(output_file);
                    _exit(1);
                }

                if (output_fd != STDOUT_FILENO) {
                    if (dup2(output_fd, STDOUT_FILENO) == -1) {
                        perror("dup2");
                        _exit(1);
                    }
                    close(output_fd);
                }
            }

            execvp(arguments[0], arguments);
            perror(arguments[0]);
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