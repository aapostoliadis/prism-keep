#include "PrismData.h"

// Unit, foe and recipe tables. All numbers are Prism Keep tuning; MECHANICS.md explains the rules.

namespace
{
	TArray<FUnitDef> BuildUnits()
	{
		TArray<FUnitDef> T;
		T.SetNum((int32)EUnit::Count);
		auto U = [&T](EUnit E) -> FUnitDef& { return T[(int32)E]; };

		// base cards (Prism Keep tuning)
		{ FUnitDef& D = U(EUnit::Glowbud); D.Name = TEXT("Glowbud"); D.Cost = 50; D.Cooldown = 7.0f; D.HP = 320;
		  D.GlowInterval = 24; D.GlowAmount = 25; D.GlowFirst = 6;
		  D.Color = FLinearColor(1.0f, 0.72f, 0.12f); D.Accent = FLinearColor(0.15f, 0.45f, 0.2f); D.Blurb = TEXT("+25 glow every 24 s"); }
		{ FUnitDef& D = U(EUnit::Spitter); D.Name = TEXT("Shard Spitter"); D.Cost = 100; D.Cooldown = 7.0f; D.HP = 320;
		  D.FireInterval = 1.4f; D.Bolts = 1; D.BoltDamage = 20;
		  D.Color = FLinearColor(0.08f, 0.78f, 0.95f); D.Accent = FLinearColor(0.2f, 0.25f, 0.35f); D.Blurb = TEXT("20 dmg bolt every 1.4 s"); }
		{ FUnitDef& D = U(EUnit::Basalt); D.Name = TEXT("Basalt Block"); D.Cost = 50; D.Cooldown = 28; D.HP = 3600;
		  D.Color = FLinearColor(0.26f, 0.22f, 0.25f); D.Accent = FLinearColor(0.5f, 0.45f, 0.5f); D.Blurb = TEXT("3600 HP wall"); }
		{ FUnitDef& D = U(EUnit::Spark); D.Name = TEXT("Spark Trap"); D.Cost = 25; D.Cooldown = 28; D.HP = 320;
		  D.bMine = true; D.ArmTime = 13; D.ArmTimeMax = 15; D.BlastDamage = 1700; D.BlastRadius = 0;
		  D.Color = FLinearColor(0.85f, 0.4f, 1.0f); D.Accent = FLinearColor(0.3f, 0.25f, 0.3f); D.Blurb = TEXT("Arms in 13-15 s, 1700 dmg"); }
		{ FUnitDef& D = U(EUnit::Rime); D.Name = TEXT("Rime Prism"); D.Cost = 75; D.Cooldown = 45; D.HP = 320;
		  D.bBomb = true; D.ArmTime = 1.0f; D.BlastDamage = PrismConst::FreezeHitDamage; D.BlastRadius = PrismConst::Rows; D.FreezeSec = 4;
		  D.Color = FLinearColor(0.62f, 0.86f, 1.0f); D.Accent = FLinearColor(0.25f, 0.4f, 0.6f); D.Blurb = TEXT("Freezes every enemy"); }
		{ FUnitDef& D = U(EUnit::Flare); D.Name = TEXT("Flare Bloom"); D.Cost = 140; D.Cooldown = 45; D.HP = 320;
		  D.bBomb = true; D.ArmTime = 1.0f; D.BlastDamage = 1700; D.BlastRadius = 1;
		  D.Color = FLinearColor(1.0f, 0.32f, 0.08f); D.Accent = FLinearColor(1.0f, 0.8f, 0.2f); D.Blurb = TEXT("Bursts: 1700 dmg 3x3"); }

		// fused units (Prism Keep tuning)
		{ FUnitDef& D = U(EUnit::TwinSpitter); D.Name = TEXT("Twin Spitter"); D.HP = 320;
		  D.FireInterval = 1.4f; D.Bolts = 2; D.BoltDamage = 20; D.BoltSpacing = 0.15f;
		  D.Color = FLinearColor(0.04f, 0.62f, 0.78f); D.Accent = FLinearColor(0.2f, 0.25f, 0.35f); D.Blurb = TEXT("2 bolts per volley"); }
		{ FUnitDef& D = U(EUnit::ForkSpitter); D.Name = TEXT("Fork Spitter"); D.HP = 320;
		  D.FireInterval = 1.4f; D.Bolts = 1; D.BoltDamage = 20; D.BackBolts = 2; D.BoltSpacing = 0.15f;
		  D.Color = FLinearColor(0.1f, 0.7f, 0.62f); D.Accent = FLinearColor(0.2f, 0.25f, 0.35f); D.Blurb = TEXT("Shoots ahead and 2 behind"); }
		{ FUnitDef& D = U(EUnit::Sunlance); D.Name = TEXT("Sunlance"); D.HP = 320;
		  D.FireInterval = 1.4f; D.Bolts = 1; D.BoltDamage = 30; D.GlowInterval = 24; D.GlowAmount = 25; D.GlowFirst = 6; D.GlowJitterSec = 2;
		  D.Color = FLinearColor(1.0f, 0.85f, 0.3f); D.Accent = FLinearColor(0.08f, 0.78f, 0.95f); D.Blurb = TEXT("30 dmg bolt, +25 glow / 24 s"); }
		{ FUnitDef& D = U(EUnit::Bastion); D.Name = TEXT("Bastion"); D.HP = 3600;
		  D.FireInterval = 1.4f; D.Bolts = 1; D.BoltDamage = 20;
		  D.Color = FLinearColor(0.3f, 0.26f, 0.3f); D.Accent = FLinearColor(0.08f, 0.78f, 0.95f); D.Blurb = TEXT("3600 HP wall that shoots"); }
		{ FUnitDef& D = U(EUnit::Hoarfang); D.Name = TEXT("Hoarfang"); D.HP = 320;
		  D.FireInterval = 1.4f; D.Bolts = 1; D.BoltDamage = 20; D.SlowSec = PrismConst::SlowSeconds; D.bFreezeMeter = true;
		  D.Color = FLinearColor(0.8f, 0.96f, 1.0f); D.Accent = FLinearColor(0.08f, 0.6f, 0.95f); D.Blurb = TEXT("20 dmg slowing bolt"); }
		{ FUnitDef& D = U(EUnit::VoltSpitter); D.Name = TEXT("Volt Spitter"); D.HP = 320;
		  D.FireInterval = 1.4f; D.Bolts = 1; D.BoltDamage = 30; D.SplashRadius = 0.7f; D.SplashDamage = 30;
		  D.Color = FLinearColor(0.58f, 0.28f, 1.0f); D.Accent = FLinearColor(0.08f, 0.78f, 0.95f); D.Blurb = TEXT("30 dmg bolts that burst"); }
		{ FUnitDef& D = U(EUnit::EmberMortar); D.Name = TEXT("Ember Mortar"); D.HP = 320;
		  D.FireInterval = 1.4f; D.Bolts = 1; D.BoltDamage = 40; D.SplashRadius = 0.8f; D.SplashDamage = 40; D.bLobbed = true;
		  D.Color = FLinearColor(0.92f, 0.45f, 0.12f); D.Accent = FLinearColor(0.3f, 0.2f, 0.18f); D.Blurb = TEXT("Lobbed 40 dmg splash"); }
		{ FUnitDef& D = U(EUnit::TwinGlowbud); D.Name = TEXT("Twin Glowbud"); D.HP = 320;
		  D.GlowInterval = 18; D.GlowAmount = 25; D.GlowCount = 2; D.GlowFirst = 6;
		  D.Color = FLinearColor(1.0f, 0.58f, 0.08f); D.Accent = FLinearColor(0.15f, 0.45f, 0.2f); D.Blurb = TEXT("+50 glow every 18 s"); }
		{ FUnitDef& D = U(EUnit::Thornwall); D.Name = TEXT("Thornwall"); D.HP = 3600; D.ContactDps = 22;
		  D.Color = FLinearColor(0.3f, 0.24f, 0.2f); D.Accent = FLinearColor(0.85f, 0.4f, 1.0f); D.Blurb = TEXT("Biters take 22 dmg/s"); }
		{ FUnitDef& D = U(EUnit::GlacierWall); D.Name = TEXT("Glacier Wall"); D.HP = 3600; D.bSlowBiters = true;
		  D.Color = FLinearColor(0.55f, 0.76f, 0.92f); D.Accent = FLinearColor(0.85f, 0.95f, 1.0f); D.Blurb = TEXT("3600 HP, slows biters"); }
		{ FUnitDef& D = U(EUnit::CryoTrap); D.Name = TEXT("Cryo Trap"); D.HP = 320;
		  D.bMine = true; D.ArmTime = 13; D.ArmTimeMax = 15; D.BlastDamage = 1700; D.BlastRadius = 1; D.FreezeSec = 4;
		  D.Color = FLinearColor(0.3f, 0.62f, 1.0f); D.Accent = FLinearColor(0.85f, 0.95f, 1.0f); D.Blurb = TEXT("1700 dmg, freezes 3x3"); }
		{ FUnitDef& D = U(EUnit::GatlingPrism); D.Name = TEXT("Gatling Prism"); D.HP = 320;
		  D.FireInterval = 1.4f; D.Bolts = 4; D.BoltDamage = 20; D.BoltSpacing = 0.12f;
		  D.Color = FLinearColor(0.0f, 0.92f, 0.7f); D.Accent = FLinearColor(0.2f, 0.25f, 0.35f); D.Blurb = TEXT("4 bolts per volley"); }
		{ FUnitDef& D = U(EUnit::Citadel); D.Name = TEXT("Citadel"); D.HP = 7200;
		  D.FireInterval = 1.4f; D.Bolts = 2; D.BoltDamage = 20;
		  D.Color = FLinearColor(0.36f, 0.33f, 0.42f); D.Accent = FLinearColor(0.08f, 0.78f, 0.95f); D.Blurb = TEXT("7200 HP, 2 bolts"); }

		// second set of base cards (Prism Keep tuning); swallow reach is 1.4 tiles
		{ FUnitDef& D = U(EUnit::Gulpvine); D.Name = TEXT("Gulpvine"); D.Cost = 140; D.Cooldown = 7.0f; D.HP = 320;
		  D.SwallowRange = 1.4f; D.ChewTime = 38;
		  D.Color = FLinearColor(0.55f, 0.12f, 0.5f); D.Accent = FLinearColor(0.2f, 0.55f, 0.18f); D.Blurb = TEXT("Swallows an enemy whole, then chews"); }
		{ FUnitDef& D = U(EUnit::Slamstone); D.Name = TEXT("Slamstone"); D.Cost = 50; D.Cooldown = 28; D.HP = 320;
		  D.bMine = true; D.ArmTime = 0; D.TriggerRange = 1.05f; D.BlastDamage = 1700;   // leaps on anything within 1.05 tiles
		  D.Color = FLinearColor(0.42f, 0.5f, 0.3f); D.Accent = FLinearColor(0.3f, 0.28f, 0.26f); D.Blurb = TEXT("Leaps on the first enemy near, 1700 dmg"); }
		{ FUnitDef& D = U(EUnit::Cinderpod); D.Name = TEXT("Cinderpod"); D.Cost = 120; D.Cooldown = 45; D.HP = 320;
		  D.bBomb = true; D.ArmTime = 1.0f; D.BlastDamage = 1700; D.bRowBlast = true;
		  D.Color = FLinearColor(0.95f, 0.15f, 0.05f); D.Accent = FLinearColor(0.2f, 0.45f, 0.12f); D.Blurb = TEXT("Burns the whole lane, 1700 dmg"); }
		{ FUnitDef& D = U(EUnit::Mistcap); D.Name = TEXT("Mistcap"); D.Cost = 75; D.Cooldown = 7.0f; D.HP = 320;
		  D.FireInterval = 1.4f; D.SprayRange = 5.0f; D.SprayDamage = 20;
		  D.Color = FLinearColor(0.5f, 0.3f, 0.75f); D.Accent = FLinearColor(0.85f, 0.8f, 0.7f); D.Blurb = TEXT("Mist 20 dmg, 5 tiles, through shields"); }
		{ FUnitDef& D = U(EUnit::Pebblesling); D.Name = TEXT("Pebblesling"); D.Cost = 100; D.Cooldown = 7.0f; D.HP = 320;
		  // the stone hurts only the enemy it lands on (no splash)
		  D.FireInterval = 2.8f; D.Bolts = 1; D.BoltDamage = 40; D.bLobbed = true;
		  D.Color = FLinearColor(0.35f, 0.6f, 0.25f); D.Accent = FLinearColor(0.45f, 0.4f, 0.36f); D.Blurb = TEXT("Lobs 40 dmg over shields"); }

		// their fusions (Prism Keep tuning)
		{ FUnitDef& D = U(EUnit::Fangspitter); D.Name = TEXT("Fangspitter"); D.HP = 320;
		  D.FireInterval = 2.8f; D.Bolts = 1; D.BoltDamage = 80; D.SwallowRange = 1.4f; D.ChewTime = 18;
		  D.Color = FLinearColor(0.6f, 0.15f, 0.55f); D.Accent = FLinearColor(0.08f, 0.78f, 0.95f); D.Blurb = TEXT("80 dmg bolt, swallows when close"); }
		{ FUnitDef& D = U(EUnit::Gulpstone); D.Name = TEXT("Gulpstone"); D.HP = 3600;
		  D.SwallowRange = 1.4f; D.ChewTime = 38;
		  D.Color = FLinearColor(0.32f, 0.26f, 0.3f); D.Accent = FLinearColor(0.55f, 0.12f, 0.5f); D.Blurb = TEXT("3600 HP wall that swallows"); }
		{ FUnitDef& D = U(EUnit::Emberspitter); D.Name = TEXT("Emberspitter"); D.HP = 320;
		  D.FireInterval = 1.4f; D.Bolts = 1; D.BoltDamage = 30;
		  D.Color = FLinearColor(0.95f, 0.3f, 0.06f); D.Accent = FLinearColor(0.2f, 0.25f, 0.35f); D.Blurb = TEXT("30 dmg fire bolt"); }
		{ FUnitDef& D = U(EUnit::Magmawall); D.Name = TEXT("Magmawall"); D.HP = 3600; D.ContactDps = 36;
		  D.Color = FLinearColor(0.3f, 0.12f, 0.08f); D.Accent = FLinearColor(1.0f, 0.4f, 0.05f); D.Blurb = TEXT("3600 HP, burns biters 36/s"); }
		{ FUnitDef& D = U(EUnit::Mistspitter); D.Name = TEXT("Mistspitter"); D.HP = 320;
		  D.FireInterval = 1.4f; D.Bolts = 1; D.BoltDamage = 20; D.SprayRange = 4.f; D.SprayDamage = 20;
		  D.Color = FLinearColor(0.35f, 0.45f, 0.85f); D.Accent = FLinearColor(0.85f, 0.8f, 0.7f); D.Blurb = TEXT("Bolt plus piercing mist"); }
		{ FUnitDef& D = U(EUnit::Bouldersling); D.Name = TEXT("Bouldersling"); D.HP = 320;
		  // no splash; after its first hit the boulder bounces on once
		  D.FireInterval = 1.4f; D.Bolts = 1; D.BoltDamage = 40; D.bLobbed = true; D.LobBounces = PrismConst::LobBounces;
		  D.Color = FLinearColor(0.2f, 0.62f, 0.55f); D.Accent = FLinearColor(0.45f, 0.4f, 0.36f); D.Blurb = TEXT("Lobs 40 dmg that bounces on"); }
		{ FUnitDef& D = U(EUnit::Lavasling); D.Name = TEXT("Lavasling"); D.HP = 320;
		  // full damage to the hit enemy, then 9 shards over the 3x3 tiles
		  D.FireInterval = 2.8f; D.Bolts = 1; D.BoltDamage = 60; D.bLobbed = true; D.bLobBurst = true;
		  D.Color = FLinearColor(0.85f, 0.25f, 0.06f); D.Accent = FLinearColor(0.3f, 0.2f, 0.18f); D.Blurb = TEXT("60 dmg shell bursts over 3x3 tiles"); }
		{ FUnitDef& D = U(EUnit::Frostsling); D.Name = TEXT("Frostsling"); D.HP = 320;
		  D.FireInterval = 2.8f; D.Bolts = 1; D.BoltDamage = 40; D.bLobbed = true; D.SplashRadius = 0.3f; D.SplashDamage = 40; D.SlowSec = PrismConst::SlowSeconds;
		  D.Color = FLinearColor(0.6f, 0.85f, 1.0f); D.Accent = FLinearColor(0.45f, 0.4f, 0.36f); D.Blurb = TEXT("Lobs 40 dmg ice, slows"); }
		{ FUnitDef& D = U(EUnit::Slamwall); D.Name = TEXT("Slamwall"); D.HP = 3600;
		  D.SlamDamage = 150; D.SlamInterval = 1.8f;
		  D.Color = FLinearColor(0.38f, 0.42f, 0.28f); D.Accent = FLinearColor(0.5f, 0.45f, 0.5f); D.Blurb = TEXT("3600 HP, slams biters 150"); }
		{ FUnitDef& D = U(EUnit::Frostcap); D.Name = TEXT("Frostcap"); D.HP = 320;
		  D.FireInterval = 1.4f; D.SprayRange = 5.0f; D.SprayDamage = 40; D.SlowSec = PrismConst::SlowSeconds;
		  D.Color = FLinearColor(0.55f, 0.75f, 1.0f); D.Accent = FLinearColor(0.85f, 0.95f, 1.0f); D.Blurb = TEXT("Freezing mist 40 dmg, slows"); }

		// dedicated archetype counters (own design): lane bodies that disarm a movement trick as the
		// enemy passes over, then block it like a wall. They do not fire - the counter IS the body.
		{ FUnitDef& D = U(EUnit::Tethervine); D.Name = TEXT("Tethervine"); D.Cost = 100; D.Cooldown = 15; D.HP = 900;
		  D.bGroundsFliers = true;
		  D.Color = FLinearColor(0.2f, 0.55f, 0.24f); D.Accent = FLinearColor(0.75f, 0.95f, 0.4f); D.Blurb = TEXT("Nets a Drifter down to the ground, then blocks it"); }
		{ FUnitDef& D = U(EUnit::TremorStake); D.Name = TEXT("Tremor Stake"); D.Cost = 75; D.Cooldown = 15; D.HP = 700;
		  D.bSurfacesBurrowers = true;
		  D.Color = FLinearColor(0.45f, 0.32f, 0.2f); D.Accent = FLinearColor(0.85f, 0.6f, 0.3f); D.Blurb = TEXT("Jolts a Burrower up to the surface, then blocks it"); }

		// support base cards (own design): they make the defenders around them last longer, act sooner, or
		// buy them time. None of them fires a shot.
		{ FUnitDef& D = U(EUnit::Mendmoss); D.Name = TEXT("Mendmoss"); D.Cost = 75; D.Cooldown = 15; D.HP = 300;
		  D.HealDps = 12.f; D.HealRadius = 1;
		  D.Color = FLinearColor(0.32f, 0.7f, 0.42f); D.Accent = FLinearColor(0.85f, 1.0f, 0.7f); D.Blurb = TEXT("Mends the 8 defenders around it 12 HP/s"); }
		{ FUnitDef& D = U(EUnit::Chordstone); D.Name = TEXT("Chordstone"); D.Cost = 125; D.Cooldown = 25; D.HP = 1200;
		  D.CadenceAura = 0.85f;
		  D.Color = FLinearColor(0.5f, 0.42f, 0.7f); D.Accent = FLinearColor(0.95f, 0.85f, 0.55f); D.Blurb = TEXT("Its 4 neighbours act 15% sooner"); }
		{ FUnitDef& D = U(EUnit::Gustbell); D.Name = TEXT("Gustbell"); D.Cost = 100; D.Cooldown = 20; D.HP = 400;
		  D.PushTiles = 1.2f; D.PushInterval = 9.f;
		  D.Color = FLinearColor(0.72f, 0.82f, 0.9f); D.Accent = FLinearColor(0.85f, 0.65f, 0.3f); D.Blurb = TEXT("Every 9 s, pushes its lane back 1.2 tiles"); }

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
		  D.Color = FLinearColor(1.0f, 0.95f, 0.5f); D.Accent = FLinearColor(0.2f, 0.88f, 1.0f); D.Blurb = TEXT("Faster Sunlance, bigger glow burst"); }
		{ FUnitDef& D = U(EUnit::Voltstorm); D.Name = TEXT("Voltstorm"); D.HP = 300;   // VoltSpitter + Spark
		  D.FireInterval = 1.2f; D.Bolts = 1; D.BoltDamage = 50; D.SplashRadius = 1.0f; D.SplashDamage = 50;
		  D.ChainCount = 3; D.ChainRange = 2.0f; D.ChainFalloff = 0.6f;   // bolt arcs to 3 more enemies, 2 tiles per jump, 60% damage each jump
		  D.Color = FLinearColor(0.72f, 0.45f, 1.0f); D.Accent = FLinearColor(0.2f, 0.88f, 1.0f); D.Blurb = TEXT("Chain-lightning: arcs to 3 more foes, wide splash"); }
		{ FUnitDef& D = U(EUnit::Magmasling); D.Name = TEXT("Magmasling"); D.HP = 300;   // Lavasling + Cinderpod
		  D.FireInterval = 2.5f; D.Bolts = 1; D.BoltDamage = 100; D.bLobbed = true; D.bLobBurst = true;
		  D.Color = FLinearColor(1.0f, 0.4f, 0.12f); D.Accent = FLinearColor(0.45f, 0.3f, 0.26f); D.Blurb = TEXT("Heavier lobbed magma, bursts on impact"); }
		{ FUnitDef& D = U(EUnit::SlamKeep); D.Name = TEXT("Slam Keep"); D.HP = 6000;   // Slamwall + Slamstone
		  D.SlamDamage = 280; D.SlamInterval = 1.6f;
		  D.Color = FLinearColor(0.52f, 0.56f, 0.4f); D.Accent = FLinearColor(0.65f, 0.6f, 0.65f); D.Blurb = TEXT("6000 HP wall, slams harder and faster"); }
		{ FUnitDef& D = U(EUnit::Maweater); D.Name = TEXT("Maweater"); D.HP = 300;   // Fangspitter + Gulpvine
		  D.FireInterval = 2.5f; D.Bolts = 1; D.BoltDamage = 130; D.SwallowRange = 1.6f; D.ChewTime = 16;
		  D.Color = FLinearColor(0.78f, 0.25f, 0.72f); D.Accent = FLinearColor(0.2f, 0.88f, 1.0f); D.Blurb = TEXT("Bigger bite, swallows faster"); }
		{ FUnitDef& D = U(EUnit::Permasling); D.Name = TEXT("Permasling"); D.HP = 300;   // Frostsling + Rime
		  D.FireInterval = 2.5f; D.Bolts = 1; D.BoltDamage = 70; D.bLobbed = true; D.SplashRadius = 0.4f; D.SplashDamage = 70; D.SlowSec = PrismConst::SlowSeconds;
		  D.Color = FLinearColor(0.75f, 0.92f, 1.0f); D.Accent = FLinearColor(0.6f, 0.55f, 0.5f); D.Blurb = TEXT("Heavy lobbed frost splash, slows"); }
		// third wave of tier-2 apex fusions: each scales up its own parent fusion's wired field shape
		{ FUnitDef& D = U(EUnit::Forkstorm); D.Name = TEXT("Forkstorm"); D.HP = 300;   // ForkSpitter + Spark
		  D.FireInterval = 1.0f; D.Bolts = 2; D.BoltDamage = 30; D.BackBolts = 3; D.BoltSpacing = 0.12f;
		  D.Color = FLinearColor(0.2f, 0.9f, 0.78f); D.Accent = FLinearColor(0.85f, 0.4f, 1.0f); D.Blurb = TEXT("2 bolts ahead and 3 behind, fast"); }
		{ FUnitDef& D = U(EUnit::Boulderstorm); D.Name = TEXT("Boulderstorm"); D.HP = 300;   // Bouldersling + Pebblesling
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
		{ FUnitDef& D = U(EUnit::Cinderboulder); D.Name = TEXT("Cinderboulder"); D.HP = 300;   // Bouldersling + Cinderpod: fiery bouncing lob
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
		  D.Color = FLinearColor(1.0f, 0.78f, 0.28f); D.Accent = FLinearColor(1.0f, 0.95f, 0.6f); D.Blurb = TEXT("90 dmg bolts, +90 glow every 16 s"); D.Sig = EUltSig::Sunbank; D.SigName = TEXT("Sunbank"); D.SigText = TEXT("Sunbank: banks its glow drops; every 3rd drop fires a beam down its lane for 600 and pays out the whole bank"); }
		{ FUnitDef& D = U(EUnit::Stormlattice); D.Name = TEXT("Stormlattice"); D.Cost = 350; D.HP = 600;   // Voltstorm + Rimestorm; Cost = fusion fee
		  D.FireInterval = 1.0f; D.Bolts = 2; D.BoltDamage = 45; D.SplashRadius = 1.0f; D.SplashDamage = 45;
		  D.ChainCount = 4; D.ChainRange = 2.2f; D.ChainFalloff = 0.65f; D.SlowSec = PrismConst::SlowSeconds; D.bFreezeMeter = true;
		  D.Color = FLinearColor(0.5f, 0.7f, 1.0f); D.Accent = FLinearColor(0.85f, 0.95f, 1.0f); D.Blurb = TEXT("Freezing chain storm, arcs to 4 foes"); D.Sig = EUltSig::LatticeArc; D.SigName = TEXT("Lattice Arc"); D.SigText = TEXT("Lattice Arc: links to the nearest other Stormlattice; every 2 s an arc hits every foe in the rectangle between them for 60"); }
		{ FUnitDef& D = U(EUnit::Aegisfold); D.Name = TEXT("Aegisfold"); D.Cost = 300; D.HP = 24000;   // Bulwark + Ironclad; Cost = fusion fee
		  D.FireInterval = 1.2f; D.Bolts = 4; D.BoltDamage = 30; D.ContactDps = 40;
		  D.Color = FLinearColor(0.5f, 0.48f, 0.6f); D.Accent = FLinearColor(0.3f, 0.95f, 1.0f); D.Blurb = TEXT("24000 HP fortress, 4 bolts, burns biters"); D.Sig = EUltSig::Wardshare; D.SigName = TEXT("Wardshare"); D.SigText = TEXT("Wardshare: takes half the bite, smash, lob and burst damage aimed at the 8 tiles around it (never from another Aegisfold)"); }
		{ FUnitDef& D = U(EUnit::Cinderfall); D.Name = TEXT("Cinderfall"); D.Cost = 300; D.HP = 300;   // Cindermortar + Magmasling; Cost = fusion fee
		  D.FireInterval = 1.0f; D.Bolts = 1; D.bLobbed = true; D.BoltDamage = 150; D.SplashRadius = 1.4f; D.SplashDamage = 150;
		  D.Color = FLinearColor(0.95f, 0.28f, 0.04f); D.Accent = FLinearColor(1.0f, 0.78f, 0.3f); D.Blurb = TEXT("Lobbed 150 dmg, wide splash"); D.Sig = EUltSig::Emberbed; D.SigName = TEXT("Emberbed"); D.SigText = TEXT("Emberbed: each shell leaves its impact tile burning for 4 s, 20 dmg every 0.5 s to ground foes on it"); }
		{ FUnitDef& D = U(EUnit::Hoarveil); D.Name = TEXT("Hoarveil"); D.Cost = 300; D.HP = 300;   // Blizzard + Whiteout; Cost = fusion fee
		  D.FireInterval = 1.2f; D.SprayRange = 7.0f; D.SprayDamage = 95; D.SlowSec = PrismConst::SlowSeconds;
		  D.Color = FLinearColor(0.82f, 0.92f, 1.0f); D.Accent = FLinearColor(0.6f, 0.75f, 1.0f); D.Blurb = TEXT("Freezing mist 95 dmg, long range"); D.Sig = EUltSig::BrittleLane; D.SigName = TEXT("Brittle Lane"); D.SigText = TEXT("Brittle Lane: a frozen foe in its lane hit for 10+ cracks for +150 (freeze ends); a chilled one for +30"); }
		{ FUnitDef& D = U(EUnit::Quakespire); D.Name = TEXT("Quakespire"); D.Cost = 250; D.HP = 9000;   // SlamKeep + Thornkeep; Cost = fusion fee
		  D.SlamDamage = 360; D.SlamInterval = 1.4f; D.ContactDps = 50;
		  D.Color = FLinearColor(0.36f, 0.3f, 0.34f); D.Accent = FLinearColor(0.9f, 0.45f, 1.0f); D.Blurb = TEXT("9000 HP, slams 360, thorns 50/s"); D.Sig = EUltSig::Aftershock; D.SigName = TEXT("Aftershock"); D.SigText = TEXT("Aftershock: each slam also hits ground foes up to 3 more tiles up its lane for half damage"); }
		// ---- Phase 4 fusions (gated recipes; Cost 0 like every other tier-1 fusion and apex). The bolt look rule
		// (Color.R > 0.8 = fire) holds: the frost units keep R low, the ember units keep it high.
		{ FUnitDef& D = U(EUnit::Frostwick); D.Name = TEXT("Frostwick"); D.HP = 400;   // Glowbud + Rime
		  D.GlowInterval = 24; D.GlowAmount = 25; D.GlowFirst = 6; D.bSlowBiters = true;
		  D.Color = FLinearColor(0.62f, 0.85f, 1.0f); D.Accent = FLinearColor(1.0f, 0.78f, 0.25f); D.Blurb = TEXT("+25 glow every 24 s, chills biters"); }
		{ FUnitDef& D = U(EUnit::Embermist); D.Name = TEXT("Embermist"); D.HP = 300;   // Flare + Mistcap
		  D.FireInterval = 1.8f; D.SprayRange = 2.5f; D.SprayDamage = 30;
		  D.Color = FLinearColor(0.92f, 0.36f, 0.22f); D.Accent = FLinearColor(0.55f, 0.3f, 0.75f); D.Blurb = TEXT("Ember mist 30 dmg, 2.5 tiles, through shields"); }
		{ FUnitDef& D = U(EUnit::Rimejaw); D.Name = TEXT("Rimejaw"); D.HP = 300;   // Rime + Gulpvine
		  D.SwallowRange = 1.2f; D.ChewTime = 30; D.FreezeSec = 2;
		  D.Color = FLinearColor(0.45f, 0.7f, 0.95f); D.Accent = FLinearColor(0.85f, 0.95f, 1.0f); D.Blurb = TEXT("Swallows a foe, freezes the 3x3 around it"); }
		{ FUnitDef& D = U(EUnit::Skipshard); D.Name = TEXT("Skipshard"); D.HP = 300;   // Spark + Pebblesling
		  D.FireInterval = 2.6f; D.Bolts = 1; D.BoltDamage = 40; D.bLobbed = true; D.LobBounces = 2;
		  D.Color = FLinearColor(0.62f, 0.45f, 0.95f); D.Accent = FLinearColor(0.45f, 0.4f, 0.36f); D.Blurb = TEXT("Lobs a 40 dmg shard that skips twice"); }
		{ FUnitDef& D = U(EUnit::Slagcairn); D.Name = TEXT("Slagcairn"); D.HP = 2400;   // Cinderpod (placed) + Slamstone
		  D.SlamDamage = 60; D.SlamInterval = 2.5f; D.ContactDps = 20;
		  D.Color = FLinearColor(0.85f, 0.32f, 0.12f); D.Accent = FLinearColor(0.3f, 0.26f, 0.24f); D.Blurb = TEXT("2400 HP, slams 60, burns biters"); }
		{ FUnitDef& D = U(EUnit::Quarrystone); D.Name = TEXT("Quarrystone"); D.HP = 2000;   // Slamstone (placed) + Cinderpod
		  D.FireInterval = 3.5f; D.Bolts = 1; D.BoltDamage = 35; D.bLobbed = true;
		  D.Color = FLinearColor(0.5f, 0.47f, 0.4f); D.Accent = FLinearColor(0.95f, 0.45f, 0.15f); D.Blurb = TEXT("2000 HP wall that lobs 35 dmg"); }
		{ FUnitDef& D = U(EUnit::Hoarlight); D.Name = TEXT("Hoarlight"); D.HP = 300;   // Frostwick + Rime; triad Glowbud + Mistcap beside Rime
		  D.GlowInterval = 20; D.GlowAmount = 50; D.GlowFirst = 6; D.bSlowBiters = true; D.FreezeSec = 1.5f;
		  D.Color = FLinearColor(0.72f, 0.9f, 1.0f); D.Accent = FLinearColor(1.0f, 0.9f, 0.55f); D.Blurb = TEXT("+50 glow every 20 s, freezes biters"); }
		{ FUnitDef& D = U(EUnit::Cinderveil); D.Name = TEXT("Cinderveil"); D.HP = 300;   // Embermist + Flare; triad Flare + Gulpvine beside Mistcap
		  D.FireInterval = 1.8f; D.SprayRange = 3.5f; D.SprayDamage = 55; D.SplashDamage = 20; D.SplashRadius = 0.6f;
		  D.Color = FLinearColor(0.95f, 0.3f, 0.12f); D.Accent = FLinearColor(1.0f, 0.75f, 0.3f); D.Blurb = TEXT("Ember veil 55 dmg, 3.5 tiles, splashes 20"); }

		// ---- counter fusions (gated by the third Facet-shop recipe row; Cost 0 like every other fusion). They carry
		// the Tethervine's grounding and the Tremor Stake's surfacing past the counter's own tile.
		{ FUnitDef& D = U(EUnit::Snarebolt); D.Name = TEXT("Snarebolt"); D.HP = 320;   // Tethervine + Spitter
		  D.FireInterval = 1.4f; D.Bolts = 1; D.BoltDamage = 20; D.bBoltGrounds = true;
		  D.Color = FLinearColor(0.28f, 0.68f, 0.34f); D.Accent = FLinearColor(0.75f, 0.95f, 0.4f); D.Blurb = TEXT("20 dmg bolts that hit fliers and pull them down"); }
		{ FUnitDef& D = U(EUnit::Netwall); D.Name = TEXT("Netwall"); D.HP = 3600;   // Tethervine + Basalt
		  D.bGroundsFliers = true; D.GroundRowReach = 1;
		  D.Color = FLinearColor(0.3f, 0.42f, 0.3f); D.Accent = FLinearColor(0.7f, 0.92f, 0.45f); D.Blurb = TEXT("3600 HP, nets fliers over its lane and both beside it"); }
		{ FUnitDef& D = U(EUnit::Quakesling); D.Name = TEXT("Quakesling"); D.HP = 320;   // Tremor Stake + Pebblesling
		  D.FireInterval = 2.8f; D.Bolts = 1; D.BoltDamage = 40; D.bLobbed = true; D.bLobSurfaces = true;
		  D.Color = FLinearColor(0.55f, 0.4f, 0.24f); D.Accent = FLinearColor(0.85f, 0.6f, 0.3f); D.Blurb = TEXT("Lobs 40 dmg, jolts burrowers up across the 3x3"); }
		{ FUnitDef& D = U(EUnit::Faultfang); D.Name = TEXT("Faultfang"); D.HP = 1200;   // Tremor Stake (placed) + Slamstone
		  D.bSurfacesBurrowers = true; D.SurfaceSlam = 1700;
		  D.Color = FLinearColor(0.42f, 0.36f, 0.24f); D.Accent = FLinearColor(0.9f, 0.55f, 0.25f); D.Blurb = TEXT("Surfaces a burrower and slams it for 1700"); }
		{ FUnitDef& D = U(EUnit::Skyweave); D.Name = TEXT("Skyweave"); D.HP = 320;   // triad Netwall + Mistcap beside Spitter
		  D.FireInterval = 1.6f; D.SprayRange = 4.f; D.SprayDamage = 35; D.bSprayGrounds = true;
		  D.Color = FLinearColor(0.4f, 0.72f, 0.6f); D.Accent = FLinearColor(0.8f, 0.7f, 1.0f); D.Blurb = TEXT("Mist 35 dmg, 4 tiles, grounds fliers, through shields"); }
		{ FUnitDef& D = U(EUnit::Riftmortar); D.Name = TEXT("Riftmortar"); D.HP = 320;   // Quakesling + Cinderpod
		  D.FireInterval = 3.2f; D.Bolts = 1; D.BoltDamage = 80; D.bLobbed = true; D.bLobSurfaces = true; D.RiftSec = 8.f;
		  D.Color = FLinearColor(0.88f, 0.34f, 0.12f); D.Accent = FLinearColor(0.45f, 0.32f, 0.2f); D.Blurb = TEXT("Lobs 80 dmg, opens a 2-tile crack burrowers can't pass"); }

		// ---- refractors (own design): base cards that fire nothing. A friendly straight bolt crossing the centre of
		// their tile is reshaped, each effect at most once per bolt (TickBolts); lobs fly over them untouched.
		{ FUnitDef& D = U(EUnit::Splitbend); D.Name = TEXT("Splitbend"); D.Cost = 125; D.Cooldown = 15; D.HP = 300;
		  D.bBendSplit = true; D.BendSplitShare = 0.5f;
		  D.Color = FLinearColor(0.55f, 0.85f, 0.95f); D.Accent = FLinearColor(0.95f, 0.75f, 1.0f); D.Blurb = TEXT("Fans passing bolts to the lanes beside it at half damage"); }
		{ FUnitDef& D = U(EUnit::Ardentbend); D.Name = TEXT("Ardentbend"); D.Cost = 100; D.Cooldown = 15; D.HP = 300;
		  D.BendDamageMult = 1.5f; D.BendBurnRadius = 0.5f; D.BendBurnShare = 0.25f;
		  D.Color = FLinearColor(0.95f, 0.45f, 0.18f); D.Accent = FLinearColor(1.0f, 0.85f, 0.45f); D.Blurb = TEXT("Passing bolts hit 50% harder and scorch around the hit"); }
		{ FUnitDef& D = U(EUnit::Slowbend); D.Name = TEXT("Slowbend"); D.Cost = 75; D.Cooldown = 15; D.HP = 300;
		  D.BendSlowSec = PrismConst::SlowSeconds;
		  D.Color = FLinearColor(0.5f, 0.75f, 1.0f); D.Accent = FLinearColor(0.85f, 0.95f, 1.0f); D.Blurb = TEXT("Passing bolts chill whatever they hit"); }
		// ---- refractor fusions (tier 1, always open): each keeps its support's whole job and adds a refractor's bend
		{ FUnitDef& D = U(EUnit::Mossfan); D.Name = TEXT("Mossfan"); D.HP = 600;   // Splitbend + Mendmoss
		  D.HealDps = 12.f; D.HealRadius = 1; D.bBendSplit = true; D.BendSplitShare = 0.5f;
		  D.Color = FLinearColor(0.4f, 0.8f, 0.62f); D.Accent = FLinearColor(0.85f, 0.8f, 1.0f); D.Blurb = TEXT("Mends the 8 around it 12 HP/s, fans passing bolts"); }
		{ FUnitDef& D = U(EUnit::Kindlechord); D.Name = TEXT("Kindlechord"); D.HP = 1500;   // Ardentbend + Chordstone
		  D.CadenceAura = 0.85f; D.BendDamageMult = 1.5f; D.BendBurnRadius = 0.5f; D.BendBurnShare = 0.25f;
		  D.Color = FLinearColor(0.75f, 0.42f, 0.5f); D.Accent = FLinearColor(1.0f, 0.82f, 0.45f); D.Blurb = TEXT("Speeds neighbours 15%, passing bolts hit 50% harder"); }
		{ FUnitDef& D = U(EUnit::Rimetoll); D.Name = TEXT("Rimetoll"); D.HP = 600;   // Slowbend + Gustbell
		  D.PushTiles = 1.2f; D.PushInterval = 9.f; D.BendSlowSec = PrismConst::SlowSeconds;
		  D.Color = FLinearColor(0.62f, 0.82f, 1.0f); D.Accent = FLinearColor(0.85f, 0.7f, 0.4f); D.Blurb = TEXT("Tolls its lane back 1.2 tiles every 9 s, chills bolts"); }
		// ---- triad hybrids: each mixes three elements and is made only by a triad (Cost 0 like every fusion)
		{ FUnitDef& D = U(EUnit::Scaldcrag); D.Name = TEXT("Scaldcrag"); D.HP = 2400;   // column triad Rime + Cinderpod over Basalt
		  D.FireInterval = 1.6f; D.SprayRange = 2.5f; D.SprayDamage = 40; D.SlowSec = PrismConst::SlowSeconds;
		  D.Color = FLinearColor(0.5f, 0.56f, 0.64f); D.Accent = FLinearColor(1.0f, 0.5f, 0.2f); D.Blurb = TEXT("2400 HP steam wall: scalds 2.5 tiles for 40, slows"); }
		{ FUnitDef& D = U(EUnit::Arcthistle); D.Name = TEXT("Arcthistle"); D.HP = 400;   // column triad Spark Trap + Mistcap over Gulpvine
		  D.FireInterval = 1.5f; D.Bolts = 1; D.BoltDamage = 40; D.ChainCount = 2; D.ChainRange = 2.0f; D.ChainFalloff = 0.6f;
		  D.SprayRange = 3.0f; D.SprayDamage = 25; D.ContactDps = 15;
		  D.Color = FLinearColor(0.42f, 0.78f, 0.5f); D.Accent = FLinearColor(0.75f, 0.45f, 1.0f); D.Blurb = TEXT("40 dmg bolt arcs to 2 foes, mist 25 over 3 tiles, thorns 15/s"); }
		{ FUnitDef& D = U(EUnit::Sunforge); D.Name = TEXT("Sunforge"); D.HP = 1500;   // lane triad Glowbud + Flare beside Slamstone
		  D.GlowInterval = 20; D.GlowAmount = 25; D.GlowFirst = 6; D.SlamDamage = 140; D.SlamInterval = 1.8f;
		  D.Color = FLinearColor(1.0f, 0.56f, 0.18f); D.Accent = FLinearColor(0.42f, 0.38f, 0.34f); D.Blurb = TEXT("+25 glow every 20 s, slams biters for 140"); }
		return T;
	}

	TArray<FEnemyDef> BuildEnemies()
	{
		// the Murk roster (Prism Keep tuning)
		TArray<FEnemyDef> T;
		T.SetNum((int32)EEnemy::Count);
		{ FEnemyDef& E = T[(int32)EEnemy::Murkling]; E.Name = TEXT("Murkling"); E.HP = 250; E.Speed = 0.25f; E.BiteDps = 50;
		  E.Points = 50; E.Weight = 4000; E.FirstWave = 1; E.Scale = 1.f;
		  E.Color = FLinearColor(0.26f, 0.08f, 0.32f); }
		{ FEnemyDef& E = T[(int32)EEnemy::Shellback]; E.Name = TEXT("Shellback"); E.HP = 250; E.Armor = 340; E.Speed = 0.25f; E.BiteDps = 50;
		  E.Points = 75; E.Weight = 4000; E.FirstWave = 2; E.Scale = 1.f;
		  E.Color = FLinearColor(0.26f, 0.08f, 0.32f); E.ShellColor = FLinearColor(0.5f, 0.42f, 0.28f); }
		{ FEnemyDef& E = T[(int32)EEnemy::Skitter]; E.Name = TEXT("Skitter"); E.HP = 660; E.Speed = 0.55f; E.BiteDps = 50;
		  E.Points = 100; E.Weight = 1800; E.FirstWave = 2; E.Scale = 0.8f;
		  E.Color = FLinearColor(0.14f, 0.36f, 0.12f); }
		{ FEnemyDef& E = T[(int32)EEnemy::Ironhusk]; E.Name = TEXT("Ironhusk"); E.HP = 250; E.Armor = 1000; E.Speed = 0.22f; E.BiteDps = 50;
		  E.Points = 125; E.Weight = 3000; E.FirstWave = 4; E.Scale = 1.05f;
		  E.Color = FLinearColor(0.26f, 0.08f, 0.32f); E.ShellColor = FLinearColor(0.6f, 0.63f, 0.68f); }
		{ FEnemyDef& E = T[(int32)EEnemy::Brute]; E.Name = TEXT("Brute"); E.HP = 3300; E.Speed = 0.18f; E.BiteDps = 0; E.SmashDamage = 1700; E.SmashInterval = 2.5f;
		  E.Points = 300; E.Weight = 1500; E.FirstWave = 10; E.Scale = 1.6f; E.Color = FLinearColor(0.42f, 0.05f, 0.12f); E.bBoss = true; E.bThrowsImp = true; }
		{ FEnemyDef& E = T[(int32)EEnemy::Flagbearer]; E.Name = TEXT("Flagbearer"); E.HP = 250; E.Speed = 0.3f; E.BiteDps = 50;
		  E.Points = 75; E.Weight = 1000; E.FirstWave = 1; E.Scale = 1.f; E.bFlag = true;
		  E.Color = FLinearColor(0.26f, 0.08f, 0.32f); E.ShellColor = FLinearColor(0.85f, 0.2f, 0.25f); }
		{ FEnemyDef& E = T[(int32)EEnemy::Pagehusk]; E.Name = TEXT("Pagehusk"); E.HP = 250; E.Shield = 220; E.Speed = 0.25f; E.RageSpeed = 0.55f; E.BiteDps = 50;
		  E.Points = 75; E.Weight = 1000; E.FirstWave = 2; E.Scale = 1.f;
		  E.Color = FLinearColor(0.3f, 0.1f, 0.3f); E.ShellColor = FLinearColor(0.9f, 0.86f, 0.74f); }
		{ FEnemyDef& E = T[(int32)EEnemy::Doorguard]; E.Name = TEXT("Doorguard"); E.HP = 250; E.Shield = 1000; E.Speed = 0.22f; E.BiteDps = 50;
		  E.Points = 100; E.Weight = 3200; E.FirstWave = 4; E.Scale = 1.05f;
		  E.Color = FLinearColor(0.26f, 0.08f, 0.32f); E.ShellColor = FLinearColor(0.55f, 0.58f, 0.62f); }
		{ FEnemyDef& E = T[(int32)EEnemy::Charger]; E.Name = TEXT("Charger"); E.HP = 250; E.Armor = 1300; E.Speed = 0.5f; E.BiteDps = 50;
		  E.Points = 175; E.Weight = 2000; E.FirstWave = 7; E.Scale = 1.15f;
		  E.Color = FLinearColor(0.26f, 0.08f, 0.32f); E.ShellColor = FLinearColor(0.75f, 0.12f, 0.12f); }
		{ FEnemyDef& E = T[(int32)EEnemy::Imp]; E.Name = TEXT("Imp"); E.HP = 250; E.Speed = 0.4f; E.BiteDps = 50;
		  E.Points = 50; E.Weight = 1000; E.FirstWave = 10; E.Scale = 0.6f;
		  E.Color = FLinearColor(0.34f, 0.1f, 0.38f); }
		// the final boss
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
		// ---- Phase 4: ten new Murk foes - my own designs, each with one distinct mechanic (spec B1)
		{ FEnemyDef& E = T[(int32)EEnemy::Gleamhoarder]; E.Name = TEXT("Gleamhoarder"); E.HP = 260; E.Speed = 0.32f; E.BiteDps = 45;
		  E.bHoards = true;   // scoops loose motes ahead of it (up to 3) and carries them off the right edge
		  E.Points = 75; E.Weight = 600; E.FirstWave = 3; E.Scale = 1.0f;
		  E.Color = FLinearColor(0.3f, 0.2f, 0.1f); E.ShellColor = FLinearColor(1.f, 0.8f, 0.32f); }   // a dun hide and a sack lit gold by what it stole
		{ FEnemyDef& E = T[(int32)EEnemy::Veilshade]; E.Name = TEXT("Veilshade"); E.HP = 220; E.Speed = 0.30f; E.BiteDps = 45;
		  E.CloakUntil = 2.0f;   // straight bolts cannot pick it until it is near a defender or something splashes it
		  E.Points = 70; E.Weight = 700; E.FirstWave = 3; E.Scale = 0.95f;
		  E.Color = FLinearColor(0.18f, 0.14f, 0.3f); E.ShellColor = FLinearColor(0.6f, 0.62f, 0.95f); }  // a dusk-violet hood under a pale veil
		{ FEnemyDef& E = T[(int32)EEnemy::Ashwraith]; E.Name = TEXT("Ashwraith"); E.HP = 300; E.Speed = 0.38f; E.BiteDps = 45;
		  E.bChillProof = true;   // no slow, no freeze meter, no freeze
		  E.Points = 80; E.Weight = 600; E.FirstWave = 4; E.Scale = 1.0f;
		  E.Color = FLinearColor(0.28f, 0.1f, 0.08f); E.ShellColor = FLinearColor(1.f, 0.5f, 0.15f); }    // charcoal with ember-tipped shards
		{ FEnemyDef& E = T[(int32)EEnemy::Skein]; E.Name = TEXT("Skein"); E.HP = 280; E.Speed = 0.28f; E.BiteDps = 45;
		  E.ShiftAtX = 5.0f;   // slides once to the quieter neighbouring lane when it reaches the fifth column
		  E.Points = 70; E.Weight = 600; E.FirstWave = 3; E.Scale = 1.0f;
		  E.Color = FLinearColor(0.2f, 0.26f, 0.36f); E.ShellColor = FLinearColor(0.55f, 0.85f, 0.8f); }  // twin slate bodies bound by a teal thread
		{ FEnemyDef& E = T[(int32)EEnemy::Gloamer]; E.Name = TEXT("Gloamer"); E.HP = 400; E.Armor = 50; E.Speed = 0.22f; E.BiteDps = 45;
		  E.DimRadius = 1.5f;   // producers within 1.5 tiles (its lane and the two beside it) stop making glow
		  E.Points = 90; E.Weight = 500; E.FirstWave = 4; E.Scale = 1.05f;
		  E.Color = FLinearColor(0.1f, 0.08f, 0.14f); E.ShellColor = FLinearColor(0.36f, 0.3f, 0.5f); }   // near-black, carrying a lantern that eats light
		{ FEnemyDef& E = T[(int32)EEnemy::Stillcrust]; E.Name = TEXT("Stillcrust"); E.HP = 500; E.Armor = 150; E.Speed = 0.20f; E.BiteDps = 40;
		  E.CalcifySec = 3.f; E.CalcifyInterval = 6.f;   // each bite turns the defender to stone for 3 s (once per 6 s)
		  E.Points = 100; E.Weight = 400; E.FirstWave = 4; E.Scale = 1.15f;
		  E.Color = FLinearColor(0.3f, 0.28f, 0.26f); E.ShellColor = FLinearColor(0.62f, 0.6f, 0.56f); }  // grey stone over a dull body
		{ FEnemyDef& E = T[(int32)EEnemy::Broodmire]; E.Name = TEXT("Broodmire"); E.HP = 900; E.Speed = 0.18f; E.BiteDps = 40;
		  E.SummonInterval = 7.f; E.SummonInto = EEnemy::Murkling; E.SummonCap = 4;   // hatches a Murkling behind it every 7 s, four alive at most
		  E.Points = 160; E.Weight = 250; E.FirstWave = 6; E.Scale = 1.4f;
		  E.Color = FLinearColor(0.2f, 0.24f, 0.12f); E.ShellColor = FLinearColor(0.5f, 0.62f, 0.3f); }   // a bog-green brood sac
		{ FEnemyDef& E = T[(int32)EEnemy::Murkbloat]; E.Name = TEXT("Murkbloat"); E.HP = 350; E.Speed = 0.24f; E.BiteDps = 45;
		  E.DeathBlast = 120.f; E.DeathBlastRadius = 1;   // bursts on death across a 3x3 of defenders - unless it dies frozen
		  E.Points = 85; E.Weight = 500; E.FirstWave = 4; E.Scale = 1.2f;
		  E.Color = FLinearColor(0.36f, 0.12f, 0.36f); E.ShellColor = FLinearColor(0.95f, 0.4f, 0.8f); }  // swollen plum skin over a hot pink core
		{ FEnemyDef& E = T[(int32)EEnemy::Ebbrise]; E.Name = TEXT("Ebbrise"); E.HP = 240; E.Speed = 0.30f; E.BiteDps = 45;
		  E.ReviveFrac = 0.5f; E.ReviveDelay = 2.5f;   // sinks on its first death and rises again at half health, unless splashed while down
		  E.Points = 80; E.Weight = 500; E.FirstWave = 4; E.Scale = 1.0f;
		  E.Color = FLinearColor(0.08f, 0.22f, 0.3f); E.ShellColor = FLinearColor(0.35f, 0.8f, 0.95f); }  // deep-water body with a bright tidal rim
		{ FEnemyDef& E = T[(int32)EEnemy::Gloomwright]; E.Name = TEXT("Gloomwright"); E.HP = 3200; E.Armor = 200; E.Shield = 600; E.Speed = 0.14f; E.RageSpeed = 0.22f; E.BiteDps = 80;
		  E.bFlankable = true; E.bWide = true; E.bMiniBoss = true;   // a crowned wall: flank its shield, and it calls Veilshades ahead of it
		  E.SummonInterval = 12.f; E.SummonInto = EEnemy::Veilshade;
		  E.Points = 400; E.Weight = 0; E.FirstWave = 9999; E.Scale = 2.0f;   // placed by hand (level finales, the Vigil, deep Endless), never rolled
		  E.Color = FLinearColor(0.14f, 0.06f, 0.2f); E.ShellColor = FLinearColor(0.62f, 0.5f, 0.85f); }
		// ---- content batch: back-row and lane-tricking foes, plus the first water-only foe
		{ FEnemyDef& E = T[(int32)EEnemy::Slingwretch]; E.Name = TEXT("Slingwretch"); E.HP = 220; E.Speed = 0.26f; E.BiteDps = 30;
		  E.LobStopX = 7.5f; E.LobInterval = 4.f; E.LobDamage = 90.f;   // halts near column 7 and lobs a clot at the rearmost defender every 4 s
		  E.Points = 90; E.Weight = 450; E.FirstWave = 4; E.Scale = 0.95f;
		  E.Color = FLinearColor(0.3f, 0.14f, 0.1f); E.ShellColor = FLinearColor(0.75f, 0.42f, 0.2f); }   // rust-brown, with a sling of clots
		{ FEnemyDef& E = T[(int32)EEnemy::Kitewing]; E.Name = TEXT("Kitewing"); E.HP = 300; E.Speed = 0.32f; E.BiteDps = 30;
		  E.bFlies = true; E.CarryDrop = EEnemy::Murkling; E.DropAtX = 6.f; E.DropToX = 2.f;   // drops its Murkling at column 2 once it reaches column 6
		  E.Points = 110; E.Weight = 400; E.FirstWave = 5; E.Scale = 0.9f;
		  E.Color = FLinearColor(0.16f, 0.2f, 0.34f); E.ShellColor = FLinearColor(0.6f, 0.72f, 0.95f); }  // a slate kite of stretched membrane
		{ FEnemyDef& E = T[(int32)EEnemy::Rootgnaw]; E.Name = TEXT("Rootgnaw"); E.HP = 450; E.Speed = 0.22f; E.BiteDps = 40;
		  E.ChewSec = 3.f; E.SealSec = 20.f;   // left chewing its first defender for 3 s, it seals that tile for 20 s
		  E.Points = 100; E.Weight = 400; E.FirstWave = 4; E.Scale = 1.05f;
		  E.Color = FLinearColor(0.24f, 0.18f, 0.1f); E.ShellColor = FLinearColor(0.85f, 0.78f, 0.55f); }  // bark-dark hide over pale gnawing teeth
		{ FEnemyDef& E = T[(int32)EEnemy::Brinecrawler]; E.Name = TEXT("Brinecrawler"); E.HP = 380; E.Speed = 0.27f; E.BiteDps = 45;
		  E.bWaterOnly = true; E.RaftSinkFrac = 0.4f;   // water lanes only: sinks the first raft it meets (40% of max HP) unless a Tethervine holds it
		  E.Points = 110; E.Weight = 500; E.FirstWave = 4; E.Scale = 1.0f;
		  E.Color = FLinearColor(0.06f, 0.2f, 0.22f); E.ShellColor = FLinearColor(0.3f, 0.75f, 0.65f); }  // a brine-green crawler with a barnacled back
		// ---- world boss bodies: never rolled into waves (Weight 0), spawned only through Bosses()
		{ FEnemyDef& E = T[(int32)EEnemy::Hollowsun]; E.Name = TEXT("Hollowsun"); E.HP = 4500; E.Speed = 0.16f; E.BiteDps = 90;
		  E.Points = 900; E.Weight = 0; E.FirstWave = 9999; E.Scale = 1.5f; E.bBoss = true;
		  E.Color = FLinearColor(0.12f, 0.08f, 0.05f); E.ShellColor = FLinearColor(1.f, 0.72f, 0.25f); }  // a dark core inside a burning ring
		{ FEnemyDef& E = T[(int32)EEnemy::Lanternwyrm]; E.Name = TEXT("Lanternwyrm"); E.HP = 7500; E.Speed = 0.18f; E.BiteDps = 110;
		  E.Points = 1100; E.Weight = 0; E.FirstWave = 9999; E.Scale = 1.5f; E.bBoss = true;
		  E.Color = FLinearColor(0.1f, 0.14f, 0.2f); E.ShellColor = FLinearColor(0.4f, 1.f, 0.85f); }  // night-blue coils hung with sea-green lanterns
		{ FEnemyDef& E = T[(int32)EEnemy::Greyshroud]; E.Name = TEXT("Greyshroud"); E.HP = 10000; E.Speed = 0.15f; E.BiteDps = 120;
		  E.Points = 1300; E.Weight = 0; E.FirstWave = 9999; E.Scale = 1.6f; E.bBoss = true;
		  E.Color = FLinearColor(0.42f, 0.45f, 0.5f); E.ShellColor = FLinearColor(0.8f, 0.84f, 0.88f); }  // layered grey robes over nothing at all
		// ---- content breadth: one foe per new world (rolled only where a level's NewFoes names it), then the two world bosses
		{ FEnemyDef& E = T[(int32)EEnemy::Slagmite]; E.Name = TEXT("Slagmite"); E.HP = 520; E.Speed = 0.22f; E.BiteDps = 40;
		  E.VentMend = 0.35f;   // a vent flare under it mends 35% of its max HP and hastens it for a few seconds
		  E.Points = 100; E.Weight = 450; E.FirstWave = 3; E.Scale = 1.0f;
		  E.Color = FLinearColor(0.16f, 0.1f, 0.08f); E.ShellColor = FLinearColor(1.f, 0.45f, 0.15f); }  // a crust of cooling slag, cracked with glowing seams
		{ FEnemyDef& E = T[(int32)EEnemy::Gulfskipper]; E.Name = TEXT("Gulfskipper"); E.HP = 300; E.Speed = 0.3f; E.BiteDps = 35;
		  E.GapSpeedMult = 3.f;   // skips across a broken causeway column at three times its pace
		  E.Points = 90; E.Weight = 450; E.FirstWave = 3; E.Scale = 0.9f;
		  E.Color = FLinearColor(0.12f, 0.18f, 0.26f); E.ShellColor = FLinearColor(0.6f, 0.85f, 1.f); }  // a long-legged spray-blue skipper
		{ FEnemyDef& E = T[(int32)EEnemy::Scoriarch]; E.Name = TEXT("Scoriarch"); E.HP = 9000; E.Speed = 0.15f; E.BiteDps = 110;
		  E.Points = 1200; E.Weight = 0; E.FirstWave = 9999; E.Scale = 1.55f; E.bBoss = true;
		  E.Color = FLinearColor(0.14f, 0.08f, 0.06f); E.ShellColor = FLinearColor(1.f, 0.5f, 0.18f); }  // a slag mound crowned with furnace light
		{ FEnemyDef& E = T[(int32)EEnemy::Spanbreaker]; E.Name = TEXT("Spanbreaker"); E.HP = 11000; E.Speed = 0.14f; E.BiteDps = 120;
		  E.Points = 1300; E.Weight = 0; E.FirstWave = 9999; E.Scale = 1.6f; E.bBoss = true;
		  E.Color = FLinearColor(0.2f, 0.26f, 0.32f); E.ShellColor = FLinearColor(0.7f, 0.9f, 1.f); }  // a pier-legged hulk of wet stone
		// ---- content breadth: the lane-weaving and walk-outward movement family (each with its own answer)
		{ FEnemyDef& E = T[(int32)EEnemy::Braidwalker]; E.Name = TEXT("Braidwalker"); E.HP = 340; E.Speed = 0.26f; E.BiteDps = 45;
		  E.BraidInterval = 3.f;   // every 3 s of walking it weaves to its partner lane and back again; a chill or a bite pins it
		  E.Points = 80; E.Weight = 450; E.FirstWave = 3; E.Scale = 0.95f;
		  E.Color = FLinearColor(0.18f, 0.16f, 0.3f); E.ShellColor = FLinearColor(0.75f, 0.6f, 1.f); }  // a lilac strider braided from two cords
		{ FEnemyDef& E = T[(int32)EEnemy::KeepsideDelver]; E.Name = TEXT("Keepside Delver"); E.HP = 380; E.Speed = 0.24f; E.BiteDps = 50;
		  E.bBurrows = true; E.SurfaceX = 0.f;   // surfaces where a Burrower does (PrismConst::BurrowSurfaceX) ...
		  E.bWalksOutward = true;                 // ... then turns its back on the Keep and walks out toward the spawn side
		  E.Points = 110; E.Weight = 350; E.FirstWave = 4; E.Scale = 0.95f;
		  E.Color = FLinearColor(0.2f, 0.14f, 0.1f); E.ShellColor = FLinearColor(0.85f, 0.6f, 0.3f); }  // a digger with a lamp-amber brow
		{ FEnemyDef& E = T[(int32)EEnemy::Ferrier]; E.Name = TEXT("Ferrier"); E.HP = 420; E.Speed = 0.24f; E.BiteDps = 40;
		  E.FerryMaxHP = 2000.f;   // lifts anything lighter than a wall (every wall has 3600 HP or more)
		  E.Points = 90; E.Weight = 450; E.FirstWave = 3; E.Scale = 1.05f;
		  E.Color = FLinearColor(0.14f, 0.2f, 0.18f); E.ShellColor = FLinearColor(0.55f, 0.9f, 0.7f); }  // a long-armed porter with a cradle on its back
		// ---- content breadth: the weave-breaking family - foes that attack fusions (each answered by a base card up front)
		{ FEnemyDef& E = T[(int32)EEnemy::Unweaver]; E.Name = TEXT("Unweaver"); E.HP = 400; E.Speed = 0.24f; E.BiteDps = 40;
		  E.UnweaveSec = 2.5f;   // 2.5 s of picking at a fused defender splits it into its cheapest ingredient (once)
		  E.Points = 110; E.Weight = 400; E.FirstWave = 4; E.Scale = 1.0f;
		  E.Color = FLinearColor(0.2f, 0.12f, 0.22f); E.ShellColor = FLinearColor(1.f, 0.75f, 0.4f); }  // a plum-dark picker trailing loose gold threads
		{ FEnemyDef& E = T[(int32)EEnemy::Facetleech]; E.Name = TEXT("Facetleech"); E.HP = 300; E.Speed = 0.27f; E.BiteDps = 35;
		  E.LeechSec = 1.5f;          // latched 1.5 s on the first defender it bites, it takes on that defender's tier (once)
		  E.LeechPerTier = 0.5f;      // +50% max HP per tier copied (an ultimate's x2.5)
		  E.LeechBitePerTier = 0.4f;  // +40% bite per tier copied (an ultimate's x2.2)
		  E.Points = 100; E.Weight = 400; E.FirstWave = 4; E.Scale = 0.9f;
		  E.Color = FLinearColor(0.12f, 0.16f, 0.14f); E.ShellColor = FLinearColor(0.6f, 1.f, 0.85f); }  // a pale-green leech with an empty facet socket
		{ FEnemyDef& E = T[(int32)EEnemy::Shuntcaller]; E.Name = TEXT("Shuntcaller"); E.HP = 380; E.Speed = 0.24f; E.BiteDps = 40;
		  E.ShuntSec = 2.f;      // 2 s of calling, then the defender it reached trades places with the next lane's (once)
		  E.Points = 90; E.Weight = 400; E.FirstWave = 3; E.Scale = 1.0f;
		  E.Color = FLinearColor(0.1f, 0.14f, 0.24f); E.ShellColor = FLinearColor(0.5f, 0.7f, 1.f); }  // a twin-horned caller in slate blue
		// bestiary lines, one per foe in enum order (the Codex Murk page reads these)
		{
			const TCHAR* const Blurbs[] = {
				TEXT("The common Murk. Slow, soft and many - it wins by numbers."),
				TEXT("A Murkling under a scavenged shell. Break the shell, then the body."),
				TEXT("Low, quick and tough. It reaches the wall before you expect it."),
				TEXT("Plated in iron. Heavy hits strip the plate faster than many small ones."),
				TEXT("A hulking smasher that flattens what it reaches, and flings an Imp once it is hurt."),
				TEXT("The Murk's great body. It walks wide across three lanes and calls Murklings as it comes."),
				TEXT("It carries the banner that leads a great wave in."),
				TEXT("Hides behind a page of old stone. Lose the page and it runs."),
				TEXT("A tall door held before it. Straight shots spend themselves on the door."),
				TEXT("A plated rush down the lane. Stop it early or it is at the wall."),
				TEXT("Small, quick and often thrown. It lands deep behind your front."),
				TEXT("Vaults the first defender it reaches once, then walks on."),
				TEXT("Floats over ground defenders. Only lobs, sprays and ice touch it."),
				TEXT("Starts under the board, passes the front, and surfaces near the Keep."),
				TEXT("On death it divides into two fast, weak children. One big hit makes two problems."),
				TEXT("Pulses a restoring aura to nearby allies. Break the cluster or drop the Chanter first."),
				TEXT("Leeches your glow while it walks. It costs you economy, not a defender - kill it quickly."),
				TEXT("Whips itself into a brief frenzy, then settles. Time your burst for the lull."),
				TEXT("A frontal shield eats straight bolts head-on. Flank it with back-bolts or go over it."),
				TEXT("Scoops loose motes ahead of it and carries them off. Kill it and they spill back, with interest."),
				TEXT("Unseen by straight bolts until it nears a defender. A splash, spray or lob strips the veil."),
				TEXT("Frost slides off it. Bring fire, stone or sheer weight."),
				TEXT("Two bodies on one thread. Mid-field it slips to the quieter neighbouring lane."),
				TEXT("Its lantern eats light. Producers near it stop making glow while it lives."),
				TEXT("Each bite turns a defender to stone for a moment. Keep it off your shooters."),
				TEXT("A brood sac on legs. It hatches Murklings behind it until it falls."),
				TEXT("Swollen with Murk. It bursts on the defenders around it - freeze it first and it dies quietly."),
				TEXT("Sinks when it falls and rises again at half strength. Splash it while it is down."),
				TEXT("A crowned wall of a foe. Flank its shield, and watch for the Veilshades it sends ahead."),
				TEXT("Stops short of your front and slings clots at your rearmost defender. Fragile - lobs and sprays end it early."),
				TEXT("A kite of Murk with a Murkling on its back. It drops the rider deep in the lane unless a Tethervine pulls it down first."),
				TEXT("Gnaws the first defender it reaches. Leave it chewing and that tile is sealed for a while."),
				TEXT("Lives in the water lanes. It swims under a raft and sinks it - a Tethervine beside the raft holds it up."),
				TEXT("A world boss. A hollow star that swallows the sky: while its eclipse holds, no glow falls and producers in its shadow rest."),
				TEXT("A world boss. A serpent hung with lanterns that strides into the lane it wants, sealing every tile it crosses."),
				TEXT("A world boss. A walking shroud that pulls the fog edge toward the Keep, then turns a lane against you."),
				TEXT("A crawler of cooling slag. Vent fire mends it and drives it on faster - kill it away from the vents."),
				TEXT("Skips across the broken causeway gaps at triple pace. Guard the near side of every gap."),
				TEXT("A world boss. A furnace-crowned mound that welds your cards shut and fills two lanes with smoke."),
				TEXT("A world boss. A pier-legged hulk that cracks the causeway under its lane and calls the tide over the span."),
				TEXT("Weaves between two lanes on a steady beat. Chill it and it keeps to one lane."),
				TEXT("Tunnels in, surfaces by the Keep, then walks outward and chews your back rank. A Tremor Stake brings it up dazed, facing the Keep."),
				TEXT("Lifts the first defender it reaches and sets it one tile back. Walls are too heavy, and a filled tile behind leaves it nowhere to go."),
				TEXT("Picks at the first fused defender it bites and, given time, leaves only that fusion's cheapest ingredient. A base card up front keeps your fusions whole."),
				TEXT("Latches onto the first defender it bites and takes on its tier: the finer the fusion, the tougher it grows and the deeper it bites. Feed it a base card."),
				TEXT("Calls out, then swaps the first defender it reaches with the one beside it in the next lane. Buried mines and shut tiles stay put."),
			};
			static_assert(UE_ARRAY_COUNT(Blurbs) == (int32)EEnemy::Count, "one bestiary line per foe");
			for (int32 i = 0; i < UE_ARRAY_COUNT(Blurbs); ++i) T[i].Blurb = Blurbs[i];
		}
		return T;
	}

	TArray<FRecipe> BuildRecipes()
	{
		// unordered pairs: either placing order gives the result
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
			{ EUnit::Spitter, EUnit::Pebblesling, EUnit::Bouldersling, false },
			{ EUnit::Cinderpod, EUnit::Pebblesling, EUnit::Lavasling, false },
			{ EUnit::Rime, EUnit::Pebblesling, EUnit::Frostsling, false },
			{ EUnit::Basalt, EUnit::Slamstone, EUnit::Slamwall, false },
			{ EUnit::Rime, EUnit::Mistcap, EUnit::Frostcap, false },
			// same-card and wall-on-wall pairs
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
			{ EUnit::Bouldersling, EUnit::Flare, EUnit::Magmasling, false },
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
			{ EUnit::Lavasling, EUnit::Cinderpod, EUnit::Magmasling, false },
			{ EUnit::Slamwall, EUnit::Slamstone, EUnit::SlamKeep, false },
			{ EUnit::Fangspitter, EUnit::Gulpvine, EUnit::Maweater, false },
			{ EUnit::Frostsling, EUnit::Rime, EUnit::Permasling, false },
			// third wave of tier-2 apex fusions
			{ EUnit::ForkSpitter, EUnit::Spark, EUnit::Forkstorm, false },
			{ EUnit::Bouldersling, EUnit::Pebblesling, EUnit::Boulderstorm, false },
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
			{ EUnit::Bouldersling, EUnit::Cinderpod, EUnit::Cinderboulder, false },
			{ EUnit::Hoarfang, EUnit::Spark, EUnit::Rimestorm, false },
			{ EUnit::TwinGlowbud, EUnit::Basalt, EUnit::Sunhaven, false },
			// tier-3 ultimates: apex + apex, carried with the Move tool (either one may be the carried one)
			{ EUnit::Solspire, EUnit::Sunwell, EUnit::Lumenarch, false },
			{ EUnit::Voltstorm, EUnit::Rimestorm, EUnit::Stormlattice, false },
			{ EUnit::Bulwark, EUnit::Ironclad, EUnit::Aegisfold, false },
			{ EUnit::Cindermortar, EUnit::Magmasling, EUnit::Cinderfall, false },
			{ EUnit::Blizzard, EUnit::Whiteout, EUnit::Hoarveil, false },
			{ EUnit::SlamKeep, EUnit::Thornkeep, EUnit::Quakespire, false },
			// ---- Phase 4 (appended so every older index stays put; each row is gated by the P4 mask)
			{ EUnit::Glowbud, EUnit::Rime, EUnit::Frostwick, false, 1 },
			{ EUnit::Flare, EUnit::Mistcap, EUnit::Embermist, false, 2 },
			{ EUnit::Rime, EUnit::Gulpvine, EUnit::Rimejaw, false, 3 },
			{ EUnit::Spark, EUnit::Pebblesling, EUnit::Skipshard, false, 4 },
			{ EUnit::Cinderpod, EUnit::Slamstone, EUnit::Slagcairn, true, 6 },
			{ EUnit::Slamstone, EUnit::Cinderpod, EUnit::Quarrystone, true, 6 },
			{ EUnit::Frostwick, EUnit::Rime, EUnit::Hoarlight, false, 5 },
			{ EUnit::Embermist, EUnit::Flare, EUnit::Cinderveil, false, 5 },
			{ EUnit::Skipshard, EUnit::Pebblesling, EUnit::Boulderstorm, false, 4 },
			{ EUnit::Rimejaw, EUnit::Mistcap, EUnit::Whiteout, false, 3 },
			{ EUnit::Slagcairn, EUnit::Basalt, EUnit::Infernowall, false, 6 },
			{ EUnit::Quarrystone, EUnit::Slamstone, EUnit::SlamKeep, false, 6 },
			{ EUnit::Hoarlight, EUnit::Permafrost, EUnit::Hoarveil, false, 5 },
			// ---- counter fusions (appended): Tethervine and Tremor Stake lines, all behind shop gate 8
			{ EUnit::Tethervine, EUnit::Spitter, EUnit::Snarebolt, false, 8 },
			{ EUnit::Tethervine, EUnit::Basalt, EUnit::Netwall, false, 8 },
			{ EUnit::TremorStake, EUnit::Pebblesling, EUnit::Quakesling, false, 8 },
			{ EUnit::TremorStake, EUnit::Slamstone, EUnit::Faultfang, true, 8 },
			{ EUnit::Quakesling, EUnit::Cinderpod, EUnit::Riftmortar, false, 8 },
			// refractor fusions: the support cards' first recipes, open from the start
			{ EUnit::Splitbend, EUnit::Mendmoss, EUnit::Mossfan, false, 0 },
			{ EUnit::Ardentbend, EUnit::Chordstone, EUnit::Kindlechord, false, 0 },
			{ EUnit::Slowbend, EUnit::Gustbell, EUnit::Rimetoll, false, 0 },
			// Batch E (appended, never reorder): alternate routes through the refractors, each opened by one new-world first clear
			{ EUnit::Splitbend,  EUnit::Spitter,     EUnit::ForkSpitter,  false, 9 },
			{ EUnit::Splitbend,  EUnit::Pebblesling, EUnit::Bouldersling, false, 10 },
			{ EUnit::Ardentbend, EUnit::Spitter,     EUnit::Emberspitter, false, 11 },
			{ EUnit::Ardentbend, EUnit::Basalt,      EUnit::Magmawall,    false, 12 },
			{ EUnit::Slowbend,   EUnit::Spitter,     EUnit::Hoarfang,     false, 13 },
			{ EUnit::Slowbend,   EUnit::Basalt,      EUnit::GlacierWall,  false, 14 },
			{ EUnit::Slowbend,   EUnit::Pebblesling, EUnit::Frostsling,   false, 15 },
			{ EUnit::Slowbend,   EUnit::Mistcap,     EUnit::Frostcap,     false, 16 },
			{ EUnit::Ardentbend, EUnit::Flare,       EUnit::EmberMortar,  false, 17 },
		};
	}

	TArray<FDifficultyDef> BuildDifficulties()
	{
		// my own balance knobs - scale enemy durability, pace and wave size at spawn time
		TArray<FDifficultyDef> T;
		T.SetNum((int32)EDifficulty::Count);
		// Phase 4 names (Glimmer / Steadfast / Shatterpoint / Blackglass); LegacyName keeps old saves and the CLI working.
		// Steadfast is the identity: every multiplier exactly 1.
		{ FDifficultyDef& D = T[(int32)EDifficulty::Easy];      D.Name = TEXT("Glimmer");      D.LegacyName = TEXT("Easy");
		  D.HPMult = 0.7f;  D.SpeedMult = 0.85f; D.BudgetMult = 0.75f; D.GlowMult = 1.15f; D.FacetMult = 0.75f;
		  D.Tint = FLinearColor(1.f, 0.84f, 0.48f);
		  D.Blurb = TEXT("The Murk is thin tonight."); }
		{ FDifficultyDef& D = T[(int32)EDifficulty::Normal];    D.Name = TEXT("Steadfast");    D.LegacyName = TEXT("Normal");
		  D.HPMult = 1.f;   D.SpeedMult = 1.f;   D.BudgetMult = 1.f;   D.GlowMult = 1.f;   D.FacetMult = 1.f;
		  D.Tint = FLinearColor(0.92f, 0.93f, 0.97f);
		  D.Blurb = TEXT("The keep as it was built."); }
		{ FDifficultyDef& D = T[(int32)EDifficulty::Veteran];   D.Name = TEXT("Shatterpoint"); D.LegacyName = TEXT("Veteran");
		  D.HPMult = 1.4f;  D.SpeedMult = 1.1f;  D.BudgetMult = 1.25f; D.GlowMult = 0.9f;  D.FacetMult = 1.25f;
		  D.Tint = FLinearColor(0.74f, 0.5f, 1.f);
		  D.Blurb = TEXT("The Murk presses every lane."); }
		{ FDifficultyDef& D = T[(int32)EDifficulty::Merciless]; D.Name = TEXT("Blackglass");   D.LegacyName = TEXT("Merciless");
		  D.HPMult = 2.f;   D.SpeedMult = 1.25f; D.BudgetMult = 1.6f;  D.GlowMult = 0.8f;  D.FacetMult = 1.5f;
		  D.Tint = FLinearColor(0.44f, 0.4f, 0.98f);
		  D.Blurb = TEXT("No light to spare."); }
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
	// 0 Glowbud 1 Spitter 2 Basalt 3 Spark 4 Rime 5 Flare 6 Gulpvine 7 Slamstone 8 Cinderpod 9 Mistcap 10 Pebblesling
	// 11 Tethervine 12 TremorStake 13 Mendmoss 14 Chordstone 15 Gustbell 16 Splitbend 17 Ardentbend 18 Slowbend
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
			// contact for 1700) seated one tile behind drops the surfaced walker before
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
			P.Loadout = { 10, 7, 4 };                      // Pebblesling, Slamstone, Rime
			P.Preplaced = { {0, 0, EUnit::Glowbud}, {2, 0, EUnit::Glowbud}, {4, 0, EUnit::Glowbud} };
			P.Script = {
				{ 2.f, 2, EEnemy::Drifter },  { 5.f, 1, EEnemy::Burrower },
				{ 8.f, 3, EEnemy::Drifter },  { 11.f, 4, EEnemy::Burrower },
				{ 14.f, 2, EEnemy::Drifter }, { 16.f, 3, EEnemy::Drifter },
			};
			// Balance (a counter for each threat): the old kit {Spitter, Rime,
			// Pebblesling} had nothing that could kill a 650 HP Burrower inside the
			// ~8.7s it is exposed near the keep - the board was unwinnable. Spitter is
			// swapped for Slamstone: a mine that arms instantly and leaps on the first
			// enemy near it for 1700 dmg, one-shotting a surfacing Burrower. Pebblesling
			// still lobs onto the airborne Drifters and Rime still freezes to buy time.
			// Burrowers trimmed from four to two (rows 1 and 4) so the two Slamstones -
			// one card, 28s cooldown, placeable at t0 and t28 - each cover one before
			// it surfaces (row 1 at ~t33, row 4 at ~t39).
			T.Add(P);
		}

		// ---- content breadth: twelve riddles that teach the newer foes, the refractors and their fusions.
		// Each names its world (hazards are that world's defaults) and carries a known Answer in drop order;
		// the self-test riddles_solvable plays every Answer with real drops and needs the board to clear.
		{
			FPuzzleDef P;
			P.Name = TEXT("Vent Thirst");
			P.Goal = TEXT("Keep the Slagmites off the vents");
			P.Board = EBoard::Ember;
			P.StartGlow = 450.f;
			P.Tint = FLinearColor(1.f, 0.5f, 0.28f);
			P.Blurb = TEXT("A flare mends a Slagmite. Stop it short of the vents and burn it there.");
			P.Loadout = { 0, 1, 2 };                       // Glowbud, Spitter, Basalt
			P.Preplaced = { {0, 0, EUnit::Glowbud}, {5, 0, EUnit::Glowbud}, {4, 7, EUnit::Basalt} };
			P.Script = {
				{ 3.f, 1, EEnemy::Slagmite }, { 8.f, 4, EEnemy::Slagmite },
				{ 20.f, 1, EEnemy::Slagmite }, { 26.f, 4, EEnemy::Slagmite },
			};
			P.Answer = { {1, 0, EUnit::Spitter}, {4, 0, EUnit::Spitter}, {1, 6, EUnit::Basalt}, {1, 1, EUnit::Spitter}, {4, 1, EUnit::Spitter} };
			// Balance (meet the fight before the vent): the vents sit at (1,3) and (4,5). A Slagmite (520 HP,
			// 0.22 speed) that walks onto one is mended 35% and hastened, so each lane gets a wall up-field of
			// its vent - (4,7) is down already, (1,6) is the player's - and two spitters (~28.6 dps) burn it
			// out in ~18s against the wall. 450 glow seats the four spitters and the wall on cooldown.
			T.Add(P);
		}
		{
			FPuzzleDef P;
			P.Name = TEXT("Broken Span");
			P.Goal = TEXT("Catch the Gulfskippers");
			P.Board = EBoard::Drift;
			P.StartGlow = 400.f;
			P.Tint = FLinearColor(0.45f, 0.8f, 0.9f);
			P.Blurb = TEXT("They sprint across the gap. Shoot from the near bank and let the walls hold.");
			P.Loadout = { 0, 1, 2 };                       // Glowbud, Spitter, Basalt
			P.Preplaced = { {0, 0, EUnit::Glowbud}, {5, 0, EUnit::Glowbud}, {2, 3, EUnit::Basalt}, {3, 3, EUnit::Basalt} };
			P.Script = {
				{ 2.f, 2, EEnemy::Gulfskipper }, { 6.f, 3, EEnemy::Gulfskipper }, { 14.f, 1, EEnemy::Gulfskipper },
				{ 20.f, 4, EEnemy::Gulfskipper }, { 26.f, 2, EEnemy::Gulfskipper },
			};
			P.Answer = { {2, 0, EUnit::Spitter}, {3, 0, EUnit::Spitter}, {1, 0, EUnit::Spitter}, {4, 0, EUnit::Spitter} };
			// Balance (the gap is a sprint, not a wall): column 4 takes no defender and a Gulfskipper (300 HP)
			// crosses it at triple pace, so nothing stands there; the walls at column 3 catch rows 2-3 on the
			// near bank, and a lone spitter (~14.3 dps, 21s) per lane drops each one before it reaches column 1.
			// Spitters come on a 7s cooldown, one ahead of each lane's first skipper.
			T.Add(P);
		}
		{
			FPuzzleDef P;
			P.Name = TEXT("Pinned Braid");
			P.Goal = TEXT("Hold the Braidwalkers to one lane");
			P.Board = EBoard::Day;
			P.StartGlow = 500.f;
			P.Tint = FLinearColor(0.75f, 0.6f, 1.f);
			P.Blurb = TEXT("They weave between two lanes. A chilled bolt pins the stride; cover both lanes anyway.");
			P.Loadout = { 0, 1, 2, 18 };                   // Glowbud, Spitter, Basalt, Slowbend
			P.Preplaced = { {0, 0, EUnit::Glowbud}, {5, 0, EUnit::Glowbud}, {1, 5, EUnit::Basalt}, {3, 5, EUnit::Basalt} };
			P.Script = {
				{ 3.f, 1, EEnemy::Braidwalker }, { 8.f, 3, EEnemy::Braidwalker },
				{ 18.f, 1, EEnemy::Braidwalker }, { 24.f, 3, EEnemy::Braidwalker },
			};
			P.Answer = { {1, 0, EUnit::Spitter}, {1, 2, EUnit::Slowbend}, {3, 0, EUnit::Spitter}, {3, 2, EUnit::Slowbend},
				{2, 0, EUnit::Spitter}, {4, 0, EUnit::Spitter} };
			// Balance (both lanes of the braid): a Braidwalker (340 HP) weaves between its lane and the one below
			// (1<->2, 3<->4), so a spitter in all four of rows 1-4 means it is always under fire, and the Slowbends
			// in front of the row 1 and row 3 spitters chill its bolts so the weave timer stalls. One spitter
			// alone needs ~24s; the chill and the walls at column 5 give it that.
			T.Add(P);
		}
		{
			FPuzzleDef P;
			P.Name = TEXT("Keepside");
			P.Goal = TEXT("Meet the Delvers at the Keep");
			P.Board = EBoard::Night;
			P.StartGlow = 500.f;
			P.Tint = FLinearColor(0.6f, 0.5f, 0.95f);
			P.Blurb = TEXT("They come up by the Keep and walk outward. Leave them room to rise and shoot from the back.");
			P.Loadout = { 0, 1, 12 };                      // Glowbud, Spitter, Tremor Stake
			P.Preplaced = { {0, 0, EUnit::Glowbud}, {5, 0, EUnit::Glowbud}, {2, 3, EUnit::Basalt}, {3, 3, EUnit::Basalt} };
			P.Script = {
				{ 2.f, 2, EEnemy::KeepsideDelver }, { 6.f, 3, EEnemy::KeepsideDelver }, { 16.f, 2, EEnemy::KeepsideDelver },
			};
			P.Answer = { {2, 0, EUnit::Spitter}, {3, 0, EUnit::Spitter} };
			// Balance (the back row faces the right way): a Keepside Delver (380 HP) passes under the board,
			// surfaces at column 1 facing the spawn side and bites outward, so a spitter at column 0 shoots it
			// in the back while it chews the Basalt at column 3 (3600 HP, far beyond two delvers' 50 bite).
			// A spitter at column 1 would stand on its rising tile. No sky glow on the night board: 500 covers it.
			T.Add(P);
		}
		{
			FPuzzleDef P;
			P.Name = TEXT("Too Heavy");
			P.Goal = TEXT("Give the Ferriers nothing to lift");
			P.Board = EBoard::Day;
			P.StartGlow = 300.f;
			P.Tint = FLinearColor(0.85f, 0.75f, 0.55f);
			P.Blurb = TEXT("A Ferrier carries a defender back a tile. A wall is too heavy for it.");
			P.Loadout = { 0, 1, 2 };                       // Glowbud, Spitter, Basalt
			P.Preplaced = { {0, 0, EUnit::Glowbud}, {5, 0, EUnit::Glowbud}, {1, 3, EUnit::Spitter}, {4, 3, EUnit::Spitter} };
			P.Script = {
				{ 2.f, 1, EEnemy::Ferrier }, { 6.f, 4, EEnemy::Ferrier }, { 10.f, 2, EEnemy::Murkling },
				{ 16.f, 1, EEnemy::Ferrier }, { 22.f, 4, EEnemy::Ferrier },
			};
			P.Answer = { {1, 5, EUnit::Basalt}, {1, 1, EUnit::Spitter}, {4, 1, EUnit::Spitter}, {2, 0, EUnit::Spitter} };
			// Balance (a wall in front, a pair behind): a Ferrier (420 HP) cannot lift a Basalt, so the row 1 wall
			// holds it while the two spitters (~28.6 dps) finish it in ~15s; row 4's pair drops its Ferrier before
			// it reaches column 3, and a lifted spitter still shoots from one tile back. The lone Murkling needs one
			// spitter. 300 glow plus the meadow's sky and two Glowbuds pays for 350 on cooldown.
			T.Add(P);
		}
		{
			FPuzzleDef P;
			P.Name = TEXT("Loose Threads");
			P.Goal = TEXT("Keep the Unweavers off your fusions");
			P.Board = EBoard::Day;
			P.StartGlow = 350.f;
			P.Tint = FLinearColor(0.95f, 0.6f, 0.75f);
			P.Blurb = TEXT("An Unweaver picks a fusion apart. A plain wall in front has nothing to unpick.");
			P.Loadout = { 0, 1, 2 };                       // Glowbud, Spitter, Basalt
			P.Preplaced = { {0, 0, EUnit::Glowbud}, {5, 0, EUnit::Glowbud}, {2, 1, EUnit::Sunlance}, {3, 1, EUnit::Sunlance} };
			P.Script = {
				{ 2.f, 2, EEnemy::Unweaver }, { 6.f, 3, EEnemy::Unweaver },
				{ 18.f, 2, EEnemy::Unweaver }, { 24.f, 3, EEnemy::Unweaver },
			};
			P.Answer = { {2, 4, EUnit::Basalt}, {2, 0, EUnit::Spitter}, {3, 0, EUnit::Spitter}, {3, 4, EUnit::Basalt} };
			// Balance (shield the weave): a Basalt is a base card, so an Unweaver (400 HP) that bites it unpicks
			// nothing. Each lane's Sunlance and spitter (~35.7 dps) clear an Unweaver in ~11s, before it reaches
			// column 4 at all; the walls are the insurance for the second pair. 350 covers 300 on cooldown.
			T.Add(P);
		}
		{
			FPuzzleDef P;
			P.Name = TEXT("Borrowed Facets");
			P.Goal = TEXT("Feed the Facetleeches only plain stone");
			P.Board = EBoard::Night;
			P.StartGlow = 450.f;
			P.Tint = FLinearColor(0.55f, 0.95f, 0.8f);
			P.Blurb = TEXT("A Facetleech takes the tier of what it bites. Let it bite a base card and it stays weak.");
			P.Loadout = { 0, 1, 2 };                       // Glowbud, Spitter, Basalt
			P.Preplaced = { {0, 0, EUnit::Glowbud}, {5, 0, EUnit::Glowbud}, {1, 2, EUnit::Sunlance}, {4, 2, EUnit::Sunlance} };
			P.Script = {
				{ 2.f, 1, EEnemy::Facetleech }, { 10.f, 4, EEnemy::Facetleech },
				{ 20.f, 1, EEnemy::Facetleech }, { 30.f, 4, EEnemy::Facetleech },
			};
			P.Answer = { {1, 5, EUnit::Basalt}, {1, 0, EUnit::Spitter}, {4, 0, EUnit::Spitter}, {4, 5, EUnit::Basalt} };
			// Balance (the first bite decides): a Facetleech (300 HP) that bites a tier-0 Basalt gains nothing,
			// and a Sunlance plus a spitter (~35.7 dps) clears it in ~9s. The row 4 wall comes off the 28s
			// cooldown before the third leech; the first row 4 leech dies to the pair before it reaches column 5.
			T.Add(P);
		}
		{
			FPuzzleDef P;
			P.Name = TEXT("Matched Lanes");
			P.Goal = TEXT("Make the Shuntcallers' swaps harmless");
			P.Board = EBoard::Day;
			P.StartGlow = 450.f;
			P.Tint = FLinearColor(0.95f, 0.85f, 0.45f);
			P.Blurb = TEXT("A Shuntcaller swaps a defender with its neighbour's. Build the lanes alike and nothing moves.");
			P.Loadout = { 0, 1, 2 };                       // Glowbud, Spitter, Basalt
			P.Preplaced = { {0, 0, EUnit::Glowbud}, {5, 0, EUnit::Glowbud}, {1, 5, EUnit::Basalt}, {2, 5, EUnit::Basalt},
				{3, 5, EUnit::Basalt}, {4, 5, EUnit::Basalt} };
			P.Script = {
				{ 2.f, 2, EEnemy::Shuntcaller }, { 8.f, 3, EEnemy::Shuntcaller }, { 20.f, 2, EEnemy::Shuntcaller },
			};
			P.Answer = { {2, 0, EUnit::Spitter}, {3, 0, EUnit::Spitter}, {1, 0, EUnit::Spitter}, {4, 0, EUnit::Spitter} };
			// Balance (symmetry is the answer): every lane from 1 to 4 holds a wall at column 5 and a spitter at
			// column 0, so a Shuntcaller (380 HP) that swaps the wall it meets with the next lane's trades like for
			// like. One spitter (~14.3 dps) finishes it against the wall in ~27s; 3600 HP outlasts the bite.
			T.Add(P);
		}
		{
			FPuzzleDef P;
			P.Name = TEXT("Fanlight");
			P.Goal = TEXT("Cover three lanes from one");
			P.Board = EBoard::Day;
			P.StartGlow = 325.f;
			P.Tint = FLinearColor(0.6f, 0.9f, 1.f);
			P.Blurb = TEXT("A Splitbend fans a bolt into the lanes above and below. One line of shooters, three lanes.");
			P.Loadout = { 0, 1, 16 };                      // Glowbud, Spitter, Splitbend
			P.Preplaced = { {0, 0, EUnit::Glowbud}, {5, 0, EUnit::Glowbud}, {1, 5, EUnit::Basalt}, {2, 5, EUnit::Basalt}, {3, 5, EUnit::Basalt} };
			P.Script = {
				{ 2.f, 1, EEnemy::Murkling }, { 4.f, 3, EEnemy::Murkling }, { 8.f, 2, EEnemy::Skitter },
				{ 14.f, 1, EEnemy::Murkling }, { 16.f, 3, EEnemy::Murkling },
			};
			P.Answer = { {2, 0, EUnit::Spitter}, {2, 2, EUnit::Splitbend}, {2, 1, EUnit::Spitter} };
			// Balance (one lane feeds three): the bolt that crosses the Splitbend keeps its full damage in row 2
			// and sends half-damage copies into rows 1 and 3, so two spitters behind it put ~14.3 dps on each
			// Murkling (250 HP, ~17s) held at the column 5 walls, and ~28.6 dps on the Skitter (720 HP, ~25s).
			// 325 glow is exactly the two spitters and the Splitbend.
			T.Add(P);
		}
		{
			FPuzzleDef P;
			P.Name = TEXT("Kindled Chord");
			P.Goal = TEXT("Fuse an Ardentbend into a Kindlechord");
			P.Board = EBoard::Ember;
			P.StartGlow = 500.f;
			P.Tint = FLinearColor(1.f, 0.7f, 0.35f);
			P.Blurb = TEXT("Ardentbend fires up a crossing bolt. Fuse a Chordstone onto it and its neighbours shoot quicker too.");
			P.Loadout = { 0, 1, 14, 17 };                  // Glowbud, Spitter, Chordstone, Ardentbend
			P.Preplaced = { {0, 0, EUnit::Glowbud}, {5, 0, EUnit::Glowbud}, {2, 0, EUnit::Spitter}, {3, 0, EUnit::Spitter} };
			P.Script = {
				{ 3.f, 2, EEnemy::Slagmite }, { 6.f, 3, EEnemy::Skitter },
				{ 14.f, 2, EEnemy::Slagmite }, { 18.f, 3, EEnemy::Skitter },
			};
			P.Answer = { {2, 2, EUnit::Ardentbend}, {2, 2, EUnit::Chordstone}, {3, 1, EUnit::Spitter}, {3, 3, EUnit::Ardentbend},
				{2, 1, EUnit::Spitter} };
			// Balance (burn it before the vent): row 2's vent is at column 6. The Kindlechord at (2,2) lifts its
			// lane's bolts by half and quickens the spitter beside it, so the pair puts ~45 dps on a Slagmite
			// (520 HP) and drops it near column 7, short of the vent. Row 3's Skitters (720 HP) meet two spitters
			// through a second Ardentbend once its 15s cooldown is up.
			T.Add(P);
		}
		{
			FPuzzleDef P;
			P.Name = TEXT("Mending Fan");
			P.Goal = TEXT("Raise a Mossfan behind the near bank");
			P.Board = EBoard::Drift;
			P.StartGlow = 425.f;
			P.Tint = FLinearColor(0.5f, 0.95f, 0.6f);
			P.Blurb = TEXT("Fuse Mendmoss onto a Splitbend: it fans your bolts and mends the walls around it.");
			P.Loadout = { 0, 1, 13, 16 };                  // Glowbud, Spitter, Mendmoss, Splitbend
			P.Preplaced = { {0, 0, EUnit::Glowbud}, {5, 0, EUnit::Glowbud}, {1, 3, EUnit::Basalt}, {2, 3, EUnit::Basalt}, {3, 3, EUnit::Basalt} };
			P.Script = {
				{ 2.f, 1, EEnemy::Gulfskipper }, { 5.f, 2, EEnemy::Gulfskipper }, { 8.f, 3, EEnemy::Gulfskipper },
				{ 14.f, 2, EEnemy::Skitter }, { 18.f, 1, EEnemy::Gulfskipper }, { 20.f, 3, EEnemy::Gulfskipper },
			};
			P.Answer = { {2, 0, EUnit::Spitter}, {2, 2, EUnit::Splitbend}, {2, 2, EUnit::Mendmoss}, {2, 1, EUnit::Spitter} };
			// Balance (one fan, three walls): the Mossfan at (2,2) fans row 2's bolts into rows 1 and 3 and mends
			// the walls at column 3 (rows 1-3, all within one tile). Two spitters put ~14.3 dps into each side lane,
			// enough for a Gulfskipper (300 HP) held at its wall, and ~28.6 dps on the Skitter in row 2. The broken
			// column 4 sits up-field of the walls, so the skippers' sprint ends at them.
			T.Add(P);
		}
		{
			FPuzzleDef P;
			P.Name = TEXT("Cold Bell");
			P.Goal = TEXT("Toll the lane back with a Rimetoll");
			P.Board = EBoard::Night;
			P.StartGlow = 500.f;
			P.Tint = FLinearColor(0.6f, 0.85f, 1.f);
			P.Blurb = TEXT("Fuse a Gustbell onto a Slowbend: it chills crossing bolts and tolls the whole lane back.");
			P.Loadout = { 0, 1, 15, 18 };                  // Glowbud, Spitter, Gustbell, Slowbend
			P.Preplaced = { {0, 0, EUnit::Glowbud}, {5, 0, EUnit::Glowbud}, {2, 0, EUnit::Spitter}, {3, 0, EUnit::Spitter} };
			P.Script = {
				{ 3.f, 2, EEnemy::Braidwalker }, { 6.f, 3, EEnemy::Murkling },
				{ 14.f, 2, EEnemy::Braidwalker }, { 20.f, 3, EEnemy::Ferrier },
			};
			P.Answer = { {2, 3, EUnit::Slowbend}, {2, 3, EUnit::Gustbell}, {2, 1, EUnit::Spitter}, {3, 3, EUnit::Slowbend},
				{3, 1, EUnit::Spitter} };
			// Balance (cold holds the braid): the Braidwalkers (340 HP) weave rows 2 and 3, so both rows carry a
			// spitter pair; the Rimetoll at (2,3) chills row 2's bolts and pushes the lane back every 9s, and the
			// row 3 Slowbend chills the other half of the braid. ~28.6 dps per lane clears each walker in ~12s and
			// the Ferrier (420 HP) in ~15s. No sky glow at night: 500 covers 450 of drops.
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
			EUnit::Gulpvine, EUnit::Slamstone, EUnit::Cinderpod, EUnit::Mistcap, EUnit::Pebblesling,
			EUnit::Tethervine, EUnit::TremorStake, EUnit::Mendmoss, EUnit::Chordstone, EUnit::Gustbell,
			EUnit::Splitbend, EUnit::Ardentbend, EUnit::Slowbend };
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
				EBoard::Day, ETrialWin::Waves, 8, { EEnemy::Splitter, EEnemy::Veilshade, EEnemy::Skein }, 15, FLinearColor(0.45f, 0.85f, 1.f));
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
				EBoard::Night, ETrialWin::Waves, 10, { EEnemy::Chanter, EEnemy::Surge, EEnemy::Gloamer, EEnemy::Ebbrise }, 25, FLinearColor(0.55f, 0.5f, 1.f));
			D.StartRules = { Whole(EBoardRule::Darken) };
			T.Add(D);
		}
		{
			FTrialDef D = Mk(TEXT("t.cinderonly"), TEXT("Cinder Vow"), TEXT("Five cards, no shooters: cinder, stone, spark, mist and rime. 12 waves."),
				EBoard::Night, ETrialWin::Waves, 12, { EEnemy::Splitter }, 25, FLinearColor(1.f, 0.45f, 0.2f));
			D.Loadout = { 8, 2, 3, 9, 4 };
			T.Add(D);
		}
		// Batch E: one trial for each new world, both on their own hazards
		{
			FTrialDef D = Mk(TEXT("t.cinderwake"), TEXT("Cinderwake"), TEXT("The Emberwaste vents run hot and the Slagmites come in twos. 12 waves."),
				EBoard::Ember, ETrialWin::Waves, 12, { EEnemy::Slagmite, EEnemy::Braidwalker, EEnemy::Facetleech }, 30, FLinearColor(1.f, 0.4f, 0.15f));
			T.Add(D);
		}
		{
			FTrialDef D = Mk(TEXT("t.brokenspan"), TEXT("Broken Span"), TEXT("The Driftspan is missing columns and Gulfskippers jump the gaps. 12 waves."),
				EBoard::Drift, ETrialWin::Waves, 12, { EEnemy::Gulfskipper, EEnemy::Ferrier, EEnemy::Shuntcaller }, 30, FLinearColor(0.55f, 0.8f, 1.f));
			T.Add(D);
		}
		{
			FTrialDef D = Mk(TEXT("t.prismfall"), TEXT("Prismfall"), TEXT("The Umbral Prism and its whole court. Opens after six trials."),
				EBoard::Roof, ETrialWin::BossDown, 5, { EEnemy::Splitter, EEnemy::Chanter, EEnemy::Siphon, EEnemy::Surge, EEnemy::Warden, EEnemy::Stillcrust, EEnemy::Murkbloat }, 40, FLinearColor(0.6f, 0.4f, 0.9f));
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
		{
			// Weavechain: one set ultimate, raised in as few card drops as the chain allows (the shortest
			// chain is 6 drops and a glove fuse; 12 leaves room for one misstep and the glow it costs)
			FTrialDef D = Mk(TEXT("c.weavechain"), TEXT("Weavechain"), TEXT("Raise a Lumenarch in 12 card drops or fewer before the clock runs out."),
				EBoard::Day, ETrialWin::Timer, 300, {}, 20, FLinearColor(1.f, 0.9f, 0.55f));
			D.Kind = ETrialKind::Curio; D.Curio = ECurio::Weavechain; D.StartGlow = 500; D.bNoItems = true;
			D.Target = EUnit::Lumenarch; D.Par = 12;
			D.Pool = { EEnemy::Murkling, EEnemy::Murkling, EEnemy::Shellback };
			T.Add(D);
		}
		{
			// Pylon Relay: a spark runs every lane in turn, snaking edge to edge; foes in its lane stall it
			FTrialDef D = Mk(TEXT("c.pylonrelay"), TEXT("Pylon Relay"), TEXT("Walk a relay spark down every lane in turn. Foes in its lane stall it and drain it."),
				EBoard::Day, ETrialWin::Timer, 300, {}, 20, FLinearColor(0.55f, 0.85f, 1.f));
			D.Kind = ETrialKind::Curio; D.Curio = ECurio::PylonRelay;
			D.Pool = { EEnemy::Murkling, EEnemy::Murkling, EEnemy::Shellback, EEnemy::Skitter };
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
		// ---- world bosses (4..6). Escort slot k spawns when phase k opens (slot 0 on arrival); EEnemy::Count = no escort.
		{
			FBossDef D; D.Name = TEXT("Hollowsun"); D.Body = EEnemy::Hollowsun; D.HP = 4500.f; D.Speed = 1.f;
			D.Tint = FLinearColor(1.f, 0.78f, 0.35f); D.Scale = 1.f;
			D.Phases.Add(Ph(0.70f, EBoardRule::Eclipse, 2, 12.f, TEXT("Hollowsun eclipses the sky: two lanes go still!")));
			D.Phases.Add(Ph(0.45f, EBoardRule::None, 0, 0.f, TEXT("Hollowsun's glare flushes a Skitter into the lanes!")));
			D.Phases.Add(Ph(0.20f, EBoardRule::Eclipse, PrismConst::Rows, 10.f, TEXT("Hollowsun swallows the whole sky!")));
			D.Escort = { EEnemy::Count, EEnemy::Count, EEnemy::Skitter };   // only foes Hearth Gate already fields
			B.Add(D);
		}
		{
			FBossDef D; D.Name = TEXT("Lanternwyrm"); D.Body = EEnemy::Lanternwyrm; D.HP = 7500.f; D.Speed = 1.f;
			D.Tint = FLinearColor(0.45f, 1.f, 0.85f); D.Scale = 1.f;
			D.Phases.Add(Ph(0.70f, EBoardRule::Stride, 1, 1.f, TEXT("Lanternwyrm uncoils and strides to a new lane!")));
			D.Phases.Add(Ph(0.45f, EBoardRule::Darken, 1, 10.f, TEXT("Lanternwyrm hoods its lanterns!")));
			D.Phases.Add(Ph(0.20f, EBoardRule::Stride, 2, 1.f, TEXT("Lanternwyrm strides twice, sealing its trail!")));
			D.Escort = { EEnemy::Shellback, EEnemy::Shellback, EEnemy::Shellback };   // only foes Moonless March already fields
			B.Add(D);
		}
		{
			FBossDef D; D.Name = TEXT("Greyshroud"); D.Body = EEnemy::Greyshroud; D.HP = 10000.f; D.Speed = 1.f;
			D.Tint = FLinearColor(0.82f, 0.86f, 0.9f); D.Scale = 1.f;
			D.Phases.Add(Ph(0.70f, EBoardRule::Shroud, 2, 14.f, TEXT("Greyshroud drags the fog closer!")));
			D.Phases.Add(Ph(0.45f, EBoardRule::None, 0, 0.f, TEXT("Greyshroud sends Veilshades through the murk!")));
			D.Phases.Add(Ph(0.20f, EBoardRule::Shroud, 3, 12.f, TEXT("Greyshroud folds the field into mist!"), EBoardRule::Reverse, 1, 10.f));
			D.Escort = { EEnemy::Count, EEnemy::Count, EEnemy::Veilshade, EEnemy::Veilshade };
			B.Add(D);
		}
		// ---- content breadth world bosses (7, 8): each closes its world's last level
		{
			FBossDef D; D.Name = TEXT("Scoriarch"); D.Body = EEnemy::Scoriarch; D.HP = 9000.f; D.Speed = 1.f;
			D.Tint = FLinearColor(1.f, 0.55f, 0.22f); D.Scale = 1.f;
			D.Phases.Add(Ph(0.70f, EBoardRule::Lock, 2, 10.f, TEXT("Scoriarch's heat welds two cards shut!")));
			D.Phases.Add(Ph(0.45f, EBoardRule::None, 0, 0.f, TEXT("Scoriarch splits the crust: Slagmites crawl out!")));
			D.Phases.Add(Ph(0.20f, EBoardRule::Eclipse, 2, 10.f, TEXT("Scoriarch belches smoke over two lanes!")));
			D.Escort = { EEnemy::Count, EEnemy::Count, EEnemy::Slagmite, EEnemy::Slagmite };   // only foes Furnace Crown already fields
			B.Add(D);
		}
		{
			FBossDef D; D.Name = TEXT("Spanbreaker"); D.Body = EEnemy::Spanbreaker; D.HP = 11000.f; D.Speed = 1.f;
			D.Tint = FLinearColor(0.7f, 0.9f, 1.f); D.Scale = 1.f;
			D.Phases.Add(Ph(0.70f, EBoardRule::Seal, 3, -1.f, TEXT("Spanbreaker cracks the causeway in its lane!")));
			D.Phases.Add(Ph(0.45f, EBoardRule::Reverse, 1, 10.f, TEXT("Spanbreaker turns the current against a lane!")));
			D.Phases.Add(Ph(0.20f, EBoardRule::Flood, 1, 15.f, TEXT("Spanbreaker calls the tide over the span!")));
			D.Escort = { EEnemy::Count, EEnemy::Gulfskipper, EEnemy::Count, EEnemy::Gulfskipper };   // only foes The Last Span already fields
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

	const TArray<int32>& PuzzleOrder()
	{
		// the pickers list riddles world by world; within a world they keep their authored order
		static const TArray<int32> O = []()
		{
			TArray<int32> T;
			for (int32 i = 0; i < Puzzles().Num(); ++i) T.Add(i);
			T.StableSort([](int32 A, int32 B) { return (int32)Puzzles()[A].Board < (int32)Puzzles()[B].Board; });
			return T;
		}();
		return O;
	}

	const FBoardDef& Board(EBoard B)
	{
		static const FBoardDef Defs[] = {
			{ TEXT("Sunmeadow"),  TEXT("Open sky: glow drifts down on its own"),        FLinearColor(1.f, 0.82f, 0.35f) },
			{ TEXT("Duskhollow"), TEXT("Night: no glow falls from the sky"),            FLinearColor(0.55f, 0.5f, 1.f) },
			{ TEXT("Tidewater"),  TEXT("Flooded lanes need a raft (+25 glow)"), FLinearColor(0.3f, 0.75f, 1.f) },
			{ TEXT("Greyveil"),   TEXT("Fog hides the far side of the field"),          FLinearColor(0.75f, 0.8f, 0.85f) },
			{ TEXT("Slatecrown"), TEXT("Roof: no straight shooters on bare slate"), FLinearColor(0.95f, 0.5f, 0.35f) },
			{ TEXT("Emberwaste"), TEXT("Vents flare on a timer and scorch what stands on them"), FLinearColor(1.f, 0.5f, 0.2f) },
			{ TEXT("Driftspan"),  TEXT("Broken columns: no building there, but foes walk across"), FLinearColor(0.6f, 0.82f, 0.95f) },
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
			T.Add(Mk(TEXT("First Light"),    EBoard::Day,   5,  300.f, 4,  2, TEXT("Grow glowbuds, hold the meadow.")));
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
			T.Add(Mk(TEXT("Blind Bastion"),  EBoard::Fog,   16, 300.f, 8, 13, TEXT("Hold the line in the murk.")));
			T.Add(Mk(TEXT("Gutter Climb"),   EBoard::Roof,  14, 350.f, 8, 14, TEXT("Lob from the slates.")));
			T.Add(Mk(TEXT("Chimney Row"),    EBoard::Roof,  16, 350.f, 8, 15, TEXT("Stack lobbers, wall the edge.")));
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
			// ---- Phase 4 foes (appended to NewFoes only, so earlier foes keep their roll order)
			T[6].NewFoes.Add(EEnemy::Gleamhoarder);
			T[7].NewFoes.Add(EEnemy::Veilshade);
			T[8].NewFoes.Add(EEnemy::Ashwraith);
			T[9].NewFoes.Add(EEnemy::Skein);
			T[10].NewFoes.Add(EEnemy::Gloamer);
			T[11].NewFoes.Add(EEnemy::Stillcrust);
			T[12].NewFoes.Add(EEnemy::Murkbloat);
			T[13].NewFoes.Add(EEnemy::Ebbrise);
			T[14].NewFoes.Add(EEnemy::Broodmire);
			T[16].NewFoes.Append({ EEnemy::Broodmire, EEnemy::Murkbloat, EEnemy::Veilshade });
			// ---- content batch foes (appended to NewFoes only, so earlier foes keep their roll order)
			T[7].NewFoes.Add(EEnemy::Brinecrawler);    // Silt Narrows: the first water-only foe
			T[8].NewFoes.Add(EEnemy::Brinecrawler);
			T[9].NewFoes.Add(EEnemy::Rootgnaw);        // Ashen Mist
			T[12].NewFoes.Add(EEnemy::Kitewing);       // Gutter Climb
			T[13].NewFoes.Add(EEnemy::Slingwretch);    // Chimney Row: stack lobbers
			T[16].NewFoes.Add(EEnemy::Brinecrawler);   // The Drowned Gate
			// world bosses on three boss-less campaign levels (each closes that level's last wave)
			T[2].BossId = 4;    // Hearth Gate: Hollowsun
			T[5].BossId = 5;    // Moonless March: Lanternwyrm
			T[11].BossId = 6;   // Blind Bastion: Greyshroud
			T[15].FinalWaveExtra = EEnemy::Gloomwright;   // Shardfield's last wave
			T[17].FinalWaveExtra = EEnemy::Gloomwright;   // Crownfall's last (boss) wave
			// Phase 4 recipe gates: clearing Day 6 / 9 / 12 / 15 / 18 opens P4 mask bits 0..4
			T[5].RecipeGate = 1; T[8].RecipeGate = 2; T[11].RecipeGate = 3; T[14].RecipeGate = 4; T[17].RecipeGate = 5;
			// ---- content breadth: two new worlds, appended after Crownfall (indices 18..29), opening in order
			// Batch E: start glow is per level so the curve rises gently (each level adds at most one new foe or goal)
			auto World = [&T, &Mk](const TCHAR* N, EBoard B, int32 W, float G, const TCHAR* Bl, EEnemy Foe)
			{ FLevelDef D = Mk(N, B, W, G, 8, -1, Bl); D.NewFoes = { Foe }; T.Add(D); return T.Num() - 1; };
			int32 I = World(TEXT("Cinder Steps"), EBoard::Ember, 10, 450.f, TEXT("Vents breathe fire on a timer. Build beside them, not on them."), EEnemy::Slagmite);
			T[I].Vents = { FIntPoint(1, 3), FIntPoint(4, 5) };
			T[I].Unlock = 16;   // Splitbend: the first refractor
			I = World(TEXT("Ashvent Reach"), EBoard::Ember, 12, 300.f, TEXT("Three vents, three lanes. Watch for the glow before the flare."), EEnemy::Slagmite);
			T[I].Vents = { FIntPoint(0, 4), FIntPoint(2, 2), FIntPoint(5, 4) };
			I = World(TEXT("Kilnmouth"), EBoard::Ember, 12, 400.f, TEXT("Slagmites love the fire. Catch them between the vents."), EEnemy::Slagmite);
			T[I].Vents = { FIntPoint(1, 2), FIntPoint(1, 6), FIntPoint(4, 2), FIntPoint(4, 6) };
			T[I].NewFoes.Add(EEnemy::Braidwalker);   // content breadth: movement family (appended after the world foe)
			I = World(TEXT("Slagfall Terrace"), EBoard::Ember, 14, 375.f, TEXT("The terrace smokes. Leave the vent cells bare."), EEnemy::Slagmite);
			T[I].Vents = { FIntPoint(0, 3), FIntPoint(2, 5), FIntPoint(4, 3), FIntPoint(5, 1) };
			T[I].NewFoes.Add(EEnemy::Braidwalker);   // repeat from Kilnmouth
			T[I].NewFoes.Add(EEnemy::Facetleech);   // content breadth: weave-breaking family
			T[I].Unlock = 17;   // Ardentbend
			I = World(TEXT("Scorch Furrows"), EBoard::Ember, 14, 350.f, TEXT("Fire runs in furrows across the field."), EEnemy::Slagmite);
			T[I].Vents = { FIntPoint(0, 5), FIntPoint(1, 2), FIntPoint(3, 4), FIntPoint(4, 1), FIntPoint(5, 6) };
			T[I].NewFoes.Add(EEnemy::Unweaver);   // content breadth: weave-breaking family
			T[I].NewFoes.Add(EEnemy::Facetleech);   // repeat
			I = World(TEXT("Furnace Crown"), EBoard::Ember, 16, 400.f, TEXT("The furnace wakes. Something crowned in slag climbs out."), EEnemy::Slagmite);
			T[I].Vents = { FIntPoint(0, 2), FIntPoint(1, 5), FIntPoint(2, 3), FIntPoint(3, 6), FIntPoint(4, 2), FIntPoint(5, 5) };
			T[I].NewFoes.Add(EEnemy::Braidwalker);   // repeat: the finale mixes the world's cast
			T[I].BossId = 7;   // Scoriarch
			I = World(TEXT("Broken Pier"), EBoard::Drift, 10, 450.f, TEXT("The causeway is broken. Nothing stands on the gap, but the Murk walks over it."), EEnemy::Gulfskipper);
			T[I].Broken = { 4 };
			T[I].Unlock = 18;   // Slowbend
			I = World(TEXT("Saltwind Span"), EBoard::Drift, 12, 400.f, TEXT("Two gaps split every lane in three."), EEnemy::Gulfskipper);
			T[I].Broken = { 3, 6 };
			T[I].NewFoes.Add(EEnemy::Ferrier);   // content breadth: movement family (appended after the world foe)
			I = World(TEXT("Gullwrack Causeway"), EBoard::Drift, 12, 375.f, TEXT("Gulfskippers race the gaps. Hold the near side."), EEnemy::Gulfskipper);
			T[I].Broken = { 5 };
			T[I].NewFoes.Add(EEnemy::Braidwalker);   // content breadth: movement family (appended after the world foe)
			T[I].NewFoes.Add(EEnemy::Shuntcaller);   // content breadth: weave-breaking family
			I = World(TEXT("Tidebreak Arches"), EBoard::Drift, 14, 350.f, TEXT("A gap at the front and one at the back. Choose your halves."), EEnemy::Gulfskipper);
			T[I].Broken = { 2, 6 };
			T[I].NewFoes.Add(EEnemy::KeepsideDelver);   // content breadth: movement family (appended after the world foe)
			T[I].NewFoes.Add(EEnemy::Facetleech);       // content breadth: weave-breaking family
			T[I].NewFoes.Add(EEnemy::Ferrier);          // repeat
			I = World(TEXT("Hollow Spans"), EBoard::Drift, 14, 250.f, TEXT("The middle of the span is gone. Hold both banks."), EEnemy::Gulfskipper);
			T[I].Broken = { 3, 5 };
			T[I].NewFoes.Add(EEnemy::Unweaver);   // content breadth: weave-breaking family
			T[I].NewFoes.Add(EEnemy::Shuntcaller);      // repeat
			T[I].NewFoes.Add(EEnemy::KeepsideDelver);   // repeat
			I = World(TEXT("The Last Span"), EBoard::Drift, 16, 425.f, TEXT("The last whole span. Its breaker is coming to finish it."), EEnemy::Gulfskipper);
			T[I].Broken = { 4, 6 };
			T[I].BossId = 8;   // Spanbreaker
			// Batch E: every new-world level without a card opens one alternate fusion route (gates 9..17; 6..8 stay shop-only).
			// Each route's refractor card is won on or before the level that opens it (Splitbend 18, Ardentbend 21, Slowbend 24).
			T[19].RecipeGate = 9;  T[20].RecipeGate = 10; T[22].RecipeGate = 11; T[23].RecipeGate = 12; T[25].RecipeGate = 13;
			T[26].RecipeGate = 14; T[27].RecipeGate = 15; T[28].RecipeGate = 16; T[29].RecipeGate = 17;
			// ---- content breadth: level objectives (two or three per world; never on the first level or a Shardstream level,
			// and never doubling a Facet crest the level already asks for)
			auto Goal = [&T](int32 Lv, ELevelGoal G, int32 V, FIntPoint Tile = FIntPoint(-1, -1)) { T[Lv].Goal = G; T[Lv].GoalValue = V; T[Lv].GoalTile = Tile; };
			Goal(1,  ELevelGoal::Reliquary, 0, FIntPoint(2, 2));   // Clover Rise
			Goal(2,  ELevelGoal::Cap, 14);                         // Hearth Gate
			Goal(3,  ELevelGoal::Fusions, 2);                      // Lantern Moss
			Goal(4,  ELevelGoal::Keep, 0);                         // Owl Hollow
			Goal(6,  ELevelGoal::Fusions, 3);                      // Reed Ferry
			Goal(7,  ELevelGoal::Keep, 0);                         // Silt Narrows
			Goal(9,  ELevelGoal::Cap, 15);                         // Ashen Mist
			Goal(10, ELevelGoal::Reliquary, 0, FIntPoint(1, 2));   // Veil Crossing
			Goal(12, ELevelGoal::Fusions, 3);                      // Gutter Climb
			Goal(13, ELevelGoal::Reliquary, 0, FIntPoint(3, 2));   // Chimney Row
			Goal(19, ELevelGoal::NoProducers, 500);                // Ashvent Reach
			Goal(20, ELevelGoal::Keep, 0);                         // Kilnmouth
			Goal(22, ELevelGoal::Reliquary, 0, FIntPoint(2, 2));   // Scorch Furrows (clear of its vents)
			Goal(25, ELevelGoal::Fusions, 3);                      // Saltwind Span
			Goal(26, ELevelGoal::Keep, 0);                         // Gullwrack Causeway
			Goal(28, ELevelGoal::NoProducers, 500);                // Hollow Spans
			return T;
		}();
		return L;
	}

	const TArray<int32>& StarterCards()
	{
		static const TArray<int32> S = { 0, 1 };
		return S;
	}

	FString GoalName(ELevelGoal G)
	{
		switch (G)
		{
		case ELevelGoal::Keep:        return TEXT("Unbroken Keep");
		case ELevelGoal::Fusions:     return TEXT("Fusion quota");
		case ELevelGoal::Reliquary:   return TEXT("Guard the Reliquary");
		case ELevelGoal::Cap:         return TEXT("Defender cap");
		case ELevelGoal::NoProducers: return TEXT("Lean stores");
		default:                      return TEXT("Hold the waves");
		}
	}

	FString GoalText(const FLevelDef& L)
	{
		switch (L.Goal)
		{
		case ELevelGoal::Keep:        return TEXT("No foe may reach the pylons");
		case ELevelGoal::Fusions:     return FString::Printf(TEXT("Weave %d fusions before the last wave falls"), L.GoalValue);
		case ELevelGoal::Reliquary:   return FString::Printf(TEXT("Guard the Reliquary in lane %d: no foe on foot may reach it"), L.GoalTile.X + 1);
		case ELevelGoal::Cap:         return FString::Printf(TEXT("Field at most %d defenders at once"), L.GoalValue);
		case ELevelGoal::NoProducers: return FString::Printf(TEXT("No glow producers: sky motes only, +%d starting glow"), L.GoalValue);
		default:                      return FString::Printf(TEXT("Hold all %d waves"), L.Waves);
		}
	}

	bool IsProducer(EUnit U) { return U != EUnit::None && Unit(U).GlowInterval > 0.f; }

	EHoneTrait HoneTrait(EUnit U)
	{
		if (U == EUnit::None) return EHoneTrait::None;
		const FUnitDef& D = Unit(U);
		if (D.Bolts > 0) return EHoneTrait::Pierce;
		if (D.HP >= 2000.f || D.ContactDps > 0.f || D.SlamDamage > 0.f) return EHoneTrait::Reflect;
		if (D.GlowInterval > 0.f) return EHoneTrait::Mote;
		if (D.SprayRange > 0.f) return EHoneTrait::Reach;
		return EHoneTrait::None;
	}

	const TCHAR* HoneTraitShort(EHoneTrait T)
	{
		switch (T)
		{
		case EHoneTrait::Pierce:  return TEXT("pierce");
		case EHoneTrait::Reflect: return TEXT("reflect");
		case EHoneTrait::Mote:    return TEXT("+1 mote");
		case EHoneTrait::Reach:   return TEXT("+1 reach");
		default:                  return TEXT("");
		}
	}

	bool GoalBarsUnit(const FLevelDef& L, EUnit U) { return L.Goal == ELevelGoal::NoProducers && IsProducer(U); }

	// the P4 mask: file-static, set by the Director (0 until it does, so tests see only ungated recipes)
	static uint32 GP4Mask = 0;
	void SetP4Mask(uint32 Mask) { GP4Mask = Mask; }
	uint32 P4Mask() { return GP4Mask; }

	bool ParseDifficulty(const FString& Text, EDifficulty& Out)
	{
		const FString T = Text.TrimStartAndEnd();
		if (T.IsEmpty()) return false;
		for (int32 L = 0; L < (int32)EDifficulty::Count; ++L)
		{
			const FDifficultyDef& D = Difficulty((EDifficulty)L);
			if (D.Name.Equals(T, ESearchCase::IgnoreCase) || (!D.LegacyName.IsEmpty() && D.LegacyName.Equals(T, ESearchCase::IgnoreCase)))
			{
				Out = (EDifficulty)L;
				return true;
			}
		}
		return false;
	}

	EUnit FuseResult(EUnit Placed, EUnit Card)
	{
		for (const FRecipe& R : Recipes())
		{
			if (!RecipeOpen(R.Gate, GP4Mask)) continue;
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
			if (!RecipeOpen(R[i].Gate, GP4Mask)) continue;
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
		if (U == EUnit::Hoarlight || U == EUnit::Cinderveil) return 2;   // Phase 4 triad results
		if (U == EUnit::Skyweave || U == EUnit::Riftmortar) return 2;   // counter-fusion triad and apex
		if (U >= EUnit::Scaldcrag && U <= EUnit::Sunforge) return 2;   // triad hybrids
		return 1;
	}

	static int32 EffectiveCostDepth(EUnit U, int32 Depth)
	{
		if (U == EUnit::None) return 0;
		const FUnitDef& D = Unit(U);
		if (CardUnits().Contains(U) || Depth > 8) return D.Cost;
		const int32 Fee = Tier(U) == 3 ? D.Cost : 0;   // an ultimate's Cost is its fusion fee (ResolveGloveDrop)
		for (const FRecipe& R : Recipes())
			if (R.Result == U && R.A != U && R.B != U)
				return EffectiveCostDepth(R.A, Depth + 1) + EffectiveCostDepth(R.B, Depth + 1) + Fee;
		for (const FTriad& T : Triads())
			if (T.Result == U)
				return EffectiveCostDepth(T.A, Depth + 1) + EffectiveCostDepth(T.B, Depth + 1) + EffectiveCostDepth(T.Cat, Depth + 1) + Fee;
		return D.Cost;
	}

	int32 EffectiveCost(EUnit U) { return EffectiveCostDepth(U, 0); }

	EUnit UnweaveInput(EUnit U)
	{
		// content breadth: an Unweaver leaves the cheapest ingredient of the route EffectiveCostDepth prices
		if (U == EUnit::None || Tier(U) < 1) return EUnit::None;
		EUnit In[3] = { EUnit::None, EUnit::None, EUnit::None };
		bool bFound = false;
		for (const FRecipe& R : Recipes())
			if (R.Result == U && R.A != U && R.B != U) { In[0] = R.A; In[1] = R.B; bFound = true; break; }
		if (!bFound)
			for (const FTriad& T : Triads())
				if (T.Result == U) { In[0] = T.A; In[1] = T.B; In[2] = T.Cat; bFound = true; break; }
		EUnit Best = EUnit::None;
		for (EUnit I : In)
		{
			if (I == EUnit::None || I == U) continue;
			if (Best == EUnit::None) { Best = I; continue; }
			const int32 Ci = EffectiveCost(I), Cb = EffectiveCost(Best);
			if (Ci < Cb || (Ci == Cb && Unit(I).HP < Unit(Best).HP)) Best = I;
		}
		return Best;
	}

	int32 CodexEffectiveCost(int32 Idx, int32& OutA, int32& OutB, int32& OutCat, int32& OutFee)
	{
		OutA = OutB = OutCat = OutFee = 0;
		const TArray<FRecipe>& R = Recipes();
		const TArray<FTriad>& T = Triads();
		EUnit A = EUnit::None, B = EUnit::None, Cat = EUnit::None, Res = EUnit::None;
		if (R.IsValidIndex(Idx)) { A = R[Idx].A; B = R[Idx].B; Res = R[Idx].Result; }
		else if (T.IsValidIndex(Idx - R.Num())) { const FTriad& Tr = T[Idx - R.Num()]; A = Tr.A; B = Tr.B; Cat = Tr.Cat; Res = Tr.Result; }
		else return 0;
		OutA = EffectiveCost(A);
		OutB = EffectiveCost(B);
		OutCat = Cat != EUnit::None ? EffectiveCost(Cat) : 0;
		OutFee = Tier(Res) == 3 ? Unit(Res).Cost : 0;
		return OutA + OutB + OutCat + OutFee;
	}

	float PaperDps(EUnit U)
	{
		if (U == EUnit::None) return 0.f;
		const FUnitDef& D = Unit(U);
		float Dps = D.ContactDps;
		if (D.FireInterval > 0.f) Dps += (D.Bolts * D.BoltDamage + D.SprayDamage) / D.FireInterval;
		if (D.SlamInterval > 0.f) Dps += D.SlamDamage / D.SlamInterval;
		return Dps;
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
		for (const FTriad& T : Triads())
			if (T.Result == Result) ++N;
		return N;
	}

	const TArray<FTriad>& Triads()
	{
		// A placed, B dropped on it, Cat already standing next to A (all three are used up). Shape says where:
		// Lane = left or right of A in the same lane, Column = above or below A in the next lane (same column).
		// Appended rows keep every older index (Discovered.csv keys triads by name, so the order is free anyway).
		static const TArray<FTriad> T = {
			{ EUnit::Glowbud, EUnit::Mistcap, EUnit::Rime, EUnit::Hoarlight, 7 },
			{ EUnit::Flare, EUnit::Gulpvine, EUnit::Mistcap, EUnit::Cinderveil, 7 },
			{ EUnit::Spark, EUnit::Slamstone, EUnit::Basalt, EUnit::Voltbarrier, 7 },
			{ EUnit::Netwall, EUnit::Mistcap, EUnit::Spitter, EUnit::Skyweave, 8 },   // counter fusions (shop gate 8)
			// triad hybrids (Triad lattice, gate 7): three elements in one tier-2 body
			{ EUnit::Rime, EUnit::Cinderpod, EUnit::Basalt, EUnit::Scaldcrag, 7, ETriadShape::Column },
			{ EUnit::Spark, EUnit::Mistcap, EUnit::Gulpvine, EUnit::Arcthistle, 7, ETriadShape::Column },
			{ EUnit::Glowbud, EUnit::Flare, EUnit::Slamstone, EUnit::Sunforge, 7, ETriadShape::Lane },
			// ultimate routes (gate 5, the Day 18 clear, like Hoarlight's Hoarveil row): one apex, then the card and the
			// tier-1 fusion that would have made its partner apex. The ultimate's fusion fee is still paid.
			{ EUnit::Solspire, EUnit::Glowbud, EUnit::TwinGlowbud, EUnit::Lumenarch, 5, ETriadShape::Lane },
			{ EUnit::Voltstorm, EUnit::Spark, EUnit::Hoarfang, EUnit::Stormlattice, 5, ETriadShape::Column },
			{ EUnit::Bulwark, EUnit::Spitter, EUnit::Bastion, EUnit::Aegisfold, 5, ETriadShape::Lane },
			{ EUnit::Cindermortar, EUnit::Cinderpod, EUnit::Lavasling, EUnit::Cinderfall, 5, ETriadShape::Column },
			{ EUnit::SlamKeep, EUnit::Basalt, EUnit::Thornwall, EUnit::Quakespire, 5, ETriadShape::Lane },
		};
		return T;
	}

	int32 FindTriad(EUnit Placed, EUnit Card, EUnit Left, EUnit Right, EUnit Up, EUnit Down, ETriadSide& OutSide)
	{
		OutSide = ETriadSide::None;
		const TArray<FTriad>& T = Triads();
		for (int32 i = 0; i < T.Num(); ++i)
		{
			if (!RecipeOpen(T[i].Gate, GP4Mask)) continue;
			if (T[i].A != Placed || T[i].B != Card) continue;
			// a triad looks only along its own shape: a catalyst on the other axis does not count
			const bool bCol = T[i].Shape == ETriadShape::Column;
			const EUnit First = bCol ? Up : Left, Second = bCol ? Down : Right;
			if (First == T[i].Cat) { OutSide = bCol ? ETriadSide::Up : ETriadSide::Left; return i; }
			if (Second == T[i].Cat) { OutSide = bCol ? ETriadSide::Down : ETriadSide::Right; return i; }
		}
		return -1;
	}

	FString TriadKey(int32 TriadIdx)
	{
		if (!Triads().IsValidIndex(TriadIdx)) return FString();
		const FTriad& T = Triads()[TriadIdx];
		return Unit(T.A).Name + TEXT("+") + Unit(T.B).Name + TEXT("+") + Unit(T.Cat).Name + TEXT(">") + Unit(T.Result).Name;
	}

	int32 CodexCount() { return Recipes().Num() + Triads().Num(); }

	EUnit CodexResult(int32 Idx)
	{
		const int32 NR = Recipes().Num();
		if (Idx >= 0 && Idx < NR) return Recipes()[Idx].Result;
		if (Idx >= NR && Idx < CodexCount()) return Triads()[Idx - NR].Result;
		return EUnit::None;
	}

	uint8 CodexGate(int32 Idx)
	{
		const int32 NR = Recipes().Num();
		if (Idx >= 0 && Idx < NR) return Recipes()[Idx].Gate;
		if (Idx >= NR && Idx < CodexCount()) return Triads()[Idx - NR].Gate;
		return 0;
	}

	int32 GateLevel(uint8 Gate)
	{
		const TArray<FLevelDef>& L = Levels();
		for (int32 i = 0; Gate > 0 && i < L.Num(); ++i)
			if (L[i].RecipeGate == Gate) return i;
		return -1;
	}

	FString GateLockText(uint8 Gate)
	{
		const int32 L = GateLevel(Gate);
		return L >= 0 ? FString::Printf(TEXT("Locked: clear Day %d"), L + 1) : FString(TEXT("Locked: Facet shop"));
	}

	const TCHAR* CardKeyLabel(int32 CardIdx)
	{
		static const TCHAR* Labels[] = { TEXT("1"), TEXT("2"), TEXT("3"), TEXT("4"), TEXT("5"), TEXT("6"), TEXT("7"),
			TEXT("8"), TEXT("9"), TEXT("0"), TEXT("-"), TEXT("="), TEXT("Bk"), TEXT("["), TEXT("]"), TEXT("\\"),
			TEXT(";"), TEXT("'"), TEXT(",") };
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

	FString SerializeDiscovered(const TArray<bool>& Fused, const TArray<bool>& TriadFused)
	{
		FString Out = SerializeDiscovered(Fused);
		for (int32 i = 0; i < Triads().Num() && i < TriadFused.Num(); ++i)
			if (TriadFused[i]) Out += TriadKey(i) + TEXT("\n");
		return Out;
	}

	// The lobbing line was renamed to -sling; saves written before the rename still carry the old suffix.
	FString MigrateUnitNames(const FString& Line)
	{
		return Line.Replace(TEXT("pult"), TEXT("sling"), ESearchCase::CaseSensitive); // provenance:allow (old save suffix)
	}

	void ParseDiscoveredTriads(const TArray<FString>& Lines, TArray<bool>& TriadFused)
	{
		TriadFused.Init(false, Triads().Num());
		for (const FString& Raw : Lines)
		{
			const FString Line = MigrateUnitNames(Raw.TrimStartAndEnd());
			for (int32 i = 0; i < Triads().Num(); ++i)
				if (Line == TriadKey(i)) TriadFused[i] = true;
		}
	}

	void ParseDiscovered(const TArray<FString>& Lines, TArray<bool>& Fused)
	{
		const TArray<FRecipe>& R = Recipes();
		Fused.Init(false, R.Num());
		const bool bV2 = Lines.Num() > 0 && Lines[0].TrimStartAndEnd() == TEXT("#v2");
		for (int32 l = bV2 ? 1 : 0; l < Lines.Num(); ++l)
		{
			const FString Line = MigrateUnitNames(Lines[l].TrimStartAndEnd());
			if (Line.IsEmpty() || Line.StartsWith(TEXT("#"))) continue;
			if (bV2)
			{
				const int32 Idx = RecipeFromKey(Line);
				if (Idx >= 0) Fused[Idx] = true;
				continue;
			}
			// legacy: a result name; credit only its first recipe (the default route)
			for (int32 i = 0; i < R.Num(); ++i)
				if (Unit(R[i].Result).Name == Line) { Fused[i] = true; break; }
		}
	}

	FString SerializeCodexV3(const TArray<int32>& Counts, const TArray<uint8>& Clues)
	{
		const int32 NR = Recipes().Num();
		FString Out = TEXT("#v3\n");
		for (int32 i = 0; i < CodexCount(); ++i)
		{
			const int32 N = Counts.IsValidIndex(i) ? FMath::Max(0, Counts[i]) : 0;
			const int32 Cl = Clues.IsValidIndex(i) ? FMath::Min<int32>(Clues[i], MaxClue) : 0;
			if (N == 0 && Cl == 0) continue;
			Out += FString::Printf(TEXT("%s|%d|%d\n"), *(i < NR ? RecipeKey(i) : TriadKey(i - NR)), N, Cl);
		}
		return Out + TEXT("#end\n");
	}

	void ParseCodexV3(const TArray<FString>& Lines, TArray<int32>& Counts, TArray<uint8>& Clues)
	{
		const int32 NR = Recipes().Num(), NC = CodexCount();
		Counts.Init(0, NC);
		Clues.Init(0, NC);
		if (!(Lines.Num() > 0 && Lines[0].TrimStartAndEnd() == TEXT("#v3")))
		{
			// v2 / legacy: fused means one fusion so far, and no clues yet
			TArray<bool> Fused, TriFused;
			ParseDiscovered(Lines, Fused);
			ParseDiscoveredTriads(Lines, TriFused);
			for (int32 i = 0; i < NC; ++i)
				if (i < NR ? Fused[i] : TriFused[i - NR]) Counts[i] = 1;
			return;
		}
		TMap<FString, int32> ByKey;
		for (int32 i = 0; i < NC; ++i) ByKey.Add(i < NR ? RecipeKey(i) : TriadKey(i - NR), i);
		for (int32 l = 1; l < Lines.Num(); ++l)
		{
			TArray<FString> Parts;
			MigrateUnitNames(Lines[l].TrimStartAndEnd()).ParseIntoArray(Parts, TEXT("|"), false);
			if (Parts.Num() != 3) continue;
			const int32* Idx = ByKey.Find(Parts[0]);
			if (!Idx) continue;
			Counts[*Idx] = FMath::Max(0, FCString::Atoi(*Parts[1]));
			Clues[*Idx] = uint8(FMath::Clamp(FCString::Atoi(*Parts[2]), 0, MaxClue));
		}
	}

	bool DiscoveredFileOk(const FString& Txt)
	{
		if (Txt.TrimStartAndEnd().IsEmpty()) return false;
		if (!Txt.StartsWith(TEXT("#v3"))) return true;
		return Txt.TrimEnd().EndsWith(TEXT("#end"));
	}

	int32 MasteryTier(int32 Fusions)
	{
		return Fusions >= MasteryAt[2] ? 3 : Fusions >= MasteryAt[1] ? 2 : Fusions >= MasteryAt[0] ? 1 : 0;
	}

	int32 FacetsForClear(int32 LevelIdx, bool bFirst)
	{
		return bFirst ? 10 + 2 * LevelIdx : 3 + LevelIdx / 3;
	}

	// ---- Facet crests
	const TArray<FCrestDef>& LevelCrests(int32 Level)
	{
		static const TArray<TArray<FCrestDef>> T = []
		{
			// Swift crests are sized from the wave clock: about when the last wave would land at the natural
			// pace, plus a little, so a win inside it means calling a few waves early
			auto Swift = [](int32 Lv) { const int32 W = Levels()[Lv].Waves; return ((16 + 30 * (W - 1) + 15 + 9) / 10) * 10; };
			auto C = [](ECrest K, int32 V) { FCrestDef D; D.Kind = K; D.Value = V; return D; };
			TArray<TArray<FCrestDef>> L;
			L.Add({ C(ECrest::NoBreach, 0), C(ECrest::MaxDefenders, 8),  C(ECrest::Fusions, 1) });        // First Light
			L.Add({ C(ECrest::NoBreach, 0), C(ECrest::Combo, 4),         C(ECrest::Cards, 3) });          // Clover Rise
			L.Add({ C(ECrest::NoBreach, 0), C(ECrest::Fusions, 2),       C(ECrest::Combo, 5) });          // Hearth Gate (boss)
			L.Add({ C(ECrest::NoBreach, 0), C(ECrest::MaxDefenders, 10), C(ECrest::Cards, 4) });          // Lantern Moss
			L.Add({ C(ECrest::Combo, 5),    C(ECrest::Fusions, 2),       C(ECrest::Under, Swift(4)) });   // Owl Hollow
			L.Add({ C(ECrest::NoBreach, 0), C(ECrest::MaxDefenders, 14), C(ECrest::Fusions, 3) });        // Moonless March (boss)
			L.Add({ C(ECrest::NoBreach, 0), C(ECrest::Cards, 5),         C(ECrest::Combo, 5) });          // Reed Ferry
			L.Add({ C(ECrest::MaxDefenders, 14), C(ECrest::Fusions, 3),  C(ECrest::Under, Swift(7)) });   // Silt Narrows
			L.Add({ C(ECrest::NoBreach, 0), C(ECrest::Combo, 6),         C(ECrest::Cards, 5) });          // Floodmark
			L.Add({ C(ECrest::BackClear, 5), C(ECrest::NoBreach, 0),     C(ECrest::Fusions, 3) });        // Ashen Mist (fog: stay back)
			L.Add({ C(ECrest::BackClear, 6), C(ECrest::Combo, 6),        C(ECrest::Under, Swift(10)) });  // Veil Crossing
			L.Add({ C(ECrest::NoBreach, 0), C(ECrest::BackClear, 6),     C(ECrest::Fusions, 4) });        // Blind Bastion (boss)
			L.Add({ C(ECrest::NoBreach, 0), C(ECrest::MaxDefenders, 16), C(ECrest::Cards, 6) });          // Gutter Climb
			L.Add({ C(ECrest::Fusions, 4),  C(ECrest::Combo, 7),         C(ECrest::Under, Swift(13)) });  // Chimney Row
			L.Add({ C(ECrest::NoBreach, 0), C(ECrest::MaxDefenders, 18), C(ECrest::Fusions, 5) });        // Crown of Slate
			L.Add({ C(ECrest::NoBreach, 0), C(ECrest::Fusions, 3),       C(ECrest::Under, Swift(15)) });  // Shardfield (belt: no card pick)
			L.Add({ C(ECrest::NoBreach, 0), C(ECrest::Cards, 5),         C(ECrest::Fusions, 3) });        // The Drowned Gate (boss)
			L.Add({ C(ECrest::NoBreach, 0), C(ECrest::MaxDefenders, 14), C(ECrest::Combo, 6) });          // Crownfall (belt, boss)
			// ---- content breadth: Emberwaste (18..23), then Driftspan (24..29)
			L.Add({ C(ECrest::NoBreach, 0), C(ECrest::Fusions, 2),       C(ECrest::Cards, 5) });          // Cinder Steps
			L.Add({ C(ECrest::NoBreach, 0), C(ECrest::Combo, 5),         C(ECrest::Under, Swift(19)) });  // Ashvent Reach
			L.Add({ C(ECrest::MaxDefenders, 14), C(ECrest::Fusions, 3),  C(ECrest::Combo, 6) });          // Kilnmouth
			L.Add({ C(ECrest::NoBreach, 0), C(ECrest::Cards, 5),         C(ECrest::Fusions, 3) });        // Slagfall Terrace
			L.Add({ C(ECrest::NoBreach, 0), C(ECrest::Combo, 6),         C(ECrest::Under, Swift(22)) });  // Scorch Furrows
			L.Add({ C(ECrest::NoBreach, 0), C(ECrest::MaxDefenders, 16), C(ECrest::Fusions, 4) });        // Furnace Crown (boss)
			L.Add({ C(ECrest::NoBreach, 0), C(ECrest::Fusions, 2),       C(ECrest::Cards, 5) });          // Broken Pier
			L.Add({ C(ECrest::NoBreach, 0), C(ECrest::Combo, 5),         C(ECrest::Under, Swift(25)) });  // Saltwind Span
			L.Add({ C(ECrest::MaxDefenders, 14), C(ECrest::Fusions, 3),  C(ECrest::Combo, 6) });          // Gullwrack Causeway
			L.Add({ C(ECrest::NoBreach, 0), C(ECrest::Cards, 5),         C(ECrest::Fusions, 3) });        // Tidebreak Arches
			L.Add({ C(ECrest::NoBreach, 0), C(ECrest::Combo, 6),         C(ECrest::Under, Swift(28)) });  // Hollow Spans
			L.Add({ C(ECrest::NoBreach, 0), C(ECrest::MaxDefenders, 16), C(ECrest::Fusions, 4) });        // The Last Span (boss)
			check(L.Num() == Levels().Num());
			return L;
		}();
		static const TArray<FCrestDef> None;
		return T.IsValidIndex(Level) ? T[Level] : None;
	}

	void BoardHazards(EBoard B, const FLevelDef* Level, int32 FieldCols, TArray<FIntPoint>& OutVents, TArray<int32>& OutBroken)
	{
		OutVents.Reset();
		OutBroken.Reset();
		const bool bOwn = Level && Level->Board == B;
		auto ColOk = [FieldCols](int32 C) { return C >= 1 && C <= FieldCols - 2; };
		if (B == EBoard::Ember)
		{
			// vents are (row, col); a board with no level layout (the --board flag) gets three
			const TArray<FIntPoint> Def = { FIntPoint(1, 3), FIntPoint(4, 5), FIntPoint(2, 6) };
			for (const FIntPoint& V : (bOwn && Level->Vents.Num() > 0) ? Level->Vents : Def)
				if (V.X >= 0 && V.X < PrismConst::Rows && ColOk(V.Y)) OutVents.AddUnique(V);
		}
		else if (B == EBoard::Drift)
		{
			const TArray<int32> Def = { 4 };
			for (int32 C : (bOwn && Level->Broken.Num() > 0) ? Level->Broken : Def)
				if (ColOk(C)) OutBroken.AddUnique(C);
			OutBroken.Sort();
		}
	}

	int32 CrestTotal()
	{
		int32 N = 0;
		for (int32 i = 0; i < Levels().Num(); ++i) N += LevelCrests(i).Num();
		return N;
	}

	bool CrestMet(const FCrestDef& C, const FCrestRun& R)
	{
		switch (C.Kind)
		{
		case ECrest::NoBreach:     return R.Breached == 0;
		case ECrest::MaxDefenders: return R.PeakDefenders <= C.Value;
		case ECrest::Fusions:      return R.Fusions >= C.Value;
		case ECrest::Combo:        return R.PeakCombo >= C.Value;
		case ECrest::Under:        return R.RunTime <= (float)C.Value;
		case ECrest::Cards:        return R.CardsBrought > 0 && R.CardsBrought <= C.Value;
		case ECrest::BackClear:    return R.MaxDefCol < C.Value;
		default:                   return false;
		}
	}

	bool CrestBroken(const FCrestDef& C, const FCrestRun& R)
	{
		// only the hold-type crests can be lost before the win; the reach-type ones stay open until it
		switch (C.Kind)
		{
		case ECrest::NoBreach: case ECrest::MaxDefenders: case ECrest::Under: case ECrest::Cards: case ECrest::BackClear:
			return !CrestMet(C, R);
		default: return false;
		}
	}

	FString CrestText(const FCrestDef& C)
	{
		switch (C.Kind)
		{
		case ECrest::NoBreach:     return TEXT("Untouched: no foe reaches a pylon");
		case ECrest::MaxDefenders: return FString::Printf(TEXT("Lean keep: never more than %d defenders"), C.Value);
		case ECrest::Fusions:      return FString::Printf(TEXT("Fuse %d time%s"), C.Value, C.Value == 1 ? TEXT("") : TEXT("s"));
		case ECrest::Combo:        return FString::Printf(TEXT("Chain a %d-kill combo"), C.Value);
		case ECrest::Under:        return FString::Printf(TEXT("Swift: win within %d:%02d"), C.Value / 60, C.Value % 60);
		case ECrest::Cards:        return FString::Printf(TEXT("Travel light: bring %d cards or fewer"), C.Value);
		case ECrest::BackClear:    return FString::Printf(TEXT("Hold back: no defender past column %d"), C.Value);
		default:                   return FString();
		}
	}

	FString CrestShort(const FCrestDef& C, const FCrestRun& R)
	{
		switch (C.Kind)
		{
		case ECrest::NoBreach:     return TEXT("Untouched");
		case ECrest::MaxDefenders: return FString::Printf(TEXT("Lean %d/%d"), R.PeakDefenders, C.Value);
		case ECrest::Fusions:      return FString::Printf(TEXT("Fuse %d/%d"), FMath::Min(R.Fusions, C.Value), C.Value);
		case ECrest::Combo:        return FString::Printf(TEXT("Combo %d/%d"), FMath::Min(R.PeakCombo, C.Value), C.Value);
		case ECrest::Under:        return FString::Printf(TEXT("Swift %d:%02d"), C.Value / 60, C.Value % 60);
		case ECrest::Cards:        return FString::Printf(TEXT("Light %d/%d"), R.CardsBrought, C.Value);
		case ECrest::BackClear:    return FString::Printf(TEXT("Back %d"), C.Value);
		default:                   return FString();
		}
	}

	uint8 CrestBits(int32 Level, const FCrestRun& R)
	{
		const TArray<FCrestDef>& Cs = LevelCrests(Level);
		uint8 Bits = 0;
		for (int32 i = 0; i < Cs.Num() && i < 8; ++i) if (CrestMet(Cs[i], R)) Bits |= (uint8)(1u << i);
		return Bits;
	}

	TArray<int32> FoeCounters(EEnemy Type)
	{
		TArray<EUnit> Us;
		switch (Type)
		{
		case EEnemy::Drifter: case EEnemy::Kitewing: case EEnemy::Brinecrawler: Us = { EUnit::Tethervine }; break;
		case EEnemy::Burrower:                     Us = { EUnit::TremorStake }; break;
		case EEnemy::Warden: case EEnemy::Slingwretch: Us = { EUnit::Pebblesling, EUnit::Mistcap }; break;
		case EEnemy::Vaulter:                      Us = { EUnit::Basalt }; break;
		default: break;
		}
		TArray<int32> Out;
		for (EUnit U : Us) { const int32 Ci = CardUnits().Find(U); if (Ci != INDEX_NONE) Out.Add(Ci); }
		return Out;
	}

	static const TCHAR* const MetaItemKeys[3] = { TEXT("item.lens"), TEXT("item.rind"), TEXT("item.quick") };

	FString SerializeMeta(const FMeta& M)
	{
		FString S = FString::Printf(TEXT("version=2\nfacets=%d\n"), M.Facets);   // 2: SaveMeta ends the file with "end=1"
		for (int32 k = 0; k < 3; ++k) S += FString::Printf(TEXT("%s=%d\n"), MetaItemKeys[k], M.Ranks[k]);
		// Phase 4 difficulty marks, one line per marked level in level order ("mark.<idx>=<bits>")
		TArray<int32> Lv;
		M.Marks.GetKeys(Lv);
		Lv.Sort();
		for (int32 L : Lv)
			if (const uint8 Bits = M.Marks[L]) S += FString::Printf(TEXT("mark.%d=%d\n"), L, (int32)Bits);
		// Facet crests and the defeat counts, one line per level in level order (only what is set)
		TArray<int32> Cl;
		M.Crests.GetKeys(Cl);
		Cl.Sort();
		for (int32 L : Cl)
			if (const uint8 Bits = M.Crests[L]) S += FString::Printf(TEXT("crest.%d=%d\n"), L, (int32)Bits);
		TArray<int32> Fl;
		M.Fails.GetKeys(Fl);
		Fl.Sort();
		for (int32 L : Fl)
			if (const int32 N = M.Fails[L]) S += FString::Printf(TEXT("fails.%d=%d\n"), L, N);
		if (M.P4Bought) S += FString::Printf(TEXT("p4.bought=%u\n"), M.P4Bought);
		if (M.MurkSeen) S += FString::Printf(TEXT("murk.seen=%llu\n"), (unsigned long long)M.MurkSeen);
		// the Geode (only what is set, so a save that never touched it reads as before)
		const FGeode& G = M.Geode;
		if (G.HighWater > 0) S += FString::Printf(TEXT("geode.hw=%lld\n"), (long long)G.HighWater);
		for (int32 i = 0; i < GeodeSockets; ++i)
			if (G.S[i].Hue >= 0) S += FString::Printf(TEXT("geode.s%d=%d,%d\n"), i, (int32)G.S[i].Hue, G.S[i].GrowthMin);
		if (G.Queue.Num())
		{
			TArray<FString> Q;
			for (const FGeodeSocket& N : G.Queue) Q.Add(N.GrowthMin > 0 ? FString::Printf(TEXT("%d:%d"), (int32)N.Hue, N.GrowthMin) : FString::FromInt(N.Hue));
			S += FString::Printf(TEXT("geode.queue=%s\n"), *FString::Join(Q, TEXT(",")));
		}
		if (G.HuesHarvested) S += FString::Printf(TEXT("geode.harv=%d\n"), (int32)G.HuesHarvested);
		if (G.BoonGlow > 0) S += FString::Printf(TEXT("geode.boon=%d\n"), G.BoonGlow);
		if (G.Src.Num()) S += FString::Printf(TEXT("geode.src=%s\n"), *FString::Join(G.Src, TEXT(",")));
		// skins: the Facet-bought ids, then one selection per unit in EUnit order (only what is set)
		if (M.SkinsOwned.Num()) S += FString::Printf(TEXT("skin.owned=%s\n"), *FString::Join(M.SkinsOwned, TEXT(",")));
		TArray<EUnit> Su;
		M.SkinSel.GetKeys(Su);
		Su.Sort([](EUnit A, EUnit B) { return (int32)A < (int32)B; });
		for (EUnit U : Su)
			if (!M.SkinSel[U].IsEmpty()) S += FString::Printf(TEXT("skin.sel.%d=%s\n"), (int32)U, *M.SkinSel[U]);
		// batch C: the Daily streak and the Keepsakes earned (only what is set, so an older save reads as before)
		if (M.DailyLast) S += FString::Printf(TEXT("daily.last=%d\n"), M.DailyLast);
		if (M.DailyStreak) S += FString::Printf(TEXT("daily.streak=%d\n"), M.DailyStreak);
		if (M.DailyPeak) S += FString::Printf(TEXT("daily.peak=%d\n"), M.DailyPeak);
		if (M.DailyBest) S += FString::Printf(TEXT("daily.best=%d\n"), M.DailyBest);
		if (M.DailyBestDate) S += FString::Printf(TEXT("daily.bestdate=%d\n"), M.DailyBestDate);
		if (M.Keeps.Num()) S += FString::Printf(TEXT("keep=%s\n"), *FString::Join(M.Keeps, TEXT(",")));
		if (M.bTutorialDone) S += TEXT("tutorial.done=1\n");   // the First Light guide: absent on an older save, which reads as not done
		return S;
	}

	// a plain non-negative integer ("12"; not "-1", "1.5", "" or "x"), for the Geode keys
	static bool GeodeInt(const FString& V, int64& Out)
	{
		if (V.IsEmpty() || V.Len() > 18) return false;
		for (TCHAR C : V) if (C < TEXT('0') || C > TEXT('9')) return false;
		Out = FCString::Atoi64(*V);
		return true;
	}

	// "<hue>,<growth>" (a socket) or "<hue>:<growth>" / "<hue>" (a queue entry); false when malformed
	static bool GeodeNodule(const FString& V, const TCHAR* Sep, bool bGrowthOptional, FGeodeSocket& Out)
	{
		FString H = V, Gr;
		if (!V.Split(Sep, &H, &Gr)) { if (!bGrowthOptional) return false; Gr = TEXT("0"); }
		H.TrimStartAndEndInline(); Gr.TrimStartAndEndInline();
		int64 Hue = 0, Grow = 0;
		if (!GeodeInt(H, Hue) || !GeodeInt(Gr, Grow) || Hue >= GeodeHues) return false;
		Out.Hue = (int8)Hue;
		Out.GrowthMin = (int32)FMath::Min<int64>(Grow, GeodeMaxGrowth);
		return true;
	}

	static bool ParseGeodeKey(const FString& Key, const FString& Val, FGeode& G)
	{
		int64 N = 0;
		if (Key == TEXT("geode.hw")) { if (GeodeInt(Val, N)) G.HighWater = N; return true; }
		if (Key == TEXT("geode.harv")) { if (GeodeInt(Val, N)) G.HuesHarvested = (uint8)FMath::Min<int64>(N, (1 << GeodeHues) - 1); return true; }
		if (Key == TEXT("geode.boon")) { if (GeodeInt(Val, N)) G.BoonGlow = (int32)FMath::Min<int64>(N, 1000); return true; }
		if (Key == TEXT("geode.queue"))
		{
			TArray<FString> Parts;
			Val.ParseIntoArray(Parts, TEXT(","), true);
			G.Queue.Reset();
			for (const FString& P : Parts)
			{
				FGeodeSocket Nod;
				if (G.Queue.Num() < GeodeQueueMax && GeodeNodule(P.TrimStartAndEnd(), TEXT(":"), true, Nod)) G.Queue.Add(Nod);
			}
			return true;
		}
		if (Key == TEXT("geode.src"))
		{
			TArray<FString> Parts;
			Val.ParseIntoArray(Parts, TEXT(","), true);
			G.Src.Reset();
			for (FString& P : Parts) { P.TrimStartAndEndInline(); if (!P.IsEmpty()) G.Src.AddUnique(P); }
			return true;
		}
		if (Key.Len() == 8 && Key.StartsWith(TEXT("geode.s"), ESearchCase::CaseSensitive))
		{
			const int32 i = Key[7] - TEXT('0');
			if (i < 0 || i >= GeodeSockets) return false;
			FGeodeSocket Nod;
			G.S[i] = GeodeNodule(Val, TEXT(","), false, Nod) ? Nod : FGeodeSocket();   // malformed: the socket is empty
			return true;
		}
		return false;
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
			if (Key.StartsWith(TEXT("geode."), ESearchCase::CaseSensitive))
			{
				if (ParseGeodeKey(Key, Val, Out.Geode)) bAny = true;
				continue;
			}
			if (Key == TEXT("skin.owned"))
			{
				// Facet-bought skin ids; unknown ids and non-Facet skins (derived, never stored) are dropped
				TArray<FString> Parts;
				Val.ParseIntoArray(Parts, TEXT(","), true);
				Out.SkinsOwned.Reset();
				for (FString& P : Parts)
				{
					P.TrimStartAndEndInline();
					const FSkinDef* S = SkinById(P);
					if (S && S->Src == ESkinSrc::Facets) Out.SkinsOwned.AddUnique(S->Id);
				}
				bAny = true;
				continue;
			}
			if (Key.StartsWith(TEXT("skin.sel."), ESearchCase::CaseSensitive))
			{
				// "skin.sel.<EUnit int>=<id>": kept only when the id exists and belongs to that unit
				const FString Idx = Key.Mid(9);
				if (Idx.IsEmpty() || !Idx.IsNumeric() || Idx.Contains(TEXT("-")) || Idx.Contains(TEXT("."))) continue;
				const FSkinDef* S = SkinById(Val);
				if (S && (int32)S->Unit == FCString::Atoi(*Idx)) Out.SkinSel.Add(S->Unit, S->Id);
				bAny = true;
				continue;
			}
			if (Key == TEXT("keep"))
			{
				// earned Keepsake ids; an id no longer in the ledger is dropped
				TArray<FString> Parts;
				Val.ParseIntoArray(Parts, TEXT(","), true);
				Out.Keeps.Reset();
				for (FString& P : Parts)
				{
					P.TrimStartAndEndInline();
					if (KeepsakeById(P)) Out.Keeps.AddUnique(P);
				}
				bAny = true;
				continue;
			}
			if (Key.StartsWith(TEXT("daily."), ESearchCase::CaseSensitive))
			{
				// plain non-negative ints; a malformed value leaves the default
				int64 N = 0;
				if (!GeodeInt(Val, N)) continue;
				const int32 C = (int32)FMath::Min<int64>(N, 99999999);
				if (Key == TEXT("daily.last")) Out.DailyLast = C;
				else if (Key == TEXT("daily.streak")) Out.DailyStreak = FMath::Min(C, 100000);
				else if (Key == TEXT("daily.peak")) Out.DailyPeak = FMath::Min(C, 100000);
				else if (Key == TEXT("daily.best")) Out.DailyBest = C;
				else if (Key == TEXT("daily.bestdate")) Out.DailyBestDate = C;
				else continue;
				bAny = true;
				continue;
			}
			if (Val.IsEmpty() || !Val.IsNumeric()) continue;
			const int32 V = FCString::Atoi(*Val);
			if (Key == TEXT("tutorial.done")) { Out.bTutorialDone = V > 0; bAny = true; continue; }
			if (Key == TEXT("facets")) { Out.Facets = FMath::Max(0, V); bAny = true; continue; }
			if (Key == TEXT("p4.bought") || Key == TEXT("murk.seen"))
			{
				// unsigned bitmasks; a negative or fractional value is ignored
				if (Val.Contains(TEXT("-")) || Val.Contains(TEXT("."))) continue;
				if (Key == TEXT("p4.bought")) Out.P4Bought = (uint32)FMath::Clamp<int64>(FCString::Atoi64(*Val), 0, 0xFFFFFFFFll);
				else Out.MurkSeen = FCString::Strtoui64(*Val, nullptr, 10);   // one bit per EEnemy, up to 64
				bAny = true;
				continue;
			}
			if (Key.StartsWith(TEXT("mark."), ESearchCase::CaseSensitive))
			{
				// "mark.<idx>=<bits>": a level index and its difficulty bits (4 difficulties, so 0..15)
				const FString Idx = Key.Mid(5);
				if (Idx.IsEmpty() || !Idx.IsNumeric() || Idx.Contains(TEXT("-")) || Idx.Contains(TEXT("."))) continue;
				// a level past the table (a hand edit, or a save from a build with more levels) is dropped
				const int64 Li = FCString::Atoi64(*Idx);
				if (Li < 0 || Li >= Levels().Num()) continue;
				// keep the full 4-bit value: bits 2 and 3 are the Shatterpoint and Blackglass marks
				const uint8 Bits = (uint8)FMath::Clamp(V, 0, (1 << (int32)EDifficulty::Count) - 1);
				if (Bits) Out.Marks.Add((int32)Li, Bits);
				bAny = true;
				continue;
			}
			if (Key.StartsWith(TEXT("crest."), ESearchCase::CaseSensitive) || Key.StartsWith(TEXT("fails."), ESearchCase::CaseSensitive))
			{
				// "crest.<idx>=<bits>" (three crests, so 0..7) and "fails.<idx>=<n>" (losses since the last win, 0..999)
				const FString Idx = Key.Mid(6);
				if (Idx.IsEmpty() || !Idx.IsNumeric() || Idx.Contains(TEXT("-")) || Idx.Contains(TEXT("."))) continue;
				const int64 Li = FCString::Atoi64(*Idx);
				if (Li < 0 || Li >= Levels().Num()) continue;
				if (Key[0] == TEXT('c'))
				{
					const uint8 Bits = (uint8)FMath::Clamp(V, 0, (1 << CrestsPerLevel) - 1);
					if (Bits) Out.Crests.Add((int32)Li, Bits);
				}
				else
				{
					const int32 N = FMath::Clamp(V, 0, 999);
					if (N) Out.Fails.Add((int32)Li, N);
				}
				bAny = true;
				continue;
			}
			for (int32 k = 0; k < 3; ++k)
				if (Key == MetaItemKeys[k]) { Out.Ranks[k] = FMath::Clamp(V, 0, 3); bAny = true; }
		}
		return bAny;
	}

	// ---- the Geode
	int32 GeodeStage(int32 GrowthMin)
	{
		return GrowthMin < 120 ? 0 : GrowthMin < 360 ? 1 : GrowthMin < GeodeMaxGrowth ? 2 : 3;
	}

	int32 GeodeStageStart(int32 Stage)
	{
		static const int32 Start[4] = { 0, 120, 360, GeodeMaxGrowth };
		return Start[FMath::Clamp(Stage, 0, 3)];
	}

	const TCHAR* GeodeStageName(int32 Stage)
	{
		static const TCHAR* const N[4] = { TEXT("Nodule"), TEXT("Druse"), TEXT("Spar"), TEXT("Crown") };
		return N[FMath::Clamp(Stage, 0, 3)];
	}

	const TCHAR* GeodeHueName(int32 Hue)
	{
		static const TCHAR* const N[GeodeHues] = { TEXT("Lumen"), TEXT("Ember"), TEXT("Rime"), TEXT("Volt"), TEXT("Basalt"), TEXT("Murkglass") };
		return (Hue >= 0 && Hue < GeodeHues) ? N[Hue] : TEXT("");
	}

	FLinearColor GeodeHueColor(int32 Hue)
	{
		static const FLinearColor C[GeodeHues] = {
			FLinearColor(1.00f, 0.90f, 0.55f),   // Lumen: warm gold-white
			FLinearColor(1.00f, 0.42f, 0.18f),   // Ember
			FLinearColor(0.55f, 0.85f, 1.00f),   // Rime
			FLinearColor(0.72f, 0.45f, 1.00f),   // Volt
			FLinearColor(0.62f, 0.52f, 0.44f),   // Basalt
			FLinearColor(0.25f, 0.75f, 0.62f) }; // Murkglass
		return (Hue >= 0 && Hue < GeodeHues) ? C[Hue] : FLinearColor(0.4f, 0.4f, 0.45f);
	}

	bool GeodeResonant(const FGeode& G, int32 i)
	{
		if (i < 0 || i >= GeodeSockets || G.S[i].Hue < 0) return false;
		const int32 H = G.S[i].Hue;
		const int32 Col = i % 3;
		if (Col > 0 && G.S[i - 1].Hue == H) return true;
		if (Col < 2 && G.S[i + 1].Hue == H) return true;
		if (i - 3 >= 0 && G.S[i - 3].Hue == H) return true;
		if (i + 3 < GeodeSockets && G.S[i + 3].Hue == H) return true;
		return false;
	}

	int32 GeodeAdvance(FGeode& G, int64 Now, int32 TemperMin)
	{
		int64 Credit = 0;
		if (G.HighWater == 0) G.HighWater = Now;
		else if (Now > G.HighWater) { Credit = FMath::Min<int64>(Now - G.HighWater, GeodeClockCap); G.HighWater = Now; }
		const int32 Min = (int32)(Credit / 60) + FMath::Max(0, TemperMin);
		if (Min <= 0) return 0;
		bool Res[GeodeSockets];
		for (int32 i = 0; i < GeodeSockets; ++i) Res[i] = GeodeResonant(G, i);   // from the layout before anything grows
		for (int32 i = 0; i < GeodeSockets; ++i)
			if (G.S[i].Hue >= 0)
				G.S[i].GrowthMin = FMath::Min(G.S[i].GrowthMin + Min * (Res[i] ? 5 : 4) / 4, GeodeMaxGrowth);
		return Min;
	}

	bool GeodeAddNodule(FGeode& G, int32 Hue, const FString& SrcId)
	{
		if (Hue < 0 || Hue >= GeodeHues || SrcId.IsEmpty() || G.Src.Contains(SrcId)) return false;
		FGeodeSocket N;
		N.Hue = (int8)Hue;
		for (int32 i = 0; i < GeodeSockets; ++i)
			if (G.S[i].Hue < 0) { G.S[i] = N; G.Src.Add(SrcId); return true; }
		if (G.Queue.Num() >= GeodeQueueMax) return false;   // no room: the source stays unspent and can grant later
		G.Queue.Add(N);
		G.Src.Add(SrcId);
		return true;
	}

	bool GeodeHarvest(FGeode& G, int32 i, int32& OutFacets, bool& bNewHue)
	{
		OutFacets = 0; bNewHue = false;
		if (i < 0 || i >= GeodeSockets || G.S[i].Hue < 0 || GeodeStage(G.S[i].GrowthMin) < 3) return false;
		const int32 H = G.S[i].Hue;
		OutFacets = 12 + (GeodeResonant(G, i) ? 4 : 0);
		bNewHue = ((G.HuesHarvested >> H) & 1) == 0;
		G.HuesHarvested |= (uint8)(1 << H);
		G.BoonGlow = GeodeBoonGlow;
		G.S[i] = FGeodeSocket();
		if (G.Queue.Num()) { G.S[i] = G.Queue[0]; G.Queue.RemoveAt(0); }
		return true;
	}

	bool GeodeSwap(FGeode& G, int32 i)
	{
		if (i < 0 || i >= GeodeSockets || G.Queue.Num() == 0) return false;
		const FGeodeSocket Head = G.Queue[0];
		G.Queue.RemoveAt(0);
		if (G.S[i].Hue >= 0) G.Queue.Add(G.S[i]);
		G.S[i] = Head;
		return true;
	}

	bool GeodeHueOwned(const FGeode& G, int32 Hue)
	{
		return Hue >= 0 && Hue < GeodeHues && ((G.HuesHarvested >> Hue) & 1) != 0;
	}

	bool GeodeAnyCrown(const FGeode& G)
	{
		for (int32 i = 0; i < GeodeSockets; ++i)
			if (G.S[i].Hue >= 0 && GeodeStage(G.S[i].GrowthMin) == 3) return true;
		return false;
	}

	// ---- skins (spec E1/E2)
	const TArray<FSkinDef>& Skins()
	{
		static TArray<FSkinDef> T;
		if (T.Num()) return T;
		auto Add = [&](const TCHAR* Id, EUnit U, const TCHAR* Name, FLinearColor C, FLinearColor Ac, FLinearColor Tr, uint8 Extra, ESkinSrc Src, int32 Price, int32 Key)
		{
			FSkinDef S; S.Id = Id; S.Unit = U; S.Name = Name; S.Color = C; S.Accent = Ac; S.Trail = Tr; S.Extra = Extra;
			S.Src = Src; S.Price = Price; S.Key = Key;
			T.Add(S);
		};
		using L = FLinearColor;
		Add(TEXT("s.spit.obs"),   EUnit::Spitter,      TEXT("Obsidian Spitter"),   L(0.10f, 0.09f, 0.14f), L(0.55f, 0.30f, 0.95f), L(0.6f, 0.35f, 1.f),   1, ESkinSrc::Facets, 40, 0);
		Add(TEXT("s.spit.aur"),   EUnit::Spitter,      TEXT("Auric Spitter"),      L(0.95f, 0.70f, 0.18f), L(0.45f, 0.28f, 0.08f), L(1.f, 0.85f, 0.35f),  3, ESkinSrc::Feat,   0,  0);
		Add(TEXT("s.bud.dawn"),   EUnit::Glowbud,      TEXT("Dawnquartz Bud"),     L(1.00f, 0.55f, 0.62f), L(0.55f, 0.35f, 0.18f), L(1.f, 0.75f, 0.8f),   2, ESkinSrc::Geode,  0,  0);
		Add(TEXT("s.bud.moon"),   EUnit::Glowbud,      TEXT("Moonstone Bud"),      L(0.78f, 0.84f, 0.98f), L(0.22f, 0.30f, 0.45f), L(0.85f, 0.9f, 1.f),   1, ESkinSrc::Facets, 40, 0);
		Add(TEXT("s.bas.jade"),   EUnit::Basalt,       TEXT("Jadeback"),           L(0.12f, 0.42f, 0.28f), L(0.55f, 0.85f, 0.62f), L(0.4f, 0.9f, 0.6f),   2, ESkinSrc::Geode,  0,  4);
		Add(TEXT("s.bas.alm"),    EUnit::Basalt,       TEXT("Almanac Basalt"),     L(0.86f, 0.80f, 0.66f), L(0.98f, 0.82f, 0.35f), L(1.f, 0.9f, 0.55f),   3, ESkinSrc::Feat,   0,  4);
		Add(TEXT("s.spk.vio"),    EUnit::Spark,        TEXT("Violet Arc"),         L(0.48f, 0.22f, 1.00f), L(0.20f, 0.12f, 0.35f), L(0.6f, 0.4f, 1.f),    1, ESkinSrc::Geode,  0,  3);
		Add(TEXT("s.rime.opal"),  EUnit::Rime,         TEXT("Glacier Opal"),       L(0.70f, 0.98f, 0.92f), L(0.55f, 0.35f, 0.70f), L(0.75f, 1.f, 0.95f),  2, ESkinSrc::Geode,  0,  2);
		Add(TEXT("s.flr.garnet"), EUnit::Flare,        TEXT("Garnet Flare"),       L(0.62f, 0.04f, 0.14f), L(1.00f, 0.45f, 0.35f), L(0.9f, 0.2f, 0.3f),   1, ESkinSrc::Geode,  0,  1);
		Add(TEXT("s.fang.azur"),  EUnit::Hoarfang,     TEXT("Azurite Fang"),       L(0.12f, 0.30f, 0.85f), L(0.25f, 0.80f, 0.70f), L(0.3f, 0.5f, 1.f),    2, ESkinSrc::Geode,  0,  5);
		Add(TEXT("s.cap.nacre"),  EUnit::Mistcap,      TEXT("Nacre Cap"),          L(0.92f, 0.86f, 0.80f), L(0.60f, 0.75f, 0.85f), L(0.95f, 0.9f, 0.85f), 1, ESkinSrc::Facets, 50, 0);
		Add(TEXT("s.pod.smoke"),  EUnit::Cinderpod,    TEXT("Smokeglass Pod"),     L(0.30f, 0.27f, 0.30f), L(0.95f, 0.55f, 0.20f), L(0.6f, 0.5f, 0.45f),  2, ESkinSrc::Facets, 50, 0);
		Add(TEXT("s.slam.iron"),  EUnit::Slamstone,    TEXT("Ironvein"),           L(0.34f, 0.36f, 0.42f), L(0.95f, 0.42f, 0.12f), L(1.f, 0.5f, 0.2f),    3, ESkinSrc::Feat,   0,  1);
		Add(TEXT("s.gat.rose"),   EUnit::GatlingPrism, TEXT("Rosequartz Gatling"), L(0.98f, 0.50f, 0.66f), L(0.40f, 0.18f, 0.28f), L(1.f, 0.6f, 0.75f),   1, ESkinSrc::Facets, 80, 0);
		Add(TEXT("s.cit.onyx"),   EUnit::Citadel,      TEXT("Onyx Citadel"),       L(0.08f, 0.08f, 0.10f), L(0.95f, 0.75f, 0.25f), L(1.f, 0.8f, 0.3f),    3, ESkinSrc::Feat,   0,  2);
		Add(TEXT("s.storm.aur"),  EUnit::Prismstorm,   TEXT("Aurora Storm"),       L(0.35f, 1.00f, 0.55f), L(0.55f, 0.35f, 1.00f), L(0.45f, 1.f, 0.7f),   3, ESkinSrc::Facets, 120, 0);
		Add(TEXT("s.arch.star"),  EUnit::Lumenarch,    TEXT("Starfall Arch"),      L(0.62f, 0.72f, 1.00f), L(1.00f, 0.96f, 0.85f), L(0.8f, 0.85f, 1.f),   3, ESkinSrc::Feat,   0,  3);
		return T;
	}

	const FSkinDef* SkinById(const FString& Id)
	{
		if (Id.IsEmpty()) return nullptr;
		for (const FSkinDef& S : Skins()) if (S.Id == Id) return &S;
		return nullptr;
	}

	const TArray<EUnit>& SkinUnits()
	{
		static TArray<EUnit> U;
		if (U.Num() == 0) for (const FSkinDef& S : Skins()) U.AddUnique(S.Unit);
		return U;
	}

	void SkinsFor(EUnit U, TArray<const FSkinDef*>& Out)
	{
		Out.Reset();
		for (const FSkinDef& S : Skins()) if (S.Unit == U) Out.Add(&S);
	}

	// a feat is the rule of the Keepsake that carries its key, read with no run and no lifetime records
	static const FKeepDef* FeatKeep(int32 Key)
	{
		if (Key < 0) return nullptr;
		for (const FKeepDef& K : Keepsakes()) if (K.FeatKey == Key) return &K;
		return nullptr;
	}

	bool FeatMet(int32 Key, const FFeatInputs& In)
	{
		const FKeepDef* K = FeatKeep(Key);
		return K && K->Met(FRecords(), In, FKeepRun());
	}

	const TCHAR* FeatText(int32 Key)
	{
		const FKeepDef* K = FeatKeep(Key);
		return K ? *K->Text : TEXT("");
	}

	bool SkinOwned(const FSkinDef& S, const TArray<FString>& Bought, const FGeode& G, const FFeatInputs& In, bool bReveal)
	{
		if (bReveal) return true;
		switch (S.Src)
		{
		case ESkinSrc::Facets: return Bought.Contains(S.Id);
		case ESkinSrc::Feat: return FeatMet(S.Key, In);
		case ESkinSrc::Geode: return GeodeHueOwned(G, S.Key);
		default: return false;
		}
	}

	void PruneSkinSel(FMeta& M, const FFeatInputs& In)
	{
		for (auto It = M.SkinSel.CreateIterator(); It; ++It)
		{
			const FSkinDef* S = SkinById(It->Value);
			if (!S || S->Unit != It->Key || !SkinOwned(*S, M.SkinsOwned, M.Geode, In)) It.RemoveCurrent();
		}
	}

	// ---- batch C: the Daily streak
	static bool DayParts(int32 Day, int32& Y, int32& Mo, int32& D)
	{
		Y = Day / 10000; Mo = (Day / 100) % 100; D = Day % 100;
		return Y >= 1 && Y <= 9999 && Mo >= 1 && Mo <= 12 && D >= 1 && D <= FDateTime::DaysInMonth(Y, Mo);
	}

	int32 DailyPrevDay(int32 Day)
	{
		int32 Y, Mo, D;
		if (!DayParts(Day, Y, Mo, D) || (Y == 1 && Mo == 1 && D == 1)) return 0;
		const FDateTime P = FDateTime(Y, Mo, D) - FTimespan::FromDays(1);
		return P.GetYear() * 10000 + P.GetMonth() * 100 + P.GetDay();
	}

	int32 DailyStreakNow(const FMeta& M, int32 Today)
	{
		if (M.DailyLast <= 0) return 0;
		return (M.DailyLast == Today || M.DailyLast == DailyPrevDay(Today)) ? M.DailyStreak : 0;
	}

	int32 DailyWin(FMeta& M, int32 Today, bool& bOutMilestone)
	{
		bOutMilestone = false;
		int32 Y, Mo, D;
		if (!DayParts(Today, Y, Mo, D) || M.DailyLast >= Today) return 0;   // the same day, or a day older than the last win, pays nothing
		M.DailyStreak = (M.DailyLast > 0 && M.DailyLast == DailyPrevDay(Today)) ? M.DailyStreak + 1 : 1;
		M.DailyLast = Today;
		M.DailyPeak = FMath::Max(M.DailyPeak, M.DailyStreak);
		for (int32 Ms : DailyMilestones)
			if (M.DailyStreak == Ms && GeodeAddNodule(M.Geode, Today % GeodeHues, FString::Printf(TEXT("D%d"), Today))) bOutMilestone = true;
		return DailyBaseFacets + FMath::Min(M.DailyStreak, DailyStreakCap);
	}

	// ---- batch C: lifetime records
	FString SerializeRecords(const FRecords& R)
	{
		FString S = FString::Printf(TEXT("records=1\nruns=%d\n"), R.Runs);
		for (int32 i = 0; i < FRecords::Modes; ++i) if (R.Wins[i]) S += FString::Printf(TEXT("wins.%d=%d\n"), i, R.Wins[i]);
		if (R.DailyWins) S += FString::Printf(TEXT("dailywins=%d\n"), R.DailyWins);
		for (int32 i = 0; i < (int32)EEnemy::Count; ++i) if (R.Kills[i]) S += FString::Printf(TEXT("kills.%d=%d\n"), i, R.Kills[i]);
		for (int32 i = 0; i < 4; ++i) if (R.Fuse[i]) S += FString::Printf(TEXT("fuse.%d=%d\n"), i, R.Fuse[i]);
		if (R.Motes) S += FString::Printf(TEXT("motes=%d\n"), R.Motes);
		if (R.Glow) S += FString::Printf(TEXT("glow=%lld\n"), (long long)R.Glow);
		if (R.Pylons) S += FString::Printf(TEXT("pylons=%d\n"), R.Pylons);
		if (R.PlaySeconds) S += FString::Printf(TEXT("playsec=%d\n"), R.PlaySeconds);
		if (R.BestCombo) S += FString::Printf(TEXT("combo=%d\n"), R.BestCombo);
		return S;
	}

	bool ParseRecords(const FString& Text, FRecords& Out)
	{
		bool bAny = false;
		TArray<FString> Lines;
		Text.ParseIntoArrayLines(Lines);
		constexpr int64 Cap = 2000000000;
		for (const FString& Raw : Lines)
		{
			FString Key, Val;
			if (!Raw.TrimStartAndEnd().Split(TEXT("="), &Key, &Val)) continue;
			Key.TrimStartAndEndInline(); Val.TrimStartAndEndInline();
			int64 N = 0;
			if (!GeodeInt(Val, N)) continue;   // negative, fractional or junk: the default stays
			const int32 C = (int32)FMath::Min(N, Cap);
			// "<prefix><index>" keys, the index a plain int below Max
			auto Indexed = [&Key](const TCHAR* Prefix, int32 Max, int32& OutI)
			{
				const FString P(Prefix);
				if (!Key.StartsWith(P, ESearchCase::CaseSensitive)) return false;
				int64 I = 0;
				if (!GeodeInt(Key.Mid(P.Len()), I) || I >= Max) { OutI = -1; return true; }
				OutI = (int32)I;
				return true;
			};
			int32 Ix = -1;
			if (Key == TEXT("records")) continue;
			else if (Key == TEXT("runs")) Out.Runs = C;
			else if (Key == TEXT("dailywins")) Out.DailyWins = C;
			else if (Key == TEXT("motes")) Out.Motes = C;
			else if (Key == TEXT("glow")) Out.Glow = FMath::Min<int64>(N, 1000000000000000ll);
			else if (Key == TEXT("pylons")) Out.Pylons = C;
			else if (Key == TEXT("playsec")) Out.PlaySeconds = C;
			else if (Key == TEXT("combo")) Out.BestCombo = C;
			else if (Indexed(TEXT("wins."), FRecords::Modes, Ix)) { if (Ix < 0) continue; Out.Wins[Ix] = C; }
			else if (Indexed(TEXT("kills."), (int32)EEnemy::Count, Ix)) { if (Ix < 0) continue; Out.Kills[Ix] = C; }
			else if (Indexed(TEXT("fuse."), 4, Ix)) { if (Ix < 0) continue; Out.Fuse[Ix] = C; }
			else continue;
			bAny = true;
		}
		return bAny;
	}

	// ---- batch C: the Keepsakes ledger. FKeepRun.Mode follows EMode: 0 Standard, 1 BossRush, 2 Endless, 3 Puzzle,
	// 4 Survival (the Vigil), 5 Trial
	const TArray<FKeepDef>& Keepsakes()
	{
		static TArray<FKeepDef> T;
		if (T.Num()) return T;
		using FRule = TFunction<bool(const FRecords&, const FFeatInputs&, const FKeepRun&)>;
		auto Add = [&](const TCHAR* Id, const TCHAR* Name, const TCHAR* Text, int32 Reward, FRule Met, int32 FeatKey = -1)
		{
			FKeepDef K; K.Id = Id; K.Name = Name; K.Text = Text; K.Reward = Reward; K.FeatKey = FeatKey; K.Met = MoveTemp(Met);
			T.Add(MoveTemp(K));
		};
		using R_ = const FRecords&; using I_ = const FFeatInputs&; using K_ = const FKeepRun&;
		// lifetime totals
		Add(TEXT("k.first"),   TEXT("First Light"),     TEXT("win any run"),                5,  [](R_ R, I_, K_) { return R.TotalWins() >= 1; });
		Add(TEXT("k.runs"),    TEXT("Old Hand"),        TEXT("finish 50 runs"),             10, [](R_ R, I_, K_) { return R.Runs >= 50; });
		Add(TEXT("k.wins"),    TEXT("Steady Keeper"),   TEXT("win 25 runs"),                15, [](R_ R, I_, K_) { return R.TotalWins() >= 25; });
		Add(TEXT("k.kill1"),   TEXT("Murkbane"),        TEXT("clear 1,000 foes"),           10, [](R_ R, I_, K_) { return R.TotalKills() >= 1000; });
		Add(TEXT("k.kill2"),   TEXT("Tide Breaker"),    TEXT("clear 10,000 foes"),          25, [](R_ R, I_, K_) { return R.TotalKills() >= 10000; });
		Add(TEXT("k.kinds"),   TEXT("Many Shades"),     TEXT("clear 15 kinds of foe"),      15, [](R_ R, I_, K_) { return R.KillKinds() >= 15; });
		Add(TEXT("k.fuse"),    TEXT("Joiner"),          TEXT("fuse 50 times"),              10, [](R_ R, I_, K_) { return R.Fuse[1] + R.Fuse[2] + R.Fuse[3] >= 50; });
		Add(TEXT("k.apex"),    TEXT("Prismwright"),     TEXT("fuse 25 apex defenders"),     15, [](R_ R, I_, K_) { return R.Fuse[2] >= 25; });
		Add(TEXT("k.ult"),     TEXT("Crownsmith"),      TEXT("fuse 10 ultimates"),          20, [](R_ R, I_, K_) { return R.Fuse[3] >= 10; });
		Add(TEXT("k.motes"),   TEXT("Mote Gatherer"),   TEXT("collect 500 glow motes"),     10, [](R_ R, I_, K_) { return R.Motes >= 500; });
		Add(TEXT("k.time"),    TEXT("Long Watch"),      TEXT("play for 10 hours"),          20, [](R_ R, I_, K_) { return R.PlaySeconds >= 36000; });
		Add(TEXT("k.combo"),   TEXT("Chain Song"),      TEXT("reach a 30 combo"),           10, [](R_ R, I_, K_) { return R.BestCombo >= 30; });
		Add(TEXT("k.trials"),  TEXT("Trial Proven"),    TEXT("win 5 trial runs"),           15, [](R_ R, I_, K_) { return R.Wins[5] >= 5; });
		Add(TEXT("k.riddle"),  TEXT("Riddle Cutter"),   TEXT("solve 10 puzzle boards"),     15, [](R_ R, I_, K_) { return R.Wins[3] >= 10; });
		// the Daily
		Add(TEXT("k.dawn"),    TEXT("Dawn Caller"),     TEXT("win a Daily"),                5,  [](R_ R, I_, K_) { return R.DailyWins >= 1; });
		Add(TEXT("k.seven"),   TEXT("Sevenfold"),       TEXT("reach a 7-day Daily streak"), 15, [](R_, I_ In, K_) { return In.DailyPeak >= 7; });
		// the skin feats (each Feat skin's Key names one of these)
		Add(TEXT("k.recipes"), TEXT("Recipe Keeper"),   TEXT("discover 20 recipes"),        10, [](R_, I_ In, K_) { return In.Discovered >= 20; }, 0);
		Add(TEXT("k.watch"),   TEXT("Watchfire"),       TEXT("reach watch 20 in the Vigil"), 15, [](R_, I_ In, K_) { return In.VigilBest >= 20; }, 1);
		Add(TEXT("k.shatter"), TEXT("Shatterproof"),    TEXT("clear Crownfall on Shatterpoint"), 20, [](R_, I_ In, K_)
			{ return (In.LastLevelMarks & ((1u << (int32)EDifficulty::Veteran) | (1u << (int32)EDifficulty::Merciless))) != 0; }, 2);
		Add(TEXT("k.spectrum"),TEXT("Full Spectrum"),   TEXT("discover every ultimate recipe"), 25, [](R_, I_ In, K_) { return In.UltTotal > 0 && In.UltDiscovered >= In.UltTotal; }, 3);
		Add(TEXT("k.almanac"), TEXT("Almanac Keeper"),  TEXT("reach a 30-day Daily streak"), 30, [](R_, I_ In, K_) { return In.DailyPeak >= 30; }, 4);
		Add(TEXT("k.crests"),  TEXT("Crest Collector"), TEXT("earn 27 Facet crests"),       20, [](R_, I_ In, K_) { return In.CrestsEarned >= 27; });
		// recipe mastery: tier 1 (5 fusions) on every recipe of one Codex tab
		Add(TEXT("k.hand1"),   TEXT("Practiced Hand"),  TEXT("reach mastery on every Fusions recipe"), 15, [](R_, I_ In, K_) { return (In.MasteredTabs & 1) != 0; });
		Add(TEXT("k.hand2"),   TEXT("Apex Adept"),      TEXT("reach mastery on every Apex recipe"),    20, [](R_, I_ In, K_) { return (In.MasteredTabs & 2) != 0; });
		Add(TEXT("k.hand3"),   TEXT("Crown Fluent"),    TEXT("reach mastery on every Ultimate recipe"), 25, [](R_, I_ In, K_) { return (In.MasteredTabs & 4) != 0; });
		// a single run
		Add(TEXT("k.hearth"),  TEXT("Hearthwarden"),    TEXT("win a standard run with every pylon standing"), 10, [](R_, I_, K_ K)
			{ return K.bEnded && K.bWon && K.Mode == 0 && K.Pylons == 0; });
		Add(TEXT("k.vigil"),   TEXT("Unbroken Watch"),  TEXT("reach watch 10 in the Vigil"), 10, [](R_, I_, K_ K) { return K.bEnded && K.Mode == 4 && K.Watch >= 10; });
		Add(TEXT("k.lean"),    TEXT("Lean Kit"),        TEXT("win a campaign level with 4 or fewer cards"), 15, [](R_, I_, K_ K)
			{ return K.bEnded && K.bWon && !K.bBoon && K.Level >= 0 && K.C.CardsBrought > 0 && K.C.CardsBrought <= 4; });
		Add(TEXT("k.black"),   TEXT("Blackglass Nerve"), TEXT("win a campaign level on Blackglass"), 25, [](R_, I_, K_ K)
			{ return K.bEnded && K.bWon && !K.bBoon && K.Level >= 0 && K.Diff == (uint8)EDifficulty::Merciless; });
		Add(TEXT("k.kiln"),    TEXT("Kiln Rush"),       TEXT("fuse 8 times in one run"),    10, [](R_, I_, K_ K) { return K.bEnded && K.C.Fusions >= 8; });
		Add(TEXT("k.ranks"),   TEXT("Full Ranks"),      TEXT("field 30 defenders at once"), 10, [](R_, I_, K_ K) { return K.bEnded && K.C.PeakDefenders >= 30; });
		Add(TEXT("k.deep"),    TEXT("Beyond the Map"),  TEXT("reach wave 30 in Endless"),   20, [](R_, I_, K_ K) { return K.bEnded && K.Mode == 2 && K.Wave >= 30; });
		Add(TEXT("k.wide"),    TEXT("Wide Horizon"),    TEXT("win a Frontier run"),         15, [](R_, I_, K_ K) { return K.bEnded && K.bWon && K.bFrontier; });
		return T;
	}

	const FKeepDef* KeepsakeById(const FString& Id)
	{
		if (Id.IsEmpty()) return nullptr;
		for (const FKeepDef& K : Keepsakes()) if (K.Id == Id) return &K;
		return nullptr;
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
		case 2: return U.FireInterval > 0.f || U.SlamInterval > 0.f || U.GlowInterval > 0.f || U.PushInterval > 0.f;
		default: return false;
		}
	}
}
