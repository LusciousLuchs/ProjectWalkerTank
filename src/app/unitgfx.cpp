#include "unitgfx.hpp"
#include <cmath>
#include <algorithm>
#include "factions.hpp"

using namespace g3;

// ---------------------------------------------------------------- infantry
// Each faction's squad looks its own (sim.cpp infantryKit says what they carry):
//   Tianxia ghost squads: dark hooded ghillie cloaks.            Tahaluf: sand, shemagh and goggles, Saqr launcher.
//   Pact recon: blue-grey, visored helmets, a quad drone.         Sankofa: earthy, headwraps, an incendiary RPG.
//   Gran Colombia: tan, boonie hats, a long 20 mm rifle.          Empire: bulky powered exosuits.
namespace {
struct Look { Col uni, gear, skin, head; float bulk; };
Look lookOf(int f, Col pri, Col dark) {
    switch ((FactionId)f) {
        case FactionId::Tianxia:      return {{0.16f, 0.19f, 0.16f}, {0.10f, 0.11f, 0.10f}, {0.80f, 0.64f, 0.50f}, {0.13f, 0.16f, 0.12f}, 1.0f};
        case FactionId::Tahaluf:      return {{0.72f, 0.62f, 0.44f}, {0.45f, 0.38f, 0.26f}, {0.62f, 0.46f, 0.33f}, {0.85f, 0.80f, 0.70f}, 1.0f};
        case FactionId::Pact:         return {{0.36f, 0.42f, 0.50f}, {0.20f, 0.23f, 0.28f}, {0.85f, 0.70f, 0.58f}, {0.30f, 0.35f, 0.42f}, 1.0f};
        case FactionId::Sankofa:      return {{0.45f, 0.33f, 0.20f}, {0.28f, 0.22f, 0.14f}, {0.36f, 0.24f, 0.16f}, {0.70f, 0.40f, 0.12f}, 1.0f};
        case FactionId::GranColombia: return {{0.58f, 0.52f, 0.36f}, {0.32f, 0.30f, 0.20f}, {0.66f, 0.50f, 0.36f}, {0.50f, 0.46f, 0.30f}, 1.0f};
        case FactionId::Empire:       return {mixc(pri, {0.85f, 0.85f, 0.85f}, 0.4f), mixc(dark, {0.1f, 0.1f, 0.12f}, 0.3f), {0.80f, 0.64f, 0.50f}, {0.92f, 0.92f, 0.94f}, 1.25f};
        default:                      return {pri, dark, {0.8f, 0.65f, 0.5f}, dark, 1.0f};
    }
}
const Col GUNMETAL{0.16f, 0.17f, 0.18f};

void rifle(float len) {   // along +z from the current point
    push(); box(0.07f, 0.12f, len, GUNMETAL); translate(0, -0.12f, len * 0.1f); box(0.05f, 0.16f, 0.08f, GUNMETAL); pop();
}

// one soldier at the current transform, facing +z, standing on y = 0. role: 0 rifleman, 1 heavy weapon gunner.
void soldier(int f, const Look& L, int role, float walk, float time, int k) {
    float b = L.bulk, s = std::sin(walk);
    bool kneel = role == 1 && f != (int)FactionId::Empire && f != (int)FactionId::Sankofa;
    bool prone = role == 1 && f == (int)FactionId::GranColombia;
    if (prone) {   // the 20 mm rifle team lies behind a long rifle on a bipod
        push(); translate(0, 0.18f, -0.4f);
        box(0.45f, 0.25f, 1.0f, L.uni);                                       // torso
        push(); translate(0, 0, -0.95f); box(0.40f, 0.2f, 0.9f, L.gear); pop();   // legs
        push(); translate(0, 0.08f, 0.62f); ellipsoid(0.13f, 0.13f, 0.14f, 4, 6, L.skin); translate(0, 0.07f, 0); frustum(0.26f, 0.1f, 0.12f, 8, L.head); pop();
        push(); translate(0.05f, 0.05f, 0.7f); box(0.09f, 0.14f, 2.4f, GUNMETAL); translate(0, 0, 1.25f); box(0.05f, 0.05f, 0.5f, GUNMETAL);
        translate(0, -0.12f, -0.4f); limb(toWorld({-0.15f, -0.08f, 0}), toWorld({0.15f, -0.08f, 0}), 0.03f, 0.03f, GUNMETAL); pop();
        push(); translate(0.05f, 0.18f, 0.6f); box(0.06f, 0.08f, 0.35f, {0.1f, 0.1f, 0.1f}); pop();   // scope
        pop();
        return;
    }
    float hipY = kneel ? 0.55f : 0.95f * b;
    // legs
    for (int side = -1; side <= 1; side += 2) {
        push(); translate(side * 0.12f * b, hipY, 0);
        if (kneel) { rotX(side < 0 ? -1.4f : 0.2f); }
        else rotX(s * 0.45f * side);
        push(); translate(0, -0.25f * b, 0); box(0.17f * b, 0.5f * b, 0.2f * b, L.gear); pop();
        push(); translate(0, -0.7f * b, kneel && side < 0 ? 0.0f : 0.0f);
        if (kneel && side < 0) rotX(1.5f);
        box(0.15f * b, 0.5f * b, 0.17f * b, L.gear); translate(0, -0.27f * b, 0.06f); box(0.16f * b, 0.1f, 0.3f * b, {0.1f, 0.09f, 0.08f}); pop();
        pop();
    }
    push(); translate(0, hipY, 0);
    if (f == (int)FactionId::Tianxia) {   // a hooded ghillie cloak over the whole figure
        push(); translate(0, 0.32f, -0.02f); frustum(0.38f, 0.24f, 0.75f, 7, L.uni); pop();
        push(); translate(0, 0.84f, 0); ellipsoid(0.17f, 0.2f, 0.18f, 4, 7, L.head); translate(0, -0.02f, 0.08f); ellipsoid(0.1f, 0.1f, 0.06f, 3, 6, {0.05f, 0.05f, 0.05f}); pop();
        for (int t = 0; t < 4; t++) { push(); rotY(t * 1.57f + k); translate(0.22f, 0.15f, 0.1f); rotZ(0.5f); box(0.05f, 0.4f, 0.12f, mulc(L.uni, 1.3f)); pop(); }   // ragged strips
    } else {
        push(); translate(0, 0.32f * b, 0); box(0.42f * b, 0.6f * b, 0.26f * b, L.uni); pop();            // torso
        push(); translate(0, 0.36f * b, 0.02f); box(0.46f * b, 0.42f * b, 0.32f * b, L.gear); pop();      // vest / chest plate
        if (f == (int)FactionId::Empire) {   // exosuit: shoulder plates, a back pack, a helmet with a glowing slit
            for (int side = -1; side <= 1; side += 2) { push(); translate(side * 0.32f * b, 0.58f * b, 0); box(0.22f, 0.16f, 0.36f, L.uni); pop(); }
            push(); translate(0, 0.42f * b, -0.25f * b); box(0.4f, 0.5f, 0.22f, L.gear); pop();
            push(); translate(0, 0.86f * b, 0); box(0.3f, 0.32f, 0.34f, L.head);
            setEmissive(true); translate(0, 0.03f, 0.175f); box(0.22f, 0.04f, 0.01f, {1.0f, 0.3f, 0.25f}); setEmissive(false); pop();
        } else {
            push(); translate(0, 0.8f * b, 0); ellipsoid(0.12f, 0.14f, 0.13f, 4, 7, L.skin);
            switch ((FactionId)f) {
                case FactionId::Tahaluf:   // shemagh wrapped round the head, goggles
                    ellipsoid(0.15f, 0.13f, 0.15f, 4, 7, L.head); translate(0, -0.13f, -0.06f); box(0.24f, 0.16f, 0.14f, L.head);
                    translate(0, 0.16f, 0.2f); box(0.2f, 0.05f, 0.04f, {0.1f, 0.12f, 0.12f}); break;
                case FactionId::Pact:      // a rounded helmet with a dark visor
                    translate(0, 0.04f, 0); ellipsoid(0.16f, 0.12f, 0.17f, 4, 8, L.head);
                    translate(0, -0.06f, 0.1f); box(0.22f, 0.07f, 0.06f, {0.06f, 0.08f, 0.1f}); break;
                case FactionId::Sankofa:   // a bright headwrap
                    translate(0, 0.06f, 0); ellipsoid(0.15f, 0.09f, 0.15f, 3, 7, L.head); break;
                case FactionId::GranColombia:   // a boonie hat
                    translate(0, 0.08f, 0); frustum(0.25f, 0.24f, 0.02f, 10, L.head); translate(0, 0.05f, 0); frustum(0.13f, 0.12f, 0.1f, 8, L.head); break;
                default: translate(0, 0.05f, 0); ellipsoid(0.15f, 0.1f, 0.15f, 3, 7, L.head); break;
            }
            pop();
        }
    }
    // arms and weapon
    bool shoulder = role == 1;
    for (int side = -1; side <= 1; side += 2) {
        V3 sh = toWorld({side * 0.26f * b, 0.55f * b, 0});
        V3 hand = toWorld({side * (shoulder ? 0.2f : 0.08f) * b, (shoulder ? 0.55f : 0.32f) * b, 0.36f * b});
        rod(sh, hand, 0.07f * b, 0.06f * b, 5, f == (int)FactionId::Tianxia ? L.uni : L.uni);
    }
    if (!shoulder) { push(); translate(0.05f * b, 0.35f * b, 0.05f); rotX(-0.15f); rifle(0.85f); pop(); }
    else {
        push(); translate(0.24f * b, 0.72f * b, 0.1f);
        switch ((FactionId)f) {
            case FactionId::Tahaluf:   // the Saqr: a long launcher with fins at the back
                box(0.24f, 0.24f, 1.6f, {0.55f, 0.5f, 0.38f}); translate(0, 0, 0.82f); frustum(0.12f, 0.06f, 0.1f, 6, {0.2f, 0.2f, 0.2f});
                translate(0, 0.0f, -1.6f); box(0.5f, 0.04f, 0.2f, {0.4f, 0.36f, 0.28f}); box(0.04f, 0.5f, 0.2f, {0.4f, 0.36f, 0.28f}); break;
            case FactionId::Sankofa:   // an RPG with a fat incendiary warhead
                box(0.1f, 0.1f, 1.1f, {0.25f, 0.24f, 0.2f}); translate(0, 0, 0.7f); rotX(1.5708f);
                frustum(0.07f, 0.14f, 0.18f, 7, {0.6f, 0.15f, 0.08f}); translate(0, 0.17f, 0); frustum(0.14f, 0.02f, 0.2f, 7, {0.6f, 0.15f, 0.08f}); break;
            case FactionId::Empire:    // a twin missile pod on the shoulder
                translate(0.05f, 0.05f, -0.1f); box(0.3f, 0.22f, 0.6f, L.gear); setEmissive(true); translate(0, 0, 0.301f); box(0.2f, 0.1f, 0.01f, {1, 0.4f, 0.2f}); setEmissive(false); break;
            default:                   // an ATGM tube with a sight box
                box(0.16f, 0.16f, 1.25f, {0.25f, 0.28f, 0.22f}); translate(-0.13f, 0.02f, 0.15f); box(0.1f, 0.14f, 0.22f, {0.12f, 0.12f, 0.12f}); break;
        }
        pop();
    }
    pop();
    (void)time;
}

// the Pact squad's recon drone: four rotors over the squad
void drone(float time, Col c) {
    push(); translate(0, 9 + std::sin(time * 1.3f) * 0.6f, 0); rotY(time * 0.4f);
    box(0.5f, 0.15f, 0.5f, c);
    for (int i = 0; i < 4; i++) {
        push(); rotY(0.785f + i * 1.5708f); translate(0, 0, 0.45f); box(0.06f, 0.06f, 0.5f, c); translate(0, 0.1f, 0.25f);
        setAlpha(0.5f); frustum(0.25f, 0.25f, 0.01f, 10, {0.2f, 0.2f, 0.2f}); setAlpha(1); pop();
    }
    setEmissive(true); translate(0, -0.1f, 0.26f); box(0.08f, 0.08f, 0.02f, {0.3f, 1.0f, 0.4f}); setEmissive(false);
    pop();
}
}

void drawUnit(const Unit& u, float time) {
    const Faction& f = faction(u.faction);
    Col pri = u.hitFlash > 0 ? Col{1, 0.6f, 0.4f} : colOf(f.primary), dark = colOf(f.secondary), acc = colOf(f.accent);
    reset(); translate(u.pos.x, u.pos.y, u.pos.z);
    switch (u.kind) {
        case UnitKind::Tank: {   // an older main battle tank: hull, tracks, a turret with a long gun
            rotY(u.yaw);
            Col hull = mixc(pri, {0.35f, 0.36f, 0.3f}, 0.45f);
            for (int s = -1; s <= 1; s += 2) { push(); translate(s * 1.55f, 0.6f, 0); box(0.9f, 1.2f, 7.2f, {0.12f, 0.12f, 0.12f}); pop(); }
            push(); translate(0, 1.25f, 0); box(3.0f, 0.9f, 6.8f, hull); pop();
            push(); translate(0, 1.25f, 3.5f); rotX(0.5f); box(3.0f, 0.2f, 0.9f, hull); pop();
            rotY(u.turret - u.yaw);
            push(); translate(0, 2.05f, -0.3f); frustum(1.5f, 1.15f, 0.8f, 8, mixc(hull, {1, 1, 1}, 0.06f)); pop();
            push(); translate(0, 2.1f, 2.9f); limb(toWorld({0, 0, -2.0f}), toWorld({0, 0, 2.6f}), 0.14f, 0.12f, dark); pop();
            push(); translate(0.6f, 2.6f, -0.6f); box(0.25f, 0.4f, 0.25f, acc); pop();
            break; }
        case UnitKind::Infantry: {
            int men = u.men();
            Look L = lookOf(u.faction, pri, dark);
            if (u.hitFlash > 0) L.uni = mixc(L.uni, {1, 0.6f, 0.4f}, 0.6f);
            bool moving = len3(u.vel) > 0.1f;
            float walk = moving ? time * 9 : 0;
            for (int k = 0; k < men; k++) {
                // a loose wedge behind the squad leader
                static const float FX[6] = {0, -1.6f, 1.6f, -3.0f, 3.0f, 0}, FZ[6] = {0, -1.6f, -1.6f, -3.2f, -3.2f, -3.6f};
                bool gunner = u.atgm && k == 0;
                push(); rotY(u.yaw); translate(FX[k] * 1.2f, 0, FZ[k] * 1.2f + (gunner ? 1.5f : 0));
                rotY(std::sin(k * 1.9f) * 0.3f);
                soldier(u.faction, L, gunner ? 1 : 0, walk + k * 1.3f, time, k);
                pop();
            }
            if (u.faction == (int)FactionId::Pact && men > 0) drone(time + u.pos.x, {0.3f, 0.34f, 0.4f});
            break; }
        case UnitKind::Heli: {   // a stealth helicopter: faceted, dark, with stub wings of missiles
            rotY(u.yaw);
            float bank = std::clamp(u.vel.x * std::cos(u.yaw) - u.vel.z * std::sin(u.yaw), -20.0f, 20.0f) * 0.01f;
            rotZ(bank);
            Col body = mixc(pri, {0.16f, 0.17f, 0.19f}, 0.7f);
            push(); rotY(0.785f); ellipsoid(1.4f, 1.3f, 1.4f, 2, 4, body); pop();
            push(); translate(0, 0, 1.2f); box(1.8f, 1.6f, 3.4f, body); translate(0, 0.25f, 1.9f); box(1.0f, 0.7f, 1.2f, {0.1f, 0.12f, 0.14f}); pop();
            push(); translate(0, 0.3f, -4.2f); box(0.6f, 0.6f, 5.0f, body); translate(0, 0.9f, -2.3f); rotZ(0.4f); box(0.15f, 1.6f, 1.2f, body); pop();
            push(); translate(0, -0.3f, 0.4f); box(5.0f, 0.2f, 0.9f, body); pop();
            for (int s = -1; s <= 1; s += 2) { push(); translate(s * 2.2f, -0.6f, 0.4f); limb(toWorld({0, 0, -0.8f}), toWorld({0, 0, 0.9f}), 0.18f, 0.18f, dark); pop(); }
            push(); translate(0, 1.4f, 0.3f); box(0.35f, 0.6f, 0.35f, body); translate(0, 0.35f, 0); rotY(time * 22);
            for (int k = 0; k < 2; k++) { box(11, 0.07f, 0.45f, {0.12f, 0.12f, 0.12f}); rotY(1.5708f); }
            pop();
            break; }
        case UnitKind::Jet: {    // a stealth fighter: a faceted delta with canted twin tails
            rotY(u.yaw);
            Col body = mixc(pri, {0.22f, 0.23f, 0.26f}, 0.7f);
            prismY({0, 6.5f, 6.0f, -3.5f, 2.0f, -4.5f, -2.0f, -4.5f, -6.0f, -3.5f}, 0.35f, body);
            push(); translate(0, 0.45f, 1.0f); box(1.8f, 0.7f, 8.0f, body); translate(0, 0.45f, 2.0f); box(0.8f, 0.4f, 1.6f, {0.6f, 0.45f, 0.15f}); pop();
            for (int s = -1; s <= 1; s += 2) { push(); translate(s * 1.3f, 1.2f, -3.3f); rotZ(-0.45f * s); box(0.12f, 1.8f, 1.6f, body); pop(); }
            setEmissive(true); push(); translate(0, 0.4f, -3.2f); box(1.2f, 0.4f, 0.3f, {1, 0.55f, 0.2f}); pop(); setEmissive(false);
            break; }
    }
}

void drawBomber(const Aircraft& a) {
    reset(); translate(a.pos.x, a.pos.y, a.pos.z); rotY(std::atan2(a.vel.x, a.vel.z));
    Col body = {0.45f, 0.48f, 0.52f};
    box(1.6f, 1.2f, 9, body);
    prismY({-7, -2.5f, 7, -2.5f, 0, 3.5f}, 0.3f, mulc(body, 0.9f));
    push(); translate(0, 1.4f, -3.2f); box(0.2f, 2.4f, 2, body); pop();
    setEmissive(true); push(); translate(0, 0, -4.7f); box(1, 0.8f, 0.4f, {1, 0.6f, 0.2f}); pop(); setEmissive(false);
}
