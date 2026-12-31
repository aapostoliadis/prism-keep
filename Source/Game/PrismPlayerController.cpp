#include "PrismPlayerController.h"

#include "EngineUtils.h"
#include "InputCoreTypes.h"
#include "PrismDirector.h"

APrismPlayerController::APrismPlayerController()
{
	bShowMouseCursor = true;
	bEnableClickEvents = false;
	bEnableMouseOverEvents = false;
	PrimaryActorTick.bTickEvenWhenPaused = true;
}

void APrismPlayerController::BeginPlay()
{
	Super::BeginPlay();
	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);
}

APrismDirector* APrismPlayerController::FindDirector()
{
	if (Cached.IsValid()) return Cached.Get();
	for (TActorIterator<APrismDirector> It(GetWorld()); It; ++It) { Cached = *It; break; }
	return Cached.Get();
}

void APrismPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);   // processes input first, so "just pressed" is fresh
	APrismDirector* D = FindDirector();
	if (!D || D->bAutomated) return;

	float X = 0.f, Y = 0.f;
	const bool bMouse = GetMousePosition(X, Y);
	const FVector2D M(X, Y);
	// Shift+drop forces a rank-up where a same-card drop would otherwise fuse (sampled before hover and click)
	D->bForceRankHeld = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift);
	D->bInspectHeld = IsInputKeyDown(EKeys::LeftAlt) || IsInputKeyDown(EKeys::RightAlt);   // Alt opens the field inspector at once
	if (bMouse) D->HandleHover(M);
	if (bMouse && WasInputKeyJustPressed(EKeys::LeftMouseButton)) D->HandleClick(M);

	if (D->RunConfirm != APrismDirector::EConfirm::None)
	{
		// "Restart this run?" / "Quit to the title?": Y or Enter confirms, N, Esc, Backspace or a right-click cancels;
		// nothing else gets through (a right-click must not drop the held card / tool under the prompt)
		if (WasInputKeyJustPressed(EKeys::Y) || WasInputKeyJustPressed(EKeys::Enter)) D->ConfirmRun(true);
		else if (WasInputKeyJustPressed(EKeys::N) || WasInputKeyJustPressed(EKeys::Escape) || WasInputKeyJustPressed(EKeys::BackSpace)
			|| WasInputKeyJustPressed(EKeys::RightMouseButton)) D->ConfirmRun(false);
		return;
	}
	if (WasInputKeyJustPressed(EKeys::RightMouseButton)) D->HandleCancel();

	if (D->bGeode && D->Phase == EPhase::Title)
	{
		// the Geode (before the global Help key, so H harvests here): 1-6 select, H harvest, X swap with the queue head,
		// Esc / G / Space close
		const FKey Nums[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six };
		for (int32 i = 0; i < (int32)UE_ARRAY_COUNT(Nums); ++i)
			if (WasInputKeyJustPressed(Nums[i])) { D->GeodeSelect(i); return; }
		if (WasInputKeyJustPressed(EKeys::H)) D->GeodeHarvestSel();
		else if (WasInputKeyJustPressed(EKeys::X)) D->GeodeSwapSel();
		else if (WasInputKeyJustPressed(EKeys::Escape) || WasInputKeyJustPressed(EKeys::G) || WasInputKeyJustPressed(EKeys::SpaceBar)) D->ToggleGeode();
		return;
	}
	if (D->bWardrobe && D->Phase == EPhase::Title)
	{
		// the Wardrobe: W/S (Up/Down) change unit, 1-3 equip or buy (a purchase needs a second press within 2 s), Esc / A / Space close
		if (WasInputKeyJustPressed(EKeys::W) || WasInputKeyJustPressed(EKeys::Up)) D->WardrobeMove(-1);
		else if (WasInputKeyJustPressed(EKeys::S) || WasInputKeyJustPressed(EKeys::Down)) D->WardrobeMove(+1);
		else if (WasInputKeyJustPressed(EKeys::One)) D->WardrobePick(0);
		else if (WasInputKeyJustPressed(EKeys::Two)) D->WardrobePick(1);
		else if (WasInputKeyJustPressed(EKeys::Three)) D->WardrobePick(2);
		else if (WasInputKeyJustPressed(EKeys::Escape) || WasInputKeyJustPressed(EKeys::A) || WasInputKeyJustPressed(EKeys::SpaceBar)) D->ToggleWardrobe();
		return;
	}
	if (WasInputKeyJustPressed(EKeys::H) || WasInputKeyJustPressed(EKeys::F1)) { D->ToggleHelp(); return; }
	if (D->bHelp)
	{
		// while the guide is open only page turning and closing keys do anything
		if (WasInputKeyJustPressed(EKeys::Left) || WasInputKeyJustPressed(EKeys::A)) D->HelpTurn(-1);
		if (WasInputKeyJustPressed(EKeys::Right) || WasInputKeyJustPressed(EKeys::D) ||
			WasInputKeyJustPressed(EKeys::SpaceBar)) D->HelpTurn(+1);
		if (WasInputKeyJustPressed(EKeys::Escape) || WasInputKeyJustPressed(EKeys::P)) D->TogglePause();
		if (WasInputKeyJustPressed(EKeys::N)) D->ToggleMusic();
		if (WasInputKeyJustPressed(EKeys::V)) D->ToggleSfx();
		// the last page on the title: Enter replays the First Light guide
		if (WasInputKeyJustPressed(EKeys::Enter) && D->Phase == EPhase::Title && D->HelpPage == APrismDirector::HelpPages - 1) D->ReplayTutorial();
		return;
	}
	if (D->bScores)
	{
		// the high-score table only listens for its closing keys
		if (WasInputKeyJustPressed(EKeys::Escape) || WasInputKeyJustPressed(EKeys::S) || WasInputKeyJustPressed(EKeys::SpaceBar)) D->ToggleScores();
		return;
	}
	if (D->bGraphics)
	{
		// the graphics picker: 1 Ultra, 2 Medium, 3 Low (on its Graphics tab), Tab flips Graphics / Comfort, or close it
		if (WasInputKeyJustPressed(EKeys::Tab)) { D->SetOptionsTab(1 - D->OptionsTab); return; }
		const int32 Pick = D->OptionsTab != 0 ? -1 : WasInputKeyJustPressed(EKeys::One) ? APrismDirector::GfxUltra
			: WasInputKeyJustPressed(EKeys::Two) ? APrismDirector::GfxMedium
			: WasInputKeyJustPressed(EKeys::Three) ? APrismDirector::GfxLow : -1;
		if (Pick >= 0) { D->SetGraphics(Pick); D->bGraphics = false; }
		else if (WasInputKeyJustPressed(EKeys::Escape) || WasInputKeyJustPressed(EKeys::L) || WasInputKeyJustPressed(EKeys::SpaceBar)) D->ToggleGraphics();
		return;
	}
	if (D->bDifficulty)
	{
		// the difficulty picker: 1 Glimmer, 2 Steadfast, 3 Shatterpoint, 4 Blackglass, or close it
		const int32 Pick = WasInputKeyJustPressed(EKeys::One) ? (int32)EDifficulty::Easy
			: WasInputKeyJustPressed(EKeys::Two) ? (int32)EDifficulty::Normal
			: WasInputKeyJustPressed(EKeys::Three) ? (int32)EDifficulty::Veteran
			: WasInputKeyJustPressed(EKeys::Four) ? (int32)EDifficulty::Merciless : -1;
		if (Pick >= 0) { D->SetDifficulty((EDifficulty)Pick); D->bDifficulty = false; }
		else if (WasInputKeyJustPressed(EKeys::Escape) || WasInputKeyJustPressed(EKeys::D) || WasInputKeyJustPressed(EKeys::SpaceBar)) D->ToggleDifficulty();
		return;
	}
	if (D->bPuzzle)
	{
		// the board picker: the wheel (or Up / Down) scrolls the list, number keys 1..N start a visible row, or close it
		if (WasInputKeyJustPressed(EKeys::MouseScrollUp) || WasInputKeyJustPressed(EKeys::Up)) D->ScrollPuzzles(-1);
		if (WasInputKeyJustPressed(EKeys::MouseScrollDown) || WasInputKeyJustPressed(EKeys::Down)) D->ScrollPuzzles(+1);
		const FKey Nums[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
		const TArray<int32>& Order = PrismData::PuzzleOrder();
		const int32 N = FMath::Min((int32)UE_ARRAY_COUNT(Nums), (int32)APrismDirector::PuzzleRowsVisible);
		for (int32 i = 0; i < N; ++i)
			if (WasInputKeyJustPressed(Nums[i]) && Order.IsValidIndex(D->PuzzleScroll + i)) { D->bPuzzle = false; D->StartPuzzle(Order[D->PuzzleScroll + i]); return; }
		if (WasInputKeyJustPressed(EKeys::Escape) || WasInputKeyJustPressed(EKeys::P) || WasInputKeyJustPressed(EKeys::SpaceBar)) D->TogglePuzzle();
		return;
	}
	if (D->bShop)
	{
		// the Facet Shop: 1/2/3 buy the next rank of that item; Esc / K / Space close it
		if (WasInputKeyJustPressed(EKeys::One)) D->BuyItem(0);
		else if (WasInputKeyJustPressed(EKeys::Two)) D->BuyItem(1);
		else if (WasInputKeyJustPressed(EKeys::Three)) D->BuyItem(2);
		else if (WasInputKeyJustPressed(EKeys::Four)) D->BuyRecipeGate(0);
		else if (WasInputKeyJustPressed(EKeys::Five)) D->BuyRecipeGate(1);
		else if (WasInputKeyJustPressed(EKeys::Six)) D->BuyRecipeGate(2);
		else if (WasInputKeyJustPressed(EKeys::Escape) || WasInputKeyJustPressed(EKeys::K) || WasInputKeyJustPressed(EKeys::SpaceBar)) D->ToggleShop();
		return;
	}
	if (D->bModes && D->Phase == EPhase::Title)
	{
		// the Modes hub: Tab / E and Q switch pages, the wheel scrolls, 1..9,0 pick a visible tile,
		// Enter / Y start the Vigil on its page; Esc / J / Space close it
		if (WasInputKeyJustPressed(EKeys::Tab) || WasInputKeyJustPressed(EKeys::E)) { D->CycleModesTab(+1); return; }
		if (WasInputKeyJustPressed(EKeys::Q)) { D->CycleModesTab(-1); return; }
		if (WasInputKeyJustPressed(EKeys::MouseScrollUp)) D->ScrollModes(-1);
		if (WasInputKeyJustPressed(EKeys::MouseScrollDown)) D->ScrollModes(+1);
		const FKey Nums[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine, EKeys::Zero };
		for (int32 i = 0; i < (int32)UE_ARRAY_COUNT(Nums); ++i)
			if (WasInputKeyJustPressed(Nums[i])) { D->ActivateModesTile(i); return; }
		if (D->ModesTab == EModesTab::Vigil && (WasInputKeyJustPressed(EKeys::Enter) || WasInputKeyJustPressed(EKeys::Y))) { D->StartVigil(); return; }
		if (WasInputKeyJustPressed(EKeys::Escape) || WasInputKeyJustPressed(EKeys::J) || WasInputKeyJustPressed(EKeys::SpaceBar)) D->ToggleModes();
		return;
	}
	if (D->bCampaign && D->Phase == EPhase::Title)
	{
		// level map: Esc / W / Space close it, K opens the Facet Shop; in the card picker Enter starts the level and Esc goes back to the map
		if (D->CampaignPick >= 0)
		{
			if (WasInputKeyJustPressed(EKeys::Enter)) D->StartLevel(D->CampaignPick);
			else if (WasInputKeyJustPressed(EKeys::Escape) || WasInputKeyJustPressed(EKeys::BackSpace)) D->CampaignPick = -1;
		}
		else if (WasInputKeyJustPressed(EKeys::K)) D->ToggleShop();
		else if (WasInputKeyJustPressed(EKeys::Escape) || WasInputKeyJustPressed(EKeys::W) || WasInputKeyJustPressed(EKeys::SpaceBar)) D->ToggleCampaign();
		return;
	}
	if (D->bBook)
	{
		// the Fusion Codex: Left/Right change tab, Up/Down move the selection; Tab, B or Esc close it
		if (WasInputKeyJustPressed(EKeys::Left)) D->BookTurn(-1);
		if (WasInputKeyJustPressed(EKeys::Right)) D->BookTurn(+1);
		if (WasInputKeyJustPressed(EKeys::Up)) D->BookStep(-1);
		if (WasInputKeyJustPressed(EKeys::Down)) D->BookStep(+1);
		// , and . turn the page; / swaps between the recipe pages and the Murk bestiary
		if (WasInputKeyJustPressed(EKeys::Comma)) D->BookPageTurn(-1);
		if (WasInputKeyJustPressed(EKeys::Period)) D->BookPageTurn(+1);
		if (WasInputKeyJustPressed(EKeys::Slash)) D->BookToggleMurk();
		if (WasInputKeyJustPressed(EKeys::Tab) || WasInputKeyJustPressed(EKeys::B) || WasInputKeyJustPressed(EKeys::Escape)) D->ToggleBook();
		if (WasInputKeyJustPressed(EKeys::N)) D->ToggleMusic();
		if (WasInputKeyJustPressed(EKeys::V)) D->ToggleSfx();
		return;
	}
	if (D->bPaused && D->Phase == EPhase::Playing)
	{
		// the pause menu: Up / Down pick a row, Enter runs it; Esc or P resume; R / M ask before ending the run; L opens Options
		if (WasInputKeyJustPressed(EKeys::Up)) D->PauseMove(-1);
		if (WasInputKeyJustPressed(EKeys::Down)) D->PauseMove(+1);
		if (WasInputKeyJustPressed(EKeys::Enter)) { D->PauseActivate(D->PauseSel); return; }
		if (WasInputKeyJustPressed(EKeys::P) || WasInputKeyJustPressed(EKeys::Escape)) { D->TogglePause(); return; }
		if (WasInputKeyJustPressed(EKeys::R)) { D->RequestRestart(); return; }
		if (WasInputKeyJustPressed(EKeys::M)) { D->RequestMenu(); return; }
		if (WasInputKeyJustPressed(EKeys::Tab) || WasInputKeyJustPressed(EKeys::B)) { D->ToggleBook(); return; }
		if (WasInputKeyJustPressed(EKeys::L)) { D->PauseActivate(3); return; }   // Options (L is the graphics key everywhere else)
		if (WasInputKeyJustPressed(EKeys::N)) D->ToggleMusic();
		if (WasInputKeyJustPressed(EKeys::V)) D->ToggleSfx();
		return;
	}
	if (WasInputKeyJustPressed(EKeys::W) && D->Phase == EPhase::Title) { D->ToggleCampaign(); return; }   // W opens the campaign map
	if (WasInputKeyJustPressed(EKeys::K) && D->Phase == EPhase::Title) { D->ToggleShop(); return; }   // K opens the Facet Shop
	if (WasInputKeyJustPressed(EKeys::J) && D->Phase == EPhase::Title) { D->ToggleModes(); return; }   // J opens the Modes hub
	if (WasInputKeyJustPressed(EKeys::Y) && D->Phase == EPhase::Title) { D->StartVigil(); return; }   // Y starts the Vigil straight from the title
	if (WasInputKeyJustPressed(EKeys::G) && D->Phase == EPhase::Title) { D->ToggleGeode(); return; }   // G opens the Geode (in a run G is autocollect)
	if (WasInputKeyJustPressed(EKeys::A) && D->Phase == EPhase::Title) { D->ToggleWardrobe(); return; }   // A opens the Wardrobe (skins)
	if (WasInputKeyJustPressed(EKeys::Enter) && D->Phase == EPhase::Title) { D->TitleEnter(); return; }   // a fresh profile: straight into the guided First Light
	if (WasInputKeyJustPressed(EKeys::L)) D->ToggleGraphics();
	if (WasInputKeyJustPressed(EKeys::S)) D->ToggleScores();
	if (WasInputKeyJustPressed(EKeys::D) && D->Phase == EPhase::Title) D->ToggleDifficulty();
	if (WasInputKeyJustPressed(EKeys::P) && D->Phase == EPhase::Title) { D->TogglePuzzle(); return; }   // on the title screen P opens the board picker (pause is meaningless here)
	if (WasInputKeyJustPressed(EKeys::M) && D->Phase == EPhase::Title) D->CycleMutator();   // M cycles the run mutator
	if (WasInputKeyJustPressed(EKeys::C) && D->Phase == EPhase::Title) { D->StartDaily(); return; }   // C launches today's daily challenge
	if (WasInputKeyJustPressed(EKeys::O) && D->Phase == EPhase::Title) D->OpenGameFolder();
	if (WasInputKeyJustPressed(EKeys::I) && D->Phase == EPhase::Title) D->ShowSetupFile();
	if (WasInputKeyJustPressed(EKeys::F) && D->Phase == EPhase::Title) { D->CycleField(); return; }   // F toggles the field: Classic <-> wide Frontier (in-game F is Step Speed, below)
	if (WasInputKeyJustPressed(EKeys::SpaceBar)) D->CallNextWave();

	const FKey Cards[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six,
		EKeys::Seven, EKeys::Eight, EKeys::Nine, EKeys::Zero, EKeys::Hyphen, EKeys::Equals, EKeys::BackSpace,
		EKeys::LeftBracket, EKeys::RightBracket, EKeys::Backslash, EKeys::Semicolon, EKeys::Apostrophe, EKeys::Comma };
	static_assert(UE_ARRAY_COUNT(Cards) == PrismData::NumCardKeys, "card hotkeys must match PrismData::CardKeyLabel");
	if (D->bRespite && D->Phase == EPhase::Playing && !D->bRespiteCount && !D->bPaused)
	{
		// the Vigil's Respite: the card keys re-pick the loadout, K mends a pylon, Enter holds the line
		for (int32 i = 0; i < UE_ARRAY_COUNT(Cards); ++i)
			if (WasInputKeyJustPressed(Cards[i])) D->ToggleSurvCard(i);
		if (WasInputKeyJustPressed(EKeys::K)) D->MendPylon();
		if (WasInputKeyJustPressed(EKeys::Enter)) D->HoldTheLine();
		// at most one of pause / restart / menu per tick, so two keys in one frame cannot leave an odd confirm state
		if (WasInputKeyJustPressed(EKeys::P) || WasInputKeyJustPressed(EKeys::Escape)) D->TogglePause();
		else if (WasInputKeyJustPressed(EKeys::R)) D->RequestRestart();   // asks first while a run is in progress
		else if (WasInputKeyJustPressed(EKeys::M)) D->RequestMenu();
		if (WasInputKeyJustPressed(EKeys::N)) D->ToggleMusic();
		if (WasInputKeyJustPressed(EKeys::V)) D->ToggleSfx();
		return;
	}
	// K skips the First Light guide (on the title K is the Facet Shop, above)
	if (D->CoachStep >= 0 && D->Phase == EPhase::Playing && !D->bPaused && WasInputKeyJustPressed(EKeys::K)) { D->SkipCoach(); return; }
	for (int32 i = 0; i < UE_ARRAY_COUNT(Cards); ++i)
		if (WasInputKeyJustPressed(Cards[i])) D->HandleKeyCard(i);

	if (WasInputKeyJustPressed(EKeys::Q)) D->HandleShovelKey();
	if (WasInputKeyJustPressed(EKeys::E)) D->HandleGloveKey();
	if (WasInputKeyJustPressed(EKeys::Z)) D->HandleItemKey(0);   // upgrade items: Lens / Rind / Quickglass
	if (WasInputKeyJustPressed(EKeys::X)) D->HandleItemKey(1);
	if (WasInputKeyJustPressed(EKeys::U)) D->HandleItemKey(2);
	// at most one of pause / restart / menu per tick, so two keys in one frame cannot leave an odd confirm state
	if (WasInputKeyJustPressed(EKeys::P) || WasInputKeyJustPressed(EKeys::Escape)) D->TogglePause();
	else if (WasInputKeyJustPressed(EKeys::R)) D->RequestRestart();   // asks first while a run is in progress
	else if (WasInputKeyJustPressed(EKeys::M) && D->Phase != EPhase::Title) D->RequestMenu();   // on the title M is the mutator key
	// Tab while a New Murk card shows opens that foe's bestiary page; otherwise Tab / B toggle the Codex
	if (WasInputKeyJustPressed(EKeys::Tab) && D->OpenFoeCallout()) {}
	else if (WasInputKeyJustPressed(EKeys::Tab) || WasInputKeyJustPressed(EKeys::B)) D->ToggleBook();
	if (WasInputKeyJustPressed(EKeys::F))
		D->StepSpeed(IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift) ? -1 : +1);
	if (WasInputKeyJustPressed(EKeys::T)) D->ToggleSlowMo();
	if (WasInputKeyJustPressed(EKeys::N)) D->ToggleMusic();
	if (WasInputKeyJustPressed(EKeys::V)) D->ToggleSfx();
	if (WasInputKeyJustPressed(EKeys::G)) D->ToggleAutoCollect();
}
