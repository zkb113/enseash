# enseash, micro shell ENSEA

TP de synthèse de programmation système, réalisé par Zakaria Bouteria et Yassine.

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

Le shell tourne maintenant en boucle. Il affiche le prompt, lit la commande avec `read`, l'exécute puis revient au prompt.

On retire le `\n` ajouté par la touche Entrée, sinon le nom de la commande serait faux. Pour exécuter la commande sans que le shell s'arrête, on crée un processus enfant avec `fork`. L'enfant se remplace par la commande avec `execlp`, qui cherche le programme dans le PATH. Pendant ce temps le parent attend sa fin avec `wait`, puis réaffiche le prompt. Si `execlp` échoue, l'enfant affiche `Command not found` et se termine, pour ne pas continuer la boucle à la place du shell.

Une ligne vide réaffiche simplement le prompt, et `read` qui renvoie 0 (Ctrl+D) arrête la boucle.

```
enseash % date
Thu Dec 10 08:40:08 CET 2026
enseash % pwd
/home/zakaria/enseash
enseash % toto
Command not found
enseash %
```
