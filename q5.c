/* Q5: measure the execution time of the command with clock_gettime. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/wait.h>

#define MSG_MAX 256
#define BUF_SIZE 1024
#define NUM_MAX 21
#define DECIMAL_BASE 10
#define MS_PER_SEC 1000L
#define NS_PER_MS 1000000L
#define WELCOME_MSG "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define BYE_MSG "Bye bye...\n"
#define PROMPT_NAME "enseash"
#define EXIT_CMD "exit"

struct last_result {
    int valid;
    int status;
    long elapsed_ms;
};

static void write_str(const char *s)
{
    if (write(STDOUT_FILENO, s, strnlen(s, MSG_MAX)) == -1)
        perror("write");
}

static void append_str(char *buf, size_t size, const char *s)
{
    strncat(buf, s, size - strnlen(buf, size) - 1);
}

static void append_uint(char *buf, size_t size, unsigned long value)
{
    char digits[NUM_MAX];
    size_t i = NUM_MAX - 1;

    digits[i] = '\0';
    do {
        digits[--i] = '0' + (char)(value % DECIMAL_BASE);
        value /= DECIMAL_BASE;
    } while (value > 0);
    append_str(buf, size, &digits[i]);
}

/* Elapsed time between two timestamps, in milliseconds. */
static long elapsed_ms(const struct timespec *start, const struct timespec *end)
{
    return (end->tv_sec - start->tv_sec) * MS_PER_SEC
         + (end->tv_nsec - start->tv_nsec) / NS_PER_MS;
}

static void build_prompt(char *buf, size_t size, const struct last_result *res)
{
    buf[0] = '\0';
    append_str(buf, size, PROMPT_NAME);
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
                return -1;          /* <ctrl>+d on an empty line */
            break;
        }
        if (c == '\n')
            break;
        buf[len++] = c;
    }
    buf[len] = '\0';
    return (ssize_t)len;
}

static void run_simple(const char *cmd, struct last_result *res)
{
    struct timespec start, end;
    pid_t pid;

    if (clock_gettime(CLOCK_MONOTONIC, &start) == -1)
        perror("clock_gettime");
    pid = fork();
    if (pid == -1) {
        perror("fork");
        return;
    }
    if (pid == 0) {
        execlp(cmd, cmd, (char *)NULL);
        perror(cmd);
        _exit(EXIT_FAILURE);
    }
    if (waitpid(pid, &res->status, 0) == -1) {
        perror("waitpid");
        return;
    }
    if (clock_gettime(CLOCK_MONOTONIC, &end) == -1)
        perror("clock_gettime");
    res->elapsed_ms = elapsed_ms(&start, &end);
    res->valid = 1;
}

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
        if (len < 0 || strncmp(line, EXIT_CMD, BUF_SIZE) == 0)
            break;
        if (len == 0)
            continue;
        run_simple(line, &last);
    }
    write_str(BYE_MSG);
    return EXIT_SUCCESS;
}