#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/wait.h>

/* maximum string length passed to write_str */
#define MSG_MAX 256
/* input and prompt buffer capacity */
#define BUF_SIZE 1024
/* maximum number of argument tokens including null */
#define MAX_TOKENS 64
/* default permissions for newly created output files */
#define FILE_MODE 0644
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

/* parsed command arguments and optional file redirection paths */
struct command {
    char *argv[MAX_TOKENS];
    char *in_file;
    char *out_file;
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

/* check whether character is a space or tab */
static int is_blank(char c)
{
    return c == ' ' || c == '\t';
}

/* split line in place on spaces/tabs into null-terminated token pointers */
static int tokenize(char *line, char **tokens, int max)
{
    int count = 0;
    char *p = line;

    while (*p != '\0' && count < max - 1) {
        /* overwrite whitespace runs with null terminators */
        while (is_blank(*p))
            *p++ = '\0';
        if (*p == '\0')
            break;
        /* record start of next token */
        tokens[count++] = p;
        /* advance to the end of the current token */
        while (*p != '\0' && !is_blank(*p))
            p++;
    }
    tokens[count] = NULL;
    return count;
}

/* extract arguments and redirection targets; return 1 if valid, 0 on syntax error */
static int build_command(struct command *cmd, char **tokens, int n)
{
    int argc = 0;

    cmd->in_file = NULL;
    cmd->out_file = NULL;
    for (int i = 0; i < n; i++) {
        /* capture input file path after '<' */
        if (strncmp(tokens[i], "<", 2) == 0) {
            if (++i >= n)
                return 0;
            cmd->in_file = tokens[i];
        /* capture output file path after '>' */
        } else if (strncmp(tokens[i], ">", 2) == 0) {
            if (++i >= n)
                return 0;
            cmd->out_file = tokens[i];
        /* collect normal command arguments */
        } else {
            cmd->argv[argc++] = tokens[i];
        }
    }
    cmd->argv[argc] = NULL;
    /* require at least one program name */
    return argc > 0;
}

/* open path with flags and duplicate its descriptor onto target_fd in child */
static void redirect(const char *path, int flags, int target_fd)
{
    int fd = open(path, flags, FILE_MODE);

    if (fd == -1) {
        perror(path);
        _exit(EXIT_FAILURE);
    }
    /* replace standard stream descriptor with opened file descriptor */
    if (dup2(fd, target_fd) == -1) {
        perror("dup2");
        _exit(EXIT_FAILURE);
    }
    /* release extra descriptor after duplication */
    close(fd);
}

/* apply requested redirections and replace child process with program */
static void exec_command(const struct command *cmd)
{
    if (cmd->in_file != NULL)
        redirect(cmd->in_file, O_RDONLY, STDIN_FILENO);
    if (cmd->out_file != NULL)
        redirect(cmd->out_file, O_WRONLY | O_CREAT | O_TRUNC, STDOUT_FILENO);
    execvp(cmd->argv[0], cmd->argv);
    perror(cmd->argv[0]);
    _exit(EXIT_FAILURE);
}

/* spawn a child process for cmd, measure duration, and record termination status */
static void run_command(const struct command *cmd, struct last_result *res)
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
    /* child configures redirections and executes command */
    if (pid == 0)
        exec_command(cmd);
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

/* run interactive loop supporting redirections, status, and timing until exit */
int main(void)
{
    char line[BUF_SIZE], prompt[BUF_SIZE];
    char *tokens[MAX_TOKENS];
    struct command cmd;
    struct last_result last = { 0, 0, 0 };
    ssize_t len;
    int count;

    write_str(WELCOME_MSG);
    for (;;) {
        build_prompt(prompt, sizeof(prompt), &last);
        write_str(prompt);
        len = read_command(line, sizeof(line));
        /* leave loop on eof (<ctrl>+d), read failure, or explicit exit command */
        if (len < 0 || strncmp(line, EXIT_CMD, BUF_SIZE) == 0)
            break;
        /* skip blank or whitespace-only lines */
        count = tokenize(line, tokens, MAX_TOKENS);
        if (count == 0)
            continue;
        /* report syntax errors before running command */
        if (!build_command(&cmd, tokens, count)) {
            write_str("enseash: syntax error\n");
            continue;
        }
        run_command(&cmd, &last);
    }
    write_str(BYE_MSG);
    return EXIT_SUCCESS;
}