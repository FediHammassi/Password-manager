#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "headers/gui.h"

#define CLASSE_FENETRE L"GestionnaireMotsDePasse"
#define TITRE_FENETRE L"Gestionnaire de mots de passe"
#define LARGEUR_FENETRE 900
#define HAUTEUR_FENETRE 600
#define LARGEUR_MIN 760
#define HAUTEUR_MIN 480

#define ID_CHAMP1 101
#define ID_CHAMP2 102
#define ID_MESSAGE 103
#define ID_TITRE 104
#define ID_RECHERCHE 105
#define ID_CRITERE 106
#define ID_TRI 107
#define ID_TABLEAU 108
#define ID_AJOUTER 109
#define ID_MODIFIER 110
#define ID_SUPPRIMER 111
#define ID_REVELER 112
#define ID_AUDIT 113
#define ID_OUTILS 114
#define ID_EXPORTER 115
#define ID_CHANGER_MAITRE 116
#define ID_MINUTEUR 1

#define COLONNE_ROBUSTESSE 5
#define NB_COLONNES 6

typedef enum {
    ECRAN_VERROU,
    ECRAN_INIT,
    ECRAN_CONNEXION,
    ECRAN_ERREUR,
    ECRAN_COFFRE
} Ecran;

static Compte *head = NULL;
static unsigned char cle_xor[TAILLE_CLE];
static int coffre_ouvert = 0;
static int tentative = 1;
static Ecran ecran;

HFONT police;
static HFONT police_titre;
static HMENU menu;
static HWND titre, etiquette1, champ1, etiquette2, champ2, bouton, message;
static HWND etiquette_recherche, recherche, critere, etiquette_tri, tri, tableau;
static HWND bouton_ajouter, bouton_modifier, bouton_supprimer, bouton_reveler;
static COLORREF couleur_message = GRIS;

// Adapte une taille a l'echelle d'affichage de Windows (100 %, 125 %, 150 %...)
int px(int taille) {
    HDC hdc = GetDC(NULL);
    int dpi = GetDeviceCaps(hdc, LOGPIXELSX);
    ReleaseDC(NULL, hdc);
    return MulDiv(taille, dpi, 96);
}

static void afficher_message(COLORREF couleur, const wchar_t *texte) {
    couleur_message = couleur;
    SetWindowTextW(message, texte);
    InvalidateRect(message, NULL, TRUE);
}

COLORREF couleur_robustesse(const char *niveau) {
    if (strcmp(niveau, "Tres fort") == 0) return VERT;
    if (strcmp(niveau, "Fort") == 0) return CYAN;
    if (strcmp(niveau, "Moyen") == 0) return JAUNE;
    return ROUGE;
}

// Champs de mot de passe

// Retourne 0 si le texte contient un caractere impossible a saisir dans la console
int lire_champ(HWND champ, char *buffer) {
    wchar_t texte[TAILLE_TAMPON];
    int ok = 1;
    int len = GetWindowTextW(champ, texte, TAILLE_TAMPON);
    for (int i = 0; i < len; i++) {
        if (texte[i] < 32 || texte[i] > 126) {
            ok = 0;
        }
        buffer[i] = (char)texte[i];
    }
    buffer[len] = '\0';
    effacer_memoire(texte, sizeof(texte));
    if (!ok) {
        effacer_memoire(buffer, TAILLE_TAMPON);
    }
    return ok;
}

// Ecrase le contenu du champ avant de le vider
void vider_champ(HWND champ) {
    wchar_t blancs[TAILLE_TAMPON];
    int len = GetWindowTextLengthW(champ);
    if (len >= TAILLE_TAMPON) {
        len = TAILLE_TAMPON - 1;
    }
    for (int i = 0; i < len; i++) {
        blancs[i] = L' ';
    }
    blancs[len] = L'\0';
    SetWindowTextW(champ, blancs);
    SetWindowTextW(champ, L"");
}

// Prepare le texte de robustesse du mot de passe saisi et retourne sa couleur
COLORREF decrire_robustesse(HWND champ, wchar_t *texte, size_t taille) {
    char mdp[TAILLE_TAMPON];
    Evaluation ev;

    if (!lire_champ(champ, mdp)) {
        swprintf(texte, taille, MESSAGE_ASCII);
        return ROUGE;
    }
    if (mdp[0] == '\0') {
        texte[0] = L'\0';
        return GRIS;
    }
    analyser_mot_de_passe(mdp, &ev);
    effacer_memoire(mdp, sizeof(mdp));
    swprintf(texte, taille, L"Robustesse : %hs (%d/100)", ev.niveau, ev.score);
    return couleur_robustesse(ev.niveau);
}

// La console enregistre les textes dans la page de codes OEM de Windows
void vers_large(const char *texte, wchar_t *large) {
    large[0] = L'\0';
    MultiByteToWideChar(CP_OEMCP, 0, texte, -1, large, TAILLE_TAMPON);
    large[TAILLE_TAMPON - 1] = L'\0';
}

// Tableau du coffre

static void ecrire_cellule(int ligne, int colonne, const char *texte) {
    wchar_t large[TAILLE_TAMPON];
    LVITEMW element = {0};
    vers_large(texte, large);
    element.iSubItem = colonne;
    element.pszText = large;
    SendMessageW(tableau, LVM_SETITEMTEXTW, ligne, (LPARAM)&element);
}

static void ajouter_ligne(int ligne, const Compte *c) {
    wchar_t num[12];
    LVITEMW element = {0};
    swprintf(num, 12, L"%d", c->num);
    element.mask = LVIF_TEXT | LVIF_PARAM;
    element.iItem = ligne;
    element.pszText = num;
    element.lParam = c->num;
    SendMessageW(tableau, LVM_INSERTITEMW, 0, (LPARAM)&element);
    ecrire_cellule(ligne, 1, c->site);
    ecrire_cellule(ligne, 2, c->identifiant);
    ecrire_cellule(ligne, 3, "********");
    ecrire_cellule(ligne, 4, c->date_modification);
    ecrire_cellule(ligne, COLONNE_ROBUSTESSE, c->niveau_robustesse);
}

// Retourne 0 si aucun compte n'est selectionne
static int num_selectionne(void) {
    LVITEMW element = {0};
    int ligne = (int)SendMessageW(tableau, LVM_GETNEXTITEM, (WPARAM)-1, LVNI_SELECTED);
    if (ligne < 0) {
        return 0;
    }
    element.mask = LVIF_PARAM;
    element.iItem = ligne;
    SendMessageW(tableau, LVM_GETITEMW, 0, (LPARAM)&element);
    return (int)element.lParam;
}

static void selectionner_compte(int num) {
    LVFINDINFOW recherche_num = {0};
    recherche_num.flags = LVFI_PARAM;
    recherche_num.lParam = num;
    int ligne = (int)SendMessageW(tableau, LVM_FINDITEMW, (WPARAM)-1, (LPARAM)&recherche_num);
    if (ligne >= 0) {
        LVITEMW element = {0};
        element.stateMask = element.state = LVIS_SELECTED | LVIS_FOCUSED;
        SendMessageW(tableau, LVM_SETITEMSTATE, ligne, (LPARAM)&element);
        SendMessageW(tableau, LVM_ENSUREVISIBLE, ligne, FALSE);
    }
}

static void actualiser_boutons(void) {
    BOOL selection = (num_selectionne() != 0);
    EnableWindow(bouton_modifier, selection);
    EnableWindow(bouton_supprimer, selection);
    EnableWindow(bouton_reveler, selection);
}

// Affiche les comptes qui correspondent a la recherche, dans l'ordre de la liste chainee
static void remplir_tableau(void) {
    wchar_t saisie[TAILLE_TAMPON];
    wchar_t texte[100];
    char terme[TAILLE_TAMPON * 4] = "";
    int total = 0, trouves = 0;
    int par_identifiant = (SendMessageW(critere, CB_GETCURSEL, 0, 0) == 1);

    GetWindowTextW(recherche, saisie, TAILLE_TAMPON);
    WideCharToMultiByte(CP_OEMCP, 0, saisie, -1, terme, sizeof(terme), NULL, NULL);

    SendMessageW(tableau, WM_SETREDRAW, FALSE, 0);
    SendMessageW(tableau, LVM_DELETEALLITEMS, 0, 0);
    for (Compte *c = head; c != NULL; c = c->next) {
        total++;
        if (contient_insensible(par_identifiant ? c->identifiant : c->site, terme)) {
            ajouter_ligne(trouves, c);
            trouves++;
        }
    }
    SendMessageW(tableau, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(tableau, NULL, TRUE);
    actualiser_boutons();

    if (terme[0] == '\0') {
        swprintf(texte, 100, L"%d compte(s) dans le coffre.", total);
    } else if (trouves == 0) {
        swprintf(texte, 100, L"Aucun compte trouvé.");
    } else {
        swprintf(texte, 100, L"%d compte(s) trouvé(s) sur %d.", trouves, total);
    }
    afficher_message(GRIS, texte);
}

// Colore uniquement la colonne Robustesse
static LRESULT dessiner_tableau(NMLVCUSTOMDRAW *dessin) {
    switch (dessin->nmcd.dwDrawStage) {
        case CDDS_PREPAINT:
            return CDRF_NOTIFYITEMDRAW;
        case CDDS_ITEMPREPAINT:
            return CDRF_NOTIFYSUBITEMDRAW;
        case CDDS_ITEMPREPAINT | CDDS_SUBITEM: {
            Compte *c = trouver_compte(head, (int)dessin->nmcd.lItemlParam);
            dessin->clrText = GetSysColor(COLOR_WINDOWTEXT);
            if (c != NULL && dessin->iSubItem == COLONNE_ROBUSTESSE) {
                dessin->clrText = couleur_robustesse(c->niveau_robustesse);
            }
            return CDRF_NEWFONT;
        }
        default:
            return CDRF_DODEFAULT;
    }
}

static void creer_colonnes(void) {
    const wchar_t *titres[NB_COLONNES] = {
        L"Num", L"Site", L"Identifiant", L"Mot de passe", L"Modifié le", L"Robustesse"
    };
    for (int i = 0; i < NB_COLONNES; i++) {
        LVCOLUMNW colonne = {0};
        colonne.mask = LVCF_TEXT | LVCF_SUBITEM;
        colonne.pszText = (wchar_t *)titres[i];
        colonne.iSubItem = i;
        SendMessageW(tableau, LVM_INSERTCOLUMNW, i, (LPARAM)&colonne);
    }
}

// Site et Identifiant se partagent la largeur laissee par les autres colonnes
static void ajuster_colonnes(int largeur) {
    int fixes[NB_COLONNES] = {px(50), 0, 0, px(110), px(100), px(100)};
    int reste = largeur - GetSystemMetrics(SM_CXVSCROLL) - px(4);
    for (int i = 0; i < NB_COLONNES; i++) {
        reste -= fixes[i];
    }
    fixes[1] = fixes[2] = reste / 2;
    for (int i = 0; i < NB_COLONNES; i++) {
        SendMessageW(tableau, LVM_SETCOLUMNWIDTH, i, fixes[i]);
    }
}

static void afficher_outils_coffre(int visible) {
    HWND outils[] = {etiquette_recherche, recherche, critere, etiquette_tri, tri, tableau,
                     bouton_ajouter, bouton_modifier, bouton_supprimer, bouton_reveler};
    for (size_t i = 0; i < sizeof(outils) / sizeof(outils[0]); i++) {
        ShowWindow(outils[i], visible ? SW_SHOW : SW_HIDE);
    }
}

static void placer_coffre(int largeur, int hauteur) {
    int marge = px(20);
    int y = px(72);
    int l = largeur - 2 * marge;
    int x_tri = largeur - marge - px(140);
    int x_critere = x_tri - px(80) - px(120);
    int x_recherche = marge + px(90);

    MoveWindow(titre, 0, px(16), largeur, px(44), TRUE);
    MoveWindow(etiquette_recherche, marge, y + px(4), px(86), px(24), TRUE);
    MoveWindow(recherche, x_recherche, y, x_critere - x_recherche - px(8), px(29), TRUE);
    MoveWindow(critere, x_critere, y, px(110), px(200), TRUE);
    MoveWindow(etiquette_tri, x_tri - px(72), y + px(4), px(70), px(24), TRUE);
    MoveWindow(tri, x_tri, y, px(140), px(200), TRUE);
    y += px(42);
    MoveWindow(tableau, marge, y, l, hauteur - y - px(92), TRUE);
    ajuster_colonnes(l);
    MoveWindow(message, marge, hauteur - px(84), l, px(26), TRUE);
    y = hauteur - px(50);
    MoveWindow(bouton_ajouter, marge, y, px(110), px(34), TRUE);
    MoveWindow(bouton_modifier, marge + px(120), y, px(110), px(34), TRUE);
    MoveWindow(bouton_supprimer, marge + px(240), y, px(110), px(34), TRUE);
    MoveWindow(bouton_reveler, largeur - marge - px(210), y, px(210), px(34), TRUE);
}

// Ecrans

static void afficher_champs(int nombre, const wchar_t *texte1, const wchar_t *texte_bouton) {
    SetWindowTextW(etiquette1, texte1);
    SetWindowTextW(bouton, texte_bouton);
    ShowWindow(etiquette1, nombre >= 1 ? SW_SHOW : SW_HIDE);
    ShowWindow(champ1, nombre >= 1 ? SW_SHOW : SW_HIDE);
    ShowWindow(etiquette2, nombre >= 2 ? SW_SHOW : SW_HIDE);
    ShowWindow(champ2, nombre >= 2 ? SW_SHOW : SW_HIDE);
    ShowWindow(bouton, nombre >= 1 ? SW_SHOW : SW_HIDE);
}

static void placer_controles(int largeur, int hauteur) {
    int l = px(360);
    int x = (largeur - l) / 2;
    int y = hauteur / 5;

    if (ecran == ECRAN_COFFRE) {
        placer_coffre(largeur, hauteur);
        return;
    }
    MoveWindow(titre, 0, y, largeur, px(44), TRUE);
    y += px(64);
    if (ecran == ECRAN_INIT || ecran == ECRAN_CONNEXION) {
        MoveWindow(etiquette1, x, y, l, px(24), TRUE);
        MoveWindow(champ1, x, y + px(26), l, px(30), TRUE);
        y += px(70);
    }
    if (ecran == ECRAN_INIT) {
        MoveWindow(etiquette2, x, y, l, px(24), TRUE);
        MoveWindow(champ2, x, y + px(26), l, px(30), TRUE);
        y += px(70);
    }
    if (ecran == ECRAN_INIT || ecran == ECRAN_CONNEXION) {
        MoveWindow(bouton, x, y, l, px(36), TRUE);
        y += px(50);
    }
    MoveWindow(message, px(20), y, largeur - px(40), px(60), TRUE);
}

static void afficher_ecran(HWND fenetre, Ecran nouvel_ecran) {
    RECT zone;
    ecran = nouvel_ecran;
    KillTimer(fenetre, ID_MINUTEUR);
    vider_champ(champ1);
    vider_champ(champ2);
    afficher_message(GRIS, L"");
    afficher_outils_coffre(ecran == ECRAN_COFFRE);
    SetMenu(fenetre, ecran == ECRAN_COFFRE ? menu : NULL);

    switch (ecran) {
        case ECRAN_VERROU:
            SetWindowTextW(titre, L"Coffre verrouillé");
            afficher_champs(0, L"", L"");
            SetTimer(fenetre, ID_MINUTEUR, 250, NULL);
            break;
        case ECRAN_INIT:
            SetWindowTextW(titre, L"Créer votre coffre");
            afficher_champs(2, L"Choisissez un mot de passe maître", L"Créer le coffre");
            break;
        case ECRAN_CONNEXION:
            tentative = 1;
            SetWindowTextW(titre, TITRE_FENETRE);
            afficher_champs(1, L"Mot de passe maître", L"Ouvrir le coffre");
            break;
        case ECRAN_ERREUR:
            SetWindowTextW(titre, L"Ouverture impossible");
            afficher_champs(0, L"", L"");
            break;
        case ECRAN_COFFRE:
            SetWindowTextW(titre, L"Mes comptes");
            afficher_champs(0, L"", L"");
            remplir_tableau();
            break;
    }

    GetClientRect(fenetre, &zone);
    placer_controles(zone.right, zone.bottom);
    InvalidateRect(fenetre, NULL, TRUE);
    SetFocus(fenetre);
}

static void afficher_connexion(HWND fenetre) {
    char empreinte[TAILLE_EMPREINTE + 2];
    if (lire_empreinte_master(empreinte)) {
        afficher_ecran(fenetre, ECRAN_CONNEXION);
    } else {
        afficher_ecran(fenetre, ECRAN_ERREUR);
        afficher_message(ROUGE, L"Le fichier master.txt est vide ou corrompu.");
    }
}

// log_tentative vaut 1 uniquement au lancement, pour ne pas remplir le journal
static void actualiser_verrou(HWND fenetre, int log_tentative) {
    unsigned long restant;
    wchar_t texte[100];
    if (!verifier_verrouillage_restant(&restant, log_tentative)) {
        afficher_connexion(fenetre);
        return;
    }
    if (ecran != ECRAN_VERROU) {
        afficher_ecran(fenetre, ECRAN_VERROU);
    }
    swprintf(texte, 100, L"Trop de tentatives incorrectes. Réessayez dans %lu seconde(s).", restant);
    afficher_message(ROUGE, texte);
}

static void premier_ecran(HWND fenetre) {
    unsigned long restant;
    if (verifier_verrouillage_restant(&restant, 1)) {
        afficher_ecran(fenetre, ECRAN_VERROU);
        actualiser_verrou(fenetre, 0);
    } else if (!fichier_master_existe()) {
        afficher_ecran(fenetre, ECRAN_INIT);
    } else {
        afficher_connexion(fenetre);
    }
}

// Ouverture et fermeture du coffre

static void ouvrir_coffre(HWND fenetre) {
    if (!charger_donnees(&head, cle_xor)) {
        vider_coffre(&head);
        effacer_memoire(cle_xor, sizeof(cle_xor));
        afficher_ecran(fenetre, ECRAN_ERREUR);
        afficher_message(ROUGE, L"Le coffre n'a pas pu être chargé. Le fichier coffre.txt n'a pas été modifié.");
        return;
    }
    coffre_ouvert = 1;
    afficher_ecran(fenetre, ECRAN_COFFRE);
}

// Retourne 0 si l'utilisateur prefere rester apres un echec de sauvegarde
static int fermer_coffre(HWND fenetre) {
    if (coffre_ouvert) {
        if (sauvegarder_donnees(head, cle_xor)) {
            enregistrer_journal("FERMETURE", "Sauvegarde et fermeture propre");
        } else {
            int choix = MessageBoxW(fenetre,
                                    L"La sauvegarde a échoué. L'ancien fichier coffre.txt est conservé.\n\n"
                                    L"Quitter quand même et perdre les modifications ?",
                                    TITRE_FENETRE, MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING);
            if (choix != IDYES) {
                return 0;
            }
            enregistrer_journal("FERMETURE", "Fermeture sans sauvegarde (echec d'ecriture)");
        }
        vider_coffre(&head);
        coffre_ouvert = 0;
    }
    effacer_memoire(cle_xor, sizeof(cle_xor));
    vider_champ(champ1);
    vider_champ(champ2);
    return 1;
}

// Validation des formulaires

static void valider_init(HWND fenetre) {
    char mdp[TAILLE_TAMPON];
    char confirmation[TAILLE_TAMPON];
    char niveau[TAILLE_NIVEAU];

    if (!lire_champ(champ1, mdp)) {
        afficher_message(ROUGE, MESSAGE_ASCII);
        SetFocus(champ1);
        return;
    }
    int confirmation_valide = lire_champ(champ2, confirmation);

    if (mdp[0] == '\0') {
        afficher_message(ROUGE, L"Le mot de passe maître ne peut pas être vide.");
        SetFocus(champ1);
    } else if (!confirmation_valide || strcmp(mdp, confirmation) != 0) {
        vider_champ(champ2);
        afficher_message(ROUGE, L"Les deux mots de passe ne correspondent pas.");
        SetFocus(champ2);
    } else if (!initialiser_mdp_maitre(mdp, cle_xor, niveau)) {
        afficher_message(ROUGE, L"Impossible d'enregistrer master.txt.");
    } else {
        ouvrir_coffre(fenetre);
    }
    effacer_memoire(mdp, sizeof(mdp));
    effacer_memoire(confirmation, sizeof(confirmation));
}

static void valider_connexion(HWND fenetre) {
    char saisie[TAILLE_TAMPON];
    wchar_t texte[100];

    if (!lire_champ(champ1, saisie)) {
        afficher_message(ROUGE, L"Le mot de passe maître ne contient ni accent ni caractère spécial non latin.");
        SetFocus(champ1);
        return;
    }
    if (saisie[0] == '\0') {
        afficher_message(ROUGE, L"Saisissez votre mot de passe maître.");
        SetFocus(champ1);
        return;
    }

    int ok = tenter_connexion(saisie, cle_xor, tentative);
    effacer_memoire(saisie, sizeof(saisie));
    if (ok) {
        ouvrir_coffre(fenetre);
    } else if (tentative >= MAX_TENTATIVES) {
        actualiser_verrou(fenetre, 0);
    } else {
        vider_champ(champ1);
        swprintf(texte, 100, L"Mot de passe incorrect. %d essai(s) restant(s).", MAX_TENTATIVES - tentative);
        afficher_message(ROUGE, texte);
        tentative++;
        SetFocus(champ1);
    }
}

static void afficher_robustesse(void) {
    wchar_t texte[100];
    COLORREF couleur = decrire_robustesse(champ1, texte, 100);
    afficher_message(couleur, texte);
}

// Fenetre

HWND creer_controle(HWND fenetre, const wchar_t *classe, const wchar_t *texte,
                    DWORD style, int id, HFONT police_controle) {
    HWND controle = CreateWindowW(classe, texte, WS_CHILD | style, 0, 0, 0, 0, fenetre,
                                  (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
    SendMessageW(controle, WM_SETFONT, (WPARAM)police_controle, TRUE);
    return controle;
}

static HFONT creer_police(int taille, int epaisseur) {
    return CreateFontW(-px(taille), 0, 0, 0, epaisseur, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                       DEFAULT_PITCH, L"Segoe UI");
}

static void creer_controles(HWND fenetre) {
    DWORD style_champ = WS_BORDER | WS_TABSTOP | ES_PASSWORD | ES_AUTOHSCROLL;

    police = creer_police(16, FW_NORMAL);
    police_titre = creer_police(28, FW_SEMIBOLD);
    titre = creer_controle(fenetre, L"STATIC", L"", WS_VISIBLE | SS_CENTER, ID_TITRE, police_titre);
    etiquette1 = creer_controle(fenetre, L"STATIC", L"", 0, 0, police);
    champ1 = creer_controle(fenetre, L"EDIT", L"", style_champ, ID_CHAMP1, police);
    etiquette2 = creer_controle(fenetre, L"STATIC", L"Confirmez le mot de passe maître", 0, 0, police);
    champ2 = creer_controle(fenetre, L"EDIT", L"", style_champ, ID_CHAMP2, police);
    bouton = creer_controle(fenetre, L"BUTTON", L"", WS_TABSTOP | BS_DEFPUSHBUTTON, IDOK, police);
    message = creer_controle(fenetre, L"STATIC", L"", WS_VISIBLE | SS_CENTER, ID_MESSAGE, police);
    SendMessageW(champ1, EM_LIMITTEXT, TAILLE_TAMPON - 1, 0);
    SendMessageW(champ2, EM_LIMITTEXT, TAILLE_TAMPON - 1, 0);
}

static void ajouter_choix(HWND liste, const wchar_t *texte) {
    SendMessageW(liste, CB_ADDSTRING, 0, (LPARAM)texte);
}

static void creer_controles_coffre(HWND fenetre) {
    DWORD style_liste = WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST;

    etiquette_recherche = creer_controle(fenetre, L"STATIC", L"Rechercher", 0, 0, police);
    recherche = creer_controle(fenetre, L"EDIT", L"", WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, ID_RECHERCHE, police);
    SendMessageW(recherche, EM_LIMITTEXT, TAILLE_TAMPON - 1, 0);

    critere = creer_controle(fenetre, L"COMBOBOX", L"", style_liste, ID_CRITERE, police);
    ajouter_choix(critere, L"Site");
    ajouter_choix(critere, L"Identifiant");
    SendMessageW(critere, CB_SETCURSEL, 0, 0);

    etiquette_tri = creer_controle(fenetre, L"STATIC", L"Trier par", 0, 0, police);
    tri = creer_controle(fenetre, L"COMBOBOX", L"", style_liste, ID_TRI, police);
    ajouter_choix(tri, L"Site A-Z");
    ajouter_choix(tri, L"Robustesse");
    ajouter_choix(tri, L"Ancienneté");

    tableau = creer_controle(fenetre, WC_LISTVIEWW, L"",
                             WS_BORDER | WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_NOSORTHEADER,
                             ID_TABLEAU, police);
    SendMessageW(tableau, LVM_SETEXTENDEDLISTVIEWSTYLE, 0, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
    creer_colonnes();

    bouton_ajouter = creer_controle(fenetre, L"BUTTON", L"Ajouter", WS_TABSTOP, ID_AJOUTER, police);
    bouton_modifier = creer_controle(fenetre, L"BUTTON", L"Modifier", WS_TABSTOP, ID_MODIFIER, police);
    bouton_supprimer = creer_controle(fenetre, L"BUTTON", L"Supprimer", WS_TABSTOP, ID_SUPPRIMER, police);
    bouton_reveler = creer_controle(fenetre, L"BUTTON", L"Afficher le mot de passe", WS_TABSTOP, ID_REVELER, police);

    menu = CreateMenu();
    AppendMenuW(menu, MF_STRING, ID_AUDIT, L"Audit de sécurité");
    AppendMenuW(menu, MF_STRING, ID_OUTILS, L"Générateur et testeur");
    AppendMenuW(menu, MF_STRING, ID_EXPORTER, L"Exporter");
    AppendMenuW(menu, MF_STRING, ID_CHANGER_MAITRE, L"Mot de passe maître");
}

// Les criteres de trier_comptes vont de 1 a 3, dans l'ordre de la liste deroulante
static void appliquer_tri(void) {
    int choix = (int)SendMessageW(tri, CB_GETCURSEL, 0, 0);
    if (choix >= 0) {
        trier_comptes(head, choix + 1);
    }
    remplir_tableau();
}

static void afficher_compte_enregistre(int num, const wchar_t *action) {
    wchar_t texte[100];
    Compte *c = trouver_compte(head, num);
    if (c == NULL) {
        return;
    }
    COLORREF couleur = couleur_robustesse(c->niveau_robustesse);
    swprintf(texte, 100, L"Compte #%d %ls (robustesse : %hs).", c->num, action, c->niveau_robustesse);

    SetWindowTextW(recherche, L"");
    appliquer_tri();
    selectionner_compte(num);
    afficher_message(couleur, texte);
}

static void lancer_audit(HWND fenetre) {
    if (head == NULL) {
        afficher_message(JAUNE, L"Aucun compte dans le coffre à auditer.");
    } else {
        dialogue_audit(fenetre, &head);
    }
}

static void exporter(void) {
    wchar_t texte[100];
    int total = exporter_comptes_fichier(head);
    if (total > 0) {
        swprintf(texte, 100, L"%d compte(s) exporté(s) sans mot de passe dans export_comptes.txt.", total);
        afficher_message(VERT, texte);
    } else if (total == 0) {
        afficher_message(JAUNE, L"Aucun compte à exporter.");
    } else {
        afficher_message(ROUGE, L"Impossible d'écrire export_comptes.txt.");
    }
}

static void confirmer_suppression(HWND fenetre, const Compte *c) {
    wchar_t site[TAILLE_TAMPON];
    wchar_t question[TAILLE_TAMPON + 100];
    int num = c->num;

    vers_large(c->site, site);
    swprintf(question, TAILLE_TAMPON + 100, L"Supprimer définitivement le compte #%d (%ls) ?", num, site);
    if (MessageBoxW(fenetre, question, L"Supprimer un compte",
                    MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) == IDYES) {
        supprimer_compte_par_num(&head, num);
        remplir_tableau();
        swprintf(question, 100, L"Compte #%d supprimé.", num);
        afficher_message(GRIS, question);
    }
}

static void gerer_commande_coffre(HWND fenetre, int id, int notification) {
    Compte *c = trouver_compte(head, num_selectionne());

    if ((id == ID_RECHERCHE && notification == EN_CHANGE) ||
        (id == ID_CRITERE && notification == CBN_SELCHANGE)) {
        remplir_tableau();
    } else if (id == ID_TRI && notification == CBN_SELCHANGE) {
        appliquer_tri();
    } else if (id == ID_AJOUTER) {
        afficher_compte_enregistre(dialogue_compte(fenetre, &head, 0, NULL), L"ajouté");
    } else if (id == ID_MODIFIER && c != NULL) {
        afficher_compte_enregistre(dialogue_compte(fenetre, &head, c->num, NULL), L"modifié");
    } else if (id == ID_SUPPRIMER && c != NULL) {
        confirmer_suppression(fenetre, c);
    } else if (id == ID_REVELER && c != NULL) {
        dialogue_reveler(fenetre, c);
    } else if (id == ID_AUDIT) {
        lancer_audit(fenetre);
    } else if (id == ID_OUTILS) {
        afficher_compte_enregistre(dialogue_outils(fenetre, &head), L"ajouté");
    } else if (id == ID_EXPORTER) {
        exporter();
    } else if (id == ID_CHANGER_MAITRE && dialogue_changer_maitre(fenetre, &head, cle_xor)) {
        afficher_message(VERT, L"Mot de passe maître modifié et coffre rechiffré.");
    }
}

static LRESULT CALLBACK gerer_message(HWND fenetre, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE:
            creer_controles(fenetre);
            creer_controles_coffre(fenetre);
            premier_ecran(fenetre);
            return 0;
        case WM_SIZE:
            if (wParam != SIZE_MINIMIZED) {
                placer_controles(LOWORD(lParam), HIWORD(lParam));
            }
            return 0;
        case WM_GETMINMAXINFO:
            ((MINMAXINFO *)lParam)->ptMinTrackSize.x = px(LARGEUR_MIN);
            ((MINMAXINFO *)lParam)->ptMinTrackSize.y = px(HAUTEUR_MIN);
            return 0;
        case WM_SETFOCUS:
            if (ecran == ECRAN_INIT || ecran == ECRAN_CONNEXION) {
                SetFocus(champ1);
            } else if (ecran == ECRAN_COFFRE) {
                SetFocus(recherche);
            }
            return 0;
        case WM_TIMER:
            actualiser_verrou(fenetre, 0);
            return 0;
        case WM_COMMAND:
            if (LOWORD(wParam) == IDOK && ecran == ECRAN_INIT) {
                valider_init(fenetre);
            } else if (LOWORD(wParam) == IDOK && ecran == ECRAN_CONNEXION) {
                valider_connexion(fenetre);
            } else if (LOWORD(wParam) == ID_CHAMP1 && HIWORD(wParam) == EN_CHANGE && ecran == ECRAN_INIT) {
                afficher_robustesse();
            } else if (ecran == ECRAN_COFFRE) {
                gerer_commande_coffre(fenetre, LOWORD(wParam), HIWORD(wParam));
            }
            return 0;
        case WM_NOTIFY:
            if (((NMHDR *)lParam)->hwndFrom == tableau && ((NMHDR *)lParam)->code == (UINT)NM_CUSTOMDRAW) {
                return dessiner_tableau((NMLVCUSTOMDRAW *)lParam);
            }
            if (((NMHDR *)lParam)->hwndFrom == tableau && ((NMHDR *)lParam)->code == (UINT)LVN_ITEMCHANGED) {
                actualiser_boutons();
            }
            return DefWindowProcW(fenetre, msg, wParam, lParam);
        case WM_CTLCOLORSTATIC:
            SetBkMode((HDC)wParam, TRANSPARENT);
            if ((HWND)lParam == message) {
                SetTextColor((HDC)wParam, couleur_message);
            }
            return (LRESULT)GetSysColorBrush(COLOR_WINDOW);
        case WM_CLOSE:
            // Fenetre desactivee : une fenetre modale est ouverte et utilise encore le coffre
            if (IsWindowEnabled(fenetre) && fermer_coffre(fenetre)) {
                DestroyWindow(fenetre);
            }
            return 0;
        case WM_ENDSESSION:
            if (wParam) {
                fermer_coffre(fenetre);
            }
            return 0;
        case WM_DESTROY:
            SetMenu(fenetre, NULL);
            DestroyMenu(menu);
            DeleteObject(police);
            DeleteObject(police_titre);
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(fenetre, msg, wParam, lParam);
    }
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE precedente, LPSTR arguments, int affichage) {
    (void)precedente;
    (void)arguments;

    srand((unsigned int)time(NULL));
    SetProcessDPIAware();
    INITCOMMONCONTROLSEX controles = {sizeof(controles), ICC_LISTVIEW_CLASSES};
    InitCommonControlsEx(&controles);

    WNDCLASSW classe = {0};
    classe.lpfnWndProc = gerer_message;
    classe.hInstance = instance;
    classe.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    classe.hCursor = LoadCursor(NULL, IDC_ARROW);
    classe.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    classe.lpszClassName = CLASSE_FENETRE;
    if (!RegisterClassW(&classe)) {
        return 1;
    }

    HWND fenetre = CreateWindowW(CLASSE_FENETRE, TITRE_FENETRE, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                                 CW_USEDEFAULT, CW_USEDEFAULT, px(LARGEUR_FENETRE), px(HAUTEUR_FENETRE),
                                 NULL, NULL, instance, NULL);
    if (fenetre == NULL) {
        return 1;
    }
    ShowWindow(fenetre, affichage);
    UpdateWindow(fenetre);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (!IsDialogMessageW(fenetre, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    return (int)msg.wParam;
}
