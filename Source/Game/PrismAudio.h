#pragma once

#include "CoreMinimal.h"
#include "Sound/SoundWaveProcedural.h"
#include "HAL/CriticalSection.h"
#include "PrismAudio.generated.h"

// Every sound in the game. All of them are synthesised in code at start-up (PrismAudio.cpp).
enum class ESfx : uint8
{
	Place, Fuse, Shoot, Hit, Lob, Mist, Boom, Freeze, Bite, Smash, Pop, Pylon,
	Collect, SkyMote, Horn, Warn, Win, Lose, Click, Error, Shovel, Ready, Count
};

// Music tracks. A "Surge" layer (extra drums and a lead) can ride on top of the battle theme.
// Ember and Drift are the Emberwaste and Driftspan battle variants (same Surge idea, their own loops).
enum class EMusic : uint8 { None, Title, Battle, Ember, Drift };

// One endless procedural stream that mixes short effect voices and looping music on the audio thread.
UCLASS()
class UPrismSynthWave : public USoundWaveProcedural
{
	GENERATED_BODY()

public:
	static constexpr int32 SR = 32000;

	UPrismSynthWave(const FObjectInitializer& OI);

	// synthesise every effect and both music loops (game thread, before playback starts)
	void Build();

	// game thread
	void Play(ESfx S, float Gain = 1.f, float InPitch = 1.f);
	void SetMusic(EMusic M);
	void SetSurge(float Amount);           // 0..1 extra drums and lead on the battle theme
	void SetVolumes(float Music, float Sfx);
	void SetDuck(float Amount);            // 0..1, softens music (pause, book)

	virtual int32 OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples) override;

	// self-test probes: a battle track's loop length in samples (0 for None / Title / before Build),
	// and a cheap fingerprint of its first seconds so two variants can be told apart
	int32 LoopSamples(EMusic M) const;
	double LoopPrint(EMusic M) const;

private:
	struct FVoice
	{
		const TArray<float>* Data = nullptr;
		double Pos = 0.0;
		float Rate = 1.f;
		float Gain = 1.f;
		uint8 Sfx = 0;
	};

	TArray<float> Clips[(int32)ESfx::Count];
	// the battle variants: 0 Battle, 1 Ember, 2 Drift (each with its own Surge layer)
	static constexpr int32 NumBattle = 3;
	static int32 BattleSlot(EMusic M) { return M == EMusic::Battle ? 0 : M == EMusic::Ember ? 1 : M == EMusic::Drift ? 2 : -1; }
	TArray<float> TitleLoop, BattleLoops[NumBattle], SurgeLoops[NumBattle];

	FCriticalSection Lock;
	TArray<FVoice> Voices;      // audio thread owns, guarded by Lock
	TArray<FVoice> Incoming;    // game thread pushes, guarded by Lock
	EMusic WantMusic = EMusic::None;
	float WantSurge = 0.f, WantMusicVol = 0.55f, WantSfxVol = 0.9f, WantDuck = 0.f;

	// audio thread state
	float GTitle = 0.f, GSurge = 0.f, GMusicVol = 0.55f, GSfxVol = 0.9f, GDuck = 0.f;
	float GBattle[NumBattle] = { 0.f, 0.f, 0.f };
	int32 PosTitle = 0;
	int32 PosBattle[NumBattle] = { 0, 0, 0 };
	TArray<float> Mix;
	bool bBuilt = false;
	double LastPlay[(int32)ESfx::Count];   // game thread: throttles rapid repeats
};
