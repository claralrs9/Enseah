#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <time.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/wait.h>

#define WELCOME_MSG "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT "enseash % "
#define PROMPT_EXIT_FMT "enseash [exit:%d|%ldms] %% "
#define PROMPT_SIGN_FMT "enseash [sign:%d|%ldms] %% "
#define EXEC_ERROR_MSG "Command not found\n"
#define REDIR_ERROR_MSG "Missing file name after redirection\n"
#define BYE_MSG "Bye bye...\n"
#define NEWLINE "\n"
#define EXIT_CMD "exit"
#define MAX_MSG_SIZE 256
#define CMD_SIZE 128
#define MAX_ARGS 32
#define ARG_SEPARATORS " \t"
#define INPUT_REDIR "<"
#define OUTPUT_REDIR ">"
#define OUTPUT_FLAGS (O_WRONLY | O_CREAT | O_TRUNC)
#define OUTPUT_MODE 0644
#define PROMPT_SIZE 64
#define MS_PER_S 1000L
#define NS_PER_MS 1000000L

void write_string(const char *msg)
{
    write(STDOUT_FILENO, msg, strnlen(msg, MAX_MSG_SIZE));
}

void write_error(const char *msg)
{
    write(STDERR_FILENO, msg, strnlen(msg, MAX_MSG_SIZE));
}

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
        write_string(PROMPT);
        return;
    }
    write_string(prompt);
}

ssize_t read_command(char *cmd, size_t size)
{
    ssize_t n = read(STDIN_FILENO, cmd, size - 1);
    if (n <= 0) {
        return n;
    }
    if (cmd[n - 1] == '\n') {
        cmd[n - 1] = '\0';
    } else {
        cmd[n] = '\0';
    }
    return n;
}

/* Splits cmd into words, stored in argv. Returns the number of words. */
int parse_command(char *cmd, char *argv[], int max_args)
{
    int argc = 0;
    char *word = strtok(cmd, ARG_SEPARATORS);

    while (word != NULL && argc < max_args - 1) {
        argv[argc] = word;
        argc++;
        word = strtok(NULL, ARG_SEPARATORS);
    }
    argv[argc] = NULL;
    return argc;
}

/* sizeof counts the final '\0', so "exitoto" is not accepted. */
int is_exit_command(const char *cmd)
{
    return strncmp(cmd, EXIT_CMD, sizeof(EXIT_CMD)) == 0;
}

long get_elapsed_ms(const struct timespec *start, const struct timespec *end)
{
    return (end->tv_sec - start->tv_sec) * MS_PER_S
         + (end->tv_nsec - start->tv_nsec) / NS_PER_MS;
}

/* Makes target_fd (stdin or stdout) refer to the file. Returns 0 on error. */
int redirect_to_file(const char *path, int flags, int target_fd)
{
    int fd = open(path, flags, OUTPUT_MODE);
    if (fd == -1) {
        perror(path);
        return 0;
    }
    dup2(fd, target_fd);
    close(fd);
    return 1;
}

/* Applies "< file" and "> file" and removes them from argv.
   Returns 0 on error or if no command is left. */
int apply_redirections(char *argv[])
{
    int kept = 0;

    for (int i = 0; argv[i] != NULL; i++) {
        int is_input = strncmp(argv[i], INPUT_REDIR, sizeof(INPUT_REDIR)) == 0;
        int is_output = strncmp(argv[i], OUTPUT_REDIR, sizeof(OUTPUT_REDIR)) == 0;

        if (!is_input && !is_output) {
            argv[kept] = argv[i];
            kept++;
            continue;
        }
        i++;
        if (argv[i] == NULL) {
            write_error(REDIR_ERROR_MSG);
            return 0;
        }
        if (is_input && !redirect_to_file(argv[i], O_RDONLY, STDIN_FILENO)) {
            return 0;
        }
        if (is_output && !redirect_to_file(argv[i], OUTPUT_FLAGS, STDOUT_FILENO)) {
            return 0;
        }
    }
    argv[kept] = NULL;
    return kept > 0;
}

/* Returns 1 if *status and *elapsed_ms are valid, 0 if fork failed. */
int execute_command(char *argv[], int *status, long *elapsed_ms)
{
    struct timespec start, end;

    clock_gettime(CLOCK_MONOTONIC, &start);
    pid_t pid = fork();
    if (pid == -1) {
        perror("fork");
        return 0;
    }
    if (pid == 0) {
        if (!apply_redirections(argv)) {
            exit(EXIT_FAILURE);
        }
        execvp(argv[0], argv);
        write_error(EXEC_ERROR_MSG);
        exit(EXIT_FAILURE);
    }
    waitpid(pid, status, 0);
    clock_gettime(CLOCK_MONOTONIC, &end);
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
        int argc = parse_command(cmd, argv, MAX_ARGS);
        if (argc == 0) {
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
