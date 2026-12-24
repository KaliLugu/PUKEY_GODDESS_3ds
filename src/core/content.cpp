#include "content.hpp"
#include "strings.hpp"

#include <algorithm>
#include <cerrno>
#include <climits>
#include <cstdlib>
#include <sstream>

namespace {

struct Setting {
    const char* name;
    int Settings::*field;
    int min, max;
};

constexpr Setting kSettings[] = {
    {"glasses", &Settings::glasses, 2, 12},
    {"player_max_alcohol", &Settings::playerMax, 1, 9999},
    {"fam_max_alcohol", &Settings::bartenderMax, 1, 9999},
    {"bust_at_max", &Settings::bustAtMax, 0, 1},
    {"cool_off", &Settings::coolOff, 0, 9999},
    {"start_tp", &Settings::startTp, 0, 99},
    {"max_tp", &Settings::maxTp, 0, 99},
    {"start_cards", &Settings::startCards, 0, 20},
    {"draw_per_turn", &Settings::drawPerTurn, 0, 20},
    {"max_hand", &Settings::maxHand, 0, 20},
    {"card_level", &Settings::cardLevel, 1, 4},
    {"coins", &Settings::coins, 0, 99},
    {"coin_win_chance", &Settings::coinWinPercent, 0, 100},
    {"double_bust_wins", &Settings::doubleBustWins, 0, 1},
    {"rule_every", &Settings::ruleEvery, 0, 99},
    {"fam_sight", &Settings::bartenderSight, 0, 100},
};
constexpr size_t kSettingCount = sizeof(kSettings) / sizeof(kSettings[0]);

bool readInt(std::istringstream& in, int min, int max, int& out) {
    std::string word;
    if (!(in >> word)) return false;
    char* end = nullptr;
    errno = 0;
    const long v = std::strtol(word.c_str(), &end, 10);
    if (errno || *end || v < min || v > max) return false;
    out = static_cast<int>(v);
    return true;
}

// In the file, spaces in names are written "_".
void showSpaces(std::string& name) {
    for (char& ch : name)
        if (ch == '_') ch = ' ';
}

bool readSetting(std::istringstream& in, Settings& s, std::array<bool, kSettingCount>& seen) {
    std::string name;
    in >> name;
    for (size_t i = 0; i < kSettingCount; ++i) {
        const Setting& def = kSettings[i];
        if (name != def.name) continue;
        if (seen[i]) return false;
        seen[i] = true;
        return readInt(in, def.min, def.max, s.*def.field);
    }
    return false;
}

bool readDrink(std::istringstream& in, Drink& d) {
    return readInt(in, 0, INT_MAX, d.id) && (in >> d.name) && readInt(in, -9999, 9999, d.alcohol) &&
           readInt(in, 0, 99, d.tp) && readInt(in, 1, 99, d.copies);
}

bool readCard(std::istringstream& in, Card& c) {
    std::string op;
    if (!(readInt(in, 0, INT_MAX, c.id) && (in >> c.name) && readInt(in, 0, 99, c.cost) &&
          std::all_of(c.required.begin(), c.required.end(), [&](int& v) { return readInt(in, 0, 9999, v); }) &&
          std::is_sorted(c.required.begin(), c.required.end()) && (in >> op)))
        return false;
    if (op == "reveal_glass") c.op = CardOp::RevealGlass;
    else if (op == "lower_alcohol") c.op = CardOp::LowerAlcohol;
    else if (op == "extra_pick") c.op = CardOp::ExtraPick;
    else return false;
    for (int& v : c.value)
        if (!readInt(in, c.op == CardOp::RevealGlass ? 0 : 1, 9999, v)) return false;
    if (c.op != CardOp::RevealGlass)
        for (int& v : c.second)
            if (!readInt(in, 0, 9999, v)) return false;
    return true;
}

bool readRule(std::istringstream& in, FamRule& r) {
    std::string op;
    if (!(readInt(in, 0, INT_MAX, r.id) && (in >> r.name >> op))) return false;
    if (op != "zero_tp") return false;
    r.op = RuleOp::ZeroCheerTp;
    return readInt(in, 1, 99, r.turns);
}

} // namespace

bool parseContent(const std::string& text, Content& out, std::string& error) {
    Content c;
    std::array<bool, kSettingCount> seen{};
    std::istringstream lines(text);
    std::string line;
    for (int number = 1; std::getline(lines, line); ++number) {
        line = line.substr(0, line.find('#'));
        std::istringstream in(line);
        std::string kind, extra;
        if (!(in >> kind)) continue;

        bool ok = false;
        if (kind == "setting") {
            ok = readSetting(in, c.settings, seen);
        } else if (kind == "drink") {
            ok = readDrink(in, c.drinks.emplace_back());
        } else if (kind == "card") {
            ok = readCard(in, c.cards.emplace_back());
        } else if (kind == "rule") {
            ok = readRule(in, c.rules.emplace_back());
        }
        if (kind == "drink" && ok) showSpaces(c.drinks.back().name);
        if (kind == "card" && ok) showSpaces(c.cards.back().name);
        if (!ok || (in >> extra)) {
            error = tr(Str::InvalidLine, {std::to_string(number), line});
            return false;
        }
    }

    for (size_t i = 0; i < kSettingCount; ++i) {
        if (!seen[i]) {
            error = tr(Str::MissingSetting, {kSettings[i].name});
            return false;
        }
    }
    int copies = 0;
    for (const Drink& d : c.drinks) copies += d.copies;
    if (copies < c.settings.glasses) {
        error = tr(Str::NotEnoughDrinks);
        return false;
    }
    out = std::move(c);
    return true;
}
