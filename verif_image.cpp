// Controle de l'image sans le casque : capture une vraie fenetre a quatre couleurs, la dessine comme pour un oeil, et regarde les points.
#include "casque.h"
static int faux; static void Dit(const char* q, bool ok) { printf("%s : %s\n", ok ? "OK " : "NON", q); faux += !ok; }
static LRESULT CALLBACK Pr(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m != WM_PAINT) return DefWindowProcW(h, m, w, l);
    PAINTSTRUCT p; HDC d = BeginPaint(h, &p); RECT c; GetClientRect(h, &c); const COLORREF k[4] = { RGB(200,0,0), RGB(0,200,0), RGB(0,0,200), RGB(200,200,0) };
    for (int i = 0; i < 4; i++) { RECT r = { i & 1 ? c.right/2 : 0, i & 2 ? c.bottom/2 : 0, i & 1 ? c.right : c.right/2, i & 2 ? c.bottom : c.bottom/2 }; HBRUSH b = CreateSolidBrush(k[i]); FillRect(d, &r, b); DeleteObject(b); }
    EndPaint(h, &p); return 0;
}
static void Pompe(HWND h, int ms) { for (const double t = image::Ms(); image::Ms() < t + ms; Sleep(5)) { MSG m; while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) DispatchMessageW(&m); InvalidateRect(h, 0, 0); } }
int main() {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); winrt::init_apartment();
    WNDCLASSW wc = {}; wc.lpfnWndProc = Pr; wc.lpszClassName = L"essai_image"; RegisterClassW(&wc);
    HWND h = CreateWindowExW(WS_EX_NOACTIVATE, L"essai_image", L"essai VR", WS_OVERLAPPEDWINDOW, 60, 60, 976, 579, 0, 0, 0, 0); ShowWindow(h, SW_SHOWNOACTIVATE); Pompe(h, 200);
    IDXGIFactory6* f = 0; IDXGIAdapter1* a = 0; CreateDXGIFactory1(IID_PPV_ARGS(&f)); f->EnumAdapterByGpuPreference(0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&a));   // la carte du casque, pas celle de l'ecran
    ID3D11Device* d = 0; ID3D11DeviceContext* x = 0; D3D11CreateDevice(a, D3D_DRIVER_TYPE_UNKNOWN, 0, D3D11_CREATE_DEVICE_BGRA_SUPPORT, 0, 0, D3D11_SDK_VERSION, &d, 0, &x);
    image::Capture film; film.dev = d; film.ctx = x; image::Pinceau p; p.Prepare(d); int n = 0; double age = 0;
    for (int i = 0; i < 60; i++) { Pompe(h, 15); if (film.Prend()) { n++; age += image::Ms() - film.quand; } }
    RECT c; GetClientRect(h, &c); printf("capture %dx%d, fenetre %ldx%ld, %d images, age %.1f ms\n", film.w, film.ht, c.right, c.bottom, n, n ? age / n : 0);
    Dit("la fenetre est capturee en continu", n > 15); Dit("sans la barre de titre", film.w == c.right && film.ht == c.bottom);
    D3D11_TEXTURE2D_DESC t = {}; t.Width = 400; t.Height = 400; t.MipLevels = t.ArraySize = 1; t.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB; t.SampleDesc.Count = 1; t.BindFlags = D3D11_BIND_RENDER_TARGET;
    ID3D11Texture2D *cible = 0, *lit = 0; d->CreateTexture2D(&t, 0, &cible); ID3D11RenderTargetView* v = 0; d->CreateRenderTargetView(cible, 0, &v); t.Usage = D3D11_USAGE_STAGING; t.BindFlags = 0; t.CPUAccessFlags = D3D11_CPU_ACCESS_READ; d->CreateTexture2D(&t, 0, &lit);
    auto point = [&](int px, int py) { x->CopyResource(lit, cible); D3D11_MAPPED_SUBRESOURCE m; x->Map(lit, 0, D3D11_MAP_READ, 0, &m); const uint8_t* q = (uint8_t*)m.pData + py * m.RowPitch + 4 * px; const uint32_t r = q[0] << 16 | q[1] << 8 | q[2]; x->Unmap(lit, 0); return r; };
    auto coul = [](uint32_t p) { auto b = [](int v) { return v > 190 && v < 210 ? 1 : v < 6 ? 0 : 9; }; return b(p >> 16 & 255) * 100 + b(p >> 8 & 255) * 10 + b(p & 255); };
    // tete tournee et penchee ; l'image faite a cet instant doit remplir la meme direction
    const tete::Pose q = tete::PoseDe(.6, .3, .1, { .2, 1.6, -.1 }); image::g_retard = 0; image::Note(q, 95, true); image::Scene s; s.Place(true, image::Ms(), film.w, film.ht, q); Dit("mode immersif reconnu", s.pret && !s.ecran);
    const double A = 45 / 57.29577951308232; p.Efface(x, v); p.Peint(x, v, 400, 400, { q, -A, A, A, -A }, &s.c, film.vue.get());
    Dit("quatre coins a leur place, couleurs justes", coul(point(100, 100)) == 100 && coul(point(300, 100)) == 10 && coul(point(100, 300)) == 1 && coul(point(300, 300)) == 110); Dit("aucun bord noir", coul(point(1, 1)) == 100 && coul(point(398, 398)) == 110);
    // la tete tourne encore de 10 degres a droite avant la prochaine image : le decor doit glisser vers la gauche de tan(10)
    const tete::Pose q2 = tete::PoseDe(10 / 57.29577951308232, 0, 0, { 0, 0, 0 }), q0 = tete::PoseDe(0, 0, 0, { 0, 0, 0 }); Sleep(3); image::Note(q0, 95, true); s.Place(true, image::Ms(), film.w, film.ht, q0); p.Efface(x, v); p.Peint(x, v, 400, 400, { q2, -A, A, A, -A }, &s.c, film.vue.get());
    int bord = 0; for (int i = 0; i < 400 && !bord; i++) if (coul(point(i, 60)) == 10) bord = i; printf("milieu du decor a %d (attendu %.0f)\n", bord, 200 - 200 * tan(10 / 57.29577951308232)); Dit("la tete tourne plus vite que le jeu : le decor reste en place", abs(bord - 165) <= 2);
    // plus de nouvelles du jeu : grand ecran
    Sleep(720); s.Place(true, image::Ms(), film.w, film.ht, q2); p.Efface(x, v); p.Peint(x, v, 400, 400, { q2, -A, A, A, -A }, &s.c, film.vue.get());
    Dit("menu : grand ecran droit devant", s.ecran && coul(point(150, 170)) == 100 && coul(point(250, 230)) == 110 && point(200, 10) == 0);
    p.Efface(x, v); p.Peint(x, v, 400, 400, { tete::PoseDe(10 / 57.29577951308232 + 3.1, 0, 0, {}), -A, A, A, -A }, &s.c, film.vue.get()); Dit("ecran derriere soi : rien", point(200, 200) == 0);
    SetWindowPos(h, 0, 0, 0, 700, 450, SWP_NOMOVE | SWP_NOACTIVATE | SWP_NOZORDER); for (int i = 0; i < 40; i++) { Pompe(h, 15); film.Prend(); } GetClientRect(h, &c); Dit("fenetre changee de grandeur", film.w == c.right && film.ht == c.bottom);
    film.Stop(); DestroyWindow(h); puts(faux ? "ECHEC" : "IMAGE BONNE"); return faux != 0;
}
