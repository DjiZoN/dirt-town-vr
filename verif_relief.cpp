// Controle du relief sans le jeu : un faux SDL avec un vrai DirectX 12, une fausse scene, et la lecture en DirectX 11 comme dans le casque.
#include <d3d12.h>
#include <stdio.h>
// Detruit en tout dernier : a la fermeture, le mod ne doit avoir rien libere (sinon le jeu plante en se fermant).
static struct Dernier { ID3D12Resource* r = 0; int faux = 0; ~Dernier() { if (!r) return; r->AddRef(); const ULONG n = r->Release(); const bool ok = n >= 2; printf("%s : fermeture du jeu : rien n'est libere trop tard\n%s\n", ok ? "OK " : "NON", ok && !faux ? "RELIEF BON" : "ECHEC"); fflush(stdout); TerminateProcess(GetCurrentProcess(), !ok || faux); } } dernier;
#include "casque.h"
#include "cadence.h"
#pragma comment(lib, "d3d12.lib")
using winrt::com_ptr; using namespace relief;
static int faux; static void Dit(const char* q, bool ok) { printf("%s : %s\n", ok ? "OK " : "NON", q); faux += !ok; }
static com_ptr<ID3D12Device> D; static com_ptr<ID3D12CommandQueue> Q; static com_ptr<ID3D12DescriptorHeap> H; static int nr = 0, envoisN = 0; static uint8_t* ordre[16]; static int no_ = 0;
struct FauxTex { alignas(8) uint8_t c[0x60] = {}; uint8_t a[0x60] = {}; com_ptr<ID3D12Resource> r; D3D12_CPU_DESCRIPTOR_HANDLE h; };
static FauxTex* Tex(DXGI_FORMAT f, uint32_t sdl, int w, int h) {
    auto* t = new FauxTex; D3D12_HEAP_PROPERTIES p = {}; p.Type = D3D12_HEAP_TYPE_DEFAULT; D3D12_RESOURCE_DESC d = {}; d.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D; d.Width = w; d.Height = h; d.DepthOrArraySize = d.MipLevels = 1; d.Format = f; d.SampleDesc.Count = 1; d.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    winrt::check_hresult(D->CreateCommittedResource(&p, D3D12_HEAP_FLAG_NONE, &d, (D3D12_RESOURCE_STATES)0xC0, 0, IID_PPV_ARGS(t->r.put()))); t->h = H->GetCPUDescriptorHandleForHeapStart(); t->h.ptr += nr++ * D->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV); D->CreateRenderTargetView(t->r.get(), 0, t->h);
    A<uint32_t>(t->c, 4) = sdl; A<uint32_t>(t->c, 0xC) = w; A<uint32_t>(t->c, 0x10) = h; A<void*>(t->c, 0x28) = t->a; A<void*>(t->a, 0x20) = t->r.get(); return t; }
static uint8_t* Cmd() { auto* c = new uint8_t[0x200](); com_ptr<ID3D12CommandAllocator> al; com_ptr<ID3D12GraphicsCommandList> l; winrt::check_hresult(D->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(al.put()))); winrt::check_hresult(D->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, al.get(), 0, IID_PPV_ARGS(l.put()))); *(void**)c = c; A<void*>(c, 0x120) = l.detach(); al.detach(); return c; }
static void Etat(ID3D12GraphicsCommandList* l, ID3D12Resource* r, int a, int b) { D3D12_RESOURCE_BARRIER x = {}; x.Transition.pResource = r; x.Transition.StateBefore = (D3D12_RESOURCE_STATES)a; x.Transition.StateAfter = (D3D12_RESOURCE_STATES)b; l->ResourceBarrier(1, &x); }
static void Rempli(void* c, FauxTex* t, const float* k, const D3D12_RECT* q = 0) { auto* l = Liste(c); Etat(l, t->r.get(), 0xC0, 4); l->ClearRenderTargetView(t->h, k, q ? 1 : 0, q); Etat(l, t->r.get(), 4, 0xC0); }
static FauxTex *decor, *fenetre, *jauges; static double camX[8]; static int scenes = 0; static uint8_t chrono = 1; static int chronoVu[8];
static uint64_t FScene(uint8_t* d, void* e, void* s, const void* cam, float f, void* cmd) {   // un poteau a 2 m : sa place dans l'image depend de l'oeil
    if (!e || s != (void*)7 || f != .5f) faux++; camX[scenes & 7] = *(double*)cam; chronoVu[scenes & 7] = chrono; scenes++; const float gris[4] = { .2f, .2f, .2f, 0 }, rouge[4] = { 1, 0, 0, 0 };
    Rempli(cmd, decor, gris); const double k = tan(47.5 / 57.29577951308232), x = (0 - (*(double*)cam - 100)) / 2 / (k * 16 / 9); const int m = (int)(480 + x * 480); const D3D12_RECT q = { m - 8, 0, m + 8, 540 }; Rempli(cmd, decor, rouge, &q); A<void*>(d, 0x138) = decor->c; return 42; }
static void* FTex(void*, const void* ci) { const uint32_t* i = (const uint32_t*)ci; if (i[2] != 3 || i[5] != 1) faux++; jauges = Tex(DXGI_FORMAT_B8G8R8A8_UNORM, i[1], i[3], i[4]); return jauges->c; }
static void* FPasse(void* c, const void* t, uint32_t n, const void*) { if (n != 1) faux++; void* x = *(void**)t; if (jauges && x == jauges->c) { const float* k = (const float*)((uint8_t*)t + 16); if (A<uint32_t>((void*)t, 32) != 1 || k[3] != 0) faux++; Rempli(c, jauges, k); } static void* p[2]; p[0] = c; p[1] = x; return p; }
static uint64_t FUi(void* dd, void* c, void* p, void*) { FauxTex* t = ((void**)p)[1] == fenetre->c ? fenetre : jauges; if (dd != (void*)9) faux++; const float b[4] = { 0, .5f, 0, .5f }; const D3D12_RECT q = { 0, 0, 200, 540 }; Rempli(c, t, b, &q); return 45; }
static bool FSoumet(void* c) { auto* l = Liste(c); winrt::check_hresult(l->Close()); ID3D12CommandList* x = l; Q->ExecuteCommandLists(1, &x); ordre[no_++ & 15] = (uint8_t*)c; envoisN++; return true; }
static LONG WINAPI Plante(EXCEPTION_POINTERS* e) { void* p[12]; printf("PLANTE %08lX a +%llX\n", e->ExceptionRecord->ExceptionCode, (unsigned long long)((char*)e->ExceptionRecord->ExceptionAddress - (char*)GetModuleHandleW(0))); USHORT n = CaptureStackBackTrace(0, 12, p, 0); for (int i = 0; i < n; i++) printf(" +%llX", (unsigned long long)((char*)p[i] - (char*)GetModuleHandleW(0))); puts(""); TerminateProcess(GetCurrentProcess(), 3); return 0; }
static uint32_t tl, th; static float te;
int main() {
    SetUnhandledExceptionFilter(Plante);
    setvbuf(stdout, 0, _IONBF, 0);
    winrt::init_apartment(); com_ptr<IDXGIFactory6> f; com_ptr<IDXGIAdapter1> a; CreateDXGIFactory1(IID_PPV_ARGS(f.put())); f->EnumAdapterByGpuPreference(0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(a.put()));
    winrt::check_hresult(D3D12CreateDevice(a.get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(D.put()))); D3D12_COMMAND_QUEUE_DESC qd = {}; D->CreateCommandQueue(&qd, IID_PPV_ARGS(Q.put())); D3D12_DESCRIPTOR_HEAP_DESC hd = {}; hd.NumDescriptors = 16; hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV; D->CreateDescriptorHeap(&hd, IID_PPV_ARGS(H.put()));
    decor = Tex(DXGI_FORMAT_R8G8B8A8_UNORM, 4, 960, 540); fenetre = Tex(DXGI_FORMAT_B8G8R8A8_UNORM, 12, 1920, 1080);
    J = { FScene, FUi, FPasse, FSoumet, [](void*) -> void* { return Cmd(); }, [](void*) {}, FTex, &chrono, [](void* a, void* c) { if (*(void**)a) faux++; *(void**)a = c; }, [](void* a) { if (*(void**)a) FSoumet(*(void**)a); *(void**)a = 0; },
        [](uint8_t*, uint32_t l, uint32_t h, float e) { tl = l; th = h; te = e; } }; void* aff = 0;
    com_ptr<ID3D11Device> d; com_ptr<ID3D11DeviceContext> x; winrt::check_hresult(D3D11CreateDevice(a.get(), D3D_DRIVER_TYPE_UNKNOWN, 0, D3D11_CREATE_DEVICE_BGRA_SUPPORT, 0, 0, D3D11_SDK_VERSION, d.put(), 0, x.put()));
    alignas(8) uint8_t dess[0x200] = {}, cam[64] = {}; ((double*)cam)[0] = 100; A<float>(cam, 0x28) = 95; dess[0x120] = 5;
    auto image1 = [&] { uint8_t* e = Cmd(); uint8_t* c = Cmd(); if (relief::Scene(dess, e, (void*)7, cam, .5f, c) != 42) faux++; struct { void* t; uint8_t r[56]; } ct = { fenetre->c }; void* p = relief::Passe(c, &ct, 1, 0); if (relief::Ui((void*)9, c, p, 0) != 45) faux++; FSoumet(e); const int n0 = no_; relief::Range(&aff, c); J.vide(&aff); if (ordre[n0 & 15] != c) faux++; };
    Lecteur lec; bool neuve; image1(); relief::Taille(dess, 1920, 1080, .75f); Dit("pas en immersion : grandeur du jeu gardee", tl == 1920 && th == 1080 && te == .75f); Dit("pas en immersion : le jeu dessine une seule fois", scenes == 1 && !lec.Prend(d.get(), neuve) && camX[0] == 100);
    const tete::Pose q = tete::PoseDe(0, 0, 0, { 0, 1.6, 0 }); g_t = { image::Ms(), q, 95, true }; scenes = 0; envoisN = 0; relief::Taille(dess, 1920, 1080, .75f); Dit("en immersion : image a la forme du casque", tl == 1584 && th == 1440 && te == 1); image1();
    Dit("en immersion : deux yeux ecartes de 63 mm", scenes == 2 && fabs(camX[0] - (100 - .0315)) < 1e-6 && fabs(camX[1] - (100 + .0315)) < 1e-6); Dit("l'image du jeu part avant le deuxieme oeil", envoisN == 4); Dit("chronometre du jeu mis de cote puis remis", chronoVu[0] == 1 && chronoVu[1] == 0 && chrono == 1); Dit("rien de casse", !g_mort && dess[0x120] == 5); if (g_mort) puts(g_err);
    bool ok = false; for (int i = 0; i < 200 && !ok; i++) { ok = lec.Prend(d.get(), neuve); Sleep(5); } Dit("la paire arrive au casque", ok && lec.tag.ui && lec.v[lec.k][1] && lec.v[lec.k][2]); if (g_mort) puts(g_err);
    // dessin comme dans le casque
    casque::Fil fil; fil.dev = d.get(); fil.ctx = x.get(); fil.pinceau.Prepare(d.get()); fil.paire = lec; fil.capUi = tete::Cap(0); fil.ouUi = q.p; fil.centreUi = 0;
    D3D11_TEXTURE2D_DESC t = {}; t.Width = t.Height = 800; t.MipLevels = t.ArraySize = 1; t.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB; t.SampleDesc.Count = 1; t.BindFlags = D3D11_BIND_RENDER_TARGET; com_ptr<ID3D11Texture2D> cible, lit; d->CreateTexture2D(&t, 0, cible.put()); com_ptr<ID3D11RenderTargetView> v; d->CreateRenderTargetView(cible.get(), 0, v.put()); t.BindFlags = 0; t.Usage = D3D11_USAGE_STAGING; t.CPUAccessFlags = D3D11_CPU_ACCESS_READ; d->CreateTexture2D(&t, 0, lit.put());
    { const double p = image::Plan(tete::Cap(0), q.p, image::Loin(), 1.7, 1).p[1].z; image::g_loin = 300; const double l = image::Plan(tete::Cap(0), q.p, image::Loin(), 1.7, 1).p[1].z; Dit("menus : 2,4 m au depart, et la distance suit le reglage", fabs(p + 2.4) < 1e-9 && fabs(l + 3) < 1e-9); }
    int m[2]; uint32_t g[2], u[2]; const double Z = 45 / 57.29577951308232;
    for (int i = 0; i < 2; i++) { tete::Pose o = q; o.p.x = i ? .0315 : -.0315; fil.pinceau.Efface(x.get(), v.get()); fil.Relief(v.get(), 800, 800, { o, -Z, Z, Z, -Z }, i); x->CopyResource(lit.get(), cible.get()); D3D11_MAPPED_SUBRESOURCE mp; x->Map(lit.get(), 0, D3D11_MAP_READ, 0, &mp);
        auto P = [&](int px, int py) { const uint8_t* b = (uint8_t*)mp.pData + py * mp.RowPitch + 4 * px; return b[0] << 16 | b[1] << 8 | b[2]; }; int s = 0, n = 0; for (int k = 0; k < 800; k++) if ((P(k, 40) >> 16) > 150) { s += k; n++; } m[i] = n ? s / n : -1; g[i] = P(650, 40); u[i] = P(190, 330); x->Unmap(lit.get(), 0); }
    const int att = (int)(.0315 / 2 * 400); printf("poteau a 2 m : oeil gauche %d, droit %d (attendu %d et %d) ; gris %06X ; jauge %06X\n", m[0], m[1], 400 + att, 400 - att, g[0], u[0]);
    Dit("le poteau est a sa vraie place pour chaque oeil", abs(m[0] - 400 - att) <= 2 && abs(m[1] - 400 + att) <= 2); Dit("couleurs du decor justes", abs((int)(g[0] & 255) - 51) <= 2 && g[0] == g[1]);
    Dit("jauges transparentes par-dessus", (int)(u[0] >> 8 & 255) > 150 && (int)(u[0] >> 16 & 255) > 10 && (int)(u[0] >> 16 & 255) < 51);
    // cadence, changement de grandeur, relief a zero
    {   // cacher le bonhomme : seulement lui, seulement pendant le dessin
        static uint8_t site[0x16D00], l[3 * 0x120]; static double vu[3]; A<uint8_t*>(site, 0x16CB0) = l; A<uint64_t>(site, 0x16CB8) = 3; const SceneFn av = J.scene;
        for (int i = 0; i < 3; i++) { A<uint32_t>(l + i * 0x120, 0x6C) = i == 1 ? 4 : 5; double* p = (double*)(l + i * 0x120 + 0x40); p[0] = i == 2 ? 80 : 10.5; p[1] = 3; p[2] = 20; }
        J.scene = [](uint8_t*, void*, void*, const void*, float, void*) -> uint64_t { for (int i = 0; i < 3; i++) vu[i] = *(double*)(l + i * 0x120 + 0x48); return 7; };
        auto apres = [&] { for (int i = 0; i < 3; i++) if (*(double*)(l + i * 0x120 + 0x48) != 3) return false; return true; };
        g_cache = { image::Ms(), { 10, 4, 20 } }; Decor(0, 0, site, 0, 0, 0); Dit("bonhomme cache, le reste et les autres visibles", vu[0] < -900 && vu[1] == 3 && vu[2] == 3 && g_caches == 1 && apres());
        g_cache.ms = 0; Decor(0, 0, site, 0, 0, 0); Dit("sans demande : tout reste visible", vu[0] == 3 && apres()); J.scene = av;
    }
    g_t.ms = image::Ms(); g_t.monte = false; Dit("sortie de l'immersion : l'ecran tout de suite", !lec.Prend(d.get(), neuve)); g_t.monte = true;
    int recues = 0; for (int i = 0; i < 40; i++) { g_t.ms = image::Ms(); image1(); Sleep(8); if (lec.Prend(d.get(), neuve) && neuve) recues++; } printf("40 paires faites, %d lues, 2e oeil %.2f ms\n", recues, g_duree); Dit("cadence tenue", recues >= 35 && !g_mort);
    decor = Tex(DXGI_FORMAT_R8G8B8A8_UNORM, 4, 640, 360); g_t.ms = image::Ms(); image1(); Sleep(60); Dit("changement de grandeur", lec.Prend(d.get(), neuve) && neuve && lec.l == 640 && !lec.casse);
    g_force = 0; scenes = 0; g_t.ms = image::Ms(); image1(); Sleep(60); Dit("relief a zero : un seul dessin, camera au centre", scenes == 1 && camX[0] == 100 && lec.Prend(d.get(), neuve) && neuve && lec.tag.ecart == 0);
    {   // la cadence : une boucle qui demande sans arret, et des images de 5 ms, avec un accroc de 200 ms
        static int ch = 0, dm = -1; cadence::g_change = [](void* a, void* f, int c, int m) { ch++; dm = m; return a == (void*)5 && f == (void*)6 && !c; }; void* af = (void*)5;
        cadence::Regle(&af, (void*)6, false); Dit("sans casque : la synchro du jeu n'est pas touchee", ch == 0 && cadence::Heure(0)); for (int i = 0; i < 5; i++) cadence::Regle(&af, (void*)6, true); Dit("casque : l'ecran n'est plus attendu, change une seule fois", ch == 1 && dm == 1);
        int n = 0, serre = 0; double av = -99; for (double t = 0; t < 4000; t += .5) { if (t > 2000 && t < 2200) continue; if (cadence::Heure(t)) { cadence::Faite(t); n++; if (t - av < 15) serre++; av = t; } } printf("cadence : %d images en 3,8 s\n", n);
        Dit("45 images par seconde, sans rafale", n > 165 && n < 175 && serre <= 1); cadence::Regle(&af, (void*)6, false); Dit("sans casque : la synchro revient", ch == 2 && dm == 0);
        cadence::g_change = [](void*, void*, int, int m) { ch++; dm = m; return m != 1; }; ch = 0; for (int i = 0; i < 5; i++) cadence::Regle(&af, (void*)6, true); Dit("reglage refuse : le deuxieme choix, sans insister", ch == 2 && dm == 2 && cadence::g_mode == 2 && !cadence::g_rate); cadence::Regle(&af, (void*)6, false);
    }
    Sleep(720); Dit("plus d'images : on rend la main a l'ecran", !lec.Prend(d.get(), neuve)); fil.dev = 0; fil.ctx = 0; dernier.r = g_temoin.get(); dernier.r->AddRef(); dernier.faux = faux; exit(9);
}
