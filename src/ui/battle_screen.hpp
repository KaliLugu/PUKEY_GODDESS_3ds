#pragma once
#include "../core/battle.hpp"
#include "../platform/assets.hpp"
#include "../platform/drunk.hpp"
#include "draw.hpp"
#include "input.hpp"

#include <deque>
#include <string>
#include <vector>

// Displays a battle. The engine computes everything at once: this screen replays its events
// one by one on its own copy of the state (View), then hands control back to the player.
class BattleScreen {
public:
    BattleScreen(const Assets& assets, const Settings& settings, uint64_t seed);

    void update(const Input& in, float dt);
    void drawTop(C3D_RenderTarget* target, float eye) const; // eye: stereo offset, 0 = no 3D
    void drawBottom() const;
    bool done() const { return done_; } // the battle is over and the player wants to continue
    bool won() const { return battle_.phase() == Phase::Won; }
    int drunk() const { return battle_.drunk(); }
    const char* music() const { return ended_ ? "" : "battle"; } // silence after the last glass: her or your defeat

private:
    struct View {
        int turn = 0, tp = 0, coins = 0, rule = -1, ruleTurns = 0;
        int alcohol[2] = {0, 0};
        std::vector<GlassView> glasses;
        std::vector<int> hand;
        std::string pose = "fam_idle";
        bool poseLoops = true;
        std::string movie; // video over the scene (card played, player throwing up), empty: none
        std::string message;
    };

    void play(const Event& e);
    void setPose(const std::string& pose, bool loops);
    void showMovie(const std::string& name);
    void idle();
    float lengthOf(const std::string& animation, float fallback) const;
    void sync();
    void collect();
    void act(ActionResult r);
    void confirm();
    void pass();
    bool waiting() const { return events_.empty() && timer_ <= 0; }
    bool choosingGlass() const { return targeting_ || battle_.phase() == Phase::SelectGlass; }
    int itemCount() const;
    Rect itemRect(int index) const;
    std::string cardText(const Card& c) const;
    float drunkenness() const;
    void drawScene(float eye) const;
    void drawGauge(float x, const std::string& name, int who) const;

    const Assets& assets_;
    const Content content_; // with the settings of this game
    Battle battle_;
    View view_;
    std::deque<Event> events_;
    mutable Drunk drunk_;
    float time_ = 0;
    float timer_ = 0;
    float poseTime_ = 0;
    float movieTime_ = 0;
    int idleTurn_ = 0;
    float gauge_[2] = {0, 0}; // displayed alcohol, animated
    int cursor_ = 0;
    int card_ = 0;           // card waiting for a target glass
    bool targeting_ = false;
    bool ended_ = false;     // the end of the battle is being played
    bool done_ = false;
};
