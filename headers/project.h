#ifndef PROJECT_H
#define PROJECT_H

#include "backend.h"

#define C_RESET "\033[0m"
#define C_ROUGE "\033[31m"
#define C_VERT "\033[32m"
#define C_JAUNE "\033[33m"
#define C_CYAN "\033[36m"
#define C_GRAS "\033[1m"

void activer_couleurs(void);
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
void auditer_coffre(Compte *head);

int verifier_verrouillage(void);
void definir_mot_de_passe_maitre(unsigned char *cle_xor);
int verifier_mot_de_passe_maitre(unsigned char *cle_xor);
void changer_mot_de_passe_maitre(Compte *head, unsigned char *cle_xor);

#endif
