#include <windows.h>
#include <stdlib.h>
#include <time.h>

#include "headers/backend.h"

#define CLASSE_FENETRE "GestionnaireMotsDePasse"
#define TITRE_FENETRE "Gestionnaire de mots de passe"
#define LARGEUR_FENETRE 900
#define HAUTEUR_FENETRE 600

static HFONT police;
static HWND texte_accueil;

// Adapte une taille a l'echelle d'affichage de Windows (100 %, 125 %, 150 %...)
static int px(int taille) {
    HDC ecran = GetDC(NULL);
    int dpi = GetDeviceCaps(ecran, LOGPIXELSX);
    ReleaseDC(NULL, ecran);
    return MulDiv(taille, dpi, 96);
}

static void creer_accueil(HWND fenetre) {
    police = CreateFontA(-px(20), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                         OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                         DEFAULT_PITCH, "Segoe UI");
    texte_accueil = CreateWindowA("STATIC", TITRE_FENETRE,
                                  WS_CHILD | WS_VISIBLE | SS_CENTER | SS_CENTERIMAGE,
                                  0, 0, 0, 0, fenetre, NULL, GetModuleHandleA(NULL), NULL);
    SendMessageA(texte_accueil, WM_SETFONT, (WPARAM)police, TRUE);
}

static LRESULT CALLBACK gerer_message(HWND fenetre, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_CREATE:
            creer_accueil(fenetre);
            return 0;
        case WM_SIZE:
            MoveWindow(texte_accueil, 0, 0, LOWORD(lParam), HIWORD(lParam), TRUE);
            return 0;
        case WM_CTLCOLORSTATIC:
            SetBkMode((HDC)wParam, TRANSPARENT);
            return (LRESULT)GetSysColorBrush(COLOR_WINDOW);
        case WM_CLOSE:
            DestroyWindow(fenetre);
            return 0;
        case WM_DESTROY:
            DeleteObject(police);
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcA(fenetre, message, wParam, lParam);
    }
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE precedente, LPSTR arguments, int affichage) {
    (void)precedente;
    (void)arguments;

    srand((unsigned int)time(NULL));
    SetProcessDPIAware();

    WNDCLASSA classe = {0};
    classe.lpfnWndProc = gerer_message;
    classe.hInstance = instance;
    classe.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    classe.hCursor = LoadCursor(NULL, IDC_ARROW);
    classe.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    classe.lpszClassName = CLASSE_FENETRE;
    if (!RegisterClassA(&classe)) {
        return 1;
    }

    HWND fenetre = CreateWindowA(CLASSE_FENETRE, TITRE_FENETRE, WS_OVERLAPPEDWINDOW,
                                 CW_USEDEFAULT, CW_USEDEFAULT, px(LARGEUR_FENETRE), px(HAUTEUR_FENETRE),
                                 NULL, NULL, instance, NULL);
    if (fenetre == NULL) {
        return 1;
    }
    ShowWindow(fenetre, affichage);
    UpdateWindow(fenetre);

    MSG message;
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    return (int)message.wParam;
}
