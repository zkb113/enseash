// enseash - Question 6 : exécuter une commande avec arguments
// VERSION POUR RÉVISER, commentaires en français. Ne pas la mettre sur GitHub (le code rendu doit être en anglais).

#include <unistd.h>     // write, read, fork, execvp, clavier et écran
#include <string.h>     // strnlen (longueur d'un texte), strncmp (comparer deux textes)
#include <stdlib.h>     // exit (arrêter le programme)
#include <stdio.h>      // perror (afficher une erreur), snprintf (fabriquer un texte)
#include <sys/wait.h>   // wait (attendre la fin de l'enfant)
#include <stdbool.h>    // bool (vrai / faux)
#include <time.h>       // clock_gettime (lire l'heure)

// Messages affichés par le shell
#define WELCOME_MSG   "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT        "enseash % "

// Prompts qui montrent comment la commande précédente a fini et combien de temps elle a pris
// (%d est remplacé par le code ou le signal, %ld par la durée en millisecondes)
#define PROMPT_EXIT   "enseash [exit:%d|%ldms] %% "
#define PROMPT_SIGNAL "enseash [sign:%d|%ldms] %% "

// Taille du tableau où on fabrique le prompt
#define PROMPT_SIZE   MESSAGE_SIZE
#define UNKNOWN_CMD   "Command not found\n"
#define BYE_MSG       "Bye bye...\n"
#define NEW_LINE      "\n"

// Le mot à taper pour quitter le shell
#define EXIT_CMD      "exit"

// Taille max d'une commande tapée
#define COMMAND_SIZE  128

// Nombre max de mots dans une commande (programme + arguments)
#define MAX_ARGS      32

// Caractère qui sépare les mots (l'espace)
#define ARG_SEPARATOR ' '

// Une ligne qui ne contient aucun mot
#define NO_ARGS       0

// Case du tableau args qui contient le nom du programme
#define PROGRAM_NAME  0

// Taille max d'un message affiché
#define MESSAGE_SIZE  256

// Valeur renvoyée par les appels système quand ils échouent
#define SYSCALL_ERROR -1

// fork renvoie 0 dans l'enfant
#define CHILD_PID     0

// read renvoie 0 quand on fait Ctrl+D
#define END_OF_INPUT  0

// Conversions pour avoir un temps en millisecondes (1 s = 1000 ms, 1 ms = 1 000 000 ns)
#define MS_PER_SEC    1000
#define NS_PER_MS     1000000

// strncmp renvoie 0 quand les deux textes sont identiques
#define SAME_STRINGS  0

// AFFICHER : écrit un texte à l'écran, arrête tout si ça rate
void print_message(const char *message)
{
    ssize_t written = write(STDOUT_FILENO, message, strnlen(message, MESSAGE_SIZE));

    if (written == SYSCALL_ERROR) {
        perror("write");
        exit(EXIT_FAILURE);
    }
}

// LIRE : lit la commande tapée et enlève la touche Entrée ('\n')
// Renvoie le nombre de caractères lus (0 si Ctrl+D)
ssize_t read_command(char *command)
{
    // COMMAND_SIZE - 1 : on garde une case pour le '\0' de fin
    ssize_t nb_read = read(STDIN_FILENO, command, COMMAND_SIZE - 1);

    if (nb_read == SYSCALL_ERROR) {
        perror("read");
        exit(EXIT_FAILURE);
    }

    command[nb_read] = '\0';

    // Si le dernier caractère est Entrée, on l'efface : "ls -l\n" devient "ls -l"
    if (nb_read > END_OF_INPUT && command[nb_read - 1] == '\n') {
        command[nb_read - 1] = '\0';
    }

    return nb_read;
}

// COUPER EN MOTS : "ls -l /tmp" donne args = {"ls", "-l", "/tmp", NULL}
// Les espaces deviennent des '\0', donc chaque mot devient un texte séparé
// Renvoie le nombre de mots trouvés
int split_command(char *command, char *args[])
{
    int nb_args = NO_ARGS;
    int i = 0;

    // Tant qu'on n'est pas à la fin du texte (MAX_ARGS - 1 garde une case pour le NULL)
    while (command[i] != '\0' && nb_args < MAX_ARGS - 1) {

        // 1. On saute les espaces et on les remplace par '\0'
        while (command[i] == ARG_SEPARATOR) {
            command[i] = '\0';
            i++;
        }

        // 2. Un mot commence ici : on note son adresse dans args
        if (command[i] != '\0') {
            args[nb_args] = &command[i];
            nb_args++;
        }

        // 3. On avance jusqu'à la fin du mot
        while (command[i] != '\0' && command[i] != ARG_SEPARATOR) {
            i++;
        }
    }

    // On met NULL après le dernier mot, execvp en a besoin pour savoir où s'arrête la liste
    args[nb_args] = NULL;

    return nb_args;
}

// QUITTER : affiche "Bye bye..." et arrête le programme
void exit_shell(void)
{
    print_message(BYE_MSG);
    exit(EXIT_SUCCESS);
}

// LANCER : crée un enfant qui devient la commande, le parent attend qu'il ait fini
// Renvoie le status rempli par wait (comment l'enfant s'est terminé)
int execute_command(char *args[])
{
    pid_t pid = fork();

    if (pid == SYSCALL_ERROR) {
        perror("fork");
        exit(EXIT_FAILURE);
    }

    if (pid == CHILD_PID) {
        // ENFANT : il devient la commande. execvp cherche le programme et lui donne tous les mots
        execvp(args[PROGRAM_NAME], args);

        // On arrive ici seulement si execvp a raté (commande inconnue)
        print_message(UNKNOWN_CMD);
        exit(EXIT_FAILURE);
    }

    // PARENT : il attend que l'enfant ait fini
    int status;
    if (wait(&status) == SYSCALL_ERROR) {
        perror("wait");
        exit(EXIT_FAILURE);
    }

    return status;
}

// CHRONOMÈTRE : renvoie l'heure actuelle en millisecondes
// CLOCK_MONOTONIC = une horloge qui avance toujours, faite pour mesurer des durées
long get_time_ms(void)
{
    struct timespec now;

    if (clock_gettime(CLOCK_MONOTONIC, &now) == SYSCALL_ERROR) {
        perror("clock_gettime");
        exit(EXIT_FAILURE);
    }

    // tv_sec = les secondes, tv_nsec = les nanosecondes
    // ms = secondes x 1000 + nanosecondes / 1 000 000
    return now.tv_sec * MS_PER_SEC + now.tv_nsec / NS_PER_MS;
}

// PROMPT : affiche le prompt avec le code (ou le signal) et la durée de la commande précédente
void print_prompt(int status, long elapsed_ms)
{
    char prompt[PROMPT_SIZE];

    if (WIFEXITED(status)) {
        // Finie toute seule : WEXITSTATUS donne le code -> "enseash [exit:0|2ms] % "
        snprintf(prompt, PROMPT_SIZE, PROMPT_EXIT, WEXITSTATUS(status), elapsed_ms);
    } else if (WIFSIGNALED(status)) {
        // Tuée par un signal : WTERMSIG donne le numéro -> "enseash [sign:9|5ms] % "
        snprintf(prompt, PROMPT_SIZE, PROMPT_SIGNAL, WTERMSIG(status), elapsed_ms);
    } else {
        // Ne devrait jamais arriver : on affiche le prompt simple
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

    // Vrai tant qu'aucune commande n'a été lancée (le 1er prompt est simple)
    bool first_command = true;

    print_message(WELCOME_MSG);

    // Boucle infinie : prompt, lire, couper, lancer, recommencer
    while (true) {
        if (first_command) {
            print_message(PROMPT);
        } else {
            print_prompt(status, elapsed_ms);
        }

        // On lit ce que l'utilisateur tape
        command_length = read_command(command);

        // Ctrl+D : on passe à la ligne puis on quitte
        if (command_length == END_OF_INPUT) {
            print_message(NEW_LINE);
            exit_shell();
        }

        // On coupe la commande en mots
        nb_args = split_command(command, args);

        // Aucun mot (juste Entrée ou des espaces) : retour au prompt
        if (nb_args == NO_ARGS) {
            continue;
        }

        // Le premier mot est "exit" : on quitte
        if (strncmp(args[PROGRAM_NAME], EXIT_CMD, COMMAND_SIZE) == SAME_STRINGS) {
            exit_shell();
        }

        // Chronomètre : heure avant, la commande tourne, heure après
        // durée = après - avant
        start_ms = get_time_ms();
        status = execute_command(args);
        elapsed_ms = get_time_ms() - start_ms;

        // Une commande a été lancée : les prochains prompts afficheront les infos
        first_command = false;
    }

    return EXIT_SUCCESS;
}
