#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

#define COMMAND_BUFFER_SIZE 256
#define EXEC_FAILURE_STATUS 127

int main(void)
{
    const char welcome_message[] =
        "Bienvenue dans le Shell ENSEA.\n"
        "Pour quitter, tapez 'exit'.\n";
    const char prompt[] = "enseash % ";
    char command[COMMAND_BUFFER_SIZE];

    write(STDOUT_FILENO, welcome_message, sizeof welcome_message - 1);

    while (1) {
        write(STDOUT_FILENO, prompt, sizeof prompt - 1);

        // Reserve one byte for the string terminator.
        ssize_t n = read(STDIN_FILENO, command, sizeof command - 1);

        if (n < 0) {
            perror("read");
            return 1;
        }

        if (n == 0) {
            break;
        }

        // Remove the newline before passing the command name to execlp.
        if (command[n - 1] == '\n') {
            command[n - 1] = '\0';
        } else {
            command[n] = '\0';
        }

        if (command[0] == '\0') {
            continue;
        }

        // Run the command in a child so the shell can keep running.
        pid_t child_pid = fork();

        if (child_pid < 0) {
            perror("fork");
            return 1;
        }

        if (child_pid == 0) {
            execlp(command, command, (char *)NULL);

            // execlp only returns if it fails.
            perror(command);
            _exit(EXEC_FAILURE_STATUS);
        }

        // Wait for this command to finish before displaying the next prompt.
        if (waitpid(child_pid, NULL, 0) == -1) {
            perror("waitpid");
            return 1;
        }
    }

    return 0;
}

