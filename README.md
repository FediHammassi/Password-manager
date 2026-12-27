# Password Manager — Gestionnaire de Mots de Passe Local
Mini-projet en langage C réalisé à l'**ENIT** (École Nationale d'Ingénieurs de Tunis), encadré par **M. Anis BEN AISSA** (année universitaire 2026–2027).  
Application console locale permettant de stocker, chiffrer, générer, évaluer et auditer des identifiants de connexion.

> **Avertissement pédagogique :** les algorithmes de hachage et de chiffrement utilisés sont volontairement simples et destinés à un cadre académique. Ils ne doivent pas être utilisés pour protéger des comptes réels.

---

## Fonctionnalités

### Cœur fonctionnel (V1 & V2)
* **Authentification par mot de passe maître :** définition lors de la première exécution avec stockage exclusif de l'empreinte (hachage djb2 + FNV-1a salé) dans `master.txt`, 3 tentatives maximum et re-saisie obligatoire avant consultation d'un mot de passe.
* **Gestion des comptes (CRUD) sur liste chaînée :** ajout (saisie manuelle ou génération directe), modification, suppression, affichage masqué et consultation sécurisée.
* **Gestion mémoire dynamique sécurisée :** chaînes allouées à leur taille exacte (`strlen + 1`) et effacement mémoire octet par octet avant chaque `free()` ainsi qu'à la fermeture du programme.
* **Chiffrement XOR + hexadécimal & persistance :** dérivation d'une clé en mémoire uniquement à partir du mot de passe maître, sauvegarde chiffrée en hexadécimal dans `coffre.txt` et conservation des fonctions de César (historique V1).
* **Générateur de mots de passe :** génération aléatoire de 8 à 32 caractères (majuscules, minuscules, chiffres, symboles) avec garantie de présence des catégories sélectionnées et enregistrement direct optionnel.
* **Évaluation de la robustesse :** calcul d'un score sur 100 (`Faible`, `Moyen`, `Fort`, `Tres fort`) avec conseils d'amélioration ciblés.
* **Recherche et tri avancés :** recherche insensible à la casse par identifiant ou site/service ; tri de la liste chaînée par site, par niveau de robustesse ou par ancienneté.
* **Audit de sécurité :** détection des mots de passe faibles, des doublons (sans affichage en clair), des mots de passe non modifiés depuis plus de 90 jours et synthèse globale.
* **Journalisation :** traçabilité horodatée de toutes les opérations sensibles dans `journal.txt` (aucun mot de passe en clair).

### Bonus implémentés
* **Saisie masquée :** affichage d'étoiles `*` avec gestion de `Backspace` et `Entrée` (`_getch()` sous Windows, `termios` sous Linux/macOS).
* **Verrouillage temporaire persistant :** blocage de 30 secondes après 3 échecs d'authentification (horodatage persisté dans `verrou.txt`).
* **Changement du mot de passe maître :** vérification de l'ancien mot de passe, mise à jour de `master.txt` et rechiffrement immédiat complet de `coffre.txt`.
* **Détection par fichier dictionnaire :** lecture insensible à la casse de `dictionnaire.txt` avec repli automatique sur une liste interne si le fichier est absent.
* **Interface graphique Windows (Win32) :** toutes les fonctions de la console dans `gui.exe`, avec les mêmes fichiers de données.
* **Interface couleur console :** codes ANSI sobres activés automatiquement sous Windows et POSIX.
* **Export lisible :** génération de `export_comptes.txt` contenant le tableau des comptes sans les mots de passe.

---

## Architecture du Projet

```text
Password-manager/
├── .vscode/
│   └── tasks.json          # Tâche de compilation gcc (-Wall -Wextra)
├── headers/
│   ├── backend.h           # Constantes, structure Compte et prototypes du backend
│   ├── gui.h               # Prototypes de l'interface graphique
│   └── project.h           # Couleurs ANSI et prototypes de l'interface console
├── gui_main.c              # Interface graphique Win32 (gui.exe) : écrans et tableau
├── gui_dialogues.c         # Fenêtres : compte, révélation, audit, outils, mot de passe maître
├── main.c                  # Cycle de vie (verrou, auth, chargement, menu, sauvegarde)
├── backend.c               # CRUD, crypto pédagogique, audit, tri et persistance (sans affichage)
├── fonctions.c             # Interface console : saisies, menus et affichage
├── dictionnaire.txt        # Liste de mots de passe courants pour l'évaluation
└── README.md               # Documentation du projet
```

---

## Compilation et Exécution

```bash
# Version console
gcc -Wall -Wextra main.c fonctions.c backend.c -Iheaders -o main.exe
./main.exe

# Version graphique (Windows)
gcc -Wall -Wextra gui_main.c gui_dialogues.c backend.c -Iheaders -o gui.exe -mwindows -lcomctl32
./gui.exe
```
