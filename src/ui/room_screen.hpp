#pragma once
#include "../core/progress.hpp"
#include "../platform/assets.hpp"
#include "draw.hpp"
#include "input.hpp"

#include <deque>
#include <functional>
#include <string>
#include <vector>

// The bar room, between two battles: walk around, talk to Femme and swallow souls.
// Without a 3D room in the pack, the spots are offered in a list.
class RoomScreen {
public:
    // last: result of the battle that just ended, nullptr at the start of the game.
    RoomScreen(const Assets& assets, Progress& progress, const Progress::Reward* last, uint64_t seed, std::function<void()> save);

    void update(const Input& in, float dt);
    void drawTop(float eye) const;
    void drawBottom() const;
    bool done() const { return done_; } // the player wants to challenge Femme
#ifdef AUTOTEST
    void visit(int target); // stands in front of a spot
#endif

private:
    enum class Do { Nothing, Leave, AskFam, Fight, Drink, Swallow };
    struct Line { std::string who, text; };
    struct Choice { std::string label; Do then; };
    struct Target { enum Kind { Fam, Soul, Door } kind; int index; float x, y, z; std::string label; };

    std::string text(const std::string& key, const std::string& fallback) const { return assets_.texts().get(key, fallback); }
    std::string anyOf(std::vector<std::string> keys, const std::string& fallback);
    const Soul& soul(int hidden) const { return assets_.campaign().souls[progress_.hidden()[hidden].soul]; }
    static std::string animationOf(const Soul& soul);
    void listTargets();
    int nearest() const; // spot within reach and in front, -1 otherwise
    void walk(const Input& in, float dt);
    void use(int target);
    void askFam();
    void perform(Do action);
    void serve();
    void takeGlass(int index);
    void chat();
    void updateGlasses(const Input& in);
    void next();
    void setPose(const std::string& pose, bool loops);
    bool talking() const { return !lines_.empty() || !choices_.empty(); }
    Rect choiceRect(int index) const;
    Rect targetRect(int index) const;
    void drawMap() const;
    void drawCards() const;
    void drawOwned(float eye) const;
    void drawGlassChoice() const;

    const Assets& assets_;
    Progress& progress_;
    const Room* room_;
    std::function<void()> save_;
    Rng rng_;
    Camera camera_;
    std::vector<Target> targets_;
    std::deque<Line> lines_;
    std::vector<Choice> choices_;
    std::vector<GlassView> glasses_; // the shared drink, on the counter; empty: none
    int served_ = -1;         // the drink in all three glasses, -1: none
    bool toasting_ = false;   // glass chosen: the toast, then Femme drinks, before the chat
    Do after_ = Do::Nothing;  // once the last line has been read
    int current_ = -1;        // spot of the current conversation
    int cursor_ = 0;
    int card_ = 0;
    int lastX_ = -1, lastY_ = -1; // stylus, to turn the head
    bool atCounter_ = false;  // seated in front of Femme
    bool cards_ = false;      // card menu open
    bool done_ = false;
    std::string pose_ = "fam_idle";
    std::string nextPose_;
    bool poseLoops_ = true;
    float poseTime_ = 0, time_ = 0;
};
