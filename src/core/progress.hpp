#pragma once
#include "content.hpp"
#include "rng.hpp"

#include <map>
#include <string>
#include <vector>

// What happens between battles: levels, rounds, souls and the save.

struct PlayerLevel { int exp = 0, maxAlcohol = 0, startCards = 0, maxHand = 0; }; // exp: needed to reach it
struct Round { int level = 0, famMax = 0; };

enum class SoulEffect {
    CardLevel,   // unlocks this level for every card, forever
    MaxAlcohol,  // raises the intoxication limit, forever
    NextMax,     // the next ones only last one battle
    NextCoins,   // coins earned are multiplied
    NextCards,   // extra starting cards
};

struct Soul {
    std::string id;
    int price = 0;
    SoulEffect effect = SoulEffect::MaxAlcohol;
    int value = 0;
    int easier = 0;       // NextCards: reduction of the intoxication cards require
    std::string requires_; // soul to swallow first, empty if none
    bool lasting() const { return effect == SoulEffect::CardLevel || effect == SoulEffect::MaxAlcohol; }
};

struct Place { float x = 0, y = 0, z = 0; };
struct Door { Place at; std::string text; }; // text: key in Texts

struct Campaign {
    int winCoins = 0, roundCoins = 0, loseCoins = 0; // earned per win, extra per round cleared, per defeat
    int soulsPerWin = 0;
    std::vector<PlayerLevel> levels;
    std::vector<Round> rounds;
    std::vector<Soul> souls;
    std::vector<Door> doors;
    std::vector<Place> places; // where souls can appear in the room
};

bool parseCampaign(const std::string& text, Campaign& out, std::string& error);

// Game texts: one "KEY text" per line, "\n" for a line break.
class Texts {
public:
    void parse(const std::string& text);
    std::string get(const std::string& key, const std::string& fallback) const; // a copy: fallback may be a temporary
    std::vector<std::string> keys(const std::string& prefix) const;
private:
    std::map<std::string, std::string> all_;
};

enum class SwallowResult { Ok, BadIndex, TooExpensive };

class Progress {
public:
    // campaign must stay valid.
    explicit Progress(const Campaign& campaign) : campaign_(campaign) {}

    struct Reward { bool won = false; int coins = 0, exp = 0, levels = 0; };

    Settings battleSettings(const Settings& base) const;
    Reward finishBattle(bool won, int drunk, Rng& rng); // moves to the next round if won, hides souls
    void hideSouls(Rng& rng);
    SwallowResult swallow(int index); // index into hidden()
    bool drinkWithFam();              // once between two battles

    int level() const { return level_ + 1; }
    int exp() const { return exp_; }
    int expNeeded() const; // 0: maximum level
    int coins() const { return coins_; }
    int round() const { return round_ + 1; }
    const Round& nextRound() const { return campaign_.rounds[round_]; }
    int cardLevel() const { return cardLevel_; }
    int maxAlcohol() const { return campaign_.levels[level_].maxAlcohol + bonusMax_ + nextMax_; }
    bool drankWithFam() const { return drank_; }
    const std::vector<std::string>& owned() const { return owned_; }

    struct Hidden { int soul = 0, place = 0; }; // indices into the campaign; place -1: nowhere
    const std::vector<Hidden>& hidden() const { return hidden_; }

    std::string save() const;
    bool load(const std::string& text); // a failure changes nothing

private:
    bool owns(const std::string& id) const;
    void apply(const Soul& soul);
    int find(const std::string& id) const;

    const Campaign& campaign_;
    int level_ = 0, exp_ = 0, coins_ = 0, round_ = 0;
    int cardLevel_ = 1, bonusMax_ = 0;
    int nextMax_ = 0, nextCoins_ = 1, nextCards_ = 0, nextEasier_ = 0;
    bool drank_ = false;
    std::vector<std::string> owned_;
    std::vector<Hidden> hidden_;
};
