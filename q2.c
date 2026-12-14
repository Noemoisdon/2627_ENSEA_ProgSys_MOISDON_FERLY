/* Q2: REPL (read - eval - print loop) running simple commands (no argument).
 * The shell stops when "exit" is typed. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

#define MSG_MAX 256
#define BUF_SIZE 1024
#define WELCOME_MSG "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT "enseash % "
#define EXIT_CMD "exit"


static void write_str(const char *s)
{
    if (write(STDOUT_FILENO, s, strnlen(s, MSG_MAX)) == -1)
        perror("write");
}

/* Read one line from stdin byte by byte (so that piped input is also handled
 * line by line). Returns the line length, or -1 on end of input / error. */
static ssize_t read_command(char *buf, size_t size)
{
    size_t len = 0;
    char c;
    ssize_t n;

    while (len < size - 1) {
        n = read(STDIN_FILENO, &c, 1);
        if (n < 0) {
            perror("read");
            return -1;
        }
        if (n == 0) {
            if (len == 0)
                return -1;          
            break;
        }
        if (c == '\n')
            break;
        buf[len++] = c;
    }
    buf[len] = '\0';
    return (ssize_t)len;
}

/* Fork and execute a command without arguments, then wait for it. */
static void run_simple(const char *cmd)
{
    pid_t pid = fork();
    if (pid == -1) {
        perror("fork");
        return;
    }
    if (pid == 0) {
        execlp(cmd, cmd, (char *)NULL);
        perror(cmd);
        _exit(EXIT_FAILURE);
    }
    if (wait(NULL) == -1)
        perror("wait");
}

int main(void)
{
    char line[BUF_SIZE];
    ssize_t len;

    write_str(WELCOME_MSG);
    for (;;) {
        write_str(PROMPT);
        len = read_command(line, sizeof(line));
        if (len < 0 || strncmp(line, EXIT_CMD, BUF_SIZE) == 0)
            break;
        if (len == 0)
            continue;
        run_simple(line);
    }
    return EXIT_SUCCESS;
}