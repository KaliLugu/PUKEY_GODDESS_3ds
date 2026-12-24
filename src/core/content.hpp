#pragma once
#include <array>
#include <string>
#include <vector>

// Game data, loaded from a text file (see data/placeholder.txt).

enum class CardOp { RevealGlass, LowerAlcohol, ExtraPick };
enum class RuleOp { ZeroCheerTp };

struct Drink {
    int id = 0;
    std::string name;
    int alcohol = 0; // negative: lowers alcohol
    int tp = 0;      // TP earned by drinking it
    int copies = 0;  // copies in the deck
};

struct Card {
    int id = 0;
    std::string name;
    int cost = 0;
    std::array<int, 4> required{}; // intoxication needed for each level; the first one makes the card playable
    CardOp op = CardOp::RevealGlass;
    // Per level. RevealGlass: % chance to see a second glass. LowerAlcohol: alcohol removed.
    // ExtraPick: extra glasses.
    std::array<int, 4> value{};
    // Per level. LowerAlcohol: limit reduction. ExtraPick: % chance to take only half.
    std::array<int, 4> second{};
};

struct FamRule {
    int id = 0;
    std::string name;
    RuleOp op = RuleOp::ZeroCheerTp;
    int turns = 0;
};

struct Settings {
    int glasses = 0;
    int playerMax = 0;
    int bartenderMax = 0;
    int bustAtMax = 0;      // 1: lost at max; 0: lost above max
    int coolOff = 0;        // alcohol lost at the end of a turn
    int startTp = 0;
    int maxTp = 0;
    int startCards = 0;
    int drawPerTurn = 0;
    int maxHand = 0;
    int cardLevel = 0;      // highest unlocked level, 1 to 4
    int coins = 0;          // survival coin flips per battle
    int coinWinPercent = 0;
    int doubleBustWins = 0; // 1: the player wins if both go over
    int ruleEvery = 0;      // Fam sets a rule every N turns; 0: never
    int bartenderSight = 0; // % chance that Fam knows each glass
    // Set by the progression, not in the file.
    int startAlcohol = 0;   // starting intoxication, for both
    int easierCards = 0;    // reduction of the intoxication cards require
};

struct Content {
    Settings settings;
    std::vector<Drink> drinks;
    std::vector<Card> cards;
    std::vector<FamRule> rules;
};

// On failure, returns false and describes the problem in error.
bool parseContent(const std::string& text, Content& out, std::string& error);
