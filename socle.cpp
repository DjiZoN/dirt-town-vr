// vr_quest, la base : accroche le jeu une seule fois et passe tout au coeur. Quand coeur\vr_coeur.dll change, elle charge le
// nouveau et arrete l'ancien, au debut d'une image. L'ancien reste en memoire (quelques centaines de Ko) : rien ne peut tomber dans le vide.
#include "sdk/modloader.h"
#include "coeur.h"
#include "journal.h"
#include <windows.h>
#include <stdio.h>
#include <string.h>
static const char* const MOD = "vr_quest";
static const uint32_t APPEL = 0x973FA7, FONCTION = 0x946BB0, POSE = 0x624250, POSE1 = 0xE87FFC, POSE2 = 0xEAFA4C;
// L'image du jeu pendant une partie (0x969D30, la meme fonction que la camera, puis 0x9A3FD0) : grandeur, dessin du decor, passe des jauges,
// jauges, et fin de l'image. La boucle 0x9D9DA0 se ressemble mais ne sert pas en jeu (erreur de la v0.6.0).
static const uint32_t TAILLE = 0x9A4215, SCENE = 0x93A0C8, PASSE = 0x9A436F, UI = 0x9A438A, RANGE = 0x9A40D1;
static const uint32_t ATTENTE = 0x9739E9;                 // "l'ecran est-il pret pour une autre image ?" (afficheur, fenetre)
static const uint32_t MENU = 0x9855E0;                    // l'image du menu principal : le coeur y demarre deja
static const MLApi* ml = 0;
template <class... A> static void NOTE(const char* f, A... a) { ml->Log(MOD, f, a...); journal::Ecrit(f, a...); }   // les deux journaux
static coeur::Base g_base = {};
static coeur::Coeur g_c[2]; static coeur::Coeur* volatile g_actif = 0;
static wchar_t g_source[MAX_PATH], g_copies[MAX_PATH];
static ULONGLONG g_prochain = 0; static FILETIME g_charge = {}, g_vu = {};

static bool Date(const wchar_t* f, FILETIME& t) {
    WIN32_FILE_ATTRIBUTE_DATA a; if (!GetFileAttributesExW(f, GetFileExInfoStandard, &a) || !a.nFileSizeLow) return false;
    t = a.ftLastWriteTime; return true;
}
static bool Charge(uint64_t site) {
    wchar_t copie[MAX_PATH]; swprintf_s(copie, L"%svr_coeur_%lu_%d.dll", g_copies, GetCurrentProcessId(), ++g_base.tour);
    if (!CopyFileW(g_source, copie, FALSE)) { NOTE("coeur : copie refusee (%lu)", GetLastError()); return false; }
    HMODULE h = LoadLibraryW(copie); if (!h) { NOTE("coeur : chargement refuse (%lu)", GetLastError()); return false; }
    const auto debut = (coeur::Debut)(void*)GetProcAddress(h, "Coeur_Debut");
    coeur::Coeur* avant = g_actif; coeur::Coeur* n = avant == &g_c[0] ? &g_c[1] : &g_c[0];
    if (avant) avant->fin(site, &g_base);           // rend d'abord la vue et le casque
    if (!debut || !debut(&g_base, n)) {
        g_actif = 0; NOTE("coeur : refuse, le jeu continue sans VR"); return false;
    }
    g_actif = n; return true;
}
static void Surveille(uint64_t site) {
    const ULONGLONG t = GetTickCount64(); if (t < g_prochain) return; g_prochain = t + 500;
    FILETIME d; if (!Date(g_source, d) || !CompareFileTime(&d, &g_charge)) return;
    if (CompareFileTime(&d, &g_vu)) { g_vu = d; return; } // attendre qu'il ne change plus : la copie est peut-etre en cours
    g_charge = d;
    if (Charge(site)) { NOTE("coeur recharge a chaud (tour %d)", g_base.tour); ml->Toast("VR mod: OK"); }
    else ml->Toast("VR mod: failed to load, see journal_vr.log");
}
static uint64_t Camera(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f, uint64_t g) {
    Surveille(a); coeur::Coeur* k = g_actif;
    return k ? k->camera(a, b, c, d, e, f, g) : g_base.camera(a, b, c, d, e, f, g);
}
static uint64_t Pose1(uint64_t a, uint64_t b, uint64_t c, float d, float e, float f, uint64_t g, uint64_t h, uint32_t i, float* j, uint64_t k) {
    coeur::Coeur* q = g_actif; return (q ? q->pose1 : g_base.pose1)(a, b, c, d, e, f, g, h, i, j, k); }
static uint64_t Pose2(uint64_t a, uint64_t b, uint64_t c, float d, float e, float f, uint64_t g, uint64_t h, uint32_t i, float* j, uint64_t k) {
    coeur::Coeur* q = g_actif; return (q ? q->pose2 : g_base.pose2)(a, b, c, d, e, f, g, h, i, j, k); }

static uint64_t Scene(uint8_t* a, void* b, void* c, const void* d, float e, void* f) { coeur::Coeur* q = g_actif; return (q ? q->scene : g_base.scene)(a, b, c, d, e, f); }
static uint64_t Ui(void* a, void* b, void* c, void* d) { coeur::Coeur* q = g_actif; return (q ? q->ui : g_base.ui)(a, b, c, d); }
static void* Passe(void* a, const void* b, uint32_t c, const void* d) { coeur::Coeur* q = g_actif; return (q ? q->passe : g_base.passe)(a, b, c, d); }
static void Range(void* a, void* b) { coeur::Coeur* q = g_actif; (q ? q->range : g_base.range)(a, b); }
static void Taille(uint8_t* a, uint32_t b, uint32_t c, float d) { coeur::Coeur* q = g_actif; (q ? q->taille : g_base.taille)(a, b, c, d); }
static uint64_t Attente(void* a, void* b) { coeur::Coeur* q = g_actif; return (q ? q->attente : g_base.attente)(a, b); }
static uint64_t Menu(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f, uint64_t g) {
    Surveille(0); if (coeur::Coeur* q = g_actif) q->menu((void*)a, (void*)b); return g_base.menu(a, b, c, d, e, f, g);
}

static void Demarre() {
    if (!ml || ml->version < 3) return;
    journal::Debut(ml->game_id, ml->game_version, ml->steam_branch, ml->loader_version);
    if (strcmp(ml->game_id, "8bc760ee0dcf")) { NOTE("version du jeu %s inconnue : mod ferme", ml->game_id); return; }
    wchar_t dir[MAX_PATH]; DWORD n = GetModuleFileNameW(0, dir, MAX_PATH); while (n && dir[n - 1] != L'\\' && dir[n - 1] != L'/') n--; dir[n] = 0;
    swprintf_s(g_source, L"%smods\\vr_quest\\coeur\\vr_coeur.dll", dir); swprintf_s(g_copies, L"%smods\\vr_quest\\coeur\\copies\\", dir);
    CreateDirectoryW(g_copies, 0);
    wchar_t q[MAX_PATH]; swprintf_s(q, L"%svr_coeur_*.dll", g_copies); WIN32_FIND_DATAW w; HANDLE h = FindFirstFileW(q, &w);   // copies des parties d'avant
    if (h != INVALID_HANDLE_VALUE) { do { swprintf_s(q, L"%s%s", g_copies, w.cFileName); DeleteFileW(q); } while (FindNextFileW(h, &w)); FindClose(h); }
    g_base.version = coeur::VERSION; g_base.ml = ml;
    if (!ml->HookCall(MOD, APPEL, FONCTION, (void*)&Camera, (void**)&g_base.camera)) { NOTE("accroche refusee : mod ferme"); return; }
    if (!ml->HookCall(MOD, POSE1, POSE, (void*)&Pose1, (void**)&g_base.pose1) || !ml->HookCall(MOD, POSE2, POSE, (void*)&Pose2, (void**)&g_base.pose2))
        NOTE("pilote de moto introuvable : place fixe");
    g_base.relief = ml->HookCall(MOD, SCENE, 0xCB3B30, (void*)&Scene, (void**)&g_base.scene) && ml->HookCall(MOD, PASSE, 0x1435D60, (void*)&Passe, (void**)&g_base.passe)
        && ml->HookCall(MOD, UI, 0x1904F50, (void*)&Ui, (void**)&g_base.ui) && ml->HookCall(MOD, RANGE, 0x13C7070, (void*)&Range, (void**)&g_base.range)
        && ml->HookCall(MOD, TAILLE, 0xC7B910, (void*)&Taille, (void**)&g_base.taille);
    if (!g_base.relief) NOTE("dessin du jeu introuvable : pas de relief");
    if (!ml->HookCall(MOD, MENU, 0x9456C0, (void*)&Menu, (void**)&g_base.menu)) NOTE("menu principal introuvable : la VR commence en partie");
    if (!ml->HookCall(MOD, ATTENTE, 0x13C72B0, (void*)&Attente, (void**)&g_base.attente)) NOTE("cadence du jeu introuvable : elle reste celle de l'ecran");
    NOTE("base prete : le coeur se recharge a chaud");   // le coeur est charge a la premiere image, hors de DllMain
}
#ifndef SANS_DLLMAIN
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID fin) {
    if (why == DLL_PROCESS_ATTACH) { DisableThreadLibraryCalls(h); ml = MLBind(); Demarre(); }
    if (why == DLL_PROCESS_DETACH && ml && fin) journal::Ecrit("%s", journal::FIN);   // fin != 0 : c'est le jeu qui se ferme
    return TRUE;
}
#endif
