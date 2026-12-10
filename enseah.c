#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define MAX_LEN 100

static const char *const WELCOME_MSG =
    "Bienvenue dans le Shell ENSEA. \nPour quitter, tapez 'exit'.\n";
static const char *const PROMPT_MSG = "enseash % ";
static const char *const EXIT_CMD = "exit";

int main(void) {
    char line[MAX_LEN];
    ssize_t n;

    //afficha messa d'acceuil
    write(1, WELCOME_MSG, strlen(WELCOME_MSG));

    while (1) {
        write(1, PROMPT_MSG, strlen(PROMPT_MSG));

        n = read(0, line, sizeof(line) - 1);
        if (n <= 0) {
            break;
        }

        line[n] = '\0';
        line[strcspn(line, "\n")] = '\0';

        if (strncmp(line, EXIT_CMD, strlen(EXIT_CMD) + 1) == 0) {
            break;
        }
    }

    return EXIT_SUCCESS;
}
