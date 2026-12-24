// Calculs du suivi de la tete. Axes du jeu et d'OpenXR : x droite, y haut, -z devant.
// Le jeu : orientation = Cap(cap) * Pente(pente) * Roulis(roulis), en radians ; cap positif = a droite,
// pente positive = vers le haut, roulis positif = cote droit qui monte (lu dans dirttown.exe+0xBB2720).
#pragma once
#include <math.h>
namespace tete {
struct M { double m[3][3]; };                             // colonnes = droite, haut, arriere
struct V { double x, y, z; };
inline M Mul(const M& a, const M& b) { M r; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) r.m[i][j] = a.m[i][0]*b.m[0][j] + a.m[i][1]*b.m[1][j] + a.m[i][2]*b.m[2][j]; return r; }
inline M Inv(const M& a) { M r; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) r.m[i][j] = a.m[j][i]; return r; }
inline V Mul(const M& a, V v) { return { a.m[0][0]*v.x + a.m[0][1]*v.y + a.m[0][2]*v.z, a.m[1][0]*v.x + a.m[1][1]*v.y + a.m[1][2]*v.z, a.m[2][0]*v.x + a.m[2][1]*v.y + a.m[2][2]*v.z }; }
inline M Cap(double a)    { const double c = cos(a), s = sin(a); return { { { c, 0, -s }, { 0, 1, 0 }, { s, 0, c } } }; }
inline M Pente(double a)  { const double c = cos(a), s = sin(a); return { { { 1, 0, 0 }, { 0, c, -s }, { 0, s, c } } }; }
inline M Roulis(double a) { const double c = cos(a), s = sin(a); return { { { c, -s, 0 }, { s, c, 0 }, { 0, 0, 1 } } }; }
inline M Vue(double cap, double pente, double roulis) { return Mul(Mul(Cap(cap), Pente(pente)), Roulis(roulis)); }
inline void Angles(const M& r, double& cap, double& pente, double& roulis) {
    const double fx = -r.m[0][2], fy = -r.m[1][2], fz = -r.m[2][2];
    cap = atan2(fx, -fz); pente = asin(fy > 1 ? 1 : fy < -1 ? -1 : fy);
    const M reste = Mul(Inv(Mul(Cap(cap), Pente(pente))), r);
    roulis = atan2(reste.m[1][0], reste.m[0][0]);
}
struct Pose { double x, y, z, w; V p; };                  // quaternion et position (m)
inline M Mat(const Pose& q) {
    const double x = q.x, y = q.y, z = q.z, w = q.w;
    return { { { 1-2*(y*y+z*z), 2*(x*y-z*w), 2*(x*z+y*w) }, { 2*(x*y+z*w), 1-2*(x*x+z*z), 2*(y*z-x*w) }, { 2*(x*z-y*w), 2*(y*z+x*w), 1-2*(x*x+y*y) } } };
}
inline Pose PoseDe(double cap, double pente, double roulis, V p) {   // l'inverse de Mat : Cap * Pente * Roulis
    const double a = cos(-cap/2), b = sin(-cap/2), c = cos(pente/2), d = sin(pente/2), e = cos(roulis/2), f = sin(roulis/2);
    return { a*d*e + b*c*f, b*c*e - a*d*f, a*c*f - b*d*e, a*c*e + b*d*f, p };
}
// Pour les essais hors du jeu : une fausse tete fait un mouvement a la fois, 3 s chacun (aller, tenir, revenir).
struct Geste { const char* nom; double cap, pente, roulis; V p; };
inline const Geste* Demo(double sec, Pose& h) {
    static const Geste G[] = {
        { "tourne a DROITE", 40, 0, 0, { 0, 0, 0 } }, { "tourne a GAUCHE", -40, 0, 0, { 0, 0, 0 } },
        { "regarde en HAUT", 0, 25, 0, { 0, 0, 0 } }, { "regarde en BAS", 0, -25, 0, { 0, 0, 0 } },
        { "penche sur l'epaule DROITE", 0, 0, -20, { 0, 0, 0 } }, { "penche sur l'epaule GAUCHE", 0, 0, 20, { 0, 0, 0 } },
        { "AVANCE de 30 cm", 0, 0, 0, { 0, 0, -.3 } }, { "se deplace a DROITE de 30 cm", 0, 0, 0, { .3, 0, 0 } },
    };
    const double t = sec - 1; const int i = (int)floor(t / 3); const double k = t - i * 3.0;   // 1 s immobile avant
    h = PoseDe(0, 0, 0, { 0, 0, 0 });
    if (t < 0) return G; if (i >= 8) return 0;
    double w = k < .8 ? k / .8 : k < 2 ? 1 : k < 2.8 ? (2.8 - k) / .8 : 0; w = w * w * (3 - 2 * w); const double d = w / 57.29577951308232; const Geste& g = G[i];
    h = PoseDe(g.cap * d, g.pente * d, g.roulis * d, { g.p.x * w, g.p.y * w, g.p.z * w }); return G + i;
}
// Le centre : ou le joueur regardait au moment du recentrage. Seulement le cap : dans le casque, l'horizon doit rester a plat.
struct Centre { M cap; V p; bool mis = false; };
inline void Recentre(Centre& c, const Pose& h) { double a, b, g; Angles(Mat(h), a, b, g); c.cap = Cap(-a); c.p = h.p; c.mis = true; }
inline double Borne(double v, double b) { return v > b ? b : v < -b ? -b : v; }
// Mouvement depuis le centre. part = 0 (rien) a 1 (tout), pour entrer et sortir en douceur.
inline void Bouge(const Centre& c, const Pose& h, double part, M& rot, V& dep) {
    const M r = Mul(c.cap, Mat(h));
    double a, b, g; Angles(r, a, b, g); rot = part >= 1 ? r : Vue(a * part, b * part, g * part);
    dep = Mul(c.cap, V{ h.p.x - c.p.x, h.p.y - c.p.y, h.p.z - c.p.z });
    dep = { Borne(dep.x, 0.6) * part, Borne(dep.y, 0.4) * part, Borne(dep.z, 0.6) * part };
}
// Ajoute la tete a la vue du jeu. regard = pente du regard a la souris dans la cabine : on l'enleve, c'est la
// tete qui regarde en haut et en bas ; sinon l'horizon serait penche dans le casque.
inline void Applique(double pos[3], float& cap, float& pente, float& roulis, double regard, const M& rot, const V& dep) {
    const M siege = Mul(Vue(cap, pente, roulis), Pente(-regard));
    double a, b, g; Angles(Mul(siege, rot), a, b, g);
    const V d = Mul(siege, dep); pos[0] += d.x; pos[1] += d.y; pos[2] += d.z;
    cap = (float)(cap + remainder(a - cap, 6.283185307179586)); pente = (float)b; roulis = (float)g;
}
}
