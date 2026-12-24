// L'image du jeu dans le casque. Windows capture la fenetre du jeu (sans toucher a son moteur), et on la dessine une fois par oeil :
//   mode immersif : exactement la ou la tete regardait quand le jeu a fait cette image, avec le meme angle de vue ;
//   sinon (menus, camera libre) : un grand ecran fixe devant le joueur.
#pragma once
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>
#include <windows.graphics.capture.interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <dwmapi.h>
#include "tete.h"
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "windowsapp.lib")
namespace image {
namespace cap = winrt::Windows::Graphics::Capture;
namespace wdx = winrt::Windows::Graphics::DirectX;
inline double Ms() { static LARGE_INTEGER f = [] { LARGE_INTEGER x; QueryPerformanceFrequency(&x); return x; }(); LARGE_INTEGER n; QueryPerformanceCounter(&n); return n.QuadPart * 1000.0 / f.QuadPart; }

// Ce que le jeu dit a chaque image : ou etait la tete, et l'angle de vue. L'image arrive un peu plus tard : on la rattache a sa tete.
struct Marque { double ms; tete::Pose tete; double angle; bool monte; };
static SRWLOCK g_vm = SRWLOCK_INIT; static Marque g_marques[64]; static int g_nm = 0; static volatile LONG g_retard = 35, g_centre = 0;
inline void Note(const tete::Pose& p, double angle, bool monte) { AcquireSRWLockExclusive(&g_vm); g_marques[g_nm++ % 64] = { Ms(), p, angle, monte }; ReleaseSRWLockExclusive(&g_vm); }
// La marque d'une image capturee a "ms". Rien depuis 0,7 s = le jeu est dans un menu.
inline bool Trouve(double ms, Marque& m) {
    bool ok = false; AcquireSRWLockShared(&g_vm);
    for (int i = g_nm - 1; i >= 0 && i > g_nm - 64; i--) { const Marque& x = g_marques[i % 64]; if (x.ms > ms) continue; ok = ms - x.ms < 700; m = x; break; }
    ReleaseSRWLockShared(&g_vm); return ok;
}

inline HWND Fenetre() {
    struct R { HWND h; LONG s; } r = { 0, 0 };
    EnumWindows([](HWND h, LPARAM l) -> BOOL { DWORD p; GetWindowThreadProcessId(h, &p); RECT c;
        if (p == GetCurrentProcessId() && IsWindowVisible(h) && !IsIconic(h) && !GetWindow(h, GW_OWNER) && GetClientRect(h, &c) && c.right * c.bottom > ((R*)l)->s) *(R*)l = { h, c.right * c.bottom };
        return TRUE; }, (LPARAM)&r);
    return r.s > 320 * 200 ? r.h : 0;
}
struct __declspec(uuid("f2cdd966-22ae-5ea1-9596-3a289344c3be")) ISansBord : IInspectable { virtual HRESULT __stdcall get_IsBorderRequired(boolean*) = 0; virtual HRESULT __stdcall put_IsBorderRequired(boolean) = 0; };

struct Capture {
    ID3D11Device* dev = 0; ID3D11DeviceContext* ctx = 0; HWND h = 0; double essai = 0, quand = 0; int w = 0, ht = 0, images = 0;
    wdx::Direct3D11::IDirect3DDevice wd{ nullptr }; cap::GraphicsCaptureItem item{ nullptr }; cap::Direct3D11CaptureFramePool pool{ nullptr }; cap::GraphicsCaptureSession ses{ nullptr };
    winrt::Windows::Graphics::SizeInt32 taille{};
    winrt::com_ptr<ID3D11Texture2D> tex; winrt::com_ptr<ID3D11ShaderResourceView> vue;
    void Stop() { try { if (ses) ses.Close(); if (pool) pool.Close(); } catch (...) {} ses = nullptr; pool = nullptr; item = nullptr; h = 0; }
    bool Lance() {                                        // cherche la fenetre du jeu, une fois par seconde
        if (h && IsWindow(h)) return true;
        if (Ms() < essai) return false; essai = Ms() + 1000; Stop();
        const HWND f = Fenetre(); if (!f) return false;
        if (!wd) { winrt::com_ptr<IDXGIDevice> dx; winrt::check_hresult(dev->QueryInterface(dx.put())); winrt::com_ptr<IInspectable> i;
            winrt::check_hresult(CreateDirect3D11DeviceFromDXGIDevice(dx.get(), i.put())); wd = i.as<wdx::Direct3D11::IDirect3DDevice>(); }
        const auto io = winrt::get_activation_factory<cap::GraphicsCaptureItem, IGraphicsCaptureItemInterop>();
        winrt::check_hresult(io->CreateForWindow(f, winrt::guid_of<ABI::Windows::Graphics::Capture::IGraphicsCaptureItem>(), winrt::put_abi(item)));
        taille = item.Size();
        pool = cap::Direct3D11CaptureFramePool::CreateFreeThreaded(wd, wdx::DirectXPixelFormat::B8G8R8A8UIntNormalized, 2, taille);
        ses = pool.CreateCaptureSession(item);
        ISansBord* sb = 0; if (SUCCEEDED(((IUnknown*)winrt::get_abi(ses))->QueryInterface(__uuidof(ISansBord), (void**)&sb))) { sb->put_IsBorderRequired(0); sb->Release(); }
        ses.StartCapture(); h = f; return true;
    }
    bool Prend() {                                        // vrai s'il y a une nouvelle image
        if (!Lance()) return false;
        cap::Direct3D11CaptureFrame f{ nullptr }; for (;;) { auto n = pool.TryGetNextFrame(); if (!n) break; if (f) f.Close(); f = n; }
        if (!f) return false;
        const auto cs = f.ContentSize(); winrt::com_ptr<ID3D11Texture2D> src;
        winrt::check_hresult(f.Surface().as<Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess>()->GetInterface(IID_PPV_ARGS(src.put())));
        D3D11_TEXTURE2D_DESC sd; src->GetDesc(&sd);
        RECT c = {}, b = {}; POINT o = { 0, 0 }; GetClientRect(h, &c); ClientToScreen(h, &o); if (FAILED(DwmGetWindowAttribute(h, DWMWA_EXTENDED_FRAME_BOUNDS, &b, sizeof b))) b = { o.x, o.y, 0, 0 };
        const int L = (int)fmin(cs.Width, sd.Width), H = (int)fmin(cs.Height, sd.Height), x = (int)fmax(0, fmin(o.x - b.left, L - 1)), y = (int)fmax(0, fmin(o.y - b.top, H - 1));   // sans la barre de titre
        const int nw = (int)fmin(c.right, L - x), nh = (int)fmin(c.bottom, H - y);
        const bool bon = nw > 16 && nh > 16;
        if (bon) {
            if (!tex || nw != w || nh != ht) {
                D3D11_TEXTURE2D_DESC d = {}; d.Width = nw; d.Height = nh; d.MipLevels = d.ArraySize = 1; d.Format = DXGI_FORMAT_B8G8R8A8_TYPELESS; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
                tex = nullptr; vue = nullptr; winrt::check_hresult(dev->CreateTexture2D(&d, 0, tex.put()));
                D3D11_SHADER_RESOURCE_VIEW_DESC v = {}; v.Format = DXGI_FORMAT_B8G8R8A8_UNORM_SRGB; v.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D; v.Texture2D.MipLevels = 1;
                winrt::check_hresult(dev->CreateShaderResourceView(tex.get(), &v, vue.put())); w = nw; ht = nh;
            }
            const D3D11_BOX q = { (UINT)x, (UINT)y, 0, (UINT)(x + nw), (UINT)(y + nh), 1 }; ctx->CopySubresourceRegion(tex.get(), 0, 0, 0, 0, src.get(), 0, &q);
            quand = f.SystemRelativeTime().count() / 10000.0; images++;
        }
        f.Close();
        if (cs.Width > 0 && cs.Height > 0 && (cs.Width != taille.Width || cs.Height != taille.Height)) { taille = cs; pool.Recreate(wd, wdx::DirectXPixelFormat::B8G8R8A8UIntNormalized, 2, taille); }
        return bon;
    }
};

struct Coins { tete::V p[4]; };                           // haut gauche, haut droite, bas gauche, bas droite
inline Coins Plan(const tete::M& r, tete::V o, double loin, double dl, double dh) {
    Coins c; for (int i = 0; i < 4; i++) { const tete::V v = tete::Mul(r, tete::V{ i & 1 ? dl : -dl, i & 2 ? -dh : dh, -loin }); c.p[i] = { o.x + v.x, o.y + v.y, o.z + v.z }; } return c;
}
// L'ecran des menus et le panneau des jauges : fixes dans la piece, 3,4 m de large, a la distance choisie par le joueur.
static volatile LONG g_loin = 240;                        // en centimetres
inline double Loin() { return g_loin / 100.0; }
static const double LARGE = 1.7;
// Ou mettre l'image dans la piece.
struct Scene {
    Coins c = {}; bool ecran = false, pret = false; LONG centre = 0; tete::M cap; tete::V ou;
    void Place(bool neuve, double quand, int w, int h, const tete::Pose& t) {
        if (!w || !h) return; const double forme = (double)w / h; Marque m; const bool la = Trouve(quand - g_retard, m) && Ms() - quand < 700;
        if (la && m.monte) { if (neuve || ecran || !pret) { const double k = tan(m.angle / 2 / 57.29577951308232) * 10; c = Plan(tete::Mat(m.tete), m.tete.p, 10, k * forme, k); } ecran = false; pret = true; return; }
        if (!ecran || !pret || centre != g_centre) { double a, b, g; tete::Angles(tete::Mat(t), a, b, g); cap = tete::Cap(a); ou = t.p; centre = g_centre; }
        c = Plan(cap, ou, Loin(), LARGE, LARGE / forme); ecran = pret = true;
    }
};
struct Oeil { tete::Pose p; double g, d, h, b; };         // angles des bords du champ de vue (rad)
struct Pinceau {
    winrt::com_ptr<ID3D11VertexShader> vs; winrt::com_ptr<ID3D11PixelShader> ps; winrt::com_ptr<ID3D11Buffer> cb; winrt::com_ptr<ID3D11SamplerState> ss; winrt::com_ptr<ID3D11RasterizerState> rs; winrt::com_ptr<ID3D11BlendState> bs;
    void Prepare(ID3D11Device* d) {
        // mode (c[4].x) : 0 image deja en lumiere vraie ; 1 image a convertir ; 2 et 3 pareil, avec transparence ; 4 blanc (la souris)
        static const char S[] = "cbuffer C:register(b0){float4 c[5];};Texture2D t:register(t0);SamplerState s:register(s0);struct O{float4 p:SV_Position;float2 u:T;};"
            "O V(uint i:SV_VertexID){O o;o.p=c[i];o.u=float2(i&1,i>>1);return o;}float3 L(float3 x){return x<=0.04045?x/12.92:pow(abs((x+0.055)/1.055),2.4);}"
            "float4 P(O o):SV_Target{int m=(int)c[4].x;if(m==4)return 1;float4 x=t.Sample(s,o.u);if(m<2)return float4(m?L(saturate(x.rgb)):x.rgb,1);"
            "if(m==2||x.a<=0)return float4(x.rgb,x.a);return float4(L(saturate(x.rgb/x.a))*x.a,x.a);}";
        winrt::com_ptr<ID3DBlob> a, b;
        winrt::check_hresult(D3DCompile(S, sizeof S - 1, 0, 0, 0, "V", "vs_5_0", 0, 0, a.put(), 0)); winrt::check_hresult(D3DCompile(S, sizeof S - 1, 0, 0, 0, "P", "ps_5_0", 0, 0, b.put(), 0));
        winrt::check_hresult(d->CreateVertexShader(a->GetBufferPointer(), a->GetBufferSize(), 0, vs.put())); winrt::check_hresult(d->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), 0, ps.put()));
        D3D11_BUFFER_DESC bd = {}; bd.ByteWidth = 80; bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER; winrt::check_hresult(d->CreateBuffer(&bd, 0, cb.put()));
        D3D11_SAMPLER_DESC sd = {}; sd.Filter = D3D11_FILTER_ANISOTROPIC; sd.MaxAnisotropy = 4; sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP; sd.MaxLOD = D3D11_FLOAT32_MAX; winrt::check_hresult(d->CreateSamplerState(&sd, ss.put()));
        D3D11_RASTERIZER_DESC rd = {}; rd.FillMode = D3D11_FILL_SOLID; rd.CullMode = D3D11_CULL_NONE; rd.DepthClipEnable = TRUE; winrt::check_hresult(d->CreateRasterizerState(&rd, rs.put()));
        D3D11_BLEND_DESC m = {}; auto& q = m.RenderTarget[0]; q.BlendEnable = TRUE; q.SrcBlend = q.SrcBlendAlpha = D3D11_BLEND_ONE; q.DestBlend = q.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA; q.BlendOp = q.BlendOpAlpha = D3D11_BLEND_OP_ADD; q.RenderTargetWriteMask = 15; winrt::check_hresult(d->CreateBlendState(&m, bs.put()));
    }
    void Efface(ID3D11DeviceContext* x, ID3D11RenderTargetView* rtv) { const float noir[4] = { 0, 0, 0, 1 }; x->ClearRenderTargetView(rtv, noir); }
    void Peint(ID3D11DeviceContext* x, ID3D11RenderTargetView* rtv, int w, int h, const Oeil& o, const Coins* c, ID3D11ShaderResourceView* v, int mode = 0) {
        if (!c || (!v && mode != 4)) return;
        const tete::M r = tete::Inv(tete::Mat(o.p)); const double g = tan(o.g), d = tan(o.d), ha = tan(o.h), b = tan(o.b); float k[20] = {}; k[16] = (float)mode;
        for (int i = 0; i < 4; i++) { const tete::V p = tete::Mul(r, tete::V{ c->p[i].x - o.p.p.x, c->p[i].y - o.p.p.y, c->p[i].z - o.p.p.z });
            k[4*i] = (float)((2 * p.x + p.z * (d + g)) / (d - g)); k[4*i+1] = (float)((2 * p.y + p.z * (ha + b)) / (ha - b)); k[4*i+2] = (float)(-p.z * .5); k[4*i+3] = (float)-p.z; }
        x->UpdateSubresource(cb.get(), 0, 0, k, 0, 0); const D3D11_VIEWPORT vp = { 0, 0, (float)w, (float)h, 0, 1 }; x->RSSetViewports(1, &vp); x->RSSetState(rs.get()); x->OMSetBlendState(mode >= 2 ? bs.get() : 0, 0, 0xFFFFFFFF);
        ID3D11Buffer* pb = cb.get(); ID3D11SamplerState* ps_ = ss.get(); x->VSSetConstantBuffers(0, 1, &pb); x->PSSetConstantBuffers(0, 1, &pb); x->PSSetSamplers(0, 1, &ps_); x->PSSetShaderResources(0, 1, &v);
        x->VSSetShader(vs.get(), 0, 0); x->PSSetShader(ps.get(), 0, 0); x->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP); x->OMSetRenderTargets(1, &rtv, 0); x->Draw(4, 0);
        rtv = 0; x->OMSetRenderTargets(1, &rtv, 0); v = 0; x->PSSetShaderResources(0, 1, &v);
    }
};
}
