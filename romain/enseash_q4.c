#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <sys/types.h>
#include <sys/wait.h>

#define WELCOME_MSG "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT "enseash % "
#define PROMPT_EXIT_FMT "enseash [exit:%d] %% "
#define PROMPT_SIGN_FMT "enseash [sign:%d] %% "
#define EXEC_ERROR_MSG "Command not found\n"
#define BYE_MSG "Bye bye...\n"
#define NEWLINE "\n"
#define EXIT_CMD "exit"
#define MAX_MSG_SIZE 256
#define CMD_SIZE 128
#define PROMPT_SIZE 64

/* Writes a '\0'-terminated string on stdout (printf is not allowed). */
void write_string(const char *msg)
{
    write(STDOUT_FILENO, msg, strnlen(msg, MAX_MSG_SIZE));
}

/* Displays the prompt, with the exit code or the signal of the last command
   when there is one. snprintf only formats in memory, write displays it. */
void write_prompt(int has_status, int status)
{
    char prompt[PROMPT_SIZE];

    if (has_status && WIFEXITED(status)) {
        snprintf(prompt, PROMPT_SIZE, PROMPT_EXIT_FMT, WEXITSTATUS(status));
    } else if (has_status && WIFSIGNALED(status)) {
        snprintf(prompt, PROMPT_SIZE, PROMPT_SIGN_FMT, WTERMSIG(status));
    } else {
        write_string(PROMPT);             /* first prompt: no status yet */
        return;
    }
    write_string(prompt);
}

/* Reads one line typed by the user and turns it into a C string.
   Returns the number of bytes read, 0 on end of file (Ctrl+D), -1 on error. */
ssize_t read_command(char *cmd, size_t size)
{
    ssize_t n = read(STDIN_FILENO, cmd, size - 1);   /* keep one byte for '\0' */
    if (n <= 0) {
        return n;
    }
    if (cmd[n - 1] == '\n') {
        cmd[n - 1] = '\0';                           /* "date\n" -> "date" */
    } else {
        cmd[n] = '\0';
    }
    return n;
}

/* Returns 1 if the user typed exactly "exit", 0 otherwise.
   sizeof(EXIT_CMD) counts the final '\0', so "exitoto" is not accepted. */
int is_exit_command(const char *cmd)
{
    return strncmp(cmd, EXIT_CMD, sizeof(EXIT_CMD)) == 0;
}

/* Runs a command without arguments in a child process and waits for its end.
   Stores how the child ended in *status. Returns 1 if *status is valid,
   0 if no child could be created. */
int execute_command(const char *cmd, int *status)
{
    pid_t pid = fork();
    if (pid == -1) {
        perror("fork");
        return 0;
    }
    if (pid == 0) {
        execlp(cmd, cmd, (char *)NULL);   /* searches cmd in PATH */
        /* Only reached if exec failed: the child must exit,
           otherwise it would go back to the loop as a second shell. */
        write_string(EXEC_ERROR_MSG);
        exit(EXIT_FAILURE);
    }
    waitpid(pid, status, 0);
    return 1;
}

int main(void)
{
    char cmd[CMD_SIZE];
    int status = 0;
    int has_status = 0;                   /* no command has run yet */

    write_string(WELCOME_MSG);
    while (1) {                           /* REPL: read, execute, print */
        write_prompt(has_status, status);
        ssize_t n = read_command(cmd, CMD_SIZE);
        if (n <= 0) {                     /* Ctrl+D (or read error) */
            write_string(NEWLINE);        /* cursor is still after the prompt */
            break;
        }
        if (is_exit_command(cmd)) {       /* builtin: handled by the shell itself */
            break;
        }
        if (cmd[0] == '\0') {             /* empty line: keep the last status */
            continue;
        }
        has_status = execute_command(cmd, &status);
    }
    write_string(BYE_MSG);
    return EXIT_SUCCESS;
}
