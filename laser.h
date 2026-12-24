// Le laser des menus : la main vise le panneau, la souris de Windows va au point vise, la gachette clique, le stick de cette main fait defiler.
// Seulement quand un menu est ouvert : en partie, le jeu capture la souris (SDL_Window +0x48, bit 0x8000 = mode relatif).
#pragma once
#include <windows.h>
#include "tete.h"
#include "image.h"
namespace laser {
static volatile LONG g_actif = 1, g_menu = 0; static volatile LONGLONG g_menuMs = 0;   // ecrits par le jeu a chaque image
inline bool Menu() { return g_actif && g_menu && GetTickCount64() - (ULONGLONG)g_menuMs < 700; }
// Le rayon o + d*k touche-t-il le panneau ? u, v : 0 a 1 depuis le coin haut gauche.
inline bool Vise(const image::Coins& c, tete::V o, tete::V d, double& u, double& v, tete::V& ou) {
    const auto moins = [](tete::V a, tete::V b) { return tete::V{ a.x - b.x, a.y - b.y, a.z - b.z }; }; const auto pt = [](tete::V a, tete::V b) { return a.x*b.x + a.y*b.y + a.z*b.z; };
    const tete::V a = moins(c.p[1], c.p[0]), b = moins(c.p[2], c.p[0]), n = { a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x }; const double e = pt(n, d); if (fabs(e) < 1e-9) return false;
    const double k = pt(n, moins(c.p[0], o)) / e; if (!(k > .05 && k < 50)) return false;
    ou = { o.x + d.x*k, o.y + d.y*k, o.z + d.z*k }; const tete::V r = moins(ou, c.p[0]); u = pt(r, a) / pt(a, a); v = pt(r, b) / pt(b, b); return u >= 0 && u <= 1 && v >= 0 && v <= 1;
}
struct Rayon { bool touche; double u, v, gachette; };
struct Ordre { int main; bool bouge, baisse, leve; double u, v; };   // main : celle qui vise, -1 = aucune
struct Etat { int main = 1; bool appuie = false, gach[2] = {}, avale[2] = {}, suit = false, glisse = false; double u = 0, v = 0, pu = 0, pv = 0; };
// Une main a la fois ; appuyer avec l'autre main lui donne le laser. Rien d'autre que ses parametres : verifiable hors du jeu.
inline Ordre Pointe(Etat& s, bool menu, const Rayon r[2]) {
    Ordre o = { -1 }; bool coup[2];
    for (int i = 0; i < 2; i++) { const bool g = r[i].gachette > (s.gach[i] ? .3 : .6); coup[i] = g && !s.gach[i]; s.gach[i] = g; if (menu && r[i].touche) s.avale[i] = true; else if (r[i].gachette < .15) s.avale[i] = false; }   // avale : cette gachette ne va pas au jeu, jusqu'a ce qu'on la lache
    const int a = s.main, b = 1 - a;
    if (!s.appuie && menu && r[b].touche && (coup[b] || !r[a].touche)) { s.main = b; s.suit = false; }
    const Rayon& q = r[s.main];
    if (!menu || !q.touche) { if (s.appuie) { o.leve = true; s.appuie = false; } s.suit = false; o.u = s.u; o.v = s.v; return o; }
    o.main = s.main;
    if (!s.suit) { s.u = q.u; s.v = q.v; s.suit = true; }
    else if (!s.appuie || s.glisse) { const double k = fmax(.12, fmin(1, hypot(q.u - s.u, q.v - s.v) / .03)); s.u += (q.u - s.u) * k; s.v += (q.v - s.v) * k; }   // lent = tres stable, vite = tout de suite
    else if (hypot(q.u - s.pu, q.v - s.pv) > .015) s.glisse = true;   // appuyer fait bouger la main : on ne glisse que si elle part vraiment
    if (coup[s.main] && !s.appuie) { s.appuie = o.baisse = true; s.glisse = false; s.pu = q.u; s.pv = q.v; }
    if (!s.gach[s.main] && s.appuie) { s.appuie = false; o.leve = true; }
    o.bouge = true; o.u = s.u; o.v = s.v; return o;
}
// ---- la souris de Windows, seulement au-dessus de la fenetre du jeu
struct Souris {
    HWND f = 0; POINT avant = { -9999, -9999 }; bool bas = false; double roule = 0; int clics = 0, refus = 0;
    static void Envoie(DWORD quoi, LONG x = 0, LONG y = 0, DWORD d = 0) { INPUT e = {}; e.type = INPUT_MOUSE; e.mi.dx = x; e.mi.dy = y; e.mi.mouseData = d; e.mi.dwFlags = quoi; SendInput(1, &e, sizeof e); }
    void Lache() { if (bas) { Envoie(MOUSEEVENTF_LEFTUP); bas = false; } }
    void Fais(const Ordre& o, double defile) {
        if (o.leve) Lache(); if (!o.bouge) { roule = 0; avant = { -9999, -9999 }; return; }
        if (!f || !IsWindow(f)) f = image::Fenetre(); RECT r; if (!f || !GetClientRect(f, &r) || r.right < 2 || r.bottom < 2) return;
        POINT p = { (LONG)(o.u * (r.right - 1) + .5), (LONG)(o.v * (r.bottom - 1) + .5) }; ClientToScreen(f, &p);
        const HWND w = WindowFromPoint(p); if (!bas && (!w || GetAncestor(w, GA_ROOT) != f)) { refus++; return; }   // une autre fenetre est devant : ne pas cliquer dedans
        const LONG X = GetSystemMetrics(SM_XVIRTUALSCREEN), Y = GetSystemMetrics(SM_YVIRTUALSCREEN), L = GetSystemMetrics(SM_CXVIRTUALSCREEN), H = GetSystemMetrics(SM_CYVIRTUALSCREEN);
        if (abs(p.x - avant.x) + abs(p.y - avant.y) > 1 || o.baisse) { avant = p; Envoie(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK, (LONG)(((p.x - X) * 65536.0 + 32768) / L), (LONG)(((p.y - Y) * 65536.0 + 32768) / H)); }
        if (o.baisse && !bas) { Envoie(MOUSEEVENTF_LEFTDOWN); bas = true; clics++; }
        roule += defile; if (fabs(roule) >= 1) { const int n = (int)roule; roule -= n; Envoie(MOUSEEVENTF_WHEEL, 0, 0, (DWORD)(n * WHEEL_DELTA)); }
    }
};
// Un trait mince de a vers b, tourne vers l'oeil.
inline image::Coins Trait(tete::V a, tete::V b, tete::V oeil, double large) {
    const tete::V d = { b.x-a.x, b.y-a.y, b.z-a.z }, e = { oeil.x-a.x, oeil.y-a.y, oeil.z-a.z }; tete::V n = { d.y*e.z - d.z*e.y, d.z*e.x - d.x*e.z, d.x*e.y - d.y*e.x }; double l = sqrt(n.x*n.x + n.y*n.y + n.z*n.z); l = l > 1e-9 ? large / l : 0; n = { n.x*l, n.y*l, n.z*l };
    return { { { a.x-n.x, a.y-n.y, a.z-n.z }, { a.x+n.x, a.y+n.y, a.z+n.z }, { b.x-n.x, b.y-n.y, b.z-n.z }, { b.x+n.x, b.y+n.y, b.z+n.z } } };
}
}
