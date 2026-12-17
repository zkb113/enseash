// enseash - Q7: redirections with '<' and '>'

#include <unistd.h>     // dup2, close
#include <fcntl.h>      // open, O_RDONLY, O_WRONLY, O_CREAT, O_TRUNC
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
#define MISSING_FILE  "Missing file name after < or >\n"
#define BYE_MSG       "Bye bye...\n"
#define NEW_LINE      "\n"

#define EXIT_CMD      "exit"

#define COMMAND_SIZE  128
#define MAX_ARGS      32
#define ARG_SEPARATOR ' '
#define NO_ARGS       0
#define PROGRAM_NAME  0

#define REDIRECT_IN   "<"
#define REDIRECT_OUT  ">"
#define FILE_RIGHTS   0644      // rw-r--r--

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

int split_command(char *command, char *args[])
{
    int nb_args = NO_ARGS;
    int i = 0;

    while (command[i] != '\0' && nb_args < MAX_ARGS - 1) {

        while (command[i] == ARG_SEPARATOR) {
            command[i] = '\0';
            i++;
        }

        if (command[i] != '\0') {
            args[nb_args] = &command[i];
            nb_args++;
        }

        while (command[i] != '\0' && command[i] != ARG_SEPARATOR) {
            i++;
        }
    }

    args[nb_args] = NULL;

    return nb_args;
}

// Replace fd_to_replace (stdin/stdout) with file_name
void redirect(const char *file_name, int open_flags, int fd_to_replace)
{
    int file_fd = open(file_name, open_flags, FILE_RIGHTS);

    if (file_fd == SYSCALL_ERROR) {
        perror(file_name);
        exit(EXIT_FAILURE);
    }

    // Point fd_to_replace to the opened file
    if (dup2(file_fd, fd_to_replace) == SYSCALL_ERROR) {
        perror("dup2");
        exit(EXIT_FAILURE);
    }

    // Original fd is no longer needed
    if (close(file_fd) == SYSCALL_ERROR) {
        perror("close");
        exit(EXIT_FAILURE);
    }
}

// Apply '<' / '>' redirections and cut args before them
void handle_redirections(char *args[], int nb_args)
{
    for (int i = 0; i < nb_args; i++) {
        bool is_input  = (strncmp(args[i], REDIRECT_IN, COMMAND_SIZE) == SAME_STRINGS);
        bool is_output = (strncmp(args[i], REDIRECT_OUT, COMMAND_SIZE) == SAME_STRINGS);

        if (is_input || is_output) {
            char *file_name = args[i + 1];

            if (file_name == NULL) {
                print_message(MISSING_FILE);
                exit(EXIT_FAILURE);
            }

            if (is_input) {
                redirect(file_name, O_RDONLY, STDIN_FILENO);
            } else {
                // Create if missing, truncate if existing
                redirect(file_name, O_WRONLY | O_CREAT | O_TRUNC, STDOUT_FILENO);
            }

            // Hide symbol and filename from execvp
            args[i] = NULL;
            i++;
        }
    }
}

void exit_shell(void)
{
    print_message(BYE_MSG);
    exit(EXIT_SUCCESS);
}

int execute_command(char *args[], int nb_args)
{
    pid_t pid = fork();

    if (pid == SYSCALL_ERROR) {
        perror("fork");
        exit(EXIT_FAILURE);
    }

    if (pid == CHILD_PID) {
        // Apply in child before execvp so parent keeps its stdin/stdout
        handle_redirections(args, nb_args);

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
        status = execute_command(args, nb_args);
        elapsed_ms = get_time_ms() - start_ms;

        first_command = false;
    }

    return EXIT_SUCCESS;
}
