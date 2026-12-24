// Controle de la base sans le jeu : charge le vrai coeur, le remplace pendant que "le jeu" tourne, et essaie un fichier brise.
#define SANS_DLLMAIN
#include "socle.cpp"
#include <stdarg.h>
#include <string>
static std::string J; static int faux; static void* A[10]; static int na;
static void L(const char*, const char* f, ...) { char b[900]; va_list v; va_start(v, f); vsnprintf(b, sizeof b, f, v); va_end(v); J += b; J += "\n"; puts(b); }
static void To(const char*) {}
static uint64_t Jeu(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f, uint64_t g) { return a == 1 && b == 2 && c == 3 && d == 4 && e == 5 && f == 6 && g == 7 ? 42 : 0; }
static uint64_t Pj(uint64_t a, uint64_t b, uint64_t c, float d, float e, float f, uint64_t g, uint64_t h, uint32_t i, float* j, uint64_t k) { return a == 1 && b == 2 && c == 3 && d == 4 && e == 5 && f == 6 && g == 7 && h == 8 && i == 1 && !j && k == 11 ? 43 : 0; }
static uint64_t Sj(uint8_t* a, void* b, void* c, const void* d, float e, void* f) { return a == (uint8_t*)1 && b == (void*)2 && c == (void*)3 && d == (void*)4 && e == 5 && f == (void*)6 ? 44 : 0; }
static uint64_t Uj(void* a, void* b, void* c, void* d) { return a == (void*)1 && b == (void*)2 && c == (void*)3 && !d ? 45 : 0; }
static void* Bj(void* a, const void* b, uint32_t c, const void* d) { return a == (void*)1 && !b && c == 1 && !d ? (void*)46 : 0; }
static int rj, tj; static void Rj(void* a, void* b) { rj += a == (void*)1 && b == (void*)2; } static void Tj(uint8_t* a, uint32_t b, uint32_t c, float d) { tj += a == (uint8_t*)1 && b == 2 && c == 3 && d == 4; }
static uint64_t Aj(void* a, void* b) { return a == (void*)1 && b == (void*)2 ? 47 : 0; }
static int Hk(const char*, uint32_t, uint32_t, void* f, void** o) { void* const T[] = { (void*)Jeu, (void*)Pj, (void*)Pj, (void*)Sj, (void*)Bj, (void*)Uj, (void*)Rj, (void*)Tj, (void*)Jeu, (void*)Aj }; *o = T[na]; A[na++] = f; return 1; }
static int Kn(const char*, const char*, char* o, int n) { return snprintf(o, n, "Del"); }
static int St(const char*, const char*, char* o, int n) { return snprintf(o, n, "0"); }
static void Dit(const char* q, bool ok) { printf("%s : %s\n", ok ? "OK " : "NON", q); faux += !ok; }
static void Tourne(int ms) { for (const ULONGLONG t = GetTickCount64(); GetTickCount64() < t + ms; Sleep(10)) {
    if (((coeur::CamFn)A[0])(1, 2, 3, 4, 5, 6, 7) != 42 || ((coeur::PoseFn)A[1])(1, 2, 3, 4, 5, 6, 7, 8, 1, 0, 11) != 43 || ((coeur::PoseFn)A[2])(1, 2, 3, 4, 5, 6, 7, 8, 1, 0, 11) != 43) faux++;
    if (((coeur::SceneFn)A[3])((uint8_t*)1, (void*)2, (void*)3, (void*)4, 5, (void*)6) != 44 || ((coeur::PasseFn)A[4])((void*)1, 0, 1, 0) != (void*)46 || ((coeur::UiFn)A[5])((void*)1, (void*)2, (void*)3, 0) != 45) faux++;
    const int r0 = rj, t0 = tj; ((coeur::RangeFn)A[6])((void*)1, (void*)2); ((coeur::TailleFn)A[7])((uint8_t*)1, 2, 3, 4); if (rj != r0 + 1 || tj != t0 + 1 || ((coeur::MenuFn)A[8])(1, 2, 3, 4, 5, 6, 7) != 42 || ((coeur::AttenteFn)A[9])((void*)1, (void*)2) != 47) faux++; } }
static int Fois(const char* q) { int n = 0; for (size_t p = 0; (p = J.find(q, p)) != std::string::npos; p++) n++; return n; }
int main() {
    static MLApi a = {}; a.version = 5; a.Log = L; a.Toast = To; a.HookCall = Hk; a.KeyName = Kn; a.Setting = St; a.KeyHeld = [](const char*, const char*) { return 0; }; a.Session = [](auto...) { return 0; }; a.game_id = "8bc760ee0dcf"; ml = &a;
    { // le journal unique : trop gros, il garde la fin ; partie d'avant sans ligne de fin ; mauvaise version du jeu dite clairement
      const std::wstring jf = journal::Fichier(); DeleteFileW(jf.c_str()); std::string gros; for (int i = 0; gros.size() < journal::PLEIN + 1000; i++) gros += "ligne " + std::to_string(i) + " .................................................\n"; journal::Brut(gros.data(), gros.size());
      a.game_id = "autre"; Demarre(); std::string s = journal::Lis(jf, 1 << 26, false); Dit("journal trop gros : la fin est gardee", s.size() < journal::GARDE + 2000 && !s.compare(0, 6, "ligne ")); Dit("journal : fin manquante et version inconnue notees", s.find("pas de ligne de fin") != std::string::npos && s.find("version du jeu autre inconnue") != std::string::npos && !na);
      journal::Ecrit("%s", journal::FIN); const size_t k = s.size(); a.game_id = "8bc760ee0dcf"; Demarre(); s = journal::Lis(jf, 1 << 26, false).substr(k); Dit("journal : apres une fin normale, pas d'alerte", s.find("PARTIE DU") != std::string::npos && s.find("pas de ligne de fin") == std::string::npos); }
    Dit("dix accroches", na == 10 && g_base.relief); Tourne(100); Dit("avant le coeur : le jeu passe tel quel", !g_actif && !faux);
    Tourne(1300); Dit("coeur charge", g_actif && Fois("coeur recharge") == 1 && Fois("prete") == 2); coeur::Coeur* un = g_actif;
    Tourne(1200); Dit("fichier pareil : pas recharge", Fois("coeur recharge") == 1);
    wchar_t n[MAX_PATH]; swprintf_s(n, L"%s.neuf", g_source); CopyFileW(g_source, n, FALSE);
    HANDLE h = CreateFileW(n, FILE_WRITE_ATTRIBUTES, 0, 0, OPEN_EXISTING, 0, 0); FILETIME t; GetSystemTimeAsFileTime(&t); SetFileTime(h, 0, 0, &t); CloseHandle(h);
    Dit("remplacer le fichier pendant que le jeu tourne", MoveFileExW(n, g_source, MOVEFILE_REPLACE_EXISTING) != 0);
    Tourne(1500); Dit("nouveau coeur actif, ancien arrete", g_actif && g_actif != un && Fois("coeur recharge") == 2 && Fois("coeur arrete") == 1);
    coeur::Coeur* deux = g_actif; FILE* f = 0; _wfopen_s(&f, g_source, L"wb"); fputs("brise", f); fclose(f);
    Tourne(1500); Dit("fichier brise : l'ancien coeur continue", g_actif == deux && Fois("chargement refuse") == 1);
    { const std::string s = journal::Lis(journal::Fichier(), 1 << 26, true); char u[64] = ""; DWORD nu = sizeof u; GetEnvironmentVariableA("USERNAME", u, nu); Dit("journal : ordinateur, carte graphique, reglages, erreurs", s.find("ordinateur : Windows") != std::string::npos && s.find("carte graphique : ") != std::string::npos && s.find("reglages : casque") != std::string::npos && s.find("chargement refuse") != std::string::npos);
      Dit("journal : pas de nom d'utilisateur", u[0] && s.find(u) == std::string::npos); }
    Dit("aucun appel du jeu perdu", !faux); puts(faux ? "ECHEC" : "BASE BONNE"); return faux != 0;
}
