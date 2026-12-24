// Le relief : le jeu dessine son decor une fois par oeil, au meme instant du monde.
//   Scene()   remplace l'appel au dessin du decor : camera de l'oeil gauche, et copie de l'image ;
//   Taille()  donne au decor une grandeur faite pour le casque ;
//   Range()   apres l'envoi de l'image du jeu : redessine tout le decor pour l'oeil droit, puis les jauges et menus a part.
// Les images passent au casque par des textures partagees, avec la pose de tete qui a servi a les faire.
// SDL est dans le jeu 8bc760ee0dcf : texture SDL = { +0x04 format, +0x0C largeur, +0x10 hauteur, +0x28 texture active { +0x20 ID3D12Resource } },
// commandes SDL = { +0x00 appareil, +0x120 ID3D12GraphicsCommandList }. Au repos, une texture qu'on peut lire est dans l'etat 0xC0.
#pragma once
#include <d3d12.h>
#include <d3d11_4.h>
#include <dxgi1_6.h>
#include <winrt/base.h>
#include "image.h"
namespace relief {
typedef uint64_t (*SceneFn)(uint8_t* dess, void* envois, void* site, const void* cam, float f, void* cmd);
typedef uint64_t (*UiFn)(void* donnees, void* cmd, void* passe, void* r9);
typedef void* (*PasseFn)(void* cmd, const void* cibles, uint32_t n, const void* prof);
typedef bool (*SoumetFn)(void* cmd);
typedef void (*RangeFn)(void* aff, void* cmd);            // le jeu met ses commandes de cote dans l'afficheur (+0x78)...
typedef void (*VideFn)(void* aff);                        // ... et les envoie avec ceci (rien a faire s'il n'y en a pas)
typedef void (*TailleFn)(uint8_t* dess, uint32_t l, uint32_t h, float echelle);
struct Jeu { SceneFn scene; UiFn ui; PasseFn passe; SoumetFn soumet; void* (*prends)(void*); void (*finPasse)(void*); void* (*texture)(void*, const void*); uint8_t* chrono; RangeFn range; VideFn vide; TailleFn taille; };   // les fonctions du jeu
static Jeu J = {};
static const int N = 4;                                   // images en route : le casque lit la derniere finie
struct Tag { uint32_t no; double ms; tete::Pose tete; double angle, ecart; bool ui; };
struct Partage { winrt::com_ptr<ID3D12Resource> r[3]; HANDLE h[3] = {}; };
// Ces images ne sont JAMAIS rendues : a la fermeture du jeu, DirectX 12 est deja parti et les liberer fait planter (v0.6.3). Windows les reprend.
static SRWLOCK g_v = SRWLOCK_INIT; static Partage* const g_p = new Partage[N]; static Tag g_tag[N]; static int g_gen = 0, g_l = 0, g_h = 0; static bool g_lin = false;
static winrt::com_ptr<ID3D12Resource>& g_temoin = *new winrt::com_ptr<ID3D12Resource>; static volatile uint32_t* g_fini = 0;
static volatile LONG g_force = 100;                       // relief en % ; 0 = la meme image aux deux yeux
static volatile LONG g_net = 1440;                        // hauteur de l'image par oeil, en pixels ; 0 = celle du jeu
static const double FORME = 1.1;                          // largeur / hauteur : un oeil du casque voit un peu plus large que haut
static float g_yeux = 0.063f;                             // ecart des yeux donne par le casque
static char g_err[120] = ""; static bool g_mort = false; static int g_paires = 0, g_appels = 0;
static double g_duree = 0;                                // temps du deuxieme oeil sur le processeur (ms)

// La tete de cette image, dite par la camera du mod.
struct Tete { double ms; tete::Pose p; double angle; bool monte; };
static Tete g_t = {};
static struct { bool la; uint8_t* dess; void* site; uint8_t cam[64]; float f; Tag tag; int k; void* ui; uint32_t fmt; } g_im = {};
static void* g_uiTex = 0; static uint32_t g_uiFmt = 0, g_uiL = 0, g_uiH = 0;

template <class T> T& A(void* p, int o) { return *(T*)((uint8_t*)p + o); }
inline ID3D12Resource* Res(void* tex) { void* a = tex ? A<void*>(tex, 0x28) : 0; return a ? A<ID3D12Resource*>(a, 0x20) : 0; }
inline ID3D12GraphicsCommandList* Liste(void* cmd) { return A<ID3D12GraphicsCommandList*>(cmd, 0x120); }
inline bool Srgb(DXGI_FORMAT f) { return f == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB || f == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB; }
inline void Meurs(const char* t, HRESULT h = 0) { snprintf(g_err, sizeof g_err, "%s (%08lX)", t, (unsigned long)h); g_mort = true; }

static bool Prepare(ID3D12Resource* src) {                // textures partagees, a la taille de l'image du jeu
    const D3D12_RESOURCE_DESC s = src->GetDesc(); if (g_p[0].r[0] && (int)s.Width == g_l && (int)s.Height == g_h) return true;
    winrt::com_ptr<ID3D12Device> d; HRESULT r = src->GetDevice(IID_PPV_ARGS(d.put())); if (FAILED(r)) { Meurs("appareil", r); return false; }
    D3D12_HEAP_PROPERTIES hp = {}; hp.Type = D3D12_HEAP_TYPE_DEFAULT; Partage n[N];
    for (int k = 0; k < N; k++) for (int i = 0; i < 2; i++) {
        D3D12_RESOURCE_DESC t = {}; t.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D; t.Width = s.Width; t.Height = s.Height; t.DepthOrArraySize = t.MipLevels = 1; t.Format = s.Format; t.SampleDesc.Count = 1;
        t.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET | D3D12_RESOURCE_FLAG_ALLOW_SIMULTANEOUS_ACCESS;
        if (FAILED(r = d->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_SHARED, &t, D3D12_RESOURCE_STATE_COMMON, 0, IID_PPV_ARGS(n[k].r[i].put()))) || FAILED(r = d->CreateSharedHandle(n[k].r[i].get(), 0, GENERIC_ALL, 0, &n[k].h[i]))) { Meurs("texture partagee", r); return false; }
    }
    if (!g_temoin) {                                      // la carte y ecrit le numero de la derniere paire finie
        hp.Type = D3D12_HEAP_TYPE_READBACK; D3D12_RESOURCE_DESC b = {}; b.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER; b.Width = 256; b.Height = b.DepthOrArraySize = b.MipLevels = 1; b.SampleDesc.Count = 1; b.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        if (FAILED(r = d->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &b, D3D12_RESOURCE_STATE_COPY_DEST, 0, IID_PPV_ARGS(g_temoin.put()))) || FAILED(r = g_temoin->Map(0, 0, (void**)&g_fini))) { Meurs("temoin", r); return false; }
    }
    AcquireSRWLockExclusive(&g_v);
    static auto& vieux = *new std::vector<Partage>; for (int k = 0; k < N; k++) { if (g_p[k].r[0]) vieux.push_back(g_p[k]); g_p[k] = n[k]; g_tag[k] = {}; }   // la carte les lit peut-etre encore
    g_l = (int)s.Width; g_h = (int)s.Height; g_gen++; ReleaseSRWLockExclusive(&g_v); return true;
}
static void Copie(void* cmd, ID3D12Resource* src, ID3D12Resource* dst) {
    ID3D12GraphicsCommandList* l = Liste(cmd); D3D12_RESOURCE_BARRIER b = {}; b.Transition.pResource = src; b.Transition.StateBefore = (D3D12_RESOURCE_STATES)0xC0; b.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
    l->ResourceBarrier(1, &b); D3D12_TEXTURE_COPY_LOCATION s = {}, d = {}; s.pResource = src; d.pResource = dst; const D3D12_RESOURCE_DESC q = src->GetDesc(), w = dst->GetDesc();
    const D3D12_BOX x = { 0, 0, 0, (UINT)fmin((double)q.Width, (double)w.Width), (UINT)fmin(q.Height, w.Height), 1 }; l->CopyTextureRegion(&d, 0, 0, 0, &s, &x);
    D3D12_RESOURCE_STATES e = b.Transition.StateBefore; b.Transition.StateBefore = b.Transition.StateAfter; b.Transition.StateAfter = e; l->ResourceBarrier(1, &b);
}
// La camera du jeu, deplacee de cote (m) vers sa droite.
static void Decale(uint8_t* c, double cote) {
    const float* a = (const float*)(c + 0x20); const tete::V v = tete::Mul(tete::Vue(a[0], a[1], a[3]), tete::V{ cote, 0, 0 }); double* p = (double*)c; p[0] += v.x; p[1] += v.y; p[2] += v.z;
}
static bool Actif() { const Tete t = g_t; return !g_mort && t.monte && image::Ms() - t.ms <= 100; }
static void Taille(uint8_t* dess, uint32_t l, uint32_t h, float e) {   // le jeu etire ensuite l'image dans sa fenetre
    const int n = g_net; if (!Actif() || n <= 0) return J.taille(dess, l, h, e);
    J.taille(dess, (uint32_t)(n * FORME / 2 + .5) * 2, (uint32_t)n, 1.f);
}
// Le bonhomme du joueur, a cacher en premiere personne (a pied et en moto, jamais dans une machine). Le decor lit une liste (site+0x16CB0, nombre
// +0x16CB8, 0x120 octets chacun : +0x40 position double, +0x6C genre, 5 = personnage). On l'envoie 1 km sous terre pendant le dessin, puis on le remet.
struct Cache { double ms; double p[3]; }; static Cache g_cache = {}; static volatile LONG g_caches = 0;
struct Mis { double* y; double av; };
static int Enleve(void* site, Mis* m, int max) {
    __try {
        if (!g_cache.ms || image::Ms() - g_cache.ms > 200) return 0;
        uint8_t* l = A<uint8_t*>(site, 0x16CB0); const uint64_t nb = A<uint64_t>(site, 0x16CB8); if (!l || nb > 200000) return 0; int k = 0;
        for (uint64_t i = 0; i < nb && k < max; i++) { uint8_t* e = l + i * 0x120; if (A<uint32_t>(e, 0x6C) != 5) continue; double* p = (double*)(e + 0x40), d = 0;
            for (int j = 0; j < 3; j++) d += (p[j] - g_cache.p[j]) * (p[j] - g_cache.p[j]); if (!(d < 9)) continue; m[k++] = { p + 1, p[1] }; p[1] -= 1000; }
        return k;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
}
static uint64_t Decor(uint8_t* dess, void* envois, void* site, const void* cam, float f, void* cmd) {
    Mis m[64]; const int n = Enleve(site, m, 64); g_caches = n;
    const uint64_t r = J.scene(dess, envois, site, cam, f, cmd); for (int i = 0; i < n; i++) *m[i].y = m[i].av; return r;
}
static uint64_t Scene(uint8_t* dess, void* envois, void* site, const void* cam, float f, void* cmd) {
    static uint32_t no = 0; g_im.la = false; g_im.ui = 0; g_appels++;
    const Tete t = g_t;
    if (!cam || !cmd || !Actif() || fabs(A<float>((void*)cam, 0x28) - t.angle) > .5)   // pas en immersion : le jeu fait comme d'habitude
        return Decor(dess, envois, site, cam, f, cmd);
    const double e = g_yeux * g_force / 100.0; memcpy(g_im.cam, cam, 64); uint8_t g[64]; memcpy(g, cam, 64); Decale(g, -e / 2);
    const uint64_t r = Decor(dess, envois, site, g, f, cmd);
    ID3D12Resource* s = Res(A<void*>(dess, 0x138)); if (!s || !Prepare(s)) return r;
    if (!no && g_fini) no = *g_fini;
    g_im.k = ++no % N; g_im.tag = { no, image::Ms(), t.p, t.angle, e, false }; AcquireSRWLockExclusive(&g_v); g_tag[g_im.k] = {}; ReleaseSRWLockExclusive(&g_v);
    Copie(cmd, s, g_p[g_im.k].r[0].get()); g_im.dess = dess; g_im.site = site; g_im.f = f; g_im.la = true; return r;
}
static void* Passe(void* cmd, const void* cibles, uint32_t n, const void* prof) {   // la passe des jauges : de quel format est la fenetre ?
    if (g_im.la && cibles && n) { void* t = *(void**)cibles; if (t) { g_im.fmt = A<uint32_t>(t, 4); g_uiL = A<uint32_t>(t, 0xC); g_uiH = A<uint32_t>(t, 0x10); } }
    return J.passe(cmd, cibles, n, prof);
}
static uint64_t Ui(void* donnees, void* cmd, void* passe, void* r9) { if (g_im.la && !r9) g_im.ui = donnees; return J.ui(donnees, cmd, passe, r9); }

static void Jauges(void* dev, void* cmd) {                // les jauges et menus seuls, sur fond transparent
    static uint32_t l = 0, h = 0; Partage& p = g_p[g_im.k];
    if (!g_uiTex || g_uiFmt != g_im.fmt || l != g_uiL || h != g_uiH) {
        const uint32_t ci[9] = { 0, g_im.fmt, 3, g_uiL, g_uiH, 1, 1, 0, 0 }; g_uiTex = J.texture(dev, ci); g_uiFmt = g_im.fmt; l = g_uiL; h = g_uiH; if (!g_uiTex) return; }
    ID3D12Resource* s = Res(g_uiTex); if (!s) return;
    const D3D12_RESOURCE_DESC q = s->GetDesc(); g_lin = Srgb(q.Format); const D3D12_RESOURCE_DESC w = p.r[2] ? p.r[2]->GetDesc() : D3D12_RESOURCE_DESC{};
    if (!p.r[2] || q.Width != w.Width || q.Height != w.Height) {
        winrt::com_ptr<ID3D12Device> d; if (FAILED(s->GetDevice(IID_PPV_ARGS(d.put())))) return; D3D12_HEAP_PROPERTIES hp = {}; hp.Type = D3D12_HEAP_TYPE_DEFAULT; winrt::com_ptr<ID3D12Resource> n; HANDLE hh = 0;
        D3D12_RESOURCE_DESC t = q; t.Alignment = 0; t.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN; t.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET | D3D12_RESOURCE_FLAG_ALLOW_SIMULTANEOUS_ACCESS;
        if (FAILED(d->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_SHARED, &t, D3D12_RESOURCE_STATE_COMMON, 0, IID_PPV_ARGS(n.put()))) || FAILED(d->CreateSharedHandle(n.get(), 0, GENERIC_ALL, 0, &hh))) return;
        static auto& vieux = *new std::vector<winrt::com_ptr<ID3D12Resource>>; AcquireSRWLockExclusive(&g_v); if (p.r[2]) vieux.push_back(p.r[2]); p.r[2] = n; p.h[2] = hh; g_gen++; ReleaseSRWLockExclusive(&g_v);
    }
    struct Cible { void* t; uint32_t mip, couche; float c[4]; uint32_t charge, garde; void* rt; uint32_t a, b; uint8_t cy[8]; } c = {}; c.t = g_uiTex; c.charge = 1;   // effacer, puis garder
    static_assert(sizeof(Cible) == 64, "SDL_GPUColorTargetInfo");
    void* pa = J.passe(cmd, &c, 1, 0); if (!pa) return; J.ui(g_im.ui, cmd, pa, 0); J.finPasse(pa); Copie(cmd, s, p.r[2].get()); g_im.tag.ui = true;
}
static void Droit(void* dev) {
    const double t0 = image::Ms(); void* envois = J.prends(dev); void* cmd = J.prends(dev); if (!envois || !cmd) { Meurs("commandes"); return; }
    if (g_im.tag.ecart > 0) {
        uint8_t c[64]; memcpy(c, g_im.cam, 64); Decale(c, g_im.tag.ecart / 2);
        const uint8_t ch = J.chrono ? *J.chrono : 0; if (J.chrono) *J.chrono = 0;
        Decor(g_im.dess, envois, g_im.site, c, g_im.f, cmd); if (J.chrono) *J.chrono = ch;
        ID3D12Resource* s = Res(A<void*>(g_im.dess, 0x138)); if (s) Copie(cmd, s, g_p[g_im.k].r[1].get());
    }
    if (g_im.ui && g_im.fmt) Jauges(dev, cmd);
    winrt::com_ptr<ID3D12GraphicsCommandList2> l2; const HRESULT r = Liste(cmd)->QueryInterface(IID_PPV_ARGS(l2.put()));
    if (SUCCEEDED(r)) { const D3D12_WRITEBUFFERIMMEDIATE_PARAMETER w = { g_temoin->GetGPUVirtualAddress(), g_im.tag.no }; const D3D12_WRITEBUFFERIMMEDIATE_MODE m = D3D12_WRITEBUFFERIMMEDIATE_MODE_MARKER_OUT; l2->WriteBufferImmediate(1, &w, &m); }
    else Meurs("temoin refuse", r);
    J.soumet(envois); J.soumet(cmd);
    AcquireSRWLockExclusive(&g_v); g_tag[g_im.k] = g_im.tag; g_paires++; g_duree = g_duree * .95 + (image::Ms() - t0) * .05; ReleaseSRWLockExclusive(&g_v);
}
static void DroitGarde(void* dev) { __try { Droit(dev); } __except (EXCEPTION_EXECUTE_HANDLER) { Meurs("faute pendant le deuxieme oeil", (HRESULT)GetExceptionCode()); } }
static void Range(void* aff, void* cmd) {
    void* dev = g_im.la && cmd ? *(void**)cmd : 0; J.range(aff, cmd);
    if (dev && !g_mort) { J.vide(aff); DroitGarde(dev); }   // l'image du jeu part d'abord : le deuxieme oeil reprend ses tampons
    g_im.la = false;
}

// ---- cote casque ----
struct Lecteur {
    int gen = -1, k = -1; Tag tag = {}; bool lin = false, casse = false; int l = 0, h = 0; winrt::com_ptr<ID3D11ShaderResourceView> v[N][3];
    // vrai si une paire recente est prete ; "neuve" si elle vient d'arriver
    bool Prend(ID3D11Device* d, bool& neuve) {
        neuve = false; if (casse || !g_fini) return false;
        const Tete t = g_t; if (!t.monte && image::Ms() - t.ms < 300) return false;   // le jeu vient de sortir de l'immersion : l'ecran tout de suite, sans image figee
        AcquireSRWLockShared(&g_v);
        if (gen != g_gen) { gen = g_gen; k = -1; winrt::com_ptr<ID3D11Device1> d1; HRESULT r = d->QueryInterface(IID_PPV_ARGS(d1.put()));
            for (int i = 0; i < N; i++) for (int j = 0; j < 3; j++) { v[i][j] = nullptr; if (!g_p[i].h[j] || FAILED(r)) continue; winrt::com_ptr<ID3D11Texture2D> t;
                if (SUCCEEDED(r = d1->OpenSharedResource1(g_p[i].h[j], IID_PPV_ARGS(t.put())))) r = d->CreateShaderResourceView(t.get(), 0, v[i][j].put()); }
            if (FAILED(r)) { casse = true; Meurs("le casque ne peut pas lire les images", r); } }
        const uint32_t fini = *g_fini; int m = -1; for (int i = 0; i < N; i++) if (g_tag[i].no && (int32_t)(fini - g_tag[i].no) >= 0 && (m < 0 || (int32_t)(g_tag[i].no - g_tag[m].no) > 0)) m = i;
        if (m >= 0 && (k < 0 || g_tag[m].no != tag.no)) { k = m; tag = g_tag[m]; neuve = true; } lin = g_lin; l = g_l; h = g_h; ReleaseSRWLockShared(&g_v);
        return !casse && k >= 0 && v[k][0] && image::Ms() - tag.ms < 700;
    }
};
}
