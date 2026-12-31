// Prism Keep - data tables. MECHANICS.md describes the rules these numbers drive.
#pragma once

#include "CoreMinimal.h"

namespace PrismConst
{
	constexpr int32 Rows = 6;
	constexpr int32 Cols = 9;                // the standard board width: one screen, no scrolling
	constexpr int32 FrontierCols = 13;       // the selectable wide "Frontier" field: scrolls, ~1.44x the standard width
	constexpr int32 MaxCols = 15;            // widest a scrolling field may be; sizes the Grid array
	constexpr int32 FogCols = 4;             // Fog boards hide this many right-hand columns
	constexpr int32 WaterRowA = 2;           // Water boards flood these two middle lanes
	constexpr int32 WaterRowB = 3;
	constexpr int32 RaftCost = 25;           // extra glow to float a defender on an empty water cell
	constexpr int32 MaxDefenderLevel = 3;   // in-run rank-up cap: drop a defender's own card on it to merge Lv N -> N+1
	constexpr float HonedReflect = 0.15f;   // a Honed wall throws this share of each bite back at the biter
	constexpr float Tile = 100.f;            // 1 tile = 1 m = 100 uu
	// Frame pacing: the game caps itself at 200 fps and never advances more than 0.1 s in one frame,
	// whatever the options say, so a hitch cannot teleport bolts through enemies.
	constexpr float MaxFrameRate = 200.f;
	constexpr float MaxFrameTime = 0.1f;     // a longer frame only advances the game by this much
	// Lanes are a little deeper than a tile is wide, so six lanes and the keep fit a 16:9 frame.
	constexpr float Lane = 107.4f;           // one lane is 107.4 uu deep (1.074 tiles)
	constexpr float LaneY(float Row) { return (Row + 0.5f) * Lane; }
	constexpr float SpawnX = 9.9f;           // tiles - enemies enter just past the last column
	constexpr float TargetableX = 9.3f;      // enemies can be shot once x <= this
	constexpr float PylonX = -0.5f;
	constexpr float DefeatX = -1.0f;
	// Straight bolts fly at a steady speed; slow enough to read, fast enough that a lane fight resolves.
	constexpr float BoltSpeed = 4.44f;       // tiles/s
	constexpr float BiteReach = 0.65f;       // tiles in front of the enemy
	// An enemy touching a defender gnaws it: the whole bite damage lands once per BiteInterval.
	constexpr float BiteInterval = 1.0f;     // s between whole bites
	// Lobbed shells hit the one enemy they land on.
	constexpr float LobHitReach = 0.45f;     // tiles around the landing point that count as a hit
	// Bouncing shells hop once on their first hit: forward speed x 0.4 and the fall turned into a rise / 3.
	// Under the same gravity the hop lasts 1/3 of the lob, rises 1/9 as high and travels 0.4/3 of the lob's distance.
	constexpr float LobBounceForward = 0.4f;
	constexpr float LobBounceLift = 3.0f;
	// Bursting shells (unless already a shard) split into one shard per tile on lanes row-1..row+1 and
	// columns col-1..col+1 (inside the board), aimed at each tile's centre. Each shard deals damage / 3
	// (integer divide), flies 0.8 s and is drawn at half size.
	constexpr int32 LobBounces = 1;
	constexpr int32 LobBurstSpan = 1;
	constexpr int32 LobBurstDivisor = 3;
	constexpr float LobBurstFlight = 0.8f;
	constexpr float LobBurstScale = 0.5f;
	// Economy: a run starts with enough glow for a couple of openers; the sky drops a mote every few seconds.
	constexpr float StartGlow = 500.f;
	constexpr float StartGlowBossRush = 600.f;
	constexpr float SkyMoteInterval = 7.0f;  // Prism Keep tuning: a sky mote every 7 s
	constexpr int32 SkyMoteFirstCol = 3;     // sky motes fall over columns 3..8
	constexpr float SkyMoteIntervalBossRush = 6.f;
	constexpr int32 SkyMoteValue = 25;       // glow per sky mote
	// Motes never fade. A mote from a glowbud hops out sideways (random +-), arcs under gravity, settles a
	// little below where it started, then glides to the glow counter with a per-second lerp.
	constexpr float MoteHopSide = 1.11f;     // tiles/s, random +-
	constexpr float MoteHopUp = 2.96f;       // tiles/s
	constexpr float MoteGravity = 8.89f;     // tiles/s^2
	constexpr float MoteHopDrop = 0.37f;     // tiles below the start
	constexpr float MoteGlideRate = 5.f;     // lerp factor per second
	constexpr float MoteArrive = 0.74f;      // tiles
	constexpr float MoteClickRadius720 = 44.f;
	// Chill: a chilled enemy moves and bites at half speed.
	constexpr float SlowFactor = 0.5f;
	constexpr float SlowSeconds = 10.f;      // how long an ice hit chills
	constexpr float ThrownImpSlowSeconds = 15.f; // an imp thrown by a chilled Brute lands chilled for longer
	// Freeze meter for ice bolts: each hit adds 10; at the threshold (starts at 100) the enemy freezes 4 s,
	// the meter resets and the threshold grows by 100 while it is under 1000.
	constexpr float FreezeMeterHit = 10.f;
	constexpr float FreezeMeterStart = 100.f;
	constexpr float FreezeMeterStep = 100.f;
	constexpr float FreezeMeterCap = 1000.f;
	constexpr float FreezeMeterSeconds = 4.f;
	constexpr float PylonBossDamage = 5000.f;
	// Screen shake: a short fixed-length jitter with no fade, then the camera snaps back.
	constexpr float ShakeSeconds = 0.15f;
	constexpr float ShakeRadius = 7.4f;      // uu
	// Hit flash: lasts 0.2 s, brightness = 1 + 15 x time left
	constexpr float HitFlashSeconds = 0.2f;
	constexpr float HitFlashSlope = 15.f;
	// Board-wide freeze: frozen enemies also take a little damage; bosses get a long chill instead.
	constexpr float FreezeHitDamage = 20.f;
	constexpr float BossChillSeconds = 15.f;
	// A spent pylon sweeps its lane at this speed.
	constexpr float PylonSweepSpeed = 3.70f; // tiles/s
	// Wave strength counts a foe's shield at a quarter of its value (Prism Keep tuning)
	constexpr float ShieldWaveWeight = 0.25f;
	constexpr int32 StandardWaves = 20;
	constexpr float FirstWaveDelay = 16.f;   // Prism Keep tuning: a little more set-up time before wave 1
	constexpr float WaveInterval = 30.f;
	// Wave rush: once a wave is worn down to its threshold and at least WaveRushHold seconds have passed
	// since it arrived, the countdown is cut to at most WaveRushCountdown.
	constexpr float WaveRushHold = 4.2f;
	constexpr float WaveRushCountdown = 1.8f;
	// Past this share of the level (wave / max wave) the next wave is called as soon as the current one is worn down
	constexpr float AutoNextWaveShare = 0.5f;
	constexpr float ClearedWaveDelay = 4.f;
	// next wave starts early once the remaining wave health falls to this share of the wave's total
	constexpr float WaveThresholdMin = 0.42f; // Prism Keep tuning
	constexpr float WaveThresholdMax = 0.62f; // Prism Keep tuning
	constexpr float WaveBudgetUnit = 50.f;    // budget in enemy-cost units
	constexpr float FlagWarning = 5.f;
	constexpr float FlagMultiplier = 2.5f;
	constexpr int32 BossRushRounds = 4;
	constexpr float BossRushBreak = 8.f;
	constexpr float EndlessGrowth = 1.15f;
	// movement archetypes
	constexpr float BurrowSurfaceX = 1.6f;   // default tiles from the keep a burrower surfaces at
	constexpr float BurrowDepth = 0.55f;     // tiles the burrower art sinks below the lane while under
	constexpr float VaultArc = 1.3f;         // tiles of lift at the top of a vault hop (art)
	constexpr float VaultSeconds = 0.6f;     // how long the vault hop takes
	constexpr float VaultLand = 1.3f;        // tiles ahead a vault lands (clears the blocking defender)
	constexpr float FlyHeight = 0.7f;        // tiles the drifter floats above the lane
	constexpr float CameraFov = 60.f;
	constexpr float CameraPitch = -56.f;
	// ultimate signatures: one rule per tier-3 ultimate that no lower tier has
	constexpr int32 SunbankDrops = 3;          // Lumenarch: banked glow drops before the lane beam fires
	constexpr float SunbankBeamDamage = 600.f; // ... beam damage to every foe in its lane
	constexpr float WardshareShare = 0.5f;     // Aegisfold: share of a neighbour's incoming damage it takes instead
	constexpr float EmberbedSec = 4.f;         // Cinderfall: how long the impact tile burns
	constexpr float EmberbedTick = 0.5f;       // ... seconds between burns
	constexpr float EmberbedDamage = 20.f;     // ... damage per burn to each ground foe on the tile
	constexpr float BrittleMinHit = 10.f;      // Hoarveil: smallest hit that cracks a brittle foe
	constexpr float BrittleFrozenBonus = 150.f;// ... bonus damage when the foe was frozen (the freeze ends)
	constexpr float BrittleChillBonus = 30.f;  // ... bonus damage when the foe was only chilled (the chill ends)
	constexpr int32 AftershockTiles = 3;       // Quakespire: extra tiles up the lane its slam reaches
	constexpr float AftershockShare = 0.5f;    // ... share of slam damage dealt out there
	constexpr float LatticeArcInterval = 2.f;  // Stormlattice: seconds between arcs to its linked partner
	constexpr float LatticeArcDamage = 60.f;   // ... damage to every foe inside the rectangle the pair spans
}

enum class EUnit : uint8
{
	None, Glowbud, Spitter, Basalt, Spark, Rime, Flare,
	TwinSpitter, Sunlance, Bastion, Hoarfang, VoltSpitter, EmberMortar,
	TwinGlowbud, Thornwall, GlacierWall, CryoTrap, GatlingPrism, Citadel,
	ForkSpitter,
	// second set of base cards
	Gulpvine, Slamstone, Cinderpod, Mistcap, Pebblesling,
	// their fusions
	Fangspitter, Gulpstone, Emberspitter, Magmawall, Mistspitter, Bouldersling, Lavasling, Frostsling, Slamwall, Frostcap,
	// dedicated archetype counters - lane bodies that disarm a movement trick instead of firing
	Tethervine,  // nets a Drifter down out of the air so ground defenders can touch it
	TremorStake, // jolts a Burrower up to the surface before it reaches the keep
	// tier-2 apex fusions: an existing fusion (placed) + a base card (dropped) -> a scaled-up apex
	Prismstorm,  // GatlingPrism + Spark
	AegisKeep,   // Citadel + Spitter
	Pyreburst,   // EmberMortar + Flare
	Permafrost,  // Hoarfang + Rime
	MawKeep,     // Gulpstone + Slamstone
	Whiteout,    // Frostcap + Mistcap
	// second wave of tier-2 apex fusions
	Sunflare,    // Sunlance + Glowbud
	Voltstorm,   // VoltSpitter + Spark
	Magmasling,   // Lavasling + Cinderpod
	SlamKeep,    // Slamwall + Slamstone
	Maweater,    // Fangspitter + Gulpvine
	Permasling,   // Frostsling + Rime
	// third wave of tier-2 apex fusions
	Forkstorm,    // ForkSpitter + Spark
	Boulderstorm, // Bouldersling + Pebblesling
	Thornkeep,    // Thornwall + Basalt
	Mistral,      // Mistspitter + Mistcap
	// fourth wave of tier-2 apex fusions
	Twinstorm,    // TwinSpitter + Spark
	Pyrelance,    // Emberspitter + Flare
	Infernowall,  // Magmawall + Cinderpod
	Glaciermine,  // CryoTrap + Spark
	// fifth wave of tier-2 apex fusions
	Ironclad,     // Bastion + Spitter
	Glacierkeep,  // GlacierWall + Basalt
	Sunwell,      // TwinGlowbud + Glowbud
	Solspire,     // Sunlance + Flare
	// sixth wave of tier-2 apex fusions (second apexes on existing fusions)
	Bulwark,      // Citadel + Basalt
	Blizzard,     // Frostcap + Rime
	Cindermortar, // EmberMortar + Cinderpod
	Prismnova,    // GatlingPrism + Basalt
	// seventh wave of tier-2 apex fusions (second apexes on single-apex fusions)
	Voltbarrier,  // VoltSpitter + Basalt
	Cinderboulder,// Bouldersling + Cinderpod
	Rimestorm,    // Hoarfang + Spark
	Sunhaven,     // TwinGlowbud + Basalt
	// ordered tier-1 pairs: which base is placed first picks the result
	Glowcairn,    // Glowbud (placed) + Basalt
	Beaconrock,   // Basalt (placed) + Glowbud
	Fusebloom,    // Spark (placed) + Flare
	Arcflare,     // Flare (placed) + Spark
	// tier-3 ultimates: one placed apex carried onto another with the Move tool
	Lumenarch,    // Solspire + Sunwell
	Stormlattice, // Voltstorm + Rimestorm
	Aegisfold,    // Bulwark + Ironclad
	Cinderfall,   // Cindermortar + Magmasling
	Hoarveil,     // Blizzard + Whiteout
	Quakespire,   // SlamKeep + Thornkeep
	// ---- Phase 4 (appended; enums are append-only): six tier-1 fusions and two tier-2 triad results
	Frostwick, Embermist, Rimejaw, Skipshard, Slagcairn, Quarrystone,
	Hoarlight, Cinderveil,
	// ---- support base cards (appended): they keep the line standing rather than hitting harder
	Mendmoss,    // knits the eight defenders around it back together
	Chordstone,  // its hum sets the four defenders beside it to a quicker beat
	Gustbell,    // a slow toll that shoves the lane's walkers back a step
	// ---- counter fusions (appended): Tethervine and Tremor Stake lines, gated by the third Facet-shop recipe row
	Snarebolt,   // Tethervine + Spitter: its bolts snag a flier and pull it down
	Netwall,     // Tethervine + Basalt: nets fliers over its own lane and the lane on each side
	Quakesling,  // Tremor Stake + Pebblesling: each landing jolts burrowers up across the 3x3
	Faultfang,   // Tremor Stake (placed) + Slamstone: slams a burrower the moment it surfaces on its tile
	Skyweave,    // triad (Netwall + Mistcap, Spitter beside): a mist that pulls fliers down and stings them
	Riftmortar,  // apex (Quakesling + Cinderpod): a lob that leaves a 2-tile crack no burrower can tunnel past
	// ---- refractors (appended): base cards that fire nothing and reshape the friendly straight bolts crossing their tile
	Splitbend,   // fans a crossing bolt into the lanes above and below
	Ardentbend,  // a crossing bolt hits harder and scorches a little around its hit
	Slowbend,    // a crossing bolt picks up a chill
	// ---- refractor fusions (appended): the first recipes for the support cards
	Mossfan,     // Splitbend + Mendmoss: mends the eight around it and fans crossing bolts
	Kindlechord, // Ardentbend + Chordstone: quickens its four neighbours and fires up crossing bolts
	Rimetoll,    // Slowbend + Gustbell: tolls the lane back and chills crossing bolts
	// ---- triad hybrids (appended): three elements in one tier-2 body, made only by a triad
	Scaldcrag,   // column triad Rime + Cinderpod over a Basalt Block: a steam wall that scalds and slows
	Arcthistle,  // column triad Spark Trap + Mistcap over a Gulpvine: chain bolt, mist and thorns
	Sunforge,    // lane triad Glowbud + Flare beside a Slamstone: glow that also slams biters
	Count
};
// the tier ranges in PrismData::Tier() rely on this order
static_assert(EUnit::Sunhaven < EUnit::Glowcairn && EUnit::Glowcairn < EUnit::Lumenarch
	&& EUnit::Lumenarch < EUnit::Quakespire && EUnit::Quakespire < EUnit::Count, "EUnit tier ranges out of order");
// the Phase 4 block sits after every older range (Tier() names Hoarlight and Cinderveil explicitly)
static_assert(EUnit::Quakespire < EUnit::Frostwick && EUnit::Cinderveil < EUnit::Count, "EUnit Phase 4 block out of order");
static_assert(EUnit::Cinderveil < EUnit::Mendmoss && EUnit::Gustbell < EUnit::Count, "EUnit support block out of order");
// Tier() names Skyweave and Riftmortar explicitly as tier 2; the other four fall to tier 1
static_assert(EUnit::Gustbell < EUnit::Snarebolt && EUnit::Riftmortar < EUnit::Count, "EUnit counter-fusion block out of order");
static_assert(EUnit::Riftmortar < EUnit::Splitbend && EUnit::Rimetoll < EUnit::Count, "EUnit refractor block out of order");
// Tier() names the three triad hybrids explicitly as tier 2
static_assert(EUnit::Rimetoll < EUnit::Scaldcrag && EUnit::Sunforge < EUnit::Count, "EUnit triad-hybrid block out of order");

enum class EEnemy : uint8 { Murkling, Shellback, Skitter, Ironhusk, Brute, Colossus, Flagbearer, Pagehusk, Doorguard, Charger, Imp,
	// movement archetypes - they change how a lane is threatened, not just how tanky it is
	Vaulter,   // vaults the first defender it reaches once, then walks on
	Drifter,   // floats over ground defenders; only lobs, sprays and ice touch it
	Burrower,  // starts under the board, passes the front, surfaces near the keep
	Splitter,  // on death it divides into two fast, weak children - dump one big hit and you make two problems
	Chanter,   // pulses a restoring aura to nearby allies - focus-fire the cluster or drop the Chanter first
	Siphon,    // leeches your glow reserve while it walks the lane - it costs you economy, not just a defender; kill it quickly
	Surge,     // periodically whips itself into a brief frenzy - faster and biting harder for a short window, then settles; time your burst for the lull
	Warden,    // holds a frontal shield that eats straight bolts head-on - flank it with back-bolts or go over it with lobs/sprays
	// ---- Phase 4 (appended): ten Murk foes, each with one distinct mechanic (see BuildEnemies); Gloomwright is placed, never rolled
	Gleamhoarder, Veilshade, Ashwraith, Skein, Gloamer, Stillcrust, Broodmire, Murkbloat, Ebbrise, Gloomwright,
	// ---- content batch (appended): back-row and lane-tricking foes, plus the first water-only foe
	Slingwretch,   // halts near the far end and lobs clots at the rearmost defender in its lane - reach it with lobs and sprays
	Kitewing,      // a flier carrying a Murkling it drops deep in the lane - ground it with a Tethervine before the drop
	Rootgnaw,      // chews the first defender it meets; left alive, it seals that tile so nothing can be placed there
	Brinecrawler,  // water lanes only - swims under the first rafted defender and sinks its raft unless a Tethervine is beside it
	// ---- world bosses (appended): bodies only the BossId table spawns
	Hollowsun,     // a ringed sun-disc with a dark core: eclipses the sky and stills producers
	Lanternwyrm,   // a long lantern-hung serpent: strides to the lane it likes and seals its trail
	Greyshroud,    // a robed column of mist: drags the fog edge toward the Keep
	// ---- content breadth (appended): one foe and one world boss for each of the two new worlds
	Slagmite,      // Emberwaste: a vent flare mends it and hastens it instead of burning it
	Gulfskipper,   // Driftspan: skips across broken causeway columns at a sprint
	Scoriarch,     // Emberwaste world boss: a slag-crowned furnace that wakes the vents
	Spanbreaker,   // Driftspan world boss: a pier-legged hulk that breaks more of the causeway
	// ---- content breadth (appended): the lane-weaving and walk-outward movement family
	Braidwalker,   // weaves between its lane and the next on a fixed rhythm - a chill pins its stride to one lane
	KeepsideDelver,// burrows, surfaces near the Keep, then walks outward toward the spawn side - a Tremor Stake brings it up dazed
	Ferrier,       // lifts the first defender it reaches and sets it down one tile back - walls are too heavy, a filled tile stops it
	// ---- content breadth (appended): the weave-breaking family, foes that attack fusions
	Unweaver,      // picks apart the first fused defender it bites, leaving only that fusion's cheapest ingredient
	Facetleech,    // takes on the tier of the first defender it bites: tougher and harder-biting the finer the fusion
	Shuntcaller,   // swaps the first defender it reaches with the one beside it in the neighbouring lane
	Count };

// Run difficulty - scales enemy durability, pace and wave size (menu-selectable)
enum class EDifficulty : uint8 { Easy, Normal, Veteran, Merciless, Count };

// Run mutator - an optional twist layered on top of the chosen difficulty.
// Expressed purely through the same HP/Speed/Budget multipliers, so it composes
// with difficulty and every existing consumer picks it up for free.
enum class EMutator : uint8 { None, Swarm, Juggernaut, Blitz, Count };

// Ultimate signature: the one rule a tier-3 ultimate has that no lower tier does
enum class EUltSig : uint8 { None, Sunbank, Wardshare, Emberbed, BrittleLane, Aftershock, LatticeArc };

struct FUnitDef
{
	FString Name;
	int32 Cost = 0;
	float Cooldown = 0.f;
	float HP = 300.f;
	// shooting
	float FireInterval = 0.f;
	int32 Bolts = 0;
	float BoltDamage = 0.f;
	float BoltSpacing = 0.15f;
	float SlowSec = 0.f;
	bool bFreezeMeter = false;  // straight ice bolts that fill the enemy's freeze meter
	float SplashRadius = 0.f;
	float SplashDamage = 0.f;
	bool bLobbed = false;
	int32 LobBounces = 0;       // lobbed shell hops on after its first hit
	bool bLobBurst = false;     // lobbed shell bursts into small shells over the 3x3 tiles around the hit
	int32 BackBolts = 0;       // bolts fired backwards when an enemy is behind
	// chain lightning: on a straight bolt's hit, the strike arcs cross-lane to further enemies with falloff
	int32 ChainCount = 0;      // how many further enemies the arc jumps to
	float ChainRange = 0.f;    // tiles (Euclidean, across lanes) each jump can reach
	float ChainFalloff = 0.f;  // each jump deals the previous hit's damage x this
	// producing
	float GlowInterval = 0.f;
	int32 GlowAmount = 0;
	int32 GlowCount = 1;
	float GlowFirst = 6.f;
	int32 GlowJitterSec = 0;    // >0: next drop = interval + whole seconds in [-N, N] (the steady glowbud rhythm);
	                            // 0: next drop = interval x 0.95..1.05 (the looser producer rhythm)
	// walls
	float ContactDps = 0.f;
	bool bSlowBiters = false;
	// traps / bombs
	bool bMine = false;
	bool bBomb = false;
	float ArmTime = 0.f;
	float ArmTimeMax = 0.f;     // if above ArmTime, the arm time is rolled between the two
	float BlastDamage = 0.f;
	int32 BlastRadius = 0;      // 0 = own tile, 1 = 3x3
	float FreezeSec = 0.f;
	float TriggerRange = 0.45f; // tiles in front for a mine to go off
	bool bRowBlast = false;     // bomb hits the whole lane
	// swallowing
	float SwallowRange = 0.f;   // tiles in front
	float ChewTime = 0.f;
	// spray: hits every enemy in range, straight through shields
	float SprayRange = 0.f;
	float SprayDamage = 0.f;
	// wall that slams whoever bites it
	float SlamDamage = 0.f;
	float SlamInterval = 0.f;
	// archetype counters: a lane body that disarms a movement trick as the enemy passes over its tile
	bool bGroundsFliers = false;      // tether/net: drops a Drifter to the ground (clears its flying)
	bool bSurfacesBurrowers = false;  // tremor stake: forces a Burrower up early
	// support (base cards): heal neighbours, quicken neighbours, push the lane back
	float HealDps = 0.f;              // mendmoss: HP/s restored to each defender within HealRadius (never past max)
	int32 HealRadius = 0;             // Chebyshev radius in tiles (1 = the eight around it)
	float CadenceAura = 0.f;          // chordstone: orthogonal neighbours act at this interval multiplier (<1 = quicker)
	float PushTiles = 0.f;            // gustbell: tiles every pushable foe in the lane is shoved back per toll
	float PushInterval = 0.f;         // seconds between tolls
	// counter fusions: the grounding and surfacing tricks carried by a shot, a wider net or a landing
	bool bBoltGrounds = false;        // snarebolt: its straight bolts also strike fliers and ground whatever they hit
	int32 GroundRowReach = 0;         // netwall: with bGroundsFliers, also nets fliers over lanes within this many rows
	bool bLobSurfaces = false;        // quakesling: a landing forces every burrower in the 3x3 around it to the surface
	float SurfaceSlam = 0.f;          // faultfang: with bSurfacesBurrowers, damage dealt to a burrower as it surfaces here
	bool bSprayGrounds = false;       // skyweave: its spray grounds every flier it touches
	float RiftSec = 0.f;              // riftmortar: a landing opens a 2-tile crack for this long; no burrower stays under on it
	// refractors: a friendly straight bolt crossing this tile's centre is reshaped, each effect at most once per bolt
	bool bBendSplit = false;          // splitbend: the bolt fans a copy into the lane above and the lane below (copies never fan again)
	float BendSplitShare = 0.f;       // ... each copy carries this share of the bolt's damage
	float BendDamageMult = 0.f;       // ardentbend: > 0 multiplies the bolt's damage and splash
	float BendBurnRadius = 0.f;       // ... and the bolt scorches at least this far around its hit (tiles)
	float BendBurnShare = 0.f;        // ... for this share of its damage
	float BendSlowSec = 0.f;          // slowbend: the bolt chills what it hits for at least this long
	// ultimate signature (tier 3 only): rule, its name and the player-facing line for the reveal card and Codex
	EUltSig Sig = EUltSig::None;
	FString SigName, SigText;
	// looks
	FLinearColor Color = FLinearColor::White;
	FLinearColor Accent = FLinearColor::White;
	FString Blurb;
};

struct FEnemyDef
{
	FString Name;
	float HP = 200.f;
	float Armor = 0.f;
	float Speed = 0.25f;        // tiles/s
	float BiteDps = 60.f;
	float SmashDamage = 0.f;
	float SmashInterval = 0.f;
	float SummonInterval = 0.f;
	int32 Points = 50;          // wave cost
	int32 Weight = 1000;        // pick weight
	int32 FirstWave = 1;
	float Scale = 1.f;
	FLinearColor Color = FLinearColor::Black;
	FLinearColor ShellColor = FLinearColor::Gray;
	bool bBoss = false;
	bool bWide = false;
	float Shield = 0.f;         // held in front: straight shots hit it first, lobs and sprays go over or through
	float RageSpeed = 0.f;      // speed once the shield is gone (0 = unchanged)
	bool bFlankable = false;    // true: the shield only guards the front, so a back-bolt (Dir<0) punches straight through it
	bool bThrowsImp = false;    // throws an Imp ahead once below half health
	bool bFlag = false;         // carries a wave flag
	// movement archetypes
	bool bVaults = false;       // vaults the first defender it reaches, once; VaultSpeed before the vault, Speed after
	float VaultSpeed = 0.f;     // approach speed before the vault (0 = use Speed for both)
	bool bFlies = false;        // floats over ground defenders - straight bolts miss, lobs/sprays/ice still hit
	bool bBurrows = false;      // tunnels under the board until SurfaceX, untouchable while under
	float SurfaceX = 0.f;       // tiles from the keep where a burrower comes up (0 = PrismConst::BurrowSurfaceX)
	// death split
	int32 SplitCount = 0;       // >0: on death, spawns this many children in the same lane
	EEnemy SplitInto = EEnemy::Imp;  // which enemy the children are (its own SplitCount must be 0 so they don't recurse)
	// heal aura
	float HealDps = 0.f;        // >0: restores this much HP/s to nearby allies (capped at each ally's full HP; never itself)
	float HealRadius = 0.f;     // tiles of forward reach; the aura also spans the lane above and below
	// glow leech
	float DrainDps = 0.f;       // >0: siphons this much of the player's glow reserve per second while on the field (clamped at 0)
	// self-frenzy pulse
	float SurgeInterval = 0.f;  // >0: seconds between the onset of each self-frenzy; 0 disables the behavior
	float SurgeDuration = 0.f;  // seconds each frenzy lasts once it begins
	float SurgeMult = 1.f;      // movement & bite-cadence multiplier applied while frenzied (1 = no change)
	// ---- Phase 4 behaviour fields (all default off; read by later chunks)
	FString Blurb;              // one-line bestiary note
	bool bHoards = false;       // carries glow it drops on death
	float CloakUntil = 0.f;     // >0: unseen by bolts until it walks past this column
	bool bChillProof = false;   // ignores slows
	float ShiftAtX = 0.f;       // >0: changes lane once at this column
	float DimRadius = 0.f;      // >0: dims defenders within this many tiles
	float CalcifySec = 0.f, CalcifyInterval = 0.f;   // >0: hardens for CalcifySec every CalcifyInterval
	EEnemy SummonInto = EEnemy::Murkling;            // what it summons (with SummonInterval)
	int32 SummonCap = 0;        // >0: most summons alive at once
	float DeathBlast = 0.f;     // >0: damage dealt to defenders around it on death
	int32 DeathBlastRadius = 0; // tiles
	float ReviveFrac = 0.f, ReviveDelay = 0.f;       // >0: rises once with this HP fraction after this delay
	bool bMiniBoss = false;
	// ---- content batch
	float LobStopX = 0.f;       // >0: halts at this column (if any defender stands in its lane) and lobs at the rearmost one
	float LobInterval = 0.f, LobDamage = 0.f;
	EEnemy CarryDrop = EEnemy::Count;   // != Count: carries one of these and drops it when it reaches DropAtX (while flying)
	float DropAtX = 0.f, DropToX = 0.f; // the drop happens at DropAtX; the rider lands at column DropToX
	float ChewSec = 0.f, SealSec = 0.f; // >0: chewing the first defender for ChewSec seals that tile for SealSec
	bool bWaterOnly = false;    // only rolled into water lanes (Tidewater rows and boss-flooded rows)
	float RaftSinkFrac = 0.f;   // >0: sinks the first rafted defender it meets for this fraction of its max HP
	// ---- content breadth
	float VentMend = 0.f;       // >0: a vent flare under it heals this fraction of its max HP and hastens it, instead of scorching it
	float GapSpeedMult = 1.f;   // != 1: walk speed multiplier while it crosses a broken causeway column
	float BraidInterval = 0.f;  // >0: Braidwalker - seconds between weaves to the partner lane (paused while chilled, frozen or biting)
	bool bWalksOutward = false; // Keepside Delver: once it surfaces on its own it walks away from the Keep, toward the spawn side
	float FerryMaxHP = 0.f;     // >0: Ferrier - carries the first defender it reaches one tile back, if that defender's table HP is below this
	float UnweaveSec = 0.f;     // >0: Unweaver - seconds of picking at a fused defender before it splits it into its cheapest ingredient
	float LeechSec = 0.f;       // >0: Facetleech - seconds latched on the first defender it bites before it takes on that defender's tier
	float LeechPerTier = 0.f;   // Facetleech: max-HP gain per copied tier (fraction of its max HP); its bite grows by LeechBitePerTier
	float LeechBitePerTier = 0.f;
	float ShuntSec = 0.f;       // >0: Shuntcaller - seconds of calling before it swaps the defender it reached with the next lane's
};

// A run difficulty: multipliers applied to every enemy and to wave size at spawn time.
struct FDifficultyDef
{
	FString Name;
	float HPMult = 1.f;        // enemy HP and armour and shield
	float SpeedMult = 1.f;     // enemy walk/approach speed
	float BudgetMult = 1.f;    // wave budget (how many enemies a wave spends)
	FLinearColor Tint = FLinearColor::White;
	FString Blurb;
	FString LegacyName;        // the pre-Phase-4 name: old Difficulty.txt saves and the --difficulty switch still match it
	float GlowMult = 1.f;      // glow income (CollectMote is the one choke point); start glow is never scaled
	float FacetMult = 1.f;     // replay Facet payouts only; first-clear amounts are never scaled
};

// A run mutator: the same three multipliers, composed on top of the difficulty's.
// None is the identity (all 1.0). Kept separate from FDifficultyDef so the two
// tables stay independent and the composition lives in one place (ActiveDiff).
struct FMutatorDef
{
	FString Name;
	float HPMult = 1.f;
	float SpeedMult = 1.f;
	float BudgetMult = 1.f;
	FString Blurb;
};

struct FRecipe
{
	EUnit A;        // placed defender
	EUnit B;        // dropped card
	EUnit Result;
	bool bOrdered;  // true: A must be the placed one (upgrade path)
	uint8 Gate = 0; // 0 = always open; g > 0 = open only while bit g-1 of the P4 mask is set (PrismData::RecipeOpen)
};

// where a triad's catalyst must stand: Lane = left or right of A in the same lane; Column = above or below A,
// in the next lane up or down, same column
enum class ETriadShape : uint8 { Lane, Column };
// the side of A the catalyst was found on (FindTriad / TriadAt); None = no triad
enum class ETriadSide : uint8 { None, Left, Right, Up, Down };

// A three-way fusion: A placed, B dropped on it while Cat stands next to it as Shape says (Phase 4; gated like recipes)
struct FTriad
{
	EUnit A;
	EUnit B;
	EUnit Cat;
	EUnit Result;
	uint8 Gate;
	ETriadShape Shape = ETriadShape::Lane;
};

// --- Puzzle mode: hand-authored boards with a fixed loadout and a win goal. ---
// A puzzle starts a board pre-stocked with defenders, hands the player a small
// locked card set, and pours a scripted enemy script into the existing Pending
// queue. The board is won when that script and every enemy it spawned are gone
// (FieldClear), and lost by the usual keep breach - no procedural waves run.
struct FPuzzlePlace
{
	int32 Row;      // 0..Rows-1
	int32 Col;      // 0..Cols-1
	EUnit Unit;     // pre-placed defender
};

struct FPuzzleSpawn
{
	float Delay;    // seconds from puzzle start before this enemy appears
	int32 Row;      // lane 0..Rows-1
	EEnemy Type;
};

enum class EBoard : uint8;   // defined with the board rules below; a riddle names the world it is set in

struct FPuzzleDef
{
	FString Name;
	FString Goal;                    // one-line objective shown where the wave text normally is
	float StartGlow = 200.f;         // puzzles hand-tune the economy, so this overrides the mode default
	TArray<int32> Loadout;           // indices into CardUnits() - the only cards the player may use
	TArray<FPuzzlePlace> Preplaced;  // defenders already on the board
	TArray<FPuzzleSpawn> Script;     // the fixed enemy script, enqueued to Pending at start
	FLinearColor Tint = FLinearColor::White;
	FString Blurb;                   // short flavour / hint for the picker
	EBoard Board = EBoard(0);        // world the riddle is set in (0 = Day) (hazards come from that world's defaults)
	TArray<FPuzzlePlace> Answer;     // a known solution, in drop order (self-test riddles_solvable plays it with real drops)
};

// What dropping the selected card on a tile does (PrismData::ResolveCardDrop)
enum class EDrop : uint8 { Place, RankUp, MaxRank, Fuse, NoRecipe };
// the one family trait a Honed defender gains (first match: shooter, wall, producer, spray)
enum class EHoneTrait : uint8 { None, Pierce, Reflect, Mote, Reach };

// ---- Phase 4 cosmetics and the Geode (declared before FMeta, which holds them)
enum class ESkinSrc : uint8 { Facets, Feat, Geode };

struct FSkinDef
{
	FString Id;
	EUnit Unit = EUnit::None;
	FString Name;
	FLinearColor Color = FLinearColor::White, Accent = FLinearColor::White, Trail = FLinearColor::White;
	uint8 Extra = 0;
	ESkinSrc Src = ESkinSrc::Facets;
	int32 Price = 0;
	int32 Key = 0;
};

struct FGeodeSocket
{
	int8 Hue = -1;        // -1 = empty
	int32 GrowthMin = 0;
};

struct FGeode
{
	int64 HighWater = 0;
	FGeodeSocket S[6];
	uint8 HuesHarvested = 0;
	int32 BoonGlow = 0;
	TArray<FGeodeSocket> Queue;       // nodules waiting for a free socket (at most GeodeQueueMax); they do not grow
	TArray<FString> Src;              // ids of the sources that already granted a nodule ("L3", "M3.2", "V10", "T.<id>")
	bool operator==(const FGeode& O) const
	{
		if (HighWater != O.HighWater || HuesHarvested != O.HuesHarvested || BoonGlow != O.BoonGlow || Src != O.Src || Queue.Num() != O.Queue.Num()) return false;
		for (int32 i = 0; i < 6; ++i) if (S[i].Hue != O.S[i].Hue || S[i].GrowthMin != O.S[i].GrowthMin) return false;
		for (int32 i = 0; i < Queue.Num(); ++i) if (Queue[i].Hue != O.Queue[i].Hue || Queue[i].GrowthMin != O.Queue[i].GrowthMin) return false;
		return true;
	}
};

// Facet crests: what a campaign crest asks of a won run
enum class ECrest : uint8 { NoBreach, MaxDefenders, Fusions, Combo, Under, Cards, BackClear, Count };
struct FCrestDef { ECrest Kind = ECrest::NoBreach; int32 Value = 0; };
// the run numbers a crest is judged on (filled by the Director, or by hand in the self-test)
struct FCrestRun
{
	uint8 Breached = 0;        // lane bits a foe reached the pylon on
	int32 PeakDefenders = 0;   // most defenders on the field at once
	int32 Fusions = 0;
	int32 PeakCombo = 0;
	float RunTime = 0.f;       // game seconds
	int32 CardsBrought = 0;
	int32 MaxDefCol = -1;      // furthest column a defender stood on (-1 = none)
};

// Persistent meta progress (Saved/Meta.txt): the Facet currency and the upgrade item shop ranks
struct FMeta
{
	int32 Facets = 0;
	int32 Ranks[3] = { 0, 0, 0 };   // Prism Lens, Quartz Rind, Quickglass: 0..3
	// ---- Phase 4
	uint32 P4Bought = 0;              // P4 mask bits bought outright
	uint64 MurkSeen = 0;              // bit e = EEnemy e met at least once (the Codex Murk page)
	TArray<FString> SkinsOwned;
	TMap<EUnit, FString> SkinSel;
	TMap<int32, uint8> Marks;         // level index -> difficulty bits cleared (bit d = EDifficulty d, lower bits always set too)
	FGeode Geode;
	TMap<int32, uint8> Crests;        // level index -> Facet crests earned (bit i = PrismData::LevelCrests(level)[i], 0..7)
	TMap<int32, int32> Fails;         // level index -> campaign losses since its last win (the defeat debrief's retry offer)
	// ---- batch C: the Daily streak ("daily.*" keys) and the Keepsakes earned ("keep=<id>,<id>")
	int32 DailyLast = 0;              // yyyymmdd of the last Daily won (its first win that day paid)
	int32 DailyStreak = 0;            // consecutive calendar days with a Daily won, ending on DailyLast
	int32 DailyPeak = 0;              // the longest streak ever (the Almanac skin reads it)
	int32 DailyBest = 0;              // best Daily score, and the day it was set on
	int32 DailyBestDate = 0;
	TArray<FString> Keeps;            // Keepsake ids already earned and paid (PrismData::Keepsakes)
	bool bTutorialDone = false;       // the First Light guide was finished or skipped ("tutorial.done=1")
};

// The save-derived counts the skin feats read (PrismData::FeatMet, which reads the Keepsakes table)
struct FFeatInputs
{
	int32 Discovered = 0;            // recipes discovered
	int32 UltDiscovered = 0;         // ultimate (tier-3) recipes discovered
	int32 UltTotal = 0;              // ultimate recipes in the table
	int32 VigilBest = 0;             // best Vigil watch
	uint8 LastLevelMarks = 0;        // difficulty bits cleared on the last campaign level
	int32 DailyPeak = 0;             // longest Daily streak
	int32 CrestsEarned = 0;          // Facet crests earned across the campaign
	uint8 MasteredTabs = 0;          // bit t: every recipe on Codex tab t is at mastery tier 1 or higher
};

// Lifetime records (Saved/Records.txt), folded in once at each run's end; every count only grows
struct FRecords
{
	static constexpr int32 Modes = 6;              // EMode order: Standard, BossRush, Endless, Puzzle, Survival, Trial
	int32 Runs = 0;
	int32 Wins[Modes] = {};
	int32 DailyWins = 0;
	int32 Kills[(int32)EEnemy::Count] = {};        // foes cleared, by kind
	int32 Fuse[4] = {};                            // fusions by result tier (1 basic, 2 apex, 3 ultimate; 0 unused)
	int32 Motes = 0;
	int64 Glow = 0;                                // glow gathered from motes
	int32 Pylons = 0;                              // ward pylons spent
	int32 PlaySeconds = 0;
	int32 BestCombo = 0;
	int32 TotalWins() const { int32 N = 0; for (int32 W : Wins) N += W; return N; }
	int32 TotalKills() const { int32 N = 0; for (int32 K : Kills) N += K; return N; }
	int32 KillKinds() const { int32 N = 0; for (int32 K : Kills) N += K > 0; return N; }
	bool operator==(const FRecords& O) const
	{
		if (Runs != O.Runs || DailyWins != O.DailyWins || Motes != O.Motes || Glow != O.Glow || Pylons != O.Pylons
			|| PlaySeconds != O.PlaySeconds || BestCombo != O.BestCombo) return false;
		for (int32 i = 0; i < Modes; ++i) if (Wins[i] != O.Wins[i]) return false;
		for (int32 i = 0; i < (int32)EEnemy::Count; ++i) if (Kills[i] != O.Kills[i]) return false;
		for (int32 i = 0; i < 4; ++i) if (Fuse[i] != O.Fuse[i]) return false;
		return true;
	}
};

// the run that just ended, as the Keepsake rules read it (filled by the Director, or by hand in the self-test)
struct FKeepRun
{
	bool bEnded = false;      // false: no run (the feat-only check the skins use)
	bool bWon = false;
	uint8 Mode = 0;           // EMode as an int (FRecords::Modes order)
	int32 Level = -1;         // campaign level index, -1 off the campaign
	bool bDaily = false;
	bool bFrontier = false;   // laid out on the wide field (as RecordScore ranks it), not just the title toggle
	bool bBoon = false;       // a boon-assisted retry: earns no level Mark, so no hard-clear Keepsake either
	int32 Watch = 0;          // Vigil watch reached
	int32 Wave = 0;
	int32 Pylons = 0;         // pylons spent this run
	uint8 Diff = 1;           // EDifficulty as an int
	FCrestRun C;
};

// one Keepsake: a lifetime goal with its own rule and a one-time Facet reward
struct FKeepDef
{
	FString Id, Name, Text;   // Text is lower-case so it reads after "Feat: " too
	int32 Reward = 0;         // Facets paid once, when first earned
	int32 FeatKey = -1;       // 0..4: this entry is the rule of the Feat skin with that Key (PrismData::FeatMet)
	TFunction<bool(const FRecords&, const FFeatInputs&, const FKeepRun&)> Met;
};

// Board rules for the campaign (and the --board test flag)
enum class EBoard : uint8 { Day, Night, Water, Fog, Roof,
	Ember,   // Emberwaste (appended): vents flare on a timer and scorch whatever stands on them
	Drift,   // Driftspan (appended): broken causeway columns take no defender, but foes walk across
	Count };

struct FBoardDef
{
	FString Name;
	FString Rule;            // one-line rule shown on the level map
	FLinearColor Tint;       // accent colour for the map and HUD
};

// content breadth: a campaign level's win condition beyond holding every wave (own design)
enum class ELevelGoal : uint8 { Waves, Keep, Fusions, Reliquary, Cap, NoProducers };

struct FLevelDef
{
	FString Name;
	EBoard Board = EBoard::Day;
	int32 Waves = 5;
	float StartGlow = 300.f;
	int32 Slots = 6;         // how many cards the player may bring
	int32 Unlock = -1;       // CardUnits() index granted on first clear, or -1
	FString Blurb;
	int32 BeltId = -1;       // Belts() index: a Shardstream level deals free cards instead of using glow, or -1
	int32 BossId = -1;       // Bosses() index: a rule-changing boss closes the level, or -1
	TArray<EEnemy> NewFoes;  // newer foes this level introduces (mixed into its waves)
	uint8 RecipeGate = 0;    // Phase 4: clearing this level opens P4 mask bit RecipeGate-1 (0 = none)
	EEnemy FinalWaveExtra = EEnemy::Count;   // Phase 4: an extra foe with the last wave (Count = none)
	// content breadth: board hazards; empty = the board's default layout (PrismData::BoardHazards)
	TArray<FIntPoint> Vents;   // Emberwaste: (row, col) vent cells
	TArray<int32> Broken;      // Driftspan: broken causeway columns (whole column, every row)
	// content breadth: the level's objective; Waves = only hold every wave
	ELevelGoal Goal = ELevelGoal::Waves;
	int32 GoalValue = 0;                    // Fusions: the quota; Cap: most defenders at once; NoProducers: bonus starting glow
	FIntPoint GoalTile = FIntPoint(-1, -1); // Reliquary: (row, col) of the tile to guard
};

// ---- Phase 3: board rules, trials, belts and bosses (own design) ----

// A temporary change a boss (or a trial) lays on the board
enum class EBoardRule : uint8 { None, Flood, Seal, Freeze, Lock, Darken, Reverse,
	Eclipse,   // sky motes stop; producers in the ruled rows pause
	Shroud,    // the fog edge moves to Col (whole field from there to the Keep side is hidden)
	Stride };  // the owner boss moves to Row; the tiles it crosses get a 6 s Seal

struct FRuleTile
{
	EBoardRule Rule = EBoardRule::None;
	int32 Row = -1;           // lane, or -1 for the whole board
	int32 Col = -1;           // -1 = the whole row
	float TimeLeft = -1.f;    // < 0 = permanent until lifted
	float Telegraph = 0.f;    // > 0 = still only a warning, no effect yet
	int32 Owner = -1;         // boss enemy index, or -1 for a mode / trial rule
};

enum class ETrialKind : uint8 { Challenge, Curio };
enum class ETrialWin : uint8 { Waves, Timer, Fusions, BossDown, Keep };
enum class ECurio : uint8 { None, Kilnwork, Shiftlight, Wispwalk, Mirrorglass, Weavechain, PylonRelay };

// A Trial: a hand-set challenge board or a Curio mini-game, picked from the Modes hub
struct FTrialDef
{
	FString Id;                       // stable save key, e.g. "t.frostline"; never reorder-sensitive
	FString Name;
	FString Blurb;
	ETrialKind Kind = ETrialKind::Challenge;
	EBoard Board = EBoard::Day;
	int32 FieldCols = 9;
	ETrialWin Win = ETrialWin::Waves;
	int32 WinValue = 10;              // waves / seconds / fusions
	int32 StartGlow = 500;
	EDifficulty Diff = EDifficulty::Normal;
	TArray<int32> Loadout;            // CardUnits() indices; empty = all
	TArray<EEnemy> Pool;              // empty = the Standard pool
	TArray<EEnemy> NewFoes;           // from {Splitter, Chanter, Siphon, Surge, Warden}
	int32 BossId = -1;                // index into Bosses()
	bool bBelt = false;
	int32 BeltId = -1;
	bool bNoItems = false;
	TArray<FRuleTile> StartRules;     // e.g. Darken the whole board
	ECurio Curio = ECurio::None;      // mini-game hook
	int32 FacetsFirst = 15;
	FLinearColor Tint = FLinearColor::White;
	EUnit Target = EUnit::None;       // Weavechain: the ultimate to raise
	int32 Par = 0;                    // Weavechain: the drop budget
};

// Shardstream: a timed, weighted deal of free cards onto a limited belt
struct FBeltWeight { int32 Card = 0; float W = 1.f; };
struct FBeltDef
{
	int32 Slots = 8;
	float Interval = 6.5f;
	float FirstDelay = 3.f;
	TArray<FBeltWeight> Pool;
	int32 PityCard = 2;               // Basalt Block
	int32 PityAfter = 6;
};

// A rule-changing boss: an existing enemy body with its own HP, tint and phase table
struct FBossPhase
{
	float HPFrac = 0.5f;
	EBoardRule Rule = EBoardRule::None;
	int32 Count = 1;
	float Duration = 10.f;
	float CastTime = 2.f;
	FString Shout;
	// an optional second rule cast in the same breath (e.g. a lock alongside a freeze)
	EBoardRule Rule2 = EBoardRule::None;
	int32 Count2 = 1;
	float Duration2 = 10.f;
};
struct FBossDef
{
	FString Name;
	EEnemy Body = EEnemy::Brute;
	float HP = 9000.f;
	float Speed = 1.f;
	FLinearColor Tint = FLinearColor::White;
	float Scale = 1.f;
	TArray<FBossPhase> Phases;
	TArray<EEnemy> Escort;
};

// Mode progress kept in Saved/Meta.txt next to the Facet lines
struct FModesSave
{
	TSet<FString> TrialsDone;         // FTrialDef::Id of every trial cleared at least once
	int32 SurvBest = 0;               // best Vigil watch reached
	int32 SurvPaid = 0;               // highest Vigil watch already paid out in Facets
};

namespace PrismData
{
	const FBoardDef& Board(EBoard B);
	const TArray<FLevelDef>& Levels();
	// Emberwaste vents and Driftspan broken columns for a board (a level's own layout when it has one).
	// Columns past FieldCols - 2 are dropped, so the spawn edge and the Keep column always stay whole.
	void BoardHazards(EBoard B, const FLevelDef* Level, int32 FieldCols, TArray<FIntPoint>& OutVents, TArray<int32>& OutBroken);
	constexpr int32 ClassicLevels = 18;   // levels 0..17 (the five classic worlds and the Ascent); later levels are the new worlds
	constexpr int32 ClassicBoards = 5;    // EBoard Day..Roof: the Daily and the first map page use only these
	const TArray<int32>& StarterCards();   // CardUnits() indices open before any level is cleared
	// content breadth: level objectives - the short name, the full rule line, and whether a goal bars a unit
	FString GoalName(ELevelGoal G);
	FString GoalText(const FLevelDef& L);
	bool IsProducer(EUnit U);                            // a defender that makes glow on its own (GlowInterval > 0)
	EHoneTrait HoneTrait(EUnit U);                       // the trait a Honed U gains: shooters pierce, walls reflect, producers +1 mote, sprays +1 reach
	const TCHAR* HoneTraitShort(EHoneTrait T);           // "pierce", "reflect", "+1 mote", "+1 reach" (empty for None)
	bool GoalBarsUnit(const FLevelDef& L, EUnit U);      // NoProducers bars every producer, fused or not
	const FUnitDef& Unit(EUnit U);
	const FEnemyDef& Enemy(EEnemy E);
	const FDifficultyDef& Difficulty(EDifficulty D);
	const FMutatorDef& Mutator(EMutator M);
	const TArray<FRecipe>& Recipes();
	const TArray<EUnit>& CardUnits();
	const TArray<FPuzzleDef>& Puzzles();
	const TArray<int32>& PuzzleOrder();   // Puzzles() indices grouped by world (stable within a world), for the pickers
	const TArray<FTrialDef>& Trials();
	const TArray<FBeltDef>& Belts();
	const TArray<FBossDef>& Bosses();
	EUnit FuseResult(EUnit Placed, EUnit Card);
	int32 RecipeIndex(EUnit Placed, EUnit Card);   // index into Recipes() for this ordered/unordered pair, or -1
	// The P4 mask: which gated recipes are open. Set by the Director (cleared levels' RecipeGate bits | bought bits);
	// 0 in tests unless a test sets it. FuseResult and RecipeIndex skip a recipe whose Gate is closed.
	void SetP4Mask(uint32 Mask);
	uint32 P4Mask();
	inline bool RecipeOpen(uint8 Gate, uint32 Mask) { return Gate == 0 || (Gate <= 32 && ((Mask >> (Gate - 1)) & 1u) != 0); }
	// matches a difficulty's Name or LegacyName, case-insensitively (Difficulty.txt and --difficulty)
	bool ParseDifficulty(const FString& Text, EDifficulty& Out);
	// 0 = base card, 1 = fusion, 2 = apex, 3 = ultimate, -1 = None (by explicit enum ranges, not position)
	int32 Tier(EUnit U);
	// the glow a defender really costs on the field: a card's own Cost; a fusion result the sum of its first
	// route's ingredients (recursively, a triad's catalyst included) plus the ultimate fee (an ultimate's Cost)
	int32 EffectiveCost(EUnit U);
	// content breadth: the ingredient an Unweaver leaves of fused U - the cheapest input (by EffectiveCost, then the
	// lower table HP) of U's first route, the same route EffectiveCost reads; None for a base card or None
	EUnit UnweaveInput(EUnit U);
	// the same for one Codex entry's own route (Idx in the Codex index space); OutA/OutB/OutCat/OutFee are the parts
	int32 CodexEffectiveCost(int32 Idx, int32& OutA, int32& OutB, int32& OutCat, int32& OutFee);
	// single-target damage per second on paper (bolts + spray per FireInterval, slam per SlamInterval, contact);
	// 0 for producers, bombs and mines
	float PaperDps(EUnit U);
	// what a card drop does on a tile holding Placed at Level; OutRecipe = index into Recipes() for Fuse, else -1.
	// A same-unit drop fuses when a self-recipe exists (Spitter+Spitter), unless bForceRank (Shift) asks for a rank-up.
	EDrop ResolveCardDrop(EUnit Placed, int32 Level, EUnit Card, bool bForceRank, int32& OutRecipe);
	FString RecipeKey(int32 RecipeIdx);            // "Glowbud+Basalt Block>Glowcairn", or "" when out of range
	int32 RecipeFromKey(const FString& Key);       // inverse of RecipeKey, or -1
	int32 WaysTotal(EUnit Result);                 // how many recipes and triads make Result
	// Phase 4 triads, in their own table so the pairwise recipetable checks stay meaningful
	const TArray<FTriad>& Triads();
	// the open triad for Card dropped on Placed, or -1. Left / Right are the units beside it in the lane, Up / Down
	// the units in the same column one lane up / down (None off the board); a Lane triad looks only left and right,
	// a Column triad only up and down. OutSide says where the catalyst stands (None when there is no triad).
	int32 FindTriad(EUnit Placed, EUnit Card, EUnit Left, EUnit Right, EUnit Up, EUnit Down, ETriadSide& OutSide);
	FString TriadKey(int32 TriadIdx);              // "Glowbud+Mistcap+Rime Prism>Hoarlight", or "" when out of range
	// the Codex index space: [0, Recipes) are pair recipes, [Recipes, Recipes + Triads) are triads
	int32 CodexCount();
	EUnit CodexResult(int32 Idx);
	uint8 CodexGate(int32 Idx);
	int32 GateLevel(uint8 Gate);                   // the level index whose RecipeGate is Gate, or -1 (a shop gate)
	FString GateLockText(uint8 Gate);              // "Locked: clear Day 12" / "Locked: Facet shop"
	const TCHAR* CardKeyLabel(int32 CardIdx);      // number-key badge for card i, "" past the end
	constexpr int32 NumCardKeys = 19;              // card hotkeys 1-9 0 - = Backspace [ ] \ ; ' , (labels and controller keys both assert it)
	// Saved/Discovered.csv: "#v2", then one RecipeKey per fused recipe. A legacy file (no header) lists result names
	// and credits only the FIRST recipe for each, so alternate routes start unfused. Fused is resized to Recipes().Num().
	FString SerializeDiscovered(const TArray<bool>& Fused);
	void ParseDiscovered(const TArray<FString>& Lines, TArray<bool>& Fused);
	// maps unit names from before the -sling rename onto today's names (Discovered.csv migration)
	FString MigrateUnitNames(const FString& Line);
	// the same file with fused triads appended as TriadKey lines (older builds ignore keys they do not know)
	FString SerializeDiscovered(const TArray<bool>& Fused, const TArray<bool>& TriadFused);
	void ParseDiscoveredTriads(const TArray<FString>& Lines, TArray<bool>& TriadFused);
	// v3 adds recipe mastery and clues: "#v3", then "Key|fusions|clue" for every Codex entry (RecipeKey / TriadKey) with
	// a count or a clue, then "#end". A v2 or legacy file migrates: each fused entry becomes count 1, clue 0.
	// Counts / Clues are resized to CodexCount().
	FString SerializeCodexV3(const TArray<int32>& Counts, const TArray<uint8>& Clues);
	void ParseCodexV3(const TArray<FString>& Lines, TArray<int32>& Counts, TArray<uint8>& Clues);
	bool DiscoveredFileOk(const FString& Txt);     // load validator: a v3 file must end with "#end"; older files must not be empty
	constexpr int32 MasteryAt[3] = { 5, 15, 40 };  // fusions of one recipe for mastery tiers 1, 2, 3
	int32 MasteryTier(int32 Fusions);              // 0..3
	constexpr int32 MaxClue = 2;                   // a hidden recipe's clues: 0 one ingredient, 1 both, 2 the result too
	int32 FacetsForClear(int32 LevelIdx, bool bFirst);
	// ---- Facet crests: three optional goals per campaign level, each paid once (CrestFacets) the first time it is met.
	// The table sits beside Levels() and is keyed by level index, so no level field changes.
	constexpr int32 CrestsPerLevel = 3;
	constexpr int32 CrestFacets = 3;                                 // Facets for each newly earned crest
	constexpr int32 CrestMilestones[3] = { 9, 27, 54 };             // total crests that grow a Geode nodule ("C9", "C27", "C54")
	const TArray<FCrestDef>& LevelCrests(int32 Level);             // empty past the table
	int32 CrestTotal();                                              // crests across every level
	bool CrestMet(const FCrestDef& C, const FCrestRun& R);         // judged at the win
	bool CrestBroken(const FCrestDef& C, const FCrestRun& R);      // a hold-type crest already lost mid-run (the HUD dims it)
	FString CrestText(const FCrestDef& C);                          // "Fuse 2 times"
	FString CrestShort(const FCrestDef& C, const FCrestRun& R);    // the in-run pip label: "Fuse 1/2"
	uint8 CrestBits(int32 Level, const FCrestRun& R);               // the crests this run meets
	// the cards that answer a foe's trick (card indices into CardUnits), for the defeat debrief; empty when none does
	TArray<int32> FoeCounters(EEnemy Type);
	FString SerializeMeta(const FMeta& M);
	bool ParseMeta(const FString& Text, FMeta& Out);   // true if any known key was read; unknown keys ignored, values clamped
	// the mode lines of Meta.txt ("trials=<id>,<id>", "surv.best=", "surv.paid="); ParseMeta ignores them, and
	// ParseModes ignores every other line, so the two share one file and stay readable by older builds
	FString SerializeModes(const FModesSave& M);
	bool ParseModes(const FString& Text, FModesSave& Out);   // true if any mode key was read
	// the Facet Shop: three upgrade items, each with ranks 0..ItemMaxRank bought for Facets
	constexpr int32 NumItems = 3;
	constexpr int32 ItemMaxRank = 3;
	int32 ShopCost(int32 Rank);                    // Facets to go from Rank to Rank+1 (20 / 50 / 100), or -1 at max
	const TCHAR* ItemName(int32 Item);             // Prism Lens, Quartz Rind, Quickglass
	const TCHAR* ItemEffect(int32 Item);           // one line: what a charge does to a defender
	const TCHAR* ItemShort(int32 Item);            // Lens, Rind, Quickglass (messages and hints)
	// would item k change a defender of type T? The Lens needs some damage, Quickglass some timer; the Rind fits all
	bool ItemApplies(int32 Item, EUnit T);
	// ---- the Geode: 6 sockets (2 rows x 3), nodules of 6 hues growing Nodule -> Druse -> Spar -> Crown in real minutes
	constexpr int32 GeodeSockets = 6;
	constexpr int32 GeodeHues = 6;
	constexpr int32 GeodeQueueMax = 6;
	constexpr int32 GeodeMaxGrowth = 720;          // minutes; Crown
	constexpr int64 GeodeClockCap = 43200;         // seconds of real time credited at most per advance (12h)
	constexpr int32 GeodeTemperMin = 20;           // minutes a won run adds to every occupied socket
	constexpr int32 GeodeBoonGlow = 50;            // start glow the next eligible run gets after a harvest
	int32 GeodeStage(int32 GrowthMin);             // 0 Nodule <120, 1 Druse <360, 2 Spar <720, 3 Crown
	int32 GeodeStageStart(int32 Stage);            // minutes at which Stage begins (0 / 120 / 360 / 720)
	const TCHAR* GeodeStageName(int32 Stage);
	const TCHAR* GeodeHueName(int32 Hue);          // Lumen, Ember, Rime, Volt, Basalt, Murkglass
	FLinearColor GeodeHueColor(int32 Hue);
	// does socket i have an orthogonal neighbour (same row left/right, or i +- 3) of the same hue?
	bool GeodeResonant(const FGeode& G, int32 Socket);
	// High-water-mark clock: the first call only sets HighWater; a later Now credits min(Now - HighWater, 12h) and
	// moves HighWater up; a Now at or below HighWater (a clock rollback) credits nothing and leaves HighWater alone.
	// Every occupied socket grows by (credit minutes + TemperMin), x5/4 when resonant, capped at Crown. Returns the minutes.
	int32 GeodeAdvance(FGeode& G, int64 Now, int32 TemperMin);
	// a new nodule from source SrcId (each id grants once): first empty socket, else the queue; when both are full
	// nothing is added and the source stays unspent, so it can grant again later
	bool GeodeAddNodule(FGeode& G, int32 Hue, const FString& SrcId);
	// harvest a Crown: pays 12 Facets (+4 resonant), marks the hue harvested (bNewHue on the first time: that hue's
	// Geode skin unlocks), sets the start-glow boon, empties the socket and pulls the queue head into it
	bool GeodeHarvest(FGeode& G, int32 Socket, int32& OutFacets, bool& bNewHue);
	// swap socket i with the queue head (an empty socket just takes it); false when the queue is empty
	bool GeodeSwap(FGeode& G, int32 Socket);
	bool GeodeHueOwned(const FGeode& G, int32 Hue);   // the E2 rule for a Geode skin: its hue was harvested once
	bool GeodeAnyCrown(const FGeode& G);
	// ---- skins (spec E): 17 cosmetic looks on 13 defenders. They only recolour the art; FUnitDef is never written
	const TArray<FSkinDef>& Skins();
	const FSkinDef* SkinById(const FString& Id);
	const TArray<EUnit>& SkinUnits();              // the 14 units that have skins (the E1 table), in table order
	void SkinsFor(EUnit U, TArray<const FSkinDef*>& Out);   // that unit's skins in table order (at most 2)
	// feat 0: 20 recipes discovered; 1: Vigil best watch >= 20; 2: last campaign level cleared on Shatterpoint or
	// higher; 3: every ultimate recipe discovered; 4: a 30-day Daily streak. Each is the rule of the Keepsake with
	// that FeatKey, so a skin and its Keepsake can never disagree
	bool FeatMet(int32 Key, const FFeatInputs& In);
	const TCHAR* FeatText(int32 Key);              // "discover 20 recipes" ... (the Keepsake's Text)
	// the E2 rule: Facet skins by purchase, Feat skins by FeatMet, Geode skins by a harvested hue (bReveal: all)
	bool SkinOwned(const FSkinDef& S, const TArray<FString>& Bought, const FGeode& G, const FFeatInputs& In, bool bReveal = false);
	void PruneSkinSel(FMeta& M, const FFeatInputs& In);   // drop every selection of a skin that is not owned
	// ---- batch C: the Daily's streak and payout. A Daily's first win on a day pays DailyBaseFacets + min(streak, 7);
	// the streak grows when the last win was the day before, else restarts at 1; at 3, 7, 14 and 30 days it grows a
	// Geode nodule from source "D<yyyymmdd>" (each day grants once). Returns the Facets paid (0: already won today)
	constexpr int32 DailyBaseFacets = 8;
	constexpr int32 DailyStreakCap = 7;
	constexpr int32 DailyMilestones[4] = { 3, 7, 14, 30 };
	int32 DailyWin(FMeta& M, int32 Today, bool& bOutMilestone);
	int32 DailyStreakNow(const FMeta& M, int32 Today);   // the streak still alive today (0 once a day was missed)
	int32 DailyPrevDay(int32 Day);                        // the calendar day before yyyymmdd (0 when malformed)
	// ---- batch C: lifetime records and the Keepsakes ledger
	FString SerializeRecords(const FRecords& R);
	bool ParseRecords(const FString& Text, FRecords& Out);   // true if any known key was read; values clamped, unknown keys ignored
	const TArray<FKeepDef>& Keepsakes();                    // the ledger, in display order (33 entries)
	const FKeepDef* KeepsakeById(const FString& Id);
}
