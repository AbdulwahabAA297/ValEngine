// The guides over the image: the line at the height of the heads, the mark of the next angle, how away the crosshair is from it, my own marks, and the card that
// says what to do. Simple drawings of this version: nothing of them comes from the game.
#include "app/app.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

using namespace trainer;

namespace {
    constexpr float kGuideBudget = 1.2f;  // ms of a frame for finding the line
}

// To the pixels of the screen. depth: cm ahead of the eyes. False: behind them.
bool App::project(const Vec3& p, ImVec2& at, float* depth) const {
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    const float* m = guideView;
    const float w = m[12] * p.x + m[13] * p.y + m[14] * p.z + m[15];
    if (depth) *depth = w;
    if (w < 5) return false;
    at = {(1 + (m[0] * p.x + m[1] * p.y + m[2] * p.z + m[3]) / w) * screen.x / 2, (1 - (m[4] * p.x + m[5] * p.y + m[6] * p.z + m[7]) / w) * screen.y / 2};
    return true;
}

// Whether the guides may show now: in a training, while it helps; anywhere else only when they were turned on for it.
bool App::guidesOn() const {
    if (settings.help > 0 || watch || editor || rhythm || level.isMenu) return false;
    if (const Exercise* x = exercise()) return x->helps();
    return settings.guidesEverywhere > 0;
}

void App::drawGuides() {
    if (!gameHud.art.ready() && !test.on) return;
    cameraMatrix(viewCamera(), renderer.aspect(), guideView);
    const Exercise* x = exercise();
    if (guidesOn() && life > 0) {
        if (settings.guideLine > 0) drawHeadLine();
        if (settings.guideMarker > 0) drawNextAngle();
    }
    if (x && !x->ended())
        for (const Hint& h : x->marks()) {
            const bool help = h.kind == Hint::Head || h.kind == Hint::Floor;
            if (!help || (guidesOn() && settings.guideMarker > 0)) drawHint(h);
        }
    drawJettGuide();
    if (settings.showPixels > 0 && !watch && !editor && level.hasMap && !level.isBackdrop) drawPixels();
    if (guides.draft) drawDraft();
    drawPlanExtras();
    drawFull();
    drawAim();
    drawPreaim();
    drawGame();
    drawQuestion();
    drawDay();
    drawStep();
    if (guides.card) drawCard();
}

void App::drawHeadLine() {
    using namespace std::chrono_literals;
    HeadLine& l = guides.line;
    if (!l.begun()) {
        std::shared_ptr<const Ways> w;
        if (ways.valid()) {
            if (ways.wait_for(0s) != std::future_status::ready) return;
            w = ways.get();
        } else {
            // the rooms made in code are small: walking them takes a moment
            auto fresh = std::make_shared<Ways>();
            fresh->find(level.world(), {player.pos + Vec3{0, 0, 2}});
            w = fresh;
        }
        Bot b;
        b.j.height = 196;
        l.begin(w, botRenderer.isReady() && !bots.skeleton.names.empty() ? bots.head(b) : 155);
    }
    const Vec3 eye = camera.eye;
    l.work(level.world(), player.pos, double(kGuideBudget));
    l.look(level.world(), eye);
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const float unit = gameHud.art.unit();
    for (const size_t i : l.around(eye, HeadLine::kFar)) {
        const HeadLine::Piece& p = l.pieces()[i];
        if (!p.seen) continue;
        ImVec2 a, b;
        float away = 0;
        if (!project(p.a, a, &away) || !project(p.b, b)) continue;
        // far behind open ground it means less: nobody stands against that wall
        const float alpha = std::clamp(1.15f - away / HeadLine::kFar, 0.f, 1.f) * .8f;
        dl->AddLine(a, b, (p.box ? MenuKit::cream(alpha * .8f) : MenuKit::green(alpha)).packed(), std::clamp(700 / away, 1.2f, 2.6f) * unit);
    }
}

// Of a training, the one it says; anywhere else, the one that would open next of the places marked in the drill.
void App::drawNextAngle() {
    std::optional<Vec3> at;
    if (const Exercise* x = exercise()) at = x->target();
    else if (const auto* attack = dynamic_cast<const AttackDrill*>(drill.get())) {
        std::vector<Vec3> heads;
        for (const DrillSpot& s : attack->plan().spots) heads.push_back(s.looksFrom() + Vec3{0, 0, s.crouched && !s.opens ? 115.f : 155.f});
        if (const auto n = guides.next.step(level.world(), player.pos, player.eye, player.vel, yaw, heads, dt); n && *n < heads.size()) at = heads[*n];
        if (at) drawHint({Hint::Head, *at, {}, {}, 12});
    }
    if (!at || settings.guideDegrees <= 0) return;
    const Off off = offFrom(camera.eye, yaw, pitch, *at);
    HudArt& art = gameHud.art;
    char up[32], side[32];
    std::snprintf(up, sizeof up, std::fabs(off.height) < .15f ? "right height" : off.height > 0 ? "%.1f up" : "%.1f down", double(std::fabs(off.height)));
    std::snprintf(side, sizeof side, std::fabs(off.side) < .3f ? "on it" : off.side > 0 ? "%.0f right" : "%.0f left", double(std::fabs(off.side)));
    const bool good = std::fabs(off.height) < .7f;
    const float y = 540 + 66, middle = art.width() / 2;
    art.text(HudArt::Medium, 10.5f, {middle - 14 - art.measure(HudArt::Medium, 10.5f, up).x, y}, up, good ? MenuKit::green() : MenuKit::red(), {0, 0, 0, .6f});
    art.text(HudArt::Medium, 10.5f, {middle + 14, y}, side, MenuKit::cream(.85f), {0, 0, 0, .6f});
}

void App::drawHint(const Hint& h) {
    HudArt& art = gameHud.art;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const float unit = art.unit();
    ImVec2 at;
    float away = 0;
    const auto ring = [&](const Vec3& middle, float radius, const HudColor& color, float thick) {
        ImVec2 p[33];
        int n = 0;
        for (int k = 0; k <= 32; k++)
            if (project(middle + heading(float(k) * 11.25f * kDegree) * radius, p[n])) n++;
        if (n > 2) dl->AddPolyline(p, n, color.packed(), 0, thick * unit);
    };
    const auto label = [&](const ImVec2& under, const HudColor& color) {
        if (h.text.empty()) return;
        const ImVec2 s = art.measure(HudArt::Medium, 10, h.text);
        art.text(HudArt::Medium, 10, {under.x / unit - s.x / 2, under.y / unit - s.y}, h.text, color, {0, 0, 0, .65f});
    };
    if (h.kind == Hint::Head) {
        if (!project(h.at, at, &away)) return;
        // never smaller than what one can see
        const float pixel = ImGui::GetIO().DisplaySize.y / 2 / std::tan(viewCamera().fovH * .5f * kDegree) * 16 / 9;
        const float big = std::max(h.size / away * pixel, 4 * unit);
        dl->AddCircle(at, big + 2 * unit, IM_COL32(0, 0, 0, 130), 0, 3.5f * unit);
        dl->AddCircle(at, big + 2 * unit, MenuKit::green().packed(), 0, 2 * unit);
        dl->AddCircleFilled(at, 1.6f * unit, MenuKit::green().packed());
        label({at.x, at.y - big - 8 * unit}, MenuKit::cream(.9f));
        return;
    }
    if (h.kind == Hint::Floor) {
        ring(h.at + Vec3{0, 0, 2}, h.size, MenuKit::cream(.75f), 2);
        if (project(h.at + Vec3{0, 0, 30}, at)) label(at, MenuKit::cream(.9f));
        return;
    }
    if (h.kind == Hint::Smoke) {
        for (const float high : {.0f, .55f, -.55f}) ring(h.at + Vec3{0, 0, h.size * high}, h.size * std::sqrt(1 - high * high), MenuKit::cream(.5f), 1.6f);
        if (project(h.at + Vec3{0, 0, h.size}, at)) label(at, MenuKit::cream(.9f));
        return;
    }
    if (h.kind == Hint::Path) {
        ImVec2 b;
        if (project(h.at, at) && project(h.to, b)) dl->AddLine(at, b, MenuKit::cream(.8f).packed(), 2.2f * unit);
        return;
    }
    // somebody who could stand there: red, they can see; gray, something hides them
    const HudColor color = h.kind == Hint::Danger ? MenuKit::red(.9f) : MenuKit::cream(.35f);
    ImVec2 feet;
    if (!project(h.at + Vec3{0, 0, 155}, at, &away)) return;
    const float big = std::clamp(900 / away, 3.f, 9.f) * unit;
    dl->AddCircleFilled(at, big, color.packed());
    if (project(h.at, feet)) dl->AddLine({at.x, at.y + big}, feet, color.packed(), std::clamp(300 / away, 1.f, 3.f) * unit);
    label({at.x, at.y - big - 4 * unit}, color);
}

void App::drawPixels() {
    loadPixels();
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    for (const Pixel& p : guides.pixels) {
        if (flatDistance(p.feet, player.pos) > 2200 || std::fabs(p.feet.z - player.pos.z) > 400) continue;
        const bool there = flatDistance(p.feet, player.pos) < 45;
        drawHint({Hint::Floor, p.feet, {}, there ? "" : p.title, 24});
        if (!there) continue;
        // standing in the ring, the point to aim at shows
        ImVec2 at;
        const float unit = gameHud.art.unit();
        if (!project(camera.eye + heading(p.yaw * kDegree, p.pitch * kDegree) * 2000, at) || at.x < 0 || at.y < 0 || at.x > screen.x || at.y > screen.y) continue;
        ImDrawList* dl = ImGui::GetBackgroundDrawList();
        dl->AddCircle(at, 7 * unit, IM_COL32(0, 0, 0, 140), 0, 3.5f * unit);
        dl->AddCircle(at, 7 * unit, MenuKit::green().packed(), 0, 2 * unit);
    }
}

void App::drawDraft() {
    const Route& r = *guides.draft;
    for (size_t i = 0; i < r.angles.size(); i++) {
        const Angle& a = r.angles[i];
        drawHint({Hint::Floor, a.stand, {}, std::to_string(i + 1), 30});
        drawHint({Hint::Head, a.enemy + Vec3{0, 0, a.crouched ? 115.f : 155.f}, {}, std::to_string(i + 1) + (a.callout.empty() ? "" : " " + a.callout), 12});
    }
}

// One line: what to do now, or what the program has to say.
void App::drawStep() {
    HudArt& art = gameHud.art;
    const Exercise* x = exercise();
    std::string text;
    if (time - guides.noticeAt < 6 && !guides.notice.empty()) text = guides.notice;
    else if (x && settings.help == 0 && !x->ended()) text = x->step();
    if (text.empty()) return;
    const ImVec2 s = art.measure(HudArt::Medium, 13, text);
    const float left = art.width() / 2 - s.x / 2;
    const float y = training.ended ? 760.f : 820.f;  // not over what it says of the round
    art.rect({left - 18, y - 8}, {s.x + 36, s.y + 16}, MenuKit::dark(.55f));
    art.text(HudArt::Medium, 13, {left, y}, text, MenuKit::cream());
}

// What to do, before it starts. Nothing moves behind it.
void App::drawCard() {
    HudArt& art = gameHud.art;
    const Card& c = *guides.card;
    constexpr float kWide = 760, kLeft = 44;
    const float x = art.width() / 2 - kWide / 2;
    // first how tall it is, and then over that
    const float inside = kWide - 2 * kLeft;
    std::vector<std::pair<std::string, int>> lines;  // 0 plain, 1 a step, 2 the mistake, 3 why it is here
    if (!c.because.empty()) lines.emplace_back(c.because, 3);
    if (!c.advice.goal.empty()) lines.emplace_back(c.advice.goal, 0);
    int n = 1;
    for (const std::string& t : c.advice.todo) lines.emplace_back(std::to_string(n++) + ".  " + t, 1);
    if (!c.advice.avoid.empty()) lines.emplace_back("Easy mistake: " + c.advice.avoid, 2);
    const float y = 240;
    float tall = 92;
    for (const auto& [text, kind] : lines) tall += std::ceil(art.measure(HudArt::Medium, 15, text).x / inside) * 30 + 14;
    tall += 70;
    art.rect({0, 0}, {art.width(), 1080}, MenuKit::dark(.45f));
    art.rect({x, y}, {kWide, tall}, MenuKit::dark(.9f));
    art.rect({x, y}, {5, tall}, MenuKit::green());
    std::string title = c.title;
    for (char& q : title) q = char(std::toupper(static_cast<unsigned char>(q)));
    art.text(HudArt::Title, 30, {x + kLeft, y + 22}, kit.shortened(HudArt::Title, 30, title, inside), MenuKit::cream());
    float at = y + 92;
    for (const auto& [text, kind] : lines)
        at += kit.paragraph(HudArt::Medium, 15, {x + kLeft, at}, inside, text, kind == 2 ? MenuKit::red(.95f) : kind == 3 ? MenuKit::green() : MenuKit::cream(kind == 0 ? .75f : 1)) + 14;
    art.text(HudArt::Medium, 12, {x + kLeft, y + tall - 44}, "Click or SPACE to start.  F1 brings this back.", MenuKit::cream(.6f));
}
