// enseash - Q4: display previous exit code or signal in the prompt

#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>      // snprintf
#include <sys/wait.h>
#include <stdbool.h>

#define WELCOME_MSG   "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT        "enseash % "

// %% prints a literal '%'
#define PROMPT_EXIT   "enseash [exit:%d] %% "
#define PROMPT_SIGNAL "enseash [sign:%d] %% "

#define PROMPT_SIZE   64
#define UNKNOWN_CMD   "Command not found\n"
#define BYE_MSG       "Bye bye...\n"
#define NEW_LINE      "\n"

#define EXIT_CMD      "exit"

#define COMMAND_SIZE  128
#define MESSAGE_SIZE  256

#define SYSCALL_ERROR -1
#define CHILD_PID     0
#define END_OF_INPUT  0

#define EMPTY_LENGTH  0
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

void exit_shell(void)
{
    print_message(BYE_MSG);
    exit(EXIT_SUCCESS);
}

// Returns wait status for the next prompt
int execute_command(const char *command)
{
    pid_t pid = fork();

    if (pid == SYSCALL_ERROR) {
        perror("fork");
        exit(EXIT_FAILURE);
    }

    if (pid == CHILD_PID) {
        execlp(command, command, (char *) NULL);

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

// Build prompt from wait status
void print_prompt(int status)
{
    char prompt[PROMPT_SIZE];

    if (WIFEXITED(status)) {
        // Normal exit
        snprintf(prompt, PROMPT_SIZE, PROMPT_EXIT, WEXITSTATUS(status));
    } else if (WIFSIGNALED(status)) {
        // Killed by a signal
        snprintf(prompt, PROMPT_SIZE, PROMPT_SIGNAL, WTERMSIG(status));
    } else {
        // Fallback
        print_message(PROMPT);
        return;
    }

    print_message(prompt);
}

int main(void)
{
    char command[COMMAND_SIZE];
    ssize_t command_length;
    int status;

    // No status yet before the first command
    bool first_command = true;

    print_message(WELCOME_MSG);

    while (true) {
        if (first_command) {
            print_message(PROMPT);
        } else {
            print_prompt(status);
        }

        command_length = read_command(command);

        if (command_length == END_OF_INPUT) {
            print_message(NEW_LINE);
            exit_shell();
        }

        if (strncmp(command, EXIT_CMD, COMMAND_SIZE) == SAME_STRINGS) {
            exit_shell();
        }

        if (strnlen(command, COMMAND_SIZE) == EMPTY_LENGTH) {
            continue;
        }

        status = execute_command(command);
        first_command = false;
    }

    return EXIT_SUCCESS;
}
