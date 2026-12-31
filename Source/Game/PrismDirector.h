#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PrismData.h"
#include "PrismPiece.h"
#include "PrismAudio.h"
#include "PrismDirector.generated.h"

class ACameraActor;
class UAudioComponent;
class APlayerController;
class UTextureRenderTarget2D;
class USceneCaptureComponent2D;
class APostProcessVolume;

enum class EPhase : uint8 { Title, Playing, Won, Lost };
// append-only: HighScores.csv stores the int (Standard 0, BossRush 1, Endless 2, Puzzle 3, Survival 4, Trial 5)
enum class EMode : uint8 { Standard, BossRush, Endless, Puzzle, Survival, Trial };
// the title's Modes hub tabs, left to right (Riddles is the puzzle picker's boards)
enum class EModesTab : uint8 { Vigil, Trials, Curios, Riddles, Count };
// board rules (EBoardRule / FRuleTile) live in PrismData.h, because FTrialDef::StartRules uses them
// What setting the glove's carried defender down on a tile does (APrismDirector::ResolveGloveDrop)
enum class EGloveDrop : uint8 { Move, Ultimate, Taken, NoUltimate, NeedGlow, Blocked };

struct FDefender
{
	EUnit Type = EUnit::None;
	float HP = 0.f;
	float FireTimer = 0.f;
	int32 BurstLeft = 0;
	float BurstTimer = 0.f;
	float GlowTimer = 0.f;
	float ArmTimer = 0.f;
	bool bArmed = false;
	float Age = 0.f;
	float ChewLeft = 0.f;      // swallowers: busy chewing
	float SlamTimer = 0.f;
	int32 Level = 1;           // rank: 1..MaxDefenderLevel; raised by dropping this defender's own card on it
	uint8 Mods = 0;            // upgrade items applied (Mod_* bits; item k is bit 1 << k); kept on Move and rank-up, dropped by fusion
	bool bHoned = false;       // Honed fusion: every input was max rank, or one was Honed; kept on Move/rank-up/fusion, cleared on removal
	bool bPolished = false;    // a lustre finish: fused from a recipe at mastery tier 3 (cosmetic only; the HUD draws a sheen)
	float FrozenLeft = 0.f;    // > 0 while a boss Freeze holds this defender (it skips its whole tick)
	int32 FreezeClicks = 0;    // clicks spent cracking the current freeze (1 s each, at most 3)
	float CalcifyLeft = 0.f;   // > 0 while a Stillcrust's bite has calcified this defender (no fire, no glow)
	float CalcifyCd = 0.f;     // > 0 until a Stillcrust may calcify this defender again (CalcifyInterval)
	float PushTimer = 0.f;     // gustbell: seconds until its next toll
	bool bRaftSunk = false;    // a Brinecrawler already sank this defender's raft (it stays in the water, once)
	float DamageDealt = 0.f;   // this run: health it has taken off the Murk (shown by the field inspector; kept on Move and rank-up)
	int32 KillCount = 0;       // this run: Murk it has finished off
	float SigBank = 0.f;       // Lumenarch Sunbank: glow held back from its drops
	int32 SigDrops = 0;        // ... drops banked since the last beam
	float SigTimer = 0.f;      // Stormlattice Lattice Arc: seconds until its next arc
	APrismPiece* Piece = nullptr;
};
enum : uint8 { Mod_Lens = 1, Mod_Rind = 2, Mod_Quick = 4 };

// a fusion's inputs, for the result's starting rank (floor of the average, a tray card counts Lv1) and Honed
struct FHoneIn
{
	int32 Sum = 0, N = 0;
	bool bAllCap = true, bAnyHoned = false;
	void Add(int32 Level, bool bHoned) { Sum += Level; ++N; bAllCap &= Level >= PrismConst::MaxDefenderLevel; bAnyHoned |= bHoned; }
	void Add(const FDefender& D) { Add(D.Level, D.bHoned); }
	void AddCard() { Add(1, false); }
	int32 Rank() const { return N > 0 ? FMath::Clamp(Sum / N, 1, PrismConst::MaxDefenderLevel) : 1; }
	bool Honed() const { return N > 0 && (bAllCap || bAnyHoned); }
};

struct FEnemy
{
	EEnemy Type = EEnemy::Murkling;
	int32 Row = 0;
	float X = 0.f;
	float HP = 0.f;
	float Armor = 0.f;
	float SlowLeft = 0.f;
	float FreezeLeft = 0.f;
	float FreezeMeter = 0.f;    // filled by ice bolts
	float FreezeNeed = 100.f;   // meter needed for the next freeze; grows by 100 each time
	float SmashTimer = 0.f;
	float BiteTimer = 0.f;      // time to the next whole bite
	float SummonTimer = 0.f;
	float HealTimer = 0.f;      // chanter: time to the next heal-aura pulse
	float DrainTimer = 0.f;     // siphon: time to the next glow-leech pulse
	float StealTimer = 6.f;     // siphon on a belt run: time to the next belt-card theft
	TArray<int32> Stolen;       // siphon on a belt run: the cards it carries (returned to the belt when it dies)
	float SurgeTimer = 0.f;     // surge: time to the onset of the next self-frenzy
	float SurgeLeft = 0.f;      // surge: remaining duration of the current frenzy (>0 = frenzied right now)
	float Phase = 0.f;
	float StartX = 0.f;
	bool bBiting = false;
	bool bDead = false;
	int32 ShellPart = -1;       // group holding the armour
	float Shield = 0.f;
	int32 ShieldPart = -1;      // group holding the shield
	bool bRage = false;
	bool bThrew = false;
	uint32 SweptRows = 0;       // bit per lane: already hit by that lane's pylon sweep
	// movement archetypes
	bool bUnder = false;        // burrower: still tunnelling below the board (untargetable, passes defenders)
	bool bVaulting = false;     // vaulter: mid-hop over a defender
	bool bVaulted = false;      // vaulter: has already spent its one vault
	bool bGrounded = false;     // drifter: tethered down by a net - no longer flies, engages ground defenders
	float VaultT = 0.f;         // vault hop progress 0..1
	float VaultFromX = 0.f;     // tile x the hop began at
	float VaultToX = 0.f;       // tile x the hop lands at
	int32 BossId = -1;          // PrismData::Bosses() index when this body is a rule-changing boss, or -1
	int32 BossStage = 0;        // boss phases already begun (Phase is the animation phase)
	float CastLeft = 0.f;       // > 0 while a boss holds still to cast a board rule
	float SpeedMult = 1.f;      // per-enemy pace (bosses)
	float MaxHP = 0.f;          // full HP at spawn (difficulty-scaled; a boss's own table HP)
	float MaxArmor = 0.f;       // full armour at spawn (difficulty-scaled), the armour bar's width
	float MaxShield = 0.f;      // full front shield at spawn (difficulty-scaled), the shield bar's width
	int32 Uid = 0;              // stable id of a boss body (FRuleTile::Owner); Enemies is compacted, so indices move
	// ---- Phase 4 foes
	int32 FoeId = 0;            // stable id of every body (NextFoeId); Enemies is compacted, so indices move
	int32 ParentId = 0;         // FoeId of the Broodmire that summoned this body (its brood cap counts these)
	int32 Hoard = 0;            // Gleamhoarder: motes swallowed
	int32 HoardValue = 0;       // Gleamhoarder: their glow, dropped back (x1.5) when it falls
	bool bEscaping = false;     // Gleamhoarder: turned round and fleeing off the right edge
	bool bRevealed = false;     // Veilshade: its veil is broken (piercing hit or close to a defender)
	bool bShifted = false;      // Skein: has spent its one lane shift
	float ShiftT = -1.f;        // Skein: shift progress 0..1 (-1 = not shifting)
	int32 ShiftFrom = 0;
	int32 ShiftTo = 0;
	float CalcifyTimer = 0.f;   // Stillcrust: time to its next calcifying bite
	bool bSinking = false;      // Ebbrise: fallen and sinking, rises again unless a piercing hit lands
	float SinkLeft = 0.f;
	bool bRevived = false;      // Ebbrise: has already risen once
	bool bReviveCancelled = false;
	// ---- content batch
	float LobTimer = 0.f;       // Slingwretch: time to its next clot (runs while it holds at its stop line)
	bool bDropped = false;      // Kitewing: its rider is gone (dropped, or lost when a Tethervine grounded it)
	float ChewLeft = 0.f;       // Rootgnaw: > 0 while chewing its first defender; the tile seals when it runs out
	int32 ChewRow = -1, ChewCol = -1;
	bool bChewed = false;       // Rootgnaw: has spent its one chew
	bool bSankRaft = false;     // Brinecrawler: has spent its one raft-sinking
	// ---- content breadth
	float VentHasteLeft = 0.f;  // Slagmite: > 0 while a vent flare it soaked up still drives it on
	float BraidTimer = -1.f;    // Braidwalker: time to its next weave (-1 = not started; set on its first walking tick)
	int32 BraidHome = -1;       // Braidwalker: the lane it entered on; it weaves between this lane and BraidAlt
	int32 BraidAlt = -1;        // Braidwalker: the partner lane (BraidHome + 1, or - 1 on the last lane)
	int32 Weaves = 0;           // Braidwalker: weaves finished (the self-test reads it)
	bool bOutward = false;      // Keepside Delver: walking away from the Keep, toward the spawn side
	bool bDazed = false;        // Keepside Delver: a counter forced it up early - it walks toward the Keep like any foe
	bool bFerried = false;      // Ferrier: has spent its one carry (or found nothing it could lift)
	float RelicX = -1.f;        // Reliquary crossing test: X at its last check (-1 = not checked yet; a thrown or sent body starts at its sender's X)
	// ---- content breadth: the weave-breaking family (each acts once, after a telegraphed channel on one tile)
	float UnweaveLeft = 0.f;    // Unweaver: > 0 while it picks at the fused defender on (WeaveRow, WeaveCol)
	float LeechLeft = 0.f;      // Facetleech: > 0 while it is latched on the defender on (WeaveRow, WeaveCol)
	float ShuntLeft = 0.f;      // Shuntcaller: > 0 while it calls the defender on (WeaveRow, WeaveCol) over to lane ShuntToRow
	int32 WeaveRow = -1, WeaveCol = -1;   // the tile its channel is on (-1 = none)
	EUnit WeaveType = EUnit::None;        // the defender that stood there when the channel began (a different one breaks it)
	int32 ShuntToRow = -1;      // Shuntcaller: the neighbouring lane it swaps with
	float WeaveFxT = 0.f;       // time to the next telegraph pulse of the channel
	bool bWeaveSpent = false;   // has spent its one act (an unweave, a copied tier, a swap)
	int32 LeechTier = 0;        // Facetleech: the tier it took on (0 = none, or it bit a base card)
	APrismPiece* Piece = nullptr;
};

// a free card dealt onto the Shardstream belt
struct FBeltCard
{
	int32 Card = 0;
	float Age = 0.f;
};

// a stolen belt card in flight: a purple mote from its tray slot to the Siphon that took it (HUD only)
struct FBeltTheft
{
	int32 Slot = 0;
	FVector To = FVector::ZeroVector;
	float Age = 0.f;
};

// a fired ward pylon: a crystal that runs down its lane
struct FSweep
{
	int32 Row = 0;
	float X = 0.f;
	bool bDead = false;
	APrismPiece* Piece = nullptr;
};

struct FBolt
{
	int32 Row = 0;
	float X = 0.f;
	float Damage = 0.f;
	float Dir = 1.f;            // +1 forward, -1 backward
	float Slow = 0.f;
	bool bFreezeMeter = false;
	float SplashR = 0.f;
	float SplashD = 0.f;
	int32 ChainCount = 0;       // chain lightning: jumps left when this straight bolt lands
	float ChainRange = 0.f;
	float ChainFalloff = 0.f;
	bool bLobbed = false;
	float T = 0.f;
	float Dur = 1.f;
	float StartX = 0.f;
	float TargetX = 0.f;
	float StartY = -1.f;        // lobbed: lane Y it was fired from (< 0: its own lane)
	float Z0 = 70.f, Z1 = 30.f, Arc = 190.f;   // lobbed: start / end height and arc height (uu)
	int32 Bounces = 0;          // hops left after a hit
	int32 SplashHops = 0;       // Honed splash lobber: hops left after a splash burst (plain splash shells never hop)
	bool bBurst = false;        // bursts into small shells on its hit
	const FUnitDef* Def = nullptr;   // the defender that fired it (for the small shells' look)
	const APrismPiece* Skip = nullptr;   // bouncing: the enemy it just hit, which it does not hit again (also a piercing bolt's last hit)
	int32 Pierce = 0;           // Honed shooter: foes a straight bolt still passes through after a hit
	int32 SrcRow = -1, SrcCol = -1;      // the cell that fired it: its hits credit that defender's run counters
	const APrismPiece* SrcPiece = nullptr;   // ... only while the same defender still stands there
	uint8 Bent = 0;             // refractor effects already applied (1 split, 2 ardent, 4 chill): each lands once per bolt, and a split copy never splits again
	bool bDead = false;
	APrismPiece* Piece = nullptr;
};

struct FMote
{
	FVector Pos = FVector::ZeroVector;
	FVector Vel = FVector::ZeroVector;   // uu/s while hopping out of a glowbud
	float RestZ = 40.f;
	float Age = 0.f;            // seconds alive (bob phase)
	int32 Value = 25;
	bool bFalling = false;      // dropping from the sky
	bool bHopping = false;      // arcing out of a glowbud
	bool bGliding = false;      // auto glow: flying to the glow counter
	bool bDead = false;
	APrismPiece* Piece = nullptr;
};

struct FFx
{
	APrismPiece* Piece = nullptr;
	float Life = 0.f;
	float MaxLife = 0.3f;
	FVector Scale0 = FVector::OneVector;
	float Grow = 1.f;
	FVector Vel = FVector::ZeroVector;   // sparks fly and fall
	float Gravity = 0.f;
	bool bFade = false;                  // ghost parts fade out
	class UPointLightComponent* Light = nullptr;   // a real light that dies down with the effect
	float LightPeak = 0.f;
};

// floating text that rises from the board ("+25", "Combo x4!")
struct FPop
{
	FVector At = FVector::ZeroVector;
	FString Text;
	FLinearColor Color = FLinearColor::White;
	float Life = 0.f;
	float MaxLife = 1.f;
	float Scale = 1.f;
};

struct FPendingSpawn
{
	EEnemy Type = EEnemy::Murkling;
	int32 Row = 0;
	float Delay = 0.f;
};

// One foe the next-wave chip previews: what may come, and its lane when the wave rules fix it
struct FWavePeek
{
	EEnemy Type = EEnemy::Murkling;
	int32 Row = -1;            // >= 0: the wave always sends it down this lane (-1 = rolled)
	bool bSure = false;        // the wave always brings it (a Flagbearer, a placed extra, the Colossus)
	bool bNew = false;         // never met yet (not in the bestiary, not seen this run)
};

// The "what you got" card a first-time fusion opens beside its cell: the new defender
// and how it compares with the one it replaced
struct FFusionReveal
{
	EUnit Result = EUnit::None;
	EUnit Prev = EUnit::None;  // the defender that stood in the cell before the fusion
	int32 Row = -1, Col = -1;
	bool bNewWay = false;      // a new recipe for a result already known
	float Left = 0.f;          // real seconds the card stays up (0 = closed)
};

// A death-split child, queued during KillEnemy and spawned at a safe point after the
// enemy loop (SpawnEnemy grows the Enemies array, which would invalidate references
// held while iterating it).
struct FSplitSpawn
{
	EEnemy Type = EEnemy::Imp;
	int32 Row = 0;
	float X = 0.f;
};

UCLASS()
class APrismDirector : public AActor
{
	GENERATED_BODY()

public:
	APrismDirector();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

	// ---- input (called by the player controller, also by the self-test) ----
	void HandleHover(const FVector2D& Screen);
	void HandleClick(const FVector2D& Screen);
	void HandleCancel();
	void HandleKeyCard(int32 Index);
	void HandleBeltKey(int32 Slot);   // number keys on a belt run: pick up (or put back) that belt slot
	void HandleShovelKey();
	void HandleGloveKey();
	void GloveReturn();   // if the glove is carrying a defender, set it back down on the tile it came from
	void TrashHeld();     // delete the defender the glove is carrying (dropped onto the trash can)
	void TogglePause();
	void ToggleBook();
	void HandleRestart();
	void HandleMenu();
	// R / M (and the pause menu's Restart / Quit): while a run is in progress they open a Yes / No prompt
	// first; outside a run (title, end screen) they act at once, as before
	void RequestRestart();
	void RequestMenu();
	void ConfirmRun(bool bYes);   // answer the open prompt: Yes restarts or quits, No goes back to where it was
	// the pause menu: Resume, Restart, Codex, Options (the graphics picker), Quit to title
	static constexpr int32 PauseItems = 5;
	void PauseMove(int32 Dir);        // Up / Down
	void PauseActivate(int32 Index);  // Enter or a click
	FBox2D PausePanelRect() const;
	FBox2D PauseItemRect(int32 Index) const;
	FBox2D ConfirmPanelRect() const;
	FBox2D ConfirmButtonRect(int32 Index) const;   // 0 Yes, 1 No
	void StartMode(EMode M, int32 Level = -1);   // Level >= 0 runs that campaign level (Standard rules, its board and waves)
	void ToggleFast();           // F: next speed gear, Shift+F: previous
	void StepSpeed(int32 Dir);
	void ToggleSlowMo();         // T: 0.2x slow motion on/off
	float GameSpeed() const;     // current time scale
	void ToggleMusic();
	void ToggleSfx();
	void ToggleAutoCollect();
	void ToggleHelp();           // H / F1: the illustrated how-to-play guide
	void HelpTurn(int32 Dir);    // previous / next help page
	void CallNextWave();         // Space: send the next wave (or the next giant) right now
	float NextWaveIn() const;    // game seconds until the next wave arrives, or -1 when none is coming
	bool CanCallNextWave() const; // the current wave is worn down

	// ---- high scores (own design; kept in Saved/HighScores.csv) ----
	struct FScore { int32 Points = 0; EMode Mode = EMode::Standard; int32 Reached = 0; int32 Kills = 0; int32 Seconds = 0; bool bWon = false; FString Date; bool bDaily = false; };
	static constexpr int32 MaxScores = 10;
	TArray<FScore> Scores;       // best first: runs on the classic field (the Daily included)
	TArray<FScore> FrontierScores;   // best first: runs on the wide Frontier field, kept apart in Saved/FrontierScores.csv
	int32 LastRank = -1;         // row of the run that just ended, -1 if it did not make the table
	bool bLastRankFrontier = false;  // LastRank is a row of FrontierScores, not Scores
	bool bScoresFrontier = false;    // the high-score panel shows the Frontier table
	FBox2D ScoresTabRect(int32 Tab) const;   // the high-score panel's table tabs: 0 Classic, 1 Frontier
	int32 LastPoints = 0;        // points of the run that just ended
	bool bScores = false;        // high-score table open (title screen)
	int32 RunPoints() const;
	// the run's score split into its named parts (progress / defeated / fusions / combo / win),
	// each with its point value, for the end-of-run summary breakdown. RunPoints() sums exactly
	// these, so the headline total and the breakdown beneath it can never drift apart.
	TArray<TPair<FString, int32>> ScoreParts() const;
	void ToggleScores();
	FBox2D ScoresButtonRect() const;         // "High scores" on the title screen
	FBox2D ScoresPanelRect() const;

	// ---- graphics quality (own design; kept in Saved/Graphics.txt) ----
	// 0 = Low (built-in graphics, under 1 GB video memory), 1 = Medium (about 4 GB), 2 = Ultra (the full look)
	static constexpr int32 GfxLow = 0, GfxMedium = 1, GfxUltra = 2;
	int32 GfxLevel = GfxUltra;
	int32 GfxSuggested = GfxUltra;   // what this PC's graphics card suits
	int64 VideoMb = -1;              // dedicated video memory of this PC, -1 if unknown
	bool bIntegratedGpu = false;
	FString GpuName;
	bool bGraphics = false;          // graphics picker open (title screen)
	static FString GfxName(int32 Level);
	void ToggleGraphics();
	void SetGraphics(int32 Level);   // apply and remember
	FBox2D GraphicsButtonRect() const;          // "Graphics" on the title screen
	FBox2D GeodeButtonRect() const;             // Phase 4: "Geode" pill, left of How to play (key G)
	FBox2D WardrobeButtonRect() const;          // Phase 4: "Wardrobe" pill, right of Graphics (key A)
	FBox2D GraphicsPanelRect() const;
	FBox2D GraphicsOptionRect(int32 Level) const;

	// ---- difficulty (own design; chosen on the title screen, scales HP, pace and wave size) ----
	bool bDifficulty = false;        // difficulty picker open (title screen)
	void ToggleDifficulty();
	void SetDifficulty(EDifficulty D);
	FBox2D DifficultyButtonRect() const;        // "Difficulty" on the title screen
	FBox2D DifficultyPanelRect() const;
	FBox2D DifficultyOptionRect(EDifficulty D) const;

	// ---- run mutator (own design; an optional twist cycled on the title screen) ----
	void CycleMutator();                        // None -> Swarm -> Juggernaut -> Blitz -> None
	FBox2D MutatorButtonRect() const;           // "Mutator: X" cycle pill on the title screen

	// ---- field width (own design; Classic single-screen board or the wide scrolling Frontier) ----
	void CycleField();                          // Classic <-> Frontier; sets FieldCols and rebuilds the board
	FBox2D FieldButtonRect() const;             // "Field: X" cycle pill on the title screen
	bool bFrontier = false;                     // true -> runs start on the wide scrolling Frontier field

	// ---- daily seeded challenge (own design; one fixed twist per calendar day) ----
	int32 DailySeedToday() const;               // stable integer derived from today's Y/M/D (or the test override)
	EMutator DailyMutator() const;              // the day's mutator, hashed from the seed (always a twist, never None)
	FString DailyDateLabel() const;             // short "Mon D" label for today's challenge
	void StartDaily(int32 ForceSeed = 0);       // launch a Standard run forced to the day's mutator (saves nothing); ForceSeed > 0 replays that day (a restart)
	FBox2D DailyButtonRect() const;             // "Daily ..." launcher pill on the title screen
	bool bDailyRun = false;                     // this run is today's daily: force the seeded mutator, ignore saved choice
	FString RunScoreDate() const;               // "YYYY-MM-DD" for a score row: a Daily's own start day, else today
	int32 DailyDateOverride = 0;                // "--daily-date YYYYMMDD": pin the seed date so screenshots are reproducible
	// batch C: the Daily draws its board, a 6-card loadout and one spotlight foe from the seed too
	struct FDailyPlan { EBoard Board = EBoard::Day; TArray<int32> Loadout; EEnemy Foe = EEnemy::Count; };
	FDailyPlan DailyPlanFor(int32 Seed) const;  // pure: the same seed always gives the same plan
	FString DailyPillLabel() const;             // the title pill: "Daily Dec 29: Greyveil"
	FString DailyPlanLine() const;              // its hover line: the twist, the guest foe, the live streak and the best score
	TArray<int32> DailyLoadout;                 // this Daily's card indices (CardAllowed reads it)
	EEnemy DailyFoe = EEnemy::Count;            // this Daily's spotlight foe, added to every wave pool
	// the Daily streak (daily.* in Saved/Meta.txt) and its payout: the first win each day pays 8 + min(streak, 7)
	int32 DailyLast = 0, DailyStreak = 0, DailyPeak = 0, DailyBest = 0, DailyBestDate = 0;
	int32 LastDailyAward = 0;                   // Facets the Daily win that just ended paid (0: none or already won today)
	TArray<FString> LastKeepNew;                // names of the Keepsakes the run that just ended earned (shown on the end screen)
	int32 LastKeepPaid = 0;                     // and the Facets they paid
	int32 DailyEnded(bool bWon, int32 Points);  // fold a finished Daily into the streak and best; returns the Facets paid

	// ---- puzzle mode (own design; hand-authored boards picked from the title screen) ----
	bool bPuzzle = false;            // puzzle picker open (title screen)
	int32 PuzzleIndex = 0;           // which puzzle is running / last selected
	int32 PuzzleScriptCount = 0;     // size of the running puzzle's script, for the progress bar
	int32 PuzzleScroll = 0;          // first visible row of the P-key picker (it holds more riddles than fit)
	static constexpr int32 PuzzleRowsVisible = 3;
	int32 PuzzleMaxScroll() const;
	void ScrollPuzzles(int32 Steps); // clamped to [0, PuzzleMaxScroll()]
	int32 PendingPuzzleStart = -1;   // "--puzzle N" CLI: board to auto-start on BeginPlay (-1 none)
	bool bPendingDailyStart = false; // "--daily" CLI: drop straight into today's daily run on BeginPlay
	void TogglePuzzle();
	void StartPuzzle(int32 Index);   // like StartMode, but loads a FPuzzleDef board
	// ---- the Modes hub (title): Vigil / Trials / Curios / Riddles tabs in the CampaignPanelRect geometry ----
	bool bModes = false;             // Modes hub open (title screen)
	EModesTab ModesTab = EModesTab::Vigil;
	int32 ModesScroll = 0;           // first visible tile row of the active tab
	void ToggleModes();
	void CycleModesTab(int32 Dir);   // +1 / -1, wraps; resets the scroll
	void ScrollModes(int32 Steps);   // clamped to [0, ModesMaxScroll()]
	void StartVigil();               // "Begin the Vigil" (hub pill, or Y on the title)
	bool ActivateModesTile(int32 Slot);   // starts the trial / curio / riddle in that visible slot
	void ModesItems(TArray<int32>& Out) const;   // the active tab's entries: Trials() or Puzzles() indices
	int32 ModesCols() const;
	int32 ModesRowsVisible() const;
	int32 ModesMaxScroll() const;
	FBox2D ModesButtonRect() const;              // "Modes" launcher pill on the title
	FBox2D ModesPanelRect() const;
	FBox2D ModesTabRect(int32 Tab) const;
	FBox2D ModesTileRect(int32 Slot) const;      // visible slot, row-major, in the active tab's grid
	FBox2D ModesVigilStartRect() const;
	FBox2D ModesScrollTrackRect() const;         // the styled scroll track, beside the grid (only when it scrolls)
	// ---- title layout: 3 main buttons, pill rows of 4 below, a best-run badge stack on the right ----
	FBox2D TitleButtonRect(int32 Index) const;   // the title's Standard / Boss Rush / Endless (MenuButtonRect stays for the end screen)
	float TitleRowY(int32 Row) const;            // centre Y of pill row 0..2
	FBox2D TitlePillRect(int32 Row, int32 Col) const;
	FBox2D TitleShopRect() const;                // "Facet Shop" pill on the title
	FBox2D TitleBadgeRect(int32 Slot) const;     // best-run badge 0..1, beside main button Slot
	FBox2D PuzzlePanelRect() const;
	FBox2D PuzzleOptionRect(int32 Index) const;
	bool CardAllowed(int32 Index) const;        // false for cards outside the active puzzle's / level's loadout
	bool LockCandidate(int32 Index) const;     // a card a boss Lock may target: allowed now, or on a belt run, on the belt
	bool CardAwaitsCampaign(int32 Index) const;   // a quick-play card greyed only because the campaign has not handed it out yet

	// ---- campaign (own design; worlds of levels, each with a board rule, cards unlocked as you clear them) ----
	EBoard CurBoard = EBoard::Day;   // the running field's rule
	int32 BoardOverride = -1;        // "--board name": force a board on plain Standard runs (testing / screenshots)
	int32 CampaignLevel = -1;        // index into Levels() of the running level, -1 when not a campaign run
	int32 CampaignCleared = 0;       // levels cleared so far (level i is open when i <= CampaignCleared)
	bool bCampaign = false;          // level map open (title screen)
	int32 CampaignPick = -1;         // -1 shows the map; otherwise the level whose card picker is open
	TArray<int32> CampaignLoadout;   // CardUnits() indices chosen for the picked / running level
	int32 PendingLevelStart = -1;    // "--level N" CLI: auto-start that level on BeginPlay
	int32 PendingPickerShot = -1;    // "--level-picker N" CLI: open that level's card picker on BeginPlay
	void ToggleCampaign();
	void OpenLevelPicker(int32 Level);
	void ToggleLoadoutCard(int32 CardIdx);
	void StartLevel(int32 Level);
	void CompleteLevel();                        // a won level: open the next one, announce its card unlock
	void AutoLoadout(int32 Level);               // fill the loadout with unlocked cards up to the level's slots
	bool CardUnlocked(int32 CardIdx) const;
	bool LevelOpen(int32 Level) const { return Level >= 0 && Level <= CampaignCleared; }
	bool IsWater(int32 Row) const { return CurBoard == EBoard::Water && (Row == PrismConst::WaterRowA || Row == PrismConst::WaterRowB); }
	// a pool lane, or a cell a boss has flooded (only the CanStandOn raft rule and the water tint read it)
	bool IsFlooded(int32 Row, int32 Col) const { return IsWater(Row) || HasRule(EBoardRule::Flood, Row, Col); }

	// ---- board rules, trials, the Vigil and Shardstream (Phase 3, own design) ----
	TArray<FRuleTile> BoardRules;    // live rule tiles; a handful at most
	TArray<int32> LockedCards;       // card indices a boss has locked
	int32 TrialIndex = -1;           // PrismData::Trials() index of the trial being played (kept across a restart)
	// is rule R in force on (Row, Col)? Col -1 asks about any cell in the row; telegraphing tiles don't count yet
	bool HasRule(EBoardRule R, int32 Row, int32 Col = -1) const;
	bool AnyRuleLive(EBoardRule R) const;   // any tile of rule R in force anywhere (telegraphs don't count)
	int32 FogEdgeCol() const;              // first hidden column: FieldCols (no fog), the Fog board's edge, or a Shroud's nearer edge
	const FTrialDef* CurTrial() const;   // the trial being played, or nullptr outside Trial mode
	bool AnyTitleOverlay() const;        // any of the CloseTitleOverlays panels open
	void ClearBoardRules();              // drop every rule tile and card lock
	void LiftBossRules(int32 OwnerId);     // drop the tiles one boss laid
	void TickRules(float Dt);            // run telegraphs down, apply tiles as they land, expire timed ones
	void TickSky(float Dt);              // the sky's mote timer (no motes on Night boards or under an Eclipse)
	void ApplyRule(FRuleTile& T);        // a telegraph just ran out: the rule takes hold
	void UndoRuleTile(const FRuleTile& T);   // undo whatever ApplyRule did (thaw, unlock)
	FEnemy* SpawnBoss(int32 BossIdx, int32 Row);   // a Bosses() body at the spawn edge; nullptr on a bad index
	void BeginBossPhase(FEnemy& E);      // the boss crossed its next HP threshold: wind up and lay telegraphed tiles
	bool IsLit(float X, int32 Row) const;    // true unless Darken holds the row and no light reaches (X, Row)
	void RebuildLights();                // gather the light circles Darken leaves open (at most MaxDarkLights)
	static constexpr int32 MaxDarkLights = 12;
	struct FLight { float X = 0.f; float Row = 0.f; float Radius = 1.f; };
	TArray<FLight> Lights;               // this frame's light circles (empty while no Darken is in force)
	struct FTempLight { int32 Row = 0; float X = 0.f; float Radius = 3.5f; float TimeLeft = 8.f; };
	TArray<FTempLight> TempLights;       // a fired Flare keeps its patch lit for a while
	struct FRift { int32 Row = 0; int32 Col = 0; float TimeLeft = 0.f; };
	TArray<FRift> Rifts;                 // a Riftmortar's crack: no burrower stays underground on these tiles
	struct FEmber { int32 Row = 0; int32 Col = 0; float TimeLeft = 0.f; float Tick = 0.f; };
	TArray<FEmber> EmberTiles;               // a Cinderfall's Emberbed: burning impact tiles
	int32 NextBossUid = 1;
	int32 NextFoeId = 1;                 // FEnemy::FoeId source (every spawned body)
	// ---- Phase 4 foe rules as pure helpers (the self-test drives them with plain inputs)
	// Skein: the neighbour lane to shift into - fewer defenders wins, a tie goes to the lower lane, a blocked
	// lane (-1) is never chosen; -1 when no neighbour is open.
	static int32 SkeinPickLane(const TArray<int32>& DefendersPerRow, int32 Row);
	// Murkbloat: the tiles its death blast reaches - the (2R+1)^2 block around (Row, floor X), clipped to the board
	static void MurkbloatBlastTiles(int32 Row, float X, int32 Radius, int32 Rows, int32 Cols, TArray<FIntPoint>& Out);
	// Ebbrise: whether a fall sinks and rises again (once, and not after a piercing hit cancelled it)
	static bool EbbriseShouldRevive(float ReviveFrac, bool bRevived, bool bCancelled);
	// ---- content batch foe rules as pure helpers (the self-test drives them with plain inputs too)
	// Slingwretch: the rearmost (lowest) column among the occupied ones, -1 when the lane is empty
	static int32 SlingwretchTarget(const TArray<int32>& OccupiedCols);
	// Kitewing: whether its rider drops this tick (it must still be flying and carrying, and have reached DropAtX)
	static bool KitewingShouldDrop(float X, float DropAtX, bool bDropped, bool bFlying);
	// Reliquary on column Col: a body that moved from FromX to X this frame met the tile's front half [Col, Col + 0.5]
	// (a crossing, so a hop or a throw over the tile counts as reaching it)
	static bool ReliquaryCrossed(float FromX, float X, float Col) { return FMath::Min(FromX, X) <= Col + 0.5f && FMath::Max(FromX, X) >= Col; }
	// Brinecrawler: the HP a sunk raft costs its defender (0 when a Tethervine on or beside it holds the raft up)
	static float BrinecrawlerSinkDamage(float MaxHP, float Frac, bool bTetherBeside);
	// water lanes (Tidewater rows and boss-flooded rows) the wave picker may send a water-only foe into
	void WaterLanes(TArray<int32>& Out) const;
	// a rolled row moved onto a water lane without a new random draw (Row itself when it is already water; -1 when none)
	static int32 WaterLaneFor(int32 Row, const TArray<int32>& Lanes);
	static constexpr int32 RootgnawSealOwner = -2;   // FRuleTile::Owner of a tile a Rootgnaw sealed (never a boss index, never a mode rule)
	static constexpr int32 CausewaySealOwner = -3;   // FRuleTile::Owner of a Driftspan broken column (permanent, laid by StartMode)
	// ---- Emberwaste vents and Driftspan broken columns (content breadth, own design)
	struct FVent { int32 Row = 0; int32 Col = 0; float Cycle = 0.f; };
	TArray<FVent> Vents;                 // Emberwaste: tiles that flare on a timer (Cycle counts down to the next flare)
	TArray<int32> BrokenCols;            // Driftspan: causeway columns that hold no defender but let foes walk across
	static constexpr float VentPeriod = 10.f;    // seconds between two flares of one vent
	static constexpr float VentWarn = 2.f;       // the last seconds of a cycle: the vent glows and spits sparks
	static constexpr float VentDefenderFrac = 0.35f;   // a flare takes this share of a standing defender's full HP
	static constexpr float VentFoeDamage = 120.f;      // a flare's hit on a foe crossing the vent
	static constexpr float VentHasteSec = 3.f;         // Slagmite: how long a soaked-up flare drives it on
	static constexpr float VentHasteMult = 1.6f;       // ... and how much faster it walks meanwhile
	void TickVents(float Dt);            // run vent cycles down; a flare scorches the tile (Slagmites soak it up)
	void FlareVent(const FVent& V);      // one flare on V's tile
	bool VentWarning(const FVent& V) const { return V.Cycle <= VentWarn; }
	bool IsBrokenCol(int32 Col) const { return BrokenCols.Contains(Col); }
	// the board's hazards for a run: vents (Emberwaste) and broken columns (Driftspan), from the level or the board default
	void SetupHazards();
	// ---- content breadth: campaign level objectives (own design)
	static constexpr int32 ReliquarySealOwner = -4;   // FRuleTile::Owner of a level's Reliquary tile (permanent, laid by SetupHazards)
	FString GoalLossReason;              // a run lost to its level objective (not a breach): the debrief headline; "" otherwise
	const FLevelDef* GoalLevel() const;  // the running campaign level when it has an objective beyond the waves, else nullptr
	int32 DefenderCount() const;         // defenders standing on the field now
	FString GoalProgress() const;        // the in-run objective chip: "Fusion quota 1/3", "Defender cap 9/14", ...
	void FailGoal(const FString& Why, int32 Row, EEnemy Foe);   // lose the run to the objective
	// Gloamer: Out[Row*Cols+Col] = true where some gloamer (Row, X) dims the tile (|dRow| <= 1, |col centre - X| <= R)
	static void GloamerDimMask(const TArray<FVector2D>& Gloamers, int32 Rows, int32 Cols, float Radius, TArray<bool>& Out);
	TArray<bool> DimMask;                // this frame's Gloamer mask (Rows*FieldCols), rebuilt in TickDefenders
	TArray<FVector4> BloatBlasts;        // Murkbloat death blasts (Row, X, Damage, Radius) applied at the frame's safe point
	void ApplyBloatBlasts();
	bool EnemyHasArtCase(EEnemy T);   // PrismArt.cpp: BuildEnemyPiece takes a hand-built case for the foe (not the default)
	static const FName EnemyArtDefaultTag;   // the tag BuildEnemyPiece's default branch leaves on the piece
	float InterruptLeft = 0.f;           // "Interrupted!" flash on the HUD
	FString BossShout;                   // the current cast's shout (HUD banner while a cast is winding up)
	float BossShoutLeft = 0.f;
	int32 PendingBoss = -1;              // "--boss=<name>": Bosses() index to spawn once a run starts
	int32 BossShotStage = -1;            // "--boss-shot=<name>": staged boss-phase screenshot (-1 off)
	static int32 FindBoss(const FString& Name);   // Bosses() index by case-insensitive name (spaces optional), or -1
	static constexpr int32 WavesPerWatch = 5;
	int32 SurvWatch = 0;             // the Vigil: watches completed this run
	int32 SurvWaveInWatch = 0;       // the Vigil: wave within the current watch
	bool bRespite = false;           // the Vigil: between-watch pause is open
	float RespiteTimer = 0.f;
	bool bRespiteCount = false;      // the Vigil: "Hold the line" was pressed; RespiteTimer counts down to the next watch
	TArray<int32> SurvLoadout;       // the Vigil: the six cards carried into the watch (CardUnits() indices, sorted)
	TArray<int32> SurvRespiteBase;   // the loadout as the Respite opened (swaps are counted against it)
	bool bMendUsed = false;          // a pylon was mended in this Respite
	bool bVigilPaid = false;         // this run's watches were already paid in Facets
	float SurvBannerLeft = 0.f;      // "Watch N" banner time left
	uint32 BossKillMask = 0;         // Bosses() indices slain this run (bit per boss)
	static constexpr int32 SurvSlots = 6;
	static constexpr int32 SurvMaxSwaps = 2;
	static constexpr int32 MendCost = 150;
	void TickSurvival(float Dt);     // the Vigil's wave driver: five waves a watch, then the Respite once the field is clear
	void SpawnSurvWave(int32 Watch, int32 K);   // wave K (1..5) of watch Watch (1-based) from the ramp table, on SurvRng
	void BeginRespite();             // watch held: freeze the field, pay the bonus, open the re-pick
	void TickRespite(float Dt);
	void HoldTheLine();              // leave the Respite after a short count
	void EndRespite();               // the next watch starts
	void ToggleSurvCard(int32 Index);   // pick or drop a card in the Respite (two swaps a Respite; free before Watch 1)
	int32 SurvSwaps() const;         // cards in the loadout that were not there when the Respite opened
	bool CanMend() const;
	bool MendPylon();                // re-arm one spent pylon for MendCost Glow, once a Respite
	static int32 VigilFacetsFor(int32 Paid, int32 Watches);   // Facets for watches (Paid, Watches]: 2 + i each
	void CompleteVigil();            // the Vigil ended (fell or left): pay the new watches once and save the record
	TArray<FBeltCard> Belt;          // Shardstream tray
	int32 SelectedBelt = -1;
	float BeltTimer = 0.f;
	int32 BeltSinceP = 0;            // deals since the pity card last came
	bool bBelt = false;              // this run deals cards from a belt instead of the glow tray
	int32 BeltId = -1;
	TArray<FBeltTheft> BeltThefts;   // Siphon thefts in flight (drawn by the HUD)
	// the unit the cursor is holding: a belt card when one is picked up, else the tray card (or -1)
	int32 HeldUnit() const { return SelectedBelt >= 0 && Belt.IsValidIndex(SelectedBelt) ? Belt[SelectedBelt].Card : SelectedCard; }
	// tray tiles before the trash: the belt's slots on a belt run, else the card list
	int32 TrayCount() const;
	const FBeltDef* CurBelt() const;
	void StartBelt(int32 Id, int32 Seed);   // arm the Shardstream for this run (Seed = level or trial index)
	void DealBeltCard();                    // one weighted deal from BeltRng (pity included)
	void DiscardBelt();                     // the trash: drop the held belt card
	TSet<FString> TrialsDone;        // saved in Meta.txt (trials=)
	// ---- Trials and Curios (Phase 3, own design) ----
	int32 PendingTrialStart = -1;    // "--trial=<id>" / "--curio=<id>": Trials() index to start on BeginPlay
	void StartTrial(int32 Index);    // like StartPuzzle, but loads a FTrialDef board (Challenge or Curio)
	void CompleteTrial(bool bWon);   // the trial just ended: a first clear pays its Facets and is saved
	bool TrialOpen(int32 Index) const;   // Prismfall waits for six other clears; every other trial is open
	static int32 FindTrial(const FString& Id, ETrialKind Kind);   // Trials() index by Id ("t."/"c." prefix optional), or -1
	static void KilnGoals(TArray<EUnit>& OutGoal, TArray<int32>& OutNeed);   // the Kilnwork order (same every run)
	TArray<EUnit> KilnGoal;          // Kilnwork: fusions the kiln wants
	TArray<int32> KilnNeed;          // how many of each
	TArray<int32> KilnHave;          // how many have been fired so far
	float TrialTimer = 0.f;          // Kilnwork: seconds left before the kiln goes cold
	float ShiftTimer = 0.f;          // Shiftlight: seconds until the rows turn (telegraphed for the last ShiftTelegraph)
	float ShiftLerp = 0.f;           // Shiftlight: > 0 while the pieces glide to their new rows
	int32 ShiftCount = 0;            // Shiftlight: turns so far this run
	static constexpr float ShiftEvery = 25.f;
	static constexpr float ShiftTelegraph = 5.f;
	static constexpr float WispRadius = 2.2f;   // Wispwalk: the drifting wisp's light (no other light uses this radius)
	bool bTrialBossOut = false;      // BossDown: the trial's boss has walked on
	bool bTrialFirstClear = false;   // the run that just ended was this trial's first clear
	FString TrialEndReason;          // a lost trial's cause, for the end screen
	int32 MirrorCount = 0;           // Mirrorglass: mirrored drops this run
	int32 WeaveDrops = 0;            // Weavechain: card drops spent so far (the trial's Par is the budget)
	bool WeaveRefuses() const;       // Weavechain: the drop budget is spent, so the next drop is refused
	bool WeaveTargetUp() const;      // Weavechain: the asked-for ultimate stands on the grid
	bool WeaveGloveCanFinish() const; // Weavechain: both halves of the ultimate stand on the field (a glove fuse costs no drop)
	// Pylon Relay: a spark of light carried lane by lane, out to the far edge and back, hopping one lane each leg
	int32 RelayRow = 0;              // lane the spark is in
	float RelayX = 0.f;              // its column position (world X / Tile)
	int32 RelayDir = 1;              // +1 outward, -1 homeward
	float RelayHP = 0.f;             // a foe beside it drains this; 0 loses the curio
	int32 RelayLegs = 0;             // lanes crossed so far (Rows legs wins)
	bool bRelayStalled = false;      // a foe stands on it this tick
	static constexpr float RelaySpeed = 0.5f;     // tiles per second
	static constexpr float RelayMaxHP = 400.f;
	void StartRelay();               // the spark sets out from the keep side of lane 0
	void TickRelay(float Dt);        // walk, stall under a foe, hop at an edge; ends the curio on a win or a loss
	int32 RelayLegsNeeded() const;   // Pylon Relay: one leg per open lane (the HUD reads it)
	bool bModeTest = false;          // "--mode-test FILE": play every trial and curio unattended, write a JSON report
	int32 SurvBest = 0;              // saved in Meta.txt (surv.best=)
	int32 SurvPaid = 0;              // saved in Meta.txt (surv.paid=)
	void LoadCampaign();
	void SaveCampaign() const;
	FBox2D CampaignButtonRect() const;          // "Campaign" on the title screen
	FBox2D CampaignPanelRect() const;
	FBox2D LevelRect(int32 Level) const;        // a level tile on the map (only levels on MapPage have one; others are empty)
	int32 MapPage = 0;                          // campaign map page: 0 the five classic boards, 1 Emberwaste and Driftspan
	static int32 MapPageOf(int32 Level) { return Level >= PrismData::ClassicLevels ? 1 : 0; }
	FBox2D MapTabRect(int32 Page) const;        // the page tabs along the map's foot
	FBox2D PickCardRect(int32 CardIdx) const;   // a card toggle in the picker
	FBox2D PickStartRect() const;
	FBox2D PickBackRect() const;
	// a Shardstream (belt) level deals its cards, so it skips the card picker: the picker shows "Foes ahead" instead
	bool LevelIsBelt(int32 Level) const;
	// the foes a level's waves can roll (standard pool gated by FirstWave <= Waves, then its NewFoes, the
	// Flagbearer when a flag wave comes, the final extra and the boss body), in that order; bNew marks NewFoes
	TArray<EEnemy> LevelFoes(int32 Level, TArray<bool>* bNew = nullptr) const;

	// ---- Facets (own design; a second currency won by clearing campaign levels, kept in Saved/Meta.txt) ----
	int32 Facets = 0;                // unspent Facets
	int32 ItemRanks[3] = { 0, 0, 0 }; // shop ranks of Prism Lens, Quartz Rind, Quickglass (0..3)
	int32 LastFacetAward = 0;        // Facets won by the run that just ended (end screen line)
	bool bShop = false;              // Facet Shop open (title screen)
	bool bShopFromCampaign = false;  // the shop was opened from the Campaign map: closing it goes back there
	bool bGeode = false;             // Phase 4: the Geode panel open (title screen)
	// ---- Phase 4: the Geode (kept in Saved/Meta.txt as geode.*)
	FGeode Geode;
	int32 GeodeSel = 0;              // the selected socket (keys 1-6 / click)
	int64 GeodeNowOverride = 0;      // --geode-now=<unix seconds>: the clock the Geode reads instead of real time
	bool bNoBoon = false;            // set around StartMode by runs that never take the start-glow boon (Daily)
	int64 GeodeNow() const;          // --geode-now, else FDateTime::UtcNow() in unix seconds
	void GeodeTick();                // advance the Geode to GeodeNow() (once per LoadMeta and per panel open)
	void GeodeTemper();              // a won run: every occupied socket grows TemperMin minutes (no real time)
	void GeodeGrant(int32 Hue, const FString& SrcId);   // a nodule from a source (each id once); the caller saves
	FString GeodeMsg;                // the panel's last action line ("Ember Crown harvested: +16 Facets")
	void ToggleGeode();
	void GeodeSelect(int32 Socket);
	bool GeodeHarvestSel();          // harvest the selected Crown: Facets, hue skin on first harvest, the boon; saves
	bool GeodeSwapSel();             // X: swap the selected socket with the queue head; saves
	int32 TakeGeodeBoon();           // start glow for this run (Standard / Endless / Campaign / Vigil), consumed and saved
	FBox2D GeodeSocketRect(int32 Socket) const;
	FBox2D GeodeHarvestRect() const;  // the harvest pill in the bottom strip
	bool HandleGeodeClick(const FVector2D& Screen);   // false if the click closed the panel
	bool bWardrobe = false;          // Phase 4: the Wardrobe (skins) panel open (title screen)
	// ---- Phase 4: skins (spec E; skin.owned / skin.sel.<EUnit> in Saved/Meta.txt). Cosmetic only: FUnitDef is never written
	TArray<FString> SkinsOwned;      // Facet-bought skin ids (Feat and Geode skins are derived from the save, never stored)
	TMap<EUnit, FString> SkinSel;    // the selected skin per unit; absent = the default look
	FFeatInputs FeatInputs() const;  // the save-derived counts the feats and Keepsakes read
	// ---- batch C: the Keepsakes ledger (keep= in Saved/Meta.txt) and lifetime records (Saved/Records.txt)
	TArray<FString> Keeps;           // Keepsake ids earned
	FRecords Records;                // lifetime totals, folded in once per finished run
	int32 RunKillsBy[(int32)EEnemy::Count] = {};   // this run's foes cleared by kind
	int32 RunFuseTier[4] = {};       // this run's fusions by result tier
	int32 RunGlowGained = 0;         // glow gathered from motes this run
	FKeepRun KeepRunNow() const;     // this run as the Keepsake rules read it
	void FoldRunRecords(const FKeepRun& K);   // add this run's tallies to Records
	int32 CheckKeepsakes(const FKeepRun& K, TArray<FString>* OutNew = nullptr);   // earn and pay newly met Keepsakes; returns the Facets
	void Toast(const FString& Text, const FLinearColor& Color);   // a key-moment banner that parks the live line
	void LoadRecords();
	void SaveRecords() const;
	bool IsSkinOwned(const FSkinDef& S) const;   // the E2 rule (--p4-reveal: all)
	const FSkinDef* ActiveSkin(EUnit U) const;   // the selected skin of U, or nullptr for the default look
	void SkinColors(EUnit U, FLinearColor& C, FLinearColor& Ac) const;   // the def colours unless a skin is selected
	FLinearColor CardColor(EUnit U) const;       // HUD colour sites: the selected skin's colour, else the def's
	FLinearColor CardAccent(EUnit U) const;
	bool EquipSkin(EUnit U, const FString& Id);  // "" = default; owned skins only; saves and queues the portrait rebuild
	// ---- the Wardrobe panel
	int32 WardrobeRow = 0;           // index into PrismData::SkinUnits()
	int32 WardrobePending = -1;      // swatch waiting for the confirming second press of a purchase (-1 none)
	double WardrobePendingAt = 0.0;  // real time of the first press (a confirm must come within 2 s)
	FString WardrobeMsg;             // the panel's last action line
	void ToggleWardrobe();
	void WardrobeMove(int32 Delta);
	void WardrobePick(int32 Swatch); // 0 default, 1-2 the unit's skins: equip if owned, else buy (double press) or explain
	EUnit WardrobeUnit() const;
	const FSkinDef* WardrobeSwatchSkin(int32 Swatch) const;   // nullptr for the default swatch (or a missing one)
	bool WardrobePendingLive() const;
	FBox2D WardrobeRowRect(int32 Row) const;
	FBox2D WardrobeSwatchRect(int32 Swatch) const;
	FBox2D WardrobePortraitRect() const;
	bool HandleWardrobeClick(const FVector2D& Screen);   // false if the click closed the panel
	// ---- Phase 4 meta (kept in Saved/Meta.txt with the Facets)
	TMap<int32, uint8> LevelMarks;   // level index -> difficulty bits cleared (bit d = EDifficulty d; lower bits set too)
	TMap<int32, uint8> LevelCrests;  // level index -> Facet crests earned (bit i = PrismData::LevelCrests(level)[i])
	TMap<int32, int32> LevelFails;   // level index -> losses since its last win
	uint32 P4Bought = 0;             // P4 mask bits bought outright
	bool bP4Reveal = false;          // --p4-reveal: every gated recipe open for this run (a dev flag; never saved)
	uint32 ComputeP4Mask() const;    // RecipeGate bits of cleared levels | P4Bought, or 0xFF under --p4-reveal
	int32 BlackglassMarks() const;   // levels with the Blackglass (Merciless) mark
	static int32 MarkBonus(uint8 OldBits, uint8 NewBits);   // FacetsOnce for new first marks: +2 Shatterpoint, +4 Blackglass
	void ToggleShop();
	bool BuyItem(int32 Item);        // spend Facets on the next rank; false (and an error blip) if maxed or short
	// Phase 4 shop rows 4-6 (keys 4 / 5 / 6): buy a recipe gate outright
	// (Row 0 = gate 6 for 60, Row 1 = gate 7 for 90, Row 2 = gate 8 - the counter fusions - for 120)
	static constexpr int32 GateItems = 3;
	static int32 GateItemCost(int32 Row) { return Row == 0 ? 60 : (Row == 1 ? 90 : 120); }
	static uint8 GateItemGate(int32 Row) { return uint8(6 + Row); }
	bool GateItemOwned(int32 Row) const { return (P4Bought & (1u << (GateItemGate(Row) - 1))) != 0; }
	bool BuyRecipeGate(int32 Row);   // false (and an error blip) if owned or short
	void LoadMeta();
	void SaveMeta() const;
	// safe saves (PrismSave in PrismDirector.cpp): true once a progress file and its .bak could not be read, or the
	// save is from a newer build; nothing is written for the rest of the session. SaveNotice is the HUD's one line.
	static bool SavesBlocked();
	static const FString& SaveNotice();
	FBox2D ShopButtonRect() const;              // "Facet Shop (K)" in the Campaign panel header
	FBox2D ShopPanelRect() const;
	FBox2D ShopBuyRect(int32 Item) const;       // a row's buy button (0..2 items, 3..5 the recipe gates)
	// close every title overlay except *Keep (nullptr closes them all)
	void CloseTitleOverlays(bool* Keep);

	// ---- upgrade items: each run starts with ItemCharges[k] = ItemRanks[k] (none in Puzzle); one of each per defender ----
	int32 ItemCharges[3] = { 0, 0, 0 };
	int32 ArmedItem = -1;            // item armed by Z / X / U or its button; the next click on a defender applies it
	void HandleItemKey(int32 Item);
	bool ItemShown(int32 Item) const { return Item >= 0 && Item < 3 && ItemRanks[Item] > 0 && Mode != EMode::Puzzle && !(CurTrial() && CurTrial()->bNoItems); }
	FBox2D ItemRect(int32 Item) const;          // left-column item button under the glow counter
	FString ItemRefusal(int32 Item, const FDefender& Df) const;   // why item k cannot go on Df, or empty if it can
	float MaxHP(const FDefender& Df) const;     // base HP x rank x Rind
	// health-bar fill (0..1) against the foe's own spawn-time max, so difficulty, mode and boss scaling read true
	static float EnemyHPFrac(const FEnemy& E)     { return E.MaxHP > 0.f ? FMath::Clamp(E.HP / E.MaxHP, 0.f, 1.f) : 0.f; }
	static float EnemyArmorFrac(const FEnemy& E)  { return E.MaxArmor > 0.f ? FMath::Clamp(E.Armor / E.MaxArmor, 0.f, 1.f) : 0.f; }
	static float EnemyShieldFrac(const FEnemy& E) { return E.MaxShield > 0.f ? FMath::Clamp(E.Shield / E.MaxShield, 0.f, 1.f) : 0.f; }
	float DmgMult(const FDefender& Df) const;   // rank x Lens
	float IntervalMult(const FDefender& Df) const;   // Quickglass shortens fire, slam and glow timers
	float CadenceAt(int32 Row, int32 Col) const;      // a Chordstone beside this tile: its aura multiplier, else 1
	float IntervalMult(const FDefender& Df, int32 Row, int32 Col) const;   // Quickglass or a Chordstone, the stronger (they do not stack)
	bool IsPushable(const FEnemy& E) const;           // a Gustbell toll may shove this foe back (no bosses, wide bodies or mid-trick foes)

	// ---- where the game lives on this PC (title screen line; O opens it) ----
	static FString GameFolder();   // full Windows path of the folder holding Game.exe
	void OpenGameFolder() const;
	static FString SetupFile();    // full path of Installer\Prism Keep Setup.exe next to the build, or empty
	void ShowSetupFile() const;

	// ---- help guide ----
	static constexpr int32 HelpPages = 5;
	bool bHelp = false;
	int32 HelpPage = 0;
	int32 ForcedTip = -1;   // "--card-tip N": show card N's tip in a run, for screenshots
	FBox2D HelpPanelRect() const;
	FBox2D HelpArrowRect(int32 Dir) const;   // -1 previous, +1 next
	FBox2D HelpButtonRect() const;           // "How to play" on the title screen
	int32 HoverCard() const;                 // card under the mouse, or -1 (card tips)
	FBox2D HelpReplayRect() const;           // "Replay the First Light guide" on the last help page (title screen)

	// ---- the First Light guide: a step-gated walkthrough of level 1 on a fresh profile ----
	static constexpr int32 CoachSteps = 5;
	static constexpr float CoachHoldMax = 90.f;   // a step left alone this long lets the waves go anyway
	static constexpr float CoachPylonTime = 9.f;  // the ward pylon panel stays this long (or until that pylon fires)
	int32 CoachStep = -1;        // -1 off; 0 Glowbud, 1 mote, 2 Spitter in the lane, 3 Twin Spitter, 4 ward pylon
	float CoachAge = 0.f;        // seconds on the current step (paused with the sim)
	int32 CoachRow = -1;         // the lane the first foe walks
	int32 CoachMotes0 = 0;       // MotesCollected when the mote step began
	bool bCoachPylon = false;    // step 4: shown once the first foe crosses mid-field
	bool bTutorialDone = false;  // finished or skipped (Meta.txt "tutorial.done=1")
	bool bCoachReplay = false;   // the next First Light start runs the guide even on a played profile
	bool FreshProfile() const { return CampaignCleared == 0 && !bTutorialDone; }
	bool TitleGuideHint() const { return FreshProfile() && !bTestRun; }   // the title's pulse + "press Enter" line (never in test or screenshot runs)
	bool CoachWanted(int32 Level) const;
	void StartCoach();
	void TickCoach(float Dt);
	void CoachAdvance();
	void SkipCoach();            // K or the skip pill: end the guide and remember it
	void FinishCoach(bool bSkipped);
	bool CoachHoldsWaves() const { return CoachStep >= 0 && CoachStep < 4 && CoachAge < CoachHoldMax; }
	bool CoachHoldsCallouts() const { return CoachStep >= 0 && (CoachStep < 4 || bCoachPylon); }
	FString CoachText(int32 Step) const;
	FBox2D CoachPanelRect() const;
	FBox2D CoachSkipRect() const;
	void ReplayTutorial();       // from the help guide on the title: First Light with the guide on
	void TitleEnter();           // Enter on the title: a fresh profile goes straight into the guided First Light

	// ---- Fusion Codex: three tabs grouped by the Tier of each recipe's result (1 Fusions, 2 Apex, 3 Ultimate) ----
	static constexpr int32 BookTabs = 3;
	static constexpr int32 BookRowsPerCol = 19;   // two index columns of 19 rows fit the largest tab
	static TArray<int32> BookRows(int32 Tab);     // recipe indices on a Codex tab, in table order
	static int32 BookTabOf(int32 RecipeIdx);      // which tab a recipe sits on
	FBox2D BookPanelRect() const;                 // the 900 x 560 book; a click outside closes it
	FBox2D BookTabRect(int32 Tab) const;          // shared by drawing and hit-testing
	FBox2D BookRowRect(int32 Slot) const;         // a row slot on the current tab (column-major, 2 x BookRowsPerCol)
	int32 BookFeatured() const;                   // BookSel, else NewlyDiscovered on this tab, else the tab's first row
	bool HandleBookClick(const FVector2D& Screen);   // tab switch / row select / close outside; false if it closed the book
	void BookTurn(int32 Dir);                     // Left/Right: change tab
	void BookStep(int32 Dir);                     // Up/Down: move the selection within the tab
	static constexpr int32 BookPageRows = 2 * BookRowsPerCol;   // rows on one Codex page
	static int32 BookPages(int32 Tab);            // pages on a tab (at least 1)
	void BookPageTurn(int32 Dir);                 // , / . or the arrow pills: change page within the tab
	FBox2D BookPageArrowRect(int32 Dir) const;    // -1 previous page, +1 next page (footer pills)
	FBox2D BookModeRect(int32 Pill) const;        // 0 Recipes, 1 Murk, 2 Keepsakes (the header pills)
	void BookToggleMurk();                        // '/' or the pills: cycle the recipes, the Murk bestiary and the Keepsakes
	void BookSetMode(int32 NewMode);              // 0 recipes, 1 Murk bestiary, 2 Keepsakes ledger
	int32 BookMode() const { return bBookKeeps ? 2 : (bBookMurk ? 1 : 0); }
	int32 KeepSel = -1;                           // the Keepsake picked in the ledger (-1 = the first)
	int32 KeepFeatured() const;
	int32 MurkSel = -1;                           // the Murk entry picked (-1 = the first seen)
	int32 MurkFeatured() const;
	bool MurkIsSeen(int32 E) const { return E >= 0 && E < 64 && (MurkSeen & (1ull << E)) != 0; }
	uint64 MurkSeen = 0;                          // bit per EEnemy the player has met (kept in Saved/Meta.txt)
	void NoteMurkSeen(EEnemy Type);               // first sight of a foe: set its bit and save (never on test runs)
	// ---- first-sighting callout: a "New Murk" side card per foe never met before, one at a time ----
	uint64 RunMurkSeen = 0;                       // bit per EEnemy already met this run (never saved, so it works on test runs too)
	TArray<EEnemy> FoeCallouts;                   // queued cards; [0] is the one showing
	float FoeCalloutLeft = 0.f;                   // seconds the showing card has left
	float FoeCalloutAge = 0.f;                    // seconds the showing card has been up (slide-in)
	static constexpr float FoeCalloutTime = 4.f;
	bool MurkIsNew(int32 E) const { return E >= 0 && E < 64 && !MurkIsSeen(E) && (RunMurkSeen & (1ull << E)) == 0; }
	void NoteFoeSighted(EEnemy Type);             // queues the card on a foe's first sighting in play
	void TickFoeCallouts(float Dt);
	// the card is on screen: queued, timed, in play, no overlay over it and the guide not holding it (the HUD also skips automated runs)
	bool FoeCalloutVisible() const { return Phase == EPhase::Playing && FoeCallouts.Num() > 0 && FoeCalloutLeft > 0.f && !bBook && !bHelp && !bPaused && !CoachHoldsCallouts(); }
	bool OpenFoeCallout();                        // Tab while a card shows: open the bestiary on that foe (true if one was showing)
	// ---- next-wave preview (the countdown chip): up to Max foes, sure ones first, then the newest that can roll ----
	void PeekNextWave(TArray<FWavePeek>& Out, int32 Max = 4) const;

	// ---- options (shown in the footer) ----
	// speed gears and the slow-motion scale (see MECHANICS.md, "Game speed")
	static constexpr int32 NumGears = 8;
	static constexpr int32 NormalGear = 4;
	static constexpr int32 DefaultGear = 5;   // runs start at 1.5x (own design: a quicker pace)
	static constexpr float SlowMoScale = 0.2f;
	static const float Gears[NumGears];
	int32 GearIdx = DefaultGear; // chosen gear
	bool bSlowMo = false;        // when on, time runs at SlowMoScale
	bool bFast = true;           // true when the chosen gear is not 1.0x (lights the HUD chip)
	bool bMusicOn = true;
	bool bSfxOn = true;
	bool bAutoCollect = true;    // glow motes gather themselves (G turns it off)
	// comfort options (own design; the Graphics panel's Comfort tab, kept in Toggles.txt).
	// Test and screenshot runs never load them, so they always run on the defaults.
	int32 OptionsTab = 0;        // the Graphics panel's open tab: 0 Graphics, 1 Comfort
	int32 TextSizeIdx = 0;       // 0 = 100%, 1 = 115%, 2 = 130% HUD text
	int32 ShakeMode = 0;         // 0 = full camera shake, 1 = low, 2 = off
	int32 FlashMode = 0;         // 0 = full screen flashes, 1 = soft, 2 = off (the danger pulse holds steady)
	bool bColourSafe = false;    // good/bad cues use blue/orange plus a shape, not only green/red
	float TextScale() const { return TextSizeIdx == 2 ? 1.3f : (TextSizeIdx == 1 ? 1.15f : 1.f); }
	float ShakeScale() const { return ShakeMode == 2 ? 0.f : (ShakeMode == 1 ? 0.4f : 1.f); }
	float FlashScale() const { return FlashMode == 2 ? 0.f : (FlashMode == 1 ? 0.4f : 1.f); }
	static constexpr int32 ComfortRows = 4;   // text size, screen shake, flashes, colour-safe cues
	static int32 ComfortChoices(int32 Row) { return Row == 3 ? 2 : 3; }
	int32 ComfortValue(int32 Row) const;
	void SetComfort(int32 Row, int32 Opt);   // apply and remember (Toggles.txt)
	void SetOptionsTab(int32 Tab);
	FBox2D OptionsTabRect(int32 Tab) const;  // the Graphics panel's tabs: 0 Graphics, 1 Comfort
	FBox2D ComfortRowRect(int32 Row) const;
	FBox2D ComfortOptionRect(int32 Row, int32 Opt) const;   // one segmented pill of a Comfort row

	// ---- fusion payoff (grows with the result's tier) and the first-time "what you got" card ----
	FFusionReveal Reveal;
	static constexpr float RevealTime = 2.5f;     // real seconds the card stays up
	static constexpr float FusionDipTime = 0.35f; // real seconds an ultimate fusion slows the game
	float FusionDipLeft = 0.f;
	int32 LastFusionTier = 0;                     // tier of the latest fusion's result (1 basic, 2 apex, 3 ultimate)
	float FusionDipFactor() const { return FusionDipLeft > 0.f ? 0.35f : 1.f; }
	void OpenFusionReveal(EUnit Result, EUnit Prev, int32 Row, int32 Col);
	void FusionRevealDeltas(float& OutDps, float& OutRate, float& OutHP) const;   // Result minus Prev
	FBox2D FusionRevealRect() const;              // the card beside its cell (screen pixels); empty when closed

	// ---- juice read by the HUD ----
	TArray<FPop> Pops;
	float Danger = 0.f;          // 0..1, a Murk is close to the Keep
	float FlashAmt = 0.f;        // 0..1, full-screen flash of light, fades fast
	FLinearColor FlashColor = FLinearColor::White;
	int32 ComboShown = 0;
	float ComboShowLeft = 0.f;

	// ---- layout shared with the HUD (pixels) ----
	float UiScale() const { return FMath::Max(0.5f, ViewSize.Y / 720.f); }
	// Left edge of the right-anchored run/progress panel's glass (one source for the HUD
	// and the card tray, so the tray can keep clear of it). Matches DrawProgress().
	float ProgressPanelLeftX() const { return ViewSize.X - 324.f * UiScale(); }
	FBox2D GlowRect() const;
	FBox2D CardRect(int32 Index) const;   // Index == NumCards -> shovel
	// belt slot i where it is DRAWN: CardRect(i) shifted right while a fresh card still slides in from
	// under the trash (one source for the HUD draw and the click test)
	FBox2D BeltCardRect(int32 i) const;
	FBox2D MenuButtonRect(int32 Index) const;
	bool ProjectToScreen(const FVector& World, FVector2D& Out) const;
	bool GlowCounterWorld(FVector& Out) const;   // a point in front of the camera under the glow counter
	static FVector CellCenter(int32 Row, int32 Col, float Z = 0.f);

	// ---- state read by the HUD ----
	EPhase Phase = EPhase::Title;
	EMode Mode = EMode::Standard;
	EDifficulty CurDifficulty = EDifficulty::Normal;   // chosen on the title screen; scales HP, pace and wave size
	EMutator CurMutator = EMutator::None;              // chosen on the title screen; composed on top of difficulty
	// Difficulty that actually drives combat scaling. Puzzles are hand-balanced for
	// Normal, so they ignore the menu difficulty - a board plays the same whatever
	// the player picked for standard runs. CurDifficulty itself is never mutated.
	// ActiveDiff() returns the difficulty composed with the active mutator; the result
	// is cached and only recomposed when the (mode, difficulty, mutator) key changes,
	// so the per-enemy per-frame read in the movement loop stays allocation-free.
	const FDifficultyDef& ActiveDiff() const;
	// a trial's difficulty composed with the player's choice: Clamp(Authored + (CurDifficulty - Normal)).
	// A Curio keeps its authored difficulty; under Steadfast (Normal) this is the identity.
	EDifficulty ComposeTrialDiff(EDifficulty Authored) const;
	const FMutatorDef& ActiveMut() const;              // mutator in force this run (None in Puzzle mode)
	bool bPaused = false;
	// ---- window focus: alt-tab / minimise opens the pause menu and mutes; coming back restores sound, stays paused ----
	void HandleFocusChange(bool bFocused);   // the real window's focus edge (polled in Tick); the self-test calls it directly
	bool FocusWatchArmed() const { return !bAutomated && !bTestRun; }   // self-test, harness and screenshot runs ignore the window's focus
	void AudioVolumes(float& OutMusic, float& OutSfx) const;   // what UpdateMusic sends the synth: zero while the window is away
	bool bWindowAway = false;   // the game window is unfocused or minimised: audio muted until it returns
	bool bLastWindowFocus = true;   // focus seen on the previous tick, so only a change reacts
	void PollWindowFocus();         // reads the real window's focus edge (Tick, and HandleClick before it acts on a click)
	bool bSwallowRefocusClick = false;   // the click that brings the window back only activates it
	double RefocusAt = 0.0;              // real time focus came back (FPlatformTime::Seconds)
	// the run-ending Yes / No prompt (it holds the run paused while open)
	enum class EConfirm : uint8 { None, Restart, Quit };
	EConfirm RunConfirm = EConfirm::None;
	bool bConfirmFromPause = false;   // opened from the pause menu: No goes back to the menu, not to play
	int32 PauseSel = 0;               // highlighted pause-menu row
	bool bBook = false;
	int32 BookPage = 0;              // Phase 4: the Codex page
	bool bBookMurk = false;          // Phase 4: the Codex shows the Murk bestiary
	bool bBookKeeps = false;         // batch C: the Codex shows the Keepsakes ledger (bBookMurk is false then)
	int32 BookTab = 0, BookSel = -1;   // Codex tab shown, and the recipe picked on it (-1 = default featured entry)
	FVector2D ViewSize = FVector2D(1280, 720);
	float Glow = 0.f;
	TArray<float> CardCooldown;
	int32 SelectedCard = -1;
	bool bShovel = false;
	bool bGlove = false;            // the Move tool: pick a placed defender up and set it down on an empty tile
	FDefender GloveHeld;            // the defender currently carried by the glove (its live Piece travels with it)
	int32 GloveFromRow = -1;        // tile the carried defender was lifted from (-1 = carrying nothing)
	int32 GloveFromCol = -1;
	bool bForceRankHeld = false;    // Shift held: a same-card drop ranks up even where a self-recipe would fuse
	bool bInspectHeld = false;      // Alt held: the field inspector opens at once over a placed defender
	int32 InspectRow = -1;          // placed defender the field inspector shows (-1 = none)
	int32 InspectCol = -1;
	float InspectHold = 0.f;        // seconds the empty-handed cursor has rested on that defender
	static constexpr float InspectDelay = 0.35f;
	void TickInspector(float Dt);
	bool InspectorOpen() const { return InspectRow >= 0 && InspectCol >= 0 && (bInspectHeld || InspectHold >= InspectDelay); }
	// tray cards that would fuse with the defender at (Row, Col) and the unit each makes (the same rules as a drop)
	void InspectFusions(int32 Row, int32 Col, TArray<TPair<int32, EUnit>>& Out) const;
	int32 HoverRow = -1;
	int32 HoverCol = -1;
	FVector2D Mouse = FVector2D::ZeroVector;
	FString HoverHint;
	bool bHoverHintGood = false;
	EUnit HoverResult = EUnit::None;   // fuse result under the held card this frame (ghost preview), None if no match
	int32 HoverCellRow = -1;           // placed-defender cell the held card is hovering, for the ghost
	int32 HoverCellCol = -1;
	bool bHoverFuseAvail = false;      // a held card forms some recipe with a placed unit this frame (shimmer nudge)
	TArray<bool> Discovered;           // index-aligned to PrismData::Recipes(); which recipes the player has found in play
	TArray<bool> TriadDiscovered;      // index-aligned to PrismData::Triads()
	// recipe mastery and clues (Discovered.csv v3), both in the Codex index space
	TArray<int32> FuseCounts;          // lifetime fusions of each Codex entry
	TArray<uint8> ClueLevels;          // a hidden (gated, unfused) entry's clues: 0..PrismData::MaxClue
	int32 MasteryOf(int32 CodexIdx) const;   // 0..3 from FuseCounts
	bool IsHiddenEntry(int32 CodexIdx) const;   // a gated entry not fused yet: the Codex draws it as a silhouette
	int32 ClueOf(int32 CodexIdx) const;
	// mastery bonuses ride with the persistent meta: Standard / Campaign, Endless and Vigil, never Daily, Riddles,
	// Trials (Curios included) or Boss Rush, and never on a self-test unless bMasteryProbe asks for it
	bool MasteryApplies() const;
	bool bKillFreezing = false;                               // set by Blast around a freezing hit, read by KillEnemy
	int32 MasteryPrice(int32 CodexIdx, int32 Price) const;    // tier 1: 10% off a fusion's card cost and fee
	int32 MasteryRankFloor(int32 CodexIdx) const;             // tier 2: the result starts at Lv 2 or higher
	bool bMasteryProbe = false;        // self-test only: let mastery apply on a test run
	int32 LastClueIdx = -1;            // the Codex entry the last near-miss drop gave a clue for (-1 = none)
	int32 NewlyDiscovered = -1;        // recipe index to flash in the Codex after a fresh discovery (-1 = none)
	float DiscoverFlash = 0.f;         // countdown for the discovery toast/flash
	FString Banner;
	float BannerLeft = 0.f;
	FLinearColor BannerColor = FLinearColor::White;
	int32 BannerPri = 1;
	FString ParkedBanner; float ParkedLeft = 0.f; FLinearColor ParkedColor = FLinearColor::White; int32 ParkedPri = 1;
	int32 Wave = 0;
	int32 TotalWaves = 0;
	int32 BossRound = 0;
	float RunTime = 0.f;
	FDefender Grid[PrismConst::Rows][PrismConst::MaxCols];   // only columns [0, FieldCols) are in play
	int32 FieldCols = PrismConst::Cols;   // active board width (<= MaxCols); wider than Cols makes a scrolling field
	int32 WideOverride = 0;               // dev "--wide N": pins the width for any run this launch (0 = none, use the Field toggle)
	// right-edge play bounds slide out with a scrolling field (all in tile units); the Keep side
	// (DefeatX and the left-hand loss line) never moves, so those references stay the raw constants.
	float FieldEdgeShift() const { return float(FieldCols - PrismConst::Cols); }
	float SpawnEdgeX()     const { return PrismConst::SpawnX      + FieldEdgeShift(); }  // where a wave appears
	float TargetEdgeX()    const { return PrismConst::TargetableX + FieldEdgeShift(); }  // first shootable x
	float BulletMaxX()     const { return 10.5f                   + FieldEdgeShift(); }  // a bolt dies past here
	bool Pylon[PrismConst::Rows] = { true, true, true, true, true, true };
	TArray<FEnemy> Enemies;
	TArray<FMote> Motes;
	float Progress() const;
	TArray<float> FlagMarks() const;
	FString ModeName() const;
	FString WaveText() const;
	int32 BestEndless = 0;
	bool bAutomated = false;   // --self-test drives input; ignore the real mouse

	// live 3D portrait of each card's defender (null until built)
	UTextureRenderTarget2D* Portrait(int32 Card) const;
	// live 3D portrait of any unit, keyed by EUnit, for the Fusion Codex (null until built)
	UTextureRenderTarget2D* CodexPortrait(EUnit Type) const;
	// live 3D portrait of a Murk type for the bestiary page (null until built)
	UTextureRenderTarget2D* MurkPortrait(EEnemy Type) const;

	// HUD reports what it drew (used by the self-test)
	bool bHudDrewGlow = false;
	bool bHudDrewCards = false;
	bool bHudDrewWave = false;
	bool bHudDrewMenu = false;
	// the centre-column banners (watch, combo pill, banner, boss shout, "Interrupted!", combo text) as last drawn
	TArray<FBox2D> HudCenterRects;

	// stats
	int32 ShotsFired = 0;
	int32 BoltHits = 0;
	int32 Kills = 0;
	int32 Fusions = 0;
	int32 MotesCollected = 0;
	int32 PeakCombo = 0;
	int32 ComboScore = 0;        // points earned from the combo multiplier this run (folded into RunPoints)
	uint8 LanesBreached = 0;     // bit per lane the Murk drove to the pylon line this run; lanes held = Rows - popcount
	// ---- Facet crests and the defeat debrief (campaign runs)
	int32 PeakDefenders = 0;     // most defenders on the field at once this run
	int32 MaxDefCol = -1;        // furthest column a defender stood on this run (-1 = none yet)
	int32 LossRow = -1;          // the lane the Murk broke through on (-1 until a loss)
	EEnemy LossFoe = EEnemy::Count;
	int32 LossWave = 0;
	uint8 LastCrestBits = 0;     // crests the run that just ended met
	uint8 LastCrestNew = 0;      // ...of those, the ones earned for the first time
	int32 LastCrestAward = 0;    // Facets those new crests paid (paid by AwardCrests; the end screen adds it to LastFacetAward)
	bool bRetryBoon = false;     // this run started with the retry boon (+RetryBoonGlow, earns no new Mark)
	bool bBoonPending = false;   // the end screen's boon button was pressed; the next StartMode takes it
	static constexpr int32 RetryBoonGlow = 100;
	static constexpr int32 RetryBoonFails = 2;   // losses on a level before the end screen offers the boon
	static constexpr int32 GlimmerHintFails = 3; // ...and before the debrief suggests the easiest difficulty
	FCrestRun CrestRunNow() const;   // this run's numbers as the crests read them
	void AwardCrests();              // a won campaign level: pay new crests, clear its fail count (before CompleteLevel)
	void RecordCampaignLoss();       // a lost campaign level: count it toward the retry offer
	bool BoonOffered() const;        // the end screen of a lost campaign level offers the boon retry
	int32 CrestCount() const;        // crests earned across the campaign

	// live combo state (HUD reads this to draw the in-match combo meter)
	float ComboTimer = 0.f;
	int32 ComboCount = 0;

	// combo tier -> score multiplier, shared by the scoring code and the HUD meter so the two
	// never drift: CHAIN (>=2) x2, SURGE (>=4) x3, BLAZE (>=6) x5; below a chain it is x1.
	static int32 ComboMult(int32 Combo);

private:
	void BuildWorld();
	void BuildField();            // (re)builds the width-dependent board (meadow, surroundings, keep) at the current FieldCols
	void BuildPortraits();
	void BuildCodexPortraits();   // one studio per unit for the Fusion Codex, captured only while the book is open
	void BuildMurkPortraits();    // one studio per Murk type for the bestiary page
	void SetupTitleDemo();
	void ClearRun();
	void Simulate(float Dt);
	void TickWaves(float Dt);
	void TickDefenders(float Dt);
	void TickBolts(float Dt);
	void TickEnemies(float Dt);
	void TickMotes(float Dt);
	void TickFx(float Dt);
	void UpdateHoverHint();
	// Pri: 0 = feedback (toggles, refusals), 1 = normal, 2 = key moment (discovery, boss, result).
	// A lower-priority line shows at once but parks a live higher one, which comes back when it ends.
	void TickBanners(float Dt);
	void Say(const FString& Text, float Seconds, const FLinearColor& Color, int32 Pri = 1);
	void Sfx(ESfx S, float Gain = 1.f, float Pitch = 1.f);
	void CollectMote(FMote& M);
	void Pop(const FVector& At, const FString& Text, const FLinearColor& Color, float Scale = 1.f);
	void Shake(float Seconds = PrismConst::ShakeSeconds);
	void TickJuice(float RealDt);
	void UpdateMusic();
	static EMusic MusicFor(EBoard B);      // the battle loop a board plays (Emberwaste and Driftspan have their own)
	void LoadScores();
	void SaveScores(bool bFrontierTable = false) const;   // writes HighScores.csv, or FrontierScores.csv for the Frontier table
	static bool ParseScoreLine(const FString& Line, FScore& Out);   // one HighScores.csv row; false for the header / junk
	void LoadDiscovered();                 // restore which recipes the player has found (keyed by result name, reorder-safe)
	void SaveDiscovered() const;           // persist Discovered; skipped on test/automation runs
	bool Discover(int32 RecipeIdx);        // mark a recipe found (a Codex index: triads follow the recipes); true only when new
public:
	bool IsDiscovered(int32 RecipeIdx) const;   // read by the HUD (Codex book + card almanac gating); a Codex index
	int32 DiscoveredCount() const;              // read by the HUD (Codex counter)
	int32 WaysKnown(EUnit Result) const;        // how many of the recipes making Result have been fused
	// Facet Shop footer: the first-clear and replay Facet ranges over every campaign level, from
	// PrismData::FacetsForClear and the chosen difficulty's FacetMult (the same sums CompleteLevel pays)
	FString FacetPayLine() const;
	// Phase 4 triad for Card dropped on (Row, Col): a Triads() index with the catalyst's cell (beside it for a lane
	// triad, above or below for a column triad), or -1 (never under Mirrorglass); read by the HUD shimmer
	int32 TriadAt(int32 Row, int32 Col, EUnit Card, int32& OutCatRow, int32& OutCatCol) const;
private:
	void LoadSpeed();            // restore the saved speed as its nearest gear
	void SaveSpeed() const;
	void LoadToggles();          // restore music, sound effects and auto-glow (Toggles.txt)
	void SaveToggles() const;
	bool CanWriteSaves() const;  // one gate for every save file: test runs and dev-flag sessions never write
	void RecordScore();
	void DetectGpu();
	void LoadGraphics();
	void LoadDifficulty();           // read the saved difficulty name, if any
	void LoadMutator();              // read the saved mutator name, if any
	void ApplyGraphics();
	void TickPortraits(float Dt);
	void TickCodexPortraits(float Dt);   // refresh the codex studios a few at a time, only while the book is open
	void RebuildSkinPortraits(EUnit Type);   // swap that unit's card and Codex studio actors for freshly skinned ones
	TArray<EUnit> SkinRebuildQueue;          // units whose portraits rebuild on the next frame (one per frame)
	int32 PortraitTurn = 0;
	float PortraitWait = 0.f;
	int32 CodexTurn = 0;
	int32 MurkTurn = 0;
	bool bCampaignDevFlags = false;  // --level / --level-picker / --campaign-cleared faked progress: don't save it
	bool bTestRun = false;          // screenshot or self-test: never read or write the saved choice

	// ActiveDiff() composition cache (see ActiveDiff/ActiveMut). EffKey* start at Count
	// so the first ActiveDiff() call always composes; thereafter it recomposes only on change.
	mutable FDifficultyDef EffDiff;
	mutable EDifficulty EffKeyDiff = EDifficulty::Count;
	mutable EMutator EffKeyMut = EMutator::Count;

	bool TryPlace(int32 Row, int32 Col);
	// drop the held card (HeldUnit) on (Row,Col): a belt card (bFree) skips cost, raft glow and cooldown, and is consumed
	bool DropUnit(int32 Row, int32 Col, bool bFree);
	void TickBelt(float Dt);
	// board rules for a unit T standing on (Row, Col): the roof refuses a bare-slate shooter and a boss seal refuses
	// any bare placement (OutWhy set, returns false); OutRaft is the glow for a raft on an empty water or flooded cell.
	// FromRow >= 0 for a glove move: a raft already afloat travels along.
	bool CanStandOn(int32 Row, int32 Col, EUnit T, bool bBare, int32 FromRow, int32& OutRaft, FString& OutWhy) const;
	// what dropping the glove's carried defender on (Row,Col) does; OutRecipe is the ultimate recipe, OutFee its
	// glow fee (or the raft cost for a Move). Shared by TryPlace and the hover hint.
	EGloveDrop ResolveGloveDrop(int32 Row, int32 Col, int32& OutRecipe, int32& OutFee) const;
	// fusion juice that grows with the result's tier + Codex discovery toast and reveal card for a fresh result
	// (RIdx: a Codex index; Replaced: the defender the result stood on, None = the recipe's placed one)
	void CelebrateFusion(int32 Row, int32 Col, int32 RIdx, EUnit Replaced = EUnit::None);
	void PlaceUnit(int32 Row, int32 Col, EUnit Type);
	// a fusion result just placed: its starting rank and Honed (CodexIdx: the recipe, for its mastery rank floor and lustre)
	void ApplyHone(int32 Row, int32 Col, const FHoneIn& In, int32 CodexIdx = -1);
	bool GiveClue(int32 Row, int32 Col, EUnit Placed, EUnit Card);   // a near-miss drop: a clue toward a hidden recipe
	void RemoveUnit(int32 Row, int32 Col);
	bool ScreenToCell(const FVector2D& Screen, int32& Row, int32& Col) const;
	bool FieldClear() const;

	FEnemy& SpawnEnemy(EEnemy Type, int32 Row, float X);
	void DamageEnemy(FEnemy& E, float Damage, float Slow = 0.f, bool bPierce = false);   // bPierce: past shields
	float WardshareHit(int32 Row, int32 Col, float Damage);   // Aegisfold Wardshare: a neighbouring Aegisfold soaks its share; returns what is left
	bool LaneBrittle(int32 Row) const;                        // Hoarveil Brittle Lane: a standing Hoarveil holds this lane
	void TickLatticeArc(int32 Row, int32 Col, FDefender& Df, float Dt);   // Stormlattice Lattice Arc
	void SunbankBeam(int32 Row, int32 Col, FDefender& Df, float LvMult);   // Lumenarch Sunbank: lane beam + bank payout
	void KillEnemy(FEnemy& E);
	bool EnemyCoversRow(const FEnemy& E, int32 Row) const;
	void FireBolt(int32 Row, int32 Col, const FUnitDef& D, float LobTarget = -1.f, float Dir = 1.f, float Offset = 0.f, float DmgMult = 1.f);
	float RemainingWaveHealth() const;
	void Blast(int32 Row, float X, float RadiusTiles, int32 RowRadius, float Damage, float Freeze, const FLinearColor& Color, float Slow = 0.f);
	void Spray(int32 Row, float Cx, const FUnitDef& D, float DmgMult = 1.f, float Reach = 0.f);
	void GroundFlier(FEnemy& E);                       // nets a flier down (a Kitewing loses its rider), with the green burst
	void SurfaceBurrower(FEnemy& E);                   // forces a burrower up, with the dust burst
	bool FerryBack(int32 Row, int32 Col, float MaxHPCap); // content breadth: a Ferrier sets the defender at (Row, Col) one tile back; false = it stays put
	bool UnweaveDefender(int32 Row, int32 Col);           // content breadth: an Unweaver splits the fusion at (Row, Col) into its cheapest ingredient
	bool CanShunt(int32 Row, int32 Col, int32 ToRow) const; // content breadth: may a Shuntcaller swap (Row, Col) with (ToRow, Col)?
	bool ShuntSwap(int32 Row, int32 Col, int32 ToRow);    // content breadth: swap the two tiles (either may be empty); false = refused
	void ForgetTile(int32 Row, int32 Col);                // a defender left or changed on (Row, Col): drop the inspector's hold and any foe channel on it
	void LobQuake(int32 Row, float X, const FUnitDef& D);   // a Quakesling / Riftmortar landing: surface the 3x3, open a rift
	bool OnRift(int32 Row, float X) const;            // is this lane spot on an open Riftmortar crack?
	void SpawnMote(const FVector& At, int32 Value, bool bFromSky);
	int32 SpawnFx(const FVector& At, float Size, const FLinearColor& Color, float Life, float Grow);   // index into Fx, or INDEX_NONE if nothing spawned
	void SpawnSparks(const FVector& At, const FLinearColor& Color, int32 Count, float Speed, float Size = 0.07f);
	void SpawnRing(const FVector& At, float Size, const FLinearColor& Color, float Life, float Grow);
	class UPointLightComponent* AddLight(APrismPiece* P, const FLinearColor& Color, float Intensity, float Radius);
	void SpawnLight(const FVector& At, const FLinearColor& Color, float Intensity, float Radius, float Life);
	void SpawnBeam(const FVector& At, const FLinearColor& Color, float Height, float Width, float Life);
	void ScreenFlash(const FLinearColor& C, float Amount);
	void SpawnWave(int32 W);
	// the wave rules SpawnWave and the next-wave preview share (no RNG draw)
	float WaveBudget(int32 W) const;                         // points wave W may spend (flag waves included)
	void WavePool(int32 W, TArray<EEnemy>& Pool) const;      // foes wave W may roll before the FirstWave / Budget gates
	EEnemy WaveExtra(int32 W) const;                         // the placed extra foe of wave W (EEnemy::Count = none)
	bool WaveColossus(int32 W) const;                        // wave W sends the Murk Colossus
	// damage and kill credit for the field inspector: the defender whose shot is being resolved (-1 = none)
	int32 CreditRow = -1, CreditCol = -1;
	FDefender* CreditDefender();
	void SpawnBossRound(int32 R);
	void FirePylon(int32 Row);
	void TickSweeps(float Dt);

	APrismPiece* NewPiece(const FVector& At);
	APrismPiece* BuildUnitPiece(EUnit Type, const FVector& At);
	APrismPiece* BuildEnemyPiece(EEnemy Type, const FVector& At, int32& ShellPart, int32& ShieldPart);
	APrismPiece* BuildBoltPiece(const FUnitDef& D, const FVector& At);
	APrismPiece* BuildMotePiece(const FVector& At, int32 Value);
	void Dispose(APrismPiece*& P);

	// automation
	void TickAutomation(float Dt);
	void TickSelfTest(float Dt);
	void SaveScreenshot(const FString& Path);
	void OnShotCaptured(int32 W, int32 H, const TArray<FColor>& Px);
	void WriteSelfTest();
	// self-test "safe_saves": SafeWrite, .bak fallback, the session save block and the once-only first-clear
	// payout, all run against a temp folder (never the real save folder); restores every field it touches
	bool SelfTestSafeSaves(FString& Detail);
	// "--puzzle-test FILE": drives the teaching puzzle loaded by "--puzzle N" — places the
	// loadout counter at the authored lane tiles, runs the scripted waves, records whether the
	// counter latched (Drifter grounded / Burrower surfaced early / Vaulter spent its vault) and
	// whether the board was won, then writes a JSON report to FILE and exits.
	void TickPuzzleTest(float Dt);
	void WritePuzzleTest();
	void TickTrial(float Dt);            // per-step trial rules: kiln clock, Shiftlight turns, win and loss checks
	void TickTrialWaves(float Dt);       // the trial wave driver (its own TrialRng stream)
	void SpawnTrialWave(int32 W);
	bool TrialRowOpen(int32 Row) const;  // false for a lane a trial sealed shut (no foe walks it)
	void ShiftRows();                    // Shiftlight: every defender slides one row down, the last row wraps to the top
	bool MirrorAgrees(int32 Row, int32 Col, EUnit CardType, EDrop Kind, int32 RIdx) const;   // Mirrorglass: the twin cell takes the same drop
	void MirrorDrop(int32 Row, int32 Col, int32 Card, EDrop Kind);   // Mirrorglass: repeat a drop in the mirrored lane
	void TickModeTest(float Dt);
	void SetupModeTestBoard();
	void TickModeTestBot();
	void WriteModeTest();
	// "--help-shots DIR": stages four real moments of a run and saves a picture of each (raw1-4.png);
	// Tools/make_help_shots.py crops them into the guide's pictures
	void TickHelpShots(float Dt);
	FString HelpShotDir;
	int32 HelpShotIndex = 0;
	int32 HelpShotStep = 0;
	float HelpShotTime = 0.f;
	bool bHelpShotStaged = false;
	bool bHelpShotPending = false;
	bool bShotRequested = false;
	bool bShotDone = false;
	// "--combo-shot" / "--end-shot": stage a live match (so the in-match combo meter shows) or a
	// finished run (so the enriched end summary shows), then let the --screenshot path picture it
	bool bComboShot = false;
	bool bEndShot = false;
	FDelegateHandle ShotHandle;
	// "--enemy-film DIR": stages the three movement enemies in one run and saves a burst of frames
	// (frame000.png ..) spanning their vault / float / burrow-and-surface; Tools stitch them into a GIF
	void TickFilm(float Dt);
	FString FilmDir;
	int32 FilmFrame = 0;         // frames saved so far
	float FilmTime = 0.f;        // accumulated game time since the scene was staged
	bool bFilmStaged = false;
	bool bFilmPending = false;

	FPrismAssets Assets;
	UPROPERTY()
	TObjectPtr<ACameraActor> Camera;
	UPROPERTY()
	TArray<TObjectPtr<APrismPiece>> PylonPieces;
	UPROPERTY()
	TArray<TObjectPtr<UTextureRenderTarget2D>> Portraits;
	UPROPERTY()
	TArray<TObjectPtr<USceneCaptureComponent2D>> PortraitCams;
	UPROPERTY()
	TArray<TObjectPtr<UTextureRenderTarget2D>> CodexPortraits;   // indexed by (int32)EUnit
	UPROPERTY()
	TArray<TObjectPtr<USceneCaptureComponent2D>> CodexCams;
	UPROPERTY()
	TArray<TObjectPtr<APrismPiece>> CardPortraitActors;    // the card studios' defenders, indexed like CardUnits() (retained for skins)
	UPROPERTY()
	TArray<TObjectPtr<APrismPiece>> CodexPortraitActors;   // the Codex studios' defenders, indexed by (int32)EUnit
	UPROPERTY()
	TArray<TObjectPtr<USceneCaptureComponent2D>> CodexCamsByUnit;   // indexed by (int32)EUnit (the Wardrobe portrait)
	UPROPERTY()
	TArray<TObjectPtr<UTextureRenderTarget2D>> MurkPortraits;   // indexed by (int32)EEnemy
	UPROPERTY()
	TArray<TObjectPtr<USceneCaptureComponent2D>> MurkCams;
	UPROPERTY()
	TObjectPtr<APostProcessVolume> LookVolume;
	UPROPERTY()
	TObjectPtr<APrismPiece> GrassPiece;
	UPROPERTY()
	TObjectPtr<APrismPiece> KeepPiece;   // the keep structure (left edge); tracked so BuildField can rebuild it
	UPROPERTY()
	TObjectPtr<UPrismSynthWave> Synth;
	UPROPERTY()
	TObjectPtr<UAudioComponent> AudioOut;
	FVector CamBase = FVector::ZeroVector;
	float ShakeAmt = 0.f;   // seconds of shake left
	// horizontal scrolling: on a field wider than Cols the camera pans along +X to follow the fight.
	// CamPanX is the live offset (world uu) added to CamBase; it eases toward CamPanTarget, clamped to
	// [0, (FieldCols - Cols) * Tile] so the view never slides past either end. On a standard board the
	// clamp range is empty, so the camera stays fixed exactly as before.
	float CamPanX = 0.f;
	float CamPanTarget = 0.f;
	float CamLookTimer = 0.f;   // seconds left on a "look at the incoming wave" pan toward the right edge
	static constexpr float CamLookHold = 1.3f;   // how long that wave glance lingers before settling back
	float LastBiteSfx = 0.f;
	EPhase LastPhase = EPhase::Title;
	int32 LastWave = 0;
	int32 LastBossRound = 0;
	TArray<FBolt> Bolts;
	TArray<FSweep> Sweeps;
	TArray<FFx> Fx;
	TArray<FPendingSpawn> Pending;
	TArray<FSplitSpawn> SplitQueue;   // death-split children awaiting a safe spawn point
	float WaveTimer = 0.f;
	bool bFlagWarned = false;
	float WaveHealth = 0.f;      // total HP + armor of the last wave sent
	float WaveThreshold = 0.f;   // remaining health that triggers the next wave early
	float SinceWave = 0.f;       // seconds since the current wave arrived
	int32 CallableWave = -1;     // wave that is worn down and may be followed early
	float SkyTimer = 0.f;
	float BossBreak = -1.f;
	FRandomStream Rng;
	// new-mode randomness: separate streams so the main Rng (and the Standard wave lists) never shift
	FRandomStream BeltRng, SurvRng, BossRng, TrialRng;
	int32 DailyRunSeed = 0;   // the date the current Daily started on, frozen so a run past midnight keeps its mutator
	FRandomStream DailyRng;   // the Daily's wave draws, seeded from the date in StartDaily: title-demo ticks and play never shift it

	// automation state
	FString ScreenshotPath;
	FString SelfTestPath;
	int32 FrameCount = 0;
	float TestTime = 0.f;
	int32 TestStage = 0;
	struct FStep { FString Name; bool bPassed = false; FString Detail; };
	TArray<FStep> TestSteps;
	bool bCenterProbe = false;            // self-test: two centre banners raised at once
	TArray<FBox2D> TestCenterRects;      // self-test: the HUD's recorded centre-stack rects while they overlap in time
	TSet<int32> TestHoverCells;
	float TestEnemyStartX = 0.f;
	APrismPiece* TestLobEnemy[4] = {};   // self-test: lava burst target, its neighbour lane, bounce target, bounce follow-up
	float TestLobHealth[4] = {};
	float TestEnemyLastX = 0.f;
	bool bCollectOk = false;
	float CollectGain = 0.f;
	float TestGlowBefore = 0.f;
	int32 TestShotsBefore = 0;
	bool bPlacedOk = false;
	bool bFusedOk = false;
	bool bSecondPlacedOk = false;
	bool bStartedViaMenu = false;
	bool bApexPlaced = false;        // self-test: a tier-2 apex shooter was placed on the board
	int32 ApexShotsBefore = 0;       // ShotsFired just before the apex's lane enemy appeared
	APrismPiece* ApexEnemy = nullptr; // live enemy in a lane only the apex can reach
	float ApexEnemyHealth0 = 0.f;    // that enemy's HP+Armor+Shield at spawn
	float ApexEnemyHealthLast = -1.f; // sampled HP each tick while alive (dead enemies are pruned, so capture before that)
	bool bApexEnemySeen = false;     // the apex's lane enemy was observed alive at least once after placement
	APrismPiece* ChainPrimary = nullptr;  // the enemy a Voltstorm bolt hits head-on
	APrismPiece* ChainSecondary = nullptr; // an enemy one lane over the strike must arc to
	float ChainSecondaryHealth0 = 0.f;    // the arced-to enemy's HP at spawn
	float ChainSecondaryHealthLast = -1.f; // sampled each tick while alive
	bool bChainSecondarySeen = false;     // the arc target was observed alive after the shot
	bool bVbFusedOk = false;              // VoltSpitter + Basalt fused live into a placeable Voltbarrier
	EUnit VbFuseResult = EUnit::None;     // what FuseResult returned for that pairing
	APrismPiece* VbPrimary = nullptr;     // the enemy a Voltbarrier bolt hits head-on
	APrismPiece* VbSecondary = nullptr;   // an enemy one lane over its armored chain must arc to
	float VbSecondaryHealth0 = 0.f;       // the arced-to enemy's HP at spawn
	float VbSecondaryHealthLast = -1.f;   // sampled each tick while alive
	bool bVbSecondarySeen = false;        // the arc target was observed alive after the shot
	// Cinderboulder self-test: a lobbed shell splashes SplashDamage within SplashRadius, same lane only (no bounce)
	bool bCbFusedOk = false;              // Bouldersling + Cinderpod fused live into a placeable Cinderboulder
	EUnit CbFuseResult = EUnit::None;     // what FuseResult returned for that pairing
	APrismPiece* CbCenter = nullptr;      // held enemy at the lob's landing X (inside the splash radius)
	float CbCenterHealth0 = 0.f;          // its HP+Armor+Shield at spawn
	float CbCenterHealthLast = -1.f;      // sampled each tick while alive
	bool bCbCenterSeen = false;           // the splash target was observed alive after the lob landed
	APrismPiece* CbEdge = nullptr;        // held enemy same lane but outside the splash radius (control)
	float CbEdgeHealth0 = 0.f;
	float CbEdgeHealthLast = -1.f;
	bool bCbEdgeSeen = false;
	// Rimestorm self-test: one straight freezing bolt deals BoltDamage and adds FreezeMeterHit to the enemy's meter
	bool bRsFusedOk = false;              // Hoarfang + Spark fused live into a placeable Rimestorm
	EUnit RsFuseResult = EUnit::None;     // what FuseResult returned for that pairing
	APrismPiece* RsTarget = nullptr;      // held enemy the single freezing bolt strikes
	float RsTargetHealth0 = 0.f;          // its HP+Armor+Shield at spawn
	float RsTargetHealthLast = -1.f;      // sampled each tick while alive
	float RsFreezeMeterLast = -1.f;       // its freeze meter sampled while alive (expect FreezeMeterHit after one bolt)
	bool bRsTargetSeen = false;           // the bolt target was observed alive after the shot
	// Sunhaven self-test: a glow well spawns GlowCount motes of GlowAmount each when its timer elapses
	bool bShFusedOk = false;              // TwinGlowbud + Basalt fused live into a placeable Sunhaven
	EUnit ShFuseResult = EUnit::None;     // what FuseResult returned for that pairing
	int32 ShGlowAmount = 0;               // the placed Sunhaven's GlowAmount (the value its motes carry)
	int32 ShGlowMotes0 = 0;               // motes of that value on the board before forcing a glow (expect 0)
	int32 ShGlowMotesMax = 0;             // most motes of that value seen at once after forcing a glow tick
	// rank-up self-test: drop a defender's own card on it to merge Lv N -> N+1, scaling HP and damage by LevelMult
	bool bRankPlacedOk = false;           // a fresh Shard Spitter was placed via the real card gesture (starts Lv1)
	int32 RankLevelFinal = 0;             // its level after three more same-card drops (expect the MaxDefenderLevel cap)
	bool bRankCapHeld = false;            // the fourth drop was refused at the cap (level held at MaxDefenderLevel)
	float RankHP0 = 0.f;                  // the base (Lv1) HP of a Shard Spitter
	float RankHPNow = 0.f;                // the leveled defender's HP (expect base x LevelMult(cap))
	APrismPiece* RankTarget = nullptr;    // lone held enemy a single Lv-cap bolt strikes
	float RankTargetHealth0 = 0.f;        // its HP+Armor+Shield at spawn
	float RankTargetHealthLast = -1.f;    // sampled each tick while alive
	bool bRankTargetSeen = false;         // the bolt target was observed alive after the shot
	float RankBoltExpect = 0.f;           // expected loss = base BoltDamage x LevelMult(cap)

	// glove ("Move" tool) self-test state
	bool bGlovePlacedOk = false;          // a Glowbud was placed on the source tile to be moved
	bool bGloveLifted = false;            // the glove picked it up: source tile emptied, carry armed
	bool bGloveMovedOk = false;           // it was set down on the target tile, same live piece, carry cleared
	FVector GloveMovedPos = FVector::ZeroVector;   // the moved piece's actor location after the drop
	FVector GloveExpectPos = FVector::ZeroVector;  // the target tile's cell centre (what the piece should sit at)

	// same-card fusion / ordered-pair self-test state
	int32 LastFuseRecipe = -1;            // Recipes() index of the most recent card fusion (TryPlace)
	EUnit TwinResult = EUnit::None;       // Spitter card dropped on a Spitter (expect TwinSpitter)
	int32 TwinLevel = 0;                  // its level (expect 1)
	int32 TwinRecipe = -1;                // the recipe index recorded for that fusion (expect 0, Spitter+Spitter)
	EUnit TwinShiftType = EUnit::None;    // Spitter card Shift+dropped on a Spitter (expect Spitter)
	int32 TwinShiftLevel = 0;             // its level (expect 2)
	EUnit OrderedGB = EUnit::None;        // Glowbud placed, Basalt dropped (expect Glowcairn)
	EUnit OrderedBG = EUnit::None;        // Basalt placed, Glowbud dropped (expect Beaconrock)

	// alternate-recipe / ultimate self-test state
	EUnit AltResult = EUnit::None;        // Rime card dropped on a CryoTrap (expect Glaciermine)
	bool bAltIdxFused = false;            // the alternate recipe is marked fused
	bool bAltFirstFused = true;           // the first CryoTrap+Spark recipe is still unfused (expect false)
	int32 AltWaysKnown = 0, AltWaysTotal = 0;
	EUnit UltType = EUnit::None;          // Rimestorm carried onto Voltstorm (expect Stormlattice at the target)
	EUnit UltSrcType = EUnit::None;       // the source tile afterwards (expect empty)
	float UltGlow = 0.f;                  // glow after the fee (expect 1000 - 350)
	int32 UltFusionsDelta = 0;            // expect +1
	bool bUltCarryCleared = false;        // carried piece disposed, carry and tool cleared
	bool bUltRefusedOk = false;           // a Glowbud carried onto the ultimate was refused, tile unchanged, still held
	bool bItemsOk = false;                // upgrade items: arm by button/key, Rind heal, refusals, multipliers, rank-up keeps, fusion drops
	FString ItemsDetail;

	// puzzle-test ("--puzzle-test FILE") state
	FString PuzzleTestPath;
	bool bPuzzleTest = false;
	bool bPTSetup = false;          // counter/support units placed yet
	float PTTime = 0.f;             // sim seconds since the board started playing
	bool bPTGrounded = false;       // a Drifter was latched to the floor by a Tethervine
	float PTGroundX = -1.f;         // tile the grounding was first observed at
	bool bPTSurfaced = false;       // a Burrower was forced up early by a Tremor Stake
	float PTSurfaceX = -1.f;        // tile the early surface was first observed at
	bool bPTVaulted = false;        // a Vaulter spent its one vault
	bool bPTWon = false;            // board reached Phase::Won
	bool bPTLost = false;           // board reached Phase::Lost
	int32 PTBreached = 0;           // lanes an enemy walked into the keep on
	bool bPTShotReq = false;        // a proof screenshot is in flight, waiting on the render callback
	bool bPTShotDone = false;       // the proof screenshot has been written
	float PTShotWait = 0.f;         // ungated timer so the post-win proof-shot wait can never hang
	FString PTShotPath;             // where to drop the proof screenshot (from --puzzle-test-shot)

	// ---- mode-test (Trials / Curios), cloned from the puzzle-test ----
	FString ModeTestPath;
	TArray<int32> MTCases;          // Trials() indices still to play, in order
	int32 MTCase = -1;              // position in MTCases of the trial being played
	float MTTime = 0.f;             // sim seconds in the current case
	bool bMTSetup = false;
	float MTBotTimer = 0.f;
	TArray<FIntPoint> MTKilnBase;   // Kilnwork: cells holding a plain Spitter the bot set as a fusion base
	TSet<FString> MTRules;          // rules seen live this case
	TArray<FString> MTResults;      // one JSON object per finished case
	static constexpr float ModeTestSpeed = 16.f;
	static constexpr float ModeTestLimit = 600.f;   // sim seconds before a case is called unresolved
};
