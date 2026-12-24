#include "progress.hpp"
#include "strings.hpp"

#include <algorithm>
#include <sstream>
#include <utility>

bool parseCampaign(const std::string& text, Campaign& out, std::string& error) {
    Campaign c;
    std::istringstream lines(text);
    std::string line;
    bool gains = false;
    for (int number = 1; std::getline(lines, line); ++number) {
        line = line.substr(0, line.find('#'));
        std::istringstream in(line);
        std::string kind, extra;
        if (!(in >> kind)) continue;
        bool ok = false;
        auto within = [&](int& v, int min, int max) { return (in >> v) && v >= min && v <= max; };
        if (kind == "rewards") {
            ok = !gains && within(c.winCoins, 0, 9999) && within(c.roundCoins, 0, 9999) && within(c.loseCoins, 0, 9999) &&
                 within(c.soulsPerWin, 0, 8);
            gains = true;
        } else if (kind == "level") {
            PlayerLevel& l = c.levels.emplace_back();
            ok = within(l.exp, 0, 9999) && within(l.maxAlcohol, 1, 9999) && within(l.startCards, 0, 20) && within(l.maxHand, 0, 20) &&
                 (c.levels.size() == 1 || l.exp > 0);
        } else if (kind == "round") {
            Round& r = c.rounds.emplace_back();
            ok = within(r.level, 1, 99) && within(r.famMax, 1, 9999);
        } else if (kind == "place") {
            Place& p = c.places.emplace_back();
            ok = static_cast<bool>(in >> p.x >> p.y >> p.z);
        } else if (kind == "door") {
            Door& d = c.doors.emplace_back();
            ok = static_cast<bool>(in >> d.at.x >> d.at.y >> d.at.z >> d.text);
        } else if (kind == "soul") {
            Soul& s = c.souls.emplace_back();
            std::string effect;
            ok = (in >> s.id) && within(s.price, 0, 9999) && (in >> effect) && within(s.value, 1, 999);
            if (effect == "card_level") { s.effect = SoulEffect::CardLevel; ok = ok && s.value >= 2 && s.value <= 4; }
            else if (effect == "max_alcohol") s.effect = SoulEffect::MaxAlcohol;
            else if (effect == "next_max_alcohol") s.effect = SoulEffect::NextMax;
            else if (effect == "next_coins") s.effect = SoulEffect::NextCoins;
            else if (effect == "next_cards") { s.effect = SoulEffect::NextCards; ok = ok && within(s.easier, 0, 999); }
            else ok = false;
            if (ok && (in >> s.requires_)) { // must already be declared
                ok = std::any_of(c.souls.begin(), c.souls.end() - 1, [&](const Soul& o) { return o.id == s.requires_; });
            }
            in.clear();
        }
        if (!ok || (in >> extra)) {
            error = tr(Str::InvalidLine, {std::to_string(number), line});
            return false;
        }
    }
    if (!gains || c.levels.empty() || c.rounds.empty()) {
        error = tr(Str::EmptyProgress);
        return false;
    }
    out = std::move(c);
    return true;
}

void Texts::parse(const std::string& text) {
    std::istringstream lines(text);
    std::string line;
    while (std::getline(lines, line)) {
        const size_t space = line.find(' ');
        if (line.empty() || line[0] == '#' || space == std::string::npos) continue;
        std::string value = line.substr(space + 1);
        for (size_t p; (p = value.find("\\n")) != std::string::npos;) value.replace(p, 2, "\n");
        all_[line.substr(0, space)] = value;
    }
}

std::string Texts::get(const std::string& key, const std::string& fallback) const {
    const auto it = all_.find(key);
    return it == all_.end() ? fallback : it->second;
}

std::vector<std::string> Texts::keys(const std::string& prefix) const {
    std::vector<std::string> found;
    for (auto it = all_.lower_bound(prefix); it != all_.end() && it->first.compare(0, prefix.size(), prefix) == 0; ++it)
        found.push_back(it->first);
    return found;
}

Settings Progress::battleSettings(const Settings& base) const {
    Settings s = base;
    const PlayerLevel& l = campaign_.levels[level_];
    s.playerMax = maxAlcohol();
    s.bartenderMax = nextRound().famMax;
    s.maxHand = l.maxHand;
    s.startCards = std::min(l.startCards + nextCards_, s.maxHand);
    s.cardLevel = cardLevel_;
    s.startAlcohol = drank_ ? 1 : 0;
    s.easierCards = nextEasier_;
    return s;
}

int Progress::expNeeded() const {
    return level_ + 1 < static_cast<int>(campaign_.levels.size()) ? campaign_.levels[level_ + 1].exp : 0;
}

Progress::Reward Progress::finishBattle(bool won, int drunk, Rng& rng) {
    Reward r;
    r.won = won;
    r.exp = drunk;
    r.coins = (won ? campaign_.winCoins + campaign_.roundCoins * round_ : campaign_.loseCoins) * nextCoins_;
    coins_ = std::min(coins_ + r.coins, 99999);
    exp_ += drunk;
    while (expNeeded() > 0 && exp_ >= expNeeded()) {
        exp_ -= expNeeded();
        ++level_;
        ++r.levels;
    }
    if (expNeeded() == 0) exp_ = 0;
    nextMax_ = nextCards_ = nextEasier_ = 0;
    nextCoins_ = 1;
    drank_ = false;
    if (won) {
        round_ = std::min(round_ + 1, static_cast<int>(campaign_.rounds.size()) - 1);
        hideSouls(rng);
    }
    return r;
}

bool Progress::owns(const std::string& id) const { return std::find(owned_.begin(), owned_.end(), id) != owned_.end(); }

int Progress::find(const std::string& id) const {
    for (size_t i = 0; i < campaign_.souls.size(); ++i) if (campaign_.souls[i].id == id) return static_cast<int>(i);
    return -1;
}

// The next soul that improves the cards is always there; the others are drawn at random.
void Progress::hideSouls(Rng& rng) {
    hidden_.clear();
    std::vector<int> pool, places;
    for (size_t i = 0; i < campaign_.souls.size(); ++i) {
        const Soul& s = campaign_.souls[i];
        if (owns(s.id) || (!s.requires_.empty() && !owns(s.requires_))) continue;
        const bool first = s.effect == SoulEffect::CardLevel && hidden_.empty() && campaign_.soulsPerWin > 0;
        if (first) hidden_.push_back({static_cast<int>(i), -1});
        else pool.push_back(static_cast<int>(i));
    }
    auto take = [&](std::vector<int>& from) {
        const size_t k = rng.below(from.size());
        const int v = from[k];
        from.erase(from.begin() + k);
        return v;
    };
    while (static_cast<int>(hidden_.size()) < campaign_.soulsPerWin && !pool.empty()) hidden_.push_back({take(pool), -1});
    for (size_t i = 0; i < campaign_.places.size(); ++i) places.push_back(static_cast<int>(i));
    for (Hidden& h : hidden_) if (!places.empty()) h.place = take(places);
}

void Progress::apply(const Soul& s) {
    switch (s.effect) {
    case SoulEffect::CardLevel: cardLevel_ = std::max(cardLevel_, s.value); break;
    case SoulEffect::MaxAlcohol: bonusMax_ += s.value; break;
    case SoulEffect::NextMax: nextMax_ += s.value; break;
    case SoulEffect::NextCoins: nextCoins_ = s.value; break;
    case SoulEffect::NextCards: nextCards_ += s.value; nextEasier_ += s.easier; break;
    }
}

SwallowResult Progress::swallow(int index) {
    if (index < 0 || index >= static_cast<int>(hidden_.size())) return SwallowResult::BadIndex;
    const Soul& s = campaign_.souls[hidden_[index].soul];
    if (coins_ < s.price) return SwallowResult::TooExpensive;
    coins_ -= s.price;
    apply(s);
    if (s.lasting()) owned_.push_back(s.id);
    hidden_.erase(hidden_.begin() + index);
    return SwallowResult::Ok;
}

bool Progress::drinkWithFam() {
    if (drank_) return false;
    return drank_ = true;
}

std::string Progress::save() const {
    std::ostringstream o;
    o << "pukey-3ds-save 1\n"
      << "player " << level_ << ' ' << exp_ << ' ' << coins_ << ' ' << round_ << '\n'
      << "battle " << nextMax_ << ' ' << nextCoins_ << ' ' << nextCards_ << ' ' << nextEasier_ << ' ' << drank_ << '\n';
    for (const std::string& id : owned_) o << "swallowed " << id << '\n';
    for (const Hidden& h : hidden_) o << "hidden " << campaign_.souls[h.soul].id << ' ' << h.place << '\n';
    o << "end\n";
    return o.str();
}

// Saves made before the project was translated use French words.
static std::string current(const std::string& word) {
    static const char* const kOld[][2] = {{"pukey-3ds-sauvegarde", "pukey-3ds-save"}, {"joueur", "player"}, {"combat", "battle"},
                                          {"avalee", "swallowed"}, {"cachee", "hidden"}, {"fin", "end"}};
    for (const auto& pair : kOld)
        if (word == pair[0]) return pair[1];
    return word;
}

bool Progress::load(const std::string& text) {
    std::istringstream in(text);
    std::string word;
    int version = 0;
    if (!(in >> word >> version) || current(word) != "pukey-3ds-save" || version != 1) return false;
    Progress p(campaign_);
    bool player = false, battle = false;
    while (in >> word) {
        word = current(word);
        if (word == "end") {
            if (!player || !battle) return false;
            level_ = p.level_; exp_ = p.exp_; coins_ = p.coins_; round_ = p.round_;
            cardLevel_ = p.cardLevel_; bonusMax_ = p.bonusMax_;
            nextMax_ = p.nextMax_; nextCoins_ = p.nextCoins_; nextCards_ = p.nextCards_; nextEasier_ = p.nextEasier_;
            drank_ = p.drank_;
            owned_ = p.owned_;
            hidden_ = p.hidden_;
            return true;
        }
        if (word == "player") {
            if (!(in >> p.level_ >> p.exp_ >> p.coins_ >> p.round_)) return false;
            if (p.level_ < 0 || p.level_ >= static_cast<int>(campaign_.levels.size()) || p.exp_ < 0 || p.coins_ < 0 ||
                p.coins_ > 99999 || p.round_ < 0 || p.round_ >= static_cast<int>(campaign_.rounds.size()))
                return false;
            player = true;
        } else if (word == "battle") {
            if (!(in >> p.nextMax_ >> p.nextCoins_ >> p.nextCards_ >> p.nextEasier_ >> p.drank_)) return false;
            for (int v : {p.nextMax_, p.nextCoins_, p.nextCards_, p.nextEasier_}) if (v < 0 || v > 9999) return false;
            battle = true;
        } else if (word == "swallowed" || word == "hidden") {
            std::string id;
            int place = -1;
            if (!(in >> id) || (word == "hidden" && !(in >> place))) return false;
            const int soul = find(id);
            if (soul < 0) continue; // soul from another pack: ignored
            if (word == "swallowed") {
                if (p.owns(id)) return false;
                p.owned_.push_back(id);
                if (campaign_.souls[soul].lasting()) p.apply(campaign_.souls[soul]);
            } else {
                if (place < -1 || place >= static_cast<int>(campaign_.places.size())) place = -1;
                p.hidden_.push_back({soul, place});
            }
        } else {
            return false;
        }
    }
    return false; // no "end": truncated file
}
