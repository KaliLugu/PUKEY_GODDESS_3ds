#include "battle_screen.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {

constexpr int kCardsShown = 5;
constexpr Rect kConfirm{8, 204, 148, 30};
constexpr Rect kPass{164, 204, 148, 30};

std::string explain(ActionResult r) {
    switch (r) {
    case ActionResult::NotEnoughTp: return tr(Str::NotEnoughTp);
    case ActionResult::NotDrunkEnough: return tr(Str::NotDrunkEnough);
    case ActionResult::NoEffect: return tr(Str::NoEffect);
    case ActionResult::BadIndex: return tr(Str::GlassUnavailable);
    default: return "";
    }
}

std::string cardMovie(const Card& c) {
    char name[24];
    std::snprintf(name, sizeof name, "card_%03d", c.id);
    return name;
}

} // namespace

static Content with(Content content, const Settings& settings) {
    content.settings = settings;
    return content;
}

BattleScreen::BattleScreen(const Assets& assets, const Settings& settings, uint64_t seed)
    : assets_(assets), content_(with(assets.content(), settings)), battle_(content_, seed) {
    for (int i = 0; i < 2; ++i) gauge_[i] = view_.alcohol[i] = settings.startAlcohol;
    view_.tp = battle_.tp();
    view_.coins = battle_.coins();
    collect();
}

void BattleScreen::collect() {
    for (const Event& e : battle_.takeEvents()) events_.push_back(e);
}

float BattleScreen::lengthOf(const std::string& animation, float fallback) const {
    const Animation* a = assets_.animation(animation);
    return a ? a->length() : fallback;
}

void BattleScreen::setPose(const std::string& pose, bool loops) {
    view_.pose = pose;
    view_.poseLoops = loops;
    poseTime_ = 0;
}

// Video over the whole scene, if the pack has it: the next event waits for its end.
void BattleScreen::showMovie(const std::string& name) {
    if (!assets_.animation(name)) return;
    view_.movie = name;
    movieTime_ = 0;
    timer_ = lengthOf(name, timer_);
}

// Idle: Fam's attitude changes from half of her limit. Sober, she blinks every third loop.
void BattleScreen::idle() {
    static const char* const calm[] = {"fam_idle", "fam_idle", "fam_idle_2"};
    const bool drunk = view_.alcohol[1] * 2 >= battle_.bartender().max;
    setPose(drunk && assets_.animation("fam_drunk") ? "fam_drunk" : calm[idleTurn_++ % 3], true);
    if (!assets_.animation(view_.pose)) view_.pose = "fam_idle";
}

void BattleScreen::play(const Event& e) {
    const bool player = e.who == Who::Player;
    std::string& msg = view_.message;
    timer_ = 0.7f;
    view_.movie.clear();
    switch (e.type) {
    case Event::TurnStarted:
        view_.turn = e.a;
        idle();
        view_.glasses.clear();
        msg = tr(Str::Turn, e.a);
        break;
    case Event::RuleStarted:
        view_.rule = e.a;
        view_.ruleTurns = content_.rules[e.a].turns;
        msg = tr(Str::RuleStarts, {content_.rules[e.a].name});
        timer_ = 1.4f;
        break;
    case Event::RuleEnded:
        view_.rule = -1;
        msg = tr(Str::RuleEnds, {content_.rules[e.a].name});
        break;
    case Event::CardDrawn:
        view_.hand.push_back(e.a);
        msg = tr(Str::YouDraw, {content_.cards[e.a].name});
        timer_ = 0.4f;
        assets_.play("card_draw");
        break;
    case Event::GlassesDealt:
        view_.glasses.assign(e.a, {});
        msg = tr(Str::GlassesServed);
        assets_.play("glasses");
        break;
    case Event::CardPlayed: {
        const auto it = std::find(view_.hand.begin(), view_.hand.end(), e.a);
        if (it != view_.hand.end()) view_.hand.erase(it);
        msg = tr(Str::YouPlay, {content_.cards[e.a].name});
        showMovie(cardMovie(content_.cards[e.a]));
        assets_.play("card_play");
        break;
    }
    case Event::GlassRevealed:
        view_.glasses[e.a].drink = e.b;
        msg = tr(Str::GlassHolds, {std::to_string(e.a + 1), content_.drinks[e.b].name});
        timer_ = 1.0f;
        assets_.play("reveal");
        break;
    case Event::GlassTaken: // Femme takes hers last, for the toast
        view_.glasses[e.a].takenBy = e.who;
        if (!player && assets_.animation("fam_toast")) {
            setPose("fam_toast", false);
            timer_ = lengthOf("fam_toast", timer_);
        }
        msg = tr(player ? Str::YouTakeGlass : Str::FamTakesGlass, e.a + 1);
        assets_.play(player ? "glass_take" : "cheers");
        break;
    case Event::Drank:
        view_.glasses[e.b].drink = e.a;
        timer_ = 1.1f;
        if (!player) {
            setPose("fam_drink", false);
            timer_ = lengthOf("fam_drink", timer_);
        }
        msg = tr(player ? Str::YouDrink : Str::FamDrinks, {content_.drinks[e.a].name});
        assets_.play("drink");
        break;
    case Event::AlcoholChanged:
        view_.alcohol[player ? 0 : 1] = e.b;
        msg = tr(Str::AlcoholChanges, {player ? tr(Str::You) : "Femme", std::to_string(e.a), std::to_string(e.b)});
        break;
    case Event::TpChanged:
        view_.tp = e.b;
        timer_ = 0.2f;
        break;
    case Event::Halved:
        msg = tr(Str::Halved);
        timer_ = 1.1f;
        break;
    case Event::CoinFlipped:
        view_.coins--;
        msg = tr(e.a ? Str::CoinWon : Str::CoinLost);
        timer_ = 1.8f;
        assets_.play("coin");
        break;
    case Event::BattleEnded:
        msg = tr(player ? Str::Victory : Str::Defeat);
        ended_ = true;
        if (player) { // she throws up, in one of her ways, before the result, then stays on the last frame
            setPose(assets_.variant("fam_lose"), false);
            timer_ = lengthOf(view_.pose, timer_);
            assets_.play("fam_puke");
        } else { // the player throws up over the scene, she gloats in a loop
            setPose("fam_win", true);
            showMovie("player_puke");
            assets_.play("player_puke");
        }
        break;
    }
}

// End of playback: the view matches the engine's exact state.
void BattleScreen::sync() {
    if (battle_.over()) return;
    view_.tp = battle_.tp();
    view_.coins = battle_.coins();
    view_.rule = battle_.activeRule();
    view_.ruleTurns = battle_.ruleTurnsLeft();
    view_.hand = battle_.hand();
    view_.glasses.clear();
    for (const Glass& g : battle_.glasses()) view_.glasses.push_back({g.known ? g.drink : -1, g.takenBy});
    cursor_ = std::clamp(cursor_, 0, std::max(0, itemCount() - 1));
    if (battle_.phase() == Phase::SelectGlass) // skips the glasses already taken
        for (int i = 0; i < itemCount() && view_.glasses[cursor_].takenBy != Who::Nobody; ++i)
            cursor_ = (cursor_ + 1) % itemCount();
    if (battle_.phase() == Phase::SelectTrick) view_.message = tr(Str::PlayOrPass);
    else view_.message = tr(battle_.picksLeft() > 1 ? Str::PickGlasses : Str::PickGlass);
}

int BattleScreen::itemCount() const {
    return static_cast<int>(choosingGlass() ? view_.glasses.size() : view_.hand.size());
}

Rect BattleScreen::itemRect(int index) const {
    if (choosingGlass()) return glassRect(index, itemCount());
    // Sliding window, so that the selected card is always visible.
    const int first = std::max(0, cursor_ - kCardsShown + 1);
    return {6.f + (index - first) * 62, 36, 54, 95};
}

void BattleScreen::act(ActionResult r) {
    if (r != ActionResult::Ok) {
        view_.message = explain(r);
        assets_.play("cancel");
        return;
    }
    targeting_ = false;
    collect();
    if (events_.empty()) sync();
}

void BattleScreen::confirm() {
    if (itemCount() == 0) return;
    if (targeting_) {
        act(battle_.playCard(card_, cursor_));
    } else if (battle_.phase() == Phase::SelectGlass) {
        act(battle_.selectGlass(cursor_));
    } else if (content_.cards[view_.hand[cursor_]].op == CardOp::RevealGlass) {
        // Checks the cost before asking for a target.
        const ActionResult r = battle_.canPlayCard(cursor_, 0);
        if (r != ActionResult::Ok && r != ActionResult::NoEffect) return act(r);
        card_ = cursor_;
        cursor_ = 0;
        targeting_ = true;
        view_.message = tr(Str::WhichGlass);
        assets_.play("confirm");
    } else {
        act(battle_.playCard(cursor_));
    }
}

void BattleScreen::pass() {
    if (targeting_) {
        targeting_ = false;
        cursor_ = card_;
        sync();
        assets_.play("cancel");
    } else if (battle_.phase() == Phase::SelectTrick) {
        cursor_ = 0;
        assets_.play("confirm");
        act(battle_.endTricks());
    }
}

void BattleScreen::update(const Input& in, float dt) {
    for (int i = 0; i < 2; ++i) gauge_[i] += (view_.alcohol[i] - gauge_[i]) * std::min(1.f, dt * 8);
    time_ += dt;
    poseTime_ += dt;
    movieTime_ += dt;
    // A finished idle animation gives way to another one.
    if (view_.pose.rfind("fam_idle", 0) == 0 && poseTime_ > lengthOf(view_.pose, 1e9f)) idle();

    const bool ok = in.down & KEY_A;
    if (!waiting()) {
        // A or a touch skips to the next event.
        timer_ -= ok || in.touched ? timer_ : dt;
        if (timer_ > 0) return;
        if (events_.empty()) {
            view_.movie.clear();
            sync();
            if (battle_.over()) { // the result shows; when the player has lost, Femme appears again and laughs
                assets_.play(won() ? "win" : "lose");
                if (!won()) assets_.play("fam_laugh");
            }
        } else {
            play(events_.front());
            events_.pop_front();
        }
        return;
    }
    if (battle_.over()) {
        done_ = ok || in.touched;
        if (done_) assets_.play("confirm");
        return;
    }

    const int count = itemCount();
    if (count > 0) {
        const int before = cursor_;
        if (in.down & KEY_LEFT) cursor_ = (cursor_ + count - 1) % count;
        if (in.down & KEY_RIGHT) cursor_ = (cursor_ + 1) % count;
        if (cursor_ != before) assets_.play("cursor");
    }
    if (ok) return confirm();
    if ((in.down & KEY_X) || (targeting_ && (in.down & KEY_B))) return pass();
    if (!in.touched) return;
    if (kConfirm.contains(in.x, in.y)) return confirm();
    if (kPass.contains(in.x, in.y)) return pass();
    for (int i = 0; i < count; ++i) {
        if (!itemRect(i).contains(in.x, in.y)) continue;
        if (i == cursor_) return confirm(); // second touch: confirms
        cursor_ = i;
        assets_.play("cursor");
        return;
    }
}

void BattleScreen::drawGauge(float x, const std::string& name, int who) const {
    const int max = who == 0 ? battle_.player().max : battle_.bartender().max;
    const float ratio = std::clamp(gauge_[who] / max, 0.f, 1.f);
    drawBox({x, 6, 116, 34}, kInk);
    drawText(name, x + 6, 7, 0.5f, kWhite);
    drawText(std::to_string(static_cast<int>(std::lround(gauge_[who]))) + "/" + std::to_string(max), x + 110, 7,
             0.5f, kWhite, C2D_AlignRight);
    drawBox({x + 6, 26, 104, 9}, kPanel);
    drawBox({x + 6, 26, 104 * ratio, 9}, ratio > 0.7f ? kRed : kGold);
}

// Drunk effect: starts at a third of the player's limit, strongest just before defeat.
float BattleScreen::drunkenness() const {
    return std::clamp((gauge_[0] / battle_.player().max - 0.33f) / 0.6f, 0.f, 1.f);
}

void BattleScreen::drawTop(C3D_RenderTarget* target, float eye) const {
    const float level = drunkenness();
    const bool warped = level > 0 && drunk_.begin();
    drawScene(eye);
    if (warped) drunk_.end(target, level, time_, eye > 0);

    // Texts and gauges always stay readable.
    drawGauge(6 - eye, tr(Str::You), 0);
    drawGauge(278 - eye, "Femme", 1);
    drawBox({20 - eye, 212, 360, 24}, kInk);
    drawText(view_.message, 200 - eye, 214, 0.6f, kWhite, C2D_AlignCenter);
}

void BattleScreen::drawScene(float eye) const {
    drawCounter(assets_, view_.pose, poseTime_, view_.poseLoops, eye, time_);
    drawGlasses(assets_, view_.glasses);
    if (!view_.movie.empty()) drawFrame(*assets_.animation(view_.movie), movieTime_, false, {0 - eye, 0, 400, 240});
}

std::string BattleScreen::cardText(const Card& c) const {
    const int active = battle_.cardLevel(c), level = std::max(1, active);
    const int value = c.value[level - 1], second = c.second[level - 1];
    std::string s;
    switch (c.op) {
    case CardOp::RevealGlass:
        s = tr(Str::CardReveal);
        if (value > 0) s += tr(Str::CardRevealMore, value);
        break;
    case CardOp::LowerAlcohol: s = tr(Str::CardLower, value, second); break;
    case CardOp::ExtraPick:
        s = tr(Str::CardExtra, value);
        if (second > 0) s += tr(Str::CardExtraHalf, second);
        break;
    }
    if (active == 0) return s + "\n" + tr(Str::NeedsDrunk, battle_.required(c, 1));
    if (active < content_.settings.cardLevel)
        s += "\n" + tr(Str::NextLevelAt, active + 1, battle_.required(c, active + 1));
    return s;
}

void BattleScreen::drawBottom() const {
    drawBox({0, 0, 320, 28}, kPanel);
    drawText(tr(Str::Turn, view_.turn), 8, 5, 0.55f, kWhite);
    if (content_.settings.maxTp > 0) drawText("TP " + std::to_string(view_.tp), 92, 5, 0.55f, kGold);
    if (content_.settings.coins > 0) drawText(tr(Str::BattleCoins, view_.coins), 150, 5, 0.55f, kWhite);
    if (view_.rule >= 0)
        drawText(content_.rules[view_.rule].name + " (" + std::to_string(view_.ruleTurns) + ")", 312, 5, 0.55f, kRed,
                 C2D_AlignRight);

    const bool active = waiting();
    if (active && battle_.over()) {
        drawText(view_.message, 160, 80, 1.2f, kGold, C2D_AlignCenter);
        drawText(tr(Str::Continue), 160, 130, 0.6f, kWhite, C2D_AlignCenter);
        drawText(tr(Str::Quit), 160, 152, 0.6f, kGrey, C2D_AlignCenter);
        return;
    }

    std::string help;
    for (int i = 0; i < itemCount(); ++i) {
        const Rect r = itemRect(i);
        if (r.x < 0 || r.x + r.w > 320) continue;
        const bool selected = active && i == cursor_;
        if (selected) drawBox({r.x - 3, r.y - 3, r.w + 6, r.h + 6}, kGold);
        const float opacity = active ? 1.f : 0.5f;
        if (choosingGlass()) {
            const GlassView& g = view_.glasses[i];
            drawImageFit(g.drink < 0 ? assets_.image("glass_hidden") : assets_.drink(g.drink), r,
                      g.takenBy == Who::Nobody ? opacity : 0.25f);
            drawText(std::to_string(i + 1), r.x + r.w / 2, r.y + r.h + 4, 0.55f, kWhite, C2D_AlignCenter);
            if (selected && g.drink < 0) help = tr(Str::UnknownContent);
            if (selected && g.drink >= 0) {
                const Drink& d = content_.drinks[g.drink];
                help = tr(Str::DrinkInfo, {d.name, std::to_string(d.alcohol)});
                if (d.tp > 0) help += ", TP +" + std::to_string(d.tp);
            }
        } else {
            const Card& c = content_.cards[view_.hand[i]];
            drawImageFit(assets_.card(view_.hand[i]), r, battle_.cardLevel(c) > 0 ? opacity : 0.45f);
            if (c.cost > 0) drawText(std::to_string(c.cost), r.x + 6, r.y + 4, 0.55f, kGold);
            if (selected) help = c.name + " " + tr(Str::ShortLevel, std::max(1, battle_.cardLevel(c))) + (c.cost > 0 ? " (" + std::to_string(c.cost) + " TP)" : "") + "\n" + cardText(c);
        }
    }
    if (!active) {
        drawText(tr(Str::SpeedUp), 160, 212, 0.5f, kGrey, C2D_AlignCenter);
        return;
    }
    if (itemCount() == 0) help = tr(Str::NoCards);
    drawText(help, 160, choosingGlass() ? 160 : 136, 0.55f, kWhite, C2D_AlignCenter, 304);
    drawButton(kConfirm, tr(choosingGlass() ? Str::ChooseButton : Str::PlayButton), itemCount() > 0);
    if (targeting_) drawButton(kPass, tr(Str::CancelButton));
    else if (battle_.phase() == Phase::SelectTrick) drawButton(kPass, tr(Str::PassButton));
}
