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
