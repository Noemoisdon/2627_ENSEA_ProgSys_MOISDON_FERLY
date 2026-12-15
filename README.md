# 2627_ENSEA_ProgSys_MOISDON_FERLY

**OBJECTIFS :**
Le but de ce TP était de réaliser un micro-shell (`enseash`) permettant de lancer des commandes (simples, avec arguments, en arrière-plan), de gérer les redirections et pipes, et d'afficher les codes de sortie (ou signaux) ainsi que les temps d'exécution des programmes lancés.

---

**CONSIGNES & CONTRAINTES :**
* Travail en binôme sur un dépôt GitHub public synchronisé et rendu dans les 24h après la fin du TP
* Code (variables, fonctions, commentaires) rédigé en anglais, sans nombres magiques ni `system()`
* Éviter `printf` (qui s'accorde mal avec `read` et `write`) et privilégier les fonctions `strn...` de `string.h`

---

**DEROULE :**

**Q1/**
La première question n'a pas posé particulièrement de problème, celle-ci consistait à afficher un message d'accueil suivi d'un prompt simple (`enseash %`) :
<img width="1110" height="57" alt="image" src="https://github.com/user-attachments/assets/d6c04de9-682d-4c53-90b2-614c71bf6717" />
Pour ce faire, on code la fonction d'affichage `_write_str_` (à base de `write`) qui nous sera utile par la suite.
* write_str : écrit une chaîne sur la sortie standard (STDOUT_FILENO) via l'appel système write (plafonné à MSG_MAX octets).

**Q2/**
La deuxième question fait suite à la première et introduit la boucle REPL (*read-eval-print loop*) : lecture de la commande saisie, exécution d'une commande simple sans argument, puis retour au prompt `enseash %`. Il devient possible de lancer des commandes simples inclues dans la système telles que "date" ou "fortune". 

<img width="797" height="142" alt="image" src="https://github.com/user-attachments/assets/c2d8cd36-5b55-4fe7-8c97-d10e0af08b4e" />

Ici, un premier problème se posa : en premier lieu, le code de la question était écrit de façon à lire en dur les strings donnés en ligne de commande, ce qui ne permettait pas d'utiliser "date" ou "fortune", ou du moins pas de façon ergonomique. Il a fallu recommencer de façon à ce que le programme analyse les strings donnés.

* read_command : lit une ligne caractère par caractère depuis l'entrée standard (STDIN_FILENO) jusqu'au retour à la ligne (\n) ou à la fin du flux (EOF), puis ajoute \0.
* run_simple :Crée un processus enfant avec fork().
  + Dans l'enfant (pid == 0), remplace le programme en cours par la commande saisie via execlp (en cherchant dans le PATH).
  + Dans le parent, attend la fin de l'enfant avec wait(NULL).
  
**Q3/**
On ajoute ici la gestion de la sortie propre du shell : il devient possible de quitter le programme en tapant `"exit"` (avec affichage de `Bye bye...`) ou via un `<ctrl>+d` (la fin de flux (n == 0) est explicitement associée à Ctrl+D en entrée interactive)

**Q4/**
(Utilisation d'IA) Cette étape consiste à récupérer l'état de fin du processus fils pour afficher dans le prompt le code de retour (`[exit:...]`) ou le numéro de signal (`[sign:...]`) de la commande précédente.

* Structure `last_result` : mémorise si au moins une commande a déjà été exécutée (`valid`) et son état brut de terminaison (`status`).
* Récupération du statut (`run_simple`): remplace `wait(NULL)` par `waitpid(pid, &res->status, 0)` pour stocker le statut de l'enfant et activer `res->valid = 1`.
* Construction dynamique du prompt (`build_prompt`) :
    + Avant la première commande (`valid == 0`), affiche `enseash % `.
    + Ensuite, inspecte `status` avec les macros POSIX : `WIFEXITED` / `WEXITSTATUS` pour un arrêt normal (`exit:<code>`), ou `WIFSIGNALED` / `WTERMSIG` pour un arrêt par signal (`sign:<num>`).
* Helpers de formatage (`append_str` et `append_uint`): concatènent les chaînes et convertissent les entiers en décimal sans utiliser `printf`.

**Q5/**
On intègre la mesure du temps d'exécution de chaque commande grâce à `clock_gettime`, affiché directement dans le prompt à côté du code de sortie ou du signal (par exemple `[exit: 0|10ms]`).

* Les codes de retour et de signal (exit: et sign:)
  + Le noyau Unix/Linux renvoie un entier status au parent via waitpid lorsque le processus enfant se termine.
  + WIFEXITED(status) et WEXITSTATUS(status) indiquent une fin normale et retournent le code de sortie (souvent de 0 pour succès à 255, avec 1 ou 2 pour une erreur).
  + WIFSIGNALED(status) et WTERMSIG(status) indiquent une fin par signal (comme SIGINT avec Ctrl+C, SIGKILL numéro 9 ou SIGSEGV numéro 11) et donnent le numéro du signal.
* La mesure du temps (clock_gettime et CLOCK_MONOTONIC)
  + struct timespec stocke un instant précis avec tv_sec (secondes) et tv_nsec (nanosecondes).
  + CLOCK_MONOTONIC est une horloge continue sans sauts liés aux réglages d'heure, adaptée à la mesure de durée.
  + elapsed_ms calcule la différence entre start et end, multiplie les secondes par 1000 (MS_PER_SEC) et divise les nanosecondes par 1000000 (NS_PER_MS).
* La lecture et l'écriture sans printf / fgets
  + read(STDIN_FILENO, &c, 1) lit un octet à la fois directement sur l'entrée standard (0) pour éviter les effets des tampons de stdio.h avec les pipes ou scripts.
  + write(STDOUT_FILENO, ...) écrit directement sur la sortie standard (1).
  + append_str et append_uint construisent le prompt sans snprintf/printf, avec un tampon digits rempli de la fin vers le début pour la base 10.
* L'exécution d'une commande (fork + execlp + waitpid)
  + fork() duplique le processus courant (0 dans l'enfant, PID de l'enfant dans le parent, -1 en cas d'erreur).
  + execlp(cmd, cmd, (char *)NULL) remplace le programme de l'enfant par cmd via le PATH, et en cas d'échec affiche l'erreur avec perror puis quitte immédiatement avec _exit(EXIT_FAILURE).
  + waitpid(pid, &res->status, 0) bloque le parent jusqu'à la fin de l'enfant ciblé et récupère son état.
  
**Q6/**
La commande ne se limite plus à un seul mot : on découpe la chaîne saisie afin d'exécuter des commandes complexes avec leurs arguments.

**Q7/**
On met en place la gestion des redirections d'entrée (`<`) et de sortie (`>`) vers/depuis des fichiers avant l'exécution de la commande.

**Q8/**
Cette question porte sur la redirection de type pipe (`|`), permettant d'enchaîner la sortie standard d'une commande vers l'entrée standard d'une autre.

**Q9/**
Dernière étape du TP, l'exécution en arrière-plan avec `&` :
* Définition d'une structure de données pour suivre les processus lancés en arrière-plan
* Utilisation d'un `wait` non-bloquant pour renvoyer le prompt immédiatement (`[1&]`) et notifier la fin des jobs
* Ajustement de la mesure du temps d'exécution via `wait4`
