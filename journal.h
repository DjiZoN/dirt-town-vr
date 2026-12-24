// Le journal du mod : UN fichier, mods\vr_quest\journal_vr.log, a envoyer tel quel. La base et le coeur y ecrivent, avec l'heure.
// Il garde les dernieres parties (les vieilles s'effacent quand il depasse 4 Mo). Aucun nom d'utilisateur ni numero Steam n'y est ecrit.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dxgi1_6.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <string>
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "user32.lib")
namespace journal {
static const DWORD PLEIN = 4 << 20, GARDE = 2 << 20;
inline const wchar_t* Dossier() {                         // le dossier mods du jeu
    static wchar_t w[MAX_PATH] = L""; if (w[0]) return w;
    wchar_t d[MAX_PATH]; DWORD n = GetModuleFileNameW(0, d, MAX_PATH); while (n && d[n - 1] != L'\\' && d[n - 1] != L'/') n--; d[n] = 0;
    wcscat_s(d, L"mods\\"); wcscpy_s(w, d); return w;
}
inline std::wstring Fichier() { return std::wstring(Dossier()) + L"vr_quest\\journal_vr.log"; }
inline void Brut(const char* t, size_t n) {               // ajoute a la fin, d'un seul coup, et rien ne se perd si le jeu plante juste apres
    HANDLE h = CreateFileW(Fichier().c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 0, OPEN_ALWAYS, 0, 0);
    if (h == INVALID_HANDLE_VALUE) return; DWORD f; WriteFile(h, t, (DWORD)n, &f, 0); CloseHandle(h);
}
inline void Ecrit(const char* fmt, ...) {
    char b[2000]; SYSTEMTIME s; GetLocalTime(&s); int n = snprintf(b, sizeof b, "[%02d:%02d:%02d] ", s.wHour, s.wMinute, s.wSecond);
    va_list v; va_start(v, fmt); vsnprintf(b + n, sizeof b - n - 2, fmt, v); va_end(v);
    n = (int)strlen(b); b[n++] = '\r'; b[n++] = '\n'; Brut(b, n);
}
inline std::string Lis(const std::wstring& nom, DWORD max, bool fin) {   // le debut ou la fin d'un fichier, meme s'il est ouvert ailleurs
    HANDLE h = CreateFileW(nom.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) return "";
    LARGE_INTEGER g; GetFileSizeEx(h, &g); if (fin && g.QuadPart > max) { LARGE_INTEGER p; p.QuadPart = g.QuadPart - max; SetFilePointerEx(h, p, 0, FILE_BEGIN); }
    std::string s((size_t)(g.QuadPart < max ? g.QuadPart : max), 0); DWORD n = 0; if (!s.empty()) ReadFile(h, &s[0], (DWORD)s.size(), &n, 0); CloseHandle(h); s.resize(n); return s;
}
static const char* const FIN = "jeu ferme normalement";
// Une fois par partie, au demarrage du jeu.
inline void Debut(const char* jeu, const char* version, const char* branche, const char* chargeur) {
    const std::wstring f = Fichier(); WIN32_FILE_ATTRIBUTE_DATA a; const bool la = GetFileAttributesExW(f.c_str(), GetFileExInfoStandard, &a) && (a.nFileSizeLow || a.nFileSizeHigh);
    if (la && (a.nFileSizeHigh || a.nFileSizeLow > PLEIN)) {
        std::string s = Lis(f, GARDE, true); const size_t p = s.find('\n'); HANDLE h = CreateFileW(f.c_str(), GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS, 0, 0);
        if (h != INVALID_HANDLE_VALUE) { DWORD n; if (p != std::string::npos) WriteFile(h, s.data() + p + 1, (DWORD)(s.size() - p - 1), &n, 0); CloseHandle(h); }
    }
    const bool propre = !la || Lis(f, 400, true).find(FIN) != std::string::npos;
    SYSTEMTIME s; GetLocalTime(&s); char b[300]; const int n = snprintf(b, sizeof b, "\r\n========== PARTIE DU %04d-%02d-%02d %02d:%02d ==========\r\n", s.wYear, s.wMonth, s.wDay, s.wHour, s.wMinute); Brut(b, n);
    if (!propre) Ecrit("la partie d'avant n'a pas de ligne de fin : plantage, ou jeu arrete de force");
    Ecrit("jeu : Dirt Town %s %s, branche %s ; chargeur de mods %s", version ? version : "?", jeu ? jeu : "?", branche ? branche : "?", chargeur ? chargeur : "?");
}
inline std::string Registre(HKEY r, const char* cle, const char* nom) {
    char b[256] = ""; DWORD n = sizeof b; return RegGetValueA(r, cle, nom, RRF_RT_REG_SZ, 0, b, &n) ? std::string("?") : std::string(b);
}
// L'ordinateur et les mods. Appelee par le coeur : trop lent pour le chargement de la DLL.
inline void Machine() {
    const char* W = "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion"; SYSTEM_INFO si; GetSystemInfo(&si); MEMORYSTATUSEX m = { sizeof m }; GlobalMemoryStatusEx(&m);
    Ecrit("ordinateur : Windows %s, build %s ; %s, %lu fils ; memoire %.0f Go, libre %.1f Go", Registre(HKEY_LOCAL_MACHINE, W, "DisplayVersion").c_str(), Registre(HKEY_LOCAL_MACHINE, W, "CurrentBuildNumber").c_str(),
          Registre(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", "ProcessorNameString").c_str(), si.dwNumberOfProcessors, m.ullTotalPhys / 1073741824.0, m.ullAvailPhys / 1073741824.0);
    IDXGIFactory1* f = 0; if (SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&f)))) {
        IDXGIAdapter1* c = 0; for (UINT i = 0; f->EnumAdapters1(i, &c) == S_OK; i++) {
            DXGI_ADAPTER_DESC1 d; c->GetDesc1(&d); LARGE_INTEGER v = {}; c->CheckInterfaceSupport(__uuidof(IDXGIDevice), &v);
            if (!(d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)) Ecrit("carte graphique : %ls, %.1f Go, pilote %d.%d.%d.%d", d.Description, d.DedicatedVideoMemory / 1073741824.0, HIWORD(v.HighPart), LOWORD(v.HighPart), HIWORD(v.LowPart), LOWORD(v.LowPart));
            c->Release(); } f->Release(); }
    DEVMODEW e = {}; e.dmSize = sizeof e; if (EnumDisplaySettingsW(0, ENUM_CURRENT_SETTINGS, &e)) Ecrit("ecran : %lux%lu, %lu Hz", e.dmPelsWidth, e.dmPelsHeight, e.dmDisplayFrequency);
    const std::string s = Lis(std::wstring(Dossier()) + L"modloader.log", 1 << 17, false);      // les mods presents et les accroches de celui-ci
    for (size_t p = 0; p < s.size();) {
        size_t q = s.find('\n', p); if (q == std::string::npos) q = s.size(); std::string l = s.substr(p, q - p); p = q + 1; while (!l.empty() && l.back() == '\r') l.pop_back();
        if (!l.compare(0, 4, "mod ") || !l.compare(0, 5, "mods:") || !l.compare(0, 5, "game:") || !l.compare(0, 16, "vr_quest: hooked") || (!l.compare(0, 9, "vr_quest:") && l.find("refus") != std::string::npos)) Ecrit("chargeur : %.400s", l.c_str());
    }
}
}
