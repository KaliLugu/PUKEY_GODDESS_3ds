#include "room_screen.hpp"

#include <algorithm>
#include <cmath>

namespace {

constexpr float kSpeed = 280;     // cm/s, as in the game
constexpr float kTurn = 2.2f;     // radians/s
constexpr float kReach = 200;     // distance to interact
constexpr float kPi = 3.14159265f;
constexpr Rect kCardsButton{8, 206, 148, 30};
constexpr Rect kActButton{164, 206, 148, 30};
constexpr Rect kMapArea{0, 30, 320, 140};

std::string number(int n) { return std::to_string(n); }

} // namespace

RoomScreen::RoomScreen(const Assets& assets, Progress& progress, const Progress::Reward* last, uint64_t seed,
                       std::function<void()> save)
    : assets_(assets), progress_(progress), room_(assets.room()), save_(std::move(save)), rng_(seed) {
    if (room_) camera_.z = room_->eyeHeight();
    listTargets();
    atCounter_ = true;
    after_ = Do::Leave;
    if (last) {
        if (last->won) lines_.push_back({"Femme", anyOf(assets_.texts().keys("BAR_F_START000_"), tr(Str::FamLost))});
        std::string sum = tr(last->won ? Str::WonReward : Str::LostReward, last->coins, last->exp);
        if (last->levels > 0) sum += "\n" + tr(Str::LevelUp, progress_.level(), progress_.maxAlcohol());
        lines_.push_back({"", sum});
        if (last->won && !progress_.hidden().empty())
            lines_.push_back({"", text("SYS_BAR_SEARCHSTART", tr(Str::SoulsAppeared))});
    }
    lines_.push_back({"Femme", anyOf(assets_.texts().keys("BAR_F_START010_"), tr(Str::FamWaits))});
}

std::string RoomScreen::anyOf(std::vector<std::string> keys, const std::string& fallback) {
    return keys.empty() ? fallback : assets_.texts().get(keys[rng_.below(keys.size())], fallback);
}

std::string RoomScreen::animationOf(const Soul& s) {
    return s.effect == SoulEffect::CardLevel ? "soul_card" : s.effect == SoulEffect::MaxAlcohol ? "soul_strength" : "soul_passing";
}

void RoomScreen::setPose(const std::string& pose, bool loops) {
    pose_ = pose;
    poseLoops_ = loops;
    poseTime_ = 0;
}

void RoomScreen::listTargets() {
    targets_.clear();
    targets_.push_back({Target::Fam, 0, room_ ? room_->famX() : 0, room_ ? room_->famY() : 0, 150, text("SYS_BAR_FEMME", tr(Str::TalkToFam))});
    const Campaign& c = assets_.campaign();
    for (size_t i = 0; i < progress_.hidden().size(); ++i) {
        const int place = progress_.hidden()[i].place;
        Place p = place >= 0 ? c.places[place] : Place{-150.f + 150 * i, 40, 120};
        if (room_) { // slightly in front of the wall or furniture, towards the walkable area
            float best = 1e9f, bx = 0, by = 0;
            for (float y = -400; y < 130; y += 10)
                for (float x = -430; x < 420; x += 10)
                    if (room_->free(x, y) && std::hypot(x - p.x, y - p.y) < best) best = std::hypot(x - p.x, y - p.y), bx = x, by = y;
            const float pull = best > 1 && best < 1e8f ? std::min(30.f, best) / best : 0;
            p.x += (bx - p.x) * pull;
            p.y += (by - p.y) * pull;
        }
        targets_.push_back({Target::Soul, static_cast<int>(i), p.x, p.y, p.z, text(soul(i).id + "_NAME", tr(Str::WanderingSoul))});
    }
    if (!room_) return;
    for (size_t i = 0; i < c.doors.size(); ++i)
        targets_.push_back({Target::Door, static_cast<int>(i), c.doors[i].at.x, c.doors[i].at.y, c.doors[i].at.z, tr(Str::LookAtDoor)});
}

int RoomScreen::nearest() const {
    int found = -1;
    float best = 0.8f; // about 37 degrees on each side
    for (size_t i = 0; i < targets_.size(); ++i) {
        const float dx = targets_[i].x - camera_.x, dy = targets_[i].y - camera_.y, d = std::hypot(dx, dy);
        const float reach = targets_[i].kind == Target::Fam ? kReach + 100 : kReach;
        const float facing = d < 1 ? 1 : (dx * std::sin(camera_.yaw) - dy * std::cos(camera_.yaw)) / d;
        if (d < reach && facing > best) best = facing, found = static_cast<int>(i);
    }
    return found;
}

void RoomScreen::walk(const Input& in, float dt) {
    float side = in.moveX, ahead = in.moveY, turn = in.lookX, tilt = in.lookY;
    if (in.held & KEY_DUP) ahead = 1;
    if (in.held & KEY_DDOWN) ahead = -1;
    if (in.held & (KEY_DLEFT | KEY_L)) turn = -1;
    if (in.held & (KEY_DRIGHT | KEY_R)) turn = 1;
    camera_.yaw += turn * kTurn * dt;
    camera_.pitch += tilt * kTurn * 0.6f * dt;
    if (in.touching && kMapArea.contains(in.x, in.y)) { // dragging the stylus turns the head
        if (lastX_ >= 0) {
            camera_.yaw += (in.x - lastX_) * 0.012f;
            camera_.pitch -= (in.y - lastY_) * 0.008f;
        }
        lastX_ = in.x;
        lastY_ = in.y;
    } else {
        lastX_ = -1;
    }
    camera_.yaw = std::remainder(camera_.yaw, 2 * kPi);
    camera_.pitch = std::clamp(camera_.pitch, -0.6f, 0.6f);

    const float length = std::max(1.f, std::hypot(side, ahead)), step = kSpeed * dt / length;
    const float s = std::sin(camera_.yaw), c = std::cos(camera_.yaw);
    const float dx = (side * c + ahead * s) * step, dy = (side * s - ahead * c) * step;
    // In small steps, one axis after the other: slides along the furniture without going through it.
    const int parts = 1 + static_cast<int>(std::max(std::fabs(dx), std::fabs(dy)) / 8);
    for (int i = 0; i < parts; ++i) {
        if (room_->free(camera_.x + dx / parts, camera_.y)) camera_.x += dx / parts;
        if (room_->free(camera_.x, camera_.y + dy / parts)) camera_.y += dy / parts;
    }
}

void RoomScreen::askFam() {
    atCounter_ = true;
    choices_ = {{text("SYS_05BTN_CHO_000", tr(Str::Fight)), Do::Fight}, {text("SYS_05BTN_CHO_010", tr(Str::KeepSearching)), Do::Leave}};
    if (!progress_.drankWithFam()) choices_.push_back({text("SYS_05BTN_CHO_020", tr(Str::ShareDrink)), Do::Drink});
    cursor_ = 0;
}

void RoomScreen::use(int target) {
    if (target < 0) return;
    assets_.play("confirm");
    current_ = target;
    const Target& t = targets_[target];
    if (t.kind == Target::Fam) {
        setPose("fam_idle", true);
        askFam();
    } else if (t.kind == Target::Door) {
        lines_.push_back({"", text(assets_.campaign().doors[t.index].text, tr(Str::DoorClosed))});
        after_ = Do::Leave;
    } else {
        const Soul& s = soul(t.index);
        lines_.push_back({t.label, text(s.id + "_010", tr(Str::SoulOffer))});
        choices_ = {{tr(Str::WithPrice, {text("SYS_05BTN_DRK_SOUL_000", tr(Str::Swallow)), number(s.price)}), Do::Swallow},
                    {text("SYS_05BTN_DRK_SOUL_010", tr(Str::DontSwallow)), Do::Leave}};
        cursor_ = 0;
    }
}

// What the soul changes, in one sentence, when the pack does not have the game's texts.
static std::string effectOf(const Soul& s) {
    switch (s.effect) {
    case SoulEffect::CardLevel: return tr(Str::SoulCardLevel, s.value);
    case SoulEffect::MaxAlcohol: return tr(Str::SoulMaxAlcohol, s.value);
    case SoulEffect::NextMax: return tr(Str::SoulNextMax, s.value);
    case SoulEffect::NextCoins: return tr(Str::SoulNextCoins, s.value);
    case SoulEffect::NextCards: return tr(Str::SoulNextCards, s.value);
    }
    return "";
}

void RoomScreen::perform(Do action) {
    choices_.clear();
    after_ = Do::Nothing;
    switch (action) {
    case Do::Nothing: break;
    case Do::Leave:
        atCounter_ = false;
        cursor_ = 0;
        break;
    case Do::AskFam: askFam(); break;
    case Do::Fight:
        if (current_ >= 0) { // her lines before a battle, then off we go
            current_ = -1;
            std::vector<std::string> keys = assets_.texts().keys("BAR_F_NEXTBATTLE_PHASE000_0"); // the next ones are about the bedroom
            lines_.push_back({"Femme", anyOf(keys, tr(Str::LetsDrink))});
            after_ = Do::Fight;
        } else {
            done_ = true;
        }
        break;
    case Do::Drink: serve(); break;
    case Do::Swallow: {
        const int index = targets_[current_].index;
        const Soul s = soul(index);
        const std::string name = targets_[current_].label;
        if (progress_.swallow(index) == SwallowResult::Ok) {
            lines_.push_back({name, text(s.id + "_020", tr(Str::SoulAccept))});
            lines_.push_back({"", text(s.id + "_TEXT", effectOf(s))});
            save_();
            listTargets();
            assets_.play("soul");
        } else {
            lines_.push_back({"", tr(Str::MissingCoins, s.price - progress_.coins())});
            assets_.play("cancel");
        }
        after_ = Do::Leave;
        break;
    }
    }
}

// The shared drink: three glasses, as in a duel, but all of the weakest drink, worth 1 intoxication in the game.
// The choice changes nothing.
void RoomScreen::serve() {
    const std::vector<Drink>& drinks = assets_.content().drinks;
    served_ = -1;
    for (size_t i = 0; i < drinks.size(); ++i)
        if (drinks[i].alcohol > 0 && (served_ < 0 || drinks[i].alcohol < drinks[served_].alcohol)) served_ = static_cast<int>(i);
    glasses_.assign(3, {});
    cursor_ = 0;
    assets_.play("glasses");
}

// The player takes a glass, Femme one of the other two, and they drink together.
void RoomScreen::takeGlass(int index) {
    progress_.drinkWithFam();
    save_();
    int hers = static_cast<int>(rng_.below(glasses_.size() - 1));
    if (hers >= index) ++hers;
    glasses_[index] = {served_, Who::Player};
    glasses_[hers] = {served_, Who::Bartender};
    toasting_ = true;
    assets_.play("glass_take");
    assets_.play("cheers");
    setPose("fam_toast", false);
    nextPose_ = "fam_drink";
}

// After the toast: a conversation among those of the current chapter, then Femme's choices again.
void RoomScreen::chat() {
    toasting_ = false;
    glasses_.clear();
    const std::string chapter = "BAR_TALK_PHASE0" + number(std::min(progress_.nextRound().level, 4) - 1) + "0_";
    std::vector<std::string> keys = assets_.texts().keys(chapter), first;
    for (const std::string& k : keys) if (k.size() > 4 && k.compare(k.size() - 4, 4, "_000") == 0) first.push_back(k);
    if (first.empty()) {
        lines_.push_back({"Femme", tr(Str::Cheers)});
    } else {
        const std::string start = first[rng_.below(first.size())];
        for (const std::string& k : assets_.texts().keys(start.substr(0, start.size() - 3))) lines_.push_back({"Femme", text(k, "")});
    }
    lines_.push_back({"", tr(Str::BothStartDrunk)});
    after_ = Do::AskFam;
}

// The choice of glass, then the toast, until Femme has drunk: A or a touch skips it.
void RoomScreen::updateGlasses(const Input& in) {
    if (toasting_) {
        if (poseLoops_ || (in.down & KEY_A) || in.touched) chat();
        return;
    }
    const int count = static_cast<int>(glasses_.size()), before = cursor_;
    if (in.down & KEY_LEFT) cursor_ = (cursor_ + count - 1) % count;
    if (in.down & KEY_RIGHT) cursor_ = (cursor_ + 1) % count;
    int chosen = (in.down & KEY_A) || (in.touched && kCardsButton.contains(in.x, in.y)) ? cursor_ : -1;
    for (int i = 0; in.touched && i < count; ++i) {
        if (!glassRect(i, count).contains(in.x, in.y)) continue;
        if (i == cursor_) chosen = i; // second touch: confirms
        else cursor_ = i;
    }
    if (cursor_ != before) assets_.play("cursor");
    if ((in.down & KEY_B) || (in.touched && kActButton.contains(in.x, in.y))) {
        glasses_.clear();
        assets_.play("cancel");
        askFam();
    } else if (chosen >= 0) {
        takeGlass(chosen);
    }
}

void RoomScreen::next() {
    lines_.pop_front();
    if (lines_.empty() && choices_.empty()) perform(after_);
}

Rect RoomScreen::choiceRect(int i) const { return {12, 64.f + 46 * i, 296, 38}; }
Rect RoomScreen::targetRect(int i) const { return {12, 36.f + 32 * i, 296, 28}; }

void RoomScreen::update(const Input& in, float dt) {
    time_ += dt;
    poseTime_ += dt;
    if (!poseLoops_) {
        const Animation* a = assets_.animation(pose_);
        if (poseTime_ > (a ? a->length() : 1.2f)) {
            if (nextPose_.empty()) setPose("fam_idle", true);
            else setPose(nextPose_, false);
            if (nextPose_ == "fam_drink") assets_.play("drink");
            nextPose_.clear();
        }
    }
    const bool ok = in.down & KEY_A;
    // Up and down in a list, with the cursor's sound.
    auto move = [&](int& cursor, int count) {
        const int before = cursor;
        if (in.down & KEY_UP) cursor = (cursor + count - 1) % count;
        if (in.down & KEY_DOWN) cursor = (cursor + 1) % count;
        if (cursor != before) assets_.play("cursor");
    };

    if (cards_) {
        const int count = static_cast<int>(assets_.content().cards.size());
        if (count > 0) {
            const int before = card_;
            if (in.down & KEY_LEFT) card_ = (card_ + count - 1) % count;
            if ((in.down & KEY_RIGHT) || (in.touched && in.y < 200)) card_ = (card_ + 1) % count;
            if (card_ != before) assets_.play("cursor");
        }
        if ((in.down & (KEY_B | KEY_Y)) || (in.touched && kActButton.contains(in.x, in.y))) {
            cards_ = false;
            assets_.play("cancel");
        }
        return;
    }
    if (!lines_.empty()) {
        if (ok || in.touched) next();
        return;
    }
    if (!choices_.empty()) {
        const int count = static_cast<int>(choices_.size());
        move(cursor_, count);
        int chosen = ok ? cursor_ : -1;
        for (int i = 0; in.touched && i < count; ++i) if (choiceRect(i).contains(in.x, in.y)) chosen = i;
        if (in.down & KEY_B) {
            assets_.play("cancel");
            return perform(Do::Leave);
        }
        if (chosen >= 0) {
            assets_.play("confirm");
            perform(choices_[chosen].then);
        }
        return;
    }
    if (!glasses_.empty()) return updateGlasses(in);

    if ((in.down & KEY_Y) || (in.touched && kCardsButton.contains(in.x, in.y))) {
        cards_ = true;
        assets_.play("confirm");
        return;
    }
    if (room_) {
        walk(in, dt);
        if (ok || (in.touched && kActButton.contains(in.x, in.y))) use(nearest());
        return;
    }
    const int count = static_cast<int>(targets_.size());
    move(cursor_, count);
    for (int i = 0; in.touched && i < count; ++i) if (targetRect(i).contains(in.x, in.y)) return use(i);
    if (ok || (in.touched && kActButton.contains(in.x, in.y))) use(cursor_);
}

#ifdef AUTOTEST
void RoomScreen::visit(int target) {
    if (!room_ || target >= static_cast<int>(targets_.size())) return;
    const Target& t = targets_[target];
    float best = 1e9f;
    for (float y = -400; y < 130; y += 10)
        for (float x = -430; x < 420; x += 10) {
            const float d = std::fabs(std::hypot(x - t.x, y - t.y) - 130);
            if (room_->free(x, y) && d < best) best = d, camera_.x = x, camera_.y = y;
        }
    camera_.yaw = std::atan2(t.x - camera_.x, camera_.y - t.y);
    camera_.pitch = std::atan2(t.z - camera_.z, std::hypot(t.x - camera_.x, t.y - camera_.y)) * 0.6f;
}
#endif

// Souls already swallowed, next to the card menu.
void RoomScreen::drawOwned(float eye) const {
    drawBox({20, 16, 360, 208}, C2D_Color32(24, 18, 32, 225));
    drawText(tr(Str::SwallowedSouls), 200 - eye, 22, 0.65f, kGold, C2D_AlignCenter);
    if (progress_.owned().empty()) drawText(tr(Str::NoSouls), 200 - eye, 110, 0.5f, kGrey, C2D_AlignCenter);
    int i = 0;
    for (const std::string& id : progress_.owned()) {
        drawText(text(id + "_NAME", tr(Str::WanderingSoul)), (i % 2 ? 206 : 36) - eye, 50.f + 20 * (i / 2), 0.5f, kWhite);
        if (++i == 16) break;
    }
}

void RoomScreen::drawTop(float eye) const {
    if (atCounter_ || !room_) {
        drawCounter(assets_, pose_, poseTime_, poseLoops_, eye, time_);
        drawGlasses(assets_, glasses_);
    } else {
        room_->begin(*assets_.bar(), camera_, eye, time_);
        if (assets_.hasImage("fam_standing")) {
            const C2D_Image fam = assets_.image("fam_standing");
            const float height = 190;
            room_->sprite(fam, room_->famX(), room_->famY(), 0, height * fam.subtex->width / fam.subtex->height, height);
        }
        for (const Target& t : targets_) {
            if (t.kind != Target::Soul) continue;
            const Animation* a = assets_.animation(animationOf(soul(t.index)));
            if (!a) continue;
            const C2D_Image image = a->frames[static_cast<size_t>(time_ * a->fps + t.index * 3) % a->frames.size()];
            const float size = 44, bob = 4 * std::sin(time_ * 2 + t.index);
            room_->sprite(image, t.x, t.y, t.z - size / 2 + bob, size * image.subtex->width / image.subtex->height, size);
        }
        if (const Animation* flame = assets_.animation("flame"))
            for (const Bar::Flame& f : room_->flames())
                room_->sprite(flame->frames[static_cast<size_t>((time_ + f.offset) * flame->fps) % flame->frames.size()], f.x, f.y,
                              f.z - 324 * f.sz, 64 * f.sx, 300 * f.sz);
        room_->end();
    }

    if (cards_) return drawOwned(eye);
    if (!lines_.empty()) {
        const Line& l = lines_.front();
        drawBox({12, 158, 376, 76}, C2D_Color32(24, 18, 32, 225));
        if (!l.who.empty()) {
            drawBox({20 - eye, 146, 180, 20}, kPanel);
            drawText(l.who, 28 - eye, 147, 0.55f, kGold);
        }
        drawText(l.text, 22 - eye, 170, 0.52f, kWhite, 0, 358);
    } else if (!glasses_.empty()) { // as in a duel, under the glasses
        const std::string message = !toasting_ ? tr(Str::PickGlass)
                                    : served_ >= 0 ? tr(Str::YouDrink, {assets_.content().drinks[served_].name}) : "";
        drawBox({20 - eye, 212, 360, 24}, kInk);
        drawText(message, 200 - eye, 214, 0.6f, kWhite, C2D_AlignCenter);
    } else if (choices_.empty() && room_) {
        const int t = nearest();
        if (t < 0) return;
        drawBox({80 - eye, 206, 240, 24}, C2D_Color32(24, 18, 32, 200));
        drawText(tr(Str::ActPrompt, {targets_[t].label}), 200 - eye, 209, 0.55f, kGold, C2D_AlignCenter);
    }
}

void RoomScreen::drawMap() const {
    const float scale = 2, left = 160 - room_->columns() * scale / 2, top = 40;
    for (int row = 0; row < room_->rows(); ++row)
        for (int column = 0; column < room_->columns();) { // one bar per run of identical cells
            const Room::Cell cell = room_->cell(column, row);
            int end = column + 1;
            while (end < room_->columns() && room_->cell(end, row) == cell) ++end;
            if (cell != Room::Nothing)
                drawBox({left + column * scale, top + row * scale, (end - column) * scale, scale}, cell == Room::Free ? kPanel : C2D_Color32(110, 70, 60, 255));
            column = end;
        }
    auto dot = [&](float x, float y, float size, u32 color) {
        drawBox({left + room_->column(x) * scale - size / 2, top + room_->row(y) * scale - size / 2, size, size}, color);
    };
    dot(room_->famX(), room_->famY(), 8, C2D_Color32(240, 120, 170, 255));
    for (const Target& t : targets_) // a soul only appears on the map when close
        if (t.kind == Target::Soul && std::hypot(t.x - camera_.x, t.y - camera_.y) < 260) dot(t.x, t.y, 6, C2D_Color32(110, 230, 220, 255));
    for (int i = 1; i <= 5; ++i) dot(camera_.x + 14 * i * std::sin(camera_.yaw), camera_.y - 14 * i * std::cos(camera_.yaw), 2, kGold);
    dot(camera_.x, camera_.y, 6, kWhite);
}

void RoomScreen::drawCards() const {
    const std::vector<Card>& cards = assets_.content().cards;
    drawBox({0, 0, 320, 28}, kPanel);
    drawText(text("SYS_05BTN_MNU_010", tr(Str::Cards)), 8, 5, 0.55f, kWhite);
    drawText(tr(Str::UnlockedLevel, progress_.cardLevel()), 312, 5, 0.55f, kGold, C2D_AlignRight);
    drawButton(kActButton, tr(Str::CloseButton));
    if (cards.empty()) return;
    const Card& c = cards[card_];
    drawImageFit(assets_.card(card_), {8, 56, 62, 100});
    drawText("< " + number(card_ + 1) + "/" + number(cards.size()) + " >", 39, 162, 0.5f, kGrey, C2D_AlignCenter);
    drawText(c.name, 8, 32, 0.6f, kGold);
    for (int level = 1; level <= 4; ++level) {
        const bool open = level <= progress_.cardLevel();
        const float y = 54.f + 37 * (level - 1);
        drawBox({76, y, 240, 35}, open ? kPanel : C2D_Color32(38, 32, 48, 255));
        drawText(tr(Str::ShortLevel, level), 80, y + 2, 0.42f, open ? kGold : kGrey);
        drawText(open ? tr(Str::AtDrunk, c.required[level - 1]) : tr(Str::Locked), 80, y + 17, 0.36f, open ? kWhite : kGrey);
        std::string what;
        const int v = c.value[level - 1], s = c.second[level - 1];
        if (c.op == CardOp::RevealGlass) what = tr(Str::CardReveal) + (v ? "\n" + tr(Str::MenuRevealMore, v) : "");
        else if (c.op == CardOp::LowerAlcohol) what = tr(Str::MenuLower, v, s);
        else what = tr(Str::MenuExtra) + (s ? "\n" + tr(Str::MenuExtraHalf, s) : "");
        drawText(what, 142, y + 3, 0.45f, open ? kWhite : kGrey);
    }
    if (progress_.cardLevel() < 4) drawText(tr(Str::SwallowCardSouls), 8, 208, 0.42f, kGrey);
}

// The three glasses of the shared drink, offered as in a duel.
void RoomScreen::drawGlassChoice() const {
    const int count = static_cast<int>(glasses_.size());
    for (int i = 0; i < count; ++i) {
        const Rect r = glassRect(i, count);
        const GlassView& g = glasses_[i];
        if (!toasting_ && i == cursor_) drawBox({r.x - 3, r.y - 3, r.w + 6, r.h + 6}, kGold);
        drawImageFit(g.drink < 0 ? assets_.image("glass_hidden") : assets_.drink(g.drink), r,
                     g.takenBy != Who::Nobody ? 0.25f : toasting_ ? 0.5f : 1.f);
        drawText(number(i + 1), r.x + r.w / 2, r.y + r.h + 4, 0.55f, kWhite, C2D_AlignCenter);
    }
    if (toasting_) return drawText(tr(Str::SpeedUp), 160, 212, 0.5f, kGrey, C2D_AlignCenter);
    drawText(tr(Str::DrinkEffect), 160, 160, 0.55f, kWhite, C2D_AlignCenter, 304);
    drawButton(kCardsButton, tr(Str::ChooseButton));
    drawButton(kActButton, tr(Str::CancelButton));
}

void RoomScreen::drawBottom() const {
    if (cards_) return drawCards();
    drawBox({0, 0, 320, 28}, kPanel);
    const int needed = progress_.expNeeded();
    drawText(needed ? tr(Str::Level, progress_.level(), progress_.exp(), needed) : tr(Str::LevelMax, progress_.level()), 8, 5, 0.55f, kWhite);
    drawText(tr(Str::Coins, progress_.coins()), 312, 5, 0.55f, kGold, C2D_AlignRight);

    if (!lines_.empty()) {
        drawText(tr(Str::Continue), 160, 110, 0.55f, kGrey, C2D_AlignCenter);
        return;
    }
    if (!glasses_.empty()) return drawGlassChoice();
    if (!choices_.empty()) {
        for (size_t i = 0; i < choices_.size(); ++i) {
            const Rect r = choiceRect(i);
            const bool selected = static_cast<int>(i) == cursor_;
            drawBox(r, selected ? kGold : kPanel);
            drawText(choices_[i].label, 160, r.y + 11, 0.52f, selected ? kInk : kWhite, C2D_AlignCenter);
        }
        const bool drink = choices_[cursor_].then == Do::Drink;
        if (drink) drawText(tr(Str::DrinkEffect), 160, 208, 0.45f, kGrey, C2D_AlignCenter);
        return;
    }

    if (room_) drawMap();
    else
        for (size_t i = 0; i < targets_.size(); ++i) {
            const Rect r = targetRect(i);
            const bool selected = static_cast<int>(i) == cursor_;
            drawBox(r, selected ? kGold : kPanel);
            drawText(targets_[i].label, 160, r.y + 6, 0.52f, selected ? kInk : kWhite, C2D_AlignCenter);
        }
    drawText(tr(Str::RoundInfo, progress_.round(), progress_.nextRound().famMax, progress_.maxAlcohol()), 160, 170, 0.5f, kWhite, C2D_AlignCenter);
    drawText(tr(Str::SoulsToFind, static_cast<int>(progress_.hidden().size())), 160, 187, 0.5f, kGrey, C2D_AlignCenter);
    drawButton(kCardsButton, tr(Str::CardsButton));
    drawButton(kActButton, tr(Str::ActButton), !room_ || nearest() >= 0);
}
