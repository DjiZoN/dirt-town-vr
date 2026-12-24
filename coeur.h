// Entre la base (vr_quest.dll, accrochee au jeu, ne change plus) et le coeur (coeur\vr_coeur.dll, rechargeable a chaud).
// Changer ce fichier oblige a fermer le jeu : augmenter alors VERSION.
#pragma once
#include <stdint.h>
struct MLApi;
namespace coeur {
static const int VERSION = 5;
typedef uint64_t (*CamFn)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
typedef uint64_t (*PoseFn)(uint64_t, uint64_t, uint64_t, float, float, float, uint64_t, uint64_t, uint32_t, float*, uint64_t);
typedef uint64_t (*SceneFn)(uint8_t*, void*, void*, const void*, float, void*);
typedef uint64_t (*UiFn)(void*, void*, void*, void*);
typedef void* (*PasseFn)(void*, const void*, uint32_t, const void*);
typedef uint64_t (*MenuFn)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
typedef uint64_t (*AttenteFn)(void*, void*);
typedef void (*RangeFn)(void*, void*);
typedef void (*TailleFn)(uint8_t*, uint32_t, uint32_t, float);
struct Base { int version; const MLApi* ml; CamFn camera; PoseFn pose1, pose2; SceneFn scene; UiFn ui; PasseFn passe; RangeFn range; TailleFn taille; MenuFn menu; AttenteFn attente; bool relief, refus, immersif; int tour; };   // les fonctions du jeu
struct Coeur { CamFn camera; PoseFn pose1, pose2; SceneFn scene; UiFn ui; PasseFn passe; RangeFn range; TailleFn taille; void (*menu)(void*, void*); AttenteFn attente; void (*fin)(uint64_t site, Base*); };
typedef bool (*Debut)(const Base*, Coeur*);
}
