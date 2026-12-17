# enseash, micro shell ENSEA

TP de synthèse de programmation système, réalisé par Zakaria Bouteria et Yassine Amriou - 2G1 TD3 TP6 ENSEA

## Question 1 : message d'accueil et prompt

Au lancement, le shell affiche un message d'accueil puis le prompt `enseash % `.

Comme `printf` est interdit, on utilise l'appel système `write` sur la sortie standard (`STDOUT_FILENO`). En effet `printf` garde le texte dans un tampon avant de l'afficher, alors que `write` l'écrit tout de suite, donc mélanger les deux peut afficher les messages dans le désordre. L'affichage est regroupé dans une fonction `print_message`, qui vérifie aussi le retour de `write` et arrête le programme en cas d'erreur. Les messages sont définis avec des `#define` pour ne pas avoir de chaînes écrites en dur dans le code.

Le prompt ne se termine pas par un retour à la ligne, pour que l'utilisateur tape sa commande juste après.

```
$ ./enseash
Bienvenue dans le Shell ENSEA.
Pour quitter, tapez 'exit'.
enseash %
```
## Question 2 : exécution d'une commande simple

### a) Lecture de la commande saisie

La commande est lue avec l'appel système `read` sur l'entrée standard (`STDIN_FILENO`), dans un tableau de taille `COMMAND_SIZE`. On lit au plus `COMMAND_SIZE - 1` caractères pour garder une place pour le `\0` de fin de chaîne. La touche Entrée ajoute un `\n` à la fin, on le retire sinon le nom de la commande serait faux (`"date\n"` au lieu de `"date"`).

### b) Exécution d'une commande simple

Si le shell appelait directement `execlp`, il serait remplacé par la commande et s'arrêterait. On crée donc d'abord un processus enfant avec `fork`. L'enfant se remplace par la commande avec `execlp`, qui cherche le programme dans le PATH. Si `execlp` échoue (commande inconnue), l'enfant affiche `Command not found` et se termine avec `exit`, pour ne pas continuer la boucle à la place du shell.

### c) Retour au prompt

Pendant que l'enfant exécute la commande, le parent attend sa fin avec `wait`. Le tout est dans une boucle `while`, donc le shell réaffiche ensuite le prompt et attend la commande suivante. Une ligne vide réaffiche simplement le prompt, et si `read` renvoie 0 (Ctrl+D) on sort de la boucle.

```
enseash % date
Thu Dec 10 08:40:08 CET 2026
enseash % pwd
/home/zakaria/enseash
enseash % toto
Command not found
enseash %
```

## Question 3 : sortie du shell avec exit ou Ctrl+D

On peut quitter le shell de deux façons, en tapant `exit` ou en faisant Ctrl+D. Dans les deux cas le shell affiche `Bye bye...` puis se termine.

Pour reconnaître `exit`, on compare la commande avec `strncmp` qui renvoie 0 quand les deux chaînes sont identiques. Ce test est fait avant l'exécution, sinon le shell chercherait un programme appelé `exit`. Ctrl+D ferme l'entrée standard et `read` renvoie alors 0. Dans ce cas on affiche d'abord un retour à la ligne, car le curseur est encore sur la ligne du prompt. Le message et l'arrêt sont regroupés dans une fonction `exit_shell` pour ne pas répéter le même code.

```
enseash % exit
Bye bye...
$
```
## Question 4 : affichage du code de retour ou du signal

Après chaque commande, le prompt indique comment elle s'est terminée, avec `[exit:code]` si elle a fini normalement ou `[sign:numéro]` si elle a été tuée par un signal.

On utilise le `status` rempli par `wait`, que la fonction `execute_command` renvoie maintenant au `main`. La fonction `print_prompt` teste ce status avec `WIFEXITED`, et dans ce cas récupère le code de retour avec `WEXITSTATUS`. Sinon elle teste `WIFSIGNALED` et récupère le numéro du signal avec `WTERMSIG`. Le texte du prompt est construit avec `snprintf`, qui écrit dans un tableau sans rien afficher, puis il est affiché avec `write`. Le premier prompt reste simple car aucune commande n'a encore été lancée, c'est le rôle de la variable `first_command`.

Pour tester le signal, on lance `cat` dans le shell puis `pkill -9 cat` dans un autre terminal.

```
enseash % date
Thu Dec 17 09:02:34 CET 2026
enseash [exit:0] % toto
Command not found
enseash [exit:1] % cat
enseash [sign:9] %
```

## Question 5 : mesure du temps d'exécution

Le prompt affiche maintenant aussi le temps d'exécution de la commande précédente, en millisecondes.

On lit l'heure avec `clock_gettime` juste avant et juste après l'appel à `execute_command`, et la différence donne la durée. On utilise l'horloge `CLOCK_MONOTONIC`, qui avance toujours même si l'heure du système est modifiée, ce qui la rend adaptée à la mesure d'une durée. La fonction `get_time_ms` convertit le résultat en millisecondes en multipliant les secondes (`tv_sec`) par 1000 et en divisant les nanosecondes (`tv_nsec`) par 1 000 000. Cette durée est ensuite ajoutée au prompt par `print_prompt`.

```
enseash % date
Thu Dec 17 10:16:11 CET 2026
enseash [exit:0|1ms] % toto
Command not found
enseash [exit:1|1ms] % cat
enseash [sign:9|2023ms] %
```
## Question 6 : exécution d'une commande avec arguments

Le shell accepte maintenant des commandes avec des arguments, comme `hostname -i` ou `ls -l /tmp`.

La fonction `split_command` découpe la commande en mots. Elle parcourt la chaîne, remplace les espaces par des `\0` et range l'adresse du début de chaque mot dans un tableau `args`. Chaque mot devient ainsi une chaîne séparée, sans avoir à les recopier. Plusieurs espaces de suite sont ignorés. Le tableau se termine par `NULL`, ce qui indique la fin des arguments. On n'utilise pas `strtok` car le sujet impose les fonctions `strn...` pour manipuler les chaînes.

L'enfant lance ensuite la commande avec `execvp` à la place de `execlp`. `execvp` prend un tableau d'arguments, il fonctionne donc quel que soit le nombre de mots. Une ligne qui ne contient que des espaces est ignorée, et `exit` est reconnu même avec des espaces autour.

```
enseash % hostname -i
10.10.2.245
enseash [exit:0|2ms] % echo hello world
hello world
enseash [exit:0|2ms] % sleep 1
enseash [exit:0|1002ms] %
```
## Question 7 : redirections avec < et >

Le shell gère maintenant les redirections. Avec `>` la sortie de la commande est écrite dans un fichier au lieu de l'écran, et avec `<` la commande lit un fichier au lieu du clavier.

La fonction `handle_redirections` cherche les symboles `<` et `>` dans les mots de la commande. Le mot qui suit le symbole est le nom du fichier. La fonction `redirect` ouvre ce fichier avec `open`, puis `dup2` le branche à la place de l'entrée standard (`STDIN_FILENO`) ou de la sortie standard (`STDOUT_FILENO`), et le descripteur inutile est fermé avec `close`. Pour `>`, le fichier est créé s'il n'existe pas (`O_CREAT`) et vidé s'il existe (`O_TRUNC`). Le symbole est ensuite remplacé par `NULL` dans le tableau d'arguments, pour que le programme ne reçoive pas le symbole ni le nom du fichier.

Les redirections sont faites dans le processus enfant, juste avant `execvp`. Le shell garde ainsi son clavier et son écran, et le programme lancé hérite de la redirection.

```
enseash % ls > filelist.txt
enseash [exit:0|1ms] % wc -l < filelist.txt
44
enseash [exit:0|4ms] %
```

## Question 8 : redirection avec un pipe

Le shell gère maintenant le pipe `|`, qui envoie la sortie d'une commande dans l'entrée d'une autre, comme dans `ls | wc -l`.

La fonction `find_pipe` cherche le symbole `|` dans les mots de la commande. Il est remplacé par `NULL`, ce qui coupe le tableau en deux listes d'arguments, une pour la commande de gauche et une pour celle de droite. La fonction `execute_pipe` crée un tube avec `pipe`, puis deux processus enfants avec `fork_pipe_child`. Le premier branche sa sortie standard sur l'entrée du tube avec `dup2`, le second branche son entrée standard sur la sortie du tube. Chaque enfant ferme ensuite les deux bouts du tube et lance sa commande. Le parent ferme aussi les deux bouts, sinon la commande de droite attendrait des données indéfiniment, puis il attend les deux enfants avec `waitpid`. Le prompt affiche le code de retour de la commande de droite, comme dans bash.

Les messages d'erreur sont maintenant écrits sur la sortie d'erreur (`STDERR_FILENO`) avec `print_error`, pour qu'ils ne passent pas dans le tube.

```
enseash % ls | wc -l
44
enseash [exit:0|5ms] %
```
