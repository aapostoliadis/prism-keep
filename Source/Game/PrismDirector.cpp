#include "PrismDirector.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/LightComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SWindow.h"
#include "Engine/World.h"
#include "Components/ModelComponent.h"
#include "Engine/Level.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "DynamicRHI.h"
#include "RHIGlobals.h"
#include "RHIStats.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/PlatformFileManager.h"
#include "Templates/Function.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"   // MoveFileExW: the one-step replace SafeWrite needs
#endif

using namespace PrismConst;

// ---- safe saves -------------------------------------------------------------
// Every save file goes through SafeWrite: the new text is written and flushed to <file>.tmp, the current
// file is copied to <file>.bak, then the .tmp replaces the file in one step (no moment without a file).
// A load that cannot read a file tries a leftover .tmp (a save whose replace never finished), then its .bak.
// If Meta.txt or Campaign.txt still cannot be read, saving stops for the whole session so a broken file is
// never overwritten with defaults (the title screen says so in one line). A broken HighScores.csv or
// Discovered.csv only starts fresh: its first save keeps the broken copy as <file>.corrupt.
namespace PrismSave
{
	static FString DirOverride;        // the save self-test points every save file at a temp folder
	static FString OldDirOverride;     // ... and the pre-move folder too, to test the one-time copy
	static bool bBlocked = false;      // set once per session: a progress file could not be read, or is from a newer build
	static FString Notice;             // the one-line HUD notice that says why
	static TSet<FString> BadMain;      // files whose main copy failed to load: their good .bak is kept on the next write
	static TSet<FString> Quarantine;   // unreadable side files (scores, Codex): renamed to <file>.corrupt before their first write
	constexpr int32 MetaVersion = 2;   // the "version=" Meta.txt carries (PrismData::SerializeMeta writes it); 2 adds the end line
	constexpr const TCHAR* MetaEnd = TEXT("end=1");   // the last line SaveMeta writes: a file cut short has no end line

	// saves live in %LOCALAPPDATA%\PrismKeep, so an install folder can be read-only and an uninstall keeps progress
	static FString Dir()
	{
		if (!DirOverride.IsEmpty()) return DirOverride;
		return FPaths::Combine(FPlatformProcess::UserSettingsDir(), TEXT("PrismKeep"));
	}
	static FString Path(const TCHAR* Name) { return FPaths::Combine(Dir(), Name); }

	static const TCHAR* const Files[] = { TEXT("Meta.txt"), TEXT("Campaign.txt"), TEXT("HighScores.csv"), TEXT("Discovered.csv"),
		TEXT("Difficulty.txt"), TEXT("Mutator.txt"), TEXT("GameSpeed.txt"), TEXT("Graphics.txt"), TEXT("FrontierScores.csv"), TEXT("Records.txt") };

	static int32 ReadKey(const FString& Text, const TCHAR* Name, int32 Absent);

	// first launch from an install: copy (never move or delete) the saves from its old <project>\Saved folder.
	// Each old folder is handled once (Migrated.txt lists them) and only fills files the new folder lacks;
	// an old Meta.txt with more progress than the one in use is never copied over it, only named in the notice
	static void MigrateOld()
	{
		IFileManager& FM = IFileManager::Get();
		const FString Old = FPaths::ConvertRelativePathToFull(OldDirOverride.IsEmpty() ? FPaths::ProjectSavedDir() : OldDirOverride);
		const FString Marker = Path(TEXT("Migrated.txt"));
		FString Done;
		TArray<FString> DoneLines;
		if (FFileHelper::LoadFileToString(Done, *Marker)) Done.ParseIntoArrayLines(DoneLines);
		for (const FString& L : DoneLines) if (FPaths::IsSamePath(L.TrimStartAndEnd(), Old)) return;
		int32 Copied = 0, Found = 0;
		for (const TCHAR* F : Files)
		{
			const FString Src = FPaths::Combine(Old, F);
			if (!FM.FileExists(*Src)) continue;
			++Found;
			FM.MakeDirectory(*Dir(), true);
			if (!FM.FileExists(*Path(F))) { if (FM.Copy(*Path(F), *Src, false) == COPY_OK) ++Copied; continue; }
			if (FCString::Strcmp(F, TEXT("Meta.txt")) != 0) continue;
			FString OldT, NewT;
			FFileHelper::LoadFileToString(OldT, *Src); FFileHelper::LoadFileToString(NewT, *Path(F));
			if (ReadKey(OldT, TEXT("campaign"), 0) > ReadKey(NewT, TEXT("campaign"), 0) || ReadKey(OldT, TEXT("facets"), 0) > ReadKey(NewT, TEXT("facets"), 0))
			{
				UE_LOG(LogTemp, Warning, TEXT("Prism Keep: %s holds an older save with more progress; it was not copied over %s"), *Src, *Path(F));
				if (Notice.IsEmpty()) Notice = FString::Printf(TEXT("An older save with more progress is in %s - it was not copied over this one"), *Old);
			}
		}
		if (Found) FFileHelper::SaveStringToFile(Old + LINE_TERMINATOR, *Marker, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &FM, FILEWRITE_Append);
		if (Copied) UE_LOG(LogTemp, Display, TEXT("Prism Keep: copied %d save file(s) from %s to %s"), Copied, *Old, *Dir());
	}

	// replace Dest with Src in one step: never a moment with neither file, and no retry loop
	static bool Replace(const FString& Dest, const FString& Src)
	{
#if PLATFORM_WINDOWS
		FString D = FPaths::ConvertRelativePathToFull(Dest), S = FPaths::ConvertRelativePathToFull(Src);
		FPaths::MakePlatformFilename(D); FPaths::MakePlatformFilename(S);
		return ::MoveFileExW(*S, *D, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
		return IFileManager::Get().Move(*Dest, *Src, true, true, false, true);   // rename(2) replaces atomically
#endif
	}

	static bool Write(const FString& Text, const FString& File)
	{
		if (bBlocked) return false;
		IFileManager& FM = IFileManager::Get();
		IPlatformFile& PF = FPlatformFileManager::Get().GetPlatformFile();
		FM.MakeDirectory(*FPaths::GetPath(File), true);
		const FString Tmp = File + TEXT(".tmp"), Bak = File + TEXT(".bak");
		{
			FTCHARToUTF8 Utf8(*Text);
			TUniquePtr<IFileHandle> H(PF.OpenWrite(*Tmp));
			const bool bOk = H && H->Write((const uint8*)Utf8.Get(), Utf8.Length()) && H->Flush(true);
			H.Reset();
			if (!bOk) { PF.DeleteFile(*Tmp); UE_LOG(LogTemp, Warning, TEXT("Prism Keep: could not write %s"), *Tmp); return false; }
		}
		// an unreadable side file is kept as <file>.corrupt (never overwritten) before the fresh one is saved
		if (Quarantine.Contains(File) && FM.FileExists(*File) && !Replace(File + TEXT(".corrupt"), File))
		{
			PF.DeleteFile(*Tmp); UE_LOG(LogTemp, Warning, TEXT("Prism Keep: could not set aside %s"), *File); return false;
		}
		Quarantine.Remove(File);
		// keep the previous file as the .bak, unless it failed to load (then the .bak is the good copy)
		if (FM.FileExists(*File) && !BadMain.Contains(File)) FM.Copy(*Bak, *File, true, true);
		if (!Replace(File, Tmp)) { PF.DeleteFile(*Tmp); UE_LOG(LogTemp, Warning, TEXT("Prism Keep: could not replace %s"), *File); return false; }
		BadMain.Remove(File);
		return true;
	}

	// read a save file: the main copy if Valid accepts it, else a leftover .tmp (written and flushed, but its
	// replace never finished), else its .bak. A missing file with no .tmp is a fresh start (a deleted save is not
	// brought back from its .bak). False when nothing usable is found. For a progress file (bProgress) whose copy
	// exists but fails: Meta.txt / Campaign.txt block saving for the session, any other is set aside on its next write
	static bool Load(const FString& File, FString& Out, TFunctionRef<bool(const FString&)> Valid, bool bProgress)
	{
		IFileManager& FM = IFileManager::Get();
		const FString Tmp = File + TEXT(".tmp"), Bak = File + TEXT(".bak");
		const bool bMain = FM.FileExists(*File), bHasTmp = FM.FileExists(*Tmp);
		if (bMain && FFileHelper::LoadFileToString(Out, *File) && Valid(Out)) return true;
		if (bMain) BadMain.Add(File);
		if (bHasTmp && FFileHelper::LoadFileToString(Out, *Tmp) && Valid(Out))
		{
			UE_LOG(LogTemp, Warning, TEXT("Prism Keep: %s was not finished saving, loaded its .tmp"), *File);
			return true;
		}
		if ((bMain || bHasTmp) && FM.FileExists(*Bak) && FFileHelper::LoadFileToString(Out, *Bak) && Valid(Out))
		{
			UE_LOG(LogTemp, Warning, TEXT("Prism Keep: %s could not be read, loaded its backup"), *File);
			return true;
		}
		Out.Reset();
		// no main copy and only a broken .tmp (a first save cut short): nothing was ever saved whole, so it is a fresh start;
		// the next save writes over that .tmp
		if (!bMain && bHasTmp) UE_LOG(LogTemp, Warning, TEXT("Prism Keep: %s.tmp was cut short and there is no saved copy; starting fresh"), *File);
		if (!bMain || !bProgress) return false;
		const FString Name = FPaths::GetCleanFilename(File);
		if (Name != TEXT("Meta.txt") && Name != TEXT("Campaign.txt"))
		{
			Quarantine.Add(File);
			if (Notice.IsEmpty()) Notice = FString::Printf(TEXT("%s could not be read (nor its backup) - started fresh, the old one is kept as %s.corrupt"), *Name, *Name);
			UE_LOG(LogTemp, Error, TEXT("Prism Keep: %s and its backup could not be read; starting fresh (kept as .corrupt on the next save)"), *File);
		}
		else if (!bBlocked)
		{
			bBlocked = true;
			Notice = FString::Printf(TEXT("%s could not be read (nor its backup) - progress is not saved this session"), *Name);
			UE_LOG(LogTemp, Error, TEXT("Prism Keep: %s and its backup could not be read; saving is off for this session"), *File);
		}
		return false;
	}

	static bool NonEmpty(const FString& T) { return !T.TrimStartAndEnd().IsEmpty(); }

	// a whole-number "<Name>=<n>" line of Meta.txt ("version", "campaign"): Absent when missing, -1 when not a number
	// Batch G: a version 2+ Meta.txt must end with its end line, so a file cut short in the middle (a full disk, a
	// crash mid-write) is not taken as valid and does not replace the good .bak. Version 1 files have no end line and
	// still load; a file from a newer build is left to the version check in LoadMeta
	static bool MetaComplete(const FString& Text)
	{
		const int32 Ver = ReadKey(Text, TEXT("version"), 0);
		if (Ver < 2 || Ver > MetaVersion) return true;
		FString T = Text; T.TrimEndInline();
		return T.EndsWith(FString(TEXT("\n")) + MetaEnd);
	}
	static int32 ReadKey(const FString& Text, const TCHAR* Name, int32 Absent)
	{
		TArray<FString> Lines;
		Text.ParseIntoArrayLines(Lines);
		for (const FString& Raw : Lines)
		{
			FString Key, Val;
			if (!Raw.TrimStartAndEnd().Split(TEXT("="), &Key, &Val) || Key.TrimStartAndEnd() != Name) continue;
			Val.TrimStartAndEndInline();
			return (!Val.IsEmpty() && Val.IsNumeric() && !Val.Contains(TEXT("-")) && !Val.Contains(TEXT("."))) ? FCString::Atoi(*Val) : -1;
		}
		return Absent;
	}
}

bool APrismDirector::SavesBlocked() { return PrismSave::bBlocked; }
const FString& APrismDirector::SaveNotice() { return PrismSave::Notice; }

namespace
{
	const FLinearColor MoteColor(1.0f, 0.86f, 0.3f);
	const FLinearColor BoltColor(0.35f, 0.95f, 1.0f);
	const FLinearColor FrostColor(0.75f, 0.92f, 1.0f);

	// own design (MECHANICS.md, "Extras")
	constexpr float ComboWindow = 1.5f;      // seconds between kills to keep a combo going
	constexpr int32 ComboBonus = 5;          // glow per kill from the third kill of a combo

	// a drifter floats over ground defenders until a tether (bGroundsFliers) nets it down; once grounded
	// it behaves like a walker, so every "is this still airborne?" test routes through here, not the raw flag.
	inline bool IsFlying(const FEnemy& E) { return PrismData::Enemy(E.Type).bFlies && !E.bGrounded; }

	FString ResolvePath(const FString& In)
	{
		FString P = In;
		if (FPaths::IsRelative(P)) P = FPaths::Combine(FPaths::LaunchDir(), P);
		return FPaths::ConvertRelativePathToFull(P);
	}

	// Finds "--name value", "-name value" or "--name=value" on the command line.
	FString ArgValue(const TCHAR* Name)
	{
		TArray<FString> Tok;
		const TCHAR* Str = FCommandLine::Get();
		FString T;
		while (FParse::Token(Str, T, false)) Tok.Add(T);
		const FString Long = FString(TEXT("--")) + Name;
		const FString Short = FString(TEXT("-")) + Name;
		const FString LongEq = Long + TEXT("=");
		const FString ShortEq = Short + TEXT("=");
		for (int32 i = 0; i < Tok.Num(); ++i)
		{
			const FString& A = Tok[i];
			if (A.Equals(Long, ESearchCase::IgnoreCase) || A.Equals(Short, ESearchCase::IgnoreCase))
			{
				if (Tok.IsValidIndex(i + 1)) return Tok[i + 1].TrimQuotes();
			}
			if (A.StartsWith(LongEq, ESearchCase::IgnoreCase)) return A.Mid(LongEq.Len()).TrimQuotes();
			if (A.StartsWith(ShortEq, ESearchCase::IgnoreCase)) return A.Mid(ShortEq.Len()).TrimQuotes();
		}
		return FString();
	}

	// True when "-name", "--name" or "--name=value" is a whole token on the command line, so a flag
	// never fires on a longer one it prefixes ("--codex" on "--codex-all", "--daily" on "--daily-date").
	bool HasFlag(const TCHAR* Name)
	{
		const TCHAR* Str = FCommandLine::Get();
		FString T;
		while (FParse::Token(Str, T, false))
		{
			if (!T.StartsWith(TEXT("-"))) continue;
			int32 i = 0;
			while (i < T.Len() && T[i] == TEXT('-')) ++i;
			FString Key = T.Mid(i);
			int32 Eq = INDEX_NONE;
			if (Key.FindChar(TEXT('='), Eq)) Key.LeftInline(Eq);
			if (Key.Equals(Name, ESearchCase::IgnoreCase)) return true;
		}
		return false;
	}

	// "low" / "medium" / "ultra" (or 0 / 1 / 2) -> graphics level, -1 if it is neither
	int32 ParseGfx(const FString& In)
	{
		const FString V = In.TrimStartAndEnd().ToLower();
		if (V == TEXT("low") || V == TEXT("0")) return 0;
		if (V == TEXT("medium") || V == TEXT("1")) return 1;
		if (V == TEXT("ultra") || V == TEXT("high") || V == TEXT("2")) return 2;
		return -1;
	}

	// own design: what Medium and Low turn down. nullptr keeps the Ultra value, which is whatever the
	// game started with (DefaultEngine.ini), so Ultra is exactly the full look.
	struct FGfxVar { const TCHAR* Name; const TCHAR* Medium; const TCHAR* Low; };
	const FGfxVar GfxVars[] =
	{
		{ TEXT("r.ScreenPercentage"),                              TEXT("75"),  TEXT("60") },   // render scale, upscaled to the window
		{ TEXT("r.AntiAliasingMethod"),                            nullptr,     TEXT("2") },    // TSR -> lighter TAA
		{ TEXT("r.TSR.History.ScreenPercentage"),                  TEXT("100"), TEXT("100") },
		{ TEXT("r.RayTracing.Enable"),                             TEXT("0"),   TEXT("0") },    // no ray-tracing scene to keep in memory
		{ TEXT("r.Lumen.HardwareRayTracing"),                      TEXT("0"),   TEXT("0") },    // software Lumen
		{ TEXT("r.Lumen.DiffuseIndirect.Allow"),                   nullptr,     TEXT("0") },    // no bounce light on Low
		{ TEXT("r.Lumen.Reflections.Allow"),                       nullptr,     TEXT("0") },
		{ TEXT("r.Lumen.ScreenProbeGather.DownsampleFactor"),      TEXT("16"),  TEXT("16") },
		{ TEXT("r.Shadow.Virtual.Enable"),                         nullptr,     TEXT("0") },    // plain cascaded shadows on Low
		{ TEXT("r.Shadow.Virtual.SMRT.RayCountDirectional"),       TEXT("4"),   TEXT("4") },
		{ TEXT("r.Shadow.Virtual.SMRT.SamplesPerRayDirectional"),  TEXT("4"),   TEXT("4") },
		{ TEXT("r.Shadow.Virtual.SMRT.RayCountLocal"),             TEXT("4"),   TEXT("4") },
		{ TEXT("r.Shadow.Virtual.ResolutionLodBiasDirectional"),   TEXT("0"),   TEXT("0") },
		{ TEXT("r.Shadow.MaxCSMResolution"),                       nullptr,     TEXT("1024") },
		{ TEXT("r.Shadow.CSM.MaxCascades"),                        nullptr,     TEXT("2") },
		{ TEXT("r.ContactShadows"),                                nullptr,     TEXT("0") },
		{ TEXT("r.SSR.Quality"),                                   TEXT("2"),   TEXT("0") },
		{ TEXT("r.VolumetricFog"),                                 nullptr,     TEXT("0") },
		{ TEXT("r.VolumetricFog.GridPixelSize"),                   TEXT("8"),   TEXT("16") },
		{ TEXT("r.VolumetricFog.GridSizeZ"),                       TEXT("64"),  TEXT("32") },
		{ TEXT("r.DepthOfFieldQuality"),                           TEXT("2"),   TEXT("0") },
		{ TEXT("r.BloomQuality"),                                  TEXT("4"),   TEXT("2") },
		{ TEXT("r.Tonemapper.Quality"),                            TEXT("3"),   TEXT("1") },
		{ TEXT("r.MaxAnisotropy"),                                 TEXT("8"),   TEXT("4") },
		{ TEXT("r.AmbientOcclusionLevels"),                        nullptr,     TEXT("0") },
		{ TEXT("r.DistanceFieldAO"),                               nullptr,     TEXT("0") },
	};
	TMap<FString, FString> GfxStartValues;   // each setting's value before the first change (the Ultra look)

	bool SameValue(const FString& A, const FString& B)
	{
		if (A.IsNumeric() && B.IsNumeric()) return FMath::IsNearlyEqual(FCString::Atof(*A), FCString::Atof(*B), 1e-3f);
		return A.Equals(B, ESearchCase::IgnoreCase);
	}
}

APrismDirector::APrismDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	CardCooldown.Init(0.f, PrismData::CardUnits().Num());
}

FVector APrismDirector::CellCenter(int32 Row, int32 Col, float Z)
{
	return FVector((Col + 0.5f) * Tile, LaneY(Row), Z);
}

// ------------------------------------------------------------------ setup

void APrismDirector::BeginPlay()
{
	Super::BeginPlay();
	Rng.Initialize(20261103);

	ScreenshotPath = ArgValue(TEXT("screenshot"));
	SelfTestPath = ArgValue(TEXT("self-test"));
	if (!ScreenshotPath.IsEmpty()) ScreenshotPath = ResolvePath(ScreenshotPath);
	if (!SelfTestPath.IsEmpty()) { SelfTestPath = ResolvePath(SelfTestPath); bAutomated = true; }
	// "--puzzle-test FILE" drives the teaching board loaded by "--puzzle N" and writes a JSON
	// latch/win report; "--puzzle-test-shot FILE" (optional) drops a PNG at the latch moment.
	PuzzleTestPath = ArgValue(TEXT("puzzle-test"));
	if (!PuzzleTestPath.IsEmpty()) { PuzzleTestPath = ResolvePath(PuzzleTestPath); bAutomated = true; bPuzzleTest = true; }
	// "--mode-test FILE": plays every trial and curio unattended and writes a JSON report
	ModeTestPath = ArgValue(TEXT("mode-test"));
	if (!ModeTestPath.IsEmpty()) { ModeTestPath = ResolvePath(ModeTestPath); bAutomated = true; bModeTest = true; }
	PTShotPath = ArgValue(TEXT("puzzle-test-shot"));
	if (!PTShotPath.IsEmpty()) PTShotPath = ResolvePath(PTShotPath);
	HelpShotDir = ArgValue(TEXT("help-shots"));
	// scripted like the self-test; silent and without camera shake so the pictures are sharp
	if (!HelpShotDir.IsEmpty()) { HelpShotDir = ResolvePath(HelpShotDir); bAutomated = true; bShotRequested = true; }
	// "--enemy-film DIR" stages the three movement enemies and saves a frame burst for a motion GIF
	FilmDir = ArgValue(TEXT("enemy-film"));
	if (!FilmDir.IsEmpty()) { FilmDir = ResolvePath(FilmDir); bAutomated = true; bShotRequested = true; }
	// "--help-page N" opens the guide on page N (1-5) at start, so screenshots can show it
	const FString HelpArg = ArgValue(TEXT("help-page"));
	if (!HelpArg.IsEmpty()) { bHelp = true; HelpPage = FMath::Clamp(FCString::Atoi(*HelpArg) - 1, 0, HelpPages - 1); }
	// saves moved to %LOCALAPPDATA%\PrismKeep: a real launch copies the old ones across once (tests never write there)
	if (!bAutomated && ScreenshotPath.IsEmpty()) PrismSave::MigrateOld();
	// "--save-notice-shot" shows the saving-is-off notice on the title screen (screenshots; nothing is blocked)
	if (HasFlag(TEXT("save-notice-shot"))) PrismSave::Notice = TEXT("Meta.txt could not be read (nor its backup) - progress is not saved this session");
	// "--help-shots" captures from a fixed, fully unlocked profile held in memory: nothing is read from the
	// player's save (so the pictures never depend on it) and, as a test run, nothing is written to it
	const bool bHelpProfile = !HelpShotDir.IsEmpty();
	if (!bHelpProfile) { LoadScores(); LoadDiscovered(); }
	else
	{
		bCampaignDevFlags = true;
		Discovered.Init(true, PrismData::Recipes().Num());
		TriadDiscovered.Init(true, PrismData::Triads().Num());
	}
	// "--codex-all" marks every recipe discovered for this run only, so screenshots can show a fully-unlocked
	// Fusion Codex. It is a dev flag: SaveDiscovered (and every other save) is off for the run, so the
	// faked discovery never reaches the real Discovered.csv.
	if (HasFlag(TEXT("codex-all")))
	{
		bCampaignDevFlags = true;
		for (int32 i = 0; i < Discovered.Num(); ++i) Discovered[i] = true;
		for (int32 i = 0; i < TriadDiscovered.Num(); ++i) TriadDiscovered[i] = true;
	}
	if (!bHelpProfile) LoadSpeed();
	// "--high-scores" opens the high-score table on the title screen, so screenshots can show it
	if (HasFlag(TEXT("high-scores"))) bScores = true;
	// graphics quality: the saved choice, else what this PC's graphics card suits.
	// "--graphics low|medium|ultra" picks one for this run only; "--graphics-menu" opens the picker for screenshots
	bTestRun = bAutomated || !ScreenshotPath.IsEmpty();
	LoadToggles();
	DetectGpu();
	LoadGraphics();
	{
		const int32 Forced = ParseGfx(ArgValue(TEXT("graphics")));
		if (Forced >= 0) GfxLevel = Forced;
	}
	if (HasFlag(TEXT("graphics-menu"))) bGraphics = true;
	LoadDifficulty();
	{
		// "--difficulty glimmer|steadfast|shatterpoint|blackglass" forces one for this run (screenshots, tests);
		// the old names (easy|normal|veteran|merciless) still parse
		const FString DiffArg = ArgValue(TEXT("difficulty")).TrimStartAndEnd();
		EDifficulty Parsed;
		if (!DiffArg.IsEmpty() && PrismData::ParseDifficulty(DiffArg, Parsed)) CurDifficulty = Parsed;
	}
	if (HasFlag(TEXT("difficulty-menu"))) bDifficulty = true;
	LoadMutator();
	{
		// "--mutator none|swarm|juggernaut|blitz" forces one for this run (screenshots, tests)
		const FString MutArg = ArgValue(TEXT("mutator")).TrimStartAndEnd();
		if (!MutArg.IsEmpty())
			for (int32 L = 0; L < (int32)EMutator::Count; ++L)
				if (PrismData::Mutator((EMutator)L).Name.Equals(MutArg, ESearchCase::IgnoreCase)) { CurMutator = (EMutator)L; break; }
	}
	LoadCampaign();
	if (bHelpProfile) CampaignCleared = PrismData::Levels().Num();   // every campaign card earned
	{
		// "--geode-now=<unix seconds>" sets the clock the Geode reads (read by LoadMeta's tick, so set first)
		const FString GnArg = ArgValue(TEXT("geode-now")).TrimStartAndEnd();
		if (!GnArg.IsEmpty()) { bCampaignDevFlags = true; GeodeNowOverride = FMath::Max<int64>(1, FCString::Atoi64(*GnArg)); }
	}
	LoadMeta();
	LoadRecords();
	if (HasFlag(TEXT("geode-fill")))
	{
		// "--geode-fill": six Crowns of mixed hues, two resonant pairs and a short queue (screenshots; never saved)
		bCampaignDevFlags = true;
		static const int8 Hues[PrismData::GeodeSockets] = { 1, 1, 2, 3, 5, 5 };
		for (int32 i = 0; i < PrismData::GeodeSockets; ++i) { Geode.S[i].Hue = Hues[i]; Geode.S[i].GrowthMin = PrismData::GeodeMaxGrowth; }
		Geode.Queue.Reset();
		for (int32 h : { 0, 4, 2 }) { FGeodeSocket N; N.Hue = (int8)h; N.GrowthMin = h == 2 ? 140 : 0; Geode.Queue.Add(N); }
		Geode.HuesHarvested = 1u << 2;
		Geode.BoonGlow = PrismData::GeodeBoonGlow;
	}
	{
		// "--board day|night|water|fog|roof|ember|drift" plays plain runs on that board (tests, screenshots).
		// "--campaign-cleared N" pretends N levels are cleared for this run; "-campaign-menu" opens the map;
		// "--level-picker N" opens level N's card picker; "--level N" drops straight into level N (1-based).
		const FString BoardArg = ArgValue(TEXT("board")).TrimStartAndEnd();
		static const TCHAR* BoardKeys[] = { TEXT("day"), TEXT("night"), TEXT("water"), TEXT("fog"), TEXT("roof"), TEXT("ember"), TEXT("drift") };
		static_assert(UE_ARRAY_COUNT(BoardKeys) == (int32)EBoard::Count, "one --board key per board");
		for (int32 b = 0; b < (int32)EBoard::Count; ++b)
			if (BoardArg.Equals(BoardKeys[b], ESearchCase::IgnoreCase)) BoardOverride = b;
		const FString ClrArg = ArgValue(TEXT("campaign-cleared")).TrimStartAndEnd();
		if (!ClrArg.IsEmpty()) bCampaignDevFlags = true;
		if (!ClrArg.IsEmpty()) CampaignCleared = FMath::Clamp(FCString::Atoi(*ClrArg), 0, PrismData::Levels().Num());
		if (HasFlag(TEXT("campaign-menu"))) bCampaign = true;
		const FString PickArg = ArgValue(TEXT("level-picker")).TrimStartAndEnd();
		if (!PickArg.IsEmpty())
		{
			const int32 N = FCString::Atoi(*PickArg) - 1;
			if (PrismData::Levels().IsValidIndex(N)) { bCampaignDevFlags = true; CampaignCleared = FMath::Max(CampaignCleared, N); bCampaign = true; CampaignPick = N; MapPage = MapPageOf(N); AutoLoadout(N); }
		}
		const FString LvArg = ArgValue(TEXT("level")).TrimStartAndEnd();
		if (!LvArg.IsEmpty())
		{
			const int32 N = FCString::Atoi(*LvArg) - 1;
			if (PrismData::Levels().IsValidIndex(N)) { bCampaignDevFlags = true; CampaignCleared = FMath::Max(CampaignCleared, N); PendingLevelStart = N; }
		}
	}
	{
		// "--trial=<id>" / "--curio=<id>" drop straight into a challenge or a mini-game (dev flags, never saved)
		const FString TrArg = ArgValue(TEXT("trial")).TrimStartAndEnd();
		const FString CuArg = ArgValue(TEXT("curio")).TrimStartAndEnd();
		if (!TrArg.IsEmpty() || !CuArg.IsEmpty())
		{
			const int32 Ti = !TrArg.IsEmpty() ? FindTrial(TrArg, ETrialKind::Challenge) : FindTrial(CuArg, ETrialKind::Curio);
			if (Ti >= 0) { bCampaignDevFlags = true; PendingTrialStart = Ti; }
			else UE_LOG(LogTemp, Warning, TEXT("Prism Keep: no trial or curio called '%s'"), !TrArg.IsEmpty() ? *TrArg : *CuArg);
		}
	}
	{
		// "--facets N" pretends to hold N Facets for this run (never saved); "-facet-shop" opens the shop
		const FString FcArg = ArgValue(TEXT("facets")).TrimStartAndEnd();
		if (!FcArg.IsEmpty()) { bCampaignDevFlags = true; Facets = FMath::Max(0, FCString::Atoi(*FcArg)); }
		if (HasFlag(TEXT("facet-shop"))) { CloseTitleOverlays(nullptr); bShop = true; }
		// "--items a,b,c" pretends to own those item shop ranks (never saved), so runs start with their charges
		const FString ItArg = ArgValue(TEXT("items")).TrimStartAndEnd();
		if (!ItArg.IsEmpty())
		{
			TArray<FString> Parts;
			ItArg.ParseIntoArray(Parts, TEXT(","));
			bCampaignDevFlags = true;
			for (int32 k = 0; k < PrismData::NumItems; ++k)
				ItemRanks[k] = Parts.IsValidIndex(k) ? FMath::Clamp(FCString::Atoi(*Parts[k]), 0, PrismData::ItemMaxRank) : 0;
		}
	}
	// "--p4-reveal" opens every gated Phase 4 recipe for this run (never saved)
	if (HasFlag(TEXT("p4-reveal"))) { bP4Reveal = true; bCampaignDevFlags = true; MurkSeen = (1ull << (int32)EEnemy::Count) - 1ull; }
	// "--campaign-cleared N" pretends N clears after LoadMeta ran: give them the same pre-marks migration
	// (dev-flag runs never save meta; screenshot runs included so the marks can be checked)
	if (bCampaignDevFlags && LevelMarks.Num() == 0)
		for (int32 L = 0; L < CampaignCleared; ++L) LevelMarks.Add(L, 0b11);
	PrismData::SetP4Mask(ComputeP4Mask());   // after the dev flags: --campaign-cleared / --p4-reveal change it
	if (HasFlag(TEXT("puzzle-menu"))) bPuzzle = true;   // opens the board picker for a screenshot
	if (ArgValue(TEXT("open")).TrimStartAndEnd() == TEXT("geode")) { CloseTitleOverlays(nullptr); bGeode = true; GeodeTick(); }   // "--open=geode" (view only)
	{
		// "--skin=<Unit>:<Id>" selects a skin for this run (screenshots; owned or not; never saved)
		const FString SkinArg = ArgValue(TEXT("skin")).TrimStartAndEnd();
		if (!SkinArg.IsEmpty())
		{
			FString UnitPart, IdPart;
			if (!SkinArg.Split(TEXT(":"), &UnitPart, &IdPart)) IdPart = SkinArg;
			const FSkinDef* S = PrismData::SkinById(IdPart.TrimStartAndEnd());
			// the unit part may be the display name or a word of it ("Spitter" or "Shard Spitter"); spaces ignored
			const FString UnitKey = UnitPart.Replace(TEXT(" "), TEXT(""));
			if (S && (UnitKey.IsEmpty() || PrismData::Unit(S->Unit).Name.Replace(TEXT(" "), TEXT("")).Contains(UnitKey, ESearchCase::IgnoreCase)))
			{
				bCampaignDevFlags = true;
				SkinSel.Add(S->Unit, S->Id);
				WardrobeRow = FMath::Max(0, PrismData::SkinUnits().IndexOfByKey(S->Unit));
			}
			else UE_LOG(LogTemp, Warning, TEXT("Prism Keep: --skin=%s names no skin of that unit"), *SkinArg);
		}
	}
	if (ArgValue(TEXT("open")).TrimStartAndEnd() == TEXT("wardrobe")) { CloseTitleOverlays(nullptr); bWardrobe = true; }   // "--open=wardrobe" (view only)
	{
		// "--puzzle N" auto-starts board N (1-based) on load, for screenshots and tests
		const FString PzArg = ArgValue(TEXT("puzzle")).TrimStartAndEnd();
		if (!PzArg.IsEmpty()) { const int32 N = FCString::Atoi(*PzArg) - 1; if (N >= 0 && N < PrismData::Puzzles().Num()) PendingPuzzleStart = N; }
	}
	{
		// "--boss=<name>" spawns that rule-changing boss as soon as a run is live (any mode);
		// "--boss-shot=<name>" also stages a board and opens its first phase for a screenshot
		const FString ShotBoss = ArgValue(TEXT("boss-shot")).TrimStartAndEnd();
		const FString BossArg = ShotBoss.IsEmpty() ? ArgValue(TEXT("boss")).TrimStartAndEnd() : ShotBoss;
		if (!BossArg.IsEmpty())
		{
			PendingBoss = FindBoss(BossArg);
			if (PendingBoss < 0) { UE_LOG(LogTemp, Warning, TEXT("Prism Keep: unknown boss '%s'"), *BossArg); }
			else if (!ShotBoss.IsEmpty()) BossShotStage = 0;
		}
	}
	{
		// "--daily-date YYYYMMDD" pins the seed date so a screenshot reproduces a known
		// challenge; "--daily" drops straight into today's (or the pinned) daily run.
		const FString Dd = ArgValue(TEXT("daily-date")).TrimStartAndEnd();
		if (!Dd.IsEmpty()) DailyDateOverride = FCString::Atoi(*Dd);
		if (HasFlag(TEXT("daily"))) bPendingDailyStart = true;   // a whole token, never the "-daily-date" prefix
	}

	if ((!ScreenshotPath.IsEmpty() || !SelfTestPath.IsEmpty() || !HelpShotDir.IsEmpty()) && GEngine)
	{
		if (UGameUserSettings* S = GEngine->GetGameUserSettings())
		{
			// Default shots at 1280x720; honour -ResX=/-ResY= so a shot can reproduce any aspect.
			FIntPoint Shot(1280, 720);
			int32 RX = 0, RY = 0;
			if (FParse::Value(FCommandLine::Get(), TEXT("ResX="), RX) &&
				FParse::Value(FCommandLine::Get(), TEXT("ResY="), RY) && RX >= 640 && RY >= 480)
				Shot = FIntPoint(RX, RY);
			if (HasFlag(TEXT("title-shot-720"))) Shot = FIntPoint(1280, 720);   // the title layout's reference size
			S->SetScreenResolution(Shot);
			S->SetFullscreenMode(EWindowMode::Windowed);
			S->ApplyResolutionSettings(false);
		}
	}

	{
		// "--wide N" starts a scrolling field N columns wide (clamped to [Cols, MaxCols]); the camera
		// pans to follow the fight. Omitted, or N <= Cols, keeps the standard single-screen board.
		// Parsed before BuildWorld so the meadow is laid out at the full width.
		const FString WideArg = ArgValue(TEXT("wide")).TrimStartAndEnd();
		if (!WideArg.IsEmpty())
		{
			FieldCols = FMath::Clamp(FCString::Atoi(*WideArg), PrismConst::Cols, PrismConst::MaxCols);
			WideOverride = FieldCols;   // pins this width for runs started this launch, over the Field toggle
		}
		// "--frontier" pre-selects the wide Frontier field on the title, exactly as the F pill would
		// (screenshots, tests). Unlike --wide it leaves WideOverride clear, so a run started from here
		// takes the real player path: StartMode reads bFrontier and re-lays the board at FrontierCols.
		if (HasFlag(TEXT("frontier"))) bFrontier = true;
	}

	if (!Assets.Load())
	{
		UE_LOG(LogTemp, Error, TEXT("Prism Keep: engine basic shapes are missing from the build"));
	}
	BuildWorld();
	BuildPortraits();
	BuildCodexPortraits();
	BuildMurkPortraits();
	ApplyGraphics();
	SetupTitleDemo();
	if (Camera) CamBase = Camera->GetActorLocation();
	if (PendingLevelStart >= 0) { AutoLoadout(PendingLevelStart); StartLevel(PendingLevelStart); }   // "--level N"
	else if (PendingPuzzleStart >= 0) { bPuzzle = false; StartPuzzle(PendingPuzzleStart); }   // "--puzzle N": drop straight into the board
	else if (bPendingDailyStart) { StartDaily(); }                                        // "--daily": drop straight into today's daily run
	else if (PendingTrialStart >= 0) { StartTrial(PendingTrialStart); }                 // "--trial=<id>" / "--curio=<id>"

	// one endless synth stream carries every sound effect and both music loops
	Synth = NewObject<UPrismSynthWave>(this);
	Synth->Build();
	AudioOut = UGameplayStatics::CreateSound2D(this, Synth, 1.f, 1.f, 0.f, nullptr, false, false);
	if (AudioOut)
	{
		AudioOut->bIsUISound = true;
		AudioOut->Play();
	}
	Synth->SetMusic(EMusic::Title);

	// "--card-tip N" starts a Standard Run and keeps card N's tip open, so screenshots can show it
	const FString TipArg = ArgValue(TEXT("card-tip"));
	if (!TipArg.IsEmpty())
	{
		StartMode(EMode::Standard);
		ForcedTip = FMath::Clamp(FCString::Atoi(*TipArg) - 1, 0, PrismData::CardUnits().Num() - 1);
	}

	// "--boss=<name>" / "--boss-shot=<name>": the boss walks on at once, in whatever run is live
	// (a Standard Run when nothing else started one)
	if (PendingBoss >= 0)
	{
		if (Phase != EPhase::Playing) StartMode(EMode::Standard);
		if (BossShotStage == 0)
		{
			BannerLeft = 0.f; SkyTimer = 999.f; Wave = 4; WaveTimer = 30.f; Glow = 600.f;
			HoverRow = HoverCol = -1;
			PlaceUnit(0, 0, EUnit::Glowbud); PlaceUnit(0, 1, EUnit::Spitter);
			PlaceUnit(1, 0, EUnit::Glowbud); PlaceUnit(1, 1, EUnit::Spitter); PlaceUnit(1, 3, EUnit::Basalt);
			PlaceUnit(2, 0, EUnit::Glowbud); PlaceUnit(2, 1, EUnit::Hoarfang); PlaceUnit(2, 2, EUnit::Spitter); PlaceUnit(2, 4, EUnit::Basalt);
			PlaceUnit(3, 0, EUnit::Glowbud); PlaceUnit(3, 1, EUnit::Rime); PlaceUnit(3, 3, EUnit::Basalt);
			PlaceUnit(4, 0, EUnit::Glowbud); PlaceUnit(4, 1, EUnit::Spitter); PlaceUnit(4, 2, EUnit::Spark);
			PlaceUnit(5, 1, EUnit::Spitter);
		}
		if (FEnemy* Bs = SpawnBoss(PendingBoss, 2))
			if (BossShotStage == 0) Bs->X = Bs->StartX = 6.2f;
		PendingBoss = -1;
	}

	// "--combo-shot": a live Standard Run, a few waves in, with a line holding each lane, so the
	// in-match combo meter can be pictured over a real battle (TickAutomation keeps the combo lit).
	if (HasFlag(TEXT("combo-shot")))
	{
		StartMode(EMode::Standard);
		BannerLeft = 0.f; SkyTimer = 999.f; Wave = 4; WaveTimer = 14.f; Glow = 600.f;
		HoverRow = HoverCol = -1;
		PlaceUnit(0, 0, EUnit::Glowbud); PlaceUnit(0, 1, EUnit::Spitter);
		PlaceUnit(1, 0, EUnit::Glowbud); PlaceUnit(1, 2, EUnit::Basalt);
		PlaceUnit(2, 0, EUnit::Glowbud); PlaceUnit(2, 1, EUnit::Spitter); PlaceUnit(2, 2, EUnit::Spitter);
		PlaceUnit(3, 1, EUnit::Rime);    PlaceUnit(3, 3, EUnit::Basalt);
		PlaceUnit(4, 0, EUnit::Glowbud); PlaceUnit(4, 1, EUnit::Hoarfang);
		PlaceUnit(5, 1, EUnit::Spitter);
		SpawnEnemy(EEnemy::Murkling, 1, 6.2f);
		SpawnEnemy(EEnemy::Murkling, 2, 5.4f);
		SpawnEnemy(EEnemy::Murkling, 3, 7.0f);
		SpawnEnemy(EEnemy::Shellback, 4, 6.4f);
		SpawnEnemy(EEnemy::Murkling, 5, 7.6f);
		bComboShot = true;
	}

	// "--codex": a staged live board with the Fusion Codex open, so a screenshot can show the book.
	// Pair with "--codex-all" for every row unlocked, or alone to picture the locked silhouettes.
	// Whole-token match so "--codex-all" on its own never opens the book.
	{
		const bool bOpenMurk = ArgValue(TEXT("open")).TrimStartAndEnd() == TEXT("murk");   // "--open=murk": the book on its Murk page
		if (HasFlag(TEXT("codex")) || bOpenMurk)
		{
			StartMode(EMode::Standard);
			BannerLeft = 0.f; SkyTimer = 999.f; WaveTimer = 999.f; Glow = 2000.f;
			HoverRow = HoverCol = -1;
			PlaceUnit(1, 1, EUnit::Glowbud); PlaceUnit(1, 3, EUnit::Spitter);
			PlaceUnit(3, 1, EUnit::Basalt);  PlaceUnit(3, 3, EUnit::Rime);
			bBook = true;
			// "--codex-tab N" opens the book on tab N (1 Fusions, 2 Apex, 3 Ultimate)
			const FString TabArg = ArgValue(TEXT("codex-tab"));
			if (!TabArg.IsEmpty()) BookTab = FMath::Clamp(FCString::Atoi(*TabArg) - 1, 0, BookTabs - 1);
			// "--codex-page N" opens that page of the tab (1-based)
			const FString PageArg = ArgValue(TEXT("codex-page"));
			if (!PageArg.IsEmpty()) BookPage = FMath::Clamp(FCString::Atoi(*PageArg) - 1, 0, BookPages(BookTab) - 1);
			bBookMurk = bOpenMurk;
			bBookKeeps = false;
			bComboShot = true;   // hold the staged board under automation while the book is open
			bAutomated = true;   // silence the live input controller so its Tab/B poll can't toggle the book shut before the shot
			bTestRun = true;     // set after the line-377 rule ran: a staged shot must not write saves either
		}
	}

	// "--pause-shot": a Standard Run paused, the pause menu open on its Restart row.
	// "--confirm-shot": the same, with Restart chosen so the Yes / No prompt sits over the menu;
	// "--confirm-shot=quit": the Quit prompt straight over the run, as a press of M in play opens it. Saves nothing.
	if (HasFlag(TEXT("pause-shot")) || HasFlag(TEXT("confirm-shot")))
	{
		StartMode(EMode::Standard);
		BannerLeft = 0.f; SkyTimer = 999.f; Wave = 3; WaveTimer = 20.f; Glow = 300.f;
		HoverRow = HoverCol = -1;
		bAutomated = true;   // keep the live mouse (parked mid-window) from moving the highlighted row before the shot
		bTestRun = true;     // set after the line-377 rule ran: a staged shot must not write saves either
		PlaceUnit(1, 1, EUnit::Spitter); PlaceUnit(2, 0, EUnit::Glowbud); PlaceUnit(2, 1, EUnit::Basalt);
		SpawnEnemy(EEnemy::Brute, 2, 6.0f);
		if (ArgValue(TEXT("confirm-shot")).TrimStartAndEnd().Equals(TEXT("quit"), ESearchCase::IgnoreCase)) RequestMenu();
		else
		{
			TogglePause();
			PauseSel = 1;
			if (HasFlag(TEXT("confirm-shot"))) PauseActivate(1);
		}
	}

	// "--apex-shot": a static board holding the four seventh-wave apex fusions, each beside its closest
	// same-family sibling, so the procedural art can be eyeballed (recognizable silhouette, distinct colors).
	// Sunhaven sits next to Sunwell on purpose: both are TwinGlowbud-line gold wells, so the shot shows
	// whether Sunhaven reads as distinct (its Accent is never drawn by the shared GlowbudBody helper).
	if (HasFlag(TEXT("apex-shot")))
	{
		StartMode(EMode::Standard);
		BannerLeft = 0.f; SkyTimer = 999.f; Wave = 9; WaveTimer = 999.f; Glow = 9000.f;
		HoverRow = HoverCol = -1;
		PlaceUnit(0, 2, EUnit::Sunhaven);      PlaceUnit(0, 4, EUnit::Sunwell);       // gold wells: the distinguishability check
		PlaceUnit(1, 2, EUnit::Voltbarrier);   PlaceUnit(1, 4, EUnit::Voltstorm);     // armored chain vs base chain
		PlaceUnit(2, 2, EUnit::Rimestorm);     PlaceUnit(2, 4, EUnit::Permafrost);    // freezing volley vs freezing wall
		PlaceUnit(3, 2, EUnit::Cinderboulder); PlaceUnit(3, 4, EUnit::Boulderstorm);  // fiery lob vs bouncing lob
		bComboShot = true;   // reuse the combo-shot automation hold so the staged board keeps ticking
	}

	// "--splitter-shot": a live Standard Run showing the new Splitter archetype. One intact Splitter
	// sits in an upper lane; in a lower lane a second Splitter is spawned and instantly killed, so the
	// two Imp children it bursts into appear once the staged ticks drain SplitQueue (see TickEnemies).
	if (HasFlag(TEXT("splitter-shot")))
	{
		StartMode(EMode::Standard);
		BannerLeft = 0.f; SkyTimer = 999.f; Wave = 5; WaveTimer = 20.f; Glow = 400.f;
		HoverRow = HoverCol = -1;
		SpawnEnemy(EEnemy::Splitter, 1, 6.0f);                 // intact, to show the archetype's body
		DamageEnemy(SpawnEnemy(EEnemy::Splitter, 3, 5.4f), 99999.f);  // killed now -> bursts into two Imps
		bComboShot = true;   // reuse the combo-shot automation hold so the staged run keeps ticking
	}

	// "--gloom-shot" (p4c2): a live Standard Run showing the ten Phase 4 foes - the nine new walkers spread
	// over the lanes and a Gloomwright in the middle, so one frame shows every new body
	if (HasFlag(TEXT("gloom-shot")))
	{
		StartMode(EMode::Standard);
		BannerLeft = 0.f; SkyTimer = 999.f; Wave = 5; WaveTimer = 20.f; Glow = 400.f;
		HoverRow = HoverCol = -1;
		SpawnEnemy(EEnemy::Gleamhoarder, 0, 3.6f); SpawnEnemy(EEnemy::Veilshade, 0, 6.2f); SpawnEnemy(EEnemy::Ashwraith, 0, 8.6f);
		SpawnEnemy(EEnemy::Skein, 1, 3.4f);
		SpawnEnemy(EEnemy::Gloomwright, 2, 6.4f);
		SpawnEnemy(EEnemy::Ebbrise, 2, 9.2f);
		SpawnEnemy(EEnemy::Gloamer, 3, 3.4f);
		SpawnEnemy(EEnemy::Stillcrust, 4, 3.6f); SpawnEnemy(EEnemy::Broodmire, 4, 6.2f); SpawnEnemy(EEnemy::Murkbloat, 4, 8.6f);
		bComboShot = true;   // reuse the combo-shot automation hold so the staged run keeps ticking
	}

	// "--healer-shot": a live Standard Run showing the new Chanter archetype. An intact Chanter sits
	// mid-grid flanked by two wounded Brutes within its aura; the staged ticks fire the heal pulse, so
	// the restoring ring and the per-ally mending glow top the Brutes back up (see TickEnemies).
	if (HasFlag(TEXT("healer-shot")))
	{
		StartMode(EMode::Standard);
		BannerLeft = 0.f; SkyTimer = 999.f; Wave = 6; WaveTimer = 20.f; Glow = 400.f;
		HoverRow = HoverCol = -1;
		SpawnEnemy(EEnemy::Chanter, 2, 6.0f);                      // intact, to show the archetype's body
		DamageEnemy(SpawnEnemy(EEnemy::Brute, 1, 5.6f), 2000.f);   // wounded ally the aura mends
		DamageEnemy(SpawnEnemy(EEnemy::Brute, 3, 6.2f), 2000.f);   // a second, so the pulse is unmistakable
		bComboShot = true;   // reuse the combo-shot automation hold so the staged run keeps ticking
	}

	// "--siphon-shot": a live Standard Run showing the new Siphon archetype. One intact Siphon sits
	// mid-grid already past the targetable line, so the staged ticks fire its glow-drain pulse: the
	// amber leech FX plays and the player's Glow reserve visibly ticks down (see TickEnemies drain).
	if (HasFlag(TEXT("siphon-shot")))
	{
		StartMode(EMode::Standard);
		BannerLeft = 0.f; SkyTimer = 999.f; Wave = 5; WaveTimer = 20.f; Glow = 400.f;
		HoverRow = HoverCol = -1;
		SpawnEnemy(EEnemy::Siphon, 2, 5.0f);   // intact and on-board, so its drain fires during the staged ticks
		bComboShot = true;   // reuse the combo-shot automation hold so the staged run keeps ticking
	}

	// "--belt-shot": the Shardfield belt level mid-run. The Shardstream tray holds a spread of dealt cards
	// (the newest still sliding in) and slot 1 is held, so the slot highlight and the cursor ghost show.
	if (HasFlag(TEXT("belt-shot")) && PrismData::Levels().IsValidIndex(15))
	{
		StartMode(EMode::Standard, 15);
		BannerLeft = 0.f; SkyTimer = 999.f; Wave = 3; WaveTimer = 20.f;
		HoverRow = 2; HoverCol = 4;
		static const int32 Deal[] = { 1, 2, 9, 3, 10, 4, 1 };
		for (int32 i = 0; i < UE_ARRAY_COUNT(Deal); ++i) { FBeltCard C; C.Card = Deal[i]; C.Age = (i == UE_ARRAY_COUNT(Deal) - 1) ? 0.35f : 5.f; Belt.Add(C); }
		BeltTimer = 999.f;   // hold the deal so the staged tray stays as laid out
		PlaceUnit(1, 1, EUnit::Spitter); PlaceUnit(2, 1, EUnit::Basalt); PlaceUnit(3, 2, EUnit::Mistcap);
		SelectedBelt = 1;
		SpawnEnemy(EEnemy::Brute, 1, 6.5f);
		bComboShot = true;   // reuse the combo-shot automation hold so the staged run keeps ticking
	}

	// "--centre-shot": the centre stack and the rule warnings at once. A belt level with a banner and a boss
	// shout both up (stacked by ReserveCenter, not on top of each other) and one warning of each rule kind
	// telegraphed, so every glyph, word and countdown shows and the Lock halo rings each matching belt card.
	if (HasFlag(TEXT("centre-shot")) && PrismData::Levels().IsValidIndex(15))
	{
		StartMode(EMode::Standard, 15);
		SkyTimer = 999.f; Wave = 3; WaveTimer = 20.f;
		HoverRow = HoverCol = -1;
		static const int32 Deal[] = { 1, 2, 3, 1, 4 };
		for (int32 i = 0; i < UE_ARRAY_COUNT(Deal); ++i) { FBeltCard C; C.Card = Deal[i]; C.Age = 5.f; Belt.Add(C); }
		BeltTimer = 999.f;
		PlaceUnit(0, 2, EUnit::Spitter); PlaceUnit(3, 1, EUnit::Basalt);
		Say(TEXT("Wave 3 - the shards gather"), 999.f, FLinearColor(0.6f, 0.95f, 1.f));
		BossShout = TEXT("The deep tide answers!");
		BossShoutLeft = 999.f;
		auto Warn = [this](EBoardRule R, int32 Row, int32 Col, float Tele)
		{
			FRuleTile T; T.Rule = R; T.Row = Row; T.Col = Col; T.Telegraph = Tele; T.TimeLeft = 8.f; BoardRules.Add(T);
		};
		// rows 0-1 sit under the centre stack, so the field warnings go lower down where they read clearly
		Warn(EBoardRule::Freeze, 3, 1, 40.f);
		Warn(EBoardRule::Flood, 5, -1, 41.f);
		Warn(EBoardRule::Seal, 2, 5, 42.f); Warn(EBoardRule::Seal, 2, 6, 42.f);
		Warn(EBoardRule::Darken, 2, 2, 43.f);
		Warn(EBoardRule::Reverse, 4, -1, 44.f);
		Warn(EBoardRule::Lock, -1, 1, 45.f);
		bComboShot = true;   // reuse the combo-shot automation hold so the staged run keeps ticking
	}

	// "--surge-shot": a live Standard Run showing the new Surge archetype. One intact Surge sits mid-grid;
	// across the staged ticks its self-frenzy timer fires, so the piece flares molten-bright and speeds up
	// for the window (see the surge block + brightness/rate tell in TickEnemies).
	if (HasFlag(TEXT("surge-shot")))
	{
		StartMode(EMode::Standard);
		BannerLeft = 0.f; SkyTimer = 999.f; Wave = 5; WaveTimer = 20.f; Glow = 400.f;
		HoverRow = HoverCol = -1;
		SpawnEnemy(EEnemy::Surge, 2, 5.0f);    // intact and on-board, so its frenzy fires during the staged ticks
		bComboShot = true;   // reuse the combo-shot automation hold so the staged run keeps ticking
	}

	// "--warden-shot": a live Standard Run showing the new Warden archetype - a bulwark holding a frontal
	// shield wall that eats straight bolts head-on until a back-bolt (Dir<0) flanks it or a lob/spray clears it.
	if (HasFlag(TEXT("warden-shot")))
	{
		StartMode(EMode::Standard);
		BannerLeft = 0.f; SkyTimer = 999.f; Wave = 6; WaveTimer = 20.f; Glow = 400.f;
		HoverRow = HoverCol = -1;
		SpawnEnemy(EEnemy::Warden, 2, 5.0f);   // intact, shield up, so the frontal wall shows for the shot
		bComboShot = true;   // reuse the combo-shot automation hold so the staged run keeps ticking
	}

	// "--vigil" / "--respite-shot": the Vigil straight from the command line. Matched as whole tokens.
	// "--vigil" skips the opening pick and shows the Watch 1 banner; "--respite-shot" stages the Respite
	// after three held watches with two pylons spent and one card already swapped. Neither saves anything.
	{
		if (HasFlag(TEXT("vigil")))
		{
			StartMode(EMode::Survival);
			EndRespite();
			SurvBannerLeft = 8.f; BannerLeft = 0.f; SkyTimer = 999.f;
			HoverRow = HoverCol = -1;
			bCampaignDevFlags = true;
			bComboShot = true;   // reuse the combo-shot automation hold so the staged run keeps ticking
		}
		if (HasFlag(TEXT("respite-shot")))
		{
			StartMode(EMode::Survival);
			bRespite = false;
			SurvWatch = 3; Wave = 15; Glow = 420.f;
			Pylon[1] = false; if (PylonPieces.IsValidIndex(1) && PylonPieces[1]) PylonPieces[1]->SetActorHiddenInGame(true);
			Pylon[4] = false; if (PylonPieces.IsValidIndex(4) && PylonPieces[4]) PylonPieces[4]->SetActorHiddenInGame(true);
			BeginRespite();
			ToggleSurvCard(SurvLoadout.Last());
			ToggleSurvCard(8);
			BannerLeft = 0.f; SkyTimer = 999.f;
			HoverRow = HoverCol = -1;
			bCampaignDevFlags = true;
			bComboShot = true;   // reuse the combo-shot automation hold so the staged run keeps ticking
		}
	}

	// "--end-shot": a finished Standard Run with believable totals, so the enriched end summary
	// (TIME / DEFEATED / FUSIONS / GLOW / LANES HELD / PEAK COMBO / ACCURACY) can be pictured.
	// Phase=Won freezes Simulate.
	if (HasFlag(TEXT("end-shot")))
	{
		StartMode(EMode::Standard);
		RunTime = 214.f; Kills = 47; Fusions = 6; PeakCombo = 8;
		ComboScore = 620;   // believable combo-multiplier earnings for a run that peaked at BLAZE
		ShotsFired = 182; BoltHits = 150; MotesCollected = 23; LanesBreached = (uint8)(1u << 2);  // held 5 of 6 lanes
		Wave = TotalWaves;
		Phase = EPhase::Won;
		bEndShot = true;
	}

	// "--modes-shot <tab>" (or "--modes-tab <tab>"): the title with the Modes hub open on that tab
	// (vigil / trials / curios / riddles, or 1-4), so a screenshot can picture each page. Saves nothing.
	{
		FString Tab = ArgValue(TEXT("modes-shot")).TrimStartAndEnd();
		if (Tab.IsEmpty() || Tab.StartsWith(TEXT("-"))) Tab = ArgValue(TEXT("modes-tab")).TrimStartAndEnd();
		if (Tab.StartsWith(TEXT("-"))) Tab.Reset();
		if (Phase == EPhase::Title && (HasFlag(TEXT("modes-shot")) || !Tab.IsEmpty()))
		{
			static const TCHAR* Names[] = { TEXT("vigil"), TEXT("trials"), TEXT("curios"), TEXT("riddles") };
			int32 Pick = 0;
			for (int32 t = 0; t < (int32)EModesTab::Count; ++t)
				if (Tab.Equals(Names[t], ESearchCase::IgnoreCase) || Tab == FString::FromInt(t + 1)) Pick = t;
			CloseTitleOverlays(nullptr);
			bModes = true; ModesTab = (EModesTab)Pick; ModesScroll = 0;
			bCampaignDevFlags = true;
		}
	}

	// "--title-shot-720": the title at 1280x720 with both best-run badges showing (stand-in bests when this
	// profile has none yet), to check the layout. Saves nothing.
	if (HasFlag(TEXT("title-shot-720")))
	{
		if (BestEndless <= 0) BestEndless = 12;
		if (SurvBest <= 0) SurvBest = 4;
		bCampaignDevFlags = true;
	}
}

// ------------------------------------------------------------------ sound and juice

void APrismDirector::Sfx(ESfx S, float Gain, float Pitch)
{
	if (Synth && bSfxOn && !bShotRequested) Synth->Play(S, Gain, Pitch);
}

void APrismDirector::Pop(const FVector& At, const FString& Text, const FLinearColor& Color, float Scale)
{
	if (Pops.Num() >= 24) Pops.RemoveAt(0);
	FPop P; P.At = At; P.Text = Text; P.Color = Color; P.Scale = Scale; P.MaxLife = P.Life = 1.1f;
	Pops.Add(P);
}

void APrismDirector::Shake(float Seconds)
{
	ShakeAmt = FMath::Max(ShakeAmt, Seconds);   // a new shake restarts the timer, it does not add strength
}

EMusic APrismDirector::MusicFor(EBoard B)
{
	if (B == EBoard::Ember) return EMusic::Ember;
	if (B == EBoard::Drift) return EMusic::Drift;
	return EMusic::Battle;
}

void APrismDirector::UpdateMusic()
{
	if (!Synth) return;
	EMusic M = EMusic::None;
	if (Phase == EPhase::Title) M = EMusic::Title;
	else if (Phase == EPhase::Playing) M = MusicFor(CurBoard);
	Synth->SetMusic(M);

	float Surge = 0.f;
	if (Phase == EPhase::Playing)
	{
		const bool bBigWave = (Mode != EMode::BossRush) && Wave > 0 && (Wave % 10 == 0 || (TotalWaves > 0 && Wave >= TotalWaves));
		bool bBoss = false;
		for (const FEnemy& E : Enemies)
			if (!E.bDead && E.Type == EEnemy::Colossus) { bBoss = true; break; }
		if (bBigWave || bBoss || Mode == EMode::BossRush || Danger > 0.5f) Surge = 1.f;
	}
	Synth->SetSurge(Surge);
	Synth->SetDuck((bPaused || bBook || bHelp) ? 1.f : 0.f);
	float MusicVol = 0.f, SfxVol = 0.f;
	AudioVolumes(MusicVol, SfxVol);
	Synth->SetVolumes(MusicVol, SfxVol);
}

void APrismDirector::AudioVolumes(float& OutMusic, float& OutSfx) const
{
	// a window in the background is silent; it returns to the player's music choice when focus comes back
	OutMusic = (bMusicOn && !bWindowAway) ? 0.55f : 0.f;
	OutSfx = bWindowAway ? 0.f : 0.9f;
}

void APrismDirector::PollWindowFocus()
{
	if (!FocusWatchArmed() || !FSlateApplication::IsInitialized()) return;
	FSlateApplication& App = FSlateApplication::Get();
	bool bFocus = App.IsActive();
	if (bFocus && GEngine && GEngine->GameViewport)
	{
		const TSharedPtr<SWindow> Win = GEngine->GameViewport->GetWindow();
		if (Win.IsValid() && Win->IsWindowMinimized()) bFocus = false;
	}
	if (bFocus != bLastWindowFocus) { bLastWindowFocus = bFocus; HandleFocusChange(bFocus); }
}

void APrismDirector::HandleFocusChange(bool bFocused)
{
	bWindowAway = !bFocused;
	// losing focus holds a live run on the normal pause menu; the title and an end screen are left as they are.
	// The Codex, help or a Yes / No prompt stays open on top, with the pause menu under it, so closing the
	// overlay (or answering No) lands on the menu instead of live play. Regaining focus only brings the sound
	// back: the run stays paused until the player resumes it, and the click that reactivates the window is
	// not a click on the game (it would otherwise fall outside the panel and resume the run).
	if (!bFocused && Phase == EPhase::Playing && (!bPaused || (RunConfirm != EConfirm::None && !bConfirmFromPause)))
	{
		bPaused = true;
		PauseSel = 0;
		if (RunConfirm != EConfirm::None) bConfirmFromPause = true;
	}
	bSwallowRefocusClick = bFocused;
	if (bFocused) RefocusAt = FPlatformTime::Seconds();
	UpdateMusic();
}

void APrismDirector::TickJuice(float RealDt)
{
	for (int32 i = Pops.Num() - 1; i >= 0; --i)
	{
		FPop& P = Pops[i];
		P.Life -= RealDt;
		P.At.Z += 70.f * RealDt;
		if (P.Life <= 0.f) Pops.RemoveAt(i);
	}
	ComboShowLeft = FMath::Max(0.f, ComboShowLeft - RealDt);
	FlashAmt = FMath::Max(0.f, FlashAmt - RealDt * 2.6f);
	FusionDipLeft = FMath::Max(0.f, FusionDipLeft - RealDt);
	if (!bPaused && !bHelp && !bGraphics && !bBook) Reveal.Left = FMath::Max(0.f, Reveal.Left - RealDt);   // held under an overlay, shown again after

	// danger: how close the nearest Murk is to the Keep
	float Near = 99.f;
	if (Phase == EPhase::Playing)
		for (const FEnemy& E : Enemies) if (!E.bDead) Near = FMath::Min(Near, E.X);
	const float Want = FMath::Clamp((2.2f - Near) / 1.6f, 0.f, 1.f);
	Danger = FMath::FInterpTo(Danger, Want, RealDt, 4.f);

	// one place reacts to the run's big moments
	if (Phase != LastPhase)
	{
		if (Phase == EPhase::Won) { Sfx(ESfx::Win); ScreenFlash(FLinearColor(1.f, 0.85f, 0.45f), 0.7f); }
		else if (Phase == EPhase::Lost) { Sfx(ESfx::Lose); Shake(); ScreenFlash(FLinearColor(0.6f, 0.15f, 0.8f), 0.6f); }
		if (CampaignLevel >= 0)
		{
			// campaign levels are pass/fail: a win opens the next level and may hand out a new card
			if (Phase == EPhase::Won) { AwardCrests(); CompleteLevel(); }   // crests first: CompleteLevel's one SaveMeta carries them
			else if (Phase == EPhase::Lost) RecordCampaignLoss();
		}
		else if (Mode == EMode::Trial) { if (Phase == EPhase::Won || Phase == EPhase::Lost) CompleteTrial(Phase == EPhase::Won); }   // trials pay Facets, not scores
		else if (Phase == EPhase::Won || Phase == EPhase::Lost)
		{
			if (Mode == EMode::Survival && Phase == EPhase::Lost) CompleteVigil();   // the Vigil pays its new watches once, then keeps its score
			// Geode temper: a won Standard run, or an Endless run that got past wave 10 (the Vigil tempers in CompleteVigil)
			if ((Mode == EMode::Standard && Phase == EPhase::Won) || (Mode == EMode::Endless && Wave > 10)) { GeodeTemper(); SaveMeta(); }
			if (!bAutomated) RecordScore();
		}
		// batch C: every finished run feeds the Keepsakes ledger, and a Daily pays its streak (real runs only)
		if ((Phase == EPhase::Won || Phase == EPhase::Lost) && !bTestRun && !bAutomated)
		{
			const FKeepRun K = KeepRunNow();
			if (bDailyRun) DailyEnded(Phase == EPhase::Won, RunPoints());
			FoldRunRecords(K);
			CheckKeepsakes(K);
			SaveRecords();
			SaveMeta();
		}
		LastPhase = Phase;
	}
	if (Phase == EPhase::Playing && (Wave != LastWave || BossRound != LastBossRound))
	{
		if (Wave > LastWave || BossRound > LastBossRound)
		{
			const bool bBig = (Mode == EMode::BossRush) || (Wave % 10 == 0) || (TotalWaves > 0 && Wave >= TotalWaves);
			Sfx(ESfx::Horn, bBig ? 1.f : 0.55f, bBig ? 0.85f : 1.f);
			if (bBig) { Shake(); ScreenFlash(FLinearColor(0.7f, 0.35f, 1.f), 0.3f); }
			// on a scrolling field, glance at the far edge so the player sees the wave arrive
			if (FieldCols > PrismConst::Cols) CamLookTimer = CamLookHold;
		}
		LastWave = Wave; LastBossRound = BossRound;
	}
	if (Phase == EPhase::Title) { LastWave = 0; LastBossRound = 0; }

	// horizontal auto-follow: on a field wider than one screen the camera eases along +X toward
	// where the fight is. The pan range is [0, (FieldCols - Cols) * Tile]; on a standard board it is
	// empty, CamPanX stays 0, and the framing is exactly as before.
	{
		const float PanSpan = (FieldCols - PrismConst::Cols) * PrismConst::Tile;
		if (PanSpan > 0.f)
		{
			float FocusX;
			if (CamLookTimer > 0.f)
			{
				// a fresh wave: glance at the far edge where the Murks are pouring in, then settle
				CamLookTimer = FMath::Max(0.f, CamLookTimer - RealDt);
				FocusX = FieldCols * PrismConst::Tile;
			}
			else if (Phase == EPhase::Playing && Near < 90.f)
				FocusX = Near * PrismConst::Tile;   // the lead Murk: where the line is being held
			else
				FocusX = 0.f;                       // nothing pressing: rest back on the Keep
			// centre the view on FocusX (one screen is Cols tiles wide), clamped inside the field
			CamPanTarget = FMath::Clamp(FocusX - PrismConst::Cols * PrismConst::Tile * 0.5f, 0.f, PanSpan);
		}
		else CamPanTarget = 0.f;
		// ease toward the target; a wave glance snaps a touch quicker than the settle back
		CamPanX = FMath::FInterpTo(CamPanX, CamPanTarget, RealDt, CamLookTimer > 0.f ? 3.5f : 2.f);
	}

	// camera shake around the fixed board camera, plus the horizontal pan offset
	if (Camera)
	{
		// same strength the whole time: a fresh random point in a small sphere each frame, then snap back
		FVector Off = FVector::ZeroVector;
		if (ShakeAmt > 0.f && !bShotRequested)
		{
			Off = FMath::VRand() * (FMath::FRand() * ShakeRadius * ShakeScale());   // Comfort: low / off
			ShakeAmt = FMath::Max(0.f, ShakeAmt - RealDt);
		}
		else ShakeAmt = 0.f;
		Camera->SetActorLocation(CamBase + Off + FVector(CamPanX, 0.f, 0.f));
	}
	UpdateMusic();
}

// gear table: the speed slider's stops, slowest first
const float APrismDirector::Gears[APrismDirector::NumGears] = { 0.1f, 0.2f, 0.5f, 0.75f, 1.f, 1.5f, 2.f, 3.f };

float APrismDirector::GameSpeed() const
{
	if (bModeTest) return ModeTestSpeed;   // the mode-test harness plays trials fast
	if (bAutomated) return 1.f;   // the self-test always runs at normal speed
	// an ultimate fusion dips time for a beat (FusionDipFactor is 1 otherwise)
	return (bSlowMo ? SlowMoScale : Gears[GearIdx]) * FusionDipFactor();
}

void APrismDirector::StepSpeed(int32 Dir)
{
	GearIdx = (GearIdx + Dir + NumGears) % NumGears;
	bSlowMo = false;
	bFast = GearIdx != NormalGear;
	SaveSpeed();
	Sfx(ESfx::Click);
	Say(FString::Printf(TEXT("Speed x%s"), *FString::SanitizeFloat(Gears[GearIdx], 0)), 1.2f, FLinearColor(0.6f, 0.95f, 1.f), 0);
}

void APrismDirector::ToggleFast() { StepSpeed(+1); }

void APrismDirector::ToggleSlowMo()
{
	// slow-motion button: at 0.2x go back to the chosen gear, otherwise drop to 0.2x
	const float Now = bSlowMo ? SlowMoScale : Gears[GearIdx];
	bSlowMo = !FMath::IsNearlyEqual(Now, SlowMoScale);
	Sfx(ESfx::Click);
	const FString Msg = bSlowMo ? FString(TEXT("Slow motion"))
		: FString::Printf(TEXT("Speed x%s"), *FString::SanitizeFloat(Gears[GearIdx], 0));
	Say(Msg, 1.2f, FLinearColor(0.6f, 0.95f, 1.f), 0);
}

void APrismDirector::ToggleMusic()
{
	bMusicOn = !bMusicOn;
	SaveToggles();
	Sfx(ESfx::Click);
	Say(bMusicOn ? TEXT("Music on") : TEXT("Music off"), 1.2f, FLinearColor(0.85f, 0.75f, 1.f), 0);
}

void APrismDirector::ToggleSfx()
{
	bSfxOn = !bSfxOn;
	SaveToggles();
	Sfx(ESfx::Click);
	Say(bSfxOn ? TEXT("Sound effects on") : TEXT("Sound effects off"), 1.2f, FLinearColor(0.85f, 0.75f, 1.f), 0);
}

void APrismDirector::ToggleAutoCollect()
{
	bAutoCollect = !bAutoCollect;
	SaveToggles();
	Sfx(ESfx::Click);
	Say(bAutoCollect ? TEXT("Glow gathers itself") : TEXT("Click glow to collect it"), 1.4f, MoteColor, 0);
}

APrismPiece* APrismDirector::NewPiece(const FVector& At)
{
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return GetWorld()->SpawnActor<APrismPiece>(APrismPiece::StaticClass(), FTransform(At), P);
}

void APrismDirector::Dispose(APrismPiece*& P)
{
	if (P && IsValid(P)) P->Destroy();
	P = nullptr;
}

void APrismDirector::SetupTitleDemo()
{
	PlaceUnit(0, 0, EUnit::Glowbud);     PlaceUnit(0, 1, EUnit::Spitter);    PlaceUnit(0, 2, EUnit::Pebblesling); PlaceUnit(0, 3, EUnit::ForkSpitter); PlaceUnit(0, 5, EUnit::Basalt);
	PlaceUnit(1, 0, EUnit::TwinGlowbud); PlaceUnit(1, 1, EUnit::Mistcap);    PlaceUnit(1, 2, EUnit::GatlingPrism); PlaceUnit(1, 4, EUnit::Gulpvine);
	PlaceUnit(2, 0, EUnit::Glowbud);     PlaceUnit(2, 1, EUnit::Sunlance);   PlaceUnit(2, 2, EUnit::Lavasling);   PlaceUnit(2, 4, EUnit::Citadel);     PlaceUnit(2, 6, EUnit::Slamstone);
	PlaceUnit(3, 1, EUnit::Hoarfang);    PlaceUnit(3, 2, EUnit::Frostcap);   PlaceUnit(3, 5, EUnit::GlacierWall);
	PlaceUnit(4, 0, EUnit::EmberMortar); PlaceUnit(4, 1, EUnit::Emberspitter); PlaceUnit(4, 3, EUnit::VoltSpitter); PlaceUnit(4, 4, EUnit::Magmawall); PlaceUnit(4, 6, EUnit::Spark);
	SpawnEnemy(EEnemy::Flagbearer, 0, 7.6f);
	SpawnEnemy(EEnemy::Murkling, 1, 7.3f);
	SpawnEnemy(EEnemy::Pagehusk, 1, 8.4f);
	SpawnEnemy(EEnemy::Brute, 2, 8.6f);
	SpawnEnemy(EEnemy::Shellback, 3, 7.1f);
	SpawnEnemy(EEnemy::Doorguard, 3, 8.5f);
	SpawnEnemy(EEnemy::Skitter, 4, 6.9f);
	SpawnEnemy(EEnemy::Charger, 4, 8.6f);
	for (FEnemy& E : Enemies) E.Phase = Rng.FRand() * 3.f;
}

void APrismDirector::ClearRun()
{
	for (int32 r = 0; r < Rows; ++r)
		for (int32 c = 0; c < FieldCols; ++c)
			RemoveUnit(r, c);
	for (FEnemy& E : Enemies) Dispose(E.Piece);
	for (FBolt& B : Bolts) Dispose(B.Piece);
	for (FSweep& S : Sweeps) Dispose(S.Piece);
	for (FMote& M : Motes) Dispose(M.Piece);
	for (FFx& F : Fx) Dispose(F.Piece);
	Enemies.Reset(); Bolts.Reset(); Sweeps.Reset(); Motes.Reset(); Fx.Reset(); Pending.Reset();
	Reveal = FFusionReveal(); FusionDipLeft = 0.f;   // no fusion card or time dip carries into the next run
	Rifts.Reset();
	EmberTiles.Reset();   // Cinderfall Emberbed tiles
	Vents.Reset(); BrokenCols.Reset();   // Emberwaste / Driftspan hazards are laid again by StartMode
	for (int32 r = 0; r < Rows; ++r)
	{
		Pylon[r] = true;
		if (PylonPieces.IsValidIndex(r) && PylonPieces[r]) PylonPieces[r]->SetActorHiddenInGame(false);
	}
	SelectedCard = -1; bShovel = false; bGlove = false; bPaused = false; bBook = false; bHelp = false; ArmedItem = -1; RunConfirm = EConfirm::None; bConfirmFromPause = false; PauseSel = 0;
	if (GloveHeld.Piece) Dispose(GloveHeld.Piece);   // a defender in the glove's hand isn't in the grid loop above
	GloveHeld = FDefender(); GloveFromRow = GloveFromCol = -1;
	for (float& C : CardCooldown) C = 0.f;
	Wave = 0; BossRound = 0; RunTime = 0.f; BannerLeft = 0.f; ParkedLeft = 0.f; BannerPri = 1;
	bDailyRun = false;   // a fresh run is not a daily until StartDaily re-arms it
	BloatBlasts.Reset();   // a Murkbloat burst queued on the last frame must not land in the next run
	SplitQueue.Reset();  // a split child queued on the last frame of a run must not hatch in the next one
	ClearBoardRules();
	SurvWatch = 0; SurvWaveInWatch = 0; bRespite = false; RespiteTimer = 0.f;
	bRespiteCount = false; SurvLoadout.Reset(); SurvRespiteBase.Reset(); bMendUsed = false; bVigilPaid = false; SurvBannerLeft = 0.f; BossKillMask = 0;
	Belt.Reset(); SelectedBelt = -1; BeltTimer = 0.f; BeltSinceP = 0; bBelt = false; BeltId = -1; BeltThefts.Reset();
	KilnGoal.Reset(); KilnNeed.Reset(); KilnHave.Reset();
	TrialTimer = 0.f; ShiftTimer = 0.f; ShiftLerp = 0.f; ShiftCount = 0;
	bTrialBossOut = false; bTrialFirstClear = false; TrialEndReason.Empty(); MirrorCount = 0;
	WeaveDrops = 0; RelayRow = 0; RelayX = 0.f; RelayDir = 1; RelayHP = 0.f; RelayLegs = 0; bRelayStalled = false;
	RunMurkSeen = 0; FoeCallouts.Reset(); FoeCalloutLeft = 0.f; FoeCalloutAge = 0.f;   // sightings and their side cards are per run
	InspectRow = InspectCol = -1; InspectHold = 0.f; CreditRow = CreditCol = -1;
	PeakDefenders = 0; MaxDefCol = -1; LossRow = -1; LossFoe = EEnemy::Count; LossWave = 0;   // crest and debrief numbers are per run
	GoalLossReason.Empty();
	LastCrestBits = 0; LastCrestNew = 0; LastCrestAward = 0; bRetryBoon = false; bBoonPending = false;
	for (int32& K : RunKillsBy) K = 0;
	for (int32& F : RunFuseTier) F = 0;
	RunGlowGained = 0; LastDailyAward = 0; DailyLoadout.Reset(); DailyFoe = EEnemy::Count;   // the Daily's plan is re-armed by StartDaily
	LastKeepNew.Reset(); LastKeepPaid = 0;
	CoachStep = -1; CoachAge = 0.f; CoachRow = -1; bCoachPylon = false;   // the First Light guide is re-armed by StartMode (bCoachReplay is kept)
	// TrialIndex is kept: a restart replays the same trial
}

void APrismDirector::StartMode(EMode M, int32 Level)
{
	const bool bBoon = bBoonPending;   // the end screen's boon retry survives ClearRun for this one start
	ClearRun();
	// a campaign level is a Standard run with its own board rule, wave count and card loadout;
	// any other run uses the plain Day board (or the "--board" test override)
	const bool bLevel = PrismData::Levels().IsValidIndex(Level);
	CampaignLevel = bLevel ? Level : -1;
	if (bLevel) M = EMode::Standard;
	CurBoard = bLevel ? PrismData::Levels()[Level].Board : (BoardOverride >= 0 ? (EBoard)BoardOverride : EBoard::Day);
	// apply the chosen field width and re-lay the board for it; a Classic run clears any pan a prior
	// Frontier run left on the camera, a Frontier run lets the Tick pan/"look" logic take over.
	// Campaign levels are authored for the Classic width, like puzzles.
	FieldCols = WideOverride > 0 ? WideOverride : ((bFrontier && !bLevel) ? PrismConst::FrontierCols : PrismConst::Cols);
	SetupHazards();   // before BuildField: the ground art reads the vents and broken columns
	BuildField();
	CamPanX = 0.f; CamPanTarget = 0.f; CamLookTimer = 0.f;
	Mode = M;
	Phase = EPhase::Playing;
	LastRank = -1; LastPoints = 0; CloseTitleOverlays(nullptr);   // Batch E: every title panel closes (Difficulty and Puzzle used to linger)
	LastFacetAward = 0;
	for (int32 k = 0; k < PrismData::NumItems; ++k) ItemCharges[k] = FMath::Clamp(ItemRanks[k], 0, PrismData::ItemMaxRank);   // fresh charges every run
	Glow = (M == EMode::BossRush) ? StartGlowBossRush : StartGlow;
	TotalWaves = (M == EMode::Standard) ? StandardWaves : (M == EMode::BossRush ? BossRushRounds : 0);
	if (M == EMode::Survival) SurvRng.Initialize(20261103 + 4099);   // the Vigil's own stream; the main Rng is untouched
	WaveTimer = FirstWaveDelay;
	SinceWave = 0.f;
	CallableWave = -1;
	bFlagWarned = false;
	BossBreak = (M == EMode::BossRush) ? 5.f : -1.f;
	SkyTimer = 4.f;
	ComboCount = 0; ComboTimer = 0.f; ComboShowLeft = 0.f; Pops.Reset(); ShakeAmt = 0.f;
	ShotsFired = 0; BoltHits = 0; Kills = 0; Fusions = 0; MotesCollected = 0; PeakCombo = 0; ComboScore = 0; LanesBreached = 0;
	Sfx(ESfx::Horn, 0.7f);
	if (bLevel)
	{
		const FLevelDef& L = PrismData::Levels()[Level];
		const FBoardDef& B = PrismData::Board(L.Board);
		Glow = L.StartGlow;
		TotalWaves = L.Waves;
		bCampaign = false; CampaignPick = -1;
		if (PrismData::Belts().IsValidIndex(L.BeltId)) StartBelt(L.BeltId, Level);
		Glow += TakeGeodeBoon();
		bRetryBoon = bBoon;
		if (bRetryBoon) Glow += (float)RetryBoonGlow;
		if (L.Goal == ELevelGoal::NoProducers) Glow += (float)L.GoalValue;   // lean stores: a bigger purse instead of producers
		Say(FString::Printf(TEXT("%s - %s"), *L.Name, *B.Rule), 4.f, B.Tint);
		if (CoachWanted(Level)) StartCoach();
		return;
	}
	switch (M)
	{
	case EMode::Standard: Say(bFrontier ? TEXT("Frontier: hold the wide front for 20 waves") : TEXT("Hold the six lanes for 20 waves"), 4.f, FLinearColor(0.6f, 0.95f, 1.f)); break;
	case EMode::BossRush: Say(bFrontier ? TEXT("Frontier Boss Rush: four rounds of giants") : TEXT("Boss Rush: four rounds of giants"), 4.f, FLinearColor(1.f, 0.6f, 0.4f)); break;
	case EMode::Endless:  Say(bFrontier ? TEXT("Frontier Endless: survive the wide murk") : TEXT("Endless Murk: survive as long as you can"), 4.f, FLinearColor(0.85f, 0.6f, 1.f)); break;
	case EMode::Survival:
		// the Vigil opens on its card pick: six cards, free to choose before Watch 1
		Glow = 300.f;
		SurvLoadout.Reset();
		for (int32 i = 0; i < SurvSlots && i < PrismData::CardUnits().Num(); ++i) SurvLoadout.Add(i);
		BeginRespite();
		Say(TEXT("The Vigil: pick six cards, then hold the line"), 4.f, FLinearColor(0.98f, 0.82f, 0.35f));
		break;
	default: break;   // Puzzle and Trial enter through their own starters
	}
	if (M == EMode::Standard || M == EMode::Endless || M == EMode::Survival) Glow += TakeGeodeBoon();
}

void APrismDirector::SetupHazards()
{
	Vents.Reset();
	BrokenCols.Reset();
	BoardRules.RemoveAll([](const FRuleTile& T) { return T.Owner == CausewaySealOwner || T.Owner == ReliquarySealOwner; });
	TArray<FIntPoint> V;
	const FLevelDef* L = PrismData::Levels().IsValidIndex(CampaignLevel) ? &PrismData::Levels()[CampaignLevel] : nullptr;
	// a Reliquary level's guarded tile is a permanent one-tile Seal: nothing stands on it, the HUD draws the relic there
	if (L && L->Goal == ELevelGoal::Reliquary && L->GoalTile.X >= 0 && L->GoalTile.X < Rows && L->GoalTile.Y >= 0 && L->GoalTile.Y < FieldCols)
	{
		FRuleTile T;
		T.Rule = EBoardRule::Seal; T.Row = L->GoalTile.X; T.Col = L->GoalTile.Y; T.TimeLeft = -1.f; T.Telegraph = 0.f; T.Owner = ReliquarySealOwner;
		BoardRules.Add(T);
	}
	PrismData::BoardHazards(CurBoard, L, FieldCols, V, BrokenCols);
	for (int32 i = 0; i < V.Num(); ++i)
	{
		FVent F;
		F.Row = V[i].X; F.Col = V[i].Y;
		F.Cycle = 6.f + FMath::Fmod(2.5f * i, VentPeriod);   // staggered: the first flare comes after the opening lull
		Vents.Add(F);
	}
	// a broken causeway column is a permanent whole-column Seal: nothing is set there, foes walk straight over it
	for (int32 c : BrokenCols)
	{
		FRuleTile T;
		T.Rule = EBoardRule::Seal; T.Row = -1; T.Col = c; T.TimeLeft = -1.f; T.Telegraph = 0.f; T.Owner = CausewaySealOwner;
		BoardRules.Add(T);
	}
}

const FLevelDef* APrismDirector::GoalLevel() const
{
	if (Mode != EMode::Standard || !PrismData::Levels().IsValidIndex(CampaignLevel)) return nullptr;
	const FLevelDef& L = PrismData::Levels()[CampaignLevel];
	return L.Goal == ELevelGoal::Waves ? nullptr : &L;
}

int32 APrismDirector::DefenderCount() const
{
	int32 N = 0;
	for (int32 r = 0; r < Rows; ++r)
		for (int32 c = 0; c < FieldCols; ++c)
			if (Grid[r][c].Type != EUnit::None) ++N;
	return N;
}

FString APrismDirector::GoalProgress() const
{
	const FLevelDef* G = GoalLevel();
	if (!G) return FString();
	switch (G->Goal)
	{
	case ELevelGoal::Fusions: return FString::Printf(TEXT("%s %d/%d"), *PrismData::GoalName(G->Goal), FMath::Min(Fusions, G->GoalValue), G->GoalValue);
	case ELevelGoal::Cap:     return FString::Printf(TEXT("%s %d/%d"), *PrismData::GoalName(G->Goal), DefenderCount(), G->GoalValue);
	default:                  return PrismData::GoalName(G->Goal);
	}
}

void APrismDirector::FailGoal(const FString& Why, int32 Row, EEnemy Foe)
{
	if (Phase != EPhase::Playing) return;
	Phase = EPhase::Lost;   // TickJuice books the loss (fail count, retry boon) like any other defeat
	GoalLossReason = Why;
	LossRow = Row; LossFoe = Foe; LossWave = Wave;
	Say(FString::Printf(TEXT("Objective failed: %s"), *Why), 9999.f, FLinearColor(1.f, 0.45f, 0.45f), 2);
}

void APrismDirector::TickVents(float Dt)
{
	for (FEnemy& E : Enemies)
		if (E.VentHasteLeft > 0.f) E.VentHasteLeft = FMath::Max(0.f, E.VentHasteLeft - Dt);
	for (FVent& V : Vents)
	{
		const bool bWasWarn = VentWarning(V);
		const float Before = V.Cycle;
		V.Cycle -= Dt;
		if (V.Cycle <= 0.f)
		{
			FlareVent(V);
			V.Cycle += VentPeriod;
			continue;
		}
		if (!VentWarning(V)) continue;
		// the telegraph: the vent starts to hiss and spit embers (the HUD pulses its tile and counts down)
		if (!bWasWarn) Sfx(ESfx::Mist, 0.35f, 0.55f);
		if (FMath::FloorToInt(Before * 4.f) != FMath::FloorToInt(V.Cycle * 4.f))
			SpawnSparks(CellCenter(V.Row, V.Col, 12.f), FLinearColor(1.6f, 0.55f, 0.15f), 4, 120.f, 0.05f);
	}
}

void APrismDirector::FlareVent(const FVent& V)
{
	if (V.Row < 0 || V.Row >= Rows || V.Col < 0 || V.Col >= FieldCols) return;
	const FLinearColor Heat(1.8f, 0.6f, 0.15f);
	SpawnFx(CellCenter(V.Row, V.Col, 30.f), 0.8f, FLinearColor(1.4f, 0.45f, 0.1f, 0.75f), 0.55f, 1.8f);
	SpawnRing(CellCenter(V.Row, V.Col, 6.f), 0.9f, Heat, 0.45f, 1.6f);
	SpawnSparks(CellCenter(V.Row, V.Col, 30.f), Heat, 14, 260.f, 0.07f);
	Sfx(ESfx::Boom, 0.45f, 1.3f);
	FDefender& Df = Grid[V.Row][V.Col];
	if (Df.Type != EUnit::None)
	{
		Df.HP -= VentDefenderFrac * MaxHP(Df);
		if (Df.Piece) Df.Piece->Flash(0.2f);
		if (Df.HP <= 0.f) RemoveUnit(V.Row, V.Col);
	}
	for (FEnemy& E : Enemies)
	{
		if (E.bDead || !EnemyCoversRow(E, V.Row) || E.bUnder || IsFlying(E) || FMath::FloorToInt(E.X) != V.Col) continue;
		const FEnemyDef& D = PrismData::Enemy(E.Type);
		if (D.VentMend > 0.f)
		{
			// a Slagmite drinks the flare: it mends and is driven on for a few seconds
			E.HP = FMath::Min(E.MaxHP, E.HP + D.VentMend * E.MaxHP);
			E.VentHasteLeft = VentHasteSec;
			if (E.Piece) E.Piece->Flash(0.25f);
			continue;
		}
		DamageEnemy(E, VentFoeDamage, 0.f, true);
	}
}

void APrismDirector::Say(const FString& Text, float Seconds, const FLinearColor& Color, int32 Pri)
{
	if (ParkedLeft > 0.f && ParkedPri <= Pri) ParkedLeft = 0.f;            // the newcomer outranks what was parked
	if (BannerLeft > 0.f && BannerPri > Pri && ParkedLeft <= 0.f)          // park the live line instead of losing it
	{
		ParkedBanner = Banner; ParkedLeft = BannerLeft; ParkedColor = BannerColor; ParkedPri = BannerPri;
	}
	Banner = Text; BannerLeft = Seconds; BannerColor = Color; BannerPri = Pri;
}

// ------------------------------------------------------------------ layout

FBox2D APrismDirector::GlowRect() const
{
	const float s = UiScale();
	return FBox2D(FVector2D(8 * s, 8 * s), FVector2D(100 * s, 112 * s));
}

FBox2D APrismDirector::ItemRect(int32 Item) const
{
	// the free left column under the glow counter, clear of DrawProgress on the right
	const float s = UiScale();
	const float Y = (120.f + 52.f * Item) * s;
	return FBox2D(FVector2D(8 * s, Y), FVector2D(100 * s, Y + 48 * s));
}

FBox2D APrismDirector::CardRect(int32 Index) const
{
	const float s = UiScale();
	const float StartX = 108.f * s;
	float Pitch = 66.f * s, W = 62.f * s;
	// The tray is left-anchored and grows rightward across the full top row (the run panel
	// now sits below the cards, not beside them). If the full tray (every card + the shovel
	// slot) would run off the right edge, squeeze the pitch/width so the last slot stops a
	// hair short of it — the tray stays on-screen at any aspect.
	const int32 Slots = PrismData::CardUnits().Num() + 2;   // + shovel + glove
	const float RightLimit = ViewSize.X - 8.f * s;
	const float NaturalRight = StartX + (Slots - 1) * Pitch + W;
	if (NaturalRight > RightLimit && RightLimit > StartX + W)
	{
		const float f = (RightLimit - StartX) / (NaturalRight - StartX);
		Pitch *= f;
		W *= f;
	}
	const float X = StartX + Index * Pitch;
	return FBox2D(FVector2D(X, 8 * s), FVector2D(X + W, 112 * s));
}

FBox2D APrismDirector::MenuButtonRect(int32 Index) const
{
	const float s = UiScale();
	// a campaign end screen carries the crest row / defeat debrief above its buttons, so they sit lower
	const bool bCampEnd = (Phase == EPhase::Won || Phase == EPhase::Lost) && CampaignLevel >= 0;
	const FVector2D C(ViewSize.X * 0.5f, ViewSize.Y * 0.5f + Index * 70.f * s + ((bCampEnd && Index >= 1) ? 76.f * s : 0.f));
	return FBox2D(C - FVector2D(170 * s, 28 * s), C + FVector2D(170 * s, 28 * s));
}

TArray<int32> APrismDirector::BookRows(int32 Tab)
{
	// Codex indices: the pair recipes, then the triads (PrismData::CodexCount)
	TArray<int32> Out;
	for (int32 i = 0; i < PrismData::CodexCount(); ++i)
		if (BookTabOf(i) == Tab) Out.Add(i);
	return Out;
}

int32 APrismDirector::BookTabOf(int32 RecipeIdx)
{
	// tabs follow the result's tier: 1 Fusions, 2 Apex, 3 Ultimate (no recipe yields a tier-0 card unit)
	if (RecipeIdx < 0 || RecipeIdx >= PrismData::CodexCount()) return 0;
	return FMath::Clamp(PrismData::Tier(PrismData::CodexResult(RecipeIdx)) - 1, 0, BookTabs - 1);
}

int32 APrismDirector::BookPages(int32 Tab)
{
	return FMath::Max(1, (BookRows(Tab).Num() + BookPageRows - 1) / BookPageRows);
}

void APrismDirector::BookPageTurn(int32 Dir)
{
	if (bBookMurk || bBookKeeps) return;   // the bestiary and the ledger each fit one page
	const int32 Pages = BookPages(BookTab);
	const int32 Next = FMath::Clamp(BookPage + Dir, 0, Pages - 1);
	if (Next == BookPage) { Sfx(ESfx::Error, 0.3f); return; }
	BookPage = Next;
	BookSel = -1;
	Sfx(ESfx::Click, 0.6f, 1.15f);
}

FBox2D APrismDirector::BookPageArrowRect(int32 Dir) const
{
	// two small pills in the footer strip under the index column (the last index row ends 29 above the rim)
	const float s = UiScale();
	const FBox2D P = BookPanelRect();
	const FVector2D C(P.Min.X + (Dir < 0 ? 64.f : 280.f) * s, P.Max.Y - 15 * s);
	return FBox2D(C - FVector2D(26 * s, 10 * s), C + FVector2D(26 * s, 10 * s));
}

FBox2D APrismDirector::BookModeRect(int32 Pill) const
{
	// "Recipes | Murk" pills in the header, right of the title
	const float s = UiScale();
	const FBox2D P = BookPanelRect();
	const FVector2D Min(P.Min.X + 360 * s + Pill * 92 * s, P.Min.Y + 24 * s);
	return FBox2D(Min, Min + FVector2D(86 * s, 24 * s));
}

void APrismDirector::BookToggleMurk()
{
	BookSetMode((BookMode() + 1) % 3);   // recipes, then the Murk, then the Keepsakes, then back
}

void APrismDirector::BookSetMode(int32 NewMode)
{
	bBookMurk = NewMode == 1;
	bBookKeeps = NewMode == 2;
	MurkSel = -1;
	KeepSel = -1;
	Sfx(ESfx::Click, 0.6f, NewMode == 0 ? 1.1f : (NewMode == 1 ? 0.9f : 1.f));
}

int32 APrismDirector::KeepFeatured() const
{
	return PrismData::Keepsakes().IsValidIndex(KeepSel) ? KeepSel : 0;
}

int32 APrismDirector::MurkFeatured() const
{
	if (MurkSel >= 0 && MurkSel < (int32)EEnemy::Count) return MurkSel;
	for (int32 e = 0; e < (int32)EEnemy::Count; ++e) if (MurkIsSeen(e)) return e;
	return 0;
}

void APrismDirector::NoteMurkSeen(EEnemy Type)
{
	const int32 E = (int32)Type;
	if (E < 0 || E >= 64 || MurkIsSeen(E)) return;
	if (bTestRun || bAutomated) return;   // test runs never touch the saved bestiary
	MurkSeen |= 1ull << E;
	SaveMeta();
}

FBox2D APrismDirector::BookPanelRect() const
{
	const float s = UiScale();
	const FVector2D C(ViewSize.X * 0.5f, ViewSize.Y * 0.5f);
	return FBox2D(C - FVector2D(450 * s, 280 * s), C + FVector2D(450 * s, 280 * s));
}

FBox2D APrismDirector::BookTabRect(int32 Tab) const
{
	// three pills across the 300-wide index column, under the title
	const float s = UiScale();
	const FVector2D Min = BookPanelRect().Min + FVector2D(34 * s + Tab * 102 * s, 58 * s);
	return FBox2D(Min, Min + FVector2D(96 * s, 24 * s));
}

static_assert((int32)EEnemy::Count <= 64, "the Murk bestiary keeps one bit per EEnemy in a uint64");

FBox2D APrismDirector::BookRowRect(int32 Slot) const
{
	const float s = UiScale();
	const int32 Col = Slot / BookRowsPerCol, Row = Slot % BookRowsPerCol;
	const FVector2D Min = BookPanelRect().Min + FVector2D(34 * s + Col * 150 * s - 2 * s, 94 * s + Row * 23 * s);
	return FBox2D(Min, Min + FVector2D(146 * s, 23 * s));
}

int32 APrismDirector::BookFeatured() const
{
	// the featured entry stays on the page shown
	const TArray<int32> OnTab = BookRows(BookTab);
	const int32 First = BookPage * BookPageRows, Last = FMath::Min(OnTab.Num(), First + BookPageRows);
	auto OnPage = [&](int32 Idx) { const int32 At = OnTab.Find(Idx); return At >= First && At < Last; };
	if (OnPage(BookSel)) return BookSel;
	if (OnPage(NewlyDiscovered)) return NewlyDiscovered;
	return OnTab.IsValidIndex(First) ? OnTab[First] : (OnTab.Num() > 0 ? OnTab[0] : 0);
}

bool APrismDirector::HandleBookClick(const FVector2D& Screen)
{
	for (int32 m = 0; m < 3; ++m)
		if (BookModeRect(m).IsInside(Screen))
		{
			if (m != BookMode()) BookSetMode(m);
			else Sfx(ESfx::Click, 0.5f, 1.1f);
			return true;
		}
	if (bBookKeeps)
	{
		// the ledger: every Keepsake on one page, in the index's two columns
		for (int32 Slot = 0; Slot < PrismData::Keepsakes().Num(); ++Slot)
			if (BookRowRect(Slot).IsInside(Screen)) { KeepSel = Slot; Sfx(ESfx::Click, 0.5f, 1.2f); return true; }
	}
	else if (bBookMurk)
	{
		for (int32 Slot = 0; Slot < (int32)EEnemy::Count; ++Slot)
			if (BookRowRect(Slot).IsInside(Screen)) { MurkSel = Slot; Sfx(ESfx::Click, 0.5f, 1.2f); return true; }
	}
	else
	{
		for (int32 t = 0; t < BookTabs; ++t)
			if (BookTabRect(t).IsInside(Screen))
			{
				if (t != BookTab) { BookTab = t; BookSel = -1; BookPage = 0; }
				Sfx(ESfx::Click, 0.6f, 1.1f);
				return true;
			}
		for (int32 Dir = -1; Dir <= 1; Dir += 2)
			if (BookPages(BookTab) > 1 && BookPageArrowRect(Dir).IsInside(Screen)) { BookPageTurn(Dir); return true; }
		const TArray<int32> OnTab = BookRows(BookTab);
		for (int32 Slot = 0; Slot < BookPageRows; ++Slot)
		{
			const int32 At = BookPage * BookPageRows + Slot;
			if (OnTab.IsValidIndex(At) && BookRowRect(Slot).IsInside(Screen)) { BookSel = OnTab[At]; Sfx(ESfx::Click, 0.5f, 1.2f); return true; }
		}
	}
	if (BookPanelRect().IsInside(Screen)) return true;   // a click on the page itself keeps the book open
	bBook = false;
	Sfx(ESfx::Click, 0.6f);
	return false;
}

void APrismDirector::BookTurn(int32 Dir)
{
	if (bBookMurk || bBookKeeps) { BookStep(Dir * BookRowsPerCol); return; }   // the bestiary and the ledger have no tabs: Left/Right jump a column
	BookTab = (BookTab + Dir + BookTabs) % BookTabs;
	BookSel = -1;
	BookPage = 0;
	Sfx(ESfx::Click, 0.6f, 1.1f);
}

void APrismDirector::BookStep(int32 Dir)
{
	if (bBookMurk)
	{
		const int32 N = (int32)EEnemy::Count;
		MurkSel = ((MurkFeatured() + Dir) % N + N) % N;
		Sfx(ESfx::Click, 0.5f, 1.2f);
		return;
	}
	if (bBookKeeps)
	{
		const int32 N = FMath::Max(1, PrismData::Keepsakes().Num());
		KeepSel = ((KeepFeatured() + Dir) % N + N) % N;
		Sfx(ESfx::Click, 0.5f, 1.2f);
		return;
	}
	const TArray<int32> OnTab = BookRows(BookTab);
	if (OnTab.Num() == 0) return;
	const int32 At = FMath::Max(0, OnTab.Find(BookFeatured()));
	const int32 Next = (At + Dir + OnTab.Num()) % OnTab.Num();
	BookSel = OnTab[Next];
	BookPage = Next / BookPageRows;   // stepping past the page edge turns the page
	Sfx(ESfx::Click, 0.5f, 1.2f);
}

FBox2D APrismDirector::HelpPanelRect() const
{
	const float s = UiScale();
	const FVector2D C(ViewSize.X * 0.5f, ViewSize.Y * 0.5f + 8 * s);
	return FBox2D(C - FVector2D(500 * s, 280 * s), C + FVector2D(500 * s, 280 * s));
}

FBox2D APrismDirector::HelpArrowRect(int32 Dir) const
{
	const float s = UiScale();
	const FBox2D P = HelpPanelRect();
	const FVector2D C(Dir < 0 ? P.Min.X + 46 * s : P.Max.X - 46 * s, P.Max.Y - 30 * s);
	return FBox2D(C - FVector2D(30 * s, 17 * s), C + FVector2D(30 * s, 17 * s));
}

// ---- title layout: three main buttons, then pill rows of four (the last row centred), badges on the right.
// Row 0: Campaign | Modes | Daily | Field        (where to play)
// Row 1: Difficulty | Mutator | Facet Shop | High scores   (how to play it)
// Row 2:        How to play | Graphics
FBox2D APrismDirector::TitleButtonRect(int32 Index) const
{
	const float s = UiScale();
	const FVector2D C(ViewSize.X * 0.5f, ViewSize.Y * 0.5f - 18 * s + Index * 62 * s);
	return FBox2D(C - FVector2D(170 * s, 28 * s), C + FVector2D(170 * s, 28 * s));
}

float APrismDirector::TitleRowY(int32 Row) const
{
	// 36 below the buttons clears their gilded backing (18 padding) plus the pill's own half-height
	const float s = UiScale();
	return float(TitleButtonRect(2).Max.Y) + 36 * s + Row * 42 * s;
}

FBox2D APrismDirector::TitlePillRect(int32 Row, int32 Col) const
{
	const float s = UiScale();
	const int32 Gc = Row == 2 ? Col + 1 : Col;   // the two-pill last row sits in the middle columns
	const FVector2D C(ViewSize.X * 0.5f + (Gc - 1.5f) * 224 * s, TitleRowY(Row));
	return FBox2D(C - FVector2D(108 * s, 15 * s), C + FVector2D(108 * s, 15 * s));
}

FBox2D APrismDirector::TitleShopRect() const { return TitlePillRect(1, 2); }

FBox2D APrismDirector::TitleBadgeRect(int32 Slot) const
{
	// right of the main buttons' backing, one badge per button row from the top
	const float s = UiScale();
	const float Cy = float(TitleButtonRect(FMath::Clamp(Slot, 0, 2)).GetCenter().Y);
	const float X0 = ViewSize.X * 0.5f + 206 * s;
	return FBox2D(FVector2D(X0, Cy - 14 * s), FVector2D(X0 + 236 * s, Cy + 14 * s));
}

FBox2D APrismDirector::HelpButtonRect() const { return TitlePillRect(2, 0); }

FBox2D APrismDirector::ScoresButtonRect() const { return TitlePillRect(1, 3); }

FBox2D APrismDirector::GraphicsButtonRect() const { return TitlePillRect(2, 1); }

// Phase 4: the free outer slots of the centred last row (Col -1 and 2 land on grid columns 0 and 3)
FBox2D APrismDirector::GeodeButtonRect() const { return TitlePillRect(2, -1); }

FBox2D APrismDirector::WardrobeButtonRect() const { return TitlePillRect(2, 2); }

FBox2D APrismDirector::GraphicsPanelRect() const
{
	const float s = UiScale();
	const FVector2D C(ViewSize.X * 0.5f, ViewSize.Y * 0.5f + 8 * s);
	return FBox2D(C - FVector2D(310 * s, 206 * s), C + FVector2D(310 * s, 206 * s));
}

FBox2D APrismDirector::GraphicsOptionRect(int32 Level) const
{
	// Ultra on top, Low at the bottom
	const float s = UiScale();
	const FBox2D P = GraphicsPanelRect();
	const int32 Row = GfxUltra - FMath::Clamp(Level, GfxLow, GfxUltra);
	const float Y0 = float(P.Min.Y) + 92 * s + Row * 84 * s;
	return FBox2D(FVector2D(P.Min.X + 28 * s, Y0), FVector2D(P.Max.X - 28 * s, Y0 + 74 * s));
}

void APrismDirector::ToggleGraphics()
{
	// in a run the picker is only opened from the pause menu's Options row; its close keys still close it here
	if (Phase != EPhase::Title) { if (bGraphics) { bGraphics = false; Sfx(ESfx::Click, 0.8f, 0.9f); } return; }
	CloseTitleOverlays(&bGraphics);
	bGraphics = !bGraphics;
	Sfx(ESfx::Click, 0.8f, bGraphics ? 1.15f : 0.9f);
}

FBox2D APrismDirector::OptionsTabRect(int32 Tab) const
{
	// either side of the panel title, like the high-score tabs: Graphics on the left, Comfort on the right
	const float s = UiScale();
	const FBox2D P = GraphicsPanelRect();
	const float Cy = float(P.Min.Y) + 40 * s, Left = Tab == 0 ? float(P.Min.X) + 34 * s : float(P.Max.X) - 146 * s;
	return FBox2D(FVector2D(Left, Cy - 13 * s), FVector2D(Left + 112 * s, Cy + 13 * s));
}

FBox2D APrismDirector::ComfortRowRect(int32 Row) const
{
	const float s = UiScale();
	const FBox2D P = GraphicsPanelRect();
	const float Y0 = float(P.Min.Y) + 92 * s + FMath::Clamp(Row, 0, ComfortRows - 1) * 68 * s;
	return FBox2D(FVector2D(P.Min.X + 28 * s, Y0), FVector2D(P.Max.X - 28 * s, Y0 + 58 * s));
}

FBox2D APrismDirector::ComfortOptionRect(int32 Row, int32 Opt) const
{
	// the right half of the row holds its choices as equal segmented pills
	const float s = UiScale();
	const FBox2D R = ComfortRowRect(Row);
	const int32 N = ComfortChoices(Row);
	const float X0 = float(R.Min.X) + float(R.GetSize().X) * 0.47f, X1 = float(R.Max.X) - 16 * s;
	const float Pw = (X1 - X0) / N, Cy = float(R.GetCenter().Y);
	const float Px = X0 + FMath::Clamp(Opt, 0, N - 1) * Pw;
	return FBox2D(FVector2D(Px + 3 * s, Cy - 16 * s), FVector2D(Px + Pw - 3 * s, Cy + 16 * s));
}

void APrismDirector::SetOptionsTab(int32 Tab)
{
	OptionsTab = FMath::Clamp(Tab, 0, 1);
	Sfx(ESfx::Click, 0.7f, OptionsTab == 1 ? 1.1f : 1.f);
}

int32 APrismDirector::ComfortValue(int32 Row) const
{
	switch (Row)
	{
	case 0: return TextSizeIdx;
	case 1: return ShakeMode;
	case 2: return FlashMode;
	default: return bColourSafe ? 1 : 0;
	}
}

void APrismDirector::SetComfort(int32 Row, int32 Opt)
{
	const int32 V = FMath::Clamp(Opt, 0, ComfortChoices(Row) - 1);
	switch (Row)
	{
	case 0: TextSizeIdx = V; break;
	case 1: ShakeMode = V; break;
	case 2: FlashMode = V; break;
	default: bColourSafe = V == 1; break;
	}
	Sfx(ESfx::Click, 0.7f, 1.05f + 0.08f * V);
	SaveToggles();
}

FBox2D APrismDirector::ScoresPanelRect() const
{
	const float s = UiScale();
	const FVector2D C(ViewSize.X * 0.5f, ViewSize.Y * 0.5f + 8 * s);
	return FBox2D(C - FVector2D(330 * s, 236 * s), C + FVector2D(330 * s, 236 * s));
}

FBox2D APrismDirector::ScoresTabRect(int32 Tab) const
{
	// either side of the panel title: Classic on the left, Frontier on the right
	const float s = UiScale();
	const FBox2D P = ScoresPanelRect();
	const float Cy = float(P.Min.Y) + 40 * s, Left = Tab == 0 ? float(P.Min.X) + 34 * s : float(P.Max.X) - 146 * s;
	return FBox2D(FVector2D(Left, Cy - 13 * s), FVector2D(Left + 112 * s, Cy + 13 * s));
}

void APrismDirector::ToggleScores()
{
	if (Phase != EPhase::Title) return;
	CloseTitleOverlays(&bScores);
	bScores = !bScores;
	if (bScores) bScoresFrontier = bFrontier;   // opens on the table of the field the toggle is set to
	Sfx(ESfx::Click, 0.8f, bScores ? 1.15f : 0.9f);
}

FBox2D APrismDirector::DifficultyButtonRect() const { return TitlePillRect(1, 0); }

FBox2D APrismDirector::DifficultyPanelRect() const
{
	const float s = UiScale();
	const FVector2D C(ViewSize.X * 0.5f, ViewSize.Y * 0.5f + 8 * s);
	return FBox2D(C - FVector2D(330 * s, 212 * s), C + FVector2D(330 * s, 212 * s));
}

FBox2D APrismDirector::DifficultyOptionRect(EDifficulty D) const
{
	// Glimmer (Easy) on top, Blackglass (Merciless) at the bottom
	const float s = UiScale();
	const FBox2D P = DifficultyPanelRect();
	const int32 Row = FMath::Clamp((int32)D, 0, (int32)EDifficulty::Count - 1);
	const float Y0 = float(P.Min.Y) + 78 * s + Row * 86 * s;
	return FBox2D(FVector2D(P.Min.X + 28 * s, Y0), FVector2D(P.Max.X - 28 * s, Y0 + 76 * s));
}

void APrismDirector::ToggleDifficulty()
{
	if (Phase != EPhase::Title) return;
	CloseTitleOverlays(&bDifficulty);
	bDifficulty = !bDifficulty;
	Sfx(ESfx::Click, 0.8f, bDifficulty ? 1.15f : 0.9f);
}

static FString MutatorFile();   // defined with the other save-file helpers below

FBox2D APrismDirector::MutatorButtonRect() const { return TitlePillRect(1, 1); }

FBox2D APrismDirector::DailyButtonRect() const { return TitlePillRect(0, 2); }

void APrismDirector::CycleMutator()
{
	// Cycles in place on the title screen - no panel, mirroring a toggle. Wraps round.
	if (Phase != EPhase::Title) return;
	CurMutator = (EMutator)(((int32)CurMutator + 1) % (int32)EMutator::Count);
	Sfx(ESfx::Click, 0.8f, 1.1f);
	if (CanWriteSaves()) PrismSave::Write(PrismData::Mutator(CurMutator).Name, MutatorFile());
}

FBox2D APrismDirector::FieldButtonRect() const { return TitlePillRect(0, 3); }

void APrismDirector::CycleField()
{
	// Classic <-> Frontier on the title screen. Only flips the flag; the width is applied (and the
	// board re-laid) at run start in StartMode, so the title board and its demo stay at Classic width
	// while the choice is pending. Puzzles always force Classic regardless of this.
	if (Phase != EPhase::Title) return;
	bFrontier = !bFrontier;
	Sfx(ESfx::Click, 0.8f, bFrontier ? 1.15f : 0.9f);
}

// ---- daily seeded challenge: one fixed mutator per calendar day, same for every launch that day ----
int32 APrismDirector::DailySeedToday() const
{
	// A stable integer from the local calendar date. "--daily-date YYYYMMDD" pins it so a
	// screenshot taken on any day reproduces a known challenge; otherwise it is today's date.
	if (bDailyRun && DailyRunSeed > 0) return DailyRunSeed;   // a run that crosses midnight keeps the day it started on
	if (DailyDateOverride > 0) return DailyDateOverride;      // the pinned date stands in for the clock (screenshots, self-test)
	const FDateTime D = FDateTime::Now();
	return D.GetYear() * 10000 + D.GetMonth() * 100 + D.GetDay();
}

EMutator APrismDirector::DailyMutator() const
{
	// Spread the three real mutators (Swarm/Juggernaut/Blitz) across days with a cheap
	// integer hash so consecutive dates do not just march through them in order. Never
	// None: a daily always carries a twist. The mapping is pure, so it is deterministic.
	const uint32 H = (uint32)DailySeedToday() * 2654435761u;   // Knuth multiplicative hash
	const int32 Pick = 1 + (int32)(H % 3u);                    // 1..3 == Swarm/Juggernaut/Blitz
	return (EMutator)Pick;
}

FString APrismDirector::DailyDateLabel() const
{
	static const TCHAR* Mon[] = { TEXT("Jan"), TEXT("Feb"), TEXT("Mar"), TEXT("Apr"), TEXT("May"), TEXT("Jun"),
		TEXT("Jul"), TEXT("Aug"), TEXT("Sep"), TEXT("Oct"), TEXT("Nov"), TEXT("Dec") };
	const int32 Seed = DailySeedToday();
	const int32 M = (Seed / 100) % 100, Day = Seed % 100;
	const int32 Mi = FMath::Clamp(M - 1, 0, 11);
	return FString::Printf(TEXT("%s %d"), Mon[Mi], Day);
}

void APrismDirector::StartDaily(int32 ForceSeed)
{
	// A Standard run locked to today's seeded mutator at Normal difficulty, so the day's
	// challenge is identical for everyone. StartMode clears bDailyRun (it calls ClearRun);
	// we re-arm it right after, then ActiveMut/ActiveDiff read the seeded twist for this run.
	// The player's saved Mutator/Difficulty choices are never touched.
	if (Phase != EPhase::Title) return;
	// a restart passes the run's own day, so a retry after midnight replays that day's challenge;
	// a fresh launch from the title passes nothing and reads the live date (bDailyRun is still false here)
	const int32 Seed = ForceSeed > 0 ? ForceSeed : DailySeedToday();
	const FDailyPlan Plan = DailyPlanFor(Seed);   // the day's board, six cards and guest foe
	bNoBoon = true;   // the Daily never takes the Geode boon
	const bool bWasFrontier = bFrontier;
	const int32 WasBoard = BoardOverride;
	bFrontier = false;   // the Daily is always the standard field, so its waves and scores compare across players
	BoardOverride = (int32)Plan.Board;
	StartMode(EMode::Standard);
	BoardOverride = WasBoard;
	bFrontier = bWasFrontier;
	bNoBoon = false;
	DailyRunSeed = Seed;
	bDailyRun = true;
	DailyLoadout = Plan.Loadout;
	DailyFoe = Plan.Foe;
	DailyRng.Initialize(DailyRunSeed);   // no wave is drawn before this: the first one waits FirstWaveDelay
	Say(FString::Printf(TEXT("Daily %s: %s, %s, guest %s"), *DailyDateLabel(), *PrismData::Board(Plan.Board).Name,
		*PrismData::Mutator(DailyMutator()).Name, Plan.Foe != EEnemy::Count ? *PrismData::Enemy(Plan.Foe).Name : TEXT("none")),
		4.f, FLinearColor(0.98f, 0.82f, 0.35f));
}

FString APrismDirector::DailyPillLabel() const
{
	// the title pill: the day and its seeded board (the pill is narrow; the rest is on its hover line)
	return FString::Printf(TEXT("Daily %s: %s"), *DailyDateLabel(), *PrismData::Board(DailyPlanFor(DailySeedToday()).Board).Name);
}

FString APrismDirector::DailyPlanLine() const
{
	// the day's twist and guest foe, then the streak still alive and the best Daily score
	const FDailyPlan Plan = DailyPlanFor(DailySeedToday());
	FString S = FString::Printf(TEXT("%s twist, guest %s"), *PrismData::Mutator(DailyMutator()).Name,
		Plan.Foe != EEnemy::Count ? *PrismData::Enemy(Plan.Foe).Name : TEXT("none"));
	FMeta M; M.DailyLast = DailyLast; M.DailyStreak = DailyStreak;
	const int32 Streak = PrismData::DailyStreakNow(M, DailySeedToday());
	S += Streak > 0 ? FString::Printf(TEXT("  -  streak %d"), Streak) : FString(TEXT("  -  no streak yet"));
	if (DailyBest > 0) S += FString::Printf(TEXT("  -  best %s"), *FText::AsNumber(DailyBest).ToString());
	return S;
}

int32 APrismDirector::DailyEnded(bool bWon, int32 Points)
{
	// a Daily's score keeps its best; a won Daily pays 8 Facets plus 1 per streak day (up to +7), once a day,
	// and a streak of 3, 7, 14 or 30 days adds a Geode nodule
	LastDailyAward = 0;
	const int32 Day = DailyRunSeed > 0 ? DailyRunSeed : DailySeedToday();
	if (Points > DailyBest) { DailyBest = Points; DailyBestDate = Day; }
	if (!bWon) return 0;
	FMeta M;
	M.DailyLast = DailyLast; M.DailyStreak = DailyStreak; M.DailyPeak = DailyPeak; M.Geode = Geode;
	bool bMilestone = false;
	const int32 Pay = PrismData::DailyWin(M, Day, bMilestone);
	DailyLast = M.DailyLast; DailyStreak = M.DailyStreak; DailyPeak = M.DailyPeak; Geode = M.Geode;
	Records.DailyWins++;
	if (Pay <= 0) return 0;   // the same day won again pays nothing more
	Facets += Pay;
	LastDailyAward = Pay;
	Toast(FString::Printf(TEXT("Daily won: +%d Facets, streak %d%s"), Pay, DailyStreak, bMilestone ? TEXT(", a Geode nodule") : TEXT("")),
		FLinearColor(0.98f, 0.82f, 0.35f));
	return Pay;
}

// ---- the Keepsakes ledger (batch C)
FKeepRun APrismDirector::KeepRunNow() const
{
	FKeepRun K;
	K.bEnded = Phase == EPhase::Won || Phase == EPhase::Lost;
	K.bWon = Phase == EPhase::Won;
	K.Mode = (uint8)Mode;
	K.Level = CampaignLevel;
	K.bDaily = bDailyRun;
	K.bFrontier = FieldCols > PrismConst::Cols && CampaignLevel < 0;   // the field the run was laid out on, as RecordScore ranks it
	K.bBoon = bRetryBoon;
	K.Watch = SurvWatch;
	K.Wave = Wave;
	for (int32 r = 0; r < Rows; ++r) K.Pylons += Pylon[r] ? 0 : 1;   // a pylon that fired is spent
	K.Diff = (uint8)CurDifficulty;
	K.C = CrestRunNow();
	return K;
}

void APrismDirector::FoldRunRecords(const FKeepRun& K)
{
	static_assert((int32)EMode::Survival == 4 && (int32)EMode::Trial == 5, "FRecords::Wins and the Keepsake rules read EMode by index");
	if (!K.bEnded) return;
	Records.Runs++;
	if (K.bWon && K.Mode < FRecords::Modes) Records.Wins[K.Mode]++;
	for (int32 i = 0; i < (int32)EEnemy::Count; ++i) Records.Kills[i] += RunKillsBy[i];
	for (int32 i = 0; i < 4; ++i) Records.Fuse[i] += RunFuseTier[i];
	Records.Motes += MotesCollected;
	Records.Glow += RunGlowGained;
	Records.Pylons += K.Pylons;
	Records.PlaySeconds += FMath::Max(0, FMath::RoundToInt(K.C.RunTime));
	Records.BestCombo = FMath::Max(Records.BestCombo, K.C.PeakCombo);
}

int32 APrismDirector::CheckKeepsakes(const FKeepRun& K, TArray<FString>* OutNew)
{
	// each Keepsake is earned once and pays its Facets once; several at once share one line
	const FFeatInputs In = FeatInputs();
	int32 Paid = 0;
	TArray<FString> Names;
	for (const FKeepDef& D : PrismData::Keepsakes())
	{
		if (Keeps.Contains(D.Id) || !D.Met(Records, In, K)) continue;
		Keeps.Add(D.Id);
		Paid += D.Reward;
		Names.Add(D.Name);
		if (OutNew) OutNew->Add(D.Id);
	}
	if (Paid <= 0) return 0;
	Facets += Paid;
	LastKeepNew.Append(Names); LastKeepPaid += Paid;   // the end screen lists them (banners draw only mid-run)
	Toast(Names.Num() == 1 ? FString::Printf(TEXT("Keepsake: %s (+%d Facets)"), *Names[0], Paid)
		: FString::Printf(TEXT("%d Keepsakes: %s (+%d Facets)"), Names.Num(), *FString::Join(Names, TEXT(", ")), Paid),
		FLinearColor(1.f, 0.9f, 0.55f));
	return Paid;
}

void APrismDirector::Toast(const FString& Text, const FLinearColor& Color)
{
	// a key-moment line (Pri 2): a later everyday callout parks it rather than wiping it, and a second
	// toast in the same moment (a Daily payout, then a Keepsake) parks the first, so each one is seen
	if (BannerLeft > 0.f && BannerPri >= 2 && ParkedLeft <= 0.f)
	{
		ParkedBanner = Banner; ParkedLeft = BannerLeft; ParkedColor = BannerColor; ParkedPri = BannerPri;
		Banner = Text; BannerLeft = 4.f; BannerColor = Color; BannerPri = 2;
		return;
	}
	Say(Text, 4.f, Color, 2);
}

// ---- puzzle mode: picker rects mirror the difficulty picker so the two overlays feel the same ----
FBox2D APrismDirector::PuzzlePanelRect() const
{
	const float s = UiScale();
	const FVector2D C(ViewSize.X * 0.5f, ViewSize.Y * 0.5f + 8 * s);
	return FBox2D(C - FVector2D(330 * s, 212 * s), C + FVector2D(330 * s, 212 * s));
}

FBox2D APrismDirector::PuzzleOptionRect(int32 Slot) const
{
	// one visible row per slot, top to bottom; the slot shows PuzzleOrder()[PuzzleScroll + Slot].
	// A slot past the visible window or past the list is an empty box, so nothing hits it.
	const float s = UiScale();
	const FBox2D P = PuzzlePanelRect();
	if (Slot < 0 || Slot >= PuzzleRowsVisible || PuzzleScroll + Slot >= PrismData::PuzzleOrder().Num())
		return FBox2D(FVector2D::ZeroVector, FVector2D::ZeroVector);
	const float Y0 = float(P.Min.Y) + 78 * s + Slot * 92 * s;
	return FBox2D(FVector2D(P.Min.X + 28 * s, Y0), FVector2D(P.Max.X - 54 * s, Y0 + 82 * s));
}

int32 APrismDirector::PuzzleMaxScroll() const
{
	return FMath::Max(0, PrismData::PuzzleOrder().Num() - PuzzleRowsVisible);
}

void APrismDirector::ScrollPuzzles(int32 Steps)
{
	if (!bPuzzle) return;
	PuzzleScroll = FMath::Clamp(PuzzleScroll + Steps, 0, PuzzleMaxScroll());
}

void APrismDirector::TogglePuzzle()
{
	if (Phase != EPhase::Title) return;
	CloseTitleOverlays(&bPuzzle);
	bPuzzle = !bPuzzle;
	PuzzleScroll = 0;
	Sfx(ESfx::Click, 0.8f, bPuzzle ? 1.15f : 0.9f);
}

// ---- the Modes hub: one panel (the Campaign map's geometry) with Vigil / Trials / Curios / Riddles tabs ----
FBox2D APrismDirector::ModesButtonRect() const { return TitlePillRect(0, 1); }

FBox2D APrismDirector::ModesPanelRect() const { return CampaignPanelRect(); }

FBox2D APrismDirector::ModesTabRect(int32 Tab) const
{
	const float s = UiScale();
	const FBox2D P = ModesPanelRect();
	const FVector2D C(ViewSize.X * 0.5f + (Tab - 1.5f) * 176 * s, float(P.Min.Y) + 98 * s);
	return FBox2D(C - FVector2D(82 * s, 16 * s), C + FVector2D(82 * s, 16 * s));
}

void APrismDirector::ModesItems(TArray<int32>& Out) const
{
	Out.Reset();
	if (ModesTab == EModesTab::Riddles)
	{
		Out = PrismData::PuzzleOrder();   // world by world
		return;
	}
	if (ModesTab != EModesTab::Trials && ModesTab != EModesTab::Curios) return;
	const ETrialKind Want = ModesTab == EModesTab::Trials ? ETrialKind::Challenge : ETrialKind::Curio;
	const TArray<FTrialDef>& All = PrismData::Trials();
	for (int32 i = 0; i < All.Num(); ++i)
		if (All[i].Kind == Want) Out.Add(i);
}

int32 APrismDirector::ModesCols() const
{
	switch (ModesTab)
	{
	case EModesTab::Trials:  return 5;
	case EModesTab::Curios:  return 4;
	case EModesTab::Riddles: return 3;
	default:                 return 0;
	}
}

int32 APrismDirector::ModesRowsVisible() const { return (ModesTab == EModesTab::Trials || ModesTab == EModesTab::Riddles) ? 2 : (ModesCols() > 0 ? 1 : 0); }

int32 APrismDirector::ModesMaxScroll() const
{
	const int32 NC = ModesCols(), Vis = ModesRowsVisible();
	if (NC <= 0 || Vis <= 0) return 0;
	TArray<int32> Items;
	ModesItems(Items);
	return FMath::Max(0, (Items.Num() + NC - 1) / NC - Vis);
}

FBox2D APrismDirector::ModesTileRect(int32 Slot) const
{
	const int32 NC = ModesCols(), Vis = ModesRowsVisible();
	if (NC <= 0 || Slot < 0 || Slot >= NC * Vis) return FBox2D(FVector2D::ZeroVector, FVector2D::ZeroVector);
	const float s = UiScale();
	const FBox2D P = ModesPanelRect();
	const float Gap = 12 * s;
	const float X0 = float(P.Min.X) + 28 * s;
	const float X1 = float(P.Max.X) - 28 * s - (ModesMaxScroll() > 0 ? 18 * s : 0.f);   // a gutter for the scroll thumb
	const float Y0 = float(P.Min.Y) + 128 * s;
	const float Th = ModesRowsVisible() > 1 ? 120 * s : 250 * s;   // two short rows (Trials, Riddles) or one tall
	const float Tw = (X1 - X0 - (NC - 1) * Gap) / NC;
	const int32 Row = Slot / NC, Col = Slot % NC;
	const float X = X0 + Col * (Tw + Gap), Y = Y0 + Row * (Th + 10 * s);
	return FBox2D(FVector2D(X, Y), FVector2D(X + Tw, Y + Th));
}

FBox2D APrismDirector::ModesScrollTrackRect() const
{
	const float s = UiScale();
	const FBox2D P = ModesPanelRect();
	const int32 Vis = FMath::Max(1, ModesRowsVisible());
	const float Th = ModesRowsVisible() > 1 ? 120 * s : 250 * s;   // two short rows (Trials, Riddles) or one tall
	const float Y0 = float(P.Min.Y) + 128 * s;
	const float X1 = float(P.Max.X) - 28 * s;
	return FBox2D(FVector2D(X1 - 8 * s, Y0), FVector2D(X1, Y0 + Vis * Th + (Vis - 1) * 10 * s));
}

FBox2D APrismDirector::ModesVigilStartRect() const
{
	const float s = UiScale();
	const FVector2D C(ViewSize.X * 0.5f, float(ModesPanelRect().Max.Y) - 90 * s);
	return FBox2D(C - FVector2D(150 * s, 24 * s), C + FVector2D(150 * s, 24 * s));
}

void APrismDirector::ToggleModes()
{
	if (Phase != EPhase::Title) return;
	CloseTitleOverlays(&bModes);
	bModes = !bModes;
	ModesScroll = 0;
	Sfx(ESfx::Click, 0.8f, bModes ? 1.15f : 0.9f);
}

void APrismDirector::CycleModesTab(int32 Dir)
{
	if (!bModes || Dir == 0) return;
	const int32 N = (int32)EModesTab::Count;
	ModesTab = (EModesTab)((((int32)ModesTab + Dir) % N + N) % N);
	ModesScroll = 0;
	Sfx(ESfx::Click, 0.7f, 1.05f);
}

void APrismDirector::ScrollModes(int32 Steps)
{
	if (!bModes) return;
	ModesScroll = FMath::Clamp(ModesScroll + Steps, 0, ModesMaxScroll());
}

void APrismDirector::StartVigil()
{
	// the player's path into the Vigil: StartMode opens with the card pick, as from any other entry
	if (Phase != EPhase::Title) return;
	CloseTitleOverlays(nullptr);
	ModesScroll = 0;
	Sfx(ESfx::Click);
	StartMode(EMode::Survival);
}

bool APrismDirector::ActivateModesTile(int32 Slot)
{
	if (!bModes || Phase != EPhase::Title) return false;
	const int32 NC = ModesCols();
	if (NC <= 0 || Slot < 0 || Slot >= NC * ModesRowsVisible()) return false;
	TArray<int32> Items;
	ModesItems(Items);
	const int32 Idx = ModesScroll * NC + Slot;
	if (!Items.IsValidIndex(Idx)) return false;
	if (ModesTab == EModesTab::Riddles)
	{
		bModes = false;
		StartPuzzle(Items[Idx]);
		return true;
	}
	if (!TrialOpen(Items[Idx])) { Sfx(ESfx::Error); return false; }
	bModes = false;
	Sfx(ESfx::Click);
	StartTrial(Items[Idx]);
	return true;
}

bool APrismDirector::CardAllowed(int32 Index) const
{
	// a boss lock beats everything; a campaign level plays only the cards picked for it; a trial or puzzle only its authored loadout
	if (LockedCards.Contains(Index)) return false;
	if (CampaignLevel >= 0)
	{
		const FLevelDef* G = GoalLevel();   // a Lean stores level bars every producer card, picked or not
		if (G && PrismData::CardUnits().IsValidIndex(Index) && PrismData::GoalBarsUnit(*G, PrismData::CardUnits()[Index])) return false;
		return CampaignLoadout.Contains(Index);
	}
	if (bDailyRun && DailyLoadout.Num()) return DailyLoadout.Contains(Index);   // the Daily deals its seeded six cards
	if (Mode == EMode::Survival) return SurvLoadout.Contains(Index);   // the Vigil plays the six cards picked in the Respite
	if (const FTrialDef* T = CurTrial()) return T->Loadout.Num() == 0 || T->Loadout.Contains(Index);
	// quick play (Standard, Endless, Boss Rush, and so the Daily and Frontier runs) deals only the cards the campaign has earned
	if (Mode != EMode::Puzzle) return Mode == EMode::Trial || CardUnlocked(Index);
	if (!PrismData::Puzzles().IsValidIndex(PuzzleIndex)) return true;
	return PrismData::Puzzles()[PuzzleIndex].Loadout.Contains(Index);
}

bool APrismDirector::CardAwaitsCampaign(int32 Index) const
{
	// the quick-play branch of CardAllowed: the tray keeps every slot (so the number keys never move) and marks
	// a card the campaign has not handed out yet apart from a loadout gap or a boss lock
	if (bBelt || LockedCards.Contains(Index) || CampaignLevel >= 0 || CurTrial() || (bDailyRun && DailyLoadout.Num())) return false;
	if (Mode == EMode::Survival || Mode == EMode::Puzzle || Mode == EMode::Trial) return false;
	return PrismData::CardUnits().IsValidIndex(Index) && !CardUnlocked(Index);
}

bool APrismDirector::LockCandidate(int32 Index) const
{
	// a belt run has no loadout: only a card the Shardstream has actually dealt can be locked
	if (bBelt)
	{
		if (LockedCards.Contains(Index)) return false;
		for (const FBeltCard& B : Belt) if (B.Card == Index) return true;
		return false;
	}
	return CardAllowed(Index);
}

void APrismDirector::StartPuzzle(int32 Index)
{
	const TArray<FPuzzleDef>& All = PrismData::Puzzles();
	if (All.Num() == 0) return;
	PuzzleIndex = FMath::Clamp(Index, 0, All.Num() - 1);
	const FPuzzleDef& P = All[PuzzleIndex];

	ClearRun();
	// puzzles are authored for the standard single-screen board: force Classic width (unless a dev
	// "--wide" override pins it), re-lay the board, and drop any camera pan a prior Frontier run left
	FieldCols = WideOverride > 0 ? WideOverride : PrismConst::Cols;
	CampaignLevel = -1;
	CurBoard = P.Board;       // each riddle names its world; its hazards are that world's defaults
	SetupHazards();
	BuildField();
	CamPanX = 0.f; CamPanTarget = 0.f; CamLookTimer = 0.f;
	Mode = EMode::Puzzle;
	Phase = EPhase::Playing;
	LastRank = -1; LastPoints = 0; CloseTitleOverlays(nullptr);
	LastFacetAward = 0;
	for (int32 k = 0; k < PrismData::NumItems; ++k) ItemCharges[k] = 0;   // puzzles stay fair: no item charges
	Glow = P.StartGlow;
	TotalWaves = 0;                 // a puzzle has no wave counter; the goal is the whole script
	WaveTimer = 0.f;
	SinceWave = 0.f;
	CallableWave = -1;
	bFlagWarned = false;
	BossBreak = -1.f;
	SkyTimer = 4.f;
	ComboCount = 0; ComboTimer = 0.f; ComboShowLeft = 0.f; Pops.Reset(); ShakeAmt = 0.f;
	ShotsFired = 0; BoltHits = 0; Kills = 0; Fusions = 0; MotesCollected = 0; PeakCombo = 0; ComboScore = 0; LanesBreached = 0;

	// the authored board: units the player starts with in place
	for (const FPuzzlePlace& Pl : P.Preplaced)
		if (Pl.Row >= 0 && Pl.Row < Rows && Pl.Col >= 0 && Pl.Col < FieldCols)
			PlaceUnit(Pl.Row, Pl.Col, Pl.Unit);

	// the whole enemy script is queued up front; TickWaves drains Pending by Delay, and the
	// win check fires once Pending is empty and every enemy is gone (FieldClear()).
	Pending.Reset();
	for (const FPuzzleSpawn& Sp : P.Script)
	{
		FPendingSpawn Q;
		Q.Type = Sp.Type;
		Q.Row = FMath::Clamp(Sp.Row, 0, Rows - 1);
		Q.Delay = Sp.Delay;
		Pending.Add(Q);
	}
	PuzzleScriptCount = Pending.Num();

	Sfx(ESfx::Horn, 0.7f);
	Say(FString::Printf(TEXT("%s - %s"), *P.Name, *P.Goal), 4.f, P.Tint);
}

// ---- campaign: a map of worlds (one board rule each), a card picker per level, cards unlocked as levels fall ----
static FString CampaignFile() { return PrismSave::Path(TEXT("Campaign.txt")); }

void APrismDirector::LoadCampaign()
{
	CampaignCleared = 0;
	if (bTestRun) return;
	FString Txt;
	// Meta.txt's "campaign=" line (LoadMeta) can raise this: it is written in the same save as a clear's Facets
	if (!PrismSave::Load(CampaignFile(), Txt, [](const FString& T) { return T.TrimStartAndEnd().IsNumeric(); }, true)) return;
	CampaignCleared = FMath::Clamp(FCString::Atoi(*Txt.TrimStartAndEnd()), 0, PrismData::Levels().Num());
}

void APrismDirector::SaveCampaign() const
{
	// the dev switches fake progress for one run; never let that leak into the real save
	if (CanWriteSaves()) PrismSave::Write(FString::FromInt(CampaignCleared), CampaignFile());
}

static FString MetaFile() { return PrismSave::Path(TEXT("Meta.txt")); }
static FString RecordsFile() { return PrismSave::Path(TEXT("Records.txt")); }

// the Keepsakes ledger's lifetime totals live in Records.txt; a missing file is a fresh ledger
void APrismDirector::LoadRecords()
{
	Records = FRecords();
	if (bTestRun) return;
	FString Txt;
	if (PrismSave::Load(RecordsFile(), Txt, [](const FString& T) { FRecords R; return PrismData::ParseRecords(T, R); }, true))
		PrismData::ParseRecords(Txt, Records);
}

void APrismDirector::SaveRecords() const
{
	if (!CanWriteSaves()) return;
	PrismSave::Write(PrismData::SerializeRecords(Records), RecordsFile());
}

void APrismDirector::EndPlay(const EEndPlayReason::Type Reason)
{
	// the retained studio defenders (skins) must not outlive this director; a world teardown takes them anyway
	const UWorld* W = GetWorld();
	if (W && !W->bIsTearingDown)
	{
		for (APrismPiece* A : CardPortraitActors) if (IsValid(A)) A->Destroy();
		for (APrismPiece* A : CodexPortraitActors) if (IsValid(A)) A->Destroy();
	}
	CardPortraitActors.Reset();
	CodexPortraitActors.Reset();
	CodexCamsByUnit.Reset();
	SkinRebuildQueue.Reset();
	Super::EndPlay(Reason);
}

void APrismDirector::LoadMeta()
{
	Facets = 0;
	for (int32 k = 0; k < PrismData::NumItems; ++k) ItemRanks[k] = 0;
	TrialsDone.Reset(); SurvBest = 0; SurvPaid = 0;
	LevelMarks.Reset(); P4Bought = 0; MurkSeen = 0;
	LevelCrests.Reset(); LevelFails.Reset();
	Geode = FGeode();
	SkinsOwned.Reset(); SkinSel.Reset();
	DailyLast = DailyStreak = DailyPeak = DailyBest = DailyBestDate = 0; Keeps.Reset();
	bTutorialDone = false;   // test runs read no save: the guide counts as not done, but CoachWanted never arms it there
	if (!bTestRun)
	{
		FString Txt;
		// a Meta.txt that neither parser can read is broken: its .bak is read instead, and if that fails too
		// saving stops for the session (PrismSave::Load), so defaults are never written over it
		if (PrismSave::Load(MetaFile(), Txt, [](const FString& T) { FMeta Mt; FModesSave Md; return (PrismData::ParseMeta(T, Mt) || PrismData::ParseModes(T, Md)) && PrismSave::MetaComplete(T); }, true))
		{
			// a save from a newer build (or an unreadable version) is read but never written back
			const int32 Ver = PrismSave::ReadKey(Txt, TEXT("version"), 0);
			if ((Ver < 0 || Ver > PrismSave::MetaVersion) && !PrismSave::bBlocked)
			{
				PrismSave::bBlocked = true;
				PrismSave::Notice = FString::Printf(TEXT("Meta.txt is from a newer version of Prism Keep - progress is not saved this session"));
				UE_LOG(LogTemp, Error, TEXT("Prism Keep: Meta.txt has version=%d (this build writes %d); saving is off for this session"), Ver, PrismSave::MetaVersion);
			}
			// the first-clear marker travels with the Facets it paid (SaveMeta), so a crash before Campaign.txt is written
			// cannot pay the same first clear twice
			CampaignCleared = FMath::Clamp(FMath::Max(CampaignCleared, PrismSave::ReadKey(Txt, TEXT("campaign"), 0)), 0, PrismData::Levels().Num());
			FModesSave Modes;
			if (PrismData::ParseModes(Txt, Modes)) { TrialsDone = Modes.TrialsDone; SurvBest = Modes.SurvBest; SurvPaid = Modes.SurvPaid; }
			FMeta M;
			if (PrismData::ParseMeta(Txt, M))
			{
				Facets = M.Facets;
				for (int32 k = 0; k < PrismData::NumItems; ++k) ItemRanks[k] = M.Ranks[k];
				LevelMarks = M.Marks;
				LevelCrests = M.Crests;
				LevelFails = M.Fails;
				P4Bought = M.P4Bought;
				MurkSeen = M.MurkSeen;
				Geode = M.Geode;
				SkinsOwned = M.SkinsOwned;
				SkinSel = M.SkinSel;
				DailyLast = M.DailyLast; DailyStreak = M.DailyStreak; DailyPeak = M.DailyPeak;
				DailyBest = M.DailyBest; DailyBestDate = M.DailyBestDate;
				Keeps = M.Keeps;
				bTutorialDone = M.bTutorialDone;
			}
		}
		// a save from before difficulty marks: every cleared level counts as cleared on Glimmer and Steadfast
		if (LevelMarks.Num() == 0)
			for (int32 L = 0; L < CampaignCleared; ++L) LevelMarks.Add(L, 0b11);
	}
	GeodeTick();   // real time is read once per LoadMeta (and once per Geode panel open)
	{
		// a selection of a skin that is not owned (a hand-edited save) is ignored (spec E2)
		FMeta Own; Own.SkinsOwned = SkinsOwned; Own.SkinSel = SkinSel; Own.Geode = Geode;
		PrismData::PruneSkinSel(Own, FeatInputs());
		SkinSel = Own.SkinSel;
	}
	PrismData::SetP4Mask(ComputeP4Mask());
}

uint32 APrismDirector::ComputeP4Mask() const
{
	if (bP4Reveal) return 0xFFFFFFFFu;   // Batch E: gates 9..17 live above bit 7
	uint32 Mask = P4Bought;
	const TArray<FLevelDef>& L = PrismData::Levels();
	for (int32 i = 0; i < CampaignCleared && i < L.Num(); ++i)
		if (L[i].RecipeGate > 0 && L[i].RecipeGate <= 32) Mask |= 1u << (L[i].RecipeGate - 1);
	return Mask;
}

int32 APrismDirector::BlackglassMarks() const
{
	const uint8 Bit = (uint8)(1u << (int32)EDifficulty::Merciless);
	int32 N = 0;
	for (const TPair<int32, uint8>& P : LevelMarks) if (P.Value & Bit) ++N;
	return N;
}

int32 APrismDirector::MarkBonus(uint8 OldBits, uint8 NewBits)
{
	// a first Shatterpoint mark on a level pays +2 Facets once, a first Blackglass mark +4 once
	const uint8 Fresh = NewBits & ~OldBits;
	int32 Bonus = 0;
	if (Fresh & (1u << (int32)EDifficulty::Veteran)) Bonus += 2;
	if (Fresh & (1u << (int32)EDifficulty::Merciless)) Bonus += 4;
	return Bonus;
}

void APrismDirector::SaveMeta() const
{
	// same gates as SaveCampaign: tests and faked progress never touch the real save
	if (!CanWriteSaves()) return;
	FMeta M;
	M.Facets = Facets;
	for (int32 k = 0; k < PrismData::NumItems; ++k) M.Ranks[k] = ItemRanks[k];
	M.Marks = LevelMarks;
	M.Crests = LevelCrests;
	M.Fails = LevelFails;
	M.P4Bought = P4Bought;
	M.MurkSeen = MurkSeen;
	M.Geode = Geode;
	M.SkinsOwned = SkinsOwned;
	M.SkinSel = SkinSel;
	M.DailyLast = DailyLast; M.DailyStreak = DailyStreak; M.DailyPeak = DailyPeak;
	M.DailyBest = DailyBest; M.DailyBestDate = DailyBestDate;
	M.Keeps = Keeps;
	M.bTutorialDone = bTutorialDone;
	FModesSave Modes;
	Modes.TrialsDone = TrialsDone; Modes.SurvBest = SurvBest; Modes.SurvPaid = SurvPaid;
	// "campaign=" mirrors Campaign.txt inside the same write as the Facets (older builds ignore the line)
	PrismSave::Write(PrismData::SerializeMeta(M) + PrismData::SerializeModes(Modes) + FString::Printf(TEXT("campaign=%d\n%s\n"), CampaignCleared, PrismSave::MetaEnd), MetaFile());
}

void APrismDirector::CloseTitleOverlays(bool* Keep)
{
	bool* const All[] = { &bHelp, &bScores, &bGraphics, &bDifficulty, &bPuzzle, &bCampaign, &bShop, &bModes, &bGeode, &bWardrobe };
	for (bool* B : All)
		if (B != Keep) *B = false;
}

// ---- the Geode (spec D)

int64 APrismDirector::GeodeNow() const
{
	return GeodeNowOverride > 0 ? GeodeNowOverride : FDateTime::UtcNow().ToUnixTimestamp();
}

void APrismDirector::GeodeTick()
{
	PrismData::GeodeAdvance(Geode, GeodeNow(), 0);
}

void APrismDirector::GeodeTemper()
{
	// TemperMin only: Now = HighWater credits no real time
	PrismData::GeodeAdvance(Geode, Geode.HighWater, PrismData::GeodeTemperMin);
}

void APrismDirector::GeodeGrant(int32 Hue, const FString& SrcId)
{
	PrismData::GeodeAddNodule(Geode, Hue, SrcId);
}

void APrismDirector::ToggleGeode()
{
	if (Phase != EPhase::Title) return;
	CloseTitleOverlays(&bGeode);
	bGeode = !bGeode;
	if (bGeode)
	{
		GeodeTick();
		SaveMeta();
		GeodeMsg.Empty();
		if (Geode.S[GeodeSel].Hue < 0)   // open on the first occupied socket
			for (int32 i = 0; i < PrismData::GeodeSockets; ++i) if (Geode.S[i].Hue >= 0) { GeodeSel = i; break; }
	}
	Sfx(ESfx::Click, 0.8f, bGeode ? 1.15f : 0.9f);
}

void APrismDirector::GeodeSelect(int32 Socket)
{
	if (Socket < 0 || Socket >= PrismData::GeodeSockets) return;
	GeodeSel = Socket;
	Sfx(ESfx::Click, 0.6f, 1.f + 0.05f * Socket);
}

bool APrismDirector::GeodeHarvestSel()
{
	const int32 Hue = Geode.S[GeodeSel].Hue;
	int32 Pay = 0;
	bool bNewHue = false;
	if (!PrismData::GeodeHarvest(Geode, GeodeSel, Pay, bNewHue))
	{
		GeodeMsg = Hue < 0 ? TEXT("That socket is empty") : TEXT("Only a Crown can be harvested");
		Sfx(ESfx::Error);
		return false;
	}
	Facets += Pay;
	SaveMeta();
	GeodeMsg = FString::Printf(TEXT("%s Crown harvested: +%d Facets%s"), PrismData::GeodeHueName(Hue), Pay,
		bNewHue ? TEXT(", new skin unlocked") : TEXT(""));
	Sfx(ESfx::Collect, 1.f, 1.1f);
	return true;
}

bool APrismDirector::GeodeSwapSel()
{
	if (!PrismData::GeodeSwap(Geode, GeodeSel)) { GeodeMsg = TEXT("The queue is empty"); Sfx(ESfx::Error); return false; }
	SaveMeta();
	GeodeMsg.Empty();
	Sfx(ESfx::Click, 0.8f, 1.2f);
	return true;
}

int32 APrismDirector::TakeGeodeBoon()
{
	// Standard / Endless / Campaign / Vigil only (callers), never the Daily (bNoBoon) or a test or screenshot run
	if (bNoBoon || bTestRun || Geode.BoonGlow <= 0) return 0;
	const int32 G = Geode.BoonGlow;
	Geode.BoonGlow = 0;
	SaveMeta();
	return G;
}

FBox2D APrismDirector::GeodeSocketRect(int32 Socket) const
{
	// 2 rows x 3 hexes of 150 x 110 in the top half of the panel
	const float s = UiScale();
	const FBox2D P = CampaignPanelRect();
	const float Cx = (P.Min.X + P.Max.X) * 0.5f;
	const int32 r = FMath::Clamp(Socket, 0, 5) / 3, c = FMath::Clamp(Socket, 0, 5) % 3;
	const FVector2D Min(Cx - 249 * s + c * 174 * s, P.Min.Y + 70 * s + r * 122 * s);
	return FBox2D(Min, Min + FVector2D(150 * s, 110 * s));
}

FBox2D APrismDirector::GeodeHarvestRect() const
{
	const float s = UiScale();
	const FBox2D P = CampaignPanelRect();
	return FBox2D(FVector2D(P.Max.X - 212 * s, P.Min.Y + 372 * s), FVector2D(P.Max.X - 32 * s, P.Min.Y + 406 * s));
}

bool APrismDirector::HandleGeodeClick(const FVector2D& Screen)
{
	for (int32 i = 0; i < PrismData::GeodeSockets; ++i)
		if (GeodeSocketRect(i).IsInside(Screen)) { GeodeSelect(i); return true; }
	if (GeodeHarvestRect().IsInside(Screen)) { GeodeHarvestSel(); return true; }
	if (!CampaignPanelRect().IsInside(Screen)) { ToggleGeode(); return false; }
	return true;
}

// ---- skins and the Wardrobe (spec E)

FFeatInputs APrismDirector::FeatInputs() const
{
	FFeatInputs In;
	In.Discovered = DiscoveredCount();
	for (int32 i = 0; i < PrismData::CodexCount(); ++i)
		if (PrismData::Tier(PrismData::CodexResult(i)) == 3)
		{
			++In.UltTotal;
			if (IsDiscovered(i)) ++In.UltDiscovered;
		}
	In.VigilBest = SurvBest;
	In.LastLevelMarks = LevelMarks.FindRef(PrismData::ClassicLevels - 1);   // the classic campaign's last level (new worlds append after it)
	In.DailyPeak = DailyPeak;
	In.CrestsEarned = CrestCount();
	for (int32 t = 0; t < BookTabs && t < 8; ++t)
	{
		const TArray<int32> TabRows = BookRows(t);
		bool bAll = TabRows.Num() > 0;
		for (int32 i : TabRows) bAll &= MasteryOf(i) >= 1;
		if (bAll) In.MasteredTabs |= uint8(1 << t);
	}
	return In;
}

bool APrismDirector::IsSkinOwned(const FSkinDef& S) const
{
	return PrismData::SkinOwned(S, SkinsOwned, Geode, FeatInputs(), bP4Reveal);
}

const FSkinDef* APrismDirector::ActiveSkin(EUnit U) const
{
	const FString* Id = SkinSel.Find(U);
	if (!Id) return nullptr;
	const FSkinDef* S = PrismData::SkinById(*Id);
	return S && S->Unit == U ? S : nullptr;
}

void APrismDirector::SkinColors(EUnit U, FLinearColor& C, FLinearColor& Ac) const
{
	const FUnitDef& D = PrismData::Unit(U);
	C = D.Color;
	Ac = D.Accent;
	if (const FSkinDef* S = ActiveSkin(U)) { C = S->Color; Ac = S->Accent; }
}

FLinearColor APrismDirector::CardColor(EUnit U) const
{
	FLinearColor C, Ac;
	SkinColors(U, C, Ac);
	return C;
}

FLinearColor APrismDirector::CardAccent(EUnit U) const
{
	FLinearColor C, Ac;
	SkinColors(U, C, Ac);
	return Ac;
}

bool APrismDirector::EquipSkin(EUnit U, const FString& Id)
{
	const FString* Cur = SkinSel.Find(U);
	if (Id.IsEmpty())
	{
		if (!Cur) return true;
		SkinSel.Remove(U);
	}
	else
	{
		const FSkinDef* S = PrismData::SkinById(Id);
		if (!S || S->Unit != U || !IsSkinOwned(*S)) return false;
		if (Cur && *Cur == Id) return true;
		SkinSel.Add(U, Id);
	}
	SaveMeta();
	SkinRebuildQueue.AddUnique(U);
	return true;
}

EUnit APrismDirector::WardrobeUnit() const
{
	const TArray<EUnit>& U = PrismData::SkinUnits();
	return U.Num() ? U[FMath::Clamp(WardrobeRow, 0, U.Num() - 1)] : EUnit::None;
}

const FSkinDef* APrismDirector::WardrobeSwatchSkin(int32 Swatch) const
{
	if (Swatch <= 0) return nullptr;
	TArray<const FSkinDef*> List;
	PrismData::SkinsFor(WardrobeUnit(), List);
	return List.IsValidIndex(Swatch - 1) ? List[Swatch - 1] : nullptr;
}

bool APrismDirector::WardrobePendingLive() const
{
	return WardrobePending >= 0 && FPlatformTime::Seconds() - WardrobePendingAt <= 2.0;
}

void APrismDirector::ToggleWardrobe()
{
	if (Phase != EPhase::Title) return;
	CloseTitleOverlays(&bWardrobe);
	bWardrobe = !bWardrobe;
	WardrobePending = -1;
	WardrobeMsg.Empty();
	if (bWardrobe) GeodeTick();   // a Geode hue harvested elsewhere is current
	Sfx(ESfx::Click, 0.8f, bWardrobe ? 1.15f : 0.9f);
}

void APrismDirector::WardrobeMove(int32 Delta)
{
	const int32 N = PrismData::SkinUnits().Num();
	if (N <= 0) return;
	WardrobeRow = (WardrobeRow + Delta + N) % N;
	WardrobePending = -1;
	WardrobeMsg.Empty();
	Sfx(ESfx::Click, 0.5f, 1.f + 0.03f * WardrobeRow);
}

void APrismDirector::WardrobePick(int32 Swatch)
{
	const EUnit U = WardrobeUnit();
	if (Swatch == 0)
	{
		WardrobePending = -1;
		EquipSkin(U, FString());
		WardrobeMsg = FString::Printf(TEXT("%s: default look"), *PrismData::Unit(U).Name);
		Sfx(ESfx::Click, 0.8f, 1.1f);
		return;
	}
	const FSkinDef* S = WardrobeSwatchSkin(Swatch);
	if (!S) { WardrobePending = -1; return; }
	if (IsSkinOwned(*S))
	{
		WardrobePending = -1;
		EquipSkin(U, S->Id);
		WardrobeMsg = FString::Printf(TEXT("%s equipped"), *S->Name);
		Sfx(ESfx::Click, 0.8f, 1.2f);
		return;
	}
	switch (S->Src)
	{
	case ESkinSrc::Facets:
		if (Facets < S->Price)
		{
			WardrobePending = -1;
			WardrobeMsg = FString::Printf(TEXT("%s costs %d Facets (you have %d)"), *S->Name, S->Price, Facets);
			Sfx(ESfx::Error);
			return;
		}
		if (WardrobePending != Swatch || !WardrobePendingLive())
		{
			// the first press shows the price; a second press within 2 s buys
			WardrobePending = Swatch;
			WardrobePendingAt = FPlatformTime::Seconds();
			WardrobeMsg = FString::Printf(TEXT("Buy %s for %d Facets? Press again to confirm"), *S->Name, S->Price);
			Sfx(ESfx::Click, 0.7f, 1.3f);
			return;
		}
		WardrobePending = -1;
		Facets -= S->Price;
		SkinsOwned.AddUnique(S->Id);
		EquipSkin(U, S->Id);   // saves (SaveMeta is a no-op under dev flags and tests)
		SaveMeta();
		WardrobeMsg = FString::Printf(TEXT("%s bought and equipped"), *S->Name);
		Sfx(ESfx::Collect, 1.f, 1.1f);
		return;
	case ESkinSrc::Feat:
		WardrobePending = -1;
		WardrobeMsg = FString::Printf(TEXT("Feat: %s"), PrismData::FeatText(S->Key));
		Sfx(ESfx::Error);
		return;
	case ESkinSrc::Geode:
	default:
		WardrobePending = -1;
		WardrobeMsg = FString::Printf(TEXT("Geode: harvest %s %s crown"), S->Key == 1 ? TEXT("an") : TEXT("a"), PrismData::GeodeHueName(S->Key));
		Sfx(ESfx::Error);
		return;
	}
}

FBox2D APrismDirector::WardrobeRowRect(int32 Row) const
{
	// left column: one row per skinned unit (14 in the E1 table) at a 28 px pitch, 260 wide, ending above the panel foot
	const float s = UiScale();
	const FBox2D P = CampaignPanelRect();
	const FVector2D Min(P.Min.X + 18 * s, P.Min.Y + 68 * s + Row * 28 * s);
	return FBox2D(Min, Min + FVector2D(260 * s, 26 * s));
}

FBox2D APrismDirector::WardrobePortraitRect() const
{
	const float s = UiScale();
	const FBox2D P = CampaignPanelRect();
	const FVector2D Min(P.Min.X + 298 * s, P.Min.Y + 70 * s);
	return FBox2D(Min, Min + FVector2D(194 * s, 180 * s));   // the studio's 224 x 208 aspect
}

FBox2D APrismDirector::WardrobeSwatchRect(int32 Swatch) const
{
	const float s = UiScale();
	const FBox2D P = CampaignPanelRect();
	const FVector2D Min(P.Min.X + 298 * s + FMath::Clamp(Swatch, 0, 2) * 150 * s, P.Min.Y + 266 * s);
	return FBox2D(Min, Min + FVector2D(138 * s, 136 * s));
}

bool APrismDirector::HandleWardrobeClick(const FVector2D& Screen)
{
	const int32 N = PrismData::SkinUnits().Num();
	for (int32 i = 0; i < N; ++i)
		if (WardrobeRowRect(i).IsInside(Screen)) { if (i != WardrobeRow) WardrobeMove(i - WardrobeRow); return true; }
	for (int32 k = 0; k < 3; ++k)
		if ((k == 0 || WardrobeSwatchSkin(k)) && WardrobeSwatchRect(k).IsInside(Screen)) { WardrobePick(k); return true; }
	if (!CampaignPanelRect().IsInside(Screen)) { ToggleWardrobe(); return false; }
	return true;
}

bool APrismDirector::AnyTitleOverlay() const
{
	// the same panels CloseTitleOverlays closes
	return bHelp || bScores || bGraphics || bDifficulty || bPuzzle || bCampaign || bShop || bModes || bGeode || bWardrobe;
}

bool APrismDirector::HasRule(EBoardRule R, int32 Row, int32 Col) const
{
	for (const FRuleTile& T : BoardRules)
	{
		if (T.Rule != R || T.Telegraph > 0.f) continue;   // a telegraphing tile is only a warning
		if (T.Row >= 0 && T.Row != Row) continue;         // Row -1 covers the whole board
		if (T.Col >= 0 && Col >= 0 && T.Col != Col) continue;   // Col -1 covers the whole row
		return true;
	}
	return false;
}

bool APrismDirector::AnyRuleLive(EBoardRule R) const
{
	for (const FRuleTile& T : BoardRules) if (T.Rule == R && T.Telegraph <= 0.f) return true;
	return false;
}

int32 APrismDirector::FogEdgeCol() const
{
	// a Shroud tile carries its edge in Col; the nearest edge to the Keep wins
	int32 Edge = CurBoard == EBoard::Fog ? FieldCols - PrismConst::FogCols : FieldCols;
	for (const FRuleTile& T : BoardRules)
		if (T.Rule == EBoardRule::Shroud && T.Telegraph <= 0.f && T.Col >= 0) Edge = FMath::Min(Edge, T.Col);
	return FMath::Clamp(Edge, 0, FieldCols);
}

const FTrialDef* APrismDirector::CurTrial() const
{
	return (Mode == EMode::Trial && PrismData::Trials().IsValidIndex(TrialIndex)) ? &PrismData::Trials()[TrialIndex] : nullptr;
}


// ---- Trials and Curios (Phase 3, own design): hand-set challenge boards and four mini-games ----

int32 APrismDirector::FindTrial(const FString& Id, ETrialKind Kind)
{
	const FString Want = Id.TrimStartAndEnd();
	if (Want.IsEmpty()) return -1;
	const TArray<FTrialDef>& All = PrismData::Trials();
	for (int32 i = 0; i < All.Num(); ++i)
	{
		if (All[i].Kind != Kind) continue;
		// "t.frostline", "frostline" and "Frostline" all find the same trial
		int32 Dot = INDEX_NONE;
		const FString Short = All[i].Id.FindChar(TEXT('.'), Dot) ? All[i].Id.Mid(Dot + 1) : All[i].Id;
		if (All[i].Id.Equals(Want, ESearchCase::IgnoreCase) || Short.Equals(Want, ESearchCase::IgnoreCase)) return i;
	}
	return -1;
}

void APrismDirector::KilnGoals(TArray<EUnit>& OutGoal, TArray<int32>& OutNeed)
{
	// the kiln's order is fixed, so a run is a race against the clock rather than a lottery;
	// every goal is a first-tier fusion of cards the Kilnwork belt deals (kiln_recipes_valid proves it)
	OutGoal = { EUnit::TwinSpitter, EUnit::Bastion, EUnit::Hoarfang, EUnit::VoltSpitter };
	OutNeed = { 2, 1, 1, 1 };
}

bool APrismDirector::TrialOpen(int32 Index) const
{
	const TArray<FTrialDef>& All = PrismData::Trials();
	if (!All.IsValidIndex(Index)) return false;
	if (All[Index].Id != TEXT("t.prismfall")) return true;
	// the last challenge waits for six other challenge clears
	int32 Done = 0;
	for (const FTrialDef& T : All)
		if (T.Kind == ETrialKind::Challenge && T.Id != All[Index].Id && TrialsDone.Contains(T.Id)) ++Done;
	return Done >= 6;
}

void APrismDirector::StartTrial(int32 Index)
{
	const TArray<FTrialDef>& All = PrismData::Trials();
	if (!All.IsValidIndex(Index)) return;
	const FTrialDef& T = All[Index];

	ClearRun();
	TrialIndex = Index;
	FieldCols = FMath::Clamp(T.FieldCols, 3, PrismConst::MaxCols);
	CampaignLevel = -1;
	CurBoard = T.Board;
	SetupHazards();   // before BuildField, as in StartMode/StartPuzzle: a trial on Emberwaste/Driftspan keeps its vents and broken columns
	BuildField();
	CamPanX = 0.f; CamPanTarget = 0.f; CamLookTimer = 0.f;
	Mode = EMode::Trial;
	Phase = EPhase::Playing;
	LastRank = -1; LastPoints = 0; CloseTitleOverlays(nullptr);
	LastFacetAward = 0;
	for (int32 k = 0; k < PrismData::NumItems; ++k)
		ItemCharges[k] = T.bNoItems ? 0 : FMath::Clamp(ItemRanks[k], 0, PrismData::ItemMaxRank);
	Glow = T.StartGlow;
	SinceWave = 0.f;
	CallableWave = -1;
	bFlagWarned = false;
	BossBreak = -1.f;
	SkyTimer = 4.f;
	ComboCount = 0; ComboTimer = 0.f; ComboShowLeft = 0.f; Pops.Reset(); ShakeAmt = 0.f;
	ShotsFired = 0; BoltHits = 0; Kills = 0; Fusions = 0; MotesCollected = 0; PeakCombo = 0; ComboScore = 0; LanesBreached = 0;

	// the trial's own board rules (a sealed lane, a darkened board) hold for the whole run
	for (const FRuleTile& R : T.StartRules) BoardRules.Add(R);
	if (T.bBelt && PrismData::Belts().IsValidIndex(T.BeltId)) StartBelt(T.BeltId, 50 + Index);

	// curio state; TrialRng is the trials' own stream, so the main Rng and every other mode's waves never shift
	KilnGoal.Reset(); KilnNeed.Reset(); KilnHave.Reset();
	if (T.Curio == ECurio::Kilnwork)
	{
		KilnGoals(KilnGoal, KilnNeed);
		KilnHave.Init(0, KilnGoal.Num());
	}
	TrialTimer = (T.Win == ETrialWin::Fusions || T.Win == ETrialWin::Timer) ? float(T.WinValue) : 0.f;
	ShiftTimer = ShiftEvery;
	WeaveDrops = 0;
	if (T.Curio == ECurio::PylonRelay) StartRelay();
	TrialRng.Initialize(20261103 + 6151 + Index * 7919);
	TotalWaves = (T.Win == ETrialWin::Waves || T.Win == ETrialWin::Keep) ? T.WinValue : (T.Win == ETrialWin::BossDown ? T.WinValue + 1 : 0);
	WaveTimer = bModeTest ? 2.f : (T.Win == ETrialWin::Fusions ? 8.f : FirstWaveDelay);

	if (!ScreenshotPath.IsEmpty())
	{
		// "--screenshot" with "--trial"/"--curio": the picture is taken two seconds in, so stage a board in play
		// (a few defenders, the first foes already walking, the curio's own panel showing). Never in normal play.
		const int32 W = FMath::Max(1, FieldCols - 4);
		for (int32 r = 0; r < Rows; ++r)
		{
			if (!TrialRowOpen(r)) continue;
			int32 Raft = 0; FString Why;
			if (CanStandOn(r, W, EUnit::Basalt, true, -1, Raft, Why)) PlaceUnit(r, W, EUnit::Basalt);
			const EUnit Shooter = CurBoard == EBoard::Roof ? EUnit::Pebblesling : EUnit::Spitter;
			if (CanStandOn(r, 1, Shooter, true, -1, Raft, Why)) PlaceUnit(r, 1, Shooter);
			if (HasRule(EBoardRule::Darken, r) && CanStandOn(r, 2, EUnit::Spark, true, -1, Raft, Why)) PlaceUnit(r, 2, EUnit::Spark);
		}
		WaveTimer = 0.5f;
		if (T.Curio == ECurio::Kilnwork)
		{
			if (KilnHave.Num() > 1) { KilnHave[0] = 1; KilnHave[1] = 1; }
			for (int32 k = 0; k < 5; ++k) DealBeltCard();
		}
		if (T.Curio == ECurio::Shiftlight) ShiftTimer = 3.f;   // the turn's warning arrows are up in the shot
	}

	Sfx(ESfx::Horn, 0.7f);
	Say(FString::Printf(TEXT("%s - %s"), *T.Name, *T.Blurb), 4.f, T.Tint);
}

void APrismDirector::CompleteTrial(bool bWon)
{
	const FTrialDef* T = CurTrial();
	if (!T) return;
	if (bWon)
	{
		if (!TrialsDone.Contains(T->Id))
		{
			// a first clear pays the trial's Facets once; a replay is for the joy of it
			// (once-only, so unscaled by the difficulty's FacetMult)
			bTrialFirstClear = true;
			LastFacetAward = T->FacetsFirst;
			Facets += T->FacetsFirst;
			TrialsDone.Add(T->Id);
			GeodeGrant(TrialIndex % PrismData::GeodeHues, TEXT("T.") + T->Id);   // a trial's first clear grows a nodule
			SaveMeta();
			Say(FString::Printf(TEXT("%s cleared! +%d Facets"), *T->Name, T->FacetsFirst), 9999.f, FLinearColor(0.6f, 1.f, 0.7f), 2);
		}
	}
	else if (TrialEndReason.IsEmpty())
	{
		TrialEndReason = TEXT("The Murk reached the Keep");
	}
}

// ------------------------------------------------------------------ the Vigil (own design: watches of five waves, a Respite between)

void APrismDirector::TickSurvival(float Dt)
{
	if (SurvWaveInWatch >= WavesPerWatch)
	{
		// the watch's last wave is out: once the field is clear the watch is held and the Respite opens
		if (FieldClear() && SplitQueue.Num() == 0) { SurvWatch++; BeginRespite(); }
		return;
	}
	WaveTimer -= Dt;
	SinceWave += Dt;
	// the same rush rule as a Standard Run: a worn-down wave cuts the countdown and may be called early
	if (Wave > 0 && SurvWaveInWatch > 0 && SinceWave >= WaveRushHold && RemainingWaveHealth() <= WaveThreshold)
	{
		WaveTimer = FMath::Min(WaveTimer, WaveRushCountdown);
		CallableWave = Wave;
	}
	if (bModeTest && SurvWaveInWatch > 0 && FieldClear()) WaveTimer = FMath::Min(WaveTimer, 1.f);   // the mode-test bot does not wait out a clear field
	if (WaveTimer <= 0.f)
	{
		SurvWaveInWatch++;
		Wave++;
		SpawnSurvWave(SurvWatch + 1, SurvWaveInWatch);
		WaveTimer = WaveInterval;
		SinceWave = 0.f;
		CallableWave = -1;
	}
}

// ---- Phase 4 foes (spec B): the pools they join, and the pure helpers the self-test reads directly
// the Standard roll, in its fixed order (std_pool_stable reads its stream); Phase 4 foes never join it
static const EEnemy GStdPool[] = { EEnemy::Murkling, EEnemy::Shellback, EEnemy::Skitter, EEnemy::Ironhusk, EEnemy::Brute,
	EEnemy::Pagehusk, EEnemy::Doorguard, EEnemy::Charger, EEnemy::Imp,
	EEnemy::Vaulter, EEnemy::Drifter, EEnemy::Burrower };
// the Vigil's watch gates for the new foes (appended after the existing gates, so earlier watches are unchanged)
struct FFoeGate { int32 Watch; EEnemy Foe; };
static const FFoeGate GVigilNewFoes[] = {
	{ 4, EEnemy::Gleamhoarder }, { 4, EEnemy::Veilshade }, { 6, EEnemy::Ashwraith }, { 6, EEnemy::Skein },
	{ 8, EEnemy::Gloamer }, { 8, EEnemy::Stillcrust }, { 10, EEnemy::Murkbloat }, { 10, EEnemy::Ebbrise }, { 10, EEnemy::Broodmire },
	{ 12, EEnemy::Slingwretch }, { 12, EEnemy::Kitewing }, { 14, EEnemy::Rootgnaw }, { 14, EEnemy::Brinecrawler },
	// Batch E: the new worlds' board-agnostic foes (hazard foes stay on their own boards)
	{ 15, EEnemy::Braidwalker }, { 16, EEnemy::KeepsideDelver }, { 17, EEnemy::Ferrier }, { 17, EEnemy::Shuntcaller },
	{ 18, EEnemy::Unweaver }, { 18, EEnemy::Facetleech },
	{ 15, EEnemy::Slagmite }, { 16, EEnemy::Gulfskipper } };   // hazard foes: only roll on their own board (HazardFoeFits)
// Batch E: Endless past wave 30 also rolls the two new worlds' foes (appended, so waves 1-30 are untouched)
static const EEnemy GEndlessWorldFoes[] = { EEnemy::Slagmite, EEnemy::Braidwalker, EEnemy::Gulfskipper, EEnemy::KeepsideDelver,
	EEnemy::Ferrier, EEnemy::Shuntcaller, EEnemy::Unweaver, EEnemy::Facetleech };
// a hazard foe needs its world's hazard to mean anything: Slagmite the Ember vents, Gulfskipper the Drift's broken columns
static bool HazardFoeFits(EEnemy F, EBoard B)
{
	if (F == EEnemy::Slagmite) return B == EBoard::Ember;
	if (F == EEnemy::Gulfskipper) return B == EBoard::Drift;
	return true;
}
// a boss escort off its home board falls back to the plain Murkling
static EEnemy BoardEscort(EEnemy F, EBoard B) { return HazardFoeFits(F, B) ? F : EEnemy::Murkling; }
// Batch E: from this date the Daily can also deal the Emberwaste and Driftspan boards and their foes (earlier days keep their plans)
constexpr int32 DailyWorldsFrom = 20270101;
// Endless past wave 20 rolls the thirteen regular new foes too (the Gloomwright is placed, never rolled)
static const EEnemy GEndlessNewFoes[] = { EEnemy::Gleamhoarder, EEnemy::Veilshade, EEnemy::Ashwraith, EEnemy::Skein,
	EEnemy::Gloamer, EEnemy::Stillcrust, EEnemy::Broodmire, EEnemy::Murkbloat, EEnemy::Ebbrise,
	EEnemy::Slingwretch, EEnemy::Kitewing, EEnemy::Rootgnaw, EEnemy::Brinecrawler };
// the Daily's plan: one seeded board, six seeded cards (Glowbud always among them) and one guest foe.
// A pure function of the day, so every launch that day plays the same board
APrismDirector::FDailyPlan APrismDirector::DailyPlanFor(int32 Seed) const
{
	FDailyPlan P;
	FRandomStream R(Seed ^ 0x5DA11);
	P.Board = (EBoard)R.RandRange(0, PrismData::ClassicBoards - 1);   // the five classic boards (days before DailyWorldsFrom)
	// Batch E: a second stream, so the classic draws of R stay exactly as they were; about two days in seven take a new world
	FRandomStream R2(Seed ^ 0x7E1D);
	const bool bWorlds = Seed >= DailyWorldsFrom;
	if (bWorlds && R2.RandRange(0, 6) < 2) P.Board = R2.RandRange(0, 1) == 1 ? EBoard::Ember : EBoard::Drift;
	const TArray<EUnit>& Cards = PrismData::CardUnits();
	const bool bRoof = P.Board == EBoard::Roof;
	auto Shoots = [&Cards](int32 i) { const FUnitDef& U = PrismData::Unit(Cards[i]); return U.Bolts > 0; };
	auto Fits = [&Cards, bRoof](int32 i) { const FUnitDef& U = PrismData::Unit(Cards[i]); return !bRoof || U.bLobbed || U.Bolts == 0; };
	TArray<int32> Pool;
	for (int32 i = 1; i < Cards.Num(); ++i) if (Fits(i)) Pool.Add(i);
	// shuffle with the day's stream, then make sure one card can hit a foe (on the Roof, a lobber)
	for (int32 i = Pool.Num() - 1; i > 0; --i) Pool.Swap(i, R.RandRange(0, i));
	P.Loadout.Add(0);
	for (int32 i = 0; i < Pool.Num() && P.Loadout.Num() < 6; ++i) P.Loadout.Add(Pool[i]);
	bool bHits = false;
	for (int32 c : P.Loadout) if (Shoots(c)) bHits = true;
	if (!bHits)
		for (int32 c : Pool) if (Shoots(c) && !P.Loadout.Contains(c)) { P.Loadout[P.Loadout.Num() - 1] = c; break; }
	P.Loadout.Sort();
	TArray<EEnemy> Foes;
	for (EEnemy F : GEndlessNewFoes) if (!PrismData::Enemy(F).bWaterOnly || P.Board == EBoard::Water) Foes.Add(F);
	if (Foes.Num()) P.Foe = Foes[R.RandRange(0, Foes.Num() - 1)];
	if (bWorlds)
	{
		// the guest may also be a new-world foe; hazard foes only on their own board
		for (EEnemy F : GEndlessWorldFoes) if (HazardFoeFits(F, P.Board)) Foes.AddUnique(F);
		if (Foes.Num()) P.Foe = Foes[R2.RandRange(0, Foes.Num() - 1)];
	}
	return P;
}

// a Veilshade still under its veil: straight bolts cannot pick it
static bool IsCloaked(const FEnemy& E) { return !E.bRevealed && PrismData::Enemy(E.Type).CloakUntil > 0.f; }

int32 APrismDirector::SkeinPickLane(const TArray<int32>& DefendersPerRow, int32 Row)
{
	// the neighbouring lane with fewer defenders; a tie goes to the lower lane, an edge lane has one option,
	// and a negative count marks a lane it cannot enter. -1 = nowhere to go.
	int32 Best = -1;
	const int32 Cand[2] = { Row - 1, Row + 1 };
	for (int32 R : Cand)
	{
		if (!DefendersPerRow.IsValidIndex(R) || DefendersPerRow[R] < 0) continue;
		if (Best < 0 || DefendersPerRow[R] < DefendersPerRow[Best]) Best = R;
	}
	return Best;
}

void APrismDirector::MurkbloatBlastTiles(int32 Row, float X, int32 Radius, int32 NumRows, int32 NumCols, TArray<FIntPoint>& Out)
{
	// the (2R+1) x (2R+1) block of cells around the tile it burst on, clipped to the board (FIntPoint = col, row)
	Out.Reset();
	const int32 C0 = FMath::FloorToInt(X);
	for (int32 r = Row - Radius; r <= Row + Radius; ++r)
		for (int32 c = C0 - Radius; c <= C0 + Radius; ++c)
			if (r >= 0 && r < NumRows && c >= 0 && c < NumCols) Out.Add(FIntPoint(c, r));
}

bool APrismDirector::EbbriseShouldRevive(float ReviveFrac, bool bRevived, bool bCancelled)
{
	return ReviveFrac > 0.f && !bRevived && !bCancelled;
}

int32 APrismDirector::SlingwretchTarget(const TArray<int32>& OccupiedCols)
{
	int32 Best = -1;
	for (int32 C : OccupiedCols) if (C >= 0 && (Best < 0 || C < Best)) Best = C;
	return Best;
}

bool APrismDirector::KitewingShouldDrop(float X, float DropAtX, bool bDropped, bool bFlying)
{
	return bFlying && !bDropped && DropAtX > 0.f && X <= DropAtX;
}

float APrismDirector::BrinecrawlerSinkDamage(float MaxHP, float Frac, bool bTetherBeside)
{
	return (bTetherBeside || Frac <= 0.f) ? 0.f : MaxHP * Frac;
}

void APrismDirector::WaterLanes(TArray<int32>& Out) const
{
	Out.Reset();
	for (int32 R = 0; R < Rows; ++R) if (IsWater(R) || HasRule(EBoardRule::Flood, R)) Out.Add(R);
}

int32 APrismDirector::WaterLaneFor(int32 Row, const TArray<int32>& Lanes)
{
	if (Lanes.Num() == 0) return -1;
	if (Lanes.Contains(Row)) return Row;
	return Lanes[FMath::Abs(Row) % Lanes.Num()];
}

void APrismDirector::GloamerDimMask(const TArray<FVector2D>& Gloamers, int32 NumRows, int32 NumCols, float Radius, TArray<bool>& Out)
{
	// a Gloamer at (X = tile x, Y = lane) dims every cell in its lane and the two beside it whose centre is within Radius
	Out.Init(false, NumRows * NumCols);
	for (const FVector2D& G : Gloamers)
		for (int32 r = 0; r < NumRows; ++r)
			for (int32 c = 0; c < NumCols; ++c)
				if (FMath::Abs(r - FMath::RoundToInt(G.Y)) <= 1 && FMath::Abs(c + 0.5f - float(G.X)) <= Radius) Out[r * NumCols + c] = true;
}

void APrismDirector::ApplyBloatBlasts()
{
	// Murkbloat bursts queued by KillEnemy, applied here at the frame's safe point so no defender is
	// removed while another loop is walking the grid. Each entry: (row, tile x, damage, radius).
	if (BloatBlasts.Num() == 0) return;
	TArray<FIntPoint> Cells;
	for (const FVector4& B : BloatBlasts)
	{
		const int32 BRow = int32(B.X);
		MurkbloatBlastTiles(BRow, float(B.Y), int32(B.W), Rows, FieldCols, Cells);
		for (const FIntPoint& Cell : Cells)
		{
			FDefender& Df = Grid[Cell.Y][Cell.X];
			if (Df.Type == EUnit::None) continue;
			Df.HP -= WardshareHit(Cell.Y, Cell.X, float(B.Z));
			if (Df.Piece) Df.Piece->Flash(0.1f);
			if (Df.HP <= 0.f) RemoveUnit(Cell.Y, Cell.X);
		}
		const FVector At(float(B.Y) * Tile, LaneY(BRow), 30.f);
		SpawnFx(At, 1.4f, FLinearColor(0.4f, 0.7f, 0.25f, 0.75f), 0.45f, 1.8f);
		SpawnRing(FVector(At.X, At.Y, 6.f), 1.1f, FLinearColor(0.55f, 1.1f, 0.35f) * 1.5f, 0.5f, 2.6f);
		SpawnSparks(At, FLinearColor(0.6f, 1.2f, 0.4f), 16, 300.f, 0.08f);
		Sfx(ESfx::Boom, 0.7f, 1.25f);
		Shake();
	}
	BloatBlasts.Reset();
}

void APrismDirector::SpawnSurvWave(int32 Watch, int32 K)
{
	// the ramp table: the budget climbs with the watch and within it, and steepens past Watch 5;
	// each watch opens more of the bestiary. Every draw is on SurvRng, so the main Rng never moves.
	float Budget = WaveBudgetUnit * (2.f + 1.6f * Watch + 0.5f * K);
	if (Watch >= 5) Budget *= FMath::Pow(1.12f, float(Watch - 5));
	Budget *= ActiveDiff().BudgetMult;
	Budget *= float(FieldCols) / float(PrismConst::Cols);
	TArray<EEnemy> Pool = { EEnemy::Murkling, EEnemy::Shellback, EEnemy::Skitter, EEnemy::Pagehusk, EEnemy::Ironhusk };
	if (Watch >= 2) { Pool.Add(EEnemy::Splitter); Pool.Add(EEnemy::Warden); }
	if (Watch >= 3) Pool.Add(EEnemy::Chanter);
	if (Watch >= 4) { Pool.Add(EEnemy::Siphon); Pool.Add(EEnemy::Surge); }
	if (Watch >= 5)
	{
		const EEnemy Late[] = { EEnemy::Brute, EEnemy::Doorguard, EEnemy::Charger, EEnemy::Imp, EEnemy::Vaulter, EEnemy::Drifter, EEnemy::Burrower };
		for (EEnemy E : Late) Pool.AddUnique(E);
	}
	for (const FFoeGate& G : GVigilNewFoes) if (Watch >= G.Watch) Pool.AddUnique(G.Foe);   // Phase 4 foes, appended
	{ const EBoard Bd = CurBoard; Pool.RemoveAll([Bd](EEnemy P) { return !HazardFoeFits(P, Bd); }); }
	TArray<int32> WaterRows; WaterLanes(WaterRows);   // a water-only foe never rolls on a board with no water lane
	if (WaterRows.Num() == 0) Pool.RemoveAll([](EEnemy P) { return PrismData::Enemy(P).bWaterOnly; });
	int32 N = 0;
	WaveHealth = 0.f;
	while (N < 200)
	{
		int32 Total = 0;
		for (EEnemy P : Pool) { const FEnemyDef& D = PrismData::Enemy(P); if (D.Points <= Budget) Total += D.Weight; }
		if (Total == 0) break;
		int32 Roll = SurvRng.RandRange(0, Total - 1);
		EEnemy Chosen = EEnemy::Murkling;
		for (EEnemy P : Pool)
		{
			const FEnemyDef& D = PrismData::Enemy(P);
			if (D.Points > Budget) continue;
			if (Roll < D.Weight) { Chosen = P; break; }
			Roll -= D.Weight;
		}
		const FEnemyDef& CD = PrismData::Enemy(Chosen);
		Budget -= CD.Points;
		WaveHealth += (CD.HP + CD.Armor + ShieldWaveWeight * CD.Shield) * ActiveDiff().HPMult;   // spawns are HP-scaled the same way
		FPendingSpawn S;
		S.Type = Chosen;
		S.Row = SurvRng.RandRange(0, Rows - 1);
		if (CD.bWaterOnly) S.Row = WaterLaneFor(S.Row, WaterRows);   // moved onto a water lane, no extra draw
		S.Delay = N * 0.7f + SurvRng.FRandRange(0.f, 1.5f);
		Pending.Add(S);
		++N;
	}
	// Phase 4: every 4th watch from 12 opens with a Gloomwright in the middle lane (fixed lane: no new draw)
	if (K == 1 && Watch >= 12 && Watch % 4 == 0)
	{
		const FEnemyDef& GD = PrismData::Enemy(EEnemy::Gloomwright);
		FPendingSpawn S; S.Type = EEnemy::Gloomwright; S.Row = FMath::Min(2, Rows - 1); S.Delay = 3.f;
		Pending.Add(S);
		WaveHealth += (GD.HP + GD.Armor + ShieldWaveWeight * GD.Shield) * ActiveDiff().HPMult;
	}
	// every third watch ends on a boss from the pool, in order; each later lap of the pool comes back 20% tougher
	// (Bosses() 0-2 first, then the world bosses 4-6)
	if (K == WavesPerWatch && Watch % 3 == 0)
	{
		static const int32 VigilBossPool[] = { 0, 1, 2, 4, 5, 6, 7, 8 };   // Batch E: Scoriarch and Spanbreaker close the rotation
		constexpr int32 PoolN = UE_ARRAY_COUNT(VigilBossPool);
		const int32 Lap = (Watch / 3 - 1) / PoolN;
		if (FEnemy* B = SpawnBoss(VigilBossPool[(Watch / 3 - 1) % PoolN], SurvRng.RandRange(1, 3)))
		{
			B->HP *= 1.f + 0.2f * Lap;
			B->MaxHP = B->HP;
			WaveHealth += B->HP;
		}
	}
	WaveThreshold = (K == WavesPerWatch) ? 0.f : WaveHealth * SurvRng.FRandRange(WaveThresholdMin, WaveThresholdMax);
	if (K == 1) Say(FString::Printf(TEXT("Watch %d - the Murk stirs"), Watch), 2.5f, FLinearColor(0.98f, 0.82f, 0.35f));
	else if (K == WavesPerWatch && Watch % 3 != 0) Say(TEXT("Last wave of the watch!"), 2.5f, FLinearColor(1.f, 0.6f, 0.45f));
}

void APrismDirector::BeginRespite()
{
	bRespite = true;
	bRespiteCount = false;
	RespiteTimer = 0.f;
	SurvRespiteBase = SurvLoadout;
	bMendUsed = false;
	HoverRow = HoverCol = -1;
	if (SurvWatch > 0)
	{
		const int32 Bonus = 75 * SurvWatch;
		Glow += float(Bonus);
		Sfx(ESfx::Win, 0.6f);
		Say(FString::Printf(TEXT("Watch %d held! +%d Glow"), SurvWatch, Bonus), 4.f, FLinearColor(0.98f, 0.82f, 0.35f));
	}
}

void APrismDirector::TickRespite(float Dt)
{
	if (!bRespiteCount) return;
	RespiteTimer -= Dt;
	if (RespiteTimer <= 0.f) EndRespite();
}

void APrismDirector::HoldTheLine()
{
	if (!bRespite || bRespiteCount) return;
	if (SurvLoadout.Num() != SurvSlots) { Sfx(ESfx::Error); Say(TEXT("Pick six cards to hold the line"), 2.f, FLinearColor(1.f, 0.5f, 0.45f)); return; }
	bRespiteCount = true;
	RespiteTimer = 3.f;
	Sfx(ESfx::Click, 0.9f, 1.1f);
}

void APrismDirector::EndRespite()
{
	bRespite = false;
	bRespiteCount = false;
	RespiteTimer = 0.f;
	SurvWaveInWatch = 0;
	WaveTimer = (SurvWatch == 0) ? FirstWaveDelay : 5.f;
	SinceWave = 0.f;
	CallableWave = -1;
	SurvBannerLeft = 3.5f;
	Sfx(ESfx::Horn, 0.7f);
}

int32 APrismDirector::SurvSwaps() const
{
	int32 Swaps = 0;
	for (int32 C : SurvLoadout) if (!SurvRespiteBase.Contains(C)) ++Swaps;
	return Swaps;
}

void APrismDirector::ToggleSurvCard(int32 Index)
{
	if (!bRespite || bRespiteCount || !PrismData::CardUnits().IsValidIndex(Index)) return;
	if (SurvLoadout.Remove(Index) > 0) { Sfx(ESfx::Click, 0.8f, 0.9f); return; }
	if (SurvLoadout.Num() >= SurvSlots) { Sfx(ESfx::Error); return; }
	// before Watch 1 the pick is free; after that a Respite allows two new cards
	if (SurvWatch > 0 && !SurvRespiteBase.Contains(Index) && SurvSwaps() >= SurvMaxSwaps) { Sfx(ESfx::Error); return; }
	SurvLoadout.Add(Index);
	SurvLoadout.Sort();
	Sfx(ESfx::Click, 0.8f, 1.15f);
}

bool APrismDirector::CanMend() const
{
	if (!bRespite || SurvWatch <= 0 || bMendUsed || Glow < float(MendCost)) return false;
	for (int32 r = 0; r < Rows; ++r) if (!Pylon[r]) return true;
	return false;
}

bool APrismDirector::MendPylon()
{
	if (!CanMend()) { Sfx(ESfx::Error); return false; }
	for (int32 r = 0; r < Rows; ++r)
	{
		if (Pylon[r]) continue;
		// the lowest spent pylon is re-armed; one per Respite
		Pylon[r] = true;
		if (PylonPieces.IsValidIndex(r) && PylonPieces[r]) PylonPieces[r]->SetActorHiddenInGame(false);
		Glow -= float(MendCost);
		bMendUsed = true;
		Sfx(ESfx::Click, 0.9f, 1.3f);
		Say(FString::Printf(TEXT("Pylon %d mended"), r + 1), 2.f, FLinearColor(0.6f, 0.95f, 1.f));
		return true;
	}
	return false;
}

int32 APrismDirector::VigilFacetsFor(int32 Paid, int32 Watches)
{
	// watch i pays 2 + i Facets, once ever: only watches past the best paid record count
	int32 Sum = 0;
	for (int32 i = FMath::Max(0, Paid) + 1; i <= Watches; ++i) Sum += 2 + i;
	return Sum;
}

void APrismDirector::CompleteVigil()
{
	if (Mode != EMode::Survival || bVigilPaid) return;
	bVigilPaid = true;
	const int32 Award = VigilFacetsFor(SurvPaid, SurvWatch);   // pays only new watches once, so unscaled by FacetMult
	LastFacetAward = Award;
	Facets += Award;
	SurvPaid = FMath::Max(SurvPaid, SurvWatch);
	if (SurvWatch >= 5) GeodeTemper();   // a Vigil held to watch 5 counts as a won run
	for (int32 w = SurvBest + 1; w <= SurvWatch; ++w)   // every new best watch that is a multiple of 5 grows a nodule
		if (w % 5 == 0) GeodeGrant((w / 5) % PrismData::GeodeHues, FString::Printf(TEXT("V%d"), w));
	SurvBest = FMath::Max(SurvBest, SurvWatch);
	SaveMeta();   // gated: tests and dev flags never touch the real save
}

bool APrismDirector::TrialRowOpen(int32 Row) const
{
	for (const FRuleTile& R : BoardRules)
		if (R.Rule == EBoardRule::Seal && R.Row == Row && R.Col < 0 && R.Telegraph <= 0.f && R.Owner < 0) return false;
	return Row >= 0 && Row < Rows;
}

void APrismDirector::TickTrial(float Dt)
{
	const FTrialDef* T = CurTrial();
	if (!T) return;
	ShiftLerp = FMath::Max(0.f, ShiftLerp - Dt);

	if (T->Curio == ECurio::Shiftlight)
	{
		ShiftTimer -= Dt;
		// a defender held in the glove has no row to turn with: the turn waits until it is set down
		if (ShiftTimer <= 0.f && GloveHeld.Type == EUnit::None)
		{
			ShiftRows();
			ShiftTimer = ShiftEvery;
		}
	}

	if (T->Curio == ECurio::Weavechain)
	{
		// Weavechain: the set ultimate standing anywhere wins; the clock running out, or the drop budget
		// spent with no ultimate up and no way left to make one, loses
		TrialTimer = FMath::Max(0.f, TrialTimer - Dt);
		if (WeaveTargetUp())
		{
			Phase = EPhase::Won;
			Say(FString::Printf(TEXT("%s raised in %d drops (budget %d)!"), *PrismData::Unit(T->Target).Name, WeaveDrops, T->Par), 9999.f, FLinearColor(0.6f, 1.f, 0.7f), 2);
		}
		else if (TrialTimer <= 0.f || (WeaveRefuses() && GloveHeld.Type == EUnit::None && !WeaveGloveCanFinish()))
		{
			Phase = EPhase::Lost;
			TrialEndReason = TrialTimer <= 0.f ? TEXT("The weave's clock ran out") : TEXT("The drop budget ran out");
			Say(TrialEndReason, 9999.f, FLinearColor(1.f, 0.45f, 0.45f), 2);
		}
		return;
	}
	if (T->Curio == ECurio::PylonRelay)
	{
		TrialTimer = FMath::Max(0.f, TrialTimer - Dt);
		TickRelay(Dt);
		if (Phase == EPhase::Playing && TrialTimer <= 0.f)
		{
			Phase = EPhase::Lost;
			TrialEndReason = TEXT("The relay ran out of time");
			Say(TrialEndReason, 9999.f, FLinearColor(1.f, 0.45f, 0.45f), 2);
		}
		return;
	}

	switch (T->Win)
	{
	case ETrialWin::Fusions:
	{
		TrialTimer = FMath::Max(0.f, TrialTimer - Dt);
		bool bAll = KilnGoal.Num() > 0;
		for (int32 i = 0; i < KilnGoal.Num(); ++i)
			if (!KilnHave.IsValidIndex(i) || !KilnNeed.IsValidIndex(i) || KilnHave[i] < KilnNeed[i]) bAll = false;
		if (bAll)
		{
			Phase = EPhase::Won;
			Say(TEXT("The kiln is fired! Every order filled"), 9999.f, FLinearColor(0.6f, 1.f, 0.7f), 2);
		}
		else if (TrialTimer <= 0.f)
		{
			Phase = EPhase::Lost;
			TrialEndReason = TEXT("The kiln went cold");
			Say(TEXT("The kiln went cold"), 9999.f, FLinearColor(1.f, 0.45f, 0.45f), 2);
		}
		break;
	}
	case ETrialWin::Timer:
		TrialTimer = FMath::Max(0.f, TrialTimer - Dt);
		if (TrialTimer <= 0.f)
		{
			Phase = EPhase::Won;
			Say(TEXT("The Keep held until dawn! Victory"), 9999.f, FLinearColor(0.6f, 1.f, 0.7f), 2);
		}
		break;
	case ETrialWin::BossDown:
	{
		if (!bTrialBossOut)
		{
			// the waves come first; once the last is cleared the trial's giant walks on
			if (Wave >= T->WinValue && FieldClear())
			{
				bTrialBossOut = true;
				Wave = T->WinValue + 1;
				int32 Row = 2;
				while (!TrialRowOpen(Row) && Row < Rows - 1) ++Row;
				SpawnBoss(T->BossId, Row);
			}
			break;
		}
		bool bBossLive = false;
		for (const FEnemy& E : Enemies) if (!E.bDead && E.BossId >= 0) bBossLive = true;
		if (!bBossLive && FieldClear())
		{
			Phase = EPhase::Won;
			Say(TEXT("The giant has fallen! Victory"), 9999.f, FLinearColor(0.6f, 1.f, 0.7f), 2);
		}
		break;
	}
	default:   // Waves, Keep: hold every wave and clear the field
		if (Wave >= T->WinValue && FieldClear())
		{
			Phase = EPhase::Won;
			Say(TEXT("The Keep holds! Trial cleared"), 9999.f, FLinearColor(0.6f, 1.f, 0.7f), 2);
		}
		break;
	}
}

bool APrismDirector::WeaveRefuses() const
{
	const FTrialDef* T = CurTrial();
	return T && T->Curio == ECurio::Weavechain && T->Par > 0 && WeaveDrops >= T->Par;
}

bool APrismDirector::WeaveTargetUp() const
{
	const FTrialDef* T = CurTrial();
	if (!T || T->Target == EUnit::None) return false;
	for (int32 r = 0; r < Rows; ++r)
		for (int32 c = 0; c < FieldCols; ++c)
			if (Grid[r][c].Type == T->Target) return true;
	return false;
}

bool APrismDirector::WeaveGloveCanFinish() const
{
	// the budget counts card drops only: a glove fuse of two pieces already on the field can still finish it
	// Mirrors ResolveGloveDrop: one apex lifted from its own cell onto a different apex cell, by the same recipe lookup.
	// So a self-recipe (A + A) needs two A pieces, and a triad target (never a glove join) is never "finishable" here.
	const FTrialDef* T = CurTrial();
	if (!T || T->Target == EUnit::None) return false;
	for (int32 r = 0; r < Rows; ++r)
		for (int32 c = 0; c < FieldCols; ++c)
		{
			const EUnit Held = Grid[r][c].Type;
			if (PrismData::Tier(Held) != 2) continue;
			for (int32 r2 = 0; r2 < Rows; ++r2)
				for (int32 c2 = 0; c2 < FieldCols; ++c2)
				{
					if (r2 == r && c2 == c) continue;
					const EUnit Onto = Grid[r2][c2].Type;
					if (PrismData::Tier(Onto) != 2) continue;
					const int32 RIdx = PrismData::RecipeIndex(Onto, Held);
					if (RIdx >= 0 && PrismData::Recipes()[RIdx].Result == T->Target) return true;
				}
		}
	return false;
}

void APrismDirector::StartRelay()
{
	// the spark sets out from the Keep end of the first open lane and snakes edge to edge, lane by lane
	RelayRow = 0;
	while (RelayRow < Rows - 1 && !TrialRowOpen(RelayRow)) ++RelayRow;
	RelayX = 0.5f; RelayDir = 1; RelayHP = RelayMaxHP; RelayLegs = 0; bRelayStalled = false;
}

int32 APrismDirector::RelayLegsNeeded() const
{
	int32 Open = 0;
	for (int32 r = 0; r < Rows; ++r) if (TrialRowOpen(r)) ++Open;
	return Open;
}

void APrismDirector::TickRelay(float Dt)
{
	if (RelayHP <= 0.f) return;
	// a live foe on the spark's tile holds it in place and drains it (half its bite: the spark is not a wall)
	bRelayStalled = false;
	float Drain = 0.f;
	for (const FEnemy& E : Enemies)
		if (!E.bDead && !E.bUnder && E.Row == RelayRow && FMath::Abs(E.X - RelayX) < 0.5f)
		{
			bRelayStalled = true;
			Drain += 0.5f * PrismData::Enemy(E.Type).BiteDps;
		}
	if (bRelayStalled)
	{
		RelayHP = FMath::Max(0.f, RelayHP - Drain * Dt);
		if (RelayHP <= 0.f)
		{
			Phase = EPhase::Lost;
			TrialEndReason = TEXT("The relay spark guttered out");
			Sfx(ESfx::Error);
			Say(TrialEndReason, 9999.f, FLinearColor(1.f, 0.45f, 0.45f), 2);
		}
		return;
	}
	RelayX += RelaySpeed * RelayDir * Dt;
	const float Far = float(FieldCols) - 0.5f;
	if ((RelayDir > 0 && RelayX >= Far) || (RelayDir < 0 && RelayX <= 0.5f))
	{
		// a leg run: the spark hops to the next open lane and turns back the way it came
		RelayX = RelayDir > 0 ? Far : 0.5f;
		++RelayLegs;
		const int32 Open = RelayLegsNeeded();
		if (RelayLegs >= Open)
		{
			Phase = EPhase::Won;
			Say(FString::Printf(TEXT("The relay ran every lane with %d%% spark left!"), FMath::RoundToInt(100.f * RelayHP / RelayMaxHP)), 9999.f, FLinearColor(0.6f, 1.f, 0.7f), 2);
			return;
		}
		int32 Next = RelayRow + 1;
		while (Next < Rows && !TrialRowOpen(Next)) ++Next;
		RelayRow = FMath::Min(Next, Rows - 1);
		RelayDir = -RelayDir;
		Sfx(ESfx::Click, 0.8f, 1.3f);
		Pop(CellCenter(RelayRow, FMath::Clamp(FMath::FloorToInt(RelayX), 0, FieldCols - 1), 120.f), FString::Printf(TEXT("Leg %d/%d"), RelayLegs, Open), FLinearColor(0.6f, 0.9f, 1.f), 1.f);
	}
}

void APrismDirector::TickTrialWaves(float Dt)
{
	const FTrialDef* T = CurTrial();
	if (!T) return;
	TArray<int32> Open;
	for (int32 r = 0; r < Rows; ++r) if (TrialRowOpen(r)) Open.Add(r);
	if (Open.Num() == 0) return;

	if (T->Win == ETrialWin::Fusions || T->Win == ETrialWin::Timer)
	{
		// a clock trial has no wave count: a light trickle keeps the defenders honest
		WaveTimer -= Dt;
		if (WaveTimer > 0.f) return;
		WaveTimer = 18.f;
		Wave++;
		const int32 N = TrialRng.RandRange(1, 2) + (Wave >= 6 ? 1 : 0);
		for (int32 k = 0; k < N; ++k)
		{
			FPendingSpawn S;
			S.Type = T->Pool.Num() > 0 ? T->Pool[TrialRng.RandRange(0, T->Pool.Num() - 1)] : EEnemy::Murkling;
			S.Row = Open[TrialRng.RandRange(0, Open.Num() - 1)];
			S.Delay = k * 1.2f + TrialRng.FRandRange(0.f, 1.f);
			Pending.Add(S);
		}
		return;
	}

	if (Wave >= T->WinValue) return;   // every wave is out; TickTrial waits for the field to clear (or the boss)
	WaveTimer -= Dt;
	SinceWave += Dt;
	if (Wave > 0 && SinceWave >= WaveRushHold && RemainingWaveHealth() <= WaveThreshold)
		WaveTimer = FMath::Min(WaveTimer, WaveRushCountdown);
	if (bModeTest && Wave > 0 && FieldClear()) WaveTimer = FMath::Min(WaveTimer, 1.f);   // the harness skips dead air
	const int32 Next = Wave + 1;
	const bool bFlag = (Next % 10) == 0;
	if (bFlag && !bFlagWarned && WaveTimer <= FlagWarning)
	{
		bFlagWarned = true;
		Sfx(ESfx::Warn);
		Say(TEXT("A big wave is coming!"), 3.f, FLinearColor(1.f, 0.45f, 0.45f));
	}
	if (WaveTimer <= 0.f)
	{
		Wave = Next;
		SpawnTrialWave(Wave);
		WaveTimer = WaveInterval;
		SinceWave = 0.f;
		bFlagWarned = false;
	}
}

void APrismDirector::SpawnTrialWave(int32 W)
{
	const FTrialDef* T = CurTrial();
	if (!T) return;
	TArray<int32> Open;
	for (int32 r = 0; r < Rows; ++r) if (TrialRowOpen(r)) Open.Add(r);
	if (Open.Num() == 0) return;
	auto PickRow = [this, &Open, T]()
	{
		// Mirrorglass leans on the top half, so the mirrored lanes below are the reserve
		if (T->Curio == ECurio::Mirrorglass && TrialRng.FRand() < 0.7f)
		{
			TArray<int32> Top;
			for (int32 r : Open) if (r < Rows / 2) Top.Add(r);
			if (Top.Num() > 0) return Top[TrialRng.RandRange(0, Top.Num() - 1)];
		}
		return Open[TrialRng.RandRange(0, Open.Num() - 1)];
	};

	const bool bFlag = (W % 10) == 0;
	float Budget = WaveBudgetUnit * (1.f + FMath::FloorToFloat(0.8f * W));
	Budget *= ActiveDiff().BudgetMult;
	Budget *= float(FieldCols) / float(PrismConst::Cols);
	if (bFlag) Budget = FMath::CeilToFloat(Budget * FlagMultiplier);

	// the trial's own pool, or the Standard roll; its new foes join from the second wave
	TArray<EEnemy> Pool;
	if (T->Pool.Num() > 0) Pool = T->Pool;
	else Pool = { EEnemy::Murkling, EEnemy::Shellback, EEnemy::Skitter, EEnemy::Ironhusk, EEnemy::Brute,
		EEnemy::Pagehusk, EEnemy::Doorguard, EEnemy::Charger, EEnemy::Imp,
		EEnemy::Vaulter, EEnemy::Drifter, EEnemy::Burrower };
	if (W >= 2) for (EEnemy E : T->NewFoes) Pool.AddUnique(E);
	const bool bOwnPool = T->Pool.Num() > 0;

	int32 N = 0;
	WaveHealth = 0.f;
	if (bFlag)
	{
		const FEnemyDef& FD = PrismData::Enemy(EEnemy::Flagbearer);
		FPendingSpawn S; S.Type = EEnemy::Flagbearer; S.Row = PickRow(); S.Delay = 0.f;
		Pending.Add(S);
		Budget -= FD.Points;
		WaveHealth += FD.HP * ActiveDiff().HPMult;
		++N;
	}
	while (N < 200)
	{
		// an authored pool ignores FirstWave (the trial chose its foes); the Standard roll keeps it
		int32 Total = 0;
		for (EEnemy P : Pool)
		{
			const FEnemyDef& D = PrismData::Enemy(P);
			if ((bOwnPool || D.FirstWave <= W) && D.Points <= Budget) Total += FMath::Max(1, D.Weight);
		}
		if (Total == 0) break;
		int32 Roll = TrialRng.RandRange(0, Total - 1);
		EEnemy Chosen = Pool[0];
		for (EEnemy P : Pool)
		{
			const FEnemyDef& D = PrismData::Enemy(P);
			if ((!bOwnPool && D.FirstWave > W) || D.Points > Budget) continue;
			const int32 Wt = FMath::Max(1, D.Weight);
			if (Roll < Wt) { Chosen = P; break; }
			Roll -= Wt;
		}
		const FEnemyDef& CD = PrismData::Enemy(Chosen);
		Budget -= FMath::Max(1, CD.Points);
		WaveHealth += (CD.HP + CD.Armor + ShieldWaveWeight * CD.Shield) * ActiveDiff().HPMult;
		FPendingSpawn S;
		S.Type = Chosen;
		S.Row = PickRow();
		S.Delay = (bFlag ? N * 0.35f : N * 0.7f) + TrialRng.FRandRange(0.f, 1.5f);
		Pending.Add(S);
		++N;
	}
	if (N == 0)
	{
		// a wave always brings someone
		FPendingSpawn S; S.Type = Pool.Num() > 0 ? Pool[0] : EEnemy::Murkling; S.Row = PickRow(); S.Delay = 0.f;
		Pending.Add(S);
		WaveHealth += PrismData::Enemy(S.Type).HP * ActiveDiff().HPMult;
	}
	WaveThreshold = (((W + 1) % 10 == 0) || W >= T->WinValue) ? 0.f : WaveHealth * TrialRng.FRandRange(WaveThresholdMin, WaveThresholdMax);
	if (W == 1) Say(TEXT("The Murk is coming..."), 3.f, FLinearColor(0.85f, 0.7f, 1.f));
	else if (W == T->WinValue && T->Win != ETrialWin::BossDown) Say(TEXT("Final wave of the trial!"), 3.f, FLinearColor(1.f, 0.4f, 0.6f));
}

void APrismDirector::ShiftRows()
{
	// Shiftlight: every defender slides one row down; the last row wraps round to the top
	TArray<FDefender> Tmp;
	Tmp.SetNum(Rows * FieldCols);
	for (int32 r = 0; r < Rows; ++r)
		for (int32 c = 0; c < FieldCols; ++c)
			Tmp[((r + 1) % Rows) * FieldCols + c] = Grid[r][c];
	for (int32 r = 0; r < Rows; ++r)
		for (int32 c = 0; c < FieldCols; ++c)
		{
			Grid[r][c] = Tmp[r * FieldCols + c];
			if (Grid[r][c].Piece) { Grid[r][c].Piece->SetActorLocation(CellCenter(r, c, 0.f)); Grid[r][c].Piece->Kick(0.6f); }
		}
	ShiftCount++;
	ShiftLerp = 0.6f;
	for (int32 r = 0; r < Rows; ++r) SpawnRing(CellCenter(r, 0, 6.f) - FVector(Tile * 0.6f, 0.f, 0.f), 0.8f, FLinearColor(0.55f, 0.85f, 1.f) * 2.f, 0.5f, 1.8f);
	Say(TEXT("The Keep turns!"), 2.f, FLinearColor(0.55f, 0.85f, 1.f));
	Sfx(ESfx::Warn);
}

bool APrismDirector::MirrorAgrees(int32 Row, int32 Col, EUnit CardType, EDrop Kind, int32 RIdx) const
{
	// Mirrorglass: the mirrored cell must take the same drop the same way (same kind, same fusion) and accept the unit
	const int32 MRow = Rows - 1 - Row;
	if (MRow == Row || MRow < 0 || MRow >= Rows) return true;   // the middle lane is its own mirror
	if (Kind != EDrop::Place && Kind != EDrop::RankUp && Kind != EDrop::Fuse) return true;   // refused on its own anyway
	const FDefender& M = Grid[MRow][Col];
	int32 MIdx = -1;
	if (PrismData::ResolveCardDrop(M.Type, M.Level, CardType, bForceRankHeld, MIdx) != Kind) return false;
	if (Kind == EDrop::Fuse && (!PrismData::Recipes().IsValidIndex(MIdx) || !PrismData::Recipes().IsValidIndex(RIdx)
		|| PrismData::Recipes()[MIdx].Result != PrismData::Recipes()[RIdx].Result)) return false;
	int32 Raft = 0;
	FString Why;
	return CanStandOn(MRow, Col, CardType, M.Type == EUnit::None, -1, Raft, Why);
}

void APrismDirector::MirrorDrop(int32 Row, int32 Col, int32 Card, EDrop Kind)
{
	// Mirrorglass: a drop is repeated, free, in the lane mirrored across the board's middle
	const int32 MRow = Rows - 1 - Row;
	if (MRow == Row || MRow < 0 || MRow >= Rows) return;
	if (!PrismData::CardUnits().IsValidIndex(Card)) return;
	if (Kind != EDrop::Place && Kind != EDrop::RankUp && Kind != EDrop::Fuse) return;
	const EUnit CardType = PrismData::CardUnits()[Card];
	FDefender& Cell = Grid[MRow][Col];
	int32 RIdx = -1;
	// the mirror copies only the same kind of drop; a mismatched cell is left alone
	if (PrismData::ResolveCardDrop(Cell.Type, Cell.Level, CardType, bForceRankHeld, RIdx) != Kind) return;
	int32 Raft = 0;
	FString Why;
	if (!CanStandOn(MRow, Col, CardType, Cell.Type == EUnit::None, -1, Raft, Why)) return;
	switch (Kind)
	{
	case EDrop::Place:
		PlaceUnit(MRow, Col, CardType);
		break;
	case EDrop::RankUp:
		Cell.Level++;
		Cell.HP = MaxHP(Cell);
		if (Cell.Piece)
		{
			Cell.Piece->SetBaseScale(FVector(1.f + 0.12f * float(Cell.Level - 1)));
			Cell.Piece->SetBrightness(1.f + 0.28f * float(Cell.Level - 1));
			Cell.Piece->Kick(1.f);
			Cell.Piece->Flash(0.3f);
		}
		break;
	case EDrop::Fuse:
	{
		const EUnit WasType = Cell.Type;
		FHoneIn In; In.Add(Cell); In.AddCard();
		PlaceUnit(MRow, Col, PrismData::Recipes()[RIdx].Result);
		ApplyHone(MRow, Col, In);
		Fusions++;
		CelebrateFusion(MRow, Col, RIdx, WasType);
		break;
	}
	default: return;
	}
	MirrorCount++;
	SpawnRing(CellCenter(MRow, Col, 6.f), 1.0f, FLinearColor(0.75f, 0.9f, 1.f) * 2.5f, 0.55f, 2.f);
	Pop(CellCenter(MRow, Col, 120.f), TEXT("Mirrored"), FLinearColor(0.75f, 0.9f, 1.f), 0.9f);
}

// a thawed defender goes back to its resting look: normal pace, and the brightness PlaceUnit / rank-up gave it
static void ThawPiece(FDefender& Df)
{
	Df.FrozenLeft = 0.f;
	Df.FreezeClicks = 0;
	if (!Df.Piece) return;
	const FUnitDef& D = PrismData::Unit(Df.Type);
	Df.Piece->SetRate(1.f);
	float Bright = 1.f + 0.28f * float(Df.Level - 1);
	if (Df.Level <= 1 && PrismData::Tier(Df.Type) == 3) Bright = 1.4f;
	else if (D.bMine && D.ArmTime > 0.f) Bright = Df.bArmed ? 1.6f : 0.35f;
	Df.Piece->SetBrightness(Bright);
}

// the defenders a Freeze takes, in a fixed order: dearest card first, then the lowest row, then the lowest column
static void FreezeTargets(const APrismDirector& Dr, int32 Count, TArray<FIntPoint>& Out)
{
	struct FCand { int32 Cost; int32 R; int32 C; };
	TArray<FCand> Cands;
	for (int32 r = 0; r < PrismConst::Rows; ++r)
		for (int32 c = 0; c < Dr.FieldCols; ++c)
		{
			const FDefender& Df = Dr.Grid[r][c];
			if (Df.Type == EUnit::None || Df.FrozenLeft > 0.f) continue;
			bool bMarked = false;
			for (const FRuleTile& T : Dr.BoardRules)
				if (T.Rule == EBoardRule::Freeze && T.Row == r && T.Col == c) { bMarked = true; break; }
			if (!bMarked) Cands.Add({ PrismData::Unit(Df.Type).Cost, r, c });
		}
	Cands.Sort([](const FCand& A, const FCand& B)
	{
		if (A.Cost != B.Cost) return A.Cost > B.Cost;
		if (A.R != B.R) return A.R < B.R;
		return A.C < B.C;
	});
	for (int32 i = 0; i < Cands.Num() && Out.Num() < Count; ++i) Out.Add(FIntPoint(Cands[i].C, Cands[i].R));
}

void APrismDirector::ClearBoardRules()
{
	// undo every tile that took hold (thaw frozen defenders, unlock cards) before dropping them
	const TArray<FRuleTile> Old = BoardRules;
	BoardRules.Reset();
	for (const FRuleTile& T : Old) UndoRuleTile(T);
	LockedCards.Reset();
	TempLights.Reset();
	Lights.Reset();
	BossShoutLeft = 0.f;
	InterruptLeft = 0.f;
}

void APrismDirector::LiftBossRules(int32 OwnerId)
{
	for (int32 i = BoardRules.Num() - 1; i >= 0; --i)
	{
		if (BoardRules[i].Owner != OwnerId) continue;
		const FRuleTile Gone = BoardRules[i];
		BoardRules.RemoveAt(i);
		UndoRuleTile(Gone);
	}
}

void APrismDirector::TickRules(float Dt)
{
	for (int32 i = BoardRules.Num() - 1; i >= 0; --i)
	{
		FRuleTile& T = BoardRules[i];
		if (T.Telegraph > 0.f)
		{
			T.Telegraph -= Dt;
			if (T.Telegraph <= 0.f) { T.Telegraph = 0.f; ApplyRule(T); }
			continue;
		}
		bool bDone = false;
		if (T.TimeLeft >= 0.f) { T.TimeLeft -= Dt; bDone = T.TimeLeft <= 0.f; }
		// a freeze also ends once its defender has thawed (cracked free, or gone from the cell)
		if (T.Rule == EBoardRule::Freeze && T.Row >= 0 && T.Col >= 0 && Grid[T.Row][T.Col].FrozenLeft <= 0.f) bDone = true;
		if (bDone)
		{
			const FRuleTile Gone = T;
			BoardRules.RemoveAt(i);
			UndoRuleTile(Gone);
		}
	}
	for (FTempLight& L : TempLights) L.TimeLeft -= Dt;
	TempLights.RemoveAll([](const FTempLight& L) { return L.TimeLeft <= 0.f; });
	InterruptLeft = FMath::Max(0.f, InterruptLeft - Dt);
	BossShoutLeft = FMath::Max(0.f, BossShoutLeft - Dt);
	bool bDark = false;
	for (int32 r = 0; r < Rows && !bDark; ++r) bDark = HasRule(EBoardRule::Darken, r);
	if (bDark) RebuildLights();
	else Lights.Reset();
}

void APrismDirector::TickSky(float Dt)
{
	SkyTimer -= Dt;
	if (SkyTimer <= 0.f && CurBoard != EBoard::Night)   // Night boards get no glow from the sky
	{
		SkyTimer = (Mode == EMode::BossRush) ? SkyMoteIntervalBossRush : SkyMoteInterval;
		if (!AnyRuleLive(EBoardRule::Eclipse))   // an Eclipse holds: this mote never falls
		{
			const FVector At = CellCenter(Rng.RandRange(0, Rows - 1), Rng.RandRange(SkyMoteFirstCol, FieldCols - 1), 650.f) + FVector(Rng.FRandRange(-30.f, 30.f), Rng.FRandRange(-20.f, 20.f), 0.f);
			SpawnMote(At, SkyMoteValue, true);
		}
	}
}

void APrismDirector::ApplyRule(FRuleTile& T)
{
	switch (T.Rule)
	{
	case EBoardRule::Freeze:
	{
		const bool bCellOk = T.Row >= 0 && T.Row < Rows && T.Col >= 0 && T.Col < FieldCols;
		if (!bCellOk || Grid[T.Row][T.Col].Type == EUnit::None || Grid[T.Row][T.Col].FrozenLeft > 0.f)
		{
			// the marked defender is gone (or already iced): the frost finds the next one in line
			T.Row = T.Col = -1;
			TArray<FIntPoint> Pick;
			FreezeTargets(*this, 1, Pick);
			if (Pick.Num() == 0) { T.TimeLeft = 0.f; return; }
			T.Row = Pick[0].Y; T.Col = Pick[0].X;
		}
		FDefender& Df = Grid[T.Row][T.Col];
		Df.FrozenLeft = T.TimeLeft > 0.f ? T.TimeLeft : 6.f;
		Df.FreezeClicks = 0;
		if (Df.Piece) { Df.Piece->SetRate(0.f); Df.Piece->SetBrightness(2.f); Df.Piece->Flash(0.3f); }
		SpawnRing(CellCenter(T.Row, T.Col, 6.f), 0.9f, FLinearColor(0.6f, 0.9f, 1.6f), 0.5f, 1.8f);
		SpawnSparks(CellCenter(T.Row, T.Col, 50.f), FLinearColor(0.7f, 0.95f, 1.8f), 12, 200.f, 0.06f);
		Sfx(ESfx::Freeze, 0.8f, 0.9f);
		break;
	}
	case EBoardRule::Lock:
		if (PrismData::CardUnits().IsValidIndex(T.Col))
		{
			LockedCards.AddUnique(T.Col);
			if (SelectedCard == T.Col) SelectedCard = -1;
			if (HeldUnit() == T.Col && SelectedBelt >= 0) SelectedBelt = -1;
		}
		Sfx(ESfx::Error, 0.7f, 0.8f);
		break;
	case EBoardRule::Flood:
	{
		// the sea rolls in: a raft is needed from now on, and whatever already stands there takes a soaking
		for (int32 r = 0; r < Rows; ++r)
		{
			if (T.Row >= 0 && r != T.Row) continue;
			for (int32 c = 0; c < FieldCols; ++c)
			{
				if (T.Col >= 0 && c != T.Col) continue;
				SpawnFx(CellCenter(r, c, 20.f), 0.8f, FLinearColor(0.25f, 0.6f, 1.2f, 0.6f), 0.6f + 0.03f * c, 1.6f);
				FDefender& Df = Grid[r][c];
				if (Df.Type == EUnit::None) continue;
				Df.HP -= 0.4f * MaxHP(Df);
				if (Df.Piece) Df.Piece->Flash(0.2f);
				if (Df.HP <= 0.f) RemoveUnit(r, c);
			}
		}
		Sfx(ESfx::Mist, 1.f, 0.7f);
		break;
	}
	case EBoardRule::Eclipse:
		// the sky goes out (TickSky checks AnyRuleLive) and producers in the ruled rows rest (TickDefenders)
		for (int32 r = 0; r < Rows; ++r)
		{
			if (T.Row >= 0 && r != T.Row) continue;
			SpawnFx(CellCenter(r, FieldCols / 2, 30.f), 1.2f, FLinearColor(0.9f, 0.55f, 0.15f, 0.5f), 0.7f, 2.f);
		}
		Sfx(ESfx::Mist, 0.9f, 0.5f);
		break;
	case EBoardRule::Shroud:
		Sfx(ESfx::Mist, 1.f, 0.6f);
		break;
	case EBoardRule::Stride:
	{
		// copy what we need first: the seal tiles below are added after T may have moved
		const int32 ToRow = T.Row, OwnerUid = T.Owner;
		TArray<FRuleTile> Seals;
		for (FEnemy& E : Enemies)
		{
			if (E.bDead || E.BossId < 0 || E.Uid != OwnerUid) continue;
			if (E.ShiftT >= 0.f || ToRow < 0 || ToRow >= Rows || ToRow == E.Row) break;   // already sliding, or nowhere to go
			const int32 Col = FMath::Clamp(FMath::FloorToInt(E.X), 0, FieldCols - 1);
			for (int32 r = FMath::Min(E.Row, ToRow); r <= FMath::Max(E.Row, ToRow); ++r)
			{
				FRuleTile Sl; Sl.Rule = EBoardRule::Seal; Sl.Row = r; Sl.Col = Col; Sl.TimeLeft = 6.f; Sl.Telegraph = 0.f; Sl.Owner = OwnerUid;
				Seals.Add(Sl);
				SpawnFx(CellCenter(r, Col, 20.f), 0.7f, FLinearColor(0.3f, 0.95f, 0.85f, 0.6f), 0.5f, 1.6f);
			}
			E.ShiftFrom = E.Row; E.ShiftTo = ToRow; E.ShiftT = 0.f; E.bBiting = false;
			break;
		}
		BoardRules.Append(Seals);
		Sfx(ESfx::Smash, 0.8f, 0.6f);
		break;
	}
	default:
		Sfx(ESfx::Fuse, 0.7f, 0.7f);
		break;
	}
}

void APrismDirector::UndoRuleTile(const FRuleTile& T)
{
	if (T.Telegraph > 0.f) return;   // only a warning so far: nothing to undo
	if (T.Rule == EBoardRule::Freeze && T.Row >= 0 && T.Row < Rows && T.Col >= 0 && T.Col < MaxCols)
	{
		FDefender& Df = Grid[T.Row][T.Col];
		if (Df.FrozenLeft > 0.f) ThawPiece(Df);
	}
	else if (T.Rule == EBoardRule::Lock)
	{
		for (const FRuleTile& O : BoardRules)
			if (O.Rule == EBoardRule::Lock && O.Col == T.Col && O.Telegraph <= 0.f) return;   // still held by another lock
		LockedCards.Remove(T.Col);
	}
}

bool APrismDirector::IsLit(float X, int32 Row) const
{
	if (!HasRule(EBoardRule::Darken, Row)) return true;
	if (Row >= 0 && Row < Rows && Pylon[Row] && X < 1.f) return true;   // an armed pylon lights the first column
	for (const FLight& L : Lights)
	{
		const float Dx = X - L.X, Dy = float(Row) - L.Row;
		if (Dx * Dx + Dy * Dy <= L.Radius * L.Radius) return true;
	}
	return false;
}

void APrismDirector::RebuildLights()
{
	Lights.Reset();
	auto NearDark = [this](float LRow, float Rad)
	{
		for (int32 rr = 0; rr < Rows; ++rr)
			if (FMath::Abs(float(rr) - LRow) <= Rad && HasRule(EBoardRule::Darken, rr)) return true;
		return false;
	};
	auto AddLight = [this, &NearDark](float LX, float LRow, float Rad)
	{
		if (Lights.Num() >= MaxDarkLights || !NearDark(LRow, Rad)) return;
		FLight L; L.X = LX; L.Row = LRow; L.Radius = Rad;
		Lights.Add(L);
	};
	for (const FTempLight& TL : TempLights) AddLight(TL.X, float(TL.Row), TL.Radius);
	// Wispwalk: a wisp drifts over the dark board on its own slow path, and every light reaches a little further
	const bool bWisp = CurTrial() && CurTrial()->Curio == ECurio::Wispwalk;
	if (bWisp) AddLight(0.5f * FieldCols + 0.42f * FieldCols * FMath::Sin(RunTime * 0.35f), 2.5f + 2.5f * FMath::Sin(RunTime * 0.23f), WispRadius);
	for (int32 r = 0; r < Rows; ++r)
		for (int32 c = 0; c < FieldCols; ++c)
			if (Grid[r][c].Type == EUnit::Spark) AddLight(c + 0.5f, float(r), bWisp ? 3.f : 2.5f);
	for (int32 r = 0; r < Rows; ++r)
		for (int32 c = 0; c < FieldCols; ++c)
			if (Grid[r][c].Type == EUnit::Glowbud || Grid[r][c].Type == EUnit::TwinGlowbud) AddLight(c + 0.5f, float(r), bWisp ? 2.5f : 1.5f);
}

int32 APrismDirector::FindBoss(const FString& Name)
{
	auto Squash = [](const FString& In)
	{
		FString Out;
		for (int32 i = 0; i < In.Len(); ++i)
		{
			const TCHAR Ch = In[i];
			if (Ch != TEXT(' ') && Ch != TEXT('-') && Ch != TEXT('_')) Out.AppendChar(Ch);
		}
		return Out;
	};
	const FString Want = Squash(Name);
	if (Want.IsEmpty()) return -1;
	const TArray<FBossDef>& All = PrismData::Bosses();
	for (int32 i = 0; i < All.Num(); ++i)
		if (Squash(All[i].Name).Equals(Want, ESearchCase::IgnoreCase)) return i;
	return -1;
}

FEnemy* APrismDirector::SpawnBoss(int32 BossIdx, int32 Row)
{
	const TArray<FBossDef>& All = PrismData::Bosses();
	if (!All.IsValidIndex(BossIdx)) return nullptr;
	const FBossDef& BD = All[BossIdx];
	// the boss's own stream: its rows and cells never draw on the wave Rng
	BossRng.Initialize(20261103 ^ (BossIdx * 104729));
	FEnemy& Bs = SpawnEnemy(BD.Body, FMath::Clamp(Row, 0, Rows - 1), SpawnEdgeX());
	Bs.HP = BD.HP * ActiveDiff().HPMult;
	Bs.MaxHP = Bs.HP;
	Bs.SpeedMult = BD.Speed;
	Bs.BossId = BossIdx;
	Bs.BossStage = 0;
	Bs.CastLeft = 0.f;
	Bs.Uid = NextBossUid++;
	if (Bs.Piece)
	{
		TArray<FLinearColor> Tinted = Bs.Piece->BaseColors;   // one material pass instead of one per part
		for (FLinearColor& Tc : Tinted) Tc = FMath::Lerp(Tc, BD.Tint, 0.55f);
		Bs.Piece->SetAllColors(Tinted);
		Bs.Piece->SetBaseScale(FVector(PrismData::Enemy(BD.Body).Scale * BD.Scale));
	}
	const FVector At(Bs.X * Tile, LaneY(Bs.Row), 6.f);
	SpawnRing(At, 1.4f, BD.Tint * 2.f, 0.7f, 2.4f);
	Shake(0.35f);
	Say(FString::Printf(TEXT("%s approaches!"), *BD.Name), 3.f, BD.Tint, 2);
	if (BD.Escort.Num() > 0 && BD.Escort[0] != EEnemy::Count) SplitQueue.Add({ BoardEscort(BD.Escort[0], CurBoard), Bs.Row, Bs.X + 0.6f });   // Count = no escort in that slot
	return &Bs;
}

void APrismDirector::BeginBossPhase(FEnemy& E)
{
	const TArray<FBossDef>& All = PrismData::Bosses();
	if (!All.IsValidIndex(E.BossId)) return;
	const FBossDef& BD = All[E.BossId];
	if (E.BossStage >= BD.Phases.Num()) return;
	const int32 BossUid = E.Uid;
	if (E.CastLeft > 0.f)
	{
		// knocked under the next threshold mid-cast: the pending tiles never land
		BoardRules.RemoveAll([BossUid](const FRuleTile& T) { return T.Owner == BossUid && T.Telegraph > 0.f; });
		InterruptLeft = 1.6f;
		Pop(FVector(E.X * Tile, LaneY(E.Row), 160.f), TEXT("Interrupted!"), FLinearColor(1.f, 0.85f, 0.4f), 1.3f);
		Sfx(ESfx::Smash, 1.f, 0.7f);
	}
	const FBossPhase& Ph = BD.Phases[E.BossStage];
	E.BossStage++;
	const float CastT = FMath::Max(0.1f, Ph.CastTime);
	E.CastLeft = CastT;
	BossShout = Ph.Shout;
	BossShoutLeft = CastT + 1.5f;
	const int32 BossRow = E.Row;
	auto Lay = [this, BossUid, CastT, BossRow](EBoardRule R, int32 Count, float Dur)
	{
		auto AddTile = [this, BossUid, CastT, Dur, R](int32 TRow, int32 TCol)
		{
			FRuleTile T; T.Rule = R; T.Row = TRow; T.Col = TCol; T.TimeLeft = Dur; T.Telegraph = CastT; T.Owner = BossUid;
			BoardRules.Add(T);
		};
		auto Already = [this, R](int32 TRow, int32 TCol)
		{
			for (const FRuleTile& T : BoardRules) if (T.Rule == R && T.Row == TRow && T.Col == TCol) return true;
			return false;
		};
		switch (R)
		{
		case EBoardRule::Freeze:
		{
			TArray<FIntPoint> Pick;
			FreezeTargets(*this, Count, Pick);
			for (const FIntPoint& P : Pick) AddTile(P.Y, P.X);
			break;
		}
		case EBoardRule::Lock:
		{
			TArray<int32> Cards;
			for (int32 i = 0; i < PrismData::CardUnits().Num(); ++i)
				if (LockCandidate(i) && !Already(-1, i)) Cards.Add(i);
			Cards.Sort([](int32 A, int32 B)
			{
				const int32 Ca = PrismData::Unit(PrismData::CardUnits()[A]).Cost, Cb = PrismData::Unit(PrismData::CardUnits()[B]).Cost;
				return Ca != Cb ? Ca > Cb : A < B;
			});
			for (int32 i = 0; i < Cards.Num() && i < Count; ++i) AddTile(-1, Cards[i]);
			break;
		}
		case EBoardRule::Flood:
		case EBoardRule::Reverse:
		{
			TArray<int32> Open;
			for (int32 r = 0; r < Rows; ++r)
			{
				if (Already(r, -1)) continue;
				if (R == EBoardRule::Flood && (r == BossRow || IsWater(r))) continue;   // never drown the boss's own lane
				Open.Add(r);
			}
			for (int32 k = 0; k < Count && Open.Num() > 0; ++k)
			{
				const int32 Pick = BossRng.RandRange(0, Open.Num() - 1);
				AddTile(Open[Pick], -1);
				Open.RemoveAt(Pick);
			}
			break;
		}
		case EBoardRule::Seal:
		{
			TArray<int32> Open;
			for (int32 c = 1; c <= FieldCols - 2; ++c)
				if (!Already(BossRow, c) && !HasRule(EBoardRule::Seal, BossRow, c)) Open.Add(c);
			for (int32 k = 0; k < Count && Open.Num() > 0; ++k)
			{
				const int32 Pick = BossRng.RandRange(0, Open.Num() - 1);
				AddTile(BossRow, Open[Pick]);
				Open.RemoveAt(Pick);
			}
			break;
		}
		case EBoardRule::Darken:
			AddTile(-1, -1);
			break;
		case EBoardRule::Eclipse:
		{
			if (Count >= Rows) { AddTile(-1, -1); break; }
			TArray<int32> Open;
			for (int32 r = 0; r < Rows; ++r) if (!Already(r, -1)) Open.Add(r);
			for (int32 k = 0; k < Count && Open.Num() > 0; ++k)
			{
				const int32 Pick = BossRng.RandRange(0, Open.Num() - 1);
				AddTile(Open[Pick], -1);
				Open.RemoveAt(Pick);
			}
			break;
		}
		case EBoardRule::Shroud:
		{
			// the fog edge (or the field's own edge on a clear board) creeps Count columns toward the Keep
			const int32 BaseEdge = CurBoard == EBoard::Fog ? FieldCols - PrismConst::FogCols : FieldCols;
			AddTile(-1, FMath::Max(2, BaseEdge - Count));
			break;
		}
		case EBoardRule::Stride:
		{
			// each stride heads for the busiest lane it is not already in; strides land a second apart
			int32 Prev = BossRow;
			for (int32 k = 0; k < Count; ++k)
			{
				int32 Best = -1, BestN = -1;
				for (int32 r = 0; r < Rows; ++r)
				{
					if (r == Prev) continue;
					int32 N = 0;
					for (int32 c = 0; c < FieldCols; ++c) if (Grid[r][c].Type != EUnit::None) N++;
					if (N > BestN || (N == BestN && BossRng.RandRange(0, 1) == 0)) { Best = r; BestN = N; }
				}
				if (Best < 0) break;
				FRuleTile T; T.Rule = R; T.Row = Best; T.Col = -1; T.TimeLeft = FMath::Max(0.1f, Dur); T.Telegraph = CastT + 1.f * k; T.Owner = BossUid;
				BoardRules.Add(T);
				Prev = Best;
			}
			break;
		}
		default:
			break;
		}
	};
	Lay(Ph.Rule, Ph.Count, Ph.Duration);
	if (Ph.Rule2 != EBoardRule::None) Lay(Ph.Rule2, Ph.Count2, Ph.Duration2);
	if (BD.Escort.IsValidIndex(E.BossStage) && BD.Escort[E.BossStage] != EEnemy::Count) SplitQueue.Add({ BoardEscort(BD.Escort[E.BossStage], CurBoard), E.Row, E.X + 0.6f });
	SpawnRing(FVector(E.X * Tile, LaneY(E.Row), 6.f), 1.6f, BD.Tint * 2.2f, 0.8f, 2.6f);
	Sfx(ESfx::Fuse, 1.f, 0.6f);
}

void APrismDirector::ToggleShop()
{
	if (Phase != EPhase::Title) return;
	const bool bFromMap = bCampaign;
	CloseTitleOverlays(&bShop);
	bShop = !bShop;
	if (bShop) bShopFromCampaign = bFromMap;
	else { bCampaign = bShopFromCampaign; bShopFromCampaign = false; }   // back to the map it was opened from
	CampaignPick = -1;
	Sfx(ESfx::Click, 0.8f, bShop ? 1.15f : 0.9f);
}

bool APrismDirector::BuyRecipeGate(int32 Row)
{
	if (Row < 0 || Row >= GateItems) return false;
	const int32 Cost = GateItemCost(Row);
	if (GateItemOwned(Row) || Facets < Cost) { Sfx(ESfx::Error); return false; }
	Facets -= Cost;
	P4Bought |= 1u << (GateItemGate(Row) - 1);
	SaveMeta();
	PrismData::SetP4Mask(ComputeP4Mask());
	Sfx(ESfx::Collect, 0.9f, 1.3f);
	return true;
}

bool APrismDirector::BuyItem(int32 Item)
{
	if (Item < 0 || Item >= PrismData::NumItems) return false;
	const int32 Cost = PrismData::ShopCost(ItemRanks[Item]);
	if (Cost < 0 || Facets < Cost) { Sfx(ESfx::Error); return false; }
	Facets -= Cost;
	++ItemRanks[Item];
	SaveMeta();
	Sfx(ESfx::Collect, 0.9f, 1.f + 0.1f * ItemRanks[Item]);
	return true;
}

FBox2D APrismDirector::ShopButtonRect() const
{
	// top-right corner of the Campaign map header
	const float s = UiScale();
	const FBox2D P = CampaignPanelRect();
	return FBox2D(FVector2D(P.Max.X - 196 * s, P.Min.Y + 24 * s), FVector2D(P.Max.X - 24 * s, P.Min.Y + 56 * s));
}

FBox2D APrismDirector::ShopPanelRect() const
{
	const float s = UiScale();
	const FVector2D C(ViewSize.X * 0.5f, ViewSize.Y * 0.5f + 8 * s);
	// tall enough for the three items, the three recipe gates and the footer under them
	return FBox2D(C - FVector2D(340 * s, 300 * s), C + FVector2D(340 * s, 300 * s));
}

FBox2D APrismDirector::ShopBuyRect(int32 Item) const
{
	// right end of the item's row; rows start under the title rule, 74 apart (rows 3..5 are the recipe gates)
	const float s = UiScale();
	const FBox2D P = ShopPanelRect();
	const float Cy = float(P.Min.Y) + (92 + 34) * s + Item * 74 * s;
	return FBox2D(FVector2D(P.Max.X - 168 * s, Cy - 18 * s), FVector2D(P.Max.X - 44 * s, Cy + 18 * s));
}

bool APrismDirector::CardUnlocked(int32 CardIdx) const
{
	if (PrismData::StarterCards().Contains(CardIdx)) return true;
	const TArray<FLevelDef>& L = PrismData::Levels();
	for (int32 j = 0; j < CampaignCleared && j < L.Num(); ++j)
		if (L[j].Unlock == CardIdx) return true;
	return false;
}

void APrismDirector::AutoLoadout(int32 Level)
{
	CampaignLoadout.Reset();
	if (!PrismData::Levels().IsValidIndex(Level)) return;
	const FLevelDef& L = PrismData::Levels()[Level];
	const TArray<EUnit>& Cards = PrismData::CardUnits();
	// on a roof only lobbers and non-shooters can go on bare slate (see TryPlace): lobbers claim slots
	// first (the only damage that works there), then non-shooters, then the rest; every other board
	// fills the slots in card order
	auto Rank = [&](int32 i)
	{
		const FUnitDef& U = PrismData::Unit(Cards[i]);
		if (L.Board != EBoard::Roof) return 0;
		return U.bLobbed ? 0 : (U.Bolts == 0 ? 1 : 2);
	};
	for (int32 Pass = 0; Pass < 3; ++Pass)
		for (int32 i = 0; i < Cards.Num() && CampaignLoadout.Num() < L.Slots; ++i)
			if (CardUnlocked(i) && Rank(i) == Pass && !CampaignLoadout.Contains(i) && !PrismData::GoalBarsUnit(L, Cards[i])) CampaignLoadout.Add(i);
	CampaignLoadout.Sort();   // keep the top-bar keys in card order
}

void APrismDirector::ToggleCampaign()
{
	if (Phase != EPhase::Title) return;
	CloseTitleOverlays(&bCampaign);
	bCampaign = !bCampaign;
	CampaignPick = -1;
	// open on the page holding the next level to play: Emberwaste and Driftspan once the classic boards are done
	MapPage = MapPageOf(FMath::Min(CampaignCleared, PrismData::Levels().Num() - 1));
	Sfx(ESfx::Click, 0.8f, bCampaign ? 1.15f : 0.9f);
}

void APrismDirector::OpenLevelPicker(int32 Level)
{
	if (!LevelOpen(Level) || !PrismData::Levels().IsValidIndex(Level)) { Sfx(ESfx::Error); return; }
	CampaignPick = Level;
	MapPage = MapPageOf(Level);   // Back returns to this level's page
	AutoLoadout(Level);
	Sfx(ESfx::Click, 0.9f, 1.15f);
}

void APrismDirector::ToggleLoadoutCard(int32 CardIdx)
{
	if (!PrismData::Levels().IsValidIndex(CampaignPick) || !CardUnlocked(CardIdx)) { Sfx(ESfx::Error); return; }
	if (CampaignLoadout.Remove(CardIdx) > 0) { Sfx(ESfx::Click, 0.8f, 0.9f); return; }
	if (CampaignLoadout.Num() >= PrismData::Levels()[CampaignPick].Slots) { Sfx(ESfx::Error); return; }
	if (PrismData::GoalBarsUnit(PrismData::Levels()[CampaignPick], PrismData::CardUnits()[CardIdx])) { Sfx(ESfx::Error); return; }   // Lean stores: no producers
	CampaignLoadout.Add(CardIdx);
	CampaignLoadout.Sort();   // keep the top-bar keys in card order
	Sfx(ESfx::Click, 0.8f, 1.15f);
}

void APrismDirector::StartLevel(int32 Level)
{
	if (!LevelOpen(Level) || !PrismData::Levels().IsValidIndex(Level)) return;
	if (CampaignLoadout.Num() == 0 && !LevelIsBelt(Level)) { Sfx(ESfx::Error); return; }   // Start is greyed out with no cards picked (a belt level deals its own)
	bCampaign = false;
	CampaignPick = -1;
	StartMode(EMode::Standard, Level);
}

bool APrismDirector::LevelIsBelt(int32 Level) const
{
	return PrismData::Levels().IsValidIndex(Level) && PrismData::Belts().IsValidIndex(PrismData::Levels()[Level].BeltId);
}

TArray<EEnemy> APrismDirector::LevelFoes(int32 Level, TArray<bool>* bNew) const
{
	TArray<EEnemy> Out;
	if (bNew) bNew->Reset();
	if (!PrismData::Levels().IsValidIndex(Level)) return Out;
	const FLevelDef& L = PrismData::Levels()[Level];
	auto Add = [&](EEnemy E, bool bIsNew)
	{
		if (E == EEnemy::Count) return;
		const int32 At = Out.IndexOfByKey(E);
		if (At != INDEX_NONE) { if (bNew && bIsNew) (*bNew)[At] = true; return; }   // a pool foe this level introduces is still new
		Out.Add(E);
		if (bNew) bNew->Add(bIsNew);
	};
	for (EEnemy E : GStdPool) if (PrismData::Enemy(E).FirstWave <= L.Waves) Add(E, false);
	for (EEnemy E : L.NewFoes) Add(E, true);
	if (L.Waves >= 10) Add(EEnemy::Flagbearer, false);   // SpawnWave: every 10th wave is a flag wave
	Add(L.FinalWaveExtra, false);
	if (PrismData::Bosses().IsValidIndex(L.BossId))
	{
		Add(PrismData::Bosses()[L.BossId].Body, false);
		for (EEnemy E : PrismData::Bosses()[L.BossId].Escort) Add(E, false);   // Count slots are skipped by Add
	}
	return Out;
}

FString APrismDirector::FacetPayLine() const
{
	// a campaign replay pays FacetsForClear x the chosen difficulty's FacetMult (CompleteLevel); a first clear is unscaled
	const float Mult = PrismData::Difficulty(CurDifficulty).FacetMult;
	int32 FLo = MAX_int32, FHi = 0, RLo = MAX_int32, RHi = 0;
	for (int32 i = 0; i < PrismData::Levels().Num(); ++i)
	{
		const int32 F = PrismData::FacetsForClear(i, true), R = FMath::RoundToInt(PrismData::FacetsForClear(i, false) * Mult);
		FLo = FMath::Min(FLo, F); FHi = FMath::Max(FHi, F); RLo = FMath::Min(RLo, R); RHi = FMath::Max(RHi, R);
	}
	if (FHi == 0) return TEXT("Win campaign levels to earn Facets");
	return FString::Printf(TEXT("Win campaign levels to earn Facets: %d to %d for a first clear, %d to %d for a replay"), FLo, FHi, RLo, RHi);
}

void APrismDirector::CompleteLevel()
{
	const TArray<FLevelDef>& L = PrismData::Levels();
	if (!L.IsValidIndex(CampaignLevel)) return;
	const bool bFirst = CampaignLevel + 1 > CampaignCleared;
	// a first clear pays its Facets unscaled; a replay pays them x the difficulty's FacetMult
	LastFacetAward = bFirst ? PrismData::FacetsForClear(CampaignLevel, true)
		: FMath::RoundToInt(PrismData::FacetsForClear(CampaignLevel, false) * ActiveDiff().FacetMult);
	// the level's difficulty mark: clearing on difficulty D marks D and every easier one
	ActiveDiff();
	const int32 Di = FMath::Clamp((int32)EffKeyDiff, 0, (int32)EDifficulty::Count - 1);
	const uint8 OldBits = LevelMarks.FindRef(CampaignLevel);
	// a win on the defeat debrief's boon retry clears the level but earns no new Mark
	const uint8 NewBits = bRetryBoon ? OldBits : (uint8)(OldBits | (uint8)((2u << Di) - 1u));
	if (NewBits) LevelMarks.Add(CampaignLevel, NewBits);
	LastFacetAward += MarkBonus(OldBits, NewBits);
	// the Geode: a won level tempers every socket; a first clear and each new Shatterpoint / Blackglass mark grow a nodule
	GeodeTemper();
	if (bFirst) GeodeGrant(CampaignLevel % PrismData::GeodeHues, FString::Printf(TEXT("L%d"), CampaignLevel));
	for (const EDifficulty Dm : { EDifficulty::Veteran, EDifficulty::Merciless })
		if ((NewBits & ~OldBits) & (1u << (int32)Dm))
			GeodeGrant((CampaignLevel + (int32)Dm) % PrismData::GeodeHues, FString::Printf(TEXT("M%d.%d"), CampaignLevel, (int32)Dm));
	Facets += LastFacetAward;
	// the first-clear marker is raised before the save, and Meta.txt carries both it and the Facets in one write;
	// Campaign.txt follows (a crash between the two loses nothing: LoadMeta reads the marker back)
	CampaignCleared = FMath::Max(CampaignCleared, FMath::Min(CampaignLevel + 1, L.Num()));
	SaveMeta();
	SaveCampaign();
	const uint32 OldMask = PrismData::P4Mask();
	PrismData::SetP4Mask(ComputeP4Mask());
	// every recipe result this clear opened, once each ("Unlocked: Frostwick recipe")
	FString Opened;
	{
		TArray<EUnit> Seen;
		for (int32 i = 0; i < PrismData::CodexCount(); ++i)
		{
			const uint8 G = PrismData::CodexGate(i);
			if (G == 0 || PrismData::RecipeOpen(G, OldMask) || !PrismData::RecipeOpen(G, PrismData::P4Mask())) continue;
			const EUnit R = PrismData::CodexResult(i);
			if (Seen.Contains(R)) continue;
			Seen.Add(R);
			Opened += FString::Printf(TEXT("%sUnlocked: %s recipe"), Opened.IsEmpty() ? TEXT("") : TEXT("  -  "), *PrismData::Unit(R).Name);
		}
	}
	const int32 U = L[CampaignLevel].Unlock;
	FString Msg;
	if (bFirst && PrismData::CardUnits().IsValidIndex(U))
		Msg = FString::Printf(TEXT("New card unlocked: %s"), *PrismData::Unit(PrismData::CardUnits()[U]).Name);
	else if (CampaignLevel + 1 >= L.Num())
		Msg = TEXT("The whole campaign is cleared!");
	if (!Opened.IsEmpty()) Msg += (Msg.IsEmpty() ? TEXT("") : TEXT("  -  ")) + Opened;
	if (!Msg.IsEmpty()) Say(Msg, 5.f, FLinearColor(1.f, 0.86f, 0.4f));
}

FCrestRun APrismDirector::CrestRunNow() const
{
	FCrestRun R;
	R.Breached = LanesBreached; R.PeakDefenders = PeakDefenders; R.Fusions = Fusions; R.PeakCombo = PeakCombo;
	R.RunTime = RunTime; R.CardsBrought = CampaignLoadout.Num(); R.MaxDefCol = MaxDefCol;
	return R;
}

void APrismDirector::AwardCrests()
{
	LastCrestBits = LastCrestNew = 0; LastCrestAward = 0;
	if (!PrismData::Levels().IsValidIndex(CampaignLevel)) return;
	const int32 Before = CrestCount();
	const uint8 Old = LevelCrests.FindRef(CampaignLevel);
	LastCrestBits = PrismData::CrestBits(CampaignLevel, CrestRunNow());
	LastCrestNew = LastCrestBits & ~Old;
	if (LastCrestBits | Old) LevelCrests.Add(CampaignLevel, Old | LastCrestBits);
	LastCrestAward = FMath::CountBits(LastCrestNew) * PrismData::CrestFacets;
	Facets += LastCrestAward;
	// crest milestones grow a Geode nodule once each (GeodeGrant keys on the source id)
	const int32 After = CrestCount();
	for (const int32 Ms : PrismData::CrestMilestones)
		if (Before < Ms && After >= Ms) GeodeGrant((Ms / 9) % PrismData::GeodeHues, FString::Printf(TEXT("C%d"), Ms));
	LevelFails.Remove(CampaignLevel);   // a win resets the retry offer
	// CompleteLevel runs next and adds the clear's own Facets; the end screen shows both
}

void APrismDirector::RecordCampaignLoss()
{
	if (!PrismData::Levels().IsValidIndex(CampaignLevel)) return;
	int32& N = LevelFails.FindOrAdd(CampaignLevel);
	N = FMath::Min(N + 1, 999);
	SaveMeta();
}

bool APrismDirector::BoonOffered() const
{
	return Phase == EPhase::Lost && PrismData::Levels().IsValidIndex(CampaignLevel) && LevelFails.FindRef(CampaignLevel) >= RetryBoonFails;
}

int32 APrismDirector::CrestCount() const
{
	int32 N = 0;
	for (const TPair<int32, uint8>& P : LevelCrests) N += FMath::CountBits(P.Value & ((1u << PrismData::CrestsPerLevel) - 1u));
	return N;
}

FBox2D APrismDirector::CampaignButtonRect() const { return TitlePillRect(0, 0); }

FBox2D APrismDirector::CampaignPanelRect() const
{
	const float s = UiScale();
	const FVector2D C(ViewSize.X * 0.5f, ViewSize.Y * 0.5f + 8 * s);
	return FBox2D(C - FVector2D(380 * s, 236 * s), C + FVector2D(380 * s, 236 * s));
}

FBox2D APrismDirector::LevelRect(int32 Level) const
{
	// one world column per three levels, three levels stacked in each. Page 0 holds the classic levels
	// (five boards, then the appended trials) in six columns; page 1 the Emberwaste and Driftspan levels
	// in four columns of the same width, centred. A level off the shown page has no tile (an empty box).
	if (MapPageOf(Level) != MapPage) return FBox2D(ForceInit);
	const float s = UiScale();
	const FBox2D P = CampaignPanelRect();
	const int32 PageCols = FMath::Max(5, (PrismData::ClassicLevels + 2) / 3);
	const int32 Local = MapPage == 0 ? Level : Level - PrismData::ClassicLevels;
	const int32 NumCols = MapPage == 0 ? PageCols : FMath::Clamp((PrismData::Levels().Num() - PrismData::ClassicLevels + 2) / 3, 1, PageCols);
	const int32 World = FMath::Clamp(Local / 3, 0, NumCols - 1), Row = FMath::Clamp(Local % 3, 0, 2);
	const float ColW = (float(P.Max.X - P.Min.X) - 40 * s) / float(PageCols);
	const float X0 = float(P.Min.X) + 20 * s + (PageCols - NumCols) * 0.5f * ColW + World * ColW + 5 * s;
	const float Y0 = float(P.Min.Y) + 128 * s + Row * 98 * s;
	return FBox2D(FVector2D(X0, Y0), FVector2D(X0 + ColW - 10 * s, Y0 + 88 * s));
}

FBox2D APrismDirector::MapTabRect(int32 Page) const
{
	// two page tabs side by side under the level tiles
	const float s = UiScale();
	const FBox2D P = CampaignPanelRect();
	const float Cx = float(P.Min.X + P.Max.X) * 0.5f, Y0 = float(P.Min.Y) + 418 * s, Tw = 150 * s;
	const float X0 = Cx + (Page == 0 ? -Tw - 4 * s : 4 * s);
	return FBox2D(FVector2D(X0, Y0), FVector2D(X0 + Tw, Y0 + 22 * s));
}

FBox2D APrismDirector::PickCardRect(int32 CardIdx) const
{
	// two rows of card toggles: at least 7 a row, more once the card list outgrows 14, narrowed to fit the panel
	const float s = UiScale();
	const FBox2D P = CampaignPanelRect();
	const int32 Num = PrismData::CardUnits().Num();
	const int32 PerRow = FMath::Max(7, (Num + 1) / 2);
	const int32 Row = CardIdx / PerRow, Col = CardIdx % PerRow;
	const float Gap = 6 * s, H = 108 * s;
	const float W = FMath::Min(96 * s, (720 * s - (PerRow - 1) * Gap) / PerRow);
	const int32 InRow = FMath::Clamp(Num - Row * PerRow, 1, PerRow);
	const float RowW = InRow * W + (InRow - 1) * Gap;
	const float X0 = float(P.Min.X + P.Max.X) * 0.5f - RowW * 0.5f + Col * (W + Gap);
	const float Y0 = float(P.Min.Y) + 112 * s + Row * (H + Gap);
	return FBox2D(FVector2D(X0, Y0), FVector2D(X0 + W, Y0 + H));
}

FBox2D APrismDirector::PickStartRect() const
{
	const float s = UiScale();
	const FBox2D P = CampaignPanelRect();
	const FVector2D C(float(P.Min.X + P.Max.X) * 0.5f + 110 * s, float(P.Max.Y) - 40 * s);
	return FBox2D(C - FVector2D(96 * s, 18 * s), C + FVector2D(96 * s, 18 * s));
}

FBox2D APrismDirector::PickBackRect() const
{
	const float s = UiScale();
	const FBox2D P = CampaignPanelRect();
	const FVector2D C(float(P.Min.X + P.Max.X) * 0.5f - 110 * s, float(P.Max.Y) - 40 * s);
	return FBox2D(C - FVector2D(96 * s, 18 * s), C + FVector2D(96 * s, 18 * s));
}

static FString DifficultyFile() { return PrismSave::Path(TEXT("Difficulty.txt")); }

void APrismDirector::LoadDifficulty()
{
	CurDifficulty = EDifficulty::Normal;
	if (bTestRun) return;
	FString Txt;
	if (!PrismSave::Load(DifficultyFile(), Txt, PrismSave::NonEmpty, false)) return;
	EDifficulty Parsed;   // the new names, or the old ones from an earlier save
	if (PrismData::ParseDifficulty(Txt, Parsed)) CurDifficulty = Parsed;
}

void APrismDirector::SetDifficulty(EDifficulty D)
{
	CurDifficulty = (EDifficulty)FMath::Clamp((int32)D, 0, (int32)EDifficulty::Count - 1);
	Sfx(ESfx::Click, 0.9f, 1.1f);
	if (CanWriteSaves()) PrismSave::Write(PrismData::Difficulty(CurDifficulty).Name, DifficultyFile());
}

static FString MutatorFile() { return PrismSave::Path(TEXT("Mutator.txt")); }

void APrismDirector::LoadMutator()
{
	CurMutator = EMutator::None;
	if (bTestRun) return;
	FString Txt;
	if (!PrismSave::Load(MutatorFile(), Txt, PrismSave::NonEmpty, false)) return;
	const FString Name = Txt.TrimStartAndEnd();
	for (int32 L = 0; L < (int32)EMutator::Count; ++L)
		if (PrismData::Mutator((EMutator)L).Name.Equals(Name, ESearchCase::IgnoreCase)) { CurMutator = (EMutator)L; return; }
}

const FMutatorDef& APrismDirector::ActiveMut() const
{
	// Puzzles are hand-authored scripts; a mutator would distort their fixed waves
	// the same way the menu difficulty would, so a puzzle always runs mutator None.
	// A daily run forces the day's seeded mutator in place of the saved choice.
	// Trials are authored boards too, and the Vigil keeps its own ramp, so both run mutator None.
	if (Mode == EMode::Puzzle || Mode == EMode::Trial || Mode == EMode::Survival) return PrismData::Mutator(EMutator::None);
	return PrismData::Mutator(bDailyRun ? DailyMutator() : CurMutator);
}

const FDifficultyDef& APrismDirector::ActiveDiff() const
{
	// Puzzles are hand-tuned for Normal; the menu difficulty would wreck their
	// authored HP/speed numbers (Merciless doubles HP and speeds enemies up), so
	// combat reads Normal in a puzzle. The player's saved choice is left untouched.
	// A daily run is fixed at Normal with the seeded mutator so the day's challenge is the
	// same for everyone, regardless of the player's saved difficulty/mutator choices.
	// A trial plays at its authored difficulty shifted by the player's choice (a Curio keeps its own);
	// the Vigil at the player's chosen one, without a mutator.
	const FTrialDef* Trial = CurTrial();
	const EDifficulty D = Trial ? (Trial->Kind == ETrialKind::Curio ? Trial->Diff : ComposeTrialDiff(Trial->Diff)) : (Mode == EMode::Trial || Mode == EMode::Puzzle || bDailyRun) ? EDifficulty::Normal : CurDifficulty;
	const EMutator    M = (Mode == EMode::Puzzle || Mode == EMode::Trial || Mode == EMode::Survival) ? EMutator::None
		: (bDailyRun ? DailyMutator() : CurMutator);

	// Compose difficulty x mutator once per (difficulty, mutator) change and cache it.
	// This runs per enemy per frame in the movement loop, so it must not allocate on
	// the hot path; the cache makes the steady-state call a plain two-enum compare.
	if (D != EffKeyDiff || M != EffKeyMut)
	{
		const FDifficultyDef& Base = PrismData::Difficulty(D);
		const FMutatorDef& Mut = PrismData::Mutator(M);
		EffDiff = Base;
		EffDiff.HPMult     = Base.HPMult     * Mut.HPMult;
		EffDiff.SpeedMult  = Base.SpeedMult  * Mut.SpeedMult;
		EffDiff.BudgetMult = Base.BudgetMult * Mut.BudgetMult;
		EffKeyDiff = D;
		EffKeyMut  = M;
	}
	return EffDiff;
}

EDifficulty APrismDirector::ComposeTrialDiff(EDifficulty Authored) const
{
	const int32 Shift = (int32)CurDifficulty - (int32)EDifficulty::Normal;
	return (EDifficulty)FMath::Clamp((int32)Authored + Shift, (int32)EDifficulty::Easy, (int32)EDifficulty::Merciless);
}

// ------------------------------------------------------------------ pace and high scores

float APrismDirector::NextWaveIn() const
{
	if (Phase != EPhase::Playing || bAutomated) return -1.f;
	if (Mode == EMode::BossRush) return BossBreak > 0.f ? BossBreak : -1.f;
	if (Mode == EMode::Standard && Wave >= TotalWaves) return -1.f;
	return FMath::Max(WaveTimer, 0.f);
}

bool APrismDirector::CanCallNextWave() const
{
	if (Phase != EPhase::Playing || bPaused || bBook || bHelp || GameSpeed() <= 0.f) return false;
	if (Mode == EMode::BossRush) return BossBreak > 0.f;   // own design: a giant round can be called during the break
	if (Mode == EMode::Survival && (bRespite || SurvWaveInWatch >= WavesPerWatch)) return false;   // a watch ends on a clear field, never early
	// the current wave must be marked as worn down (CallableWave == wave),
	// it must not be the first or the last wave, and the countdown must still be running
	if (Wave <= 0 || CallableWave != Wave || WaveTimer <= 0.f) return false;
	return Mode != EMode::Standard || Wave < TotalWaves;
}

void APrismDirector::CallNextWave()
{
	if (!CanCallNextWave()) return;
	// clear the mark and drop the countdown,
	// so the wave is sent on the next step
	CallableWave = -1;
	if (Mode == EMode::BossRush) BossBreak = KINDA_SMALL_NUMBER;
	else WaveTimer = 0.f;
	Sfx(ESfx::Click, 0.9f, 1.2f);
	Say(TEXT("Next wave called early"), 1.5f, FLinearColor(1.f, 0.7f, 0.45f));
}

static FString SpeedFile() { return PrismSave::Path(TEXT("GameSpeed.txt")); }

void APrismDirector::LoadSpeed()
{
	// read the saved speed and pick the gear closest to it
	FString Txt;
	if (!PrismSave::Load(SpeedFile(), Txt, PrismSave::NonEmpty, false)) return;
	const float Saved = FCString::Atof(*Txt.TrimStartAndEnd());
	if (Saved <= 0.f) return;
	int32 Best = 0;
	for (int32 i = 1; i < NumGears; ++i)
		if (FMath::Abs(Gears[i] - Saved) < FMath::Abs(Gears[Best] - Saved)) Best = i;
	GearIdx = Best;
	bFast = GearIdx != NormalGear;
}

void APrismDirector::SaveSpeed() const
{
	if (CanWriteSaves()) PrismSave::Write(FString::SanitizeFloat(Gears[GearIdx]), SpeedFile());
}

bool APrismDirector::CanWriteSaves() const
{
	// screenshot, self-test and harness runs (bTestRun) and dev-flag sessions that fake progress
	// (bCampaignDevFlags) never write any save file, settings included
	return !bTestRun && !bCampaignDevFlags;
}

// ------------------------------------------------------------------ music / sound / auto-glow toggles

static FString TogglesFile() { return PrismSave::Path(TEXT("Toggles.txt")); }

void APrismDirector::LoadToggles()
{
	if (bTestRun) return;   // tests always start from the defaults
	FString Txt;
	if (!PrismSave::Load(TogglesFile(), Txt, PrismSave::NonEmpty, false)) return;
	TArray<FString> Lines;
	Txt.ParseIntoArrayLines(Lines);
	for (const FString& L : Lines)
	{
		FString K, V;
		if (!L.Split(TEXT("="), &K, &V)) continue;
		K.TrimStartAndEndInline(); V.TrimStartAndEndInline();
		const bool bOn = V != TEXT("0");
		if (K == TEXT("music")) bMusicOn = bOn;
		else if (K == TEXT("sfx")) bSfxOn = bOn;
		else if (K == TEXT("autoglow")) bAutoCollect = bOn;
		// Comfort options (added later: an older file without them keeps the defaults)
		else if (K == TEXT("textsize")) TextSizeIdx = FMath::Clamp(FCString::Atoi(*V), 0, 2);
		else if (K == TEXT("shake")) ShakeMode = FMath::Clamp(FCString::Atoi(*V), 0, 2);
		else if (K == TEXT("flashes")) FlashMode = FMath::Clamp(FCString::Atoi(*V), 0, 2);
		else if (K == TEXT("colorsafe")) bColourSafe = bOn;
	}
}

void APrismDirector::SaveToggles() const
{
	if (!CanWriteSaves()) return;
	PrismSave::Write(FString::Printf(TEXT("music=%d\nsfx=%d\nautoglow=%d\ntextsize=%d\nshake=%d\nflashes=%d\ncolorsafe=%d\n"),
		bMusicOn ? 1 : 0, bSfxOn ? 1 : 0, bAutoCollect ? 1 : 0, TextSizeIdx, ShakeMode, FlashMode, bColourSafe ? 1 : 0), TogglesFile());
}

// ------------------------------------------------------------------ graphics quality

static FString GraphicsFile() { return PrismSave::Path(TEXT("Graphics.txt")); }

FString APrismDirector::GfxName(int32 Level)
{
	return Level <= GfxLow ? TEXT("Low") : (Level == GfxMedium ? TEXT("Medium") : TEXT("Ultra"));
}

void APrismDirector::DetectGpu()
{
	GpuName = GRHIAdapterName.TrimStartAndEnd();
	bIntegratedGpu = GRHIDeviceIsIntegrated;
	if (GDynamicRHI)
	{
		FTextureMemoryStats St;
		RHIGetTextureMemoryStats(St);
		if (St.DedicatedVideoMemory > 0) VideoMb = St.DedicatedVideoMemory / (1024 * 1024);
	}
	// built-in graphics or under 1.5 GB -> Low, under 6 GB -> Medium, else Ultra
	if (bIntegratedGpu || (VideoMb >= 0 && VideoMb < 1536)) GfxSuggested = GfxLow;
	else if (VideoMb >= 0 && VideoMb < 6144) GfxSuggested = GfxMedium;
	else GfxSuggested = GfxUltra;
	UE_LOG(LogTemp, Log, TEXT("Prism Keep: graphics card %s, %lld MB video memory%s, suggested %s"),
		*GpuName, VideoMb, bIntegratedGpu ? TEXT(" (built-in)") : TEXT(""), *GfxName(GfxSuggested));
}

void APrismDirector::LoadGraphics()
{
	GfxLevel = GfxSuggested;
	if (bTestRun) return;
	FString Txt;
	if (!PrismSave::Load(GraphicsFile(), Txt, PrismSave::NonEmpty, false)) return;
	const int32 Saved = ParseGfx(Txt);
	if (Saved >= 0) GfxLevel = Saved;
}

void APrismDirector::SetGraphics(int32 Level)
{
	GfxLevel = FMath::Clamp(Level, GfxLow, GfxUltra);
	ApplyGraphics();
	Sfx(ESfx::Click, 0.8f, 0.9f + 0.12f * GfxLevel);
	if (CanWriteSaves()) PrismSave::Write(GfxName(GfxLevel), GraphicsFile());
}

void APrismDirector::ApplyGraphics()
{
	// engine settings
	int32 Changed = 0, Held = 0;
	for (const FGfxVar& G : GfxVars)
	{
		IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(G.Name);
		if (!V) continue;
		if (!GfxStartValues.Contains(G.Name)) GfxStartValues.Add(G.Name, V->GetString());
		const TCHAR* Lower = GfxLevel == GfxMedium ? G.Medium : (GfxLevel == GfxLow ? G.Low : nullptr);
		const FString Want = Lower ? FString(Lower) : GfxStartValues[G.Name];
		if (SameValue(V->GetString(), Want)) continue;   // only touch what changes
		V->Set(*Want, ECVF_SetByCode);
		if (SameValue(V->GetString(), Want)) ++Changed; else ++Held;
	}
	// the same frame cap at every level: 200 frames per second
	if (IConsoleVariable* Fps = IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS")))
		Fps->Set(*FString::SanitizeFloat(MaxFrameRate), ECVF_SetByCode);
	// Lumen detail of the board camera's look
	if (LookVolume)
	{
		const float Q = GfxLevel == GfxUltra ? 2.f : 1.f;
		FPostProcessSettings& PS = LookVolume->Settings;
		PS.LumenSceneLightingQuality = Q;
		PS.LumenFinalGatherQuality = Q;
		PS.LumenReflectionQuality = Q;
		PS.LumenSceneDetail = Q;
	}
	// grass casts shadows on Medium and Ultra
	if (GrassPiece)
		for (UInstancedStaticMeshComponent* C : GrassPiece->Carpets)
			if (C) C->SetCastShadow(GfxLevel != GfxLow);
	// card portraits: every frame on Ultra, in turns on Medium and Low (TickPortraits)
	for (USceneCaptureComponent2D* Cap : PortraitCams)
	{
		if (!Cap) continue;
		Cap->bCaptureEveryFrame = GfxLevel == GfxUltra;
		if (GfxLevel != GfxUltra) Cap->CaptureSceneDeferred();   // one fresh picture of each right away
	}
	PortraitWait = 0.f;
	UE_LOG(LogTemp, Log, TEXT("Prism Keep: graphics %s (%d engine settings changed, %d refused, frame cap %.0f)"), *GfxName(GfxLevel), Changed, Held, MaxFrameRate);
}

void APrismDirector::TickPortraits(float Dt)
{
	if (GfxLevel == GfxUltra || PortraitCams.Num() == 0) return;
	PortraitWait -= Dt;
	if (PortraitWait > 0.f) return;
	// Medium: one portrait per frame. Low: one every 0.1 s. Slower still on the title screen, where they are hidden.
	PortraitWait = (GfxLevel == GfxMedium ? 0.f : 0.1f) + (Phase == EPhase::Title ? 0.25f : 0.f);
	PortraitTurn = (PortraitTurn + 1) % PortraitCams.Num();
	if (USceneCaptureComponent2D* Cap = PortraitCams[PortraitTurn]) Cap->CaptureSceneDeferred();
}

void APrismDirector::TickCodexPortraits(float Dt)
{
	// The codex studios never capture during play. While the book is open the game is paused,
	// so there is headroom to refresh a handful each frame; the whole set fills in within a few
	// frames of opening and then keeps breathing with the idle animation.
	// a skin change rebuilds that unit's two studio defenders on the next frame (one unit per frame); their
	// captures and the Wardrobe's live portrait count against the same 8-per-frame budget as the book
	int32 Budget = 8;
	if (SkinRebuildQueue.Num() > 0)
	{
		const EUnit U = SkinRebuildQueue[0];
		SkinRebuildQueue.RemoveAt(0);
		RebuildSkinPortraits(U);
		Budget -= 2;
	}
	if (bWardrobe && Phase == EPhase::Title)
	{
		const int32 Wi = (int32)WardrobeUnit();
		if (CodexCamsByUnit.IsValidIndex(Wi) && CodexCamsByUnit[Wi]) { CodexCamsByUnit[Wi]->CaptureSceneDeferred(); --Budget; }
	}
	// the Murk studios also serve a belt level's "Foes ahead" panel on the campaign map
	const bool bFoesPanel = bCampaign && Phase == EPhase::Title && LevelIsBelt(CampaignPick);
	if (((bBook && bBookMurk) || bFoesPanel) && MurkCams.Num() > 0)
	{
		const int32 PerMurk = FMath::Min(Budget, MurkCams.Num());
		for (int32 n = 0; n < PerMurk; ++n)
		{
			MurkTurn = (MurkTurn + 1) % MurkCams.Num();
			if (USceneCaptureComponent2D* Cap = MurkCams[MurkTurn]) Cap->CaptureSceneDeferred();
		}
		return;
	}
	if (!bBook || CodexCams.Num() == 0) return;
	const int32 PerFrame = FMath::Min(Budget, CodexCams.Num());
	for (int32 n = 0; n < PerFrame; ++n)
	{
		CodexTurn = (CodexTurn + 1) % CodexCams.Num();
		if (USceneCaptureComponent2D* Cap = CodexCams[CodexTurn]) Cap->CaptureSceneDeferred();
	}
}

int32 APrismDirector::ComboMult(int32 Combo)
{
	// tiers mirror the on-screen combo meter: BLAZE x5, SURGE x3, CHAIN x2, no chain x1
	if (Combo >= 6) return 5;
	if (Combo >= 4) return 3;
	if (Combo >= 2) return 2;
	return 1;
}

TArray<TPair<FString, int32>> APrismDirector::ScoreParts() const
{
	// own design: progress counts most, then defeated Murk and fusions, the combo multiplier
	// a sustained chain earned, plus a bonus for a win. This is the single source of truth for
	// the score: RunPoints() sums these and the end summary lists them, so the two can't drift.
	const int32 Reached = (Mode == EMode::BossRush) ? BossRound * 5 : (Mode == EMode::Survival ? SurvWatch * WavesPerWatch : Wave);
	TArray<TPair<FString, int32>> Parts;
	Parts.Emplace(TEXT("progress"), Reached * 100);
	Parts.Emplace(TEXT("defeated"), Kills * 10);
	Parts.Emplace(TEXT("fusions"), Fusions * 25);
	Parts.Emplace(TEXT("combo"), ComboScore);
	if (Phase == EPhase::Won) Parts.Emplace(TEXT("win"), 2000);
	return Parts;
}

int32 APrismDirector::RunPoints() const
{
	int32 Total = 0;
	for (const TPair<FString, int32>& Part : ScoreParts()) Total += Part.Value;
	return Total;
}

static FString ScoresFile() { return PrismSave::Path(TEXT("HighScores.csv")); }
// the wide Frontier field ranks in a table of its own; HighScores.csv keeps the classic runs (and every row saved before the split)
static FString FrontierScoresFile() { return PrismSave::Path(TEXT("FrontierScores.csv")); }
static FString DiscoveredFile() { return PrismSave::Path(TEXT("Discovered.csv")); }

FString APrismDirector::GameFolder()
{
	// in a packaged build RootDir() is the folder with Game.exe, Engine\ and Game\ in it
	FString Dir = FPaths::ConvertRelativePathToFull(FPaths::RootDir());
	while (Dir.Len() > 3 && (Dir.EndsWith(TEXT("/")) || Dir.EndsWith(TEXT("\\")))) Dir.LeftChopInline(1);
	FPaths::MakePlatformFilename(Dir);
	return Dir;
}

void APrismDirector::OpenGameFolder() const
{
	if (bAutomated) return;
	FPlatformProcess::ExploreFolder(*GameFolder());
}

FString APrismDirector::SetupFile()
{
	// the one-file installer sits in app\Installer, two folders up from Build\Windows (not there once installed)
	FString File = FPaths::ConvertRelativePathToFull(FPaths::Combine(GameFolder(), TEXT(".."), TEXT(".."), TEXT("Installer"), TEXT("Prism Keep Setup.exe")));
	FPaths::CollapseRelativeDirectories(File);
	if (!FPaths::FileExists(File)) return FString();
	FPaths::MakePlatformFilename(File);
	return File;
}

void APrismDirector::ShowSetupFile() const
{
	const FString File = SetupFile();
	if (bAutomated || File.IsEmpty()) return;
	FPlatformProcess::ExploreFolder(*File);   // opens the Installer folder with the file selected
}

void APrismDirector::LoadScores()
{
	auto LoadTable = [this](const FString& File, TArray<FScore>& Table)
	{
		Table.Reset();
		TArray<FString> Lines;
		FString Txt;
		// the table always starts with its header line; a file without it is broken (its .bak is read instead).
		// A missing FrontierScores.csv (every save from before the split) is just an empty table
		if (!PrismSave::Load(File, Txt, [](const FString& T) { return T.TrimStart().StartsWith(TEXT("points,")); }, true)) return;
		Txt.ParseIntoArrayLines(Lines, false);
		for (const FString& L : Lines)
		{
			FScore S;
			if (ParseScoreLine(L, S)) Table.Add(S);
		}
		Table.StableSort([](const FScore& A, const FScore& B) { return A.Points > B.Points; });
		if (Table.Num() > MaxScores) Table.SetNum(MaxScores);
		// the in-run "best" counts every Endless run, wide or not, as it always has
		for (const FScore& S : Table) if (S.Mode == EMode::Endless) BestEndless = FMath::Max(BestEndless, S.Reached);
	};
	LoadTable(ScoresFile(), Scores);
	LoadTable(FrontierScoresFile(), FrontierScores);
}

bool APrismDirector::ParseScoreLine(const FString& Line, FScore& S)
{
	TArray<FString> F;
	Line.ParseIntoArray(F, TEXT(","), false);
	if (F.Num() < 7 || !F[0].IsNumeric()) return false;
	S.Points = FCString::Atoi(*F[0]);
	S.Mode = (EMode)FMath::Clamp(FCString::Atoi(*F[1]), 0, (int32)EMode::Trial);   // every mode keeps its own label
	S.Reached = FCString::Atoi(*F[2]);
	S.Kills = FCString::Atoi(*F[3]);
	S.Seconds = FCString::Atoi(*F[4]);
	S.bWon = FCString::Atoi(*F[5]) != 0;
	S.Date = F[6].TrimStartAndEnd();
	S.bDaily = F.Num() >= 8 && FCString::Atoi(*F[7]) != 0;   // optional 8th column; older files have none
	return true;
}

void APrismDirector::SaveScores(bool bFrontierTable) const
{
	// both tables share one row format, so either file reads back through ParseScoreLine
	FString Out = TEXT("points,mode,reached,defeated,seconds,won,date,daily\n");
	for (const FScore& S : bFrontierTable ? FrontierScores : Scores)
		Out += FString::Printf(TEXT("%d,%d,%d,%d,%d,%d,%s,%d\n"), S.Points, int32(S.Mode), S.Reached, S.Kills, S.Seconds, S.bWon ? 1 : 0, *S.Date, S.bDaily ? 1 : 0);
	PrismSave::Write(Out, bFrontierTable ? FrontierScoresFile() : ScoresFile());
}

// --- Fusion Codex discovery ---------------------------------------------------
// Discovered is index-aligned to PrismData::Recipes() and means "fused at least once". It persists
// by recipe key ("A+B>Result", v2 file), so reordering or appending BuildRecipes() never remaps it;
// a legacy file of result names is migrated by PrismData::ParseDiscovered.

void APrismDirector::LoadDiscovered()
{
	// Ungated recipes are shown up front (drawn dimmed until fused); a gated one not fused yet is a silhouette in the
	// Codex that near-miss drops give clues for. Everything starts unfused, with no fusions counted and no clues.
	Discovered.Init(false, PrismData::Recipes().Num());
	TriadDiscovered.Init(false, PrismData::Triads().Num());
	FuseCounts.Init(0, PrismData::CodexCount());
	ClueLevels.Init(0, PrismData::CodexCount());
	TArray<FString> Lines;
	FString Txt;
	// "#v3" ... "#end" (a v3 file cut short falls back to its .tmp / .bak); a v2 / legacy file is never empty
	if (!PrismSave::Load(DiscoveredFile(), Txt, PrismData::DiscoveredFileOk, true)) return;
	Txt.ParseIntoArrayLines(Lines, false);
	PrismData::ParseCodexV3(Lines, FuseCounts, ClueLevels);   // migrates v2: each fused entry counts one fusion
	const int32 NR = PrismData::Recipes().Num();
	for (int32 i = 0; i < FuseCounts.Num(); ++i)
		if (FuseCounts[i] > 0)
		{
			if (i < NR) Discovered[i] = true;
			else if (TriadDiscovered.IsValidIndex(i - NR)) TriadDiscovered[i - NR] = true;
		}
}

void APrismDirector::SaveDiscovered() const
{
	if (!CanWriteSaves()) return;   // screenshot / self-test / dev-flag (--codex-all) runs never touch the saved progress
	// v3: a fused entry always counts at least one fusion (the dev / test paths may mark one found directly)
	TArray<int32> Counts;
	Counts.Init(0, PrismData::CodexCount());
	for (int32 i = 0; i < Counts.Num(); ++i)
		Counts[i] = FMath::Max(FuseCounts.IsValidIndex(i) ? FuseCounts[i] : 0, IsDiscovered(i) ? 1 : 0);
	PrismSave::Write(PrismData::SerializeCodexV3(Counts, ClueLevels), DiscoveredFile());
}

// a Codex index: [0, Recipes) the pair recipes, then the triads
bool APrismDirector::IsDiscovered(int32 RecipeIdx) const
{
	if (Discovered.IsValidIndex(RecipeIdx)) return Discovered[RecipeIdx];
	const int32 T = RecipeIdx - PrismData::Recipes().Num();
	return RecipeIdx >= 0 && TriadDiscovered.IsValidIndex(T) && TriadDiscovered[T];
}

bool APrismDirector::Discover(int32 RecipeIdx)
{
	bool* Slot = nullptr;
	if (Discovered.IsValidIndex(RecipeIdx)) Slot = &Discovered[RecipeIdx];
	else if (RecipeIdx >= 0 && TriadDiscovered.IsValidIndex(RecipeIdx - PrismData::Recipes().Num())) Slot = &TriadDiscovered[RecipeIdx - PrismData::Recipes().Num()];
	if (!Slot || *Slot) return false;
	*Slot = true;
	SaveDiscovered();
	return true;
}

int32 APrismDirector::DiscoveredCount() const
{
	int32 N = 0;
	for (bool b : Discovered) if (b) ++N;
	for (bool b : TriadDiscovered) if (b) ++N;
	return N;
}

int32 APrismDirector::MasteryOf(int32 CodexIdx) const
{
	return PrismData::MasteryTier(FuseCounts.IsValidIndex(CodexIdx) ? FuseCounts[CodexIdx] : 0);
}

bool APrismDirector::IsHiddenEntry(int32 CodexIdx) const
{
	return CodexIdx >= 0 && CodexIdx < PrismData::CodexCount() && PrismData::CodexGate(CodexIdx) != 0 && !IsDiscovered(CodexIdx);
}

int32 APrismDirector::ClueOf(int32 CodexIdx) const
{
	return ClueLevels.IsValidIndex(CodexIdx) ? FMath::Min<int32>(ClueLevels[CodexIdx], PrismData::MaxClue) : 0;
}

bool APrismDirector::MasteryApplies() const
{
	// the same boards the Geode boon reaches (TakeGeodeBoon): the Daily and every fixed-rule mode stay level for all
	if (bTestRun && !bMasteryProbe) return false;
	if (bDailyRun || bNoBoon) return false;
	return Mode == EMode::Standard || Mode == EMode::Endless || Mode == EMode::Survival;
}

int32 APrismDirector::MasteryPrice(int32 CodexIdx, int32 Price) const
{
	return (CodexIdx >= 0 && MasteryApplies() && MasteryOf(CodexIdx) >= 1) ? Price - (Price + 9) / 10 : Price;   // the 10% cut rounds in the player's favour
}

int32 APrismDirector::MasteryRankFloor(int32 CodexIdx) const
{
	return (CodexIdx >= 0 && MasteryApplies() && MasteryOf(CodexIdx) >= 2) ? 2 : 1;
}

bool APrismDirector::GiveClue(int32 Row, int32 Col, EUnit Placed, EUnit Card)
{
	// a drop with no recipe whose units are ingredients of a hidden (gated, unfused) entry: the tile flickers "close",
	// and the entry sharing the most of the two gains a clue (its second ingredient, then its result)
	const int32 NR = PrismData::Recipes().Num();
	int32 Best = -1, BestShared = 0;
	bool bNear = false;
	for (int32 i = 0; i < PrismData::CodexCount(); ++i)
	{
		if (!IsHiddenEntry(i)) continue;
		TArray<EUnit, TInlineAllocator<3>> Parts;
		if (i < NR) { Parts.Add(PrismData::Recipes()[i].A); Parts.Add(PrismData::Recipes()[i].B); }
		else { const FTriad& T = PrismData::Triads()[i - NR]; Parts.Add(T.A); Parts.Add(T.B); Parts.Add(T.Cat); }
		const int32 Shared = (Parts.Contains(Placed) ? 1 : 0) + (Placed != Card && Parts.Contains(Card) ? 1 : 0);
		if (Shared == 0) continue;
		bNear = true;
		if (ClueOf(i) < PrismData::MaxClue && Shared > BestShared) { Best = i; BestShared = Shared; }
	}
	if (!bNear) return false;
	const FLinearColor Close(0.8f, 0.7f, 1.f);
	SpawnRing(CellCenter(Row, Col, 6.f), 0.7f, Close * 2.f, 0.3f, 1.4f);
	if (Grid[Row][Col].Piece) Grid[Row][Col].Piece->Flash(0.2f);
	Pop(CellCenter(Row, Col, 120.f), TEXT("close..."), Close, 0.9f);
	if (Best >= 0)
	{
		if (ClueLevels.Num() < PrismData::CodexCount()) ClueLevels.SetNumZeroed(PrismData::CodexCount());
		++ClueLevels[Best];
		LastClueIdx = Best;
		SaveDiscovered();
		Say(ClueLevels[Best] >= PrismData::MaxClue ? TEXT("Close! A hidden recipe's result shows in the Codex")
			: TEXT("Close! A hidden recipe's second ingredient shows in the Codex"), 2.2f, Close, 0);
	}
	else Say(TEXT("Close... the Codex already holds every clue this pair gives"), 2.f, Close, 0);
	return true;
}

int32 APrismDirector::WaysKnown(EUnit Result) const
{
	int32 N = 0;
	for (int32 i = 0; i < PrismData::CodexCount(); ++i) if (PrismData::CodexResult(i) == Result && IsDiscovered(i)) ++N;
	return N;
}

FString APrismDirector::RunScoreDate() const
{
	// a Daily row carries the day it was played for (it may finish after midnight), other runs today's date
	if (bDailyRun && DailyRunSeed > 0)
		return FString::Printf(TEXT("%04d-%02d-%02d"), DailyRunSeed / 10000, (DailyRunSeed / 100) % 100, DailyRunSeed % 100);
	return FDateTime::Now().ToString(TEXT("%Y-%m-%d"));
}

void APrismDirector::RecordScore()
{
	// puzzles are pass/fail boards and trials keep their own completion save, so neither is a scored run
	if (Mode == EMode::Puzzle || Mode == EMode::Trial) return;
	FScore S;
	S.Points = RunPoints();
	S.Mode = Mode;
	S.Reached = (Mode == EMode::BossRush) ? BossRound : (Mode == EMode::Survival ? SurvWatch
		: (Mode == EMode::Endless && Phase == EPhase::Lost ? FMath::Max(Wave - 1, 0) : Wave));
	S.Kills = Kills;
	S.Seconds = int32(RunTime);
	S.bWon = Phase == EPhase::Won;
	S.bDaily = bDailyRun;
	S.Date = RunScoreDate();
	LastPoints = S.Points;
	LastRank = -1;
	// a run on the wide field ranks only against other Frontier runs (the width it was laid out at, not the toggle now)
	const bool bWide = FieldCols > PrismConst::Cols;
	bLastRankFrontier = bWide;
	if (S.Points <= 0) return;
	if (!CanWriteSaves()) return;   // screenshot, test and dev-flag runs never enter (or write) the real high-score table
	TArray<FScore>& Table = bWide ? FrontierScores : Scores;
	int32 At = 0;
	while (At < Table.Num() && Table[At].Points >= S.Points) ++At;
	if (At >= MaxScores) return;
	Table.Insert(S, At);
	if (Table.Num() > MaxScores) Table.SetNum(MaxScores);
	LastRank = At;
	SaveScores(bWide);
}

int32 APrismDirector::HoverCard() const
{
	if (ForcedTip >= 0 && Phase == EPhase::Playing) return ForcedTip;
	if (Phase != EPhase::Playing || bAutomated || bHelp || bBook || bPaused) return -1;
	for (int32 i = 0; i < PrismData::CardUnits().Num(); ++i)
		if (CardRect(i).IsInside(Mouse)) return i;
	return -1;
}

void APrismDirector::ToggleHelp()
{
	if (Phase == EPhase::Won || Phase == EPhase::Lost) return;
	CloseTitleOverlays(&bHelp);
	bHelp = !bHelp;
	bBook = false;
	Sfx(ESfx::Click, 0.8f, bHelp ? 1.15f : 0.9f);
}

void APrismDirector::HelpTurn(int32 Dir)
{
	if (!bHelp) return;
	const int32 Next = FMath::Clamp(HelpPage + Dir, 0, HelpPages - 1);
	if (Next == HelpPage) return;
	HelpPage = Next;
	Sfx(ESfx::Click, 0.7f, Dir > 0 ? 1.1f : 0.95f);
}

bool APrismDirector::ProjectToScreen(const FVector& World, FVector2D& Out) const
{
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	return PC && PC->ProjectWorldLocationToScreen(World, Out, false);
}

bool APrismDirector::GlowCounterWorld(FVector& Out) const
{
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	FVector O, D;
	const FVector2D C = GlowRect().GetCenter();
	if (!PC || !PC->DeprojectScreenPositionToWorld(C.X, C.Y, O, D)) return false;
	Out = O + D * (Tile * 4.f);
	return true;
}

bool APrismDirector::ScreenToCell(const FVector2D& Screen, int32& Row, int32& Col) const
{
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	FVector O, D;
	if (!PC || !PC->DeprojectScreenPositionToWorld(Screen.X, Screen.Y, O, D)) return false;
	if (D.Z > -1e-3) return false;
	const FVector P = O + D * (-O.Z / D.Z);
	Col = FMath::FloorToInt(P.X / Tile);
	Row = FMath::FloorToInt(P.Y / Lane);
	return Row >= 0 && Row < Rows && Col >= 0 && Col < FieldCols;
}

float APrismDirector::Progress() const
{
	switch (Mode)
	{
	case EMode::Standard: return TotalWaves > 0 ? float(Wave) / TotalWaves : 0.f;
	case EMode::BossRush: return float(BossRound) / BossRushRounds;
	case EMode::Puzzle: return PuzzleScriptCount > 0 ? float(PuzzleScriptCount - Pending.Num()) / PuzzleScriptCount : 1.f;
	case EMode::Survival: return float(SurvWaveInWatch) / WavesPerWatch;
	case EMode::Trial:
	{
		const FTrialDef* T = CurTrial();
		if (T && T->Win == ETrialWin::Fusions)
		{
			// the kiln's order filled so far
			int32 Got = 0, All = 0;
			for (int32 i = 0; i < KilnNeed.Num(); ++i) { All += KilnNeed[i]; Got += KilnHave.IsValidIndex(i) ? FMath::Min(KilnHave[i], KilnNeed[i]) : 0; }
			return All > 0 ? float(Got) / All : 0.f;
		}
		if (T && T->Curio == ECurio::PylonRelay) return float(RelayLegs) / FMath::Max(1, RelayLegsNeeded());
		if (T && T->Curio == ECurio::Weavechain && T->Par > 0) return FMath::Min(1.f, float(WeaveDrops) / T->Par);
		if (T && T->Win == ETrialWin::Timer && T->WinValue > 0) return 1.f - TrialTimer / T->WinValue;
		return TotalWaves > 0 ? float(Wave) / TotalWaves : 0.f;
	}
	default: return Wave <= 0 ? 0.f : float(((Wave - 1) % 10) + 1) / 10.f;
	}
}

TArray<float> APrismDirector::FlagMarks() const
{
	switch (Mode)
	{
	case EMode::Standard: return { 0.5f, 1.f };
	case EMode::BossRush: return { 0.25f, 0.5f, 0.75f, 1.f };
	case EMode::Puzzle: return { 1.f };
	case EMode::Survival: return { 1.f };   // the watch's end
	case EMode::Trial: return { 1.f };
	default: return { 1.f };
	}
}

FString APrismDirector::ModeName() const
{
	// a campaign level is named after the level, not the run mode it borrows
	if (PrismData::Levels().IsValidIndex(CampaignLevel))
		return FString::Printf(TEXT("Level %d - %s"), CampaignLevel + 1, *PrismData::Levels()[CampaignLevel].Name);
	switch (Mode)
	{
	case EMode::Standard: return TEXT("Standard Run");
	case EMode::BossRush: return TEXT("Boss Rush");
	case EMode::Puzzle: return PrismData::Puzzles().IsValidIndex(PuzzleIndex)
		? FString::Printf(TEXT("Puzzle - %s"), *PrismData::Puzzles()[PuzzleIndex].Name) : TEXT("Puzzle");
	case EMode::Survival: return TEXT("The Vigil");
	case EMode::Trial: return CurTrial() ? FString::Printf(TEXT("Trial - %s"), *CurTrial()->Name) : TEXT("Trial");
	default: return TEXT("Endless Murk");
	}
}

FString APrismDirector::WaveText() const
{
	switch (Mode)
	{
	case EMode::Standard: return FString::Printf(TEXT("Wave %d / %d"), Wave, TotalWaves);
	case EMode::BossRush: return FString::Printf(TEXT("Boss round %d / %d"), BossRound, BossRushRounds);
	case EMode::Puzzle: return PrismData::Puzzles().IsValidIndex(PuzzleIndex)
		? PrismData::Puzzles()[PuzzleIndex].Goal : TEXT("Puzzle");
	case EMode::Survival: return FString::Printf(TEXT("Watch %d - wave %d/%d"), SurvWatch + 1, SurvWaveInWatch, WavesPerWatch);
	case EMode::Trial:
	{
		const FTrialDef* T = CurTrial();
		if (!T) return TEXT("Trial");
		if (T->Win == ETrialWin::Fusions || T->Win == ETrialWin::Timer)
		{
			const int32 Secs = FMath::CeilToInt(TrialTimer);
			if (T->Curio == ECurio::Weavechain) return FString::Printf(TEXT("Drops %d/%d  %d:%02d"), WeaveDrops, T->Par, Secs / 60, Secs % 60);
			if (T->Curio == ECurio::PylonRelay) return FString::Printf(TEXT("Relay %d/%d  %d:%02d"), RelayLegs, RelayLegsNeeded(), Secs / 60, Secs % 60);
			if (T->Win == ETrialWin::Timer) return FString::Printf(TEXT("Hold  %d:%02d"), Secs / 60, Secs % 60);
			int32 Got = 0, All = 0;
			for (int32 i = 0; i < KilnNeed.Num(); ++i) { All += KilnNeed[i]; Got += KilnHave.IsValidIndex(i) ? FMath::Min(KilnHave[i], KilnNeed[i]) : 0; }
			return FString::Printf(TEXT("Kiln %d/%d  %d:%02d"), Got, All, Secs / 60, Secs % 60);
		}
		if (bTrialBossOut) return TEXT("Bring it down");
		return FString::Printf(TEXT("Wave %d / %d"), FMath::Min(Wave, T->WinValue), T->WinValue);
	}
	default: return FString::Printf(TEXT("Wave %d   best %d"), Wave, BestEndless);
	}
}

// ------------------------------------------------------------------ input

void APrismDirector::HandleHover(const FVector2D& Screen)
{
	// the pause menu follows the mouse only when it moves, so Up / Down still work with the cursor resting on a row
	if (bPaused && !bAutomated && RunConfirm == EConfirm::None && !bBook && !bGraphics && !Screen.Equals(Mouse))
		for (int32 i = 0; i < PauseItems; ++i)
			if (PauseItemRect(i).IsInside(Screen)) PauseSel = i;
	Mouse = Screen;
	int32 R, C;
	if (Phase == EPhase::Playing && ScreenToCell(Screen, R, C)) { HoverRow = R; HoverCol = C; }
	else { HoverRow = -1; HoverCol = -1; }
}

void APrismDirector::HandleClick(const FVector2D& Screen)
{
	Mouse = Screen;
	// the click that brings the window back arrives with the focus edge (the controller may tick before Tick
	// polls it): read the edge first, then let that one click only activate the window
	PollWindowFocus();
	if (bSwallowRefocusClick)
	{
		bSwallowRefocusClick = false;
		if (FPlatformTime::Seconds() - RefocusAt <= 0.5) return;
	}
	if (RunConfirm != EConfirm::None)
	{
		// the run-ending prompt takes every click: Yes, No, or outside the panel (= No)
		if (ConfirmButtonRect(0).IsInside(Screen)) ConfirmRun(true);
		else if (ConfirmButtonRect(1).IsInside(Screen) || !ConfirmPanelRect().IsInside(Screen)) ConfirmRun(false);
		return;
	}
	// a click on the fusion reveal card dismisses it (and does nothing else)
	if (Phase == EPhase::Playing && FusionRevealRect().IsInside(Screen))   // the rect is empty under an overlay, so the Codex etc. keep their clicks
	{
		Reveal.Left = 0.f; Sfx(ESfx::Click, 0.6f, 1.1f);
		return;
	}
	if (bHelp)
	{
		if (HelpArrowRect(-1).IsInside(Screen)) { HelpTurn(-1); return; }
		if (HelpArrowRect(+1).IsInside(Screen)) { HelpTurn(+1); return; }
		if (Phase == EPhase::Title && HelpPage == HelpPages - 1 && HelpReplayRect().IsInside(Screen)) { ReplayTutorial(); return; }
		if (HelpPanelRect().IsInside(Screen) && HelpPage < HelpPages - 1) { HelpTurn(+1); return; }
		bHelp = false; Sfx(ESfx::Click, 0.6f, 0.9f);
		return;
	}
	if (bScores)
	{
		// a tab switches the table; anywhere else closes the panel
		for (int32 Tab = 0; Tab < 2; ++Tab)
			if (ScoresTabRect(Tab).IsInside(Screen)) { bScoresFrontier = Tab == 1; Sfx(ESfx::Click, 0.7f, Tab == 1 ? 1.1f : 1.f); return; }
		bScores = false; Sfx(ESfx::Click, 0.6f, 0.9f);
		return;
	}
	if (bGraphics)
	{
		// a tab switches Graphics / Comfort. On Graphics a row picks that level and closes the picker; on Comfort a
		// pill sets that option and the panel stays open. A click outside the panel just closes it
		for (int32 Tab = 0; Tab < 2; ++Tab)
			if (OptionsTabRect(Tab).IsInside(Screen)) { SetOptionsTab(Tab); return; }
		if (OptionsTab == 0)
		{
			for (int32 L = GfxLow; L <= GfxUltra; ++L)
				if (GraphicsOptionRect(L).IsInside(Screen)) { SetGraphics(L); bGraphics = false; return; }
		}
		else
			for (int32 Row = 0; Row < ComfortRows; ++Row)
				for (int32 Opt = 0; Opt < ComfortChoices(Row); ++Opt)
					if (ComfortOptionRect(Row, Opt).IsInside(Screen)) { SetComfort(Row, Opt); return; }
		if (!GraphicsPanelRect().IsInside(Screen)) { bGraphics = false; Sfx(ESfx::Click, 0.6f, 0.9f); }
		return;
	}
	if (bDifficulty)
	{
		// a row picks that difficulty and closes the picker; a click outside the panel just closes it
		for (int32 L = 0; L < (int32)EDifficulty::Count; ++L)
			if (DifficultyOptionRect((EDifficulty)L).IsInside(Screen)) { SetDifficulty((EDifficulty)L); bDifficulty = false; return; }
		if (!DifficultyPanelRect().IsInside(Screen)) { bDifficulty = false; Sfx(ESfx::Click, 0.6f, 0.9f); }
		return;
	}
	if (bPuzzle)
	{
		// a visible row starts that board; a click outside the panel just closes the picker
		const TArray<int32>& Order = PrismData::PuzzleOrder();
		for (int32 L = 0; L < PuzzleRowsVisible; ++L)
			if (Order.IsValidIndex(PuzzleScroll + L) && PuzzleOptionRect(L).IsInside(Screen)) { bPuzzle = false; StartPuzzle(Order[PuzzleScroll + L]); return; }
		if (!PuzzlePanelRect().IsInside(Screen)) { bPuzzle = false; Sfx(ESfx::Click, 0.6f, 0.9f); }
		return;
	}
	if (bModes && Phase == EPhase::Title)
	{
		// a tab turns the page; a tile starts its trial / curio / riddle; outside the panel closes the hub
		for (int32 t = 0; t < (int32)EModesTab::Count; ++t)
			if (ModesTabRect(t).IsInside(Screen)) { CycleModesTab(t - (int32)ModesTab); return; }
		if (ModesTab == EModesTab::Vigil && ModesVigilStartRect().IsInside(Screen)) { StartVigil(); return; }
		for (int32 k = 0; k < ModesCols() * ModesRowsVisible(); ++k)
			if (ModesTileRect(k).IsInside(Screen)) { ActivateModesTile(k); return; }
		if (!ModesPanelRect().IsInside(Screen)) { bModes = false; Sfx(ESfx::Click, 0.6f, 0.9f); }
		return;
	}
	if (bGeode && Phase == EPhase::Title) { HandleGeodeClick(Screen); return; }
	if (bWardrobe && Phase == EPhase::Title) { HandleWardrobeClick(Screen); return; }
	if (bShop)
	{
		// a row's buy button buys its next rank; a click outside the panel closes the shop
		for (int32 k = 0; k < PrismData::NumItems; ++k)
			if (ShopBuyRect(k).IsInside(Screen)) { BuyItem(k); return; }
		for (int32 g = 0; g < GateItems; ++g)
			if (ShopBuyRect(PrismData::NumItems + g).IsInside(Screen)) { BuyRecipeGate(g); return; }
		if (!ShopPanelRect().IsInside(Screen)) ToggleShop();
		return;
	}
	if (bCampaign && Phase == EPhase::Title)
	{
		if (CampaignPick < 0)
		{
			// the map: an open level opens its card picker; outside the panel closes the map
			if (ShopButtonRect().IsInside(Screen)) { ToggleShop(); return; }
			for (int32 Pg = 0; Pg < 2; ++Pg)
				if (MapTabRect(Pg).IsInside(Screen)) { if (MapPage != Pg) { MapPage = Pg; Sfx(ESfx::Click, 0.7f, 1.1f); } return; }
			for (int32 L = 0; L < PrismData::Levels().Num(); ++L)
				if (LevelRect(L).IsInside(Screen)) { OpenLevelPicker(L); return; }
			if (!CampaignPanelRect().IsInside(Screen)) ToggleCampaign();
			return;
		}
		// the picker: toggle cards, Start, or Back to the map
		// (a belt level has no card grid: its panel lists the foes ahead)
		if (!LevelIsBelt(CampaignPick))
			for (int32 i = 0; i < PrismData::CardUnits().Num(); ++i)
				if (PickCardRect(i).IsInside(Screen)) { ToggleLoadoutCard(i); return; }
		if (PickStartRect().IsInside(Screen)) { Sfx(ESfx::Click); StartLevel(CampaignPick); return; }
		if (PickBackRect().IsInside(Screen) || !CampaignPanelRect().IsInside(Screen)) { CampaignPick = -1; Sfx(ESfx::Click, 0.6f, 0.9f); }
		return;
	}
	if (Phase == EPhase::Title)
	{
		if (CampaignButtonRect().IsInside(Screen)) { ToggleCampaign(); return; }
		if (ModesButtonRect().IsInside(Screen)) { ToggleModes(); return; }
		if (TitleShopRect().IsInside(Screen)) { ToggleShop(); return; }
		if (HelpButtonRect().IsInside(Screen)) { HelpPage = 0; ToggleHelp(); return; }
		if (ScoresButtonRect().IsInside(Screen)) { ToggleScores(); return; }
		if (GraphicsButtonRect().IsInside(Screen)) { ToggleGraphics(); return; }
		if (GeodeButtonRect().IsInside(Screen)) { ToggleGeode(); return; }
		if (WardrobeButtonRect().IsInside(Screen)) { ToggleWardrobe(); return; }
		if (DifficultyButtonRect().IsInside(Screen)) { ToggleDifficulty(); return; }
		if (MutatorButtonRect().IsInside(Screen)) { CycleMutator(); return; }
		if (FieldButtonRect().IsInside(Screen)) { CycleField(); return; }
		if (DailyButtonRect().IsInside(Screen)) { Sfx(ESfx::Click); StartDaily(); return; }
		for (int32 i = 0; i < 3; ++i)
			if (TitleButtonRect(i).IsInside(Screen)) { Sfx(ESfx::Click); StartMode((EMode)i); return; }
		return;
	}
	if (Phase == EPhase::Won || Phase == EPhase::Lost)
	{
		if (MenuButtonRect(1).IsInside(Screen)) { Sfx(ESfx::Click); HandleRestart(); }
		else if (MenuButtonRect(2).IsInside(Screen)) { Sfx(ESfx::Click); HandleMenu(); }
		else if (BoonOffered() && MenuButtonRect(3).IsInside(Screen)) { Sfx(ESfx::Click); bBoonPending = true; HandleRestart(); }
		return;
	}
	if (bBook) { HandleBookClick(Screen); return; }
	if (bPaused)
	{
		// the pause menu: a row runs its action; a click outside the panel carries on
		for (int32 i = 0; i < PauseItems; ++i)
			if (PauseItemRect(i).IsInside(Screen)) { PauseActivate(i); return; }
		if (!PausePanelRect().IsInside(Screen)) { bPaused = false; Sfx(ESfx::Click, 0.6f); }
		return;
	}
	if (Mode == EMode::Survival && bRespite && Phase == EPhase::Playing)
	{
		// the Respite panel holds the field: card toggles, Mend a Pylon, Hold the line
		if (bRespiteCount) return;
		for (int32 i = 0; i < PrismData::CardUnits().Num(); ++i)
			if (PickCardRect(i).IsInside(Screen)) { ToggleSurvCard(i); return; }
		if (PickBackRect().IsInside(Screen)) { MendPylon(); return; }
		if (PickStartRect().IsInside(Screen)) { HoldTheLine(); return; }
		return;
	}

	// the First Light guide's skip pill
	if (CoachStep >= 0 && Phase == EPhase::Playing && CoachSkipRect().IsInside(Screen)) { SkipCoach(); return; }
	// glow motes first: they sit on top of everything
	const float Radius = MoteClickRadius720 * UiScale();
	for (FMote& M : Motes)
	{
		if (M.bDead) continue;
		FVector2D S;
		if (ProjectToScreen(M.Pos, S) && FVector2D::Distance(S, Screen) <= Radius)
		{
			CollectMote(M);
			return;
		}
	}
	for (int32 k = 0; k < PrismData::NumItems; ++k)
		if (ItemShown(k) && ItemRect(k).IsInside(Screen)) { HandleItemKey(k); return; }
	// the tray: the card list, or on a belt run the belt's slots (an empty slot does nothing)
	const int32 NumCards = TrayCount();
	// while something is held for the trash (a belt card, or a glove-carried defender), the trash slot wins over a
	// fresh belt card that is still sliding in across it: otherwise the discard would just select the new card
	const bool bTrashFirst = (SelectedBelt >= 0 || (bGlove && GloveFromRow >= 0)) && CardRect(NumCards).IsInside(Screen);
	if (bBelt && !bTrashFirst)
	{
		// a belt card is hit where it is drawn (still sliding in); later slots draw on top, so test them first
		for (int32 i = NumCards - 1; i >= 0; --i)
			if (Belt.IsValidIndex(i) && BeltCardRect(i).IsInside(Screen)) { HandleBeltKey(i); return; }
		for (int32 i = 0; i < NumCards; ++i)
			if (!Belt.IsValidIndex(i) && CardRect(i).IsInside(Screen)) { HandleBeltKey(i); return; }
	}
	else if (!bBelt)
	{
		for (int32 i = 0; i < NumCards; ++i)
			if (CardRect(i).IsInside(Screen)) { HandleKeyCard(i); return; }
	}
	if (CardRect(NumCards).IsInside(Screen))
	{
		// the trash can doubles as a drop target: dropping a glove-carried defender on it deletes the defender,
		// and on a belt run a held belt card dropped on it is thrown away (the only way to free a slot by choice)
		if (bGlove && GloveFromRow >= 0) TrashHeld();
		else if (SelectedBelt >= 0) DiscardBelt();
		else HandleShovelKey();
		return;
	}
	if (CardRect(NumCards + 1).IsInside(Screen)) { HandleGloveKey(); return; }

	int32 R, C;
	if (ScreenToCell(Screen, R, C)) TryPlace(R, C);
}

void APrismDirector::HandleCancel()
{
	if (bHelp) { bHelp = false; return; }
	if (bScores) { bScores = false; return; }
	if (bGraphics) { bGraphics = false; return; }
	if (bDifficulty) { bDifficulty = false; return; }
	if (bShop) { bShop = false; bCampaign = bShopFromCampaign; bShopFromCampaign = false; return; }
	if (bPuzzle) { bPuzzle = false; return; }
	if (bModes) { bModes = false; return; }
	if (bGeode) { bGeode = false; return; }
	if (bWardrobe) { bWardrobe = false; WardrobePending = -1; return; }
	if (bCampaign) { if (CampaignPick >= 0) CampaignPick = -1; else bCampaign = false; return; }   // the picker steps back to the map first
	if (bBook) { bBook = false; return; }
	SelectedBelt = -1;
	GloveReturn();
	SelectedCard = -1;
	bShovel = false;
	bGlove = false;
	ArmedItem = -1;
}

void APrismDirector::HandleKeyCard(int32 Index)
{
	if (Phase == EPhase::Title)
	{
		if (Index >= 0 && Index < 3) StartMode((EMode)Index);
		return;
	}
	if (bBelt) { HandleBeltKey(Index); return; }   // a belt run has no glow tray: the number keys pick belt slots
	if (Phase != EPhase::Playing || !PrismData::CardUnits().IsValidIndex(Index)) return;
	if (!CardAllowed(Index)) { Sfx(ESfx::Click, 0.5f, 0.7f); return; }   // not in this run's roster (loadout, unearned or boss-locked)
	GloveReturn();
	SelectedBelt = -1;
	bShovel = false;
	bGlove = false;
	ArmedItem = -1;
	SelectedCard = (SelectedCard == Index) ? -1 : Index;
	Sfx(ESfx::Click, 0.7f, SelectedCard >= 0 ? 1.1f : 0.9f);
}

void APrismDirector::HandleBeltKey(int32 Slot)
{
	if (Phase != EPhase::Playing || !bBelt || !Belt.IsValidIndex(Slot)) return;
	if (LockedCards.Contains(Belt[Slot].Card)) { Sfx(ESfx::Click, 0.5f, 0.7f); return; }   // a boss lock holds belt cards too
	GloveReturn();
	SelectedCard = -1;
	bShovel = false;
	bGlove = false;
	ArmedItem = -1;
	SelectedBelt = (SelectedBelt == Slot) ? -1 : Slot;
	Sfx(ESfx::Click, 0.7f, SelectedBelt >= 0 ? 1.1f : 0.9f);
}

const FBeltDef* APrismDirector::CurBelt() const
{
	return bBelt && PrismData::Belts().IsValidIndex(BeltId) ? &PrismData::Belts()[BeltId] : nullptr;
}

FBox2D APrismDirector::BeltCardRect(int32 i) const
{
	const FBox2D B = CardRect(i);
	if (!bBelt || !Belt.IsValidIndex(i)) return B;
	// a fresh belt card glides in from the right at 120 px/s (scaled) until it reaches its slot
	const float Entry = float(CardRect(TrayCount()).Min.X);
	const float Slide = FMath::Max(0.f, (Entry - float(B.Min.X)) - 120.f * UiScale() * Belt[i].Age);
	return FBox2D(B.Min + FVector2D(Slide, 0.f), B.Max + FVector2D(Slide, 0.f));
}

int32 APrismDirector::TrayCount() const
{
	const FBeltDef* B = CurBelt();
	return B ? B->Slots : PrismData::CardUnits().Num();
}

void APrismDirector::StartBelt(int32 Id, int32 Seed)
{
	if (!PrismData::Belts().IsValidIndex(Id)) return;
	bBelt = true;
	BeltId = Id;
	Belt.Reset();
	BeltThefts.Reset();
	SelectedBelt = -1;
	SelectedCard = -1;
	BeltSinceP = 0;
	BeltTimer = PrismData::Belts()[Id].FirstDelay;
	BeltRng.Initialize(20261103 + Seed * 7919);   // its own stream: the main Rng and the wave lists never shift
}

void APrismDirector::DealBeltCard()
{
	const FBeltDef* B = CurBelt();
	if (!B || B->Pool.Num() == 0) return;
	int32 Card = B->PityCard;
	if (BeltSinceP < B->PityAfter)
	{
		// a weighted roll over the pool
		float Sum = 0.f;
		for (const FBeltWeight& Wt : B->Pool) Sum += FMath::Max(0.f, Wt.W);
		float Roll = BeltRng.FRand() * Sum;
		Card = B->Pool.Last().Card;
		for (const FBeltWeight& Wt : B->Pool)
		{
			Roll -= FMath::Max(0.f, Wt.W);
			if (Roll < 0.f) { Card = Wt.Card; break; }
		}
	}
	BeltSinceP = (Card == B->PityCard) ? 0 : BeltSinceP + 1;
	FBeltCard N; N.Card = Card; N.Age = 0.f;
	Belt.Add(N);
}

void APrismDirector::TickBelt(float Dt)
{
	const FBeltDef* B = CurBelt();
	if (!B) return;
	for (FBeltCard& C : Belt) C.Age += Dt;
	for (FBeltTheft& T : BeltThefts) T.Age += Dt;
	BeltThefts.RemoveAll([](const FBeltTheft& T) { return T.Age >= 0.7f; });
	if (Belt.Num() >= B->Slots) return;   // a full belt pauses; it never discards
	BeltTimer -= Dt;
	if (BeltTimer > 0.f) return;
	BeltTimer = B->Interval;
	DealBeltCard();
	Sfx(ESfx::Click, 0.45f, 1.35f);
}

void APrismDirector::DiscardBelt()
{
	if (!Belt.IsValidIndex(SelectedBelt)) return;
	Belt.RemoveAt(SelectedBelt);
	SelectedBelt = -1;
	Sfx(ESfx::Shovel, 0.7f, 1.2f);
}

void APrismDirector::HandleShovelKey()
{
	if (Phase != EPhase::Playing) return;
	GloveReturn();
	SelectedCard = -1;
	SelectedBelt = -1;
	bGlove = false;
	ArmedItem = -1;
	bShovel = !bShovel;
	Sfx(ESfx::Click, 0.7f, bShovel ? 0.8f : 0.9f);
}

void APrismDirector::HandleGloveKey()
{
	if (Phase != EPhase::Playing) return;
	// leaving the tool while still holding a defender sets it back where it came from
	if (bGlove) GloveReturn();
	SelectedCard = -1;
	SelectedBelt = -1;
	bShovel = false;
	ArmedItem = -1;
	bGlove = !bGlove;
	Sfx(ESfx::Click, 0.7f, bGlove ? 0.8f : 0.9f);
}

void APrismDirector::HandleItemKey(int32 Item)
{
	if (Phase != EPhase::Playing || !ItemShown(Item)) return;
	GloveReturn();
	SelectedCard = -1;
	SelectedBelt = -1;
	bShovel = false;
	bGlove = false;
	ArmedItem = (ArmedItem == Item) ? -1 : Item;
	Sfx(ESfx::Click, 0.7f, ArmedItem >= 0 ? 1.2f : 0.9f);
}

void APrismDirector::GloveReturn()
{
	if (GloveFromRow < 0 || GloveFromCol < 0) return;   // carrying nothing
	// the lifted piece never moved from its origin cell, so restoring the cell record is enough
	if (Grid[GloveFromRow][GloveFromCol].Type == EUnit::None)
	{
		Grid[GloveFromRow][GloveFromCol] = GloveHeld;
		if (GloveHeld.Piece) { GloveHeld.Piece->SetActorLocation(CellCenter(GloveFromRow, GloveFromCol, 0.f)); GloveHeld.Piece->Kick(0.6f); }
	}
	else if (GloveHeld.Piece)
	{
		Dispose(GloveHeld.Piece);   // origin was refilled somehow; don't leak the carried actor
	}
	GloveHeld = FDefender();
	GloveFromRow = GloveFromCol = -1;
}

void APrismDirector::TrashHeld()
{
	if (GloveFromRow < 0 || GloveFromCol < 0) return;   // carrying nothing to toss
	// a puff of dust rises from the tile the piece was lifted off, then the carried actor is disposed
	SpawnSparks(CellCenter(GloveFromRow, GloveFromCol, 10.f), FLinearColor(0.55f, 0.42f, 0.25f), 12, 220.f, 0.06f);
	if (GloveHeld.Piece) Dispose(GloveHeld.Piece);
	GloveHeld = FDefender();
	GloveFromRow = GloveFromCol = -1;
	bGlove = false;
	Sfx(ESfx::Shovel);
	Say(TEXT("Tossed in the trash"), 1.3f, FLinearColor(1.f, 0.7f, 0.4f), 0);
}

void APrismDirector::TogglePause()
{
	if (bHelp) { bHelp = false; Sfx(ESfx::Click, 0.6f, 0.9f); return; }
	if (Phase == EPhase::Playing) { bPaused = !bPaused; if (bPaused) PauseSel = 0; Sfx(ESfx::Click); }
}

void APrismDirector::ToggleBook()
{
	bHelp = false;
	bBook = !bBook;
	// open on the tab of a fresh discovery, so the flashed entry is the one featured
	if (bBook)
	{
		BookSel = -1; BookPage = 0; MurkSel = -1;
		if (NewlyDiscovered >= 0 && NewlyDiscovered < PrismData::CodexCount())
		{
			bBookMurk = false; bBookKeeps = false;
			BookTab = BookTabOf(NewlyDiscovered);
			BookPage = FMath::Max(0, BookRows(BookTab).Find(NewlyDiscovered)) / BookPageRows;
		}
	}
	Sfx(ESfx::Click, 0.8f, bBook ? 1.15f : 0.9f);
}

void APrismDirector::CollectMote(FMote& M)
{
	const int32 V = FMath::RoundToInt(M.Value * ActiveDiff().GlowMult);   // x1 on Steadfast
	Glow += V;
	RunGlowGained += V;
	MotesCollected++;
	M.bDead = true;
	Sfx(ESfx::Collect, 1.f, M.Value > 25 ? 0.9f : (M.Value < 25 ? 1.12f : 1.f));
	Pop(M.Pos + FVector(0, 0, 30.f), FString::Printf(TEXT("+%d"), V), MoteColor, 1.1f);
	SpawnSparks(M.Pos, MoteColor * 2.f, 7, 170.f, 0.05f);
	SpawnLight(M.Pos + FVector(0, 0, 30.f), MoteColor, 8.f, Tile * 1.2f, 0.35f);
	Dispose(M.Piece);
}

void APrismDirector::HandleRestart()
{
	if (Phase == EPhase::Title) return;
	// today's daily replays as the daily: ClearRun drops bDailyRun, and StartDaily only launches from the title
	if (bDailyRun) { const int32 Day = DailyRunSeed; Phase = EPhase::Title; StartDaily(Day); return; }   // same day, even past midnight
	if (Mode == EMode::Survival) CompleteVigil();   // leaving a Vigil early still pays the watches it held
	if (Mode == EMode::Puzzle) StartPuzzle(PuzzleIndex);   // replay the same board, not a blank StartMode
	else if (Mode == EMode::Trial) StartTrial(TrialIndex);   // replay the same trial board
	else StartMode(Mode, CampaignLevel);                   // a campaign level replays the same level and loadout; the Vigil starts over
}

void APrismDirector::HandleMenu()
{
	if (Mode == EMode::Survival && Phase != EPhase::Title) CompleteVigil();   // quitting a Vigil to the menu pays its new watches
	ClearRun();   // also clears the board rules
	bCoachReplay = false;   // a replayed guide left unfinished is not carried into the next First Light
	if (CampaignLevel >= 0) { bCampaign = true; CampaignPick = -1; }   // back from a level lands on the map
	CampaignLevel = -1;
	Phase = EPhase::Title;
	// the title always shows the daytime meadow, whatever board the last level used
	if (CurBoard != EBoard::Day) { CurBoard = EBoard::Day; BuildField(); }
	SetupTitleDemo();
}

void APrismDirector::RequestRestart()
{
	if (Phase != EPhase::Playing) { HandleRestart(); return; }   // end screen / title: unchanged, acts at once
	bConfirmFromPause = bPaused;
	bPaused = true;   // hold the run while the prompt is up
	RunConfirm = EConfirm::Restart;
	Sfx(ESfx::Click, 0.8f, 1.1f);
}

void APrismDirector::RequestMenu()
{
	if (Phase != EPhase::Playing) { HandleMenu(); return; }
	bConfirmFromPause = bPaused;
	bPaused = true;
	RunConfirm = EConfirm::Quit;
	Sfx(ESfx::Click, 0.8f, 1.1f);
}

void APrismDirector::ConfirmRun(bool bYes)
{
	const EConfirm C = RunConfirm;
	if (C == EConfirm::None) return;
	RunConfirm = EConfirm::None;
	if (!bYes)
	{
		if (!bConfirmFromPause) bPaused = false;   // R / M pressed in play: straight back to the run
		bConfirmFromPause = false;
		Sfx(ESfx::Click, 0.6f, 0.9f);
		return;
	}
	bConfirmFromPause = false;
	bPaused = false;
	Sfx(ESfx::Click);
	if (C == EConfirm::Restart) HandleRestart();
	else HandleMenu();
}

void APrismDirector::PauseMove(int32 Dir)
{
	PauseSel = (PauseSel + Dir + PauseItems) % PauseItems;
	Sfx(ESfx::Click, 0.4f, 1.2f);
}

void APrismDirector::PauseActivate(int32 Index)
{
	if (!bPaused || Phase != EPhase::Playing) return;
	PauseSel = FMath::Clamp(Index, 0, PauseItems - 1);
	switch (PauseSel)
	{
	case 0: bPaused = false; Sfx(ESfx::Click, 0.6f); break;   // Resume
	case 1: RequestRestart(); break;
	case 2: ToggleBook(); break;                              // the Codex opens over the paused run; closing it returns here
	case 3: bGraphics = true; Sfx(ESfx::Click, 0.8f, 1.15f); break;   // Options: the graphics picker, over the paused run
	default: RequestMenu(); break;                            // Quit to title
	}
}

FBox2D APrismDirector::PausePanelRect() const
{
	const float s = UiScale();
	const FVector2D C(ViewSize.X * 0.5f, ViewSize.Y * 0.5f);
	return FBox2D(C - FVector2D(210 * s, 214 * s), C + FVector2D(210 * s, 214 * s));
}

FBox2D APrismDirector::PauseItemRect(int32 Index) const
{
	const float s = UiScale();
	const FBox2D P = PausePanelRect();
	const FVector2D C(ViewSize.X * 0.5f, float(P.Min.Y) + 128 * s + Index * 58.f * s);
	return FBox2D(C - FVector2D(160 * s, 23 * s), C + FVector2D(160 * s, 23 * s));
}

FBox2D APrismDirector::ConfirmPanelRect() const
{
	const float s = UiScale();
	const FVector2D C(ViewSize.X * 0.5f, ViewSize.Y * 0.5f);
	return FBox2D(C - FVector2D(230 * s, 110 * s), C + FVector2D(230 * s, 110 * s));
}

FBox2D APrismDirector::ConfirmButtonRect(int32 Index) const
{
	const float s = UiScale();
	const FVector2D C(ViewSize.X * 0.5f + (Index == 0 ? -100.f : 100.f) * s, float(ConfirmPanelRect().Max.Y) - 58 * s);
	return FBox2D(C - FVector2D(88 * s, 23 * s), C + FVector2D(88 * s, 23 * s));
}

// ------------------------------------------------------------------ placing and fusing

// rank-up scaling: Lv1 = x1.00 (baseline, so an un-ranked board is unchanged), Lv2 = x1.35, Lv3 = x1.70
static float LevelMult(int32 Level)
{
	return 1.f + 0.35f * float(FMath::Max(0, Level - 1));
}

// " (drops Lens, Rind)" when a fusion would throw away items riding on the defender; empty when it carries none
static FString DroppedModsNote(uint8 Mods)
{
	FString List;
	for (int32 k = 0; k < PrismData::NumItems; ++k)
		if (Mods & (1 << k)) List += (List.IsEmpty() ? TEXT("") : TEXT(", ")) + FString(PrismData::ItemShort(k));
	return List.IsEmpty() ? FString() : FString::Printf(TEXT(" (drops %s)"), *List);
}

// " (starts Lv 2, Honed)" for a fusion whose result would not start as a plain Lv1; empty when it would
// Floor is the recipe mastery rank floor (tier 2 starts the result at Lv 2), the same one ApplyHone uses
static FString HoneNote(const FHoneIn& In, int32 Floor)
{
	const int32 Lv = FMath::Min(FMath::Max(In.Rank(), Floor), int32(PrismConst::MaxDefenderLevel));
	if (Lv <= 1 && !In.Honed()) return FString();
	return FString::Printf(TEXT(" (starts Lv %d%s)"), Lv, In.Honed() ? TEXT(", Honed") : TEXT(""));
}

float APrismDirector::MaxHP(const FDefender& Df) const
{
	return PrismData::Unit(Df.Type).HP * LevelMult(Df.Level) * ((Df.Mods & Mod_Rind) ? 1.5f : 1.f);
}

float APrismDirector::DmgMult(const FDefender& Df) const
{
	return LevelMult(Df.Level) * ((Df.Mods & Mod_Lens) ? 1.25f : 1.f);
}

float APrismDirector::IntervalMult(const FDefender& Df) const
{
	return (Df.Mods & Mod_Quick) ? 0.8f : 1.f;
}

float APrismDirector::CadenceAt(int32 Row, int32 Col) const
{
	// a Chordstone hums to the four defenders beside it; two Chordstones do not add up, the strongest one counts
	float Best = 1.f;
	static const int32 Dr[4] = { -1, 1, 0, 0 };
	static const int32 Dc[4] = { 0, 0, -1, 1 };
	for (int32 k = 0; k < 4; ++k)
	{
		const int32 nr = Row + Dr[k], nc = Col + Dc[k];
		if (nr < 0 || nr >= Rows || nc < 0 || nc >= FieldCols) continue;
		const FDefender& N = Grid[nr][nc];
		if (N.Type == EUnit::None || N.FrozenLeft > 0.f || N.CalcifyLeft > 0.f) continue;
		const float A = PrismData::Unit(N.Type).CadenceAura;
		if (A > 0.f) Best = FMath::Min(Best, A);
	}
	return Best;
}

float APrismDirector::IntervalMult(const FDefender& Df, int32 Row, int32 Col) const
{
	// Quickglass and a Chordstone's hum do not stack: the quicker of the two sets the beat
	return FMath::Min(IntervalMult(Df), CadenceAt(Row, Col));
}

bool APrismDirector::IsPushable(const FEnemy& E) const
{
	if (E.bDead || E.bUnder || E.bVaulting || E.bSinking || E.bEscaping || E.ShiftT >= 0.f || E.BossId >= 0) return false;
	const FEnemyDef& ED = PrismData::Enemy(E.Type);
	if (ED.bBoss || ED.bMiniBoss || ED.bWide) return false;
	return E.X <= float(FieldCols);
}

FString APrismDirector::ItemRefusal(int32 Item, const FDefender& Df) const
{
	if (Item < 0 || Item >= PrismData::NumItems) return TEXT("No item armed");
	if (Df.Type == EUnit::None) return FString::Printf(TEXT("Put the %s on a defender"), PrismData::ItemShort(Item));
	if (Df.Mods & (1 << Item)) return FString::Printf(TEXT("Already has a %s"), PrismData::ItemShort(Item));
	if (!PrismData::ItemApplies(Item, Df.Type))
		return FString::Printf(TEXT("A %s would not help %s"), PrismData::ItemShort(Item), *PrismData::Unit(Df.Type).Name);
	if (ItemCharges[Item] <= 0) return TEXT("No charges left");
	return FString();
}

bool APrismDirector::TryPlace(int32 Row, int32 Col)
{
	FDefender& Cell = Grid[Row][Col];
	if (bShovel)
	{
		if (Cell.Type != EUnit::None)
		{
			// Mirrorglass: the shovel lifts the mirrored twin too
			const int32 MRow = Rows - 1 - Row;
			if (CurTrial() && CurTrial()->Curio == ECurio::Mirrorglass && MRow != Row && MRow >= 0 && MRow < Rows
				&& Grid[MRow][Col].Type == Cell.Type)
			{
				RemoveUnit(MRow, Col);
				SpawnSparks(CellCenter(MRow, Col, 10.f), FLinearColor(0.55f, 0.42f, 0.25f), 12, 220.f, 0.06f);
			}
			RemoveUnit(Row, Col);
			Sfx(ESfx::Shovel);
			SpawnSparks(CellCenter(Row, Col, 10.f), FLinearColor(0.55f, 0.42f, 0.25f), 12, 220.f, 0.06f);
		}
		bShovel = false;
		return true;
	}
	if (bGlove)
	{
		if (GloveFromRow < 0)
		{
			// first click: lift the defender off this tile. The cell record is saved and cleared
			// WITHOUT disposing the actor, so the same live piece travels to wherever it is set down.
			if (Cell.Type == EUnit::None) { Sfx(ESfx::Error); Say(TEXT("Nothing here to move"), 1.5f, FLinearColor(1.f, 0.7f, 0.4f), 0); return false; }
			GloveHeld = Cell;
			GloveFromRow = Row; GloveFromCol = Col;
			Cell = FDefender();
			if (GloveHeld.Piece) { GloveHeld.Piece->Kick(1.f); GloveHeld.Piece->Flash(0.15f); }
			Sfx(ESfx::Click, 0.8f, 1.2f);
			return true;
		}
		// second click: set the carried defender down. An empty tile takes it (board rules permitting); an apex
		// dropped on an apex partner fuses the two into an ultimate for a glow fee. A refused drop keeps it in hand.
		int32 URIdx = -1, Fee = 0;
		const EGloveDrop Drop = ResolveGloveDrop(Row, Col, URIdx, Fee);
		const FLinearColor Warn(1.f, 0.7f, 0.4f);
		switch (Drop)
		{
		case EGloveDrop::Taken: Sfx(ESfx::Error); Say(TEXT("That tile is taken"), 1.5f, Warn, 0); return false;
		case EGloveDrop::NoUltimate:
			Sfx(ESfx::Error);
			Say(FString::Printf(TEXT("No ultimate for %s + %s"), *PrismData::Unit(GloveHeld.Type).Name, *PrismData::Unit(Cell.Type).Name), 1.8f, Warn, 0);
			return false;
		case EGloveDrop::Blocked:
		{
			int32 Raft = 0; FString Why;
			CanStandOn(Row, Col, GloveHeld.Type, true, GloveFromRow, Raft, Why);
			Sfx(ESfx::Error); Say(Why + TEXT("; fuse it onto a defender instead"), 1.8f, Warn, 0);
			return false;
		}
		case EGloveDrop::NeedGlow:
			Sfx(ESfx::Error);
			Say(URIdx >= 0 ? FString::Printf(TEXT("Ultimate needs %d glow"), Fee) : FString::Printf(TEXT("Not enough glow (+%d for a raft)"), Fee), 1.8f, Warn, 0);
			return false;
		case EGloveDrop::Ultimate:
		{
			// the lift kept the carried actor alive: dispose of it, then the target tile becomes the ultimate
			if (GloveHeld.Piece) Dispose(GloveHeld.Piece);
			const EUnit WasType = Cell.Type;
			FHoneIn In; In.Add(Cell); In.Add(GloveHeld);
			PlaceUnit(Row, Col, PrismData::Recipes()[URIdx].Result);
			ApplyHone(Row, Col, In, URIdx);
			Glow -= Fee;
			Fusions++;
			CelebrateFusion(Row, Col, URIdx, WasType);
			GloveHeld = FDefender();
			GloveFromRow = GloveFromCol = -1;
			bGlove = false;
			return true;
		}
		case EGloveDrop::Move:
		default:
			break;
		}
		Cell = GloveHeld;
		if (Cell.Piece) { Cell.Piece->SetActorLocation(CellCenter(Row, Col, 0.f)); Cell.Piece->Kick(1.f); Cell.Piece->Flash(0.15f); }
		if (Fee > 0)
		{
			Glow -= Fee;   // a raft for a defender carried off dry land onto water
			Pop(CellCenter(Row, Col, 90.f), FString::Printf(TEXT("-%d"), Fee), FLinearColor(0.75f, 0.85f, 1.f), 0.8f);
		}
		GloveHeld = FDefender();
		GloveFromRow = GloveFromCol = -1;
		bGlove = false;
		Sfx(ESfx::Place);
		return true;
	}
	if (ArmedItem >= 0)
	{
		// an upgrade item goes on a placed defender: one charge, one of each kind per defender
		const int32 k = ArmedItem;
		const FString Why = ItemRefusal(k, Cell);
		if (!Why.IsEmpty()) { Sfx(ESfx::Error); Say(Why, 1.8f, FLinearColor(1.f, 0.7f, 0.4f), 0); return false; }
		Cell.Mods |= uint8(1 << k);
		ItemCharges[k]--;
		if (k == 1) Cell.HP = MaxHP(Cell);   // the Rind heals to its new, higher max
		if (Cell.Piece) { Cell.Piece->Kick(1.f); Cell.Piece->Flash(0.3f); }
		const FLinearColor ItemC = k == 0 ? FLinearColor(1.f, 0.56f, 0.36f) : (k == 1 ? FLinearColor(0.45f, 1.f, 0.55f) : FLinearColor(0.4f, 0.9f, 1.f));
		SpawnRing(CellCenter(Row, Col, 6.f), 0.9f, ItemC * 2.5f, 0.5f, 2.0f);
		SpawnSparks(CellCenter(Row, Col, 60.f), ItemC * 3.f, 12, 240.f, 0.06f);
		Sfx(ESfx::Fuse, 0.7f, 1.3f);
		Pop(CellCenter(Row, Col, 120.f), PrismData::ItemShort(k), ItemC, 1.1f);
		Say(FString::Printf(TEXT("%s: %s"), PrismData::ItemName(k), *PrismData::Unit(Cell.Type).Name), 1.8f, ItemC);
		ArmedItem = -1;
		return true;
	}
	if (Cell.Type != EUnit::None && Cell.FrozenLeft > 0.f && Cell.FreezeClicks < 3)
	{
		// a click chips the ice: 1 s off the freeze, at most three clicks per freeze
		Cell.FreezeClicks++;
		Cell.FrozenLeft = FMath::Max(0.f, Cell.FrozenLeft - 1.f);
		SpawnSparks(CellCenter(Row, Col, 50.f), FLinearColor(0.7f, 0.95f, 1.8f), 8, 220.f, 0.06f);
		Sfx(ESfx::Smash, 0.6f, 1.4f);
		if (Cell.Piece) Cell.Piece->Kick(0.6f);
		if (Cell.FrozenLeft <= 0.f) ThawPiece(Cell);
		return true;
	}
	if (HeldUnit() < 0) return false;
	return DropUnit(Row, Col, SelectedBelt >= 0);
}

bool APrismDirector::DropUnit(int32 Row, int32 Col, bool bFree)
{
	FDefender& Cell = Grid[Row][Col];
	const int32 Card = HeldUnit();
	if (!PrismData::CardUnits().IsValidIndex(Card)) return false;
	const EUnit CardType = PrismData::CardUnits()[Card];
	const FUnitDef& D = PrismData::Unit(CardType);
	if (!bFree && CardCooldown[Card] > 0.f) { Sfx(ESfx::Error); Say(TEXT("That card is still recharging"), 1.5f, FLinearColor(1.f, 0.7f, 0.4f), 0); return false; }
	// board rules only bite on a bare cell: ranking up or fusing onto a defender already there is always allowed
	const bool bBare = Cell.Type == EUnit::None;
	int32 Raft = 0;
	FString Why;
	if (!CanStandOn(Row, Col, CardType, bBare, -1, Raft, Why))
	{
		Sfx(ESfx::Error); Say(Why + TEXT("; fuse it onto a defender instead"), 1.8f, FLinearColor(1.f, 0.7f, 0.4f), 0); return false;
	}
	if (bFree) Raft = 0;   // a belt card is free, raft included (a flooded cell takes it as if on a raft)
	// recipe mastery tier 1: a fusion through a mastered recipe takes 10% off the card's cost and cooldown
	int32 MIdx = -1;
	{
		int32 R0 = -1, Cr = -1, Cc = -1;
		const int32 T0 = TriadAt(Row, Col, CardType, Cr, Cc);
		if (T0 >= 0) MIdx = PrismData::Recipes().Num() + T0;
		else if (PrismData::ResolveCardDrop(Cell.Type, Cell.Level, CardType, bForceRankHeld, R0) == EDrop::Fuse) MIdx = R0;
	}
	const int32 CardPrice = MasteryPrice(MIdx, D.Cost);
	const bool bMasteredDrop = MIdx >= 0 && MasteryApplies() && MasteryOf(MIdx) >= 1;   // tier 1: shorter recharge, even on a cheap card
	const float CardCd = bMasteredDrop ? D.Cooldown * 0.9f : D.Cooldown;
	if (!bFree && Glow < CardPrice + Raft)
	{
		Sfx(ESfx::Error);
		Say(Raft > 0 ? FString::Printf(TEXT("Not enough glow (+%d for a raft)"), Raft) : FString(TEXT("Not enough glow")), 1.5f, FLinearColor(1.f, 0.7f, 0.4f), 0);
		return false;
	}

	// one resolver decides what the drop does; a same-card drop fuses when a self-recipe exists unless Shift forces a rank-up.
	// The recipe index is taken here, before PlaceUnit changes the cell.
	int32 RIdx = -1;
	const EDrop Kind = PrismData::ResolveCardDrop(Cell.Type, Cell.Level, CardType, bForceRankHeld, RIdx);
	if (CurTrial() && CurTrial()->Curio == ECurio::Mirrorglass && !MirrorAgrees(Row, Col, CardType, Kind, RIdx))
	{
		// Mirrorglass: both halves land or neither does, so a blocked or mismatched twin refuses the whole drop
		Sfx(ESfx::Error); Say(TEXT("The mirror cell is taken"), 1.8f, FLinearColor(1.f, 0.7f, 0.4f), 0); return false;
	}
	if (!bFree && WeaveRefuses())
	{
		// Weavechain: the drop budget is spent; only the glove can still join what is on the field
		Sfx(ESfx::Error); Say(TEXT("No drops left in the weave's budget"), 1.8f, FLinearColor(1.f, 0.7f, 0.4f), 0); return false;
	}
	// Phase 4 triads come before the pair recipes: A placed, B dropped on it, the catalyst beside A in the lane
	// (a lane triad) or above / below it in the same column (a column triad)
	int32 CatRow = -1, CatCol = -1;
	const int32 Tri = TriadAt(Row, Col, CardType, CatRow, CatCol);
	// content breadth: a level objective may refuse the drop (no producers, or the defender cap already reached)
	if (const FLevelDef* G = GoalLevel())
	{
		const EUnit Made = Tri >= 0 ? PrismData::Triads()[Tri].Result
			: (Kind == EDrop::Fuse && PrismData::Recipes().IsValidIndex(RIdx) ? PrismData::Recipes()[RIdx].Result : CardType);
		FString GoalWhy;
		if (PrismData::GoalBarsUnit(*G, Made)) GoalWhy = FString::Printf(TEXT("Lean stores: no glow producers here (%s)"), *PrismData::Unit(Made).Name);
		else if (G->Goal == ELevelGoal::Cap && Tri < 0 && Kind == EDrop::Place && bBare && DefenderCount() >= G->GoalValue)
			GoalWhy = FString::Printf(TEXT("Defender cap: at most %d on the field"), G->GoalValue);
		if (!GoalWhy.IsEmpty()) { Sfx(ESfx::Error); Say(GoalWhy, 1.8f, FLinearColor(1.f, 0.7f, 0.4f), 0); return false; }
	}
	if (Tri >= 0)
	{
		if (Grid[CatRow][CatCol].Level > 1)
		{
			Sfx(ESfx::Error); Say(TEXT("catalyst must be unranked"), 2.f, FLinearColor(1.f, 0.5f, 0.5f), 0); return false;
		}
		const EUnit Result = PrismData::Triads()[Tri].Result;
		// a triad route to an ultimate pays the same fusion fee as the glove pair (the ultimate's Cost)
		const int32 Fee = PrismData::Tier(Result) == 3 ? MasteryPrice(PrismData::Recipes().Num() + Tri, PrismData::Unit(Result).Cost) : 0;
		if (Fee > 0 && Glow < Fee + (bFree ? 0 : CardPrice))
		{
			Sfx(ESfx::Error); Say(FString::Printf(TEXT("Need %d glow for the fusion fee"), Fee), 1.8f, FLinearColor(1.f, 0.7f, 0.4f), 0); return false;
		}
		SpawnFx(CellCenter(CatRow, CatCol, 50.f), 0.9f, PrismData::Unit(Grid[CatRow][CatCol].Type).Color * 2.f, 0.35f, 1.2f);
		FHoneIn In; In.Add(Grid[Row][Col]); In.Add(Grid[CatRow][CatCol]); In.AddCard();
		RemoveUnit(CatRow, CatCol);   // the catalyst is used up
		if (Fee > 0)
		{
			Glow -= Fee;
			Pop(CellCenter(Row, Col, 120.f), FString::Printf(TEXT("-%d fee"), Fee), FLinearColor(1.f, 0.85f, 0.5f), 0.9f);
		}
		const EUnit WasType = Grid[Row][Col].Type;
		PlaceUnit(Row, Col, Result);
		ApplyHone(Row, Col, In, PrismData::Recipes().Num() + Tri);
		Fusions++;
		CelebrateFusion(Row, Col, PrismData::Recipes().Num() + Tri, WasType);
	}
	else switch (Kind)
	{
	case EDrop::Place:
	{
		PlaceUnit(Row, Col, CardType);
		Sfx(ESfx::Place);
		if (!bFree)
		{
			Pop(CellCenter(Row, Col, 90.f), FString::Printf(TEXT("-%d"), int32(D.Cost) + Raft), FLinearColor(0.75f, 0.85f, 1.f), 0.8f);
			Glow -= Raft;
		}
		break;
	}
	case EDrop::MaxRank:
	{
		Sfx(ESfx::Error);
		Say(FString::Printf(TEXT("%s is already at max rank (Lv %d)"), *D.Name, PrismConst::MaxDefenderLevel), 2.f, FLinearColor(1.f, 0.7f, 0.4f), 0);
		return false;
	}
	case EDrop::RankUp:
	{
		// rank-up: dropping a defender's own card on it merges the two into one higher rank (Lv N -> N+1)
		Cell.Level++;
		Cell.HP = MaxHP(Cell);   // the merge restores it to the new, higher max (a Rind keeps its x1.5)
		if (Cell.Piece)
		{
			// the crystal grows and brightens a step with each rank, so the board reads the level at a glance
			Cell.Piece->SetBaseScale(FVector(1.f + 0.12f * float(Cell.Level - 1)));
			Cell.Piece->SetBrightness(1.f + 0.28f * float(Cell.Level - 1));
			Cell.Piece->Kick(1.f);
			Cell.Piece->Flash(0.3f);
		}
		SpawnFx(CellCenter(Row, Col, 50.f), 1.1f, PrismData::Unit(Cell.Type).Color * 2.f, 0.4f, 1.5f);
		SpawnRing(CellCenter(Row, Col, 6.f), 1.0f, PrismData::Unit(Cell.Type).Color * 2.5f, 0.55f, 2.0f);
		SpawnSparks(CellCenter(Row, Col, 60.f), PrismData::Unit(Cell.Type).Color * 3.f, 14, 280.f, 0.06f);
		Sfx(ESfx::Fuse);
		Pop(CellCenter(Row, Col, 120.f), FString::Printf(TEXT("Lv %d"), Cell.Level), FLinearColor(1.f, 0.9f, 0.5f), 1.2f);
		Say(FString::Printf(TEXT("%s ranked up to Lv %d!"), *D.Name, Cell.Level), 2.f, FLinearColor(1.f, 0.92f, 0.6f));
		break;
	}
	case EDrop::NoRecipe:
	{
		Sfx(ESfx::Error);
		// a near miss on a hidden recipe flickers "close" and earns a Codex clue instead of the plain refusal
		if (!GiveClue(Row, Col, Cell.Type, CardType))
			Say(FString::Printf(TEXT("No fusion for %s + %s"), *PrismData::Unit(Cell.Type).Name, *D.Name), 2.f, FLinearColor(1.f, 0.5f, 0.5f), 0);
		return false;
	}
	case EDrop::Fuse:
	{
		const EUnit Result = PrismData::Recipes()[RIdx].Result;
		LastFuseRecipe = RIdx;
		const EUnit WasType = Cell.Type;
		FHoneIn In; In.Add(Cell); In.AddCard();
		PlaceUnit(Row, Col, Result);
		ApplyHone(Row, Col, In, RIdx);
		Fusions++;
		CelebrateFusion(Row, Col, RIdx, WasType);
		if (CurTrial() && CurTrial()->Curio == ECurio::Kilnwork)
		{
			// Kilnwork: a fusion the kiln ordered is fired into it
			const int32 Gi = KilnGoal.IndexOfByKey(Result);
			if (Gi != INDEX_NONE && KilnHave.IsValidIndex(Gi) && KilnNeed.IsValidIndex(Gi))
			{
				KilnHave[Gi]++;
				Pop(CellCenter(Row, Col, 175.f), FString::Printf(TEXT("Kiln %d/%d"), FMath::Min(KilnHave[Gi], KilnNeed[Gi]), KilnNeed[Gi]), FLinearColor(1.f, 0.7f, 0.35f), 1.1f);
			}
		}
		break;
	}
	}
	if (CurTrial() && CurTrial()->Curio == ECurio::Mirrorglass) MirrorDrop(Row, Col, Card, Kind);
	if (!bFree && CurTrial() && CurTrial()->Curio == ECurio::Weavechain) ++WeaveDrops;
	if (bFree)
	{
		// the belt card is spent: its slot frees and the cards behind it close up
		Belt.RemoveAt(SelectedBelt);
		SelectedBelt = -1;
		return true;
	}
	Glow -= CardPrice;
	CardCooldown[Card] = CardCd;
	SelectedCard = -1;
	return true;
}

bool APrismDirector::CanStandOn(int32 Row, int32 Col, EUnit T, bool bBare, int32 FromRow, int32& OutRaft, FString& OutWhy) const
{
	OutRaft = 0;
	OutWhy.Reset();
	// board rules only bite on a bare cell: ranking up or fusing onto a defender already there is always allowed
	if (!bBare) return true;
	if (HasRule(EBoardRule::Seal, Row, Col))
	{
		bool bGnawed = false;   // a tile a Rootgnaw chewed shut says so (it is no boss's seal)
		for (const FRuleTile& R : BoardRules)
			if (R.Rule == EBoardRule::Seal && R.Owner == RootgnawSealOwner && R.Telegraph <= 0.f && R.Row == Row && R.Col == Col) bGnawed = true;
		OutWhy = bGnawed ? TEXT("Gnawed shut by a Rootgnaw") : TEXT("Sealed by the boss");
		if (IsBrokenCol(Col)) OutWhy = TEXT("Broken causeway: foes cross, nothing stands");
		for (const FRuleTile& R : BoardRules)
			if (R.Rule == EBoardRule::Seal && R.Owner == ReliquarySealOwner && R.Row == Row && R.Col == Col) OutWhy = TEXT("The Reliquary rests here: guard it, nothing stands on it");
		return false;
	}
	const FUnitDef& U = PrismData::Unit(T);
	if (CurBoard == EBoard::Roof && U.Bolts > 0 && !U.bLobbed) { OutWhy = TEXT("Only lobbers on bare slate"); return false; }
	// a card needs a raft on any water (or flooded) cell; a carried defender already afloat keeps its raft
	if (IsFlooded(Row, Col) && (FromRow < 0 || !IsWater(FromRow))) OutRaft = PrismConst::RaftCost;
	return true;
}

EGloveDrop APrismDirector::ResolveGloveDrop(int32 Row, int32 Col, int32& OutRecipe, int32& OutFee) const
{
	OutRecipe = -1;
	OutFee = 0;
	const FDefender& Cell = Grid[Row][Col];
	if (Cell.Type != EUnit::None)
	{
		// only apex onto apex fuses (an ultimate); every other drop on a defender is refused
		if (PrismData::Tier(GloveHeld.Type) != 2 || PrismData::Tier(Cell.Type) != 2) return EGloveDrop::Taken;
		const int32 RIdx = PrismData::RecipeIndex(Cell.Type, GloveHeld.Type);
		if (RIdx < 0 || PrismData::Tier(PrismData::Recipes()[RIdx].Result) != 3) return EGloveDrop::NoUltimate;
		OutRecipe = RIdx;
		OutFee = MasteryPrice(RIdx, PrismData::Unit(PrismData::Recipes()[RIdx].Result).Cost);   // an ultimate's Cost is its fusion fee (mastery: -10%)
		return Glow >= OutFee ? EGloveDrop::Ultimate : EGloveDrop::NeedGlow;
	}
	FString Why;
	if (!CanStandOn(Row, Col, GloveHeld.Type, true, GloveFromRow, OutFee, Why)) return EGloveDrop::Blocked;
	return Glow >= OutFee ? EGloveDrop::Move : EGloveDrop::NeedGlow;
}

int32 APrismDirector::TriadAt(int32 Row, int32 Col, EUnit Card, int32& OutCatRow, int32& OutCatCol) const
{
	OutCatRow = OutCatCol = -1;
	if (Row < 0 || Row >= Rows || Col < 0 || Col >= FieldCols) return -1;
	if (CurTrial() && CurTrial()->Curio == ECurio::Mirrorglass) return -1;   // the mirror twin would need its own catalyst
	const EUnit Placed = Grid[Row][Col].Type;
	if (Placed == EUnit::None) return -1;
	const EUnit Left = Col > 0 ? Grid[Row][Col - 1].Type : EUnit::None;
	const EUnit Right = Col + 1 < FieldCols ? Grid[Row][Col + 1].Type : EUnit::None;
	const EUnit Up = Row > 0 ? Grid[Row - 1][Col].Type : EUnit::None;
	const EUnit Down = Row + 1 < Rows ? Grid[Row + 1][Col].Type : EUnit::None;
	ETriadSide Side = ETriadSide::None;
	const int32 T = PrismData::FindTriad(Placed, Card, Left, Right, Up, Down, Side);
	if (T < 0) return -1;
	OutCatRow = Side == ETriadSide::Up ? Row - 1 : (Side == ETriadSide::Down ? Row + 1 : Row);
	OutCatCol = Side == ETriadSide::Left ? Col - 1 : (Side == ETriadSide::Right ? Col + 1 : Col);
	return T;
}

void APrismDirector::CelebrateFusion(int32 Row, int32 Col, int32 RIdx, EUnit Replaced)
{
	const EUnit Result = PrismData::CodexResult(RIdx);
	RunFuseTier[FMath::Clamp(PrismData::Tier(Result), 0, 3)]++;   // the Keepsakes ledger counts fusions by result tier
	if (Replaced == EUnit::None)
	{
		const int32 NR = PrismData::Recipes().Num();
		if (RIdx >= 0 && RIdx < NR) Replaced = PrismData::Recipes()[RIdx].A;
		else if (RIdx - NR >= 0 && RIdx - NR < PrismData::Triads().Num()) Replaced = PrismData::Triads()[RIdx - NR].A;
	}
	// the payoff grows with the result's tier: every fusion gets the base burst below, an apex
	// adds a wider second ring and a rising chord, an ultimate adds a sweep of light down its
	// lane, a sting and a short dip in game time
	const int32 FuseTier = PrismData::Tier(Result);
	LastFusionTier = FuseTier;
	if (FuseTier >= 2)
	{
		SpawnRing(CellCenter(Row, Col, 10.f), 2.0f, PrismData::Unit(Result).Color * 2.f, 0.95f, 2.8f);
		Sfx(ESfx::Fuse, 0.7f, 1.26f);
		Sfx(ESfx::Ready, 0.55f, 1.5f);
	}
	if (FuseTier >= 3)
	{
		FusionDipLeft = FusionDipTime;
		// the lane sweep is a flash source: Comfort's Flashes option dims it (Reduced) or drops it (Off)
		const float SweepFlash = FlashScale();
		for (int32 C = 0; C < FieldCols && SweepFlash > 0.f; ++C)
		{
			const float Fall = 1.f - 0.6f * float(FMath::Abs(C - Col)) / float(FMath::Max(1, FieldCols - 1));
			SpawnLight(CellCenter(Row, C, 80.f), PrismData::Unit(Result).Color, 10.f * Fall * SweepFlash, Tile * 1.4f, 0.55f + 0.05f * FMath::Abs(C - Col));
			if (C != Col) SpawnBeam(CellCenter(Row, C, 0.f), PrismData::Unit(Result).Color, 3.f * Fall, 0.3f, 0.5f);
		}
		Sfx(ESfx::Pylon, 0.75f, 1.f);
		Sfx(ESfx::Horn, 0.45f, 1.5f);
		Shake(PrismConst::ShakeSeconds * 1.6f);
	}
	SpawnFx(CellCenter(Row, Col, 50.f), 1.3f, PrismData::Unit(Result).Color * 2.f, 0.45f, 1.6f);
	SpawnRing(CellCenter(Row, Col, 6.f), 1.2f, PrismData::Unit(Result).Color * 2.5f, 0.6f, 2.2f);
	SpawnSparks(CellCenter(Row, Col, 60.f), PrismData::Unit(Result).Color * 3.f, 18, 300.f, 0.06f);
	Sfx(ESfx::Fuse);
	Shake();
	SpawnBeam(CellCenter(Row, Col, 0.f), FLinearColor(1.f, 0.82f, 0.4f), 6.f, 0.55f, 0.7f);
	SpawnLight(CellCenter(Row, Col, 90.f), PrismData::Unit(Result).Color, 22.f, Tile * 2.2f, 0.7f);
	ScreenFlash(FLinearColor(1.f, 0.88f, 0.55f), 0.3f);
	Pop(CellCenter(Row, Col, 120.f), TEXT("Fused!"), FLinearColor(0.6f, 1.f, 0.7f), 1.2f);
	// recipe mastery: every fusion of this entry counts (Discovered.csv v3); crossing 5 / 15 / 40 earns a tier
	if (FuseCounts.Num() < PrismData::CodexCount()) FuseCounts.SetNumZeroed(PrismData::CodexCount());
	if (FuseCounts.IsValidIndex(RIdx))
	{
		const int32 WasTier = MasteryOf(RIdx);
		++FuseCounts[RIdx];
		if (ClueLevels.IsValidIndex(RIdx)) ClueLevels[RIdx] = PrismData::MaxClue;   // fused: nothing left to hint at
		if (MasteryOf(RIdx) > WasTier)
		{
			static const TCHAR* TierWhat[] = { TEXT(""), TEXT("10% off its cost"), TEXT("it arrives at Lv 2"), TEXT("a lustre finish") };
			Pop(CellCenter(Row, Col, 185.f), FString::Printf(TEXT("Mastery %d"), MasteryOf(RIdx)), FLinearColor(0.85f, 0.95f, 1.f), 1.3f);
			Say(FString::Printf(TEXT("Recipe mastery %d: %s (%s)"), MasteryOf(RIdx), *PrismData::Unit(Result).Name, TierWhat[MasteryOf(RIdx)]),
				3.f, FLinearColor(0.85f, 0.95f, 1.f), 1);
		}
		if (IsDiscovered(RIdx)) SaveDiscovered();   // a first fusion saves through Discover below
	}
	if (Discover(RIdx))
	{
		// first time this recipe is fused: it lights up in the Fusion Codex
		NewlyDiscovered = RIdx;
		DiscoverFlash = 3.0f;
		const int32 Known = WaysKnown(Result);
		if (!bAutomated) { OpenFusionReveal(Result, Replaced, Row, Col); Reveal.bNewWay = Known > 1; }   // the "what you got" card
		if (Known == 1)
		{
			Pop(CellCenter(Row, Col, 150.f), TEXT("NEW!"), FLinearColor(1.f, 0.92f, 0.5f), 1.4f);
			Say(FString::Printf(TEXT("New fusion discovered: %s!  (Codex %d/%d)"),
				*PrismData::Unit(Result).Name, DiscoveredCount(), PrismData::CodexCount()),
				3.f, FLinearColor(1.f, 0.92f, 0.5f), 2);
		}
		else
		{
			// a second route to a result already known
			Pop(CellCenter(Row, Col, 150.f), TEXT("NEW WAY!"), FLinearColor(1.f, 0.92f, 0.5f), 1.4f);
			Say(FString::Printf(TEXT("NEW WAY! %s (%d/%d ways)"), *PrismData::Unit(Result).Name, Known, PrismData::WaysTotal(Result)),
				3.f, FLinearColor(1.f, 0.92f, 0.5f), 2);
		}
	}
	else
	{
		Say(FString::Printf(TEXT("Fused: %s!"), *PrismData::Unit(Result).Name), 2.f, FLinearColor(0.6f, 1.f, 0.7f));
	}
}

void APrismDirector::OpenFusionReveal(EUnit Result, EUnit Prev, int32 Row, int32 Col)
{
	Reveal.Result = Result;
	Reveal.Prev = Prev;
	Reveal.Row = Row;
	Reveal.Col = Col;
	Reveal.bNewWay = false;
	Reveal.Left = RevealTime;
}

void APrismDirector::FusionRevealDeltas(float& OutDps, float& OutRate, float& OutHP) const
{
	// the card's three numbers: damage per second, shots per second and health, new minus old
	OutDps = OutRate = OutHP = 0.f;
	if (Reveal.Result == EUnit::None) return;
	const FUnitDef& NewU = PrismData::Unit(Reveal.Result);
	const float NewRate = NewU.FireInterval > 0.f ? 1.f / NewU.FireInterval : 0.f;
	float OldDps = 0.f, OldRate = 0.f, OldHP = 0.f;
	if (Reveal.Prev != EUnit::None)
	{
		const FUnitDef& OldU = PrismData::Unit(Reveal.Prev);
		OldDps = PrismData::PaperDps(Reveal.Prev);
		OldRate = OldU.FireInterval > 0.f ? 1.f / OldU.FireInterval : 0.f;
		OldHP = OldU.HP;
	}
	OutDps = PrismData::PaperDps(Reveal.Result) - OldDps;
	OutRate = NewRate - OldRate;
	OutHP = NewU.HP - OldHP;
}

FBox2D APrismDirector::FusionRevealRect() const
{
	// beside the fused cell: to its right, or to its left near the right edge; kept on screen.  Empty while closed or
	// under an overlay (pause, help, options, Codex): the card is neither drawn nor clickable there
	if (Reveal.Left <= 0.f || Reveal.Row < 0 || bPaused || bHelp || bGraphics || bBook) return FBox2D(ForceInit);
	FVector2D At;
	if (!ProjectToScreen(CellCenter(Reveal.Row, Reveal.Col, 60.f), At)) return FBox2D(ForceInit);
	const FUnitDef& RU = PrismData::Unit(Reveal.Result);
	const bool bSig = PrismData::Tier(Reveal.Result) >= 3 && !RU.SigText.IsEmpty();   // an ultimate's card also states its signature rule
	const float s = UiScale(), W = 236 * s, H = (bSig ? 222 : 150) * s;
	float X = At.X + 46 * s;
	if (X + W > ViewSize.X - 12 * s) X = At.X - 46 * s - W;
	X = FMath::Clamp(X, 12 * s, FMath::Max(12 * s, float(ViewSize.X) - W - 12 * s));
	const float Y = FMath::Clamp(At.Y - H * 0.5f, 12 * s, FMath::Max(12 * s, float(ViewSize.Y) - H - 12 * s));
	return FBox2D(FVector2D(X, Y), FVector2D(X + W, Y + H));
}

void APrismDirector::PlaceUnit(int32 Row, int32 Col, EUnit Type)
{
	RemoveUnit(Row, Col);
	const FUnitDef& D = PrismData::Unit(Type);
	FDefender& Df = Grid[Row][Col];
	Df.Type = Type;
	Df.HP = D.HP;
	Df.GlowTimer = D.GlowFirst;
	Df.ArmTimer = D.ArmTimeMax > D.ArmTime ? Rng.FRandRange(D.ArmTime, D.ArmTimeMax) : D.ArmTime;
	Df.bArmed = false;
	Df.FireTimer = 0.3f;
	Df.Piece = BuildUnitPiece(Type, CellCenter(Row, Col, 0.f));
	if (D.bMine && D.ArmTime > 0.f && Df.Piece) Df.Piece->SetBrightness(0.35f);
	if (Df.Piece && PrismData::Tier(Type) == 3)
	{
		// ultimates borrow their parent apex's art, drawn larger and brighter so they read as a tier above
		Df.Piece->SetBaseScale(FVector(1.25f));
		Df.Piece->SetBrightness(1.4f);
	}
	if (Df.Piece) Df.Piece->Kick(0.8f);
	SpawnSparks(CellCenter(Row, Col, 10.f), FLinearColor(0.55f, 0.42f, 0.25f), 8, 160.f, 0.06f);
}

void APrismDirector::RemoveUnit(int32 Row, int32 Col)
{
	FDefender& Df = Grid[Row][Col];
	Dispose(Df.Piece);
	Df = FDefender();
}

void APrismDirector::ApplyHone(int32 Row, int32 Col, const FHoneIn& In, int32 CodexIdx)
{
	// Honed fusion: the result starts at the floor of its inputs' average rank, and is Honed when every input
	// was at the rank cap or one was already Honed (it then gains its family trait, see PrismData::HoneTrait).
	// Recipe mastery tier 2 lifts that floor to Lv 2; tier 3 adds the cosmetic lustre finish.
	FDefender& Df = Grid[Row][Col];
	if (Df.Type == EUnit::None) return;
	Df.Level = FMath::Min(FMath::Max(In.Rank(), MasteryRankFloor(CodexIdx)), int32(PrismConst::MaxDefenderLevel));
	Df.bHoned = In.Honed();
	Df.bPolished = CodexIdx >= 0 && MasteryApplies() && MasteryOf(CodexIdx) >= 3;
	Df.HP = MaxHP(Df);
	if (Df.Piece && Df.Level > 1)
	{
		const bool bUlt = PrismData::Tier(Df.Type) == 3;
		Df.Piece->SetBaseScale(FVector(FMath::Max(bUlt ? 1.25f : 1.f, 1.f + 0.12f * float(Df.Level - 1))));
		Df.Piece->SetBrightness(1.f + 0.28f * float(Df.Level - 1));
	}
	if (Df.Level > 1 || Df.bHoned)
		Pop(CellCenter(Row, Col, 150.f), Df.bHoned ? FString::Printf(TEXT("Honed Lv %d"), Df.Level) : FString::Printf(TEXT("Lv %d"), Df.Level),
			FLinearColor(1.f, 0.85f, 0.45f), 1.1f);
}

// ------------------------------------------------------------------ simulation

void APrismDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	FrameCount++;

	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (Camera && PC->GetViewTarget() != Camera) PC->SetViewTarget(Camera);
	}

	TickAutomation(DeltaSeconds);   // test timers stay on real time

	// alt-tab or minimise: Slate's app-active flag follows WM_ACTIVATEAPP in a packaged build, and a
	// minimised game window counts as away too. Test and screenshot runs never react to the real window.
	PollWindowFocus();

	// MaxFrameTime: a slow frame moves everything on by at most
	// 0.1 s, so on a weak graphics card the game slows down instead of jumping
	const float FrameDt = FMath::Min(DeltaSeconds, MaxFrameTime);
	TickPortraits(FrameDt);
	TickCodexPortraits(FrameDt);

	if (Phase == EPhase::Playing && !bPaused && !bBook && !bHelp)
	{
		// scaled game time, run in slices of at most 0.1 s so fast gears stay stable
		float Left = FrameDt * GameSpeed();
		while (Left > KINDA_SMALL_NUMBER && Phase == EPhase::Playing)
		{
			const float Step = FMath::Min(Left, MaxFrameTime);
			Simulate(Step);
			Left -= Step;
		}
	}
	else if (Phase == EPhase::Title)
	{
		// idle bob on the title board
		for (FEnemy& E : Enemies)
		{
			E.Phase += FrameDt;
			if (E.Piece) E.Piece->SetActorLocation(FVector(E.X * Tile, LaneY(E.Row), FMath::Abs(FMath::Sin(E.Phase * 3.f)) * 5.f));
		}
	}
	TickFx(FrameDt);
	TickJuice(FrameDt);
	TickBanners(FrameDt);
	TickFoeCallouts(FrameDt);
	TickCoach(FrameDt * GameSpeed());
	UpdateHoverHint();
	TickInspector(FrameDt);
}

void APrismDirector::TickBanners(float Dt)
{
	// banners hold while the pause menu, Codex or help covers them
	if (bPaused || bBook || bHelp) return;
	if (BannerLeft > 0.f)
	{
		BannerLeft -= Dt;
		if (BannerLeft <= 0.f && ParkedLeft > 0.f)
		{
			Banner = ParkedBanner; BannerLeft = ParkedLeft; BannerColor = ParkedColor; BannerPri = ParkedPri; ParkedLeft = 0.f;
		}
	}
	if (SurvBannerLeft > 0.f) SurvBannerLeft -= Dt;
}

void APrismDirector::TickInspector(float Dt)
{
	// the field inspector: an empty hand resting on a defender for InspectDelay seconds (Alt: at once) opens its panel
	const bool bFree = Phase == EPhase::Playing && HeldUnit() < 0 && !bShovel && !bGlove && ArmedItem < 0 && !bPaused && !bBook && !bHelp
		&& !(CoachStep >= 0 && CoachStep < 4);   // the First Light guide's panel speaks first; the inspector waits for it
	if (!bFree || HoverRow < 0 || HoverCol < 0 || HoverRow >= Rows || HoverCol >= FieldCols || Grid[HoverRow][HoverCol].Type == EUnit::None)
	{
		InspectRow = InspectCol = -1;
		InspectHold = 0.f;
		return;
	}
	if (HoverRow != InspectRow || HoverCol != InspectCol) { InspectRow = HoverRow; InspectCol = HoverCol; InspectHold = 0.f; }
	else InspectHold += Dt;
}

void APrismDirector::InspectFusions(int32 Row, int32 Col, TArray<TPair<int32, EUnit>>& Out) const
{
	// tray cards that would fuse with this defender, with the result: the same order as a drop (a triad first, then a recipe)
	Out.Reset();
	if (Row < 0 || Row >= Rows || Col < 0 || Col >= FieldCols) return;
	const FDefender& Cell = Grid[Row][Col];
	if (Cell.Type == EUnit::None) return;
	TArray<int32> Tray;
	if (bBelt) { for (const FBeltCard& BC : Belt) Tray.AddUnique(BC.Card); }
	else for (int32 i = 0; i < PrismData::CardUnits().Num(); ++i) if (CardAllowed(i)) Tray.Add(i);
	for (const int32 Ci : Tray)
	{
		if (!PrismData::CardUnits().IsValidIndex(Ci) || LockedCards.Contains(Ci)) continue;
		const EUnit Card = PrismData::CardUnits()[Ci];
		int32 CatRow = -1, CatCol = -1;
		const int32 Tri = TriadAt(Row, Col, Card, CatRow, CatCol);
		if (Tri >= 0 && CatRow >= 0 && CatCol >= 0 && Grid[CatRow][CatCol].Level <= 1) { Out.Add(TPair<int32, EUnit>(Ci, PrismData::Triads()[Tri].Result)); continue; }
		int32 RIdx = -1;
		if (PrismData::ResolveCardDrop(Cell.Type, Cell.Level, Card, false, RIdx) == EDrop::Fuse && PrismData::Recipes().IsValidIndex(RIdx))
			Out.Add(TPair<int32, EUnit>(Ci, PrismData::Recipes()[RIdx].Result));
	}
}

void APrismDirector::UpdateHoverHint()
{
	HoverHint.Reset();
	bHoverHintGood = false;
	HoverResult = EUnit::None;
	HoverCellRow = HoverCellCol = -1;
	// does the held card have any fusion partner on the board?  (drives the shimmer nudge)
	bHoverFuseAvail = false;
	if (Phase == EPhase::Playing && HeldUnit() >= 0 && !bShovel && PrismData::CardUnits().IsValidIndex(HeldUnit()))
	{
		const EUnit Held = PrismData::CardUnits()[HeldUnit()];
		for (int32 r = 0; r < Rows && !bHoverFuseAvail; ++r)
			for (int32 c = 0; c < FieldCols; ++c)
			{
				const FDefender& Gd = Grid[r][c];
				// nudge if the held card either fuses with this defender or ranks it up (its own kind, below the cap)
				if (Gd.Type != EUnit::None &&
					(PrismData::RecipeIndex(Gd.Type, Held) >= 0 || (Gd.Type == Held && Gd.Level < PrismConst::MaxDefenderLevel)))
				{ bHoverFuseAvail = true; break; }
				int32 Cr = -1, Cc = -1;
				if (Gd.Type != EUnit::None && TriadAt(r, c, Held, Cr, Cc) >= 0) { bHoverFuseAvail = true; break; }
			}
	}
	if (Phase != EPhase::Playing || HoverRow < 0) return;
	const FDefender& Cell = Grid[HoverRow][HoverCol];
	if (bShovel)
	{
		if (Cell.Type != EUnit::None) { HoverHint = FString::Printf(TEXT("Trash %s"), *PrismData::Unit(Cell.Type).Name); bHoverHintGood = true; }
		return;
	}
	if (bGlove)
	{
		if (GloveFromRow < 0)
		{
			// not yet carrying: any occupied tile can be lifted
			if (Cell.Type != EUnit::None) { HoverHint = FString::Printf(TEXT("Move %s"), *PrismData::Unit(Cell.Type).Name); bHoverHintGood = true; }
		}
		else
		{
			// carrying: the same resolver as the click decides the hint (green when the drop would go through)
			int32 RIdx = -1, Fee = 0;
			const EGloveDrop Drop = ResolveGloveDrop(HoverRow, HoverCol, RIdx, Fee);
			const FString& HeldName = PrismData::Unit(GloveHeld.Type).Name;
			switch (Drop)
			{
			case EGloveDrop::Move:
				HoverHint = FString::Printf(TEXT("Place %s here"), *HeldName);
				if (Fee > 0) HoverHint += FString::Printf(TEXT(" (+%d raft)"), Fee);
				bHoverHintGood = true;
				break;
			case EGloveDrop::Ultimate:
			case EGloveDrop::NeedGlow:
				if (RIdx >= 0)
				{
					const EUnit Result = PrismData::Recipes()[RIdx].Result;
					HoverHint = FString::Printf(TEXT("Fuse into %s (-%d glow)"), *PrismData::Unit(Result).Name, Fee);
					{ FHoneIn In; In.Add(Cell); In.Add(GloveHeld); HoverHint += HoneNote(In, MasteryRankFloor(RIdx)); }
					HoverHint += DroppedModsNote(Cell.Mods | GloveHeld.Mods);
					bHoverHintGood = (Drop == EGloveDrop::Ultimate);
					HoverResult = Result;
					HoverCellRow = HoverRow;
					HoverCellCol = HoverCol;
				}
				else HoverHint = FString::Printf(TEXT("Need %d glow for a raft"), Fee);
				break;
			case EGloveDrop::Blocked:
				HoverHint = TEXT("Only lobbers on bare slate");
				break;
			case EGloveDrop::NoUltimate:
				HoverHint = FString::Printf(TEXT("No ultimate for %s + %s"), *PrismData::Unit(Cell.Type).Name, *HeldName);
				break;
			default:
				HoverHint = TEXT("Tile taken");
				break;
			}
		}
		return;
	}
	if (ArmedItem >= 0)
	{
		// the same check as the click: green when the item would go on, else the refusal reason
		if (Cell.Type == EUnit::None) return;
		const FString Why = ItemRefusal(ArmedItem, Cell);
		HoverHint = Why.IsEmpty() ? FString::Printf(TEXT("Give %s the %s"), *PrismData::Unit(Cell.Type).Name, PrismData::ItemShort(ArmedItem)) : Why;
		bHoverHintGood = Why.IsEmpty();
		return;
	}
	if (HeldUnit() < 0 || Cell.Type == EUnit::None) return;
	const EUnit Card = PrismData::CardUnits()[HeldUnit()];
	// same order as the click: a triad first, then ResolveCardDrop (fusion first, unless Shift forces a rank-up)
	int32 CatRow = -1, CatCol = -1;
	const int32 Tri = TriadAt(HoverRow, HoverCol, Card, CatRow, CatCol);
	if (Tri >= 0)
	{
		const FDefender& Cat = Grid[CatRow][CatCol];
		const EUnit Result = PrismData::Triads()[Tri].Result;
		if (Cat.Level > 1) { HoverHint = TEXT("catalyst must be unranked"); return; }
		const TCHAR* Where = CatRow < HoverRow ? TEXT("above") : (CatRow > HoverRow ? TEXT("below") : TEXT("beside"));
		HoverHint = FString::Printf(TEXT("Fuse into %s (with %s %s)"), *PrismData::Unit(Result).Name, *PrismData::Unit(Cat.Type).Name, Where);
		// the same fee, glow and level-goal checks as DropUnit, so a green hint never ends in a refusal
		const int32 TIdx = PrismData::Recipes().Num() + Tri;
		const int32 Fee = PrismData::Tier(Result) == 3 ? MasteryPrice(TIdx, PrismData::Unit(Result).Cost) : 0;
		const FLevelDef* G = GoalLevel();
		if (G && PrismData::GoalBarsUnit(*G, Result)) { HoverHint = FString::Printf(TEXT("Lean stores: no glow producers here (%s)"), *PrismData::Unit(Result).Name); return; }
		if (Fee > 0 && Glow < Fee + (SelectedBelt >= 0 ? 0 : MasteryPrice(TIdx, PrismData::Unit(Card).Cost))) { HoverHint = FString::Printf(TEXT("Need %d glow for the fusion fee"), Fee); return; }
		if (Fee > 0) HoverHint += FString::Printf(TEXT(", fee %d"), Fee);
		{ FHoneIn In; In.Add(Cell); In.Add(Cat); In.AddCard(); HoverHint += HoneNote(In, MasteryRankFloor(TIdx)); }
		bHoverHintGood = true;
		HoverResult = Result;
		HoverCellRow = HoverRow;
		HoverCellCol = HoverCol;
		return;
	}
	int32 RIdx = -1;
	const EDrop Drop = PrismData::ResolveCardDrop(Cell.Type, Cell.Level, Card, bForceRankHeld, RIdx);
	if (Drop == EDrop::Fuse)
	{
		const EUnit Result = PrismData::Recipes()[RIdx].Result;
		HoverHint = FString::Printf(TEXT("Fuse into %s"), *PrismData::Unit(Result).Name);
		if (Cell.Type == Card) HoverHint += TEXT(" (Shift+drop: rank up)");
		{ FHoneIn In; In.Add(Cell); In.AddCard(); HoverHint += HoneNote(In, MasteryRankFloor(RIdx)); }   // the result starts at the inputs' average rank
		HoverHint += DroppedModsNote(Cell.Mods);                                                   // ...and with no items
		bHoverHintGood = true;
		HoverResult = Result;          // the HUD draws a ghost of this result on the hovered cell
		HoverCellRow = HoverRow;
		HoverCellCol = HoverCol;
	}
	else if (Drop == EDrop::RankUp)
	{
		HoverHint = FString::Printf(TEXT("Rank up to Lv %d"), Cell.Level + 1);
		bHoverHintGood = true;
	}
	else if (Drop == EDrop::MaxRank) HoverHint = FString::Printf(TEXT("%s is at max rank"), *PrismData::Unit(Cell.Type).Name);
	else HoverHint = TEXT("No fusion");
}

bool APrismDirector::FieldClear() const
{
	if (Pending.Num() > 0) return false;
	for (const FEnemy& E : Enemies) if (!E.bDead) return false;
	return true;
}

void APrismDirector::Simulate(float Dt)
{
	RunTime += Dt;
	if (CampaignLevel >= 0 && Phase == EPhase::Playing)
	{
		// the Lean keep and Hold back crests read the field's high-water marks
		int32 NDef = 0;
		for (int32 r = 0; r < Rows; ++r)
			for (int32 c = 0; c < FieldCols; ++c)
				if (Grid[r][c].Type != EUnit::None) { ++NDef; MaxDefCol = FMath::Max(MaxDefCol, c); }
		PeakDefenders = FMath::Max(PeakDefenders, NDef);
	}
	for (float& C : CardCooldown) C = FMath::Max(0.f, C - Dt);
	if (bRespite) { TickRespite(Dt); return; }   // the Vigil's Respite: the field (motes, bolts, foes) is frozen
	if (bBelt) TickBelt(Dt);
	ComboTimer -= Dt;
	if (ComboTimer <= 0.f) ComboCount = 0;
	LastBiteSfx -= Dt;
	if (DiscoverFlash > 0.f) { DiscoverFlash -= Dt; if (DiscoverFlash <= 0.f) { DiscoverFlash = 0.f; NewlyDiscovered = -1; } }

	TickSky(Dt);

	TickWaves(Dt);
	TickDefenders(Dt);
	TickBolts(Dt);
	TickEnemies(Dt);
	TickSweeps(Dt);
	TickRules(Dt);
	TickVents(Dt);
	TickMotes(Dt);
	ApplyBloatBlasts();   // Phase 4: Murkbloat bursts queued this frame

	Enemies.RemoveAll([](const FEnemy& E) { return E.bDead; });
	Bolts.RemoveAll([](const FBolt& B) { return B.bDead; });
	Sweeps.RemoveAll([](const FSweep& S) { return S.bDead; });
	Motes.RemoveAll([](const FMote& M) { return M.bDead; });

	if (Phase == EPhase::Playing && Mode == EMode::Standard && Wave >= TotalWaves && FieldClear())
	{
		// content breadth: a Fusion quota level is only won with the quota woven
		const FLevelDef* G = GoalLevel();
		if (G && G->Goal == ELevelGoal::Fusions && Fusions < G->GoalValue)
			FailGoal(FString::Printf(TEXT("Only %d of %d fusions woven"), Fusions, G->GoalValue), -1, EEnemy::Count);
		else
		{
			Phase = EPhase::Won;
			Say(TEXT("The Keep holds! Victory"), 9999.f, FLinearColor(0.6f, 1.f, 0.7f), 2);
		}
	}
	// Puzzle: the whole scripted run is enqueued at start, so FieldClear() stays
	// false until every scripted enemy has spawned and been cleared.
	if (Phase == EPhase::Playing && Mode == EMode::Puzzle && FieldClear())
	{
		Phase = EPhase::Won;
		Say(TEXT("Puzzle solved! The board is clear"), 9999.f, FLinearColor(0.6f, 1.f, 0.7f), 2);
	}
	if (Phase == EPhase::Playing && Mode == EMode::Trial) TickTrial(Dt);
}

void APrismDirector::TickWaves(float Dt)
{
	for (int32 i = Pending.Num() - 1; i >= 0; --i)
	{
		Pending[i].Delay -= Dt;
		if (Pending[i].Delay <= 0.f)
		{
			FPendingSpawn S = Pending[i];
			Pending.RemoveAt(i);
			// a water-only foe was given its lane when the wave was built; a boss Flood may have dried up since,
			// so re-check now: move it onto a lane that is still water, or send a Murkling if none is left
			if (PrismData::Enemy(S.Type).bWaterOnly)
			{
				TArray<int32> WaterRows; WaterLanes(WaterRows);
				const int32 WetRow = WaterLaneFor(S.Row, WaterRows);
				if (WetRow >= 0) S.Row = WetRow; else S.Type = EEnemy::Murkling;
			}
			SpawnEnemy(S.Type, S.Row,SpawnEdgeX() + (bDailyRun ? DailyRng : Mode == EMode::Survival ? SurvRng : Rng).FRandRange(0.f, 0.3f));
		}
	}
	if (Mode == EMode::Trial) { if (!bAutomated || bModeTest) TickTrialWaves(Dt); return; }   // trials run their own driver on TrialRng
	if (Mode == EMode::Survival) { if (!bAutomated || bModeTest) TickSurvival(Dt); return; }   // the Vigil runs its own driver on SurvRng
	if (bAutomated) return;   // the self-test spawns its own enemy
	if (Mode == EMode::Puzzle) return;   // puzzles use only the scripted Pending queue, no procedural waves

	if (Mode == EMode::BossRush)
	{
		if (BossBreak >= 0.f)
		{
			BossBreak -= Dt;
			if (BossBreak < 0.f) { BossRound++; SpawnBossRound(BossRound); }
		}
		else if (FieldClear())
		{
			if (BossRound >= BossRushRounds)
			{
				Phase = EPhase::Won;
				Say(TEXT("Every giant has fallen! Victory"), 9999.f, FLinearColor(0.6f, 1.f, 0.7f), 2);
			}
			else
			{
				BossBreak = BossRushBreak;
				Say(TEXT("Round cleared - the next giant stirs"), 3.f, FLinearColor(1.f, 0.85f, 0.5f));
			}
		}
		return;
	}

	if (Mode == EMode::Standard && Wave >= TotalWaves) return;
	if (Mode == EMode::Standard && CoachHoldsWaves()) return;   // the First Light guide holds the first wave until its step is done
	WaveTimer -= Dt;
	SinceWave += Dt;
	// wave rush: once the wave's remaining
	// health drops to its threshold and the wave has been out for WaveRushHold seconds, the countdown is cut
	// to at most WaveRushCountdown. The threshold is 0 before a flag wave, so that wave needs a full clear first.
	if (Wave > 0 && SinceWave >= WaveRushHold && RemainingWaveHealth() <= WaveThreshold)
	{
		WaveTimer = FMath::Min(WaveTimer, WaveRushCountdown);
		// the same moment marks the wave as worn down, so Space may call the next one (Board+0x2b4 = wave)
		CallableWave = Wave;
		// past half the level the next wave is called at once (wave / max > AutoNextWaveShare)
		if (Mode == EMode::Standard && float(Wave) / float(TotalWaves) > AutoNextWaveShare && CanCallNextWave())
		{
			CallableWave = -1;
			WaveTimer = 0.f;
		}
	}
	const int32 Next = Wave + 1;
	const bool bFlag = (Next % 10) == 0;
	if (bFlag && !bFlagWarned && WaveTimer <= FlagWarning)
	{
		bFlagWarned = true;
		Sfx(ESfx::Warn);
		Say(TEXT("A big wave is coming!"), 3.f, FLinearColor(1.f, 0.45f, 0.45f));
	}
	if (WaveTimer <= 0.f)
	{
		Wave = Next;
		SpawnWave(Wave);
		// the guide's first wave walks the lane it marked for the Shard Spitter
		if (CoachStep >= 0 && Wave == 1 && CoachRow >= 0)
			for (FPendingSpawn& P : Pending)
				if (!PrismData::Enemy(P.Type).bWaterOnly) P.Row = CoachRow;
		WaveTimer = WaveInterval;
		SinceWave = 0.f;
		CallableWave = -1;
		bFlagWarned = false;
	}
}

float APrismDirector::WaveBudget(int32 W) const
{
	float Budget = WaveBudgetUnit * ((Mode == EMode::Endless) ? 1.f + W : 1.f + FMath::FloorToFloat(0.8f * W));
	if (Mode == EMode::Endless && W > 20) Budget *= FMath::Pow(EndlessGrowth, float(W - 20));
	Budget *= ActiveDiff().BudgetMult;   // difficulty scales how much a wave spends (puzzles read Normal)
	Budget *= float(FieldCols) / float(PrismConst::Cols);   // a wider Frontier field scales the wave up to fill the extra columns (1.0 on Classic)
	if ((W % 10) == 0) Budget = FMath::CeilToFloat(Budget * FlagMultiplier);
	return Budget;
}

void APrismDirector::WavePool(int32 W, TArray<EEnemy>& Pool) const
{
	// pick weights and costs come from the foe table (PrismData::Enemy)
	Pool = TArray<EEnemy>(GStdPool, UE_ARRAY_COUNT(GStdPool));   // movement archetypes join the roll once their FirstWave is reached
	// a campaign level that names new foes adds them to its roll (appended, so the standard order is untouched)
	if (PrismData::Levels().IsValidIndex(CampaignLevel))
		for (EEnemy F : PrismData::Levels()[CampaignLevel].NewFoes) Pool.AddUnique(F);
	// Phase 4: Endless past wave 20 also rolls the regular new foes (appended, so waves 1-20 are untouched)
	if (Mode == EMode::Endless && W > 20) for (EEnemy F : GEndlessNewFoes) Pool.AddUnique(F);
	// Batch E: past wave 30 the two new worlds' foes join too (appended, so waves 1-30 are untouched)
	if (Mode == EMode::Endless && W > 30) for (EEnemy F : GEndlessWorldFoes) Pool.AddUnique(F);
	// the Daily's guest foe joins the roll from wave 3 (appended, so the other days' rolls are untouched)
	if (bDailyRun && DailyFoe != EEnemy::Count && W >= 3) Pool.AddUnique(DailyFoe);
	TArray<int32> WaterRows; WaterLanes(WaterRows);   // a water-only foe never rolls on a board with no water lane
	if (WaterRows.Num() == 0) Pool.RemoveAll([](EEnemy P) { return PrismData::Enemy(P).bWaterOnly; });
	// a hazard foe rolls only on its own board; a campaign level only lists it on that board, so campaign rolls are untouched
	{ const EBoard Bd = CurBoard; Pool.RemoveAll([Bd](EEnemy P) { return !HazardFoeFits(P, Bd); }); }
}

EEnemy APrismDirector::WaveExtra(int32 W) const
{
	// Phase 4: one placed extra foe - a level's FinalWaveExtra on its last wave (the wave before the boss
	// when a boss closes the level), or a Gloomwright every 10th Endless wave from 30
	EEnemy Extra = EEnemy::Count;
	if (PrismData::Levels().IsValidIndex(CampaignLevel))
	{
		const FLevelDef& LD = PrismData::Levels()[CampaignLevel];
		if (LD.FinalWaveExtra != EEnemy::Count && W == (LD.BossId >= 0 ? TotalWaves - 1 : TotalWaves)) Extra = LD.FinalWaveExtra;
	}
	if (Mode == EMode::Endless && W >= 30 && W % 10 == 0) Extra = EEnemy::Gloomwright;
	return Extra;
}

bool APrismDirector::WaveColossus(int32 W) const
{
	return (Mode == EMode::Standard && CampaignLevel < 0 && W == TotalWaves) || (Mode == EMode::Endless && W % 15 == 0);
}

void APrismDirector::PeekNextWave(TArray<FWavePeek>& Out, int32 Max) const
{
	// a preview read from the same rules SpawnWave uses, with no draw on any stream: the sure foes first
	// (Flagbearer, the placed extra, the Colossus), then the foes the roll may pick, unmet ones and late joiners first
	Out.Reset();
	if (Mode != EMode::Standard && Mode != EMode::Endless) return;   // giant rounds, puzzles, trials and the Vigil run their own drivers
	const int32 W = Wave + 1;
	if (Mode == EMode::Standard && W > TotalWaves) return;
	auto Add = [this, &Out, Max](EEnemy T, int32 Row, bool bSure)
	{
		if (Out.Num() >= Max) return;
		for (const FWavePeek& P : Out) if (P.Type == T) return;
		FWavePeek P; P.Type = T; P.Row = Row; P.bSure = bSure; P.bNew = MurkIsNew((int32)T);
		Out.Add(P);
	};
	float Budget = WaveBudget(W);
	if ((W % 10) == 0) { Add(EEnemy::Flagbearer, -1, true); Budget -= PrismData::Enemy(EEnemy::Flagbearer).Points; }
	const EEnemy Extra = WaveExtra(W);
	if (Extra != EEnemy::Count) Add(Extra, FMath::Min(2, Rows - 1), true);
	if (WaveColossus(W)) Add(EEnemy::Colossus, -1, true);
	TArray<EEnemy> Pool; WavePool(W, Pool);
	TArray<EEnemy> Can;
	for (EEnemy P : Pool)
	{
		const FEnemyDef& ED = PrismData::Enemy(P);
		if (ED.FirstWave <= W && ED.Points <= Budget && ED.Weight > 0) Can.Add(P);
	}
	Can.StableSort([this](EEnemy A, EEnemy B)
	{
		const bool bA = MurkIsNew((int32)A), bB = MurkIsNew((int32)B);
		if (bA != bB) return bA;
		return PrismData::Enemy(A).FirstWave > PrismData::Enemy(B).FirstWave;
	});
	for (EEnemy P : Can) Add(P, -1, false);
}

void APrismDirector::NoteFoeSighted(EEnemy Type)
{
	// first sight this run of a foe the save has never met: queue a side card (one at a time, never stacked)
	const int32 E = (int32)Type;
	if (E < 0 || E >= 64) return;
	if (MurkIsNew(E))
	{
		FoeCallouts.Add(Type);
		if (FoeCallouts.Num() == 1) { FoeCalloutLeft = FoeCalloutTime; FoeCalloutAge = 0.f; }
	}
	RunMurkSeen |= 1ull << E;
}

void APrismDirector::TickFoeCallouts(float Dt)
{
	if (FoeCallouts.Num() == 0) return;
	if (bPaused || bBook || bHelp) return;   // a card waits while play is held, like the banners
	if (CoachHoldsCallouts()) return;        // ... and while the First Light guide has the floor
	FoeCalloutAge += Dt;
	FoeCalloutLeft -= Dt;
	if (FoeCalloutLeft <= 0.f)
	{
		FoeCallouts.RemoveAt(0);
		FoeCalloutLeft = FoeCallouts.Num() > 0 ? FoeCalloutTime : 0.f;
		FoeCalloutAge = 0.f;
	}
}

// ---- the First Light guide: a step-gated coach on the opening level for a fresh profile (or a replay from
// the help guide). Each step waits for the player to do the thing it asks; the first wave waits with it.
bool APrismDirector::CoachWanted(int32 Level) const
{
	if (Level != 0 || LevelIsBelt(Level)) return false;
	return bCoachReplay || (FreshProfile() && !bTestRun);   // test and screenshot runs only get it when a step asks
}

void APrismDirector::StartCoach()
{
	CoachStep = 0; CoachAge = 0.f; bCoachPylon = false;
	CoachRow = Rows / 2;                 // the middle lane: the one the first wave is sent down
	CoachMotes0 = MotesCollected;
}

void APrismDirector::CoachAdvance()
{
	static const TCHAR* Done[CoachSteps] = { TEXT("Glowbud set"), TEXT("Mote caught"), TEXT("Lane covered"), TEXT("Twin Spitter fused"), TEXT("") };
	if (CoachStep >= 0 && CoachStep < CoachSteps && Done[CoachStep][0]) Say(Done[CoachStep], 2.f, FLinearColor(1.f, 0.85f, 0.45f), 0);
	CoachStep++; CoachAge = 0.f;
	if (CoachStep == 1) CoachMotes0 = MotesCollected;
	if (CoachStep >= CoachSteps) FinishCoach(false);
}

void APrismDirector::TickCoach(float Dt)
{
	if (CoachStep < 0) return;
	if (Phase == EPhase::Won) { FinishCoach(false); return; }
	if (Phase != EPhase::Playing || bPaused || bBook || bHelp) return;
	CoachAge += Dt;
	auto Has = [this](EUnit U, int32 OnRow)
	{
		for (int32 r = 0; r < Rows; ++r)
			for (int32 c = 0; c < FieldCols; ++c)
				if (Grid[r][c].Type == U && (OnRow < 0 || r == OnRow)) return r;
		return -1;
	};
	auto FoePastMid = [this]()
	{
		for (const FEnemy& E : Enemies) if (!E.bDead && E.X < FieldCols * 0.5f) return true;
		return false;
	};
	// a step left alone until the waves went anyway still ends on the ward pylon talk, never stuck
	if (CoachStep < 4 && CoachAge >= CoachHoldMax && FoePastMid()) { CoachStep = 4; CoachAge = 0.f; }
	for (int32 Guard = 0; Guard < CoachSteps && CoachStep >= 0 && CoachStep < 4; ++Guard)
	{
		bool bMet = false;
		if (CoachStep == 0) bMet = Has(EUnit::Glowbud, -1) >= 0;
		else if (CoachStep == 1) bMet = MotesCollected > CoachMotes0;
		else if (CoachStep == 2)
		{
			// a Shard Spitter in the marked lane; one in another lane moves the mark there (the first wave follows it)
			int32 At = Has(EUnit::Spitter, CoachRow);
			if (At < 0) At = Has(EUnit::TwinSpitter, CoachRow);
			if (At < 0) At = Has(EUnit::Spitter, -1);
			if (At >= 0) { CoachRow = At; bMet = true; }
		}
		else bMet = Has(EUnit::TwinSpitter, -1) >= 0;
		if (!bMet) break;
		CoachAdvance();
	}
	if (CoachStep != 4) return;
	if (!bCoachPylon)
	{
		if (FoePastMid()) { bCoachPylon = true; CoachAge = 0.f; }
		return;
	}
	if (CoachAge > CoachPylonTime || (CoachRow >= 0 && CoachRow < Rows && !Pylon[CoachRow])) FinishCoach(false);
}

void APrismDirector::SkipCoach()
{
	if (CoachStep < 0) return;
	Sfx(ESfx::Click, 0.6f, 0.9f);
	FinishCoach(true);
}

void APrismDirector::FinishCoach(bool bSkipped)
{
	CoachStep = -1; CoachAge = 0.f; bCoachPylon = false; bCoachReplay = false;
	bTutorialDone = true;
	SaveMeta();   // gated: test, screenshot and dev-flag runs never write it
	if (bSkipped) Say(TEXT("Guide skipped - replay it from How to play on the title"), 3.f, FLinearColor(0.75f, 0.85f, 1.f), 1);
	else Toast(TEXT("Guide complete - hold First Light to the last wave"), FLinearColor(1.f, 0.85f, 0.45f));
}

FString APrismDirector::CoachText(int32 Step) const
{
	switch (Step)
	{
	case 0: return TEXT("Pick the Glowbud card (key 1) and set it on any tile. Glowbuds make the glow that pays for every defender.");
	case 1: return TEXT("Glow motes drift down over the field. Click one to catch it, or let auto glow fly it to your counter.");
	case 2: return TEXT("The first foe will walk the marked lane. Put a Shard Spitter (key 2) in that lane to shoot it down.");
	case 3: return TEXT("Drop a second Shard Spitter onto the first to fuse a Twin Spitter. Tab opens the Codex with every recipe.");
	case 4: return TEXT("A foe is past mid-field. If one reaches the Keep, that lane's ward pylon fires and clears the lane - but only once per lane.");
	default: return FString();
	}
}

FBox2D APrismDirector::CoachPanelRect() const
{
	// bottom centre, just above the key strip, clear of the tray, the side cards and the banner
	// it grows with the accessibility text size so two wrapped lines of the larger type still fit
	const float s = UiScale(), W = 600 * s, H = (48.f + 44.f * TextScale()) * s;
	const float X = ViewSize.X * 0.5f - W * 0.5f, Y = ViewSize.Y - 44 * s - 14 * s - H;
	return FBox2D(FVector2D(X, Y), FVector2D(X + W, Y + H));
}

FBox2D APrismDirector::CoachSkipRect() const
{
	const float s = UiScale();
	const FBox2D P = CoachPanelRect();
	const FVector2D Min(P.Max.X - 124 * s, P.Min.Y + 10 * s);
	return FBox2D(Min, Min + FVector2D(112 * s, 24 * s));
}

void APrismDirector::ReplayTutorial()
{
	if (Phase != EPhase::Title) return;
	bHelp = false;
	bCoachReplay = true;
	AutoLoadout(0);
	Sfx(ESfx::Click);
	StartLevel(0);
	if (Phase != EPhase::Playing) bCoachReplay = false;   // the level would not start: no guide waits for a later run
}

void APrismDirector::TitleEnter()
{
	// a fresh profile's title pulses the Campaign pill; Enter goes straight into the guided First Light
	if (Phase != EPhase::Title || !TitleGuideHint()) return;
	if (bCampaign || bModes || bShop || bScores || bGraphics || bDifficulty || bPuzzle || bGeode || bWardrobe || bHelp) return;
	AutoLoadout(0);
	Sfx(ESfx::Click);
	StartLevel(0);
}

FBox2D APrismDirector::HelpReplayRect() const
{
	// the last help page's bottom bar, between the page dots and the right arrow
	const float s = UiScale();
	const FBox2D P = HelpPanelRect();
	const FVector2D C(P.Min.X + P.GetSize().X * 0.75f, HelpArrowRect(1).GetCenter().Y);
	return FBox2D(C - FVector2D(130 * s, 14 * s), C + FVector2D(130 * s, 14 * s));
}

bool APrismDirector::OpenFoeCallout()
{
	if (!FoeCalloutVisible()) return false;   // a held or hidden card never takes Tab: it falls through to the Codex
	const EEnemy Type = FoeCallouts[0];
	if (!bBook) ToggleBook();
	bBookMurk = true; bBookKeeps = false;
	MurkSel = (int32)Type;
	FoeCallouts.Reset();
	FoeCalloutLeft = 0.f;
	FoeCalloutAge = 0.f;
	return true;
}

void APrismDirector::SpawnWave(int32 W)
{
	FRandomStream& WR = bDailyRun ? DailyRng : Rng;   // a Daily draws from its date-seeded stream, so every launch that day gets the same waves
	const bool bFlag = (W % 10) == 0;
	float Budget = WaveBudget(W);
	TArray<EEnemy> Pool;
	WavePool(W, Pool);
	TArray<int32> WaterRows; WaterLanes(WaterRows);
	int32 N = 0;
	WaveHealth = 0.f;
	if (bFlag)
	{
		// a flag wave is led by its Flagbearer
		const FEnemyDef& FD = PrismData::Enemy(EEnemy::Flagbearer);
		FPendingSpawn S; S.Type = EEnemy::Flagbearer; S.Row = WR.RandRange(0, Rows - 1); S.Delay = 0.f;
		Pending.Add(S);
		Budget -= FD.Points;
		WaveHealth += FD.HP * ActiveDiff().HPMult;   // spawned enemies carry the difficulty's HP; the total matches them
		++N;
	}
	while (N < 200)
	{
		int32 Total = 0;
		for (EEnemy P : Pool)
		{
			const FEnemyDef& D = PrismData::Enemy(P);
			if (D.FirstWave <= W && D.Points <= Budget) Total += D.Weight;
		}
		if (Total == 0) break;
		int32 Roll = WR.RandRange(0, Total - 1);
		EEnemy Chosen = EEnemy::Murkling;
		for (EEnemy P : Pool)
		{
			const FEnemyDef& D = PrismData::Enemy(P);
			if (D.FirstWave > W || D.Points > Budget) continue;
			if (Roll < D.Weight) { Chosen = P; break; }
			Roll -= D.Weight;
		}
		const FEnemyDef& CD = PrismData::Enemy(Chosen);
		Budget -= CD.Points;
		// wave health: HP + armour + ShieldWaveWeight x shield
		WaveHealth += (CD.HP + CD.Armor + ShieldWaveWeight * CD.Shield) * ActiveDiff().HPMult;
		FPendingSpawn S;
		S.Type = Chosen;
		S.Row = WR.RandRange(0, Rows - 1);
		if (CD.bWaterOnly) S.Row = WaterLaneFor(S.Row, WaterRows);   // moved onto a water lane, no extra draw
		S.Delay = (bFlag ? N * 0.35f : N * 0.7f) + WR.FRandRange(0.f, 1.5f);
		Pending.Add(S);
		++N;
	}
	// Phase 4: one placed extra foe (WaveExtra). Fixed lane: no new draw.
	{
		const EEnemy Extra = WaveExtra(W);
		if (Extra != EEnemy::Count)
		{
			const FEnemyDef& XD = PrismData::Enemy(Extra);
			FPendingSpawn S; S.Type = Extra; S.Row = FMath::Min(2, Rows - 1); S.Delay = 3.f;
			Pending.Add(S);
			WaveHealth += (XD.HP + XD.Armor + ShieldWaveWeight * XD.Shield) * ActiveDiff().HPMult;
		}
	}
	const bool bColossus = WaveColossus(W);
	if (bColossus)
	{
		FPendingSpawn S; S.Type = EEnemy::Colossus; S.Row = WR.RandRange(1, 3); S.Delay = 2.f;
		Pending.Add(S);
		WaveHealth += PrismData::Enemy(EEnemy::Colossus).HP * ActiveDiff().HPMult;
	}
	// an appended campaign level with a boss sends it with its last wave (only those levels draw this row)
	const bool bLevelBoss = PrismData::Levels().IsValidIndex(CampaignLevel) && PrismData::Levels()[CampaignLevel].BossId >= 0 && W == TotalWaves;
	if (bLevelBoss)
	{
		if (FEnemy* B = SpawnBoss(PrismData::Levels()[CampaignLevel].BossId, WR.RandRange(1, 3))) WaveHealth += B->HP;
	}
	// threshold = wave health x Random(WaveThresholdMin, WaveThresholdMax), or 0 before a flag wave
	WaveThreshold = ((W + 1) % 10 == 0) ? 0.f : WaveHealth * WR.FRandRange(WaveThresholdMin, WaveThresholdMax);
	if (bLevelBoss) {}   // SpawnBoss already named the boss in the banner
	else if (Mode == EMode::Standard && W == TotalWaves) Say(TEXT("Final wave - the Colossus rises!"), 3.f, FLinearColor(1.f, 0.4f, 0.6f), 2);
	else if (bColossus) Say(TEXT("The Murk Colossus approaches!"), 3.f, FLinearColor(1.f, 0.4f, 0.6f), 2);
	else if (W == 1) Say(TEXT("The Murk is coming..."), 2.5f, FLinearColor(0.85f, 0.7f, 1.f));
}

float APrismDirector::RemainingWaveHealth() const
{
	float H = 0.f;
	// weighted the same way as the wave total (shield at x 0.2)
	for (const FEnemy& E : Enemies) if (!E.bDead) H += FMath::Max(0.f, E.HP) + E.Armor + ShieldWaveWeight * E.Shield;
	// a pending spawn will arrive difficulty-scaled, so its share is scaled too (x1 on Steadfast)
	const float HPMult = ActiveDiff().HPMult;
	for (const FPendingSpawn& S : Pending) { const FEnemyDef& D = PrismData::Enemy(S.Type); H += (D.HP + D.Armor + ShieldWaveWeight * D.Shield) * HPMult; }
	return H;
}

void APrismDirector::SpawnBossRound(int32 R)
{
	auto Add = [this](EEnemy T, int32 Count, float Gap, float Start, int32 FixedRow)
	{
		for (int32 i = 0; i < Count; ++i)
		{
			FPendingSpawn S; S.Type = T; S.Row = FixedRow >= 0 ? FixedRow : Rng.RandRange(0, Rows - 1); S.Delay = Start + i * Gap;
			Pending.Add(S);
		}
	};
	switch (R)
	{
	case 1: Add(EEnemy::Brute, 1, 0.f, 0.5f, 2); Add(EEnemy::Murkling, 4, 1.2f, 2.f, -1); break;
	case 2: Add(EEnemy::Brute, 1, 0.f, 0.5f, 1); Add(EEnemy::Brute, 1, 0.f, 2.5f, 3); Add(EEnemy::Shellback, 4, 1.5f, 3.f, -1); break;
	case 3: Add(EEnemy::Colossus, 1, 0.f, 0.5f, 2); break;
	default: Add(EEnemy::Colossus, 1, 0.f, 0.5f, 2); Add(EEnemy::Brute, 1, 0.f, 4.f, 0); Add(EEnemy::Brute, 1, 0.f, 6.f, 4); Add(EEnemy::Skitter, 6, 1.f, 8.f, -1); break;
	}
	// world bosses: rounds 1-3 each bring one (Hollowsun, Lanternwyrm, Greyshroud = Bosses() 4..6) with its own rules.
	// Batch E: round 1 may bring Scoriarch (7) instead of Hollowsun and round 2 Spanbreaker (8) instead of Lanternwyrm,
	// a coin from the main Rng drawn after this round's spawns are queued
	if (R >= 1 && R <= 3)
	{
		int32 Bi = 3 + R;
		if (R <= 2 && Rng.RandRange(0, 1) == 1) Bi = 6 + R;
		SpawnBoss(Bi, R == 2 ? 4 : 1);
	}
	Say(FString::Printf(TEXT("Boss round %d"), R), 2.5f, FLinearColor(1.f, 0.55f, 0.4f), 2);
}

FEnemy& APrismDirector::SpawnEnemy(EEnemy Type, int32 Row, float X)
{
	const FEnemyDef& D = PrismData::Enemy(Type);
	const FDifficultyDef& Diff = ActiveDiff();
	FEnemy E;
	E.Type = Type;
	E.Row = D.bWide ? FMath::Clamp(Row, 1, Rows - 2) : Row;
	E.X = X;
	E.StartX = X;
	E.RelicX = X;   // a body dropped or sent onto the Reliquary column is checked from where it appears
	// difficulty scales durability (HP + both armour layers)
	E.HP = D.HP * Diff.HPMult;
	E.MaxHP = E.HP;
	E.Armor = D.Armor * Diff.HPMult;
	E.Shield = D.Shield * Diff.HPMult;
	E.MaxArmor = E.Armor;   // the HUD's armour and shield bars measure against these spawn-time values
	E.MaxShield = E.Shield;
	// a burrower starts below the board and surfaces near the keep
	E.bUnder = D.bBurrows;
	E.SmashTimer = D.SmashInterval * 0.5f;
	E.SummonTimer = D.SummonInterval;
	E.SurgeTimer = D.SurgeInterval;   // start calm - the first self-frenzy is one full interval away
	E.LobTimer = D.LobInterval * 0.5f;   // a Slingwretch's first clot comes half an interval after it stops
	E.FoeId = NextFoeId++;   // Phase 4: stable id (a Broodmire counts its brood by it)
	E.Phase = Rng.FRand() * 2.f;
	E.Piece = BuildEnemyPiece(Type, FVector(X * Tile, LaneY(E.Row), 0.f), E.ShellPart, E.ShieldPart);
	Enemies.Add(E);
	if (Phase == EPhase::Playing)   // the title demo's foes are not sightings
	{
		NoteFoeSighted(Type);   // before NoteMurkSeen: the callout asks whether the save had met it
		NoteMurkSeen(Type);
	}
	return Enemies.Last();
}

bool APrismDirector::EnemyCoversRow(const FEnemy& E, int32 Row) const
{
	return PrismData::Enemy(E.Type).bWide ? FMath::Abs(Row - E.Row) <= 1 : Row == E.Row;
}

void APrismDirector::DamageEnemy(FEnemy& E, float Damage, float Slow, bool bPierce)
{
	if (E.bDead) return;
	// Phase 4: a sinking Ebbrise only answers splash, spray, lob or blast - which ends it for good
	if (E.bSinking) { if (bPierce) { E.bReviveCancelled = true; KillEnemy(E); } return; }
	if (bPierce) E.bRevealed = true;   // a Veilshade touched by splash, spray, lob or blast loses its veil
	const float Before = FMath::Max(E.HP, 0.f) + E.Armor + FMath::Max(E.Shield, 0.f);   // for the hitter's run counter
	const FVector At(E.X * Tile, LaneY(E.Row), 70.f * PrismData::Enemy(E.Type).Scale);
	// Hoarveil Brittle Lane: in a lane a Hoarveil holds, a frozen (FreezeLeft) or chilled (SlowLeft) foe hit for at least
	// BrittleMinHit cracks for bonus damage. The crack spends the freeze (or, if only chilled, the chill), so it fires
	// once per freeze or chill; this hit's own chill is laid again below.
	if (Damage >= PrismConst::BrittleMinHit && (E.FreezeLeft > 0.f || E.SlowLeft > 0.f) && LaneBrittle(E.Row))
	{
		const bool bFrozen = E.FreezeLeft > 0.f;
		Damage += bFrozen ? PrismConst::BrittleFrozenBonus : PrismConst::BrittleChillBonus;
		if (bFrozen) E.FreezeLeft = 0.f; else E.SlowLeft = 0.f;
		SpawnSparks(At, FrostColor * 2.2f, bFrozen ? 16 : 6, bFrozen ? 300.f : 180.f, 0.07f);
		if (bFrozen) Sfx(ESfx::Freeze, 0.5f, 1.6f);
	}
	if (E.Shield > 0.f && !bPierce)
	{
		// a held shield takes straight hits first
		const float A = FMath::Min(E.Shield, Damage);
		E.Shield -= A;
		Damage -= A;
		if (E.Shield <= 0.f)
		{
			if (E.Piece && E.ShieldPart >= 0) E.Piece->SetGroupVisible(E.ShieldPart, false);
			SpawnSparks(At - FVector(30.f, 0.f, 20.f), PrismData::Enemy(E.Type).ShellColor, 14, 260.f, 0.08f);
			Sfx(ESfx::Smash, 0.55f, 1.35f);
			if (PrismData::Enemy(E.Type).RageSpeed > 0.f) E.bRage = true;
		}
	}
	if (E.Armor > 0.f && Damage > 0.f)
	{
		const float A = FMath::Min(E.Armor, Damage);
		E.Armor -= A;
		Damage -= A;
		if (E.Armor <= 0.f)
		{
			if (E.Piece && E.ShellPart >= 0) E.Piece->SetGroupVisible(E.ShellPart, false);
			SpawnSparks(At + FVector(0.f, 0.f, 30.f), PrismData::Enemy(E.Type).ShellColor, 14, 260.f, 0.08f);
			Sfx(ESfx::Smash, 0.55f, 1.5f);
		}
	}
	E.HP -= Damage;
	if (Slow > 0.f && !PrismData::Enemy(E.Type).bChillProof) E.SlowLeft = FMath::Max(E.SlowLeft, Slow);   // an Ashwraith shrugs off chill
	if (E.Piece) E.Piece->Flash();
	if (E.BossId >= 0)
	{
		// a boss cannot be hit through a phase threshold: it stops at the line and starts the next phase
		const FBossDef& BD = PrismData::Bosses()[E.BossId];
		if (E.BossStage < BD.Phases.Num())
		{
			const float Floor = BD.Phases[E.BossStage].HPFrac * E.MaxHP;
			if (E.HP < Floor) { E.HP = Floor; BeginBossPhase(E); }
		}
	}
	if (FDefender* Hitter = CreditDefender())
		Hitter->DamageDealt += FMath::Max(0.f, Before - (FMath::Max(E.HP, 0.f) + E.Armor + FMath::Max(E.Shield, 0.f)));
	if (E.HP <= 0.f) KillEnemy(E);
}

void APrismDirector::KillEnemy(FEnemy& E)
{
	if (E.bDead) return;
	const FEnemyDef& RD = PrismData::Enemy(E.Type);
	if (Phase == EPhase::Playing && !E.bSinking && EbbriseShouldRevive(RD.ReviveFrac, E.bRevived, E.bReviveCancelled))
	{
		// an Ebbrise's first fall is not its last: it sinks where it stood and rises again (TickEnemies);
		// it stays on the field meanwhile, so the wave cannot end under it
		E.bSinking = true;
		E.SinkLeft = RD.ReviveDelay;
		E.HP = 0.f;
		E.bBiting = false;
		SpawnRing(FVector(E.X * Tile, LaneY(E.Row), 6.f), 0.5f, FLinearColor(0.35f, 0.75f, 1.f) * 1.4f, 0.6f, 2.f);
		Sfx(ESfx::Pop, 0.5f, 0.7f);
		return;
	}
	E.bSinking = false;
	E.bDead = true;
	Kills++;
	if ((int32)E.Type >= 0 && (int32)E.Type < (int32)EEnemy::Count) RunKillsBy[(int32)E.Type]++;
	if (FDefender* Hitter = CreditDefender()) Hitter->KillCount++;   // the field inspector's run counter
	if (E.BossId >= 0 && E.BossId < 32) BossKillMask |= 1u << E.BossId;   // the Vigil's mode-test and record read which bosses fell
	const FEnemyDef& D = PrismData::Enemy(E.Type);
	// Capture split params up front: SpawnEnemy below does Enemies.Add, which can reallocate
	// the array and invalidate this E& reference, so read E.Row/E.X while they are still valid.
	const int32 SplitN = D.SplitCount;
	const EEnemy SplitInto = D.SplitInto;
	const int32 SplitRow = E.Row;
	const float SplitX = E.X;
	const bool bDiedFrozen = E.FreezeLeft > 0.f || bKillFreezing;   // a frozen Murkbloat dies without bursting (also when the freezing blast kills it)
	const int32 HoardValue = E.HoardValue;         // a Gleamhoarder's haul
	const FVector At(E.X * Tile, LaneY(E.Row), 40.f * D.Scale);
	SpawnFx(At, 0.7f * D.Scale, FLinearColor(0.5f, 0.2f, 0.6f, 0.8f), 0.45f, 2.0f);
	SpawnRing(FVector(At.X, At.Y, 6.f), 0.6f * D.Scale, FLinearColor(0.7f, 0.35f, 1.f) * 1.5f, 0.5f, 2.2f);
	SpawnSparks(At, D.Color * 1.6f, 10 + int32(6 * D.Scale), 220.f, 0.07f * FMath::Sqrt(D.Scale));
	Dispose(E.Piece);
	if (E.Stolen.Num() > 0)
	{
		// a Siphon that stole belt cards drops them back onto the belt while there is room (newest theft first)
		const FBeltDef* BD = CurBelt();
		int32 Back = 0;
		while (BD && E.Stolen.Num() > 0 && Belt.Num() < BD->Slots)
		{
			FBeltCard C; C.Card = E.Stolen.Pop(); C.Age = 0.f;
			Belt.Add(C); Back++;
		}
		E.Stolen.Reset();
		if (Back > 0) Pop(FVector(At.X, At.Y, 110.f), FString::Printf(TEXT("+%d card%s"), Back, Back > 1 ? TEXT("s") : TEXT("")), FLinearColor(0.85f, 0.65f, 1.f), 1.f);
	}
	if (E.BossId >= 0)
	{
		// a fallen boss takes its rules with it
		if (E.CastLeft > 0.f) InterruptLeft = 1.6f;
		E.CastLeft = 0.f;
		LiftBossRules(E.Uid);
		BossShoutLeft = 0.f;
		if (PrismData::Bosses().IsValidIndex(E.BossId))
			Say(FString::Printf(TEXT("%s falls - its rules lift"), *PrismData::Bosses()[E.BossId].Name), 3.f, FLinearColor(1.f, 0.85f, 0.45f), 2);
	}
	if (Phase != EPhase::Playing) return;

	// Phase 4: a Murkbloat bursts on the defenders around it (applied at the frame's safe point, ApplyBloatBlasts)
	if (D.DeathBlast > 0.f && !bDiedFrozen) BloatBlasts.Add(FVector4(float(SplitRow), SplitX, D.DeathBlast, float(D.DeathBlastRadius)));
	// a fallen Gleamhoarder spills what it stole, plus half again
	if (HoardValue > 0) SpawnMote(FVector(At.X, At.Y, 120.f), FMath::CeilToInt(HoardValue * 1.5f), true);

	// rising wisps: the Murk leaves the body
	for (int32 k = 0; k < 4 + int32(2 * D.Scale); ++k)
	{
		const FVector P = At + FVector(Rng.FRandRange(-25.f, 25.f), Rng.FRandRange(-25.f, 25.f), Rng.FRandRange(0.f, 30.f)) * D.Scale;
		const int32 Fi = SpawnFx(P, 0.12f * FMath::Sqrt(D.Scale), FLinearColor(0.55f, 0.3f, 0.9f, 0.6f), 0.9f + 0.3f * Rng.FRand(), 1.8f);
		if (Fx.IsValidIndex(Fi)) { Fx[Fi].Vel = FVector(0.f, 0.f, 90.f + 60.f * Rng.FRand()); Fx[Fi].bFade = true; }
	}
	Sfx(D.bBoss ? ESfx::Boom : ESfx::Pop, D.bBoss ? 1.f : 0.8f, 1.f / FMath::Max(0.7f, FMath::Sqrt(D.Scale)));
	if (D.bBoss)
	{
		Shake();
		SpawnBeam(FVector(At.X, At.Y, 0.f), FLinearColor(0.7f, 0.35f, 1.f), 10.f, 1.1f * D.Scale, 0.9f);
		SpawnLight(At + FVector(0, 0, 80.f), FLinearColor(0.75f, 0.4f, 1.f), 30.f, Tile * 4.f, 0.9f);
		ScreenFlash(FLinearColor(0.8f, 0.5f, 1.f), 0.6f);
	}
	else SpawnLight(At + FVector(0, 0, 40.f), FLinearColor(0.7f, 0.4f, 1.f), 6.f, Tile * 1.3f, 0.3f);

	// kill combo: three or more kills close together pay a little glow
	ComboCount = (ComboTimer > 0.f) ? ComboCount + 1 : 1;
	ComboTimer = ComboWindow;
	PeakCombo = FMath::Max(PeakCombo, ComboCount);
	// score multiplier: a sustained chain scales this kill's point value on the scoreboard,
	// not just the glow payout. The base kill is worth 10 (Kills*10 in RunPoints); the combo
	// adds (mult-1)x that, so a CHAIN kill scores 20, SURGE 30, BLAZE 50.
	ComboScore += 10 * (ComboMult(ComboCount) - 1);
	if (ComboCount >= 3)
	{
		Glow += ComboBonus;
		ComboShown = ComboCount;
		ComboShowLeft = 1.6f;
		Pop(At + FVector(0, 0, 60.f), FString::Printf(TEXT("Combo x%d  +%d"), ComboCount, ComboBonus), FLinearColor(1.f, 0.75f, 0.35f), 1.f + 0.06f * FMath::Min(ComboCount, 10));
	}

	// Death split: the body divides into two fast, weak children. Queued here (not spawned)
	// because SpawnEnemy grows Enemies and would invalidate references held while iterating it;
	// SplitQueue is drained at a safe point at the end of TickEnemies. The child type carries no
	// SplitCount of its own, so this cannot recurse. Row/X were captured before any Add above.
	if (SplitN > 0)
	{
		SpawnRing(FVector(At.X, At.Y, 6.f), 0.5f * D.Scale, FLinearColor(0.6f, 1.1f, 0.5f) * 1.6f, 0.4f, 2.6f);
		for (int32 k = 0; k < SplitN; ++k)
		{
			const float Off = (SplitN <= 1) ? 0.f : (k - (SplitN - 1) * 0.5f) * 0.4f;
			SplitQueue.Add({ SplitInto, SplitRow, FMath::Max(SplitX + Off, 1.f) });
		}
	}
}

// content breadth: how far a foe still has to close on a defender centred at Cx. a Keepside Delver walking
// outward closes from the keep side, so its gap is measured the other way round
static float ApproachGap(const FEnemy& E, float Cx) { return E.bOutward ? Cx - E.X : E.X - Cx; }

void APrismDirector::TickDefenders(float Dt)
{
	// Phase 4: Gloamers dim the producers around them - one mask per tick, read by the produce timer below
	{
		TArray<FVector2D> Gloamers;
		float DimR = 0.f;
		for (const FEnemy& E : Enemies)
		{
			const float R = PrismData::Enemy(E.Type).DimRadius;
			if (E.bDead || E.bSinking || R <= 0.f || E.X > FieldCols) continue;
			Gloamers.Add(FVector2D(E.X, float(E.Row)));
			DimR = FMath::Max(DimR, R);
		}
		if (Gloamers.Num() > 0) GloamerDimMask(Gloamers, Rows, FieldCols, DimR, DimMask);
		else DimMask.Reset();
	}
	for (int32 r = 0; r < Rows; ++r)
	{
		for (int32 c = 0; c < FieldCols; ++c)
		{
			FDefender& Df = Grid[r][c];
			if (Df.Type == EUnit::None) continue;
			CreditRow = r; CreditCol = c;   // a hit dealt from here counts toward this defender's run counters
			if (Df.CalcifyCd > 0.f) Df.CalcifyCd = FMath::Max(0.f, Df.CalcifyCd - Dt);
			if (Df.CalcifyLeft > 0.f)
			{
				// Phase 4: a Stillcrust bite turned it to stone - no firing or producing until it cracks free
				Df.CalcifyLeft -= Dt;
				if (Df.CalcifyLeft <= 0.f) { Df.CalcifyLeft = 0.f; if (Df.FrozenLeft <= 0.f) ThawPiece(Df); }
			}
			if (Df.FrozenLeft > 0.f)
			{
				// a boss Freeze holds the defender: it skips its whole tick until the ice gives
				Df.FrozenLeft -= Dt;
				if (Df.FrozenLeft <= 0.f) ThawPiece(Df);
				continue;
			}
			const FUnitDef& D = PrismData::Unit(Df.Type);
			const float LvMult = DmgMult(Df);   // rank-up x Lens damage multiplier (1.0 at Lv1 with no Lens, so plain play is unchanged)
			const float Cx = c + 0.5f;
			Df.Age += Dt;

			const bool bDimmed = DimMask.IsValidIndex(r * FieldCols + c) && DimMask[r * FieldCols + c];   // Phase 4: a Gloamer nearby
			if (D.GlowInterval > 0.f && !bBelt && !bDimmed && Df.CalcifyLeft <= 0.f && !HasRule(EBoardRule::Eclipse, r))   // an Eclipse rests the row's producers   // a belt run has no glow economy: producers stay quiet
			{
				Df.GlowTimer -= Dt;
				if (Df.GlowTimer <= 0.f)
				{
					Df.GlowTimer = (D.GlowJitterSec > 0
						? D.GlowInterval + float(Rng.RandRange(-D.GlowJitterSec, D.GlowJitterSec))
						: D.GlowInterval * Rng.FRandRange(0.95f, 1.05f)) * IntervalMult(Df, r, c);
					const bool bHonedMote = Df.bHoned && PrismData::HoneTrait(Df.Type) == EHoneTrait::Mote;
					if (D.Sig == EUltSig::Sunbank)
					{
						// Lumenarch Sunbank: the drop is banked, not dropped; every SunbankDrops-th drop fires a beam down
						// the whole lane and pays the bank out at once
						Df.SigBank += D.GlowAmount * float(D.GlowCount + (bHonedMote ? 1 : 0));
						if (++Df.SigDrops >= PrismConst::SunbankDrops) SunbankBeam(r, c, Df, LvMult);
					}
					else
					{
						for (int32 k = 0; k < D.GlowCount; ++k)
							SpawnMote(CellCenter(r, c, 40.f) + FVector(-20.f + 40.f * k, 25.f, 0.f), D.GlowAmount, false);
						if (bHonedMote)   // a Honed producer: one bonus mote
							SpawnMote(CellCenter(r, c, 40.f) + FVector(-20.f + 40.f * D.GlowCount, 25.f, 0.f), D.GlowAmount, false);
					}
					if (Df.Piece) { Df.Piece->Flash(0.15f); Df.Piece->Kick(0.7f); }
					SpawnRing(CellCenter(r, c, 60.f), 0.45f, FLinearColor(2.4f, 1.8f, 0.5f), 0.4f, 2.2f);
				}
			}

			if (D.HealDps > 0.f && !bDimmed && Df.CalcifyLeft <= 0.f)
			{
				// Mendmoss: knits the defenders around it back together, never past their own max HP.
				// A Gloamer's dimming or a calcifying bite stills it, the same as a producer.
				bool bMended = false;
				for (int32 dr = -D.HealRadius; dr <= D.HealRadius; ++dr)
					for (int32 dc = -D.HealRadius; dc <= D.HealRadius; ++dc)
					{
						const int32 nr = r + dr, nc = c + dc;
						if ((dr == 0 && dc == 0) || nr < 0 || nr >= Rows || nc < 0 || nc >= FieldCols) continue;
						FDefender& N = Grid[nr][nc];
						if (N.Type == EUnit::None || N.HP <= 0.f) continue;
						const float Cap = MaxHP(N);
						if (N.HP >= Cap) continue;
						N.HP = FMath::Min(Cap, N.HP + D.HealDps * Dt);
						bMended = true;
					}
				// FireTimer is free on a Mendmoss (it never fires): it paces the mending glints
				Df.FireTimer -= Dt;
				if (bMended && Df.FireTimer <= 0.f)
				{
					Df.FireTimer = 1.2f;
					SpawnRing(CellCenter(r, c, 8.f), 0.6f, D.Color * 1.8f, 0.5f, 2.6f);
					if (Df.Piece) Df.Piece->Kick(0.35f);
				}
			}

			if (D.PushTiles > 0.f && D.PushInterval > 0.f && Df.CalcifyLeft <= 0.f)
			{
				// Gustbell: on each toll every walker in its lane is shoved back toward the far edge.
				// Bosses and wide bodies stand fast; foes mid-trick (tunnelling, vaulting, sinking, fleeing, shifting) are skipped.
				Df.PushTimer = FMath::Max(0.f, Df.PushTimer - Dt);
				if (Df.PushTimer <= 0.f)
				{
					int32 Pushed = 0;
					for (FEnemy& E : Enemies)
					{
						if (!IsPushable(E) || E.Row != r) continue;
						E.X = FMath::Max(E.X, FMath::Min(E.X + D.PushTiles, float(FieldCols) + 0.9f));
						// a shove breaks a Rootgnaw's chew: no seal, and it may chew again on its next contact
						if (E.ChewLeft > 0.f) { E.ChewLeft = 0.f; E.ChewRow = E.ChewCol = -1; }
						SpawnSparks(FVector(E.X * Tile, LaneY(E.Row), 40.f), D.Color * 1.6f, 6, 180.f);
						++Pushed;
					}
					if (Pushed > 0)
					{
						Df.PushTimer = D.PushInterval * IntervalMult(Df, r, c);
						if (Df.Piece) { Df.Piece->Kick(1.f); Df.Piece->Flash(0.15f); }
						SpawnRing(CellCenter(r, c, 30.f) + FVector(40.f, 0.f, 0.f), 0.7f, D.Color * 1.8f, 0.45f, 3.f);
						Sfx(ESfx::Horn, 0.35f, 1.6f);
					}
				}
			}

			if (D.bBomb)
			{
				Df.ArmTimer -= Dt;
				// swell and shake faster as the fuse runs down
				const float Fuse = 1.f - FMath::Clamp(Df.ArmTimer / FMath::Max(D.ArmTime, 0.01f), 0.f, 1.f);
				if (Df.Piece) { Df.Piece->SetRate(1.f + 5.f * Fuse); Df.Piece->SetBaseScale(FVector(1.f + 0.3f * Fuse * Fuse)); Df.Piece->SetBrightness(1.f + 1.2f * Fuse); }
				if (Df.ArmTimer <= 0.f)
				{
					if (D.bRowBlast)
					{
						// the whole lane goes up in flame, straight past shields
						for (FEnemy& E : Enemies)
							if (!E.bDead && EnemyCoversRow(E, r) && E.X <= FieldCols + 0.8f) DamageEnemy(E, D.BlastDamage * LvMult, 0.f, true);
						for (int32 k = 0; k < FieldCols; ++k)
						{
							SpawnFx(CellCenter(r, k, 40.f), 0.7f, FLinearColor(3.f, 0.9f, 0.15f, 0.75f), 0.55f + 0.03f * k, 1.7f);
							SpawnSparks(CellCenter(r, k, 30.f), FLinearColor(3.f, 1.3f, 0.25f), 5, 260.f);
						}
						SpawnRing(CellCenter(r, c, 5.f), 0.8f, FLinearColor(3.f, 1.f, 0.2f), 0.5f, 3.f);
						Sfx(ESfx::Boom, 1.f, 0.85f);
						Shake();
					}
					else
					{
						const bool bWholeBoard = D.BlastRadius >= Rows;   // Rime Prism: freezes every enemy on the board
						Blast(r, Cx, bWholeBoard ? 12.f : 1.5f, D.BlastRadius, D.BlastDamage * LvMult, D.FreezeSec, D.Color * 2.f);
					}
					if (Df.Type == EUnit::Flare) { FTempLight L; L.Row = r; L.X = Cx; TempLights.Add(L); }   // its burst keeps the dark at bay a while
					RemoveUnit(r, c);
				}
				continue;
			}

			if (D.bMine)
			{
				if (!Df.bArmed)
				{
					Df.ArmTimer -= Dt;
					if (Df.ArmTimer <= 0.f)
					{
						Df.bArmed = true;
						if (Df.Piece && D.ArmTime > 0.f)
						{
							Df.Piece->SetBrightness(1.6f);
							Df.Piece->Kick(1.f);
							SpawnSparks(CellCenter(r, c, 15.f), FLinearColor(0.5f, 0.4f, 0.3f), 8, 180.f);
						}
					}
					continue;
				}
				const FEnemy* Hit = nullptr;
				for (const FEnemy& E : Enemies)
				{
					if (E.bDead || E.bSinking || !EnemyCoversRow(E, r) || E.X > TargetEdgeX()) continue;
					const float d = FMath::Abs(E.X - Cx);
					if (d < D.TriggerRange && (!Hit || d < FMath::Abs(Hit->X - Cx))) Hit = &E;
				}
				if (Hit)
				{
					const bool bLeaper = D.TriggerRange > 0.6f;   // Slamstone jumps onto its target
					const float At = bLeaper ? Hit->X : Cx;
					const bool bWideBlast = D.BlastRadius > 0;
					Blast(r, At, bWideBlast ? 1.5f : 0.6f, D.BlastRadius, D.BlastDamage * LvMult, D.FreezeSec, bLeaper ? FLinearColor(0.5f, 0.45f, 0.35f, 0.7f) : D.Color * 2.f);
					if (bLeaper) { SpawnSparks(FVector(At * Tile, LaneY(r), 12.f), FLinearColor(0.45f, 0.4f, 0.3f), 18, 320.f, 0.09f); Sfx(ESfx::Smash, 1.f, 0.8f); Shake(); }
					RemoveUnit(r, c);
				}
				continue;
			}

			if (D.SwallowRange > 0.f)
			{
				if (Df.ChewLeft > 0.f)
				{
					Df.ChewLeft -= Dt;
					if (Df.Piece) Df.Piece->SetRate(Df.ChewLeft > 0.f ? 2.8f : 1.f);
				}
				else
				{
					FEnemy* Prey = nullptr;
					for (FEnemy& E : Enemies)
					{
						if (E.bDead || E.bSinking || !EnemyCoversRow(E, r) || PrismData::Enemy(E.Type).bBoss || PrismData::Enemy(E.Type).bMiniBoss || E.BossId >= 0) continue;
						const float d = ApproachGap(E, Cx);
						if (d >= -0.2f && d <= D.SwallowRange && (!Prey || E.X < Prey->X)) Prey = &E;
					}
					if (Prey)
					{
						const FVector At(Prey->X * Tile, LaneY(r), 50.f);
						const float PreyX = Prey->X;
						Prey->bReviveCancelled = true;   // swallowed whole: an Ebbrise does not rise from this
						KillEnemy(*Prey);
						Sfx(ESfx::Bite, 1.f, 0.7f);
						Df.ChewLeft = D.ChewTime;
						if (D.FreezeSec > 0.f)
						{
							// Rimejaw: the swallow freezes the 3x3 around the prey (a burrower underground is untouched; bosses are only chilled)
							for (FEnemy& E : Enemies)
							{
								if (E.bDead || E.bUnder || FMath::Abs(E.X - PreyX) > 1.5f) continue;
								if (!EnemyCoversRow(E, r - 1) && !EnemyCoversRow(E, r) && !EnemyCoversRow(E, r + 1)) continue;
								if (PrismData::Enemy(E.Type).bBoss) E.SlowLeft = FMath::Max(E.SlowLeft, D.FreezeSec);
								else E.FreezeLeft = FMath::Max(E.FreezeLeft, D.FreezeSec);
							}
							SpawnRing(FVector(PreyX * Tile, LaneY(r), 6.f), 1.2f, FLinearColor(0.6f, 0.9f, 1.f) * 2.f, 0.5f, 2.2f);
						}
						if (Df.Piece) { Df.Piece->Kick(1.f); Df.Piece->Flash(0.12f); }
						SpawnSparks(At, D.Color * 1.8f, 10, 200.f);
					}
				}
			}

			if (D.SlamDamage > 0.f)
			{
				Df.SlamTimer -= Dt;
				if (Df.SlamTimer <= 0.f)
				{
					bool bAny = false;
					for (FEnemy& E : Enemies)
					{
						if (E.bDead || !E.bBiting || !EnemyCoversRow(E, r)) continue;
						const float d = ApproachGap(E, Cx);
						const float Reach = BiteReach * FMath::Max(1.f, PrismData::Enemy(E.Type).Scale * 0.45f) + 0.05f;
						if (d >= -0.1f && d <= Reach) { DamageEnemy(E, D.SlamDamage * LvMult, 0.f, true); bAny = true; }
					}
					if (bAny)
					{
						Df.SlamTimer = D.SlamInterval * IntervalMult(Df, r, c);
						if (Df.Piece) Df.Piece->Kick(1.f);
						SpawnRing(CellCenter(r, c, 4.f) + FVector(45.f, 0.f, 0.f), 0.5f, D.Accent * 1.6f, 0.35f, 2.2f);
						SpawnSparks(CellCenter(r, c, 10.f) + FVector(45.f, 0.f, 0.f), FLinearColor(0.5f, 0.45f, 0.35f), 10, 220.f);
						Sfx(ESfx::Smash, 0.8f, 1.1f);
						Shake();
						if (D.Sig == EUltSig::Aftershock)
						{
							// Quakespire Aftershock: the slam runs on up the lane - every ground foe past the slam's reach and
							// within AftershockTiles more tiles takes AftershockShare of the slam (fliers and burrowers are missed)
							for (FEnemy& E : Enemies)
							{
								if (E.bDead || E.bUnder || IsFlying(E) || !EnemyCoversRow(E, r) || E.X > TargetEdgeX()) continue;
								const float d = ApproachGap(E, Cx);
								const float Reach = BiteReach * FMath::Max(1.f, PrismData::Enemy(E.Type).Scale * 0.45f) + 0.05f;
								if (d > Reach && d <= Reach + PrismConst::AftershockTiles)
									DamageEnemy(E, D.SlamDamage * LvMult * PrismConst::AftershockShare, 0.f, true);
							}
							for (int32 k = 1; k <= PrismConst::AftershockTiles; ++k)
								SpawnRing(CellCenter(r, c, 4.f) + FVector(45.f + k * Tile, 0.f, 0.f), 0.4f, D.Accent * 1.2f, 0.3f + 0.08f * k, 1.8f);
						}
					}
				}
			}

			if (D.Sig == EUltSig::LatticeArc && Df.CalcifyLeft <= 0.f) TickLatticeArc(r, c, Df, Dt);

			if (D.FireInterval > 0.f && Df.CalcifyLeft <= 0.f)   // Phase 4: a calcified shooter holds its fire
			{
				// a boss Reverse turns straight shooters round to face the keep; lobbers arc as ever
				const float BoltDir = (!D.bLobbed && HasRule(EBoardRule::Reverse, r)) ? -1.f : 1.f;
				if (Df.BurstLeft > 0)
				{
					Df.BurstTimer -= Dt;
					if (Df.BurstTimer <= 0.f) { FireBolt(r, c, D, -1.f, BoltDir, 0.f, LvMult); Df.BurstLeft--; Df.BurstTimer = D.BoltSpacing; if (Df.Piece) Df.Piece->Kick(0.5f); }
				}
				Df.FireTimer -= Dt;
				if (Df.FireTimer <= 0.f)
				{
					const FEnemy* Nearest = nullptr;
					bool bBehind = false;
					for (const FEnemy& E : Enemies)
					{
						if (E.bDead || !EnemyCoversRow(E, r)) continue;
						if (E.bSinking) continue;   // Phase 4: a sinking Ebbrise is no target
						if (!D.bLobbed && D.SprayRange <= 0.f && IsCloaked(E)) continue;   // straight shooters cannot pick a veiled Veilshade
						if (!IsLit(E.X, r)) continue;   // Darken: unseen enemies are not targeted
						if (BoltDir < 0.f)
						{
							if (E.X < Cx && E.X > DefeatX && (!Nearest || E.X > Nearest->X)) Nearest = &E;
							continue;
						}
						if (E.X > Cx - 0.3f && E.X <= TargetEdgeX() && (!Nearest || E.X < Nearest->X)) Nearest = &E;
						if (D.BackBolts > 0 && E.X <= Cx - 0.3f && E.X > DefeatX) bBehind = true;
					}
					const bool bShoots = D.Bolts > 0 || D.bLobbed;
					const float HoneReach = (Df.bHoned && PrismData::HoneTrait(Df.Type) == EHoneTrait::Reach) ? 1.f : 0.f;   // a Honed spray: +1 tile
					const bool bSprayNow = BoltDir > 0.f && D.SprayRange > 0.f && Nearest && Nearest->X <= Cx + D.SprayRange + HoneReach;
					// a straight shooter with an empty lane still fires when a splitting refractor ahead of it would fan
					// the bolt into a neighbouring lane that has a foe past the refractor (a bolt splits at most once,
					// so only the first live splitter down the lane counts)
					if (!Nearest && D.Bolts > 0 && !D.bLobbed && BoltDir > 0.f)
						for (int32 sc = c + 1; sc < FieldCols && !Nearest; ++sc)
						{
							const FDefender& SD = Grid[r][sc];
							if (SD.Type == EUnit::None || SD.FrozenLeft > 0.f || SD.CalcifyLeft > 0.f || !PrismData::Unit(SD.Type).bBendSplit) continue;
							for (const FEnemy& E : Enemies)
							{
								if (E.bDead || E.bSinking || IsCloaked(E) || E.bUnder || (IsFlying(E) && !D.bBoltGrounds) || E.X <= sc + 0.2f || E.X > TargetEdgeX()) continue;   // same skips as a bolt's hit test
								if (!((r > 0 && EnemyCoversRow(E, r - 1) && IsLit(E.X, r - 1)) || (r + 1 < Rows && EnemyCoversRow(E, r + 1) && IsLit(E.X, r + 1)))) continue;
								Nearest = &E;
								break;
							}
							break;
						}
					if (bBehind)
					{
						for (int32 k = 0; k < D.BackBolts; ++k) FireBolt(r, c, D, -1.f, -1.f, 0.25f * k, LvMult);
						if (!Nearest) Df.FireTimer = D.FireInterval * IntervalMult(Df, r, c);
					}
					if (Nearest && (bShoots || bSprayNow))
					{
						if (bSprayNow) Spray(r, Cx, D, LvMult, HoneReach);
						if (bShoots)
						{
							if (D.bLobbed)
							{
								const FEnemyDef& ND = PrismData::Enemy(Nearest->Type);
								const float Lead = Nearest->bRage ? ND.RageSpeed : ND.Speed;   // about 1 s of flight
								// a foe walking outward is led the other way
								const float LeadX = Nearest->bOutward ? FMath::Min(Nearest->X + Lead, FieldCols - 0.5f) : FMath::Max(Cx + 0.3f, Nearest->X - Lead);
								FireBolt(r, c, D, LeadX, 1.f, 0.f, LvMult);
							}
							else
							{
								FireBolt(r, c, D, -1.f, BoltDir, 0.f, LvMult);
								Df.BurstLeft = D.Bolts - 1;
								Df.BurstTimer = D.BoltSpacing;
							}
						}
						Df.FireTimer = D.FireInterval * IntervalMult(Df, r, c);
						if (Df.Piece) Df.Piece->Kick(0.7f);
					}
					else if (!bBehind) Df.FireTimer = 0.f;
				}
			}
		}
	}
	CreditRow = CreditCol = -1;
}

float APrismDirector::WardshareHit(int32 Row, int32 Col, float Damage)
{
	// Aegisfold Wardshare: the first standing Aegisfold on the 8 tiles around a hit defender takes WardshareShare of the hit.
	// A hit on an Aegisfold is never shared on, so shares cannot loop; a share never takes an Aegisfold below 1 HP
	// (only a hit aimed at it can fell it).
	if (Damage <= 0.f || Row < 0 || Row >= Rows || Col < 0 || Col >= FieldCols) return Damage;
	if (PrismData::Unit(Grid[Row][Col].Type).Sig == EUltSig::Wardshare) return Damage;
	for (int32 r = Row - 1; r <= Row + 1; ++r)
		for (int32 c = Col - 1; c <= Col + 1; ++c)
		{
			if ((r == Row && c == Col) || r < 0 || r >= Rows || c < 0 || c >= FieldCols) continue;
			FDefender& A = Grid[r][c];
			if (A.Type == EUnit::None || A.HP <= 1.f || PrismData::Unit(A.Type).Sig != EUltSig::Wardshare) continue;
			const float Take = FMath::Min(Damage * PrismConst::WardshareShare, A.HP - 1.f);
			A.HP -= Take;
			if (A.Piece) A.Piece->Flash(0.05f);
			SpawnSparks(CellCenter(r, c, 50.f), PrismData::Unit(A.Type).Accent * 1.6f, 3, 120.f, 0.05f);
			return Damage - Take;
		}
	return Damage;
}

bool APrismDirector::LaneBrittle(int32 Row) const
{
	if (Row < 0 || Row >= Rows) return false;
	for (int32 c = 0; c < FieldCols; ++c)
	{
		const FDefender& Df = Grid[Row][c];
		if (Df.Type != EUnit::None && Df.HP > 0.f && PrismData::Unit(Df.Type).Sig == EUltSig::BrittleLane) return true;
	}
	return false;
}

void APrismDirector::SunbankBeam(int32 r, int32 c, FDefender& Df, float LvMult)
{
	// Lumenarch Sunbank: a beam down its whole lane strikes every foe in it that is above ground and on the field,
	// then the bank pays out as glow at once (difficulty glow multiplier applies, as for a collected mote)
	for (FEnemy& E : Enemies)
	{
		if (E.bDead || E.bUnder || !EnemyCoversRow(E, r) || E.X > TargetEdgeX()) continue;
		DamageEnemy(E, PrismConst::SunbankBeamDamage * LvMult, 0.f, true);
	}
	const int32 V = FMath::RoundToInt(Df.SigBank * ActiveDiff().GlowMult);
	Glow += V;
	RunGlowGained += V;
	Df.SigBank = 0.f;
	Df.SigDrops = 0;
	const FLinearColor Sun(2.6f, 2.0f, 0.6f);
	for (int32 k = 0; k < FieldCols; ++k)
		SpawnFx(CellCenter(r, k, 40.f), 0.7f, FLinearColor(Sun.R, Sun.G, Sun.B, 0.7f), 0.4f + 0.03f * k, 1.6f);
	SpawnBeam(CellCenter(r, c, 0.f), Sun, 600.f, 60.f, 0.5f);
	Pop(CellCenter(r, c, 90.f), FString::Printf(TEXT("+%d"), V), MoteColor, 1.3f);
	Sfx(ESfx::Collect, 1.f, 0.8f);
	if (Df.Piece) { Df.Piece->Flash(0.3f); Df.Piece->Kick(1.f); }
}

void APrismDirector::TickLatticeArc(int32 r, int32 c, FDefender& Df, float Dt)
{
	// Stormlattice Lattice Arc: it links to the nearest other Stormlattice (Chebyshev tiles; ties go to the lower row,
	// then the lower column). Every LatticeArcInterval an arc strikes each foe whose lane lies between the pair's lanes
	// (both included) and whose x lies between the near edge of the left tile and the far edge of the right one.
	// When two link to each other, only the one with the lower (row, column) fires, so a pair never doubles up.
	Df.SigTimer -= Dt;
	if (Df.SigTimer > 0.f) return;
	Df.SigTimer = PrismConst::LatticeArcInterval;
	auto Partner = [this](int32 R, int32 C, FIntPoint& Out) -> bool
	{
		int32 Best = MAX_int32;
		for (int32 rr = 0; rr < Rows; ++rr)
			for (int32 cc = 0; cc < FieldCols; ++cc)
			{
				if ((rr == R && cc == C) || Grid[rr][cc].Type == EUnit::None || Grid[rr][cc].HP <= 0.f) continue;
				if (PrismData::Unit(Grid[rr][cc].Type).Sig != EUltSig::LatticeArc) continue;
				const int32 Dist = FMath::Max(FMath::Abs(rr - R), FMath::Abs(cc - C));
				if (Dist < Best) { Best = Dist; Out = FIntPoint(cc, rr); }   // row-major scan: first found wins a tie
			}
		return Best != MAX_int32;
	};
	FIntPoint P;
	if (!Partner(r, c, P)) return;
	FIntPoint Back;
	if (Partner(P.Y, P.X, Back) && Back == FIntPoint(c, r) && (P.Y < r || (P.Y == r && P.X < c))
		&& Grid[P.Y][P.X].FrozenLeft <= 0.f && Grid[P.Y][P.X].CalcifyLeft <= 0.f) return;   // the partner fires for the pair (unless it is frozen or calcified)
	const int32 R0 = FMath::Min(r, P.Y), R1 = FMath::Max(r, P.Y);
	const float X0 = float(FMath::Min(c, P.X)), X1 = float(FMath::Max(c, P.X) + 1);
	const float Dmg = PrismConst::LatticeArcDamage * DmgMult(Df);
	for (FEnemy& E : Enemies)
	{
		if (E.bDead || E.bUnder || E.bSinking || E.Row < R0 || E.Row > R1 || E.X < X0 || E.X > X1 || E.X > TargetEdgeX()) continue;
		DamageEnemy(E, Dmg, 0.f, false);
		SpawnSparks(FVector(E.X * Tile, LaneY(E.Row), 60.f), FLinearColor(1.2f, 1.6f, 2.6f), 5, 200.f, 0.05f);
	}
	const FVector A = CellCenter(r, c, 70.f), B = CellCenter(P.Y, P.X, 70.f);
	for (int32 k = 0; k <= 6; ++k)
		SpawnFx(FMath::Lerp(A, B, k / 6.f), 0.25f, FLinearColor(1.f, 1.4f, 2.6f, 0.85f), 0.25f, 1.2f);
	Sfx(ESfx::Hit, 0.45f, 1.5f);
}

FDefender* APrismDirector::CreditDefender()
{
	if (CreditRow < 0 || CreditRow >= Rows || CreditCol < 0 || CreditCol >= PrismConst::MaxCols) return nullptr;
	FDefender& Df = Grid[CreditRow][CreditCol];
	return Df.Type != EUnit::None ? &Df : nullptr;
}

void APrismDirector::GroundFlier(FEnemy& E)
{
	if (!IsFlying(E)) return;
	E.bGrounded = true;
	if (PrismData::Enemy(E.Type).CarryDrop != EEnemy::Count && !E.bDropped)
	{
		// a Kitewing netted before its drop line loses its rider in the tangle: nothing is dropped
		E.bDropped = true;
		if (E.Piece && E.ShieldPart >= 0) E.Piece->SetGroupVisible(E.ShieldPart, false);
	}
	const FVector At(E.X * Tile, LaneY(E.Row), 55.f);
	SpawnFx(At, 0.9f, FLinearColor(0.3f, 1.0f, 0.5f, 0.7f), 0.3f, 1.6f);
	SpawnSparks(At, FLinearColor(0.4f, 1.0f, 0.5f), 12, 200.f, 0.07f);
	Sfx(ESfx::Hit, 0.7f, 0.8f);
}

void APrismDirector::SurfaceBurrower(FEnemy& E)
{
	if (!E.bUnder) return;
	E.bUnder = false;
	// content breadth: a Keepside Delver jolted up early comes up dazed, facing the keep - it never turns outward
	if (PrismData::Enemy(E.Type).bWalksOutward) { E.bDazed = true; E.FreezeLeft = FMath::Max(E.FreezeLeft, 1.5f); }
	const FVector Up(E.X * Tile, LaneY(E.Row), 20.f);
	SpawnFx(Up, 1.1f, FLinearColor(0.35f, 0.22f, 0.14f, 0.7f), 0.35f, 1.8f);
	SpawnSparks(Up, FLinearColor(0.4f, 0.28f, 0.18f), 14, 240.f, 0.08f);
	Sfx(ESfx::Smash, 0.7f, 0.9f);
	Shake();
}

bool APrismDirector::FerryBack(int32 Row, int32 Col, float MaxHPCap)
{
	// content breadth: a Ferrier lifts the defender it reached and sets it one tile nearer the keep. a wall (table
	// HP at or above the cap), an armed mine, a filled or unstandable tile behind, or the tile a glove lift came from
	// leaves the defender where it is
	const int32 To = Col - 1;
	if (Row < 0 || Row >= Rows || Col < 0 || Col >= FieldCols || To < 0) return false;
	FDefender& Df = Grid[Row][Col];
	if (Df.Type == EUnit::None || Grid[Row][To].Type != EUnit::None) return false;
	const FUnitDef& U = PrismData::Unit(Df.Type);
	if (U.HP >= MaxHPCap || (U.bMine && Df.bArmed)) return false;
	if (Row == GloveFromRow && To == GloveFromCol) return false;
	int32 Raft = 0; FString Why;
	if (!CanStandOn(Row, To, Df.Type, true, Row, Raft, Why) || Raft > 0) return false;
	Grid[Row][To] = Df;
	Grid[Row][Col] = FDefender();
	ForgetTile(Row, Col);
	ForgetTile(Row, To);
	FDefender& Moved = Grid[Row][To];
	if (Moved.Piece) { Moved.Piece->SetActorLocation(CellCenter(Row, To, 0.f)); Moved.Piece->Kick(1.f); Moved.Piece->Flash(0.12f); }
	SpawnFx(CellCenter(Row, To, 30.f), 0.6f, FLinearColor(0.4f, 0.75f, 0.45f, 0.7f), 0.35f, 1.6f);
	SpawnSparks(CellCenter(Row, Col, 12.f), FLinearColor(0.45f, 0.6f, 0.35f), 10, 180.f, 0.06f);
	Sfx(ESfx::Place, 0.6f, 0.8f);
	return true;
}

void APrismDirector::ForgetTile(int32 Row, int32 Col)
{
	// content breadth: the defender on (Row, Col) was swapped out or moved; the inspector lets go of the tile (it
	// re-opens on the new occupant after the usual hover delay) and any weave-breaker channel aimed at it lapses
	if (InspectRow == Row && InspectCol == Col) { InspectRow = InspectCol = -1; InspectHold = 0.f; }
	for (FEnemy& E : Enemies)
	{
		if (E.WeaveRow != Row || E.WeaveCol != Col) continue;
		E.WeaveRow = E.WeaveCol = -1; E.WeaveType = EUnit::None; E.ShuntToRow = -1;
		E.UnweaveLeft = E.LeechLeft = E.ShuntLeft = 0.f;
	}
}

bool APrismDirector::UnweaveDefender(int32 Row, int32 Col)
{
	// content breadth: an Unweaver leaves only the cheapest ingredient of a fusion. the rank, Honed, the modules, the
	// damage record and any freeze or stone carry over; health keeps its fraction of the new card's full health
	if (Row < 0 || Row >= Rows || Col < 0 || Col >= FieldCols) return false;
	const FDefender Old = Grid[Row][Col];
	if (Old.Type == EUnit::None) return false;
	const EUnit To = PrismData::UnweaveInput(Old.Type);
	if (To == EUnit::None) return false;
	const float Frac = FMath::Clamp(Old.HP / FMath::Max(1.f, MaxHP(Old)), 0.f, 1.f);
	PlaceUnit(Row, Col, To);
	FDefender& Df = Grid[Row][Col];
	Df.Level = Old.Level;
	Df.bHoned = Old.bHoned;
	Df.Mods = Old.Mods;
	Df.DamageDealt = Old.DamageDealt;
	Df.KillCount = Old.KillCount;
	Df.bRaftSunk = Old.bRaftSunk;
	Df.FrozenLeft = Old.FrozenLeft;
	Df.FreezeClicks = Old.FreezeClicks;
	Df.CalcifyLeft = Old.CalcifyLeft;
	Df.CalcifyCd = Old.CalcifyCd;
	Df.FireTimer = FMath::Max(Old.FireTimer, 0.3f);   // no free volley from the swap
	Df.HP = FMath::Max(1.f, FMath::TruncToFloat(MaxHP(Df) * Frac));
	if (Df.Piece)
	{
		if (Df.Level > 1) Df.Piece->SetBaseScale(FVector(1.f + 0.12f * float(Df.Level - 1)));
		ThawPiece(Df);   // the resting look for its rank (keeps FrozenLeft: restored below)
		Df.FrozenLeft = Old.FrozenLeft; Df.FreezeClicks = Old.FreezeClicks;
		if (Df.FrozenLeft > 0.f) { Df.Piece->SetRate(0.f); Df.Piece->SetBrightness(2.f); }
		else if (Df.CalcifyLeft > 0.f) { Df.Piece->SetRate(0.2f); Df.Piece->SetBrightness(0.45f); }
		Df.Piece->Flash(0.2f);
	}
	ForgetTile(Row, Col);
	SpawnRing(CellCenter(Row, Col, 6.f), 0.8f, FLinearColor(1.f, 0.75f, 0.4f) * 1.6f, 0.45f, 2.2f);
	SpawnSparks(CellCenter(Row, Col, 40.f), FLinearColor(1.f, 0.78f, 0.45f), 16, 240.f, 0.06f);
	Pop(CellCenter(Row, Col, 120.f), FString::Printf(TEXT("Unwoven: %s"), *PrismData::Unit(To).Name), FLinearColor(1.f, 0.78f, 0.45f), 0.85f);
	Sfx(ESfx::Smash, 0.6f, 1.3f);
	return true;
}

bool APrismDirector::CanShunt(int32 Row, int32 Col, int32 ToRow) const
{
	// content breadth: a Shuntcaller's swap needs two tiles in one column of neighbouring lanes, at least one held.
	// a buried (armed) mine, the tile a glove lift came from, and a tile the mover may not stand on (a seal, a roof
	// a bolt would hit, water without a raft) all refuse it
	if (Row < 0 || Row >= Rows || ToRow < 0 || ToRow >= Rows || FMath::Abs(Row - ToRow) != 1) return false;
	if (Col < 0 || Col >= FieldCols) return false;
	const FDefender& A = Grid[Row][Col];
	const FDefender& B = Grid[ToRow][Col];
	if (A.Type == EUnit::None && B.Type == EUnit::None) return false;
	if ((Row == GloveFromRow || ToRow == GloveFromRow) && Col == GloveFromCol) return false;
	if (A.Type != EUnit::None && PrismData::Unit(A.Type).bMine && A.bArmed) return false;
	if (B.Type != EUnit::None && PrismData::Unit(B.Type).bMine && B.bArmed) return false;
	int32 Raft = 0; FString Why;
	if (A.Type != EUnit::None && (!CanStandOn(ToRow, Col, A.Type, true, Row, Raft, Why) || Raft > 0)) return false;
	Raft = 0;
	if (B.Type != EUnit::None && (!CanStandOn(Row, Col, B.Type, true, ToRow, Raft, Why) || Raft > 0)) return false;
	return true;
}

bool APrismDirector::ShuntSwap(int32 Row, int32 Col, int32 ToRow)
{
	if (!CanShunt(Row, Col, ToRow)) return false;
	Swap(Grid[Row][Col], Grid[ToRow][Col]);
	for (const int32 r : { Row, ToRow })
	{
		FDefender& Df = Grid[r][Col];
		if (Df.Piece) { Df.Piece->SetActorLocation(CellCenter(r, Col, 0.f)); Df.Piece->Kick(1.f); Df.Piece->Flash(0.12f); }
		SpawnFx(CellCenter(r, Col, 30.f), 0.6f, FLinearColor(0.5f, 0.7f, 1.f, 0.7f), 0.35f, 1.6f);
		ForgetTile(r, Col);
	}
	SpawnSparks(FVector((Col + 0.5f) * Tile, 0.5f * (LaneY(Row) + LaneY(ToRow)), 20.f), FLinearColor(0.55f, 0.75f, 1.f), 14, 220.f, 0.06f);
	Sfx(ESfx::Place, 0.65f, 1.2f);
	return true;
}

void APrismDirector::LobQuake(int32 Row, float X, const FUnitDef& D)
{
	if (D.bLobSurfaces)
	{
		// every burrower under the 3x3 tiles around the landing comes up (lanes Row-1..Row+1, 1.5 tiles either way)
		for (FEnemy& E : Enemies)
		{
			if (E.bDead || !E.bUnder || FMath::Abs(E.X - X) > 1.5f) continue;
			if (!EnemyCoversRow(E, Row - 1) && !EnemyCoversRow(E, Row) && !EnemyCoversRow(E, Row + 1)) continue;
			SurfaceBurrower(E);
		}
		SpawnRing(FVector(X * Tile, LaneY(Row), 5.f), 1.1f, FLinearColor(0.55f, 0.38f, 0.22f) * 1.6f, 0.45f, 2.6f);
	}
	if (D.RiftSec > 0.f)
	{
		// Riftmortar: the landing tile and the one toward the keep crack open for RiftSec
		const int32 C0 = FMath::Clamp(FMath::FloorToInt(X), 0, FieldCols - 1);
		for (int32 c = C0 - 1; c <= C0; ++c)
		{
			if (c < 0 || Row < 0 || Row >= Rows) continue;
			FRift* Old = Rifts.FindByPredicate([&](const FRift& F) { return F.Row == Row && F.Col == c; });
			if (Old) Old->TimeLeft = FMath::Max(Old->TimeLeft, D.RiftSec);
			else { FRift F; F.Row = Row; F.Col = c; F.TimeLeft = D.RiftSec; Rifts.Add(F); }
			SpawnFx(CellCenter(Row, c, 8.f), 0.9f, FLinearColor(2.4f, 0.8f, 0.2f, 0.7f), 0.6f, 1.4f);
			SpawnSparks(CellCenter(Row, c, 12.f), FLinearColor(2.4f, 0.9f, 0.25f), 8, 200.f, 0.07f);
		}
	}
}

bool APrismDirector::OnRift(int32 Row, float X) const
{
	const int32 C = FMath::FloorToInt(X);
	for (const FRift& F : Rifts) if (F.Row == Row && F.Col == C && F.TimeLeft > 0.f) return true;
	return false;
}

void APrismDirector::Spray(int32 Row, float Cx, const FUnitDef& D, float DmgMult, float Reach)
{
	const float Range = D.SprayRange + Reach;   // Reach: a Honed spray's extra tile
	// mist hits everything in reach and seeps straight through shields
	TArray<int32> Hit;
	for (int32 i = 0; i < Enemies.Num(); ++i)
	{
		FEnemy& E = Enemies[i];
		if (!E.bDead && EnemyCoversRow(E, Row) && E.X >= Cx - 0.3f && E.X <= Cx + Range + 0.2f && E.X <= TargetEdgeX() + 0.3f)
		{
			Hit.Add(i);
			DamageEnemy(E, D.SprayDamage * DmgMult, D.SlowSec, true);
			if (D.bSprayGrounds && !E.bDead && IsFlying(E)) GroundFlier(E);   // Skyweave: the mist drags a flier down
		}
	}
	if (D.SplashDamage > 0.f && D.SplashRadius > 0.f)
	{
		// Cinderveil: each foe the veil touches splashes embers on foes near it in this lane and the two beside it
		TArray<float> HitX;
		for (const int32 i : Hit) HitX.Add(Enemies[i].X);
		for (int32 i = 0; i < Enemies.Num(); ++i)
		{
			FEnemy& E = Enemies[i];
			if (E.bDead || E.bUnder || Hit.Contains(i)) continue;
			if (!EnemyCoversRow(E, Row - 1) && !EnemyCoversRow(E, Row) && !EnemyCoversRow(E, Row + 1)) continue;
			for (const float Hx : HitX)
				if (FMath::Abs(E.X - Hx) <= D.SplashRadius) { DamageEnemy(E, D.SplashDamage * DmgMult, 0.f, true); break; }
		}
	}
	const FLinearColor Mist = D.SlowSec > 0.f ? FLinearColor(0.75f, 0.92f, 1.f, 0.5f) : FLinearColor(0.8f, 0.6f, 1.f, 0.45f);
	for (int32 k = 0; k < 7; ++k)
	{
		const float X = Cx + 0.45f + (Range - 0.3f) * k / 6.f;
		const int32 Fi = SpawnFx(FVector(X * Tile, LaneY(Row) + Rng.FRandRange(-12.f, 12.f), 38.f + Rng.FRandRange(-6.f, 10.f)), 0.28f + 0.05f * k, Mist, 0.45f + 0.05f * k, 1.9f);
		if (Fx.IsValidIndex(Fi)) Fx[Fi].Vel = FVector(120.f, 0.f, 25.f);
	}
	Sfx(ESfx::Mist, 0.8f, D.SlowSec > 0.f ? 1.15f : 1.f);
	ShotsFired++;
	BoltHits++;
}

void APrismDirector::FireBolt(int32 Row, int32 Col, const FUnitDef& D, float LobTarget, float Dir, float Offset, float DmgMult)
{
	FBolt B;
	B.Row = Row;
	B.Dir = Dir;
	B.X = Dir > 0.f ? Col + 0.8f - Offset : Col + 0.2f + Offset;
	B.Damage = D.BoltDamage * DmgMult;   // rank-up scales the bolt's direct hit and its splash alike
	B.Slow = D.SlowSec;
	B.bFreezeMeter = D.bFreezeMeter;
	B.SplashR = D.SplashRadius;
	B.SplashD = D.SplashDamage * DmgMult;
	B.ChainCount = D.ChainCount;
	B.ChainRange = D.ChainRange;
	B.ChainFalloff = D.ChainFalloff;
	B.bLobbed = D.bLobbed;
	B.Def = &D;
	B.SrcRow = Row; B.SrcCol = Col;
	B.SrcPiece = (Row >= 0 && Row < Rows && Col >= 0 && Col < PrismConst::MaxCols) ? Grid[Row][Col].Piece : nullptr;
	if (B.bLobbed)
	{
		B.StartX = Col + 0.5f;
		B.TargetX = LobTarget;
		B.Dur = 1.0f;
		B.X = B.StartX;
		B.Bounces = D.LobBounces;
		B.bBurst = D.bLobBurst;
	}
	if (B.SrcPiece && Grid[Row][Col].bHoned && PrismData::HoneTrait(Grid[Row][Col].Type) == EHoneTrait::Pierce)
	{
		// a Honed shooter: a straight bolt passes through one more foe, a lobbed shell hops once more
		if (B.bLobbed && B.SplashR > 0.f) B.SplashHops = 1;   // a splash shell bursts, then hops on and bursts again
		else if (B.bLobbed) B.Bounces += 1;
		else B.Pierce = 1;
	}
	const FVector At(B.X * Tile, LaneY(Row), B.bLobbed ? 70.f : 45.f);
	B.Piece = BuildBoltPiece(D, At);
	if (B.Piece && Dir < 0.f) B.Piece->SetActorRotation(FRotator(0.f, 180.f, 0.f));
	if (!B.bLobbed) SpawnFx(At, 0.16f, FLinearColor(1.6f, 1.8f, 1.6f, 0.8f), 0.12f, 2.2f);   // muzzle flash
	if (B.bLobbed) Sfx(ESfx::Lob, 0.8f, B.SplashR > 0.5f ? 0.85f : 1.f);
	else Sfx(ESfx::Shoot, 1.f, B.Slow > 0.f ? 1.25f : (B.SplashR > 0.f ? 0.85f : 1.f));
	Bolts.Add(B);
	ShotsFired++;
}

void APrismDirector::TickBolts(float Dt)
{
	TArray<FBolt> Burst;   // small shells spawned this frame (added after the loop)
	for (FBolt& B : Bolts)
	{
		if (B.bDead) continue;
		// credit the shooter only while that same defender still stands on its cell
		const bool bSrc = B.SrcPiece && B.SrcRow >= 0 && B.SrcRow < Rows && B.SrcCol >= 0 && B.SrcCol < PrismConst::MaxCols
			&& Grid[B.SrcRow][B.SrcCol].Piece == B.SrcPiece;
		CreditRow = bSrc ? B.SrcRow : -1; CreditCol = bSrc ? B.SrcCol : -1;
		if (B.bLobbed)
		{
			B.T += Dt;
			const float A = FMath::Clamp(B.T / B.Dur, 0.f, 1.f);
			B.X = FMath::Lerp(B.StartX, B.TargetX, A);
			const float Y = B.StartY < 0.f ? LaneY(B.Row) : FMath::Lerp(B.StartY, LaneY(B.Row), A);
			if (B.Piece) B.Piece->SetActorLocation(FVector(B.X * Tile, Y, FMath::Lerp(B.Z0, B.Z1, A) + FMath::Sin(PI * A) * B.Arc));
			if (A < 1.f) continue;

			// counter fusions: a Quakesling / Riftmortar landing jolts the burrowers around it up before it hits
			if (B.Def && (B.Def->bLobSurfaces || B.Def->RiftSec > 0.f)) LobQuake(B.Row, B.TargetX, *B.Def);

			if (B.SplashR > 0.f)
			{
				// splash shells whose shot class is not identified yet (Frostsling, Ember Mortar): estimated splash
				bool bHit = false;
				for (const FEnemy& E : Enemies)
					if (!E.bDead && !E.bUnder && EnemyCoversRow(E, B.Row) && FMath::Abs(E.X - B.TargetX) <= B.SplashR) bHit = true;
				const FLinearColor Splash = B.Slow > 0.f ? FrostColor * 2.f : (B.SplashR > 0.5f ? FLinearColor(3.f, 0.9f, 0.15f) : FLinearColor(0.55f, 0.48f, 0.4f, 0.7f));
				Blast(B.Row, B.TargetX, B.SplashR, 0, B.SplashD, 0.f, Splash, B.Slow);
				if (B.Def && B.Def->Sig == EUltSig::Emberbed)
				{
					// Cinderfall Emberbed: the impact tile burns on (a fresh shell on a burning tile renews it)
					const int32 Col = FMath::Clamp(FMath::FloorToInt(B.TargetX), 0, FieldCols - 1);
					FEmber* Old = EmberTiles.FindByPredicate([&](const FEmber& F) { return F.Row == B.Row && F.Col == Col; });
					if (Old) Old->TimeLeft = PrismConst::EmberbedSec;
					else { FEmber F; F.Row = B.Row; F.Col = Col; F.TimeLeft = PrismConst::EmberbedSec; EmberTiles.Add(F); }
				}
				if (bHit) BoltHits++;
				if (B.SplashHops > 0)
				{
					// a splash shell with a hop left (a Honed lobber) bounces on like a plain shell, the same hop shape
					const float LobLen = B.TargetX - B.StartX;
					const float HitX = B.TargetX;
					B.SplashHops--;
					B.StartX = HitX;
					B.X = HitX;
					B.TargetX = HitX + LobBounceForward / LobBounceLift * LobLen;
					B.Dur /= LobBounceLift;
					B.Arc /= LobBounceLift * LobBounceLift;
					B.Z0 = B.Z1;
					B.StartY = -1.f;
					B.T = 0.f;
					continue;
				}
				B.bDead = true;
				continue;
			}

			// a lobbed shell hurts only the enemy it lands on
			FEnemy* Target = nullptr;
			float Best = 0.f;
			for (FEnemy& E : Enemies)
			{
				if (E.bDead || !EnemyCoversRow(E, B.Row) || E.X > TargetEdgeX() + 0.3f || (B.Skip && E.Piece == B.Skip)) continue;
			if (E.bUnder) continue;   // a burrower underground is out of reach even from above
				const FEnemyDef& ED = PrismData::Enemy(E.Type);
				const float Dist = FMath::Abs(E.X - B.TargetX);
				if (Dist <= LobHitReach * ED.Scale + (ED.bWide ? 0.5f : 0.f) && (!Target || Dist < Best)) { Target = &E; Best = Dist; }
			}
			if (!Target)
			{
				SpawnFx(FVector(B.TargetX * Tile, LaneY(B.Row), B.Z1), 0.35f, FLinearColor(0.55f, 0.48f, 0.4f, 0.6f), 0.25f, 1.6f);   // dust where it lands
				B.bDead = true;
				continue;
			}
			const float HitX = Target->X;
			const FVector HitAt(HitX * Tile, LaneY(B.Row), 50.f);
			DamageEnemy(*Target, B.Damage, B.Slow, true);   // from above, so shields do not stop it
			BoltHits++;
			SpawnSparks(HitAt, B.bBurst ? FLinearColor(3.f, 0.9f, 0.15f) : FLinearColor(0.7f, 0.65f, 0.55f), B.bBurst ? 10 : 6, 200.f, 0.06f);
			Sfx(ESfx::Hit, 0.9f, B.bBurst ? 0.75f : 0.9f);

			if (B.bBurst)
			{
				// bursting shell: one shard per tile on lanes row-1..row+1 and
				// columns col-1..col+1 inside the board (centre tile included), each with damage / 3
				const int32 HitCol = FMath::Clamp(FMath::FloorToInt(HitX), 0, FieldCols - 1);
				for (int32 r = B.Row - LobBurstSpan; r <= B.Row + LobBurstSpan; ++r)
					for (int32 c = HitCol - LobBurstSpan; c <= HitCol + LobBurstSpan; ++c)
					{
						if (r < 0 || r >= Rows || c < 0 || c >= FieldCols) continue;
						FBolt S;
						S.Row = r;
						S.bLobbed = true;
						S.Def = B.Def;
						S.SrcRow = B.SrcRow; S.SrcCol = B.SrcCol; S.SrcPiece = B.SrcPiece;
						S.Damage = float(FMath::RoundToInt(B.Damage) / LobBurstDivisor);
						S.StartX = HitX;
						S.X = HitX;
						S.TargetX = c + 0.5f;
						S.StartY = LaneY(B.Row);
						S.Dur = LobBurstFlight;
						S.Z0 = 50.f; S.Z1 = 30.f; S.Arc = 110.f;
						S.Piece = B.Def ? BuildBoltPiece(*B.Def, FVector(HitX * Tile, S.StartY, S.Z0)) : nullptr;
						if (S.Piece) S.Piece->SetActorScale3D(FVector(LobBurstScale));
						Burst.Add(S);
					}
				SpawnFx(HitAt, 1.1f, FLinearColor(3.f, 0.9f, 0.15f, 0.6f), 0.35f, 1.7f);
				SpawnRing(FVector(HitAt.X, HitAt.Y, 5.f), 0.8f, FLinearColor(3.f, 0.9f, 0.15f), 0.4f, 2.4f);
				Sfx(ESfx::Lob, 0.7f, 1.3f);
			}

			if (B.Bounces > 0)
			{
				// bounce: forward speed x 0.4, fall turned to a rise / 3 -> a hop 1/3 as long and 0.4/3 as far
				const float LobLen = B.TargetX - B.StartX;
				B.Bounces--;
				B.Skip = Target->Piece;
				B.StartX = HitX;
				B.X = HitX;
				B.TargetX = HitX + LobBounceForward / LobBounceLift * LobLen;
				B.Dur /= LobBounceLift;
				B.Arc /= LobBounceLift * LobBounceLift;
				B.Z0 = B.Z1;
				B.StartY = -1.f;
				B.T = 0.f;
				continue;
			}
			B.bDead = true;
			continue;
		}

		// swept test: the bolt hits the first foe whose hit extent overlaps the stretch it flew this step,
		// so a fast bolt on a long step cannot pass through a small foe between two positions
		const float PrevX = B.X;
		B.X += BoltSpeed * Dt * B.Dir;
		const float SegLo = FMath::Min(PrevX, B.X), SegHi = FMath::Max(PrevX, B.X);
		// refractors: a straight bolt crossing the centre of a refractor's tile this step is reshaped by it.
		// Each effect lands at most once per bolt (Bent bits), and a split copy carries the split bit,
		// so a fan of bolts can never fan again however many Splitbends stand down the lane.
		for (int32 c = FMath::Max(0, FMath::FloorToInt(SegLo - 0.5f)); c <= FMath::Min(FieldCols - 1, FMath::FloorToInt(SegHi)); ++c)
		{
			const float Cc = c + 0.5f;
			if (!(B.Dir > 0.f ? (PrevX < Cc && Cc <= B.X) : (B.X <= Cc && Cc < PrevX))) continue;
			const FDefender& RD = Grid[B.Row][c];
			if (RD.Type == EUnit::None || RD.FrozenLeft > 0.f || RD.CalcifyLeft > 0.f) continue;   // a frozen or calcified refractor lets bolts through untouched
			const FUnitDef& R = PrismData::Unit(RD.Type);
			bool bBend = false;
			if (R.bBendSplit && !(B.Bent & 1))
			{
				B.Bent |= 1;
				bBend = true;
				for (int32 r = B.Row - 1; r <= B.Row + 1; r += 2)
				{
					if (r < 0 || r >= Rows) continue;
					FBolt S = B;
					S.Row = r;
					S.X = Cc;
					S.Damage = B.Damage * R.BendSplitShare;
					S.SplashD = B.SplashD * R.BendSplitShare;
					S.Skip = nullptr;
					const FVector SAt(Cc * Tile, LaneY(r), 45.f);
					S.Piece = B.Def ? BuildBoltPiece(*B.Def, SAt) : nullptr;
					if (S.Piece && B.Dir < 0.f) S.Piece->SetActorRotation(FRotator(0.f, 180.f, 0.f));
					Burst.Add(S);
				}
			}
			if (R.BendDamageMult > 0.f && !(B.Bent & 2))
			{
				B.Bent |= 2;
				bBend = true;
				B.Damage *= R.BendDamageMult;
				B.SplashD *= R.BendDamageMult;
				if (B.SplashR < R.BendBurnRadius)
				{
					B.SplashR = R.BendBurnRadius;
					B.SplashD = FMath::Max(B.SplashD, B.Damage * R.BendBurnShare);
				}
			}
			if (R.BendSlowSec > 0.f && !(B.Bent & 4))
			{
				B.Bent |= 4;
				bBend = true;
				B.Slow = FMath::Max(B.Slow, R.BendSlowSec);
			}
			if (bBend)
			{
				if (RD.Piece) RD.Piece->Flash(0.12f);
				if (B.Piece) B.Piece->Flash(0.2f);
				SpawnSparks(FVector(Cc * Tile, LaneY(B.Row), 45.f), R.Color * 2.f, 4, 140.f, 0.05f);
			}
		}
		FEnemy* Target = nullptr;
		float TargetEntry = 0.f;   // distance along the flight from PrevX to where the bolt meets Target's extent
		for (FEnemy& E : Enemies)
		{
			if (E.bDead || !EnemyCoversRow(E, B.Row) || E.X > TargetEdgeX() + 0.3f) continue;
			// a straight bolt flies past a drifter overhead and a burrower still underground
			// (a Snarebolt's bolt is the exception: it is meant to snag fliers)
			if (E.bUnder || (IsFlying(E) && !(B.Def && B.Def->bBoltGrounds))) continue;
			if (E.bSinking || IsCloaked(E)) continue;   // Phase 4: it passes through a sinking Ebbrise and a veiled Veilshade
			if (B.Skip && E.Piece == B.Skip) continue;   // a piercing bolt does not hit the foe it just passed through
			const float S = PrismData::Enemy(E.Type).Scale;
			const float Lo = E.X - 0.25f * S, Hi = E.X + 0.4f * S;
			if (SegHi < Lo || SegLo > Hi) continue;
			const float Entry = B.Dir > 0.f ? FMath::Max(0.f, Lo - PrevX) : FMath::Max(0.f, PrevX - Hi);
			// first along the path wins; foes already overlapping the start keep the old nearest-in-travel-order rule
			if (!Target || Entry < TargetEntry || (Entry == TargetEntry && (B.Dir > 0.f ? E.X < Target->X : E.X > Target->X)))
			{
				Target = &E;
				TargetEntry = Entry;
			}
		}
		if (Target)
		{
			const float HitX = Target->X;
			const FVector HitAt((HitX - 0.2f * B.Dir) * Tile, LaneY(B.Row), 45.f);
			// a Warden's shield only covers its front, so a back-bolt (Dir<0) strikes the exposed rear and pierces it
			const bool bFlank = PrismData::Enemy(Target->Type).bFlankable && B.Dir < 0.f;
			DamageEnemy(*Target, B.Damage, B.Slow, bFlank);
			if (B.Def && B.Def->bBoltGrounds && !Target->bDead && IsFlying(*Target)) GroundFlier(*Target);   // Snarebolt
			if (B.bFreezeMeter && !Target->bDead)
			{
				// freeze meter: fill it; when full (and not already frozen) freeze for 4 s,
				// empty it and raise the next threshold by 100 while it is under 1000
				Target->FreezeMeter += FreezeMeterHit;
				if (Target->FreezeMeter >= Target->FreezeNeed && Target->FreezeLeft <= 0.f)
				{
					if (Target->FreezeNeed < FreezeMeterCap) Target->FreezeNeed += FreezeMeterStep;
					Target->FreezeMeter = 0.f;
					// bosses shrug off the freeze and are chilled for 10 s instead
					if (PrismData::Enemy(Target->Type).bBoss) Target->SlowLeft = FMath::Max(Target->SlowLeft, SlowSeconds);
					else Target->FreezeLeft = FMath::Max(Target->FreezeLeft, FreezeMeterSeconds);
					SpawnSparks(FVector(HitX * Tile, LaneY(B.Row), 60.f), FrostColor * 3.f, 12, 220.f, 0.07f);
				}
			}
			BoltHits++;
			SpawnSparks(HitAt, B.Slow > 0.f ? FrostColor * 2.f : BoltColor * 2.f, 5, 170.f, 0.05f);
			Sfx(ESfx::Hit, 0.9f, B.Slow > 0.f ? 1.3f : 1.f);
			if (B.ChainCount > 0 && B.ChainFalloff > 0.f && B.ChainRange > 0.f)
			{
				// Voltstorm's chain lightning: the strike arcs cross-lane to the nearest further enemy,
				// up to ChainCount jumps, each dealing the previous hit's damage x ChainFalloff.
				// Jump from (lane, column) to (lane, column) by Euclidean distance; skip fliers and burrowers,
				// and never hit the same enemy twice. Addresses stay valid: Enemies is not resized this frame.
				TArray<const FEnemy*> Chained;
				Chained.Add(Target);
				float FromX = HitX;
				int32 FromRow = B.Row;
				float ChainDmg = B.Damage;
				for (int32 Hop = 0; Hop < B.ChainCount; ++Hop)
				{
					FEnemy* Next = nullptr;
					float Best = B.ChainRange * B.ChainRange;
					for (FEnemy& E : Enemies)
					{
						if (E.bDead || E.bUnder || E.bSinking || IsFlying(E) || Chained.Contains(&E)) continue;
						const float dx = E.X - FromX, dy = float(E.Row - FromRow);
						const float D2 = dx * dx + dy * dy;
						if (D2 <= Best) { Best = D2; Next = &E; }
					}
					if (!Next) break;
					ChainDmg *= B.ChainFalloff;
					SpawnSparks(FVector(Next->X * Tile, LaneY(Next->Row), 55.f), FLinearColor(0.5f, 0.9f, 2.2f) * 2.f, 7, 200.f, 0.06f);
					Sfx(ESfx::Hit, 0.5f, 1.5f);
					DamageEnemy(*Next, ChainDmg);
					Chained.Add(Next);
					FromX = Next->X;
					FromRow = Next->Row;
				}
			}
			if (B.SplashR > 0.f)
			{
				for (FEnemy& E : Enemies)
					if (&E != Target && !E.bDead && !E.bUnder && !IsFlying(E) && EnemyCoversRow(E, B.Row) && FMath::Abs(E.X - HitX) <= B.SplashR)
					{
						// Phase 4: splash ends a sinking Ebbrise and unveils a Veilshade
						if (E.bSinking) { E.bReviveCancelled = true; KillEnemy(E); }
						else { E.bRevealed = true; DamageEnemy(E, B.SplashD); }
					}
				SpawnFx(HitAt, 0.6f, FLinearColor(2.f, 0.9f, 0.3f, 0.7f), 0.25f, 1.7f);
			}
			if (B.Pierce > 0) { B.Pierce--; B.Skip = Target->Piece; }   // Honed: it flies on through this foe
			else B.bDead = true;
		}
		else if (B.X > BulletMaxX() || B.X < DefeatX - 0.5f) B.bDead = true;
		if (!B.bDead && B.Piece) B.Piece->SetActorLocation(FVector(B.X * Tile, LaneY(B.Row), 45.f));
	}
	CreditRow = CreditCol = -1;
	for (FBolt& B : Bolts) if (B.bDead) Dispose(B.Piece);
	Bolts.Append(Burst);
}

void APrismDirector::Blast(int32 Row, float X, float RadiusTiles, int32 RowRadius, float Damage, float Freeze, const FLinearColor& Color, float Slow)
{
	// blasts and lobs come from above or all around, so shields do not stop them
	for (FEnemy& E : Enemies)
	{
		if (E.bDead || E.bUnder) continue;   // a burrower underground is untouched by blasts
		bool bRow = false;
		for (int32 r = Row - RowRadius; r <= Row + RowRadius; ++r) bRow |= EnemyCoversRow(E, r);
		const float Extra = PrismData::Enemy(E.Type).bWide ? 0.5f : 0.f;
		if (!bRow || FMath::Abs(E.X - X) > RadiusTiles + Extra) continue;
		// board-wide freeze (sub_180488c50): bosses are only chilled for 15 s, everyone else is frozen
		const bool bChillOnly = Freeze > 0.f && RowRadius >= Rows && PrismData::Enemy(E.Type).bBoss;
		bKillFreezing = Freeze > 0.f && !bChillOnly;   // a freezing blast that kills still counts as a frozen death
		DamageEnemy(E, Damage, bChillOnly ? FMath::Max(Slow, BossChillSeconds) : Slow, true);
		bKillFreezing = false;
		if (Freeze > 0.f && !bChillOnly && !E.bDead) E.FreezeLeft = FMath::Max(E.FreezeLeft, Freeze);   // after the hit, so a Brittle Lane cannot crack the freeze it lays
	}
	const FVector At(X * Tile, LaneY(Row), 40.f);
	const float Size = FMath::Clamp(RadiusTiles * 1.4f, 0.6f, 4.f);
	SpawnFx(At, Size, FLinearColor(Color.R, Color.G, Color.B, 0.6f), 0.45f, 1.6f);
	SpawnFx(At, Size * 0.45f, FLinearColor(Color.R * 1.6f, Color.G * 1.6f, Color.B * 1.6f, 0.9f), 0.25f, 1.8f);
	SpawnRing(FVector(At.X, At.Y, 5.f), Size * 0.6f, Color, 0.5f, 2.4f);
	SpawnSparks(At, Color, FMath::Clamp(int32(8 * Size), 8, 26), 280.f + 60.f * Size, 0.08f);
	if (RadiusTiles >= 0.9f) SpawnLight(At + FVector(0, 0, 60.f), Color, FMath::Min(10.f + 6.f * RadiusTiles, 30.f), Tile * (1.2f + RadiusTiles * 1.3f), 0.4f + 0.06f * RadiusTiles);
	if (Phase != EPhase::Playing) return;
	if (Freeze > 0.f) { Sfx(ESfx::Freeze); Shake(); ScreenFlash(FLinearColor(0.6f, 0.9f, 1.f), 0.25f); }
	else if (RadiusTiles >= 1.4f)
	{
		Sfx(ESfx::Boom, 1.f, RadiusTiles > 3.f ? 0.8f : 1.f);
		Shake();
		ScreenFlash(FLinearColor(1.f, 0.75f, 0.45f), FMath::Min(0.2f + 0.08f * RadiusTiles, 0.5f));
	}
	else Sfx(ESfx::Hit, 0.9f, 0.7f);
}

void APrismDirector::FirePylon(int32 Row)
{
	if (!Pylon[Row]) return;
	Pylon[Row] = false;
	if (PylonPieces.IsValidIndex(Row) && PylonPieces[Row]) PylonPieces[Row]->SetActorHiddenInGame(true);
	// a spent ward pylon sets off down its lane
	// and clears what it runs into, instead of hitting the whole lane at once
	FSweep S;
	S.Row = Row;
	S.X = PylonX;
	S.Piece = NewPiece(FVector(PylonX * Tile, LaneY(Row), 40.f));
	S.Piece->AddPart(Assets, EShape::Cube, FVector::ZeroVector, FVector(0.5f, 0.5f, 0.5f), FLinearColor(0.4f, 1.6f, 2.0f), FRotator(45.f, 0.f, 45.f), false);
	S.Piece->AddPart(Assets, EShape::Cube, FVector(-35.f, 0.f, 0.f), FVector(0.7f, 0.12f, 0.12f), FLinearColor(0.3f, 1.2f, 1.8f), FRotator::ZeroRotator, false);
	AddLight(S.Piece, FLinearColor(0.3f, 0.8f, 1.f), 14.f, Tile * 2.2f);   // the running pylon lights up its lane
	Sweeps.Add(S);
	SpawnRing(FVector(PylonX * Tile, LaneY(Row), 5.f), 1.f, FLinearColor(0.4f, 1.4f, 2.f), 0.5f, 2.4f);
	SpawnBeam(FVector(PylonX * Tile, LaneY(Row), 0.f), FLinearColor(0.35f, 0.85f, 1.f), 7.f, 0.5f, 0.6f);
	Sfx(ESfx::Pylon);
	Shake();
	ScreenFlash(FLinearColor(0.45f, 0.85f, 1.f), 0.35f);
	Say(TEXT("A ward pylon fired!"), 1.5f, FLinearColor(0.5f, 0.9f, 1.f));
}

void APrismDirector::TickSweeps(float Dt)
{
	for (FSweep& S : Sweeps)
	{
		if (S.bDead) continue;
		S.X += PylonSweepSpeed * Dt;
		const uint32 Bit = 1u << S.Row;
		for (FEnemy& E : Enemies)
		{
			if (E.bDead || E.bUnder || (E.SweptRows & Bit) || !EnemyCoversRow(E, S.Row)) continue;
			if (E.X > S.X + 0.3f) continue;
			E.SweptRows |= Bit;
			SpawnSparks(FVector(E.X * Tile, LaneY(S.Row), 40.f), FLinearColor(0.4f, 1.4f, 2.f), 10, 300.f);
			if (PrismData::Enemy(E.Type).bBoss || PrismData::Enemy(E.Type).bMiniBoss || E.BossId >= 0) DamageEnemy(E, PylonBossDamage);
			else { E.bReviveCancelled = true; KillEnemy(E); }   // the pylon ends an Ebbrise outright
		}
		if (S.X > FieldCols + 1.f) S.bDead = true;
		else if (S.Piece)
		{
			S.Piece->SetActorLocation(FVector(S.X * Tile, LaneY(S.Row), 40.f));
			// a glittering wake behind the running pylon
			if (Rng.FRand() < 0.6f)
			{
				const int32 Fi = SpawnFx(FVector((S.X - 0.3f) * Tile, LaneY(S.Row) + Rng.FRandRange(-15.f, 15.f), 30.f + Rng.FRandRange(0.f, 20.f)), 0.1f, FLinearColor(0.4f, 1.4f, 2.f, 0.7f), 0.5f, 1.5f);
				if (Fx.IsValidIndex(Fi)) { Fx[Fi].Vel = FVector(-40.f, 0.f, 60.f); Fx[Fi].bFade = true; }
			}
		}
	}
	for (FSweep& S : Sweeps) if (S.bDead) Dispose(S.Piece);
}

void APrismDirector::TickEnemies(float Dt)
{
	struct FSummon { EEnemy T; int32 Row; float X; float SlowSec = 0.f; int32 ParentId = 0; float FromX = -1.f; };   // FromX: the sender's X, for the Reliquary crossing test
	TArray<FSummon> Summons;

	// counter fusions: Riftmortar cracks close on their own; while open they glow faintly along the lane
	for (FRift& F : Rifts)
	{
		const float Was = F.TimeLeft;
		F.TimeLeft -= Dt;
		if (FMath::FloorToInt(Was * 2.f) != FMath::FloorToInt(F.TimeLeft * 2.f) && F.TimeLeft > 0.f)
			SpawnFx(CellCenter(F.Row, F.Col, 4.f), 0.55f, FLinearColor(1.6f, 0.5f, 0.12f, 0.55f), 0.5f, 1.2f);
	}
	Rifts.RemoveAll([](const FRift& F) { return F.TimeLeft <= 0.f; });

	// Cinderfall Emberbed: every EmberbedTick a burning tile scorches each ground foe standing on it
	if (EmberTiles.Num() > 0)
	{
		CreditRow = -1; CreditCol = -1;
		for (FEmber& F : EmberTiles)
		{
			F.TimeLeft -= Dt;
			F.Tick += Dt;
			if (F.Tick < PrismConst::EmberbedTick) continue;
			F.Tick -= PrismConst::EmberbedTick;
			for (FEnemy& E : Enemies)
			{
				if (E.bDead || E.bUnder || IsFlying(E) || !EnemyCoversRow(E, F.Row) || FMath::FloorToInt(E.X) != F.Col) continue;
				DamageEnemy(E, PrismConst::EmberbedDamage, 0.f, true);
			}
			SpawnFx(CellCenter(F.Row, F.Col, 6.f), 0.6f, FLinearColor(1.8f, 0.5f, 0.1f, 0.6f), 0.45f, 1.3f);
			SpawnSparks(CellCenter(F.Row, F.Col, 10.f), FLinearColor(2.4f, 0.8f, 0.15f), 4, 120.f, 0.05f);
		}
		EmberTiles.RemoveAll([](const FEmber& F) { return F.TimeLeft <= 0.f; });
	}

	for (FEnemy& E : Enemies)
	{
		if (E.bDead) continue;
		const FEnemyDef& D = PrismData::Enemy(E.Type);
		const FDifficultyDef& Diff = ActiveDiff();
		E.Phase += Dt;

		// ---- Phase 4 foe behaviours (spec B1)
		if (E.bSinking)
		{
			// an Ebbrise sinks for ReviveDelay, then rises once where it fell with ReviveFrac of its HP
			E.SinkLeft -= Dt;
			if (E.SinkLeft <= 0.f)
			{
				if (E.bReviveCancelled) { KillEnemy(E); continue; }
				E.bSinking = false;
				E.bRevived = true;
				E.HP = FMath::Max(1.f, E.MaxHP * D.ReviveFrac);
				const FVector Up(E.X * Tile, LaneY(E.Row), 20.f);
				SpawnRing(FVector(Up.X, Up.Y, 6.f), 0.6f, FLinearColor(0.35f, 0.8f, 1.f) * 1.6f, 0.5f, 2.4f);
				SpawnFx(Up, 0.8f, FLinearColor(0.3f, 0.6f, 0.9f, 0.7f), 0.4f, 1.8f);
				Sfx(ESfx::Smash, 0.6f, 1.3f);
			}
			else
			{
				const float Sunk = 1.f - E.SinkLeft / FMath::Max(D.ReviveDelay, 0.01f);
				if (E.Piece) E.Piece->SetActorLocation(FVector(E.X * Tile, LaneY(E.Row), -0.35f * Tile * Sunk));
				continue;
			}
		}
		if (D.bChillProof) { E.SlowLeft = 0.f; E.FreezeLeft = 0.f; E.FreezeMeter = 0.f; }   // an Ashwraith: frost slides off it
		if (D.CloakUntil > 0.f && !E.bRevealed)
		{
			// a Veilshade's veil breaks for good once it comes within CloakUntil of a defender in its lane
			for (int32 c = 0; c < FieldCols && !E.bRevealed; ++c)
			{
				if (Grid[E.Row][c].Type == EUnit::None) continue;
				const float d = E.X - (c + 0.5f);
				if (d >= -0.5f && d <= D.CloakUntil) E.bRevealed = true;
			}
		}
		if (D.bHoards && !E.bEscaping && E.FreezeLeft <= 0.f && Phase == EPhase::Playing)
		{
			// a Gleamhoarder scoops resting motes up to 1.5 tiles ahead in its lane (at most 3); once it holds
			// any and nothing more is in reach, it turns for the right edge
			for (FMote& M : Motes)
			{
				if (E.Hoard >= 3) break;
				if (M.bDead || M.bFalling || M.bHopping || M.bGliding) continue;
				if (FMath::FloorToInt(M.Pos.Y / Lane) != E.Row) continue;
				const float MX = M.Pos.X / Tile;
				if (MX < E.X - 1.5f || MX > E.X + 0.3f) continue;
				E.Hoard++;
				E.HoardValue += M.Value;
				SpawnSparks(M.Pos, MoteColor * 2.f, 6, 140.f, 0.05f);
				M.bDead = true;
				Dispose(M.Piece);
			}
			if (E.Hoard > 0)
			{
				E.bEscaping = true;
				E.bBiting = false;
				if (E.Piece) E.Piece->Kick(0.8f);
			}
		}
		if (E.bEscaping)
		{
			// carrying its haul off the right edge: resolved, not a leak - it never reaches the keep
			if (E.FreezeLeft > 0.f) E.FreezeLeft -= Dt;
			else
			{
				if (E.SlowLeft > 0.f) E.SlowLeft -= Dt;
				E.X += 0.40f * (E.SlowLeft > 0.f ? SlowFactor : 1.f) * Dt;
			}
			if (E.X > FieldCols + 1.f) { E.bDead = true; Dispose(E.Piece); continue; }
			if (E.Piece)
			{
				const float Bob = FMath::Abs(FMath::Sin(E.Phase * 6.f)) * 5.f * D.Scale;
				E.Piece->SetActorLocationAndRotation(FVector(E.X * Tile, LaneY(E.Row), Bob), FRotator(0.f, 180.f, 0.f));
				E.Piece->SetBrightness(1.f + 0.25f * E.Hoard);
			}
			continue;
		}
		if (D.ShiftAtX > 0.f && !E.bShifted && E.ShiftT < 0.f && E.X <= D.ShiftAtX && E.FreezeLeft <= 0.f)
		{
			// a Skein slides once to the neighbouring lane with fewer defenders
			TArray<int32> PerRow;
			PerRow.Init(0, Rows);
			for (int32 r = 0; r < Rows; ++r)
				for (int32 c = 0; c < FieldCols; ++c)
					if (Grid[r][c].Type != EUnit::None) PerRow[r]++;
			const int32 To = SkeinPickLane(PerRow, E.Row);
			if (To < 0) E.bShifted = true;
			else { E.ShiftFrom = E.Row; E.ShiftTo = To; E.ShiftT = 0.f; E.bBiting = false; }
		}
		if (D.BraidInterval > 0.f && Rows > 1 && E.ShiftT < 0.f && !E.bUnder)
		{
			// content breadth: a Braidwalker weaves between its lane and the next on a fixed beat; a chill, a freeze
			// or a bite holds the beat, so a chilled one keeps to one lane. it reuses the Skein slide below
			if (E.BraidHome < 0 || (E.Row != E.BraidHome && E.Row != E.BraidAlt))
			{
				E.BraidHome = E.Row;
				E.BraidAlt = E.Row < Rows - 1 ? E.Row + 1 : E.Row - 1;
				E.BraidTimer = D.BraidInterval;
			}
			if (E.FreezeLeft <= 0.f && E.SlowLeft <= 0.f && !E.bBiting && E.CastLeft <= 0.f) E.BraidTimer -= Dt;
			if (E.BraidTimer <= 0.f)
			{
				E.BraidTimer = D.BraidInterval;
				E.ShiftFrom = E.Row;
				E.ShiftTo = E.Row == E.BraidHome ? E.BraidAlt : E.BraidHome;
				E.ShiftT = 0.f;
				E.bBiting = false;
				E.Weaves++;   // counted as the weave starts
			}
		}
		if (E.ShiftT >= 0.f)
		{
			// the slide takes 0.8 s; it changes lane half-way and can be hit throughout
			E.ShiftT += Dt / 0.8f;
			if (E.ShiftT >= 0.5f) E.Row = E.ShiftTo;
			const float A = FMath::Clamp(E.ShiftT, 0.f, 1.f);
			if (E.Piece) E.Piece->SetActorLocation(FVector(E.X * Tile, FMath::Lerp(LaneY(E.ShiftFrom), LaneY(E.ShiftTo), A), 0.f));
			if (E.ShiftT >= 1.f) { E.ShiftT = -1.f; E.bShifted = true; }
			else continue;
		}
		if (E.CastLeft > 0.f) E.CastLeft = FMath::Max(0.f, E.CastLeft - Dt);   // a boss winding up a rule holds still
		bool bFrozen = false;
		if (E.FreezeLeft > 0.f) { E.FreezeLeft -= Dt; bFrozen = true; }
		if (E.SlowLeft > 0.f) E.SlowLeft -= Dt;
		float Mul = E.SlowLeft > 0.f ? SlowFactor : 1.f;

		// a surge enemy whips itself into a brief self-frenzy on a timer: for a short window it
		// moves and bites markedly faster, then settles back for the next interval. the effect is
		// folded into Mul, which already scales both the walk step and the bite clock below, so it
		// mutates only this enemy's own cadence and touches no shared collision or economy state.
		// frozen time never winds the frenzy forward.
		if (D.SurgeInterval > 0.f && Phase == EPhase::Playing && !bFrozen)
		{
			if (E.SurgeLeft > 0.f)
			{
				E.SurgeLeft -= Dt;
				if (E.SurgeLeft <= 0.f) E.SurgeTimer = D.SurgeInterval;   // frenzy spent - count down to the next onset
			}
			else
			{
				E.SurgeTimer -= Dt;
				if (E.SurgeTimer <= 0.f) E.SurgeLeft = D.SurgeDuration;   // onset of a fresh frenzy
			}
		}
		if (E.SurgeLeft > 0.f && D.SurgeMult > 1.f) Mul *= D.SurgeMult;

		// a burrower tunnels under the front and only comes up once it is near the keep
		if (E.bUnder)
		{
			const float Surf = D.SurfaceX > 0.f ? D.SurfaceX : PrismConst::BurrowSurfaceX;
			if (E.X <= Surf)
			{
				E.bUnder = false;
				if (D.bWalksOutward && !E.bDazed) E.bOutward = true;   // content breadth: a Keepside Delver turns to walk outward
				const FVector Up(E.X * Tile, LaneY(E.Row), 20.f);
				SpawnFx(Up, 1.1f, FLinearColor(0.35f, 0.22f, 0.14f, 0.7f), 0.35f, 1.8f);
				SpawnSparks(Up, FLinearColor(0.4f, 0.28f, 0.18f), 14, 240.f, 0.08f);
				Sfx(ESfx::Smash, 0.7f, 0.9f);
				Shake();
			}
		}

		// dedicated archetype counters: a tether (bGroundsFliers) nets a drifter down onto the lane,
		// a tremor stake (bSurfacesBurrowers) jolts a burrower up before its usual surface line. each
		// fires once, as the enemy passes over the counter's tile, turning it into an ordinary walker the
		// counter's own body then blocks. placed before bOverhead so the change takes effect this same tick.
		if (IsFlying(E) || E.bUnder)
		{
			for (int32 r = 0; r < Rows && (IsFlying(E) || E.bUnder); ++r)
			{
				const bool bOwnLane = EnemyCoversRow(E, r);
				for (int32 c = 0; c < FieldCols; ++c)
				{
					const FDefender& Df = Grid[r][c];
					if (Df.Type == EUnit::None) continue;
					const FUnitDef& CD = PrismData::Unit(Df.Type);
					if (!CD.bGroundsFliers && !CD.bSurfacesBurrowers) continue;
					if (E.X > c + 0.9f || E.X < c - 0.1f) continue;   // enemy not over this counter's tile yet
					// a Netwall's net also spans GroundRowReach lanes either side; surfacing stays on the counter's own lane
					bool bNetReach = bOwnLane;
					for (int32 dr = 1; dr <= CD.GroundRowReach && !bNetReach; ++dr)
						bNetReach = EnemyCoversRow(E, r - dr) || EnemyCoversRow(E, r + dr);
					if (CD.bGroundsFliers && bNetReach && IsFlying(E)) GroundFlier(E);
					if (CD.bSurfacesBurrowers && bOwnLane && E.bUnder)
					{
						SurfaceBurrower(E);
						if (CD.SurfaceSlam > 0.f)
						{
							// Faultfang: the burrower comes up straight into its jaws
							DamageEnemy(E, CD.SurfaceSlam * DmgMult(Df), 0.f, true);
							if (Df.Piece) { Df.Piece->Kick(1.f); Df.Piece->Flash(0.15f); }
							SpawnRing(CellCenter(r, c, 6.f), 0.7f, CD.Accent * 1.8f, 0.4f, 2.6f);
							SpawnSparks(CellCenter(r, c, 20.f), FLinearColor(0.9f, 0.55f, 0.25f), 16, 280.f, 0.08f);
							Sfx(ESfx::Smash, 1.f, 0.75f);
						}
					}
				}
			}
		}
		// counter fusions: a burrower that tunnels onto a Riftmortar crack is forced up
		if (E.bUnder && OnRift(E.Row, E.X)) SurfaceBurrower(E);
		if (E.bDead) continue;   // a Faultfang slam can end it here

		// content batch: a Kitewing still aloft lets its rider go once it reaches DropAtX; the rider lands at DropToX
		if (D.CarryDrop != EEnemy::Count && KitewingShouldDrop(E.X, D.DropAtX, E.bDropped, IsFlying(E)) && !bFrozen)
		{
			E.bDropped = true;
			const float To = FMath::Clamp(D.DropToX, 1.f, float(FieldCols));
			Summons.Add({ D.CarryDrop, E.Row, To });
			if (E.Piece && E.ShieldPart >= 0) E.Piece->SetGroupVisible(E.ShieldPart, false);
			const FVector At(E.X * Tile, LaneY(E.Row), 90.f);
			SpawnFx(At, 0.7f, FLinearColor(0.55f, 0.4f, 0.75f, 0.7f), 0.35f, 1.6f);
			SpawnFx(FVector(To * Tile, LaneY(E.Row), 20.f), 0.8f, FLinearColor(0.35f, 0.25f, 0.45f, 0.7f), 0.4f, 1.8f);
			Sfx(ESfx::Hit, 0.6f, 1.3f);
		}

		// an enemy that floats over the board, is still underground, or is mid-vault does not engage ground defenders
		const bool bOverhead = IsFlying(E) || E.bUnder || E.bVaulting;

		// the front-most defender in reach on each lane this enemy covers
		struct FHit { int32 R; int32 C; };
		TArray<FHit, TInlineAllocator<4>> InReach;
		const float Reach = BiteReach * FMath::Max(1.f, D.Scale * 0.45f);
		if (!bOverhead)
		for (int32 r = 0; r < Rows; ++r)
		{
			if (!EnemyCoversRow(E, r)) continue;
			for (int32 k = 0; k < FieldCols; ++k)
			{
				const int32 c = E.bOutward ? k : FieldCols - 1 - k;   // the front-most defender is on the far side for a foe walking outward
				const FDefender& Df = Grid[r][c];
				if (Df.Type == EUnit::None) continue;
				const FUnitDef& UD = PrismData::Unit(Df.Type);
				if (UD.bMine && Df.bArmed) continue;
				const float d = ApproachGap(E, c + 0.5f);
				if (d >= -0.1f && d <= Reach) { InReach.Add({ r, c }); break; }
			}
		}
		const bool bWasBiting = E.bBiting;
		E.bBiting = InReach.Num() > 0;
		// the first bite lands half-way through the bite swing
		if (E.bBiting && !bWasBiting) E.BiteTimer = BiteInterval * 0.5f;

		// content batch: a Rootgnaw starts its one chew on the first defender it stops at
		if (D.ChewSec > 0.f && E.bBiting && !E.bChewed && E.ChewRow < 0)
		{
			E.ChewRow = InReach[0].R;
			E.ChewCol = InReach[0].C;
			E.ChewLeft = D.ChewSec;
		}
		// content batch: a Brinecrawler sinks the raft of the first rafted (water or flooded) defender it meets;
		// a Tethervine on that tile or beside it in the row holds the raft up
		if (D.RaftSinkFrac > 0.f && !E.bSankRaft && InReach.Num() > 0)
		{
			const FHit H = InReach[0];
			FDefender& Df = Grid[H.R][H.C];
			if (IsFlooded(H.R, H.C) && !Df.bRaftSunk)
			{
				E.bSankRaft = true;
				bool bTether = false;
				for (int32 dc = -1; dc <= 1 && !bTether; ++dc)
				{
					const int32 c = H.C + dc;
					if (c < 0 || c >= FieldCols || Grid[H.R][c].Type == EUnit::None) continue;
					bTether = PrismData::Unit(Grid[H.R][c].Type).bGroundsFliers;
				}
				const float Sink = BrinecrawlerSinkDamage(MaxHP(Df), D.RaftSinkFrac, bTether);
				if (Sink > 0.f)
				{
					Df.bRaftSunk = true;
					Df.HP -= Sink;
					if (Df.Piece) Df.Piece->Flash(0.12f);
					SpawnRing(CellCenter(H.R, H.C, 6.f), 0.6f, FLinearColor(0.3f, 0.6f, 0.85f) * 1.4f, 0.5f, 2.6f);
					SpawnSparks(CellCenter(H.R, H.C, 12.f), FLinearColor(0.45f, 0.7f, 0.9f), 16, 220.f, 0.07f);
					Sfx(ESfx::Smash, 0.7f, 0.75f);
					if (Df.HP <= 0.f) { RemoveUnit(H.R, H.C); E.bBiting = false; }
				}
				else
				{
					SpawnFx(CellCenter(H.R, H.C, 20.f), 0.6f, FLinearColor(0.3f, 1.0f, 0.5f, 0.7f), 0.3f, 1.5f);   // the vine holds
					Sfx(ESfx::Hit, 0.5f, 0.9f);
				}
			}
		}

		// content breadth: a Ferrier tries once, on the first defender it reaches, to set it one tile back; if it
		// can, it walks on after it, and if not (a wall, a filled tile behind) it simply bites
		if (D.FerryMaxHP > 0.f && E.bBiting && !E.bFerried)
		{
			E.bFerried = true;
			if (FerryBack(InReach[0].R, InReach[0].C, D.FerryMaxHP))
			{
				E.bBiting = false;
				if (E.Piece) E.Piece->Kick(0.8f);
			}
		}
		// content breadth: the weave-breakers each act once, on the first defender they reach that their act fits,
		// and telegraph it as a channel the player can answer (kill it, or let the defender go and so lapse it)
		if (E.bBiting && !E.bWeaveSpent && E.WeaveRow < 0 && !bFrozen)
		{
			const FHit H = InReach[0];
			const FDefender& Df = Grid[H.R][H.C];
			const FVector Over = CellCenter(H.R, H.C, 120.f);
			if (D.UnweaveSec > 0.f && PrismData::UnweaveInput(Df.Type) != EUnit::None)
			{
				// Unweaver: only a fusion is worth picking at; a base card is simply bitten while it looks on
				E.WeaveRow = H.R; E.WeaveCol = H.C; E.WeaveType = Df.Type;
				E.UnweaveLeft = D.UnweaveSec; E.WeaveFxT = 0.f;
				Pop(Over, TEXT("Unweaving"), FLinearColor(1.f, 0.78f, 0.45f), 0.85f);
				Sfx(ESfx::Hit, 0.5f, 0.7f);
			}
			else if (D.LeechSec > 0.f)
			{
				// Facetleech: latches onto whatever it bites first
				E.WeaveRow = H.R; E.WeaveCol = H.C; E.WeaveType = Df.Type;
				E.LeechLeft = D.LeechSec; E.WeaveFxT = 0.f;
				Pop(Over, TEXT("Latched"), FLinearColor(0.6f, 1.f, 0.85f), 0.85f);
				Sfx(ESfx::Bite, 0.5f, 0.8f);
			}
			else if (D.ShuntSec > 0.f)
			{
				// Shuntcaller: swap with a held tile in a neighbouring lane if it can, else with an empty one; with
				// neither (an edge lane, mines, seals) it spends its call and only bites
				int32 Pick = -1;
				for (int32 Pass = 0; Pass < 2 && Pick < 0; ++Pass)
					for (const int32 r : { H.R - 1, H.R + 1 })
						if (Pick < 0 && r >= 0 && r < Rows && (Grid[r][H.C].Type != EUnit::None) == (Pass == 0) && CanShunt(H.R, H.C, r)) Pick = r;
				if (Pick < 0) E.bWeaveSpent = true;
				else
				{
					E.WeaveRow = H.R; E.WeaveCol = H.C; E.WeaveType = Df.Type; E.ShuntToRow = Pick;
					E.ShuntLeft = D.ShuntSec; E.WeaveFxT = 0.f;
					Pop(Over, TEXT("Shunt call"), FLinearColor(0.55f, 0.75f, 1.f), 0.85f);
					Sfx(ESfx::Horn, 0.4f, 1.3f);
				}
			}
		}
		// a vaulter hops the first defender that blocks it, once, then walks the rest of the way
		if (D.bVaults && !E.bVaulted && !E.bVaulting && E.bBiting)
		{
			E.bVaulting = true;
			E.bBiting = false;
			E.VaultT = 0.f;
			E.VaultFromX = E.X;
			E.VaultToX = FMath::Max(E.X - PrismConst::VaultLand, DefeatX);
			Sfx(ESfx::Bite, 0.4f, 1.4f);
		}

		if (!bFrozen)
		{
			if (E.bVaulting)
			{
				// glide along the hop; land past the defender, then never vault again
				E.VaultT += Dt * Mul / PrismConst::VaultSeconds;
				E.X = FMath::Lerp(E.VaultFromX, E.VaultToX, FMath::Clamp(E.VaultT, 0.f, 1.f));
				if (E.VaultT >= 1.f) { E.X = E.VaultToX; E.bVaulting = false; E.bVaulted = true; }
			}
			else if (E.bBiting)
			{
				if (D.SmashDamage > 0.f)
				{
					E.SmashTimer -= Dt * Mul;
					if (E.SmashTimer <= 0.f)
					{
						E.SmashTimer = D.SmashInterval;
						for (const FHit& H : InReach)
						{
							FDefender& Df = Grid[H.R][H.C];
							Df.HP -= WardshareHit(H.R, H.C, D.SmashDamage);
							SpawnFx(CellCenter(H.R, H.C, 20.f), 0.9f, FLinearColor(0.5f, 0.1f, 0.3f), 0.3f, 1.4f);
							SpawnSparks(CellCenter(H.R, H.C, 8.f), FLinearColor(0.45f, 0.35f, 0.3f), 10, 260.f, 0.08f);
							Sfx(ESfx::Smash, 1.f, 1.f / FMath::Max(0.8f, FMath::Sqrt(D.Scale * 0.6f)));
							Shake();
							if (Df.HP <= 0.f) RemoveUnit(H.R, H.C);
						}
					}
				}
				else
				{
					const FHit H = InReach[0];
					FDefender& Df = Grid[H.R][H.C];
					const FUnitDef& UD = PrismData::Unit(Df.Type);
					// whole bites, each worth the full attack damage
					E.BiteTimer -= Dt * Mul;
					if (E.BiteTimer <= 0.f)
					{
						E.BiteTimer += BiteInterval;
						const float Bite = FMath::TruncToFloat(D.BiteDps * (1.f + D.LeechBitePerTier * float(E.LeechTier)));   // a Facetleech bites deeper for the tier it took
						Df.HP -= WardshareHit(H.R, H.C, Bite);
						if (Df.bHoned && PrismData::HoneTrait(Df.Type) == EHoneTrait::Reflect) DamageEnemy(E, Bite * PrismConst::HonedReflect);   // a Honed wall bites back
						if (D.CalcifySec > 0.f && Df.CalcifyCd <= 0.f)
						{
							// a Stillcrust bite turns the defender to stone for CalcifySec (at most once per CalcifyInterval)
							Df.CalcifyLeft = D.CalcifySec;
							Df.CalcifyCd = D.CalcifyInterval;
							if (Df.Piece) { Df.Piece->SetBrightness(0.45f); Df.Piece->SetRate(0.2f); }
							SpawnSparks(CellCenter(H.R, H.C, 30.f), FLinearColor(0.55f, 0.55f, 0.55f), 8, 160.f, 0.06f);
						}
						if (Df.Piece) Df.Piece->Flash(0.05f);
						if (LastBiteSfx <= 0.f) { Sfx(ESfx::Bite, 0.5f); LastBiteSfx = 0.12f; }
						// Hoarlight: a foe that bites it freezes solid (FreezeSec on a slow-biters unit never belongs to a mine or bomb)
						if (UD.FreezeSec > 0.f && UD.bSlowBiters && !UD.bMine && !UD.bBomb && !PrismData::Enemy(E.Type).bBoss)
							E.FreezeLeft = FMath::Max(E.FreezeLeft, UD.FreezeSec);
					}
					if (UD.ContactDps > 0.f) DamageEnemy(E, UD.ContactDps * DmgMult(Df) * Dt);
					if (UD.bSlowBiters) E.SlowLeft = FMath::Max(E.SlowLeft, 1.f);
					if (Df.HP <= 0.f) RemoveUnit(H.R, H.C);
				}
			}
			else
			{
				// a vaulter closes faster until it has spent its hop (VaultSpeed), then settles to Speed
				float Walk = E.bRage && D.RageSpeed > 0.f ? D.RageSpeed : D.Speed;
				if (D.bVaults && !E.bVaulted && D.VaultSpeed > 0.f) Walk = D.VaultSpeed;
				// content batch: a Slingwretch holds at its stop line while its lane has a defender, lobbing a clot
				// at the rearmost one every LobInterval; with the lane empty it walks on
				bool bHold = false;
				if (D.LobStopX > 0.f && !bOverhead && E.X <= FMath::Min(D.LobStopX, FieldCols - 0.5f))
				{
					TArray<int32> Occ;
					for (int32 c = 0; c < FieldCols; ++c)
					{
						const FDefender& Df = Grid[E.Row][c];
						if (Df.Type == EUnit::None) continue;
						if (PrismData::Unit(Df.Type).bMine && Df.bArmed) continue;   // a buried mine is out of its sight
						if (c + 0.5f <= E.X) Occ.Add(c);
					}
					const int32 TC = SlingwretchTarget(Occ);
					if (TC >= 0)
					{
						bHold = true;
						E.LobTimer -= Dt * Mul;
						if (E.LobTimer <= 0.f)
						{
							E.LobTimer = D.LobInterval;
							FDefender& Df = Grid[E.Row][TC];
							Df.HP -= WardshareHit(E.Row, TC, D.LobDamage);
							if (Df.Piece) Df.Piece->Flash(0.08f);
							if (E.Piece) E.Piece->Kick(0.6f);
							SpawnFx(CellCenter(E.Row, TC, 30.f), 0.8f, FLinearColor(0.35f, 0.2f, 0.4f, 0.8f), 0.35f, 1.6f);
							SpawnSparks(CellCenter(E.Row, TC, 14.f), FLinearColor(0.4f, 0.25f, 0.45f), 10, 200.f, 0.07f);
							Sfx(ESfx::Smash, 0.55f, 1.2f);
							if (Df.HP <= 0.f) RemoveUnit(E.Row, TC);
						}
					}
				}
				// content breadth: a Gulfskipper skims a broken causeway column; a Slagmite a vent flare drove on hurries
				if (D.GapSpeedMult != 1.f && IsBrokenCol(FMath::FloorToInt(E.X))) Walk *= D.GapSpeedMult;
				if (E.VentHasteLeft > 0.f) Walk *= VentHasteMult;
				const float Step = Walk * Mul * Diff.SpeedMult * E.SpeedMult * Dt;
				if (E.CastLeft <= 0.f && !bHold) E.X += E.bOutward ? Step : -Step;
				// content breadth: a Keepside Delver that walks out to the spawn edge turns back for the keep
				if (E.bOutward && E.X >= FieldCols - 0.5f) E.bOutward = false;
			}
			// content breadth: a weave-breaker's channel runs down while it keeps biting the same defender; if the
			// defender is gone, changed, or the foe moved off it, the channel lapses and it may try again later
			if (E.WeaveRow >= 0 && E.WeaveCol >= 0)
			{
				const int32 WR = E.WeaveRow, WC = E.WeaveCol;
				bool bOnIt = false;
				for (const FHit& H : InReach) bOnIt |= (H.R == WR && H.C == WC);
				if (!bOnIt || Grid[WR][WC].Type != E.WeaveType)
				{
					E.WeaveRow = E.WeaveCol = -1; E.WeaveType = EUnit::None; E.ShuntToRow = -1;
					E.UnweaveLeft = E.LeechLeft = E.ShuntLeft = 0.f;
				}
				else
				{
					const float Left = FMath::Max3(E.UnweaveLeft, E.LeechLeft, E.ShuntLeft) - Dt * Mul;
					E.WeaveFxT -= Dt;
					if (E.WeaveFxT <= 0.f && Left > 0.f)
					{
						// the telegraph: a pulse on the tile (and on the far tile for a shunt) every 0.4 s
						E.WeaveFxT = 0.4f;
						const FLinearColor C = E.UnweaveLeft > 0.f ? FLinearColor(1.f, 0.75f, 0.4f)
							: (E.LeechLeft > 0.f ? FLinearColor(0.55f, 1.f, 0.8f) : FLinearColor(0.5f, 0.7f, 1.f));
						SpawnRing(CellCenter(WR, WC, 6.f), 0.55f, C * 1.5f, 0.4f, 1.8f);
						if (E.ShuntToRow >= 0) SpawnRing(CellCenter(E.ShuntToRow, WC, 6.f), 0.55f, C * 1.5f, 0.4f, 1.8f);
						if (E.LeechLeft > 0.f) SpawnSparks(CellCenter(WR, WC, 40.f), C, 4, 120.f, 0.05f);
						else SpawnSparks(CellCenter(WR, WC, 60.f), C, 3, 90.f, 0.05f);
						if (E.Piece) E.Piece->Flash(0.05f);
					}
					if (E.UnweaveLeft > 0.f) E.UnweaveLeft = FMath::Max(0.f, Left);
					if (E.LeechLeft > 0.f) E.LeechLeft = FMath::Max(0.f, Left);
					if (E.ShuntLeft > 0.f) E.ShuntLeft = FMath::Max(0.f, Left);
					if (Left <= 0.f)
					{
						E.WeaveRow = E.WeaveCol = -1;
						E.bWeaveSpent = true;
						if (D.UnweaveSec > 0.f) UnweaveDefender(WR, WC);
						else if (D.LeechSec > 0.f)
						{
							// takes on the bitten defender's tier: tougher (by LeechPerTier a tier, in proportion to its
							// health left) and a deeper bite (LeechBitePerTier a tier, see the bite below)
							E.LeechTier = FMath::Clamp(PrismData::Tier(E.WeaveType), 0, 3);
							if (E.LeechTier > 0)
							{
								const float Grow = 1.f + D.LeechPerTier * float(E.LeechTier);
								E.MaxHP *= Grow; E.HP *= Grow;
								if (E.Piece) { E.Piece->SetBaseScale(FVector(D.Scale * (1.f + 0.1f * float(E.LeechTier)))); E.Piece->Kick(1.f); }
								SpawnRing(FVector(E.X * Tile, LaneY(E.Row), 10.f), 0.8f, FLinearColor(0.55f, 1.f, 0.8f) * 1.8f, 0.5f, 2.2f);
								Pop(FVector(E.X * Tile, LaneY(E.Row), 150.f), FString::Printf(TEXT("Tier %d taken"), E.LeechTier), FLinearColor(0.6f, 1.f, 0.85f), 0.85f);
								Sfx(ESfx::Fuse, 0.5f, 0.7f);
							}
							else Pop(FVector(E.X * Tile, LaneY(E.Row), 150.f), TEXT("Nothing to take"), FLinearColor(0.6f, 0.7f, 0.65f), 0.75f);
						}
						else if (D.ShuntSec > 0.f)
						{
							const int32 TR = E.ShuntToRow;
							E.ShuntToRow = -1;
							if (ShuntSwap(WR, WC, TR))
							{
								if (Grid[WR][WC].Type == EUnit::None) E.bBiting = false;
								if (E.Piece) E.Piece->Kick(0.8f);
							}
						}
						E.WeaveType = EUnit::None;
					}
				}
			}
			// content batch: a Rootgnaw that outlasts its chew seals the chewed tile for SealSec
			if (E.ChewLeft > 0.f)
			{
				E.ChewLeft -= Dt * Mul;
				if (E.ChewLeft <= 0.f)
				{
					E.ChewLeft = 0.f;
					E.bChewed = true;
					if (E.ChewRow >= 0 && E.ChewCol >= 0 && !HasRule(EBoardRule::Seal, E.ChewRow, E.ChewCol))
					{
						FRuleTile T; T.Rule = EBoardRule::Seal; T.Row = E.ChewRow; T.Col = E.ChewCol;
						T.TimeLeft = D.SealSec; T.Telegraph = 0.f; T.Owner = RootgnawSealOwner;
						BoardRules.Add(T);
						SpawnRing(CellCenter(E.ChewRow, E.ChewCol, 6.f), 0.55f, FLinearColor(0.5f, 0.35f, 0.2f) * 1.4f, 0.5f, 2.4f);
						SpawnSparks(CellCenter(E.ChewRow, E.ChewCol, 10.f), FLinearColor(0.45f, 0.32f, 0.2f), 12, 200.f, 0.07f);
						Sfx(ESfx::Bite, 0.6f, 0.7f);
					}
				}
			}
			if (D.SummonInterval > 0.f)
			{
				E.SummonTimer -= Dt;
				if (E.SummonTimer <= 0.f)
				{
					E.SummonTimer = D.SummonInterval;
					if (D.SummonCap > 0)
					{
						// Phase 4: a Broodmire lays one of its brood just behind it, while fewer than SummonCap live
						int32 Alive = 0;
						for (const FEnemy& O : Enemies) if (!O.bDead && O.ParentId == E.FoeId) ++Alive;
						for (const FSummon& Q : Summons) if (Q.ParentId == E.FoeId) ++Alive;
						if (Alive < D.SummonCap) Summons.Add({ D.SummonInto, E.Row, E.X + 0.6f, 0.f, E.FoeId });
					}
					else if (D.bMiniBoss) Summons.Add({ D.SummonInto, E.Row, E.X - 1.f, 0.f, 0, E.X });   // a Gloomwright sends one Veilshade ahead
					else for (int32 k = 0; k < 2; ++k) Summons.Add({ EEnemy::Murkling, (bDailyRun ? DailyRng : Rng).RandRange(0, Rows - 1), FMath::Min(E.X - 1.0f, 9.0f) });
				}
			}
			// a chanter mends nearby allies in a timed pulse: it restores HP (never its own) to every living
			// ally within HealRadius ahead/behind and one lane either side, capped at that ally's full health.
			// healing only touches HP, so iterating the array here never adds or removes - no reallocation.
			if (D.HealDps > 0.f)
			{
				E.HealTimer -= Dt;
				if (E.HealTimer <= 0.f)
				{
					const float HealInterval = 0.7f;
					E.HealTimer = HealInterval;
					const float Heal = D.HealDps * HealInterval;
					bool bMended = false;
					for (FEnemy& O : Enemies)
					{
						if (&O == &E || O.bDead || O.bUnder) continue;
						if (FMath::Abs(O.Row - E.Row) > 1) continue;
						if (FMath::Abs(O.X - E.X) > D.HealRadius) continue;
						const float Full = O.BossId >= 0 ? O.MaxHP : PrismData::Enemy(O.Type).HP * Diff.HPMult;
						if (O.HP >= Full) continue;
						O.HP = FMath::Min(Full, O.HP + Heal);
						SpawnFx(FVector(O.X * Tile, LaneY(O.Row), 34.f), 0.45f, FLinearColor(0.55f, 1.f, 0.72f), 0.5f, 1.7f);  // a mending glow on the healed ally
						bMended = true;
					}
					if (bMended)
					{
						SpawnRing(FVector(E.X * Tile, LaneY(E.Row), 18.f), 0.55f, FLinearColor(0.72f, 1.f, 0.82f), 0.55f, 3.6f);  // the aura ripples out from the chanter
						if (LastBiteSfx <= 0.f) { Sfx(ESfx::Collect, 0.3f, 1.5f); }
					}
				}
			}
			// a siphon bleeds the player's glow reserve in a timed pulse while it is on the field: it taxes the
				// economy rather than a defender, so leaving one alive is expensive. drains only what you have (clamped at 0).
				// on a belt run there is no glow to leech: it steals the newest belt card every 6 s instead,
				// and carries it until it dies (KillEnemy hands it back if a slot is free)
				if (D.DrainDps > 0.f && bBelt && Phase == EPhase::Playing && E.X < TargetEdgeX())
				{
					E.StealTimer -= Dt;
					if (E.StealTimer <= 0.f)
					{
						E.StealTimer = 6.f;
						if (Belt.Num() > 0)
						{
							const int32 Slot = Belt.Num() - 1;
							E.Stolen.Add(Belt[Slot].Card);
							Belt.RemoveAt(Slot);
							if (SelectedBelt == Slot) SelectedBelt = -1;
							const FVector At(E.X * Tile, LaneY(E.Row), 46.f);
							FBeltTheft Th; Th.Slot = Slot; Th.To = At;
							BeltThefts.Add(Th);
							SpawnFx(At, 0.55f, FLinearColor(0.75f, 0.3f, 1.4f), 0.5f, 1.8f);
							SpawnRing(FVector(At.X, At.Y, 16.f), 0.55f, FLinearColor(0.7f, 0.3f, 1.2f), 0.5f, 3.f);
							Say(TEXT("A Siphon stole a belt card - break it to get it back"), 1.8f, FLinearColor(0.8f, 0.55f, 1.f));
							Sfx(ESfx::Error, 0.3f, 0.7f);
						}
					}
				}
				else if (D.DrainDps > 0.f && Phase == EPhase::Playing && Glow > 0.f && E.X < TargetEdgeX())
				{
					E.DrainTimer -= Dt;
					if (E.DrainTimer <= 0.f)
					{
						const float DrainInterval = 0.6f;
						E.DrainTimer = DrainInterval;
						const float Drained = FMath::Min(Glow, D.DrainDps * DrainInterval);
						if (Drained > 0.f)
						{
							Glow -= Drained;
							// a leeched mote winks out over the siphon and a dim amber ring marks the theft
							SpawnFx(FVector(E.X * Tile, LaneY(E.Row), 46.f), 0.5f, FLinearColor(1.f, 0.85f, 0.35f), 0.5f, 1.6f);
							SpawnRing(FVector(E.X * Tile, LaneY(E.Row), 16.f), 0.5f, FLinearColor(0.95f, 0.8f, 0.3f), 0.5f, 3.2f);
							if (LastBiteSfx <= 0.f) { Sfx(ESfx::Error, 0.2f, 0.8f); }
						}
					}
				}
				// a hurt Brute flings the Imp riding on its back far ahead
			if (D.bThrowsImp && !E.bThrew && E.HP < E.MaxHP * 0.5f && E.X > 2.f)
			{
				E.bThrew = true;
				// a slowed Brute passes its chill on: the thrown imp starts slowed for 15 s
				Summons.Add({ EEnemy::Imp, E.Row, FMath::Max(E.X - 3.f, 1.f), E.SlowLeft > 0.f ? PrismConst::ThrownImpSlowSeconds : 0.f, 0, E.X });
				if (E.Piece) E.Piece->Kick(1.f);
				// the imp riding on its back is the one thrown
				if (E.Piece && E.ShieldPart >= 0 && D.Shield <= 0.f) E.Piece->SetGroupVisible(E.ShieldPart, false);
			}
		}
		if (E.bDead) continue;

		// content breadth: level objectives a foe can break - reaching the pylons (Unbroken Keep) or the Reliquary
		if (Phase == EPhase::Playing)
			if (const FLevelDef* G = GoalLevel())
			{
				if (G->Goal == ELevelGoal::Keep && E.X <= PylonX + 0.2f)
					FailGoal(FString::Printf(TEXT("%s reached the pylons in lane %d"), *PrismData::Enemy(E.Type).Name, E.Row + 1), E.Row, E.Type);
				else if (G->Goal == ELevelGoal::Reliquary && E.Row == G->GoalTile.X && !IsFlying(E) && !E.bUnder && !E.bOutward
					&& ReliquaryCrossed(E.RelicX < E.X ? E.X : E.RelicX, E.X, float(G->GoalTile.Y)))   // only a move toward the Keep can cross: a shove back out is checked where it lands
					FailGoal(FString::Printf(TEXT("%s reached the Reliquary in lane %d"), *PrismData::Enemy(E.Type).Name, E.Row + 1), E.Row, E.Type);
			}
		E.RelicX = E.X;   // kept every frame (aloft and tunnelling too), so a body that lands or surfaces past the tile is not counted
		if (E.X <= PylonX) LanesBreached |= (uint8)(1u << E.Row);
		if (E.X <= PylonX + 0.2f && Pylon[E.Row]) FirePylon(E.Row);
		if (E.bDead) continue;
		if (E.X < DefeatX && Phase == EPhase::Playing)
		{
			Phase = EPhase::Lost;
			LossRow = E.Row; LossFoe = E.Type; LossWave = Wave;   // the defeat debrief names what broke through
			if (Mode == EMode::Endless) BestEndless = FMath::Max(BestEndless, Wave - 1);
			Say(TEXT("The Murk took the Keep"), 9999.f, FLinearColor(1.f, 0.45f, 0.45f), 2);
		}

		if (E.Piece)
		{
			const float Bob = (!bFrozen && !E.bBiting) ? FMath::Abs(FMath::Sin(E.Phase * 6.f)) * 5.f * D.Scale : 0.f;
			const float Lean = (E.bBiting || E.CastLeft > 0.f) && !bFrozen ? FMath::Sin(E.Phase * 10.f) * 8.f : 0.f;
			// vertical offset by archetype: a drifter floats, a mid-vault hop arcs up, a burrower sinks below the lane
			float ZOff = 0.f;
			if (IsFlying(E)) ZOff += PrismConst::FlyHeight * Tile;
			if (E.bVaulting) ZOff += FMath::Sin(PI * FMath::Clamp(E.VaultT, 0.f, 1.f)) * PrismConst::VaultArc * Tile;
			if (E.bUnder) ZOff -= PrismConst::BurrowDepth * Tile;
			E.Piece->SetActorLocationAndRotation(FVector(E.X * Tile, LaneY(E.Row), Bob + ZOff), FRotator(Lean, E.bOutward ? 180.f : 0.f, 0.f));
			// a surging enemy flares molten-bright and animates hot while its self-frenzy lasts - the visual tell for the speed/bite spike
			E.Piece->SetBrightness(bFrozen ? 2.2f : (E.CastLeft > 0.f ? 1.9f : (E.SlowLeft > 0.f ? 1.5f : (E.SurgeLeft > 0.f ? 2.4f : 1.f))));
			E.Piece->SetRate(bFrozen ? 0.f : ((E.bBiting || E.CastLeft > 0.f) ? 1.8f : (E.SurgeLeft > 0.f ? 2.2f : (E.bRage ? 1.7f : 1.f))) * (E.SlowLeft > 0.f ? 0.5f : 1.f));
			// Phase 4: a veiled Veilshade is a dim, see-through shape until something breaks its veil
			if (IsCloaked(E)) { E.Piece->SetBrightness(0.35f); E.Piece->SetFade(0.35f); }
			else if (D.CloakUntil > 0.f) E.Piece->SetFade(1.f);
		}
	}
	for (const FSummon& S : Summons) { FEnemy& C = SpawnEnemy(S.T, S.Row, FMath::Max(S.X, 1.f)); C.SlowLeft = S.SlowSec; C.ParentId = S.ParentId; if (S.FromX >= 0.f) C.RelicX = S.FromX; }
	// spawn any death-split children queued during this frame's damage/kills, now that the
	// enemy loop has finished and growing Enemies can invalidate no live reference
	for (const FSplitSpawn& S : SplitQueue) { FEnemy& C = SpawnEnemy(S.Type, S.Row, S.X); C.Phase = Rng.FRand() * 3.f; }
	SplitQueue.Reset();
}

void APrismDirector::SpawnMote(const FVector& At, int32 Value, bool bFromSky)
{
	FMote M;
	M.Pos = At;
	M.Value = Value;
	M.bFalling = bFromSky;
	M.RestZ = At.Z;
	if (!bFromSky)
	{
		// hop out and land MoteHopDrop below the start (height on this 3D board)
		M.bHopping = true;
		M.Pos.Z = At.Z + MoteHopDrop * Tile;
		M.Vel = FVector(Rng.FRandRange(-MoteHopSide, MoteHopSide) * Tile, 0.f, MoteHopUp * Tile);
	}
	else M.RestZ = 40.f;
	M.Piece = BuildMotePiece(At, Value);
	Motes.Add(M);
	if (!bFromSky) SpawnSparks(At, MoteColor * 2.f, 6, 140.f, 0.05f);
	if (Phase == EPhase::Playing) Sfx(bFromSky ? ESfx::SkyMote : ESfx::Collect, bFromSky ? 0.7f : 0.25f, bFromSky ? 1.f : 1.5f);
}

void APrismDirector::TickMotes(float Dt)
{
	for (FMote& M : Motes)
	{
		if (M.bDead) continue;
		M.Age += Dt;
		if (M.bFalling)
		{
			M.Pos.Z -= 140.f * Dt;
			if (M.Pos.Z <= M.RestZ) { M.Pos.Z = M.RestZ; M.bFalling = false; }
		}
		else if (M.bHopping)
		{
			M.Vel.Z -= MoteGravity * Tile * Dt;
			M.Pos += M.Vel * Dt;
			if (M.Vel.Z < 0.f && M.Pos.Z <= M.RestZ) { M.Pos.Z = M.RestZ; M.bHopping = false; }
		}
		else if (M.bGliding)
		{
			// glide to the glow counter: pos = lerp(pos, target, clamp01(dt * 5)), collected within 1 unit
			FVector Target;
			if (!GlowCounterWorld(Target)) { CollectMote(M); continue; }
			M.Pos = FMath::Lerp(M.Pos, Target, FMath::Clamp(Dt * MoteGlideRate, 0.f, 1.f));
			if (FVector::Dist(M.Pos, Target) <= MoteArrive * Tile) { CollectMote(M); continue; }
		}
		else if (bAutoCollect && !bAutomated) M.bGliding = true;   // motes never fade; auto glow takes them as soon as they land
		if (M.Piece)
		{
			const bool bStill = !M.bFalling && !M.bHopping && !M.bGliding;
			const float Bob = bStill ? FMath::Sin(M.Age * 4.f) * 4.f : 0.f;
			M.Piece->SetActorLocation(M.Pos + FVector(0, 0, Bob));
		}
	}
}

int32 APrismDirector::SpawnFx(const FVector& At, float Size, const FLinearColor& Color, float Life, float Grow)
{
	FFx F;
	F.Piece = NewPiece(At);
	if (!F.Piece) return INDEX_NONE;
	// a soft see-through puff with a brighter core
	const float Alpha = Color.A < 0.99f ? Color.A : 0.6f;
	F.Piece->AddPart(Assets, EShape::Sphere, FVector::ZeroVector, FVector(Size), FLinearColor(Color.R, Color.G, Color.B, Alpha), FRotator::ZeroRotator, false, EMat::Ghost);
	F.Piece->AddPart(Assets, EShape::Sphere, FVector::ZeroVector, FVector(Size * 0.5f), FLinearColor(Color.R, Color.G, Color.B, FMath::Min(1.f, Alpha + 0.3f)), FRotator::ZeroRotator, false, EMat::Ghost);
	F.Life = Life; F.MaxLife = Life; F.Scale0 = FVector(1.f); F.Grow = Grow; F.bFade = true;
	return Fx.Add(F);
}

void APrismDirector::SpawnSparks(const FVector& At, const FLinearColor& Color, int32 Count, float Speed, float Size)
{
	if (Fx.Num() > 600) return;   // keep big fights smooth
	const FLinearColor C(FMath::Max(Color.R, 0.05f) * 1.5f, FMath::Max(Color.G, 0.05f) * 1.5f, FMath::Max(Color.B, 0.05f) * 1.5f);
	for (int32 k = 0; k < Count; ++k)
	{
		FFx F;
		F.Piece = NewPiece(At);
		if (!F.Piece) continue;
		const float Sz = Size * Rng.FRandRange(0.6f, 1.3f);
		F.Piece->AddPart(Assets, k % 3 == 0 ? EShape::Gem : EShape::Sphere, FVector::ZeroVector, FVector(Sz), C, FRotator(Rng.FRandRange(0.f, 90.f), Rng.FRandRange(0.f, 360.f), 0.f), false, EMat::Glow);
		const FVector Dir = FVector(Rng.FRandRange(-1.f, 1.f), Rng.FRandRange(-1.f, 1.f), Rng.FRandRange(0.35f, 1.2f)).GetSafeNormal();
		F.Vel = Dir * Speed * Rng.FRandRange(0.55f, 1.1f);
		F.Gravity = 900.f;
		F.Life = F.MaxLife = Rng.FRandRange(0.35f, 0.7f);
		F.Grow = 0.15f;
		Fx.Add(F);
	}
}

void APrismDirector::SpawnRing(const FVector& At, float Size, const FLinearColor& Color, float Life, float Grow)
{
	FFx F;
	F.Piece = NewPiece(At);
	if (!F.Piece) return;
	F.Piece->AddPart(Assets, EShape::Ring, FVector::ZeroVector, FVector(Size, Size, Size * 2.f), FLinearColor(Color.R, Color.G, Color.B, 0.8f), FRotator::ZeroRotator, false, EMat::Ghost);
	F.Life = Life; F.MaxLife = Life; F.Scale0 = FVector(1.f); F.Grow = Grow; F.bFade = true;
	Fx.Add(F);
}

UPointLightComponent* APrismDirector::AddLight(APrismPiece* P, const FLinearColor& Color, float Intensity, float Radius)
{
	if (!P || !P->GetRootComponent()) return nullptr;
	UPointLightComponent* L = NewObject<UPointLightComponent>(P);
	L->SetMobility(EComponentMobility::Movable);
	L->SetupAttachment(P->GetRootComponent());
	L->SetIntensityUnits(ELightUnits::Candelas);
	L->SetIntensity(Intensity);
	L->SetAttenuationRadius(Radius);
	L->SetSourceRadius(12.f);
	L->SetLightColor(FLinearColor(FMath::Max(Color.R, 0.05f), FMath::Max(Color.G, 0.05f), FMath::Max(Color.B, 0.05f)));
	L->SetCastShadows(false);
	L->RegisterComponent();
	return L;
}

void APrismDirector::SpawnLight(const FVector& At, const FLinearColor& Color, float Intensity, float Radius, float Life)
{
	// a short burst of real light that lights the meadow and the units around it
	int32 NumLights = 0;
	for (const FFx& Other : Fx) if (Other.Light) ++NumLights;
	const int32 MaxLights = GfxLevel == GfxUltra ? 10 : (GfxLevel == GfxMedium ? 6 : 3);   // fewer on lower graphics
	if (NumLights >= MaxLights) return;
	FFx F;
	F.Piece = NewPiece(At);
	if (!F.Piece) return;
	F.Light = AddLight(F.Piece, Color, Intensity, Radius);
	if (!F.Light) { Dispose(F.Piece); return; }
	F.LightPeak = Intensity;
	F.Life = F.MaxLife = Life;
	Fx.Add(F);
}

void APrismDirector::SpawnBeam(const FVector& At, const FLinearColor& Color, float Height, float Width, float Life)
{
	// a pillar of light that shoots up and thins out
	FFx F;
	F.Piece = NewPiece(At + FVector(0, 0, Height * 50.f));   // the unit sphere is 100 cm across
	if (!F.Piece) return;
	F.Piece->AddPart(Assets, EShape::Sphere, FVector::ZeroVector, FVector(Width, Width, Height), FLinearColor(Color.R, Color.G, Color.B, 0.45f), FRotator::ZeroRotator, false, EMat::Ghost);
	F.Piece->AddPart(Assets, EShape::Sphere, FVector::ZeroVector, FVector(Width * 0.35f, Width * 0.35f, Height * 1.05f), FLinearColor(FMath::Min(Color.R * 1.6f, 1.f), FMath::Min(Color.G * 1.6f, 1.f), FMath::Min(Color.B * 1.6f, 1.f), 0.8f), FRotator::ZeroRotator, false, EMat::Ghost);
	F.Life = F.MaxLife = Life; F.Scale0 = FVector(1.f); F.Grow = 0.4f; F.bFade = true;
	Fx.Add(F);
}

void APrismDirector::ScreenFlash(const FLinearColor& C, float Amount)
{
	Amount *= FlashScale();   // Comfort: soft / off
	if (Amount <= 0.f) return;
	if (Amount >= FlashAmt) FlashColor = C;
	FlashAmt = FMath::Clamp(FMath::Max(FlashAmt, Amount), 0.f, 1.f);
}

void APrismDirector::TickFx(float Dt)
{
	for (FFx& F : Fx)
	{
		F.Life -= Dt;
		if (!F.Piece) continue;
		const float A = 1.f - FMath::Clamp(F.Life / F.MaxLife, 0.f, 1.f);
		if (F.Light)
		{
			F.Light->SetIntensity(F.LightPeak * (1.f - A) * (1.f - A));
			if (F.Life <= 0.f) Dispose(F.Piece);
			continue;
		}
		if (!F.Vel.IsNearlyZero() || F.Gravity > 0.f)
		{
			F.Vel.Z -= F.Gravity * Dt;
			FVector P = F.Piece->GetActorLocation() + F.Vel * Dt;
			if (P.Z < 2.f && F.Gravity > 0.f) { P.Z = 2.f; F.Vel *= FVector(0.5f, 0.5f, -0.35f); }
			F.Piece->SetActorLocation(P);
		}
		const float S = F.Gravity > 0.f ? FMath::Lerp(1.f, F.Grow, A * A) : FMath::Lerp(1.f, F.Grow, A) * (1.f - A * A * 0.5f);
		F.Piece->SetActorScale3D(F.Scale0 * S);
		if (F.bFade) F.Piece->SetFade(1.f - A * A);
		if (F.Life <= 0.f) Dispose(F.Piece);
	}
	Fx.RemoveAll([](const FFx& F) { return F.Life <= 0.f; });
}

// ------------------------------------------------------------------ automation (--screenshot / --self-test)

void APrismDirector::TickAutomation(float Dt)
{
	// "--combo-shot": Simulate decays the combo each frame, so re-assert a SURGE-tier chain every
	// frame; the deferred screenshot then captures a live, lit meter rather than a decayed one.
	if (bComboShot && Phase == EPhase::Playing)
	{
		ComboCount = 5;
		ComboTimer = 1.25f;
	}
	// "--boss-shot": knock the staged boss to its first threshold so the shot catches the wind-up
	if (BossShotStage == 0 && FrameCount >= 90 && Phase == EPhase::Playing)
	{
		for (FEnemy& Bs : Enemies)
			if (!Bs.bDead && Bs.BossId >= 0) { DamageEnemy(Bs, 1e6f, 0.f, true); break; }
		BossShotStage = 1;
	}
	if (!ScreenshotPath.IsEmpty())
	{
		if (FrameCount == 120 && !bShotRequested) SaveScreenshot(ScreenshotPath);
		// exit once the picture is on disk (or give up after a while so the run always ends)
		if (SelfTestPath.IsEmpty() && (bShotDone || FrameCount >= 600)) FPlatformMisc::RequestExit(false, TEXT("PrismKeep.Screenshot"));
	}
	if (!SelfTestPath.IsEmpty()) TickSelfTest(Dt);
	if (bPuzzleTest) TickPuzzleTest(Dt);
	if (bModeTest) TickModeTest(Dt);
	if (!HelpShotDir.IsEmpty()) TickHelpShots(Dt);
	if (!FilmDir.IsEmpty()) TickFilm(Dt);
}

void APrismDirector::TickHelpShots(float Dt)
{
	static constexpr int32 Shots = 4;
	if (FrameCount < 90) return;   // let the level, lighting and portraits settle first
	if (FrameCount > 20000 || (HelpShotIndex >= Shots && !bHelpShotPending))
	{
		FPlatformMisc::RequestExit(false, TEXT("PrismKeep.HelpShots"));
		return;
	}
	if (bHelpShotPending) return;
	if (!ShotHandle.IsValid())
		ShotHandle = UGameViewportClient::OnScreenshotCaptured().AddUObject(this, &APrismDirector::OnShotCaptured);

	auto HoverCell = [this](int32 R, int32 C)
	{
		FVector2D S;
		if (ProjectToScreen(CellCenter(R, C, 0.f), S)) HandleHover(S);
	};
	auto ClickCell = [this](int32 R, int32 C)
	{
		FVector2D S;
		if (ProjectToScreen(CellCenter(R, C, 0.f), S)) { HandleHover(S); HandleClick(S); }
	};
	auto Put = [this](int32 R, int32 C, EUnit U) { PlaceUnit(R, C, U); };

	if (!bHelpShotStaged)
	{
		// a fresh Standard Run, a few waves in, with no random sky glow or banner in the way
		StartMode(EMode::Standard);
		BannerLeft = 0.f; SkyTimer = 999.f; Wave = 4; WaveTimer = 14.f; Glow = 600.f;
		HelpShotTime = 0.f; HelpShotStep = 0; bHelpShotStaged = true;
		HoverRow = HoverCol = -1;
		if (HelpShotIndex == 0)
		{
			// "Hold the Keep": defenders on the left, the Murk walking in on most lanes
			Put(0, 0, EUnit::Glowbud); Put(0, 1, EUnit::Spitter);
			Put(1, 0, EUnit::Glowbud); Put(1, 2, EUnit::Basalt);
			Put(2, 0, EUnit::Glowbud); Put(2, 1, EUnit::Spitter); Put(2, 2, EUnit::Spitter);
			Put(3, 1, EUnit::Rime);    Put(3, 3, EUnit::Basalt);
			Put(4, 0, EUnit::Glowbud); Put(4, 1, EUnit::Hoarfang);
			Put(5, 1, EUnit::Spitter);
			SpawnEnemy(EEnemy::Murkling, 1, 6.2f);
			SpawnEnemy(EEnemy::Murkling, 2, 5.4f);
			SpawnEnemy(EEnemy::Murkling, 3, 7.0f);
			SpawnEnemy(EEnemy::Shellback, 4, 6.4f);
			SpawnEnemy(EEnemy::Murkling, 5, 7.6f);
			Glow = 425.f;
		}
		else if (HelpShotIndex == 1)
		{
			// "Glow and cards": place from the cards like a player, so they show their recharge curtains
			Put(2, 0, EUnit::Glowbud); Put(3, 0, EUnit::Glowbud);
			HandleClick(CardRect(0).GetCenter()); ClickCell(0, 0);
			HandleClick(CardRect(1).GetCenter()); ClickCell(0, 1);
			HandleClick(CardRect(3).GetCenter()); ClickCell(1, 3);
			HandleClick(CardRect(2).GetCenter());   // Basalt Block held, pointing at a free tile
			HoverCell(1, 2);
			SpawnMote(CellCenter(0, 4, 650.f), SkyMoteValue, true);
			SpawnMote(CellCenter(2, 0, 40.f), SkyMoteValue, false);
		}
		else if (HelpShotIndex == 2)
		{
			// "Fusion": a Glowbud about to be fused with a Shard Spitter, and a Spitter waiting for a Rime Prism
			Put(1, 1, EUnit::Glowbud); Put(2, 1, EUnit::Spitter); Put(3, 1, EUnit::Glowbud);
			Put(2, 0, EUnit::Glowbud);
			Glow = 700.f;
		}
		else
		{
			// "Ward pylons": a Murkling slipped past lane 3's defences; the pylon fires and runs the lane
			Put(0, 0, EUnit::Glowbud); Put(0, 1, EUnit::Spitter);
			Put(1, 0, EUnit::Glowbud); Put(2, 0, EUnit::Glowbud); Put(2, 1, EUnit::Spitter);
			Put(4, 0, EUnit::Glowbud); Put(4, 1, EUnit::Spitter); Put(5, 0, EUnit::Glowbud);
			SpawnEnemy(EEnemy::Murkling, 3, PylonX + 0.15f);
			SpawnEnemy(EEnemy::Murkling, 3, 1.4f);
			SpawnEnemy(EEnemy::Murkling, 3, 3.6f);
			SpawnEnemy(EEnemy::Shellback, 3, 5.0f);
		}
		return;
	}

	if (Phase == EPhase::Playing && !bPaused) HelpShotTime += FMath::Min(Dt, MaxFrameTime) * GameSpeed();
	float CaptureAt = 1.2f;
	if (HelpShotIndex == 2)
	{
		if (HelpShotStep == 0 && HelpShotTime >= 0.5f)
		{
			HandleClick(CardRect(1).GetCenter()); ClickCell(1, 1);   // Shard Spitter onto the Glowbud -> Sunlance
			HandleClick(CardRect(4).GetCenter());                    // then hold a Rime Prism over the Spitter
			HoverCell(2, 1);
			HelpShotStep = 1;
		}
		CaptureAt = 0.95f;
	}
	else if (HelpShotIndex == 3) CaptureAt = 0.75f;
	if (HelpShotTime >= CaptureAt)
	{
		FScreenshotRequest::RequestScreenshot(false);
		bHelpShotPending = true;
	}
}

// "--enemy-film DIR": one Standard Run staged so the three movement enemies each perform their trick on
// screen -- the Vaulter leaps the wall on lane 0, the Drifter floats over the wall on lane 2, and the
// Burrower tunnels under the shooters on lane 4 and surfaces near the Keep. We save a burst of frames
// (frame000.png ..) over several game-seconds so a stitched GIF shows the real motion.
void APrismDirector::TickFilm(float Dt)
{
	static constexpr int32 Frames = 72;      // frames in the burst
	static constexpr float Interval = 0.14f; // game-seconds between frames
	if (FrameCount < 60) return;             // let the level and lighting settle
	if (FrameCount > 30000 || (FilmFrame >= Frames && !bFilmPending))
	{
		FPlatformMisc::RequestExit(false, TEXT("PrismKeep.Film"));
		return;
	}
	if (bFilmPending) return;
	if (!ShotHandle.IsValid())
		ShotHandle = UGameViewportClient::OnScreenshotCaptured().AddUObject(this, &APrismDirector::OnShotCaptured);

	if (!bFilmStaged)
	{
		StartMode(EMode::Standard);
		BannerLeft = 0.f; SkyTimer = 999.f; Wave = 4; WaveTimer = 999.f; Glow = 2000.f;
		HoverRow = HoverCol = -1;
		FilmTime = 0.f;
		// lane 0: a Basalt wall the Vaulter leaps over
		PlaceUnit(0, 3, EUnit::Basalt);
		SpawnEnemy(EEnemy::Vaulter, 0, 5.2f);
		// lane 2: a Basalt wall the Drifter floats straight over
		PlaceUnit(2, 3, EUnit::Basalt);
		SpawnEnemy(EEnemy::Drifter, 2, 5.6f);
		// lane 4: shooters the Burrower tunnels under, then surfaces near the Keep
		PlaceUnit(4, 0, EUnit::Spitter);
		PlaceUnit(4, 1, EUnit::Spitter);
		PlaceUnit(4, 2, EUnit::Spitter);
		SpawnEnemy(EEnemy::Burrower, 4, 3.6f);
		bFilmStaged = true;
		return;
	}

	if (Phase == EPhase::Playing && !bPaused) FilmTime += FMath::Min(Dt, MaxFrameTime) * GameSpeed();
	if (FilmTime >= FilmFrame * Interval)
	{
		FScreenshotRequest::RequestScreenshot(false);
		bFilmPending = true;
	}
}

void APrismDirector::SaveScreenshot(const FString& Path)
{
	// Ask the engine for the finished frame (scene + HUD); it calls back once the frame is rendered.
	bShotRequested = true;
	if (!ShotHandle.IsValid())
		ShotHandle = UGameViewportClient::OnScreenshotCaptured().AddUObject(this, &APrismDirector::OnShotCaptured);
	FScreenshotRequest::RequestScreenshot(false);
}

void APrismDirector::OnShotCaptured(int32 W, int32 H, const TArray<FColor>& InPx)
{
	if (bHelpShotPending)
	{
		TArray<FColor> Px = InPx;
		for (FColor& C : Px) C.A = 255;
		TArray64<uint8> Png;
		FImageUtils::PNGCompressImageArray(W, H, TArrayView64<const FColor>(Px.GetData(), Px.Num()), Png);
		const FString Path = FPaths::Combine(HelpShotDir, FString::Printf(TEXT("raw%d.png"), HelpShotIndex + 1));
		IFileManager::Get().MakeDirectory(*HelpShotDir, true);
		const bool bOk = FFileHelper::SaveArrayToFile(Png, *Path);
		UE_LOG(LogTemp, Display, TEXT("Prism Keep: %s help picture %s (%dx%d)"), bOk ? TEXT("saved") : TEXT("FAILED to save"), *Path, W, H);
		bHelpShotPending = false;
		bHelpShotStaged = false;
		HelpShotIndex++;
		return;
	}
	if (bFilmPending)
	{
		TArray<FColor> Px = InPx;
		for (FColor& C : Px) C.A = 255;
		TArray64<uint8> Png;
		FImageUtils::PNGCompressImageArray(W, H, TArrayView64<const FColor>(Px.GetData(), Px.Num()), Png);
		const FString Path = FPaths::Combine(FilmDir, FString::Printf(TEXT("frame%03d.png"), FilmFrame));
		IFileManager::Get().MakeDirectory(*FilmDir, true);
		FFileHelper::SaveArrayToFile(Png, *Path);
		bFilmPending = false;
		FilmFrame++;
		return;
	}
	if (bPTShotReq)
	{
		TArray<FColor> Px = InPx;
		for (FColor& C : Px) C.A = 255;
		TArray64<uint8> Png;
		FImageUtils::PNGCompressImageArray(W, H, TArrayView64<const FColor>(Px.GetData(), Px.Num()), Png);
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(PTShotPath), true);
		const bool bOk = FFileHelper::SaveArrayToFile(Png, *PTShotPath);
		UE_LOG(LogTemp, Display, TEXT("Prism Keep: %s puzzle-test shot %s (%dx%d)"), bOk ? TEXT("saved") : TEXT("FAILED to save"), *PTShotPath, W, H);
		bPTShotReq = false;
		bPTShotDone = true;
		return;
	}
	if (bShotDone) return;
	TArray<FColor> Px = InPx;
	for (FColor& C : Px) C.A = 255;
	TArray64<uint8> Png;
	FImageUtils::PNGCompressImageArray(W, H, TArrayView64<const FColor>(Px.GetData(), Px.Num()), Png);
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(ScreenshotPath), true);
	const bool bOk = FFileHelper::SaveArrayToFile(Png, *ScreenshotPath);
	UE_LOG(LogTemp, Display, TEXT("Prism Keep: %s screenshot %s (%dx%d)"), bOk ? TEXT("saved") : TEXT("FAILED to save"), *ScreenshotPath, W, H);
	bShotDone = true;
	UGameViewportClient::OnScreenshotCaptured().Remove(ShotHandle);
	ShotHandle.Reset();
}

void APrismDirector::TickSelfTest(float Dt)
{
	auto ClickCell = [this](int32 R, int32 C)
	{
		FVector2D S;
		if (ProjectToScreen(CellCenter(R, C, 0.f), S)) { HandleHover(S); HandleClick(S); }
	};
	// keep tracking the scripted enemy
	for (const FEnemy& E : Enemies) if (!E.bDead && E.Type == EEnemy::Murkling && E.Row == 2) TestEnemyLastX = E.X;

	if (TestStage == 0)
	{
		if (FrameCount < 30) return;
		// the test profile has every campaign card earned, so the scripted run below may deal any card
		// (bTestRun: LoadCampaign left it at 0 and nothing here is ever saved)
		CampaignCleared = PrismData::Levels().Num();
		HandleClick(TitleButtonRect(0).GetCenter());  // press "Standard Run" like a player
		bStartedViaMenu = Phase == EPhase::Playing && Mode == EMode::Standard;
		Glow = 2000.f;                               // test grant so every card is affordable
		TestStage = 1; TestTime = 0.f;
		return;
	}
	TestTime += Dt;
	if (TestStage == 1)
	{
		const int32 Col = FMath::Clamp(int32(TestTime * 5.f), 0, 4);
		FVector2D S;
		if (ProjectToScreen(CellCenter(2, Col, 0.f), S)) HandleHover(S);
		if (HoverRow >= 0) TestHoverCells.Add(HoverRow * 10 + HoverCol);
		if (TestTime >= 1.0f) TestStage = 2;
		return;
	}
	if (TestStage == 2)
	{
		HandleClick(CardRect(1).GetCenter());        // Shard Spitter card
		ClickCell(2, 1);
		bPlacedOk = Grid[2][1].Type == EUnit::Spitter;
		SpawnEnemy(EEnemy::Murkling, 2, 7.5f);
		TestEnemyStartX = TestEnemyLastX = 7.5f;
		TestShotsBefore = ShotsFired;
		TestStage = 3;
		return;
	}
	if (TestStage == 3 && TestTime >= 1.5f)
	{
		HandleClick(CardRect(4).GetCenter());        // Rime Prism dropped on the spitter -> Hoarfang
		ClickCell(2, 1);
		bFusedOk = Grid[2][1].Type == EUnit::Hoarfang;
		HandleClick(CardRect(0).GetCenter());        // Glowbud on an empty tile
		ClickCell(1, 1);
		bSecondPlacedOk = Grid[1][1].Type == EUnit::Glowbud;
		SpawnMote(CellCenter(3, 4, 40.f), SkyMoteValue, false);
		TestStage = 4;
		return;
	}
	if (TestStage == 4 && TestTime >= 2.5f)
	{
		TestGlowBefore = Glow;
		FVector2D S;
		for (const FMote& M : Motes)
		{
			if (!M.bDead && ProjectToScreen(M.Pos, S)) { HandleHover(S); HandleClick(S); break; }
		}
		CollectGain = Glow - TestGlowBefore;
		bCollectOk = CollectGain >= SkyMoteValue;
		// lobbed shells: a Lavasling shell on lane 4 (burst over lanes 3-5) and a Bouldersling shell on lane 0 (bounce),
		// at held-still Murklings so the landing points are exact
		const float Hop = 5.0f + LobBounceForward / LobBounceLift * (5.0f - 0.5f);
		const int32 LobRow[4] = { 4, 5, 0, 0 };
		const float LobX[4] = { 6.5f, 6.5f, 5.0f, Hop };
		for (int32 i = 0; i < 4; ++i)
		{
			FEnemy& E = SpawnEnemy(EEnemy::Murkling, LobRow[i], LobX[i]);
			E.FreezeLeft = 100.f;
			TestLobEnemy[i] = E.Piece;
			TestLobHealth[i] = E.HP + E.Armor + E.Shield;
		}
		FireBolt(4, 0, PrismData::Unit(EUnit::Lavasling), 6.5f);
		FireBolt(0, 0, PrismData::Unit(EUnit::Bouldersling), 5.0f);
		// apex proof: drop a Prismnova (GatlingPrism+Basalt apex shooter) in the one free lane and let the
		// director's own auto-fire engage a live Murkling only this lane can reach -> an apex is seen firing live
		PlaceUnit(3, 1, EUnit::Prismnova);
		bApexPlaced = Grid[3][1].Type == EUnit::Prismnova;
		{ FEnemy& AE = SpawnEnemy(EEnemy::Murkling, 3, 6.5f); ApexEnemy = AE.Piece; ApexEnemyHealth0 = AE.HP + AE.Armor + AE.Shield; }
		ApexShotsBefore = ShotsFired;
		// chain-lightning proof: a Voltstorm bolt hits a head-on Murkling in lane 1, then must arc one lane over
		// to a second Murkling in lane 0. Both are frozen and sit at X=2.5, far from every other board enemy
		// (the nearest, lane-0's lob Murkling at X=5.0, is 2.69 tiles away — beyond Voltstorm's 2.0-tile arc),
		// so the only thing that can damage the lane-0 enemy is the arc: it should lose exactly 50 x 0.6 = 30 HP.
		{
			FEnemy& P = SpawnEnemy(EEnemy::Murkling, 1, 2.5f); P.FreezeLeft = 100.f;
			ChainPrimary = P.Piece;
			FEnemy& Sx = SpawnEnemy(EEnemy::Murkling, 0, 2.5f); Sx.FreezeLeft = 100.f;
			ChainSecondary = Sx.Piece; ChainSecondaryHealth0 = Sx.HP + Sx.Armor + Sx.Shield;
		}
		FireBolt(1, 0, PrismData::Unit(EUnit::Voltstorm));
		// Voltbarrier proof: VoltSpitter + Basalt must fuse live into a Voltbarrier (the 7th-wave armored-chain
		// apex), and the fused unit's chain lightning must arc cross-lane. First prove the recipe resolves and
		// the result is a placeable Voltbarrier, then remove it so only our one deterministic bolt drives the
		// armored-chain assertion (Voltbarrier also carries splash, but splash hits the bolt's own row only, so
		// a cross-lane arc target is clean).
		PlaceUnit(5, 2, EUnit::VoltSpitter);
		VbFuseResult = PrismData::FuseResult(Grid[5][2].Type, EUnit::Basalt);
		PlaceUnit(5, 2, VbFuseResult);
		bVbFusedOk = (VbFuseResult == EUnit::Voltbarrier) && Grid[5][2].Type == EUnit::Voltbarrier && Grid[5][2].Piece != nullptr;
		RemoveUnit(5, 2);
		// A Voltbarrier bolt (45 dmg) strikes a head-on Murkling in lane 4 at X=2.0; its armored chain arcs one
		// lane to a lane-5 Murkling at X=2.0 that only the arc can reach (splash is same-lane, and every other
		// board enemy is > 2 tiles away), so that enemy loses exactly 45 x 0.6 = 27 HP.
		{
			FEnemy& P = SpawnEnemy(EEnemy::Murkling, 4, 2.0f); P.FreezeLeft = 100.f;
			VbPrimary = P.Piece;
			FEnemy& Sx = SpawnEnemy(EEnemy::Murkling, 5, 2.0f); Sx.FreezeLeft = 100.f;
			VbSecondary = Sx.Piece; VbSecondaryHealth0 = Sx.HP + Sx.Armor + Sx.Shield;
		}
		FireBolt(4, 0, PrismData::Unit(EUnit::Voltbarrier));
		// Cinderboulder proof: Bouldersling + Cinderpod must fuse live into a Cinderboulder (the 7th-wave fiery-lob
		// apex). Prove the recipe resolves to a placeable Cinderboulder, then remove it so only our one
		// deterministic lob drives the splash assertion. The shell lands at X=5.0 in lane 1 and bursts with a
		// 0.4-tile radius: a frozen Murkling dead-center takes the 40 splash damage, while a second frozen
		// Murkling at X=5.5 sits 0.5 tiles out (beyond 0.4) and must lose 0 — proof the burst is bounded.
		PlaceUnit(5, 2, EUnit::Bouldersling);
		CbFuseResult = PrismData::FuseResult(Grid[5][2].Type, EUnit::Cinderpod);
		PlaceUnit(5, 2, CbFuseResult);
		bCbFusedOk = (CbFuseResult == EUnit::Cinderboulder) && Grid[5][2].Type == EUnit::Cinderboulder && Grid[5][2].Piece != nullptr;
		RemoveUnit(5, 2);
		{
			FEnemy& C = SpawnEnemy(EEnemy::Murkling, 1, 5.0f); C.FreezeLeft = 100.f;
			CbCenter = C.Piece; CbCenterHealth0 = C.HP + C.Armor + C.Shield;
			FEnemy& Ed = SpawnEnemy(EEnemy::Murkling, 1, 5.5f); Ed.FreezeLeft = 100.f;
			CbEdge = Ed.Piece; CbEdgeHealth0 = Ed.HP + Ed.Armor + Ed.Shield;
		}
		FireBolt(1, 0, PrismData::Unit(EUnit::Cinderboulder), 5.0f);
		// Rimestorm proof: Hoarfang + Spark must fuse live into a Rimestorm (the 7th-wave freezing-volley apex).
		// Prove the recipe resolves to a placeable Rimestorm, then remove it so only our one deterministic bolt
		// drives the assertion. Rimestorm fires a straight freezing bolt (no splash, no chain): fired from column 6
		// it travels up-lane and strikes a lone frozen Murkling at X=7.5 — the only lane-1 enemy above the bolt's
		// origin — for exactly its 22 bolt damage, and raises that enemy's freeze meter by one 10-point hit.
		PlaceUnit(5, 2, EUnit::Hoarfang);
		RsFuseResult = PrismData::FuseResult(Grid[5][2].Type, EUnit::Spark);
		PlaceUnit(5, 2, RsFuseResult);
		bRsFusedOk = (RsFuseResult == EUnit::Rimestorm) && Grid[5][2].Type == EUnit::Rimestorm && Grid[5][2].Piece != nullptr;
		RemoveUnit(5, 2);
		{
			FEnemy& T = SpawnEnemy(EEnemy::Murkling, 1, 7.5f); T.FreezeLeft = 100.f;
			RsTarget = T.Piece; RsTargetHealth0 = T.HP + T.Armor + T.Shield;
		}
		FireBolt(1, 6, PrismData::Unit(EUnit::Rimestorm));
		// Sunhaven proof: TwinGlowbud + Basalt must fuse live into a Sunhaven (the 7th-wave armored glow well).
		// Prove the recipe resolves to a placeable Sunhaven, then KEEP it on a free lane-5 cell and force one glow
		// tick. A Sunhaven well pays out GlowCount motes worth GlowAmount each: confirm no motes of that value exist
		// beforehand, then that forcing its glow timer spawns at least that many — proof the well actually pays out.
		PlaceUnit(5, 4, EUnit::TwinGlowbud);
		ShFuseResult = PrismData::FuseResult(Grid[5][4].Type, EUnit::Basalt);
		PlaceUnit(5, 4, ShFuseResult);
		bShFusedOk = (ShFuseResult == EUnit::Sunhaven) && Grid[5][4].Type == EUnit::Sunhaven && Grid[5][4].Piece != nullptr;
		ShGlowAmount = PrismData::Unit(EUnit::Sunhaven).GlowAmount;
		for (const FMote& M : Motes) { if (M.Value == ShGlowAmount && !M.bDead) { ShGlowMotes0++; } }
		Grid[5][4].GlowTimer = 0.05f;
		// Rank-up proof: place a fresh Shard Spitter through the real card gesture (it starts Lv1), then drop the Shard
		// Spitter card on it three more times. The first two merges raise it Lv1 -> 2 -> 3; the third must be refused at
		// the MaxDefenderLevel cap. Capture the final level and HP (expect base HP x LevelMult(cap)), then remove the
		// standing unit so it fires no stray bolts, and fire ONE lone Lv-cap Shard Spitter bolt up lane 0 from column 6
		// at an isolated frozen Murkling at X=8.0 -- the only lane-0 enemy above that origin (the lob bounce target sits
		// at X~5.6) and far beyond every chain/splash on the board -- so the HP it loses is exactly the rank-scaled bolt.
		CardCooldown[1] = 0.f; Glow = 2000.f;            // affordable for the fresh placement
		HandleClick(CardRect(1).GetCenter());
		ClickCell(0, 1);
		bRankPlacedOk = Grid[0][1].Type == EUnit::Spitter && Grid[0][1].Level == 1;
		RankHP0 = PrismData::Unit(EUnit::Spitter).HP;
		bForceRankHeld = true;                            // Shift+drop: Spitter on Spitter would otherwise fuse a Twin Spitter
		for (int32 i = 0; i < 3; ++i)
		{
			CardCooldown[1] = 0.f; Glow = 2000.f;        // keep the Shard Spitter card affordable for each merge attempt
			HandleClick(CardRect(1).GetCenter());
			ClickCell(0, 1);
		}
		bForceRankHeld = false;
		RankLevelFinal = Grid[0][1].Level;               // expect the MaxDefenderLevel cap after two merges + one refusal
		RankHPNow = Grid[0][1].HP;                        // expect base HP x LevelMult(cap)
		bRankCapHeld = (RankLevelFinal == PrismConst::MaxDefenderLevel);
		RemoveUnit(0, 1);                                 // clear the leveled unit so only our one bolt drives the damage measure
		{
			FEnemy& T = SpawnEnemy(EEnemy::Murkling, 0, 8.0f); T.FreezeLeft = 100.f;
			RankTarget = T.Piece; RankTargetHealth0 = T.HP + T.Armor + T.Shield;
		}
		RankBoltExpect = PrismData::Unit(EUnit::Spitter).BoltDamage * LevelMult(PrismConst::MaxDefenderLevel);
		FireBolt(0, 6, PrismData::Unit(EUnit::Spitter), -1.f, 1.f, 0.f, LevelMult(PrismConst::MaxDefenderLevel));

		// ---- Glove ("Move" tool): place a Glowbud on an untouched lane-4 tile (lane 4 carries no defender -- only
		// frozen enemies, which a non-shooting Glowbud ignores), then use the real tool gestures to lift it and set
		// it down two tiles over. The SAME live piece must travel: source empties, target holds the Glowbud, the
		// carried piece pointer is preserved (moved, not rebuilt), the actor sits at the new cell centre, and the
		// carry/tool flags clear. Remove it afterward so the board is untouched for stage-5 sampling.
		CardCooldown[0] = 0.f; Glow = 2000.f;
		HandleClick(CardRect(0).GetCenter());            // select the Glowbud card
		ClickCell(4, 1);                                 // place it on the source tile
		APrismPiece* GlovePieceBefore = Grid[4][1].Piece;
		bGlovePlacedOk = Grid[4][1].Type == EUnit::Glowbud && GlovePieceBefore != nullptr;
		HandleGloveKey();                                // arm the Move tool
		ClickCell(4, 1);                                 // lift the Glowbud off its tile
		bGloveLifted = bGlove && GloveFromRow == 4 && GloveFromCol == 1
			&& Grid[4][1].Type == EUnit::None && GloveHeld.Piece == GlovePieceBefore;
		ClickCell(4, 3);                                 // set it down on an empty tile
		bGloveMovedOk = Grid[4][3].Type == EUnit::Glowbud && Grid[4][1].Type == EUnit::None
			&& Grid[4][3].Piece == GlovePieceBefore && GloveFromRow < 0 && !bGlove;
		GloveMovedPos = Grid[4][3].Piece ? Grid[4][3].Piece->GetActorLocation() : FVector::ZeroVector;
		GloveExpectPos = CellCenter(4, 3, 0.f);
		RemoveUnit(4, 3);                                // leave the board as we found it

		// ---- Same-card fusion: a plain Shard Spitter drop on a Shard Spitter fuses a Twin Spitter (recipe 0), and
		// Shift+drop ranks it up instead. Then the ordered pairs: Glowbud-then-Basalt and Basalt-then-Glowbud give
		// two different units. All via the real card gestures, on tiles no other step uses (lane 4 right of the glove
		// tiles, lane 0 right of the rank-up tile); each unit is removed the same tick, so it never fires.
		auto DropCard = [this, &ClickCell](int32 CardIdx, int32 R, int32 C)
		{
			CardCooldown[CardIdx] = 0.f; Glow = 2000.f;
			HandleClick(CardRect(CardIdx).GetCenter());
			ClickCell(R, C);
		};
		LastFuseRecipe = -1;
		DropCard(1, 4, 5); DropCard(1, 4, 5);
		TwinResult = Grid[4][5].Type; TwinLevel = Grid[4][5].Level; TwinRecipe = LastFuseRecipe;
		RemoveUnit(4, 5);
		DropCard(1, 4, 7);
		bForceRankHeld = true;
		DropCard(1, 4, 7);
		bForceRankHeld = false;
		TwinShiftType = Grid[4][7].Type; TwinShiftLevel = Grid[4][7].Level;
		RemoveUnit(4, 7);
		DropCard(0, 0, 3); DropCard(2, 0, 3);            // Glowbud placed, Basalt dropped
		OrderedGB = Grid[0][3].Type;
		RemoveUnit(0, 3);
		DropCard(2, 0, 5); DropCard(0, 0, 5);            // Basalt placed, Glowbud dropped
		OrderedBG = Grid[0][5].Type;
		RemoveUnit(0, 5);

		// ---- Alternate recipe: with the fused list cleared in memory (bAutomated blocks the save), a Rime card dropped
		// on a CryoTrap gives Glaciermine through its second route; only that route is marked, the Spark route is not.
		{
			const TArray<bool> SavedDiscovered = Discovered;
			Discovered.Init(false, PrismData::Recipes().Num());
			PlaceUnit(4, 2, EUnit::CryoTrap);
			DropCard(4, 4, 2);                               // card 4 = Rime
			AltResult = Grid[4][2].Type;
			bAltIdxFused = IsDiscovered(PrismData::RecipeIndex(EUnit::CryoTrap, EUnit::Rime));
			bAltFirstFused = IsDiscovered(PrismData::RecipeIndex(EUnit::CryoTrap, EUnit::Spark));
			AltWaysKnown = WaysKnown(EUnit::Glaciermine);
			AltWaysTotal = PrismData::WaysTotal(EUnit::Glaciermine);
			RemoveUnit(4, 2);
			Discovered = SavedDiscovered;
		}
		SelectedCard = -1;

		// ---- Ultimate: the glove carries a Rimestorm onto a Voltstorm; the pair fuses into a Stormlattice for its
		// 350-glow fee. Then a Glowbud carried onto the ultimate is refused and stays in hand until put back.
		{
			PlaceUnit(0, 2, EUnit::Voltstorm);
			PlaceUnit(0, 4, EUnit::Rimestorm);
			Glow = 1000.f;
			const int32 Fusions0 = Fusions;
			HandleGloveKey();                                // arm the Move tool
			ClickCell(0, 4);                                 // lift the Rimestorm
			ClickCell(0, 2);                                 // drop it on the Voltstorm
			UltType = Grid[0][2].Type;
			UltSrcType = Grid[0][4].Type;
			UltGlow = Glow;
			UltFusionsDelta = Fusions - Fusions0;
			bUltCarryCleared = GloveHeld.Piece == nullptr && GloveFromRow < 0 && !bGlove;
			PlaceUnit(4, 4, EUnit::Glowbud);
			HandleGloveKey();
			ClickCell(4, 4);                                 // lift the Glowbud
			ClickCell(0, 2);                                 // try to drop it on the Stormlattice
			bUltRefusedOk = Grid[0][2].Type == EUnit::Stormlattice && GloveFromRow == 4 && GloveFromCol == 4
				&& GloveHeld.Type == EUnit::Glowbud && Grid[4][4].Type == EUnit::None;
			if (bGlove) HandleGloveKey();                    // leaving the tool sets the Glowbud back on its tile
			RemoveUnit(4, 4);
			RemoveUnit(0, 2);
			Glow = 2000.f;
		}

		// ---- Upgrade items (one charge of each, restored afterwards): the Rind is armed by clicking its button and
		// heals a hurt Spitter to its new x1.5 max; a second Rind is refused and stays armed; the Lens (key) gives
		// x1.25 damage, the Quickglass x0.8 intervals; a Lens on a Glowbud is refused; a Shift rank-up keeps the items
		// and the Rind's x1.5; a fusion (PlaceUnit) drops them; no rank hides the button.
		{
			int32 WasRanks[3], WasCharges[3];
			for (int32 k = 0; k < 3; ++k) { WasRanks[k] = ItemRanks[k]; WasCharges[k] = ItemCharges[k]; ItemRanks[k] = 1; ItemCharges[k] = 1; }
			const float BaseHP = PrismData::Unit(EUnit::Spitter).HP;
			PlaceUnit(4, 1, EUnit::Spitter);
			Grid[4][1].HP = 10.f;
			HandleClick(ItemRect(1).GetCenter());                     // the Rind button arms it
			const bool bArmClick = ArmedItem == 1;
			ClickCell(4, 1);
			const float RindHP = Grid[4][1].HP, RindMax = MaxHP(Grid[4][1]);
			const bool bRind = (Grid[4][1].Mods & Mod_Rind) && FMath::IsNearlyEqual(Grid[4][1].HP, BaseHP * 1.5f, 0.5f)
				&& FMath::IsNearlyEqual(MaxHP(Grid[4][1]), BaseHP * 1.5f, 0.5f) && ItemCharges[1] == 0 && ArmedItem == -1;
			HandleItemKey(1);
			ClickCell(4, 1);                                          // already has one (and no charge left)
			PlaceUnit(4, 2, EUnit::Spitter);
			ClickCell(4, 2);                                          // a Rind-less Spitter: refused only for the 0 charges
			const bool bRefuseTwice = ArmedItem == 1 && ItemCharges[1] == 0 && Grid[4][1].Mods == Mod_Rind
				&& Grid[4][2].Mods == 0 && ItemRefusal(1, Grid[4][2]) == TEXT("No charges left");
			RemoveUnit(4, 2);
			HandleCancel();
			HandleItemKey(0);
			ClickCell(4, 1);
			const bool bLens = FMath::IsNearlyEqual(DmgMult(Grid[4][1]), 1.25f) && ItemCharges[0] == 0;
			HandleItemKey(2);
			ClickCell(4, 1);
			const bool bQuick = FMath::IsNearlyEqual(IntervalMult(Grid[4][1]), 0.8f) && ItemCharges[2] == 0 && Grid[4][1].Mods == 7;
			PlaceUnit(4, 3, EUnit::Glowbud);
			ItemCharges[0] = 1;
			HandleItemKey(0);
			ClickCell(4, 3);
			const bool bLensRefused = Grid[4][3].Mods == 0 && ItemCharges[0] == 1 && ItemRefusal(0, Grid[4][3]).Contains(TEXT("would not help"));
			HandleCancel();
			bForceRankHeld = true;
			DropCard(1, 4, 1);                                        // Shift+drop a Spitter: rank up to Lv2
			bForceRankHeld = false;
			const bool bRankUp = Grid[4][1].Level == 2 && Grid[4][1].Mods == 7
				&& FMath::IsNearlyEqual(Grid[4][1].HP, BaseHP * LevelMult(2) * 1.5f, 0.5f)
				&& FMath::IsNearlyEqual(DmgMult(Grid[4][1]), LevelMult(2) * 1.25f);
			SelectedCard = -1;
			PlaceUnit(4, 1, EUnit::Basalt);                           // what a fusion does: the cell starts fresh
			const bool bDropped = Grid[4][1].Mods == 0 && FMath::IsNearlyEqual(DmgMult(Grid[4][1]), 1.f);
			ItemRanks[1] = 0;
			const bool bNoRankHidden = !ItemShown(1) && ItemShown(0);
			RemoveUnit(4, 1);
			RemoveUnit(4, 3);
			for (int32 k = 0; k < 3; ++k) { ItemRanks[k] = WasRanks[k]; ItemCharges[k] = WasCharges[k]; }
			ArmedItem = -1;
			bItemsOk = bArmClick && bRind && bRefuseTwice && bLens && bQuick && bLensRefused && bRankUp && bDropped && bNoRankHidden;
			ItemsDetail = FString::Printf(TEXT("button arms Rind %s; Rind heals to %.0f of x1.5 max %.0f (base %.0f) %s; second Rind refused, still armed %s; Lens x1.25 %s; Quickglass x0.8 %s; Lens on Glowbud refused %s; Shift rank-up keeps items + x1.5 HP %s; fusion drops items %s; rank 0 hides button %s"),
				bArmClick ? TEXT("ok") : TEXT("NO"), RindHP, RindMax, BaseHP, bRind ? TEXT("ok") : TEXT("NO"), bRefuseTwice ? TEXT("ok") : TEXT("NO"),
				bLens ? TEXT("ok") : TEXT("NO"), bQuick ? TEXT("ok") : TEXT("NO"), bLensRefused ? TEXT("ok") : TEXT("NO"), bRankUp ? TEXT("ok") : TEXT("NO"),
				bDropped ? TEXT("ok") : TEXT("NO"), bNoRankHidden ? TEXT("ok") : TEXT("NO"));
			Glow = 2000.f;
		}

		TestStage = 5;
		return;
	}
	if (TestStage == 5)
	{
		// Sample the apex's lane enemy every tick: once it dies the engine prunes it from Enemies,
		// so the only way to prove the apex shot it is to capture its falling HP while it is still alive.
		for (const FEnemy& E : Enemies)
		{
			if (ApexEnemy && E.Piece == ApexEnemy && !E.bDead)
			{
				bApexEnemySeen = true;
				ApexEnemyHealthLast = E.HP + E.Armor + E.Shield;
			}
			if (ChainSecondary && E.Piece == ChainSecondary && !E.bDead)
			{
				bChainSecondarySeen = true;
				ChainSecondaryHealthLast = E.HP + E.Armor + E.Shield;
			}
			if (VbSecondary && E.Piece == VbSecondary && !E.bDead)
			{
				bVbSecondarySeen = true;
				VbSecondaryHealthLast = E.HP + E.Armor + E.Shield;
			}
			if (CbCenter && E.Piece == CbCenter && !E.bDead)
			{
				bCbCenterSeen = true;
				CbCenterHealthLast = E.HP + E.Armor + E.Shield;
			}
			if (CbEdge && E.Piece == CbEdge && !E.bDead)
			{
				bCbEdgeSeen = true;
				CbEdgeHealthLast = E.HP + E.Armor + E.Shield;
			}
			if (RsTarget && E.Piece == RsTarget && !E.bDead)
			{
				bRsTargetSeen = true;
				RsTargetHealthLast = E.HP + E.Armor + E.Shield;
				RsFreezeMeterLast = FMath::Max(RsFreezeMeterLast, E.FreezeMeter);
			}
			if (RankTarget && E.Piece == RankTarget && !E.bDead)
			{
				bRankTargetSeen = true;
				RankTargetHealthLast = E.HP + E.Armor + E.Shield;
			}
		}
		// Sunhaven pays out its glow motes a tick after we forced its timer; count the motes of the
		// well's own value and keep the peak, since motes persist in the self-test (nothing collects them).
		int32 GlowNow = 0;
		for (const FMote& M : Motes) { if (M.Value == ShGlowAmount && !M.bDead) { GlowNow++; } }
		ShGlowMotesMax = FMath::Max(ShGlowMotesMax, GlowNow);
		// centre stack: raise a banner, a boss shout and an interrupt flash together; keep the fullest
		// set of rects the HUD records, so WriteSelfTest can check none of them overlap
		if (TestTime >= 10.f && !bCenterProbe)
		{
			bCenterProbe = true;
			Say(TEXT("Centre stack probe"), 2.f, FLinearColor(1.f, 0.85f, 0.4f));
			BossShout = TEXT("The probe speaks");
			BossShoutLeft = 2.f;
			InterruptLeft = 1.6f;
		}
		if (bCenterProbe && HudCenterRects.Num() > TestCenterRects.Num()) TestCenterRects = HudCenterRects;
	}
	if (TestStage == 5 && TestTime >= 12.0f)
	{
		WriteSelfTest();
		TestStage = 6;
		FPlatformMisc::RequestExit(false, TEXT("PrismKeep.SelfTest"));
	}
}

bool APrismDirector::SelfTestSafeSaves(FString& Detail)
{
	IFileManager& FM = IFileManager::Get();
	const FString RealDir = PrismSave::Dir();
	const FString Root = FPaths::Combine(FPlatformProcess::UserTempDir(), FString::Printf(TEXT("PrismKeepSaveTest-%s"), *FGuid::NewGuid().ToString()));
	const FString NewDir = FPaths::Combine(Root, TEXT("new")), OldDir = FPaths::Combine(Root, TEXT("old"));
	if (FPaths::IsSamePath(NewDir, RealDir) || FPaths::IsSamePath(NewDir, FPaths::ProjectSavedDir())) { Detail = TEXT("temp folder is a real save folder - not run"); return false; }

	// everything this test touches, put back at the end
	const bool WasTest = bTestRun, WasDev = bCampaignDevFlags;
	const int32 WasFacets = Facets, WasCleared = CampaignCleared, WasLevel = CampaignLevel, WasAward = LastFacetAward;
	int32 WasRanks[3]; for (int32 k = 0; k < 3; ++k) WasRanks[k] = ItemRanks[k];
	const TSet<FString> WasTrials = TrialsDone; const int32 WasSB = SurvBest, WasSP = SurvPaid;
	const TMap<int32, uint8> WasMarks = LevelMarks; const uint32 WasP4 = P4Bought, WasMask = PrismData::P4Mask(); const uint64 WasMurk = MurkSeen;
	const TMap<int32, uint8> WasCrests = LevelCrests; const TMap<int32, int32> WasLevelFails = LevelFails;
	const FGeode WasGeode = Geode; const TArray<FString> WasOwned = SkinsOwned; const TMap<EUnit, FString> WasSel = SkinSel;
	const FString WasBanner = Banner; const float WasBannerLeft = BannerLeft; const FLinearColor WasBannerColor = BannerColor;
	const EDifficulty WasEff = EffKeyDiff;
	const bool WasBlocked = PrismSave::bBlocked; const FString WasNotice = PrismSave::Notice; const TSet<FString> WasBad = PrismSave::BadMain;
	const TSet<FString> WasQuar = PrismSave::Quarantine; const TArray<FScore> WasScores = Scores; const int32 WasBestEnd = BestEndless;
	const TArray<FScore> WasWideScores = FrontierScores;
	const FRecords WasRecords = Records; const TArray<FString> WasKeeps = Keeps;
	const int32 WasDLast = DailyLast, WasDStreak = DailyStreak, WasDPeak = DailyPeak, WasDBest = DailyBest, WasDBestDate = DailyBestDate;
	const bool WasTutorial = bTutorialDone, WasCoachReplay = bCoachReplay;

	PrismSave::DirOverride = NewDir; PrismSave::OldDirOverride = OldDir;
	PrismSave::bBlocked = false; PrismSave::Notice.Reset(); PrismSave::BadMain.Reset(); PrismSave::Quarantine.Reset();
	bTestRun = false; bCampaignDevFlags = false;   // only with the override set: every file below is in the temp folder
	const FString Meta = MetaFile(), Camp = CampaignFile();
	auto Garble = [](const FString& P) { FFileHelper::SaveStringToFile(TEXT("@@ not a save @@"), *P); };
	auto Text = [](const FString& P) { FString T; FFileHelper::LoadFileToString(T, *P); return T; };
	auto Reset = []() { PrismSave::bBlocked = false; PrismSave::Notice.Reset(); PrismSave::BadMain.Reset(); PrismSave::Quarantine.Reset(); };
	TArray<FString> Fails;
	auto Check = [&Fails](bool b, const TCHAR* What) { if (!b) Fails.Add(What); };

	// 1. SafeWrite: the second save keeps the first as .bak and leaves no .tmp behind
	Facets = 11; CampaignCleared = 2; LevelMarks.Reset(); SaveMeta();
	Facets = 17; SaveMeta();
	Check(Text(Meta).Contains(TEXT("facets=17")) && Text(Meta + TEXT(".bak")).Contains(TEXT("facets=11")) && !FM.FileExists(*(Meta + TEXT(".tmp"))), TEXT("tmp/bak write"));
	Check(Text(Meta).StartsWith(TEXT("version=2")) && Text(Meta).Contains(TEXT("campaign=2")) && Text(Meta).TrimEnd().EndsWith(TEXT("end=1")), TEXT("version+campaign+end keys"));
	// 1b. Batch G: a Meta.txt cut short (no end line) loads its .bak, and the next save keeps that good .bak
	{
		const FString Full = Text(Meta);
		FFileHelper::SaveStringToFile(Full.Left(Full.Find(TEXT("campaign="))), *Meta);   // version and facets=17 survive, the end does not
		LoadMeta();
		const bool bCutUsesBak = Facets == 11 && !PrismSave::bBlocked;
		Facets = 13; SaveMeta();
		Check(bCutUsesBak && Text(Meta).Contains(TEXT("facets=13")) && Text(Meta + TEXT(".bak")).Contains(TEXT("facets=11")), TEXT("cut-short file uses bak"));
		Reset();
		Facets = 11; SaveMeta(); Facets = 17; SaveMeta();   // back to the state step 2 expects: main 17, .bak 11
	}
	// 2. a broken Meta.txt loads its .bak; the next save keeps that good .bak
	Garble(Meta);
	LoadMeta();
	Check(Facets == 11 && !PrismSave::bBlocked, TEXT("bak fallback"));
	Facets = 12; SaveMeta();
	Check(Text(Meta).Contains(TEXT("facets=12")) && Text(Meta + TEXT(".bak")).Contains(TEXT("facets=11")), TEXT("good bak kept"));
	PrismSave::Write(TEXT("3"), Camp); PrismSave::Write(TEXT("4"), Camp); Garble(Camp);
	LoadCampaign();
	Check(CampaignCleared == 3 && !PrismSave::bBlocked, TEXT("campaign bak fallback"));
	// 3. both copies broken: saving stops for the session and the broken file is left as it was
	Garble(Meta); Garble(Meta + TEXT(".bak"));
	LoadMeta();
	const bool bBlockedNow = PrismSave::bBlocked && !PrismSave::Notice.IsEmpty();
	Facets = 999; SaveMeta(); SaveCampaign();
	Check(bBlockedNow && Text(Meta).Contains(TEXT("not a save")) && Text(Camp).Contains(TEXT("not a save")), TEXT("both broken blocks saving"));
	Reset();
	// 4. a save from a newer build is read but never written back
	FFileHelper::SaveStringToFile(TEXT("version=9\nfacets=5\n"), *Meta);
	LoadMeta();
	const bool bReadNewer = Facets == 5 && PrismSave::bBlocked;
	Facets = 6; SaveMeta();
	Check(bReadNewer && Text(Meta).Contains(TEXT("facets=5")), TEXT("newer version read-only"));
	Reset();
	// 5. a first clear pays once, even when the game dies before Campaign.txt is written
	FM.Delete(*Meta); FM.Delete(*(Meta + TEXT(".bak"))); FM.Delete(*Camp); FM.Delete(*(Camp + TEXT(".bak")));
	Facets = 0; CampaignCleared = 0; LevelMarks.Reset(); CampaignLevel = 0;
	SaveCampaign(); SaveMeta();
	CompleteLevel();
	const int32 First = LastFacetAward, AfterFirst = Facets;
	FFileHelper::SaveStringToFile(TEXT("0"), *Camp);   // the "crash": Campaign.txt still says nothing was cleared
	LoadCampaign(); LoadMeta();
	const bool bKept = CampaignCleared == 1 && Facets == AfterFirst;
	CampaignLevel = 0;
	CompleteLevel();
	const int32 Replay = FMath::RoundToInt(PrismData::FacetsForClear(0, false) * ActiveDiff().FacetMult);
	Check(First >= PrismData::FacetsForClear(0, true) && AfterFirst == First && bKept && LastFacetAward == Replay && Facets == AfterFirst + Replay, TEXT("first clear paid once"));
	// 6. the one-time copy from the old folder: copies, never moves, and never overwrites a folder in use
	FM.DeleteDirectory(*NewDir, false, true);
	FFileHelper::SaveStringToFile(TEXT("version=1\nfacets=42\n"), *FPaths::Combine(OldDir, TEXT("Meta.txt")));
	PrismSave::MigrateOld();
	const bool bCopied = Text(Meta).Contains(TEXT("facets=42")) && FM.FileExists(*FPaths::Combine(OldDir, TEXT("Meta.txt")));
	FFileHelper::SaveStringToFile(TEXT("version=1\nfacets=43\n"), *FPaths::Combine(OldDir, TEXT("Meta.txt")));
	PrismSave::MigrateOld();
	Check(bCopied && Text(Meta).Contains(TEXT("facets=42")), TEXT("old-folder copy"));
	// 7. a dev-flag run (--codex-all sets one) never writes Discovered.csv; a normal run does.
	// bAutomated is lifted for just these two calls so the run looks like a normal one (temp folder only)
	{
		const FString Disc = DiscoveredFile();
		const bool WasAuto = bAutomated;
		FM.Delete(*Disc); FM.Delete(*(Disc + TEXT(".bak")));
		bAutomated = false;
		bCampaignDevFlags = true; SaveDiscovered();
		const bool bSkipped = !FM.FileExists(*Disc);
		bCampaignDevFlags = false; SaveDiscovered();
		bAutomated = WasAuto;
		Check(bSkipped && FM.FileExists(*Disc), TEXT("dev flag skips Discovered.csv"));
	}
	Reset();
	// 8. a save whose replace never finished loads from its .tmp; a deleted save is not brought back from its .bak,
	// and a broken .bak alone does not stop saving
	FM.Delete(*Meta); FM.Delete(*(Meta + TEXT(".bak")));
	FFileHelper::SaveStringToFile(TEXT("version=1\nfacets=77\n"), *(Meta + TEXT(".tmp")));
	LoadMeta();
	Check(Facets == 77 && !PrismSave::bBlocked, TEXT("tmp recovery"));
	// 8b. Batch G: a cut-short version 2 .tmp with no main copy is a fresh start, not a block; with a .bak the .bak loads
	FFileHelper::SaveStringToFile(TEXT("version=2\nfacets=55\n"), *(Meta + TEXT(".tmp")));
	LoadMeta();
	Check(Facets == 0 && !PrismSave::bBlocked, TEXT("cut tmp alone starts fresh"));
	FFileHelper::SaveStringToFile(TEXT("version=2\nfacets=44\ncampaign=0\nend=1\n"), *(Meta + TEXT(".bak")));
	LoadMeta();
	Check(Facets == 44 && !PrismSave::bBlocked, TEXT("cut tmp uses bak"));
	Reset();
	FM.Delete(*(Meta + TEXT(".bak")));
	FM.Delete(*(Meta + TEXT(".tmp")));
	FFileHelper::SaveStringToFile(TEXT("version=1\nfacets=11\n"), *(Meta + TEXT(".bak")));
	LoadMeta();
	const bool bFresh = Facets == 0;
	Garble(Meta + TEXT(".bak"));
	LoadMeta();
	Check(bFresh && Facets == 0 && !PrismSave::bBlocked, TEXT("deleted save stays fresh"));
	// 9. a replace that fails leaves no .tmp behind (the target here is a folder, so it cannot be replaced)
	{
		const FString Probe = PrismSave::Path(TEXT("Probe.txt"));
		FM.MakeDirectory(*Probe, true);
		const bool bWrote = PrismSave::Write(TEXT("x"), Probe);
		Check(!bWrote && !FM.FileExists(*(Probe + TEXT(".tmp"))), TEXT("failed replace drops tmp"));
	}
	// 10. a broken HighScores.csv (and .bak) starts fresh without blocking progress, and is kept as .corrupt
	{
		const FString Sc = PrismSave::Path(TEXT("HighScores.csv"));
		Garble(Sc); Garble(Sc + TEXT(".bak"));
		LoadScores();
		const bool bSoft = Scores.Num() == 0 && !PrismSave::bBlocked && !PrismSave::Notice.IsEmpty();
		SaveScores();
		Facets = 31; SaveMeta();
		Check(bSoft && Text(Sc).StartsWith(TEXT("points,")) && Text(Sc + TEXT(".corrupt")).Contains(TEXT("not a save")) && Text(Meta).Contains(TEXT("facets=31")), TEXT("broken scores set aside"));
	}
	Reset();
	// 11. a second old folder fills only missing files, never overwrites Meta.txt, and names its better progress once
	{
		const FString Old2 = FPaths::Combine(Root, TEXT("old2")), Sc = PrismSave::Path(TEXT("HighScores.csv"));
		FM.Delete(*Sc);
		FFileHelper::SaveStringToFile(TEXT("version=1\nfacets=90\ncampaign=5\n"), *FPaths::Combine(Old2, TEXT("Meta.txt")));
		FFileHelper::SaveStringToFile(TEXT("points,mode,reached,defeated,seconds,won,date\n"), *FPaths::Combine(Old2, TEXT("HighScores.csv")));
		PrismSave::OldDirOverride = Old2;
		PrismSave::MigrateOld();
		const bool bFilled = FM.FileExists(*Sc) && Text(Meta).Contains(TEXT("facets=31")) && PrismSave::Notice.Contains(TEXT("old2"));
		FM.Delete(*Sc); PrismSave::Notice.Reset();
		PrismSave::MigrateOld();
		Check(bFilled && !FM.FileExists(*Sc) && PrismSave::Notice.IsEmpty(), TEXT("second old folder once"));
		PrismSave::OldDirOverride = OldDir;
	}

	// 12. music / sound / auto-glow come back after a restart; a dev-flag session writes no settings at all
	{
		const bool WasMusic = bMusicOn, WasSfx = bSfxOn, WasAuto = bAutoCollect;
		const FString Tg = TogglesFile();
		FM.Delete(*Tg); FM.Delete(*(Tg + TEXT(".bak")));
		bCampaignDevFlags = true; bMusicOn = false; SaveToggles();
		const bool bDevSkipped = !FM.FileExists(*Tg);
		bCampaignDevFlags = false;
		bMusicOn = false; bSfxOn = true; bAutoCollect = false; SaveToggles();
		bMusicOn = true; bSfxOn = false; bAutoCollect = true;
		LoadToggles();
		const bool bBack = !bMusicOn && bSfxOn && !bAutoCollect;
		bMusicOn = WasMusic; bSfxOn = WasSfx; bAutoCollect = WasAuto;
		Check(bDevSkipped && bBack, TEXT("toggles persist, dev flag skips"));
	}

	// 12b. the Comfort options (text size, shake, flashes, colour-safe) ride in the same file; an older
	// file without their keys leaves them on the defaults
	{
		const int32 WasText = TextSizeIdx, WasShake = ShakeMode, WasFlash = FlashMode;
		const bool WasSafe = bColourSafe;
		const FString Tg = TogglesFile();
		TextSizeIdx = 2; ShakeMode = 1; FlashMode = 2; bColourSafe = true; SaveToggles();
		TextSizeIdx = 0; ShakeMode = 0; FlashMode = 0; bColourSafe = false;
		LoadToggles();
		const bool bComfortBack = TextSizeIdx == 2 && ShakeMode == 1 && FlashMode == 2 && bColourSafe;
		PrismSave::Write(TEXT("music=1\nsfx=1\nautoglow=1\n"), Tg);   // a file from before the Comfort tab
		LoadToggles();
		const bool bOldKeeps = TextSizeIdx == 2 && ShakeMode == 1 && FlashMode == 2 && bColourSafe;   // loading adds nothing missing
		TextSizeIdx = 0; ShakeMode = 0; FlashMode = 0; bColourSafe = false;
		LoadToggles();
		const bool bOldDefaults = TextSizeIdx == 0 && ShakeMode == 0 && FlashMode == 0 && !bColourSafe;
		PrismSave::Write(TEXT("textsize=9\nshake=-4\nflashes=7\n"), Tg);   // junk values clamp into range
		LoadToggles();
		const bool bClamped = TextSizeIdx == 2 && ShakeMode == 0 && FlashMode == 2;
		TextSizeIdx = WasText; ShakeMode = WasShake; FlashMode = WasFlash; bColourSafe = WasSafe;
		Check(bComfortBack && bOldKeeps && bOldDefaults && bClamped, TEXT("comfort options persist, old file keeps defaults"));
	}

	// 13. batch C: Records.txt comes back after a restart and a missing one means fresh records; the Daily streak and
	// the Keepsakes earned ride in Meta.txt, and a Meta.txt from before them loads with them empty
	{
		const FString Rf = RecordsFile();
		FM.Delete(*Rf); FM.Delete(*(Rf + TEXT(".bak")));
		Records = FRecords(); Records.Runs = 12; Records.Wins[2] = 3; Records.Kills[0] = 40; Records.Glow = 777; Records.PlaySeconds = 90;
		const FRecords Want = Records;
		SaveRecords();
		Records = FRecords();
		LoadRecords();
		const bool bRecBack = Records == Want && FM.FileExists(*Rf);
		FM.Delete(*Rf); FM.Delete(*(Rf + TEXT(".bak")));
		LoadRecords();
		const bool bRecFresh = Records == FRecords() && !PrismSave::bBlocked;
		DailyLast = 20261229; DailyStreak = 4; DailyPeak = 9; DailyBest = 1234; DailyBestDate = 20261201;
		Keeps = { TEXT("k.first"), TEXT("k.dawn") };
		SaveMeta();
		DailyLast = DailyStreak = DailyPeak = DailyBest = DailyBestDate = 0; Keeps.Reset();
		LoadMeta();
		const bool bMetaBack = DailyLast == 20261229 && DailyStreak == 4 && DailyPeak == 9 && DailyBest == 1234 && DailyBestDate == 20261201
			&& Keeps.Num() == 2 && Keeps.Contains(TEXT("k.dawn"));
		PrismSave::Write(TEXT("version=1\nfacets=5\n"), Meta);   // a Meta.txt from before batch C
		LoadMeta();
		const bool bMetaOld = Facets == 5 && DailyLast == 0 && DailyStreak == 0 && DailyBest == 0 && Keeps.Num() == 0;
		Check(bRecBack && bRecFresh && bMetaBack && bMetaOld, TEXT("records and daily/keepsake meta persist, old files keep defaults"));
	}
	Reset();
	// 14. the First Light guide: finishing it writes tutorial.done to Meta.txt and a restart reads it back; a Meta.txt
	// from before the guide (or none at all) leaves it unset, so that profile is offered the guide
	{
		FM.Delete(*Meta); FM.Delete(*(Meta + TEXT(".bak")));
		bTutorialDone = false; CoachStep = 1; bCoachReplay = true;
		FinishCoach(false);
		const bool bWritten = Text(Meta).Contains(TEXT("tutorial.done=1")) && bTutorialDone && CoachStep == -1 && !bCoachReplay;
		bTutorialDone = false;
		LoadMeta();
		const bool bBack = bTutorialDone;
		PrismSave::Write(TEXT("version=1\nfacets=4\n"), Meta);   // a Meta.txt from before the guide
		LoadMeta();
		const bool bOldUnset = !bTutorialDone && Facets == 4;
		FM.Delete(*Meta); FM.Delete(*(Meta + TEXT(".bak")));
		bTutorialDone = true;
		LoadMeta();
		const bool bMissingUnset = !bTutorialDone;
		FMeta Mt; Mt.bTutorialDone = true;
		FMeta Rt; const bool bParsed = PrismData::ParseMeta(PrismData::SerializeMeta(Mt), Rt) && Rt.bTutorialDone;
		Check(bWritten && bBack && bOldUnset && bMissingUnset && bParsed, TEXT("tutorial.done persists, old or missing Meta.txt leaves it unset"));
	}
	Reset();

	// put everything back
	FM.DeleteDirectory(*Root, false, true);
	PrismSave::DirOverride.Reset(); PrismSave::OldDirOverride.Reset();
	PrismSave::bBlocked = WasBlocked; PrismSave::Notice = WasNotice; PrismSave::BadMain = WasBad; PrismSave::Quarantine = WasQuar;
	Scores = WasScores; FrontierScores = WasWideScores; BestEndless = WasBestEnd;
	bTestRun = WasTest; bCampaignDevFlags = WasDev;
	Facets = WasFacets; CampaignCleared = WasCleared; CampaignLevel = WasLevel; LastFacetAward = WasAward;
	for (int32 k = 0; k < 3; ++k) ItemRanks[k] = WasRanks[k];
	TrialsDone = WasTrials; SurvBest = WasSB; SurvPaid = WasSP;
	LevelMarks = WasMarks; P4Bought = WasP4; MurkSeen = WasMurk; PrismData::SetP4Mask(WasMask);
	LevelCrests = WasCrests; LevelFails = WasLevelFails;
	Geode = WasGeode; SkinsOwned = WasOwned; SkinSel = WasSel;
	Banner = WasBanner; BannerLeft = WasBannerLeft; BannerColor = WasBannerColor; EffKeyDiff = WasEff;
	Records = WasRecords; Keeps = WasKeeps;
	DailyLast = WasDLast; DailyStreak = WasDStreak; DailyPeak = WasDPeak; DailyBest = WasDBest; DailyBestDate = WasDBestDate;
	bTutorialDone = WasTutorial; bCoachReplay = WasCoachReplay; CoachStep = -1; CoachAge = 0.f; bCoachPylon = false;

	Detail = FString::Printf(TEXT("temp folder only (real folder %s untouched); first clear paid %d then replay %d; checks failed:%s"),
		*RealDir, First, Replay, Fails.Num() ? *(TEXT(" ") + FString::Join(Fails, TEXT(", "))) : TEXT(" none"));
	return Fails.Num() == 0 && !FM.DirectoryExists(*Root);
}

void APrismDirector::WriteSelfTest()
{
	const float Walked = TestEnemyStartX - TestEnemyLastX;
	const int32 Shots = ShotsFired - TestShotsBefore;
	TestSteps.Reset();
	{
		FStep S; S.Name = TEXT("start");
		S.bPassed = bStartedViaMenu;
		S.Detail = bStartedViaMenu ? TEXT("clicked Standard Run on the menu; the run started") : TEXT("menu click did not start a run");
		TestSteps.Add(S);
	}
	{
		FStep S; S.Name = TEXT("move");
		S.bPassed = TestHoverCells.Num() >= 3 && Walked > 0.1f;
		S.Detail = FString::Printf(TEXT("cursor crossed %d tiles of the middle lane with the highlight following; a Murkling walked %.2f tiles toward the keep"), TestHoverCells.Num(), Walked);
		TestSteps.Add(S);
	}
	{
		FStep S; S.Name = TEXT("act");
		S.bPassed = bPlacedOk && bFusedOk && bSecondPlacedOk && Shots > 0 && BoltHits > 0;
		S.Detail = FString::Printf(TEXT("placed Shard Spitter (%s), fused it with Rime Prism into Hoarfang (%s), placed Glowbud (%s); fired %d bolts, %d hit, %d kills"),
			bPlacedOk ? TEXT("ok") : TEXT("failed"), bFusedOk ? TEXT("ok") : TEXT("failed"), bSecondPlacedOk ? TEXT("ok") : TEXT("failed"), Shots, BoltHits, Kills);
		TestSteps.Add(S);
	}
	{
		FStep S; S.Name = TEXT("collect");
		S.bPassed = bCollectOk;
		S.Detail = FString::Printf(TEXT("clicked a glow mote: glow went up by %.0f"), CollectGain);
		TestSteps.Add(S);
	}
	{
		// R / M mid-run only open a Yes / No prompt; N (or Esc) closes it and play goes on. The pause menu lists
		// Resume, Restart, Codex, Options, Quit, moves with Up / Down, and its Restart / Quit rows go through the prompt.
		const bool bWasPlaying = Phase == EPhase::Playing;
		const int32 WaveBefore = Wave;
		const EUnit HeldUnit = Grid[2][1].Type;
		RequestRestart();                                     // what the R key calls
		const bool bROpen = Phase == EPhase::Playing && RunConfirm == EConfirm::Restart && bPaused && Wave == WaveBefore && Grid[2][1].Type == HeldUnit;
		ConfirmRun(false);                                    // N
		const bool bRClosed = RunConfirm == EConfirm::None && !bPaused && Phase == EPhase::Playing && Grid[2][1].Type == HeldUnit;
		RequestMenu();                                        // what the M key calls
		const bool bMOpen = Phase == EPhase::Playing && RunConfirm == EConfirm::Quit;
		HandleClick(ConfirmButtonRect(1).GetCenter());        // click "Keep playing"
		const bool bMClosed = RunConfirm == EConfirm::None && !bPaused && Phase == EPhase::Playing;
		TogglePause();                                        // Esc / P
		const bool bMenuOpen = bPaused && PauseSel == 0 && PauseItems == 5;
		PauseMove(+1); PauseMove(+1); PauseMove(-1);
		const bool bNav = PauseSel == 1;
		PauseActivate(PauseSel);                              // Enter on Restart
		const bool bRowAsks = RunConfirm == EConfirm::Restart && bConfirmFromPause && Phase == EPhase::Playing;
		ConfirmRun(false);
		const bool bBackToMenu = bPaused && RunConfirm == EConfirm::None;
		HandleClick(PauseItemRect(4).GetCenter());            // click "Quit to title"
		const bool bQuitAsks = RunConfirm == EConfirm::Quit && Phase == EPhase::Playing;
		ConfirmRun(false);
		PauseActivate(2);                                     // Codex row
		const bool bCodex = bBook && bPaused;
		ToggleBook();
		PauseActivate(3);                                     // Options row: the graphics picker
		const bool bOptions = bGraphics && bPaused;
		ToggleGraphics();
		PauseActivate(0);                                     // Resume
		const bool bResumed = !bPaused && !bGraphics && !bBook && Phase == EPhase::Playing && Grid[2][1].Type == HeldUnit;
		FStep S; S.Name = TEXT("run_confirm");
		S.bPassed = bWasPlaying && bROpen && bRClosed && bMOpen && bMClosed && bMenuOpen && bNav && bRowAsks && bBackToMenu && bQuitAsks && bCodex && bOptions && bResumed;
		S.Detail = FString::Printf(TEXT("R mid-run: prompt open, run alive (%s); N closed it (%s); M prompt (%s), Keep playing click closed it (%s); pause menu with %d rows (%s), Up/Down (%s), Restart row asks (%s), No returns to menu (%s), Quit row asks (%s), Codex (%s), Options (%s), Resume (%s)"),
			bROpen ? TEXT("ok") : TEXT("FAILED"), bRClosed ? TEXT("ok") : TEXT("FAILED"), bMOpen ? TEXT("ok") : TEXT("FAILED"), bMClosed ? TEXT("ok") : TEXT("FAILED"),
			PauseItems, bMenuOpen ? TEXT("ok") : TEXT("FAILED"), bNav ? TEXT("ok") : TEXT("FAILED"), bRowAsks ? TEXT("ok") : TEXT("FAILED"), bBackToMenu ? TEXT("ok") : TEXT("FAILED"),
			bQuitAsks ? TEXT("ok") : TEXT("FAILED"), bCodex ? TEXT("ok") : TEXT("FAILED"), bOptions ? TEXT("ok") : TEXT("FAILED"), bResumed ? TEXT("ok") : TEXT("FAILED"));
		TestSteps.Add(S);
	}
	{
		float Lost[4] = { -1.f, -1.f, -1.f, -1.f };
		for (int32 i = 0; i < 4; ++i)
			for (const FEnemy& E : Enemies)
				if (TestLobEnemy[i] && E.Piece == TestLobEnemy[i]) Lost[i] = TestLobHealth[i] - (E.bDead ? 0.f : E.HP + E.Armor + E.Shield);
		FStep S; S.Name = TEXT("lob");
		// expected: lava target 60 + 20 (its own tile's small shell), neighbour lane 20, bounce 40 then 40 on the next enemy
		S.bPassed = FMath::IsNearlyEqual(Lost[0], 80.f) && FMath::IsNearlyEqual(Lost[1], 20.f) && FMath::IsNearlyEqual(Lost[2], 40.f) && FMath::IsNearlyEqual(Lost[3], 40.f);
		S.Detail = FString::Printf(TEXT("Lavasling shell: hit enemy lost %.0f (expect 80), next-lane enemy lost %.0f (expect 20); Bouldersling shell: first enemy lost %.0f (expect 40), enemy after the bounce lost %.0f (expect 40)"),
			Lost[0], Lost[1], Lost[2], Lost[3]);
		TestSteps.Add(S);
	}
	{
		// Resolve the apex enemy's fate. It sits at X=6.5 in lane 3 and creeps < 1 tile in the test
		// window, so it never reaches the keep: if it was seen alive and is now gone, the apex killed it.
		float FinalHealth = ApexEnemyHealthLast; bool bApexDead = false; bool bStillAlive = false;
		for (const FEnemy& E : Enemies)
			if (ApexEnemy && E.Piece == ApexEnemy) { bStillAlive = !E.bDead; FinalHealth = E.bDead ? 0.f : E.HP + E.Armor + E.Shield; bApexDead = E.bDead; }
		if (!bStillAlive && bApexEnemySeen && !bApexDead) { bApexDead = true; FinalHealth = 0.f; } // seen then pruned == killed
		const float ApexLost = (FinalHealth >= 0.f) ? ApexEnemyHealth0 - FinalHealth : -1.f;
		const int32 ApexShots = ShotsFired - ApexShotsBefore;
		FStep S; S.Name = TEXT("apex");
		// only the apex's own lane can reach this enemy, so any HP it lost is the apex firing live
		S.bPassed = bApexPlaced && bApexEnemySeen && (ApexLost > 0.f || bApexDead);
		S.Detail = FString::Printf(TEXT("placed Prismnova apex (%s); with its lane's bolts in flight (%d fired board-wide) its lane-3 Murkling lost %.0f of %.0f HP%s"),
			bApexPlaced ? TEXT("ok") : TEXT("failed"), ApexShots, ApexLost, ApexEnemyHealth0, bApexDead ? TEXT(" (killed)") : TEXT(""));
		TestSteps.Add(S);
	}
	{
		// Resolve the arc target in lane 0. Only a Voltstorm chain jump can touch it, so any HP it lost is the arc.
		float ChainFinal = ChainSecondaryHealthLast; bool bChainDead = false; bool bChainAlive = false;
		for (const FEnemy& E : Enemies)
			if (ChainSecondary && E.Piece == ChainSecondary) { bChainAlive = !E.bDead; ChainFinal = E.bDead ? 0.f : E.HP + E.Armor + E.Shield; bChainDead = E.bDead; }
		if (!bChainAlive && bChainSecondarySeen && !bChainDead) { bChainDead = true; ChainFinal = 0.f; }
		const float ChainLost = (ChainFinal >= 0.f) ? ChainSecondaryHealth0 - ChainFinal : -1.f;
		FStep S; S.Name = TEXT("chain");
		// Voltstorm bolt = 50 dmg, falloff 0.6 -> the one lane-over arc deals 30; the enemy (250 HP) survives, so the loss is exact
		S.bPassed = bChainSecondarySeen && FMath::IsNearlyEqual(ChainLost, 30.f, 0.5f);
		S.Detail = FString::Printf(TEXT("Voltstorm bolt struck a lane-1 Murkling head-on; the chain arc jumped one lane to a lane-0 Murkling that only the arc could reach, and it lost %.0f HP (expect 30 = 50 x 0.6 falloff)"), ChainLost);
		TestSteps.Add(S);
	}
	{
		// Resolve the Voltbarrier arc target in lane 5. Splash is same-lane and every other enemy is > 2 tiles off,
		// so only the fused unit's armored chain jump can touch it: any HP it lost is that arc.
		float VbFinal = VbSecondaryHealthLast; bool bVbDead = false; bool bVbAlive = false;
		for (const FEnemy& E : Enemies)
			if (VbSecondary && E.Piece == VbSecondary) { bVbAlive = !E.bDead; VbFinal = E.bDead ? 0.f : E.HP + E.Armor + E.Shield; bVbDead = E.bDead; }
		if (!bVbAlive && bVbSecondarySeen && !bVbDead) { bVbDead = true; VbFinal = 0.f; }
		const float VbLost = (VbFinal >= 0.f) ? VbSecondaryHealth0 - VbFinal : -1.f;
		FStep S; S.Name = TEXT("voltbarrier");
		// VoltSpitter + Basalt -> Voltbarrier; its bolt = 45 dmg, falloff 0.6 -> the one lane-over arc deals 27; the enemy (250 HP) survives, so the loss is exact
		S.bPassed = bVbFusedOk && bVbSecondarySeen && FMath::IsNearlyEqual(VbLost, 27.f, 0.5f);
		S.Detail = FString::Printf(TEXT("VoltSpitter + Basalt fused into Voltbarrier (%s); a Voltbarrier bolt struck a lane-4 Murkling head-on and its armored chain arc jumped one lane to a lane-5 Murkling that only the arc could reach, which lost %.0f HP (expect 27 = 45 x 0.6 falloff)"),
			bVbFusedOk ? TEXT("ok") : TEXT("failed"), VbLost);
		TestSteps.Add(S);
	}
	{
		// Resolve the Cinderboulder lob. Its shell lands dead-center on the lane-1 enemy at X=5.0 and bursts with a
		// 0.4-tile splash radius (not a chain, not a bolt): the center enemy takes the 40 splash, while the control
		// enemy at X=5.5 is 0.5 tiles out, beyond the radius, so it must lose 0. Both frozen; neither dies.
		float CbCenterFinal = CbCenterHealthLast, CbEdgeFinal = CbEdgeHealthLast;
		for (const FEnemy& E : Enemies)
		{
			if (CbCenter && E.Piece == CbCenter && !E.bDead) { CbCenterFinal = E.HP + E.Armor + E.Shield; }
			if (CbEdge && E.Piece == CbEdge && !E.bDead) { CbEdgeFinal = E.HP + E.Armor + E.Shield; }
		}
		const float CbCenterLost = CbCenterHealth0 - CbCenterFinal;
		const float CbEdgeLost = CbEdgeHealth0 - CbEdgeFinal;
		FStep S; S.Name = TEXT("cinderboulder");
		S.bPassed = bCbFusedOk && bCbCenterSeen && bCbEdgeSeen
			&& FMath::IsNearlyEqual(CbCenterLost, 40.f, 0.5f) && FMath::IsNearlyEqual(CbEdgeLost, 0.f, 0.5f);
		S.Detail = FString::Printf(TEXT("Bouldersling + Cinderpod fused into Cinderboulder (%s); its shell landed at X=5.0 and the 0.4-tile burst cost the dead-center Murkling %.0f HP (expect 40) while the control Murkling 0.5 tiles out lost %.0f HP (expect 0, outside the splash radius)"),
			bCbFusedOk ? TEXT("ok") : TEXT("failed"), CbCenterLost, CbEdgeLost);
		TestSteps.Add(S);
	}
	{
		// Resolve the Rimestorm bolt. It is a straight freezing shot (no splash, no chain) fired up-lane from column 6,
		// so only the lone lane-1 target at X=7.5 sits above the origin and can be hit: it loses exactly the 22 bolt
		// damage, and one hit raises its freeze meter to 10 (the trip stays blocked while frozen, so 10 is the peak).
		float RsFinal = RsTargetHealthLast;
		for (const FEnemy& E : Enemies)
			if (RsTarget && E.Piece == RsTarget && !E.bDead) { RsFinal = E.HP + E.Armor + E.Shield; }
		const float RsLost = RsTargetHealth0 - RsFinal;
		FStep S; S.Name = TEXT("rimestorm");
		S.bPassed = bRsFusedOk && bRsTargetSeen
			&& FMath::IsNearlyEqual(RsLost, 22.f, 0.5f) && FMath::IsNearlyEqual(RsFreezeMeterLast, 10.f, 0.5f);
		S.Detail = FString::Printf(TEXT("Hoarfang + Spark fused into Rimestorm (%s); its straight freezing bolt struck the lone lane-1 Murkling above the origin for %.0f HP (expect 22) and raised its freeze meter to %.0f (expect one 10-point hit)"),
			bRsFusedOk ? TEXT("ok") : TEXT("failed"), RsLost, RsFreezeMeterLast);
		TestSteps.Add(S);
	}
	{
		// Resolve the Sunhaven glow well. No motes of its payout value were on the board beforehand; forcing one glow
		// tick makes the well pay out GlowCount motes of that value, so the peak count is the proof it produces glow.
		FStep S; S.Name = TEXT("sunhaven");
		S.bPassed = bShFusedOk && (ShGlowMotes0 == 0) && (ShGlowMotesMax >= 3);
		S.Detail = FString::Printf(TEXT("TwinGlowbud + Basalt fused into Sunhaven (%s); with no %d-value motes on the board beforehand (%d), forcing one glow tick spawned %d of them (expect at least 3 = GlowCount)"),
			bShFusedOk ? TEXT("ok") : TEXT("failed"), ShGlowAmount, ShGlowMotes0, ShGlowMotesMax);
		TestSteps.Add(S);
	}
	{
		// Resolve the rank-up bolt. The leveled Shard Spitter was removed, so the only thing that can damage the
		// isolated lane-0 target at X=8.0 is our one Lv-cap bolt (no splash, no chain): any HP it lost is that bolt,
		// and it must equal base BoltDamage x LevelMult(cap). We also assert the merge reached the cap and refused
		// the over-cap drop, and that the merged unit's HP was rescaled to base HP x LevelMult(cap).
		float RankFinal = RankTargetHealthLast;
		for (const FEnemy& E : Enemies)
			if (RankTarget && E.Piece == RankTarget && !E.bDead) { RankFinal = E.HP + E.Armor + E.Shield; }
		const float RankLost = (RankFinal >= 0.f) ? RankTargetHealth0 - RankFinal : -1.f;
		const float ExpectHP = RankHP0 * LevelMult(PrismConst::MaxDefenderLevel);
		FStep S; S.Name = TEXT("rankup");
		S.bPassed = bRankPlacedOk && RankLevelFinal == PrismConst::MaxDefenderLevel && bRankCapHeld
			&& FMath::IsNearlyEqual(RankHPNow, ExpectHP, 0.5f)
			&& bRankTargetSeen && FMath::IsNearlyEqual(RankLost, RankBoltExpect, 0.5f);
		S.Detail = FString::Printf(TEXT("placed a Lv1 Shard Spitter via the card gesture (%s), dropped its own card to merge it to Lv %d (cap %d, over-cap drop %s); its HP rescaled to %.0f (expect base %.0f x %.2f = %.0f); one Lv-cap bolt cost the isolated lane-0 target %.0f HP (expect %.0f = %.0f x %.2f)"),
			bRankPlacedOk ? TEXT("ok") : TEXT("failed"), RankLevelFinal, PrismConst::MaxDefenderLevel, bRankCapHeld ? TEXT("refused") : TEXT("LEAKED"),
			RankHPNow, RankHP0, LevelMult(PrismConst::MaxDefenderLevel), ExpectHP,
			RankLost, RankBoltExpect, PrismData::Unit(EUnit::Spitter).BoltDamage, LevelMult(PrismConst::MaxDefenderLevel));
		TestSteps.Add(S);
	}
	{
		FStep S; S.Name = TEXT("glovemove");
		S.bPassed = bGlovePlacedOk && bGloveLifted && bGloveMovedOk && GloveMovedPos.Equals(GloveExpectPos, 1.f);
		S.Detail = FString::Printf(TEXT("placed a Glowbud at (4,1) via the card gesture (%s); armed the Move tool and lifted it (%s: source emptied, same live piece carried); dropped it on empty (4,3) (%s: target holds the Glowbud, same piece pointer, source empty, carry/tool cleared); the piece actor sits at the new cell centre (%s)"),
			bGlovePlacedOk ? TEXT("ok") : TEXT("failed"),
			bGloveLifted ? TEXT("ok") : TEXT("failed"),
			bGloveMovedOk ? TEXT("ok") : TEXT("failed"),
			GloveMovedPos.Equals(GloveExpectPos, 1.f) ? TEXT("ok") : TEXT("off"));
		TestSteps.Add(S);
	}
	{
		// pure recipe-table checks: first-match lookup stays unambiguous, ordered pairs are consistent, tiers line up
		const TArray<FRecipe>& Rc = PrismData::Recipes();
		int32 Dupes = 0, BadOrdered = 0, BadUltimate = 0, BadNames = 0;
		int32 TabRows[4] = { 0, 0, 0, 0 };
		for (int32 i = 0; i < Rc.Num(); ++i)
		{
			const int32 Tr = PrismData::Tier(Rc[i].Result);
			if (Tr >= 0 && Tr < 4) TabRows[Tr]++;
			if (Tr == 3 && (PrismData::Tier(Rc[i].A) != 2 || PrismData::Tier(Rc[i].B) != 2)) BadUltimate++;
			for (int32 j = i + 1; j < Rc.Num(); ++j)
			{
				const bool bSame = Rc[i].A == Rc[j].A && Rc[i].B == Rc[j].B;
				const bool bRev = Rc[i].A == Rc[j].B && Rc[i].B == Rc[j].A;
				// the same ordered pair twice, or a reverse pair where either row is unordered, would shadow a row
				if (bSame || (bRev && (!Rc[i].bOrdered || !Rc[j].bOrdered))) Dupes++;
				if (bRev && Rc[i].bOrdered != Rc[j].bOrdered) BadOrdered++;
			}
		}
		for (int32 u = 1; u < (int32)EUnit::Count; ++u)
		{
			const FString& N = PrismData::Unit((EUnit)u).Name;
			if (N.IsEmpty() || N.Contains(TEXT("+")) || N.Contains(TEXT(">"))) BadNames++;
		}
		const bool bTiers = PrismData::Tier(EUnit::Glowbud) == 0 && PrismData::Tier(EUnit::Bastion) == 1
			&& PrismData::Tier(EUnit::Sunhaven) == 2 && PrismData::Tier(EUnit::Quakespire) == 3;
		const int32 MaxTab = FMath::Max3(TabRows[1], TabRows[2], TabRows[3]);
		FStep S; S.Name = TEXT("recipetable");
		S.bPassed = Dupes == 0 && BadOrdered == 0 && BadUltimate == 0 && BadNames == 0 && bTiers && Rc.Num() == 101 && MaxTab <= 2 * 38
			&& TabRows[0] == 0;
		S.Detail = FString::Printf(TEXT("%d recipes (expect 101); duplicate/shadowed pairs %d, ordered pairs with an unordered reverse %d, ultimates without two apex inputs %d, unit names empty or with '+'/'>' %d; Tier(Glowbud/Bastion/Sunhaven/Quakespire) %s; Codex tab rows %d/%d/%d (largest %d, expect <= 76)"),
			Rc.Num(), Dupes, BadOrdered, BadUltimate, BadNames, bTiers ? TEXT("0/1/2/3 ok") : TEXT("WRONG"),
			TabRows[1], TabRows[2], TabRows[3], MaxTab);
		TestSteps.Add(S);
	}
	{
		FStep S; S.Name = TEXT("twinfuse");
		S.bPassed = TwinResult == EUnit::TwinSpitter && TwinLevel == 1 && TwinRecipe == 0
			&& TwinShiftType == EUnit::Spitter && TwinShiftLevel == 2;
		S.Detail = FString::Printf(TEXT("Shard Spitter card dropped on a Shard Spitter gave %s Lv %d with recipe index %d (expect Twin Spitter Lv 1, recipe 0); Shift+drop gave %s Lv %d (expect Shard Spitter Lv 2)"),
			TwinResult == EUnit::None ? TEXT("nothing") : *PrismData::Unit(TwinResult).Name, TwinLevel, TwinRecipe,
			TwinShiftType == EUnit::None ? TEXT("nothing") : *PrismData::Unit(TwinShiftType).Name, TwinShiftLevel);
		TestSteps.Add(S);
	}
	{
		FStep S; S.Name = TEXT("ordered");
		S.bPassed = OrderedGB == EUnit::Glowcairn && OrderedBG == EUnit::Beaconrock;
		S.Detail = FString::Printf(TEXT("Glowbud placed + Basalt dropped gave %s (expect Glowcairn); Basalt placed + Glowbud dropped gave %s (expect Beaconrock)"),
			OrderedGB == EUnit::None ? TEXT("nothing") : *PrismData::Unit(OrderedGB).Name,
			OrderedBG == EUnit::None ? TEXT("nothing") : *PrismData::Unit(OrderedBG).Name);
		TestSteps.Add(S);
	}
	{
		const EUnit Gs = PrismData::FuseResult(EUnit::Glowbud, EUnit::Spitter);
		const EUnit Bs = PrismData::FuseResult(EUnit::Basalt, EUnit::Spitter);
		FStep S; S.Name = TEXT("helpshot-intact");
		S.bPassed = Gs == EUnit::Sunlance && Bs == EUnit::Bastion;
		S.Detail = FString::Printf(TEXT("Glowbud + Shard Spitter -> %s (expect Sunlance); Basalt + Shard Spitter -> %s (expect Bastion)"),
			Gs == EUnit::None ? TEXT("nothing") : *PrismData::Unit(Gs).Name, Bs == EUnit::None ? TEXT("nothing") : *PrismData::Unit(Bs).Name);
		TestSteps.Add(S);
	}
	{
		FStep S; S.Name = TEXT("alternate");
		S.bPassed = AltResult == EUnit::Glaciermine && bAltIdxFused && !bAltFirstFused && AltWaysKnown == 1 && AltWaysTotal == 2;
		S.Detail = FString::Printf(TEXT("Rime card on a CryoTrap gave %s (expect Glaciermine); CryoTrap+Rime fused %s, CryoTrap+Spark fused %s (expect yes/no); ways %d/%d (expect 1/2)"),
			AltResult == EUnit::None ? TEXT("nothing") : *PrismData::Unit(AltResult).Name,
			bAltIdxFused ? TEXT("yes") : TEXT("no"), bAltFirstFused ? TEXT("yes") : TEXT("no"), AltWaysKnown, AltWaysTotal);
		TestSteps.Add(S);
	}
	{
		FStep S; S.Name = TEXT("ultimate");
		S.bPassed = UltType == EUnit::Stormlattice && UltSrcType == EUnit::None && FMath::IsNearlyEqual(UltGlow, 650.f)
			&& UltFusionsDelta == 1 && bUltCarryCleared && bUltRefusedOk;
		S.Detail = FString::Printf(TEXT("Rimestorm carried onto Voltstorm gave %s, source tile %s (expect Stormlattice, empty); glow %.0f (expect 650); fusions %+d (expect +1); carry cleared %s; Glowbud onto the ultimate refused and still held %s"),
			UltType == EUnit::None ? TEXT("nothing") : *PrismData::Unit(UltType).Name,
			UltSrcType == EUnit::None ? TEXT("empty") : *PrismData::Unit(UltSrcType).Name,
			UltGlow, UltFusionsDelta, bUltCarryCleared ? TEXT("yes") : TEXT("no"), bUltRefusedOk ? TEXT("yes") : TEXT("no"));
		TestSteps.Add(S);
	}
	{
		// pure: the v2 key round-trips for every recipe; a legacy name line marks only the first recipe with that result
		const TArray<FRecipe>& Rc = PrismData::Recipes();
		int32 BadKeys = 0;
		for (int32 i = 0; i < Rc.Num(); ++i) if (PrismData::RecipeFromKey(PrismData::RecipeKey(i)) != i) BadKeys++;
		TArray<bool> Legacy;
		PrismData::ParseDiscovered({ TEXT("Sunlance") }, Legacy);
		int32 FirstSun = -1, LegacyMarked = 0;
		for (int32 i = 0; i < Rc.Num(); ++i) if (Rc[i].Result == EUnit::Sunlance) { FirstSun = i; break; }
		for (const bool b : Legacy) if (b) LegacyMarked++;
		const bool bLegacyOk = Legacy.Num() == Rc.Num() && LegacyMarked == 1 && Legacy.IsValidIndex(FirstSun) && Legacy[FirstSun];
		TArray<bool> Some; Some.Init(false, Rc.Num());
		for (int32 i = 0; i < Rc.Num(); i += 5) Some[i] = true;
		TArray<FString> Lines; PrismData::SerializeDiscovered(Some).ParseIntoArrayLines(Lines);
		TArray<bool> Back; PrismData::ParseDiscovered(Lines, Back);
		const bool bRoundTrip = Back == Some && Lines.Num() > 0 && Lines[0] == TEXT("#v2");
		FStep S; S.Name = TEXT("discovered-v2");
		S.bPassed = BadKeys == 0 && bLegacyOk && bRoundTrip;
		S.Detail = FString::Printf(TEXT("RecipeKey round-trip failures %d of %d; legacy \"Sunlance\" marked %d recipe(s), first Sunlance row %s; v2 save/load round-trip %s"),
			BadKeys, Rc.Num(), LegacyMarked, bLegacyOk ? TEXT("marked") : TEXT("WRONG"), bRoundTrip ? TEXT("ok") : TEXT("WRONG"));
		TestSteps.Add(S);
	}
	{
		// the level name in the mode label, the roof and raft rules through CanStandOn, and the two new card-key labels
		const int32 SavedLevel = CampaignLevel;
		const EBoard SavedBoard = CurBoard;
		CampaignLevel = 6;
		const FString Mn = ModeName();
		const bool bModeOk = PrismData::Levels().IsValidIndex(6) && Mn.Contains(PrismData::Levels()[6].Name);
		CampaignLevel = SavedLevel;
		int32 Raft = 0; FString Why;
		CurBoard = EBoard::Roof;
		const bool bRoofRefused = !CanStandOn(1, 0, EUnit::Spitter, true, -1, Raft, Why);
		CurBoard = EBoard::Water;
		int32 RaftLand = -1, RaftWater = -1;
		CanStandOn(PrismConst::WaterRowA, 0, EUnit::Glowbud, true, 0, RaftLand, Why);
		CanStandOn(PrismConst::WaterRowA, 0, EUnit::Glowbud, true, PrismConst::WaterRowB, RaftWater, Why);
		CurBoard = SavedBoard;
		const bool bKeys = FString(PrismData::CardKeyLabel(11)) == TEXT("=") && FString(PrismData::CardKeyLabel(12)) == TEXT("Bk")
			&& PrismData::NumCardKeys >= PrismData::CardUnits().Num() && FString(PrismData::CardKeyLabel(PrismData::CardUnits().Num() - 1)).Len() > 0;
		FStep S; S.Name = TEXT("leftovers");
		S.bPassed = bModeOk && bRoofRefused && RaftLand == PrismConst::RaftCost && RaftWater == 0 && bKeys;
		S.Detail = FString::Printf(TEXT("mode label \"%s\" names level 7 %s; Shard Spitter on bare roof refused %s; glove raft land->water %d (expect %d), water->water %d (expect 0); card keys 11/12 \"%s\"/\"%s\" (expect = / Bk), last card %d key \"%s\""),
			*Mn, bModeOk ? TEXT("yes") : TEXT("no"), bRoofRefused ? TEXT("yes") : TEXT("no"), RaftLand, PrismConst::RaftCost, RaftWater,
			PrismData::CardKeyLabel(11), PrismData::CardKeyLabel(12), PrismData::CardUnits().Num() - 1, PrismData::CardKeyLabel(PrismData::CardUnits().Num() - 1));
		TestSteps.Add(S);
	}
	{
		// Codex tabs: every recipe on exactly one tab, the rects shared by drawing and hit-testing stay
		// inside the book, and clicks/keys switch tab, select a row, and close only outside the panel
		const bool bWasBook = bBook, bWasMurk = bBookMurk, bWasKeeps = bBookKeeps; const int32 WasTab = BookTab, WasSel = BookSel, WasNew = NewlyDiscovered, WasPage = BookPage;
		bBookMurk = false; bBookKeeps = false; BookPage = 0;
		int32 Sizes[BookTabs] = { 0, 0, 0 }, Sum = 0, Largest = 0;
		int32 MostPages = 0;
		for (int32 t = 0; t < BookTabs; ++t)
		{
			Sizes[t] = BookRows(t).Num(); Sum += Sizes[t]; Largest = FMath::Max(Largest, Sizes[t]);
			MostPages = FMath::Max(MostPages, BookPages(t));
		}
		// per page: every tab fits its pages, and no page holds more than the two index columns
		bool bPagesFit = MostPages <= 2;
		for (int32 t = 0; t < BookTabs; ++t)
			bPagesFit &= Sizes[t] <= BookPages(t) * BookPageRows && Sizes[t] > (BookPages(t) - 1) * BookPageRows;
		const FBox2D Panel = BookPanelRect();
		bool bRectsOk = BookTabRect(BookTabs - 1).Max.Y <= BookRowRect(0).Min.Y;
		for (int32 t = 0; t < BookTabs; ++t) bRectsOk &= Panel.IsInside(BookTabRect(t).Min) && Panel.IsInside(BookTabRect(t).Max);
		for (int32 Slot = 0; Slot < 2 * BookRowsPerCol; ++Slot) bRectsOk &= Panel.IsInside(BookRowRect(Slot).Min) && Panel.IsInside(BookRowRect(Slot).Max);
		bBook = true; BookTab = 0; BookSel = -1; NewlyDiscovered = -1;
		HandleBookClick(BookTabRect(1).GetCenter());
		const bool bTabClick = BookTab == 1 && BookSel == -1 && BookFeatured() == BookRows(1)[0];
		HandleBookClick(BookRowRect(3).GetCenter());
		const bool bRowClick = BookSel == BookRows(1)[3] && BookFeatured() == BookSel;
		BookStep(+1);
		const bool bStep = BookSel == BookRows(1)[4];
		BookTurn(+1);
		const bool bTurn = BookTab == 2 && BookFeatured() == BookRows(2)[0];
		HandleBookClick(FVector2D(Panel.Max.X - 40.f, Panel.GetCenter().Y));   // on the page, off any control
		const bool bStayed = bBook;
		HandleBookClick(Panel.Min - FVector2D(10.f, 10.f));
		const bool bClosed = !bBook;
		bBook = bWasBook; BookTab = WasTab; BookSel = WasSel; NewlyDiscovered = WasNew; BookPage = WasPage; bBookMurk = bWasMurk; bBookKeeps = bWasKeeps;
		FStep S; S.Name = TEXT("codex");
		S.bPassed = Sum == PrismData::CodexCount() && bPagesFit && bRectsOk && bTabClick && bRowClick && bStep && bTurn && bStayed && bClosed;
		S.Detail = FString::Printf(TEXT("tabs %d/%d/%d rows (sum %d of %d, largest %d, %d per page, pages fit %s); rects inside the book %s; tab click %s, row click %s, Down %s, Right %s, click on page keeps it open %s, click outside closes %s"),
			Sizes[0], Sizes[1], Sizes[2], Sum, PrismData::CodexCount(), Largest, BookPageRows, bPagesFit ? TEXT("ok") : TEXT("NO"), bRectsOk ? TEXT("ok") : TEXT("NO"),
			bTabClick ? TEXT("ok") : TEXT("failed"), bRowClick ? TEXT("ok") : TEXT("failed"), bStep ? TEXT("ok") : TEXT("failed"),
			bTurn ? TEXT("ok") : TEXT("failed"), bStayed ? TEXT("yes") : TEXT("no"), bClosed ? TEXT("yes") : TEXT("no"));
		TestSteps.Add(S);
	}
	{
		// Facets: the pure award and shop numbers, the Meta.txt round trip, the CompleteLevel award,
		// buying ranks (keys and the shared buy-button rect), and the one overlay-closing helper
		const int32 F0 = PrismData::FacetsForClear(0, true), F14 = PrismData::FacetsForClear(14, true), R14 = PrismData::FacetsForClear(14, false);
		int32 FirstSum = 0, ShopSum = 0;
		// the first-clear sum covers the fifteen core levels; appended trials (Shardfield on) are checked on their own
		const int32 CoreLevels = FMath::Min(15, PrismData::Levels().Num());
		for (int32 L = 0; L < CoreLevels; ++L) FirstSum += PrismData::FacetsForClear(L, true);
		int32 AscentSum = 0;   // the three appended levels pay 40 + 42 + 44 on first clear
		for (int32 L = CoreLevels; L < PrismData::ClassicLevels; ++L) AscentSum += PrismData::FacetsForClear(L, true);
		int32 WorldSum = 0;    // the twelve Emberwaste and Driftspan levels pay 46 .. 68 on first clear
		for (int32 L = PrismData::ClassicLevels; L < PrismData::Levels().Num(); ++L) WorldSum += PrismData::FacetsForClear(L, true);
		const bool bAscent = PrismData::Levels().Num() == 30 && AscentSum == 126 && WorldSum == 684;
		for (int32 R = 0; R < PrismData::ItemMaxRank; ++R) ShopSum += PrismData::NumItems * PrismData::ShopCost(R);
		const bool bCostEnd = PrismData::ShopCost(PrismData::ItemMaxRank) < 0;
		FMeta M0; M0.Facets = 123; M0.Ranks[0] = 1; M0.Ranks[1] = 3; M0.Ranks[2] = 0;
		FMeta M1;
		const bool bParsed = PrismData::ParseMeta(PrismData::SerializeMeta(M0), M1);
		const bool bRound = bParsed && M1.Facets == 123 && M1.Ranks[0] == 1 && M1.Ranks[1] == 3 && M1.Ranks[2] == 0;
		FMeta M2;
		const bool bGarbage = !PrismData::ParseMeta(TEXT("hello\nnot=a key\n"), M2) && M2.Facets == 0;
		FMeta M3;
		const bool bClamp = PrismData::ParseMeta(TEXT("zzz=4\nfacets=-5\nitem.lens=9\nitem.quick=2\n"), M3) && M3.Facets == 0 && M3.Ranks[0] == 3 && M3.Ranks[1] == 0 && M3.Ranks[2] == 2;

		const int32 WasLevel = CampaignLevel, WasCleared = CampaignCleared, WasFacets = Facets, WasAward = LastFacetAward;
		const int32 WasRanks[3] = { ItemRanks[0], ItemRanks[1], ItemRanks[2] };
		bool* const Ov[] = { &bHelp, &bScores, &bGraphics, &bDifficulty, &bPuzzle, &bCampaign, &bShop };
		bool WasOv[UE_ARRAY_COUNT(Ov)];
		for (int32 i = 0; i < UE_ARRAY_COUNT(Ov); ++i) { WasOv[i] = *Ov[i]; *Ov[i] = false; }
		Facets = 0;
		CampaignLevel = 0; CampaignCleared = 0; CompleteLevel();
		const int32 AwardFirst = LastFacetAward;
		CampaignLevel = 14; CampaignCleared = PrismData::Levels().Num(); CompleteLevel();
		const int32 AwardReplay = LastFacetAward, AfterTwo = Facets;
		ItemRanks[0] = ItemRanks[1] = ItemRanks[2] = 0;
		Facets = 60;
		const bool bBuy1 = BuyItem(0) && Facets == 40 && ItemRanks[0] == 1;
		const bool bShort = !BuyItem(0) && Facets == 40 && ItemRanks[0] == 1;   // rank 2 costs 50
		Facets = 1000;
		BuyItem(2); BuyItem(2); BuyItem(2);
		const bool bMaxed = ItemRanks[2] == 3 && Facets == 830 && !BuyItem(2) && Facets == 830;
		bool bRectsOk = true;
		for (int32 k = 0; k < PrismData::NumItems; ++k) bRectsOk &= ShopPanelRect().IsInside(ShopBuyRect(k).Min) && ShopPanelRect().IsInside(ShopBuyRect(k).Max);
		bShop = true; Facets = 20;
		HandleClick(ShopBuyRect(1).GetCenter());
		const bool bClickBuy = ItemRanks[1] == 1 && Facets == 0 && bShop;
		HandleCancel();
		const bool bCancel = !bShop;
		bHelp = bScores = bPuzzle = bShop = true;
		CloseTitleOverlays(&bShop);
		const bool bClose = bShop && !bHelp && !bScores && !bPuzzle;
		// opened from the Campaign map, the shop closes back onto the map (by toggle and by cancel); from the title it does not
		const EPhase WasPhase = Phase;
		Phase = EPhase::Title;
		bShop = false; bCampaign = true; ToggleShop();
		const bool bMapOpen = bShop && !bCampaign;
		ToggleShop();
		const bool bMapBack = !bShop && bCampaign;
		ToggleShop(); HandleCancel();
		const bool bMapCancel = !bShop && bCampaign;
		bCampaign = false; ToggleShop(); ToggleShop();
		const bool bTitleBack = !bShop && !bCampaign;
		Phase = WasPhase;
		CampaignLevel = WasLevel; CampaignCleared = WasCleared; Facets = WasFacets; LastFacetAward = WasAward;
		for (int32 k = 0; k < 3; ++k) ItemRanks[k] = WasRanks[k];
		for (int32 i = 0; i < UE_ARRAY_COUNT(Ov); ++i) *Ov[i] = WasOv[i];

		FStep S; S.Name = TEXT("facets");
		S.bPassed = F0 == 10 && F14 == 38 && R14 == 7 && FirstSum == 360 && bAscent && ShopSum == 510 && bCostEnd && bRound && bGarbage && bClamp
			&& AwardFirst == 10 && AwardReplay == 7 && AfterTwo == 17 && bBuy1 && bShort && bMaxed && bRectsOk && bClickBuy && bCancel && bClose
			&& bMapOpen && bMapBack && bMapCancel && bTitleBack;
		S.Detail = FString::Printf(TEXT("FacetsForClear 0/first %d (10), 14/first %d (38), 14/replay %d (7); first clears sum %d (360), appended levels %d (126), Ember/Drift levels %d (684) of %d levels (30); shop total %d (510), past max %s; meta round trip %s, garbage ignored %s, unknown key + clamp %s; CompleteLevel award first %d replay %d total %d (17); buy %s, short refused %s, max refused %s; buy rects in panel %s, click buys %s, Esc closes %s; CloseTitleOverlays %s; shop from map returns to map %s, by cancel %s, from title stays on title %s"),
			F0, F14, R14, FirstSum, AscentSum, WorldSum, PrismData::Levels().Num(), ShopSum, bCostEnd ? TEXT("-1") : TEXT("WRONG"), bRound ? TEXT("ok") : TEXT("WRONG"), bGarbage ? TEXT("ok") : TEXT("WRONG"),
			bClamp ? TEXT("ok") : TEXT("WRONG"), AwardFirst, AwardReplay, AfterTwo, bBuy1 ? TEXT("ok") : TEXT("failed"), bShort ? TEXT("ok") : TEXT("failed"),
			bMaxed ? TEXT("ok") : TEXT("failed"), bRectsOk ? TEXT("ok") : TEXT("NO"), bClickBuy ? TEXT("ok") : TEXT("failed"), bCancel ? TEXT("ok") : TEXT("failed"),
			bClose ? TEXT("ok") : TEXT("failed"), (bMapOpen && bMapBack) ? TEXT("ok") : TEXT("failed"), bMapCancel ? TEXT("ok") : TEXT("failed"),
			bTitleBack ? TEXT("ok") : TEXT("failed"));
		TestSteps.Add(S);
	}
	{
		FStep S; S.Name = TEXT("items");
		S.bPassed = bItemsOk;
		S.Detail = ItemsDetail.IsEmpty() ? FString(TEXT("item checks did not run")) : ItemsDetail;
		TestSteps.Add(S);
	}
	{
		FStep S; S.Name = TEXT("hud");
		S.bPassed = bHudDrewGlow && bHudDrewCards && bHudDrewWave;
		S.Detail = FString::Printf(TEXT("glow counter %s, card bar %s, wave progress %s"),
			bHudDrewGlow ? TEXT("drawn") : TEXT("missing"), bHudDrewCards ? TEXT("drawn") : TEXT("missing"), bHudDrewWave ? TEXT("drawn") : TEXT("missing"));
		TestSteps.Add(S);
	}

	{
		// EMode is append-only: HighScores.csv stores the int, so old rows must keep their meaning
		const bool bInts = (int32)EMode::Standard == 0 && (int32)EMode::BossRush == 1 && (int32)EMode::Endless == 2
			&& (int32)EMode::Puzzle == 3 && (int32)EMode::Survival == 4 && (int32)EMode::Trial == 5;
		FScore A, B, C, Junk;
		const bool bRowA = ParseScoreLine(TEXT("1200,4,3,40,300,0,2026-12-01"), A) && A.Mode == EMode::Survival && A.Reached == 3 && A.Points == 1200;
		const bool bRowB = ParseScoreLine(TEXT("50,5,1,2,30,1,2026-12-01"), B) && B.Mode == EMode::Trial && B.bWon;
		const bool bRowC = ParseScoreLine(TEXT("70,9,1,2,30,0,2026-12-01"), C) && C.Mode == EMode::Trial;   // out of range clamps to the last mode
		const bool bHeader = !ParseScoreLine(TEXT("points,mode,reached,kills,seconds,won,date"), Junk);
		FStep S; S.Name = TEXT("modes_enum_stable");
		S.bPassed = bInts && bRowA && bRowB && bRowC && bHeader;
		S.Detail = FString::Printf(TEXT("enum ints 0..5 %s; survival row %s, trial row %s, mode 9 clamps to Trial %s, header skipped %s"),
			bInts ? TEXT("ok") : TEXT("CHANGED"), bRowA ? TEXT("ok") : TEXT("failed"), bRowB ? TEXT("ok") : TEXT("failed"),
			bRowC ? TEXT("ok") : TEXT("failed"), bHeader ? TEXT("ok") : TEXT("failed"));
		TestSteps.Add(S);
	}
	{
		// the Standard wave pool from the fixed seed must not move when new modes add their own RNG streams
		const FRandomStream WasRng = Rng;
		const TArray<FPendingSpawn> WasPending = Pending;
		const float WasHealth = WaveHealth, WasThreshold = WaveThreshold;
		const EMode WasMode = Mode;
		const int32 WasLevel = CampaignLevel, WasTotal = TotalWaves, WasCols = FieldCols;
		const bool WasDaily = bDailyRun;
		const EDifficulty WasDiff = CurDifficulty;
		const EMutator WasMut = CurMutator;
		const FString WasBanner = Banner; const float WasBannerLeft = BannerLeft; const FLinearColor WasBannerColor = BannerColor;
		Mode = EMode::Standard; CampaignLevel = -1; TotalWaves = 99; FieldCols = PrismConst::Cols;
		bDailyRun = false; CurDifficulty = EDifficulty::Normal; CurMutator = EMutator::None;
		BeltRng.Initialize(1); SurvRng.Initialize(2); BossRng.Initialize(3);   // drawing on the side streams must not matter
		BeltRng.GetFraction(); SurvRng.GetFraction(); BossRng.GetFraction();
		Rng.Initialize(20261103);
		FString Trace;
		int32 Count = 0;
		for (int32 W = 1; W <= 5; ++W)
		{
			Pending.Reset();
			SpawnWave(W);
			for (const FPendingSpawn& P : Pending) { Trace += FString::Printf(TEXT("%d:%d;"), (int32)P.Type, P.Row); ++Count; }
			Trace += TEXT("|");
		}
		const uint32 Hash = FCrc::StrCrc32(*Trace);
		const uint32 Expected = 1632976040u;   // recorded when the modes landed (12 spawns); SpawnWave itself is unchanged
		Rng = WasRng; Pending = WasPending; WaveHealth = WasHealth; WaveThreshold = WasThreshold;
		Mode = WasMode; CampaignLevel = WasLevel; TotalWaves = WasTotal; FieldCols = WasCols;
		bDailyRun = WasDaily; CurDifficulty = WasDiff; CurMutator = WasMut;
		Banner = WasBanner; BannerLeft = WasBannerLeft; BannerColor = WasBannerColor;
		FStep S; S.Name = TEXT("std_pool_stable");
		S.bPassed = Hash == Expected && Count > 0;
		S.Detail = FString::Printf(TEXT("waves 1-5 from seed 20261103: %d spawns, crc %u (expected %u)"), Count, Hash, Expected);
		TestSteps.Add(S);
	}
	{
		// the Daily is the same run on every launch that day: title-demo ticks (which draw on the main Rng)
		// must not shift its waves, a Frontier pick must not widen it, and its score row says Daily
		const EPhase WasPhase = Phase;
		const bool WasFrontier = bFrontier;
		const int32 WasOverride = DailyDateOverride;
		const float WasGlow = Glow, WasWaveTimer = WaveTimer; const int32 WasTotalWaves = TotalWaves; const EBoard WasBoard = CurBoard;
		const FString WasBanner = Banner; const float WasBannerLeft = BannerLeft; const FLinearColor WasBannerColor = BannerColor;
		DailyDateOverride = 20261229;
		auto Run = [this](int32 Burn) -> FString
		{
			for (int32 k = 0; k < Burn; ++k) Rng.FRand();   // stands in for title-demo ticks before the click
			ClearRun(); Phase = EPhase::Title; bFrontier = true;
			StartDaily();
			FString T = FString::Printf(TEXT("cols%d;"), FieldCols);
			for (int32 W = 1; W <= 5; ++W)
			{
				Pending.Reset();
				SpawnWave(W);
				for (const FPendingSpawn& P : Pending) T += FString::Printf(TEXT("%d:%d:%.2f;"), (int32)P.Type, P.Row, P.Delay);
				T += FString::Printf(TEXT("t%.1f|"), WaveThreshold);
			}
			return T;
		};
		const FString A = Run(0), B = Run(777);
		const bool bDaily = bDailyRun, bStd = FieldCols == PrismConst::Cols, bFrontierKept = bFrontier;
		ClearRun(); Pending.Reset();
		Phase = WasPhase; bFrontier = WasFrontier; DailyDateOverride = WasOverride; Mode = EMode::Standard;
		Glow = WasGlow; WaveTimer = WasWaveTimer; TotalWaves = WasTotalWaves; CurBoard = WasBoard;
		FieldCols = PrismConst::Cols; BuildField();
		Banner = WasBanner; BannerLeft = WasBannerLeft; BannerColor = WasBannerColor;
		FScore D, Old;
		const bool bFlagRow = ParseScoreLine(TEXT("900,0,7,30,200,0,2026-12-29,1"), D) && D.bDaily;
		const bool bOldRow = ParseScoreLine(TEXT("900,0,7,30,200,0,2026-12-29"), Old) && !Old.bDaily;
		FStep S; S.Name = TEXT("daily_deterministic");
		S.bPassed = A == B && !A.IsEmpty() && bDaily && bStd && bFrontierKept && bFlagRow && bOldRow;
		S.Detail = FString::Printf(TEXT("waves 1-5 after 0 vs 777 demo draws %s, daily %d, standard width %d, Frontier choice kept %d, daily row %d, old row %d"),
			A == B ? TEXT("match") : TEXT("DIFFER"), (int32)bDaily, (int32)bStd, (int32)bFrontierKept, (int32)bFlagRow, (int32)bOldRow);
		TestSteps.Add(S);
	}
	{
		// a Daily restarted after midnight replays the day it started on (pause Restart, R confirm and the
		// end-screen retry all route through HandleRestart); a fresh launch from the title reads the new day
		const EPhase WasPhase = Phase;
		const bool WasFrontier = bFrontier;
		const int32 WasOverride = DailyDateOverride;
		const float WasGlow = Glow, WasWaveTimer = WaveTimer; const int32 WasTotalWaves = TotalWaves; const EBoard WasBoard = CurBoard;
		const FString WasBanner = Banner; const float WasBannerLeft = BannerLeft; const FLinearColor WasBannerColor = BannerColor;
		DailyDateOverride = 20261229;   // day N; the override is the date source the Daily reads
		ClearRun(); Phase = EPhase::Title;
		StartDaily();
		const int32 DayN = DailyRunSeed;
		const EMutator MutN = DailyMutator();
		DailyDateOverride = 20261230;   // the clock passes midnight mid-run
		const bool bRunKeeps = DailySeedToday() == DayN && DailyMutator() == MutN;
		HandleRestart();                // pause-menu Restart / confirmed R
		const bool bRestartKeeps = bDailyRun && DailyRunSeed == DayN && DailyMutator() == MutN && RunScoreDate() == TEXT("2026-12-29");
		Phase = EPhase::Lost;
		HandleRestart();                // retry from the end screen
		const bool bRetryKeeps = bDailyRun && Phase == EPhase::Playing && DailyRunSeed == DayN;
		ClearRun(); Phase = EPhase::Title;
		StartDaily();                   // a new Daily from the menu takes today
		const bool bFreshNew = bDailyRun && DailyRunSeed == 20261230 && RunScoreDate() == TEXT("2026-12-30");
		ClearRun(); Pending.Reset();
		Phase = WasPhase; bFrontier = WasFrontier; DailyDateOverride = WasOverride; Mode = EMode::Standard;
		Glow = WasGlow; WaveTimer = WasWaveTimer; TotalWaves = WasTotalWaves; CurBoard = WasBoard;
		FieldCols = PrismConst::Cols; BuildField();
		Banner = WasBanner; BannerLeft = WasBannerLeft; BannerColor = WasBannerColor;
		FStep S; S.Name = TEXT("daily_restart_keeps_day");
		S.bPassed = DayN == 20261229 && bRunKeeps && bRestartKeeps && bRetryKeeps && bFreshNew;
		S.Detail = FString::Printf(TEXT("started %d, past midnight run keeps %d, restart keeps day and score date %d, end-screen retry keeps %d, fresh launch takes new day %d"),
			DayN, (int32)bRunKeeps, (int32)bRestartKeeps, (int32)bRetryKeeps, (int32)bFreshNew);
		TestSteps.Add(S);
	}
	{
		// batch C: the Daily deals a seeded board, six cards and a guest foe. The same day always gives the same
		// plan, the days differ, every loadout can hit a foe (on the Roof, only lobbers and non-shooters), a
		// water-only guest needs a water board, and StartDaily applies the plan (board, tray, wave roll, pill)
		const EPhase WasPhase = Phase;
		const bool WasFrontier = bFrontier;
		const int32 WasOverride = DailyDateOverride;
		const float WasGlow = Glow, WasWaveTimer = WaveTimer; const int32 WasTotalWaves = TotalWaves; const EBoard WasBoard = CurBoard;
		const FString WasBanner = Banner; const float WasBannerLeft = BannerLeft; const FLinearColor WasBannerColor = BannerColor;
		const TArray<EUnit>& Cards = PrismData::CardUnits();
		const FDailyPlan P1 = DailyPlanFor(20261229), P2 = DailyPlanFor(20261229);
		const bool bSame = P1.Board == P2.Board && P1.Loadout == P2.Loadout && P1.Foe == P2.Foe;
		TSet<FString> Sigs; TSet<int32> BoardsSeen;
		int32 ShapeBad = 0, RoofBad = 0, FoeBad = 0, RoofDays = 0;
		for (int32 d = 0; d < 56; ++d)
		{
			const int32 Seed = 20270000 + (1 + d / 28) * 100 + 1 + d % 28;
			const FDailyPlan P = DailyPlanFor(Seed);
			BoardsSeen.Add((int32)P.Board);
			FString Sig = FString::Printf(TEXT("%d:%d:"), (int32)P.Board, (int32)P.Foe);
			bool bShoots = false, bSorted = true;
			for (int32 i = 0; i < P.Loadout.Num(); ++i)
			{
				const int32 c = P.Loadout[i];
				Sig += FString::Printf(TEXT("%d,"), c);
				if (!Cards.IsValidIndex(c)) { ++ShapeBad; continue; }
				if (i > 0 && P.Loadout[i - 1] >= c) bSorted = false;
				const FUnitDef& U = PrismData::Unit(Cards[c]);
				bShoots |= U.Bolts > 0;
				if (P.Board == EBoard::Roof && c != 0 && !U.bLobbed && U.Bolts > 0) ++RoofBad;
			}
			Sigs.Add(Sig);
			RoofDays += P.Board == EBoard::Roof;
			if (P.Loadout.Num() != 6 || !P.Loadout.Contains(0) || !bSorted || !bShoots) ++ShapeBad;
			if (P.Foe == EEnemy::Count || (PrismData::Enemy(P.Foe).bWaterOnly && P.Board != EBoard::Water)) ++FoeBad;
		}
		DailyDateOverride = 20261229;
		ClearRun(); Phase = EPhase::Title;
		StartDaily();
		const FDailyPlan Today = DailyPlanFor(DailySeedToday());
		const bool bApplied = bDailyRun && CurBoard == Today.Board && DailyLoadout == Today.Loadout && DailyFoe == Today.Foe;
		int32 Outside = -1;
		for (int32 c = 0; c < Cards.Num(); ++c) if (!Today.Loadout.Contains(c)) { Outside = c; break; }
		bool bTray = Outside >= 0 && !CardAllowed(Outside) && !CardAwaitsCampaign(Outside);
		for (int32 c : Today.Loadout) bTray &= CardAllowed(c);
		TArray<EEnemy> Pool2, Pool3;
		WavePool(2, Pool2); WavePool(3, Pool3);
		const bool bGuest = Pool3.Contains(Today.Foe) && (Pool2.Num() < Pool3.Num() || Pool2.Contains(Today.Foe));
		const FString Pill = DailyPillLabel(), Line = DailyPlanLine();
		const bool bPill = Pill.Contains(PrismData::Board(Today.Board).Name) && Line.Contains(PrismData::Enemy(Today.Foe).Name);
		ClearRun(); Pending.Reset();
		const bool bCleared = DailyLoadout.Num() == 0 && DailyFoe == EEnemy::Count;
		Phase = WasPhase; bFrontier = WasFrontier; DailyDateOverride = WasOverride; Mode = EMode::Standard;
		Glow = WasGlow; WaveTimer = WasWaveTimer; TotalWaves = WasTotalWaves; CurBoard = WasBoard;
		FieldCols = PrismConst::Cols; BuildField();
		Banner = WasBanner; BannerLeft = WasBannerLeft; BannerColor = WasBannerColor;
		FStep S; S.Name = TEXT("daily_plan");
		S.bPassed = bSame && Sigs.Num() >= 40 && BoardsSeen.Num() >= 3 && ShapeBad == 0 && RoofBad == 0 && FoeBad == 0
			&& bApplied && bTray && bGuest && bPill && bCleared;
		S.Detail = FString::Printf(TEXT("same day same plan %d; 56 days: %d distinct plans, %d boards, %d Roof days, bad loadouts %d, Roof shooters %d, bad guests %d; StartDaily applies board/cards/guest %d, tray deals only the six %d, guest rolls from wave 3 %d, pill \"%s\" and hover line name it %d, ClearRun drops it %d"),
			(int32)bSame, Sigs.Num(), BoardsSeen.Num(), RoofDays, ShapeBad, RoofBad, FoeBad, (int32)bApplied, (int32)bTray, (int32)bGuest, *Pill, (int32)bPill, (int32)bCleared);
		TestSteps.Add(S);
	}
	{
		// batch C: the Daily streak and payout. The first win of a day pays 8 + streak (capped at +7), the same day
		// again pays nothing, the next calendar day (across a year end) grows the streak, a missed day restarts
		// it, 3 days grows a Geode nodule; on the Director a won Daily pays Facets once and keeps the best score
		FMeta M; bool bMs = false;
		const int32 A1 = PrismData::DailyWin(M, 20261229, bMs);
		const int32 A1b = PrismData::DailyWin(M, 20261229, bMs);
		const int32 A2 = PrismData::DailyWin(M, 20261230, bMs);
		const bool bTwo = M.DailyStreak == 2 && !bMs;
		const int32 A3 = PrismData::DailyWin(M, 20261231, bMs);
		const bool bNodule = bMs && !(M.Geode == FGeode());
		const int32 A4 = PrismData::DailyWin(M, 20270101, bMs);
		const bool bAlive = PrismData::DailyStreakNow(M, 20270102) == 4 && PrismData::DailyStreakNow(M, 20270103) == 0;
		const int32 A5 = PrismData::DailyWin(M, 20270105, bMs);
		const bool bReset = M.DailyStreak == 1 && M.DailyPeak == 4 && M.DailyLast == 20270105;
		const int32 AOld = PrismData::DailyWin(M, 20270104, bMs);
		const bool bNoBack = AOld == 0 && M.DailyLast == 20270105 && M.DailyStreak == 1;
		FMeta Long; Long.DailyLast = 20261228; Long.DailyStreak = 20;
		const int32 ACap = PrismData::DailyWin(Long, 20261229, bMs);
		const bool bPrev = PrismData::DailyPrevDay(20270301) == 20270228 && PrismData::DailyPrevDay(20280301) == 20280229
			&& PrismData::DailyPrevDay(20270101) == 20261231 && PrismData::DailyPrevDay(123) == 0;
		const bool bPure = A1 == 9 && A1b == 0 && A2 == 10 && bTwo && A3 == 11 && bNodule && A4 == 12 && bAlive && A5 == 9 && bReset && bNoBack && ACap == 15 && bPrev;
		// the Director: DailyEnded pays once a day, counts every win and keeps the best score
		const int32 WasFacets = Facets, WasLast = DailyLast, WasStreak = DailyStreak, WasPeak = DailyPeak, WasBest = DailyBest, WasBestDate = DailyBestDate;
		const int32 WasSeed = DailyRunSeed, WasAward = LastDailyAward; const FGeode WasGeode = Geode; const FRecords WasRecords = Records;
		const FString WasBanner = Banner; const float WasBannerLeft = BannerLeft; const FLinearColor WasBannerColor = BannerColor; const int32 WasPri = BannerPri;
		const FString WasParked = ParkedBanner; const float WasParkedLeft = ParkedLeft; const FLinearColor WasParkedColor = ParkedColor; const int32 WasParkedPri = ParkedPri;
		DailyLast = DailyStreak = DailyPeak = DailyBest = DailyBestDate = 0; DailyRunSeed = 20261229;
		const int32 F0 = Facets, W0 = Records.DailyWins;
		const int32 D1 = DailyEnded(true, 500);
		const bool bFirst = D1 == 9 && LastDailyAward == 9 && Facets == F0 + 9 && DailyBest == 500 && DailyBestDate == 20261229 && DailyStreak == 1;
		const int32 D2 = DailyEnded(true, 300);
		const bool bAgain = D2 == 0 && LastDailyAward == 0 && Facets == F0 + 9 && DailyBest == 500 && Records.DailyWins == W0 + 2;
		const int32 D3 = DailyEnded(false, 900);
		const bool bLoss = D3 == 0 && Facets == F0 + 9 && DailyBest == 900 && DailyStreak == 1;
		Facets = WasFacets; DailyLast = WasLast; DailyStreak = WasStreak; DailyPeak = WasPeak; DailyBest = WasBest; DailyBestDate = WasBestDate;
		DailyRunSeed = WasSeed; LastDailyAward = WasAward; Geode = WasGeode; Records = WasRecords;
		Banner = WasBanner; BannerLeft = WasBannerLeft; BannerColor = WasBannerColor; BannerPri = WasPri;
		ParkedBanner = WasParked; ParkedLeft = WasParkedLeft; ParkedColor = WasParkedColor; ParkedPri = WasParkedPri;
		FStep S; S.Name = TEXT("daily_streak");
		S.bPassed = bPure && bFirst && bAgain && bLoss;
		S.Detail = FString::Printf(TEXT("pays %d, same day %d, next day %d, day 3 %d (nodule %d), year end %d (alive %d), after a gap %d (reset %d), capped %d, prev-day rules %d; director first win %d, replay pays nothing %d, a loss keeps the best only %d"),
			A1, A1b, A2, A3, (int32)bNodule, A4, (int32)bAlive, A5, (int32)bReset, ACap, (int32)bPrev, (int32)bFirst, (int32)bAgain, (int32)bLoss);
		TestSteps.Add(S);
	}
	{
		// batch C: the Keepsakes ledger. 33 entries with unique ids, names, texts and rewards; the five Feat skins
		// each read one of them; the rules read the records and the run; CheckKeepsakes pays each one once
		const TArray<FKeepDef>& Ks = PrismData::Keepsakes();
		TSet<FString> Ids; int32 FeatSeen[5] = { 0, 0, 0, 0, 0 };
		bool bShape = Ks.Num() == 33;
		for (const FKeepDef& K : Ks)
		{
			bShape &= !K.Id.IsEmpty() && !K.Name.IsEmpty() && !K.Text.IsEmpty() && K.Reward > 0 && (bool)K.Met;
			Ids.Add(K.Id);
			if (K.FeatKey >= 0 && K.FeatKey < 5) FeatSeen[K.FeatKey]++;
			else if (K.FeatKey != -1) bShape = false;
		}
		bShape &= Ids.Num() == Ks.Num();
		for (int32 f = 0; f < 5; ++f) bShape &= FeatSeen[f] == 1;
		const FKeepDef* First = PrismData::KeepsakeById(TEXT("k.first"));
		const FKeepDef* Hearth = PrismData::KeepsakeById(TEXT("k.hearth"));
		const FKeepDef* Wide = PrismData::KeepsakeById(TEXT("k.wide"));
		const FKeepDef* Black = PrismData::KeepsakeById(TEXT("k.black"));
		bool bRules = First && Hearth && Wide && Black && !PrismData::KeepsakeById(TEXT("k.none"));
		if (bRules)
		{
			FRecords R0, R1; R1.Wins[0] = 1;
			const FFeatInputs In0;
			FKeepRun K0, KW; KW.bEnded = true; KW.bWon = true; KW.Mode = 0; KW.Pylons = 0;
			FKeepRun KSpent = KW; KSpent.Pylons = 1;
			FKeepRun KWide = KW; KWide.bFrontier = true;
			bRules = !First->Met(R0, In0, K0) && First->Met(R1, In0, K0) && Hearth->Met(R0, In0, KW) && !Hearth->Met(R0, In0, K0)
				&& !Hearth->Met(R0, In0, KSpent) && !Wide->Met(R0, In0, KW) && Wide->Met(R0, In0, KWide);
			// a boon-assisted campaign win earns no Mark, so it earns no hard-clear Keepsake either
			FKeepRun KBlack = KW; KBlack.Level = 0; KBlack.Diff = (uint8)EDifficulty::Merciless;
			FKeepRun KBoon = KBlack; KBoon.bBoon = true;
			bRules = bRules && Black->Met(R0, In0, KBlack) && !Black->Met(R0, In0, KBoon);
			// Weave Depth: one mastery Keepsake per Codex tab reads its own tab bit
			const FKeepDef* H1 = PrismData::KeepsakeById(TEXT("k.hand1"));
			const FKeepDef* H2 = PrismData::KeepsakeById(TEXT("k.hand2"));
			const FKeepDef* H3 = PrismData::KeepsakeById(TEXT("k.hand3"));
			FFeatInputs InApex; InApex.MasteredTabs = 2;
			bRules = bRules && H1 && H2 && H3 && !H1->Met(R0, In0, K0) && !H1->Met(R0, InApex, K0) && H2->Met(R0, InApex, K0) && !H3->Met(R0, InApex, K0);
		}
		// the Frontier flag follows the field the run was laid out on, not the title toggle (a Daily or puzzle
		// started with the toggle on runs on the standard field); the boon flag follows the retry
		bool bKeepNow = false;
		{
			const bool WasFront = bFrontier, WasBoonK = bRetryBoon;
			const int32 WasCols = FieldCols, WasLevelK = CampaignLevel;
			CampaignLevel = -1; bFrontier = true; FieldCols = PrismConst::Cols; bRetryBoon = true;
			const FKeepRun KStd = KeepRunNow();
			FieldCols = PrismConst::Cols + 1; bRetryBoon = false;
			const FKeepRun KWideNow = KeepRunNow();
			bKeepNow = !KStd.bFrontier && KStd.bBoon && KWideNow.bFrontier && !KWideNow.bBoon;
			bFrontier = WasFront; bRetryBoon = WasBoonK; FieldCols = WasCols; CampaignLevel = WasLevelK;
		}
		FFeatInputs In29, In30; In29.DailyPeak = 29; In30.DailyPeak = 30;
		const bool bFeat = !PrismData::FeatMet(4, In29) && PrismData::FeatMet(4, In30) && FString(PrismData::FeatText(4)) == TEXT("reach a 30-day Daily streak");
		// the Director pays only what is newly met, once
		const TArray<FString> WasKeeps = Keeps; const int32 WasFacets = Facets; const FRecords WasRecords = Records;
		const TArray<FString> WasNew = LastKeepNew; const int32 WasPaid = LastKeepPaid;
		const FString WasBanner = Banner; const float WasBannerLeft = BannerLeft; const FLinearColor WasBannerColor = BannerColor; const int32 WasPri = BannerPri;
		const FString WasParked = ParkedBanner; const float WasParkedLeft = ParkedLeft; const FLinearColor WasParkedColor = ParkedColor; const int32 WasParkedPri = ParkedPri;
		Keeps.Reset();
		for (const FKeepDef& K : Ks) if (K.Id != TEXT("k.first") && K.Id != TEXT("k.hearth")) Keeps.Add(K.Id);
		Records = FRecords(); Records.Wins[0] = 1;
		LastKeepNew.Reset(); LastKeepPaid = 0;
		FKeepRun KRun; KRun.bEnded = true; KRun.bWon = true; KRun.Mode = 0;
		const int32 F0 = Facets;
		TArray<FString> NewIds;
		const int32 Paid1 = CheckKeepsakes(KRun, &NewIds);
		const bool bOnce1 = Paid1 == 15 && Facets == F0 + 15 && NewIds.Num() == 2 && NewIds.Contains(TEXT("k.first")) && NewIds.Contains(TEXT("k.hearth"))
			&& LastKeepNew.Num() == 2 && LastKeepPaid == 15 && Keeps.Num() == Ks.Num();
		const int32 Paid2 = CheckKeepsakes(KRun);
		const bool bOnce2 = Paid2 == 0 && Facets == F0 + 15 && LastKeepPaid == 15;
		Keeps = WasKeeps; Facets = WasFacets; Records = WasRecords; LastKeepNew = WasNew; LastKeepPaid = WasPaid;
		Banner = WasBanner; BannerLeft = WasBannerLeft; BannerColor = WasBannerColor; BannerPri = WasPri;
		ParkedBanner = WasParked; ParkedLeft = WasParkedLeft; ParkedColor = WasParkedColor; ParkedPri = WasParkedPri;
		FStep S; S.Name = TEXT("keepsake_predicates");
		S.bPassed = bShape && bRules && bKeepNow && bFeat && bOnce1 && bOnce2;
		S.Detail = FString::Printf(TEXT("%d entries, %d unique ids, feat keys 0-4 once each, fields set %d; rules (first win, pylons kept, Frontier, no Blackglass on a boon) %d; run flags follow the field and the boon %d; Almanac skin reads the 30-day rule %d; newly met pay %d (%d ids), again %d"),
			Ks.Num(), Ids.Num(), (int32)bShape, (int32)bRules, (int32)bKeepNow, (int32)bFeat, Paid1, NewIds.Num(), Paid2);
		TestSteps.Add(S);
	}
	{
		// batch C: lifetime records. Serialize and parse give the same struct back; junk, negative and unknown values
		// keep the defaults; a finished run folds its tallies in once, and an unfinished one adds nothing
		FRecords R;
		R.Runs = 7; R.Wins[0] = 3; R.Wins[5] = 2; R.DailyWins = 4; R.Kills[1] = 120; R.Kills[(int32)EEnemy::Count - 1] = 9;
		R.Fuse[2] = 5; R.Motes = 88; R.Glow = 5000000000ll; R.Pylons = 3; R.PlaySeconds = 4000; R.BestCombo = 17;
		FRecords Back;
		const bool bRound = PrismData::ParseRecords(PrismData::SerializeRecords(R), Back) && Back == R && !(Back == FRecords());
		FRecords G, E, J;
		const bool bGarbage = !PrismData::ParseRecords(TEXT("@@ not a save @@"), G) && G == FRecords();
		const bool bEmpty = !PrismData::ParseRecords(TEXT(""), E) && E == FRecords();
		PrismData::ParseRecords(TEXT("runs=-5\nwins.9=4\nkills.x=3\nmotes=1.5\nfuse.1=2\nmystery=8\n"), J);
		const bool bJunk = J.Runs == 0 && J.TotalWins() == 0 && J.TotalKills() == 0 && J.Motes == 0 && J.Fuse[1] == 2;
		const FRecords WasRecords = Records; const int32 WasMotes = MotesCollected, WasGlowGained = RunGlowGained;
		int32 WasKills[(int32)EEnemy::Count]; for (int32 i = 0; i < (int32)EEnemy::Count; ++i) WasKills[i] = RunKillsBy[i];
		int32 WasFuse[4]; for (int32 i = 0; i < 4; ++i) WasFuse[i] = RunFuseTier[i];
		Records = R;
		for (int32 i = 0; i < (int32)EEnemy::Count; ++i) RunKillsBy[i] = 0;
		for (int32 i = 0; i < 4; ++i) RunFuseTier[i] = 0;
		RunKillsBy[1] = 5; RunFuseTier[3] = 2; MotesCollected = 4; RunGlowGained = 100;
		FKeepRun K; K.bEnded = true; K.bWon = true; K.Mode = 5; K.Pylons = 2; K.C.RunTime = 59.6f; K.C.PeakCombo = 40;
		FoldRunRecords(K);
		const bool bFold = Records.Runs == 8 && Records.Wins[5] == 3 && Records.Kills[1] == 125 && Records.Fuse[3] == 2 && Records.Motes == 92
			&& Records.Glow == 5000000100ll && Records.Pylons == 5 && Records.PlaySeconds == 4060 && Records.BestCombo == 40;
		const FRecords AfterFold = Records;
		FoldRunRecords(FKeepRun());
		const bool bIdle = Records == AfterFold;
		Records = WasRecords; MotesCollected = WasMotes; RunGlowGained = WasGlowGained;
		for (int32 i = 0; i < (int32)EEnemy::Count; ++i) RunKillsBy[i] = WasKills[i];
		for (int32 i = 0; i < 4; ++i) RunFuseTier[i] = WasFuse[i];
		FStep S; S.Name = TEXT("records_roundtrip");
		S.bPassed = bRound && bGarbage && bEmpty && bJunk && bFold && bIdle;
		S.Detail = FString::Printf(TEXT("round trip %d, garbage gives defaults %d, empty gives defaults %d, junk values skipped %d, a finished run folds in %d, an unfinished one adds nothing %d"),
			(int32)bRound, (int32)bGarbage, (int32)bEmpty, (int32)bJunk, (int32)bFold, (int32)bIdle);
		TestSteps.Add(S);
	}
	{
		// batch C: the Codex's Keepsakes page. '/' cycles recipes, Murk, Keepsakes and back; the header pill opens it;
		// a row click picks a Keepsake, Up/Down wrap through the ledger, and every row sits inside the book
		const bool bWasBook = bBook, bWasMurk = bBookMurk, bWasKeeps = bBookKeeps;
		const int32 WasTab = BookTab, WasSel = BookSel, WasPage = BookPage, WasMurkSel = MurkSel, WasKeepSel = KeepSel, WasNew = NewlyDiscovered;
		const int32 N = PrismData::Keepsakes().Num();
		bBook = true; BookTab = 0; BookSel = -1; BookPage = 0; NewlyDiscovered = -1;
		BookSetMode(0);
		const int32 M0 = BookMode(); BookToggleMurk();
		const int32 M1 = BookMode(); BookToggleMurk();
		const int32 M2 = BookMode(); const bool bKeepsOnly = bBookKeeps && !bBookMurk; BookToggleMurk();
		const int32 M3 = BookMode();
		const bool bCycle = M0 == 0 && M1 == 1 && M2 == 2 && M3 == 0 && bKeepsOnly;
		HandleBookClick(BookModeRect(2).GetCenter());
		const bool bPill = bBookKeeps && !bBookMurk && KeepSel == -1 && KeepFeatured() == 0 && bBook;
		HandleBookClick(BookRowRect(23).GetCenter());
		const bool bRow = KeepSel == 23 && KeepFeatured() == 23;
		BookStep(+1);
		const bool bDown = KeepSel == 24;
		KeepSel = N - 1; BookStep(+1);
		const bool bWrap = KeepSel == 0;
		BookStep(-1);
		const bool bWrapBack = KeepSel == N - 1;
		const FBox2D Panel = BookPanelRect();
		bool bInside = N > 0 && N <= BookPageRows;
		for (int32 Slot = 0; Slot < N; ++Slot) bInside &= Panel.IsInside(BookRowRect(Slot).Min) && Panel.IsInside(BookRowRect(Slot).Max);
		for (int32 m = 0; m < 3; ++m) bInside &= Panel.IsInside(BookModeRect(m).Min) && Panel.IsInside(BookModeRect(m).Max);
		HandleBookClick(BookModeRect(1).GetCenter());
		const bool bBackToMurk = bBookMurk && !bBookKeeps;
		bBook = bWasBook; bBookMurk = bWasMurk; bBookKeeps = bWasKeeps;
		BookTab = WasTab; BookSel = WasSel; BookPage = WasPage; MurkSel = WasMurkSel; KeepSel = WasKeepSel; NewlyDiscovered = WasNew;
		FStep S; S.Name = TEXT("codex_keepsakes");
		S.bPassed = bCycle && bPill && bRow && bDown && bWrap && bWrapBack && bInside && bBackToMurk;
		S.Detail = FString::Printf(TEXT("'/' cycles %d>%d>%d>%d; pill opens the ledger %d; row click %d, Down %d, wraps forward %d and back %d; %d rows and 3 pills inside the book %d; Murk pill switches back %d"),
			M0, M1, M2, M3, (int32)bPill, (int32)bRow, (int32)bDown, (int32)bWrap, (int32)bWrapBack, N, (int32)bInside, (int32)bBackToMurk);
		TestSteps.Add(S);
	}
	{
		// losing window focus holds a live run on the normal pause menu and mutes; focus back restores the
		// sound but leaves the run paused. The title and end screens are untouched, and the self-test itself
		// never watches the real window (so an unfocused test window cannot disturb it).
		const EPhase WasPhase = Phase; const bool WasPaused = bPaused, WasAway = bWindowAway, WasBook = bBook, WasHelp = bHelp;
		const int32 WasSel = PauseSel; const EConfirm WasConfirm = RunConfirm; const bool WasFromPause = bConfirmFromPause;
		const bool bUnarmed = !FocusWatchArmed();
		float Mu = 0.f, FxVol = 0.f;
		Phase = EPhase::Playing; bPaused = false; bBook = false; bHelp = false; RunConfirm = EConfirm::None; PauseSel = 2;
		HandleFocusChange(false);
		AudioVolumes(Mu, FxVol);
		const bool bPausedAway = bPaused && PauseSel == 0 && Mu == 0.f && FxVol == 0.f;
		HandleFocusChange(true);
		AudioVolumes(Mu, FxVol);
		const bool bBackPaused = bPaused && FxVol > 0.f && (Mu > 0.f) == bMusicOn;
		bool bLeftAlone = true;
		for (const EPhase P : { EPhase::Title, EPhase::Lost, EPhase::Won })
		{
			Phase = P; bPaused = false;
			HandleFocusChange(false);
			bLeftAlone &= !bPaused;
			HandleFocusChange(true);
		}
		// the click that reactivates the window lands outside the pause panel: it must not resume the run,
		// while the next deliberate click outside it still does
		Phase = EPhase::Playing; bPaused = false; bBook = false; bHelp = false;
		const FVector2D WasView = ViewSize;
		ViewSize = FVector2D(1280.f, 720.f);
		const FBox2D Panel = PausePanelRect();
		const FVector2D Outside(float(Panel.Min.X) - 20.f, float(Panel.Min.Y) - 20.f);
		HandleFocusChange(false);
		HandleFocusChange(true);
		HandleClick(Outside);
		const bool bRefocusClickHeld = bPaused && Outside.X > 0.f && Outside.Y > 0.f;
		HandleClick(Outside);
		const bool bNextClickResumes = !bPaused;
		ViewSize = WasView;
		// the Codex, help or a prompt opened in play stays on top with the pause menu under it: closing the
		// overlay, or answering No, lands on the menu instead of live play
		Phase = EPhase::Playing; bPaused = false; bBook = true;
		HandleFocusChange(false);
		const bool bBookOpen = bBook && bPaused && PauseSel == 0;
		HandleFocusChange(true);
		ToggleBook();   // Tab / B closes the Codex
		const bool bBookToMenu = !bBook && bPaused;
		bPaused = false; bHelp = true;
		HandleFocusChange(false);
		HandleFocusChange(true);
		TogglePause();   // H / Esc closes help
		const bool bHelpToMenu = !bHelp && bPaused;
		bPaused = false; bConfirmFromPause = false;
		RequestRestart();   // R pressed in play
		HandleFocusChange(false);
		HandleFocusChange(true);
		ConfirmRun(false);
		const bool bNoToMenu = RunConfirm == EConfirm::None && bPaused && Phase == EPhase::Playing;
		const bool bOverlaysToMenu = bBookOpen && bBookToMenu && bHelpToMenu && bNoToMenu;
		Phase = WasPhase; bPaused = WasPaused; bBook = WasBook; bHelp = WasHelp; PauseSel = WasSel; RunConfirm = WasConfirm;
		bConfirmFromPause = WasFromPause; bSwallowRefocusClick = false;
		bWindowAway = WasAway; UpdateMusic();
		FStep S; S.Name = TEXT("focus_loss_pauses");
		S.bPassed = bUnarmed && bPausedAway && bBackPaused && bLeftAlone && bRefocusClickHeld && bNextClickResumes && bOverlaysToMenu;
		S.Detail = FString::Printf(TEXT("test run ignores window %d, away pauses and mutes %d, back restores sound and stays paused %d, title/end screens untouched %d, refocus click swallowed %d then next click resumes %d, Codex %d/%d, help %d and prompt No %d return to the pause menu"),
			(int32)bUnarmed, (int32)bPausedAway, (int32)bBackPaused, (int32)bLeftAlone, (int32)bRefocusClickHeld, (int32)bNextClickResumes,
			(int32)bBookOpen, (int32)bBookToMenu, (int32)bHelpToMenu, (int32)bNoToMenu);
		TestSteps.Add(S);
	}
	{
		// banner queue: a toggle line parks a key moment instead of erasing it, and nothing counts down under pause
		const FString WasBanner = Banner; const float WasBannerLeft = BannerLeft; const FLinearColor WasBannerColor = BannerColor;
		const bool bWasPaused = bPaused;
		ParkedLeft = 0.f; BannerLeft = 0.f;
		Say(TEXT("Boss test"), 3.f, FLinearColor::White, 2);
		Say(TEXT("Music test"), 0.5f, FLinearColor::White, 0);
		const bool bShowsToggle = Banner == TEXT("Music test") && ParkedLeft > 2.9f;
		bPaused = true;
		const float Before = BannerLeft;
		TickBanners(0.2f);
		const bool bHeld = FMath::IsNearlyEqual(BannerLeft, Before);
		bPaused = false;
		for (int32 i = 0; i < 10; ++i) TickBanners(0.1f);
		const bool bBack = Banner == TEXT("Boss test") && BannerLeft > 2.f;
		Say(TEXT("Victory test"), 3.f, FLinearColor::White, 2);
		const bool bReplaced = Banner == TEXT("Victory test") && ParkedLeft <= 0.f;
		FStep S; S.Name = TEXT("banner_priority");
		S.bPassed = bShowsToggle && bHeld && bBack && bReplaced;
		S.Detail = FString::Printf(TEXT("toggle shows and parks boss %d, paused hold %d, boss returns %d, equal rank replaces %d"),
			(int32)bShowsToggle, (int32)bHeld, (int32)bBack, (int32)bReplaced);
		TestSteps.Add(S);
		bPaused = bWasPaused; ParkedLeft = 0.f; BannerPri = 1;
		Banner = WasBanner; BannerLeft = WasBannerLeft; BannerColor = WasBannerColor;
	}
	{
		FModesSave M;
		M.TrialsDone.Add(TEXT("t_zeta")); M.TrialsDone.Add(TEXT("t_alpha")); M.SurvBest = 7; M.SurvPaid = 5;
		FMeta Meta; Meta.Facets = 23; Meta.Ranks[0] = 1; Meta.Ranks[1] = 2; Meta.Ranks[2] = 3;
		const FString Txt = PrismData::SerializeMeta(Meta) + PrismData::SerializeModes(M);
		FModesSave Back;
		const bool bParsed = PrismData::ParseModes(Txt, Back);
		const bool bRound = bParsed && Back.TrialsDone.Num() == 2 && Back.TrialsDone.Contains(TEXT("t_alpha")) && Back.TrialsDone.Contains(TEXT("t_zeta"))
			&& Back.SurvBest == 7 && Back.SurvPaid == 5;
		const bool bSorted = PrismData::SerializeModes(M).StartsWith(TEXT("trials=t_alpha,t_zeta"));
		FMeta MetaBack;
		const bool bMetaOk = PrismData::ParseMeta(Txt, MetaBack) && MetaBack.Facets == 23 && MetaBack.Ranks[0] == 1 && MetaBack.Ranks[1] == 2 && MetaBack.Ranks[2] == 3;
		FModesSave Bad;
		const bool bGarbage = !PrismData::ParseModes(TEXT("facets=4\nsurv.best=abc\n"), Bad) && Bad.SurvBest == 0 && Bad.TrialsDone.Num() == 0;
		FModesSave Neg;
		const bool bClamp = PrismData::ParseModes(TEXT("surv.paid=-4\n"), Neg) && Neg.SurvPaid == 0;
		FModesSave Empty;
		const bool bEmpty = PrismData::ParseModes(PrismData::SerializeModes(FModesSave()), Empty) && Empty.TrialsDone.Num() == 0;
		FStep S; S.Name = TEXT("trials_save_roundtrip");
		S.bPassed = bRound && bSorted && bMetaOk && bGarbage && bClamp && bEmpty;
		S.Detail = FString::Printf(TEXT("modes round trip %s, ids sorted %s, meta lines unaffected %s, garbage ignored %s, negative clamps %s, empty set %s"),
			bRound ? TEXT("ok") : TEXT("failed"), bSorted ? TEXT("ok") : TEXT("failed"), bMetaOk ? TEXT("ok") : TEXT("failed"),
			bGarbage ? TEXT("ok") : TEXT("failed"), bClamp ? TEXT("ok") : TEXT("failed"), bEmpty ? TEXT("ok") : TEXT("failed"));
		TestSteps.Add(S);
	}
	{
		// a test or screenshot run must never touch the player's saves or score table
		const FString MetaPath = MetaFile(), ScorePath = ScoresFile(), CampPath = CampaignFile(), WidePath = FrontierScoresFile();
		IFileManager& FM = IFileManager::Get();
		const FDateTime M0 = FM.GetTimeStamp(*MetaPath), S0 = FM.GetTimeStamp(*ScorePath), C0 = FM.GetTimeStamp(*CampPath), F0 = FM.GetTimeStamp(*WidePath);
		const int32 ScoresBefore = Scores.Num(), WideBefore = FrontierScores.Num();
		const EMode WasMode = Mode;
		const int32 WasKills = Kills, WasWave = Wave, WasPoints = LastPoints, WasRank = LastRank, WasCols = FieldCols;
		const bool WasRankWide = bLastRankFrontier;
		Mode = EMode::Standard; Kills = 500; Wave = 9;   // enough for a run that would make the table
		SaveMeta();
		SaveCampaign();
		RecordScore();
		const int32 WouldPoints = LastPoints;
		bool bNoRank = LastRank == -1;
		FieldCols = PrismConst::FrontierCols;   // the same run on the wide field: its table is gated too
		RecordScore();
		bNoRank = bNoRank && LastRank == -1;
		FieldCols = WasCols;
		Mode = WasMode; Kills = WasKills; Wave = WasWave; LastPoints = WasPoints; LastRank = WasRank; bLastRankFrontier = WasRankWide;
		const bool bFiles = FM.GetTimeStamp(*MetaPath) == M0 && FM.GetTimeStamp(*ScorePath) == S0 && FM.GetTimeStamp(*CampPath) == C0 && FM.GetTimeStamp(*WidePath) == F0;
		const bool bTable = Scores.Num() == ScoresBefore && FrontierScores.Num() == WideBefore;
		FStep S; S.Name = TEXT("saves_gated");
		S.bPassed = bTestRun && bFiles && bTable && bNoRank && WouldPoints > 0;
		S.Detail = FString::Printf(TEXT("test run %s; Meta/HighScores/FrontierScores/Campaign untouched %s; score table %d -> %d; a %d-point run ranked %s"),
			bTestRun ? TEXT("yes") : TEXT("NO"), bFiles ? TEXT("ok") : TEXT("WRITTEN"), ScoresBefore, Scores.Num(), WouldPoints, bNoRank ? TEXT("nowhere (ok)") : TEXT("IN TABLE"));
		TestSteps.Add(S);
	}
	{
		// frontier_scores: a run on the wide field ranks only in the Frontier table and a classic run only in the classic
		// one; both tables come back from their own files, and a save from before the split loads as it was
		// (all in a temp folder: the real save folder is never touched)
		IFileManager& FM = IFileManager::Get();
		const FString Root = FPaths::Combine(FPlatformProcess::UserTempDir(), FString::Printf(TEXT("PrismKeepScoreTest-%s"), *FGuid::NewGuid().ToString()));
		const bool bSafeDir = !FPaths::IsSamePath(Root, PrismSave::Dir()) && !FPaths::IsSamePath(Root, FPaths::ProjectSavedDir());
		const TArray<FScore> WasScores = Scores, WasWide = FrontierScores;
		const EMode WasMode = Mode;
		const int32 WasKills = Kills, WasWave = Wave, WasPoints = LastPoints, WasRank = LastRank, WasCols = FieldCols, WasBestEnd = BestEndless;
		const bool WasRankWide = bLastRankFrontier, WasTest = bTestRun, WasDev = bCampaignDevFlags;
		const bool WasBlocked = PrismSave::bBlocked; const FString WasNotice = PrismSave::Notice;
		const TSet<FString> WasBad = PrismSave::BadMain, WasQuar = PrismSave::Quarantine;
		bool bWideOnly = false, bClassicOnly = false, bFiles = false, bRound = false, bOld = false;
		int32 PWide = 0, PClassic = 0;
		if (bSafeDir)
		{
			PrismSave::DirOverride = Root;
			PrismSave::bBlocked = false; PrismSave::Notice.Reset(); PrismSave::BadMain.Reset(); PrismSave::Quarantine.Reset();
			bTestRun = false; bCampaignDevFlags = false;   // only with the override set: the files below are in the temp folder
			Scores.Reset(); FrontierScores.Reset();
			Mode = EMode::Standard; Kills = 40;
			FieldCols = PrismConst::FrontierCols; Wave = 6;
			RecordScore();
			PWide = LastPoints;
			bWideOnly = FrontierScores.Num() == 1 && Scores.Num() == 0 && LastRank == 0 && bLastRankFrontier && FrontierScores[0].Points == PWide;
			FieldCols = PrismConst::Cols; Wave = 8;
			RecordScore();
			PClassic = LastPoints;
			bClassicOnly = Scores.Num() == 1 && FrontierScores.Num() == 1 && LastRank == 0 && !bLastRankFrontier && Scores[0].Points == PClassic && PClassic != PWide;
			bFiles = FM.FileExists(*ScoresFile()) && FM.FileExists(*FrontierScoresFile());
			Scores.Reset(); FrontierScores.Reset();
			LoadScores();
			bRound = Scores.Num() == 1 && Scores[0].Points == PClassic && FrontierScores.Num() == 1 && FrontierScores[0].Points == PWide && FrontierScores[0].Reached == 6;
			// an old save: a 7-column HighScores.csv and no FrontierScores.csv keeps its rows in the classic table
			FM.Delete(*FrontierScoresFile()); FM.Delete(*(FrontierScoresFile() + TEXT(".bak")));
			FFileHelper::SaveStringToFile(TEXT("points,mode,reached,defeated,seconds,won,date\n900,0,9,30,200,0,2026-11-02\n700,2,7,20,150,0,2026-11-03\n"), *ScoresFile());
			PrismSave::Notice.Reset();
			LoadScores();
			bOld = Scores.Num() == 2 && Scores[0].Points == 900 && FrontierScores.Num() == 0 && PrismSave::Notice.IsEmpty() && !PrismSave::bBlocked;
			FM.DeleteDirectory(*Root, false, true);
			PrismSave::DirOverride.Reset();
		}
		Scores = WasScores; FrontierScores = WasWide; BestEndless = WasBestEnd;
		Mode = WasMode; Kills = WasKills; Wave = WasWave; LastPoints = WasPoints; LastRank = WasRank; FieldCols = WasCols; bLastRankFrontier = WasRankWide;
		bTestRun = WasTest; bCampaignDevFlags = WasDev;
		PrismSave::bBlocked = WasBlocked; PrismSave::Notice = WasNotice; PrismSave::BadMain = WasBad; PrismSave::Quarantine = WasQuar;
		FStep S; S.Name = TEXT("frontier_scores");
		S.bPassed = bSafeDir && bWideOnly && bClassicOnly && bFiles && bRound && bOld && !FM.DirectoryExists(*Root);
		S.Detail = FString::Printf(TEXT("temp folder %s; wide %d-point run in the Frontier table only %s; classic %d-point run in the classic table only %s; two files %s; reload keeps both %s; old save loads as before %s"),
			bSafeDir ? TEXT("ok") : TEXT("IS A REAL SAVE FOLDER - not run"), PWide, bWideOnly ? TEXT("ok") : TEXT("NO"), PClassic, bClassicOnly ? TEXT("ok") : TEXT("NO"),
			bFiles ? TEXT("ok") : TEXT("NO"), bRound ? TEXT("ok") : TEXT("NO"), bOld ? TEXT("ok") : TEXT("NO"));
		TestSteps.Add(S);
	}
	{
		// quickplay_roster: Standard, Endless and Boss Rush (so the Daily and Frontier runs too) deal only the cards the
		// campaign has earned (the starters, then each cleared level's card); the Vigil and puzzles keep their own loadouts
		const EMode WasMode = Mode;
		const int32 WasCleared = CampaignCleared, WasLevel = CampaignLevel, WasPuzzle = PuzzleIndex, WasSel = SelectedCard;
		const TArray<int32> WasLocked = LockedCards, WasSurv = SurvLoadout;
		const EPhase WasPhase = Phase;
		const bool WasBelt = bBelt;
		const int32 NCards = PrismData::CardUnits().Num();
		const TArray<FLevelDef>& Lv = PrismData::Levels();
		LockedCards.Reset(); CampaignLevel = -1;
		auto AllowedSet = [&]() { TArray<int32> A; for (int32 i = 0; i < NCards; ++i) if (CardAllowed(i)) A.Add(i); return A; };
		bool bFresh = true, bEarned = true, bAll = true;
		int32 FreshN = -1, Locked = -1;
		const EMode Quick[3] = { EMode::Standard, EMode::Endless, EMode::BossRush };
		for (const EMode Q : Quick)
		{
			Mode = Q;
			CampaignCleared = 0;
			const TArray<int32> A = AllowedSet();
			FreshN = A.Num();
			for (int32 i = 0; i < NCards; ++i) bFresh = bFresh && CardAllowed(i) == PrismData::StarterCards().Contains(i);
			bFresh = bFresh && A.Num() > 0 && A.Num() < NCards;
			// the first level's card opens once that level is cleared
			if (Lv.Num() > 0 && Lv[0].Unlock >= 0 && Lv[0].Unlock < NCards && !PrismData::StarterCards().Contains(Lv[0].Unlock))
			{
				const bool bShutBefore = !CardAllowed(Lv[0].Unlock);
				CampaignCleared = 1;
				bEarned = bEarned && bShutBefore && CardAllowed(Lv[0].Unlock);
			}
			CampaignCleared = Lv.Num();
			for (int32 i = 0; i < NCards; ++i) bAll = bAll && CardAllowed(i) == CardUnlocked(i);
		}
		// a fresh profile's number key on an unearned card is refused in a quick run
		Mode = EMode::Standard; CampaignCleared = 0; Phase = EPhase::Playing; bBelt = false; SelectedCard = -1;
		for (int32 i = 0; i < NCards && Locked < 0; ++i) if (!PrismData::StarterCards().Contains(i)) Locked = i;
		if (Locked >= 0) HandleKeyCard(Locked);
		const bool bKeyRefused = Locked >= 0 && SelectedCard == -1;
		// the bar marks an unearned quick-play card as a campaign unlock (not as a loadout gap or a boss lock):
		// exactly the cards CardAllowed refuses, none once a boss lock holds it, none in a puzzle or the Vigil
		bool bMarked = true;
		for (int32 i = 0; i < NCards; ++i) bMarked = bMarked && CardAwaitsCampaign(i) == !CardAllowed(i);
		if (Locked >= 0)
		{
			LockedCards = { Locked };
			bMarked = bMarked && !CardAwaitsCampaign(Locked);
			LockedCards.Reset();
		}
		// fixed loadouts are untouched by the roster: the Vigil's picks and a puzzle's authored cards
		Mode = EMode::Survival; SurvLoadout = { 0, 1, 2, 3, 4, 5 };
		bool bVigil = true;
		for (int32 i = 0; i < NCards; ++i) bVigil = bVigil && CardAllowed(i) == SurvLoadout.Contains(i);
		for (int32 i = 0; i < NCards; ++i) bMarked = bMarked && !CardAwaitsCampaign(i);
		bool bPuzzleSet = true;
		if (PrismData::Puzzles().Num() > 0)
		{
			Mode = EMode::Puzzle; PuzzleIndex = 0;
			for (int32 i = 0; i < NCards; ++i) bPuzzleSet = bPuzzleSet && CardAllowed(i) == PrismData::Puzzles()[0].Loadout.Contains(i);
			for (int32 i = 0; i < NCards; ++i) bMarked = bMarked && !CardAwaitsCampaign(i);
		}
		Mode = WasMode; CampaignCleared = WasCleared; CampaignLevel = WasLevel; PuzzleIndex = WasPuzzle; SelectedCard = WasSel;
		LockedCards = WasLocked; SurvLoadout = WasSurv; Phase = WasPhase; bBelt = WasBelt;
		FStep S; S.Name = TEXT("quickplay_roster");
		S.bPassed = bFresh && bEarned && bAll && bKeyRefused && bVigil && bPuzzleSet && bMarked;
		S.Detail = FString::Printf(TEXT("fresh profile deals %d of %d cards (starters only) %s; a cleared level's card opens %s; full campaign = unlocked set %s; key on unearned card %d refused %s; Vigil loadout kept %s; puzzle loadout kept %s; bar marks exactly the unearned cards as campaign unlocks %s"),
			FreshN, NCards, bFresh ? TEXT("ok") : TEXT("NO"), bEarned ? TEXT("ok") : TEXT("NO"), bAll ? TEXT("ok") : TEXT("NO"), Locked,
			bKeyRefused ? TEXT("ok") : TEXT("NO"), bVigil ? TEXT("ok") : TEXT("NO"), bPuzzleSet ? TEXT("ok") : TEXT("NO"), bMarked ? TEXT("ok") : TEXT("NO"));
		TestSteps.Add(S);
	}
	{
		FStep S; S.Name = TEXT("safe_saves");
		S.bPassed = SelfTestSafeSaves(S.Detail);
		TestSteps.Add(S);
	}

	{
		// Board rules and the boss engine, driven directly on a wiped Standard board (the self-test run
		// is over by now and the game exits right after this report). Both RNG streams are restored after.
		const FRandomStream SavedRng = Rng;
		const FRandomStream SavedBossRng = BossRng;
		auto WipeBoard = [this]()
		{
			ClearRun();
			Banner.Empty();
			Phase = EPhase::Playing; Mode = EMode::Standard; CampaignLevel = -1;
			FieldCols = Cols; CurBoard = EBoard::Day; Glow = 5000.f;
		};
		auto AddTestRule = [this](EBoardRule R, int32 TRow, int32 TCol, float Life, float Tele, int32 Own)
		{
			FRuleTile T; T.Rule = R; T.Row = TRow; T.Col = TCol; T.TimeLeft = Life; T.Telegraph = Tele; T.Owner = Own;
			BoardRules.Add(T);
		};
		{
			WipeBoard();
			AddTestRule(EBoardRule::Seal, 1, 4, -1.f, 0.f, -1);
			SelectedCard = 0;
			const bool bRefused = !TryPlace(1, 4) && Grid[1][4].Type == EUnit::None && Banner.Contains(TEXT("Sealed"));
			const FString SealMsg = Banner;
			PlaceUnit(3, 2, EUnit::Basalt);
			const float BasaltMax = MaxHP(Grid[3][2]);
			const float BasaltBefore = Grid[3][2].HP;
			int32 RaftBefore = 0, RaftAfter = 0; FString WhyNot;
			CanStandOn(3, 5, EUnit::Spitter, true, -1, RaftBefore, WhyNot);
			AddTestRule(EBoardRule::Flood, 3, -1, 20.f, 0.05f, -1);
			TickRules(0.1f);
			CanStandOn(3, 5, EUnit::Spitter, true, -1, RaftAfter, WhyNot);
			const float BasaltAfter = Grid[3][2].Type == EUnit::Basalt ? Grid[3][2].HP : -1.f;
			const bool bSoaked = FMath::IsNearlyEqual(BasaltAfter, BasaltBefore - 0.4f * BasaltMax, 0.5f);
			FStep S; S.Name = TEXT("rules_seal_flood");
			S.bPassed = bRefused && RaftBefore == 0 && RaftAfter == PrismConst::RaftCost && bSoaked;
			S.Detail = FString::Printf(TEXT("sealed cell refused a card (%s, \"%s\"); flooded Day cell raft %d -> %d (expect %d); Basalt soaked %.0f -> %.0f of %.0f"),
				bRefused ? TEXT("ok") : TEXT("NOT REFUSED"), *SealMsg, RaftBefore, RaftAfter, PrismConst::RaftCost, BasaltBefore, BasaltAfter, BasaltMax);
			TestSteps.Add(S);
		}
		{
			WipeBoard();
			PlaceUnit(0, 2, EUnit::Spitter);
			Grid[0][2].FireTimer = 0.9f;
			AddTestRule(EBoardRule::Freeze, 0, 2, 6.f, 0.01f, -1);
			TickRules(0.02f);
			const float IceStart = Grid[0][2].FrozenLeft;
			for (int32 k = 0; k < 10; ++k) TickDefenders(0.1f);
			const float TimerAfter = Grid[0][2].FireTimer;
			const float IceLeft = Grid[0][2].FrozenLeft;
			SelectedCard = -1;
			for (int32 k = 0; k < 4; ++k) TryPlace(0, 2);
			const int32 Cracks = Grid[0][2].FreezeClicks;
			const float IceCracked = Grid[0][2].FrozenLeft;
			FStep S; S.Name = TEXT("rules_freeze_skip");
			S.bPassed = IceStart > 0.f && FMath::IsNearlyEqual(TimerAfter, 0.9f) && IceLeft > 0.f && Cracks == 3 && FMath::IsNearlyEqual(IceCracked, IceLeft - 3.f, 0.01f);
			S.Detail = FString::Printf(TEXT("frozen Shard Spitter: FireTimer 0.90 -> %.2f over 1 s (ice %.1f -> %.1f s); 4 clicks cracked %d times (cap 3), ice now %.1f s"),
				TimerAfter, IceStart, IceLeft, Cracks, IceCracked);
			TestSteps.Add(S);
		}
		{
			WipeBoard();
			const int32 LockIdx = 3;
			AddTestRule(EBoardRule::Lock, -1, LockIdx, 0.5f, 0.01f, -1);
			TickRules(0.05f);
			const bool bBarred = !CardAllowed(LockIdx);
			SelectedCard = -1;
			HandleKeyCard(LockIdx);
			const bool bKeyRefused = SelectedCard == -1;
			TickRules(1.f);
			const bool bFreed = CardAllowed(LockIdx) && BoardRules.Num() == 0;
			FStep S; S.Name = TEXT("rules_lock_card");
			S.bPassed = bBarred && bKeyRefused && bFreed;
			S.Detail = FString::Printf(TEXT("locked card %d: CardAllowed %s, key %d %s; after the lock ran out the card is %s"),
				LockIdx + 1, bBarred ? TEXT("false (ok)") : TEXT("TRUE"), LockIdx + 1, bKeyRefused ? TEXT("refused (ok)") : TEXT("SELECTED IT"), bFreed ? TEXT("free again") : TEXT("STILL LOCKED"));
			TestSteps.Add(S);
		}
		{
			WipeBoard();
			PlaceUnit(2, 3, EUnit::Spitter);
			Grid[2][3].FireTimer = 0.f;
			SpawnEnemy(EEnemy::Murkling, 2, 1.5f);
			AddTestRule(EBoardRule::Reverse, 2, -1, 10.f, 0.f, -1);
			const int32 BoltsBefore = Bolts.Num();
			TickDefenders(0.5f);
			const bool bBack = Bolts.Num() > BoltsBefore && FMath::IsNearlyEqual(Bolts.Last().Dir, -1.f) && FMath::IsNearlyEqual(Bolts.Last().X, 3.2f, 0.01f);
			const float BackDir = Bolts.Num() > BoltsBefore ? Bolts.Last().Dir : 0.f;
			const float BackX = Bolts.Num() > BoltsBefore ? Bolts.Last().X : -99.f;
			PlaceUnit(4, 2, EUnit::Pebblesling);
			Grid[4][2].FireTimer = 0.f;
			Grid[2][3].FireTimer = 99.f;
			SpawnEnemy(EEnemy::Murkling, 4, 6.f);
			AddTestRule(EBoardRule::Reverse, 4, -1, 10.f, 0.f, -1);
			const int32 LobsBefore = Bolts.Num();
			TickDefenders(0.5f);
			const bool bLobFwd = Bolts.Num() > LobsBefore && Bolts.Last().bLobbed && FMath::IsNearlyEqual(Bolts.Last().Dir, 1.f);
			FStep S; S.Name = TEXT("rules_reverse");
			S.bPassed = bBack && bLobFwd;
			S.Detail = FString::Printf(TEXT("reversed Shard Spitter at col 3 fired Dir %.0f from X %.2f (expect -1 from 3.20); a Pebblesling in a reversed lane still lobs forward (%s)"),
				BackDir, BackX, bLobFwd ? TEXT("ok") : TEXT("NO"));
			TestSteps.Add(S);
		}
		{
			// Honed fusion: a fusion result starts at the floor of its inputs' average rank (a tray card counts Lv1), and
			// is Honed when every input was at the rank cap or one was Honed. All through the real card and glove gestures:
			// a Lv2 piece + card -> Lv1, a Lv3 piece + card -> Lv2 (not Honed); two Lv3 apexes joined by the glove -> a Lv3
			// Honed ultimate whose straight bolt passes through one foe; then an Unweaver halves it (rank and Honed kept),
			// the glove carries the half and joins a fresh Lv1 partner -> Lv2, still Honed
			WipeBoard();
			const TArray<int32> WasLoadout = CampaignLoadout;
			const int32 WasCard = SelectedCard;
			const TArray<EUnit>& CU = PrismData::CardUnits();
			int32 HA = -1, HB = -1;
			for (const FRecipe& R : PrismData::Recipes())
			{
				const int32 Ia = CU.IndexOfByKey(R.A), Ib = CU.IndexOfByKey(R.B);
				if (R.Gate != 0 || Ia == INDEX_NONE || Ib == INDEX_NONE || Ia == Ib) continue;
				int32 Ri = -1, Rj = -1, Rk = -1;
				if (PrismData::ResolveCardDrop(R.A, 2, R.B, false, Ri) != EDrop::Fuse || PrismData::ResolveCardDrop(R.A, 1, R.A, true, Rj) != EDrop::RankUp
					|| PrismData::ResolveCardDrop(R.A, 2, R.A, true, Rk) != EDrop::RankUp) continue;
				HA = Ia; HB = Ib; break;
			}
			CampaignLevel = 3;
			CampaignLoadout.Reset();
			if (HA >= 0) { CampaignLoadout.Add(HA); CampaignLoadout.Add(HB); }
			auto Drop = [this](int32 Card, int32 r, int32 c, bool bShift)
			{
				for (float& Cd : CardCooldown) Cd = 0.f;
				Glow = 5000.f;
				SelectedBelt = -1;
				SelectedCard = Card;
				bForceRankHeld = bShift;
				const bool bOk = DropUnit(r, c, false);
				bForceRankHeld = false;
				SelectedCard = -1;
				return bOk;
			};
			int32 Lv2In = 0, Lv2Out = 0, Lv3In = 0, Lv3Out = 0;
			bool bLv3OutHoned = true, bCardFused = false;
			if (HA >= 0)
			{
				const int32 F0 = Fusions;
				Drop(HA, 0, 2, false); Drop(HA, 0, 2, true);
				Lv2In = Grid[0][2].Level;
				Drop(HB, 0, 2, false);
				Lv2Out = Grid[0][2].Level;
				Drop(HA, 1, 2, false); Drop(HA, 1, 2, true); Drop(HA, 1, 2, true);
				Lv3In = Grid[1][2].Level;
				Drop(HB, 1, 2, false);
				Lv3Out = Grid[1][2].Level;
				bLv3OutHoned = Grid[1][2].bHoned;
				bCardFused = Fusions == F0 + 2 && Grid[1][2].Type != CU[HA] && FMath::IsNearlyEqual(Grid[1][2].HP, MaxHP(Grid[1][2]));
			}
			const bool bCardRanks = HA >= 0 && bCardFused && Lv2In == 2 && Lv2Out == 1 && Lv3In == 3 && Lv3Out == 2 && !bLv3OutHoned;
			// the glove ultimate: two Lv3 apexes whose result is a straight shooter
			WipeBoard();
			EUnit UA = EUnit::None, UB = EUnit::None, UR = EUnit::None;
			for (const FRecipe& R : PrismData::Recipes())
			{
				if (PrismData::Tier(R.A) != 2 || PrismData::Tier(R.B) != 2 || PrismData::Tier(R.Result) != 3 || PrismData::RecipeIndex(R.B, R.A) < 0) continue;
				const FUnitDef& RD = PrismData::Unit(R.Result);
				if (PrismData::HoneTrait(R.Result) != EHoneTrait::Pierce || RD.bLobbed || RD.ChainCount > 0 || RD.SplashRadius > 0.f || RD.BackBolts > 0) continue;
				UA = R.A; UB = R.B; UR = R.Result;
				if (UR == EUnit::Lumenarch) break;
			}
			bool bUlt = false, bUltHoned = false, bPierce = false, bControl = false;
			int32 UltLv = 0, HonedHurt = 0, CtrlHurt = 0;
			bool bUnwoven = false, bMoved = false, bChain = false;
			int32 HalfLv = 0, ChainLv = 0;
			if (UR != EUnit::None)
			{
				PlaceUnit(2, 0, UA); PlaceUnit(2, 2, UB);
				for (const int32 C : { 0, 2 }) { Grid[2][C].Level = PrismConst::MaxDefenderLevel; Grid[2][C].HP = MaxHP(Grid[2][C]); }
				const int32 F0 = Fusions;
				Glow = 5000.f;
				bGlove = true;
				TryPlace(2, 0);
				TryPlace(2, 2);
				if (bGlove) GloveReturn();
				bGlove = false;
				UltLv = Grid[2][2].Level;
				bUltHoned = Grid[2][2].bHoned;
				bUlt = Grid[2][2].Type == UR && Grid[2][0].Type == EUnit::None && Fusions == F0 + 1 && UltLv == PrismConst::MaxDefenderLevel
					&& FMath::IsNearlyEqual(Grid[2][2].HP, MaxHP(Grid[2][2]));
				// one volley each from the Honed ultimate (lane 2) and a plain one (lane 1) at two Murklings in their lanes
				PlaceUnit(1, 2, UR);
				for (const int32 R : { 1, 2 }) { Grid[R][2].FireTimer = 0.f; Grid[R][2].GlowTimer = 99.f; }
				const int32 E0 = Enemies.Num();
				SpawnEnemy(EEnemy::Murkling, 2, 5.5f); SpawnEnemy(EEnemy::Murkling, 2, 6.3f);
				SpawnEnemy(EEnemy::Murkling, 1, 5.5f); SpawnEnemy(EEnemy::Murkling, 1, 6.3f);
				for (int32 i = E0; i < Enemies.Num(); ++i) Enemies[i].FreezeLeft = 100.f;
				TickDefenders(0.05f);
				for (int32 f = 0; f < 180; ++f) TickBolts(1.f / 60.f);
				auto Hurt = [this](int32 i) { return Enemies.IsValidIndex(i) && (Enemies[i].bDead || Enemies[i].HP < Enemies[i].MaxHP - 0.5f); };
				HonedHurt = int32(Hurt(E0)) + int32(Hurt(E0 + 1));
				CtrlHurt = int32(Hurt(E0 + 2)) + int32(Hurt(E0 + 3));
				bPierce = HonedHurt == 2;
				bControl = CtrlHurt == 1;
				for (FBolt& B : Bolts) { if (B.Piece) Dispose(B.Piece); }
				Bolts.Reset();
				RemoveUnit(1, 2);
				// a later fusion keeps Honed: an Unweaver halves it, the glove carries the half and joins a fresh partner
				const EUnit Half = PrismData::UnweaveInput(UR);
				const EUnit Partner = Half == UA ? UB : UA;
				bUnwoven = UnweaveDefender(2, 2) && Grid[2][2].Type == Half && Grid[2][2].bHoned;
				HalfLv = Grid[2][2].Level;
				Glow = 5000.f;
				bGlove = true;
				TryPlace(2, 2);
				TryPlace(4, 2);
				if (bGlove) GloveReturn();
				bGlove = false;
				bMoved = Grid[2][2].Type == EUnit::None && Grid[4][2].Type == Half && Grid[4][2].bHoned && Grid[4][2].Level == HalfLv;
				PlaceUnit(3, 4, Partner);
				const int32 F1 = Fusions;
				Glow = 5000.f;
				bGlove = true;
				TryPlace(4, 2);
				TryPlace(3, 4);
				if (bGlove) GloveReturn();
				bGlove = false;
				ChainLv = Grid[3][4].Level;
				bChain = Grid[3][4].Type == UR && Grid[3][4].bHoned && Grid[4][2].Type == EUnit::None && Fusions == F1 + 1
					&& ChainLv == (HalfLv + 1) / 2;
			}
			CampaignLoadout = WasLoadout;
			SelectedCard = WasCard;
			FStep S; S.Name = TEXT("honed_fusion");
			S.bPassed = bCardRanks && bUlt && bUltHoned && bPierce && bControl && bUnwoven && HalfLv == PrismConst::MaxDefenderLevel && bMoved && bChain;
			S.Detail = FString::Printf(TEXT("%s+%s card fuse: Lv%d piece -> Lv%d (expect 1), Lv%d piece -> Lv%d (expect 2), not Honed (%s); glove %s+%s at Lv3 -> %s Lv%d Honed (%s, %s); ")
				TEXT("its bolt hurt %d of 2 lane foes (expect 2), a plain one %d (expect 1); unwoven half Lv%d Honed (%s), glove move keeps it (%s), joined with a Lv1 partner -> Lv%d Honed (%s)"),
				HA >= 0 ? *PrismData::Unit(CU[HA]).Name : TEXT("?"), HB >= 0 ? *PrismData::Unit(CU[HB]).Name : TEXT("?"),
				Lv2In, Lv2Out, Lv3In, Lv3Out, bLv3OutHoned ? TEXT("NO") : TEXT("ok"),
				*PrismData::Unit(UA).Name, *PrismData::Unit(UB).Name, *PrismData::Unit(UR).Name, UltLv, bUltHoned ? TEXT("ok") : TEXT("NO"), bUlt ? TEXT("ok") : TEXT("NO"),
				HonedHurt, CtrlHurt, HalfLv, bUnwoven ? TEXT("ok") : TEXT("NO"), bMoved ? TEXT("ok") : TEXT("NO"), ChainLv, bChain ? TEXT("ok") : TEXT("NO"));
			TestSteps.Add(S);
			WipeBoard();
		}
		int32 ClampUid = -1;
		{
			WipeBoard();
			PlaceUnit(0, 1, EUnit::Spitter); PlaceUnit(1, 1, EUnit::Basalt); PlaceUnit(3, 1, EUnit::Glowbud);
			FEnemy* Bs = SpawnBoss(0, 2);
			float HPFrac1 = -1.f; int32 Stage1 = -1; float Cast1 = 0.f; int32 Tiles1 = 0; int32 Stage2 = -1; float Interrupt2 = 0.f;
			bool bHalted = false;
			if (Bs)
			{
				ClampUid = Bs->Uid;
				DamageEnemy(*Bs, 1e6f, 0.f, true);
				HPFrac1 = Bs->HP / FMath::Max(1.f, Bs->MaxHP); Stage1 = Bs->BossStage; Cast1 = Bs->CastLeft;
				for (const FRuleTile& T : BoardRules) if (T.Owner == ClampUid && T.Telegraph > 0.f) Tiles1++;
				const float XBefore = Bs->X;
				TickEnemies(0.3f);
				for (FEnemy& E : Enemies)
					if (!E.bDead && E.Uid == ClampUid)
					{
						bHalted = FMath::IsNearlyEqual(E.X, XBefore);
						DamageEnemy(E, 1e6f, 0.f, true);
						Stage2 = E.BossStage; Interrupt2 = InterruptLeft;
					}
			}
			FStep S; S.Name = TEXT("boss_phase_clamp");
			S.bPassed = Bs && FMath::IsNearlyEqual(HPFrac1, 0.70f, 0.001f) && Stage1 == 1 && Cast1 > 0.f && Tiles1 > 0 && bHalted && Stage2 == 2 && Interrupt2 > 0.f;
			S.Detail = FString::Printf(TEXT("1e6 damage on Wintermaw left %.3f of max HP at stage %d, casting %.1f s with %d tiles telegraphed, holding still %s; a second blow mid-cast -> stage %d, interrupted %s"),
				HPFrac1, Stage1, Cast1, Tiles1, bHalted ? TEXT("(ok)") : TEXT("(MOVED)"), Stage2, Interrupt2 > 0.f ? TEXT("yes") : TEXT("NO"));
			TestSteps.Add(S);
		}
		{
			WipeBoard();
			PlaceUnit(0, 1, EUnit::Spitter);
			FEnemy* Bs = SpawnBoss(0, 2);
			int32 Mine = 0, MineAfter = 0, Others = 0; bool bThawed = false; int32 AfterClear = -1;
			if (Bs)
			{
				const int32 LiftUid = Bs->Uid;
				AddTestRule(EBoardRule::Freeze, 0, 1, 6.f, 0.01f, LiftUid);
				AddTestRule(EBoardRule::Lock, -1, 2, 10.f, 0.01f, LiftUid);
				AddTestRule(EBoardRule::Seal, 4, 4, -1.f, 0.f, 999);
				TickRules(0.02f);
				for (const FRuleTile& T : BoardRules) if (T.Owner == LiftUid) Mine++;
				const bool bWasFrozen = Grid[0][1].FrozenLeft > 0.f && !CardAllowed(2);
				const int32 BossAt = Enemies.IndexOfByPredicate([LiftUid](const FEnemy& E) { return !E.bDead && E.Uid == LiftUid; });
				if (BossAt != INDEX_NONE) KillEnemy(Enemies[BossAt]);
				for (const FRuleTile& T : BoardRules) { if (T.Owner == LiftUid) MineAfter++; else Others++; }
				bThawed = bWasFrozen && Grid[0][1].FrozenLeft <= 0.f && CardAllowed(2);
				ClearRun();
				AfterClear = BoardRules.Num() + LockedCards.Num();
			}
			FStep S; S.Name = TEXT("rules_lift");
			S.bPassed = Bs && Mine == 2 && MineAfter == 0 && Others == 1 && bThawed && AfterClear == 0;
			S.Detail = FString::Printf(TEXT("boss death lifted its tiles %d -> %d (other owner's tile kept: %d), defender thawed and card unlocked %s; ClearRun left %d rule tiles/locks"),
				Mine, MineAfter, Others, bThawed ? TEXT("(ok)") : TEXT("(NO)"), AfterClear);
			TestSteps.Add(S);
		}
		{
			// world bosses: Hollowsun / Lanternwyrm / Greyshroud close Hearth Gate / Moonless March / Blind Bastion,
			// spawn on their own bodies, and their three new rules (Eclipse, Shroud, Stride) take hold and lift
			const TArray<FLevelDef>& Lv = PrismData::Levels();
			const bool bPlaced = Lv.IsValidIndex(11) && Lv[2].BossId == 4 && Lv[5].BossId == 5 && Lv[11].BossId == 6;
			const EEnemy Bodies[] = { EEnemy::Hollowsun, EEnemy::Lanternwyrm, EEnemy::Greyshroud };
			int32 Spawned = 0;
			FString Bad;
			for (int32 k = 0; k < 3; ++k)
			{
				WipeBoard();
				// the level's own last wave brings its boss (the same call TickWaves makes on a boss level)
				CampaignLevel = k == 0 ? 2 : (k == 1 ? 5 : 11);
				CurBoard = Lv[CampaignLevel].Board;
				const int32 Want = Lv[CampaignLevel].BossId;
				FEnemy* Bs = SpawnBoss(Want, 2);
				const bool bOk = Bs && Bs->BossId == 4 + k && Bs->Type == Bodies[k] && Bs->HP > 0.f && EnemyHasArtCase(Bodies[k])
					&& PrismData::Enemy(Bodies[k]).bBoss && !PrismData::Enemy(Bodies[k]).bWide && PrismData::Enemy(Bodies[k]).Weight == 0
					&& FindBoss(PrismData::Bosses()[Want].Name) == Want;
				if (bOk) ++Spawned; else Bad += FString::Printf(TEXT(" %s"), *PrismData::Bosses()[4 + k].Name);
			}
			// Eclipse: no sky motes, the ruled row's producer rests, an unruled row's still makes glow; lifted on expiry
			WipeBoard();
			PlaceUnit(1, 1, EUnit::Glowbud); PlaceUnit(4, 1, EUnit::Glowbud);
			Grid[1][1].GlowTimer = 0.f; Grid[4][1].GlowTimer = 0.f;
			AddTestRule(EBoardRule::Eclipse, 1, -1, 1.f, 0.01f, -1);
			TickRules(0.02f);
			const bool bEclLive = AnyRuleLive(EBoardRule::Eclipse) && HasRule(EBoardRule::Eclipse, 1) && !HasRule(EBoardRule::Eclipse, 4);
			const int32 M0 = Motes.Num();
			SkyTimer = 0.f; TickSky(0.01f);
			const int32 SkyEclipsed = Motes.Num() - M0;
			TickDefenders(0.05f);
			const bool bRowRests = Grid[1][1].GlowTimer <= 0.f;            // timer never ran: no mote from row 1
			const bool bOtherMakes = Grid[4][1].GlowTimer > 0.f;           // row 4 produced and re-armed
			TickRules(1.1f);
			const bool bEclGone = !AnyRuleLive(EBoardRule::Eclipse) && BoardRules.Num() == 0;
			const int32 M1 = Motes.Num();
			SkyTimer = 0.f; TickSky(0.01f);
			const int32 SkyAfter = Motes.Num() - M1;
			const bool bEclipse = bEclLive && SkyEclipsed == 0 && bRowRests && bOtherMakes && bEclGone && SkyAfter == 1;
			// Shroud: a Fog board's edge moves 2 columns toward the Keep while it holds, then comes back
			WipeBoard();
			CurBoard = EBoard::Fog;
			const int32 Edge0 = FogEdgeCol();
			FEnemy* Gs = SpawnBoss(6, 2);
			int32 EdgeTele = -1, EdgeLive = -1, EdgeAfter = -1;
			if (Gs)
			{
				DamageEnemy(*Gs, 1e6f, 0.f, true);   // drops to 70%: phase 1 telegraphs Shroud +2
				EdgeTele = FogEdgeCol();
				TickRules(2.1f);
				EdgeLive = FogEdgeCol();
				const int32 GUid = Gs->Uid;
				LiftBossRules(GUid);
				EdgeAfter = FogEdgeCol();
			}
			const bool bShroud = Gs && Edge0 == Cols - PrismConst::FogCols && EdgeTele == Edge0 && EdgeLive == Edge0 - 2 && EdgeAfter == Edge0;
			// Stride: the boss slides to the busiest other lane and seals the tiles it crossed for 6 s
			WipeBoard();
			for (int32 c = 0; c < 4; ++c) PlaceUnit(5, c, EUnit::Basalt);
			FEnemy* Lw = SpawnBoss(5, 2);
			int32 RowAfter = -1, Seals = 0, SealsAfter = -1;
			if (Lw)
			{
				const int32 LUid = Lw->Uid;
				Lw->X = 6.4f;
				DamageEnemy(*Lw, 1e6f, 0.f, true);   // phase 1: Stride x1
				TickRules(2.1f);
				for (const FRuleTile& T : BoardRules) if (T.Rule == EBoardRule::Seal && T.Owner == LUid && T.Col == 6) ++Seals;
				for (int32 k = 0; k < 10; ++k) TickEnemies(0.1f);
				for (const FEnemy& E : Enemies) if (!E.bDead && E.Uid == LUid) RowAfter = E.Row;
				TickRules(6.f);
				SealsAfter = 0;
				for (const FRuleTile& T : BoardRules) if (T.Rule == EBoardRule::Seal) ++SealsAfter;
			}
			const bool bStride = Lw && RowAfter == 5 && Seals == 4 && SealsAfter == 0;
			WipeBoard();
			FStep S; S.Name = TEXT("world_bosses");
			S.bPassed = bPlaced && Spawned == 3 && bEclipse && bShroud && bStride;
			S.Detail = FString::Printf(TEXT("placed on Hearth Gate / Moonless March / Blind Bastion %s; %d/3 spawned on their own bodies%s; Eclipse: sky motes %d (want 0), row 1 rests %s, row 4 makes %s, lifted %s, sky back %d; Shroud fog edge %d -> %d (telegraph) -> %d (live) -> %d (lifted); Stride lane 2 -> %d (want 5), %d crossed tiles sealed (want 4), %d left after 6 s"),
				bPlaced ? TEXT("ok") : TEXT("NO"), Spawned, Bad.IsEmpty() ? TEXT("") : *(TEXT(", bad:") + Bad), SkyEclipsed, bRowRests ? TEXT("ok") : TEXT("NO"), bOtherMakes ? TEXT("ok") : TEXT("NO"),
				bEclGone ? TEXT("ok") : TEXT("NO"), SkyAfter, Edge0, EdgeTele, EdgeLive, EdgeAfter, RowAfter, Seals, SealsAfter);
			TestSteps.Add(S);
		}
		{
			// a campaign boss only brings escorts its level has already introduced, and the level preview lists them
			int32 Checked = 0; FString Bad;
			const TArray<FLevelDef>& Lv = PrismData::Levels();
			for (int32 i = 0; i < Lv.Num(); ++i)
			{
				if (!PrismData::Bosses().IsValidIndex(Lv[i].BossId)) continue;
				const TArray<EEnemy> Foes = LevelFoes(i);
				for (EEnemy E : PrismData::Bosses()[Lv[i].BossId].Escort)
				{
					if (E == EEnemy::Count) continue;
					++Checked;
					bool bMet = false;
					for (EEnemy P : GStdPool) if (P == E && PrismData::Enemy(P).FirstWave <= Lv[i].Waves) bMet = true;
					for (int32 j = 0; j <= i && !bMet; ++j) if (Lv[j].NewFoes.Contains(E)) bMet = true;
					if (!bMet || !Foes.Contains(E)) Bad += FString::Printf(TEXT(" %s@%d%s"), *PrismData::Enemy(E).Name, i + 1, bMet ? TEXT("(not listed)") : TEXT("(not met yet)"));
				}
			}
			FStep S; S.Name = TEXT("boss_escorts_introduced");
			S.bPassed = Checked > 0 && Bad.IsEmpty();
			S.Detail = FString::Printf(TEXT("%d campaign boss escorts checked; every one already met on its level and listed in the preview %s%s"),
				Checked, Bad.IsEmpty() ? TEXT("(ok)") : TEXT("(NO):"), *Bad);
			TestSteps.Add(S);
		}
		{
			// Emberwaste: Cinder Steps lays its two vents; a vent warns VentWarn seconds ahead without harm, then its
			// flare scorches the defender on it (35% of its max) and a foe on it, while a Slagmite drinks it (mends, hastens)
			WipeBoard();
			CampaignLevel = 18; CurBoard = EBoard::Ember;
			SetupHazards();
			const bool bLayout = Vents.Num() == 2 && Vents[0].Row == 1 && Vents[0].Col == 3 && Vents[1].Row == 4 && Vents[1].Col == 5
				&& Vents[0].Cycle > VentWarn && Vents[1].Cycle > VentWarn;
			PlaceUnit(1, 3, EUnit::Basalt);
			const float BasaltFull = MaxHP(Grid[1][3]);
			SpawnEnemy(EEnemy::Murkling, 4, 5.5f);
			const int32 MkIdx = Enemies.Num() - 1;
			const float MkHP0 = Enemies[MkIdx].HP;
			SpawnEnemy(EEnemy::Slagmite, 4, 5.4f);
			const int32 SgIdx = Enemies.Num() - 1;
			Enemies[SgIdx].HP = 0.5f * Enemies[SgIdx].MaxHP;
			SpawnEnemy(EEnemy::Slagmite, 2, 7.4f);
			const int32 CtlIdx = Enemies.Num() - 1;
			for (FVent& V : Vents) V.Cycle = VentWarn + 0.5f;
			TickVents(0.6f);
			const bool bWarned = Vents.Num() == 2 && VentWarning(Vents[0]) && VentWarning(Vents[1])
				&& FMath::IsNearlyEqual(Grid[1][3].HP, BasaltFull, 0.5f) && FMath::IsNearlyEqual(Enemies[MkIdx].HP, MkHP0, 0.5f);
			TickVents(VentWarn);
			const float BasaltFrac = BasaltFull > 0.f ? Grid[1][3].HP / BasaltFull : -1.f;
			const bool bScorched = Grid[1][3].Type == EUnit::Basalt && FMath::IsNearlyEqual(BasaltFrac, 1.f - VentDefenderFrac, 0.02f);
			const bool bFoeHit = Enemies[MkIdx].bDead || Enemies[MkIdx].HP < MkHP0 - 1.f;
			const float SgFrac = Enemies[SgIdx].HP / FMath::Max(1.f, Enemies[SgIdx].MaxHP);
			const bool bDrank = FMath::IsNearlyEqual(SgFrac, 0.5f + PrismData::Enemy(EEnemy::Slagmite).VentMend, 0.02f)
				&& FMath::IsNearlyEqual(Enemies[SgIdx].VentHasteLeft, VentHasteSec, 0.01f) && Enemies[CtlIdx].VentHasteLeft <= 0.f;
			const bool bRearmed = Vents.Num() == 2 && Vents[0].Cycle > VentPeriod - 0.5f && !VentWarning(Vents[0]);
			const float SgX0 = Enemies[SgIdx].X, CtlX0 = Enemies[CtlIdx].X;
			TickEnemies(0.25f);
			const float SgDx = (SgX0 - Enemies[SgIdx].X) / FMath::Max(0.01f, Enemies[SgIdx].SpeedMult);
			const float CtlDx = (CtlX0 - Enemies[CtlIdx].X) / FMath::Max(0.01f, Enemies[CtlIdx].SpeedMult);
			const float HasteRatio = CtlDx > 1e-4f ? SgDx / CtlDx : 0.f;
			const bool bHaste = HasteRatio >= 1.45f && HasteRatio <= 1.75f;
			WipeBoard();
			FStep S; S.Name = TEXT("ember_vents");
			S.bPassed = bLayout && bWarned && bScorched && bFoeHit && bDrank && bRearmed && bHaste;
			S.Detail = FString::Printf(TEXT("Cinder Steps vents at (2,4) and (5,6) %s; warning shown with no harm %s; flare left the Basalt at %.0f%% (want %.0f%%), Murkling scorched %s, Slagmite mended to %.0f%% and hastened %s, vent re-armed %s; hastened pace x%.2f (want x%.1f)"),
				bLayout ? TEXT("(ok)") : TEXT("(NO)"), bWarned ? TEXT("(ok)") : TEXT("(NO)"), BasaltFrac * 100.f, (1.f - VentDefenderFrac) * 100.f,
				bFoeHit ? TEXT("(ok)") : TEXT("(NO)"), SgFrac * 100.f, bDrank ? TEXT("(ok)") : TEXT("(NO)"), bRearmed ? TEXT("(ok)") : TEXT("(NO)"), HasteRatio, VentHasteMult);
			TestSteps.Add(S);
		}
		{
			// Driftspan: Saltwind Span's broken columns are permanent whole-column seals nothing can stand on,
			// that outlast any timer; foes walk straight across, and a Gulfskipper skims them three times as fast
			WipeBoard();
			CampaignLevel = 25; CurBoard = EBoard::Drift;
			SetupHazards();
			const bool bCols = BrokenCols.Num() == 2 && BrokenCols.Contains(3) && BrokenCols.Contains(6);
			auto CountCauseway = [this]()
			{
				int32 N = 0;
				for (const FRuleTile& T : BoardRules)
					if (T.Rule == EBoardRule::Seal && T.Owner == CausewaySealOwner && T.Row == -1 && T.TimeLeft < 0.f) ++N;
				return N;
			};
			const int32 Seals0 = CountCauseway();
			int32 Refused = 0; bool bReason = true; int32 Raft = 0; FString Why;
			for (int32 r = 0; r < Rows; ++r)
			{
				if (!CanStandOn(r, 3, EUnit::Spitter, true, -1, Raft, Why)) ++Refused;
				if (!Why.Contains(TEXT("Broken causeway"))) bReason = false;
			}
			const bool bNextOk = CanStandOn(2, 4, EUnit::Spitter, true, -1, Raft, Why);
			TickRules(30.f);
			const int32 Seals1 = CountCauseway();
			SelectedCard = 0;
			const bool bNoPlace = !TryPlace(2, 6) && Grid[2][6].Type == EUnit::None;
			SpawnEnemy(EEnemy::Murkling, 0, 3.1f);
			const int32 WalkIdx = Enemies.Num() - 1;
			for (int32 k = 0; k < 10; ++k) TickEnemies(0.1f);
			const bool bCrossed = !Enemies[WalkIdx].bDead && Enemies[WalkIdx].X < 3.f;
			SpawnEnemy(EEnemy::Gulfskipper, 1, 6.95f);
			const int32 GapIdx = Enemies.Num() - 1;
			SpawnEnemy(EEnemy::Gulfskipper, 2, 8.6f);
			const int32 LandIdx = Enemies.Num() - 1;
			const float GapX0 = Enemies[GapIdx].X, LandX0 = Enemies[LandIdx].X;
			TickEnemies(0.2f);
			const float GapDx = GapX0 - Enemies[GapIdx].X, LandDx = LandX0 - Enemies[LandIdx].X;
			const float SkimRatio = LandDx > 1e-4f ? GapDx / LandDx : 0.f;
			const bool bSkim = SkimRatio >= 2.7f && SkimRatio <= 3.3f;
			WipeBoard();
			FStep S; S.Name = TEXT("drift_causeway");
			S.bPassed = bCols && Seals0 == 2 && Refused == Rows && bReason && bNextOk && Seals1 == 2 && bNoPlace && bCrossed && bSkim;
			S.Detail = FString::Printf(TEXT("Saltwind Span broken columns 4 and 7 %s; %d permanent causeway seals (want 2), %d after 30 s; column 4 refused in %d/%d lanes, reason \"%s\"; column 5 open %s; card onto column 7 refused %s; a Murkling walked across %s; Gulfskipper pace on the gap x%.2f (want x3)"),
				bCols ? TEXT("(ok)") : TEXT("(NO)"), Seals0, Seals1, Refused, Rows, bReason ? TEXT("ok") : TEXT("WRONG"), bNextOk ? TEXT("(ok)") : TEXT("(NO)"),
				bNoPlace ? TEXT("(ok)") : TEXT("(NO)"), bCrossed ? TEXT("(ok)") : TEXT("(NO)"), SkimRatio);
			TestSteps.Add(S);
		}
		{
			// the map shows the new worlds on their own page: locked until the level before is cleared, the
			// page tabs switch pages, and a click on an open Emberwaste tile opens its picker
			const EPhase SavedPhase = Phase;
			const bool bWasCampaign = bCampaign;
			const int32 SavedPick = CampaignPick, SavedPage = MapPage, SavedCleared = CampaignCleared, SavedLevel = CampaignLevel;
			const TArray<int32> SavedLoadout = CampaignLoadout;
			const bool bWasSwallow = bSwallowRefocusClick;
			ClearRun();
			Phase = EPhase::Title; bCampaign = false; bSwallowRefocusClick = false;
			const TArray<FLevelDef>& Lv = PrismData::Levels();
			int32 EmberN = 0, DriftN = 0;
			for (int32 i = PrismData::ClassicLevels; i < Lv.Num(); ++i)
			{
				if (Lv[i].Board == EBoard::Ember && i < PrismData::ClassicLevels + 6) ++EmberN;
				if (Lv[i].Board == EBoard::Drift && i >= PrismData::ClassicLevels + 6) ++DriftN;
			}
			const bool bShape = Lv.Num() == 30 && EmberN == 6 && DriftN == 6 && MapPageOf(17) == 0 && MapPageOf(18) == 1;
			CampaignCleared = 17;
			CampaignPick = -1;
			OpenLevelPicker(18);
			const bool bLocked = !LevelOpen(18) && CampaignPick == -1;
			CampaignCleared = 18;
			ToggleCampaign();
			const bool bOpensOnNew = bCampaign && MapPage == 1;
			const FBox2D Panel = CampaignPanelRect();
			int32 Tiles = 0; float TileFoot = 0.f;
			for (int32 i = PrismData::ClassicLevels; i < Lv.Num(); ++i)
			{
				const FBox2D R = LevelRect(i);
				if (R.bIsValid && Panel.IsInside(R.Min) && Panel.IsInside(R.Max)) ++Tiles;
				if (R.bIsValid) TileFoot = FMath::Max(TileFoot, float(R.Max.Y));
			}
			const bool bPaged = !LevelRect(0).bIsValid && !LevelRect(17).bIsValid && MapTabRect(0).Min.Y > TileFoot && MapTabRect(1).Max.Y < Panel.Max.Y;
			HandleClick(MapTabRect(0).GetCenter());
			int32 ClassicTiles = 0;
			for (int32 i = 0; i < PrismData::ClassicLevels; ++i) if (LevelRect(i).bIsValid) ++ClassicTiles;
			const bool bTab0 = MapPage == 0 && ClassicTiles == PrismData::ClassicLevels && !LevelRect(18).bIsValid;
			HandleClick(MapTabRect(1).GetCenter());
			const bool bTab1 = MapPage == 1 && bCampaign && CampaignPick == -1;
			HandleClick(LevelRect(19).GetCenter());
			const bool bNextLocked = CampaignPick == -1;
			HandleClick(LevelRect(18).GetCenter());
			const bool bPicked = CampaignPick == 18;
			ClearRun();
			Phase = SavedPhase; bCampaign = bWasCampaign; CampaignPick = SavedPick; MapPage = SavedPage;
			CampaignCleared = SavedCleared; CampaignLevel = SavedLevel; CampaignLoadout = SavedLoadout;
			bSwallowRefocusClick = bWasSwallow; Mode = EMode::Standard;
			FStep S; S.Name = TEXT("new_worlds_map");
			S.bPassed = bShape && bLocked && bOpensOnNew && Tiles == 12 && bPaged && bTab0 && bTab1 && bNextLocked && bPicked;
			S.Detail = FString::Printf(TEXT("%d levels, %d Emberwaste + %d Driftspan after the classic %d %s; level 19 locked until 18 is cleared %s; map opens on the new page %s; %d/12 new tiles inside the panel, paged %s; tabs to classic %s (%d tiles) and back %s; locked level 20 stays shut %s; level 19 opens its picker %s"),
				Lv.Num(), EmberN, DriftN, PrismData::ClassicLevels, bShape ? TEXT("(ok)") : TEXT("(NO)"), bLocked ? TEXT("(ok)") : TEXT("(NO)"),
				bOpensOnNew ? TEXT("(ok)") : TEXT("(NO)"), Tiles, bPaged ? TEXT("(ok)") : TEXT("(NO)"), bTab0 ? TEXT("(ok)") : TEXT("(NO)"), ClassicTiles,
				bTab1 ? TEXT("(ok)") : TEXT("(NO)"), bNextLocked ? TEXT("(ok)") : TEXT("(NO)"), bPicked ? TEXT("(ok)") : TEXT("(NO)"));
			TestSteps.Add(S);
		}
		{
			// each new world closes on its own boss: Scoriarch on Furnace Crown, Spanbreaker on The Last Span. The
			// Spanbreaker's first phase seals tiles in its lane but never on a broken column, and lifting it spares them
			const TArray<FBossDef>& Bs = PrismData::Bosses();
			const TArray<FLevelDef>& Lv = PrismData::Levels();
			const bool bTable = Bs.Num() == 9 && Bs[7].Body == EEnemy::Scoriarch && Bs[8].Body == EEnemy::Spanbreaker
				&& Bs[7].Phases.Num() == 3 && Bs[8].Phases.Num() == 3
				&& Lv.IsValidIndex(29) && Lv[23].BossId == 7 && Lv[29].BossId == 8
				&& PrismData::Enemy(EEnemy::Scoriarch).bBoss && PrismData::Enemy(EEnemy::Spanbreaker).bBoss
				&& PrismData::Enemy(EEnemy::Scoriarch).Weight == 0 && PrismData::Enemy(EEnemy::Spanbreaker).Weight == 0;
			const bool bArt = EnemyHasArtCase(EEnemy::Slagmite) && EnemyHasArtCase(EEnemy::Gulfskipper)
				&& EnemyHasArtCase(EEnemy::Scoriarch) && EnemyHasArtCase(EEnemy::Spanbreaker);
			WipeBoard();
			CampaignLevel = 29; CurBoard = EBoard::Drift;
			SetupHazards();
			FEnemy* Sp = bTable ? SpawnBoss(8, 2) : nullptr;
			int32 BossSeals = 0, OnGap = 0, OffLane = 0, AfterLift = -1, CausewayLeft = -1;
			if (Sp)
			{
				const int32 SUid = Sp->Uid;
				DamageEnemy(*Sp, 1e6f, 0.f, true);   // drops to 70%: phase 1 seals three tiles in lane 3
				TickRules(2.1f);
				for (const FRuleTile& T : BoardRules)
				{
					if (T.Rule != EBoardRule::Seal || T.Owner != SUid) continue;
					++BossSeals;
					if (T.Col == 4 || T.Col == 6) ++OnGap;
					if (T.Row != 2) ++OffLane;
				}
				LiftBossRules(SUid);
				AfterLift = 0; CausewayLeft = 0;
				for (const FRuleTile& T : BoardRules)
				{
					if (T.Owner == SUid) ++AfterLift;
					if (T.Owner == CausewaySealOwner) ++CausewayLeft;
				}
			}
			const bool bSpan = Sp && BossSeals >= 1 && OnGap == 0 && OffLane == 0 && AfterLift == 0 && CausewayLeft == 2;
			WipeBoard();
			CampaignLevel = 23; CurBoard = EBoard::Ember;
			SetupHazards();
			FEnemy* Sc = bTable ? SpawnBoss(7, 2) : nullptr;
			bool bScoria = false;
			if (Sc)
			{
				DamageEnemy(*Sc, 1e6f, 0.f, true);
				bScoria = Sc->BossStage == 1 && Sc->Type == EEnemy::Scoriarch && BossShout == Bs[7].Phases[0].Shout;
			}
			WipeBoard();
			FStep S; S.Name = TEXT("new_bosses");
			S.bPassed = bTable && bArt && bSpan && bScoria;
			S.Detail = FString::Printf(TEXT("boss table %s (%d bosses, Furnace Crown / The Last Span); hand-built art for the four new foes %s; Spanbreaker sealed %d tiles in its lane (%d on a broken column, %d off-lane), %d left after the lift, %d causeway seals kept (want 2); Scoriarch begins its first phase %s"),
				bTable ? TEXT("ok") : TEXT("NO"), Bs.Num(), bArt ? TEXT("(ok)") : TEXT("(NO)"), BossSeals, OnGap, OffLane, AfterLift, CausewayLeft, bScoria ? TEXT("(ok)") : TEXT("(NO)"));
			TestSteps.Add(S);
		}
		{
			// each new world has its own battle loop: built, distinct from the classic loop and each other, and picked by its board
			const bool bSynth = Synth != nullptr;
			const int32 LenB = bSynth ? Synth->LoopSamples(EMusic::Battle) : 0;
			const int32 LenE = bSynth ? Synth->LoopSamples(EMusic::Ember) : 0;
			const int32 LenD = bSynth ? Synth->LoopSamples(EMusic::Drift) : 0;
			const double PrB = bSynth ? Synth->LoopPrint(EMusic::Battle) : 0.0;
			const double PrE = bSynth ? Synth->LoopPrint(EMusic::Ember) : 0.0;
			const double PrD = bSynth ? Synth->LoopPrint(EMusic::Drift) : 0.0;
			const bool bBuilt = LenB > 0 && LenE > 0 && LenD > 0 && (!bSynth || Synth->LoopSamples(EMusic::Title) == 0);
			const bool bDistinct = !FMath::IsNearlyEqual(PrB, PrE, 1e-6) && !FMath::IsNearlyEqual(PrB, PrD, 1e-6) && !FMath::IsNearlyEqual(PrE, PrD, 1e-6);
			bool bPick = MusicFor(EBoard::Ember) == EMusic::Ember && MusicFor(EBoard::Drift) == EMusic::Drift;
			for (EBoard B : { EBoard::Day, EBoard::Night, EBoard::Water, EBoard::Fog, EBoard::Roof })
				if (MusicFor(B) != EMusic::Battle) bPick = false;
			FStep S; S.Name = TEXT("music_variants");
			S.bPassed = bSynth && bBuilt && bDistinct && bPick;
			S.Detail = FString::Printf(TEXT("battle loops built %s (classic %d, Emberwaste %d, Driftspan %d samples); fingerprints %.4f / %.4f / %.4f distinct %s; boards pick their loop %s"),
				bBuilt ? TEXT("(ok)") : TEXT("(NO)"), LenB, LenE, LenD, PrB, PrE, PrD, bDistinct ? TEXT("(ok)") : TEXT("(NO)"), bPick ? TEXT("(ok)") : TEXT("(NO)"));
			TestSteps.Add(S);
		}
		{
			// content breadth: campaign level objectives. Every classic board and both new worlds carry at least two;
			// each objective has a name and a line of text; a Reliquary sits clear of vents, broken columns, the Keep
			// column and where burrowers surface; a Lean stores level bars every glow producer and nothing else
			const TArray<FLevelDef>& Lv = PrismData::Levels();
			TMap<EBoard, int32> PerBoard;
			int32 Goals = 0, Blank = 0, BadTile = 0, Lean = 0, LeanWrong = 0;
			for (int32 i = 0; i < Lv.Num(); ++i)
			{
				const FLevelDef& L = Lv[i];
				if (L.Goal == ELevelGoal::Waves) continue;
				++Goals;
				PerBoard.FindOrAdd(L.Board)++;
				if (PrismData::GoalName(L.Goal).IsEmpty() || PrismData::GoalText(L).IsEmpty() || PrismData::GoalName(L.Goal) == PrismData::GoalName(ELevelGoal::Waves)) ++Blank;
				if (L.Goal == ELevelGoal::Reliquary)
				{
					TArray<FIntPoint> V; TArray<int32> Br;
					PrismData::BoardHazards(L.Board, &L, PrismConst::Cols, V, Br);
					const bool bIn = L.GoalTile.X >= 0 && L.GoalTile.X < Rows && L.GoalTile.Y >= 2 && L.GoalTile.Y < PrismConst::Cols - 1;
					if (!bIn || V.Contains(L.GoalTile) || Br.Contains(L.GoalTile.Y) || L.BeltId >= 0) ++BadTile;
				}
				if (L.Goal == ELevelGoal::NoProducers)
				{
					++Lean;
					for (EUnit U : PrismData::CardUnits())
						if (PrismData::GoalBarsUnit(L, U) != (PrismData::Unit(U).GlowInterval > 0)) ++LeanWrong;
					if (!PrismData::GoalBarsUnit(L, EUnit::Glowbud) || L.GoalValue <= 0) ++LeanWrong;
				}
				if ((L.Goal == ELevelGoal::Cap || L.Goal == ELevelGoal::Fusions) && L.GoalValue <= 0) ++BadTile;
			}
			int32 Thin = 0;
			for (EBoard B : { EBoard::Day, EBoard::Night, EBoard::Water, EBoard::Fog, EBoard::Roof, EBoard::Ember, EBoard::Drift })
				if (PerBoard.FindRef(B) < 2) ++Thin;
			bool bWavesFree = true;
			for (EUnit U : PrismData::CardUnits()) if (PrismData::GoalBarsUnit(Lv[0], U)) bWavesFree = false;
			FStep S; S.Name = TEXT("level_goals_data");
			S.bPassed = Goals >= 14 && Thin == 0 && Blank == 0 && BadTile == 0 && Lean >= 2 && LeanWrong == 0 && bWavesFree && Lv[0].Goal == ELevelGoal::Waves;
			S.Detail = FString::Printf(TEXT("%d levels carry an objective, %d world(s) with fewer than two %s; unnamed %d, misplaced Reliquary / empty quota %d %s; %d Lean stores levels bar exactly the producers %s; a plain level bars nothing %s"),
				Goals, Thin, Thin == 0 ? TEXT("(ok)") : TEXT("(NO)"), Blank, BadTile, Blank + BadTile == 0 ? TEXT("(ok)") : TEXT("(NO)"), Lean,
				LeanWrong == 0 && Lean >= 2 ? TEXT("(ok)") : TEXT("(NO)"), bWavesFree ? TEXT("(ok)") : TEXT("(NO)"));
			TestSteps.Add(S);
		}
		{
			// the objectives bite in play: a foe at the pylons fails Unbroken Keep (and nothing on a plain level), a foe on
			// foot on the Reliquary fails it while one in the next lane does not, the defender cap refuses one past the cap,
			// Lean stores refuses a producer card, and a Fusion quota level is lost short of its quota and won with it
			const int32 SavedCard = SelectedCard;
			const TArray<int32> SavedLoadout = CampaignLoadout;
			const int32 Spit = PrismData::CardUnits().IndexOfByKey(EUnit::Spitter);
			// Unbroken Keep (level 5) against a plain level (level 1)
			WipeBoard();
			CampaignLevel = 0;
			SpawnEnemy(EEnemy::Murkling, 2, PylonX + 0.15f);
			TickEnemies(0.01f);
			const bool bPlainHolds = Phase == EPhase::Playing && GoalLossReason.IsEmpty();
			WipeBoard();
			CampaignLevel = 4;
			SpawnEnemy(EEnemy::Murkling, 2, PylonX + 0.15f);
			TickEnemies(0.01f);
			const bool bKeepFails = Phase == EPhase::Lost && GoalLossReason.Contains(TEXT("pylons")) && LossRow == 2;
			// Guard the Reliquary (level 2, lane 3 column 3)
			WipeBoard();
			CampaignLevel = 1;
			SetupHazards();
			const FIntPoint Rq = PrismData::Levels()[1].GoalTile;
			int32 Raft = 0; FString Why;
			const bool bNoStand = !CanStandOn(Rq.X, Rq.Y, EUnit::Spitter, true, -1, Raft, Why) && Why.Contains(TEXT("Reliquary"));
			SpawnEnemy(EEnemy::Murkling, (Rq.X + 1) % Rows, float(Rq.Y) + 0.3f);
			TickEnemies(0.01f);
			const bool bNextLane = Phase == EPhase::Playing;
			SpawnEnemy(EEnemy::Murkling, Rq.X, float(Rq.Y) + 0.45f);
			TickEnemies(0.01f);
			const bool bRelicFails = Phase == EPhase::Lost && GoalLossReason.Contains(TEXT("Reliquary"));
			// Batch G: the check is a crossing test. A foe that starts past the tile walks on safely; a hop that clears the
			// tile in one frame still counts; an Imp a hurt Brute throws over the tile fails the level on landing
			WipeBoard();
			CampaignLevel = 1;
			SetupHazards();
			SpawnEnemy(EEnemy::Murkling, Rq.X, float(Rq.Y) - 0.6f);
			TickEnemies(0.01f);
			TickEnemies(0.01f);
			const bool bPastSafe = Phase == EPhase::Playing && GoalLossReason.IsEmpty();
			// in play: a foe checked short of the tile that is past it on its next check (a hop) fails the level
			WipeBoard(); CampaignLevel = 1; SetupHazards();
			SpawnEnemy(EEnemy::Murkling, Rq.X, float(Rq.Y) + 1.2f);
			TickEnemies(0.01f);
			const bool bHopShort = Phase == EPhase::Playing && Enemies.Num() == 1;
			if (Enemies.Num() == 1) Enemies[0].X = float(Rq.Y) - 0.4f;
			TickEnemies(0.01f);
			const bool bHopCounts = bHopShort && Phase == EPhase::Lost && GoalLossReason.Contains(TEXT("Reliquary"));
			// a foe already past the tile that is shoved back out over it (a Gustbell toll) is not counted where it lands
			WipeBoard(); CampaignLevel = 1; SetupHazards();
			SpawnEnemy(EEnemy::Murkling, Rq.X, float(Rq.Y) - 0.3f);
			TickEnemies(0.01f);
			if (Enemies.Num() == 1) Enemies[0].X += 1.2f;
			TickEnemies(0.01f);
			const bool bShoveSafe = Enemies.Num() == 1 && Phase == EPhase::Playing && GoalLossReason.IsEmpty();
			// a foe that appears on the tile's column (a rider dropped there) and walks off it in its first frame counts
			WipeBoard(); CampaignLevel = 1; SetupHazards();
			SpawnEnemy(EEnemy::Murkling, Rq.X, float(Rq.Y));
			if (Enemies.Num() == 1) Enemies[0].X = float(Rq.Y) - 0.05f;   // as if it walked off before its first check
			TickEnemies(0.01f);
			const bool bDropCounts = Phase == EPhase::Lost && GoalLossReason.Contains(TEXT("Reliquary"));
			WipeBoard();
			CampaignLevel = 1;
			SetupHazards();
			{
				FEnemy& B = SpawnEnemy(EEnemy::Brute, Rq.X, float(Rq.Y) + 1.5f);
				B.HP = B.MaxHP * 0.4f;
			}
			TickEnemies(0.01f);
			const bool bBruteSafe = Phase == EPhase::Playing;   // the Brute itself is still short of the tile
			TickEnemies(0.01f);
			const bool bThrowFails = bBruteSafe && Phase == EPhase::Lost && GoalLossReason.Contains(TEXT("Reliquary")) && GoalLossReason.Contains(PrismData::Enemy(EEnemy::Imp).Name);
			const FString ThrowWhy = GoalLossReason;
			// Defender cap (level 3: at most 14)
			WipeBoard();
			CampaignLevel = 2;
			const int32 Cap = PrismData::Levels()[2].GoalValue;
			for (int32 k = 0; k < Cap - 1; ++k) PlaceUnit(k % Rows, 1 + k / Rows, EUnit::Basalt);
			SelectedCard = Spit;
			Glow = 1000.f;   // both drops are paid for, so only the cap can refuse the second
			const bool bUnderCap = TryPlace(0, 7) && DefenderCount() == Cap;
			if (CardCooldown.IsValidIndex(Spit)) CardCooldown[Spit] = 0.f;
			Glow = 1000.f;
			SelectedCard = Spit;   // a drop clears the hand, so pick the card up again
			Banner.Empty();
			const bool bCapRefused = !TryPlace(1, 7) && Grid[1][7].Type == EUnit::None && Banner.Contains(TEXT("Defender cap"));
			const FString CapWhy = Banner;
			// Lean stores (level 20): the producer card is barred even when picked, an attacker is not
			WipeBoard();
			CampaignLevel = 19;
			CampaignLoadout = { 0, Spit };
			const bool bLeanBars = !CardAllowed(0) && CardAllowed(Spit);
			// Fusion quota (level 4: 2 fusions) - the last wave cleared short of the quota loses, with it wins.
			// The fusions are real drops through TryPlace, not a counter set by hand.
			int32 QA = INDEX_NONE, QB = INDEX_NONE;
			for (const FRecipe& Rc : PrismData::Recipes())
			{
				const int32 Ia = PrismData::CardUnits().IndexOfByKey(Rc.A), Ib = PrismData::CardUnits().IndexOfByKey(Rc.B);
				if (Rc.Gate == 0 && Ia != INDEX_NONE && Ib != INDEX_NONE && Ia != Ib) { QA = Ia; QB = Ib; break; }
			}
			auto RealFusions = [&](int32 N) -> int32
			{
				int32 Done = 0;
				for (int32 i = 0; i < N && QA != INDEX_NONE; ++i)
				{
					PlaceUnit(i, 2, PrismData::CardUnits()[QA]);
					SelectedBelt = -1; SelectedCard = QB; Glow = 1000.f;
					if (CardCooldown.IsValidIndex(QB)) CardCooldown[QB] = 0.f;
					const int32 Before = Fusions;
					if (TryPlace(i, 2) && Fusions == Before + 1) Done++;
				}
				return Done;
			};
			const int32 Quota = PrismData::Levels()[3].GoalValue;
			WipeBoard();
			CampaignLevel = 3;
			CampaignLoadout = { QA, QB };
			Fusions = 0;   // WipeBoard keeps the run's count, so each case starts from none
			const int32 ShortMade = RealFusions(Quota - 1);
			const bool bShortCount = Fusions == Quota - 1;
			TotalWaves = Wave = PrismData::Levels()[3].Waves;
			Simulate(0.01f);
			const bool bShort = ShortMade == Quota - 1 && bShortCount && Phase == EPhase::Lost && GoalLossReason.Contains(TEXT("fusions"));
			WipeBoard();
			CampaignLevel = 3;
			CampaignLoadout = { QA, QB };
			Fusions = 0;
			const int32 FullMade = RealFusions(Quota);
			const bool bFullCount = Fusions == Quota;
			TotalWaves = Wave = PrismData::Levels()[3].Waves;
			Simulate(0.01f);
			const bool bQuota = FullMade == Quota && bFullCount && Phase == EPhase::Won && GoalLossReason.IsEmpty();
			WipeBoard();
			SelectedCard = SavedCard; CampaignLoadout = SavedLoadout;
			FStep S; S.Name = TEXT("level_goal_rules");
			S.Detail = FString::Printf(TEXT("plain level ignores the pylons %s, Unbroken Keep fails there %s; Reliquary tile refused %s, next lane safe %s, a foe on it fails the level %s, one already past walks on %s, a hop over counts %s, a shove back over is safe %s, one dropped on the column counts %s, an Imp thrown over fails it %s%s; cap of %d placed to the cap %s, one more refused %s%s; Lean stores bars the producer only %s; quota short loses %s, quota met wins %s"),
				bPlainHolds ? TEXT("(ok)") : TEXT("(NO)"), bKeepFails ? TEXT("(ok)") : TEXT("(NO)"), bNoStand ? TEXT("(ok)") : TEXT("(NO)"), bNextLane ? TEXT("(ok)") : TEXT("(NO)"),
				bRelicFails ? TEXT("(ok)") : TEXT("(NO)"), bPastSafe ? TEXT("(ok)") : TEXT("(NO)"), bHopCounts ? TEXT("(ok)") : TEXT("(NO)"),
				bShoveSafe ? TEXT("(ok)") : TEXT("(NO)"), bDropCounts ? TEXT("(ok)") : TEXT("(NO)"), bThrowFails ? TEXT("(ok)") : TEXT("(NO)"), bThrowFails ? TEXT("") : *FString::Printf(TEXT(" [phase %d, said \"%s\"]"), (int32)Phase, *ThrowWhy), Cap, bUnderCap ? TEXT("(ok)") : TEXT("(NO)"), bCapRefused ? TEXT("(ok)") : TEXT("(NO)"),
				bCapRefused ? TEXT("") : *FString::Printf(TEXT(" [said \"%s\"]"), *CapWhy), bLeanBars ? TEXT("(ok)") : TEXT("(NO)"),
				bShort ? TEXT("(ok)") : TEXT("(NO)"), bQuota ? TEXT("(ok)") : TEXT("(NO)"));
			S.bPassed = bPlainHolds && bKeepFails && bNoStand && bNextLane && bRelicFails && bPastSafe && bHopCounts && bShoveSafe && bDropCounts && bThrowFails && bUnderCap && bCapRefused && bLeanBars && bShort && bQuota;
			TestSteps.Add(S);
		}
		const FRandomStream SavedBeltRng = BeltRng;
		{
			// the Shardstream deals from its own seeded stream: level 15's belt replays one fixed sequence,
			// never a Glowbud (no glow economy on a belt), and the Basalt pity card lands by the seventh deal
			WipeBoard();
			const FRandomStream MainBefore = Rng;
			StartBelt(0, 15);
			FString Seq;
			bool bNoGlowbud = true;
			int32 PityAt = -1;
			const int32 PityCard = PrismData::Belts().IsValidIndex(0) ? PrismData::Belts()[0].PityCard : -1;
			for (int32 i = 0; i < 10; ++i)
			{
				DealBeltCard();
				const int32 C = Belt.Num() ? Belt.Last().Card : -1;
				Seq += FString::Printf(TEXT("%s%d"), i ? TEXT(",") : TEXT(""), C);
				if (C == 0) bNoGlowbud = false;
				if (C == PityCard && PityAt < 0) PityAt = i + 1;
			}
			const bool bMainUntouched = Rng.GetCurrentSeed() == MainBefore.GetCurrentSeed();
			const FString Expected = TEXT("1,1,3,9,3,2,10,9,4,2");   // recorded from the first run of this seed
			// the pity rule itself: after PityAfter deals without the pity card, the next deal is forced to it
			const int32 PityAfter = PrismData::Belts().IsValidIndex(0) ? PrismData::Belts()[0].PityAfter : 0;
			BeltSinceP = PityAfter;
			DealBeltCard();
			const bool bForced = Belt.Num() == 11 && Belt.Last().Card == PityCard && BeltSinceP == 0;
			Belt.SetNum(10);
			const bool bLevel = PrismData::Levels().IsValidIndex(15) && PrismData::Levels()[15].BeltId == 0;
			FStep S; S.Name = TEXT("belt_deal_det");
			S.bPassed = bLevel && Belt.Num() == 10 && Seq == Expected && bNoGlowbud && PityAt >= 1 && PityAt <= 7 && bForced && bMainUntouched;
			S.Detail = FString::Printf(TEXT("level 16 is a belt level %s; deals [%s] (expected [%s]), Glowbud dealt %s, pity card %d first at deal %d, forced after %d dry deals %s, main Rng untouched %s"),
				bLevel ? TEXT("(ok)") : TEXT("(NO)"), *Seq, *Expected, bNoGlowbud ? TEXT("never") : TEXT("YES"), PityCard, PityAt, PityAfter, bForced ? TEXT("yes") : TEXT("NO"), bMainUntouched ? TEXT("yes") : TEXT("NO"));
			TestSteps.Add(S);
		}
		{
			// a belt card is free: no glow spent, no card cooldown started, and its slot is consumed
			WipeBoard();
			StartBelt(0, 15);
			Glow = 0.f;
			FBeltCard BC; BC.Card = 1; Belt.Add(BC);   // a Spitter
			FBeltCard BD; BD.Card = 2; Belt.Add(BD);   // a Basalt behind it, to show the belt closing up
			HandleBeltKey(0);
			const bool bHeld = HeldUnit() == 1;
			const float CdBefore = CardCooldown.IsValidIndex(1) ? CardCooldown[1] : -1.f;
			const bool bPlaced = TryPlace(2, 3);
			const float CdAfter = CardCooldown.IsValidIndex(1) ? CardCooldown[1] : -1.f;
			const bool bCell = Grid[2][3].Type == EUnit::Spitter;
			FStep S; S.Name = TEXT("belt_place_free");
			S.bPassed = bHeld && bPlaced && bCell && Glow == 0.f && CdAfter == CdBefore && Belt.Num() == 1 && Belt[0].Card == 2 && SelectedBelt == -1;
			S.Detail = FString::Printf(TEXT("held slot 0 %s; placed %s (cell Spitter %s) with 0 glow -> glow %.0f; card cooldown %.1f -> %.1f; belt %d card(s) left, front card %d, selection %d"),
				bHeld ? TEXT("ok") : TEXT("NO"), bPlaced ? TEXT("yes") : TEXT("NO"), bCell ? TEXT("yes") : TEXT("NO"), Glow, CdBefore, CdAfter,
				Belt.Num(), Belt.Num() ? Belt[0].Card : -1, SelectedBelt);
			TestSteps.Add(S);
		}
		{
			// a belt card dropped on a matching defender resolves a Fuse through the same resolver and spends the slot
			WipeBoard();
			StartBelt(0, 15);
			PlaceUnit(1, 2, EUnit::Spitter);
			const float GlowBefore = Glow;
			FBeltCard BC; BC.Card = 1; Belt.Add(BC);
			LastFuseRecipe = -1;
			HandleBeltKey(0);
			const bool bDone = TryPlace(1, 2);
			const bool bFused = PrismData::Recipes().IsValidIndex(LastFuseRecipe) && Grid[1][2].Type == EUnit::TwinSpitter;
			FStep S; S.Name = TEXT("belt_fuse");
			S.bPassed = bDone && bFused && Belt.Num() == 0 && SelectedBelt == -1 && Glow == GlowBefore;
			S.Detail = FString::Printf(TEXT("belt Spitter onto a Spitter: drop %s, recipe %d, cell %s; belt %d card(s) left, glow %.0f -> %.0f"),
				bDone ? TEXT("ok") : TEXT("refused"), LastFuseRecipe, *PrismData::Unit(Grid[1][2].Type).Name, Belt.Num(), GlowBefore, Glow);
			TestSteps.Add(S);
		}
		{
			// a boss Lock on a belt run picks only cards that are actually on the belt (and not already locked)
			WipeBoard();
			StartBelt(0, 15);
			FBeltCard B1; B1.Card = 1; Belt.Add(B1);
			FBeltCard B3; B3.Card = 3; Belt.Add(B3);
			FString Bad;
			for (int32 i = 0; i < PrismData::CardUnits().Num(); ++i)
				if (LockCandidate(i) != (i == 1 || i == 3)) Bad += FString::Printf(TEXT(" %d"), i);
			LockedCards.Add(3);
			const bool bSkipLocked = !LockCandidate(3) && LockCandidate(1);
			LockedCards.Remove(3);
			FStep S; S.Name = TEXT("belt_lock_onbelt");
			S.bPassed = Bad.IsEmpty() && bSkipLocked;
			S.Detail = FString::Printf(TEXT("belt holds cards 1 and 3: lock candidates wrong for [%s]; an already-locked card is skipped %s"),
				*Bad, bSkipLocked ? TEXT("(ok)") : TEXT("(NO)"));
			TestSteps.Add(S);
		}
		{
			// a click lands on a belt card where it is drawn while it still slides in, not on its final slot
			WipeBoard();
			StartBelt(0, 15);
			FBeltCard B0; B0.Card = 1; B0.Age = 100.f; Belt.Add(B0);
			FBeltCard B1; B1.Card = 2; Belt.Add(B1);
			const float Pitch = float(CardRect(1).Min.X - CardRect(0).Min.X);
			const float Dist = float(CardRect(TrayCount()).Min.X - CardRect(1).Min.X);
			const float Target = FMath::Min(2.5f * Pitch, Dist * 0.5f);
			Belt[1].Age = FMath::Max(0.f, (Dist - Target) / (120.f * UiScale()));
			const FBox2D Drawn = BeltCardRect(1);
			const float Slid = float(Drawn.Min.X - CardRect(1).Min.X);
			SelectedBelt = -1;
			HandleClick(Drawn.GetCenter());
			const bool bHitMoving = SelectedBelt == 1;
			SelectedBelt = -1;
			FStep S; S.Name = TEXT("belt_click_slide");
			S.bPassed = Slid > Pitch && bHitMoving;
			S.Detail = FString::Printf(TEXT("slot 1 drawn %.0f px right of its slot (pitch %.0f); a click on the drawn card selected slot %d"),
				Slid, Pitch, bHitMoving ? 1 : SelectedBelt);
			TestSteps.Add(S);
		}
		{
			// a card dealt a moment ago starts its slide on the trash slot; with a belt card held, a click on the
			// trash still discards the held card instead of selecting the fresh one
			WipeBoard();
			StartBelt(0, 15);
			FBeltCard B0; B0.Card = 1; B0.Age = 100.f; Belt.Add(B0);
			FBeltCard B1; B1.Card = 2; B1.Age = 0.f; Belt.Add(B1);
			const FBox2D Trash = CardRect(TrayCount());
			const bool bOverlap = BeltCardRect(1).Intersect(Trash);
			SelectedBelt = 0;
			HandleClick(Trash.GetCenter());
			const bool bDiscarded = SelectedBelt == -1 && Belt.Num() == 1 && Belt.IsValidIndex(0) && Belt[0].Card == 2;
			SelectedBelt = -1;
			FStep S; S.Name = TEXT("belt_trash_over_fresh");
			S.bPassed = bOverlap && bDiscarded;
			S.Detail = FString::Printf(TEXT("fresh card overlaps trash %s; trash click with slot 0 held: %d card(s) left, first card %d, selected %d"),
				bOverlap ? TEXT("(yes)") : TEXT("(NO)"), Belt.Num(), Belt.IsValidIndex(0) ? Belt[0].Card : -1, SelectedBelt);
			TestSteps.Add(S);
		}
		{
			// a belt level's picker has no card grid: a click there does not toggle a card, and Start needs no loadout
			const EPhase SavedPhase = Phase;
			const TArray<int32> SavedLoadout = CampaignLoadout;
			const int32 SavedCleared = CampaignCleared;
			const EBoard SavedBoard = CurBoard;
			const float SavedGlow = Glow;
			const int32 SavedWaves = TotalWaves;
			const float SavedWaveTimer = WaveTimer;
			const bool bFlags = LevelIsBelt(15) && !LevelIsBelt(0);
			TArray<bool> NewFlags;
			const TArray<EEnemy> Foes = LevelFoes(15, &NewFlags);
			int32 NumNew = 0; for (bool b : NewFlags) NumNew += b ? 1 : 0;
			ClearRun();
			Phase = EPhase::Title;
			bCampaign = true;
			CampaignCleared = FMath::Max(CampaignCleared, 15);
			CampaignPick = 15;
			CampaignLoadout.Reset();
			HandleClick(PickCardRect(0).GetCenter());
			const bool bNoToggle = CampaignLoadout.Num() == 0 && CampaignPick == 15 && bCampaign;
			StartLevel(15);
			const bool bStarted = Phase == EPhase::Playing && bBelt && CampaignLevel == 15;
			ClearRun();
			Phase = SavedPhase; bCampaign = false; CampaignPick = -1; CampaignLevel = -1;
			CampaignLoadout = SavedLoadout; CampaignCleared = SavedCleared; CurBoard = SavedBoard;
			Glow = SavedGlow; TotalWaves = SavedWaves; WaveTimer = SavedWaveTimer; Mode = EMode::Standard;
			FStep S; S.Name = TEXT("belt_picker");
			S.bPassed = bFlags && Foes.Num() > 0 && NewFlags.Num() == Foes.Num() && bNoToggle && bStarted;
			S.Detail = FString::Printf(TEXT("level 16 belt / level 1 not %s; foes ahead %d (%d new); click on the card grid toggled nothing %s; Start with an empty loadout %s"),
				bFlags ? TEXT("(ok)") : TEXT("(NO)"), Foes.Num(), NumNew, bNoToggle ? TEXT("(ok)") : TEXT("(NO)"), bStarted ? TEXT("started the belt run") : TEXT("REFUSED"));
			TestSteps.Add(S);
		}
		{
			// Mendmoss mends the eight around it at 12 HP/s, never past a defender's own max; a defender two tiles off is untouched
			WipeBoard();
			PlaceUnit(2, 3, EUnit::Basalt);
			PlaceUnit(2, 4, EUnit::Mendmoss);
			PlaceUnit(2, 6, EUnit::Basalt);
			const float Cap = MaxHP(Grid[2][3]);
			Grid[2][3].HP = Cap - 100.f;
			Grid[2][6].HP = Cap - 100.f;
			for (int32 k = 0; k < 10; ++k) TickDefenders(0.1f);
			const float After1 = Grid[2][3].HP;
			const bool bRose = FMath::IsNearlyEqual(After1, Cap - 100.f + 12.f, 0.5f);
			for (int32 k = 0; k < 200; ++k) TickDefenders(0.1f);
			const float AfterAll = Grid[2][3].HP;
			const bool bCapped = FMath::IsNearlyEqual(AfterAll, Cap, 0.01f) && AfterAll <= Cap;
			const bool bFar = FMath::IsNearlyEqual(Grid[2][6].HP, Cap - 100.f, 0.01f);
			FStep S; S.Name = TEXT("support_mendmoss_heal");
			S.bPassed = bRose && bCapped && bFar;
			S.Detail = FString::Printf(TEXT("neighbour %.0f/%.0f -> %.1f after 1 s %s; after 21 s %.2f (max %.0f) %s; a defender two tiles off stays %.0f %s"),
				Cap - 100.f, Cap, After1, bRose ? TEXT("(ok)") : TEXT("(NO)"), AfterAll, Cap, bCapped ? TEXT("(ok)") : TEXT("(NO)"),
				Grid[2][6].HP, bFar ? TEXT("(ok)") : TEXT("(NO)"));
			TestSteps.Add(S);
		}
		{
			// Chordstone: its four orthogonal neighbours act at 0.85x; a diagonal one does not; Quickglass (0.8) wins rather than stacking
			WipeBoard();
			PlaceUnit(1, 2, EUnit::Spitter);
			PlaceUnit(1, 3, EUnit::Chordstone);
			PlaceUnit(2, 4, EUnit::Spitter);
			const float Beside = IntervalMult(Grid[1][2], 1, 2), Diag = IntervalMult(Grid[2][4], 2, 4);
			SpawnEnemy(EEnemy::Murkling, 1, 7.5f);
			Grid[1][2].FireTimer = 0.01f;
			TickDefenders(0.02f);
			const float Live = Grid[1][2].FireTimer;
			const float Want = PrismData::Unit(EUnit::Spitter).FireInterval * 0.85f;
			Grid[1][2].Mods |= Mod_Quick;
			const float WithQuick = IntervalMult(Grid[1][2], 1, 2);
			Grid[1][2].Mods &= ~Mod_Quick;
			const bool bAura = FMath::IsNearlyEqual(Beside, 0.85f) && FMath::IsNearlyEqual(Diag, 1.f);
			const bool bLive = FMath::IsNearlyEqual(Live, Want, 0.01f);
			const bool bNoStack = FMath::IsNearlyEqual(WithQuick, 0.8f);
			FStep S; S.Name = TEXT("support_chordstone_cadence");
			S.bPassed = bAura && bLive && bNoStack;
			S.Detail = FString::Printf(TEXT("beside x%.2f, diagonal x%.2f %s; a shot reset the neighbour's fire timer to %.3f (want %.3f) %s; with Quickglass x%.2f (want 0.80, no stacking) %s"),
				Beside, Diag, bAura ? TEXT("(ok)") : TEXT("(NO)"), Live, Want, bLive ? TEXT("(ok)") : TEXT("(NO)"), WithQuick, bNoStack ? TEXT("(ok)") : TEXT("(NO)"));
			TestSteps.Add(S);
		}
		{
			// Gustbell: a toll shoves every walker in its lane back 1.2 tiles; a boss stands fast; the next lane is untouched; then it waits 9 s
			WipeBoard();
			PlaceUnit(3, 1, EUnit::Gustbell);
			FEnemy& M0 = SpawnEnemy(EEnemy::Murkling, 3, 5.f);
			const int32 IdxWalker = Enemies.Num() - 1;
			const float WalkerX0 = M0.X;
			SpawnEnemy(EEnemy::Brute, 3, 6.f);
			const int32 IdxBoss = Enemies.Num() - 1;
			const float BossX0 = Enemies[IdxBoss].X;
			SpawnEnemy(EEnemy::Murkling, 4, 5.f);
			const int32 IdxOther = Enemies.Num() - 1;
			const float OtherX0 = Enemies[IdxOther].X;
			TickDefenders(0.1f);
			const float WalkerX1 = Enemies[IdxWalker].X, BossX1 = Enemies[IdxBoss].X, OtherX1 = Enemies[IdxOther].X;
			const float Wait = Grid[3][1].PushTimer;
			TickDefenders(0.1f);
			const bool bPushed = FMath::IsNearlyEqual(WalkerX1, WalkerX0 + 1.2f, 0.01f);
			const bool bBossHeld = FMath::IsNearlyEqual(BossX1, BossX0) && FMath::IsNearlyEqual(OtherX1, OtherX0);
			const bool bWaits = FMath::IsNearlyEqual(Wait, 9.f, 0.01f) && FMath::IsNearlyEqual(Enemies[IdxWalker].X, WalkerX1);
			FStep S; S.Name = TEXT("support_gustbell_push");
			S.bPassed = bPushed && bBossHeld && bWaits;
			S.Detail = FString::Printf(TEXT("walker %.2f -> %.2f %s; boss %.2f -> %.2f and next-lane walker %.2f -> %.2f %s; next toll in %.1f s, no second shove %s"),
				WalkerX0, WalkerX1, bPushed ? TEXT("(ok)") : TEXT("(NO)"), BossX0, BossX1, OtherX0, OtherX1, bBossHeld ? TEXT("(ok)") : TEXT("(NO)"),
				Wait, bWaits ? TEXT("(ok)") : TEXT("(NO)"));
			TestSteps.Add(S);
		}
		{
			// the three support cards are the first-clear rewards of campaign levels 12, 13 and 14
			const TArray<FLevelDef>& L = PrismData::Levels();
			const TArray<EUnit>& C = PrismData::CardUnits();
			auto Gives = [&](int32 Lv, EUnit U) { return L.IsValidIndex(Lv) && C.IsValidIndex(L[Lv].Unlock) && C[L[Lv].Unlock] == U; };
			FStep S; S.Name = TEXT("support_unlocks");
			S.bPassed = Gives(11, EUnit::Mendmoss) && Gives(12, EUnit::Chordstone) && Gives(13, EUnit::Gustbell);
			S.Detail = FString::Printf(TEXT("level 12 gives card %d, level 13 gives %d, level 14 gives %d (want Mendmoss, Chordstone, Gustbell)"),
				L.IsValidIndex(11) ? L[11].Unlock : -1, L.IsValidIndex(12) ? L[12].Unlock : -1, L.IsValidIndex(13) ? L[13].Unlock : -1);
			TestSteps.Add(S);
		}
		// ---- refractors: they fire nothing; a friendly straight bolt crossing their tile centre is reshaped, each bend once per bolt
		auto LiveBolts = [this](int32 Row)
		{
			int32 N = 0;
			for (const FBolt& Bo : Bolts) if (!Bo.bDead && !Bo.bLobbed && (Row < 0 || Bo.Row == Row)) ++N;
			return N;
		};
		{
			// Splitbend: a bolt fans into the lanes above and below at half damage; a copy crossing a second
			// Splitbend never splits again (no runaway fan), and a bolt on the edge lane fans only inward
			WipeBoard();
			PlaceUnit(2, 3, EUnit::Splitbend);
			PlaceUnit(1, 5, EUnit::Splitbend);
			PlaceUnit(0, 2, EUnit::Splitbend);
			const float Base = PrismData::Unit(EUnit::Spitter).BoltDamage;
			FireBolt(2, 0, PrismData::Unit(EUnit::Spitter));
			FireBolt(0, 0, PrismData::Unit(EUnit::Spitter));
			for (int32 k = 0; k < 30; ++k) TickBolts(0.05f);   // 1.5 s of flight: every bolt is past column 6, none past the field
			float MidDmg = -1.f, UpDmg = -1.f, DownDmg = -1.f;
			for (const FBolt& Bo : Bolts)
			{
				if (Bo.bDead || Bo.SrcRow != 2) continue;
				if (Bo.Row == 2) MidDmg = Bo.Damage;
				else if (Bo.Row == 1) UpDmg = Bo.Damage;
				else if (Bo.Row == 3) DownDmg = Bo.Damage;
			}
			const int32 NMid = LiveBolts(2), NUp = LiveBolts(1), NDown = LiveBolts(3), NAll = LiveBolts(-1);
			const bool bFan = FMath::IsNearlyEqual(MidDmg, Base) && FMath::IsNearlyEqual(UpDmg, Base * 0.5f) && FMath::IsNearlyEqual(DownDmg, Base * 0.5f);
			const bool bNoRefan = NMid == 1 && NUp == 2 && NDown == 1;   // lane 1: the fan copy (not split again at column 5) + the edge bolt's copy
			const bool bEdge = LiveBolts(0) == 1 && NAll == 5;
			WipeBoard();
			FStep S; S.Name = TEXT("refractor_splitbend_fan");
			S.bPassed = bFan && bNoRefan && bEdge;
			S.Detail = FString::Printf(TEXT("bolt %.0f dmg -> lane 2 %.1f, lane 1 %.1f, lane 3 %.1f %s; live bolts lanes 2/1/3 = %d/%d/%d (want 1/2/1, the copy crossing a second Splitbend stays one) %s; edge-lane bolt fans inward only, %d bolts in all (want 5) %s"),
				Base, MidDmg, UpDmg, DownDmg, bFan ? TEXT("(ok)") : TEXT("(NO)"), NMid, NUp, NDown, bNoRefan ? TEXT("(ok)") : TEXT("(NO)"),
				NAll, bEdge ? TEXT("(ok)") : TEXT("(NO)"));
			TestSteps.Add(S);
		}
		{
			// Ardentbend x1.5 with a scorch splash, once per bolt even past two; Slowbend chills; the bolt lands both on a foe;
			// a calcified refractor lets bolts through untouched
			WipeBoard();
			PlaceUnit(4, 1, EUnit::Ardentbend);
			PlaceUnit(4, 2, EUnit::Ardentbend);
			PlaceUnit(4, 3, EUnit::Slowbend);
			PlaceUnit(1, 2, EUnit::Ardentbend);
			Grid[1][2].CalcifyLeft = 5.f;
			FEnemy& Foe = SpawnEnemy(EEnemy::Murkling, 4, 6.5f);
			const int32 FoeIdx = Enemies.Num() - 1;
			const float FoeHP0 = Foe.HP;
			const float Base = PrismData::Unit(EUnit::Spitter).BoltDamage;
			FireBolt(4, 0, PrismData::Unit(EUnit::Spitter));
			const int32 BoltIdx = Bolts.Num() - 1;
			FireBolt(1, 0, PrismData::Unit(EUnit::Spitter));
			const int32 StillIdx = Bolts.Num() - 1;
			for (int32 k = 0; k < 18; ++k) TickBolts(0.05f);   // 0.9 s: past column 3, short of the foe at 6.5
			const FBolt Mid = Bolts[BoltIdx], Still = Bolts[StillIdx];
			const bool bOnce = FMath::IsNearlyEqual(Mid.Damage, Base * 1.5f) && FMath::IsNearlyEqual(Mid.SplashR, 0.5f)
				&& FMath::IsNearlyEqual(Mid.SplashD, Base * 1.5f * 0.25f) && (Mid.Bent & 6) == 6 && !(Mid.Bent & 1);
			const bool bChill = FMath::IsNearlyEqual(Mid.Slow, PrismConst::SlowSeconds);
			const bool bStill = FMath::IsNearlyEqual(Still.Damage, Base) && Still.Bent == 0 && Still.SplashR == 0.f;
			for (int32 k = 0; k < 30 && !Bolts[BoltIdx].bDead; ++k) TickBolts(0.05f);
			const FEnemy& Hit = Enemies[FoeIdx];
			const float Lost = FoeHP0 - Hit.HP;
			const bool bLanded = FMath::IsNearlyEqual(Lost, Base * 1.5f, 0.5f) && Hit.SlowLeft > 0.f;
			WipeBoard();
			FStep S; S.Name = TEXT("refractor_ardent_slow");
			S.bPassed = bOnce && bChill && bStill && bLanded;
			S.Detail = FString::Printf(TEXT("past two Ardentbends: %.1f dmg (want %.1f), splash %.2f tiles / %.1f %s; past a Slowbend: chill %.1f s %s; past a calcified Ardentbend: %.1f dmg, bent %d %s; the foe lost %.1f HP and is chilled %.1f s %s"),
				Mid.Damage, Base * 1.5f, Mid.SplashR, Mid.SplashD, bOnce ? TEXT("(ok)") : TEXT("(NO)"), Mid.Slow, bChill ? TEXT("(ok)") : TEXT("(NO)"),
				Still.Damage, (int32)Still.Bent, bStill ? TEXT("(ok)") : TEXT("(NO)"), Lost, Hit.SlowLeft, bLanded ? TEXT("(ok)") : TEXT("(NO)"));
			TestSteps.Add(S);
		}
		{
			// the three refractor fusions: each support's first recipe, tier 1 and always open, in either drop order, in the
			// Codex and the discovery flow; each keeps its support's job and adds its refractor's bend
			const uint32 WasMask = PrismData::P4Mask();
			PrismData::SetP4Mask(0);
			struct FCase { EUnit A, B, Want; };
			const FCase Cases[] = { { EUnit::Splitbend, EUnit::Mendmoss, EUnit::Mossfan }, { EUnit::Ardentbend, EUnit::Chordstone, EUnit::Kindlechord },
				{ EUnit::Slowbend, EUnit::Gustbell, EUnit::Rimetoll } };
			int32 Good = 0;
			FString Bad;
			const TArray<bool> WasDiscovered = Discovered;
			const int32 WasNew = NewlyDiscovered;
			for (const FCase& C : Cases)
			{
				int32 R1 = -1, R2 = -1;
				const EDrop D1 = PrismData::ResolveCardDrop(C.A, 1, C.B, false, R1);
				const EDrop D2 = PrismData::ResolveCardDrop(C.B, 1, C.A, false, R2);
				const bool bFuse = D1 == EDrop::Fuse && D2 == EDrop::Fuse && R1 == R2 && PrismData::Recipes().IsValidIndex(R1)
					&& PrismData::Recipes()[R1].Result == C.Want && PrismData::Recipes()[R1].Gate == 0;
				const bool bCodex = bFuse && PrismData::CodexResult(R1) == C.Want && PrismData::Tier(C.Want) == 1;
				bool bReveal = false;
				if (bCodex && Discovered.IsValidIndex(R1))
				{
					Discovered[R1] = false;
					bReveal = Discover(R1) && IsDiscovered(R1) && !Discover(R1);
				}
				if (bFuse && bCodex && bReveal) ++Good; else Bad += TEXT(" ") + PrismData::Unit(C.Want).Name;
			}
			Discovered = WasDiscovered; NewlyDiscovered = WasNew;
			PrismData::SetP4Mask(WasMask);
			const FUnitDef& Mf = PrismData::Unit(EUnit::Mossfan);
			const FUnitDef& Kc = PrismData::Unit(EUnit::Kindlechord);
			const FUnitDef& Rt = PrismData::Unit(EUnit::Rimetoll);
			const bool bKeeps = Mf.HealDps == PrismData::Unit(EUnit::Mendmoss).HealDps && Mf.bBendSplit
				&& Kc.CadenceAura == PrismData::Unit(EUnit::Chordstone).CadenceAura && Kc.BendDamageMult == PrismData::Unit(EUnit::Ardentbend).BendDamageMult
				&& Rt.PushTiles == PrismData::Unit(EUnit::Gustbell).PushTiles && Rt.BendSlowSec == PrismData::Unit(EUnit::Slowbend).BendSlowSec;
			// live: a Kindlechord quickens its neighbour like a Chordstone, and a Mossfan fans a bolt like a Splitbend
			WipeBoard();
			PlaceUnit(3, 4, EUnit::Kindlechord);
			PlaceUnit(3, 3, EUnit::Spitter);
			const float Quick = IntervalMult(Grid[3][3], 3, 3);
			PlaceUnit(2, 2, EUnit::Mossfan);
			FireBolt(2, 0, PrismData::Unit(EUnit::Spitter));
			for (int32 k = 0; k < 12; ++k) TickBolts(0.05f);
			const int32 Fanned = LiveBolts(-1);
			const bool bLive = FMath::IsNearlyEqual(Quick, 0.85f) && Fanned == 3;
			WipeBoard();
			FStep S; S.Name = TEXT("refractor_fusions");
			S.bPassed = Good == 3 && bKeeps && bLive && PrismData::P4Mask() == WasMask;
			S.Detail = FString::Printf(TEXT("recipes fuse both ways, gate 0, tier 1, in the Codex and revealed once %d/3 (problems:%s); fusions keep the support's job and the bend %s; Kindlechord neighbour x%.2f (want 0.85), Mossfan fan %d bolts (want 3) %s"),
				Good, Bad.IsEmpty() ? TEXT(" none") : *Bad, bKeeps ? TEXT("(ok)") : TEXT("(NO)"), Quick, Fanned, bLive ? TEXT("(ok)") : TEXT("(NO)"));
			TestSteps.Add(S);
		}
		{
			// the three refractor cards are the first-clear rewards of the new worlds: Cinder Steps, Slagfall Terrace, Broken Pier
			const TArray<FLevelDef>& L = PrismData::Levels();
			const TArray<EUnit>& C = PrismData::CardUnits();
			auto Gives = [&](int32 Lv, EUnit U) { return L.IsValidIndex(Lv) && C.IsValidIndex(L[Lv].Unlock) && C[L[Lv].Unlock] == U; };
			const bool bStarter = !PrismData::StarterCards().Contains(16) && !PrismData::StarterCards().Contains(17) && !PrismData::StarterCards().Contains(18);
			FStep S; S.Name = TEXT("refractor_unlocks");
			S.bPassed = Gives(18, EUnit::Splitbend) && Gives(21, EUnit::Ardentbend) && Gives(24, EUnit::Slowbend) && bStarter
				&& PrismData::NumCardKeys >= C.Num() && FString(PrismData::CardKeyLabel(18)) == TEXT(",");
			S.Detail = FString::Printf(TEXT("level 19 gives card %d, level 22 gives %d, level 25 gives %d (want 16 Splitbend, 17 Ardentbend, 18 Slowbend); not starters %s; card 19 key \"%s\""),
				L.IsValidIndex(18) ? L[18].Unlock : -1, L.IsValidIndex(21) ? L[21].Unlock : -1, L.IsValidIndex(24) ? L[24].Unlock : -1,
				bStarter ? TEXT("(ok)") : TEXT("(NO)"), PrismData::CardKeyLabel(18));
			TestSteps.Add(S);
		}
		// ---- content batch foes: live checks on a wiped board, then the pure rules
		auto FoeCount = [this](EEnemy T, int32 Row, float MinX, float MaxX)
		{
			int32 N = 0;
			for (const FEnemy& O : Enemies) if (!O.bDead && O.Type == T && O.Row == Row && O.X >= MinX && O.X <= MaxX) ++N;
			return N;
		};
		{
			// Slingwretch: holds at its stop line and lobs 90 at the rearmost defender of its lane; walks on once the lane is empty
			WipeBoard();
			PlaceUnit(1, 0, EUnit::Basalt);
			PlaceUnit(1, 3, EUnit::Basalt);
			const float RearMax = MaxHP(Grid[1][0]), FrontMax = MaxHP(Grid[1][3]);
			SpawnEnemy(EEnemy::Slingwretch, 1, 7.4f);
			const int32 Idx = Enemies.Num() - 1;
			const float X0 = Enemies[Idx].X;
			for (int32 k = 0; k < 25; ++k) TickEnemies(0.1f);   // first clot at half an interval (2 s)
			const float Held = Enemies[Idx].X;
			const float Rear = Grid[1][0].HP, Front = Grid[1][3].HP;
			for (int32 k = 0; k < 40; ++k) TickEnemies(0.1f);   // one more interval: a second clot
			const float Rear2 = Grid[1][0].HP;
			RemoveUnit(1, 0); RemoveUnit(1, 3);
			for (int32 k = 0; k < 10; ++k) TickEnemies(0.1f);
			const float SlingX = Enemies[Idx].X;
			const bool bLob = FMath::IsNearlyEqual(Rear, RearMax - 90.f, 0.5f) && FMath::IsNearlyEqual(Rear2, RearMax - 180.f, 0.5f) && FMath::IsNearlyEqual(Front, FrontMax);
			const bool bHold = FMath::IsNearlyEqual(Held, X0) && SlingX < Held - 0.01f;
			FStep S; S.Name = TEXT("slingwretch_lob");
			S.bPassed = bLob && bHold;
			S.Detail = FString::Printf(TEXT("rearmost defender %.0f -> %.0f -> %.0f of %.0f, front one %.0f of %.0f %s; held at %.2f -> %.2f, walked on to %.2f once the lane emptied %s"),
				RearMax, Rear, Rear2, RearMax, Front, FrontMax, bLob ? TEXT("(ok)") : TEXT("(NO)"), X0, Held, SlingX, bHold ? TEXT("(ok)") : TEXT("(NO)"));
			TestSteps.Add(S);
		}
		{
			// Kitewing: drops its Murkling at column 2 once it reaches column 6; a Tethervine that grounds it first means no drop
			WipeBoard();
			SpawnEnemy(EEnemy::Kitewing, 2, 6.05f);
			const int32 Idx = Enemies.Num() - 1;
			for (int32 k = 0; k < 5; ++k) TickEnemies(0.1f);
			const bool bDropped = Enemies[Idx].bDropped;
			const int32 Landed = FoeCount(EEnemy::Murkling, 2, 1.5f, 2.5f);
			WipeBoard();
			PlaceUnit(4, 7, EUnit::Tethervine);
			SpawnEnemy(EEnemy::Kitewing, 4, 7.5f);
			const int32 Idx2 = Enemies.Num() - 1;
			for (int32 k = 0; k < 30; ++k) TickEnemies(0.1f);
			const bool bGrounded = Enemies[Idx2].bGrounded && Enemies[Idx2].bDropped;
			int32 Netted = 0;
			for (const FEnemy& O : Enemies) if (!O.bDead && O.Type == EEnemy::Murkling) ++Netted;
			const bool bPure = KitewingShouldDrop(5.9f, 6.f, false, true) && !KitewingShouldDrop(6.2f, 6.f, false, true)
				&& !KitewingShouldDrop(5.9f, 6.f, true, true) && !KitewingShouldDrop(5.9f, 6.f, false, false);
			FStep S; S.Name = TEXT("kitewing_drop");
			S.bPassed = bDropped && Landed == 1 && bGrounded && Netted == 0 && bPure;
			S.Detail = FString::Printf(TEXT("aloft past column 6: dropped %s, Murklings at column 2: %d (want 1); netted by a Tethervine first: grounded %s, Murklings %d (want 0); rule %s"),
				bDropped ? TEXT("yes") : TEXT("NO"), Landed, bGrounded ? TEXT("yes") : TEXT("NO"), Netted, bPure ? TEXT("ok") : TEXT("NO"));
			TestSteps.Add(S);
		}
		{
			// Rootgnaw: left chewing for 3 s it seals the tile for 20 s (a bare card is refused there); killed sooner, no seal
			WipeBoard();
			PlaceUnit(2, 4, EUnit::Basalt);
			PlaceUnit(0, 4, EUnit::Basalt);
			SpawnEnemy(EEnemy::Rootgnaw, 2, 4.6f);
			SpawnEnemy(EEnemy::Rootgnaw, 0, 4.6f);
			const int32 IdxKill = Enemies.Num() - 1;
			for (int32 k = 0; k < 10; ++k) TickEnemies(0.1f);
			const bool bChewing = Enemies[IdxKill].ChewLeft > 0.f && Enemies[IdxKill].ChewCol == 4;
			KillEnemy(Enemies[IdxKill]);
			for (int32 k = 0; k < 22; ++k) TickEnemies(0.1f);
			const bool bSealed = HasRule(EBoardRule::Seal, 2, 4) && !HasRule(EBoardRule::Seal, 2, 3);
			const bool bKilledNoSeal = !HasRule(EBoardRule::Seal, 0, 4);
			int32 SealOwner = 0;
			for (const FRuleTile& T : BoardRules) if (T.Rule == EBoardRule::Seal && T.Row == 2 && T.Col == 4) SealOwner = T.Owner;
			RemoveUnit(2, 4);
			int32 Raft = 0; FString Why;
			const bool bRefused = !CanStandOn(2, 4, EUnit::Spitter, true, -1, Raft, Why) && Why.Contains(TEXT("Rootgnaw"));
			TickRules(20.1f);
			const bool bLifted = !HasRule(EBoardRule::Seal, 2, 4);
			FStep S; S.Name = TEXT("rootgnaw_seal");
			S.bPassed = bChewing && bSealed && bKilledNoSeal && SealOwner == RootgnawSealOwner && bRefused && bLifted;
			S.Detail = FString::Printf(TEXT("chewing %s; after 3.2 s the chewed tile is sealed %s (owner %d); a Rootgnaw killed at 1 s left no seal %s; bare card refused (\"%s\") %s; the seal lifts after 20 s %s"),
				bChewing ? TEXT("ok") : TEXT("NO"), bSealed ? TEXT("ok") : TEXT("NO"), SealOwner, bKilledNoSeal ? TEXT("ok") : TEXT("NO"),
				*Why, bRefused ? TEXT("ok") : TEXT("NO"), bLifted ? TEXT("ok") : TEXT("NO"));
			TestSteps.Add(S);
		}
		{
			// a Gustbell toll that shoves a chewing Rootgnaw off its defender breaks the chew: the tile is not sealed
			WipeBoard();
			PlaceUnit(2, 1, EUnit::Gustbell);
			PlaceUnit(2, 4, EUnit::Basalt);
			SpawnEnemy(EEnemy::Rootgnaw, 2, 4.6f);
			const int32 Idx = Enemies.Num() - 1;
			for (int32 k = 0; k < 10; ++k) TickEnemies(0.1f);
			const bool bChewing = Enemies[Idx].ChewLeft > 0.f && Enemies[Idx].ChewCol == 4;
			TickDefenders(0.1f);
			const bool bBroken = Enemies[Idx].ChewLeft <= 0.f && Enemies[Idx].ChewRow < 0 && !Enemies[Idx].bChewed;
			for (int32 k = 0; k < 25; ++k) TickEnemies(0.1f);
			const bool bNoSeal = !HasRule(EBoardRule::Seal, 2, 4);
			FStep S; S.Name = TEXT("rootgnaw_push_breaks_chew");
			S.bPassed = bChewing && bBroken && bNoSeal;
			S.Detail = FString::Printf(TEXT("chewing before the toll %s; chew cancelled by the shove %s; tile still open 2.5 s later (past the old 3 s chew) %s"),
				bChewing ? TEXT("ok") : TEXT("NO"), bBroken ? TEXT("ok") : TEXT("NO"), bNoSeal ? TEXT("ok") : TEXT("NO"));
			TestSteps.Add(S);
		}
		{
			// Brinecrawler: sinks the first raft it meets (40% of max HP); a Tethervine beside the raft holds it up; dry lanes are untouched
			WipeBoard();
			CurBoard = EBoard::Water;
			PlaceUnit(PrismConst::WaterRowA, 5, EUnit::Basalt);
			PlaceUnit(PrismConst::WaterRowB, 5, EUnit::Basalt);
			PlaceUnit(PrismConst::WaterRowB, 4, EUnit::Tethervine);
			PlaceUnit(0, 5, EUnit::Basalt);
			const float Cap = MaxHP(Grid[PrismConst::WaterRowA][5]);
			SpawnEnemy(EEnemy::Brinecrawler, PrismConst::WaterRowA, 5.6f);
			SpawnEnemy(EEnemy::Brinecrawler, PrismConst::WaterRowB, 5.6f);
			SpawnEnemy(EEnemy::Brinecrawler, 0, 5.6f);
			TickEnemies(0.05f);
			const float Sunk = Grid[PrismConst::WaterRowA][5].HP, Held = Grid[PrismConst::WaterRowB][5].HP, Dry = Grid[0][5].HP;
			const bool bOnce = Grid[PrismConst::WaterRowA][5].bRaftSunk && !Grid[PrismConst::WaterRowB][5].bRaftSunk && !Grid[0][5].bRaftSunk;
			const bool bLive = FMath::IsNearlyEqual(Sunk, Cap * 0.6f, 0.5f) && FMath::IsNearlyEqual(Held, Cap) && FMath::IsNearlyEqual(Dry, Cap);
			const bool bPure = FMath::IsNearlyEqual(BrinecrawlerSinkDamage(1000.f, 0.4f, false), 400.f) && BrinecrawlerSinkDamage(1000.f, 0.4f, true) == 0.f;
			FStep S; S.Name = TEXT("brinecrawler_raft");
			S.bPassed = bOnce && bLive && bPure;
			S.Detail = FString::Printf(TEXT("rafted defender %.0f -> %.0f (want %.0f); beside a Tethervine %.0f; dry lane %.0f %s; sunk flags %s; rule %s"),
				Cap, Sunk, Cap * 0.6f, Held, Dry, bLive ? TEXT("(ok)") : TEXT("(NO)"), bOnce ? TEXT("ok") : TEXT("NO"), bPure ? TEXT("ok") : TEXT("NO"));
			TestSteps.Add(S);
		}
		{
			// water-only foes: the lane list, the no-draw remap, and live Endless waves on a dry and a water board
			WipeBoard();
			TArray<int32> DryL, WetL, FloodL;
			WaterLanes(DryL);
			CurBoard = EBoard::Water; WaterLanes(WetL);
			CurBoard = EBoard::Day; AddTestRule(EBoardRule::Flood, 4, -1, 20.f, 0.f, -1); WaterLanes(FloodL);
			const TArray<int32> Two = { 2, 3 };
			const bool bLanes = DryL.Num() == 0 && WetL == Two && FloodL.Num() == 1 && FloodL[0] == 4;
			const bool bMap = WaterLaneFor(0, Two) == 2 && WaterLaneFor(3, Two) == 3 && WaterLaneFor(5, Two) == 3 && WaterLaneFor(1, TArray<int32>()) == -1;
			int32 DryBrine = 0, WetBrine = 0, WetOff = 0;
			for (int32 Pass = 0; Pass < 2; ++Pass)
			{
				WipeBoard();
				Mode = EMode::Endless;
				CurBoard = Pass == 0 ? EBoard::Day : EBoard::Water;
				for (int32 W = 41; W <= 44; ++W)
				{
					Pending.Reset();
					SpawnWave(W);
					for (const FPendingSpawn& P : Pending)
					{
						if (P.Type != EEnemy::Brinecrawler) continue;
						if (Pass == 0) ++DryBrine;
						else { ++WetBrine; if (!IsWater(P.Row)) ++WetOff; }
					}
				}
			}
			Pending.Reset();
			WipeBoard();   // back to a Standard Day board for the steps after this one
			FStep S; S.Name = TEXT("water_only_filter");
			S.bPassed = bLanes && bMap && DryBrine == 0 && WetBrine > 0 && WetOff == 0;
			S.Detail = FString::Printf(TEXT("water lanes dry %d / Tidewater %d / flooded %d %s; remap %s; Endless waves 41-44: %d Brinecrawlers on a dry board (want 0), %d on Tidewater with %d off the water (want >0, 0)"),
				DryL.Num(), WetL.Num(), FloodL.Num(), bLanes ? TEXT("ok") : TEXT("NO"), bMap ? TEXT("ok") : TEXT("NO"), DryBrine, WetBrine, WetOff);
			TestSteps.Add(S);
		}
		{
			// a queued Brinecrawler re-checks its lane when it spawns: a Flood that dried up meanwhile sends a Murkling
			// instead on a dry board, and on Tidewater a dry-lane entry is moved onto a water lane
			WipeBoard();
			AddTestRule(EBoardRule::Flood, 4, -1, 20.f, 0.f, -1);
			FPendingSpawn Q; Q.Type = EEnemy::Brinecrawler; Q.Row = 4; Q.Delay = 0.5f;
			Pending.Add(Q);
			BoardRules.RemoveAll([](const FRuleTile& T) { return T.Rule == EBoardRule::Flood; });   // the flood runs out first
			TickWaves(1.f);
			const bool bDrySwap = Pending.Num() == 0 && Enemies.Num() == 1 && Enemies[0].Type == EEnemy::Murkling && Enemies[0].Row == 4;
			const int32 DryType = Enemies.Num() > 0 ? (int32)Enemies[0].Type : -1;
			WipeBoard();
			CurBoard = EBoard::Water;
			Pending.Add(Q);
			TickWaves(1.f);
			const bool bWetMove = Enemies.Num() == 1 && Enemies[0].Type == EEnemy::Brinecrawler && IsWater(Enemies[0].Row);
			const int32 WetRow = Enemies.Num() > 0 ? Enemies[0].Row : -1;
			WipeBoard();
			FStep S; S.Name = TEXT("water_only_spawn_recheck");
			S.bPassed = bDrySwap && bWetMove;
			S.Detail = FString::Printf(TEXT("flood gone before the spawn: foe type %d in row 4 (want Murkling %d) %s; Tidewater dry-lane entry spawned in row %d %s"),
				DryType, (int32)EEnemy::Murkling, bDrySwap ? TEXT("ok") : TEXT("NO"), WetRow, bWetMove ? TEXT("ok") : TEXT("NO"));
			TestSteps.Add(S);
		}
		{
			// the four content-batch foes: named, described, drawn, placed, never in the Standard roll, flags as designed
			const EEnemy New[] = { EEnemy::Slingwretch, EEnemy::Kitewing, EEnemy::Rootgnaw, EEnemy::Brinecrawler };
			int32 Ok = 0;
			FString Missing;
			for (EEnemy Foe : New)
			{
				const FEnemyDef& ED = PrismData::Enemy(Foe);
				bool bPlaced = false, bVigil = false, bEndless = false, bStd = false;
				for (const FLevelDef& Lv : PrismData::Levels()) if (Lv.NewFoes.Contains(Foe)) bPlaced = true;
				for (const FFoeGate& Gt : GVigilNewFoes) if (Gt.Foe == Foe) bVigil = true;
				for (EEnemy Ex : GEndlessNewFoes) if (Ex == Foe) bEndless = true;
				for (EEnemy Sp : GStdPool) if (Sp == Foe) bStd = true;
				const bool bGood = !ED.Name.IsEmpty() && !ED.Blurb.IsEmpty() && EnemyHasArtCase(Foe) && bPlaced && bVigil && bEndless && !bStd
					&& ED.bWaterOnly == (Foe == EEnemy::Brinecrawler) && (int32)Foe < 64;
				if (bGood) ++Ok; else Missing += TEXT(" ") + ED.Name;
			}
			const FEnemyDef& KW = PrismData::Enemy(EEnemy::Kitewing);
			const FEnemyDef& SW = PrismData::Enemy(EEnemy::Slingwretch);
			const bool bFlags = KW.bFlies && KW.CarryDrop == EEnemy::Murkling && SW.HP == 220.f && SW.LobDamage == 90.f && SW.LobInterval == 4.f
				&& PrismData::Enemy(EEnemy::Rootgnaw).SealSec == 20.f && PrismData::Enemy(EEnemy::Brinecrawler).RaftSinkFrac == 0.4f
				&& (int32)EEnemy::Count == 46;   // 35 foes + the five world-boss bodies (Emberwaste and Driftspan added two of each) + the three movement foes + the three weave-breakers
			const bool bTarget = SlingwretchTarget(TArray<int32>{ 5, 2, 7 }) == 2 && SlingwretchTarget(TArray<int32>()) == -1;
			FStep S; S.Name = TEXT("backrow_foes_registered");
			S.bPassed = Ok == 4 && bFlags && bTarget;
			S.Detail = FString::Printf(TEXT("%d/4 named, described, drawn, placed (campaign, Vigil, Endless), not in the Standard roll; tuning and flags %s; rearmost-target rule %s; problems:%s"),
				Ok, bFlags ? TEXT("ok") : TEXT("NO"), bTarget ? TEXT("ok") : TEXT("NO"), Missing.IsEmpty() ? TEXT(" none") : *Missing);
			TestSteps.Add(S);
		}
		{
			// content breadth: the three movement foes are named, described, drawn and placed only on Emberwaste and
			// Driftspan levels - never in the Standard roll - and keep their movement flags
			const EEnemy Mv[] = { EEnemy::Braidwalker, EEnemy::KeepsideDelver, EEnemy::Ferrier };
			int32 Ok = 0;
			FString Missing;
			for (EEnemy Foe : Mv)
			{
				const FEnemyDef& ED = PrismData::Enemy(Foe);
				int32 NewWorld = 0, OldWorld = 0;
				bool bElsewhere = false;
				for (const FLevelDef& Lv : PrismData::Levels())
					if (Lv.NewFoes.Contains(Foe)) { if (Lv.Board == EBoard::Ember || Lv.Board == EBoard::Drift) ++NewWorld; else ++OldWorld; }
				for (EEnemy Sp : GStdPool) if (Sp == Foe) bElsewhere = true;   // Batch E: Vigil and Endless now roll them
				const bool bGood = !ED.Name.IsEmpty() && !ED.Blurb.IsEmpty() && EnemyHasArtCase(Foe) && NewWorld >= 2 && OldWorld == 0
					&& !bElsewhere && !ED.bBoss && (int32)Foe < 64;
				if (bGood) ++Ok; else Missing += TEXT(" ") + ED.Name;
			}
			const bool bFlags = PrismData::Enemy(EEnemy::Braidwalker).BraidInterval > 0.f
				&& PrismData::Enemy(EEnemy::KeepsideDelver).bWalksOutward && PrismData::Enemy(EEnemy::KeepsideDelver).bBurrows
				&& PrismData::Enemy(EEnemy::Ferrier).FerryMaxHP > PrismData::Unit(EUnit::Spitter).HP
				&& PrismData::Enemy(EEnemy::Ferrier).FerryMaxHP <= PrismData::Unit(EUnit::Basalt).HP;
			FStep S; S.Name = TEXT("movement_foes_registered");
			S.bPassed = Ok == 3 && bFlags;
			S.Detail = FString::Printf(TEXT("%d/3 named, described, drawn, placed on two or more Emberwaste/Driftspan levels only, kept out of Standard, Vigil and Endless; movement flags %s; problems:%s"),
				Ok, bFlags ? TEXT("ok") : TEXT("NO"), Missing.IsEmpty() ? TEXT(" none") : *Missing);
			TestSteps.Add(S);
		}
		{
			// a Braidwalker weaves to the next lane on its beat (lane 3 -> 4 after 3 s); a chilled one holds its lane
			WipeBoard();
			SpawnEnemy(EEnemy::Braidwalker, 2, 8.f);
			const int32 BwIdx = Enemies.Num() - 1;
			SpawnEnemy(EEnemy::Braidwalker, 0, 8.f);
			const int32 ChIdx = Enemies.Num() - 1;
			Enemies[ChIdx].SlowLeft = 100.f;
			for (int32 t = 0; t < 40; ++t) TickEnemies(0.1f);
			const FEnemy& Bw = Enemies[BwIdx];
			const FEnemy& Ch = Enemies[ChIdx];
			const bool bWeave = !Bw.bDead && Bw.Weaves == 1 && Bw.Row == 3 && Bw.BraidHome == 2 && Bw.ShiftT < 0.f && Bw.X < 8.f;
			const bool bHeld = !Ch.bDead && Ch.Weaves == 0 && Ch.Row == 0;
			const int32 BwRow = Bw.Row, BwW = Bw.Weaves, ChRow = Ch.Row, ChW = Ch.Weaves;
			WipeBoard();
			FStep S; S.Name = TEXT("foe_braidwalker_weave");
			S.bPassed = bWeave && bHeld;
			S.Detail = FString::Printf(TEXT("after 4 s the free Braidwalker is in lane %d with %d weave(s) (want lane 4, 1) %s; the chilled one is in lane %d with %d weave(s) (want lane 1, 0) %s"),
				BwRow + 1, BwW, bWeave ? TEXT("(ok)") : TEXT("(NO)"), ChRow + 1, ChW, bHeld ? TEXT("(ok)") : TEXT("(NO)"));
			TestSteps.Add(S);
		}
		{
			// a Keepside Delver surfaces near the keep and walks outward, biting the defender on its spawn side, and
			// turns back at the far edge; jolted up early (a Tremor Stake or a quake) it comes up dazed and walks in
			WipeBoard();
			PlaceUnit(2, 2, EUnit::Spitter);
			const float SpFull = Grid[2][2].HP;
			SpawnEnemy(EEnemy::KeepsideDelver, 2, 1.7f);
			const int32 DvIdx = Enemies.Num() - 1;
			bool bSurfacedOut = false;
			float SurfX = -1.f;
			for (int32 t = 0; t < 10 && !bSurfacedOut; ++t)
			{
				TickEnemies(0.1f);
				if (!Enemies[DvIdx].bUnder) { bSurfacedOut = Enemies[DvIdx].bOutward; SurfX = Enemies[DvIdx].X; }
			}
			for (int32 t = 0; t < 10; ++t) TickEnemies(0.1f);
			const bool bWalksOut = bSurfacedOut && Enemies[DvIdx].X > SurfX + 0.1f;
			Enemies[DvIdx].X = 2.1f;   // skip the stroll: put it just short of the Spitter on its keep side
			for (int32 t = 0; t < 15; ++t) TickEnemies(0.1f);
			const bool bBitesOut = Enemies[DvIdx].bBiting && Enemies[DvIdx].bOutward && Grid[2][2].Type == EUnit::Spitter
				&& Grid[2][2].HP < SpFull - 1.f && Enemies[DvIdx].X < 2.2f;
			Enemies[DvIdx].X = FieldCols - 0.55f;
			Enemies[DvIdx].Row = 4;
			TickEnemies(0.5f);
			const bool bTurns = !Enemies[DvIdx].bOutward && !Enemies[DvIdx].bDead;
			SpawnEnemy(EEnemy::KeepsideDelver, 0, 5.f);
			const int32 DzIdx = Enemies.Num() - 1;
			SurfaceBurrower(Enemies[DzIdx]);
			const float DzX0 = Enemies[DzIdx].X;
			for (int32 t = 0; t < 20; ++t) TickEnemies(0.1f);
			const bool bDazed = Enemies[DzIdx].bDazed && !Enemies[DzIdx].bOutward && !Enemies[DzIdx].bUnder && Enemies[DzIdx].X < DzX0 - 0.05f;
			WipeBoard();
			FStep S; S.Name = TEXT("foe_delver_outward");
			S.bPassed = bWalksOut && bBitesOut && bTurns && bDazed;
			S.Detail = FString::Printf(TEXT("surfaced at tile %.2f facing outward and walked away from the keep %s; bit the Spitter from its keep side %s; turned back at the far edge %s; a jolted-up Delver came up dazed and walked in %s"),
				SurfX, bWalksOut ? TEXT("(ok)") : TEXT("(NO)"), bBitesOut ? TEXT("(ok)") : TEXT("(NO)"), bTurns ? TEXT("(ok)") : TEXT("(NO)"), bDazed ? TEXT("(ok)") : TEXT("(NO)"));
			TestSteps.Add(S);
		}
		{
			// a Ferrier sets the first defender it reaches one tile back, once; a wall, or a filled tile behind, stays put
			WipeBoard();
			PlaceUnit(2, 4, EUnit::Spitter);
			PlaceUnit(0, 4, EUnit::Basalt);
			PlaceUnit(4, 4, EUnit::Spitter);
			PlaceUnit(4, 3, EUnit::Glowbud);
			SpawnEnemy(EEnemy::Ferrier, 2, 4.9f);
			const int32 FrIdx = Enemies.Num() - 1;
			SpawnEnemy(EEnemy::Ferrier, 0, 4.9f);
			const int32 WlIdx = Enemies.Num() - 1;
			SpawnEnemy(EEnemy::Ferrier, 4, 4.9f);
			const int32 FlIdx = Enemies.Num() - 1;
			TickEnemies(0.1f);
			const bool bCarried = Grid[2][3].Type == EUnit::Spitter && Grid[2][4].Type == EUnit::None && Enemies[FrIdx].bFerried && !Enemies[FrIdx].bBiting;
			const bool bWall = Grid[0][4].Type == EUnit::Basalt && Grid[0][3].Type == EUnit::None && Enemies[WlIdx].bFerried && Enemies[WlIdx].bBiting;
			const bool bFilled = Grid[4][4].Type == EUnit::Spitter && Grid[4][3].Type == EUnit::Glowbud && Enemies[FlIdx].bFerried && Enemies[FlIdx].bBiting;
			// it carries only once: walked up to the moved Spitter, it bites it where it now stands
			Enemies[FrIdx].X = 3.9f;
			TickEnemies(0.1f);
			const bool bOnce = Grid[2][3].Type == EUnit::Spitter && Grid[2][2].Type == EUnit::None && Enemies[FrIdx].bBiting;
			WipeBoard();
			FStep S; S.Name = TEXT("foe_ferrier_carry");
			S.bPassed = bCarried && bWall && bFilled && bOnce;
			S.Detail = FString::Printf(TEXT("Spitter set back from column 5 to 4 %s; Basalt Block too heavy to lift %s; filled tile behind leaves it put %s; no second carry %s"),
				bCarried ? TEXT("(ok)") : TEXT("(NO)"), bWall ? TEXT("(ok)") : TEXT("(NO)"), bFilled ? TEXT("(ok)") : TEXT("(NO)"), bOnce ? TEXT("(ok)") : TEXT("(NO)"));
			TestSteps.Add(S);
		}
		{
			// content breadth: the three weave-breakers are named, described, drawn and placed only on Emberwaste and
			// Driftspan levels - never in the Standard roll - and keep their weave flags; an
			// Unweaver's pick is the cheapest ingredient of a fusion and nothing for a base card
			const EEnemy Wv[] = { EEnemy::Unweaver, EEnemy::Facetleech, EEnemy::Shuntcaller };
			int32 Ok = 0;
			FString Missing;
			for (EEnemy Foe : Wv)
			{
				const FEnemyDef& ED = PrismData::Enemy(Foe);
				int32 NewWorld = 0, OldWorld = 0;
				bool bElsewhere = false;
				for (const FLevelDef& Lv : PrismData::Levels())
					if (Lv.NewFoes.Contains(Foe)) { if (Lv.Board == EBoard::Ember || Lv.Board == EBoard::Drift) ++NewWorld; else ++OldWorld; }
				for (EEnemy Sp : GStdPool) if (Sp == Foe) bElsewhere = true;   // Batch E: Vigil and Endless now roll them
				const bool bGood = !ED.Name.IsEmpty() && !ED.Blurb.IsEmpty() && EnemyHasArtCase(Foe) && NewWorld >= 2 && OldWorld == 0
					&& !bElsewhere && !ED.bBoss && (int32)Foe < 64;
				if (bGood) ++Ok; else Missing += TEXT(" ") + ED.Name;
			}
			const FEnemyDef& UwD = PrismData::Enemy(EEnemy::Unweaver);
			const FEnemyDef& FlD = PrismData::Enemy(EEnemy::Facetleech);
			const FEnemyDef& ScD = PrismData::Enemy(EEnemy::Shuntcaller);
			const bool bFlags = UwD.UnweaveSec > 0.f && FlD.LeechSec > 0.f && FlD.LeechPerTier > 0.f && FlD.LeechBitePerTier > 0.f && ScD.ShuntSec > 0.f
				&& UwD.LeechSec == 0.f && UwD.ShuntSec == 0.f && FlD.UnweaveSec == 0.f && FlD.ShuntSec == 0.f && ScD.UnweaveSec == 0.f && ScD.LeechSec == 0.f;
			const bool bPick = PrismData::UnweaveInput(EUnit::Sunlance) == EUnit::Glowbud && PrismData::UnweaveInput(EUnit::TwinSpitter) == EUnit::Spitter
				&& PrismData::UnweaveInput(EUnit::ForkSpitter) == EUnit::Spitter && PrismData::UnweaveInput(EUnit::Spitter) == EUnit::None
				&& PrismData::UnweaveInput(EUnit::None) == EUnit::None;
			FStep S; S.Name = TEXT("weave_foes_registered");
			S.bPassed = Ok == 3 && bFlags && bPick;
			S.Detail = FString::Printf(TEXT("%d/3 named, described, drawn, placed on two or more Emberwaste/Driftspan levels only, kept out of Standard, Vigil and Endless; weave flags %s; cheapest-ingredient pick %s; problems:%s"),
				Ok, bFlags ? TEXT("ok") : TEXT("NO"), bPick ? TEXT("ok") : TEXT("NO"), Missing.IsEmpty() ? TEXT(" none") : *Missing);
			TestSteps.Add(S);
		}
		{
			// an Unweaver picks a ranked Sunlance down to its Glowbud after UnweaveSec, keeping the rank and the share
			// of health, and lets go of an inspector held on the tile; at a base card it only bites
			WipeBoard();
			PlaceUnit(2, 4, EUnit::Sunlance);
			Grid[2][4].Level = 2;
			Grid[2][4].DamageDealt = 777.f;
			Grid[2][4].HP = FMath::TruncToFloat(MaxHP(Grid[2][4]) * 0.6f);
			PlaceUnit(0, 4, EUnit::Spitter);
			SpawnEnemy(EEnemy::Unweaver, 2, 4.9f);
			const int32 UwIdx = Enemies.Num() - 1;
			SpawnEnemy(EEnemy::Unweaver, 0, 4.9f);
			const int32 BcIdx = Enemies.Num() - 1;
			TickEnemies(0.1f);
			const bool bTele = Enemies[UwIdx].WeaveRow == 2 && Enemies[UwIdx].WeaveCol == 4 && Enemies[UwIdx].UnweaveLeft > 0.f
				&& Grid[2][4].Type == EUnit::Sunlance && Enemies[BcIdx].WeaveRow < 0;
			Enemies[UwIdx].BiteTimer = 100.f;   // hold its bite so the health share is exact
			InspectRow = 2; InspectCol = 4; InspectHold = 5.f;
			for (int32 t = 0; t < 26; ++t) TickEnemies(0.1f);
			const FDefender& Uw = Grid[2][4];
			const float Frac = Uw.Type != EUnit::None ? Uw.HP / FMath::Max(1.f, MaxHP(Uw)) : -1.f;
			const bool bSplit = Uw.Type == EUnit::Glowbud && Uw.Level == 2 && FMath::Abs(Frac - 0.6f) < 0.02f && Uw.DamageDealt == 777.f
				&& Uw.Piece != nullptr && Enemies[UwIdx].bWeaveSpent && Enemies[UwIdx].WeaveRow < 0;
			const bool bLetGo = InspectRow == -1 && InspectCol == -1;
			const bool bBase = Grid[0][4].Type == EUnit::Spitter && !Enemies[BcIdx].bWeaveSpent && Enemies[BcIdx].bBiting;
			const FString Now = Uw.Type != EUnit::None ? PrismData::Unit(Uw.Type).Name : FString(TEXT("nothing"));
			WipeBoard();
			FStep S; S.Name = TEXT("foe_unweaver_split");
			S.bPassed = bTele && bSplit && bLetGo && bBase;
			S.Detail = FString::Printf(TEXT("channel shown on the Sunlance %s; after 2.7 s it is a %s at %.0f%% health (want Glowbud, rank 2, 60%%, record kept) %s; inspector let go %s; a base Spitter only bitten %s"),
				bTele ? TEXT("(ok)") : TEXT("(NO)"), *Now, Frac * 100.f, bSplit ? TEXT("(ok)") : TEXT("(NO)"), bLetGo ? TEXT("(ok)") : TEXT("(NO)"), bBase ? TEXT("(ok)") : TEXT("(NO)"));
			TestSteps.Add(S);
		}
		{
			// a Facetleech takes on the tier of the defender it bites: on an apex it grows (1 + LeechPerTier x 2) and
			// bites deeper; on a base card it takes nothing
			WipeBoard();
			PlaceUnit(2, 4, EUnit::Skyweave);
			PlaceUnit(0, 4, EUnit::Spitter);
			SpawnEnemy(EEnemy::Facetleech, 2, 4.9f);
			const int32 ApIdx = Enemies.Num() - 1;
			SpawnEnemy(EEnemy::Facetleech, 0, 4.9f);
			const int32 BsIdx = Enemies.Num() - 1;
			const float Ap0 = Enemies[ApIdx].MaxHP, Bs0 = Enemies[BsIdx].MaxHP;
			for (int32 t = 0; t < 20; ++t) TickEnemies(0.1f);
			const FEnemyDef& FlD = PrismData::Enemy(EEnemy::Facetleech);
			const FEnemy& Ap = Enemies[ApIdx];
			const FEnemy& Bs = Enemies[BsIdx];
			const int32 WantT = PrismData::Tier(EUnit::Skyweave);
			const bool bTook = Ap.LeechTier == WantT && WantT == 2 && Ap.bWeaveSpent && FMath::IsNearlyEqual(Ap.MaxHP, Ap0 * (1.f + FlD.LeechPerTier * 2.f), 1.f);
			const bool bNone = Bs.LeechTier == 0 && Bs.bWeaveSpent && FMath::IsNearlyEqual(Bs.MaxHP, Bs0, 0.01f);
			// one bite each, from full health
			Grid[2][4].HP = MaxHP(Grid[2][4]); Grid[0][4].HP = MaxHP(Grid[0][4]);
			const float ApH = Grid[2][4].HP, BsH = Grid[0][4].HP;
			Enemies[ApIdx].BiteTimer = 0.01f; Enemies[BsIdx].BiteTimer = 0.01f;
			TickEnemies(0.05f);
			const float ApBite = ApH - Grid[2][4].HP, BsBite = BsH - Grid[0][4].HP;
			const bool bDeeper = FMath::IsNearlyEqual(ApBite, FMath::TruncToFloat(FlD.BiteDps * (1.f + FlD.LeechBitePerTier * 2.f)), 0.5f)
				&& FMath::IsNearlyEqual(BsBite, FMath::TruncToFloat(FlD.BiteDps), 0.5f);
			const int32 ApT = Ap.LeechTier;
			const float ApM = Ap.MaxHP;
			WipeBoard();
			FStep S; S.Name = TEXT("foe_facetleech_tier");
			S.bPassed = bTook && bNone && bDeeper;
			S.Detail = FString::Printf(TEXT("on the Skyweave it took tier %d and grew %.0f -> %.0f %s; on a Spitter it took nothing %s; bites %.0f vs %.0f %s"),
				ApT, Ap0, ApM, bTook ? TEXT("(ok)") : TEXT("(NO)"), bNone ? TEXT("(ok)") : TEXT("(NO)"), ApBite, BsBite, bDeeper ? TEXT("(ok)") : TEXT("(NO)"));
			TestSteps.Add(S);
		}
		{
			// a Shuntcaller swaps the first defender it reaches with the one in the next lane after ShuntSec, pieces and
			// inspector following; a buried mine is never moved, and with no lane to swap with it only bites
			WipeBoard();
			PlaceUnit(2, 4, EUnit::Spitter);
			PlaceUnit(3, 4, EUnit::Basalt);
			PlaceUnit(1, 4, EUnit::Spark);
			Grid[1][4].bArmed = true;
			PlaceUnit(0, 6, EUnit::Spitter);
			PlaceUnit(1, 6, EUnit::Spark);
			Grid[1][6].bArmed = true;
			SpawnEnemy(EEnemy::Shuntcaller, 2, 4.9f);
			const int32 ScIdx = Enemies.Num() - 1;
			SpawnEnemy(EEnemy::Shuntcaller, 0, 6.9f);
			const int32 MnIdx = Enemies.Num() - 1;
			TickEnemies(0.1f);
			const bool bAim = Enemies[ScIdx].ShuntToRow == 3 && Enemies[ScIdx].ShuntLeft > 0.f && Enemies[MnIdx].bWeaveSpent && Enemies[MnIdx].WeaveRow < 0;
			InspectRow = 3; InspectCol = 4; InspectHold = 5.f;
			for (int32 t = 0; t < 22; ++t) TickEnemies(0.1f);
			const FDefender& Up = Grid[2][4];
			const FDefender& Dn = Grid[3][4];
			const bool bSwap = Up.Type == EUnit::Basalt && Dn.Type == EUnit::Spitter && Up.Piece && Dn.Piece
				&& FVector::Dist(Up.Piece->GetActorLocation(), CellCenter(2, 4, 0.f)) < 1.f && FVector::Dist(Dn.Piece->GetActorLocation(), CellCenter(3, 4, 0.f)) < 1.f
				&& Enemies[ScIdx].bWeaveSpent && InspectRow == -1;
			const bool bMine = Grid[1][4].Type == EUnit::Spark && Grid[1][4].bArmed && Grid[0][6].Type == EUnit::Spitter && Grid[1][6].Type == EUnit::Spark;
			// a seal on the far tile shuts the swap as well
			PlaceUnit(4, 7, EUnit::Spitter);
			AddTestRule(EBoardRule::Seal, 3, 7, -1.f, 0.f, -1);
			const bool bSeal = !CanShunt(4, 7, 3) && CanShunt(2, 4, 3);
			WipeBoard();
			FStep S; S.Name = TEXT("foe_shuntcaller_swap");
			S.bPassed = bAim && bSwap && bMine && bSeal;
			S.Detail = FString::Printf(TEXT("aimed at lane 4, skipping the buried mine in lane 2 %s; Spitter and Basalt Block swapped, pieces and inspector following %s; buried mines stay put %s; a sealed tile refuses the swap %s"),
				bAim ? TEXT("(ok)") : TEXT("(NO)"), bSwap ? TEXT("(ok)") : TEXT("(NO)"), bMine ? TEXT("(ok)") : TEXT("(NO)"), bSeal ? TEXT("(ok)") : TEXT("(NO)"));
			TestSteps.Add(S);
		}
		// ---- counter fusions: the Tethervine and Tremor Stake lines, gated by the third Facet-shop recipe row (gate 8)
		auto FindFoe = [this](EEnemy T, int32 Row) -> FEnemy*
		{
			for (FEnemy& O : Enemies) if (!O.bDead && O.Type == T && O.Row == Row) return &O;
			return nullptr;
		};
		{
			// each of the five pair recipes and the triad is shut with gate 8 closed and fuses to its result with it open
			const uint32 WasMask = PrismData::P4Mask();
			struct FCase { EUnit A, B, Want; };
			const FCase Cases[] = { { EUnit::Tethervine, EUnit::Spitter, EUnit::Snarebolt }, { EUnit::Tethervine, EUnit::Basalt, EUnit::Netwall },
				{ EUnit::TremorStake, EUnit::Pebblesling, EUnit::Quakesling }, { EUnit::TremorStake, EUnit::Slamstone, EUnit::Faultfang },
				{ EUnit::Quakesling, EUnit::Cinderpod, EUnit::Riftmortar } };
			int32 Shut = 0, Open = 0;
			FString Bad;
			for (const FCase& C : Cases)
			{
				int32 Ri = -1;
				PrismData::SetP4Mask(0x7F);
				const EDrop D0 = PrismData::ResolveCardDrop(C.A, 1, C.B, false, Ri);
				const bool bShut = !(D0 == EDrop::Fuse && PrismData::Recipes().IsValidIndex(Ri) && PrismData::Recipes()[Ri].Result == C.Want);
				Ri = -1;
				PrismData::SetP4Mask(0x80);
				const EDrop D1 = PrismData::ResolveCardDrop(C.A, 1, C.B, false, Ri);
				const bool bOpen = D1 == EDrop::Fuse && PrismData::Recipes().IsValidIndex(Ri) && PrismData::Recipes()[Ri].Result == C.Want;
				Shut += bShut ? 1 : 0; Open += bOpen ? 1 : 0;
				if (!bShut || !bOpen) Bad += TEXT(" ") + PrismData::Unit(C.Want).Name;
			}
			// Faultfang is ordered: a Slamstone placed first and a Tremor Stake dropped on it is not a Faultfang
			int32 Rr = -1;
			const EDrop DRev = PrismData::ResolveCardDrop(EUnit::Slamstone, 1, EUnit::TremorStake, false, Rr);
			const bool bOrdered = !(DRev == EDrop::Fuse && PrismData::Recipes().IsValidIndex(Rr) && PrismData::Recipes()[Rr].Result == EUnit::Faultfang);
			ETriadSide Side = ETriadSide::None;
			PrismData::SetP4Mask(0x7F);
			const int32 TNo = PrismData::FindTriad(EUnit::Netwall, EUnit::Mistcap, EUnit::Spitter, EUnit::None, EUnit::None, EUnit::None, Side);
			PrismData::SetP4Mask(0x80);
			const int32 TYes = PrismData::FindTriad(EUnit::Netwall, EUnit::Mistcap, EUnit::Spitter, EUnit::None, EUnit::None, EUnit::None, Side);
			const bool bTriad = TNo == -1 && PrismData::Triads().IsValidIndex(TYes) && PrismData::Triads()[TYes].Result == EUnit::Skyweave;
			PrismData::SetP4Mask(WasMask);
			const bool bTiers = PrismData::Tier(EUnit::Snarebolt) == 1 && PrismData::Tier(EUnit::Netwall) == 1 && PrismData::Tier(EUnit::Quakesling) == 1
				&& PrismData::Tier(EUnit::Faultfang) == 1 && PrismData::Tier(EUnit::Skyweave) == 2 && PrismData::Tier(EUnit::Riftmortar) == 2;
			const bool bShopRow = GateItems == 3 && GateItemGate(2) == 8 && GateItemCost(2) == 120
				&& ShopPanelRect().IsInside(ShopBuyRect(PrismData::NumItems + 2).Min) && ShopPanelRect().IsInside(ShopBuyRect(PrismData::NumItems + 2).Max);
			FStep S; S.Name = TEXT("counter_fusion_recipes");
			S.bPassed = Shut == 5 && Open == 5 && bOrdered && bTriad && bTiers && bShopRow && PrismData::P4Mask() == WasMask;
			S.Detail = FString::Printf(TEXT("pair recipes shut without gate 8 %d/5, fuse to the right result with it %d/5 (problems:%s); Faultfang ordered %s; Skyweave triad at 0x7F %d (want -1), at 0x80 %d %s; tiers %s; shop row 6 is gate 8 at 120 facets inside the panel %s; mask restored %s"),
				Shut, Open, Bad.IsEmpty() ? TEXT(" none") : *Bad, bOrdered ? TEXT("ok") : TEXT("NO"), TNo, TYes, bTriad ? TEXT("ok") : TEXT("NO"),
				bTiers ? TEXT("1/1/1/1/2/2 ok") : TEXT("WRONG"), bShopRow ? TEXT("ok") : TEXT("NO"), PrismData::P4Mask() == WasMask ? TEXT("yes") : TEXT("NO"));
			TestSteps.Add(S);
		}
		{
			// buying the third recipe row spends 120 facets and opens gate 8 (bit 0x80); everything is put back afterwards
			const int32 WasFacets = Facets; const uint32 WasP4 = P4Bought, WasMask = PrismData::P4Mask();
			Facets = 200; P4Bought = 0;
			PrismData::SetP4Mask(ComputeP4Mask());
			const bool bWasShut = !GateItemOwned(2);
			const bool bBought = BuyRecipeGate(2);
			const bool bOk = bWasShut && bBought && Facets == 80 && GateItemOwned(2) && (P4Bought & 0x80u) != 0 && (PrismData::P4Mask() & 0x80u) != 0;
			const bool bTwice = !BuyRecipeGate(2) && Facets == 80;
			Facets = WasFacets; P4Bought = WasP4; PrismData::SetP4Mask(WasMask);
			FStep S; S.Name = TEXT("counter_fusion_gate_buy");
			S.bPassed = bOk && bTwice;
			S.Detail = FString::Printf(TEXT("row 6 bought %s (facets 200 -> 80, gate 8 open) %s; a second buy refused %s"),
				bBought ? TEXT("yes") : TEXT("NO"), bOk ? TEXT("ok") : TEXT("NO"), bTwice ? TEXT("ok") : TEXT("NO"));
			TestSteps.Add(S);
		}
		{
			// Snarebolt: its bolt grounds the Drifter it hits; a plain Spitter's bolt passes under a Drifter
			WipeBoard();
			PlaceUnit(2, 1, EUnit::Snarebolt);
			PlaceUnit(4, 1, EUnit::Spitter);
			SpawnEnemy(EEnemy::Drifter, 2, 3.5f);
			SpawnEnemy(EEnemy::Drifter, 4, 3.5f);
			const float Hp2 = FindFoe(EEnemy::Drifter, 2) ? FindFoe(EEnemy::Drifter, 2)->HP : 0.f;
			const float Hp4 = FindFoe(EEnemy::Drifter, 4) ? FindFoe(EEnemy::Drifter, 4)->HP : 0.f;
			for (int32 k = 0; k < 40; ++k) { TickDefenders(0.1f); TickBolts(0.1f); }
			const FEnemy* Snared = FindFoe(EEnemy::Drifter, 2);
			const FEnemy* Free = FindFoe(EEnemy::Drifter, 4);
			const bool bSnared = Snared && Snared->bGrounded && Snared->HP < Hp2;
			const bool bFree = Free && !Free->bGrounded && FMath::IsNearlyEqual(Free->HP, Hp4);
			FStep S; S.Name = TEXT("counter_snarebolt_grounds");
			S.bPassed = bSnared && bFree;
			S.Detail = FString::Printf(TEXT("Drifter in the Snarebolt's lane grounded and hurt %s; Drifter in a Spitter's lane still aloft and unhurt %s"),
				bSnared ? TEXT("ok") : TEXT("NO"), bFree ? TEXT("ok") : TEXT("NO"));
			TestSteps.Add(S);
		}
		{
			// Netwall: fliers over its own lane and the lane on each side are netted; two lanes off is not
			WipeBoard();
			PlaceUnit(2, 4, EUnit::Netwall);
			SpawnEnemy(EEnemy::Drifter, 2, 4.5f);
			SpawnEnemy(EEnemy::Drifter, 1, 4.5f);
			SpawnEnemy(EEnemy::Kitewing, 3, 4.5f);
			SpawnEnemy(EEnemy::Drifter, 4, 4.5f);
			TickEnemies(0.05f);
			const FEnemy* Own = FindFoe(EEnemy::Drifter, 2);
			const FEnemy* AboveFoe = FindFoe(EEnemy::Drifter, 1);
			const FEnemy* Kite = FindFoe(EEnemy::Kitewing, 3);
			const FEnemy* Far = FindFoe(EEnemy::Drifter, 4);
			const bool bNear = Own && Own->bGrounded && AboveFoe && AboveFoe->bGrounded && Kite && Kite->bGrounded && Kite->bDropped;
			const bool bFar = Far && !Far->bGrounded;
			const bool bHp = PrismData::Unit(EUnit::Netwall).HP == 3600.f && PrismData::Unit(EUnit::Netwall).GroundRowReach == 1;
			FStep S; S.Name = TEXT("counter_netwall_reach");
			S.bPassed = bNear && bFar && bHp;
			S.Detail = FString::Printf(TEXT("own lane, lane above and a Kitewing below netted (rider lost) %s; a Drifter two lanes off still aloft %s; 3600 HP, reach 1 %s"),
				bNear ? TEXT("ok") : TEXT("NO"), bFar ? TEXT("ok") : TEXT("NO"), bHp ? TEXT("ok") : TEXT("NO"));
			TestSteps.Add(S);
		}
		{
			// Quakesling: a live lob surfaces the burrower it lands by; the landing reaches the 3x3 around it and no further
			WipeBoard();
			PlaceUnit(0, 0, EUnit::Quakesling);
			SpawnEnemy(EEnemy::Burrower, 0, 5.f);
			for (int32 k = 0; k < 50; ++k) { TickDefenders(0.1f); TickBolts(0.1f); }
			const FEnemy* Live = FindFoe(EEnemy::Burrower, 0);
			const bool bLive = Live && !Live->bUnder;
			WipeBoard();
			SpawnEnemy(EEnemy::Burrower, 2, 5.f);
			SpawnEnemy(EEnemy::Burrower, 3, 6.3f);
			SpawnEnemy(EEnemy::Burrower, 4, 5.f);
			SpawnEnemy(EEnemy::Burrower, 1, 7.f);
			LobQuake(2, 5.2f, PrismData::Unit(EUnit::Quakesling));
			const FEnemy* B2 = FindFoe(EEnemy::Burrower, 2);
			const FEnemy* B3 = FindFoe(EEnemy::Burrower, 3);
			const FEnemy* B4 = FindFoe(EEnemy::Burrower, 4);
			const FEnemy* B1 = FindFoe(EEnemy::Burrower, 1);
			const bool bArea = B2 && !B2->bUnder && B3 && !B3->bUnder && B4 && B4->bUnder && B1 && B1->bUnder && Rifts.Num() == 0;
			FStep S; S.Name = TEXT("counter_quakesling_surfaces");
			S.bPassed = bLive && bArea;
			S.Detail = FString::Printf(TEXT("a fired lob surfaced the burrower in its lane %s; landing at lane 3 tile 5.2: same lane and the lane below surfaced, two lanes off and 1.8 tiles off stay under, no crack %s"),
				bLive ? TEXT("ok") : TEXT("NO"), bArea ? TEXT("ok") : TEXT("NO"));
			TestSteps.Add(S);
		}
		{
			// Faultfang: the burrower it surfaces on its tile takes the 1700 slam (a Burrower does not survive it); a Tremor Stake only surfaces
			WipeBoard();
			PlaceUnit(2, 4, EUnit::Faultfang);
			PlaceUnit(3, 4, EUnit::TremorStake);
			SpawnEnemy(EEnemy::Burrower, 2, 4.95f);
			SpawnEnemy(EEnemy::Burrower, 3, 4.95f);
			for (int32 k = 0; k < 6; ++k) TickEnemies(0.1f);
			const FEnemy* Slammed = FindFoe(EEnemy::Burrower, 2);
			const FEnemy* Popped = FindFoe(EEnemy::Burrower, 3);
			const bool bSlam = Slammed == nullptr && PrismData::Unit(EUnit::Faultfang).SurfaceSlam == 1700.f;
			const bool bUp = Popped && !Popped->bUnder;
			FStep S; S.Name = TEXT("counter_faultfang_slam");
			S.bPassed = bSlam && bUp;
			S.Detail = FString::Printf(TEXT("burrower surfacing on the Faultfang's tile slammed down %s; one over a plain Tremor Stake surfaced and lives %s"),
				bSlam ? TEXT("ok") : TEXT("NO"), bUp ? TEXT("ok") : TEXT("NO"));
			TestSteps.Add(S);
		}
		{
			// Skyweave: its mist grounds the flier it reaches and hurts it; a plain Mistcap's mist hurts but leaves it aloft
			WipeBoard();
			PlaceUnit(1, 1, EUnit::Skyweave);
			PlaceUnit(3, 1, EUnit::Mistcap);
			SpawnEnemy(EEnemy::Drifter, 1, 2.8f);
			SpawnEnemy(EEnemy::Drifter, 3, 2.8f);
			const float Hp0 = FindFoe(EEnemy::Drifter, 1) ? FindFoe(EEnemy::Drifter, 1)->HP : 0.f;
			for (int32 k = 0; k < 30; ++k) TickDefenders(0.1f);
			const FEnemy* Woven = FindFoe(EEnemy::Drifter, 1);
			const FEnemy* Misted = FindFoe(EEnemy::Drifter, 3);
			const bool bWoven = Woven && Woven->bGrounded && Woven->HP < Hp0;
			const bool bMisted = Misted && !Misted->bGrounded;
			FStep S; S.Name = TEXT("counter_skyweave_spray");
			S.bPassed = bWoven && bMisted;
			S.Detail = FString::Printf(TEXT("Drifter in the Skyweave's mist grounded and hurt %s; Drifter in a Mistcap's mist still aloft %s"),
				bWoven ? TEXT("ok") : TEXT("NO"), bMisted ? TEXT("ok") : TEXT("NO"));
			TestSteps.Add(S);
		}
		{
			// Riftmortar: a landing opens a 2-tile crack (landing tile and the one toward the keep) for 8 s; a burrower reaching it comes up
			WipeBoard();
			LobQuake(2, 5.3f, PrismData::Unit(EUnit::Riftmortar));
			const bool bCrack = Rifts.Num() == 2 && OnRift(2, 5.5f) && OnRift(2, 4.5f) && !OnRift(2, 3.5f) && !OnRift(2, 6.5f) && !OnRift(1, 4.5f);
			SpawnEnemy(EEnemy::Burrower, 2, 6.02f);
			SpawnEnemy(EEnemy::Burrower, 3, 6.02f);
			for (int32 k = 0; k < 2; ++k) TickEnemies(0.1f);
			const FEnemy* Cracked = FindFoe(EEnemy::Burrower, 2);
			const FEnemy* Under = FindFoe(EEnemy::Burrower, 3);
			const bool bStopped = Cracked && !Cracked->bUnder && Cracked->X > 5.f && Under && Under->bUnder;
			WipeBoard();
			LobQuake(2, 5.3f, PrismData::Unit(EUnit::Riftmortar));
			TickEnemies(7.9f);
			const bool bHolds = Rifts.Num() == 2;
			TickEnemies(0.2f);
			const bool bCloses = Rifts.Num() == 0;
			WipeBoard();
			FStep S; S.Name = TEXT("counter_riftmortar_crack");
			S.bPassed = bCrack && bStopped && bHolds && bCloses;
			S.Detail = FString::Printf(TEXT("crack at tiles 4-5 of lane 3 only %s; a burrower tunnelling onto it surfaced, the next lane's stayed under %s; still open at 7.9 s %s, closed by 8.1 s %s"),
				bCrack ? TEXT("ok") : TEXT("NO"), bStopped ? TEXT("ok") : TEXT("NO"), bHolds ? TEXT("ok") : TEXT("NO"), bCloses ? TEXT("ok") : TEXT("NO"));
			TestSteps.Add(S);
		}
		{
			// swept bolt hits: a straight bolt on one long step (0.2 s = 0.89 tiles, more than an Imp's 0.39-tile extent)
			// still strikes the Imp it flies through, both ways, and the first of two Imps along its path takes it.
			// The old end-point test missed the lone Imp (the bolt lands past it) and struck the far Imp of the pair.
			auto Shoot = [this](float X, float Dir)
			{
				FBolt B; B.Row = 2; B.X = X; B.Dir = Dir; B.Damage = 20.f;
				Bolts.Add(B);
				TickBolts(0.2f);
			};
			auto HurtAt = [this](float X)
			{
				for (const FEnemy& O : Enemies) if (!O.bDead && O.Type == EEnemy::Imp && FMath::IsNearlyEqual(O.X, X)) return O.HP < O.MaxHP;
				return false;
			};
			WipeBoard();
			SpawnEnemy(EEnemy::Imp, 2, 5.f);
			Shoot(4.5f, 1.f);
			const bool bFwd = HurtAt(5.f);
			WipeBoard();
			SpawnEnemy(EEnemy::Imp, 2, 5.f);
			Shoot(5.6f, -1.f);
			const bool bBack = HurtAt(5.f);
			WipeBoard();
			SpawnEnemy(EEnemy::Imp, 2, 5.3f);
			SpawnEnemy(EEnemy::Imp, 2, 5.f);
			Shoot(4.5f, 1.f);
			const bool bFirstFwd = HurtAt(5.f) && !HurtAt(5.3f);
			WipeBoard();
			SpawnEnemy(EEnemy::Imp, 2, 5.f);
			SpawnEnemy(EEnemy::Imp, 2, 5.3f);
			Shoot(5.9f, -1.f);
			const bool bFirstBack = HurtAt(5.3f) && !HurtAt(5.f);
			WipeBoard();
			FStep S; S.Name = TEXT("bolt_swept_hit");
			S.bPassed = bFwd && bBack && bFirstFwd && bFirstBack;
			S.Detail = FString::Printf(TEXT("a 0.89-tile bolt step hits an Imp it passes through: forward %s, reversed %s; the first of two Imps takes it: forward %s, reversed %s"),
				bFwd ? TEXT("ok") : TEXT("NO"), bBack ? TEXT("ok") : TEXT("NO"), bFirstFwd ? TEXT("ok") : TEXT("NO"), bFirstBack ? TEXT("ok") : TEXT("NO"));
			TestSteps.Add(S);
		}
		{
			// health bars: a fresh foe reads a full bar on a non-default difficulty (the old bar divided by the unscaled
			// table HP, so Blackglass read 2.0 and Glimmer 0.7), half its HP reads half, and armour and shield bars do the same
			const EDifficulty WasDiff = CurDifficulty; const EMutator WasMut = CurMutator; const bool WasDaily = bDailyRun;
			bool bFull = true, bHalf = true, bOldWrong = true;
			FString Bad;
			const EDifficulty Tiers[] = { EDifficulty::Easy, EDifficulty::Merciless };
			for (const EDifficulty Tier : Tiers)
			{
				WipeBoard();
				CurDifficulty = Tier; CurMutator = EMutator::None; bDailyRun = false;
				const float Mult = ActiveDiff().HPMult;
				FEnemy& Mk = SpawnEnemy(EEnemy::Murkling, 0, 6.f);
				const float MkFull = EnemyHPFrac(Mk), MkOld = Mk.HP / PrismData::Enemy(EEnemy::Murkling).HP;
				FEnemy& Sb = SpawnEnemy(EEnemy::Shellback, 1, 6.f);
				const float SbArmor = EnemyArmorFrac(Sb);
				FEnemy& Wd = SpawnEnemy(EEnemy::Warden, 3, 6.f);
				const float WdShield = EnemyShieldFrac(Wd);
				const FEnemy* Boss = SpawnBoss(4, 4);   // a world boss (Hollowsun) on the same scaled path
				const float BossFull = Boss ? EnemyHPFrac(*Boss) : 0.f;
				if (!FMath::IsNearlyEqual(MkFull, 1.f) || !FMath::IsNearlyEqual(SbArmor, 1.f) || !FMath::IsNearlyEqual(WdShield, 1.f) || !FMath::IsNearlyEqual(BossFull, 1.f))
				{
					bFull = false;
					Bad += FString::Printf(TEXT(" %s: hp %.2f armour %.2f shield %.2f boss %.2f;"), *PrismData::Difficulty(Tier).Name, MkFull, SbArmor, WdShield, BossFull);
				}
				if (FMath::IsNearlyEqual(Mult, 1.f) || FMath::IsNearlyEqual(MkOld, 1.f)) bOldWrong = false;
				// Enemies may have reallocated since the references above: look the bodies up again
				for (FEnemy& O : Enemies)
				{
					if (O.bDead || O.BossId >= 0) continue;
					if (O.Type == EEnemy::Murkling) O.HP = O.MaxHP * 0.5f;
					if (O.Type == EEnemy::Shellback) O.Armor = O.MaxArmor * 0.5f;
					if (O.Type == EEnemy::Warden) DamageEnemy(O, O.MaxShield * 0.5f);   // a front hit strips the shield first
				}
				for (const FEnemy& O : Enemies)
				{
					if (O.bDead || O.BossId >= 0) continue;
					if (O.Type == EEnemy::Murkling && !FMath::IsNearlyEqual(EnemyHPFrac(O), 0.5f, 0.001f)) bHalf = false;
					if (O.Type == EEnemy::Shellback && !FMath::IsNearlyEqual(EnemyArmorFrac(O), 0.5f, 0.001f)) bHalf = false;
					if (O.Type == EEnemy::Warden && (!FMath::IsNearlyEqual(EnemyShieldFrac(O), 0.5f, 0.001f) || !FMath::IsNearlyEqual(EnemyHPFrac(O), 1.f))) bHalf = false;
				}
			}
			CurDifficulty = WasDiff; CurMutator = WasMut; bDailyRun = WasDaily;
			WipeBoard();
			// the HUD side, read from the source checkout (a packaged build has none): DrawWorldBits must draw its HP,
			// armour and shield bars through the three helpers above and never divide by the unscaled table value
			FString HudBad = TEXT(" none");
			FString Hud;
			if (FFileHelper::LoadFileToString(Hud, *(FPaths::ProjectDir() / TEXT("Source/Game/PrismHUD.cpp"))))
			{
				const int32 At = Hud.Find(TEXT("void APrismHUD::DrawWorldBits("));
				const int32 End = At >= 0 ? Hud.Find(TEXT("\nvoid APrismHUD::"), ESearchCase::CaseSensitive, ESearchDir::FromStart, At + 1) : INDEX_NONE;
				FString Body = At >= 0 ? Hud.Mid(At, End > At ? End - At : MAX_int32) : FString();
				Body.ReplaceInline(TEXT(" "), TEXT("")); Body.ReplaceInline(TEXT("\t"), TEXT(""));
				HudBad.Reset();
				if (Body.IsEmpty()) HudBad += TEXT(" DrawWorldBits-missing");
				for (const TCHAR* Need : { TEXT("Bar(Px,Py,Bw,Bh,APrismDirector::EnemyHPFrac(E)"), TEXT("APrismDirector::EnemyArmorFrac(E)"), TEXT("APrismDirector::EnemyShieldFrac(E)") })
					if (!Body.Contains(Need, ESearchCase::CaseSensitive)) HudBad += FString::Printf(TEXT(" missing:%s"), Need);
				for (const TCHAR* Old : { TEXT("/Def.HP"), TEXT("/Def.Armor"), TEXT("/Def.Shield"), TEXT(":Def.HP)") })
					if (Body.Contains(Old, ESearchCase::CaseSensitive)) HudBad += FString::Printf(TEXT(" divides%s"), Old);
				if (HudBad.IsEmpty()) HudBad = TEXT(" none");
			}
			const bool bHudPath = HudBad == TEXT(" none");
			FStep S; S.Name = TEXT("enemy_bar_scaled");
			S.bPassed = bFull && bHalf && bOldWrong && bHudPath;
			S.Detail = FString::Printf(TEXT("Glimmer and Blackglass: fresh Murkling, Shellback armour, Warden shield and world boss bars full %s%s; half HP, half armour and half shield read 0.5 %s; the unscaled divisor would be off %s; HUD bars use these fractions, problems:%s"),
				bFull ? TEXT("ok") : TEXT("NO"), *Bad, bHalf ? TEXT("ok") : TEXT("NO"), bOldWrong ? TEXT("ok") : TEXT("NO"), *HudBad);
			TestSteps.Add(S);
		}
		{
			// field inspector counters: a defender's bolts credit it with the damage they deal and the foe they fell;
			// a fresh placement on the cell starts the counters over
			WipeBoard();
			PlaceUnit(2, 1, EUnit::Spitter);
			SpawnEnemy(EEnemy::Murkling, 2, 4.f);
			const float FoeHp = Enemies.Num() > 0 ? Enemies.Last().HP : 0.f;
			bool bFelled = false;
			for (int32 k = 0; k < 200 && !bFelled; ++k)
			{
				TickDefenders(0.1f); TickBolts(0.1f);
				bFelled = !FindFoe(EEnemy::Murkling, 2);
			}
			const float Dealt = Grid[2][1].DamageDealt;
			const int32 Felled = Grid[2][1].KillCount;
			PlaceUnit(2, 1, EUnit::Spitter);
			const bool bReset = Grid[2][1].DamageDealt == 0.f && Grid[2][1].KillCount == 0;
			const bool bDealt = bFelled && FoeHp > 0.f && Dealt >= FoeHp - 0.5f;
			WipeBoard();
			FStep S; S.Name = TEXT("inspector_counters");
			S.bPassed = bDealt && Felled == 1 && bReset;
			S.Detail = FString::Printf(TEXT("Spitter felled a Murkling %s, credited %.0f of its %.0f HP %s and %d kill (expect 1); a new placement clears both %s"),
				bFelled ? TEXT("ok") : TEXT("NO"), Dealt, FoeHp, bDealt ? TEXT("ok") : TEXT("NO"), Felled, bReset ? TEXT("ok") : TEXT("NO"));
			TestSteps.Add(S);
		}
		{
			// field inspector: an empty hand resting on a defender opens it after InspectDelay, Alt opens it at once,
			// a held card closes it, and it lists the tray cards that fuse with that defender and their result
			WipeBoard();
			const int32 WasSel = SelectedCard, WasSelBelt = SelectedBelt, WasArmed = ArmedItem, WasHoverR = HoverRow, WasHoverC = HoverCol;
			const bool WasAlt = bInspectHeld, WasBeltOn = bBelt;
			const TArray<FBeltCard> WasBelt = Belt;
			SelectedCard = -1; SelectedBelt = -1; ArmedItem = -1; bInspectHeld = false;
			// a recipe with no gate whose dropped card is a tray card
			int32 Ri = -1, CardIdx = -1;
			for (int32 i = 0; i < PrismData::Recipes().Num() && Ri < 0; ++i)
			{
				const FRecipe& Rc = PrismData::Recipes()[i];
				const int32 Ci = PrismData::CardUnits().Find(Rc.B);
				if (Rc.Gate == 0 && Ci >= 0 && Rc.A != Rc.B) { Ri = i; CardIdx = Ci; }
			}
			bool bTiming = false, bRestarted = false, bAlt = false, bHeldShut = false, bLists = false;
			FString Got = TEXT("none");
			if (Ri >= 0)
			{
				const FRecipe& Rc = PrismData::Recipes()[Ri];
				PlaceUnit(2, 3, Rc.A);
				HoverRow = 2; HoverCol = 3;
				TickInspector(0.1f);                     // arrives on the cell
				const bool bShutEarly = !InspectorOpen();
				TickInspector(0.2f);
				const bool bStillShut = !InspectorOpen();
				TickInspector(0.2f);
				bTiming = bShutEarly && bStillShut && InspectorOpen() && InspectRow == 2 && InspectCol == 3;
				HoverCol = 4; TickInspector(0.f); HoverCol = 3; TickInspector(0.f);   // off and back: the hold starts over
				bRestarted = !InspectorOpen();           // so Alt below is what opens it
				bInspectHeld = true;
				bAlt = InspectorOpen();
				SelectedCard = CardIdx; TickInspector(0.1f);
				bHeldShut = !InspectorOpen();
				SelectedCard = -1; TickInspector(0.f);
				bBelt = true; Belt.Reset();
				FBeltCard Bc; Bc.Card = CardIdx; Belt.Add(Bc);
				int32 RIdx = -1;
				const bool bFuses = PrismData::ResolveCardDrop(Rc.A, Grid[2][3].Level, Rc.B, false, RIdx) == EDrop::Fuse && PrismData::Recipes().IsValidIndex(RIdx);
				TArray<TPair<int32, EUnit>> Fz;
				InspectFusions(2, 3, Fz);
				bLists = bFuses && Fz.Num() == 1 && Fz[0].Key == CardIdx && Fz[0].Value == PrismData::Recipes()[RIdx].Result;
				if (Fz.Num() > 0) Got = PrismData::Unit(Fz[0].Value).Name;
			}
			SelectedCard = WasSel; SelectedBelt = WasSelBelt; ArmedItem = WasArmed; HoverRow = WasHoverR; HoverCol = WasHoverC;
			bInspectHeld = WasAlt; bBelt = WasBeltOn; Belt = WasBelt;
			WipeBoard();
			FStep S; S.Name = TEXT("inspector_hover");
			S.bPassed = Ri >= 0 && bTiming && bRestarted && bAlt && bHeldShut && bLists;
			S.Detail = FString::Printf(TEXT("recipe found %s; shut at 0.2 s, open at 0.4 s %s; off and back restarts the hold %s; Alt opens at once %s; a held card closes it %s; tray fusion listed (%s) %s"),
				Ri >= 0 ? TEXT("ok") : TEXT("NO"), bTiming ? TEXT("ok") : TEXT("NO"), bRestarted ? TEXT("ok") : TEXT("NO"), bAlt ? TEXT("ok") : TEXT("NO"), bHeldShut ? TEXT("ok") : TEXT("NO"), *Got, bLists ? TEXT("ok") : TEXT("NO"));
			TestSteps.Add(S);
		}
		{
			// New Murk side card: a first sighting queues one card per foe (queued, never stacked), a repeat sighting
			// queues nothing, a shown card times out to the next, and Tab opens the bestiary on it.  The run mask
			// is separate from the save, so this works on a test run that never writes the bestiary.
			WipeBoard();
			const uint64 WasSeen = MurkSeen;
			const bool WasBook = bBook, WasBookMurk = bBookMurk, WasBookKeeps = bBookKeeps, WasHelp = bHelp;
			const int32 WasMurkSel = MurkSel, WasBookSel = BookSel, WasBookPage = BookPage;
			const auto WasBookTab = BookTab;
			MurkSeen = 0; RunMurkSeen = 0; bBook = false; bHelp = false;
			SpawnEnemy(EEnemy::Murkling, 1, 8.f);
			SpawnEnemy(EEnemy::Shellback, 3, 8.f);
			SpawnEnemy(EEnemy::Murkling, 4, 8.f);
			const bool bQueued = FoeCallouts.Num() == 2 && FoeCallouts[0] == EEnemy::Murkling && FoeCallouts[1] == EEnemy::Shellback
				&& FMath::IsNearlyEqual(FoeCalloutLeft, FoeCalloutTime);
			TickFoeCallouts(FoeCalloutTime + 0.1f);
			const bool bNext = FoeCallouts.Num() == 1 && FoeCallouts[0] == EEnemy::Shellback && FMath::IsNearlyEqual(FoeCalloutLeft, FoeCalloutTime);
			// while the First Light guide holds the card it is not drawn, so Tab must not take it (it falls through to the Codex)
			const int32 WasCoachStep = CoachStep;
			CoachStep = 0;
			const bool bHeldSkips = !OpenFoeCallout() && !bBook && FoeCallouts.Num() == 1;
			CoachStep = WasCoachStep;
			const bool bOpened = OpenFoeCallout();
			const bool bBookOn = bOpened && bBook && bBookMurk && MurkSel == (int32)EEnemy::Shellback && FoeCallouts.Num() == 0;
			const bool bSaveClean = MurkSeen == 0;   // the saved bestiary is never touched on a test run
			MurkSeen = WasSeen; bBook = WasBook; bBookMurk = WasBookMurk; bBookKeeps = WasBookKeeps; bHelp = WasHelp;
			MurkSel = WasMurkSel; BookSel = WasBookSel; BookPage = WasBookPage; BookTab = WasBookTab;
			WipeBoard();
			FStep S; S.Name = TEXT("foe_callout");
			S.bPassed = bQueued && bNext && bHeldSkips && bBookOn && bSaveClean;
			S.Detail = FString::Printf(TEXT("two new foes queue two cards, a repeat queues none %s; the first times out to the second %s; a card the guide holds ignores Tab %s; Tab opens the bestiary on it %s; saved bestiary untouched %s"),
				bQueued ? TEXT("ok") : TEXT("NO"), bNext ? TEXT("ok") : TEXT("NO"), bHeldSkips ? TEXT("ok") : TEXT("NO"), bBookOn ? TEXT("ok") : TEXT("NO"), bSaveClean ? TEXT("ok") : TEXT("NO"));
			TestSteps.Add(S);
		}
		{
			// next-wave preview: Endless wave 30 always brings a Flagbearer, a Gloomwright down the middle lane and a
			// Colossus; at most four entries; the gold "new" mark follows both masks; the peek draws on no stream
			WipeBoard();
			const uint64 WasSeen = MurkSeen;
			MurkSeen = 0; RunMurkSeen = 0;
			Mode = EMode::Endless; Wave = 29;
			const int32 SeedBefore = Rng.GetCurrentSeed();
			TArray<FWavePeek> Pk;
			PeekNextWave(Pk, 4);
			const bool bSure = Pk.Num() >= 3 && Pk.Num() <= 4 && Pk[0].Type == EEnemy::Flagbearer && Pk[0].bSure
				&& Pk[1].Type == EEnemy::Gloomwright && Pk[1].bSure && Pk[1].Row == FMath::Min(2, Rows - 1) && Pk[2].Type == EEnemy::Colossus;
			bool bAllNew = Pk.Num() > 0;
			for (const FWavePeek& P : Pk) bAllNew = bAllNew && P.bNew;
			RunMurkSeen = 1ull << (int32)EEnemy::Gloomwright;
			PeekNextWave(Pk, 4);
			const bool bRunMask = Pk.Num() >= 2 && Pk[1].Type == EEnemy::Gloomwright && !Pk[1].bNew;
			RunMurkSeen = 0; MurkSeen = 1ull << (int32)EEnemy::Flagbearer;
			PeekNextWave(Pk, 4);
			const bool bSaveMask = Pk.Num() >= 1 && Pk[0].Type == EEnemy::Flagbearer && !Pk[0].bNew;
			const bool bNoDraw = Rng.GetCurrentSeed() == SeedBefore;
			MurkSeen = WasSeen;
			WipeBoard();
			FStep S; S.Name = TEXT("next_wave_peek");
			S.bPassed = bSure && bAllNew && bRunMask && bSaveMask && bNoDraw;
			S.Detail = FString::Printf(TEXT("Endless wave 30 shows Flagbearer, Gloomwright (lane %d) and Colossus first, %d entries %s; all marked new on a fresh profile %s; met this run clears the mark %s; met in the save clears it %s; no stream draw %s"),
				FMath::Min(2, Rows - 1) + 1, Pk.Num(), bSure ? TEXT("ok") : TEXT("NO"), bAllNew ? TEXT("ok") : TEXT("NO"), bRunMask ? TEXT("ok") : TEXT("NO"), bSaveMask ? TEXT("ok") : TEXT("NO"), bNoDraw ? TEXT("ok") : TEXT("NO"));
			TestSteps.Add(S);
		}
		{
			// fusion payoff grows with tier: an ultimate (tier 3) alone dips game time, every tier is recorded, and
			// an automated run never opens the reveal card
			WipeBoard();
			int32 TierIdx[4] = { -1, -1, -1, -1 };
			for (int32 k = 0; k < PrismData::CodexCount(); ++k)
			{
				const int32 T = PrismData::Tier(PrismData::CodexResult(k));
				if (T >= 1 && T <= 3 && TierIdx[T] < 0) TierIdx[T] = k;
			}
			const TArray<bool> WasDisc = Discovered, WasTriad = TriadDiscovered;
			const int32 WasNewly = NewlyDiscovered;
			const float WasDiscFlash = DiscoverFlash, WasFlashAmt = FlashAmt, WasShakeAmt = ShakeAmt;
			const FLinearColor WasFlashColor = FlashColor;
			const FFusionReveal WasReveal = Reveal;
			const int32 WasTier = LastFusionTier;
			bool bTiers = TierIdx[1] >= 0 && TierIdx[2] >= 0 && TierIdx[3] >= 0;
			bool bDipOnlyUltimate = bTiers, bDipSlows = false, bNoCard = true;
			for (int32 T = 1; bTiers && T <= 3; ++T)
			{
				FusionDipLeft = 0.f; LastFusionTier = 0; Reveal = FFusionReveal();
				CelebrateFusion(0, 0, TierIdx[T]);
				bTiers = bTiers && LastFusionTier == T;
				bDipOnlyUltimate = bDipOnlyUltimate && ((FusionDipLeft > 0.f) == (T == 3));
				if (T == 3) bDipSlows = FusionDipFactor() < 1.f;
				bNoCard = bNoCard && Reveal.Left <= 0.f;
			}
			FusionDipLeft = 0.f;
			const bool bDipGone = FusionDipFactor() == 1.f;
			// the ultimate's lane sweep is a flash source: with Flashes Off it adds no per-column light or beam
			bool bSweepFlash = false;
			int32 SweepOn = 0, SweepOff = 0;
			if (bTiers)
			{
				const int32 WasFlashMode = FlashMode;
				for (int32 M = 0; M <= 2; M += 2)
				{
					FlashMode = M;
					const int32 Fx0 = Fx.Num();
					CelebrateFusion(0, 0, TierIdx[3]);
					(M == 0 ? SweepOn : SweepOff) = Fx.Num() - Fx0;
				}
				FlashMode = WasFlashMode; FusionDipLeft = 0.f;
				bSweepFlash = SweepOn - SweepOff >= FieldCols - 1;
			}
			Discovered = WasDisc; TriadDiscovered = WasTriad; NewlyDiscovered = WasNewly; DiscoverFlash = WasDiscFlash;
			FlashAmt = WasFlashAmt; FlashColor = WasFlashColor; ShakeAmt = WasShakeAmt; Reveal = WasReveal; LastFusionTier = WasTier;
			WipeBoard();
			FStep S; S.Name = TEXT("fusion_tier_payoff");
			S.bPassed = bTiers && bDipOnlyUltimate && bDipSlows && bDipGone && bNoCard && bSweepFlash;
			S.Detail = FString::Printf(TEXT("codex entries of tier 1/2/3 = %d/%d/%d, each payoff records its tier %s; only the ultimate dips game time %s (factor below 1 %s, back to 1 after %s); no reveal card on an automated run %s; Flashes Off drops the lane sweep %s (%d vs %d effects)"),
				TierIdx[1], TierIdx[2], TierIdx[3], bTiers ? TEXT("ok") : TEXT("NO"), bDipOnlyUltimate ? TEXT("ok") : TEXT("NO"),
				bDipSlows ? TEXT("ok") : TEXT("NO"), bDipGone ? TEXT("ok") : TEXT("NO"), bNoCard ? TEXT("ok") : TEXT("NO"), bSweepFlash ? TEXT("ok") : TEXT("NO"), SweepOn, SweepOff);
			TestSteps.Add(S);
		}
		{
			// the "what you got" card: a first-time fusion by hand opens it with the result, what it replaced and
			// the stat gains; a click on the card closes it
			WipeBoard();
			int32 Idx = -1;
			for (int32 k = 0; k < PrismData::Recipes().Num() && Idx < 0; ++k)
				if (PrismData::Tier(PrismData::CodexResult(k)) == 2) Idx = k;
			const TArray<bool> WasDisc = Discovered, WasTriad = TriadDiscovered;
			const int32 WasNewly = NewlyDiscovered;
			const float WasDiscFlash = DiscoverFlash, WasFlashAmt = FlashAmt, WasShakeAmt = ShakeAmt;
			const FLinearColor WasFlashColor = FlashColor;
			const FFusionReveal WasReveal = Reveal;
			const int32 WasTier = LastFusionTier;
			const bool WasAuto = bAutomated, WasPaused = bPaused, WasHelp = bHelp, WasGfx = bGraphics, WasBook = bBook;
			const EPhase WasPhase = Phase;
			bool bOpens = false, bDeltas = false, bCloses = false, bRect = false, bUnderBook = false;
			if (Idx >= 0)
			{
				const EUnit Res = PrismData::CodexResult(Idx), Old = PrismData::Recipes()[Idx].A;
				if (Discovered.IsValidIndex(Idx)) Discovered[Idx] = false;
				Reveal = FFusionReveal();
				bAutomated = false;   // a player's fusion, so the card opens (bTestRun still keeps saves off)
				CelebrateFusion(1, 2, Idx);
				bAutomated = WasAuto;
				bOpens = Reveal.Result == Res && Reveal.Prev == Old && Reveal.Row == 1 && Reveal.Col == 2 && FMath::IsNearlyEqual(Reveal.Left, RevealTime);
				float Dd, Dr, Dh;
				FusionRevealDeltas(Dd, Dr, Dh);
				bDeltas = FMath::IsNearlyEqual(Dd, PrismData::PaperDps(Res) - PrismData::PaperDps(Old), 0.01f)
					&& FMath::IsNearlyEqual(Dh, PrismData::Unit(Res).HP - PrismData::Unit(Old).HP, 0.01f);
				Phase = EPhase::Playing; bPaused = false; bHelp = false; bGraphics = false;
				bBook = true;   // under the Codex the card is neither drawn nor clickable
				bUnderBook = !FusionRevealRect().bIsValid;
				bBook = false;
				const FBox2D Card = FusionRevealRect();
				bRect = Card.bIsValid;
				if (bRect) { HandleClick(Card.GetCenter()); bCloses = Reveal.Left <= 0.f; }
				// no view to project into: the click path was not run, so the step does not pass
			}
			Phase = WasPhase; bPaused = WasPaused; bHelp = WasHelp; bGraphics = WasGfx; bAutomated = WasAuto; bBook = WasBook;
			Discovered = WasDisc; TriadDiscovered = WasTriad; NewlyDiscovered = WasNewly; DiscoverFlash = WasDiscFlash;
			FlashAmt = WasFlashAmt; FlashColor = WasFlashColor; ShakeAmt = WasShakeAmt; Reveal = WasReveal; LastFusionTier = WasTier;
			FusionDipLeft = 0.f;
			WipeBoard();
			FStep S; S.Name = TEXT("fusion_reveal_card");
			S.bPassed = Idx >= 0 && bOpens && bDeltas && bUnderBook && bRect && bCloses;
			S.Detail = FString::Printf(TEXT("recipe %d opens the card with result, replaced unit, cell and %.1fs %s; DPS and HP gains match the unit table %s; hidden and unclickable under the Codex %s; click on the card closes it %s (card on screen: %s)"),
				Idx, RevealTime, bOpens ? TEXT("ok") : TEXT("NO"), bDeltas ? TEXT("ok") : TEXT("NO"), bUnderBook ? TEXT("ok") : TEXT("NO"), bCloses ? TEXT("ok") : TEXT("NO"), bRect ? TEXT("yes") : TEXT("no view"));
			TestSteps.Add(S);
		}
		{
			// Comfort options: a test run starts on the defaults; each mode scales text, shake and flashes as
			// labelled; the Comfort tab and its pills work by click and keep the panel open
			const int32 WasText = TextSizeIdx, WasShake = ShakeMode, WasFlash = FlashMode, WasTab = OptionsTab;
			const bool WasSafe = bColourSafe, WasGfx = bGraphics;
			const float WasFlashAmt = FlashAmt;
			const FLinearColor WasFlashColor = FlashColor;
			const bool bDefaults = TextSizeIdx == 0 && ShakeMode == 0 && FlashMode == 0 && !bColourSafe
				&& TextScale() == 1.f && ShakeScale() == 1.f && FlashScale() == 1.f;
			bool bScales = true;
			const float WantText[3] = { 1.f, 1.15f, 1.3f }, WantDim[3] = { 1.f, 0.4f, 0.f };
			for (int32 M = 0; M < 3; ++M)
			{
				TextSizeIdx = M; ShakeMode = M; FlashMode = M;
				bScales = bScales && FMath::IsNearlyEqual(TextScale(), WantText[M]) && FMath::IsNearlyEqual(ShakeScale(), WantDim[M])
					&& FMath::IsNearlyEqual(FlashScale(), WantDim[M]);
			}
			FlashAmt = 0.f; FlashMode = 2; ScreenFlash(FLinearColor::White, 0.5f);
			const bool bFlashOff = FlashAmt == 0.f;
			FlashAmt = 0.f; FlashMode = 1; ScreenFlash(FLinearColor::White, 0.5f);
			const bool bFlashSoft = FMath::IsNearlyEqual(FlashAmt, 0.2f);
			TextSizeIdx = 0; ShakeMode = 0; FlashMode = 0;
			bGraphics = true; OptionsTab = 0;
			HandleClick(OptionsTabRect(1).GetCenter());
			const bool bTab = OptionsTab == 1 && bGraphics;
			HandleClick(ComfortOptionRect(0, 2).GetCenter());
			HandleClick(ComfortOptionRect(3, 1).GetCenter());
			const bool bPick = TextSizeIdx == 2 && bColourSafe && bGraphics;
			TextSizeIdx = WasText; ShakeMode = WasShake; FlashMode = WasFlash; OptionsTab = WasTab; bColourSafe = WasSafe; bGraphics = WasGfx;
			FlashAmt = WasFlashAmt; FlashColor = WasFlashColor;
			FStep S; S.Name = TEXT("comfort_options");
			S.bPassed = bDefaults && bScales && bFlashOff && bFlashSoft && bTab && bPick;
			S.Detail = FString::Printf(TEXT("test run on defaults %s; text 100/115/130%%, shake and flashes full/low/off %s; flashes off add none %s, soft add 40%% %s; the Comfort tab opens by click %s; pills set text size and colour-safe, panel stays open %s"),
				bDefaults ? TEXT("ok") : TEXT("NO"), bScales ? TEXT("ok") : TEXT("NO"), bFlashOff ? TEXT("ok") : TEXT("NO"), bFlashSoft ? TEXT("ok") : TEXT("NO"),
				bTab ? TEXT("ok") : TEXT("NO"), bPick ? TEXT("ok") : TEXT("NO"));
			TestSteps.Add(S);
		}
		{
			// Facet crests: three goals on every level (no card-count goal on a belt level); each is judged on the
			// run's numbers; Meta.txt carries them (old saves load empty, bad keys are dropped or clamped); a win
			// pays each new crest once and a crest milestone grows its Geode nodule
			const int32 WasFacets = Facets, WasLevel = CampaignLevel, WasAward = LastFacetAward;
			const TMap<int32, uint8> WasCr = LevelCrests;
			const TMap<int32, int32> WasLf = LevelFails;
			const FGeode WasGeode = Geode;
			const TArray<int32> WasLoadout = CampaignLoadout;
			const int32 WasFus = Fusions, WasPeak = PeakCombo, WasPeakDef = PeakDefenders, WasMaxCol = MaxDefCol, WasBreach = LanesBreached;
			const float WasRunTime = RunTime;
			bool bTable = PrismData::CrestTotal() == PrismData::Levels().Num() * PrismData::CrestsPerLevel;
			for (int32 Lv = 0; Lv < PrismData::Levels().Num(); ++Lv)
			{
				const TArray<FCrestDef>& Cd = PrismData::LevelCrests(Lv);
				bTable = bTable && Cd.Num() == PrismData::CrestsPerLevel;
				for (const FCrestDef& C : Cd) bTable = bTable && !(C.Kind == ECrest::Cards && LevelIsBelt(Lv)) && !PrismData::CrestText(C).IsEmpty();
			}
			FCrestRun Rn; Rn.Breached = 0; Rn.PeakDefenders = 8; Rn.Fusions = 1; Rn.PeakCombo = 4; Rn.RunTime = 300.f; Rn.CardsBrought = 3; Rn.MaxDefCol = 4;
			FCrestDef CNb; CNb.Kind = ECrest::NoBreach;
			FCrestDef CMd; CMd.Kind = ECrest::MaxDefenders; CMd.Value = 8;
			FCrestDef CFu; CFu.Kind = ECrest::Fusions; CFu.Value = 2;
			FCrestDef CCa; CCa.Kind = ECrest::Cards; CCa.Value = 3;
			FCrestDef CBc; CBc.Kind = ECrest::BackClear; CBc.Value = 5;
			bool bJudge = PrismData::CrestMet(CNb, Rn) && PrismData::CrestMet(CMd, Rn) && !PrismData::CrestMet(CFu, Rn)
				&& PrismData::CrestMet(CCa, Rn) && PrismData::CrestMet(CBc, Rn) && !PrismData::CrestBroken(CNb, Rn);
			FCrestRun Rb = Rn; Rb.Breached = 1; Rb.PeakDefenders = 9; Rb.CardsBrought = 0; Rb.MaxDefCol = 5;
			bJudge = bJudge && !PrismData::CrestMet(CNb, Rb) && PrismData::CrestBroken(CNb, Rb) && !PrismData::CrestMet(CMd, Rb)
				&& !PrismData::CrestMet(CCa, Rb) && !PrismData::CrestMet(CBc, Rb);
			FMeta M0; M0.Crests.Add(0, 5); M0.Crests.Add(9, 7); M0.Fails.Add(3, 2);
			FMeta M1;
			const bool bRound = PrismData::ParseMeta(PrismData::SerializeMeta(M0), M1) && M1.Crests.OrderIndependentCompareEqual(M0.Crests)
				&& M1.Fails.OrderIndependentCompareEqual(M0.Fails);
			FMeta MOld;
			const bool bOld = PrismData::ParseMeta(TEXT("version=1\nfacets=4\n"), MOld) && MOld.Crests.Num() == 0 && MOld.Fails.Num() == 0;
			FMeta MBad;
			PrismData::ParseMeta(TEXT("version=1\ncrest.-1=3\ncrest.99=3\ncrest.x=3\ncrest.2=200\nfails.1=5000\nfails.4=-3\n"), MBad);
			const bool bBadKeys = MBad.Crests.Num() == 1 && MBad.Crests.FindRef(2) == 7 && MBad.Fails.Num() == 1 && MBad.Fails.FindRef(1) == 999;
			// the award: level 0 (Untouched, Lean keep 8, Fuse 1); two crests now, the third on a later win, then none
			LevelCrests.Reset(); LevelCrests.Add(1, 7); LevelCrests.Add(2, 7);
			LevelFails.Reset(); LevelFails.Add(0, 2);
			Geode = FGeode();
			CampaignLevel = 0; CampaignLoadout = { 0, 1, 2 };
			LanesBreached = 0; PeakDefenders = 4; Fusions = 0; MaxDefCol = 3; PeakCombo = 0; RunTime = 100.f;
			Facets = 0;
			AwardCrests();
			const bool bFirstWin = LastCrestBits == 3 && LastCrestNew == 3 && LastCrestAward == 2 * PrismData::CrestFacets && Facets == 2 * PrismData::CrestFacets
				&& !LevelFails.Contains(0) && !Geode.Src.Contains(TEXT("C9"));
			// the Fuse crest is earned by a real fusion dropped through TryPlace, not a counter set by hand
			int32 FA = INDEX_NONE, FB = INDEX_NONE;
			for (const FRecipe& Rc : PrismData::Recipes())
			{
				const int32 Ia = PrismData::CardUnits().IndexOfByKey(Rc.A), Ib = PrismData::CardUnits().IndexOfByKey(Rc.B);
				if (Rc.Gate == 0 && Ia != INDEX_NONE && Ib != INDEX_NONE && Ia != Ib) { FA = Ia; FB = Ib; break; }
			}
			WipeBoard();
			CampaignLevel = 3; CampaignLoadout = { FA, FB }; Fusions = 0;   // fused on a card level, as level_goal_rules does
			bool bRealFuse = false;
			if (FA != INDEX_NONE)
			{
				PlaceUnit(0, 2, PrismData::CardUnits()[FA]);
				SelectedBelt = -1; SelectedCard = FB; Glow = 1000.f;
				if (CardCooldown.IsValidIndex(FB)) CardCooldown[FB] = 0.f;
				bRealFuse = TryPlace(0, 2) && Fusions == 1;
			}
			const int32 FusedNow = Fusions;
			WipeBoard();   // clears the run, so the level and every crest input are set back to the first win's
			CampaignLevel = 0; CampaignLoadout = { 0, 1, 2 }; Fusions = FusedNow;
			LanesBreached = 0; PeakDefenders = 4; MaxDefCol = 3; PeakCombo = 0; RunTime = 100.f;   // only the fusion count changed
			AwardCrests();
			const bool bSecondWin = bRealFuse && LastCrestNew == 4 && LastCrestAward == PrismData::CrestFacets && LevelCrests.FindRef(0) == 7 && CrestCount() == 9
				&& Geode.Src.Contains(TEXT("C9"));
			const int32 FacetsNow = Facets;
			AwardCrests();
			const bool bRepeat = LastCrestNew == 0 && LastCrestAward == 0 && Facets == FacetsNow;
			Facets = WasFacets; CampaignLevel = WasLevel; LastFacetAward = WasAward; LevelCrests = WasCr; LevelFails = WasLf; Geode = WasGeode;
			CampaignLoadout = WasLoadout; Fusions = WasFus; PeakCombo = WasPeak; PeakDefenders = WasPeakDef; MaxDefCol = WasMaxCol;
			LanesBreached = WasBreach; RunTime = WasRunTime; LastCrestBits = LastCrestNew = 0; LastCrestAward = 0;
			FStep S; S.Name = TEXT("facet_crests");
			S.bPassed = bTable && bJudge && bRound && bOld && bBadKeys && bFirstWin && bSecondWin && bRepeat;
			S.Detail = FString::Printf(TEXT("%d crests over %d levels, none counts cards on a belt %s; goals judged on the run's numbers %s; Meta.txt round trip %s, old save empty %s, bad keys dropped or clamped %s; a win pays 2 new crests %s, a later win the third and the 9-crest nodule %s, a repeat nothing %s"),
				PrismData::CrestTotal(), PrismData::Levels().Num(), bTable ? TEXT("ok") : TEXT("NO"), bJudge ? TEXT("ok") : TEXT("NO"), bRound ? TEXT("ok") : TEXT("NO"),
				bOld ? TEXT("ok") : TEXT("NO"), bBadKeys ? TEXT("ok") : TEXT("NO"), bFirstWin ? TEXT("ok") : TEXT("NO"), bSecondWin ? TEXT("ok") : TEXT("NO"), bRepeat ? TEXT("ok") : TEXT("NO"));
			TestSteps.Add(S);
		}
		{
			// recipe mastery and Codex clues: Discovered.csv v2 migrates to v3 (fused = 1 fusion) and v3 round-trips;
			// every real fusion counts; 5 fusions cut the card's cost and cooldown 10%, 15 land the result at Lv 2,
			// 40 give the lustre finish; none of it on a Daily or a fixed-rule board; a near-miss drop gives a clue
			const TArray<bool> WasDisc = Discovered, WasTriDisc = TriadDiscovered;
			const TArray<int32> WasCounts = FuseCounts, WasLoadout = CampaignLoadout;
			const TArray<uint8> WasClues = ClueLevels;
			const int32 WasNewly = NewlyDiscovered, WasClueIdx = LastClueIdx, WasCard = SelectedCard, WasBelt = SelectedBelt, WasTrial = TrialIndex;
			const float WasFlash = DiscoverFlash;
			const bool WasNoBoon = bNoBoon;
			const int32 NCodex = PrismData::CodexCount();
			// (a) the save format
			int32 K0 = -1;
			for (int32 i = 0; i < PrismData::Recipes().Num() && K0 < 0; ++i) if (!PrismData::RecipeKey(i).IsEmpty()) K0 = i;
			TArray<int32> MigC; TArray<uint8> MigL;
			PrismData::ParseCodexV3({ TEXT("#v2"), PrismData::RecipeKey(K0) }, MigC, MigL);
			const bool bMigrate = K0 >= 0 && MigC.Num() == NCodex && MigC[K0] == 1 && MigL.IsValidIndex(K0) && MigL[K0] == 0;
			TArray<int32> RtC; RtC.Init(0, NCodex);
			TArray<uint8> RtL; RtL.Init(0, NCodex);
			RtC[K0] = 17; if (NCodex > 1) { RtL[NCodex - 1] = 1; }
			const FString V3 = PrismData::SerializeCodexV3(RtC, RtL);
			TArray<FString> V3Lines; V3.ParseIntoArrayLines(V3Lines);
			TArray<int32> BackC; TArray<uint8> BackL;
			PrismData::ParseCodexV3(V3Lines, BackC, BackL);
			const bool bRound = BackC == RtC && BackL == RtL && V3.StartsWith(TEXT("#v3")) && PrismData::DiscoveredFileOk(V3)
				&& !PrismData::DiscoveredFileOk(V3.LeftChop(5)) && PrismData::DiscoveredFileOk(TEXT("#v2\n") + PrismData::RecipeKey(K0) + TEXT("\n"))
				&& !PrismData::DiscoveredFileOk(TEXT(""));
			// (b) - (d) real fusions dropped through TryPlace, on an ungated recipe whose card costs at least 10
			int32 QR = -1, QA = INDEX_NONE, QB = INDEX_NONE;
			for (int32 i = 0; i < PrismData::Recipes().Num() && QR < 0; ++i)
			{
				const FRecipe& Rc = PrismData::Recipes()[i];
				const int32 Ia = PrismData::CardUnits().IndexOfByKey(Rc.A), Ib = PrismData::CardUnits().IndexOfByKey(Rc.B);
				if (Rc.Gate == 0 && Ia != INDEX_NONE && Ib != INDEX_NONE && Ia != Ib && PrismData::Unit(Rc.B).Cost >= 10) { QR = i; QA = Ia; QB = Ib; }
			}
			struct FFuseOut { bool bOk = false; float Spent = 0.f, Cd = 0.f; int32 Level = 0; bool bLustre = false; int32 CountAfter = 0; };
			bMasteryProbe = true;   // a test run normally keeps mastery off; the probe lets this step see it
			auto FuseOnce = [&](int32 Count, bool bDaily) -> FFuseOut
			{
				FFuseOut O;
				if (QR < 0) return O;
				WipeBoard();
				CampaignLevel = 3; CampaignLoadout = { QA, QB }; Fusions = 0; bDailyRun = bDaily; bNoBoon = false;
				FuseCounts.Init(0, NCodex); FuseCounts[QR] = Count;
				PlaceUnit(1, 2, PrismData::CardUnits()[QA]);
				SelectedBelt = -1; SelectedCard = QB; Glow = 1000.f;
				if (CardCooldown.IsValidIndex(QB)) CardCooldown[QB] = 0.f;
				O.bOk = TryPlace(1, 2) && Fusions == 1 && Grid[1][2].Type == PrismData::Recipes()[QR].Result;
				O.Spent = 1000.f - Glow;
				O.Cd = CardCooldown.IsValidIndex(QB) ? CardCooldown[QB] : -1.f;
				O.Level = Grid[1][2].Level; O.bLustre = Grid[1][2].bPolished; O.CountAfter = FuseCounts[QR];
				return O;
			};
			const FFuseOut F0 = FuseOnce(0, false), F4 = FuseOnce(4, false), F5 = FuseOnce(5, false), F14 = FuseOnce(14, false), F15 = FuseOnce(15, false), F40 = FuseOnce(40, false);
			const FFuseOut D40 = FuseOnce(40, true);
			const int32 QCost = QR >= 0 ? PrismData::Unit(PrismData::Recipes()[QR].B).Cost : 0;
			const float QCd = QR >= 0 ? PrismData::Unit(PrismData::Recipes()[QR].B).Cooldown : 0.f;
			const bool bCounts = F0.bOk && F0.CountAfter == 1 && F14.CountAfter == 15 && F40.CountAfter == 41;
			const bool bTier1 = F4.bOk && F5.bOk && F4.Spent == float(QCost) && F5.Spent == float(QCost - (QCost + 9) / 10)
				&& FMath::IsNearlyEqual(F4.Cd, QCd) && FMath::IsNearlyEqual(F5.Cd, QCd * 0.9f);
			const bool bTier2 = F14.bOk && F15.bOk && F14.Level == 1 && F15.Level >= 2 && !F15.bLustre && F40.bLustre;
			// a Daily run fuses at full price, at Lv 1, unpolished; a riddle, a trial and Boss Rush never apply mastery
			WipeBoard();
			Mode = EMode::Trial; TrialIndex = 0; const bool bOffTrial = !MasteryApplies();
			Mode = EMode::Puzzle; const bool bOffPuzzle = !MasteryApplies();
			Mode = EMode::BossRush; const bool bOffRush = !MasteryApplies();
			Mode = EMode::Standard; const bool bOnStd = MasteryApplies();
			bMasteryProbe = false; const bool bOffTest = !MasteryApplies();
			const bool bExcluded = D40.bOk && D40.Spent == float(QCost) && D40.Level == 1 && !D40.bLustre && FMath::IsNearlyEqual(D40.Cd, QCd)
				&& bOffTrial && bOffPuzzle && bOffRush && bOnStd && bOffTest;
			// (e) a near-miss drop: two card units with no recipe between them, one of them an ingredient of a gated entry
			int32 XA = INDEX_NONE, XB = INDEX_NONE;
			for (int32 g = 0; g < NCodex && XA == INDEX_NONE; ++g)
			{
				if (PrismData::CodexGate(g) == 0 || g >= PrismData::Recipes().Num()) continue;
				const int32 Ia = PrismData::CardUnits().IndexOfByKey(PrismData::Recipes()[g].A);
				if (Ia == INDEX_NONE) continue;
				for (int32 j = 0; j < PrismData::CardUnits().Num(); ++j)
				{
					int32 Rj = -1;
					if (j != Ia && PrismData::ResolveCardDrop(PrismData::CardUnits()[Ia], 1, PrismData::CardUnits()[j], false, Rj) == EDrop::NoRecipe) { XA = Ia; XB = j; break; }
				}
			}
			WipeBoard();
			for (int32 i = 0; i < Discovered.Num(); ++i) if (PrismData::CodexGate(i) != 0) Discovered[i] = false;
			for (int32 t = 0; t < TriadDiscovered.Num(); ++t) if (PrismData::CodexGate(PrismData::Recipes().Num() + t) != 0) TriadDiscovered[t] = false;
			ClueLevels.Init(0, NCodex); LastClueIdx = -1;
			bool bClue = false, bClue2 = false;
			FString ClueWhat = TEXT("none");
			if (XA != INDEX_NONE)
			{
				CampaignLevel = 3; CampaignLoadout = { XA, XB };
				PlaceUnit(2, 3, PrismData::CardUnits()[XA]);
				SelectedBelt = -1; SelectedCard = XB; Glow = 1000.f;
				if (CardCooldown.IsValidIndex(XB)) CardCooldown[XB] = 0.f;
				const bool bRefused = !TryPlace(2, 3) && Glow == 1000.f && Grid[2][3].Type == PrismData::CardUnits()[XA];
				bClue = bRefused && LastClueIdx >= 0 && ClueOf(LastClueIdx) == 1 && IsHiddenEntry(LastClueIdx);
				const int32 First = LastClueIdx;
				SelectedCard = XB;
				TryPlace(2, 3);   // the same near miss again: the next clue (the result) for the same entry
				bClue2 = bClue && LastClueIdx == First && ClueOf(First) == PrismData::MaxClue;
				ClueWhat = FString::Printf(TEXT("%s + %s -> entry %d clue %d"), *PrismData::Unit(PrismData::CardUnits()[XA]).Name,
					*PrismData::Unit(PrismData::CardUnits()[XB]).Name, First, First >= 0 ? ClueOf(First) : -1);
			}
			WipeBoard();
			Discovered = WasDisc; TriadDiscovered = WasTriDisc; FuseCounts = WasCounts; ClueLevels = WasClues; CampaignLoadout = WasLoadout;
			NewlyDiscovered = WasNewly; DiscoverFlash = WasFlash; LastClueIdx = WasClueIdx; SelectedCard = WasCard; SelectedBelt = WasBelt;
			TrialIndex = WasTrial; bNoBoon = WasNoBoon; bMasteryProbe = false;
			FStep S; S.Name = TEXT("codex_mastery");
			S.bPassed = bMigrate && bRound && QR >= 0 && bCounts && bTier1 && bTier2 && bExcluded && bClue && bClue2;
			S.Detail = FString::Printf(TEXT("v2 -> v3 migration %s, v3 round trip with end marker %s; recipe %d (card cost %d): fusions counted %s; spent %.0f at 4 fusions, %.0f at 5, cooldown %.1f -> %.1f %s; Lv %d at 14, Lv %d at 15, lustre at 40 %s; Daily spent %.0f Lv %d, trial / riddle / Boss Rush / test run off %s; near miss %s %s, again %s"),
				bMigrate ? TEXT("ok") : TEXT("NO"), bRound ? TEXT("ok") : TEXT("NO"), QR, QCost, bCounts ? TEXT("ok") : TEXT("NO"),
				F4.Spent, F5.Spent, F4.Cd, F5.Cd, bTier1 ? TEXT("ok") : TEXT("NO"), F14.Level, F15.Level, bTier2 ? TEXT("ok") : TEXT("NO"),
				D40.Spent, D40.Level, bExcluded ? TEXT("ok") : TEXT("NO"), *ClueWhat, bClue ? TEXT("ok") : TEXT("NO"), bClue2 ? TEXT("ok") : TEXT("NO"));
			TestSteps.Add(S);
		}
		{
			// Defeat debrief: a campaign loss counts toward the level's retry offer; two losses offer the boon,
			// whose click restarts the level with +100 Glow and withholds the new Mark; the end buttons sit lower
			// for the debrief; the field's high-water marks feed the crests; each common foe names a counter card
			const TMap<int32, uint8> WasMarks2 = LevelMarks, WasCr = LevelCrests;
			const TMap<int32, int32> WasLf = LevelFails;
			const int32 WasCleared = CampaignCleared, WasFacets = Facets, WasAward = LastFacetAward, WasPick = CampaignPick, WasTotal = TotalWaves;
			const FGeode WasGeode = Geode;
			const uint32 WasMask = PrismData::P4Mask();
			const bool bWasCamp = bCampaign, bWasHelp = bHelp, bWasScores = bScores, bWasGfx = bGraphics;
			const TArray<int32> WasLoadout = CampaignLoadout;
			int32 WasCharges[3]; for (int32 k = 0; k < 3; ++k) WasCharges[k] = ItemCharges[k];
			bHelp = false; bScores = false; bGraphics = false;
			WipeBoard();
			CampaignLevel = 0; LevelFails.Reset();
			RecordCampaignLoss();
			Phase = EPhase::Lost;
			const bool bOne = LevelFails.FindRef(0) == 1 && !BoonOffered();
			RecordCampaignLoss();
			const bool bTwo = LevelFails.FindRef(0) == 2 && BoonOffered();
			const TArray<int32> Ctr = PrismData::FoeCounters(EEnemy::Drifter);
			const bool bCounter = Ctr.Contains(11);
			const float CampY = MenuButtonRect(1).Min.Y;
			CampaignLevel = -1;
			const float PlainY = MenuButtonRect(1).Min.Y;
			const bool bLower = FMath::IsNearlyEqual(CampY - PlainY, 76.f * UiScale(), 0.5f);
			// the field's high-water marks on a campaign board
			WipeBoard();
			CampaignLevel = 0; TotalWaves = 99;
			PlaceUnit(2, 6, EUnit::Spitter);
			Simulate(0.01f);
			const bool bTrack = PeakDefenders == 1 && MaxDefCol == 6;
			// the end screen: a plain restart has no boon; the boon button restarts with +100 Glow
			WipeBoard();
			CampaignLevel = 0; CampaignLoadout = { 0, 1, 2 }; LevelFails.Reset(); LevelFails.Add(0, 2);
			Phase = EPhase::Lost;
			HandleClick(MenuButtonRect(1).GetCenter());
			const float G0 = Glow;
			const bool bPlain = Phase == EPhase::Playing && CampaignLevel == 0 && !bRetryBoon;
			Phase = EPhase::Lost;
			HandleClick(MenuButtonRect(3).GetCenter());
			const bool bBoonRun = Phase == EPhase::Playing && CampaignLevel == 0 && bRetryBoon && FMath::IsNearlyEqual(Glow, G0 + (float)RetryBoonGlow);
			// a win on the boon run clears the level but adds no Mark
			CampaignCleared = PrismData::Levels().Num(); LevelMarks.Remove(0);
			CompleteLevel();
			const bool bNoMark = !LevelMarks.Contains(0);
			// the end-of-run wiring itself (TickJuice's phase change): a campaign loss counts a fail, a win
			// awards the crests (clearing the fail count) and completes the level
			bool bJuiceLoss = false, bJuiceWin = false;
			{
				const EPhase WasJPhase = Phase, WasJLast = LastPhase;
				const bool WasJBoon = bRetryBoon;
				const float WasJFlash = FlashAmt, WasJShake = ShakeAmt;
				const FLinearColor WasJFlashColor = FlashColor;
				WipeBoard();
				CampaignLevel = 0; bRetryBoon = false; LevelFails.Reset(); LevelFails.Add(0, 1);
				CampaignCleared = 0; LevelMarks.Remove(0);
				Phase = EPhase::Playing; LastPhase = EPhase::Playing;
				Phase = EPhase::Lost; TickJuice(0.f);
				bJuiceLoss = LevelFails.FindRef(0) == 2 && LastPhase == EPhase::Lost;
				Phase = EPhase::Playing; LastPhase = EPhase::Playing;
				Phase = EPhase::Won; TickJuice(0.f);
				bJuiceWin = !LevelFails.Contains(0) && CampaignCleared >= 1 && LevelMarks.Contains(0) && LastPhase == EPhase::Won;
				Phase = WasJPhase; LastPhase = WasJLast; bRetryBoon = WasJBoon;
				FlashAmt = WasJFlash; ShakeAmt = WasJShake; FlashColor = WasJFlashColor;
			}
			LevelMarks = WasMarks2; LevelCrests = WasCr; LevelFails = WasLf; CampaignCleared = WasCleared; Facets = WasFacets; LastFacetAward = WasAward;
			Geode = WasGeode; PrismData::SetP4Mask(WasMask); bCampaign = bWasCamp; CampaignPick = WasPick; CampaignLoadout = WasLoadout;
			bHelp = bWasHelp; bScores = bWasScores; bGraphics = bWasGfx;
			for (int32 k = 0; k < 3; ++k) ItemCharges[k] = WasCharges[k];
			WipeBoard();
			TotalWaves = WasTotal;
			FStep S; S.Name = TEXT("defeat_debrief");
			S.bPassed = bOne && bTwo && bCounter && bLower && bTrack && bPlain && bBoonRun && bNoMark && bJuiceLoss && bJuiceWin;
			S.Detail = FString::Printf(TEXT("one loss, no boon %s; two losses offer it %s; Drifter names Tethervine %s; end buttons sit 76 lower for the debrief %s; defender peak and furthest column tracked %s; plain restart has no boon %s; boon restart +%d Glow %s; its win adds no Mark %s; a run's end counts the loss %s and the win clears it and completes the level %s"),
				bOne ? TEXT("ok") : TEXT("NO"), bTwo ? TEXT("ok") : TEXT("NO"), bCounter ? TEXT("ok") : TEXT("NO"), bLower ? TEXT("ok") : TEXT("NO"),
				bTrack ? TEXT("ok") : TEXT("NO"), bPlain ? TEXT("ok") : TEXT("NO"), RetryBoonGlow, bBoonRun ? TEXT("ok") : TEXT("NO"), bNoMark ? TEXT("ok") : TEXT("NO"),
				bJuiceLoss ? TEXT("ok") : TEXT("NO"), bJuiceWin ? TEXT("ok") : TEXT("NO"));
			TestSteps.Add(S);
		}
		{
			// the First Light guide: a test run never starts it unasked; a replay arms it on level 0, the first wave
			// waits for it, each step waits for the thing it asks (Glowbud, mote, Spitter in the marked lane, Twin
			// Spitter fusion), the side cards wait behind it, the pylon talk comes when a foe crosses mid-field, and a
			// skip ends it and marks the guide done (Meta.txt stays unwritten in a test run)
			const bool WasTut = bTutorialDone, WasReplay = bCoachReplay, WasAuto = bAutomated;
			const TArray<int32> WasLoadout = CampaignLoadout;
			const int32 WasLevel = CampaignLevel;
			const TArray<bool> WasDisc = Discovered, WasTriad = TriadDiscovered;
			const int32 WasNewly = NewlyDiscovered, WasTier = LastFusionTier;
			const float WasDiscFlash = DiscoverFlash, WasFlashAmt = FlashAmt, WasShakeAmt = ShakeAmt;
			const FLinearColor WasFlashColor = FlashColor;
			const FFusionReveal WasReveal = Reveal;
			WipeBoard();
			bCoachReplay = false;
			const bool bNotUnasked = !CoachWanted(0) && !TitleGuideHint();
			bCoachReplay = true; CampaignLoadout = { 0, 1 };
			StartLevel(0);
			const bool bArmed = Phase == EPhase::Playing && CampaignLevel == 0 && CoachStep == 0 && CoachRow >= 0 && CoachRow < Rows;
			const int32 TutLane = FMath::Clamp(CoachRow, 0, Rows - 1);
			// the first wave is held while a step is open
			WaveTimer = 0.05f; bAutomated = false;
			TickWaves(1.f);
			bAutomated = WasAuto;
			const bool bHeld = Wave == 0;
			// a side card does not count down behind the guide
			FoeCallouts = { EEnemy::Murkling }; FoeCalloutLeft = 1.f; FoeCalloutAge = 0.f;
			TickFoeCallouts(0.5f);
			const bool bCardWaits = FMath::IsNearlyEqual(FoeCalloutLeft, 1.f) && CoachHoldsCallouts();
			FoeCallouts.Reset(); FoeCalloutLeft = 0.f;
			// step 0 -> 1: a Glowbud; 1 -> 2: a mote caught; 2 -> 3: a Spitter in the lane; 3 -> 4: the Twin Spitter fusion
			Glow = 1000.f;
			SelectedCard = -1; HandleKeyCard(0); TryPlace(TutLane, 0);
			TickCoach(0.1f);
			const bool bStep1 = CoachStep == 1;
			SpawnMote(CellCenter(TutLane, 3, 40.f), 25, false);
			if (Motes.Num() > 0) CollectMote(Motes.Last());
			TickCoach(0.1f);
			const bool bStep2 = CoachStep == 2;
			SelectedCard = -1; HandleKeyCard(1); TryPlace(TutLane, 1);
			TickCoach(0.1f);
			const bool bStep3 = CoachStep == 3 && CoachRow == TutLane;
			CardCooldown[1] = 0.f; Glow = 1000.f;
			SelectedCard = -1; HandleKeyCard(1); TryPlace(TutLane, 1);
			const bool bTwin = Grid[TutLane][1].Type == EUnit::TwinSpitter;
			TickCoach(0.1f);
			const bool bStep4 = CoachStep == 4 && !bCoachPylon && !CoachHoldsWaves();
			// the pylon talk waits for a foe past mid-field
			SpawnEnemy(EEnemy::Murkling, TutLane, FieldCols * 0.4f);
			TickCoach(0.1f);
			const bool bPylonTalk = bCoachPylon && CoachHoldsCallouts() && !CoachText(4).IsEmpty();
			SkipCoach();
			const bool bSkipped = CoachStep == -1 && bTutorialDone && !bCoachReplay && !CoachWanted(0);
			bTutorialDone = WasTut; bCoachReplay = WasReplay; bAutomated = WasAuto; CampaignLoadout = WasLoadout;
			Discovered = WasDisc; TriadDiscovered = WasTriad; NewlyDiscovered = WasNewly; LastFusionTier = WasTier;
			DiscoverFlash = WasDiscFlash; FlashAmt = WasFlashAmt; FlashColor = WasFlashColor; ShakeAmt = WasShakeAmt; Reveal = WasReveal;
			FusionDipLeft = 0.f;
			WipeBoard();
			CampaignLevel = WasLevel;
			FStep S; S.Name = TEXT("tutorial_flow");
			S.bPassed = bNotUnasked && bArmed && bHeld && bCardWaits && bStep1 && bStep2 && bStep3 && bTwin && bStep4 && bPylonTalk && bSkipped;
			S.Detail = FString::Printf(TEXT("test run gets no guide unasked %s; replay arms it on First Light lane %d %s; first wave held %s; side card waits %s; Glowbud %s, mote %s, Spitter in lane %s, Twin Spitter fused %s and advanced %s; pylon talk at mid-field %s; skip ends and marks it done %s"),
				bNotUnasked ? TEXT("ok") : TEXT("NO"), TutLane, bArmed ? TEXT("ok") : TEXT("NO"), bHeld ? TEXT("ok") : TEXT("NO"), bCardWaits ? TEXT("ok") : TEXT("NO"),
				bStep1 ? TEXT("ok") : TEXT("NO"), bStep2 ? TEXT("ok") : TEXT("NO"), bStep3 ? TEXT("ok") : TEXT("NO"), bTwin ? TEXT("ok") : TEXT("NO"),
				bStep4 ? TEXT("ok") : TEXT("NO"), bPylonTalk ? TEXT("ok") : TEXT("NO"), bSkipped ? TEXT("ok") : TEXT("NO"));
			TestSteps.Add(S);
		}
		{
			// triads through the real placement path (TryPlace): a column triad (catalyst above, then below), a new lane
			// hybrid, a triad route to an ultimate that charges the fee, and a catalyst on the wrong side that does not fuse
			const uint32 WasMask = PrismData::P4Mask();
			const TArray<bool> WasDisc = Discovered, WasTriad = TriadDiscovered;
			const int32 WasNewly = NewlyDiscovered, WasClueIdx = LastClueIdx;
			const TArray<int32> WasCounts = FuseCounts;
			const TArray<uint8> WasClues = ClueLevels;
			const float WasDiscFlash = DiscoverFlash, WasFlashAmt = FlashAmt, WasShakeAmt = ShakeAmt;
			const FLinearColor WasFlashColor = FlashColor;
			const FFusionReveal WasReveal = Reveal;
			const int32 WasTier = LastFusionTier;
			const TArray<int32> WasLoadout = CampaignLoadout;
			const int32 WasCard = SelectedCard;
			auto CardOf = [](EUnit U) { return PrismData::CardUnits().IndexOfByKey(U); };
			// drop card U on (R, C) as a real click would, from a fresh card level; true when the drop went through
			auto DropCard = [&](int32 R, int32 C, EUnit U, float GlowNow)
			{
				const int32 Ci = CardOf(U);
				if (Ci == INDEX_NONE) return false;
				CampaignLoadout = { Ci };
				SelectedBelt = -1; SelectedCard = Ci; Glow = GlowNow;
				if (CardCooldown.IsValidIndex(Ci)) CardCooldown[Ci] = 0.f;
				return TryPlace(R, C);
			};
			auto Fresh = [&]()
			{
				WipeBoard();
				CampaignLevel = 3;
				PrismData::SetP4Mask(0xFF);
			};
			const TCHAR* Ok[2] = { TEXT("NO"), TEXT("ok") };
			{
				// triad_column_fuse: Rime Prism with a Basalt Block above it, Cinderpod dropped on it -> Scaldcrag; then
				// Spark Trap with a Gulpvine below it, Mistcap dropped on it -> Arcthistle. Each catalyst is used up.
				Fresh();
				PlaceUnit(2, 3, EUnit::Rime); PlaceUnit(1, 3, EUnit::Basalt);
				int32 Cr = -1, Cc = -1;
				const int32 Tri = TriadAt(2, 3, EUnit::Cinderpod, Cr, Cc);
				const bool bFound = PrismData::Triads().IsValidIndex(Tri) && PrismData::Triads()[Tri].Shape == ETriadShape::Column && Cr == 1 && Cc == 3;
				const int32 F0 = Fusions;
				const bool bUp = DropCard(2, 3, EUnit::Cinderpod, 1000.f) && Grid[2][3].Type == EUnit::Scaldcrag && Grid[1][3].Type == EUnit::None && Fusions == F0 + 1;
				PlaceUnit(1, 5, EUnit::Spark); PlaceUnit(2, 5, EUnit::Gulpvine);
				const bool bDown = DropCard(1, 5, EUnit::Mistcap, 1000.f) && Grid[1][5].Type == EUnit::Arcthistle && Grid[2][5].Type == EUnit::None;
				const bool bTier = PrismData::Tier(EUnit::Scaldcrag) == 2 && PrismData::Tier(EUnit::Arcthistle) == 2;
				FStep S; S.Name = TEXT("triad_column_fuse");
				S.bPassed = bFound && bUp && bDown && bTier;
				S.Detail = FString::Printf(TEXT("TriadAt finds the column triad with the catalyst at (%d,%d) %s; Cinderpod on Rime Prism under a Basalt Block -> %s %s; Mistcap on Spark Trap over a Gulpvine -> %s %s; both tier 2 %s"),
					Cr, Cc, Ok[bFound], *PrismData::Unit(Grid[2][3].Type).Name, Ok[bUp], *PrismData::Unit(Grid[1][5].Type).Name, Ok[bDown], Ok[bTier]);
				TestSteps.Add(S);
			}
			{
				// triad_lane_hybrid: Glowbud with a Slamstone to its right, Flare Bloom dropped on it -> Sunforge
				Fresh();
				PlaceUnit(1, 3, EUnit::Glowbud); PlaceUnit(1, 4, EUnit::Slamstone);
				const bool bFused = DropCard(1, 3, EUnit::Flare, 1000.f) && Grid[1][3].Type == EUnit::Sunforge && Grid[1][4].Type == EUnit::None;
				const FUnitDef& Sf = PrismData::Unit(EUnit::Sunforge);
				const bool bKit = Sf.GlowInterval > 0.f && Sf.SlamDamage > 0.f && PrismData::Tier(EUnit::Sunforge) == 2;
				FStep S; S.Name = TEXT("triad_lane_hybrid");
				S.bPassed = bFused && bKit;
				S.Detail = FString::Printf(TEXT("Flare Bloom on Glowbud beside a Slamstone -> %s, catalyst used up %s; Sunforge glows and slams at tier 2 %s"),
					*PrismData::Unit(Grid[1][3].Type).Name, Ok[bFused], Ok[bKit]);
				TestSteps.Add(S);
			}
			{
				// triad_ultimate_route: Slam Keep with a Thornwall beside it, Basalt Block dropped on it -> Quakespire, paying
				// the card and the ultimate's fusion fee; the route stays shut until gate 5 (the Day 18 clear) is open
				Fresh();
				PlaceUnit(3, 3, EUnit::SlamKeep); PlaceUnit(3, 2, EUnit::Thornwall);
				int32 Cr = -1, Cc = -1;
				PrismData::SetP4Mask(0xFF & ~0x10u);
				const bool bShut = TriadAt(3, 3, EUnit::Basalt, Cr, Cc) < 0;
				PrismData::SetP4Mask(0xFF);
				const int32 Fee = int32(PrismData::Unit(EUnit::Quakespire).Cost);
				const int32 Card = int32(PrismData::Unit(EUnit::Basalt).Cost);
				// one glow short of card + fee is refused and leaves the board as it was
				const bool bShort = !DropCard(3, 3, EUnit::Basalt, float(Card + Fee - 1)) && Grid[3][3].Type == EUnit::SlamKeep && Grid[3][2].Type == EUnit::Thornwall;
				const bool bFused = DropCard(3, 3, EUnit::Basalt, 1000.f) && Grid[3][3].Type == EUnit::Quakespire && Grid[3][2].Type == EUnit::None;
				const int32 Paid = 1000 - FMath::RoundToInt(Glow);
				const bool bPaid = Paid == Card + Fee;
				FStep S; S.Name = TEXT("triad_ultimate_route");
				S.bPassed = bShut && bShort && bFused && bPaid && PrismData::Tier(EUnit::Quakespire) == 3;
				S.Detail = FString::Printf(TEXT("route shut before gate 5 %s; refused 1 glow short %s; Basalt Block on Slam Keep beside a Thornwall -> %s %s; paid %d (card %d + fee %d) %s"),
					Ok[bShut], Ok[bShort], *PrismData::Unit(Grid[3][3].Type).Name, Ok[bFused], Paid, Card, Fee, Ok[bPaid]);
				TestSteps.Add(S);
			}
			{
				// triad_wrong_direction: a column triad's catalyst beside the target, and a lane triad's above it, do not fuse
				Fresh();
				PlaceUnit(2, 3, EUnit::Rime); PlaceUnit(2, 2, EUnit::Basalt);
				int32 Cr = -1, Cc = -1;
				const bool bColNone = TriadAt(2, 3, EUnit::Cinderpod, Cr, Cc) < 0;
				const bool bColKept = !DropCard(2, 3, EUnit::Cinderpod, 1000.f) && Grid[2][3].Type == EUnit::Rime && Grid[2][2].Type == EUnit::Basalt;
				PlaceUnit(4, 6, EUnit::Glowbud); PlaceUnit(3, 6, EUnit::Slamstone);
				const bool bLaneNone = TriadAt(4, 6, EUnit::Flare, Cr, Cc) < 0;
				const bool bLaneKept = !DropCard(4, 6, EUnit::Flare, 1000.f) && Grid[4][6].Type == EUnit::Glowbud && Grid[3][6].Type == EUnit::Slamstone;
				FStep S; S.Name = TEXT("triad_wrong_direction");
				S.bPassed = bColNone && bColKept && bLaneNone && bLaneKept;
				S.Detail = FString::Printf(TEXT("Basalt Block beside Rime Prism: no column triad %s, Cinderpod refused and both kept %s; Slamstone above Glowbud: no lane triad %s, Flare Bloom refused and both kept %s"),
					Ok[bColNone], Ok[bColKept], Ok[bLaneNone], Ok[bLaneKept]);
				TestSteps.Add(S);
			}
			PrismData::SetP4Mask(WasMask);
			Discovered = WasDisc; TriadDiscovered = WasTriad; NewlyDiscovered = WasNewly; DiscoverFlash = WasDiscFlash;
			FlashAmt = WasFlashAmt; FlashColor = WasFlashColor; ShakeAmt = WasShakeAmt; Reveal = WasReveal; LastFusionTier = WasTier;
			FuseCounts = WasCounts; ClueLevels = WasClues; LastClueIdx = WasClueIdx;
			FusionDipLeft = 0.f;
			WipeBoard();
			CampaignLoadout = WasLoadout; SelectedCard = WasCard;
		}
		ClearRun();
		Rng = SavedRng;
		BossRng = SavedBossRng;
		BeltRng = SavedBeltRng;
	}
	{
		// the Codex's cost line: a card costs its own price; a fusion costs its ingredients plus any fusion fee,
		// and the line's parts always add up to the total it prints
		FString Bad;
		for (EUnit U : PrismData::CardUnits())
			if (PrismData::EffectiveCost(U) != PrismData::Unit(U).Cost) Bad += FString::Printf(TEXT(" card:%s"), *PrismData::Unit(U).Name);
		const int32 NumEntries = PrismData::Recipes().Num() + PrismData::Triads().Num();
		int32 Checked = 0;
		for (int32 k = 0; k < NumEntries; ++k)
		{
			int32 A, B, Cat, Fee;
			const int32 Total = PrismData::CodexEffectiveCost(k, A, B, Cat, Fee);
			if (Total != A + B + Cat + Fee || A <= 0 || B <= 0) Bad += FString::Printf(TEXT(" entry:%d"), k);
			++Checked;
		}
		const int32 Twin = PrismData::EffectiveCost(EUnit::TwinSpitter);
		const int32 Want = 2 * PrismData::Unit(EUnit::Spitter).Cost;
		FStep S; S.Name = TEXT("codex_effective_cost");
		S.bPassed = Bad.IsEmpty() && Checked > 0 && Twin == Want;
		S.Detail = FString::Printf(TEXT("%d codex entries add up (bad:%s); Twin Spitter costs %d (two Spitters = %d)"),
			Checked, Bad.IsEmpty() ? TEXT(" none") : *Bad, Twin, Want);
		TestSteps.Add(S);
	}
	{
		// the centre stack: a banner, a boss shout and an interrupt flash raised in the same frame
		// are laid out by ReserveCenter and never draw on top of each other
		int32 Hits = 0;
		for (int32 a = 0; a < TestCenterRects.Num(); ++a)
			for (int32 b = a + 1; b < TestCenterRects.Num(); ++b)
			{
				const FBox2D& P = TestCenterRects[a];
				const FBox2D& Q = TestCenterRects[b];
				if (P.Min.X < Q.Max.X && Q.Min.X < P.Max.X && P.Min.Y < Q.Max.Y && Q.Min.Y < P.Max.Y) ++Hits;
			}
		FString Rects;
		for (const FBox2D& R : TestCenterRects) Rects += FString::Printf(TEXT(" [y %.0f-%.0f]"), R.Min.Y, R.Max.Y);
		FStep S; S.Name = TEXT("center_no_overlap");
		S.bPassed = bCenterProbe && TestCenterRects.Num() >= 2 && Hits == 0;
		S.Detail = FString::Printf(TEXT("%d centre element(s) drawn together:%s; overlapping pairs %d"), TestCenterRects.Num(), *Rects, Hits);
		TestSteps.Add(S);
	}

	{
		// Trials data: twelve challenges and six curios, each with its own id and a name and blurb in the game's own words
		const TArray<FTrialDef>& All = PrismData::Trials();
		static const TCHAR* Banned[] = { TEXT("zombie"), TEXT("zombies"), TEXT("plant"), TEXT("plants"), TEXT("sun"), TEXT("pea"), TEXT("peashooter"), // provenance:allow
			TEXT("wallnut"), TEXT("dave"), TEXT("brain"), TEXT("brains"), TEXT("lawn"), TEXT("shroom"), TEXT("crazy"), TEXT("garden") }; // provenance:allow
		int32 NChal = 0, NCurio = 0;
		TSet<FString> Ids;
		FString Bad;
		for (const FTrialDef& Tr : All)
		{
			if (Tr.Kind == ETrialKind::Challenge) ++NChal; else ++NCurio;
			if (Tr.Id.IsEmpty() || Ids.Contains(Tr.Id)) Bad += FString::Printf(TEXT(" dup-id:%s"), *Tr.Id);
			Ids.Add(Tr.Id);
			if (Tr.Name.IsEmpty() || Tr.Blurb.IsEmpty()) Bad += FString::Printf(TEXT(" empty:%s"), *Tr.Id);
			// whole words only, so "Sunder" or "Peak" never trip the check
			TArray<FString> Words;
			FString Text = (Tr.Name + TEXT(" ") + Tr.Blurb + TEXT(" ") + Tr.Id).ToLower();
			for (int32 k = 0; k < Text.Len(); ++k) if (!FChar::IsAlpha(Text[k])) Text[k] = TEXT(' ');
			Text.ParseIntoArrayWS(Words);
			for (const FString& Wd : Words)
				for (const TCHAR* B : Banned)
					if (Wd == B) Bad += FString::Printf(TEXT(" %s:%s"), *Tr.Id, B);
		}
		// boss and campaign level names (the appended Ascent levels included) pass the same check
		auto CheckName = [&](const FString& Name, const TCHAR* What, int32 Idx)
		{
			if (Name.IsEmpty()) { Bad += FString::Printf(TEXT(" empty-%s:%d"), What, Idx); return; }
			TArray<FString> Words;
			FString Text = Name.ToLower();
			for (int32 k = 0; k < Text.Len(); ++k) if (!FChar::IsAlpha(Text[k])) Text[k] = TEXT(' ');
			Text.ParseIntoArrayWS(Words);
			for (const FString& Wd : Words)
				for (const TCHAR* B : Banned)
					if (Wd == B) Bad += FString::Printf(TEXT(" %s %d:%s"), What, Idx, B);
		};
		for (int32 b = 0; b < PrismData::Bosses().Num(); ++b) CheckName(PrismData::Bosses()[b].Name, TEXT("boss"), b);
		for (int32 L = 0; L < PrismData::Levels().Num(); ++L) CheckName(PrismData::Levels()[L].Name, TEXT("level"), L);
		FStep S; S.Name = TEXT("trial_names_clean");
		S.bPassed = NChal == 12 && NCurio == 6 && Bad.IsEmpty();
		S.Detail = FString::Printf(TEXT("%d challenges, %d curios, %d unique ids, %d bosses, %d levels; problems:%s"), NChal, NCurio, Ids.Num(),
			PrismData::Bosses().Num(), PrismData::Levels().Num(), Bad.IsEmpty() ? TEXT(" none") : *Bad);
		TestSteps.Add(S);
	}
	{
		// Batch E: Endless rolls the new worlds' foes only past wave 30, and a hazard foe (Slagmite, Gulfskipper)
		// only on its own board; the Vigil's gates add them too, and both world bosses exist for the rotations
		const EMode WasMode = Mode; const EBoard WasBoard = CurBoard; const int32 WasLevel = CampaignLevel; const bool WasDaily = bDailyRun;
		Mode = EMode::Endless; CampaignLevel = -1; bDailyRun = false;
		TArray<EEnemy> D30, D31, E31, R31;
		CurBoard = EBoard::Day; WavePool(30, D30); WavePool(31, D31);
		CurBoard = EBoard::Ember; WavePool(31, E31);
		CurBoard = EBoard::Drift; WavePool(31, R31);
		Mode = WasMode; CurBoard = WasBoard; CampaignLevel = WasLevel; bDailyRun = WasDaily;
		int32 WorldIn30 = 0, WorldMissing31 = 0;
		for (EEnemy F : GEndlessWorldFoes)
		{
			WorldIn30 += D30.Contains(F) ? 1 : 0;
			if (HazardFoeFits(F, EBoard::Day) && !D31.Contains(F)) ++WorldMissing31;
		}
		const bool bHazard = !D31.Contains(EEnemy::Slagmite) && !D31.Contains(EEnemy::Gulfskipper)
			&& E31.Contains(EEnemy::Slagmite) && !E31.Contains(EEnemy::Gulfskipper)
			&& R31.Contains(EEnemy::Gulfskipper) && !R31.Contains(EEnemy::Slagmite);
		int32 VigilWorld = 0;
		for (const FFoeGate& G : GVigilNewFoes) for (EEnemy F : GEndlessWorldFoes) VigilWorld += G.Foe == F ? 1 : 0;
		const bool bEscort = BoardEscort(EEnemy::Slagmite, EBoard::Day) == EEnemy::Murkling && BoardEscort(EEnemy::Slagmite, EBoard::Ember) == EEnemy::Slagmite
			&& BoardEscort(EEnemy::Brute, EBoard::Day) == EEnemy::Brute;
		FStep S; S.Name = TEXT("replay_world_pools");
		S.bPassed = WorldIn30 == 0 && WorldMissing31 == 0 && bHazard && VigilWorld == 8 && bEscort && PrismData::Bosses().Num() >= 9;
		S.Detail = FString::Printf(TEXT("world foes in Endless wave 30 %d (expect 0), missing at wave 31 on Day %d (expect 0); hazard foes only on their board %d; Vigil gates name %d/8 world foes; off-board escort becomes a Murkling %d; bosses %d"),
			WorldIn30, WorldMissing31, (int32)bHazard, VigilWorld, (int32)bEscort, PrismData::Bosses().Num());
		TestSteps.Add(S);
	}
	{
		// Batch E: from 2027-01-01 some Dailies are on Emberwaste or Driftspan and the guest always fits its board;
		// days before the cutoff never draw the new boards or a new-world guest, so their plans stay as they were
		int32 NewDays = 0, Misfit = 0, OldNew = 0;
		for (int32 d = 0; d < 90; ++d)
		{
			const int32 Seed = 20270000 + (1 + d / 28) * 100 + 1 + d % 28;
			const FDailyPlan P = DailyPlanFor(Seed);
			NewDays += (P.Board == EBoard::Ember || P.Board == EBoard::Drift) ? 1 : 0;
			if (P.Foe == EEnemy::Count || !HazardFoeFits(P.Foe, P.Board)) ++Misfit;
			const FDailyPlan Q = DailyPlanFor(20261001 + (d / 28) * 100 + d % 28);
			bool bWorldGuest = false;
			for (EEnemy F : GEndlessWorldFoes) bWorldGuest |= Q.Foe == F;
			if (Q.Board == EBoard::Ember || Q.Board == EBoard::Drift || bWorldGuest) ++OldNew;
		}
		FStep S; S.Name = TEXT("daily_world_boards");
		S.bPassed = NewDays >= 10 && NewDays <= 45 && Misfit == 0 && OldNew == 0;
		S.Detail = FString::Printf(TEXT("90 days from 2027: %d on Emberwaste/Driftspan (expect 10-45), guests off their board %d; 90 days of 2026 with a new board or new-world guest %d (expect 0)"),
			NewDays, Misfit, OldNew);
		TestSteps.Add(S);
	}
	{
		// Batch E: levels 20, 21, 23, 24 and 26-30 each open one new recipe gate (9-17, in order), and every gate
		// is opened by only one level
		const TArray<FLevelDef>& L = PrismData::Levels();
		const int32 Idx[] = { 19, 20, 22, 23, 25, 26, 27, 28, 29 };
		int32 Ok = 0, Dupes = 0;
		for (int32 k = 0; k < UE_ARRAY_COUNT(Idx); ++k)
			if (L.IsValidIndex(Idx[k]) && L[Idx[k]].RecipeGate == 9 + k && PrismData::GateLevel(uint8(9 + k)) == Idx[k]) ++Ok;
		TSet<uint8> Seen;
		for (const FLevelDef& Lv : L) if (Lv.RecipeGate > 0) { if (Seen.Contains(Lv.RecipeGate)) ++Dupes; Seen.Add(Lv.RecipeGate); }
		// and each of those gates really locks a recipe or triad, so clearing the level opens something
		int32 Backed = 0;
		for (int32 g = 9; g <= 17; ++g)
			for (int32 c = 0; c < PrismData::CodexCount(); ++c)
				if (PrismData::CodexGate(c) == g) { ++Backed; break; }
		FStep S; S.Name = TEXT("world_recipe_rewards");
		S.bPassed = Ok == 9 && Dupes == 0 && Backed == 9 && L.Num() == 30;
		S.Detail = FString::Printf(TEXT("new-world levels opening gates 9-17 in order %d/9; gates opened twice %d; gates 9-17 locking a recipe %d/9; levels %d"), Ok, Dupes, Backed, L.Num());
		TestSteps.Add(S);
	}
	{
		// Batch E: starting a run closes every title panel, Difficulty and Puzzle included
		const EPhase WasPhase = Phase; const EMode WasMode = Mode;
		const float WasGlow = Glow, WasWaveTimer = WaveTimer; const int32 WasTotalWaves = TotalWaves; const EBoard WasBoard = CurBoard;
		const FString WasBanner = Banner; const float WasBannerLeft = BannerLeft; const FLinearColor WasBannerColor = BannerColor;
		const int32 WasCols = FieldCols, WasLevel = CampaignLevel; const bool bWasDaily = bDailyRun;
		ClearRun(); Phase = EPhase::Title;
		bool* const Panels[] = { &bHelp, &bScores, &bGraphics, &bDifficulty, &bPuzzle, &bCampaign, &bShop, &bModes, &bGeode, &bWardrobe };
		for (bool* B : Panels) *B = true;
		StartMode(EMode::Standard, -1);
		int32 Open = 0;
		for (bool* B : Panels) if (*B) ++Open;
		const bool bClosed = Open == 0 && Phase == EPhase::Playing;
		ClearRun(); Pending.Reset();
		Phase = WasPhase; Mode = WasMode;
		Glow = WasGlow; WaveTimer = WasWaveTimer; TotalWaves = WasTotalWaves; CurBoard = WasBoard;
		CampaignLevel = WasLevel; bDailyRun = bWasDaily;
		FieldCols = WasCols; SetupHazards(); BuildField();
		Banner = WasBanner; BannerLeft = WasBannerLeft; BannerColor = WasBannerColor;
		FStep S; S.Name = TEXT("startmode_closes_overlays");
		S.bPassed = bClosed;
		S.Detail = FString::Printf(TEXT("all 10 title panels open, StartMode leaves %d open (expect 0), playing %d"), Open, (int32)(Phase == EPhase::Playing));
		TestSteps.Add(S);
	}
	{
		// Kilnwork: every fusion the kiln orders has a recipe made only of cards its belt deals
		TArray<EUnit> Goal; TArray<int32> Need;
		KilnGoals(Goal, Need);
		int32 BeltIdx = -1;
		for (const FTrialDef& Tr : PrismData::Trials()) if (Tr.Curio == ECurio::Kilnwork) BeltIdx = Tr.BeltId;
		TSet<EUnit> Dealt;
		if (PrismData::Belts().IsValidIndex(BeltIdx))
			for (const FBeltWeight& Bw : PrismData::Belts()[BeltIdx].Pool)
				if (PrismData::CardUnits().IsValidIndex(Bw.Card)) Dealt.Add(PrismData::CardUnits()[Bw.Card]);
		int32 Ok = 0;
		FString Missing;
		for (EUnit G : Goal)
		{
			bool bFound = false;
			for (const FRecipe& R : PrismData::Recipes())
				if (R.Result == G && Dealt.Contains(R.A) && Dealt.Contains(R.B))
				{
					// the drop itself must fuse into the goal (either card onto the other), as play resolves it
					int32 I1 = -1, I2 = -1;
					const bool bAB = PrismData::ResolveCardDrop(R.A, 1, R.B, false, I1) == EDrop::Fuse
						&& PrismData::Recipes().IsValidIndex(I1) && PrismData::Recipes()[I1].Result == G;
					const bool bBA = PrismData::ResolveCardDrop(R.B, 1, R.A, false, I2) == EDrop::Fuse
						&& PrismData::Recipes().IsValidIndex(I2) && PrismData::Recipes()[I2].Result == G;
					if (bAB || bBA) bFound = true;
				}
			if (bFound) ++Ok; else Missing += TEXT(" ") + PrismData::Unit(G).Name;
		}
		FStep S; S.Name = TEXT("kiln_recipes_valid");
		S.bPassed = Goal.Num() > 0 && Goal.Num() == Need.Num() && Ok == Goal.Num();
		S.Detail = FString::Printf(TEXT("belt %d deals %d unit kinds; %d/%d kiln orders fuse from belt cards; missing:%s"),
			BeltIdx, Dealt.Num(), Ok, Goal.Num(), Missing.IsEmpty() ? TEXT(" none") : *Missing);
		TestSteps.Add(S);
	}

	{
		// the Vigil and the new foes, driven directly on a wiped board; every RNG stream and the meta are restored after
		const FRandomStream SavedRng = Rng, SavedSurvRng = SurvRng, SavedBossRng = BossRng;
		const int32 WasFacets = Facets, WasSurvPaid = SurvPaid, WasSurvBest = SurvBest, WasAward = LastFacetAward;
		auto WipeVigil = [this](EMode M)
		{
			ClearRun();
			Banner.Empty();
			Phase = EPhase::Playing; Mode = M; CampaignLevel = -1;
			FieldCols = Cols; CurBoard = EBoard::Day; Glow = 500.f;
		};
		{
			// watch end on a clear field opens the Respite (+75 Glow), the field freezes, two swaps a Respite, one Mend
			WipeVigil(EMode::Survival);
			for (int32 i = 0; i < SurvSlots; ++i) SurvLoadout.Add(i);
			SurvWatch = 0; SurvWaveInWatch = WavesPerWatch;
			TickSurvival(0.1f);
			const bool bOpened = bRespite && SurvWatch == 1 && FMath::IsNearlyEqual(Glow, 575.f);
			FEnemy& Fr = SpawnEnemy(EEnemy::Murkling, 2, 6.f);
			const float FrozenX = Fr.X;
			Simulate(0.5f);
			const bool bFrozen = Enemies.Num() == 1 && Enemies[0].X == FrozenX;
			Enemies.Reset();
			ToggleSurvCard(0); ToggleSurvCard(1); ToggleSurvCard(2);   // drop three of the base six
			ToggleSurvCard(7); ToggleSurvCard(8);                      // two new cards: allowed
			ToggleSurvCard(9);                                         // a third new card: refused
			const bool bThirdRefused = !SurvLoadout.Contains(9) && SurvSwaps() == SurvMaxSwaps;
			ToggleSurvCard(0);                                         // a base card comes back free
			const bool bSix = SurvLoadout.Num() == SurvSlots && SurvLoadout.Contains(0) && SurvLoadout.Contains(7) && SurvLoadout.Contains(8);
			Pylon[1] = false; Pylon[4] = false;
			const bool bMended = MendPylon();
			int32 Spent = 0;
			for (int32 r = 0; r < Rows; ++r) if (!Pylon[r]) ++Spent;
			const bool bOne = bMended && Spent == 1 && Pylon[1] && !Pylon[4] && FMath::IsNearlyEqual(Glow, 575.f - MendCost);
			const bool bOnce = !MendPylon() && !Pylon[4];
			HoldTheLine();
			Simulate(1.f);
			const bool bCounting = bRespite && bRespiteCount;
			Simulate(2.2f);
			const bool bResumed = !bRespite && SurvWaveInWatch == 0 && WaveTimer > 0.f;
			// before Watch 1 the pick is free: three new cards in one Respite
			WipeVigil(EMode::Survival);
			for (int32 i = 0; i < SurvSlots; ++i) SurvLoadout.Add(i);
			BeginRespite();
			ToggleSurvCard(0); ToggleSurvCard(1); ToggleSurvCard(2);
			ToggleSurvCard(7); ToggleSurvCard(8); ToggleSurvCard(9);
			const bool bFree = SurvLoadout.Num() == SurvSlots && SurvLoadout.Contains(9) && SurvSwaps() == 3;
			FStep S; S.Name = TEXT("surv_respite");
			S.bPassed = bOpened && bFrozen && bThirdRefused && bSix && bOne && bOnce && bCounting && bResumed && bFree;
			S.Detail = FString::Printf(TEXT("watch end on a clear field opens the Respite %s (watch %d, glow +75 %s); field frozen %s; 3rd swap refused %s, back to six %s; Mend re-armed exactly one of two spent pylons %s, a second Mend refused %s; Hold the line counts %s then resumes %s; free picks before Watch 1 %s"),
				bOpened ? TEXT("ok") : TEXT("NO"), SurvWatch, bOpened ? TEXT("ok") : TEXT("NO"), bFrozen ? TEXT("ok") : TEXT("NO"),
				bThirdRefused ? TEXT("ok") : TEXT("NO"), bSix ? TEXT("ok") : TEXT("NO"), bOne ? TEXT("ok") : TEXT("NO"), bOnce ? TEXT("ok") : TEXT("NO"),
				bCounting ? TEXT("ok") : TEXT("NO"), bResumed ? TEXT("ok") : TEXT("NO"), bFree ? TEXT("ok") : TEXT("NO"));
			TestSteps.Add(S);
		}
		{
			// the Facet payout: watch i pays 2 + i once; a replay to the same watch pays nothing
			const int32 Pure = VigilFacetsFor(3, 5), Replay = VigilFacetsFor(5, 5), Fresh = VigilFacetsFor(0, 3), Short = VigilFacetsFor(5, 2);
			WipeVigil(EMode::Survival);
			SurvPaid = 3; SurvBest = 4; SurvWatch = 5; Facets = 100;
			CompleteVigil();
			const int32 First = LastFacetAward, FacetsAfter = Facets, PaidAfter = SurvPaid, BestAfter = SurvBest;
			CompleteVigil();   // a second call for the same run pays nothing
			const bool bOnce = Facets == FacetsAfter;
			WipeVigil(EMode::Survival);   // replay to Watch 5
			SurvWatch = 5;
			CompleteVigil();
			const int32 Second = LastFacetAward;
			FStep S; S.Name = TEXT("surv_facets");
			S.bPassed = Pure == 13 && Replay == 0 && Fresh == 12 && Short == 0 && First == 13 && FacetsAfter == 113 && PaidAfter == 5 && BestAfter == 5 && bOnce && Second == 0 && Facets == 113;
			S.Detail = FString::Printf(TEXT("FacetsFor(3,5)=%d (expect 13), (5,5)=%d, (0,3)=%d, (5,2)=%d; a run to Watch 5 paid %d (facets 100 -> %d, paid %d, best %d), paid once %s; the replay paid %d"),
				Pure, Replay, Fresh, Short, First, FacetsAfter, PaidAfter, BestAfter, bOnce ? TEXT("ok") : TEXT("NO"), Second);
			TestSteps.Add(S);
		}
		{
			// the five new foes live on a board: each one's own rule changes its state within two seconds
			WipeVigil(EMode::Standard);
			Glow = 500.f;
			SpawnEnemy(EEnemy::Splitter, 0, 7.f);
			SpawnEnemy(EEnemy::Chanter, 1, 7.f);
			SpawnEnemy(EEnemy::Murkling, 1, 7.4f);
			SpawnEnemy(EEnemy::Siphon, 2, 7.f);
			SpawnEnemy(EEnemy::Surge, 3, 7.f);
			SpawnEnemy(EEnemy::Warden, 4, 7.f);
			const float HurtHP = Enemies[2].HP * 0.5f;
			Enemies[2].HP = HurtHP;
			const float SurgeT0 = Enemies[4].SurgeTimer, WardenX0 = Enemies[5].X, WardenShield0 = Enemies[5].Shield;
			DamageEnemy(Enemies[0], 99999.f, 0.f, true);
			int32 SurgeIdx = -1, WardenIdx = -1, ImpCount = 0;
			float MendedHP = 0.f;
			bool bSurged = false;
			for (int32 k = 0; k < 20; ++k)
			{
				TickEnemies(0.1f);
				for (const FEnemy& E : Enemies) if (!E.bDead && E.Type == EEnemy::Surge && E.SurgeLeft > 0.f) bSurged = true;
			}
			for (int32 i = 0; i < Enemies.Num(); ++i)
			{
				const FEnemy& E = Enemies[i];
				if (E.bDead) continue;
				if (E.Type == EEnemy::Imp) ++ImpCount;
				if (E.Type == EEnemy::Murkling && E.Row == 1) MendedHP = E.HP;
				if (E.Type == EEnemy::Surge) SurgeIdx = i;
				if (E.Type == EEnemy::Warden) WardenIdx = i;
			}
			const bool bSplit = ImpCount >= 2;
			const bool bHealed = MendedHP > HurtHP;
			const bool bDrained = Glow < 500.f;
			const float SurgeT = SurgeIdx >= 0 ? Enemies[SurgeIdx].SurgeTimer : SurgeT0;
			const bool bSurge = SurgeIdx >= 0 && (bSurged || SurgeT < SurgeT0 - 1.f);
			const bool bWarden = WardenIdx >= 0 && Enemies[WardenIdx].X < WardenX0 && Enemies[WardenIdx].Shield > 0.f && WardenShield0 > 0.f;
			FStep S; S.Name = TEXT("newfoes_live");
			S.bPassed = bSplit && bHealed && bDrained && bSurge && bWarden;
			S.Detail = FString::Printf(TEXT("Splitter burst into %d Imps %s; Chanter mended an ally %.0f -> %.0f %s; Siphon drained glow 500 -> %.0f %s; Surge clock %.1f -> %.1f %s; Warden advanced %.2f -> %.2f behind its shield %s"),
				ImpCount, bSplit ? TEXT("ok") : TEXT("NO"), HurtHP, MendedHP, bHealed ? TEXT("ok") : TEXT("NO"), Glow, bDrained ? TEXT("ok") : TEXT("NO"),
				SurgeT0, SurgeT, bSurge ? TEXT("ok") : TEXT("NO"), WardenX0, WardenIdx >= 0 ? Enemies[WardenIdx].X : -1.f, bWarden ? TEXT("ok") : TEXT("NO"));
			TestSteps.Add(S);
		}
		ClearRun();
		Rng = SavedRng; SurvRng = SavedSurvRng; BossRng = SavedBossRng;
		Facets = WasFacets; SurvPaid = WasSurvPaid; SurvBest = WasSurvBest; LastFacetAward = WasAward;
	}

	// ---- p3c6: the title at 1280x720 and the Modes hub
	{
		// three buttons, twelve pills and two badges: all on screen above the footer rule, no two overlapping,
		// and no pill or badge on the main buttons' gilded backing
		const FVector2D WasView = ViewSize;
		ViewSize = FVector2D(1280.f, 720.f);
		const float s = UiScale();
		TArray<FBox2D> R;
		for (int32 i = 0; i < 3; ++i) R.Add(TitleButtonRect(i));
		const int32 FirstPill = R.Num();
		R.Add(CampaignButtonRect()); R.Add(ModesButtonRect()); R.Add(DailyButtonRect()); R.Add(FieldButtonRect());
		R.Add(DifficultyButtonRect()); R.Add(MutatorButtonRect()); R.Add(TitleShopRect()); R.Add(ScoresButtonRect());
		R.Add(HelpButtonRect()); R.Add(GraphicsButtonRect());
		R.Add(GeodeButtonRect()); R.Add(WardrobeButtonRect());   // Phase 4: 15 -> 17
		R.Add(TitleBadgeRect(0)); R.Add(TitleBadgeRect(1));
		const float Floor = ViewSize.Y - 46 * s;
		const FBox2D Back(TitleButtonRect(0).Min - FVector2D(18 * s, 18 * s), TitleButtonRect(2).Max + FVector2D(18 * s, 18 * s));
		auto Hit = [](const FBox2D& A, const FBox2D& B)
		{
			return A.Min.X < B.Max.X && B.Min.X < A.Max.X && A.Min.Y < B.Max.Y && B.Min.Y < A.Max.Y;
		};
		int32 Off = 0, Overlaps = 0, OnBack = 0;
		for (int32 i = 0; i < R.Num(); ++i)
		{
			if (R[i].Min.X < 0.f || R[i].Min.Y < 0.f || R[i].Max.X > ViewSize.X || R[i].Max.Y > Floor) ++Off;
			for (int32 j = i + 1; j < R.Num(); ++j)
				if (Hit(R[i], R[j])) ++Overlaps;
			if (i >= FirstPill && Hit(R[i], Back)) ++OnBack;
		}
		FStep S; S.Name = TEXT("title_layout_720");
		S.bPassed = R.Num() == 17 && Off == 0 && Overlaps == 0 && OnBack == 0;
		S.Detail = FString::Printf(TEXT("%d rects at 1280x720: %d off screen or under the footer (floor %.0f), %d overlapping pairs, %d on the button backing (%.0f..%.0f); pill rows at y %.0f / %.0f / %.0f"),
			R.Num(), Off, Floor, Overlaps, OnBack, Back.Min.Y, Back.Max.Y, TitleRowY(0), TitleRowY(1), TitleRowY(2));
		TestSteps.Add(S);
		ViewSize = WasView;
	}
	{
		// J's hub opens on the title, its tabs wrap, each tab lists its entries inside the panel, and the
		// other overlays and Esc close it
		const EPhase WasPhase = Phase;
		const EModesTab WasTab = ModesTab;
		Phase = EPhase::Title;
		CloseTitleOverlays(nullptr);
		ModesTab = EModesTab::Vigil;
		ToggleModes();
		const bool bOpened = bModes && AnyTitleOverlay();
		CycleModesTab(-1);
		const bool bWrap = ModesTab == EModesTab::Riddles;
		CycleModesTab(+1);
		int32 Counts[(int32)EModesTab::Count] = {};
		int32 Outside = 0;
		const FBox2D P = ModesPanelRect();
		const float HintY = float(P.Max.Y) - 30 * UiScale();
		auto In = [&](const FBox2D& B) { return B.Min.X >= P.Min.X && B.Max.X <= P.Max.X && B.Min.Y >= P.Min.Y && B.Max.Y <= HintY; };
		for (int32 t = 0; t < (int32)EModesTab::Count; ++t)
		{
			ModesTab = (EModesTab)t;
			TArray<int32> Items;
			ModesItems(Items);
			Counts[t] = Items.Num();
			if (!In(ModesTabRect(t))) ++Outside;
			for (int32 k = 0; k < ModesCols() * ModesRowsVisible(); ++k)
				if (!In(ModesTileRect(k))) ++Outside;
			if (t == (int32)EModesTab::Vigil && !In(ModesVigilStartRect())) ++Outside;
		}
		ModesTab = EModesTab::Trials;
		TogglePuzzle();   // another overlay takes over
		const bool bSwapped = bPuzzle && !bModes;
		bPuzzle = false;
		ToggleModes();
		HandleCancel();   // Esc closes the hub
		const bool bEsc = !bModes;
		FStep S; S.Name = TEXT("modes_hub");
		S.bPassed = bOpened && bWrap && Counts[0] == 0 && Counts[1] == 12 && Counts[2] == 6 && Counts[3] == PrismData::Puzzles().Num()
			&& Outside == 0 && bSwapped && bEsc;
		S.Detail = FString::Printf(TEXT("opened %s, Q from Vigil wraps to Riddles %s; entries vigil/trials/curios/riddles %d/%d/%d/%d (expect 0/12/6/%d); %d rects outside the panel; Puzzles takes over %s; Esc closes %s"),
			bOpened ? TEXT("ok") : TEXT("NO"), bWrap ? TEXT("ok") : TEXT("NO"), Counts[0], Counts[1], Counts[2], Counts[3], PrismData::Puzzles().Num(), Outside,
			bSwapped ? TEXT("ok") : TEXT("NO"), bEsc ? TEXT("ok") : TEXT("NO"));
		TestSteps.Add(S);
		CloseTitleOverlays(nullptr);
		ModesTab = WasTab; ModesScroll = 0;
		Phase = WasPhase;
	}

	// ---- Phase 4: difficulty identity, names, tiers (pure: no board, no RNG)
	{
		const FDifficultyDef& N = PrismData::Difficulty(EDifficulty::Normal);
		const bool bIdent = N.HPMult == 1.f && N.SpeedMult == 1.f && N.BudgetMult == 1.f && N.GlowMult == 1.f && N.FacetMult == 1.f;
		bool bMono = true;
		for (int32 d = 1; d < (int32)EDifficulty::Count; ++d)
		{
			const FDifficultyDef& A = PrismData::Difficulty((EDifficulty)(d - 1));
			const FDifficultyDef& B = PrismData::Difficulty((EDifficulty)d);
			if (!(B.HPMult > A.HPMult) || !(B.GlowMult < A.GlowMult)) bMono = false;
		}
		const EDifficulty WasDiff = CurDifficulty;
		CurDifficulty = EDifficulty::Normal;
		const bool bCompose = ComposeTrialDiff(EDifficulty::Normal) == EDifficulty::Normal && ComposeTrialDiff(EDifficulty::Merciless) == EDifficulty::Merciless
			&& ComposeTrialDiff(EDifficulty::Easy) == EDifficulty::Easy;
		CurDifficulty = EDifficulty::Merciless;
		const bool bClamp = ComposeTrialDiff(EDifficulty::Veteran) == EDifficulty::Merciless && ComposeTrialDiff(EDifficulty::Easy) == EDifficulty::Veteran;
		CurDifficulty = WasDiff;
		FStep S; S.Name = TEXT("p4_diff_identity");
		S.bPassed = bIdent && bMono && bCompose && bClamp;
		S.Detail = FString::Printf(TEXT("Steadfast multipliers all 1 %s; HP rises and Glow falls across tiers %s; trial compose identity at Steadfast %s; clamps at Blackglass %s"),
			bIdent ? TEXT("ok") : TEXT("NO"), bMono ? TEXT("ok") : TEXT("NO"), bCompose ? TEXT("ok") : TEXT("NO"), bClamp ? TEXT("ok") : TEXT("NO"));
		TestSteps.Add(S);
	}
	{
		TSet<FString> Names;
		bool bParse = true;
		for (int32 d = 0; d < (int32)EDifficulty::Count; ++d)
		{
			const FDifficultyDef& Df = PrismData::Difficulty((EDifficulty)d);
			Names.Add(Df.Name.ToLower());
			EDifficulty A = EDifficulty::Count, B = EDifficulty::Count, C = EDifficulty::Count;
			if (!PrismData::ParseDifficulty(Df.Name, A) || A != (EDifficulty)d) bParse = false;
			if (!PrismData::ParseDifficulty(Df.LegacyName, B) || B != (EDifficulty)d) bParse = false;
			if (!PrismData::ParseDifficulty(FString::Printf(TEXT("  %s \r\n"), *Df.Name.ToUpper()), C) || C != (EDifficulty)d) bParse = false;
		}
		EDifficulty Junk = EDifficulty::Normal;
		const bool bReject = !PrismData::ParseDifficulty(TEXT("nonsense"), Junk) && !PrismData::ParseDifficulty(TEXT(""), Junk);
		const bool bNames = Names.Num() == (int32)EDifficulty::Count && PrismData::Difficulty(EDifficulty::Easy).Name == TEXT("Glimmer")
			&& PrismData::Difficulty(EDifficulty::Normal).Name == TEXT("Steadfast") && PrismData::Difficulty(EDifficulty::Veteran).Name == TEXT("Shatterpoint")
			&& PrismData::Difficulty(EDifficulty::Merciless).Name == TEXT("Blackglass");
		// the difficulty marks survive a Meta.txt round trip
		FMeta M; M.Marks.Add(0, 0b11); M.Marks.Add(5, 0b1111); M.Marks.Add(17, 0b111);
		FMeta Back;
		const bool bRound = PrismData::ParseMeta(PrismData::SerializeMeta(M), Back) && Back.Marks.Num() == 3
			&& Back.Marks.FindRef(0) == 0b11 && Back.Marks.FindRef(5) == 0b1111 && Back.Marks.FindRef(17) == 0b111;
		const bool bBonus = MarkBonus(0b11, 0b111) == 2 && MarkBonus(0b11, 0b1111) == 6 && MarkBonus(0b1111, 0b1111) == 0 && MarkBonus(0, 0b11) == 0;
		FStep S; S.Name = TEXT("p4_diff_names");
		S.bPassed = bNames && bParse && bReject && bRound && bBonus;
		S.Detail = FString::Printf(TEXT("4 distinct names %s (%d); new + legacy + padded names parse %s; junk rejected %s; marks round trip %s; first-mark bonus +2/+4 %s"),
			bNames ? TEXT("ok") : TEXT("NO"), Names.Num(), bParse ? TEXT("ok") : TEXT("NO"), bReject ? TEXT("ok") : TEXT("NO"),
			bRound ? TEXT("ok") : TEXT("NO"), bBonus ? TEXT("ok") : TEXT("NO"));
		TestSteps.Add(S);
	}
	{
		// Meta.txt marks for a level past the table are dropped (no crash, nothing kept); in-range marks keep all 4 bits
		const int32 NL = PrismData::Levels().Num();
		const FString Txt = FString::Printf(TEXT("facets=1\nmark.%d=7\nmark.99999=3\nmark.4294967296=15\nmark.1=99\nmark.%d=15\n"), NL, NL - 1);
		FMeta M;
		const bool bParsed = PrismData::ParseMeta(Txt, M);
		bool bInRange = true;
		for (const TPair<int32, uint8>& Kv : M.Marks) if (!PrismData::Levels().IsValidIndex(Kv.Key)) bInRange = false;
		const bool bKept = M.Marks.Num() == 2 && M.Marks.FindRef(1) == 0b1111 && M.Marks.FindRef(NL - 1) == 0b1111;
		FStep S; S.Name = TEXT("meta_mark_bounds");
		S.bPassed = bParsed && bInRange && bKept;
		S.Detail = FString::Printf(TEXT("mark.%d (= level count), mark.99999 and mark.4294967296 dropped %s; mark.1=99 clamped to 15 and mark.%d=15 kept with Shatterpoint/Blackglass bits %s (%d marks read)"),
			NL, bInRange ? TEXT("ok") : TEXT("NO"), NL - 1, bKept ? TEXT("ok") : TEXT("NO"), M.Marks.Num());
		TestSteps.Add(S);
	}
	{
		// the Facet Shop footer (PrismHUD DrawShop prints FacetPayLine) states the ranges CompleteLevel actually pays,
		// recomputed here per difficulty straight from the level table, FacetsForClear and FacetMult
		const EDifficulty WasDiff = CurDifficulty;
		bool bAll = true; FString Normal, Bad;
		for (int32 d = 0; d < (int32)EDifficulty::Count; ++d)
		{
			CurDifficulty = (EDifficulty)d;
			const float Mult = PrismData::Difficulty(CurDifficulty).FacetMult;
			TArray<int32> F, R;
			for (int32 L = 0; L < PrismData::Levels().Num(); ++L)
			{
				F.Add(PrismData::FacetsForClear(L, true));
				R.Add(FMath::RoundToInt(PrismData::FacetsForClear(L, false) * Mult));
			}
			const FString Want = F.Num() == 0 ? FString() : FString::Printf(TEXT("Win campaign levels to earn Facets: %d to %d for a first clear, %d to %d for a replay"),
				FMath::Min(F), FMath::Max(F), FMath::Min(R), FMath::Max(R));
			const FString Got = FacetPayLine();
			if (Want.IsEmpty() || Got != Want) { bAll = false; Bad = Got; }
			if (CurDifficulty == EDifficulty::Normal) Normal = Got;
		}
		CurDifficulty = WasDiff;
		FStep S; S.Name = TEXT("shop_facet_copy");
		S.bPassed = bAll;
		S.Detail = bAll ? FString::Printf(TEXT("footer matches the computed payouts on all %d difficulties; Steadfast reads \"%s\""), (int32)EDifficulty::Count, *Normal)
			: FString::Printf(TEXT("footer \"%s\" differs from the computed payouts"), *Bad);
		TestSteps.Add(S);
	}
	{
		const EUnit T1[] = { EUnit::Frostwick, EUnit::Embermist, EUnit::Rimejaw, EUnit::Skipshard, EUnit::Slagcairn, EUnit::Quarrystone };
		int32 Ok1 = 0;
		for (EUnit U : T1) if (PrismData::Tier(U) == 1) ++Ok1;
		const bool bT2 = PrismData::Tier(EUnit::Hoarlight) == 2 && PrismData::Tier(EUnit::Cinderveil) == 2;
		const bool bGate = PrismData::RecipeOpen(0, 0) && !PrismData::RecipeOpen(1, 0) && PrismData::RecipeOpen(1, 1) && PrismData::RecipeOpen(3, 0b100)
			&& !PrismData::RecipeOpen(3, 0b011) && !PrismData::RecipeOpen(40, 0xFFFFFFFFu);
		FStep S; S.Name = TEXT("p4_tiers");
		S.bPassed = Ok1 == 6 && bT2 && bGate;
		S.Detail = FString::Printf(TEXT("new tier-1 units %d/6; Hoarlight + Cinderveil tier 2 %s; recipe gate bits %s; P4 mask now 0x%x"),
			Ok1, bT2 ? TEXT("ok") : TEXT("NO"), bGate ? TEXT("ok") : TEXT("NO"), PrismData::P4Mask());
		TestSteps.Add(S);
	}

	{
		// p4_enemies_registered (p4c2): each Phase 4 foe is named, described, placed somewhere and drawn,
		// none joined the Standard pool literal, and every enemy in the bestiary has a blurb
		int32 Named = 0, Placed = 0, Drawn = 0, InStd = 0, Total = 0;
		FString Missing;
		for (int32 fi = (int32)EEnemy::Gleamhoarder; fi <= (int32)EEnemy::Gloomwright; ++fi)
		{
			const EEnemy Foe = (EEnemy)fi;
			const FEnemyDef& ED = PrismData::Enemy(Foe);
			++Total;
			bool bPlaced = false;
			for (const FLevelDef& Lv : PrismData::Levels()) if (Lv.NewFoes.Contains(Foe) || Lv.FinalWaveExtra == Foe) bPlaced = true;
			for (const FTrialDef& Tr : PrismData::Trials()) if (Tr.NewFoes.Contains(Foe)) bPlaced = true;
			for (const FFoeGate& Gt : GVigilNewFoes) if (Gt.Foe == Foe) bPlaced = true;
			for (EEnemy Ex : GEndlessNewFoes) if (Ex == Foe) bPlaced = true;
			bool bStd = false;
			for (EEnemy Sp : GStdPool) if (Sp == Foe) bStd = true;
			const bool bNamed = !ED.Name.IsEmpty() && !ED.Blurb.IsEmpty();
			const bool bArt = EnemyHasArtCase(Foe);
			Named += bNamed ? 1 : 0; Placed += bPlaced ? 1 : 0; InStd += bStd ? 1 : 0; Drawn += bArt ? 1 : 0;
			if (!bNamed || !bPlaced || bStd || !bArt) Missing += FString::Printf(TEXT(" %d"), fi);
		}
		int32 Blurbs = 0;
		for (int32 fi = 0; fi < (int32)EEnemy::Count; ++fi) if (!PrismData::Enemy((EEnemy)fi).Blurb.IsEmpty()) ++Blurbs;
		const FEnemyDef& GW = PrismData::Enemy(EEnemy::Gloomwright);
		const bool bGw = GW.bMiniBoss && !GW.bBoss && GW.Weight == 0 && GW.Shield > 0.f && GW.bWide;
		FStep S; S.Name = TEXT("p4_enemies_registered");
		S.bPassed = Total == 10 && Named == 10 && Placed == 10 && Drawn == 10 && InStd == 0 && Blurbs == (int32)EEnemy::Count && bGw;
		S.Detail = FString::Printf(TEXT("named+blurb %d/10, placed %d/10, art %d/10, in Standard pool %d; blurbs %d/%d; Gloomwright placed-only mini-boss %s; problems:%s"),
			Named, Placed, Drawn, InStd, Blurbs, (int32)EEnemy::Count, bGw ? TEXT("ok") : TEXT("NO"), Missing.IsEmpty() ? TEXT(" none") : *Missing);
		TestSteps.Add(S);
	}
	{
		// p4_newfoe_behaviour (p4c2): the pure rules behind Skein, Murkbloat, Ebbrise and Gloamer
		const TArray<int32> SkA = { 3, 1, 2, 0, 5 }, SkB = { 0, 2, 5, 2, 0 }, SkC = { 5, 5, 5, -1, 5 };
		const bool bSkein = SkeinPickLane(SkA, 2) == 3 && SkeinPickLane(SkA, 0) == 1 && SkeinPickLane(SkB, 2) == 1 && SkeinPickLane(SkC, 4) == -1;
		TArray<FIntPoint> Tl;
		MurkbloatBlastTiles(0, 0.5f, 1, 5, 9, Tl); const int32 B0 = Tl.Num();
		MurkbloatBlastTiles(2, 4.5f, 1, 5, 9, Tl); const int32 B1 = Tl.Num();
		const bool bCentre = Tl.Contains(FIntPoint(4, 2)) && Tl.Contains(FIntPoint(3, 1)) && Tl.Contains(FIntPoint(5, 3));
		MurkbloatBlastTiles(4, 8.9f, 1, 5, 9, Tl); const int32 B2 = Tl.Num();
		const bool bBloat = B0 == 4 && B1 == 9 && B2 == 4 && bCentre;
		const bool bEbb = EbbriseShouldRevive(0.5f, false, false) && !EbbriseShouldRevive(0.5f, false, true)
			&& !EbbriseShouldRevive(0.5f, true, false) && !EbbriseShouldRevive(0.f, false, false);
		TArray<bool> Mask;
		GloamerDimMask(TArray<FVector2D>{ FVector2D(4.5f, 2.f) }, 5, 9, 1.5f, Mask);
		int32 Dim = 0;
		for (bool bCell : Mask) if (bCell) ++Dim;
		const bool bDim = Mask.Num() == 45 && Dim == 9 && !Mask[4] && !Mask[2 * 9 + 6] && Mask[2 * 9 + 4] && Mask[1 * 9 + 3] && Mask[3 * 9 + 5];
		FStep S; S.Name = TEXT("p4_newfoe_behaviour");
		S.bPassed = bSkein && bBloat && bEbb && bDim;
		S.Detail = FString::Printf(TEXT("Skein lane pick %s; Murkbloat tiles %d/%d/%d (expect 4/9/4) %s; Ebbrise revives once, not when cancelled %s; Gloamer dims %d cells (expect 9) %s"),
			bSkein ? TEXT("ok") : TEXT("NO"), B0, B1, B2, bBloat ? TEXT("ok") : TEXT("NO"), bEbb ? TEXT("ok") : TEXT("NO"), Dim, bDim ? TEXT("ok") : TEXT("NO"));
		TestSteps.Add(S);
	}
	{
		// p4_recipes (p4c3): the 13 appended pair rows, triads that never shadow a pair, tiers that never fall, unique keys, clean names
		struct FRow { EUnit A, B, R; bool bOrd; uint8 G; };
		const FRow Want[] = {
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
		};
		const TArray<FRecipe>& Rc = PrismData::Recipes();
		int32 RowsOk = 0;
		for (int32 k = 0; k < 13; ++k)
		{
			const int32 i = 71 + k;
			if (Rc.IsValidIndex(i) && Rc[i].A == Want[k].A && Rc[i].B == Want[k].B && Rc[i].Result == Want[k].R
				&& Rc[i].bOrdered == Want[k].bOrd && Rc[i].Gate == Want[k].G) ++RowsOk;
		}
		const TArray<FTriad>& Tr = PrismData::Triads();
		int32 Shadow = 0, TierDrops = 0, BadKeys = 0, BadNames = 0;
		TSet<FString> Keys;
		for (int32 t = 0; t < Tr.Num(); ++t)
		{
			for (const FRecipe& R : Rc)
				if ((R.A == Tr[t].A && R.B == Tr[t].B) || (R.A == Tr[t].B && R.B == Tr[t].A)) ++Shadow;
			const int32 In = FMath::Max3(PrismData::Tier(Tr[t].A), PrismData::Tier(Tr[t].B), PrismData::Tier(Tr[t].Cat));
			if (PrismData::Tier(Tr[t].Result) < In) ++TierDrops;
			const FString K = PrismData::TriadKey(t);
			if (K.IsEmpty() || Keys.Contains(K)) ++BadKeys;
			Keys.Add(K);
		}
		for (const FRecipe& R : Rc)
			if (PrismData::Tier(R.Result) < FMath::Max(PrismData::Tier(R.A), PrismData::Tier(R.B))) ++TierDrops;
		for (int32 u = (int32)EUnit::Frostwick; u <= (int32)EUnit::Cinderveil; ++u)
		{
			const FString& N = PrismData::Unit((EUnit)u).Name;
			if (N.IsEmpty() || N.Contains(TEXT("+")) || N.Contains(TEXT(">"))) ++BadNames;
		}
		for (int32 u = (int32)EUnit::Scaldcrag; u <= (int32)EUnit::Sunforge; ++u)   // the triad hybrids too
		{
			const FString& N = PrismData::Unit((EUnit)u).Name;
			if (N.IsEmpty() || N.Contains(TEXT("+")) || N.Contains(TEXT(">"))) ++BadNames;
		}
		FStep S; S.Name = TEXT("p4_recipes");
		S.bPassed = RowsOk == 13 && Rc.Num() == 101 && Tr.Num() == 12 && Shadow == 0 && TierDrops == 0 && BadKeys == 0 && BadNames == 0;
		S.Detail = FString::Printf(TEXT("appended rows 71-83 match %d/13 (table %d rows); triads %d (expect 12), triad pairs with a pair recipe %d; recipes whose result tier is below an input %d; duplicate/empty triad keys %d; bad new unit names %d"),
			RowsOk, Rc.Num(), Tr.Num(), Shadow, TierDrops, BadKeys, BadNames);
		TestSteps.Add(S);
	}
	{
		// p4_recipe_gate (p4c3): the P4 mask closes and opens the new rows and the triads; the mask is restored afterwards
		const uint32 WasMask = PrismData::P4Mask();
		int32 Ri = -1;
		PrismData::SetP4Mask(0);
		const EDrop Closed = PrismData::ResolveCardDrop(EUnit::Glowbud, 1, EUnit::Rime, false, Ri);
		PrismData::SetP4Mask(1);
		const EDrop Open = PrismData::ResolveCardDrop(EUnit::Glowbud, 1, EUnit::Rime, false, Ri);
		const EUnit OpenRes = PrismData::Recipes().IsValidIndex(Ri) ? PrismData::Recipes()[Ri].Result : EUnit::None;
		ETriadSide Side = ETriadSide::None;
		const EUnit N = EUnit::None;
		PrismData::SetP4Mask(0x3F);
		const int32 TNo = PrismData::FindTriad(EUnit::Glowbud, EUnit::Mistcap, EUnit::Rime, N, N, N, Side);
		PrismData::SetP4Mask(0x40);
		const int32 TYes = PrismData::FindTriad(EUnit::Glowbud, EUnit::Mistcap, EUnit::Rime, N, N, N, Side);
		const int32 TRight = PrismData::FindTriad(EUnit::Glowbud, EUnit::Mistcap, N, EUnit::Rime, N, N, Side);
		const bool bRight = Side == ETriadSide::Right;
		PrismData::SetP4Mask(WasMask);
		const bool bRestored = PrismData::P4Mask() == WasMask;
		FStep S; S.Name = TEXT("p4_recipe_gate");
		S.bPassed = Closed == EDrop::NoRecipe && Open == EDrop::Fuse && OpenRes == EUnit::Frostwick && TNo == -1 && TYes == 0 && TRight == 0 && bRight && bRestored;
		S.Detail = FString::Printf(TEXT("mask 0: Glowbud + Rime %s (expect no recipe); mask 1: %s -> %s (expect fuse -> Frostwick); triad 1 at mask 0x3F %d (expect -1), at 0x40 %d / catalyst right %d %s (expect 0); mask restored %s"),
			Closed == EDrop::NoRecipe ? TEXT("no recipe") : TEXT("OPEN"), Open == EDrop::Fuse ? TEXT("fuse") : TEXT("NO FUSE"),
			OpenRes == EUnit::None ? TEXT("nothing") : *PrismData::Unit(OpenRes).Name, TNo, TYes, TRight, bRight ? TEXT("ok") : TEXT("NO"),
			bRestored ? TEXT("yes") : TEXT("NO"));
		TestSteps.Add(S);
	}

	// p4_geode_clock: the high-water-mark clock. The first read only sets the mark, an hour grows 60 minutes,
	// a rollback grows nothing and keeps the mark, a long absence is capped at 12h (720 = Crown), resonance
	// grows x5/4, a won run tempers +20 without touching the mark, and two identical runs end identical.
	{
		auto Run = [](FGeode& G, int32 Out[5])
		{
			G = FGeode();
			G.S[0].Hue = 0;
			Out[0] = PrismData::GeodeAdvance(G, 1000, 0);
			Out[1] = PrismData::GeodeAdvance(G, 4600, 0);
			Out[2] = G.S[0].GrowthMin;
			Out[3] = PrismData::GeodeAdvance(G, 500, 0);
			Out[4] = PrismData::GeodeAdvance(G, 104600, 0);
		};
		FGeode A, B;
		int32 Ra[5], Rb[5];
		Run(A, Ra);
		const int64 HwAfter = A.HighWater;
		Run(B, Rb);
		const bool bSame = A == B && FMemory::Memcmp(Ra, Rb, sizeof(Ra)) == 0;
		FGeode Rollback = FGeode(); Rollback.S[0].Hue = 0;
		PrismData::GeodeAdvance(Rollback, 4600, 0);
		PrismData::GeodeAdvance(Rollback, 500, 0);
		const bool bRollbackHw = Rollback.HighWater == 4600 && Rollback.S[0].GrowthMin == 0;
		FGeode Res = FGeode();
		Res.S[0].Hue = 2; Res.S[1].Hue = 2; Res.S[5].Hue = 3;
		PrismData::GeodeAdvance(Res, 1, 0);
		PrismData::GeodeAdvance(Res, 1 + 3600, 0);
		const int64 HwRes = Res.HighWater;
		const int32 Tm = PrismData::GeodeAdvance(Res, Res.HighWater, PrismData::GeodeTemperMin);
		const bool bTemper = Tm == 20 && Res.HighWater == HwRes && Res.S[5].GrowthMin == 80 && Res.S[0].GrowthMin == 100;
		FStep S; S.Name = TEXT("p4_geode_clock");
		S.bPassed = Ra[0] == 0 && Ra[1] == 60 && Ra[2] == 60 && Ra[3] == 0 && Ra[4] == 720 && A.S[0].GrowthMin == 720 && HwAfter == 104600
			&& PrismData::GeodeStage(A.S[0].GrowthMin) == 3 && bRollbackHw && Res.S[0].GrowthMin - 25 == 75 && Res.S[1].GrowthMin == 100 && bTemper && bSame;
		S.Detail = FString::Printf(TEXT("advances +%d/+%d/+%d(rollback)/+%d (expect 0/60/0/720 capped), growth %d (expect 720 Crown), rollback keeps mark %s; resonant pair 75 -> %d, lone 60 -> %d after temper (expect 100 / 80, mark unchanged %s); identical runs equal %s"),
			Ra[0], Ra[1], Ra[3], Ra[4], A.S[0].GrowthMin, bRollbackHw ? TEXT("yes") : TEXT("NO"), Res.S[0].GrowthMin, Res.S[5].GrowthMin,
			Res.HighWater == HwRes ? TEXT("yes") : TEXT("NO"), bSame ? TEXT("yes") : TEXT("NO"));
		TestSteps.Add(S);
	}

	// p4_geode_harvest: only a Crown harvests; 12 Facets, 16 when resonant; the first harvest of a hue sets its
	// bit (the Geode skin unlock) and a second one of that hue does not; every harvest arms the +50 boon; the
	// queue head fills the emptied socket; nodule sources grant once; geode.* round-trips through Meta.txt and
	// malformed values load as empty instead of crashing.
	{
		FGeode G;
		G.HighWater = 77;
		G.S[0].Hue = 1; G.S[0].GrowthMin = 720;
		G.S[1].Hue = 1; G.S[1].GrowthMin = 720;
		G.S[3].Hue = 4; G.S[3].GrowthMin = 720;
		G.S[4].Hue = 2; G.S[4].GrowthMin = 300;
		FGeodeSocket Q; Q.Hue = 5; Q.GrowthMin = 140;
		G.Queue.Add(Q);
		int32 F1 = 0, F2 = 0, F3 = 0, F4 = 0, F5 = 0;
		bool N1 = false, N2 = false, N3 = true, N4 = false, N5 = false;
		const bool bH1 = PrismData::GeodeHarvest(G, 3, F1, N1);                 // lone Basalt Crown
		const bool bQueuePulled = G.S[3].Hue == 5 && G.S[3].GrowthMin == 140 && G.Queue.Num() == 0;
		const bool bBoon = G.BoonGlow == PrismData::GeodeBoonGlow && PrismData::GeodeHueOwned(G, 4);
		const bool bH2 = PrismData::GeodeHarvest(G, 0, F2, N2);                 // resonant Ember Crown
		const bool bH3 = PrismData::GeodeHarvest(G, 1, F3, N3);                 // second Ember: no new hue, now lone
		const bool bH4 = PrismData::GeodeHarvest(G, 4, F4, N4);                 // a Druse: refused
		const bool bH5 = PrismData::GeodeHarvest(G, 2, F5, N5);                 // empty: refused
		const bool bBits = G.HuesHarvested == ((1 << 1) | (1 << 4)) && PrismData::GeodeHueOwned(G, 1) && !PrismData::GeodeHueOwned(G, 2);
		const bool bGrant1 = PrismData::GeodeAddNodule(G, 3, TEXT("L3")), bGrant2 = PrismData::GeodeAddNodule(G, 3, TEXT("L3"));
		// the E2 rule: harvested Ember (1) and Basalt (4) own Garnet Flare and Jadeback; unharvested Rime (2) does not own Glacier Opal
		const FSkinDef* SkEmber = PrismData::SkinById(TEXT("s.flr.garnet"));
		const FSkinDef* SkBasalt = PrismData::SkinById(TEXT("s.bas.jade"));
		const FSkinDef* SkRime = PrismData::SkinById(TEXT("s.rime.opal"));
		const TArray<FString> NoBuys; const FFeatInputs NoFeats;
		const bool bSkins = SkEmber && SkBasalt && SkRime && PrismData::SkinOwned(*SkEmber, NoBuys, G, NoFeats)
			&& PrismData::SkinOwned(*SkBasalt, NoBuys, G, NoFeats) && !PrismData::SkinOwned(*SkRime, NoBuys, G, NoFeats);
		// a full Geode (6 sockets and 6 queued) refuses a grant and leaves the source unspent for later
		FGeode Full;
		for (int32 i = 0; i < PrismData::GeodeSockets; ++i) Full.S[i].Hue = 0;
		for (int32 i = 0; i < PrismData::GeodeQueueMax; ++i) Full.Queue.Add(FGeodeSocket{ 0, 0 });
		const bool bFullRefused = !PrismData::GeodeAddNodule(Full, 2, TEXT("L6")) && !Full.Src.Contains(TEXT("L6")) && Full.Queue.Num() == PrismData::GeodeQueueMax;
		Full.Queue.RemoveAt(0);
		const bool bFullLater = PrismData::GeodeAddNodule(Full, 2, TEXT("L6")) && Full.Src.Contains(TEXT("L6"));
		FMeta M; M.Geode = G;
		M.Geode.Queue.Add(Q); M.Geode.Queue.Add(FGeodeSocket{ 0, 0 });
		FMeta M2;
		PrismData::ParseMeta(PrismData::SerializeMeta(M), M2);
		const bool bTrip = M2.Geode == M.Geode;
		FMeta Bad;
		PrismData::ParseMeta(TEXT("geode.s0=9,40\ngeode.s1=2,x\ngeode.s2=-1,5\ngeode.s3=3\ngeode.s4=1,9999\ngeode.queue=1:50,zz,7,2\ngeode.hw=-5\ngeode.boon=abc\n"), Bad);
		const bool bBad = Bad.Geode.S[0].Hue < 0 && Bad.Geode.S[1].Hue < 0 && Bad.Geode.S[2].Hue < 0 && Bad.Geode.S[3].Hue < 0
			&& Bad.Geode.S[4].Hue == 1 && Bad.Geode.S[4].GrowthMin == 720 && Bad.Geode.Queue.Num() == 2 && Bad.Geode.HighWater == 0 && Bad.Geode.BoonGlow == 0;
		FStep S; S.Name = TEXT("p4_geode_harvest");
		S.bPassed = bH1 && F1 == 12 && N1 && bQueuePulled && bBoon && bH2 && F2 == 16 && N2 && bH3 && F3 == 12 && !N3 && !bH4 && F4 == 0 && !bH5
			&& bBits && bGrant1 && !bGrant2 && bTrip && bBad && bSkins && bFullRefused && bFullLater;
		S.Detail = FString::Printf(TEXT("lone Crown %d %s, resonant %d %s, repeat hue %d %s (expect 12 new / 16 new / 12 old); Druse %s, empty %s (expect refused); queue head pulled in %s; boon %d; hue bits 0x%02x (expect 0x12); source L3 grants %s then %s; Meta round-trip %s; malformed values %s; Geode skins by hue %s; full Geode keeps the source %s/%s"),
			F1, N1 ? TEXT("new") : TEXT("old"), F2, N2 ? TEXT("new") : TEXT("old"), F3, N3 ? TEXT("new") : TEXT("old"),
			bH4 ? TEXT("HARVESTED") : TEXT("refused"), bH5 ? TEXT("HARVESTED") : TEXT("refused"), bQueuePulled ? TEXT("yes") : TEXT("NO"), G.BoonGlow,
			(int32)G.HuesHarvested, bGrant1 ? TEXT("yes") : TEXT("NO"), bGrant2 ? TEXT("AGAIN") : TEXT("no"), bTrip ? TEXT("ok") : TEXT("MISMATCH"), bBad ? TEXT("handled") : TEXT("WRONG"),
			bSkins ? TEXT("ok") : TEXT("WRONG"), bFullRefused ? TEXT("ok") : TEXT("SPENT"), bFullLater ? TEXT("ok") : TEXT("NO"));
		TestSteps.Add(S);
	}

	// p4_skins_nostat: skins are cosmetic. For every skin, the raw bytes of its unit's FUnitDef are identical
	// before and after the skin is selected and a skinned piece is built; SkinColors gives the def colours with
	// nothing selected and the skin's with it selected. The table holds 17 unique ids on 14 units (the E1 table's
	// rows; its heading says 13), Facet skins 380.
	{
		const TMap<EUnit, FString> WasSel = SkinSel;
		SkinSel.Reset();
		bool bDefault = true, bBytes = true, bSkinned = true;
		int32 Built = 0;
		for (EUnit U : PrismData::SkinUnits())
		{
			FLinearColor C, Ac;
			SkinColors(U, C, Ac);
			const FUnitDef& Def = PrismData::Unit(U);
			if (C != Def.Color || Ac != Def.Accent || CardColor(U) != Def.Color) bDefault = false;   // exact: Equals(.., 0) is a strict < and never true
		}
		TSet<FString> Ids;
		int32 FacetSum = 0;
		for (const FSkinDef& Sk : PrismData::Skins())
		{
			Ids.Add(Sk.Id);
			if (Sk.Src == ESkinSrc::Facets) FacetSum += Sk.Price;
			const FUnitDef& Def = PrismData::Unit(Sk.Unit);
			TArray<uint8> Before;
			Before.SetNumUninitialized(sizeof(FUnitDef));
			FMemory::Memcpy(Before.GetData(), &Def, sizeof(FUnitDef));
			SkinSel.Add(Sk.Unit, Sk.Id);
			FLinearColor C, Ac;
			SkinColors(Sk.Unit, C, Ac);
			if (C != Sk.Color || Ac != Sk.Accent || ActiveSkin(Sk.Unit) != &Sk) bSkinned = false;
			if (APrismPiece* Pc = BuildUnitPiece(Sk.Unit, FVector(0.f, -30000.f, -30000.f))) { ++Built; Pc->Destroy(); }
			if (FMemory::Memcmp(Before.GetData(), &Def, sizeof(FUnitDef)) != 0) bBytes = false;
			SkinSel.Remove(Sk.Unit);
		}
		SkinSel = WasSel;
		const int32 NSkins = PrismData::Skins().Num(), NUnits = PrismData::SkinUnits().Num();
		FStep S; S.Name = TEXT("p4_skins_nostat");
		S.bPassed = bDefault && bBytes && bSkinned && Built == NSkins && NSkins == 17 && Ids.Num() == 17 && NUnits == 14 && FacetSum == 380;
		S.Detail = FString::Printf(TEXT("%d skins (%d unique ids) on %d units, Facet skins total %d (expect 17/17/14/380); FUnitDef bytes %s; default colours %s; skin colours %s; %d skinned pieces built"),
			NSkins, Ids.Num(), NUnits, FacetSum, bBytes ? TEXT("unchanged") : TEXT("CHANGED"), bDefault ? TEXT("ok") : TEXT("WRONG"), bSkinned ? TEXT("ok") : TEXT("WRONG"), Built);
		TestSteps.Add(S);
	}

	// p4_skin_roundtrip: SerializeMeta then ParseMeta keeps skin.owned, skin.sel, geode.*, mark.* and murk.seen;
	// unknown / non-Facet owned ids and mismatched selections are dropped on parse; PruneSkinSel drops an unowned
	// selection (a Feat not met) and keeps a bought one and a harvested Geode hue's.
	{
		FMeta M;
		M.Facets = 77;
		M.SkinsOwned = { TEXT("s.spit.obs"), TEXT("s.gat.rose") };
		M.SkinSel.Add(EUnit::Spitter, TEXT("s.spit.obs"));
		M.SkinSel.Add(EUnit::Glowbud, TEXT("s.bud.dawn"));
		M.SkinSel.Add(EUnit::Citadel, TEXT("s.cit.onyx"));
		M.Geode.HuesHarvested = 1 << 0;
		M.Geode.HighWater = 1234;
		M.Marks.Add(3, 0b11); M.Marks.Add(17, 0b1111);
		M.MurkSeen = 0x5ull | (1ull << 32);   // a bit past 31 too: the bestiary outgrew a uint32
		FMeta Back;
		PrismData::ParseMeta(PrismData::SerializeMeta(M), Back);
		const bool bTrip = Back.SkinsOwned == M.SkinsOwned && Back.SkinSel.OrderIndependentCompareEqual(M.SkinSel) && Back.Geode == M.Geode
			&& Back.Marks.OrderIndependentCompareEqual(M.Marks) && Back.MurkSeen == M.MurkSeen && Back.Facets == 77;
		FMeta Bad;
		PrismData::ParseMeta(FString::Printf(TEXT("skin.owned=s.spit.aur, bogus ,s.bud.moon\nskin.sel.%d=s.spit.obs\nskin.sel.%d=s.spit.obs\nskin.sel.x=s.spit.obs\nskin.sel.%d=nope\n"),
			(int32)EUnit::Spitter, (int32)EUnit::Glowbud, (int32)EUnit::Basalt), Bad);
		const bool bBad = Bad.SkinsOwned.Num() == 1 && Bad.SkinsOwned[0] == TEXT("s.bud.moon") && Bad.SkinSel.Num() == 1 && Bad.SkinSel.FindRef(EUnit::Spitter) == TEXT("s.spit.obs");
		FMeta P = Back;
		PrismData::PruneSkinSel(P, FFeatInputs());
		const bool bPrune = P.SkinSel.Num() == 2 && P.SkinSel.Contains(EUnit::Spitter) && P.SkinSel.Contains(EUnit::Glowbud) && !P.SkinSel.Contains(EUnit::Citadel);
		FFeatInputs Met; Met.LastLevelMarks = 1u << (int32)EDifficulty::Veteran;
		FMeta P2 = Back;
		PrismData::PruneSkinSel(P2, Met);
		const bool bFeat = P2.SkinSel.Contains(EUnit::Citadel);
		FStep S; S.Name = TEXT("p4_skin_roundtrip");
		S.bPassed = bTrip && bBad && bPrune && bFeat;
		S.Detail = FString::Printf(TEXT("Meta round-trip %s; malformed skin keys %s (%d owned, %d selected); unowned selection pruned %s (%d left, expect 2); Shatterpoint feat keeps it %s"),
			bTrip ? TEXT("ok") : TEXT("MISMATCH"), bBad ? TEXT("handled") : TEXT("WRONG"), Bad.SkinsOwned.Num(), Bad.SkinSel.Num(),
			bPrune ? TEXT("yes") : TEXT("NO"), P.SkinSel.Num(), bFeat ? TEXT("yes") : TEXT("NO"));
		TestSteps.Add(S);
	}
	// p4_names_clean: every Phase 4 name and blurb is in the game's own words. The trial denylist plus "hard" and
	// "insane", whole words only, over the new units, foes, skins, difficulties, Geode stages and hues.
	{
		static const TCHAR* Banned[] = { TEXT("zombie"), TEXT("zombies"), TEXT("plant"), TEXT("plants"), TEXT("sun"), TEXT("pea"), TEXT("peashooter"), // provenance:allow
			TEXT("wallnut"), TEXT("dave"), TEXT("brain"), TEXT("brains"), TEXT("lawn"), TEXT("shroom"), TEXT("crazy"), TEXT("garden"), // provenance:allow
			TEXT("hard"), TEXT("insane") };
		FString Bad;
		int32 Checked = 0;
		auto Check = [&](const FString& Str, const FString& What, bool bMustHave)
		{
			++Checked;
			if (Str.IsEmpty()) { if (bMustHave) Bad += FString::Printf(TEXT(" empty:%s"), *What); return; }
			TArray<FString> Words;
			FString Text = Str.ToLower();
			for (int32 k = 0; k < Text.Len(); ++k) if (!FChar::IsAlpha(Text[k])) Text[k] = TEXT(' ');
			Text.ParseIntoArrayWS(Words);
			for (const FString& Wd : Words)
				for (const TCHAR* B : Banned)
					if (Wd == B) Bad += FString::Printf(TEXT(" %s:%s"), *What, B);
		};
		int32 NU = 0, NE = 0;
		for (int32 u = (int32)EUnit::Frostwick; u < (int32)EUnit::Count; ++u, ++NU)
		{
			const FUnitDef& Ud = PrismData::Unit((EUnit)u);
			Check(Ud.Name, FString::Printf(TEXT("unit%d"), u), true);
			Check(Ud.Blurb, Ud.Name + TEXT(".blurb"), true);
		}
		for (int32 e = (int32)EEnemy::Gleamhoarder; e < (int32)EEnemy::Count; ++e, ++NE)
		{
			const FEnemyDef& Ed = PrismData::Enemy((EEnemy)e);
			Check(Ed.Name, FString::Printf(TEXT("foe%d"), e), true);
			Check(Ed.Blurb, Ed.Name + TEXT(".blurb"), true);
		}
		for (const FSkinDef& Sk : PrismData::Skins()) { Check(Sk.Name, Sk.Id, true); Check(Sk.Id, Sk.Id + TEXT(".id"), true); }
		for (const FKeepDef& Kd : PrismData::Keepsakes()) { Check(Kd.Name, Kd.Id, true); Check(Kd.Text, Kd.Id + TEXT(".text"), true); }
		for (int32 c = 0; c < 8; ++c) { const FString Ct = CoachText(c); if (!Ct.IsEmpty()) Check(Ct, FString::Printf(TEXT("coach%d"), c), true); }   // the First Light guide
		for (int32 d = 0; d < (int32)EDifficulty::Count; ++d)
		{
			const FDifficultyDef& Dd = PrismData::Difficulty((EDifficulty)d);
			Check(Dd.Name, FString::Printf(TEXT("diff%d"), d), true);
			Check(Dd.Blurb, Dd.Name + TEXT(".blurb"), true);
		}
		for (int32 g = 0; g < 4; ++g) Check(PrismData::GeodeStageName(g), FString::Printf(TEXT("stage%d"), g), true);
		for (int32 h = 0; h < PrismData::GeodeHues; ++h) Check(PrismData::GeodeHueName(h), FString::Printf(TEXT("hue%d"), h), true);
		for (int32 Lv = 0; Lv < PrismData::Levels().Num(); ++Lv)
			for (const FCrestDef& Cd : PrismData::LevelCrests(Lv))
			{
				Check(PrismData::CrestText(Cd), FString::Printf(TEXT("crest%d"), Lv), true);
				Check(PrismData::CrestShort(Cd, FCrestRun()), FString::Printf(TEXT("crest%d.pip"), Lv), true);
			}
		// content breadth: every board's name and rule, the Emberwaste / Driftspan levels' names and blurbs,
		// and the two new world bosses' names and phase shouts
		for (int32 b = 0; b < (int32)EBoard::Count; ++b)
		{
			Check(PrismData::Board((EBoard)b).Name, FString::Printf(TEXT("board%d"), b), true);
			Check(PrismData::Board((EBoard)b).Rule, FString::Printf(TEXT("board%d.rule"), b), true);
		}
		int32 NW = 0;
		for (int32 Lv = PrismData::ClassicLevels; Lv < PrismData::Levels().Num(); ++Lv, ++NW)
		{
			Check(PrismData::Levels()[Lv].Name, FString::Printf(TEXT("level%d"), Lv), true);
			Check(PrismData::Levels()[Lv].Blurb, FString::Printf(TEXT("level%d.blurb"), Lv), true);
		}
		for (int32 b = 7; b < PrismData::Bosses().Num(); ++b)
		{
			Check(PrismData::Bosses()[b].Name, FString::Printf(TEXT("boss%d"), b), true);
			for (const FBossPhase& Ph : PrismData::Bosses()[b].Phases) Check(Ph.Shout, PrismData::Bosses()[b].Name + TEXT(".shout"), true);
		}
		// level objectives: every goal's name, and every level's objective line
		for (int32 g = 0; g <= (int32)ELevelGoal::NoProducers; ++g) Check(PrismData::GoalName((ELevelGoal)g), FString::Printf(TEXT("goal%d"), g), true);
		for (int32 Lv = 0; Lv < PrismData::Levels().Num(); ++Lv) Check(PrismData::GoalText(PrismData::Levels()[Lv]), FString::Printf(TEXT("level%d.goal"), Lv), true);
		// riddles: every puzzle's name, objective line and picker blurb
		for (int32 p = 0; p < PrismData::Puzzles().Num(); ++p)
		{
			const FPuzzleDef& Pd = PrismData::Puzzles()[p];
			Check(Pd.Name, FString::Printf(TEXT("riddle%d"), p), true);
			Check(Pd.Goal, Pd.Name + TEXT(".goal"), true);
			Check(Pd.Blurb, Pd.Name + TEXT(".blurb"), true);
		}
		FStep S; S.Name = TEXT("p4_names_clean");
		S.bPassed = NU == 26 && NE == 27 && NW == 12 && PrismData::Skins().Num() == 17 && Bad.IsEmpty();
		S.Detail = FString::Printf(TEXT("%d strings (%d units (26), %d foes (27), %d skins, %d difficulties, 4 stages, %d hues, %d boards, %d new-world levels (12)); problems:%s"),
			Checked, NU, NE, PrismData::Skins().Num(), (int32)EDifficulty::Count, PrismData::GeodeHues, (int32)EBoard::Count, NW, Bad.IsEmpty() ? TEXT(" none") : *Bad);
		TestSteps.Add(S);
	}

	// provenance_clean: no loaded name or text, and no project doc, carries a term borrowed from another game or a
	// leftover reverse-engineering address. Substring match, so compounds and plurals are caught too. Lines that
	// must spell a term (denylists, the save-name migration) carry the marker provenance:allow and are skipped.
	{
		static const TCHAR* Tokens[] = { TEXT("zombie"), TEXT("peashooter"), TEXT("pult"), TEXT("wallnut"), TEXT("lawn"), TEXT("plant"), // provenance:allow
			TEXT("pvz"), TEXT("chomper"), TEXT("gargantuar"), TEXT("sunflower"), TEXT("cabbage"), TEXT("0x18"), TEXT("decomp"), TEXT("mechanics.json") }; // provenance:allow
		const FString Marker = TEXT("provenance:allow");
		FString Bad;
		int32 NStr = 0, NFiles = 0, NLines = 0;
		auto Scan = [&](const FString& Str, const FString& What)
		{
			++NStr;
			if (Str.Contains(Marker)) return;
			const FString L = Str.ToLower();
			for (const TCHAR* T : Tokens)
				if (L.Contains(T)) Bad += FString::Printf(TEXT(" %s:%s"), *What, T);
		};
		for (int32 u = 1; u < (int32)EUnit::Count; ++u)
		{
			const FUnitDef& Ud = PrismData::Unit((EUnit)u);
			Scan(Ud.Name, FString::Printf(TEXT("unit%d"), u));
			Scan(Ud.Blurb, Ud.Name + TEXT(".blurb"));
		}
		for (int32 e = 0; e < (int32)EEnemy::Count; ++e)
		{
			const FEnemyDef& Ed = PrismData::Enemy((EEnemy)e);
			Scan(Ed.Name, FString::Printf(TEXT("foe%d"), e));
			Scan(Ed.Blurb, Ed.Name + TEXT(".blurb"));
		}
		for (int32 L = 0; L < PrismData::Levels().Num(); ++L)
		{
			Scan(PrismData::Levels()[L].Name, FString::Printf(TEXT("level%d"), L));
			Scan(PrismData::Levels()[L].Blurb, FString::Printf(TEXT("level%d.blurb"), L));
		}
		for (int32 b = 0; b < (int32)EBoard::Count; ++b)
		{
			Scan(PrismData::Board((EBoard)b).Name, FString::Printf(TEXT("board%d"), b));
			Scan(PrismData::Board((EBoard)b).Rule, FString::Printf(TEXT("board%d.rule"), b));
		}
		for (const FBossDef& Bo : PrismData::Bosses())
		{
			Scan(Bo.Name, TEXT("boss"));
			for (const FBossPhase& Ph : Bo.Phases) Scan(Ph.Shout, Bo.Name + TEXT(".shout"));
		}
		for (const FTrialDef& Tr : PrismData::Trials()) { Scan(Tr.Name, Tr.Id); Scan(Tr.Blurb, Tr.Id + TEXT(".blurb")); }
		for (const FPuzzleDef& Pz : PrismData::Puzzles()) { Scan(Pz.Name, TEXT("puzzle")); Scan(Pz.Goal, Pz.Name + TEXT(".goal")); Scan(Pz.Blurb, Pz.Name + TEXT(".blurb")); }
		for (const FSkinDef& Sk : PrismData::Skins()) { Scan(Sk.Name, Sk.Id); Scan(Sk.Id, Sk.Id + TEXT(".id")); }
		for (const FKeepDef& Kd : PrismData::Keepsakes()) { Scan(Kd.Name, Kd.Id); Scan(Kd.Text, Kd.Id + TEXT(".text")); }
		for (int32 c = 0; c < 8; ++c) { const FString Ct = CoachText(c); if (!Ct.IsEmpty()) Scan(Ct, FString::Printf(TEXT("coach%d"), c)); }   // the First Light guide
		for (int32 d = 0; d < (int32)EDifficulty::Count; ++d)
		{
			const FDifficultyDef& Dd = PrismData::Difficulty((EDifficulty)d);
			Scan(Dd.Name, FString::Printf(TEXT("diff%d"), d));
			Scan(Dd.Blurb, Dd.Name + TEXT(".blurb"));
		}
		for (int32 m = 0; m < (int32)EMutator::Count; ++m) Scan(PrismData::Mutator((EMutator)m).Name, FString::Printf(TEXT("mutator%d"), m));
		for (int32 r = 0; r < PrismData::Recipes().Num(); ++r) Scan(PrismData::RecipeKey(r), FString::Printf(TEXT("recipe%d"), r));
		for (int32 t = 0; t < PrismData::Triads().Num(); ++t) Scan(PrismData::TriadKey(t), FString::Printf(TEXT("triad%d"), t));
		for (int32 k = 0; k < PrismData::NumItems; ++k) { Scan(PrismData::ItemName(k), TEXT("item")); Scan(PrismData::ItemEffect(k), TEXT("item.effect")); }
		for (int32 Lv = 0; Lv < PrismData::Levels().Num(); ++Lv)
			for (const FCrestDef& Cd : PrismData::LevelCrests(Lv)) { Scan(PrismData::CrestText(Cd), TEXT("crest")); Scan(PrismData::CrestShort(Cd, FCrestRun()), TEXT("crest.pip")); }
		for (int32 g = 0; g <= (int32)ELevelGoal::NoProducers; ++g) Scan(PrismData::GoalName((ELevelGoal)g), TEXT("goal"));
		for (int32 Lv = 0; Lv < PrismData::Levels().Num(); ++Lv) Scan(PrismData::GoalText(PrismData::Levels()[Lv]), FString::Printf(TEXT("level%d.goal"), Lv));
		// the project's own docs, when they sit next to the game (a source checkout; a packaged build has none)
		TArray<FString> Docs;
		const FString Root = FPaths::ProjectDir();
		IFileManager::Get().FindFiles(Docs, *(Root / TEXT("*.md")), true, false);
		TArray<FString> More;
		IFileManager::Get().FindFiles(More, *(Root / TEXT("Docs") / TEXT("*.md")), true, false);
		for (FString& M : More) M = TEXT("Docs/") + M;
		Docs.Append(More);
		if (FPaths::FileExists(Root / TEXT("mechanics.json"))) Bad += TEXT(" file:mechanics.json"); // provenance:allow
		for (const FString& D : Docs)
		{
			FString Text;
			if (!FFileHelper::LoadFileToString(Text, *(Root / D))) continue;
			++NFiles;
			TArray<FString> Lines;
			Text.ParseIntoArrayLines(Lines, false);
			for (int32 i = 0; i < Lines.Num(); ++i)
			{
				++NLines;
				if (Lines[i].Contains(Marker)) continue;
				const FString L = Lines[i].ToLower();
				for (const TCHAR* T : Tokens)
					if (L.Contains(T)) Bad += FString::Printf(TEXT(" %s:%d:%s"), *D, i + 1, T);
			}
		}
		// a Discovered.csv written before the -sling rename still credits the same recipe
		int32 Ri = -1;
		for (int32 r = 0; r < PrismData::Recipes().Num() && Ri < 0; ++r) if (PrismData::RecipeKey(r).Contains(TEXT("sling"))) Ri = r;
		bool bMigrated = false;
		if (Ri >= 0)
		{
			const FString OldKey = PrismData::RecipeKey(Ri).Replace(TEXT("sling"), TEXT("pult"), ESearchCase::CaseSensitive); // provenance:allow
			TArray<bool> Fused;
			PrismData::ParseDiscovered({ TEXT("#v2"), OldKey }, Fused);
			bMigrated = Fused.IsValidIndex(Ri) && Fused[Ri];
		}
		if (Bad.Len() > 600) Bad = Bad.Left(600) + TEXT(" ...");
		FStep S; S.Name = TEXT("provenance_clean");
		S.bPassed = Bad.IsEmpty() && bMigrated && NStr > 100;
		S.Detail = FString::Printf(TEXT("%d data strings, %d docs (%d lines) scanned; old-save key migrates: %s; problems:%s"),
			NStr, NFiles, NLines, bMigrated ? TEXT("yes") : TEXT("no"), Bad.IsEmpty() ? TEXT(" none") : *Bad);
		TestSteps.Add(S);
	}

	// ---- content breadth: the new riddles (grouped by world) and the Weavechain and Pylon Relay curios. Every case
	// runs on a wiped board; the RNG streams, the Codex and foe-sighting records and the board are restored after.
	{
		const FRandomStream SavedRng = Rng, SavedBossRng = BossRng, SavedBeltRng = BeltRng, SavedTrialRng = TrialRng;
		const TArray<bool> WasDiscovered = Discovered, WasTriadDiscovered = TriadDiscovered;
		const int32 WasNewlyDiscovered = NewlyDiscovered, WasPuzzleIndex = PuzzleIndex, WasTrialIndex = TrialIndex, WasScroll = PuzzleScroll;
		const uint64 WasMurkSeen = MurkSeen, WasRunMurkSeen = RunMurkSeen;
		const bool WasPuzzleOpen = bPuzzle;
		const EBoard WasBoard = CurBoard;
		const int32 WasCols = FieldCols;
		const EMode WasMode = Mode;
		const EPhase WasPhase = Phase;
		auto PlayCard = [this](EUnit U, int32 r, int32 c)
		{
			const int32 Card = PrismData::CardUnits().IndexOfByKey(U);
			if (Card == INDEX_NONE || !CardAllowed(Card) || CardCooldown[Card] > 0.f) return false;
			SelectedCard = Card;
			const bool bOk = DropUnit(r, c, false);
			SelectedCard = -1;
			return bOk;
		};
		auto IsRefractor = [](EUnit U) { return U == EUnit::Splitbend || U == EUnit::Ardentbend || U == EUnit::Slowbend; };
		const TArray<FPuzzleDef>& All = PrismData::Puzzles();
		const TArray<int32>& Order = PrismData::PuzzleOrder();

		{
			// riddles_breadth: twelve or more riddles carry a known answer; each is a legal board in its own world
			// (cells in bounds, off broken columns and vents, cards from its loadout) and teaches a newer foe or a
			// refractor; the picker order groups the riddles by world, and its scroll stays inside the list
			int32 NAnswer = 0;
			FString Bad;
			auto CellOk = [this, &Bad](const FPuzzleDef& P, const FPuzzlePlace& Pl, const TCHAR* What)
			{
				if (Pl.Row < 0 || Pl.Row >= Rows || Pl.Col < 0 || Pl.Col >= FieldCols) { Bad += FString::Printf(TEXT(" %s:%s out of bounds;"), *P.Name, What); return; }
				if (IsBrokenCol(Pl.Col)) Bad += FString::Printf(TEXT(" %s:%s on a broken column;"), *P.Name, What);
				for (const FVent& V : Vents) if (V.Row == Pl.Row && V.Col == Pl.Col) Bad += FString::Printf(TEXT(" %s:%s on a vent;"), *P.Name, What);
			};
			for (const FPuzzleDef& P : All)
			{
				if (P.Answer.Num() == 0) continue;
				++NAnswer;
				ClearRun();
				FieldCols = Cols; CampaignLevel = -1; CurBoard = P.Board;
				SetupHazards();
				bool bTeaches = false;
				for (int32 L : P.Loadout)
				{
					if (!PrismData::CardUnits().IsValidIndex(L)) { Bad += FString::Printf(TEXT(" %s: loadout %d;"), *P.Name, L); continue; }
					if (IsRefractor(PrismData::CardUnits()[L])) bTeaches = true;
				}
				for (const FPuzzleSpawn& Sp : P.Script)
				{
					if (Sp.Row < 0 || Sp.Row >= Rows) Bad += FString::Printf(TEXT(" %s: script lane %d;"), *P.Name, Sp.Row);
					if (uint8(Sp.Type) >= uint8(EEnemy::Slagmite)) bTeaches = true;
				}
				if (!bTeaches) Bad += FString::Printf(TEXT(" %s: no newer foe or refractor;"), *P.Name);
				if (P.Name.IsEmpty() || P.Goal.IsEmpty() || P.Blurb.IsEmpty()) Bad += TEXT(" a riddle lacks a name, goal or blurb;");
				for (const FPuzzlePlace& Pl : P.Preplaced) CellOk(P, Pl, TEXT("preplaced"));
				for (const FPuzzlePlace& Pl : P.Answer)
				{
					CellOk(P, Pl, TEXT("answer"));
					const int32 Card = PrismData::CardUnits().IndexOfByKey(Pl.Unit);
					if (Card == INDEX_NONE || !P.Loadout.Contains(Card)) Bad += FString::Printf(TEXT(" %s: answer card %s not in its loadout;"), *P.Name, *PrismData::Unit(Pl.Unit).Name);
				}
			}
			// the picker order: a permutation of every riddle, world by world
			bool bPerm = Order.Num() == All.Num(), bGrouped = true;
			TArray<bool> Hit; Hit.Init(false, All.Num());
			for (int32 k = 0; k < Order.Num(); ++k)
			{
				if (!All.IsValidIndex(Order[k]) || Hit[Order[k]]) { bPerm = false; continue; }
				Hit[Order[k]] = true;
				if (k > 0 && All.IsValidIndex(Order[k - 1]) && uint8(All[Order[k - 1]].Board) > uint8(All[Order[k]].Board)) bGrouped = false;
			}
			// the scroll: clamped to 0..max, and the last page shows the last riddle
			bPuzzle = true; PuzzleScroll = 0;
			ScrollPuzzles(-5);
			const bool bLow = PuzzleScroll == 0;
			ScrollPuzzles(1000);
			const bool bHigh = PuzzleScroll == PuzzleMaxScroll() && PuzzleMaxScroll() > 0 && PuzzleScroll + PuzzleRowsVisible == Order.Num();
			bPuzzle = WasPuzzleOpen; PuzzleScroll = WasScroll;
			if (Bad.Len() > 600) Bad = Bad.Left(600) + TEXT(" ...");
			FStep S; S.Name = TEXT("riddles_breadth");
			S.bPassed = All.Num() >= 18 && NAnswer >= 12 && Bad.IsEmpty() && bPerm && bGrouped && bLow && bHigh;
			S.Detail = FString::Printf(TEXT("%d riddles, %d with a known answer (want 12+); picker order a permutation %s, grouped by world %s; scroll clamps low %s, high %s (max %d, %d rows shown); problems:%s"),
				All.Num(), NAnswer, bPerm ? TEXT("ok") : TEXT("NO"), bGrouped ? TEXT("ok") : TEXT("NO"), bLow ? TEXT("ok") : TEXT("NO"), bHigh ? TEXT("ok") : TEXT("NO"),
				PuzzleMaxScroll(), PuzzleRowsVisible, Bad.IsEmpty() ? TEXT(" none") : *Bad);
			TestSteps.Add(S);
		}
		{
			// riddles_solvable: every riddle with a known answer is played from StartPuzzle with real card drops in
			// the answer's order (each drop waits for its glow and cooldown, every mote is gathered) until the board resolves
			int32 NSolved = 0, NTried = 0;
			FString Log;
			for (int32 i = 0; i < All.Num(); ++i)
			{
				const FPuzzleDef& P = All[i];
				if (P.Answer.Num() == 0) continue;
				++NTried;
				StartPuzzle(i);
				Banner.Empty();
				int32 Next = 0;
				float T = 0.f;
				for (; T < 180.f && Phase == EPhase::Playing; T += 0.05f)
				{
					for (FMote& M : Motes) if (!M.bDead) CollectMote(M);
					if (Next < P.Answer.Num() && PlayCard(P.Answer[Next].Unit, P.Answer[Next].Row, P.Answer[Next].Col)) ++Next;
					Simulate(0.05f);
				}
				int32 Breached = 0;
				for (int32 r = 0; r < Rows; ++r) if (LanesBreached & (1 << r)) ++Breached;
				const bool bWon = Phase == EPhase::Won && Next == P.Answer.Num() && Breached == 0;
				if (bWon) ++NSolved;
				FString Left;
				if (Phase == EPhase::Playing)
					for (const FEnemy& E : Enemies)
						if (!E.bDead) Left += FString::Printf(TEXT(" %s r%d x%.2f hp%.0f%s"), *PrismData::Enemy(E.Type).Name, E.Row, E.X, E.HP, E.bBiting ? TEXT(" biting") : TEXT(""));
				Log += FString::Printf(TEXT(" %s(%s) %s %d/%d drops %.0fs%s%s;"), *P.Name, *PrismData::Board(P.Board).Name,
					bWon ? TEXT("solved") : (Phase == EPhase::Lost ? TEXT("LOST") : TEXT("UNRESOLVED")), Next, P.Answer.Num(), T,
					Breached > 0 ? *FString::Printf(TEXT(", %d pylon(s) spent"), Breached) : TEXT(""),
					Left.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" [alive:%s, %d still to come]"), *Left, Pending.Num()));
			}
			FStep S; S.Name = TEXT("riddles_solvable");
			S.bPassed = NTried >= 12 && NSolved == NTried;
			S.Detail = FString::Printf(TEXT("%d of %d riddles solved by their known answer:%s"), NSolved, NTried, *Log);
			TestSteps.Add(S);
		}

		int32 WeaveIdx = -1, RelayIdx = -1;
		for (int32 i = 0; i < PrismData::Trials().Num(); ++i)
		{
			if (PrismData::Trials()[i].Curio == ECurio::Weavechain) WeaveIdx = i;
			if (PrismData::Trials()[i].Curio == ECurio::PylonRelay) RelayIdx = i;
		}
		{
			// Batch E: a riddle or a trial started with every title panel open closes them all, like StartMode
			bool* const Panels[] = { &bHelp, &bScores, &bGraphics, &bDifficulty, &bPuzzle, &bCampaign, &bShop, &bModes, &bGeode, &bWardrobe };
			int32 OpenPuzzle = -1, OpenTrial = -1;
			if (All.Num() > 0)
			{
				for (bool* B : Panels) *B = true;
				StartPuzzle(0); Banner.Empty();
				OpenPuzzle = 0; for (bool* B : Panels) if (*B) ++OpenPuzzle;
			}
			if (PrismData::Trials().Num() > 0)
			{
				for (bool* B : Panels) *B = true;
				StartTrial(0); Banner.Empty();
				OpenTrial = 0; for (bool* B : Panels) if (*B) ++OpenTrial;
			}
			for (bool* B : Panels) *B = false;
			FStep S; S.Name = TEXT("riddle_trial_close_overlays");
			S.bPassed = OpenPuzzle == 0 && OpenTrial == 0;
			S.Detail = FString::Printf(TEXT("all 10 title panels open: StartPuzzle leaves %d open, StartTrial leaves %d (expect 0 and 0)"), OpenPuzzle, OpenTrial);
			TestSteps.Add(S);
		}
		{
			// trial_board_hazards: every trial lays its world's own hazards (Emberwaste vents, Driftspan broken-column
			// seals) exactly as the board defines them, like a campaign run or a riddle on that world
			int32 NBad = 0;
			FString Log;
			for (int32 i = 0; i < PrismData::Trials().Num(); ++i)
			{
				StartTrial(i);
				Banner.Empty();
				TArray<FIntPoint> WantV; TArray<int32> WantB;
				PrismData::BoardHazards(CurBoard, nullptr, FieldCols, WantV, WantB);
				int32 Seals = 0;
				for (const FRuleTile& R : BoardRules) if (R.Owner == CausewaySealOwner) ++Seals;
				if (Vents.Num() != WantV.Num() || BrokenCols != WantB || Seals != WantB.Num())
				{
					++NBad;
					Log += FString::Printf(TEXT(" %s: %d/%d vents, %d/%d broken, %d seals;"), *PrismData::Trials()[i].Name, Vents.Num(), WantV.Num(), BrokenCols.Num(), WantB.Num(), Seals);
				}
			}
			FStep S; S.Name = TEXT("trial_board_hazards");
			S.bPassed = PrismData::Trials().Num() > 0 && NBad == 0;
			S.Detail = FString::Printf(TEXT("%d trials started, %d with hazards differing from their board's:%s"), PrismData::Trials().Num(), NBad, NBad == 0 ? TEXT(" none") : *Log);
			TestSteps.Add(S);
		}
		{
			// curio_weavechain: the shortest chain (Glowbud x3 to a Sunwell; Spitter, Glowbud, Flare to a Solspire; the glove
			// joins them) raises the Lumenarch in 6 counted drops and wins; a spent budget refuses the next drop and loses
			bool bChain = false, bCounted = false, bGloveFree = false, bWon = false, bRefused = false, bLost = false, bGlovePin = false;
			int32 Drops = 0, Landed = 0;
			if (WeaveIdx >= 0)
			{
				const FTrialDef& T = PrismData::Trials()[WeaveIdx];
				StartTrial(WeaveIdx);
				Banner.Empty();
				Glow = 5000.f;
				const struct { EUnit U; int32 C; } Steps[] = {
					{ EUnit::Glowbud, 0 }, { EUnit::Glowbud, 0 }, { EUnit::Glowbud, 0 },
					{ EUnit::Spitter, 2 }, { EUnit::Glowbud, 2 }, { EUnit::Flare, 2 } };
				for (const auto& St : Steps)
				{
					for (float& Cd : CardCooldown) Cd = 0.f;
					if (PlayCard(St.U, 2, St.C)) ++Landed;
				}
				bChain = Landed == 6 && Grid[2][0].Type == EUnit::Sunwell && Grid[2][2].Type == EUnit::Solspire;
				Drops = WeaveDrops;
				bCounted = WeaveDrops == 6;
				bGlove = true;
				TryPlace(2, 0);
				TryPlace(2, 2);
				if (bGlove) GloveReturn();
				bGlove = false;
				bGloveFree = WeaveDrops == 6 && WeaveTargetUp();
				TickTrial(0.1f);
				bWon = Phase == EPhase::Won;
				// a spent budget: the next drop is refused, nothing stands to join, so the curio is lost
				StartTrial(WeaveIdx);
				Banner.Empty();
				Glow = 5000.f;
				WeaveDrops = T.Par;
				for (float& Cd : CardCooldown) Cd = 0.f;
				bRefused = !PlayCard(EUnit::Glowbud, 1, 0) && Grid[1][0].Type == EUnit::None && WeaveDrops == T.Par;
				TickTrial(0.1f);
				bLost = Phase == EPhase::Lost;
				// the early loss trusts WeaveGloveCanFinish: every Weavechain target must be a glove-joinable ultimate
				// (an open pair recipe of two apexes), one half alone is not finishable, both halves on two cells are
				bGlovePin = true;
				for (const FTrialDef& W : PrismData::Trials())
				{
					if (W.Curio != ECurio::Weavechain) continue;
					bool bPair = false;
					for (const FRecipe& R : PrismData::Recipes())
					{
						const int32 Ri = PrismData::RecipeIndex(R.A, R.B);   // the same open-recipe lookup a glove drop uses
						if (R.Result == W.Target && Ri >= 0 && PrismData::Recipes()[Ri].Result == W.Target && PrismData::Tier(R.A) == 2 && PrismData::Tier(R.B) == 2) bPair = true;
					}
					if (!bPair || PrismData::Tier(W.Target) != 3) bGlovePin = false;
				}
				StartTrial(WeaveIdx);
				Banner.Empty();
				const FRecipe* Half = nullptr;
				for (const FRecipe& R : PrismData::Recipes()) if (R.Result == T.Target) { Half = &R; break; }
				if (Half)
				{
					PlaceUnit(2, 0, Half->A);
					const bool bOneHalf = WeaveGloveCanFinish();
					if (Half->B != Half->A) PlaceUnit(2, 2, Half->B);
					else PlaceUnit(2, 2, Half->A);
					const bool bBoth = WeaveGloveCanFinish();
					if (bOneHalf || !bBoth) bGlovePin = false;
				}
				else bGlovePin = false;
			}
			FStep S; S.Name = TEXT("curio_weavechain");
			S.bPassed = WeaveIdx >= 0 && bChain && bCounted && bGloveFree && bWon && bRefused && bLost && bGlovePin;
			S.Detail = FString::Printf(TEXT("trial found %s; 6-drop chain built %s (%d landed, %d counted); glove join is free and raises the ultimate %s; won %s; spent budget refuses a drop %s and loses %s; glove-finish check pinned (apex pair target, one half alone not finishable) %s"),
				WeaveIdx >= 0 ? TEXT("ok") : TEXT("NO"), bChain ? TEXT("ok") : TEXT("NO"), Landed, Drops, bGloveFree ? TEXT("ok") : TEXT("NO"),
				bWon ? TEXT("ok") : TEXT("NO"), bRefused ? TEXT("ok") : TEXT("NO"), bLost ? TEXT("ok") : TEXT("NO"), bGlovePin ? TEXT("ok") : TEXT("NO"));
			TestSteps.Add(S);
		}
		{
			// curio_pylonrelay: the spark walks its lane, hops to the next open lane at the far edge and turns back;
			// a foe on its tile holds it and drains it; running every lane wins, a drained spark loses
			bool bWalks = false, bHop = false, bStall = false, bWin = false, bLose = false;
			int32 Need = 0;
			if (RelayIdx >= 0)
			{
				StartTrial(RelayIdx);
				Banner.Empty();
				Need = RelayLegsNeeded();
				const int32 Row0 = RelayRow;
				const float X0 = RelayX;
				TickRelay(1.f);
				bWalks = RelayX > X0 && RelayRow == Row0 && RelayLegs == 0;
				RelayX = float(FieldCols) - 0.55f;
				TickRelay(0.5f);
				bHop = RelayLegs == 1 && RelayRow != Row0 && TrialRowOpen(RelayRow) && RelayDir < 0 && Phase == EPhase::Playing;
				FEnemy& E = SpawnEnemy(EEnemy::Murkling, RelayRow, RelayX);
				E.X = RelayX;
				const float HP0 = RelayHP, XS = RelayX;
				TickRelay(1.f);
				bStall = bRelayStalled && RelayHP < HP0 && RelayX == XS;
				Enemies.Reset();
				// every leg but the last run: the next edge wins
				RelayLegs = Need - 1;
				RelayX = RelayDir > 0 ? float(FieldCols) - 0.55f : 0.55f;
				TickRelay(0.5f);
				bWin = Phase == EPhase::Won;
				// a drained spark: one foe on its tile and almost nothing left
				StartTrial(RelayIdx);
				Banner.Empty();
				FEnemy& E2 = SpawnEnemy(EEnemy::Murkling, RelayRow, RelayX);
				E2.X = RelayX;
				RelayHP = 0.01f;
				TickRelay(1.f);
				bLose = Phase == EPhase::Lost && RelayHP <= 0.f;
			}
			FStep S; S.Name = TEXT("curio_pylonrelay");
			S.bPassed = RelayIdx >= 0 && Need >= 2 && bWalks && bHop && bStall && bWin && bLose;
			S.Detail = FString::Printf(TEXT("trial found %s, %d legs; spark walks %s; edge hop to the next open lane %s; a foe on its tile stalls and drains it %s; last leg wins %s; drained spark loses %s"),
				RelayIdx >= 0 ? TEXT("ok") : TEXT("NO"), Need, bWalks ? TEXT("ok") : TEXT("NO"), bHop ? TEXT("ok") : TEXT("NO"),
				bStall ? TEXT("ok") : TEXT("NO"), bWin ? TEXT("ok") : TEXT("NO"), bLose ? TEXT("ok") : TEXT("NO"));
			TestSteps.Add(S);
		}
		// ---- Weave Depth: each ultimate's signature rule, run on a real board, against its parent apex ----
		auto WipeBoard = [this]()
		{
			ClearRun();
			Banner.Empty();
			Phase = EPhase::Playing; Mode = EMode::Standard; CampaignLevel = -1;
			FieldCols = Cols; CurBoard = EBoard::Day; Glow = 5000.f;
		};
		auto UltFoe = [this](int32 Row, float X) -> int32
		{
			SpawnEnemy(EEnemy::Murkling, Row, X);
			const int32 i = Enemies.Num() - 1;
			Enemies[i].HP = Enemies[i].MaxHP = 100000.f;   // a sturdy target, so every hit can be measured
			return i;
		};
		{
			// ult_sunbank: a Lumenarch banks its three glow drops (no motes), then the third fires a lane beam and pays the bank;
			// a Sunwell drops its motes and never beams
			auto RunGlow = [&](EUnit U, int32& OutMotes, float& OutDrop, float& OutGlow)
			{
				WipeBoard();
				PlaceUnit(2, 0, U);
				const int32 F = UltFoe(2, 7.f);
				const float G0 = Glow, H0 = Enemies[F].HP;
				for (int32 k = 0; k < 500; ++k) { Enemies[F].X = 7.f; TickDefenders(0.1f); }
				OutMotes = Motes.Num(); OutDrop = H0 - Enemies[F].HP; OutGlow = Glow - G0;
			};
			int32 LM = 0, SM = 0; float LD = 0.f, SD = 0.f, LG = 0.f, SG = 0.f;
			RunGlow(EUnit::Lumenarch, LM, LD, LG);
			RunGlow(EUnit::Sunwell, SM, SD, SG);
			const float Want = float(FMath::RoundToInt(270.f * ActiveDiff().GlowMult));
			FStep S; S.Name = TEXT("ult_sunbank");
			S.bPassed = LM == 0 && FMath::IsNearlyEqual(LD, PrismConst::SunbankBeamDamage, 0.5f) && FMath::IsNearlyEqual(LG, Want, 0.5f)
				&& SM >= 9 && SD == 0.f && SG == 0.f;
			S.Detail = FString::Printf(TEXT("Lumenarch over 50 s: %d motes, beam hit the foe %.0f, bank paid %.0f glow (want %.0f); Sunwell: %d motes, foe hit %.0f, glow %.0f"),
				LM, LD, LG, Want, SM, SD, SG);
			TestSteps.Add(S);
		}
		{
			// ult_wardshare: a Murkling bites a Basalt beside an Aegisfold - each takes half; beside a Bulwark the Basalt takes it all;
			// a bitten Aegisfold never shares onto the Aegisfold beside it
			auto RunWard = [&](EUnit Guard, float& OutWall, float& OutGuard)
			{
				WipeBoard();
				PlaceUnit(2, 3, EUnit::Basalt);
				PlaceUnit(1, 3, Guard);
				UltFoe(2, 4.f);
				const float W0 = Grid[2][3].HP, A0 = Grid[1][3].HP;
				for (int32 k = 0; k < 30; ++k) TickEnemies(0.1f);
				OutWall = W0 - Grid[2][3].HP; OutGuard = A0 - Grid[1][3].HP;
			};
			float AW = 0.f, AG = 0.f, BW = 0.f, BG = 0.f;
			RunWard(EUnit::Aegisfold, AW, AG);
			RunWard(EUnit::Bulwark, BW, BG);
			WipeBoard();
			PlaceUnit(2, 3, EUnit::Aegisfold);
			PlaceUnit(1, 3, EUnit::Aegisfold);
			UltFoe(2, 4.f);
			const float S0 = Grid[2][3].HP, N0 = Grid[1][3].HP;
			for (int32 k = 0; k < 30; ++k) TickEnemies(0.1f);
			const float SelfLoss = S0 - Grid[2][3].HP, NextLoss = N0 - Grid[1][3].HP;
			FStep S; S.Name = TEXT("ult_wardshare");
			S.bPassed = AW > 0.f && FMath::IsNearlyEqual(AW, AG, 0.01f) && BW > 0.f && BG == 0.f && FMath::IsNearlyEqual(BW, AW + AG, 0.01f)
				&& SelfLoss > 0.f && NextLoss == 0.f;
			S.Detail = FString::Printf(TEXT("bites on a Basalt beside an Aegisfold: Basalt -%.0f, Aegisfold -%.0f; beside a Bulwark: Basalt -%.0f, Bulwark -%.0f; a bitten Aegisfold -%.0f, its Aegisfold neighbour -%.0f"),
				AW, AG, BW, BG, SelfLoss, NextLoss);
			TestSteps.Add(S);
		}
		{
			// ult_emberbed: a Cinderfall's real lobbed shell leaves its impact tile burning, and the tile scorches a foe on it;
			// a Cindermortar's shell lands and leaves nothing
			auto RunLob = [&](EUnit U, float& OutShell, int32& OutEmbers, int32& OutCol)
			{
				WipeBoard();
				PlaceUnit(2, 0, U);
				const int32 F = UltFoe(2, 5.5f);
				const float H0 = Enemies[F].HP;
				for (int32 k = 0; k < 120 && EmberTiles.Num() == 0 && Enemies[F].HP == H0; ++k)
				{
					Enemies[F].X = 5.5f;
					TickDefenders(0.05f);
					TickBolts(0.05f);
				}
				OutShell = H0 - Enemies[F].HP; OutEmbers = EmberTiles.Num(); OutCol = EmberTiles.Num() > 0 ? EmberTiles[0].Col : -1;
			};
			float CS = 0.f, MS = 0.f; int32 CE = 0, ME = 0, CC = -1, MC = -1;
			RunLob(EUnit::Cindermortar, MS, ME, MC);
			RunLob(EUnit::Cinderfall, CS, CE, CC);
			// the burning tile: the foe stands on it while TickEnemies runs the tile's scorch ticks
			float Burn = 0.f;
			if (CE > 0 && Enemies.Num() > 0)
			{
				Enemies[0].X = float(CC) + 0.5f;
				const float H1 = Enemies[0].HP;
				for (int32 k = 0; k < 22; ++k) TickEnemies(0.05f);
				Burn = H1 - Enemies[0].HP;
			}
			FStep S; S.Name = TEXT("ult_emberbed");
			S.bPassed = CS > 0.f && CE == 1 && CC == 5 && FMath::IsNearlyEqual(Burn, 2.f * PrismConst::EmberbedDamage, 0.5f) && MS > 0.f && ME == 0;
			S.Detail = FString::Printf(TEXT("Cinderfall shell hit %.0f and left %d burning tile (col %d); the foe on it took %.0f in 1.1 s; Cindermortar shell hit %.0f and left %d"),
				CS, CE, CC, Burn, MS, ME);
			TestSteps.Add(S);
		}
		{
			// ult_brittle_lane: a frozen foe in a Hoarveil's lane cracks on the spray (+150, freeze spent), then the chilled foe
			// takes +30 on the next spray; in a Blizzard's lane the freeze holds and the spray adds nothing
			auto RunBrittle = [&](EUnit U, float& OutFirst, float& OutFreeze, float& OutSecond)
			{
				WipeBoard();
				PlaceUnit(2, 0, U);
				const int32 F = UltFoe(2, 6.f);
				Blast(2, 6.f, 0.5f, 0, 0.f, 3.f, FrostColor);   // a freeze lands first (no damage)
				const float H0 = Enemies[F].HP;
				for (int32 k = 0; k < 7; ++k) TickDefenders(0.05f);   // the first spray (FireTimer starts at 0.3 s)
				OutFirst = H0 - Enemies[F].HP; OutFreeze = Enemies[F].FreezeLeft;
				const float H1 = Enemies[F].HP;
				for (int32 k = 0; k < 30; ++k) TickDefenders(0.05f);   // the next spray, on a chilled foe (1.5 s in, both sprayers fire once)
				OutSecond = H1 - Enemies[F].HP;
			};
			float HF = 0.f, HZ = 0.f, HS = 0.f, BF = 0.f, BZ = 0.f, BS = 0.f;
			RunBrittle(EUnit::Hoarveil, HF, HZ, HS);
			RunBrittle(EUnit::Blizzard, BF, BZ, BS);
			FStep S; S.Name = TEXT("ult_brittle_lane");
			S.bPassed = FMath::IsNearlyEqual(HF, 95.f + PrismConst::BrittleFrozenBonus, 0.5f) && HZ <= 0.f
				&& FMath::IsNearlyEqual(HS, 95.f + PrismConst::BrittleChillBonus, 0.5f)
				&& FMath::IsNearlyEqual(BF, 70.f, 0.5f) && BZ > 0.f && FMath::IsNearlyEqual(BS, 70.f, 0.5f);
			S.Detail = FString::Printf(TEXT("Hoarveil spray on a frozen foe %.0f (freeze left %.1f s), next spray on the chilled foe %.0f; Blizzard spray %.0f (freeze left %.1f s), next %.0f"),
				HF, FMath::Max(HZ, 0.f), HS, BF, BZ, BS);
			TestSteps.Add(S);
		}
		{
			// ult_aftershock: a Quakespire's slam on a biter runs on up the lane - a foe 2.5 tiles out takes half, one 4.5 out is missed;
			// a Slam Keep only hits the biter
			auto RunSlam = [&](EUnit U, float& OutNear, float& OutMid, float& OutFar)
			{
				WipeBoard();
				PlaceUnit(2, 2, U);
				const int32 N = UltFoe(2, 3.f);
				const int32 M = UltFoe(2, 5.f);
				const int32 F = UltFoe(2, 7.f);
				TickEnemies(0.01f);   // the near foe reaches the wall and starts biting
				const float N0 = Enemies[N].HP, M0 = Enemies[M].HP, F0 = Enemies[F].HP;
				Grid[2][2].SlamTimer = 0.f;
				TickDefenders(0.01f);
				OutNear = N0 - Enemies[N].HP; OutMid = M0 - Enemies[M].HP; OutFar = F0 - Enemies[F].HP;
			};
			float QN = 0.f, QM = 0.f, QF = 0.f, KN = 0.f, KM = 0.f, KF = 0.f;
			RunSlam(EUnit::Quakespire, QN, QM, QF);
			RunSlam(EUnit::SlamKeep, KN, KM, KF);
			FStep S; S.Name = TEXT("ult_aftershock");
			S.bPassed = QN >= 360.f && FMath::IsNearlyEqual(QM, 360.f * PrismConst::AftershockShare, 0.5f) && QF == 0.f
				&& KN >= 280.f && KM == 0.f && KF == 0.f;
			S.Detail = FString::Printf(TEXT("Quakespire slam: biter -%.0f, foe 2.5 tiles on -%.0f, foe 4.5 tiles on -%.0f; Slam Keep: biter -%.0f, 2.5 on -%.0f, 4.5 on -%.0f"),
				QN, QM, QF, KN, KM, KF);
			TestSteps.Add(S);
		}
		{
			// ult_lattice_arc: two Stormlattices at (1,2) and (3,4) arc once per 2 s over lanes 1-3, x 2..5 - one arc for the pair,
			// a foe outside the box is untouched; two Voltstorms never arc
			auto RunArc = [&](EUnit U, float& OutIn, float& OutOut)
			{
				WipeBoard();
				PlaceUnit(1, 2, U);
				PlaceUnit(3, 4, U);
				const int32 I = UltFoe(2, 3.5f);
				const int32 O = UltFoe(2, 7.f);
				const float I0 = Enemies[I].HP, O0 = Enemies[O].HP;
				for (int32 k = 0; k < 20; ++k) { Enemies[I].X = 3.5f; Enemies[O].X = 7.f; TickDefenders(0.05f); }   // 1 s: one arc
				OutIn = I0 - Enemies[I].HP; OutOut = O0 - Enemies[O].HP;
			};
			float LI = 0.f, LO = 0.f, VI = 0.f, VO = 0.f;
			RunArc(EUnit::Stormlattice, LI, LO);
			RunArc(EUnit::Voltstorm, VI, VO);
			FStep S; S.Name = TEXT("ult_lattice_arc");
			S.bPassed = FMath::IsNearlyEqual(LI, PrismConst::LatticeArcDamage, 0.5f) && LO == 0.f && VI == 0.f && VO == 0.f;
			S.Detail = FString::Printf(TEXT("Stormlattice pair over 1 s: foe inside the link box -%.0f (one arc), foe outside -%.0f; Voltstorm pair: inside -%.0f, outside -%.0f"),
				LI, LO, VI, VO);
			TestSteps.Add(S);
		}

		ClearRun();
		Banner.Empty();
		Rng = SavedRng; BossRng = SavedBossRng; BeltRng = SavedBeltRng; TrialRng = SavedTrialRng;
		Discovered = WasDiscovered; TriadDiscovered = WasTriadDiscovered; NewlyDiscovered = WasNewlyDiscovered;
		MurkSeen = WasMurkSeen; RunMurkSeen = WasRunMurkSeen;
		PuzzleIndex = WasPuzzleIndex; TrialIndex = WasTrialIndex; PuzzleScroll = WasScroll; bPuzzle = WasPuzzleOpen;
		CampaignLevel = -1; CurBoard = WasBoard; FieldCols = WasCols; Mode = WasMode; Phase = WasPhase;
		SetupHazards();
		BuildField();
	}

	// readme_counts: the "In this build" line of README.md states the same counts as the data tables
	{
		const int32 NLevels = PrismData::Levels().Num();
		const int32 NCards = PrismData::CardUnits().Num();
		const int32 NRecipes = PrismData::Recipes().Num();
		const int32 NTriads = PrismData::Triads().Num();
		const int32 NFoes = (int32)EEnemy::Count;
		const int32 NSkins = PrismData::Skins().Num();
		const int32 NBosses = PrismData::Bosses().Num();
		const TArray<int32> Want = { NLevels, NCards, NRecipes, NTriads, NFoes, NBosses, NSkins };
		FString Text, Line, Why;
		TArray<int32> Got;
		const FString Path = FPaths::ProjectDir() / TEXT("README.md");
		const bool bHave = FFileHelper::LoadFileToString(Text, *Path);
		if (bHave)
		{
			TArray<FString> Lines;
			Text.ParseIntoArrayLines(Lines);
			for (const FString& L : Lines) if (L.StartsWith(TEXT("**In this build:**"))) { Line = L; break; }
			int32 Cur = -1;
			for (int32 k = 0; k <= Line.Len(); ++k)
			{
				const TCHAR C = k < Line.Len() ? Line[k] : TEXT(' ');
				if (FChar::IsDigit(C)) Cur = (Cur < 0 ? 0 : Cur * 10) + (C - TEXT('0'));
				else if (Cur >= 0) { Got.Add(Cur); Cur = -1; }
			}
			if (Line.IsEmpty()) Why = TEXT("no \"In this build\" line");
			else if (Got != Want) Why = TEXT("counts differ");
		}
		FString WantS, GotS;
		for (int32 v : Want) WantS += FString::Printf(TEXT(" %d"), v);
		for (int32 v : Got) GotS += FString::Printf(TEXT(" %d"), v);
		FStep S; S.Name = TEXT("readme_counts");
		S.bPassed = !bHave || Why.IsEmpty();
		S.Detail = bHave
			? FString::Printf(TEXT("levels, cards, recipes, triads, foes, bosses, skins: data%s, README%s%s%s"), *WantS, *GotS, Why.IsEmpty() ? TEXT("") : TEXT("; "), *Why)
			: FString::Printf(TEXT("no README.md next to the game (packaged build); data%s"), *WantS);
		TestSteps.Add(S);
	}

	FString Json = TEXT("{\"version\": 1, \"steps\": [");
	for (int32 i = 0; i < TestSteps.Num(); ++i)
	{
		const FStep& S = TestSteps[i];
		const FString Detail = S.Detail.Replace(TEXT("\\"), TEXT("\\\\")).Replace(TEXT("\""), TEXT("\\\""));
		Json += FString::Printf(TEXT("%s{\"step\": \"%s\", \"passed\": %s, \"detail\": \"%s\"}"), i ? TEXT(", ") : TEXT(""), *S.Name, S.bPassed ? TEXT("true") : TEXT("false"), *Detail);
	}
	Json += TEXT("]}\n");
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(SelfTestPath), true);
	FFileHelper::SaveStringToFile(Json, *SelfTestPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	UE_LOG(LogTemp, Display, TEXT("Prism Keep: self-test written to %s"), *SelfTestPath);
}

// Drives one teaching puzzle (loaded by "--puzzle N") to prove the archetype counter works live:
// place the authored counter + supports, let the scripted waves run, watch the latch fire, and
// record whether the board was won. Writes a JSON report and exits. Normal speed (GameSpeed()==1
// under bAutomated), so the whole board plays out in real sim time.
void APrismDirector::TickPuzzleTest(float Dt)
{
	if (bPTWon || bPTLost) return;                       // report already written, awaiting exit
	if (Mode != EMode::Puzzle || Phase == EPhase::Title) return;   // wait for StartPuzzle to take hold

	// one-time board setup: drop the loadout counter + supporting bodies on the archetype's lanes
	if (!bPTSetup && Phase == EPhase::Playing)
	{
		Glow += 5000.f;   // affordability is argued in the CHANGELOG; the test sets the board deterministically
		switch (PuzzleIndex)
		{
		case 1:  // First Vault - no grounding unit; the lesson is a second (and third) body behind the wall
			PlaceUnit(2, 3, EUnit::Basalt); PlaceUnit(2, 2, EUnit::Spitter); PlaceUnit(2, 1, EUnit::Spitter);
			PlaceUnit(3, 3, EUnit::Basalt); PlaceUnit(3, 2, EUnit::Spitter); PlaceUnit(3, 1, EUnit::Spitter);
			break;
		case 2:  // Over the Wall - the pre-placed wall is vaulted free; a second Basalt behind it stops the Vaulter, spitters finish every live lane
			PlaceUnit(2, 2, EUnit::Basalt); PlaceUnit(2, 1, EUnit::Spitter); PlaceUnit(2, 0, EUnit::Spitter);
			PlaceUnit(3, 2, EUnit::Basalt); PlaceUnit(3, 1, EUnit::Spitter); PlaceUnit(3, 0, EUnit::Spitter);
			PlaceUnit(1, 1, EUnit::Spitter); PlaceUnit(4, 1, EUnit::Spitter);
			break;
		case 3:  // Tethered - Tethervine grounds the Drifter, spitters behind it finish the walk
			PlaceUnit(2, 5, EUnit::Tethervine); PlaceUnit(2, 2, EUnit::Spitter); PlaceUnit(2, 1, EUnit::Spitter);
			PlaceUnit(3, 5, EUnit::Tethervine); PlaceUnit(3, 2, EUnit::Spitter); PlaceUnit(3, 1, EUnit::Spitter);
			break;
		case 4:  // Tremor Line - TremorStake surfaces the Burrower early, Slamstone crushes it, a Spitter cleans up
			PlaceUnit(2, 5, EUnit::TremorStake); PlaceUnit(2, 3, EUnit::Slamstone); PlaceUnit(2, 2, EUnit::Spitter);
			PlaceUnit(3, 5, EUnit::TremorStake); PlaceUnit(3, 3, EUnit::Slamstone); PlaceUnit(3, 2, EUnit::Spitter);
			break;
		default: break;   // not a teaching board; still records win/loss + timeout
		}
		bPTSetup = true;
	}

	if (Phase == EPhase::Playing && !bPaused)
		PTTime += FMath::Min(Dt, MaxFrameTime) * GameSpeed();

	// watch the counter latch as the scripted enemies cross the counter column
	for (const FEnemy& E : Enemies)
	{
		if (E.bDead) continue;
		if (E.Type == EEnemy::Drifter && E.bGrounded && !bPTGrounded) { bPTGrounded = true; PTGroundX = E.X; }
		if (E.Type == EEnemy::Burrower && !E.bUnder && E.X > PrismConst::BurrowSurfaceX + 1.0f && !bPTSurfaced) { bPTSurfaced = true; PTSurfaceX = E.X; }
		if (E.Type == EEnemy::Vaulter && E.bVaulted && !bPTVaulted) { bPTVaulted = true; }
	}
	PTBreached = (int32)LanesBreached;   // raw lane mask; popcount in the report

	// proof screenshot at the first latch moment (once)
	if (!PTShotPath.IsEmpty() && !bPTShotReq && !bPTShotDone)
	{
		const bool bEvent = bPTGrounded || bPTSurfaced || (PuzzleIndex == 1 && bPTVaulted);
		if (bEvent) { bPTShotReq = true; SaveScreenshot(PTShotPath); }
	}

	// finish once the board resolves, or after a generous timeout so the run always ends
	const bool bTimeout = PTTime > 90.f;
	if (Phase == EPhase::Won || Phase == EPhase::Lost || bTimeout)
	{
		// let a requested proof shot land, but never hang on it: PTTime freezes once
		// Phase leaves Playing, so wait on an ungated timer that always advances.
		if (bPTShotReq && !bPTShotDone)
		{
			PTShotWait += Dt;
			if (PTShotWait < 3.f) return;   // give the capture a few frames, then proceed regardless
		}
		bPTWon = (Phase == EPhase::Won);
		bPTLost = !bPTWon;                         // Lost, or unresolved-at-timeout, both count as not won
		WritePuzzleTest();
		FPlatformMisc::RequestExit(false, TEXT("PrismKeep.PuzzleTest"));
	}
}

void APrismDirector::WritePuzzleTest()
{
	int32 Held = Rows;
	for (int32 r = 0; r < Rows; ++r) if (PTBreached & (1 << r)) --Held;

	const TArray<FPuzzleDef>& All = PrismData::Puzzles();
	const FString Name = All.IsValidIndex(PuzzleIndex) ? All[PuzzleIndex].Name : FString::Printf(TEXT("puzzle %d"), PuzzleIndex);

	// the mechanic this board teaches, and whether its latch was observed firing live
	FString Mech, Detail;
	bool bLatch = true;
	switch (PuzzleIndex)
	{
	case 1:
		Mech = TEXT("vault-then-stop");
		bLatch = bPTVaulted;
		Detail = bPTVaulted ? TEXT("a Vaulter spent its one vault over the wall and was stopped by the body behind it")
		                    : TEXT("no vault was observed");
		break;
	case 3:
		Mech = TEXT("ground-flier");
		bLatch = bPTGrounded;
		Detail = bPTGrounded ? FString::Printf(TEXT("a Drifter was latched to the floor (bGrounded) at tile %.2f by the Tethervine, then engaged by ground fire"), PTGroundX)
		                     : TEXT("no Drifter was grounded");
		break;
	case 4:
		Mech = TEXT("surface-burrower");
		bLatch = bPTSurfaced;
		Detail = bPTSurfaced ? FString::Printf(TEXT("a Burrower was forced up early (bUnder=false) at tile %.2f, far short of the normal surface line %.2f near the keep"), PTSurfaceX, PrismConst::BurrowSurfaceX)
		                     : TEXT("no Burrower surfaced early");
		break;
	default:
		Mech = TEXT("none");
		Detail = TEXT("not a teaching board");
		break;
	}

	const bool bPass = bPTWon && bLatch;
	const FString Esc = Detail.Replace(TEXT("\\"), TEXT("\\\\")).Replace(TEXT("\""), TEXT("\\\""));
	const FString EName = Name.Replace(TEXT("\\"), TEXT("\\\\")).Replace(TEXT("\""), TEXT("\\\""));

	const FString Json = FString::Printf(
		TEXT("{\"version\": 1, \"puzzle_index\": %d, \"puzzle\": \"%s\", \"mechanic\": \"%s\", ")
		TEXT("\"latch_fired\": %s, \"won\": %s, \"passed\": %s, \"sim_seconds\": %.1f, ")
		TEXT("\"lanes_held\": %d, \"lanes_total\": %d, \"detail\": \"%s\"}\n"),
		PuzzleIndex, *EName, *Mech,
		bLatch ? TEXT("true") : TEXT("false"),
		bPTWon ? TEXT("true") : TEXT("false"),
		bPass ? TEXT("true") : TEXT("false"),
		PTTime, Held, Rows, *Esc);

	IFileManager::Get().MakeDirectory(*FPaths::GetPath(PuzzleTestPath), true);
	FFileHelper::SaveStringToFile(Json, *PuzzleTestPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	UE_LOG(LogTemp, Display, TEXT("Prism Keep: puzzle-test (%s) %s - written to %s"), *Name, bPass ? TEXT("PASS") : TEXT("FAIL"), *PuzzleTestPath);
}


// ---- "--mode-test FILE": plays every trial and curio unattended at ModeTestSpeed and writes one JSON line per case ----
// The bot is generous (it sets a defensive board for free and refills it); what the run proves is that each
// trial starts, its own rules fire live, its win condition resolves, and the curio's mini-game mechanic works.

void APrismDirector::TickModeTest(float Dt)
{
	if (MTCase < 0)
	{
		// first tick: queue every trial in data order and start the first
		MTCases.Reset();
		for (int32 i = 0; i < PrismData::Trials().Num(); ++i) MTCases.Add(i);
		MTCases.Add(-1);   // the Vigil: watches 1-3, ending on the Wintermaw
		if (MTCases.Num() == 0) { WriteModeTest(); FPlatformMisc::RequestExit(false, TEXT("PrismKeep.ModeTest")); return; }
		MTCase = 0; MTTime = 0.f; bMTSetup = false; MTBotTimer = 0.f; MTRules.Reset(); MTKilnBase.Reset();
		if (MTCases[0] < 0) StartMode(EMode::Survival); else StartTrial(MTCases[0]);
		return;
	}
	if (MTCase >= MTCases.Num()) return;   // report written, awaiting exit
	const bool bVigil = MTCases[MTCase] < 0;
	const FTrialDef* T = CurTrial();
	if (!T && !bVigil) return;

	if (!bMTSetup && Phase == EPhase::Playing) { SetupModeTestBoard(); bMTSetup = true; }
	if (Phase == EPhase::Playing && !bPaused)
	{
		const float Step = FMath::Min(Dt, MaxFrameTime) * GameSpeed();
		MTTime += Step;
		MTBotTimer -= Step;
		if (MTBotTimer <= 0.f) { MTBotTimer = 1.f; TickModeTestBot(); }
	}

	// the rules seen live this case
	for (const FRuleTile& R : BoardRules)
	{
		if (R.Telegraph > 0.f) continue;
		switch (R.Rule)
		{
		case EBoardRule::Flood:   MTRules.Add(TEXT("flood")); break;
		case EBoardRule::Seal:    MTRules.Add(TEXT("seal")); break;
		case EBoardRule::Freeze:  MTRules.Add(TEXT("freeze")); break;
		case EBoardRule::Lock:    MTRules.Add(TEXT("lock")); break;
		case EBoardRule::Darken:  MTRules.Add(TEXT("darken")); break;
		case EBoardRule::Reverse: MTRules.Add(TEXT("reverse")); break;
		case EBoardRule::Eclipse: MTRules.Add(TEXT("eclipse")); break;
		case EBoardRule::Shroud:  MTRules.Add(TEXT("shroud")); break;
		case EBoardRule::Stride:  MTRules.Add(TEXT("stride")); break;
		default: break;
		}
	}
	if (bBelt) MTRules.Add(TEXT("belt"));
	if (bTrialBossOut) MTRules.Add(TEXT("boss"));
	if (KilnGoal.Num() > 0)
	{
		int32 Fired = 0;
		for (int32 h : KilnHave) Fired += h;
		if (Fired > 0) MTRules.Add(TEXT("kiln"));
	}
	if (ShiftCount > 0) MTRules.Add(TEXT("shift"));
	if (MirrorCount > 0) MTRules.Add(TEXT("mirror"));
	if (T && T->Curio == ECurio::Wispwalk)
		for (const FLight& L : Lights)
			if (FMath::IsNearlyEqual(L.Radius, WispRadius)) MTRules.Add(TEXT("wisp"));   // only the wisp carries this radius
	bool bVigilDone = false;
	if (bVigil)
	{
		if (bRespite && SurvWatch > 0) MTRules.Add(TEXT("respite"));
		for (const FEnemy& E : Enemies) if (!E.bDead && E.BossId >= 0) MTRules.Add(TEXT("boss"));
		if (SurvWatch >= 2) MTRules.Add(TEXT("watch-2"));
		// three watches held and the Wintermaw (boss 0) brought down: the Vigil case is won
		bVigilDone = SurvWatch >= 3 && (BossKillMask & 1u) != 0;
	}

	const bool bTimeout = MTTime > (bVigil ? ModeTestLimit * 2.f : ModeTestLimit);
	if (Phase != EPhase::Won && Phase != EPhase::Lost && !bTimeout && !bVigilDone) return;

	const bool bWon = bVigil ? bVigilDone : Phase == EPhase::Won;
	if (bVigil) CompleteVigil();   // pays the Facets for the watches held (SaveMeta is gated in a test run)
	if (bTrialFirstClear) MTRules.Add(TEXT("first-clear"));
	TArray<FString> Seen = MTRules.Array();
	Seen.Sort();
	FString SeenJson;
	for (int32 i = 0; i < Seen.Num(); ++i) SeenJson += FString::Printf(TEXT("%s\"%s\""), i > 0 ? TEXT(", ") : TEXT(""), *Seen[i]);
	FString Why = bWon ? FString(TEXT("won")) : (bTimeout ? FString(TEXT("unresolved at the time limit"))
		: (bVigil ? FString::Printf(TEXT("fell on Watch %d"), SurvWatch + 1) : TrialEndReason));
	Why = Why.Replace(TEXT("\\"), TEXT("\\\\")).Replace(TEXT("\""), TEXT("\\\""));
	const FString CaseId = T ? T->Id : FString(TEXT("vigil"));
	const TCHAR* CaseKind = !T ? TEXT("vigil") : (T->Kind == ETrialKind::Curio ? TEXT("curio") : TEXT("challenge"));
	MTResults.Add(FString::Printf(
		TEXT("{\"id\": \"%s\", \"kind\": \"%s\", \"won\": %s, \"time\": %.1f, \"wave\": %d, \"fusions\": %d, \"facets\": %d, \"reason\": \"%s\", \"rulesSeen\": [%s]}"),
		*CaseId, CaseKind, bWon ? TEXT("true") : TEXT("false"),
		MTTime, Wave, Fusions, LastFacetAward, *Why, *SeenJson));
	UE_LOG(LogTemp, Display, TEXT("Prism Keep: mode-test %s %s in %.1f s [%s]"), *CaseId, bWon ? TEXT("WON") : TEXT("NOT WON"), MTTime, *FString::Join(Seen, TEXT(",")));

	MTCase++;
	if (MTCase >= MTCases.Num())
	{
		WriteModeTest();
		FPlatformMisc::RequestExit(false, TEXT("PrismKeep.ModeTest"));
		return;
	}
	MTTime = 0.f; bMTSetup = false; MTBotTimer = 0.f; MTRules.Reset(); MTKilnBase.Reset();
	if (MTCases[MTCase] < 0) StartMode(EMode::Survival); else StartTrial(MTCases[MTCase]);
}

void APrismDirector::SetupModeTestBoard()
{
	const FTrialDef* T = CurTrial();
	if (!T && Mode != EMode::Survival) return;
	Glow += 5000.f;   // the harness checks the mode, not the economy
	if (T && T->Curio == ECurio::Mirrorglass) return;   // the bot plays real card drops there, so the mirror fires
	auto Try = [this](int32 r, int32 c, std::initializer_list<EUnit> Units)
	{
		if (r < 0 || r >= Rows || c < 0 || c >= FieldCols || Grid[r][c].Type != EUnit::None) return;
		for (EUnit U : Units)
		{
			int32 Raft = 0; FString Why;
			if (CanStandOn(r, c, U, true, -1, Raft, Why)) { PlaceUnit(r, c, U); return; }
		}
	};
	if (T && T->Curio == ECurio::Kilnwork)
	{
		// a wall and a lobber per lane hold the trickle; three plain Spitters wait as fusion bases
		for (int32 r = 0; r < Rows; ++r)
		{
			Try(r, FieldCols - 2, { EUnit::Basalt });
			Try(r, 4, { EUnit::Pebblesling });
		}
		const int32 BaseRows[] = { 1, 2, 3 };
		for (int32 r : BaseRows) { Try(r, 0, { EUnit::Spitter }); if (Grid[r][0].Type == EUnit::Spitter) MTKilnBase.Add(FIntPoint(r, 0)); }
		return;
	}
	const int32 W = FMath::Max(1, FieldCols - 3);
	for (int32 r = 0; r < Rows; ++r)
	{
		if (!TrialRowOpen(r)) continue;
		Try(r, W, { EUnit::Bastion, EUnit::Basalt });
		const bool bDark = HasRule(EBoardRule::Darken, r);
		for (int32 c = 0; c < W; ++c)
		{
			if (T && T->Curio == ECurio::Weavechain && r == 2 && c <= 2) continue;   // the bot weaves its chain here with counted drops
			if (bDark && c == W - 1) Try(r, c, { EUnit::Spark });
			else Try(r, c, { EUnit::TwinSpitter, EUnit::EmberMortar, EUnit::Pebblesling });
		}
	}
}

void APrismDirector::TickModeTestBot()
{
	const FTrialDef* T = CurTrial();
	if (!T && Mode == EMode::Survival)
	{
		// the Vigil: at a Respite mend a pylon if one is spent, then hold the line; between, refill the board
		if (bRespite)
		{
			if (!bRespiteCount) { if (CanMend()) MendPylon(); HoldTheLine(); }
			return;
		}
		SetupModeTestBoard();
		Glow = FMath::Min(Glow, 9000.f);
		return;
	}
	if (!T) return;
	if (T->Curio == ECurio::Kilnwork)
	{
		auto Need = [this](EUnit U)
		{
			const int32 i = KilnGoal.IndexOfByKey(U);
			return i != INDEX_NONE && KilnHave.IsValidIndex(i) && KilnNeed.IsValidIndex(i) && KilnHave[i] < KilnNeed[i];
		};
		auto PlainSpitters = [this]()
		{
			TArray<FIntPoint> Out;
			for (int32 r = 0; r < Rows; ++r)
				for (int32 c = 0; c < 4; ++c)
					if (Grid[r][c].Type == EUnit::Spitter && Grid[r][c].Level == 1) Out.Add(FIntPoint(r, c));
			return Out;
		};
		// play every belt card the kiln can use, oldest first; the rest go in the trash
		for (int32 Guard = 0; Guard < 16 && Belt.Num() > 0; ++Guard)
		{
			SelectedBelt = 0; SelectedCard = -1;
			const int32 Card = Belt[0].Card;
			const EUnit U = PrismData::CardUnits().IsValidIndex(Card) ? PrismData::CardUnits()[Card] : EUnit::None;
			const TArray<FIntPoint> Bases = PlainSpitters();
			bool bPlayed = false;
			if (U == EUnit::Spitter)
			{
				// fuse a pair only while a spare base stays for the other orders
				int32 Others = 0;
				for (EUnit G : { EUnit::Bastion, EUnit::Hoarfang, EUnit::VoltSpitter }) if (Need(G)) ++Others;
				if (Need(EUnit::TwinSpitter) && Bases.Num() > Others) bPlayed = DropUnit(Bases[0].X, Bases[0].Y, true);
				else
				{
					for (int32 r = 0; r < Rows && !bPlayed; ++r)
						for (int32 c = 0; c < 4 && !bPlayed; ++c)
							if (Grid[r][c].Type == EUnit::None) bPlayed = DropUnit(r, c, true);
				}
			}
			else
			{
				const int32 RIdx = PrismData::RecipeIndex(EUnit::Spitter, U);
				if (RIdx >= 0 && Need(PrismData::Recipes()[RIdx].Result) && Bases.Num() > 0) bPlayed = DropUnit(Bases[0].X, Bases[0].Y, true);
			}
			if (!bPlayed) { SelectedBelt = 0; DiscardBelt(); }
		}
		SelectedBelt = -1;
		return;
	}
	if (T->Curio == ECurio::Mirrorglass)
	{
		// real card drops on the top half; the mirror builds the bottom half
		const int32 W = FMath::Max(1, FieldCols - 3);
		SelectedBelt = -1;
		auto PlayCard = [this](EUnit U, int32 r, int32 c)
		{
			const int32 Card = PrismData::CardUnits().IndexOfByKey(U);
			if (Card == INDEX_NONE || !CardAllowed(Card) || CardCooldown[Card] > 0.f) return false;
			SelectedCard = Card;
			const bool bOk = DropUnit(r, c, false);
			SelectedCard = -1;
			return bOk;
		};
		for (int32 r = 0; r < Rows / 2; ++r)
			if (Grid[r][W].Type == EUnit::None && PlayCard(EUnit::Basalt, r, W)) return;
		for (int32 c = 0; c < W; ++c)
			for (int32 r = 0; r < Rows / 2; ++r)
				if (Grid[r][c].Type == EUnit::None && PlayCard(EUnit::Spitter, r, c)) return;
		// a full top half: rank the spitters up (the mirror ranks its twins too)
		for (int32 c = 0; c < W; ++c)
			for (int32 r = 0; r < Rows / 2; ++r)
				if (Grid[r][c].Type == EUnit::Spitter && Grid[r][c].Level < 2)
				{
					bForceRankHeld = true;
					const bool bOk = PlayCard(EUnit::Spitter, r, c);
					bForceRankHeld = false;
					if (bOk) return;
				}
		return;
	}
	if (T->Curio == ECurio::Weavechain)
	{
		// the shortest chain with real, counted drops on lane 2: Glowbud x3 to a Sunwell at column 0; Spitter, Glowbud,
		// Flare to a Solspire at column 2; then the glove joins the two into the Lumenarch (the join is not a drop)
		SetupModeTestBoard();
		Glow = FMath::Min(Glow, 9000.f);
		SelectedBelt = -1;
		auto PlayCard = [this](EUnit U, int32 r, int32 c)
		{
			const int32 Card = PrismData::CardUnits().IndexOfByKey(U);
			if (Card == INDEX_NONE || !CardAllowed(Card) || CardCooldown[Card] > 0.f) return false;
			SelectedCard = Card;
			const bool bOk = DropUnit(r, c, false);
			SelectedCard = -1;
			return bOk;
		};
		const EUnit A = Grid[2][0].Type, B = Grid[2][2].Type;
		if (A != EUnit::Sunwell) { PlayCard(EUnit::Glowbud, 2, 0); return; }
		if (B == EUnit::None) { PlayCard(EUnit::Spitter, 2, 2); return; }
		if (B == EUnit::Spitter) { PlayCard(EUnit::Glowbud, 2, 2); return; }
		if (B == EUnit::Sunlance) { PlayCard(EUnit::Flare, 2, 2); return; }
		if (B == EUnit::Solspire)
		{
			bGlove = true;
			TryPlace(2, 0);
			TryPlace(2, 2);
			if (bGlove) GloveReturn();
			bGlove = false;
		}
		return;
	}
	// every other trial: refill any cell the Murk chewed open
	SetupModeTestBoard();
	Glow = FMath::Min(Glow, 9000.f);
}

void APrismDirector::WriteModeTest()
{
	int32 Won = 0;
	for (const FString& R : MTResults) if (R.Contains(TEXT("\"won\": true"))) ++Won;
	FString Json = FString::Printf(TEXT("{\"version\": 1, \"cases\": %d, \"won\": %d, \"results\": [\n"), MTResults.Num(), Won);
	for (int32 i = 0; i < MTResults.Num(); ++i)
		Json += TEXT("  ") + MTResults[i] + (i + 1 < MTResults.Num() ? TEXT(",\n") : TEXT("\n"));
	Json += TEXT("]}\n");
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(ModeTestPath), true);
	FFileHelper::SaveStringToFile(Json, *ModeTestPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	UE_LOG(LogTemp, Display, TEXT("Prism Keep: mode-test %d/%d won - written to %s"), Won, MTResults.Num(), *ModeTestPath);
}
