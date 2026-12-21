#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PrismPiece.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UInstancedStaticMeshComponent;
class USceneComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

// Engine cubes plus shapes generated at start-up (PrismMesh.cpp)
enum class EShape : uint8
{
	Cube, Sphere, Cylinder, Cone, Torus, Leaf, Petal, Rock, RockB, RockC, Gem, Tile, Dome, Tube, Horn, Drop,
	Capsule, Pot, Bush, BushB, Bloom, Bloom8, GrassA, GrassB, GrassC, Ring, Count
};

// Surface look
enum class EMat : uint8 { Matte, Gloss, Glow, Ghost, Count };

enum class EAnim : uint8 { Pitch, Roll, Yaw, Bob, Pulse, Spin, Slide };

// Shared shapes + materials. Loaded once by the director.
struct FPrismAssets
{
	UStaticMesh* Meshes[(int32)EShape::Count] = {};
	UMaterialInterface* Mats[(int32)EMat::Count] = {};
	UMaterialInterface* Material = nullptr; // matte, kept for older callers
	bool Load();
	// shared colour instances for scenery that never changes colour
	UMaterialInstanceDynamic* SharedMid(EMat M, const FLinearColor& Color) const;
private:
	mutable TMap<uint32, UMaterialInstanceDynamic*> Cache;
};

// A visual made from coloured shapes. Gameplay lives in the director.
UCLASS()
class APrismPiece : public AActor
{
	GENERATED_BODY()

public:
	APrismPiece();

	// Group = pivot to attach to (-1 = root). Returns the part index.
	int32 AddPart(const FPrismAssets& A, EShape Shape, const FVector& Rel, const FVector& Scale, const FLinearColor& Color,
		const FRotator& Rot = FRotator::ZeroRotator, bool bShadow = true, EMat M = EMat::Matte, int32 Group = -1);
	// scenery part: shared material, not affected by Flash / brightness
	void AddDeco(const FPrismAssets& A, EShape Shape, const FVector& Rel, const FVector& Scale, const FLinearColor& Color,
		const FRotator& Rot = FRotator::ZeroRotator, EMat M = EMat::Matte, bool bShadow = true, int32 Group = -1);
	// many copies of one shape in one draw (dense grass, pebbles). Transforms are relative to the piece.
	void AddCarpet(const FPrismAssets& A, EShape Shape, const TArray<FTransform>& Xf, const FLinearColor& Color,
		EMat M = EMat::Matte, bool bShadow = false);
	// an empty pivot that parts and other pivots can hang from
	int32 AddGroup(const FVector& Rel, const FRotator& Rot = FRotator::ZeroRotator, int32 Parent = -1);
	// animate a pivot (or a part when bPart) around its rest pose
	void Anim(int32 Index, EAnim Kind, float Amp, float Freq, float Phase = 0.f, bool bPart = false);

	void Flash(float Seconds = 0.2f);    // FlashEffect.Main 0x1803f1120: 0.2 s
	void SetPartVisible(int32 Index, bool bVisible);
	void SetGroupVisible(int32 Index, bool bVisible);
	void SetPartColor(int32 Index, const FLinearColor& Color);
	// replace every part's base colour at once (one material pass); Cols must have one entry per part
	void SetAllColors(const TArray<FLinearColor>& Cols);
	void SetBrightness(float Mul);
	void SetFade(float Alpha);           // translucent parts only
	void SetRate(float R) { Rate = R; }  // animation speed (0 = frozen)
	void Kick(float Amount = 1.f);       // recoil squash
	void SetBaseScale(const FVector& S);

	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Parts;

	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Mids;

	UPROPERTY()
	TArray<TObjectPtr<USceneComponent>> Groups;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Decos;

	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Carpets;

	TArray<FLinearColor> BaseColors;
	TArray<EMat> PartMats;

private:
	struct FAnim
	{
		USceneComponent* C = nullptr;
		EAnim Kind = EAnim::Bob;
		float Amp = 0.f, Freq = 1.f, Phase = 0.f;
		FVector Loc = FVector::ZeroVector;
		FRotator Rot = FRotator::ZeroRotator;
		FVector Scale = FVector::OneVector;
	};
	USceneComponent* Parent(int32 Group) const;
	void ApplyColors();
	TArray<FAnim> Anims;
	float FlashLeft = 0.f;
	float Brightness = 1.f;
	float Fade = 1.f;
	float Rate = 1.f;
	float Clock = 0.f;
	float KickLeft = 0.f;
	FVector BaseScale = FVector::OneVector;
};
