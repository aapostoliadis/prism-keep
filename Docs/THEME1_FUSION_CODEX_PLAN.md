# Theme 1 — Fusion Codex: Implementation Plan

**Status:** proposal for approval. No game code changed yet.
**Goal:** make the ~53-recipe fusion tree *discoverable* — something the player uncovers through play — instead of a flat list shown in full from the first second.

---

## 0. The core reframe (read this first)

Most of the machinery Theme 1 needs **already exists**. The work is not "build a Codex"; it is "put a discovery gate in front of UI that currently shows everything." Confirmed in the current code:

| Already there | Where | What it does today |
|---|---|---|
| Recipe book overlay (`bBook`) | `PrismHUD.cpp:1367` `DrawBook`, toggled `PrismDirector.cpp:1513` `ToggleBook`, key Tab/B `PrismPlayerController.cpp:110` | Renders **every** recipe openly: A-chip + name, "placed" badge for ordered recipes, arrow, result chip. No locking. |
| Text fusion preview | `PrismDirector.cpp:1671` `UpdateHoverHint` → draw at `PrismHUD.cpp:1338` | When a held card hovers a placed unit, shows "Fuse into *X*" in green, "No fusion" in red — **the result name is already revealed on hover.** |
| Floating held-card ghost | `PrismHUD.cpp:1348` | A small portrait of the held card follows the cursor. The ghost-rendering pattern already exists to copy. |
| Card almanac tip | `PrismHUD.cpp:1543` `DrawCardTip` | On hovering a card in the tray, lists **all** of that card's fusion partners. This is a second full leak of the tree. |
| Fusion-success hook | `PrismDirector.cpp:1576-1595` (`TryPlace` fuse branch) | Already computes the recipe, calls `PlaceUnit(Result)`, `Fusions++`, and fires heavy FX. The natural place to stamp a recipe "discovered." |
| Stable recipe key | `PrismData.cpp:629` `Recipes()` is `static const TArray<FRecipe>` | The array index never shifts at runtime → use it as the discovery id. |
| Persistence pattern | `PrismDirector.cpp:1189-1277` (`ScoresFile`/`LoadScores`/`SaveScores`), load call at `:168` | CSV in `ProjectSavedDir()` via `FFileHelper`. Mirror it for discovery. |

So three of the four Theme-1 deliverables are *edits to existing functions*, not new systems. Only the discovery store itself is new, and it is ~40 lines modeled on `LoadScores`/`SaveScores`.

**The one design decision that makes or breaks this:** there are **two** places the tree leaks today — `DrawBook` (the book) and `DrawCardTip` (the per-card almanac). Gating one without the other is pointless. Both must respect discovery, or neither is worth doing.

---

## 1. What "discovered" means (data model)

Add a discovery set keyed by recipe index.

```cpp
// PrismDirector.h — new state
TArray<bool> Discovered;     // sized to PrismData::Recipes().Num(), index-aligned
int32 NewlyDiscovered = -1;  // recipe index flashed this frame for the reveal flourish; -1 = none
float DiscoverFlash = 0.f;   // countdown for the book "new!" pulse
```

Helpers on the director:
```cpp
bool  IsDiscovered(int32 RecipeIdx) const;
bool  Discover(int32 RecipeIdx);     // returns true if this is the first time (new)
int32 RecipeIndexFor(EUnit Placed, EUnit Card) const;  // mirrors FuseResult's match, returns index not result
```

`RecipeIndexFor` is `FuseResult` (`PrismData.cpp:647`) with the body returning `i` instead of `R.Result`. Add it next to `FuseResult` in `PrismData.cpp` so the ordered/unordered match logic lives in one place and can't drift.

**Open question for the user — discovery trigger.** Two reasonable rules; pick one:
- **(A) Discover on fuse** — a recipe unlocks only when you actually perform it. Purest; rewards experimentation; the Codex fills slowly.
- **(B) Discover on fuse OR on both ingredients seen** — softer; a recipe reveals once you've placed both of its input units even without fusing. Fills faster, fewer "I never knew that existed" dead ends.

Default taken if unanswered: **(A) discover on fuse** — it is the one that makes the preview (section 3) and shimmer (section 4) do real work, and it is the smaller change. Everything below assumes (A); (B) only adds one more call site in `PlaceUnit`.

---

## 2. Persistence (new, ~40 lines, mirrors LoadScores/SaveScores)

```cpp
// PrismDirector.cpp
static FString DiscoveredFile() { return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Discovered.csv")); }

void APrismDirector::LoadDiscovered()
{
    Discovered.Init(false, PrismData::Recipes().Num());
    TArray<FString> Lines;
    if (!FFileHelper::LoadFileToStringArray(Lines, *DiscoveredFile())) return;
    for (const FString& L : Lines)
    {
        const FString T = L.TrimStartAndEnd();
        if (!T.IsNumeric()) continue;
        const int32 Idx = FCString::Atoi(*T);
        if (Discovered.IsValidIndex(Idx)) Discovered[Idx] = true;
    }
}

void APrismDirector::SaveDiscovered() const
{
    FString Out;
    for (int32 i = 0; i < Discovered.Num(); ++i) if (Discovered[i]) Out += FString::Printf(TEXT("%d\n"), i);
    FFileHelper::SaveStringToFile(Out, *DiscoveredFile());
}
```

Call `LoadDiscovered()` right after `LoadScores()` at `PrismDirector.cpp:168`. Save inside `Discover()` on a genuinely-new unlock (cheap — fires at most ~53 times ever).

**Robustness note the plan commits to:** keying by array index means reordering `BuildRecipes()` (`PrismData.cpp:314`) would silently remap saved unlocks. Two cheap guards, pick per taste:
- Write a header line with `Recipes().Num()`; if it mismatches on load, discard the file (fail safe to "nothing discovered" — annoying but not wrong).
- Or key by the recipe's `Result` EUnit name string instead of index — immune to reordering, slightly more code. **Recommended**, since recipe order in that file is author-facing and may well change.

I'll default to **key-by-Result-name** in the final code unless you prefer index.

---

## 3. In-run fusion preview — ghost of the result (edit, not new)

Today `UpdateHoverHint` (`PrismDirector.cpp:1671`) already resolves the result and the HUD draws "Fuse into *X*" (`PrismHUD.cpp:1338`). Two upgrades:

1. **Visual ghost instead of just text.** Where the held-card ghost is drawn (`PrismHUD.cpp:1348`), when the hovered cell is a valid fuse target, draw a second translucent portrait of **the result unit** snapped to the cell (reuse `D->Portrait(...)` / the `DrawTexture` path already there, or the colored `RRect` fallback). The player sees what they're about to make, on the board, before committing.
   - Store the previewed result on the director in `UpdateHoverHint` (`HoverResult` EUnit + `HoverCellRow/Col`) so the HUD doesn't recompute.
2. **Keep the text hint** but make it the result's name under the ghost. No change to the green/red logic.

This is active discovery: the player is hovering *this specific pair right now*, so revealing its result is the reward for experimenting, not a spoiler. Discovery rule (A) then stamps it the moment they drop.

No new files. ~30 lines in `PrismHUD.cpp` + ~4 fields on the director.

---

## 4. "Fusion available" shimmer nudge (new, small)

Goal: when the player is *holding a card* that could fuse with *some unit already on the board* into an **undiscovered** recipe, nudge them.

- **Where:** the card-tray draw. When `SelectedCard >= 0`, scan placed units once per frame: if any `RecipeIndexFor(placedType, heldCard)` exists and is **not** discovered, set a flag.
- **The nudge:** a soft shimmer/pulse on the valid target cells (reuse the hovered-tile pulse at `PrismHUD.cpp:1317`, drawn at lower alpha on every eligible cell), plus a faint sparkle on the held-card ghost. Discovered recipes get **no** shimmer — once you know it, the game stops nagging.
- **Cost guard:** board is 6×9 = 54 cells; a once-per-frame scan while a card is held is trivial. Gate it behind `SelectedCard >= 0` so it costs nothing when not placing.

Default intensity: subtle (the game already has a lot of particle life). I'll ship it at low alpha and we tune from a screenshot — per your "show it rendered, don't loop on one property at a time" rule, I'll present the shimmer at 2-3 intensities side by side once it's drawable.

---

## 5. The Codex screen — gate the existing book (edit)

`DrawBook` (`PrismHUD.cpp:1367`) stays structurally the same; each row checks discovery:

- **Discovered recipe:** draw exactly as today (chips, names, arrow, result).
- **Undiscovered recipe:** draw the row as a **silhouette** — input chips rendered as dim gray discs (no color, no name, e.g. "? + ?"), result chip as a dark locked gem. Keep the row height so the list shape hints at how much is left to find.
- **Header gains a counter:** "Fusion Codex — 14 / 53 discovered" using `TxtGlow` already at `:1376`.
- **Reveal flourish:** if `DiscoverFlash > 0` and a row matches `NewlyDiscovered`, pulse it gold for the countdown (drives the "I just found something" feel straight from the fuse).

Two display questions for you:
- **Silhouette granularity:** fully hidden ("? + ? → ?"), or show *inputs* but hide the *result* (you can see Spitter + Frost combine into *something*)? The latter is a gentler teach. Default: **hide inputs and result both** for undiscovered (maximum "ooh what's that"), switchable with one bool.
- **Sort:** keep author order, or float discovered to the top? Default: **keep author order** so positions are stable and the player builds a spatial memory of the grid.

Also gate the **almanac card tip** (`DrawCardTip`, `PrismHUD.cpp:1553-1556`): the `Fuses` list must filter to discovered recipes only, else the tree leaks there. Undiscovered partners show as a locked count ("+3 undiscovered fusions") instead of names.

---

## 6. The discovery moment (edit the fuse branch)

In `TryPlace`'s fuse branch (`PrismDirector.cpp:1576-1595`), right after the successful `PlaceUnit(Result); Fusions++;`:

```cpp
const int32 RIdx = RecipeIndexFor(Cell.Type, CardType);
if (RIdx >= 0 && Discover(RIdx))   // first time ever
{
    NewlyDiscovered = RIdx;
    DiscoverFlash = 2.0f;
    Say(FString::Printf(TEXT("Discovered: %s!"), *PrismData::Unit(Result).Name));  // vs the current "Fused: %s!"
    // optional: a distinct chime via Sfx(...) so a new recipe sounds different from a repeat fuse
}
```

The existing FX (ring, sparks, beam, screen flash) already sell the moment; this just distinguishes **new** from **repeat** and feeds the Codex counter. Decrement `DiscoverFlash` in `Simulate` (`PrismDirector.cpp:1696`) alongside the other timers.

---

## 7. Files touched (summary)

| File | Change | Size |
|---|---|---|
| `PrismData.h` / `PrismData.cpp` | add `RecipeIndexFor` next to `FuseResult` | ~12 lines |
| `PrismDirector.h` | 4 fields + 5 method decls | ~10 lines |
| `PrismDirector.cpp` | `Load/SaveDiscovered`, `Discover`, load call at `:168`, fuse-branch hook, `HoverResult` in `UpdateHoverHint`, flash timer in `Simulate` | ~70 lines |
| `PrismHUD.cpp` | result ghost in hover draw, shimmer on eligible cells, gate `DrawBook`, gate `DrawCardTip`, Codex counter + new-row pulse | ~110 lines |
| **New runtime file** | `Saved/Discovered.csv` (written at runtime, not in source) | — |

No new source files. No new UE assets. No changes to recipe data, balance, or any `orig` number.

---

## 8. Verification plan (per your "prove it works" rule)

1. **Fresh profile:** delete `Saved/Discovered.csv`, launch → Codex shows "0 / 53", all rows silhouetted, `DrawCardTip` shows no partner names. Screenshot.
2. **Discover one:** perform a known fuse (e.g. the first base-pair recipe) → "Discovered: *X*!" toast, that row unlocks and pulses, counter reads "1 / 53". Screenshot the before/after.
3. **Persistence:** quit, relaunch → the one recipe stays unlocked, counter still "1 / 53".
4. **Shimmer:** hold a card that fuses with a placed unit into an *undiscovered* recipe → eligible cells shimmer; after discovering it, the shimmer stops for that pair. Screenshot both states.
5. **Preview:** hover held card over a fusable unit → result ghost appears on the cell; "No fusion" cells show no ghost. Screenshot.
6. **Robustness:** if key-by-name chosen, reorder two entries in `BuildRecipes()`, confirm saved unlocks survive. If key-by-index, confirm the header-mismatch guard discards cleanly.
7. **Automated/`--end-shot` paths** (`bAutomated`): confirm discovery writes are skipped or harmless under automation so screenshot tooling isn't polluted.

Compare a before/after run on an undiscovered-heavy save so the gating is visibly doing something.

---

## 9. Sequencing (suggested build order)

1. Data model + persistence (§1, §2) — invisible, testable via the CSV.
2. Fuse-branch discovery hook + toast (§6) — now unlocks accumulate.
3. Gate `DrawBook` + counter + silhouettes (§5) — the Codex becomes real.
4. Gate `DrawCardTip` (§5 tail) — close the second leak.
5. Result-ghost preview (§3).
6. Shimmer nudge (§4) — last, because it's the most tuning-heavy and benefits from the rest being in place.

Steps 1-4 are the minimum that delivers "the fusion tree is discoverable." 5-6 are the feel/juice layer.

---

## Decisions I need from you

1. **Discovery trigger:** (A) on fuse only [default], or (B) also on seeing both ingredients?
2. **Discovery key:** by `Result` name [default, reorder-safe] or by array index?
3. **Silhouette granularity:** hide inputs + result [default], or show inputs / hide result?
4. **Scope confirm:** build all of §1-§6, or stop at the §9 step-4 minimum for a first cut?

I'll default to the bracketed choices if you'd rather I just proceed.
