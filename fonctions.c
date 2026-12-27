#include <stdio.h>
#include "headers/project.h"
#include <string.h>
#include <stdlib.h>

//Pour assurer portabilité windows-linux

#ifdef _WIN32
#include <conio.h>
#include <windows.h>
#else
#include <termios.h>
#include <unistd.h>
#endif

// Partie interface couleur:

void activer_couleurs(void) {
#ifdef _WIN32
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut != INVALID_HANDLE_VALUE) {
        DWORD dwMode = 0;
        if (GetConsoleMode(hOut, &dwMode)) {
            dwMode |= 0x0004;
            SetConsoleMode(hOut, dwMode);
        }
    }
#endif
}

int lire_ligne(char *buffer, size_t taille) {
    if (fgets(buffer, (int)taille, stdin) == NULL) {
        buffer[0] = '\0';
        return 0;
    }
    size_t len = strlen(buffer);
    if (len > 0 && buffer[len - 1] == '\n') {
        buffer[len - 1] = '\0';
        len--;
        if (len > 0 && buffer[len - 1] == '\r') {
            buffer[len - 1] = '\0';
        }
    } else {
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) {
        }
    }
    return 1;
}

int lire_entier(int *valeur) {
    char tampon[64];
    char *fin = NULL;
    long val;
    if (!lire_ligne(tampon, sizeof(tampon))) {
        return 0;
    }
    if (tampon[0] == '\0') {
        return 0;
    }
    val = strtol(tampon, &fin, 10);
    if (fin == tampon) {
        return 0;
    }
    while (*fin == ' ' || *fin == '\t') {
        fin++;
    }
    if (*fin != '\0') {
        return 0;
    }
    *valeur = (int)val;
    return 1;
}

void lire_mot_de_passe_masque(char *buffer, size_t taille) {
    if (taille == 0) {
        return;
    }
#ifdef _WIN32 //pour windows
    size_t i = 0;
    int ch;
    while (1) {
        ch = _getch();
        if (ch == '\r' || ch == '\n') {
            printf("\n");
            break;
        } else if (ch == '\b' || ch == 127) {
            if (i > 0) {
                i--;
                printf("\b \b");
                fflush(stdout);
            }
        } else if (ch == 0 || ch == 224) {
            (void)_getch();
        } else if (ch >= 32 && ch <= 126 && i < taille - 1) {
            buffer[i++] = (char)ch;
            printf("*");
            fflush(stdout);
        }
    }
    buffer[i] = '\0';
#else //pour Linux
    if (!isatty(STDIN_FILENO)) {
        lire_ligne(buffer, taille);
        return;
    }
    struct termios ancien, nouveau;
    tcgetattr(STDIN_FILENO, &ancien);
    nouveau = ancien;
    nouveau.c_lflag &= (tcflag_t)~(ECHO | ICANON);
    tcsetattr(STDIN_FILENO, TCSANOW, &nouveau);
    size_t i = 0;
    int ch;
    while ((ch = getchar()) != EOF) {
        if (ch == '\n' || ch == '\r') {
            printf("\n");
            break;
        } else if (ch == '\b' || ch == 127) {
            if (i > 0) {
                i--;
                printf("\b \b");
                fflush(stdout);
            }
        } else if (ch >= 32 && ch <= 126 && i < taille - 1) {
            buffer[i++] = (char)ch;
            printf("*");
            fflush(stdout);
        }
    }
    buffer[i] = '\0';
    tcsetattr(STDIN_FILENO, TCSANOW, &ancien);
#endif
}

static void lire_champ_texte(const char *invite, char *buffer, size_t taille) {
    while (1) {
        printf("%s", invite);
        if (!lire_ligne(buffer, taille)) {
            if (feof(stdin)) {
                exit(0);
            }
            continue;
        }
        if (buffer[0] == '\0') {
            printf("%sCe champ ne peut pas etre vide.%s\n", C_ROUGE, C_RESET);
            continue;
        }
        if (strchr(buffer, '|') != NULL) {
            printf("%sLe caractere '|' n'est pas autorise dans ce champ.%s\n", C_ROUGE, C_RESET);
            continue;
        }
        return;
    }
}

static const char *couleur_robustesse(const char *niveau) {
    if (strcmp(niveau, "Tres fort") == 0) {
        return C_VERT;
    }
    if (strcmp(niveau, "Fort") == 0) {
        return C_CYAN;
    }
    if (strcmp(niveau, "Moyen") == 0) {
        return C_JAUNE;
    }
    return C_ROUGE;
}

static void produire_mot_de_passe_aleatoire(char *pwd) {
    int len = 0, maj = 0, min = 0, chiff = 0, symb = 0, ok = 0;

    do {
        printf("Saisir la longueur du mot de passe (8 a 32) : ");
        if (!lire_entier(&len) || len < 8 || len > 32) {
            printf("%sVeuillez saisir un entier entre 8 et 32.%s\n", C_ROUGE, C_RESET);
            len = 0;
        }
    } while (len < 8 || len > 32);

    do {
        printf("Inclure des majuscules ? (1=OUI, 2=NON) : ");
        if (!lire_entier(&maj) || (maj != 1 && maj != 2)) maj = 2;
        printf("Inclure des minuscules ? (1=OUI, 2=NON) : ");
        if (!lire_entier(&min) || (min != 1 && min != 2)) min = 2;
        printf("Inclure des chiffres ?   (1=OUI, 2=NON) : ");
        if (!lire_entier(&chiff) || (chiff != 1 && chiff != 2)) chiff = 2;
        printf("Inclure des symboles ?   (1=OUI, 2=NON) : ");
        if (!lire_entier(&symb) || (symb != 1 && symb != 2)) symb = 2;
        ok = (maj == 1) + (min == 1) + (chiff == 1) + (symb == 1);
        if (!ok) {
            printf("%sIl faut choisir au moins un type de caracteres.%s\n", C_ROUGE, C_RESET);
        }
    } while (!ok);

    generer_mdp_aleatoire_brut(pwd, len, maj == 1, min == 1, chiff == 1, symb == 1);
}

void afficherMenuPrincipal(void) {
    printf("\n%s%s=========================================%s\n", C_GRAS, C_CYAN, C_RESET);
    printf("%s%s      GESTIONNAIRE DE MOTS DE PASSE      %s\n", C_GRAS, C_CYAN, C_RESET);
    printf("%s%s=========================================%s\n", C_GRAS, C_CYAN, C_RESET);
    printf("1. Gerer les comptes\n");
    printf("2. Generer un mot de passe\n");
    printf("3. Evaluer la robustesse d'un mot de passe\n");
    printf("4. Rechercher / Trier les comptes\n");
    printf("5. Audit de securite\n");
    printf("6. Quitter\n");
    printf("%s=========================================%s\n\n", C_CYAN, C_RESET);
}

Compte *creer_compte(int num) {
    char buf_site[TAILLE_TAMPON];
    char buf_id[TAILLE_TAMPON];
    char buf_mdp[TAILLE_TAMPON];
    int mode = 0;

    lire_champ_texte("Site ou service : ", buf_site, sizeof(buf_site));
    lire_champ_texte("Identifiant : ", buf_id, sizeof(buf_id));

    do {
        printf("Mot de passe : 1. Saisir manuellement | 2. Generer automatiquement : ");
        if (!lire_entier(&mode) || (mode != 1 && mode != 2)) {
            printf("%sChoix invalide.%s\n", C_ROUGE, C_RESET);
            mode = 0;
        }
    } while (mode == 0);

    if (mode == 1) {
        do {
            printf("Mot de passe : ");
            lire_mot_de_passe_masque(buf_mdp, sizeof(buf_mdp));
            if (buf_mdp[0] == '\0') {
                printf("%sLe mot de passe ne peut pas etre vide.%s\n", C_ROUGE, C_RESET);
            }
        } while (buf_mdp[0] == '\0');
    } else {
        produire_mot_de_passe_aleatoire(buf_mdp);
        printf("%sMot de passe genere : %s%s\n", C_VERT, buf_mdp, C_RESET);
    }

    Compte *c = creer_compte_donnees(num, buf_site, buf_id, buf_mdp);
    if (c != NULL && mode == 2) {
        char niveau[TAILLE_NIVEAU];
        evaluer_robustesse(buf_mdp, niveau, 1);
    }
    effacer_memoire(buf_mdp, sizeof(buf_mdp));
    return c;
}

void ajouter_compte(Compte **head) {
    int num = prochain_numero(*head);
    Compte *nouveau = creer_compte(num);
    if (nouveau == NULL) {
        printf("%sErreur d'allocation memoire.%s\n", C_ROUGE, C_RESET);
        return;
    }

    inserer_compte(head, nouveau);
    printf("%sCompte #%d ajoute avec succes (Robustesse : %s%s%s).%s\n",
           C_VERT, nouveau->num, couleur_robustesse(nouveau->niveau_robustesse),
           nouveau->niveau_robustesse, C_VERT, C_RESET);
}

void modifier_compte(Compte *head) {
    if (head == NULL) {
        printf("%sPas de compte a modifier.%s\n", C_JAUNE, C_RESET);
        return;
    }

    int target_num;
    printf("Saisir le numero du compte a modifier : ");
    if (!lire_entier(&target_num)) {
        printf("%sSaisie invalide.%s\n", C_ROUGE, C_RESET);
        return;
    }

    if (trouver_compte(head, target_num) == NULL) {
        printf("%sNumero inexistant.%s\n", C_ROUGE, C_RESET);
        return;
    }

    char buf_site[TAILLE_TAMPON];
    char buf_id[TAILLE_TAMPON];
    char buf_mdp[TAILLE_TAMPON];
    int mode = 0;

    lire_champ_texte("Nouveau site ou service : ", buf_site, sizeof(buf_site));
    lire_champ_texte("Nouvel identifiant : ", buf_id, sizeof(buf_id));

    do {
        printf("Nouveau mot de passe : 1. Saisir | 2. Generer : ");
        if (!lire_entier(&mode) || (mode != 1 && mode != 2)) {
            printf("%sChoix invalide.%s\n", C_ROUGE, C_RESET);
            mode = 0;
        }
    } while (mode == 0);

    if (mode == 1) {
        do {
            printf("Nouveau mot de passe : ");
            lire_mot_de_passe_masque(buf_mdp, sizeof(buf_mdp));
            if (buf_mdp[0] == '\0') {
                printf("%sLe mot de passe ne peut pas etre vide.%s\n", C_ROUGE, C_RESET);
            }
        } while (buf_mdp[0] == '\0');
    } else {
        produire_mot_de_passe_aleatoire(buf_mdp);
        printf("%sNouveau mot de passe genere : %s%s\n", C_VERT, buf_mdp, C_RESET);
    }

    if (modifier_compte_donnees(head, target_num, buf_site, buf_id, buf_mdp) != 1) {
        effacer_memoire(buf_mdp, sizeof(buf_mdp));
        printf("%sErreur d'allocation memoire.%s\n", C_ROUGE, C_RESET);
        return;
    }
    if (mode == 2) {
        char niveau[TAILLE_NIVEAU];
        evaluer_robustesse(buf_mdp, niveau, 1);
    }
    effacer_memoire(buf_mdp, sizeof(buf_mdp));
    printf("%sCompte modifie avec succes !%s\n", C_VERT, C_RESET);
}

void supprimer_compte(Compte **head) {
    if (*head == NULL) {
        printf("%sIl n'y a pas de comptes a supprimer.%s\n", C_JAUNE, C_RESET);
        return;
    }

    int n;
    printf("Saisir le numero du compte a supprimer : ");
    if (!lire_entier(&n)) {
        printf("%sSaisie invalide.%s\n", C_ROUGE, C_RESET);
        return;
    }

    if (!supprimer_compte_par_num(head, n)) {
        printf("%sIl n'existe aucun compte avec ce numero.%s\n", C_ROUGE, C_RESET);
        return;
    }
    printf("%sCompte supprime avec succes.%s\n", C_VERT, C_RESET);
}

static void afficher_entete_tableau(void) {
    printf("%-4s | %-20s | %-20s | %-12s | %-10s | %-10s\n",
           "Num", "Site", "Identifiant", "Mot de passe", "Modifie le", "Robustesse");
    printf("-----------------------------------------------------------------------------------------\n");
}

static void afficher_ligne_compte(const Compte *c) {
    printf("%-4d | %-20.20s | %-20.20s | %-12s | %-10s | %s%-10s%s\n",
           c->num,
           c->site,
           c->identifiant,
           "********",
           c->date_modification,
           couleur_robustesse(c->niveau_robustesse),
           c->niveau_robustesse,
           C_RESET);
}

void afficher_comptes(Compte *head) {
    if (head == NULL) {
        printf("%sAucun compte enregistre dans le coffre.%s\n", C_JAUNE, C_RESET);
        return;
    }
    printf("\n%s--- LISTE DES COMPTES ---%s\n", C_CYAN, C_RESET);
    afficher_entete_tableau();
    Compte *curr = head;
    while (curr != NULL) {
        afficher_ligne_compte(curr);
        curr = curr->next;
    }
    printf("-----------------------------------------------------------------------------------------\n");
}

void gerer_compte(Compte **head, unsigned char *cle_xor) {
    int choice = -1;
    do {
        printf("\n%s--- Gerer les comptes ---%s\n", C_CYAN, C_RESET);
        printf("1. Ajouter un nouveau compte\n");
        printf("2. Modifier les informations d'un compte\n");
        printf("3. Supprimer un compte\n");
        printf("4. Afficher la liste des comptes\n");
        printf("5. Afficher le mot de passe d'un compte\n");
        printf("6. Exporter les comptes (sans mots de passe)\n");
        printf("7. Changer le mot de passe maitre\n");
        printf("0. Retour\n");
        printf("Saisir votre choix : ");

        if (!lire_entier(&choice)) {
            printf("%sSaisie invalide.%s\n", C_ROUGE, C_RESET);
            choice = -1;
            continue;
        }

        switch (choice) {
            case 1:
                ajouter_compte(head);
                break;
            case 2:
                modifier_compte(*head);
                break;
            case 3:
                supprimer_compte(head);
                break;
            case 4:
                afficher_comptes(*head);
                break;
            case 5:
                afficher_mot_de_passe(*head);
                break;
            case 6:
                exporter_comptes(*head);
                break;
            case 7:
                changer_mot_de_passe_maitre(*head, cle_xor);
                break;
            case 0:
                printf("--- Retour au menu principal ---\n");
                break;
            default:
                printf("%sSaisie invalide.%s\n", C_ROUGE, C_RESET);
                break;
        }
    } while (choice != 0);
}

void rechercher_compte(Compte *head) {
    if (head == NULL) {
        printf("%sPas de comptes dans le coffre.%s\n", C_JAUNE, C_RESET);
        return;
    }

    int choix = -1;
    char terme[TAILLE_TAMPON];

    do {
        printf("\n%s--- Recherche et Tri ---%s\n", C_CYAN, C_RESET);
        printf("1. Rechercher par identifiant\n");
        printf("2. Rechercher par site ou service\n");
        printf("3. Trier par site (A-Z)\n");
        printf("4. Trier par robustesse (du plus faible au plus fort)\n");
        printf("5. Trier par anciennete (date de modification)\n");
        printf("0. Retour\n");
        printf("Votre choix : ");

        if (!lire_entier(&choix)) {
            printf("%sSaisie invalide.%s\n", C_ROUGE, C_RESET);
            choix = -1;
            continue;
        }

        switch (choix) {
            case 1: {
                lire_champ_texte("Saisir l'identifiant a rechercher : ", terme, sizeof(terme));
                printf("\n%s--- RESULTATS DE LA RECHERCHE ---%s\n", C_CYAN, C_RESET);
                afficher_entete_tableau();
                int rep = 0;
                Compte *curr = head;
                while (curr != NULL) {
                    if (contient_insensible(curr->identifiant, terme)) {
                        afficher_ligne_compte(curr);
                        rep++;
                    }
                    curr = curr->next;
                }
                if (rep == 0) {
                    printf("%sAucun compte trouve avec cet identifiant.%s\n", C_JAUNE, C_RESET);
                }
                printf("-------------------------------------------------------------------------------------------\n");
                break;
            }
            case 2: {
                lire_champ_texte("Saisir le site ou service a rechercher : ", terme, sizeof(terme));
                printf("\n%s--- RESULTATS DE LA RECHERCHE ---%s\n", C_CYAN, C_RESET);
                afficher_entete_tableau();
                int rep = 0;
                Compte *curr = head;
                while (curr != NULL) {
                    if (contient_insensible(curr->site, terme)) {
                        afficher_ligne_compte(curr);
                        rep++;
                    }
                    curr = curr->next;
                }
                if (rep == 0) {
                    printf("%sAucun compte trouve avec ce site.%s\n", C_JAUNE, C_RESET);
                }
                printf("-----------------------------------------------------------------------------------------\n");
                break;
            }
            case 3:
                trier_comptes(head, 1);
                printf("%sComptes tries par site.%s\n", C_VERT, C_RESET);
                afficher_comptes(head);
                break;
            case 4:
                trier_comptes(head, 2);
                printf("%sComptes tries par robustesse.%s\n", C_VERT, C_RESET);
                afficher_comptes(head);
                break;
            case 5:
                trier_comptes(head, 3);
                printf("%sComptes tries par anciennete.%s\n", C_VERT, C_RESET);
                afficher_comptes(head);
                break;
            case 0:
                printf("--- Retour au menu principal ---\n");
                break;
            default:
                printf("%sSaisie invalide.%s\n", C_ROUGE, C_RESET);
                break;
        }
    } while (choix != 0);
}

int evaluer_robustesse(const char *pwd, char *niveau, int afficher) {
    Evaluation ev;
    analyser_mot_de_passe(pwd, &ev);
    strcpy(niveau, ev.niveau);

    if (afficher) {
        printf("----------------------------------------------------------------------------\n");
        printf("Score : %s%d/100%s | Niveau : %s%s%s\n",
               C_GRAS, ev.score, C_RESET, couleur_robustesse(niveau), niveau, C_RESET);
        if (ev.score < 100) {
            printf("--- Conseils pour ameliorer le niveau de robustesse ---\n");
            if (ev.longueur < 12) printf("- Utilisez un mot de passe d'au moins 12 caracteres\n");
            if (!ev.maj) printf("- Ajoutez des lettres majuscules\n");
            if (!ev.min) printf("- Ajoutez des lettres minuscules\n");
            if (!ev.chiff) printf("- Ajoutez des chiffres\n");
            if (!ev.symb) printf("- Ajoutez des caracteres speciaux (ex: !@#$...)\n");
            if (ev.longueur < 8 || ev.repetition) printf("- Evitez les caracteres identiques consecutifs (ex: aaa)\n");
            if (ev.longueur < 8 || ev.suite) printf("- Evitez les suites logiques (ex: 123, abc)\n");
            if (ev.interdit) printf("- Evitez les mots de passe courants presents dans le dictionnaire\n");
        }
        printf("----------------------------------------------------------------------------\n");
    }
    return ev.score;
}

void generer_mot_de_passe(Compte **head) {
    char pwd[33];
    char niveau[20];
    int save = 0;

    produire_mot_de_passe_aleatoire(pwd);
    printf("\nMot de passe genere : %s%s%s\n", C_GRAS, pwd, C_RESET);
    evaluer_robustesse(pwd, niveau, 1);

    do {
        printf("Enregistrer dans un compte ? (1=OUI, 2=NON) : ");
        if (!lire_entier(&save) || (save != 1 && save != 2)) {
            printf("%sSaisie invalide.%s\n", C_ROUGE, C_RESET);
            save = 0;
        }
    } while (save == 0);

    if (save == 1) {
        char buf_site[TAILLE_TAMPON];
        char buf_id[TAILLE_TAMPON];
        lire_champ_texte("Site ou service : ", buf_site, sizeof(buf_site));
        lire_champ_texte("Identifiant : ", buf_id, sizeof(buf_id));

        Compte *nouveau = enregistrer_compte_genere(head, buf_site, buf_id, pwd);
        if (nouveau == NULL) {
            effacer_memoire(pwd, sizeof(pwd));
            printf("%sErreur d'allocation memoire.%s\n", C_ROUGE, C_RESET);
            return;
        }
        printf("%sCompte #%d enregistre avec succes !%s\n", C_VERT, nouveau->num, C_RESET);
    }

    effacer_memoire(pwd, sizeof(pwd));
}

void afficher_mot_de_passe(Compte *head) {
    if (head == NULL) {
        printf("%sAucun compte enregistre dans le coffre.%s\n", C_JAUNE, C_RESET);
        return;
    }

    int target_num;
    printf("Saisir le numero du compte : ");
    if (!lire_entier(&target_num)) {
        printf("%sSaisie invalide.%s\n", C_ROUGE, C_RESET);
        return;
    }

    Compte *curr = trouver_compte(head, target_num);
    if (curr == NULL) {
        printf("%sAucun compte trouve avec ce numero.%s\n", C_ROUGE, C_RESET);
        return;
    }

    char saisie[TAILLE_TAMPON];
    printf("Re-saisissez le mot de passe maitre pour confirmer : ");
    lire_mot_de_passe_masque(saisie, sizeof(saisie));

    if (!autoriser_consultation(curr, saisie)) {
        effacer_memoire(saisie, sizeof(saisie));
        printf("%sMot de passe maitre incorrect. Consultation refusee.%s\n", C_ROUGE, C_RESET);
        return;
    }
    effacer_memoire(saisie, sizeof(saisie));

    printf("\nSite         : %s\n", curr->site);
    printf("Identifiant  : %s\n", curr->identifiant);
    printf("Mot de passe : %s%s%s\n", C_GRAS, curr->mot_de_passe, C_RESET);
    printf("Creation     : %s | Modification : %s\n", curr->date_creation, curr->date_modification);
    printf("Robustesse   : %s%s%s\n", couleur_robustesse(curr->niveau_robustesse), curr->niveau_robustesse, C_RESET);
}

void exporter_comptes(Compte *head) {
    int total = exporter_comptes_fichier(head);
    if (total == 0) {
        printf("%sAucun compte a exporter.%s\n", C_JAUNE, C_RESET);
    } else if (total < 0) {
        printf("%sErreur : impossible de creer %s.%s\n", C_ROUGE, FICHIER_EXPORT, C_RESET);
    } else {
        printf("%sExport reussi dans %s (%d compte(s)).%s\n", C_VERT, FICHIER_EXPORT, total, C_RESET);
    }
}

void definir_mot_de_passe_maitre(unsigned char *cle_xor) {
    char mdp[TAILLE_TAMPON];
    char confirm[TAILLE_TAMPON];
    char niveau[20];

    printf("%s%s=== INITIALISATION DU COFFRE ===%s\n", C_GRAS, C_CYAN, C_RESET);
    while (1) {
        printf("Definissez votre mot de passe maitre : ");
        lire_mot_de_passe_masque(mdp, sizeof(mdp));
        if (mdp[0] == '\0') {
            printf("%sLe mot de passe maitre ne peut pas etre vide.%s\n", C_ROUGE, C_RESET);
            continue;
        }
        printf("Confirmez le mot de passe maitre : ");
        lire_mot_de_passe_masque(confirm, sizeof(confirm));
        if (strcmp(mdp, confirm) != 0) {
            printf("%sLes mots de passe ne correspondent pas. Reessayez.%s\n", C_ROUGE, C_RESET);
            effacer_memoire(mdp, sizeof(mdp));
            effacer_memoire(confirm, sizeof(confirm));
            continue;
        }
        break;
    }

    if (!initialiser_mdp_maitre(mdp, cle_xor, niveau)) {
        printf("%sErreur : impossible d'enregistrer %s.%s\n", C_ROUGE, FICHIER_MASTER, C_RESET);
        effacer_memoire(mdp, sizeof(mdp));
        effacer_memoire(confirm, sizeof(confirm));
        exit(1);
    }

    effacer_memoire(mdp, sizeof(mdp));
    effacer_memoire(confirm, sizeof(confirm));

    printf("%sMot de passe maitre enregistre (Robustesse : %s%s%s).%s\n",
           C_VERT, couleur_robustesse(niveau), niveau, C_VERT, C_RESET);
}

int verifier_mot_de_passe_maitre(unsigned char *cle_xor) {
    char saisie[TAILLE_TAMPON];
    char empreinte[TAILLE_EMPREINTE + 2];

    printf("%s%s=== AUTHENTIFICATION ===%s\n", C_GRAS, C_CYAN, C_RESET);
    if (!lire_empreinte_master(empreinte)) {
        printf("%sErreur : %s est vide ou corrompu.%s\n", C_ROUGE, FICHIER_MASTER, C_RESET);
        return 0;
    }
    for (int tentative = 1; tentative <= MAX_TENTATIVES; tentative++) {
        printf("Entrez le mot de passe maitre (%d essai(s) restant(s)) : ", MAX_TENTATIVES + 1 - tentative);
        lire_mot_de_passe_masque(saisie, sizeof(saisie));
        int ok = tenter_connexion(saisie, cle_xor, tentative);
        effacer_memoire(saisie, sizeof(saisie));
        if (ok) {
            printf("%sAcces autorise !%s\n", C_VERT, C_RESET);
            return 1;
        }
        printf("%sMot de passe incorrect.%s\n", C_ROUGE, C_RESET);
    }

    printf("%sNombre maximal de tentatives atteint. Coffre verrouille pour %d secondes.%s\n",
           C_ROUGE, DUREE_VERROUILLAGE, C_RESET);
    return 0;
}

void changer_mot_de_passe_maitre(Compte *head, unsigned char *cle_xor) {
    char ancien[TAILLE_TAMPON];
    char nouveau[TAILLE_TAMPON];
    char confirm[TAILLE_TAMPON];
    char niveau[20];

    printf("\n%s--- Changer le mot de passe maitre ---%s\n", C_CYAN, C_RESET);
    printf("Saisir l'ancien mot de passe maitre : ");
    lire_mot_de_passe_masque(ancien, sizeof(ancien));

    if (!verifier_empreinte_unique(ancien)) {
        effacer_memoire(ancien, sizeof(ancien));
        printf("%sAncien mot de passe incorrect.%s\n", C_ROUGE, C_RESET);
        enregistrer_journal("MOT_DE_PASSE_MAITRE", "Echec de verification lors du changement");
        return;
    }

    printf("Saisir le nouveau mot de passe maitre : ");
    lire_mot_de_passe_masque(nouveau, sizeof(nouveau));
    if (nouveau[0] == '\0') {
        effacer_memoire(ancien, sizeof(ancien));
        printf("%sLe nouveau mot de passe ne peut pas etre vide.%s\n", C_ROUGE, C_RESET);
        return;
    }
    printf("Confirmer le nouveau mot de passe maitre : ");
    lire_mot_de_passe_masque(confirm, sizeof(confirm));

    if (strcmp(nouveau, confirm) != 0) {
        effacer_memoire(ancien, sizeof(ancien));
        effacer_memoire(nouveau, sizeof(nouveau));
        effacer_memoire(confirm, sizeof(confirm));
        printf("%sLes mots de passe ne correspondent pas.%s\n", C_ROUGE, C_RESET);
        return;
    }

    int resultat = rotation_mdp_maitre(head, cle_xor, ancien, nouveau, niveau);
    effacer_memoire(ancien, sizeof(ancien));
    effacer_memoire(nouveau, sizeof(nouveau));
    effacer_memoire(confirm, sizeof(confirm));

    if (resultat == ROTATION_OK) {
        printf("%sMot de passe maitre modifie (Robustesse : %s%s%s) et coffre rechiffre.%s\n",
               C_VERT, couleur_robustesse(niveau), niveau, C_VERT, C_RESET);
    } else if (resultat == ROTATION_ERREUR_COFFRE) {
        printf("%sEchec du rechiffrement : ancien mot de passe maitre restaure.%s\n", C_ROUGE, C_RESET);
    } else {
        printf("%sErreur lors de la mise a jour de %s.%s\n", C_ROUGE, FICHIER_MASTER, C_RESET);
    }
}

int verifier_verrouillage(void) {
    unsigned long restant;
    if (!verifier_verrouillage_restant(&restant, 1)) {
        return 0;
    }
    printf("%sAcces temporairement verrouille. Reessayez dans %lu seconde(s).%s\n",
           C_ROUGE, restant, C_RESET);
    return 1;
}

void auditer_coffre(Compte *head) {
    if (head == NULL) {
        printf("%sAucun compte dans le coffre a auditer.%s\n", C_JAUNE, C_RESET);
        return;
    }

    SyntheseAudit s;
    int groupe = 0;
    realiser_audit(head, &s);

    printf("\n%s%s=========================================%s\n", C_GRAS, C_CYAN, C_RESET);
    printf("%s%s            AUDIT DE SECURITE            %s\n", C_GRAS, C_CYAN, C_RESET);
    printf("%s%s=========================================%s\n", C_GRAS, C_CYAN, C_RESET);

    printf("\n%s1. Comptes a mot de passe faible :%s\n", C_GRAS, C_RESET);
    Compte *curr = head;
    while (curr != NULL) {
        if (strcmp(curr->niveau_robustesse, "Faible") == 0) {
            printf("   %s- #%d | %s (%s) | Modifie le : %s%s\n",
                   C_ROUGE, curr->num, curr->site, curr->identifiant,
                   curr->date_modification, C_RESET);
        }
        curr = curr->next;
    }
    if (s.faibles == 0) {
        printf("   %sAucun mot de passe faible detecte.%s\n", C_VERT, C_RESET);
    }

    printf("\n%s2. Mots de passe dupliques :%s\n", C_GRAS, C_RESET);
    for (Compte *p = head; p != NULL; p = p->next) {
        if (est_debut_groupe(head, p)) {
            groupe++;
            printf("   %s- Groupe #%d : #%d (%s)", C_JAUNE, groupe, p->num, p->site);
            for (Compte *q = doublon_suivant(p); q != NULL; q = doublon_suivant(q)) {
                printf(", #%d (%s)", q->num, q->site);
            }
            printf("%s\n", C_RESET);
        }
    }
    if (s.groupes_doublons == 0) {
        printf("   %sAucun mot de passe duplique detecte.%s\n", C_VERT, C_RESET);
    }

    printf("\n%s3. Mots de passe non modifies depuis plus de 90 jours :%s\n", C_GRAS, C_RESET);
    curr = head;
    while (curr != NULL) {
        int jours = jours_depuis_date(curr->date_modification);
        if (jours > JOURS_ANCIENNETE) {
            printf("   %s- #%d | %s (%s) | Modifie le : %s (%d jours)%s\n",
                   C_JAUNE, curr->num, curr->site, curr->identifiant,
                   curr->date_modification, jours, C_RESET);
        }
        curr = curr->next;
    }
    if (s.anciens == 0) {
        printf("   %sTous les mots de passe ont moins de 90 jours.%s\n", C_VERT, C_RESET);
    }

    printf("\n%s4. Synthese globale :%s\n", C_GRAS, C_RESET);
    printf("   Total des comptes : %d\n", s.total);
    printf("   %sFaible    : %d%s\n", C_ROUGE, s.faibles, C_RESET);
    printf("   %sMoyen     : %d%s\n", C_JAUNE, s.moyens, C_RESET);
    printf("   %sFort      : %d%s\n", C_CYAN, s.forts, C_RESET);
    printf("   %sTres fort : %d%s\n", C_VERT, s.tres_forts, C_RESET);
    printf("=========================================\n");
}
