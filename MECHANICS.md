# Prism Keep — mechanics sheet

A lane-defense game with a fusion mechanic. The person asked for "the same logic, everything else different". The **rules and numbers** below were read out of the person's own copy of the original game (Unity IL2CPP build: `GameAssembly.dll` + `global-metadata.dat`, not encrypted). The functions behind each rule were found by name in the metadata and read with the native lifter. Every **name, shape, colour, text and line of code** in Prism Keep is new. No decompiled code was copied: each rule is restated here in plain words.

How to read the "Source" column:
- **orig `0x…`**: read from that function in `GameAssembly.dll` (image base 0x180000000).
- **orig asset**: read from the game's own data assets (`PlantDataAsset` / `ZombieDataAsset`), which are loaded by `PlantDataManager.Init` 0x180722b30 and `ZombieDataManager.LoadData` 0x18072e4a0.
- **estimated**: not found in the code. The value is my own and is open to change.
- **own design**: a Prism Keep addition that has no counterpart in the original.

Units: 1 tile = 1 m = 100 Unreal units. Times are in seconds.

## Name map (original role → Prism Keep)
| Original role | Prism Keep |
|---|---|
| sun | glow |
| Peashooter (id 0) | Shard Spitter |
| SunFlower (1) | Glowbud |
| CherryBomb (2) | Flare Bloom |
| WallNut (3) | Basalt Block |
| PotatoMine (4) | Spark Trap |
| IceShroom (10) | Rime Prism |
| Chomper | Gulpvine |
| Squash | Slamstone |
| Jalapeno | Cinderpod |
| Fume-shroom | Mistcap |
| Cabbage-pult | Pebblepult |
| Flag / Newspaper / Screen-door / Football / Imp zombies | Flagbearer / Pagehusk / Doorguard / Charger / Imp |
| fused plants | see the Fusions table |
| zombies | the Murk (see the Enemies table) |
| lawn mower | ward pylon |

## Board
| Value | Number | Source |
|---|---|---|
| Lanes × columns | **6 × 9** | orig: `Board..ctor` 0x180486eb0 sets the row count (+0x150) to 5 at 0x18048737a, and `Board.SetUniqueLevel` 0x180481860 sets it to **6** at 0x180481de7, inside a switch on the level type (cases 9–18, jump at 0x180481d9c). Prism Keep uses the six-lane board, as the person asked. |
| Lane depth | **1.45** world units = 1.074 tiles (107.4 uu) | orig `Mouse.GetBoxYFromRow` 0x1807588e0: y = 2.3 (0x182a9d3e4) − row × **1.45** (0x182a9d5ac) when the row count is 6 (or the roof flag +0x268 is on), else row × 1.67 (0x182a9cc58). `Mouse.GetRowFromY` 0x180759250 reverses it: row = (3.7 (0x182a9d2ac) − y) / 1.45 or / 1.67, and above 3.7 is row 0. Columns stay 1.35 wide, so on six lanes a tile is 1.35 wide by 1.45 deep. In code: `PrismConst::RowStep6`, `Lane`, `LaneY`. |
| Enemy spawn x | 9.9 tiles | orig `BoardSpawner.SummonZombies` 0x18048de00: enemies are created at column 9.9 (float constant at 0x182a9cc78) |
| Enemies become targetable | x ≤ 9.3 | estimated. `FumeShroom.SearchZombie` 0x1805d82d0 also requires zombie.x < plant field 0x178 (a per-plant right-hand limit); where that field is set was not found. |
| Ward pylon x | −0.5, one per lane, fires once | position is own design |
| Ward pylon run | once set off, it runs down its lane at **3.70 tiles/s** and clears every enemy it reaches (a boss takes 5000 instead) | orig `Mower..ctor` 0x1804a72e0 stores speed = 5.0 (field 0x40); `Mower.StartMove` 0x1804a70b0 plays its sound at volume 0.5, sets started = true and sets the body's velocity to (speed, 0). `Mower.FixedUpdate` 0x1804a6b50 uses (speed, speed × 0.22) while x < 1.5 (0x182a9cf6c = 0.22) and (speed, 0) after; that small sideways drift lines the mower up with the lane art and is not copied. One tile is 1.35 world units (see Tile width), so 5.0 units/s = **5.0 / 1.35 = 3.70 tiles/s**. The 5000 boss damage is own design. |
| Defeat line | x < −1.0 with no pylon left in that lane | estimated |
| Tile width | 1 tile = **1.35** world units | orig `Lawnf.GetBoxXFromColumn` 0x180884480: x = column × 1.35 (0x182a9d1dc) − 4.8 (0x182a9d5b0); `Lawnf.GetColumnFromX` 0x1808847b0: column = (x + 5.6 (0x182a9d5b4)) / 1.35. Every world-unit speed and distance below is divided by 1.35 to get tiles. |

Controls: left-click a card (or press keys 1-9, 0 and - for the 11 cards), then left-click a tile to plant. Drop a card on an occupied tile to **fuse**. Glow motes fly to the counter on their own (G turns that off; then left-click a mote to collect it). To dig up a defender, press Q or click the shovel slot, then click it. Right-click or Esc cancels. P pauses. Tab opens the recipe book. R restarts and M returns to the menu.

## Resource: glow (sun)
| Value | Number | Source |
|---|---|---|
| Sky mote interval | **7.5 s** | orig `Board.SunUpdate` 0x180484dc0: a timer counts down by the frame time, and when it passes 0 a sun drops and the timer resets to 7.5 (0x40f00000) |
| Fast-sun option | timer runs 10× faster | orig `Board.SunUpdate`: when a board flag is on, an extra 9 × frame time is subtracted (9.0 at 0x182a9cc74). Not used in Prism Keep. |
| Sky mote column | random column 3..8 | orig `Board.SunUpdate`: `Random.Range(3, 9)`. I inferred that the range is a column index. |
| Sky mote value | **25** | orig: `Board.SunUpdate` 0x180484dc0 creates every sky sun through `CreateItem.SetCoin` 0x18044d130 with coin type 0 (r9d = 0 at all eight call sites, 0x180484ffa … 0x180485261). `CoinSun.SetCost` 0x18044bf00 gives type 0 the value **25** (other types: 1 → 50, 2 → 15, 13 → 5, 53 → 35, 54 → 20; a global option doubles them to 50/75/25/15/50/25). |
| Boss Rush mote interval | 6 s | own design |
| Starting glow | **500** (Boss Rush 600) | orig `Board..ctor` 0x180486eb0 writes 500 to the glow field (+0x110, the field `Board.SetSun` 0x180481250 sets) at 0x18048735c. `Board.SetUniqueLevel` 0x180481860 overrides it for special levels (150–7500); those levels are not in Prism Keep. Boss Rush 600 is own design. |
| Mote lifetime | **none**: motes never fade | orig `CoinSun.Update` 0x18044c520 only calls `CoinSun.PositionUpdate` 0x18044bd10, which has no timer; `CoinSun.Die` 0x18044b860 runs only once the mote reaches the counter. |
| Mote hop (from a glowbud) | side speed random ±**1.11** tiles/s, up **2.96** tiles/s, gravity **8.89** tiles/s², lands **0.37** tiles below its start | orig `CoinSun.Start` 0x18044c130: vx = `Random.Range(1.5, −1.5)` (0x182a9cb54, 0x182a9ce64), vy = 4.0; `CoinSun.PositionUpdate` 0x18044bd10: vy −= 12.0 (0x182a9cc7c) × dt, lands at start y − 0.5 (0x182a9cb3c). All ÷ 1.35. The original's 2D "below" is height in Prism Keep's 3D board. Sky motes keep their own straight 1.4 tiles/s fall (estimated). |
| Mote glide (collection) | as soon as it lands it glides to the glow counter: each frame pos = lerp(pos, counter, clamp01(dt × **5**)), collected within **0.74** tiles | orig `CoinSun.SetTarget` 0x18044bfc0 aims at the UI counter; `CoinSun.MoveToPosition` 0x18044b8c0: t = clamp01(dt × 5.0 (0x182a9cb70)), arrives within 1.0 unit (0x182a9cb48). Prism Keep aims at a point 4 tiles in front of the camera under the HUD counter. |
| Mote click radius | 44 px at 720p | own design |

## Base defenders (cards)
| Card (role) | Cost | Recharge | HP | Attack | Source |
|---|---|---|---|---|---|
| Glowbud (SunFlower) | 50 | 7.5 | 300 | +25 glow every **25 s × a random 0.95–1.05** (23.75–26.25 s), the first after 6 s | orig asset: cost, recharge, HP, 25 s interval. Timer: orig `Producer.ProducerUpdate` 0x1805cca50 sets each next wait to interval × `Random.Range(0.95, 1.05)` (floats 0x182a9ce48 / 0x182a9ce4c). The Twin Glowbud uses the same rule, since `TwinFlower` keeps that update. Amount: orig `Producer.ProduceSun` 0x1805cc960 drops its glow through `CreateItem.SetCoin` 0x18044d130 with coin type 0 (r9d = 0 at 0x1805cca04), the same coin as the sky drop, which `CoinSun.SetCost` 0x18044bf00 makes worth **25**. The 6 s first drop is estimated. |
| Shard Spitter (Peashooter) | 100 | 7.5 | 300 | 1 bolt, 20 dmg, every **1.5 s** | orig asset |
| Basalt Block (WallNut) | 50 | **30** | 4000 | none | orig asset |
| Spark Trap (PotatoMine) | 25 | **30** | 300 | arms after a **random 14–16 s**, then 1800 dmg on its tile and it is used up | orig asset: cost, recharge, damage. Arm time from orig `PotatoMine.Awake` 0x1804f0990: `Random.Range(14.0, 16.0)` (constants 0x182a9cc84 = 14.0, 0x182a9cc88 = 16.0) is stored as the arm timer, and `PotatoUpdate` 0x1804f1060 counts it down and rises when it reaches 0. |
| Rime Prism (IceShroom) | **75** | **50** | 300 | 1 s after planting it **freezes every enemy on the board** for **4 s** and hits each frozen one for **20 dmg**; bosses are not frozen but **chilled (slowed) for 15 s**; then it is used up | orig asset: cost, recharge, HP. Freeze length from orig `IceShroom.Explode` 0x180542610, which calls the board-wide freeze helper sub_180488c50 with 4.0 (constant 0x182a9cc68). sub_180488c50 freezes each enemy for that time and deals 20 damage (0x14). A list of special types (10, 20, 22–24, 44) gets a 15 s effect (0x182a9cb80) instead; that this is a chill and that it maps to my bosses is inferred. The 1 s fuse is estimated. |
| Flare Bloom (CherryBomb) | **150** | **50** | 300 | 1 s after planting it deals 1800 dmg in a 3×3 area and is used up | orig asset: cost, recharge, damage. The fuse is estimated. |

### Second set of base cards
| Card (role) | Cost | Recharge | HP | Attack | Source |
|---|---|---|---|---|---|
| Gulpvine (Chomper) | 150 | 7.5 | 300 | swallows the nearest non-boss enemy 0–**1.48** tiles ahead, then chews for 42 s and can't swallow again until done | orig asset: cost, recharge, HP. Reach: orig `Chomper..ctor` 0x180523420 sets ChompRange (field 0x278) = 2.0 units, read back by `Chomper.get_ChompRange` 0x180525060; `Chomper.ChomperSearchZombie` 0x180524830 searches a box ChompRange wide and 2.0 high (0x182a9cb68) for the closest enemy in the same lane. 2.0 / 1.35 = **1.48 tiles**. One upgrade in `Chomper.Start` 0x180524dd0 adds 2.0 more; Prism Keep has no upgrades. Chew time is estimated (animation-driven, see below). |
| Slamstone (Squash) | 50 | 30 | 300 | ready at once; when an enemy comes within **1.11** tiles it leaps onto it for 1800 dmg and is used up | orig asset: cost, recharge, damage. Trigger: orig `Squash.get_Range` 0x18057e7c0 returns a fixed 3.0 × 3.0 unit box (0x182a9cb6c = 3.0) around the plant, and `Squash.GetNearestZombie` 0x18057dd60 leaps on the enemy in it with the smallest \|dx\|. Half of 3.0 = 1.5 units = 1.5 / 1.35 = **1.11 tiles**. |
| Cinderpod (Jalapeno) | 125 | 50 | 300 | 1 s after planting it deals 1800 dmg to **every enemy in its lane** and is used up | orig asset: cost, recharge, damage. The fuse is estimated. |
| Mistcap (Fume-shroom) | 75 | 7.5 | 300 | mist cloud every 1.5 s, 20 dmg to every enemy up to **5.19** tiles ahead, **passing through shields** | orig asset: cost, recharge, HP, damage, interval. Reach: orig `FumeShroom..ctor` 0x1805d6120 sets field 0x280 = 7.0 units (0x40e00000), and `FumeShroom.SearchZombie` 0x1805d82d0 takes an enemy in the same lane with plant.x < zombie.x < plant.x + field 0x280. 7.0 / 1.35 = **5.19 tiles**. (A prefab could still override this default; none is read by the code.) |
| Pebblepult (Cabbage-pult) | 100 | 7.5 | 300 | lobs a stone every 3 s that lands on the first enemy (over shields), 40 dmg to that enemy only, no splash | orig asset: cost, recharge, damage, interval. No splash: orig `Bullet_cabbage.HitZombie` 0x180b01650 damages the enemy it hits (bullet damage, damage type 4), spawns a hit effect, picks a hit sound and removes the shell (0x180ae8b40); nothing else is hurt. The 0.45-tile reach around the landing point that counts as a hit is my own collision size. |

Bolts travel **4.44 tiles/s**: orig `Bullet.InitData` 0x180aea5a0 sets the straight speed (+0x12c) to 6.0 units/s, `Bullet.RightUpdate` 0x180aebc30 sets the velocity to (speed, 0) and `Bullet.FixedUpdate` 0x180ae95e0 adds velocity × dt each step; `CreateBullet.SetBullet` 0x18044ca50 is the factory that runs `set_MoveWay` 0x180aed2c0 and then InitData. 6.0 / 1.35 = 4.44. A bolt hits the first enemy it meets in its lane. Shooters fire only when an enemy is ahead of them in their lane and on screen.

## Fusions (drop card B onto placed defender A, in either order)
`MixData.FirstMix` 0x1804e31a0 registers 562 fusion pairs through `MixData.AddRecipe` 0x1804e3120, and `MixData.TryGetMix` 0x1804ecdd0 looks them up. `AddRecipe` stores each pair **unordered**, so every Prism Keep recipe works in either order. Fusing costs the dropped card's glow and starts that card's recharge. The result starts at full HP.

| A + B | Result (original id) | HP | Attack | Source |
|---|---|---|---|---|
| Spitter + Spitter | Twin Spitter (1030) | 300 | 2 bolts 0.15 s apart, 20 dmg, every 1.5 s | orig pair (0,0); orig asset |
| Twin Spitter + Spitter | **Fork Spitter** (1090) | 300 | 1 bolt ahead plus 2 bolts behind (only when an enemy is behind it), 20 dmg, every 1.5 s | orig pair (0,1030); orig asset. Each back bolt does the same damage as the front one: orig `SplitPea.Shoot2` 0x18061fa80 fires one bolt per call using the plant's damage field 0x108. How many calls a volley gets comes from the attack animation, so the count of 2 is estimated. |
| Fork Spitter + Spitter | Gatling Prism (1032) | 300 | 4 bolts 0.12 s apart, 20 dmg, every 1.5 s | orig pair (0,1090); orig asset |
| Spitter + Glowbud | Sunlance (1000) | 300 | 1 bolt 30 dmg every 1.5 s, plus 25 glow every 25 s **± a whole 0–2 s** | orig pair (0,1); orig asset. Amount: orig `PeaSunFlower.ProduceSun` 0x18051c620 drops coin type 0 through `CreateItem.SetCoin` 0x18044d130, so it is worth 25. Timer: orig `PeaSunFlower.PeaSunProduceUpdate` 0x18051c500 sets the next wait to interval + `Random.Range(-2, 3)`, an integer from −2 to +2. |
| Spitter + Basalt | Bastion (1004) | 4000 | 1 bolt 20 dmg every 1.5 s | orig pair (0,3); orig asset |
| Spitter + Rime | Hoarfang (1034) | 300 | 1 bolt 20 dmg, slows 50% for 10 s, fills the freeze meter (see Enemies), every 1.5 s | orig pair (0,10); orig asset; slow `Zombie.SetCold` 0x180710360 via `Zombie.ApplyDamage` 0x180702fb0; meter `Zombie.AddfreezeLevel` 0x180702a80 |
| Spitter + Spark | Volt Spitter (1007) | 300 | 1 bolt 30 dmg plus 30 splash in a 0.7-tile radius, every 1.5 s | orig pair (0,4); orig asset. The splash is my own version of the "mine" half. |
| Spitter + Flare | Ember Mortar (1001) | 300 | lobbed shell, 40 dmg in a 0.8-tile radius, every 1.5 s | orig pair (0,2); orig asset. The splash radius is estimated. |
| Basalt + Spark | Thornwall (1010) | 4000 | enemies biting it take 20 dmg/s | orig pair (3,4); HP from orig asset. The contact damage is estimated. |
| Basalt + Rime | Glacier Wall (1189) | 4000 | slows enemies biting it by 50% | orig pair (3,10); orig asset |
| Spark + Rime | Cryo Trap (1401) | 300 | arms after a **random 14–16 s**; when triggered, 1800 dmg and a **4 s freeze** in 3×3, then used up | orig pair (4,10); damage from orig asset. Arm time from orig `IceMine.Awake` 0x1804e0f40: `Random.Range(14.0, 16.0)` (0x182a9cc84 / 0x182a9cc88). When it goes off, `IceMine.OnTriggerStay2D` 0x1804e1170 calls `IceMine.Freeze` 0x1804e0f90, explodes, plays its sound at volume 0.5 and shakes the camera for 0.15 s. `IceMine.Freeze` starts the coroutine `<Freeze>d__9.MoveNext` 0x1804f4550, which finds every enemy within radius **2.0** (0x182a9cb68) of the trap and calls `Zombie.SetFreeze(4.0)` (0x182a9cc68) on each one. `Zombie.SetFreeze` 0x1807108d0 skips enemies that are already dead or shielded by a nearby guard within ±2 lanes and 4.0 units, and lengthens the freeze under some difficulty flags. The build uses 4 s and keeps its 3×3 area. |
| Spitter + Gulpvine | Fangspitter (PeaChomper) | 300 | 80 dmg bolt every 3 s; swallows enemies within 1.48 tiles, chew 20 s | orig pair; orig asset; reach from `PeaChomper..ctor` 0x18050f0e0, which jumps to `Chomper..ctor` 0x180523420 (ChompRange 2.0). Chew time is estimated. |
| Basalt + Gulpvine | Gulpstone (NutChomper) | 4000 | swallows like Gulpvine (1.48 tiles), chew 42 s | orig pair; orig asset; `NutChomper..ctor` 0x18050f0e0 → `Chomper..ctor`. Chew time is estimated. |
| Spitter + Cinderpod | Emberspitter (JalaPeashooter) | 300 | 1 fire bolt 30 dmg every 1.5 s | orig pair; orig asset |
| Basalt + Cinderpod | Magmawall (FireNut) | 4000 | enemies biting it take 40 dmg/s | orig pair; HP from orig asset. The contact damage is estimated. |
| Spitter + Mistcap | Mistspitter (PeaFume) | 300 | 20 dmg bolt plus 20 dmg mist over 4 tiles, every 1.5 s | orig pair; orig asset. Range is estimated: `PeaFume..ctor` 0x1804b2fd0 jumps to `Shooter..ctor` 0x1805bc340, which sets no range. |
| Spitter + Pebblepult | Boulderpult (PeaCabbage) | 300 | lobbed 40 dmg, no splash, every 1.5 s; after its first hit the shell bounces on once and hits the next enemy it lands on | orig pair; orig asset. Bounce from orig `Bullet_peaCabbage.HitZombie` 0x180422760: it damages the hit enemy, then, if it has not bounced yet (flag +0x168) and is falling (vertical speed +0x118 < 0), sets vertical speed = vertical speed / −3.0 (0x182a9cd58) and forward speed × 0.4 (0x182a9cb38) and marks itself bounced; otherwise the shell is removed. Under the same gravity the hop lasts 1/3 of the lob, rises 1/9 as high and goes 0.4/3 of the lob's distance (derived). It does not hit the enemy it bounced off again (inferred from a trigger hit). |
| Cinderpod + Pebblepult | Lavapult (FireCabbage) | 300 | lobbed 60 dmg to the enemy it hits, then the shell bursts into 9 small shells, one per tile on the 3 × 3 tiles around the hit (lanes ±1, columns ±1, inside the board, centre included), each 60 / 3 = 20 dmg to the enemy it lands on; every 3 s | orig pair; orig asset. Burst from orig `Bullet_cabbage_fire.HitZombie` 0x180b02080: full damage to the hit enemy; if the shell is not itself a small shell (+0xb0 = 0) it takes the enemy's column (sub_1807152e0) and loops lanes row−1..row+1 and columns col−1..col+1 within the board size (+0x150 lanes, +0x154 columns), creating a shell (sub_18044ca50) aimed at each tile centre (`Lawnf.GetBoxXFromColumn` 0x180884480, `GetBoxYFromRow` 0x1808844a0). Each small shell: damage × 0x55555556 (integer divide by 3), flight 0.8 (0x182a9cc3c, passed to sub_180aebf50; taken as seconds, inferred), drawn at half size (× 0.5, 0x182a9cb3c), launched 0.3 units up (0x182a9cb34), marked as a small shell (+0xb0 = 9) so it does not burst again. |
| Rime + Pebblepult | Frostpult (IceCabbage) | 300 | lobbed 40 dmg, splash 0.3, slows 50% for 10 s, every 3 s | orig pair; orig asset; slow from `Zombie.ApplyDamage` 0x180702fb0 ice case. Its shell class was not identified, so the 0.3-tile splash stays estimated. |
| Basalt + Slamstone | Slamwall (SquashNut) | 4000 | slams an enemy biting it for 160 dmg every 2 s | orig pair; orig asset. The 2 s interval is estimated. |
| Rime + Mistcap | Frostcap | 300 | 40 dmg mist over **5.19** tiles, slows 50% for 10 s, every 1.5 s | orig pair; orig asset; slow from `Zombie.ApplyDamage` 0x180702fb0 ice case; reach from `IceFumeShroom..ctor`, which is the same code as `FumeShroom..ctor` 0x1805d6120 (7.0 units). |
| Glowbud + Glowbud | Twin Glowbud | 300 | 25 glow ×2 every 20 s | **own design**: the original has no (1,1) pair. The 20 s interval is borrowed from the original TwinFlower (1033). |
| Bastion + Basalt | Citadel | 8000 | 2 bolts 20 dmg every 1.5 s | **own design**: the original has no (3,1004) pair. The 8000 HP is borrowed from TallIceNut (1039). |

Any other pair is refused ("no fusion") and nothing is spent.

## Enemies (the Murk)
HP, armor, bite, cost, pick weight and first level come from the original's zombie data asset (`ZombieDataManager.LoadData` 0x18072e4a0, `GetZombieData` 0x18072e2e0). The base defaults match `Zombie..ctor` 0x180714c50: HP = max HP = **270**, attack damage = **50**, level = 1, freeze cap = 100, damage-taken and fragile multipliers = 1.0, every speed multiplier = 1.0.

Walk speeds stay **estimated**, and the code shows why: `Zombie.MoveXUpdate` 0x18070da30 moves the enemy by the walk animation's own root motion, scaled by its speed value. The distance per second lives in the animation clips, not in any number in the code.

Health layout, from the getters: `get_CurrentAllHealth` 0x180715380 = HP (0xb0) + first armour (0xc0) + second armour (0xc8); `get_CurrentFirstHealth` 0x1807153a0 = HP + first armour. In Prism Keep, **Armor** is the first armour (helmets: cone, bucket, Charger's plate) and **Shield** is the second armour (the tome and the tower shield).

| Enemy (role) | HP | Armor | Speed | Bite | Wave cost | Pick weight | First wave |
|---|---|---|---|---|---|---|---|
| Murkling (NormalZombie) | 270 | 0 | 0.25 | 50 per bite (1 bite/s, so 50 dmg/s) | 50 | 4000 | 1 |
| Shellback (ConeZombie) | 270 | 370 | 0.25 | 50/s | 75 | 4000 | 2 |
| Skitter (PolevaulterZombie) | 720 | 0 | 0.55 | 50/s | 100 | 2000 | 2 |
| Ironhusk (BucketZombie) | 270 | 1100 | 0.22 | 50/s | 125 | 3000 | 4 |
| Flagbearer (FlagZombie) | 270 | 0 | 0.3 | 50/s | 75 | 1000 | 1 |
| Pagehusk (NewspaperZombie) | 270 | shield 200 (a tome) | 0.25, **0.55 after the tome breaks** | 50/s | 75 | 1000 | 2 |
| Doorguard (ScreenDoorZombie) | 270 | shield 1100 (a tower shield) | 0.22 | 50/s | 100 | 3500 | 4 |
| Charger (FootballZombie) | 270 | 1400 | 0.5 | 50/s | 175 | 2000 | 7 |
| Imp (Imp) | 270 | 0 | 0.4 | 50/s | 50 | 1000 | 10 |
| Brute (Gargantuar) | 3000 | 0 | 0.18 | smash 1800 every 2.5 s | 300 | 1500 | 10 |
| Murk Colossus | 24000 | 0 | 0.09 | crush 99999 every 3 s in 3 lanes; summons 2 Murklings every 14 s | — | — | final wave (**own design**) |

- Bite interval: estimated at 1 s. orig `Zombie.AttackPlant` 0x1807035d0 deals one bite of the attack damage (50) and plays a random chomp sound (`Random.Range(8, 10)`, volume 0.3), but it is called from an animation event, so the pace is set by the bite animation and there is no interval in the code. The 2.5 s smash interval is also estimated.
- Whole bites: orig `Zombie.AttackUpdate` 0x180703900 only checks whether the enemy touches a defender and switches the bite animation on or off (it stores the touched defender and sets the animator's attack flag). orig `Zombie.AttackEffect` 0x180703480 then takes the attack damage (field 0xd0) as a whole number and deals it in **one hit** per bite, playing a sound when the defender's HP reaches 0. Prism Keep now does the same: a biting enemy deals its full 50 in one hit every bite interval (the first bite half an interval after it reaches the defender), instead of draining HP smoothly. Slowed enemies bite at half pace.
- Walking: orig `NormalZombie.OnAnimatorMove` 0x1806aa790 calls `Zombie.OnAnimatorMove` 0x18070dd60, which applies the walk clip's root motion. orig `Zombie.UpdateSpeed` 0x180713e50 hands the speed product to the animator as its playback speed, so the speed multipliers scale the clip, and the tiles/s value itself is in the clip. This is why every walk speed stays estimated.
- Brute smash trigger: orig `Gargantuar.OnFixedUpdate` 0x18068f600 clears the animator's attack flag each tick, then sets it again when a defender in its own lane is touched (it skips defenders in states 10 and 12, and some low-lying ones). The smash damage lands from the smash animation, so its pace (2.5 s here) is estimated too.
- Brute imp throw: orig `Gargantuar.AnimThrow` 0x18068e860 (an animation event) creates the imp through `CreateZombie.SetZombie` 0x18045a5c0 (type 37) at the Brute's own spot in its lane, marks it as thrown (state 16), and hides the imp riding on the Brute's back. The imp also takes on the Brute's conditions: chilled (`Entity.HasBuff(0)`) → `Zombie.SetCold` for **15 s** (0x182a9cb80); poisoned → `SetPoison` 10 s; burning → `SetJalaed`. Prism Keep has only the chill, so **a slowed Brute throws an imp that starts slowed for 15 s**. In flight, orig `ImpZombie.PositionUpdate` 0x180696d30 only brings the imp down onto its lane at 4.5 units/s (0x182a9d064). Its forward distance comes from the throw animation's root motion, so the 3-tile landing distance stays estimated.
- Thornwall contact: orig `CactusNut.FixedUpdate` 0x180515360 looks for enemies of its own lane within a 1.5 radius (0x182a9cb54) of a point 0.5 up and right of itself, then switches on its attack animation. The damage is dealt from that animation, so the 20 dmg/s stays estimated. (`CactusNut.OnTriggerStay2D` 0x180515530 only pops balloon enemies.)
- Speed: orig `Zombie.UpdateSpeed` 0x180713e50 sets speed = base speed × freeze × cold × butter × kelp × garlic × unique × hole × paint multipliers (fields 0x10c–0x130, all 1.0 at start), and when the frozen status (5) is on the speed is 0 and `Zombie.MoveUpdate` 0x18070d780 zeroes the velocity. The speed is also fed to the animator, so a slowed enemy bites more slowly too. Prism Keep follows this: speed and bite rate are both multiplied by the slow factor, and frozen enemies stop.
- Armour rating: orig `Zombie.get_DamageMultiplier` 0x1807153b0 = 100 / (100 + max(0, (1 − penetration) × armour)) (constants 1.0 at 0x182a9cb48, 100 at 0x182a9cb94). The constructor leaves the armour rating at 0, so for every enemy here the multiplier is 1 and the rule changes nothing. Prism Keep has no armour rating.
- First wave: the original stores a "level" per zombie. I treat it as the first wave the enemy can appear in (inferred).
- **Shields** (tome, tower shield) absorb damage before armor and HP. Only straight bolts are stopped by them: mist (Mistcap, Mistspitter, Frostcap), lobbed shots, blasts and slams all go past shields. When the Pagehusk's tome breaks it enrages and walks at 0.55 (estimated).
- When a Brute falls below 50% HP and is still more than 2 tiles in, it throws the Imp on its back once, landing 3 tiles ahead of it. From orig `Gargantuar.BodyTakeDamage` 0x18068ec60: after subtracting the damage it checks `maxHP × 0.5 > HP` (constant 0x182a9cb3c = 0.5) and `x > 3.0` (0x182a9cb6c = 3.0, in the original's world units, not tiles), and that it isn't already throwing; then it starts the throw animation once. The same function also switches to a more damaged look when `HP < maxHP / 3`. The "2 tiles" (my mapping of 3.0 world units) and the 3-tile landing distance are estimated. The throw itself is orig `Gargantuar.AnimThrow` 0x18068e860: it creates an Imp at x = 9.9 (0x182a9cc78), moves it to the Brute's hand (0.3 higher on roof levels), copies two status timers (15.0 at 0x182a9cb80 and 10.0 at 0x182a9cb7c) and plays a throw sound. `ImpZombie.Thrown` 0x180697420 sets its animation speed to 1.5 (0x182a9cb54), fires the throw trigger and enters a flying state (16). In that state `ImpZombie.PositionUpdate` 0x180696d30 only lowers the Imp toward its lane at 4.5 units/s (0x182a9d064); the forward distance comes from the throw animation, not a number in the code, so the landing distance stays estimated.
- Gulpvine chew time: orig `Chomper.Swallow` and `ToChew` only fire animator triggers, so the chew length is set by the animation, not a number in the code. `Chomper.Start` 0x180524dd0 only adds +0.5 (0x182a9cb3c) or +2.0 (0x182a9cb68) to a stat when certain upgrades are on. The 42 s stays estimated.
- Mistcap reach: orig `FumeShroom.SearchZombie` 0x1805d82d0 picks an enemy in the same lane (`zombie.row == plant.row`) that is ahead of the plant and within `plant.x + range` (field 0x280). `FumeShroom..ctor` 0x1805d6120 sets that field to 7.0 units, so the reach is 7.0 / 1.35 = 5.19 tiles.
- The Flagbearer marks flag waves: one leads each flag wave.
- Armor absorbs damage before HP. Slowed enemies move and bite at ×0.5. Frozen enemies neither move nor bite.
- Slow (chill): orig `Zombie.SetCold` 0x180710360 sets the cold multiplier to **0.5** (0x182a9cb3c). It is 0.4 (0x182a9cb38) under a harder-difficulty flag and ×0.9 under one special status; Prism Keep uses the plain 0.5. It is skipped when a guard object (kind 0xde) stands within 2 lanes and 4.0 units.
- Slow length: orig `Zombie.ApplyDamage` 0x180702fb0 switches on the damage type. For ice damage (type 2, case at 0x180703173) it calls vtable slot 0x518 with **10.0** (0x182a9cb7c). The metadata method table puts `Zombie.SetCold/3` in slot 62 = vtable 0x518, so every ice hit chills for **10 s**. Hoarfang, Frostpult and Frostcap now slow for 10 s (was an estimated 8 s).
- Freeze meter: orig `Bullet_snowPea.HitZombie` 0x18042bcc0 calls `Zombie.AddfreezeLevel(10)` 0x180702a80 on every straight ice bolt hit. The rule (read from the bytes, since the lifter does not list this function):
  - meter (+0xe0) += 10;
  - if meter < threshold (+0xd8, set to **100** in `Zombie..ctor` 0x180714c50), stop;
  - if the enemy is already frozen, stop (the meter keeps its value);
  - otherwise, if the threshold is under 1000 (0x3e8) add 100 (0x64); empty the meter; call `SetFreeze` (vtable 0x4e8, slot 59) with **4.0** s (0x182a9cc68).
  - So the 10th Hoarfang hit freezes an enemy for 4 s, the next freeze needs 20 hits, then 30, up to 100 hits.
  - `Zombie.SetFreeze` 0x1807108d0 gives the big special types a 10 s chill instead of a freeze; Prism Keep applies that to bosses (inferred mapping).
  - Not used: with an upgrade the original also rolls 1 in 12 for an extra 2 s freeze, and hits on one zombie state deal ×4. Prism Keep has no upgrades, and that state is unclear.
- An enemy bites the defender in its lane whose centre is 0–0.65 tiles in front of it.
- A ward pylon runs down its lane at 3.70 tiles/s, kills every normal enemy it reaches and deals 5000 to a boss (see Board).

## Waves
Read from `Board.NewZombieUpdate` 0x18047a4a0, `BoardSpawner.SummonZombies` 0x18048de00 and `Board.get_CanStartNextWave` 0x180487690.

1. **Countdown.** A wave countdown goes down by the frame time. When it reaches 0, the wave number goes up by one and that wave is spawned. **orig**
2. **Flag waves.** Every 10th wave (wave mod 10 = 0) is a flag wave. It raises its own event, and the game counts it separately. **orig**
3. **Wave health.** When a wave is spawned, each enemy adds **HP + first armour + 0.2 × second armour** to the wave total (Board+0x16c). **orig** `BoardSpawner.SummonZombies` 0x18048de00 (0.2 at 0x182a9cb2c). The 0xc8 field is the second armour: `get_CurrentAllHealth` 0x180715380 adds it in. So a Doorguard's 1100 shield counts as 220 and a Pagehusk's 200 tome as 40. Prism Keep weights the remaining health on the field the same way.
4. **Early start.** The wave also gets a threshold of **wave health × a random value between 0.40 and 0.65** (0x182a9cb38, 0x182a9ce7c). **orig**
   - `NewZombieUpdate` keeps a "time since the wave arrived" timer (Board+0x17c, +frame time each frame).
   - Once the field is worn down to the threshold (Board+0x174 ≥ Board+0x170) and that timer is past **holdTimer = 4.2 s** (config+0x48), the countdown is cut to **min(countdown, holdTimer2 = 1.8 s)** (config+0x4c), and the timer resets. **orig**
   - So the next wave arrives about 1.8 s after the wave is worn down, but never sooner than 4.2 s + 1.8 s after the last wave came in.
   - Every 5th wave (wave mod 5 = 0, the 0x66666667 divide) also calls a side event (sub_1804852a0). Prism Keep does not use it.
5. **Before a flag wave** ((wave + 1) mod 10 = 0) the threshold is **0**, so the field must be fully cleared first. **orig**
   - The original has one mode that uses × 0.35 (0x182a9ce44) instead of the random range. Prism Keep does not use it.
   - Prism Keep counts all enemies still on the field and all queued spawns, not only the newest wave. This is a simplification.
6. **Spawn rows.** Each spawn entry has an enemy and a row. A negative row means a random row (`BoardSpawner.GetRandomRow` 0x18048d490). Prism Keep always uses a random row. **orig**
7. **Countdown length.** The board config defaults are set in `BoardConfig..ctor` 0x18098bf10. The lifter could not open it as a function, so I decoded its `mov [rcx+offset], value` stores by hand; the field names come from the metadata. **orig**
   - **firstWaveArrivedTimer = 15 s** (config+0x3c): the time before the first wave.
   - **waveInterval = 30 s** (config+0x38): the time between waves.
   - Prism Keep uses both.
   - `Board.StartNextWave` 0x180484a70 sets the countdown to −1 and runs `NewZombieUpdate` once, but only when `get_CanStartNextWave` allows it (see Waves 9).
   - Each level's `LevelData` (ctor 0x180743540) has its own `nextWaveInterval` and `firstWaveCountdown` fields that can replace these defaults. I could not see the per-level values, so the defaults are used.
   - Other defaults in the same constructor that Prism Keep does not use:
     - holdTimer3 = 5 s (config+0x50): a hold timer for a special mode (Board+0x2ac, flag Board+0x2b0).
     - minOriginalSpeed / maxOriginalSpeed = 1.0 / 1.4: zombie base-speed range. I did not find where it is read, so enemy speeds are left as they were.
     - redLineColumn = 5.
     - conveyInterval = 6 s.
     - gloveSpeed = 10.
     - tipTime = 6 s.
     - health / damage / speed / count multipliers = 1.0.
8. **Wave budget.** The real wave lists are prebuilt per level. Prism Keep builds them from a budget of 50 × (1 + floor(0.8 × wave)) cost points. Each pick uses the original pick weights among the enemies that are unlocked and affordable. Flag waves get ×2.5 budget and a warning 5 s ahead. **estimated (formula)**
9. **Calling the next wave early.** Read from `Board.NewZombieUpdate` 0x18047a4a0, `Board.get_CanStartNextWave` 0x180487690, `Board.StartNextWave` 0x180484a70, `Board.RequestNextWave` 0x18047c0b0, `Board.get_AutoNextWaveForced` 0x180487640, `Board.get_AutoNextWaveEnabled` 0x1804875f0 and `Board.ToggleAutoNextWave` 0x180485930. **orig**
   - **When it unlocks.** At the same moment as the early start in rule 4 (wave > 0, field worn down to its threshold, and 4.2 s since the wave arrived), `NewZombieUpdate` marks the wave as callable (Board+0x2b4 = current wave), unless a call is already pending.
   - **The rule.** `get_CanStartNextWave` allows a call only if all of these hold: the marked wave is the current wave; the game is not paused and its time scale is above 0; the current wave is above 0 and **below the last wave**; and the countdown is still above 0. It also checks several other board states (special modes and windows) that Prism Keep does not have.
   - **The call.** `StartNextWave` and `RequestNextWave` clear the mark (Board+0x2b4 = −1), set the request flag (Board+0x2b8) and set the countdown to −1, so the next wave spawns on the next update. The mark is also cleared when a new wave spawns.
   - **Second half calls itself.** `get_AutoNextWaveForced` is true once **wave / last wave > 0.5** (constant 0.5 at 0x182a9cb3c). Then `NewZombieUpdate` calls the next wave by itself as soon as it is callable, with no 1.8 s wait.
   - The original also has an "auto next wave" switch (`ToggleAutoNextWave`, flag Board+0x2b9). It only flips while the level is in its first half, and it does the same as the forced rule in the first half too. Prism Keep has no such switch.
   - **In Prism Keep:** Space follows these rules in Standard and Endless runs. The chip under the wave bar shows the Space key only while a call is allowed. In Standard runs past wave 10 of 20, the next wave comes as soon as the current one is worn down. Boss Rush has no waves in this sense, so there Space skips the 8 s break between rounds (own design).

## Modes
- **Standard Run**: 20 waves; flag waves are 10 and 20. Wave 20 also brings the Murk Colossus. You win when wave 20 has spawned and the field is clear. (`WaveManager.GetMaxWave` 0x1808e54d0 sets the wave count per level. 20 is my choice for this level.)
- **Boss Rush** (own design): starts with 600 glow and a mote every 6 s. There are 4 rounds, and each starts 8 s after the field is cleared:
  1. Brute + 4 Murklings
  2. 2 Brutes + 4 Shellbacks
  3. Colossus
  4. Colossus + 2 Brutes + 6 Skitters
- **Endless Murk** (own design, modelled on `WaveManager.InitSurvivalWave` 0x1808e5f30): waves never stop. Budget = 50 × (1 + wave), ×1.15 per wave after wave 20. Flag wave every 10, Colossus every 15.

You lose in any mode when an enemy crosses the defeat line in a lane that has no pylon left.

## Camera and screen
The camera is fixed and looks down at the board at about 56°, with a 60° field of view. The HUD is scaled to the window height, using 720p as the reference:
- top-left: glow counter
- along the top: card bar with 11 cards and a shovel
- top-right: mode and wave
- bottom-right: wave progress bar with flag marks
- centre: banner messages
- above damaged enemies: health bars

## Game speed (from the original)
- Speed gears: orig `GameSpeedMgr..cctor` 0x1807397c0 fills the gear list with **0.1, 0.2, 0.5, 0.75, 1.0, 1.5, 2.0, 3.0**. orig `GameSpeedMgr.Update` 0x1807395e0 takes the slider position as an index into this list and stores the gear as the game speed setting. orig `GameSpeedMgr.GetGearIndex` 0x1807391b0 returns the gear nearest a given speed. 1.0 is the normal gear.
- Slow motion: orig `InGameBtn.SpeedTrigger` 0x1807d3f90. If the time scale is exactly **0.2** (constant at 0x182a9cb2c), it goes back to the chosen gear. Otherwise it is set to 0.2.
- In Prism Keep: **F** moves up one gear (wrapping from 3.0 back to 0.1), **Shift+F** moves down, and **T** is the slow-motion toggle with the same rule. Game time per frame = frame time (at most **0.1 s**, the original's limit, see "Frame rate and options") × gear. That time is run in slices of at most 0.1 s, which is my own choice so fast gears stay stable. The self-test always runs at 1.0. The bottom-right chip shows the current gear.
- Remembered speed: orig `GameSpeedMgr.Start` 0x180739320 sets the slider to whole steps from 0 to (gear count − 1), reads the saved speed setting, and picks the gear nearest to it (smallest |saved − gear|). So the chosen speed carries over to the next session. Prism Keep does the same: every gear change is saved to `Saved/GameSpeed.txt`, and at start the nearest gear to the saved value is used. The self-test neither reads nor writes it.
- Starting gear when nothing is saved: Prism Keep uses **1.5** (the original's next gear up from 1.0) for a quicker pace. This is my own choice. Shift+F goes back to 1.0.

## Sound pitch and music layers (from the original)
- Pitch rule: orig `SoundManager.GetSoundPitch` 0x18076fc70. If the caller passes a pitch other than **1.0** (0x182a9cb48), that pitch is used unchanged. At 1.0 the pitch is a random value in a range picked by sound id (jump table at 0x18076fd88):
  - ids 0–2: 1.0–1.7
  - ids 3, 4, 16, 17: 1.0–1.8
  - ids 7, 10, 13–15: 1.0–1.5
  - ids 12, 57, 80: 1.0–1.4
  - ids 54–55: 0.9–1.1
  - ids 104–105: 0.8–1.2
  - ids 129–130: 1.0–1.3
  - every other sound: 1.0 (no change)
- Prism Keep uses the same rule in `UPrismSynthWave::Play`. The ranges are the original's. Which of my own synthesised sounds gets which range is my choice: Plant and Shovel 0.8–1.2; Shoot and Hit 1.0–1.3; Lob and Mist 1.0–1.5; Pop 1.0–1.4; Boom, Smash and Bite 0.9–1.1; everything else 1.0. Calls that pass their own pitch (smash, boss pop, horn) keep it, as in the original.
- Sound calls: orig `GameAPP.PlaySound` 0x18071fca0 / 0x18071fbe0 queue (sound, volume, pitch), and orig `SoundManager.PlaySound` 0x18076ff00 plays them.
- Music: orig `GameAPP.PlayMusic` 0x18071f6e0 stops the current music, drum and extra layers, then starts the new track at volume **1.0** from time 0. If orig `SoundManager.TryGetMusicDrum` 0x180770040 finds a drum layer for that track, it starts it at volume **0**, in sync from time 0, so it can be faded in later. Prism Keep does the same: the Surge layer shares the battle track's play position and starts silent. When the Surge fades in (big waves, bosses, Murk close) is my own design; I did not find the original's fade trigger.

## Effects (from the original)
- **Camera shake**: orig `ScreenShake..cctor` 0x18065f340 sets the strength to **0.1** world units (0x3dcccccd), and `ScreenShake.TriggerShake` 0x18065efb0 sets the time left to the value passed in (once `CheckShake` 0x18065ee10 allows it; it does not while paused). Each frame, `ScreenShake.Update` 0x18065f0c0 puts the camera at its rest point + a random point inside a sphere × 0.1, then takes away the frame time. The strength stays the same the whole time with no fade, and the camera snaps back when the time runs out. Every caller I checked (`PotatoMine.Explode` 0x1804f0a50, `Doom.SetDoom` 0x180462ff0, `Board.CreateExplode` sub_180487850, `IceMine.OnTriggerStay2D` 0x1804e1170 and two more board helpers) passes **0.15 s** (0x182a9cd10). Prism Keep: every shake lasts 0.15 s (a new one restarts the timer instead of adding strength) with a radius of **7.4 uu** (0.1 units ÷ 1.35 units per tile × 100 uu). The game-flow shakes (wave horn, loss, boss death) use the same 0.15 s; I did not check the original for those 67 callers one by one.
- **Hit flash**: orig `FlashEffect.Main` 0x1803f1120 sets a timer to **0.2 s**. `FlashEffect.OnFixedUpdate` 0x1803f1130 takes away the step time, and while the timer is above 0 the brightness is **1 + 15 × time left**, which starts at 4× and fades evenly to 1×. `SetBrightness` 0x1803f1220 passes it to the enemy's material. (A timer above 0.2 would use 10 − 30 × t, but `Main` never sets one that high.) Prism Keep: `APrismPiece::Flash` defaults to 0.2 s and multiplies the part colours by 1 + 15 × time left, every frame. Defender flashes keep their own shorter times with the same curve.
- **Explosions**: orig `Board.CreateExplode` sub_180487850. For normal blasts it spawns the effect, shakes for 0.15 s and plays the boom at volume **0.5**. Two special kinds (2, 5) skip the shake and play at volume **0.2** (0x182a9cb2c). It then sets up a `BombCherry` and calls `BombCherry.Explode` 0x180449320, whose default reach is **2.0** world units (0x182a9cb68) and whose upgraded hit is **1800** damage (0x708). `BombCherry.ZombieExplode` 0x18044af00 finds enemies inside that circle and hits one only if its lane is within the bomb's lane range (|enemy lane − bomb lane| ≤ range). Prism Keep's blasts use the same rule (inside the radius and within ±RowRadius lanes), and its 3×3 blasts already deal 1800. The blast light, flash and rings are my own look.
- **Board freeze**: see Rime Prism in the defender table (`IceShroom.Explode` 0x180542610 → sub_180488c50). It plays its sound at volume 0.5.

## Plant info panel (orig)
The original shows plant details in its almanac window. `AlmanacPlantWindow.UpdateText` 0x18078cdf0 builds the text. Prism Keep's card tip follows the same rules (`PrismHUD.cpp`, DrawCardTip).
1. The details come from `AlmanacDataLoader.GetPlantData` 0x1808fe880. Each record has five fields: name, introduce (description), info (stats), cost and seedType. **orig**
2. **Order:** the stats line comes first, tinted dark navy (#0E276C). Then a blank line, the description, another blank line, and the cost line. **orig**
3. **Partner list:** next, `SynergyManager.GetPlantSynergies` 0x1808ba680 is called. It returns that plant's list, or an empty list if the plant has none. **orig**
   - If the list is not empty, a red heading is added, followed by every entry with nothing left out. **orig**
   - If the list is empty, there is no heading. **orig**
   - In Prism Keep the partners are the fusion recipes the defender is part of. All of them are shown, where the old tip stopped at four.
4. **Size:** the panel is as tall as its text plus **30** (0x182a9cb88). It scrolls back to the top each time it opens (1.0, 0x182a9cb48). **orig**
   - Prism Keep splits the 30 into 15 above and 15 below, and has no scrolling.
5. In battle, `CardUI.OnMouseEnter` 0x18043e8b0 only reads a static and shows nothing. So the original has no hover tip on its cards. **orig**

## Frame rate and options (from the original)
The original has no graphics-quality setting. Its metadata has no QualitySettings or resolution-list methods of its own, and its options menu holds no quality level. What it does set at start-up and in the options menu:
1. **Frame cap 200.** orig `GameAPP.Awake` 0x1807194b0 calls `Application.set_targetFrameRate` (stub 0x18279b060) with **200** (0xc8). This happens once at start-up, whatever the options say. **orig**
   - Prism Keep sets `t.MaxFPS` to 200 in `ApplyGraphics`, the same at Ultra, Medium and Low. The log line "graphics … frame cap 200" shows it.
2. **Longest frame 0.1 s.** In the same function, `Time.set_maximumDeltaTime` (stub 0x1827e3a40) gets **0.1** (0x3dcccccd @0x182a9cb24). When a frame takes longer, the game only moves on 0.1 s, so a slow PC runs the game slower instead of letting enemies jump ahead. **orig**
   - Prism Keep caps the frame time at 0.1 s (`MaxFrameTime`) before anything uses it: game rules, effects, banners, portrait turns and the title-screen bob.
   - The test-switch timers still use real time.
3. **Saved speed at start.** Still in `GameAPP.Awake`, `Time.set_timeScale` (stub 0x1827e3a80) gets the float at offset +0x14 of the saved settings object. So the remembered speed is in force from the first frame, as in Prism Keep (see "Game speed"). **orig**
4. **Option toggles apply at once.** orig `OptionMenu.Start` 0x1807a7e30 sets 18 toggles (fields +0x40 to +0xc8) from bytes +0x2c–0x37 and +0x3b–0x40 of the settings object, through a toggle setter (sub_182a3adb0). orig `OptionMenu.Update` 0x1807a8270 copies each toggle's state back into those bytes every frame. There is no Apply or Cancel button. **orig**
   - Prism Keep's graphics picker works the same way: clicking a level (or pressing 1, 2 or 3) applies it straight away. There is no confirm step.
5. **Every option click saves.** orig `OptionBtn.OnMouseUpAsButton` 0x1807dc530 ends every case with `SaveInfo.SavePlayerData` 0x18076f130. **orig**
   - Prism Keep writes `Saved/Graphics.txt` on every pick.
6. **Option buttons by type** (field +0x60), from the same function:
   - **Type 0, window mode:** calls `Screen.SetResolution` (wrapper 0x1827b6000, icall `SetResolution_Injected`) with **1920 × 1080**, flipping the fullscreen flag at settings +0xb9. Fullscreen uses FullScreenMode 1 (borderless full-screen window) and windowed uses 3; the wrapper maps the flag as (flag xor 1) × 2 + 1. **orig**
   - **Types 1–3, risky actions** (unlock adventure, unlock all, reset all):
     - The first click arms the button for **2.0 s** (+0x64 = 1, +0x68 = 0x40000000) and shows its confirm label (child 0 set active).
     - orig `OptionBtn.Update` 0x1807dcfd0 counts that timer down by `Time.deltaTime` (stub 0x1827e3830).
     - A second click while armed does the action: `PassAllLevel` 0x1807dc8f0, `ResetAllLevel` 0x1807dcc40, or (type 1) marks levels 1–45 cleared. **orig**
   - **Type 4, view size:** orig `OptionBtn.AdjustCameraSize` 0x1807dc170 cycles the main camera's orthographic size **5 → 6 → 7 → 5** (5.0 @0x182a9cb70, 6.0 @0x182a9cd34, 7.0 @0x182a9ce5c). A size that is none of these goes back to 5. The new size is saved at settings +0x18, and the button's label changes to match. **orig**
   - Prism Keep has no window-mode, unlock/reset or view-size buttons. Its graphics picker follows the view-size rule in one way: if `Graphics.txt` holds a value that is not one of the three levels, the game falls back to a fixed choice (the level suggested for the card).

## Extras (own design)
None of these come from the original. They are extra options and feedback added on top of the rules:
- **Kill combo**: kills less than 1.5 s apart build a combo. From the third kill on, each kill pays +5 glow, and the combo count shows on screen.
- **Auto glow off switch** (G): in the original every mote flies to the counter by itself (see Resource: glow), so auto glow is on by default. Being able to turn it off with G and click motes yourself is my addition. The self-test leaves it off.
- **Sound and music** (N music, V effects): every sound and both music tracks are synthesised in code when the game starts (`PrismAudio.cpp`). No audio files are used.
- **Feedback**: floating "+glow" numbers, a red edge glow when the Murk is within about 2 tiles of the Keep, rising wisps when an enemy dies, and a glittering wake behind a running pylon.
- **How-to-play guide** (H or F1, or "How to play" on the title screen): five pages (the goal, glow and cards, fusion, ward pylons, keys), each with a real picture of the game taken from a staged run. The game is paused and the music turned down while it is open. Left/Right or a click turns the page; Esc, H or a click outside closes it.
- **Card tips**: pointing at a card shows its details. The original has no tip on its battle cards (`CardUI.OnMouseEnter` 0x18043e8b0 does nothing visible), so the tip itself is my addition. Its content and order follow the original's plant panel (see "Plant info panel" below). The numbers come from the same unit table as the game rules.
- **Atmosphere**: 42 fireflies drift and blink over the lawn, and four slow sunbeams sway across the screen. 24 blossom petals (34 on the title screen) tumble down on the breeze, each with a faint shadow on the grass. When you win, 80 petals fall, half of them gold. All of these are drawn on the HUD and do not affect play.
- **Call the next wave** (Space): the rule now comes from the original (see Waves 9). Only the Space key, the chip under the wave panel and the Boss Rush break skip are my own. There is no reward for calling early.
- **Graphics levels** (L, or "Graphics" on the title screen): Ultra, Medium and Low, the engine settings each one turns down, and the video-memory rule for the suggested level (built-in graphics or under 1.5 GB → Low, under 6 GB → Medium, else Ultra) are all my own design, because the original has no quality setting (see "Frame rate and options"). From the original come the 200 fps cap at every level, the 0.1 s longest frame, and the picks that apply and save at once.
- **Button look**: the accent tint now covers the whole rounded button. The original's option buttons have no hover code (`OptionBtn.Update` 0x1807dcfd0 only counts the confirm timer down), so the tint and glow are my own look.
- **High scores**: the original has no score table. Its `SaveInfo` survival functions (`SaveSurvivalData` 0x18076f760, `GetSurvivalData` 0x18076e320, `CaptureSurvivalDataForWrite` 0x18076dcb0, `WriteSurvivalJson` 0x18076fb10) save and resume a survival run as JSON, not scores. So the table and the points are my own design. The best 10 finished runs (won or lost) of any mode are kept in `Saved/HighScores.csv` next to the game. Points = 100 per wave reached (500 per Boss Rush round), + 10 per Murk defeated, + 25 per fusion, + 2000 for a win. An Endless run counts the last wave it survived. Ties keep the older run on top. The end screen shows the points and a "New high score" badge with the rank. The table opens from "High scores" on the title screen (or S), and the newest run is highlighted. The self-test never records a score.

## Open questions (recorded as unknowns)
Resolved in this pass: glow per sky drop (25, `CoinSun.SetCost`), the 0.2 × 0xc8 wave-health term (second armour), the mower (5.0 units/s run = 3.70 tiles/s), the tile width (1.35 units, `Lawnf.GetBoxXFromColumn`), bolt speed (6.0 units/s, `Bullet.InitData`), starting glow (500, `Board..ctor`), Gulpvine reach (2.0 units, `Chomper..ctor`), Slamstone trigger (3.0-unit box, `Squash.get_Range`), Mistcap reach (7.0 units, `FumeShroom..ctor`), Glowbud amount (coin type 0 = 25, `Producer.ProduceSun`), and the mote hop, glide and no-fade rules (`CoinSun`), why walk speeds and the bite pace are not in the code (root motion and animation events), the speed-multiplier rule and the armour-rating formula.

Still open:
- The per-level overrides in LevelData (nextWaveInterval, firstWaveCountdown). The defaults are known (see Waves 7).
- Where minOriginalSpeed / maxOriginalSpeed (1.0–1.4, config+0x30/+0x34) are applied.
  - A byte scan of all of `Zombie.Start` 0x180711bd0–0x1807121e0 found no float read at +0x30 or +0x34, so `Zombie.Start` is not the reader.
  - Its calls go to InitArmor 0x18070c4c0, FindJaw 0x18070a350, UpdateCenterPosition 0x1807129d0 and DamageCalculator.InitCalculator 0x180954890.
  - A scan of the whole program for a +0x30/+0x34 float pair found 44 sites, and none is in zombie or board code.
  - The reader is still unknown. It may use registers r8–r15, which this scan does not match.
- The real walk distance per second (only in the animation clips). The world-unit-to-tile scale is now known (1.35).
- Resolved: Cryo Trap freezes for 4 s (`<Freeze>d__9.MoveNext` 0x1804f4550 → `Zombie.SetFreeze(4.0)` 0x1807108d0), Rime Prism's 4 s + 20 dmg (bosses chilled 15 s), Spark Trap's and Cryo Trap's 14–16 s arm time, and the camera shake and hit flash rules (see Effects).
- Gulpvine chew time (set by the animation, not code) and Mistspitter's range (`PeaFume` sets none in its constructor).
- Resolved: slow strength 0.5 and slow length 10 s (`Zombie.SetCold`, `Zombie.ApplyDamage`), and the ice freeze meter (`Zombie.AddfreezeLevel`, start 100 from `Zombie..ctor`).
