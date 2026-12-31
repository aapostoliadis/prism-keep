#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "PrismHUD.generated.h"

class APrismDirector;
class UFont;
class UTexture2D;
enum class EUnit : uint8;
enum class EBoardRule : uint8;

// All 2D drawing: glow counter, card bar, wave progress, menus and overlays.
// Shapes are soft-edged triangle meshes (rounded glass panels, gradients, glows);
// text goes through the runtime font cache so it is sharp at any size.
UCLASS()
class APrismHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	APrismDirector* FindDirector();
	TWeakObjectPtr<APrismDirector> Cached;

	// Text with its vertical centre at Y. Align: 0 left, 1 centre, 2 right. Px = line height in pixels.
	void Txt(const FString& S, float X, float Y, float Px, const FLinearColor& C, int32 Align = 0, bool bBold = false, float ShadowA = 0.6f);
	// Same, but every digit sits in one fixed-width cell so a per-second readout never jitters.
	void TxtMono(const FString& S, float X, float Y, float Px, const FLinearColor& C, int32 Align = 0, bool bBold = false, float ShadowA = 0.6f);
	// Same, with a soft coloured glow around the letters (titles, banners)
	void TxtGlow(const FString& S, float X, float Y, float Px, const FLinearColor& C, const FLinearColor& GlowC, float Radius, int32 Align = 1);
	float TxtWidth(const FString& S, float Px, bool bBold = false);
	FVector2D Measure(const FString& S, float Px, bool bBold);
	void RawText(const FString& S, float X, float Y, float Px, const FLinearColor& C, bool bBold);

	// rounded glass panel with drop shadow, gloss and gradient rim
	void Glass(float X, float Y, float W, float H, float R, float s, const FLinearColor& RimTop, const FLinearColor& RimBot, const FLinearColor& Tint = FLinearColor::Transparent, bool bShadow = true);
	// Hot: -1 follows the mouse, 0 / 1 force the highlight off / on (keyboard-driven menus)
	void Button(const FBox2D& B, const FString& Label, const FString& Sub, const FLinearColor& Accent, float s, int32 Hot = -1);
	void KeyCap(float X, float Y, const FString& Key, float s, float& OutW);

	void DrawTitle(APrismDirector* D, float s);
	void DrawTopBar(APrismDirector* D, float s);
	void DrawItems(APrismDirector* D, float s);        // the upgrade-item buttons under the glow counter (owned ranks only)
	void DrawWorldBits(APrismDirector* D, float s);
	void DrawRuleTag(EBoardRule R, float Cx, float Cy, float Left, const FLinearColor& C, float s);   // glyph + word + countdown on a rule warning
	void DrawLockTelegraphs(APrismDirector* D, float s);   // pending Lock rings on tray/belt cards, drawn above the top bar
	void DrawRules(APrismDirector* D, float s);      // board-rule tiles, cast telegraphs, boss shout and "Interrupted!"
	void DrawTrial(APrismDirector* D, float s);      // trial / curio panels: the kiln order, Shiftlight's turn arrows, the curio pill
	void DrawGoal(APrismDirector* D, float s);       // campaign level objective: the start card and the in-run objective pill
	void DrawProgress(APrismDirector* D, float s);
	void DrawFooter(APrismDirector* D, float s);
	void DrawJuice(APrismDirector* D, float s);
	void DrawBanner(APrismDirector* D, float s);
	void DrawPause(APrismDirector* D, float s);
	void DrawConfirm(APrismDirector* D, float s);      // the run-ending Yes / No prompt (R, M, or the pause menu)
	void DrawBook(APrismDirector* D, float s);         // the Fusion Codex: index of every fusion + featured detail
	// a rounded tile showing a unit's live 3D portrait, centred at (Cx,Cy); falls back to the orb chip
	void BookPortrait(APrismDirector* D, EUnit Type, float Cx, float Cy, float Rad, const FLinearColor& Col, float s);
	void DrawEnd(APrismDirector* D, float s);
	void DrawEndCampaign(APrismDirector* D, float s, float Cx, float Y);   // crests after a campaign win, the debrief after a loss
	void DrawAtmosphere(APrismDirector* D, float s);   // fireflies and slow sunbeams over the garden
	void DrawHelp(APrismDirector* D, float s);         // how-to-play guide with real pictures of the game
	void DrawCardTip(APrismDirector* D, float s);      // stats and fusions of the hovered card
	void DrawFieldTip(APrismDirector* D, float s);     // the field inspector: a placed defender's state and tray fusions
	void DrawFoeCallout(APrismDirector* D, float s);   // the New Murk side card under the progress panel
	void DrawFusionReveal(APrismDirector* D, float s); // the "what you got" card beside a first-time fusion
	void DrawCoach(APrismDirector* D, float s);        // the First Light guide: step card + a pulse on what it asks for
	void DrawScores(APrismDirector* D, float s);       // the saved high-score table
	void DrawGraphics(APrismDirector* D, float s);     // the Ultra / Medium / Low picker
	void DrawComfort(APrismDirector* D, float s, float Y, float H, float Cx);   // its Comfort tab
	void DrawDifficulty(APrismDirector* D, float s);   // the Glimmer / Steadfast / Shatterpoint / Blackglass picker
	void DrawPuzzle(APrismDirector* D, float s);       // the hand-authored-board picker
	void DrawCampaign(APrismDirector* D, float s);     // level map and pre-level card picker
	void DrawShop(APrismDirector* D, float s);         // the Facet Shop: item ranks bought with Facets
	void DrawModes(APrismDirector* D, float s);        // the title Modes hub: Vigil / Trials / Curios / Riddles
	void DrawWardrobe(APrismDirector* D, float s);     // the Wardrobe: 14 skinned units, a live portrait and three swatches
	void DrawGeode(APrismDirector* D, float s);        // the Geode: 6 crystal sockets, the nodule queue and the harvest pill
	void DrawFog(APrismDirector* D, float s);          // Greyveil board: mist over the right-hand columns
	void DrawVigil(APrismDirector* D, float s);        // the Vigil: the watch banner and the Respite card panel
	// One of the guide's pictures (Content/HelpShots), captured from the game itself with "--help-shots".
	// Name is "page1".."page4" or "keys"; the sharper 2x file is used on large screens.
	UTexture2D* HelpPicture(const FString& Name, float s);
	void DrawPicture(UTexture2D* Tex, float X, float Y, float W, float H);
	UPROPERTY()
	TMap<FString, TObjectPtr<UTexture2D>> HelpPics;
	TSet<FString> HelpPicsTried;

	UFont* Font = nullptr;
	float FontBaseH = 1.f;
	float SizePerPx = 0.f;   // font size that gives 1 pixel of line height
	bool bCrisp = false;     // runtime font cache available
	float Now = 0.f;         // real seconds, for gentle animation
	float TextMul = 1.f;     // Comfort text size (1, 1.15 or 1.3), applied to every text size

	// Centre-of-screen layout: every banner that sits on the middle column reserves its band here once per
	// frame, in a fixed priority order, so two of them can never land on top of each other.
	enum ECenterSlot : uint8 { CsWatch, CsGoal, CsComboPill, CsBanner, CsShout, CsInterrupt, CsComboText, CsCount };
	float CenterTop[CsCount] = {};   // assigned top edge of each slot this frame (< 0: not shown)
	float CenterCursor = 0.f;
	float ReserveCenter(float PrefTop, float Height, float s);   // top = max(PrefTop, below the last reserved band)
	void LayoutCenter(APrismDirector* D, float s);
	void NoteCenter(APrismDirector* D, float X, float Y, float W, float H);   // record a drawn centre rect for the self-test
};
