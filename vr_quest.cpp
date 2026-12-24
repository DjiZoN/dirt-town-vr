// Le coeur (coeur\vr_coeur.dll) : rechargeable pendant que le jeu tourne. L'accroche au jeu est dans socle.cpp.
// vr_quest 0.8.1 - essai VR pour Dirt Town : la tete du casque (Quest par OpenXR) bouge la vue.
// L'image du jeu est aussi envoyee dans le casque (image.h). En solo seulement. Des que le casque suit (ou en mode immersif) :
//   dans une machine : vue cabine forcee ; a pied et en moto : vue a la premiere personne.
// Le casque se connecte tout seul quand SteamVR roule deja ; le mod n'ouvre jamais SteamVR de lui-meme.
// Touche "immersif" (Maj+Suppr) : allume ou eteint ces memes vues sans casque ; la souris tourne la vue. Le casque prend sa place s'il arrive.
// Touche "casque" (Suppr) : un coup = connecter, puis recentrer ; tenue 1 seconde = debrancher.
//
// Jeu 8bc760ee0dcf. L'appel dirttown.exe+0x973FA7 -> +0x946BB0 met la camera a jour, une fois par image.
// Bloc camera (r8, aussi site+0x35CC0) :
//   +0x00 position x y z (double)   +0x20 cap (rad)   +0x24 pente (rad)   +0x28 angle de vue (deg)
//   +0x2C roulis (rad)              +0x30 plan proche (m) : 0,05 en cabine, 0,30 dehors
// Bloc de conduite de la vue (r9) : +0x180 pente du regard a la souris dans la cabine (rad).
//   +0x00 mode : 0 = derriere, 1 = cabine, 2 = libre. Le jeu refuse 1 tout seul s'il n'y a pas de cabine.
// +0xE8A8C0(sortie, site, 0, 0) dit ce que la camera suit (lecture seule) : +0x00 genre (1 machine, 2 chute, 3 a pied),
//   +0x20 point suivi (double ; a pied : 92 % de la taille du bonhomme, donc ses yeux), +0xC0 a une cabine,
//   +0xE0 oeil de la machine (double), +0x100 devant de l'oeil (float).
// +0x624250 pose le squelette d'un bonhomme assis (appels +0xE87FFC et +0xEAFA4C). 8e parametre : repere du squelette (axes float
//   +0x00 +0x10 +0x20, position double +0x40) ; 9e : cacher la tete, comme dans une cabine ; 10e : sortie, ses yeux dans ce repere.
// Genre 2 (chute) couvre aussi embarquer et debarquer de la moto (minuteries +0x1408 et +0x142C de la moto). +0xD0D3A0(site, machine) = la moto, 0 si
//   c'est une autre machine. +0xD14420(site, bonhomme) = son etat ; +0x195C = geste en cours, 3 et 4 = il se releve apres une chute.
// +0xB83820() = options du joueur : +0xD8 et +0xD9 = la vue cabine suit le godet (chargeuse, pelle).
// On change la vue APRES la mise a jour du jeu, et on la remet avant la suivante : rien ne s'accumule.
// Ne pas s'abonner a "camera" ni "cab_screen" : le loader prendrait ce meme appel et refuserait HookCall.
#include "sdk/modloader.h"
#include "casque.h"
#include "cadence.h"
#include <share.h>
#include "coeur.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <tlhelp32.h>
#include <string>

static const char* const MOD = "vr_quest";
static const char* const JEU = "8bc760ee0dcf";
static const uint32_t CAMERA = 0x35CC0, CONDUITE = 0x35800, CIBLE = 0xE8A8C0, OPTIONS = 0xB83820;
static const float RAD = 57.2957795f;
static const int LIGNES_MAX = 900;                        // le journal ne grossit pas sans fin

using coeur::CamFn; using coeur::PoseFn;
typedef void* (*CibleFn)(void* sortie, uintptr_t site, uintptr_t machine, int autre);
struct Vue { double p[3]; float a[5]; float vide = 0; };                  // position ; cap, pente, angle de vue, roulis, plan proche
enum Genre { RIEN, CABINE, MOTO, PIED, CHUTE };
struct Cible { Genre genre; double oeil[3]; double cap; tete::M axes; };   // axes : colonnes droite, haut, devant de la machine
static CibleFn g_cible = 0;
typedef uintptr_t (*QuiFn)(uintptr_t site, uintptr_t objet); static QuiFn g_moto = 0, g_marcheur = 0;
// +0x2AF140(sortie, moto) = la moto telle que dessinee (droite, haut, devant, place), virage compris. L'oeil que donne CIBLE reste droit : le jeu garde
//   l'angle du virage a part (+0x11A0) et ne penche que le dessin. +0x11F4 = 1 quand la moto est tombee (son corps roule librement).
typedef void* (*DessinFn)(void* sortie, uintptr_t moto); static DessinFn g_dessin = 0;
static const double OEIL_HAUT = 1.10, OEIL_AVANT = 0.27;  // l'oeil du jeu sur la moto, dans ses axes (constante du jeu, +0x1D613E0)
static volatile LONG g_cinema = 0;                        // 1 = ecran cinema pour embarquer, debarquer et tomber ; 0 = on reste dedans, vue calme
static const ULONGLONG CINE = 400;                        // l'ecran cinema reste encore un peu : pas de va-et-vient
static ULONGLONG g_cine = 0;                              // derniere fois qu'un geste de moto etait en cours
static bool  g_force = false;                             // la vue cabine a ete demandee par nous
static bool  g_refus = false;                             // debranche a la main : ne pas reconnecter tout seul
static ULONGLONG g_vu = 0;                                // derniere fois que la tete (ou le mode immersif) etait la
static float g_motoHaut = 0, g_motoAvant = 0;             // reglage du joueur (m), ajoute aux yeux du pilote
static volatile LONG g_doux = 70;                         // % de douceur en moto : bosses, coups de guidon et virages lisses ; 0 = tout sentir
static volatile LONG g_penche = 40;                      // % de l'inclinaison de la moto donnee a la vue (casque)
static const double MOTO_HAUT = 0.07, MOTO_AVANT = -0.33;   // si on ne trouve pas le pilote : place trouvee en jeu
typedef uint8_t* (*OptionsFn)();
static PoseFn g_pose1 = 0, g_pose2 = 0; static OptionsFn g_options = 0;
// Le pilote de la moto. Le repere du squelette est fixe par rapport a la moto : on le mesure quand elle roule le moins vite,
// pour qu'un retard d'une image ne recule pas la camera. Les yeux dans ce repere bougent quand il se penche.
struct Pilote { ULONGLONG vu; double vitesse; tete::M rot; tete::V pos, yeux; int pose; };
static SRWLOCK g_vp = SRWLOCK_INIT; static Pilote g_pilote = {};
static uintptr_t g_site = 0; static volatile LONG g_motoFps = 0; static double g_vitesse = 0;
static const MLApi* ml = 0;
template <class... A> static void NOTE(const char* f, A... a) { ml->Log(MOD, f, a...); journal::Ecrit(f, a...); }   // les deux journaux
static CamFn g_suite = 0;
static bool  g_pose = false;                              // on a change la vue a l'image d'avant
static Vue   g_avant, g_ecrit;
static int   g_garde = 0, g_perdu = 0, g_lignes = 0, g_fautes = 0;
static ULONGLONG g_dernier = 0, g_ligne = 0, g_appui = 0;
static bool  g_tenait = false, g_long = false;
static tete::Centre g_centre;
static const float ANGLE_CASQUE = 95;                     // hauteur du champ de vue (deg) : un peu plus que celui du Quest
static double g_part = 0;                                 // 0 = vue du jeu, 1 = tete complete
static casque::Etat g_etat = casque::FERME;
static bool  g_auto = false;                              // connexion lancee toute seule : pas de message si elle rate
static bool  g_immersif = false, g_immTenait = false, g_avantCasque = false;     // les vues VR sans casque

static bool Valide(const uint8_t* c) {
    const double* p = (const double*)c; const float* a = (const float*)(c + 0x20);
    for (int i = 0; i < 3; i++) if (!isfinite(p[i]) || fabs(p[i]) > 1e5) return false;
    return isfinite(a[0]) && fabsf(a[0]) < 1000 && isfinite(a[1]) && fabsf(a[1]) < 1.7f
        && a[2] > 5 && a[2] < 170 && isfinite(a[3]) && a[4] > 0.0001f && a[4] < 10;
}

static void Lit(const uint8_t* c, Vue& v) { memcpy(v.p, c, sizeof v.p); memcpy(v.a, c + 0x20, sizeof v.a); }
static void Ecrit(uint8_t* c, const Vue& v) { memcpy(c, v.p, sizeof v.p); memcpy(c + 0x20, v.a, sizeof v.a); }

static void Remets(uintptr_t site, uintptr_t) {
    if (!g_pose) return;
    g_pose = false;
    uint8_t* c = (uint8_t*)(site + CAMERA); Vue v; Lit(c, v);
    if (!memcmp(&v, &g_ecrit, sizeof v)) { Ecrit(c, g_avant); g_garde++; }   // personne n'y a touche
    else {                                                // le jeu a change un morceau : on lui laisse, on remet le reste
        for (int i = 0; i < 3; i++) if (v.p[i] == g_ecrit.p[i]) v.p[i] = g_avant.p[i];
        for (int i = 0; i < 5; i++) if (v.a[i] == g_ecrit.a[i]) v.a[i] = g_avant.a[i];
        Ecrit(c, v); g_perdu++;
    }
}

static Cible Suivi(uintptr_t site) {                       // ce que la camera du jeu suit en ce moment
    Cible q = { RIEN, { 0, 0, 0 }, 0, tete::Cap(0) }; alignas(32) uint8_t d[0x400] = {};
    if (!g_cible) return q;
    g_cible(d, site, 0, 0);
    const double* o = (const double*)(d + (d[0] == 3 ? 0x20 : 0xE0)); const float* f = (const float*)(d + 0x100);
    q.genre = d[0] == 3 ? PIED : d[0] == 2 ? CHUTE : d[0] != 1 ? RIEN : d[0xC0] ? CABINE : MOTO;
    for (int i = 0; i < 3; i++) q.oeil[i] = o[i];
    q.cap = atan2(f[0], -f[2]);
    const float* h = f + 4; const double a[3] = { f[1]*h[2] - f[2]*h[1], f[2]*h[0] - f[0]*h[2], f[0]*h[1] - f[1]*h[0] };
    for (int i = 0; i < 3; i++) { q.axes.m[i][0] = a[i]; q.axes.m[i][1] = h[i]; q.axes.m[i][2] = f[i]; }
    return q;
}

static bool Releve(uintptr_t site, uintptr_t m) {
    __try { const uintptr_t w = g_marcheur && m ? g_marcheur(site, m) : 0; const int g = w ? *(int*)(w + 0x195C) : 0; return g == 3 || g == 4; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
// Remplace l'oeil et les axes par ceux de la moto dessinee. Vrai si c'est fait ; tombee = elle est par terre.
static bool Dessinee(uintptr_t site, uintptr_t m, Cible& q, bool& tombee) {
    __try {
        const uintptr_t o = g_dessin && g_moto && m && q.genre == MOTO ? g_moto(site, m) : 0;
        if (!o || *(uintptr_t*)(*(uintptr_t*)o + 0x2F0) != (uintptr_t)g_dessin) return false;
        alignas(32) uint8_t d[0x80] = {}; g_dessin(d, o); const float* x = (const float*)d; const double* p = (const double*)(d + 0x40);
        double f[3], h[3], s = 0; for (int i = 0; i < 3; i++) { h[i] = x[4 + i]; f[i] = x[8 + i]; s += f[i] * q.axes.m[i][2]; }
        if (!(fabs(s) > 0.9)) return false;               // pas le meme devant : ce n'est pas ce qu'on croit
        double e = 0, y[3]; for (int i = 0; i < 3; i++) { y[i] = p[i] + OEIL_HAUT * h[i] + OEIL_AVANT * f[i]; e += (y[i] - q.oeil[i]) * (y[i] - q.oeil[i]); if (s < 0) f[i] = -f[i]; }
        if (!(e < 4)) return false;
        tombee = *(uint8_t*)(o + 0x11F4) && fabs(q.axes.m[1][0]) > 0.3;   // le corps lui-meme est couche, pas seulement le dessin
        const double a[3] = { f[1]*h[2] - f[2]*h[1], f[2]*h[0] - f[0]*h[2], f[0]*h[1] - f[1]*h[0] };
        for (int i = 0; i < 3; i++) { q.oeil[i] = y[i]; q.axes.m[i][0] = a[i]; q.axes.m[i][1] = h[i]; q.axes.m[i][2] = f[i]; }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
static bool EstMoto(uintptr_t site, uintptr_t m) { __try { return g_moto && m && g_moto(site, m); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }

// La vue cabine, demandee au jeu lui-meme avant sa mise a jour. Rendue des que le casque n'est plus la.
static void Force(uintptr_t site, uintptr_t conduite) {
    if (conduite != site + CONDUITE) return;
    int& mode = *(int*)conduite;
    const bool la = g_vu && GetTickCount64() < g_vu + 3000;
    if (!la && !g_force) return;
    if (Suivi(site).genre != CABINE) { g_force = false; return; }
    if (la && mode == 0) { mode = 1; g_force = true; }
    if (!la) { if (mode == 1) mode = 0; g_force = false; }
}

// Appelee par le jeu pour chaque bonhomme assis. Si c'est notre pilote de moto : cacher sa tete et retenir ou sont ses yeux.
static bool EstPilote(uint64_t repere, Cible& q) {
    __try {
        if (!g_motoFps || !g_site || !repere) return false;
        q = Suivi(g_site); if (q.genre != MOTO) return false;
        const double* p = (const double*)(repere + 0x40); double e = 0;
        for (int i = 0; i < 3; i++) e += (p[i] - q.oeil[i]) * (p[i] - q.oeil[i]);
        return e < 9;                                     // a moins de 3 m de l'oeil de la moto
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
static void Retiens(uint64_t repere, const float* yeux, const Cible& q, int pose) {
    __try {
        const float* x = (const float*)repere; const double* p = (const double*)(repere + 0x40);
        tete::M w; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) w.m[i][j] = x[4 * j + i];
        const tete::M inv = tete::Inv(q.axes); const tete::V y = { yeux[0], yeux[1], yeux[2] };
        if (!isfinite(y.x + y.y + y.z) || fabs(y.x) + fabs(y.y) + fabs(y.z) > 4) return;
        AcquireSRWLockExclusive(&g_vp);
        const ULONGLONG t = GetTickCount64(); const bool neuf = t > g_pilote.vu + 1000;
        static double av[3]; double pas = 0; for (int i = 0; i < 3; i++) { pas += (q.oeil[i] - av[i]) * (q.oeil[i] - av[i]); av[i] = q.oeil[i]; }
        const double vit = neuf ? g_vitesse : fmax(g_vitesse, sqrt(pas) * 60);   // le premier pas du depart compte aussi
        if (neuf || vit <= g_pilote.vitesse + 0.1) {
            g_pilote.rot = tete::Mul(inv, w); g_pilote.pos = tete::Mul(inv, tete::V{ p[0] - q.oeil[0], p[1] - q.oeil[1], p[2] - q.oeil[2] });
            g_pilote.vitesse = neuf ? vit : fmin(vit, g_pilote.vitesse);
        }
        g_pilote.yeux = y; g_pilote.vu = t; g_pilote.pose = pose;
        ReleaseSRWLockExclusive(&g_vp);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
static uint64_t PoseN(PoseFn suite, int no, uint64_t a, uint64_t b, uint64_t c, float d, float e, float f, uint64_t g, uint64_t rep, uint32_t cache, float* yeux, uint64_t pal) {
    Cible q; const bool lui = yeux && EstPilote(rep, q);
    const uint64_t r = suite(a, b, c, d, e, f, g, rep, lui ? 1u : cache, yeux, pal);
    if (lui) Retiens(rep, yeux, q, no);
    return r;
}
static uint64_t Pose1(uint64_t a, uint64_t b, uint64_t c, float d, float e, float f, uint64_t g, uint64_t h, uint32_t i, float* j, uint64_t k) { return PoseN(g_pose1, 1, a, b, c, d, e, f, g, h, i, j, k); }
static uint64_t Pose2(uint64_t a, uint64_t b, uint64_t c, float d, float e, float f, uint64_t g, uint64_t h, uint32_t i, float* j, uint64_t k) { return PoseN(g_pose2, 2, a, b, c, d, e, f, g, h, i, j, k); }

// Les yeux du pilote par rapport a l'oeil de la moto, dans les axes de la moto. Adouci : les secousses du corps donnent mal au coeur.
static bool YeuxPilote(double dt, ULONGLONG t, tete::V& o) {
    static tete::V doux; static ULONGLONG quand = 0;
    AcquireSRWLockShared(&g_vp); const Pilote p = g_pilote; ReleaseSRWLockShared(&g_vp);
    if (!p.vu || t > p.vu + 500) return false;
    const tete::V y = tete::Mul(p.rot, p.yeux), v = { p.pos.x + y.x, p.pos.y + y.y, p.pos.z + y.z };
    const double k = !quand || t > quand + 500 ? 1 : 1 - exp(-dt / 0.08); quand = t;
    doux = { doux.x + (v.x - doux.x) * k, doux.y + (v.y - doux.y) * k, doux.z + (v.z - doux.z) * k };
    o = doux; return isfinite(o.x + o.y + o.z) && fabs(o.x) + fabs(o.y) + fabs(o.z) < 3;
}

// SteamVR roule-t-il ? Regarde par un petit fil a part : la liste des programmes est lente a lire.
static volatile LONG g_steamvr = 0;                       // nombre de fois de suite qu'on l'a vu
static volatile LONG g_fini = 0;
static bool Roule() {
    bool vu = false; HANDLE h = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); if (h == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W e = { sizeof e }; for (BOOL ok = Process32FirstW(h, &e); ok && !vu; ok = Process32NextW(h, &e)) vu = !_wcsicmp(e.szExeFile, L"vrserver.exe");
    CloseHandle(h); return vu;
}
static DWORD WINAPI Guette(LPVOID) {
    while (!g_fini) {
        const bool vu = Roule();
        InterlockedExchange(&g_steamvr, vu ? (g_steamvr < 1000 ? g_steamvr + 1 : 1000) : 0);
        Sleep(2000);
    }
    return 0;
}

// Un message a l'ecran : en francais si Windows est en francais, sinon en anglais. Le journal reste toujours en francais.
static bool g_fr = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_FRENCH;
static void Avis(const char* fr, const char* en) { ml->Toast(g_fr ? fr : en); NOTE("%s", fr); }
template <class... A> static void AvisF(const char* fr, const char* en, A... a) { char x[240], y[240]; snprintf(x, sizeof x, fr, a...); snprintf(y, sizeof y, en, a...); Avis(x, y); }

// Connexion automatique : SteamVR vu 3 fois de suite, et 15 s de repos apres un echec (il est peut-etre en train de fermer).
static void Detecte(ULONGLONG t) {
    static ULONGLONG echec = 0; static casque::Etat avant = casque::FERME;
    const casque::Etat e = casque::Lis().etat;
    if (e != avant) { if (e == casque::ERREUR) echec = t; avant = e; }
    if (!g_steamvr) { g_refus = false; return; }
    if (g_refus || g_steamvr < 3 || e == casque::PRET || e == casque::CONNEXION || (echec && t < echec + 15000)) return;
    if (casque::Ouvre()) { NOTE("SteamVR roule : connexion automatique"); g_auto = true; }
}

static void Touche(ULONGLONG t, bool assis) {
    const bool imm = ml->KeyHeld(MOD, "immersif") != 0;
    if (imm && !g_immTenait && assis) {
        g_immersif = !g_immersif; g_part = 0; if (!g_immersif) g_vu = 0;
        const bool la = casque::Lis().etat == casque::PRET;
        Avis(la ? g_immersif ? "Casque : IMMERSIF" : "Casque : GRAND ECRAN" : g_immersif ? "Mode immersif : ALLUME" : "Mode immersif : eteint", la ? g_immersif ? "Headset: IMMERSIVE" : "Headset: BIG SCREEN" : g_immersif ? "Immersive mode: ON" : "Immersive mode: off");
    }
    g_immTenait = imm;
    static bool ignore = false;                           // Maj lachee avant Suppr : ce n'est pas un coup de Suppr
    const bool suppr = assis && ml->KeyHeld(MOD, "casque") != 0;
    if (imm) ignore = true; else if (!suppr) ignore = false;
    const bool tenue = suppr && !ignore;
    if (tenue && !g_tenait) { g_appui = t; g_long = false; }
    const casque::Etat e = casque::Lis().etat;
    if (tenue && !g_long && t - g_appui >= 1000) {        // tenue : debrancher
        g_long = true;
        if (e == casque::PRET || e == casque::CONNEXION) { casque::Arrete(); g_centre.mis = false; g_refus = true; g_vu = 0; Avis("VR : casque debranche", "VR: headset disconnected"); }
    }
    if (!tenue && g_tenait && !g_long && assis) {         // un coup : connecter ou recentrer
        if (e == casque::PRET) { g_centre.mis = false; InterlockedIncrement(&image::g_centre); Avis("VR : vue recentree", "VR: view recentred"); }
        else if (e != casque::CONNEXION) { g_auto = g_refus = false; if (casque::Ouvre()) Avis("VR : connexion au casque...", "VR: connecting to the headset..."); else Avis("VR : attends une seconde et recommence", "VR: wait a second and try again"); }
    }
    g_tenait = tenue;
}

// Si le decor traine ou devance la tete dans le casque : changer l'age suppose de l'image, 5 ms a la fois.
static void Retard() {
    static bool tenait = false; const int d = (ml->KeyHeld(MOD, "retard_plus") != 0) - (ml->KeyHeld(MOD, "retard_moins") != 0);
    if (d && !tenait && casque::Lis().relief) Avis("VR : ce reglage ne sert plus avec le relief", "VR: this setting is not used with 3D on");
    else if (d && !tenait) { const int r = (int)tete::Borne(image::g_retard + 5 * d - 60, 60) + 60; image::g_retard = r; char a[16]; snprintf(a, sizeof a, "%d", r); ml->SetSetting(MOD, "image_retard", a); AvisF("VR : retard de l'image %d ms", "VR: image delay %d ms", r); }
    tenait = d != 0;
    static bool tenaitR = false; const int e = (ml->KeyHeld(MOD, "relief_plus") != 0) - (ml->KeyHeld(MOD, "relief_moins") != 0);
    if (e && !tenaitR) { const int r = (int)tete::Borne(relief::g_force + 10 * e - 100, 100) + 100; relief::g_force = r; char a[16]; snprintf(a, sizeof a, "%d", r); ml->SetSetting(MOD, "relief", a); AvisF("VR : relief %d %%", "VR: 3D depth %d %%", r); }
    tenaitR = e != 0;
    static bool tenaitN = false; const int q = (ml->KeyHeld(MOD, "nettete_plus") != 0) - (ml->KeyHeld(MOD, "nettete_moins") != 0);
    if (q && !tenaitN) { const int r = (int)tete::Borne(relief::g_net + 180 * q - 1440, 720) + 1440; relief::g_net = r; char a[16]; snprintf(a, sizeof a, "%d", r); ml->SetSetting(MOD, "nettete", a); AvisF("VR : nettete %d", "VR: sharpness %d", r); }
    tenaitN = q != 0;
    static bool dit = false; if (relief::g_mort && !dit) { dit = true; NOTE("relief arrete : %s", relief::g_err); }
}

// Moto : placer les yeux en jeu (Ctrl+gauche/droite, avec Maj pour la hauteur). On enregistre en lachant.
static void Ajuste(double dt) {
    static bool tenait = false; const int e = (ml->KeyHeld(MOD, "moto_penche_plus") != 0) - (ml->KeyHeld(MOD, "moto_penche_moins") != 0);
    if (e && !tenait) { const int r = (int)tete::Borne(g_penche + 10 * e - 50, 50) + 50; g_penche = r; char a[16]; snprintf(a, sizeof a, "%d", r); ml->SetSetting(MOD, "moto_penche", a); AvisF("Moto : la vue penche a %d %%", "Bike: the view leans %d %%", r); }
    tenait = e != 0;
    static bool tenaitD = false; const int o = (ml->KeyHeld(MOD, "moto_douceur_plus") != 0) - (ml->KeyHeld(MOD, "moto_douceur_moins") != 0);
    if (o && !tenaitD) { const int r = (int)tete::Borne(g_doux + 10 * o - 50, 50) + 50; g_doux = r; char a[16]; snprintf(a, sizeof a, "%d", r); ml->SetSetting(MOD, "moto_douceur", a); AvisF("Moto : douceur %d %%", "Bike: smoothness %d %%", r); }
    tenaitD = o != 0;
    static bool bougeait = false;
    const int av = (ml->KeyHeld(MOD, "pilote_avance") != 0) - (ml->KeyHeld(MOD, "pilote_recule") != 0);
    const int ha = (ml->KeyHeld(MOD, "pilote_monte") != 0) - (ml->KeyHeld(MOD, "pilote_descend") != 0);
    if (av || ha) {
        g_motoAvant = (float)tete::Borne(g_motoAvant + av * dt * 0.3, 1); g_motoHaut = (float)tete::Borne(g_motoHaut + ha * dt * 0.3, 1);
        bougeait = true;
    } else if (bougeait) {
        bougeait = false; char a[16], h[16];
        snprintf(a, sizeof a, "%.2f", g_motoAvant); snprintf(h, sizeof h, "%.2f", g_motoHaut);
        ml->SetSetting(MOD, "pilote_avant", a); ml->SetSetting(MOD, "pilote_haut", h);
        AvisF("Yeux en moto : avant %s m, haut %s m (enregistre)", "Bike view: forward %s m, up %s m (saved)", (const char*)a, (const char*)h);
    }
}

// La place de la vue, sans la tete. Pendant un geste (embarquer, debarquer, tomber, se relever) : horizon a plat, cap tenu, elle glisse vers les yeux
// sans suivre l'animation. Ensuite l'ecart qui reste fond en douceur : jamais de saut.
static void Glisse(Vue& v, bool geste, double cap, double dt, ULONGLONG t) {
    static double s[6], e[6]; static bool avant = false; static ULONGLONG quand = 0; const bool suite = t < quand + 500; quand = t;
    const double c[6] = { v.p[0], v.p[1], v.p[2], v.a[0], v.a[1], v.a[3] };
    auto diff = [](int i, double a, double b) { return i == 3 ? remainder(a - b, 6.283185307179586) : a - b; };
    double loin = 0; for (int i = 0; i < 3; i++) loin += (c[i] - s[i]) * (c[i] - s[i]);
    if (!suite || loin > 25) { for (int i = 0; i < 6; i++) { s[i] = c[i]; e[i] = 0; } if (geste) { s[3] = cap; s[4] = s[5] = 0; } }
    else if (geste) { const double k = 1 - exp(-dt / 0.25); for (int i = 0; i < 6; i++) if (i != 3) s[i] += ((i < 3 ? c[i] : 0) - s[i]) * k; }
    else { if (avant) for (int i = 0; i < 6; i++) e[i] = diff(i, s[i], c[i]);   // la cible vient de changer (moto, bonhomme) : partir de ce qu'on voit
        const double k = exp(-dt / 0.2); for (int i = 0; i < 6; i++) { e[i] *= k; if (fabs(e[i]) < 1e-4) e[i] = 0; s[i] = c[i] + e[i]; } }
    avant = geste;
    if (!geste && !e[0] && !e[1] && !e[2] && !e[3] && !e[4] && !e[5]) return;   // rien a corriger : la vue exacte
    for (int i = 0; i < 3; i++) v.p[i] = s[i];
    v.a[0] = (float)s[3]; v.a[1] = (float)s[4]; v.a[3] = (float)s[5];
}

// Suit une valeur en enlevant les secousses, sans prendre de retard quand elle monte ou descend regulierement (une cote).
struct Lisse { double x = 0, v = 0;
    double Suis(double c, double tau, double dt, bool neuf, bool angle) {
        double r = c - x; if (angle) r = remainder(r, 6.283185307179586);
        if (neuf || tau <= 0 || (!angle && fabs(r) > 2)) { x = c; v = 0; return x; }
        if (dt <= 0) return x;
        const double k = exp(-dt / tau); r -= v * dt; x += v * dt + (1 - k * k) * r; v += (1 - k) * (1 - k) * r / dt; return x;
    } };
static double g_pente = 0, g_roulis = 0;                  // inclinaison adoucie de la moto (rad)
static void Leviers(const char* nom, bool assis);
static void Tourne(uintptr_t site, uintptr_t conduite) {
    const ULONGLONG t = GetTickCount64();
    double dt = g_dernier ? (t - g_dernier) / 1000.0 : 0; g_dernier = t;
    if (dt > 0.1) dt = 0.1;

    char nom[96] = "";
    const uintptr_t m = ml->Controlled(site);
    if (!m || ml->MachineName(m, nom, sizeof nom) <= 0) strcpy_s(nom, "?");
    const Cible q0 = Suivi(site);
    Cible qd = q0; bool tombee = false; const bool dessinee = Dessinee(site, m, qd, tombee);   // qd : la moto comme on la voit, penchee dans les virages
    { static double av[3]; double e = 0; for (int i = 0; i < 3; i++) { e += (q0.oeil[i] - av[i]) * (q0.oeil[i] - av[i]); av[i] = q0.oeil[i]; } if (dt > 0) g_vitesse = sqrt(e) / dt; }
    g_site = site;
    const bool joue = q0.genre != RIEN, solo = ml->version < 5 || ml->Session(0) == 0;
    if (solo) Detecte(t);
    Leviers(nom, solo && q0.genre == CABINE);
    Touche(t, joue && solo);

    const casque::Lu l = casque::Lis();
    if (l.etat != g_etat) {
        if (l.etat == casque::PRET) Avis("VR : suivi de la tete en marche", "VR: head tracking is on");
        if (l.etat == casque::ERREUR && g_auto) NOTE("connexion automatique ratee : %s", l.texte);
        else if (l.etat == casque::ERREUR) {
            const char* en = strstr(l.texte, "ne repond pas") ? "SteamVR is not responding" : strstr(l.texte, "introuvable, est-il") ? "headset not found, is it connected and turned on?" : strstr(l.texte, "loader.dll") ? "openxr_loader.dll could not be loaded"
                : strstr(l.texte, "s'est ferme") ? "SteamVR was closed" : strstr(l.texte, "a ferme la session") ? "the headset ended the session" : "connection failed, see journal_vr.log";
            char x[220], y[220]; snprintf(x, sizeof x, "VR : %s", l.texte); snprintf(y, sizeof y, "VR: %s", en); Avis(x, y); }
        if (l.etat == casque::PRET) { g_avantCasque = g_immersif; g_immersif = true; }      // avec le casque, on commence immerge
        else { if (g_etat == casque::PRET) g_immersif = g_avantCasque; g_centre.mis = false; g_vu = 0; }
        g_etat = l.etat;
    }
    uint8_t* c = (uint8_t*)(site + CAMERA);
    if (!joue || !solo || !Valide(c)) { relief::g_t.monte = false; relief::g_cache.ms = 0; g_motoFps = 0; g_part = 0; g_vu = 0; return; }
    const bool tete_la = l.etat == casque::PRET && l.valide && t < l.quand + 500 && g_immersif;
    const bool souris = l.etat != casque::PRET;           // pas de casque : la souris tourne la vue
    if (tete_la || (souris && g_immersif)) g_vu = t; if (!souris) Retard();
    const int mode = conduite == site + CONDUITE ? *(int*)conduite : -1;
    const bool cabine = q0.genre == CABINE && *(float*)(c + 0x30) < 0.1f;
    bool fps = g_vu && t < g_vu + 3000 && mode == 0 && (q0.genre == PIED || q0.genre == MOTO || (q0.genre == CHUTE && !g_cinema));
    for (int i = 0; i < 3; i++) fps &= isfinite(q0.oeil[i]) && fabs(q0.oeil[i] - *(double*)(c + 8 * i)) < 60;   // loin de la vue : douteux
    fps &= isfinite(q0.cap) != 0;
    const bool geste = q0.genre == CHUTE || tombee || (q0.genre == PIED && Releve(site, m)); if (geste) g_cine = t;   // embarquer, debarquer, tomber, se relever
    if (g_cinema && g_cine && t < g_cine + CINE) fps = false;
    const bool suit = tete_la && (cabine || fps);
    if (suit && !g_centre.mis) { tete::Recentre(g_centre, l.pose); g_part = 0; InterlockedIncrement(&image::g_centre); }   // le panneau des jauges se place en meme temps
    if (!cabine && !fps) g_part = 0;                      // dehors : tout de suite la vue du jeu
    g_part += suit ? dt * 3 : -dt * 3;                    // entre et sort en un tiers de seconde
    if (g_part > 1) g_part = 1; if (g_part < 0) g_part = 0;

    Vue v; Lit(c, v); const Vue jeu = v; tete::M rot = tete::Cap(0); tete::V dep = { 0, 0, 0 };
    g_motoFps = fps && q0.genre == MOTO;
    if (g_motoFps) Ajuste(dt);
    tete::V pil = { 0, 0, 0 }; const bool vrai = g_motoFps && YeuxPilote(dt, t, pil);
    if (fps) {                                            // les yeux du bonhomme ; a plat, c'est la tete qui penche
        const bool moto = q0.genre == MOTO; const double cap = q0.genre != PIED ? q0.cap : v.a[0], av = moto ? (vrai ? 0 : MOTO_AVANT) + g_motoAvant : q0.genre == PIED ? 0.12 : 0;
        v.p[0] = q0.oeil[0] + av * sin(cap); v.p[1] = q0.oeil[1]; v.p[2] = q0.oeil[2] - av * cos(cap);
        double capVu = cap;
        if (moto) {                                       // assis dessus : la place des yeux est dans les axes de la moto, et la vue penche et monte avec elle
            const Cible& q = vrai ? q0 : qd; static Lisse haut, tour; static double avantMs = 0;
            const double ms = image::Ms(), pas = fmin((ms - avantMs) / 1000, 0.1), d = g_doux / 100.0; avantMs = ms;   // l'horloge fine : l'autre avance par sauts de 16 ms
            tete::M r = qd.axes; for (auto& l : r.m) l[2] = -l[2]; double ca, pe, ro; tete::Angles(r, ca, pe, ro);
            static ULONGLONG quand = 0; const bool neuf = t > quand + 500; const double k = neuf ? 1 : 1 - exp(-pas / (0.05 + 0.25 * d)); quand = t;
            g_pente += (pe - g_pente) * k; g_roulis = remainder(g_roulis + remainder(ro - g_roulis, 6.283185307179586) * k, 6.283185307179586);
            capVu = tour.Suis(cap, 0.14 * d, pas, neuf, true);
            // la place des yeux tourne avec l'inclinaison lissee autour du bas de la moto, puis sa hauteur est lissee : les bosses passent sous nous
            const tete::V bas = tete::Mul(q.axes, tete::V{ 0, -OEIL_HAUT, -OEIL_AVANT }), w = tete::Mul(tete::Vue(capVu, g_pente, g_roulis), tete::V{ 0, OEIL_HAUT + (vrai ? 0 : MOTO_HAUT) + g_motoHaut, -OEIL_AVANT - av });
            v.p[0] = q.oeil[0] + bas.x + w.x; v.p[1] = q.oeil[1] + bas.y + w.y; v.p[2] = q.oeil[2] + bas.z + w.z;
            const double h = haut.Suis(v.p[1], 0.6 * d, pas, neuf, false); v.p[1] += tete::Borne(h - v.p[1], 0.25);
        }
        if (vrai) { const tete::V w = tete::Mul(q0.axes, pil); v.p[0] += w.x; v.p[1] += w.y; v.p[2] += w.z; }
        double ou = capVu;                                  // moto sans casque : droit devant, sauf si la souris tourne de plus de 15 degres
        if (moto && souris) { const double e = remainder(v.a[0] - cap, 6.283185307179586), z = 0.26; ou += e > z ? e - z : e < -z ? e + z : 0; }
        v.a[0] = (float)(v.a[0] + remainder(ou - v.a[0], 6.283185307179586)); v.a[1] = souris ? (float)tete::Borne(v.a[1], 1.4) : moto ? (float)(g_pente * g_penche / 100) : 0; v.a[3] = moto && !souris ? (float)(g_roulis * g_penche / 100) : 0; v.a[2] = souris ? 80.f : ANGLE_CASQUE; v.a[4] = 0.05f;
        Glisse(v, geste, q0.cap, dt, t);
    }
    float regard = cabine && conduite ? *(float*)(conduite + 0x180) : 0;
    if (!isfinite(regard) || fabsf(regard) > 1.6f) regard = 0;
    const bool bouge = g_part > 0 && g_centre.mis;
    if (bouge) {
        tete::Bouge(g_centre, l.pose, g_part, rot, dep);
        tete::Applique(v.p, v.a[0], v.a[1], v.a[3], regard * g_part, rot, dep);
        if (!souris) v.a[2] = ANGLE_CASQUE;
    }
    if (bouge || fps) {
        bool bon = true; for (double x : v.p) bon &= isfinite(x) != 0; for (float x : v.a) bon &= isfinite(x) != 0;
        if (bon) { g_avant = jeu; g_ecrit = v; Ecrit(c, v); g_pose = true; }
    }
    const bool monte = !souris && g_pose && bouge && g_part >= 1;
    if (!souris) image::Note(l.pose, v.a[2], monte);
    relief::g_t = { image::Ms(), l.pose, v.a[2], monte };
    // en premiere personne, le bonhomme disparait au complet ; dans une machine il garde ses bras et ses jambes, et sur l'ecran cinema on le voit
    if (fps && (monte || souris) && (q0.genre == PIED || EstMoto(site, m))) relief::g_cache = { image::Ms(), { q0.oeil[0], q0.oeil[1], q0.oeil[2] } }; else relief::g_cache.ms = 0;
    if ((l.etat != casque::FERME || g_immersif) && t - g_ligne >= (g_lignes < LIGNES_MAX ? 1000u : 5000u)) {
        double a, b, g; tete::Angles(rot, a, b, g);
        char li[1400]; snprintf(li, sizeof li, "tete %s pilote %d (%.2f %.2f %.2f) vitesse %.1f genre %d cinema %d caches %d moto %.0f %.0f dessinee %d penche %d douceur %d siege %.2f tombee %d geste %d mode %d fps %d oeil %.2f %.2f %.2f cap %.1f camera %.2f %.2f %.2f proche %.2f angle %.0f cabine %d valide %d part %.2f tourne %.1f %.1f %.1f avance %.3f %.3f %.3f regard %.1f jeu %.1f %.1f %.1f vue %.1f %.1f %.1f images %d captures %d %dx%d ecran %d relief %d %dx%d dessins %d paires %d oeil2 %.1f ms ecart %.3f jeu %.1f ips cadence %d%s retard %d garde %d perdu %d",
                nom, vrai ? g_pilote.pose : 0, pil.x, pil.y, pil.z, g_vitesse, q0.genre, g_cinema && g_cine && t < g_cine + CINE, (int)relief::g_caches, g_pente * RAD, g_roulis * RAD, dessinee, (int)g_penche, (int)g_doux, sqrt((qd.oeil[0]-q0.oeil[0])*(qd.oeil[0]-q0.oeil[0]) + (qd.oeil[1]-q0.oeil[1])*(qd.oeil[1]-q0.oeil[1]) + (qd.oeil[2]-q0.oeil[2])*(qd.oeil[2]-q0.oeil[2])), tombee, geste, mode, fps, q0.oeil[0], q0.oeil[1], q0.oeil[2], q0.cap * RAD, jeu.p[0], jeu.p[1], jeu.p[2], jeu.a[4], jeu.a[2], cabine, l.valide, g_part, a * RAD, b * RAD, g * RAD, dep.x, dep.y, dep.z, regard * RAD,
                jeu.a[0] * RAD, jeu.a[1] * RAD, jeu.a[3] * RAD, v.a[0] * RAD, v.a[1] * RAD, v.a[3] * RAD, l.images, l.captures, l.l, l.h, l.ecran, l.relief, relief::g_l, relief::g_h, relief::g_appels, relief::g_paires, relief::g_duree, relief::g_yeux, cadence::g_ips, cadence::g_mode, cadence::g_rate ? " REFUSEE" : "", (int)image::g_retard, g_garde, g_perdu);
        journal::Ecrit("%s", li);
        g_ligne = t; g_lignes++;
    }
}

// Approcher ou reculer les menus (tenir la touche). Marche au menu principal, en jeu et en pause ; on enregistre en lachant.
static void Distance() {
    static double av = 0, loin = 0; static bool bougeait = false; const double t = image::Ms(), dt = fmin(t - av, 100) / 1000; av = t;
    const int d = casque::Lis().etat != casque::PRET ? 0 : (ml->KeyHeld(MOD, "menu_loin") != 0) - (ml->KeyHeld(MOD, "menu_pres") != 0);
    if (d) { if (!bougeait) loin = image::g_loin; loin = tete::Borne(loin + d * dt * 100 - 325, 175) + 325; image::g_loin = (LONG)(loin + .5); bougeait = true; }
    else if (bougeait) { bougeait = false; char a[16]; snprintf(a, sizeof a, "%d", (int)image::g_loin); ml->SetSetting(MOD, "menu_distance", a); AvisF("VR : menus a %.1f m", "VR: menus at %.1f m", image::Loin()); }
}

// Les manettes Touch. Le contexte (quels leviers les mains peuvent tenir) change avec la machine ; les commandes du joueur sont relues a chaque fois.
static volatile LONG g_leviers = 1; static int g_lb = -1;
static std::string Commandes() {                          // %APPDATA%\Dirt Town\<joueur>\player\bindings.toml, le plus recent
    wchar_t d[MAX_PATH], q[MAX_PATH]; if (!GetEnvironmentVariableW(L"APPDATA", d, MAX_PATH) || swprintf_s(q, L"%s\\Dirt Town\\*", d) < 0) return "";
    std::string r; FILETIME mieux = {}; WIN32_FIND_DATAW w; HANDLE h = FindFirstFileW(q, &w); if (h == INVALID_HANDLE_VALUE) return "";
    do {
        wchar_t f[MAX_PATH]; if (!(w.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || w.cFileName[0] == L'.' || _snwprintf_s(f, _TRUNCATE, L"%s\\Dirt Town\\%s\\player\\bindings.toml", d, w.cFileName) < 0) continue;
        WIN32_FILE_ATTRIBUTE_DATA a; if (!GetFileAttributesExW(f, GetFileExInfoStandard, &a) || CompareFileTime(&a.ftLastWriteTime, &mieux) <= 0) continue;
        FILE* x = _wfsopen(f, L"rb", _SH_DENYNO); if (!x) continue; char t[32768]; const size_t n = fread(t, 1, sizeof t, x); fclose(x); r.assign(t, n); mieux = a.ftLastWriteTime;
    } while (FindNextFileW(h, &w)); FindClose(h); return r;
}
static void ChangeMachine(const char* nom) {
    const int c = g_leviers ? manettes::ContexteDe(nom, Commandes().c_str(), g_lb) : 0; InterlockedExchange(&manettes::g_ctx, c);
    if (casque::Lis().etat == casque::PRET) journal::Ecrit("manettes : %s, leviers gauche %d droit %d, avec LB %d", nom, (c & 1) != 0, (c & 2) != 0, (c & 4) != 0);
}
static void Leviers(const char* nom, bool assis) {        // appelee a chaque image en partie
    static char avant[96] = "\x01"; const char* n = assis ? nom : ""; if (strcmp(n, avant)) { strcpy_s(avant, n); ChangeMachine(n); }
    InterlockedExchange64(&manettes::g_ctxMs, (LONGLONG)GetTickCount64());
}
static bool SourisLibre(void* fenetre) {                  // SDL_Window +0x48 = drapeaux ; 0x8000 = souris capturee : on conduit ou on marche
    __try { return fenetre && !(*(uint64_t*)((uint8_t*)fenetre + 0x48) & 0x8000); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
static void Touch(void* fenetre, bool principal) {                                     // chaque image, en partie comme au menu : brancher ou enlever la fausse manette
    const bool solo = ml->version < 5 || ml->Session(0) == 0; static bool dit = false; manettes::Jeu(solo && casque::Lis().etat == casque::PRET);
    InterlockedExchange(&laser::g_menu, solo && (principal || SourisLibre(fenetre))); InterlockedExchange64(&laser::g_menuMs, (LONGLONG)GetTickCount64());
    if (manettes::g_id && !dit) { dit = true; Avis("VR : manettes Touch en marche", "VR: Touch controllers are on"); }
}

// Au menu principal : se connecter au casque, qui montre alors le menu sur un grand ecran fixe. Suppr le replace devant soi.
static void Menu(void* aff, void* fenetre) {
    Touch(fenetre, true); cadence::Regle(aff, fenetre, false);                  // le menu n'a pas de limite a lui : il attend l'ecran
    if (ml->version >= 5 && ml->Session(0) != 0) return;
    Distance(); static bool tenait = false; static casque::Etat avant = casque::FERME; Detecte(GetTickCount64()); const casque::Etat e = casque::Lis().etat;
    if (e != avant) { avant = e; if (e == casque::PRET) NOTE("menu principal dans le casque"); }
    const bool k = ml->KeyHeld(MOD, "casque") != 0; if (k && !tenait && e == casque::PRET) InterlockedIncrement(&image::g_centre); tenait = k;
}

// Au debut de chaque image du jeu, rien n'est en route vers l'ecran : c'est le moment de changer de cadence.
static coeur::AttenteFn g_attente = 0;
static uint64_t Attente(void* aff, void* fenetre) {
    Touch(fenetre, false); cadence::Regle(aff, fenetre, casque::Lis().etat == casque::PRET); Distance(); const double t = image::Ms();
    if (!cadence::Heure(t)) return 0;
    const uint64_t r = g_attente(aff, fenetre); if (r & 0xFF) cadence::Faite(t);
    return r;
}

static void Garde(void (*f)(uintptr_t, uintptr_t), uintptr_t site, uintptr_t conduite) {
    if (g_fautes >= 3) return;
    __try { f(site, conduite); }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        g_pose = false; g_part = 0; g_vu = 0; g_force = false;
        NOTE(++g_fautes >= 3 ? "trop de fautes : mod arrete, le jeu continue" : "faute en lisant la camera");
    }
}

static uint64_t Camera(uint64_t site, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f, uint64_t g) {
    const bool bon = site && c == site + CAMERA;          // sinon ce n'est pas le bloc connu : ne rien toucher
    if (bon) { Garde(Remets, (uintptr_t)site, (uintptr_t)d); Garde(Force, (uintptr_t)site, (uintptr_t)d); }
    // casque actif dans une cabine : seule la tete tourne la vue, pas le godet. Les options du joueur sont remises tout de suite.
    uint8_t* o = bon && g_options && d == site + CONDUITE && *(int*)d == 1 && g_vu && GetTickCount64() < g_vu + 3000 ? g_options() : 0;
    uint8_t suit[2] = { 0, 0 }; if (o) { memcpy(suit, o + 0xD8, 2); o[0xD8] = o[0xD9] = 0; }
    const uint64_t r = g_suite(site, b, c, d, e, f, g);
    if (o) memcpy(o + 0xD8, suit, 2);
    if (bon) Garde(Tourne, (uintptr_t)site, (uintptr_t)d);
    return r;
}

// Remplace par un nouveau coeur : rendre la vue, la cabine et le casque. Appelee au debut d'une image, comme Camera.
static void Rends(uintptr_t site, uintptr_t conduite) { Remets(site, conduite); g_vu = 0; Force(site, conduite); }
static void Fin(uint64_t site, coeur::Base* b) {
    if (site && g_site == site) Garde(Rends, (uintptr_t)site, (uintptr_t)site + CONDUITE);
    g_motoFps = 0; g_fini = 1; b->refus = g_refus; b->immersif = g_etat == casque::PRET ? g_avantCasque : g_immersif; manettes::Jeu(false); casque::Arrete(); NOTE("ancien coeur arrete");
}

extern "C" __declspec(dllexport) bool Coeur_Debut(const coeur::Base* b, coeur::Coeur* c) {
    if (b->version != coeur::VERSION) { journal::Ecrit("la base est d'une autre version : fermer le jeu et reinstaller"); return false; }
    ml = b->ml; g_suite = b->camera; g_pose1 = b->pose1; g_pose2 = b->pose2; g_refus = b->refus; g_immersif = b->immersif;
    uint8_t* jeu = (uint8_t*)GetModuleHandleW(0); g_cible = (CibleFn)(jeu + CIBLE); g_options = (OptionsFn)(jeu + OPTIONS); g_moto = (QuiFn)(jeu + 0xD0D3A0); g_marcheur = (QuiFn)(jeu + 0xD14420); g_dessin = (DessinFn)(jeu + 0x2AF140);
    manettes::J = { (uint32_t (*)(const manettes::Desc*))(jeu + 0x14704B0), (bool (*)(uint32_t))(jeu + 0x1470580), (bool (*)(void*, int, int16_t))(jeu + 0x1470780), (bool (*)(void*, int, bool))(jeu + 0x1470B50), (uint8_t**)(jeu + 0x22AD1B0) };
    { char v[32] = ""; ml->Setting(MOD, "touch", v, sizeof v); if (v[0]) manettes::g_actif = atoi(v) != 0; v[0] = 0; ml->Setting(MOD, "touch_laser", v, sizeof v); if (v[0]) laser::g_actif = atoi(v) != 0; v[0] = 0; ml->Setting(MOD, "touch_leviers", v, sizeof v); if (v[0]) g_leviers = atoi(v) != 0;
      v[0] = 0; ml->Setting(MOD, "touch_course", v, sizeof v); if (v[0]) manettes::g_course = (LONG)(tete::Borne(atof(v) - 14, 10) + 14); v[0] = 0; ml->Setting(MOD, "touch_lb", v, sizeof v); if (v[0]) g_lb = v[0] == '0' ? 0 : v[0] == '1' ? 1 : -1; }
    char n10[32] = ""; ml->Setting(MOD, "moto_douceur", n10, sizeof n10); if (n10[0]) g_doux = (LONG)(tete::Borne(atof(n10) - 50, 50) + 50);
    char n9[32] = ""; ml->Setting(MOD, "moto_cinema", n9, sizeof n9); g_cinema = atoi(n9) != 0;
    char n8[32] = ""; ml->Setting(MOD, "moto_penche", n8, sizeof n8); if (n8[0]) g_penche = (LONG)(tete::Borne(atof(n8) - 50, 50) + 50);
    char n7[32] = ""; ml->Setting(MOD, "menu_distance", n7, sizeof n7); if (n7[0]) image::g_loin = (LONG)(tete::Borne(atof(n7) - 325, 175) + 325);
    // le dossier du jeu, pas celui de la DLL : elle est chargee depuis une copie
    DWORD n = GetModuleFileNameW(0, casque::g_dll, MAX_PATH); while (n && casque::g_dll[n - 1] != L'\\' && casque::g_dll[n - 1] != L'/') n--;
    casque::g_dll[n] = 0; wcscat_s(casque::g_dll, L"mods\\vr_quest\\casque\\openxr_loader.dll");
    char n1[32] = "", n2[32] = ""; ml->Setting(MOD, "pilote_haut", n1, sizeof n1); ml->Setting(MOD, "pilote_avant", n2, sizeof n2);
    g_motoHaut = (float)tete::Borne(atof(n1), 1); g_motoAvant = (float)tete::Borne(atof(n2), 1);
    char n3[32] = ""; ml->Setting(MOD, "image_retard", n3, sizeof n3); if (n3[0]) image::g_retard = (LONG)(tete::Borne(atof(n3) - 60, 60) + 60);
    char n4[32] = ""; ml->Setting(MOD, "relief", n4, sizeof n4); if (n4[0]) relief::g_force = (LONG)(tete::Borne(atof(n4) - 100, 100) + 100);
    relief::J = { b->scene, b->ui, b->passe, (bool (*)(void*))(jeu + 0x1439620), (void* (*)(void*))(jeu + 0x1435C60), (void (*)(void*))(jeu + 0x1436600), (void* (*)(void*, const void*))(jeu + 0x14361C0), jeu + 0x22A9240, b->range, (void (*)(void*))(jeu + 0x13C74E0), b->taille };
    char n5[32] = ""; ml->Setting(MOD, "nettete", n5, sizeof n5); if (n5[0]) relief::g_net = (LONG)(tete::Borne(atof(n5) - 1440, 720) + 1440);
    c->scene = relief::Scene; c->ui = relief::Ui; c->passe = relief::Passe; c->range = relief::Range; c->taille = relief::Taille; if (!b->relief) relief::g_mort = true;
    if (HANDLE h = CreateThread(0, 0, Guette, 0, 0, 0)) CloseHandle(h);
    char touche[24] = ""; ml->KeyName(MOD, "casque", touche, sizeof touche);
    c->camera = Camera; c->pose1 = Pose1; c->pose2 = Pose2; c->fin = Fin; c->menu = Menu; c->attente = Attente; g_attente = b->attente; cadence::g_change = (cadence::ModeFn)(jeu + 0x1453F90);
    char n6[32] = ""; ml->Setting(MOD, "cadence", n6, sizeof n6); if (n6[0]) cadence::g_limite = (int)(tete::Borne(atof(n6) - 60, 30) + 60);
    NOTE("version 0.8.1 prete : touche [%s]", touche);
    if (b->tour <= 1) journal::Machine();
    { std::string s; for (const char* q : { "casque","immersif","pilote_haut","pilote_avant","moto_cinema","moto_douceur","moto_penche","image_retard","relief","menu_distance","nettete","cadence","touch","touch_laser","touch_leviers","touch_course","touch_lb" }) { char v[48] = ""; ml->Setting(MOD, q, v, sizeof v); s += std::string(s.empty() ? "" : ", ") + q + " " + v; } journal::Ecrit("reglages : %s", s.c_str()); }
    if (!b->relief) journal::Ecrit("ATTENTION : dessin du jeu introuvable, pas de relief");
    return true;
}
