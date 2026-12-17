// enseash - Q6: execute commands with arguments

#include <unistd.h>     // execvp
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <sys/wait.h>
#include <stdbool.h>
#include <time.h>

#define WELCOME_MSG   "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT        "enseash % "

#define PROMPT_EXIT   "enseash [exit:%d|%ldms] %% "
#define PROMPT_SIGNAL "enseash [sign:%d|%ldms] %% "

#define PROMPT_SIZE   MESSAGE_SIZE
#define UNKNOWN_CMD   "Command not found\n"
#define BYE_MSG       "Bye bye...\n"
#define NEW_LINE      "\n"

#define EXIT_CMD      "exit"

#define COMMAND_SIZE  128
#define MAX_ARGS      32        // program name + args + final NULL
#define ARG_SEPARATOR ' '
#define NO_ARGS       0
#define PROGRAM_NAME  0

#define MESSAGE_SIZE  256

#define SYSCALL_ERROR -1
#define CHILD_PID     0
#define END_OF_INPUT  0

#define MS_PER_SEC    1000
#define NS_PER_MS     1000000

#define SAME_STRINGS  0

void print_message(const char *message)
{
    ssize_t written = write(STDOUT_FILENO, message, strnlen(message, MESSAGE_SIZE));

    if (written == SYSCALL_ERROR) {
        perror("write");
        exit(EXIT_FAILURE);
    }
}

ssize_t read_command(char *command)
{
    ssize_t nb_read = read(STDIN_FILENO, command, COMMAND_SIZE - 1);

    if (nb_read == SYSCALL_ERROR) {
        perror("read");
        exit(EXIT_FAILURE);
    }

    command[nb_read] = '\0';

    if (nb_read > END_OF_INPUT && command[nb_read - 1] == '\n') {
        command[nb_read - 1] = '\0';
    }

    return nb_read;
}

// Split command in place on spaces into args[]
int split_command(char *command, char *args[])
{
    int nb_args = NO_ARGS;
    int i = 0;

    // Reserve last slot for NULL
    while (command[i] != '\0' && nb_args < MAX_ARGS - 1) {

        // Replace spaces with '\0'
        while (command[i] == ARG_SEPARATOR) {
            command[i] = '\0';
            i++;
        }

        // Save word start
        if (command[i] != '\0') {
            args[nb_args] = &command[i];
            nb_args++;
        }

        while (command[i] != '\0' && command[i] != ARG_SEPARATOR) {
            i++;
        }
    }

    // execvp stops at NULL
    args[nb_args] = NULL;

    return nb_args;
}

void exit_shell(void)
{
    print_message(BYE_MSG);
    exit(EXIT_SUCCESS);
}

int execute_command(char *args[])
{
    pid_t pid = fork();

    if (pid == SYSCALL_ERROR) {
        perror("fork");
        exit(EXIT_FAILURE);
    }

    if (pid == CHILD_PID) {
        // Search PATH and pass the full args array
        execvp(args[PROGRAM_NAME], args);

        print_message(UNKNOWN_CMD);
        exit(EXIT_FAILURE);
    }

    int status;
    if (wait(&status) == SYSCALL_ERROR) {
        perror("wait");
        exit(EXIT_FAILURE);
    }

    return status;
}

long get_time_ms(void)
{
    struct timespec now;

    if (clock_gettime(CLOCK_MONOTONIC, &now) == SYSCALL_ERROR) {
        perror("clock_gettime");
        exit(EXIT_FAILURE);
    }

    return now.tv_sec * MS_PER_SEC + now.tv_nsec / NS_PER_MS;
}

void print_prompt(int status, long elapsed_ms)
{
    char prompt[PROMPT_SIZE];

    if (WIFEXITED(status)) {
        snprintf(prompt, PROMPT_SIZE, PROMPT_EXIT, WEXITSTATUS(status), elapsed_ms);
    } else if (WIFSIGNALED(status)) {
        snprintf(prompt, PROMPT_SIZE, PROMPT_SIGNAL, WTERMSIG(status), elapsed_ms);
    } else {
        print_message(PROMPT);
        return;
    }

    print_message(prompt);
}

int main(void)
{
    char command[COMMAND_SIZE];
    char *args[MAX_ARGS];
    int nb_args;
    ssize_t command_length;
    int status = EXIT_SUCCESS;
    long start_ms;
    long elapsed_ms;

    bool first_command = true;

    print_message(WELCOME_MSG);

    while (true) {
        if (first_command) {
            print_message(PROMPT);
        } else {
            print_prompt(status, elapsed_ms);
        }

        command_length = read_command(command);

        if (command_length == END_OF_INPUT) {
            print_message(NEW_LINE);
            exit_shell();
        }

        nb_args = split_command(command, args);

        if (nb_args == NO_ARGS) {
            continue;
        }

        if (strncmp(args[PROGRAM_NAME], EXIT_CMD, COMMAND_SIZE) == SAME_STRINGS) {
            exit_shell();
        }

        start_ms = get_time_ms();
        status = execute_command(args);
        elapsed_ms = get_time_ms() - start_ms;

        first_command = false;
    }

    return EXIT_SUCCESS;
}
