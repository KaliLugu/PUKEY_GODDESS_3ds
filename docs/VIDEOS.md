# The game's videos

What each video of the game shows, and where the port plays it. Read in December 2026 from the sheets of `make movie-sheets` (8 frames per video). "Probably" and "?" mark readings of the images, not of the game's data.

**TYPEA, TYPEB and TYPEC mean the same thing in every family: Fam sober, tipsy, very drunk.** Thresholds proposed for the port, to be checked: a third and two thirds of her limit.

The port keeps the square around Fam (`crop=ih:ih`). Only STANDBY_A_TYPEC_06 goes beyond it, and the end of PUKE_A_06 a little. Drawing her in a rectangle as wide as the whole frame (356×200 on the top screen, same centre) would show them without moving the others.

The steps refer to the list at the end.

## Fam (`T_FAM_`)

| Video | s | What it shows | In the port |
|---|---|---|---|
| STANDBY_A_TYPEA_01 | 2.0 | idle loop, arms behind her back, small smile | idle (`fam_idle`) |
| STANDBY_A_TYPEA_MABATAKI | 2.0 | _01 with a blink at the end | idle, now and then (`fam_idle_2`) |
| STANDBY_A_TYPEA_02 to _15 | 2.0 | the same loop and body, only the face changes: 02 smug, 03 pleased grin, 04 very drunk and drooling, 05 happy with eyes closed, 06 calm with eyes closed, 07 mild surprise, 08 bored, 09 serious, 10 menacing shadow, 11 side-eye, 12 woozy, 13 like 03 with tear streaks?, 14 comic shock, 15 laughing | expressions, step 4 |
| STANDBY_A_TYPEA_CLOSE | 0.1 | still, eyes closed (the face of _06) | |
| STANDBY_A_TYPEB | 1.0 | tipsy idle loop: hiccups, spiral eyes | idle when tipsy (`fam_drunk`) |
| STANDBY_A_TYPEB_02 | 0.5 | fist pump, eyes shut | ? |
| STANDBY_A_TYPEC_03 | 0.3 | very drunk idle loop, standing: red tint, spiral eyes, drool | step 3 |
| STANDBY_A_TYPEC_01, _04 to _07 | 0.3–2.0 | very drunk, mostly fallen behind the counter: only her head peeking up (01), her arm making horns (05), her hand tossing and catching a glass at the far left of the frame (06); squashed flat (07); black ink shapes, the start of PUKE_A_06 (04) | step 3, now and then |
| CHEERS_A_TYPEA | 1.0 | raises a full glass, composed; follows STANDBY_A_TYPEA_01 seamlessly | toast (`fam_toast`) |
| CHEERS_A_TYPEA_Still | 0.3 | first frame of CHEERS_A_TYPEA | |
| CHEERS_A_TYPEB | 1.3 | rowdy toast, giggling, glass flung up | step 3 |
| CHEERS_A_TYPEC_01, _02 | 1.3, 3.5 | very drunk toasts: from behind the counter, only her head and raised glass (01); downs it, drops behind the counter, comes back up very drunk (02) | step 3 |
| DRINK_A_TYPEA_01, _02 | 3.3, 3.6 | sips; ends deadpan (01), or a shock gag then a cheer (02). Probably a weak and a strong drink | 01 today (`fam_drink`), 02 step 3 |
| DRINK_B_TYPEA_01, _02 | 2.7, 2.9 | pours the glass into her mouth from above, the same two endings | step 3, alternative to DRINK_A |
| DRINK_A_TYPEC_01, _02 | 3.5, 4.4 | chugs, leaning far back; ends stunned (01), or cheering then smug (02) | step 3 |
| DRINK_A_KEY | 2.9 | swallows a key | the key, not in the port |
| RESULT_A_TYPEA_02, RESULT_A_TYPEB_02 | 0.6 | happy bounce, same body, sober or tipsy face | after a toast that nobody loses?, step 3 |
| RESULT_A_TYPEC | 1.0 | manic dance loop | the same, very drunk |
| SHUFFLE_A_TYPEB | 1.0 | sweeps her hand and ends palm up: "go ahead" | when the glasses are served, step 3 |
| BOW_A | 1.5 | bows, then looks at you | start of a battle?, step 3 |
| PUKE_A_03, _04, _05, _06 | 1.0, 5.0, 1.0, 5.5 | two pairs, by their drawing: holds it in and sinks out of view (03), then frantic, loses control (04); a still of her pouring a black stream, in another style (05), then black splashes only (06). 03, 04 and 06 end empty, and none continues the previous one | her defeats, one at random: 03+04 (`fam_lose`), 05+06 (`fam_lose_2`) |
| WIN_A_TYPEB | 0.5 | gloating laugh, loops | her victory (`fam_win`) |
| SUGGEST_A_TYPEA, B, C | 0.6 | hands on her chest, then palms up: "how about it?" | her rules, not in the port |
| YES_A_TYPEA, B, C | 0.4 | double finger guns | her rules, or accepting a challenge?, step 5 |
| RULE_CUTIN | 1.7 | without Fam: a panel with an ink sketch pops in and out | her rules, not in the port |

## Player (`T_PLAYER_`, first person)

All but BLOODVOMIT have an opaque ornate border, which shrinks in at the start and leaves at the end.

| Video | s | What it shows | In the port |
|---|---|---|---|
| LIGHTER_A | 3.4 | lights a lighter | Check (`card_010`) |
| TWOHAND_A | 6.0 | two open hands close into fists; no drinking | Double-Fist (`card_020`) |
| ICEPICK_A | 3.4 | an ice pick above the other palm, cut to black | Cool Off (`card_030`) |
| BLOODVOMIT_A | 2.9 | black, then a bloody palm; no border | the player's defeat, probably (`player_puke`) |
| BELL_A | 3.4 | rings a hand bell | Madnessbell, not in the port |
| COINTOSS_A_01 | 1.3 | flicks a coin, no result shown | Heavenhell, not in the port |
| DOPING_A | 4.2 | syringe | Doping, not in the port |
| HAMMER_A | 3.4 | judge's gavel | Breakthrough, probably; not in the port |
| PRAY_A | 4.2 | prays before a horned creature between two candles | Demonblessing, not in the port |
| PRAY_SOUL_A | 4.2 | the same prayer without the creature | souls? |
| PUKEYKISS_A | 12.3 | cuts to an illustrated scene of Femme up close | Pukeykiss, not in the port |
| RESETSHOT_A | 6.0 | flintlock pistol, cut to black | Resetshot, not in the port |

## Steps

1. **Done**: her defeats (PUKE_A_03 to _06, in two variants drawn at random), the whole Double-Fist video, an idle made of STANDBY_A_TYPEA_01 and its blink only.
2. Animations loaded when needed, instead of all at startup: everything listed here weighs about 45 MB at the port's quality, for a budget of 24 MB (`docs/DESIGN.md`, section 6). Probable method: read the files ahead of time (the screen knows the coming events), keep a limited cache.
3. Her three levels of drunkenness during a battle: idle (and the gags when very drunk), toast, drink (weak or strong), reaction after a toast, glasses served, bow at the start.
4. The 15 expressions as reactions to what happens. The body is the same in all of them: one frame each is enough.
5. Bar room: bow, shared drink at her level, YES when the player accepts the challenge.
6. With the features the port does not have yet: Fam's rules, the other cards, the key, the souls.

To check, by playing the game or in Azahar: the moments marked "?".
