#ifndef PROJECT_H
#define PROJECT_H

#include <stddef.h>

#define TAILLE_TAMPON 256
#define TAILLE_CLE 32
#define TAILLE_EMPREINTE 17
#define CLE_CESAR 3
#define DUREE_VERROUILLAGE 30

#define FICHIER_MASTER "master.txt"
#define FICHIER_COFFRE "coffre.txt"
#define FICHIER_JOURNAL "journal.txt"
#define FICHIER_DICTIONNAIRE "dictionnaire.txt"
#define FICHIER_EXPORT "export_comptes.txt"
#define FICHIER_VERROU "verrou.txt"

#define C_RESET "\033[0m"
#define C_ROUGE "\033[31m"
#define C_VERT "\033[32m"
#define C_JAUNE "\033[33m"
#define C_CYAN "\033[36m"
#define C_GRAS "\033[1m"

typedef struct Compte {
    int num;
    char *site;
    char *identifiant;
    char *mot_de_passe;
    char date_creation[11];
    char date_modification[11];
    char niveau_robustesse[20];
    struct Compte *next;
} Compte;

void activer_couleurs(void);
void effacer_memoire(void *ptr, size_t taille);
char *allouer_chaine(const char *src);
void liberer_compte(Compte *c);
int lire_ligne(char *buffer, size_t taille);
int lire_entier(int *valeur);
void lire_mot_de_passe_masque(char *buffer, size_t taille);

void afficherMenuPrincipal(void);
void gerer_compte(Compte **head, unsigned char *cle_xor);


Compte *creer_compte(int num);
void ajouter_compte(Compte **head);
void modifier_compte(Compte *head);
void supprimer_compte(Compte **head);
void afficher_comptes(Compte *head);
void afficher_mot_de_passe(Compte *head);
void exporter_comptes(Compte *head);

void generer_mot_de_passe(Compte **head);
int evaluer_robustesse(const char *pwd, char *niveau, int afficher);
void rechercher_compte(Compte *head);
void trier_comptes(Compte *head, int critere);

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

int fichier_master_existe(void);
int verifier_verrouillage(void);
void definir_mot_de_passe_maitre(unsigned char *cle_xor);
int verifier_mot_de_passe_maitre(unsigned char *cle_xor);
void changer_mot_de_passe_maitre(Compte *head, unsigned char *cle_xor);

void obtenir_date_actuelle(char date_str[]);
void enregistrer_journal(const char *action, const char *details);
void auditer_coffre(Compte *head);
int sauvegarder_donnees(Compte *head, const unsigned char *cle_xor);
int charger_donnees(Compte **head, const unsigned char *cle_xor);
void vider_coffre(Compte **head);

#endif
