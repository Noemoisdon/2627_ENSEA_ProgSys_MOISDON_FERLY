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
On ajoute ici la gestion de la sortie propre du shell : il devient possible de quitter le programme en tapant `"exit"` (avec affichage de `Bye bye...`) ou via un `<ctrl>+d` (la fin de flux (n == 0) est explicitement associée à Ctrl+D en entrée interactive).

<img width="821" height="91" alt="image" src="https://github.com/user-attachments/assets/6270f417-e733-4d2e-bbe9-aadd62a8d811" />


**Q4/**
(Utilisation d'IA) Cette étape consiste à récupérer l'état de fin du processus fils pour afficher dans le prompt le code de retour (`[exit:...]`) ou le numéro de signal (`[sign:...]`) de la commande précédente.

* Structure `last_result` : mémorise si au moins une commande a déjà été exécutée (`valid`) et son état brut de terminaison (`status`).
* Récupération du statut (`run_simple`): remplace `wait(NULL)` par `waitpid(pid, &res->status, 0)` pour stocker le statut de l'enfant et activer `res->valid = 1`.
* Construction dynamique du prompt (`build_prompt`) :
    + Avant la première commande (`valid == 0`), affiche `enseash % `.
    + Ensuite, inspecte `status` avec les macros POSIX : `WIFEXITED` / `WEXITSTATUS` pour un arrêt normal (`exit:<code>`), ou `WIFSIGNALED` / `WTERMSIG` pour un arrêt par signal (`sign:<num>`).
* Helpers de formatage (`append_str` et `append_uint`): concatènent les chaînes et convertissent les entiers en décimal sans utiliser `printf`.

<img width="772" height="166" alt="image" src="https://github.com/user-attachments/assets/23cb868c-4e41-4c06-8fea-987f5f4b40ef" />

**Q5/**
On intègre la mesure du temps d'exécution de chaque commande grâce à `clock_gettime`, affiché directement dans le prompt à côté du code de sortie ou du signal (par exemple `[exit: 0|10ms]`)..
* La mesure du temps (clock_gettime et CLOCK_MONOTONIC)
  + struct timespec stocke un instant précis avec tv_sec (secondes) et tv_nsec (nanosecondes).
  + CLOCK_MONOTONIC est une horloge continue sans sauts liés aux réglages d'heure, adaptée à la mesure de durée.
  + elapsed_ms calcule la différence entre start et end, multiplie les secondes par 1000 (MS_PER_SEC) et divise les nanosecondes par 1000000 (NS_PER_MS).

  <img width="772" height="120" alt="image" src="https://github.com/user-attachments/assets/a0a0b338-c582-4cd5-b139-0150f81529b1" />

**Q6/**
(utilisation IA)La commande ne se limite plus à un seul mot : on découpe la chaîne saisie afin d'exécuter des commandes avec leurs arguments (par exemple `ls -l /tmp`). Pour ce faire, on ajoute le découpage de la ligne sur place (`is_blank` et `tokenize`) et on remplace `execlp` par `execvp` dans `run_command`.

- Découpage de la ligne en arguments (`is_blank` et `tokenize`)
  + `is_blank` vérifie si un caractère est une espace (`' '`) ou une tabulation (`'\t'`).
  + `tokenize` découpe la chaîne `line` sur place en remplaçant les séparateurs par `'\0'` et remplit le tableau `tokens` (jusqu'à `MAX_TOKENS - 1` éléments, terminé par `NULL`).
  + Si `tokenize` retourne `0` (ligne vide ou uniquement des espaces/tabulations), la boucle ignore la ligne et réaffiche le prompt.
- Exécution avec arguments (`run_command`)
  + Remplace `run_simple` et `execlp` par `execvp(argv[0], argv)`, qui cherche `argv[0]` dans le `PATH` tout en passant le tableau complet d'arguments et d'options.
  + Conserve la mesure du temps (`CLOCK_MONOTONIC`) et la récupération du statut (`waitpid`) dans `res`.
- Boucle principale (`main`)
  + Déclare `char *tokens[MAX_TOKENS]` et appelle `tokenize(line, tokens, MAX_TOKENS)` avant `run_command(tokens, &last)`.
<img width="771" height="273" alt="image" src="https://github.com/user-attachments/assets/73f4f3aa-1dff-412a-a118-69dceeaf7da3" />

**Q7/**
(utilisation IA) On met en place la gestion des redirections d'entrée (`<`) et de sortie (`>`) vers ou depuis des fichiers avant l'exécution de la commande.

- Analyse des redirections (struct command et build_command)
  + Stocke argv, in_file (après <) et out_file (après >), vérifie la syntaxe et signale enseash: syntax error en cas d'erreur.
- Redirections dans l'enfant (redirect et exec_command)
  + Ouvre le fichier via open, redirige STDIN_FILENO ou STDOUT_FILENO avec dup2, ferme le descripteur en trop puis lance execvp.
- Exécution et boucle (run_command et main)
  + Transmet struct command à l'enfant tout en conservant la mesure du temps (CLOCK_MONOTONIC), le statut (waitpid), le prompt et la sortie propre.
