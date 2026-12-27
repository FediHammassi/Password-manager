#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdint.h>
#include <time.h>

#include "headers/backend.h"

#ifdef _WIN32
#include <windows.h>
#endif

#define SUFFIXE_TMP ".tmp"

// Ecriture sure : on ecrit dans un fichier temporaire, puis on remplace l'original
// seulement si tout a reussi. En cas d'echec, l'ancien fichier reste intact.

static int remplacer_fichier(const char *source, const char *destination) {
#ifdef _WIN32
    return MoveFileExA(source, destination, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    return rename(source, destination) == 0;
#endif
}

static int terminer_ecriture(FILE *f, const char *temporaire, const char *destination) {
    int ok = !ferror(f);
    if (fclose(f) != 0) {
        ok = 0;
    }
    if (ok && remplacer_fichier(temporaire, destination)) {
        return 1;
    }
    remove(temporaire);
    return 0;
}

// Memoire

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

void vider_coffre(Compte **head) {
    Compte *curr = *head;
    while (curr != NULL) {
        Compte *next = curr->next;
        liberer_compte(curr);
        curr = next;
    }
    *head = NULL;
}

// Date et journal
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

int jours_depuis_date(const char *date_str) {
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

// Robustesse et generation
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

void analyser_mot_de_passe(const char *pwd, Evaluation *ev) {
    size_t len = strlen(pwd);
    int score = 0;

    memset(ev, 0, sizeof(*ev));
    ev->longueur = len;

    if (len >= 20) score += 40;
    else if (len >= 16) score += 30;
    else if (len >= 12) score += 20;
    else if (len >= 8) score += 10;

    for (size_t i = 0; i < len; i++) {
        if (isupper((unsigned char)pwd[i])) ev->maj = 1;
        else if (islower((unsigned char)pwd[i])) ev->min = 1;
        else if (isdigit((unsigned char)pwd[i])) ev->chiff = 1;
        else ev->symb = 1;
    }

    for (size_t i = 0; i + 2 < len; i++) {
        if (pwd[i] == pwd[i + 1] && pwd[i] == pwd[i + 2]) {
            ev->repetition = 1;
        }
        if ((pwd[i + 1] == pwd[i] + 1 && pwd[i + 2] == pwd[i] + 2) ||
            (pwd[i + 1] == pwd[i] - 1 && pwd[i + 2] == pwd[i] - 2)) {
            ev->suite = 1;
        }
    }

    score += (ev->maj + ev->min + ev->chiff + ev->symb) * 10;
    if (len >= 8) {
        score += (!ev->repetition + !ev->suite) * 10;
    }

    ev->interdit = contient_mot_interdit(pwd);
    if (ev->interdit) {
        score -= 50;
    }
    if (score < 0) score = 0;
    if (score > 100) score = 100;
    ev->score = score;

    if (score > 80) strcpy(ev->niveau, "Tres fort");
    else if (score > 60) strcpy(ev->niveau, "Fort");
    else if (score > 30) strcpy(ev->niveau, "Moyen");
    else strcpy(ev->niveau, "Faible");
}

int generer_mdp_aleatoire_brut(char *pwd, int len, int maj, int min, int chiff, int symb) {
    const char *set_maj = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    const char *set_min = "abcdefghijklmnopqrstuvwxyz";
    const char *set_chiff = "0123456789";
    const char *set_symb = "!@#$%^&*()-_=+[]{}?";
    char base[128] = "";
    int pos = 0;

    if (len < LONGUEUR_MIN || len > LONGUEUR_MAX || (!maj && !min && !chiff && !symb)) {
        pwd[0] = '\0';
        return 0;
    }

    if (maj) {
        strcat(base, set_maj);
        pwd[pos++] = set_maj[rand() % (int)strlen(set_maj)];
    }
    if (min) {
        strcat(base, set_min);
        pwd[pos++] = set_min[rand() % (int)strlen(set_min)];
    }
    if (chiff) {
        strcat(base, set_chiff);
        pwd[pos++] = set_chiff[rand() % (int)strlen(set_chiff)];
    }
    if (symb) {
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
    return 1;
}

// Comptes (liste chainee)
int prochain_numero(Compte *head) {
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

Compte *trouver_compte(Compte *head, int num) {
    Compte *curr = head;
    while (curr != NULL && curr->num != num) {
        curr = curr->next;
    }
    return curr;
}

Compte *creer_compte_donnees(int num, const char *site, const char *id, const char *mdp) {
    Evaluation ev;
    Compte *c = (Compte *)malloc(sizeof(Compte));
    if (c == NULL) {
        return NULL;
    }

    c->num = num;
    c->site = allouer_chaine(site);
    c->identifiant = allouer_chaine(id);
    c->mot_de_passe = allouer_chaine(mdp);
    c->next = NULL;

    if (c->site == NULL || c->identifiant == NULL || c->mot_de_passe == NULL) {
        liberer_compte(c);
        return NULL;
    }

    obtenir_date_actuelle(c->date_creation);
    strcpy(c->date_modification, c->date_creation);
    analyser_mot_de_passe(mdp, &ev);
    strcpy(c->niveau_robustesse, ev.niveau);
    return c;
}

static void chainer_compte(Compte **head, Compte *nouveau) {
    if (*head == NULL) {
        *head = nouveau;
        return;
    }
    Compte *curr = *head;
    while (curr->next != NULL) {
        curr = curr->next;
    }
    curr->next = nouveau;
}

void inserer_compte(Compte **head, Compte *nouveau) {
    char details[300];
    chainer_compte(head, nouveau);
    snprintf(details, sizeof(details), "Compte #%d (%s)", nouveau->num, nouveau->site);
    enregistrer_journal("AJOUT", details);
}

Compte *ajouter_compte_donnees(Compte **head, const char *site, const char *id, const char *mdp) {
    Compte *nouveau = creer_compte_donnees(prochain_numero(*head), site, id, mdp);
    if (nouveau != NULL) {
        inserer_compte(head, nouveau);
    }
    return nouveau;
}

Compte *enregistrer_compte_genere(Compte **head, const char *site, const char *id, const char *mdp) {
    char details[300];
    Compte *nouveau = creer_compte_donnees(prochain_numero(*head), site, id, mdp);
    if (nouveau == NULL) {
        return NULL;
    }
    chainer_compte(head, nouveau);
    snprintf(details, sizeof(details), "Mot de passe genere et enregistre dans compte #%d (%s)",
             nouveau->num, nouveau->site);
    enregistrer_journal("GENERATION", details);
    return nouveau;
}

// Retourne 1 si modifie, 0 si erreur memoire (compte inchange), -1 si numero inexistant
int modifier_compte_donnees(Compte *head, int num, const char *site, const char *id, const char *mdp) {
    Evaluation ev;
    char details[300];
    Compte *c = trouver_compte(head, num);
    if (c == NULL) {
        return -1;
    }

    char *n_site = allouer_chaine(site);
    char *n_id = allouer_chaine(id);
    char *n_mdp = allouer_chaine(mdp);
    if (n_site == NULL || n_id == NULL || n_mdp == NULL) {
        free(n_site);
        free(n_id);
        if (n_mdp != NULL) {
            effacer_memoire(n_mdp, strlen(n_mdp));
            free(n_mdp);
        }
        return 0;
    }

    free(c->site);
    free(c->identifiant);
    effacer_memoire(c->mot_de_passe, strlen(c->mot_de_passe));
    free(c->mot_de_passe);

    c->site = n_site;
    c->identifiant = n_id;
    c->mot_de_passe = n_mdp;

    obtenir_date_actuelle(c->date_modification);
    analyser_mot_de_passe(c->mot_de_passe, &ev);
    strcpy(c->niveau_robustesse, ev.niveau);

    snprintf(details, sizeof(details), "Compte #%d (%s)", c->num, c->site);
    enregistrer_journal("MODIFICATION", details);
    return 1;
}

int supprimer_compte_par_num(Compte **head, int num) {
    char details[300];
    Compte *curr = *head;
    Compte *pre = NULL;
    while (curr != NULL && curr->num != num) {
        pre = curr;
        curr = curr->next;
    }
    if (curr == NULL) {
        return 0;
    }

    snprintf(details, sizeof(details), "Compte #%d (%s)", curr->num, curr->site);
    if (pre == NULL) {
        *head = curr->next;
    } else {
        pre->next = curr->next;
    }
    liberer_compte(curr);
    enregistrer_journal("SUPPRESSION", details);
    return 1;
}

int contient_insensible(const char *texte, const char *terme) {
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

// Crypto pedagogique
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

// Authentification et verrouillage
int lire_empreinte_master(char *empreinte) {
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
    FILE *f = fopen(FICHIER_MASTER SUFFIXE_TMP, "w");
    if (f == NULL) {
        return 0;
    }
    fprintf(f, "%s\n", empreinte);
    return terminer_ecriture(f, FICHIER_MASTER SUFFIXE_TMP, FICHIER_MASTER);
}

int fichier_master_existe(void) {
    FILE *f = fopen(FICHIER_MASTER, "r");
    if (f == NULL) {
        return 0;
    }
    fclose(f);
    return 1;
}

int verifier_empreinte_unique(const char *saisie) {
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

int verifier_verrouillage_restant(unsigned long *secondes_restantes, int log_tentative) {
    *secondes_restantes = 0;
    FILE *f = fopen(FICHIER_VERROU, "r");
    if (f == NULL) {
        return 0;
    }
    unsigned long fin = 0;
    int lu = fscanf(f, "%lu", &fin);
    fclose(f);
    unsigned long maintenant = (unsigned long)time(NULL);
    if (lu != 1 || maintenant >= fin) {
        remove(FICHIER_VERROU);
        return 0;
    }
    *secondes_restantes = fin - maintenant;
    if (log_tentative) {
        enregistrer_journal("VERROUILLAGE", "Tentative d'acces bloquee pendant la periode de verrouillage");
    }
    return 1;
}

int initialiser_mdp_maitre(const char *mdp, unsigned char *cle_xor, char *niveau) {
    char empreinte[TAILLE_EMPREINTE];
    Evaluation ev;

    hacher_mot_de_passe(mdp, empreinte);
    if (!ecrire_empreinte_master(empreinte)) {
        return 0;
    }
    analyser_mot_de_passe(mdp, &ev);
    strcpy(niveau, ev.niveau);
    deriver_cle(mdp, cle_xor, TAILLE_CLE);
    enregistrer_journal("INIT", "Mot de passe maitre defini");
    return 1;
}

// tentative va de 1 a MAX_TENTATIVES ; le dernier echec verrouille le coffre
int tenter_connexion(const char *saisie, unsigned char *cle_xor, int tentative) {
    char details[64];
    if (verifier_empreinte_unique(saisie)) {
        deriver_cle(saisie, cle_xor, TAILLE_CLE);
        enregistrer_journal("CONNEXION", "Reussie");
        return 1;
    }
    snprintf(details, sizeof(details), "Echec (tentative %d/%d)", tentative, MAX_TENTATIVES);
    enregistrer_journal("CONNEXION", details);
    if (tentative >= MAX_TENTATIVES) {
        activer_verrouillage();
    }
    return 0;
}

int autoriser_consultation(const Compte *c, const char *saisie) {
    char details[300];
    if (!verifier_empreinte_unique(saisie)) {
        enregistrer_journal("CONSULTATION", "Refusee (mot de passe maitre incorrect)");
        return 0;
    }
    snprintf(details, sizeof(details), "Mot de passe consulte pour compte #%d (%s)", c->num, c->site);
    enregistrer_journal("CONSULTATION", details);
    return 1;
}

int rotation_mdp_maitre(Compte *head, unsigned char *cle_xor,
                        const char *ancien, const char *nouveau, char *niveau) {
    char ancienne_emp[TAILLE_EMPREINTE];
    char nouvelle_emp[TAILLE_EMPREINTE];
    unsigned char ancienne_cle[TAILLE_CLE];
    Evaluation ev;

    if (!verifier_empreinte_unique(ancien)) {
        enregistrer_journal("MOT_DE_PASSE_MAITRE", "Echec de verification lors du changement");
        return ROTATION_ANCIEN_INCORRECT;
    }

    hacher_mot_de_passe(ancien, ancienne_emp);
    hacher_mot_de_passe(nouveau, nouvelle_emp);
    if (!ecrire_empreinte_master(nouvelle_emp)) {
        return ROTATION_ERREUR_MASTER;
    }

    memcpy(ancienne_cle, cle_xor, TAILLE_CLE);
    deriver_cle(nouveau, cle_xor, TAILLE_CLE);

    if (!sauvegarder_donnees(head, cle_xor)) {
        ecrire_empreinte_master(ancienne_emp);
        memcpy(cle_xor, ancienne_cle, TAILLE_CLE);
        effacer_memoire(ancienne_cle, sizeof(ancienne_cle));
        return ROTATION_ERREUR_COFFRE;
    }

    effacer_memoire(ancienne_cle, sizeof(ancienne_cle));
    analyser_mot_de_passe(nouveau, &ev);
    strcpy(niveau, ev.niveau);
    enregistrer_journal("MOT_DE_PASSE_MAITRE", "Modification et rechiffrement complet du coffre");
    return ROTATION_OK;
}

// Audit
Compte *doublon_suivant(const Compte *c) {
    for (Compte *q = c->next; q != NULL; q = q->next) {
        if (strcmp(q->mot_de_passe, c->mot_de_passe) == 0) {
            return q;
        }
    }
    return NULL;
}

// Vrai si c est le premier compte d'un groupe partageant le meme mot de passe
int est_debut_groupe(Compte *head, const Compte *c) {
    for (Compte *p = head; p != c; p = p->next) {
        if (strcmp(p->mot_de_passe, c->mot_de_passe) == 0) {
            return 0;
        }
    }
    return doublon_suivant(c) != NULL;
}

void realiser_audit(Compte *head, SyntheseAudit *s) {
    char details[128];
    memset(s, 0, sizeof(*s));

    for (Compte *c = head; c != NULL; c = c->next) {
        s->total++;
        switch (rang_robustesse(c->niveau_robustesse)) {
            case 1: s->faibles++; break;
            case 2: s->moyens++; break;
            case 3: s->forts++; break;
            case 4: s->tres_forts++; break;
            default: break;
        }
        if (est_debut_groupe(head, c)) {
            s->groupes_doublons++;
        }
        if (jours_depuis_date(c->date_modification) > JOURS_ANCIENNETE) {
            s->anciens++;
        }
    }

    snprintf(details, sizeof(details), "Audit effectue (%d compte(s), %d faible(s), %d groupe(s) doublons, %d ancien(s))",
             s->total, s->faibles, s->groupes_doublons, s->anciens);
    enregistrer_journal("AUDIT", details);
}

// Fichiers
// Retourne le nombre de comptes exportes, 0 si le coffre est vide, -1 si erreur
int exporter_comptes_fichier(Compte *head) {
    if (head == NULL) {
        return 0;
    }
    FILE *f = fopen(FICHIER_EXPORT, "w");
    if (f == NULL) {
        return -1;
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
    int ok = !ferror(f);
    if (fclose(f) != 0 || !ok) {
        return -1;
    }

    enregistrer_journal("EXPORT", "Comptes exportes vers export_comptes.txt");
    return total;
}

int sauvegarder_donnees(Compte *head, const unsigned char *cle_xor) {
    FILE *f = fopen(FICHIER_COFFRE SUFFIXE_TMP, "w");
    if (f == NULL) {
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
            remove(FICHIER_COFFRE SUFFIXE_TMP);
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

    return terminer_ecriture(f, FICHIER_COFFRE SUFFIXE_TMP, FICHIER_COFFRE);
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
