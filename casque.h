// Le casque par OpenXR, dans son propre fil et avec son propre DirectX 11 : le jeu n'attend jamais le casque.
// Il lit la tete et dessine l'image du jeu dans chaque oeil (image.h), a la vitesse du casque.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_6.h>
#include <stdio.h>
#include <string.h>
#include <vector>
#define XR_NO_PROTOTYPES
#define XR_USE_PLATFORM_WIN32
#define XR_USE_GRAPHICS_API_D3D11
#include "sdk/openxr_khronos/openxr/openxr.h"
#include "sdk/openxr_khronos/openxr/openxr_platform.h"
#include "tete.h"
#include "image.h"
#include "relief.h"
#include "journal.h"
#include "manettes.h"
#include "laser.h"
#pragma comment(lib, "dxgi.lib")
namespace casque {
enum Etat { FERME, CONNEXION, PRET, ERREUR };
struct Lu { Etat etat; tete::Pose pose; bool valide; ULONGLONG quand; int images, captures, l, h; bool ecran, relief; char texte[160]; };
static SRWLOCK g_v = SRWLOCK_INIT; static Lu g_lu = {}; static volatile LONG g_arret = 0, g_vit = 0;
static wchar_t g_dll[MAX_PATH] = L"";
inline Lu Lis() { AcquireSRWLockShared(&g_v); Lu l = g_lu; ReleaseSRWLockShared(&g_v); return l; }
inline void Dis(Etat e, const char* t) { AcquireSRWLockExclusive(&g_v); g_lu.etat = e; g_lu.valide = false; strncpy_s(g_lu.texte, t, _TRUNCATE); ReleaseSRWLockExclusive(&g_v); static const char* const N[] = { "ferme", "connexion", "pret", "ERREUR" }; journal::Ecrit("casque : %s %s", N[e], t); }

// Les manettes Touch par OpenXR. Si quelque chose est refuse, le casque continue sans elles.
struct Mains {
    XrActionSet jeu = XR_NULL_HANDLE; XrAction axe = 0, gach = 0, poig = 0, clic = 0, bas = 0, haut = 0, menu = 0, place = 0, vise = 0, vibre = 0; XrPath cote[2] = {}; XrSpace esp[2] = {}, espVise[2] = {}; bool pret = false;
    PFN_xrSyncActions sync = 0; PFN_xrGetActionStateBoolean lb = 0; PFN_xrGetActionStateFloat lf = 0; PFN_xrGetActionStateVector2f lv = 0; PFN_xrGetActionStatePose lp = 0; PFN_xrLocateSpace ou = 0; PFN_xrApplyHapticFeedback secoue = 0;
    manettes::Brut brut = {}; manettes::Memoire mem = {}; manettes::Pad pad = {};
    laser::Etat las; laser::Souris souris; laser::Ordre ordre = { -1 }; tete::V touche = {}; double avantMs = 0;
    bool Ouvre(PFN_xrGetInstanceProcAddr g, XrInstance i, XrSession s, char* err, size_t n) {
        const auto F = [&](const char* nom) { PFN_xrVoidFunction f = 0; g(i, nom, &f); return f; };
#define F_(x) ((PFN_##x)F(#x))
        const auto bon = [&](XrResult r, const char* q) { if (XR_SUCCEEDED(r)) return true; snprintf(err, n, "%s : code %d", q, (int)r); return false; };
        const auto chemin = F_(xrStringToPath); const auto cree = F_(xrCreateAction); chemin(i, "/user/hand/left", &cote[0]); chemin(i, "/user/hand/right", &cote[1]);
        XrActionSetCreateInfo sc{ XR_TYPE_ACTION_SET_CREATE_INFO }; strcpy_s(sc.actionSetName, "jeu"); strcpy_s(sc.localizedActionSetName, "Dirt Town"); if (!bon(F_(xrCreateActionSet)(i, &sc, &jeu), "groupe d'actions")) return false;
        const struct { XrAction* a; const char *nom, *dit; XrActionType t; } L[] = { { &axe, "stick", "Stick", XR_ACTION_TYPE_VECTOR2F_INPUT }, { &gach, "gachette", "Trigger", XR_ACTION_TYPE_FLOAT_INPUT }, { &poig, "poignee", "Grip: hold a lever", XR_ACTION_TYPE_FLOAT_INPUT },
            { &clic, "clic", "Stick click", XR_ACTION_TYPE_BOOLEAN_INPUT }, { &bas, "bouton_bas", "A / X", XR_ACTION_TYPE_BOOLEAN_INPUT }, { &haut, "bouton_haut", "B / Y", XR_ACTION_TYPE_BOOLEAN_INPUT }, { &menu, "menu", "Menu", XR_ACTION_TYPE_BOOLEAN_INPUT },
            { &place, "main", "Hand", XR_ACTION_TYPE_POSE_INPUT }, { &vise, "viser", "Point at menus", XR_ACTION_TYPE_POSE_INPUT }, { &vibre, "vibration", "Vibration", XR_ACTION_TYPE_VIBRATION_OUTPUT } };
        for (auto& l : L) { XrActionCreateInfo a{ XR_TYPE_ACTION_CREATE_INFO }; strcpy_s(a.actionName, l.nom); strcpy_s(a.localizedActionName, l.dit); a.actionType = l.t; a.countSubactionPaths = 2; a.subactionPaths = cote; if (!bon(cree(jeu, &a, l.a), l.nom)) return false; }
        const struct { XrAction a; const char* c; } B[] = { { axe, "left/input/thumbstick" }, { axe, "right/input/thumbstick" }, { gach, "left/input/trigger/value" }, { gach, "right/input/trigger/value" }, { poig, "left/input/squeeze/value" }, { poig, "right/input/squeeze/value" },
            { clic, "left/input/thumbstick/click" }, { clic, "right/input/thumbstick/click" }, { bas, "left/input/x/click" }, { bas, "right/input/a/click" }, { haut, "left/input/y/click" }, { haut, "right/input/b/click" }, { menu, "left/input/menu/click" },
            { place, "left/input/grip/pose" }, { place, "right/input/grip/pose" }, { vise, "left/input/aim/pose" }, { vise, "right/input/aim/pose" }, { vibre, "left/output/haptic" }, { vibre, "right/output/haptic" } };
        std::vector<XrActionSuggestedBinding> v; for (auto& b : B) { char c[96]; snprintf(c, sizeof c, "/user/hand/%s", b.c); XrPath q = 0; if (!bon(chemin(i, c, &q), c)) return false; v.push_back({ b.a, q }); }
        XrInteractionProfileSuggestedBinding pb{ XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING }; chemin(i, "/interaction_profiles/oculus/touch_controller", &pb.interactionProfile); pb.countSuggestedBindings = (uint32_t)v.size(); pb.suggestedBindings = v.data();
        if (!bon(F_(xrSuggestInteractionProfileBindings)(i, &pb), "boutons des Touch")) return false;
        for (int k = 0; k < 2; k++) { XrActionSpaceCreateInfo e{ XR_TYPE_ACTION_SPACE_CREATE_INFO }; e.action = place; e.subactionPath = cote[k]; e.poseInActionSpace.orientation.w = 1; if (!bon(F_(xrCreateActionSpace)(s, &e, &esp[k]), "place des mains")) return false; e.action = vise; if (!bon(F_(xrCreateActionSpace)(s, &e, &espVise[k]), "direction des mains")) return false; }
        XrSessionActionSetsAttachInfo at{ XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO }; at.countActionSets = 1; at.actionSets = &jeu; if (!bon(F_(xrAttachSessionActionSets)(s, &at), "actions")) return false;
        sync = F_(xrSyncActions); lb = F_(xrGetActionStateBoolean); lf = F_(xrGetActionStateFloat); lv = F_(xrGetActionStateVector2f); lp = F_(xrGetActionStatePose); ou = F_(xrLocateSpace); secoue = F_(xrApplyHapticFeedback);
#undef F_
        return pret = sync && lb && lf && lv && lp && ou && secoue;
    }
    void Secoue(XrSession s, int k, double force, double ms) { XrHapticVibration v{ XR_TYPE_HAPTIC_VIBRATION }; v.amplitude = (float)force; v.duration = (XrDuration)(ms * 1e6); v.frequency = XR_FREQUENCY_UNSPECIFIED; XrHapticActionInfo a{ XR_TYPE_HAPTIC_ACTION_INFO }; a.action = vibre; a.subactionPath = cote[k]; secoue(s, &a, (XrHapticBaseHeader*)&v); }
    void Lis(XrSession s, XrSpace loc, XrTime quand, const tete::M& cap, const image::Coins* panneau) {   // panneau : le menu a viser, 0 = aucun
        if (!pret) return;
        XrActiveActionSet as{ jeu, XR_NULL_PATH }; XrActionsSyncInfo si{ XR_TYPE_ACTIONS_SYNC_INFO }; si.countActiveActionSets = 1; si.activeActionSets = &as; const bool devant = sync(s, &si) == XR_SUCCESS;   // sinon le menu de SteamVR est ouvert
        const double t = image::Ms(); brut = {}; brut.cap = cap; laser::Rayon ray[2] = {}; tete::V vu[2] = {}; const bool ouvert = panneau && laser::Menu();
        for (int k = 0; k < 2 && devant; k++) {
            manettes::Main& m = brut.m[k]; XrActionStateGetInfo g{ XR_TYPE_ACTION_STATE_GET_INFO }; g.subactionPath = cote[k];
            const auto b = [&](XrAction a) { XrActionStateBoolean v{ XR_TYPE_ACTION_STATE_BOOLEAN }; g.action = a; return XR_SUCCEEDED(lb(s, &g, &v)) && v.isActive && v.currentState; };
            const auto f = [&](XrAction a) { XrActionStateFloat v{ XR_TYPE_ACTION_STATE_FLOAT }; g.action = a; return XR_SUCCEEDED(lf(s, &g, &v)) && v.isActive ? (double)v.currentState : 0.; };
            XrActionStateVector2f v{ XR_TYPE_ACTION_STATE_VECTOR2F }; g.action = axe; if (XR_SUCCEEDED(lv(s, &g, &v)) && v.isActive) { m.active = true; m.x = v.currentState.x; m.y = v.currentState.y; }
            m.gachette = f(gach); m.poignee = f(poig); m.clic = b(clic); m.bas = b(bas); m.haut = b(haut); m.menu = b(menu);
            XrActionStatePose p{ XR_TYPE_ACTION_STATE_POSE }; g.action = place; XrSpaceLocation l{ XR_TYPE_SPACE_LOCATION };
            if (XR_SUCCEEDED(lp(s, &g, &p)) && p.isActive && XR_SUCCEEDED(ou(esp[k], loc, quand, &l)) && (l.locationFlags & XR_SPACE_LOCATION_POSITION_VALID_BIT)) { m.place = true; m.p = { l.pose.position.x, l.pose.position.y, l.pose.position.z }; }
            ray[k].gachette = m.gachette; l = { XR_TYPE_SPACE_LOCATION }; const XrSpaceLocationFlags F = XR_SPACE_LOCATION_ORIENTATION_VALID_BIT | XR_SPACE_LOCATION_POSITION_VALID_BIT;
            if (ouvert && m.active && XR_SUCCEEDED(ou(espVise[k], loc, quand, &l)) && (l.locationFlags & F) == F) {
                const auto& q = l.pose.orientation; const tete::V o = { l.pose.position.x, l.pose.position.y, l.pose.position.z }, d = tete::Mul(tete::Mat({ q.x, q.y, q.z, q.w, o }), tete::V{ 0, 0, -1 });
                ray[k].touche = laser::Vise(*panneau, o, d, ray[k].u, ray[k].v, vu[k]); }
            if (m.active && !InterlockedExchange(&manettes::g_vues, 1)) journal::Ecrit("manettes : Touch vues par le casque");
        }
        const int ctx = GetTickCount64() - (ULONGLONG)manettes::g_ctxMs < 500 ? (int)manettes::g_ctx : 0;
        const manettes::Pad avant = pad; pad = manettes::Traduit(brut, ctx, manettes::g_course / 100.0, mem, t);
        {   // le laser : la souris suit la main ; ce qui sert au laser ne va pas au jeu
            const laser::Ordre o = laser::Pointe(las, ouvert, ray); const double dt = fmin((t - avantMs) / 1000, .1); avantMs = t; double defile = 0;
            if (o.main >= 0) { const double y = brut.m[o.main].y; defile = fabs(y) > .25 ? y * 9 * dt : 0; pad.axe[2 * o.main + 1] = 0; touche = { panneau->p[0].x + (panneau->p[1].x - panneau->p[0].x) * o.u + (panneau->p[2].x - panneau->p[0].x) * o.v, panneau->p[0].y + (panneau->p[1].y - panneau->p[0].y) * o.u + (panneau->p[2].y - panneau->p[0].y) * o.v, panneau->p[0].z + (panneau->p[1].z - panneau->p[0].z) * o.u + (panneau->p[2].z - panneau->p[0].z) * o.v }; }
            for (int k = 0; k < 2; k++) if (las.avale[k]) pad.axe[4 + k] = 0;
            souris.Fais(o, defile); if (o.baisse) Secoue(s, o.main, .4, 20); ordre = o;
        }
        manettes::Donne(pad, t);
        const double v = manettes::g_vib / 65535.0 * .7;
        for (int k = 0; k < 2; k++) { if (pad.prise[k]) Secoue(s, k, .6, 40); else if (avant.tient[k] && !pad.tient[k]) Secoue(s, k, .3, 20); else if (v > .02 && brut.m[k].active) Secoue(s, k, v, 50); }
        static ULONGLONG ligne = 0; static int n = 0; const bool change = pad.prise[0] || pad.prise[1] || avant.boutons != pad.boutons;   // le journal : ce que le jeu recoit, au plus une ligne par seconde
        if (n < 600 && GetTickCount64() - ligne >= (change ? 1000u : 5000u)) { ligne = GetTickCount64(); n++; journal::Ecrit("manettes : devant %d actives %d %d vues %d %d contexte %d tient %d %d LS %.2f %.2f RS %.2f %.2f LT %.2f RT %.2f boutons %04X lues %d menu %d panneau %d laser %d (%.2f %.2f) clics %d refus %d", devant, brut.m[0].active, brut.m[1].active, brut.m[0].place, brut.m[1].place, ctx, pad.tient[0], pad.tient[1], pad.axe[0], pad.axe[1], pad.axe[2], pad.axe[3], pad.axe[4], pad.axe[5], pad.boutons, manettes::g_maj, (int)laser::g_menu, panneau != 0, ordre.main, ordre.u, ordre.v, souris.clics, souris.refus); }
    }
};

struct Fil {
    Mains mains;
    PFN_xrGetInstanceProcAddr gipa = 0; XrInstance inst = XR_NULL_HANDLE; XrSession ses = XR_NULL_HANDLE;
    IDXGIFactory4* fa = 0; IDXGIAdapter1* ad = 0; ID3D11Device* dev = 0; ID3D11DeviceContext* ctx = 0;
    struct Cible { XrSwapchain sc = XR_NULL_HANDLE; int w = 0, h = 0; std::vector<XrSwapchainImageD3D11KHR> im; std::vector<winrt::com_ptr<ID3D11RenderTargetView>> v; } cible[2];
    image::Capture film; image::Pinceau pinceau; image::Scene scene; relief::Lecteur paire; LONG centreUi = -1; tete::M capUi; tete::V ouUi; char err[160] = "";
    template <class F> F P(const char* n) { PFN_xrVoidFunction f = 0; gipa(inst, n, &f); return (F)f; }
    bool Ok(XrResult r, const char* quoi) { if (XR_SUCCEEDED(r)) return true; snprintf(err, sizeof err, "%s : code %d", quoi, (int)r); return false; }
#define XRF(n) P<PFN_##n>(#n)
    bool Tourne() {
        HMODULE h = LoadLibraryW(g_dll); if (!h) { strcpy_s(err, "openxr_loader.dll absent"); return false; }
        gipa = (PFN_xrGetInstanceProcAddr)(void*)GetProcAddress(h, "xrGetInstanceProcAddr"); if (!gipa) { strcpy_s(err, "openxr_loader.dll invalide"); return false; }
        const char* ext[] = { "XR_KHR_D3D11_enable" };
        XrInstanceCreateInfo ic{ XR_TYPE_INSTANCE_CREATE_INFO }; strcpy_s(ic.applicationInfo.applicationName, "Dirt Town VR");
        ic.applicationInfo.apiVersion = XR_MAKE_VERSION(1, 0, 34); ic.enabledExtensionCount = 1; ic.enabledExtensionNames = ext;
        if (!Ok(XRF(xrCreateInstance)(&ic, &inst), "SteamVR ou Meta Link ne repond pas")) { inst = XR_NULL_HANDLE; return false; }
        XrSystemGetInfo sg{ XR_TYPE_SYSTEM_GET_INFO }; sg.formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY; XrSystemId sys = 0; XrResult r;
        const ULONGLONG t0 = GetTickCount64();
        while ((r = XRF(xrGetSystem)(inst, &sg, &sys)) == XR_ERROR_FORM_FACTOR_UNAVAILABLE && !g_arret && GetTickCount64() - t0 < 30000) Sleep(300);
        if (g_arret) return true;
        if (!Ok(r, "casque introuvable, est-il branche et allume ?")) return false;
        { XrInstanceProperties ip{ XR_TYPE_INSTANCE_PROPERTIES }; XrSystemProperties sp{ XR_TYPE_SYSTEM_PROPERTIES }; XRF(xrGetInstanceProperties)(inst, &ip); XRF(xrGetSystemProperties)(inst, sys, &sp);
          journal::Ecrit("casque : modele %s, par %s %d.%d.%d", sp.systemName, ip.runtimeName, (int)XR_VERSION_MAJOR(ip.runtimeVersion), (int)XR_VERSION_MINOR(ip.runtimeVersion), (int)XR_VERSION_PATCH(ip.runtimeVersion)); }
        XrGraphicsRequirementsD3D11KHR gr{ XR_TYPE_GRAPHICS_REQUIREMENTS_D3D11_KHR };
        if (!Ok(XRF(xrGetD3D11GraphicsRequirementsKHR)(inst, sys, &gr), "carte graphique")) return false;
        if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&fa)))) { strcpy_s(err, "DXGI refuse"); return false; }
        if (FAILED(fa->EnumAdapterByLuid(gr.adapterLuid, IID_PPV_ARGS(&ad)))) {      // casque simule : aucune carte annoncee
            IDXGIFactory6* f6 = 0; fa->QueryInterface(IID_PPV_ARGS(&f6));
            const bool ok = f6 && SUCCEEDED(f6->EnumAdapterByGpuPreference(0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&ad)));
            if (f6) f6->Release(); if (!ok) { strcpy_s(err, "carte graphique introuvable"); return false; }
        }
        const D3D_FEATURE_LEVEL nv = D3D_FEATURE_LEVEL_11_0;
        if (FAILED(D3D11CreateDevice(ad, D3D_DRIVER_TYPE_UNKNOWN, 0, D3D11_CREATE_DEVICE_BGRA_SUPPORT, &nv, 1, D3D11_SDK_VERSION, &dev, 0, &ctx))) { strcpy_s(err, "DirectX 11 refuse"); return false; }
        IDXGIDevice* dx = 0; if (SUCCEEDED(dev->QueryInterface(IID_PPV_ARGS(&dx)))) { dx->SetGPUThreadPriority(7); dx->Release(); }   // le casque avant le jeu, si Windows veut bien
        film.dev = dev; film.ctx = ctx; pinceau.Prepare(dev);
        XrGraphicsBindingD3D11KHR gb{ XR_TYPE_GRAPHICS_BINDING_D3D11_KHR }; gb.device = dev;
        XrSessionCreateInfo sc{ XR_TYPE_SESSION_CREATE_INFO }; sc.next = &gb; sc.systemId = sys;
        if (!Ok(XRF(xrCreateSession)(inst, &sc, &ses), "session refusee")) { ses = XR_NULL_HANDLE; return false; }
        if (!Cibles(sys)) return false;
        XrReferenceSpaceCreateInfo rc{ XR_TYPE_REFERENCE_SPACE_CREATE_INFO }; rc.poseInReferenceSpace.orientation.w = 1; XrSpace loc, vue;
        rc.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_LOCAL; if (!Ok(XRF(xrCreateReferenceSpace)(ses, &rc, &loc), "repere")) return false;
        rc.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_VIEW; if (!Ok(XRF(xrCreateReferenceSpace)(ses, &rc, &vue), "repere")) return false;
        if (manettes::g_actif) { char e[160] = ""; if (mains.Ouvre(gipa, inst, ses, e, sizeof e)) journal::Ecrit("manettes : actions OpenXR pretes"); else journal::Ecrit("manettes : refusees, le casque continue sans elles (%s)", e); }
        const auto poll = XRF(xrPollEvent); const auto wait = XRF(xrWaitFrame); const auto begin = XRF(xrBeginFrame); const auto end = XRF(xrEndFrame); const auto ou = XRF(xrLocateSpace);
        const auto yeux = XRF(xrLocateViews); const auto prend = XRF(xrAcquireSwapchainImage); const auto attend = XRF(xrWaitSwapchainImage); const auto rend = XRF(xrReleaseSwapchainImage);
        bool va = false, demande = false; ULONGLONG td = 0;
        for (;;) {
            if (g_arret && !demande) { demande = true; td = GetTickCount64(); if (!va || XR_FAILED(XRF(xrRequestExitSession)(ses))) return true; }
            if (demande && GetTickCount64() - td > 3000) return true;
            XrEventDataBuffer ev{ XR_TYPE_EVENT_DATA_BUFFER };
            while (poll(inst, &ev) == XR_SUCCESS) {
                if (ev.type == XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING) { strcpy_s(err, "SteamVR s'est ferme"); return false; }
                if (ev.type == XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED) {
                    const XrSessionState e = ((XrEventDataSessionStateChanged*)&ev)->state;
                    if (e == XR_SESSION_STATE_READY) { XrSessionBeginInfo bi{ XR_TYPE_SESSION_BEGIN_INFO }; bi.primaryViewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
                        if (!Ok(XRF(xrBeginSession)(ses, &bi), "debut de session")) return false; va = true; }
                    if (e == XR_SESSION_STATE_STOPPING) { XRF(xrEndSession)(ses); va = false; if (demande) return true; }
                    if (e == XR_SESSION_STATE_EXITING || e == XR_SESSION_STATE_LOSS_PENDING) { if (demande) return true; strcpy_s(err, "le casque a ferme la session"); return false; }
                }
                ev = { XR_TYPE_EVENT_DATA_BUFFER };
            }
            if (!va) { Sleep(10); continue; }
            XrFrameState fs{ XR_TYPE_FRAME_STATE }; if (!Ok(wait(ses, 0, &fs), "attente d'image") || !Ok(begin(ses, 0), "image")) return false;
            XrSpaceLocation l{ XR_TYPE_SPACE_LOCATION }; const bool lu = XR_SUCCEEDED(ou(vue, loc, fs.predictedDisplayTime, &l));
            const XrSpaceLocationFlags F = XR_SPACE_LOCATION_ORIENTATION_VALID_BIT | XR_SPACE_LOCATION_POSITION_VALID_BIT;
            AcquireSRWLockExclusive(&g_v);
            g_lu.valide = lu && (l.locationFlags & F) == F; g_lu.images++;
            if (g_lu.valide) { const auto& o = l.pose.orientation; const auto& p = l.pose.position; g_lu.pose = { o.x, o.y, o.z, o.w, { p.x, p.y, p.z } }; g_lu.quand = GetTickCount64(); g_lu.etat = PRET; }
            ReleaseSRWLockExclusive(&g_v);
            bool neuve = false; const bool deux = paire.Prend(dev, neuve);      // une paire d'images en relief ; sinon la fenetre du jeu
            if (!deux) { neuve = film.Prend(); if (g_lu.valide) scene.Place(neuve, film.quand, film.w, film.ht, g_lu.pose); } else scene.pret = scene.ecran = false;
            if (g_lu.valide && centreUi != image::g_centre) { double a, b, g; tete::Angles(tete::Mat(g_lu.pose), a, b, g); capUi = tete::Cap(a); ouUi = g_lu.pose.p; centreUi = image::g_centre; }
            image::Coins panneau; mains.Lis(ses, loc, fs.predictedDisplayTime, centreUi >= 0 ? capUi : tete::Cap(0), deux ? (PanneauUi(panneau) ? &panneau : 0) : scene.pret && scene.ecran ? &scene.c : 0);
            AcquireSRWLockExclusive(&g_v); g_lu.captures = film.images; g_lu.l = film.w; g_lu.h = film.ht; g_lu.ecran = scene.ecran; g_lu.relief = deux; ReleaseSRWLockExclusive(&g_v);
            XrFrameEndInfo fe{ XR_TYPE_FRAME_END_INFO }; fe.displayTime = fs.predictedDisplayTime; fe.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
            XrView vu[2] = { { XR_TYPE_VIEW }, { XR_TYPE_VIEW } }; XrViewState vs{ XR_TYPE_VIEW_STATE }; uint32_t nv2 = 0; XrViewLocateInfo li{ XR_TYPE_VIEW_LOCATE_INFO };
            li.viewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO; li.displayTime = fs.predictedDisplayTime; li.space = loc;
            XrCompositionLayerProjectionView pv[2]; XrCompositionLayerProjection co{ XR_TYPE_COMPOSITION_LAYER_PROJECTION }; const XrCompositionLayerBaseHeader* couches[] = { (XrCompositionLayerBaseHeader*)&co };
            const XrViewStateFlags VF = XR_VIEW_STATE_ORIENTATION_VALID_BIT | XR_VIEW_STATE_POSITION_VALID_BIT;
            if (fs.shouldRender && XR_SUCCEEDED(yeux(ses, &li, &vs, 2, &nv2, vu)) && nv2 == 2 && (vs.viewStateFlags & VF) == VF) {
                { const auto& a = vu[0].pose.position; const auto& b = vu[1].pose.position; const float e = sqrtf((a.x-b.x)*(a.x-b.x) + (a.y-b.y)*(a.y-b.y) + (a.z-b.z)*(a.z-b.z)); if (e > .05f && e < .08f) relief::g_yeux = e; }
                for (int i = 0; i < 2; i++) {
                    Cible& c = cible[i]; uint32_t n = 0; XrSwapchainImageWaitInfo wi{ XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO }; wi.timeout = XR_INFINITE_DURATION;
                    if (!Ok(prend(c.sc, 0, &n), "image du casque") || !Ok(attend(c.sc, &wi), "image du casque")) return false;
                    const auto& o = vu[i].pose.orientation; const auto& p = vu[i].pose.position; const auto& f = vu[i].fov;
                    const image::Oeil oe = { { o.x, o.y, o.z, o.w, { p.x, p.y, p.z } }, f.angleLeft, f.angleRight, f.angleUp, f.angleDown };
                    pinceau.Efface(ctx, c.v[n].get());
                    if (deux) Relief(c.v[n].get(), c.w, c.h, oe, i); else pinceau.Peint(ctx, c.v[n].get(), c.w, c.h, oe, scene.pret ? &scene.c : 0, film.vue.get());
                    for (int k = 0; k < 2; k++) if (mains.brut.m[k].place) { const double g = mains.pad.tient[k] ? .012 : .006; const image::Coins q = image::Plan(centreUi >= 0 ? capUi : tete::Cap(0), mains.brut.m[k].p, 0, g, g); pinceau.Peint(ctx, c.v[n].get(), c.w, c.h, oe, &q, 0, 4); }
                    if (mains.ordre.main >= 0 && mains.brut.m[mains.ordre.main].place) { const image::Coins q = laser::Trait(mains.brut.m[mains.ordre.main].p, mains.touche, oe.p.p, .0025); pinceau.Peint(ctx, c.v[n].get(), c.w, c.h, oe, &q, 0, 4);
                        const double g = mains.las.appuie ? .009 : .015; const image::Coins b = image::Plan(centreUi >= 0 ? capUi : tete::Cap(0), mains.touche, .01, g, g); pinceau.Peint(ctx, c.v[n].get(), c.w, c.h, oe, &b, 0, 4); }   // le laser et son bout ; un point blanc par main, plus gros quand elle tient
                    if (!Ok(rend(c.sc, 0), "image du casque")) return false;
                    pv[i] = { XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW }; pv[i].pose = vu[i].pose; pv[i].fov = vu[i].fov; pv[i].subImage.swapchain = c.sc; pv[i].subImage.imageRect.extent = { c.w, c.h };
                }
                ctx->Flush(); co.space = loc; co.viewCount = 2; co.views = pv; fe.layerCount = 1; fe.layers = couches;
            }
            if (!Ok(end(ses, &fe), "fin d'image")) return false;
        }
    }
    static int Mode(ID3D11ShaderResourceView* v, bool lin) { D3D11_SHADER_RESOURCE_VIEW_DESC d; v->GetDesc(&d); return lin || relief::Srgb(d.Format) ? 0 : 1; }
    bool PanneauUi(image::Coins& u, double* haut = 0) {     // ou est le panneau des jauges et des menus, en relief
        auto& v = paire.v[paire.k]; if (!paire.tag.ui || !v[2] || centreUi < 0) return false;
        winrt::com_ptr<ID3D11Resource> q; v[2]->GetResource(q.put()); D3D11_TEXTURE2D_DESC td; q.as<ID3D11Texture2D>()->GetDesc(&td); const double H = image::LARGE * td.Height / td.Width;
        u = image::Plan(capUi, ouUi, image::Loin(), image::LARGE, H); if (haut) *haut = H; return true;
    }
    void Relief(ID3D11RenderTargetView* t, int w, int h, const image::Oeil& o, int i) {      // l'image de cet oeil, posee la ou elle a ete faite, puis les jauges
        const relief::Tag& g = paire.tag; const tete::M r = tete::Mat(g.tete); const double k = tan(g.angle / 2 / 57.29577951308232) * 10; auto& v = paire.v[paire.k];
        const tete::V d = tete::Mul(r, tete::V{ (i ? .5 : -.5) * g.ecart, 0, 0 }); const image::Coins c = image::Plan(r, { g.tete.p.x + d.x, g.tete.p.y + d.y, g.tete.p.z + d.z }, 10, k * paire.l / paire.h, k);
        ID3D11ShaderResourceView* im = v[g.ecart > 0 && v[1] ? i : 0].get(); pinceau.Peint(ctx, t, w, h, o, &c, im, Mode(im, paire.lin));
        if (!g.ui || !v[2] || centreUi < 0) return;
        double L = image::LARGE, H = 0; image::Coins u; if (!PanneauUi(u, &H)) return; pinceau.Peint(ctx, t, w, h, o, &u, v[2].get(), 2 + Mode(v[2].get(), paire.lin));
        CURSORINFO ci = { sizeof ci }; static HWND f = 0; if (!f || !IsWindow(f)) f = image::Fenetre(); RECT rc;      // la souris n'est pas dans l'image des menus
        if (f && GetForegroundWindow() == f && GetCursorInfo(&ci) && (ci.flags & CURSOR_SHOWING) && ScreenToClient(f, &ci.ptScreenPos) && GetClientRect(f, &rc) && rc.right && rc.bottom) {
            const double x = (2.0 * ci.ptScreenPos.x / rc.right - 1) * L, y = (1 - 2.0 * ci.ptScreenPos.y / rc.bottom) * H; const tete::V e = tete::Mul(capUi, tete::V{ x, y, 0 });
            const image::Coins s = image::Plan(capUi, { ouUi.x + e.x, ouUi.y + e.y, ouUi.z + e.z }, image::Loin() - .02, .012, .012); if (fabs(x) <= L && fabs(y) <= H) pinceau.Peint(ctx, t, w, h, o, &s, 0, 4);
        }
    }
    bool Cibles(XrSystemId sys) {                         // une image par oeil, a la taille que le casque demande
        uint32_t n = 0; XrViewConfigurationView vc[2] = { { XR_TYPE_VIEW_CONFIGURATION_VIEW }, { XR_TYPE_VIEW_CONFIGURATION_VIEW } };
        if (!Ok(XRF(xrEnumerateViewConfigurationViews)(inst, sys, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, 2, &n, vc), "taille des yeux")) return false;
        XRF(xrEnumerateSwapchainFormats)(ses, 0, &n, 0); std::vector<int64_t> f(n); if (!n || !Ok(XRF(xrEnumerateSwapchainFormats)(ses, n, &n, f.data()), "formats")) return false;
        int64_t choix = 0; for (int64_t x : f) if (!choix && (x == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB || x == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB)) choix = x;
        if (!choix) { strcpy_s(err, "aucun format d'image connu"); return false; }
        for (int i = 0; i < 2; i++) {
            Cible& c = cible[i]; c.w = (int)vc[i].recommendedImageRectWidth; c.h = (int)vc[i].recommendedImageRectHeight;
            XrSwapchainCreateInfo ci{ XR_TYPE_SWAPCHAIN_CREATE_INFO }; ci.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT; ci.format = choix; ci.sampleCount = 1; ci.width = c.w; ci.height = c.h; ci.faceCount = ci.arraySize = ci.mipCount = 1;
            if (!Ok(XRF(xrCreateSwapchain)(ses, &ci, &c.sc), "images du casque")) { c.sc = XR_NULL_HANDLE; return false; }
            XRF(xrEnumerateSwapchainImages)(c.sc, 0, &n, 0); c.im.resize(n, { XR_TYPE_SWAPCHAIN_IMAGE_D3D11_KHR });
            if (!Ok(XRF(xrEnumerateSwapchainImages)(c.sc, n, &n, (XrSwapchainImageBaseHeader*)c.im.data()), "images du casque")) return false;
            for (auto& x : c.im) { D3D11_RENDER_TARGET_VIEW_DESC d = {}; d.Format = (DXGI_FORMAT)choix; d.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D; winrt::com_ptr<ID3D11RenderTargetView> v;
                if (FAILED(dev->CreateRenderTargetView(x.texture, &d, v.put()))) { strcpy_s(err, "dessin dans le casque refuse"); return false; } c.v.push_back(v); }
        }
        return true;
    }
    void Ferme() {
        mains.souris.Lache();
        for (auto& a : paire.v) for (auto& b : a) b = nullptr; film.Stop(); film.tex = nullptr; film.vue = nullptr; film.wd = nullptr; pinceau = {}; for (auto& c : cible) { c.v.clear(); if (c.sc) XRF(xrDestroySwapchain)(c.sc); }
        if (ses) XRF(xrDestroySession)(ses); if (inst) XRF(xrDestroyInstance)(inst);
        if (ctx) ctx->Release(); if (dev) dev->Release(); if (ad) ad->Release(); if (fa) fa->Release();
    }
#undef XRF
};
static void Corps() {
    Fil f; bool ok = false;
    try { try { winrt::init_apartment(); } catch (winrt::hresult_error const&) {} ok = f.Tourne(); }
    catch (winrt::hresult_error const& e) { snprintf(f.err, sizeof f.err, "image du jeu : code %08X", (unsigned)e.code().value); }
    InterlockedExchange(&manettes::g_vues, 0); f.Ferme(); Dis(ok ? FERME : ERREUR, ok ? "" : f.err);
}
static DWORD WINAPI Entree(LPVOID) {
    __try { Corps(); } __except (EXCEPTION_EXECUTE_HANDLER) { Dis(ERREUR, "faute dans le logiciel VR"); }
    InterlockedExchange(&g_vit, 0); return 0;
}
inline bool Ouvre() {                                     // ne bloque pas ; faux si l'ancien fil finit encore
    if (InterlockedCompareExchange(&g_vit, 1, 0)) return false;
    g_arret = 0; AcquireSRWLockExclusive(&g_v); g_lu = {}; g_lu.etat = CONNEXION; ReleaseSRWLockExclusive(&g_v);
    HANDLE h = CreateThread(0, 0, Entree, 0, 0, 0); if (!h) { g_vit = 0; Dis(ERREUR, "fil refuse"); return false; }
    CloseHandle(h); return true;
}
inline void Arrete() { InterlockedExchange(&g_arret, 1); }
}
