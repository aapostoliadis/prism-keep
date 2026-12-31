Prism Keep is an original work. All rights are reserved by the author (see [LICENSE](LICENSE)); it is published publicly for viewing and reference only, and is not licensed for use, copying, redistribution, or resale.

# Prism Keep

[![License: All Rights Reserved](https://img.shields.io/badge/license-All%20Rights%20Reserved-red.svg)](LICENSE)

Grow light, place crystal defenders on six lanes, and fuse them into stronger forms before the Murk reaches your Keep.

**In this build:** 30 campaign levels, 19 cards, 101 fusion recipes, 12 three-way fusions, 46 Murk foes, 9 bosses, 17 skins.

![Prism Keep — fusing defenders across the six lanes as the Murk advances](Docs/screenshot.png)

## Where the install files are

Paths below are relative to the project folder (wherever you put this build).

- **The install file:** `Installer\Prism Keep Setup.exe` (about 440 MB). It is one file holding the whole game, so it's the only one you need. Double-click it to install the game (see "Installing it" below).
- **The other install files** in that same `Installer` folder are `Install Prism Keep.bat`, which installs straight from the build folder without the setup file, and the two plain-text scripts the installer runs, `Install.ps1` and `Uninstall.ps1`. `Installer\Setup` holds the installer's own source code.
- **The game itself, ready to play without installing:** `Build\Windows\Game.exe`.
- **After installing**, the game is in `%LOCALAPPDATA%\Programs\Prism Keep`, with shortcuts in the Start menu and on the desktop.
- **Your saved progress** is in `%LOCALAPPDATA%\PrismKeep`, so reinstalling the game keeps it.

To get there, open File Explorer and go to the `Installer` folder inside the project folder. The game's title screen also shows the install file's full path, and pressing I there opens its folder with the file selected.

## How to play

- Click a card at the top (or press 1-9, 0, -, =, Backspace, [, ], \, ;, ' and ,), then click a tile to place that defender. Each card costs glow and needs time to recharge.
- Drop a card onto a defender that is already placed to **fuse** them. Dropping a card on the same defender fuses it too when a recipe exists; hold Shift while dropping to rank it up instead. For some recipes the order matters. Pick up an apex with the Move tool (E) and drop it on a matching apex to make an ultimate, for a glow fee. Press Tab for the Fusion Codex: Fusions, Apex and Ultimate tabs, browsed with the arrow keys.
- Campaign wins earn **Facets**. Spend them in the Facet Shop (K) on ranks of the Prism Lens, Quartz Rind and Quickglass. Each rank gives one charge per run; press Z, X or U (or click the button on the left) and then a defender to apply it.
- Glowbuds make glow. Glow also falls from the sky. Golden motes never fade: once they land they fly to your glow counter by themselves.
- Each lane has one ward pylon. If the Murk gets close, it fires once and runs down the lane, clearing everything it reaches. If anything gets past the pylon, the run is lost.
- Remove a defender with the Remove card (or Q). Right-click cancels. P pauses, R restarts, M returns to the menu.
- Runs start at 1.5x speed. F speeds the game up one step (0.1x, 0.2x, 0.5x, 0.75x, 1x, 1.5x, 2x, 3x, then back to 0.1x), and Shift+F slows it down one step, so one Shift+F gives normal 1x speed. The game remembers your speed for next time (`Saved/GameSpeed.txt`). Space calls the next wave early, but only once the current wave is worn down and not on the last wave; the chip under the wave bar shows the Space key when you can. In the second half of a Standard run the next wave comes on its own as soon as the current one is worn down. T turns slow motion (0.2x) on and off. G turns auto glow off (and on again); with it off you click motes to collect them. N turns the music on or off, and V does the same for sound effects. The chips at the bottom right show which options are on.
- New to the game? On a fresh profile press Enter on the title screen for a guided First Light: it walks you through a Glowbud, a mote, a Shard Spitter, your first fusion and the ward pylon, holding the waves until each step is done. K skips it, and the last page of How to play replays it.
- Press H (or F1, or "How to play" on the title screen) for a guide with real pictures of the game: a run under way, glow and recharging cards, a fusion, a ward pylon firing, and the key strip. Left/Right turns the pages, and Esc or H closes it. The game waits while the guide is open.
- Point at a card to see its recharge time and HP, what it does, its cost, and every defender it fuses with.
- With nothing in hand, rest the pointer on a placed defender (or hold Alt) to inspect it: rank, HP, items, freeze or calcify time, the tray cards that fuse with it, and its damage and kills this run. The first time you meet a new kind of Murk, a side card introduces it (Tab opens its bestiary page), and the next-wave chip previews the foes coming, with a gold ring on any you have not met.
- Fusions pay off more the higher they go: an apex adds a second ring and chord, an ultimate sweeps its lane with light and briefly slows time. The first time you make a recipe, a small card beside it shows what you got and how its damage, fire rate and HP changed (click it to close).
- The options panel (L) has a **Comfort** tab (click it or press Tab): text size 100/115/130 %, screen shake on/low/off, flashes on/soft/off, and colour-safe cues (blue and orange instead of green and red, tick and cross marks, quarter marks on foe health bars). The choices are saved.
- Each campaign level has three **Facet crests**: optional goals shown in the level picker and tracked under the wave bar. Each pays Facets the first time you meet it. A lost level gets a short debrief with a counter card to bring, and after two losses you can retry with +100 glow (no new Mark).
- Kills less than 1.5 s apart make a combo. From the third kill on, each kill gives +5 glow.
- Every finished run scores points: 100 per wave reached (500 per Boss Rush round), 10 per Murk defeated, 25 per fusion, and 2000 for a win. Press S (or "High scores" on the title screen) to see the ten best runs. The table is saved in `Build/Windows/Game/Saved/HighScores.csv`.

## Graphics quality

Press L (or "Graphics" on the title screen) to pick how good the game looks. Click a level, or press 1, 2 or 3:
- **Ultra** (1) is the full look described under "Look" below. It is meant for graphics cards with 8 GB or more of video memory.
- **Medium** (2) is for cards with about 4 GB. It draws at 75 % resolution and scales the picture up. It turns ray tracing off and uses Lumen's lighter software mode with fewer shadow samples, plus cheaper reflections, fog, depth of field, bloom and texture filtering. It also caps the menu's soft point lights at 6 and refreshes the card portraits one at a time.
- **Low** (3) is for cards with under 1 GB of video memory, or graphics built into the processor. It draws at 60 % resolution and uses lighter anti-aliasing. Bounce light, reflections, fog, ambient occlusion, contact shadows and grass shadows are off. Shadows are plain two-cascade shadows. There are at most 3 point lights, and the card portraits refresh 10 times a second.

The game remembers the choice in `Game\Saved\Graphics.txt`. On the very first start it looks at the graphics card and picks a level by itself: Low for built-in graphics or under 1.5 GB, Medium under 6 GB, otherwise Ultra. The picker names this PC's card and its memory, and marks the suggested level. Game rules, speed and scores are the same at every level. Every level caps the game at 200 frames a second. One frame never moves the game on by more than 0.1 s, so on a weak PC the game slows down instead of skipping ahead. These two limits come from the original.

## Credits and purchases

Prism Keep has no credit balance, shop or purchases. Glow is the only thing you spend, and it is earned during a run. If you mean the credits for the tool that made this game, you upgrade those in your own account's plan or billing settings, not in the game.

## Sound and music

Every sound is made by a small synthesiser in the game's own code (`Source/Game/PrismAudio.cpp`), and no audio files are used. Sounds have a little random pitch so repeats don't sound the same.

There are two original music loops:
- "Dawn over the Keep", a slow bell and pad theme for the menu.
- "Murk Tide", a driving E-minor battle theme. Extra drums and a lead come in during big waves, boss fights, or when the Murk gets close.

The music fades between tracks, goes quiet while the game is paused or the recipe book is open, and stops for the win and loss stingers.

## Modes

- **Standard Run**: 20 waves. Waves 10 and 20 are big ones, and the last wave brings the Murk Colossus.
- **Boss Rush**: four rounds of giants. You start with lots of glow.
- **Endless Murk**: waves keep getting bigger. The game remembers your best wave while it stays open.
- **Campaign** (W): 30 levels. The first 15 are in five worlds: Sunmeadow, Duskhollow (night: no glow from the sky), Tidewater (rows 2 and 3 need a raft, +25 glow), Greyveil (fog hides the right four columns) and Slatecrown (no straight shooters on bare slate). Before each level you pick a set number of cards. You start with two cards and win a new one for each level you clear the first time. Progress is saved in `Saved/Campaign.txt`, Facets and shop ranks in `Saved/Meta.txt`. Levels 16 to 18 add Shardstream belt levels, which deal free cards instead of giving glow, and boss fights. Levels 19 to 30 are on the map's second page (the tabs under the tiles switch pages): Emberwaste, where vents flare on a timer and scorch whatever stands on them (the tile glows and counts down first), and Driftspan, where broken causeway columns hold no defender but foes walk straight across.
- **Modes hub** (J): four tabs.
  - **The Vigil** (Y) is endless five-wave watches. Between watches comes a Respite, where you can swap up to two cards and mend a pylon for 150 glow (K).
  - **Trials** are 12 set challenges that pay Facets on the first clear.
  - **Curios** are six mini-games: Kilnwork, Shiftlight, Wispwalk, Mirrorglass, Weavechain and Pylon Relay.
  - **Riddles** are the puzzle boards, grouped by world in the picker.
- **Geode** (G on the title screen): six crystal sockets that grow while you are away and after won runs. In the panel, 1-6 pick a socket, H harvests a Crown for Facets, X swaps the picked socket with the next waiting nodule, and Esc or G closes it.
- **Wardrobe** (A on the title screen): cosmetic skins for your defenders. W/S or Up/Down picks a defender, 1-3 equip a skin or buy it with Facets (press twice to buy), and Esc or A closes it. Skins never change a defender's stats.
- **Difficulty** (D on the title screen): Glimmer, Steadfast, Shatterpoint and Blackglass. Each clear earns that tier's Mark on the campaign map.
- **Fusion Codex** pages: , and . turn the page, and / cycles the recipes, the Murk bestiary and the Keepsakes ledger (33 lifetime goals that pay Facets once, with your lifetime records below them).
- **Daily** (C on the title screen): each day brings the same board, six-card hand and guest foe for everyone. Its first win of the day pays Facets, more for a longer streak, and 3, 7, 14 and 30-day streaks grow a Geode nodule.
- **Bosses** (Wintermaw, Tidewrack, Gloamcrown and the Umbral Prism) change the board as they lose health. They freeze defenders, flood or seal tiles, reverse lanes, lock cards or darken the field. Hit a boss hard during its wind-up to interrupt the cast.
- **World bosses** guard three campaign levels: **Hollowsun** on Hearth Gate eclipses rows (no sky glow, and Glowbuds there rest), **Lanternwyrm** on Moonless March strides into the busiest lane and seals the column it crosses, and **Greyshroud** on Blind Bastion pulls the fog bank nearer. All three also appear in Boss Rush and Vigil. **Scoriarch** on Furnace Crown locks cards and eclipses rows, and **Spanbreaker** on The Last Span seals tiles in its lane, reverses a row and floods one.

## Running it

The game folder is `Build\Windows` inside the project folder.

Double-click `Game.exe` in that folder to play. The title screen shows the folder's full path at the bottom, and pressing O there opens the folder (I opens the install file's folder). Your saved speed, graphics level and high scores are in `Game\Saved` inside that folder. If you move the folder, the title screen shows its new place.

## Installing it

The install file is `Prism Keep Setup.exe` in the `Installer` folder of the project. It is one file that holds the whole game, so it is the only file needed to install it. Double-click it. It:
- unpacks and copies the game to `%LOCALAPPDATA%\Programs\Prism Keep` (about 1 GB, no administrator rights needed);
- adds a "Prism Keep" shortcut to the Start menu and the desktop;
- lists the game under Settings > Apps > Installed apps.

Your high scores and saved speed come along on the first install, and running the installer again updates the game without losing them. To remove it, use Settings > Apps > Installed apps, or `Uninstall Prism Keep.bat` in the install folder. The build folder you installed from is left as it is. `Install Prism Keep.bat` next to it does the same job straight from the build folder without the setup file. The steps are plain text (`Install.ps1`, `Uninstall.ps1`), so you can read what they do. Windows may show a "Windows protected your PC" notice the first time, because the setup file is not signed. Click "More info", then "Run anyway".

Test switches:
- `Game.exe --screenshot shots/now.png` waits about 120 frames, saves a picture of the window, then closes.
- `Game.exe --self-test result.json` plays a short scripted game. It starts a run from the menu, moves the cursor, places, fuses, fights and collects. It also checks that a Lavasling shell bursts over the 3 × 3 tiles and a Bouldersling shell bounces on to the next enemy. It writes a pass/fail report, then closes.
- `Game.exe --screenshot shots/help.png --help-page 3` opens the how-to-play guide on that page (1-5) first, so the picture shows it.
- `Game.exe --help-shots=<folder>` sets up four moments of a run (a busy board, placing with cards recharging, a fusion, a pylon firing), saves each as a full 1280 × 720 picture `raw1.png`-`raw4.png`, then closes. Pass an absolute folder (a relative one is taken from the folder the game starts in). The run uses a fixed profile held in memory, with every campaign card earned and every recipe fused, so the pictures are the same on any PC. It neither reads nor writes the real save.
- `Game.exe --screenshot shots/tip.png --card-tip 2` starts a run with that card's tip (1-11) open, so the picture shows it.
- `Game.exe --screenshot shots/scores.png --high-scores` opens the high-score table on the title screen first, so the picture shows it.
- `Game.exe --graphics low` (or `medium`, `ultra`) runs at that graphics level for this start only, without changing the saved choice. Test runs (`--screenshot`, `--self-test`) never read or change the saved choice; they use the level suggested for the card.
- `Game.exe --screenshot shots/gfx.png --graphics-menu` opens the graphics picker on the title screen first, so the picture shows it.

## Building from source

### Prerequisites

- **Unreal Engine 5.5** (installed via the Epic Games Launcher; on this PC it is at `C:\Program Files\Epic Games\UE_5.5`). UnrealBuildTool and the .NET SDK it needs come bundled with the engine.
- **Visual Studio 2022** with the **Desktop development with C++** and **Game development with C++** workloads, and the Windows 10/11 SDK.
- **Windows 10 or 11, x64**, and a **DX12 GPU that supports Shader Model 6**.
- **Python 3** on `PATH` (only for regenerating art, icon, help pictures and the installer — not for a plain build).

The commands below are written to run from the repository root (the folder that holds `Game.uproject`). If your engine lives elsewhere, change the `UE_5.5` path to match.

### Commit hook

The repository ships a pre-commit hook that refuses staged lines carrying borrowed game terms or leftover addresses. Turn it on once per clone:

```
git config core.hooksPath Tools/hooks
```

The in-game self-test runs the same check (`provenance_clean`) on the loaded data and the docs. A line that must spell a term (a denylist, a save migration) carries the marker `provenance:allow`.

### Build the editor target

Generate the IDE project files (optional, for editing in Visual Studio):

```powershell
& "C:\Program Files\Epic Games\UE_5.5\Engine\Build\BatchFiles\Build.bat" -projectfiles -project="$PWD\Game.uproject" -game -engine
```

Compile the editor target (`GameEditor`, Win64, Development):

```powershell
& "C:\Program Files\Epic Games\UE_5.5\Engine\Build\BatchFiles\Build.bat" GameEditor Win64 Development -Project="$PWD\Game.uproject" -waitmutex
```

Then run it either by opening `Game.uproject` in the Unreal Editor, or from the command line:

```powershell
& "C:\Program Files\Epic Games\UE_5.5\Engine\Binaries\Win64\UnrealEditor.exe" "$PWD\Game.uproject"
```

### Package a standalone build

Cook and stage a Development build into `Build/` (this is what `Game.exe` under `Build/Windows` is produced from):

```powershell
& "C:\Program Files\Epic Games\UE_5.5\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="$PWD\Game.uproject" -platform=Win64 -clientconfig=Development -cook -build -stage -pak -archive -archivedirectory="$PWD\Build"
```

### Make the installer (optional)

After packaging, build the one-file setup executable:

```powershell
python Tools/make_setup.py
```

This compiles `Installer/Setup/Setup.cs` with the C# compiler that ships with Windows, then appends the packaged game and the install scripts (`Install.ps1`, `Uninstall.ps1`) as a zip archive, producing `Installer/Prism Keep Setup.exe`.

### How the project is put together

The whole level is built in code (`Source/Game/PrismDirector.cpp`, `PrismArt.cpp`) — there is no level asset. The only art assets are the three surface materials in `Content/Prism/`; `Tools/make_materials.py` regenerates them through the editor's Python commandlet. The program icon (a faceted prism gem on a night-blue tile with a gold rim) is `Resources/PrismKeep.ico`, drawn by `Tools/make_icon.py`, and `Source/Game.Target.cs` builds it into `Game.exe` instead of the engine's default icon, so the Start menu and desktop shortcuts show the gem too. The how-to-play pictures in `Content/HelpShots/` are frames of the game itself: `python Tools/make_help_shots.py --capture` runs the packaged game with `--help-shots` and crops the frames to each guide page (without `--capture` it reuses the frames already in `Saved/HelpShotsRaw`); package again afterwards so the pictures go into `Build/`.

## Look

This section describes the Ultra level; Medium and Low turn parts of it down (see "Graphics quality"). The game uses Lumen lighting with hardware ray tracing, virtual shadow maps and TSR. The scene has a physical sky, a sun and a rim light, a real-time sky light, and volumetric height fog. A filmic grade adds bloom, light vignetting, chromatic fringe and grain. Units use subsurface, clear-coat or glowing materials with surface noise and a Fresnel rim. The meadow is thousands of instanced grass tufts. Rounded meshes are tessellated finely (64 segments), and a soft tilt-shift depth of field keeps the board sharp while the far edges fall away. Shadows use more ray samples, Lumen gathers more finely, and bloom, tonemapping and texture filtering run at their highest settings. Each card in the top bar shows a live 3D portrait of its defender. Fireflies drift and blink over the meadow, crystal petals tumble down with soft shadows (a gold shower when you win), and soft sunbeams slowly sway across the menu and the board.

The interface is drawn from smooth, anti-aliased shapes: rounded glass panels with soft shadows, gloss and gradient rims, sharp vector-font text with shadows and glows, a faceted prism emblem on the title screen, and glowing menu buttons. The cards have cost coins, hotkey badges, cooldown curtains and a pulsing outline when selected. There is a ribbon banner for events, a wave bar with the Murk's head and waving flags, keycap hints along the bottom, tooltip hints on tiles, and stat chips on the end screen. Feedback during play includes:
- floating "+25" and "Combo x4" numbers
- a red glow at the screen edges when the Murk nears the Keep
- camera shake on blasts, smashes, pylons and bosses
- violet wisps rising from defeated enemies
- a burst of sparks and a ring when defenders fuse
- a glittering wake behind a running pylon
- real flashes of light that light up the meadow and units around blasts, fusions, collected glow and defeated Murk, and a running pylon that lights its lane as it goes
- pillars of light when defenders fuse, a pylon fires or a boss falls
- a soft full-screen flash of colour on big blasts, fusions, boss kills, big waves, wins and losses

The panels are framed in gilded filigree, with corner brackets, gems that twinkle in turn and a crest at the top. A light sheen crosses each glass panel every few seconds, and two sparks circle the selected card. On the title screen, gold dust rises behind the name, three gems orbit the emblem, a glint runs across the title, and the menu sits on a gilded backing.

A DX12 GPU that supports Shader Model 6 is needed.

All the rules and numbers are listed in `MECHANICS.md`.
