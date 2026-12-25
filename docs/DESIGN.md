# 3DS port of PUKEY GODDESS SHOT TRICK: design

Version 0.4, December 24, 2026.

> **Project rule: no game asset is provided with the port.** Each player uses the assets from their own copy of the game, converted on their PC and then placed on their SD card. Only tolerated exception: the icon. Details in section 4.

**Reliability of the information**

- **[C] Confirmed**: the name exists in the index of the paks or in the executable.
- **[A] Assumption**: interpretation of a name, to be checked by playing.
- **[?] Unknown**: value to be noted.

Since version 0.3, the help texts and part of the data have been read. **Section 2b prevails** when it contradicts an assumption of section 2.

## 1. Goal

First milestone: **a complete battle on New 3DS**, from the start to victory or defeat.

| Included | Excluded for now |
|---|---|
| 1 fixed scene, 1 opponent (Fam) | Exploration (`SearchMode`), souls, keys |
| 5 drinks, 3 cards, 1 Fam rule | Progression, difficulties, Challenge mode |
| Coin flip, alcohol gauges | Videos, event scenes, 10 endings |
| 1 music track, a few sound effects | Save, translations |

The bar room, the progression, the save and the translations have been added since.

## 2. Rules

### Entities

| Entity | Useful fields | Source |
|---|---|---|
| Drinker (player, bartender) | current alcohol, max alcohol, TP, alcohol state | [C] `CurrentAlcohol`, `AlcoholMax`, `EBCS_DrinkerAlcoholState` |
| Drink | id, alcohol, effects | [C] `DA_Drink_*`, `BCS_Drink` |
| Glass | drink, multiplier, visible or hidden | [C] `BCS_Glass`, `MultiplyGlassAlcohol`, `OpenGlassAlcohol` |
| Card ("trick") | id, level 1 to 4, alcohol condition, effects | [C] `RequiredAlcohol`, 4 images per card |
| Fam rule | id, draw weight, condition, combo partner | [C] `BCS_WeightedFamSkillItem`, `FamSkillCombos` |
| Drink deck | template, rules, bonus | [C] `DA_DeckTemplate00` to `03`, `CalcDrinkDeckBonus` |

TP = probably "trick points", spent to play cards [A].

### Course of a turn

The states are [C] (`GA_MainGameState_*`). **Their order is [A].**

```
Start
  -> CustomDeck              choice of the drink deck
  -> SuggestChangeRules      Fam suggests a rule
  -> DrawCard / ChoiseSkillItem
  -> PlayDrinkToBoard        the glasses arrive on the board
  -> ShuffleDrinksOnBoard
+-> SelectTrickCard          the player plays a card or passes
|   SelectGlassPlayer
|   SelectGlassBartender
|   SelectedGlassBoth
|   Cheer                    both drink, alcohol rises
|     |- BustPlayer    -> CoinFlip ? -> GameOver
|     |- BustBartender -> victory
|     '- BustBoth      -> [?] who wins
|   ReduceAlcohol            recovery ("cool off")
+-- next turn
```

`1stCheers` also exists [C]: probably the opening toast [A].

### Drinks (12) [C]

| Id | Name | Milestone 1 |
|---|---|---|
| 010 | Hellmouth | yes |
| 020 | Hellquila | yes |
| 030 | Water | yes |
| 040 | Hellspiritus | yes |
| 050 | Lucifabsinthe | |
| 060 | Belphemead | |
| 070 | Asmoretto | |
| 080 | Satavodka | yes |
| 090 | Mamontreau | |
| 100 | Leviavit | |
| 110 | Beelzebourbon | |
| 120 | Astarquila | |

Drink effects found [C]: alcohol added and multiplied, alcohol depending on the round, random TP.

### Cards (12, with 4 levels each)

Names and ids [C]. Effects [A], unless stated otherwise.

| Id | Name | Supposed effect | Milestone 1 |
|---|---|---|---|
| 010 | Check | reveals the alcohol of a glass | yes |
| 020 | Twohand | choose or drink two glasses | yes |
| 030 | Cooldown | lowers the player's alcohol | yes |
| 050 | Heavenhell | changes a drink on a coin flip | |
| 060 | Madnessbell | [?] | |
| 070 | Pukeykiss | [?], resolved after the toast | |
| 080 | Breakthrough | [?] | |
| 090 | Demonblessing | [?] | |
| 100 | Resetshot | [?] | |
| 110 | Doping | [?] | |
| 500 | Demonliver | probably passive | |
| 510 | Baddrunk | probably passive | |

### Fam's rules

There are 19 `DA_FamSkillItem` sheets and 13 named effects [C]: Armageddon, Astakila, BrainFog, Chaser, DevilEdict, Hangover, HellSpiritus, InfernoSeven, Restriction, ReverseGlassSelect, SuddenDeath, TrickTax, ZeroTP.

Milestone 1: **ZeroTP**. The game contains `ForceZeroCheerTP` [C]: the toast earns no TP [A].

### Fam's choice of glass

The algorithm comes from a sheet, `DA_Fam_SelectGrassAlgorithm` [C], whose content is [?]. In the meantime: weighted random draw, which avoids a glass known to be fatal.

## 2b. Rules read in the game

- **Goal**: choose among 3 glasses. The first to exceed their intoxication limit throws up and loses.
- **Drinks** (default strength): Hellmouth 1, Hellquila 5, Water -3, Hellspiritus 9. First deck: 3 Hellmouth and 3 Hellquila.
- **Cards**: no TP cost, but a required intoxication level.
- **Check**: shows a glass; 30, 60 then 90% chance to show a second one at levels 2 to 4.
- **Double-Fist** (`Twohand`): drink two glasses, moving straight on to the choice; 10, 25 then 50% chance to halve the intoxication gained at levels 2 to 4.
- **Cool Off** (`Cooldown`): intoxication -8, -8, -8, -10 and limit -3, -2, -1, -1 depending on the level.
- **Fam's rule**: it changes every time Fam has drunk 3 glasses. It can be refused by paying.
- **Coins**: a currency (changing deck or rule, upgrades), not a second chance.

The port has neither Fam's rules nor the coin purchases made during a battle.

### Between two battles: the bar room

Read in the game:
- Talking to Femme offers "Challenge Femme", "Continue Exploring" and "One Drink, One Chat". For this shared drink, the player still chooses among 3 glasses, but they always hold the drink worth 1 intoxication (Hellmouth). Both of them start the next duel with that 1 intoxication. Once per visit.
- Cards have 4 levels. A level is active when it is unlocked and intoxication is high enough: 1, 13, 25, 37 for Check; 2, 14, 26, 38 for Double-Fist and Cool Off.
- Levels 2 to 4 are unlocked by swallowing "Lost Souls" I, II and III. Other souls raise the intoxication limit or help for a single battle.
- The alcohol drunk is the experience. 20 levels: limit from 15 to 34, more cards in hand.
- Femme's limits per round: 6, 12, 18, then 36, 42, 48, 66, 72, 78, 108, 138, 168.

Chosen for the port, to be reviewed: coins earned (60 per win, +10 per round cleared, 15 per defeat), 3 souls per win, the card soul always present, a defeat replays the same round.

Interpreted: the price of souls (50, a value shared by all those included) and the first experience column (the table has two).

Not included: sin, cursed, silver and gold souls, "Change", the restroom, Femme's bedroom, rabbits and paintings.

## 3. Architecture

C++17, devkitARM, libctru, citro2d and citro3d.

```
src/           the game that runs on the console
  main.cpp     start, main loop, title and setup screens
  core/        pure rules, without any 3DS dependency
    battle     state machine
    content    drinks, cards, rules and settings read from a file
    progress   levels, rounds, souls and save
    manifest   list and checksums of the asset pack
    wav        reading of the sounds (.wav, PCM or IMA ADPCM)
    strings    the port's own texts, in English, French and Spanish
    rng        generator with a fixed seed
  platform/    3DS: rendering, sound, console language, loading, save file
  ui/          battle, bar room, drawing, inputs
  shaders/     GPU code, built into the executable
data/          placeholder tables, invented for the project
icon/          icon of the port
cia/           what the .cia adds: makerom description, banner and jingle, all original
tools/         PC tools: battle in the terminal, placeholder images, 3D scenery, manifest
converter/     PC tool: copy of the game -> folder for the SD card
site/          the same conversion, in a browser
tests/         tests of src/core/, run on PC
docs/          this document
build/         everything that is generated, never committed
```

There is no `romfs/` folder: the executable embeds nothing but its code and its shader, and the game's assets must never go there (section 4). If the project gets files of its own to ship, such as original sounds or a font, they go in `romfs/`.

**Main choice: `src/core/` also compiles on PC.** The rules are tested without a console or an emulator, and fixing them does not touch the display.

### Languages

The game follows the language of the console: English, French or Spanish. Any other language gives English.

- **The port's texts** are in `src/core/strings.hpp`, one line per text with its three translations. A missing translation does not compile, and the tests check that the three versions use the same `{0}`, `{1}`... arguments.
- **The game's texts** come from the player's copy: the converter writes `data/text_en.txt`, `text_fr.txt` and `text_es.txt`, including the names of drinks and cards. The game loads English, then the console's language on top.
- **To add a language**: a column in `src/core/strings.hpp`, its code in `src/core/strings.cpp`, its console code in `src/platform/language.cpp`, its position among the game's 15 languages in `LANGUAGES` (`converter/convert.py`), then its description in the `Makefile`. The console's font must have its characters.
- `make 3ds AUTOTEST=1 AUTOTEST_LANGUAGE=Spanish` builds an automatic tour in a given language, whatever the console's.

The game has two Spanish versions; the port uses the one from Spain. Its word for the intoxication limit is "Límite de cogorza", hence "cogorza" in the port's texts.

### Effects

The game has one class per effect. Here, an effect is data: a type, a target, a moment and one value per level.

```cpp
enum class Op      : uint8_t { AddAlcohol, MulAlcohol, RevealGlass, RemoveGlass,
                               SwapDrink, SelectTwice, ReverseSelect,
                               FixCoin, SkipCoin, SetTP, CancelRule };
enum class Target  : uint8_t { Self, Opponent, Glass, CenterGlass, AllGlasses };
enum class Trigger : uint8_t { OnPlay, OnSelect, OnCheer, OnCoinFlip, OnTurnEnd };

struct Effect { Op op; Target target; Trigger when; int16_t value[4]; };
```

The game's forty or so effects should come down to 10 to 15 operations [A].

The logic emits events (`GlassRevealed`, `AlcoholChanged`...) that the display plays in a queue. It never waits for an animation.

## 4. Assets on the SD card

### Rules

1. The repository, the `.3dsx` and the `.cia` contain **no** file from the game, except the icon (see below): no image, sound, video, font, text or data table. This also applies to converted versions.
2. The port reads assets **only** from the SD card, never from `romfs`.
3. The converter works on the player's installed copy. It downloads no asset.
4. Folders of extracted or converted assets are excluded from git, and no link to already converted assets is published.
5. Only the placeholder assets created for the project may be distributed.

> **Only tolerated exception: the icon of the `.3dsx` and the `.cia`.** `icon/icon-game.png` (48x48) shows a glass from the game on an original background. It is a bet on the studio's tolerance, not an authorization. No other file may claim it.
>
> To remove it: put `ICON ?= icon/icon.png` in the `Makefile` (entirely original icon), delete `icon/icon-game.png`, publish a new release, then remove the mentions of the exception (here, `README.md`, `src/core/strings.hpp`).

### The two formats

`make 3ds` gives a `.3dsx` for the Homebrew Launcher, `make cia` a `.cia` for the HOME Menu, from the same executable. Both read `sdmc:/3ds/pukey-3ds/`. The `.cia` has no RomFS. Its title ID, `000400000F9A3D00`, must never change: the console would see another application. The version comes from `version.txt`, raised by release-please (see `README.md`, section Releases).

### The player's steps

1. Own the game and install it on a PC.
2. Run the converter, giving it the game's folder.
3. Copy the resulting folder to the SD card.
4. Start the port.

### Folder on the SD card

```
sdmc:/3ds/pukey-3ds/
  pukey-3ds.3dsx
  save.txt             the player's progress, never touched by the converter
  assets/              produced by the converter
    manifest.txt       format version, list, sizes and checksums
    gfx/               .t3x textures and .m3d scenery
    anim/              animation sheets
    data/battle.txt    drinks, cards, rules, settings
    data/progress.txt  levels, rounds, souls, places, doors (required)
    data/anim.txt      list of animations (optional)
    data/text_en.txt   the game's dialogues and texts, one file per language (optional)
    audio/             sound effects, and music in audio/music/ (optional)
```

`font/` (`.bcfnt` fonts) is planned but not read yet.

### Conversion site

`make site` makes `build/site/`, a page that does all of this in the browser: the player gives the files of their game and gets a zip with the `assets` folder for their SD card. Nothing is uploaded, and the site contains no asset. The port itself is distributed separately, in the GitHub releases (`.3dsx` and `.cia`). The same `converter/convert.py` runs there, with the tools compiled to WebAssembly. Details in `site/README.md`.

### Checks at startup

| Situation | Reaction |
|---|---|
| No `assets/` folder | screen explaining how to convert one's copy |
| Format too old | message asking to run the converter again |
| Missing or damaged file | name of the file displayed, no crash |

During development, `make assets` makes a placeholder pack in the same format, drawn by `tools/placeholder.cpp`. The executable reads it from the SD card like a real pack: there is no special mode.

### Files expected by the current version

One image per `.t3x` file, in `gfx/`. Sizes are free: the image is stretched to its place on the screen.

| File | Placeholder size |
|---|---|
| `background` | 400x240 |
| `table` | 400x80 |
| `fam_idle`, `fam_drink`, `fam_win`, `fam_lose` | 160x200 |
| `glass_hidden`, `drink_<id>` | 48x64 |
| `card_<id>` | 64x88 |

`logo` is optional.

Animations are optional too. `data/anim.txt` gives "name, frames/s, number of sheets" and each sheet is `anim/<name>_<n>.t3x`, 1024x1024 at most. Without an animation, the still image of the same name is displayed. Names used: `fam_idle` (and `_2`, the same with a blink), `fam_drunk`, `fam_toast`, `fam_drink`, `fam_win`, `fam_lose` (and `_2`, `_3`...: her other defeats), `player_puke`, `card_<id>`, `title`. At the end of a battle, one of the `fam_lose` variants, drawn at random, is played once before the result; when the player loses, `player_puke` covers the scene and `fam_win` loops. In `converter/convert.py`, an animation can join several of the game's videos with `+`. `make movies MOVIES=T_FAM_` lists these videos and their length; [VIDEOS.md](VIDEOS.md) says what each one shows and where the port plays it.

Sounds are optional too. The console needs its DSP firmware to play them, `sdmc:/3ds/dspfirm.cdc`, dumped from the Rosalina menu (Miscellaneous options, Dump DSP firmware); without it, the title screen says so. They are `.wav` files in IMA ADPCM at 32 kHz, made by the converter from the `EFFECTS` and `MUSIC` tables of `converter/convert.py`:

- `audio/<name>.wav`: effects, in mono, kept in memory. `<name>-2.wav`, `<name>-3.wav`... are variants, one played at random. Names played: `cursor`, `confirm`, `cancel` (menus), `card_draw`, `card_play`, `glasses` (served), `glass_take`, `reveal`, `cheers` (the toast), `drink`, `coin`, `fam_puke`, `player_puke`, `fam_laugh`, `win` and `lose` (the result shows), `soul` (swallowed).
- `audio/music/<name>.wav`: music, in stereo, read from the SD card by a thread of its own, and looped: `title`, `bar` (the bar room), `battle`. When one is missing, the current one goes on. After the last glass of a battle, the music stops.

`make sounds` lists the game's sounds, their format and length, and `make sound-files` also writes them to `build/sounds/`, to listen to them.

The bar is the game's real 3D scene, drawn in real time:

- `converter/scene.py` reads the levels `LV_Sandbox_MainGame_Env` and `_Prop`: models, positions, materials.
- `tools/decor.cpp` simplifies the models, keeps the triangles visible from the battle camera (70° field of view, read in the game) and precomputes the lighting, approximated from the level's lamps. Result: `gfx/bar.m3d`, about 10,000 triangles, and the textures `gfx/bar_<nn>.t3x`. Preview on PC: `build/bar-preview.ppm`.
- `src/platform/bar.cpp` draws two layers: behind Fam (shelves, walls), then in front of her (table and objects).

Scenery effects, all read in the game then simplified:

- candle flames (`anim/flame_0.t3x`, positions in `bar.m3d`) with a flickering glow;
- pink panels behind the bottles, with varying intensity, and their glow;
- pinkish fog, denser near the floor, stored in the alpha of the vertices;
- drunkenness (`src/platform/drunk.cpp`): from a third of the player's limit, the scene waves, doubles and darkens at the edges. Texts are never distorted.

The room to walk in is `gfx/room.m3d`, made by `tools/room.cpp`: about 38,000 triangles visible from the free floor, sorted into blocks, and a floor map in 10 cm cells. It shares the bar's textures. Images used: `fam_standing`, `soul_card`, `soul_strength`, `soul_passing`. Without it, the spots are offered in a list.

Progress is saved in `sdmc:/3ds/pukey-3ds/save.txt`, next to the `assets/` folder: replacing the assets does not erase it. Saves from the versions in French (`sauvegarde.txt`) are still read.

Without `bar.m3d` (placeholder pack, or screenshot provided with `BACKGROUND=`), the `background` and `table` images are the scenery.

`<id>` has 3 digits and comes from `data/battle.txt`.

This rule avoids redistributing the game's content. It is not an authorization from the studio: its agreement is still preferable before any publication.

## 5. Screens and controls

| Screen | Content |
|---|---|
| Top, 400x240 | Fam, table, glasses, alcohol gauges, dialogues |
| Bottom, 320x240 | hand of cards, choice of glass, description, Pass button |

| Original action [C] | 3DS |
|---|---|
| Directions | D-pad, circle pad |
| Interact / Confirm | A, or touch |
| Back | B |
| Menu | START |
| Previous / Next Tab | L / R |
| Camera | C-stick (New 3DS), later milestone |

Stereo: 4 2D layers (background, Fam, table, effects), shifted according to the 3D slider.

### Bar room

Circle pad: walk. C-stick, L/R, D-pad left/right or stylus dragged on the map: look. A: act. Y: cards and their levels. B: close.

## 6. Technical budget

Target: New 3DS, 30 frames/s at least. Basis: 64 MB, the default application memory of the older 3DS, to keep that option open.

| Item | Budget |
|---|---|
| Code, stack, data | 6 MB |
| Scenery and interface | 6 MB |
| Fam's animations | 24 MB |
| Cards, glasses, effects | 8 MB |
| Audio | 4 MB |
| **Total** | **48 MB** |
| Margin | 16 MB |

Cost of one image of Fam in ETC1A4 (1 byte per pixel):

- 256x256: 64 KB, about 380 images in 24 MB;
- 512x256: 128 KB, about 190 images.

Rules to follow:

- textures of 1024x1024 at most, with power-of-2 dimensions;
- animations at 12 frames/s, loaded by group and freed after use;
- mouth and eyes in separate layers. The game already has `T_FamMouth_*` images [C];
- music streamed from the SD card, sound effects in memory (done: IMA ADPCM at 32 kHz, 16 KB/s per channel on the SD card).

## 7. Steps

| Step | Finished when |
|---|---|
| 1. Rules on PC (**done**, placeholder values) | a simulated battle runs to the end, tests pass |
| 2. 3DS skeleton (**done**) | the `.3dsx` starts in Azahar and displays both screens |
| 3. Playable battle (**done in Azahar**, to be tried on a console) | a full game with placeholder images |
| 4. SD loading (**done**) and presentation (sound: **silent so far**, see section 9) | assets read from the SD card, help screen if they are missing, animations, sounds and stereo, within the memory budget |
| 5. Converter (**done** for battles: images, names, drinks) | a copy of the game gives an `assets/` folder that the port loads |
| 6. Bar room (**done in Azahar**) | walk, talk to Femme, swallow souls, resume the game |
| 7. Real console (**starts and plays**, tested in French; frame rate to be measured) | stable 30 frames/s on New 3DS |
| 8. All of Fam's videos (**identified**, see [VIDEOS.md](VIDEOS.md)) | each one played at its moment, within the memory budget |

## 8. To be confirmed by playing

1. Starting intoxication limit: 15 for the player, 18 for Fam? (Fam: 6, 12 and 18 found in `DA_GameLevel_01`.)
2. Does one lose at the limit, or only beyond it?
3. Number of cards drawn per turn.
4. Price of souls and coins earned per win.
5. Result if both exceed their limit at the same time.

These settings are marked (?) at the top of `converter/convert.py`.

## 9. Known problems

1. **No sound yet** (December 2026). `dspfirm.cdc` is in `sdmc:/3ds/`, and still nothing plays. Leads, in order:
   - Does `make sounds SOUNDS="FocusButton bgm010"` give a length? The game stores its sounds as Unreal Bink Audio (`ABEU`). `sound.readable()` puts its blocks under a `.binka` header for ffmpeg, a header written from memory, not tested.
   - After `make azahar-game`, is there an `audio/` folder in `build/game-assets/`, with `audio/music/`, and are its files in `manifest.txt`?
   - Does the game show "Pas de son…" at startup? Then NDSP did not start: firmware, or `ndspInit` failing.
   - Otherwise, the playing itself (`src/platform/audio.cpp`): ADPCM format, volume, mixer.
