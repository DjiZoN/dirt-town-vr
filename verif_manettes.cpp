// Verifie manettes.h sans le jeu ni le casque : boutons, leviers tenus, fausse manette.
#include "manettes.h"
#include "laser.h"
#include <stdio.h>
using namespace manettes;
static int faux = 0; static void Dit(const char* n, bool ok) { printf("%s : %s\n", ok ? "OK " : "NON", n); if (!ok) faux++; }
static bool Pres(double a, double b) { return fabs(a - b) < 1e-6; }
static int16_t gA[6]; static bool gB[NB]; static int detaches = 0; static Desc gD; static uint8_t H[0x200], Jo[0x200]; static uint8_t* liste = 0; static bool gGuide = false;
int main() {
    Brut b = {}; b.cap = tete::Cap(0); Memoire s = {}; double t = 1000; int ctx = 0; const double C = .08;
    auto pas = [&](double ms = 10) { t += ms; return Traduit(b, ctx, C, s, t); }; Main &g = b.m[0], &d = b.m[1]; Pad p;
    p = pas(); Dit("manettes absentes : tout au neutre", !p.boutons && !p.axe[0] && !p.axe[5]);
    g.active = d.active = g.place = d.place = true; g.y = 1; d.x = -.5; d.gachette = .7; d.bas = g.haut = true; g.poignee = 1; p = pas();
    Dit("sticks : haut = moins, comme Xbox", Pres(p.axe[1], -1) && Pres(p.axe[2], -.5)); Dit("gachette, A, Y, LB", Pres(p.axe[5], .7) && p.boutons == (1u << A | 1u << Y | 1u << LB));
    g = d = {}; g.active = d.active = g.place = d.place = true;
    g.clic = true; pas(); p = pas(); Dit("clic gauche : on attend", !p.boutons); g.clic = false; p = pas(); Dit("clic bref : LS", p.boutons == 1u << LS); p = pas(200); Dit("puis relache", !p.boutons);
    g.clic = true; pas(); p = pas(400); Dit("clic tenu : LS tenu", p.boutons == 1u << LS); g.clic = false; pas(); p = pas(200); Dit("clic tenu relache : pas de deuxieme coup", !p.boutons);
    g.clic = true; pas(); d.y = 1; p = pas(); Dit("clic + stick droit en haut : croix haut, vue immobile", p.boutons == 1u << HAUT && !p.axe[3]); d.y = 0; d.x = 1; p = pas(); Dit("croix droite", p.boutons == 1u << DROITE); d.x = 0; g.clic = false; p = pas(); Dit("apres la croix : pas de LS", !p.boutons);
    g.menu = true; pas(); g.menu = false; p = pas(); Dit("menu, un coup : Start", p.boutons == 1u << START); pas(200); g.menu = true; pas(); p = pas(600); Dit("menu tenu : Back", p.boutons == 1u << BACK); g.menu = false; p = pas(); Dit("menu relache : pas de Start", !p.boutons);
    // leviers du bulldozer
    ctx = LEVIER_G | LEVIER_D | AVEC_LB; g.p = { -.3, 1, -.4 }; d.p = { .3, 1, -.4 }; p = pas(); Dit("main ouverte : rien", !p.tient[0] && !p.axe[0]);
    g.poignee = 1; p = pas(); Dit("serrer : on tient, au neutre, sans LB", p.tient[0] && p.prise[0] && !p.boutons && !p.axe[0] && !p.axe[1]); p = pas(); Dit("la prise ne compte qu'une fois", !p.prise[0]);
    g.p.x += .01; p = pas(); Dit("main qui tremble de 1 cm : neutre", !p.axe[0]); g.p.x -= .01; g.p.z -= .08; p = pas(); Dit("main 8 cm en avant : a fond en avant", Pres(p.axe[1], -1) && !p.axe[0]);
    g.p.z += .034; p = pas(); Dit("a moitie : la moitie", Pres(p.axe[1], -.5)); g.p.y += .2; p = pas(); Dit("monter la main ne fait rien", Pres(p.axe[1], -.5));
    g.poignee = .5; p = pas(); Dit("desserrer un peu : on tient encore", p.tient[0]); g.place = false; p = pas(); Dit("main perdue de vue : neutre", !p.axe[1]); g.place = true; g.poignee = .2; p = pas(); Dit("lacher : neutre", !p.tient[0] && !p.axe[1]);
    d.poignee = 1; p = pas(); Dit("levier droit : LB tenu", p.boutons == 1u << LB && p.tient[1]); d.p.z += .2; p = pas(); Dit("tirer : lame vers le haut, jamais plus que le fond", Pres(p.axe[3], 1)); ctx &= ~AVEC_LB; p = pas(); Dit("reglage sans LB", !p.boutons && Pres(p.axe[3], 1));
    d.poignee = 0; pas(); b.cap = tete::Cap(1.5707963267948966); d.p = {}; d.poignee = 1; pas(); d.p.x = .08; p = pas(); Dit("joueur tourne a droite : devant reste devant", Pres(p.axe[3], -1) && fabs(p.axe[2]) < 1e-6);
    ctx = 0; p = pas(); Dit("on sort de la machine : le levier est lache, la poignee redevient RB", !p.tient[1] && p.boutons == 1u << RB && !p.axe[3]);
    // quelles machines
    const char* T = "version = 10\n\n[loader.curl]\npad = '-RS x'\npad_alt = ''\n\n[loader.lift]\npad = 'RS y'\npad_alt = ''\n\n[loader.orbit]\npad = 'none'\n";
    Dit("chargeuse, commandes du joueur : RS sans LB", ContexteDe("large_loader_2", T, -1) == LEVIER_D); Dit("chargeuse d'origine : avec LB", ContexteDe("large_loader_2", "", -1) == (LEVIER_D | AVEC_LB));
    Dit("chargeuse remise sur LB", ContexteDe("large_loader_2", "[loader.lift]\npad = 'LB + RS y'\n", -1) == (LEVIER_D | AVEC_LB)); Dit("une section sans pad ne prend pas celui de la suivante", !SansLB("[loader.lift]\nkey = 'A'\n\n[x]\npad = 'RS y'\n", "loader.lift"));
    Dit("bulldozer", ContexteDe("dozer", T, -1) == 7 && ContexteDe("dozer", T, 0) == 3); Dit("pelle : deux leviers, sans LB", ContexteDe("excavator", T, -1) == 3); Dit("camion, moto, a pied : aucun levier", !ContexteDe("truck", T, -1) && !ContexteDe("dirtbike_2", T, -1) && !ContexteDe("walker", T, -1) && !ContexteDe("", T, -1) && !ContexteDe("hauler", T, 1));
    Dit("valeurs SDL : bornes", Axe(1) == 32767 && Axe(-1) == -32767 && Axe(0) == 0 && Gachette(0) == -32768 && Gachette(1) == 32767 && Gachette(9) == 32767);
    // la fausse manette, avec un faux jeu
    J = { [](const Desc* x) -> uint32_t { gD = *x; *(uint32_t*)H = 7; liste = H; return 7; }, [](uint32_t i) { detaches += i == 7; liste = 0; return true; }, [](void* j, int a, int16_t v) { if (j == Jo) gA[a] = v; return true; }, [](void* j, int k, bool e) { if (j == Jo) gB[k] = e; if (k == GUIDE && e) gGuide = true; return true; }, &liste };
    Jeu(true); Dit("aucune Touch vue : pas de fausse manette", !g_id); g_vues = 1; Jeu(true); Jeu(true); Dit("Touch vues : attachee, fiche juste", g_id == 7 && gD.version == 0x88 && gD.type == 1 && gD.axes == 6 && gD.boutons == 15 && gD.maj && gD.vibre);
    gD.maj(0); Dit("pas encore ouverte par le jeu : rien", g_maj == 0); *(uint8_t**)(H + 0x100) = Jo; gD.maj(0); Dit("memoire pas comme prevu : on ne touche a rien", g_maj == 0); *(uint8_t**)(Jo + 0x148) = H;
    Pad q = {}; q.axe[1] = -1; q.axe[4] = 1; q.boutons = 1u << B; Donne(q, Ms()); gD.maj(0); Dit("le jeu recoit sticks, gachettes et boutons", gA[1] == -32767 && gA[4] == 32767 && gA[5] == -32768 && gB[B] && !gB[A]);
    Sleep(350); gD.maj(0); Dit("casque fige : tout revient au neutre", gA[1] == 0 && gA[4] == -32768 && !gB[B]); for (int i = 0; i < 12; i++) { Sleep(50); gD.maj(0); } Dit("un coup de Guide au depart, puis relache", gGuide && !gB[GUIDE]);
    gD.vibre(0, 100, 5000); Dit("vibration recue", g_vib == 5000); Jeu(false); Dit("casque parti : detachee une fois", detaches == 1 && !g_id && !g_vib); Jeu(true); Dit("casque revenu : attachee de nouveau", g_id == 7);
    J.liste = (uint8_t**)8; gD.maj(0); Dit("faute memoire : arretee, le jeu continue", g_mort); Jeu(true); Dit("et detachee", !g_id && detaches == 2);
    // le laser
    { const image::Coins c = image::Plan(tete::Cap(0), { 0, 1.6, 0 }, 2, 1.7, 1); double u = 0, v = 0; tete::V o; const tete::V m = { .2, 1.2, -.3 }; const auto vers = [&](double x, double y) { return laser::Vise(c, m, { x - m.x, y - m.y, -2 - m.z }, u, v, o); };
      Dit("laser : centre du panneau", vers(0, 1.6) && Pres(u, .5) && Pres(v, .5)); Dit("laser : coin haut gauche", vers(-1.699, 2.599) && u < .001 && v < .001); Dit("laser : a cote", !vers(1.8, 1.6)); Dit("laser : dans le dos", !laser::Vise(c, m, { 0, 0, 1 }, u, v, o));
      const image::Coins t = image::Plan(tete::Cap(1), { 5, 1, 5 }, 2, 1.7, 1); const tete::V k = { t.p[0].x + .25 * (t.p[1].x - t.p[0].x), t.p[0].y + .75 * (t.p[2].y - t.p[0].y), t.p[0].z + .25 * (t.p[1].z - t.p[0].z) }; Dit("laser : panneau tourne", laser::Vise(t, { 5, 1, 5 }, { k.x - 5, k.y - 1, k.z - 5 }, u, v, o) && Pres(u, .25) && Pres(v, .75));
      laser::Etat e; laser::Rayon r[2] = { { true, .1, .1, 0 }, { true, .5, .5, 0 } }; laser::Ordre q = laser::Pointe(e, true, r); Dit("main droite d'abord", q.main == 1 && q.bouge && Pres(q.u, .5) && !q.baisse);
      r[1].u = .502; q = laser::Pointe(e, true, r); Dit("petit tremblement : adouci", q.u > .5 && q.u < .501); r[1].u = .8; q = laser::Pointe(e, true, r); Dit("grand geste : tout de suite", Pres(q.u, .8));
      r[1].gachette = 1; q = laser::Pointe(e, true, r); Dit("gachette : un clic", q.baisse && e.avale[1]); r[1].u = .81; q = laser::Pointe(e, true, r); Dit("la main bouge en cliquant : le point reste", !q.baisse && Pres(q.u, .8)); r[1].u = .9; laser::Pointe(e, true, r); q = laser::Pointe(e, true, r); Dit("elle part vraiment : on glisse", Pres(q.u, .9));
      r[0].gachette = 1; q = laser::Pointe(e, true, r); Dit("l'autre main n'interrompt pas", q.main == 1 && !q.baisse); r[0].gachette = 0; r[1].gachette = 0; q = laser::Pointe(e, true, r); Dit("relacher", q.leve && !e.appuie);
      r[0].gachette = 1; q = laser::Pointe(e, true, r); Dit("gachette gauche : la main gauche prend le laser", q.main == 0 && q.baisse && Pres(q.u, .1)); q = laser::Pointe(e, false, r); Dit("menu ferme en appuyant : relache", q.leve && q.main < 0); q = laser::Pointe(e, false, r); Dit("cette gachette ne va pas au jeu avant d'etre lachee", e.avale[0] && !q.leve); r[0].gachette = 0; laser::Pointe(e, false, r); Dit("lachee : elle revient au jeu", !e.avale[0]);
      r[0].touche = false; q = laser::Pointe(e, true, r); Dit("main gauche a cote : la droite reprend", q.main == 1 && !q.baisse); r[1].touche = false; q = laser::Pointe(e, true, r); Dit("aucune main ne vise : souris tranquille", q.main < 0 && !q.bouge);
      laser::g_menu = 1; laser::g_menuMs = (LONGLONG)GetTickCount64(); const bool ici = laser::Menu(); laser::g_menuMs -= 1000; Dit("jeu fige : pas de laser", ici && !laser::Menu()); }
    printf("%s\n", faux ? "ECHEC" : "TOUT EST BON"); return faux != 0; }
