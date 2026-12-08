#include "uisound.hpp"
#include <cmath>
#include <vector>
#include "raylib.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "settings.hpp"

namespace uisound {
namespace {
const int RATE = 44100;
const float TAU = 6.2831853f;
bool ok = false;
Sound sHover{}, sClick{}, sConfirm{};
ImGuiID lastHover = 0;

// a sound from a function of time (seconds) -> sample -1..1
template <class F> Sound make(float seconds, F f) {
    int n = (int)(seconds * RATE);
    std::vector<short> pcm(n);
    for (int i = 0; i < n; i++) pcm[i] = (short)(std::fmax(-1.0f, std::fmin(1.0f, f(i / (float)RATE))) * 32000);
    Wave w{(unsigned)n, RATE, 16, 1, pcm.data()};
    return LoadSoundFromWave(w);
}
float env(float t, float attack, float decay) { return t < attack ? t / attack : std::exp(-(t - attack) / decay); }
}

void init() {
    InitAudioDevice();
    ok = IsAudioDeviceReady();
    if (!ok) return;
    // hover: a short glassy blip, 2.6 kHz with a touch of its octave
    sHover = make(0.045f, [](float t) {
        float ph = TAU * (2500 * t + 4000 * t * t);
        return 0.16f * env(t, 0.002f, 0.010f) * (std::sin(ph) + 0.25f * std::sin(2 * ph));
    });
    // click: two quick rising tones, the second ring-modulated so it sounds electronic
    sClick = make(0.13f, [](float t) {
        float a = 0, b = 0;
        if (t < 0.05f) { float ph = TAU * (900 * t + 9000 * t * t); a = env(t, 0.002f, 0.018f) * (std::sin(ph) + 0.3f * std::sin(3 * ph)); }
        if (t > 0.045f) { float u = t - 0.045f, ph = TAU * (1700 * u + 6000 * u * u); b = env(u, 0.003f, 0.028f) * std::sin(ph) * (0.6f + 0.4f * std::sin(TAU * 70 * u)); }
        return 0.28f * a + 0.22f * b;
    });
    // confirm: a low sweep up under a bright chord, longer
    sConfirm = make(0.42f, [](float t) {
        float lo = std::sin(TAU * (180 * t + 260 * t * t)) * env(t, 0.01f, 0.16f);
        float e = env(t - 0.06f > 0 ? t - 0.06f : 0, 0.004f, 0.12f) * (t > 0.06f ? 1.0f : 0.0f);
        float hi = (std::sin(TAU * 1320 * t) + 0.7f * std::sin(TAU * 1760 * t) + 0.5f * std::sin(TAU * 2640 * t)) * e;
        return 0.30f * lo + 0.10f * hi;
    });
}

void frame() {
    if (!ok) return;
    float v = CFG.volMaster * CFG.volUi;
    SetSoundVolume(sHover, v); SetSoundVolume(sClick, v); SetSoundVolume(sConfirm, v);
    ImGuiContext& g = *ImGui::GetCurrentContext();
    ImGuiID h = g.HoveredId;
    // a new widget under the mouse (only ones you can press: not text, not the empty panel)
    static double lastBlip = 0;   // (sweeping down a long list: not a blip for every row)
    if (h != 0 && h != lastHover && !ImGui::IsMouseDown(0) && GetTime() - lastBlip > 0.05) { PlaySound(sHover); lastBlip = GetTime(); }
    lastHover = h;
    if (ImGui::IsMouseClicked(0) && h != 0) PlaySound(sClick);
}

void confirm() { if (ok) PlaySound(sConfirm); }

void shutdown() {
    if (!ok) return;
    UnloadSound(sHover); UnloadSound(sClick); UnloadSound(sConfirm);
    CloseAudioDevice();
    ok = false;
}
}
