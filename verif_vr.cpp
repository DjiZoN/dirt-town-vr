// Controle sans le jeu : calculs, puis (avec "casque") le vrai fil OpenXR contre un casque simule ou reel.
#include "vr_quest.cpp"
#include <stdarg.h>
#include <random>
static uint8_t S[0x36000]; static uint8_t* const K = S + CONDUITE; static int genre = 1, sansCabine; static int tenue, session, pied, faux; static Vue vu; static int ecrase;
static void L(const char*, const char* f, ...) { va_list v; va_start(v, f); vprintf(f, v); puts(""); va_end(v); }
static void To(const char*) {}
static uintptr_t Ct(uintptr_t) { return 1; }
static int Mn(uintptr_t, char* o, int n) { return snprintf(o, n, pied ? "walker" : "large_loader"); }
static int imm; static const char* yeux; static int Kh(const char*, const char* q) { return !strcmp(q, "immersif") ? imm : !strcmp(q, "casque") ? tenue : yeux && !strcmp(q, yeux); }
static char ecrit[2][16]; static int Ss(const char*, const char* q, const char* x) { strcpy_s(ecrit[!strcmp(q, "pilote_haut")], x); return 1; }
static int Se(int*) { return session; }
static uint8_t opt[0x200]; static int suivi[2]; static uint8_t* C = S + CAMERA; static Vue jeu;
static double incl, monteM; static double roule[3]; static void* Cb(void* o, uintptr_t s, uintptr_t m, int a) {   // la cible du jeu : yeux du bonhomme ou de la moto, moto vers +x
    uint8_t* d = (uint8_t*)o; if (s != (uintptr_t)S || m || a) faux++; d[0] = (uint8_t)(pied ? 3 : genre); d[0xC0] = !sansCabine;
    double x[3] = { 61, 3, 72 }, y[3] = { 62, 4, 71 }; memcpy(d + 0x20, x, 24); memcpy(d + 0xE0, y, 24); float f[3] = { (float)cos(monteM), (float)sin(monteM), 0 }, h[3] = { (float)(-sin(monteM) * cos(incl)), (float)(cos(monteM) * cos(incl)), (float)sin(incl) }; memcpy(d + 0x100, f, 12); memcpy(d + 0x110, h, 12); for (int i = 0; i < 3; i++) ((double*)(d + 0xE0))[i] += roule[i]; return o; }
static uint8_t* Op() { return opt; }
static float yeuxP[3] = { 0, .6f, .1f }; static uint32_t cacheVu;   // le faux squelette
static uint64_t Ps(uint64_t a, uint64_t b, uint64_t c, float d, float e, float f, uint64_t g, uint64_t, uint32_t ca, float* y, uint64_t k) {
    if (a != 1 || b != 2 || c != 3 || d != 4 || e != 5 || f != 6 || g != 7 || k != 11) faux++; cacheVu = ca; memcpy(y, yeuxP, 12); return 77; }
static uint64_t Jeu(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t e, uint64_t f, uint64_t g) { if (e != 5 || f != 6 || g != 7) faux++; Lit(C, vu); suivi[0] = opt[0xD8]; suivi[1] = opt[0xD9]; if (ecrase) Ecrit(C, jeu); return 42; }
static void Images(int n) { for (int i = 0; i < n; i++) { Sleep(10); if (Camera((uint64_t)S, 2, (uint64_t)C, (uint64_t)K, 5, 6, 7) != 42) faux++; } }
static void Dit(const char* q, bool ok) { printf("%s : %s\n", ok ? "OK " : "NON", q); if (!ok) faux++; }
static double Ecart(const tete::M& a, const tete::M& b) { double e = 0; for (int i = 0; i < 9; i++) e = fmax(e, fabs(a.m[0][i] - b.m[0][i])); return e; }
static tete::Pose Q(double cap, double pente, double roulis, tete::V p) {   // quaternion fait a part, par produit
    auto mul = [](tete::Pose a, tete::Pose b) { return tete::Pose{ a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y, a.w*b.y-a.x*b.z+a.y*b.w+a.z*b.x, a.w*b.z+a.x*b.y-a.y*b.x+a.z*b.w, a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z, {} }; };
    tete::Pose r = mul(mul({ 0, sin(-cap/2), 0, cos(cap/2), {} }, { sin(pente/2), 0, 0, cos(pente/2), {} }), { 0, 0, sin(roulis/2), cos(roulis/2), {} }); r.p = p; return r; }
static void Tete(tete::Pose p) { casque::g_lu.etat = casque::PRET; casque::g_lu.valide = true; casque::g_lu.pose = p; casque::g_lu.quand = GetTickCount64() + 100000; }
int main(int argc, char** argv) {
    g_doux = 0; g_penche = 100; MLApi a = {}; a.version = 5; a.Log = L; a.Toast = To; a.Controlled = Ct; a.MachineName = Mn; a.KeyHeld = Kh; a.SetSetting = Ss; a.Session = Se; ml = &a; g_suite = Jeu; g_cible = Cb; g_options = Op; g_pose1 = g_pose2 = Ps; opt[0xD8] = opt[0xD9] = 1; *(int*)K = 1;
    jeu = { { 60, 5, 70 }, { 1.0f, -.3f, 80, .1f, .05f } }; Ecrit(C, jeu); *(float*)(C + 0x30) = .05f; *(float*)(K + 0x180) = 0;
    if (argc > 1 && !strcmp(argv[1], "casque")) {
        GetModuleFileNameW(0, casque::g_dll, MAX_PATH); *(wcsrchr(casque::g_dll, L'\\') + 1) = 0; wcscat_s(casque::g_dll, L"openxr_loader.dll");
        CreateThread(0, 0, [](LPVOID) -> DWORD { WNDCLASSW w = {}; w.lpfnWndProc = DefWindowProcW; w.lpszClassName = L"faux_jeu"; w.hbrBackground = (HBRUSH)(COLOR_HIGHLIGHT + 1); RegisterClassW(&w);
            HWND h = CreateWindowExW(WS_EX_NOACTIVATE, L"faux_jeu", L"faux jeu", WS_OVERLAPPEDWINDOW, 60, 60, 960, 560, 0, 0, 0, 0); ShowWindow(h, SW_SHOWNOACTIVATE);
            for (;;) { MSG m; while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) DispatchMessageW(&m); InvalidateRect(h, 0, 1); Sleep(16); } }, 0, 0, 0);
        for (int tour = 1; tour <= 2; tour++) {
            tenue = 1; Images(5); tenue = 0; Images(5);
            for (int i = 0; i < 40 && casque::Lis().etat == casque::CONNEXION; i++) Images(50);
            Dit("casque connecte", casque::Lis().etat == casque::PRET); if (casque::Lis().texte[0]) puts(casque::Lis().texte); const int n0 = casque::Lis().images; Images(200);
            Dit("la tete arrive en continu", casque::Lis().images - n0 > 60); Vue v; Lit(C, v);
            Dit("tete immobile : vue inchangee", fabsf(v.a[0] - 1.0f) < 2e-3 && fabsf(v.a[1] + .3f) < 2e-3 && fabs(v.p[0] - 60) < 5e-3);
            { const auto k = casque::Lis(); printf("captures %d, %dx%d, ecran %d, images %d\n", k.captures, k.l, k.h, k.ecran, k.images); Dit("l'image du jeu arrive au casque", k.captures > 20 && k.l > 600 && !k.ecran); }
            tenue = 1; Images(120); tenue = 0; Images(5); for (int i = 0; i < 20 && casque::g_vit; i++) Images(50);
            Dit("debranche proprement", !casque::g_vit && casque::Lis().etat == casque::FERME);
        }
        printf("%s\n", faux ? "ECHEC" : "TOUT EST BON"); return faux != 0;
    }
    if (argc > 1 && !strcmp(argv[1], "douceur")) {        // a part : roule en meme temps que les autres essais
      static uint8_t O[0x2000]; static uintptr_t T[0x60]; static double vir, bosses = 0; g_dessin = [](void* s, uintptr_t) -> void* { float* x = (float*)s; memset(s, 0, 0x60); x[1 * 4 + 1] = (float)cos(vir); x[1 * 4 + 2] = (float)sin(vir); x[8] = 1; double* p = (double*)((char*)s + 0x40); p[0] = 62 - .27; p[1] = 2.9 + bosses; p[2] = 71; return s; };
      T[0x2F0 / 8] = (uintptr_t)g_dessin; *(uintptr_t**)O = T; g_moto = [](uintptr_t, uintptr_t) -> uintptr_t { return (uintptr_t)O; }; auto cap = [] { Vue v; Lit(C, v); return v; };
      g_immersif = true; g_etat = casque::PRET; sansCabine = 1; *(int*)K = 0; Tete(Q(0, 0, 0, { 0, 1.6, 0 })); Images(60);
      { // douceur : chemin plein de bosses (8 cm, 3 par seconde) et virage a 48 degres pris d'un coup
        auto essai = [&](int doux, int penche, double& bosse, double& vite, double& cote) { g_doux = doux; g_penche = penche; vir = 0; roule[1] = 0; Images(80); double y0 = 9, y1 = -9, av = cap().a[3], ta = image::Ms(); vite = 0; const double h0 = cap().p[1];
          for (int i = 0; i < 110; i++) { bosses = .08 * sin(image::Ms() * .0188); Images(1); if (i > 40) { y0 = fmin(y0, cap().p[1]); y1 = fmax(y1, cap().p[1]); } } bosse = y1 - y0; bosses = 0; Images(80);
          vir = .84; av = cap().a[3]; ta = image::Ms(); for (int i = 0; i < 60; i++) { Images(1); const double n = cap().a[3], tn = image::Ms(); vite = fmax(vite, fabs(n - av) / (tn - ta) * 1000); av = n; ta = tn; } Images(60); vir = 0; Images(120);
          const double t0 = image::Ms(); for (int i = 0; i < 120; i++) { bosses = roule[1] = (image::Ms() - t0) * .002; Images(1); } cote = cap().p[1] - h0 - bosses; bosses = roule[1] = 0; Images(120); };
        double b0, v0, c0, b1, v1, c1; essai(0, 100, b0, v0, c0); essai(70, 40, b1, v1, c1); printf("douceur : bosses %.1f -> %.1f cm, virage %.0f -> %.0f degres/s, cote %.1f cm\n", b0 * 100, b1 * 100, v0 * RAD, v1 * RAD, c1 * 100);
        Dit("bosses au moins deux fois plus petites", b0 > .14 && b1 < b0 / 2); Dit("virage au moins cinq fois plus doux", v1 < v0 / 5); Dit("dans une cote reguliere, la vue ne traine pas", fabs(c1) < .06); g_doux = 0; g_penche = 100; Images(60); }
      printf("%s\n", faux ? "ECHEC" : "TOUT EST BON"); return faux != 0;
    }
    { static std::string mots; a.Toast = [](const char* m) { mots = m; }; g_fr = false; Avis("oui", "yes"); const bool en = mots == "yes"; g_fr = true; AvisF("relief %d %%", "depth %d %%", 90); Dit("messages : anglais ou francais selon Windows", en && mots == "relief 90 %"); a.Toast = To; }
    std::mt19937 g(1); auto u = [&](double b) { return std::uniform_real_distribution<double>(-b, b)(g); }; double e1 = 0, e2 = 0, e3 = 0, e4 = 0, e5 = 0;
    for (int i = 0; i < 20000; i++) {
        const double c = u(3), p = u(1.4), r = u(1.5); double c2, p2, r2; tete::Angles(tete::Vue(c, p, r), c2, p2, r2);
        e1 = fmax(e1, fabs(c - c2) + fabs(p - p2) + fabs(r - r2)); e2 = fmax(e2, Ecart(tete::Mat(Q(c, p, r, {})), tete::Vue(c, p, r))); e2 = fmax(e2, Ecart(tete::Mat(tete::PoseDe(c, p, r, {})), tete::Vue(c, p, r)));
        const double fx = cos(p) * sin(c), fy = sin(p), fz = -cos(p) * cos(c); const tete::M m = tete::Vue(c, p, r);
        e3 = fmax(e3, fabs(fx + m.m[0][2]) + fabs(fy + m.m[1][2]) + fabs(fz + m.m[2][2]));
        // tourner la tete dans la piece : le cap se compte depuis le recentrage, la pente et le roulis restent les vrais
        const double h = u(3), hp = u(1.2), hr = u(1), d = u(1.5); tete::Centre z; tete::Recentre(z, Q(h, u(1.2), u(1), { 1, 2, 3 })); tete::M rot; tete::V dep;
        tete::Bouge(z, Q(h + d, hp, hr, { 1 + .3 * sin(h), 2, 3 - .3 * cos(h) }), 1, rot, dep);
        e4 = fmax(e4, Ecart(rot, tete::Vue(d, hp, hr))); e5 = fmax(e5, fabs(dep.x) + fabs(dep.y) + fabs(dep.z + .3));
    }
    Dit("angles aller-retour", e1 < 1e-6); Dit("casque et jeu ont les memes axes", e2 < 1e-9); Dit("direction = formule du jeu", e3 < 1e-9);
    Dit("tourner la tete de d = d, l'horizon reste vrai", e4 < 1e-9); Dit("avancer la tete va dans la bonne direction", e5 < 1e-9);
    { double p[3] = { 0, 0, 0 }; float c = 0, q = -.25f, r = 0; tete::Applique(p, c, q, r, -.25, tete::Cap(.5), { 0, 0, -.2 });
      Dit("machine a plat, tete a droite : cap seul, regard de la souris enleve", fabs(c - .5) < 1e-6 && fabs(q) < 1e-6 && fabs(r) < 1e-6); Dit("tete en avant : 20 cm devant", fabs(p[2] + .2) < 1e-9 && fabs(p[1]) < 1e-9); }
    { double p[3] = {}; float c = 0, q = .3f, r = 0; tete::Applique(p, c, q, r, 0, tete::Cap(1.5707963), { 0, 0, 0 }); Dit("machine qui monte, tete a droite : la pente devient du roulis", fabs(q) < 1e-5 && fabs(fabs(r) - .3) < 1e-5); }
    auto cap = [] { Vue v; Lit(C, v); return v; }; auto pareil = [&](const Vue& v) { return !memcmp(&v, &jeu, sizeof v); };
    Images(3); Dit("sans casque : rien ne bouge", pareil(cap()));
    Tete(Q(.7, 0, 0, { 0, 1.6, 0 })); Images(60); Vue v = cap(); Dit("au recentrage : vue du jeu", fabsf(v.a[0] - 1) < 1e-5 && fabsf(v.a[1] + .3f) < 1e-5 && fabsf(v.a[3] - .1f) < 1e-5);
    Tete(Q(1.0, 0, 0, { .1, 1.6, 0 })); Images(60); v = cap(); Dit("la vue suit la tete", fabsf(v.a[0] - 1.3f) < .06f); Dit("le jeu retrouve sa vue exacte", pareil(vu));
    ecrase = 1; Images(30); Dit("si le jeu recalcule tout, meme resultat", fabsf(cap().a[0] - v.a[0]) < 1e-6);
    jeu.a[4] = .3f; *(int*)K = 2; Images(2); Dit("camera libre : rien", pareil(cap()) && *(int*)K == 2); jeu.a[4] = .05f; *(int*)K = 1; Images(60);
    Dit("en cabine : le corps reste visible", relief::g_cache.ms == 0);
    // vue cabine forcee, puis rendue
    *(int*)K = 0; Images(1); Dit("machine vue de derriere : cabine forcee", *(int*)K == 1); g_vu = 1; casque::g_lu.valide = false; Images(1);
    Dit("casque parti : vue de derriere rendue", *(int*)K == 0 && !g_force); *(int*)K = 1; Images(1); g_vu = 1; Images(1); Dit("cabine choisie par le joueur : gardee", *(int*)K == 1);
    casque::g_lu.valide = true;
    Images(3); Dit("casque en cabine : le godet ne tourne pas la vue", suivi[0] == 0 && suivi[1] == 0); Dit("options du joueur remises", opt[0xD8] == 1 && opt[0xD9] == 1);
    *(int*)K = 2; Images(1); Dit("camera libre : options laissees", suivi[0] == 1); *(int*)K = 1; casque::g_lu.valide = false; g_vu = 1; Images(1); Dit("sans casque : le godet est suivi", suivi[0] == 1 && suivi[1] == 1); casque::g_lu.valide = true; *(int*)K = 1;
    // a pied et en moto : premiere personne
    const Vue cab = jeu; jeu.a[4] = .3f; jeu.a[2] = 55; *(int*)K = 0; pied = 1; Tete(Q(.7, 0, 0, { 0, 1.6, 0 })); g_centre.mis = false; Images(60); v = cap();
    Dit("a pied : les yeux du bonhomme, a plat", fabs(v.p[0] - 61 - .12 * sin(1.0)) < 1e-6 && fabs(v.p[1] - 3) < 1e-9 && fabs(v.p[2] - 72 + .12 * cos(1.0)) < 1e-6 && fabsf(v.a[0] - 1) < 1e-5 && fabsf(v.a[1]) < 1e-5 && fabsf(v.a[3]) < 1e-5 && v.a[2] == ANGLE_CASQUE && v.a[4] == .05f);
    Dit("a pied : le jeu retrouve sa vue exacte", pareil(vu)); Dit("a pied : mode du jeu laisse", *(int*)K == 0);
    Tete(Q(1.0, 0, 0, { 0, 1.6, 0 })); Images(60); v = cap(); Dit("a pied : la vue suit la tete", v.a[0] > 1.2f && v.a[0] < 1.35f);
    pied = 0; sansCabine = 1; g_centre.mis = false; Images(60); v = cap();
    Dit("moto : son oeil, devant la moto, a plat", fabs(v.p[0] - 62 + .33) < 1e-6 && fabs(v.p[1] - 4.07) < 1e-6 && fabs(v.p[2] - 71) < 1e-6 && fabsf(v.a[0] - 1.5707963f) < 1e-5 && fabsf(v.a[1]) < 1e-5 && *(int*)K == 0);
    { // la moto penche a droite de 30 degres et monte de 20 : le guidon, fixe sur la moto, doit rester a la meme place dans la vue
      auto guidon = [&] { const Vue z = cap(); const Cible q = Suivi((uintptr_t)S); const tete::V g = tete::Mul(q.axes, tete::V{ .2, -.6, .5 }); return tete::Mul(tete::Inv(tete::Vue(z.a[0], z.a[1], z.a[3])), tete::V{ q.oeil[0] + g.x - z.p[0], q.oeil[1] + g.y - z.p[1], q.oeil[2] + g.z - z.p[2] }); };
      const tete::V a0 = guidon(); incl = 30 / RAD; monteM = 20 / RAD; Images(60); const tete::V b0 = guidon(); Vue z = cap(); Dit("moto penchee : on reste assis dessus", fabs(a0.x - b0.x) + fabs(a0.y - b0.y) + fabs(a0.z - b0.z) < 2e-3 && fabs(fabs(z.a[3]) - incl) < 1e-3 && fabs(z.a[1] - monteM) < 1e-3 && z.a[3] < 0);
      g_penche = 0; Images(3); z = cap(); Dit("inclinaison a zero : horizon a plat", fabsf(z.a[1]) < 1e-5 && fabsf(z.a[3]) < 1e-5); g_penche = 100; yeux = "moto_penche_moins"; Images(5); yeux = 0; Images(1); Dit("Ctrl+Maj+bas : 10 % de moins, une fois", g_penche == 90); g_penche = 100; incl = monteM = 0; Images(60); v = cap(); }
    { // le vrai pilote : repere tourne d'un quart de tour (son devant z = devant de la moto +x), 1 m sous l'oeil et 0,3 m derriere
      alignas(16) uint8_t rp[0x60] = {}; const float ax[12] = { 0,0,1,0, 0,1,0,0, 1,0,0,0 }; memcpy(rp, ax, 48); double* rpos = (double*)(rp + 0x40); float sortie[4];
      auto tour = [&](int n, double retard) { for (int i = 0; i < n; i++) { rpos[0] = 62 - .3 + roule[0] - retard; rpos[1] = 3; rpos[2] = 71; if (Pose2(1, 2, 3, 4, 5, 6, 7, (uint64_t)rp, 0, sortie, 11) != 77) faux++; Images(1); } };
      tour(80, 0); Vue z = cap(); Dit("moto : la vue est aux yeux du pilote", fabs(z.p[0] - (62 - .3 + .1)) < 1e-3 && fabs(z.p[1] - 3.6) < 1e-3 && fabs(z.p[2] - 71) < 1e-3); Dit("moto : sa tete est cachee", cacheVu == 1);
      yeuxP[2] = .4f; tour(80, 0); z = cap(); Dit("il se penche : la vue avance avec lui", fabs(z.p[0] - (62 - .3 + .4)) < 1e-3); yeuxP[2] = .1f; tour(60, 0);
      for (int i = 0; i < 40; i++) { roule[0] += .2; tour(1, .2); } z = cap(); Dit("en roulant, un retard du squelette ne recule pas la camera", fabs(z.p[0] - roule[0] - (62 - .3 + .1)) < 2e-3); roule[0] = 0;
      rpos[0] = 80; Pose1(1, 2, 3, 4, 5, 6, 7, (uint64_t)rp, 0, sortie, 11); Dit("un autre bonhomme loin : sa tete reste", cacheVu == 0);
      pied = 1; Images(2); rpos[0] = 62; Pose1(1, 2, 3, 4, 5, 6, 7, (uint64_t)rp, 0, sortie, 11); Dit("pas en moto : rien de cache", cacheVu == 0); pied = 0; Sleep(600); Images(3); v = cap(); }
    yeux = "pilote_recule"; Images(20); yeux = 0; Images(2); { const Vue z = cap(); Dit("moto : reculer les yeux, enregistre", z.p[0] < v.p[0] - .04 && z.p[0] > v.p[0] - .2 && fabs(z.p[1] - v.p[1]) < 1e-6 && fabs(atof(ecrit[0]) - (z.p[0] - v.p[0])) < .006); v = z; }
    yeux = "pilote_monte"; Images(20); yeux = 0; Images(2); { const Vue z = cap(); Dit("moto : monter les yeux, enregistre", z.p[1] > v.p[1] + .04 && fabs(z.p[0] - v.p[0]) < 1e-6 && fabs(atof(ecrit[1]) - (z.p[1] - v.p[1])) < .006); }
    pied = 1; yeux = "pilote_avance"; const float g0 = g_motoAvant; Images(5); yeux = 0; pied = 0; Dit("a pied : les touches de la moto ne font rien", g_motoAvant == g0);
    { // la moto dessinee penche dans le virage, l'oeil du jeu reste droit : la vue doit suivre le dessin
      static uint8_t O[0x2000]; static uintptr_t T[0x60]; static double vir, bosses = 0; g_dessin = [](void* s, uintptr_t) -> void* { float* x = (float*)s; memset(s, 0, 0x60); x[1 * 4 + 1] = (float)cos(vir); x[1 * 4 + 2] = (float)sin(vir); x[8] = 1; double* p = (double*)((char*)s + 0x40); p[0] = 62 - .27; p[1] = 2.9 + bosses; p[2] = 71; return s; };
      T[0x2F0 / 8] = (uintptr_t)g_dessin; *(uintptr_t**)O = T; g_moto = [](uintptr_t, uintptr_t) -> uintptr_t { return (uintptr_t)O; }; g_cinema = 0; Images(60); const Vue a = cap(); Dit("moto droite : le dessin donne la meme place", fabs(a.p[0] - (62 - .33 + g_motoAvant)) < 1e-3 && fabs(a.p[1] - (4.07 + g_motoHaut)) < 1e-3 && fabsf(a.a[3]) < 1e-3);
      vir = .7; Images(60); Vue z = cap(); const double r = 1.17 + g_motoHaut; Dit("virage : la vue penche avec la moto dessinee", fabs(z.a[3] + .7) < 2e-3 && fabs(z.p[1] - (2.9 + r * cos(.7))) < 2e-3 && fabs(z.p[2] - (71 + r * sin(.7))) < 2e-3 && fabsf(z.a[0] - 1.5707963f) < 1e-3);
      O[0x11F4] = 1; incl = 1.2; Images(120); z = cap(); Dit("moto tombee : l'horizon revient a plat", fabsf(z.a[3]) < .02f && fabsf(z.a[1]) < .02f && relief::g_t.monte); O[0x11F4] = 0; incl = 0; vir = 0; Images(150);
      double saut = 0, saute = 0, c0 = cap().a[0]; Vue p = cap(); bool dedans = true; auto pas = [&](int n) { for (int i = 0; i < n; i++) { Images(1); const Vue w = cap(); for (int j = 0; j < 3; j++) saut = fmax(saut, fabs(w.p[j] - p.p[j])); saute = fmax(saute, fabs(remainder(w.a[0] - p.a[0], 6.283185307179586))); dedans &= relief::g_t.monte && relief::g_cache.ms > 0; p = w; } };
      genre = 2; roule[1] = -1; pas(60); Dit("embarquer, debarquer : on reste dedans, cap tenu", dedans && fabs(p.a[0] - c0) < 1e-4 && p.p[1] < 3.6); roule[1] = 0; genre = 1; pied = 1; pas(150); const Vue w = cap(); printf("glisse : dedans %d saut %.3f m, %.3f rad, fin %.4f %.4f (jeu %.4f)\n", dedans, saut, saute, w.p[1], w.a[0], jeu.a[0]); Dit("puis a pied, sans saut", dedans && saut < .25 && saute < .12 && fabs(w.p[1] - 3) < 1e-3 && fabsf(w.a[0] - jeu.a[0]) < 2e-3f + .35f);
      pied = 0; Images(150); g_dessin = 0; g_cinema = 1; Images(60); }
    { static int geste = 0; static uint8_t W[0x2000]; g_marcheur = [](uintptr_t, uintptr_t) -> uintptr_t { *(int*)(W + 0x195C) = geste; return (uintptr_t)W; }; static bool moto = true; g_moto = [](uintptr_t, uintptr_t) -> uintptr_t { return moto; };
      Images(60); Dit("moto : le bonhomme est cache", relief::g_cache.ms > 0 && relief::g_t.monte); moto = false; Images(2); Dit("machine sans cabine : le corps reste", relief::g_cache.ms == 0 && relief::g_t.monte); moto = true;
      genre = 2; Images(2); Dit("embarquer, debarquer, chute : ecran cinema, bonhomme visible", pareil(cap()) && !relief::g_t.monte && relief::g_cache.ms == 0);
      genre = 1; Images(10); Dit("juste apres : encore le cinema", pareil(cap()) && !relief::g_t.monte); Images(90); Dit("ensuite : premiere personne", !pareil(cap()) && relief::g_t.monte);
      pied = 1; geste = 3; Images(3); Dit("il se releve : ecran cinema", pareil(cap()) && !relief::g_t.monte); geste = 0; Images(90); Dit("debout : premiere personne, bonhomme cache", relief::g_t.monte && relief::g_cache.ms > 0); geste = 1; Images(3); Dit("un autre geste : pas de cinema", relief::g_t.monte); geste = 0; pied = 0;
      const LONG l0 = image::g_loin; yeux = "menu_pres"; for (int i = 0; i < 20; i++) { Sleep(10); Distance(); } yeux = 0; Distance(); Dit("Ctrl+haut : menus plus proches, enregistre", image::g_loin < l0 - 10 && image::g_loin > l0 - 60 && atoi(ecrit[0]) == image::g_loin);
      yeux = "menu_pres"; for (int i = 0; i < 150; i++) { Sleep(10); Distance(); } yeux = 0; Distance(); Dit("menus : jamais plus pres que 1,5 m", image::g_loin == 150); image::g_loin = l0; }
    genre = 2; Images(2); Dit("chute en moto : vue du jeu", pareil(cap())); genre = 0; Images(2); Dit("personne : rien", pareil(cap()));
    genre = 1; sansCabine = 0; pied = 1; casque::g_lu.valide = false; g_vu = 1; Images(3); Dit("a pied sans casque : rien", pareil(cap())); pied = 0;
    jeu = cab; *(int*)K = 1; casque::g_lu.valide = true; Tete(Q(1.0, 0, 0, { .1, 1.6, 0 })); g_centre.mis = false; Images(60);
    { image::Marque m; Dit("casque : l'image est rattachee a la tete", image::Trouve(image::Ms(), m) && m.monte && m.angle == ANGLE_CASQUE && m.tete.p.x == .1); }
    imm = 1; Images(3); imm = 0; Images(60); { image::Marque m; Dit("casque, Maj+Suppr : grand ecran, vue du jeu", !g_immersif && pareil(cap()) && image::Trouve(image::Ms(), m) && !m.monte); }
    imm = 1; Images(3); imm = 0; *(int*)K = 1; Images(60); Dit("casque, Maj+Suppr encore : immersif", g_immersif && !pareil(cap()));
    { const LONG r0 = image::g_retard; yeux = "retard_plus"; Images(4); yeux = 0; Images(1); Dit("Alt+droite : 5 ms de plus, une fois", image::g_retard == r0 + 5); }
    casque::g_lu.valide = false; Images(60); Dit("casque perdu : retour a la vue du jeu", pareil(cap())); casque::g_lu.valide = true; Images(60);
    Images(60); session = 1; Images(2); Dit("multijoueur : rien", pareil(cap())); session = 0;
    Images(60); tenue = 1; Images(5); tenue = 0; Images(60); v = cap(); Dit("un coup de touche recentre", fabsf(v.a[0] - 1) < 1e-5 && fabs(v.p[0] - 60) < 1e-9);
    // chaque geste de la tete va dans le bon sens, vue du jeu a plat
    jeu = { { 60, 5, 70 }, { 0, 0, 80, 0, .05f } }; Ecrit(C, jeu); g_pose = false; *(float*)(K + 0x180) = 0; ecrase = 1; double w[8] = {}; tete::Pose h;
    tete::Demo(0, h); Tete(h); g_centre.mis = false; Images(60);
    for (int i = 0; i < 8; i++) { tete::Demo(1 + 3 * i + 1.4, h); Tete(h); Images(2); const Vue z = cap(); const double q[8] = { z.a[0], -z.a[0], z.a[1], -z.a[1], -z.a[3], z.a[3], 70 - z.p[2], z.p[0] - 60 }; w[i] = q[i]; }
    // mode immersif, sans casque
    casque::g_lu.etat = casque::FERME; casque::g_lu.valide = false; g_vu = 0; g_part = 0; *(int*)K = 0; Images(3); Dit("immersif eteint : rien", pareil(cap()) && *(int*)K == 0);
    auto coup = [&] { imm = 1; Images(3); imm = 0; Images(3); };
    coup(); Dit("immersif en machine : cabine forcee, vue du jeu exacte", g_immersif && *(int*)K == 1 && pareil(cap())); Dit("immersif : le godet ne tourne pas la vue", suivi[0] == 0 && suivi[1] == 0);
    Images(320); Dit("immersif : reste allume", g_immersif && *(int*)K == 1);
    *(int*)K = 0; pied = 1; jeu.a[0] = 1; jeu.a[1] = -.3f; jeu.a[4] = .3f; Images(3); v = cap(); Dit("immersif a pied : ses yeux, la souris tourne et penche", fabs(v.p[0] - 61 - .12 * sin(1.0)) < 1e-6 && fabs(v.p[1] - 3) < 1e-9 && fabsf(v.a[0] - 1) < 1e-5 && fabsf(v.a[1] + .3f) < 1e-5 && v.a[4] == .05f);
    pied = 0; sansCabine = 1; jeu.a[0] = 1.5707963f + .2f; Images(3); v = cap(); Dit("immersif en moto : droit devant", fabs(v.p[0] - 62 + .33 - g_motoAvant) < 1e-6 && fabsf(v.a[0] - 1.5707963f) < 1e-5 && *(int*)K == 0);
    jeu.a[0] = 1.5707963f - 1; Images(3); v = cap(); Dit("immersif en moto : la souris regarde a cote", fabsf(v.a[0] - (1.5707963f - .74f)) < 1e-5);
    session = 1; Images(2); Dit("immersif en multijoueur : rien", pareil(cap())); session = 0; sansCabine = 0; Images(3); const bool avant = *(int*)K == 1;
    imm = 1; Images(3); imm = 0; tenue = 1; Images(5); tenue = 0; Images(3); Dit("immersif eteint : vue de derriere rendue", avant && !g_immersif && *(int*)K == 0 && pareil(cap()));
    jeu = { { 60, 5, 70 }, { 0, 0, 80, 0, .05f } }; Ecrit(C, jeu);
    // connexion automatique : seulement si SteamVR roule, et jamais apres un debranchement a la main
    g_refus = true; g_steamvr = 5; Images(3); Dit("debranche a la main : pas de reconnexion", !casque::g_vit && casque::Lis().etat == casque::FERME);
    g_steamvr = 0; Images(2); Dit("SteamVR ferme : on oublie le refus", !g_refus && !casque::g_vit); g_steamvr = 1; Images(3); Dit("SteamVR vu une fois : on attend", !casque::g_vit && casque::Lis().etat == casque::FERME); g_steamvr = 0;
    Dit("Maj+Suppr ne lance pas le casque", !casque::g_vit && casque::Lis().etat == casque::FERME);
    Images(3); Dit("tete : droite, gauche", fabs(w[0]*RAD - 40) < .1 && fabs(w[1]*RAD - 40) < .1); Dit("tete : haut, bas", fabs(w[2]*RAD - 25) < .1 && fabs(w[3]*RAD - 25) < .1);
    Dit("tete : epaule droite, gauche", fabs(w[4]*RAD - 20) < .1 && fabs(w[5]*RAD - 20) < .1); Dit("tete : avance, a droite", fabs(w[6] - .3) < 1e-3 && fabs(w[7] - .3) < 1e-3);

    wcscpy_s(casque::g_dll, L"Z:\\absent.dll"); g_steamvr = 5; Images(30); Dit("SteamVR roule : le mod essaie tout seul", casque::Lis().etat == casque::ERREUR && g_auto);
    casque::g_lu.texte[0] = 0; Images(30); Dit("echec : pas de nouvel essai avant 15 s", !casque::g_lu.texte[0]); g_steamvr = 0;
    // rechargement a chaud : le coeur rend tout avant de partir
    { *(int*)K = 0; Tete(Q(.5, 0, 0, { 0, 1.6, 0 })); g_centre.mis = false; Images(10); const bool force = *(int*)K == 1 && g_pose; coeur::Base bb = {}; g_avantCasque = true; Fin((uint64_t)S, &bb);
      Dit("remplace en cabine : vue et mode du jeu rendus", force && *(int*)K == 0 && pareil(cap()) && g_fini); Dit("mode immersif garde apres un rechargement", bb.immersif); }
    Dit("parametres passes tels quels", faux == 0); printf("%s\n", faux ? "ECHEC" : "TOUT EST BON"); return faux != 0; }
