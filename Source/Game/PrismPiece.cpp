#include "PrismPiece.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "PrismMesh.h"

static const FName ColorParam(TEXT("Color"));
static const FName RoughParam(TEXT("Roughness"));
static const FName OpacityParam(TEXT("Opacity"));

bool FPrismAssets::Load()
{
	// Prism's own surfaces (Tools/make_materials.py): soft subsurface, clear-coat gloss, unlit glow.
	// Each falls back to an engine material so the game still runs without them.
	auto Try = [](const TCHAR* Path) { return LoadObject<UMaterialInterface>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet); };
	Mats[(int32)EMat::Matte] = Try(TEXT("/Game/Prism/M_PrismSoft.M_PrismSoft"));
	if (!Mats[(int32)EMat::Matte]) Mats[(int32)EMat::Matte] = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	Mats[(int32)EMat::Gloss] = Try(TEXT("/Game/Prism/M_PrismGloss.M_PrismGloss"));
	if (!Mats[(int32)EMat::Gloss]) Mats[(int32)EMat::Gloss] = Mats[(int32)EMat::Matte];
	Mats[(int32)EMat::Glow] = Try(TEXT("/Game/Prism/M_PrismGlow.M_PrismGlow"));
	if (!Mats[(int32)EMat::Glow]) Mats[(int32)EMat::Glow] = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial"));
	Mats[(int32)EMat::Ghost] = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineDebugMaterials/M_SimpleUnlitTranslucent.M_SimpleUnlitTranslucent"));
	if (!Mats[(int32)EMat::Glow]) Mats[(int32)EMat::Glow] = Mats[(int32)EMat::Matte];
	if (!Mats[(int32)EMat::Ghost]) Mats[(int32)EMat::Ghost] = Mats[(int32)EMat::Glow];
	Material = Mats[(int32)EMat::Matte];
	if (!Material) return false;

	Meshes[(int32)EShape::Cube] = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (!Meshes[(int32)EShape::Cube]) return false;

	using namespace PrismMesh;
	auto Put = [&](EShape S, const FMeshBuild& B, const TCHAR* Name) { Meshes[(int32)S] = B.Make(Material, Name); };
	Put(EShape::Sphere, Ball(), TEXT("Ball"));
	Put(EShape::Cylinder, Cylinder(), TEXT("Cyl"));
	Put(EShape::Cone, Cone(), TEXT("Cone"));
	Put(EShape::Torus, Torus(), TEXT("Torus"));
	Put(EShape::Ring, Torus(46.f, 4.f), TEXT("Ring"));
	Put(EShape::Leaf, Leaf(), TEXT("Leaf"));
	Put(EShape::Petal, Petal(), TEXT("Petal"));
	Put(EShape::Rock, Rock(3), TEXT("RockA"));
	Put(EShape::RockB, Rock(11), TEXT("RockB"));
	Put(EShape::RockC, Rock(27), TEXT("RockC"));
	Put(EShape::Gem, Gem(), TEXT("Gem"));
	Put(EShape::Tile, Tile(), TEXT("Tile"));
	Put(EShape::Dome, Dome(), TEXT("Dome"));
	Put(EShape::Tube, Tube(), TEXT("Tube"));
	Put(EShape::Horn, Horn(), TEXT("Horn"));
	Put(EShape::Drop, Drop(), TEXT("Drop"));
	Put(EShape::Capsule, Capsule(), TEXT("Capsule"));
	Put(EShape::Pot, Pot(), TEXT("Pot"));
	Put(EShape::Bush, Bush(5), TEXT("BushA"));
	Put(EShape::BushB, Bush(17), TEXT("BushB"));
	Put(EShape::Bloom, Bloom(5), TEXT("Bloom5"));
	Put(EShape::Bloom8, Bloom(9), TEXT("Bloom9"));
	Put(EShape::GrassA, Grass(1, 70, 96.f, 6.f, 16.f), TEXT("GrassA"));
	Put(EShape::GrassB, Grass(2, 40, 90.f, 9.f, 24.f), TEXT("GrassB"));
	Put(EShape::GrassC, Grass(3, 24, 60.f, 14.f, 34.f), TEXT("GrassC"));
	for (UStaticMesh* M : Meshes) if (!M) return false;
	return true;
}

UMaterialInstanceDynamic* FPrismAssets::SharedMid(EMat M, const FLinearColor& Color) const
{
	const FColor Q = Color.ToFColor(false);
	const uint32 Key = HashCombine(Q.DWColor(), (uint32)M);
	if (UMaterialInstanceDynamic** Found = Cache.Find(Key)) return *Found;
	UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Mats[(int32)M], GetTransientPackage());
	Mid->SetVectorParameterValue(ColorParam, Color);
	Mid->SetScalarParameterValue(RoughParam, M == EMat::Gloss ? 0.22f : 0.72f);
	Mid->SetScalarParameterValue(OpacityParam, Color.A);
	Mid->AddToRoot();
	Cache.Add(Key, Mid);
	return Mid;
}

APrismPiece::APrismPiece()
{
	PrimaryActorTick.bCanEverTick = true;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	RootComponent = Root;
}

USceneComponent* APrismPiece::Parent(int32 Group) const
{
	return Groups.IsValidIndex(Group) && Groups[Group] ? Groups[Group].Get() : RootComponent.Get();
}

static UStaticMeshComponent* MakeMesh(APrismPiece* Owner, USceneComponent* Parent, UStaticMesh* Mesh, const FVector& Rel, const FVector& Scale, const FRotator& Rot, bool bShadow)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner);
	C->SetMobility(EComponentMobility::Movable);
	C->SetStaticMesh(Mesh);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetGenerateOverlapEvents(false);
	C->SetCastShadow(bShadow);
	C->SetupAttachment(Parent);
	C->SetRelativeLocation(Rel);
	C->SetRelativeRotation(Rot);
	C->SetRelativeScale3D(Scale);
	C->RegisterComponent();
	Owner->AddInstanceComponent(C);
	return C;
}

int32 APrismPiece::AddPart(const FPrismAssets& A, EShape Shape, const FVector& Rel, const FVector& Scale, const FLinearColor& Color, const FRotator& Rot, bool bShadow, EMat M, int32 Group)
{
	if (M == EMat::Ghost || M == EMat::Glow) bShadow = false;
	UStaticMeshComponent* C = MakeMesh(this, Parent(Group), A.Meshes[(int32)Shape], Rel, Scale, Rot, bShadow);
	UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(A.Mats[(int32)M], this);
	Mid->SetVectorParameterValue(ColorParam, Color);
	Mid->SetScalarParameterValue(RoughParam, M == EMat::Gloss ? 0.22f : 0.6f);
	Mid->SetScalarParameterValue(OpacityParam, Color.A);
	C->SetMaterial(0, Mid);

	Parts.Add(C);
	Mids.Add(Mid);
	BaseColors.Add(Color);
	PartMats.Add(M);
	return Parts.Num() - 1;
}

void APrismPiece::AddDeco(const FPrismAssets& A, EShape Shape, const FVector& Rel, const FVector& Scale, const FLinearColor& Color, const FRotator& Rot, EMat M, bool bShadow, int32 Group)
{
	if (M == EMat::Ghost || M == EMat::Glow) bShadow = false;
	UStaticMeshComponent* C = MakeMesh(this, Parent(Group), A.Meshes[(int32)Shape], Rel, Scale, Rot, bShadow);
	C->SetMaterial(0, A.SharedMid(M, Color));
	Decos.Add(C);
}

void APrismPiece::AddCarpet(const FPrismAssets& A, EShape Shape, const TArray<FTransform>& Xf, const FLinearColor& Color, EMat M, bool bShadow)
{
	if (Xf.Num() == 0) return;
	UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this);
	C->SetMobility(EComponentMobility::Movable);
	C->SetStaticMesh(A.Meshes[(int32)Shape]);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetGenerateOverlapEvents(false);
	C->SetCastShadow(bShadow);
	C->bAffectDistanceFieldLighting = false;
	C->SetupAttachment(RootComponent);
	C->SetMaterial(0, A.SharedMid(M, Color));
	C->RegisterComponent();
	AddInstanceComponent(C);
	C->AddInstances(Xf, false, false);
	Carpets.Add(C);
}

int32 APrismPiece::AddGroup(const FVector& Rel, const FRotator& Rot, int32 ParentGroup)
{
	USceneComponent* G = NewObject<USceneComponent>(this);
	G->SetMobility(EComponentMobility::Movable);
	G->SetupAttachment(Parent(ParentGroup));
	G->SetRelativeLocation(Rel);
	G->SetRelativeRotation(Rot);
	G->RegisterComponent();
	AddInstanceComponent(G);
	Groups.Add(G);
	return Groups.Num() - 1;
}

void APrismPiece::Anim(int32 Index, EAnim Kind, float Amp, float Freq, float Phase, bool bPart)
{
	USceneComponent* C = nullptr;
	if (bPart) { if (Parts.IsValidIndex(Index)) C = Parts[Index]; }
	else if (Groups.IsValidIndex(Index)) C = Groups[Index];
	if (!C) return;
	FAnim An;
	An.C = C; An.Kind = Kind; An.Amp = Amp; An.Freq = Freq; An.Phase = Phase;
	An.Loc = C->GetRelativeLocation(); An.Rot = C->GetRelativeRotation(); An.Scale = C->GetRelativeScale3D();
	Anims.Add(An);
}

void APrismPiece::Flash(float Seconds)
{
	FlashLeft = Seconds;
	ApplyColors();
}

void APrismPiece::SetPartVisible(int32 Index, bool bVisible)
{
	if (Parts.IsValidIndex(Index) && Parts[Index]) Parts[Index]->SetVisibility(bVisible, true);
}

void APrismPiece::SetGroupVisible(int32 Index, bool bVisible)
{
	if (Groups.IsValidIndex(Index) && Groups[Index]) Groups[Index]->SetVisibility(bVisible, true);
}

void APrismPiece::SetPartColor(int32 Index, const FLinearColor& Color)
{
	if (!BaseColors.IsValidIndex(Index)) return;
	BaseColors[Index] = Color;
	ApplyColors();
}

void APrismPiece::SetAllColors(const TArray<FLinearColor>& Cols)
{
	if (Cols.Num() != BaseColors.Num()) return;
	BaseColors = Cols;
	ApplyColors();
}

void APrismPiece::SetBrightness(float Mul)
{
	if (FMath::IsNearlyEqual(Mul, Brightness)) return;
	Brightness = Mul;
	ApplyColors();
}

void APrismPiece::SetFade(float Alpha)
{
	if (FMath::IsNearlyEqual(Alpha, Fade, 0.004f)) return;
	Fade = Alpha;
	ApplyColors();
}

void APrismPiece::Kick(float Amount)
{
	KickLeft = FMath::Clamp(Amount, 0.f, 1.f);
}

void APrismPiece::SetBaseScale(const FVector& S)
{
	BaseScale = S;
	SetActorScale3D(S);
}

void APrismPiece::ApplyColors()
{
	for (int32 i = 0; i < Mids.Num(); ++i)
	{
		const bool bGhost = PartMats[i] == EMat::Ghost;
		FLinearColor C = BaseColors[i] * Brightness;
		// hit flash: brightness 1 + 15 x seconds left (4x at 0.2 s, back to 1x at 0)
		if (FlashLeft > 0.f) { const float Boost = 1.f + 15.f * FlashLeft; C.R *= Boost; C.G *= Boost; C.B *= Boost; }
		C.A = bGhost ? BaseColors[i].A * Fade : 1.f;
		if (bGhost) C *= FLinearColor(Fade, Fade, Fade, 1.f);
		Mids[i]->SetVectorParameterValue(ColorParam, C);
		if (bGhost) Mids[i]->SetScalarParameterValue(OpacityParam, C.A);
	}
}

void APrismPiece::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (FlashLeft > 0.f)
	{
		FlashLeft = FMath::Max(0.f, FlashLeft - DeltaSeconds);
		ApplyColors();   // the flash fades every frame, not just on/off
	}
	Clock += DeltaSeconds * Rate;
	for (const FAnim& An : Anims)
	{
		if (!An.C) continue;
		const float S = FMath::Sin(2.f * PI * An.Freq * Clock + An.Phase) * An.Amp;
		switch (An.Kind)
		{
		case EAnim::Pitch: An.C->SetRelativeRotation(An.Rot + FRotator(S, 0.f, 0.f)); break;
		case EAnim::Roll: An.C->SetRelativeRotation(An.Rot + FRotator(0.f, 0.f, S)); break;
		case EAnim::Yaw: An.C->SetRelativeRotation(An.Rot + FRotator(0.f, S, 0.f)); break;
		case EAnim::Bob: An.C->SetRelativeLocation(An.Loc + FVector(0.f, 0.f, S)); break;
		case EAnim::Slide: An.C->SetRelativeLocation(An.Loc + FVector(S, 0.f, 0.f)); break;
		case EAnim::Pulse: An.C->SetRelativeScale3D(An.Scale * (1.f + S)); break;
		case EAnim::Spin: An.C->SetRelativeRotation(An.Rot + FRotator(0.f, FMath::Fmod(An.Amp * Clock + An.Phase, 360.f), 0.f)); break;
		}
	}
	if (KickLeft > 0.f)
	{
		KickLeft = FMath::Max(0.f, KickLeft - DeltaSeconds * 6.f);
		const float K = FMath::Sin(KickLeft * PI) * 0.16f;
		SetActorScale3D(BaseScale * FVector(1.f + K, 1.f + K, 1.f - K));
	}
}
