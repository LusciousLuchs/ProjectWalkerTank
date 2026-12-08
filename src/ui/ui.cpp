#include "ui.hpp"
#include <cmath>
#include <string>
#include <algorithm>
#include "imgui.h"
#include "imgui_internal.h"
#include "raylib.h"
#include "game.hpp"
#include "paths.hpp"
#include "updater.hpp"
#include "version.hpp"
#include "settings.hpp"
#include "render.hpp"
#include "rlImGui.h"
#include "hulledit.hpp"
#include "uisound.hpp"

static ImU32 col32(Col c, float a = 1) { return IM_COL32((int)(c.r * 255), (int)(c.g * 255), (int)(c.b * 255), (int)(a * 255)); }
static ImVec4 vec4(const float* c, float a = 1) { return ImVec4(c[0], c[1], c[2], a); }
// the look: dark glass panels with a cyan edge (chrome, titles) and gold for what matters (names, rewards, warnings)
static const ImVec4 AMBER = ImVec4(1.00f, 0.78f, 0.30f, 1);
static const ImVec4 CYAN = ImVec4(0.38f, 0.86f, 1.00f, 1);
static const ImVec4 TRAIT = ImVec4(0.55f, 0.90f, 0.98f, 1);
static const char* SIZE_TAG[3] = {"S", "M", "L"};
static ImU32 cyan(float a) { return ImGui::GetColorU32(ImVec4(CYAN.x, CYAN.y, CYAN.z, a)); }

// Fonts (embedded, SIL Open Font License, licenses/): Exo 2 for text, Orbitron for titles. ImGui 1.92 draws each size
// sharp, so text is scaled with style.FontScaleMain (main.cpp), never stretched from a small bitmap.
#include "fonts.inc"
#ifdef WALKER_BGFX
extern "C" const char* rlBgfxRendererName(void);   // (src/gfx2: the graphics engine in use)
#endif
static ImFont *fBody = nullptr, *fBold = nullptr, *fTitle = nullptr;
static const float BODY = 17;
static ImFont* addFont(const unsigned char* data, int n) {
    ImFontConfig cfg; cfg.FontDataOwnedByAtlas = false; cfg.OversampleH = 2;
    return ImGui::GetIO().Fonts->AddFontFromMemoryTTF((void*)data, n, BODY, &cfg);
}
void uiSetup() {
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->Clear();
    fBody = addFont(FONT_EXO2_MEDIUM, sizeof FONT_EXO2_MEDIUM);
    fBold = addFont(FONT_EXO2_SEMIBOLD, sizeof FONT_EXO2_SEMIBOLD);
    fTitle = addFont(FONT_ORBITRON, sizeof FONT_ORBITRON);
    io.FontDefault = fBody;
    ImGuiStyle& s = ImGui::GetStyle();
    ImGui::StyleColorsDark();
    s.FontSizeBase = BODY;
    s.WindowRounding = 0; s.FrameRounding = 1; s.GrabRounding = 1; s.ChildRounding = 0; s.TabRounding = 0; s.PopupRounding = 0;
    s.ScrollbarRounding = 0; s.ScrollbarSize = 10;
    s.WindowBorderSize = 1; s.FrameBorderSize = 1; s.ChildBorderSize = 1; s.TabBorderSize = 0;
    s.ItemSpacing = ImVec2(8, 6); s.WindowPadding = ImVec2(14, 12); s.FramePadding = ImVec2(8, 4);
    s.WindowTitleAlign = ImVec2(0.0f, 0.5f); s.SeparatorTextBorderSize = 1;
    ImVec4* c = s.Colors;
    c[ImGuiCol_Text] = ImVec4(0.88f, 0.94f, 0.97f, 1);
    c[ImGuiCol_TextDisabled] = ImVec4(0.50f, 0.62f, 0.70f, 1);
    c[ImGuiCol_WindowBg] = ImVec4(0.025f, 0.05f, 0.075f, 0.88f);
    c[ImGuiCol_ChildBg] = ImVec4(0.04f, 0.08f, 0.11f, 0.85f);
    c[ImGuiCol_PopupBg] = ImVec4(0.03f, 0.06f, 0.09f, 0.97f);
    c[ImGuiCol_Border] = ImVec4(0.30f, 0.72f, 0.92f, 0.38f);
    c[ImGuiCol_Separator] = ImVec4(0.30f, 0.72f, 0.92f, 0.30f);
    c[ImGuiCol_FrameBg] = ImVec4(0.05f, 0.11f, 0.15f, 1);
    c[ImGuiCol_FrameBgHovered] = ImVec4(0.08f, 0.20f, 0.27f, 1);
    c[ImGuiCol_FrameBgActive] = ImVec4(0.10f, 0.28f, 0.36f, 1);
    c[ImGuiCol_Button] = ImVec4(0.06f, 0.15f, 0.20f, 1);
    c[ImGuiCol_ButtonHovered] = ImVec4(0.10f, 0.33f, 0.43f, 1);
    c[ImGuiCol_ButtonActive] = ImVec4(0.18f, 0.58f, 0.74f, 1);
    c[ImGuiCol_Header] = ImVec4(0.09f, 0.26f, 0.34f, 1);
    c[ImGuiCol_HeaderHovered] = ImVec4(0.12f, 0.36f, 0.47f, 1);
    c[ImGuiCol_HeaderActive] = ImVec4(0.18f, 0.52f, 0.66f, 1);
    c[ImGuiCol_Tab] = ImVec4(0.04f, 0.10f, 0.14f, 1);
    c[ImGuiCol_TabHovered] = ImVec4(0.12f, 0.36f, 0.47f, 1);
    c[ImGuiCol_TabSelected] = ImVec4(0.10f, 0.30f, 0.40f, 1);
    c[ImGuiCol_TabSelectedOverline] = CYAN;
    c[ImGuiCol_CheckMark] = CYAN;
    c[ImGuiCol_SliderGrab] = CYAN;
    c[ImGuiCol_SliderGrabActive] = ImVec4(0.75f, 0.95f, 1, 1);
    c[ImGuiCol_TitleBg] = ImVec4(0.03f, 0.07f, 0.10f, 0.95f);
    c[ImGuiCol_TitleBgActive] = ImVec4(0.05f, 0.14f, 0.19f, 0.95f);
    c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0.2f);
    c[ImGuiCol_ScrollbarGrab] = ImVec4(0.20f, 0.45f, 0.56f, 0.8f);
    c[ImGuiCol_PlotHistogram] = CYAN;
}

// a panel whose title bar is in the title font
static bool beginPanel(const char* name, bool* open, ImGuiWindowFlags f) {
    ImGui::PushFont(fTitle, 14); bool r = ImGui::Begin(name, open, f); ImGui::PopFont(); return r;
}
// text in a font and size of its own (titles)
static void fontText(ImFont* f, float size, ImVec4 col, const char* t, float centreIn = 0) {
    ImGui::PushFont(f, size);
    if (centreIn > 0) ImGui::SetCursorPosX((centreIn - ImGui::CalcTextSize(t).x) * 0.5f);
    ImGui::PushStyleColor(ImGuiCol_Text, col); ImGui::TextUnformatted(t); ImGui::PopStyleColor();
    ImGui::PopFont();
}
// every panel gets a lit top edge and corner brackets, drawn after the screen's windows (before ImGui renders)
static void decorateWindows() {
    for (ImGuiWindow* w : ImGui::GetCurrentContext()->Windows) {
        if (!w->Active || w->Hidden || (w->Flags & (ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_Tooltip | ImGuiWindowFlags_ChildWindow))) continue;
        if (w->Flags & ImGuiWindowFlags_Popup) continue;
        ImDrawList* dl = w->DrawList;
        ImVec2 a = w->Pos, b = ImVec2(w->Pos.x + w->Size.x, w->Pos.y + w->Size.y);
        dl->PushClipRect(a, b, false);
        float L = std::min(18.0f, w->Size.x * 0.2f);
        ImU32 hi = cyan(0.95f);
        dl->AddRectFilledMultiColor(a, ImVec2(b.x, a.y + 26), cyan(0.10f), cyan(0.10f), cyan(0), cyan(0));
        dl->AddLine(ImVec2(a.x, a.y + 0.5f), ImVec2(b.x, a.y + 0.5f), cyan(0.55f), 1);
        auto corner = [&](ImVec2 p, float sx, float sy) {
            dl->AddLine(p, ImVec2(p.x + sx * L, p.y), hi, 2); dl->AddLine(p, ImVec2(p.x, p.y + sy * L), hi, 2);
        };
        corner(ImVec2(a.x + 1, a.y + 1), 1, 1); corner(ImVec2(b.x - 1, a.y + 1), -1, 1);
        corner(ImVec2(a.x + 1, b.y - 1), 1, -1); corner(ImVec2(b.x - 1, b.y - 1), -1, -1);
        dl->PopClipRect();
    }
}

// ---------------------------------------------------------------- widgets
static void shadowText(ImDrawList* dl, ImVec2 at, ImU32 col, const char* t) {
    dl->AddText(ImVec2(at.x + 1, at.y + 1), IM_COL32(0, 0, 0, 170), t); dl->AddText(at, col, t);
}
// a HUD gauge: the label, then a segmented bar with a bright leading edge and the value over its right end
static void bar(const char* label, float frac, const char* text, ImVec4 col, float width = -1) {
    frac = std::clamp(frac, 0.0f, 1.0f);
    ImGui::TextUnformatted(label);
    ImGui::SameLine(96);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float h = ImGui::GetFontSize() + 2, w = width < 0 ? ImGui::GetContentRegionAvail().x : width;
    ImVec2 p = ImGui::GetCursorScreenPos();
    p.y += (ImGui::GetTextLineHeight() - h) * 0.5f;
    ImVec2 q(p.x + w, p.y + h);
    dl->AddRectFilled(p, q, IM_COL32(4, 12, 18, 200));
    float fx = p.x + 2 + (w - 4) * frac;
    ImU32 c = ImGui::GetColorU32(col), cd = ImGui::GetColorU32(ImVec4(col.x * 0.55f, col.y * 0.55f, col.z * 0.55f, 0.9f));
    for (float x = p.x + 2; x < fx; x += 6) dl->AddRectFilledMultiColor(ImVec2(x, p.y + 2), ImVec2(std::min(x + 4, fx), q.y - 2), c, c, cd, cd);
    if (frac > 0.01f) dl->AddRectFilled(ImVec2(fx - 1.5f, p.y + 1), ImVec2(fx, q.y - 1), IM_COL32(255, 255, 255, 150));
    dl->AddRect(p, q, ImGui::GetColorU32(ImVec4(col.x, col.y, col.z, 0.45f)));
    ImVec2 ts = ImGui::CalcTextSize(text);
    shadowText(dl, ImVec2(q.x - ts.x - 6, p.y + (h - ts.y) * 0.5f), IM_COL32(240, 248, 252, 255), text);
    ImGui::Dummy(ImVec2(w, ImGui::GetTextLineHeight()));
}
static bool bigButton(const char* label, float w = 220, float h = 44) { return ImGui::Button(label, ImVec2(w, h)); }
static void title(const char* t) {
    ImGui::Spacing();
    fontText(fTitle, 14, CYAN, t);
    ImVec2 p = ImGui::GetCursorScreenPos(); float w = ImGui::GetContentRegionAvail().x;
    ImGui::GetWindowDrawList()->AddRectFilledMultiColor(p, ImVec2(p.x + w, p.y + 1), cyan(0.7f), cyan(0), cyan(0), cyan(0.7f));
    ImGui::Dummy(ImVec2(0, 4));
}

// a point on the screen (pixels) in the interface's coordinates (the interface is drawn bigger on big screens)
static Vector2 toUi(Vector2 p) { float k = rlImGuiGetContentScale(); return {p.x / k, p.y / k}; }

static void positionPanel(float x, float y, float w, float h) {
    ImGui::SetNextWindowPos(ImVec2(x, y), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(w, h), ImGuiCond_Always);
}
static const ImGuiWindowFlags PANEL = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings;
static const ImGuiWindowFlags CLEAR = PANEL | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar;

// ---------------------------------------------------------------- menu
static const char* DISCORD_URL = "https://discord.gg/nHpYEKRjdn";   // OAB Foundry's community server (a permanent invite)
static bool showSettings = false;
static void settingsWindow();
static void drawMenu() {
    if (showSettings) { settingsWindow(); return; }
    float W = ImGui::GetIO().DisplaySize.x, H = ImGui::GetIO().DisplaySize.y;
    const float PW = 620, PH = 560;
    positionPanel(W * 0.5f - PW * 0.5f, H * 0.5f - PH * 0.5f, PW, PH);
    ImGui::Begin("##menu", nullptr, CLEAR);
    {   // the name with a soft glow behind it (shrunk to fit, never clipped)
        const char* nm = "PROJECT WALKER";
        ImGui::PushFont(fTitle, 50);
        ImVec2 sz = ImGui::CalcTextSize(nm);
        if (sz.x > PW - 20) { ImGui::PopFont(); ImGui::PushFont(fTitle, 50 * (PW - 20) / sz.x); sz = ImGui::CalcTextSize(nm); }
        ImVec2 wp = ImGui::GetWindowPos();
        ImVec2 at(wp.x + (PW - sz.x) * 0.5f, ImGui::GetCursorScreenPos().y);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        for (int i = 0; i < 8; i++) { float a = i * 0.785f; dl->AddText(ImVec2(at.x + std::cos(a) * 3, at.y + std::sin(a) * 3), cyan(0.08f), nm); }
        dl->AddText(at, ImGui::GetColorU32(ImVec4(0.85f, 0.97f, 1, 1)), nm);
        ImGui::Dummy(ImVec2(0, sz.y));
        ImGui::PopFont();
    }
    fontText(fBody, 20, ImVec4(0.62f, 0.78f, 0.86f, 1), "Design the machine. Pick your side. Take the field.", PW);
    ImGui::Dummy(ImVec2(0, 34));
    float bw = 280, bx = (PW - bw) * 0.5f;
    ImGui::SetCursorPosX(bx); if (bigButton("Campaign", bw, 48)) G.mode = Mode::CampPick;
    ImGui::SetCursorPosX(bx); if (bigButton("Sandbox", bw, 48)) G.enterHangar(G.sandboxFaction);
    ImGui::SetCursorPosX(bx); if (bigButton("Codex: the world", bw, 48)) G.mode = Mode::Codex;
    ImGui::SetCursorPosX(bx); if (bigButton("Settings", bw, 48)) showSettings = true;
    ImGui::SetCursorPosX(bx);
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.22f, 0.45f, 1));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.30f, 0.33f, 0.66f, 1));
    if (bigButton("Join the OAB Discord", bw, 48)) OpenURL(DISCORD_URL);
    ImGui::PopStyleColor(2);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("OAB Foundry's community server: news, feedback, bug reports\n%s", DISCORD_URL);
    ImGui::SetCursorPosX(bx); if (bigButton("Quit", bw, 48)) G.quit = true;
    ImGui::End();
    // the version, and what the updater is doing, in the bottom corner
    update::Status u = update::status();
    const char* note = u.state == update::State::Checking ? "checking for updates..."
                     : u.state == update::State::UpToDate ? "the newest version"
                     : u.state == update::State::Failed ? u.note.c_str() : "";
    ImGui::SetNextWindowPos(ImVec2(10, H - 10), ImGuiCond_Always, ImVec2(0, 1));
    ImGui::Begin("##version", nullptr, CLEAR | ImGuiWindowFlags_AlwaysAutoResize);
#ifdef WALKER_BGFX
    ImGui::TextDisabled("Project Walker %s  -  %s%s%s", version::text(), rlBgfxRendererName(), *note ? "  -  " : "", note);
#else
    ImGui::TextDisabled("Project Walker %s%s%s", version::text(), *note ? "  -  " : "", note);
#endif
    bool busy = u.state == update::State::Checking || u.state == update::State::Downloading || u.state == update::State::Installing || u.state == update::State::Installed;
    if (!busy && ImGui::SmallButton("Check for updates")) update::checkNow();
    ImGui::End();
}

// Updates aren't optional (as in PolyGun): while a newer version is being checked for or fetched, the main menu waits
// behind this screen, and once it's installed the game restarts into it. Offline (or the check fails, or takes more
// than 8 seconds), you play the version you have.
static bool forcedUpdateScreen() {
    update::Status u = update::status();
    static double since = -1;
    if (u.state == update::State::Checking && since < 0) since = GetTime();
    bool checking = u.state == update::State::Checking && GetTime() - since < 8;
    bool fetching = u.state == update::State::Downloading || u.state == update::State::Installing || u.state == update::State::Installed;
    if (!checking && !fetching) return false;
    static bool restartFailed = false;
    if (u.state == update::State::Installed) {   // restart into the new version (once)
        static bool asked = false;
        if (!asked) { asked = true; if (update::restart()) G.quit = true; else restartFailed = true; }
    }
    float W = ImGui::GetIO().DisplaySize.x, H = ImGui::GetIO().DisplaySize.y;
    ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), IM_COL32(12, 14, 18, 245));
    ImGui::SetNextWindowPos(ImVec2(W / 2, H / 2), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(460, 0));
    ImGui::Begin("##forcedupdate", nullptr, PANEL | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize);
    fontText(fTitle, 20, CYAN, checking ? "Checking for updates" : "Updating Project Walker");
    if (checking) ImGui::TextDisabled("One moment...");
    else if (u.state == update::State::Downloading) ImGui::Text("Downloading %s...", u.latest.c_str());
    else if (u.state == update::State::Installing) ImGui::Text("Installing %s...", u.latest.c_str());
    else if (!restartFailed) ImGui::Text("%s is installed. Restarting...", u.latest.c_str());
    else {   // (it couldn't start the new version itself: the player does)
        ImGui::TextWrapped("%s is installed. Close the game and start it again to play it.", u.latest.c_str());
        if (ImGui::Button("Quit", ImVec2(-1, 0))) G.quit = true;
    }
    float t = (float)GetTime(), bw = ImGui::GetContentRegionAvail().x;   // a bar sliding back and forth
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, ImVec2(p.x + bw, p.y + 4), IM_COL32(255, 255, 255, 25));
    float f = 0.5f + 0.5f * std::sin(t * 2.5f), seg = bw * 0.25f;
    dl->AddRectFilled(ImVec2(p.x + f * (bw - seg), p.y), ImVec2(p.x + f * (bw - seg) + seg, p.y + 4), ImGui::GetColorU32(AMBER));
    ImGui::Dummy(ImVec2(bw, 10));
    ImGui::TextDisabled("Your saved designs aren't touched.");
    ImGui::End();
    return true;
}

// ---------------------------------------------------------------- pick a side
// the weapons only this faction builds
static std::string ownEquipment(int f) {
    std::string out;
    for (auto& w : weaponList()) {
        if (w.access == ALL_FACTIONS || !factionBuilds(w, (FactionId)f)) continue;
        int n = 0; for (int i = 0; i < FACTION_COUNT; i++) if (w.access >> i & 1) n++;
        if (n != 1) continue;
        if (!out.empty()) out += ", ";
        out += w.name;
    }
    return out;
}
static void colourStrip(const Faction& f, float w) {
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::GetWindowDrawList()->AddRectFilled(p, ImVec2(p.x + w, p.y + 8), ImGui::GetColorU32(vec4(f.primary)));
    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p.x, p.y + 8), ImVec2(p.x + w, p.y + 14), ImGui::GetColorU32(vec4(f.accent)));
    ImGui::Dummy(ImVec2(0, 18));
}
static void factionCard(const Faction& f, bool campaign) {
    ImGui::PushStyleColor(ImGuiCol_Text, AMBER); ImGui::TextWrapped("%s", f.name); ImGui::PopStyleColor();
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("%s", f.region); ImGui::TextWrapped("\"%s\"", f.tagline);
    ImGui::PopStyleColor();
    ImGui::Spacing();
    ImGui::PushStyleColor(ImGuiCol_Text, TRAIT); ImGui::TextWrapped("%s", f.traitName); ImGui::PopStyleColor();
    ImGui::TextWrapped("%s", f.traitDesc);
    std::string own = ownEquipment((int)f.id);
    if (!own.empty()) { ImGui::Spacing(); ImGui::TextDisabled("Only they build:"); ImGui::TextWrapped("%s", own.c_str()); }
    if (campaign) {
        ImGui::Spacing(); ImGui::TextDisabled("Fronts:");
        for (int t = 0; t < 4; t++) ImGui::Text("  %d  %s", t + 1, f.theaters[t]);
    } else {
        ImGui::Spacing();
        ImGui::TextWrapped("%s", f.lore);
    }
}
// ---------------------------------------------------------------- campaign: pick a side
static void drawCampPick() {
    float W = ImGui::GetIO().DisplaySize.x, H = ImGui::GetIO().DisplaySize.y;
    positionPanel(10, 10, W - 20, H - 20);
    beginPanel("Campaign: choose your side", nullptr, PANEL);
    ImGui::TextDisabled("Six powers, no allies. You start with a biped and the basic kit; win operations to earn research points, "
                        "research new frames and weapons, and the enemy keeps pace.");
    float cw = (W - 20 - 24 - (FACTION_COUNT - 1) * 8) / FACTION_COUNT;
    static int confirm = -1;
    for (int i = 0; i < FACTION_COUNT; i++) {
        const Faction& f = faction(i);
        ImGui::BeginChild(i + 1, ImVec2(cw, H - 120), true);
        colourStrip(f, cw - 16);
        factionCard(f, true);
        Campaign c; bool saved = G.campaignSaved(i, &c);
        float y = ImGui::GetWindowHeight() - (saved ? 100 : 52);
        ImGui::SetCursorPosY(std::max(ImGui::GetCursorPosY() + 8, y));
        ImGui::PushID(i);
        if (saved) {
            int won = 0; for (int w : c.wins) if (w > 0) won++;
            char lab[64]; snprintf(lab, sizeof lab, "Continue  (%d of 12 won)", won);
            if (ImGui::Button(lab, ImVec2(-1, 40))) G.startCampaign(i, false);
            if (confirm == i) {
                if (ImGui::Button("Yes, start over", ImVec2(-80, 32))) { confirm = -1; G.startCampaign(i, true); }
                ImGui::SameLine(); if (ImGui::Button("No", ImVec2(-1, 32))) confirm = -1;
            } else if (ImGui::Button("Start over", ImVec2(-1, 32))) confirm = i;
        } else if (ImGui::Button("Begin the campaign", ImVec2(-1, 40))) G.startCampaign(i, true);
        ImGui::PopID();
        ImGui::EndChild();
        if (i < FACTION_COUNT - 1) ImGui::SameLine();
    }
    if (ImGui::Button("Back")) { confirm = -1; G.mode = Mode::Menu; }
    ImGui::End();
}

static void weaponTooltip(const WeaponDef& w) {
    ImGui::BeginTooltip(); ImGui::PushTextWrapPos(340);
    ImGui::TextColored(AMBER, "%s", w.name); ImGui::SameLine(); ImGui::TextDisabled("%s, tier %d", w.category, w.tier);
    ImGui::TextWrapped("%s", w.desc);
    ImGui::Text("Damage %.0f%s   Cycle %.1fs   Range %.0fm", w.damage, w.count > 1 ? (" x" + std::to_string(w.count)).c_str() : "", w.cooldown, w.range);
    ImGui::Text("Heat %.0f   %.1f t   [%s slot]%s", w.heat, w.mass, SIZE_TAG[w.size], w.fire > 0 ? "   Sets fires" : "");
    if (w.seeker > 0) ImGui::TextColored(TRAIT, "Its own radar finds stealth aircraft within %.0f m", w.seeker);
    ImGui::PopTextWrapPos(); ImGui::EndTooltip();
}

// ---------------------------------------------------------------- campaign hub: operations and research
static void hubOperations(float panelH) {
    Campaign& c = G.camp;
    auto ops = operations((FactionId)c.faction);
    ImGui::BeginChild("oplist", ImVec2(250, panelH - 60), true);
    for (int i = 0; i < (int)ops.size(); i++) {
        if (i % 3 == 0) { if (i) ImGui::Spacing(); ImGui::TextColored(AMBER, "%d  %s", ops[i].tier, ops[i].theater.c_str()); }
        int st = c.opState(i);
        ImGui::PushID(i);
        char lab[96]; snprintf(lab, sizeof lab, "%s %s", st == 2 ? "[won]" : st == 1 ? "  >  " : "  -  ", ops[i].name.c_str() + 10);
        if (st == 0) ImGui::BeginDisabled();
        if (ImGui::Selectable(lab, G.op == i)) G.op = i;
        if (st == 0) ImGui::EndDisabled();
        ImGui::PopID();
    }
    ImGui::EndChild();
    ImGui::SameLine();
    ImGui::BeginChild("brief", ImVec2(0, panelH - 60), true);
    const Operation& o = ops[std::clamp(G.op, 0, (int)ops.size() - 1)];
    fontText(fBold, 23, AMBER, o.name.c_str());
    ImGui::TextDisabled("%s  -  front %d  -  %s", o.theater.c_str(), o.tier, objectiveName(o.objective));
    ImGui::Separator();
    ImGui::TextWrapped("%s", o.brief.c_str());
    ImGui::Spacing();
    auto enemyLine = [&](int f, int n) {
        ImGui::Bullet(); ImGui::TextColored(vec4(faction(f).accent), "%s", faction(f).name);
        ImGui::SameLine(); ImGui::TextDisabled("%d walker%s  -  %s", n, n == 1 ? "" : "s", faction(f).traitName);
    };
    enemyLine(o.enemy, o.count);
    if (o.enemy2 >= 0) enemyLine(o.enemy2, o.count2);
    if (o.tanks || o.infantry || o.helis || o.jets) {
        std::string sup;
        auto add = [&](int n, const char* one, const char* many) { if (!n) return; if (!sup.empty()) sup += ", "; sup += std::to_string(n) + " " + (n == 1 ? one : many); };
        add(o.tanks, "tank", "tanks"); add(o.infantry, "infantry squad", "infantry squads");
        add(o.helis, "stealth helicopter", "stealth helicopters"); add(o.jets, "stealth fighter", "stealth fighters");
        ImGui::Bullet(); ImGui::TextWrapped("Support: %s", sup.c_str());
    }
    static const char* DIFF[3] = {"Recruit", "Veteran", "Elite"};
    ImGui::TextWrapped("Enemy pilots: %s.   Enemy technology: tier %d (it keeps pace with yours).", DIFF[o.difficulty], c.tier());
    int st = c.opState(G.op);
    ImGui::Text("Reward: %d research points%s", st == 2 ? std::max(1, o.reward / 3) : o.reward, st == 2 ? " (replay)" : "");
    ImGui::Spacing(); ImGui::Separator();
    auto locked = lockedParts(G.design, c.unlocks());
    MechStats ms = computeStats(G.design);
    ImGui::Text("Your walker: %s", G.design.name.c_str());
    ImGui::TextDisabled("%s, %d weapons, %.0f t", chassisOf(G.design).name.c_str(), ms.weapons, ms.mass);
    if (!locked.empty()) {
        std::string l; for (auto& x : locked) l += (l.empty() ? "" : ", ") + x;
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.45f, 0.35f, 1));
        ImGui::TextWrapped("Not researched yet: %s. Change them in the workshop.", l.c_str());
        ImGui::PopStyleColor();
    }
    if (ms.weapons == 0) ImGui::TextColored(ImVec4(0.95f, 0.45f, 0.35f, 1), "It has no weapons.");
    if (o.helis || o.jets) {
        bool aa = false; for (auto& m : G.design.mounts) { const WeaponDef* w = findWeapon(m.weapon); if (w && isAntiAir(w->kind)) aa = true; }
        if (!aa) ImGui::TextColored(AMBER, "It carries no anti-air, and there will be aircraft.");
    }
    ImGui::Spacing();
    if (ImGui::Button("Workshop", ImVec2(180, 40))) { G.mode = Mode::Hangar; G.hVis = MechVis(); G.firstFrame = true; }
    ImGui::SameLine();
    bool can = st > 0 && locked.empty() && ms.weapons > 0;
    if (!can) ImGui::BeginDisabled();
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.55f, 0.20f, 0.12f, 1));
    if (ImGui::Button("DEPLOY", ImVec2(-1, 40))) { uisound::confirm(); G.startOperation(G.op); }
    ImGui::PopStyleColor();
    if (!can) ImGui::EndDisabled();
    ImGui::EndChild();
}

static void hubResearch(float panelH) {
    Campaign& c = G.camp;
    auto tree = researchTree((FactionId)c.faction);
    ImGui::TextWrapped("Research costs points earned in operations. Research %d items of a tier to open the next. "
                       "The enemy's technology rises with your highest open tier.", TIER_GATE);
    float cw = (ImGui::GetContentRegionAvail().x - 3 * 8) / TIERS;
    for (int t = 1; t <= TIERS; t++) {
        ImGui::BeginChild(t, ImVec2(cw, panelH - 100), true);
        bool open = c.tierOpen(t);
        ImGui::TextColored(open ? AMBER : ImVec4(0.5f, 0.5f, 0.5f, 1), "Tier %d", t);
        ImGui::SameLine(); ImGui::TextDisabled(open ? "%d researched" : "locked", c.researchedIn(t));
        ImGui::Separator();
        static const char* KIND[3] = {"Frames", "Weapons", "Shields"};
        for (int k = 0; k < 3; k++) {
            bool header = false;
            for (auto& it : tree) {
                if (it.tier != t || (int)it.kind != k) continue;
                if (!header) { ImGui::Spacing(); ImGui::TextDisabled("%s", KIND[k]); header = true; }
                ImGui::PushID(it.id.c_str());
                std::string why = c.blocker(it);
                bool done = why == "Researched";
                if (done) ImGui::TextColored(ImVec4(0.55f, 0.85f, 0.55f, 1), "  %s", it.name.c_str());
                else {
                    char lab[96]; snprintf(lab, sizeof lab, "%s  (%d)", it.name.c_str(), it.cost);
                    bool ok = why.empty();
                    if (!ok) ImGui::BeginDisabled();
                    if (ImGui::Button(lab, ImVec2(-1, 0))) c.research(it.id), G.saveCampaign();
                    if (!ok) ImGui::EndDisabled();
                }
                if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
                    const WeaponDef* w = it.kind == ResearchKind::Weapon ? findWeapon(it.weapon) : nullptr;
                    if (w) weaponTooltip(*w);
                    else { ImGui::BeginTooltip(); ImGui::PushTextWrapPos(320); ImGui::TextWrapped("%s", it.desc.c_str()); ImGui::PopTextWrapPos(); ImGui::EndTooltip(); }
                    if (!done && !why.empty()) ImGui::SetTooltip("%s", why.c_str());
                }
                ImGui::PopID();
            }
        }
        ImGui::EndChild();
        if (t < TIERS) ImGui::SameLine();
    }
}

static void drawCampHub() {
    float W = ImGui::GetIO().DisplaySize.x, H = ImGui::GetIO().DisplaySize.y;
    Campaign& c = G.camp; const Faction& f = faction(c.faction);
    positionPanel(0, 0, W, 48);
    ImGui::Begin("##hubtop", nullptr, CLEAR);
    ImGui::SetCursorPos(ImVec2(12, 8));
    if (ImGui::Button("< Menu")) { G.leaveCampaign(); ImGui::End(); return; }
    ImGui::SameLine(); ImGui::TextColored(vec4(f.accent), "%s", f.name);
    ImGui::SameLine(); ImGui::TextDisabled("  |  ");
    ImGui::SameLine(); if (ImGui::RadioButton("Operations", G.hubTab == 0)) G.hubTab = 0;
    ImGui::SameLine(); if (ImGui::RadioButton("Research", G.hubTab == 1)) G.hubTab = 1;
    ImGui::SameLine(); if (ImGui::Button("Workshop")) { G.mode = Mode::Hangar; G.hVis = MechVis(); G.firstFrame = true; }
    ImGui::SameLine(W - 330);
    ImGui::TextColored(AMBER, "Research points  %d", c.rp);
    ImGui::SameLine(); ImGui::TextDisabled("   Tier %d", c.tier());
    ImGui::End();
    float pw = G.hubTab == 0 ? std::min(820.0f, W * 0.6f) : W - 20, ph = H - 62;
    positionPanel(10, 52, pw, ph);
    ImGui::Begin(G.hubTab == 0 ? "Operations" : "Research", nullptr, PANEL);
    if (G.hubTab == 0) hubOperations(ph); else hubResearch(ph);
    ImGui::End();
}

// ---------------------------------------------------------------- codex
static void drawCodex() {
    float W = ImGui::GetIO().DisplaySize.x, H = ImGui::GetIO().DisplaySize.y;
    positionPanel(10, 10, W - 20, H - 20);
    beginPanel("Codex", nullptr, PANEL);
    if (ImGui::Button("Back")) G.mode = Mode::Menu;
    ImGui::SameLine(); ImGui::TextDisabled("  The world, the machines and the guns.");
    if (ImGui::BeginTabBar("codex")) {
        if (ImGui::BeginTabItem("Powers")) {
            ImGui::TextWrapped("Several decades after the old order broke, six powers are vying for the world, and none of them has a friend. They fight with walkers because wheels and tracks cannot cross what is left of the roads.");
            for (int i = 0; i < FACTION_COUNT; i++) {
                const Faction& f = faction(i);
                if (ImGui::CollapsingHeader(f.name, ImGuiTreeNodeFlags_DefaultOpen)) {
                    ImGui::TextDisabled("%s", f.region);
                    ImGui::TextWrapped("%s", f.lore);
                    ImGui::TextColored(TRAIT, "%s:", f.traitName); ImGui::SameLine(); ImGui::TextWrapped("%s", f.traitDesc);
                    std::string own = ownEquipment(i);
                    if (!own.empty()) ImGui::TextDisabled("Only they build: %s", own.c_str());
                    // only what differs from the baseline
                    const TechProfile& t = f.tech;
                    std::string line;
                    auto add = [&](const char* n, float v) { if (std::fabs(v - 1) > 1e-3f) { char b[48]; snprintf(b, sizeof b, "%s x%.2f  ", n, v); line += b; } };
                    add("Armour", t.armor); add("Shields", t.shield); add("Cannons", t.cannon); add("Energy", t.energy); add("Missiles", t.missile);
                    add("Reactor", t.power); add("Speed", t.speed); add("Turning", t.turn); add("Cooling", t.cooling); add("Fire control", t.accuracy);
                    add("Range", t.range); add("Guidance", t.homing); add("Cost", t.cost);
                    if (t.regen > 0) line += "Field repairs  ";
                    if (t.deathBlast > 0) line += "Reactors explode  ";
                    if (t.orbital) line += "Orbital strike  ";
                    if (t.airSupport) line += "Air support  ";
                    if (!line.empty()) ImGui::Text("%s", line.c_str());
                }
            }
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Walkers")) {
            ImGui::TextWrapped("Every walker is a leg layout and a size, in any combination. Size sets the tonnage, armour, reactor and "
                               "hardpoints; the legs trade speed and agility against carrying capacity and a steady aim.");
            title("Leg layouts (against four legs of the same size)");
            if (ImGui::BeginTable("legs", 7, ImGuiTableFlags_RowBg | ImGuiTableFlags_Borders)) {
                const char* h[] = {"Legs", "Load", "Speed", "Turning", "Steady aim", "Extra hardpoints", "Notes"};
                for (auto s2 : h) ImGui::TableSetupColumn(s2);
                ImGui::TableHeadersRow();
                for (int i = 0; i < CHASSIS_COUNT; i++) {
                    const LegType& L = legType(i);
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn(); ImGui::Text("%s (%d)", L.name, L.legs);
                    ImGui::TableNextColumn(); ImGui::Text("x%.2f", L.load);
                    ImGui::TableNextColumn(); ImGui::Text("x%.2f", L.speed);
                    ImGui::TableNextColumn(); ImGui::Text("x%.2f", L.turn);
                    ImGui::TableNextColumn(); ImGui::Text("x%.2f", L.stability);
                    ImGui::TableNextColumn(); ImGui::Text("%d", L.extraHardpoints);
                    ImGui::TableNextColumn(); ImGui::TextWrapped("%s", L.desc);
                }
                ImGui::EndTable();
            }
            title("Sizes (as a quadruped)");
            if (ImGui::BeginTable("sizes", 8, ImGuiTableFlags_RowBg | ImGuiTableFlags_Borders)) {
                const char* h[] = {"Size", "Mass t", "Max load t", "Armour", "Speed m/s", "Reactor MW", "Hardpoints", "Notes"};
                for (auto s2 : h) ImGui::TableSetupColumn(s2);
                ImGui::TableHeadersRow();
                for (int i = 0; i < SIZE_COUNT; i++) {
                    const Chassis& c = chassis((int)ChassisId::Quad, i);
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn(); ImGui::Text("%s", sizeClass(i).name);
                    ImGui::TableNextColumn(); ImGui::Text("%.0f", c.mass);
                    ImGui::TableNextColumn(); ImGui::Text("%.0f", c.maxMass);
                    ImGui::TableNextColumn(); ImGui::Text("%.0f", c.armor);
                    ImGui::TableNextColumn(); ImGui::Text("%.1f", c.speed);
                    ImGui::TableNextColumn(); ImGui::Text("%.0f", c.power);
                    ImGui::TableNextColumn(); ImGui::Text("%d", (int)c.hardpoints.size());
                    ImGui::TableNextColumn(); ImGui::TextWrapped("%s", sizeClass(i).desc);
                }
                ImGui::EndTable();
            }
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Weapons")) {
            ImGui::TextDisabled("Tier: when it can be researched in the campaign. In the sandbox everything is open to everyone.");
            if (ImGui::BeginTable("wp", 10, ImGuiTableFlags_RowBg | ImGuiTableFlags_Borders | ImGuiTableFlags_ScrollY)) {
                const char* h[] = {"Weapon", "Type", "Tier", "Size", "Damage", "Rate (s)", "Range m", "Heat", "Mass t", "Built by"};
                for (auto s : h) ImGui::TableSetupColumn(s);
                ImGui::TableHeadersRow();
                for (auto& w : weaponList()) {
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn(); ImGui::Text("%s", w.name); if (ImGui::IsItemHovered()) weaponTooltip(w);
                    ImGui::TableNextColumn(); ImGui::TextDisabled("%s", w.category);
                    ImGui::TableNextColumn(); ImGui::Text("%d%s", w.tier, w.starter ? " (start)" : "");
                    ImGui::TableNextColumn(); ImGui::Text("%s", SIZE_TAG[w.size]);
                    ImGui::TableNextColumn(); if (w.count > 1) ImGui::Text("%.0f x %d", w.damage, w.count); else ImGui::Text("%.0f", w.damage);
                    ImGui::TableNextColumn(); ImGui::Text("%.1f", w.cooldown);
                    ImGui::TableNextColumn(); ImGui::Text("%.0f", w.range);
                    ImGui::TableNextColumn(); ImGui::Text("%.0f", w.heat);
                    ImGui::TableNextColumn(); ImGui::Text("%.1f", w.mass);
                    ImGui::TableNextColumn();
                    if (w.access == ALL_FACTIONS) ImGui::Text("Everyone");
                    else {
                        std::string who; int n = 0;
                        for (int i = 0; i < FACTION_COUNT; i++) if (w.access >> i & 1) n++;
                        bool allBut = n == FACTION_COUNT - 1;
                        for (int i = 0; i < FACTION_COUNT; i++) if (((w.access >> i & 1) != 0) != allBut) { if (!who.empty()) who += ", "; who += faction(i).shortName; }
                        ImGui::Text("%s%s", allBut ? "All but " : "", who.c_str());
                    }
                }
                ImGui::EndTable();
            }
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    ImGui::End();
}

// ---------------------------------------------------------------- hangar
static const char* ARMOR_NAMES[4] = {"Light plating", "Standard plating", "Heavy plating", "Bulwark plating"};
static const char* REACTOR_NAMES[3] = {"Compact reactor", "Standard reactor", "Overdriven reactor"};
static const char* HULLS[4] = {"Angular", "Rounded", "Slab", "Wedge"};
static const char* COCKPITS[4] = {"Visor", "Bubble canopy", "Slit", "Twin eyes"};
static const char* LEGSTYLES[3] = {"Digitigrade", "Hydraulic pillars", "Spindly"};
static const char* PATTERNS[5] = {"Solid", "Two-tone belt", "Racing stripes", "Camouflage", "Hazard trim"};
static const char* EMBLEMS[6] = {"None", "Star", "Crescent", "Hexagon", "Chevrons", "Ring"};
static const char* DETAIL_NAMES[10] = {"Side skirts", "Shoulder armour", "Antennae", "Exhaust stacks", "Sensor mast", "Vent slats", "Toes", "Spikes", "Floodlights", "Cockpit cage"};

// drops weapons that no longer fit the frame's hardpoints
static void clampDesignToFrame(MechDesign& d) {
    const Chassis& c = chassisOf(d);
    for (int i = (int)d.mounts.size() - 1; i >= 0; i--) {
        const WeaponDef* w = findWeapon(d.mounts[i].weapon);
        if (!w || d.mounts[i].hardpoint >= (int)c.hardpoints.size() || w->size > c.hardpoints[d.mounts[i].hardpoint].size)
            d.mounts.erase(d.mounts.begin() + i);
    }
}

static void frameChanged(MechDesign& d) { clampDesignToFrame(d); G.hVis = MechVis(); G.hDist = 0; }
static void tabChassis(MechDesign& d) {
    title("Legs");
    Unlocks u = G.unlocks();
    for (int i = 0; i < CHASSIS_COUNT; i++) {
        const LegType& L = legType(i);
        ImGui::PushID(i);
        char lab[48]; snprintf(lab, sizeof lab, "%d  %s", L.legs, L.name);
        bool ok = u.legOk(i);
        if (!ok) ImGui::BeginDisabled();
        if (ImGui::Selectable(lab, d.legType == i, 0, ImVec2(118, 0))) { const Chassis& old = chassisOf(d); d.legType = i; fitHullToFrame(d, old); frameChanged(d); }
        if (!ok) ImGui::EndDisabled();
        ImGui::SameLine(130);
        if (ok) ImGui::TextDisabled("speed %.2f  load %.2f  aim %.2f", L.speed, L.load, L.stability);
        else ImGui::TextDisabled("research it first");
        ImGui::PopID();
    }
    ImGui::PushTextWrapPos(0); ImGui::TextDisabled("%s", legType(d.legType).desc); ImGui::PopTextWrapPos();
    ImGui::Spacing();
    title("Size");
    for (int i = 0; i < SIZE_COUNT; i++) {
        const Chassis& c = chassis(d.legType, i);
        ImGui::PushID(100 + i);
        if (ImGui::Selectable(sizeClass(i).name, d.size == i, 0, ImVec2(118, 0))) { const Chassis& old = chassisOf(d); d.size = i; fitHullToFrame(d, old); frameChanged(d); }
        ImGui::SameLine(130);
        ImGui::TextDisabled("%.0f t   %d hardpoints", c.mass, (int)c.hardpoints.size());
        ImGui::PopID();
    }
    ImGui::PushTextWrapPos(0); ImGui::TextDisabled("%s", sizeClass(d.size).desc); ImGui::PopTextWrapPos();
    ImGui::Spacing();
    const Chassis& c = chassisOf(d);
    title(c.name.c_str());
    ImGui::Text("Bare frame %.0f t, legs rated for %.0f t", c.mass, c.maxMass);
    ImGui::Text("Top speed %.1f m/s   Turn %.0f deg/s", c.speed, c.turn);
    ImGui::Text("Armour %.0f   Structure %.0f   Reactor %.0f MW", c.armor, c.structure, c.power);
    ImGui::Text("%d hardpoints   Height %.1f m", (int)c.hardpoints.size(), c.height);
    ImGui::TextDisabled("Changing the frame keeps the weapons that still fit.");
}

static void tabArms(MechDesign& d) {
    const Chassis& c = chassisOf(d);
    ImGui::TextDisabled("Pick a weapon for each hardpoint. A bigger slot takes a smaller gun. Group 1 fires on left click, group 2 on right click.");
    Unlocks u = G.unlocks();
    for (int i = 0; i < (int)c.hardpoints.size(); i++) {
        const Hardpoint& h = c.hardpoints[i];
        ImGui::PushID(i);
        ImGui::Separator();
        ImGui::TextColored(AMBER, "%s", h.label.c_str()); ImGui::SameLine(); ImGui::TextDisabled("[%s slot]", SIZE_TAG[h.size]);
        const WeaponDef* cur = mountWeapon(d, i);
        ImGui::SetNextItemWidth(-60);
        if (ImGui::BeginCombo("##w", cur ? cur->name : "(empty)")) {
            if (ImGui::Selectable("(empty)", !cur)) setMount(d, i, "");
            for (auto& w : weaponList()) {
                if (w.size > h.size || !u.weapon(w)) continue;
                char lab[128]; snprintf(lab, sizeof lab, "[%s] %s", SIZE_TAG[w.size], w.name);
                if (ImGui::Selectable(lab, cur == &w)) setMount(d, i, w.id);
                if (ImGui::IsItemHovered()) weaponTooltip(w);
            }
            ImGui::EndCombo();
        }
        if (cur) {
            for (auto& m : d.mounts) if (m.hardpoint == i) {
                ImGui::SameLine(); ImGui::SetNextItemWidth(50);
                int g = m.group; if (ImGui::SliderInt("##g", &g, 1, 2, "G%d")) m.group = g;
            }
            if (!u.weapon(*cur)) ImGui::TextColored(ImVec4(0.95f, 0.45f, 0.35f, 1), "Not researched: swap it before you deploy.");
            else ImGui::TextDisabled("%s", cur->desc);
        }
        ImGui::PopID();
    }
    ImGui::Separator();
    if (ImGui::Button("Strip all weapons")) d.mounts.clear();
}

static void tabSystems(MechDesign& d) {
    ImGui::TextDisabled("Armour, reactor and cooling. Everything weighs something.");
    ImGui::Separator();
    ImGui::TextUnformatted("Armour");
    if (!d.hull.empty()) ImGui::TextDisabled("Your shaped hull's plates average %.0f mm (the Hull tab sets each one). Set them all to:", computeStats(d).plateMM);
    for (int i = 0; i < 4; i++) {
        char lab[64]; snprintf(lab, sizeof lab, "%s  (%.0f mm)", ARMOR_NAMES[i], TIER_MM[i]);
        if (ImGui::RadioButton(lab, d.armorTier == i && (d.hull.empty() || std::fabs(computeStats(d).plateMM - TIER_MM[i]) < 0.5f))) {
            d.armorTier = i;
            if (!d.hull.empty()) setAllPlates(d.hull, TIER_MM[i]);
        }
    }
    ImGui::Spacing(); ImGui::TextUnformatted("Reactor");
    for (int i = 0; i < 3; i++) { if (ImGui::RadioButton(REACTOR_NAMES[i], d.reactorTier == i)) d.reactorTier = i; }
    ImGui::Spacing(); ImGui::TextUnformatted("Shield generator");
    Unlocks u = G.unlocks();
    for (int i = 0; i <= MAX_SHIELD; i++) {
        if (!u.shieldOk(i)) continue;
        if (ImGui::RadioButton(shieldName(i), d.shieldTier == i)) d.shieldTier = i;
    }
    if (!u.shieldOk(1)) ImGui::TextDisabled("(shield generators are researched in the campaign)");
    ImGui::TextDisabled("Shields soak damage before armour and recharge after %.0f seconds out of fire. Lasers strip them fast; bullets and railguns glance off. They draw reactor power.", 3.0f);
    ImGui::Spacing(); ImGui::TextUnformatted("Heat sinks");
    ImGui::SetNextItemWidth(-1); ImGui::SliderInt("##hs", &d.heatSinks, 0, 8);
    ImGui::TextDisabled("More sinks let the weapons fire longer before the mech overheats and falls silent.");
}

static void colorEdit(const char* label, float* c) {
    ImGui::ColorEdit3(label, c, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel);
    ImGui::SameLine(); ImGui::TextUnformatted(label);
}
static void tabLook(MechDesign& d) {
    ImGui::TextUnformatted("Name"); char nm[64]; snprintf(nm, sizeof nm, "%s", d.name.c_str());
    ImGui::SetNextItemWidth(-1); if (ImGui::InputText("##name", nm, sizeof nm)) d.name = nm;
    ImGui::Spacing();
    title("Shape");
    ImGui::SetNextItemWidth(-90); ImGui::Combo("Hull", &d.hullStyle, HULLS, 4);
    ImGui::SetNextItemWidth(-90); ImGui::Combo("Cockpit", &d.cockpit, COCKPITS, 4);
    ImGui::SetNextItemWidth(-90); ImGui::Combo("Legs", &d.legStyle, LEGSTYLES, 3);
    ImGui::SetNextItemWidth(-90); ImGui::SliderInt("Plating", &d.plating, 0, 3);
    title("Details");
    for (int i = 0; i < 10; i++) { bool on = d.details & (1 << i); if (ImGui::Checkbox(DETAIL_NAMES[i], &on)) d.details = on ? (d.details | (1 << i)) : (d.details & ~(1 << i)); if (i % 2 == 0) ImGui::SameLine(190); }
    title("Paint");
    colorEdit("Primary", d.primary); colorEdit("Secondary", d.secondary); colorEdit("Accent", d.accent);
    ImGui::SetNextItemWidth(-90); ImGui::Combo("Pattern", &d.pattern, PATTERNS, 5);
    ImGui::SetNextItemWidth(-90); ImGui::Combo("Emblem", &d.emblem, EMBLEMS, 6);
    char num[8]; snprintf(num, sizeof num, "%s", d.number.c_str());
    ImGui::SetNextItemWidth(80); if (ImGui::InputText("Number", num, sizeof num, ImGuiInputTextFlags_CharsDecimal)) d.number = std::string(num).substr(0, 3);
    if (ImGui::Button("Use faction colours")) applyLivery(d, (FactionId)d.faction);
}

static void tabFiles(MechDesign& d) {
    ImGui::TextUnformatted("Save as"); char nm[64]; snprintf(nm, sizeof nm, "%s", G.saveName.c_str());
    ImGui::SetNextItemWidth(-90); if (ImGui::InputText("##sv", nm, sizeof nm)) G.saveName = nm;
    ImGui::SameLine(); if (ImGui::Button("Save")) G.saveDesign();
    if (!G.message.empty()) ImGui::TextColored(AMBER, "%s", G.message.c_str());
    title("Saved designs");
    if (G.saved.empty()) ImGui::TextWrapped("Nothing saved yet. Designs are plain files in your Designs folder, so you can share them.");
    for (auto& n : G.saved) { if (ImGui::Selectable(n.c_str())) G.loadDesign(n); }
    ImGui::Spacing();
    if (ImGui::Button("Refresh list")) G.refreshSaved();
    ImGui::SameLine(); if (ImGui::Button("Open the folder")) openFolder(designsFolder());
    ImGui::TextDisabled("%s", designsFolder().c_str());
    (void)d;
}

static void statsPanel(const MechDesign& d) {
    MechStats s = computeStats(d);
    const Chassis& c = chassisOf(d); const Faction& f = faction(d.faction);
    ImGui::TextColored(AMBER, "%s", d.name.c_str());
    ImGui::TextDisabled("%s  /  %s", c.name.c_str(), f.shortName);
    ImGui::Separator();
    char t[64];
    snprintf(t, sizeof t, "%.0f / %.0f t", s.mass, s.maxMass);
    bar("Load", s.loadRatio, t, s.loadRatio > 1 ? ImVec4(0.9f, 0.25f, 0.2f, 1) : ImVec4(0.3f, 0.65f, 0.9f, 1));
    snprintf(t, sizeof t, "%.1f m/s", s.speed);
    bar("Speed", s.speed / 22.0f, t, ImVec4(0.4f, 0.8f, 0.45f, 1));
    snprintf(t, sizeof t, "%.0f", s.shield);
    bar("Shield", s.shield / 3000.0f, t, ImVec4(0.35f, 0.85f, 0.95f, 1));
    snprintf(t, sizeof t, "%.0f", s.armor);
    bar("Armour", s.armor / 5000.0f, t, ImVec4(0.45f, 0.6f, 0.95f, 1));
    snprintf(t, sizeof t, "%.0f", s.structure);
    bar("Structure", s.structure / 1300.0f, t, ImVec4(0.9f, 0.45f, 0.35f, 1));
    snprintf(t, sizeof t, "%.0f / s", s.dps);
    bar("Firepower", s.dps / 400.0f, t, ImVec4(0.95f, 0.7f, 0.2f, 1));
    snprintf(t, sizeof t, "%.0f m", s.avgRange);
    bar("Range", s.avgRange / 600.0f, t, ImVec4(0.7f, 0.5f, 0.9f, 1));
    snprintf(t, sizeof t, "%.0f / %.0f MW", s.powerUse, s.power);
    bar("Power", s.power > 0 ? s.powerUse / s.power : 0, t, s.powerUse > s.power ? ImVec4(0.9f, 0.25f, 0.2f, 1) : ImVec4(0.9f, 0.85f, 0.3f, 1));
    snprintf(t, sizeof t, "%.0f / %.0f per s", s.heatPerSec, s.cooling);
    bar("Heat", s.cooling > 0 ? s.heatPerSec / (s.cooling * 2.0f) : 1, t, s.heatPerSec > s.cooling ? ImVec4(0.95f, 0.45f, 0.15f, 1) : ImVec4(0.4f, 0.75f, 0.9f, 1));
    ImGui::Spacing();
    ImGui::Text("Alpha strike %.0f   Turn %.0f deg/s   Aim x%.2f", s.alpha, s.turn, s.stability);
    ImGui::Text("Requisition cost  %.0fk", s.cost);
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.45f, 0.35f, 1)); for (auto& w : s.warnings) ImGui::TextWrapped("! %s", w.c_str()); ImGui::PopStyleColor();
    auto locked = lockedParts(d, G.unlocks());
    if (!locked.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.45f, 0.35f, 1));
        std::string l; for (auto& x : locked) l += (l.empty() ? "" : ", ") + x;
        ImGui::TextWrapped("! Not researched: %s", l.c_str());
        ImGui::PopStyleColor();
    }
    ImGui::Separator();
    ImGui::TextColored(AMBER, "%s", f.name);
    ImGui::PushTextWrapPos(0);
    ImGui::TextDisabled("%s: %s", f.traitName, f.traitDesc);
    ImGui::PopTextWrapPos();
}

static int forceTab = -1;
void uiOpenTab(int t) { forceTab = t; }
static void drawHangar() {
    float W = ImGui::GetIO().DisplaySize.x, H = ImGui::GetIO().DisplaySize.y;
    MechDesign& d = G.design;
    // top strip
    hulledit::beginFrame();
    positionPanel(0, 0, W, 48);
    ImGui::Begin("##top", nullptr, CLEAR);
    ImGui::SetCursorPos(ImVec2(12, 8));
    if (G.inCampaign) {
        if (ImGui::Button("< Operations")) { G.camp.design = d; G.saveCampaign(); G.mode = Mode::CampHub; }
        ImGui::SameLine(); ImGui::TextColored(vec4(faction(d.faction).accent), "%s", faction(d.faction).name);
        ImGui::SameLine(); ImGui::TextDisabled(" research points %d", G.camp.rp);
    } else {
        if (ImGui::Button("< Menu")) G.mode = Mode::Menu;
        ImGui::SameLine(); ImGui::TextDisabled("Fight as"); ImGui::SameLine(); ImGui::SetNextItemWidth(290);
        if (ImGui::BeginCombo("##fac", faction(d.faction).name)) {
            for (int i = 0; i < FACTION_COUNT; i++) {
                if (ImGui::Selectable(faction(i).name, d.faction == i)) { d.faction = i; G.sandboxFaction = i; applyLivery(d, (FactionId)i); }
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s: %s", faction(i).traitName, faction(i).traitDesc);
            }
            ImGui::EndCombo();
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Optional: whose colours and battle trait your walker has. Every part is open in the sandbox either way.");
    }
    ImGui::SameLine(); ImGui::Checkbox("Walk", &G.walkPreview);
    ImGui::SameLine(); ImGui::Checkbox("Rotate", &G.autoRotate);
    ImGui::SameLine(W - 250);
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.55f, 0.20f, 0.12f, 1));
    if (ImGui::Button(G.inCampaign ? "TO THE OPERATIONS  >" : "DEPLOY  >", ImVec2(230, 32))) {
        uisound::confirm();
        if (G.inCampaign) { G.camp.design = d; G.saveCampaign(); G.mode = Mode::CampHub; } else G.mode = Mode::Setup;
    }
    ImGui::PopStyleColor();
    ImGui::End();

    positionPanel(10, 52, 380, H - 62);
    beginPanel("Workshop", nullptr, PANEL);
    if (ImGui::BeginTabBar("tabs")) {
        auto F = [](int t) { ImGuiTabItemFlags f = forceTab == t ? ImGuiTabItemFlags_SetSelected : 0; return f; };
        if (ImGui::BeginTabItem("Chassis", nullptr, F(0))) { tabChassis(d); ImGui::EndTabItem(); }
        if (ImGui::BeginTabItem("Hull", nullptr, F(1))) { hulledit::panel(d); ImGui::EndTabItem(); }
        if (ImGui::BeginTabItem("Arms")) { tabArms(d); ImGui::EndTabItem(); }
        if (ImGui::BeginTabItem("Systems")) { tabSystems(d); ImGui::EndTabItem(); }
        if (ImGui::BeginTabItem("Look")) { tabLook(d); ImGui::EndTabItem(); }
        if (ImGui::BeginTabItem("Files")) { tabFiles(d); ImGui::EndTabItem(); }
        ImGui::EndTabBar();
        forceTab = -1;
    }
    ImGui::End();

    positionPanel(W - 340, 52, 330, H - 62);
    beginPanel("Status", nullptr, PANEL);
    statsPanel(d);
    ImGui::End();

    hulledit::endFrame();
    // the hull editor's picks and arrows; then orbit (left or right mouse) and zoom the preview when not over a panel
    ImGuiIO& io = ImGui::GetIO();
    static bool editDrag = false;
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) editDrag = false;
    if (hulledit::active()) { if (hulledit::input(d, io.WantCaptureMouse)) editDrag = true; hulledit::overlay(d); }
    if (!io.WantCaptureMouse) {
        bool orbit = (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && !editDrag) || IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
        if (orbit) { Vector2 md = GetMouseDelta(); G.hYaw -= md.x * 0.006f; G.hPitch = std::clamp(G.hPitch + md.y * 0.005f, -0.1f, 1.2f); }
        G.hDist *= 1.0f - GetMouseWheelMove() * 0.08f;
    }
}

// ---------------------------------------------------------------- deployment setup
static void drawSetup() {
    float W = ImGui::GetIO().DisplaySize.x, H = ImGui::GetIO().DisplaySize.y;
    positionPanel(W * 0.5f - 270, H * 0.5f - 340, 540, 680);
    beginPanel("Deploy", nullptr, PANEL);
    BattleConfig& b = G.bcfg;
    ImGui::TextColored(AMBER, "Skirmish: %s vs.", G.design.name.c_str());
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##enemy", faction(b.enemyFaction).name)) {
        for (int i = 0; i < FACTION_COUNT; i++) if (ImGui::Selectable(faction(i).name, b.enemyFaction == i)) b.enemyFaction = i;
        ImGui::EndCombo();
    }
    const Faction& f = faction(b.enemyFaction);
    ImGui::Spacing(); ImGui::TextWrapped("%s: %s", f.traitName, f.traitDesc); ImGui::Spacing();
    ImGui::SliderInt("Walkers", &b.enemyCount, 1, 8);
    ImGui::Separator();
    bool three = b.enemyFaction2 >= 0;
    if (ImGui::Checkbox("Three-way battle: a second enemy, hostile to both of you", &three)) {
        b.enemyFaction2 = three ? (b.enemyFaction + 1) % FACTION_COUNT : -1;
        if (three && b.enemyCount2 < 1) b.enemyCount2 = 2;
    }
    if (b.enemyFaction2 >= 0) {
        ImGui::SetNextItemWidth(-1);
        if (ImGui::BeginCombo("##enemy2", faction(b.enemyFaction2).name)) {
            for (int i = 0; i < FACTION_COUNT; i++) if (ImGui::Selectable(faction(i).name, b.enemyFaction2 == i)) b.enemyFaction2 = i;
            ImGui::EndCombo();
        }
        ImGui::SliderInt("Its walkers", &b.enemyCount2, 1, 8);
    }
    ImGui::TextDisabled("Enemy support");
    ImGui::SliderInt("Tanks", &b.tanks, 0, 6);
    ImGui::SliderInt("Infantry squads", &b.infantry, 0, 8);
    ImGui::SliderInt("Stealth helicopters", &b.helis, 0, 4);
    ImGui::SliderInt("Stealth fighters", &b.jets, 0, 4);
    ImGui::Checkbox("Hold the ground (90 s in the marked zone, or destroy everyone)", &b.hold);
    b.budget = false;
    const char* diffs[3] = {"Recruit", "Veteran", "Elite"};
    ImGui::Combo("Skill", &b.difficulty, diffs, 3);
    ImGui::InputInt("Map seed", &b.seed);
    ImGui::Separator();
    ImGui::TextWrapped("WASD move, mouse aims your torso, left click fires group 1, right click fires group 2, Esc pauses.");
    if (faction(G.design.faction).tech.orbital) ImGui::TextWrapped("Support: Q calls an orbital strike on the crosshair, E calls in a bomber run.");
    ImGui::Spacing();
    if (ImGui::Button("Back to the hangar", ImVec2(200, 40))) G.mode = Mode::Hangar;
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.55f, 0.20f, 0.12f, 1));
    if (ImGui::Button("DROP INTO BATTLE", ImVec2(-1, 40))) { uisound::confirm(); G.startBattle(); }
    ImGui::PopStyleColor();
    ImGui::End();
}

// ---------------------------------------------------------------- battle HUD
static void drawHud() {
    Battle& B = G.battle; Mech* p = B.player();
    float W = ImGui::GetIO().DisplaySize.x, H = ImGui::GetIO().DisplaySize.y;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    ImVec2 ctr(W * 0.5f, H * 0.5f);
    // crosshair
    ImU32 cc = IM_COL32(255, 220, 120, 230);
    dl->AddCircle(ctr, 16, cc, 24, 1.5f);
    dl->AddLine(ImVec2(ctr.x - 26, ctr.y), ImVec2(ctr.x - 8, ctr.y), cc, 1.5f); dl->AddLine(ImVec2(ctr.x + 8, ctr.y), ImVec2(ctr.x + 26, ctr.y), cc, 1.5f);
    dl->AddLine(ImVec2(ctr.x, ctr.y - 26), ImVec2(ctr.x, ctr.y - 8), cc, 1.5f); dl->AddLine(ImVec2(ctr.x, ctr.y + 8), ImVec2(ctr.x, ctr.y + 26), cc, 1.5f);
    if (G.demo) { dl->AddText(ImVec2(W * 0.5f - 60, 10), IM_COL32(255, 255, 255, 200), "AUTOPILOT DEMO"); }
    // where the torso is actually pointing, when it lags the camera
    {
        float off = std::remainder(p->torsoYaw - G.camYaw, 6.2831853f);
        if (std::fabs(off) > 0.03f) { float x = ctr.x - off * H * 0.8f; dl->AddTriangleFilled(ImVec2(x, ctr.y + 40), ImVec2(x - 6, ctr.y + 52), ImVec2(x + 6, ctr.y + 52), IM_COL32(255, 120, 80, 200)); }
    }
    // enemy markers and names over the top of them
    for (auto& m : B.mechs) {
        if (!m.alive || m.team == 0 || !(m.seenBy & 1)) continue;
        const Chassis& c = chassisOf(m.design);
        Vector2 sp = toUi(GetWorldToScreen({m.x, c.height + 2.0f, m.z}, G.cam));
        Vector3 rel = {m.x - G.cam.position.x, 0, m.z - G.cam.position.z};
        Vector3 fwd = {G.cam.target.x - G.cam.position.x, 0, G.cam.target.z - G.cam.position.z};
        if (rel.x * fwd.x + rel.z * fwd.z <= 0) continue;
        float d = std::hypot(m.x - p->x, m.z - p->z);
        float frac = (m.armor + m.structure) / std::max(1.0f, m.armorMax + m.structureMax);
        float bw = 46;
        dl->AddRectFilled(ImVec2(sp.x - bw / 2, sp.y), ImVec2(sp.x + bw / 2, sp.y + 5), IM_COL32(0, 0, 0, 160));
        ImU32 tc = m.team == 2 ? IM_COL32(240, 160, 60, 230) : IM_COL32(230, 70, 55, 230);
        dl->AddRectFilled(ImVec2(sp.x - bw / 2, sp.y), ImVec2(sp.x - bw / 2 + bw * frac, sp.y + 5), tc);
        char t[96]; snprintf(t, sizeof t, "%s %s  %.0fm", faction(m.design.faction).shortName, m.design.name.c_str(), d);
        shadowText(dl, ImVec2(sp.x - ImGui::CalcTextSize(t).x / 2, sp.y - ImGui::GetFontSize() - 3), IM_COL32(255, 210, 200, 240), t);
    }
    // support units your sensors see: a bracket, a health bar and what it is
    for (auto& u : B.units) {
        if (!u.alive || u.team == 0 || !(u.seenBy & 1)) continue;
        const UnitDef& ud = unitDef(u.kind);
        Vector3 rel = {u.pos.x - G.cam.position.x, 0, u.pos.z - G.cam.position.z};
        Vector3 fwd = {G.cam.target.x - G.cam.position.x, 0, G.cam.target.z - G.cam.position.z};
        if (rel.x * fwd.x + rel.z * fwd.z <= 0) continue;
        Vector2 sp = toUi(GetWorldToScreen({u.pos.x, u.pos.y + ud.height + 1.5f, u.pos.z}, G.cam));
        bool air = isAir(u.kind);
        ImU32 gc = air ? IM_COL32(255, 200, 80, 230) : IM_COL32(230, 110, 80, 220);
        float bw = air ? 28 : 22;
        dl->AddRect(ImVec2(sp.x - bw / 2, sp.y - 8), ImVec2(sp.x + bw / 2, sp.y + 8), gc, 2, 0, 1.5f);
        dl->AddRectFilled(ImVec2(sp.x - bw / 2, sp.y + 11), ImVec2(sp.x - bw / 2 + bw * std::max(0.0f, u.hp / u.hpMax), sp.y + 14), gc);
        static const char* TAG[UNIT_KINDS] = {"TANK", "INFANTRY", "HELO", "JET"};
        const InfantryKit& kit = infantryKit(u.faction);
        char t[80];
        if (u.kind == UnitKind::Infantry) snprintf(t, sizeof t, "%s%s  %.0fm", kit.name, u.atgm ? " +heavy" : "", std::hypot(u.pos.x - p->x, u.pos.z - p->z));
        else snprintf(t, sizeof t, "%s  %.0fm", TAG[(int)u.kind], std::hypot(u.pos.x - p->x, u.pos.z - p->z));
        shadowText(dl, ImVec2(sp.x - ImGui::CalcTextSize(t).x / 2, sp.y - 10 - ImGui::GetFontSize()), gc, t);
    }
    // player bars
    float bx = 20, by = H - 170;
    const TechProfile& pt = faction(p->design.faction).tech;
    bool support = pt.orbital || pt.airSupport;
    int extra = (support ? 2 : 0) + (B.cfg.hold ? 1 : 0) + 1;
    by -= 22 + extra * 24;
    ImGui::SetNextWindowPos(ImVec2(bx, by)); ImGui::SetNextWindowSize(ImVec2(300, 172 + extra * 24.0f));
    ImGui::Begin("##bars", nullptr, PANEL | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoInputs);
    char t[64];
    snprintf(t, sizeof t, "%.0f", p->shield); bar("Shield", p->shield / std::max(1.0f, p->shieldMax), t, ImVec4(0.35f, 0.85f, 0.95f, 1));
    snprintf(t, sizeof t, "%.0f", p->armor); bar("Armour", p->armor / std::max(1.0f, p->armorMax), t, ImVec4(0.45f, 0.6f, 0.95f, 1));
    snprintf(t, sizeof t, "%.0f", p->structure); bar("Structure", p->structure / std::max(1.0f, p->structureMax), t, ImVec4(0.9f, 0.4f, 0.3f, 1));
    snprintf(t, sizeof t, p->overheated ? "OVERHEAT" : "%.0f%%", p->heat / p->stats.heatCap * 100);
    bar("Heat", p->heat / p->stats.heatCap, t, p->overheated ? ImVec4(1, 0.2f, 0.1f, 1) : ImVec4(0.95f, 0.6f, 0.2f, 1));
    snprintf(t, sizeof t, "%.0f m/s", p->speedNow); bar("Speed", p->speedNow / std::max(1.0f, p->stats.speed), t, ImVec4(0.4f, 0.8f, 0.45f, 1));
    if (pt.orbital) { snprintf(t, sizeof t, p->orbitalCd > 0 ? "%.0f s" : "READY  [Q]", p->orbitalCd); bar("Orbital", 1 - p->orbitalCd / ORBITAL_CD, t, p->orbitalCd > 0 ? ImVec4(0.3f, 0.35f, 0.45f, 1) : ImVec4(0.55f, 0.8f, 1, 1)); }
    if (pt.airSupport) { snprintf(t, sizeof t, p->airCd > 0 ? "%.0f s" : "READY  [E]", p->airCd); bar("Air strike", 1 - p->airCd / AIR_CD, t, p->airCd > 0 ? ImVec4(0.3f, 0.35f, 0.45f, 1) : ImVec4(1, 0.75f, 0.4f, 1)); }
    if (B.cfg.hold) {
        snprintf(t, sizeof t, B.contested ? "CONTESTED  %.0f / %.0f s" : "%.0f / %.0f s", B.holdTime, B.cfg.holdSeconds);
        bar("Hold", B.holdTime / B.cfg.holdSeconds, t, B.contested ? ImVec4(0.9f, 0.3f, 0.2f, 1) : ImVec4(0.95f, 0.75f, 0.2f, 1));
    }
    // the faction trait, where it shows
    const Faction& pf = faction(p->design.faction);
    float rl = B.reconLeft(0);
    if (rl > 0) ImGui::TextColored(TRAIT, "%s: every enemy marked, %.0f s", pf.traitName, rl);
    else if (pf.trait == Trait::Jamming) ImGui::TextColored(TRAIT, p->revealT > 0 ? "Jamming: firing gives you away" : "Jamming: hidden beyond %.0f m", JAM_RANGE);
    else ImGui::TextColored(TRAIT, "%s", pf.traitName);
    ImGui::Text("Enemy walkers left: %d", B.liveEnemies());
    int gnd = B.liveUnits((int)UnitKind::Tank) + B.liveUnits((int)UnitKind::Infantry), air = B.liveUnits((int)UnitKind::Heli) + B.liveUnits((int)UnitKind::Jet);
    if (gnd || air) ImGui::TextDisabled("Support units: %d ground, %d air", gnd, air);
    ImGui::End();
    // weapons: a row each, its group, name and ammo, the reload under it
    {
        float rowH = ImGui::GetFontSize() + 12, ww = 330;
        ImGui::SetNextWindowPos(ImVec2(W - ww - 20, H - 20), ImGuiCond_Always, ImVec2(0, 1));
        const ImGuiStyle& st = ImGui::GetStyle();
        ImGui::SetNextWindowSize(ImVec2(ww, st.WindowPadding.y * 2 + (rowH + st.ItemSpacing.y) * (float)p->weapons.size() - st.ItemSpacing.y));
        ImGui::Begin("##weapons", nullptr, PANEL | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoInputs);
        ImDrawList* wl = ImGui::GetWindowDrawList();
        for (auto& w : p->weapons) {
            float rdy = w.destroyed ? 0 : 1.0f - std::clamp(w.cooldown / std::max(0.05f, w.def->cooldown), 0.0f, 1.0f);
            bool ready = !w.destroyed && rdy >= 1 && w.ammo != 0;
            ImVec2 o = ImGui::GetCursorScreenPos(); float cw = ImGui::GetContentRegionAvail().x;
            ImU32 tag = w.destroyed ? IM_COL32(150, 40, 35, 255) : ready ? ImGui::GetColorU32(AMBER) : IM_COL32(70, 90, 100, 255);
            char g[8]; snprintf(g, sizeof g, "G%d", w.group);
            wl->AddRectFilled(o, ImVec2(o.x + 30, o.y + rowH - 8), tag);
            wl->AddText(fBold, ImGui::GetFontSize(), ImVec2(o.x + 15 - ImGui::CalcTextSize(g).x * 0.5f, o.y + 1), IM_COL32(5, 12, 16, 255), g);
            ImU32 tc = w.destroyed ? IM_COL32(230, 90, 80, 255) : ready ? IM_COL32(240, 248, 252, 255) : IM_COL32(150, 175, 185, 255);
            shadowText(wl, ImVec2(o.x + 40, o.y + 1), tc, w.destroyed ? (std::string(w.def->name) + "  DESTROYED").c_str() : w.def->name);
            if (w.ammo >= 0 && !w.destroyed) { char am[16]; snprintf(am, sizeof am, "%d", w.ammo); shadowText(wl, ImVec2(o.x + cw - ImGui::CalcTextSize(am).x, o.y + 1), w.ammo == 0 ? IM_COL32(230, 90, 80, 255) : ImGui::GetColorU32(AMBER), am); }
            float by2 = o.y + rowH - 9;
            wl->AddRectFilled(ImVec2(o.x + 40, by2), ImVec2(o.x + cw, by2 + 2), IM_COL32(255, 255, 255, 25));
            wl->AddRectFilled(ImVec2(o.x + 40, by2), ImVec2(o.x + 40 + (cw - 40) * rdy, by2 + 2), ready ? ImGui::GetColorU32(AMBER) : cyan(0.8f));
            ImGui::Dummy(ImVec2(cw, rowH));
        }
        ImGui::End();
    }
    // radar
    {
        float R = 90; ImVec2 rc(W - R - 20, R + 20);
        dl->AddCircleFilled(rc, R, IM_COL32(4, 14, 20, 190), 64); dl->AddCircle(rc, R, cyan(0.8f), 64, 1.5f);
        dl->AddCircle(rc, R * 0.5f, cyan(0.22f), 48); dl->AddCircle(rc, R + 5, cyan(0.25f), 64, 1);
        dl->AddLine(ImVec2(rc.x - R, rc.y), ImVec2(rc.x + R, rc.y), cyan(0.12f)); dl->AddLine(ImVec2(rc.x, rc.y - R), ImVec2(rc.x, rc.y + R), cyan(0.12f));
        for (int i = 0; i < 36; i++) {   // compass ticks round the rim, north marked
            float a = i * 6.2831853f / 36 - G.camYaw, l = i % 9 == 0 ? 8.0f : 4.0f;
            ImVec2 d(std::sin(a), -std::cos(a));
            dl->AddLine(ImVec2(rc.x + d.x * (R + 5), rc.y + d.y * (R + 5)), ImVec2(rc.x + d.x * (R + 5 + l), rc.y + d.y * (R + 5 + l)), cyan(i == 0 ? 1.0f : 0.5f), i == 0 ? 2.0f : 1.0f);
        }
        {   // the sweep
            float a0 = (float)GetTime() * 2.2f;
            for (int k = 0; k < 12; k++) {
                float a = a0 - k * 0.05f;
                dl->AddTriangleFilled(rc, ImVec2(rc.x + std::sin(a) * R, rc.y - std::cos(a) * R), ImVec2(rc.x + std::sin(a - 0.05f) * R, rc.y - std::cos(a - 0.05f) * R), cyan(0.16f * (1 - k / 12.0f)));
            }
        }
        float range = SENSOR_RANGE;
        auto plot = [&](float wx, float wz, ImU32 col, float sz) {
            float dx = wx - p->x, dz = wz - p->z;
            // rotate into the camera frame: up on the radar is where the camera looks
            float sy = std::sin(G.camYaw), cy = std::cos(G.camYaw);
            float fwd = dx * sy + dz * cy, rt = -(dx * cy - dz * sy);
            float x = rt / range * R, y = -fwd / range * R, l = std::hypot(x, y);
            if (l > R - 4) { x *= (R - 4) / l; y *= (R - 4) / l; }
            dl->AddCircleFilled(ImVec2(rc.x + x, rc.y + y), sz, col);
        };
        for (auto& o : B.obstacles) plot(o.x, o.z, IM_COL32(120, 120, 110, 140), 2.5f);
        if (B.cfg.hold) plot(0, 0, IM_COL32(255, 200, 60, 90), B.cfg.holdRadius / range * R);
        for (auto& f : B.fires) plot(f.pos.x, f.pos.z, IM_COL32(255, 120, 30, 120), 2.5f);
        for (auto& m : B.mechs) if (m.alive && !m.player && (m.seenBy & 1)) plot(m.x, m.z, m.team == 2 ? IM_COL32(255, 170, 60, 255) : IM_COL32(255, 70, 60, 255), 4);
        for (auto& u : B.units) {
            if (!u.alive || !(u.seenBy & 1)) continue;
            ImU32 c = isAir(u.kind) ? IM_COL32(255, 230, 120, 255) : u.kind == UnitKind::Tank ? IM_COL32(255, 120, 90, 255) : IM_COL32(220, 140, 110, 220);
            plot(u.pos.x, u.pos.z, c, u.kind == UnitKind::Infantry ? 2.0f : 3.0f);
        }
        dl->AddTriangleFilled(ImVec2(rc.x, rc.y - 6), ImVec2(rc.x - 5, rc.y + 5), ImVec2(rc.x + 5, rc.y + 5), IM_COL32(120, 220, 255, 255));
    }
    // kill feed
    for (size_t i = 0; i < G.feed.size(); i++) {
        float a = std::clamp(1.0f - (G.feedAge[i] - 5.5f) / 1.5f, 0.0f, 1.0f);
        float y = 236 + (ImGui::GetFontSize() + 6) * i, tw = ImGui::CalcTextSize(G.feed[i].c_str()).x;
        dl->AddRectFilled(ImVec2(W - tw - 36, y - 2), ImVec2(W - 20, y + ImGui::GetFontSize() + 2), IM_COL32(4, 12, 18, (int)(150 * a)));
        dl->AddRectFilled(ImVec2(W - 22, y - 2), ImVec2(W - 20, y + ImGui::GetFontSize() + 2), cyan(0.9f * a));
        dl->AddText(ImVec2(W - tw - 28, y), IM_COL32(240, 235, 215, (int)(255 * a)), G.feed[i].c_str());
    }
}

static bool cursorFree = false;
static void drawBattleOverlays() {
    float W = ImGui::GetIO().DisplaySize.x, H = ImGui::GetIO().DisplaySize.y;
    Battle& B = G.battle;
    bool wantFree = G.paused || B.winner >= 0;
    if (!G.demo && wantFree != cursorFree) { cursorFree = wantFree; if (wantFree) EnableCursor(); else DisableCursor(); }
    if (!G.demo && B.winner < 0 && IsKeyPressed(KEY_ESCAPE)) G.paused = !G.paused;
    if (!G.paused) showSettings = false;
    if (G.paused && B.winner < 0 && showSettings) settingsWindow();
    else if (G.paused && B.winner < 0) {
        positionPanel(W * 0.5f - 150, H * 0.5f - 135, 300, 270);
        beginPanel("Paused", nullptr, PANEL);
        if (bigButton("Resume", 276, 40)) G.paused = false;
        if (bigButton("Settings", 276, 40)) showSettings = true;
        if (G.inCampaign) {
            if (bigButton("Withdraw to the operations", 276, 40)) { G.mode = Mode::CampHub; EnableCursor(); cursorFree = false; }
        } else if (bigButton("Back to the hangar", 276, 40)) { G.mode = Mode::Hangar; EnableCursor(); cursorFree = false; }
        if (bigButton("Main menu", 276, 40)) { if (G.inCampaign) G.leaveCampaign(); G.mode = Mode::Menu; EnableCursor(); cursorFree = false; }
        ImGui::End();
    }
    if (B.winner >= 0) {
        positionPanel(W * 0.5f - 230, H * 0.5f - 190, 460, 380);
        ImGui::Begin(B.winner == 0 ? "VICTORY" : "DEFEAT", nullptr, PANEL);
        const char* how = B.winner != 0 ? "Your walker was lost" : (B.cfg.hold && B.liveEnemies() > 0) ? "The ground is held" : "Enemy force destroyed";
        fontText(fTitle, 24, B.winner == 0 ? ImVec4(0.5f, 1, 0.6f, 1) : ImVec4(1, 0.4f, 0.3f, 1), how);
        ImGui::Separator();
        Mech* p = B.player();
        ImGui::Text("Time        %.0f s", B.time);
        int foes = 0; for (auto& m : B.mechs) if (m.team != 0) foes++;
        ImGui::Text("Kills       %d of %d", p->kills, foes);
        ImGui::Text("Damage dealt %.0f", p->damageDealt);
        if (!B.units.empty()) ImGui::Text("Support units destroyed: %d", p->unitKills);
        ImGui::Text("Armour left %.0f / %.0f", p->armor, p->armorMax);
        ImGui::Text("Requisition value of your walker: %.0fk", p->stats.cost);
        if (G.inCampaign && G.lastReward >= 0) ImGui::TextColored(AMBER, "Research points earned: %d   (you have %d)", G.lastReward, G.camp.rp);
        ImGui::Spacing();
        if (G.inCampaign) {
            if (bigButton(B.winner == 0 ? "Play it again" : "Try again", 200, 40)) G.startOperation(G.op);
            ImGui::SameLine();
            if (bigButton("To the operations", 200, 40)) {
                auto ops = operations((FactionId)G.camp.faction);
                if (B.winner == 0) for (int i = 0; i < (int)ops.size(); i++) if (G.camp.opState(i) == 1) { G.op = i; break; }
                G.mode = Mode::CampHub; EnableCursor(); cursorFree = false;
            }
        } else {
            if (bigButton("Fight again", 200, 40)) G.startBattle();
            ImGui::SameLine(); if (bigButton("Back to the hangar", 200, 40)) { G.mode = Mode::Hangar; EnableCursor(); cursorFree = false; }
        }
        ImGui::End();
    }
}

// ---------------------------------------------------------------- settings
static void settingsWindow() {
    float W = ImGui::GetIO().DisplaySize.x, H = ImGui::GetIO().DisplaySize.y;
    const float PW = 640, PH = std::min(700.0f, H - 40);
    positionPanel(W * 0.5f - PW * 0.5f, H * 0.5f - PH * 0.5f, PW, PH);
    beginPanel("Settings", nullptr, PANEL);
    bool changed = false;
    const float LBL = 230;
    auto row = [&](const char* label) { ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted(label); ImGui::SameLine(LBL); ImGui::SetNextItemWidth(-1); };
    ImGui::BeginChild("##set", ImVec2(0, -52), false);

    title("DISPLAY");
    int wm = (int)CFG.windowMode;
    row("Window");
    if (ImGui::Combo("##wm", &wm, "In a window\0Borderless full screen\0Full screen\0")) { CFG.windowMode = (WindowMode)wm; applyDisplay(); changed = true; }
    if (CFG.windowMode != WindowMode::Borderless) {
        static const int RES[][2] = {{1280, 720}, {1440, 810}, {1600, 900}, {1920, 1080}, {2560, 1440}, {3440, 1440}, {3840, 2160}};
        int mw = GetMonitorWidth(GetCurrentMonitor()), mh = GetMonitorHeight(GetCurrentMonitor());
        char cur[32]; snprintf(cur, sizeof cur, "%d x %d", CFG.resW, CFG.resH);
        row(CFG.windowMode == WindowMode::Fullscreen ? "Resolution" : "Window size");
        if (ImGui::BeginCombo("##res", cur)) {
            for (auto& r : RES) {
                if (mw > 0 && (r[0] > mw || r[1] > mh)) continue;
                char t[32]; snprintf(t, sizeof t, "%d x %d", r[0], r[1]);
                if (ImGui::Selectable(t, CFG.resW == r[0] && CFG.resH == r[1])) { CFG.resW = r[0]; CFG.resH = r[1]; applyDisplay(); changed = true; }
            }
            if (mw > 0) {
                char t[48]; snprintf(t, sizeof t, "%d x %d (the whole screen)", mw, mh);
                if (ImGui::Selectable(t, CFG.resW == mw && CFG.resH == mh)) { CFG.resW = mw; CFG.resH = mh; applyDisplay(); changed = true; }
            }
            ImGui::EndCombo();
        }
    }
    row("Vertical sync");
    if (ImGui::Checkbox("##vsync", &CFG.vsync)) { if (CFG.vsync) SetWindowState(FLAG_VSYNC_HINT); else ClearWindowState(FLAG_VSYNC_HINT); changed = true; }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Waits for the screen between frames: no tearing.");
    {
        static const int CAPS[] = {30, 60, 120, 144, 165, 240, 0};
        char cur[32]; if (CFG.fpsCap) snprintf(cur, sizeof cur, "%d per second", CFG.fpsCap); else snprintf(cur, sizeof cur, "No limit");
        row("Frame rate limit");
        if (ImGui::BeginCombo("##cap", cur)) {
            for (int c : CAPS) {
                char t[32]; if (c) snprintf(t, sizeof t, "%d per second", c); else snprintf(t, sizeof t, "No limit");
                if (ImGui::Selectable(t, CFG.fpsCap == c)) { CFG.fpsCap = c; SetTargetFPS(c); changed = true; }
            }
            ImGui::EndCombo();
        }
    }
#ifdef WALKER_BGFX
    {
#ifdef _WIN32
        const char* engines = "Automatic (Vulkan first)\0Vulkan\0DirectX 12\0OpenGL\0";
#else
        const char* engines = "Automatic (Vulkan first)\0Vulkan\0(DirectX 12: Windows only)\0OpenGL\0";
#endif
        row("Graphics engine");
        if (ImGui::Combo("##eng", &CFG.renderer, engines)) changed = true;
        ImGui::SetCursorPosX(LBL); ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::TextWrapped("Running %s. A change applies when you start the game again.", rlBgfxRendererName()); ImGui::PopStyleColor();
    }
#endif

    title("GRAPHICS");
    row("Quality");
    if (ImGui::Combo("##q", &CFG.quality, "High\0Medium (no ambient occlusion, softer shadows)\0Low (no shadows or glow)\0")) { applyGraphics(); changed = true; }
    row("Show the frame rate");
    if (ImGui::Checkbox("##fps", &CFG.showFps)) changed = true;

    title("SOUND");
    row("Master volume");
    { int v = (int)std::lround(CFG.volMaster * 100); if (ImGui::SliderInt("##vm", &v, 0, 100, "%d%%")) { CFG.volMaster = v / 100.0f; changed = true; } }
    row("Interface sounds");
    { int v = (int)std::lround(CFG.volUi * 100); if (ImGui::SliderInt("##vu", &v, 0, 100, "%d%%")) { CFG.volUi = v / 100.0f; changed = true; } }

    title("INTERFACE");
    {
        static const float SIZES[] = {0, 0.75f, 0.9f, 1.0f, 1.15f, 1.25f, 1.5f, 1.75f, 2.0f};
        char cur[48];
        if (CFG.uiScale == 0) snprintf(cur, sizeof cur, "Automatic (%.0f%% here)", uiScaleNow() * 100); else snprintf(cur, sizeof cur, "%.0f%%", CFG.uiScale * 100);
        row("Interface size");
        if (ImGui::BeginCombo("##ui", cur)) {
            for (float z : SIZES) {
                char t[32]; if (z == 0) snprintf(t, sizeof t, "Automatic"); else snprintf(t, sizeof t, "%.0f%%", z * 100);
                if (ImGui::Selectable(t, CFG.uiScale == z)) { CFG.uiScale = z; changed = true; }
            }
            ImGui::EndCombo();
        }
        ImGui::SetCursorPosX(LBL); ImGui::TextDisabled("Automatic grows it on bigger screens.");
    }

    title("BATTLE CAMERA");
    row("Mouse sensitivity");
    if (ImGui::SliderFloat("##sens", &CFG.mouseSens, 0.2f, 4.0f, "%.2f")) changed = true;
    row("Invert mouse up and down");
    if (ImGui::Checkbox("##inv", &CFG.invertY)) changed = true;
    row("Field of view");
    if (ImGui::SliderFloat("##fov", &CFG.fov, 40, 90, "%.0f degrees")) changed = true;

    ImGui::Spacing();
    ImGui::TextDisabled("Saved in %s", settingsFile());
    ImGui::EndChild();
    ImGui::Separator();
    if (ImGui::Button("Defaults", ImVec2(140, 36))) {
        Settings d; d.windowMode = CFG.windowMode; d.resW = CFG.resW; d.resH = CFG.resH; d.renderer = CFG.renderer;
        CFG = d; SetTargetFPS(CFG.fpsCap); SetWindowState(FLAG_VSYNC_HINT); applyGraphics(); changed = true;
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Everything back as it was, except the window and the graphics engine.");
    ImGui::SameLine(PW - 14 - 160);
    if (ImGui::Button("Done", ImVec2(160, 36))) showSettings = false;
    ImGui::End();
    if (changed) saveSettings();
}

void uiOpenSettings() { showSettings = true; }

// the frame rate in the top corner (Settings)
static void fpsOverlay() {
    if (!CFG.showFps) return;
    char t[32]; snprintf(t, sizeof t, "%d fps", GetFPS());
    float W = ImGui::GetIO().DisplaySize.x;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImVec2 ts = ImGui::CalcTextSize(t);
    shadowText(dl, ImVec2(W * 0.5f - ts.x * 0.5f, 4), IM_COL32(170, 240, 255, 230), t);
}

void uiFrame() {
    switch (G.mode) {
        case Mode::Menu: if (!forcedUpdateScreen()) drawMenu(); break;
        case Mode::Codex: drawCodex(); break;
        case Mode::CampPick: drawCampPick(); break;
        case Mode::CampHub: drawCampHub(); break;
        case Mode::Hangar: drawHangar(); break;
        case Mode::Setup: drawSetup(); break;
        case Mode::Battle: drawHud(); drawBattleOverlays(); break;
    }
    fpsOverlay();
    decorateWindows();
}
