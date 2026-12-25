#include "ui/battle_screen.hpp"
#include "ui/draw.hpp"
#include "ui/room_screen.hpp"
#include "platform/audio.hpp"
#include "platform/language.hpp"
#include "platform/save.hpp"

#include <3ds.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>

static void drawError(const std::string& error, bool top) {
    if (top) {
        drawText(tr(Str::SetupTitle), 200, 30, 0.9f, kGold, C2D_AlignCenter);
        drawText(error, 200, 80, 0.6f, kWhite, C2D_AlignCenter, 380);
        drawText(tr(Str::SetupWhy), 200, 170, 0.5f, kGrey,
                 C2D_AlignCenter, 380);
    } else {
        drawText(tr(Str::SetupSteps),
                 12, 24, 0.55f, kWhite, 0, 300);
        drawText(tr(Str::SetupPath), 160, 92, 0.55f, kGold, C2D_AlignCenter);
        drawText(tr(Str::SetupKeys), 160, 200, 0.55f, kWhite, C2D_AlignCenter);
    }
}

// Title screen: the animated door and the logo, if the pack has them.
static void drawTitle(const Assets& assets, float time, float eye, bool top) {
    if (top) {
        drawFrame(*assets.animation("title"), time, true, {eye * 4, 0, 400, 240});
        drawImageFit(assets.image("logo"), {60 - eye, 24, 280, 170});
    } else {
        drawText(tr(Str::TitlePlay), 160, 92, 0.8f, kGold, C2D_AlignCenter);
        drawText(tr(Str::Quit), 160, 128, 0.6f, kGrey, C2D_AlignCenter);
        if (assets.silent()) drawText(tr(Str::NoDsp), 160, 160, 0.45f, kGold, C2D_AlignCenter, 300);
        drawText(tr(Str::Unofficial), 160, 214, 0.45f, kGrey, C2D_AlignCenter);
    }
}

static void readStick(const circlePosition& p, float full, float& x, float& y) {
    const float dead = 0.15f, a = p.dx / full, b = p.dy / full;
    x = std::fabs(a) < dead ? 0 : std::clamp(a, -1.f, 1.f);
    y = std::fabs(b) < dead ? 0 : std::clamp(b, -1.f, 1.f);
}

static Input readInput(bool cStick) {
    Input in;
    hidScanInput();
    in.down = hidKeysDown();
    in.held = hidKeysHeld();
    in.touching = in.held & KEY_TOUCH;
    in.touched = in.down & KEY_TOUCH;
    if (in.touching) {
        touchPosition t;
        hidTouchRead(&t);
        in.x = t.px;
        in.y = t.py;
    }
    circlePosition stick;
    hidCircleRead(&stick);
    readStick(stick, 150, in.moveX, in.moveY);
    if (cStick) {
        irrstScanInput();
        irrstCstickRead(&stick);
        readStick(stick, 140, in.lookX, in.lookY);
    }
#ifdef AUTOTEST
    // Plays by itself, to check the display in an emulator (make 3ds AUTOTEST=1):
    // first a tour (one action per second), then at random.
    // A D R Y B X: buttons; T: skips the title; W: battle won; 0 to 9: stand in front of a spot.
    static const char tour[] = "TA0ADDAAAAAWAAAA1AAAA0AAXAXAXA";
    static int frame = 0;
    in.step = 0;
    if (frame < 60 * static_cast<int>(sizeof tour - 1)) {
        if (++frame % 60 == 0) in.step = tour[frame / 60 - 1];
        if (in.step == 'A') in.down |= KEY_A;
        if (in.step == 'D') in.down |= KEY_DOWN;
        if (in.step == 'R') in.down |= KEY_RIGHT;
        if (in.step == 'Y') in.down |= KEY_Y;
        if (in.step == 'B') in.down |= KEY_B;
        if (in.step == 'X') in.down |= KEY_X;
        return in;
    }
    static Rng rng(1);
    static const u32 keys[] = {KEY_A, KEY_RIGHT, KEY_X, KEY_A, KEY_DOWN, KEY_Y};
    if (++frame % 40 == 0) in.down |= keys[rng.below(6)];
    static float walk = 0, turn = 0;
    if (frame % 50 == 0) walk = rng.below(3) - 0.5f, turn = (rng.below(3) - 1.f) * 0.6f;
    in.moveY = walk;
    in.lookX = turn;
#endif
    return in;
}

int main() {
    osSetSpeedupEnable(true); // New 3DS: full processor speed
    setLanguage(consoleLanguage());
    gfxInitDefault();
    gfxSet3D(true);
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
    C2D_Prepare();
    initText();
    C3D_RenderTarget* left = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    C3D_RenderTarget* right = C2D_CreateScreenTarget(GFX_TOP, GFX_RIGHT);
    C3D_RenderTarget* bottom = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);

    const bool cStick = R_SUCCEEDED(irrstInit()); // missing on older 3DS models
    audio::init(); // before the assets: without sound, the effects are not loaded

    {
        std::unique_ptr<Assets> assets;
        std::unique_ptr<Progress> progress;
        std::unique_ptr<BattleScreen> battle;
        std::unique_ptr<RoomScreen> room;
        std::string error;
        bool title = false;
        float titleTime = 0;
        auto save = [&] { writeSave(progress->save()); };
        auto enterRoom = [&](const Progress::Reward* last) {
            battle.reset();
            room = std::make_unique<RoomScreen>(*assets, *progress, last, svcGetSystemTick(), save);
        };
        auto loadAssets = [&] {
            assets = std::make_unique<Assets>();
            if (!assets->load(error)) return;
            progress = std::make_unique<Progress>(assets->campaign());
            std::string text;
            if (readSave(text) && !progress->load(text)) setAsideSave();
            title = assets->animation("title") && assets->hasImage("logo");
            enterRoom(nullptr);
        };
        loadAssets();

        u64 last = osGetTime();
#ifdef AUTOTEST
        const u64 start = last;
#endif
        while (aptMainLoop()) {
            const Input in = readInput(cStick);
            if (in.down & KEY_START) break;
            const u64 now = osGetTime();
            const float dt = std::min<u64>(now - last, 100) / 1000.f;
            last = now;

            if (!room && !battle) {
                if (in.down & KEY_A) loadAssets();
            } else if (title) {
                titleTime += dt;
                if ((in.down & KEY_A) || in.touched) {
                    title = false;
                    assets->play("confirm");
                }
#ifdef AUTOTEST
                if (in.step == 'T') title = false;
#endif
            } else if (battle) {
                battle->update(in, dt);
                if (battle->done()) {
                    Rng rng(svcGetSystemTick());
                    const Progress::Reward reward = progress->finishBattle(battle->won(), battle->drunk(), rng);
                    save();
                    enterRoom(&reward);
                }
            } else {
#ifdef AUTOTEST
                if (in.step >= '0' && in.step <= '9') room->visit(in.step - '0');
                if (in.step == 'W') {
                    Rng rng(3);
                    const Progress::Reward reward = progress->finishBattle(true, 40, rng);
                    enterRoom(&reward);
                }
#endif
                room->update(in, dt);
                if (room->done()) {
                    room.reset();
                    battle = std::make_unique<BattleScreen>(*assets, progress->battleSettings(assets->content().settings), svcGetSystemTick());
                }
            }

            // Music of the current screen. The bar's plays before and after the battles.
            if (assets) assets->music(title ? "title" : battle ? battle->music() : room ? "bar" : "");

            const float slider = osGet3DSliderState();
            C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
            beginText();
            auto drawEye = [&](C3D_RenderTarget* target, float eye) {
                C2D_TargetClear(target, kInk);
                C2D_SceneBegin(target);
                if (title) drawTitle(*assets, titleTime, eye, true);
                else if (battle) battle->drawTop(target, eye);
                else if (room) room->drawTop(eye);
                else drawError(error, true);
            };
            drawEye(left, -slider);
            if (slider > 0) drawEye(right, slider);
            C2D_TargetClear(bottom, kInk);
            C2D_SceneBegin(bottom);
            if (title) drawTitle(*assets, titleTime, 0, false);
            else if (battle) battle->drawBottom();
            else if (room) room->drawBottom();
            else drawError(error, false);
            C3D_FrameEnd(0);
#ifdef AUTOTEST
            static int drawn = 0;
            if (++drawn % 60 == 0) {
                if (FILE* log = std::fopen("sdmc:/3ds/pukey-3ds/autotest.log", "a")) {
                    std::fprintf(log, "%d frames, %llu ms, %lu KB free, %s\n", drawn, osGetTime() - start, linearSpaceFree() / 1024,
                                 battle ? "battle" : room ? "room" : error.c_str());
                    std::fclose(log);
                }
            }
#endif
        }
    }

    audio::exit(); // after the assets, which free their sounds
    if (cStick) irrstExit();
    exitText();
    C2D_Fini();
    C3D_Fini();
    gfxExit();
}
