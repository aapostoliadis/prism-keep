# Changelog

All notable changes to Prism Keep are recorded here.
The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/).

## [Unreleased]

### Added — Weave Depth

- **Honed fusions.** A fused defender now starts at the average rank of what went into it (rounded down; a
  tray card counts as Lv 1). Fuse only max-rank pieces, or a piece that is already Honed, and the result is
  Honed: a gold faceted outline and one family trait. Shooters pierce one extra foe (checked first, so walls that
  shoot pierce too), other walls reflect 15% of bite damage, producers drop a bonus mote per payout, and sprays reach one tile further. The hover hint
  shows the starting rank and Honed before you drop.
- **Column triads and triad routes.** A triad catalyst can now stand above or below the target as well as
  beside it, depending on the triad's shape, which the Codex shows. Three new hybrids: Scaldcrag, a steam
  wall that scalds and slows; Arcthistle, a chain bolt with mist and thorns; and Sunforge, glow that also
  slams biters. Five new triads give a second route to Lumenarch, Stormlattice, Aegisfold, Cinderfall and
  Quakespire, and they still charge the fusion fee. The fusion shimmer also marks the catalyst tile.
- **Ultimate signature rules.** Each ultimate now has one rule no lower tier has, shown on its reveal card
  and in the Codex. Lumenarch banks its glow and every third payout fires a beam down its lane (Sunbank).
  Aegisfold takes half the bite, smash, lob and burst damage aimed at the defenders around it (Wardshare). Cinderfall shells leave the
  impact tile burning (Emberbed). Hoarveil makes frozen or chilled foes in its lane crack for bonus damage
  (Brittle Lane). Quakespire slams also strike foes up to 3 tiles further up the lane (Aftershock). Two
  Stormlattices link and arc through every foe in the box between them (Lattice Arc).
- **Recipe mastery and hidden recipes.** Gated recipes you have not fused yet show in the Codex as a dark
  orb with only one ingredient. Drop a card onto a defender that shares a unit with one of them and the
  tile flickers "close...": the Codex reveals its second ingredient, and on the next near miss its result.
  Every fusion now counts per recipe and triad. At 5 fusions a recipe costs 10% less glow and recharges 10%
  faster, at 15 its result arrives at Lv 2 or higher, and at 40 it gets a silver lustre finish. The Codex
  shows 0-3 mastery pips on each row. Mastery works where the Geode boon does (Standard, Endless, campaign
  levels and the Vigil), never in the Daily, riddles, trials or Boss Rush. Three new keepsakes (Practiced
  Hand, Apex Adept, Crown Fluent) pay for reaching mastery 1 on every recipe in a Codex tab. Older
  Discovered.csv files carry over, counting each fused recipe as one fusion.

### Fixed — fixes and safety

- **Reliquary goal can no longer be skipped.** The check now tests whether a foe crossed the goal tile
  since the last frame, so a thrown Imp or a jumping foe that moves past the tile in one step still counts.
  Thrown and summoned foes start the test from the spot they were sent from, and a foe that appears on the
  goal column counts. Only moves toward the Keep count, so a toll that shoves a foe back over the tile does not.
- **A cut-short save file is no longer taken as valid.** Meta.txt is now version 2 and ends with an
  `end=1` line. A version 2 file without it is read from the `.bak` instead, and the good `.bak` is kept.
  Older version 1 files still load. A first save cut short, with no main file and no `.bak`, is a fresh start
  instead of blocking all later saves.
- **`--help-shots` writes where it is told.** `Tools/make_help_shots.py` passes an absolute folder and
  fails if any frame is missing or stale. The capture run uses a fixed, fully unlocked in-memory profile
  and never reads or writes the real save.

### Changed — fixes and safety

- The fusion-quota goal self-test now makes real fusions on the board instead of setting the counter, and
  the Reliquary self-test runs a hop, a shove back and a drop on the column through real frames.
- The crest self-test earns its Fuse crest from a real fusion placed on the board, not a counter set by hand.
- `--help-shots` no longer reads the real discovery file; the capture profile has every recipe known.
- `Tools/make_help_shots.py` stops the whole game process tree if a capture runs past 10 minutes.

### Added — replay new worlds

- **The new worlds in every replay mode.** Vigil adds the Braidwalker at watch 15, the Keepside Delver at
  16, the Ferrier and Shuntcaller at 17, and the Unweaver and Facetleech at 18. Slagmite (watch 15) and
  Gulfskipper (watch 16) roll only on their own board. Endless adds all eight new-world foes past wave 30,
  so waves 1 to 30 play as before. Vigil's boss rotation now ends with Scoriarch and Spanbreaker. In Boss
  Rush, round 1 can bring Scoriarch in place of Hollowsun, and round 2 can bring Spanbreaker in place of
  Lanternwyrm.
- **Daily on the new boards.** From 1 January 2027, about two Dailies in seven are on Emberwaste or
  Driftspan, and the guest foe can be a new-world foe. Earlier dates keep the plans they always had.
- **A recipe for every new-world level.** The first clear of levels 20, 21, 23, 24 and 26 to 30 opens a new
  Refractor recipe. The 9 recipes are Fork Spitter, Bouldersling, Emberspitter, Magmawall, Hoarfang,
  Glacier Wall, Frostsling, Frostcap and Ember Mortar, for 101 in all. The map tile names the recipe a
  level opens.
- **Two new trials.** **Cinderwake** is on Emberwaste and **Broken Span** on Driftspan, 12 waves each.

### Changed — replay new worlds

- **Smoother new-world difficulty.** Each new-world level now starts with its own glow, from 250 to 450,
  and the new foes arrive one or two levels apart, so no level brings three new threats at once.
- Starting a mode, puzzle or trial now closes every title panel, including Difficulty and Puzzle.
- The key guide and footer now list all 19 card keys, including `;`, `'` and `,`.
- A boss escort that needs a world hazard (Slagmite, Gulfskipper) comes as a Murkling on other boards.

### Added — content breadth

- **Two new worlds: Emberwaste and Driftspan.** The campaign grows from 18 to 30 levels. Levels 19 to 24
  are on Emberwaste and levels 25 to 30 on Driftspan, each world with its own procedural ground, battle
  loop, new foe and world boss. The map gets a second page for them, with themed tabs under the tiles. It
  opens on that page once the classic boards are cleared, and each new level unlocks when you clear the one
  before it. Existing level numbers and saves keep their meaning. A `new_worlds_map` self-test step checks this.
- **Emberwaste vents.** Set vent tiles flare every 10 s. Each flare takes 35% of the health of the defender
  standing there and deals 120 to foes on the tile. Two seconds before a flare, the tile glows and shows a
  countdown and the word "FLARE". An `ember_vents` self-test step checks this.
- **Driftspan broken columns.** A broken causeway column holds no defender, and the placement hint gives the
  reason, but foes walk straight across it. A `drift_causeway` self-test step checks this.
- **New foes.** The **Slagmite** drinks a vent flare instead of burning: it mends 35% and hurries on for 3 s.
  The **Gulfskipper** skims broken columns at three times its pace. Both are in the bestiary, which now
  holds 46 Murk foes.
- **Three foes that move differently.** The **Braidwalker** weaves between its lane and the next every 3 s;
  a chill or a freeze holds its beat, so a chilled one keeps to one lane. The **Keepside Delver** tunnels
  under the board, surfaces near the keep and then walks outward, biting the defenders on its spawn side
  until it reaches the far edge and turns back. A Tremor Stake, a Riftmortar crack or a quake lob brings it
  up early and dazed, and then it walks in like any other foe. The **Ferrier** lifts the first defender it
  reaches and sets it one tile nearer the keep, once. A wall, an armed mine or a filled tile behind stops
  the carry. They join the Emberwaste and Driftspan wave pools only. The `movement_foes_registered`,
  `foe_braidwalker_weave`, `foe_delver_outward` and `foe_ferrier_carry` self-test steps check this.
- **Three foes that break fusions.** Each acts once, and only after a short channel shown as pulsing rings on
  the tile, so you can kill it or move the defender away first. If the defender leaves or changes, the
  channel lapses. The **Unweaver** picks at the first fused defender it bites and leaves only that fusion's
  cheapest ingredient. The defender keeps its rank, modules, damage record, any freeze or stone, and the same
  share of its health. The **Facetleech** latches onto the first defender it bites and takes on its tier. Each
  tier makes it 50% tougher and its bite 40% deeper, and a base card gives it nothing. The **Shuntcaller**
  swaps the first defender it reaches with the one in the next lane, or moves it into an empty tile there.
  Armed mines, sealed tiles and the tile a glove lift came from stay put. A replaced or moved defender drops
  the inspector's hold on its tile. All three are in the bestiary and join only the Emberwaste and Driftspan
  wave pools. The `weave_foes_registered`, `foe_unweaver_split`, `foe_facetleech_tier` and
  `foe_shuntcaller_swap` self-test steps check this.
- **New world bosses.** **Scoriarch** guards Furnace Crown: it locks cards, then eclipses rows. **Spanbreaker**
  guards The Last Span: it seals tiles in its lane but never on a broken column, then reverses a row and
  floods one. Their escorts are the world's new foe. A `new_bosses` self-test step checks this.
- **Two new battle loops.** Emberwaste plays kiln drums and Driftspan a salt-wind causeway loop. The classic
  boards keep the old loop. A `music_variants` self-test step checks this.
- The Shatterproof keepsake now names its level, Crownfall, because Crownfall is no longer the last level.
  `p4_names_clean` now also scans the board names and rules, the new level names and blurbs, and the new
  bosses' shouts.
- **Refractors: a new defender role.** A refractor fires nothing. It reshapes each friendly straight bolt that
  crosses the middle of its tile. The **Splitbend** fans the bolt into the lanes above and below at half
  damage. The **Ardentbend** makes it hit 50% harder and scorch a half tile around the hit. The **Slowbend**
  makes it chill what it hits. Each effect lands once per bolt, and a fanned copy never fans again, so a lane
  of Splitbends cannot multiply bolts without end. A frozen or stoned refractor lets bolts pass unchanged, and
  lobbed shells are never bent. A straight shooter with no foe in its own lane still fires when a splitting
  refractor ahead of it would fan the bolt onto a foe in the next lane. They are the first-clear rewards of Cinder Steps, Slagfall Terrace and Broken
  Pier, take the `;`, `'` and `,` card keys, and the tray now holds 19 cards. The `refractor_splitbend_fan`,
  `refractor_ardent_slow` and `refractor_unlocks` self-test steps check this.
- **First fusions for three supports.** Splitbend + Mendmoss makes the **Mossfan**, which mends its neighbours
  and fans bolts. Ardentbend + Chordstone makes the **Kindlechord**, which quickens its neighbours and empowers
  bolts. Slowbend + Gustbell makes the **Rimetoll**, which tolls its lane back and chills bolts. All three are
  in the recipe lists, the Codex and the discovery flow, which now hold 92 recipes. A `refractor_fusions`
  self-test step checks this.
- **Level objectives.** Sixteen campaign levels now ask for more than holding every wave: two or three on
  each world except the Ascent. **Unbroken Keep**: no foe may reach the pylons. **Fusion quota**: weave a set
  number of fusions before the last wave falls. **Guard the Reliquary**: a sealed gold tile that holds no
  defender, and no foe on foot may reach it. **Defender cap**: field at most so many defenders at once.
  **Lean stores**: glow producers stay out of the hand and the run starts with 500 extra glow. A gold card
  names the objective for the first seconds of the level, a pill under the wave panel tracks it, and the
  level picker lists it. Breaking it ends the run as a loss, and the debrief names the objective and gives a
  tip. Facet crests, the debrief and retry work as before. The `level_goals_data` and `level_goal_rules`
  self-test steps check this, and the name scans cover the new text.
- **Two new Curios.** **Weavechain** asks for a set ultimate, the Lumenarch, in 12 card drops or fewer
  within five minutes. Every card drop counts and a glove join does not. Once the budget is spent, further
  drops are refused, and the run is lost if the clock runs out first. The shortest chain is six drops and
  one glove join. **Pylon Relay** walks a relay spark from edge to edge. At each edge it hops to the next open
  lane and turns back, and the run is won once it has crossed every lane. A foe on its tile stops it and
  drains it, so the run is lost if the spark gutters out or the clock runs out. The HUD shows a drop counter
  for Weavechain, and for Pylon Relay the spark with a health bar and a leg counter. The Modes hub now lists
  six Curios. The `curio_weavechain` and `curio_pylonrelay` self-test steps check this, and the mode test
  plays the shortest Weavechain chain with real drops.
- **Twelve new Riddles.** Vent Thirst and Kindled Chord are on Emberwaste. Broken Span and Mending Fan are on
  Driftspan. Keepside, Borrowed Facets and Cold Bell are at night. Pinned Braid, Too Heavy, Loose Threads,
  Matched Lanes and Fanlight are by day. Each one teaches a newer foe, a refractor or a fusion. The picker
  groups riddles by world and tags each with its world. It shows three rows at a time and scrolls with the
  wheel or Up and Down, with a themed scroll bar, and number keys pick from the rows on screen. Every riddle
  carries a known answer. The `riddles_breadth` self-test step checks that every board is legal, and
  `riddles_solvable` plays every answer with real card drops and needs the board to clear.

### Fixed — quick fixes

- **Foe health bars read true on every difficulty.** HP and armour bars now measure against each foe's own
  spawn-time maximum, so a fresh foe shows a full bar on Glimmer, Shatterpoint and Blackglass, in every mode,
  and for world bosses and escorts. Before, ordinary foes were measured against the unscaled table HP. Foes
  with a shield (Pagehusk, Doorguard, Warden, Gloomwright) also get a steel-blue shield bar with a small plate mark, above the
  armour bar. An `enemy_bar_scaled` self-test step checks this, including that the HUD draws its bars through
  the same fractions and never divides by a table value.
- **Fast bolts no longer pass through small foes.** A straight bolt now tests the whole stretch it flew in a
  step, not just where it ended, and hits the first foe along that stretch in either direction. A long step on
  a slow frame or a fast gear could carry it past an Imp. Lobbed shells keep their own landing rule. A
  `bolt_swept_hit` self-test step checks this.
- **Alt-tab no longer costs a lane.** When the game window loses focus or is minimised during a run, the
  run opens the normal pause menu and the sound mutes. Coming back restores the sound and leaves the run
  paused, so you resume when ready. The click that brings the window back only activates it, so it can no
  longer resume the run or press a pause row. If the Codex, help or a Yes / No prompt was open, it stays on
  top with the pause menu under it, so closing it (or answering No) returns to the menu, not to live play.
  The title and end screens are left alone. A `focus_loss_pauses` self-test step checks this.
- **Restarting a Daily keeps its day.** Restart from the pause menu, a confirmed R, or a retry after a loss
  now replays the day the Daily started on, even after midnight, and its score row carries that day. A new
  Daily from the title still takes today. A `daily_restart_keeps_day` self-test step checks this.
- **Quick play deals only earned cards.** Standard, Endless and Boss Rush (and so Daily and Frontier runs)
  now offer the two starter cards plus each card won by clearing a campaign level. Cards not yet earned keep
  their slot on the card bar (so the number keys never move) but show greyed with a blue padlock and a
  "Campaign" note, apart from a boss lock, and cannot be picked. Vigil, trials with a loadout and puzzles keep their own
  card sets. A `quickplay_roster` self-test step checks this.
- **Frontier runs rank on their own table.** Runs on the wide Frontier field now go to a separate high-score
  table, saved in `FrontierScores.csv`, so they no longer crowd out Classic scores. The high-score panel has
  Classic and Frontier tabs and opens on the one matching the current Field setting. Older saves keep all
  their rows on the Classic table. A `frontier_scores` self-test step checks this.

### Added — feel and retention

- **Guided First Light.** On a fresh profile the title pulses the Campaign pill and Enter starts First Light
  with a short guide: place a Glowbud, collect a mote, place a Shard Spitter in the lane the first foe will
  take, drop a second Spitter on it for a Twin Spitter (the Codex holds every recipe), and then meet the ward
  pylon as the first foe nears it. Waves wait for each step, for at most 90 seconds. A panel at the bottom of the
  screen shows the step, rings mark the card and tile to use, and the panel grows with the text size. New-foe side
  cards and the inspector stay quiet while the guide runs. K or the panel's skip pill ends it at any time, and
  the last page of How to play has a "Replay the First Light guide" button (or Enter). Finishing or skipping
  it is saved as `tutorial.done` in `Meta.txt`. Older files without the key, and returning players with a
  cleared campaign level, never see it, and test runs never start it. A `tutorial_flow` self-test step and
  a new safe-saves check cover this.
- **Field inspector.** With nothing in hand, rest the pointer on a placed defender for a moment (or hold Alt
  for at once) to open a small panel beside its cell: its name, tier pips, rank and HP, the items it carries,
  how long a freeze or calcify still holds it, every card in your tray that would fuse with it and what that
  makes, and how much damage it has dealt and how many foes it has felled this run. Moving or fusing a
  defender keeps or restarts those counts. `inspector_counters` and `inspector_hover` self-test steps check this.
- **New Murk callout.** The first time a run meets a foe your bestiary has never seen, a side card slides in
  under the wave panel for about four seconds with its portrait, name and one-line note. Several new foes
  queue one after another instead of piling up, and Tab while a card shows opens the bestiary on that foe.
  A `foe_callout` self-test step checks this.
- **Next-wave preview.** In Standard and Endless the "next wave in" chip now shows up to four foe orbs the
  coming wave can bring, sure foes first. A gold ring marks a foe you have not met yet, and a small digit
  shows the lane of a foe that always comes down the same one. A `next_wave_peek` self-test step checks this.
- **Fusion payoff grows with tier.** Every fusion keeps its burst of light, ring and sound. An apex
  (tier 2) adds a wider second ring and a rising chord. An ultimate (tier 3) also sweeps light down its whole
  lane, plays a sting, shakes the view a little longer and slows game time for about a third of a second.
  A `fusion_tier_payoff` self-test step checks this.
- **"What you got" card.** The first time you make a recipe by hand, a small card opens beside the new
  defender for about two and a half seconds. It shows the portrait, name and tier, what it replaced, and the
  change in damage per second, shots per second and HP. A click on the card closes it early, and a second route
  to a known result is marked "NEW WAY". A `fusion_reveal_card` self-test step checks this.
- **Comfort options.** The options panel (L) now has Graphics and Comfort tabs; click a tab or press Tab.
  Comfort sets the text size (100 %, 115 % or 130 %), screen shake (on, low or off), flashes (on, soft or off,
  which also softens the danger pulse at the edges) and colour-safe cues. Colour-safe cues use blue and orange
  instead of green and red, put a tick or a cross on the placement hint, and add quarter marks to foe health
  bars. The choices are saved with the sound toggles. Older files keep the defaults, and test runs always use
  the defaults. A `comfort_options` self-test step and the toggles save check cover this.
- **Facet crests.** Every campaign level now has three optional goals, such as no foe reaching a pylon, a cap
  on defenders, a number of fusions, a combo, a time limit, a small hand of cards or keeping defenders back.
  The level picker lists them, the map shows each level's three gems, and a pip row under the wave bar tracks
  them during the run, dimming a goal once it is lost. Each goal pays 3 Facets the first time it is met, and
  9, 27 and 54 crests in total each grow a Geode nodule. Crests are saved in `Meta.txt`, and older files start
  with none. A `facet_crests` self-test step checks this.
- **Defeat debrief.** A lost campaign level now says which foe broke through, in which lane and on which wave,
  and suggests a card that answers that foe or a lane to hold. It also counts the losses since the last win
  there. After two, the end screen offers a retry with +100 glow, but a win that way earns no new Mark. After
  three, it points to an easier difficulty. A `defeat_debrief` self-test step checks this.
- **A deeper Daily.** Each day's Daily now also picks one of the five boards, a set hand of six cards with a
  Glowbud and at least one shooter, and a guest foe that joins from wave 3. Everyone gets the same plan on the
  same day, and the title pill shows the date and board, with the full plan when you point at it. A
  `daily_plan` self-test step checks this.
- **Daily streak and payout.** The first Daily win of a day pays 8 Facets plus one per day of the current
  streak (up to +7). The streak grows when the last win was the day before and starts again after a missed
  day. Streaks of 3, 7, 14 and 30 days each grow a Geode nodule, and the end screen shows the payout, streak
  and best Daily score. Streaks are saved in `Meta.txt`, and older files start with none. A `daily_streak`
  self-test step checks this.
- **Keepsakes ledger.** The Fusion Codex has a third page, Keepsakes (/ cycles the recipes, the bestiary and
  the ledger), with 30 lifetime goals such as First Light, Hearthwarden and Wide Horizon. Each pays Facets
  once, the first time it is met, and the end screen lists any new ones. The Feat skins now follow their
  Keepsakes, and a new Feat skin, Almanac Basalt, comes with a 30-day Daily streak. Earned Keepsakes are saved
  in `Meta.txt`. A `keepsake_predicates` self-test step checks this, and `codex_keepsakes` checks the page.
- **Lifetime records.** Finished runs now add to a record of runs, wins and foes cleared by mode, fusions by
  tier, motes, glow, pylons fired, play time and best combo, shown under the ledger. They are saved in
  `Saved/Records.txt`; a missing or damaged file starts from zero, and test runs never write it. A
  `records_roundtrip` self-test step checks this, and `safe_saves` checks the file.

### Added — World bosses

- Three new bosses guard campaign levels, each with its own body, art, phases, warnings and bestiary entry:
  - **Hollowsun** (Hearth Gate) casts **Eclipse**: the eclipsed rows get no glow from the sky and their
    Glowbuds rest. At low health its glare flushes out a Skitter, then it eclipses the whole board.
  - **Lanternwyrm** (Moonless March) casts **Stride**: it moves into the busiest other lane and seals the
    column it crosses for 6 s. Between strides it darkens a row.
  - **Greyshroud** (Blind Bastion) casts **Shroud**: the fog bank moves two or three columns nearer while
    it lasts. Its last phase also reverses a row and sends Veilshades.
- The new rules have their own glyph, word and colour on the board warning tag.
- Boss Rush rounds 1 to 3 add a world boss alongside the round's giants. The Vigil boss pool now holds
  all three world bosses. `--boss=` finds them by name.
- The bestiary now holds 36 Murk foes.
- Self-test step `world_bosses` checks the level placements, each boss's body and art, and the Eclipse,
  Shroud and Stride rules on the board. `backrow_foes_registered` and `p4_names_clean` now expect the new counts.
- Hollowsun and Lanternwyrm bring only foes their levels have already shown (a Skitter; three Shellbacks).
  The level-select foe list now includes every boss escort. Self-test step `boss_escorts_introduced` checks this.

### Added — Tethervine and Tremor Stake fusions

- A third Facet Shop recipe row, **Counter weave** (120 Facets, key 6), opens six new fusions. The shop
  panel is a little taller to fit it.
- **Snarebolt** (Tethervine + Spitter) — a 20-damage shooter whose bolts hit a Drifter or Kitewing and pull
  it down. A Kitewing caught before its drop loses its rider.
- **Netwall** (Tethervine + Basalt) — a 3600 HP wall that grounds fliers passing over its own lane and the
  lane on each side.
- **Quakesling** (Tremor Stake + Pebblesling) — a lobber whose landing brings up every burrower in the 3x3
  tiles around it.
- **Faultfang** (Tremor Stake placed first, then Slamstone) — brings up a burrower on its tile and slams it
  for 1700 as it comes up.
- **Skyweave** (triad: Netwall placed, Mistcap dropped, with a Spitter beside it) — a mist that grounds and
  damages fliers, through shields.
- **Riftmortar** (apex: Quakesling + Cinderpod) — its landing also opens a 2-tile crack in the lane for 8 s.
  A burrower that tunnels onto the crack is forced up.
- Each has its own art and Codex entry. The recipe book now lists 89 pair recipes and 4 triads.
- Self-test steps `counter_fusion_recipes`, `counter_fusion_gate_buy`, `counter_snarebolt_grounds`,
  `counter_netwall_reach`, `counter_quakesling_surfaces`, `counter_faultfang_slam`,
  `counter_skyweave_spray` and `counter_riftmortar_crack` check the recipes, the gate and each behaviour.

### Added — Support defenders

- **Mendmoss** (Cost 75, HP 300, 15s cooldown) — mends the eight defenders around it at 12 HP a second,
  never past their own max HP. A Gloamer's dimming or a calcifying bite stops it. Won on the first clear of
  campaign level 12.
- **Chordstone** (Cost 125, HP 1200, 25s cooldown) — its four side-by-side neighbours act at 0.85x their
  interval (glow, slams and shots). It does not stack with Quickglass (0.8x): the stronger one wins. Won on
  the first clear of level 13.
- **Gustbell** (Cost 100, HP 400, 20s cooldown) — every 9 s it shoves each foe in its lane back 1.2 tiles.
  Bosses, mini-bosses and wide foes stand fast, and so do foes mid-trick (tunnelling, vaulting, sinking,
  fleeing or shifting lanes). It tolls as soon as a foe is in its lane, then waits. Quickglass shortens its
  wait. Won on the first clear of level 14.
- The card picker now fits 16 cards: two rows of eight, slightly narrower.
- Cards 14 to 16 have keys: [, ] and \. The `leftovers` self-test checks that the last card has a key.
- A Gustbell shove breaks a Rootgnaw's chew, so the tile is not sealed. The Rootgnaw can chew again
  when it next reaches a defender. Self-test step `rootgnaw_push_breaks_chew` checks this.
- Self-test steps `support_mendmoss_heal`, `support_chordstone_cadence`, `support_gustbell_push` and
  `support_unlocks` check the three cards and their unlocks.

### Added — Back-row and lane-trick foes

- **Slingwretch** (220 HP) — stops near column 7 and lobs a 90-damage clot every 4 s at the rearmost
  defender in its lane. Counter: anything that reaches column 7, or a lane with no back-row defender.
- **Kitewing** — a flier carrying a Murkling. At column 6 it drops the Murkling at column 2, behind your
  front line. A Tethervine that grounds it first tangles the rider, so nothing is dropped.
- **Rootgnaw** — chews the first defender it stops at. If it is not killed within 3 s, that tile is sealed
  for 20 s (the same Seal rule the bosses use, with its own "Gnawed shut" warning).
- **Brinecrawler** — appears only in water rows (Tidewater water rows and boss-flooded rows). It sinks the
  raft of the first rafted defender it meets, costing that defender 40% of its max HP, unless a Tethervine
  stands beside that defender in the same row.
- Foes can now be marked water-only. The wave picker leaves them out when the board has no water lane and
  moves them onto a water lane when it has one. A queued water-only foe checks again when it spawns: if a
  boss Flood has run out by then and no water lane is left, a Murkling comes instead. Self-test step
  `water_only_spawn_recheck` checks this.
- The four foes have their own art and bestiary entries and join the campaign (levels 8, 9, 10, 13, 14
  and 17), Vigil and Endless. The Murk-seen record is widened to 64 bits to fit them.
- Self-test steps `slingwretch_lob`, `kitewing_drop`, `rootgnaw_seal`, `brinecrawler_raft`,
  `water_only_filter` and `backrow_foes_registered` check the new foes.

### Fixed — fix-now pass

1. **Installer won't empty a folder that has other files in it.** If the folder you pick already holds other
   files, the game installs into a `Prism Keep` subfolder inside it. If that subfolder also holds other files,
   setup stops and asks you to pick an empty folder. A `PrismKeep.install` marker is written before copying,
   so running setup again after an interrupted install repairs that folder in place.
2. **Music, sound and auto-glow settings are remembered.** They are saved to `Toggles.txt` and restored at
   launch. Test and dev-flag runs don't save them.
3. **The Daily is the same for everyone each day.** Daily waves use their own random stream, seeded from the
   date, so effects and the title demo can't change them. That covers wave picks, spawn positions and the
   Colossus's summons. A Daily that runs past midnight keeps the day it started on. The Daily also ignores the
   Frontier setting. Daily
   scores are marked "Daily" in the high-score list. A `daily_deterministic` self-test step checks this.
4. **Long banners fit on screen.** Their text shrinks to fit the ribbon, and hover hints move to the other side
   of the cursor near the screen edge.
5. **Important banners aren't hidden.** Each banner has a priority: feedback, normal or key moment. A quick
   message, such as a settings change, can briefly cover a key-moment banner like "boss approaches". The key
   banner then comes back with the time it had left. Banner timers stop while the game is paused, the book is
   open or help is shown. A `banner_priority` self-test step checks this.
6. **Moving puffs stay with the right effect.** Three effects used to set the speed of the most recent effect
   in the list, even when their own puff never appeared. They now set the speed only on the puff they created.
7. **One rule for when saves are written.** Every save file follows the same rule: nothing is written during
   test runs or campaign dev-flag runs.

### Fixed — fix-first pass (items 1-11)

1. **Restart and menu ask first.** R and M now open a confirm prompt instead of acting at once, and P opens a
   Pause menu (resume, restart, menu).
2. **Saves are safer.** Every save goes through a write-then-swap with a `.bak` copy; level completion is
   recorded before the reward screen; the uninstaller asks before it removes saved progress. Saves now live in
   `%LOCALAPPDATA%\PrismKeep`; old saves are copied there once on first launch.
3. **Belt picker.** It can be skipped, and the picker and the card bar share one card rectangle.
4. **Codex costs.** The Codex shows the effective cost after discounts, and its footer uses key caps.
5. **Banners no longer overlap.** Centre banners reserve their slot in one stack; a `center_no_overlap`
   self-test step checks it.
6. **Board-rule warning** shows the rule's glyph, its word and a countdown; Seal and Darken get their own hues,
   and locked tiles get a halo.
7. **`--codex-all`** no longer writes the real `Discovered.csv`.
8. **Facet shop** payout range is computed from the live rules instead of a fixed string.
9. **Save parsing** bounds-checks the meta index.
10. **Originality pass.** All comments, docs and names are in Prism Keep's own terms. MECHANICS.md is rewritten as
    Prism Keep's own sheet and the old JSON copy of it is removed. Base stats are retuned by 5-15% (Prism Keep
    tuning). The lobbing defenders are renamed to "-sling" (Pebblesling, Bouldersling, Lavasling, Frostsling);
    old saves are migrated on load. A `provenance_clean` self-test step and a pre-commit hook
    (`Tools/hooks/pre-commit`, turn on with `git config core.hooksPath Tools/hooks`) refuse borrowed terms.
11. **One version number.** `ProjectVersion` in `Config/DefaultGame.ini` is read by the title screen,
    `Install.ps1`, `Tools/make_setup.py` and the setup program. ROADMAP.md now lists the shipped phases 1-4 and
    the next candidates. A `readme_counts` self-test step checks the README's "In this build" counts against the
    data tables.

### Added — Murk foes, new defenders, the Geode, skins and difficulty tiers

- **Ten new Murk foes**:
  - Gleamhoarder, Veilshade, Ashwraith, Skein, Gloamer, Stillcrust, Broodmire,
    Murkbloat and Ebbrise.
  - The **Gloomwright** mini-boss.
  - All ten appear in campaign levels and in the new **Murk bestiary** page of the Codex
    (`/` switches between recipes and the bestiary).
- **Eight new defenders from fusion**:
  - Six tier-1 units: Frostwick, Embermist, Rimejaw, Skipshard, Slagcairn and
    Quarrystone.
  - Two tier-2 apex units: Hoarlight and Cinderveil.
  - They come from 13 new pair recipes and 3 three-way triads.
  - Two Facet Shop rows (60 and 90 Facets) open further recipe gates.
  - The Codex now pages (`,` and `.`).
- **The Geode** (G on the title screen, or the new pill):
  - Six crystal sockets grow nodules in six hues while you are away and after won runs.
  - Harvest a grown Crown for Facets. Matching neighbours resonate and grow faster.
  - First harvest of a hue unlocks its Geode skin.
  - A ready Crown gives a start-glow boon on your next run.
- **Wardrobe** (A on the title screen, or the new pill): 16 cosmetic skins for 14
  defenders. Skins are bought with Facets, earned by feats or grown in the Geode, and
  they never change stats.
- **Four difficulty tiers**:
  - The tiers are Glimmer, Steadfast (the old Normal, unchanged), Shatterpoint and
    Blackglass. Old difficulty names still load.
  - Each tier scales foe health, glow and Facet payouts.
  - Clearing a level on a tier earns a **Mark**, shown as dots on the campaign map and
    in the card picker.
  - New Shatterpoint and Blackglass marks pay bonus Facets and grant Geode nodules.
- 12 new self-test steps (57 in total).
- Test switches: `--open=geode|wardrobe|murk`, `--geode-fill`, `--geode-now`,
  `--p4-reveal`, `--skin=Unit:Id`, `--codex-page=N` and `--gloom-shot`.

### Fixed

- Riddle 3, "Over the Wall", passes its puzzle-test again. The test had no setup
  for it.
- Brute now checks its maximum health correctly.
- Every wave-health total is now scaled by the difficulty's health multiplier.

### Added — Campaign with five boards

- **Campaign map** (W on the title screen, or the "Campaign" pill): 15 levels in five
  worlds of three. Clear a level to open the next one. Progress is saved in
  `Saved/Campaign.txt`.
- **Five board rules**, one per world:
  - **Sunmeadow (Day)**: the plain meadow.
  - **Duskhollow (Night)**: a dark blue dusk, and no glow falls from the sky.
  - **Tidewater (Water)**: rows 2 and 3 are flooded. A defender there needs a raft,
    which costs +25 glow.
  - **Greyveil (Fog)**: mist hides the right four columns.
  - **Slatecrown (Roof)**: only lobbers and defenders that don't shoot can go on bare
    slate. Shooters must go on top of another defender.
- **Card picker before each level**: each level has a slot count (4 to 8). Pick that
  many unlocked cards, or start with the suggested set. On roof levels the suggested
  set puts placeable cards first.
- **New cards are earned**: you start with Glowbud and Shard Spitter. Clearing a level
  for the first time unlocks the card it shows under "New card".
- Test switches: `--level N`, `--level-picker N`, `-campaign-menu`,
  `--campaign-cleared N` and `--board day|night|water|fog|roof`.

### Added — Deeper fusion

- **Same-card fusion**: dropping a card onto the same defender now fuses it when a
  recipe exists (Shard Spitter + Shard Spitter gives Twin Spitter). Hold Shift while
  dropping to rank the defender up instead.
- **Order matters** for four new recipes. Which piece you place first decides the
  result:
  - Glowbud placed, Basalt dropped: **Glowcairn**. The other way round: **Beaconrock**.
  - Spark placed, Flare dropped: **Fusebloom**. The other way round: **Arcflare**.
- **Alternate recipes**: six apex units can now be made a second way, for example
  Glaciermine from CryoTrap + Rime. Finding a new route shows "NEW WAY!".
- **Ultimate tier**: pick up an apex with the Move tool (E) and drop it on a matching
  apex to fuse an ultimate. This costs a glow fee. Valid partners shimmer while you
  carry the piece.
  - Lumenarch = Solspire + Sunwell (300 glow)
  - Stormlattice = Voltstorm + Rimestorm (350)
  - Aegisfold = Bulwark + Ironclad (300)
  - Cinderfall = Cindermortar + Magmasling (300)
  - Hoarveil = Blizzard + Whiteout (300)
  - Quakespire = Slam Keep + Thornkeep (250)
- **Fusion Codex tabs**: Fusions, Apex and Ultimate. Click or use the arrow keys to
  browse. Each entry shows how many ways to make it you have found. Unfused recipes are
  shown dimmed instead of hidden. Card tooltips list up to 8 recipes.
- **Facets**, a second currency. Winning a campaign level gives 10 to 38 Facets for a
  first clear and 3 to 7 for a replay. Saved in `Saved/Meta.txt`.
- **Facet Shop** (K, or the button on the Campaign map) sells ranks of three items.
  Each rank gives one charge per run (not in Puzzles):
  - **Prism Lens** (Z): one defender deals x1.25 damage.
  - **Quartz Rind** (X): one defender gets x1.5 max HP, healed to full.
  - **Quickglass** (U): one defender acts every x0.8 the time.
  Items stay through a Shift rank-up and are lost when the defender is fused.
- Test switches: `--facets=N`, `-facet-shop`, `--items=L,R,Q`, `--codex-tab N`.

### Added — Modes, conveyor levels and bosses

- **Modes hub** (J, or the "Modes" pill on the title screen) has four tabs: Vigil,
  Trials, Curios and Riddles (the puzzle boards). Tab, Q and E switch tabs. 1-9 picks
  an entry. Esc or J closes the hub.
- **Shardstream conveyor**: on belt levels there is no glow. Cards slide in on a belt
  and are free to place. Belt levels skip Glowbuds. A Basalt Block is always dealt by
  the seventh card. A Siphon can steal a belt card; break it to get the card back.
- **The Vigil** (Y in the hub), an endless survival mode. Each watch is five waves,
  and every third watch ends with a giant. Between watches, a **Respite** lets you
  swap up to two cards and mend a spent ward pylon for 150 glow (K). Your deepest
  watch is saved. Facets are paid only for watches past your best, so replaying
  shallow watches earns nothing.
- **Trials**: 10 hand-set challenges, each paying 15 to 40 Facets on the first clear.
  Shardstream Sprint, Ember Belt, Frostline, The Murk Choir, Thirst, Surgeline,
  Narrow Keep, Lowlight and Cinder Vow are open from the start. Prismfall opens after
  six other clears.
- **Curios**, four mini-games:
  - **Kilnwork**: fuse the kiln's orders before the timer runs out.
  - **Shiftlight**: every 25 seconds your rows slide one lane down.
  - **Wispwalk**: pitch dark. Foes outside your lights can't be seen.
  - **Mirrorglass**: each defender you place also appears in the mirrored lane.
- **Bosses that change the board** as their health drops:
  - **Wintermaw**: freezes defenders and locks cards.
  - **Tidewrack**: floods lanes and seals tiles with brine-stone.
  - **Gloamcrown**: darkens the sky and turns lanes back on themselves.
  - **Umbral Prism**: uses all of the above.

  A boss's cast is interrupted if it is hit hard enough during the wind-up.
- **Six board rules** the bosses and trials use:
  - **Freeze**: a defender seizes up. Click it three times to free it.
  - **Reverse**: a lane's shots fly backwards.
  - **Seal**: a tile can't be built on.
  - **Flood**: part of the damage soaks away.
  - **Lock**: a card can't be used for a while.
  - **Darken**: only a few lights show the field.
- **Four new foes**:
  - **Chanter** heals nearby allies.
  - **Siphon** drains glow.
  - **Surge** speeds up in bursts every few seconds.
  - **Warden** carries a front shield. Lobs, sprays and shots from behind get past it.
- **Three new campaign levels**, 18 in all:
  - **Shardfield**: the first belt level.
  - **The Drowned Gate**: Tidewrack.
  - **Crownfall**: a belt level with Gloamcrown.
- **Title screen**: a new layout with Modes and Facet Shop pills.
- Test switches:
  - `--boss=<name>`, `--boss-shot=<name>`
  - `-belt-shot`
  - `--trial=<id>`, `--curio=<id>`
  - `-vigil`, `-respite-shot`
  - `--modes-shot <tab>`
  - `--mode-test <json>`: plays every trial, every curio and the Vigil, and writes the
    results to the file.

### Fixed

- Campaign levels show "Level N - Name" instead of "STANDARD RUN".
- The Move tool now follows the roof and raft rules, and charges the raft fee when
  moving a defender from land onto water.
- Cards 11 and 12 have keys: = and Backspace.
- The Slatecrown rule now reads "Roof: no straight shooters on bare slate".
- Contact damage now scales with defender level.

## [1.26.0] — 2026-11-20

### Added — Seventh wave of tier-2 apex fusions

- **Four more apex units**, second apexes on fusions that so far had only one.
  Place the tier-1 fusion on the grid, drop the base card onto it:
  - **Voltbarrier** = VoltSpitter + Basalt — an 800-HP armored tower whose chain
    lightning still arcs to 2 more foes.
  - **Cinderboulder** = Bouldersling + Cinderpod — lobs a 110-dmg boulder that
    bounces down the lane and splashes fire.
  - **Rimestorm** = Hoarfang + Spark — fires 4 slowing bolts per volley, building
    the freeze meter fast.
  - **Sunhaven** = TwinGlowbud + Basalt — a 2200-HP glow well, +90 glow every 16 s.

### Changed — Prismnova rebalance

- **Prismnova** (GatlingPrism + Basalt) retuned from a glass-cannon outlier to an
  armored gatling: HP 300 → 600, bolts 8 → 6. Every other Basalt-fusion apex trades
  for durability; Prismnova now matches that family instead of out-DPSing it.

### Added — Chain lightning is real

- **Voltstorm's** bolts now arc. A straight-bolt hit chains to up to 3 nearby foes,
  each arc dealing 60% of the last (50 → 30 → 18 dmg) within 2 tiles. Reuses the
  existing damage + spark FX; verified by self-test (arc = exactly 30 HP).
- **Voltbarrier's armored chain is self-tested too.** A dedicated `voltbarrier`
  self-test step fuses VoltSpitter + Basalt live into a Voltbarrier, then fires one
  deterministic bolt and asserts its chain arcs one lane over for exactly 27 HP
  (45 × 0.6 falloff), proving the fused apex inherits working chain lightning.
- **The other three seventh-wave apexes are self-tested as well.** Each step fuses
  its two parents live into the apex, confirms the recipe resolves to a placeable
  unit, then drives one deterministic action and asserts the mechanic it actually
  uses:
  - `cinderboulder` — Bouldersling + Cinderpod; its lob lands dead-center for a
    40-HP splash while a control enemy 0.5 tiles out (beyond the 0.4 radius) loses 0.
  - `rimestorm` — Hoarfang + Spark; its single straight freezing bolt costs the
    lone target 22 HP and raises its freeze meter to exactly one 10-point hit.
  - `sunhaven` — TwinGlowbud + Basalt; with no payout-value motes on the board,
    forcing one glow tick spawns 3 motes (GlowCount), proving the well pays out.
  All 12 self-test steps pass with no regression (lob 80/20/40/40, apex 270/270,
  both chain arcs 30 and 27 unchanged).

## [1.25.0] — 2026-11-20

### Added — Sixth wave of tier-2 apex fusions

- **Four more apex units**, this time second apexes on fusions that already had one.
  Place the tier-1 fusion on the grid, drop the base card onto it:
  - **Bulwark** = Citadel + Basalt — a 16000-HP fortress that still fires 2 bolts.
  - **Blizzard** = Frostcap + Rime — freezing mist dealing 70 dmg over longer range, still slows.
  - **Cindermortar** = EmberMortar + Cinderpod — lobbed 90-dmg splash shots.
  - **Prismnova** = GatlingPrism + Basalt — 8 bolts per volley, every 1s.
- **Pure data additions.** Each apex scales up only its own parent fusion's already-wired
  fields, so no new PrismDirector runtime wiring and no new art — each draws its lineage's
  shape in its own colors via an art fall-through. All four recipes are collision-free.

## [1.24.0] — 2026-11-20

### Added — Fifth wave of tier-2 apex fusions

- **Four more apex units** extend the chain-fusion tree again.
  Place the tier-1 fusion on the grid, drop the base card onto it:
  - **Ironclad** = Bastion + Spitter — a 9000-HP wall that fires 3 bolts at once.
  - **Glacierkeep** = GlacierWall + Basalt — 8000 HP wall that still slows its biters.
  - **Sunwell** = TwinGlowbud + Glowbud — generates +90 glow every 16s (3 motes).
  - **Solspire** = Sunlance + Flare — a 70-dmg bolt that keeps feeding +25 glow / 25s.
- **Pure data additions.** Each apex scales up only its own parent fusion's already-wired
  fields, so no new PrismDirector runtime wiring and no new art — each draws its lineage's
  shape in its own colors via an art fall-through. All four recipes are collision-free.

## [1.23.0] — 2026-11-20

### Added — Fourth wave of tier-2 apex fusions

- **Four more apex units** extend the chain-fusion tree again.
  Place the tier-1 fusion on the grid, drop the base card onto it:
  - **Twinstorm** = TwinSpitter + Spark — fires 3 bolts per volley, faster.
  - **Pyrelance** = Emberspitter + Flare — two 50-dmg fire bolts, faster.
  - **Infernowall** = Magmawall + Cinderpod — 6500 HP wall, biters take 75 dmg/s on contact.
  - **Glaciermine** = CryoTrap + Spark — a 3000-dmg mine that arms sooner, freezes 5x5 for 7s.
- **Pure data additions.** Each apex scales up only its own parent fusion's already-wired
  fields, so no new PrismDirector runtime wiring and no new art — each draws its lineage's
  shape in its own colors via an art fall-through. All four recipes are collision-free.

## [1.22.0] — 2026-11-20

### Added — Third wave of tier-2 apex fusions

- **Four more apex units** branch the chain-fusion tree a little further.
  Place the tier-1 fusion on the grid, drop the base card onto it:
  - **Forkstorm** = ForkSpitter + Spark — fires 2 bolts ahead and 3 behind, faster.
  - **Boulderstorm** = Bouldersling + Pebblesling — lobs a 90-dmg boulder that bounces on, faster.
  - **Thornkeep** = Thornwall + Basalt — 6000 HP wall, biters take 45 dmg/s on contact.
  - **Mistral** = Mistspitter + Mistcap — a bolt plus longer, stronger piercing mist.
- **Pure data additions.** Each apex scales up only its own parent fusion's already-wired
  fields, so no new PrismDirector runtime wiring and no new art — each draws its lineage's
  shape in its own colors via an art fall-through. All four recipes are collision-free.

## [1.21.0] — 2026-11-20

### Added — Second wave of tier-2 apex fusions

- **Six more apex units** extend the chain-fusion tree onto its thinner branches.
  Place the tier-1 fusion on the grid, drop the base card onto it:
  - **Sunflare** = Sunlance + Glowbud — faster sun lance with a bigger glow burst.
  - **Voltstorm** = Volt Spitter + Spark — chain-lightning bolts with wide splash.
  - **Magmasling** = Lavasling + Cinderpod — heavier lobbed magma that bursts on impact.
  - **Slam Keep** = Slamwall + Slamstone — 6000 HP wall that slams harder and faster.
  - **Maweater** = Fangspitter + Gulpvine — a bigger bite that swallows faster.
  - **Permasling** = Frostsling + Rime — heavy lobbed frost splash that slows.
- **Pure data additions.** Each apex scales up its own parent fusion's already-wired
  combat field shape, so no new runtime wiring was needed; art reuses each lineage's
  shape in its own colors. All six recipes are collision-free against existing pairs.

## [1.20.0] — 2026-11-19

### Added — Tier-2 apex fusions (chained fusions)

- **Six new apex units fuse a tier-1 fusion with a base card.** Place an existing
  fusion unit on the grid, then drop a base card onto it to combine the two into a
  higher "apex" hybrid, a second layer of chain-fusion depth:
  - **Prismstorm** = Gatling Prism + Spark — 6 bolts per volley every 1 s.
  - **Aegis Keep** = Citadel + Spitter — 12000 HP fortress that fires 4 bolts.
  - **Pyreburst** = Ember Mortar + Flare — lobbed 70-damage splash.
  - **Permafrost** = Hoarfang + Rime — two slowing bolts that build freeze.
  - **Maw Keep** = Gulpstone + Slamstone — 6000 HP wall that swallows faster.
  - **Whiteout** = Frostcap + Mistcap — freezing mist, 55 damage over 6 tiles.
- **Pure data additions.** Each apex reuses an existing unit's combat field shape
  with scaled numbers, so no new runtime wiring was needed. Art reuses each apex's
  lineage shape rendered in its own colors. All six recipes are collision-free
  against the existing fusion pairs.

## [1.19.1] — 2026-11-15

### Added — Title screen shows the build version, straight from this changelog

- **A version tag now rides beside the PRISM KEEP title.** It sits just off the
  title's right edge at the title's baseline, in the title's own cyan, so the
  build is identifiable at a glance from the menu.
- **The tag reads the newest version here at runtime.** `CHANGELOG.md` is the
  single source of truth: the title parses the first `## [x.y.z]` heading on
  launch and renders `vx.y.z`, so bumping the changelog bumps the title with no
  code change. A non-version heading such as the `[Unreleased]` one is skipped,
  and a literal fallback covers a build with no changelog beside it.

### Fixed — In-run HUD: the footer stops colliding and the timer stops dancing

- **The footer no longer overlaps itself at narrow widths.** At 1024×768 the left key-hint row
  (cards / next wave / remove / cancel / recipes / pause / restart / menu / help / slow mo) grew
  rightward while the right toggle chips (speed / auto glow / music / sound) grew leftward, with
  nothing measuring the two — so near a 4:3 window the clusters ran into each other and the hint
  text garbled under the chips. `DrawFooter` now follows the same squeeze-to-fit idiom the card bar
  already uses: it measures both clusters up front and, when their combined width plus a centre gap
  exceeds the screen, redraws *everything* at one uniform shrink factor. Every hint and every chip
  is kept — nothing is dropped — and a clear gap is guaranteed between the two.
- **The run timer and countdown no longer jitter each second.** The Canvas font is proportional, so
  a `1` is narrower than a `4`; the right-aligned run clock and the "Murk on field" count shifted
  horizontally every time a digit changed. A new `TxtMono` helper lays each digit in a fixed cell
  the width of a `0` (true tabular figures) while leaving non-digit glyphs their natural width, and
  the three per-second readouts in `DrawProgress` now route through it.

### Implementation notes

- **One shrink factor, applied at the draw call, not the data.** `DrawFooter` keeps the same two
  clusters and loops; only the per-cluster width measurement and a single `fs` scale were added, so
  the layout degrades gracefully instead of being re-authored for each breakpoint.
- **`TxtMono` is additive.** It sits beside `Txt`, reuses the existing `Measure` path, and centres
  each digit within its cell, so adopting it is a one-line swap at each readout and nothing else in
  the HUD is affected.
- Verified on the ship binary: compiles clean (exit 0) and a `--combo-shot` capture at 1024×768
  confirms the footer fits on one line with a clear centre gap and the timer readouts render tabular.

## [1.18.0] — 2026-11-14

### Added — Archetype counters + teaching puzzles: the flier and the digger get real answers

- **Two counter units that answer the movement archetypes head-on.** The Drifter (flies over
  ground defenders) and the Burrower (tunnels untargetable until it surfaces near the keep) used
  to be handled only indirectly — by lobs, sprays and back-bolts that happen to reach them. Now
  each has a dedicated counter you *place*, turning the archetype from a gotcha into a decision:
  - **Tethervine** (Cost 100, HP 900, 15s cooldown) — a coiled vine that whips a net up and
    **drops a Drifter out of the air onto its tile**. The moment the flier drifts over the vine
    it is latched to the ground: it loses its over-defender pass and becomes shootable by
    *anything* — a plain Spitter now clears it. (Drifters deal 0 bite damage, so a grounded one
    parks harmlessly; the Tethervine is a trap you set in the Drifter's path, not a wall.)
  - **Tremor Stake** (Cost 75, HP 700, 15s cooldown) — an iron-banded stake that hammers the
    ground and **forces a Burrower to surface early, right at the stake**, instead of popping up
    a tile from the keep. That buys the whole board behind it time to gun the digger down.
- **Three teaching puzzles — one archetype alone before it's ever mixed in.** Each new board is
  slotted *before* the mixed-archetype puzzle that uses the same enemy, so players meet a threat
  solo and learn its answer first:
  - **First Vault** — a Vaulter hops one defender, once; the lesson is to stack a second behind it.
  - **Tethered** — Drifters, cleared by dropping them onto a Tethervine and shooting them there.
  - **Tremor Line** — Burrowers, forced up early by a Tremor Stake and finished before they dig in.

### Implementation notes

- **One flight predicate, four call-sites.** All the places that asked "is this enemy airborne?"
  (straight-bolt skip, splash exclusion, the overhead engagement gate, render Z-offset) now route
  through a single `IsFlying(E)` helper (`Enemy(E.Type).bFlies && !E.bGrounded`), so a grounded
  flier is treated as a ground target everywhere at once — no divergent copies to keep in sync.
- **The latch is one bool, set by a per-tile scan before the gate.** A new `bGrounded` on the
  enemy and a counter-scan just ahead of the `bOverhead` computation: a tile holding a
  `bGroundsFliers` unit latches an overlapping flier down (`bGrounded = true`); a `bSurfacesBurrowers`
  unit clears an overlapping digger's `bUnder` so it surfaces there. Two new `FUnitDef` flags, no
  new subsystem; the units carry no projectile — the body is the counter.
- **Balance is winnable by construction.** Tethered: a grounded Drifter (0 bite) is chipped out by
  a single 20-dmg Spitter. Tremor Line: a Burrower's 50 bite would chew the 700-HP stake in ~14s,
  but a Slamstone one-shots the surfaced walker (1800) long before that.
- Verified on the ship binary via `--end-shot`: the build compiles clean (exit 0) and boots to a
  full HUD + end-of-run screen; the two counters sit in the card tray (indices 11–12) with their
  own art (vine+net; iron-banded stake).
- **Play-tested in-engine — all three teaching puzzles driven live to a win.** A `--puzzle-test`
  automation harness drops into each puzzle, places the authored counter, then lets the real
  scripted waves and combat/AI run at normal speed while it watches the counter's mechanic latch
  before asserting the board reaches `Won`:
  - **First Vault** — the Vaulter vaulted the front defender once and was then stopped; **won**,
    6/6 lanes held, 54.7s sim.
  - **Tethered** — a Drifter was dropped onto the floor by the Tethervine at tile 5.90 and shot
    there; **won**, 6/6 lanes, 54.8s.
  - **Tremor Line** — a Burrower was forced up early at tile 5.89 (vs the normal surface line of
    1.60 at the keep) by the Tremor Stake and finished before it dug in; **won**, 6/6 lanes, 63.6s.
  Each run captured a proof screenshot at the moment its mechanic latched. No balance or logic
  defect surfaced — all three counters behaved as designed on the first live run.

## [1.17.0] — 2026-11-14

### Added — Richer run summary: Glow gathered + Lanes held

- **The end screen now reports two more things the run already earned.** Alongside TIME, DEFEATED,
  FUSIONS, PEAK COMBO and ACCURACY, the summary grid now shows **GLOW** — the motes you gathered over
  the whole run — and **LANES HELD** (`n/6`) — how many of the six lanes the Murk *never* reached the
  pylon line in. A clean 6-of-6 defence and a leaky 2-of-6 hold now read apart at a glance, where
  before the scoreboard only ever said whether you won. Both sit in the same single row, so the screen
  stays one tidy band of stats.
- **The combo tier already scales the score — now that's confirmed and left visible.** A sustained
  chain earns escalating bonus points (CHAIN ×2 → SURGE ×3 → BLAZE ×5), folded into the point total
  and itemised in the summary's score breakdown (e.g. `… • 620 combo • …`), so the combo meter has
  real stakes on the scoreboard, not just a glow.

### Implementation notes

- **Glow was already tracked; only the display was missing.** `MotesCollected` has been counted per
  run all along — the change is one new summary cell that reads it. No new state.
- **Lanes held is one byte, set where the loss check already runs.** A `uint8 LanesBreached` bitmask
  on the director takes a bit per lane the moment any enemy reaches `PylonX` (right beside the existing
  pylon/defeat handling in `TickEnemies`), is cleared at both run-start resets, and the summary prints
  `Rows − popcount(LanesBreached)`. Six lanes, six bits; no per-lane struct, no subsystem.
- Verified on the ship binary via the existing `--end-shot` staging (a finished Standard Run with
  believable totals, frozen at Phase=Won): the summary renders all **seven** cells in one row —
  `3:34 TIME · 47 DEFEATED · 6 FUSIONS · 23 GLOW · 5/6 LANES HELD · x8 PEAK COMBO · 82% ACCURACY` —
  with the combo bonus itemised in the breakdown below. Captured in a screenshot; the staging flag
  carries no diagnostic and source ships clean.

## [1.16.0] — 2026-11-14

### Added — Chanter / Healer enemy archetype

- **An enemy that punishes spreading your fire.** The **Chanter** is a slow (Speed 0.2), 300-HP
  cowled caster that **mends every nearby ally**. In a timed pulse it restores HP to each living
  enemy within its aura — `HealRadius` 2.2 tiles ahead/behind and one lane either side — at
  **55 HP/s**, capped at each ally's full health and **never healing itself**. Left alive inside a
  cluster, it tops wounded allies back up faster than light, spread-out fire wears them down, so the
  tempo-correct answer is **focus-fire**: break the cluster or drop the Chanter first and the lane
  collapses on its own. It enters the mix from wave 6. A restoring aura ring ripples from the Chanter
  and a green mending glow marks each healed ally, so the heal reads at a glance — and tells the
  player exactly which target to prioritize.

### Implementation notes

- **Data-driven off two new fields, reusing the existing enemy tick — no bespoke subsystem.** The
  whole mechanic is `FEnemyDef::HealDps` (55 on the Chanter) and `FEnemyDef::HealRadius` (2.2);
  every other enemy leaves `HealDps = 0` and is unchanged. The pulse fires in `TickEnemies` off a
  per-enemy `FEnemy::HealTimer`: on each 0.7s tick it scans living allies in range and clamps each
  to `PrismData::Enemy(Type).HP * Diff.HPMult`. Healing only touches HP (it never adds or removes
  enemies), so iterating the `Enemies` array in place is reallocation-safe — no queue needed.
- Own art: a robed votive figure — cloaked
  cone body, hooded face-void, a floating channeled orb and a slow turning halo — a silhouette that
  reads "caster, shoot this first," distinct from the roster's tanks and biters.
- Verified in a live Standard Run on the ship binary via a staged `--healer-shot`: an intact Chanter
  sits mid-grid flanked by two wounded Brutes inside its aura — and across the staged ticks **both
  Brutes' HP bars visibly recover** while the aura ring and per-ally mending glow play, confirming
  the heal end-to-end rather than the mechanic in isolation. Captured in a screenshot. The staging
  flag carries no diagnostic; source ships clean. Binary (built 08:27) is newer than all source
  (latest 08:18), so the shipped `Game.exe` already contains this code — no rebuild was required.

## [1.15.0] — 2026-11-14

### Added — Splitter (death-split) enemy archetype

- **An enemy that punishes the one big bomb.** The **Splitter** is a bloated 700-HP body that crawls
  slowly (Speed 0.26) — the kind of target you are tempted to erase with a single heavy hit. But it
  does not simply die: **the instant it drops, it bursts into two Imps** — fast, weak children
  (270 HP each, Speed 0.4, so **faster than the parent and a quarter its health apiece**). Overkilling
  the body with one alpha strike does not end the threat; it converts one slow tank into two quicker
  runners splitting toward your keep. The clean answer is the opposite of a nuke: whittle it with
  sustained fire and have the lane ready to catch the pair the moment it pops. The children carry no
  split of their own, so the chain stops at them — two problems, never four. It enters the mix from
  wave 5 onward. A bright green burst ring marks the division so the split reads at a glance.

### Implementation notes

- **Data-driven off two new fields, reusing the existing spawn path — no bespoke subsystem.** The
  whole mechanic is `FEnemyDef::SplitCount` (2 on the Splitter) and `FEnemyDef::SplitInto`
  (`EEnemy::Imp`); every other enemy leaves `SplitCount = 0` and is unchanged. The split fires in
  `KillEnemy`: it reads the dying body's row/X **up front** (because `SpawnEnemy` grows the `Enemies`
  array and would invalidate the `FEnemy&` reference held mid-iteration), then **queues** the children
  into `SplitQueue` rather than spawning them inline. The queue is drained at a safe point at the end
  of `TickEnemies`, where each child spawns in the parent's lane with a small horizontal offset and a
  randomized animation phase. Because the child type (`Imp`) has `SplitCount = 0`, the split **cannot
  recurse** — a structural guarantee, not a runtime check.
- Own art: a distinct swollen, seam-split body
  whose silhouette reads "this will come apart," separate from the roster's tanks and biters.
- Verified in a live Standard Run on the ship binary via a staged `--splitter-shot`: one intact
  Splitter sits in an upper lane while a second is spawned and instantly killed — and **the two Imp
  children visibly appear in its lane** once the staged ticks drain `SplitQueue`, confirming the
  death-split end-to-end rather than the mechanic in isolation. Captured in a screenshot. The staging
  flag carries no diagnostic; source ships clean. Binary (built 08:27) is newer than all source
  (latest 08:18), so the shipped `Game.exe` contains this code — no rebuild was required.

## [1.14.0] — 2026-11-14

### Added — Siphon (economy-drain) enemy archetype

- **The first enemy that attacks your economy instead of your keep.** The **Siphon** is a hunched
  leech-teal crawler (260 HP) with a greedy amber maw. While it is on the field it bleeds your
  **Glow reserve** in a steady pulse — roughly **7 glow every 0.6s** (12/s) — rather than biting a
  defender. Leaving one alive is a running tax on the whole run: it does not break your line, it
  empties the bank you build that line from. The drain only ever takes what you have (clamped at 0),
  so it cannot push you negative, and it stops the instant the Siphon crosses the targetable line or
  the wave ends. The answer is tempo: kill it fast rather than tank it, because every second it
  walks is glow you will not get back. It enters the mix from wave 5 onward. Each leeched pulse
  winks a stolen mote out over the maw and marks the theft with a dim amber ring so the drain reads
  without watching the glow counter.

### Implementation notes

- **Data-driven off one new field, no bespoke subsystem.** The whole mechanic is `FEnemyDef::DrainDps`
  (>0 only on the Siphon) plus a per-enemy `FEnemy::DrainTimer` for the 0.6s pulse cadence. The drain
  itself is a single guarded block in `TickEnemies`: while playing, with glow left, and before the
  Siphon reaches `TargetableX`, the timer fires a `FMath::Min(Glow, DrainDps * interval)` leech so it
  can never over-draw. Every other enemy has `DrainDps = 0` and is byte-for-byte unchanged.
- Own art: a hunched body with a forward
  amber-lit funnel maw, a bulbous translucent segmented abdomen holding a pulsing "stolen-glow" orb,
  two braced spindly legs, and three amber motes spiralling toward the maw — a silhouette that reads
  "it is taking your glow" at a glance, distinct from every tank/biter in the roster.
- Verified in a live Standard Run on the ship binary via a staged `--siphon-shot`: the Siphon spawns
  on the field and the **Glow reserve visibly fell from 400 to 320** over ~7s of drain — the economy
  tax firing end-to-end, not just the mechanic in isolation. Captured in a screenshot. The pulse math
  was additionally confirmed by trace earlier: **7.2 glow leeched per 0.6s pulse** (DrainDps 12 ×
  0.6s), reserve stepping 400 → 392.8 → … → 320.8. The temporary trace was stripped before this ship
  build; source carries no diagnostic.

## [1.13.0] — 2026-11-14

### Added — Warden (frontal-shield) enemy archetype

- **An enemy you cannot answer by aiming straight down the lane.** The **Warden** is a cold-slate
  bulwark (240 HP) that marches behind a **burnished cobalt shield wall braced across its whole
  front** (650 shield). Straight bolts fired up the lane die on that wall — they are spent on the
  shield before a single point reaches its body. The shield only guards the front, though, so it
  has two clean answers: **flank it with a back-bolt** (any shot arriving from behind, `Dir < 0`,
  punches straight through to its HP), or **go over it with a lob or spray**, which clears the wall
  entirely. Once the shield is finally broken it drops its guard and rushes the keep (rage speed
  0.42 vs. its 0.2 crawl). It enters the mix from wave 6 onward. A single cold vision-slit glows in
  the shield face so the one gap the wall cannot close reads at a glance.

### Implementation notes

- **Reused the shield system already in the game rather than adding a parallel one.** The frontal
  shield (`FEnemy::Shield` / `FEnemyDef::Shield`, with the deplete-tell and rage handoff) already
  existed for the Pagehusk and Doorguard; the Warden's only genuinely new axis is **directionality**.
  So the whole mechanic is one new flag, `FEnemyDef::bFlankable` (true on the Warden alone), plus a
  **two-line gate** at the straight-bolt hit in `TickBolts`: `bFlank = Enemy(Type).bFlankable &&
  B.Dir < 0` is passed as the existing `bPierce` argument to `DamageEnemy`. A flanking back-bolt
  therefore bypasses the shield through the exact same code path lobs and sprays already use. The
  non-flankable Pagehusk and Doorguard are **byte-for-byte unchanged** — their shields still stop
  shots from every direction. No new runtime field: the Warden seeds `FEnemy::Shield` in
  `SpawnEnemy` like any other shielded enemy.
- Own art: a wide convex pavise group built as
  its own `ShieldPart` so the depletion tell hides the whole wall at once, distinct from the
  Doorguard's tall riveted tower.
- Verified in a staged `--warden-shot` run: a front hit left HP untouched while the shield absorbed
  (650→550), and a flanking back-bolt left the shield untouched while HP took the full hit
  (240→140) — the shield guards the front and only the front. Captured in a screenshot.
- Confirmed again in a live Standard Run with real towers firing across three lanes at once:
  under straight bolts the shield fell (570→450) while HP held steady at 240; a back-bolt flank
  froze the shield at 650 and drove HP down (120→40); a lob froze the shield at 650 and carried
  HP over it (200→160) — all three rules holding simultaneously in a running wave.

## [1.12.0] — 2026-11-13

### Added — Surge (self-frenzy) enemy archetype

- **An enemy whose threat pulses instead of holding steady.** The **Surge** is a crouched
  ember-brute (280 HP, smouldering red) that, on a timer, **whips itself into a brief
  self-frenzy** — every 4 s it flares molten-bright and, for 1.2 s, moves and bites at
  about 2.1× its normal pace, then settles back to a slow crawl for the next interval.
  It spawns calm, so the first flare is a full interval away. The colour flash is the
  tell: burst it during the lull and it is an easy slow target; let it reach your line
  mid-flare and the sudden speed-and-bite spike punishes a late answer. It enters the
  mix from wave 5 onward.

### Implementation notes

- Data-driven: `FEnemyDef` gained `SurgeInterval`, `SurgeDuration`, and `SurgeMult`, so
  the whole behaviour is three numbers on the Surge's row (`4 s` / `1.2 s` / `2.1×`). The
  pulse lives in `TickEnemies`: a per-enemy `SurgeTimer` counts down to the next onset and,
  while frenzied, a `SurgeLeft` duration counts back down — each mutates only the enemy's
  own two floats, so iterating the `Enemies` array in place stays reallocation-safe. The
  speed-and-bite spike folds into the existing `Mul` scalar (`Mul *= SurgeMult`) that
  already scales **both** the walk step and the bite clock, so no separate edit to `BiteDps`
  or the move code was needed and **no bolt, shield, or collision code was touched**. The
  frenzy only advances while the match is playing and the enemy is not frozen. While
  `SurgeLeft > 0` the piece flares brightness 2.4 and animates hot (the molten tell). An
  original ember-brute art shape (charred matte torso, jutting brow, a five-cone molten
  dorsal ridge with glowing vent-seams, an inner-heat ghost shell, flank ring-vents, a
  hot-cored jaw, braced forelegs, and embers lifting off a spinning heat group) was added
  in `BuildEnemyPiece`; a `--surge-shot` flag stages one intact on-board Surge for
  verification. Verified via a temporary diagnostic log: the enemy spawned calm, entered
  its first frenzy one full interval in (`Mul ×2.10 for 1.2 s`) and ended it ~1.2 s later
  on schedule, after which the cycle repeats; the log was removed and the binary rebuilt
  clean.

## [1.11.0] — 2026-11-13

### Added — Siphon (economy-drain) enemy archetype

- **An enemy that attacks your economy instead of your defenders.** The **Siphon** is a
  slow, hunched leech (260 HP, teal) that, while it is on the field, **drains your Glow
  reserve** on a timed pulse — every 0.6 s it leeches a fixed amount of Glow straight
  out of your bank, taxing the resource you spend on cards rather than chewing through a
  wall. Leaving one alive is quietly expensive: the longer it stands, the less you can
  afford to build. It never drains you below zero. It enters the mix from wave 5 onward.

### Implementation notes

- Data-driven: `FEnemyDef` gained `DrainDps`, so the tax is just a number on the
  Siphon's row (`DrainDps = 12`). The pulse lives in `TickEnemies`: a per-enemy
  `DrainTimer` counts down to a fixed 0.6 s interval, then removes
  `min(Glow, DrainDps × interval)` from the player's `Glow` — the `min` clamps the
  drain so the reserve can never go negative. It only fires while the match is playing,
  the Siphon is within the targetable line, and Glow remains, and it mutates only the
  `Glow` scalar, touching no bolt or collision code. Each pulse winks an amber mote over
  the Siphon and rings an amber theft-marker on the ground. An original leech art shape
  (hunched body, segmented translucent abdomen holding a stolen-glow orb, a forward
  funnel maw lit amber, braced legs, and motes spiralling into the maw) was added in
  `BuildEnemyPiece`; a `--siphon-shot` flag stages one intact on-board Siphon with a
  400 Glow reserve for verification. Verified via a temporary diagnostic log: the Siphon
  leeched exactly 7.2 Glow per pulse (400 → 392.8 → 385.6 → … → 320.8) with the on-screen
  Glow counter tracking down in step; the log was removed and the binary rebuilt clean.

## [1.10.0] — 2026-11-13

### Added — Chanter (Healer) enemy archetype

- **A support enemy that mends the monsters around it.** The **Chanter** is a slow,
  cowled votive figure (300 HP, violet) that never bites hard but pulses a **mending
  aura** — every 0.7 s it restores health to each living monster in its lane and the
  two lanes either side, within 2.2 tiles ahead or behind, never healing past that
  ally's full health and never healing itself. Left alone behind a wall of tougher
  monsters it quietly undoes your chip damage, so it rewards focus-firing the support
  before grinding the front line. It enters the mix from wave 6 onward.

### Implementation notes

- Data-driven: `FEnemyDef` gained `HealDps` and `HealRadius`, so the aura is just
  numbers on the Chanter's row (`HealDps = 55`, `HealRadius = 2.2`). The pulse lives
  in `TickEnemies`: a per-enemy `HealTimer` counts down to a fixed 0.7 s interval,
  then heals `HealDps × interval` to each eligible ally, capped at
  `PrismData::Enemy(Type).HP × HPMult` (there is no `MaxHP` field — the cap is
  computed from the data row and the active difficulty). Healing only mutates `HP`,
  so iterating the `Enemies` array in place is reallocation-safe — unlike spawning.
  Each mended ally gets a green mending glow and the Chanter emits an aura ripple
  ring. An original cowled-votive art shape (robed cone, lit hem band, hooded dome,
  floating orb in a ghost-aura shell, spinning halo) was added in `BuildEnemyPiece`;
  a `--healer-shot` flag stages an intact Chanter flanked by two wounded Brutes for
  verification. Verified via a temporary diagnostic log: both Brutes, damaged to
  1000/3000, stepped up +38 HP per pulse (1000 → 1038 → 1077 → … → 1346) toward the
  3000 cap without overshoot; the log was removed and the binary rebuilt clean.

## [1.9.0] — 2026-11-13

### Added — Splitter enemy archetype

- **A new enemy that divides when it dies.** The **Splitter** is a slow, sturdy
  dividing-cell creature (700 HP, sickly-green) that bursts into **two fast, weak
  Imps** the instant it is destroyed — the children appear in the same lane where
  the parent fell. Dumping one big hit into it simply makes two problems, so it
  rewards sustained, spread-out fire over a single heavy shot. It enters the mix
  from wave 5 onward.

### Implementation notes

- Data-driven: `FEnemyDef` gained `SplitCount` and `SplitInto` fields, so the
  divide behaviour is just numbers on the Splitter's row (`SplitCount = 2`,
  `SplitInto = Imp`) — the chosen child (the existing Imp) carries `SplitCount = 0`,
  so splits cannot recurse. On death, `KillEnemy` queues the children into a new
  member `SplitQueue` rather than spawning them inline: `SpawnEnemy` grows the
  `Enemies` array and would invalidate references held while the enemy loop is
  iterating, so the queue is drained at the proven-safe point after that loop in
  `TickEnemies` (the Row/X of the parent are captured into locals before any spawn).
  An original dividing-cell art shape (two seam-pinched lobes with inner nuclei) was
  added in `BuildEnemyPiece`; a `--splitter-shot` flag stages one intact Splitter
  and one freshly-killed one for verification.

## [1.8.0] — 2026-11-13

### Added — Daily seeded challenge

- **One fixed challenge a day, the same for every run of that day.** A new gold
  **Daily** pill on the title screen (paired beside the Mutator pill, or the **C**
  key) shows today's date and the twist it carries — e.g. `Daily Nov 13: Blitz` —
  and launches a Standard run locked to that mutator. The twist is derived from the
  calendar date alone, so it is identical on every launch that day and no two days
  in a row march predictably through the list. The run saves nothing: it ignores
  and leaves untouched the remembered Mutator and Difficulty choices, always
  playing at Normal with the day's mutator, so a Daily never disturbs a normal
  run's settings.

### Implementation notes

- The day's seed is simply today's `YYYYMMDD` as an integer; the mutator is that
  seed through a multiplicative hash (`× 2654435761`, Knuth) reduced to one of the
  three real twists (Swarm / Juggernaut / Blitz — never None). The hash is used
  rather than a raw `seed % 3` so consecutive dates don't cycle in lockstep, while
  staying a pure function of the date — fully deterministic, no stored state. A
  Daily run rides the existing mutator plumbing: a single `bDailyRun` flag makes
  `ActiveMut()`/`ActiveDiff()` read the seeded mutator (and force Normal) instead
  of the saved pick, so no spawning or combat code changed. A `--daily` launch flag
  drops straight into today's run, and `--daily-date YYYYMMDD` pins the seed date so
  the determinism is reproducible for testing and screenshots.

## [1.7.0] — 2026-11-13

### Added — run mutators

- **A run can now carry an optional twist.** A new `Mutator:` pill on the title
  screen cycles through four choices — **None**, **Swarm** (far more Murk, each at
  low health), **Juggernaut** (fewer foes, each a wall), and **Blitz** (everything
  comes quicker) — chosen by click or the **M** key before a run starts. The pick
  is remembered between sessions, and the active mutator is named on the
  end-of-run summary header so a finished run shows which twist it was played
  under. Puzzle mode ignores mutators (it is hand-tuned), mirroring the existing
  rule that puzzles always run at Normal difficulty.

### Implementation notes

- Each mutator is expressed purely through the same three multipliers a
  difficulty already uses — HP, enemy speed, and spawn budget — so no spawning,
  movement, or combat code needed changing: every existing consumer of those
  multipliers picks the mutator up for free. Mutator and difficulty compose in
  exactly one place: `ActiveDiff()` now returns a cached composed definition
  (difficulty × mutator), recomputed only when the (mode, difficulty, mutator)
  key changes. `ActiveDiff()` is read per-enemy per-frame, so the cache keeps the
  composition allocation-free on the hot path rather than multiplying on every
  read. Swarm/Juggernaut/Blitz are deliberately budget-neutral-ish trades (more
  but weaker, fewer but tougher, faster but costlier) so no single one is a free
  win over the tuned baseline.

## [1.6.0] — 2026-11-13

### Added — score breakdown on the run summary

- **The end-of-run summary now explains the score.** Beneath the headline point
  total, a caption lists the named parts the total is made of — e.g.
  `2000 progress • 470 defeated • 150 fusions • 620 combo • 2000 win` — so the
  number is no longer opaque. A part that scored nothing (no fusions on the run,
  a loss with no win bonus) is left out, so the line only shows what actually
  earned points. This surfaces the combo bonus from 1.5.0 directly on the
  scoreboard: the points a sustained chain earned now appear as their own
  `combo` term rather than vanishing into the total.

### Implementation notes

- A new `APrismDirector::ScoreParts()` returns the run's score split into its
  named terms (progress / defeated / fusions / combo / win), each with its point
  value. It is now the single source of truth for the score: `RunPoints()` sums
  exactly these parts and the end summary lists them, so the headline total and
  the breakdown beneath it can never drift apart — the same anti-drift pattern
  the shared `ComboMult` helper uses for the combo meter. `RunPoints()` returns
  the identical value as before (the parts sum to the old formula), so existing
  high scores are unaffected.

## [1.5.0] — 2026-11-13

### Added — combo score multiplier

- **A sustained combo now scales points, not just glow.** Each kill made inside a
  live chain is worth more on the scoreboard the higher the combo tier climbs,
  using the same thresholds the on-screen combo meter already shows: **CHAIN**
  (≥2) pays **×2**, **SURGE** (≥4) **×3**, **BLAZE** (≥6) **×5**. A base kill is
  worth 10 points; the combo adds `(mult − 1) ×` that, so a CHAIN kill scores 20,
  a SURGE kill 30, and a BLAZE kill 50. The bonus accumulates into the run's point
  total, so holding a chain genuinely moves the high-score table — the meter now
  carries stakes, not just a glow payout.
- **The combo meter headlines the multiplier.** The in-match pill now reads e.g.
  **`SURGE  x3 pts`** — the score multiplier the chain is currently worth — so the
  stake is visible while you play. The raw chain length still flashes in the combo
  floater on each kill, so no information is lost.

### Implementation notes

- A single `APrismDirector::ComboMult(int32)` helper maps combo tier → multiplier
  and is shared by the scoring code and the HUD meter, so the two can never drift
  out of sync. The per-run bonus is tracked in a new `ComboScore` stat, folded into
  `RunPoints()` alongside the existing kill/fusion/progress terms, and reset with
  the other run stats in `StartMode` / `StartPuzzle`. The base `Kills × 10` term is
  unchanged, so no points are double-counted.

### Changed / touched

- `Source/Game/PrismDirector.h`, `PrismDirector.cpp` — the `ComboScore` stat, the
  shared `ComboMult` helper, per-kill combo-scaled accumulation, the `RunPoints()`
  term, and the run-stat resets. `--end-shot` seeds a believable `ComboScore` so the
  summary's point total reflects the multiplier.
- `Source/Game/PrismHUD.cpp` — the combo pill label now shows the live `×N pts`
  multiplier via the shared helper.

## [1.4.0] — 2026-11-13

### Added — combo meter + enriched run summary

- **In-match combo meter** — a persistent tiered combo readout in the juice layer,
  rising through **CHAIN** (≥2), **SURGE** (≥4), and **BLAZE** (≥6) as hits chain
  within the 1.5s combo window. It sits alongside the existing combo floater rather
  than replacing it, so the brief pop and the sustained meter reinforce each other.
- **Enriched end-of-run summary** — the result screen's stat panel grows from three
  tiles to five, adding **PEAK COMBO** (the highest combo reached in the run) and
  **ACCURACY** (bolt hits per shot, clamped to 100% because piercing can land more
  than one hit per shot). TIME / DEFEATED / FUSIONS are unchanged; the row is
  re-centered and the fonts shrink slightly so all five fit the existing panel width.

### Fixed

- **Run stats accumulated across runs** — `ShotsFired`, `BoltHits`, `Kills`,
  `Fusions`, and `MotesCollected` were never zeroed at the start of a run, so each
  new run's summary inflated with the previous run's totals. They are now reset
  alongside the combo state in both `StartMode` and `StartPuzzle`. (The new
  `PeakCombo` is reset the same way.)

### Internal / tooling

- **`--combo-shot`** / **`--end-shot`** — dev-only capture flags that stage a live
  mid-match board (the combo kept lit each frame) or a finished winning run, so the
  new combo meter and end summary can each be screenshotted via the existing
  `--screenshot` path. They touch nothing in normal play.

### Changed / touched

- `Source/Game/PrismHUD.cpp` — the tiered combo meter in `DrawJuice`; the five-tile
  stat row in `DrawEnd` (PEAK COMBO + ACCURACY added, row re-centered).
- `Source/Game/PrismDirector.h`, `PrismDirector.cpp` — `PeakCombo` stat field,
  peak-combo tracking at the combo increment, and the run-stat reset in `StartMode`
  / `StartPuzzle`.

## [1.3.0] — 2026-11-07

### Changed — title-screen polish pass

A readability and hierarchy pass over the title menu. No gameplay, balance, or
content changed; all edits are in the title draw and the pill rect helpers.

- **Engine-path debug lines hidden** — the two developer lines on the title
  screen (`Game folder: … (press O …)` and `Install file: … (press I …)`) are no
  longer drawn. The **O** and **I** shortcuts still work silently (they live in
  `PrismPlayerController.cpp`, independent of the on-screen text), so a developer
  can still open the game folder or the setup file without the shipping screen
  showing engine paths.
- **Puzzles reads as a mode launcher, not a setting** — on the selector row,
  **Difficulty** toggles a value, so it keeps the plain pill; **Puzzles** starts a
  board, so it is given a mode-button's visual weight (accent-tinted glass, a gem
  icon, and a bold label) while keeping the selector row's geometry. The two now
  read as two different kinds of control rather than two settings.
- **In-match tip replaced with a title-appropriate line** — the title screen's
  bottom line now reads *"Six lanes, one keep. Hold the light until the Murk
  breaks. Press H for how to play."* The mechanics tip is unchanged on the
  playing screen, where it belongs.
- **Selector and info pill rows aligned** — the two selector pills (Difficulty ·
  Puzzles) were narrower than the three info pills below and their rows did not
  share an outer span. The selector pill centers moved outward (`Cx±165` →
  `Cx±204` in `DifficultyButtonRect` / `PuzzleButtonRect`) so the selector row's
  outer edges align with the info row at `Cx±322`, and the wider gap between
  Difficulty and Puzzles reinforces the setting-vs-launcher distinction. These
  rect helpers drive both the draw and the click hit-test, so the clickable areas
  moved with the visuals.
- **Verified already-present** — keyboard-hint key caps are on all five pills
  (D / P / H / S / L; mode buttons have no hotkey and correctly show none), and
  the pill hover/focus state (halo + lit glass + white label) was already wired on
  every pill. No code change needed; confirmed by inspection and screenshot.

### Changed / touched

- `Source/Game/PrismHUD.cpp` — removed the two debug path lines; gave the Puzzles
  pill its launcher treatment; retitled the title-screen bottom tip.
- `Source/Game/PrismDirector.cpp`, `PrismDirector.h` — `DifficultyButtonRect` /
  `PuzzleButtonRect` centers moved to `Cx±204` for row edge-alignment.

## [1.2.0] — 2026-11-07

### Added

#### Puzzle mode
A new **Puzzles** picker on the title screen (its own glass overlay, opened by the
**Puzzles** pill or the **P** key) offers three hand-authored boards. Each board is a
fixed problem rather than a procedural wave: a set start economy, a **locked loadout**
(cards outside the kit are greyed right out and can't be placed or hotkeyed), a few
defenders already on the field, and a scripted enemy run. The win goal is to **clear
the board** — survive and empty the script, reusing the existing `FieldClear()` check.

| Board | Goal | Loadout | Teaches |
|-------|------|---------|---------|
| **First Light** | Clear the Murk | Glowbud · Shard Spitter · Basalt Block | A wall holds; a spitter clears. Learn the line. |
| **Over the Wall** | Stop the Vaulters | Glowbud · Shard Spitter · Basalt Block | One wall is vaulted free — double up behind it. |
| **Air and Earth** | Ground them, catch them | Pebblesling · Slamstone · Rime Prism | Lobs reach the Drifters; a trap catches the Burrowers. |

Pick a board by click or number key. In a board, **R** restarts that same board (not a
fresh standard run), and the top banner shows the goal and remaining-enemy progress.

### Balance

A solvability-and-difficulty pass over the three boards, using only board-local levers
(start glow, locked loadout, pre-placed defenders, scripted run) — no global enemy or
unit stats were touched, since those are shared with Standard / Boss Rush / Endless. The
difficulty ramp is now **First Light < Over the Wall < Air and Earth**.

- **First Light** — the two scripted Skitters each demanded their own wall, over-taxing
  the teaching board; the second is now a Murkling, so one wall and one spitter line
  teach the lesson cleanly.
- **Over the Wall** — four simultaneous Vaulter lanes could not be doubled-up under
  Basalt's 30s cooldown (only two walls could be seated in time). Now two Vaulter lanes
  staggered ~8s apart, with lone Murklings in the others, and start glow **300 → 350** to
  seat four spitters plus the two extra walls.
- **Air and Earth** — the old kit (Shard Spitter · Rime Prism · Pebblesling) had no answer
  to a 650 HP Burrower, so the board was unwinnable. Shard Spitter is swapped for
  **Slamstone** (a mine that arms instantly and leaps for 1800 — one-shots a surfacing
  Burrower), and Burrowers are trimmed four → two so each is covered by one placement of
  the single Slamstone card (30s cooldown). Pebblesling still lobs the Drifters; Rime still
  slows. The air-and-earth lesson is intact.
- **Difficulty pin** — puzzles are hand-tuned for Normal, so combat scaling now reads an
  `ActiveDiff()` helper that returns Normal in Puzzle mode regardless of the menu
  difficulty. The player's saved choice is left untouched and still drives the other
  modes; previously a Veteran/Merciless selection silently inflated puzzle HP, speed, and
  wave budget and could make a hand-balanced board unwinnable.

### Fixed

- **Title-screen layout** — the new **Puzzles** pill was landing on top of the
  *How to play · High scores · Graphics* row. The title menu is now a two-row
  selector block: **Difficulty · Puzzles** paired on their own row directly under
  the three mode buttons, and the three info pills on a separate row below, with
  wide margins between every pill. The rect helpers that position these pills
  (`DifficultyButtonRect` / `PuzzleButtonRect` / `HelpButtonRect` /
  `ScoresButtonRect` / `GraphicsButtonRect` in `PrismDirector.cpp`) drive both the
  draw and the click hit-test, so the clickable areas moved with the visuals.

### Internal / tooling

- **`-puzzle-menu`** — opens the board picker on load (for screenshots).
- **`--puzzle N`** — drops straight into board *N* (1-based) on load, for screenshots
  and tests.

### Changed / touched

- `Source/Game/PrismData.h`, `PrismData.cpp` — `FPuzzleDef` (goal, start glow, locked
  loadout, pre-placed defenders, scripted spawns) and the three-board `Puzzles()` table.
- `Source/Game/PrismDirector.cpp`, `PrismDirector.h` — `EMode::Puzzle`, `bPuzzle` picker
  state, `StartPuzzle()` / `TogglePuzzle()`, `CardAllowed()` loadout lock, puzzle win in
  `Simulate`, restart/tick/score branches, the two CLI flags, and the `ActiveDiff()`
  helper that pins Puzzle-mode combat scaling to Normal (used by the three HP / speed /
  wave-budget call sites; `CurDifficulty` itself is never mutated).
- `Source/Game/PrismHUD.cpp`, `PrismHUD.h` — the `DrawPuzzle` picker overlay, the
  **Puzzles** title pill, the puzzle banner, and the greyed-out locked cards.
- `Source/Game/PrismPlayerController.cpp` — picker keys (number to start, Esc/P to close)
  and the **P**-on-title opener.

## [1.1.0] — 2026-11-07

### Added

#### Three new movement enemies
Each one bends the lane rules in a different way, so an all-purpose wall no longer
holds every row. The counters below are the intended answers, not hard immunities.

| Enemy | Speed | Behavior | Intended counter |
|-------|-------|----------|------------------|
| **Vaulter** | 0.30 | Vaults clean over the **first** defender it reaches, lands behind it, then walks normally for the rest of the lane. | Stack a second defender — only the first vault is free. |
| **Drifter** | 0.28 | Floats above the ground the whole lane; melee and ground defenders swing underneath it. | Lobbed / spray units and freeze effects, which reach airborne targets. |
| **Burrower** | 0.30 | Tunnels under the front row (untouchable while submerged) and surfaces near the keep. | Back-firing Fork / Fangspitter and lane-blast that hit where it resurfaces. |

#### Difficulty system
Selectable from the menu (new **Difficulty** picker on the title screen). Each tier
scales enemy HP, move speed, and the per-wave spawn budget:

| Difficulty | Enemy HP | Enemy speed | Wave budget |
|------------|----------|-------------|-------------|
| Easy | 0.70× | 0.85× | 0.75× |
| Normal | 1.00× | 1.00× | 1.00× |
| Veteran | 1.40× | 1.10× | 1.20× |
| Merciless | 2.00× | 1.20× | 1.60× |

### Internal / tooling

- **`--enemy-film=<DIR>`** — dev-only capture flag that stages the three new enemies
  in a single run and saves a frame burst (`frame000.png`…) spanning their
  vault / float / burrow-and-surface, for stitching into a motion GIF.
  Use with `-benchmark -fps=30` so game time advances a fixed step per frame under
  the uncapped automated framerate.

### Changed / touched

- `Source/Game/PrismData.h`, `PrismData.cpp` — enemy enums, behavior flags, stat
  fields, enemy definitions, and the difficulty scaling table.
- `Source/Game/PrismDirector.cpp`, `PrismDirector.h` — vault / fly / burrow movement,
  difficulty scaling applied to HP / speed / wave budget, and the `--enemy-film` path.
- `Source/Game/PrismArt.cpp` — art shapes for the three new enemies.
- `Source/Game/PrismHUD.cpp`, `PrismHUD.h` — the Difficulty picker and title-screen pill.
- `Source/Game/PrismPlayerController.cpp` — menu wiring for the difficulty selector.

### Notes

- All content is made for this project; no
  third-party game files, names, or art are used.
- Verified with the in-engine self-test (6/6 pass, no regressions) and screenshots of
  the new menu and enemies; a 64-frame motion GIF confirms the three behaviors.
