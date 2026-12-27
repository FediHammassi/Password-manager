#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "headers/backend.h"

#define CLASSE_FENETRE L"GestionnaireMotsDePasse"
#define TITRE_FENETRE L"Gestionnaire de mots de passe"
#define LARGEUR_FENETRE 900
#define HAUTEUR_FENETRE 600

#define ID_CHAMP1 101
#define ID_CHAMP2 102
#define ID_MESSAGE 103
#define ID_TITRE 104
#define ID_MINUTEUR 1

#define ROUGE RGB(192, 32, 32)
#define JAUNE RGB(166, 110, 0)
#define CYAN RGB(0, 120, 150)
#define VERT RGB(24, 128, 56)
#define GRIS RGB(90, 90, 90)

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

static HFONT police, police_titre;
static HWND titre, etiquette1, champ1, etiquette2, champ2, bouton, message;
static COLORREF couleur_message = GRIS;

// Adapte une taille a l'echelle d'affichage de Windows (100 %, 125 %, 150 %...)
static int px(int taille) {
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

static COLORREF couleur_robustesse(const char *niveau) {
    if (strcmp(niveau, "Tres fort") == 0) return VERT;
    if (strcmp(niveau, "Fort") == 0) return CYAN;
    if (strcmp(niveau, "Moyen") == 0) return JAUNE;
    return ROUGE;
}

// Champs de mot de passe

// Retourne 0 si le texte contient un caractere impossible a saisir dans la console
static int lire_champ(HWND champ, char *buffer) {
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
static void vider_champ(HWND champ) {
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
            SetWindowTextW(titre, L"Coffre ouvert");
            afficher_champs(0, L"", L"");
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
    wchar_t texte[100];
    int total = 0;

    if (!charger_donnees(&head, cle_xor)) {
        vider_coffre(&head);
        effacer_memoire(cle_xor, sizeof(cle_xor));
        afficher_ecran(fenetre, ECRAN_ERREUR);
        afficher_message(ROUGE, L"Le coffre n'a pas pu être chargé. Le fichier coffre.txt n'a pas été modifié.");
        return;
    }
    coffre_ouvert = 1;
    for (Compte *c = head; c != NULL; c = c->next) {
        total++;
    }
    afficher_ecran(fenetre, ECRAN_COFFRE);
    swprintf(texte, 100, L"%d compte(s) dans le coffre.", total);
    afficher_message(GRIS, texte);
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
        afficher_message(ROUGE, L"Utilisez uniquement des lettres sans accent, des chiffres et des symboles courants.");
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
    char mdp[TAILLE_TAMPON];
    wchar_t texte[100];
    Evaluation ev;

    if (!lire_champ(champ1, mdp)) {
        afficher_message(ROUGE, L"Utilisez uniquement des lettres sans accent, des chiffres et des symboles courants.");
        return;
    }
    if (mdp[0] == '\0') {
        afficher_message(GRIS, L"");
        return;
    }
    analyser_mot_de_passe(mdp, &ev);
    effacer_memoire(mdp, sizeof(mdp));
    swprintf(texte, 100, L"Robustesse : %hs (%d/100)", ev.niveau, ev.score);
    afficher_message(couleur_robustesse(ev.niveau), texte);
}

// Fenetre

static HWND creer_controle(HWND fenetre, const wchar_t *classe, const wchar_t *texte,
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

static LRESULT CALLBACK gerer_message(HWND fenetre, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE:
            creer_controles(fenetre);
            premier_ecran(fenetre);
            return 0;
        case WM_SIZE:
            placer_controles(LOWORD(lParam), HIWORD(lParam));
            return 0;
        case WM_SETFOCUS:
            if (ecran == ECRAN_INIT || ecran == ECRAN_CONNEXION) {
                SetFocus(champ1);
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
            }
            return 0;
        case WM_CTLCOLORSTATIC:
            SetBkMode((HDC)wParam, TRANSPARENT);
            if ((HWND)lParam == message) {
                SetTextColor((HDC)wParam, couleur_message);
            }
            return (LRESULT)GetSysColorBrush(COLOR_WINDOW);
        case WM_CLOSE:
            if (fermer_coffre(fenetre)) {
                DestroyWindow(fenetre);
            }
            return 0;
        case WM_ENDSESSION:
            if (wParam) {
                fermer_coffre(fenetre);
            }
            return 0;
        case WM_DESTROY:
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
