#ifndef GUI_H
#define GUI_H

#include <windows.h>

#include "backend.h"

#define ROUGE RGB(192, 32, 32)
#define JAUNE RGB(166, 110, 0)
#define CYAN RGB(0, 120, 150)
#define VERT RGB(24, 128, 56)
#define GRIS RGB(90, 90, 90)

#define MESSAGE_ASCII L"Utilisez uniquement des lettres sans accent, des chiffres et des symboles courants."

extern HFONT police;

// Outils communs (gui_main.c)
int px(int taille);
HWND creer_controle(HWND fenetre, const wchar_t *classe, const wchar_t *texte,
                    DWORD style, int id, HFONT police_controle);
int lire_champ(HWND champ, char *buffer);
void vider_champ(HWND champ);
void vers_large(const char *texte, wchar_t *large);
COLORREF couleur_robustesse(const char *niveau);
COLORREF decrire_robustesse(HWND champ, wchar_t *texte, size_t taille);

// Fenetres modales (gui_dialogues.c)
int dialogue_compte(HWND parent, Compte **head, int num, const char *mdp_genere);
void dialogue_reveler(HWND parent, const Compte *c);
void dialogue_audit(HWND parent, Compte **head);
int dialogue_outils(HWND parent, Compte **head);
int dialogue_changer_maitre(HWND parent, Compte **head, unsigned char *cle_xor);

#endif
