#include "battle.hpp"

#include <algorithm>
#include <utility>

Battle::Battle(const Content& content, uint64_t seed) : content_(content), rng_(seed) {
    const Settings& s = content_.settings;
    player_.max = s.playerMax;
    bartender_.max = s.bartenderMax;
    player_.alcohol = bartender_.alcohol = s.startAlcohol;
    tp_ = std::min(s.startTp, s.maxTp);
    coins_ = s.coins;
    for (size_t i = 0; i < content_.drinks.size(); ++i)
        deck_.insert(deck_.end(), content_.drinks[i].copies, static_cast<int>(i));
    drawCards(s.startCards);
    startTurn();
}

std::vector<Event> Battle::takeEvents() { return std::exchange(events_, {}); }

void Battle::emit(Event::Type type, Who who, int a, int b) { events_.push_back({type, who, a, b}); }

bool Battle::busts(const Drinker& d, int alcohol) const {
    return content_.settings.bustAtMax ? alcohol >= d.max : alcohol > d.max;
}

void Battle::setAlcohol(Who who, int value) {
    Drinker& d = who == Who::Player ? player_ : bartender_;
    value = std::max(0, value);
    if (value == d.alcohol) return;
    emit(Event::AlcoholChanged, who, d.alcohol, value);
    d.alcohol = value;
}

void Battle::setTp(int value) {
    value = std::clamp(value, 0, content_.settings.maxTp);
    if (value == tp_) return;
    emit(Event::TpChanged, Who::Player, tp_, value);
    tp_ = value;
}

void Battle::drawCards(int count) {
    if (content_.cards.empty()) return;
    while (count-- > 0 && static_cast<int>(hand_.size()) < content_.settings.maxHand) {
        hand_.push_back(static_cast<int>(rng_.below(content_.cards.size())));
        emit(Event::CardDrawn, Who::Player, hand_.back());
    }
}

// ASSUMPTION: order of the phases, see docs/DESIGN.md section 2.
void Battle::startTurn() {
    ++turn_;
    emit(Event::TurnStarted, Who::Nobody, turn_);
    updateRule();
    drawCards(content_.settings.drawPerTurn);
    dealGlasses();
    picksLeft_ = 1;
    halfChance_ = 0;
    phase_ = Phase::SelectTrick;
}

void Battle::updateRule() {
    const int every = content_.settings.ruleEvery;
    if (rule_ >= 0 || every == 0 || content_.rules.empty() || turn_ % every != 0) return;
    rule_ = static_cast<int>(rng_.below(content_.rules.size()));
    ruleTurns_ = content_.rules[rule_].turns;
    emit(Event::RuleStarted, Who::Bartender, rule_);
}

void Battle::dealGlasses() {
    const int count = content_.settings.glasses;
    if (static_cast<int>(deck_.size()) < count) {
        deck_.insert(deck_.end(), discard_.begin(), discard_.end());
        discard_.clear();
    }
    glasses_.clear();
    for (int i = 0; i < count; ++i) {
        const size_t pick = rng_.below(deck_.size());
        Glass g;
        g.drink = deck_[pick];
        glasses_.push_back(g);
        deck_[pick] = deck_.back();
        deck_.pop_back();
    }
    emit(Event::GlassesDealt, Who::Nobody, count);
}

int Battle::required(const Card& card, int level) const {
    return std::max(0, card.required[level - 1] - content_.settings.easierCards);
}

int Battle::cardLevel(const Card& card) const {
    int level = 0;
    while (level < content_.settings.cardLevel && player_.alcohol >= required(card, level + 1)) ++level;
    return level;
}

ActionResult Battle::canPlayCard(int handIndex, int glass) const {
    if (phase_ != Phase::SelectTrick) return ActionResult::WrongPhase;
    if (handIndex < 0 || handIndex >= static_cast<int>(hand_.size())) return ActionResult::BadIndex;
    const Card& card = content_.cards[hand_[handIndex]];
    if (tp_ < card.cost) return ActionResult::NotEnoughTp;
    if (cardLevel(card) == 0) return ActionResult::NotDrunkEnough;
    switch (card.op) {
    case CardOp::RevealGlass:
        if (glass < 0 || glass >= static_cast<int>(glasses_.size())) return ActionResult::BadIndex;
        if (glasses_[glass].known) return ActionResult::NoEffect;
        break;
    case CardOp::LowerAlcohol:
        if (player_.alcohol == 0) return ActionResult::NoEffect;
        break;
    case CardOp::ExtraPick:
        // There must always be a glass left for Fam.
        if (picksLeft_ + 1 >= static_cast<int>(glasses_.size())) return ActionResult::NoEffect;
        break;
    }
    return ActionResult::Ok;
}

ActionResult Battle::playCard(int handIndex, int glass) {
    const ActionResult check = canPlayCard(handIndex, glass);
    if (check != ActionResult::Ok) return check;

    const int cardIndex = hand_[handIndex];
    const Card& card = content_.cards[cardIndex];
    const int level = cardLevel(card), value = card.value[level - 1], second = card.second[level - 1];
    hand_.erase(hand_.begin() + handIndex);
    emit(Event::CardPlayed, Who::Player, cardIndex);
    setTp(tp_ - card.cost);

    switch (card.op) {
    case CardOp::RevealGlass: {
        auto reveal = [&](int g) {
            glasses_[g].known = true;
            emit(Event::GlassRevealed, Who::Player, g, glasses_[g].drink);
        };
        reveal(glass);
        std::vector<int> hidden;
        for (int g = 0; g < static_cast<int>(glasses_.size()); ++g)
            if (!glasses_[g].known) hidden.push_back(g);
        if (!hidden.empty() && rng_.percent(value)) reveal(hidden[rng_.below(hidden.size())]);
        break;
    }
    case CardOp::LowerAlcohol:
        setAlcohol(Who::Player, player_.alcohol - value);
        player_.max = std::max(1, player_.max - second);
        break;
    case CardOp::ExtraPick:
        picksLeft_ = std::min(picksLeft_ + value, static_cast<int>(glasses_.size()) - 1);
        halfChance_ = second;
        phase_ = Phase::SelectGlass; // as in the game: the choice is made right away
        break;
    }
    return ActionResult::Ok;
}

ActionResult Battle::endTricks() {
    if (phase_ != Phase::SelectTrick) return ActionResult::WrongPhase;
    phase_ = Phase::SelectGlass;
    return ActionResult::Ok;
}

ActionResult Battle::selectGlass(int glass) {
    if (phase_ != Phase::SelectGlass) return ActionResult::WrongPhase;
    if (glass < 0 || glass >= static_cast<int>(glasses_.size()) ||
        glasses_[glass].takenBy != Who::Nobody)
        return ActionResult::BadIndex;
    glasses_[glass].takenBy = Who::Player;
    emit(Event::GlassTaken, Who::Player, glass);
    if (--picksLeft_ == 0) {
        bartenderSelect();
        cheer();
    }
    return ActionResult::Ok;
}

// PLACEHOLDER: Fam picks at random, avoiding the glasses she senses are fatal.
void Battle::bartenderSelect() {
    std::vector<int> free, safe;
    for (int i = 0; i < static_cast<int>(glasses_.size()); ++i) {
        if (glasses_[i].takenBy != Who::Nobody) continue;
        free.push_back(i);
        const int after = bartender_.alcohol + content_.drinks[glasses_[i].drink].alcohol;
        const bool guessed = rng_.percent(content_.settings.bartenderSight);
        if (!guessed || !busts(bartender_, after)) safe.push_back(i);
    }
    const std::vector<int>& from = safe.empty() ? free : safe;
    const int pick = from[rng_.below(from.size())];
    glasses_[pick].takenBy = Who::Bartender;
    emit(Event::GlassTaken, Who::Bartender, pick);
}

void Battle::cheer() {
    int playerDelta = 0, bartenderDelta = 0, tpGain = 0;
    for (int i = 0; i < static_cast<int>(glasses_.size()); ++i) {
        const Glass& g = glasses_[i];
        if (g.takenBy == Who::Nobody) {
            deck_.push_back(g.drink);
            continue;
        }
        const Drink& drink = content_.drinks[g.drink];
        emit(Event::Drank, g.takenBy, g.drink, i);
        discard_.push_back(g.drink);
        if (g.takenBy == Who::Player) {
            playerDelta += drink.alcohol;
            drunk_ += std::max(0, drink.alcohol);
            tpGain += drink.tp;
        } else {
            bartenderDelta += drink.alcohol;
        }
    }
    if (playerDelta > 1 && rng_.percent(halfChance_)) {
        playerDelta /= 2;
        emit(Event::Halved, Who::Player);
    }
    setAlcohol(Who::Player, player_.alcohol + playerDelta);
    setAlcohol(Who::Bartender, bartender_.alcohol + bartenderDelta);
    if (rule_ < 0 || content_.rules[rule_].op != RuleOp::ZeroCheerTp) setTp(tp_ + tpGain);

    const bool playerBust = busts(player_, player_.alcohol);
    const bool bartenderBust = busts(bartender_, bartender_.alcohol);
    if (playerBust && bartenderBust) return end(content_.settings.doubleBustWins);
    if (bartenderBust) return end(true);
    if (playerBust) {
        if (coins_ == 0) return end(false);
        --coins_;
        const bool survives = rng_.percent(content_.settings.coinWinPercent);
        emit(Event::CoinFlipped, Who::Player, survives);
        if (!survives) return end(false);
        setAlcohol(Who::Player, player_.max - 1);
    }
    finishTurn();
}

void Battle::finishTurn() {
    setAlcohol(Who::Player, player_.alcohol - content_.settings.coolOff);
    setAlcohol(Who::Bartender, bartender_.alcohol - content_.settings.coolOff);
    if (rule_ >= 0 && --ruleTurns_ == 0) {
        emit(Event::RuleEnded, Who::Bartender, rule_);
        rule_ = -1;
    }
    startTurn();
}

void Battle::end(bool won) {
    phase_ = won ? Phase::Won : Phase::Lost;
    emit(Event::BattleEnded, won ? Who::Player : Who::Bartender);
}
