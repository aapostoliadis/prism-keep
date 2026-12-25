# Prism Keep — Vast Improvements, Aimed at the Game

*A grounded design proposal. Nothing here has been implemented — this is a menu to choose from.*
*Written 2026-11-27 from a full read of `PrismData.h/.cpp` (tables) and `PrismDirector.h/.cpp` (the live director/sim). Line anchors below are from that read. Where something **already exists in code**, it's marked ✔ — the proposal there is to extend it, not build it.*

---

## The honest diagnosis first

Prism Keep already has an unusually **large** content surface for a lane-defense game: 13 keyable base cards, ~18 tier-1 fusions, and **seven "waves" of tier-2 "apex" fusions** (~34 recipes, `BuildRecipes` PrismData.cpp:314-382), plus a rich bestiary with real movement archetypes (Vaulter, Drifter, Burrower, Splitter) and support archetypes (Chanter, Siphon, Surge, Warden) — each with a dedicated counter. The problem is **not** "needs more stuff."

The director confirms the real gap: **the whole game is available at minute zero and almost none of it is explained.** The full 13-card palette is keyed from the start (`CardUnits()` PrismData.cpp:633, `HandleKeyCard` cpp:1485); there's **no between-wave shop, draft, reward, or unlock** anywhere; and **nothing carries between runs except a 10-row `HighScores.csv` and a best-Endless marker** (`LoadScores`/`SaveScores` cpp:1223-1277). So the ~53 fusion recipes and the entire archetype-counter design are dark matter: reachable in principle, invisible in practice.

Thesis: **you over-delivered on content and under-delivered on legibility.** Every theme below is the same move — take a system you already built and let the player *see it, want it, and reach it.* Six themes, ranked by payoff-to-effort.

---

## Theme 1 — Make the fusion tree a discoverable system, not a secret (highest payoff)

**What exists:** `FuseResult(Placed, Card)` (PrismData.cpp:647) fuses a dropped base card onto a placed defender; ~53 recipes, all **unordered** (`bOrdered=false`), in two tiers (tier-1 = two base cards; apex tier-2 = a placed tier-1 fusion + a dropped base card). Fusion is **free** — you pay only for the dropped base card; apex units have no Cost/Cooldown and can *only* be produced by fusing. This is the game's crown jewel and it's entirely undiscoverable.

**The problem:** a new player places Spitter, places another, and never learns Spitter+Spitter→Twin Spitter→Fork Spitter→Gatling Prism→(apex) Prismstorm. Two-thirds of the roster is unreachable by anyone who doesn't already know the recipes.

**Proposed:**
1. **A Codex / fusion grimoire** — a browsable tree (base → tier-1 → apex) with undiscovered nodes as silhouettes; discovering a fusion in-run permanently unlocks its node. Converts hidden content into a collection goal.
2. **In-run fusion preview** — when a held card hovers over a *placed* defender that would fuse, show a ghost of the result (name + silhouette). `FuseResult` already computes it deterministically; this is the single highest-leverage change in the game.
3. **"Fusion available" shimmer** — if the player holds the two cards for a recipe they've never made, nudge once. Teaches the system with no tutorial wall.

**Why first:** it unlocks content you've already paid to build. Everything downstream depends on players knowing the tree exists.

---

## Theme 2 — Close the archetype loop: telegraph threats, reward the counter

**What exists:** real enemy archetypes with real counters, all confirmed in the director (`TickEnemies` counter logic ~cpp:2616):
- **Drifter** (`bFlies`, bite 0) floats over ground defenders — only lobs/sprays/ice reach it; **Tethervine** (`bGroundsFliers`, cost 100) nets it down.
- **Burrower** is untouchable underground until it surfaces near the keep; **TremorStake** (`bSurfacesBurrowers`, cost 75) forces it up early.
- **Vaulter** leaps the first wall once (`VaultSpeed`); **Warden** has a frontal shield but is `bFlankable` (back-bolts/lobs/sprays bypass); **Splitter** dies into 2 Imps; **Chanter** heals (`HealDps=55`); **Surge** self-frenzies.

**The problem:** the counters are a *trap*, not a tool — the player can only bring Tethervine/TremorStake if they know the wave composition in advance, and waves are a weighted random draw (`SpawnWave` cpp:1821). A grounding defender nobody can know to deploy is wasted design.

**Proposed:**
1. **Pre-wave threat readout** — the "big wave" warning already fires `FlagWarning=5s` before flag waves (cpp:1796) ✔; extend it to show incoming archetypes as icons ("This wave: Fliers + Shielded"). Turns counter cards from gotcha into strategy.
2. **Counter clarity in the card** — blurbs should say *what it's for* ("grounds fliers so your lane can hit them"), and the UI should flash the relationship when a matching enemy appears.
3. **Make the Siphon the economic villain it wants to be** — confirmed: Siphon leeches `DrainDps=12` glow/s while alive (PrismData.cpp:299). Lean in: killing a Siphon **refunds a burst of glow** (reclaim what it stole), creating a sharp "kill the leech now" decision that ties the bestiary to the economy (Theme 3).
4. **Warden's `bFlankable` is a built-in teaching moment** — a front-shielded enemy that dies to back-bolts is exactly what Fork Spitter (`BackBolts`) exists for. Surface that relationship; it rewards roster knowledge.

---

## Theme 3 — Turn the run economy into a felt pressure curve

**What exists:** single currency "glow." `StartGlow=500`; sky motes worth `SkyMoteValue=25` drop every `SkyMoteInterval=7.5s` from random cols 3–8 and **never fade — they must be collected** (confirmed). Producers tick (Glowbud +25/25s up to Sunwell +90/16s). Budget scales (`WaveBudgetUnit=50 × (1+floor(0.8W))`, flag waves ×2.5). **There's already a combo system** ✔ — `ComboMult` (cpp:1158): combo ≥2→×2, ≥4→×3, ≥6→×5, feeding `ComboScore`.

**The problem:** glow income is almost entirely *passive and safe* — motes fall, buds tick, you spend. The combo multiplier exists but isn't a *driver* of decisions. The best defense games make you trade economy against defense every few seconds.

**Proposed:**
1. **Give uncollected motes a cost** — they never fade today, so hoarding is free. A late-game enemy that eats loose motes (or a shrinking collect window) makes "collect now vs. place now" a real micro-decision — the classic falling-resource tension.
2. **Reward the early-wave call** — the player can already call the next wave early with Space once `CallableWave` is set ✔, but it's pure tempo with no upside. Attach a **glow/score bonus for calling early** (bigger the more of the current wave is still alive), turning an existing button into a genuine risk/reward lever. The threshold math (`WaveThresholdMin/Max` 0.40–0.65) is already there to drive it.
3. **Surface and spend the combo** — the ×2/×3/×5 combo already exists but only affects score. Let a high combo *also* feed the economy (e.g. combo-funded glow, or a combo-gated fusion). This makes the existing mechanic a goal players chase, not a stat they notice at the end.
4. **Glow banking / interest** (optional) — "unspent glow earns +N%" turns hoarding into a strategy branch vs. tempo play. Small code, large surface.

---

## Theme 4 — Exploit the difficulty × mutator matrix and the daily you already have

**What exists:** `EDifficulty` (Easy 0.7/0.85/0.75 → Merciless 2.0/1.25/1.6 on HP/Speed/Budget) and `EMutator` (Swarm/Juggernaut/Blitz) **compose multiplicatively** into `ActiveDiff()` (cpp:968-990). And a **daily seeded run already exists** ✔ — `DailySeedToday()` (cpp:802) with `DailyMutator()` = a date hash (cpp:811), forced to Normal. There is **no adaptive difficulty** anywhere — all static multipliers.

**The problem:** the daily is a deterministic run with no social or progression hook, and the difficulty×mutator space is a combinatorial engine that's barely used.

**Proposed:**
1. **Give the daily a leaderboard spine** — it's already deterministic; add a per-day score board (local at minimum, using the existing `HighScores.csv` plumbing) and a shareable end-card. Near-zero new content, real retention.
2. **A weekly fixed difficulty+mutator+seed challenge** — rotate a named combo ("this week: Veteran + Blitz"). Reuses everything above.
3. **Mutator-stacking "ascension" ladder** — after clearing Merciless, let players stack mutators for score multipliers (Swarm+Blitz = a swarm of fast enemies). Roguelite endless scaling straight out of existing multipliers.
4. **Fix BossRush's ceiling** — `SpawnBossRound` is a literal `switch(R)` for rounds 1–4 (cpp:1899) and doesn't scale. Make it procedural (budget-driven like `SpawnWave`) so BossRush can be an endless mode too.

---

## Theme 5 — Give the 6 authored puzzles a spine (the onboarding you're missing)

**What exists:** `FPuzzleDef` with **6 hand-authored boards** (PrismData.cpp:428-598): fixed start-glow, locked loadout, pre-placed defenders, scripted spawns, win on field-clear. Each teaches one lesson — First Light (wall+spitter), First Vault / Over the Wall (Vaulter), Tethered (Drifter+Tethervine), Tremor Line (Burrower+TremorStake), Air and Earth (combined). The in-code comments (cpp:449-594) even document earlier unwinnable versions that were retuned — these are carefully balanced tutorials.

**The problem:** they're a flat list. Nothing tells the player they form a curriculum (walls → vaulters → fliers → burrowers → combined), and none of them teach the *fusion* system that the main mode secretly runs on.

**Proposed:**
1. **Sequence them as a visible onboarding campaign** — a path where each board teaches one archetype/counter and the next introduces the enemy that breaks the last solution. Content is authored; it needs a map and gating.
2. **Add 3–4 fusion puzzles** — "two Spitters, one tile: what do you make?" The missing bridge between the puzzles (which teach placement) and the main mode (which is about fusion).
3. **Fold the existing daily (Theme 4) in as a "daily board"** so the puzzle pipeline and the daily share a front door.

---

## Theme 6 — Wire the meta-progression you've half-built

**What exists:** a real **end-of-run summary already exists** ✔ (`--end-shot` staging ~cpp:363, fields from `PrismDirector.h`): TIME, DEFEATED, FUSIONS, GLOW, LANES HELD, PEAK COMBO, ACCURACY. Per-run stats are tracked (Kills, Fusions, MotesCollected, PeakCombo, LanesBreached) and scored (`RunPoints` cpp:1167: progress + kills + fusions×25 + combo + win bonus). Persistence = one `HighScores.csv` (top 10) + `BestEndless` (cpp:1245). **No persistent unlocks, currency carryover, upgrades, or profile.**

**The problem:** you built the *scoreboard* and the *summary* but nothing that makes run N+1 different from run N. The summary is a dead end instead of a progression driver.

**Proposed (pick a lane — don't build all):**
1. **Codex-as-progression** (lightest) — the fusion/bestiary Codex from Themes 1–2 *is* the meta-progression. "Discover all ~34 apex fusions" is a long-horizon goal with no new systems. The summary already reports FUSIONS per run — feed it straight into Codex unlocks.
2. **Card unlock ladder** (medium) — today all 13 cards are keyed from the first second, which is the onboarding cliff. Start new players with the base set and unlock the second set + counters through the campaign (Theme 5). Reveals the roster at the pace players can absorb.
3. **Mastery carryover** (light, high satisfaction) — persist lifetime totals (fusions made, biggest apex fielded, archetypes countered) alongside the existing scores. The summary fields exist; they just need to accumulate.

---

## Two concrete quick wins the director surfaced

- **The freeze-meter system is fully specced but wired to only 3 units** (`bFreezeMeter`: Hoarfang, Permafrost, Rimestorm; spec at PrismData.h:77-84). Finishing it — or deliberately cutting it — is a small, self-contained task that removes a half-built system from the codebase.
- **Colossus is a magic-stat one-off** (HP 24000, SmashDamage 99999, `Points=0/Weight=0/FirstWave=9999` so it never rolls normally — injected only by milestone checks). Fine as a boss, but worth a second designed boss so the only two "boss moments" (final wave, BossRush) aren't the same entity.

---

## Recommended sequencing

Order that compounds:

1. **Theme 1 (fusion preview + Codex)** — makes the game you built visible. Do this regardless.
2. **Theme 2 (threat telegraph + counter clarity)** — makes strategy legible; small code, big "aha."
3. **Theme 5 (campaign spine)** — turns the 6 authored puzzles into real onboarding.
4. **Theme 3 (economy pressure)** — deepens the core loop once players understand it; mostly extends existing combo/mote/early-call systems.
5. **Theme 4 (daily leaderboard + mutator ladder)** — cheap replay multiplier built on the daily that already exists.
6. **Theme 6 (meta-progression)** — largely falls out of 1, 2, and 5.

**The through-line, again:** nearly every item is "take a system already in the code — fusion, counters, combo, the daily, the end-of-run summary — and let the player see it, want it, and reach it." That's where the vast improvement is, and it's cheaper than it looks because the hard part is already written.
