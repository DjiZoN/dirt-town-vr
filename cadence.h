// La vitesse du jeu en VR. Sans casque, le jeu attend l'ecran du portable (60 Hz) : une image de 17 a 33 ms le fait tomber pile a 30.
// Avec le casque : plus d'attente de l'ecran (SDL "immediate" ; "mailbox" restait colle a 30 dans la v0.6.6), et une limite a nous pour laisser de la place au casque sur la carte graphique.
#pragma once
#include <stdint.h>
namespace cadence {
typedef bool (*ModeFn)(void* appareil, void* fenetre, int couleurs, int mode);   // SDL_SetGPUSwapchainParameters ; 0 = attend l'ecran, 1 = n'attend pas, 2 = n'attend presque pas
static ModeFn g_change = 0; static int g_mode = 0, g_limite = 45; static bool g_rate = false; static double g_suivante = 0, g_ips = 0, g_derniere = 0;
inline void Regle(void* aff, void* fenetre, bool vr) {
    const int m = vr ? 1 : 0; if (m == (g_mode ? 1 : 0) || g_rate || !g_change || !aff || !fenetre) return;
    if (g_change(*(void**)aff, fenetre, 0, m)) g_mode = m; else if (m && g_change(*(void**)aff, fenetre, 0, 2)) g_mode = 2; else g_rate = true;
}
// Est-ce l'heure de l'image suivante ? Un retard n'est pas rattrape : pas de rafale apres un accroc.
inline bool Heure(double ms) { return !g_mode || ms >= g_suivante; }
inline void Faite(double ms) {
    const double p = 1000.0 / g_limite; g_suivante = ms > g_suivante + p ? ms + p : g_suivante + p;
    if (g_derniere && ms > g_derniere && ms < g_derniere + 1000) g_ips = g_ips ? g_ips * .95 + 50 / (ms - g_derniere) : 1000 / (ms - g_derniere); g_derniere = ms;
}
}
