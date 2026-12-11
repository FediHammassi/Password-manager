# Password Manager — Gestionnaire de Mots de Passe

Mini-projet en langage C réalisé dans le cadre du cursus de l'**ENIT** (École Nationale d'Ingénieurs de Tunis).  
Application console permettant de stocker, générer, évaluer et sécuriser des identifiants de connexion.

---

## Fonctionnalités

* **Authentification :** Protection de l'accès au coffre par un mot de passe maître au démarrage (3 tentatives maximum, chiffré en mémoire).
* **Gestion des comptes (CRUD) :** Ajout, modification, suppression, affichage masqué et consultation déchiffrée des mots de passe.
* **Générateur de mots de passe :** Génération aléatoire paramétrable (longueur de 8 à 32 caractères, majuscules, minuscules, chiffres et symboles) avec enregistrement direct optionnel.
* **Évaluation de la robustesse :** Calcul d'un score sur 100 (`Faible`, `Moyen`, `Fort`, `Très fort`) accompagné de conseils personnalisés.
* **Chiffrement :** Chiffrement et déchiffrement des mots de passe en mémoire via l'algorithme de César.
* **Recherche multicritère :** Filtrage des comptes par identifiant ou par site/service.
* **Horodatage automatique :** Attribution automatique des dates de création et de modification au format `JJ/MM/AAAA`.

---

## Structure du Projet

```text
Password-manager/
├── headers/
│   └── project.h       # Définition de la structure Compte et prototypes des fonctions
├── main.c              # Point d'entrée, authentification et menu principal
├── fonctions.c         # Implémentation des fonctionnalités et gestion de la liste chaînée
└── README.md           # Documentation et suivi d'avancement du projet
```

---

## Compilation et Exécution

Compiler le projet avec `gcc` depuis la racine du dossier :

```bash
gcc -Wall -Wextra main.c fonctions.c -Iheaders -o main.exe
```

Lancer l'exécutable :

```bash
./main.exe
```

---

## Journal d'Avancement

### Version 1 — Architecture Statique (Tableau)
* **Séance 1 :** Création de l'interface console et du menu principal.
* **Séance 2 :** Création des premières fonctions de gestion en mode statique (jusqu'à `afficher_comptes`).
* **Séance 3 :**
  * Décomposition modulaire du projet en plusieurs fichiers (`main.c`, `fonctions.c`, `headers/project.h`).
  * Implémentation de la génération et de l'évaluation de robustesse des mots de passe, du chiffrement de César, ainsi que de la recherche de comptes suivant un critère.
  * Finalisation de la version statique.

### Version 2 — Architecture Dynamique (Liste Chaînée)
* **Séance 4 :**
  * Migration du tableau statique vers une liste chaînée dynamique (`struct Compte *next`).
  * Allocation et libération dynamique de la mémoire (`malloc` / `free`), avec nettoyage complet à la fermeture (`vider_coffre`).
  * Ajout de l'authentification par mot de passe maître et de l'horodatage automatique.

### À venir
* **Séance 5 :** Persistance des données sur fichiers, chiffrement XOR et module d'audit de sécurité.
