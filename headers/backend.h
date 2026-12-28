#ifndef BACKEND_H
#define BACKEND_H

#include <stddef.h>

#define TAILLE_TAMPON 256
#define TAILLE_CLE 32
#define TAILLE_EMPREINTE 17
#define TAILLE_NIVEAU 20
#define CLE_CESAR 3
#define DUREE_VERROUILLAGE 30
#define MAX_TENTATIVES 3
#define JOURS_ANCIENNETE 90
#define LONGUEUR_MIN 8
#define LONGUEUR_MAX 32

#define FICHIER_MASTER "master.txt"
#define FICHIER_COFFRE "coffre.txt"
#define FICHIER_JOURNAL "journal.txt"
#define FICHIER_DICTIONNAIRE "dictionnaire.txt"
#define FICHIER_EXPORT "export_comptes.txt"
#define FICHIER_VERROU "verrou.txt"

#define ROTATION_OK 1
#define ROTATION_ANCIEN_INCORRECT 0
#define ROTATION_ERREUR_MASTER (-1)
#define ROTATION_ERREUR_COFFRE (-2)

typedef struct Compte {
    int num;
    char *site;
    char *identifiant;
    char *mot_de_passe;
    char date_creation[11];
    char date_modification[11];
    char niveau_robustesse[TAILLE_NIVEAU];
    struct Compte *next;
} Compte;

typedef struct {
    int score;
    char niveau[TAILLE_NIVEAU];
    size_t longueur;
    int maj, min, chiff, symb;
    int repetition;
    int suite;
    int interdit;
} Evaluation;

typedef struct {
    int total;
    int faibles, moyens, forts, tres_forts;
    int groupes_doublons;
    int anciens;
} SyntheseAudit;

// Memoire
void effacer_memoire(void *ptr, size_t taille);
char *allouer_chaine(const char *src);
void liberer_compte(Compte *c);
void vider_coffre(Compte **head);

// Comptes (liste chainee)
int prochain_numero(Compte *head);
Compte *trouver_compte(Compte *head, int num);
Compte *creer_compte_donnees(int num, const char *site, const char *id, const char *mdp);
void inserer_compte(Compte **head, Compte *nouveau);
Compte *ajouter_compte_donnees(Compte **head, const char *site, const char *id, const char *mdp);
Compte *enregistrer_compte_genere(Compte **head, const char *site, const char *id, const char *mdp);
int modifier_compte_donnees(Compte *head, int num, const char *site, const char *id, const char *mdp);
int supprimer_compte_par_num(Compte **head, int num);
int contient_insensible(const char *texte, const char *terme);
void trier_comptes(Compte *head, int critere);

// Mots de passe
int generer_mdp_aleatoire_brut(char *pwd, int len, int maj, int min, int chiff, int symb);
int contient_mot_interdit(const char *pwd);
void analyser_mot_de_passe(const char *pwd, Evaluation *ev);

// Crypto pedagogique
void chiffrer_cesar(char pwd[], int dec);
void dechiffrer_cesar(char pwd[], int dec);
void hacher_mot_de_passe(const char *mdp, char *empreinte_hex);
void deriver_cle(const char *mdp_maitre, unsigned char *cle, size_t taille_cle);
void chiffrer_xor(const unsigned char *entree, unsigned char *sortie, size_t len,
                  const unsigned char *cle, size_t taille_cle);
void dechiffrer_xor(const unsigned char *entree, unsigned char *sortie, size_t len,
                    const unsigned char *cle, size_t taille_cle);
void octets_vers_hex(const unsigned char *octets, size_t len, char *hex);
int hex_vers_octets(const char *hex, unsigned char *octets, size_t max_len);

// Authentification et verrouillage
int fichier_master_existe(void);
int lire_empreinte_master(char *empreinte);
int ecrire_empreinte_master(const char *empreinte);
int verifier_empreinte_unique(const char *saisie);
void activer_verrouillage(void);
int verifier_verrouillage_restant(unsigned long *secondes_restantes, int log_tentative);
int initialiser_mdp_maitre(const char *mdp, unsigned char *cle_xor, char *niveau);
int tenter_connexion(const char *saisie, unsigned char *cle_xor, int tentative);
int autoriser_consultation(const Compte *c, const char *saisie);
int rotation_mdp_maitre(Compte *head, unsigned char *cle_xor,
                        const char *ancien, const char *nouveau, char *niveau);

// Audit
int jours_depuis_date(const char *date_str);
Compte *doublon_suivant(const Compte *c);
int est_debut_groupe(Compte *head, const Compte *c);
void realiser_audit(Compte *head, SyntheseAudit *s);

// Fichiers
void obtenir_date_actuelle(char date_str[]);
void enregistrer_journal(const char *action, const char *details);
int exporter_comptes_fichier(Compte *head);
int sauvegarder_donnees(Compte *head, const unsigned char *cle_xor);
int charger_donnees(Compte **head, const unsigned char *cle_xor);

#endif
