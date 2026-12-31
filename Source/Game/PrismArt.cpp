// All the looks: the garden scene, every defender, every enemy, bolts and motes.
// Everything is assembled from the generated shapes in PrismMesh.cpp.

#include "PrismDirector.h"
#include "PrismData.h"
#include "PrismPiece.h"
#include "Engine/World.h"
#include "Engine/Level.h"
#include "Engine/DirectionalLight.h"
#include "Components/LightComponent.h"
#include "Engine/PostProcessVolume.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/ModelComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/SkyLight.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"

namespace PrismArtLocal
{
	const FRotator R0(0.f, 0.f, 0.f);

	FLinearColor Mul(const FLinearColor& C, float K) { return FLinearColor(C.R * K, C.G * K, C.B * K, C.A); }
	FLinearColor Mix(const FLinearColor& A, const FLinearColor& B, float T)
	{
		return FLinearColor(FMath::Lerp(A.R, B.R, T), FMath::Lerp(A.G, B.G, T), FMath::Lerp(A.B, B.B, T), FMath::Lerp(A.A, B.A, T));
	}
	FLinearColor Alpha(const FLinearColor& C, float A) { return FLinearColor(C.R, C.G, C.B, A); }
	FRotator PointZ(const FVector& Dir) { return FRotationMatrix::MakeFromZ(Dir.GetSafeNormal()).Rotator(); }

	const FLinearColor White(0.95f, 0.95f, 0.92f);
	const FLinearColor Ink(0.02f, 0.02f, 0.03f);
	const FLinearColor LeafG(0.16f, 0.5f, 0.13f);
	const FLinearColor LeafD(0.09f, 0.33f, 0.08f);
	const FLinearColor StemG(0.2f, 0.5f, 0.15f);
	const FLinearColor Moss(0.22f, 0.42f, 0.12f);
	const FLinearColor Bone(0.92f, 0.88f, 0.76f);

	// sun strength; the sky, fog and exposure are balanced against it
	constexpr float SunLux = 6.5f;

	// the film look shared by the board camera and the card portrait cameras
	void ApplyLook(FPostProcessSettings& PS, bool bPortrait = false)
	{
		PS.bOverride_AutoExposureMethod = true;
		PS.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
		PS.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
		PS.AutoExposureApplyPhysicalCameraExposure = 0;
		PS.bOverride_AutoExposureBias = true;
		PS.AutoExposureBias = bPortrait ? -0.9f : -1.7f;
		// filmic curve: soft toe for deep shadows, gentle shoulder so glows don't clip
		PS.bOverride_FilmToe = true;          PS.FilmToe = 0.6f;
		PS.bOverride_FilmShoulder = true;     PS.FilmShoulder = 0.3f;
		PS.bOverride_ExpandGamut = true;      PS.ExpandGamut = 1.f;
		PS.bOverride_WhiteTemp = true;        PS.WhiteTemp = 6200.f;
		// grade: warm sunny highlights, cool shadows, rich midtones
		PS.bOverride_ColorSaturation = true;  PS.ColorSaturation = FVector4(1.08f, 1.08f, 1.08f, 1.12f);
		PS.bOverride_ColorContrast = true;    PS.ColorContrast = FVector4(1.f, 1.f, 1.f, 1.08f);
		PS.bOverride_ColorGainHighlights = true;   PS.ColorGainHighlights = FVector4(1.04f, 1.01f, 0.95f, 1.f);
		PS.bOverride_ColorSaturationHighlights = true; PS.ColorSaturationHighlights = FVector4(1.f, 1.f, 1.f, 0.96f);
		PS.bOverride_ColorGainShadows = true;      PS.ColorGainShadows = FVector4(0.94f, 0.98f, 1.06f, 1.f);
		PS.bOverride_ColorSaturationShadows = true; PS.ColorSaturationShadows = FVector4(1.f, 1.f, 1.f, 1.1f);
		PS.bOverride_ColorContrastMidtones = true; PS.ColorContrastMidtones = FVector4(1.f, 1.f, 1.f, 1.04f);
		// lens
		PS.bOverride_BloomIntensity = true;   PS.BloomIntensity = bPortrait ? 0.5f : 0.75f;
		PS.bOverride_BloomThreshold = true;   PS.BloomThreshold = -1.f;
		PS.bOverride_VignetteIntensity = true; PS.VignetteIntensity = bPortrait ? 0.55f : 0.32f;
		PS.bOverride_SceneFringeIntensity = true; PS.SceneFringeIntensity = bPortrait ? 0.f : 0.12f;
		PS.bOverride_LensFlareIntensity = true;   PS.LensFlareIntensity = bPortrait ? 0.f : 0.18f;
		PS.bOverride_FilmGrainIntensity = true;   PS.FilmGrainIntensity = bPortrait ? 0.f : 0.04f;
		// contact and crevice shading
		PS.bOverride_AmbientOcclusionIntensity = true; PS.AmbientOcclusionIntensity = 0.55f;
		PS.bOverride_AmbientOcclusionRadius = true;    PS.AmbientOcclusionRadius = 60.f;
		if (bPortrait)
		{
			// portraits render once into a small texture: no GI or ray-traced reflections needed
			PS.bOverride_DynamicGlobalIlluminationMethod = true;
			PS.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
			PS.bOverride_ReflectionMethod = true;
			PS.ReflectionMethod = EReflectionMethod::None;
		}
		else
		{
			PS.bOverride_DynamicGlobalIlluminationMethod = true;
			PS.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::Lumen;
			PS.bOverride_ReflectionMethod = true;
			PS.ReflectionMethod = EReflectionMethod::Lumen;
			PS.bOverride_LumenSceneLightingQuality = true; PS.LumenSceneLightingQuality = 2.f;
			PS.bOverride_LumenFinalGatherQuality = true;   PS.LumenFinalGatherQuality = 2.f;
			PS.bOverride_LumenReflectionQuality = true;    PS.LumenReflectionQuality = 2.f;
			PS.bOverride_LumenSceneDetail = true;          PS.LumenSceneDetail = 2.f;
			PS.bOverride_LumenSkylightLeaking = true;      PS.LumenSkylightLeaking = 0.06f;
			// diorama depth of field: the board stays sharp, the far hedges and near rim soften slightly
			PS.bOverride_DepthOfFieldFocalDistance = true; PS.DepthOfFieldFocalDistance = 1300.f;
			PS.bOverride_DepthOfFieldFstop = true;         PS.DepthOfFieldFstop = 2.f;
			PS.bOverride_DepthOfFieldSensorWidth = true;   PS.DepthOfFieldSensorWidth = 96.f;
			PS.bOverride_DepthOfFieldFocalRegion = true;   PS.DepthOfFieldFocalRegion = 250.f;
		}
	}

	// small wrapper so the builders read short
	struct FArt
	{
		APrismPiece* P;
		const FPrismAssets& A;
		FArt(APrismPiece* InP, const FPrismAssets& InA) : P(InP), A(InA) {}

		int32 Part(EShape S, const FVector& Rel, const FVector& Sc, const FLinearColor& C, const FRotator& R = FRotator::ZeroRotator,
			int32 G = -1, EMat M = EMat::Matte, bool bShadow = true)
		{
			return P->AddPart(A, S, Rel, Sc, C, R, bShadow, M, G);
		}
		void Deco(EShape S, const FVector& Rel, const FVector& Sc, const FLinearColor& C, const FRotator& R = FRotator::ZeroRotator,
			int32 G = -1, EMat M = EMat::Matte, bool bShadow = true)
		{
			P->AddDeco(A, S, Rel, Sc, C, R, M, bShadow, G);
		}
		int32 Group(const FVector& Rel, const FRotator& R = FRotator::ZeroRotator, int32 Parent = -1) { return P->AddGroup(Rel, R, Parent); }
		int32 Anim(int32 G, EAnim K, float Amp, float Freq, float Phase = 0.f) { P->Anim(G, K, Amp, Freq, Phase); return G; }
		void AnimPart(int32 Index, EAnim K, float Amp, float Freq, float Phase = 0.f) { P->Anim(Index, K, Amp, Freq, Phase, true); }
	};

	// ------------------------------------------------------------------ shared bits

	// rooted base: soil mound, pebbles and grass tufts
	void Soil(FArt& F, float R = 1.f)
	{
		F.Part(EShape::Dome, FVector(0, 0, -3), FVector(0.7f * R, 0.66f * R, 0.15f * R), FLinearColor(0.17f, 0.1f, 0.05f), R0, -1, EMat::Matte, false);
		F.Part(EShape::Dome, FVector(3, 2, -1), FVector(0.5f * R, 0.48f * R, 0.13f * R), FLinearColor(0.25f, 0.16f, 0.08f), R0, -1, EMat::Matte, false);
		for (int32 k = 0; k < 5; ++k)
		{
			const float Ang = FMath::DegreesToRadians(15.f + k * 72.f);
			const FLinearColor Peb = (k % 2) ? FLinearColor(0.42f, 0.4f, 0.36f) : FLinearColor(0.3f, 0.27f, 0.24f);
			F.Part(EShape::RockB, FVector(FMath::Cos(Ang) * 29.f * R, FMath::Sin(Ang) * 27.f * R, 2.f), FVector(0.07f + 0.02f * (k % 3)), Peb,
				FRotator(0, k * 50.f, 0), -1, EMat::Matte, false);
		}
		for (int32 k = 0; k < 4; ++k)
		{
			const float Ang = FMath::DegreesToRadians(40.f + k * 90.f);
			F.Part(k % 2 ? EShape::GrassC : EShape::GrassB, FVector(FMath::Cos(Ang) * 34.f * R, FMath::Sin(Ang) * 33.f * R, 0.f), FVector(0.2f),
				k % 2 ? LeafG : Moss, FRotator(0, k * 77.f, 0), -1, EMat::Matte, false);
		}
	}

	// two eyes on group G at centre C; Fwd +1 looks along +X, -1 along -X; Brow > 0 = angry brows
	void Eyes(FArt& F, int32 G, const FVector& C, float Gap, float Size, float Fwd, float Brow = 0.f,
		const FLinearColor& Iris = FLinearColor(0.03f, 0.03f, 0.05f))
	{
		for (int32 s = -1; s <= 1; s += 2)
		{
			const FVector E = C + FVector(0, s * Gap, 0);
			F.Part(EShape::Sphere, E, FVector(Size * 0.7f, Size, Size * 1.15f), White, R0, G, EMat::Gloss, false);
			F.Part(EShape::Sphere, E + FVector(Fwd * Size * 26.f, -s * Size * 4.f, Size * 4.f), FVector(Size * 0.42f, Size * 0.56f, Size * 0.66f), Iris, R0, G, EMat::Gloss, false);
			F.Part(EShape::Sphere, E + FVector(Fwd * Size * 40.f, -s * Size * 8.f, Size * 20.f), FVector(Size * 0.15f), FLinearColor(1.5f, 1.5f, 1.5f), R0, G, EMat::Glow, false);
			if (Brow != 0.f)
				F.Part(EShape::Capsule, E + FVector(Fwd * Size * 18.f, 0, Size * 62.f), FVector(Size * 0.22f, Size * 0.22f, Size * 0.95f), FLinearColor(0.05f, 0.04f, 0.03f),
					FRotator(0, 0, 90.f - s * Brow), G, EMat::Matte, false);
		}
	}

	// small dots scattered over an ellipsoid (radii in world units)
	void Speckles(FArt& F, int32 G, const FVector& C, const FVector& Radii, int32 N, float Size, const FLinearColor& Col, int32 Seed, float MinZ = -0.3f, float MinX = -1.f)
	{
		FRandomStream S(Seed);
		int32 Made = 0;
		for (int32 Tries = 0; Tries < N * 6 && Made < N; ++Tries)
		{
			const FVector D = S.GetUnitVector();
			if (D.Z < MinZ || D.X < MinX) continue;
			F.Part(EShape::Sphere, C + D * Radii * 0.96f, FVector(Size * S.FRandRange(0.7f, 1.25f)), Col, R0, G, EMat::Matte, false);
			++Made;
		}
	}

	// ring of leaves at the base
	void LeafRing(FArt& F, int32 G, float Z, int32 N, float Len, float Lift, float Yaw0 = 0.f)
	{
		for (int32 k = 0; k < N; ++k)
			F.Part(EShape::Leaf, FVector(0, 0, Z), FVector(Len, Len * 0.55f, Len * 0.5f), k % 2 ? LeafD : LeafG, FRotator(Lift + (k % 3) * 6.f, Yaw0 + k * 360.f / N, 0), G);
	}

	// swaying stem; returns the sway pivot (head goes at Base + (0,0,H))
	int32 Stalk(FArt& F, const FVector& Base, float H, float Thick, const FLinearColor& Col, float Phase, float Lean = 0.f)
	{
		const int32 Sway = F.Group(Base, FRotator(0, 0, Lean));
		F.Anim(Sway, EAnim::Roll, 3.f, 0.5f, Phase);
		F.Part(EShape::Cylinder, FVector(0, 0, H * 0.27f), FVector(Thick, Thick, H * 0.56f / 100.f), Col, FRotator(3, 0, 0), Sway);
		F.Part(EShape::Cylinder, FVector(-1.f, 0, H * 0.75f), FVector(Thick * 0.85f, Thick * 0.85f, H * 0.52f / 100.f), Mul(Col, 1.1f), FRotator(-4, 0, 0), Sway);
		F.Part(EShape::Torus, FVector(0, 0, H * 0.52f), FVector(Thick * 1.45f, Thick * 1.45f, Thick * 2.f), Mul(Col, 0.75f), R0, Sway, EMat::Matte, false);
		F.Part(EShape::Leaf, FVector(0, 0, H * 0.52f), FVector(0.3f, 0.17f, 0.16f), LeafG, FRotator(28, 125, 0), Sway);
		F.Part(EShape::Leaf, FVector(0, 0, H * 0.46f), FVector(0.26f, 0.15f, 0.15f), LeafD, FRotator(22, -60, 0), Sway);
		return Sway;
	}

	// ------------------------------------------------------------------ shooters

	struct FHeadLook
	{
		int32 Barrels = 1;      // 1, 2 or 4
		float Size = 1.f;
		bool bCrest = true;
		bool bBackBarrel = false;
		float Brow = 0.f;
	};

	// round head with barrel(s), eyes and a leaf crest; returns the nodding pivot
	int32 ShooterHead(FArt& F, int32 Parent, const FVector& At, const FLinearColor& C, const FHeadLook& L, float Phase = 0.f)
	{
		const int32 H = F.Group(At, FRotator(0, 25, 0), Parent);
		const int32 Nod = F.Group(FVector::ZeroVector, R0, H);
		F.Anim(Nod, EAnim::Pitch, 4.f, 0.8f, Phase);
		const float S = L.Size;
		const float R = 21.f * S;
		F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.44f, 0.42f, 0.42f) * S, C, R0, Nod, EMat::Gloss);
		F.Part(EShape::Sphere, FVector(-R * 0.75f, 0, R * 0.12f), FVector(0.3f) * S, Mul(C, 0.82f), R0, Nod, EMat::Gloss);
		F.Part(EShape::Sphere, FVector(R * 0.3f, 0, -R * 0.42f), FVector(0.3f, 0.34f, 0.2f) * S, Mix(C, White, 0.38f), R0, Nod, EMat::Gloss, false);
		// barrels
		TArray<FVector2D> Offs;
		if (L.Barrels >= 4) { Offs = { FVector2D(-6.f, 5.f), FVector2D(6.f, 5.f), FVector2D(-6.f, -6.f), FVector2D(6.f, -6.f) }; }
		else if (L.Barrels == 2) { Offs = { FVector2D(-8.5f, 0.f), FVector2D(8.5f, 0.f) }; }
		else { Offs = { FVector2D(0.f, 0.f) }; }
		const float BS = L.Barrels >= 4 ? 0.58f : (L.Barrels == 2 ? 0.8f : 1.f);
		for (const FVector2D& O : Offs)
		{
			const FVector B(R * 1.05f, O.X * S, O.Y * S - R * 0.05f);
			F.Part(EShape::Tube, B, FVector(0.17f * BS, 0.17f * BS, 0.3f) * S, Mul(C, 1.05f), FRotator(-90, 0, 0), Nod, EMat::Gloss);
			F.Part(EShape::Torus, B + FVector(15.f * S, 0, 0), FVector(0.25f * BS, 0.25f * BS, 0.35f) * S, Mul(C, 0.62f), FRotator(90, 0, 0), Nod, EMat::Gloss, false);
			F.Part(EShape::Cylinder, B + FVector(13.5f * S, 0, 0), FVector(0.13f * BS, 0.13f * BS, 0.02f) * S, Ink, FRotator(90, 0, 0), Nod, EMat::Matte, false);
			F.Part(EShape::Torus, B + FVector(1.f * S, 0, 0), FVector(0.2f * BS, 0.2f * BS, 0.3f) * S, Mix(C, LeafD, 0.5f), FRotator(90, 0, 0), Nod, EMat::Matte, false);
		}
		if (L.Barrels >= 4)
			F.Part(EShape::Cylinder, FVector(R * 1.05f, 0, -R * 0.05f), FVector(0.32f, 0.32f, 0.1f) * S, Mul(C, 0.5f), FRotator(90, 0, 0), Nod, EMat::Gloss);
		if (L.bBackBarrel)
		{
			const FVector B(-R * 1.2f, 0, R * 0.1f);
			F.Part(EShape::Tube, B, FVector(0.15f, 0.15f, 0.26f) * S, Mul(C, 0.95f), FRotator(90, 0, 0), Nod, EMat::Gloss);
			F.Part(EShape::Torus, B - FVector(13.f * S, 0, 0), FVector(0.22f, 0.22f, 0.32f) * S, Mul(C, 0.6f), FRotator(90, 0, 0), Nod, EMat::Gloss, false);
		}
		Eyes(F, Nod, FVector(R * 0.5f, 0, R * 0.55f), R * 0.36f, 0.1f * S, 1.f, L.Brow);
		if (L.bCrest)
		{
			F.Part(EShape::Leaf, FVector(-R * 0.4f, 0, R * 0.7f), FVector(0.3f, 0.16f, 0.14f) * S, LeafG, FRotator(55, 180, 0), Nod);
			F.Part(EShape::Leaf, FVector(-R * 0.5f, 3, R * 0.6f), FVector(0.22f, 0.13f, 0.12f) * S, LeafD, FRotator(35, 150, 0), Nod);
		}
		Speckles(F, Nod, FVector::ZeroVector, FVector(22, 21, 21) * S, 6, 0.035f * S, Mul(C, 0.7f), 7 + L.Barrels, 0.1f, -0.6f);
		return Nod;
	}

	// a whole stem-plus-head shooter; returns the head pivot
	int32 Shooter(FArt& F, const FLinearColor& C, const FHeadLook& L)
	{
		Soil(F);
		LeafRing(F, -1, 2.f, 5, 0.34f, 12.f);
		const int32 Sway = Stalk(F, FVector::ZeroVector, 54.f, 0.09f, StemG, 0.f);
		return ShooterHead(F, Sway, FVector(0, 0, 58), C, L);
	}

	// ------------------------------------------------------------------ glowbud (a glowing tulip cup)

	void GlowbudHead(FArt& F, int32 Parent, const FVector& At, const FLinearColor& C, float Phase)
	{
		const int32 H = F.Group(At, FRotator(0, 25, 0), Parent);
		F.Anim(H, EAnim::Yaw, 6.f, 0.35f, Phase);
		// round calyx bulb with the face
		F.Part(EShape::Sphere, FVector(0, 0, 6), FVector(0.36f, 0.36f, 0.32f), Mul(StemG, 1.15f), R0, H, EMat::Gloss);
		Eyes(F, H, FVector(13.f, 0, 10.f), 6.f, 0.075f, 1.f);
		F.Part(EShape::Capsule, FVector(16.5f, 0, 2.f), FVector(0.035f, 0.035f, 0.1f), Ink, FRotator(0, 0, 90), H, EMat::Matte, false);
		for (int32 s = -1; s <= 1; s += 2)
			F.Part(EShape::Sphere, FVector(13.5f, s * 10.5f, 4.f), FVector(0.045f), FLinearColor(1.f, 0.45f, 0.4f), R0, H, EMat::Matte, false);
		// cup of petals
		const int32 Cup = F.Group(FVector(0, 0, 18), R0, H);
		for (int32 k = 0; k < 7; ++k)
			F.Part(EShape::Petal, FVector::ZeroVector, FVector(0.34f, 0.24f, 0.22f), Mix(C, FLinearColor(1.f, 0.4f, 0.05f), 0.25f), FRotator(52, k * 360.f / 7.f, 0), Cup, EMat::Gloss);
		for (int32 k = 0; k < 7; ++k)
			F.Part(EShape::Petal, FVector(0, 0, 2), FVector(0.27f, 0.2f, 0.2f), Mix(C, FLinearColor(1.f, 0.95f, 0.6f), 0.4f), FRotator(68, 25.7f + k * 360.f / 7.f, 0), Cup, EMat::Gloss);
		// glowing orb held in the cup
		const int32 Orb = F.Group(FVector(0, 0, 13), R0, Cup);
		F.Anim(Orb, EAnim::Bob, 2.f, 0.6f, Phase);
		const int32 Core = F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.2f), Mul(C, 1.7f), R0, Orb, EMat::Glow, false);
		F.AnimPart(Core, EAnim::Pulse, 0.1f, 1.1f, Phase);
		F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.32f), Alpha(C, 0.3f), R0, Orb, EMat::Ghost, false);
		const int32 Spin = F.Group(FVector::ZeroVector, R0, Orb);
		F.Anim(Spin, EAnim::Spin, 70.f, 1.f, Phase * 50.f);
		for (int32 k = 0; k < 3; ++k)
		{
			const float Ang = FMath::DegreesToRadians(k * 120.f);
			F.Part(EShape::Sphere, FVector(FMath::Cos(Ang) * 19.f, FMath::Sin(Ang) * 19.f, (k - 1) * 4.f), FVector(0.035f), Mul(C, 2.f), R0, Spin, EMat::Glow, false);
		}
	}

	void GlowbudBody(FArt& F, const FLinearColor& C, bool bTwin)
	{
		Soil(F, bTwin ? 1.1f : 1.f);
		LeafRing(F, -1, 2.f, 6, 0.36f, 10.f, 20.f);
		if (!bTwin)
		{
			const int32 Sway = Stalk(F, FVector::ZeroVector, 46.f, 0.08f, StemG, 0.f);
			GlowbudHead(F, Sway, FVector(0, 0, 48), C, 0.f);
		}
		else
		{
			for (int32 s = -1; s <= 1; s += 2)
			{
				const float Hh = 44.f + (s > 0 ? 8.f : 0.f);
				const int32 Sway = Stalk(F, FVector(0, s * 4.f, 0), Hh, 0.075f, StemG, s * 1.3f, s * 16.f);
				GlowbudHead(F, Sway, FVector(0, 0, Hh + 2.f), C, s * 1.3f);
			}
		}
	}

	// ------------------------------------------------------------------ walls

	// a living boulder; returns the body pivot (looks along +X)
	int32 Boulder(FArt& F, const FLinearColor& C, float W, float H, int32 Seed, bool bMoss = true, float Brow = 18.f)
	{
		const int32 Breath = F.Group(FVector::ZeroVector);
		F.Anim(Breath, EAnim::Pulse, 0.022f, 0.45f, Seed * 0.7f);
		const int32 Body = F.Group(FVector::ZeroVector, FRotator(0, 18, 0), Breath);
		F.Part(EShape::Rock, FVector(0, 0, H * 0.5f), FVector(0.72f, 0.78f * W, 1.05f * H / 90.f), C, R0, Body);
		F.Part(EShape::RockB, FVector(10, 22 * W, 14), FVector(0.38f), Mul(C, 0.82f), FRotator(0, 40, 0), Body);
		F.Part(EShape::RockC, FVector(-12, -20 * W, 18), FVector(0.4f), Mul(C, 1.12f), FRotator(0, 110, 0), Body);
		F.Part(EShape::RockB, FVector(-6, -10, H * 0.88f), FVector(0.32f, 0.36f, 0.28f), Mul(C, 1.18f), FRotator(0, 70, 0), Body);
		// cracks
		FRandomStream S(Seed);
		for (int32 k = 0; k < 5; ++k)
		{
			const float Y = S.FRandRange(-26.f, 26.f) * W, Z = S.FRandRange(H * 0.25f, H * 0.8f);
			F.Part(EShape::Cube, FVector(33.f, Y, Z), FVector(0.02f, 0.02f, S.FRandRange(0.1f, 0.22f)), Mul(C, 0.35f), FRotator(0, 0, S.FRandRange(-35.f, 35.f)), Body, EMat::Matte, false);
		}
		Speckles(F, Body, FVector(0, 0, H * 0.5f), FVector(36, 39 * W, 42 * H / 90.f), 8, 0.05f, Mul(C, 1.35f), Seed + 3, -0.2f, 0.f);
		if (bMoss)
		{
			F.Part(EShape::Bush, FVector(-4, 4, H * 0.92f), FVector(0.42f, 0.48f * W, 0.26f), Moss, R0, Body);
			F.Part(EShape::BushB, FVector(14, -24 * W, H * 0.35f), FVector(0.2f), Mul(Moss, 0.8f), FRotator(0, 0, -40), Body, EMat::Matte, false);
			F.Part(EShape::GrassC, FVector(-8, 10, H * 0.98f), FVector(0.18f), LeafG, R0, Body, EMat::Matte, false);
		}
		Eyes(F, Body, FVector(31.f, 0, H * 0.62f), 11.f, 0.12f, 1.f, Brow);
		F.Part(EShape::Capsule, FVector(34.f, 0, H * 0.4f), FVector(0.04f, 0.04f, 0.13f), Mul(C, 0.3f), FRotator(0, 0, 90), Body, EMat::Matte, false);
		// pebbles at the foot
		for (int32 k = 0; k < 4; ++k)
			F.Part(EShape::RockC, FVector(S.FRandRange(-34.f, 38.f), S.FRandRange(-38.f, 38.f) * W, 2.f), FVector(S.FRandRange(0.06f, 0.11f)), Mul(C, 0.9f), FRotator(0, k * 80.f, 0), -1, EMat::Matte, false);
		return Body;
	}

	// a point on the boulder's surface
	FVector OnBoulder(float H, float W, float AzDeg, float ElDeg)
	{
		const float Az = FMath::DegreesToRadians(AzDeg), El = FMath::DegreesToRadians(ElDeg);
		return FVector(FMath::Cos(Az) * FMath::Cos(El) * 34.f, FMath::Sin(Az) * FMath::Cos(El) * 37.f * W, H * 0.5f + FMath::Sin(El) * 40.f * H / 90.f);
	}

	// ------------------------------------------------------------------ slings

	// round sling body with a throwing arm; returns the bowl pivot (put the ammo there)
	int32 Sling(FArt& F, const FLinearColor& C, const FLinearColor& Bowl)
	{
		Soil(F, 1.05f);
		LeafRing(F, -1, 3.f, 6, 0.36f, 8.f, 10.f);
		const int32 Bob = F.Group(FVector::ZeroVector);
		F.Anim(Bob, EAnim::Bob, 1.5f, 0.55f);
		const int32 Body = F.Group(FVector::ZeroVector, FRotator(0, 22, 0), Bob);
		F.Part(EShape::Sphere, FVector(0, 0, 27), FVector(0.62f, 0.58f, 0.46f), C, R0, Body, EMat::Gloss);
		F.Part(EShape::Sphere, FVector(10, 0, 20), FVector(0.4f, 0.44f, 0.28f), Mix(C, White, 0.3f), R0, Body, EMat::Gloss, false);
		F.Part(EShape::Torus, FVector(0, 0, 14), FVector(0.72f, 0.68f, 0.5f), Mul(C, 0.7f), R0, Body);
		Speckles(F, Body, FVector(0, 0, 27), FVector(31, 29, 23), 7, 0.04f, Mul(C, 0.72f), 31, 0.f);
		Eyes(F, Body, FVector(23.f, 0, 33.f), 9.f, 0.1f, 1.f);
		F.Part(EShape::Capsule, FVector(29.f, 0, 23.f), FVector(0.035f, 0.035f, 0.1f), Ink, FRotator(0, 0, 90), Body, EMat::Matte, false);
		// throwing arm: pivot on top, swings back and forth
		const int32 Arm = F.Group(FVector(-6, 0, 47), R0, Body);
		F.Anim(Arm, EAnim::Pitch, 10.f, 0.45f);
		F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.1f), Mul(StemG, 0.8f), R0, Arm, EMat::Gloss);
		F.Part(EShape::Capsule, FVector(-13, 0, 7.5f), FVector(0.1f, 0.1f, 0.3f), StemG, FRotator(60, 0, 0), Arm);
		F.Part(EShape::Leaf, FVector(-14, 0, 9), FVector(0.18f, 0.1f, 0.1f), LeafG, FRotator(30, 90, 0), Arm, EMat::Matte, false);
		const int32 Cup = F.Group(FVector(-28, 0, 18), R0, Arm);
		F.Part(EShape::Dome, FVector::ZeroVector, FVector(0.24f, 0.24f, 0.2f), Bowl, FRotator(0, 0, 180), Cup, EMat::Gloss);
		F.Part(EShape::Torus, FVector(0, 0, 0.5f), FVector(0.3f, 0.3f, 0.3f), Mul(Bowl, 0.7f), R0, Cup, EMat::Gloss, false);
		return Cup;
	}

	// ------------------------------------------------------------------ mushrooms

	// stem with a spotted cap and a nozzle; returns the cap pivot
	int32 Mushroom(FArt& F, const FLinearColor& Cap, const FLinearColor& StemC, bool bNozzle)
	{
		Soil(F, 0.9f);
		F.Part(EShape::GrassA, FVector(18, -16, 0), FVector(0.2f), LeafG, R0, -1, EMat::Matte, false);
		const int32 Root = F.Group(FVector::ZeroVector, FRotator(0, 22, 0));
		F.Part(EShape::Capsule, FVector(0, 0, 20), FVector(0.34f, 0.34f, 0.38f), StemC, R0, Root, EMat::Gloss);
		F.Part(EShape::Torus, FVector(0, 0, 27), FVector(0.3f, 0.3f, 0.35f), Mul(StemC, 0.85f), R0, Root, EMat::Matte, false);
		Eyes(F, Root, FVector(8.5f, 0, 23.f), 5.f, 0.07f, 1.f);
		if (bNozzle)
		{
			F.Part(EShape::Tube, FVector(13, 0, 14), FVector(0.09f, 0.09f, 0.14f), Mul(StemC, 0.9f), FRotator(-90, 0, 0), Root, EMat::Gloss);
			const int32 Puff = F.Group(FVector(24, 0, 15), R0, Root);
			F.Anim(Puff, EAnim::Pulse, 0.3f, 0.9f);
			F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.09f), Alpha(Mix(Cap, White, 0.5f), 0.35f), R0, Puff, EMat::Ghost, false);
		}
		const int32 CapG = F.Group(FVector(0, 0, 35), R0, Root);
		F.Anim(CapG, EAnim::Pulse, 0.04f, 0.7f);
		F.Part(EShape::Dome, FVector::ZeroVector, FVector(0.58f, 0.58f, 0.5f), Cap, R0, CapG, EMat::Gloss);
		F.Part(EShape::Cylinder, FVector(0, 0, 0.5f), FVector(0.54f, 0.54f, 0.02f), Mul(StemC, 0.6f), R0, CapG, EMat::Matte, false);
		F.Part(EShape::Torus, FVector(0, 0, 1.f), FVector(0.72f, 0.72f, 0.3f), Mul(Cap, 0.75f), R0, CapG, EMat::Gloss, false);
		Speckles(F, CapG, FVector::ZeroVector, FVector(29, 29, 25), 9, 0.055f, Mix(StemC, White, 0.4f), 51, 0.25f);
		return CapG;
	}
}

// =====================================================================================
// defenders
// =====================================================================================

APrismPiece* APrismDirector::BuildUnitPiece(EUnit Type, const FVector& At)
{
	using namespace PrismArtLocal;
	APrismPiece* P = NewPiece(At);
	if (!P) return nullptr;
	FArt F(P, Assets);
	// the selected skin's colours (spec E3), else the def's; FUnitDef itself is never touched
	FLinearColor C, Ac;
	SkinColors(Type, C, Ac);

	switch (Type)
	{
	case EUnit::Glowbud: GlowbudBody(F, C, false); break;
	case EUnit::TwinGlowbud: GlowbudBody(F, C, true); break;
	case EUnit::Sunwell: GlowbudBody(F, C, true); break;
	case EUnit::Glowcairn:
	case EUnit::Sunhaven:
	{
		GlowbudBody(F, C, true);
		// a protective ring of basalt standing stones -- the "haven" -- drawn in the Accent
		// colour, so Sunhaven reads apart from its bare twin Sunwell at a glance.
		for (int32 k = 0; k < 6; ++k)
		{
			const float Ang = FMath::DegreesToRadians(k * 60.f + 30.f);
			const float Hh = (k % 2 == 0) ? 22.f : 14.f;
			const FVector Foot(FMath::Cos(Ang) * 31.f, FMath::Sin(Ang) * 31.f, 0.f);
			F.Part(EShape::Rock, Foot + FVector(0, 0, Hh * 0.5f), FVector(0.1f, 0.1f, Hh / 90.f), Mul(Ac, 0.95f), FRotator(0, k * 60.f + 20.f, 0), -1);
			F.Part(EShape::Sphere, Foot + FVector(0, 0, Hh + 1.f), FVector(0.035f), Mul(C, 1.6f), R0, -1, EMat::Glow, false);
		}
		break;
	}

	case EUnit::Spitter: { FHeadLook L; Shooter(F, C, L); break; }
	case EUnit::Twinstorm:
	case EUnit::TwinSpitter: { FHeadLook L; L.Barrels = 2; L.Size = 1.05f; Shooter(F, C, L); break; }
	case EUnit::Forkstorm:
	case EUnit::ForkSpitter: { FHeadLook L; L.bBackBarrel = true; L.Brow = 12.f; Shooter(F, C, L); break; }
	case EUnit::Prismnova:
	case EUnit::Prismstorm:
	case EUnit::GatlingPrism:
	{
		FHeadLook L; L.Barrels = 4; L.Size = 1.1f; L.bCrest = false; L.Brow = 15.f;
		const int32 H = Shooter(F, C, L);
		// armoured helmet with a glowing visor stripe
		F.Part(EShape::Dome, FVector(-2, 0, 6), FVector(0.5f, 0.48f, 0.42f), Mul(C, 0.45f), FRotator(-8, 0, 0), H, EMat::Gloss);
		F.Part(EShape::Torus, FVector(-2, 0, 7), FVector(0.62f, 0.6f, 0.3f), Mul(C, 0.3f), FRotator(-8, 0, 0), H, EMat::Gloss, false);
		F.Part(EShape::Cube, FVector(-4, 0, 26), FVector(0.3f, 0.04f, 0.04f), Mul(C, 2.f), R0, H, EMat::Glow, false);
		F.Part(EShape::Cylinder, FVector(-8, 0, 30), FVector(0.03f, 0.03f, 0.14f), Mul(C, 0.4f), R0, H, EMat::Gloss, false);
		F.Part(EShape::Sphere, FVector(-8, 0, 38), FVector(0.05f), Mul(C, 2.f), R0, H, EMat::Glow, false);
		break;
	}
	case EUnit::Lumenarch:
	case EUnit::Solspire:
	case EUnit::Sunflare:
	case EUnit::Sunlance:
	{
		FHeadLook L; L.Size = 1.05f;
		const int32 H = Shooter(F, C, L);
		// sun halo behind the head
		const int32 Halo = F.Group(FVector(-14, 0, 4), FRotator(90, 0, 0), H);
		const int32 Spin = F.Group(FVector::ZeroVector, R0, Halo);
		F.Anim(Spin, EAnim::Spin, 40.f, 1.f);
		F.Part(EShape::Bloom8, FVector::ZeroVector, FVector(0.75f), Mul(C, 1.4f), R0, Spin, EMat::Glow, false);
		F.Part(EShape::Ring, FVector::ZeroVector, FVector(0.62f, 0.62f, 1.f), Mul(Ac, 1.6f), R0, Halo, EMat::Glow, false);
		// lance tip
		F.Part(EShape::Cone, FVector(45, 0, -1), FVector(0.07f, 0.07f, 0.14f), Mul(Ac, 1.5f), FRotator(-90, 0, 0), H, EMat::Glow, false);
		break;
	}
	case EUnit::Rimestorm:
	case EUnit::Permafrost:
	case EUnit::Hoarfang:
	{
		FHeadLook L; L.Brow = 10.f; L.bCrest = false;
		const int32 H = Shooter(F, C, L);
		for (int32 k = 0; k < 5; ++k)
		{
			const FVector Dir(-0.4f + 0.12f * k, (k - 2) * 0.35f, 1.f);
			F.Part(EShape::Gem, FVector(-6.f + k * 2.f, (k - 2) * 7.f, 15.f), FVector(0.11f, 0.11f, 0.24f - FMath::Abs(k - 2) * 0.04f), Alpha(FLinearColor(0.7f, 0.92f, 1.f), 0.75f), PointZ(Dir), H, EMat::Ghost, false);
		}
		F.Part(EShape::Sphere, FVector(-4, 0, 14), FVector(0.1f), FLinearColor(0.7f, 1.2f, 1.8f), R0, H, EMat::Glow, false);
		for (int32 s = -1; s <= 1; s += 2)
			F.Part(EShape::Cone, FVector(30, s * 6.f, -8), FVector(0.03f, 0.03f, 0.08f), White, FRotator(180, 0, 0), H, EMat::Gloss, false);
		break;
	}
	case EUnit::Voltbarrier:
	case EUnit::Stormlattice:
	case EUnit::Voltstorm:
	case EUnit::VoltSpitter:
	{
		FHeadLook L; L.Brow = 14.f; L.bCrest = false;
		const int32 H = Shooter(F, C, L);
		F.Part(EShape::Cylinder, FVector(-4, 0, 22), FVector(0.03f, 0.03f, 0.14f), FLinearColor(0.3f, 0.3f, 0.35f), R0, H, EMat::Gloss, false);
		const int32 Orb = F.Group(FVector(-4, 0, 34), R0, H);
		F.Anim(Orb, EAnim::Bob, 1.5f, 1.4f);
		const int32 Core = F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.12f), Mul(C, 2.2f), R0, Orb, EMat::Glow, false);
		F.AnimPart(Core, EAnim::Pulse, 0.25f, 3.f);
		F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.2f), Alpha(C, 0.3f), R0, Orb, EMat::Ghost, false);
		const int32 Tilt = F.Group(FVector::ZeroVector, FRotator(25, 0, 0), Orb);
		const int32 Spin = F.Group(FVector::ZeroVector, R0, Tilt);
		F.Anim(Spin, EAnim::Spin, 220.f, 1.f);
		F.Part(EShape::Ring, FVector::ZeroVector, FVector(0.3f, 0.3f, 0.6f), Mul(C, 1.8f), R0, Spin, EMat::Glow, false);
		F.Part(EShape::Sphere, FVector(14, 0, 0), FVector(0.03f), FLinearColor(2.f, 2.f, 2.f), R0, Spin, EMat::Glow, false);
		break;
	}
	case EUnit::Maweater:
	case EUnit::Fangspitter:
	{
		FHeadLook L; L.Brow = 22.f; L.bCrest = false;
		const int32 H = Shooter(F, C, L);
		for (int32 k = 0; k < 6; ++k)
		{
			const float Ang = FMath::DegreesToRadians(k * 60.f + 30.f);
			const FVector Tip(37.f, FMath::Cos(Ang) * 9.f, FMath::Sin(Ang) * 9.f - 1.f);
			F.Part(EShape::Cone, Tip, FVector(0.025f, 0.025f, 0.07f), Bone, PointZ(FVector(0.6f, FMath::Cos(Ang), FMath::Sin(Ang))), H, EMat::Gloss, false);
		}
		Speckles(F, H, FVector::ZeroVector, FVector(22, 21, 21), 8, 0.05f, FLinearColor(0.95f, 0.7f, 0.95f), 61, 0.2f, -0.5f);
		F.Part(EShape::Leaf, FVector(-8, 0, 16), FVector(0.25f, 0.12f, 0.12f), Mul(C, 0.6f), FRotator(60, 180, 0), H);
		break;
	}
	case EUnit::Pyrelance:
	case EUnit::Emberspitter:
	{
		FHeadLook L; L.Brow = 16.f; L.bCrest = false;
		const int32 H = Shooter(F, C, L);
		const int32 Fl = F.Group(FVector(-6, 0, 16), R0, H);
		F.Anim(Fl, EAnim::Pulse, 0.12f, 2.2f);
		for (int32 k = 0; k < 3; ++k)
			F.Part(EShape::Drop, FVector(-k * 5.f, (k - 1) * 6.f, 5.f - FMath::Abs(k - 1) * 4.f), FVector(0.12f, 0.12f, 0.26f - FMath::Abs(k - 1) * 0.06f),
				k == 1 ? FLinearColor(2.4f, 1.3f, 0.2f) : FLinearColor(2.2f, 0.6f, 0.08f), FRotator(-15.f + k * 15.f, 0, 0), Fl, EMat::Glow, false);
		F.Part(EShape::Sphere, FVector(34, 0, -1), FVector(0.07f), FLinearColor(2.4f, 1.f, 0.2f), R0, H, EMat::Glow, false);
		break;
	}
	case EUnit::Mistral:
	case EUnit::Mistspitter:
	{
		FHeadLook L; L.bCrest = false;
		const int32 H = Shooter(F, C, L);
		F.Part(EShape::Dome, FVector(-3, 0, 12), FVector(0.5f, 0.5f, 0.36f), Mix(C, FLinearColor(0.5f, 0.3f, 0.75f), 0.5f), FRotator(-10, 0, 0), H, EMat::Gloss);
		Speckles(F, H, FVector(-3, 0, 12), FVector(25, 25, 18), 7, 0.045f, FLinearColor(0.85f, 0.8f, 0.7f), 71, 0.35f);
		const int32 Puff = F.Group(FVector(44, 0, -1), R0, H);
		F.Anim(Puff, EAnim::Pulse, 0.35f, 1.f);
		F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.1f), Alpha(FLinearColor(0.7f, 0.75f, 1.f), 0.35f), R0, Puff, EMat::Ghost, false);
		break;
	}

	case EUnit::Ironclad:
	case EUnit::Aegisfold:
	case EUnit::Bulwark:
	case EUnit::Bastion:
	case EUnit::Citadel:
	case EUnit::AegisKeep:
	{
		const bool bBig = Type == EUnit::Citadel || Type == EUnit::AegisKeep;
		const int32 Body = Boulder(F, C, bBig ? 1.25f : 1.05f, bBig ? 82.f : 74.f, bBig ? 91 : 81, true, 14.f);
		// stone battlement ring on top
		const float Top = bBig ? 80.f : 72.f;
		for (int32 k = 0; k < 6; ++k)
		{
			const float Ang = FMath::DegreesToRadians(k * 60.f);
			F.Part(EShape::Tile, FVector(FMath::Cos(Ang) * 24.f, FMath::Sin(Ang) * 26.f, Top), FVector(0.14f, 0.12f, 0.16f), Mul(C, 1.25f), FRotator(0, k * 60.f, 0), Body);
		}
		FHeadLook L; L.Size = 0.85f; L.bCrest = false; L.Brow = 10.f;
		const FLinearColor Hc(0.08f, 0.78f, 0.95f);
		if (bBig)
		{
			ShooterHead(F, Body, FVector(-2, -16, Top + 16), Hc, L, 0.f);
			ShooterHead(F, Body, FVector(-2, 16, Top + 16), Hc, L, 1.5f);
		}
		else ShooterHead(F, Body, FVector(-2, 0, Top + 16), Hc, L);
		break;
	}

	case EUnit::Basalt: Boulder(F, C, 1.f, 88.f, 11); break;
	case EUnit::Thornkeep:
	case EUnit::Thornwall:
	{
		const int32 Body = Boulder(F, C, 1.f, 86.f, 21, false, 22.f);
		const float Az[] = { 30.f, 70.f, 120.f, -40.f, -80.f, 170.f, -150.f, 10.f, 95.f };
		const float El[] = { 50.f, 15.f, 40.f, 35.f, 5.f, 30.f, 55.f, -15.f, -20.f };
		for (int32 k = 0; k < 9; ++k)
		{
			const FVector P0 = OnBoulder(86.f, 1.f, Az[k], El[k]);
			F.Part(EShape::Horn, P0, FVector(0.11f), k % 2 ? Mul(Ac, 1.4f) : Mul(Ac, 0.9f), PointZ(P0 - FVector(0, 0, 43)), Body, EMat::Glow, false);
		}
		F.Part(EShape::Bush, FVector(-4, 2, 80), FVector(0.36f, 0.4f, 0.2f), FLinearColor(0.25f, 0.12f, 0.3f), R0, Body);
		break;
	}
	case EUnit::Beaconrock:
	case EUnit::Glacierkeep:
	case EUnit::GlacierWall:
	{
		const int32 Body = Boulder(F, Mul(C, 0.6f), 1.05f, 84.f, 31, false, 10.f);
		const int32 IceCore = F.Part(EShape::Sphere, FVector(-6, 0, 46), FVector(0.4f), FLinearColor(0.4f, 0.8f, 1.4f), R0, Body, EMat::Glow, false);
		F.AnimPart(IceCore, EAnim::Pulse, 0.08f, 0.5f);
		const float Az[] = { 0.f, 60.f, -60.f, 130.f, -130.f, 180.f, 30.f };
		const float El[] = { 70.f, 30.f, 25.f, 35.f, 40.f, 20.f, -5.f };
		for (int32 k = 0; k < 7; ++k)
		{
			const FVector P0 = OnBoulder(84.f, 1.05f, Az[k], El[k]);
			F.Part(EShape::Gem, P0, FVector(0.16f, 0.16f, 0.34f - (k % 3) * 0.06f), Alpha(Mix(C, White, 0.4f), 0.7f), PointZ(P0 - FVector(0, 0, 30)), Body, EMat::Ghost, false);
		}
		F.Part(EShape::Dome, FVector(-4, 0, 78), FVector(0.42f, 0.44f, 0.16f), FLinearColor(0.92f, 0.96f, 1.f), R0, Body, EMat::Gloss);
		break;
	}
	case EUnit::Infernowall:
	case EUnit::Magmawall:
	{
		const int32 Body = Boulder(F, C, 1.05f, 86.f, 41, false, 20.f);
		FRandomStream S(41);
		for (int32 k = 0; k < 7; ++k)
		{
			const FVector P0 = OnBoulder(86.f, 1.05f, S.FRandRange(-90.f, 90.f), S.FRandRange(-25.f, 55.f));
			F.Part(EShape::Cube, P0, FVector(0.03f, 0.03f, S.FRandRange(0.14f, 0.26f)), Mul(Ac, 2.2f), FRotator(S.FRandRange(-30.f, 30.f), S.FRandRange(0.f, 180.f), S.FRandRange(-40.f, 40.f)), Body, EMat::Glow, false);
		}
		for (int32 k = 0; k < 3; ++k)
		{
			const int32 Drip = F.Group(FVector(30.f, (k - 1) * 18.f, 22.f), R0, Body);
			F.Anim(Drip, EAnim::Bob, 3.f, 0.6f + k * 0.2f, k * 2.f);
			F.Part(EShape::Drop, FVector::ZeroVector, FVector(0.06f, 0.06f, 0.1f), Mul(Ac, 2.3f), FRotator(180, 0, 0), Drip, EMat::Glow, false);
		}
		F.Part(EShape::Cylinder, FVector(20, 0, 1), FVector(0.4f, 0.55f, 0.02f), Mul(Ac, 1.6f), R0, Body, EMat::Glow, false);
		F.Part(EShape::Dome, FVector(-4, 0, 80), FVector(0.3f, 0.34f, 0.14f), Mul(Ac, 1.8f), R0, Body, EMat::Glow, false);
		break;
	}
	case EUnit::MawKeep:
	case EUnit::Gulpstone:
	{
		const int32 Body = Boulder(F, C, 1.05f, 84.f, 51, true, 24.f);
		// a big stone mouth
		F.Part(EShape::Sphere, FVector(26, 0, 30), FVector(0.24f, 0.4f, 0.18f), FLinearColor(0.25f, 0.03f, 0.05f), R0, Body, EMat::Gloss, false);
		const int32 Jaw = F.Group(FVector(22, 0, 26), R0, Body);
		F.Anim(Jaw, EAnim::Pitch, 9.f, 0.8f);
		F.Part(EShape::RockB, FVector(6, 0, -6), FVector(0.26f, 0.44f, 0.16f), Mul(C, 0.9f), R0, Jaw);
		for (int32 k = 0; k < 5; ++k)
		{
			F.Part(EShape::Cone, FVector(14, (k - 2) * 6.f, 36.f), FVector(0.03f, 0.03f, 0.07f), Bone, FRotator(180, 0, 0), Body, EMat::Gloss, false);
			if (k % 2 == 0) F.Part(EShape::Cone, FVector(10, (k - 2) * 6.f, 0.f), FVector(0.028f, 0.028f, 0.06f), Bone, R0, Jaw, EMat::Gloss, false);
		}
		break;
	}
	case EUnit::Quakespire:
	case EUnit::SlamKeep:
	case EUnit::Slamwall:
	{
		const int32 Body = Boulder(F, C, 1.f, 84.f, 61, true, 26.f);
		for (int32 s = -1; s <= 1; s += 2)
		{
			const int32 Arm = F.Group(FVector(0, s * 40.f, 52), FRotator(0, 0, s * 10.f), Body);
			F.Anim(Arm, EAnim::Pitch, 22.f, 0.5f, s > 0 ? 0.f : UE_PI);
			F.Part(EShape::Capsule, FVector(8, 0, -12), FVector(0.22f, 0.22f, 0.3f), Mul(C, 1.1f), FRotator(-30, 0, 0), Arm);
			F.Part(EShape::RockC, FVector(18, 0, -28), FVector(0.3f, 0.3f, 0.32f), Mul(C, 0.9f), FRotator(0, 30, 0), Arm);
			for (int32 k = 0; k < 3; ++k)
				F.Part(EShape::RockB, FVector(28, (k - 1) * 6.f, -26), FVector(0.08f), Mul(C, 1.2f), R0, Arm, EMat::Matte, false);
		}
		break;
	}

	case EUnit::Spark:
	{
		Soil(F, 0.8f);
		F.Part(EShape::RockC, FVector(-14, 12, 3), FVector(0.14f), FLinearColor(0.32f, 0.3f, 0.28f), R0, -1, EMat::Matte, false);
		F.Part(EShape::RockB, FVector(12, -14, 3), FVector(0.12f), FLinearColor(0.38f, 0.35f, 0.3f), R0, -1, EMat::Matte, false);
		const int32 Crystal = F.Part(EShape::Gem, FVector(0, 0, 4), FVector(0.24f, 0.24f, 0.32f), Mul(C, 1.3f), FRotator(0, 30, 0), -1, EMat::Glow, false);
		F.AnimPart(Crystal, EAnim::Pulse, 0.05f, 1.5f);
		F.Part(EShape::Sphere, FVector(0, 0, 8), FVector(0.36f), Alpha(C, 0.22f), R0, -1, EMat::Ghost, false);
		const int32 Spin = F.Group(FVector(0, 0, 4));
		F.Anim(Spin, EAnim::Spin, 90.f, 1.f);
		F.Part(EShape::Ring, FVector::ZeroVector, FVector(0.52f, 0.52f, 0.8f), Mul(C, 1.6f), R0, Spin, EMat::Glow, false);
		for (int32 k = 0; k < 4; ++k)
		{
			const float Ang = FMath::DegreesToRadians(k * 90.f);
			F.Part(EShape::Gem, FVector(FMath::Cos(Ang) * 24.f, FMath::Sin(Ang) * 24.f, 2), FVector(0.05f, 0.05f, 0.08f), Mul(C, 2.f), R0, Spin, EMat::Glow, false);
		}
		F.Part(EShape::Cylinder, FVector(-6, 0, 24), FVector(0.015f, 0.015f, 0.26f), FLinearColor(0.25f, 0.25f, 0.28f), FRotator(-10, 0, 0), -1, EMat::Gloss, false);
		const int32 Tip = F.Part(EShape::Sphere, FVector(-8.5f, 0, 37), FVector(0.06f), FLinearColor(2.5f, 0.6f, 0.4f), R0, -1, EMat::Glow, false);
		F.AnimPart(Tip, EAnim::Pulse, 0.45f, 1.6f);
		break;
	}
	case EUnit::Fusebloom:
	case EUnit::Glaciermine:
	case EUnit::CryoTrap:
	{
		F.Part(EShape::Dome, FVector(0, 0, -2), FVector(0.66f, 0.62f, 0.12f), FLinearColor(0.85f, 0.92f, 1.f), R0, -1, EMat::Gloss, false);
		const int32 Core = F.Part(EShape::Sphere, FVector(0, 0, 10), FVector(0.16f), FLinearColor(0.4f, 0.9f, 2.f), R0, -1, EMat::Glow, false);
		F.AnimPart(Core, EAnim::Pulse, 0.15f, 0.8f);
		for (int32 k = 0; k < 5; ++k)
		{
			const float Ang = FMath::DegreesToRadians(k * 72.f);
			const FVector Dir(FMath::Cos(Ang) * 0.45f, FMath::Sin(Ang) * 0.45f, 1.f);
			F.Part(EShape::Gem, FVector(FMath::Cos(Ang) * 10.f, FMath::Sin(Ang) * 10.f, 10.f), FVector(0.12f, 0.12f, 0.24f + (k % 2) * 0.08f), Alpha(Mix(C, White, 0.35f), 0.72f), PointZ(Dir), -1, EMat::Ghost, false);
		}
		F.Part(EShape::Gem, FVector(0, 0, 18), FVector(0.14f, 0.14f, 0.36f), Alpha(Mix(C, White, 0.5f), 0.75f), R0, -1, EMat::Ghost, false);
		break;
	}
	case EUnit::Slamstone:
	{
		Soil(F, 0.9f);
		const int32 Bob = F.Group(FVector::ZeroVector);
		F.Anim(Bob, EAnim::Bob, 2.5f, 0.6f);
		const int32 Body = F.Group(FVector::ZeroVector, FRotator(0, 22, 0), Bob);
		F.Part(EShape::RockC, FVector(0, 0, 24), FVector(0.58f, 0.62f, 0.56f), C, R0, Body);
		F.Part(EShape::Bush, FVector(-4, 0, 44), FVector(0.32f, 0.36f, 0.2f), Moss, R0, Body);
		F.Part(EShape::GrassC, FVector(-2, 6, 48), FVector(0.14f), LeafG, R0, Body, EMat::Matte, false);
		Eyes(F, Body, FVector(24.f, 0, 30.f), 9.f, 0.1f, 1.f, 22.f);
		F.Part(EShape::Capsule, FVector(28, 0, 18), FVector(0.04f, 0.04f, 0.1f), Mul(C, 0.3f), FRotator(0, 0, 90), Body, EMat::Matte, false);
		for (int32 s = -1; s <= 1; s += 2)
			F.Part(EShape::RockB, FVector(16, s * 20.f, 6), FVector(0.14f, 0.12f, 0.1f), Mul(C, 0.85f), R0, Body);
		Speckles(F, Body, FVector(0, 0, 24), FVector(29, 31, 22), 6, 0.04f, Mul(C, 1.4f), 77, 0.f, 0.f);
		break;
	}
	case EUnit::Tethervine:
	{
		// a coiled vine that whips a net up to snatch a flier down out of the air.
		Soil(F, 0.95f);
		const int32 Body = F.Group(FVector::ZeroVector, FRotator(0, 18, 0));
		F.Part(EShape::RockC, FVector(0, 0, 16), FVector(0.5f, 0.54f, 0.4f), Mul(C, 0.8f), R0, Body, EMat::Matte);
		F.Part(EShape::Bush, FVector(-2, 0, 30), FVector(0.4f, 0.44f, 0.26f), C, R0, Body);
		// tendrils reaching upward - the grab
		const int32 Reach = F.Group(FVector(0, 0, 40), R0, Body);
		F.Anim(Reach, EAnim::Bob, 4.f, 0.5f);
		for (int32 k = 0; k < 5; ++k)
		{
			const float Ang = FMath::DegreesToRadians(k * 72.f);
			const FVector Dir(FMath::Cos(Ang) * 0.5f, FMath::Sin(Ang) * 0.5f, 1.f);
			F.Part(EShape::Horn, FVector(FMath::Cos(Ang) * 10.f, FMath::Sin(Ang) * 10.f, 8.f), FVector(0.1f, 0.1f, 0.28f), Mul(C, 1.1f), PointZ(Dir), Reach, EMat::Matte, false);
		}
		// glowing net suspended between the tendrils - the tell
		const int32 Net = F.Part(EShape::Torus, FVector(0, 0, 54), FVector(0.4f, 0.4f, 0.16f), Mul(Ac, 1.6f), R0, Body, EMat::Glow, false);
		F.AnimPart(Net, EAnim::Pulse, 0.08f, 1.f);
		F.Part(EShape::Ring, FVector(0, 0, 54), FVector(0.26f, 0.26f, 0.5f), Mul(Ac, 1.3f), FRotator(90, 0, 0), Body, EMat::Glow, false);
		Eyes(F, Body, FVector(22, 0, 24), 8.f, 0.1f, 1.f, 20.f);
		break;
	}
	case EUnit::TremorStake:
	{
		// an iron-banded stake that hammers the ground and jolts a burrower up early.
		Soil(F, 0.9f);
		for (int32 s = -1; s <= 1; s += 2)
			F.Part(EShape::RockB, FVector(10, s * 16.f, 3), FVector(0.14f, 0.12f, 0.1f), Mul(C, 0.9f), R0, -1, EMat::Matte, false);
		const int32 Body = F.Group(FVector::ZeroVector, FRotator(0, 15, 0));
		F.Part(EShape::Cylinder, FVector(0, 0, 22), FVector(0.16f, 0.16f, 0.46f), C, R0, Body, EMat::Matte);
		F.Part(EShape::Cone, FVector(0, 0, 54), FVector(0.14f, 0.14f, 0.3f), Mul(C, 1.15f), R0, Body, EMat::Matte, false);
		// iron bands
		for (int32 k = 0; k < 2; ++k)
			F.Part(EShape::Torus, FVector(0, 0, 18.f + k * 20.f), FVector(0.2f, 0.2f, 0.07f), Mul(Ac, 1.2f), R0, Body, EMat::Gloss, false);
		// shockwave rings pulsing out at the base - the "jolt up" tell
		const int32 Quake = F.Group(FVector(0, 0, 2));
		F.Anim(Quake, EAnim::Pulse, 0.1f, 1.2f);
		for (int32 k = 0; k < 2; ++k)
			F.Part(EShape::Ring, FVector(0, 0, k * 1.f), FVector(0.5f + k * 0.2f, 0.5f + k * 0.2f, 0.5f), Alpha(Mul(Ac, 1.6f), 0.6f - k * 0.2f), R0, Quake, EMat::Glow, false);
		Eyes(F, Body, FVector(16, 0, 34), 7.f, 0.09f, 1.f, 18.f);
		break;
	}
	case EUnit::Mendmoss:
	{
		// a soft cushion of moss with pale sprigs; a slow green halo breathes out over its neighbours.
		Soil(F, 0.85f);
		const int32 Body = F.Group(FVector::ZeroVector, FRotator(0, 10, 0));
		F.Part(EShape::Dome, FVector(0, 0, 4), FVector(0.5f, 0.5f, 0.3f), C, R0, Body, EMat::Matte);
		F.Part(EShape::Bush, FVector(-3, 0, 16), FVector(0.36f, 0.38f, 0.2f), Mul(C, 1.15f), R0, Body);
		const int32 Sprigs = F.Group(FVector(0, 0, 22), R0, Body);
		F.Anim(Sprigs, EAnim::Bob, 2.f, 0.5f);
		for (int32 k = 0; k < 4; ++k)
		{
			const float Ang = FMath::DegreesToRadians(45.f + k * 90.f);
			const FVector Dir(FMath::Cos(Ang) * 0.4f, FMath::Sin(Ang) * 0.4f, 1.f);
			F.Part(EShape::Capsule, FVector(FMath::Cos(Ang) * 9.f, FMath::Sin(Ang) * 9.f, 4.f), FVector(0.03f, 0.03f, 0.12f), Mul(C, 0.8f), PointZ(Dir), Sprigs, EMat::Matte, false);
			const int32 Bud = F.Part(EShape::Sphere, FVector(FMath::Cos(Ang) * 13.f, FMath::Sin(Ang) * 13.f, 14.f), FVector(0.06f), Mul(Ac, 1.5f), R0, Sprigs, EMat::Glow, false);
			F.AnimPart(Bud, EAnim::Pulse, 0.12f, 0.9f + 0.1f * k);
		}
		// the mending halo - the tell
		const int32 Mend = F.Group(FVector(0, 0, 2));
		F.Anim(Mend, EAnim::Pulse, 0.12f, 0.6f);
		F.Part(EShape::Ring, FVector::ZeroVector, FVector(0.62f, 0.62f, 0.5f), Alpha(Mul(Ac, 1.4f), 0.5f), R0, Mend, EMat::Glow, false);
		Eyes(F, Body, FVector(20, 0, 14), 7.f, 0.09f, 1.f, 18.f);
		break;
	}
	case EUnit::Chordstone:
	{
		// a tall tuning stone with brass bands; its humming rings tell the neighbours to keep a quicker beat.
		Soil(F, 0.95f);
		const int32 Body = F.Group(FVector::ZeroVector, FRotator(0, 12, 0));
		F.Part(EShape::RockB, FVector(0, 0, 10), FVector(0.48f, 0.48f, 0.26f), Mul(C, 0.75f), R0, Body, EMat::Matte);
		F.Part(EShape::Gem, FVector(0, 0, 36), FVector(0.24f, 0.24f, 0.5f), C, R0, Body, EMat::Gloss);
		for (int32 k = 0; k < 2; ++k)
			F.Part(EShape::Torus, FVector(0, 0, 28.f + k * 14.f), FVector(0.2f - k * 0.03f, 0.2f - k * 0.03f, 0.06f), Mul(Ac, 1.2f), R0, Body, EMat::Gloss, false);
		const int32 Hum = F.Group(FVector(0, 0, 40));
		F.Anim(Hum, EAnim::Pulse, 0.18f, 2.2f);
		for (int32 k = 0; k < 2; ++k)
			F.Part(EShape::Ring, FVector(0, 0, k * 10.f - 5.f), FVector(0.4f + k * 0.12f, 0.4f + k * 0.12f, 0.5f), Alpha(Mul(Ac, 1.6f), 0.55f - k * 0.15f), R0, Hum, EMat::Glow, false);
		Eyes(F, Body, FVector(18, 0, 30), 7.f, 0.09f, 1.f, 18.f);
		break;
	}
	case EUnit::Gustbell:
	{
		// a bronze bell hung from a leaning post; each toll sends a gust rolling down the lane.
		Soil(F, 0.9f);
		const int32 Body = F.Group(FVector::ZeroVector, FRotator(0, 15, 0));
		F.Part(EShape::Cylinder, FVector(-8, 0, 24), FVector(0.07f, 0.07f, 0.5f), Mul(C, 0.55f), R0, Body, EMat::Matte, false);
		F.Part(EShape::Cylinder, FVector(2, 0, 48), FVector(0.05f, 0.05f, 0.22f), Mul(C, 0.55f), FRotator(90, 0, 0), Body, EMat::Matte, false);
		const int32 Swing = F.Group(FVector(6, 0, 46), R0, Body);
		F.Anim(Swing, EAnim::Bob, 3.f, 0.7f);
		F.Part(EShape::Cone, FVector(0, 0, -12), FVector(0.24f, 0.24f, 0.26f), Ac, R0, Swing, EMat::Gloss);
		F.Part(EShape::Torus, FVector(0, 0, -16), FVector(0.25f, 0.25f, 0.06f), Mul(Ac, 1.2f), R0, Swing, EMat::Gloss, false);
		const int32 Clapper = F.Part(EShape::Sphere, FVector(0, 0, -20), FVector(0.06f), Mul(C, 1.6f), R0, Swing, EMat::Glow, false);
		F.AnimPart(Clapper, EAnim::Pulse, 0.15f, 1.f);
		// the gust rings rolling out ahead of it - the tell
		const int32 Gust = F.Group(FVector(24, 0, 30));
		F.Anim(Gust, EAnim::Pulse, 0.16f, 0.9f);
		for (int32 k = 0; k < 2; ++k)
			F.Part(EShape::Ring, FVector(k * 8.f, 0, 0), FVector(0.22f + k * 0.08f, 0.22f + k * 0.08f, 0.5f), Alpha(Mul(C, 1.7f), 0.55f - k * 0.2f), FRotator(0, 0, 90), Gust, EMat::Glow, false);
		Eyes(F, Body, FVector(4, 0, 20), 6.f, 0.08f, 1.f, 16.f);
		break;
	}

	case EUnit::Rime:
	{
		Soil(F, 0.85f);
		const int32 Bob = F.Group(FVector(0, 0, 32));
		F.Anim(Bob, EAnim::Bob, 3.f, 0.7f);
		const int32 Spin = F.Group(FVector::ZeroVector, R0, Bob);
		F.Anim(Spin, EAnim::Spin, 45.f, 1.f);
		const int32 Core = F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.2f), Mul(C, 1.8f), R0, Bob, EMat::Glow, false);
		F.AnimPart(Core, EAnim::Pulse, 0.12f, 1.2f);
		F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.42f), Alpha(C, 0.22f), R0, Bob, EMat::Ghost, false);
		for (int32 k = 0; k < 8; ++k)
		{
			const float Ang = FMath::DegreesToRadians(k * 45.f);
			const float E = FMath::DegreesToRadians(k % 2 ? 35.f : -20.f);
			const FVector Dir(FMath::Cos(Ang) * FMath::Cos(E), FMath::Sin(Ang) * FMath::Cos(E), FMath::Sin(E));
			F.Part(EShape::Gem, Dir * 13.f, FVector(0.09f, 0.09f, 0.22f), Alpha(Mix(C, White, 0.3f), 0.8f), PointZ(Dir), Spin, EMat::Ghost, false);
		}
		F.Part(EShape::Gem, FVector(0, 0, 17), FVector(0.1f, 0.1f, 0.26f), Alpha(White, 0.8f), R0, Spin, EMat::Ghost, false);
		Eyes(F, Bob, FVector(9, 0, 2), 4.5f, 0.06f, 1.f);
		break;
	}
	case EUnit::Arcflare:
	case EUnit::Flare:
	{
		Soil(F, 0.9f);
		LeafRing(F, -1, 2.f, 5, 0.3f, 12.f);
		const int32 Pulse = F.Group(FVector::ZeroVector, FRotator(0, 22, 0));
		F.Anim(Pulse, EAnim::Pulse, 0.05f, 1.8f);
		for (int32 k = 0; k < 6; ++k)
			F.Part(EShape::Petal, FVector(0, 0, 8), FVector(0.3f, 0.22f, 0.2f), Mul(Ac, 1.1f), FRotator(20, k * 60.f + 30.f, 0), Pulse, EMat::Gloss);
		F.Part(EShape::Sphere, FVector(0, 0, 30), FVector(0.44f, 0.44f, 0.46f), C, R0, Pulse, EMat::Gloss);
		F.Part(EShape::Torus, FVector(0, 0, 30), FVector(0.58f, 0.58f, 0.4f), Mul(C, 0.6f), R0, Pulse, EMat::Gloss, false);
		F.Part(EShape::Torus, FVector(0, 0, 40), FVector(0.48f, 0.48f, 0.35f), Mul(Ac, 1.2f), R0, Pulse, EMat::Gloss, false);
		Eyes(F, Pulse, FVector(17, 0, 34), 7.5f, 0.09f, 1.f, 26.f);
		F.Part(EShape::Capsule, FVector(21, 0, 23), FVector(0.04f, 0.04f, 0.11f), Ink, FRotator(0, 0, 90), Pulse, EMat::Matte, false);
		F.Part(EShape::Cylinder, FVector(-3, 0, 56), FVector(0.03f, 0.03f, 0.12f), FLinearColor(0.2f, 0.15f, 0.1f), FRotator(15, 0, 0), Pulse, EMat::Matte, false);
		const int32 Fuse = F.Part(EShape::Sphere, FVector(-5, 0, 63), FVector(0.06f), FLinearColor(2.6f, 1.6f, 0.3f), R0, Pulse, EMat::Glow, false);
		F.AnimPart(Fuse, EAnim::Pulse, 0.6f, 4.f);
		break;
	}
	case EUnit::Cinderpod:
	{
		Soil(F, 0.9f);
		LeafRing(F, -1, 3.f, 6, 0.32f, 18.f);
		const int32 Pulse = F.Group(FVector::ZeroVector, FRotator(0, 22, 0));
		F.Anim(Pulse, EAnim::Pulse, 0.05f, 1.6f);
		F.Part(EShape::Capsule, FVector(0, 0, 30), FVector(0.52f, 0.5f, 0.52f), C, R0, Pulse, EMat::Gloss);
		for (int32 k = 0; k < 4; ++k)
			F.Part(EShape::Cube, FVector(0, 0, 30), FVector(0.33f, 0.004f, 0.4f), Mul(C, 0.55f), FRotator(0, k * 45.f, 0), Pulse, EMat::Matte, false);
		F.Part(EShape::Cone, FVector(0, 0, 58), FVector(0.24f, 0.24f, 0.12f), Ac, R0, Pulse, EMat::Gloss);
		for (int32 k = 0; k < 5; ++k)
			F.Part(EShape::Leaf, FVector(0, 0, 56), FVector(0.14f, 0.08f, 0.08f), Mul(Ac, 1.2f), FRotator(-20, k * 72.f, 0), Pulse, EMat::Matte, false);
		F.Part(EShape::Cylinder, FVector(0, 0, 66), FVector(0.03f, 0.03f, 0.08f), Mul(Ac, 0.8f), R0, Pulse);
		Eyes(F, Pulse, FVector(14, 0, 38), 7.5f, 0.09f, 1.f, 30.f);
		F.Part(EShape::Capsule, FVector(16, 0, 26), FVector(0.05f, 0.05f, 0.1f), Ink, FRotator(0, 0, 90), Pulse, EMat::Matte, false);
		const int32 Heat = F.Part(EShape::Sphere, FVector(0, 0, 30), FVector(0.56f, 0.54f, 0.6f), Alpha(FLinearColor(1.f, 0.4f, 0.1f), 0.18f), R0, Pulse, EMat::Ghost, false);
		F.AnimPart(Heat, EAnim::Pulse, 0.08f, 2.4f);
		break;
	}

	case EUnit::Pebblesling:
	{
		const int32 Cup = Sling(F, C, FLinearColor(0.4f, 0.3f, 0.18f));
		F.Part(EShape::RockB, FVector(0, 0, 3), FVector(0.13f), FLinearColor(0.5f, 0.47f, 0.42f), R0, Cup);
		break;
	}
	case EUnit::Cinderboulder:
	case EUnit::Boulderstorm:
	case EUnit::Bouldersling:
	{
		const int32 Cup = Sling(F, C, FLinearColor(0.3f, 0.32f, 0.36f));
		F.Part(EShape::RockC, FVector(0, 0, 5), FVector(0.17f), FLinearColor(0.42f, 0.42f, 0.46f), R0, Cup);
		F.Part(EShape::Bush, FVector(0, 0, 11), FVector(0.06f), Moss, R0, Cup, EMat::Matte, false);
		break;
	}
	case EUnit::Magmasling:
	case EUnit::Lavasling:
	{
		const int32 Cup = Sling(F, C, FLinearColor(0.2f, 0.12f, 0.1f));
		const int32 Lava = F.Part(EShape::Sphere, FVector(0, 0, 4), FVector(0.15f), FLinearColor(2.4f, 0.8f, 0.12f), R0, Cup, EMat::Glow, false);
		F.AnimPart(Lava, EAnim::Pulse, 0.12f, 2.f);
		F.Part(EShape::Drop, FVector(0, 0, 13), FVector(0.06f, 0.06f, 0.1f), FLinearColor(2.6f, 1.3f, 0.2f), R0, Cup, EMat::Glow, false);
		break;
	}
	case EUnit::Permasling:
	case EUnit::Frostsling:
	{
		const int32 Cup = Sling(F, C, FLinearColor(0.7f, 0.85f, 1.f));
		F.Part(EShape::Gem, FVector(0, 0, 6), FVector(0.12f, 0.12f, 0.2f), Alpha(FLinearColor(0.8f, 0.95f, 1.f), 0.8f), FRotator(20, 0, 30), Cup, EMat::Ghost, false);
		F.Part(EShape::Sphere, FVector(0, 0, 5), FVector(0.06f), FLinearColor(0.5f, 1.1f, 2.f), R0, Cup, EMat::Glow, false);
		break;
	}
	case EUnit::Cinderfall:
	case EUnit::Cindermortar:
	case EUnit::Pyreburst:
	case EUnit::EmberMortar:
	{
		Soil(F, 1.f);
		LeafRing(F, -1, 3.f, 6, 0.32f, 10.f);
		const int32 Body = F.Group(FVector::ZeroVector, FRotator(-12, 22, 0));
		F.Part(EShape::Pot, FVector(0, 0, 26), FVector(0.5f, 0.5f, 0.52f), C, R0, Body, EMat::Gloss);
		F.Part(EShape::Torus, FVector(0, 0, 10), FVector(0.48f, 0.48f, 0.4f), Mul(C, 0.6f), R0, Body, EMat::Gloss, false);
		F.Part(EShape::Torus, FVector(0, 0, 40), FVector(0.6f, 0.6f, 0.4f), Mul(Ac, 0.9f), R0, Body, EMat::Gloss, false);
		const int32 Embers = F.Group(FVector(0, 0, 44), R0, Body);
		F.Anim(Embers, EAnim::Pulse, 0.15f, 1.7f);
		F.Part(EShape::Cylinder, FVector::ZeroVector, FVector(0.38f, 0.38f, 0.02f), FLinearColor(2.2f, 0.7f, 0.1f), R0, Embers, EMat::Glow, false);
		for (int32 k = 0; k < 4; ++k)
			F.Part(EShape::Sphere, FVector((k - 1.5f) * 6.f, (k % 2) * 6.f - 3.f, 2), FVector(0.06f), FLinearColor(2.6f, 1.4f, 0.25f), R0, Embers, EMat::Glow, false);
		const int32 Smoke = F.Group(FVector(0, 0, 62), R0, Body);
		F.Anim(Smoke, EAnim::Bob, 4.f, 0.4f);
		F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.14f), Alpha(FLinearColor(0.5f, 0.45f, 0.42f), 0.35f), R0, Smoke, EMat::Ghost, false);
		F.Part(EShape::Sphere, FVector(-5, 4, 9), FVector(0.1f), Alpha(FLinearColor(0.55f, 0.5f, 0.45f), 0.25f), R0, Smoke, EMat::Ghost, false);
		Eyes(F, Body, FVector(19, 0, 22), 8.f, 0.09f, 1.f, 18.f);
		break;
	}

	case EUnit::Gulpvine:
	{
		Soil(F, 1.05f);
		for (int32 k = 0; k < 4; ++k)
			F.Part(EShape::Leaf, FVector(0, 0, 3), FVector(0.48f, 0.26f, 0.24f), k % 2 ? Mul(Ac, 0.8f) : Ac, FRotator(10, k * 90.f + 45.f, 0));
		const int32 Sway = Stalk(F, FVector(-4, 0, 0), 40.f, 0.13f, Ac, 0.f);
		const int32 Head = F.Group(FVector(4, 0, 48), FRotator(0, 25, 0), Sway);
		const int32 Nod = F.Group(FVector::ZeroVector, R0, Head);
		F.Anim(Nod, EAnim::Pitch, 5.f, 0.7f);
		F.Part(EShape::Sphere, FVector(-8, 0, 6), FVector(0.42f, 0.4f, 0.38f), C, R0, Nod, EMat::Gloss);
		F.Part(EShape::Sphere, FVector(6, 0, -1), FVector(0.32f, 0.3f, 0.12f), FLinearColor(0.35f, 0.03f, 0.08f), R0, Nod, EMat::Gloss, false);
		const int32 Upper = F.Group(FVector(-2, 0, 3), FRotator(12, 0, 0), Nod);
		F.Anim(Upper, EAnim::Pitch, 9.f, 0.9f);
		F.Part(EShape::Dome, FVector(10, 0, 0), FVector(0.4f, 0.37f, 0.28f), C, R0, Upper, EMat::Gloss);
		for (int32 k = 0; k < 5; ++k)
		{
			const float Ang = FMath::DegreesToRadians(-60.f + k * 30.f);
			F.Part(EShape::Cone, FVector(10.f + FMath::Cos(Ang) * 17.f, FMath::Sin(Ang) * 16.f, -2.f), FVector(0.028f, 0.028f, 0.07f), Bone, FRotator(180, 0, 0), Upper, EMat::Gloss, false);
		}
		Speckles(F, Upper, FVector(10, 0, 0), FVector(20, 18.5f, 14), 7, 0.045f, Mix(C, White, 0.55f), 81, 0.35f);
		Eyes(F, Upper, FVector(4, 0, 13), 9.f, 0.08f, 1.f, 20.f);
		F.Part(EShape::Dome, FVector(8, 0, -2), FVector(0.37f, 0.34f, 0.2f), Mul(C, 0.85f), FRotator(0, 0, 180), Nod, EMat::Gloss);
		for (int32 k = 0; k < 4; ++k)
		{
			const float Ang = FMath::DegreesToRadians(-45.f + k * 30.f);
			F.Part(EShape::Cone, FVector(8.f + FMath::Cos(Ang) * 15.f, FMath::Sin(Ang) * 14.f, 0.f), FVector(0.025f, 0.025f, 0.06f), Bone, R0, Nod, EMat::Gloss, false);
		}
		F.Part(EShape::Capsule, FVector(16, 0, 0), FVector(0.06f, 0.08f, 0.14f), FLinearColor(0.9f, 0.3f, 0.4f), FRotator(-80, 0, 0), Nod, EMat::Gloss, false);
		break;
	}

	case EUnit::Mistcap: Mushroom(F, C, Ac, true); break;
	case EUnit::Hoarveil:
	case EUnit::Blizzard:
	case EUnit::Whiteout:
	case EUnit::Frostcap:
	{
		const int32 Cap = Mushroom(F, C, FLinearColor(0.85f, 0.92f, 1.f), true);
		for (int32 k = 0; k < 4; ++k)
		{
			const float Ang = FMath::DegreesToRadians(k * 90.f + 20.f);
			const FVector Dir(FMath::Cos(Ang) * 0.6f, FMath::Sin(Ang) * 0.6f, 1.f);
			F.Part(EShape::Gem, Dir.GetSafeNormal() * FVector(26, 26, 22), FVector(0.07f, 0.07f, 0.16f), Alpha(FLinearColor(0.8f, 0.95f, 1.f), 0.75f), PointZ(Dir), Cap, EMat::Ghost, false);
		}
		break;
	}

	// ---- Phase 4 defenders (appended recipe results)
	case EUnit::Frostwick:
	case EUnit::Hoarlight:
	{
		GlowbudBody(F, C, Type == EUnit::Hoarlight);
		// a crown of rime shards around the bloom: the cold glow that numbs whatever bites it
		const int32 NShard = Type == EUnit::Hoarlight ? 7 : 5;
		for (int32 k = 0; k < NShard; ++k)
		{
			const float Ang = FMath::DegreesToRadians(k * (360.f / NShard) + 15.f);
			const FVector Dir(FMath::Cos(Ang) * 0.7f, FMath::Sin(Ang) * 0.7f, 1.f);
			const FVector Foot(FMath::Cos(Ang) * 24.f, FMath::Sin(Ang) * 24.f, 2.f);
			F.Part(EShape::Gem, Foot + FVector(0, 0, 8), FVector(0.07f, 0.07f, 0.18f - (k % 2) * 0.04f), Alpha(FLinearColor(0.75f, 0.94f, 1.f), 0.75f), PointZ(Dir), -1, EMat::Ghost, false);
		}
		const int32 Aura = F.Group(FVector(0, 0, 2), R0, -1);
		F.Anim(Aura, EAnim::Spin, 18.f, 1.f);
		F.Part(EShape::Ring, FVector::ZeroVector, FVector(0.42f, 0.42f, 0.5f), Mul(Ac, 1.5f), R0, Aura, EMat::Glow, false);
		if (Type == EUnit::Hoarlight)
		{
			const int32 Orb = F.Group(FVector(0, 0, 78), R0, -1);
			F.Anim(Orb, EAnim::Bob, 2.f, 1.1f);
			const int32 Core = F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.08f), FLinearColor(0.7f, 1.3f, 2.2f), R0, Orb, EMat::Glow, false);
			F.AnimPart(Core, EAnim::Pulse, 0.2f, 1.6f);
		}
		break;
	}
	case EUnit::Embermist:
	case EUnit::Cinderveil:
	{
		const int32 Cap = Mushroom(F, C, Ac, true);
		// a smouldering cap: ember vents that breathe with the spray
		const int32 NVent = Type == EUnit::Cinderveil ? 5 : 3;
		for (int32 k = 0; k < NVent; ++k)
		{
			const float Ang = FMath::DegreesToRadians(k * (360.f / NVent) + 40.f);
			const int32 Vent = F.Group(FVector(FMath::Cos(Ang) * 16.f, FMath::Sin(Ang) * 16.f, 18.f), R0, Cap);
			F.Anim(Vent, EAnim::Pulse, 0.18f, 2.f + k * 0.3f, k * 1.3f);
			F.Part(EShape::Drop, FVector::ZeroVector, FVector(0.05f, 0.05f, 0.1f), k % 2 ? FLinearColor(2.4f, 1.2f, 0.2f) : FLinearColor(2.2f, 0.55f, 0.08f), R0, Vent, EMat::Glow, false);
		}
		if (Type == EUnit::Cinderveil)
			F.Part(EShape::Torus, FVector(0, 0, 8), FVector(0.62f, 0.62f, 0.25f), Mul(Ac, 1.7f), R0, Cap, EMat::Glow, false);
		break;
	}
	case EUnit::Rimejaw:
	{
		Soil(F, 1.f);
		for (int32 k = 0; k < 4; ++k)
			F.Part(EShape::Leaf, FVector(0, 0, 3), FVector(0.44f, 0.24f, 0.22f), k % 2 ? Mul(Ac, 0.8f) : Ac, FRotator(10, k * 90.f + 45.f, 0));
		const int32 Sway = Stalk(F, FVector(-4, 0, 0), 38.f, 0.13f, Ac, 0.5f);
		const int32 Head = F.Group(FVector(4, 0, 46), FRotator(0, 20, 0), Sway);
		const int32 Nod = F.Group(FVector::ZeroVector, R0, Head);
		F.Anim(Nod, EAnim::Pitch, 6.f, 0.6f);
		F.Part(EShape::Sphere, FVector(-6, 0, 6), FVector(0.4f, 0.38f, 0.36f), C, R0, Nod, EMat::Gloss);
		F.Part(EShape::Sphere, FVector(8, 0, 0), FVector(0.3f, 0.28f, 0.12f), FLinearColor(0.2f, 0.35f, 0.6f), R0, Nod, EMat::Gloss, false);
		const int32 Upper = F.Group(FVector(-2, 0, 3), FRotator(14, 0, 0), Nod);
		F.Anim(Upper, EAnim::Pitch, 8.f, 0.8f);
		F.Part(EShape::Dome, FVector(10, 0, 0), FVector(0.38f, 0.35f, 0.26f), C, R0, Upper, EMat::Gloss);
		// icicle fangs instead of bone ones
		for (int32 k = 0; k < 5; ++k)
		{
			const float Ang = FMath::DegreesToRadians(-60.f + k * 30.f);
			F.Part(EShape::Gem, FVector(10.f + FMath::Cos(Ang) * 16.f, FMath::Sin(Ang) * 15.f, -3.f), FVector(0.03f, 0.03f, 0.08f), Alpha(FLinearColor(0.8f, 0.95f, 1.f), 0.85f), FRotator(180, 0, 0), Upper, EMat::Ghost, false);
		}
		for (int32 k = 0; k < 3; ++k)
			F.Part(EShape::Gem, FVector(-4.f + k * 6.f, (k - 1) * 9.f, 18.f), FVector(0.06f, 0.06f, 0.14f), Alpha(FLinearColor(0.75f, 0.92f, 1.f), 0.75f), FRotator(-15.f, 0, (k - 1) * 20.f), Upper, EMat::Ghost, false);
		Eyes(F, Upper, FVector(4, 0, 12), 9.f, 0.08f, 1.f, 16.f);
		F.Part(EShape::Dome, FVector(8, 0, -2), FVector(0.35f, 0.32f, 0.2f), Mul(C, 0.85f), FRotator(0, 0, 180), Nod, EMat::Gloss);
		break;
	}
	case EUnit::Skipshard:
	{
		const int32 Cup = Sling(F, C, FLinearColor(0.55f, 0.5f, 0.62f));
		// a flat, faceted skipping stone that glints between hops
		F.Part(EShape::Gem, FVector(0, 0, 4), FVector(0.16f, 0.16f, 0.07f), Mix(Ac, White, 0.25f), FRotator(0, 30, 0), Cup, EMat::Gloss, false);
		const int32 Glint = F.Part(EShape::Sphere, FVector(2, 0, 7), FVector(0.03f), Mul(Ac, 2.2f), R0, Cup, EMat::Glow, false);
		F.AnimPart(Glint, EAnim::Pulse, 0.5f, 2.6f);
		break;
	}
	case EUnit::Quarrystone:
	{
		const int32 Cup = Sling(F, C, FLinearColor(0.34f, 0.31f, 0.28f));
		F.Part(EShape::RockC, FVector(0, 0, 6), FVector(0.2f), FLinearColor(0.46f, 0.43f, 0.4f), R0, Cup);
		F.Part(EShape::RockB, FVector(4, 4, 13), FVector(0.08f), FLinearColor(0.52f, 0.48f, 0.42f), R0, Cup, EMat::Matte, false);
		F.Part(EShape::Cube, FVector(0, 0, 1), FVector(0.03f, 0.24f, 0.03f), Mul(Ac, 1.6f), R0, Cup, EMat::Glow, false);
		break;
	}
	case EUnit::Slagcairn:
	{
		const int32 Body = Boulder(F, C, 1.05f, 86.f, 83, false, 24.f);
		// molten seams between the stacked stones
		FRandomStream S(83);
		for (int32 k = 0; k < 6; ++k)
		{
			const FVector P0 = OnBoulder(86.f, 1.05f, S.FRandRange(-100.f, 100.f), S.FRandRange(-20.f, 50.f));
			F.Part(EShape::Cube, P0, FVector(0.03f, 0.03f, S.FRandRange(0.12f, 0.22f)), Mul(Ac, 2.f), FRotator(S.FRandRange(-30.f, 30.f), S.FRandRange(0.f, 180.f), S.FRandRange(-40.f, 40.f)), Body, EMat::Glow, false);
		}
		for (int32 s = -1; s <= 1; s += 2)
		{
			const int32 Arm = F.Group(FVector(0, s * 42.f, 50), FRotator(0, 0, s * 10.f), Body);
			F.Anim(Arm, EAnim::Pitch, 20.f, 0.45f, s > 0 ? 0.f : UE_PI);
			F.Part(EShape::Capsule, FVector(8, 0, -12), FVector(0.22f, 0.22f, 0.3f), Mul(C, 1.1f), FRotator(-30, 0, 0), Arm);
			F.Part(EShape::RockC, FVector(18, 0, -28), FVector(0.32f, 0.32f, 0.32f), Mul(C, 0.85f), FRotator(0, 30, 0), Arm);
			F.Part(EShape::Sphere, FVector(26, 0, -28), FVector(0.07f), Mul(Ac, 2.2f), R0, Arm, EMat::Glow, false);
		}
		F.Part(EShape::Cylinder, FVector(20, 0, 1), FVector(0.4f, 0.55f, 0.02f), Mul(Ac, 1.4f), R0, Body, EMat::Glow, false);
		break;
	}

	// counter fusions (Tethervine / Tremor Stake lines)
	case EUnit::Snarebolt:
	{
		// a shooter with a coil of vine round its barrel: each bolt trails a sticky snare line
		FHeadLook L; L.Brow = 8.f;
		const int32 H = Shooter(F, C, L);
		F.Part(EShape::Torus, FVector(18, 0, 0), FVector(0.16f, 0.16f, 0.07f), Mul(Ac, 1.1f), FRotator(90, 0, 0), H, EMat::Matte, false);
		const int32 Snare = F.Part(EShape::Ring, FVector(30, 0, 0), FVector(0.12f, 0.12f, 0.5f), Mul(Ac, 1.7f), FRotator(90, 0, 0), H, EMat::Glow, false);
		F.AnimPart(Snare, EAnim::Pulse, 0.14f, 1.3f);
		for (int32 k = 0; k < 3; ++k)
			F.Part(EShape::Horn, FVector(-8.f, (k - 1) * 9.f, 16.f), FVector(0.05f, 0.05f, 0.14f), Mul(Ac, 0.9f), FRotator(-20.f, 0, (k - 1) * 25.f), H, EMat::Matte, false);
		break;
	}
	case EUnit::Netwall:
	{
		// a basalt wall strung with a wide glowing net that reaches over the lanes beside it
		const int32 Body = Boulder(F, C, 1.05f, 90.f, 41, true, 20.f);
		for (int32 s = -1; s <= 1; s += 2)
			F.Part(EShape::Cylinder, FVector(-6, s * 34.f, 60), FVector(0.05f, 0.05f, 0.4f), Mul(Ac, 0.7f), R0, Body, EMat::Matte, false);   // the net posts
		const int32 Net = F.Group(FVector(-6, 0, 86), R0, Body);
		F.Anim(Net, EAnim::Bob, 2.f, 0.6f);
		F.Part(EShape::Tile, FVector::ZeroVector, FVector(0.08f, 0.78f, 0.24f), Alpha(Mul(Ac, 1.4f), 0.45f), R0, Net, EMat::Ghost, false);
		for (int32 k = 0; k < 4; ++k)
			F.Part(EShape::Cube, FVector(0, -27.f + k * 18.f, 0), FVector(0.02f, 0.02f, 0.24f), Mul(Ac, 1.8f), R0, Net, EMat::Glow, false);
		F.Part(EShape::Cube, FVector(0, 0, 0), FVector(0.02f, 0.78f, 0.02f), Mul(Ac, 1.8f), R0, Net, EMat::Glow, false);
		break;
	}
	case EUnit::Quakesling:
	{
		// a sling whose stone is banded in iron: where it lands the ground jumps
		const int32 Cup = Sling(F, C, FLinearColor(0.32f, 0.26f, 0.2f));
		F.Part(EShape::RockB, FVector(0, 0, 4), FVector(0.15f), FLinearColor(0.46f, 0.4f, 0.34f), R0, Cup);
		F.Part(EShape::Torus, FVector(0, 0, 4), FVector(0.16f, 0.16f, 0.05f), Mul(Ac, 1.3f), R0, Cup, EMat::Gloss, false);
		const int32 Quake = F.Group(FVector(0, 0, 2));
		F.Anim(Quake, EAnim::Pulse, 0.1f, 1.1f);
		F.Part(EShape::Ring, FVector::ZeroVector, FVector(0.56f, 0.56f, 0.5f), Alpha(Mul(Ac, 1.5f), 0.5f), R0, Quake, EMat::Glow, false);
		break;
	}
	case EUnit::Faultfang:
	{
		// a split stone with a jaw of iron stakes along the crack: a burrower that comes up here is bitten
		const int32 Body = Boulder(F, C, 1.f, 80.f, 57, false, 20.f);
		F.Part(EShape::Cube, FVector(4, 0, 40), FVector(0.03f, 0.5f, 0.03f), Mul(Ac, 2.f), R0, Body, EMat::Glow, false);   // the fault line
		const int32 Jaw = F.Group(FVector(24, 0, 6));
		F.Anim(Jaw, EAnim::Pitch, 8.f, 1.4f);
		for (int32 k = 0; k < 5; ++k)
			F.Part(EShape::Cone, FVector(0, (k - 2) * 10.f, 4.f), FVector(0.05f, 0.05f, 0.14f), Mul(Ac, 1.2f), FRotator(-14, 0, 0), Jaw, EMat::Gloss, false);
		for (int32 k = 0; k < 2; ++k)
			F.Part(EShape::Torus, FVector(0, 0, 20.f + k * 18.f), FVector(0.5f - k * 0.08f, 0.5f - k * 0.08f, 0.06f), Mul(Ac, 1.1f), R0, Body, EMat::Gloss, false);
		break;
	}
	case EUnit::Skyweave:
	{
		// a mist cap threaded with net strands: the spray it breathes drags fliers down
		const int32 Cap = Mushroom(F, C, Ac, true);
		const int32 Weave = F.Group(FVector(0, 0, 26), R0, Cap);
		F.Anim(Weave, EAnim::Spin, 30.f, 1.f);
		for (int32 k = 0; k < 3; ++k)
			F.Part(EShape::Torus, FVector::ZeroVector, FVector(0.5f, 0.5f, 0.05f), Alpha(Mul(Ac, 1.7f), 0.6f), FRotator(0, k * 60.f, 70.f), Weave, EMat::Glow, false);
		break;
	}
	case EUnit::Riftmortar:
	{
		// a heavy sling with a smouldering iron shell; its landing tears a glowing crack in the ground
		const int32 Cup = Sling(F, C, FLinearColor(0.28f, 0.2f, 0.16f));
		F.Part(EShape::RockC, FVector(0, 0, 5), FVector(0.18f), FLinearColor(0.3f, 0.24f, 0.2f), R0, Cup);
		const int32 Ember = F.Part(EShape::Sphere, FVector(0, 0, 9), FVector(0.07f), FLinearColor(2.4f, 0.8f, 0.2f), R0, Cup, EMat::Glow, false);
		F.AnimPart(Ember, EAnim::Pulse, 0.3f, 2.f);
		for (int32 k = 0; k < 3; ++k)
			F.Part(EShape::Cube, FVector(16.f + k * 6.f, (k - 1) * 8.f, 1.f), FVector(0.18f, 0.02f, 0.02f), Mul(Ac, 2.f), FRotator(0, (k - 1) * 20.f, 0), -1, EMat::Glow, false);   // the crack
		break;
	}
	// ---- triad hybrids: one body carrying a token of each of its three elements
	case EUnit::Scaldcrag:
	{
		// a grey crag with rime shards on its flanks and an ember glowing in a split; steam rolls off the top
		const int32 Body = Boulder(F, C, 1.05f, 84.f, 41, false, 12.f);
		const float Az[] = { 60.f, -60.f, 140.f, -140.f };
		for (int32 k = 0; k < 4; ++k)
		{
			const FVector P0 = OnBoulder(84.f, 1.05f, Az[k], 20.f + (k % 2) * 15.f);
			F.Part(EShape::Gem, P0, FVector(0.07f, 0.07f, 0.17f), Alpha(FLinearColor(0.75f, 0.94f, 1.f), 0.8f), PointZ(P0 - FVector(0, 0, 42)), Body, EMat::Ghost, false);
		}
		const int32 Ember = F.Part(EShape::Sphere, FVector(30, 0, 40), FVector(0.09f), Mul(Ac, 2.2f), R0, Body, EMat::Glow, false);
		F.AnimPart(Ember, EAnim::Pulse, 0.3f, 2.f);
		for (int32 k = 0; k < 3; ++k)
		{
			const int32 Puff = F.Group(FVector(-6.f + k * 6.f, (k - 1) * 10.f, 90.f + k * 6.f), R0, Body);
			F.Anim(Puff, EAnim::Bob, 3.f, 0.6f + k * 0.2f, k * 1.1f);
			F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.14f - k * 0.02f), Alpha(FLinearColor(0.92f, 0.95f, 1.f), 0.35f), R0, Puff, EMat::Ghost, false);
		}
		break;
	}
	case EUnit::Arcthistle:
	{
		// a mist mushroom crowned with a ring of thistle spikes; a spark circles the crown
		const int32 Cap = Mushroom(F, C, Ac, true);
		for (int32 k = 0; k < 7; ++k)
		{
			const float Ang = FMath::DegreesToRadians(k * (360.f / 7.f));
			const FVector Dir(FMath::Cos(Ang), FMath::Sin(Ang), 0.9f);
			F.Part(EShape::Cone, FVector(FMath::Cos(Ang) * 22.f, FMath::Sin(Ang) * 22.f, 10.f), FVector(0.05f, 0.05f, 0.13f), Mul(Ac, 1.2f), PointZ(Dir), Cap, EMat::Gloss, false);
		}
		const int32 Spin = F.Group(FVector(0, 0, 24), R0, Cap);
		F.Anim(Spin, EAnim::Spin, 200.f, 1.f);
		F.Part(EShape::Ring, FVector::ZeroVector, FVector(0.3f, 0.3f, 0.5f), Mul(FLinearColor(0.6f, 0.8f, 1.f), 1.8f), R0, Spin, EMat::Glow, false);
		F.Part(EShape::Sphere, FVector(14, 0, 0), FVector(0.03f), FLinearColor(2.f, 2.f, 2.f), R0, Spin, EMat::Glow, false);
		break;
	}
	case EUnit::Sunforge:
	{
		// a glowbud rooted in a stone anvil, an ember banked at the anvil's lip
		GlowbudBody(F, C, false);
		for (int32 s = -1; s <= 1; s += 2)
			F.Part(EShape::RockB, FVector(4, s * 18.f, 8), FVector(0.22f, 0.18f, 0.16f), Ac, FRotator(0, s * 30.f, 0), -1, EMat::Matte);
		F.Part(EShape::Cube, FVector(16, 0, 10), FVector(0.16f, 0.3f, 0.06f), Mul(Ac, 0.9f), R0, -1, EMat::Matte);
		const int32 Ember = F.Part(EShape::Sphere, FVector(22, 0, 16), FVector(0.07f), FLinearColor(2.4f, 0.9f, 0.25f), R0, -1, EMat::Glow, false);
		F.AnimPart(Ember, EAnim::Pulse, 0.3f, 2.4f);
		break;
	}
	// ---- refractors: a cut pane of crystal standing across the lane on a low plinth; the bolts pass through the pane
	case EUnit::Splitbend:
	case EUnit::Ardentbend:
	case EUnit::Slowbend:
	case EUnit::Mossfan:
	case EUnit::Kindlechord:
	case EUnit::Rimetoll:
	{
		const bool bFan = Type == EUnit::Splitbend || Type == EUnit::Mossfan;
		const bool bArdent = Type == EUnit::Ardentbend || Type == EUnit::Kindlechord;
		Soil(F, 0.85f);
		const int32 Body = F.Group(FVector::ZeroVector, FRotator(0, 0, 0));
		// the fusion keeps a token of its support: a moss cushion, a brass-banded stone, a little bell
		if (Type == EUnit::Mossfan)
		{
			F.Part(EShape::Dome, FVector(0, 0, 3), FVector(0.52f, 0.52f, 0.24f), FLinearColor(0.3f, 0.66f, 0.38f), R0, Body, EMat::Matte);
			F.Part(EShape::Bush, FVector(-14, 0, 10), FVector(0.22f, 0.24f, 0.14f), FLinearColor(0.36f, 0.72f, 0.42f), R0, Body);
		}
		else if (Type == EUnit::Kindlechord)
		{
			F.Part(EShape::RockB, FVector(0, 0, 8), FVector(0.46f, 0.46f, 0.2f), FLinearColor(0.4f, 0.34f, 0.56f), R0, Body, EMat::Matte);
			F.Part(EShape::Torus, FVector(0, 0, 18), FVector(0.24f, 0.24f, 0.06f), Mul(Ac, 1.2f), R0, Body, EMat::Gloss, false);
		}
		else
			F.Part(EShape::Cylinder, FVector(0, 0, 5), FVector(0.4f, 0.4f, 0.1f), FLinearColor(0.34f, 0.32f, 0.36f), R0, Body, EMat::Matte);
		if (Type == EUnit::Rimetoll)
		{
			F.Part(EShape::Cylinder, FVector(-16, 0, 26), FVector(0.05f, 0.05f, 0.42f), FLinearColor(0.4f, 0.32f, 0.24f), R0, Body, EMat::Matte, false);
			const int32 Swing = F.Group(FVector(-16, 0, 48), R0, Body);
			F.Anim(Swing, EAnim::Bob, 3.f, 0.7f);
			F.Part(EShape::Cone, FVector(0, 0, -8), FVector(0.14f, 0.14f, 0.16f), Ac, R0, Swing, EMat::Gloss);
		}
		// the pane: a tall gem turned side-on to the lane, slowly breathing light
		const int32 Pane = F.Group(FVector(0, 0, 34), R0, Body);
		F.Anim(Pane, EAnim::Bob, 1.5f, 0.6f);
		F.Part(EShape::Gem, FVector::ZeroVector, FVector(0.12f, 0.36f, 0.5f), Alpha(C, 0.85f), R0, Pane, EMat::Gloss);
		const int32 Core = F.Part(EShape::Sphere, FVector(0, 0, 0), FVector(0.08f), Mul(bArdent ? FLinearColor(2.2f, 0.8f, 0.2f) : Ac, 1.6f), R0, Pane, EMat::Glow, false);
		F.AnimPart(Core, EAnim::Pulse, 0.2f, bArdent ? 2.2f : 1.1f);
		if (bFan)
			// two shards splayed toward the lanes above and below - the tell
			for (int32 k = -1; k <= 1; k += 2)
				F.Part(EShape::Gem, FVector(10, k * 14.f, 4), FVector(0.06f, 0.06f, 0.26f), Mul(Ac, 1.3f), FRotator(0, 0, k * 40.f), Pane, EMat::Glow, false);
		else if (bArdent)
		{
			// flame petals licking up the pane's edges - the tell
			const int32 Flame = F.Group(FVector(0, 0, 18), R0, Pane);
			F.Anim(Flame, EAnim::Pulse, 0.18f, 2.6f);
			for (int32 k = -1; k <= 1; k += 2)
				F.Part(EShape::Petal, FVector(0, k * 8.f, 0), FVector(0.1f, 0.06f, 0.18f), FLinearColor(2.4f, 0.9f, 0.25f), FRotator(0, 0, k * 18.f), Flame, EMat::Glow, false);
		}
		else
		{
			// a slow frost ring around the pane - the tell
			const int32 Rime = F.Group(FVector::ZeroVector, R0, Pane);
			F.Anim(Rime, EAnim::Spin, 30.f, 1.f);
			F.Part(EShape::Torus, FVector::ZeroVector, FVector(0.36f, 0.36f, 0.05f), Alpha(Mul(Ac, 1.5f), 0.7f), FRotator(0, 0, 90), Rime, EMat::Glow, false);
		}
		Eyes(F, Body, FVector(12, 0, 20), 6.f, 0.08f, 1.f, 16.f);
		break;
	}

	default:
	{
		FHeadLook L; Shooter(F, C, L);
		break;
	}
	}
	// a skin's Extra: bit 1 a glowing rim at the base, bit 2 three crown shards round the feet, in the skin's trail colour
	if (const FSkinDef* Skin = ActiveSkin(Type))
	{
		const FLinearColor Tr = Skin->Trail;
		if (Skin->Extra & 1)
			F.Part(EShape::Torus, FVector(0, 0, 1), FVector(0.78f, 0.78f, 0.22f), Mul(Tr, 1.6f), R0, -1, EMat::Glow, false);
		if (Skin->Extra & 2)
			for (int32 k = 0; k < 3; ++k)
			{
				const float Yaw = 30.f + k * 120.f;
				const FVector Ps = FRotator(0, Yaw, 0).RotateVector(FVector(34, 0, 4));
				F.Part(EShape::Gem, Ps, FVector(0.1f, 0.1f, 0.16f), Mul(Tr, 1.8f), FRotator(0, Yaw, 12), -1, EMat::Glow, false);
			}
	}
	return P;
}

// =====================================================================================
// enemies (built facing -X)
// =====================================================================================

APrismPiece* APrismDirector::BuildEnemyPiece(EEnemy Type, const FVector& At, int32& ShellPart, int32& ShieldPart)
{
	using namespace PrismArtLocal;
	ShellPart = -1;
	ShieldPart = -1;
	APrismPiece* P = NewPiece(At);
	if (!P) return nullptr;
	const FEnemyDef& D = PrismData::Enemy(Type);
	FArt F(P, Assets);

	const bool bSkitter = Type == EEnemy::Skitter;
	const bool bImp = Type == EEnemy::Imp;
	const bool bBrute = Type == EEnemy::Brute;
	const bool bColossus = Type == EEnemy::Colossus;
	const bool bShieldBearer = Type == EEnemy::Pagehusk || Type == EEnemy::Doorguard;
	const int32 Seed = (int32)Type * 13 + 5;

	const FLinearColor Skin = Mix(Mul(D.Color, 1.75f), FLinearColor(0.3f, 0.36f, 0.26f), 0.3f);
	const FLinearColor SkinD = Mul(Skin, 0.75f);
	const FLinearColor Cloth = Mix(D.Color, FLinearColor(0.14f, 0.12f, 0.11f), 0.5f);
	const FLinearColor Cloth2 = Mix(Cloth, FLinearColor(0.35f, 0.28f, 0.16f), 0.35f);
	const FLinearColor EyeC = bColossus ? FLinearColor(2.6f, 0.4f, 0.2f) : (bBrute ? FLinearColor(2.4f, 0.9f, 0.15f) : FLinearColor(1.6f, 2.2f, 0.4f));
	const float HipZ = bSkitter ? 28.f : (bImp ? 32.f : 42.f);
	const float Hunch = bSkitter ? 30.f : (Type == EEnemy::Charger ? 14.f : (bBrute || bColossus ? 10.f : 5.f));
	const float HS = bImp ? 1.4f : (bBrute ? 1.05f : 1.f);   // head size

	// ---- legs
	const int32 LegPairs = bSkitter ? 2 : 1;
	for (int32 Pair = 0; Pair < LegPairs; ++Pair)
	{
		const float LegX = bSkitter ? (Pair == 0 ? -10.f : 14.f) : 0.f;
		for (int32 s = -1; s <= 1; s += 2)
		{
			const int32 Leg = F.Group(FVector(LegX, s * 11.f, HipZ));
			F.Anim(Leg, EAnim::Pitch, 24.f, 1.1f, (s > 0 ? 0.f : UE_PI) + Pair * UE_HALF_PI);
			F.Part(EShape::Capsule, FVector(0, 0, -HipZ * 0.42f), FVector(0.24f, 0.24f, HipZ * 0.9f / 100.f), Mul(Cloth, 0.8f), R0, Leg);
			F.Part(EShape::Sphere, FVector(-2, 0, -HipZ * 0.5f), FVector(0.13f), Mul(Cloth2, 0.9f), R0, Leg, EMat::Matte, false);
			F.Part(EShape::Dome, FVector(-6, 0, -HipZ), FVector(0.24f, 0.17f, 0.16f), FLinearColor(0.08f, 0.06f, 0.05f), R0, Leg);
			for (int32 t = -1; t <= 1; t += 2)
				F.Part(EShape::Cone, FVector(-17, t * 3.5f, -HipZ + 2.f), FVector(0.025f, 0.025f, 0.055f), Bone, FRotator(90, 0, 0), Leg, EMat::Gloss, false);
		}
	}

	// ---- torso
	const int32 Torso = F.Group(FVector(0, 0, HipZ), FRotator(Hunch, 0, 0));
	F.Anim(Torso, EAnim::Roll, 3.f, 0.55f);
	F.Part(EShape::Capsule, FVector(0, 0, 26), FVector(0.6f, 0.72f, 0.5f), Cloth, R0, Torso);
	F.Part(EShape::Sphere, FVector(-6, 0, 34), FVector(0.4f, 0.48f, 0.3f), Mix(Cloth, Skin, 0.35f), R0, Torso, EMat::Matte, false);
	F.Part(EShape::Torus, FVector(0, 0, 10), FVector(0.52f, 0.6f, 0.5f), FLinearColor(0.12f, 0.08f, 0.05f), R0, Torso);
	F.Part(EShape::Tile, FVector(-19, 0, 10), FVector(0.05f, 0.08f, 0.08f), FLinearColor(0.85f, 0.65f, 0.2f), R0, Torso, EMat::Gloss, false);
	// patches and stitches
	F.Part(EShape::Tile, FVector(-17, 9, 30), FVector(0.03f, 0.09f, 0.09f), Cloth2, FRotator(0, 0, 12), Torso, EMat::Matte, false);
	F.Part(EShape::Tile, FVector(-12, -15, 20), FVector(0.03f, 0.07f, 0.08f), Mix(Cloth2, Skin, 0.3f), FRotator(0, -20, -8), Torso, EMat::Matte, false);
	for (int32 k = 0; k < 3; ++k)
		F.Part(EShape::Cube, FVector(-19, 9.f + (k - 1) * 3.f, 30), FVector(0.004f, 0.004f, 0.05f), Bone, FRotator(0, 0, 50), Torso, EMat::Matte, false);
	// ragged hem
	for (int32 k = 0; k < 8; ++k)
	{
		const float Ang = FMath::DegreesToRadians(k * 45.f + 10.f);
		F.Part(EShape::Cone, FVector(FMath::Cos(Ang) * 16.f, FMath::Sin(Ang) * 19.f, 2.f), FVector(0.06f, 0.06f, 0.07f + (k % 3) * 0.02f), Cloth, FRotator(180, 0, 0), Torso, EMat::Matte, false);
	}
	// shoulder pads
	for (int32 s = -1; s <= 1; s += 2)
		F.Part(EShape::Sphere, FVector(-1, s * 21.f, 46), FVector(0.17f, 0.15f, 0.13f), Mul(Cloth, 1.15f), R0, Torso);

	// ---- head
	const int32 Head = F.Group(FVector(-3, 0, 56), FRotator(-Hunch * 0.6f, -30, 0), Torso);
	F.Anim(Head, EAnim::Roll, 5.f, 0.6f, 1.f);
	F.Part(EShape::Cylinder, FVector(0, 0, -5), FVector(0.12f, 0.12f, 0.12f), SkinD, R0, Head);
	F.Part(EShape::Sphere, FVector(0, 0, 12 * HS), FVector(0.42f, 0.42f, 0.44f) * HS, Skin, R0, Head);
	F.Part(EShape::Sphere, FVector(-6 * HS, 0, 3 * HS), FVector(0.3f, 0.34f, 0.18f) * HS, SkinD, R0, Head);
	F.Part(EShape::Capsule, FVector(-14 * HS, 0, 20 * HS), FVector(0.1f, 0.1f, 0.42f) * HS, SkinD, FRotator(0, 0, 90), Head);
	for (int32 s = -1; s <= 1; s += 2)
	{
		F.Part(EShape::Sphere, FVector(-15 * HS, s * 7.5f * HS, 14 * HS), FVector(0.11f * HS), FLinearColor(0.03f, 0.02f, 0.04f), R0, Head, EMat::Matte, false);
		F.Part(EShape::Sphere, FVector(-18.5f * HS, s * 7.5f * HS, 14 * HS), FVector(0.06f * HS), EyeC, R0, Head, EMat::Glow, false);
		F.Part(EShape::Cone, FVector(0, s * 19.f * HS, 18 * HS), FVector(0.07f, 0.04f, 0.15f) * HS, Skin, FRotator(0, 0, s * 68.f), Head);
	}
	F.Part(EShape::Cone, FVector(-21 * HS, 0, 9 * HS), FVector(0.05f, 0.05f, 0.07f) * HS, SkinD, FRotator(90, 0, 0), Head, EMat::Matte, false);
	F.Part(EShape::Cube, FVector(-18 * HS, 0, 1 * HS), FVector(0.04f, 0.17f, 0.035f) * HS, FLinearColor(0.08f, 0.01f, 0.02f), FRotator(0, 0, 4), Head, EMat::Matte, false);
	for (int32 k = 0; k < 3; ++k)
		F.Part(EShape::Cone, FVector(-19.5f * HS, (k - 1) * 4.f * HS, 2.5f * HS), FVector(0.018f, 0.018f, 0.04f) * HS, Bone, FRotator(180, 0, 0), Head, EMat::Gloss, false);
	Speckles(F, Head, FVector(0, 0, 12 * HS), FVector(21, 21, 22) * HS, 6, 0.035f * HS, SkinD, Seed, 0.1f);
	if (!bColossus && Type != EEnemy::Ironhusk && Type != EEnemy::Shellback && Type != EEnemy::Charger)
		for (int32 k = 0; k < 3; ++k)
			F.Part(EShape::Cone, FVector(2.f - k * 3.f, (k - 1) * 5.f, 31.f * HS), FVector(0.04f, 0.04f, 0.09f), FLinearColor(0.08f, 0.06f, 0.08f), FRotator(-15.f + k * 15.f, 0, (k - 1) * 18.f), Head, EMat::Matte, false);

	// ---- arms
	const int32 HandSide = 1;   // the +Y hand holds things
	int32 HandGroup = -1;
	for (int32 s = -1; s <= 1; s += 2)
	{
		float ArmPitch = -72.f;
		if (bShieldBearer) ArmPitch = -88.f;
		if (Type == EEnemy::Flagbearer && s == HandSide) ArmPitch = -35.f;
		if (bBrute && s == HandSide) ArmPitch = -20.f;
		const int32 Arm = F.Group(FVector(-2, s * 24.f, 44), FRotator(ArmPitch, 0, 0), Torso);
		F.Anim(Arm, EAnim::Pitch, bShieldBearer ? 3.f : 9.f, 1.1f, s > 0 ? 0.f : UE_PI);
		F.Part(EShape::Capsule, FVector(0, 0, -16), FVector(0.2f, 0.2f, 0.34f), Cloth, R0, Arm);
		F.Part(EShape::Torus, FVector(0, 0, -29), FVector(0.17f, 0.17f, 0.25f), Mul(Cloth, 0.65f), R0, Arm, EMat::Matte, false);
		F.Part(EShape::Capsule, FVector(0, 0, -35), FVector(0.16f, 0.16f, 0.2f), Skin, R0, Arm);
		F.Part(EShape::Sphere, FVector(0, 0, -44), FVector(0.15f, 0.13f, 0.13f), Skin, R0, Arm);
		for (int32 k = 0; k < 3; ++k)
			F.Part(EShape::Cone, FVector(-2, (k - 1) * 3.f, -51), FVector(0.022f, 0.022f, 0.06f), Bone, FRotator(180, 0, 0), Arm, EMat::Gloss, false);
		if (s == HandSide) HandGroup = Arm;
	}

	// ---- variants
	switch (Type)
	{
	case EEnemy::Shellback:
	{
		ShellPart = F.Group(FVector(0, 0, 18), R0, Head);
		F.Part(EShape::Dome, FVector::ZeroVector, FVector(0.5f, 0.5f, 0.4f), D.ShellColor, R0, ShellPart, EMat::Gloss);
		F.Part(EShape::Torus, FVector(0, 0, 1), FVector(0.62f, 0.62f, 0.4f), Mul(D.ShellColor, 0.7f), R0, ShellPart, EMat::Gloss);
		for (int32 k = 0; k < 6; ++k)
		{
			const float Ang = FMath::DegreesToRadians(k * 60.f);
			F.Part(EShape::Tile, FVector(FMath::Cos(Ang) * 12.f, FMath::Sin(Ang) * 12.f, 15), FVector(0.1f, 0.1f, 0.03f), Mul(D.ShellColor, 1.25f), FRotator(-25.f * FMath::Cos(Ang), k * 60.f, 25.f * FMath::Sin(Ang)), ShellPart, EMat::Gloss, false);
		}
		F.Part(EShape::Cone, FVector(0, 0, 22), FVector(0.06f, 0.06f, 0.08f), Mul(D.ShellColor, 0.6f), R0, ShellPart, EMat::Gloss, false);
		break;
	}
	case EEnemy::Ironhusk:
	{
		ShellPart = F.Group(FVector(0, 0, 22), FRotator(0, 0, 6), Head);
		F.Part(EShape::Cylinder, FVector::ZeroVector, FVector(0.42f, 0.42f, 0.34f), D.ShellColor, R0, ShellPart, EMat::Gloss);
		F.Part(EShape::Torus, FVector(0, 0, -16), FVector(0.58f, 0.58f, 0.3f), Mul(D.ShellColor, 0.8f), R0, ShellPart, EMat::Gloss);
		F.Part(EShape::Torus, FVector(0, 0, 16), FVector(0.55f, 0.55f, 0.25f), Mul(D.ShellColor, 1.15f), R0, ShellPart, EMat::Gloss, false);
		for (int32 k = 0; k < 8; ++k)
		{
			const float Ang = FMath::DegreesToRadians(k * 45.f);
			F.Part(EShape::Sphere, FVector(FMath::Cos(Ang) * 21.f, FMath::Sin(Ang) * 21.f, -8), FVector(0.03f), Mul(D.ShellColor, 0.6f), R0, ShellPart, EMat::Gloss, false);
		}
		F.Part(EShape::Sphere, FVector(-15, 10, 4), FVector(0.06f, 0.08f, 0.08f), Mul(D.ShellColor, 0.55f), R0, ShellPart, EMat::Matte, false);
		F.Part(EShape::Cylinder, FVector(-20, 0, -4), FVector(0.015f, 0.4f, 0.02f), FLinearColor(0.1f, 0.1f, 0.12f), R0, ShellPart, EMat::Matte, false);
		break;
	}
	case EEnemy::Charger:
	{
		ShellPart = F.Group(FVector(0, 0, 16), R0, Head);
		F.Part(EShape::Dome, FVector::ZeroVector, FVector(0.5f, 0.48f, 0.44f), D.ShellColor, R0, ShellPart, EMat::Gloss);
		F.Part(EShape::Cube, FVector(-18, 0, 4), FVector(0.06f, 0.22f, 0.03f), Mul(D.ShellColor, 0.5f), R0, ShellPart, EMat::Gloss, false);
		F.Part(EShape::Cube, FVector(-4, 0, 21), FVector(0.3f, 0.04f, 0.02f), FLinearColor(0.9f, 0.85f, 0.8f), R0, ShellPart, EMat::Gloss, false);
		for (int32 s = -1; s <= 1; s += 2)
			F.Part(EShape::Horn, FVector(0, s * 18.f, 10), FVector(0.14f), Bone, FRotator(0, s * 90.f + 180.f, s * 40.f), ShellPart, EMat::Gloss);
		// chest straps and shoulder plates (stay on)
		for (int32 s = -1; s <= 1; s += 2)
		{
			F.Part(EShape::Cube, FVector(-17, 0, 28), FVector(0.03f, 0.08f, 0.5f), FLinearColor(0.25f, 0.15f, 0.08f), FRotator(0, 0, s * 35.f), Torso, EMat::Matte, false);
			F.Part(EShape::Dome, FVector(-1, s * 22.f, 47), FVector(0.2f, 0.18f, 0.14f), Mul(D.ShellColor, 0.9f), FRotator(0, 0, s * 25.f), Torso, EMat::Gloss);
		}
		break;
	}
	case EEnemy::Brute:
	{
		// club in the right hand
		if (HandGroup >= 0)
		{
			F.Part(EShape::Cylinder, FVector(-8, 0, -50), FVector(0.07f, 0.07f, 0.4f), FLinearColor(0.32f, 0.2f, 0.1f), FRotator(-80, 0, 0), HandGroup);
			F.Part(EShape::RockC, FVector(-28, 0, -52), FVector(0.24f, 0.22f, 0.22f), FLinearColor(0.3f, 0.28f, 0.27f), R0, HandGroup);
			for (int32 k = 0; k < 4; ++k)
				F.Part(EShape::Cone, FVector(-28.f + (k - 1.5f) * 5.f, 0, -42.f), FVector(0.03f, 0.03f, 0.06f), FLinearColor(0.5f, 0.5f, 0.52f), R0, HandGroup, EMat::Gloss, false);
		}
		for (int32 s = -1; s <= 1; s += 2)
			F.Part(EShape::Cone, FVector(-19, s * 6.f, 2), FVector(0.035f, 0.035f, 0.08f), Bone, FRotator(-20, 0, s * 10.f), Head, EMat::Gloss, false);
		// an imp riding on its back
		ShieldPart = F.Group(FVector(16, 0, 44), FRotator(-10, 0, 0), Torso);
		const FLinearColor ImpC = Mix(Mul(PrismData::Enemy(EEnemy::Imp).Color, 1.8f), FLinearColor(0.3f, 0.36f, 0.26f), 0.3f);
		F.Part(EShape::Capsule, FVector(0, 0, 0), FVector(0.2f, 0.22f, 0.22f), Cloth2, R0, ShieldPart);
		F.Part(EShape::Sphere, FVector(-2, 0, 16), FVector(0.24f), ImpC, R0, ShieldPart);
		for (int32 s = -1; s <= 1; s += 2)
		{
			F.Part(EShape::Sphere, FVector(-12, s * 4.f, 18), FVector(0.04f), EyeC, R0, ShieldPart, EMat::Glow, false);
			F.Part(EShape::Horn, FVector(0, s * 8.f, 24), FVector(0.07f), Bone, FRotator(0, 180, s * 20.f), ShieldPart, EMat::Gloss, false);
		}
		break;
	}
	case EEnemy::Colossus:
	{
		for (int32 k = 0; k < 5; ++k)
		{
			const float Ang = FMath::DegreesToRadians(k * 72.f);
			F.Part(EShape::Cone, FVector(FMath::Cos(Ang) * 13.f, FMath::Sin(Ang) * 13.f, 32), FVector(0.05f, 0.05f, 0.12f), FLinearColor(0.85f, 0.7f, 0.25f), PointZ(FVector(FMath::Cos(Ang) * 0.3f, FMath::Sin(Ang) * 0.3f, 1.f)), Head, EMat::Gloss, false);
		}
		F.Part(EShape::Torus, FVector(0, 0, 28), FVector(0.42f, 0.42f, 0.35f), FLinearColor(0.85f, 0.7f, 0.25f), R0, Head, EMat::Gloss, false);
		const int32 Core = F.Part(EShape::Gem, FVector(-19, 0, 32), FVector(0.1f, 0.1f, 0.16f), FLinearColor(2.4f, 0.3f, 0.6f), R0, Torso, EMat::Glow, false);
		F.AnimPart(Core, EAnim::Pulse, 0.18f, 1.f);
		for (int32 s = -1; s <= 1; s += 2)
		{
			F.Part(EShape::RockB, FVector(0, s * 23.f, 50), FVector(0.24f, 0.2f, 0.16f), FLinearColor(0.25f, 0.22f, 0.26f), R0, Torso);
			F.Part(EShape::Cone, FVector(0, s * 26.f, 58), FVector(0.04f, 0.04f, 0.1f), Bone, FRotator(0, 0, s * 30.f), Torso, EMat::Gloss, false);
		}
		break;
	}
	case EEnemy::Flagbearer:
	{
		if (HandGroup >= 0)
		{
			F.Part(EShape::Cylinder, FVector(0, 0, -20), FVector(0.025f, 0.025f, 1.1f), FLinearColor(0.35f, 0.24f, 0.12f), FRotator(35, 0, 0), HandGroup);
			const int32 PoleTop = F.Group(FVector(-28, 0, 22), FRotator(35, 0, 0), HandGroup);
			const int32 Flag = F.Group(FVector::ZeroVector, R0, PoleTop);
			F.Anim(Flag, EAnim::Yaw, 14.f, 0.9f);
			F.Part(EShape::Cube, FVector(18, 0, -10), FVector(0.36f, 0.01f, 0.24f), D.ShellColor, R0, Flag, EMat::Matte);
			F.Part(EShape::Cube, FVector(18, 0, -20.5f), FVector(0.36f, 0.012f, 0.03f), Mul(D.ShellColor, 0.6f), R0, Flag, EMat::Matte, false);
			F.Part(EShape::Ring, FVector(18, 0, -10), FVector(0.14f, 0.14f, 0.5f), FLinearColor(0.95f, 0.9f, 0.7f), FRotator(0, 0, 90), Flag, EMat::Gloss, false);
			F.Part(EShape::Sphere, FVector(18, 0, -10), FVector(0.03f), FLinearColor(0.95f, 0.9f, 0.7f), R0, Flag, EMat::Gloss, false);
			F.Part(EShape::Sphere, FVector(0, 0, 2), FVector(0.05f), FLinearColor(0.9f, 0.75f, 0.2f), R0, PoleTop, EMat::Gloss, false);
		}
		break;
	}
	case EEnemy::Pagehusk:
	{
		// a big open tome held in front
		ShieldPart = F.Group(FVector(-32, 0, 24), FRotator(-8, 0, 0), Torso);
		const FLinearColor Cover(0.35f, 0.12f, 0.15f);
		for (int32 s = -1; s <= 1; s += 2)
		{
			F.Part(EShape::Tile, FVector(0, s * 12.f, 0), FVector(0.03f, 0.25f, 0.34f), Cover, FRotator(0, -s * 14.f, 0), ShieldPart);
			F.Part(EShape::Tile, FVector(-2.f, s * 11.5f, 0), FVector(0.025f, 0.22f, 0.31f), D.ShellColor, FRotator(0, -s * 14.f, 0), ShieldPart, EMat::Matte, false);
			for (int32 k = 0; k < 5; ++k)
				F.Part(EShape::Cube, FVector(-3.5f, s * 8.5f, 9.f - k * 4.5f), FVector(0.004f, k == 4 ? 0.09f : 0.14f, 0.012f), FLinearColor(0.25f, 0.22f, 0.2f), FRotator(0, -s * 14.f, 0), ShieldPart, EMat::Matte, false);
		}
		F.Part(EShape::Cylinder, FVector(1, 0, 0), FVector(0.05f, 0.05f, 0.34f), Mul(Cover, 0.7f), R0, ShieldPart, EMat::Gloss, false);
		F.Part(EShape::Sphere, FVector(-3, 6, -10), FVector(0.03f), FLinearColor(0.9f, 0.75f, 0.2f), R0, ShieldPart, EMat::Glow, false);
		break;
	}
	case EEnemy::Doorguard:
	{
		// riveted tower shield with a glowing rune
		ShieldPart = F.Group(FVector(-34, 0, 22), R0, Torso);
		F.Part(EShape::Tile, FVector::ZeroVector, FVector(0.06f, 0.5f, 0.66f), D.ShellColor, R0, ShieldPart, EMat::Gloss);
		F.Part(EShape::Tile, FVector(-2, 0, 0), FVector(0.05f, 0.42f, 0.58f), Mul(D.ShellColor, 0.6f), R0, ShieldPart, EMat::Matte, false);
		F.Part(EShape::Cube, FVector(-3.5f, 0, 0), FVector(0.02f, 0.44f, 0.05f), Mul(D.ShellColor, 1.2f), R0, ShieldPart, EMat::Gloss, false);
		F.Part(EShape::Cube, FVector(-3.5f, 0, 0), FVector(0.02f, 0.05f, 0.6f), Mul(D.ShellColor, 1.2f), R0, ShieldPart, EMat::Gloss, false);
		F.Part(EShape::Dome, FVector(-4, 0, 0), FVector(0.1f, 0.1f, 0.08f), Mul(D.ShellColor, 1.3f), FRotator(90, 0, 0), ShieldPart, EMat::Gloss, false);
		for (int32 k = 0; k < 8; ++k)
		{
			const float Y = (k % 2 ? 1.f : -1.f) * 21.f, Z = (k / 2 - 1.5f) * 18.f;
			F.Part(EShape::Sphere, FVector(-3.5f, Y, Z), FVector(0.025f), Mul(D.ShellColor, 1.4f), R0, ShieldPart, EMat::Gloss, false);
		}
		F.Part(EShape::Ring, FVector(-4, 0, 0), FVector(0.3f, 0.3f, 0.6f), FLinearColor(0.3f, 1.2f, 1.6f), FRotator(90, 0, 0), ShieldPart, EMat::Glow, false);
		break;
	}
	case EEnemy::Imp:
	{
		for (int32 s = -1; s <= 1; s += 2)
			F.Part(EShape::Horn, FVector(0, s * 10.f, 30), FVector(0.1f), Bone, FRotator(0, 180, s * 22.f), Head, EMat::Gloss);
		const int32 Tail = F.Group(FVector(14, 0, 6), R0, Torso);
		F.Anim(Tail, EAnim::Yaw, 20.f, 1.4f);
		F.Part(EShape::Capsule, FVector(10, 0, 4), FVector(0.06f, 0.06f, 0.24f), Skin, FRotator(-70, 0, 0), Tail);
		F.Part(EShape::Cone, FVector(21, 0, 8), FVector(0.06f, 0.03f, 0.08f), SkinD, FRotator(-70, 0, 0), Tail);
		break;
	}
	case EEnemy::Vaulter:
	{
		// a tall vaulting pole clutched at its side — the silhouette that says "hops the wall"
		const int32 Pole = F.Group(FVector(-4, 26.f, 30), FRotator(6, 0, 8), Torso);
		F.Part(EShape::Capsule, FVector(0, 0, 18), FVector(0.045f, 0.045f, 0.95f), Mix(Bone, Cloth, 0.35f), R0, Pole, EMat::Gloss);
		F.Part(EShape::Sphere, FVector(0, 0, 110), FVector(0.07f), Mul(D.Color, 1.5f), R0, Pole, EMat::Glow, false);
		F.Part(EShape::Torus, FVector(0, 0, -70), FVector(0.1f, 0.1f, 0.2f), Mul(Cloth, 0.7f), R0, Pole, EMat::Matte, false);
		// knee spurs for the spring
		for (int32 s = -1; s <= 1; s += 2)
			F.Part(EShape::Cone, FVector(6, s * 11.f, HipZ - 14.f), FVector(0.04f, 0.04f, 0.11f), Bone, FRotator(120, 0, 0), Torso, EMat::Gloss, false);
		break;
	}
	case EEnemy::Drifter:
	{
		// a translucent gas-sac lofts it over the board, with wisps trailing beneath
		const int32 Sac = F.Group(FVector(-2, 0, 74), R0, Torso);
		F.Anim(Sac, EAnim::Roll, 6.f, 0.4f);
		F.Part(EShape::Sphere, FVector(0, 0, 10), FVector(0.5f, 0.5f, 0.62f), Alpha(Mul(D.Color, 1.6f), 0.4f), R0, Sac, EMat::Ghost, false);
		F.Part(EShape::Sphere, FVector(0, 0, 10), FVector(0.3f), Mul(D.Color, 1.3f), R0, Sac, EMat::Glow, false);
		for (int32 k = 0; k < 4; ++k)
		{
			const float Ang = FMath::DegreesToRadians(k * 90.f + 20.f);
			F.Part(EShape::Drop, FVector(FMath::Cos(Ang) * 10.f, FMath::Sin(Ang) * 10.f, -26.f), FVector(0.05f, 0.05f, 0.3f), Alpha(Mul(D.Color, 1.3f), 0.45f), R0, Sac, EMat::Ghost, false);
		}
		break;
	}
	case EEnemy::Burrower:
	{
		// a drill snout and oversized digging claws — it tunnels under the front
		F.Part(EShape::Cone, FVector(-22 * HS, 0, 10 * HS), FVector(0.1f, 0.1f, 0.26f), Mul(D.Color, 1.3f), FRotator(90, 0, 0), Head, EMat::Gloss);
		for (int32 k = 0; k < 3; ++k)
			F.Part(EShape::Torus, FVector(-26.f * HS - k * 4.f, 0, 10 * HS), FVector(0.07f - k * 0.015f, 0.07f - k * 0.015f, 0.05f), Mul(Bone, 0.9f), FRotator(0, 0, 90), Head, EMat::Gloss, false);
		if (HandGroup >= 0)
			for (int32 k = -1; k <= 1; k += 2)
				F.Part(EShape::Cone, FVector(0, k * 4.f, -52), FVector(0.05f, 0.05f, 0.16f), Mix(Bone, D.Color, 0.3f), FRotator(160, 0, 0), HandGroup, EMat::Gloss);
		break;
	}
	case EEnemy::Splitter:
	{
		// a bulbous dividing-cell sac with a pinched central seam and two inner nuclei —
		// the silhouette telegraphs that one body is really two waiting to part
		const int32 Cell = F.Group(FVector(-2, 0, 40), R0, Torso);
		F.Anim(Cell, EAnim::Roll, 7.f, 0.5f);
		const FLinearColor Membrane = Mul(D.ShellColor, 1.2f);
		// the two swollen lobes, cinched by a seam so the body reads as mid-mitosis
		for (int32 s = -1; s <= 1; s += 2)
		{
			F.Part(EShape::Sphere, FVector(0, s * 12.f, 10), FVector(0.46f, 0.42f, 0.44f), Alpha(Membrane, 0.6f), R0, Cell, EMat::Ghost, false);
			F.Part(EShape::Sphere, FVector(-3, s * 12.f, 12), FVector(0.14f), Mul(D.Color, 1.6f), R0, Cell, EMat::Glow, false);  // nucleus
		}
		F.Part(EShape::Torus, FVector(2, 0, 9), FVector(0.3f, 0.3f, 0.5f), Mul(D.Color, 0.8f), FRotator(90, 0, 0), Cell, EMat::Matte, false);  // pinch seam
		// a few surface vesicles for the sickly dividing-cell texture
		for (int32 k = 0; k < 5; ++k)
		{
			const float Ang = FMath::DegreesToRadians(k * 72.f + 18.f);
			F.Part(EShape::Sphere, FVector(FMath::Cos(Ang) * 8.f - 4.f, FMath::Sin(Ang) * 20.f, 10.f + FMath::Cos(Ang) * 6.f), FVector(0.07f), Alpha(Mul(Membrane, 1.3f), 0.7f), R0, Cell, EMat::Ghost, false);
		}
		break;
	}
	case EEnemy::Chanter:
	{
		// a cowled votive figure that lifts a glowing relic — the robe, the face-void and the
		// turning halo all read "caster", so a player learns to shoot this one first
		const int32 Body = F.Group(FVector(-2, 0, 30), R0, Torso);
		F.Anim(Body, EAnim::Pitch, 1.6f, 3.f);   // a slow, chanting sway
		const FLinearColor Robe = D.ShellColor;
		// the cloaked robe: a tall cone, wide hem narrowing to the shoulders
		F.Part(EShape::Cone, FVector(0, 0, -16), FVector(0.52f, 0.52f, 0.95f), Robe, R0, Body, EMat::Matte, false);
		// a lit hem band so the figure reads against the floor
		F.Part(EShape::Torus, FVector(0, 0, -18), FVector(0.42f, 0.42f, 0.18f), Mul(D.Color, 1.3f), FRotator(90, 0, 0), Body, EMat::Glow, false);
		// hood over the cowl opening, and the face-void glow inside it
		F.Part(EShape::Dome, FVector(-2, 0, 22), FVector(0.3f, 0.32f, 0.34f), Mul(Robe, 0.78f), FRotator(-6, 0, 0), Body, EMat::Gloss);
		F.Part(EShape::Sphere, FVector(3, 0, 16), FVector(0.11f), Mul(D.Color, 2.1f), R0, Body, EMat::Glow, false);
		// two sleeves raised to present the relic
		for (int32 s = -1; s <= 1; s += 2)
			F.Part(EShape::Drop, FVector(6, s * 9.f, 6), FVector(0.1f, 0.1f, 0.22f), Robe, FRotator(42, 0, 0), Body, EMat::Matte, false);
		// the floating votive orb it channels, bobbing on its own, inside a soft aura shell
		const int32 Orb = F.Group(FVector(12, 0, 48), R0, Torso);
		F.Anim(Orb, EAnim::Bob, 2.4f, 4.f);
		F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.19f), Mul(D.Color, 2.3f), R0, Orb, EMat::Glow, false);
		F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.32f), Alpha(Mul(D.Color, 1.5f), 0.35f), R0, Orb, EMat::Ghost, false);
		// a halo of light that turns slowly above the hood
		const int32 Halo = F.Group(FVector(-2, 0, 58), R0, Torso);
		F.Anim(Halo, EAnim::Spin, 1.1f, 1.f);
		F.Part(EShape::Torus, FVector::ZeroVector, FVector(0.34f, 0.34f, 0.08f), Mul(D.Color, 1.7f), FRotator(90, 0, 0), Halo, EMat::Glow, false);
		break;
	}
	case EEnemy::Siphon:
	{
		// a hunched leech with a funnel maw that drinks light: the amber-lit proboscis reaches forward
		// and a stolen-glow orb pulses behind a translucent abdomen, so the silhouette reads "it's taking your glow"
		const int32 Body = F.Group(FVector(-2, 0, 32), R0, Torso);
		F.Anim(Body, EAnim::Pitch, 1.1f, 2.4f);   // a slow feeding hunch
		const FLinearColor Hide = D.Color;
		// the bulbous translucent abdomen, segmented so it reads engorged
		F.Part(EShape::Sphere, FVector(-6, 0, 2), FVector(0.5f, 0.46f, 0.5f), Alpha(Mul(Hide, 1.25f), 0.7f), R0, Body, EMat::Ghost, false);
		for (int32 k = 0; k < 3; ++k)
			F.Part(EShape::Torus, FVector(-6.f + k * 4.f, 0, 2), FVector(0.4f - k * 0.05f, 0.4f - k * 0.05f, 0.08f), Mul(Hide, 0.8f), FRotator(90, 0, 0), Body, EMat::Matte, false);
		// the stolen-glow orb caught inside the abdomen, pulsing amber
		const int32 Store = F.Group(FVector(-6, 0, 34), R0, Torso);
		F.Anim(Store, EAnim::Bob, 1.4f, 5.f);
		F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.16f), Mul(D.ShellColor, 2.1f), R0, Store, EMat::Glow, false);
		F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.28f), Alpha(Mul(D.ShellColor, 1.4f), 0.3f), R0, Store, EMat::Ghost, false);
		// the forward funnel maw: a cone that flares open, rimmed and lit amber where it drinks
		F.Part(EShape::Cone, FVector(20, 0, 8), FVector(0.26f, 0.26f, 0.4f), Mul(Hide, 1.1f), FRotator(-90, 0, 0), Body, EMat::Gloss);
		F.Part(EShape::Torus, FVector(28, 0, 8), FVector(0.2f, 0.2f, 0.09f), Mul(D.ShellColor, 1.6f), FRotator(0, 0, 90), Body, EMat::Glow, false);
		F.Part(EShape::Sphere, FVector(26, 0, 8), FVector(0.12f), Mul(D.ShellColor, 1.9f), R0, Body, EMat::Glow, false);  // the drinking light at the maw
		// a pair of spindly braced legs so it hunches over the lane
		for (int32 s = -1; s <= 1; s += 2)
			F.Part(EShape::Drop, FVector(2, s * 11.f, -18), FVector(0.07f, 0.07f, 0.26f), Mul(Hide, 0.7f), FRotator(28, 0, 0), Body, EMat::Matte, false);
		// three amber motes caught in the draught, spiralling toward the maw
		const int32 Draw = F.Group(FVector(30, 0, 12), R0, Torso);
		F.Anim(Draw, EAnim::Spin, 1.4f, 2.f);
		for (int32 k = 0; k < 3; ++k)
		{
			const float Ang = FMath::DegreesToRadians(k * 120.f);
			F.Part(EShape::Sphere, FVector(FMath::Cos(Ang) * 9.f, FMath::Sin(Ang) * 9.f, 0), FVector(0.045f), Mul(D.ShellColor, 1.8f), R0, Draw, EMat::Glow, false);
		}
		break;
	}
	case EEnemy::Surge:
	{
		// a crouched ember-brute: a smoldering hunched body with a ridge of upright molten vents
		// down its back that glow hot, so even at rest the silhouette reads "coiled, about to erupt".
		// when it frenzies the whole piece flares bright (handled by the brightness/rate tell in the director).
		const int32 Body = F.Group(FVector(0, 0, 30), R0, Torso);
		F.Anim(Body, EAnim::Pitch, 1.6f, 3.2f);   // a tense, shallow heave like banked coals breathing
		const FLinearColor Hide = D.Color;
		const FLinearColor Molten = D.ShellColor;
		// the heavy low-slung torso, charred matte hide
		F.Part(EShape::Sphere, FVector(-2, 0, 0), FVector(0.56f, 0.52f, 0.46f), Hide, R0, Body, EMat::Matte);
		F.Part(EShape::Dome, FVector(6, 0, -4), FVector(0.4f, 0.42f, 0.34f), Mul(Hide, 0.85f), FRotator(12, 0, 0), Body, EMat::Matte, false);  // a jutting brow over the jaw
		// the dorsal ridge of molten vents - five glassy spines rising along the spine, hottest at the shoulders
		const int32 Ridge = F.Group(FVector(-4, 0, 14), R0, Torso);
		F.Anim(Ridge, EAnim::Bob, 0.8f, 3.6f);
		for (int32 k = 0; k < 5; ++k)
		{
			const float H = 0.3f - k * 0.035f;
			F.Part(EShape::Cone, FVector(-7.f + k * 4.5f, 0, k * 1.2f), FVector(0.1f, 0.1f, H), Mix(Molten, Hide, k * 0.12f), R0, Ridge, EMat::Gloss, false);
			F.Part(EShape::Sphere, FVector(-7.f + k * 4.5f, 0, 2 + k * 1.2f), FVector(0.05f), Mul(Molten, 2.0f), R0, Ridge, EMat::Glow, false);  // the glowing seam at each vent's base
		}
		// molten cracks glowing through the flanks - a translucent inner heat shell
		F.Part(EShape::Sphere, FVector(-2, 0, 0), FVector(0.5f, 0.46f, 0.4f), Alpha(Mul(Molten, 1.3f), 0.28f), R0, Body, EMat::Ghost, false);
		for (int32 s = -1; s <= 1; s += 2)
			F.Part(EShape::Torus, FVector(-1, s * 9.f, 1), FVector(0.22f, 0.22f, 0.05f), Mul(Molten, 1.7f), FRotator(0, 0, 90), Body, EMat::Glow, false);  // a ring vent on each flank
		// a blunt forward jaw split by a hot inner glow
		F.Part(EShape::Cone, FVector(16, 0, -6), FVector(0.22f, 0.26f, 0.3f), Mul(Hide, 0.9f), FRotator(-90, 0, 0), Body, EMat::Gloss);
		F.Part(EShape::Sphere, FVector(18, 0, -5), FVector(0.1f), Mul(Molten, 2.1f), R0, Body, EMat::Glow, false);
		// stocky braced forelegs - it crouches low, weight forward
		for (int32 s = -1; s <= 1; s += 2)
			F.Part(EShape::Drop, FVector(8, s * 10.f, -20), FVector(0.1f, 0.1f, 0.24f), Mul(Hide, 0.75f), FRotator(-22, 0, 0), Body, EMat::Matte, false);
		// a few embers lifting off the ridge on the heat, drifting and turning
		const int32 Heat = F.Group(FVector(-4, 0, 26), R0, Torso);
		F.Anim(Heat, EAnim::Spin, 1.2f, 1.6f);
		for (int32 k = 0; k < 3; ++k)
		{
			const float Ang = FMath::DegreesToRadians(k * 120.f);
			F.Part(EShape::Sphere, FVector(FMath::Cos(Ang) * 7.f, FMath::Sin(Ang) * 7.f, k * 2.f), FVector(0.04f), Mul(Molten, 1.9f), R0, Heat, EMat::Glow, false);
		}
		break;
	}
	case EEnemy::Warden:
	{
		// a broad convex pavise wall braced across the whole front, with a single cold vision-slit;
		// unlike the Doorguard's riveted tower, this one is wide and curved - it reads as a mobile
		// barricade. The slit glows cobalt so the player can see the one gap the shield cannot close.
		const FLinearColor Steel = D.ShellColor;
		// the hunkered sentinel behind the wall - braced low, both hands pressed to the shield's back
		F.Part(EShape::Dome, FVector(-6, 0, 40), FVector(0.3f, 0.34f, 0.26f), Mul(D.Color, 1.1f), FRotator(10, 0, 0), Torso, EMat::Matte, false);  // a helmed, bowed head
		for (int32 s = -1; s <= 1; s += 2)
			F.Part(EShape::Capsule, FVector(-18, s * 13.f, 30), FVector(0.07f, 0.07f, 0.2f), Mul(D.Color, 0.9f), FRotator(0, 0, s * 18.f), Torso, EMat::Matte, false);  // bracing arms reaching to the wall
		// the pavise itself, its own group so the depletion tell can hide the whole wall at once
		ShieldPart = F.Group(FVector(-33, 0, 22), FRotator(-6, 0, 0), Torso);
		F.Part(EShape::Dome, FVector(0, 0, 0), FVector(0.66f, 0.58f, 0.1f), Steel, FRotator(0, -90, 0), ShieldPart, EMat::Gloss);          // the broad convex face, bowed toward the lane
		F.Part(EShape::Tile, FVector(3, 0, 0), FVector(0.05f, 0.5f, 0.64f), Mul(Steel, 0.55f), R0, ShieldPart, EMat::Matte, false);         // dark inner backing
		F.Part(EShape::Cube, FVector(-4, 0, 1), FVector(0.015f, 0.46f, 0.07f), Mul(Steel, 1.25f), R0, ShieldPart, EMat::Gloss, false);      // a raised horizontal band
		F.Part(EShape::Cube, FVector(-4.5f, 0, 6), FVector(0.012f, 0.3f, 0.015f), FLinearColor(0.3f, 1.1f, 1.7f), R0, ShieldPart, EMat::Glow, false);  // the cold cobalt vision-slit
		for (int32 k = 0; k < 6; ++k)
		{
			const float Z = (k - 2.5f) * 15.f;
			F.Part(EShape::Sphere, FVector(-4.f, 26.f, Z), FVector(0.022f), Mul(Steel, 1.4f), R0, ShieldPart, EMat::Gloss, false);          // rivets down each flank edge
			F.Part(EShape::Sphere, FVector(-4.f, -26.f, Z), FVector(0.022f), Mul(Steel, 1.4f), R0, ShieldPart, EMat::Gloss, false);
		}
		break;
	}
	// ---- Phase 4 foes (p4c2): each keeps the shared Murk body and adds one silhouette that names its trick
	case EEnemy::Gleamhoarder:
	{
		// a hunched thief under a bulging sack slung over its back, a stolen gold gem glinting at the mouth
		const int32 Sack = F.Group(FVector(10, 0, 40), FRotator(-10, 0, 0), Torso);
		F.Anim(Sack, EAnim::Bob, 1.5f, 2.4f);
		F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.46f, 0.42f, 0.4f), Mix(Cloth2, FLinearColor(0.42f, 0.3f, 0.14f), 0.6f), R0, Sack, EMat::Matte);
		F.Part(EShape::Torus, FVector(-4, 0, 16), FVector(0.16f, 0.16f, 0.12f), FLinearColor(0.2f, 0.14f, 0.07f), R0, Sack, EMat::Matte, false);   // the cinched neck
		F.Part(EShape::Gem, FVector(-6, 0, 24), FVector(0.1f, 0.1f, 0.15f), Mul(D.ShellColor, 2.2f), FRotator(0, 0, 20), Sack, EMat::Glow, false);
		for (int32 k = 0; k < 3; ++k)
			F.Part(EShape::Sphere, FVector(-8.f + k * 6.f, (k - 1) * 9.f, 19.f), FVector(0.04f), Mul(D.ShellColor, 1.8f), R0, Sack, EMat::Glow, false);   // spilled glints
		F.Part(EShape::Capsule, FVector(-6, 12, 32), FVector(0.06f, 0.06f, 0.36f), Mul(Cloth, 0.7f), FRotator(0, 0, -40), Torso, EMat::Matte, false);   // the strap
		break;
	}
	case EEnemy::Veilshade:
	{
		// a hooded walker wrapped in a drifting translucent veil (the veil is what fades while it is cloaked)
		F.Part(EShape::Cone, FVector(-2, 0, 74), FVector(0.4f, 0.4f, 0.42f), Mul(D.Color, 1.2f), FRotator(-8, 0, 0), Torso, EMat::Matte, false);   // the peaked hood
		const int32 Veil = F.Group(FVector(0, 0, 30), R0, Torso);
		F.Anim(Veil, EAnim::Roll, 4.f, 0.8f);
		F.Part(EShape::Cone, FVector(0, 0, 0), FVector(0.72f, 0.72f, 0.95f), Alpha(Mul(D.ShellColor, 1.3f), 0.32f), R0, Veil, EMat::Ghost, false);
		for (int32 k = 0; k < 4; ++k)
		{
			const float Ang = FMath::DegreesToRadians(k * 90.f + 45.f);
			F.Part(EShape::Drop, FVector(FMath::Cos(Ang) * 20.f, FMath::Sin(Ang) * 20.f, -20.f), FVector(0.1f, 0.1f, 0.22f), Alpha(D.ShellColor, 0.28f), FRotator(180, 0, 0), Veil, EMat::Ghost, false);
		}
		for (int32 s = -1; s <= 1; s += 2)
			F.Part(EShape::Sphere, FVector(-20, s * 6.f, 70), FVector(0.05f), Mul(D.ShellColor, 2.4f), R0, Torso, EMat::Glow, false);   // pale eyes in the hood
		break;
	}
	case EEnemy::Ashwraith:
	{
		// a cinder spirit: a ring of ember shards orbiting the chest and a smoking crown of flakes
		const int32 Ring = F.Group(FVector(0, 0, 36), R0, Torso);
		F.Anim(Ring, EAnim::Spin, 90.f, 1.f);
		for (int32 k = 0; k < 6; ++k)
		{
			const float Ang = FMath::DegreesToRadians(k * 60.f);
			F.Part(EShape::Gem, FVector(FMath::Cos(Ang) * 26.f, FMath::Sin(Ang) * 26.f, (k % 2) * 6.f), FVector(0.05f, 0.05f, 0.12f), Mul(D.ShellColor, 2.f), FRotator(20, k * 60.f, 0), Ring, EMat::Glow, false);
		}
		F.Part(EShape::Sphere, FVector(-4, 0, 30), FVector(0.42f, 0.46f, 0.36f), Alpha(Mul(D.ShellColor, 1.2f), 0.25f), R0, Torso, EMat::Ghost, false);   // heat haze
		for (int32 k = 0; k < 4; ++k)
			F.Part(EShape::Cone, FVector(-2.f + (k % 2) * 4.f, (k - 1.5f) * 6.f, 78.f), FVector(0.04f, 0.04f, 0.12f), Mix(D.ShellColor, FLinearColor(0.15f, 0.12f, 0.1f), 0.4f), FRotator((k - 1.5f) * 10.f, 0, 0), Torso, EMat::Gloss, false);
		break;
	}
	case EEnemy::Skein:
	{
		// two thin bodies knotted together at the waist by a glowing thread - the one that slips lanes
		const int32 Twin = F.Group(FVector(6, 18, 4), R0, Torso);
		F.Anim(Twin, EAnim::Roll, 6.f, 1.3f, 1.2f);
		F.Part(EShape::Capsule, FVector(0, 0, 22), FVector(0.34f, 0.36f, 0.42f), Mul(Cloth, 1.1f), R0, Twin, EMat::Matte);
		F.Part(EShape::Sphere, FVector(0, 0, 50), FVector(0.3f), Skin, R0, Twin);
		F.Part(EShape::Sphere, FVector(-11, 0, 52), FVector(0.05f), EyeC, R0, Twin, EMat::Glow, false);
		const int32 Knot = F.Group(FVector(0, 9, 22), R0, Torso);
		F.Anim(Knot, EAnim::Spin, 120.f, 1.f);
		F.Part(EShape::Torus, FVector::ZeroVector, FVector(0.3f, 0.3f, 0.12f), Mul(D.ShellColor, 1.9f), FRotator(90, 0, 0), Knot, EMat::Glow, false);
		F.Part(EShape::Torus, FVector::ZeroVector, FVector(0.26f, 0.26f, 0.1f), Mul(D.ShellColor, 1.5f), FRotator(0, 0, 90), Knot, EMat::Glow, false);
		break;
	}
	case EEnemy::Gloamer:
	{
		// a lamplighter in reverse: a hooded walker holding up a dark lantern that drinks the light around it
		const int32 Lamp = F.Group(FVector(-14, 26, 76), R0, Torso);
		F.Anim(Lamp, EAnim::Roll, 8.f, 1.f);
		F.Part(EShape::Capsule, FVector(4, 0, -16), FVector(0.04f, 0.04f, 0.4f), FLinearColor(0.1f, 0.08f, 0.07f), R0, Lamp, EMat::Gloss, false);   // the pole
		const int32 Cage = F.Group(FVector(0, 0, 4), R0, Lamp);
		if (D.Armor > 0.f) ShellPart = Cage;
		F.Part(EShape::Cylinder, FVector::ZeroVector, FVector(0.18f, 0.18f, 0.22f), Alpha(Mul(D.ShellColor, 0.5f), 0.55f), R0, Cage, EMat::Ghost, false);
		F.Part(EShape::Cone, FVector(0, 0, 14), FVector(0.2f, 0.2f, 0.1f), FLinearColor(0.08f, 0.07f, 0.09f), R0, Cage, EMat::Gloss);
		F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.1f), FLinearColor(0.12f, 0.02f, 0.25f), R0, Cage, EMat::Glow, false);   // the black-violet flame
		F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.75f), Alpha(FLinearColor(0.05f, 0.02f, 0.1f), 0.25f), R0, Cage, EMat::Ghost, false);   // the pool of gloom it casts
		break;
	}
	case EEnemy::Stillcrust:
	{
		// a squat walker under a rock carapace; its jaw is a stone clamp that sets defenders still
		const int32 Crust = F.Group(FVector(4, 0, 46), FRotator(-12, 0, 0), Torso);
		if (D.Armor > 0.f) ShellPart = Crust;
		F.Part(EShape::RockB, FVector::ZeroVector, FVector(0.62f, 0.6f, 0.42f), D.ShellColor, R0, Crust, EMat::Matte);
		F.Part(EShape::RockB, FVector(-6, 14, 12), FVector(0.24f), Mul(D.ShellColor, 0.8f), FRotator(0, 40, 20), Crust, EMat::Matte, false);
		F.Part(EShape::RockB, FVector(-2, -15, 10), FVector(0.2f), Mul(D.ShellColor, 1.15f), FRotator(10, -30, 0), Crust, EMat::Matte, false);
		for (int32 k = 0; k < 3; ++k)
			F.Part(EShape::Cube, FVector(-20.f, (k - 1) * 6.f, -2.f), FVector(0.04f, 0.035f, 0.06f), Mul(D.ShellColor, 1.3f), R0, Torso, EMat::Gloss, false);   // stone teeth
		break;
	}
	case EEnemy::Broodmire:
	{
		// a wide brood sac carried on the back, with a hatch at the rear where the young climb out
		const int32 Sac = F.Group(FVector(14, 0, 36), R0, Torso);
		F.Anim(Sac, EAnim::Bob, 2.5f, 1.4f);
		F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.62f, 0.66f, 0.5f), Mul(D.ShellColor, 0.9f), R0, Sac, EMat::Gloss);
		F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.64f, 0.68f, 0.52f), Alpha(Mul(D.ShellColor, 1.4f), 0.3f), R0, Sac, EMat::Ghost, false);
		for (int32 k = 0; k < 4; ++k)
			F.Part(EShape::Sphere, FVector(4.f + (k % 2) * 8.f, (k - 1.5f) * 10.f, 6.f - (k % 2) * 8.f), FVector(0.1f), Mul(D.ShellColor, 1.7f), R0, Sac, EMat::Glow, false);   // eggs inside
		F.Part(EShape::Torus, FVector(30, 0, 4), FVector(0.22f, 0.22f, 0.1f), Mul(D.Color, 0.7f), FRotator(0, 0, 90), Sac, EMat::Matte, false);   // the rear hatch
		break;
	}
	case EEnemy::Murkbloat:
	{
		// swollen to bursting: a tight round belly with a pulsing core and vents that leak green
		const int32 Belly = F.Group(FVector(-6, 0, 26), R0, Torso);
		F.Anim(Belly, EAnim::Bob, 1.2f, 3.f);
		F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.72f, 0.76f, 0.66f), Mix(Skin, D.ShellColor, 0.5f), R0, Belly, EMat::Gloss);
		F.Part(EShape::Sphere, FVector(-8, 0, 2), FVector(0.3f), Mul(D.ShellColor, 2.2f), R0, Belly, EMat::Glow, false);   // the core
		F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.78f, 0.82f, 0.72f), Alpha(Mul(D.ShellColor, 1.2f), 0.22f), R0, Belly, EMat::Ghost, false);
		for (int32 k = 0; k < 5; ++k)
		{
			const float Ang = FMath::DegreesToRadians(k * 72.f);
			F.Part(EShape::Torus, FVector(FMath::Cos(Ang) * 30.f, FMath::Sin(Ang) * 32.f, 10.f), FVector(0.08f, 0.08f, 0.04f), Mul(D.ShellColor, 1.8f), FRotator(0, k * 72.f, 90), Belly, EMat::Glow, false);
		}
		break;
	}
	case EEnemy::Ebbrise:
	{
		// a tide-worn walker ringed by a rolling water rim at its feet - the pool it sinks into and rises from
		const int32 Tide = F.Group(FVector(0, 0, 6), R0, -1);
		F.Anim(Tide, EAnim::Spin, 50.f, 1.f);
		F.Part(EShape::Torus, FVector::ZeroVector, FVector(0.8f, 0.8f, 0.22f), Alpha(Mul(D.ShellColor, 1.4f), 0.55f), R0, Tide, EMat::Ghost, false);
		F.Part(EShape::Torus, FVector(0, 0, 4), FVector(0.6f, 0.6f, 0.14f), Mul(D.ShellColor, 1.6f), R0, Tide, EMat::Glow, false);
		for (int32 k = 0; k < 4; ++k)
		{
			const float Ang = FMath::DegreesToRadians(k * 90.f);
			F.Part(EShape::Drop, FVector(FMath::Cos(Ang) * 30.f, FMath::Sin(Ang) * 30.f, 10.f), FVector(0.06f, 0.06f, 0.12f), Alpha(D.ShellColor, 0.6f), R0, Tide, EMat::Ghost, false);
		}
		F.Part(EShape::Dome, FVector(0, 0, 50), FVector(0.46f, 0.5f, 0.2f), Mul(D.ShellColor, 0.8f), FRotator(0, 0, 0), Torso, EMat::Gloss, false);   // a shell-like mantle
		break;
	}
	case EEnemy::Gloomwright:
	{
		// the crowned wall: a tall regent behind a broad dark slab, a violet crown above, a robed mantle behind
		const FLinearColor Regal = D.ShellColor;
		ShellPart = F.Group(FVector(-2, 0, 74), R0, Torso);   // the crown (lost with its armor)
		F.Part(EShape::Torus, FVector::ZeroVector, FVector(0.34f, 0.34f, 0.14f), Mul(Regal, 1.2f), R0, ShellPart, EMat::Gloss);
		for (int32 k = 0; k < 5; ++k)
		{
			const float Ang = FMath::DegreesToRadians(k * 72.f);
			F.Part(EShape::Cone, FVector(FMath::Cos(Ang) * 15.f, FMath::Sin(Ang) * 15.f, 8.f), FVector(0.05f, 0.05f, 0.14f), Mul(Regal, 1.4f), R0, ShellPart, EMat::Gloss, false);
			F.Part(EShape::Sphere, FVector(FMath::Cos(Ang) * 15.f, FMath::Sin(Ang) * 15.f, 16.f), FVector(0.035f), Mul(Regal, 2.2f), R0, ShellPart, EMat::Glow, false);
		}
		F.Part(EShape::Cone, FVector(14, 0, 20), FVector(0.7f, 0.8f, 0.7f), Mul(D.Color, 1.3f), FRotator(-12, 0, 0), Torso, EMat::Matte, false);   // the mantle
		ShieldPart = F.Group(FVector(-34, 0, 24), R0, Torso);   // the slab wall (lost when its shield breaks)
		F.Part(EShape::Cube, FVector::ZeroVector, FVector(0.12f, 0.62f, 0.72f), Mul(D.Color, 1.6f), R0, ShieldPart, EMat::Gloss);
		F.Part(EShape::Cube, FVector(-6, 0, 0), FVector(0.02f, 0.5f, 0.6f), Mul(Regal, 0.7f), R0, ShieldPart, EMat::Matte, false);
		F.Part(EShape::Gem, FVector(-8, 0, 14), FVector(0.1f, 0.1f, 0.16f), Mul(Regal, 2.4f), R0, ShieldPart, EMat::Glow, false);   // the sigil
		for (int32 s = -1; s <= 1; s += 2)
			F.Part(EShape::Cube, FVector(-7, s * 26.f, 0), FVector(0.03f, 0.03f, 0.7f), Mul(Regal, 1.3f), R0, ShieldPart, EMat::Gloss, false);   // trim
		break;
	}
	case EEnemy::Slingwretch:
	{
		// a hunched lobber: a long sinew arm swung over the shoulder, a dripping clot cupped at its end
		const int32 Arm = F.Group(FVector(6, 14, 62), FRotator(-40, 0, 0), Torso);
		F.Anim(Arm, EAnim::Pitch, 28.f, 1.1f);
		F.Part(EShape::Capsule, FVector(0, 0, 18), FVector(0.06f, 0.06f, 0.42f), SkinD, R0, Arm, EMat::Matte);
		F.Part(EShape::Dome, FVector(0, 0, 40), FVector(0.16f, 0.16f, 0.1f), Cloth2, FRotator(180, 0, 0), Arm, EMat::Matte, false);   // the cup
		F.Part(EShape::Sphere, FVector(0, 0, 42), FVector(0.13f), Mul(D.ShellColor, 1.8f), R0, Arm, EMat::Glow, false);   // the clot
		F.Part(EShape::Drop, FVector(-3, 0, 34), FVector(0.04f, 0.04f, 0.08f), Alpha(D.ShellColor, 0.7f), FRotator(180, 0, 0), Arm, EMat::Ghost, false);
		for (int32 k = 0; k < 3; ++k)
			F.Part(EShape::Sphere, FVector(10.f, (k - 1) * 9.f, 30.f + (k % 2) * 6.f), FVector(0.08f), Mul(D.ShellColor, 1.1f), R0, Torso, EMat::Gloss, false);   // spare clots in a hip pouch
		break;
	}
	case EEnemy::Kitewing:
	{
		// a lean glider under a stretched membrane, a small murkling clinging to its back (the rider it lets go)
		const int32 Wing = F.Group(FVector(4, 0, 74), R0, Torso);
		F.Anim(Wing, EAnim::Roll, 7.f, 1.4f);
		for (int32 s = -1; s <= 1; s += 2)
		{
			F.Part(EShape::Tile, FVector(0, s * 26.f, 0), FVector(0.4f, 0.5f, 0.02f), Alpha(Mul(D.ShellColor, 1.2f), 0.75f), FRotator(0, 0, s * 12.f), Wing, EMat::Ghost, false);
			F.Part(EShape::Capsule, FVector(0, s * 26.f, 2), FVector(0.025f, 0.025f, 0.5f), Bone, FRotator(0, 0, 90), Wing, EMat::Gloss, false);   // the spar
		}
		F.Part(EShape::Cylinder, FVector(0, 0, -12), FVector(0.02f, 0.02f, 0.24f), Bone, R0, Wing, EMat::Gloss, false);   // the strut down to its shoulders
		ShieldPart = F.Group(FVector(16, 0, 46), FRotator(-10, 0, 0), Torso);   // the rider (hidden once dropped)
		F.Part(EShape::Capsule, FVector::ZeroVector, FVector(0.16f, 0.18f, 0.18f), Cloth, R0, ShieldPart);
		F.Part(EShape::Sphere, FVector(-2, 0, 14), FVector(0.18f), Skin, R0, ShieldPart);
		for (int32 s = -1; s <= 1; s += 2)
			F.Part(EShape::Sphere, FVector(-10, s * 4.f, 16), FVector(0.035f), EyeC, R0, ShieldPart, EMat::Glow, false);
		break;
	}
	case EEnemy::Rootgnaw:
	{
		// a low gnawer whose lower jaw is a tangle of woody roots, ringed with grinding teeth
		const int32 Jaw = F.Group(FVector(-18, 0, 48), FRotator(14, 0, 0), Torso);
		F.Anim(Jaw, EAnim::Pitch, 10.f, 4.f);
		F.Part(EShape::Dome, FVector::ZeroVector, FVector(0.3f, 0.34f, 0.16f), Mix(D.ShellColor, Cloth, 0.3f), FRotator(180, 0, 0), Jaw, EMat::Matte);
		for (int32 k = 0; k < 5; ++k)
			F.Part(EShape::Cone, FVector(-8.f, (k - 2) * 6.f, 4.f), FVector(0.035f, 0.035f, 0.08f), Bone, R0, Jaw, EMat::Gloss, false);   // the grinding teeth
		for (int32 k = 0; k < 4; ++k)
			F.Part(EShape::Tube, FVector(2.f, (k - 1.5f) * 8.f, -10.f - (k % 2) * 4.f), FVector(0.03f, 0.03f, 0.22f), Mul(D.ShellColor, 0.8f), FRotator((k - 1.5f) * 14.f, 0, 20), Jaw, EMat::Matte, false);   // root tendrils
		F.Part(EShape::Ring, FVector(-6, 0, 0), FVector(0.22f, 0.22f, 0.3f), Alpha(Mul(D.ShellColor, 1.6f), 0.4f), FRotator(90, 0, 0), Jaw, EMat::Glow, false);   // the seal it leaves behind
		break;
	}
	case EEnemy::Brinecrawler:
	{
		// a flat crab-like crawler with a barnacled back, riding a low rim of brine
		const int32 Back = F.Group(FVector(4, 0, 44), FRotator(-8, 0, 0), Torso);
		F.Part(EShape::Dome, FVector::ZeroVector, FVector(0.6f, 0.62f, 0.26f), D.ShellColor, R0, Back, EMat::Gloss);
		for (int32 k = 0; k < 6; ++k)
		{
			const float Ang = FMath::DegreesToRadians(k * 60.f + 15.f);
			F.Part(EShape::Cone, FVector(FMath::Cos(Ang) * 18.f, FMath::Sin(Ang) * 18.f, 10.f), FVector(0.06f, 0.06f, 0.06f), Mix(D.ShellColor, Bone, 0.6f), R0, Back, EMat::Matte, false);   // barnacles
		}
		for (int32 s = -1; s <= 1; s += 2)
			F.Part(EShape::Horn, FVector(-24, s * 18.f, 0), FVector(0.1f), Mul(D.ShellColor, 1.3f), FRotator(0, 180, s * 30.f), Back, EMat::Gloss, false);   // the claws that hole a raft
		const int32 Rim = F.Group(FVector(0, 0, 6), R0, -1);
		F.Anim(Rim, EAnim::Spin, 40.f, 1.f);
		F.Part(EShape::Torus, FVector::ZeroVector, FVector(0.72f, 0.72f, 0.16f), Alpha(Mul(D.ShellColor, 1.3f), 0.5f), R0, Rim, EMat::Ghost, false);
		break;
	}
	case EEnemy::Hollowsun:
	{
		// world boss: a hunched bearer under a great dim sun-disc, a dark moon-disc sliding across its face
		const int32 Disc = F.Group(FVector(-4, 0, 96), FRotator(0, 0, 0), Torso);
		F.Anim(Disc, EAnim::Roll, 5.f, 0.3f);
		F.Part(EShape::Cylinder, FVector::ZeroVector, FVector(0.62f, 0.62f, 0.04f), Mul(D.Color, 1.6f), FRotator(0, 0, 90), Disc, EMat::Glow, false);   // the sun-disc
		F.Part(EShape::Cylinder, FVector(-3, 10, 4), FVector(0.5f, 0.5f, 0.05f), Mul(D.ShellColor, 0.35f), FRotator(0, 0, 90), Disc, EMat::Matte, false);   // the eclipsing moon
		F.Part(EShape::Torus, FVector::ZeroVector, FVector(0.72f, 0.72f, 0.1f), Alpha(Mul(D.Color, 1.4f), 0.5f), FRotator(0, 0, 90), Disc, EMat::Ghost, false);   // the corona
		for (int32 s = -1; s <= 1; s += 2)
			F.Part(EShape::Capsule, FVector(0, s * 22.f, 62), FVector(0.06f, 0.06f, 0.4f), Mix(Bone, D.ShellColor, 0.4f), FRotator(0, 0, s * -20.f), Torso, EMat::Gloss, false);   // the bearing arms
		break;
	}
	case EEnemy::Lanternwyrm:
	{
		// world boss: a long segmented wyrm that coils upward, a caged lantern hung from its jaw
		const int32 Coil = F.Group(FVector(0, 0, 30), R0, Torso);
		F.Anim(Coil, EAnim::Yaw, 8.f, 0.6f);
		for (int32 k = 0; k < 5; ++k)
			F.Part(EShape::Sphere, FVector(8.f + k * 7.f, FMath::Sin(k * 1.3f) * 14.f, k * 9.f), FVector(0.26f - k * 0.025f), Mix(D.ShellColor, Cloth, k * 0.1f), R0, Coil, EMat::Gloss, false);   // the body segments
		const int32 Lamp = F.Group(FVector(-26, 0, 70), R0, Torso);
		F.Anim(Lamp, EAnim::Pitch, 12.f, 1.2f);
		F.Part(EShape::Cylinder, FVector(0, 0, -12), FVector(0.01f, 0.01f, 0.14f), Bone, R0, Lamp, EMat::Gloss, false);   // the chain
		F.Part(EShape::Gem, FVector(0, 0, -26), FVector(0.14f), Mul(D.Color, 1.9f), R0, Lamp, EMat::Glow, false);   // the flame
		F.Part(EShape::Tube, FVector(0, 0, -26), FVector(0.16f, 0.16f, 0.2f), Alpha(Bone, 0.7f), R0, Lamp, EMat::Ghost, false);   // the cage
		for (int32 s = -1; s <= 1; s += 2)
			F.Part(EShape::Horn, FVector(-4, s * 10.f, 86), FVector(0.08f), Bone, FRotator(0, 0, s * 25.f), Torso, EMat::Gloss, false);
		break;
	}
	case EEnemy::Greyshroud:
	{
		// world boss: a towering veiled mass, layered grey drapes that trail mist, two pale eyes deep inside
		const int32 Veil = F.Group(FVector(0, 0, 50), R0, Torso);
		F.Anim(Veil, EAnim::Bob, 4.f, 0.5f);
		for (int32 k = 0; k < 3; ++k)
			F.Part(EShape::Dome, FVector(0, 0, k * 18.f), FVector(0.62f - k * 0.14f, 0.62f - k * 0.14f, 0.5f), Alpha(Mul(D.ShellColor, 1.f + k * 0.15f), 0.65f), R0, Veil, EMat::Ghost, false);   // the drapes
		for (int32 s = -1; s <= 1; s += 2)
			F.Part(EShape::Sphere, FVector(-22, s * 8.f, 46), FVector(0.05f), EyeC, R0, Veil, EMat::Glow, false);
		const int32 Mist = F.Group(FVector(0, 0, 8), R0, -1);
		F.Anim(Mist, EAnim::Spin, 20.f, 1.f);
		for (int32 k = 0; k < 4; ++k)
		{
			const float Ang = FMath::DegreesToRadians(k * 90.f);
			F.Part(EShape::Drop, FVector(FMath::Cos(Ang) * 30.f, FMath::Sin(Ang) * 30.f, 0.f), FVector(0.12f, 0.12f, 0.08f), Alpha(Mul(D.ShellColor, 1.4f), 0.35f), FRotator(90, 0, 0), Mist, EMat::Ghost, false);   // trailing mist
		}
		break;
	}
	case EEnemy::Slagmite:
	{
		// a squat slag-eater: a cracked cinder hump over glowing seams, a bellows throat that drinks vent heat
		const int32 Hump = F.Group(FVector(4, 0, 50), FRotator(-6, 0, 0), Torso);
		F.Part(EShape::RockB, FVector::ZeroVector, FVector(0.5f, 0.52f, 0.36f), Mul(D.ShellColor, 0.7f), FRotator(0, 30, 0), Hump, EMat::Matte);
		for (int32 k = 0; k < 4; ++k)
			F.Part(EShape::Cube, FVector((k - 1.5f) * 9.f, (k % 2 ? 6.f : -6.f), 16.f), FVector(0.18f, 0.02f, 0.02f), Mul(D.Color, 2.f), FRotator(0, 40.f * k, 0), Hump, EMat::Glow, false);   // the glowing seams
		const int32 Throat = F.Group(FVector(-20, 0, 44), R0, Torso);
		F.Anim(Throat, EAnim::Pulse, 0.12f, 1.5f);
		F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.16f, 0.2f, 0.14f), Mul(D.Color, 1.5f), R0, Throat, EMat::Glow, false);   // the bellows throat
		break;
	}
	case EEnemy::Gulfskipper:
	{
		// a long-legged strider on stilt shins, a skimming fin down its back for crossing open water
		for (int32 s = -1; s <= 1; s += 2)
			F.Part(EShape::Capsule, FVector(0, s * 12.f, 22), FVector(0.03f, 0.03f, 0.5f), Bone, FRotator(0, 0, s * 12.f), Torso, EMat::Gloss, false);   // the stilts
		const int32 Fin = F.Group(FVector(8, 0, 78), R0, Torso);
		F.Anim(Fin, EAnim::Roll, 9.f, 2.f);
		F.Part(EShape::Leaf, FVector::ZeroVector, FVector(0.3f, 0.06f, 0.4f), Alpha(Mul(D.ShellColor, 1.3f), 0.8f), FRotator(-20, 0, 0), Fin, EMat::Gloss, false);
		F.Part(EShape::Torus, FVector(0, 0, -70), FVector(0.4f, 0.4f, 0.1f), Alpha(Mul(D.ShellColor, 1.5f), 0.35f), R0, Fin, EMat::Ghost, false);   // spray at its feet
		break;
	}
	case EEnemy::Scoriarch:
	{
		// world boss: a hulking furnace-bearer, a crown of cinder spires over a molten heart behind a grate
		const int32 Crown = F.Group(FVector(0, 0, 98), R0, Torso);
		F.Anim(Crown, EAnim::Yaw, 6.f, 0.4f);
		for (int32 k = 0; k < 5; ++k)
		{
			const float Ang = FMath::DegreesToRadians(k * 72.f);
			F.Part(EShape::Cone, FVector(FMath::Cos(Ang) * 16.f, FMath::Sin(Ang) * 16.f, 0.f), FVector(0.08f, 0.08f, 0.26f), Mul(D.ShellColor, 0.6f), R0, Crown, EMat::Matte, false);   // the cinder spires
			F.Part(EShape::Sphere, FVector(FMath::Cos(Ang) * 16.f, FMath::Sin(Ang) * 16.f, 14.f), FVector(0.04f), Mul(D.Color, 2.2f), R0, Crown, EMat::Glow, false);
		}
		const int32 Heart = F.Group(FVector(-22, 0, 60), R0, Torso);
		F.Anim(Heart, EAnim::Pulse, 0.1f, 1.1f);
		F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.24f), Mul(D.Color, 1.9f), R0, Heart, EMat::Glow, false);   // the molten heart
		for (int32 k = -1; k <= 1; ++k)
			F.Part(EShape::Cube, FVector(-10, k * 8.f, 0), FVector(0.02f, 0.02f, 0.5f), Mul(D.ShellColor, 0.5f), R0, Heart, EMat::Gloss, false);   // the grate
		break;
	}
	case EEnemy::Spanbreaker:
	{
		// world boss: a barnacled colossus hauling a broken arch-stone on its back, sea spray wheeling round it
		const int32 Arch = F.Group(FVector(10, 0, 92), FRotator(0, 0, 0), Torso);
		F.Anim(Arch, EAnim::Roll, 4.f, 0.5f);
		F.Part(EShape::Torus, FVector::ZeroVector, FVector(0.6f, 0.6f, 0.3f), Mix(Bone, D.ShellColor, 0.5f), FRotator(90, 0, 0), Arch, EMat::Matte, false);   // the broken arch
		F.Part(EShape::Cube, FVector(0, 0, -30), FVector(0.3f, 0.7f, 0.12f), Mul(D.ShellColor, 0.8f), R0, Arch, EMat::Matte, false);   // its keystone slab
		for (int32 k = 0; k < 5; ++k)
			F.Part(EShape::Cone, FVector(-8.f + k * 4.f, (k - 2) * 12.f, -22.f), FVector(0.05f), Mix(D.ShellColor, Bone, 0.6f), R0, Arch, EMat::Matte, false);   // barnacles
		const int32 Spray = F.Group(FVector(0, 0, 10), R0, -1);
		F.Anim(Spray, EAnim::Spin, 25.f, 1.f);
		for (int32 k = 0; k < 4; ++k)
		{
			const float Ang = FMath::DegreesToRadians(k * 90.f + 45.f);
			F.Part(EShape::Drop, FVector(FMath::Cos(Ang) * 34.f, FMath::Sin(Ang) * 34.f, 0.f), FVector(0.1f, 0.1f, 0.07f), Alpha(Mul(D.Color, 1.4f), 0.4f), FRotator(90, 0, 0), Spray, EMat::Ghost, false);
		}
		break;
	}
	case EEnemy::Braidwalker:
	{
		// a lean weaver wound in two twisted cords that keep rolling, a loose cord end trailing behind it
		for (int32 s = -1; s <= 1; s += 2)
		{
			const int32 Cord = F.Group(FVector(0, s * 7.f, 48), FRotator(0, 0, s * 18.f), Torso);
			F.Anim(Cord, EAnim::Roll, 14.f, 1.6f);
			for (int32 k = 0; k < 4; ++k)
				F.Part(EShape::Torus, FVector(0, 0, (k - 1.5f) * 11.f), FVector(0.22f, 0.22f, 0.06f), Mul(k % 2 ? D.Color : D.ShellColor, 1.3f), FRotator(0, 45.f * k, 0), Cord, EMat::Gloss, false);
		}
		F.Part(EShape::Capsule, FVector(20, 0, 30), FVector(0.03f, 0.03f, 0.3f), Mul(D.Color, 1.6f), FRotator(-55, 0, 0), Torso, EMat::Glow, false);   // the trailing cord end
		break;
	}
	case EEnemy::KeepsideDelver:
	{
		// a hunched digger: a broad scoop claw out front and an amber brow lamp for the dark under the keep
		const int32 Claw = F.Group(FVector(-18, 0, 30), FRotator(20, 0, 0), Torso);
		F.Anim(Claw, EAnim::Bob, 4.f, 2.2f);
		F.Part(EShape::Dome, FVector::ZeroVector, FVector(0.26f, 0.3f, 0.1f), Mul(D.ShellColor, 0.8f), FRotator(90, 0, 0), Claw, EMat::Matte, false);   // the scoop
		for (int32 k = -1; k <= 1; ++k)
			F.Part(EShape::Cone, FVector(-10, k * 9.f, -4), FVector(0.05f, 0.05f, 0.12f), Bone, FRotator(90, 0, 0), Claw, EMat::Matte, false);   // its digging tines
		const int32 Lamp = F.Group(FVector(-14, 0, 70), R0, Torso);
		F.Anim(Lamp, EAnim::Pulse, 0.15f, 1.2f);
		F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.09f), Mul(D.Color, 2.2f), R0, Lamp, EMat::Glow, false);   // the brow lamp
		F.Part(EShape::RockB, FVector(10, 0, 12), FVector(0.3f, 0.34f, 0.12f), Mul(D.ShellColor, 0.55f), FRotator(0, 20, 0), Torso, EMat::Matte, false);   // clods of spoil on its heels
		break;
	}
	case EEnemy::Ferrier:
	{
		// a long-armed porter with an empty cradle slung on its back, ready to carry a defender off its tile
		for (int32 s = -1; s <= 1; s += 2)
		{
			const int32 Arm = F.Group(FVector(-6, s * 18.f, 56), FRotator(-30, 0, s * 10.f), Torso);
			F.Anim(Arm, EAnim::Yaw, 10.f, 1.4f);
			F.Part(EShape::Capsule, FVector(-14, 0, -10), FVector(0.04f, 0.04f, 0.4f), Mul(D.ShellColor, 1.1f), FRotator(-60, 0, 0), Arm, EMat::Matte, false);   // the long arm
			F.Part(EShape::Sphere, FVector(-30, 0, -26), FVector(0.07f), Mul(D.Color, 1.4f), R0, Arm, EMat::Gloss, false);   // its grabbing hand
		}
		const int32 Cradle = F.Group(FVector(18, 0, 62), R0, Torso);
		F.Anim(Cradle, EAnim::Roll, 5.f, 1.1f);
		F.Part(EShape::Torus, FVector::ZeroVector, FVector(0.3f, 0.3f, 0.12f), Mix(Bone, D.ShellColor, 0.4f), FRotator(0, 0, 0), Cradle, EMat::Matte, false);   // the cradle rim
		F.Part(EShape::Dome, FVector(0, 0, -4), FVector(0.26f, 0.26f, 0.1f), Alpha(Mul(D.Color, 1.2f), 0.6f), FRotator(180, 0, 0), Cradle, EMat::Ghost, false);   // its sling
		break;
	}
	case EEnemy::Unweaver:
	{
		// a hunched picker trailing loose gold threads, two hooked fingers held up to pull a fusion apart
		for (int32 s = -1; s <= 1; s += 2)
		{
			const int32 Hook = F.Group(FVector(22, s * 14.f, 58), FRotator(-20, 0, s * 12.f), Torso);
			F.Anim(Hook, EAnim::Roll, 12.f, 2.2f);
			F.Part(EShape::Capsule, FVector(8, 0, 6), FVector(0.03f, 0.03f, 0.22f), Mul(D.Color, 1.6f), FRotator(-50, 0, 0), Hook, EMat::Matte, false);   // the hooked finger
			F.Part(EShape::Cone, FVector(16, 0, 14), FVector(0.04f, 0.04f, 0.08f), Mix(Bone, D.ShellColor, 0.3f), FRotator(-120, 0, 0), Hook, EMat::Gloss, false);   // its hook tip
		}
		const int32 Threads = F.Group(FVector(-14, 0, 64), R0, Torso);
		F.Anim(Threads, EAnim::Spin, 40.f, 1.f);
		for (int32 k = 0; k < 3; ++k)
			F.Part(EShape::Torus, FVector(0, 0, k * 8.f), FVector(0.22f - 0.04f * k, 0.22f - 0.04f * k, 0.05f), Mul(D.ShellColor, 1.1f), FRotator(12.f * k, 30.f * k, 0), Threads, EMat::Glow, false);   // the loose threads
		break;
	}
	case EEnemy::Facetleech:
	{
		// a low, soft body with a sucker mouth and an empty socket on its back that lights with the tier it takes
		const int32 Mouth = F.Group(FVector(26, 0, 36), FRotator(0, 0, 0), Torso);
		F.Anim(Mouth, EAnim::Pulse, 0.12f, 2.4f);
		F.Part(EShape::Dome, FVector::ZeroVector, FVector(0.2f, 0.2f, 0.14f), Mul(D.Color, 1.5f), FRotator(-90, 0, 0), Mouth, EMat::Gloss, false);   // the sucker mouth
		F.Part(EShape::Torus, FVector(6, 0, 0), FVector(0.16f, 0.16f, 0.05f), Mix(Bone, D.ShellColor, 0.5f), FRotator(90, 0, 0), Mouth, EMat::Matte, false);   // its lip
		const int32 Socket = F.Group(FVector(-6, 0, 74), R0, Torso);
		F.Anim(Socket, EAnim::Pulse, 0.2f, 1.2f);
		F.Part(EShape::Torus, FVector::ZeroVector, FVector(0.16f, 0.16f, 0.06f), Mul(D.Color, 1.3f), R0, Socket, EMat::Matte, false);   // the empty socket
		F.Part(EShape::Gem, FVector(0, 0, 6), FVector(0.1f), Alpha(D.ShellColor, 0.55f), R0, Socket, EMat::Ghost, false);   // the faceted ghost it fills
		break;
	}
	case EEnemy::Shuntcaller:
	{
		// a caller with twin swept horns and a ring held up before it, the call it sends across the lanes
		for (int32 s = -1; s <= 1; s += 2)
		{
			const int32 Horn = F.Group(FVector(4, s * 12.f, 84), FRotator(0, 0, s * 35.f), Torso);
			F.Anim(Horn, EAnim::Yaw, 8.f, 1.6f);
			F.Part(EShape::Cone, FVector(0, 0, 12), FVector(0.06f, 0.06f, 0.22f), Mix(Bone, D.ShellColor, 0.4f), R0, Horn, EMat::Gloss, false);   // a swept horn
		}
		const int32 Call = F.Group(FVector(28, 0, 60), FRotator(0, 0, 0), Torso);
		F.Anim(Call, EAnim::Spin, 60.f, 1.f);
		F.Part(EShape::Torus, FVector::ZeroVector, FVector(0.24f, 0.24f, 0.06f), Mul(D.ShellColor, 1.2f), FRotator(90, 0, 0), Call, EMat::Glow, false);   // the calling ring
		F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.06f), Alpha(Mul(D.ShellColor, 1.4f), 0.6f), R0, Call, EMat::Ghost, false);   // its core
		break;
	}
	default:
		P->Tags.Add(EnemyArtDefaultTag);   // no hand-built case: the plain murkling body only
		break;
	}

	P->SetBaseScale(FVector(D.Scale));
	return P;
}

const FName APrismDirector::EnemyArtDefaultTag(TEXT("art.default"));

bool APrismDirector::EnemyHasArtCase(EEnemy T)
{
	// build the foe's real piece far off the board and check BuildEnemyPiece took a hand-built case
	// (p4_enemies_registered reads this)
	int32 ShellPart = -1, ShieldPart = -1;
	APrismPiece* P = BuildEnemyPiece(T, FVector(0.f, -30000.f, -30000.f), ShellPart, ShieldPart);
	if (!P) return false;
	const bool bOwn = !P->Tags.Contains(EnemyArtDefaultTag);
	P->Destroy();
	return bOwn;
}

// =====================================================================================
// bolts and motes
// =====================================================================================

APrismPiece* APrismDirector::BuildBoltPiece(const FUnitDef& D, const FVector& At)
{
	using namespace PrismArtLocal;
	APrismPiece* P = NewPiece(At);
	if (!P) return nullptr;
	FArt F(P, Assets);
	if (D.bLobbed)
	{
		const int32 Spin = F.Group(FVector::ZeroVector, FRotator(30, 0, 0));
		F.Anim(Spin, EAnim::Spin, 360.f, 1.f);
		if (D.SlowSec > 0.f)
		{
			F.Part(EShape::Gem, FVector::ZeroVector, FVector(0.16f, 0.16f, 0.26f), Alpha(FLinearColor(0.8f, 0.95f, 1.f), 0.8f), FRotator(0, 0, 70), Spin, EMat::Ghost, false);
			F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.09f), FLinearColor(0.5f, 1.2f, 2.2f), R0, Spin, EMat::Glow, false);
		}
		else if (D.Color.R > 0.8f)
		{
			F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.17f), FLinearColor(2.4f, 0.75f, 0.12f), R0, Spin, EMat::Glow, false);
			F.Part(EShape::RockB, FVector::ZeroVector, FVector(0.16f), FLinearColor(0.2f, 0.08f, 0.05f), R0, Spin, EMat::Matte, true);
			F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.3f), Alpha(FLinearColor(1.f, 0.4f, 0.1f), 0.3f), R0, -1, EMat::Ghost, false);
		}
		else
		{
			const bool bBig = D.SplashRadius > 0.f || D.LobBounces > 0 || D.BoltDamage > 60.f;
			F.Part(bBig ? EShape::RockC : EShape::RockB, FVector::ZeroVector, FVector(bBig ? 0.22f : 0.15f), FLinearColor(0.45f, 0.43f, 0.4f), R0, Spin);
			if (bBig) F.Part(EShape::Bush, FVector(0, 0, 8), FVector(0.07f), Moss, R0, Spin, EMat::Matte, false);
		}
		return P;
	}

	FLinearColor C = Mul(D.Color, 1.6f);
	if (D.SlowSec > 0.f) C = FLinearColor(0.55f, 1.1f, 2.f);
	else if (D.Color.R > 0.8f && D.Color.B < 0.3f) C = FLinearColor(2.4f, 0.9f, 0.15f);
	else if (D.SplashRadius > 0.f) C = FLinearColor(1.3f, 0.6f, 2.4f);
	F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.15f), C, R0, -1, EMat::Glow, false);
	F.Part(EShape::Sphere, FVector(1, 0, 1), FVector(0.06f), FLinearColor(2.5f, 2.5f, 2.5f), R0, -1, EMat::Glow, false);
	F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.25f), Alpha(C, 0.3f), R0, -1, EMat::Ghost, false);
	F.Part(EShape::Drop, FVector(-13, 0, 0), FVector(0.1f, 0.1f, 0.22f), Alpha(C, 0.4f), FRotator(90, 0, 0), -1, EMat::Ghost, false);
	if (D.SlowSec > 0.f)
		for (int32 k = 0; k < 3; ++k)
			F.Part(EShape::Gem, FVector::ZeroVector, FVector(0.03f, 0.03f, 0.1f), Alpha(White, 0.8f), FRotator(0, 0, k * 60.f), -1, EMat::Ghost, false);
	return P;
}

APrismPiece* APrismDirector::BuildMotePiece(const FVector& At, int32 Value)
{
	using namespace PrismArtLocal;
	APrismPiece* P = NewPiece(At);
	if (!P) return nullptr;
	FArt F(P, Assets);
	const float S = FMath::Sqrt(FMath::Max(1, Value) / 25.f);
	const FLinearColor Gold(2.4f, 1.7f, 0.35f);
	const int32 Face = F.Group(FVector::ZeroVector, FRotator(0, 0, 34));
	const int32 Spin = F.Group(FVector::ZeroVector, R0, Face);
	F.Anim(Spin, EAnim::Spin, 50.f, 1.f);
	F.Part(EShape::Bloom8, FVector(0, 0, -2), FVector(0.62f * S), Mul(Gold, 0.7f), R0, Spin, EMat::Glow, false);
	const int32 Core = F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.2f * S), Gold, R0, -1, EMat::Glow, false);
	F.AnimPart(Core, EAnim::Pulse, 0.1f, 1.4f);
	F.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.4f * S), Alpha(FLinearColor(1.f, 0.8f, 0.3f), 0.28f), R0, -1, EMat::Ghost, false);
	F.Part(EShape::Ring, FVector::ZeroVector, FVector(0.5f * S, 0.5f * S, 0.8f), FLinearColor(1.8f, 1.4f, 0.4f), R0, Face, EMat::Glow, false);
	return P;
}

// =====================================================================================
// the garden
// =====================================================================================

void APrismDirector::BuildWorld()
{
	using namespace PrismArtLocal;
	using namespace PrismConst;
	UWorld* W = GetWorld();
	if (!W) return;
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// the empty map's own brush geometry is not wanted
	for (ULevel* L : W->GetLevels())
		if (L)
			for (UModelComponent* MC : L->ModelComponents)
				if (MC) { MC->SetVisibility(false); MC->SetHiddenInGame(true); }

	// ---- lights: one physical sun in a real sky, the sky lighting everything else, Lumen bouncing it.
	// Values are tuned for the manual exposure below (see app/README.md "Look").
	if (ADirectionalLight* Key = W->SpawnActor<ADirectionalLight>(ADirectionalLight::StaticClass(), FTransform(FRotator(-42.f, -48.f, 0.f), FVector(0, 0, 800)), SP))
	{
		UDirectionalLightComponent* L = Cast<UDirectionalLightComponent>(Key->GetLightComponent());
		L->SetMobility(EComponentMobility::Movable);
		L->SetIntensity(SunLux);
		L->SetLightColor(FLinearColor(1.0f, 0.93f, 0.84f));
		L->SetAtmosphereSunLight(true);
		L->SetLightSourceAngle(1.6f);          // slightly soft shadow edges
		L->SetDynamicShadowDistanceMovableLight(4000.f);
		L->SetDynamicShadowCascades(4);
		L->SetShadowAmount(1.f);
		L->ContactShadowLength = 0.04f;           // crisp grounding under every piece
		L->bCastVolumetricShadow = true;
		L->SetVolumetricScatteringIntensity(1.2f);
		L->MarkRenderStateDirty();
	}
	// a weak cool rim from behind keeps silhouettes readable against the meadow
	if (ADirectionalLight* RimL = W->SpawnActor<ADirectionalLight>(ADirectionalLight::StaticClass(), FTransform(FRotator(-18.f, 200.f, 0.f), FVector(0, 0, 800)), SP))
	{
		RimL->GetLightComponent()->SetMobility(EComponentMobility::Movable);
		RimL->GetLightComponent()->SetIntensity(SunLux * 0.18f);
		RimL->GetLightComponent()->SetLightColor(FLinearColor(0.7f, 0.72f, 1.0f));
		RimL->GetLightComponent()->SetCastShadows(false);
		RimL->GetLightComponent()->SetVolumetricScatteringIntensity(0.f);
		RimL->GetLightComponent()->SetSpecularScale(0.6f);
	}
	if (ASkyAtmosphere* Sky = W->SpawnActor<ASkyAtmosphere>(ASkyAtmosphere::StaticClass(), FTransform::Identity, SP))
	{
		USkyAtmosphereComponent* SA = Sky->GetComponent();
		SA->SetMobility(EComponentMobility::Movable);
		SA->SetRayleighScatteringScale(0.0331f);
		SA->SetMultiScatteringFactor(1.f);
		SA->SetSkyLuminanceFactor(FLinearColor(1.f, 1.f, 1.f));
		SA->SetAerialPespectiveViewDistanceScale(1.f);
	}
	if (ASkyLight* SkyL = W->SpawnActor<ASkyLight>(ASkyLight::StaticClass(), FTransform(FVector(0, 0, 600)), SP))
	{
		USkyLightComponent* SL = SkyL->GetLightComponent();
		SL->SetMobility(EComponentMobility::Movable);
		SL->SourceType = ESkyLightSourceType::SLS_CapturedScene;
		SL->bRealTimeCapture = true;
		SL->SetIntensity(1.15f);
		SL->SetLightColor(FLinearColor(0.96f, 1.f, 1.04f));
		SL->SetLowerHemisphereColor(FLinearColor(0.06f, 0.09f, 0.04f));
		SL->bLowerHemisphereIsBlack = false;
		SL->SetCastShadows(true);
		SL->MarkRenderStateDirty();
		SL->RecaptureSky();
	}
	if (APostProcessVolume* PPV = W->SpawnActor<APostProcessVolume>(APostProcessVolume::StaticClass(), FTransform::Identity, SP))
	{
		PPV->bUnbound = true;
		ApplyLook(PPV->Settings);
		LookVolume = PPV;   // the graphics setting lowers its Lumen quality on Medium and Low
	}
	if (AExponentialHeightFog* Fog = W->SpawnActor<AExponentialHeightFog>(AExponentialHeightFog::StaticClass(), FTransform(FVector(0, 0, -200)), SP))
	{
		UExponentialHeightFogComponent* FC = Fog->GetComponent();
		FC->SetFogDensity(0.0035f);
		FC->SetFogHeightFalloff(0.012f);
		FC->SetFogInscatteringColor(FLinearColor(0.32f, 0.42f, 0.58f));
		FC->SetFogMaxOpacity(0.55f);
		FC->SetStartDistance(1100.f);
		// light shafts and glow around crystals and wisps
		FC->SetVolumetricFog(true);
		FC->SetVolumetricFogScatteringDistribution(0.55f);
		FC->SetVolumetricFogAlbedo(FColor(240, 244, 255));
		FC->SetVolumetricFogExtinctionScale(0.6f);
		FC->SetVolumetricFogDistance(5000.f);
	}

	// ---- camera: fixed, looking down at the board from the front
	const FVector Target(400.f, 297.f, 0.f);
	const float Dist = 1480.f;
	const float PitchRad = FMath::DegreesToRadians(-CameraPitch);
	const FVector CamLoc = Target + FVector(0.f, FMath::Cos(PitchRad) * Dist, FMath::Sin(PitchRad) * Dist);
	Camera = W->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform(FRotator(CameraPitch, -90.f, 0.f), CamLoc), SP);
	if (Camera)
	{
		Camera->GetCameraComponent()->SetFieldOfView(CameraFov);
		Camera->GetCameraComponent()->bConstrainAspectRatio = false;
	}

	// the width-dependent board (meadow, surroundings, murk zone, keep) lives in BuildField so a
	// mode change can re-lay it at the chosen width; the pylons below are width-independent and stay here
	BuildField();

	// ---- ward pylons, one per lane
	for (int32 r = 0; r < Rows; ++r)
	{
		APrismPiece* Py = NewPiece(FVector(PylonX * Tile, LaneY(r), 0.f));
		if (!Py) continue;
		FArt PF(Py, Assets);
		PF.Part(EShape::Tile, FVector(0, 0, 6), FVector(0.42f, 0.42f, 0.14f), FLinearColor(0.38f, 0.36f, 0.4f));
		PF.Part(EShape::Cylinder, FVector(0, 0, 30), FVector(0.15f, 0.15f, 0.42f), FLinearColor(0.5f, 0.48f, 0.52f), R0, -1, EMat::Gloss);
		PF.Part(EShape::Torus, FVector(0, 0, 50), FVector(0.3f, 0.3f, 0.4f), FLinearColor(0.85f, 0.7f, 0.3f), R0, -1, EMat::Gloss, false);
		PF.Part(EShape::Torus, FVector(0, 0, 14), FVector(0.3f, 0.3f, 0.4f), FLinearColor(0.3f, 0.28f, 0.32f), R0, -1, EMat::Gloss, false);
		const int32 Bob = PF.Group(FVector(0, 0, 70));
		PF.Anim(Bob, EAnim::Bob, 3.f, 0.5f, r * 1.2f);
		const int32 Spin = PF.Group(FVector::ZeroVector, R0, Bob);
		PF.Anim(Spin, EAnim::Spin, 60.f, 1.f, r * 40.f);
		PF.Part(EShape::Gem, FVector::ZeroVector, FVector(0.16f, 0.16f, 0.28f), FLinearColor(0.3f, 1.4f, 1.9f), R0, Spin, EMat::Glow, false);
		PF.Part(EShape::Sphere, FVector::ZeroVector, FVector(0.3f), FLinearColor(0.3f, 0.9f, 1.f, 0.2f), R0, Bob, EMat::Ghost, false);
		const int32 RingSpin = PF.Group(FVector(0, 0, 8));
		PF.Anim(RingSpin, EAnim::Spin, -30.f, 1.f);
		PF.Part(EShape::Ring, FVector::ZeroVector, FVector(0.6f, 0.6f, 0.6f), FLinearColor(0.3f, 1.2f, 1.6f), R0, RingSpin, EMat::Glow, false);
		PylonPieces.Add(Py);
	}
}

// (re)builds the width-dependent board at the current FieldCols. Called once from BuildWorld and
// again whenever a run starts on a different width; the pylons (width-independent) stay in BuildWorld.
// The RandomStream is re-seeded from the same constant each call, so the layout is deterministic.
void APrismDirector::BuildField()
{
	using namespace PrismArtLocal;
	using namespace PrismConst;
	UWorld* W = GetWorld();
	if (!W) return;

	// tear down any field a previous build left, so a mode change can re-lay it at the new width
	if (GrassPiece) { GrassPiece->Destroy(); GrassPiece = nullptr; }
	if (KeepPiece)  { KeepPiece->Destroy();  KeepPiece  = nullptr; }

	// a wider field pushes the enemy-arrival "murk" strip out past the extra columns
	const float MurkShift = FieldEdgeShift() * Tile;

	FRandomStream S(20261103);

	// ---- ground and meadow
	APrismPiece* G = NewPiece(FVector::ZeroVector);
	if (!G) return;
	GrassPiece = G;   // the graphics setting turns grass shadows off on Low
	FArt F(G, Assets);
	F.Deco(EShape::Cube, FVector(400, 172, -30), FVector(40.f, 23.f, 0.5f), FLinearColor(0.09f, 0.2f, 0.06f), R0, -1, EMat::Matte, false);
	// grass carpet: thousands of instanced clumps in 3 shapes x 2 shades (light and dark tiles),
	// drawn as a handful of instanced batches
	constexpr int32 GrassShapes = 3;
	TArray<FTransform> Carpet[GrassShapes][2];
	auto Tuft = [&](int32 Shade, const FVector& At, float Size)
	{
		const int32 K = S.RandRange(0, GrassShapes - 1);
		const float Sz = Size * S.FRandRange(0.75f, 1.25f);
		Carpet[K][Shade].Add(FTransform(FRotator(S.FRandRange(-6.f, 6.f), S.FRandRange(0.f, 360.f), S.FRandRange(-6.f, 6.f)), At,
			FVector(Sz, Sz, Sz * S.FRandRange(0.8f, 1.3f))));
	};
	for (int32 r = 0; r < Rows; ++r)
	{
		for (int32 c = 0; c < FieldCols; ++c)
		{
			const bool bAlt = ((r + c) % 2) == 0;
			// campaign boards re-skin the tiles: flooded lanes, roof slate, a darker night meadow, a grey fog meadow
			if (IsWater(r))
			{
				const FLinearColor WC = Mul(bAlt ? FLinearColor(0.05f, 0.2f, 0.38f) : FLinearColor(0.07f, 0.25f, 0.45f), S.FRandRange(0.94f, 1.06f));
				F.Deco(EShape::Tile, CellCenter(r, c, -8.f), FVector(0.99f, 0.99f * Lane / Tile, 0.1f), WC, R0, -1, EMat::Gloss, false);
				continue;   // open water: no grass or flowers
			}
			if (CurBoard == EBoard::Roof)
			{
				const FLinearColor SC = Mul(bAlt ? FLinearColor(0.42f, 0.2f, 0.16f) : FLinearColor(0.5f, 0.26f, 0.2f), S.FRandRange(0.92f, 1.08f));
				F.Deco(EShape::Tile, CellCenter(r, c, -6.f), FVector(0.97f, 0.97f * Lane / Tile, 0.14f), SC, R0, -1, EMat::Matte, false);
				continue;   // bare slate: no grass
			}
			if (CurBoard == EBoard::Ember)
			{
				// Emberwaste: dark basalt flags with the odd glowing seam; a vent is a glowing ring with a hot core
				const FLinearColor BC = Mul(bAlt ? FLinearColor(0.15f, 0.11f, 0.1f) : FLinearColor(0.2f, 0.14f, 0.12f), S.FRandRange(0.9f, 1.1f));
				F.Deco(EShape::Tile, CellCenter(r, c, -6.f), FVector(0.97f, 0.97f * Lane / Tile, 0.12f), BC, R0, -1, EMat::Matte, false);
				bool bVent = false;
				for (const FVent& V : Vents) bVent |= V.Row == r && V.Col == c;
				if (bVent)
				{
					F.Deco(EShape::Ring, CellCenter(r, c, 1.f), FVector(0.62f, 0.62f * Lane / Tile, 0.25f), FLinearColor(1.f, 0.38f, 0.1f), R0, -1, EMat::Glow, false);
					F.Deco(EShape::Tile, CellCenter(r, c, 0.f), FVector(0.4f, 0.4f * Lane / Tile, 0.06f), FLinearColor(1.f, 0.62f, 0.2f), FRotator(0, 45, 0), -1, EMat::Glow, false);
					for (int32 k = 0; k < 4; ++k)
						F.Deco(EShape::RockC, CellCenter(r, c, 0.f) + FVector(FMath::Cos(k * HALF_PI) * 38.f, FMath::Sin(k * HALF_PI) * 38.f * Lane / Tile, 0.f),
							FVector(0.22f, 0.2f, 0.12f), Mul(FLinearColor(0.12f, 0.09f, 0.08f), S.FRandRange(0.85f, 1.1f)), FRotator(0, S.FRandRange(0.f, 360.f), 0), -1, EMat::Matte, false);
				}
				else if (S.FRand() < 0.3f)
				{
					const FVector Off(S.FRandRange(-25.f, 25.f), S.FRandRange(-25.f, 25.f), 0.f);
					F.Deco(EShape::Cube, CellCenter(r, c, 0.5f) + Off, FVector(S.FRandRange(0.25f, 0.5f), 0.025f, 0.02f), FLinearColor(0.9f, 0.3f, 0.08f), FRotator(0, S.FRandRange(0.f, 180.f), 0), -1, EMat::Glow, false);
				}
				continue;   // bare basalt: no grass
			}
			if (CurBoard == EBoard::Drift)
			{
				// Driftspan: pale causeway stone; a broken column is a gap of dark sea between crumbled edges
				if (BrokenCols.Contains(c))
				{
					F.Deco(EShape::Tile, CellCenter(r, c, -14.f), FVector(0.99f, 0.99f * Lane / Tile, 0.1f), Mul(FLinearColor(0.03f, 0.12f, 0.2f), S.FRandRange(0.92f, 1.08f)), R0, -1, EMat::Gloss, false);
					for (int32 k = 0; k < 2; ++k)
						F.Deco(EShape::Rock, CellCenter(r, c, -6.f) + FVector(k ? 40.f : -40.f, S.FRandRange(-30.f, 30.f), 0.f), FVector(0.2f, 0.26f, 0.12f),
							Mul(FLinearColor(0.55f, 0.55f, 0.52f), S.FRandRange(0.85f, 1.05f)), FRotator(0, S.FRandRange(0.f, 360.f), 0), -1, EMat::Matte, false);
					continue;
				}
				const FLinearColor PC = Mul(bAlt ? FLinearColor(0.58f, 0.57f, 0.53f) : FLinearColor(0.66f, 0.64f, 0.58f), S.FRandRange(0.93f, 1.06f));
				F.Deco(EShape::Tile, CellCenter(r, c, -6.f), FVector(0.97f, 0.97f * Lane / Tile, 0.14f), PC, R0, -1, EMat::Matte, false);
				if (S.FRand() < 0.2f)
					F.Deco(EShape::Sphere, CellCenter(r, c, 1.f) + FVector(S.FRandRange(-35.f, 35.f), S.FRandRange(-30.f, 30.f), 0.f), FVector(0.1f, 0.1f, 0.03f),
						FLinearColor(0.85f, 0.9f, 0.88f), R0, -1, EMat::Gloss, false);   // a salt-crusted pool
				continue;   // bare stone: no grass
			}
			FLinearColor TC = bAlt ? FLinearColor(0.16f, 0.36f, 0.1f) : FLinearColor(0.2f, 0.43f, 0.12f);
			if (CurBoard == EBoard::Night) TC = Mul(TC, 0.55f);
			else if (CurBoard == EBoard::Fog) TC = FLinearColor::LerpUsingHSV(TC, FLinearColor(0.3f, 0.33f, 0.3f), 0.4f);
			TC = Mul(TC, S.FRandRange(0.94f, 1.06f));
			F.Deco(EShape::Tile, CellCenter(r, c, -6.f), FVector(0.97f, 0.97f * Lane / Tile, 0.12f), TC, R0, -1, EMat::Matte, false);
			// jittered grid so the tufts cover the tile evenly without lining up
			for (int32 gy = 0; gy < 5; ++gy)
				for (int32 gx = 0; gx < 5; ++gx)
				{
					const FVector Off(-40.f + gx * 20.f + S.FRandRange(-8.f, 8.f), (-40.f + gy * 20.f + S.FRandRange(-8.f, 8.f)) * Lane / Tile, 0.f);
					Tuft(bAlt ? 0 : 1, CellCenter(r, c, -1.f) + Off, 0.13f);
				}
			if (S.FRand() < 0.18f)
			{
				const FVector Off(S.FRandRange(-38.f, 38.f), S.FRandRange(-38.f, 38.f), 0.f);
				const FLinearColor Fl = S.FRand() < 0.5f ? FLinearColor(0.95f, 0.92f, 0.85f) : FLinearColor(1.f, 0.85f, 0.25f);
				F.Deco(EShape::Bloom, CellCenter(r, c, 1.f) + Off, FVector(0.08f), Fl, FRotator(0, S.FRandRange(0.f, 90.f), 0), -1, EMat::Matte, false);
			}
		}
	}
	// wilder, taller grass around the board: between curb and fence, and in front by the flower bed
	for (int32 i = 0; i < 520; ++i)
	{
		const bool bBack = i % 2 == 0;
		const FVector At(S.FRandRange(-200.f, 1000.f), bBack ? S.FRandRange(-145.f, -22.f) : S.FRandRange(666.f, 784.f), 0.f);
		if (bBack && At.Y < -40.f && At.Y > -62.f) continue;   // keep the stepping stones clear
		Tuft(1, At, 0.2f);
	}
	{
		const FLinearColor Shade[2] = { FLinearColor(0.2f, 0.45f, 0.11f), FLinearColor(0.25f, 0.53f, 0.13f) };
		const EShape GS[GrassShapes] = { EShape::GrassA, EShape::GrassB, EShape::GrassC };
		for (int32 k = 0; k < GrassShapes; ++k)
			for (int32 sh = 0; sh < 2; ++sh)
				G->AddCarpet(Assets, GS[k], Carpet[k][sh], Mul(Shade[sh], 1.f + 0.08f * k), EMat::Matte, true);
	}

	// ---- behind the meadow: curb, flagstone path, fence, hedge, trees
	for (int32 i = 0; i < 26; ++i)
	{
		const float X = -150.f + i * 50.f;
		F.Deco(EShape::Tile, FVector(X, -12, 0), FVector(0.48f, 0.2f, 0.14f), Mul(FLinearColor(0.5f, 0.47f, 0.42f), S.FRandRange(0.88f, 1.08f)), R0, -1, EMat::Matte, false);
		F.Deco(EShape::Tile, FVector(X, 656, 0), FVector(0.48f, 0.2f, 0.14f), Mul(FLinearColor(0.5f, 0.47f, 0.42f), S.FRandRange(0.88f, 1.08f)), R0, -1, EMat::Matte, false);
	}
	F.Deco(EShape::Cube, FVector(500, -50, -4.5f), FVector(15.f, 0.55f, 0.08f), FLinearColor(0.2f, 0.16f, 0.1f), R0, -1, EMat::Matte, false);
	for (int32 i = 0; i < 34; ++i)
	{
		const float X = -120.f + i * 38.f + S.FRandRange(-6.f, 6.f);
		F.Deco(EShape::RockB, FVector(X, -50.f + S.FRandRange(-6.f, 6.f), -2.f), FVector(0.3f, 0.26f, 0.06f), Mul(FLinearColor(0.55f, 0.52f, 0.47f), S.FRandRange(0.8f, 1.1f)), FRotator(0, S.FRandRange(0.f, 180.f), 0), -1, EMat::Matte, false);
	}
	// picket fence
	const FLinearColor Wood(0.62f, 0.52f, 0.4f);
	for (int32 i = 0; i < 40; ++i)
	{
		const float X = -160.f + i * 36.f;
		F.Deco(EShape::Cube, FVector(X, -100, 26), FVector(0.07f, 0.04f, 0.52f), Mul(Wood, S.FRandRange(0.9f, 1.05f)), FRotator(0, 0, S.FRandRange(-3.f, 3.f)), -1, EMat::Matte, true);
		F.Deco(EShape::Cone, FVector(X, -100, 55), FVector(0.05f, 0.03f, 0.07f), Wood, R0, -1, EMat::Matte, false);
	}
	F.Deco(EShape::Cube, FVector(560, -98, 38), FVector(14.5f, 0.03f, 0.05f), Mul(Wood, 0.85f), R0, -1, EMat::Matte, false);
	F.Deco(EShape::Cube, FVector(560, -98, 16), FVector(14.5f, 0.03f, 0.05f), Mul(Wood, 0.85f), R0, -1, EMat::Matte, false);
	// hedge with flowers
	for (int32 i = 0; i < 22; ++i)
	{
		const float X = -140.f + i * 66.f + S.FRandRange(-10.f, 10.f);
		const float Sz = S.FRandRange(0.9f, 1.25f);
		F.Deco(i % 2 ? EShape::Bush : EShape::BushB, FVector(X, -150.f + S.FRandRange(-8.f, 8.f), 18.f), FVector(1.2f * Sz, 0.9f * Sz, 0.9f * Sz), Mul(FLinearColor(0.08f, 0.28f, 0.07f), S.FRandRange(0.85f, 1.15f)), FRotator(0, S.FRandRange(0.f, 360.f), 0), -1, EMat::Matte, true);
		for (int32 k = 0; k < 3; ++k)
		{
			const FLinearColor Fl = k == 0 ? FLinearColor(1.f, 0.45f, 0.65f) : (k == 1 ? FLinearColor(0.95f, 0.95f, 0.9f) : FLinearColor(0.6f, 0.45f, 1.f));
			F.Deco(EShape::Bloom, FVector(X + S.FRandRange(-30.f, 30.f), -128.f + S.FRandRange(-6.f, 6.f), S.FRandRange(26.f, 44.f)), FVector(0.1f), Fl, FRotator(-40, 90, 0), -1, EMat::Gloss, false);
		}
	}
	// trees in the back
	for (int32 i = 0; i < 9; ++i)
	{
		const FVector Base(-180.f + i * 175.f + S.FRandRange(-40.f, 40.f), -260.f - S.FRandRange(0.f, 120.f), 0.f);
		const float H = S.FRandRange(150.f, 220.f);
		F.Deco(EShape::Cylinder, Base + FVector(0, 0, H * 0.35f), FVector(0.22f, 0.22f, H * 0.7f / 100.f), FLinearColor(0.3f, 0.2f, 0.12f), FRotator(0, 0, S.FRandRange(-4.f, 4.f)), -1, EMat::Matte, true);
		F.Deco(EShape::Dome, Base, FVector(0.36f, 0.36f, 0.2f), FLinearColor(0.26f, 0.18f, 0.1f), R0, -1, EMat::Matte, false);
		const FLinearColor Leafy = Mul(FLinearColor(0.12f, 0.36f, 0.1f), S.FRandRange(0.8f, 1.2f));
		F.Deco(EShape::Bush, Base + FVector(0, 0, H * 0.8f), FVector(2.4f, 2.4f, 2.f), Leafy, FRotator(0, S.FRandRange(0.f, 360.f), 0), -1, EMat::Matte, true);
		F.Deco(EShape::BushB, Base + FVector(-30, 20, H * 0.62f), FVector(1.6f), Mul(Leafy, 0.85f), R0, -1, EMat::Matte, true);
		F.Deco(EShape::BushB, Base + FVector(35, -10, H * 0.68f), FVector(1.5f), Mul(Leafy, 1.1f), R0, -1, EMat::Matte, true);
		if (i % 3 == 0)
			for (int32 k = 0; k < 4; ++k)
				F.Deco(EShape::Sphere, Base + FVector(S.FRandRange(-50.f, 50.f), S.FRandRange(20.f, 60.f), H * 0.7f + S.FRandRange(-20.f, 30.f)), FVector(0.1f), FLinearColor(0.85f, 0.25f, 0.15f), R0, -1, EMat::Gloss, false);
	}
	// far meadow edge so the top of the screen isn't empty
	for (int32 i = 0; i < 18; ++i)
		F.Deco(EShape::BushB, FVector(-300.f + i * 100.f + S.FRandRange(-30.f, 30.f), -420.f, 20.f), FVector(1.8f, 1.2f, 1.4f), Mul(FLinearColor(0.08f, 0.24f, 0.08f), S.FRandRange(0.8f, 1.1f)), R0, -1, EMat::Matte, false);

	// ---- in front of the meadow: flower bed and stones
	F.Deco(EShape::Cube, FVector(450, 709, -4.5f), FVector(16.f, 0.9f, 0.1f), FLinearColor(0.22f, 0.13f, 0.07f), R0, -1, EMat::Matte, false);
	for (int32 i = 0; i < 30; ++i)
	{
		const FVector P0(-180.f + i * 45.f + S.FRandRange(-10.f, 10.f), 694.f + S.FRandRange(-10.f, 30.f), 0.f);
		const int32 Kind = i % 5;
		if (Kind == 4)
		{
			F.Deco(EShape::RockC, P0, FVector(S.FRandRange(0.2f, 0.32f)), Mul(FLinearColor(0.5f, 0.48f, 0.44f), S.FRandRange(0.8f, 1.1f)), FRotator(0, S.FRandRange(0.f, 360.f), 0), -1, EMat::Matte, true);
			continue;
		}
		const float H = S.FRandRange(14.f, 26.f);
		F.Deco(EShape::Cylinder, P0 + FVector(0, 0, H * 0.5f), FVector(0.025f, 0.025f, H / 100.f), StemG, R0, -1, EMat::Matte, false);
		F.Deco(EShape::Leaf, P0 + FVector(0, 0, 4), FVector(0.16f, 0.09f, 0.09f), LeafG, FRotator(25, S.FRandRange(0.f, 360.f), 0), -1, EMat::Matte, false);
		const FLinearColor Fl = Kind == 0 ? FLinearColor(1.f, 0.35f, 0.4f) : (Kind == 1 ? FLinearColor(1.f, 0.8f, 0.2f) : (Kind == 2 ? FLinearColor(0.55f, 0.45f, 1.f) : FLinearColor(1.f, 0.6f, 0.85f)));
		F.Deco(Kind % 2 ? EShape::Bloom8 : EShape::Bloom, P0 + FVector(0, 0, H), FVector(0.2f), Fl, FRotator(-30, 90, 0), -1, EMat::Gloss, true);
		F.Deco(EShape::Sphere, P0 + FVector(0, 3, H + 2), FVector(0.04f), FLinearColor(1.f, 0.85f, 0.2f), R0, -1, EMat::Gloss, false);
	}

	// ---- murk zone where enemies arrive (right side); slides out so it stays past a wider field
	F.Deco(EShape::Cube, FVector(1180 + MurkShift, 322, -4.7f), FVector(5.2f, 12.5f, 0.08f), FLinearColor(0.07f, 0.05f, 0.08f), R0, -1, EMat::Matte, false);
	F.Deco(EShape::Cube, FVector(955 + MurkShift, 322, -4.6f), FVector(0.6f, 12.5f, 0.08f), FLinearColor(0.1f, 0.12f, 0.06f), R0, -1, EMat::Matte, false);
	for (int32 i = 0; i < 26; ++i)
	{
		const FVector P0(940.f + MurkShift + S.FRandRange(0.f, 420.f), S.FRandRange(-350.f, 764.f), 0.f);
		const int32 Kind = i % 4;
		if (Kind == 0)
		{
			// dead tree
			const float H = S.FRandRange(70.f, 140.f);
			F.Deco(EShape::Cylinder, P0 + FVector(0, 0, H * 0.5f), FVector(0.1f, 0.1f, H / 100.f), FLinearColor(0.12f, 0.1f, 0.11f), FRotator(S.FRandRange(-6.f, 6.f), 0, S.FRandRange(-6.f, 6.f)), -1, EMat::Matte, true);
			for (int32 k = 0; k < 3; ++k)
				F.Deco(EShape::Cylinder, P0 + FVector(0, 0, H * (0.55f + k * 0.15f)), FVector(0.04f, 0.04f, 0.4f), FLinearColor(0.14f, 0.11f, 0.12f), FRotator(S.FRandRange(-60.f, 60.f), S.FRandRange(0.f, 360.f), 40.f), -1, EMat::Matte, true);
		}
		else if (Kind == 1)
		{
			const FLinearColor Cr = S.FRand() < 0.5f ? FLinearColor(0.9f, 0.3f, 1.4f) : FLinearColor(0.3f, 1.2f, 0.8f);
			for (int32 k = 0; k < 3; ++k)
				F.Deco(EShape::Gem, P0 + FVector(k * 7.f, k * 4.f, 8.f), FVector(0.08f, 0.08f, 0.22f - k * 0.05f), Cr, FRotator(S.FRandRange(-25.f, 25.f), 0, S.FRandRange(-25.f, 25.f)), -1, EMat::Glow, false);
		}
		else if (Kind == 2)
		{
			F.Deco(EShape::Capsule, P0 + FVector(0, 0, 7), FVector(0.07f, 0.07f, 0.14f), FLinearColor(0.7f, 0.68f, 0.6f), R0, -1, EMat::Matte, false);
			F.Deco(EShape::Dome, P0 + FVector(0, 0, 12), FVector(0.16f, 0.16f, 0.12f), FLinearColor(0.3f, 1.4f, 0.6f), R0, -1, EMat::Glow, false);
		}
		else
			F.Deco(EShape::RockB, P0, FVector(S.FRandRange(0.2f, 0.4f)), FLinearColor(0.16f, 0.14f, 0.17f), FRotator(0, S.FRandRange(0.f, 360.f), 0), -1, EMat::Matte, true);
	}
	for (int32 i = 0; i < 8; ++i)
	{
		const int32 Wisp = F.Group(FVector(960.f + MurkShift + S.FRandRange(0.f, 350.f), S.FRandRange(-250.f, 704.f), S.FRandRange(30.f, 80.f)));
		F.Anim(Wisp, EAnim::Bob, S.FRandRange(6.f, 12.f), S.FRandRange(0.2f, 0.4f), S.FRandRange(0.f, 6.f));
		F.Deco(EShape::Sphere, FVector::ZeroVector, FVector(0.06f), FLinearColor(0.5f, 1.6f, 0.9f), R0, Wisp, EMat::Glow, false);
		F.Deco(EShape::Sphere, FVector::ZeroVector, FVector(0.2f), FLinearColor(0.4f, 1.f, 0.7f, 0.18f), R0, Wisp, EMat::Ghost, false);
	}

	// ---- the keep on the left
	if (APrismPiece* K = NewPiece(FVector(-170.f, 322.f, 0.f)))
	{
		KeepPiece = K;   // tracked so a width change can tear the field down and re-lay it
		FArt KF(K, Assets);
		const FLinearColor Stone(0.46f, 0.43f, 0.4f), StoneD(0.34f, 0.31f, 0.3f), Roof(0.45f, 0.15f, 0.18f);
		KF.Deco(EShape::Cube, FVector(0, 0, 55), FVector(0.6f, 7.f, 1.1f), Stone, R0, -1, EMat::Matte, true);
		KF.Deco(EShape::Cube, FVector(4, 0, 4), FVector(0.7f, 7.1f, 0.1f), StoneD, R0, -1, EMat::Matte, false);
		// brick lines
		for (int32 Course = 0; Course < 4; ++Course)
			KF.Deco(EShape::Cube, FVector(30.5f, 0, 20.f + Course * 25.f), FVector(0.01f, 6.9f, 0.015f), StoneD, R0, -1, EMat::Matte, false);
		for (int32 i = 0; i < 22; ++i)
			KF.Deco(EShape::Cube, FVector(0, -336.f + i * 32.f, 116), FVector(0.66f, 0.16f, 0.14f), i % 2 ? Stone : StoneD, R0, -1, EMat::Matte, i % 2 == 0);
		for (int32 i = 0; i < 3; ++i)
		{
			const float Y = -330.f + i * 330.f;
			KF.Deco(EShape::Cylinder, FVector(-6, Y, 95), FVector(0.92f, 0.92f, 1.9f), i == 1 ? Stone : Mul(Stone, 0.95f), R0, -1, EMat::Matte, true);
			KF.Deco(EShape::Torus, FVector(-6, Y, 186), FVector(1.25f, 1.25f, 0.6f), StoneD, R0, -1, EMat::Matte, false);
			for (int32 k = 0; k < 8; ++k)
			{
				const float Ang = FMath::DegreesToRadians(k * 45.f);
				KF.Deco(EShape::Cube, FVector(-6.f + FMath::Cos(Ang) * 44.f, Y + FMath::Sin(Ang) * 44.f, 196), FVector(0.14f, 0.14f, 0.16f), Stone, FRotator(0, k * 45.f, 0), -1, EMat::Matte, false);
			}
			KF.Deco(EShape::Cone, FVector(-6, Y, 240), FVector(1.05f, 1.05f, 0.85f), Roof, R0, -1, EMat::Gloss, true);
			KF.Deco(EShape::Cylinder, FVector(-6, Y, 290), FVector(0.02f, 0.02f, 0.2f), FLinearColor(0.3f, 0.3f, 0.32f), R0, -1, EMat::Gloss, false);
			for (int32 w = 0; w < 2; ++w)
			{
				KF.Deco(EShape::Tile, FVector(38.f, Y, 80.f + w * 55.f), FVector(0.04f, 0.12f, 0.2f), FLinearColor(2.2f, 1.4f, 0.5f), R0, -1, EMat::Glow, false);
				KF.Deco(EShape::Cube, FVector(38.5f, Y, 80.f + w * 55.f), FVector(0.03f, 0.02f, 0.2f), StoneD, R0, -1, EMat::Matte, false);
			}
			// waving pennant on each tower
			const int32 Pennant = KF.Group(FVector(-6, Y, 304));
			KF.Anim(Pennant, EAnim::Yaw, 18.f, 0.6f, i * 1.4f);
			KF.Deco(EShape::Cube, FVector(0, 14, -4), FVector(0.01f, 0.28f, 0.12f), i == 1 ? FLinearColor(0.1f, 0.65f, 0.8f) : FLinearColor(0.95f, 0.75f, 0.2f), R0, Pennant, EMat::Matte, false);
		}
		// gate
		KF.Deco(EShape::Cylinder, FVector(31, 0, 40), FVector(0.9f, 0.9f, 0.02f), StoneD, FRotator(90, 0, 0), -1, EMat::Matte, false);
		KF.Deco(EShape::Tile, FVector(32, 0, 28), FVector(0.04f, 0.6f, 0.56f), FLinearColor(0.36f, 0.22f, 0.12f), R0, -1, EMat::Matte, false);
		for (int32 k = 0; k < 4; ++k)
			KF.Deco(EShape::Cube, FVector(34, -21.f + k * 14.f, 28), FVector(0.01f, 0.012f, 0.54f), FLinearColor(0.22f, 0.13f, 0.07f), R0, -1, EMat::Matte, false);
		KF.Deco(EShape::Sphere, FVector(35, 12, 26), FVector(0.04f), FLinearColor(0.9f, 0.75f, 0.25f), R0, -1, EMat::Gloss, false);
		// ivy
		for (int32 k = 0; k < 14; ++k)
			KF.Deco(EShape::BushB, FVector(30.f, S.FRandRange(-340.f, 340.f), S.FRandRange(10.f, 80.f)), FVector(0.25f, 0.3f, 0.3f), Mul(Moss, S.FRandRange(0.7f, 1.1f)), R0, -1, EMat::Matte, false);
	}
}

// =====================================================================================
// card portraits: each card's defender stands in its own little studio far above the
// garden, filmed by a small camera into a texture the HUD draws on the card
// =====================================================================================

UTextureRenderTarget2D* APrismDirector::Portrait(int32 Card) const
{
	return Portraits.IsValidIndex(Card) ? Portraits[Card].Get() : nullptr;
}

void APrismDirector::BuildPortraits()
{
	using namespace PrismArtLocal;
	const TArray<EUnit>& Cards = PrismData::CardUnits();
	const FVector Target(0.f, 0.f, 44.f);
	const FVector CamOff(150.f, 178.f, 112.f);
	const FVector Dir = (CamOff - Target).GetSafeNormal();   // from the defender towards the camera
	for (int32 i = 0; i < Cards.Num(); ++i)
	{
		const FVector Base(-4000.f + i * 600.f, 6000.f, 30000.f);
		APrismPiece* Unit = BuildUnitPiece(Cards[i], Base);
		APrismPiece* Booth = NewPiece(Base);
		CardPortraitActors.Add(Unit);   // retained so a skin change can swap just this defender (RebuildSkinPortraits)
		if (!Unit || !Booth) { Portraits.Add(nullptr); continue; }
		const FUnitDef& U = PrismData::Unit(Cards[i]);
		FArt F(Booth, Assets);
		const FLinearColor Night(0.012f, 0.02f, 0.04f);
		// unlit backdrop tinted by the card colour, with a soft halo behind the defender
		F.Deco(EShape::Cube, Target - Dir * 220.f, FVector(0.05f, 9.f, 9.f), Mix(Night, Mul(U.Color, 0.06f), 0.5f), Dir.Rotation(), -1, EMat::Glow, false);
		F.Deco(EShape::Cylinder, Target - Dir * 150.f + FVector(0, 0, 10), FVector(1.9f, 1.9f, 0.01f), Mix(Night, Mul(U.Color, 0.16f), 0.6f), PointZ(Dir), -1, EMat::Glow, false);
		F.Deco(EShape::Ring, Target - Dir * 148.f + FVector(0, 0, 10), FVector(2.f, 2.f, 0.3f), Mul(U.Accent, 0.35f), PointZ(Dir), -1, EMat::Glow, false);
		// a mossy plinth to stand on
		F.Deco(EShape::Cylinder, FVector(0, 0, -9), FVector(0.95f, 0.95f, 0.16f), FLinearColor(0.2f, 0.17f, 0.15f), R0, -1, EMat::Matte, true);
		F.Deco(EShape::Torus, FVector(0, 0, -2), FVector(0.98f, 0.98f, 0.3f), FLinearColor(0.12f, 0.3f, 0.09f), R0, -1, EMat::Matte, true);

		UTextureRenderTarget2D* RT = NewObject<UTextureRenderTarget2D>(this);
		RT->RenderTargetFormat = ETextureRenderTargetFormat::RTF_RGBA8_SRGB;
		RT->ClearColor = FLinearColor::Black;
		RT->InitAutoFormat(224, 208);
		RT->UpdateResourceImmediate(true);

		USceneCaptureComponent2D* Cap = NewObject<USceneCaptureComponent2D>(Booth);
		Cap->SetupAttachment(Booth->GetRootComponent());
		Cap->SetRelativeLocation(CamOff);
		Cap->SetRelativeRotation((Target - CamOff).Rotation());
		Cap->FOVAngle = 31.f;
		Cap->TextureTarget = RT;
		Cap->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
		Cap->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
		Cap->ShowOnlyActors.Add(Unit);
		Cap->ShowOnlyActors.Add(Booth);
		Cap->bCaptureEveryFrame = true;     // the portraits breathe with the same idle animation
		Cap->bCaptureOnMovement = false;
		Cap->bAlwaysPersistRenderingState = true;
		Cap->ShowFlags.SetFog(false);
		Cap->ShowFlags.SetVolumetricFog(false);
		Cap->ShowFlags.SetAtmosphere(false);
		Cap->ShowFlags.SetMotionBlur(false);
		Cap->ShowFlags.SetLensFlares(false);
		Cap->PostProcessBlendWeight = 1.f;
		ApplyLook(Cap->PostProcessSettings, true);
		Cap->RegisterComponent();
		Booth->AddInstanceComponent(Cap);
		Portraits.Add(RT);
		PortraitCams.Add(Cap);
	}
}

// =====================================================================================
// codex portraits: the same little studios, but one for *every* unit (not just cards),
// keyed by EUnit so the Fusion Codex can show the real defender behind each recipe.
// These capture only while the book is open (see TickCodexPortraits), so they cost
// nothing during play.
// =====================================================================================

UTextureRenderTarget2D* APrismDirector::CodexPortrait(EUnit Type) const
{
	const int32 Idx = (int32)Type;
	return CodexPortraits.IsValidIndex(Idx) ? CodexPortraits[Idx].Get() : nullptr;
}

void APrismDirector::BuildCodexPortraits()
{
	using namespace PrismArtLocal;
	const FVector Target(0.f, 0.f, 44.f);
	const FVector CamOff(150.f, 178.f, 112.f);
	const FVector Dir = (CamOff - Target).GetSafeNormal();
	const int32 N = (int32)EUnit::Count;
	CodexPortraits.Reserve(N);
	CodexPortraitActors.SetNum(N);
	CodexCamsByUnit.SetNum(N);
	for (int32 i = 0; i < N; ++i)
	{
		const EUnit Type = (EUnit)i;
		if (Type == EUnit::None) { CodexPortraits.Add(nullptr); continue; }
		const FVector Base(-16000.f + i * 600.f, 12000.f, 30000.f);
		APrismPiece* Unit = BuildUnitPiece(Type, Base);
		APrismPiece* Booth = NewPiece(Base);
		CodexPortraitActors[i] = Unit;
		if (!Unit || !Booth) { CodexPortraits.Add(nullptr); continue; }
		const FUnitDef& U = PrismData::Unit(Type);
		FArt F(Booth, Assets);
		const FLinearColor Night(0.012f, 0.02f, 0.04f);
		F.Deco(EShape::Cube, Target - Dir * 220.f, FVector(0.05f, 9.f, 9.f), Mix(Night, Mul(U.Color, 0.06f), 0.5f), Dir.Rotation(), -1, EMat::Glow, false);
		F.Deco(EShape::Cylinder, Target - Dir * 150.f + FVector(0, 0, 10), FVector(1.9f, 1.9f, 0.01f), Mix(Night, Mul(U.Color, 0.16f), 0.6f), PointZ(Dir), -1, EMat::Glow, false);
		F.Deco(EShape::Ring, Target - Dir * 148.f + FVector(0, 0, 10), FVector(2.f, 2.f, 0.3f), Mul(U.Accent, 0.35f), PointZ(Dir), -1, EMat::Glow, false);
		F.Deco(EShape::Cylinder, FVector(0, 0, -9), FVector(0.95f, 0.95f, 0.16f), FLinearColor(0.2f, 0.17f, 0.15f), R0, -1, EMat::Matte, true);
		F.Deco(EShape::Torus, FVector(0, 0, -2), FVector(0.98f, 0.98f, 0.3f), FLinearColor(0.12f, 0.3f, 0.09f), R0, -1, EMat::Matte, true);

		UTextureRenderTarget2D* RT = NewObject<UTextureRenderTarget2D>(this);
		RT->RenderTargetFormat = ETextureRenderTargetFormat::RTF_RGBA8_SRGB;
		RT->ClearColor = FLinearColor::Black;
		RT->InitAutoFormat(224, 208);
		RT->UpdateResourceImmediate(true);

		USceneCaptureComponent2D* Cap = NewObject<USceneCaptureComponent2D>(Booth);
		Cap->SetupAttachment(Booth->GetRootComponent());
		Cap->SetRelativeLocation(CamOff);
		Cap->SetRelativeRotation((Target - CamOff).Rotation());
		Cap->FOVAngle = 31.f;
		Cap->TextureTarget = RT;
		Cap->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
		Cap->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
		Cap->ShowOnlyActors.Add(Unit);
		Cap->ShowOnlyActors.Add(Booth);
		Cap->bCaptureEveryFrame = false;    // the book is a still reference page; captured on demand only
		Cap->bCaptureOnMovement = false;
		Cap->bAlwaysPersistRenderingState = true;
		Cap->ShowFlags.SetFog(false);
		Cap->ShowFlags.SetVolumetricFog(false);
		Cap->ShowFlags.SetAtmosphere(false);
		Cap->ShowFlags.SetMotionBlur(false);
		Cap->ShowFlags.SetLensFlares(false);
		Cap->PostProcessBlendWeight = 1.f;
		ApplyLook(Cap->PostProcessSettings, true);
		Cap->RegisterComponent();
		Booth->AddInstanceComponent(Cap);
		CodexPortraits.Add(RT);
		CodexCams.Add(Cap);
		CodexCamsByUnit[i] = Cap;
	}
}

// A skin change swaps only that unit's two studio defenders (card and Codex) for freshly built ones at the
// same spot and points the captures at them; the booths, render targets and cameras stay.
void APrismDirector::RebuildSkinPortraits(EUnit Type)
{
	auto Swap = [this, Type](TObjectPtr<APrismPiece>& Slot, const FVector& Base, const TArray<TObjectPtr<USceneCaptureComponent2D>>& Cams)
	{
		APrismPiece* Old = Slot.Get();
		if (!Old) return;
		APrismPiece* New = BuildUnitPiece(Type, Base);
		if (!New) return;
		for (USceneCaptureComponent2D* Cap : Cams)
		{
			if (!Cap) continue;
			bool bHit = false;
			for (TObjectPtr<AActor>& A : Cap->ShowOnlyActors)
				if (A.Get() == Old) { A = New; bHit = true; }
			if (bHit) Cap->CaptureSceneDeferred();
		}
		Old->Destroy();
		Slot = New;
	};
	const TArray<EUnit>& Cards = PrismData::CardUnits();
	for (int32 i = 0; i < Cards.Num() && i < CardPortraitActors.Num(); ++i)
		if (Cards[i] == Type) Swap(CardPortraitActors[i], FVector(-4000.f + i * 600.f, 6000.f, 30000.f), PortraitCams);
	const int32 Idx = (int32)Type;
	if (CodexPortraitActors.IsValidIndex(Idx)) Swap(CodexPortraitActors[Idx], FVector(-16000.f + Idx * 600.f, 12000.f, 30000.f), CodexCams);
}

// Murk bestiary portraits: the same studio idea for every foe type, keyed by EEnemy.
// Foes face -X, so the camera sits on the -X side. Like the codex studios these capture
// only while the book shows the Murk page (see TickCodexPortraits).
UTextureRenderTarget2D* APrismDirector::MurkPortrait(EEnemy Type) const
{
	const int32 Idx = (int32)Type;
	return MurkPortraits.IsValidIndex(Idx) ? MurkPortraits[Idx].Get() : nullptr;
}

void APrismDirector::BuildMurkPortraits()
{
	using namespace PrismArtLocal;
	const int32 N = (int32)EEnemy::Count;
	MurkPortraits.Reserve(N);
	for (int32 i = 0; i < N; ++i)
	{
		const EEnemy Type = (EEnemy)i;
		const FEnemyDef& E = PrismData::Enemy(Type);
		const float Sc = FMath::Max(1.f, E.Scale);
		// the Murk stand taller than the defenders: aim at the chest and stand further back so the head fits
		const FVector Target(0.f, 0.f, 60.f * Sc);
		const FVector CamOff = Target + FVector(-200.f, 236.f, 88.f) * Sc;
		const FVector Dir = (CamOff - Target).GetSafeNormal();
		const FVector Base(-16000.f + i * 600.f, 14000.f, 30000.f);
		int32 ShellPart = -1, ShieldPart = -1;
		APrismPiece* Foe = BuildEnemyPiece(Type, Base, ShellPart, ShieldPart);
		APrismPiece* Booth = NewPiece(Base);
		if (!Foe || !Booth) { MurkPortraits.Add(nullptr); continue; }
		FArt F(Booth, Assets);
		const FLinearColor Night(0.02f, 0.012f, 0.03f);
		F.Deco(EShape::Cube, Target - Dir * 220.f * Sc, FVector(0.05f, 9.f * Sc, 9.f * Sc), Mix(Night, Mul(E.Color, 0.06f), 0.5f), Dir.Rotation(), -1, EMat::Glow, false);
		F.Deco(EShape::Cylinder, Target - Dir * 150.f * Sc + FVector(0, 0, 10), FVector(1.9f * Sc, 1.9f * Sc, 0.01f), Mix(Night, Mul(E.Color, 0.16f), 0.6f), PointZ(Dir), -1, EMat::Glow, false);
		F.Deco(EShape::Ring, Target - Dir * 148.f * Sc + FVector(0, 0, 10), FVector(2.f * Sc, 2.f * Sc, 0.3f), Mul(E.ShellColor, 0.35f), PointZ(Dir), -1, EMat::Glow, false);
		F.Deco(EShape::Cylinder, FVector(0, 0, -9), FVector(0.95f * Sc, 0.95f * Sc, 0.16f), FLinearColor(0.16f, 0.14f, 0.15f), R0, -1, EMat::Matte, true);

		UTextureRenderTarget2D* RT = NewObject<UTextureRenderTarget2D>(this);
		RT->RenderTargetFormat = ETextureRenderTargetFormat::RTF_RGBA8_SRGB;
		RT->ClearColor = FLinearColor::Black;
		RT->InitAutoFormat(224, 208);
		RT->UpdateResourceImmediate(true);

		USceneCaptureComponent2D* Cap = NewObject<USceneCaptureComponent2D>(Booth);
		Cap->SetupAttachment(Booth->GetRootComponent());
		Cap->SetRelativeLocation(CamOff);
		Cap->SetRelativeRotation((Target - CamOff).Rotation());
		Cap->FOVAngle = 31.f;
		Cap->TextureTarget = RT;
		Cap->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
		Cap->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
		Cap->ShowOnlyActors.Add(Foe);
		Cap->ShowOnlyActors.Add(Booth);
		Cap->bCaptureEveryFrame = false;
		Cap->bCaptureOnMovement = false;
		Cap->bAlwaysPersistRenderingState = true;
		Cap->ShowFlags.SetFog(false);
		Cap->ShowFlags.SetVolumetricFog(false);
		Cap->ShowFlags.SetAtmosphere(false);
		Cap->ShowFlags.SetMotionBlur(false);
		Cap->ShowFlags.SetLensFlares(false);
		Cap->PostProcessBlendWeight = 1.f;
		ApplyLook(Cap->PostProcessSettings, true);
		Cap->RegisterComponent();
		Booth->AddInstanceComponent(Cap);
		MurkPortraits.Add(RT);
		MurkCams.Add(Cap);
	}
}
