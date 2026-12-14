#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/wait.h>

/* maximum string length passed to write_str */
#define MSG_MAX 256
/* input and prompt buffer capacity */
#define BUF_SIZE 1024
/* digit buffer capacity for a 64-bit integer plus null byte */
#define NUM_MAX 21
/* base ten for decimal formatting */
#define DECIMAL_BASE 10
/* milliseconds per second conversion factor */
#define MS_PER_SEC 1000L
/* nanoseconds per millisecond conversion factor */
#define NS_PER_MS 1000000L
/* welcome banner displayed at startup */
#define WELCOME_MSG "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
/* farewell message shown when leaving the shell */
#define BYE_MSG "Bye bye...\n"
/* base name of the shell prompt */
#define PROMPT_NAME "enseash"
/* keyword that terminates the shell */
#define EXIT_CMD "exit"

/* outcome and duration of the previous command */
struct last_result {
    int valid;
    int status;
    long elapsed_ms;
};

/* output a null-terminated string to standard output */
static void write_str(const char *s)
{
    /* write up to MSG_MAX bytes and report write failures */
    if (write(STDOUT_FILENO, s, strnlen(s, MSG_MAX)) == -1)
        perror("write");
}

/* safely concatenate string s onto the end of buf within size limits */
static void append_str(char *buf, size_t size, const char *s)
{
    strncat(buf, s, size - strnlen(buf, size) - 1);
}

/* convert an unsigned integer to decimal and append it without printf */
static void append_uint(char *buf, size_t size, unsigned long value)
{
    char digits[NUM_MAX];
    size_t i = NUM_MAX - 1;

    digits[i] = '\0';
    /* extract digits from least to most significant */
    do {
        digits[--i] = '0' + (char)(value % DECIMAL_BASE);
        value /= DECIMAL_BASE;
    } while (value > 0);
    append_str(buf, size, &digits[i]);
}

/* compute elapsed duration in milliseconds between two monotonic timestamps */
static long elapsed_ms(const struct timespec *start, const struct timespec *end)
{
    return (end->tv_sec - start->tv_sec) * MS_PER_SEC
         + (end->tv_nsec - start->tv_nsec) / NS_PER_MS;
}

/* format prompt with exit code or signal and elapsed milliseconds */
static void build_prompt(char *buf, size_t size, const struct last_result *res)
{
    buf[0] = '\0';
    append_str(buf, size, PROMPT_NAME);
    /* append status and timing summary once a command has finished */
    if (res->valid) {
        append_str(buf, size, " [");
        if (WIFEXITED(res->status)) {
            append_str(buf, size, "exit:");
            append_uint(buf, size, WEXITSTATUS(res->status));
        } else if (WIFSIGNALED(res->status)) {
            append_str(buf, size, "sign:");
            append_uint(buf, size, WTERMSIG(res->status));
        }
        append_str(buf, size, "|");
        append_uint(buf, size, (unsigned long)res->elapsed_ms);
        append_str(buf, size, "ms]");
    }
    append_str(buf, size, " % ");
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

/* spawn a child process, time its execution, and store status and duration */
static void run_simple(const char *cmd, struct last_result *res)
{
    struct timespec start, end;
    pid_t pid;

    /* record start timestamp before creating child process */
    if (clock_gettime(CLOCK_MONOTONIC, &start) == -1)
        perror("clock_gettime");
    pid = fork();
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
    /* wait for child termination and collect status */
    if (waitpid(pid, &res->status, 0) == -1) {
        perror("waitpid");
        return;
    }
    /* record end timestamp after child completes */
    if (clock_gettime(CLOCK_MONOTONIC, &end) == -1)
        perror("clock_gettime");
    res->elapsed_ms = elapsed_ms(&start, &end);
    res->valid = 1;
}

/* run interactive loop with status and timing prompt until exit or eof */
int main(void)
{
    char line[BUF_SIZE], prompt[BUF_SIZE];
    struct last_result last = { 0, 0, 0 };
    ssize_t len;

    write_str(WELCOME_MSG);
    for (;;) {
        build_prompt(prompt, sizeof(prompt), &last);
        write_str(prompt);
        len = read_command(line, sizeof(line));
        /* leave loop on eof (<ctrl>+d), read failure, or explicit exit command */
        if (len < 0 || strncmp(line, EXIT_CMD, BUF_SIZE) == 0)
            break;
        /* ignore blank lines */
        if (len == 0)
            continue;
        run_simple(line, &last);
    }
    write_str(BYE_MSG);
    return EXIT_SUCCESS;
}