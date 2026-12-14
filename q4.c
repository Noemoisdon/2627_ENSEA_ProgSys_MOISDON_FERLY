
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

#define MSG_MAX 256
#define BUF_SIZE 1024
#define NUM_MAX 21          /* enough digits for a 64-bit number + '\0' */
#define DECIMAL_BASE 10
#define WELCOME_MSG "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define BYE_MSG "Bye bye...\n"
#define PROMPT_NAME "enseash"
#define EXIT_CMD "exit"

/* Result of the last executed command (valid = 0 before the first one). */
struct last_result {
    int valid;
    int status;
};

static void write_str(const char *s)
{
    if (write(STDOUT_FILENO, s, strnlen(s, MSG_MAX)) == -1)
        perror("write");
}

/* Safe append of a string at the end of buf. */
static void append_str(char *buf, size_t size, const char *s)
{
    strncat(buf, s, size - strnlen(buf, size) - 1);
}

/* Append an unsigned number in decimal (no printf). */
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
        append_str(buf, size, "]");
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
    if (waitpid(pid, &res->status, 0) == -1) {
        perror("waitpid");
        return;
    }
    res->valid = 1;
}

int main(void)
{
    char line[BUF_SIZE], prompt[BUF_SIZE];
    struct last_result last = { 0, 0 };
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