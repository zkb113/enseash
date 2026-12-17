// enseash - Question 4 : display the exit code (or the signal) of the previous command in the prompt

#include <unistd.h>     // write, read, fork, execlp, STDIN_FILENO, STDOUT_FILENO
#include <string.h>     // strnlen
#include <stdlib.h>     // exit, EXIT_SUCCESS, EXIT_FAILURE
#include <stdio.h>      // perror, snprintf
#include <sys/wait.h>   // wait
#include <stdbool.h>    // bool, true, false

// Messages displayed by the shell
#define WELCOME_MSG   "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT        "enseash % "

// Prompts showing how the previous command ended (%d is replaced by the number)
#define PROMPT_EXIT   "enseash [exit:%d] %% "
#define PROMPT_SIGNAL "enseash [sign:%d] %% "

// Size of the buffer used to build the prompt
#define PROMPT_SIZE   64
#define UNKNOWN_CMD   "Command not found\n"
#define BYE_MSG       "Bye bye...\n"
#define NEW_LINE      "\n"

// Command typed by the user to leave the shell
#define EXIT_CMD      "exit"

// Maximum size of a command typed by the user
#define COMMAND_SIZE  128

// Maximum size of a message displayed by the shell
#define MESSAGE_SIZE  256

// Value returned by system calls when they fail
#define SYSCALL_ERROR -1

// fork returns 0 in the child process
#define CHILD_PID     0

// read returns 0 when the input is closed (end of file)
#define END_OF_INPUT  0

// Length of an empty string
#define EMPTY_LENGTH  0

// strncmp returns 0 when both strings are identical
#define SAME_STRINGS  0

// Writes a text message on the standard output, stops the shell if it fails
void print_message(const char *message)
{
    ssize_t written = write(STDOUT_FILENO, message, strnlen(message, MESSAGE_SIZE));

    if (written == SYSCALL_ERROR) {
        perror("write");
        exit(EXIT_FAILURE);
    }
}

// Reads the command typed by the user and removes the final '\n'
// Returns the number of bytes read, or END_OF_INPUT if the input is closed
ssize_t read_command(char *command)
{
    // COMMAND_SIZE - 1 keeps one place for the final '\0'
    ssize_t nb_read = read(STDIN_FILENO, command, COMMAND_SIZE - 1);

    if (nb_read == SYSCALL_ERROR) {
        perror("read");
        exit(EXIT_FAILURE);
    }

    command[nb_read] = '\0';

    // The Enter key adds a '\n' at the end, the command name must not contain it
    if (nb_read > END_OF_INPUT && command[nb_read - 1] == '\n') {
        command[nb_read - 1] = '\0';
    }

    return nb_read;
}

// Displays the goodbye message and stops the shell
void exit_shell(void)
{
    print_message(BYE_MSG);
    exit(EXIT_SUCCESS);
}

// Creates a child process that runs the command, the parent waits for its end
// Returns the status filled by wait, it tells how the child ended
int execute_command(const char *command)
{
    pid_t pid = fork();

    if (pid == SYSCALL_ERROR) {
        perror("fork");
        exit(EXIT_FAILURE);
    }

    if (pid == CHILD_PID) {
        // Child: replaced by the program, execlp searches it in the PATH
        execlp(command, command, (char *) NULL);

        // This line is only reached if execlp failed
        print_message(UNKNOWN_CMD);
        exit(EXIT_FAILURE);
    }

    // Parent: waits until the child has finished
    int status;
    if (wait(&status) == SYSCALL_ERROR) {
        perror("wait");
        exit(EXIT_FAILURE);
    }

    return status;
}

// Displays the prompt with the exit code or the signal of the previous command
void print_prompt(int status)
{
    char prompt[PROMPT_SIZE];

    if (WIFEXITED(status)) {
        // The command ended normally, WEXITSTATUS gives its exit code
        snprintf(prompt, PROMPT_SIZE, PROMPT_EXIT, WEXITSTATUS(status));
    } else if (WIFSIGNALED(status)) {
        // The command was killed by a signal, WTERMSIG gives its number
        snprintf(prompt, PROMPT_SIZE, PROMPT_SIGNAL, WTERMSIG(status));
    } else {
        // Should not happen, we display the simple prompt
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

    // No command has been run yet, the first prompt has no information
    bool first_command = true;

    print_message(WELCOME_MSG);

    while (true) {
        if (first_command) {
            print_message(PROMPT);
        } else {
            print_prompt(status);
        }

        command_length = read_command(command);

        // <ctrl>+d closes the input: the cursor is still on the prompt line,
        // so we go to the next line before saying goodbye
        if (command_length == END_OF_INPUT) {
            print_message(NEW_LINE);
            exit_shell();
        }

        // "exit" command: strncmp returns 0 when both strings are identical
        if (strncmp(command, EXIT_CMD, COMMAND_SIZE) == SAME_STRINGS) {
            exit_shell();
        }

        // Empty line (only Enter was pressed): nothing to execute
        if (strnlen(command, COMMAND_SIZE) == EMPTY_LENGTH) {
            continue;
        }

        status = execute_command(command);
        first_command = false;
    }

    return EXIT_SUCCESS;
}
