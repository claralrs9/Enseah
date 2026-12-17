#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <time.h>
#include <sys/types.h>
#include <sys/wait.h>

#define WELCOME_MSG "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT "enseash % "
#define PROMPT_EXIT_FMT "enseash [exit:%d|%ldms] %% "
#define PROMPT_SIGN_FMT "enseash [sign:%d|%ldms] %% "
#define EXEC_ERROR_MSG "Command not found\n"
#define BYE_MSG "Bye bye...\n"
#define NEWLINE "\n"
#define EXIT_CMD "exit"
#define MAX_MSG_SIZE 256
#define CMD_SIZE 128
#define MAX_ARGS 32
#define ARG_SEPARATORS " \t"
#define PROMPT_SIZE 64
#define MS_PER_S 1000L
#define NS_PER_MS 1000000L

/* Writes a '\0'-terminated string on stdout (printf is not allowed). */
void write_string(const char *msg)
{
    write(STDOUT_FILENO, msg, strnlen(msg, MAX_MSG_SIZE));
}

/* Displays the prompt, with the exit code or the signal of the last command
   and its execution time when there is one.
   snprintf only formats in memory, write displays it. */
void write_prompt(int has_status, int status, long elapsed_ms)
{
    char prompt[PROMPT_SIZE];

    if (has_status && WIFEXITED(status)) {
        snprintf(prompt, PROMPT_SIZE, PROMPT_EXIT_FMT,
                 WEXITSTATUS(status), elapsed_ms);
    } else if (has_status && WIFSIGNALED(status)) {
        snprintf(prompt, PROMPT_SIZE, PROMPT_SIGN_FMT,
                 WTERMSIG(status), elapsed_ms);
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

/* Splits cmd into words: "ls -l" -> argv = {"ls", "-l", NULL}.
   The words are not copied: argv points inside cmd, which is modified.
   Returns the number of words (0 for a blank line). */
int parse_command(char *cmd, char *argv[], int max_args)
{
    int argc = 0;
    char *word = strtok(cmd, ARG_SEPARATORS);

    while (word != NULL && argc < max_args - 1) {    /* keep one slot for NULL */
        argv[argc] = word;
        argc++;
        word = strtok(NULL, ARG_SEPARATORS);         /* NULL: same string, next word */
    }
    argv[argc] = NULL;                               /* execvp needs this end marker */
    return argc;
}

/* Returns 1 if the user typed exactly "exit", 0 otherwise.
   sizeof(EXIT_CMD) counts the final '\0', so "exitoto" is not accepted. */
int is_exit_command(const char *cmd)
{
    return strncmp(cmd, EXIT_CMD, sizeof(EXIT_CMD)) == 0;
}

/* Returns the time between two clock readings, in milliseconds.
   The nanosecond difference can be negative: the seconds compensate for it. */
long get_elapsed_ms(const struct timespec *start, const struct timespec *end)
{
    return (end->tv_sec - start->tv_sec) * MS_PER_S
         + (end->tv_nsec - start->tv_nsec) / NS_PER_MS;
}

/* Runs a command with its arguments in a child process and waits for its end.
   Stores how the child ended in *status and its duration in *elapsed_ms.
   Returns 1 if both are valid, 0 if no child could be created. */
int execute_command(char *argv[], int *status, long *elapsed_ms)
{
    struct timespec start, end;

    /* CLOCK_MONOTONIC never jumps, even if the system date is changed. */
    clock_gettime(CLOCK_MONOTONIC, &start);
    pid_t pid = fork();
    if (pid == -1) {
        perror("fork");
        return 0;
    }
    if (pid == 0) {
        execvp(argv[0], argv);            /* searches argv[0] in PATH */
        /* Only reached if exec failed: the child must exit,
           otherwise it would go back to the loop as a second shell. */
        write_string(EXEC_ERROR_MSG);
        exit(EXIT_FAILURE);
    }
    waitpid(pid, status, 0);
    clock_gettime(CLOCK_MONOTONIC, &end);   /* the child has just ended */
    *elapsed_ms = get_elapsed_ms(&start, &end);
    return 1;
}

int main(void)
{
    char cmd[CMD_SIZE];
    char *argv[MAX_ARGS];
    int status = 0;
    long elapsed_ms = 0;
    int has_status = 0;

    write_string(WELCOME_MSG);
    while (1) {
        write_prompt(has_status, status, elapsed_ms);
        ssize_t n = read_command(cmd, CMD_SIZE);
        if (n <= 0) {
            write_string(NEWLINE);
            break;
        }
        if (parse_command(cmd, argv, MAX_ARGS) == 0) {
            continue;
        }
        if (is_exit_command(argv[0])) {
            break;
        }
        has_status = execute_command(argv, &status, &elapsed_ms);
    }
    write_string(BYE_MSG);
    return EXIT_SUCCESS;
}
