// Les manettes Oculus Touch : lues par OpenXR (fil du casque), donnees au jeu comme une manette Xbox (fil du jeu).
// Le jeu contient le pilote de manette virtuelle de SDL 3.4 : on lui attache une manette de plus, sans logiciel a installer.
//   +0x14704B0(desc) = SDL_AttachVirtualJoystick   +0x1470580(id) = SDL_DetachVirtualJoystick
//   +0x1470780(joystick, axe, valeur) = SDL_SetJoystickVirtualAxis   +0x1470B50(joystick, bouton, enfonce) = SDL_SetJoystickVirtualButton
//   +0x22AD1B0 = liste des manettes virtuelles : id +0, joystick ouvert +0x100, suivante +0x108 ; joystick +0x148 = retour vers la liste.
// Leviers : dans une machine a leviers, serrer la poignee (bouton du majeur) = tenir le levier de ce cote. Le point ou l'on serre est le neutre ;
//   avancer, reculer ou deplacer la main le pousse. Lacher = neutre.
#pragma once
#include <windows.h>
#include <stdint.h>
#include <math.h>
#include <string.h>
#include "tete.h"
#include "journal.h"
namespace manettes {
enum Bouton { A = 0, B, X, Y, BACK, GUIDE, START, LS, RS, LB, RB, HAUT, BAS, GAUCHE, DROITE, NB };   // l'ordre de SDL
enum Contexte { LEVIER_G = 1, LEVIER_D = 2, AVEC_LB = 4 };   // ce que la main gauche, la main droite tiennent ; LB tenu avec le levier droit
struct Main { bool active, place; double x, y, gachette, poignee; bool clic, bas, haut, menu; tete::V p; };   // bas, haut : X et Y a gauche, A et B a droite
struct Brut { Main m[2]; tete::M cap; };                    // cap : droit devant, au dernier recentrage
struct Pad { double axe[6]; uint32_t boutons; bool tient[2], prise[2]; };   // LS x, LS y, RS x, RS y (bas = +), LT, RT
struct Memoire { bool tient[2], clic, croix, menu, long_; double clicMs, menuMs, finClic, finMenu; tete::V ancre[2]; };
static const double MORT = .012;                            // la main tremble : le premier centimetre ne compte pas
static volatile LONG g_course = 8;                          // cm de la main pour pousser un levier a fond
static volatile LONG g_ctx = 0; static volatile LONGLONG g_ctxMs = 0;

inline double Pousse(double d, double course) { const double a = fabs(d) - MORT; return a <= 0 ? 0 : (d < 0 ? -1 : 1) * fmin(a / (course - MORT), 1); }
// Des manettes Touch a la manette Xbox. t en millisecondes. Rien d'autre que ses parametres : verifiable hors du jeu.
inline Pad Traduit(const Brut& b, int ctx, double course, Memoire& s, double t) {
    Pad p = {}; const Main &g = b.m[0], &d = b.m[1]; const auto met = [&](int k, bool oui) { if (oui) p.boutons |= 1u << k; };
    for (int i = 0; i < 2; i++) {
        const Main& m = b.m[i]; const bool levier = (ctx >> i) & 1, avant = s.tient[i]; double x = m.active ? m.x : 0, y = m.active ? -m.y : 0;
        s.tient[i] = m.active && levier && m.poignee > (avant ? .4 : .7);
        if (s.tient[i] && !avant) { if (m.place) { s.ancre[i] = m.p; p.prise[i] = true; } else s.tient[i] = false; }   // main pas vue : on attend de la voir
        if (s.tient[i] && m.place) {
            const tete::V e = tete::Mul(tete::Inv(b.cap), tete::V{ m.p.x - s.ancre[i].x, m.p.y - s.ancre[i].y, m.p.z - s.ancre[i].z });
            x += Pousse(e.x, course); y += Pousse(e.z, course);   // z vers l'arriere = tirer le levier = stick vers le bas
        }
        p.tient[i] = s.tient[i]; p.axe[2 * i] = tete::Borne(x, 1); p.axe[2 * i + 1] = tete::Borne(y, 1);
        p.axe[4 + i] = m.active ? fmax(0, fmin(m.gachette, 1)) : 0;
        if (m.active && !levier) met(i ? RB : LB, m.poignee > .6);
    }
    if (s.tient[1] && (ctx & AVEC_LB)) met(LB, true);
    if (g.active) { met(X, g.bas); met(Y, g.haut); } if (d.active) { met(A, d.bas); met(B, d.haut); met(RS, d.clic); }
    // Clic gauche tenu + stick droit = la croix. Un coup bref = LS en le relachant ; tenu sans la croix = LS tenu.
    const bool c = g.active && g.clic;
    if (c && !s.clic) { s.clicMs = t; s.croix = false; }
    if (c) {
        const double x = p.axe[2], y = p.axe[3];
        if (!s.tient[1] && fmax(fabs(x), fabs(y)) > .6) { s.croix = true; if (fabs(y) >= fabs(x)) met(y < 0 ? HAUT : BAS, true); else met(x < 0 ? GAUCHE : DROITE, true); }
        if (!s.tient[1] && (s.croix || fmax(fabs(x), fabs(y)) > .3)) p.axe[2] = p.axe[3] = 0;
        met(LS, !s.croix && t - s.clicMs > 300);
    } else if (s.clic && !s.croix && t - s.clicMs <= 300 && g.active) s.finClic = t + 90;
    met(LS, t < s.finClic); s.clic = c;
    // Menu : un coup = Start, tenu une demi-seconde = Back
    const bool n = g.active && g.menu;
    if (n && !s.menu) { s.menuMs = t; s.long_ = false; }
    if (n && t - s.menuMs >= 500) { s.long_ = true; met(BACK, true); }
    if (!n && s.menu && !s.long_ && g.active) s.finMenu = t + 90;
    met(START, t < s.finMenu); s.menu = n;
    return p;
}
inline int16_t Axe(double v) { return (int16_t)lround(tete::Borne(v, 1) * 32767); }
inline int16_t Gachette(double v) { return (int16_t)(lround(fmax(0, fmin(v, 1)) * 65535) - 32768); }

// ---- entre les deux fils
static SRWLOCK g_v = SRWLOCK_INIT; static Pad g_pad = {}; static double g_quand = -1e9; static volatile LONG g_vues = 0, g_vib = 0, g_actif = 1;
inline void Donne(const Pad& p, double t) { AcquireSRWLockExclusive(&g_v); g_pad = p; g_quand = t; ReleaseSRWLockExclusive(&g_v); }
inline Pad Prends(double t) { AcquireSRWLockShared(&g_v); Pad p = g_pad; const bool vieux = t - g_quand > 300; ReleaseSRWLockShared(&g_v); return vieux ? Pad{} : p; }   // casque fige : tout au neutre

// ---- cote jeu
#pragma pack(push, 8)
struct Desc { uint32_t version; uint16_t type, vide, vendeur, produit, axes, boutons, boules, croix, surfaces, capteurs, vide2[2]; uint32_t masqueB, masqueA; const char* nom; const void *surf, *capt; void* moi;
    void (__cdecl* maj)(void*); void* joueur; bool (__cdecl* vibre)(void*, uint16_t, uint16_t); void *vibreG, *led, *effet, *capteur, *fin; };
#pragma pack(pop)
static_assert(sizeof(Desc) == 0x88, "SDL_VirtualJoystickDesc");
struct Sdl { uint32_t (*attache)(const Desc*); bool (*detache)(uint32_t); bool (*axe)(void*, int, int16_t); bool (*bouton)(void*, int, bool); uint8_t** liste; };
static Sdl J = {}; static uint32_t g_id = 0; static bool g_mort = false; static double g_ne = 0; static int g_maj = 0;
static double Ms() { static LARGE_INTEGER f = [] { LARGE_INTEGER x; QueryPerformanceFrequency(&x); return x; }(); LARGE_INTEGER n; QueryPerformanceCounter(&n); return n.QuadPart * 1000.0 / f.QuadPart; }
static void* Ouvert() {                                     // la manette ouverte par le jeu ; 0 si la memoire n'est pas comme prevu
    uint8_t* h = *J.liste; for (int i = 0; h && i < 32; i++, h = *(uint8_t**)(h + 0x108)) if (*(uint32_t*)h == g_id) { uint8_t* j = *(uint8_t**)(h + 0x100); return j && *(uint8_t**)(j + 0x148) == h ? j : 0; }
    return 0;
}
static void __cdecl Maj(void*) {                            // appelee par le jeu quand il lit ses manettes
    __try {
        void* j = g_mort || !g_id ? 0 : Ouvert(); if (!j) return;
        const double t = Ms(); const Pad p = Prends(t); if (!g_maj++) g_ne = t;
        for (int i = 0; i < 4; i++) J.axe(j, i, Axe(p.axe[i])); J.axe(j, 4, Gachette(p.axe[4])); J.axe(j, 5, Gachette(p.axe[5]));
        // le jeu lit la derniere manette dont on a presse un bouton : un coup de Guide, sans effet, au depart
        const bool guide = t - g_ne > 700 && t - g_ne < 850; for (int i = 0; i < NB; i++) J.bouton(j, i, ((p.boutons >> i) & 1) || (i == GUIDE && guide));
    } __except (EXCEPTION_EXECUTE_HANDLER) { g_mort = true; }
}
static bool __cdecl Vibre(void*, uint16_t bas, uint16_t haut) { InterlockedExchange(&g_vib, bas > haut ? bas : haut); return true; }
static void Jeu(bool ok) {                                  // une fois par image, dans le fil du jeu
    if (!J.attache) return;
    __try {
        static bool dit = false; if (g_mort && !dit) { dit = true; journal::Ecrit("manettes : faute, arretees"); }
        const bool veut = ok && g_actif && g_vues && !g_mort;
        if (veut && !g_id) {
            static Desc d; d = {}; d.version = sizeof d; d.type = 1; d.vendeur = 0x2833; d.produit = 0x5654; d.axes = 6; d.boutons = NB; d.nom = "Oculus Touch (Dirt Town VR)"; d.maj = Maj; d.vibre = Vibre;
            g_maj = 0; g_id = J.attache(&d); journal::Ecrit(g_id ? "manettes : fausse manette Xbox attachee, numero %u" : "manettes : le jeu refuse la fausse manette (%u)", g_id); if (!g_id) g_mort = true;
        } else if (!veut && g_id) { const uint32_t i = g_id; g_id = 0; g_vib = 0; J.detache(i); journal::Ecrit("manettes : fausse manette detachee"); }
    } __except (EXCEPTION_EXECUTE_HANDLER) { g_mort = true; g_id = 0; }
}

// Le levier droit va-t-il sur "LB + stick droit" (comme le jeu d'origine) ou sur le stick droit seul (choix du joueur dans ses commandes) ?
inline bool SansLB(const char* toml, const char* section) {
    char s[64]; snprintf(s, sizeof s, "[%s]", section); const char* p = strstr(toml, s); if (!p) return false;
    const char* fin = strstr(p + 1, "\n["); p = strstr(p, "\npad = "); if (!p || (fin && p > fin)) return false;
    char v[64] = ""; int n = 0; for (p += 8; *p && *p != '\'' && *p != '"' && *p != '\n' && n < 63; p++) v[n++] = *p; v[n] = 0;
    return strstr(v, "RS ") && !strchr(v, '+');
}
inline int ContexteDe(const char* nom, const char* toml, int lb) {   // lb : -1 = d'apres les commandes du joueur
    if (strstr(nom, "excavator")) return LEVIER_G | LEVIER_D | (lb == 1 ? AVEC_LB : 0);
    const bool bull = strstr(nom, "dozer") != 0; if (!bull && !strstr(nom, "loader")) return 0;
    const bool avec = lb >= 0 ? lb != 0 : !SansLB(toml, bull ? "dozer.lift" : "loader.lift");
    return (bull ? LEVIER_G | LEVIER_D : LEVIER_D) | (avec ? AVEC_LB : 0);
}
}
