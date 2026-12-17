#include <unistd.h>

int main(void) 
{
    char welcome_message[] = 
    "Bienvenue dans le Shell ENSEA \n"
    "Pour quitter, tapez 'exit'. \n " ; 

    char prompt[] = 
    "enseash % " ;

    write (STDOUT_FILENO, welcome_message, sizeof welcome_message-1);
    write ( STDOUT_FILENO, prompt, sizeof prompt-1);
    return 0;

}

