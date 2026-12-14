#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

/* maximum string length passed to write_str */
#define MSG_MAX 256
/* input buffer capacity for commands */
#define BUF_SIZE 1024
/* welcome banner displayed at startup */
#define WELCOME_MSG "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
/* farewell message shown when leaving the shell */
#define BYE_MSG "Bye bye...\n"
/* prompt string before each input */
#define PROMPT "enseash % "
/* keyword that terminates the shell */
#define EXIT_CMD "exit"

/* output a null-terminated string to standard output */
static void write_str(const char *s)
{
    /* write up to MSG_MAX bytes and report write failures */
    if (write(STDOUT_FILENO, s, strnlen(s, MSG_MAX)) == -1)
        perror("write");
}

/* read a single line byte by byte from stdin; return length or -1 on eof/failure */
static ssize_t read_command(char *buf, size_t size)
{
    size_t len = 0;
    char c;
    ssize_t n;

    /* accumulate characters while preserving space for null terminator */
    while (len < size - 1) {
        /* read one byte at a time to handle piped lines incrementally */
        n = read(STDIN_FILENO, &c, 1);
        if (n < 0) {
            perror("read");
            return -1;
        }
        /* return -1 on <ctrl>+d on an empty line, otherwise finish current line */
        if (n == 0) {
            if (len == 0)
                return -1;
            break;
        }
        /* terminate line on newline delimiter */
        if (c == '\n')
            break;
        buf[len++] = c;
    }
    /* append terminating null byte */
    buf[len] = '\0';
    return (ssize_t)len;
}

/* spawn a child process to run cmd without arguments and await termination */
static void run_simple(const char *cmd)
{
    /* duplicate process to create a child */
    pid_t pid = fork();
    if (pid == -1) {
        perror("fork");
        return;
    }
    /* replace child process image with target command */
    if (pid == 0) {
        execlp(cmd, cmd, (char *)NULL);
        perror(cmd);
        _exit(EXIT_FAILURE);
    }
    /* suspend parent until child process finishes */
    if (wait(NULL) == -1)
        perror("wait");
}

/* run the shell loop, print farewell message on exit or eof, and quit */
int main(void)
{
    char line[BUF_SIZE];
    ssize_t len;

    write_str(WELCOME_MSG);
    for (;;) {
        write_str(PROMPT);
        len = read_command(line, sizeof(line));
        /* leave loop on eof (<ctrl>+d), read failure, or explicit exit command */
        if (len < 0 || strncmp(line, EXIT_CMD, BUF_SIZE) == 0)
            break;
        /* ignore blank lines */
        if (len == 0)
            continue;
        run_simple(line);
    }
    write_str(BYE_MSG);
    return EXIT_SUCCESS;
}