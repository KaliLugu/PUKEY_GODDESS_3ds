// Battle playable in the terminal, and simulation: terminal <data> [--seed N] [--auto N]
#include "../src/core/battle.hpp"

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>

namespace {

const char* name(Who w) { return w == Who::Player ? "You" : "Fam"; }

void print(const Battle& b, const Event& e) {
    const Content& c = b.content();
    switch (e.type) {
    case Event::TurnStarted: std::cout << "\n=== Turn " << e.a << " ===\n"; break;
    case Event::RuleStarted: std::cout << "Fam sets a rule: " << c.rules[e.a].name << "\n"; break;
    case Event::RuleEnded: std::cout << "Rule over: " << c.rules[e.a].name << "\n"; break;
    case Event::CardDrawn: std::cout << "You draw: " << c.cards[e.a].name << "\n"; break;
    case Event::GlassesDealt: std::cout << e.a << " glasses are served.\n"; break;
    case Event::CardPlayed: std::cout << "You play " << c.cards[e.a].name << "\n"; break;
    case Event::GlassRevealed:
        std::cout << "Glass " << e.a + 1 << ": " << c.drinks[e.b].name << " ("
                  << c.drinks[e.b].alcohol << ")\n";
        break;
    case Event::GlassTaken: std::cout << name(e.who) << " -> glass " << e.a + 1 << "\n"; break;
    case Event::Drank:
        std::cout << name(e.who) << ": drinks " << c.drinks[e.a].name << " ("
                  << c.drinks[e.a].alcohol << ")\n";
        break;
    case Event::AlcoholChanged:
        std::cout << name(e.who) << ": alcohol " << e.a << " -> " << e.b << "\n";
        break;
    case Event::TpChanged: std::cout << "TP " << e.a << " -> " << e.b << "\n"; break;
    case Event::Halved: std::cout << "You only take half of it.\n"; break;
    case Event::CoinFlipped:
        std::cout << "Heads or tails... " << (e.a ? "still standing!" : "missed.") << "\n";
        break;
    case Event::BattleEnded:
        std::cout << (e.who == Who::Player ? "\n*** VICTORY ***\n" : "\n*** DEFEAT ***\n");
        break;
    }
}

void flush(Battle& b) {
    for (const Event& e : b.takeEvents()) print(b, e);
}

void show(const Battle& b) {
    const Content& c = b.content();
    std::cout << "\nYou " << b.player().alcohol << "/" << b.player().max << " | Fam "
              << b.bartender().alcohol << "/" << b.bartender().max << " | TP " << b.tp()
              << " | coins " << b.coins();
    if (b.activeRule() >= 0)
        std::cout << " | " << c.rules[b.activeRule()].name << " (" << b.ruleTurnsLeft() << " turns left)";
    std::cout << "\nGlasses:";
    for (size_t i = 0; i < b.glasses().size(); ++i) {
        const Glass& g = b.glasses()[i];
        std::cout << "  " << i + 1 << "=";
        if (g.takenBy != Who::Nobody) std::cout << "(taken)";
        else if (g.known) std::cout << c.drinks[g.drink].name;
        else std::cout << "?";
    }
    std::cout << "\n";
}

const char* explain(ActionResult r) {
    switch (r) {
    case ActionResult::Ok: return "";
    case ActionResult::WrongPhase: return "Not now.";
    case ActionResult::BadIndex: return "Invalid number.";
    case ActionResult::NotEnoughTp: return "Not enough TP.";
    case ActionResult::NotDrunkEnough: return "Not drunk enough for this card.";
    case ActionResult::NoEffect: return "This card would have no effect.";
    }
    return "";
}

bool ask(const std::string& prompt, int& out) {
    std::string line;
    while (std::cout << prompt << std::flush, std::getline(std::cin, line)) {
        char* end = nullptr;
        const long v = std::strtol(line.c_str(), &end, 10);
        if (end != line.c_str() && *end == '\0' && v >= 0 && v <= 99) {
            out = static_cast<int>(v);
            return true;
        }
        std::cout << "Type a number.\n";
    }
    return false;
}

int play(const Content& c, uint64_t seed) {
    Battle b(c, seed);
    std::cout << "Seed: " << seed << "\nDeck:";
    for (const Drink& d : c.drinks)
        std::cout << "  " << d.copies << "x " << d.name << " (" << d.alcohol << ")";
    std::cout << "\n";
    for (flush(b); !b.over(); flush(b)) {
        show(b);
        int n = 0;
        ActionResult r;
        if (b.phase() == Phase::SelectTrick) {
            for (size_t i = 0; i < b.hand().size(); ++i) {
                const Card& card = c.cards[b.hand()[i]];
                std::cout << "  " << i + 1 << ") " << card.name << " [" << card.cost << " TP]\n";
            }
            if (!ask("Card (0 = pass): ", n)) return 0;
            if (n == 0) {
                r = b.endTricks();
            } else {
                int glass = 0;
                if (n <= static_cast<int>(b.hand().size()) &&
                    c.cards[b.hand()[n - 1]].op == CardOp::RevealGlass &&
                    !ask("Which glass: ", glass))
                    return 0;
                r = b.playCard(n - 1, glass - 1);
            }
        } else {
            if (!ask("Glass to drink (" + std::to_string(b.picksLeft()) + " left): ", n)) return 0;
            r = b.selectGlass(n - 1);
        }
        if (r != ActionResult::Ok) std::cout << explain(r) << "\n";
    }
    return 0;
}

// Random player: meant to spot a gross imbalance, not to measure difficulty.
int simulate(const Content& c, uint64_t seed, int count) {
    int wins = 0;
    long turns = 0;
    for (int i = 0; i < count; ++i) {
        Battle b(c, seed + i);
        Rng rng(~(seed + i));
        while (!b.over()) {
            const int glass = static_cast<int>(rng.below(b.glasses().size()));
            if (b.phase() == Phase::SelectGlass) b.selectGlass(glass);
            else if (b.hand().empty() || rng.percent(50)) b.endTricks();
            else b.playCard(static_cast<int>(rng.below(b.hand().size())), glass);
        }
        wins += b.phase() == Phase::Won;
        turns += b.turn();
    }
    std::cout << count << " battles, " << 100.0 * wins / count << "% won, "
              << static_cast<double>(turns) / count << " turns on average\n";
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    const char* usage = "usage: terminal <data> [--seed N] [--auto N]\n";
    if (argc < 2 || argc % 2 != 0) return std::cerr << usage, 2;
    uint64_t seed = std::random_device{}();
    int count = 0;
    for (int i = 2; i < argc; i += 2) {
        const std::string option = argv[i];
        char* end = nullptr;
        const unsigned long long v = std::strtoull(argv[i + 1], &end, 10);
        if (end == argv[i + 1] || *end) return std::cerr << usage, 2;
        if (option == "--seed") seed = v;
        else if (option == "--auto" && v >= 1 && v <= 10000000) count = static_cast<int>(v);
        else return std::cerr << usage, 2;
    }
    std::ifstream file(argv[1]);
    if (!file) return std::cerr << "cannot open " << argv[1] << "\n", 1;
    std::stringstream text;
    text << file.rdbuf();
    Content content;
    std::string error;
    if (!parseContent(text.str(), content, error)) return std::cerr << error << "\n", 1;
    return count ? simulate(content, seed, count) : play(content, seed);
}
