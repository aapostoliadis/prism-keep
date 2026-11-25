# Prism Keep — Roadmap

Candidate improvements and new features, grounded in the actual roster and systems
as of **1.3.0** (see [CHANGELOG.md](CHANGELOG.md)). Last refreshed 2026-11-11.

Everything here builds on what already exists — nothing requires scrapping current
systems. All content is original: only rules and numbers, no third-party assets.

**Effort tags:** **S** = hours · **M** = a day or two · **L** = bigger bet.

## What's already in place (not re-proposed)
- 4 modes: Standard Run, Endless Murk, Boss Rush, **Puzzle** (hand-authored boards)
- Two-tier **fusion** system (~25 fused units on top of the base cards)
- **Glow** economy with a combo bonus (ComboWindow 1.5s, +5 glow from the 3rd chained kill)
- 11 original enemies + 3 new movement archetypes (Vaulter / Drifter / Burrower)
- 4 difficulty tiers (Easy / Normal / Veteran / Merciless)
- Local high scores (HighScores.csv), score = `Reached*100 + Kills*10 + Fusions*25 + (Won?2000:0)`
- Speed gears, graphics presets, help/guide pages, polished title screen
- Save files for difficulty / speed / graphics / scores

## Shipped since this roadmap was first drafted (1.1.0 → 1.3.0)
- **Puzzle mode** (was proposal #3, the top pick) — hand-authored boards with fixed
  loadouts and goals, reusing the board plumbing. Shipped in 1.2.0.
- **4 difficulty tiers** — Easy / Normal / Veteran / Merciless. Shipped in 1.2.0.
- **Title-screen polish** — redesigned layout, no overlap. Shipped in 1.3.0.
- **In progress now (1.4.0):** visible combo meter with tiers + enriched run-summary
  screen (was proposal #5, first half). Being built this pass.

---

## 1. Close the loop on the archetypes already shipped — ~~**S–M**~~ **shipped**
The movement archetypes change how a lane is threatened, but the answers to them are
only partly there. Make each a clean puzzle:
- ~~**Explicit grounding / anti-air counters** — a tether/net unit that drops a Drifter
  to the ground; a "tremor stake" that forces a Burrower to surface early.~~ — shipped in
  **1.18.0**: **Tethervine** (Cost 100) grounds a Drifter the moment it drifts over the
  vine's tile — the flier is latched to the floor (`bGrounded`), loses its over-ground
  pass and can be shot by anything; **Tremor Stake** (Cost 75) forces a Burrower to
  surface right at the stake instead of near the keep. Both are bodies, not shooters —
  the counter *is* the placement. All four flight call-sites now route through one
  `IsFlying()` helper, and a per-tile counter-scan sets the latch before the overhead gate.
- ~~**Teaching waves** — one scripted intro wave per archetype so players meet a Vaulter
  alone before it's mixed in.~~ — shipped in **1.18.0** as three Puzzle boards, each
  placed before its mixed-archetype board: **First Vault** (Vaulter solo), **Tethered**
  (Drifter + Tethervine), **Tremor Line** (Burrower + Tremor Stake).

## 2. New enemy archetypes that attack *new* dimensions — **M**
Keep extending "not just tankier":
- ~~**Siphon** — drains glow motes near it. First enemy that attacks the *economy*,
  not the keep.~~ — shipped in **1.14.0** (260 HP / drains 12 glow/s in 0.6s pulses from
  wave 5; clamped at 0, stops at the targetable line). Data-driven off one new
  `DrainDps` field + a per-enemy pulse timer; no bespoke subsystem.
- ~~**Chanter / Healer** — heals adjacent enemies; forces focus-fire and target priority.~~ —
  shipped in **1.16.0** (300 HP / Speed 0.2; mends allies within 2.2 tiles at 55 HP/s in 0.7s
  pulses from wave 6; capped at each ally's full HP, never itself). Data-driven off two new fields
  (`HealDps` + `HealRadius`) reusing the existing enemy tick; no bespoke subsystem.
- ~~**Splitter** — on death splits into two fast weaklings; punishes dumping one big bomb.~~ —
  shipped in **1.15.0** (700 HP / Speed 0.26; on death bursts into two Imps — 270 HP / Speed 0.4
  each — from wave 5). Data-driven off two new fields (`SplitCount` + `SplitInto`) reusing the
  existing spawn path; children spawn via a safe-point queue and carry no split, so it cannot recurse.
- ~~**Surge** — periodically whips itself into a brief self-frenzy (faster move + bite)
  with a molten-flare tell; attacks the player's *timing*, rewarding bursting it in the
  lull.~~ — shipped in **1.12.0** (4s interval / 1.2s window / 2.1× spike).
- ~~**Warden** — projects a frontal shield that eats straight bolts until flanked;
  rewards lobs / splash.~~ — shipped in **1.13.0** (240 HP / 650 front shield / rage
  speed 0.42). Reused the existing shield system; the only new axis is directionality,
  added as a one-flag `bFlankable` + two-line pierce gate on back-bolts (`Dir < 0`).

## 3. Scoring & run depth — ~~**S**~~ **shipped**
- ~~**Visible combo meter with tiers**~~ and ~~**run summary screen**~~ — shipped in 1.4.0.
- ~~**Score multiplier tied to the combo tier** — let a sustained combo actually scale
  points, not just glow, so the meter has stakes on the scoreboard.~~ — shipped: the combo
  tier scales bonus points (CHAIN ×2 / SURGE ×3 / BLAZE ×5), folded into the score and
  itemised in the summary breakdown. Confirmed in **1.17.0**.
- ~~**Per-run detail on the summary** — glow efficiency, lanes untouched, best wave,
  already-tracked stats surfaced.~~ — shipped in **1.17.0**: the summary adds **GLOW**
  (motes gathered) and **LANES HELD** (`n/6`) off a one-byte `LanesBreached` mask, both
  surfaced in the existing seven-cell grid. (Best wave is already in the subtitle, so it
  was left out as redundant.)

## 4. Run modifiers + Daily seeded challenge — ~~**S–M**~~ **shipped**
- ~~**Mutators** — small multipliers on existing stats.~~ — shipped in **1.7.0**: a
  title-screen `Mutator:` pill (or **M**) cycles None / Swarm (more, weaker) /
  Juggernaut (fewer, tougher) / Blitz (faster, costlier), each a trio of HP/speed/budget
  multipliers composed with difficulty in a cached `ActiveDiff()`; the pick is remembered
  and named on the run-summary header.
- ~~**Daily** — one seed/day, fixed difficulty + mutator, scored to the existing CSV.~~ —
  shipped in **1.8.0**: a gold **Daily** pill (or **C**) launches a Standard run locked to
  the day's mutator at Normal, the twist derived from `YYYYMMDD` via a Knuth hash (never
  None), identical for every launch that day; `--daily` / `--daily-date` for repro. The
  run records to `HighScores.csv` like any Standard run and leaves saved settings untouched.
  (Not yet distinguished in the CSV as a daily — see note below.)

## 5. Meta-progression — **L** *(the structural bet)*
- **Card unlock track + pre-run loadout** — start with a subset, unlock cards/fusions by
  clearing waves or challenges, then pick which you bring. Gives Standard a progression
  arc and makes the big roster feel earned. Changes onboarding, so it's a deliberate
  design decision rather than a quick add.

## 6. Board & presentation variety — **M**
- **Hazard / boon tiles** — a cracked tile that can't hold a unit; a glowing tile that
  buffs the unit on it; alternate biomes (night / water lane where only lobs cross).
  Puzzle mode is the natural proving ground for these.

---

## Suggested build order
1. **Finish scoring & run depth (#3)** — the combo meter + run summary land in 1.4.0;
   follow with the score multiplier so the meter carries stakes.
2. **Run modifiers + Daily (#4)** — reuse existing systems, multiply replayability fast.
3. **2–3 new archetypes (#2)** and **archetype counters (#1)** — keep the
   movement-archetype theme rolling, now with Puzzle mode to teach them.
4. **Meta-progression (#5)** — when you want a structural change to the loop.
