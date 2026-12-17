// enseash - Question 8 : pipe between two commands with '|'

#include <unistd.h>     // write, read, fork, execvp, dup2, close, pipe, STDIN/STDOUT/STDERR_FILENO
#include <fcntl.h>      // open, O_RDONLY, O_WRONLY, O_CREAT, O_TRUNC
#include <string.h>     // strnlen, strncmp
#include <stdlib.h>     // exit, EXIT_SUCCESS, EXIT_FAILURE
#include <stdio.h>      // perror, snprintf
#include <sys/wait.h>   // wait, waitpid
#include <stdbool.h>    // bool, true, false
#include <time.h>       // clock_gettime, struct timespec, CLOCK_MONOTONIC

// Messages displayed by the shell
#define WELCOME_MSG   "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT        "enseash % "

// Prompts showing how the previous command ended and how long it took
// (%d is replaced by the code or the signal, %ld by the time in milliseconds)
#define PROMPT_EXIT   "enseash [exit:%d|%ldms] %% "
#define PROMPT_SIGNAL "enseash [sign:%d|%ldms] %% "

// Size of the buffer used to build the prompt
#define PROMPT_SIZE   MESSAGE_SIZE
#define UNKNOWN_CMD   "Command not found\n"
#define MISSING_FILE  "Missing file name after < or >\n"
#define MISSING_CMD   "Missing command before or after |\n"
#define BYE_MSG       "Bye bye...\n"
#define NEW_LINE      "\n"

// Command typed by the user to leave the shell
#define EXIT_CMD      "exit"

// Maximum size of a command typed by the user
#define COMMAND_SIZE  128

// Maximum number of words in a command (program name + arguments)
#define MAX_ARGS      32

// Character that separates the words of a command
#define ARG_SEPARATOR ' '

// A command line that contains no word
#define NO_ARGS       0

// Position of the program name in the array of arguments
#define PROGRAM_NAME  0

// Redirection symbols typed by the user
#define REDIRECT_IN   "<"
#define REDIRECT_OUT  ">"

// Pipe symbol typed by the user
#define PIPE_SYMBOL   "|"

// Value returned by find_pipe when the command has no '|'
#define NO_PIPE       -1

// A pipe is an array of 2 file descriptors: [0] is the end we read, [1] the end we write
#define PIPE_ENDS     2
#define PIPE_READ     0
#define PIPE_WRITE    1

// waitpid used without any special option
#define NO_OPTIONS    0

// Rights of a file created by '>' : rw-r--r-- (owner can read and write, others can read)
#define FILE_RIGHTS   0644

// Maximum size of a message displayed by the shell
#define MESSAGE_SIZE  256

// Value returned by system calls when they fail
#define SYSCALL_ERROR -1

// fork returns 0 in the child process
#define CHILD_PID     0

// read returns 0 when the input is closed (end of file)
#define END_OF_INPUT  0

// Conversions used to get a time in milliseconds
#define MS_PER_SEC    1000
#define NS_PER_MS     1000000

// strncmp returns 0 when both strings are identical
#define SAME_STRINGS  0

// Writes a text message on the file descriptor fd, stops the shell if it fails
void write_message(int fd, const char *message)
{
    ssize_t written = write(fd, message, strnlen(message, MESSAGE_SIZE));

    if (written == SYSCALL_ERROR) {
        perror("write");
        exit(EXIT_FAILURE);
    }
}

// Writes a message on the standard output (the screen)
void print_message(const char *message)
{
    write_message(STDOUT_FILENO, message);
}

// Writes an error message on the error output, so that it never goes in a pipe or a file
void print_error(const char *message)
{
    write_message(STDERR_FILENO, message);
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

// Cuts the command into words: "ls -l /tmp" gives args = {"ls", "-l", "/tmp", NULL}
// The spaces are replaced by '\0' so that each word becomes a string on its own
// Returns the number of words found
int split_command(char *command, char *args[])
{
    int nb_args = NO_ARGS;
    int i = 0;

    // MAX_ARGS - 1 keeps one place for the final NULL needed by execvp
    while (command[i] != '\0' && nb_args < MAX_ARGS - 1) {

        // Skips the spaces before a word
        while (command[i] == ARG_SEPARATOR) {
            command[i] = '\0';
            i++;
        }

        // A new word starts here, we keep its address
        if (command[i] != '\0') {
            args[nb_args] = &command[i];
            nb_args++;
        }

        // Goes to the end of the word
        while (command[i] != '\0' && command[i] != ARG_SEPARATOR) {
            i++;
        }
    }

    // execvp needs a NULL after the last argument to know where the list ends
    args[nb_args] = NULL;

    return nb_args;
}

// Opens the file and puts it in place of the standard input or output (fd_to_replace)
// Called in the child only, so the shell itself keeps its keyboard and its screen
void redirect(const char *file_name, int open_flags, int fd_to_replace)
{
    // open gives a file descriptor (a number) that represents the opened file
    int file_fd = open(file_name, open_flags, FILE_RIGHTS);

    if (file_fd == SYSCALL_ERROR) {
        perror(file_name);
        exit(EXIT_FAILURE);
    }

    // dup2 makes fd_to_replace point to the file:
    // after it, reading stdin reads the file, or writing on stdout writes in the file
    if (dup2(file_fd, fd_to_replace) == SYSCALL_ERROR) {
        perror("dup2");
        exit(EXIT_FAILURE);
    }

    // The file is now reachable with fd_to_replace, the first descriptor is not needed anymore
    if (close(file_fd) == SYSCALL_ERROR) {
        perror("close");
        exit(EXIT_FAILURE);
    }
}

// Looks for '<' and '>' in the words of the command and applies the redirections
// "wc -l < file.txt" : args becomes {"wc", "-l", NULL} and stdin reads file.txt
void handle_redirections(char *args[], int nb_args)
{
    for (int i = 0; i < nb_args; i++) {
        bool is_input  = (strncmp(args[i], REDIRECT_IN, COMMAND_SIZE) == SAME_STRINGS);
        bool is_output = (strncmp(args[i], REDIRECT_OUT, COMMAND_SIZE) == SAME_STRINGS);

        if (is_input || is_output) {
            // The file name is the word just after the symbol
            char *file_name = args[i + 1];

            if (file_name == NULL) {
                print_error(MISSING_FILE);
                exit(EXIT_FAILURE);
            }

            if (is_input) {
                redirect(file_name, O_RDONLY, STDIN_FILENO);
            } else {
                // O_CREAT creates the file if needed, O_TRUNC empties it if it exists
                redirect(file_name, O_WRONLY | O_CREAT | O_TRUNC, STDOUT_FILENO);
            }

            // The symbol and the file name must not be given to the program:
            // NULL cuts the list of arguments here
            args[i] = NULL;
            i++;
        }
    }
}

// Displays the goodbye message and stops the shell
void exit_shell(void)
{
    print_message(BYE_MSG);
    exit(EXIT_SUCCESS);
}

// Code run by a child: applies the redirections then becomes the program
// This function never returns: either execvp replaces the child, or the child stops
void run_child(char *args[], int nb_args)
{
    // The redirections are done before execvp, the program will inherit them
    handle_redirections(args, nb_args);

    // The child is replaced by the program, execvp searches it in the PATH
    // and gives it the whole array of arguments
    execvp(args[PROGRAM_NAME], args);

    // This line is only reached if execvp failed
    print_error(UNKNOWN_CMD);
    exit(EXIT_FAILURE);
}

// Creates a child process that runs the command, the parent waits for its end
// Returns the status filled by wait, it tells how the child ended
int execute_command(char *args[], int nb_args)
{
    pid_t pid = fork();

    if (pid == SYSCALL_ERROR) {
        perror("fork");
        exit(EXIT_FAILURE);
    }

    if (pid == CHILD_PID) {
        run_child(args, nb_args);
    }

    // Parent: waits until the child has finished
    int status;
    if (wait(&status) == SYSCALL_ERROR) {
        perror("wait");
        exit(EXIT_FAILURE);
    }

    return status;
}

// Looks for '|' in the words of the command
// Returns its position, or NO_PIPE if there is none
int find_pipe(char *args[], int nb_args)
{
    for (int i = 0; i < nb_args; i++) {
        if (strncmp(args[i], PIPE_SYMBOL, COMMAND_SIZE) == SAME_STRINGS) {
            return i;
        }
    }
    return NO_PIPE;
}

// Closes both ends of the pipe, stops the shell if it fails
void close_pipe(int pipe_fd[])
{
    if (close(pipe_fd[PIPE_READ]) == SYSCALL_ERROR || close(pipe_fd[PIPE_WRITE]) == SYSCALL_ERROR) {
        perror("close");
        exit(EXIT_FAILURE);
    }
}

// Creates a child that connects one end of the pipe (pipe_end) to its stdin or stdout
// (fd_to_replace), then runs the command
// Returns the pid of the child to the parent
pid_t fork_pipe_child(char *args[], int nb_args, int pipe_fd[], int pipe_end, int fd_to_replace)
{
    pid_t pid = fork();

    if (pid == SYSCALL_ERROR) {
        perror("fork");
        exit(EXIT_FAILURE);
    }

    if (pid == CHILD_PID) {
        if (dup2(pipe_fd[pipe_end], fd_to_replace) == SYSCALL_ERROR) {
            perror("dup2");
            exit(EXIT_FAILURE);
        }
        // After dup2 the two ends are not needed anymore in this child
        close_pipe(pipe_fd);
        run_child(args, nb_args);
    }

    return pid;
}

// Runs "left | right": what the left command writes goes in the pipe,
// and the right command reads it
// Returns the status of the right command (the last one, like in bash)
int execute_pipe(char *left_args[], int nb_left, char *right_args[], int nb_right)
{
    int pipe_fd[PIPE_ENDS];
    int status;

    // pipe creates a tube: what is written in pipe_fd[PIPE_WRITE] can be read in pipe_fd[PIPE_READ]
    if (pipe(pipe_fd) == SYSCALL_ERROR) {
        perror("pipe");
        exit(EXIT_FAILURE);
    }

    // Left command: its stdout writes in the pipe
    pid_t left_pid = fork_pipe_child(left_args, nb_left, pipe_fd, PIPE_WRITE, STDOUT_FILENO);

    // Right command: its stdin reads the pipe
    pid_t right_pid = fork_pipe_child(right_args, nb_right, pipe_fd, PIPE_READ, STDIN_FILENO);

    // The parent must close both ends, otherwise the right command
    // would wait for data forever (the pipe would never be seen as closed)
    close_pipe(pipe_fd);

    // Waits for both children, the prompt shows the status of the right one
    if (waitpid(left_pid, NULL, NO_OPTIONS) == SYSCALL_ERROR) {
        perror("waitpid");
        exit(EXIT_FAILURE);
    }
    if (waitpid(right_pid, &status, NO_OPTIONS) == SYSCALL_ERROR) {
        perror("waitpid");
        exit(EXIT_FAILURE);
    }

    return status;
}

// Returns the current time in milliseconds
// CLOCK_MONOTONIC is a clock that always goes forward, it is made to measure durations
long get_time_ms(void)
{
    struct timespec now;

    if (clock_gettime(CLOCK_MONOTONIC, &now) == SYSCALL_ERROR) {
        perror("clock_gettime");
        exit(EXIT_FAILURE);
    }

    // tv_sec holds the seconds and tv_nsec the nanoseconds, both converted to milliseconds
    return now.tv_sec * MS_PER_SEC + now.tv_nsec / NS_PER_MS;
}

// Displays the prompt with the exit code or the signal of the previous command,
// and its execution time in milliseconds
void print_prompt(int status, long elapsed_ms)
{
    char prompt[PROMPT_SIZE];

    if (WIFEXITED(status)) {
        // The command ended normally, WEXITSTATUS gives its exit code
        snprintf(prompt, PROMPT_SIZE, PROMPT_EXIT, WEXITSTATUS(status), elapsed_ms);
    } else if (WIFSIGNALED(status)) {
        // The command was killed by a signal, WTERMSIG gives its number
        snprintf(prompt, PROMPT_SIZE, PROMPT_SIGNAL, WTERMSIG(status), elapsed_ms);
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
    char *args[MAX_ARGS];
    int nb_args;
    int pipe_position;
    ssize_t command_length;
    int status = EXIT_SUCCESS;
    long start_ms;
    long elapsed_ms;

    // No command has been run yet, the first prompt has no information
    bool first_command = true;

    print_message(WELCOME_MSG);

    while (true) {
        if (first_command) {
            print_message(PROMPT);
        } else {
            print_prompt(status, elapsed_ms);
        }

        command_length = read_command(command);

        // <ctrl>+d closes the input: the cursor is still on the prompt line,
        // so we go to the next line before saying goodbye
        if (command_length == END_OF_INPUT) {
            print_message(NEW_LINE);
            exit_shell();
        }

        nb_args = split_command(command, args);

        // Empty line (only Enter or spaces): nothing to execute
        if (nb_args == NO_ARGS) {
            continue;
        }

        // "exit" command: strncmp returns 0 when both strings are identical
        if (strncmp(args[PROGRAM_NAME], EXIT_CMD, COMMAND_SIZE) == SAME_STRINGS) {
            exit_shell();
        }

        // Time measured just before and just after the command
        start_ms = get_time_ms();

        pipe_position = find_pipe(args, nb_args);

        if (pipe_position == NO_PIPE) {
            status = execute_command(args, nb_args);
        } else {
            // "ls | wc -l" : args[pipe_position] becomes NULL to cut the list in two
            // left  = {"ls", NULL}         (the words before '|')
            // right = {"wc", "-l", NULL}   (the words after '|')
            int nb_left = pipe_position;
            int nb_right = nb_args - pipe_position - 1;
            args[pipe_position] = NULL;

            if (nb_left == NO_ARGS || nb_right == NO_ARGS) {
                print_error(MISSING_CMD);
                continue;
            }

            status = execute_pipe(args, nb_left, &args[pipe_position + 1], nb_right);
        }

        elapsed_ms = get_time_ms() - start_ms;

        first_command = false;
    }

    return EXIT_SUCCESS;
}
