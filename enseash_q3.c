#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <sys/wait.h>

#define CMD_MAX_LEN 128
#define WELCOME_MSG "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT "enseash % "
#define BYE_MSG "Bye bye...\n"
#define ERR_CMD_MSG "Command not found\n"
#define EXIT_WORD "exit"

static void write_str(const char *str)
{
    size_t len = strnlen(str, CMD_MAX_LEN);
    if (write(STDOUT_FILENO, str, len) < 0) {
        perror("write");
        exit(EXIT_FAILURE);
    }
}

static void leave_shell(void)
{
    write_str(BYE_MSG);
    exit(EXIT_SUCCESS);
}

static ssize_t read_line(char *buf)
{
    ssize_t n = read(STDIN_FILENO, buf, CMD_MAX_LEN - 1);
    if (n < 0) {
        perror("read");
        exit(EXIT_FAILURE);
    }
    buf[n] = '\0';
    if (n > 0 && buf[n - 1] == '\n') {
        buf[n - 1] = '\0';
    }
    return n;
}

static void run_cmd(const char *cmd)
{
    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        exit(EXIT_FAILURE);
    }

    if (pid == 0) {
        execlp(cmd, cmd, (char *)NULL);
        write_str(ERR_CMD_MSG);
        exit(EXIT_FAILURE);
    }

    if (wait(NULL) < 0) {
        perror("wait");
        exit(EXIT_FAILURE);
    }
}

int main(void)
{
    char cmd[CMD_MAX_LEN];

    write_str(WELCOME_MSG);

    while (1) {
        write_str(PROMPT);
        ssize_t n = read_line(cmd);

        // Ctrl+D returns 0 bytes; print a newline before leaving
        if (n == 0) {
            write_str("\n");
            leave_shell();
        }

        if (strncmp(cmd, EXIT_WORD, CMD_MAX_LEN) == 0) {
            leave_shell();
        }

        if (strnlen(cmd, CMD_MAX_LEN) == 0) {
            continue;
        }

        run_cmd(cmd);
    }
}
