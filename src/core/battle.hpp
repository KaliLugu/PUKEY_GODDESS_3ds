#pragma once
#include "content.hpp"
#include "rng.hpp"

#include <vector>

enum class Phase { SelectTrick, SelectGlass, Won, Lost };
enum class Who { Nobody, Player, Bartender };

struct Drinker {
    int alcohol = 0;
    int max = 0;
};

struct Glass {
    int drink = 0;      // index into Content::drinks
    Who takenBy = Who::Nobody;
    bool known = false; // the player knows what is in it
};

// What the display has to play, in order. The engine never waits for an animation.
struct Event {
    enum Type {
        TurnStarted,    // a = turn number
        RuleStarted,    // a = rule index
        RuleEnded,      // a = rule index
        CardDrawn,      // a = card index
        GlassesDealt,   // a = number of glasses
        CardPlayed,     // a = card index
        GlassRevealed,  // a = glass, b = drink index
        GlassTaken,     // who, a = glass
        Drank,          // who, a = drink index, b = glass
        AlcoholChanged, // who, a = before, b = after
        TpChanged,      // a = before, b = after
        Halved,         // Double-Fist: the player only takes half
        CoinFlipped,    // a = 1 if the player survives
        BattleEnded,    // who = winner
    };
    Type type;
    Who who = Who::Nobody;
    int a = 0;
    int b = 0;
};

enum class ActionResult { Ok, WrongPhase, BadIndex, NotEnoughTp, NotDrunkEnough, NoEffect };

class Battle {
public:
    // content must stay valid for the whole battle.
    Battle(const Content& content, uint64_t seed);

    // Player actions. A refused action changes nothing.
    ActionResult canPlayCard(int handIndex, int glass = -1) const;
    ActionResult playCard(int handIndex, int glass = -1); // glass: only for RevealGlass
    ActionResult endTricks();
    ActionResult selectGlass(int glass);

    Phase phase() const { return phase_; }
    bool over() const { return phase_ == Phase::Won || phase_ == Phase::Lost; }
    int cardLevel(const Card& card) const; // active level for the current intoxication, 0: not playable yet
    int required(const Card& card, int level) const; // intoxication required for this level (1 to 4)
    int drunk() const { return drunk_; } // all the alcohol the player drank during the battle
    int turn() const { return turn_; }
    int tp() const { return tp_; }
    int coins() const { return coins_; }
    int picksLeft() const { return picksLeft_; }
    int activeRule() const { return rule_; } // -1: none
    int ruleTurnsLeft() const { return ruleTurns_; }
    const Drinker& player() const { return player_; }
    const Drinker& bartender() const { return bartender_; }
    const std::vector<Glass>& glasses() const { return glasses_; }
    const std::vector<int>& hand() const { return hand_; } // indices into Content::cards
    const Content& content() const { return content_; }

    std::vector<Event> takeEvents();

private:
    void startTurn();
    void updateRule();
    void dealGlasses();
    void bartenderSelect();
    void cheer();
    void finishTurn();
    void end(bool won);
    void drawCards(int count);
    void setAlcohol(Who who, int value);
    void setTp(int value);
    bool busts(const Drinker& d, int alcohol) const;
    void emit(Event::Type type, Who who = Who::Nobody, int a = 0, int b = 0);

    const Content& content_;
    Rng rng_;
    Phase phase_ = Phase::SelectTrick;
    int turn_ = 0;
    int tp_ = 0;
    int coins_ = 0;
    int picksLeft_ = 0;
    int drunk_ = 0;
    int halfChance_ = 0; // % for the current turn
    int rule_ = -1;
    int ruleTurns_ = 0;
    Drinker player_, bartender_;
    std::vector<Glass> glasses_;
    std::vector<int> hand_, deck_, discard_;
    std::vector<Event> events_;
};
