#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define COMMAND_BUFFER_SIZE 256
#define PROMPT_BUFFER_SIZE 64
#define EXEC_FAILURE_STATUS 127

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

        // Reserve one byte for the null terminator, which read() does not append.
        ssize_t n = read(STDIN_FILENO, command, sizeof command - 1);

        if (n < 0) {
            perror("read");
            return 1;
        }

        // Ctrl+D on an empty input line makes read() return 0.
        if (n == 0) {
            break;
        }

        if (command[n - 1] == '\n') {
            command[n - 1] = '\0';
        } else {
            command[n] = '\0';
        }

        if (command[0] == '\0') {
            continue;
        }

        // Handle exit in the shell process so it can stop its own command loop.
        if (strncmp(command, exit_command, sizeof exit_command) == 0) {
            break;
        }

        // Run external commands in a child so the shell can keep running.
        pid_t child_pid = fork();


        if (child_pid == 0) {
            execlp(command, command, (char *)NULL);
            perror(command);
            _exit(EXEC_FAILURE_STATUS);
        }

        // Collect the child's termination status for the next prompt.
        int status;
        if (waitpid(child_pid, &status, 0) == -1) {
            perror("waitpid");
            return 1;
        }

        if (WIFEXITED(status)) {
            snprintf(prompt, sizeof prompt, "enseash [exit:%d] %% ",
                     WEXITSTATUS(status));
        } else if (WIFSIGNALED(status)) {
            snprintf(prompt, sizeof prompt, "enseash [sign:%d] %% ",
                     WTERMSIG(status));
        }
    }

    // Both the exit command and end-of-input reach this point.
    write(STDOUT_FILENO, goodbye_message, sizeof goodbye_message - 1);
    return 0;
}

