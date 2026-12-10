// enseash - Question 1 : welcome message and simple prompt

#include <unistd.h>   // write, STDOUT_FILENO
#include <string.h>   // strlen
#include <stdlib.h>   // exit, EXIT_SUCCESS, EXIT_FAILURE
#include <stdio.h>    // perror

// Messages displayed by the shell
#define WELCOME_MSG "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT      "enseash % "

// Value returned by system calls when they fail
#define SYSCALL_ERROR -1

// Writes a text message on the standard output, stops the shell if it fails
void print_message(const char *message)
{
    ssize_t written = write(STDOUT_FILENO, message, strlen(message));

    if (written == SYSCALL_ERROR) {
        perror("write");
        exit(EXIT_FAILURE);
    }
}

int main(void)
{
    print_message(WELCOME_MSG);
    print_message(PROMPT);
    return EXIT_SUCCESS;
}
