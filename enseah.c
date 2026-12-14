#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* max message length */
#define MSG_MAX 256
/* welcome banner text */
#define WELCOME_MSG "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
/* shell prompt text */
#define WELCOME_END "enseash % "

/* write a null-terminated string to stdout */
static void write_str(const char *s)
{
    /* write bounded string length and report errors */
    if (write(STDOUT_FILENO, s, strnlen(s, MSG_MAX)) == -1)
        perror("write");
}

/* print welcome message and prompt then exit */
int main(void)
{
    write_str(WELCOME_MSG);
    write_str(WELCOME_END);
    return EXIT_SUCCESS;
}