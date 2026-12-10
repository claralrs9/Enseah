#include <unistd.h>
#include <string.h>
#include <stdlib.h>

#define WELCOME_MSG "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT "enseash % "
#define MAX_MSG_SIZE 256


void write_string(const char *msg)
{
    write(STDOUT_FILENO, msg, strnlen(msg, MAX_MSG_SIZE));
}

int main(void)
{
    write_string(WELCOME_MSG);
    write_string(PROMPT);
    return EXIT_SUCCESS;
}
