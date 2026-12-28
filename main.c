#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "headers/project.h"

int main(void) {
    Compte *head = NULL;
    unsigned char cle_xor[TAILLE_CLE];
    int choix = 0;

    srand((unsigned int)time(NULL));
    activer_couleurs();

    if (verifier_verrouillage()) {
        return 0;
    }

    if (!fichier_master_existe()) {
        definir_mot_de_passe_maitre(cle_xor);
    } else {
        if (!verifier_mot_de_passe_maitre(cle_xor)) {
            effacer_memoire(cle_xor, sizeof(cle_xor));
            return 0;
        }
    }

    if (!charger_donnees(&head, cle_xor)) {
        printf("%sAvertissement : probleme lors du chargement du coffre.%s\n", C_JAUNE, C_RESET);
    }

    do {
        afficherMenuPrincipal();
        printf("Saisir votre choix : ");

        if (!lire_entier(&choix)) {
            printf("%sSaisie invalide.%s\n", C_ROUGE, C_RESET);
            choix = 0;
            continue;
        }

        switch (choix) {
            case 1:
                gerer_compte(&head, cle_xor);
                break;
            case 2:
                printf("\n%s--- Generer un mot de passe ---%s\n", C_CYAN, C_RESET);
                generer_mot_de_passe(&head);
                break;
            case 3: {
                char mdp_test[TAILLE_TAMPON];
                char niveau[20];
                printf("\n%s--- Evaluer la robustesse d'un mot de passe ---%s\n", C_CYAN, C_RESET);
                printf("Saisir le mot de passe a evaluer : ");
                lire_mot_de_passe_masque(mdp_test, sizeof(mdp_test));
                evaluer_robustesse(mdp_test, niveau, 1);
                effacer_memoire(mdp_test, sizeof(mdp_test));
                break;
            }
            case 4:
                rechercher_compte(head);
                break;
            case 5:
                auditer_coffre(head);
                break;
            case 6:
                printf("\n%s--- Sauvegarde et fermeture du gestionnaire ---%s\n", C_CYAN, C_RESET);
                if (sauvegarder_donnees(head, cle_xor)) {
                    printf("%sCoffre chiffre et sauvegarde avec succes.%s\n", C_VERT, C_RESET);
                } else {
                    printf("%sErreur : echec de la sauvegarde. L'ancien %s est conserve.%s\n",
                           C_ROUGE, FICHIER_COFFRE, C_RESET);
                }
                enregistrer_journal("FERMETURE", "Sauvegarde et fermeture propre");
                vider_coffre(&head);
                effacer_memoire(cle_xor, sizeof(cle_xor));
                break;
            default:
                printf("%sSaisie invalide.%s\n", C_ROUGE, C_RESET);
                break;
        }
    } while (choix != 6);

    return 0;
}
