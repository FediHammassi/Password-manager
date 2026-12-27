#include <stdio.h>
#include "headers/project.h"
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <stdint.h> 
#include <time.h>

//Pour assurer portabilité windows-linux

#ifdef _WIN32
#include <conio.h>
#include <windows.h>
#else
#include <termios.h>
#include <unistd.h>
#endif

static int lire_empreinte_master(char *empreinte);
static int ecrire_empreinte_master(const char *empreinte);
static void activer_verrouillage(void);
static int verifier_empreinte_unique(const char *saisie);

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

void effacer_memoire(void *ptr, size_t taille) {
    volatile unsigned char *p = (volatile unsigned char *)ptr;
    if (p == NULL) {
        return;
    }
    while (taille--) {
        *p++ = 0;
    }
}

char *allouer_chaine(const char *src) {
    size_t len = strlen(src);
    char *dest = (char *)malloc(len + 1);
    if (dest == NULL) {
        return NULL;
    }
    memcpy(dest, src, len + 1);
    return dest;
}

void liberer_compte(Compte *c) {
    if (c == NULL) {
        return;
    }
    if (c->mot_de_passe != NULL) {
        effacer_memoire(c->mot_de_passe, strlen(c->mot_de_passe));
        free(c->mot_de_passe);
    }
    free(c->site);
    free(c->identifiant);
    free(c);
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

static int prochain_numero(Compte *head) {
    int max_num = 0;
    Compte *curr = head;
    while (curr != NULL) {
        if (curr->num > max_num) {
            max_num = curr->num;
        }
        curr = curr->next;
    }
    return max_num + 1;
}

static void produire_mot_de_passe_aleatoire(char *pwd) {
    int len = 0, maj = 0, min = 0, chiff = 0, symb = 0, ok = 0;
    const char *set_maj = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    const char *set_min = "abcdefghijklmnopqrstuvwxyz";
    const char *set_chiff = "0123456789";
    const char *set_symb = "!@#$%^&*()-_=+[]{}?";
    char base[128] = "";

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

    int pos = 0;
    if (maj == 1) {
        strcat(base, set_maj);
        pwd[pos++] = set_maj[rand() % (int)strlen(set_maj)];
    }
    if (min == 1) {
        strcat(base, set_min);
        pwd[pos++] = set_min[rand() % (int)strlen(set_min)];
    }
    if (chiff == 1) {
        strcat(base, set_chiff);
        pwd[pos++] = set_chiff[rand() % (int)strlen(set_chiff)];
    }
    if (symb == 1) {
        strcat(base, set_symb);
        pwd[pos++] = set_symb[rand() % (int)strlen(set_symb)];
    }

    int base_len = (int)strlen(base);
    while (pos < len) {
        pwd[pos++] = base[rand() % base_len];
    }
    pwd[len] = '\0';

    for (int i = len - 1; i > 0; i--) {
        int j = rand() % (i + 1);
        char tmp = pwd[i];
        pwd[i] = pwd[j];
        pwd[j] = tmp;
    }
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

    Compte *c = (Compte *)malloc(sizeof(Compte));
    if (c == NULL) {
        effacer_memoire(buf_mdp, sizeof(buf_mdp));
        return NULL;
    }

    c->num = num;
    c->site = allouer_chaine(buf_site);
    c->identifiant = allouer_chaine(buf_id);
    c->mot_de_passe = allouer_chaine(buf_mdp);
    c->next = NULL;

    if (c->site == NULL || c->identifiant == NULL || c->mot_de_passe == NULL) {
        effacer_memoire(buf_mdp, sizeof(buf_mdp));
        liberer_compte(c);
        return NULL;
    }

    obtenir_date_actuelle(c->date_creation);
    strcpy(c->date_modification, c->date_creation);
    evaluer_robustesse(c->mot_de_passe, c->niveau_robustesse, mode == 2 ? 1 : 0);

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

    if (*head == NULL) {
        *head = nouveau;
    } else {
        Compte *curr = *head;
        while (curr->next != NULL) {
            curr = curr->next;
        }
        curr->next = nouveau;
    }

    char details[300];
    snprintf(details, sizeof(details), "Compte #%d (%s)", nouveau->num, nouveau->site);
    enregistrer_journal("AJOUT", details);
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

    Compte *curr = head;
    while (curr != NULL) {
        if (curr->num == target_num) {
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

            char *n_site = allouer_chaine(buf_site);
            char *n_id = allouer_chaine(buf_id);
            char *n_mdp = allouer_chaine(buf_mdp);
            effacer_memoire(buf_mdp, sizeof(buf_mdp));

            if (n_site == NULL || n_id == NULL || n_mdp == NULL) {
                free(n_site);
                free(n_id);
                if (n_mdp != NULL) {
                    effacer_memoire(n_mdp, strlen(n_mdp));
                    free(n_mdp);
                }
                printf("%sErreur d'allocation memoire.%s\n", C_ROUGE, C_RESET);
                return;
            }

            free(curr->site);
            free(curr->identifiant);
            effacer_memoire(curr->mot_de_passe, strlen(curr->mot_de_passe));
            free(curr->mot_de_passe);

            curr->site = n_site;
            curr->identifiant = n_id;
            curr->mot_de_passe = n_mdp;

            obtenir_date_actuelle(curr->date_modification);
            evaluer_robustesse(curr->mot_de_passe, curr->niveau_robustesse, mode == 2 ? 1 : 0);

            char details[300];
            snprintf(details, sizeof(details), "Compte #%d (%s)", curr->num, curr->site);
            enregistrer_journal("MODIFICATION", details);
            printf("%sCompte modifie avec succes !%s\n", C_VERT, C_RESET);
            return;
        }
        curr = curr->next;
    }
    printf("%sNumero inexistant.%s\n", C_ROUGE, C_RESET);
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

    Compte *curr = *head;
    Compte *pre = NULL;
    while (curr != NULL && curr->num != n) {
        pre = curr;
        curr = curr->next;
    }
    if (curr == NULL) {
        printf("%sIl n'existe aucun compte avec ce numero.%s\n", C_ROUGE, C_RESET);
        return;
    }

    char details[300];
    snprintf(details, sizeof(details), "Compte #%d (%s)", curr->num, curr->site);

    if (pre == NULL) {
        *head = curr->next;
    } else {
        pre->next = curr->next;
    }
    liberer_compte(curr);
    enregistrer_journal("SUPPRESSION", details);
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

static int contient_insensible(const char *texte, const char *terme) {
    size_t tlen = strlen(terme);
    if (tlen == 0) {
        return 1;
    }
    for (size_t i = 0; texte[i] != '\0'; i++) {
        size_t j = 0;
        while (j < tlen && texte[i + j] != '\0' &&
               tolower((unsigned char)texte[i + j]) == tolower((unsigned char)terme[j])) {
            j++;
        }
        if (j == tlen) {
            return 1;
        }
    }
    return 0;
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


static int contient_mot_interdit(const char *pwd) {
    char pwd_min[TAILLE_TAMPON];
    size_t len = strlen(pwd);
    if (len >= sizeof(pwd_min)) {
        len = sizeof(pwd_min) - 1;
    }
    for (size_t i = 0; i < len; i++) {
        pwd_min[i] = (char)tolower((unsigned char)pwd[i]);
    }
    pwd_min[len] = '\0';

    int trouve = 0;
    FILE *f = fopen(FICHIER_DICTIONNAIRE, "r");
    if (f != NULL) {
        char mot[128];
        while (fgets(mot, sizeof(mot), f) != NULL) {
            size_t mlen = strlen(mot);
            while (mlen > 0 && (mot[mlen - 1] == '\n' || mot[mlen - 1] == '\r')) {
                mot[--mlen] = '\0';
            }
            if (mlen == 0) {
                continue;
            }
            for (size_t i = 0; i < mlen; i++) {
                mot[i] = (char)tolower((unsigned char)mot[i]);
            }
            if (strstr(pwd_min, mot) != NULL) {
                trouve = 1;
                break;
            }
        }
        fclose(f);
    } else {
        const char *interdits[] = {
            "password", "azerty", "qwerty", "12345678",
            "admin", "00000000", "motdepasse", "123456"
        };
        size_t nb = sizeof(interdits) / sizeof(interdits[0]);
        for (size_t i = 0; i < nb; i++) {
            if (strstr(pwd_min, interdits[i]) != NULL) {
                trouve = 1;
                break;
            }
        }
    }

    effacer_memoire(pwd_min, sizeof(pwd_min));
    return trouve;
}

int evaluer_robustesse(const char *pwd, char *niveau, int afficher) {
    size_t len = strlen(pwd);
    int score = 0, maj = 0, min = 0, chiff = 0, symb = 0;
    int rep = (len >= 8) ? 1 : 0;
    int seq = (len >= 8) ? 1 : 0;

    if (len >= 20) score += 40;
    else if (len >= 16) score += 30;
    else if (len >= 12) score += 20;
    else if (len >= 8) score += 10;

    for (size_t i = 0; i < len; i++) {
        if (isupper((unsigned char)pwd[i])) maj = 1;
        else if (islower((unsigned char)pwd[i])) min = 1;
        else if (isdigit((unsigned char)pwd[i])) chiff = 1;
        else symb = 1;
    }

    for (size_t i = 0; i + 2 < len; i++) {
        if (pwd[i] == pwd[i + 1] && pwd[i] == pwd[i + 2]) {
            rep = 0;
        }
        if ((pwd[i + 1] == pwd[i] + 1 && pwd[i + 2] == pwd[i] + 2) ||
            (pwd[i + 1] == pwd[i] - 1 && pwd[i + 2] == pwd[i] - 2)) {
            seq = 0;
        }
    }

    score += (maj + min + chiff + symb + rep + seq) * 10;

    int inter = contient_mot_interdit(pwd);
    if (inter) {
        score -= 50;
    }
    if (score < 0) score = 0;
    if (score > 100) score = 100;

    if (score > 80) strcpy(niveau, "Tres fort");
    else if (score > 60) strcpy(niveau, "Fort");
    else if (score > 30) strcpy(niveau, "Moyen");
    else strcpy(niveau, "Faible");

    if (afficher) {
        printf("----------------------------------------------------------------------------\n");
        printf("Score : %s%d/100%s | Niveau : %s%s%s\n",
               C_GRAS, score, C_RESET, couleur_robustesse(niveau), niveau, C_RESET);
        if (score < 100) {
            printf("--- Conseils pour ameliorer le niveau de robustesse ---\n");
            if (len < 12) printf("- Utilisez un mot de passe d'au moins 12 caracteres\n");
            if (!maj) printf("- Ajoutez des lettres majuscules\n");
            if (!min) printf("- Ajoutez des lettres minuscules\n");
            if (!chiff) printf("- Ajoutez des chiffres\n");
            if (!symb) printf("- Ajoutez des caracteres speciaux (ex: !@#$...)\n");
            if (!rep) printf("- Evitez les caracteres identiques consecutifs (ex: aaa)\n");
            if (!seq) printf("- Evitez les suites logiques (ex: 123, abc)\n");
            if (inter) printf("- Evitez les mots de passe courants presents dans le dictionnaire\n");
        }
        printf("----------------------------------------------------------------------------\n");
    }
    return score;
}


void obtenir_date_actuelle(char date_str[]) {
    time_t maintenant = time(NULL);
    struct tm *local = localtime(&maintenant);
    strftime(date_str, 11, "%d/%m/%Y", local);
}

void enregistrer_journal(const char *action, const char *details) {
    FILE *f = fopen(FICHIER_JOURNAL, "a");
    if (f == NULL) {
        return;
    }
    time_t maintenant = time(NULL);
    struct tm *local = localtime(&maintenant);
    char horodatage[24];
    strftime(horodatage, sizeof(horodatage), "%d/%m/%Y %H:%M:%S", local);
    fprintf(f, "[%s] %s : %s\n", horodatage, action, details);
    fclose(f);
}

static int jours_depuis_date(const char *date_str) {
    int j = 0, m = 0, a = 0;
    if (sscanf(date_str, "%d/%d/%d", &j, &m, &a) != 3) {
        return -1;
    }
    struct tm tm_date;
    memset(&tm_date, 0, sizeof(tm_date));
    tm_date.tm_mday = j;
    tm_date.tm_mon = m - 1;
    tm_date.tm_year = a - 1900;
    tm_date.tm_hour = 12;
    tm_date.tm_isdst = -1;

    time_t t_date = mktime(&tm_date);
    if (t_date == (time_t)-1) {
        return -1;
    }
    double diff_sec = difftime(time(NULL), t_date);
    return (int)(diff_sec / 86400.0);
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

        Compte *nouveau = (Compte *)malloc(sizeof(Compte));
        if (nouveau == NULL) {
            effacer_memoire(pwd, sizeof(pwd));
            printf("%sErreur d'allocation memoire.%s\n", C_ROUGE, C_RESET);
            return;
        }

        nouveau->num = prochain_numero(*head);
        nouveau->site = allouer_chaine(buf_site);
        nouveau->identifiant = allouer_chaine(buf_id);
        nouveau->mot_de_passe = allouer_chaine(pwd);
        nouveau->next = NULL;

        if (nouveau->site == NULL || nouveau->identifiant == NULL || nouveau->mot_de_passe == NULL) {
            effacer_memoire(pwd, sizeof(pwd));
            liberer_compte(nouveau);
            printf("%sErreur d'allocation memoire.%s\n", C_ROUGE, C_RESET);
            return;
        }

        obtenir_date_actuelle(nouveau->date_creation);
        strcpy(nouveau->date_modification, nouveau->date_creation);
        strcpy(nouveau->niveau_robustesse, niveau);

        if (*head == NULL) {
            *head = nouveau;
        } else {
            Compte *curr = *head;
            while (curr->next != NULL) {
                curr = curr->next;
            }
            curr->next = nouveau;
        }

        char details[300];
        snprintf(details, sizeof(details), "Mot de passe genere et enregistre dans compte #%d (%s)",
                 nouveau->num, nouveau->site);
        enregistrer_journal("GENERATION", details);
        printf("%sCompte #%d enregistre avec succes !%s\n", C_VERT, nouveau->num, C_RESET);
    }

    effacer_memoire(pwd, sizeof(pwd));
}

static int comparer_chaines_insensible(const char *a, const char *b) {
    while (*a != '\0' && *b != '\0') {
        int ca = tolower((unsigned char)*a);
        int cb = tolower((unsigned char)*b);
        if (ca != cb) {
            return ca - cb;
        }
        a++;
        b++;
    }
    return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}

static int rang_robustesse(const char *niveau) {
    if (strcmp(niveau, "Faible") == 0) return 1;
    if (strcmp(niveau, "Moyen") == 0) return 2;
    if (strcmp(niveau, "Fort") == 0) return 3;
    if (strcmp(niveau, "Tres fort") == 0) return 4;
    return 0;
}

static int cle_date(const char *date_str) {
    int j = 0, m = 0, a = 0;
    if (sscanf(date_str, "%d/%d/%d", &j, &m, &a) != 3) {
        return 0;
    }
    return a * 10000 + m * 100 + j;
}

static void echanger_donnees_comptes(Compte *a, Compte *b) {
    int tmp_num = a->num;
    char *tmp_site = a->site;
    char *tmp_id = a->identifiant;
    char *tmp_mdp = a->mot_de_passe;
    char tmp_crea[11];
    char tmp_mod[11];
    char tmp_niv[20];

    strcpy(tmp_crea, a->date_creation);
    strcpy(tmp_mod, a->date_modification);
    strcpy(tmp_niv, a->niveau_robustesse);

    a->num = b->num;
    a->site = b->site;
    a->identifiant = b->identifiant;
    a->mot_de_passe = b->mot_de_passe;
    strcpy(a->date_creation, b->date_creation);
    strcpy(a->date_modification, b->date_modification);
    strcpy(a->niveau_robustesse, b->niveau_robustesse);

    b->num = tmp_num;
    b->site = tmp_site;
    b->identifiant = tmp_id;
    b->mot_de_passe = tmp_mdp;
    strcpy(b->date_creation, tmp_crea);
    strcpy(b->date_modification, tmp_mod);
    strcpy(b->niveau_robustesse, tmp_niv);
}

void trier_comptes(Compte *head, int critere) {
    if (head == NULL || head->next == NULL) {
        return;
    }
    int echange;
    do {
        echange = 0;
        Compte *curr = head;
        while (curr->next != NULL) {
            int permuter = 0;
            if (critere == 1) {
                if (comparer_chaines_insensible(curr->site, curr->next->site) > 0) {
                    permuter = 1;
                }
            } else if (critere == 2) {
                if (rang_robustesse(curr->niveau_robustesse) >
                    rang_robustesse(curr->next->niveau_robustesse)) {
                    permuter = 1;
                }
            } else if (critere == 3) {
                if (cle_date(curr->date_modification) > cle_date(curr->next->date_modification)) {
                    permuter = 1;
                }
            }
            if (permuter) {
                echanger_donnees_comptes(curr, curr->next);
                echange = 1;
            }
            curr = curr->next;
        }
    } while (echange);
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

    Compte *curr = head;
    while (curr != NULL && curr->num != target_num) {
        curr = curr->next;
    }
    if (curr == NULL) {
        printf("%sAucun compte trouve avec ce numero.%s\n", C_ROUGE, C_RESET);
        return;
    }

    char saisie[TAILLE_TAMPON];
    printf("Re-saisissez le mot de passe maitre pour confirmer : ");
    lire_mot_de_passe_masque(saisie, sizeof(saisie));

    if (!verifier_empreinte_unique(saisie)) {
        effacer_memoire(saisie, sizeof(saisie));
        printf("%sMot de passe maitre incorrect. Consultation refusee.%s\n", C_ROUGE, C_RESET);
        enregistrer_journal("CONSULTATION", "Refusee (mot de passe maitre incorrect)");
        return;
    }
    effacer_memoire(saisie, sizeof(saisie));

    char details[300];
    snprintf(details, sizeof(details), "Mot de passe consulte pour compte #%d (%s)", curr->num, curr->site);
    enregistrer_journal("CONSULTATION", details);

    printf("\nSite         : %s\n", curr->site);
    printf("Identifiant  : %s\n", curr->identifiant);
    printf("Mot de passe : %s%s%s\n", C_GRAS, curr->mot_de_passe, C_RESET);
    printf("Creation     : %s | Modification : %s\n", curr->date_creation, curr->date_modification);
    printf("Robustesse   : %s%s%s\n", couleur_robustesse(curr->niveau_robustesse), curr->niveau_robustesse, C_RESET);
}

void exporter_comptes(Compte *head) {
    if (head == NULL) {
        printf("%sAucun compte a exporter.%s\n", C_JAUNE, C_RESET);
        return;
    }
    FILE *f = fopen(FICHIER_EXPORT, "w");
    if (f == NULL) {
        printf("%sErreur : impossible de creer %s.%s\n", C_ROUGE, FICHIER_EXPORT, C_RESET);
        return;
    }
    time_t maintenant = time(NULL);
    struct tm *local = localtime(&maintenant);
    char horodatage[24];
    strftime(horodatage, sizeof(horodatage), "%d/%m/%Y %H:%M:%S", local);

    fprintf(f, "==========================================================================================\n");
    fprintf(f, "  EXPORT DES COMPTES (SANS MOTS DE PASSE) - %s\n", horodatage);
    fprintf(f, "==========================================================================================\n");
    fprintf(f, "%-4s | %-22s | %-22s | %-10s | %-10s | %-10s\n",
            "Num", "Site", "Identifiant", "Creation", "Modifie le", "Robustesse");
    fprintf(f, "------------------------------------------------------------------------------------------\n");
    Compte *curr = head;
    int total = 0;
    while (curr != NULL) {
        fprintf(f, "%-4d | %-22.22s | %-22.22s | %-10s | %-10s | %-10s\n",
                curr->num,
                curr->site,
                curr->identifiant,
                curr->date_creation,
                curr->date_modification,
                curr->niveau_robustesse);
        total++;
        curr = curr->next;
    }
    fprintf(f, "------------------------------------------------------------------------------------------\n");
    fprintf(f, "Total : %d compte(s)\n", total);
    fclose(f);

    enregistrer_journal("EXPORT", "Comptes exportes vers export_comptes.txt");
    printf("%sExport reussi dans %s (%d compte(s)).%s\n", C_VERT, FICHIER_EXPORT, total, C_RESET);
}


void chiffrer_cesar(char pwd[], int dec) {
    for (size_t i = 0; pwd[i] != '\0'; i++) {
        if (pwd[i] >= 33 && pwd[i] <= 126) {
            pwd[i] = (char)(33 + (pwd[i] - 33 + dec) % 94);
        }
    }
}

void dechiffrer_cesar(char pwd[], int dec) {
    for (size_t i = 0; pwd[i] != '\0'; i++) {
        if (pwd[i] >= 33 && pwd[i] <= 126) {
            pwd[i] = (char)(33 + (pwd[i] - 33 - (dec % 94) + 94) % 94);
        }
    }
}

void hacher_mot_de_passe(const char *mdp, char *empreinte_hex) {
    uint32_t h1 = 5381U;
    uint32_t h2 = 2166136261U;
    const char *sel = "ENIT_2026#";
    for (size_t i = 0; sel[i] != '\0'; i++) {
        uint32_t c = (unsigned char)sel[i];
        h1 = ((h1 << 5) + h1) ^ c;
        h2 = (h2 ^ c) * 16777619U;
    }
    for (size_t i = 0; mdp[i] != '\0'; i++) {
        uint32_t c = (unsigned char)mdp[i];
        h1 = ((h1 << 5) + h1) ^ c;
        h2 = (h2 ^ c) * 16777619U;
    }
    snprintf(empreinte_hex, TAILLE_EMPREINTE, "%08x%08x", (unsigned int)h1, (unsigned int)h2);
}

void deriver_cle(const char *mdp_maitre, unsigned char *cle, size_t taille_cle) {
    size_t len = strlen(mdp_maitre);
    uint32_t etat = 2166136261U;
    for (size_t i = 0; i < len; i++) {
        etat = (etat ^ (unsigned char)mdp_maitre[i]) * 16777619U;
    }
    for (size_t i = 0; i < taille_cle; i++) {
        unsigned char c = (len > 0) ? (unsigned char)mdp_maitre[i % len] : 0x5AU;
        etat = ((etat << 5) + etat) ^ (uint32_t)(c + (unsigned char)i);
        cle[i] = (unsigned char)((etat & 0xFFU) ^ c);
        if (cle[i] == 0) {
            cle[i] = (unsigned char)(0xA5U ^ (unsigned char)i);
        }
    }
}

void definir_mot_de_passe_maitre(unsigned char *cle_xor) {
    char mdp[TAILLE_TAMPON];
    char confirm[TAILLE_TAMPON];
    char niveau[20];
    char empreinte[TAILLE_EMPREINTE];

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

    evaluer_robustesse(mdp, niveau, 0);
    hacher_mot_de_passe(mdp, empreinte);
    if (!ecrire_empreinte_master(empreinte)) {
        printf("%sErreur : impossible d'enregistrer %s.%s\n", C_ROUGE, FICHIER_MASTER, C_RESET);
        effacer_memoire(mdp, sizeof(mdp));
        effacer_memoire(confirm, sizeof(confirm));
        exit(1);
    }

    deriver_cle(mdp, cle_xor, TAILLE_CLE);
    effacer_memoire(mdp, sizeof(mdp));
    effacer_memoire(confirm, sizeof(confirm));

    printf("%sMot de passe maitre enregistre (Robustesse : %s%s%s).%s\n",
           C_VERT, couleur_robustesse(niveau), niveau, C_VERT, C_RESET);
    enregistrer_journal("INIT", "Mot de passe maitre defini");
}


int verifier_mot_de_passe_maitre(unsigned char *cle_xor) {
    char saisie[TAILLE_TAMPON];
    int essais = 3;

    printf("%s%s=== AUTHENTIFICATION ===%s\n", C_GRAS, C_CYAN, C_RESET);
    char test_emp[TAILLE_EMPREINTE + 2];
    if (!lire_empreinte_master(test_emp)) {
        printf("%sErreur : %s est vide ou corrompu.%s\n", C_ROUGE, FICHIER_MASTER, C_RESET);
        return 0;
    }
    while (essais > 0) {
        printf("Entrez le mot de passe maitre (%d essai(s) restant(s)) : ", essais);
        lire_mot_de_passe_masque(saisie, sizeof(saisie));

        if (verifier_empreinte_unique(saisie)) {
            deriver_cle(saisie, cle_xor, TAILLE_CLE);
            effacer_memoire(saisie, sizeof(saisie));
            printf("%sAcces autorise !%s\n", C_VERT, C_RESET);
            enregistrer_journal("CONNEXION", "Reussie");
            return 1;
        }

        effacer_memoire(saisie, sizeof(saisie));
        int num_tentative = 4 - essais;
        char details[64];
        snprintf(details, sizeof(details), "Echec (tentative %d/3)", num_tentative);
        enregistrer_journal("CONNEXION", details);
        essais--;
        printf("%sMot de passe incorrect.%s\n", C_ROUGE, C_RESET);
    }

    activer_verrouillage();
    printf("%sNombre maximal de tentatives atteint. Coffre verrouille pour %d secondes.%s\n",
           C_ROUGE, DUREE_VERROUILLAGE, C_RESET);
    return 0;
}

void changer_mot_de_passe_maitre(Compte *head, unsigned char *cle_xor) {
    char ancien[TAILLE_TAMPON];
    char nouveau[TAILLE_TAMPON];
    char confirm[TAILLE_TAMPON];
    char empreinte[TAILLE_EMPREINTE];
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
    effacer_memoire(ancien, sizeof(ancien));

    printf("Saisir le nouveau mot de passe maitre : ");
    lire_mot_de_passe_masque(nouveau, sizeof(nouveau));
    if (nouveau[0] == '\0') {
        printf("%sLe nouveau mot de passe ne peut pas etre vide.%s\n", C_ROUGE, C_RESET);
        return;
    }
    printf("Confirmer le nouveau mot de passe maitre : ");
    lire_mot_de_passe_masque(confirm, sizeof(confirm));

    if (strcmp(nouveau, confirm) != 0) {
        effacer_memoire(nouveau, sizeof(nouveau));
        effacer_memoire(confirm, sizeof(confirm));
        printf("%sLes mots de passe ne correspondent pas.%s\n", C_ROUGE, C_RESET);
        return;
    }

    char ancienne_emp[TAILLE_EMPREINTE + 2];
    unsigned char ancienne_cle[TAILLE_CLE];
    lire_empreinte_master(ancienne_emp);
    memcpy(ancienne_cle, cle_xor, TAILLE_CLE);

    evaluer_robustesse(nouveau, niveau, 0);
    hacher_mot_de_passe(nouveau, empreinte);
    if (!ecrire_empreinte_master(empreinte)) {
        effacer_memoire(ancienne_cle, sizeof(ancienne_cle));
        effacer_memoire(nouveau, sizeof(nouveau));
        effacer_memoire(confirm, sizeof(confirm));
        printf("%sErreur lors de la mise a jour de %s.%s\n", C_ROUGE, FICHIER_MASTER, C_RESET);
        return;
    }

    effacer_memoire(cle_xor, TAILLE_CLE);
    deriver_cle(nouveau, cle_xor, TAILLE_CLE);
    effacer_memoire(nouveau, sizeof(nouveau));
    effacer_memoire(confirm, sizeof(confirm));

    if (sauvegarder_donnees(head, cle_xor)) {
        effacer_memoire(ancienne_cle, sizeof(ancienne_cle));
        enregistrer_journal("MOT_DE_PASSE_MAITRE", "Modification et rechiffrement complet du coffre");
        printf("%sMot de passe maitre modifie (Robustesse : %s%s%s) et coffre rechiffre.%s\n",
               C_VERT, couleur_robustesse(niveau), niveau, C_VERT, C_RESET);
    } else {
        ecrire_empreinte_master(ancienne_emp);
        memcpy(cle_xor, ancienne_cle, TAILLE_CLE);
        effacer_memoire(ancienne_cle, sizeof(ancienne_cle));
        printf("%sEchec du rechiffrement : ancien mot de passe maitre restaure.%s\n", C_ROUGE, C_RESET);
    }
}

void vider_coffre(Compte **head) {
    Compte *curr = *head;
    while (curr != NULL) {
        Compte *next = curr->next;
        liberer_compte(curr);
        curr = next;
    }
    *head = NULL;
}

void chiffrer_xor(const unsigned char *entree, unsigned char *sortie, size_t len,
                  const unsigned char *cle, size_t taille_cle) {
    if (taille_cle == 0) {
        return;
    }
    for (size_t i = 0; i < len; i++) {
        sortie[i] = entree[i] ^ cle[i % taille_cle];
    }
}

void dechiffrer_xor(const unsigned char *entree, unsigned char *sortie, size_t len,
                    const unsigned char *cle, size_t taille_cle) {
    chiffrer_xor(entree, sortie, len, cle, taille_cle);
}

void octets_vers_hex(const unsigned char *octets, size_t len, char *hex) {
    const char *digits = "0123456789abcdef";
    for (size_t i = 0; i < len; i++) {
        hex[i * 2] = digits[(octets[i] >> 4) & 0x0F];
        hex[i * 2 + 1] = digits[octets[i] & 0x0F];
    }
    hex[len * 2] = '\0';
}

static int valeur_hex(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

int hex_vers_octets(const char *hex, unsigned char *octets, size_t max_len) {
    size_t len = strlen(hex);
    if (len % 2 != 0 || len / 2 > max_len) {
        return -1;
    }
    size_t nb = len / 2;
    for (size_t i = 0; i < nb; i++) {
        int hi = valeur_hex(hex[i * 2]);
        int lo = valeur_hex(hex[i * 2 + 1]);
        if (hi < 0 || lo < 0) {
            return -1;
        }
        octets[i] = (unsigned char)((hi << 4) | lo);
    }
    return (int)nb;
}

static int lire_empreinte_master(char *empreinte) {
    FILE *f = fopen(FICHIER_MASTER, "r");
    if (f == NULL) {
        return 0;
    }
    if (fgets(empreinte, TAILLE_EMPREINTE + 2, f) == NULL) {
        fclose(f);
        return 0;
    }
    fclose(f);
    size_t len = strlen(empreinte);
    while (len > 0 && (empreinte[len - 1] == '\n' || empreinte[len - 1] == '\r')) {
        empreinte[--len] = '\0';
    }
    return len == (TAILLE_EMPREINTE - 1);
}

static int ecrire_empreinte_master(const char *empreinte) {
    FILE *f = fopen(FICHIER_MASTER, "w");
    if (f == NULL) {
        return 0;
    }
    fprintf(f, "%s\n", empreinte);
    fclose(f);
    return 1;
}

int fichier_master_existe(void) {
    FILE *f = fopen(FICHIER_MASTER, "r");
    if (f == NULL) {
        return 0;
    }
    fclose(f);
    return 1;
}

int verifier_verrouillage(void) {
    FILE *f = fopen(FICHIER_VERROU, "r");
    if (f == NULL) {
        return 0;
    }
    unsigned long fin = 0;
    int lu = fscanf(f, "%lu", &fin);
    fclose(f);
    if (lu != 1) {
        remove(FICHIER_VERROU);
        return 0;
    }
    time_t maintenant = time(NULL);
    if ((unsigned long)maintenant < fin) {
        unsigned long restant = fin - (unsigned long)maintenant;
        printf("%sAcces temporairement verrouille. Reessayez dans %lu seconde(s).%s\n",
               C_ROUGE, restant, C_RESET);
        enregistrer_journal("VERROUILLAGE", "Tentative d'acces bloquee pendant la periode de verrouillage");
        return 1;
    }
    remove(FICHIER_VERROU);
    return 0;
}

static void activer_verrouillage(void) {
    FILE *f = fopen(FICHIER_VERROU, "w");
    if (f == NULL) {
        return;
    }
    unsigned long fin = (unsigned long)time(NULL) + (unsigned long)DUREE_VERROUILLAGE;
    fprintf(f, "%lu\n", fin);
    fclose(f);
    char details[128];
    snprintf(details, sizeof(details), "Coffre verrouille pour %d secondes apres 3 echecs", DUREE_VERROUILLAGE);
    enregistrer_journal("VERROUILLAGE", details);
}

static int verifier_empreinte_unique(const char *saisie) {
    char attendu[TAILLE_EMPREINTE + 2];
    char calcule[TAILLE_EMPREINTE];
    if (!lire_empreinte_master(attendu)) {
        return 0;
    }
    hacher_mot_de_passe(saisie, calcule);
    int ok = (strcmp(attendu, calcule) == 0);
    effacer_memoire(calcule, sizeof(calcule));
    return ok;
}

void auditer_coffre(Compte *head) {
    if (head == NULL) {
        printf("%sAucun compte dans le coffre a auditer.%s\n", C_JAUNE, C_RESET);
        return;
    }

    int total = 0, nb_faible = 0, nb_moyen = 0, nb_fort = 0, nb_tres_fort = 0;
    int nb_anciens = 0, nb_groupes_doublons = 0;

    printf("\n%s%s=========================================%s\n", C_GRAS, C_CYAN, C_RESET);
    printf("%s%s            AUDIT DE SECURITE            %s\n", C_GRAS, C_CYAN, C_RESET);
    printf("%s%s=========================================%s\n", C_GRAS, C_CYAN, C_RESET);

    printf("\n%s1. Comptes a mot de passe faible :%s\n", C_GRAS, C_RESET);
    Compte *curr = head;
    while (curr != NULL) {
        total++;
        if (strcmp(curr->niveau_robustesse, "Faible") == 0) {
            nb_faible++;
            printf("   %s- #%d | %s (%s) | Modifie le : %s%s\n",
                   C_ROUGE, curr->num, curr->site, curr->identifiant,
                   curr->date_modification, C_RESET);
        } else if (strcmp(curr->niveau_robustesse, "Moyen") == 0) {
            nb_moyen++;
        } else if (strcmp(curr->niveau_robustesse, "Fort") == 0) {
            nb_fort++;
        } else {
            nb_tres_fort++;
        }
        curr = curr->next;
    }
    if (nb_faible == 0) {
        printf("   %sAucun mot de passe faible detecte.%s\n", C_VERT, C_RESET);
    }

    printf("\n%s2. Mots de passe dupliques :%s\n", C_GRAS, C_RESET);
    for (Compte *p = head; p != NULL; p = p->next) {
        int deja_traite = 0;
        for (Compte *prev = head; prev != p; prev = prev->next) {
            if (strcmp(prev->mot_de_passe, p->mot_de_passe) == 0) {
                deja_traite = 1;
                break;
            }
        }
        if (deja_traite) {
            continue;
        }
        int doublon = 0;
        for (Compte *q = p->next; q != NULL; q = q->next) {
            if (strcmp(q->mot_de_passe, p->mot_de_passe) == 0) {
                doublon = 1;
                break;
            }
        }
        if (doublon) {
            nb_groupes_doublons++;
            printf("   %s- Groupe #%d : #%d (%s)", C_JAUNE, nb_groupes_doublons, p->num, p->site);
            for (Compte *q = p->next; q != NULL; q = q->next) {
                if (strcmp(q->mot_de_passe, p->mot_de_passe) == 0) {
                    printf(", #%d (%s)", q->num, q->site);
                }
            }
            printf("%s\n", C_RESET);
        }
    }
    if (nb_groupes_doublons == 0) {
        printf("   %sAucun mot de passe duplique detecte.%s\n", C_VERT, C_RESET);
    }

    printf("\n%s3. Mots de passe non modifies depuis plus de 90 jours :%s\n", C_GRAS, C_RESET);
    curr = head;
    while (curr != NULL) {
        int jours = jours_depuis_date(curr->date_modification);
        if (jours > 90) {
            nb_anciens++;
            printf("   %s- #%d | %s (%s) | Modifie le : %s (%d jours)%s\n",
                   C_JAUNE, curr->num, curr->site, curr->identifiant,
                   curr->date_modification, jours, C_RESET);
        }
        curr = curr->next;
    }
    if (nb_anciens == 0) {
        printf("   %sTous les mots de passe ont moins de 90 jours.%s\n", C_VERT, C_RESET);
    }

    printf("\n%s4. Synthese globale :%s\n", C_GRAS, C_RESET);
    printf("   Total des comptes : %d\n", total);
    printf("   %sFaible    : %d%s\n", C_ROUGE, nb_faible, C_RESET);
    printf("   %sMoyen     : %d%s\n", C_JAUNE, nb_moyen, C_RESET);
    printf("   %sFort      : %d%s\n", C_CYAN, nb_fort, C_RESET);
    printf("   %sTres fort : %d%s\n", C_VERT, nb_tres_fort, C_RESET);
    printf("=========================================\n");

    char details[128];
    snprintf(details, sizeof(details), "Audit effectue (%d compte(s), %d faible(s), %d groupe(s) doublons, %d ancien(s))",
             total, nb_faible, nb_groupes_doublons, nb_anciens);
    enregistrer_journal("AUDIT", details);
}

int sauvegarder_donnees(Compte *head, const unsigned char *cle_xor) {
    FILE *f = fopen(FICHIER_COFFRE, "w");
    if (f == NULL) {
        printf("%sErreur : impossible d'ouvrir %s en ecriture.%s\n", C_ROUGE, FICHIER_COFFRE, C_RESET);
        return 0;
    }

    Compte *curr = head;
    while (curr != NULL) {
        size_t len = strlen(curr->mot_de_passe);
        unsigned char *chiffre = (unsigned char *)malloc(len > 0 ? len : 1);
        char *hex = (char *)malloc(len * 2 + 1);
        if (chiffre == NULL || hex == NULL) {
            free(chiffre);
            free(hex);
            fclose(f);
            printf("%sErreur d'allocation memoire lors de la sauvegarde.%s\n", C_ROUGE, C_RESET);
            return 0;
        }

        chiffrer_xor((const unsigned char *)curr->mot_de_passe, chiffre, len, cle_xor, TAILLE_CLE);
        octets_vers_hex(chiffre, len, hex);

        fprintf(f, "%d|%s|%s|%s|%s|%s|%s\n",
                curr->num,
                curr->site,
                curr->identifiant,
                hex,
                curr->date_creation,
                curr->date_modification,
                curr->niveau_robustesse);

        effacer_memoire(chiffre, len);
        free(chiffre);
        free(hex);
        curr = curr->next;
    }

    fclose(f);
    return 1;
}

int charger_donnees(Compte **head, const unsigned char *cle_xor) {
    FILE *f = fopen(FICHIER_COFFRE, "r");
    if (f == NULL) {
        return 1;
    }

    char ligne[2048];
    Compte *tail = NULL;

    while (fgets(ligne, sizeof(ligne), f) != NULL) {
        size_t llen = strlen(ligne);
        while (llen > 0 && (ligne[llen - 1] == '\n' || ligne[llen - 1] == '\r')) {
            ligne[--llen] = '\0';
        }
        if (llen == 0) {
            continue;
        }

        char *p1 = strchr(ligne, '|');
        if (p1 == NULL) continue;
        *p1 = '\0';
        char *p2 = strchr(p1 + 1, '|');
        if (p2 == NULL) continue;
        *p2 = '\0';
        char *p3 = strchr(p2 + 1, '|');
        if (p3 == NULL) continue;
        *p3 = '\0';
        char *p4 = strchr(p3 + 1, '|');
        if (p4 == NULL) continue;
        *p4 = '\0';
        char *p5 = strchr(p4 + 1, '|');
        if (p5 == NULL) continue;
        *p5 = '\0';
        char *p6 = strchr(p5 + 1, '|');
        if (p6 == NULL) continue;
        *p6 = '\0';

        const char *f_num = ligne;
        const char *f_site = p1 + 1;
        const char *f_id = p2 + 1;
        const char *f_hex = p3 + 1;
        const char *f_crea = p4 + 1;
        const char *f_mod = p5 + 1;
        const char *f_niv = p6 + 1;

        size_t hex_len = strlen(f_hex);
        if (hex_len == 0 || hex_len % 2 != 0) {
            continue;
        }
        size_t octets_len = hex_len / 2;

        unsigned char *chiffre = (unsigned char *)malloc(octets_len);
        char *clair = (char *)malloc(octets_len + 1);
        Compte *nouveau = (Compte *)malloc(sizeof(Compte));
        if (chiffre == NULL || clair == NULL || nouveau == NULL) {
            free(chiffre);
            free(clair);
            free(nouveau);
            fclose(f);
            return 0;
        }

        if (hex_vers_octets(f_hex, chiffre, octets_len) < 0) {
            free(chiffre);
            free(clair);
            free(nouveau);
            continue;
        }

        dechiffrer_xor(chiffre, (unsigned char *)clair, octets_len, cle_xor, TAILLE_CLE);
        clair[octets_len] = '\0';
        effacer_memoire(chiffre, octets_len);
        free(chiffre);

        nouveau->num = atoi(f_num);
        nouveau->site = allouer_chaine(f_site);
        nouveau->identifiant = allouer_chaine(f_id);
        nouveau->mot_de_passe = clair;
        snprintf(nouveau->date_creation, sizeof(nouveau->date_creation), "%.10s", f_crea);
        snprintf(nouveau->date_modification, sizeof(nouveau->date_modification), "%.10s", f_mod);
        snprintf(nouveau->niveau_robustesse, sizeof(nouveau->niveau_robustesse), "%.19s", f_niv);
        nouveau->next = NULL;

        if (nouveau->site == NULL || nouveau->identifiant == NULL) {
            liberer_compte(nouveau);
            fclose(f);
            return 0;
        }

        if (*head == NULL) {
            *head = nouveau;
            tail = nouveau;
        } else {
            tail->next = nouveau;
            tail = nouveau;
        }
    }

    fclose(f);
    return 1;
}
