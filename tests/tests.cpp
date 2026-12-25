#include "../src/core/battle.hpp"
#include "../src/core/manifest.hpp"
#include "../src/core/progress.hpp"
#include "../src/core/strings.hpp"
#include "../src/core/wav.hpp"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <sstream>

static int failures = 0;
#define CHECK(x) \
    do { if (!(x)) { ++failures; std::cerr << __FILE__ << ":" << __LINE__ << ": " #x "\n"; } } while (0)

// Minimal content: all drinks are identical, so the outcome is predictable.
static Content make(int alcohol, int tp = 0) {
    Content c;
    Settings& s = c.settings;
    s.glasses = 3; s.playerMax = s.bartenderMax = 100; s.bustAtMax = 1;
    s.maxTp = 9; s.maxHand = 5; s.cardLevel = 1; s.coinWinPercent = 100;
    c.drinks.push_back({1, "Test", alcohol, tp, 6});
    return c;
}

static Content withCard(Content c, CardOp op, int value, int cost = 0) {
    c.cards.push_back({1, "Card", cost, {}, op, {value, value, value, value}, {}});
    c.settings.startCards = 1;
    return c;
}

static void drinkOne(Battle& b, int glass = 0) {
    CHECK(b.endTricks() == ActionResult::Ok);
    CHECK(b.selectGlass(glass) == ActionResult::Ok);
}

static bool has(const std::vector<Event>& events, Event::Type t) {
    for (const Event& e : events) if (e.type == t) return true;
    return false;
}

static void testTurn() {
    Content c = make(20);
    c.settings.coolOff = 5;
    Battle b(c, 1);
    CHECK(b.selectGlass(0) == ActionResult::WrongPhase);
    drinkOne(b);
    CHECK(b.player().alcohol == 15 && b.bartender().alcohol == 15);
    CHECK(b.turn() == 2 && b.phase() == Phase::SelectTrick);
    CHECK(b.endTricks() == ActionResult::Ok);
    CHECK(b.playCard(0) == ActionResult::WrongPhase);
    CHECK(b.selectGlass(-1) == ActionResult::BadIndex);
    CHECK(b.selectGlass(3) == ActionResult::BadIndex);
}

static void testBust() {
    Content c = make(100);
    { Battle b(c, 1); drinkOne(b); CHECK(b.phase() == Phase::Lost); CHECK(b.endTricks() == ActionResult::WrongPhase); }
    c.settings.doubleBustWins = 1;
    { Battle b(c, 1); drinkOne(b); CHECK(b.phase() == Phase::Won); }
    c.settings.bustAtMax = 0;
    { Battle b(c, 1); drinkOne(b); CHECK(!b.over()); }
    c = make(50);
    c.settings.bartenderMax = 50;
    { Battle b(c, 1); drinkOne(b); CHECK(b.phase() == Phase::Won); }
    c = make(-10);
    { Battle b(c, 1); drinkOne(b); CHECK(b.player().alcohol == 0); }
}

static void testCoin() {
    Content c = make(100);
    c.settings.bartenderMax = 1000;
    c.settings.coins = 1;
    {
        Battle b(c, 1);
        drinkOne(b);
        CHECK(has(b.takeEvents(), Event::CoinFlipped));
        CHECK(!b.over() && b.player().alcohol == 99 && b.coins() == 0);
        drinkOne(b);
        CHECK(b.phase() == Phase::Lost);
    }
    c.settings.coinWinPercent = 0;
    { Battle b(c, 1); drinkOne(b); CHECK(b.phase() == Phase::Lost); }
}

static void testCards() {
    {
        Content c = withCard(make(10), CardOp::RevealGlass, 100);
        Battle b(c, 1);
        CHECK(b.playCard(0) == ActionResult::BadIndex && b.hand().size() == 1);
        CHECK(b.playCard(0, 2) == ActionResult::Ok && b.hand().empty());
        CHECK(b.glasses()[2].known && b.glasses()[0].known != b.glasses()[1].known); // the target and another one
        c.cards[0].value.fill(0);
        Battle one(c, 1);
        CHECK(one.playCard(0, 1) == ActionResult::Ok);
        CHECK(one.glasses()[1].known && !one.glasses()[0].known && !one.glasses()[2].known);
    }
    {
        Content c = withCard(make(20), CardOp::LowerAlcohol, 15);
        c.cards[0].second[0] = 3;
        Battle b(c, 1);
        CHECK(b.playCard(0) == ActionResult::NoEffect);
        drinkOne(b);
        CHECK(b.playCard(0) == ActionResult::Ok && b.player().alcohol == 5);
        CHECK(b.player().max == 97 && b.bartender().max == 100);
    }
    {
        Content c = withCard(make(10), CardOp::ExtraPick, 1);
        c.settings.startCards = 2;
        c.settings.glasses = 2;
        {
            Battle tight(c, 1);
            CHECK(tight.playCard(0) == ActionResult::NoEffect); // one glass is left for Fam
        }
        c.settings.glasses = 3;
        Battle b(c, 1);
        CHECK(b.playCard(0) == ActionResult::Ok && b.picksLeft() == 2);
        CHECK(b.phase() == Phase::SelectGlass);
        CHECK(b.playCard(0) == ActionResult::WrongPhase);
        b.selectGlass(0);
        CHECK(b.selectGlass(0) == ActionResult::BadIndex);
        CHECK(b.selectGlass(1) == ActionResult::Ok);
        CHECK(b.player().alcohol == 20 && b.bartender().alcohol == 10);
    }
    {
        Content c = withCard(make(10, 2), CardOp::RevealGlass, 1, 2);
        Battle b(c, 1);
        CHECK(b.playCard(0, 0) == ActionResult::NotEnoughTp);
        drinkOne(b);
        CHECK(b.tp() == 2 && b.playCard(0, 0) == ActionResult::Ok && b.tp() == 0);
    }
    {
        Content c = withCard(make(10), CardOp::RevealGlass, 1);
        c.cards[0].required = {10, 20, 30, 40};
        Battle b(c, 1);
        CHECK(b.playCard(0, 0) == ActionResult::NotDrunkEnough);
        drinkOne(b);
        CHECK(b.playCard(0, 0) == ActionResult::Ok);
    }
}

static void testCardLevels() {
    Content c = withCard(make(20), CardOp::ExtraPick, 1);
    c.settings.cardLevel = 3;
    c.cards[0].required = {1, 13, 25, 37};
    c.cards[0].second = {0, 0, 100, 100};
    Battle b(c, 1);
    CHECK(b.cardLevel(c.cards[0]) == 0 && b.playCard(0) == ActionResult::NotDrunkEnough);
    drinkOne(b);
    CHECK(b.cardLevel(c.cards[0]) == 2);
    drinkOne(b);
    CHECK(b.player().alcohol == 40 && b.cardLevel(c.cards[0]) == 3); // level 4 is not unlocked
    b.takeEvents();
    CHECK(b.playCard(0) == ActionResult::Ok);
    b.selectGlass(0);
    b.selectGlass(1);
    CHECK(b.player().alcohol == 60 && has(b.takeEvents(), Event::Halved)); // 40 more, halved
    CHECK(b.drunk() == 80);
    c.settings.startAlcohol = 11;
    c.settings.easierCards = 2;
    Battle easy(c, 1);
    CHECK(easy.player().alcohol == 11 && easy.bartender().alcohol == 11 && easy.cardLevel(c.cards[0]) == 2);
}

static void testProgress(const std::string& text) {
    Campaign c;
    std::string error;
    CHECK(parseCampaign(text, c, error));
    CHECK(c.levels.size() == 4 && c.rounds.size() == 5 && c.souls.size() == 8);
    for (const char* bad : {"\nname 1\n", "\nlevel 1\n", "\nsoul X 1 unknown 1\n", "\nsoul X 1 max_alcohol 1 MISSING\n",
                            "\nsoul X 1 card_level 5\n", "\nrewards 1 1 1 1\n", "\nplace 1 2\n", "\nround 1 5 6\n"})
        CHECK(!parseCampaign(text + bad, c, error) && error.find("line") == 0);
    CHECK(!parseCampaign("", c, error));
    CHECK(parseCampaign(text + "\nplace 1 2 3\nplace -4.5 5 6\n", c, error) && c.places.size() == 2);

    Progress p(c);
    Rng rng(7);
    const Settings base = make(1).settings;
    CHECK(p.battleSettings(base).bartenderMax == 60 && p.battleSettings(base).playerMax == 100);
    CHECK(p.drinkWithFam() && !p.drinkWithFam() && p.battleSettings(base).startAlcohol == 1);
    Progress::Reward r = p.finishBattle(false, 85, rng);
    CHECK(!r.won && r.coins == 10 && r.levels == 1 && p.level() == 2 && p.exp() == 5 && p.round() == 1);
    CHECK(p.hidden().empty() && !p.drankWithFam());
    r = p.finishBattle(true, 0, rng);
    CHECK(r.coins == 50 && p.coins() == 60 && p.round() == 2 && p.hidden().size() == 3);
    CHECK(c.souls[p.hidden()[0].soul].id == "CARDS_2");
    CHECK(p.hidden()[0].place != p.hidden()[1].place && p.hidden()[2].place == -1); // only two places
    CHECK(p.swallow(9) == SwallowResult::BadIndex);
    CHECK(p.swallow(0) == SwallowResult::Ok && p.cardLevel() == 2 && p.coins() == 10 && p.hidden().size() == 2);
    CHECK(p.swallow(0) == SwallowResult::TooExpensive && p.hidden().size() == 2);

    // Long game: the save restores the same state at every step.
    for (int i = 0; i < 60; ++i) {
        p.finishBattle(true, 40, rng);
        for (int k = 3; k-- > 0;) p.swallow(k);
        if (i % 2) p.drinkWithFam();
        Progress copy(c);
        CHECK(copy.load(p.save()) && copy.save() == p.save());
        CHECK(copy.maxAlcohol() == p.maxAlcohol() && copy.cardLevel() == p.cardLevel());
    }
    CHECK(p.cardLevel() == 4 && p.level() == 4 && p.expNeeded() == 0 && p.round() == 5);
    CHECK(p.battleSettings(base).cardLevel == 4 && p.maxAlcohol() >= 150);
    const std::string good = p.save();
    Progress q(c);
    for (size_t cut = 0; cut + 4 < good.size(); ++cut) CHECK(!q.load(good.substr(0, cut))); // truncated file
    // Save from the versions in French.
    Progress old(q);
    CHECK(old.load("pukey-3ds-sauvegarde 1\njoueur 1 0 42 0\ncombat 0 1 0 0 0\nfin\n") && old.coins() == 42);
    CHECK(old.save().find("pukey-3ds-save 1\nplayer 1 0 42 0\n") == 0);
    CHECK(!q.load("pukey-3ds-save 1\nplayer 99 0 0 0\nbattle 0 1 0 0 0\nend\n"));
    CHECK(q.level() == 1 && q.coins() == 0);

    Texts t;
    t.parse("# x\nA_1 one\\ntwo\nA_2 three\nB nothing\nempty\n");
    CHECK(t.get("A_1", "") == "one\ntwo" && t.get("C", "fallback") == "fallback" && t.keys("A_").size() == 2);
}

static void testZeroTp() {
    Content c = make(1, 1);
    c.settings.ruleEvery = 2;
    c.rules.push_back({1, "ZeroTP", RuleOp::ZeroCheerTp, 1});
    Battle b(c, 1);
    CHECK(b.activeRule() == -1);
    drinkOne(b);
    CHECK(b.tp() == 1 && b.activeRule() == 0);
    drinkOne(b);
    CHECK(b.tp() == 1 && b.activeRule() == -1);
    drinkOne(b);
    CHECK(b.tp() == 2);
}

static void testBartenderAvoidsKnownDeath() {
    Content c = make(100);
    c.settings.playerMax = 1000;
    c.settings.bartenderSight = 100;
    c.drinks[0].copies = 1;
    c.drinks.push_back({2, "Eau", 0, 0, 2});
    for (int seed = 0; seed < 200; ++seed) {
        Battle b(c, seed);
        drinkOne(b);
        CHECK(!b.over());
    }
}

static void testParser(const std::string& text) {
    Content c;
    std::string error;
    CHECK(parseContent(text, c, error));
    CHECK(c.drinks.size() == 5 && c.cards.size() == 3 && c.rules.size() == 1);
    CHECK(!parseContent("", c, error));
    CHECK(c.drinks.size() == 5); // a failure leaves the result untouched
    CHECK(!parseContent(text + "\ndrink 1 X abc 0 1\n", c, error));
    CHECK(error.find("line") == 0);
    CHECK(!parseContent(text + "\nsetting glasses 4\n", c, error)); // duplicate
    CHECK(parseContent(text + "\ndrink 9 Deux_mots 1 0 1\n", c, error) && c.drinks.back().name == "Deux mots");
    CHECK(!parseContent(text + "\ncard 9 X 0 0 0 0 0 lower_alcohol 1 1 1 1\n", c, error)); // missing limits
    CHECK(!parseContent(text + "\ninconnu 1\n", c, error));
    CHECK(!parseContent(text + "\nrule 2 X zero_tp 2 3\n", c, error)); // extra value
}

static void testManifest() {
    Manifest m;
    CHECK(crc32("123456789", 9) == 0xCBF43926u);
    CHECK(parseManifest("pukey-3ds-assets 2\ncbf43926 9 gfx/a.t3x\n0 0 b.txt\n", m) == ManifestResult::Ok);
    CHECK(m.size() == 2 && m["gfx/a.t3x"].crc == 0xCBF43926u && m["gfx/a.t3x"].size == 9);
    CHECK(parseManifest("pukey-3ds-assets 1\n", m) == ManifestResult::WrongVersion);
    for (const char* bad : {"", "autre 1\n", "pukey-3ds-assets 2\n", "pukey-3ds-assets 2\nzz 1 a\n",
                            "pukey-3ds-assets 2\n1 1\n", "pukey-3ds-assets 2\n1 99999999 a\n",
                            "pukey-3ds-assets 2\n1 1 a\n1 1 a\n"})
        CHECK(parseManifest(bad, m) == ManifestResult::Invalid);
    CHECK(m.size() == 2);
}

static std::string le(uint32_t value, int bytes) {
    std::string s;
    for (int i = 0; i < bytes; ++i) s += static_cast<char>(value >> (8 * i) & 0xFF);
    return s;
}

// A .wav file: RIFF header, then the chunks as given.
static std::string wavFile(const std::string& chunks) { return "RIFF" + le(4 + chunks.size(), 4) + "WAVE" + chunks; }
static std::string chunk(const char* id, const std::string& data) { return id + le(data.size(), 4) + data; }

static void testWav() {
    // IMA ADPCM, mono, 8-byte blocks: first sample 0, step 0, then the codes 7 0 F 8 0 0 0 0 (low half first).
    const std::string fmt = le(0x11, 2) + le(1, 2) + le(32000, 4) + le(16000, 4) + le(8, 2) + le(4, 2) + le(2, 2) + le(9, 2);
    const std::string block = std::string("\0\0\0\0", 4) + std::string("\x07\x8F\0\0", 4);
    const std::string adpcm = wavFile(chunk("fmt ", fmt) + chunk("LIST", "abcd") + chunk("fact", le(9, 4)) + chunk("data", block));
    const auto* data = reinterpret_cast<const uint8_t*>(adpcm.data());
    Wav w;
    CHECK(parseWav(data, adpcm.size(), adpcm.size(), w));
    CHECK(w.adpcm && w.channels == 1 && w.rate == 32000 && w.blockBytes == 8 && w.blockFrames == 9 && w.frames == 9);
    int16_t out[9] = {};
    decodeWav(w, data, out);
    const int16_t expected[9] = {0, 11, 13, -12, -15, -12, -9, -7, -5};
    CHECK(std::equal(out, out + 9, expected));
    // Header only, as for the music: the samples come later.
    CHECK(parseWav(data, w.dataOffset, adpcm.size(), w) && w.frames == 9);
    // fact shorter than the blocks: the padding is not played.
    const std::string shorter = wavFile(chunk("fmt ", fmt) + chunk("fact", le(5, 4)) + chunk("data", block));
    CHECK(parseWav(reinterpret_cast<const uint8_t*>(shorter.data()), shorter.size(), shorter.size(), w) && w.frames == 5);

    // 16-bit PCM, stereo, 2 frames.
    const std::string pcmFmt = le(1, 2) + le(2, 2) + le(44100, 4) + le(176400, 4) + le(4, 2) + le(16, 2);
    const std::string pcm = wavFile(chunk("fmt ", pcmFmt) + chunk("data", le(1000, 2) + le(0x10000 - 1000, 2) + le(0x8000, 2) + le(0x7FFF, 2)));
    data = reinterpret_cast<const uint8_t*>(pcm.data());
    CHECK(parseWav(data, pcm.size(), pcm.size(), w) && !w.adpcm && w.channels == 2 && w.frames == 2);
    int16_t stereo[4] = {};
    decodeWav(w, data, stereo);
    CHECK(stereo[0] == 1000 && stereo[1] == -1000 && stereo[2] == -32768 && stereo[3] == 32767);

    // Refused: not a .wav, 8 bits, a block that does not split into groups of 8 samples, cut before the samples.
    CHECK(!parseWav(reinterpret_cast<const uint8_t*>("RIFX0000WAVE"), 12, 12, w));
    const std::string bits8 = wavFile(chunk("fmt ", le(1, 2) + le(1, 2) + le(8000, 4) + le(8000, 4) + le(1, 2) + le(8, 2)) + chunk("data", "ab"));
    CHECK(!parseWav(reinterpret_cast<const uint8_t*>(bits8.data()), bits8.size(), bits8.size(), w));
    const std::string odd = wavFile(chunk("fmt ", le(0x11, 2) + le(1, 2) + le(32000, 4) + le(16000, 4) + le(7, 2) + le(4, 2)) + chunk("data", block));
    CHECK(!parseWav(reinterpret_cast<const uint8_t*>(odd.data()), odd.size(), odd.size(), w));
    CHECK(!parseWav(reinterpret_cast<const uint8_t*>(adpcm.data()), 30, adpcm.size(), w));
}

// Random games with the real tables: no inconsistent state, and always an end.
static void testRandomBattles(const std::string& text) {
    Content c;
    std::string error;
    if (!parseContent(text, c, error)) return;
    for (int seed = 0; seed < 5000; ++seed) {
        Battle b(c, seed), twin(c, seed);
        Rng rng(seed + 1000000);
        int steps = 0;
        for (; !b.over() && steps < 20000; ++steps) {
            const int glass = static_cast<int>(rng.below(5)) - 1;
            const int card = static_cast<int>(rng.below(6));
            const uint32_t action = rng.below(3);
            auto act = [&](Battle& x) {
                return action == 0 ? x.playCard(card, glass) : action == 1 ? x.endTricks() : x.selectGlass(glass);
            };
            CHECK(act(b) == act(twin));
            CHECK(b.player().alcohol >= 0 && b.bartender().alcohol >= 0);
            CHECK(b.tp() >= 0 && b.tp() <= c.settings.maxTp);
            CHECK(static_cast<int>(b.hand().size()) <= c.settings.maxHand);
            CHECK(static_cast<int>(b.glasses().size()) == c.settings.glasses);
        }
        CHECK(b.over());
        CHECK(twin.phase() == b.phase() && twin.turn() == b.turn());
    }
}

static std::string arguments(const std::string& text) {
    std::string found;
    for (char digit = '0'; digit <= '9'; ++digit)
        if (text.find(std::string("{") + digit + "}") != std::string::npos) found += digit;
    return found;
}

static void testStrings() {
    const Language all[] = {Language::English, Language::French, Language::Spanish};
    for (int i = 0; i < static_cast<int>(Str::Count); ++i) {
        const Str id = static_cast<Str>(i);
        for (Language l : all) {
            const std::string text = rawString(id, l);
            CHECK(!text.empty() && arguments(text) == arguments(rawString(id, Language::English)));
        }
    }
    CHECK(tr(Str::Turn, 3) == "Turn 3");
    setLanguage(Language::French);
    CHECK(tr(Str::GlassHolds, {"2", "{0}"}) == "Verre 2 : {0}"); // arguments are not expanded again
    setLanguage(Language::Spanish);
    CHECK(tr(Str::Turn, 3) == "Turno 3" && std::string(languageCode(language())) == "es");
    setLanguage(Language::English);
}

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    std::ifstream file(argv[1]);
    std::stringstream text;
    text << file.rdbuf();
    std::ifstream file2(argv[2]);
    std::stringstream text2;
    text2 << file2.rdbuf();
    testProgress(text2.str());
    testCardLevels();
    testTurn();
    testBust();
    testCoin();
    testCards();
    testZeroTp();
    testBartenderAvoidsKnownDeath();
    testParser(text.str());
    testManifest();
    testWav();
    testStrings();
    testRandomBattles(text.str());
    std::cout << (failures ? "FAILED" : "OK") << "\n";
    return failures != 0;
}
