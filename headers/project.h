#ifndef PROJECT_H
#define PROJECT_H

#define TAILLE_CHAINE 100
#define CLE_CESAR 3

typedef struct Compte {
    int num;
    char site[TAILLE_CHAINE];
    char identifiant[TAILLE_CHAINE];
    char mot_de_passe[TAILLE_CHAINE];
    char date_creation[11];
    char date_modification[11];
    char niveau_robustesse[15];
    struct Compte *next;
} Compte;



void afficherMenuPrincipal(void);
void gerer_compte(Compte **head);


Compte creer_compte(int num);
void ajouter_compte(Compte **head);
void modifier_compte(Compte *head);
void supprimer_compte(Compte **head);
void afficher_comptes(Compte *head);
void afficher_mot_de_passe(Compte *head);

void generer_mot_de_passe(Compte **head);
void chiffrer_cesar(char pwd[], int dec);
void dechiffrer_cesar(char pwd[], int dec);
int evaluer_robustesse(char pwd[], char *niveau, int afficher);
void rechercher_compte(Compte *head);

void definir_mot_de_passe_maitre(char maitre[]);
int verifier_mot_de_passe_maitre(const char maitre[]);
void obtenir_date_actuelle(char date_str[]);
void vider_coffre(Compte **head);

void chiffrer_xor(void);
void dechiffrer_xor(void);
void auditer_coffre(void);
void sauvegarder_donnees(void);
void charger_donnees(void);

#endif
