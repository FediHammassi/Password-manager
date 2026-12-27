#include <windows.h>
#include <stdio.h>
#include <string.h>

#include "headers/gui.h"

#define ID_SITE 201
#define ID_IDENTIFIANT 202
#define ID_MDP 203
#define ID_VISIBLE 204
#define ID_LONGUEUR 205
#define ID_GENERER 206
#define ID_MAJ 207
#define ID_MIN 208
#define ID_CHIFF 209
#define ID_SYMB 210
#define ID_MESSAGE_DIALOGUE 211
#define ID_MAITRE 212

#define STYLE_CHAMP (WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL)
#define STYLE_CASE (WS_TABSTOP | BS_AUTOCHECKBOX)

static HWND message;
static COLORREF couleur_message;

static Compte **coffre;
static int num_modifie;
static const Compte *compte_revele;

// Outils des fenetres modales

static HWND ajouter(HWND dialogue, const wchar_t *classe, const wchar_t *texte, DWORD style, int id,
                    int x, int y, int largeur, int hauteur) {
    HWND controle = creer_controle(dialogue, classe, texte, style | WS_VISIBLE, id, police);
    MoveWindow(controle, px(x), px(y), px(largeur), px(hauteur), TRUE);
    return controle;
}

static HWND ajouter_champ(HWND dialogue, const wchar_t *etiquette, DWORD style, int id, int y) {
    ajouter(dialogue, L"STATIC", etiquette, 0, 0, 20, y, 420, 22);
    HWND champ = ajouter(dialogue, L"EDIT", L"", STYLE_CHAMP | style, id, 20, y + 24, 420, 29);
    SendMessageW(champ, EM_LIMITTEXT, TAILLE_TAMPON - 1, 0);
    return champ;
}

static void afficher_message(COLORREF couleur, const wchar_t *texte) {
    couleur_message = couleur;
    SetWindowTextW(message, texte);
    InvalidateRect(message, NULL, TRUE);
}

static void refuser(HWND champ, const wchar_t *texte) {
    afficher_message(ROUGE, texte);
    SetFocus(champ);
}

static void preparer_dialogue(HWND dialogue, const wchar_t *titre, int largeur, int hauteur) {
    RECT parent;
    RECT taille = {0, 0, px(largeur), px(hauteur)};
    AdjustWindowRect(&taille, (DWORD)GetWindowLongW(dialogue, GWL_STYLE), FALSE);
    int l = taille.right - taille.left;
    int h = taille.bottom - taille.top;
    GetWindowRect(GetParent(dialogue), &parent);
    SetWindowTextW(dialogue, titre);
    SetWindowPos(dialogue, NULL, (parent.left + parent.right - l) / 2, (parent.top + parent.bottom - h) / 2,
                 l, h, SWP_NOZORDER);
}

static INT_PTR colorer_dialogue(HDC hdc, HWND controle) {
    SetBkMode(hdc, TRANSPARENT);
    if (controle == message) {
        SetTextColor(hdc, couleur_message);
    }
    return (INT_PTR)GetSysColorBrush(COLOR_WINDOW);
}

// Modele vide : les controles sont crees dans WM_INITDIALOG
static INT_PTR ouvrir_dialogue(HWND parent, DLGPROC procedure) {
    struct {
        DLGTEMPLATE modele;
        WORD menu, classe, titre;
    } dialogue = {0};
    dialogue.modele.style = DS_MODALFRAME | WS_POPUP | WS_CAPTION | WS_SYSMENU;
    return DialogBoxIndirectParamW(GetModuleHandleW(NULL), &dialogue.modele, parent, procedure, 0);
}

// Ajout et modification

// Refuse un champ vide, le separateur '|' et les caracteres que la console ne sait pas representer
static int lire_libelle(HWND champ, char *buffer) {
    wchar_t saisie[TAILLE_TAMPON];
    wchar_t relu[TAILLE_TAMPON];

    GetWindowTextW(champ, saisie, TAILLE_TAMPON);
    if (saisie[0] == L'\0') {
        refuser(champ, L"Ce champ ne peut pas être vide.");
        return 0;
    }
    if (wcschr(saisie, L'|') != NULL) {
        refuser(champ, L"Le caractère '|' n'est pas autorisé.");
        return 0;
    }
    if (!WideCharToMultiByte(CP_OEMCP, 0, saisie, -1, buffer, TAILLE_TAMPON, NULL, NULL)) {
        refuser(champ, L"Ce texte est trop long.");
        return 0;
    }
    vers_large(buffer, relu);
    if (wcscmp(saisie, relu) != 0) {
        refuser(champ, L"Ce texte contient un caractère que la console ne peut pas afficher.");
        return 0;
    }
    return 1;
}

static int case_cochee(HWND dialogue, int id) {
    return IsDlgButtonChecked(dialogue, id) == BST_CHECKED;
}

static void rendre_visible(HWND dialogue, int visible) {
    HWND champ = GetDlgItem(dialogue, ID_MDP);
    CheckDlgButton(dialogue, ID_VISIBLE, visible ? BST_CHECKED : BST_UNCHECKED);
    SendMessageW(champ, EM_SETPASSWORDCHAR, visible ? 0 : L'*', 0);
    InvalidateRect(champ, NULL, TRUE);
}

static void ecrire_mdp(HWND champ, const char *mdp) {
    wchar_t large[TAILLE_TAMPON];
    vers_large(mdp, large);
    SetWindowTextW(champ, large);
    effacer_memoire(large, sizeof(large));
}

static void generer(HWND dialogue) {
    char mdp[LONGUEUR_MAX + 1];
    int longueur = (int)GetDlgItemInt(dialogue, ID_LONGUEUR, NULL, FALSE);

    if (longueur < LONGUEUR_MIN || longueur > LONGUEUR_MAX) {
        refuser(GetDlgItem(dialogue, ID_LONGUEUR), L"La longueur doit être comprise entre 8 et 32.");
        return;
    }
    if (!generer_mdp_aleatoire_brut(mdp, longueur, case_cochee(dialogue, ID_MAJ), case_cochee(dialogue, ID_MIN),
                                    case_cochee(dialogue, ID_CHIFF), case_cochee(dialogue, ID_SYMB))) {
        afficher_message(ROUGE, L"Cochez au moins un type de caractères.");
        return;
    }
    rendre_visible(dialogue, 1);
    ecrire_mdp(GetDlgItem(dialogue, ID_MDP), mdp);
    effacer_memoire(mdp, sizeof(mdp));
}

static void enregistrer_compte(HWND dialogue) {
    char site[TAILLE_TAMPON];
    char identifiant[TAILLE_TAMPON];
    char mdp[TAILLE_TAMPON];
    HWND champ_mdp = GetDlgItem(dialogue, ID_MDP);
    int resultat = 0;

    if (!lire_libelle(GetDlgItem(dialogue, ID_SITE), site) ||
        !lire_libelle(GetDlgItem(dialogue, ID_IDENTIFIANT), identifiant)) {
        return;
    }
    if (!lire_champ(champ_mdp, mdp)) {
        refuser(champ_mdp, MESSAGE_ASCII);
        return;
    }
    if (mdp[0] == '\0') {
        refuser(champ_mdp, L"Le mot de passe ne peut pas être vide.");
        return;
    }

    if (num_modifie == 0) {
        Compte *nouveau = ajouter_compte_donnees(coffre, site, identifiant, mdp);
        if (nouveau != NULL) {
            resultat = nouveau->num;
        }
    } else if (modifier_compte_donnees(*coffre, num_modifie, site, identifiant, mdp) == 1) {
        resultat = num_modifie;
    }
    effacer_memoire(mdp, sizeof(mdp));

    if (resultat == 0) {
        afficher_message(ROUGE, L"Mémoire insuffisante : le compte n'a pas été enregistré.");
    } else {
        EndDialog(dialogue, resultat);
    }
}

static void creer_dialogue_compte(HWND dialogue) {
    Compte *c = trouver_compte(*coffre, num_modifie);
    HWND site, identifiant;

    preparer_dialogue(dialogue, c == NULL ? L"Ajouter un compte" : L"Modifier le compte", 460, 452);
    site = ajouter_champ(dialogue, L"Site ou service", 0, ID_SITE, 14);
    identifiant = ajouter_champ(dialogue, L"Identifiant", 0, ID_IDENTIFIANT, 76);
    ajouter_champ(dialogue, c == NULL ? L"Mot de passe" : L"Nouveau mot de passe", ES_PASSWORD, ID_MDP, 138);
    ajouter(dialogue, L"BUTTON", L"Afficher le mot de passe", STYLE_CASE, ID_VISIBLE, 20, 196, 420, 24);
    message = ajouter(dialogue, L"STATIC", L"", 0, ID_MESSAGE_DIALOGUE, 20, 224, 420, 46);

    ajouter(dialogue, L"BUTTON", L"Générateur", BS_GROUPBOX, 0, 20, 272, 420, 116);
    ajouter(dialogue, L"STATIC", L"Longueur (8 à 32)", 0, 0, 36, 304, 130, 24);
    ajouter(dialogue, L"EDIT", L"16", STYLE_CHAMP | ES_NUMBER, ID_LONGUEUR, 170, 300, 50, 29);
    ajouter(dialogue, L"BUTTON", L"Générer", WS_TABSTOP, ID_GENERER, 314, 299, 110, 32);
    ajouter(dialogue, L"BUTTON", L"Majuscules", STYLE_CASE, ID_MAJ, 36, 346, 104, 24);
    ajouter(dialogue, L"BUTTON", L"Minuscules", STYLE_CASE, ID_MIN, 142, 346, 104, 24);
    ajouter(dialogue, L"BUTTON", L"Chiffres", STYLE_CASE, ID_CHIFF, 248, 346, 84, 24);
    ajouter(dialogue, L"BUTTON", L"Symboles", STYLE_CASE, ID_SYMB, 334, 346, 96, 24);
    for (int id = ID_MAJ; id <= ID_SYMB; id++) {
        CheckDlgButton(dialogue, id, BST_CHECKED);
    }

    ajouter(dialogue, L"BUTTON", L"Enregistrer", WS_TABSTOP | BS_DEFPUSHBUTTON, IDOK, 200, 402, 115, 34);
    ajouter(dialogue, L"BUTTON", L"Annuler", WS_TABSTOP, IDCANCEL, 325, 402, 115, 34);

    if (c != NULL) {
        wchar_t large[TAILLE_TAMPON];
        vers_large(c->site, large);
        SetWindowTextW(site, large);
        vers_large(c->identifiant, large);
        SetWindowTextW(identifiant, large);
    }
    SetFocus(site);
}

static INT_PTR CALLBACK gerer_dialogue_compte(HWND dialogue, UINT msg, WPARAM wParam, LPARAM lParam) {
    wchar_t texte[100];
    switch (msg) {
        case WM_INITDIALOG:
            creer_dialogue_compte(dialogue);
            return FALSE;
        case WM_COMMAND:
            if (LOWORD(wParam) == IDOK) {
                enregistrer_compte(dialogue);
            } else if (LOWORD(wParam) == IDCANCEL) {
                EndDialog(dialogue, 0);
            } else if (LOWORD(wParam) == ID_GENERER) {
                generer(dialogue);
            } else if (LOWORD(wParam) == ID_VISIBLE) {
                rendre_visible(dialogue, case_cochee(dialogue, ID_VISIBLE));
            } else if (LOWORD(wParam) == ID_MDP && HIWORD(wParam) == EN_CHANGE) {
                COLORREF couleur = decrire_robustesse((HWND)lParam, texte, 100);
                afficher_message(couleur, texte);
            }
            return TRUE;
        case WM_CTLCOLORDLG:
        case WM_CTLCOLORSTATIC:
            return colorer_dialogue((HDC)wParam, (HWND)lParam);
        case WM_DESTROY:
            vider_champ(GetDlgItem(dialogue, ID_MDP));
            return TRUE;
        default:
            return FALSE;
    }
}

// num vaut 0 pour un ajout. Retourne le numero du compte enregistre, ou 0 si annule
int dialogue_compte(HWND parent, Compte **head, int num) {
    coffre = head;
    num_modifie = num;
    INT_PTR resultat = ouvrir_dialogue(parent, gerer_dialogue_compte);
    return resultat > 0 ? (int)resultat : 0;
}

// Revelation d'un mot de passe

static void ajouter_detail(HWND dialogue, const wchar_t *nom, const wchar_t *valeur, int y) {
    ajouter(dialogue, L"STATIC", nom, 0, 0, 20, y, 110, 24);
    ajouter(dialogue, L"STATIC", valeur, SS_NOPREFIX | SS_ENDELLIPSIS, 0, 135, y, 305, 24);
}

static void creer_dialogue_reveler(HWND dialogue) {
    wchar_t large[TAILLE_TAMPON];

    preparer_dialogue(dialogue, L"Afficher un mot de passe", 460, 236);
    vers_large(compte_revele->site, large);
    ajouter_detail(dialogue, L"Site", large, 16);
    vers_large(compte_revele->identifiant, large);
    ajouter_detail(dialogue, L"Identifiant", large, 42);
    HWND maitre = ajouter_champ(dialogue, L"Confirmez avec votre mot de passe maître", ES_PASSWORD, ID_MAITRE, 78);
    message = ajouter(dialogue, L"STATIC", L"", 0, ID_MESSAGE_DIALOGUE, 20, 138, 420, 44);
    ajouter(dialogue, L"BUTTON", L"Afficher", WS_TABSTOP | BS_DEFPUSHBUTTON, IDOK, 200, 186, 115, 34);
    ajouter(dialogue, L"BUTTON", L"Annuler", WS_TABSTOP, IDCANCEL, 325, 186, 115, 34);
    SetFocus(maitre);
}

static void montrer_mot_de_passe(HWND dialogue) {
    const Compte *c = compte_revele;
    wchar_t large[TAILLE_TAMPON];

    for (HWND enfant = GetWindow(dialogue, GW_CHILD); enfant != NULL; enfant = GetWindow(dialogue, GW_CHILD)) {
        DestroyWindow(enfant);
    }
    vers_large(c->site, large);
    ajouter_detail(dialogue, L"Site", large, 16);
    vers_large(c->identifiant, large);
    ajouter_detail(dialogue, L"Identifiant", large, 42);
    vers_large(c->date_creation, large);
    ajouter_detail(dialogue, L"Création", large, 68);
    vers_large(c->date_modification, large);
    ajouter_detail(dialogue, L"Modification", large, 94);
    ajouter(dialogue, L"STATIC", L"Mot de passe", 0, 0, 20, 126, 110, 24);
    ecrire_mdp(ajouter(dialogue, L"EDIT", L"", STYLE_CHAMP | ES_READONLY, ID_MDP, 135, 122, 305, 29), c->mot_de_passe);
    ajouter(dialogue, L"STATIC", L"Robustesse", 0, 0, 20, 158, 110, 24);
    message = ajouter(dialogue, L"STATIC", L"", 0, ID_MESSAGE_DIALOGUE, 135, 158, 305, 24);
    vers_large(c->niveau_robustesse, large);
    afficher_message(couleur_robustesse(c->niveau_robustesse), large);
    SetFocus(ajouter(dialogue, L"BUTTON", L"Fermer", WS_TABSTOP | BS_DEFPUSHBUTTON, IDCANCEL, 325, 186, 115, 34));
}

static void valider_maitre(HWND dialogue) {
    char saisie[TAILLE_TAMPON];
    HWND champ = GetDlgItem(dialogue, ID_MAITRE);

    if (champ == NULL) {
        return;
    }
    if (!lire_champ(champ, saisie)) {
        refuser(champ, MESSAGE_ASCII);
        return;
    }
    if (saisie[0] == '\0') {
        refuser(champ, L"Saisissez votre mot de passe maître.");
        return;
    }
    int autorise = autoriser_consultation(compte_revele, saisie);
    effacer_memoire(saisie, sizeof(saisie));
    vider_champ(champ);
    if (autorise) {
        montrer_mot_de_passe(dialogue);
    } else {
        refuser(champ, L"Mot de passe maître incorrect. Consultation refusée.");
    }
}

static INT_PTR CALLBACK gerer_dialogue_reveler(HWND dialogue, UINT msg, WPARAM wParam, LPARAM lParam) {
    HWND champ;
    switch (msg) {
        case WM_INITDIALOG:
            creer_dialogue_reveler(dialogue);
            return FALSE;
        case WM_COMMAND:
            if (LOWORD(wParam) == IDOK) {
                valider_maitre(dialogue);
            } else if (LOWORD(wParam) == IDCANCEL) {
                EndDialog(dialogue, 0);
            }
            return TRUE;
        case WM_CTLCOLORDLG:
        case WM_CTLCOLORSTATIC:
            return colorer_dialogue((HDC)wParam, (HWND)lParam);
        case WM_DESTROY:
            if ((champ = GetDlgItem(dialogue, ID_MAITRE)) != NULL) {
                vider_champ(champ);
            }
            if ((champ = GetDlgItem(dialogue, ID_MDP)) != NULL) {
                vider_champ(champ);
            }
            return TRUE;
        default:
            return FALSE;
    }
}

void dialogue_reveler(HWND parent, const Compte *c) {
    compte_revele = c;
    ouvrir_dialogue(parent, gerer_dialogue_reveler);
    compte_revele = NULL;
}
