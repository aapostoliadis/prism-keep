# Prism Keep — mechanics sheet

Prism Keep is a lane-defense game with a fusion mechanic. This sheet lists the rules and the numbers the game runs on. Every rule, number, name, shape, colour, text and line of code here is Prism Keep's own.

How to read the "Notes" column:
- **tuning**: a balance number. It can change between builds; `Source/Game/PrismData.cpp` and `PrismData.h` hold the live values.
- **rule**: how something behaves, not a number to tune.
- **look**: presentation only; it does not change play.

Units: 1 tile = 1 m = 100 Unreal units (uu). Times are in seconds.

## Board
| Value | Number | Notes |
|---|---|---|
| Lanes × columns | **6 × 9** (Frontier field: 13, at most 15) | rule |
| Lane depth | 1.074 tiles (107.4 uu) | look: tiles are a little deeper than they are wide |
| Foe spawn x | 9.9 tiles | rule: just past the last column |
| Foes become targetable | x ≤ 9.3 | rule |
| Ward pylon x | −0.5, one per lane, fires once | rule |
| Ward pylon run | once set off it runs down its lane at **3.70 tiles/s** and clears every foe it reaches (a boss takes 5000 instead) | tuning |
| Defeat line | x < −1.0 with no pylon left in that lane | rule |

Controls: left-click a card (or press keys 1-9, 0 and - for the 11 cards), then left-click a tile to place it. Drop a card on an occupied tile to **fuse**. Glow motes fly to the counter on their own (G turns that off; then left-click a mote to collect it). To dig up a defender, press Q or click the shovel slot, then click it. Right-click or Esc cancels. P pauses. Tab opens the recipe book. R restarts and M returns to the menu (both ask first).

## Resource: glow
| Value | Number | Notes |
|---|---|---|
| Sky mote interval | **7 s** | tuning |
| Sky mote column | random column 3..8 | rule |
| Sky mote value | **25** | tuning |
| Boss Rush mote interval | 6 s | tuning |
| Starting glow | **500** (Boss Rush 600) | tuning |
| Mote lifetime | none: motes never fade | rule |
| Mote hop (from a glowbud) | side speed random ±1.11 tiles/s, up 2.96 tiles/s, gravity 8.89 tiles/s², lands 0.37 tiles below its start | look |
| Mote glide (collection) | each frame pos = lerp(pos, counter, clamp01(dt × 5)), collected within 0.74 tiles | look |
| Mote click radius | 44 px at 720p | rule |

## Base defenders (cards)
| Card | Cost | Recharge | HP | Attack | Notes |
|---|---|---|---|---|---|
| Glowbud | 50 | 7 | 320 | +25 glow every **24 s × a random 0.95–1.05**, the first after 6 s | tuning |
| Shard Spitter | 100 | 7 | 320 | 1 bolt, 20 dmg, every **1.4 s** | tuning |
| Basalt Block | 50 | 28 | 3600 | none | tuning |
| Spark Trap | 25 | 28 | 320 | arms after a **random 13–15 s**, then 1700 dmg on its tile and it is used up | tuning |
| Rime Prism | 75 | 45 | 320 | 1 s after placing it **freezes every foe on the board** for **4 s** and hits each frozen one for 20 dmg; bosses are not frozen but **chilled for 15 s**; then it is used up | tuning |
| Flare Bloom | 140 | 45 | 320 | 1 s after placing it deals 1700 dmg in a 3×3 area and is used up | tuning |
| Gulpvine | 140 | 7 | 320 | swallows the nearest non-boss foe 0–**1.4** tiles ahead, then chews for 38 s and can't swallow again until done | tuning |
| Slamstone | 50 | 28 | 320 | ready at once; when a foe comes within **1.05** tiles it leaps onto it for 1700 dmg and is used up | tuning |
| Cinderpod | 120 | 45 | 320 | 1 s after placing it deals 1700 dmg to **every foe in its lane** and is used up | tuning |
| Mistcap | 75 | 7 | 320 | mist cloud every 1.4 s, 20 dmg to every foe up to **5.0** tiles ahead, **passing through shields** | tuning |
| Pebblesling | 100 | 7 | 320 | lobs a stone every 2.8 s that lands on the first foe (over shields), 40 dmg to that foe only, no splash | tuning |

Bolts travel **4.44 tiles/s** and hit the first foe they meet in their lane. Shooters fire only when a foe is ahead of them in their lane and on screen. A lob counts as a hit within 0.45 tiles of its landing point.

## Fusions (drop card B onto placed defender A, in either order)
Every recipe works in either order. Fusing costs the dropped card's glow and starts that card's recharge. The result starts at full HP, at the average rank of its inputs rounded down (a tray card counts as Lv 1, a triad catalyst counts too; clamped to the max rank). If every input is at max rank, or any input is already Honed, the result is Honed: it gets a gold faceted outline and one trait, checked in this order with the first match winning (shooters, so a wall that also shoots takes this one: straight bolts pierce one extra foe, lobs hop once more, and a splash shell bursts, hops once and bursts again; walls: reflect 15% of bite damage to the biter; producers: one bonus mote per payout; sprays: +1 tile reach). Honed stays through glove moves, the Unweaver and later fusions, and is lost when the piece is removed or sold. The hover hint shows "starts Lv N, Honed". Any other pair is refused ("no fusion", or "close..." when it touches a hidden recipe, see below) and nothing is spent. The recipe book (Tab) and the Codex list the full set, including three-way fusions.

A three-way fusion (triad) drops a card on a placed defender while an unranked catalyst stands next to it; the catalyst is used up. A lane triad wants the catalyst left or right of the target in the same lane; a column triad wants it directly above or below, in the same column. The Codex tags each triad "lane" or "column". The Triad lattice shop row opens six triads, three of them new tier-2 hybrids: Scaldcrag (Rime Prism + Cinderpod, Basalt Block above or below), Arcthistle (Spark Trap + Mistcap, Gulpvine above or below) and Sunforge (Glowbud + Flare Bloom, Slamstone beside). Five more triads open with the Day 18 clear and are second routes to ultimates (Lumenarch, Stormlattice, Aegisfold, Cinderfall, Quakespire): one apex, its card and the fusion that would have made the partner apex. A triad route to an ultimate still pays the ultimate's fusion fee on top of the card.

**Hidden recipes and clues.** A gated Codex entry (a recipe or triad that a shop row or a clear opens) that you have not fused yet is hidden: the Codex draws it as a dark orb named "???" with only its first ingredient's glyph. A refused drop whose card or target is an ingredient of a hidden entry flickers "close..." on the tile instead of "no fusion" and gives that entry one clue: the first clue shows the second ingredient (and a triad's catalyst), the second shows the result. When several hidden entries match, the one sharing the most units with the drop gets the clue (lowest Codex index on ties). Clues are saved per entry; ungated entries are never hidden (they stay dimmed until fused).

**Recipe mastery.** Every fusion counts for its recipe or triad. At **5** fusions (mastery 1) the dropped card costs 10% less glow (rounded in your favour) and its recharge is 10% shorter, and a triad route's fusion fee drops by 10% too; the glove's fusion fee also drops by 10%. At **15** (mastery 2) the result starts at Lv 2 or higher (the higher of this and the Honed rank). At **40** (mastery 3) the result gets a silver lustre ring, which is cosmetic. The Codex shows 0-3 pips on each row and the count to the next tier on the featured page. Mastery applies only where the Geode boon does: Standard, Endless, campaign levels and the Vigil. The Daily, riddles, trials (with their curios) and Boss Rush ignore it, so shared and fixed-rule boards stay the same for every player. Counts still rise there. Discovered.csv is now v3 ("#v3", then `key|fusions|clue` lines, ending in "#end"). A v2 file loads with each fused entry at 1 fusion.

Each ultimate (tier 3) has one signature rule, shown on its reveal card and on the Codex Ultimate tab. Constants live in `PrismConst` (PrismData.h).

| Ultimate | Rule | Exact behaviour |
|---|---|---|
| Lumenarch | Sunbank | Its glow drops (90) are banked instead of dropped as motes. Every **3rd** drop fires a beam that hits every above-ground foe in its lane on screen for **600** (x rank/Lens), then pays the whole bank as glow (difficulty glow multiplier applies). |
| Aegisfold | Wardshare | When a bite, smash, lob or bloat blast hits a defender on one of the 8 tiles around it, the first such Aegisfold takes **50%** of that hit. A hit on an Aegisfold is never shared, and a share never takes an Aegisfold below 1 HP. |
| Cinderfall | Emberbed | Each splash shell sets its impact tile burning for **4 s** (a new shell renews it): every **0.5 s**, **20** dmg (through shields) to each ground foe whose x is on that tile. |
| Hoarveil | Brittle Lane | In a lane with a standing Hoarveil, a hit of **10+** on a frozen foe adds **150** and ends the freeze; on a chilled (not frozen) foe it adds **30** and spends the chill (the hit's own chill is laid again). A freezing blast cannot crack the freeze it lays. |
| Quakespire | Aftershock | Each slam also hits every ground foe (not fliers, not burrowers) in its lane from past the slam reach to **3** tiles beyond it, for **50%** of the slam. |
| Stormlattice | Lattice Arc | Links to the nearest other Stormlattice (Chebyshev distance; ties to the lower lane, then column). Every **2 s** an arc hits each above-ground foe whose lane is between the pair's lanes (inclusive) and whose x is from the left tile's near edge to the right tile's far edge, for **60** (x rank/Lens). A mutual pair fires once. |

| A + B | Result | HP | Attack |
|---|---|---|---|
| Spitter + Spitter | Twin Spitter | 320 | 2 bolts 0.15 s apart, 20 dmg, every 1.4 s |
| Twin Spitter + Spitter | Fork Spitter | 320 | 1 bolt ahead plus 2 bolts behind (only when a foe is behind it), 20 dmg, every 1.4 s |
| Fork Spitter + Spitter | Gatling Prism | 320 | 4 bolts 0.12 s apart, 20 dmg, every 1.4 s |
| Spitter + Glowbud | Sunlance | 320 | 1 bolt 30 dmg every 1.4 s, plus 25 glow every 24 s ± a whole 0–2 s |
| Spitter + Basalt | Bastion | 3600 | 1 bolt 20 dmg every 1.4 s |
| Spitter + Rime | Hoarfang | 320 | 1 bolt 20 dmg, slows 50% for 10 s, fills the freeze meter, every 1.4 s |
| Spitter + Spark | Volt Spitter | 320 | 1 bolt 30 dmg plus 30 splash in a 0.7-tile radius, every 1.4 s |
| Spitter + Flare | Ember Mortar | 320 | lobbed shell, 40 dmg in a 0.8-tile radius, every 1.4 s |
| Basalt + Spark | Thornwall | 3600 | foes biting it take 22 dmg/s |
| Basalt + Rime | Glacier Wall | 3600 | slows foes biting it by 50% |
| Spark + Rime | Cryo Trap | 320 | arms after a random 13–15 s; when triggered, 1700 dmg and a 4 s freeze in 3×3, then used up |
| Spitter + Gulpvine | Fangspitter | 320 | 80 dmg bolt every 2.8 s; swallows foes within 1.4 tiles, chew 18 s |
| Basalt + Gulpvine | Gulpstone | 3600 | swallows like Gulpvine (1.4 tiles), chew 38 s |
| Spitter + Cinderpod | Emberspitter | 320 | 1 fire bolt 30 dmg every 1.4 s |
| Basalt + Cinderpod | Magmawall | 3600 | foes biting it take 36 dmg/s |
| Spitter + Mistcap | Mistspitter | 320 | 20 dmg bolt plus 20 dmg mist over 4 tiles, every 1.4 s |
| Spitter + Pebblesling | Bouldersling | 320 | lobbed 40 dmg, no splash, every 1.4 s; after its first hit the shell bounces on once (1/3 of the lob's lift, 0.4 of its forward speed) and hits the next foe it lands on |
| Cinderpod + Pebblesling | Lavasling | 320 | lobbed 60 dmg every 2.8 s; the shell then bursts into 9 small shells, one per tile on the 3×3 tiles around the hit (inside the board), each 60 / 3 = 20 dmg; small shells fly 0.8 s and do not burst again |
| Rime + Pebblesling | Frostsling | 320 | lobbed 40 dmg, splash 0.3, slows 50% for 10 s, every 2.8 s |
| Basalt + Slamstone | Slamwall | 3600 | slams a foe biting it for 150 dmg every 1.8 s |
| Rime + Mistcap | Frostcap | 320 | 40 dmg mist over 5.0 tiles, slows 50% for 10 s, every 1.4 s |
| Glowbud + Glowbud | Twin Glowbud | 320 | 25 glow ×2 every 18 s |
| Bastion + Basalt | Citadel | 7200 | 2 bolts 20 dmg every 1.4 s |

## Foes (the Murk)
Health has three layers: **Shield** (a tome or a tower shield) is hit first, then **Armor** (plates and helms), then HP.

| Foe | HP | Armor / Shield | Bite | Pick weight |
|---|---|---|---|---|
| Murkling | 250 | 0 | 50 per bite, 1 bite/s | 4000 |
| Shellback | 250 | armor 340 | 50/s | 4000 |
| Skitter | 660 | 0 | 50/s | 1800 |
| Ironhusk | 250 | armor 1000 | 50/s | 3000 |
| Flagbearer | 250 | 0 | 50/s | leads each flag wave |
| Pagehusk | 250 | shield 220 (a tome) | 50/s; walks faster once the tome breaks | tuning |
| Doorguard | 250 | shield 1000 (a tower shield) | 50/s | 3200 |
| Charger | 250 | armor 1300 | 50/s | tuning |
| Imp | 250 | 0 | 50/s | tuning |
| Brute | 3300 | 0 | smash 1700 every 2.5 s | 1500 |
| Murk Colossus | 24000 | 0 | crush every 3 s in 3 lanes; summons 2 Murklings every 14 s | final wave |

The Vaulter, Drifter and Burrower are later Murk foes; the Codex lists their numbers.

- **Bites** land whole: a biting foe deals its full bite in one hit every bite interval (the first half an interval after it reaches the defender). A foe bites the defender in its lane whose centre is 0–0.65 tiles in front of it.
- **Slow (chill)**: speed and bite rate × 0.5 for 10 s on every ice hit. Frozen foes neither move nor bite.
- **Freeze meter**: each straight ice bolt adds 10. When the meter reaches its threshold (starts at 100) the foe freezes for 4 s, the meter empties and the threshold rises by 100 (up to 1000). So the 10th Hoarfang hit freezes, the next freeze needs 20 hits, then 30. Bosses are chilled instead of frozen.
- **Shields** stop only straight bolts. Mist, lobbed shots, blasts and slams go past them.
- **Brute imp throw**: when a Brute falls below 50% HP while still more than 2 tiles in, it throws the Imp on its back once, 3 tiles ahead. An imp thrown by a chilled Brute lands chilled for 15 s.
- **Flagbearer** leads each flag wave.
- A ward pylon kills every normal foe it reaches and deals 5000 to a boss.

## Waves
1. **Countdown.** A wave countdown goes down by the frame time. At 0 the wave number goes up by one and that wave spawns.
2. **Flag waves.** Every 10th wave is a flag wave: ×2.5 budget and a warning 5 s ahead.
3. **Wave health.** Each foe in a wave adds **HP + armor + 0.25 × shield** to the wave total. The same weighting measures what is left on the field.
4. **Early start.** Each wave gets a threshold of wave health × a random **0.42–0.62**. Once the field is worn down to it and **4.2 s** have passed since the wave arrived, the countdown is cut to at most **1.8 s**.
5. **Before a flag wave** the threshold is 0, so the field must be cleared first.
6. **Countdown length.** **16 s** before the first wave, **30 s** between waves.
7. **Wave budget.** 50 × (1 + floor(0.8 × wave)) cost points, spent on unlocked foes by pick weight. Spawn lanes are random.
8. **Calling the next wave early** (Space). Allowed once the early-start condition in rule 4 holds, the run is not paused, the current wave is above 0 and below the last, and the countdown is still running. The chip under the wave bar shows the Space key only while a call is allowed. Past half of a Standard run the next wave comes by itself as soon as it can be called. In Boss Rush, Space skips the 8 s break between rounds.

## Modes
- **Standard Run**: 20 waves; flag waves are 10 and 20. Wave 20 also brings the Murk Colossus. You win when wave 20 has spawned and the field is clear.
- **Boss Rush**: 600 glow to start and a mote every 6 s. Four rounds, each 8 s after the field is cleared:
  1. Brute + 4 Murklings
  2. 2 Brutes + 4 Shellbacks
  3. Colossus
  4. Colossus + 2 Brutes + 6 Skitters
- **Endless Murk**: waves never stop. Budget = 50 × (1 + wave), ×1.15 per wave after wave 20. Flag wave every 10, Colossus every 15.

You lose in any mode when a foe crosses the defeat line in a lane that has no pylon left.

## Camera and screen
The camera is fixed and looks down at the board at about 56°, with a 60° field of view. The HUD scales to the window height, with 720p as the reference:
- top-left: glow counter
- along the top: card bar with the cards and a shovel
- top-right: mode and wave
- bottom-right: wave progress bar with flag marks
- centre: banner messages
- above damaged foes: health bars

## Game speed
- Gears: **0.1, 0.2, 0.5, 0.75, 1.0, 1.5, 2.0, 3.0**. **F** moves up one gear (wrapping), **Shift+F** moves down.
- **T** toggles slow motion: at 0.2 it returns to the chosen gear, otherwise it sets 0.2.
- Game time per frame = frame time (at most 0.1 s) × gear, run in slices of at most 0.1 s so fast gears stay stable.
- Every gear change is saved to `Saved/GameSpeed.txt`; at start the nearest gear to the saved value is used. With nothing saved the game starts at **1.5**.
- The self-test always runs at 1.0 and neither reads nor writes the file.

## Sound
- Pitch: a call that passes its own pitch keeps it. Otherwise each sound gets a random pitch from its range: Place and Shovel 0.8–1.2; Shoot and Hit 1.0–1.3; Lob and Mist 1.0–1.5; Pop 1.0–1.4; Boom, Smash and Bite 0.9–1.1; everything else 1.0.
- Music: the battle track and its Surge layer start together from time 0; the Surge starts silent and fades in for big waves, bosses and when the Murk is close.
- Every sound and music track is synthesised in code at start-up (`PrismAudio.cpp`). No audio files are used.

## Effects
- **Camera shake**: 0.15 s with a 7.4 uu radius. A new shake restarts the timer instead of adding strength.
- **Hit flash**: 0.2 s; the part colours are multiplied by 1 + 15 × time left.
- **Blasts**: hit foes inside the radius and within the blast's lane range. 3×3 blasts deal 1700.

## Card tip
Pointing at a card shows its details: the stats line first, then the description, then the cost, then every fusion recipe the defender is part of. The panel is as tall as its text plus 30 px.

## Frame rate and options
- Frame cap 200 at every graphics level; the longest frame counts as 0.1 s.
- Graphics levels (Ultra, Medium, Low) apply and save at once (`Saved/Graphics.txt`); an unknown saved value falls back to the suggested level.

## Extras
- **Kill combo**: kills less than 1.5 s apart build a combo. From the third kill on, each kill pays +5 glow.
- **Auto glow** is on by default; G turns it off so motes must be clicked.
- **Feedback**: floating "+glow" numbers, a red edge glow when the Murk is within about 2 tiles of the Keep, rising wisps when a foe dies, and a glittering wake behind a running pylon.
- **How-to-play guide** (H or F1): five pages with real pictures from staged runs. The game pauses while it is open.
- **Atmosphere**: fireflies, sunbeams and petals over the meadow; 80 petals fall on a win. HUD-only.
- **High scores**: the best 10 finished runs in `Saved/HighScores.csv`. Points = 100 per wave reached (500 per Boss Rush round) + 10 per Murk defeated + 25 per fusion + 2000 for a win. The self-test never records a score.

## Open questions
- Walk speeds and the bite pace are hand-set and may be retuned after more playtests.
- Gulpvine chew time and Mistspitter's mist range are first guesses.
