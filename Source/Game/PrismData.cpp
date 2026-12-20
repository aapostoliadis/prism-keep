#include "PrismData.h"

// Numbers marked "orig" come from the owner's copy of the original game's data assets
// (PlantDataAsset / ZombieDataAsset, read through PlantDataManager.Init 0x180722b30 and
// ZombieDataManager.LoadData 0x18072e4a0). Everything else is estimated - see MECHANICS.md.

namespace
{
	TArray<FUnitDef> BuildUnits()
	{
		TArray<FUnitDef> T;
		T.SetNum((int32)EUnit::Count);
		auto U = [&T](EUnit E) -> FUnitDef& { return T[(int32)E]; };

		// base cards: cost / recharge / HP / damage / fire interval are orig
		{ FUnitDef& D = U(EUnit::Glowbud); D.Name = TEXT("Glowbud"); D.Cost = 50; D.Cooldown = 7.5f; D.HP = 300;
		  D.GlowInterval = 25; D.GlowAmount = 25; D.GlowFirst = 6;
		  D.Color = FLinearColor(1.0f, 0.72f, 0.12f); D.Accent = FLinearColor(0.15f, 0.45f, 0.2f); D.Blurb = TEXT("+25 glow every 25 s"); }
		{ FUnitDef& D = U(EUnit::Spitter); D.Name = TEXT("Shard Spitter"); D.Cost = 100; D.Cooldown = 7.5f; D.HP = 300;
		  D.FireInterval = 1.5f; D.Bolts = 1; D.BoltDamage = 20;
		  D.Color = FLinearColor(0.08f, 0.78f, 0.95f); D.Accent = FLinearColor(0.2f, 0.25f, 0.35f); D.Blurb = TEXT("20 dmg bolt every 1.5 s"); }
		{ FUnitDef& D = U(EUnit::Basalt); D.Name = TEXT("Basalt Block"); D.Cost = 50; D.Cooldown = 30; D.HP = 4000;
		  D.Color = FLinearColor(0.26f, 0.22f, 0.25f); D.Accent = FLinearColor(0.5f, 0.45f, 0.5f); D.Blurb = TEXT("4000 HP wall"); }
		{ FUnitDef& D = U(EUnit::Spark); D.Name = TEXT("Spark Trap"); D.Cost = 25; D.Cooldown = 30; D.HP = 300;
		  D.bMine = true; D.ArmTime = 14; D.ArmTimeMax = 16; D.BlastDamage = 1800; D.BlastRadius = 0;
		  D.Color = FLinearColor(0.85f, 0.4f, 1.0f); D.Accent = FLinearColor(0.3f, 0.25f, 0.3f); D.Blurb = TEXT("Arms in 14-16 s, 1800 dmg"); }
		{ FUnitDef& D = U(EUnit::Rime); D.Name = TEXT("Rime Prism"); D.Cost = 75; D.Cooldown = 50; D.HP = 300;
		  D.bBomb = true; D.ArmTime = 1.0f; D.BlastDamage = PrismConst::FreezeHitDamage; D.BlastRadius = PrismConst::Rows; D.FreezeSec = 4;
		  D.Color = FLinearColor(0.62f, 0.86f, 1.0f); D.Accent = FLinearColor(0.25f, 0.4f, 0.6f); D.Blurb = TEXT("Freezes every enemy"); }
		{ FUnitDef& D = U(EUnit::Flare); D.Name = TEXT("Flare Bloom"); D.Cost = 150; D.Cooldown = 50; D.HP = 300;
		  D.bBomb = true; D.ArmTime = 1.0f; D.BlastDamage = 1800; D.BlastRadius = 1;
		  D.Color = FLinearColor(1.0f, 0.32f, 0.08f); D.Accent = FLinearColor(1.0f, 0.8f, 0.2f); D.Blurb = TEXT("Bursts: 1800 dmg 3x3"); }

		// fused units: HP / damage / interval are orig for the matching recipe result
		{ FUnitDef& D = U(EUnit::TwinSpitter); D.Name = TEXT("Twin Spitter"); D.HP = 300;
		  D.FireInterval = 1.5f; D.Bolts = 2; D.BoltDamage = 20; D.BoltSpacing = 0.15f;
		  D.Color = FLinearColor(0.04f, 0.62f, 0.78f); D.Accent = FLinearColor(0.2f, 0.25f, 0.35f); D.Blurb = TEXT("2 bolts per volley"); }
		{ FUnitDef& D = U(EUnit::ForkSpitter); D.Name = TEXT("Fork Spitter"); D.HP = 300;
		  D.FireInterval = 1.5f; D.Bolts = 1; D.BoltDamage = 20; D.BackBolts = 2; D.BoltSpacing = 0.15f;
		  D.Color = FLinearColor(0.1f, 0.7f, 0.62f); D.Accent = FLinearColor(0.2f, 0.25f, 0.35f); D.Blurb = TEXT("Shoots ahead and 2 behind"); }
		{ FUnitDef& D = U(EUnit::Sunlance); D.Name = TEXT("Sunlance"); D.HP = 300;
		  D.FireInterval = 1.5f; D.Bolts = 1; D.BoltDamage = 30; D.GlowInterval = 25; D.GlowAmount = 25; D.GlowFirst = 6; D.GlowJitterSec = 2;
		  D.Color = FLinearColor(1.0f, 0.85f, 0.3f); D.Accent = FLinearColor(0.08f, 0.78f, 0.95f); D.Blurb = TEXT("30 dmg bolt, +25 glow / 25 s"); }
		{ FUnitDef& D = U(EUnit::Bastion); D.Name = TEXT("Bastion"); D.HP = 4000;
		  D.FireInterval = 1.5f; D.Bolts = 1; D.BoltDamage = 20;
		  D.Color = FLinearColor(0.3f, 0.26f, 0.3f); D.Accent = FLinearColor(0.08f, 0.78f, 0.95f); D.Blurb = TEXT("4000 HP wall that shoots"); }
		{ FUnitDef& D = U(EUnit::Hoarfang); D.Name = TEXT("Hoarfang"); D.HP = 300;
		  D.FireInterval = 1.5f; D.Bolts = 1; D.BoltDamage = 20; D.SlowSec = PrismConst::SlowSeconds; D.bFreezeMeter = true;
		  D.Color = FLinearColor(0.8f, 0.96f, 1.0f); D.Accent = FLinearColor(0.08f, 0.6f, 0.95f); D.Blurb = TEXT("20 dmg slowing bolt"); }
		{ FUnitDef& D = U(EUnit::VoltSpitter); D.Name = TEXT("Volt Spitter"); D.HP = 300;
		  D.FireInterval = 1.5f; D.Bolts = 1; D.BoltDamage = 30; D.SplashRadius = 0.7f; D.SplashDamage = 30;
		  D.Color = FLinearColor(0.58f, 0.28f, 1.0f); D.Accent = FLinearColor(0.08f, 0.78f, 0.95f); D.Blurb = TEXT("30 dmg bolts that burst"); }
		{ FUnitDef& D = U(EUnit::EmberMortar); D.Name = TEXT("Ember Mortar"); D.HP = 300;
		  D.FireInterval = 1.5f; D.Bolts = 1; D.BoltDamage = 40; D.SplashRadius = 0.8f; D.SplashDamage = 40; D.bLobbed = true;
		  D.Color = FLinearColor(0.92f, 0.45f, 0.12f); D.Accent = FLinearColor(0.3f, 0.2f, 0.18f); D.Blurb = TEXT("Lobbed 40 dmg splash"); }
		{ FUnitDef& D = U(EUnit::TwinGlowbud); D.Name = TEXT("Twin Glowbud"); D.HP = 300;
		  D.GlowInterval = 20; D.GlowAmount = 25; D.GlowCount = 2; D.GlowFirst = 6;
		  D.Color = FLinearColor(1.0f, 0.58f, 0.08f); D.Accent = FLinearColor(0.15f, 0.45f, 0.2f); D.Blurb = TEXT("+50 glow every 20 s"); }
		{ FUnitDef& D = U(EUnit::Thornwall); D.Name = TEXT("Thornwall"); D.HP = 4000; D.ContactDps = 20;
		  D.Color = FLinearColor(0.3f, 0.24f, 0.2f); D.Accent = FLinearColor(0.85f, 0.4f, 1.0f); D.Blurb = TEXT("Biters take 20 dmg/s"); }
		{ FUnitDef& D = U(EUnit::GlacierWall); D.Name = TEXT("Glacier Wall"); D.HP = 4000; D.bSlowBiters = true;
		  D.Color = FLinearColor(0.55f, 0.76f, 0.92f); D.Accent = FLinearColor(0.85f, 0.95f, 1.0f); D.Blurb = TEXT("4000 HP, slows biters"); }
		{ FUnitDef& D = U(EUnit::CryoTrap); D.Name = TEXT("Cryo Trap"); D.HP = 300;
		  D.bMine = true; D.ArmTime = 14; D.ArmTimeMax = 16; D.BlastDamage = 1800; D.BlastRadius = 1; D.FreezeSec = 4;   // arm: IceMine.Awake 0x1804e0f40; freeze: <Freeze>d__9.MoveNext 0x1804f4550 -> Zombie.SetFreeze(4.0) 0x1807108d0
		  D.Color = FLinearColor(0.3f, 0.62f, 1.0f); D.Accent = FLinearColor(0.85f, 0.95f, 1.0f); D.Blurb = TEXT("1800 dmg, freezes 3x3"); }
		{ FUnitDef& D = U(EUnit::GatlingPrism); D.Name = TEXT("Gatling Prism"); D.HP = 300;
		  D.FireInterval = 1.5f; D.Bolts = 4; D.BoltDamage = 20; D.BoltSpacing = 0.12f;
		  D.Color = FLinearColor(0.0f, 0.92f, 0.7f); D.Accent = FLinearColor(0.2f, 0.25f, 0.35f); D.Blurb = TEXT("4 bolts per volley"); }
		{ FUnitDef& D = U(EUnit::Citadel); D.Name = TEXT("Citadel"); D.HP = 8000;
		  D.FireInterval = 1.5f; D.Bolts = 2; D.BoltDamage = 20;
		  D.Color = FLinearColor(0.36f, 0.33f, 0.42f); D.Accent = FLinearColor(0.08f, 0.78f, 0.95f); D.Blurb = TEXT("8000 HP, 2 bolts"); }

		// second set of base cards: cost / recharge / HP / damage / interval / ranges are orig (chew time estimated)
		// swallow reach: Chomper..ctor 0x180523420 sets ChompRange 2.0 units = 1.48 tiles
		{ FUnitDef& D = U(EUnit::Gulpvine); D.Name = TEXT("Gulpvine"); D.Cost = 150; D.Cooldown = 7.5f; D.HP = 300;
		  D.SwallowRange = 1.48f; D.ChewTime = 42;
		  D.Color = FLinearColor(0.55f, 0.12f, 0.5f); D.Accent = FLinearColor(0.2f, 0.55f, 0.18f); D.Blurb = TEXT("Swallows an enemy whole, then chews"); }
		{ FUnitDef& D = U(EUnit::Slamstone); D.Name = TEXT("Slamstone"); D.Cost = 50; D.Cooldown = 30; D.HP = 300;
		  D.bMine = true; D.ArmTime = 0; D.TriggerRange = 1.11f; D.BlastDamage = 1800;   // Squash.get_Range 0x18057e7c0: 3.0 x 3.0 unit box, half = 1.5 units = 1.11 tiles
		  D.Color = FLinearColor(0.42f, 0.5f, 0.3f); D.Accent = FLinearColor(0.3f, 0.28f, 0.26f); D.Blurb = TEXT("Leaps on the first enemy near, 1800 dmg"); }
		{ FUnitDef& D = U(EUnit::Cinderpod); D.Name = TEXT("Cinderpod"); D.Cost = 125; D.Cooldown = 50; D.HP = 300;
		  D.bBomb = true; D.ArmTime = 1.0f; D.BlastDamage = 1800; D.bRowBlast = true;
		  D.Color = FLinearColor(0.95f, 0.15f, 0.05f); D.Accent = FLinearColor(0.2f, 0.45f, 0.12f); D.Blurb = TEXT("Burns the whole lane, 1800 dmg"); }
		{ FUnitDef& D = U(EUnit::Mistcap); D.Name = TEXT("Mistcap"); D.Cost = 75; D.Cooldown = 7.5f; D.HP = 300;
		  D.FireInterval = 1.5f; D.SprayRange = 5.19f; D.SprayDamage = 20;   // FumeShroom..ctor 0x1805d6120: range 7.0 units = 5.19 tiles
		  D.Color = FLinearColor(0.5f, 0.3f, 0.75f); D.Accent = FLinearColor(0.85f, 0.8f, 0.7f); D.Blurb = TEXT("Mist 20 dmg, 5 tiles, through shields"); }
		{ FUnitDef& D = U(EUnit::Pebblepult); D.Name = TEXT("Pebblepult"); D.Cost = 100; D.Cooldown = 7.5f; D.HP = 300;
		  // Bullet_cabbage.HitZombie 0x180b01650: the shell hurts only the enemy it hits (no splash)
		  D.FireInterval = 3.0f; D.Bolts = 1; D.BoltDamage = 40; D.bLobbed = true;
		  D.Color = FLinearColor(0.35f, 0.6f, 0.25f); D.Accent = FLinearColor(0.45f, 0.4f, 0.36f); D.Blurb = TEXT("Lobs 40 dmg over shields"); }

		// their fusions (orig numbers; chew time of Fangspitter and contact damage of Magmawall estimated)
		{ FUnitDef& D = U(EUnit::Fangspitter); D.Name = TEXT("Fangspitter"); D.HP = 300;
		  D.FireInterval = 3.0f; D.Bolts = 1; D.BoltDamage = 80; D.SwallowRange = 1.48f; D.ChewTime = 20;   // PeaChomper..ctor -> Chomper..ctor
		  D.Color = FLinearColor(0.6f, 0.15f, 0.55f); D.Accent = FLinearColor(0.08f, 0.78f, 0.95f); D.Blurb = TEXT("80 dmg bolt, swallows when close"); }
		{ FUnitDef& D = U(EUnit::Gulpstone); D.Name = TEXT("Gulpstone"); D.HP = 4000;
		  D.SwallowRange = 1.48f; D.ChewTime = 42;   // NutChomper..ctor -> Chomper..ctor
		  D.Color = FLinearColor(0.32f, 0.26f, 0.3f); D.Accent = FLinearColor(0.55f, 0.12f, 0.5f); D.Blurb = TEXT("4000 HP wall that swallows"); }
		{ FUnitDef& D = U(EUnit::Emberspitter); D.Name = TEXT("Emberspitter"); D.HP = 300;
		  D.FireInterval = 1.5f; D.Bolts = 1; D.BoltDamage = 30;
		  D.Color = FLinearColor(0.95f, 0.3f, 0.06f); D.Accent = FLinearColor(0.2f, 0.25f, 0.35f); D.Blurb = TEXT("30 dmg fire bolt"); }
		{ FUnitDef& D = U(EUnit::Magmawall); D.Name = TEXT("Magmawall"); D.HP = 4000; D.ContactDps = 40;
		  D.Color = FLinearColor(0.3f, 0.12f, 0.08f); D.Accent = FLinearColor(1.0f, 0.4f, 0.05f); D.Blurb = TEXT("4000 HP, burns biters 40/s"); }
		{ FUnitDef& D = U(EUnit::Mistspitter); D.Name = TEXT("Mistspitter"); D.HP = 300;
		  D.FireInterval = 1.5f; D.Bolts = 1; D.BoltDamage = 20; D.SprayRange = 4.f; D.SprayDamage = 20;
		  D.Color = FLinearColor(0.35f, 0.45f, 0.85f); D.Accent = FLinearColor(0.85f, 0.8f, 0.7f); D.Blurb = TEXT("Bolt plus piercing mist"); }
		{ FUnitDef& D = U(EUnit::Boulderpult); D.Name = TEXT("Boulderpult"); D.HP = 300;
		  // Bullet_peaCabbage.HitZombie 0x180422760: no splash; after its first hit the shell bounces on once
		  D.FireInterval = 1.5f; D.Bolts = 1; D.BoltDamage = 40; D.bLobbed = true; D.LobBounces = PrismConst::LobBounces;
		  D.Color = FLinearColor(0.2f, 0.62f, 0.55f); D.Accent = FLinearColor(0.45f, 0.4f, 0.36f); D.Blurb = TEXT("Lobs 40 dmg that bounces on"); }
		{ FUnitDef& D = U(EUnit::Lavapult); D.Name = TEXT("Lavapult"); D.HP = 300;
		  // Bullet_cabbage_fire.HitZombie 0x180b02080: full damage to the hit enemy, then 9 small shells over the 3x3 tiles
		  D.FireInterval = 3.0f; D.Bolts = 1; D.BoltDamage = 60; D.bLobbed = true; D.bLobBurst = true;
		  D.Color = FLinearColor(0.85f, 0.25f, 0.06f); D.Accent = FLinearColor(0.3f, 0.2f, 0.18f); D.Blurb = TEXT("60 dmg shell bursts over 3x3 tiles"); }
		{ FUnitDef& D = U(EUnit::Frostpult); D.Name = TEXT("Frostpult"); D.HP = 300;
		  D.FireInterval = 3.0f; D.Bolts = 1; D.BoltDamage = 40; D.bLobbed = true; D.SplashRadius = 0.3f; D.SplashDamage = 40; D.SlowSec = PrismConst::SlowSeconds;
		  D.Color = FLinearColor(0.6f, 0.85f, 1.0f); D.Accent = FLinearColor(0.45f, 0.4f, 0.36f); D.Blurb = TEXT("Lobs 40 dmg ice, slows"); }
		{ FUnitDef& D = U(EUnit::Slamwall); D.Name = TEXT("Slamwall"); D.HP = 4000;
		  D.SlamDamage = 160; D.SlamInterval = 2.0f;
		  D.Color = FLinearColor(0.38f, 0.42f, 0.28f); D.Accent = FLinearColor(0.5f, 0.45f, 0.5f); D.Blurb = TEXT("4000 HP, slams biters 160"); }
		{ FUnitDef& D = U(EUnit::Frostcap); D.Name = TEXT("Frostcap"); D.HP = 300;
		  D.FireInterval = 1.5f; D.SprayRange = 5.19f; D.SprayDamage = 40; D.SlowSec = PrismConst::SlowSeconds;   // IceFumeShroom..ctor = FumeShroom..ctor
		  D.Color = FLinearColor(0.55f, 0.75f, 1.0f); D.Accent = FLinearColor(0.85f, 0.95f, 1.0f); D.Blurb = TEXT("Freezing mist 40 dmg, slows"); }

		// dedicated archetype counters (own design): lane bodies that disarm a movement trick as the
		// enemy passes over, then block it like a wall. They do not fire - the counter IS the body.
		{ FUnitDef& D = U(EUnit::Tethervine); D.Name = TEXT("Tethervine"); D.Cost = 100; D.Cooldown = 15; D.HP = 900;
		  D.bGroundsFliers = true;
		  D.Color = FLinearColor(0.2f, 0.55f, 0.24f); D.Accent = FLinearColor(0.75f, 0.95f, 0.4f); D.Blurb = TEXT("Nets a Drifter down to the ground, then blocks it"); }
		{ FUnitDef& D = U(EUnit::TremorStake); D.Name = TEXT("Tremor Stake"); D.Cost = 75; D.Cooldown = 15; D.HP = 700;
		  D.bSurfacesBurrowers = true;
		  D.Color = FLinearColor(0.45f, 0.32f, 0.2f); D.Accent = FLinearColor(0.85f, 0.6f, 0.3f); D.Blurb = TEXT("Jolts a Burrower up to the surface, then blocks it"); }

		// tier-2 apex fusions (own design): fuse a tier-1 fusion (placed) with a base card (dropped) to push
		// the thinnest branches of the tree one tier higher. Each reuses an already-wired field shape, scaled up.
		{ FUnitDef& D = U(EUnit::Prismstorm); D.Name = TEXT("Prismstorm"); D.HP = 300;   // GatlingPrism + Spark
		  D.FireInterval = 1.0f; D.Bolts = 6; D.BoltDamage = 25; D.BoltSpacing = 0.1f;
		  D.Color = FLinearColor(0.4f, 0.95f, 0.85f); D.Accent = FLinearColor(0.85f, 0.4f, 1.0f); D.Blurb = TEXT("6 bolts per volley, every 1s"); }
		{ FUnitDef& D = U(EUnit::AegisKeep); D.Name = TEXT("Aegis Keep"); D.HP = 12000;   // Citadel + Spitter
		  D.FireInterval = 1.3f; D.Bolts = 4; D.BoltDamage = 25;
		  D.Color = FLinearColor(0.5f, 0.47f, 0.58f); D.Accent = FLinearColor(0.08f, 0.78f, 0.95f); D.Blurb = TEXT("12000 HP fortress, 4 bolts"); }
		{ FUnitDef& D = U(EUnit::Pyreburst); D.Name = TEXT("Pyreburst"); D.HP = 300;   // EmberMortar + Flare
		  D.FireInterval = 1.3f; D.Bolts = 1; D.BoltDamage = 70; D.SplashRadius = 1.0f; D.SplashDamage = 70; D.bLobbed = true;
		  D.Color = FLinearColor(1.0f, 0.4f, 0.08f); D.Accent = FLinearColor(1.0f, 0.8f, 0.2f); D.Blurb = TEXT("Lobbed 70 dmg splash"); }
		{ FUnitDef& D = U(EUnit::Permafrost); D.Name = TEXT("Permafrost"); D.HP = 300;   // Hoarfang + Rime
		  D.FireInterval = 1.2f; D.Bolts = 2; D.BoltDamage = 30; D.SlowSec = PrismConst::SlowSeconds; D.bFreezeMeter = true;
		  D.Color = FLinearColor(0.7f, 0.9f, 1.0f); D.Accent = FLinearColor(0.08f, 0.6f, 0.95f); D.Blurb = TEXT("2 slowing bolts, builds freeze"); }
		{ FUnitDef& D = U(EUnit::MawKeep); D.Name = TEXT("Maw Keep"); D.HP = 6000;   // Gulpstone + Slamstone
		  D.SwallowRange = 1.6f; D.ChewTime = 30;
		  D.Color = FLinearColor(0.4f, 0.36f, 0.34f); D.Accent = FLinearColor(0.55f, 0.12f, 0.5f); D.Blurb = TEXT("6000 HP wall, swallows faster"); }
		{ FUnitDef& D = U(EUnit::Whiteout); D.Name = TEXT("Whiteout"); D.HP = 300;   // Frostcap + Mistcap
		  D.FireInterval = 1.5f; D.SprayRange = 6.5f; D.SprayDamage = 55; D.SlowSec = PrismConst::SlowSeconds;
		  D.Color = FLinearColor(0.7f, 0.85f, 1.0f); D.Accent = FLinearColor(0.85f, 0.95f, 1.0f); D.Blurb = TEXT("Freezing mist 55 dmg, 6 tiles, slows"); }

		// second wave of tier-2 apex fusions: each scales up its own parent fusion's wired field shape
		{ FUnitDef& D = U(EUnit::Sunflare); D.Name = TEXT("Sunflare"); D.HP = 300;   // Sunlance + Glowbud
		  D.FireInterval = 1.2f; D.Bolts = 1; D.BoltDamage = 50; D.GlowInterval = 20; D.GlowAmount = 40; D.GlowFirst = 6; D.GlowJitterSec = 2;
		  D.Color = FLinearColor(1.0f, 0.95f, 0.5f); D.Accent = FLinearColor(0.2f, 0.88f, 1.0f); D.Blurb = TEXT("Faster sun lance, bigger glow burst"); }
		{ FUnitDef& D = U(EUnit::Voltstorm); D.Name = TEXT("Voltstorm"); D.HP = 300;   // VoltSpitter + Spark
		  D.FireInterval = 1.2f; D.Bolts = 1; D.BoltDamage = 50; D.SplashRadius = 1.0f; D.SplashDamage = 50;
		  D.ChainCount = 3; D.ChainRange = 2.0f; D.ChainFalloff = 0.6f;   // bolt arcs to 3 more enemies, 2 tiles per jump, 60% damage each jump
		  D.Color = FLinearColor(0.72f, 0.45f, 1.0f); D.Accent = FLinearColor(0.2f, 0.88f, 1.0f); D.Blurb = TEXT("Chain-lightning: arcs to 3 more foes, wide splash"); }
		{ FUnitDef& D = U(EUnit::Magmapult); D.Name = TEXT("Magmapult"); D.HP = 300;   // Lavapult + Cinderpod
		  D.FireInterval = 2.5f; D.Bolts = 1; D.BoltDamage = 100; D.bLobbed = true; D.bLobBurst = true;
		  D.Color = FLinearColor(1.0f, 0.4f, 0.12f); D.Accent = FLinearColor(0.45f, 0.3f, 0.26f); D.Blurb = TEXT("Heavier lobbed magma, bursts on impact"); }
		{ FUnitDef& D = U(EUnit::SlamKeep); D.Name = TEXT("Slam Keep"); D.HP = 6000;   // Slamwall + Slamstone
		  D.SlamDamage = 280; D.SlamInterval = 1.6f;
		  D.Color = FLinearColor(0.52f, 0.56f, 0.4f); D.Accent = FLinearColor(0.65f, 0.6f, 0.65f); D.Blurb = TEXT("6000 HP wall, slams harder and faster"); }
		{ FUnitDef& D = U(EUnit::Maweater); D.Name = TEXT("Maweater"); D.HP = 300;   // Fangspitter + Gulpvine
		  D.FireInterval = 2.5f; D.Bolts = 1; D.BoltDamage = 130; D.SwallowRange = 1.6f; D.ChewTime = 16;
		  D.Color = FLinearColor(0.78f, 0.25f, 0.72f); D.Accent = FLinearColor(0.2f, 0.88f, 1.0f); D.Blurb = TEXT("Bigger bite, swallows faster"); }
		{ FUnitDef& D = U(EUnit::Permapult); D.Name = TEXT("Permapult"); D.HP = 300;   // Frostpult + Rime
		  D.FireInterval = 2.5f; D.Bolts = 1; D.BoltDamage = 70; D.bLobbed = true; D.SplashRadius = 0.4f; D.SplashDamage = 70; D.SlowSec = PrismConst::SlowSeconds;
		  D.Color = FLinearColor(0.75f, 0.92f, 1.0f); D.Accent = FLinearColor(0.6f, 0.55f, 0.5f); D.Blurb = TEXT("Heavy lobbed frost splash, slows"); }
		// third wave of tier-2 apex fusions: each scales up its own parent fusion's wired field shape
		{ FUnitDef& D = U(EUnit::Forkstorm); D.Name = TEXT("Forkstorm"); D.HP = 300;   // ForkSpitter + Spark
		  D.FireInterval = 1.0f; D.Bolts = 2; D.BoltDamage = 30; D.BackBolts = 3; D.BoltSpacing = 0.12f;
		  D.Color = FLinearColor(0.2f, 0.9f, 0.78f); D.Accent = FLinearColor(0.85f, 0.4f, 1.0f); D.Blurb = TEXT("2 bolts ahead and 3 behind, fast"); }
		{ FUnitDef& D = U(EUnit::Boulderstorm); D.Name = TEXT("Boulderstorm"); D.HP = 300;   // Boulderpult + Pebblepult
		  D.FireInterval = 1.2f; D.Bolts = 1; D.BoltDamage = 90; D.bLobbed = true; D.LobBounces = PrismConst::LobBounces;
		  D.Color = FLinearColor(0.3f, 0.8f, 0.68f); D.Accent = FLinearColor(0.45f, 0.4f, 0.36f); D.Blurb = TEXT("Lobs 90 dmg that bounces on, fast"); }
		{ FUnitDef& D = U(EUnit::Thornkeep); D.Name = TEXT("Thornkeep"); D.HP = 6000; D.ContactDps = 45;   // Thornwall + Basalt
		  D.Color = FLinearColor(0.4f, 0.3f, 0.24f); D.Accent = FLinearColor(0.85f, 0.4f, 1.0f); D.Blurb = TEXT("6000 HP, biters take 45 dmg/s"); }
		{ FUnitDef& D = U(EUnit::Mistral); D.Name = TEXT("Mistral"); D.HP = 300;   // Mistspitter + Mistcap
		  D.FireInterval = 1.2f; D.Bolts = 1; D.BoltDamage = 40; D.SprayRange = 6.0f; D.SprayDamage = 40;
		  D.Color = FLinearColor(0.5f, 0.6f, 1.0f); D.Accent = FLinearColor(0.85f, 0.8f, 0.7f); D.Blurb = TEXT("Bolt plus longer, stronger piercing mist"); }
		// fourth wave of tier-2 apex fusions: each scales up its own parent fusion's wired field shape
		{ FUnitDef& D = U(EUnit::Twinstorm); D.Name = TEXT("Twinstorm"); D.HP = 300;   // TwinSpitter + Spark
		  D.FireInterval = 1.0f; D.Bolts = 3; D.BoltDamage = 28; D.BoltSpacing = 0.13f;
		  D.Color = FLinearColor(0.1f, 0.78f, 1.0f); D.Accent = FLinearColor(0.85f, 0.4f, 1.0f); D.Blurb = TEXT("3 bolts per volley, fast"); }
		{ FUnitDef& D = U(EUnit::Pyrelance); D.Name = TEXT("Pyrelance"); D.HP = 300;   // Emberspitter + Flare
		  D.FireInterval = 1.0f; D.Bolts = 2; D.BoltDamage = 50;
		  D.Color = FLinearColor(1.0f, 0.42f, 0.1f); D.Accent = FLinearColor(1.0f, 0.85f, 0.3f); D.Blurb = TEXT("2 fire bolts, 50 dmg, fast"); }
		{ FUnitDef& D = U(EUnit::Infernowall); D.Name = TEXT("Infernowall"); D.HP = 6500; D.ContactDps = 75;   // Magmawall + Cinderpod
		  D.Color = FLinearColor(0.4f, 0.14f, 0.08f); D.Accent = FLinearColor(1.0f, 0.4f, 0.05f); D.Blurb = TEXT("6500 HP, burns biters 75/s"); }
		{ FUnitDef& D = U(EUnit::Glaciermine); D.Name = TEXT("Glaciermine"); D.HP = 300;   // CryoTrap + Spark
		  D.bMine = true; D.ArmTime = 10; D.ArmTimeMax = 12; D.BlastDamage = 3000; D.BlastRadius = 2; D.FreezeSec = 7;
		  D.Color = FLinearColor(0.2f, 0.72f, 1.0f); D.Accent = FLinearColor(0.85f, 0.95f, 1.0f); D.Blurb = TEXT("3000 dmg, freezes 5x5 for 7s"); }
		// fifth wave of tier-2 apex fusions: each scales up its own parent fusion's wired field shape
		{ FUnitDef& D = U(EUnit::Ironclad); D.Name = TEXT("Ironclad"); D.HP = 9000;   // Bastion + Spitter
		  D.FireInterval = 1.2f; D.Bolts = 3; D.BoltDamage = 25;
		  D.Color = FLinearColor(0.34f, 0.3f, 0.36f); D.Accent = FLinearColor(0.2f, 0.9f, 1.0f); D.Blurb = TEXT("9000 HP wall, fires 3 bolts"); }
		{ FUnitDef& D = U(EUnit::Glacierkeep); D.Name = TEXT("Glacierkeep"); D.HP = 8000; D.bSlowBiters = true;   // GlacierWall + Basalt
		  D.Color = FLinearColor(0.62f, 0.82f, 0.98f); D.Accent = FLinearColor(0.85f, 0.95f, 1.0f); D.Blurb = TEXT("8000 HP wall, slows biters"); }
		{ FUnitDef& D = U(EUnit::Sunwell); D.Name = TEXT("Sunwell"); D.HP = 300;   // TwinGlowbud + Glowbud
		  D.GlowInterval = 16; D.GlowAmount = 30; D.GlowCount = 3; D.GlowFirst = 6;
		  D.Color = FLinearColor(1.0f, 0.72f, 0.12f); D.Accent = FLinearColor(0.15f, 0.45f, 0.2f); D.Blurb = TEXT("+90 glow every 16 s"); }
		{ FUnitDef& D = U(EUnit::Solspire); D.Name = TEXT("Solspire"); D.HP = 300;   // Sunlance + Flare
		  D.FireInterval = 1.0f; D.Bolts = 1; D.BoltDamage = 70; D.GlowInterval = 25; D.GlowAmount = 25; D.GlowFirst = 6; D.GlowJitterSec = 2;
		  D.Color = FLinearColor(1.0f, 0.62f, 0.18f); D.Accent = FLinearColor(1.0f, 0.85f, 0.3f); D.Blurb = TEXT("70 dmg bolt, +25 glow / 25 s"); }
		// sixth wave of tier-2 apex fusions: each scales up only its own parent fusion's already-wired field shape
		{ FUnitDef& D = U(EUnit::Bulwark); D.Name = TEXT("Bulwark"); D.HP = 16000;   // Citadel + Basalt
		  D.FireInterval = 1.4f; D.Bolts = 2; D.BoltDamage = 30;
		  D.Color = FLinearColor(0.42f, 0.4f, 0.5f); D.Accent = FLinearColor(0.08f, 0.78f, 0.95f); D.Blurb = TEXT("16000 HP fortress, 2 bolts"); }
		{ FUnitDef& D = U(EUnit::Blizzard); D.Name = TEXT("Blizzard"); D.HP = 300;   // Frostcap + Rime
		  D.FireInterval = 1.3f; D.SprayRange = 7.0f; D.SprayDamage = 70; D.SlowSec = PrismConst::SlowSeconds;
		  D.Color = FLinearColor(0.72f, 0.88f, 1.0f); D.Accent = FLinearColor(0.85f, 0.95f, 1.0f); D.Blurb = TEXT("Freezing mist 70 dmg, long range"); }
		{ FUnitDef& D = U(EUnit::Cindermortar); D.Name = TEXT("Cindermortar"); D.HP = 300;   // EmberMortar + Cinderpod
		  D.FireInterval = 1.1f; D.Bolts = 1; D.BoltDamage = 90; D.SplashRadius = 1.2f; D.SplashDamage = 90; D.bLobbed = true;
		  D.Color = FLinearColor(0.85f, 0.3f, 0.06f); D.Accent = FLinearColor(1.0f, 0.7f, 0.2f); D.Blurb = TEXT("Lobbed 90 dmg splash"); }
		{ FUnitDef& D = U(EUnit::Prismnova); D.Name = TEXT("Prismnova"); D.HP = 600;   // GatlingPrism + Basalt: Basalt gives armor, not more fire
		  D.FireInterval = 1.0f; D.Bolts = 6; D.BoltDamage = 25; D.BoltSpacing = 0.1f;
		  D.Color = FLinearColor(0.3f, 1.0f, 0.75f); D.Accent = FLinearColor(0.85f, 0.4f, 1.0f); D.Blurb = TEXT("Armored gatling: 6 bolts, 600 HP"); }
		// seventh wave of tier-2 apex fusions: second apexes on single-apex fusions, each cloning its family's wired field shape
		{ FUnitDef& D = U(EUnit::Voltbarrier); D.Name = TEXT("Voltbarrier"); D.HP = 800;   // VoltSpitter + Basalt: Basalt gives armor, keeps the chain
		  D.FireInterval = 1.4f; D.Bolts = 1; D.BoltDamage = 45; D.SplashRadius = 1.0f; D.SplashDamage = 45;
		  D.ChainCount = 2; D.ChainRange = 2.0f; D.ChainFalloff = 0.6f;   // armored chain: arcs to 2 more foes
		  D.Color = FLinearColor(0.5f, 0.42f, 0.7f); D.Accent = FLinearColor(0.2f, 0.88f, 1.0f); D.Blurb = TEXT("Armored chain-lightning: 800 HP, arcs to 2 foes"); }
		{ FUnitDef& D = U(EUnit::Cinderboulder); D.Name = TEXT("Cinderboulder"); D.HP = 300;   // Boulderpult + Cinderpod: fiery bouncing lob
		  D.FireInterval = 1.3f; D.Bolts = 1; D.BoltDamage = 110; D.bLobbed = true; D.LobBounces = PrismConst::LobBounces; D.SplashRadius = 0.4f; D.SplashDamage = 40;
		  D.Color = FLinearColor(0.85f, 0.4f, 0.16f); D.Accent = FLinearColor(1.0f, 0.65f, 0.2f); D.Blurb = TEXT("Lobs 110 dmg boulder that bounces, splashes fire"); }
		{ FUnitDef& D = U(EUnit::Rimestorm); D.Name = TEXT("Rimestorm"); D.HP = 300;   // Hoarfang + Spark: faster freezing volley
		  D.FireInterval = 1.0f; D.Bolts = 4; D.BoltDamage = 22; D.SlowSec = PrismConst::SlowSeconds; D.bFreezeMeter = true;
		  D.Color = FLinearColor(0.6f, 0.86f, 1.0f); D.Accent = FLinearColor(0.85f, 0.4f, 1.0f); D.Blurb = TEXT("4 slowing bolts per second, builds freeze"); }
		{ FUnitDef& D = U(EUnit::Sunhaven); D.Name = TEXT("Sunhaven"); D.HP = 2200;   // TwinGlowbud + Basalt: armored glow economy
		  D.GlowInterval = 16; D.GlowAmount = 30; D.GlowCount = 3; D.GlowFirst = 6;
		  D.Color = FLinearColor(0.95f, 0.75f, 0.2f); D.Accent = FLinearColor(0.42f, 0.4f, 0.5f); D.Blurb = TEXT("2200 HP glow well: +90 glow every 16 s"); }
		// ordered tier-1 pairs: the same two bases give a different unit depending on which one is placed first
		{ FUnitDef& D = U(EUnit::Glowcairn); D.Name = TEXT("Glowcairn"); D.HP = 2000;   // Glowbud (placed) + Basalt
		  D.GlowInterval = 25; D.GlowAmount = 25; D.GlowFirst = 6;
		  D.Color = FLinearColor(0.88f, 0.66f, 0.2f); D.Accent = FLinearColor(0.36f, 0.32f, 0.36f); D.Blurb = TEXT("Armored glow: 2000 HP, +25 / 25 s"); }
		{ FUnitDef& D = U(EUnit::Beaconrock); D.Name = TEXT("Beaconrock"); D.HP = 5000; D.bSlowBiters = true;   // Basalt (placed) + Glowbud
		  D.Color = FLinearColor(0.4f, 0.34f, 0.3f); D.Accent = FLinearColor(1.0f, 0.8f, 0.3f); D.Blurb = TEXT("5000 HP wall, its glare slows biters"); }
		{ FUnitDef& D = U(EUnit::Fusebloom); D.Name = TEXT("Fusebloom"); D.HP = 300;   // Spark (placed) + Flare
		  D.bMine = true; D.ArmTime = 6; D.ArmTimeMax = 8; D.BlastDamage = 2400; D.BlastRadius = 1;
		  D.Color = FLinearColor(1.0f, 0.42f, 0.55f); D.Accent = FLinearColor(1.0f, 0.85f, 0.3f); D.Blurb = TEXT("Quick-arming mine, 2400 dmg 3x3"); }
		{ FUnitDef& D = U(EUnit::Arcflare); D.Name = TEXT("Arcflare"); D.HP = 300;   // Flare (placed) + Spark
		  D.bBomb = true; D.ArmTime = 1.0f; D.BlastDamage = 900; D.BlastRadius = 2;
		  D.Color = FLinearColor(0.95f, 0.36f, 0.7f); D.Accent = FLinearColor(0.7f, 0.5f, 1.0f); D.Blurb = TEXT("Bursts 900 dmg across 5x5"); }
		// tier-3 ultimates: made by carrying one placed apex onto another with the Move tool.
		// Cost here is NOT a card price (no card makes these): it is the glow fee paid for the ultimate fusion.
		{ FUnitDef& D = U(EUnit::Lumenarch); D.Name = TEXT("Lumenarch"); D.Cost = 300; D.HP = 600;   // Solspire + Sunwell; Cost = fusion fee
		  D.FireInterval = 0.8f; D.Bolts = 1; D.BoltDamage = 90; D.GlowInterval = 16; D.GlowAmount = 30; D.GlowCount = 3; D.GlowFirst = 6; D.GlowJitterSec = 2;
		  D.Color = FLinearColor(1.0f, 0.78f, 0.28f); D.Accent = FLinearColor(1.0f, 0.95f, 0.6f); D.Blurb = TEXT("90 dmg bolts, +90 glow every 16 s"); }
		{ FUnitDef& D = U(EUnit::Stormlattice); D.Name = TEXT("Stormlattice"); D.Cost = 350; D.HP = 600;   // Voltstorm + Rimestorm; Cost = fusion fee
		  D.FireInterval = 1.0f; D.Bolts = 2; D.BoltDamage = 45; D.SplashRadius = 1.0f; D.SplashDamage = 45;
		  D.ChainCount = 4; D.ChainRange = 2.2f; D.ChainFalloff = 0.65f; D.SlowSec = PrismConst::SlowSeconds; D.bFreezeMeter = true;
		  D.Color = FLinearColor(0.5f, 0.7f, 1.0f); D.Accent = FLinearColor(0.85f, 0.95f, 1.0f); D.Blurb = TEXT("Freezing chain storm, arcs to 4 foes"); }
		{ FUnitDef& D = U(EUnit::Aegisfold); D.Name = TEXT("Aegisfold"); D.Cost = 300; D.HP = 24000;   // Bulwark + Ironclad; Cost = fusion fee
		  D.FireInterval = 1.2f; D.Bolts = 4; D.BoltDamage = 30; D.ContactDps = 40;
		  D.Color = FLinearColor(0.5f, 0.48f, 0.6f); D.Accent = FLinearColor(0.3f, 0.95f, 1.0f); D.Blurb = TEXT("24000 HP fortress, 4 bolts, burns biters"); }
		{ FUnitDef& D = U(EUnit::Cinderfall); D.Name = TEXT("Cinderfall"); D.Cost = 300; D.HP = 300;   // Cindermortar + Magmapult; Cost = fusion fee
		  D.FireInterval = 1.0f; D.Bolts = 1; D.bLobbed = true; D.BoltDamage = 150; D.SplashRadius = 1.4f; D.SplashDamage = 150;
		  D.Color = FLinearColor(0.95f, 0.28f, 0.04f); D.Accent = FLinearColor(1.0f, 0.78f, 0.3f); D.Blurb = TEXT("Lobbed 150 dmg, wide splash"); }
		{ FUnitDef& D = U(EUnit::Hoarveil); D.Name = TEXT("Hoarveil"); D.Cost = 300; D.HP = 300;   // Blizzard + Whiteout; Cost = fusion fee
		  D.FireInterval = 1.2f; D.SprayRange = 7.0f; D.SprayDamage = 95; D.SlowSec = PrismConst::SlowSeconds;
		  D.Color = FLinearColor(0.82f, 0.92f, 1.0f); D.Accent = FLinearColor(0.6f, 0.75f, 1.0f); D.Blurb = TEXT("Freezing mist 95 dmg, long range"); }
		{ FUnitDef& D = U(EUnit::Quakespire); D.Name = TEXT("Quakespire"); D.Cost = 250; D.HP = 9000;   // SlamKeep + Thornkeep; Cost = fusion fee
		  D.SlamDamage = 360; D.SlamInterval = 1.4f; D.ContactDps = 50;
		  D.Color = FLinearColor(0.36f, 0.3f, 0.34f); D.Accent = FLinearColor(0.9f, 0.45f, 1.0f); D.Blurb = TEXT("9000 HP, slams 360, thorns 50/s"); }
		return T;
	}

	TArray<FEnemyDef> BuildEnemies()
	{
		// HP / armor / bite / cost / weight / first wave (summon level) are orig; speed and scale are estimated
		TArray<FEnemyDef> T;
		T.SetNum((int32)EEnemy::Count);
		{ FEnemyDef& E = T[(int32)EEnemy::Murkling]; E.Name = TEXT("Murkling"); E.HP = 270; E.Speed = 0.25f; E.BiteDps = 50;
		  E.Points = 50; E.Weight = 4000; E.FirstWave = 1; E.Scale = 1.f;
		  E.Color = FLinearColor(0.26f, 0.08f, 0.32f); }
		{ FEnemyDef& E = T[(int32)EEnemy::Shellback]; E.Name = TEXT("Shellback"); E.HP = 270; E.Armor = 370; E.Speed = 0.25f; E.BiteDps = 50;
		  E.Points = 75; E.Weight = 4000; E.FirstWave = 2; E.Scale = 1.f;
		  E.Color = FLinearColor(0.26f, 0.08f, 0.32f); E.ShellColor = FLinearColor(0.5f, 0.42f, 0.28f); }
		{ FEnemyDef& E = T[(int32)EEnemy::Skitter]; E.Name = TEXT("Skitter"); E.HP = 720; E.Speed = 0.55f; E.BiteDps = 50;
		  E.Points = 100; E.Weight = 2000; E.FirstWave = 2; E.Scale = 0.8f;
		  E.Color = FLinearColor(0.14f, 0.36f, 0.12f); }
		{ FEnemyDef& E = T[(int32)EEnemy::Ironhusk]; E.Name = TEXT("Ironhusk"); E.HP = 270; E.Armor = 1100; E.Speed = 0.22f; E.BiteDps = 50;
		  E.Points = 125; E.Weight = 3000; E.FirstWave = 4; E.Scale = 1.05f;
		  E.Color = FLinearColor(0.26f, 0.08f, 0.32f); E.ShellColor = FLinearColor(0.6f, 0.63f, 0.68f); }
		{ FEnemyDef& E = T[(int32)EEnemy::Brute]; E.Name = TEXT("Brute"); E.HP = 3000; E.Speed = 0.18f; E.BiteDps = 0; E.SmashDamage = 1800; E.SmashInterval = 2.5f;
		  E.Points = 300; E.Weight = 1500; E.FirstWave = 10; E.Scale = 1.6f; E.Color = FLinearColor(0.42f, 0.05f, 0.12f); E.bBoss = true; E.bThrowsImp = true; }
		{ FEnemyDef& E = T[(int32)EEnemy::Flagbearer]; E.Name = TEXT("Flagbearer"); E.HP = 270; E.Speed = 0.3f; E.BiteDps = 50;
		  E.Points = 75; E.Weight = 1000; E.FirstWave = 1; E.Scale = 1.f; E.bFlag = true;
		  E.Color = FLinearColor(0.26f, 0.08f, 0.32f); E.ShellColor = FLinearColor(0.85f, 0.2f, 0.25f); }
		{ FEnemyDef& E = T[(int32)EEnemy::Pagehusk]; E.Name = TEXT("Pagehusk"); E.HP = 270; E.Shield = 200; E.Speed = 0.25f; E.RageSpeed = 0.55f; E.BiteDps = 50;
		  E.Points = 75; E.Weight = 1000; E.FirstWave = 2; E.Scale = 1.f;
		  E.Color = FLinearColor(0.3f, 0.1f, 0.3f); E.ShellColor = FLinearColor(0.9f, 0.86f, 0.74f); }
		{ FEnemyDef& E = T[(int32)EEnemy::Doorguard]; E.Name = TEXT("Doorguard"); E.HP = 270; E.Shield = 1100; E.Speed = 0.22f; E.BiteDps = 50;
		  E.Points = 100; E.Weight = 3500; E.FirstWave = 4; E.Scale = 1.05f;
		  E.Color = FLinearColor(0.26f, 0.08f, 0.32f); E.ShellColor = FLinearColor(0.55f, 0.58f, 0.62f); }
		{ FEnemyDef& E = T[(int32)EEnemy::Charger]; E.Name = TEXT("Charger"); E.HP = 270; E.Armor = 1400; E.Speed = 0.5f; E.BiteDps = 50;
		  E.Points = 175; E.Weight = 2000; E.FirstWave = 7; E.Scale = 1.15f;
		  E.Color = FLinearColor(0.26f, 0.08f, 0.32f); E.ShellColor = FLinearColor(0.75f, 0.12f, 0.12f); }
		{ FEnemyDef& E = T[(int32)EEnemy::Imp]; E.Name = TEXT("Imp"); E.HP = 270; E.Speed = 0.4f; E.BiteDps = 50;
		  E.Points = 50; E.Weight = 1000; E.FirstWave = 10; E.Scale = 0.6f;
		  E.Color = FLinearColor(0.34f, 0.1f, 0.38f); }
		// my own final boss - no counterpart in the original's data
		{ FEnemyDef& E = T[(int32)EEnemy::Colossus]; E.Name = TEXT("Murk Colossus"); E.HP = 24000; E.Speed = 0.09f; E.BiteDps = 0; E.SmashDamage = 99999; E.SmashInterval = 3.0f;
		  E.SummonInterval = 14; E.Points = 0; E.Weight = 0; E.FirstWave = 9999; E.Scale = 3.2f; E.Color = FLinearColor(0.16f, 0.02f, 0.22f); E.bBoss = true; E.bWide = true; }
		// movement archetypes - my own designs; stats tuned to sit alongside the roster above
		{ FEnemyDef& E = T[(int32)EEnemy::Vaulter]; E.Name = TEXT("Vaulter"); E.HP = 500; E.Speed = 0.3f; E.BiteDps = 50;
		  E.bVaults = true; E.VaultSpeed = 0.5f;   // sprints in, vaults the first defender once, then walks on
		  E.Points = 125; E.Weight = 1800; E.FirstWave = 5; E.Scale = 1.f;
		  E.Color = FLinearColor(0.2f, 0.1f, 0.34f); E.ShellColor = FLinearColor(0.78f, 0.74f, 0.52f); }  // pale vaulting pole
		{ FEnemyDef& E = T[(int32)EEnemy::Drifter]; E.Name = TEXT("Drifter"); E.HP = 400; E.Speed = 0.28f; E.BiteDps = 0;
		  E.bFlies = true;   // floats over the ground defenders - only lobs, sprays and ice reach it
		  E.Points = 150; E.Weight = 1500; E.FirstWave = 6; E.Scale = 0.85f;
		  E.Color = FLinearColor(0.42f, 0.3f, 0.6f); E.ShellColor = FLinearColor(0.7f, 0.78f, 0.9f); }  // drifting lift-sack
		{ FEnemyDef& E = T[(int32)EEnemy::Burrower]; E.Name = TEXT("Burrower"); E.HP = 650; E.Speed = 0.3f; E.BiteDps = 50;
		  E.bBurrows = true; E.SurfaceX = 0.f;   // 0 -> PrismConst::BurrowSurfaceX; untouchable until it comes up near the keep
		  E.Points = 150; E.Weight = 1600; E.FirstWave = 7; E.Scale = 0.95f;
		  E.Color = FLinearColor(0.22f, 0.12f, 0.1f); E.ShellColor = FLinearColor(0.34f, 0.26f, 0.18f); }  // thrown-up earth
		{ FEnemyDef& E = T[(int32)EEnemy::Splitter]; E.Name = TEXT("Splitter"); E.HP = 700; E.Speed = 0.26f; E.BiteDps = 50;
		  E.SplitCount = 2; E.SplitInto = EEnemy::Imp;   // bursts into two Imps on death - sustained fire beats one big hit
		  E.Points = 150; E.Weight = 1600; E.FirstWave = 5; E.Scale = 1.1f;
		  E.Color = FLinearColor(0.2f, 0.4f, 0.16f); E.ShellColor = FLinearColor(0.55f, 0.78f, 0.4f); }  // sickly dividing-cell green
		{ FEnemyDef& E = T[(int32)EEnemy::Chanter]; E.Name = TEXT("Chanter"); E.HP = 300; E.Speed = 0.2f; E.BiteDps = 30;
		  E.HealDps = 55.f; E.HealRadius = 2.2f;   // mends nearby allies faster than light fire wears them down - break the cluster or drop the Chanter first
		  E.Points = 175; E.Weight = 1500; E.FirstWave = 6; E.Scale = 1.0f;
		  E.Color = FLinearColor(0.78f, 0.55f, 0.98f); E.ShellColor = FLinearColor(0.44f, 0.3f, 0.62f); }  // votive amethyst, lit from within
		{ FEnemyDef& E = T[(int32)EEnemy::Siphon]; E.Name = TEXT("Siphon"); E.HP = 260; E.Speed = 0.22f; E.BiteDps = 24;
		  E.DrainDps = 12.f;   // leeches ~7 glow every 0.6s pulse while on the field - a steady tax that rewards killing it fast over tanking it
		  E.Points = 160; E.Weight = 1400; E.FirstWave = 5; E.Scale = 1.0f;
		  E.Color = FLinearColor(0.1f, 0.4f, 0.42f); E.ShellColor = FLinearColor(0.95f, 0.78f, 0.32f); }  // dark leech-teal body with a greedy amber maw
		{ FEnemyDef& E = T[(int32)EEnemy::Surge]; E.Name = TEXT("Surge"); E.HP = 280; E.Speed = 0.2f; E.BiteDps = 22;
		  E.SurgeInterval = 4.f; E.SurgeDuration = 1.2f; E.SurgeMult = 2.1f;   // every 4s it frenzies for 1.2s at ~2.1x pace - burst it during the calm, not the flare
		  E.Points = 165; E.Weight = 1500; E.FirstWave = 5; E.Scale = 1.0f;
		  E.Color = FLinearColor(0.5f, 0.12f, 0.1f); E.ShellColor = FLinearColor(1.0f, 0.46f, 0.12f); }  // smoldering ember-red hide that flares molten when it frenzies
		{ FEnemyDef& E = T[(int32)EEnemy::Warden]; E.Name = TEXT("Warden"); E.HP = 240; E.Shield = 650; E.Speed = 0.2f; E.RageSpeed = 0.42f; E.BiteDps = 40;
		  E.bFlankable = true;   // the shield only covers its front - straight bolts from the lane die on it, but a back-bolt (Dir<0) flanks it and lobs/sprays clear it entirely
		  E.Points = 180; E.Weight = 1700; E.FirstWave = 6; E.Scale = 1.05f;
		  E.Color = FLinearColor(0.12f, 0.16f, 0.26f); E.ShellColor = FLinearColor(0.42f, 0.54f, 0.74f); }  // cold slate body behind a burnished cobalt wall
		return T;
	}

	TArray<FRecipe> BuildRecipes()
	{
		// the original registers its pairs unordered (MixData.AddRecipe 0x1804e3120, called from MixData.FirstMix 0x1804e31a0)
		return {
			{ EUnit::Spitter, EUnit::Spitter, EUnit::TwinSpitter, false },
			{ EUnit::TwinSpitter, EUnit::Spitter, EUnit::ForkSpitter, false },
			{ EUnit::ForkSpitter, EUnit::Spitter, EUnit::GatlingPrism, false },
			{ EUnit::Spitter, EUnit::Glowbud, EUnit::Sunlance, false },
			{ EUnit::Spitter, EUnit::Basalt, EUnit::Bastion, false },
			{ EUnit::Spitter, EUnit::Rime, EUnit::Hoarfang, false },
			{ EUnit::Spitter, EUnit::Spark, EUnit::VoltSpitter, false },
			{ EUnit::Spitter, EUnit::Flare, EUnit::EmberMortar, false },
			{ EUnit::Basalt, EUnit::Spark, EUnit::Thornwall, false },
			{ EUnit::Basalt, EUnit::Rime, EUnit::GlacierWall, false },
			{ EUnit::Spark, EUnit::Rime, EUnit::CryoTrap, false },
			{ EUnit::Spitter, EUnit::Gulpvine, EUnit::Fangspitter, false },
			{ EUnit::Basalt, EUnit::Gulpvine, EUnit::Gulpstone, false },
			{ EUnit::Spitter, EUnit::Cinderpod, EUnit::Emberspitter, false },
			{ EUnit::Basalt, EUnit::Cinderpod, EUnit::Magmawall, false },
			{ EUnit::Spitter, EUnit::Mistcap, EUnit::Mistspitter, false },
			{ EUnit::Spitter, EUnit::Pebblepult, EUnit::Boulderpult, false },
			{ EUnit::Cinderpod, EUnit::Pebblepult, EUnit::Lavapult, false },
			{ EUnit::Rime, EUnit::Pebblepult, EUnit::Frostpult, false },
			{ EUnit::Basalt, EUnit::Slamstone, EUnit::Slamwall, false },
			{ EUnit::Rime, EUnit::Mistcap, EUnit::Frostcap, false },
			// my own additions - the original has no matching pair
			{ EUnit::Glowbud, EUnit::Glowbud, EUnit::TwinGlowbud, false },
			{ EUnit::Bastion, EUnit::Basalt, EUnit::Citadel, false },
			// ordered pairs: placing order picks the result (each pair unused in both orders before)
			{ EUnit::Glowbud, EUnit::Basalt, EUnit::Glowcairn, true },
			{ EUnit::Basalt, EUnit::Glowbud, EUnit::Beaconrock, true },
			{ EUnit::Spark, EUnit::Flare, EUnit::Fusebloom, true },
			{ EUnit::Flare, EUnit::Spark, EUnit::Arcflare, true },
			// alternates: a second route to an existing apex
			{ EUnit::CryoTrap, EUnit::Rime, EUnit::Glaciermine, false },
			{ EUnit::Bastion, EUnit::Spark, EUnit::Thornkeep, false },
			{ EUnit::Mistspitter, EUnit::Rime, EUnit::Whiteout, false },
			{ EUnit::Boulderpult, EUnit::Flare, EUnit::Magmapult, false },
			{ EUnit::TwinGlowbud, EUnit::Spitter, EUnit::Sunflare, false },
			{ EUnit::Gulpstone, EUnit::Spitter, EUnit::Maweater, false },
			// tier-2 apex fusions: a tier-1 fusion (placed) + a base card (dropped) -> a scaled-up apex
			{ EUnit::GatlingPrism, EUnit::Spark, EUnit::Prismstorm, false },
			{ EUnit::Citadel, EUnit::Spitter, EUnit::AegisKeep, false },
			{ EUnit::EmberMortar, EUnit::Flare, EUnit::Pyreburst, false },
			{ EUnit::Hoarfang, EUnit::Rime, EUnit::Permafrost, false },
			{ EUnit::Gulpstone, EUnit::Slamstone, EUnit::MawKeep, false },
			{ EUnit::Frostcap, EUnit::Mistcap, EUnit::Whiteout, false },
			// second wave of tier-2 apex fusions
			{ EUnit::Sunlance, EUnit::Glowbud, EUnit::Sunflare, false },
			{ EUnit::VoltSpitter, EUnit::Spark, EUnit::Voltstorm, false },
			{ EUnit::Lavapult, EUnit::Cinderpod, EUnit::Magmapult, false },
			{ EUnit::Slamwall, EUnit::Slamstone, EUnit::SlamKeep, false },
			{ EUnit::Fangspitter, EUnit::Gulpvine, EUnit::Maweater, false },
			{ EUnit::Frostpult, EUnit::Rime, EUnit::Permapult, false },
			// third wave of tier-2 apex fusions
			{ EUnit::ForkSpitter, EUnit::Spark, EUnit::Forkstorm, false },
			{ EUnit::Boulderpult, EUnit::Pebblepult, EUnit::Boulderstorm, false },
			{ EUnit::Thornwall, EUnit::Basalt, EUnit::Thornkeep, false },
			{ EUnit::Mistspitter, EUnit::Mistcap, EUnit::Mistral, false },
			// fourth wave of tier-2 apex fusions
			{ EUnit::TwinSpitter, EUnit::Spark, EUnit::Twinstorm, false },
			{ EUnit::Emberspitter, EUnit::Flare, EUnit::Pyrelance, false },
			{ EUnit::Magmawall, EUnit::Cinderpod, EUnit::Infernowall, false },
			{ EUnit::CryoTrap, EUnit::Spark, EUnit::Glaciermine, false },
			// fifth wave of tier-2 apex fusions
			{ EUnit::Bastion, EUnit::Spitter, EUnit::Ironclad, false },
			{ EUnit::GlacierWall, EUnit::Basalt, EUnit::Glacierkeep, false },
			{ EUnit::TwinGlowbud, EUnit::Glowbud, EUnit::Sunwell, false },
			{ EUnit::Sunlance, EUnit::Flare, EUnit::Solspire, false },
			// sixth wave of tier-2 apex fusions (second apexes on existing fusions)
			{ EUnit::Citadel, EUnit::Basalt, EUnit::Bulwark, false },
			{ EUnit::Frostcap, EUnit::Rime, EUnit::Blizzard, false },
			{ EUnit::EmberMortar, EUnit::Cinderpod, EUnit::Cindermortar, false },
			{ EUnit::GatlingPrism, EUnit::Basalt, EUnit::Prismnova, false },
			// seventh wave of tier-2 apex fusions (second apexes on single-apex fusions)
			{ EUnit::VoltSpitter, EUnit::Basalt, EUnit::Voltbarrier, false },
			{ EUnit::Boulderpult, EUnit::Cinderpod, EUnit::Cinderboulder, false },
			{ EUnit::Hoarfang, EUnit::Spark, EUnit::Rimestorm, false },
			{ EUnit::TwinGlowbud, EUnit::Basalt, EUnit::Sunhaven, false },
			// tier-3 ultimates: apex + apex, carried with the Move tool (either one may be the carried one)
			{ EUnit::Solspire, EUnit::Sunwell, EUnit::Lumenarch, false },
			{ EUnit::Voltstorm, EUnit::Rimestorm, EUnit::Stormlattice, false },
			{ EUnit::Bulwark, EUnit::Ironclad, EUnit::Aegisfold, false },
			{ EUnit::Cindermortar, EUnit::Magmapult, EUnit::Cinderfall, false },
			{ EUnit::Blizzard, EUnit::Whiteout, EUnit::Hoarveil, false },
			{ EUnit::SlamKeep, EUnit::Thornkeep, EUnit::Quakespire, false },
		};
	}

	TArray<FDifficultyDef> BuildDifficulties()
	{
		// my own balance knobs - scale enemy durability, pace and wave size at spawn time
		TArray<FDifficultyDef> T;
		T.SetNum((int32)EDifficulty::Count);
		{ FDifficultyDef& D = T[(int32)EDifficulty::Easy];      D.Name = TEXT("Easy");
		  D.HPMult = 0.7f;  D.SpeedMult = 0.85f; D.BudgetMult = 0.75f; D.Tint = FLinearColor(0.5f, 0.85f, 0.6f);
		  D.Blurb = TEXT("Softer Murk, slower waves. A gentle run."); }
		{ FDifficultyDef& D = T[(int32)EDifficulty::Normal];    D.Name = TEXT("Normal");
		  D.HPMult = 1.f;   D.SpeedMult = 1.f;   D.BudgetMult = 1.f;   D.Tint = FLinearColor(0.85f, 0.85f, 0.9f);
		  D.Blurb = TEXT("The roster as tuned. The intended fight."); }
		{ FDifficultyDef& D = T[(int32)EDifficulty::Veteran];   D.Name = TEXT("Veteran");
		  D.HPMult = 1.4f;  D.SpeedMult = 1.1f;  D.BudgetMult = 1.25f; D.Tint = FLinearColor(0.95f, 0.72f, 0.3f);
		  D.Blurb = TEXT("Tougher, faster, fuller waves. Earn it."); }
		{ FDifficultyDef& D = T[(int32)EDifficulty::Merciless]; D.Name = TEXT("Merciless");
		  D.HPMult = 2.f;   D.SpeedMult = 1.25f; D.BudgetMult = 1.6f;  D.Tint = FLinearColor(0.95f, 0.3f, 0.3f);
		  D.Blurb = TEXT("Double health, relentless swarms. No mercy."); }
		return T;
	}

	TArray<FMutatorDef> BuildMutators()
	{
		// Optional run twists. Each is a budget/HP/speed reshaping that composes
		// on top of the chosen difficulty - no new systems, just a different fight.
		TArray<FMutatorDef> T;
		T.SetNum((int32)EMutator::Count);
		{ FMutatorDef& M = T[(int32)EMutator::None];       M.Name = TEXT("None");
		  M.HPMult = 1.f;   M.SpeedMult = 1.f;   M.BudgetMult = 1.f;
		  M.Blurb = TEXT("No modifier. The run as tuned."); }
		{ FMutatorDef& M = T[(int32)EMutator::Swarm];      M.Name = TEXT("Swarm");
		  M.HPMult = 0.65f; M.SpeedMult = 1.f;   M.BudgetMult = 1.6f;
		  M.Blurb = TEXT("Far more Murk at low health. Thin them fast."); }
		{ FMutatorDef& M = T[(int32)EMutator::Juggernaut]; M.Name = TEXT("Juggernaut");
		  M.HPMult = 1.9f;  M.SpeedMult = 0.9f;  M.BudgetMult = 0.7f;
		  M.Blurb = TEXT("Fewer foes, each a wall. Focus your fire."); }
		{ FMutatorDef& M = T[(int32)EMutator::Blitz];      M.Name = TEXT("Blitz");
		  M.HPMult = 0.9f;  M.SpeedMult = 1.35f; M.BudgetMult = 1.15f;
		  M.Blurb = TEXT("Everything comes quicker. Keep walls ready."); }
		return T;
	}

	// Loadout indices match CardUnits() order:
	// 0 Glowbud 1 Spitter 2 Basalt 3 Spark 4 Rime 5 Flare 6 Gulpvine 7 Slamstone 8 Cinderpod 9 Mistcap 10 Pebblepult
	// 11 Tethervine 12 TremorStake
	TArray<FPuzzleDef> BuildPuzzles()
	{
		// Hand-authored boards. Each one is a fixed problem: a set start economy, a
		// locked loadout, a few defenders already down, and a scripted enemy run.
		TArray<FPuzzleDef> T;

		{
			// Teaching board: meet the Murk with a wall and a spitter behind it.
			FPuzzleDef P;
			P.Name = TEXT("First Light");
			P.Goal = TEXT("Clear the Murk");
			P.StartGlow = 250.f;
			P.Tint = FLinearColor(0.55f, 0.8f, 0.95f);
			P.Blurb = TEXT("A wall holds; a spitter clears. Learn the line.");
			P.Loadout = { 0, 1, 2 };                       // Glowbud, Spitter, Basalt
			P.Preplaced = { {1, 0, EUnit::Glowbud}, {3, 0, EUnit::Glowbud} };
			P.Script = {
				{ 1.5f, 2, EEnemy::Murkling }, { 4.f, 3, EEnemy::Murkling },
				{ 7.f, 1, EEnemy::Skitter },  { 9.5f, 4, EEnemy::Murkling },
				{ 12.f, 2, EEnemy::Murkling }, { 15.f, 3, EEnemy::Murkling },
			};
			// Balance (one wall to learn): a single Skitter (720 HP) in row 1 is the
			// one lane that outlasts a lone spitter, so it is the one lane that needs a
			// Basalt in front. Every other lane is Murklings a spitter clears on its
			// own. The earlier second Skitter demanded a second wall and over-taxed a
			// first board, so it is now a Murkling.
			T.Add(P);
		}

		{
			// Vaulter solo intro: meet a Vaulter on its own before it is ever mixed
			// into a crowd. It vaults the first defender in its lane exactly once, so
			// a lone wall is not enough - the lesson is to stack a second body behind
			// the wall while a spitter chips it down.
			FPuzzleDef P;
			P.Name = TEXT("First Vault");
			P.Goal = TEXT("Meet the Vaulter");
			P.StartGlow = 300.f;
			P.Tint = FLinearColor(0.95f, 0.72f, 0.3f);
			P.Blurb = TEXT("It hops one defender, once. Stack a second behind it.");
			P.Loadout = { 0, 1, 2 };                       // Glowbud, Spitter, Basalt
			P.Preplaced = { {2, 0, EUnit::Glowbud}, {3, 0, EUnit::Glowbud} };
			P.Script = {
				{ 2.f, 2, EEnemy::Vaulter }, { 11.f, 3, EEnemy::Vaulter },
				{ 22.f, 2, EEnemy::Vaulter },
			};
			// Balance (one archetype, one lane at a time): three Vaulters (500 HP, no
			// escort) arrive ~9-11s apart in just two lanes, so the vault is met in
			// isolation with nothing else to read. 300 glow plus two pre-placed
			// Glowbuds seats a wall and a spitter in each live lane and affords the
			// second body the vault forces you to learn - no slack for anything more.
			T.Add(P);
		}

		{
			// Vaulter board: one wall per lane is already down - the first vault is
			// free, so the player must stack a second defender to actually stop them.
			FPuzzleDef P;
			P.Name = TEXT("Over the Wall");
			P.Goal = TEXT("Stop the Vaulters");
			P.StartGlow = 350.f;
			P.Tint = FLinearColor(0.95f, 0.72f, 0.3f);
			P.Blurb = TEXT("One wall is vaulted free. Double up behind it.");
			P.Loadout = { 0, 1, 2 };                       // Glowbud, Spitter, Basalt
			P.Preplaced = {
				{1, 3, EUnit::Basalt}, {2, 3, EUnit::Basalt},
				{3, 3, EUnit::Basalt}, {4, 3, EUnit::Basalt},
				{0, 0, EUnit::Glowbud}, {5, 0, EUnit::Glowbud},
			};
			P.Script = {
				{ 2.f, 2, EEnemy::Vaulter }, { 6.f, 1, EEnemy::Murkling },
				{ 10.f, 3, EEnemy::Vaulter }, { 14.f, 4, EEnemy::Murkling },
				{ 16.f, 2, EEnemy::Vaulter }, { 24.f, 3, EEnemy::Vaulter },
			};
			// Balance (doubling under a 30s wall cooldown): Basalt costs a 30s cooldown,
			// so a 15s board affords at most two fresh walls. The two vaulter lanes
			// (rows 2 and 3) are therefore staggered ~8s apart, so one extra Basalt at
			// t0 (row 2) and a second at t30 (row 3) each land before that lane's
			// vaulter clears the pre-placed wall. Rows 1 and 4 are lone Murklings a
			// spitter drops before they reach the wall - no second wall needed. The
			// old script put four simultaneous vaulter lanes behind a 30s cooldown,
			// which could not be doubled in time. Start glow 300 -> 350 to seat four
			// spitters plus the two extra Basalts on the tight side.
			T.Add(P);
		}

		{
			// Drifter solo intro with its dedicated counter: a Drifter floats over
			// ground defenders and does no bite, so a straight shooter can never touch
			// it - until a Tethervine nets it down. Grounded, it is just a walker the
			// vine's own body then blocks while the spitter behind it picks it off.
			FPuzzleDef P;
			P.Name = TEXT("Tethered");
			P.Goal = TEXT("Net the Drifters down");
			P.StartGlow = 350.f;
			P.Tint = FLinearColor(0.4f, 0.85f, 0.55f);
			P.Blurb = TEXT("A Tethervine drops a Drifter to the ground. Shoot it there.");
			P.Loadout = { 11, 1, 0 };                      // Tethervine, Spitter, Glowbud
			P.Preplaced = { {1, 0, EUnit::Glowbud}, {3, 0, EUnit::Glowbud}, {4, 0, EUnit::Glowbud} };
			P.Script = {
				{ 2.f, 2, EEnemy::Drifter }, { 9.f, 3, EEnemy::Drifter },
				{ 18.f, 2, EEnemy::Drifter }, { 25.f, 3, EEnemy::Drifter },
			};
			// Balance (the counter is the whole lesson): a Drifter is 400 HP with
			// BiteDps 0, so once a Tethervine (100 glow, 15s cooldown) placed in front
			// grounds it, it parks harmlessly against the vine and a lone 20-dmg spitter
			// behind clears it with time to spare - it cannot even hurry the stake down,
			// which is the point. Two lanes, Drifters ~7-9s apart, so one vine plus a
			// spitter per lane wins; 350 glow seats both vines and two spitters and
			// leans on three pre-placed Glowbuds for the rest.
			T.Add(P);
		}

		{
			// Burrower solo intro with its dedicated counter: a Burrower tunnels under
			// the lane untouchable and surfaces right at the keep - unless a Tremor
			// Stake jolts it up early. Surfaced out near mid-board it is a plain walker
			// the stake's body blocks and your shooters have the whole lane to drop.
			FPuzzleDef P;
			P.Name = TEXT("Tremor Line");
			P.Goal = TEXT("Stake the Burrowers up");
			P.StartGlow = 350.f;
			P.Tint = FLinearColor(0.85f, 0.6f, 0.3f);
			P.Blurb = TEXT("A Tremor Stake forces a Burrower up early. Then gun it down.");
			P.Loadout = { 12, 1, 7 };                      // TremorStake, Spitter, Slamstone
			P.Preplaced = { {1, 0, EUnit::Glowbud}, {2, 0, EUnit::Glowbud}, {4, 0, EUnit::Glowbud} };
			P.Script = {
				{ 2.f, 2, EEnemy::Burrower }, { 12.f, 3, EEnemy::Burrower },
				{ 24.f, 2, EEnemy::Burrower },
			};
			// Balance (surface it early, then kill it): a Burrower is 650 HP and only
			// targetable above ground, so a Tremor Stake (75 glow, 15s cooldown, 700 HP)
			// placed forward jolts it up near mid-board and blocks it while it bites. Its
			// 50 BiteDps would chew the stake in ~14s, so a Slamstone (one-shots on
			// contact for 1800) seated one tile behind drops the surfaced walker before
			// the stake can fall, and the spitter covers the overlap. Three Burrowers in
			// two lanes ~10-12s apart let one stake+slam pairing recharge between them;
			// 350 glow seats a stake, a slam and a spitter across the live lanes.
			T.Add(P);
		}

		{
			// Air and earth: Drifters float over ground defenders, Burrowers tunnel
			// under the front row. Lobs reach the air, freeze slows both.
			FPuzzleDef P;
			P.Name = TEXT("Air and Earth");
			P.Goal = TEXT("Ground them, catch them");
			P.StartGlow = 350.f;
			P.Tint = FLinearColor(0.7f, 0.55f, 0.95f);
			P.Blurb = TEXT("Lobs reach the Drifters; a trap catches the Burrowers.");
			P.Loadout = { 10, 7, 4 };                      // Pebblepult, Slamstone, Rime
			P.Preplaced = { {0, 0, EUnit::Glowbud}, {2, 0, EUnit::Glowbud}, {4, 0, EUnit::Glowbud} };
			P.Script = {
				{ 2.f, 2, EEnemy::Drifter },  { 5.f, 1, EEnemy::Burrower },
				{ 8.f, 3, EEnemy::Drifter },  { 11.f, 4, EEnemy::Burrower },
				{ 14.f, 2, EEnemy::Drifter }, { 16.f, 3, EEnemy::Drifter },
			};
			// Balance (a counter for each threat): the old kit {Spitter, Rime,
			// Pebblepult} had nothing that could kill a 650 HP Burrower inside the
			// ~8.7s it is exposed near the keep - the board was unwinnable. Spitter is
			// swapped for Slamstone: a mine that arms instantly and leaps on the first
			// enemy near it for 1800 dmg, one-shotting a surfacing Burrower. Pebblepult
			// still lobs onto the airborne Drifters and Rime still freezes to buy time.
			// Burrowers trimmed from four to two (rows 1 and 4) so the two Slamstones -
			// one card, 30s cooldown, placeable at t0 and t30 - each cover one before
			// it surfaces (row 1 at ~t33, row 4 at ~t39).
			T.Add(P);
		}

		return T;
	}
}

namespace PrismData
{
	const FUnitDef& Unit(EUnit U)
	{
		static const TArray<FUnitDef> Units = BuildUnits();
		return Units[(int32)U];
	}

	const FEnemyDef& Enemy(EEnemy E)
	{
		static const TArray<FEnemyDef> Enemies = BuildEnemies();
		return Enemies[(int32)E];
	}

	const FDifficultyDef& Difficulty(EDifficulty D)
	{
		static const TArray<FDifficultyDef> Difficulties = BuildDifficulties();
		return Difficulties[(int32)D];
	}

	const FMutatorDef& Mutator(EMutator M)
	{
		static const TArray<FMutatorDef> Mutators = BuildMutators();
		return Mutators[(int32)M];
	}

	const TArray<FRecipe>& Recipes()
	{
		static const TArray<FRecipe> R = BuildRecipes();
		return R;
	}

	const TArray<EUnit>& CardUnits()
	{
		static const TArray<EUnit> C = { EUnit::Glowbud, EUnit::Spitter, EUnit::Basalt, EUnit::Spark, EUnit::Rime, EUnit::Flare,
			EUnit::Gulpvine, EUnit::Slamstone, EUnit::Cinderpod, EUnit::Mistcap, EUnit::Pebblepult,
			EUnit::Tethervine, EUnit::TremorStake };
		return C;
	}

	static TArray<FTrialDef> BuildTrials()
	{
		// Ten hand-set challenge boards, then the four Curio mini-games. Order is only the hub order:
		// saves key on Id, so entries may be inserted freely as long as no Id changes.
		auto Mk = [](const TCHAR* Id, const TCHAR* Name, const TCHAR* Blurb, EBoard Board, ETrialWin Win, int32 WinValue,
			std::initializer_list<EEnemy> NewFoes, int32 Facets, FLinearColor Tint)
		{
			FTrialDef T; T.Id = Id; T.Name = Name; T.Blurb = Blurb; T.Board = Board; T.Win = Win; T.WinValue = WinValue;
			T.NewFoes = TArray<EEnemy>(NewFoes); T.FacetsFirst = Facets; T.Tint = Tint;
			return T;
		};
		auto Whole = [](EBoardRule R, int32 Row = -1)
		{
			FRuleTile Tile; Tile.Rule = R; Tile.Row = Row; Tile.Col = -1; Tile.TimeLeft = -1.f; Tile.Owner = -1;
			return Tile;
		};
		TArray<FTrialDef> T;
		{
			FTrialDef D = Mk(TEXT("t.shardsprint"), TEXT("Shardstream Sprint"), TEXT("No glow at all: hold 8 waves with whatever the stream deals."),
				EBoard::Day, ETrialWin::Waves, 8, { EEnemy::Splitter }, 15, FLinearColor(0.45f, 0.85f, 1.f));
			D.bBelt = true; D.BeltId = 0; D.StartGlow = 0;
			T.Add(D);
		}
		{
			FTrialDef D = Mk(TEXT("t.emberbelt"), TEXT("Ember Belt"), TEXT("A hot, quick stream of cards through a long night. 10 waves."),
				EBoard::Night, ETrialWin::Waves, 10, { EEnemy::Warden }, 20, FLinearColor(1.f, 0.5f, 0.25f));
			D.bBelt = true; D.BeltId = 1; D.StartGlow = 0;
			T.Add(D);
		}
		{
			FTrialDef D = Mk(TEXT("t.frostline"), TEXT("Frostline"), TEXT("Four waves of warm-up, then Wintermaw walks in. Bring it down."),
				EBoard::Day, ETrialWin::BossDown, 4, { EEnemy::Splitter }, 20, FLinearColor(0.55f, 0.8f, 1.f));
			D.BossId = 0;
			T.Add(D);
		}
		{
			FTrialDef D = Mk(TEXT("t.choir"), TEXT("The Murk Choir"), TEXT("Chanters hum behind the brutes in the fog. 12 waves."),
				EBoard::Fog, ETrialWin::Waves, 12, { EEnemy::Chanter }, 20, FLinearColor(0.7f, 0.75f, 0.85f));
			D.Pool = { EEnemy::Murkling, EEnemy::Murkling, EEnemy::Shellback, EEnemy::Brute, EEnemy::Brute, EEnemy::Chanter, EEnemy::Chanter, EEnemy::Ironhusk };
			T.Add(D);
		}
		{
			FTrialDef D = Mk(TEXT("t.thirst"), TEXT("Thirst"), TEXT("Half the usual glow, and Siphons drink the rest. 10 waves."),
				EBoard::Water, ETrialWin::Waves, 10, { EEnemy::Siphon }, 20, FLinearColor(0.3f, 0.75f, 1.f));
			D.StartGlow = 250;
			T.Add(D);
		}
		T.Add(Mk(TEXT("t.surgeline"), TEXT("Surgeline"), TEXT("Surges dash across the slates. Lob fast. 10 waves."),
			EBoard::Roof, ETrialWin::Waves, 10, { EEnemy::Surge }, 25, FLinearColor(0.95f, 0.5f, 0.35f)));
		{
			FTrialDef D = Mk(TEXT("t.narrowkeep"), TEXT("Narrow Keep"), TEXT("Six columns, the outer lanes sealed shut, Wardens at the gate. 10 waves."),
				EBoard::Day, ETrialWin::Waves, 10, { EEnemy::Warden }, 20, FLinearColor(0.9f, 0.8f, 0.5f));
			D.FieldCols = 6;
			D.StartRules = { Whole(EBoardRule::Seal, 0), Whole(EBoardRule::Seal, PrismConst::Rows - 1) };
			T.Add(D);
		}
		{
			FTrialDef D = Mk(TEXT("t.lowlight"), TEXT("Lowlight"), TEXT("The whole Keep is dark: only lit lanes can be seen. 10 waves."),
				EBoard::Night, ETrialWin::Waves, 10, { EEnemy::Chanter, EEnemy::Surge }, 25, FLinearColor(0.55f, 0.5f, 1.f));
			D.StartRules = { Whole(EBoardRule::Darken) };
			T.Add(D);
		}
		{
			FTrialDef D = Mk(TEXT("t.cinderonly"), TEXT("Cinder Vow"), TEXT("Five cards, no shooters: cinder, stone, spark, mist and rime. 12 waves."),
				EBoard::Night, ETrialWin::Waves, 12, { EEnemy::Splitter }, 25, FLinearColor(1.f, 0.45f, 0.2f));
			D.Loadout = { 8, 2, 3, 9, 4 };
			T.Add(D);
		}
		{
			FTrialDef D = Mk(TEXT("t.prismfall"), TEXT("Prismfall"), TEXT("The Umbral Prism and its whole court. Opens after six trials."),
				EBoard::Roof, ETrialWin::BossDown, 5, { EEnemy::Splitter, EEnemy::Chanter, EEnemy::Siphon, EEnemy::Surge, EEnemy::Warden }, 40, FLinearColor(0.6f, 0.4f, 0.9f));
			D.BossId = 3; D.Diff = EDifficulty::Veteran;
			T.Add(D);
		}
		// ---- Curios: small rule-bending games
		{
			FTrialDef D = Mk(TEXT("c.kilnwork"), TEXT("Kilnwork"), TEXT("Fire the kiln's order before the timer burns out: every goal is a fusion."),
				EBoard::Day, ETrialWin::Fusions, 240, {}, 20, FLinearColor(1.f, 0.62f, 0.3f));
			D.Kind = ETrialKind::Curio; D.Curio = ECurio::Kilnwork; D.bBelt = true; D.BeltId = 3; D.StartGlow = 0; D.bNoItems = true;
			D.Pool = { EEnemy::Murkling, EEnemy::Murkling, EEnemy::Shellback };
			T.Add(D);
		}
		{
			FTrialDef D = Mk(TEXT("c.shiftlight"), TEXT("Shiftlight"), TEXT("Every 25 seconds the Keep turns: your rows slide one lane down. 10 waves."),
				EBoard::Day, ETrialWin::Waves, 10, {}, 20, FLinearColor(0.5f, 1.f, 0.75f));
			D.Kind = ETrialKind::Curio; D.Curio = ECurio::Shiftlight;
			T.Add(D);
		}
		{
			FTrialDef D = Mk(TEXT("c.wispwalk"), TEXT("Wispwalk"), TEXT("Pitch dark. Your lights are your eyes - foes outside them walk unseen. 10 waves."),
				EBoard::Night, ETrialWin::Waves, 10, {}, 20, FLinearColor(0.75f, 0.9f, 1.f));
			D.Kind = ETrialKind::Curio; D.Curio = ECurio::Wispwalk;
			D.StartRules = { Whole(EBoardRule::Darken) };
			T.Add(D);
		}
		{
			FTrialDef D = Mk(TEXT("c.mirrorglass"), TEXT("Mirrorglass"), TEXT("Every defender you set appears in the mirrored lane too - but the foes are not symmetric. 8 waves."),
				EBoard::Day, ETrialWin::Waves, 8, {}, 20, FLinearColor(0.85f, 0.95f, 1.f));
			D.Kind = ETrialKind::Curio; D.Curio = ECurio::Mirrorglass;
			T.Add(D);
		}
		return T;
	}

	const TArray<FTrialDef>& Trials()
	{
		static const TArray<FTrialDef> T = BuildTrials();
		return T;
	}

	const TArray<FBeltDef>& Belts()
	{
		// The Shardstream pools. Glowbud (card 0) is never dealt: belt runs have no glow economy.
		// Order is the BeltId and is save-stable.
		static const TArray<FBeltDef> B = []
		{
			auto Mk = [](int32 Slots, float Interval, std::initializer_list<FBeltWeight> Pool)
			{ FBeltDef D; D.Slots = Slots; D.Interval = Interval; D.Pool = TArray<FBeltWeight>(Pool); return D; };
			TArray<FBeltDef> T;
			// 0: Shardfield and Shardstream Sprint - straight shooters, walls and a little control
			T.Add(Mk(8, 6.5f, { {1, 5.f}, {2, 3.f}, {3, 2.f}, {4, 2.f}, {9, 3.f}, {10, 2.f} }));
			// 1: Ember Belt - quick and hot
			T.Add(Mk(7, 5.5f, { {5, 3.f}, {8, 3.f}, {1, 4.f}, {2, 2.f}, {7, 2.f} }));
			// 2: Crownfall on the slates - lobbers, because the Roof refuses bare straight shooters
			T.Add(Mk(8, 7.0f, { {10, 5.f}, {8, 3.f}, {2, 3.f}, {12, 2.f}, {11, 2.f} }));
			// 3: Kilnwork - base recipe inputs only, so every fusion is earned on the board
			T.Add(Mk(9, 4.0f, { {1, 3.f}, {2, 3.f}, {3, 3.f}, {4, 3.f}, {5, 3.f}, {6, 3.f} }));
			return T;
		}();
		return B;
	}

	static TArray<FBossDef> BuildBosses()
	{
		// Phase table: HP fraction that opens the phase, the rule, its count (cells / rows / cards), duration
		// (< 0 = until the boss falls), the wind-up and the shout. Order is the BossId and is save-stable.
		auto Ph = [](float Frac, EBoardRule R, int32 N, float Dur, const TCHAR* Shout, EBoardRule R2 = EBoardRule::None, int32 N2 = 1, float Dur2 = 10.f)
		{
			FBossPhase P;
			P.HPFrac = Frac; P.Rule = R; P.Count = N; P.Duration = Dur; P.CastTime = 2.f; P.Shout = Shout;
			P.Rule2 = R2; P.Count2 = N2; P.Duration2 = Dur2;
			return P;
		};
		TArray<FBossDef> B;
		{
			FBossDef D; D.Name = TEXT("Wintermaw"); D.Body = EEnemy::Brute; D.HP = 9000.f; D.Speed = 0.9f;
			D.Tint = FLinearColor(0.55f, 0.8f, 1.f); D.Scale = 1.25f;
			D.Phases.Add(Ph(0.70f, EBoardRule::Freeze, 2, 6.f, TEXT("Wintermaw breathes rime: two defenders seize up!")));
			D.Phases.Add(Ph(0.40f, EBoardRule::Lock, 2, 10.f, TEXT("Wintermaw ices your hand shut!"), EBoardRule::Freeze, 1, 6.f));
			D.Phases.Add(Ph(0.15f, EBoardRule::Freeze, 3, 5.f, TEXT("Wintermaw howls a killing frost!")));
			B.Add(D);
		}
		{
			FBossDef D; D.Name = TEXT("Tidewrack"); D.Body = EEnemy::Colossus; D.HP = 13000.f; D.Speed = 1.f;
			D.Tint = FLinearColor(0.3f, 0.85f, 0.65f); D.Scale = 1.f;
			D.Phases.Add(Ph(0.75f, EBoardRule::Flood, 1, 20.f, TEXT("Tidewrack drags the sea over a lane!")));
			D.Phases.Add(Ph(0.45f, EBoardRule::Seal, 3, -1.f, TEXT("Tidewrack seals its path with brine-stone!")));
			D.Phases.Add(Ph(0.20f, EBoardRule::Flood, 2, 15.f, TEXT("Tidewrack calls the high tide!")));
			B.Add(D);
		}
		{
			FBossDef D; D.Name = TEXT("Gloamcrown"); D.Body = EEnemy::Colossus; D.HP = 14000.f; D.Speed = 1.f;
			D.Tint = FLinearColor(0.65f, 0.4f, 1.f); D.Scale = 1.f;
			D.Phases.Add(Ph(0.70f, EBoardRule::Darken, 1, 12.f, TEXT("Gloamcrown snuffs the sky!")));
			D.Phases.Add(Ph(0.45f, EBoardRule::Reverse, 1, 10.f, TEXT("Gloamcrown turns a lane against itself!")));
			D.Phases.Add(Ph(0.20f, EBoardRule::Darken, 1, 8.f, TEXT("Gloamcrown's crown eclipses all!"), EBoardRule::Reverse, 2, 8.f));
			B.Add(D);
		}
		{
			FBossDef D; D.Name = TEXT("Umbral Prism"); D.Body = EEnemy::Colossus; D.HP = 16000.f; D.Speed = 1.f;
			D.Tint = FLinearColor(0.16f, 0.12f, 0.22f); D.Scale = 1.1f;
			D.Phases.Add(Ph(0.80f, EBoardRule::Freeze, 2, 6.f, TEXT("The Umbral Prism refracts cold!")));
			D.Phases.Add(Ph(0.60f, EBoardRule::Flood, 1, 15.f, TEXT("The Umbral Prism bends the tide!")));
			D.Phases.Add(Ph(0.40f, EBoardRule::Darken, 1, 10.f, TEXT("The Umbral Prism drinks the light!")));
			D.Phases.Add(Ph(0.20f, EBoardRule::Reverse, 2, 10.f, TEXT("The Umbral Prism inverts the Keep!"), EBoardRule::Lock, 2, 10.f));
			D.Escort = { EEnemy::Splitter, EEnemy::Chanter, EEnemy::Siphon, EEnemy::Surge, EEnemy::Warden };
			B.Add(D);
		}
		return B;
	}

	const TArray<FBossDef>& Bosses()
	{
		static const TArray<FBossDef> B = BuildBosses();
		return B;
	}

	const TArray<FPuzzleDef>& Puzzles()
	{
		static const TArray<FPuzzleDef> P = BuildPuzzles();
		return P;
	}

	const FBoardDef& Board(EBoard B)
	{
		static const FBoardDef Defs[] = {
			{ TEXT("Sunmeadow"),  TEXT("Open sky: glow drifts down on its own"),        FLinearColor(1.f, 0.82f, 0.35f) },
			{ TEXT("Duskhollow"), TEXT("Night: no glow falls from the sky"),            FLinearColor(0.55f, 0.5f, 1.f) },
			{ TEXT("Tidewater"),  TEXT("Flooded lanes need a raft (+25 glow)"), FLinearColor(0.3f, 0.75f, 1.f) },
			{ TEXT("Greyveil"),   TEXT("Fog hides the far side of the field"),          FLinearColor(0.75f, 0.8f, 0.85f) },
			{ TEXT("Slatecrown"), TEXT("Roof: no straight shooters on bare slate"), FLinearColor(0.95f, 0.5f, 0.35f) },
		};
		const int32 I = FMath::Clamp((int32)B, 0, (int32)EBoard::Count - 1);
		return Defs[I];
	}

	const TArray<FLevelDef>& Levels()
	{
		static const TArray<FLevelDef> L = []
		{
			auto Mk = [](const TCHAR* N, EBoard B, int32 W, float G, int32 S, int32 U, const TCHAR* Bl)
			{ FLevelDef D; D.Name = N; D.Board = B; D.Waves = W; D.StartGlow = G; D.Slots = S; D.Unlock = U; D.Blurb = Bl; return D; };
			TArray<FLevelDef> T;
			T.Add(Mk(TEXT("First Light"),    EBoard::Day,   5,  300.f, 4,  2, TEXT("Plant glowbuds, hold the meadow.")));
			T.Add(Mk(TEXT("Clover Rise"),    EBoard::Day,   7,  300.f, 5,  3, TEXT("A walling stone joins you.")));
			T.Add(Mk(TEXT("Hearth Gate"),    EBoard::Day,   9,  300.f, 5,  4, TEXT("Sparks crackle along the lanes.")));
			T.Add(Mk(TEXT("Lantern Moss"),   EBoard::Night, 8,  400.f, 6,  9, TEXT("No sky glow - every mote is earned.")));
			T.Add(Mk(TEXT("Owl Hollow"),     EBoard::Night, 10, 400.f, 6,  5, TEXT("Mistcaps thrive in the dark.")));
			T.Add(Mk(TEXT("Moonless March"), EBoard::Night, 12, 400.f, 6,  6, TEXT("A long night. Spend wisely.")));
			T.Add(Mk(TEXT("Reed Ferry"),     EBoard::Water, 10, 300.f, 7,  7, TEXT("The middle lanes are flooded.")));
			T.Add(Mk(TEXT("Silt Narrows"),   EBoard::Water, 12, 300.f, 7, 11, TEXT("Rafts cost glow - plan the banks.")));
			T.Add(Mk(TEXT("Floodmark"),      EBoard::Water, 14, 300.f, 7, 10, TEXT("High water, heavy waves.")));
			T.Add(Mk(TEXT("Ashen Mist"),     EBoard::Fog,   12, 300.f, 8,  8, TEXT("You cannot see what is coming.")));
			T.Add(Mk(TEXT("Veil Crossing"),  EBoard::Fog,   14, 300.f, 8, 12, TEXT("Listen for the march.")));
			T.Add(Mk(TEXT("Blind Bastion"),  EBoard::Fog,   16, 300.f, 8, -1, TEXT("Hold the line in the murk.")));
			T.Add(Mk(TEXT("Gutter Climb"),   EBoard::Roof,  14, 350.f, 8, -1, TEXT("Lob from the slates.")));
			T.Add(Mk(TEXT("Chimney Row"),    EBoard::Roof,  16, 350.f, 8, -1, TEXT("Stack lobbers, wall the edge.")));
			T.Add(Mk(TEXT("Crown of Slate"), EBoard::Roof,  20, 350.f, 8, -1, TEXT("The last stand of the Keep.")));
			// ---- Ascent: appended after the fifteen, they open once Crown of Slate falls
			FLevelDef Shard = Mk(TEXT("Shardfield"), EBoard::Day, 8, 300.f, 8, -1, TEXT("No glow here - the Shardstream deals your defenders."));
			Shard.BeltId = 0; Shard.NewFoes = { EEnemy::Splitter };
			T.Add(Shard);
			FLevelDef Drown = Mk(TEXT("The Drowned Gate"), EBoard::Water, 12, 300.f, 8, -1, TEXT("The gate sank long ago. Something old still guards it."));
			Drown.BossId = 1; Drown.NewFoes = { EEnemy::Siphon, EEnemy::Warden };
			T.Add(Drown);
			FLevelDef Crown = Mk(TEXT("Crownfall"), EBoard::Roof, 14, 350.f, 8, -1, TEXT("The stream deals, the dusk crowns itself - outlast both."));
			Crown.BeltId = 2; Crown.BossId = 2; Crown.NewFoes = { EEnemy::Chanter, EEnemy::Surge };
			T.Add(Crown);
			return T;
		}();
		return L;
	}

	const TArray<int32>& StarterCards()
	{
		static const TArray<int32> S = { 0, 1 };
		return S;
	}

	EUnit FuseResult(EUnit Placed, EUnit Card)
	{
		for (const FRecipe& R : Recipes())
		{
			if (R.A == Placed && R.B == Card) return R.Result;
			if (!R.bOrdered && R.A == Card && R.B == Placed) return R.Result;
		}
		return EUnit::None;
	}

	int32 RecipeIndex(EUnit Placed, EUnit Card)
	{
		const TArray<FRecipe>& R = Recipes();
		for (int32 i = 0; i < R.Num(); ++i)
		{
			if (R[i].A == Placed && R[i].B == Card) return i;
			if (!R[i].bOrdered && R[i].A == Card && R[i].B == Placed) return i;
		}
		return -1;
	}

	int32 Tier(EUnit U)
	{
		if (U == EUnit::None) return -1;
		if (CardUnits().Contains(U)) return 0;
		if (U >= EUnit::Prismstorm && U <= EUnit::Sunhaven) return 2;
		if (U >= EUnit::Lumenarch && U <= EUnit::Quakespire) return 3;
		return 1;
	}

	EDrop ResolveCardDrop(EUnit Placed, int32 Level, EUnit Card, bool bForceRank, int32& OutRecipe)
	{
		OutRecipe = -1;
		if (Placed == EUnit::None) return EDrop::Place;
		const int32 Idx = RecipeIndex(Placed, Card);
		if (Placed == Card)
		{
			if (Idx >= 0 && !bForceRank) { OutRecipe = Idx; return EDrop::Fuse; }
			return Level >= PrismConst::MaxDefenderLevel ? EDrop::MaxRank : EDrop::RankUp;
		}
		if (Idx >= 0) { OutRecipe = Idx; return EDrop::Fuse; }
		return EDrop::NoRecipe;
	}

	FString RecipeKey(int32 RecipeIdx)
	{
		if (!Recipes().IsValidIndex(RecipeIdx)) return FString();
		const FRecipe& R = Recipes()[RecipeIdx];
		return Unit(R.A).Name + TEXT("+") + Unit(R.B).Name + TEXT(">") + Unit(R.Result).Name;
	}

	int32 RecipeFromKey(const FString& Key)
	{
		for (int32 i = 0; i < Recipes().Num(); ++i)
			if (RecipeKey(i) == Key) return i;
		return -1;
	}

	int32 WaysTotal(EUnit Result)
	{
		int32 N = 0;
		for (const FRecipe& R : Recipes())
			if (R.Result == Result) ++N;
		return N;
	}

	const TCHAR* CardKeyLabel(int32 CardIdx)
	{
		static const TCHAR* Labels[] = { TEXT("1"), TEXT("2"), TEXT("3"), TEXT("4"), TEXT("5"), TEXT("6"), TEXT("7"),
			TEXT("8"), TEXT("9"), TEXT("0"), TEXT("-"), TEXT("="), TEXT("Bk") };
		static_assert(UE_ARRAY_COUNT(Labels) == NumCardKeys, "one badge per card hotkey");
		return (CardIdx >= 0 && CardIdx < (int32)UE_ARRAY_COUNT(Labels)) ? Labels[CardIdx] : TEXT("");
	}

	FString SerializeDiscovered(const TArray<bool>& Fused)
	{
		FString Out = TEXT("#v2\n");
		for (int32 i = 0; i < Recipes().Num() && i < Fused.Num(); ++i)
			if (Fused[i]) Out += RecipeKey(i) + TEXT("\n");
		return Out;
	}

	void ParseDiscovered(const TArray<FString>& Lines, TArray<bool>& Fused)
	{
		const TArray<FRecipe>& R = Recipes();
		Fused.Init(false, R.Num());
		const bool bV2 = Lines.Num() > 0 && Lines[0].TrimStartAndEnd() == TEXT("#v2");
		for (int32 l = bV2 ? 1 : 0; l < Lines.Num(); ++l)
		{
			const FString Line = Lines[l].TrimStartAndEnd();
			if (Line.IsEmpty() || Line.StartsWith(TEXT("#"))) continue;
			if (bV2)
			{
				const int32 Idx = RecipeFromKey(Line);
				if (Idx >= 0) Fused[Idx] = true;
				continue;
			}
			// legacy: a result name; credit only its first recipe (the original route)
			for (int32 i = 0; i < R.Num(); ++i)
				if (Unit(R[i].Result).Name == Line) { Fused[i] = true; break; }
		}
	}

	int32 FacetsForClear(int32 LevelIdx, bool bFirst)
	{
		return bFirst ? 10 + 2 * LevelIdx : 3 + LevelIdx / 3;
	}

	static const TCHAR* const MetaItemKeys[3] = { TEXT("item.lens"), TEXT("item.rind"), TEXT("item.quick") };

	FString SerializeMeta(const FMeta& M)
	{
		FString S = FString::Printf(TEXT("version=1\nfacets=%d\n"), M.Facets);
		for (int32 k = 0; k < 3; ++k) S += FString::Printf(TEXT("%s=%d\n"), MetaItemKeys[k], M.Ranks[k]);
		return S;
	}

	bool ParseMeta(const FString& Text, FMeta& Out)
	{
		bool bAny = false;
		TArray<FString> Lines;
		Text.ParseIntoArrayLines(Lines);
		for (const FString& Raw : Lines)
		{
			FString Key, Val;
			if (!Raw.TrimStartAndEnd().Split(TEXT("="), &Key, &Val)) continue;
			Key.TrimStartAndEndInline(); Val.TrimStartAndEndInline();
			if (Val.IsEmpty() || !Val.IsNumeric()) continue;
			const int32 V = FCString::Atoi(*Val);
			if (Key == TEXT("facets")) { Out.Facets = FMath::Max(0, V); bAny = true; continue; }
			for (int32 k = 0; k < 3; ++k)
				if (Key == MetaItemKeys[k]) { Out.Ranks[k] = FMath::Clamp(V, 0, 3); bAny = true; }
		}
		return bAny;
	}

	FString SerializeModes(const FModesSave& M)
	{
		TArray<FString> Ids = M.TrialsDone.Array();
		Ids.Sort();   // stable file text whatever the set order
		return FString::Printf(TEXT("trials=%s\nsurv.best=%d\nsurv.paid=%d\n"), *FString::Join(Ids, TEXT(",")), M.SurvBest, M.SurvPaid);
	}

	bool ParseModes(const FString& Text, FModesSave& Out)
	{
		bool bAny = false;
		TArray<FString> Lines;
		Text.ParseIntoArrayLines(Lines);
		for (const FString& Raw : Lines)
		{
			FString Key, Val;
			if (!Raw.TrimStartAndEnd().Split(TEXT("="), &Key, &Val)) continue;
			Key.TrimStartAndEndInline(); Val.TrimStartAndEndInline();
			if (Key == TEXT("trials"))
			{
				TArray<FString> Ids;
				Val.ParseIntoArray(Ids, TEXT(","), true);
				for (FString& Id : Ids) { Id.TrimStartAndEndInline(); if (!Id.IsEmpty()) Out.TrialsDone.Add(Id); }
				bAny = true;
				continue;
			}
			if (Val.IsEmpty() || !Val.IsNumeric()) continue;
			const int32 V = FMath::Max(0, FCString::Atoi(*Val));
			if (Key == TEXT("surv.best")) { Out.SurvBest = V; bAny = true; }
			else if (Key == TEXT("surv.paid")) { Out.SurvPaid = V; bAny = true; }
		}
		return bAny;
	}

	int32 ShopCost(int32 Rank)
	{
		static const int32 Costs[ItemMaxRank] = { 20, 50, 100 };
		return (Rank >= 0 && Rank < ItemMaxRank) ? Costs[Rank] : -1;
	}

	const TCHAR* ItemName(int32 Item)
	{
		static const TCHAR* const Names[NumItems] = { TEXT("Prism Lens"), TEXT("Quartz Rind"), TEXT("Quickglass") };
		return (Item >= 0 && Item < NumItems) ? Names[Item] : TEXT("");
	}

	const TCHAR* ItemEffect(int32 Item)
	{
		static const TCHAR* const Effects[NumItems] = {
			TEXT("One defender: damage x1.25"),
			TEXT("One defender: max HP x1.5, healed to full"),
			TEXT("One defender: fire, slam and glow intervals x0.8") };
		return (Item >= 0 && Item < NumItems) ? Effects[Item] : TEXT("");
	}

	const TCHAR* ItemShort(int32 Item)
	{
		static const TCHAR* const Names[NumItems] = { TEXT("Lens"), TEXT("Rind"), TEXT("Quickglass") };
		return (Item >= 0 && Item < NumItems) ? Names[Item] : TEXT("");
	}

	bool ItemApplies(int32 Item, EUnit T)
	{
		if (T == EUnit::None) return false;
		const FUnitDef& U = Unit(T);
		switch (Item)
		{
		case 0: return U.Bolts > 0 || U.SprayDamage > 0.f || U.SlamDamage > 0.f || U.ContactDps > 0.f || U.BlastDamage > 0.f;
		case 1: return true;
		case 2: return U.FireInterval > 0.f || U.SlamInterval > 0.f || U.GlowInterval > 0.f;
		default: return false;
		}
	}
}
