#include "PrismHUD.h"

#include "GeneralProjectSettings.h"
#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/EngineTypes.h"
#include "Engine/Font.h"
#include "Engine/TextureRenderTarget2D.h"
#include "EngineUtils.h"
#include "Fonts/FontMeasure.h"
#include "Fonts/SlateFontInfo.h"
#include "Framework/Application/SlateApplication.h"
#include "Engine/Texture2D.h"
#include "GlobalRenderResources.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Rendering/SlateRenderer.h"
#include "PrismData.h"
#include "PrismDirector.h"

using namespace PrismConst;

namespace
{
	// ---- palette ----
	const FLinearColor Ink(0.95f, 0.97f, 1.f, 1.f);
	const FLinearColor Dim(0.62f, 0.70f, 0.80f, 1.f);
	const FLinearColor Gold(1.f, 0.80f, 0.30f, 1.f);
	const FLinearColor GoldHi(1.f, 0.95f, 0.72f, 1.f);
	const FLinearColor Cyan(0.45f, 0.90f, 1.f, 1.f);
	const FLinearColor Red(1.f, 0.42f, 0.38f, 1.f);
	const FLinearColor Green(0.45f, 1.f, 0.62f, 1.f);
	const FLinearColor Violet(0.70f, 0.42f, 1.f, 1.f);
	const FLinearColor GlassTop(0.075f, 0.11f, 0.18f, 0.90f);
	const FLinearColor GlassBot(0.018f, 0.026f, 0.06f, 0.93f);
	const FLinearColor RimTop(0.60f, 0.88f, 1.f, 0.85f);
	const FLinearColor RimBot(0.18f, 0.36f, 0.62f, 0.45f);
	const FLinearColor Clear(0.f, 0.f, 0.f, 0.f);
	// Comfort colour-safe cues: blue for good, orange for bad (told apart without red/green vision)
	const FLinearColor SafeGood(0.40f, 0.70f, 1.f, 1.f);
	const FLinearColor SafeBad(1.f, 0.62f, 0.20f, 1.f);
	// a campaign level objective's start card stays up this many seconds of run time
	constexpr float GoalCardSecs = 7.f;

	// The build tag shown on the title screen. The version lives in one place, ProjectVersion in
	// Config/DefaultGame.ini; the installer and Setup.exe read the same line.
	const FString& PrismBuildTag()
	{
		static const FString Tag = FString::Printf(TEXT("v%s"), *GetDefault<UGeneralProjectSettings>()->ProjectVersion);
		return Tag;
	}

	FLinearColor WithA(const FLinearColor& C, float Alpha) { FLinearColor R = C; R.A = Alpha; return R; }
	FLinearColor Mix(const FLinearColor& X, const FLinearColor& Y, float T) { return X + (Y - X) * T; }
	FLinearColor Lit(const FLinearColor& C, float K) { return FLinearColor(FMath::Min(C.R * K, 1.f), FMath::Min(C.G * K, 1.f), FMath::Min(C.B * K, 1.f), C.A); }

	// ---- triangle batch ----
	typedef TArray<FVector2D, TInlineAllocator<48>> FPts;
	TArray<FCanvasUVTri> GTris;

	void Tri(const FVector2D& P0, const FVector2D& P1, const FVector2D& P2, const FLinearColor& C0, const FLinearColor& C1, const FLinearColor& C2)
	{
		FCanvasUVTri& T = GTris.AddDefaulted_GetRef();
		T.V0_Pos = P0; T.V1_Pos = P1; T.V2_Pos = P2;
		T.V0_UV = FVector2D::ZeroVector; T.V1_UV = FVector2D::ZeroVector; T.V2_UV = FVector2D::ZeroVector;
		T.V0_Color = C0; T.V1_Color = C1; T.V2_Color = C2;
	}

	void Quad(const FVector2D& P0, const FVector2D& P1, const FVector2D& P2, const FVector2D& P3,
		const FLinearColor& C0, const FLinearColor& C1, const FLinearColor& C2, const FLinearColor& C3)
	{
		Tri(P0, P1, P2, C0, C1, C2);
		Tri(P0, P2, P3, C0, C2, C3);
	}

	void Flush(UCanvas* Cv)
	{
		if (GTris.Num() == 0) return;
		FCanvasTriangleItem It(GTris, GWhiteTexture);
		It.BlendMode = SE_BLEND_Translucent;
		Cv->DrawItem(It);
		GTris.Reset();
	}

	// ---- outlines ----
	constexpr int32 Arc = 8;
	void RoundPts(float X, float Y, float W, float H, float R, FPts& O)
	{
		O.Reset();
		W = FMath::Max(W, 0.f); H = FMath::Max(H, 0.f);
		R = FMath::Clamp(R, 0.f, FMath::Min(W, H) * 0.5f);
		const FVector2D Cs[4] = { FVector2D(X + W - R, Y + R), FVector2D(X + W - R, Y + H - R), FVector2D(X + R, Y + H - R), FVector2D(X + R, Y + R) };
		for (int32 k = 0; k < 4; ++k)
			for (int32 i = 0; i <= Arc; ++i)
			{
				const float Ang = FMath::DegreesToRadians(-90.f + 90.f * k + 90.f * i / Arc);
				O.Add(Cs[k] + FVector2D(FMath::Cos(Ang), FMath::Sin(Ang)) * R);
			}
	}

	template <typename FA, typename FB>
	void Band(const FPts& In, const FPts& Out, const FA& ColIn, const FB& ColOut)
	{
		const int32 N = FMath::Min(In.Num(), Out.Num());
		for (int32 i = 0; i < N; ++i)
		{
			const int32 j = (i + 1) % N;
			Quad(In[i], In[j], Out[j], Out[i], ColIn(In[i]), ColIn(In[j]), ColOut(Out[j]), ColOut(Out[i]));
		}
	}

	struct FGrad
	{
		FLinearColor Top, Bot;
		float Y0, H;
		FLinearColor operator()(const FVector2D& P) const { return Mix(Top, Bot, FMath::Clamp((float(P.Y) - Y0) / FMath::Max(H, 1.f), 0.f, 1.f)); }
	};
	struct FGradClear
	{
		FGrad G;
		FLinearColor operator()(const FVector2D& P) const { return WithA(G(P), 0.f); }
	};
	struct FFlat
	{
		FLinearColor C;
		FLinearColor operator()(const FVector2D&) const { return C; }
	};

	// ---- shapes ----
	void RRect(UCanvas* Cv, float X, float Y, float W, float H, float R, const FLinearColor& Top, const FLinearColor& Bot, float Feather = 1.f)
	{
		if (W <= 0.f || H <= 0.f) return;
		FPts P; RoundPts(X, Y, W, H, R, P);
		const FGrad G{ Top, Bot, Y, H };
		const FVector2D C(X + W * 0.5f, Y + H * 0.5f);
		const FLinearColor Cc = G(C);
		for (int32 i = 0; i < P.Num(); ++i)
		{
			const int32 j = (i + 1) % P.Num();
			Tri(C, P[i], P[j], Cc, G(P[i]), G(P[j]));
		}
		if (Feather > 0.f)
		{
			FPts Q; RoundPts(X - Feather, Y - Feather, W + 2 * Feather, H + 2 * Feather, R + Feather, Q);
			Band(P, Q, G, FGradClear{ G });
		}
		Flush(Cv);
	}

	void Stroke(UCanvas* Cv, float X, float Y, float W, float H, float R, float T, const FLinearColor& Top, const FLinearColor& Bot)
	{
		if (W <= 2 * T || H <= 2 * T) return;
		const float F = 0.8f;
		FPts O, I, O2, I2;
		RoundPts(X, Y, W, H, R, O);
		RoundPts(X + T, Y + T, W - 2 * T, H - 2 * T, FMath::Max(R - T, 0.f), I);
		RoundPts(X - F, Y - F, W + 2 * F, H + 2 * F, R + F, O2);
		RoundPts(X + T + F, Y + T + F, W - 2 * (T + F), H - 2 * (T + F), FMath::Max(R - T - F, 0.f), I2);
		const FGrad G{ Top, Bot, Y, H };
		Band(I, O, G, G);
		Band(O, O2, G, FGradClear{ G });
		Band(I2, I, FGradClear{ G }, G);
		Flush(Cv);
	}

	// soft halo around a rounded rect (bFill also fills the inside: drop shadows)
	void Halo(UCanvas* Cv, float X, float Y, float W, float H, float R, float Spread, const FLinearColor& C, bool bFill = false)
	{
		FPts P, M, Q;
		RoundPts(X, Y, W, H, R, P);
		RoundPts(X - Spread * 0.35f, Y - Spread * 0.35f, W + Spread * 0.7f, H + Spread * 0.7f, R + Spread * 0.35f, M);
		RoundPts(X - Spread, Y - Spread, W + 2 * Spread, H + 2 * Spread, R + Spread, Q);
		const FLinearColor C1 = WithA(C, C.A * 0.4f);
		Band(P, M, FFlat{ C }, FFlat{ C1 });
		Band(M, Q, FFlat{ C1 }, FFlat{ WithA(C, 0.f) });
		if (bFill)
		{
			const FVector2D Cc(X + W * 0.5f, Y + H * 0.5f);
			for (int32 i = 0; i < P.Num(); ++i) Tri(Cc, P[i], P[(i + 1) % P.Num()], C, C, C);
		}
		Flush(Cv);
	}

	void Shadow(UCanvas* Cv, float X, float Y, float W, float H, float R, float s, float Alpha = 0.5f)
	{
		Halo(Cv, X + 1 * s, Y + 4 * s, W - 2 * s, H - 2 * s, R, 12 * s, FLinearColor(0.f, 0.f, 0.f, Alpha), true);
	}

	void Disc(UCanvas* Cv, float Cx, float Cy, float R, const FLinearColor& In, const FLinearColor& Out, bool bFeather = true)
	{
		if (R <= 0.f) return;
		const int32 N = FMath::Clamp(FMath::RoundToInt(R * 1.2f), 18, 72);
		const FVector2D C(Cx, Cy);
		for (int32 i = 0; i < N; ++i)
		{
			const float A0 = 2.f * PI * i / N, A1 = 2.f * PI * (i + 1) / N;
			const FVector2D D0(FMath::Cos(A0), FMath::Sin(A0)), D1(FMath::Cos(A1), FMath::Sin(A1));
			Tri(C, C + D0 * R, C + D1 * R, In, Out, Out);
			if (bFeather) Quad(C + D0 * R, C + D1 * R, C + D1 * (R + 1.f), C + D0 * (R + 1.f), Out, Out, WithA(Out, 0.f), WithA(Out, 0.f));
		}
		Flush(Cv);
	}

	void Ring(UCanvas* Cv, float Cx, float Cy, float R0, float R1, const FLinearColor& C0, const FLinearColor& C1)
	{
		const int32 N = FMath::Clamp(FMath::RoundToInt(R1 * 1.2f), 18, 72);
		const FVector2D C(Cx, Cy);
		for (int32 i = 0; i < N; ++i)
		{
			const float A0 = 2.f * PI * i / N, A1 = 2.f * PI * (i + 1) / N;
			const FVector2D D0(FMath::Cos(A0), FMath::Sin(A0)), D1(FMath::Cos(A1), FMath::Sin(A1));
			Quad(C + D0 * R0, C + D1 * R0, C + D1 * R1, C + D0 * R1, C0, C0, C1, C1);
		}
		Flush(Cv);
	}

	// thick line with soft edges, colour blending from A to B
	void Seg(UCanvas* Cv, const FVector2D& A, const FVector2D& B, float T, const FLinearColor& Ca, const FLinearColor& Cb, bool bFlush = true)
	{
		const FVector2D Dir = (B - A).GetSafeNormal();
		const FVector2D N(-Dir.Y, Dir.X);
		const FVector2D H = N * (T * 0.5f), F = N * (T * 0.5f + 0.8f);
		Quad(A + H, B + H, B - H, A - H, Ca, Cb, Cb, Ca);
		Quad(A + F, B + F, B + H, A + H, WithA(Ca, 0.f), WithA(Cb, 0.f), Cb, Ca);
		Quad(A - H, B - H, B - F, A - F, Ca, Cb, WithA(Cb, 0.f), WithA(Ca, 0.f));
		if (bFlush) Flush(Cv);
	}

	void VRect(UCanvas* Cv, float X, float Y, float W, float H, const FLinearColor& Top, const FLinearColor& Bot)
	{
		Quad(FVector2D(X, Y), FVector2D(X + W, Y), FVector2D(X + W, Y + H), FVector2D(X, Y + H), Top, Top, Bot, Bot);
		Flush(Cv);
	}

	void HRect(UCanvas* Cv, float X, float Y, float W, float H, const FLinearColor& L, const FLinearColor& R)
	{
		Quad(FVector2D(X, Y), FVector2D(X + W, Y), FVector2D(X + W, Y + H), FVector2D(X, Y + H), L, R, R, L);
		Flush(Cv);
	}

	// horizontal hairline that fades out at both ends
	void FadeLine(UCanvas* Cv, float X0, float X1, float Y, float T, const FLinearColor& C)
	{
		const float M = (X0 + X1) * 0.5f;
		HRect(Cv, X0, Y - T * 0.5f, M - X0, T, WithA(C, 0.f), C);
		HRect(Cv, M, Y - T * 0.5f, X1 - M, T, C, WithA(C, 0.f));
	}

	// four-facet gem (buttons, bullets)
	void Gem(UCanvas* Cv, float Cx, float Cy, float R, const FLinearColor& C)
	{
		const FVector2D Ce(Cx, Cy), T(Cx, Cy - R), Rt(Cx + R * 0.72f, Cy), B(Cx, Cy + R), L(Cx - R * 0.72f, Cy);
		const FLinearColor Hi = Lit(C, 1.6f), Mid = C, Lo = Lit(C, 0.5f), Lo2 = Lit(C, 0.75f);
		Tri(Ce, L, T, WithA(GoldHi, C.A), Hi, Hi);
		Tri(Ce, T, Rt, Mid, Mid, Lit(C, 0.9f));
		Tri(Ce, Rt, B, Lo, Lo, Lo);
		Tri(Ce, B, L, Lo2, Lo2, Lo2);
		Flush(Cv);
	}

	// four-point twinkle
	void Twinkle(UCanvas* Cv, float Cx, float Cy, float R, const FLinearColor& C)
	{
		const FVector2D Ce(Cx, Cy);
		const float W = R * 0.16f;
		const FVector2D Dirs[4] = { FVector2D(0, -1), FVector2D(1, 0), FVector2D(0, 1), FVector2D(-1, 0) };
		for (int32 i = 0; i < 4; ++i)
		{
			const FVector2D D = Dirs[i], N(-D.Y, D.X);
			Tri(Ce + N * W, Ce + D * R, Ce - N * W, C, WithA(C, 0.f), C);
		}
		Flush(Cv);
		Disc(Cv, Cx, Cy, R * 0.35f, WithA(FLinearColor::White, C.A), WithA(C, 0.f), false);
	}

	// glowing badge (glow counter)
	void GlowBadge(UCanvas* Cv, float Cx, float Cy, float R, float Time)
	{
		Disc(Cv, Cx, Cy, R * 2.0f, WithA(Gold, 0.38f), WithA(Gold, 0.f), false);
		const FVector2D C(Cx, Cy);
		const int32 Rays = 12;
		for (int32 i = 0; i < Rays; ++i)
		{
			const float A = Time * 0.35f + 2.f * PI * i / Rays;
			const float Len = (i % 2 == 0 ? 1.62f : 1.38f) * R;
			const FVector2D D(FMath::Cos(A), FMath::Sin(A)), N(-D.Y, D.X);
			Tri(C + D * R * 0.85f + N * R * 0.2f, C + D * Len, C + D * R * 0.85f - N * R * 0.2f, WithA(Gold, 0.95f), WithA(GoldHi, 0.f), WithA(Gold, 0.95f));
		}
		Flush(Cv);
		Disc(Cv, Cx, Cy, R, GoldHi, FLinearColor(1.f, 0.62f, 0.12f, 1.f));
		Ring(Cv, Cx, Cy, R - 1.5f, R + 0.5f, WithA(FLinearColor(1.f, 0.55f, 0.1f), 0.9f), WithA(FLinearColor(1.f, 0.55f, 0.1f), 0.f));
		Disc(Cv, Cx - R * 0.32f, Cy - R * 0.34f, R * 0.38f, WithA(FLinearColor::White, 0.75f), WithA(FLinearColor::White, 0.f), false);
	}

	// small coin for costs
	void Coin(UCanvas* Cv, float Cx, float Cy, float R)
	{
		Disc(Cv, Cx, Cy, R * 1.9f, WithA(Gold, 0.3f), WithA(Gold, 0.f), false);
		Disc(Cv, Cx, Cy, R, GoldHi, FLinearColor(0.95f, 0.6f, 0.12f, 1.f));
		Disc(Cv, Cx - R * 0.3f, Cy - R * 0.32f, R * 0.4f, WithA(FLinearColor::White, 0.8f), WithA(FLinearColor::White, 0.f), false);
	}

	// big faceted prism for the title
	void PrismEmblem(UCanvas* Cv, float Cx, float Cy, float R, float Time)
	{
		const FVector2D C(Cx, Cy);
		for (int32 i = 0; i < 16; ++i)
		{
			const float A = Time * 0.12f + 2.f * PI * i / 16.f;
			const FVector2D D(FMath::Cos(A), FMath::Sin(A)), N(-D.Y, D.X);
			const float Len = R * (i % 2 ? 2.4f : 3.1f);
			Tri(C + N * R * 0.14f, C + D * Len, C - N * R * 0.14f, WithA(Cyan, 0.16f), WithA(Cyan, 0.f), WithA(Cyan, 0.16f));
		}
		Flush(Cv);
		Disc(Cv, Cx, Cy, R * 2.1f, WithA(Cyan, 0.30f), WithA(Violet, 0.f), false);

		auto P = [&](float x, float y) { return FVector2D(Cx + x * R, Cy + y * R); };
		const FVector2D TL = P(-0.55f, -0.62f), TR = P(0.55f, -0.62f), GL = P(-1.f, -0.16f), GR = P(1.f, -0.16f);
		const FVector2D A = P(-0.32f, -0.16f), B = P(0.32f, -0.16f), K = P(0.f, 1.f);
		const FLinearColor C0(0.80f, 1.f, 1.f, 1.f), C1(0.35f, 0.85f, 1.f, 1.f), C2(0.55f, 0.45f, 1.f, 1.f), C3(0.95f, 0.45f, 0.95f, 1.f);
		const FLinearColor C4(0.20f, 0.45f, 0.95f, 1.f), C5(0.12f, 0.20f, 0.55f, 1.f), C6(1.f, 0.85f, 0.45f, 1.f);
		Quad(TL, TR, B, A, FLinearColor::White, C0, C1, C0);
		Tri(GL, TL, A, C1, C0, C2);
		Tri(TR, GR, B, C0, C3, C1);
		Tri(GL, A, K, C2, C1, C5);
		Tri(A, B, K, C1, C6, C4);
		Tri(B, GR, K, C1, C3, C5);
		Flush(Cv);
		const FVector2D Rim[6] = { TL, TR, GR, K, GL, TL };
		for (int32 i = 0; i < 5; ++i) Seg(Cv, Rim[i], Rim[i + 1], 1.5f, WithA(FLinearColor::White, 0.75f), WithA(FLinearColor::White, 0.45f), false);
		Seg(Cv, GL, GR, 1.f, WithA(FLinearColor::White, 0.5f), WithA(FLinearColor::White, 0.5f), false);
		Flush(Cv);
		const float Tw = 0.6f + 0.4f * FMath::Sin(Time * 2.3f);
		Twinkle(Cv, TR.X - R * 0.1f, TR.Y + R * 0.05f, R * 0.55f * Tw, WithA(FLinearColor::White, 0.9f * Tw));
	}

	// gilded filigree around a panel: corner brackets with an inner curl, a gem on each corner,
	// a crest at the top centre, and corner twinkles that light up in turn
	void Ornate(UCanvas* Cv, float X, float Y, float W, float H, float s, const FLinearColor& C, float Time, bool bCrest = true)
	{
		const float O = 4.f * s, L = FMath::Min(26.f * s, FMath::Min(W, H) * 0.32f);
		const FVector2D Cn[4] = { FVector2D(X - O, Y - O), FVector2D(X + W + O, Y - O), FVector2D(X + W + O, Y + H + O), FVector2D(X - O, Y + H + O) };
		const FVector2D Dx[4] = { FVector2D(1, 0), FVector2D(-1, 0), FVector2D(-1, 0), FVector2D(1, 0) };
		const FVector2D Dy[4] = { FVector2D(0, 1), FVector2D(0, 1), FVector2D(0, -1), FVector2D(0, -1) };
		const FLinearColor Hi = WithA(Lit(C, 1.35f), C.A), Lo = WithA(C, 0.f), Mid = WithA(C, C.A * 0.55f);
		for (int32 k = 0; k < 4; ++k)
		{
			Seg(Cv, Cn[k], Cn[k] + Dx[k] * L, 1.7f * s, Hi, Lo, false);
			Seg(Cv, Cn[k], Cn[k] + Dy[k] * L, 1.7f * s, Hi, Lo, false);
			const FVector2D In = Cn[k] + (Dx[k] + Dy[k]) * 3.5f * s;
			Seg(Cv, In, In + Dx[k] * L * 0.55f, 0.9f * s, Mid, Lo, false);
			Seg(Cv, In, In + Dy[k] * L * 0.55f, 0.9f * s, Mid, Lo, false);
			// a small leaf where the bracket ends
			const FVector2D Tip = Cn[k] + Dx[k] * L * 0.62f, N = Dy[k] * 3.f * s;
			Tri(Tip - Dx[k] * 4.f * s, Tip + N, Tip + Dx[k] * 4.f * s, Mid, Hi, Mid);
		}
		Flush(Cv);
		for (int32 k = 0; k < 4; ++k)
		{
			Disc(Cv, float(Cn[k].X), float(Cn[k].Y), 7.f * s, WithA(C, C.A * 0.35f), WithA(C, 0.f), false);
			Gem(Cv, float(Cn[k].X), float(Cn[k].Y), 4.2f * s, C);
			const float Tw = FMath::Pow(FMath::Max(0.f, FMath::Sin(Time * 1.6f + k * 1.57f)), 10.f);
			if (Tw > 0.04f) Twinkle(Cv, float(Cn[k].X), float(Cn[k].Y), 11.f * s * Tw, WithA(FLinearColor::White, Tw * C.A));
		}
		if (bCrest && W > 120.f * s)
		{
			const float Cx = X + W * 0.5f, Cy = Y - O;
			FadeLine(Cv, Cx - 46.f * s, Cx - 8.f * s, Cy, 1.3f * s, Hi);
			FadeLine(Cv, Cx + 8.f * s, Cx + 46.f * s, Cy, 1.3f * s, Hi);
			Disc(Cv, Cx, Cy, 10.f * s, WithA(C, C.A * 0.4f), WithA(C, 0.f), false);
			Gem(Cv, Cx, Cy, 6.f * s, C);
		}
	}

	// a point that walks round a rectangle's edge, T in 0..1
	FVector2D Perim(float X, float Y, float W, float H, float T)
	{
		const float P = 2.f * (W + H);
		float D = FMath::Frac(T) * P;
		if (D < W) return FVector2D(X + D, Y);
		D -= W; if (D < H) return FVector2D(X + W, Y + D);
		D -= H; if (D < W) return FVector2D(X + W - D, Y + H);
		D -= W; return FVector2D(X, Y + H - D);
	}

	// a small padlock: rounded body with a keyhole and an arched shackle, centred at (Cx, Cy)
	void Padlock(UCanvas* Cv, float Cx, float Cy, float R, const FLinearColor& C)
	{
		const float Sw = R * 0.62f, St = R * 0.22f;
		FVector2D Prev(Cx - Sw, Cy - R * 0.25f);
		for (int32 k = 1; k <= 10; ++k)
		{
			const float A = PI * (1.f - k / 10.f);
			const FVector2D Nx(Cx + Sw * FMath::Cos(A), Cy - R * 0.25f - Sw * FMath::Sin(A));
			Seg(Cv, Prev, Nx, St, WithA(C, 0.95f), WithA(C, 0.95f), false);
			Prev = Nx;
		}
		Seg(Cv, FVector2D(Cx - Sw, Cy), FVector2D(Cx - Sw, Cy - R * 0.25f), St, WithA(C, 0.95f), WithA(C, 0.95f), false);
		Seg(Cv, FVector2D(Cx + Sw, Cy - R * 0.25f), FVector2D(Cx + Sw, Cy), St, WithA(C, 0.95f), WithA(C, 0.95f));
		RRect(Cv, Cx - R, Cy - R * 0.05f, R * 2.f, R * 1.45f, R * 0.3f, Lit(C, 1.2f), Mix(C, FLinearColor(0.4f, 0.25f, 0.05f), 0.45f));
		Disc(Cv, Cx, Cy + R * 0.55f, R * 0.22f, FLinearColor(0.08f, 0.05f, 0.02f, 0.95f), FLinearColor(0.08f, 0.05f, 0.02f, 0.9f), false);
	}

	// fill the square corners of a rectangle outside a rounded rect (rounds off pictures)
	void CornerMask(UCanvas* Cv, float X, float Y, float W, float H, float R, const FLinearColor& Top, const FLinearColor& Bot)
	{
		FPts P; RoundPts(X, Y, W, H, R, P);
		const FGrad G{ Top, Bot, Y, H };
		const FVector2D Corner[4] = { FVector2D(X + W, Y), FVector2D(X + W, Y + H), FVector2D(X, Y + H), FVector2D(X, Y) };
		for (int32 k = 0; k < 4; ++k)
			for (int32 i = 0; i < Arc; ++i)
			{
				const FVector2D& P0 = P[k * (Arc + 1) + i];
				const FVector2D& P1 = P[k * (Arc + 1) + i + 1];
				Tri(Corner[k], P0, P1, G(Corner[k]), G(P0), G(P1));
			}
		Flush(Cv);
	}

	FSlateFontInfo MakeFont(const UFont* F, float Size, bool bBold)
	{
		return FSlateFontInfo(F, FMath::Max(1.f, FMath::RoundToFloat(Size * 2.f) * 0.5f), bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular")));
	}

	FString KeyFor(int32 i) { return PrismData::CardKeyLabel(i); }

	// three rising bars centred on Cx, standing on Bottom; Level 0..2 lights 1..3 of them
	void LevelBars(UCanvas* Cv, float Cx, float Bottom, float BarW, float Gap, int32 Level, const FLinearColor& On, const FLinearColor& Off)
	{
		const float X0 = Cx - (BarW * 3 + Gap * 2) * 0.5f;
		for (int32 k = 0; k < 3; ++k)
		{
			const float Bh = BarW * (1.2f + k * 0.9f);
			const FLinearColor& C = k <= Level ? On : Off;
			VRect(Cv, X0 + k * (BarW + Gap), Bottom - Bh, BarW, Bh, C, C);
		}
	}
}

APrismDirector* APrismHUD::FindDirector()
{
	if (Cached.IsValid()) return Cached.Get();
	for (TActorIterator<APrismDirector> It(GetWorld()); It; ++It) { Cached = *It; break; }
	return Cached.Get();
}

// ---------------------------------------------------------------- text

FVector2D APrismHUD::Measure(const FString& S, float Px, bool bBold)
{
	if (bCrisp)
	{
		const FVector2D M = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(FStringView(S), MakeFont(Font, Px * TextMul * SizePerPx, bBold), 1.f);
		return M;
	}
	float W = 0.f, H = 0.f;
	GetTextSize(S, W, H, Font, Px * TextMul / FontBaseH);
	return FVector2D(W, H);
}

float APrismHUD::TxtWidth(const FString& S, float Px, bool bBold)
{
	return float(Measure(S, Px, bBold).X);
}

void APrismHUD::RawText(const FString& S, float X, float Y, float Px, const FLinearColor& C, bool bBold)
{
	if (bCrisp)
	{
		FCanvasTextItem It(FVector2D(X, Y), FText::FromString(S), MakeFont(Font, Px * TextMul * SizePerPx, bBold), C);
		Canvas->DrawItem(It);
	}
	else DrawText(S, C, X, Y, Font, Px * TextMul / FontBaseH);
}

void APrismHUD::Txt(const FString& S, float X, float Y, float Px, const FLinearColor& C, int32 Align, bool bBold, float ShadowA)
{
	if (S.IsEmpty() || C.A <= 0.f) return;
	const FVector2D Sz = Measure(S, Px, bBold);
	float x = X;
	if (Align == 1) x -= float(Sz.X) * 0.5f;
	else if (Align == 2) x -= float(Sz.X);
	x = FMath::RoundToFloat(x);
	const float y = FMath::RoundToFloat(Y - float(Sz.Y) * 0.5f);
	if (ShadowA > 0.f)
	{
		const float Off = FMath::Max(1.f, FMath::RoundToFloat(Px * 0.07f));
		RawText(S, x, y + Off, Px, FLinearColor(0.f, 0.01f, 0.03f, ShadowA * C.A), bBold);
	}
	RawText(S, x, y, Px, C, bBold);
}

void APrismHUD::TxtMono(const FString& S, float X, float Y, float Px, const FLinearColor& C, int32 Align, bool bBold, float ShadowA)
{
	if (S.IsEmpty() || C.A <= 0.f) return;
	auto IsDigit = [](TCHAR Ch) { return Ch >= '0' && Ch <= '9'; };
	// one fixed cell per digit (the widest digit's advance); other glyphs keep their own width
	const float Cell = float(Measure(TEXT("0"), Px, bBold).X);
	float Total = 0.f;
	for (TCHAR Ch : S)
	{
		FString G; G.AppendChar(Ch);
		Total += IsDigit(Ch) ? Cell : float(Measure(G, Px, bBold).X);
	}
	float x = X;
	if (Align == 1) x -= Total * 0.5f;
	else if (Align == 2) x -= Total;
	for (TCHAR Ch : S)
	{
		FString G; G.AppendChar(Ch);
		const float Gw = float(Measure(G, Px, bBold).X);
		if (IsDigit(Ch))
		{
			Txt(G, x + (Cell - Gw) * 0.5f, Y, Px, C, 0, bBold, ShadowA);  // centre the digit in its cell
			x += Cell;
		}
		else
		{
			Txt(G, x, Y, Px, C, 0, bBold, ShadowA);
			x += Gw;
		}
	}
}

void APrismHUD::TxtGlow(const FString& S, float X, float Y, float Px, const FLinearColor& C, const FLinearColor& GlowC, float Radius, int32 Align)
{
	if (S.IsEmpty()) return;
	const FVector2D Sz = Measure(S, Px, true);
	float x = X;
	if (Align == 1) x -= float(Sz.X) * 0.5f;
	else if (Align == 2) x -= float(Sz.X);
	x = FMath::RoundToFloat(x);
	const float y = FMath::RoundToFloat(Y - float(Sz.Y) * 0.5f);
	// soft bloom: two rings of faint copies
	for (int32 Lvl = 2; Lvl >= 1; --Lvl)
	{
		const float Rr = Radius * Lvl * 0.5f;
		for (int32 i = 0; i < 8; ++i)
		{
			const float A = 2.f * PI * i / 8.f;
			RawText(S, x + FMath::Cos(A) * Rr, y + FMath::Sin(A) * Rr, Px, WithA(GlowC, GlowC.A * (Lvl == 2 ? 0.07f : 0.13f)), true);
		}
	}
	const float Off = FMath::Max(1.f, FMath::RoundToFloat(Px * 0.05f));
	RawText(S, x, y + Off * 1.5f, Px, FLinearColor(0.f, 0.f, 0.02f, 0.65f * C.A), true);
	RawText(S, x, y, Px, C, true);
}

// ---------------------------------------------------------------- widgets

void APrismHUD::Glass(float X, float Y, float W, float H, float R, float s, const FLinearColor& Rt, const FLinearColor& Rb, const FLinearColor& Tint, bool bShadow)
{
	if (bShadow) Shadow(Canvas, X, Y, W, H, R, s, 0.5f);
	const float Tk = FMath::Clamp(Tint.A, 0.f, 1.f);
	const FLinearColor Top = Mix(GlassTop, WithA(Tint, GlassTop.A), Tk * 0.55f);
	const FLinearColor Bot = Mix(GlassBot, WithA(Lit(Tint, 0.35f), GlassBot.A), Tk * 0.4f);
	RRect(Canvas, X, Y, W, H, R, Top, Bot);
	// gloss on the upper half
	RRect(Canvas, X + 1.5f * s, Y + 1.5f * s, W - 3 * s, H * 0.46f, FMath::Max(R - 1.5f * s, 0.f), WithA(FLinearColor::White, 0.09f), WithA(FLinearColor::White, 0.f), 0.f);
	// a slanted light sheen crosses the panel every few seconds (kept to the straight middle so it never leaks past the corners)
	{
		const float Lx = X + R, Rx = X + W - R, Span = Rx - Lx;
		const float T = FMath::Frac(Now / 6.5f + X * 0.00071f + Y * 0.00043f);
		if (Span > 10.f * s && T < 0.3f)
		{
			const float K = T / 0.3f, Bw = FMath::Min(34.f * s, Span * 0.4f), Slant = H * 0.45f;
			const float Bx = Lx - Bw - Slant + (Span + Bw * 2.f + Slant) * K;
			const float A = 0.13f * FMath::Sin(K * PI);
			auto Cl = [&](float V) { return FMath::Clamp(V, Lx, Rx); };
			const float Y0 = Y + 1.5f * s, Y1 = Y + H - 1.5f * s;
			const FLinearColor C0 = WithA(FLinearColor::White, 0.f), C1 = WithA(FLinearColor::White, A);
			Quad(FVector2D(Cl(Bx + Slant), Y0), FVector2D(Cl(Bx + Slant + Bw * 0.5f), Y0), FVector2D(Cl(Bx + Bw * 0.5f), Y1), FVector2D(Cl(Bx), Y1), C0, C1, C1, C0);
			Quad(FVector2D(Cl(Bx + Slant + Bw * 0.5f), Y0), FVector2D(Cl(Bx + Slant + Bw), Y0), FVector2D(Cl(Bx + Bw), Y1), FVector2D(Cl(Bx + Bw * 0.5f), Y1), C1, C0, C0, C1);
			Flush(Canvas);
		}
	}
	Stroke(Canvas, X, Y, W, H, R, FMath::Max(1.f, 1.1f * s), Rt, Rb);
	// a thin inner bevel line for a cut-glass edge
	if (W > 40.f * s && H > 20.f * s)
		Stroke(Canvas, X + 2.5f * s, Y + 2.5f * s, W - 5.f * s, H - 5.f * s, FMath::Max(R - 2.5f * s, 0.f), 1.f, WithA(FLinearColor::White, 0.10f), WithA(FLinearColor::White, 0.02f));
}

void APrismHUD::Button(const FBox2D& B, const FString& Label, const FString& Sub, const FLinearColor& Accent, float s, int32 Hot)
{
	APrismDirector* D = FindDirector();
	const bool bHot = Hot >= 0 ? Hot > 0 : (D && !D->bAutomated && B.IsInside(D->Mouse));
	const FVector2D Sz = B.GetSize();
	const float R = float(Sz.Y) * 0.5f;
	const float X = float(B.Min.X), Y = float(B.Min.Y), W = float(Sz.X), H = float(Sz.Y);
	if (bHot) Halo(Canvas, X, Y, W, H, R, 14 * s, WithA(Accent, 0.35f));
	Glass(X, Y, W, H, R, s, bHot ? GoldHi : RimTop, bHot ? WithA(Gold, 0.7f) : RimBot, WithA(Accent, bHot ? 0.55f : 0.18f));
	// accent tint over the whole button, rounded ends included
	RRect(Canvas, X + 1.5f * s, Y + 1.5f * s, W - 3 * s, H - 3 * s, FMath::Max(R - 1.5f * s, 0.f), WithA(Accent, bHot ? 0.22f : 0.11f), WithA(Accent, bHot ? 0.14f : 0.06f));
	const float Cx = float(B.GetCenter().X), Cy = float(B.GetCenter().Y);
	const float GemX = X + R + 2 * s;
	Disc(Canvas, GemX, Cy, 17 * s, WithA(Accent, 0.35f), WithA(Accent, 0.f), false);
	Gem(Canvas, GemX, Cy, 11 * s, Accent);
	if (Sub.IsEmpty())
		Txt(Label, Cx + 10 * s, Cy, 20 * s, Ink, 1, true);
	else
	{
		Txt(Label, GemX + 22 * s, Cy, 20 * s, Ink, 0, true);
		Txt(Sub, X + W - (bHot ? 40 : 24) * s, Cy + 1 * s, 12.5f * s, bHot ? GoldHi : Dim, 2);
	}
	if (bHot)
	{
		const float Ax = X + W - 24 * s + FMath::Sin(Now * 6.f) * 2 * s;
		Seg(Canvas, FVector2D(Ax - 4 * s, Cy - 7 * s), FVector2D(Ax + 3 * s, Cy), 2.5f * s, GoldHi, GoldHi, false);
		Seg(Canvas, FVector2D(Ax + 3 * s, Cy), FVector2D(Ax - 4 * s, Cy + 7 * s), 2.5f * s, GoldHi, GoldHi);
	}
}

void APrismHUD::KeyCap(float X, float Y, const FString& Key, float s, float& OutW)
{
	const float H = 17 * s;
	const float W = FMath::Max(H, TxtWidth(Key, 10 * s, true) + 10 * s);
	RRect(Canvas, X, Y - H * 0.5f + 1.5f * s, W, H, 4 * s, FLinearColor(0.f, 0.f, 0.f, 0.55f), FLinearColor(0.f, 0.f, 0.f, 0.55f));
	RRect(Canvas, X, Y - H * 0.5f, W, H, 4 * s, FLinearColor(0.20f, 0.25f, 0.34f, 0.95f), FLinearColor(0.08f, 0.10f, 0.15f, 0.95f));
	Stroke(Canvas, X, Y - H * 0.5f, W, H, 4 * s, 1.f, WithA(FLinearColor::White, 0.35f), WithA(FLinearColor::White, 0.08f));
	Txt(Key, X + W * 0.5f, Y, 10 * s, Ink, 1, true, 0.f);
	OutW = W;
}

// ---------------------------------------------------------------- frame

float APrismHUD::ReserveCenter(float PrefTop, float Height, float s)
{
	const float Top = FMath::Max(PrefTop, CenterCursor);
	CenterCursor = Top + Height + 8 * s;
	return Top;
}

// One pass per frame, before anything draws: each centre banner that will show this frame takes its band
// in priority order (watch, level objective, combo pill, banner, boss shout, "Interrupted!", combo text). Each keeps its
// usual spot when that is free and is pushed down below the band above it when it is not.
void APrismHUD::LayoutCenter(APrismDirector* D, float s)
{
	const float Ht = Canvas->ClipY;
	CenterCursor = 0.f;
	for (float& T : CenterTop) T = -1.f;
	const bool bPlay = D->Phase == EPhase::Playing;
	if (bPlay && D->Mode == EMode::Survival && !D->bRespite && D->SurvBannerLeft > 0.f) CenterTop[CsWatch] = ReserveCenter(Ht * 0.16f, 64 * s, s);
	if (bPlay && D->GoalLevel() && D->RunTime < GoalCardSecs) CenterTop[CsGoal] = ReserveCenter(Ht * 0.16f, 66 * s, s);
	if (bPlay && D->ComboCount >= 2) CenterTop[CsComboPill] = ReserveCenter(Ht * 0.155f, 30 * s, s);
	if (bPlay && D->BannerLeft > 0.f && !D->Banner.IsEmpty()) CenterTop[CsBanner] = ReserveCenter(Ht * 0.3f - 25 * s, 50 * s, s);
	if (D->BossShoutLeft > 0.f && !D->BossShout.IsEmpty()) CenterTop[CsShout] = ReserveCenter(Ht * 0.3f + 25 * s, 38 * s, s);
	if (D->InterruptLeft > 0.f) CenterTop[CsInterrupt] = ReserveCenter(Ht * 0.3f + 24 * s, 40 * s, s);
	if (bPlay && D->ComboShowLeft > 0.f && D->ComboShown >= 3) CenterTop[CsComboText] = ReserveCenter(Ht * 0.42f - 22 * s, 44 * s, s);
}

void APrismHUD::NoteCenter(APrismDirector* D, float X, float Y, float W, float H)
{
	D->HudCenterRects.Add(FBox2D(FVector2D(X, Y), FVector2D(X + W, Y + H)));
}

void APrismHUD::DrawHUD()
{
	Super::DrawHUD();
	APrismDirector* D = FindDirector();
	if (!D || !Canvas || !GEngine) return;

	Font = GEngine->GetMediumFont();
	if (!Font) return;
	float W0 = 0.f, H0 = 0.f;
	GetTextSize(TEXT("Ag"), W0, H0, Font, 1.f);
	FontBaseH = H0 > 1.f ? H0 : 16.f;
	bCrisp = false;
	if (Font->FontCacheType == EFontCacheType::Runtime && FSlateApplication::IsInitialized() && FSlateApplication::Get().GetRenderer())
	{
		const FVector2D M = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(FStringView(TEXT("Ag")), MakeFont(Font, 100.f, false), 1.f);
		if (M.Y > 1.f) { SizePerPx = 100.f / float(M.Y); bCrisp = true; }
	}
	Now = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.f;
	TextMul = D->TextScale();

	D->ViewSize = FVector2D(Canvas->ClipX, Canvas->ClipY);
	const float s = D->UiScale();
	D->HudCenterRects.Reset();

	if (D->Phase == EPhase::Title)
	{
		DrawTitle(D, s);
		if (D->bHelp) DrawHelp(D, s);
		else if (D->bScores) DrawScores(D, s);
		else if (D->bGraphics) DrawGraphics(D, s);
		else if (D->bDifficulty) DrawDifficulty(D, s);
		else if (D->bPuzzle) DrawPuzzle(D, s);
		else if (D->bCampaign) DrawCampaign(D, s);
		else if (D->bShop) DrawShop(D, s);
		else if (D->bModes) DrawModes(D, s);
		else if (D->bGeode) DrawGeode(D, s);
		else if (D->bWardrobe) DrawWardrobe(D, s);
		// a save that could not be read (nor its .bak), or one from a newer build: one line, on top of everything
		const FString& Note = APrismDirector::SaveNotice();
		if (!Note.IsEmpty())
		{
			const float Px = 13 * s, Pw = Measure(Note, Px, true).X + 40 * s, Ph = 30 * s;
			const float X = (Canvas->ClipX - Pw) * 0.5f, Y = 12 * s;
			Glass(X, Y, Pw, Ph, Ph * 0.5f, s, WithA(Red, 0.85f), WithA(Red, 0.3f), WithA(Red, 0.22f));
			Txt(Note, X + Pw * 0.5f, Y + Ph * 0.5f, Px, FLinearColor(1.f, 0.9f, 0.86f, 1.f), 1, true);
		}
		return;
	}

	LayoutCenter(D, s);
	DrawAtmosphere(D, s);
	DrawWorldBits(D, s);
	DrawFog(D, s);
	DrawRules(D, s);
	DrawTrial(D, s);
	DrawGoal(D, s);
	DrawJuice(D, s);
	DrawTopBar(D, s);
	DrawLockTelegraphs(D, s);
	DrawItems(D, s);
	DrawProgress(D, s);
	DrawFooter(D, s);
	DrawBanner(D, s);
	DrawCardTip(D, s);
	DrawFieldTip(D, s);
	DrawFoeCallout(D, s);
	DrawFusionReveal(D, s);
	DrawCoach(D, s);
	DrawVigil(D, s);

	if (D->bHelp) DrawHelp(D, s);
	else if (D->bBook) DrawBook(D, s);
	else if (D->bGraphics) DrawGraphics(D, s);   // the pause menu's Options row
	else if (D->bPaused && (D->RunConfirm == APrismDirector::EConfirm::None || D->bConfirmFromPause)) DrawPause(D, s);
	if (D->RunConfirm != APrismDirector::EConfirm::None) DrawConfirm(D, s);
	if (D->Phase == EPhase::Won || D->Phase == EPhase::Lost) DrawEnd(D, s);
}

// ---------------------------------------------------------------- title

void APrismHUD::DrawTitle(APrismDirector* D, float s)
{
	const float Wd = Canvas->ClipX, Ht = Canvas->ClipY;
	// cinematic backdrop: darker top and bottom, soft side vignette, the live garden in between
	VRect(Canvas, 0, 0, Wd, Ht * 0.55f, FLinearColor(0.005f, 0.01f, 0.03f, 0.78f), FLinearColor(0.005f, 0.01f, 0.03f, 0.25f));
	VRect(Canvas, 0, Ht * 0.55f, Wd, Ht * 0.45f, FLinearColor(0.005f, 0.01f, 0.03f, 0.25f), FLinearColor(0.005f, 0.01f, 0.03f, 0.85f));
	HRect(Canvas, 0, 0, Wd * 0.22f, Ht, FLinearColor(0.f, 0.f, 0.02f, 0.55f), Clear);
	HRect(Canvas, Wd * 0.78f, 0, Wd * 0.22f, Ht, Clear, FLinearColor(0.f, 0.f, 0.02f, 0.55f));
	DrawAtmosphere(D, s);

	const float Cx = Wd * 0.5f, Cy = Ht * 0.5f;
	// rising gold dust behind the title, each mote on its own slow drift
	for (int32 i = 0; i < 46; ++i)
	{
		const float Hs = FMath::Frac(FMath::Sin(i * 12.9898f) * 43758.5453f);
		const float Hs2 = FMath::Frac(FMath::Sin(i * 78.233f) * 12543.1234f);
		const float Sp = 0.035f + 0.05f * Hs2;
		const float T = FMath::Frac(Now * Sp + Hs);
		const float Mx = Cx + (Hs - 0.5f) * 760.f * s + FMath::Sin(Now * 0.7f + i) * 14.f * s;
		const float My = Cy - 40.f * s - T * 330.f * s;
		const float A = FMath::Sin(T * PI) * (0.35f + 0.4f * Hs2);
		const float Rr = (1.4f + 2.2f * Hs2) * s;
		Disc(Canvas, Mx, My, Rr * 3.2f, WithA(Gold, A * 0.25f), WithA(Gold, 0.f), false);
		Disc(Canvas, Mx, My, Rr, WithA(GoldHi, A), WithA(Gold, A * 0.4f));
	}
	// emblem with a soft aura and three gems on an orbit
	{
		const float Ey = Cy - 232 * s;
		Disc(Canvas, Cx, Ey, 80 * s, WithA(Cyan, 0.16f + 0.05f * FMath::Sin(Now * 1.3f)), WithA(Cyan, 0.f), false);
		for (int32 k = 0; k < 3; ++k)
		{
			const float Ang = Now * 0.8f + k * (2.f * PI / 3.f);
			const float Ox = Cx + FMath::Cos(Ang) * 52.f * s, Oy = Ey + FMath::Sin(Ang) * 17.f * s;
			if (FMath::Sin(Ang) < 0.f) continue;   // behind the emblem: drawn later in front only
			const FLinearColor Gc = k == 0 ? Gold : (k == 1 ? Cyan : Violet);
			Disc(Canvas, Ox, Oy, 9 * s, WithA(Gc, 0.35f), WithA(Gc, 0.f), false);
		}
		PrismEmblem(Canvas, Cx, Ey, 30 * s, Now);
		for (int32 k = 0; k < 3; ++k)
		{
			const float Ang = Now * 0.8f + k * (2.f * PI / 3.f);
			const float Ox = Cx + FMath::Cos(Ang) * 52.f * s, Oy = Ey + FMath::Sin(Ang) * 17.f * s;
			const FLinearColor Gc = k == 0 ? Gold : (k == 1 ? Cyan : Violet);
			const float Depth = 0.55f + 0.45f * FMath::Sin(Ang);
			Disc(Canvas, Ox, Oy, 10 * s * Depth, WithA(Gc, 0.4f * Depth), WithA(Gc, 0.f), false);
			Gem(Canvas, Ox, Oy, (3.5f + 2.5f * Depth) * s, WithA(Gc, 0.5f + 0.5f * Depth));
		}
	}
	TxtGlow(TEXT("PRISM KEEP"), Cx, Cy - 150 * s, 66 * s, FLinearColor(0.86f, 0.98f, 1.f), FLinearColor(0.35f, 0.85f, 1.f, 1.f), 7 * s, 1);
	// Build tag riding just off the title's right edge, at its baseline, in the title's own cyan.
	Txt(PrismBuildTag(), Cx + TxtWidth(TEXT("PRISM KEEP"), 66 * s, true) * 0.5f + 16 * s, Cy - 134 * s, 16 * s, WithA(Cyan, 0.75f), 0, true);
	// a glint runs across the title every few seconds
	{
		const float Gt = FMath::Frac(Now / 4.5f);
		if (Gt < 0.35f)
		{
			const float K = Gt / 0.35f, Tw = TxtWidth(TEXT("PRISM KEEP"), 66 * s, true);
			const float Gx = Cx - Tw * 0.5f + Tw * K, Gy = Cy - 150 * s;
			const float A = FMath::Sin(K * PI);
			Disc(Canvas, Gx, Gy, 46 * s, WithA(FLinearColor::White, 0.10f * A), WithA(FLinearColor::White, 0.f), false);
			Twinkle(Canvas, Gx, Gy - 14 * s, 22 * s, WithA(FLinearColor::White, 0.9f * A));
		}
	}
	const float Ow = 230 * s, Oy = Cy - 108 * s;
	FadeLine(Canvas, Cx - Ow, Cx - 14 * s, Oy, 1.5f * s, WithA(Cyan, 0.8f));
	FadeLine(Canvas, Cx + 14 * s, Cx + Ow, Oy, 1.5f * s, WithA(Cyan, 0.8f));
	Gem(Canvas, Cx, Oy, 6 * s, Cyan);
	Txt(TEXT("Grow light, fuse your defenders, and hold the six lanes against the Murk"), Cx, Cy - 84 * s, 16 * s, FLinearColor(0.78f, 0.85f, 0.93f), 1);

	const TCHAR* Labels[3] = { TEXT("Standard Run"), TEXT("Boss Rush"), TEXT("Endless Murk") };
	const TCHAR* Subs[3] = { TEXT("20 waves"), TEXT("4 rounds of giants"), TEXT("how long can you last?") };
	const FLinearColor Acc[3] = { Cyan, FLinearColor(1.f, 0.48f, 0.32f), Violet };
	// a dark gilded backing behind the three menu buttons
	{
		const FBox2D B0 = D->TitleButtonRect(0), B2 = D->TitleButtonRect(2);
		const float Pd = 18 * s;
		const float Bx = float(B0.Min.X) - Pd, By = float(B0.Min.Y) - Pd, Bw = float(B2.Max.X - B0.Min.X) + Pd * 2, Bh = float(B2.Max.Y - B0.Min.Y) + Pd * 2;
		Shadow(Canvas, Bx, By, Bw, Bh, 20 * s, s, 0.45f);
		RRect(Canvas, Bx, By, Bw, Bh, 20 * s, FLinearColor(0.02f, 0.03f, 0.07f, 0.55f), FLinearColor(0.01f, 0.01f, 0.03f, 0.7f));
		Stroke(Canvas, Bx, By, Bw, Bh, 20 * s, 1.f, WithA(Gold, 0.45f), WithA(Gold, 0.12f));
		Ornate(Canvas, Bx, By, Bw, Bh, s, WithA(Gold, 0.9f), Now);
	}
	for (int32 i = 0; i < 3; ++i) Button(D->TitleButtonRect(i), Labels[i], Subs[i], Acc[i], s);

	// best-run badges stacked beside the main buttons, filled top-down with whatever records exist
	{
		int32 Slot = 0;
		auto Badge = [&](const FString& Str, const FLinearColor& C, bool bCoin)
		{
			if (Slot > 2) return;
			const FBox2D Bb = D->TitleBadgeRect(Slot++);
			const float Bx = float(Bb.Min.X), By = float(Bb.Min.Y), Bw = float(Bb.GetSize().X), Bh = float(Bb.GetSize().Y), My = By + Bh * 0.5f;
			Glass(Bx, By, Bw, Bh, Bh * 0.5f, s, WithA(C, 0.9f), WithA(C, 0.35f), WithA(C, 0.3f), false);
			if (bCoin) Coin(Canvas, Bx + 15 * s, My, 5 * s);
			else Gem(Canvas, Bx + 15 * s, My, 5.5f * s, C);
			const float Room = Bw - 34 * s;
			Txt(Str, Bx + 26 * s + Room * 0.5f, My, FMath::Min(13 * s, 13 * s * Room / FMath::Max(TxtWidth(Str, 13 * s, true), 1.f)), Lit(C, 1.25f), 1, true);
		};
		if (D->BestEndless > 0) Badge(FString::Printf(TEXT("Best Endless run: wave %d"), D->BestEndless), Gold, true);
		if (D->SurvBest > 0) Badge(FString::Printf(TEXT("Vigil best: Watch %d"), D->SurvBest), FLinearColor(1.f, 0.62f, 0.35f), false);
		const int32 Marks = D->BlackglassMarks();
		if (PrismData::GeodeAnyCrown(D->Geode))
		{
			const float Pulse = 0.5f + 0.5f * FMath::Sin(Now * 3.f);
			Badge(TEXT("Geode: Crown ready"), Lit(FLinearColor(0.72f, 0.55f, 1.f), 0.9f + 0.35f * Pulse), false);
		}
		else if (Marks > 0) Badge(FString::Printf(TEXT("Blackglass marks %d/%d"), Marks, PrismData::Levels().Num()), PrismData::Difficulty(EDifficulty::Merciless).Tint, false);
	}
	// "How to play", "High scores" and "Graphics" pills
	auto Pill = [&](const FBox2D& Hb, const FLinearColor& C, const TCHAR* Icon, const FString& Label, const TCHAR* Key)
	{
		const bool bHot = !D->bAutomated && !D->AnyTitleOverlay() && Hb.IsInside(D->Mouse);
		const float X = float(Hb.Min.X), Y = float(Hb.Min.Y), W = float(Hb.GetSize().X), H = float(Hb.GetSize().Y);
		if (bHot) Halo(Canvas, X, Y, W, H, H * 0.5f, 10 * s, WithA(C, 0.3f));
		Glass(X, Y, W, H, H * 0.5f, s, bHot ? WithA(Lit(C, 1.2f), 0.95f) : WithA(C, 0.6f), WithA(C, 0.2f), WithA(C, bHot ? 0.4f : 0.18f), false);
		const float Qx = X + H * 0.5f + 2 * s, Qy = Y + H * 0.5f;
		Disc(Canvas, Qx, Qy, 9 * s, WithA(Lit(C, 1.2f), 0.95f), WithA(Lit(C, 0.55f), 0.95f));
		if (Icon) Txt(Icon, Qx, Qy, 12 * s, FLinearColor(0.06f, 0.05f, 0.02f), 1, true, 0.f);
		else LevelBars(Canvas, Qx, Qy + 4.5f * s, 3.f * s, 2.f * s, D->GfxLevel, FLinearColor(0.04f, 0.06f, 0.08f), FLinearColor(0.04f, 0.06f, 0.08f, 0.3f));
		// shrink a long label so it never runs into the key cap
		const float Room = W - (Qx - X) - 14 * s - 40 * s;
		const float Px = FMath::Min(13 * s, 13 * s * Room / FMath::Max(TxtWidth(Label, 13 * s, true), 1.f));
		Txt(Label, Qx + 14 * s, Qy, Px, bHot ? FLinearColor::White : Lit(C, 1.15f), 0, true);
		float Kw = 0.f;
		KeyCap(X + W - 25 * s, Qy, Key, s, Kw);
	};
	Pill(D->HelpButtonRect(), Green, TEXT("?"), TEXT("How to play"), TEXT("H"));
	Pill(D->ScoresButtonRect(), Gold, TEXT("#"), TEXT("High scores"), TEXT("S"));
	Pill(D->GraphicsButtonRect(), Cyan, nullptr, FString::Printf(TEXT("Graphics: %s"), *APrismDirector::GfxName(D->GfxLevel)), TEXT("L"));
	// Phase 4: the Geode (violet crystal, a gem over the disc) and the Wardrobe (skins, rose) on the last row's free slots
	{
		const FLinearColor GeoC(0.72f, 0.55f, 1.f);
		const FBox2D Gb = D->GeodeButtonRect();
		const bool bCrown = PrismData::GeodeAnyCrown(D->Geode);
		Pill(Gb, GeoC, TEXT(""), bCrown ? FString(TEXT("Geode: Crown ready")) : FString(TEXT("Geode")), TEXT("G"));
		Gem(Canvas, float(Gb.Min.X) + float(Gb.GetSize().Y) * 0.5f + 2 * s, float(Gb.GetCenter().Y), 5.5f * s, FLinearColor(0.08f, 0.05f, 0.14f));
		Pill(D->WardrobeButtonRect(), FLinearColor(1.f, 0.6f, 0.75f), TEXT("&"), TEXT("Wardrobe"), TEXT("A"));
	}
	Pill(D->DifficultyButtonRect(), FLinearColor(1.f, 0.55f, 0.3f), TEXT("*"), FString::Printf(TEXT("Difficulty: %s"), *PrismData::Difficulty(D->CurDifficulty).Name), TEXT("D"));
	// The Modes hub is a launcher (it opens Vigil / Trials / Curios / Riddles), so it is given a mode-button's
	// weight (accent-tinted glass + gem + bold label) to read as "start a mode", not "choose a value".
	{
		const FBox2D Pb = D->ModesButtonRect();
		const FLinearColor ModAcc(1.f, 0.62f, 0.35f);
		const float X = float(Pb.Min.X), Y = float(Pb.Min.Y), W = float(Pb.GetSize().X), H = float(Pb.GetSize().Y);
		const bool bHot = !D->bAutomated && !D->AnyTitleOverlay() && Pb.IsInside(D->Mouse);
		if (bHot) Halo(Canvas, X, Y, W, H, H * 0.5f, 12 * s, WithA(ModAcc, 0.4f));
		Glass(X, Y, W, H, H * 0.5f, s, bHot ? GoldHi : RimTop, bHot ? WithA(Gold, 0.7f) : RimBot, WithA(ModAcc, bHot ? 0.5f : 0.3f), false);
		RRect(Canvas, X + 1.5f * s, Y + 1.5f * s, W - 3 * s, H - 3 * s, FMath::Max(H * 0.5f - 1.5f * s, 0.f), WithA(ModAcc, bHot ? 0.24f : 0.14f), WithA(ModAcc, bHot ? 0.16f : 0.08f));
		const float Gx = X + H * 0.5f + 2 * s, Gy = Y + H * 0.5f;
		Disc(Canvas, Gx, Gy, 11 * s, WithA(ModAcc, 0.35f), WithA(ModAcc, 0.f), false);
		Gem(Canvas, Gx, Gy, 8 * s, ModAcc);
		Txt(TEXT("Modes"), Gx + 16 * s, Gy, 14 * s, bHot ? FLinearColor::White : Lit(ModAcc, 1.15f), 0, true);
		float Kw = 0.f; KeyCap(X + W - 25 * s, Gy, TEXT("J"), s, Kw);
	}
	// The Facet Shop, promoted from inside the campaign map to its own title pill (a gem over the disc)
	{
		const FLinearColor FacetC(0.62f, 0.85f, 1.f);
		const FBox2D Sb = D->TitleShopRect();
		Pill(Sb, FacetC, TEXT(""), FString::Printf(TEXT("Facet Shop: %d"), D->Facets), TEXT("K"));
		Gem(Canvas, float(Sb.Min.X) + float(Sb.GetSize().Y) * 0.5f + 2 * s, float(Sb.GetCenter().Y), 5.5f * s, FLinearColor(0.06f, 0.08f, 0.12f));
	}
	// Mutator (a setting cycled in place) and the Daily (gold launcher weight) — today's fixed seeded
	// challenge, its label showing the date and the day's forced mutator so the player sees the twist before starting.
	Pill(D->MutatorButtonRect(), FLinearColor(0.7f, 0.55f, 0.95f), TEXT("~"),
		FString::Printf(TEXT("Mutator: %s"), *PrismData::Mutator(D->CurMutator).Name), TEXT("M"));
	Pill(D->DailyButtonRect(), FLinearColor(0.98f, 0.82f, 0.35f), TEXT(">"), D->DailyPillLabel(), TEXT("C"));
	// pointing at the Daily shows its whole plan on a gold glass line just above the pill
	if (!D->bAutomated && !D->AnyTitleOverlay() && D->DailyButtonRect().IsInside(D->Mouse))
	{
		const FBox2D Db = D->DailyButtonRect();
		const FString Plan = D->DailyPlanLine();
		const float Tw = TxtWidth(Plan, 11.5f * s) + 28 * s, Th = 24 * s;
		const float Tx = float(Db.GetCenter().X) - Tw * 0.5f, Ty = float(Db.Min.Y) - Th - 4 * s;
		Glass(Tx, Ty, Tw, Th, Th * 0.5f, s, WithA(GoldHi, 0.9f), WithA(Gold, 0.3f), WithA(Gold, 0.2f), false);
		Txt(Plan, Tx + Tw * 0.5f, Ty + Th * 0.5f, 11.5f * s, Ink, 1);
	}
	// Field selector (own centred row): a plain two-way setting toggled in place, so it uses the same
	// Pill weight as Difficulty/Mutator. Teal to stand apart from Help's green; "=" reads as the wider ground.
	Pill(D->FieldButtonRect(), FLinearColor(0.4f, 0.82f, 0.76f), TEXT("="),
		FString::Printf(TEXT("Field: %s"), D->bFrontier ? TEXT("Frontier") : TEXT("Classic")), TEXT("F"));
	// Campaign launcher beside Field: the level map with its five boards, progress shown in the label.
	// A fresh profile gets it pulsing, with a line saying Enter starts the guided First Light.
	if (D->TitleGuideHint() && !D->AnyTitleOverlay())
	{
		const FBox2D Cb = D->CampaignButtonRect();
		const float Pz = 0.5f + 0.5f * FMath::Sin(Now * 3.5f);
		const float Bw = float(Cb.GetSize().X), Bh = float(Cb.GetSize().Y);
		Halo(Canvas, float(Cb.Min.X), float(Cb.Min.Y), Bw, Bh, Bh * 0.5f, (8.f + 8.f * Pz) * s, WithA(FLinearColor(0.98f, 0.7f, 0.4f), 0.3f + 0.3f * Pz));
		const FString Hint = TEXT("New here? Press Enter for a guided First Light");
		const float Hw = TxtWidth(Hint, 12 * s, true) + 44 * s, Hh = 26 * s;
		const float Hx = float(Cb.Min.X) - 10 * s - Hw, Hy = float(Cb.GetCenter().Y) - Hh * 0.5f;   // left of the pill, clear of the buttons' backing
		Glass(Hx, Hy, Hw, Hh, Hh * 0.5f, s, WithA(GoldHi, 0.9f), WithA(Gold, 0.3f), WithA(Gold, 0.18f), false);
		float Kw = 0.f; KeyCap(Hx + 22 * s, Hy + Hh * 0.5f, TEXT("Enter"), s, Kw);
		Txt(Hint, Hx + Hw * 0.5f + 10 * s, Hy + Hh * 0.5f, 12 * s, Ink, 1, true);
	}
	Pill(D->CampaignButtonRect(), FLinearColor(0.98f, 0.7f, 0.4f), TEXT("^"),
		FString::Printf(TEXT("Campaign: %d/%d cleared"), D->CampaignCleared, PrismData::Levels().Num()), TEXT("W"));
	FadeLine(Canvas, Cx - 380 * s, Cx + 380 * s, Ht - 46 * s, 1.f, WithA(Dim, 0.4f));
	Txt(TEXT("Six lanes, one keep.  Hold the light until the Murk breaks.      Press  H  for how to play."),
		Cx, Ht - 28 * s, 13 * s, Dim, 1);
	D->bHudDrewMenu = true;
}

// ---------------------------------------------------------------- top bar

void APrismHUD::DrawTopBar(APrismDirector* D, float s)
{
	const TArray<EUnit>& Cards = PrismData::CardUnits();
	const FBox2D G = D->GlowRect();
	const bool bBelt = D->bBelt;            // a Shardstream run: the tray is the belt, its width from FBeltDef.Slots
	const int32 NSlots = D->TrayCount();
	const FBox2D Last = D->CardRect(NSlots + 1);   // rightmost slot (the glove) — sets the tray's right edge

	// tray behind the whole bar
	{
		const float X = float(G.Min.X) - 5 * s, Y = float(G.Min.Y) - 5 * s, W = float(Last.Max.X - G.Min.X) + 10 * s, H = float(G.GetSize().Y) + 10 * s;
		Shadow(Canvas, X, Y, W, H, 16 * s, s, 0.45f);
		RRect(Canvas, X, Y, W, H, 16 * s, FLinearColor(0.02f, 0.035f, 0.07f, 0.72f), FLinearColor(0.01f, 0.015f, 0.03f, 0.80f));
		Stroke(Canvas, X, Y, W, H, 16 * s, 1.f, WithA(RimTop, 0.35f), WithA(RimBot, 0.2f));
		FadeLine(Canvas, X + 20 * s, X + W - 20 * s, Y + H - 1.f, 1.2f * s, WithA(Gold, 0.55f));
		Ornate(Canvas, X, Y, W, H, s, WithA(Gold, 0.85f), Now, false);
	}

	// glow counter (a belt run has no glow: the block shows the Shardstream and its next deal instead)
	if (bBelt)
	{
		const FBeltDef* Bd = D->CurBelt();
		const float X = float(G.Min.X), Y = float(G.Min.Y), W = float(G.GetSize().X), H = float(G.GetSize().Y), Cx = X + W * 0.5f;
		const FLinearColor Shard(0.62f, 0.85f, 1.f);
		const bool bFull = Bd && D->Belt.Num() >= Bd->Slots;
		Glass(X, Y, W, H, 11 * s, s, WithA(Shard, 0.85f), WithA(Shard, 0.25f), WithA(Shard, 0.22f), false);
		// three chevrons marching right-to-left, the way the cards travel; dimmed and still while the belt is full
		for (int32 k = 0; k < 3; ++k)
		{
			const float Ph = bFull ? 0.f : FMath::Frac(Now * 0.8f + k / 3.f);
			const float Ax = Cx + 14 * s - k * 12 * s - Ph * 12 * s, Ay = Y + 34 * s;
			const FLinearColor Cc = WithA(Shard, bFull ? 0.3f : (0.45f + 0.5f * (1.f - Ph)));
			Seg(Canvas, FVector2D(Ax + 5 * s, Ay - 8 * s), FVector2D(Ax - 3 * s, Ay), 2.4f * s, Cc, Cc);
			Seg(Canvas, FVector2D(Ax - 3 * s, Ay), FVector2D(Ax + 5 * s, Ay + 8 * s), 2.4f * s, Cc, Cc);
		}
		if (bFull) Txt(TEXT("Belt full"), Cx, Y + 66 * s, 11 * s, WithA(Dim, 0.85f), 1, true);
		else
		{
			// next-deal meter
			const float Frac = Bd && Bd->Interval > 0.f ? FMath::Clamp(1.f - D->BeltTimer / Bd->Interval, 0.f, 1.f) : 0.f;
			const float Bw = W - 20 * s, Bx = X + 10 * s, By = Y + 62 * s;
			RRect(Canvas, Bx, By, Bw, 6 * s, 3 * s, FLinearColor(0.f, 0.f, 0.f, 0.55f), FLinearColor(0.f, 0.f, 0.f, 0.65f));
			if (Frac > 0.01f) RRect(Canvas, Bx, By, Bw * Frac, 6 * s, 3 * s, Lit(Shard, 1.2f), WithA(Shard, 0.9f));
			Txt(FString::Printf(TEXT("%d/%d"), D->Belt.Num(), Bd ? Bd->Slots : 0), Cx, Y + 80 * s, 12 * s, Lit(Shard, 1.15f), 1, true);
		}
		Txt(TEXT("SHARDSTREAM"), Cx, Y + H - 11 * s, 7.5f * s, WithA(Shard, 0.8f), 1, true, 0.f);
		D->bHudDrewGlow = true;
	}
	else
	{
		const float X = float(G.Min.X), Y = float(G.Min.Y), W = float(G.GetSize().X), H = float(G.GetSize().Y), Cx = X + W * 0.5f;
		Glass(X, Y, W, H, 11 * s, s, WithA(Gold, 0.85f), WithA(Gold, 0.25f), WithA(Gold, 0.25f), false);
		GlowBadge(Canvas, Cx, Y + 36 * s, 15 * s, Now);
		Txt(FString::Printf(TEXT("%d"), FMath::FloorToInt(D->Glow)), Cx, Y + 77 * s, 23 * s, GoldHi, 1, true, 0.8f);
		Txt(TEXT("GLOW"), Cx, Y + H - 11 * s, 9 * s, WithA(Gold, 0.75f), 1, true, 0.f);
		D->bHudDrewGlow = true;
	}

	// cards (on a belt run: the belt slots, each holding a dealt card or waiting empty)
	for (int32 i = 0; i < NSlots; ++i)
	{
		const FBox2D B = D->CardRect(i);
		if (bBelt && !D->Belt.IsValidIndex(i))
		{
			// an empty belt slot: a faint recessed socket
			const float X = float(B.Min.X), Y = float(B.Min.Y), W = float(B.GetSize().X), H = float(B.GetSize().Y);
			RRect(Canvas, X, Y, W, H, 8 * s, FLinearColor(0.02f, 0.03f, 0.06f, 0.55f), FLinearColor(0.01f, 0.015f, 0.03f, 0.6f));
			Stroke(Canvas, X, Y, W, H, 8 * s, 1.f, WithA(RimBot, 0.5f), WithA(RimTop, 0.25f));
			continue;
		}
		const int32 Ci = bBelt ? D->Belt[i].Card : i;   // which card this slot shows
		if (!Cards.IsValidIndex(Ci)) continue;
		const FUnitDef& U = PrismData::Unit(Cards[Ci]);
		// a fresh belt card glides in from the right (BeltCardRect: the same rect the click test uses)
		const float Slide = bBelt ? float(D->BeltCardRect(i).Min.X - B.Min.X) : 0.f;
		const float X = float(B.Min.X) + Slide, Y = float(B.Min.Y), W = float(B.GetSize().X), H = float(B.GetSize().Y), R = 8 * s;
		const bool bSel = bBelt ? D->SelectedBelt == i : D->SelectedCard == i;
		const bool bLocked = bBelt ? D->LockedCards.Contains(Ci) : !D->CardAllowed(i);   // not in this puzzle's loadout (or boss-locked)
		const bool bAfford = bBelt || D->Glow >= U.Cost;   // belt cards are free
		const bool bHot = !bSel && !bLocked && !D->bAutomated && (bBelt ? D->BeltCardRect(i) : B).IsInside(D->Mouse);
		const float Cd = !bBelt && D->CardCooldown.IsValidIndex(i) ? D->CardCooldown[i] : 0.f;
		const bool bCooling = Cd > 0.f && U.Cooldown > 0.f;
		const FLinearColor Body = WithA(D->CardColor(Cards[Ci]), 1.f);

		if (bSel)
		{
			const float Pulse = 0.5f + 0.5f * FMath::Sin(Now * 6.f);
			Halo(Canvas, X, Y, W, H, R, (9 + 4 * Pulse) * s, WithA(Gold, 0.45f + 0.25f * Pulse));
		}
		else if (bHot) Halo(Canvas, X, Y, W, H, R, 8 * s, WithA(Cyan, 0.3f));

		const FLinearColor Top = Mix(FLinearColor(0.06f, 0.08f, 0.13f, 0.97f), WithA(Lit(Body, 0.55f), 0.97f), 0.45f);
		const FLinearColor Bot(0.02f, 0.025f, 0.05f, 0.97f);
		RRect(Canvas, X, Y, W, H, R, Top, Bot);

		// live 3D portrait, rounded and blended into the card
		const float Px = X + 4 * s, Py = Y + 4 * s, Pw = W - 8 * s, Ph = 50 * s;
		if (UTextureRenderTarget2D* Pic = D->Portrait(Ci))
		{
			DrawTexture(Pic, Px, Py, Pw, Ph, 0.f, 0.f, 1.f, 1.f, FLinearColor::White, BLEND_Opaque);
			const FGrad CardG{ Top, Bot, Y, H };
			const FLinearColor AtTop = CardG(FVector2D(0, Py)), AtBot = CardG(FVector2D(0, Py + Ph));
			VRect(Canvas, Px, Py + Ph * 0.62f, Pw, Ph * 0.38f, WithA(AtBot, 0.f), WithA(AtBot, 0.85f));
			VRect(Canvas, Px, Py, Pw, Ph * 0.25f, WithA(FLinearColor::White, 0.10f), WithA(FLinearColor::White, 0.f));
			CornerMask(Canvas, Px, Py, Pw, Ph, 6 * s, AtTop, AtBot);
		}
		else
		{
			Disc(Canvas, X + W * 0.5f, Py + Ph * 0.5f, 26 * s, WithA(Body, 0.45f), WithA(Body, 0.f), false);
			Gem(Canvas, X + W * 0.5f, Py + Ph * 0.5f, 18 * s, Body);
		}
		FadeLine(Canvas, Px, Px + Pw, Py + Ph + 1 * s, 2 * s, WithA(U.Accent, 1.f));

		// name, possibly split over two lines
		FString L, Rn;
		const float NameY = Y + 68 * s;
		if (TxtWidth(U.Name, 10.5f * s, true) > W - 6 * s && U.Name.Split(TEXT(" "), &L, &Rn))
		{
			Txt(L, X + W * 0.5f, NameY - 5.5f * s, 9.5f * s, Ink, 1, true);
			Txt(Rn, X + W * 0.5f, NameY + 6 * s, 9.5f * s, Ink, 1, true);
		}
		else Txt(U.Name, X + W * 0.5f, NameY, 10.5f * s, Ink, 1, true);

		// cost pill with a coin (belt cards carry none: they are free)
		if (!bBelt)
		{
			const FString CostS = FString::FromInt(U.Cost);
			const float Tw = TxtWidth(CostS, 12 * s, true);
			const float Pw2 = Tw + 26 * s, Ph2 = 16 * s, Pcx = X + W * 0.5f, Pcy = Y + H - 12 * s;
			const FLinearColor CostC = bAfford ? GoldHi : Red;
			RRect(Canvas, Pcx - Pw2 * 0.5f, Pcy - Ph2 * 0.5f, Pw2, Ph2, Ph2 * 0.5f, FLinearColor(0.f, 0.f, 0.f, 0.55f), FLinearColor(0.f, 0.f, 0.f, 0.7f));
			Stroke(Canvas, Pcx - Pw2 * 0.5f, Pcy - Ph2 * 0.5f, Pw2, Ph2, Ph2 * 0.5f, 1.f, WithA(CostC, 0.6f), WithA(CostC, 0.25f));
			Coin(Canvas, Pcx - Pw2 * 0.5f + 8.5f * s, Pcy, 4.5f * s);
			Txt(CostS, Pcx + 6 * s, Pcy, 12 * s, CostC, 1, true);
		}

		// hotkey badge
		{
			const float Kw = 14 * s;
			RRect(Canvas, X + 2 * s, Y + 2 * s, Kw, Kw, 4 * s, FLinearColor(0.f, 0.f, 0.f, 0.72f), FLinearColor(0.f, 0.f, 0.f, 0.72f));
			Stroke(Canvas, X + 2 * s, Y + 2 * s, Kw, Kw, 4 * s, 1.f, WithA(FLinearColor::White, 0.4f), WithA(FLinearColor::White, 0.12f));
			Txt(KeyFor(i), X + 2 * s + Kw * 0.5f, Y + 2 * s + Kw * 0.5f, 9 * s, Ink, 1, true, 0.f);
		}

		// cooldown curtain with a bright leading edge, or a dim veil if unaffordable
		if (bCooling)
		{
			const float F = FMath::Clamp(Cd / U.Cooldown, 0.f, 1.f);
			const float Cut = Y + H * F;
			FPts P; RoundPts(X, Y, W, H, R, P);
			for (FVector2D& V : P) V.Y = FMath::Min(float(V.Y), Cut);
			const FVector2D Cc(X + W * 0.5f, (Y + Cut) * 0.5f);
			const FLinearColor Veil(0.01f, 0.02f, 0.05f, 0.72f);
			for (int32 k = 0; k < P.Num(); ++k) Tri(Cc, P[k], P[(k + 1) % P.Num()], Veil, Veil, Veil);
			Flush(Canvas);
			if (F < 0.995f) FadeLine(Canvas, X, X + W, Cut, 1.5f * s, WithA(Cyan, 0.95f));
			Txt(FString::Printf(TEXT("%d"), FMath::CeilToInt(Cd)), X + W * 0.5f, Y + 30 * s, 16 * s, Ink, 1, true, 0.8f);
		}
		else if (bLocked)   // greyed right out: this card is not part of the puzzle's fixed kit (or a boss Lock holds it)
		{
			RRect(Canvas, X, Y, W, H, R, FLinearColor(0.f, 0.f, 0.01f, 0.72f), FLinearColor(0.f, 0.f, 0.01f, 0.78f), 0.f);
			if (D->LockedCards.Contains(Ci)) Padlock(Canvas, X + W * 0.5f, Y + H * 0.42f, 13 * s, FLinearColor(1.f, 0.82f, 0.35f));
			else if (!bBelt && D->CardAwaitsCampaign(i))
			{
				// quick play: not earned yet. A cool padlock and a note say where it comes from, apart from a boss lock
				const FLinearColor Ice(0.6f, 0.78f, 1.f);
				Padlock(Canvas, X + W * 0.5f, Y + H * 0.36f, 11 * s, Ice);
				Txt(TEXT("Campaign"), X + W * 0.5f, Y + H * 0.62f, 9 * s, WithA(Ice, 0.95f), 1, true);
			}
		}
		else if (!bAfford)
			RRect(Canvas, X, Y, W, H, R, FLinearColor(0.f, 0.f, 0.02f, 0.42f), FLinearColor(0.f, 0.f, 0.02f, 0.5f), 0.f);

		if (bSel)
		{
			Stroke(Canvas, X, Y, W, H, R, 2.2f * s, GoldHi, Gold);
			// two sparks chase each other round the selected card
			for (int32 k = 0; k < 2; ++k)
			{
				const FVector2D Sp = Perim(X, Y, W, H, Now * 0.45f + k * 0.5f);
				Disc(Canvas, float(Sp.X), float(Sp.Y), 7 * s, WithA(GoldHi, 0.55f), WithA(Gold, 0.f), false);
				Twinkle(Canvas, float(Sp.X), float(Sp.Y), 9 * s, WithA(FLinearColor::White, 0.95f));
			}
		}
		else Stroke(Canvas, X, Y, W, H, R, FMath::Max(1.f, 1.1f * s), bHot ? Cyan : RimTop, RimBot);
	}

	// trash can (delete tool): click to arm and bin the next unit, or drop a glove-carried defender straight onto it
	{
		const FBox2D Sh = D->CardRect(NSlots);
		const float X = float(Sh.Min.X), Y = float(Sh.Min.Y), W = float(Sh.GetSize().X), H = float(Sh.GetSize().Y), R = 8 * s;
		const bool bOn = D->bShovel;
		const bool bCarry = (D->bGlove && D->GloveFromRow >= 0) || D->SelectedBelt >= 0;   // a defender or belt card in hand: the can lights up as a drop target
		const bool bLit = bOn || bCarry;
		const FLinearColor Rd(1.f, 0.45f, 0.35f, 1.f);
		if (bLit) Halo(Canvas, X, Y, W, H, R, (9 + 3 * FMath::Sin(Now * 6.f)) * s, WithA(Rd, bCarry ? 0.7f : 0.5f));
		RRect(Canvas, X, Y, W, H, R, bLit ? FLinearColor(0.32f, 0.10f, 0.09f, 0.97f) : FLinearColor(0.10f, 0.06f, 0.08f, 0.95f), FLinearColor(0.03f, 0.02f, 0.04f, 0.97f));
		const float Cx = X + W * 0.5f, Cy = Y + 31 * s;
		Disc(Canvas, Cx, Cy, 22 * s, WithA(Rd, bLit ? 0.34f : 0.28f), WithA(Rd, 0.f), false);
		// trash can: a tapered steel bin with a lifted lid, a handle and three ribs
		const FLinearColor BinHi(0.93f, 0.95f, 0.99f), BinLo(0.55f, 0.60f, 0.70f), Rib(0.40f, 0.44f, 0.52f);
		const FVector2D TL(Cx - 10 * s, Cy - 6 * s), TR(Cx + 10 * s, Cy - 6 * s), BR(Cx + 7 * s, Cy + 15 * s), BL(Cx - 7 * s, Cy + 15 * s);
		Tri(TL, TR, BR, BinHi, BinHi, BinLo);
		Tri(TL, BR, BL, BinHi, BinLo, BinLo);
		Flush(Canvas);
		Seg(Canvas, FVector2D(Cx - 5 * s, Cy - 2 * s), FVector2D(Cx - 4 * s, Cy + 13 * s), 1.8f * s, Rib, Rib);
		Seg(Canvas, FVector2D(Cx,        Cy - 2 * s), FVector2D(Cx,        Cy + 13 * s), 1.8f * s, Rib, Rib);
		Seg(Canvas, FVector2D(Cx + 5 * s, Cy - 2 * s), FVector2D(Cx + 4 * s, Cy + 13 * s), 1.8f * s, Rib, Rib);
		RRect(Canvas, Cx - 12 * s, Cy - 11 * s, 24 * s, 5 * s, 2.5f * s, BinHi, BinLo);     // lid
		RRect(Canvas, Cx - 3.5f * s, Cy - 15 * s, 7 * s, 4 * s, 2 * s, BinHi, BinLo);        // handle
		Flush(Canvas);
		Txt(TEXT("Trash"), Cx, Y + 68 * s, 10.5f * s, Ink, 1, true);
		float Kw = 0.f;
		KeyCap(Cx - 8.5f * s, Y + H - 12 * s, TEXT("Q"), s, Kw);
		Stroke(Canvas, X, Y, W, H, R, bLit ? 2.2f * s : FMath::Max(1.f, 1.1f * s), WithA(Rd, bLit ? 1.f : 0.6f), WithA(Rd, bLit ? 0.6f : 0.2f));
	}

	// move tool (the Glove): lift a placed defender and set it down on an empty tile
	{
		const float X = float(Last.Min.X), Y = float(Last.Min.Y), W = float(Last.GetSize().X), H = float(Last.GetSize().Y), R = 8 * s;
		const bool bOn = D->bGlove;
		const FLinearColor Gn(0.5f, 0.85f, 0.95f, 1.f);   // cool teal, distinct from the red Remove
		if (bOn) Halo(Canvas, X, Y, W, H, R, (9 + 3 * FMath::Sin(Now * 6.f)) * s, WithA(Gn, 0.5f));
		RRect(Canvas, X, Y, W, H, R, bOn ? FLinearColor(0.09f, 0.22f, 0.27f, 0.97f) : FLinearColor(0.06f, 0.09f, 0.11f, 0.95f), FLinearColor(0.02f, 0.03f, 0.05f, 0.97f));
		const float Cx = X + W * 0.5f, Cy = Y + 31 * s;
		Disc(Canvas, Cx, Cy, 22 * s, WithA(Gn, 0.28f), WithA(Gn, 0.f), false);
		// a simple glove/hand: a rounded palm with a thumb nub and four finger caps
		const FLinearColor Pal(0.92f, 0.96f, 1.f), PalLo(0.6f, 0.72f, 0.82f);
		RRect(Canvas, Cx - 10 * s, Cy - 6 * s, 20 * s, 15 * s, 6 * s, Pal, PalLo);          // palm
		RRect(Canvas, Cx - 16 * s, Cy + 1 * s, 8 * s, 7 * s, 3.5f * s, Pal, PalLo);          // thumb
		for (int32 f = 0; f < 4; ++f)
			RRect(Canvas, Cx - 9 * s + f * 5.f * s, Cy - 15 * s, 4 * s, 11 * s, 2 * s, Pal, PalLo);   // fingers
		Flush(Canvas);
		Txt(TEXT("Move"), Cx, Y + 68 * s, 10.5f * s, Ink, 1, true);
		float Kw = 0.f;
		KeyCap(Cx - 8.5f * s, Y + H - 12 * s, TEXT("E"), s, Kw);
		Stroke(Canvas, X, Y, W, H, R, bOn ? 2.2f * s : FMath::Max(1.f, 1.1f * s), WithA(Gn, bOn ? 1.f : 0.6f), WithA(Gn, bOn ? 0.6f : 0.2f));
	}

	// a Siphon's belt theft: a purple mote lifts off the stolen card's slot and flies to the thief (0.7 s)
	for (const FBeltTheft& Th : D->BeltThefts)
	{
		FVector2D To;
		if (!D->ProjectToScreen(Th.To, To)) continue;
		const FVector2D From = D->CardRect(Th.Slot).GetCenter();
		const float T = FMath::Clamp(Th.Age / 0.7f, 0.f, 1.f), E = T * T * (3.f - 2.f * T);
		const FVector2D P = FMath::Lerp(From, To, E) + FVector2D(0.f, -60.f * s * FMath::Sin(T * PI));   // a shallow arc
		const FLinearColor Vi(0.78f, 0.45f, 1.f);
		const float A = 1.f - 0.4f * T;
		Disc(Canvas, float(P.X), float(P.Y), 14 * s, WithA(Vi, 0.4f * A), WithA(Vi, 0.f), false);
		Disc(Canvas, float(P.X), float(P.Y), 4.5f * s, WithA(Mix(Vi, FLinearColor::White, 0.6f), A), WithA(Vi, 0.7f * A), false);
		Twinkle(Canvas, float(P.X), float(P.Y), 10 * s, WithA(FLinearColor::White, 0.8f * A));
	}
	D->bHudDrewCards = true;
}

// ---------------------------------------------------------------- wave progress

static void BookChip(UCanvas* Cv, float Cx, float Cy, float Rad, const FLinearColor& Col);   // the bestiary's foe orb (below)

void APrismHUD::DrawProgress(APrismDirector* D, float s)
{
	// Panel left glass edge is the single source CardRect() also keeps the tray clear of.
	const float X0 = D->ProgressPanelLeftX() + 12 * s, X1 = X0 + 290 * s;
	// The panel sits below the card row (cards occupy y 8..112*s) so it never crowds them;
	// every element below is offset from this single top edge.
	const float Ty = 120 * s;
	Glass(X0 - 12 * s, Ty, X1 - X0 + 24 * s, 80 * s, 14 * s, s, RimTop, RimBot, WithA(Violet, 0.15f));
	Ornate(Canvas, X0 - 12 * s, Ty, X1 - X0 + 24 * s, 80 * s, s, WithA(Gold, 0.75f), Now + 2.f, false);
	Gem(Canvas, X0 + 5 * s, Ty + 17 * s, 6 * s, Cyan);
	Txt(D->ModeName().ToUpper(), X0 + 16 * s, Ty + 17 * s, 12.5f * s, Cyan, 0, true);
	Txt(D->WaveText(), X1, Ty + 17 * s, 14 * s, Ink, 2, true);

	const float By = Ty + 38 * s, Bh = 13 * s, Bw = X1 - X0;
	RRect(Canvas, X0, By, Bw, Bh, Bh * 0.5f, FLinearColor(0.f, 0.f, 0.02f, 0.75f), FLinearColor(0.04f, 0.05f, 0.1f, 0.75f));
	Stroke(Canvas, X0, By, Bw, Bh, Bh * 0.5f, 1.f, WithA(FLinearColor::White, 0.06f), WithA(FLinearColor::White, 0.18f));
	const float P = FMath::Clamp(D->Progress(), 0.f, 1.f);
	// fills right to left, the way the Murk advances
	const float Fw = P > 0.f ? FMath::Max(Bw * P, Bh) : 0.f;
	if (Fw > 0.f)
	{
		const float Fx = X1 - Fw, Hy = By + Bh * 0.5f, Hx = Fx + Bh * 0.5f;
		RRect(Canvas, Fx, By, Fw, Bh, Bh * 0.5f, FLinearColor(0.82f, 0.5f, 1.f, 1.f), FLinearColor(0.38f, 0.12f, 0.6f, 1.f));
		RRect(Canvas, Fx + 2 * s, By + 1.5f * s, Fw - 4 * s, Bh * 0.42f, Bh * 0.2f, WithA(FLinearColor::White, 0.38f), WithA(FLinearColor::White, 0.04f), 0.f);
		// the Murk's head
		Disc(Canvas, Hx, Hy, 13 * s, WithA(Violet, 0.55f), WithA(Violet, 0.f), false);
		Disc(Canvas, Hx, Hy, 7.5f * s, FLinearColor(0.32f, 0.12f, 0.45f), FLinearColor(0.12f, 0.03f, 0.2f));
		Ring(Canvas, Hx, Hy, 6.5f * s, 8 * s, WithA(FLinearColor(0.9f, 0.7f, 1.f), 0.9f), WithA(FLinearColor(0.9f, 0.7f, 1.f), 0.f));
		Disc(Canvas, Hx - 2.2f * s, Hy - 0.8f * s, 1.3f * s, FLinearColor(1.f, 0.85f, 0.4f), FLinearColor(1.f, 0.6f, 0.2f));
		Disc(Canvas, Hx + 2.2f * s, Hy - 0.8f * s, 1.3f * s, FLinearColor(1.f, 0.85f, 0.4f), FLinearColor(1.f, 0.6f, 0.2f));
	}
	// wave flags
	for (float F : D->FlagMarks())
	{
		const float Fx = X1 - Bw * F;
		const bool bPassed = P >= F - 1e-3f;
		const FLinearColor Fc = bPassed ? FLinearColor(1.f, 0.38f, 0.36f) : FLinearColor(0.72f, 0.78f, 0.88f);
		if (bPassed) Disc(Canvas, Fx + 4 * s, By - 7 * s, 9 * s, WithA(Fc, 0.4f), WithA(Fc, 0.f), false);
		Seg(Canvas, FVector2D(Fx, By - 13 * s), FVector2D(Fx, By + Bh + 1 * s), 1.6f * s, FLinearColor(0.9f, 0.92f, 0.96f), FLinearColor(0.55f, 0.58f, 0.66f));
		const float Wave = FMath::Sin(Now * 4.f + F * 10.f) * 1.2f * s;
		Tri(FVector2D(Fx + 0.6f * s, By - 13 * s), FVector2D(Fx + 12 * s, By - 9.5f * s + Wave), FVector2D(Fx + 0.6f * s, By - 5.5f * s), Lit(Fc, 1.15f), Fc, Lit(Fc, 0.7f));
		Flush(Canvas);
	}
	int32 Alive = 0;
	for (const FEnemy& E : D->Enemies) if (!E.bDead) ++Alive;
	Disc(Canvas, X0 + 4 * s, Ty + 66 * s, 3.5f * s, FLinearColor(0.75f, 0.45f, 1.f), FLinearColor(0.4f, 0.15f, 0.6f));
	TxtMono(FString::Printf(TEXT("Murk on field  %d"), Alive), X0 + 13 * s, Ty + 66 * s, 11 * s, Dim, 0);
	TxtMono(FString::Printf(TEXT("%d:%02d"), int32(D->RunTime) / 60, int32(D->RunTime) % 60), X1, Ty + 66 * s, 11.5f * s, Ink, 2, true);
	// Facet crest pips: the level's three goals as this run stands (gold = met so far, red = already lost)
	if (D->CampaignLevel >= 0 && PrismData::Levels().IsValidIndex(D->CampaignLevel))
	{
		const TArray<FCrestDef>& Cs = PrismData::LevelCrests(D->CampaignLevel);
		const FCrestRun Run = D->CrestRunNow();
		const uint8 Had = D->LevelCrests.FindRef(D->CampaignLevel);
		const float Lx = X0 + 128 * s, Slot = (X1 - 44 * s - Lx) / 3.f;
		for (int32 i = 0; i < Cs.Num() && i < 3; ++i)
		{
			const bool bMet = PrismData::CrestMet(Cs[i], Run), bLost = PrismData::CrestBroken(Cs[i], Run);
			const FLinearColor Cc = bLost ? WithA(Red, 0.7f) : (bMet ? GoldHi : Dim);
			const float Gx = Lx + Slot * i + 4 * s;
			Gem(Canvas, Gx, Ty + 66 * s, (Had & (1u << i)) ? 4.f * s : 3.2f * s, Cc);
			const FString Lb = PrismData::CrestShort(Cs[i], Run);
			const float Room = Slot - 12 * s, Px = 9.5f * s;
			Txt(Lb, Gx + 6 * s, Ty + 66 * s, FMath::Min(Px, Px * Room / FMath::Max(TxtWidth(Lb, Px, false), 1.f)), bLost ? WithA(Red, 0.75f) : (bMet ? Gold : Dim), 0);
		}
	}

	// countdown chip under the panel: Space sends the next wave now
	const float Left = D->NextWaveIn();
	if (Left > 0.f && D->Phase == EPhase::Playing)
	{
		// the Space key only shows once the wave is worn down and may be followed early
		const bool bCall = D->CanCallNextWave();
		const int32 Secs = FMath::CeilToInt(Left / FMath::Max(D->GameSpeed(), 0.05f));
		const FString Lbl = bCall ? FString::Printf(TEXT("call next wave  (%ds)"), Secs) : FString::Printf(TEXT("next wave in %ds"), Secs);
		float Kw = 0.f;
		const float Tw = TxtWidth(Lbl, 11 * s, true), Ch = 24 * s, Cy = Ty + 96 * s;
		const float Cw = Tw + (bCall ? 66.f : 22.f) * s, Cx = X1 + 12 * s - Cw;
		const float Pulse = bCall ? 0.5f + 0.5f * FMath::Sin(Now * 6.f) : (Secs <= 3 ? 0.5f + 0.5f * FMath::Sin(Now * 8.f) : 0.f);
		const FLinearColor C = Mix(Cyan, bCall ? Gold : FLinearColor(1.f, 0.6f, 0.4f), bCall ? 0.6f + 0.4f * Pulse : Pulse);
		Glass(Cx, Cy - Ch * 0.5f, Cw, Ch, Ch * 0.5f, s, WithA(C, 0.75f), WithA(C, 0.2f), WithA(C, 0.16f), false);
		if (bCall) KeyCap(Cx + 6 * s, Cy, TEXT("Space"), s, Kw);
		TxtMono(Lbl, Cx + (bCall ? 12.f * s + Kw : 11.f * s), Cy, 11 * s, Lit(C, 1.2f), 0, true, 0.4f);
		// what the next wave brings: up to four foe orbs left of the chip (gold ring = never met; a digit = its fixed lane)
		TArray<FWavePeek> Peek;
		D->PeekNextWave(Peek, 4);
		if (Peek.Num() > 0)
		{
			const float Step = 22 * s, Pw = Peek.Num() * Step + 8 * s, Px = Cx - 6 * s - Pw;
			Glass(Px, Cy - Ch * 0.5f, Pw, Ch, Ch * 0.5f, s, WithA(Violet, 0.55f), WithA(Violet, 0.15f), WithA(Violet, 0.12f), false);
			for (int32 i = 0; i < Peek.Num(); ++i)
			{
				const float Ix = Px + 4 * s + Step * (i + 0.5f);
				const FEnemyDef& Ed = PrismData::Enemy(Peek[i].Type);
				if (Peek[i].bNew) Ring(Canvas, Ix, Cy, 8.6f * s, 10.4f * s, WithA(GoldHi, 0.95f), WithA(Gold, 0.6f));
				BookChip(Canvas, Ix, Cy, 7 * s, WithA(Ed.Color, 1.f));
				if (Peek[i].Row >= 0)
					TxtMono(FString::Printf(TEXT("%d"), Peek[i].Row + 1), Ix + 7 * s, Cy + 6 * s, 8 * s, Peek[i].bNew ? GoldHi : Ink, 1, true, 0.8f);
			}
		}
	}
	D->bHudDrewWave = true;
}

// ---------------------------------------------------------------- footer, banner, pause

void APrismHUD::DrawFooter(APrismDirector* D, float s)
{
	const float Ht = Canvas->ClipY;
	VRect(Canvas, 0, Ht - 44 * s, Canvas->ClipX, 44 * s, Clear, FLinearColor(0.f, 0.f, 0.02f, 0.55f));
	struct FKey { const TCHAR* Key; const TCHAR* What; };
	const FKey Keys[] = {
		{ TEXT("1-9 0 - = Bk [ ] \\ ; ' ,"), TEXT("cards") }, { TEXT("Space"), TEXT("next wave") }, { TEXT("Q"), TEXT("trash") }, { TEXT("RMB"), TEXT("cancel") },
		{ TEXT("Tab"), TEXT("recipes") }, { TEXT("P"), TEXT("pause") }, { TEXT("R"), TEXT("restart") }, { TEXT("M"), TEXT("menu") },
		{ TEXT("H"), TEXT("help") } };

	// option toggles on the right, lit when on
	struct FOpt { const TCHAR* Key; const TCHAR* What; bool bOn; FLinearColor C; };
	const FString SpeedLabel = FString::Printf(TEXT("speed x%s"), *FString::SanitizeFloat(D->Gears[D->GearIdx], 0));
	const FOpt Opts[] = {
		{ TEXT("T"), TEXT("slow mo"), D->bSlowMo, Cyan },
		{ TEXT("F"), *SpeedLabel, D->bFast, Cyan },
		{ TEXT("G"), TEXT("auto glow"), D->bAutoCollect, Gold },
		{ TEXT("N"), TEXT("music"), D->bMusicOn, Violet },
		{ TEXT("V"), TEXT("sound"), D->bSfxOn, Violet } };

	// The left hints grow rightward and the right toggles grow leftward; at a narrow 4:3
	// width they collide. Measure both clusters at native scale and, if they would not fit
	// with a gap between them, shrink the whole footer by one factor so every hint stays
	// readable (mirrors CardRect's squeeze-to-fit rather than dropping content).
	float Lw = 0.f;
	for (const FKey& K : Keys)
		Lw += FMath::Max(17 * s, TxtWidth(K.Key, 10 * s, true) + 10 * s) + 6 * s + TxtWidth(K.What, 11 * s) + 16 * s;
	float Rw = 0.f;
	for (const FOpt& O : Opts)
		Rw += TxtWidth(O.What, 11 * s, O.bOn) + 44 * s + 8 * s;
	const float Need = 28 * s + Lw + 16 * s + Rw;   // side margins + a centre gap
	const float fs = Need > Canvas->ClipX ? s * (Canvas->ClipX / Need) : s;

	float X = 14 * fs;
	const float Y = Ht - 17 * s;
	for (const FKey& K : Keys)
	{
		float Kw = 0.f;
		KeyCap(X, Y, K.Key, fs, Kw);
		X += Kw + 6 * fs;
		Txt(K.What, X, Y, 11 * fs, Dim, 0, false, 0.4f);
		X += TxtWidth(K.What, 11 * fs) + 16 * fs;
	}

	float Rx = Canvas->ClipX - 14 * fs;
	for (int32 i = UE_ARRAY_COUNT(Opts) - 1; i >= 0; --i)
	{
		const FOpt& O = Opts[i];
		const float Tw = TxtWidth(O.What, 11 * fs, O.bOn);
		const float Cw = Tw + 44 * fs, Ch = 22 * fs, Cx = Rx - Cw, Cy = Y - Ch * 0.5f;
		if (O.bOn)
		{
			Halo(Canvas, Cx, Cy, Cw, Ch, Ch * 0.5f, 6 * fs, WithA(O.C, 0.25f));
			RRect(Canvas, Cx, Cy, Cw, Ch, Ch * 0.5f, WithA(O.C, 0.26f), WithA(O.C, 0.12f));
			Stroke(Canvas, Cx, Cy, Cw, Ch, Ch * 0.5f, 1.2f * fs, WithA(Lit(O.C, 1.3f), 0.9f), WithA(O.C, 0.4f));
		}
		else
		{
			RRect(Canvas, Cx, Cy, Cw, Ch, Ch * 0.5f, FLinearColor(1.f, 1.f, 1.f, 0.04f), FLinearColor(1.f, 1.f, 1.f, 0.02f));
			Stroke(Canvas, Cx, Cy, Cw, Ch, Ch * 0.5f, 1.f * fs, FLinearColor(1.f, 1.f, 1.f, 0.16f), FLinearColor(1.f, 1.f, 1.f, 0.06f));
		}
		float Kw = 0.f;
		KeyCap(Cx + 5 * fs, Y, O.Key, fs, Kw);
		Disc(Canvas, Cx + Cw - 9 * fs, Y, 3 * fs, O.bOn ? Lit(O.C, 1.4f) : FLinearColor(0.3f, 0.32f, 0.38f), O.bOn ? O.C : FLinearColor(0.18f, 0.2f, 0.25f));
		Txt(O.What, Cx + 9 * fs + Kw, Y, 11 * fs, O.bOn ? Lit(O.C, 1.25f) : Dim, 0, O.bOn, 0.4f);
		Rx = Cx - 8 * fs;
	}
}

void APrismHUD::DrawJuice(APrismDirector* D, float s)
{
	const float Wd = Canvas->ClipX, Ht = Canvas->ClipY;

	// danger: the screen edges pulse red when the Murk is near the Keep
	if (D->Danger > 0.02f && D->Phase == EPhase::Playing)
	{
		// Comfort flashes: Soft keeps a gentle, dimmer pulse; Off holds the edges steady
		const float Swing = D->FlashMode == 0 ? 0.35f : (D->FlashMode == 1 ? 0.12f : 0.f);
		const float Pulse = (1.f - Swing) + Swing * FMath::Sin(Now * 6.f);
		const float EdgeA = D->FlashMode == 0 ? 0.42f : (D->FlashMode == 1 ? 0.3f : 0.26f);
		const FLinearColor R = FLinearColor(0.9f, 0.05f, 0.08f, EdgeA * D->Danger * Pulse);
		const FLinearColor Z = WithA(R, 0.f);
		const float E = 120 * s;
		HRect(Canvas, 0, 0, E, Ht, R, Z);
		HRect(Canvas, Wd - E * 0.6f, 0, E * 0.6f, Ht, Z, WithA(R, R.A * 0.5f));
		VRect(Canvas, 0, 0, Wd, E * 0.6f, WithA(R, R.A * 0.6f), Z);
		VRect(Canvas, 0, Ht - E * 0.6f, Wd, E * 0.6f, Z, WithA(R, R.A * 0.6f));
	}

	// a flash of light over the whole screen on big moments (blasts, fusions, bosses, wins)
	if (D->FlashAmt > 0.005f)
	{
		const float F = FMath::Clamp(D->FlashAmt, 0.f, 1.f);
		const FLinearColor Fc = WithA(D->FlashColor, 0.22f * F), Fz = WithA(D->FlashColor, 0.f);
		VRect(Canvas, 0, 0, Wd, Ht, Fc, WithA(Fc, Fc.A * 0.6f));
		const float E = 160 * s;
		const FLinearColor Ec = WithA(Lit(D->FlashColor, 1.2f), 0.35f * F);
		HRect(Canvas, 0, 0, E, Ht, Ec, Fz);
		HRect(Canvas, Wd - E, 0, E, Ht, Fz, Ec);
		VRect(Canvas, 0, 0, Wd, E * 0.7f, Ec, Fz);
		VRect(Canvas, 0, Ht - E * 0.7f, Wd, E * 0.7f, Fz, Ec);
	}

	// floating numbers and words
	for (const FPop& P : D->Pops)
	{
		FVector2D Sp;
		if (!D->ProjectToScreen(P.At, Sp)) continue;
		const float T = 1.f - P.Life / P.MaxLife;                  // 0 -> 1
		const float A = FMath::Clamp(P.Life / 0.35f, 0.f, 1.f);
		const float Pop = 1.f + 0.35f * FMath::Max(0.f, 1.f - T * 6.f);   // quick overshoot when it appears
		const float Px = 17.f * s * P.Scale * Pop;
		TxtGlow(P.Text, float(Sp.X), float(Sp.Y), Px, WithA(Lit(P.Color, 1.3f), A), WithA(P.Color, 0.8f * A), 3 * s, 1);
	}

	// persistent combo meter: the live chain and a draining window, so the player can
	// see the combo building and feel the pressure to keep it alive (tiers by length)
	if (D->ComboCount >= 2 && D->Phase == EPhase::Playing)
	{
		const int32 CC = D->ComboCount;
		const float Frac = FMath::Clamp(D->ComboTimer / 1.5f, 0.f, 1.f);   // ComboWindow = 1.5s
		FLinearColor Hot; const TCHAR* Tier;
		if (CC >= 6)      { Hot = FLinearColor(1.f, 0.42f, 0.16f); Tier = TEXT("BLAZE"); }
		else if (CC >= 4) { Hot = FLinearColor(1.f, 0.78f, 0.30f); Tier = TEXT("SURGE"); }
		else              { Hot = FLinearColor(0.55f, 0.85f, 1.f);  Tier = TEXT("CHAIN"); }
		// fade as the window runs dry so a break fades out instead of popping
		const float A = FMath::Clamp(Frac / 0.25f, 0.35f, 1.f);
		const float Pw = 152 * s, Ph = 30 * s;
		const float Px = Wd * 0.5f - Pw * 0.5f, Py = CenterTop[CsComboPill] >= 0.f ? CenterTop[CsComboPill] : Ht * 0.155f;
		NoteCenter(D, Px, Py, Pw, Ph);
		Glass(Px, Py, Pw, Ph, Ph * 0.5f, s, WithA(Lit(Hot, 1.25f), A), WithA(Hot, 0.6f * A), WithA(Hot, 0.4f * A), true);
		// draining window track along the bottom of the pill
		const float Tx = Px + 12 * s, Tw = Pw - 24 * s, Ty = Py + Ph - 7.5f * s, Tth = 3.5f * s;
		RRect(Canvas, Tx, Ty, Tw, Tth, Tth * 0.5f, WithA(FLinearColor::Black, 0.32f * A), WithA(FLinearColor::Black, 0.32f * A));
		if (Frac > 0.f)
			RRect(Canvas, Tx, Ty, Tw * Frac, Tth, Tth * 0.5f, WithA(Lit(Hot, 1.35f), A), WithA(Hot, A));
		// headline the score multiplier the chain is worth (the stake), not just its length;
		// the raw chain count still flashes in the combo floater on each kill.
		const FString T = FString::Printf(TEXT("%s  x%d pts"), Tier, APrismDirector::ComboMult(CC));
		Txt(T, Wd * 0.5f, Py + Ph * 0.40f, 15 * s, WithA(Lit(Hot, 1.4f), A), 1, true, 0.7f * A);
	}

	// combo meter under the wave bar
	if (D->ComboShowLeft > 0.f && D->ComboShown >= 3 && D->Phase == EPhase::Playing)
	{
		const float A = FMath::Clamp(D->ComboShowLeft / 0.4f, 0.f, 1.f);
		const float Cx = Wd * 0.5f, Cy = CenterTop[CsComboText] >= 0.f ? CenterTop[CsComboText] + 22 * s : Ht * 0.42f;
		const float Bounce = 1.f + 0.2f * FMath::Max(0.f, (D->ComboShowLeft - 1.3f) / 0.3f);
		const FString T = FString::Printf(TEXT("COMBO x%d"), D->ComboShown);
		const float Tw = TxtWidth(T, 30 * s * Bounce, true), Th = 30 * s * Bounce;
		NoteCenter(D, Cx - Tw * 0.5f, Cy - Th * 0.5f, Tw, Th);
		TxtGlow(T, Cx, Cy, 30 * s * Bounce, WithA(GoldHi, A), WithA(FLinearColor(1.f, 0.5f, 0.2f), A), 6 * s, 1);
	}
}

void APrismHUD::DrawBanner(APrismDirector* D, float s)
{
	if (D->BannerLeft <= 0.f || D->Banner.IsEmpty() || D->Phase != EPhase::Playing) return;
	const float Wd = Canvas->ClipX, Ht = Canvas->ClipY;
	const float A = FMath::Clamp(D->BannerLeft / 0.4f, 0.f, 1.f);
	const float Grow = 1.f - FMath::Pow(1.f - A, 3.f);
	const FLinearColor Bc = WithA(D->BannerColor, 1.f);
	// ribbon tails
	const float Tl = 26 * s;
	// long lines shrink so the ribbon, tails included, keeps within 80% of the screen
	float Fs = 24 * s, Tw = TxtWidth(D->Banner, Fs, true);
	const float Room = Wd * 0.8f - 110 * s - 2 * Tl;
	if (Tw > Room && Tw > 0.f) { Fs = FMath::Max(13 * s, Fs * Room / Tw); Tw = TxtWidth(D->Banner, Fs, true); }
	const float Bw = (Tw + 110 * s) * (0.85f + 0.15f * Grow), Bh = 50 * s, Cx = Wd * 0.5f, Cy = CenterTop[CsBanner] >= 0.f ? CenterTop[CsBanner] + Bh * 0.5f : Ht * 0.3f;
	const float X = Cx - Bw * 0.5f, Y = Cy - Bh * 0.5f;
	NoteCenter(D, X - Tl, Y, Bw + 2 * Tl, Bh);
	const FLinearColor TailC = WithA(Lit(Bc, 0.45f), 0.85f * A);
	const FLinearColor TailF = WithA(TailC, 0.f);
	Tri(FVector2D(X + 6 * s, Y + 8 * s), FVector2D(X - Tl, Y + 8 * s), FVector2D(X - Tl * 0.55f, Cy + 4 * s), TailC, TailF, TailC);
	Tri(FVector2D(X + 6 * s, Y + 8 * s), FVector2D(X - Tl * 0.55f, Cy + 4 * s), FVector2D(X + 6 * s, Y + Bh), TailC, TailC, TailC);
	Tri(FVector2D(X - Tl * 0.55f, Cy + 4 * s), FVector2D(X - Tl, Y + Bh), FVector2D(X + 6 * s, Y + Bh), TailC, TailF, TailC);
	Tri(FVector2D(X + Bw - 6 * s, Y + 8 * s), FVector2D(X + Bw + Tl * 0.55f, Cy + 4 * s), FVector2D(X + Bw + Tl, Y + 8 * s), TailC, TailC, TailF);
	Tri(FVector2D(X + Bw - 6 * s, Y + 8 * s), FVector2D(X + Bw - 6 * s, Y + Bh), FVector2D(X + Bw + Tl * 0.55f, Cy + 4 * s), TailC, TailC, TailC);
	Tri(FVector2D(X + Bw + Tl * 0.55f, Cy + 4 * s), FVector2D(X + Bw - 6 * s, Y + Bh), FVector2D(X + Bw + Tl, Y + Bh), TailC, TailC, TailF);
	Flush(Canvas);
	Halo(Canvas, X, Y, Bw, Bh, 12 * s, 18 * s, WithA(Bc, 0.28f * A));
	Shadow(Canvas, X, Y, Bw, Bh, 12 * s, s, 0.5f * A);
	RRect(Canvas, X, Y, Bw, Bh, 12 * s, FLinearColor(0.07f, 0.09f, 0.15f, 0.94f * A), FLinearColor(0.02f, 0.025f, 0.05f, 0.96f * A));
	HRect(Canvas, X + 12 * s, Y + 2 * s, Bw * 0.5f - 12 * s, Bh - 4 * s, WithA(Bc, 0.f), WithA(Bc, 0.16f * A));
	HRect(Canvas, X + Bw * 0.5f, Y + 2 * s, Bw * 0.5f - 12 * s, Bh - 4 * s, WithA(Bc, 0.16f * A), WithA(Bc, 0.f));
	RRect(Canvas, X + 2 * s, Y + 2 * s, Bw - 4 * s, Bh * 0.45f, 10 * s, WithA(FLinearColor::White, 0.08f * A), WithA(FLinearColor::White, 0.f), 0.f);
	Stroke(Canvas, X, Y, Bw, Bh, 12 * s, 1.5f * s, WithA(Lit(Bc, 1.3f), 0.95f * A), WithA(Bc, 0.4f * A));
	Gem(Canvas, X + 26 * s, Cy, 7 * s, WithA(Bc, A));
	Gem(Canvas, X + Bw - 26 * s, Cy, 7 * s, WithA(Bc, A));
	Ornate(Canvas, X, Y, Bw, Bh, s, WithA(Lit(Bc, 1.1f), 0.9f * A), Now, true);
	TxtGlow(D->Banner, Cx, Cy, Fs, WithA(Lit(Bc, 1.25f), A), WithA(Bc, A), 4 * s, 1);
}

void APrismHUD::DrawPause(APrismDirector* D, float s)
{
	const float Wd = Canvas->ClipX, Ht = Canvas->ClipY;
	VRect(Canvas, 0, 0, Wd, Ht, FLinearColor(0.f, 0.01f, 0.03f, 0.55f), FLinearColor(0.f, 0.01f, 0.03f, 0.7f));
	const FBox2D P = D->PausePanelRect();
	const float X = float(P.Min.X), Y = float(P.Min.Y), Pw = float(P.GetSize().X), Ph = float(P.GetSize().Y);
	Glass(X, Y, Pw, Ph, 18 * s, s, RimTop, RimBot, WithA(Cyan, 0.15f));
	Ornate(Canvas, X, Y, Pw, Ph, s, WithA(Gold, 0.9f), Now);
	const float Gx = Wd * 0.5f, Gy = Y + 34 * s;
	Disc(Canvas, Gx, Gy, 22 * s, WithA(Cyan, 0.3f), WithA(Cyan, 0.f), false);
	RRect(Canvas, Gx - 9 * s, Gy - 11 * s, 6 * s, 22 * s, 2 * s, Ink, Lit(Cyan, 0.8f));
	RRect(Canvas, Gx + 3 * s, Gy - 11 * s, 6 * s, 22 * s, 2 * s, Ink, Lit(Cyan, 0.8f));
	TxtGlow(TEXT("Paused"), Wd * 0.5f, Y + 76 * s, 30 * s, Ink, Cyan, 4 * s, 1);
	// the rows, with the key that reaches each one straight from the menu
	static const TCHAR* Labels[APrismDirector::PauseItems] = { TEXT("Resume"), TEXT("Restart"), TEXT("Codex"), TEXT("Options"), TEXT("Quit to title") };
	static const TCHAR* Keys[APrismDirector::PauseItems] = { TEXT("Esc"), TEXT("R"), TEXT("Tab"), TEXT("L"), TEXT("M") };
	const FLinearColor Acc[APrismDirector::PauseItems] = { Green, Gold, Violet, Cyan, FLinearColor(1.f, 0.46f, 0.42f) };
	const bool bLive = D->RunConfirm == APrismDirector::EConfirm::None;
	for (int32 i = 0; i < APrismDirector::PauseItems; ++i)
	{
		const FBox2D B = D->PauseItemRect(i);
		Button(B, Labels[i], FString(), Acc[i], s, (bLive && i == D->PauseSel) ? 1 : 0);
		if (Keys[i][0])
		{
			float Kw = 0.f;
			KeyCap(float(B.Max.X) + 10 * s, float(B.GetCenter().Y), Keys[i], s, Kw);
		}
	}
	// footer: how to drive the menu
	const float Fy = Y + Ph - 22 * s;
	const FString Foot = TEXT("Up / Down to pick, Enter or click to choose");
	Txt(Foot, Wd * 0.5f, Fy, 12 * s, Dim, 1);
}

void APrismHUD::DrawConfirm(APrismDirector* D, float s)
{
	const float Wd = Canvas->ClipX, Ht = Canvas->ClipY;
	const bool bQuit = D->RunConfirm == APrismDirector::EConfirm::Quit;
	const FLinearColor Mood = bQuit ? FLinearColor(1.f, 0.46f, 0.42f) : Gold;
	VRect(Canvas, 0, 0, Wd, Ht, FLinearColor(0.f, 0.01f, 0.03f, 0.45f), FLinearColor(0.f, 0.01f, 0.03f, 0.6f));
	const FBox2D P = D->ConfirmPanelRect();
	const float X = float(P.Min.X), Y = float(P.Min.Y), Pw = float(P.GetSize().X), Ph = float(P.GetSize().Y), Cx = X + Pw * 0.5f;
	Glass(X, Y, Pw, Ph, 20 * s, s, WithA(Lit(Mood, 1.1f), 0.85f), WithA(Mood, 0.25f), WithA(Mood, 0.12f));
	Ornate(Canvas, X, Y, Pw, Ph, s, WithA(Mix(Gold, Mood, 0.35f), 0.95f), Now);
	Gem(Canvas, Cx, Y, 9 * s, Mood);
	TxtGlow(bQuit ? TEXT("Quit to the title?") : TEXT("Restart this run?"), Cx, Y + 42 * s, 26 * s, Lit(Mood, 1.15f), Mood, 4 * s, 1);
	Txt(bQuit ? TEXT("This run ends here and its board is lost") : TEXT("The board, glow and waves start over"), Cx, Y + 76 * s, 13 * s, Dim, 1);
	const FBox2D Yb = D->ConfirmButtonRect(0), Nb = D->ConfirmButtonRect(1);
	Button(Yb, bQuit ? TEXT("Quit") : TEXT("Restart"), FString(), Mood, s);
	Button(Nb, TEXT("Keep playing"), FString(), Cyan, s);
	// the keys under each button: Y / Enter, N / Esc
	float Kw = 0.f;
	const float Ky = float(Yb.Max.Y) + 14 * s;
	const float Yw = TxtWidth(TEXT("Y"), 10 * s, true) + 10 * s;
	KeyCap(float(Yb.GetCenter().X) - Yw - 2 * s, Ky, TEXT("Y"), s, Kw);
	KeyCap(float(Yb.GetCenter().X) + 2 * s, Ky, TEXT("Enter"), s, Kw);
	KeyCap(float(Nb.GetCenter().X) - Yw - 2 * s, Ky, TEXT("N"), s, Kw);
	KeyCap(float(Nb.GetCenter().X) + 2 * s, Ky, TEXT("Esc"), s, Kw);
}

// ---------------------------------------------------------------- world overlays

void APrismHUD::DrawWorldBits(APrismDirector* D, float s)
{
	auto Bar = [&](float Cx, float Y, float Bw, float Bh, float F, const FLinearColor& Hi, const FLinearColor& Lo)
	{
		RRect(Canvas, Cx - Bw * 0.5f - 1.5f * s, Y - 1.5f * s, Bw + 3 * s, Bh + 3 * s, (Bh + 3 * s) * 0.5f, FLinearColor(0.f, 0.f, 0.f, 0.72f), FLinearColor(0.f, 0.f, 0.f, 0.82f));
		const float Fw = Bw * FMath::Clamp(F, 0.f, 1.f);
		if (Fw > 0.5f)
		{
			RRect(Canvas, Cx - Bw * 0.5f, Y, Fw, Bh, Bh * 0.5f, Hi, Lo);
			if (Bh > 3.5f) RRect(Canvas, Cx - Bw * 0.5f + 1, Y + 0.5f, FMath::Max(Fw - 2, 0.f), Bh * 0.4f, Bh * 0.2f, WithA(FLinearColor::White, 0.35f), WithA(FLinearColor::White, 0.f), 0.f);
		}
	};

	// health bars over the Murk
	for (const FEnemy& E : D->Enemies)
	{
		if (E.bDead) continue;
		const FEnemyDef& Def = PrismData::Enemy(E.Type);
		FVector2D P;
		if (!D->ProjectToScreen(FVector(E.X * Tile, LaneY(E.Row), 130.f * Def.Scale), P)) continue;
		const float Px = float(P.X), Py = float(P.Y);
		const bool bBig = Def.bBoss || E.BossId >= 0;   // a rule-changing boss gets the big bar, its own name and HP / MaxHP
		const float Bw = (bBig ? 96.f : 42.f) * s, Bh = (bBig ? 7.f : 5.f) * s;
		// every bar measures against the foe's own spawn-time max (difficulty, mode and boss scaling included);
		// armour and the front shield stack above the HP bar, each in its own colour
		const bool bArmorBar = E.MaxArmor > 0.f && E.Armor > 0.f, bShieldBar = E.MaxShield > 0.f && E.Shield > 0.f;
		const float Step = Bh + 4 * s;
		const float ArmorY = Py - Step, ShieldY = Py - Step * (bArmorBar ? 2.f : 1.f);
		const float NameY = Py - 16 * s - Step * ((bArmorBar ? 1.f : 0.f) + (bShieldBar ? 1.f : 0.f));
		if (E.BossId >= 0 && PrismData::Bosses().IsValidIndex(E.BossId))
			Txt(FString::Printf(TEXT("%s  %d / %d"), *PrismData::Bosses()[E.BossId].Name, FMath::CeilToInt(E.HP), FMath::CeilToInt(E.MaxHP)), Px, NameY, 11 * s, FLinearColor(1.f, 0.75f, 0.6f), 1, true, 0.9f);
		else if (Def.bBoss) Txt(Def.Name, Px, NameY, 11 * s, FLinearColor(1.f, 0.75f, 0.6f), 1, true, 0.9f);
		Bar(Px, Py, Bw, Bh, APrismDirector::EnemyHPFrac(E), FLinearColor(1.f, 0.45f, 0.42f), FLinearColor(0.75f, 0.12f, 0.18f));
		if (D->bColourSafe)
			for (int32 Q = 1; Q < 4; ++Q)   // quarter ticks: how much is left reads by length, not hue
				Seg(Canvas, FVector2D(Px - Bw * 0.5f + Bw * Q * 0.25f, Py), FVector2D(Px - Bw * 0.5f + Bw * Q * 0.25f, Py + Bh), 1.2f * s, FLinearColor(0.f, 0.f, 0.f, 0.75f), FLinearColor(0.f, 0.f, 0.f, 0.75f));
		if (bArmorBar)
			Bar(Px, ArmorY, Bw, Bh * 0.8f, APrismDirector::EnemyArmorFrac(E), FLinearColor(0.92f, 0.95f, 1.f), FLinearColor(0.5f, 0.58f, 0.7f));
		if (bShieldBar)
		{
			// steel-blue shield bar with a small upright plate at its left end, so it never reads as armour
			const FLinearColor Plate(0.55f, 0.75f, 1.f), PlateLo(0.2f, 0.36f, 0.68f);
			Bar(Px, ShieldY, Bw, Bh * 0.8f, APrismDirector::EnemyShieldFrac(E), Plate, PlateLo);
			const float Gw = 5 * s, Gh = Bh * 0.8f + 5 * s;
			RRect(Canvas, Px - Bw * 0.5f - Gw - 4 * s, ShieldY - 2.5f * s, Gw, Gh, 1.5f * s, WithA(Plate, 0.95f), WithA(PlateLo, 0.95f));
		}
		if (E.FreezeLeft > 0.f)
		{
			RRect(Canvas, Px - Bw * 0.5f, Py + Bh + 3 * s, Bw, 2.5f * s, 1.25f * s, WithA(FLinearColor(0.75f, 0.95f, 1.f), 0.95f), WithA(Cyan, 0.8f));
			Twinkle(Canvas, Px + Bw * 0.5f + 5 * s, Py + Bh * 0.5f, 6 * s, WithA(FLinearColor(0.8f, 0.97f, 1.f), 0.9f));
		}
	}
	// Honed defenders: a faceted gold outline (a slowly turning hexagon) on the tile, with a glint at its top facet
	for (int32 r = 0; r < Rows; ++r)
	{
		for (int32 c = 0; c < D->FieldCols; ++c)
		{
			const FDefender& Df = D->Grid[r][c];
			if (Df.Type == EUnit::None || !Df.bHoned) continue;
			const FVector Ce = APrismDirector::CellCenter(r, c, 4.f);
			FVector2D P[6];
			bool bOn = true;
			for (int32 k = 0; k < 6 && bOn; ++k)
			{
				const float A = Now * 0.6f + PI / 3.f * k;
				bOn = D->ProjectToScreen(Ce + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * 44.f, P[k]);
			}
			if (!bOn) continue;
			const float Pulse = 0.75f + 0.25f * FMath::Sin(Now * 3.f + r + c);
			for (int32 k = 0; k < 6; ++k)
				Seg(Canvas, P[k], P[(k + 1) % 6], 2.f * s, WithA(GoldHi, 0.9f * Pulse), WithA(Gold, 0.7f * Pulse), false);
			Flush(Canvas);
			int32 Top = 0;
			for (int32 k = 1; k < 6; ++k) if (P[k].Y < P[Top].Y) Top = k;
			Twinkle(Canvas, float(P[Top].X), float(P[Top].Y), 6 * s, WithA(GoldHi, 0.9f * Pulse));
		}
	}
	// lustre finish (recipe mastery tier 3): a pale silver ring with a glint sweeping around it
	for (int32 r = 0; r < Rows; ++r)
	{
		for (int32 c = 0; c < D->FieldCols; ++c)
		{
			const FDefender& Df = D->Grid[r][c];
			if (Df.Type == EUnit::None || !Df.bPolished) continue;
			const FVector Ce = APrismDirector::CellCenter(r, c, 3.f);
			constexpr int32 N = 12;
			FVector2D P[N];
			bool bOn = true;
			for (int32 k = 0; k < N && bOn; ++k)
			{
				const float A = 2.f * PI / N * k;
				bOn = D->ProjectToScreen(Ce + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * 38.f, P[k]);
			}
			if (!bOn) continue;
			const FLinearColor Silver(0.86f, 0.93f, 1.f);
			const float Sweep = Now * 1.7f + 0.9f * (r + c);
			for (int32 k = 0; k < N; ++k)
			{
				const float Glint = FMath::Pow(FMath::Max(0.f, FMath::Cos(2.f * PI / N * (k + 0.5f) - Sweep)), 6.f);
				Seg(Canvas, P[k], P[(k + 1) % N], (1.2f + 1.4f * Glint) * s, WithA(Silver, 0.35f + 0.6f * Glint), WithA(Silver, 0.2f + 0.4f * Glint), false);
			}
			Flush(Canvas);
		}
	}
	// damaged defenders
	for (int32 r = 0; r < Rows; ++r)
	{
		for (int32 c = 0; c < D->FieldCols; ++c)
		{
			const FDefender& Df = D->Grid[r][c];
			if (Df.Type == EUnit::None) continue;
			const float MaxHP = D->MaxHP(Df);   // rank and Rind raise the max
			if (Df.HP >= MaxHP - 0.5f) continue;
			FVector2D P;
			if (!D->ProjectToScreen(APrismDirector::CellCenter(r, c, 120.f), P)) continue;
			Bar(float(P.X), float(P.Y), 40 * s, 4.5f * s, Df.HP / MaxHP, FLinearColor(0.6f, 1.f, 0.6f), FLinearColor(0.15f, 0.65f, 0.3f));
		}
	}
	// fusion-available nudge: a soft shimmer on every placed defender the held card can fuse with (a triad
	// target and its catalyst, in whichever of the four neighbours it stands, shimmer too),
	// or, while the glove carries an apex, on every apex partner it would fuse into an ultimate with
	const bool bCardNudge = D->bHoverFuseAvail && !D->bShovel && PrismData::CardUnits().IsValidIndex(D->HeldUnit());
	const bool bApexNudge = D->bGlove && D->GloveFromRow >= 0 && PrismData::Tier(D->GloveHeld.Type) == 2;
	if ((bCardNudge || bApexNudge) && D->Phase == EPhase::Playing && !D->bPaused && !D->bBook)
	{
		const EUnit Held = bApexNudge ? D->GloveHeld.Type : PrismData::CardUnits()[D->HeldUnit()];
		const float Pulse = 0.5f + 0.5f * FMath::Sin(Now * 4.5f);
		TSet<int32> TriadMarks;   // r * FieldCols + c of triad targets and their catalysts
		if (!bApexNudge)
			for (int32 r = 0; r < Rows; ++r)
				for (int32 c = 0; c < D->FieldCols; ++c)
				{
					int32 Cr = -1, Cc = -1;
					if (D->Grid[r][c].Type == EUnit::None || D->TriadAt(r, c, Held, Cr, Cc) < 0) continue;
					TriadMarks.Add(r * D->FieldCols + c);
					TriadMarks.Add(Cr * D->FieldCols + Cc);
				}
		for (int32 r = 0; r < Rows; ++r)
			for (int32 c = 0; c < D->FieldCols; ++c)
			{
				if (r == D->HoverRow && c == D->HoverCol) continue; // hovered cell has its own treatment
				const EUnit T = D->Grid[r][c].Type;
				const int32 RIdx = (T == EUnit::None) ? -1 : PrismData::RecipeIndex(T, Held);
				if (RIdx < 0 && !TriadMarks.Contains(r * D->FieldCols + c)) continue;
				if (bApexNudge && (PrismData::Tier(T) != 2 || PrismData::Tier(PrismData::Recipes()[RIdx].Result) != 3)) continue;
				FVector2D P;
				if (!D->ProjectToScreen(APrismDirector::CellCenter(r, c, 60.f), P)) continue;
				const float Rad = (24.f + 4.f * Pulse) * s;
				Disc(Canvas, float(P.X), float(P.Y), Rad * 1.25f, WithA(Gold, 0.10f + 0.07f * Pulse), WithA(Gold, 0.f), false);
				Twinkle(Canvas, float(P.X) + Rad * 0.7f, float(P.Y) - Rad * 0.7f, (5.f + 2.f * Pulse) * s, WithA(GoldHi, 0.55f + 0.35f * Pulse));
			}
		Flush(Canvas);
	}
	// hovered tile
	if (D->Phase == EPhase::Playing && D->HoverRow >= 0 && !D->bPaused && !D->bBook)
	{
		const float x0 = D->HoverCol * Tile, y0 = D->HoverRow * Lane;
		const FVector Corners[4] = { FVector(x0, y0, 2), FVector(x0 + Tile, y0, 2), FVector(x0 + Tile, y0 + Lane, 2), FVector(x0, y0 + Lane, 2) };
		FVector2D Sc[4];
		bool bOk = true;
		for (int32 i = 0; i < 4; ++i) bOk &= D->ProjectToScreen(Corners[i], Sc[i]);
		const bool bTool = D->SelectedCard >= 0 || D->bShovel || D->bGlove;
		const FLinearColor C = bTool ? (D->bShovel ? FLinearColor(1.f, 0.45f, 0.35f) : D->bGlove ? FLinearColor(0.5f, 0.85f, 0.95f) : Gold) : FLinearColor(0.6f, 0.9f, 1.f);
		if (bOk)
		{
			const float Pulse = 0.5f + 0.5f * FMath::Sin(Now * 5.f);
			const FVector2D Mid = (Sc[0] + Sc[1] + Sc[2] + Sc[3]) * 0.25f;
			const FLinearColor Fill = WithA(C, bTool ? 0.16f + 0.08f * Pulse : 0.08f);
			for (int32 i = 0; i < 4; ++i) Tri(Mid, Sc[i], Sc[(i + 1) % 4], WithA(C, Fill.A * 0.4f), Fill, Fill);
			Flush(Canvas);
			for (int32 i = 0; i < 4; ++i)
			{
				const FVector2D& P0 = Sc[i];
				const FVector2D& P1 = Sc[(i + 1) % 4];
				Seg(Canvas, P0, P1, (bTool ? 7.f : 4.f) * s, WithA(C, 0.18f), WithA(C, 0.18f), false);
				Seg(Canvas, P0, P1, (bTool ? 2.4f : 1.4f) * s, WithA(C, bTool ? 1.f : 0.7f), WithA(C, bTool ? 1.f : 0.7f), false);
			}
			if (bTool)
				for (int32 i = 0; i < 4; ++i)
				{
					const FVector2D& P0 = Sc[i];
					Seg(Canvas, P0, P0 + (Sc[(i + 1) % 4] - P0) * 0.22f, 3.5f * s, GoldHi, WithA(GoldHi, 0.f), false);
					Seg(Canvas, P0, P0 + (Sc[(i + 3) % 4] - P0) * 0.22f, 3.5f * s, GoldHi, WithA(GoldHi, 0.f), false);
				}
			Flush(Canvas);
		}
		if (!D->HoverHint.IsEmpty())
		{
			const FLinearColor Hc = D->bColourSafe ? (D->bHoverHintGood ? SafeGood : SafeBad) : (D->bHoverHintGood ? Green : Red);
			const float Tw = TxtWidth(D->HoverHint, 12.5f * s, true);
			const float Bw = Tw + 30 * s, Bh = 24 * s;
			// flip to the cursor's left (and above) when the hint would run off the screen
			float Bx = float(D->Mouse.X) + 18 * s, By = float(D->Mouse.Y) + 14 * s;
			if (Bx + Bw > Canvas->ClipX - 4 * s) Bx = FMath::Max(4 * s, float(D->Mouse.X) - 18 * s - Bw);
			if (By + Bh > Canvas->ClipY - 4 * s) By = FMath::Max(4 * s, float(D->Mouse.Y) - 14 * s - Bh);
			Glass(Bx, By, Bw, Bh, 8 * s, s, WithA(Hc, 0.8f), WithA(Hc, 0.25f), WithA(Hc, 0.2f));
			if (D->bColourSafe)
			{
				// a shape as well as a colour: a tick for a good drop, a cross for a refused one
				const float Mx = Bx + 11 * s, My = By + Bh * 0.5f;
				const FLinearColor Mc = Lit(Hc, 1.2f);
				if (D->bHoverHintGood)
				{
					Seg(Canvas, FVector2D(Mx - 4 * s, My), FVector2D(Mx - 1 * s, My + 3.5f * s), 2.f * s, Mc, Mc);
					Seg(Canvas, FVector2D(Mx - 1 * s, My + 3.5f * s), FVector2D(Mx + 4.5f * s, My - 3.5f * s), 2.f * s, Mc, Mc);
				}
				else
				{
					Seg(Canvas, FVector2D(Mx - 3.5f * s, My - 3.5f * s), FVector2D(Mx + 3.5f * s, My + 3.5f * s), 2.f * s, Mc, Mc);
					Seg(Canvas, FVector2D(Mx - 3.5f * s, My + 3.5f * s), FVector2D(Mx + 3.5f * s, My - 3.5f * s), 2.f * s, Mc, Mc);
				}
			}
			else Disc(Canvas, Bx + 11 * s, By + Bh * 0.5f, 3.5f * s, Lit(Hc, 1.2f), Hc);
			Txt(D->HoverHint, Bx + 20 * s, By + Bh * 0.5f, 12.5f * s, Lit(Hc, 1.1f), 0, true);
		}
	}
	// fusion preview: a ghost of the result hovering over the defender a held card would fuse with
	if (D->Phase == EPhase::Playing && D->HoverResult != EUnit::None && !D->bPaused && !D->bBook
		&& D->HoverCellRow >= 0 && D->HoverCellCol >= 0)
	{
		FVector2D P;
		if (D->ProjectToScreen(APrismDirector::CellCenter(D->HoverCellRow, D->HoverCellCol, 130.f), P))
		{
			const FUnitDef& Ru = PrismData::Unit(D->HoverResult);
			const float Pulse = 0.5f + 0.5f * FMath::Sin(Now * 6.f);
			const float Rad = (19.f + 3.f * Pulse) * s;
			Disc(Canvas, float(P.X), float(P.Y), Rad * 1.6f, WithA(Ru.Color, 0.16f + 0.12f * Pulse), WithA(Ru.Color, 0.f), false);
			Disc(Canvas, float(P.X), float(P.Y), Rad, WithA(Lit(Ru.Color, 1.35f), 0.5f + 0.22f * Pulse), WithA(Lit(Ru.Color, 0.6f), 0.4f));
			Disc(Canvas, float(P.X) - Rad * 0.3f, float(P.Y) - Rad * 0.32f, Rad * 0.32f, WithA(FLinearColor::White, 0.45f), WithA(FLinearColor::White, 0.f), false);
			const FString Lbl = FString::Printf(TEXT("= %s"), *Ru.Name);
			const float Lw = TxtWidth(Lbl, 12 * s, true) + 20 * s;
			const float Bx = float(P.X) - Lw * 0.5f, By = float(P.Y) - Rad - 24 * s;
			Glass(Bx, By, Lw, 20 * s, 7 * s, s, WithA(Gold, 0.7f), WithA(Gold, 0.22f), WithA(Gold, 0.16f));
			Txt(Lbl, float(P.X), By + 10 * s, 12 * s, GoldHi, 1, true);
		}
	}
	// what you're holding: a small ghost of the card's portrait
	if (D->Phase == EPhase::Playing && PrismData::CardUnits().IsValidIndex(D->HeldUnit()))
	{
		const int32 HeldIdx = D->HeldUnit();   // a tray card or a belt card
		const FUnitDef& U = PrismData::Unit(PrismData::CardUnits()[HeldIdx]);
		const float Mx = float(D->Mouse.X), My = float(D->Mouse.Y);
		const float Gw = 44 * s, Gh = 36 * s, Gx = Mx - Gw * 0.5f, Gy = My - Gh - 14 * s;
		Shadow(Canvas, Gx, Gy, Gw, Gh, 7 * s, s, 0.45f);
		Halo(Canvas, Gx, Gy, Gw, Gh, 7 * s, 8 * s, WithA(Gold, 0.4f));
		if (UTextureRenderTarget2D* Pic = D->Portrait(HeldIdx))
			DrawTexture(Pic, Gx, Gy, Gw, Gh, 0.f, 0.f, 1.f, 1.f, FLinearColor::White, BLEND_Opaque);
		else
			RRect(Canvas, Gx, Gy, Gw, Gh, 7 * s, WithA(Lit(D->CardColor(PrismData::CardUnits()[HeldIdx]), 1.2f), 0.95f), WithA(Lit(D->CardColor(PrismData::CardUnits()[HeldIdx]), 0.6f), 0.95f));
		Stroke(Canvas, Gx, Gy, Gw, Gh, 7 * s, 1.8f * s, GoldHi, Gold);
		Seg(Canvas, FVector2D(Mx, Gy + Gh + 1 * s), FVector2D(Mx, My - 2 * s), 1.5f * s, WithA(Gold, 0.8f), WithA(Gold, 0.f));
	}
}

// ---------------------------------------------------------------- recipe book

// shared glossy round token in a unit's colours, drawn at an explicit centre (file-local draw helpers)
static void BookChip(UCanvas* Cv, float Cx, float Cy, float Rad, const FLinearColor& Col)
{
	Disc(Cv, Cx, Cy, Rad * 1.8f, WithA(Col, 0.30f), WithA(Col, 0.f), false);
	Disc(Cv, Cx, Cy, Rad, WithA(Lit(Col, 1.35f), 1.f), WithA(Lit(Col, 0.6f), 1.f));
	Disc(Cv, Cx - Rad * 0.3f, Cy - Rad * 0.32f, Rad * 0.35f, WithA(FLinearColor::White, 0.6f), WithA(FLinearColor::White, 0.f), false);
}

void APrismHUD::BookPortrait(APrismDirector* D, EUnit Type, float Cx, float Cy, float Rad, const FLinearColor& Col, float s)
{
	UTextureRenderTarget2D* Pic = D->CodexPortrait(Type);
	if (!Pic) { BookChip(Canvas, Cx, Cy, Rad, Col); return; }   // fall back to the orb until its studio has a picture
	const float Side = Rad * 2.3f;
	const float Px = Cx - Side * 0.5f, Py = Cy - Side * 0.5f;
	const float R = FMath::Min(Side * 0.3f, 9 * s);
	const FLinearColor Frame(0.03f, 0.05f, 0.09f, 1.f);   // the dark glass the tile sits on, for rounded corners
	Disc(Canvas, Cx, Cy + Rad * 0.1f, Rad * 1.7f, WithA(Col, 0.30f), WithA(Col, 0.f), false);   // soft colour halo
	RRect(Canvas, Px, Py, Side, Side, R, WithA(Lit(Col, 0.6f), 0.95f), Frame);
	DrawTexture(Pic, Px, Py, Side, Side, 0.f, 0.f, 1.f, 1.f, FLinearColor::White, BLEND_Opaque);
	VRect(Canvas, Px, Py + Side * 0.6f, Side, Side * 0.4f, WithA(Frame, 0.f), WithA(Frame, 0.75f));   // settle the feet into shadow
	CornerMask(Canvas, Px, Py, Side, Side, R, Frame, Frame);                                          // round the square texture back off
	Stroke(Canvas, Px, Py, Side, Side, R, 1.2f * s, WithA(Lit(Col, 1.3f), 0.75f), WithA(Col, 0.25f)); // coloured rim
}

// The Fusion Codex: a scannable index of every fusion on the left, a large featured entry on the right.
// Phase 4: the index pages 38 rows at a time, triads follow the pair recipes, gated rows read
// "Locked: ...", and a "Recipes | Murk" pill pair flips the book to the Murk bestiary.
void APrismHUD::DrawBook(APrismDirector* D, float s)
{
	const float Wd = Canvas->ClipX, Ht = Canvas->ClipY;
	VRect(Canvas, 0, 0, Wd, Ht, FLinearColor(0.f, 0.01f, 0.03f, 0.62f), FLinearColor(0.f, 0.01f, 0.03f, 0.78f));
	const TArray<FRecipe>& Rs = PrismData::Recipes();
	const TArray<FTriad>& Ts = PrismData::Triads();
	const int32 NR = Rs.Num();
	const uint32 Mask = PrismData::P4Mask();
	const FBox2D Pr = D->BookPanelRect();   // shared with the click hit-test
	const float Pw = float(Pr.GetSize().X), Ph = float(Pr.GetSize().Y);
	const float X = float(Pr.Min.X), Y = float(Pr.Min.Y);
	const bool bMurk = D->bBookMurk;
	const bool bKeeps = D->bBookKeeps && !bMurk;
	const TArray<FKeepDef>& Ks = PrismData::Keepsakes();
	Glass(X, Y, Pw, Ph, 20 * s, s, RimTop, RimBot, WithA(bMurk ? FLinearColor(0.7f, 0.35f, 1.f) : (bKeeps ? Gold : Cyan), 0.12f));
	TxtGlow(bMurk ? TEXT("Murk Bestiary") : (bKeeps ? TEXT("Keepsakes") : TEXT("Fusion Codex")), X + 180 * s, Y + 36 * s, 24 * s, FLinearColor(0.75f, 0.97f, 1.f), Cyan, 3 * s, 1);
	int32 Met = 0;
	for (int32 e = 0; e < (int32)EEnemy::Count; ++e) if (D->MurkIsSeen(e)) ++Met;
	int32 Earned = 0;
	for (const FKeepDef& Kd : Ks) if (D->Keeps.Contains(Kd.Id)) ++Earned;
	const FString Counter = bMurk ? FString::Printf(TEXT("met %d / %d foes"), Met, (int32)EEnemy::Count)
		: bKeeps ? FString::Printf(TEXT("earned %d / %d"), Earned, Ks.Num())
		: FString::Printf(TEXT("fused %d / %d recipes"), D->DiscoveredCount(), PrismData::CodexCount());
	Txt(Counter, X + Pw - 36 * s - TxtWidth(Counter, 13 * s), Y + 38 * s, 13 * s, GoldHi, 0, true);

	// --- "Recipes | Murk | Keepsakes" mode pills (shared rects with the click hit-test) ---
	static const TCHAR* ModeNames[3] = { TEXT("Recipes"), TEXT("Murk"), TEXT("Keepsakes") };
	for (int32 m = 0; m < 3; ++m)
	{
		const FBox2D Mb = D->BookModeRect(m);
		const bool bOn = m == D->BookMode();
		const float Mx = float(Mb.Min.X), My = float(Mb.Min.Y), Mw = float(Mb.GetSize().X), Mh = float(Mb.GetSize().Y);
		RRect(Canvas, Mx, My, Mw, Mh, Mh * 0.5f, WithA(bOn ? Gold : Cyan, bOn ? 0.30f : 0.10f), WithA(bOn ? Gold : Cyan, bOn ? 0.14f : 0.04f), 0.f);
		Stroke(Canvas, Mx, My, Mw, Mh, Mh * 0.5f, 1.f * s, WithA(bOn ? GoldHi : Cyan, bOn ? 0.8f : 0.3f), WithA(bOn ? Gold : Cyan, 0.15f));
		Txt(ModeNames[m], Mx + Mw * 0.5f, My + Mh * 0.5f, 12 * s, bOn ? GoldHi : Ink, 1, true);
	}

	// right featured panel geometry, shared by both pages
	const float Dx = X + 360 * s, Dw = Pw - 360 * s - 34 * s, Dcx = Dx + Dw * 0.5f;
	const float Dtop = Y + 80 * s;
	const FBox2D First = D->BookRowRect(0);
	const float IdxTop = float(First.Min.Y), IdxW = 300 * s;
	RRect(Canvas, X + 34 * s + IdxW + 12 * s, IdxTop, 1.5f * s, APrismDirector::BookRowsPerCol * float(First.GetSize().Y), 0.75f * s, WithA(Cyan, 0.25f), WithA(Cyan, 0.05f), 0.f); // vertical divider

	// word-wrapped, centred paragraph in the featured panel; advances By
	auto Wrap = [&](const FString& Text, float& By)
	{
		TArray<FString> Words; Text.ParseIntoArray(Words, TEXT(" "), true);
		FString Ln; const float MaxW = Dw - 48 * s;
		for (const FString& W : Words)
		{
			const FString Try = Ln.IsEmpty() ? W : Ln + TEXT(" ") + W;
			if (TxtWidth(Try, 13.5f * s) > MaxW && !Ln.IsEmpty()) { Txt(Ln, Dcx, By, 13.5f * s, WithA(Ink, 0.82f), 1); By += 22 * s; Ln = W; }
			else Ln = Try;
		}
		if (!Ln.IsEmpty()) { Txt(Ln, Dcx, By, 13.5f * s, WithA(Ink, 0.82f), 1); By += 22 * s; }
	};
	// three stat pills centred under the blurb
	auto Pills3 = [&](float Sy, const TCHAR* L0, const FString& V0, const FLinearColor& C0, const TCHAR* L1, const FString& V1, const FLinearColor& C1,
		const TCHAR* L2, const FString& V2, const FLinearColor& C2)
	{
		auto Pill = [&](float Px, const TCHAR* Label, const FString& Val, const FLinearColor& Col)
		{
			RRect(Canvas, Px, Sy - 20 * s, 128 * s, 40 * s, 8 * s, WithA(Col, 0.14f), WithA(Col, 0.06f), 0.f);
			Stroke(Canvas, Px, Sy - 20 * s, 128 * s, 40 * s, 8 * s, 1.f * s, WithA(Col, 0.4f), WithA(Col, 0.12f));
			Txt(Label, Px + 64 * s, Sy - 9 * s, 10 * s, WithA(Dim, 0.9f), 1);
			Txt(Val, Px + 64 * s, Sy + 7 * s, 16 * s, Col, 1, true);
		};
		const float TotalW = 128 * s * 3 + 12 * s * 2;
		float Px = Dcx - TotalW * 0.5f;
		Pill(Px, L0, V0, C0); Px += 140 * s;
		Pill(Px, L1, V1, C1); Px += 140 * s;
		Pill(Px, L2, V2, C2);
	};
	// the live studio picture of a Murk type, framed like BookPortrait (an orb until its studio has a picture)
	auto MurkPic = [&](EEnemy Type, float Cx, float Cy, float Rad, const FLinearColor& Col, bool bSeen)
	{
		UTextureRenderTarget2D* Pic = bSeen ? D->MurkPortrait(Type) : nullptr;
		if (!Pic) { BookChip(Canvas, Cx, Cy, Rad, bSeen ? Col : FLinearColor(0.12f, 0.1f, 0.16f, 0.9f)); return; }
		const float Side = Rad * 2.3f;
		const float Px = Cx - Side * 0.5f, Py = Cy - Side * 0.5f;
		const float R = FMath::Min(Side * 0.3f, 9 * s);
		const FLinearColor Frame(0.03f, 0.05f, 0.09f, 1.f);
		Disc(Canvas, Cx, Cy + Rad * 0.1f, Rad * 1.7f, WithA(Col, 0.30f), WithA(Col, 0.f), false);
		RRect(Canvas, Px, Py, Side, Side, R, WithA(Lit(Col, 0.6f), 0.95f), Frame);
		DrawTexture(Pic, Px, Py, Side, Side, 0.f, 0.f, 1.f, 1.f, FLinearColor::White, BLEND_Opaque);
		VRect(Canvas, Px, Py + Side * 0.6f, Side, Side * 0.4f, WithA(Frame, 0.f), WithA(Frame, 0.75f));
		CornerMask(Canvas, Px, Py, Side, Side, R, Frame, Frame);
		Stroke(Canvas, Px, Py, Side, Side, R, 1.2f * s, WithA(Lit(Col, 1.3f), 0.75f), WithA(Col, 0.25f));
	};

	if (bKeeps)
	{
		// --- Keepsakes ledger: every entry in the index's two columns, earned ones lit; the right page shows
		// the picked one, then the lifetime records the ledger is judged on ---
		Txt(TEXT("Earned once, paid once"), X + 34 * s, Y + 70 * s, 11.5f * s, WithA(Dim, 0.95f), 0);
		const int32 KF = D->KeepFeatured();
		for (int32 k = 0; k < Ks.Num() && k < APrismDirector::BookPageRows; ++k)
		{
			const FBox2D Rb = D->BookRowRect(k);
			const float Lx = float(Rb.Min.X) + 2 * s, Ly = float(Rb.GetCenter().Y), Rh = float(Rb.GetSize().Y);
			const bool bGot = D->Keeps.Contains(Ks[k].Id);
			if (k == KF) RRect(Canvas, float(Rb.Min.X), float(Rb.Min.Y) + 1 * s, float(Rb.GetSize().X), Rh - 2 * s, 5 * s, WithA(Gold, 0.18f), WithA(Gold, 0.07f), 0.f);
			Gem(Canvas, Lx + 9 * s, Ly, 4.5f * s, bGot ? GoldHi : WithA(Dim, 0.45f));
			Txt(Ks[k].Name, Lx + 22 * s, Ly, 10.5f * s, k == KF ? GoldHi : (bGot ? Ink : WithA(Dim, 0.7f)), 0);
		}
		if (Ks.IsValidIndex(KF))
		{
			const FKeepDef& Kd = Ks[KF];
			const bool bGot = D->Keeps.Contains(Kd.Id);
			if (bGot) Twinkle(Canvas, Dcx, Dtop + 46 * s, 30 * s * (0.85f + 0.15f * FMath::Sin(Now * 2.5f)), WithA(GoldHi, 0.95f));
			else Gem(Canvas, Dcx, Dtop + 46 * s, 16 * s, WithA(Dim, 0.6f));
			TxtGlow(Kd.Name, Dcx, Dtop + 108 * s, 30 * s, GoldHi, Gold, 2 * s, 1);
			Txt(bGot ? TEXT("earned") : TEXT("not yet earned"), Dcx, Dtop + 132 * s, 11 * s, bGot ? WithA(Cyan, 0.85f) : Dim, 1);
			FadeLine(Canvas, Dx + 30 * s, Dx + Dw - 30 * s, Dtop + 150 * s, 1.f * s, WithA(Cyan, 0.4f));
			float By = Dtop + 178 * s;
			FString Rule = Kd.Text;
			if (Rule.Len() > 0) Rule[0] = FChar::ToUpper(Rule[0]);
			Wrap(Rule + TEXT("."), By);
			Pills3(By + 20 * s,
				TEXT("REWARD"), FString::Printf(TEXT("+%d"), Kd.Reward), GoldHi,
				TEXT("EARNED"), FString::Printf(TEXT("%d/%d"), Earned, Ks.Num()), Cyan,
				TEXT("FACETS"), FString::Printf(TEXT("%d"), D->Facets), FLinearColor(0.62f, 0.85f, 1.f));
			// lifetime records, two columns of label and value
			const FRecords& R = D->Records;
			const FString Vals[12] = {
				FString::FromInt(R.Runs), FString::FromInt(R.TotalWins()), FText::AsNumber(R.TotalKills()).ToString(),
				FString::Printf(TEXT("%d/%d"), R.KillKinds(), (int32)EEnemy::Count), FString::FromInt(R.Fuse[1] + R.Fuse[2] + R.Fuse[3]),
				FString::FromInt(R.Motes), FText::AsNumber(R.Glow).ToString(), FString::FromInt(R.Pylons),
				FString::Printf(TEXT("%d:%02d"), R.PlaySeconds / 3600, (R.PlaySeconds / 60) % 60), FString::Printf(TEXT("x%d"), R.BestCombo),
				FString::FromInt(R.DailyWins), FString::FromInt(D->DailyPeak) };
			static const TCHAR* Labels[12] = { TEXT("runs"), TEXT("wins"), TEXT("Murk cleared"), TEXT("kinds cleared"), TEXT("fusions"),
				TEXT("motes"), TEXT("glow gathered"), TEXT("pylons spent"), TEXT("hours played"), TEXT("best combo"), TEXT("Daily wins"), TEXT("best Daily streak") };
			const float Ry0 = By + 62 * s, ColW = (Dw - 60 * s) * 0.5f;
			Txt(TEXT("LIFETIME RECORDS"), Dcx, Ry0, 10 * s, WithA(Dim, 0.9f), 1, true, 0.f);
			for (int32 i = 0; i < 12; ++i)
			{
				const float Rx = Dx + 30 * s + (i % 2) * (ColW + 0.f), Ry = Ry0 + 20 * s + (i / 2) * 18 * s;
				Txt(Labels[i], Rx + 6 * s, Ry, 11 * s, WithA(Ink, 0.75f), 0);
				Txt(Vals[i], Rx + ColW - 10 * s - TxtWidth(Vals[i], 11.5f * s, true), Ry, 11.5f * s, GoldHi, 0, true);
			}
		}
	}
	else if (bMurk)
	{
		// --- Murk page: every foe type in two index columns; a foe not yet met is "???" ---
		Txt(TEXT("Foes met in the field"), X + 34 * s, Y + 70 * s, 11.5f * s, WithA(Dim, 0.95f), 0);
		const int32 MF = D->MurkFeatured();
		for (int32 e = 0; e < (int32)EEnemy::Count; ++e)
		{
			const FBox2D Rb = D->BookRowRect(e);
			const float Lx = float(Rb.Min.X) + 2 * s, Ly = float(Rb.GetCenter().Y), Rh = float(Rb.GetSize().Y);
			const bool bSeen = D->MurkIsSeen(e);
			const FEnemyDef& Ed = PrismData::Enemy((EEnemy)e);
			if (e == MF) RRect(Canvas, float(Rb.Min.X), float(Rb.Min.Y) + 1 * s, float(Rb.GetSize().X), Rh - 2 * s, 5 * s, WithA(Gold, 0.18f), WithA(Gold, 0.07f), 0.f);
			MurkPic((EEnemy)e, Lx + 9 * s, Ly, 7 * s, Ed.Color, bSeen);
			Txt(bSeen ? Ed.Name : FString(TEXT("???")), Lx + 22 * s, Ly, 10.5f * s, e == MF ? GoldHi : (bSeen ? Ink : WithA(Dim, 0.6f)), 0);
		}
		const bool bSeen = D->MurkIsSeen(MF);
		const FEnemyDef& Ed = PrismData::Enemy((EEnemy)MF);
		MurkPic((EEnemy)MF, Dcx, Dtop + 46 * s, 40 * s, Ed.Color, bSeen);
		TxtGlow(bSeen ? Ed.Name : FString(TEXT("???")), Dcx, Dtop + 108 * s, 30 * s, GoldHi, Gold, 2 * s, 1);
		if (bSeen)
		{
			if (Ed.bBoss) Txt(TEXT("a herald of the Murk"), Dcx, Dtop + 132 * s, 11 * s, WithA(Cyan, 0.8f), 1);
			FadeLine(Canvas, Dx + 30 * s, Dx + Dw - 30 * s, Dtop + 150 * s, 1.f * s, WithA(Cyan, 0.4f));
			float By = Dtop + 178 * s;
			Wrap(Ed.Blurb, By);
			Pills3(By + 20 * s,
				TEXT("HEALTH"), FString::Printf(TEXT("%d"), (int32)Ed.HP), FLinearColor(0.55f, 0.95f, 0.6f),
				TEXT("SPEED"), FString::Printf(TEXT("%.2f t/s"), Ed.Speed), Cyan,
				TEXT("ARMOR"), FString::Printf(TEXT("%d"), (int32)Ed.Armor), GoldHi);
		}
		else
		{
			Txt(TEXT("not yet met"), Dcx, Dtop + 132 * s, 11 * s, Dim, 1);
			float By = Dtop + 178 * s;
			Wrap(TEXT("This foe has not crossed your lanes yet. Hold a day where it walks and its page fills in."), By);
		}
	}
	else
	{
		// featured entry: the selected row, else a fresh discovery on this tab, else the tab's first row
		const int32 Feat = D->BookFeatured();

		// --- tabs: recipes grouped by the tier of their result, each with its fused count ---
		static const TCHAR* TabNames[APrismDirector::BookTabs] = { TEXT("Fusions"), TEXT("Apex"), TEXT("Ultimate") };
		for (int32 t = 0; t < APrismDirector::BookTabs; ++t)
		{
			const FBox2D Tb = D->BookTabRect(t);
			const bool bOn = t == D->BookTab;
			const TArray<int32> TRows = APrismDirector::BookRows(t);
			int32 Fused = 0;
			for (int32 Ri : TRows) if (D->IsDiscovered(Ri)) ++Fused;
			const float Tx = float(Tb.Min.X), Tyy = float(Tb.Min.Y), Tw = float(Tb.GetSize().X), Th = float(Tb.GetSize().Y);
			RRect(Canvas, Tx, Tyy, Tw, Th, Th * 0.5f, WithA(bOn ? Gold : Cyan, bOn ? 0.30f : 0.10f), WithA(bOn ? Gold : Cyan, bOn ? 0.14f : 0.04f), 0.f);
			Stroke(Canvas, Tx, Tyy, Tw, Th, Th * 0.5f, 1.f * s, WithA(bOn ? GoldHi : Cyan, bOn ? 0.8f : 0.3f), WithA(bOn ? Gold : Cyan, 0.15f));
			const FString Name = TabNames[t];
			const FString Cnt = FString::Printf(TEXT("%d/%d"), Fused, TRows.Num());
			const float Nw = TxtWidth(Name, 12 * s, true), Gw = 5 * s, Cw = TxtWidth(Cnt, 9.5f * s);
			const float Sx = Tx + Tw * 0.5f - (Nw + Gw + Cw) * 0.5f, Cy = Tyy + Th * 0.5f;
			Txt(Name, Sx, Cy, 12 * s, bOn ? GoldHi : Ink, 0, true);
			Txt(Cnt, Sx + Nw + Gw, Cy + 0.5f * s, 9.5f * s, bOn ? WithA(GoldHi, 0.85f) : WithA(Dim, 0.9f), 0);
		}

		// a hidden entry (gated, not fused yet) is a dark orb with a "?" until its clues fill in
		const FLinearColor Shade(0.16f, 0.15f, 0.24f);
		auto HiddenOrb = [&](float Cx, float Cy, float Rad)
		{
			BookChip(Canvas, Cx, Cy, Rad, Shade);
			Txt(TEXT("?"), Cx, Cy, Rad * 1.4f, WithA(Ink, 0.75f), 1, true);
		};
		// the units of a Codex entry: A, B (and a triad's catalyst)
		auto EntryParts = [&](int32 Idx, TArray<EUnit, TInlineAllocator<3>>& Out)
		{
			if (Idx < NR) { Out.Add(Rs[Idx].A); Out.Add(Rs[Idx].B); }
			else if (Ts.IsValidIndex(Idx - NR)) { Out.Add(Ts[Idx - NR].A); Out.Add(Ts[Idx - NR].B); Out.Add(Ts[Idx - NR].Cat); }
		};
		// --- left index: the current page of the tab, in two sub-columns, each row with a tiny portrait ---
		const TArray<int32> TabRows = APrismDirector::BookRows(D->BookTab);
		const int32 Pages = APrismDirector::BookPages(D->BookTab);
		const int32 Page = FMath::Clamp(D->BookPage, 0, Pages - 1);
		const int32 P0 = Page * APrismDirector::BookPageRows, P1 = FMath::Min(TabRows.Num(), P0 + APrismDirector::BookPageRows);
		for (int32 At = P0; At < P1; ++At)
		{
			const int32 i = TabRows[At];
			const FBox2D Rb = D->BookRowRect(At - P0);
			const float Lx = float(Rb.Min.X) + 2 * s, Ly = float(Rb.GetCenter().Y), Rh = float(Rb.GetSize().Y);
			const bool bDisc = D->IsDiscovered(i);
			const bool bOpen = PrismData::RecipeOpen(PrismData::CodexGate(i), Mask);
			if (i == Feat) RRect(Canvas, float(Rb.Min.X), float(Rb.Min.Y) + 1 * s, float(Rb.GetSize().X), Rh - 2 * s, 5 * s, WithA(Gold, 0.18f), WithA(Gold, 0.07f), 0.f);
			// every row names its result; a recipe not yet fused is drawn dimmed, a locked one dimmer still
			const EUnit Res = PrismData::CodexResult(i);
			const FUnitDef& Ou = PrismData::Unit(Res);
			const bool bHid = D->IsHiddenEntry(i);
			const int32 Clue = D->ClueOf(i);
			const FString RowName = bHid && Clue < PrismData::MaxClue ? FString(TEXT("???")) : Ou.Name;
			if (bHid) HiddenOrb(Lx + 9 * s, Ly, 6 * s);
			else BookPortrait(D, Res, Lx + 9 * s, Ly, 7 * s, bDisc ? D->CardColor(Res) : WithA(D->CardColor(Res), bOpen ? 0.35f : 0.18f), s);
			Txt(RowName, Lx + 22 * s, Ly, 10.5f * s, i == Feat ? GoldHi : (bDisc ? Ink : WithA(Dim, bOpen ? 0.7f : 0.4f)), 0);
			if (bHid)
			{
				// its ingredient glyphs: the first always, the rest once a near-miss drop gave the clue
				TArray<EUnit, TInlineAllocator<3>> Parts; EntryParts(i, Parts);
				float Gx = Lx + 22 * s + TxtWidth(RowName, 10.5f * s) + 9 * s;
				for (int32 k = 0; k < Parts.Num(); ++k, Gx += 11 * s)
				{
					if (k == 0 || Clue >= 1) BookChip(Canvas, Gx, Ly, 3.6f * s, D->CardColor(Parts[k]));
					else { BookChip(Canvas, Gx, Ly, 3.6f * s, Shade); Txt(TEXT("?"), Gx, Ly, 6.5f * s, WithA(Ink, 0.6f), 1, true); }
				}
			}
			float Rx = float(Rb.Max.X) - 4 * s;   // right-aligned tags, laid out leftward
			if (!bOpen) { Rx -= TxtWidth(TEXT("locked"), 8.5f * s); Txt(TEXT("locked"), Rx, Ly, 8.5f * s, WithA(Dim, 0.55f), 0); }
			else if (i >= NR && Ts.IsValidIndex(i - NR))
			{
				// a triad row names its shape: the catalyst stands in the lane, or in the column
				const TCHAR* Shp = Ts[i - NR].Shape == ETriadShape::Column ? TEXT("column") : TEXT("lane");
				Rx -= TxtWidth(Shp, 8.5f * s);
				Txt(Shp, Rx, Ly, 8.5f * s, WithA(Cyan, 0.6f), 0);
			}
			if (!bHid)
			{
				// recipe mastery pips: one per tier reached (5 / 15 / 40 fusions)
				const int32 Tier = D->MasteryOf(i);
				Rx -= 6 * s;
				for (int32 k = 2; k >= 0; --k, Rx -= 7 * s)
				{
					const bool bOnPip = k < Tier;
					Disc(Canvas, Rx - 2.5f * s, Ly, 2.4f * s, bOnPip ? WithA(GoldHi, 1.f) : WithA(Dim, 0.35f), bOnPip ? WithA(Gold, 0.9f) : WithA(Dim, 0.2f));
				}
			}
		}
		// --- page arrows in the footer strip under the index (only when the tab has more than one page) ---
		if (Pages > 1)
		{
			for (int32 Dir = -1; Dir <= 1; Dir += 2)
			{
				const FBox2D Ab = D->BookPageArrowRect(Dir);
				const bool bCan = Dir < 0 ? Page > 0 : Page < Pages - 1;
				const float Ax = float(Ab.Min.X), Ay = float(Ab.Min.Y), Aw = float(Ab.GetSize().X), Ah = float(Ab.GetSize().Y);
				RRect(Canvas, Ax, Ay, Aw, Ah, Ah * 0.5f, WithA(Cyan, bCan ? 0.16f : 0.05f), WithA(Cyan, bCan ? 0.06f : 0.02f), 0.f);
				Stroke(Canvas, Ax, Ay, Aw, Ah, Ah * 0.5f, 1.f * s, WithA(Cyan, bCan ? 0.55f : 0.18f), WithA(Cyan, 0.1f));
				Txt(Dir < 0 ? TEXT("<") : TEXT(">"), Ax + Aw * 0.5f, Ay + Ah * 0.5f, 12 * s, bCan ? Ink : WithA(Dim, 0.5f), 1, true);
			}
			const FString Pg = FString::Printf(TEXT("page %d/%d"), Page + 1, Pages);
			Txt(Pg, X + 172 * s, float(D->BookPageArrowRect(1).GetCenter().Y), 11 * s, WithA(Cyan, 0.85f), 1);
		}

		// --- right featured panel ---
		const bool bTriad = Feat >= NR && Ts.IsValidIndex(Feat - NR);
		const EUnit FA = bTriad ? Ts[Feat - NR].A : Rs[Feat].A;
		const EUnit FB = bTriad ? Ts[Feat - NR].B : Rs[Feat].B;
		const EUnit FRes = PrismData::CodexResult(Feat);
		const uint8 FGate = PrismData::CodexGate(Feat);
		const FUnitDef& A = PrismData::Unit(FA);
		const FUnitDef& B = PrismData::Unit(FB);
		const FUnitDef& Out = PrismData::Unit(FRes);
		// a hidden entry shows one ingredient; clues add the second (and a triad's catalyst), then the result
		const bool bFHid = D->IsHiddenEntry(Feat);
		const int32 FClue = D->ClueOf(Feat);
		const bool bVeil = bFHid && FClue < PrismData::MaxClue;   // the result is still unknown
		const bool bHideB = bFHid && FClue < 1;
		if (bFHid) HiddenOrb(Dcx, Dtop + 46 * s, 34 * s);
		else BookPortrait(D, FRes, Dcx, Dtop + 46 * s, 40 * s, D->CardColor(FRes), s);
		TxtGlow(bVeil ? FString(TEXT("???")) : Out.Name, Dcx, Dtop + 108 * s, 30 * s, GoldHi, Gold, 2 * s, 1);
		if (!PrismData::RecipeOpen(FGate, Mask)) Txt(PrismData::GateLockText(FGate), Dcx, Dtop + 132 * s, 11.5f * s, FLinearColor(1.f, 0.6f, 0.45f), 1, true);
		else if (!D->IsDiscovered(Feat)) Txt(bFHid ? TEXT("hidden recipe - not yet fused") : TEXT("not yet fused"), Dcx, Dtop + 132 * s, 11 * s, Dim, 1);
		else
		{
			// recipe mastery: the tier reached and the fusions to the next one
			const int32 Tier = D->MasteryOf(Feat);
			const int32 Count = D->FuseCounts.IsValidIndex(Feat) ? D->FuseCounts[Feat] : 0;
			const FString MLine = Tier >= 3 ? FString::Printf(TEXT("Mastery 3/3 - %d fusions, lustre finish"), Count)
				: FString::Printf(TEXT("Mastery %d/3 - %d fusions, next at %d"), Tier, Count, PrismData::MasteryAt[Tier]);
			Txt(MLine, Dcx, Dtop + 132 * s, 11 * s, WithA(GoldHi, Tier > 0 ? 0.9f : 0.6f), 1);
		}
		// recipe equation with medium chips
		const float Ey = Dtop + 150 * s;
		const FString An = A.Name, Bn = bHideB ? FString(TEXT("???")) : B.Name;
		const float Aw = TxtWidth(An, 14 * s), Bw = TxtWidth(Bn, 14 * s);
		const float EqW = 11 * s + 6 * s + Aw + 16 * s + 11 * s + 6 * s + Bw;
		float Ex = Dcx - EqW * 0.5f;
		BookPortrait(D, FA, Ex + 8 * s, Ey, 8 * s, D->CardColor(FA), s); Ex += 11 * s + 6 * s;
		Txt(An, Ex, Ey, 14 * s, Ink, 0); Ex += Aw + 6 * s;
		Txt(TEXT("+"), Ex + 5 * s, Ey, 14 * s, Dim, 1, true); Ex += 16 * s;
		if (bHideB) HiddenOrb(Ex + 8 * s, Ey, 7 * s);
		else BookPortrait(D, FB, Ex + 8 * s, Ey, 8 * s, D->CardColor(FB), s);
		Ex += 11 * s + 6 * s;
		Txt(Bn, Ex, Ey, 14 * s, bHideB ? Dim : Ink, 0);
		if (bTriad)
		{
			// a triad: the catalyst stands beside the target in the lane (a lane triad) or above / below it in the
			// same column (a column triad), and is consumed
			const bool bCol = Ts[Feat - NR].Shape == ETriadShape::Column;
			const FString CatLine = FString::Printf(TEXT("+ %s %s  -  catalyst must be unranked"), bHideB ? TEXT("???") : *PrismData::Unit(Ts[Feat - NR].Cat).Name,
				bCol ? TEXT("above or below, in the same column") : TEXT("beside, in the same lane"));
			Txt(CatLine, Dcx, Ey + 22 * s, 11 * s, WithA(Cyan, 0.8f), 1);
		}
		else if (bVeil)
		{
			Txt(TEXT("a hidden route"), Dcx, Ey + 22 * s, 11 * s, WithA(Cyan, 0.8f), 1);
		}
		else
		{
			// how many routes reach this result, and how many of them have been fused
			const int32 WaysT = PrismData::WaysTotal(FRes);
			const FString Ways = FString::Printf(TEXT("%d/%d ways"), D->WaysKnown(FRes), WaysT);
			Txt(Rs[Feat].bOrdered ? Ways + TEXT("  -  place the first, drop the second") : Ways, Dcx, Ey + 22 * s, 11 * s, WithA(Cyan, 0.8f), 1);
		}
		FadeLine(Canvas, Dx + 30 * s, Dx + Dw - 30 * s, Ey + 44 * s, 1.f * s, WithA(Cyan, 0.4f));
		float By = Ey + 72 * s;
		if (bVeil)
		{
			// nothing more to show until the result is known: say how clues are earned
			Wrap(bHideB ? TEXT("Drop a card onto a defender that shares a unit with this recipe. A near miss flickers \"close\" and reveals the second ingredient.")
				: TEXT("One more near miss on these ingredients reveals what this recipe makes."), By);
		}
		else
		{
		Wrap(Out.Blurb, By);
		if (PrismData::Tier(FRes) >= 3 && !Out.SigText.IsEmpty())
		{
			// an ultimate's signature rule, the one thing no lower tier does: smaller, in cyan, under the blurb
			TArray<FString> Words; Out.SigText.ParseIntoArray(Words, TEXT(" "), true);
			FString Ln; const float MaxW = Dw - 48 * s;
			By -= 4 * s;
			for (const FString& W : Words)
			{
				const FString Try = Ln.IsEmpty() ? W : Ln + TEXT(" ") + W;
				if (TxtWidth(Try, 12 * s) > MaxW && !Ln.IsEmpty()) { Txt(Ln, Dcx, By, 12 * s, WithA(Cyan, 0.9f), 1); By += 18 * s; Ln = W; }
				else Ln = Try;
			}
			if (!Ln.IsEmpty()) { Txt(Ln, Dcx, By, 12 * s, WithA(Cyan, 0.9f), 1); By += 18 * s; }
		}
		// the real field cost: this route's ingredients (each at its own effective cost) plus any ultimate fee
		int32 Ca = 0, Cb = 0, Cc = 0, Fee = 0;
		const int32 Eff = PrismData::CodexEffectiveCost(Feat, Ca, Cb, Cc, Fee);
		Pills3(By + 20 * s,
			TEXT("HEALTH"), FString::Printf(TEXT("%d"), (int32)Out.HP), FLinearColor(0.55f, 0.95f, 0.6f),
			TEXT("COST"), FString::Printf(TEXT("%d"), Eff), GoldHi,
			TEXT("COOLDOWN"), FString::Printf(TEXT("%.0fs"), Out.Cooldown), Cyan);
		FString CostLn = FString::Printf(TEXT("Cost %d = %s %d + %s %d"), Eff, *A.Name, Ca, *B.Name, Cb);
		if (bTriad) CostLn += FString::Printf(TEXT(" + %s %d"), *PrismData::Unit(Ts[Feat - NR].Cat).Name, Cc);
		if (Fee > 0) CostLn += FString::Printf(TEXT(" + fee %d"), Fee);
		Txt(CostLn, Dcx, By + 58 * s, FMath::Min(13 * s, 13 * s * (Dw - 40 * s) / FMath::Max(TxtWidth(CostLn, 13 * s, true), 1.f)), GoldHi, 1, true);
		const float Dps = PrismData::PaperDps(FRes);
		const FString DpsLn = Dps > 0.f && Eff > 0
			? FString::Printf(TEXT("%.2f dps per glow  (%.0f dps / %d glow)"), Dps / float(Eff), Dps, Eff)
			: FString(TEXT("dps per glow: -  (no steady damage)"));
		Txt(DpsLn, Dcx, By + 78 * s, 12 * s, WithA(Ink, 0.8f), 1);
		}
	}
	// footer: KeyCap + word pairs, centred under the featured panel
	struct FKeyPair { TArray<FString> Caps; FString Word; };
	TArray<FKeyPair> Keys;
	auto AddKeys = [&Keys](std::initializer_list<const TCHAR*> Caps, const TCHAR* Word)
	{
		FKeyPair P; for (const TCHAR* C : Caps) P.Caps.Add(C); P.Word = Word; Keys.Add(P);
	};
	AddKeys({ TEXT("Arrows") }, TEXT("browse"));
	if (!bMurk && !bKeeps) AddKeys({ TEXT(","), TEXT(".") }, TEXT("page"));
	AddKeys({ TEXT("/") }, bMurk ? TEXT("Keepsakes") : (bKeeps ? TEXT("recipes") : TEXT("Murk")));
	AddKeys({ TEXT("Tab"), TEXT("Esc") }, TEXT("close"));
	auto CapWidth = [&](const FString& K) { return FMath::Max(17 * s, TxtWidth(K, 10 * s, true) + 10 * s); };   // KeyCap's width
	const float Gap = 18 * s;
	float LineW = 0.f;
	for (const auto& Kp : Keys)
	{
		for (const FString& K : Kp.Caps) LineW += CapWidth(K) + 4 * s;
		LineW += 2 * s + TxtWidth(Kp.Word, 12 * s) + Gap;
	}
	LineW -= Gap;
	const float Ty = Y + Ph - 24 * s;
	float Lx = Dcx - LineW * 0.5f;
	for (const auto& Kp : Keys)
	{
		for (const FString& K : Kp.Caps) { float Kw = 0.f; KeyCap(Lx, Ty, K, s, Kw); Lx += Kw + 4 * s; }
		Lx += 2 * s;
		Txt(Kp.Word, Lx, Ty, 12 * s, Dim, 0);
		Lx += TxtWidth(Kp.Word, 12 * s) + Gap;
	}
}

// ---------------------------------------------------------------- atmosphere

namespace
{
	float Hash01(int32 I, int32 K) { return FMath::Frac(FMath::Sin(I * 12.9898f + K * 78.233f) * 43758.5453f); }

	// glossy round token in a unit's colours
	void Chip(UCanvas* Cv, float Cx, float Cy, float R, const FLinearColor& C)
	{
		Disc(Cv, Cx, Cy, R * 1.8f, WithA(C, 0.3f), WithA(C, 0.f), false);
		Disc(Cv, Cx, Cy, R, WithA(Lit(C, 1.35f), 1.f), WithA(Lit(C, 0.6f), 1.f));
		Disc(Cv, Cx - R * 0.3f, Cy - R * 0.32f, R * 0.35f, WithA(FLinearColor::White, 0.6f), WithA(FLinearColor::White, 0.f), false);
	}

	// one tumbling petal: a pointed oval, pale at the base and deeper toward the tip, with a soft vein
	void Petal(UCanvas* Cv, float Cx, float Cy, float Len, float Wid, float Ang, const FLinearColor& Base, const FLinearColor& Tip)
	{
		const FVector2D C(Cx, Cy), Ax(FMath::Cos(Ang), FMath::Sin(Ang)), Ay(-Ax.Y, Ax.X);
		constexpr int32 N = 16;
		FVector2D Prev = C;
		FLinearColor PrevC = Base;
		for (int32 i = 0; i <= N; ++i)
		{
			const float T = 2.f * PI * i / N, Ct = FMath::Cos(T);
			// narrower toward the tip so it reads as a petal, not an egg
			const float Narrow = 1.f - 0.35f * FMath::Max(Ct, 0.f);
			const FVector2D P = C + Ax * (Ct * Len) + Ay * (FMath::Sin(T) * Wid * Narrow);
			const FLinearColor Pc = Mix(Base, Tip, 0.5f + 0.5f * Ct);
			if (i > 0) Tri(C, Prev, P, Lit(Base, 1.08f), PrevC, Pc);
			Prev = P; PrevC = Pc;
		}
		Tri(C - Ax * (Len * 0.8f) - Ay * 0.35f, C + Ax * (Len * 0.75f), C - Ax * (Len * 0.8f) + Ay * 0.35f,
			WithA(Lit(Tip, 0.8f), 0.f), WithA(Lit(Tip, 0.8f), Tip.A * 0.5f), WithA(Lit(Tip, 0.8f), 0.f));
	}
}

void APrismHUD::DrawAtmosphere(APrismDirector* D, float s)
{
	const float Wd = Canvas->ClipX, Ht = Canvas->ClipY;
	const bool bTitle = D->Phase == EPhase::Title;
	const bool bNight = !bTitle && D->CurBoard == EBoard::Night;
	// Duskhollow: a deep blue dusk over the whole garden, and no sunbeams
	if (bNight) VRect(Canvas, 0, 0, Wd, Ht, FLinearColor(0.01f, 0.02f, 0.09f, 0.66f), FLinearColor(0.02f, 0.01f, 0.07f, 0.5f));

	// slow warm sunbeams slanting in from the top left
	const FLinearColor Beam(1.f, 0.88f, 0.62f, 1.f);
	for (int32 i = 0; i < (bNight ? 0 : 4); ++i)
	{
		const float Sway = FMath::Sin(Now * 0.11f + i * 1.7f) * 30.f * s;
		const float Breath = 0.6f + 0.4f * FMath::Sin(Now * 0.23f + i * 2.3f);
		const float A = (bTitle ? 0.075f : 0.045f) * Breath;
		const float X0 = Wd * (0.04f + 0.19f * i) + Sway, W0 = (34.f + 22.f * Hash01(i, 7)) * s;
		const float X1 = X0 + Ht * 0.55f, W1 = W0 * 3.2f;
		const FVector2D TL(X0, 0), TC(X0 + W0 * 0.5f, 0), TR(X0 + W0, 0);
		const FVector2D BL(X1, Ht), BC(X1 + W1 * 0.5f, Ht), BR(X1 + W1, Ht);
		const FLinearColor On = WithA(Beam, A), Off = WithA(Beam, 0.f);
		Quad(TL, TC, BC, BL, Off, On, Off, Off);
		Quad(TC, TR, BR, BC, On, Off, Off, Off);
	}
	Flush(Canvas);

	// fireflies drifting over the meadow, blinking now and then
	const int32 Flies = 42;
	for (int32 i = 0; i < Flies; ++i)
	{
		const float H0 = Hash01(i, 1), H1 = Hash01(i, 2), H2 = Hash01(i, 3), H3 = Hash01(i, 4), H4 = Hash01(i, 5), H5 = Hash01(i, 6);
		const float Sp = 0.6f + H3 * 0.8f;
		const FVector P(
			FMath::Lerp(-80.f, Cols * Tile + 80.f, H0) + FMath::Sin(Now * 0.21f * Sp + H4 * 6.28f) * 70.f,
			FMath::Lerp(-60.f, Rows * Lane + 60.f, H1) + FMath::Cos(Now * 0.17f * Sp + H5 * 6.28f) * 50.f,
			FMath::Lerp(40.f, 250.f, H2) + FMath::Sin(Now * 0.65f * Sp + H4 * 4.f) * 22.f);
		FVector2D Sc;
		if (!D->ProjectToScreen(P, Sc)) continue;
		if (Sc.X < -20 || Sc.Y < -20 || Sc.X > Wd + 20 || Sc.Y > Ht + 20) continue;
		float B = 0.5f + 0.5f * FMath::Sin(Now * (1.1f + H3 * 1.6f) + H4 * 6.28f);
		B = B * B * B;
		const float A = 0.18f + 0.82f * B;
		const FLinearColor C = Mix(FLinearColor(1.f, 0.86f, 0.42f), FLinearColor(0.72f, 1.f, 0.5f), H5);
		const float X = float(Sc.X), Y = float(Sc.Y);
		Disc(Canvas, X, Y, (6.f + 7.f * B) * s, WithA(C, 0.28f * A), WithA(C, 0.f), false);
		Disc(Canvas, X, Y, (1.3f + 0.9f * B) * s, WithA(Mix(C, FLinearColor::White, 0.6f), A), WithA(C, 0.6f * A), false);
		if (B > 0.8f) Twinkle(Canvas, X, Y, 9.f * s * B, WithA(Mix(C, FLinearColor::White, 0.5f), 0.7f * (B - 0.8f) * 5.f));
	}

	// blossom petals drifting down on the breeze, each with a faint shadow on the meadow; a shower when the Keep holds
	const bool bWon = D->Phase == EPhase::Won;
	const int32 Petals = bWon ? 80 : (bTitle ? 34 : 24);
	const FLinearColor PBase[3] = { FLinearColor(1.f, 0.86f, 0.91f), FLinearColor(1.f, 0.98f, 0.95f), FLinearColor(1.f, 0.93f, 0.66f) };
	const FLinearColor PTip[3] = { FLinearColor(0.96f, 0.5f, 0.66f), FLinearColor(0.93f, 0.78f, 0.86f), FLinearColor(0.98f, 0.66f, 0.3f) };
	for (int32 i = 0; i < Petals; ++i)
	{
		const float H0 = Hash01(i, 11), H1 = Hash01(i, 12), H2 = Hash01(i, 13), H3 = Hash01(i, 14), H4 = Hash01(i, 15), H5 = Hash01(i, 16);
		const float Life = 10.f + 6.f * H3;
		const float T = FMath::Frac(Now / Life + H0);
		const float Gx = FMath::Lerp(-220.f, Cols * Tile + 80.f, H1) + T * 300.f + FMath::Sin(Now * (0.7f + H4) + H5 * 6.28f) * 45.f;
		const float Gy = FMath::Lerp(-80.f, Rows * Lane + 80.f, H2) + FMath::Cos(Now * (0.5f + H3 * 0.6f) + H4 * 6.28f) * 30.f;
		const float Z = FMath::Lerp(560.f, 2.f, T);
		FVector2D Sc, Sh;
		if (!D->ProjectToScreen(FVector(Gx, Gy, Z), Sc)) continue;
		if (Sc.X < -30 || Sc.Y < -30 || Sc.X > Wd + 30 || Sc.Y > Ht + 30) continue;
		const float Fade = FMath::Clamp(T / 0.08f, 0.f, 1.f) * FMath::Clamp((1.f - T) / 0.1f, 0.f, 1.f);
		if (Fade <= 0.01f) continue;
		const int32 Kind = (bWon && i % 2 == 0) ? 2 : (H5 < 0.62f ? 0 : (H5 < 0.88f ? 1 : 2));
		const float Spin = (H4 > 0.5f ? 1.f : -1.f) * (0.6f + H3) * Now + H0 * 6.28f;
		const float Flip = FMath::Abs(FMath::Cos(Now * (1.2f + H2 * 1.4f) + H1 * 6.28f));
		const float Len = (5.5f + 3.f * H4) * s, Wid = FMath::Max(Len * 0.62f * Flip, 0.9f * s);
		// shadow: stronger as the petal nears the grass
		if (D->ProjectToScreen(FVector(Gx, Gy, 1.f), Sh))
		{
			const float Near = 1.f - FMath::Clamp(Z / 560.f, 0.f, 1.f);
			Disc(Canvas, float(Sh.X), float(Sh.Y), Len * (1.3f - 0.5f * Near), FLinearColor(0.f, 0.03f, 0.f, 0.22f * Near * Fade), FLinearColor(0.f, 0.03f, 0.f, 0.f), false);
		}
		// the side facing the sun is lighter
		const float Lite = 0.85f + 0.25f * Flip;
		Petal(Canvas, float(Sc.X), float(Sc.Y), Len, Wid, Spin, WithA(Lit(PBase[Kind], Lite), 0.92f * Fade), WithA(Lit(PTip[Kind], Lite), 0.92f * Fade));
	}
	Flush(Canvas);
}

// ---------------------------------------------------------------- card tips

void APrismHUD::DrawCardTip(APrismDirector* D, float s)
{
	const int32 Idx = D->HoverCard();
	if (Idx < 0) return;
	// on a belt run the tray slots hold dealt cards: the hovered slot names its card
	const bool bFromBelt = D->bBelt;
	if (bFromBelt && !D->Belt.IsValidIndex(Idx)) return;
	const int32 CardIdx = bFromBelt ? D->Belt[Idx].Card : Idx;
	if (!PrismData::CardUnits().IsValidIndex(CardIdx)) return;
	const EUnit Unit = PrismData::CardUnits()[CardIdx];
	const FUnitDef& U = PrismData::Unit(Unit);

	// Panel order:
	// stats line, a blank line, the description, a blank line, the cost, then every fusion
	// partner (no cap) under a red heading. The panel is as tall as its text plus 30.
	TArray<int32> Fuses;   // recipe indices this card takes part in (discovered or not, so the count is honest)
	const TArray<FRecipe>& Rs = PrismData::Recipes();
	for (int32 ri = 0; ri < Rs.Num(); ++ri)
		if (Rs[ri].A == Unit || Rs[ri].B == Unit) Fuses.Add(ri);
	constexpr int32 MaxRows = 8;   // the rest are a Tab away, in the Codex
	const int32 Shown = FMath::Min(Fuses.Num(), MaxRows);
	const int32 More = Fuses.Num() - Shown;

	constexpr float Pad = 30.f, NameH = 24.f, StatH = 20.f, Gap = 10.f, LineH = 16.f, HeadH = 14.f, RowH = 19.f;
	const float Content = NameH + 6.f + StatH + Gap + LineH + Gap + LineH + (Shown > 0 ? Gap + HeadH + (Shown + (More > 0 ? 1 : 0)) * RowH : 0.f);

	const FBox2D B = D->CardRect(Idx);
	const float Tw = 262 * s, Th = (Content + Pad) * s;
	const float X = FMath::Clamp(float(B.GetCenter().X) - Tw * 0.5f, 10 * s, Canvas->ClipX - Tw - 10 * s);
	const float Y = float(B.Max.Y) + 12 * s;
	const FLinearColor Uc = WithA(D->CardColor(Unit), 1.f);
	const FLinearColor Navy(0.42f, 0.6f, 1.f, 1.f);   // stats line in navy, lifted to read on dark glass

	// little notch pointing at the card
	const float Nx = float(B.GetCenter().X);
	Tri(FVector2D(Nx - 8 * s, Y + 1), FVector2D(Nx, Y - 8 * s), FVector2D(Nx + 8 * s, Y + 1), WithA(Lit(Uc, 1.2f), 0.9f), WithA(Lit(Uc, 1.2f), 0.9f), WithA(Lit(Uc, 1.2f), 0.9f));
	Flush(Canvas);
	Glass(X, Y, Tw, Th, 12 * s, s, WithA(Lit(Uc, 1.25f), 0.9f), WithA(Uc, 0.3f), WithA(Uc, 0.22f));

	float Cur = Y + Pad * 0.5f * s;   // half the padding above, half below
	Chip(Canvas, X + 22 * s, Cur + NameH * 0.5f * s, 8 * s, Uc);
	Txt(U.Name, X + 38 * s, Cur + NameH * 0.5f * s, 17 * s, Ink, 0, true);
	Cur += (NameH + 6.f) * s;

	// 1. stats line: recharge and health
	float Cx = X + 14 * s;
	const float Cy = Cur + StatH * 0.5f * s;
	auto Stat = [&](const FString& V, const FLinearColor& C)
	{
		const float W = TxtWidth(V, 11.5f * s, true) + 16.f * s;
		RRect(Canvas, Cx, Cy - 10 * s, W, 20 * s, 10 * s, WithA(C, 0.18f), WithA(C, 0.08f));
		Stroke(Canvas, Cx, Cy - 10 * s, W, 20 * s, 10 * s, 1.f, WithA(C, 0.55f), WithA(C, 0.2f));
		Txt(V, Cx + 8.f * s, Cy, 11.5f * s, Lit(C, 1.2f), 0, true, 0.3f);
		Cx += W + 6 * s;
	};
	Stat(FString::Printf(TEXT("recharge %s s"), *FString::SanitizeFloat(U.Cooldown, 0)), Navy);
	Stat(FString::Printf(TEXT("%d HP"), int32(U.HP)), Navy);
	Cur += (StatH + Gap) * s;

	// 2. what it does
	Txt(U.Blurb, X + 16 * s, Cur + LineH * 0.5f * s, 13 * s, FLinearColor(0.85f, 0.9f, 0.96f), 0);
	Cur += (LineH + Gap) * s;

	// 3. cost
	Coin(Canvas, X + 22 * s, Cur + LineH * 0.5f * s, 5.5f * s);
	Txt(bFromBelt ? FString(TEXT("Free - from the Shardstream")) : FString::Printf(TEXT("costs %d glow"), U.Cost), X + 33 * s, Cur + LineH * 0.5f * s, 12.5f * s, GoldHi, 0, true);
	Cur += LineH * s;

	// 4. every fusion partner, under a red heading
	if (Shown > 0)
	{
		const float Ly = Cur + Gap * s;
		FadeLine(Canvas, X + 12 * s, X + Tw - 12 * s, Ly - 4 * s, 1.f, WithA(Red, 0.5f));
		Txt(TEXT("FUSES WITH"), X + 16 * s, Ly + HeadH * 0.5f * s, 9 * s, WithA(Red, 0.95f), 0, true, 0.f);
		Txt(TEXT("dim = not yet fused"), X + Tw - 16 * s - TxtWidth(TEXT("dim = not yet fused"), 9 * s), Ly + HeadH * 0.5f * s, 9 * s, WithA(Dim, 0.8f), 0);
		const float Ax = X + 140 * s;
		for (int32 i = 0; i < Shown; ++i)
		{
			const int32 Ri = Fuses[i];
			const FRecipe& R = Rs[Ri];
			const float Ry = Ly + (HeadH + RowH * 0.5f + i * RowH) * s;
			// every partner is named; a recipe not yet fused is drawn dimmed
			const bool bFused = D->IsDiscovered(Ri);
			const float Al = bFused ? 1.f : 0.4f;
			const FUnitDef& Other = PrismData::Unit(R.A == Unit ? R.B : R.A);
			const FUnitDef& Res = PrismData::Unit(R.Result);
			const FLinearColor Arrow = bFused ? Gold : Dim;
			Chip(Canvas, X + 22 * s, Ry, 4.5f * s, WithA(Other.Color, Al));
			const FLinearColor NameC = bFused ? Ink : WithA(Dim, 0.75f);
			if (R.bOrdered)
			{
				// an ordered pair names both sides in placing order, placed -> dropped, shrunk to fit its column
				const FString Pa = PrismData::Unit(R.A).Name, Pb = PrismData::Unit(R.B).Name;
				const float MaxPw = Ax - (X + 32 * s) - 4 * s, Aw0 = 10 * s;
				const float Full = TxtWidth(Pa, 12 * s) + TxtWidth(Pb, 12 * s);
				const float Fs = Full + Aw0 > MaxPw ? FMath::Max(8.f * s, 12 * s * (MaxPw - Aw0) / Full) : 12 * s;
				float Nx0 = X + 32 * s;
				Txt(Pa, Nx0, Ry, Fs, NameC, 0); Nx0 += TxtWidth(Pa, Fs) + 2 * s;
				Seg(Canvas, FVector2D(Nx0, Ry), FVector2D(Nx0 + 6 * s, Ry), 1.2f * s, WithA(Cyan, 0.9f * Al), WithA(Cyan, 0.9f * Al), false);
				Seg(Canvas, FVector2D(Nx0 + 3.5f * s, Ry - 2.5f * s), FVector2D(Nx0 + 6.5f * s, Ry), 1.2f * s, WithA(Cyan, 0.9f * Al), WithA(Cyan, 0.9f * Al), false);
				Seg(Canvas, FVector2D(Nx0 + 6.5f * s, Ry), FVector2D(Nx0 + 3.5f * s, Ry + 2.5f * s), 1.2f * s, WithA(Cyan, 0.9f * Al), WithA(Cyan, 0.9f * Al));
				Txt(Pb, Nx0 + Aw0 - 2 * s, Ry, Fs, NameC, 0);
			}
			else Txt(Other.Name, X + 32 * s, Ry, 12 * s, NameC, 0);
			Seg(Canvas, FVector2D(Ax, Ry), FVector2D(Ax + 14 * s, Ry), 1.4f * s, WithA(Arrow, 0.f), WithA(Arrow, 0.9f * Al), false);
			Seg(Canvas, FVector2D(Ax + 10 * s, Ry - 4 * s), FVector2D(Ax + 15 * s, Ry), 1.4f * s, WithA(Arrow, 0.9f * Al), WithA(Arrow, 0.9f * Al), false);
			Seg(Canvas, FVector2D(Ax + 15 * s, Ry), FVector2D(Ax + 10 * s, Ry + 4 * s), 1.4f * s, WithA(Arrow, 0.9f * Al), WithA(Arrow, 0.9f * Al));
			Chip(Canvas, X + 166 * s, Ry, 4.5f * s, WithA(Res.Color, Al));
			Txt(Res.Name, X + 176 * s, Ry, 12 * s, bFused ? GoldHi : WithA(Dim, 0.75f), 0, bFused);
		}
		if (More > 0)
			Txt(FString::Printf(TEXT("+%d more (Tab: Codex)"), More), X + 22 * s, Ly + (HeadH + RowH * 0.5f + Shown * RowH) * s, 11 * s, WithA(Cyan, 0.85f), 0);
	}
}

void APrismHUD::DrawFieldTip(APrismDirector* D, float s)
{
	// the field inspector: an empty hand resting on a placed defender (Alt: at once), drawn like the card tip
	if (D->bAutomated || D->Phase != EPhase::Playing || !D->InspectorOpen()) return;
	const int32 Row = D->InspectRow, Col = D->InspectCol;
	const FDefender& Df = D->Grid[Row][Col];
	if (Df.Type == EUnit::None) return;
	FVector2D P;
	if (!D->ProjectToScreen(APrismDirector::CellCenter(Row, Col, 60.f), P)) return;
	const FUnitDef& U = PrismData::Unit(Df.Type);
	TArray<TPair<int32, EUnit>> Fuses;
	D->InspectFusions(Row, Col, Fuses);
	constexpr int32 MaxRows = 5;
	const int32 Shown = FMath::Min(Fuses.Num(), MaxRows), More = Fuses.Num() - Shown;
	const bool bItems = Df.Mods != 0;
	const int32 States = (Df.FrozenLeft > 0.f ? 1 : 0) + (Df.CalcifyLeft > 0.f ? 1 : 0);

	constexpr float Pad = 24.f, NameH = 22.f, StatH = 20.f, Gap = 8.f, LineH = 16.f, HeadH = 14.f, RowH = 18.f, FootH = 16.f;
	const float Content = NameH + 4.f + StatH + (bItems ? Gap + StatH : 0.f) + States * (Gap * 0.5f + LineH)
		+ (Shown > 0 ? Gap + HeadH + (Shown + (More > 0 ? 1 : 0)) * RowH : 0.f) + Gap + FootH;
	const float Tw = 236 * s, Th = (Content + Pad) * s;
	// beside the cell: to its right, or to its left when that would leave the screen
	float X = float(P.X) + 48 * s;
	const bool bLeft = X + Tw > Canvas->ClipX - 10 * s;
	if (bLeft) X = float(P.X) - 48 * s - Tw;
	X = FMath::Clamp(X, 10 * s, Canvas->ClipX - Tw - 10 * s);
	const float Y = FMath::Clamp(float(P.Y) - Th * 0.5f, 10 * s, Canvas->ClipY - Th - 10 * s);
	const FLinearColor Uc = WithA(D->CardColor(Df.Type), 1.f);
	const FLinearColor Navy(0.42f, 0.6f, 1.f, 1.f);

	// little notch pointing at the cell
	const float Ny = FMath::Clamp(float(P.Y), Y + 14 * s, Y + Th - 14 * s);
	const float Ex = bLeft ? X + Tw - 1 : X + 1, Tx = bLeft ? X + Tw + 8 * s : X - 8 * s;
	Tri(FVector2D(Ex, Ny - 8 * s), FVector2D(Tx, Ny), FVector2D(Ex, Ny + 8 * s), WithA(Lit(Uc, 1.2f), 0.9f), WithA(Lit(Uc, 1.2f), 0.9f), WithA(Lit(Uc, 1.2f), 0.9f));
	Flush(Canvas);
	Glass(X, Y, Tw, Th, 12 * s, s, WithA(Lit(Uc, 1.25f), 0.9f), WithA(Uc, 0.3f), WithA(Uc, 0.22f));

	float Cur = Y + Pad * 0.5f * s;
	// name, with one pip per tier on the right
	Chip(Canvas, X + 20 * s, Cur + NameH * 0.5f * s, 7 * s, Uc);
	const int32 Pips = FMath::Clamp(PrismData::Tier(Df.Type) + 1, 1, 4);
	for (int32 i = 0; i < Pips; ++i) Gem(Canvas, X + Tw - 18 * s - i * 11 * s, Cur + NameH * 0.5f * s, 3.6f * s, Pips >= 4 ? GoldHi : Gold);
	const float NameMax = Tw - 34 * s - Pips * 11 * s - 14 * s;
	const float NamePx = FMath::Min(16 * s, 16 * s * NameMax / FMath::Max(TxtWidth(U.Name, 16 * s, true), 1.f));
	Txt(U.Name, X + 34 * s, Cur + NameH * 0.5f * s, FMath::Max(NamePx, 10 * s), Ink, 0, true);
	Cur += (NameH + 4.f) * s;

	// rank and health
	float Cx = X + 14 * s;
	float Cy = Cur + StatH * 0.5f * s;
	auto Stat = [&](const FString& V, const FLinearColor& C)
	{
		const float W = TxtWidth(V, 11 * s, true) + 16.f * s;
		RRect(Canvas, Cx, Cy - 10 * s, W, 20 * s, 10 * s, WithA(C, 0.18f), WithA(C, 0.08f));
		Stroke(Canvas, Cx, Cy - 10 * s, W, 20 * s, 10 * s, 1.f, WithA(C, 0.55f), WithA(C, 0.2f));
		Txt(V, Cx + 8.f * s, Cy, 11 * s, Lit(C, 1.2f), 0, true, 0.3f);
		Cx += W + 6 * s;
	};
	Stat(FString::Printf(TEXT("Lv %d/%d"), Df.Level, PrismConst::MaxDefenderLevel), Df.Level >= PrismConst::MaxDefenderLevel ? Gold : Navy);
	Stat(FString::Printf(TEXT("HP %d/%d"), FMath::CeilToInt(FMath::Max(Df.HP, 0.f)), FMath::RoundToInt(D->MaxHP(Df))), Navy);
	if (Df.bHoned)
	{
		const EHoneTrait Tr = PrismData::HoneTrait(Df.Type);
		Stat(Tr == EHoneTrait::None ? FString(TEXT("Honed")) : FString::Printf(TEXT("Honed: %s"), PrismData::HoneTraitShort(Tr)), Gold);
	}
	Cur += StatH * s;

	// items it carries
	if (bItems)
	{
		const FLinearColor ItemC[PrismData::NumItems] = { FLinearColor(1.f, 0.56f, 0.36f), FLinearColor(0.45f, 1.f, 0.55f), Cyan };
		Cur += Gap * s;
		Cx = X + 14 * s; Cy = Cur + StatH * 0.5f * s;
		for (int32 k = 0; k < PrismData::NumItems; ++k)
			if (Df.Mods & (1 << k)) Stat(PrismData::ItemShort(k), ItemC[k]);
		Cur += StatH * s;
	}

	// status: held in ice, or calcified
	auto State = [&](const FString& V, const FLinearColor& C)
	{
		Cur += Gap * 0.5f * s;
		Disc(Canvas, X + 20 * s, Cur + LineH * 0.5f * s, 3.5f * s, Lit(C, 1.2f), C);
		Txt(V, X + 30 * s, Cur + LineH * 0.5f * s, 11.5f * s, Lit(C, 1.1f), 0, true);
		Cur += LineH * s;
	};
	if (Df.FrozenLeft > 0.f)
	{
		const int32 Clicks = FMath::Max(0, 3 - Df.FreezeClicks);
		State(Clicks > 0 ? FString::Printf(TEXT("Frozen - %d click%s left to chip"), Clicks, Clicks == 1 ? TEXT("") : TEXT("s"))
			: FString::Printf(TEXT("Frozen - thaws in %ds"), FMath::CeilToInt(Df.FrozenLeft)), FLinearColor(0.55f, 0.85f, 1.f));
	}
	if (Df.CalcifyLeft > 0.f) State(FString::Printf(TEXT("Calcified - %.1fs left"), Df.CalcifyLeft), FLinearColor(0.85f, 0.78f, 0.62f));

	// tray cards that would fuse with it
	if (Shown > 0)
	{
		const float Ly = Cur + Gap * s;
		FadeLine(Canvas, X + 12 * s, X + Tw - 12 * s, Ly - 3 * s, 1.f, WithA(Red, 0.5f));
		Txt(TEXT("FUSES WITH YOUR TRAY"), X + 16 * s, Ly + HeadH * 0.5f * s, 9 * s, WithA(Red, 0.95f), 0, true, 0.f);
		const float Ax = X + 118 * s;
		for (int32 i = 0; i < Shown; ++i)
		{
			const float Ry = Ly + (HeadH + RowH * 0.5f + i * RowH) * s;
			const FUnitDef& Cu = PrismData::Unit(PrismData::CardUnits()[Fuses[i].Key]);
			const FUnitDef& Ru = PrismData::Unit(Fuses[i].Value);
			Chip(Canvas, X + 22 * s, Ry, 4.5f * s, Cu.Color);
			const float Pw = Ax - (X + 32 * s) - 4 * s;
			Txt(Cu.Name, X + 32 * s, Ry, FMath::Max(8 * s, FMath::Min(11.5f * s, 11.5f * s * Pw / FMath::Max(TxtWidth(Cu.Name, 11.5f * s), 1.f))), Ink, 0);
			Seg(Canvas, FVector2D(Ax, Ry), FVector2D(Ax + 14 * s, Ry), 1.4f * s, WithA(Gold, 0.f), WithA(Gold, 0.9f), false);
			Seg(Canvas, FVector2D(Ax + 10 * s, Ry - 4 * s), FVector2D(Ax + 15 * s, Ry), 1.4f * s, WithA(Gold, 0.9f), WithA(Gold, 0.9f), false);
			Seg(Canvas, FVector2D(Ax + 15 * s, Ry), FVector2D(Ax + 10 * s, Ry + 4 * s), 1.4f * s, WithA(Gold, 0.9f), WithA(Gold, 0.9f));
			Chip(Canvas, X + 144 * s, Ry, 4.5f * s, Ru.Color);
			const float Rw = X + Tw - 12 * s - (X + 153 * s);
			Txt(Ru.Name, X + 153 * s, Ry, FMath::Max(8 * s, FMath::Min(11.5f * s, 11.5f * s * Rw / FMath::Max(TxtWidth(Ru.Name, 11.5f * s, true), 1.f))), GoldHi, 0, true);
		}
		if (More > 0) Txt(FString::Printf(TEXT("+%d more"), More), X + 22 * s, Ly + (HeadH + RowH * 0.5f + Shown * RowH) * s, 10.5f * s, WithA(Cyan, 0.85f), 0);
		Cur = Ly + (HeadH + (Shown + (More > 0 ? 1 : 0)) * RowH) * s;
	}

	// footer: this defender's run counters
	Cur += Gap * s;
	FadeLine(Canvas, X + 12 * s, X + Tw - 12 * s, Cur - 3 * s, 1.f, WithA(Dim, 0.45f));
	const FString Foot = FString::Printf(TEXT("this run  %d dealt  /  %d felled"), FMath::RoundToInt(Df.DamageDealt), Df.KillCount);
	TxtMono(Foot, X + 16 * s, Cur + FootH * 0.5f * s, 10.5f * s, Dim, 0);
}

void APrismHUD::DrawFusionReveal(APrismDirector* D, float s)
{
	// the "what you got" card: a first-time fusion's result, its tier, and what it gained over the defender it replaced
	if (D->bAutomated || D->Phase != EPhase::Playing || D->Reveal.Left <= 0.f || D->Reveal.Result == EUnit::None) return;
	const FBox2D B = D->FusionRevealRect();
	if (!B.bIsValid) return;
	FVector2D P;
	if (!D->ProjectToScreen(APrismDirector::CellCenter(D->Reveal.Row, D->Reveal.Col, 60.f), P)) return;
	const float X = float(B.Min.X), Y = float(B.Min.Y), Cw = float(B.GetSize().X), Ch = float(B.GetSize().Y);
	const FUnitDef& U = PrismData::Unit(D->Reveal.Result);
	const FLinearColor Uc = WithA(D->CardColor(D->Reveal.Result), 1.f);
	const int32 FuseTier = PrismData::Tier(D->Reveal.Result);
	// a short pop-in: the card grows its halo for the first quarter second
	const float Age = APrismDirector::RevealTime - D->Reveal.Left;
	const float In = FMath::Clamp(Age / 0.25f, 0.f, 1.f);

	// notch pointing at the cell
	const bool bLeft = float(P.X) > X + Cw * 0.5f;
	const float Ny = FMath::Clamp(float(P.Y), Y + 14 * s, Y + Ch - 14 * s);
	const float Ex = bLeft ? X + Cw - 1 : X + 1, Tx = bLeft ? X + Cw + 8 * s : X - 8 * s;
	Tri(FVector2D(Ex, Ny - 8 * s), FVector2D(Tx, Ny), FVector2D(Ex, Ny + 8 * s), WithA(Lit(Uc, 1.2f), 0.9f), WithA(Lit(Uc, 1.2f), 0.9f), WithA(Lit(Uc, 1.2f), 0.9f));
	Flush(Canvas);
	Halo(Canvas, X, Y, Cw, Ch, 12 * s, (4.f + 6.f * (1.f - In) + 1.5f * FMath::Sin(Now * 4.f)) * s, WithA(FuseTier >= 3 ? GoldHi : Uc, 0.3f));
	Glass(X, Y, Cw, Ch, 12 * s, s, WithA(Lit(Uc, 1.25f), 0.9f), WithA(Uc, 0.3f), WithA(Uc, 0.22f));

	// header: what happened, with one gem per tier on the right
	const float Hy = Y + 17 * s;
	Txt(D->Reveal.bNewWay ? TEXT("NEW WAY") : TEXT("NEW FUSION"), X + 14 * s, Hy, 10.5f * s, GoldHi, 0, true, 0.4f);
	const int32 Pips = FMath::Clamp(FuseTier + 1, 1, 4);
	for (int32 i = 0; i < Pips; ++i) Gem(Canvas, Cw + X - 18 * s - i * 11 * s, Hy, 3.6f * s, Pips >= 4 ? GoldHi : Gold);

	// portrait, name, and what it stands on
	BookPortrait(D, D->Reveal.Result, X + 38 * s, Y + 58 * s, 22 * s, Uc, s);
	const float NameMax = Cw - 82 * s;
	const float NamePx = FMath::Min(17 * s, 17 * s * NameMax / FMath::Max(TxtWidth(U.Name, 17 * s, true), 1.f));
	Txt(U.Name, X + 70 * s, Y + 50 * s, FMath::Max(NamePx, 10 * s), Ink, 0, true, 0.4f);
	const TCHAR* TierName = FuseTier >= 3 ? TEXT("Ultimate") : (FuseTier == 2 ? TEXT("Apex") : TEXT("Fused"));
	const FString Sub = D->Reveal.Prev != EUnit::None
		? FString::Printf(TEXT("%s, was %s"), TierName, *PrismData::Unit(D->Reveal.Prev).Name) : FString(TierName);
	const float SubPx = FMath::Min(11 * s, 11 * s * NameMax / FMath::Max(TxtWidth(Sub, 11 * s), 1.f));
	Txt(Sub, X + 70 * s, Y + 70 * s, FMath::Max(SubPx, 8 * s), Dim, 0);

	// the three gains, each as a pill; good and bad use the colour-safe pair when that option is on
	float dDps = 0.f, dRate = 0.f, dHP = 0.f;
	D->FusionRevealDeltas(dDps, dRate, dHP);
	const FLinearColor GoodC = D->bColourSafe ? SafeGood : Green, BadC = D->bColourSafe ? SafeBad : Red;
	float Px = X + 12 * s;
	const float Py = Y + 104 * s;
	auto Gain = [&](const FString& V, float Delta)
	{
		const FLinearColor C = Delta > 0.05f ? GoodC : (Delta < -0.05f ? BadC : Dim);
		const float W = TxtWidth(V, 11 * s, true) + 16.f * s;
		RRect(Canvas, Px, Py - 10 * s, W, 20 * s, 10 * s, WithA(C, 0.18f), WithA(C, 0.08f));
		Stroke(Canvas, Px, Py - 10 * s, W, 20 * s, 10 * s, 1.f, WithA(C, 0.55f), WithA(C, 0.2f));
		Txt(V, Px + 8.f * s, Py, 11 * s, Lit(C, 1.2f), 0, true, 0.3f);
		Px += W + 6 * s;
	};
	Gain(FString::Printf(TEXT("DPS %+d"), FMath::RoundToInt(dDps)), dDps);
	Gain(FString::Printf(TEXT("Rate %+.1f/s"), dRate), dRate);
	Gain(FString::Printf(TEXT("HP %+d"), FMath::RoundToInt(dHP)), dHP);

	// an ultimate's signature rule: its name, then the rule itself word-wrapped (the card is taller for these)
	if (FuseTier >= 3 && !U.SigText.IsEmpty())
	{
		Txt(U.SigName, X + 14 * s, Y + 130 * s, 10.5f * s, GoldHi, 0, true, 0.3f);
		FString Body = U.SigText;
		Body.RemoveFromStart(U.SigName + TEXT(": "));
		TArray<FString> Words; Body.ParseIntoArray(Words, TEXT(" "), true);
		FString Ln; float Ly = Y + 145 * s; int32 Lines = 0;
		const float MaxW = Cw - 28 * s;
		for (const FString& W : Words)
		{
			const FString Try = Ln.IsEmpty() ? W : Ln + TEXT(" ") + W;
			if (TxtWidth(Try, 9.5f * s) > MaxW && !Ln.IsEmpty() && Lines < 3) { Txt(Ln, X + 14 * s, Ly, 9.5f * s, WithA(Cyan, 0.9f), 0); Ly += 13 * s; ++Lines; Ln = W; }
			else Ln = Try;
		}
		if (!Ln.IsEmpty()) Txt(Ln, X + 14 * s, Ly, FMath::Min(9.5f * s, 9.5f * s * MaxW / FMath::Max(TxtWidth(Ln, 9.5f * s), 1.f)), WithA(Cyan, 0.9f), 0);
	}

	// how long it stays, and how to close it sooner
	Txt(TEXT("click the card to close"), X + Cw * 0.5f, Y + Ch - 20 * s, 9.5f * s, WithA(Dim, 0.85f), 1);
	const float Fr = FMath::Clamp(D->Reveal.Left / APrismDirector::RevealTime, 0.f, 1.f);
	RRect(Canvas, X + 14 * s, Y + Ch - 9 * s, (Cw - 28 * s) * Fr, 3 * s, 1.5f * s, WithA(Lit(Uc, 1.2f), 0.8f), WithA(Uc, 0.6f));
}

void APrismHUD::DrawCoach(APrismDirector* D, float s)
{
	// the First Light guide: a gold step card above the key strip, and a pulse on the card, tile or mote it asks for
	if (D->bAutomated || D->CoachStep < 0 || D->Phase != EPhase::Playing) return;
	if (D->bBook || D->bHelp || D->bPaused) return;
	const int32 Step = FMath::Clamp(D->CoachStep, 0, APrismDirector::CoachSteps - 1);
	if (Step == 4 && !D->bCoachPylon) return;   // the pylon talk waits for the first foe to cross mid-field
	const FLinearColor Ac(1.f, 0.85f, 0.45f);
	const float Pz = 0.5f + 0.5f * FMath::Sin(Now * 4.f);

	// the tray card this step wants
	if (Step == 0 || Step == 2 || Step == 3)
	{
		const FBox2D Cb = D->CardRect(Step == 0 ? 0 : 1);
		if (Cb.bIsValid)
			Halo(Canvas, float(Cb.Min.X), float(Cb.Min.Y), float(Cb.GetSize().X), float(Cb.GetSize().Y), 10 * s, (6.f + 6.f * Pz) * s, WithA(GoldHi, 0.3f + 0.35f * Pz));
	}
	// where on the field: the marked lane's front tile, the first live mote, or the lane's ward pylon
	FVector World = FVector::ZeroVector;
	bool bMark = false;
	if (Step == 1)
	{
		for (const FMote& M : D->Motes) if (!M.bDead && !M.bGliding) { World = M.Pos; bMark = true; break; }
	}
	else if (D->CoachRow >= 0 && D->CoachRow < Rows)
	{
		World = APrismDirector::CellCenter(D->CoachRow, Step == 4 ? 0 : 1, 30.f);
		bMark = Step != 0;   // a Glowbud can go anywhere: only the card pulses
	}
	FVector2D Sp;
	if (bMark && D->ProjectToScreen(World, Sp))
	{
		const float Mx = float(Sp.X), My = float(Sp.Y), R = (22.f + 5.f * Pz) * s;
		Ring(Canvas, Mx, My, R, R + 3.f * s, WithA(GoldHi, 0.9f), WithA(Ac, 0.4f));
		Disc(Canvas, Mx, My, R * 0.9f, WithA(Ac, 0.18f), WithA(Ac, 0.f));
		const float Ay = My - R - (10.f + 6.f * Pz) * s;   // a bobbing chevron above the ring
		Seg(Canvas, FVector2D(Mx - 9 * s, Ay - 9 * s), FVector2D(Mx, Ay), 3.f * s, GoldHi, GoldHi, false);
		Seg(Canvas, FVector2D(Mx, Ay), FVector2D(Mx + 9 * s, Ay - 9 * s), 3.f * s, GoldHi, GoldHi);
	}

	// the step card
	const FBox2D P = D->CoachPanelRect();
	const float X = float(P.Min.X), Y = float(P.Min.Y), Pw = float(P.GetSize().X), Ph = float(P.GetSize().Y);
	Glass(X, Y, Pw, Ph, 14 * s, s, WithA(GoldHi, 0.9f), WithA(Ac, 0.3f), WithA(Ac, 0.16f));
	Txt(FString::Printf(TEXT("FIRST LIGHT GUIDE  %d / %d"), Step + 1, APrismDirector::CoachSteps), X + 18 * s, Y + 22 * s, 10 * s, GoldHi, 0, true, 0.f);
	for (int32 i = 0; i < APrismDirector::CoachSteps; ++i)
		Gem(Canvas, X + 18 * s + TxtWidth(TEXT("FIRST LIGHT GUIDE  0 / 0"), 10 * s, true) + 14 * s + i * 12 * s, Y + 22 * s, 3.6f * s, i <= Step ? GoldHi : WithA(Dim, 0.5f));
	// skip pill
	{
		const FBox2D Kb = D->CoachSkipRect();
		const float Kx = float(Kb.Min.X), Ky = float(Kb.Min.Y), Kw = float(Kb.GetSize().X), Kh = float(Kb.GetSize().Y);
		const bool bHot = Kb.IsInside(D->Mouse);
		RRect(Canvas, Kx, Ky, Kw, Kh, Kh * 0.5f, WithA(Dim, bHot ? 0.22f : 0.1f), WithA(Dim, bHot ? 0.12f : 0.05f));
		Stroke(Canvas, Kx, Ky, Kw, Kh, Kh * 0.5f, 1.f, WithA(bHot ? GoldHi : Dim, 0.7f), WithA(Dim, 0.25f));
		float Cw = 0.f; KeyCap(Kx + 18 * s, Ky + Kh * 0.5f, TEXT("K"), s, Cw);
		Txt(TEXT("skip guide"), Kx + 18 * s + Cw * 0.5f + 8 * s, Ky + Kh * 0.5f, 10.5f * s, bHot ? FLinearColor::White : Dim, 0);
	}
	// the step text, wrapped to the card (Txt and TxtWidth both carry the accessibility text size)
	const FString Body = D->CoachText(Step);
	const float Px = 14 * s, MaxW = Pw - 36 * s;
	float Ty = Y + 50 * s;
	TArray<FString> Words;
	Body.ParseIntoArray(Words, TEXT(" "));
	FString Line;
	for (const FString& Wd2 : Words)
	{
		const FString Try = Line.IsEmpty() ? Wd2 : Line + TEXT(" ") + Wd2;
		if (!Line.IsEmpty() && TxtWidth(Try, Px) > MaxW)
		{
			Txt(Line, X + 18 * s, Ty, Px, Ink, 0);
			Ty += Px * TextMul * 1.4f;
			Line = Wd2;
		}
		else Line = Try;
	}
	if (!Line.IsEmpty()) Txt(Line, X + 18 * s, Ty, Px, Ink, 0);
}

void APrismHUD::DrawFoeCallout(APrismDirector* D, float s)
{
	// the New Murk side card: slides in from the right edge under the progress panel, one at a time
	// hidden under overlays and while the First Light guide has the floor (the card waits its turn); Tab reads the same test
	if (D->bAutomated || !D->FoeCalloutVisible()) return;
	const EEnemy Type = D->FoeCallouts[0];
	const FEnemyDef& Ed = PrismData::Enemy(Type);
	const float X0 = D->ProgressPanelLeftX(), Cw = 314 * s, Ch = 70 * s;
	const float Ty = 120 * s + 116 * s;   // the progress panel's top edge + its body and the countdown chip
	// ease in over 0.3 s, out over the last 0.3 s
	const float In = FMath::Clamp(D->FoeCalloutAge / 0.3f, 0.f, 1.f), Out = FMath::Clamp(D->FoeCalloutLeft / 0.3f, 0.f, 1.f);
	const float Ease = 1.f - FMath::Pow(1.f - FMath::Min(In, Out), 3.f);
	const float X = FMath::Lerp(Canvas->ClipX + 8 * s, X0, Ease);
	const FLinearColor Col = WithA(Ed.Color, 1.f);
	Glass(X, Ty, Cw, Ch, 14 * s, s, WithA(Gold, 0.85f), WithA(Violet, 0.3f), WithA(Violet, 0.18f));

	// portrait, framed like the bestiary's
	const float Pcx = X + 38 * s, Pcy = Ty + Ch * 0.5f, Rad = 22 * s;
	if (UTextureRenderTarget2D* Pic = D->MurkPortrait(Type))
	{
		const float Side = Rad * 2.3f, Px = Pcx - Side * 0.5f, Py = Pcy - Side * 0.5f, R = FMath::Min(Side * 0.3f, 9 * s);
		const FLinearColor Frame(0.03f, 0.05f, 0.09f, 1.f);
		Disc(Canvas, Pcx, Pcy + Rad * 0.1f, Rad * 1.5f, WithA(Col, 0.30f), WithA(Col, 0.f), false);
		RRect(Canvas, Px, Py, Side, Side, R, WithA(Lit(Col, 0.6f), 0.95f), Frame);
		DrawTexture(Pic, Px, Py, Side, Side, 0.f, 0.f, 1.f, 1.f, FLinearColor::White, BLEND_Opaque);
		VRect(Canvas, Px, Py + Side * 0.6f, Side, Side * 0.4f, WithA(Frame, 0.f), WithA(Frame, 0.75f));
		CornerMask(Canvas, Px, Py, Side, Side, R, Frame, Frame);
		Stroke(Canvas, Px, Py, Side, Side, R, 1.2f * s, WithA(Lit(Col, 1.3f), 0.75f), WithA(Col, 0.25f));
	}
	else BookChip(Canvas, Pcx, Pcy, Rad, Col);

	const float Tx = X + 72 * s;
	Txt(TEXT("NEW MURK"), Tx, Ty + 15 * s, 9.5f * s, GoldHi, 0, true, 0.f);
	if (D->FoeCallouts.Num() > 1)
		Txt(FString::Printf(TEXT("+%d queued"), D->FoeCallouts.Num() - 1), X + Cw - 14 * s, Ty + 15 * s, 9.5f * s, WithA(Dim, 0.9f), 2);
	Txt(Ed.Name, Tx, Ty + 33 * s, 15 * s, Ink, 0, true);
	const float BlurbMax = X + Cw - 14 * s - Tx;
	const float Bpx = FMath::Max(8.f * s, FMath::Min(10.5f * s, 10.5f * s * BlurbMax / FMath::Max(TxtWidth(Ed.Blurb, 10.5f * s), 1.f)));
	Txt(Ed.Blurb, Tx, Ty + 51 * s, Bpx, WithA(Dim, 0.95f), 0);
	// Tab: its bestiary page
	float Kw = 0.f;
	const FString Hint = TEXT("bestiary");
	const float Hw = TxtWidth(Hint, 9.5f * s);
	KeyCap(X + Cw - 14 * s - Hw - 6 * s - 30 * s, Ty + 33 * s, TEXT("Tab"), s, Kw);
	Txt(Hint, X + Cw - 14 * s, Ty + 33 * s, 9.5f * s, WithA(Cyan, 0.9f), 2);
}

// ---------------------------------------------------------------- help guide

UTexture2D* APrismHUD::HelpPicture(const FString& Name, float s)
{
	// the sharper 2x picture on large screens, else the 1x one (each falls back to the other)
	const FString Keys[2] = { Name + (s > 1.25f ? TEXT("_2x") : TEXT("_1x")), Name + (s > 1.25f ? TEXT("_1x") : TEXT("_2x")) };
	for (const FString& Key : Keys)
	{
		if (const TObjectPtr<UTexture2D>* Found = HelpPics.Find(Key)) return Found->Get();
		if (HelpPicsTried.Contains(Key)) continue;
		HelpPicsTried.Add(Key);
		const FString Path = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("HelpShots"), Key + TEXT(".png"));
		UTexture2D* Tex = FPaths::FileExists(Path) ? FImageUtils::ImportFileAsTexture2D(Path) : nullptr;
		if (Tex)
		{
			HelpPics.Add(Key, Tex);
			return Tex;
		}
		UE_LOG(LogTemp, Warning, TEXT("Prism Keep: help picture %s is missing"), *Path);
	}
	return nullptr;
}

void APrismHUD::DrawPicture(UTexture2D* Tex, float X, float Y, float W, float H)
{
	if (!Tex || !Tex->GetResource()) return;
	FCanvasTileItem Item(FVector2D(X, Y), Tex->GetResource(), FVector2D(W, H), FLinearColor::White);
	Item.BlendMode = SE_BLEND_Opaque;
	Canvas->DrawItem(Item);
}

void APrismHUD::DrawHelp(APrismDirector* D, float s)
{
	const float Wd = Canvas->ClipX, Ht = Canvas->ClipY;
	VRect(Canvas, 0, 0, Wd, Ht, FLinearColor(0.f, 0.01f, 0.03f, 0.66f), FLinearColor(0.f, 0.01f, 0.03f, 0.8f));
	const FBox2D P = D->HelpPanelRect();
	const float X = float(P.Min.X), Y = float(P.Min.Y), Pw = float(P.GetSize().X), Ph = float(P.GetSize().Y);
	const int32 Page = FMath::Clamp(D->HelpPage, 0, APrismDirector::HelpPages - 1);
	const FLinearColor Acc[APrismDirector::HelpPages] = { Cyan, Gold, FLinearColor(1.f, 0.6f, 0.95f), Cyan, Green };
	const FLinearColor A = Acc[Page];
	Glass(X, Y, Pw, Ph, 20 * s, s, WithA(Lit(A, 1.1f), 0.85f), WithA(A, 0.25f), WithA(A, 0.12f));

	const TCHAR* Titles[APrismDirector::HelpPages] = { TEXT("Hold the Keep"), TEXT("Glow and cards"), TEXT("Fusion"), TEXT("Ward pylons"), TEXT("Keys and options") };
	Txt(FString::Printf(TEXT("HOW TO PLAY  %d / %d"), Page + 1, APrismDirector::HelpPages), X + 28 * s, Y + 26 * s, 10 * s, WithA(Lit(A, 1.2f), 0.85f), 0, true, 0.f);
	TxtGlow(Titles[Page], X + 28 * s, Y + 54 * s, 28 * s, Ink, A, 3.5f * s, 0);
	FadeLine(Canvas, X + 20 * s, X + Pw - 20 * s, Y + 80 * s, 1.2f * s, WithA(A, 0.6f));
	{
		float Kw = 0.f;
		const float Ky = Y + 28 * s;
		Txt(TEXT("close"), X + Pw - 24 * s, Ky, 11 * s, Dim, 2);
		const float Cw = TxtWidth(TEXT("close"), 11 * s);
		KeyCap(X + Pw - 30 * s - Cw - 32 * s, Ky, TEXT("Esc"), s, Kw);
		KeyCap(X + Pw - 30 * s - Cw - 54 * s, Ky, TEXT("H"), s, Kw);
	}

	// word-wrapped bullet text in the right-hand column (or the full width on the keys page)
	auto Para = [&](const FString& S, float Tx, float& Ty, float MaxW, float Px, const FLinearColor& C)
	{
		TArray<FString> Words;
		S.ParseIntoArray(Words, TEXT(" "));
		FString Line;
		bool bFirst = true;
		auto Emit = [&]()
		{
			if (bFirst) Gem(Canvas, Tx - 12 * s, Ty, 4.5f * s, A);
			Txt(Line, Tx, Ty, Px, C, 0);
			Ty += Px * 1.45f;
			Line.Reset();
			bFirst = false;
		};
		for (const FString& Wd2 : Words)
		{
			const FString Try = Line.IsEmpty() ? Wd2 : Line + TEXT(" ") + Wd2;
			if (!Line.IsEmpty() && TxtWidth(Try, Px) > MaxW) Emit();
			Line = Line.IsEmpty() ? Wd2 : Line + TEXT(" ") + Wd2;
		}
		if (!Line.IsEmpty()) Emit();
		Ty += Px * 0.6f;
	};

	const float Iy = Y + 96 * s, Ih = Ph - 96 * s - 64 * s;
	if (Page < 4)
	{
		const float Ix = X + 24 * s, Iw = 540 * s;
		RRect(Canvas, Ix, Iy, Iw, Ih, 12 * s, FLinearColor(0.01f, 0.02f, 0.04f, 0.7f), FLinearColor(0.02f, 0.035f, 0.06f, 0.7f));
		Stroke(Canvas, Ix, Iy, Iw, Ih, 12 * s, 1.f, WithA(A, 0.35f), WithA(A, 0.1f));

		// a real picture of the game (captured with --help-shots), and a line saying what it shows
		static const TCHAR* Captions[4] = {
			TEXT("A run: defenders on the left lanes, the Murk walking in from the right"),
			TEXT("Glow counter, cards recharging after placing, glow motes"),
			TEXT("A fusion going off, and a held card over a defender it can fuse with"),
			TEXT("A ward pylon running down its lane after the Murk came too close") };
		const float AreaX = Ix + 8 * s, AreaY = Iy + 8 * s, AreaW = Iw - 16 * s, AreaH = Ih - 16 * s - 30 * s;
		if (UTexture2D* Pic = HelpPicture(FString::Printf(TEXT("page%d"), Page + 1), s))
		{
			const float Aspect = float(Pic->GetSizeX()) / float(FMath::Max(1, Pic->GetSizeY()));
			const float PicW = FMath::Min(AreaW, AreaH * Aspect), PicH = PicW / Aspect;
			const float PicX = AreaX + (AreaW - PicW) * 0.5f, PicY = AreaY + (AreaH - PicH) * 0.5f;
			DrawPicture(Pic, PicX, PicY, PicW, PicH);
			Stroke(Canvas, PicX, PicY, PicW, PicH, 3 * s, 1.f, WithA(FLinearColor::White, 0.3f), WithA(FLinearColor::White, 0.12f));
		}
		else Txt(TEXT("picture missing (Content/HelpShots)"), AreaX + AreaW * 0.5f, AreaY + AreaH * 0.5f, 12 * s, Dim, 1);
		Txt(Captions[Page], Ix + Iw * 0.5f, Iy + Ih - 21 * s, 12 * s, WithA(Lit(A, 1.2f), 0.9f), 1);

		static const TCHAR* Text[4][5] = {
			{ TEXT("The Murk walks in from the right, along six lanes."),
			  TEXT("Place crystal defenders on the tiles to stop it before it reaches your Keep on the left."),
			  TEXT("Last through every wave to win. The bar at the top shows how many waves are left."),
			  TEXT("Big waves and bosses are announced with a banner."), nullptr },
			{ TEXT("Every defender costs glow. Your glow is the number at the top left."),
			  TEXT("Glowbuds make glow over time, and motes drift down from the sky. Motes fly to your glow counter on their own once they land. Press G to turn that off and click them yourself."),
			  TEXT("Click a card (or press its number key), then click a tile to place it."),
			  TEXT("A card needs time to recharge after use. Point at a card to see its stats."), nullptr },
			{ TEXT("Drop a card onto a defender that is already placed to fuse the two."),
			  TEXT("They become one stronger defender on that tile."),
			  TEXT("Some fusions need a set defender placed first. The recipe book marks these as \"placed\"."),
			  TEXT("Press Tab at any time to see every recipe."), nullptr },
			{ TEXT("Each lane has one ward pylon at the edge of the Keep."),
			  TEXT("If the Murk gets close, the pylon fires and runs down the lane, clearing everything in its way."),
			  TEXT("It only works once per lane. If anything gets past a used pylon, the run is lost."),
			  TEXT("Q or the Trash can takes a defender away; drag one onto it with the glove to bin it. Right-click cancels what you are holding."), nullptr } };
		float Ty = Iy + 12 * s;
		const float Tx = Ix + Iw + 40 * s, MaxW = X + Pw - 28 * s - Tx;
		for (int32 i = 0; i < 5 && Text[Page][i]; ++i) Para(Text[Page][i], Tx, Ty, MaxW, 14 * s, FLinearColor(0.86f, 0.91f, 0.97f));
	}
	else
	{
		struct FRow { const TCHAR* Key; const TCHAR* What; };
		const FRow Rows2[] = {
			{ TEXT("1-9 0 - = Bk [ ] \\ ; ' ,"), TEXT("pick a card") }, { TEXT("Q"), TEXT("trash a defender") }, { TEXT("RMB"), TEXT("cancel") },
			{ TEXT("Tab"), TEXT("recipe book") }, { TEXT("P / Esc"), TEXT("pause") }, { TEXT("R"), TEXT("restart the run") },
			{ TEXT("M"), TEXT("main menu") }, { TEXT("H / F1"), TEXT("this guide") },
			{ TEXT("F"), TEXT("speed up a step") }, { TEXT("Shift+F"), TEXT("slow down a step") }, { TEXT("T"), TEXT("slow motion on/off") },
			{ TEXT("G"), TEXT("auto glow on/off") }, { TEXT("N"), TEXT("music on/off") }, { TEXT("V"), TEXT("sound on/off") },
			{ TEXT("Left / Right"), TEXT("turn guide pages") } };
		const int32 N = UE_ARRAY_COUNT(Rows2), PerCol = (N + 1) / 2;
		const float Cw = (Pw - 56 * s) * 0.5f, RowH = FMath::Min(34.f * s, Ih / PerCol);
		for (int32 i = 0; i < N; ++i)
		{
			const int32 Col = i / PerCol, Row = i % PerCol;
			const float Rx = X + 28 * s + Col * (Cw + 8 * s), Ry = Iy + (Row + 0.5f) * RowH;
			if (Row % 2 == 0) RRect(Canvas, Rx, Ry - RowH * 0.5f + 2 * s, Cw, RowH - 4 * s, 7 * s, WithA(FLinearColor::White, 0.045f), WithA(FLinearColor::White, 0.025f), 0.f);
			float Kw = 0.f;
			KeyCap(Rx + 10 * s, Ry, Rows2[i].Key, s, Kw);
			Txt(Rows2[i].What, Rx + FMath::Max(120 * s, 10 * s + Kw + 12 * s), Ry, 13.5f * s, Ink, 0);   // the card-key cap is wider than 120
		}
		// the real key strip from the bottom of the screen during a run
		if (UTexture2D* Strip = HelpPicture(TEXT("keys"), s))
		{
			const float StripW = Pw - 56 * s, StripH = StripW * float(Strip->GetSizeY()) / float(FMath::Max(1, Strip->GetSizeX()));
			const float StripY = Iy + Ih - StripH - 4 * s;
			Txt(TEXT("The same keys along the bottom of the screen during a run:"), X + 28 * s, StripY - 14 * s, 12 * s, Dim, 0);
			DrawPicture(Strip, X + 28 * s, StripY, StripW, StripH);
			Stroke(Canvas, X + 28 * s, StripY, StripW, StripH, 3 * s, 1.f, WithA(FLinearColor::White, 0.3f), WithA(FLinearColor::White, 0.12f));
		}
	}

	// page dots and arrows
	const float By = float(D->HelpArrowRect(1).GetCenter().Y);
	for (int32 i = 0; i < APrismDirector::HelpPages; ++i)
	{
		const float Dx = X + Pw * 0.5f + (i - (APrismDirector::HelpPages - 1) * 0.5f) * 20 * s;
		if (i == Page) { Disc(Canvas, Dx, By, 11 * s, WithA(A, 0.3f), WithA(A, 0.f), false); Disc(Canvas, Dx, By, 4.5f * s, Lit(A, 1.3f), A); }
		else Disc(Canvas, Dx, By, 3.5f * s, WithA(Dim, 0.6f), WithA(Dim, 0.4f));
	}
	for (int32 Dir = -1; Dir <= 1; Dir += 2)
	{
		const FBox2D Ab = D->HelpArrowRect(Dir);
		const bool bLive = Dir < 0 ? Page > 0 : Page < APrismDirector::HelpPages - 1;
		const bool bHot = bLive && !D->bAutomated && Ab.IsInside(D->Mouse);
		const float Ax = float(Ab.Min.X), Ay = float(Ab.Min.Y), Aw = float(Ab.GetSize().X), Ah = float(Ab.GetSize().Y);
		const FLinearColor C = bLive ? (bHot ? GoldHi : Lit(A, 1.1f)) : WithA(Dim, 0.3f);
		if (bHot) Halo(Canvas, Ax, Ay, Aw, Ah, Ah * 0.5f, 8 * s, WithA(Gold, 0.3f));
		RRect(Canvas, Ax, Ay, Aw, Ah, Ah * 0.5f, WithA(C, bLive ? 0.16f : 0.05f), WithA(C, bLive ? 0.08f : 0.03f));
		Stroke(Canvas, Ax, Ay, Aw, Ah, Ah * 0.5f, 1.2f * s, WithA(C, 0.8f), WithA(C, 0.3f));
		const float Mx = Ax + Aw * 0.5f, My = Ay + Ah * 0.5f, Sx = Dir * 5.f * s;
		Seg(Canvas, FVector2D(Mx - Sx, My - 7 * s), FVector2D(Mx + Sx, My), 2.4f * s, C, C, false);
		Seg(Canvas, FVector2D(Mx + Sx, My), FVector2D(Mx - Sx, My + 7 * s), 2.4f * s, C, C);
	}
	if (Page < APrismDirector::HelpPages - 1)
		Txt(TEXT("click or press Right for the next page"), X + Pw * 0.5f, By - 24 * s, 11 * s, WithA(Dim, 0.8f), 1);
	else
		Txt(TEXT("click outside the panel or press H to start playing"), X + Pw * 0.5f, By - 24 * s, 11 * s, WithA(Dim, 0.8f), 1);
	// the title's last page can replay the First Light guide (Enter or a click)
	if (Page == APrismDirector::HelpPages - 1 && D->Phase == EPhase::Title)
	{
		const FBox2D Rb = D->HelpReplayRect();
		const float Rx = float(Rb.Min.X), Ry = float(Rb.Min.Y), Rw = float(Rb.GetSize().X), Rh = float(Rb.GetSize().Y);
		const bool bHot = !D->bAutomated && Rb.IsInside(D->Mouse);
		if (bHot) Halo(Canvas, Rx, Ry, Rw, Rh, Rh * 0.5f, 8 * s, WithA(Gold, 0.35f));
		RRect(Canvas, Rx, Ry, Rw, Rh, Rh * 0.5f, WithA(Gold, bHot ? 0.24f : 0.14f), WithA(Gold, bHot ? 0.14f : 0.07f));
		Stroke(Canvas, Rx, Ry, Rw, Rh, Rh * 0.5f, 1.2f * s, WithA(bHot ? GoldHi : Gold, 0.85f), WithA(Gold, 0.3f));
		float Kw = 0.f; KeyCap(Rx + 24 * s, Ry + Rh * 0.5f, TEXT("Enter"), s, Kw);
		const FString Lbl = TEXT("Replay the First Light guide");
		const float Lx = Rx + 24 * s + Kw * 0.5f + 8 * s, LMax = Rx + Rw - 12 * s - Lx;
		const float Lpx = FMath::Max(8.f * s, FMath::Min(12 * s, 12 * s * LMax / FMath::Max(TxtWidth(Lbl, 12 * s, true), 1.f)));
		Txt(Lbl, Lx, Ry + Rh * 0.5f, Lpx, bHot ? FLinearColor::White : GoldHi, 0, true);
	}
}

// ---------------------------------------------------------------- end of run

void APrismHUD::DrawEnd(APrismDirector* D, float s)
{
	const float Wd = Canvas->ClipX, Ht = Canvas->ClipY;
	const bool bWon = D->Phase == EPhase::Won;
	const FLinearColor Mood = bWon ? FLinearColor(0.5f, 1.f, 0.66f) : FLinearColor(1.f, 0.46f, 0.42f);
	VRect(Canvas, 0, 0, Wd, Ht, FLinearColor(0.f, 0.01f, 0.03f, 0.6f), FLinearColor(0.f, 0.01f, 0.03f, 0.82f));
	const float Cx = Wd * 0.5f, Cy = Ht * 0.5f;
	const bool bCampEnd = PrismData::Levels().IsValidIndex(D->CampaignLevel);
	const bool bBoon = D->BoonOffered();
	const float Pw = 480 * s, Py = Cy - 150 * s, Ph = float(D->MenuButtonRect(bBoon ? 3 : 2).Max.Y) + 22 * s - Py;
	Glass(Cx - Pw * 0.5f, Py, Pw, Ph, 22 * s, s, WithA(Lit(Mood, 1.1f), 0.85f), WithA(Mood, 0.25f), WithA(Mood, 0.14f));
	Ornate(Canvas, Cx - Pw * 0.5f, Py, Pw, Ph, s, WithA(Mix(Gold, Mood, 0.35f), 0.95f), Now);
	if (bWon) Twinkle(Canvas, Cx, Py, 26 * s * (0.8f + 0.2f * FMath::Sin(Now * 3.f)), WithA(GoldHi, 0.95f));
	else Gem(Canvas, Cx, Py, 10 * s, Mood);
	const bool bVigilEnd = D->Mode == EMode::Survival;
	const FString EndTitle = (bVigilEnd && !bWon) ? FString::Printf(TEXT("Fell on Watch %d"), D->SurvWatch + 1)
		: FString(bWon ? TEXT("The Keep holds!") : TEXT("The Murk took the Keep"));
	TxtGlow(EndTitle, Cx, Cy - 104 * s, 40 * s, Lit(Mood, 1.15f), Mood, 5 * s, 1);
	// append the run mutator only when one is in force, so an ordinary run's header is unchanged
	{
		FString Sub = FString::Printf(TEXT("%s  -  %s"), *D->ModeName(), *D->WaveText());
		if (D->ActiveMut().Name != TEXT("None"))
			Sub += FString::Printf(TEXT("  -  %s"), *D->ActiveMut().Name);
		// a campaign win also shows the Facets it earned on a second line, so the subtitle moves up a little
		// a Vigil always shows its payout line: Facets are paid once per watch ever reached
		const int32 Paid = D->LastFacetAward + D->LastCrestAward    // a campaign win's crests pay beside the clear
			+ D->LastDailyAward + D->LastKeepPaid;                  // and so do a Daily win and new Keepsakes
		const bool bFacets = Paid > 0 || bVigilEnd;
		Txt(Sub, Cx, Cy - (bFacets ? 77 : 70) * s, 13.5f * s, Dim, 1);
		if (bFacets)
		{
			FString Fct = bVigilEnd
				? (D->LastFacetAward > 0 ? FString::Printf(TEXT("+%d Facets (new watches)"), D->LastFacetAward) : FString(TEXT("No new watches")))
				: FString::Printf(TEXT("+%d Facets (%d total)"), Paid, D->Facets);
			// the run-end toasts are not drawn off the field, so the Daily payout and new Keepsakes are named here
			if (D->LastDailyAward > 0) Fct += FString::Printf(TEXT("  -  Daily +%d, streak %d"), D->LastDailyAward, D->DailyStreak);
			if (D->LastKeepNew.Num() == 1) Fct += FString::Printf(TEXT("  -  Keepsake: %s +%d"), *D->LastKeepNew[0], D->LastKeepPaid);
			else if (D->LastKeepNew.Num() > 1) Fct += FString::Printf(TEXT("  -  %d Keepsakes +%d"), D->LastKeepNew.Num(), D->LastKeepPaid);
			const float Fw = TxtWidth(Fct, 11.5f * s, true);
			Gem(Canvas, Cx - (Fw + 14 * s) * 0.5f + 4 * s, Cy - 61 * s, 5.5f * s, FLinearColor(0.62f, 0.85f, 1.f));
			Txt(Fct, Cx - (Fw + 14 * s) * 0.5f + 14 * s, Cy - 61 * s, 11.5f * s, GoldHi, 0, true);
		}
	}

	// accuracy is bolt hits per shot, capped at 100% (piercing can land more than one hit per shot)
	const int32 Acc = D->ShotsFired > 0 ? FMath::Min(100, FMath::RoundToInt(100.f * D->BoltHits / D->ShotsFired)) : 0;
	// lanes held: rows the Murk never drove to the pylon line this run (LanesBreached is set in TickEnemies)
	int32 LanesHeld = Rows;
	for (int32 r = 0; r < Rows; ++r) if (D->LanesBreached & (1u << r)) --LanesHeld;
	const int32 N = 7;
	const FString Vals[N] = {
		FString::Printf(TEXT("%d:%02d"), int32(D->RunTime) / 60, int32(D->RunTime) % 60),
		FString::FromInt(D->Kills),
		FString::FromInt(D->Fusions),
		FString::FromInt(D->MotesCollected),
		FString::Printf(TEXT("%d/%d"), LanesHeld, Rows),
		FString::Printf(TEXT("x%d"), D->PeakCombo),
		FString::Printf(TEXT("%d%%"), Acc) };
	const TCHAR* Names[N] = { TEXT("TIME"), TEXT("DEFEATED"), TEXT("FUSIONS"), TEXT("GLOW"), TEXT("LANES HELD"), TEXT("PEAK COMBO"), TEXT("ACCURACY") };
	const float Cw = 61 * s, Ch = 44 * s, Gap = 6 * s, Sy = Cy - 50 * s;
	const float Total = N * Cw + (N - 1) * Gap;
	for (int32 i = 0; i < N; ++i)
	{
		const float X = Cx - Total * 0.5f + i * (Cw + Gap);
		RRect(Canvas, X, Sy, Cw, Ch, 10 * s, WithA(FLinearColor::White, 0.07f), WithA(FLinearColor::White, 0.03f));
		Stroke(Canvas, X, Sy, Cw, Ch, 10 * s, 1.f, WithA(FLinearColor::White, 0.18f), WithA(FLinearColor::White, 0.05f));
		Txt(Vals[i], X + Cw * 0.5f, Sy + 17 * s, 16 * s, Ink, 1, true);
		Txt(Names[i], X + Cw * 0.5f, Sy + 35 * s, 8 * s, Dim, 1, true, 0.f);
	}
	// score breakdown: the named parts the point total is made of, so the headline number is
	// explained and the combo bonus a chain earned is visible on the scoreboard. Drawn straight
	// from ScoreParts(), which RunPoints() sums, so the caption always adds up to the total.
	{
		FString Breakdown;
		for (const TPair<FString, int32>& Part : D->ScoreParts())
		{
			if (Part.Value == 0) continue;   // skip a term that scored nothing (e.g. no fusions)
			if (!Breakdown.IsEmpty()) Breakdown += TEXT("   \x2022   ");
			Breakdown += FString::Printf(TEXT("%d %s"), Part.Value, *Part.Key);
		}
		if (!Breakdown.IsEmpty())
			Txt(Breakdown, Cx, Cy + 2 * s, 9.5f * s, Dim, 1, false, 0.f);
	}
	// score line, and a shimmering badge when the run made the high-score table
	const float ScY = Cy + 19 * s;
	if (D->CurTrial())
	{
		// a trial pays Facets, not points: the first clear's award, a replay's note, or what ended the run
		const bool bFirst = bWon && D->bTrialFirstClear;
		const FString Lbl = bWon ? (bFirst ? FString::Printf(TEXT("First clear!  +%d Facets"), D->LastFacetAward) : FString(TEXT("Cleared - no new Facets")))
			: (D->TrialEndReason.IsEmpty() ? FString(TEXT("The trial is lost")) : D->TrialEndReason);
		const FLinearColor C = bWon ? (bFirst ? GoldHi : Green) : Red;
		const float Bw = TxtWidth(Lbl, 14 * s, true) + 44 * s, Bh = 28 * s;
		if (bFirst) Halo(Canvas, Cx - Bw * 0.5f, ScY - Bh * 0.5f, Bw, Bh, Bh * 0.5f, (8.f + 4.f * FMath::Sin(Now * 4.f)) * s, WithA(Gold, 0.35f));
		Glass(Cx - Bw * 0.5f, ScY - Bh * 0.5f, Bw, Bh, Bh * 0.5f, s, WithA(C, 0.9f), WithA(C, 0.35f), WithA(C, 0.14f), false);
		if (bFirst) Twinkle(Canvas, Cx - Bw * 0.5f + 16 * s, ScY, 9 * s * (0.8f + 0.2f * FMath::Sin(Now * 5.f)), GoldHi);
		Txt(Lbl, Cx + (bFirst ? 6 * s : 0.f), ScY, 14 * s, C, 1, true);
	}
	else if (D->LastRank >= 0)
	{
		const FString Lbl = FString::Printf(TEXT("New %shigh score!  #%d  -  %d points"), D->bLastRankFrontier ? TEXT("Frontier ") : TEXT(""), D->LastRank + 1, D->LastPoints);
		const float Bw = TxtWidth(Lbl, 14 * s, true) + 52 * s, Bh = 28 * s;
		Halo(Canvas, Cx - Bw * 0.5f, ScY - Bh * 0.5f, Bw, Bh, Bh * 0.5f, (8.f + 4.f * FMath::Sin(Now * 4.f)) * s, WithA(Gold, 0.35f));
		Glass(Cx - Bw * 0.5f, ScY - Bh * 0.5f, Bw, Bh, Bh * 0.5f, s, WithA(GoldHi, 0.95f), WithA(Gold, 0.4f), WithA(Gold, 0.4f), false);
		// a bright glint sliding across the badge
		const float G = FMath::Frac(Now * 0.45f);
		const float Gx = Cx - Bw * 0.5f + Bw * G;
		HRect(Canvas, Gx - 22 * s, ScY - Bh * 0.5f + 2 * s, 22 * s, Bh - 4 * s, WithA(FLinearColor::White, 0.f), WithA(FLinearColor::White, 0.22f * FMath::Sin(G * PI)));
		HRect(Canvas, Gx, ScY - Bh * 0.5f + 2 * s, 22 * s, Bh - 4 * s, WithA(FLinearColor::White, 0.22f * FMath::Sin(G * PI)), WithA(FLinearColor::White, 0.f));
		Twinkle(Canvas, Cx - Bw * 0.5f + 16 * s, ScY, 9 * s * (0.8f + 0.2f * FMath::Sin(Now * 5.f)), GoldHi);
		Txt(Lbl, Cx + 6 * s, ScY, 14 * s, GoldHi, 1, true);
	}
	else
	{
		Coin(Canvas, Cx - 52 * s, ScY, 6 * s);
		Txt(FString::Printf(TEXT("%d points"), D->LastPoints), Cx + 6 * s, ScY, 14 * s, GoldHi, 1, true);
	}
	if (bCampEnd) DrawEndCampaign(D, s, Cx, Cy + 40 * s);
	Button(D->MenuButtonRect(1), TEXT("Play again"), FString(), Mood, s);
	Button(D->MenuButtonRect(2), TEXT("Main menu"), FString(), Cyan, s);
	if (bBoon) Button(D->MenuButtonRect(3), FString::Printf(TEXT("Retry with +%d glow"), APrismDirector::RetryBoonGlow), TEXT("a win this way earns no new Mark"), Gold, s);
}

void APrismHUD::DrawEndCampaign(APrismDirector* D, float s, float Cx, float Y)
{
	// the 70px band between the score line and the (lowered) buttons: the level's three crests after a win,
	// the defeat debrief after a loss
	const int32 Lv = D->CampaignLevel;
	auto Fit = [&](const FString& Str, float Px, float Room, bool bBold) { return FMath::Min(Px, Px * Room / FMath::Max(TxtWidth(Str, Px, bBold), 1.f)); };
	const float Bw = 440 * s, Bh = 68 * s, Bx = Cx - Bw * 0.5f;
	if (D->Phase == EPhase::Won)
	{
		const TArray<FCrestDef>& Cs = PrismData::LevelCrests(Lv);
		const uint8 Have = D->LevelCrests.FindRef(Lv);
		RRect(Canvas, Bx, Y, Bw, Bh, 12 * s, WithA(FLinearColor::White, 0.06f), WithA(FLinearColor::White, 0.025f));
		Stroke(Canvas, Bx, Y, Bw, Bh, 12 * s, 1.f, WithA(Gold, 0.35f), WithA(Gold, 0.08f));
		Txt(TEXT("FACET CRESTS"), Bx + 14 * s, Y + 11 * s, 8.5f * s, Gold, 0, true, 0.f);
		if (D->bRetryBoon) Txt(TEXT("Boon retry: no new Mark"), Bx + Bw - 14 * s, Y + 11 * s, 8.5f * s, Dim, 2, true, 0.f);
		for (int32 i = 0; i < Cs.Num(); ++i)
		{
			const float Ry = Y + 27 * s + i * 15 * s;
			const bool bNow = (D->LastCrestBits >> i) & 1u, bNew = (D->LastCrestNew >> i) & 1u, bOwn = (Have >> i) & 1u;
			const FLinearColor Gc = bNow ? GoldHi : (bOwn ? Gold : WithA(Dim, 0.5f));
			Gem(Canvas, Bx + 20 * s, Ry, (bNew ? 5.5f : 4.5f) * s, Gc);
			if (bNew) Twinkle(Canvas, Bx + 20 * s, Ry, 8 * s * (0.8f + 0.2f * FMath::Sin(Now * 5.f + i)), WithA(GoldHi, 0.8f));
			const FString T = PrismData::CrestText(Cs[i]);
			Txt(T, Bx + 32 * s, Ry, Fit(T, 11 * s, Bw - 140 * s, false), bNow ? Ink : Dim, 0);
			const FString St = bNew ? FString::Printf(TEXT("new  +%d"), PrismData::CrestFacets) : bNow ? FString(TEXT("met")) : bOwn ? FString(TEXT("earned before")) : FString(TEXT("missed"));
			Txt(St, Bx + Bw - 14 * s, Ry, 10 * s, bNew ? GoldHi : (bNow || bOwn) ? Green : WithA(Dim, 0.8f), 2, bNew);
		}
		return;
	}
	// ---- the defeat debrief: what broke through, where, and what answers it
	const FLinearColor Red2 = FLinearColor(1.f, 0.46f, 0.42f);
	RRect(Canvas, Bx, Y, Bw, Bh, 12 * s, WithA(Red2, 0.08f), WithA(FLinearColor::White, 0.025f));
	Stroke(Canvas, Bx, Y, Bw, Bh, 12 * s, 1.f, WithA(Red2, 0.4f), WithA(Red2, 0.1f));
	const bool bFoe = D->LossFoe != EEnemy::Count;
	const FLinearColor Ec = bFoe ? WithA(PrismData::Enemy(D->LossFoe).Color, 1.f) : Red2;
	const float Pcx = Bx + 36 * s, Pcy = Y + Bh * 0.5f, Side = 50 * s;
	UTextureRenderTarget2D* Pic = bFoe ? D->MurkPortrait(D->LossFoe) : nullptr;
	if (Pic)
	{
		RRect(Canvas, Pcx - Side * 0.5f, Pcy - Side * 0.5f, Side, Side, 8 * s, WithA(Lit(Ec, 0.6f), 0.95f), FLinearColor(0.03f, 0.05f, 0.09f, 1.f));
		DrawTexture(Pic, Pcx - Side * 0.5f, Pcy - Side * 0.5f, Side, Side, 0.f, 0.f, 1.f, 1.f, FLinearColor::White, BLEND_Opaque);
		Stroke(Canvas, Pcx - Side * 0.5f, Pcy - Side * 0.5f, Side, Side, 8 * s, 1.2f * s, WithA(Lit(Ec, 1.3f), 0.7f), WithA(Ec, 0.2f));
	}
	else BookChip(Canvas, Pcx, Pcy, 20 * s, Ec);
	const float Tx = Bx + 72 * s, Room = Bw - 86 * s;
	const int32 Fails = D->LevelFails.FindRef(Lv);
	const bool bGoalLoss = !D->GoalLossReason.IsEmpty();   // content breadth: lost to the level objective, not a breach
	const FString Head = bGoalLoss ? FString::Printf(TEXT("Objective failed: %s"), *D->GoalLossReason)
		: bFoe
		? FString::Printf(TEXT("%s broke through lane %d on wave %d"), *PrismData::Enemy(D->LossFoe).Name, D->LossRow + 1, FMath::Max(1, D->LossWave))
		: FString(TEXT("The Murk broke through"));
	Txt(Head, Tx, Y + 15 * s, Fit(Head, 13 * s, Room, true), Ink, 0, true);
	// a counter card the player owns but left at home, else a plain lane tip
	FString Tip;
	if (bGoalLoss && PrismData::Levels().IsValidIndex(Lv))
	{
		const FLevelDef& GL = PrismData::Levels()[Lv];
		switch (GL.Goal)
		{
		case ELevelGoal::Fusions:   Tip = FString::Printf(TEXT("Weave early: %d fusions are needed before the last wave"), GL.GoalValue); break;
		case ELevelGoal::Keep:      Tip = TEXT("Stop every foe before the pylons: keep a second wall near the Keep"); break;
		case ELevelGoal::Reliquary: Tip = FString::Printf(TEXT("Wall lane %d ahead of the Reliquary, column %d onward"), GL.GoalTile.X + 1, GL.GoalTile.Y + 2); break;
		default: break;
		}
	}
	if (Tip.IsEmpty() && bFoe)
	{
		TArray<FString> Names;
		for (const int32 Ci : PrismData::FoeCounters(D->LossFoe))
			if (D->CardUnlocked(Ci) && !D->CampaignLoadout.Contains(Ci)) Names.Add(PrismData::Unit(PrismData::CardUnits()[Ci]).Name);
		if (Names.Num()) Tip = FString::Printf(TEXT("Bring %s: it answers this foe"), *FString::Join(Names, TEXT(" or ")));
	}
	if (Tip.IsEmpty()) Tip = D->LossRow >= 0 ? FString::Printf(TEXT("Hold lane %d with more defenders before wave %d"), D->LossRow + 1, FMath::Max(1, D->LossWave))
		: FString(TEXT("Spread defenders across every lane"));
	Txt(Tip, Tx, Y + 33 * s, Fit(Tip, 11 * s, Room, false), Cyan, 0);
	const FDifficultyDef& Easy = PrismData::Difficulty(EDifficulty::Easy);
	FString Third = FString::Printf(TEXT("Lost here %d time%s"), Fails, Fails == 1 ? TEXT("") : TEXT("s"));
	if (Fails >= APrismDirector::GlimmerHintFails && D->CurDifficulty != EDifficulty::Easy)
		Third += FString::Printf(TEXT("  -  %s difficulty eases the Murk"), *Easy.Name);
	else if (Fails >= APrismDirector::RetryBoonFails)
		Third += TEXT("  -  a boon retry is below");
	Txt(Third, Tx, Y + 51 * s, Fit(Third, 10 * s, Room, false), Dim, 0);
}

// ---------------------------------------------------------------- high scores

void APrismHUD::DrawScores(APrismDirector* D, float s)
{
	const float Wd = Canvas->ClipX, Ht = Canvas->ClipY;
	VRect(Canvas, 0, 0, Wd, Ht, FLinearColor(0.f, 0.01f, 0.03f, 0.55f), FLinearColor(0.f, 0.01f, 0.03f, 0.78f));
	const FBox2D P = D->ScoresPanelRect();
	const float X = float(P.Min.X), Y = float(P.Min.Y), W = float(P.GetSize().X), H = float(P.GetSize().Y), Cx = X + W * 0.5f;
	Glass(X, Y, W, H, 22 * s, s, WithA(GoldHi, 0.85f), WithA(Gold, 0.25f), WithA(Gold, 0.12f));
	Ornate(Canvas, X, Y, W, H, s, WithA(Gold, 0.95f), Now);
	Twinkle(Canvas, Cx, Y, 22 * s * (0.85f + 0.15f * FMath::Sin(Now * 3.f)), WithA(GoldHi, 0.95f));
	TxtGlow(TEXT("High scores"), Cx, Y + 40 * s, 32 * s, GoldHi, Gold, 5 * s, 1);
	FadeLine(Canvas, X + 40 * s, X + W - 40 * s, Y + 66 * s, 1.2f * s, WithA(Gold, 0.6f));
	// two tables, one per field width: the open one is lit, a click on the other switches
	for (int32 Tab = 0; Tab < 2; ++Tab)
	{
		const FBox2D B = D->ScoresTabRect(Tab);
		const bool bOn = (Tab == 1) == D->bScoresFrontier;
		const float Bx = float(B.Min.X), By = float(B.Min.Y), Bw = float(B.GetSize().X), Bh = float(B.GetSize().Y);
		RRect(Canvas, Bx, By, Bw, Bh, Bh * 0.5f, WithA(Gold, bOn ? 0.42f : 0.1f), WithA(Gold, bOn ? 0.2f : 0.05f));
		Txt(Tab == 0 ? TEXT("Classic") : TEXT("Frontier"), Bx + Bw * 0.5f, By + Bh * 0.5f, 12 * s, bOn ? GoldHi : Dim, 1, bOn);
	}
	const TArray<APrismDirector::FScore>& Table = D->bScoresFrontier ? D->FrontierScores : D->Scores;

	// columns: rank, mode, reached, defeated, time, date, points
	const float Cr = X + 34 * s, Cm = X + 62 * s, Cw = X + 268 * s, Ck = X + 350 * s, Ct = X + 425 * s, Cd = X + 508 * s, Cp = X + W - 30 * s;
	const float Hy = Y + 84 * s;
	const FLinearColor HeadC = WithA(Lit(Gold, 1.1f), 0.8f);
	Txt(TEXT("#"), Cr, Hy, 9.5f * s, HeadC, 1, true, 0.f);
	Txt(TEXT("MODE"), Cm, Hy, 9.5f * s, HeadC, 0, true, 0.f);
	Txt(TEXT("REACHED"), Cw, Hy, 9.5f * s, HeadC, 1, true, 0.f);
	Txt(TEXT("DEFEATED"), Ck, Hy, 9.5f * s, HeadC, 1, true, 0.f);
	Txt(TEXT("TIME"), Ct, Hy, 9.5f * s, HeadC, 1, true, 0.f);
	Txt(TEXT("DATE"), Cd, Hy, 9.5f * s, HeadC, 1, true, 0.f);
	Txt(TEXT("POINTS"), Cp, Hy, 9.5f * s, HeadC, 2, true, 0.f);

	const float RowH = 30 * s, R0 = Y + 112 * s;
	if (Table.Num() == 0)
	{
		Txt(D->bScoresFrontier ? TEXT("No Frontier runs yet.") : TEXT("No finished runs yet."), Cx, R0 + 90 * s, 17 * s, Ink, 1, true);
		Txt(D->bScoresFrontier ? TEXT("Set the Field to Frontier and finish a run to rank it here.") : TEXT("Win or lose a run and it will be ranked here."), Cx, R0 + 118 * s, 13 * s, Dim, 1);
	}
	const FLinearColor Medal[3] = { FLinearColor(1.f, 0.82f, 0.3f), FLinearColor(0.82f, 0.86f, 0.92f), FLinearColor(0.86f, 0.55f, 0.32f) };
	// indexed by EMode (append-only); puzzle and trial rows never reach the table but keep a label anyway
	const FLinearColor ModeC[6] = { Cyan, FLinearColor(1.f, 0.48f, 0.32f), Violet, Green, Gold, FLinearColor(0.55f, 0.85f, 1.f) };
	const TCHAR* ModeN[6] = { TEXT("Standard Run"), TEXT("Boss Rush"), TEXT("Endless Murk"), TEXT("Puzzle"), TEXT("The Vigil"), TEXT("Trial") };
	for (int32 i = 0; i < Table.Num(); ++i)
	{
		const APrismDirector::FScore& S = Table[i];
		const float Ry = R0 + i * RowH + RowH * 0.5f;
		const bool bNew = i == D->LastRank && D->bLastRankFrontier == D->bScoresFrontier;
		if (bNew)
		{
			Halo(Canvas, X + 16 * s, Ry - RowH * 0.5f + 2 * s, W - 32 * s, RowH - 4 * s, 10 * s, (5.f + 3.f * FMath::Sin(Now * 4.f)) * s, WithA(Gold, 0.3f));
			RRect(Canvas, X + 16 * s, Ry - RowH * 0.5f + 2 * s, W - 32 * s, RowH - 4 * s, 10 * s, WithA(Gold, 0.3f), WithA(Gold, 0.14f));
		}
		else if (i % 2 == 0)
			RRect(Canvas, X + 16 * s, Ry - RowH * 0.5f + 2 * s, W - 32 * s, RowH - 4 * s, 10 * s, WithA(FLinearColor::White, 0.05f), WithA(FLinearColor::White, 0.025f));
		if (i < 3)
		{
			Disc(Canvas, Cr, Ry, 15 * s, WithA(Medal[i], 0.3f), WithA(Medal[i], 0.f), false);
			Disc(Canvas, Cr, Ry, 10 * s, Lit(Medal[i], 1.15f), Lit(Medal[i], 0.6f));
			Disc(Canvas, Cr - 3 * s, Ry - 3.5f * s, 3.5f * s, WithA(FLinearColor::White, 0.7f), WithA(FLinearColor::White, 0.f), false);
			Txt(FString::FromInt(i + 1), Cr, Ry, 11 * s, FLinearColor(0.08f, 0.06f, 0.03f), 1, true, 0.f);
		}
		else Txt(FString::FromInt(i + 1), Cr, Ry, 12 * s, Dim, 1, true);
		const int32 Mi = FMath::Clamp(int32(S.Mode), 0, int32(EMode::Trial));
		Gem(Canvas, Cm + 5 * s, Ry, 5 * s, S.bDaily ? FLinearColor(0.98f, 0.82f, 0.35f) : ModeC[Mi]);
		Txt(S.bDaily ? FString(TEXT("Daily")) : FString(ModeN[Mi]), Cm + 16 * s, Ry, 12.5f * s, Ink, 0, true);
		const FString Reached = (S.Mode == EMode::BossRush) ? FString::Printf(TEXT("round %d"), S.Reached)
			: (S.Mode == EMode::Survival) ? FString::Printf(TEXT("watch %d"), S.Reached) : FString::Printf(TEXT("wave %d"), S.Reached);
		Txt(S.bWon ? FString(TEXT("won")) : Reached, Cw, Ry, 12 * s, S.bWon ? Green : Ink, 1, S.bWon);
		Txt(FString::FromInt(S.Kills), Ck, Ry, 12 * s, Ink, 1);
		Txt(FString::Printf(TEXT("%d:%02d"), S.Seconds / 60, S.Seconds % 60), Ct, Ry, 12 * s, Ink, 1);
		Txt(S.Date, Cd, Ry, 11 * s, Dim, 1);
		Txt(FString::FromInt(S.Points), Cp, Ry, 14 * s, bNew ? FLinearColor::White : GoldHi, 2, true);
	}
	Txt(TEXT("Points: 100 per wave (500 per giant round), 10 per Murk defeated, 25 per fusion, 2000 for a win"), Cx, Y + H - 40 * s, 10.5f * s, Dim, 1);
	float Kw = 0.f;
	const FString CloseTxt = TEXT("click, Esc or S to close");
	const float Tw = TxtWidth(CloseTxt, 11 * s);
	KeyCap(Cx - (Tw + 40 * s) * 0.5f, Y + H - 18 * s, TEXT("Esc"), s, Kw);
	Txt(CloseTxt, Cx - (Tw + 40 * s) * 0.5f + Kw + 8 * s, Y + H - 18 * s, 11 * s, Dim, 0);
}

// ---------------------------------------------------------------- graphics quality

void APrismHUD::DrawGraphics(APrismDirector* D, float s)
{
	const float Wd = Canvas->ClipX, Ht = Canvas->ClipY;
	VRect(Canvas, 0, 0, Wd, Ht, FLinearColor(0.f, 0.01f, 0.03f, 0.55f), FLinearColor(0.f, 0.01f, 0.03f, 0.78f));
	const FBox2D P = D->GraphicsPanelRect();
	const float X = float(P.Min.X), Y = float(P.Min.Y), W = float(P.GetSize().X), H = float(P.GetSize().Y), Cx = X + W * 0.5f;
	Glass(X, Y, W, H, 22 * s, s, WithA(Lit(Cyan, 1.2f), 0.85f), WithA(Cyan, 0.25f), WithA(Cyan, 0.10f));
	Ornate(Canvas, X, Y, W, H, s, WithA(Gold, 0.95f), Now);
	Twinkle(Canvas, Cx, Y, 22 * s * (0.85f + 0.15f * FMath::Sin(Now * 3.f)), WithA(GoldHi, 0.95f));
	const bool bComfort = D->OptionsTab == 1;
	TxtGlow(bComfort ? TEXT("Comfort") : TEXT("Graphics"), Cx, Y + 40 * s, 32 * s, FLinearColor(0.86f, 0.98f, 1.f), Cyan, 5 * s, 1);
	// two tabs either side of the title, like the high-score tables: the open one is lit
	for (int32 Tab = 0; Tab < 2; ++Tab)
	{
		const FBox2D B = D->OptionsTabRect(Tab);
		const bool bOn = (Tab == 1) == bComfort;
		const bool bHot = !D->bAutomated && !bOn && B.IsInside(D->Mouse);
		const float Bx = float(B.Min.X), By = float(B.Min.Y), Bw = float(B.GetSize().X), Bh = float(B.GetSize().Y);
		RRect(Canvas, Bx, By, Bw, Bh, Bh * 0.5f, WithA(Cyan, bOn ? 0.42f : (bHot ? 0.22f : 0.1f)), WithA(Cyan, bOn ? 0.2f : 0.05f));
		Txt(Tab == 0 ? TEXT("Graphics") : TEXT("Comfort"), Bx + Bw * 0.5f, By + Bh * 0.5f, 12 * s, bOn ? FLinearColor(0.86f, 0.98f, 1.f) : Dim, 1, bOn);
	}
	if (bComfort) { DrawComfort(D, s, Y, H, Cx); return; }
	Txt(TEXT("Pick a lower level if the game feels slow on this PC"), Cx, Y + 68 * s, 12 * s, Dim, 1);

	const TCHAR* Names[3] = { TEXT("Low"), TEXT("Medium"), TEXT("Ultra") };
	const TCHAR* Notes[3] = {
		TEXT("Lower resolution, simple shadows and light, no fog or reflections"),
		TEXT("Slightly lower resolution, no ray tracing, lighter shadows and effects"),
		TEXT("The full look: ray-traced light, soft shadows, fog and reflections") };
	const TCHAR* Vram[3] = { TEXT("under 1 GB or built-in graphics"), TEXT("about 4 GB video memory"), TEXT("8 GB+ video memory") };
	const TCHAR* Keys[3] = { TEXT("3"), TEXT("2"), TEXT("1") };
	const FLinearColor LvlC[3] = { Green, Cyan, Violet };
	for (int32 L = APrismDirector::GfxUltra; L >= APrismDirector::GfxLow; --L)
	{
		const FBox2D Rb = D->GraphicsOptionRect(L);
		const float Rx = float(Rb.Min.X), Ry = float(Rb.Min.Y), Rw = float(Rb.GetSize().X), Rh = float(Rb.GetSize().Y), My = Ry + Rh * 0.5f;
		const bool bCur = L == D->GfxLevel;
		const bool bHot = !D->bAutomated && Rb.IsInside(D->Mouse);
		const FLinearColor& C = LvlC[L];
		if (bCur) Halo(Canvas, Rx, Ry, Rw, Rh, 14 * s, (5.f + 2.f * FMath::Sin(Now * 3.f)) * s, WithA(Gold, 0.28f));
		else if (bHot) Halo(Canvas, Rx, Ry, Rw, Rh, 14 * s, 8 * s, WithA(C, 0.25f));
		Glass(Rx, Ry, Rw, Rh, 14 * s, s,
			bCur ? WithA(GoldHi, 0.95f) : (bHot ? WithA(Lit(C, 1.2f), 0.9f) : WithA(C, 0.5f)),
			bCur ? WithA(Gold, 0.35f) : WithA(C, 0.15f),
			WithA(C, bCur ? 0.22f : (bHot ? 0.18f : 0.08f)), false);
		// key, meter, name, what it changes
		float Kw = 0.f;
		KeyCap(Rx + 24 * s, My, Keys[L], s, Kw);
		Disc(Canvas, Rx + 66 * s, My, 18 * s, WithA(Lit(C, 1.1f), 0.9f), WithA(Lit(C, 0.5f), 0.9f));
		LevelBars(Canvas, Rx + 66 * s, My + 8 * s, 5 * s, 3 * s, L, FLinearColor(0.04f, 0.05f, 0.08f), FLinearColor(0.04f, 0.05f, 0.08f, 0.3f));
		const float Tx = Rx + 98 * s;
		Txt(Names[L], Tx, My - 14 * s, 19 * s, bCur ? GoldHi : (bHot ? FLinearColor::White : Lit(C, 1.15f)), 0, true);
		const float Nw = TxtWidth(Names[L], 19 * s, true);
		Txt(Vram[L], Tx + Nw + 12 * s, My - 13 * s, 11 * s, WithA(Lit(C, 1.1f), 0.85f), 0);
		Txt(Notes[L], Tx, My + 12 * s, 11.5f * s, Ink, 0);
		// right side: the current pick gets a gold check, the suggested one a small tag
		const float Ex = Rx + Rw - 30 * s;
		if (bCur)
		{
			Disc(Canvas, Ex, My, 13 * s, Lit(Gold, 1.15f), Lit(Gold, 0.6f));
			const FLinearColor Ck(0.08f, 0.06f, 0.03f);
			Seg(Canvas, FVector2D(Ex - 6 * s, My), FVector2D(Ex - 1.5f * s, My + 5 * s), 2.6f * s, Ck, Ck);
			Seg(Canvas, FVector2D(Ex - 1.5f * s, My + 5 * s), FVector2D(Ex + 6.5f * s, My - 5 * s), 2.6f * s, Ck, Ck);
		}
		if (L == D->GfxSuggested)
		{
			const FString Tag = TEXT("suggested for this PC");
			const float Gw = TxtWidth(Tag, 10 * s, true) + 18 * s, Gx = Ex - 22 * s - Gw;
			RRect(Canvas, Gx, Ry + 9 * s, Gw, 18 * s, 9 * s, WithA(Green, 0.35f), WithA(Green, 0.2f));
			Txt(Tag, Gx + Gw * 0.5f, Ry + 18 * s, 10 * s, FLinearColor(0.85f, 1.f, 0.88f), 1, true);
		}
	}
	// what this PC has
	FString Pc = D->GpuName.IsEmpty() ? FString(TEXT("This PC")) : FString::Printf(TEXT("This PC: %s"), *D->GpuName);
	if (D->VideoMb > 0) Pc += FString::Printf(TEXT(", %.1f GB video memory"), D->VideoMb / 1024.0);
	if (D->bIntegratedGpu) Pc += TEXT(" (built-in graphics)");
	Txt(Pc, Cx, Y + H - 42 * s, 11 * s, WithA(Lit(Cyan, 1.1f), 0.8f), 1);
	float Kw = 0.f;
	const FString CloseTxt = TEXT("click outside, Esc or L to close; Tab for Comfort; the choice is saved");
	const float Tw = TxtWidth(CloseTxt, 11 * s);
	KeyCap(Cx - (Tw + 40 * s) * 0.5f, Y + H - 18 * s, TEXT("Esc"), s, Kw);
	Txt(CloseTxt, Cx - (Tw + 40 * s) * 0.5f + Kw + 8 * s, Y + H - 18 * s, 11 * s, Dim, 0);
}

void APrismHUD::DrawComfort(APrismDirector* D, float s, float Y, float H, float Cx)
{
	// the Options panel's Comfort tab: four rows, each a label and its choices as segmented pills
	Txt(TEXT("Easier on the eyes: bigger text, calmer effects, cues that do not lean on colour"), Cx, Y + 68 * s, 12 * s, Dim, 1);
	const TCHAR* Labels[APrismDirector::ComfortRows] = { TEXT("Text size"), TEXT("Screen shake"), TEXT("Flashes"), TEXT("Colour-safe cues") };
	const TCHAR* Notes[APrismDirector::ComfortRows] = {
		TEXT("Every HUD label and number"), TEXT("The camera jolt on hits and fusions"),
		TEXT("Screen flashes and the danger pulse"), TEXT("Blue / orange plus a tick or cross") };
	const TCHAR* Opts[APrismDirector::ComfortRows][3] = {
		{ TEXT("100%"), TEXT("115%"), TEXT("130%") }, { TEXT("On"), TEXT("Low"), TEXT("Off") },
		{ TEXT("On"), TEXT("Soft"), TEXT("Off") }, { TEXT("Off"), TEXT("On"), nullptr } };
	for (int32 Row = 0; Row < APrismDirector::ComfortRows; ++Row)
	{
		const FBox2D Rb = D->ComfortRowRect(Row);
		const float Rx = float(Rb.Min.X), Ry = float(Rb.Min.Y), Rw = float(Rb.GetSize().X), Rh = float(Rb.GetSize().Y), My = Ry + Rh * 0.5f;
		const bool bRowHot = !D->bAutomated && Rb.IsInside(D->Mouse);
		Glass(Rx, Ry, Rw, Rh, 14 * s, s, bRowHot ? WithA(Lit(Cyan, 1.2f), 0.8f) : WithA(Cyan, 0.45f), WithA(Cyan, 0.15f), WithA(Cyan, bRowHot ? 0.14f : 0.07f), false);
		Txt(Labels[Row], Rx + 22 * s, My - 9 * s, 16 * s, Ink, 0, true);
		Txt(Notes[Row], Rx + 22 * s, My + 11 * s, 10.5f * s, Dim, 0);
		const int32 Cur = D->ComfortValue(Row);
		for (int32 Opt = 0; Opt < APrismDirector::ComfortChoices(Row); ++Opt)
		{
			const FBox2D Ob = D->ComfortOptionRect(Row, Opt);
			const float Ox = float(Ob.Min.X), Oy = float(Ob.Min.Y), Ow = float(Ob.GetSize().X), Oh = float(Ob.GetSize().Y);
			const bool bOn = Opt == Cur;
			const bool bHot = !D->bAutomated && !bOn && Ob.IsInside(D->Mouse);
			if (bOn) Halo(Canvas, Ox, Oy, Ow, Oh, Oh * 0.5f, (4.f + 1.5f * FMath::Sin(Now * 3.f)) * s, WithA(Gold, 0.25f));
			RRect(Canvas, Ox, Oy, Ow, Oh, Oh * 0.5f, bOn ? WithA(Gold, 0.42f) : WithA(Cyan, bHot ? 0.24f : 0.08f), bOn ? WithA(Gold, 0.2f) : WithA(Cyan, bHot ? 0.12f : 0.04f));
			Stroke(Canvas, Ox, Oy, Ow, Oh, Oh * 0.5f, 1.f, bOn ? WithA(GoldHi, 0.8f) : WithA(Cyan, bHot ? 0.6f : 0.3f), bOn ? WithA(Gold, 0.4f) : WithA(Cyan, 0.12f));
			Txt(Opts[Row][Opt], Ox + Ow * 0.5f, Oy + Oh * 0.5f, 13 * s, bOn ? GoldHi : (bHot ? FLinearColor::White : Ink), 1, bOn);
		}
	}
	float Kw = 0.f;
	const FString CloseTxt = TEXT("click outside, Esc or L to close; Tab for Graphics; choices are saved");
	const float Tw = TxtWidth(CloseTxt, 11 * s);
	KeyCap(Cx - (Tw + 40 * s) * 0.5f, Y + H - 18 * s, TEXT("Esc"), s, Kw);
	Txt(CloseTxt, Cx - (Tw + 40 * s) * 0.5f + Kw + 8 * s, Y + H - 18 * s, 11 * s, Dim, 0);
}

// ---------------------------------------------------------------- difficulty

void APrismHUD::DrawDifficulty(APrismDirector* D, float s)
{
	const float Wd = Canvas->ClipX, Ht = Canvas->ClipY;
	VRect(Canvas, 0, 0, Wd, Ht, FLinearColor(0.f, 0.01f, 0.03f, 0.55f), FLinearColor(0.f, 0.01f, 0.03f, 0.78f));
	const FBox2D P = D->DifficultyPanelRect();
	const float X = float(P.Min.X), Y = float(P.Min.Y), W = float(P.GetSize().X), H = float(P.GetSize().Y), Cx = X + W * 0.5f;
	const FLinearColor Amber(1.f, 0.55f, 0.3f);
	Glass(X, Y, W, H, 22 * s, s, WithA(Lit(Amber, 1.2f), 0.85f), WithA(Amber, 0.25f), WithA(Amber, 0.10f));
	Ornate(Canvas, X, Y, W, H, s, WithA(Gold, 0.95f), Now);
	Twinkle(Canvas, Cx, Y, 22 * s * (0.85f + 0.15f * FMath::Sin(Now * 3.f)), WithA(GoldHi, 0.95f));
	TxtGlow(TEXT("Difficulty"), Cx, Y + 40 * s, 32 * s, FLinearColor(1.f, 0.95f, 0.88f), Amber, 5 * s, 1);
	Txt(TEXT("Sets how tough and how many the Murk are; change it any time between runs"), Cx, Y + 68 * s, 12 * s, Dim, 1);

	const TCHAR* Keys[4] = { TEXT("1"), TEXT("2"), TEXT("3"), TEXT("4") };
	for (int32 L = 0; L < (int32)EDifficulty::Count; ++L)
	{
		const FDifficultyDef& Df = PrismData::Difficulty((EDifficulty)L);
		const FBox2D Rb = D->DifficultyOptionRect((EDifficulty)L);
		const float Rx = float(Rb.Min.X), Ry = float(Rb.Min.Y), Rw = float(Rb.GetSize().X), Rh = float(Rb.GetSize().Y), My = Ry + Rh * 0.5f;
		const bool bCur = L == (int32)D->CurDifficulty;
		const bool bHot = !D->bAutomated && Rb.IsInside(D->Mouse);
		const FLinearColor C = Df.Tint;
		if (bCur) Halo(Canvas, Rx, Ry, Rw, Rh, 14 * s, (5.f + 2.f * FMath::Sin(Now * 3.f)) * s, WithA(Gold, 0.28f));
		else if (bHot) Halo(Canvas, Rx, Ry, Rw, Rh, 14 * s, 8 * s, WithA(C, 0.25f));
		Glass(Rx, Ry, Rw, Rh, 14 * s, s,
			bCur ? WithA(GoldHi, 0.95f) : (bHot ? WithA(Lit(C, 1.2f), 0.9f) : WithA(C, 0.5f)),
			bCur ? WithA(Gold, 0.35f) : WithA(C, 0.15f),
			WithA(C, bCur ? 0.22f : (bHot ? 0.18f : 0.08f)), false);
		// key, a pip gauge showing the tier, name, blurb, and the three multipliers
		float Kw = 0.f;
		KeyCap(Rx + 24 * s, My, Keys[L], s, Kw);
		Disc(Canvas, Rx + 66 * s, My, 18 * s, WithA(Lit(C, 1.1f), 0.9f), WithA(Lit(C, 0.5f), 0.9f));
		for (int32 p = 0; p < 4; ++p)
		{
			const float Px = Rx + 54 * s + p * 8 * s;
			const bool bOn = p <= L;
			Disc(Canvas, Px, My + 9 * s, 2.6f * s, WithA(bOn ? Lit(C, 1.2f) : FLinearColor(0.1f, 0.12f, 0.16f), bOn ? 0.95f : 0.6f), WithA(C, bOn ? 0.5f : 0.f));
		}
		const float Tx = Rx + 98 * s;
		Txt(Df.Name, Tx, My - 14 * s, 19 * s, bCur ? GoldHi : (bHot ? FLinearColor::White : Lit(C, 1.15f)), 0, true);
		const float Nw = TxtWidth(Df.Name, 19 * s, true);
		const FString Mult = FString::Printf(TEXT("HP x%.2g    pace x%.2g    numbers x%.2g"),
			PrismData::Difficulty((EDifficulty)L).HPMult, Df.SpeedMult, Df.BudgetMult);
		Txt(Mult, Tx + Nw + 14 * s, My - 13 * s, 11 * s, WithA(Lit(C, 1.1f), 0.85f), 0);
		Txt(Df.Blurb, Tx, My + 12 * s, 11.5f * s, Ink, 0);
		// the current pick gets a gold check on the right
		const float Ex = Rx + Rw - 30 * s;
		// Glow and replay Facets scale on the blurb row, right-aligned before the check
		const FString Pay = FString::Printf(TEXT("Glow x%.2f   Facets x%.2f"), Df.GlowMult, Df.FacetMult);
		Txt(Pay, Ex - 22 * s, My + 12 * s, 11 * s, WithA(Lit(C, 1.1f), 0.85f), 2);
		if (bCur)
		{
			Disc(Canvas, Ex, My, 13 * s, Lit(Gold, 1.15f), Lit(Gold, 0.6f));
			const FLinearColor Ck(0.08f, 0.06f, 0.03f);
			Seg(Canvas, FVector2D(Ex - 6 * s, My), FVector2D(Ex - 1.5f * s, My + 5 * s), 2.6f * s, Ck, Ck);
			Seg(Canvas, FVector2D(Ex - 1.5f * s, My + 5 * s), FVector2D(Ex + 6.5f * s, My - 5 * s), 2.6f * s, Ck, Ck);
		}
	}
	float Kw = 0.f;
	const FString CloseTxt = TEXT("click outside, Esc or D to close; the choice is saved");
	const float Tw = TxtWidth(CloseTxt, 11 * s);
	KeyCap(Cx - (Tw + 40 * s) * 0.5f, Y + H - 18 * s, TEXT("Esc"), s, Kw);
	Txt(CloseTxt, Cx - (Tw + 40 * s) * 0.5f + Kw + 8 * s, Y + H - 18 * s, 11 * s, Dim, 0);
}

void APrismHUD::DrawPuzzle(APrismDirector* D, float s)
{
	const float Wd = Canvas->ClipX, Ht = Canvas->ClipY;
	VRect(Canvas, 0, 0, Wd, Ht, FLinearColor(0.f, 0.01f, 0.03f, 0.55f), FLinearColor(0.f, 0.01f, 0.03f, 0.78f));
	const FBox2D P = D->PuzzlePanelRect();
	const float X = float(P.Min.X), Y = float(P.Min.Y), W = float(P.GetSize().X), H = float(P.GetSize().Y), Cx = X + W * 0.5f;
	const FLinearColor Sky(0.55f, 0.8f, 0.95f);
	Glass(X, Y, W, H, 22 * s, s, WithA(Lit(Sky, 1.2f), 0.85f), WithA(Sky, 0.25f), WithA(Sky, 0.10f));
	Ornate(Canvas, X, Y, W, H, s, WithA(Gold, 0.95f), Now);
	Twinkle(Canvas, Cx, Y, 22 * s * (0.85f + 0.15f * FMath::Sin(Now * 3.f)), WithA(GoldHi, 0.95f));
	TxtGlow(TEXT("Puzzles"), Cx, Y + 40 * s, 32 * s, FLinearColor(1.f, 0.95f, 0.88f), Sky, 5 * s, 1);
	Txt(TEXT("Hand-set boards with a fixed loadout - clear the whole script to solve it"), Cx, Y + 68 * s, 12 * s, Dim, 1);

	// the list is grouped by world and scrolls a few rows at a time
	const TArray<FPuzzleDef>& All = PrismData::Puzzles();
	const TArray<int32>& Order = PrismData::PuzzleOrder();
	const TCHAR* Keys[9] = { TEXT("1"), TEXT("2"), TEXT("3"), TEXT("4"), TEXT("5"), TEXT("6"), TEXT("7"), TEXT("8"), TEXT("9") };
	for (int32 L = 0; L < APrismDirector::PuzzleRowsVisible; ++L)
	{
		if (!Order.IsValidIndex(D->PuzzleScroll + L) || !All.IsValidIndex(Order[D->PuzzleScroll + L])) continue;
		const FPuzzleDef& Pz = All[Order[D->PuzzleScroll + L]];
		const FBox2D Rb = D->PuzzleOptionRect(L);
		const float Rx = float(Rb.Min.X), Ry = float(Rb.Min.Y), Rw = float(Rb.GetSize().X), Rh = float(Rb.GetSize().Y), My = Ry + Rh * 0.5f;
		const bool bHot = !D->bAutomated && Rb.IsInside(D->Mouse);
		const FLinearColor C = Pz.Tint;
		if (bHot) Halo(Canvas, Rx, Ry, Rw, Rh, 14 * s, 8 * s, WithA(C, 0.25f));
		Glass(Rx, Ry, Rw, Rh, 14 * s, s,
			bHot ? WithA(Lit(C, 1.2f), 0.9f) : WithA(C, 0.5f),
			WithA(C, 0.15f), WithA(C, bHot ? 0.18f : 0.08f), false);
		float Kw = 0.f;
		if (L < 9) KeyCap(Rx + 24 * s, My, Keys[L], s, Kw);
		Disc(Canvas, Rx + 66 * s, My, 18 * s, WithA(Lit(C, 1.1f), 0.9f), WithA(Lit(C, 0.5f), 0.9f));
		const float Tx = Rx + 98 * s;
		Txt(Pz.Name, Tx, My - 20 * s, 19 * s, bHot ? FLinearColor::White : Lit(C, 1.15f), 0, true);
		const float Nw = TxtWidth(Pz.Name, 19 * s, true);
		// the world tag sits at the row's right edge, so the grouping reads at a glance
		const FString World = PrismData::Board(Pz.Board).Name;
		Txt(World, Rx + Rw - 14 * s, My - 19 * s, 11 * s, WithA(Lit(C, 1.2f), 0.75f), 2, true);
		// the goal reads where the difficulty picker shows multipliers
		Txt(FString::Printf(TEXT("Goal: %s"), *Pz.Goal), Tx + Nw + 14 * s, My - 19 * s, 11 * s, WithA(Lit(C, 1.1f), 0.9f), 0);
		Txt(Pz.Blurb, Tx, My + 4 * s, 11.5f * s, Ink, 0);
		// name the cards the puzzle hands the player, so the loadout is clear before starting
		FString Load;
		for (int32 i = 0; i < Pz.Loadout.Num(); ++i)
		{
			if (PrismData::CardUnits().IsValidIndex(Pz.Loadout[i]))
			{
				if (!Load.IsEmpty()) Load += TEXT(" / ");
				Load += PrismData::Unit(PrismData::CardUnits()[Pz.Loadout[i]]).Name;
			}
		}
		Txt(FString::Printf(TEXT("Loadout: %s"), *Load), Tx, My + 22 * s, 11 * s, WithA(Lit(C, 1.05f), 0.8f), 0);
	}
	// a styled track and thumb beside the rows, only when there are more boards than rows
	const int32 MaxS = D->PuzzleMaxScroll();
	if (MaxS > 0)
	{
		const float Tw = 10 * s, Tx = X + W - 44 * s, Ty = Y + 78 * s;
		const float Th = (APrismDirector::PuzzleRowsVisible - 1) * 92 * s + 82 * s;
		RRect(Canvas, Tx, Ty, Tw, Th, Tw * 0.5f, FLinearColor(0.02f, 0.03f, 0.07f, 0.6f), FLinearColor(0.01f, 0.02f, 0.05f, 0.6f));
		Stroke(Canvas, Tx, Ty, Tw, Th, Tw * 0.5f, 1.f, WithA(Sky, 0.35f), WithA(Sky, 0.12f));
		const float Vis = float(APrismDirector::PuzzleRowsVisible);
		const float Kh = FMath::Max(Th * Vis / (Vis + float(MaxS)), 18 * s);
		const float Ky = Ty + (Th - Kh) * float(FMath::Clamp(D->PuzzleScroll, 0, MaxS)) / float(MaxS);
		RRect(Canvas, Tx + 1 * s, Ky + 1 * s, Tw - 2 * s, Kh - 2 * s, Tw * 0.5f - 1 * s, WithA(Lit(Sky, 1.2f), 0.95f), WithA(Sky, 0.8f));
		const FString Pos = FString::Printf(TEXT("%d-%d of %d  -  wheel or Up/Down to scroll"),
			D->PuzzleScroll + 1, FMath::Min(D->PuzzleScroll + APrismDirector::PuzzleRowsVisible, Order.Num()), Order.Num());
		Txt(Pos, Cx, Y + H - 40 * s, 11 * s, WithA(Lit(Sky, 1.1f), 0.8f), 1);
	}
	float Kw = 0.f;
	const FString CloseP = TEXT("click a board to play; click outside, Esc or P to close");
	const float Tw2 = TxtWidth(CloseP, 11 * s);
	KeyCap(Cx - (Tw2 + 40 * s) * 0.5f, Y + H - 18 * s, TEXT("Esc"), s, Kw);
	Txt(CloseP, Cx - (Tw2 + 40 * s) * 0.5f + Kw + 8 * s, Y + H - 18 * s, 11 * s, Dim, 0);
}

// ---------------------------------------------------------------- modes hub

void APrismHUD::DrawModes(APrismDirector* D, float s)
{
	const float Wd = Canvas->ClipX, Ht = Canvas->ClipY;
	VRect(Canvas, 0, 0, Wd, Ht, FLinearColor(0.f, 0.01f, 0.03f, 0.55f), FLinearColor(0.f, 0.01f, 0.03f, 0.78f));
	const FBox2D P = D->ModesPanelRect();
	const float X = float(P.Min.X), Y = float(P.Min.Y), W = float(P.GetSize().X), H = float(P.GetSize().Y), Cx = X + W * 0.5f;
	const FLinearColor TabC[4] = { FLinearColor(1.f, 0.62f, 0.35f), FLinearColor(0.98f, 0.82f, 0.35f), FLinearColor(0.78f, 0.6f, 1.f), FLinearColor(0.55f, 0.8f, 0.95f) };
	const TCHAR* TabName[4] = { TEXT("Vigil"), TEXT("Trials"), TEXT("Curios"), TEXT("Riddles") };
	const TCHAR* TabSub[4] = {
		TEXT("One long watch against the Murk - no finish line, only how far the keep holds"),
		TEXT("Hand-set challenges on twisted boards - every first clear pays Facets"),
		TEXT("Odd little games played on the keep's own lanes - every first clear pays Facets"),
		TEXT("Hand-set boards with a fixed loadout - clear the whole script to solve it") };
	const int32 Cur = FMath::Clamp(int32(D->ModesTab), 0, 3);
	const FLinearColor Acc = TabC[Cur];
	const FLinearColor FacetC(0.62f, 0.85f, 1.f);
	Glass(X, Y, W, H, 22 * s, s, WithA(Lit(Acc, 1.2f), 0.85f), WithA(Acc, 0.25f), WithA(Acc, 0.10f));
	Ornate(Canvas, X, Y, W, H, s, WithA(Gold, 0.95f), Now);
	Twinkle(Canvas, Cx, Y, 22 * s * (0.85f + 0.15f * FMath::Sin(Now * 3.f)), WithA(GoldHi, 0.95f));
	TxtGlow(TEXT("Modes"), Cx, Y + 40 * s, 32 * s, FLinearColor(1.f, 0.95f, 0.88f), Acc, 5 * s, 1);
	// header corner: the Facet balance, since Trials and the Vigil both pay into it
	Gem(Canvas, X + 44 * s, Y + 40 * s, 8 * s, FacetC);
	Txt(FString::Printf(TEXT("%d Facets"), D->Facets), X + 58 * s, Y + 40 * s, 14 * s, Lit(FacetC, 1.15f), 0, true);

	// shrink a line so it never spills out of its box
	auto Fit = [&](const FString& Str, float Px, float Room, bool bBold) { return FMath::Min(Px, Px * Room / FMath::Max(TxtWidth(Str, Px, bBold), 1.f)); };
	// greedy word wrap into at most MaxLines; the last kept line gets an ellipsis when the text runs on
	auto Wrap = [&](const FString& Str, float Px, float Room, int32 MaxLines, TArray<FString>& Out)
	{
		Out.Reset();
		TArray<FString> Words;
		Str.ParseIntoArrayWS(Words);
		FString Line;
		for (const FString& Wo : Words)
		{
			const FString Try = Line.IsEmpty() ? Wo : Line + TEXT(" ") + Wo;
			if (!Line.IsEmpty() && TxtWidth(Try, Px, false) > Room) { Out.Add(Line); Line = Wo; }
			else Line = Try;
		}
		if (!Line.IsEmpty()) Out.Add(Line);
		if (Out.Num() > MaxLines) { Out.SetNum(MaxLines); Out.Last() += TEXT("..."); }
	};
	auto GoalLine = [&](const FTrialDef& T) -> FString
	{
		if (T.Curio == ECurio::Weavechain && T.Target != EUnit::None)
			return FString::Printf(TEXT("%s in %d drops"), *PrismData::Unit(T.Target).Name, T.Par);
		if (T.Curio == ECurio::PylonRelay)
			return FString::Printf(TEXT("Every lane in %d:%02d"), T.WinValue / 60, T.WinValue % 60);
		switch (T.Win)
		{
		case ETrialWin::Waves:    return FString::Printf(TEXT("Hold %d waves"), T.WinValue);
		case ETrialWin::Timer:    return FString::Printf(TEXT("Hold %d:%02d"), T.WinValue / 60, T.WinValue % 60);
		case ETrialWin::Fusions:  return FString::Printf(TEXT("%d fusions"), T.WinValue);
		case ETrialWin::BossDown: return FString::Printf(TEXT("%d waves, then a giant"), T.WinValue);
		default:                  return FString(TEXT("Keep the gate"));
		}
	};
	Txt(TabSub[Cur], Cx, Y + 68 * s, Fit(TabSub[Cur], 12 * s, W - 120 * s, false), Dim, 1);

	// tab pills: the active page reads lit, the rest stay quiet glass
	for (int32 t = 0; t < 4; ++t)
	{
		const FBox2D Tb = D->ModesTabRect(t);
		const float Bx = float(Tb.Min.X), By = float(Tb.Min.Y), Bw = float(Tb.GetSize().X), Bh = float(Tb.GetSize().Y);
		const bool bOn = t == Cur, bHot = !bOn && !D->bAutomated && Tb.IsInside(D->Mouse);
		const FLinearColor C = TabC[t];
		if (bOn || bHot) Halo(Canvas, Bx, By, Bw, Bh, Bh * 0.5f, 10 * s, WithA(C, bOn ? 0.35f : 0.25f));
		Glass(Bx, By, Bw, Bh, Bh * 0.5f, s, bOn ? GoldHi : WithA(C, bHot ? 0.85f : 0.5f), WithA(C, 0.2f), WithA(C, bOn ? 0.42f : (bHot ? 0.22f : 0.1f)), false);
		Txt(TabName[t], Bx + Bw * 0.5f, By + Bh * 0.5f, 14 * s, bOn ? FLinearColor::White : Lit(C, 1.1f), 1, true);
	}

	float Kw = 0.f;
	const TCHAR* Keys[10] = { TEXT("1"), TEXT("2"), TEXT("3"), TEXT("4"), TEXT("5"), TEXT("6"), TEXT("7"), TEXT("8"), TEXT("9"), TEXT("0") };
	const FString Hint = TEXT("Tab / Q / E switch pages;  1-9 pick;  click outside, Esc or J to close");
	TArray<FString> Lines;

	if (D->ModesTab == EModesTab::Vigil)
	{
		const float Y0 = Y + 128 * s, Bh = 212 * s;
		// left: how the Vigil runs
		{
			const float Bx = X + 28 * s, Bw = Cx + 40 * s - Bx;
			Glass(Bx, Y0, Bw, Bh, 14 * s, s, WithA(Acc, 0.5f), WithA(Acc, 0.15f), WithA(Acc, 0.07f), false);
			Txt(TEXT("How the watch runs"), Bx + 18 * s, Y0 + 22 * s, 15 * s, Lit(Acc, 1.15f), 0, true);
			const FString Rules[5] = {
				TEXT("Each watch is five waves; every third watch ends with a giant."),
				FString::Printf(TEXT("Between watches comes a Respite: re-pick up to two cards and mend one spent pylon for %d Glow."), APrismDirector::MendCost),
				TEXT("Glow carries over, and each held watch adds a bonus of 75 Glow per watch number."),
				TEXT("There is no last wave - the Vigil ends only when the keep falls.") ,
				TEXT("Your deepest watch and the Facets it earned are kept between runs.") };
			float Ly = Y0 + 48 * s;
			for (const FString& R : Rules)
			{
				Wrap(R, 12 * s, Bw - 46 * s, 2, Lines);
				Gem(Canvas, Bx + 22 * s, Ly, 3.5f * s, WithA(Acc, 0.9f));
				for (const FString& L : Lines) { Txt(L, Bx + 32 * s, Ly, 12 * s, Ink, 0); Ly += 16 * s; }
				Ly += 5 * s;
			}
		}
		// right: the record and what the next watches pay
		{
			const float Bx = Cx + 56 * s, Bw = X + W - 28 * s - Bx;
			Glass(Bx, Y0, Bw, Bh, 14 * s, s, WithA(FacetC, 0.5f), WithA(FacetC, 0.15f), WithA(FacetC, 0.07f), false);
			const float Mx = Bx + Bw * 0.5f;
			Txt(TEXT("Deepest watch"), Mx, Y0 + 24 * s, 13 * s, Dim, 1, true);
			const FString Best = D->SurvBest > 0 ? FString::Printf(TEXT("Watch %d"), D->SurvBest) : FString(TEXT("none yet"));
			TxtGlow(Best, Mx, Y0 + 58 * s, Fit(Best, 30 * s, Bw - 30 * s, true), FLinearColor(1.f, 0.95f, 0.88f), Acc, 4 * s, 1);
			FadeLine(Canvas, Bx + 20 * s, Bx + Bw - 20 * s, Y0 + 88 * s, 1.f, WithA(Acc, 0.5f));
			Txt(TEXT("Facets for new ground"), Mx, Y0 + 108 * s, 13 * s, Dim, 1, true);
			const int32 Np = D->SurvPaid;
			const FString L1 = FString::Printf(TEXT("Watch %d:  +%d"), Np + 1, APrismDirector::VigilFacetsFor(Np, Np + 1));
			const FString L2 = FString::Printf(TEXT("Watches %d-%d:  +%d"), Np + 1, Np + 3, APrismDirector::VigilFacetsFor(Np, Np + 3));
			Gem(Canvas, Bx + 30 * s, Y0 + 136 * s, 6 * s, FacetC);
			Txt(L1, Bx + 44 * s, Y0 + 136 * s, Fit(L1, 14 * s, Bw - 60 * s, true), Lit(FacetC, 1.15f), 0, true);
			Gem(Canvas, Bx + 30 * s, Y0 + 164 * s, 6 * s, FacetC);
			Txt(L2, Bx + 44 * s, Y0 + 164 * s, Fit(L2, 14 * s, Bw - 60 * s, true), Lit(FacetC, 1.15f), 0, true);
			Txt(TEXT("only watches past your best pay"), Mx, Y0 + 192 * s, Fit(TEXT("only watches past your best pay"), 11 * s, Bw - 24 * s, false), WithA(Dim, 0.85f), 1);
		}
		// the big start pill
		{
			const FBox2D Sb = D->ModesVigilStartRect();
			const float Bx = float(Sb.Min.X), By = float(Sb.Min.Y), Bw = float(Sb.GetSize().X), Bh2 = float(Sb.GetSize().Y);
			const bool bHot = !D->bAutomated && Sb.IsInside(D->Mouse);
			Halo(Canvas, Bx, By, Bw, Bh2, Bh2 * 0.5f, (bHot ? 14 : 9) * s, WithA(Acc, bHot ? 0.45f : 0.25f));
			Glass(Bx, By, Bw, Bh2, Bh2 * 0.5f, s, bHot ? GoldHi : RimTop, bHot ? WithA(Gold, 0.7f) : RimBot, WithA(Acc, bHot ? 0.55f : 0.35f), false);
			const float Gy = By + Bh2 * 0.5f;
			Gem(Canvas, Bx + Bh2 * 0.5f + 4 * s, Gy, 9 * s, Acc);
			Txt(TEXT("Begin the Vigil"), Bx + Bw * 0.5f, Gy, 18 * s, bHot ? FLinearColor::White : Lit(Acc, 1.2f), 1, true);
			KeyCap(Bx + Bw - 30 * s, Gy, TEXT("Y"), s, Kw);
		}
	}
	else
	{
		TArray<int32> Items;
		D->ModesItems(Items);
		const int32 NC = D->ModesCols(), Vis = D->ModesRowsVisible();
		const TArray<FTrialDef>& Tr = PrismData::Trials();
		const TArray<FPuzzleDef>& Pz = PrismData::Puzzles();
		int32 HotItem = -1;
		for (int32 k = 0; k < NC * Vis; ++k)
		{
			const int32 Ii = D->ModesScroll * NC + k;
			if (!Items.IsValidIndex(Ii)) break;
			const int32 Idx = Items[Ii];
			const FBox2D Rb = D->ModesTileRect(k);
			const float Rx = float(Rb.Min.X), Ry = float(Rb.Min.Y), Rw = float(Rb.GetSize().X), Rh = float(Rb.GetSize().Y), Mx = Rx + Rw * 0.5f;
			const bool bRiddle = D->ModesTab == EModesTab::Riddles;
			const FTrialDef* T = (!bRiddle && Tr.IsValidIndex(Idx)) ? &Tr[Idx] : nullptr;
			const FPuzzleDef* Q = (bRiddle && Pz.IsValidIndex(Idx)) ? &Pz[Idx] : nullptr;
			if (!T && !Q) continue;
			const bool bOpen = Q || D->TrialOpen(Idx);
			const bool bDone = T && D->TrialsDone.Contains(T->Id);
			const bool bHot = !D->bAutomated && Rb.IsInside(D->Mouse);
			if (bHot) HotItem = Idx;
			const FLinearColor Base = Q ? Q->Tint : T->Tint;
			const FLinearColor C = bOpen ? Base : FLinearColor(0.35f, 0.37f, 0.42f);
			if (bHot && bOpen) Halo(Canvas, Rx, Ry, Rw, Rh, 12 * s, 8 * s, WithA(C, 0.3f));
			Glass(Rx, Ry, Rw, Rh, 12 * s, s,
				(bHot && bOpen) ? WithA(Lit(C, 1.2f), 0.95f) : WithA(C, bOpen ? 0.55f : 0.3f),
				WithA(C, 0.15f), WithA(C, (bHot && bOpen) ? 0.2f : (bOpen ? 0.09f : 0.04f)), false);
			if (k < 10) KeyCap(Rx + 8 * s, Ry + 16 * s, Keys[k], s, Kw);
			// top-right: a gold gem once cleared, else the first-clear Facet reward
			if (bDone) Gem(Canvas, Rx + Rw - 14 * s, Ry + 16 * s, 6 * s, GoldHi);
			else if (T)
			{
				const FString Rw2 = FString::Printf(TEXT("+%d"), T->FacetsFirst);
				Txt(Rw2, Rx + Rw - 22 * s, Ry + 16 * s, 11 * s, WithA(Lit(FacetC, 1.1f), bOpen ? 0.95f : 0.5f), 2, true);
				Gem(Canvas, Rx + Rw - 14 * s, Ry + 16 * s, 4.5f * s, WithA(FacetC, bOpen ? 1.f : 0.5f));
			}
			const FString Name = Q ? Q->Name : T->Name;
			const FLinearColor NameC = bOpen ? (bHot ? FLinearColor::White : Lit(C, 1.2f)) : WithA(Dim, 0.6f);
			// the board's own tint as a thin swatch along the tile's foot
			const FLinearColor Sw = T ? PrismData::Board(T->Board).Tint : Base;
			RRect(Canvas, Rx + 12 * s, Ry + Rh - 9 * s, Rw - 24 * s, 3 * s, 1.5f * s, WithA(Sw, bOpen ? 0.8f : 0.3f), WithA(Lit(Sw, 0.7f), bOpen ? 0.8f : 0.3f));
			if (D->ModesTab == EModesTab::Trials)
			{
				Txt(Name, Mx, Ry + 44 * s, Fit(Name, 14 * s, Rw - 16 * s, true), NameC, 1, true);
				const FString Bn = PrismData::Board(T->Board).Name;
				Txt(Bn, Mx, Ry + 64 * s, Fit(Bn, 10.5f * s, Rw - 16 * s, false), WithA(Lit(Sw, 1.1f), bOpen ? 0.9f : 0.45f), 1);
				if (!bOpen)
				{
					Padlock(Canvas, Mx - 34 * s, Ry + 88 * s, 7 * s, FLinearColor(1.f, 0.82f, 0.35f));
					Txt(TEXT("Clear 6 first"), Mx + 6 * s, Ry + 88 * s, Fit(TEXT("Clear 6 first"), 10.5f * s, Rw - 56 * s, true), WithA(Dim, 0.8f), 1, true);
				}
				else
				{
					const FString G = GoalLine(*T);
					Txt(G, Mx, Ry + 88 * s, Fit(G, 11 * s, Rw - 16 * s, true), Ink, 1, true);
				}
			}
			else if (Q)
			{
				// Riddles: wide short tiles - a crest on the left, then name, goal and the wrapped blurb
				const float Dx = Rx + 44 * s, Dy = Ry + Rh * 0.5f + 6 * s, Tx = Rx + 74 * s, Room = Rw - 84 * s;
				Disc(Canvas, Dx, Dy, 26 * s, WithA(C, 0.3f), WithA(C, 0.f), false);
				Disc(Canvas, Dx, Dy, 16 * s, WithA(Lit(C, 1.1f), 0.9f), WithA(Lit(C, 0.5f), 0.9f));
				Gem(Canvas, Dx, Dy, 7 * s, WithA(FLinearColor::White, 0.85f));
				Txt(Name, Tx, Ry + 22 * s, Fit(Name, 15 * s, Room - 30 * s, true), NameC, 0, true);
				const FString G = PrismData::Board(Q->Board).Name + TEXT(" - Goal: ") + Q->Goal;
				Txt(G, Tx, Ry + 42 * s, Fit(G, 10.5f * s, Room, true), WithA(Lit(C, 1.1f), 0.9f), 0, true);
				Wrap(Q->Blurb, 11 * s, Room, 3, Lines);
				float Ly = Ry + 62 * s;
				for (const FString& L : Lines) { Txt(L, Tx, Ly, 11 * s, Ink, 0); Ly += 14.5f * s; }
			}
			else
			{
				// Curios: tall tiles with a crest, the goal and the wrapped blurb
				Disc(Canvas, Mx, Ry + 62 * s, 30 * s, WithA(C, 0.3f), WithA(C, 0.f), false);
				Disc(Canvas, Mx, Ry + 62 * s, 18 * s, WithA(Lit(C, 1.1f), 0.9f), WithA(Lit(C, 0.5f), 0.9f));
				Gem(Canvas, Mx, Ry + 62 * s, 8 * s, WithA(FLinearColor::White, 0.85f));
				Txt(Name, Mx, Ry + 102 * s, Fit(Name, 15 * s, Rw - 16 * s, true), NameC, 1, true);
				const FString G = Q ? FString::Printf(TEXT("Goal: %s"), *Q->Goal) : (PrismData::Board(T->Board).Name + TEXT(" - ") + GoalLine(*T));
				Txt(G, Mx, Ry + 122 * s, Fit(G, 10.5f * s, Rw - 16 * s, true), WithA(Lit(C, 1.1f), 0.9f), 1, true);
				FadeLine(Canvas, Rx + 16 * s, Rx + Rw - 16 * s, Ry + 136 * s, 1.f, WithA(C, 0.4f));
				Wrap(Q ? Q->Blurb : T->Blurb, 11 * s, Rw - 22 * s, 6, Lines);
				float Ly = Ry + 152 * s;
				for (const FString& L : Lines) { Txt(L, Mx, Ly, 11 * s, Ink, 1); Ly += 14.5f * s; }
			}
		}
		// the Trials grid is too tight for blurbs: the hovered one reads in a strip under it
		if (D->ModesTab == EModesTab::Trials)
		{
			const float Sy = Y + H - 48 * s;
			const FString Strip = Tr.IsValidIndex(HotItem) ? (Tr[HotItem].Name + TEXT(":  ") + Tr[HotItem].Blurb)
				: FString(TEXT("Hover a trial to read it.  Prismfall opens after six other clears."));
			Txt(Strip, Cx, Sy, Fit(Strip, 12 * s, W - 70 * s, false), Tr.IsValidIndex(HotItem) ? Ink : Dim, 1);
		}
		// a styled thumb, only when the page holds more rows than it shows
		const int32 MaxS = D->ModesMaxScroll();
		if (MaxS > 0)
		{
			const FBox2D Tk = D->ModesScrollTrackRect();
			const float Tx = float(Tk.Min.X), Ty = float(Tk.Min.Y), Tw = float(Tk.GetSize().X), Th = float(Tk.GetSize().Y);
			RRect(Canvas, Tx, Ty, Tw, Th, Tw * 0.5f, FLinearColor(0.02f, 0.03f, 0.07f, 0.6f), FLinearColor(0.01f, 0.02f, 0.05f, 0.6f));
			Stroke(Canvas, Tx, Ty, Tw, Th, Tw * 0.5f, 1.f, WithA(Acc, 0.35f), WithA(Acc, 0.12f));
			const float Kh = FMath::Max(Th * float(Vis) / float(Vis + MaxS), 18 * s);
			const float Ky = Ty + (Th - Kh) * float(FMath::Clamp(D->ModesScroll, 0, MaxS)) / float(MaxS);
			RRect(Canvas, Tx + 1 * s, Ky + 1 * s, Tw - 2 * s, Kh - 2 * s, Tw * 0.5f - 1 * s, WithA(Lit(Acc, 1.2f), 0.95f), WithA(Acc, 0.8f));
		}
	}

	const float Tw2 = TxtWidth(Hint, 11 * s);
	KeyCap(Cx - (Tw2 + 40 * s) * 0.5f, Y + H - 18 * s, TEXT("Esc"), s, Kw);
	Txt(Hint, Cx - (Tw2 + 40 * s) * 0.5f + Kw + 8 * s, Y + H - 18 * s, 11 * s, Dim, 0);
}

// ---------------------------------------------------------------- campaign

void APrismHUD::DrawItems(APrismDirector* D, float s)
{
	// one small glass button per owned item: icon, key, charges left; gold halo while armed
	const FLinearColor ItemC[PrismData::NumItems] = { FLinearColor(1.f, 0.56f, 0.36f), Green, Cyan };
	const FLinearColor Gray(0.42f, 0.44f, 0.5f);
	const TCHAR* Keys[PrismData::NumItems] = { TEXT("Z"), TEXT("X"), TEXT("U") };
	for (int32 k = 0; k < PrismData::NumItems; ++k)
	{
		if (!D->ItemShown(k)) continue;
		const FBox2D B = D->ItemRect(k);
		const float X = float(B.Min.X), Y = float(B.Min.Y), W = float(B.GetSize().X), H = float(B.GetSize().Y), My = Y + H * 0.5f;
		const int32 Left = D->ItemCharges[k];
		const bool bArmed = D->ArmedItem == k;
		const bool bHot = !bArmed && !D->bAutomated && B.IsInside(D->Mouse);
		const FLinearColor C = Left > 0 ? ItemC[k] : Gray;
		if (bArmed)
		{
			const float Pulse = 0.5f + 0.5f * FMath::Sin(Now * 6.f);
			Halo(Canvas, X, Y, W, H, 10 * s, (8 + 4 * Pulse) * s, WithA(Gold, 0.45f + 0.25f * Pulse));
		}
		else if (bHot) Halo(Canvas, X, Y, W, H, 10 * s, 7 * s, WithA(Cyan, 0.3f));
		Glass(X, Y, W, H, 10 * s, s, WithA(bArmed ? GoldHi : C, 0.75f), WithA(C, 0.2f), WithA(C, bArmed ? 0.3f : 0.12f), false);
		Disc(Canvas, X + 20 * s, My, 13 * s, WithA(Lit(C, 1.1f), 0.9f), WithA(Lit(C, 0.5f), 0.9f));
		Gem(Canvas, X + 20 * s, My, 6.5f * s, Lit(C, 1.3f));
		Txt(PrismData::ItemShort(k), X + 39 * s, My - 9 * s, (k == 2 ? 9.5f : 11.f) * s, Left > 0 ? Lit(C, 1.25f) : Lit(Gray, 1.4f), 0, true);
		Txt(FString::Printf(TEXT("x%d"), Left), X + 39 * s, My + 9 * s, 12 * s, Left > 0 ? FLinearColor::White : Lit(Gray, 1.3f), 0, true);
		float Kw = 0.f;
		KeyCap(X + W - 22 * s, My + 9 * s, Keys[k], s, Kw);
	}
}

void APrismHUD::DrawShop(APrismDirector* D, float s)
{
	const float Wd = Canvas->ClipX, Ht = Canvas->ClipY;
	VRect(Canvas, 0, 0, Wd, Ht, FLinearColor(0.f, 0.01f, 0.03f, 0.55f), FLinearColor(0.f, 0.01f, 0.03f, 0.78f));
	const FBox2D P = D->ShopPanelRect();
	const float X = float(P.Min.X), Y = float(P.Min.Y), W = float(P.GetSize().X), H = float(P.GetSize().Y), Cx = X + W * 0.5f;
	const FLinearColor FacetC(0.62f, 0.85f, 1.f);
	Glass(X, Y, W, H, 22 * s, s, WithA(Lit(FacetC, 1.1f), 0.85f), WithA(FacetC, 0.25f), WithA(FacetC, 0.10f));
	Ornate(Canvas, X, Y, W, H, s, WithA(Gold, 0.95f), Now);
	Twinkle(Canvas, Cx, Y, 22 * s * (0.85f + 0.15f * FMath::Sin(Now * 3.f)), WithA(GoldHi, 0.95f));
	TxtGlow(TEXT("Facet Shop"), Cx, Y + 40 * s, 32 * s, FLinearColor(0.92f, 0.97f, 1.f), FacetC, 5 * s, 1);
	Gem(Canvas, X + 44 * s, Y + 40 * s, 8 * s, FacetC);
	Txt(FString::Printf(TEXT("%d Facets"), D->Facets), X + 58 * s, Y + 40 * s, 14 * s, Lit(FacetC, 1.15f), 0, true);
	FadeLine(Canvas, X + 40 * s, X + W - 40 * s, Y + 66 * s, 1.2f * s, WithA(FacetC, 0.6f));

	// one row per item: key, icon, name + rank pips, effect, charges; cost pill and buy button on the right
	const FLinearColor ItemC[PrismData::NumItems] = { FLinearColor(1.f, 0.56f, 0.36f), Green, Cyan };
	const FLinearColor Gray(0.42f, 0.44f, 0.5f);
	const TCHAR* Keys[PrismData::NumItems] = { TEXT("1"), TEXT("2"), TEXT("3") };
	for (int32 k = 0; k < PrismData::NumItems; ++k)
	{
		const int32 Rank = FMath::Clamp(D->ItemRanks[k], 0, PrismData::ItemMaxRank);
		const int32 Cost = PrismData::ShopCost(Rank);
		const bool bMax = Cost < 0, bCan = !bMax && D->Facets >= Cost;
		const FBox2D Bb = D->ShopBuyRect(k);
		const float Rx = X + 24 * s, Rw = W - 48 * s, Rh = 64 * s, Ry = float(Bb.GetCenter().Y) - Rh * 0.5f, My = Ry + Rh * 0.5f;
		const FLinearColor C = bCan ? ItemC[k] : Gray;
		Glass(Rx, Ry, Rw, Rh, 14 * s, s, WithA(C, bCan ? 0.6f : 0.4f), WithA(C, 0.15f), WithA(C, bCan ? 0.12f : 0.06f), false);
		float Kw = 0.f;
		KeyCap(Rx + 18 * s, My, Keys[k], s, Kw);
		Disc(Canvas, Rx + 62 * s, My, 18 * s, WithA(Lit(C, 1.1f), 0.9f), WithA(Lit(C, 0.5f), 0.9f));
		Gem(Canvas, Rx + 62 * s, My, 9 * s, Lit(C, 1.3f));
		const float Tx = Rx + 94 * s;
		const FString Name = PrismData::ItemName(k);
		Txt(Name, Tx, My - 17 * s, 18 * s, bCan ? Lit(C, 1.2f) : (bMax ? Lit(ItemC[k], 0.9f) : Lit(Gray, 1.4f)), 0, true);
		const float Nw = TxtWidth(Name, 18 * s, true);
		LevelBars(Canvas, Tx + Nw + 20 * s, My - 10 * s, 5 * s, 3 * s, Rank - 1, Lit(ItemC[k], 1.2f), WithA(FLinearColor::White, 0.14f));
		Txt(FString::Printf(TEXT("rank %d/%d"), Rank, PrismData::ItemMaxRank), Tx + Nw + 36 * s, My - 16 * s, 11 * s, Dim, 0);
		Txt(PrismData::ItemEffect(k), Tx, My + 2 * s, 11.5f * s, bCan || bMax ? Ink : Dim, 0);
		Txt(Rank > 0 ? FString::Printf(TEXT("Every run starts with %d charge%s"), Rank, Rank == 1 ? TEXT("") : TEXT("s"))
			: FString(TEXT("Not owned yet")), Tx, My + 19 * s, 10.5f * s, Dim, 0);

		// cost pill, then the buy button
		const float Bx = float(Bb.Min.X), By = float(Bb.Min.Y), Bw = float(Bb.GetSize().X), Bh = float(Bb.GetSize().Y);
		if (!bMax)
		{
			const FString Cs = FString::FromInt(Cost);
			const float Pw = 72 * s, Px = Bx - Pw - 10 * s;
			RRect(Canvas, Px, My - 13 * s, Pw, 26 * s, 13 * s, WithA(FLinearColor::Black, 0.35f), WithA(FLinearColor::Black, 0.25f));
			Stroke(Canvas, Px, My - 13 * s, Pw, 26 * s, 13 * s, 1.f, WithA(bCan ? FacetC : Gray, 0.6f), WithA(bCan ? FacetC : Gray, 0.2f));
			const float Cw = TxtWidth(Cs, 14 * s, true);
			Gem(Canvas, Px + (Pw - Cw - 14 * s) * 0.5f + 4 * s, My, 6 * s, bCan ? FacetC : Gray);
			Txt(Cs, Px + (Pw - Cw - 14 * s) * 0.5f + 14 * s, My, 14 * s, bCan ? FLinearColor::White : Lit(Gray, 1.3f), 0, true);
		}
		const bool bHot = bCan && !D->bAutomated && Bb.IsInside(D->Mouse);
		if (bHot) Halo(Canvas, Bx, By, Bw, Bh, Bh * 0.5f, 10 * s, WithA(GoldHi, 0.35f));
		const FLinearColor BtnC = bCan ? Gold : Gray;
		Glass(Bx, By, Bw, Bh, Bh * 0.5f, s, bHot ? GoldHi : WithA(BtnC, 0.8f), WithA(BtnC, 0.25f), WithA(BtnC, bHot ? 0.4f : (bCan ? 0.24f : 0.1f)), false);
		Txt(bMax ? FString(TEXT("Maxed")) : (bCan ? FString(TEXT("Buy")) : FString(TEXT("Need more"))), Bx + Bw * 0.5f, My, 13 * s,
			bCan ? (bHot ? FLinearColor::White : GoldHi) : Lit(Gray, 1.4f), 1, true);
	}
	// Phase 4: one-time recipe gates (rows 4 to 6): buying one opens its recipes for good
	{
		static const TCHAR* GateNames[APrismDirector::GateItems] = { TEXT("Ordered slag pair"), TEXT("Triad lattice"), TEXT("Counter weave") };
		static const TCHAR* GateFx[APrismDirector::GateItems] = { TEXT("Opens the Slagcairn and Quarrystone recipes"), TEXT("Opens the six triad fusions"),
			TEXT("Opens the six Tethervine and Tremor Stake fusions") };
		static const TCHAR* GateKeys[APrismDirector::GateItems] = { TEXT("4"), TEXT("5"), TEXT("6") };
		const FLinearColor GateC[APrismDirector::GateItems] = { FLinearColor(1.f, 0.7f, 0.4f), FLinearColor(0.8f, 0.6f, 1.f), FLinearColor(0.5f, 0.95f, 0.6f) };
		for (int32 g = 0; g < APrismDirector::GateItems; ++g)
		{
			const int32 Cost = APrismDirector::GateItemCost(g);
			const bool bOwned = D->GateItemOwned(g), bCan = !bOwned && D->Facets >= Cost;
			const FBox2D Bb = D->ShopBuyRect(PrismData::NumItems + g);
			const float Rx = X + 24 * s, Rw = W - 48 * s, Rh = 64 * s, Ry = float(Bb.GetCenter().Y) - Rh * 0.5f, My = Ry + Rh * 0.5f;
			const FLinearColor C = bCan || bOwned ? GateC[g] : Gray;
			Glass(Rx, Ry, Rw, Rh, 14 * s, s, WithA(C, bCan ? 0.6f : 0.4f), WithA(C, 0.15f), WithA(C, bCan ? 0.12f : 0.06f), false);
			float Kw = 0.f;
			KeyCap(Rx + 18 * s, My, GateKeys[g], s, Kw);
			Disc(Canvas, Rx + 62 * s, My, 18 * s, WithA(Lit(C, 1.1f), 0.9f), WithA(Lit(C, 0.5f), 0.9f));
			Gem(Canvas, Rx + 62 * s, My, 9 * s, Lit(C, 1.3f));
			const float Tx = Rx + 94 * s;
			Txt(GateNames[g], Tx, My - 17 * s, 18 * s, bCan ? Lit(C, 1.2f) : (bOwned ? Lit(GateC[g], 0.9f) : Lit(Gray, 1.4f)), 0, true);
			Txt(GateFx[g], Tx, My + 2 * s, 11.5f * s, bCan || bOwned ? Ink : Dim, 0);
			Txt(bOwned ? FString(TEXT("Recipes open in every run")) : FString(TEXT("One-time unlock")), Tx, My + 19 * s, 10.5f * s, Dim, 0);
			const float Bx = float(Bb.Min.X), By = float(Bb.Min.Y), Bw = float(Bb.GetSize().X), Bh = float(Bb.GetSize().Y);
			if (!bOwned)
			{
				const FString Cs = FString::FromInt(Cost);
				const float Pw = 72 * s, Px = Bx - Pw - 10 * s;
				RRect(Canvas, Px, My - 13 * s, Pw, 26 * s, 13 * s, WithA(FLinearColor::Black, 0.35f), WithA(FLinearColor::Black, 0.25f));
				Stroke(Canvas, Px, My - 13 * s, Pw, 26 * s, 13 * s, 1.f, WithA(bCan ? FacetC : Gray, 0.6f), WithA(bCan ? FacetC : Gray, 0.2f));
				const float Cw = TxtWidth(Cs, 14 * s, true);
				Gem(Canvas, Px + (Pw - Cw - 14 * s) * 0.5f + 4 * s, My, 6 * s, bCan ? FacetC : Gray);
				Txt(Cs, Px + (Pw - Cw - 14 * s) * 0.5f + 14 * s, My, 14 * s, bCan ? FLinearColor::White : Lit(Gray, 1.3f), 0, true);
			}
			const bool bHot = bCan && !D->bAutomated && Bb.IsInside(D->Mouse);
			if (bHot) Halo(Canvas, Bx, By, Bw, Bh, Bh * 0.5f, 10 * s, WithA(GoldHi, 0.35f));
			const FLinearColor BtnC = bCan ? Gold : Gray;
			Glass(Bx, By, Bw, Bh, Bh * 0.5f, s, bHot ? GoldHi : WithA(BtnC, 0.8f), WithA(BtnC, 0.25f), WithA(BtnC, bHot ? 0.4f : (bCan ? 0.24f : 0.1f)), false);
			Txt(bOwned ? FString(TEXT("Owned")) : (bCan ? FString(TEXT("Buy")) : FString(TEXT("Need more"))), Bx + Bw * 0.5f, My, 13 * s,
				bCan ? (bHot ? FLinearColor::White : GoldHi) : Lit(Gray, 1.4f), 1, true);
		}
	}
	Txt(D->FacetPayLine(), Cx, Y + H - 42 * s, 10.5f * s, Dim, 1);
	float Kw = 0.f;
	const FString CloseTxt = TEXT("1 - 6 buy  -  click outside, Esc or K to close");
	const float Tw = TxtWidth(CloseTxt, 11 * s);
	KeyCap(Cx - (Tw + 40 * s) * 0.5f, Y + H - 18 * s, TEXT("Esc"), s, Kw);
	Txt(CloseTxt, Cx - (Tw + 40 * s) * 0.5f + Kw + 8 * s, Y + H - 18 * s, 11 * s, Dim, 0);
}

void APrismHUD::DrawGeode(APrismDirector* D, float s)
{
	const float Wd = Canvas->ClipX, Ht = Canvas->ClipY;
	VRect(Canvas, 0, 0, Wd, Ht, FLinearColor(0.f, 0.01f, 0.03f, 0.55f), FLinearColor(0.f, 0.01f, 0.03f, 0.78f));
	const FBox2D P = D->CampaignPanelRect();
	const float X = float(P.Min.X), Y = float(P.Min.Y), W = float(P.GetSize().X), H = float(P.GetSize().Y), Cx = X + W * 0.5f;
	const FLinearColor GeoC(0.72f, 0.55f, 1.f);
	const FLinearColor Gray(0.42f, 0.44f, 0.5f);
	const FGeode& G = D->Geode;
	auto Fit = [&](const FString& Str, float Px, float Room, bool bBold) { return FMath::Min(Px, Px * Room / FMath::Max(TxtWidth(Str, Px, bBold), 1.f)); };
	Glass(X, Y, W, H, 22 * s, s, WithA(Lit(GeoC, 1.1f), 0.85f), WithA(GeoC, 0.25f), WithA(GeoC, 0.10f));
	Ornate(Canvas, X, Y, W, H, s, WithA(Gold, 0.95f), Now);
	Twinkle(Canvas, Cx, Y, 22 * s * (0.85f + 0.15f * FMath::Sin(Now * 3.f)), WithA(GoldHi, 0.95f));
	TxtGlow(TEXT("The Geode"), Cx, Y + 36 * s, 30 * s, FLinearColor(0.95f, 0.92f, 1.f), GeoC, 5 * s, 1);
	const FLinearColor FacetC(0.62f, 0.85f, 1.f);
	Gem(Canvas, X + 44 * s, Y + 36 * s, 8 * s, FacetC);
	Txt(FString::Printf(TEXT("%d Facets"), D->Facets), X + 58 * s, Y + 36 * s, 14 * s, Lit(FacetC, 1.15f), 0, true);
	int32 Owned = 0;
	for (int32 h = 0; h < PrismData::GeodeHues; ++h) Owned += PrismData::GeodeHueOwned(G, h) ? 1 : 0;
	Txt(FString::Printf(TEXT("Hues harvested %d/%d"), Owned, PrismData::GeodeHues), X + W - 40 * s, Y + 36 * s, 13 * s, Lit(GeoC, 1.2f), 2, true);
	FadeLine(Canvas, X + 40 * s, X + W - 40 * s, Y + 60 * s, 1.2f * s, WithA(GeoC, 0.6f));

	// resonance links in the gaps between orthogonal neighbours of the same hue
	for (int32 i = 0; i < PrismData::GeodeSockets; ++i)
	{
		const int32 Hh = G.S[i].Hue;
		if (Hh < 0) continue;
		const FBox2D A = D->GeodeSocketRect(i);
		const FLinearColor Lc = PrismData::GeodeHueColor(Hh);
		const float Pulse = 0.55f + 0.25f * FMath::Sin(Now * 2.5f + i);
		if (i % 3 < 2 && G.S[i + 1].Hue == Hh)
		{
			const FBox2D B = D->GeodeSocketRect(i + 1);
			const float My = float(A.GetCenter().Y), X0 = float(A.Max.X) - 6 * s, X1 = float(B.Min.X) + 6 * s;
			Seg(Canvas, FVector2D(X0, My), FVector2D(X1, My), 3 * s, WithA(Lit(Lc, 1.2f), Pulse), WithA(Lit(Lc, 1.2f), Pulse));
			Gem(Canvas, (X0 + X1) * 0.5f, My, 5 * s, Lit(Lc, 1.2f));
		}
		if (i + 3 < PrismData::GeodeSockets && G.S[i + 3].Hue == Hh)
		{
			const FBox2D B = D->GeodeSocketRect(i + 3);
			const float Mx = float(A.GetCenter().X), Y0 = float(A.Max.Y) - 4 * s, Y1 = float(B.Min.Y) + 4 * s;
			Seg(Canvas, FVector2D(Mx, Y0), FVector2D(Mx, Y1), 3 * s, WithA(Lit(Lc, 1.2f), Pulse), WithA(Lit(Lc, 1.2f), Pulse));
			Gem(Canvas, Mx, (Y0 + Y1) * 0.5f, 5 * s, Lit(Lc, 1.2f));
		}
	}

	// six faceted hex sockets, each with a crystal that grows with its stage
	for (int32 i = 0; i < PrismData::GeodeSockets; ++i)
	{
		const FBox2D R = D->GeodeSocketRect(i);
		const float Hx = float(R.GetCenter().X), Hy = float(R.GetCenter().Y), A = 70 * s, B = 52 * s;
		const FGeodeSocket& So = G.S[i];
		const bool bEmpty = So.Hue < 0, bSel = D->GeodeSel == i;
		const FLinearColor C = bEmpty ? Gray : PrismData::GeodeHueColor(So.Hue);
		const bool bHot = !D->bAutomated && R.IsInside(D->Mouse);
		const FVector2D Ce(Hx, Hy);
		const FVector2D V[6] = { FVector2D(Hx - A, Hy), FVector2D(Hx - A * 0.5f, Hy - B), FVector2D(Hx + A * 0.5f, Hy - B),
			FVector2D(Hx + A, Hy), FVector2D(Hx + A * 0.5f, Hy + B), FVector2D(Hx - A * 0.5f, Hy + B) };
		if (bSel) Halo(Canvas, Hx - A, Hy - B, A * 2.f, B * 2.f, B, 12 * s, WithA(GoldHi, 0.28f + 0.1f * FMath::Sin(Now * 4.f)));
		// facets: each wedge a little lighter or darker so the hex reads as cut stone
		for (int32 k = 0; k < 6; ++k)
		{
			const float Shade = 0.22f + 0.07f * float((k + 1) % 3);
			const FLinearColor Ec = WithA(Lit(C, Shade), 0.92f), Ic = WithA(Lit(C, bEmpty ? 0.32f : 0.5f), 0.92f);
			Tri(Ce, V[k], V[(k + 1) % 6], Ic, Ec, Ec);
		}
		Flush(Canvas);
		const FLinearColor Rim = bSel ? GoldHi : (bHot ? WithA(Lit(C, 1.4f), 0.95f) : WithA(Lit(C, 1.1f), bEmpty ? 0.45f : 0.75f));
		for (int32 k = 0; k < 6; ++k) Seg(Canvas, V[k], V[(k + 1) % 6], (bSel ? 2.4f : 1.4f) * s, Rim, Rim, false);
		Flush(Canvas);
		float Kw = 0.f;
		KeyCap(float(R.Min.X) + 2 * s, float(R.Min.Y) + 11 * s, FString::FromInt(i + 1), s, Kw);
		if (bEmpty)
		{
			Txt(TEXT("Empty"), Hx, Hy - 4 * s, 13 * s, Lit(Gray, 1.4f), 1, true);
			Txt(TEXT("wins and new feats seed it"), Hx, Hy + 14 * s, Fit(TEXT("wins and new feats seed it"), 9.5f * s, A * 1.5f, false), WithA(Dim, 0.8f), 1);
			continue;
		}
		// the crystal: Nodule a pebble, then 3 / 5 / 7 shards of rising height
		const int32 St = PrismData::GeodeStage(So.GrowthMin);
		const float Base = Hy + 12 * s;
		if (St == 0)
		{
			Disc(Canvas, Hx, Base - 9 * s, 10 * s, WithA(Lit(C, 1.3f), 0.95f), WithA(Lit(C, 0.6f), 0.95f));
		}
		else
		{
			const int32 N = St == 1 ? 3 : (St == 2 ? 5 : 7);
			const float Hmax = (St == 1 ? 18.f : (St == 2 ? 30.f : 42.f)) * s;
			for (int32 k = 0; k < N; ++k)
			{
				const float Off = float(k) - float(N - 1) * 0.5f;
				const float Hk = Hmax * (1.f - 0.16f * FMath::Abs(Off)), Wk = 5.5f * s;
				const float Bx = Hx + Off * 8.5f * s;
				const FVector2D Tip(Bx + Off * 2.f * s, Base - Hk);
				Tri(FVector2D(Bx - Wk, Base), Tip, FVector2D(Bx, Base), WithA(Lit(C, 0.9f), 0.98f), WithA(Lit(C, 1.7f), 0.98f), WithA(Lit(C, 1.2f), 0.98f));
				Tri(Tip, FVector2D(Bx + Wk, Base), FVector2D(Bx, Base), WithA(Lit(C, 1.1f), 0.98f), WithA(Lit(C, 0.55f), 0.98f), WithA(Lit(C, 0.8f), 0.98f));
			}
			Flush(Canvas);
			if (St == 3) Twinkle(Canvas, Hx + 3 * s, Base - Hmax - 2 * s, 9 * s * (0.75f + 0.25f * FMath::Sin(Now * 3.5f + i)), WithA(FLinearColor::White, 0.9f));
		}
		const FString Lb = FString::Printf(TEXT("%s %s"), PrismData::GeodeHueName(So.Hue), PrismData::GeodeStageName(St));
		Txt(Lb, Hx, Base + 13 * s, Fit(Lb, 12 * s, A * 1.6f, true), Lit(C, 1.3f), 1, true);
		// growth bar toward Crown
		const float Bw = 64 * s, Bh = 4 * s, Bx0 = Hx - Bw * 0.5f, By0 = Base + 25 * s;
		RRect(Canvas, Bx0, By0, Bw, Bh, Bh * 0.5f, WithA(FLinearColor::Black, 0.5f), WithA(FLinearColor::Black, 0.4f));
		const float F = FMath::Clamp(float(So.GrowthMin) / float(PrismData::GeodeMaxGrowth), 0.f, 1.f);
		if (F > 0.f) RRect(Canvas, Bx0, By0, FMath::Max(Bw * F, Bh), Bh, Bh * 0.5f, Lit(C, 1.3f), Lit(C, 0.9f));
	}

	// bottom strip: the queue, the selected socket, the boon, the harvest pill
	FadeLine(Canvas, X + 40 * s, X + W - 40 * s, Y + 322 * s, 1.f * s, WithA(GeoC, 0.45f));
	{
		const float Qy = Y + 344 * s;
		Txt(TEXT("Queue"), X + 36 * s, Qy, 13 * s, Lit(GeoC, 1.2f), 0, true);
		float Qx = X + 36 * s + TxtWidth(TEXT("Queue"), 13 * s, true) + 22 * s;
		for (int32 q = 0; q < PrismData::GeodeQueueMax; ++q)
		{
			if (q < G.Queue.Num())
			{
				const FLinearColor Qc = PrismData::GeodeHueColor(G.Queue[q].Hue);
				Disc(Canvas, Qx, Qy, 10 * s, WithA(Lit(Qc, 1.2f), 0.95f), WithA(Lit(Qc, 0.55f), 0.95f));
				Gem(Canvas, Qx, Qy, 5 * s, Lit(Qc, 1.3f));
				if (q == 0) Ring(Canvas, Qx, Qy, 12 * s, 13.5f * s, WithA(GoldHi, 0.9f), WithA(GoldHi, 0.9f));
			}
			else Ring(Canvas, Qx, Qy, 9 * s, 10 * s, WithA(Gray, 0.6f), WithA(Gray, 0.6f));
			Qx += 28 * s;
		}
		const FString Qn = G.Queue.Num() > 0 ? FString::Printf(TEXT("%d/%d waiting  -  X swaps the ringed one into the selected socket"), G.Queue.Num(), PrismData::GeodeQueueMax)
			: FString(TEXT("Nodules wait here when every socket is full"));
		const float Room = X + W - 36 * s - (Qx + 2 * s);
		Txt(Qn, Qx + 2 * s, Qy, Fit(Qn, 11 * s, Room, false), Dim, 0);
	}
	const FBox2D Hb = D->GeodeHarvestRect();
	const float InfoRoom = float(Hb.Min.X) - 16 * s - (X + 36 * s);
	{
		const int32 Sel = FMath::Clamp(D->GeodeSel, 0, PrismData::GeodeSockets - 1);
		const FGeodeSocket& So = G.S[Sel];
		FString Info;
		FLinearColor Ic = Ink;
		if (So.Hue < 0) { Info = FString::Printf(TEXT("Socket %d is empty"), Sel + 1); Ic = Lit(Gray, 1.4f); }
		else
		{
			const int32 St = PrismData::GeodeStage(So.GrowthMin);
			const bool bRes = PrismData::GeodeResonant(G, Sel);
			Ic = Lit(PrismData::GeodeHueColor(So.Hue), 1.25f);
			if (St >= 3) Info = FString::Printf(TEXT("Socket %d: %s Crown, ready to harvest"), Sel + 1, PrismData::GeodeHueName(So.Hue));
			else
			{
				const int32 Need = PrismData::GeodeStageStart(St + 1) - So.GrowthMin;
				const int32 Mins = bRes ? (Need * 4 + 4) / 5 : Need;
				Info = FString::Printf(TEXT("Socket %d: %s %s  -  %s in %dh %02dm"), Sel + 1, PrismData::GeodeHueName(So.Hue), PrismData::GeodeStageName(St),
					PrismData::GeodeStageName(St + 1), Mins / 60, Mins % 60);
			}
			if (bRes) Info += TEXT("  -  resonant, grows 25% faster");
		}
		Txt(Info, X + 36 * s, Y + 380 * s, Fit(Info, 14 * s, InfoRoom, true), Ic, 0, true);
		const FString Boon = G.BoonGlow > 0
			? FString::Printf(TEXT("Boon ready: +%d start glow on your next Standard, Endless, Campaign or Vigil run"), G.BoonGlow)
			: FString::Printf(TEXT("Harvest a Crown for Facets and +%d start glow on your next run"), PrismData::GeodeBoonGlow);
		Txt(Boon, X + 36 * s, Y + 402 * s, Fit(Boon, 11 * s, InfoRoom, false), G.BoonGlow > 0 ? Lit(Gold, 1.1f) : Dim, 0);

		// the harvest pill: lit only for a Crown
		const bool bCan = So.Hue >= 0 && PrismData::GeodeStage(So.GrowthMin) >= 3;
		const float Bx = float(Hb.Min.X), By = float(Hb.Min.Y), Bw = float(Hb.GetSize().X), Bh = float(Hb.GetSize().Y);
		const bool bHot = bCan && !D->bAutomated && Hb.IsInside(D->Mouse);
		if (bHot) Halo(Canvas, Bx, By, Bw, Bh, Bh * 0.5f, 10 * s, WithA(GoldHi, 0.35f));
		const FLinearColor BtnC = bCan ? Gold : Gray;
		Glass(Bx, By, Bw, Bh, Bh * 0.5f, s, bHot ? GoldHi : WithA(BtnC, 0.8f), WithA(BtnC, 0.25f), WithA(BtnC, bHot ? 0.4f : (bCan ? 0.24f : 0.1f)), false);
		float Kw = 0.f;
		KeyCap(Bx + 10 * s, By + Bh * 0.5f, TEXT("H"), s, Kw);
		const FString Hl = bCan ? FString::Printf(TEXT("Harvest  +%d"), PrismData::GeodeResonant(G, Sel) ? 16 : 12) : FString(TEXT("Not a Crown yet"));
		Txt(Hl, Bx + (Bw + Kw + 10 * s) * 0.5f, By + Bh * 0.5f, Fit(Hl, 13 * s, Bw - Kw - 28 * s, true), bCan ? (bHot ? FLinearColor::White : GoldHi) : Lit(Gray, 1.4f), 1, true);
	}
	if (!D->GeodeMsg.IsEmpty())
		Txt(D->GeodeMsg, Cx, Y + 428 * s, Fit(D->GeodeMsg, 12.5f * s, W - 80 * s, true), GoldHi, 1, true);
	float Kw = 0.f;
	const FString CloseTxt = TEXT("1 - 6 select  -  H harvest  -  X swap with queue  -  click outside, Esc or G to close");
	const float Tw = TxtWidth(CloseTxt, 11 * s);
	KeyCap(Cx - (Tw + 40 * s) * 0.5f, Y + H - 18 * s, TEXT("Esc"), s, Kw);
	Txt(CloseTxt, Cx - (Tw + 40 * s) * 0.5f + Kw + 8 * s, Y + H - 18 * s, 11 * s, Dim, 0);
}

// Phase 4: the Wardrobe. 14 skinned units on the left, the selected unit's live portrait, and three
// swatches (default + up to two skins) with their price, feat or Geode hue. Cosmetic only.
void APrismHUD::DrawWardrobe(APrismDirector* D, float s)
{
	const float Wd = Canvas->ClipX, Ht = Canvas->ClipY;
	VRect(Canvas, 0, 0, Wd, Ht, FLinearColor(0.f, 0.01f, 0.03f, 0.55f), FLinearColor(0.f, 0.01f, 0.03f, 0.78f));
	const FBox2D P = D->CampaignPanelRect();
	const float X = float(P.Min.X), Y = float(P.Min.Y), W = float(P.GetSize().X), H = float(P.GetSize().Y), Cx = X + W * 0.5f;
	const FLinearColor WarC(1.f, 0.62f, 0.78f);
	const FLinearColor Gray(0.42f, 0.44f, 0.5f);
	const FLinearColor FacetC(0.62f, 0.85f, 1.f);
	const FLinearColor Frame(0.03f, 0.05f, 0.09f, 1.f);
	auto Fit = [&](const FString& Str, float Px, float Room, bool bBold) { return FMath::Min(Px, Px * Room / FMath::Max(TxtWidth(Str, Px, bBold), 1.f)); };
	Glass(X, Y, W, H, 22 * s, s, WithA(Lit(WarC, 1.1f), 0.85f), WithA(WarC, 0.25f), WithA(WarC, 0.10f));
	Ornate(Canvas, X, Y, W, H, s, WithA(Gold, 0.95f), Now);
	Twinkle(Canvas, Cx, Y, 22 * s * (0.85f + 0.15f * FMath::Sin(Now * 3.f)), WithA(GoldHi, 0.95f));
	TxtGlow(TEXT("The Wardrobe"), Cx, Y + 36 * s, 30 * s, FLinearColor(1.f, 0.94f, 0.97f), WarC, 5 * s, 1);
	Gem(Canvas, X + 44 * s, Y + 36 * s, 8 * s, FacetC);
	Txt(FString::Printf(TEXT("%d Facets"), D->Facets), X + 58 * s, Y + 36 * s, 14 * s, Lit(FacetC, 1.15f), 0, true);
	const TArray<EUnit>& Units = PrismData::SkinUnits();
	{
		int32 Own = 0, All = 0;
		for (const FSkinDef& Sk : PrismData::Skins()) { ++All; Own += D->IsSkinOwned(Sk) ? 1 : 0; }
		Txt(FString::Printf(TEXT("Skins owned %d/%d"), Own, All), X + W - 40 * s, Y + 36 * s, 13 * s, Lit(WarC, 1.1f), 2, true);
	}
	FadeLine(Canvas, X + 40 * s, X + W - 40 * s, Y + 58 * s, 1.2f * s, WithA(WarC, 0.6f));

	// left column: one row per skinned unit (all 14 fit, so no scroll)
	const int32 Cur = FMath::Clamp(D->WardrobeRow, 0, FMath::Max(Units.Num() - 1, 0));
	for (int32 r = 0; r < Units.Num(); ++r)
	{
		const FBox2D R = D->WardrobeRowRect(r);
		const float Rx = float(R.Min.X), Ry = float(R.Min.Y), Rw = float(R.GetSize().X), Rh = float(R.GetSize().Y), My = Ry + Rh * 0.5f;
		const EUnit U = Units[r];
		const bool bSel = r == Cur, bHot = !D->bAutomated && R.IsInside(D->Mouse);
		const FLinearColor Uc = WithA(D->CardColor(U), 1.f);
		if (bSel) Halo(Canvas, Rx, Ry, Rw, Rh, Rh * 0.5f, 8 * s, WithA(GoldHi, 0.22f + 0.08f * FMath::Sin(Now * 4.f)));
		RRect(Canvas, Rx, Ry, Rw, Rh, Rh * 0.5f, WithA(bSel ? Lit(Uc, 0.42f) : Frame, bSel ? 0.85f : (bHot ? 0.75f : 0.5f)), WithA(bSel ? Lit(Uc, 0.22f) : Frame, bSel ? 0.85f : (bHot ? 0.75f : 0.5f)));
		if (bSel || bHot) Stroke(Canvas, Rx, Ry, Rw, Rh, Rh * 0.5f, 1.2f * s, bSel ? GoldHi : WithA(Lit(Uc, 1.3f), 0.7f), bSel ? WithA(Gold, 0.6f) : WithA(Uc, 0.3f));
		Disc(Canvas, Rx + 16 * s, My, 8 * s, WithA(Lit(Uc, 1.3f), 1.f), WithA(Lit(D->CardAccent(U), 0.8f), 1.f), false);
		TArray<const FSkinDef*> Sk;
		PrismData::SkinsFor(U, Sk);
		int32 Own = 0;
		for (const FSkinDef* K : Sk) Own += (K && D->IsSkinOwned(*K)) ? 1 : 0;
		const FString Cnt = FString::Printf(TEXT("%d/%d"), Own, Sk.Num());
		Txt(Cnt, Rx + Rw - 12 * s, My, 11 * s, Own > 0 ? Lit(WarC, 1.15f) : Dim, 2, true);
		const FString Nm = PrismData::Unit(U).Name;
		const float NmRoom = Rw - 34 * s - 44 * s;
		Txt(Nm, Rx + 32 * s, My, Fit(Nm, 13 * s, NmRoom, bSel), bSel ? FLinearColor::White : Ink, 0, bSel);
		if (D->ActiveSkin(U)) Gem(Canvas, Rx + Rw - 46 * s, My, 4.5f * s, GoldHi);   // a skin is equipped
	}

	// the portrait: the unit's studio, recaptured each frame while the Wardrobe is open
	const EUnit U = D->WardrobeUnit();
	const FUnitDef& Ud = PrismData::Unit(U);
	const FLinearColor Uc = WithA(D->CardColor(U), 1.f);
	{
		const FBox2D Pr = D->WardrobePortraitRect();
		const float Px = float(Pr.Min.X), Py = float(Pr.Min.Y), Pw = float(Pr.GetSize().X), Ph = float(Pr.GetSize().Y), Rr = 12 * s;
		Disc(Canvas, Px + Pw * 0.5f, Py + Ph * 0.55f, Pw * 0.62f, WithA(Uc, 0.22f), WithA(Uc, 0.f), false);
		RRect(Canvas, Px, Py, Pw, Ph, Rr, WithA(Lit(Uc, 0.55f), 0.95f), Frame);
		if (UTextureRenderTarget2D* Pic = D->CodexPortrait(U))
		{
			DrawTexture(Pic, Px, Py, Pw, Ph, 0.f, 0.f, 1.f, 1.f, FLinearColor::White, BLEND_Opaque);
			VRect(Canvas, Px, Py + Ph * 0.62f, Pw, Ph * 0.38f, WithA(Frame, 0.f), WithA(Frame, 0.7f));
			CornerMask(Canvas, Px, Py, Pw, Ph, Rr, Frame, Frame);
		}
		else Disc(Canvas, Px + Pw * 0.5f, Py + Ph * 0.5f, Pw * 0.22f, WithA(Lit(Uc, 1.3f), 1.f), WithA(Lit(Uc, 0.6f), 1.f));
		Stroke(Canvas, Px, Py, Pw, Ph, Rr, 1.6f * s, WithA(Lit(Uc, 1.3f), 0.85f), WithA(Uc, 0.3f));

		// details to the right of the portrait
		const float Ix = Px + Pw + 14 * s, Room = X + W - 22 * s - Ix;
		// a light tint of the look: a dark skin (Obsidian, Onyx) must not darken the name
		Txt(Ud.Name, Ix, Py + 16 * s, Fit(Ud.Name, 22 * s, Room, true), WithA(FMath::Lerp(Uc, FLinearColor::White, 0.72f), 1.f), 0, true);
		const FSkinDef* Act = D->ActiveSkin(U);
		const FString Wear = Act ? FString::Printf(TEXT("Wearing: %s"), *Act->Name) : FString(TEXT("Wearing: default look"));
		Txt(Wear, Ix, Py + 44 * s, Fit(Wear, 13 * s, Room, true), Act ? GoldHi : Ink, 0, true);
		const FString Note = TEXT("Skins change colours only; stats are untouched.");
		Txt(Note, Ix, Py + 66 * s, Fit(Note, 11 * s, Room, false), Dim, 0);
		const FString How1 = TEXT("Facet skins buy with a double press.");
		const FString How2 = TEXT("Feat and Geode skins unlock on their own.");
		Txt(How1, Ix, Py + 88 * s, Fit(How1, 11 * s, Room, false), WithA(Dim, 0.85f), 0);
		Txt(How2, Ix, Py + 104 * s, Fit(How2, 11 * s, Room, false), WithA(Dim, 0.85f), 0);
	}

	// three swatches: the default look and the unit's skins
	const bool bPend = D->WardrobePendingLive();
	for (int32 k = 0; k < 3; ++k)
	{
		const FBox2D R = D->WardrobeSwatchRect(k);
		const float Sx = float(R.Min.X), Sy = float(R.Min.Y), Sw = float(R.GetSize().X), Sh = float(R.GetSize().Y), Scx = Sx + Sw * 0.5f;
		const FSkinDef* Sk = k == 0 ? nullptr : D->WardrobeSwatchSkin(k);
		const bool bMissing = k > 0 && !Sk;
		const bool bOwned = k == 0 || (Sk && D->IsSkinOwned(*Sk));
		const FSkinDef* Act = D->ActiveSkin(U);
		const bool bOn = !bMissing && (k == 0 ? Act == nullptr : (Act && Sk && Act->Id == Sk->Id));
		const bool bHot = !bMissing && !D->bAutomated && R.IsInside(D->Mouse);
		const bool bThisPend = bPend && D->WardrobePending == k;
		const FLinearColor C = bMissing ? Gray : (k == 0 ? WithA(Ud.Color, 1.f) : WithA(Sk->Color, 1.f));
		const FLinearColor Ac = bMissing ? Gray : (k == 0 ? WithA(Ud.Accent, 1.f) : WithA(Sk->Accent, 1.f));
		if (bOn) Halo(Canvas, Sx, Sy, Sw, Sh, 14 * s, 10 * s, WithA(GoldHi, 0.3f + 0.1f * FMath::Sin(Now * 4.f)));
		if (bThisPend) Halo(Canvas, Sx, Sy, Sw, Sh, 14 * s, 12 * s, WithA(FacetC, 0.35f + 0.2f * FMath::Sin(Now * 9.f)));
		Glass(Sx, Sy, Sw, Sh, 14 * s, s, bOn ? GoldHi : (bHot ? WithA(Lit(C, 1.3f), 0.9f) : WithA(Lit(C, 1.f), bMissing ? 0.35f : 0.7f)),
			WithA(C, 0.22f), WithA(C, bMissing ? 0.04f : (bHot ? 0.2f : 0.12f)), false);
		float Kw = 0.f;
		if (!bMissing) KeyCap(Sx + 8 * s, Sy + 16 * s, FString::FromInt(k + 1), s, Kw);
		if (bMissing)
		{
			Txt(TEXT("No more skins"), Scx, Sy + Sh * 0.5f, 11 * s, Lit(Gray, 1.3f), 1, false);
			continue;
		}
		// colour preview: body orb with an accent ring and, for skins, a trail gem
		const float Oy = Sy + 52 * s;
		Disc(Canvas, Scx, Oy, 26 * s, WithA(C, 0.25f), WithA(C, 0.f), false);
		Ring(Canvas, Scx, Oy, 17 * s, 20 * s, WithA(Lit(Ac, 1.2f), bOwned ? 1.f : 0.6f), WithA(Lit(Ac, 0.8f), bOwned ? 1.f : 0.6f));
		Disc(Canvas, Scx, Oy, 16 * s, WithA(Lit(C, 1.35f), bOwned ? 1.f : 0.6f), WithA(Lit(C, 0.6f), bOwned ? 1.f : 0.6f));
		if (Sk) Gem(Canvas, Scx + 22 * s, Oy - 16 * s, 5 * s, Lit(WithA(Sk->Trail, 1.f), 1.2f));
		if (Sk && Sk->Extra) Twinkle(Canvas, Scx - 20 * s, Oy - 16 * s, 7 * s * (0.8f + 0.2f * FMath::Sin(Now * 3.f + k)), WithA(FLinearColor::White, 0.85f));
		const FString Nm = Sk ? Sk->Name : FString(TEXT("Default"));
		Txt(Nm, Scx, Sy + 90 * s, Fit(Nm, 13 * s, Sw - 14 * s, true), bOwned ? Ink : Lit(Gray, 1.5f), 1, true);
		FString St;
		FLinearColor StC = Dim;
		if (bOn) { St = TEXT("Equipped"); StC = GoldHi; }
		else if (bOwned) { St = TEXT("Owned - press to equip"); StC = Lit(WarC, 1.15f); }
		else if (Sk->Src == ESkinSrc::Facets)
		{
			St = FString::Printf(TEXT("%d Facets"), Sk->Price);
			StC = D->Facets >= Sk->Price ? Lit(FacetC, 1.15f) : WithA(Dim, 0.8f);
			const float Tw = TxtWidth(St, 12 * s, true);
			Gem(Canvas, Scx - Tw * 0.5f - 10 * s, Sy + 112 * s, 5 * s, FacetC);
		}
		else if (Sk->Src == ESkinSrc::Feat) St = FString::Printf(TEXT("Feat: %s"), PrismData::FeatText(Sk->Key));
		else St = FString::Printf(TEXT("Geode: harvest %s %s crown"), Sk->Key == 1 ? TEXT("an") : TEXT("a"), PrismData::GeodeHueName(Sk->Key));
		if (bThisPend)
		{
			const float Pw = Sw - 16 * s, Ph = 20 * s, Ppx = Sx + 8 * s, Ppy = Sy + Sh - Ph - 6 * s;
			Glass(Ppx, Ppy, Pw, Ph, Ph * 0.5f, s, WithA(FacetC, 0.9f), WithA(FacetC, 0.3f), WithA(FacetC, 0.25f + 0.12f * FMath::Sin(Now * 9.f)), false);
			const FString Cf = TEXT("Press again to buy");
			Txt(Cf, Scx, Ppy + Ph * 0.5f, Fit(Cf, 11 * s, Pw - 10 * s, true), FLinearColor::White, 1, true);
		}
		else Txt(St, Scx, Sy + 112 * s, Fit(St, 12 * s, Sw - 14 * s, true), StC, 1, true);
	}

	// the action line and the footer, both under the right-hand area (the left column runs to the panel foot)
	const float Rx0 = X + 298 * s, Rx1 = X + W - 18 * s, Rcx = (Rx0 + Rx1) * 0.5f;
	if (!D->WardrobeMsg.IsEmpty())
		Txt(D->WardrobeMsg, Rcx, Y + 424 * s, Fit(D->WardrobeMsg, 12.5f * s, Rx1 - Rx0, true), GoldHi, 1, true);
	float Kw = 0.f;
	const FString CloseTxt = TEXT("W/S unit  -  1-3 equip or buy  -  Esc, A or Space to close");
	const float Tw = FMath::Min(TxtWidth(CloseTxt, 11 * s), Rx1 - Rx0 - 44 * s);
	const float Fx = Rcx - (Tw + 40 * s) * 0.5f;
	KeyCap(Fx, Y + H - 18 * s, TEXT("Esc"), s, Kw);
	Txt(CloseTxt, Fx + Kw + 8 * s, Y + H - 18 * s, Fit(CloseTxt, 11 * s, Rx1 - Rx0 - Kw - 16 * s, false), Dim, 0);
}

void APrismHUD::DrawCampaign(APrismDirector* D, float s)
{
	const float Wd = Canvas->ClipX, Ht = Canvas->ClipY;
	VRect(Canvas, 0, 0, Wd, Ht, FLinearColor(0.f, 0.01f, 0.03f, 0.55f), FLinearColor(0.f, 0.01f, 0.03f, 0.78f));
	const FBox2D P = D->CampaignPanelRect();
	const float X = float(P.Min.X), Y = float(P.Min.Y), W = float(P.GetSize().X), H = float(P.GetSize().Y), Cx = X + W * 0.5f;
	const FLinearColor Amber(0.98f, 0.7f, 0.4f);
	Glass(X, Y, W, H, 22 * s, s, WithA(Lit(Amber, 1.2f), 0.85f), WithA(Amber, 0.25f), WithA(Amber, 0.10f));
	Ornate(Canvas, X, Y, W, H, s, WithA(Gold, 0.95f), Now);
	Twinkle(Canvas, Cx, Y, 22 * s * (0.85f + 0.15f * FMath::Sin(Now * 3.f)), WithA(GoldHi, 0.95f));

	const TArray<FLevelDef>& Lv = PrismData::Levels();
	const TArray<EUnit>& Cards = PrismData::CardUnits();
	auto CardName = [&](int32 C) { return Cards.IsValidIndex(C) ? PrismData::Unit(Cards[C]).Name : FString(); };
	// shrink a line so it never spills out of its box
	auto Fit = [&](const FString& Str, float Px, float Room, bool bBold) { return FMath::Min(Px, Px * Room / FMath::Max(TxtWidth(Str, Px, bBold), 1.f)); };
	float Kw = 0.f;

	if (!Lv.IsValidIndex(D->CampaignPick))
	{
		// ---- the level map: one column per board, three levels down each
		TxtGlow(TEXT("Campaign"), Cx, Y + 40 * s, 32 * s, FLinearColor(1.f, 0.95f, 0.88f), Amber, 5 * s, 1);
		// header corners: the Facet balance (left) and the shop button (right)
		{
			const FLinearColor FacetC(0.62f, 0.85f, 1.f);
			Gem(Canvas, X + 44 * s, Y + 40 * s, 8 * s, FacetC);
			Txt(FString::Printf(TEXT("%d Facets"), D->Facets), X + 58 * s, Y + 40 * s, 14 * s, Lit(FacetC, 1.15f), 0, true);
			Gem(Canvas, X + 44 * s, Y + 62 * s, 4.5f * s, GoldHi);
			Txt(FString::Printf(TEXT("Crests %d/%d"), D->CrestCount(), PrismData::CrestTotal()), X + 58 * s, Y + 62 * s, 11 * s, Gold, 0);
			const FBox2D Sb = D->ShopButtonRect();
			const float Bx = float(Sb.Min.X), By = float(Sb.Min.Y), Bw = float(Sb.GetSize().X), Bh = float(Sb.GetSize().Y);
			const bool bHot = !D->bAutomated && Sb.IsInside(D->Mouse);
			if (bHot) Halo(Canvas, Bx, By, Bw, Bh, Bh * 0.5f, 10 * s, WithA(FacetC, 0.3f));
			Glass(Bx, By, Bw, Bh, Bh * 0.5f, s, bHot ? GoldHi : WithA(FacetC, 0.7f), WithA(FacetC, 0.2f), WithA(FacetC, bHot ? 0.35f : 0.16f), false);
			Gem(Canvas, Bx + 18 * s, By + Bh * 0.5f, 6 * s, FacetC);
			Txt(TEXT("Facet Shop (K)"), Bx + 30 * s + (Bw - 40 * s) * 0.5f, By + Bh * 0.5f, 12.5f * s, bHot ? FLinearColor::White : Ink, 1, true);
		}
		Txt(FString::Printf(TEXT("%d boards, %d levels - %d cleared. Every first clear opens a new card."), int32(EBoard::Count), Lv.Num(), D->CampaignCleared),
			Cx, Y + 68 * s, 12 * s, Dim, 1);
		// page 0: one column per classic board, then the trials; page 1: two columns each for Emberwaste and Driftspan
		const bool bPage1 = D->MapPage == 1;
		const int32 NumWorlds = bPage1 ? 2 : FMath::Max(PrismData::ClassicBoards, (PrismData::ClassicLevels + 2) / 3);
		for (int32 Wi = 0; Wi < NumWorlds; ++Wi)
		{
			// past the five boards, each extra column holds the appended trials (twists on a known board)
			const bool bTrial = !bPage1 && Wi >= PrismData::ClassicBoards;
			const FBoardDef& B = PrismData::Board(bPage1 ? (Wi == 0 ? EBoard::Ember : EBoard::Drift) : (bTrial ? EBoard::Day : EBoard(Wi)));
			const FString Name = bTrial ? FString(TEXT("Ascent")) : B.Name;
			const FString Rule = bTrial ? FString(TEXT("Streams, tides and crowns")) : B.Rule;
			const FLinearColor Tint = bTrial ? FLinearColor(0.78f, 0.6f, 1.f) : B.Tint;
			// a page-1 world spans two columns: its header sits over both
			const int32 First = bPage1 ? PrismData::ClassicLevels + Wi * 6 : Wi * 3;
			if (!Lv.IsValidIndex(First)) continue;
			const FBox2D T = D->LevelRect(First);
			const FBox2D T2 = bPage1 && Lv.IsValidIndex(First + 3) ? D->LevelRect(First + 3) : T;
			const float Tx = float(T.Min.X + T2.Max.X) * 0.5f, Room = float(T2.Max.X - T.Min.X);
			Txt(Name, Tx, Y + 94 * s, Fit(Name, 15 * s, Room, true), Lit(Tint, 1.2f), 1, true);
			Txt(Rule, Tx, Y + 112 * s, Fit(Rule, 10 * s, Room, false), WithA(Lit(Tint, 1.05f), 0.85f), 1);
		}
		{
			// the page tabs: the classic boards, and the two newer worlds (opened by clearing the classic run)
			static const TCHAR* TabNames[2] = { TEXT("Classic Worlds"), TEXT("Ember & Drift") };
			for (int32 Pg = 0; Pg < 2; ++Pg)
			{
				const FBox2D Tb = D->MapTabRect(Pg);
				const float Bx = float(Tb.Min.X), By = float(Tb.Min.Y), Bw = float(Tb.GetSize().X), Bh = float(Tb.GetSize().Y);
				const bool bOn = D->MapPage == Pg, bHot = !D->bAutomated && Tb.IsInside(D->Mouse);
				const FLinearColor Tc = Pg == 0 ? Amber : PrismData::Board(EBoard::Ember).Tint;
				if (bHot && !bOn) Halo(Canvas, Bx, By, Bw, Bh, Bh * 0.5f, 8 * s, WithA(Tc, 0.25f));
				Glass(Bx, By, Bw, Bh, Bh * 0.5f, s, bOn ? WithA(Lit(Tc, 1.15f), 0.95f) : WithA(Tc, bHot ? 0.7f : 0.4f),
					WithA(Tc, bOn ? 0.25f : 0.1f), WithA(Tc, bOn ? 0.3f : (bHot ? 0.16f : 0.06f)), false);
				const FString Tl = TabNames[Pg];
				Txt(Tl, Bx + Bw * 0.5f, By + Bh * 0.5f, Fit(Tl, 11.5f * s, Bw - 16 * s, true), bOn ? FLinearColor::White : (bHot ? Ink : Dim), 1, true);
			}
		}
		for (int32 L = 0; L < Lv.Num(); ++L)
		{
			if (D->MapPageOf(L) != D->MapPage) continue;   // drawn on the other page
			const FLevelDef& Def = Lv[L];
			const FBox2D Rb = D->LevelRect(L);
			const float Rx = float(Rb.Min.X), Ry = float(Rb.Min.Y), Rw = float(Rb.GetSize().X), Rh = float(Rb.GetSize().Y), Mx = Rx + Rw * 0.5f;
			const bool bOpen = D->LevelOpen(L), bDone = L < D->CampaignCleared;
			const bool bHot = bOpen && !D->bAutomated && Rb.IsInside(D->Mouse);
			const FLinearColor C = bOpen ? PrismData::Board(Def.Board).Tint : FLinearColor(0.35f, 0.37f, 0.42f);
			if (bHot) Halo(Canvas, Rx, Ry, Rw, Rh, 12 * s, 8 * s, WithA(C, 0.3f));
			Glass(Rx, Ry, Rw, Rh, 12 * s, s,
				bHot ? WithA(Lit(C, 1.2f), 0.95f) : WithA(C, bOpen ? 0.55f : 0.3f),
				WithA(C, 0.15f), WithA(C, bHot ? 0.2f : (bOpen ? 0.09f : 0.04f)), false);
			// classic tiles keep their column-row number; page-1 tiles number by world (7 Emberwaste, 8 Driftspan)
			const int32 Lp = L - PrismData::ClassicLevels;
			const FString Num = L < PrismData::ClassicLevels ? FString::Printf(TEXT("%d-%d"), L / 3 + 1, L % 3 + 1)
				: FString::Printf(TEXT("%d-%d"), Lp / 6 + 7, Lp % 6 + 1);
			Txt(Num, Rx + 10 * s, Ry + 14 * s, 10 * s, WithA(Lit(C, 1.1f), bOpen ? 0.9f : 0.5f), 0, true);
			if (bOpen)
			{
				// the level's three Facet crests, top right: gold once earned
				const uint8 Cb = D->LevelCrests.FindRef(L);
				for (int32 k = 0; k < PrismData::CrestsPerLevel; ++k)
				{
					const float Gx = Rx + Rw - 30 * s + k * 9 * s;
					if (Cb & (1u << k)) Gem(Canvas, Gx, Ry + 14 * s, 3.6f * s, GoldHi);
					else Gem(Canvas, Gx, Ry + 14 * s, 3 * s, FLinearColor(0.16f, 0.17f, 0.22f, 0.9f));
				}
			}
			else if (bDone) Gem(Canvas, Rx + Rw - 14 * s, Ry + 14 * s, 6 * s, GoldHi);
			if (bOpen)
			{
				// the level's difficulty marks: four tiny facets, lit in each tier's tint once cleared on it
				const uint8 Bits = D->LevelMarks.FindRef(L);
				for (int32 d = 0; d < (int32)EDifficulty::Count; ++d)
				{
					const FLinearColor Tc = PrismData::Difficulty((EDifficulty)d).Tint;
					const float Dx = Mx + (d - 1.5f) * 9 * s;
					// a tiny disc is nearly all rim, so the rim carries the state: full tint when lit, dark when not
					if (Bits & (1u << d)) Disc(Canvas, Dx, Ry + 14 * s, 3 * s, Lit(Tc, 1.35f), Lit(Tc, 1.05f));
					else Disc(Canvas, Dx, Ry + 14 * s, 3 * s, FLinearColor(0.07f, 0.08f, 0.11f, 0.8f), FLinearColor(0.07f, 0.08f, 0.11f, 0.65f));
				}
			}
			Txt(Def.Name, Mx, Ry + 34 * s, Fit(Def.Name, 14 * s, Rw - 14 * s, true), bOpen ? (bHot ? FLinearColor::White : Lit(C, 1.2f)) : WithA(Dim, 0.6f), 1, true);
			if (!bOpen)
			{
				Txt(TEXT("Locked"), Mx, Ry + 58 * s, 11 * s, WithA(Dim, 0.6f), 1);
				continue;
			}
			Txt(FString::Printf(TEXT("%d waves  -  %d cards"), Def.Waves, Def.Slots), Mx, Ry + 54 * s, 10.5f * s, WithA(Ink, 0.75f), 1);
			// Batch E: a level whose first clear opens a recipe names it: the new pair for a pair recipe (its result
			// often has older routes), the result for a triad
			FString RecipeName;
			if (Def.RecipeGate > 0)
				for (int32 c = 0; c < PrismData::CodexCount(); ++c)
					if (PrismData::CodexGate(c) == Def.RecipeGate)
					{
						const TArray<FRecipe>& Rc = PrismData::Recipes();
						RecipeName = c < Rc.Num() ? FString::Printf(TEXT("%s+%s"), *PrismData::Unit(Rc[c].A).Name, *PrismData::Unit(Rc[c].B).Name)
							: PrismData::Unit(PrismData::CodexResult(c)).Name;
						break;
					}
			FString Reward = Def.Unlock >= 0 ? (bDone ? FString::Printf(TEXT("Won: %s"), *CardName(Def.Unlock)) : FString::Printf(TEXT("New card: %s"), *CardName(Def.Unlock)))
				: RecipeName.Len() ? (bDone ? FString::Printf(TEXT("Won: %s recipe"), *RecipeName) : FString::Printf(TEXT("New recipe: %s"), *RecipeName))
				: (bDone ? FString(TEXT("Cleared")) : FString(TEXT("No new card")));
			if (Def.Unlock >= 0 && RecipeName.Len()) Reward += FString::Printf(TEXT(" + %s recipe"), *RecipeName);
			Txt(Reward, Mx, Ry + 72 * s, Fit(Reward, 10.5f * s, Rw - 14 * s, false), bDone ? WithA(Gold, 0.85f) : GoldHi, 1);
		}
		const FString Close = TEXT("click a level to pick its cards; click outside, Esc or W to close");
		const float Tw = TxtWidth(Close, 11 * s);
		KeyCap(Cx - (Tw + 40 * s) * 0.5f, Y + H - 18 * s, TEXT("Esc"), s, Kw);
		Txt(Close, Cx - (Tw + 40 * s) * 0.5f + Kw + 8 * s, Y + H - 18 * s, 11 * s, Dim, 0);
		return;
	}

	// ---- the card picker for one level
	const FLevelDef& Def = Lv[D->CampaignPick];
	const FBoardDef& B = PrismData::Board(Def.Board);
	TxtGlow(Def.Name, Cx, Y + 38 * s, 28 * s, FLinearColor(1.f, 0.95f, 0.88f), B.Tint, 4 * s, 1);
	{
		// this level's difficulty marks (Glimmer, Steadfast, Shatterpoint, Blackglass), top left
		const uint8 Bits = D->LevelMarks.FindRef(D->CampaignPick);
		const float Mx0 = X + 34 * s, MyR = Y + 38 * s;
		Txt(TEXT("Marks:"), Mx0, MyR, 11.5f * s, Dim, 0, true);
		const float Gx = Mx0 + TxtWidth(TEXT("Marks:"), 11.5f * s, true) + 16 * s;
		for (int32 d = 0; d < (int32)EDifficulty::Count; ++d)
		{
			const FLinearColor Tc = PrismData::Difficulty((EDifficulty)d).Tint;
			const bool bOn = (Bits & (1u << d)) != 0;
			Disc(Canvas, Gx + d * 20 * s, MyR, 9 * s, FLinearColor(0.04f, 0.05f, 0.08f, 0.55f), WithA(Tc, bOn ? 0.45f : 0.15f));
			Gem(Canvas, Gx + d * 20 * s, MyR, 7.5f * s, bOn ? Lit(Tc, 1.15f) : Lit(Tc, 0.3f));
		}
	}
	Txt(FString::Printf(TEXT("%s  -  %s"), *B.Name, *B.Rule), Cx, Y + 62 * s, 12 * s, Lit(B.Tint, 1.15f), 1, true);
	Txt(Def.Blurb, Cx, Y + 79 * s, Fit(Def.Blurb, 11.5f * s, W - 60 * s, false), WithA(Ink, 0.8f), 1);
	const int32 Picked = D->CampaignLoadout.Num();
	const bool bBeltLv = D->LevelIsBelt(D->CampaignPick);
	if (bBeltLv)
	{
		// a Shardstream level deals its own cards: no picker, just the foes its waves can bring
		Txt(TEXT("The Shardstream deals your cards  -  Foes ahead:"), Cx, Y + 97 * s, 12.5f * s, Lit(Amber, 1.1f), 1, true);
		TArray<bool> bNew;
		const TArray<EEnemy> Foes = D->LevelFoes(D->CampaignPick, &bNew);
		// fit every foe inside the panel and above the info line / Start-Back row: at most 7 tiles
		// a row, rows balanced, tiles shrunk (never grown) to fit that free box
		const float InfoY = float(D->PickStartRect().Min.Y) - 18 * s;
		const float Gap = 8 * s, AreaTop = Y + 114 * s, AreaW = W - 48 * s, AreaH = FMath::Max(InfoY - 36 * s - AreaTop, 40 * s);   // the crest row sits above the info line
		const int32 NumF = Foes.Num();
		const int32 GridRows = FMath::Max(1, FMath::DivideAndRoundUp(NumF, 7));
		const int32 PerRow = FMath::Max(1, FMath::DivideAndRoundUp(NumF, GridRows));
		const float Ts = FMath::Min3(1.f, (AreaW - (PerRow - 1) * Gap) / (PerRow * 92 * s), (AreaH - (GridRows - 1) * Gap) / (GridRows * 104 * s));
		const float Tw = 92 * s * Ts, Th = 104 * s * Ts, Tsc = s * Ts;
		for (int32 k = 0; k < NumF; ++k)
		{
			const int32 Row = k / PerRow, Col = k % PerRow;
			const int32 InRow = FMath::Min(PerRow, NumF - Row * PerRow);
			const float RowW = InRow * Tw + (InRow - 1) * Gap;
			const float Tx = Cx - RowW * 0.5f + Col * (Tw + Gap), Ty = AreaTop + Row * (Th + Gap);
			const FEnemyDef& Ed = PrismData::Enemy(Foes[k]);
			const FLinearColor Ec = WithA(Ed.Color, 1.f);
			const bool bIsNew = bNew.IsValidIndex(k) && bNew[k];
			RRect(Canvas, Tx, Ty, Tw, Th, 10 * Tsc, Mix(FLinearColor(0.06f, 0.08f, 0.13f, 0.95f), WithA(Lit(Ec, 0.5f), 0.95f), 0.3f), FLinearColor(0.02f, 0.025f, 0.05f, 0.95f));
			Stroke(Canvas, Tx, Ty, Tw, Th, 10 * Tsc, bIsNew ? 2.f : 1.f, bIsNew ? GoldHi : WithA(Ec, 0.45f), bIsNew ? Gold : WithA(Ec, 0.12f));
			const float Pc = Tx + Tw * 0.5f, Pcy = Ty + 38 * Tsc, Side = 58 * Tsc;
			if (UTextureRenderTarget2D* Pic = D->MurkPortrait(Foes[k]))
			{
				RRect(Canvas, Pc - Side * 0.5f, Pcy - Side * 0.5f, Side, Side, 8 * Tsc, WithA(Lit(Ec, 0.6f), 0.95f), FLinearColor(0.03f, 0.05f, 0.09f, 1.f));
				DrawTexture(Pic, Pc - Side * 0.5f, Pcy - Side * 0.5f, Side, Side, 0.f, 0.f, 1.f, 1.f, FLinearColor::White, BLEND_Opaque);
				Stroke(Canvas, Pc - Side * 0.5f, Pcy - Side * 0.5f, Side, Side, 8 * Tsc, 1.2f * Tsc, WithA(Lit(Ec, 1.3f), 0.7f), WithA(Ec, 0.2f));
			}
			else BookChip(Canvas, Pc, Pcy, 22 * Tsc, Ec);
			Txt(Ed.Name, Pc, Ty + Th - 22 * Tsc, Fit(Ed.Name, 11.5f * Tsc, Tw - 8 * Tsc, true), Ink, 1, true);
			if (bIsNew) Txt(TEXT("NEW"), Tx + Tw - 8 * Tsc, Ty + 10 * Tsc, 9.5f * Tsc, GoldHi, 2, true);
		}
		const FString Info = FString::Printf(TEXT("%d waves  -  belt of %d slots, a card every %.1f s"), Def.Waves, PrismData::Belts()[Def.BeltId].Slots, PrismData::Belts()[Def.BeltId].Interval);
		Txt(Info, Cx, InfoY, 11.5f * s, WithA(Dim, 0.95f), 1);
	}
	else
	Txt(FString::Printf(TEXT("Bring up to %d cards:  %d chosen"), Def.Slots, Picked), Cx, Y + 97 * s, 12.5f * s, Picked >= Def.Slots ? GoldHi : Lit(Amber, 1.1f), 1, true);

	for (int32 Ci = 0; Ci < Cards.Num() && !bBeltLv; ++Ci)
	{
		const FUnitDef& U = PrismData::Unit(Cards[Ci]);
		const FBox2D Rb = D->PickCardRect(Ci);
		const float Rx = float(Rb.Min.X), Ry = float(Rb.Min.Y), Rw = float(Rb.GetSize().X), Rh = float(Rb.GetSize().Y), Mx = Rx + Rw * 0.5f;
		const bool bUn = D->CardUnlocked(Ci), bSel = D->CampaignLoadout.Contains(Ci);
		const bool bHot = bUn && !D->bAutomated && Rb.IsInside(D->Mouse);
		const FLinearColor Body = bUn ? WithA(D->CardColor(Cards[Ci]), 1.f) : FLinearColor(0.3f, 0.32f, 0.36f);
		if (bSel) Halo(Canvas, Rx, Ry, Rw, Rh, 10 * s, 8 * s, WithA(Gold, 0.5f));
		else if (bHot) Halo(Canvas, Rx, Ry, Rw, Rh, 10 * s, 7 * s, WithA(Cyan, 0.3f));
		const FLinearColor Top = Mix(FLinearColor(0.06f, 0.08f, 0.13f, 0.97f), WithA(Lit(Body, 0.55f), 0.97f), bUn ? 0.45f : 0.15f);
		RRect(Canvas, Rx, Ry, Rw, Rh, 10 * s, Top, FLinearColor(0.02f, 0.025f, 0.05f, 0.97f));
		Stroke(Canvas, Rx, Ry, Rw, Rh, 10 * s, bSel ? 2.f : 1.f, bSel ? GoldHi : WithA(Body, 0.5f), bSel ? Gold : WithA(Body, 0.15f));
		const float Py = Ry + 6 * s, Ph = 56 * s;
		UTextureRenderTarget2D* Pic = bUn ? D->Portrait(Ci) : nullptr;
		if (Pic) DrawTexture(Pic, Rx + 6 * s, Py, Rw - 12 * s, Ph, 0.f, 0.f, 1.f, 1.f, FLinearColor::White, BLEND_Opaque);
		else
		{
			Disc(Canvas, Mx, Py + Ph * 0.5f, 24 * s, WithA(Body, 0.4f), WithA(Body, 0.f), false);
			Gem(Canvas, Mx, Py + Ph * 0.5f, 15 * s, Body);
		}
		Txt(U.Name, Mx, Ry + Rh - 32 * s, Fit(U.Name, 11.5f * s, Rw - 10 * s, true), bUn ? (bHot || bSel ? FLinearColor::White : Ink) : WithA(Dim, 0.6f), 1, true);
		if (bUn) Txt(FString::Printf(TEXT("%d"), U.Cost), Mx, Ry + Rh - 14 * s, 11 * s, GoldHi, 1, true);
		else Txt(TEXT("Locked"), Mx, Ry + Rh - 14 * s, 10 * s, WithA(Dim, 0.6f), 1);
		if (bSel) Gem(Canvas, Rx + Rw - 12 * s, Ry + 12 * s, 6 * s, GoldHi);
	}

	if (Def.Goal != ELevelGoal::Waves)
	{
		// content breadth: the level's objective, a gold pill between the cards and the crest row
		const FString Gt = FString::Printf(TEXT("Objective  -  %s: %s"), *PrismData::GoalName(Def.Goal), *PrismData::GoalText(Def));
		const float GoY = float(D->PickStartRect().Min.Y) - 64 * s, Gh = 22 * s;
		const float Gpx = Fit(Gt, 11.5f * s, W - 110 * s, true), Gw = TxtWidth(Gt, Gpx, true) + 44 * s;
		Glass(Cx - Gw * 0.5f, GoY - Gh * 0.5f, Gw, Gh, Gh * 0.5f, s, WithA(Gold, 0.8f), WithA(Gold, 0.25f), WithA(Gold, 0.14f), false);
		Gem(Canvas, Cx - Gw * 0.5f + 14 * s, GoY, 4.5f * s, GoldHi);
		Txt(Gt, Cx + 8 * s, GoY, Gpx, GoldHi, 1, true);
	}
	{
		// the level's three Facet crests, one row above the Start / Back buttons
		const TArray<FCrestDef>& Cs = PrismData::LevelCrests(D->CampaignPick);
		const uint8 Cb = D->LevelCrests.FindRef(D->CampaignPick);
		const float CrY = float(D->PickStartRect().Min.Y) - 40 * s, Col = (W - 60 * s) / 3.f;
		for (int32 k = 0; k < Cs.Num() && k < 3; ++k)
		{
			const bool bOn = (Cb & (1u << k)) != 0;
			const float Gx = X + 30 * s + Col * k + 8 * s;
			Gem(Canvas, Gx, CrY, bOn ? 6 * s : 5 * s, bOn ? GoldHi : FLinearColor(0.2f, 0.21f, 0.27f, 0.95f));
			const FString Ct = PrismData::CrestText(Cs[k]);
			Txt(Ct, Gx + 12 * s, CrY, Fit(Ct, 11 * s, Col - 26 * s, false), bOn ? Gold : WithA(Ink, 0.8f), 0);
		}
	}

	auto Btn = [&](const FBox2D& Bb, const TCHAR* Label, const TCHAR* Key, const FLinearColor& C, bool bEnabled)
	{
		const float Bx = float(Bb.Min.X), By = float(Bb.Min.Y), Bw = float(Bb.GetSize().X), Bh = float(Bb.GetSize().Y);
		const bool bHot = bEnabled && !D->bAutomated && Bb.IsInside(D->Mouse);
		if (bHot) Halo(Canvas, Bx, By, Bw, Bh, Bh * 0.5f, 10 * s, WithA(C, 0.35f));
		Glass(Bx, By, Bw, Bh, Bh * 0.5f, s, bHot ? WithA(Lit(C, 1.2f), 0.95f) : WithA(C, bEnabled ? 0.65f : 0.25f), WithA(C, 0.2f), WithA(C, bHot ? 0.3f : 0.14f), false);
		Txt(Label, Bx + Bw * 0.5f - 12 * s, By + Bh * 0.5f, 14 * s, bEnabled ? (bHot ? FLinearColor::White : Lit(C, 1.15f)) : WithA(Dim, 0.6f), 1, true);
		float K = 0.f; KeyCap(Bx + Bw - 30 * s, By + Bh * 0.5f, Key, s, K);
	};
	Btn(D->PickBackRect(), TEXT("Back"), TEXT("Esc"), FLinearColor(0.6f, 0.7f, 0.85f), true);
	Btn(D->PickStartRect(), TEXT("Start level"), TEXT("Enter"), Green, Picked > 0 || bBeltLv);
}

// The Vigil: a "Watch N" pill when a watch opens, and the Respite panel between watches -
// the card re-pick (the campaign picker's grid), Mend a Pylon, Hold the line and its 3 s count.
void APrismHUD::DrawVigil(APrismDirector* D, float s)
{
	if (D->Mode != EMode::Survival || D->Phase != EPhase::Playing) return;
	const float Wd = Canvas->ClipX, Ht = Canvas->ClipY;
	const FLinearColor Amber(0.98f, 0.82f, 0.35f);
	if (!D->bRespite)
	{
		if (D->SurvBannerLeft <= 0.f) return;
		const float A = FMath::Clamp(D->SurvBannerLeft / 0.5f, 0.f, 1.f);
		const FString Head = FString::Printf(TEXT("Watch %d"), D->SurvWatch + 1);
		const FString Sub = FString::Printf(TEXT("%d waves  -  hold the line"), APrismDirector::WavesPerWatch);
		const float Bw = FMath::Max(TxtWidth(Head, 26 * s, true), TxtWidth(Sub, 12 * s)) + 90 * s, Bh = 64 * s;
		const float X = Wd * 0.5f - Bw * 0.5f, Y = CenterTop[CsWatch] >= 0.f ? CenterTop[CsWatch] : Ht * 0.16f;
		NoteCenter(D, X, Y, Bw, Bh);
		Halo(Canvas, X, Y, Bw, Bh, Bh * 0.5f, 16 * s, WithA(Amber, 0.3f * A));
		Glass(X, Y, Bw, Bh, Bh * 0.5f, s, WithA(Lit(Amber, 1.2f), 0.9f * A), WithA(Amber, 0.22f * A), WithA(Amber, 0.12f * A), false);
		Gem(Canvas, X + 28 * s, Y + Bh * 0.5f, 7 * s, WithA(Amber, A));
		Gem(Canvas, X + Bw - 28 * s, Y + Bh * 0.5f, 7 * s, WithA(Amber, A));
		TxtGlow(Head, Wd * 0.5f, Y + 24 * s, 26 * s, WithA(FLinearColor(1.f, 0.96f, 0.86f), A), WithA(Amber, A), 4 * s, 1);
		Txt(Sub, Wd * 0.5f, Y + 48 * s, 12 * s, WithA(Lit(Amber, 1.1f), A), 1);
		return;
	}

	VRect(Canvas, 0, 0, Wd, Ht, FLinearColor(0.f, 0.01f, 0.03f, 0.5f), FLinearColor(0.f, 0.01f, 0.03f, 0.74f));
	const FBox2D P = D->CampaignPanelRect();
	const float X = float(P.Min.X), Y = float(P.Min.Y), W = float(P.GetSize().X), H = float(P.GetSize().Y), Cx = X + W * 0.5f;
	Glass(X, Y, W, H, 22 * s, s, WithA(Lit(Amber, 1.2f), 0.85f), WithA(Amber, 0.25f), WithA(Amber, 0.10f));
	Ornate(Canvas, X, Y, W, H, s, WithA(Gold, 0.95f), Now);
	Twinkle(Canvas, Cx, Y, 22 * s * (0.85f + 0.15f * FMath::Sin(Now * 3.f)), WithA(GoldHi, 0.95f));

	const bool bFirst = D->SurvWatch == 0;
	const FString Title = bFirst ? FString(TEXT("The Vigil")) : FString::Printf(TEXT("Respite  -  Watch %d held"), D->SurvWatch);
	TxtGlow(Title, Cx, Y + 38 * s, 28 * s, FLinearColor(1.f, 0.95f, 0.88f), Amber, 4 * s, 1);
	const FString Blurb = bFirst ? FString(TEXT("Pick six cards to stand the watch. Every watch is five waves; every third ends on a boss."))
		: FString::Printf(TEXT("The field is frozen. Re-pick your cards, mend a pylon, then hold the line for Watch %d."), D->SurvWatch + 1);
	const float Bf = FMath::Min(11.5f * s, 11.5f * s * (W - 60 * s) / FMath::Max(TxtWidth(Blurb, 11.5f * s), 1.f));
	Txt(Blurb, Cx, Y + 62 * s, Bf, WithA(Ink, 0.8f), 1);
	const int32 Picked = D->SurvLoadout.Num(), Swaps = D->SurvSwaps();
	const FString Status = bFirst ? FString::Printf(TEXT("Cards %d/%d  -  free picks before Watch 1"), Picked, APrismDirector::SurvSlots)
		: FString::Printf(TEXT("Cards %d/%d  -  Swaps %d/%d  -  Glow %d"), Picked, APrismDirector::SurvSlots, Swaps, APrismDirector::SurvMaxSwaps, int32(D->Glow));
	Txt(Status, Cx, Y + 88 * s, 12.5f * s, Picked == APrismDirector::SurvSlots ? GoldHi : Lit(Amber, 1.1f), 1, true);

	const TArray<EUnit>& Cards = PrismData::CardUnits();
	const bool bSwapsLeft = bFirst || Swaps < APrismDirector::SurvMaxSwaps;
	for (int32 Ci = 0; Ci < Cards.Num(); ++Ci)
	{
		const FUnitDef& U = PrismData::Unit(Cards[Ci]);
		const FBox2D Rb = D->PickCardRect(Ci);
		const float Rx = float(Rb.Min.X), Ry = float(Rb.Min.Y), Rw = float(Rb.GetSize().X), Rh = float(Rb.GetSize().Y), Mx = Rx + Rw * 0.5f;
		const bool bSel = D->SurvLoadout.Contains(Ci);
		// a card outside the watch's loadout can join only while a swap (and a slot) is left
		const bool bOpen = bSel || (Picked < APrismDirector::SurvSlots && (bSwapsLeft || D->SurvRespiteBase.Contains(Ci)));
		const bool bHot = !D->bRespiteCount && !D->bAutomated && Rb.IsInside(D->Mouse);
		const FLinearColor Body = WithA(D->CardColor(Cards[Ci]), 1.f);
		if (bSel) Halo(Canvas, Rx, Ry, Rw, Rh, 10 * s, 8 * s, WithA(Gold, 0.5f));
		else if (bHot && bOpen) Halo(Canvas, Rx, Ry, Rw, Rh, 10 * s, 7 * s, WithA(Cyan, 0.3f));
		const FLinearColor Top = Mix(FLinearColor(0.06f, 0.08f, 0.13f, 0.97f), WithA(Lit(Body, 0.55f), 0.97f), bOpen ? 0.45f : 0.2f);
		RRect(Canvas, Rx, Ry, Rw, Rh, 10 * s, Top, FLinearColor(0.02f, 0.025f, 0.05f, 0.97f));
		Stroke(Canvas, Rx, Ry, Rw, Rh, 10 * s, bSel ? 2.f : 1.f, bSel ? GoldHi : WithA(Body, 0.5f), bSel ? Gold : WithA(Body, 0.15f));
		const float Py = Ry + 6 * s, Ph = 56 * s;
		UTextureRenderTarget2D* Pic = D->Portrait(Ci);
		if (Pic) DrawTexture(Pic, Rx + 6 * s, Py, Rw - 12 * s, Ph, 0.f, 0.f, 1.f, 1.f, bOpen ? FLinearColor::White : FLinearColor(0.45f, 0.45f, 0.5f), BLEND_Opaque);
		else
		{
			Disc(Canvas, Mx, Py + Ph * 0.5f, 24 * s, WithA(Body, 0.4f), WithA(Body, 0.f), false);
			Gem(Canvas, Mx, Py + Ph * 0.5f, 15 * s, Body);
		}
		const float Nf = FMath::Min(11.5f * s, 11.5f * s * (Rw - 10 * s) / FMath::Max(TxtWidth(U.Name, 11.5f * s, true), 1.f));
		Txt(U.Name, Mx, Ry + Rh - 32 * s, Nf, bHot || bSel ? FLinearColor::White : (bOpen ? Ink : WithA(Dim, 0.7f)), 1, true);
		Txt(FString::Printf(TEXT("%d"), U.Cost), Mx, Ry + Rh - 14 * s, 11 * s, bOpen ? GoldHi : WithA(Gold, 0.5f), 1, true);
		if (bSel) Gem(Canvas, Rx + Rw - 12 * s, Ry + 12 * s, 6 * s, GoldHi);
	}

	auto Btn = [&](const FBox2D& Bb, const FString& Label, const TCHAR* Key, const FLinearColor& C, bool bEnabled)
	{
		const float Bx = float(Bb.Min.X), By = float(Bb.Min.Y), Bw = float(Bb.GetSize().X), Bh = float(Bb.GetSize().Y);
		const bool bHot = bEnabled && !D->bAutomated && Bb.IsInside(D->Mouse);
		if (bHot) Halo(Canvas, Bx, By, Bw, Bh, Bh * 0.5f, 10 * s, WithA(C, 0.35f));
		Glass(Bx, By, Bw, Bh, Bh * 0.5f, s, bHot ? WithA(Lit(C, 1.2f), 0.95f) : WithA(C, bEnabled ? 0.65f : 0.25f), WithA(C, 0.2f), WithA(C, bHot ? 0.3f : 0.14f), false);
		const float Lf = FMath::Min(14 * s, 14 * s * (Bw - 64 * s) / FMath::Max(TxtWidth(Label, 14 * s, true), 1.f));
		Txt(Label, Bx + Bw * 0.5f - 16 * s, By + Bh * 0.5f, Lf, bEnabled ? (bHot ? FLinearColor::White : Lit(C, 1.15f)) : WithA(Dim, 0.6f), 1, true);
		float K = 0.f; KeyCap(Bx + Bw - 30 * s, By + Bh * 0.5f, Key, s, K);
	};
	if (!bFirst)
	{
		const FString Mend = D->bMendUsed ? FString(TEXT("Pylon mended")) : FString::Printf(TEXT("Mend a Pylon  %d"), APrismDirector::MendCost);
		Btn(D->PickBackRect(), Mend, TEXT("K"), FLinearColor(0.6f, 0.9f, 1.f), D->CanMend() && !D->bRespiteCount);
	}
	Btn(D->PickStartRect(), FString(TEXT("Hold the line")), TEXT("Enter"), Green, Picked == APrismDirector::SurvSlots && !D->bRespiteCount);

	if (D->bRespiteCount)
	{
		// the count: a big number over the grid, the panel stays readable underneath
		const int32 Left = FMath::Max(1, FMath::CeilToInt(D->RespiteTimer));
		const float Pulse = FMath::Frac(D->RespiteTimer);
		const float Rr = (54 + 10 * Pulse) * s, My = Y + H * 0.5f + 10 * s;
		Disc(Canvas, Cx, My, Rr + 14 * s, WithA(Amber, 0.28f), WithA(Amber, 0.f), false);
		Glass(Cx - Rr, My - Rr, Rr * 2.f, Rr * 2.f, Rr, s, WithA(Lit(Amber, 1.2f), 0.95f), WithA(Amber, 0.3f), WithA(Amber, 0.18f), false);
		TxtGlow(FString::FromInt(Left), Cx, My - 4 * s, 56 * s, FLinearColor(1.f, 0.97f, 0.88f), Amber, 6 * s, 1);
		Txt(TEXT("the Murk returns"), Cx, My + 34 * s, 11 * s, Lit(Amber, 1.1f), 1);
	}
}

// Board rules laid by a boss (or a trial): frozen / sealed / flooded / reversed cells, pulsing
// telegraph outlines while a cast winds up, the boss's shout and the "Interrupted!" flash.
// A rule warning's tag: the rule's glyph, its word and a whole-second countdown, centred on (Cx, Cy).
void APrismHUD::DrawRuleTag(EBoardRule R, float Cx, float Cy, float Left, const FLinearColor& C, float s)
{
	const TCHAR* Word = TEXT("RULE");
	switch (R)
	{
	case EBoardRule::Freeze:  Word = TEXT("FREEZE");  break;
	case EBoardRule::Flood:   Word = TEXT("FLOOD");   break;
	case EBoardRule::Seal:    Word = TEXT("SEAL");    break;
	case EBoardRule::Darken:  Word = TEXT("DARK");    break;
	case EBoardRule::Reverse: Word = TEXT("REVERSE"); break;
	case EBoardRule::Lock:    Word = TEXT("LOCK");    break;
	case EBoardRule::Eclipse: Word = TEXT("ECLIPSE"); break;
	case EBoardRule::Shroud:  Word = TEXT("SHROUD");  break;
	case EBoardRule::Stride:  Word = TEXT("STRIDE");  break;
	default: break;
	}
	const FString Sec = FString::Printf(TEXT("%ds"), FMath::Max(1, FMath::CeilToInt(Left)));
	const float Px = 12 * s, Ph = 22 * s;
	const float Ww = TxtWidth(Word, Px, true), Sw = TxtWidth(TEXT("00s"), Px, true);
	const float Pw = 34 * s + Ww + 8 * s + Sw + 10 * s;
	const float X = Cx - Pw * 0.5f, Y = Cy - Ph * 0.5f;
	const FLinearColor Bg(0.03f, 0.03f, 0.07f, 0.86f);
	Glass(X, Y, Pw, Ph, Ph * 0.5f, s, WithA(Lit(C, 1.3f), 0.95f), WithA(C, 0.6f), Bg, false);
	const FLinearColor G = Lit(C, 1.35f);
	const float Gx = X + 18 * s, g = 6.f * s;
	switch (R)
	{
	case EBoardRule::Freeze:   // a six-spoke flake
		for (int32 k = 0; k < 3; ++k)
		{
			const FVector2D Dv(FMath::Cos(k * PI / 3.f) * g, FMath::Sin(k * PI / 3.f) * g);
			Seg(Canvas, FVector2D(Gx, Cy) - Dv, FVector2D(Gx, Cy) + Dv, 1.8f * s, G, G, false);
		}
		break;
	case EBoardRule::Flood:    // a drop
		Disc(Canvas, Gx, Cy + 1.5f * s, g * 0.68f, G, G);
		Tri(FVector2D(Gx - g * 0.6f, Cy + 0.8f * s), FVector2D(Gx + g * 0.6f, Cy + 0.8f * s), FVector2D(Gx, Cy - g), G, G, G);
		break;
	case EBoardRule::Seal:     // a cross
		Seg(Canvas, FVector2D(Gx - g * 0.8f, Cy - g * 0.8f), FVector2D(Gx + g * 0.8f, Cy + g * 0.8f), 2.4f * s, G, G, false);
		Seg(Canvas, FVector2D(Gx - g * 0.8f, Cy + g * 0.8f), FVector2D(Gx + g * 0.8f, Cy - g * 0.8f), 2.4f * s, G, G, false);
		break;
	case EBoardRule::Darken:   // a crescent moon
		Disc(Canvas, Gx, Cy, g * 0.9f, G, G);
		Flush(Canvas);
		Disc(Canvas, Gx + g * 0.45f, Cy - g * 0.3f, g * 0.75f, WithA(Bg, 1.f), WithA(Bg, 1.f));
		break;
	case EBoardRule::Reverse:  // two chevrons pointing back
		for (int32 k = 0; k < 2; ++k)
		{
			const float Ox = Gx - g * 0.6f + k * g * 0.8f;
			Seg(Canvas, FVector2D(Ox + g * 0.5f, Cy - g * 0.7f), FVector2D(Ox, Cy), 1.8f * s, G, G, false);
			Seg(Canvas, FVector2D(Ox, Cy), FVector2D(Ox + g * 0.5f, Cy + g * 0.7f), 1.8f * s, G, G, false);
		}
		break;
	case EBoardRule::Lock:     // a padlock
		Stroke(Canvas, Gx - g * 0.5f, Cy - g * 1.f, g, g * 1.3f, g * 0.5f, 1.6f * s, G, G);
		RRect(Canvas, Gx - g * 0.8f, Cy - g * 0.15f, g * 1.6f, g * 1.1f, 1.5f * s, G, Lit(C, 1.1f));
		break;
	case EBoardRule::Eclipse:  // a sun with a dark disc sliding over its face
		Disc(Canvas, Gx, Cy, g * 0.95f, G, G);
		Flush(Canvas);
		Disc(Canvas, Gx + g * 0.3f, Cy - g * 0.15f, g * 0.8f, WithA(Bg, 1.f), WithA(Bg, 1.f));
		break;
	case EBoardRule::Shroud:   // three wavy mist lines
		for (int32 k = 0; k < 3; ++k)
		{
			const float Oy = Cy + (k - 1) * g * 0.7f;
			Seg(Canvas, FVector2D(Gx - g, Oy), FVector2D(Gx - g * 0.3f, Oy - g * 0.25f), 1.6f * s, G, G, false);
			Seg(Canvas, FVector2D(Gx - g * 0.3f, Oy - g * 0.25f), FVector2D(Gx + g * 0.3f, Oy + g * 0.25f), 1.6f * s, G, G, false);
			Seg(Canvas, FVector2D(Gx + g * 0.3f, Oy + g * 0.25f), FVector2D(Gx + g, Oy), 1.6f * s, G, G, false);
		}
		break;
	case EBoardRule::Stride:   // two stacked chevrons: it steps across lanes
		for (int32 k = 0; k < 2; ++k)
		{
			const float Oy = Cy - g * 0.6f + k * g * 0.8f;
			Seg(Canvas, FVector2D(Gx - g * 0.7f, Oy), FVector2D(Gx, Oy + g * 0.5f), 1.8f * s, G, G, false);
			Seg(Canvas, FVector2D(Gx, Oy + g * 0.5f), FVector2D(Gx + g * 0.7f, Oy), 1.8f * s, G, G, false);
		}
		break;
	default: break;
	}
	Flush(Canvas);
	Txt(Word, X + 30 * s, Cy, Px, G, 0, true, 0.8f);
	TxtMono(Sec, X + Pw - 10 * s, Cy, Px, FLinearColor(1.f, 0.97f, 0.9f), 2, true, 0.8f);
}

void APrismHUD::DrawLockTelegraphs(APrismDirector* D, float s)
{
	// a pending Lock rings the card it will lock: the tray card, or on a belt run every belt slot that holds it.
	// Drawn after the top bar so the ring and its tag sit on top of the cards rather than under them.
	const FLinearColor C(1.f, 0.8f, 0.3f);
	const float Pulse = 0.5f + 0.5f * FMath::Sin(Now * 9.f);
	const FLinearColor Ck = WithA(Lit(C, 1.2f), 0.55f + 0.45f * Pulse);
	FVector2D Sum(0, 0); int32 N = 0; float Left = 0.f;
	for (const FRuleTile& T : D->BoardRules)
	{
		if (T.Rule != EBoardRule::Lock || T.Telegraph <= 0.f || T.Col < 0) continue;
		TArray<FBox2D> Boxes;
		if (D->bBelt) { for (int32 i = 0; i < D->Belt.Num(); ++i) if (D->Belt[i].Card == T.Col) Boxes.Add(D->BeltCardRect(i)); }
		else Boxes.Add(D->CardRect(T.Col));
		for (const FBox2D& Bx : Boxes)
		{
			const float X = Bx.Min.X, Y = Bx.Min.Y, W = Bx.Max.X - Bx.Min.X, H = Bx.Max.Y - Bx.Min.Y;
			Halo(Canvas, X, Y, W, H, 10 * s, (6.f + 6.f * Pulse) * s, WithA(C, 0.5f));
			Stroke(Canvas, X - 2 * s, Y - 2 * s, W + 4 * s, H + 4 * s, 11 * s, 2.5f * s, Ck, WithA(C, 0.7f));
			Sum += FVector2D(Bx.GetCenter().X, Bx.Max.Y + 16 * s); N++; Left = FMath::Max(Left, T.Telegraph);
		}
	}
	if (N > 0) DrawRuleTag(EBoardRule::Lock, Sum.X / N, Sum.Y / N, Left, C, s);
}

void APrismHUD::DrawRules(APrismDirector* D, float s)
{
	const bool bAny = D->BoardRules.Num() > 0 || D->Vents.Num() > 0 || D->BossShoutLeft > 0.f || D->InterruptLeft > 0.f;
	if (!bAny) return;
	auto RuleCol = [](EBoardRule R)
	{
		switch (R)
		{
		case EBoardRule::Freeze:  return FLinearColor(0.62f, 0.9f, 1.f);
		case EBoardRule::Flood:   return FLinearColor(0.25f, 0.55f, 1.f);
		case EBoardRule::Seal:    return FLinearColor(1.f, 0.36f, 0.58f);   // rose: kept well apart from Darken's indigo
		case EBoardRule::Lock:    return FLinearColor(1.f, 0.8f, 0.3f);
		case EBoardRule::Darken:  return FLinearColor(0.45f, 0.3f, 0.8f);
		case EBoardRule::Reverse: return FLinearColor(1.f, 0.55f, 0.2f);
		case EBoardRule::Eclipse: return FLinearColor(1.f, 0.7f, 0.2f);
		case EBoardRule::Shroud:  return FLinearColor(0.7f, 0.74f, 0.78f);
		case EBoardRule::Stride:  return FLinearColor(0.3f, 0.95f, 0.85f);
		default:                  return FLinearColor::White;
		}
	};
	// projected corners of a block of cells (rows R0..R1, cols C0..C1 inclusive)
	auto Corners = [D](int32 R0, int32 R1, int32 C0, int32 C1, FVector2D Out[4])
	{
		const float x0 = C0 * Tile, x1 = (C1 + 1) * Tile, y0 = R0 * Lane, y1 = (R1 + 1) * Lane;
		return D->ProjectToScreen(FVector(x0, y0, 3), Out[0]) && D->ProjectToScreen(FVector(x1, y0, 3), Out[1])
			&& D->ProjectToScreen(FVector(x1, y1, 3), Out[2]) && D->ProjectToScreen(FVector(x0, y1, 3), Out[3]);
	};
	auto Span = [D](const FRuleTile& T, int32& R0, int32& R1, int32& C0, int32& C1)
	{
		R0 = T.Row < 0 ? 0 : T.Row; R1 = T.Row < 0 ? Rows - 1 : T.Row;
		C0 = T.Col < 0 ? 0 : T.Col; C1 = T.Col < 0 ? D->FieldCols - 1 : T.Col;
		if (T.Rule == EBoardRule::Shroud) C1 = D->FieldCols - 1;   // a shroud covers from its edge to the board's end
	};
	const float Pulse = 0.5f + 0.5f * FMath::Sin(Now * 9.f);

	// rules in force: tint the cells they hold
	for (const FRuleTile& T : D->BoardRules)
	{
		if (T.Telegraph > 0.f || T.Rule == EBoardRule::Lock || T.Rule == EBoardRule::Darken || T.Rule == EBoardRule::None) continue;
		if (T.Rule == EBoardRule::Shroud || T.Rule == EBoardRule::Stride) continue;   // the shroud is drawn as fog; a stride's seals draw as Seal
		const FLinearColor C = RuleCol(T.Rule);
		int32 R0, R1, C0, C1; Span(T, R0, R1, C0, C1);
		if (T.Rule == EBoardRule::Eclipse)
		{
			// the sky goes dim over the eclipsed rows: a dusky band with an amber rim
			const FLinearColor Dusk(0.05f, 0.03f, 0.08f, 1.f);
			for (int32 r = R0; r <= R1; ++r)
			{
				FVector2D P[4];
				if (!Corners(r, r, C0, C1, P)) continue;
				Quad(P[0], P[1], P[2], P[3], WithA(Dusk, 0.3f), WithA(Dusk, 0.3f), WithA(Dusk, 0.3f), WithA(Dusk, 0.3f));
				Flush(Canvas);
				const FLinearColor Ce = WithA(C, 0.35f);
				Seg(Canvas, P[0], P[1], 2.f * s, Ce, Ce, false);
				Seg(Canvas, P[3], P[2], 2.f * s, Ce, Ce);
			}
			continue;
		}
		for (int32 r = R0; r <= R1; ++r)
		{
			if (T.Rule == EBoardRule::Flood && D->IsWater(r)) continue;   // a pool lane already reads as water
			FVector2D P[4];
			if (T.Rule == EBoardRule::Reverse)
			{
				if (!Corners(r, r, C0, C1, P)) continue;
				Quad(P[0], P[1], P[2], P[3], WithA(C, 0.f), WithA(C, 0.16f), WithA(C, 0.16f), WithA(C, 0.f));
				Flush(Canvas);
				// chevrons sliding back toward the keep: the row now fires the other way
				for (int32 k = 0; k < 4; ++k)
				{
					const float Fx = (C1 + 1) * Tile * (1.f - FMath::Frac(Now * 0.25f + k * 0.25f));
					FVector2D A, Bp, Cp;
					if (!D->ProjectToScreen(FVector(Fx, LaneY(r) - Lane * 0.22f, 4), A) || !D->ProjectToScreen(FVector(Fx - 26.f, LaneY(r), 4), Bp)
						|| !D->ProjectToScreen(FVector(Fx, LaneY(r) + Lane * 0.22f, 4), Cp)) continue;
					const FLinearColor Ck = WithA(C, 0.55f);
					Seg(Canvas, A, Bp, 3.f * s, Ck, Ck, false);
					Seg(Canvas, Bp, Cp, 3.f * s, Ck, Ck, false);
				}
				Flush(Canvas);
				continue;
			}
			for (int32 c = C0; c <= C1; ++c)
			{
				if (!Corners(r, r, c, c, P)) continue;
				if (T.Rule == EBoardRule::Freeze)
				{
					const FDefender& Df = D->Grid[r][c];
					if (Df.Type == EUnit::None || Df.FrozenLeft <= 0.f) continue;
					Quad(P[0], P[1], P[2], P[3], WithA(C, 0.34f), WithA(C, 0.22f), WithA(C, 0.34f), WithA(FLinearColor::White, 0.3f));
					Flush(Canvas);
					const FVector2D Mid = (P[0] + P[2]) * 0.5f;
					Twinkle(Canvas, Mid.X + 14 * s, Mid.Y - 10 * s, 7 * s, WithA(FLinearColor(0.85f, 0.98f, 1.f), 0.9f));
					const FString Left = FString::Printf(TEXT("%ds"), FMath::CeilToInt(Df.FrozenLeft));
					const float Pw = TxtWidth(Left, 11 * s, true) + 12 * s;
					Glass(Mid.X - Pw * 0.5f, Mid.Y + 8 * s, Pw, 17 * s, 8.5f * s, s, WithA(C, 0.9f), WithA(Cyan, 0.6f), FLinearColor(0.05f, 0.12f, 0.2f, 0.75f), false);
					Txt(Left, Mid.X, Mid.Y + 16.5f * s, 11 * s, FLinearColor(0.88f, 0.98f, 1.f), 1, true, 0.8f);
				}
				else if (T.Rule == EBoardRule::Seal && T.Owner == APrismDirector::CausewaySealOwner)
				{
					// a Driftspan broken column: a dark gap of open sea with a pale rim, not a cast seal
					const FLinearColor Sea(0.03f, 0.09f, 0.16f, 1.f), Rim(0.78f, 0.86f, 0.92f, 1.f);
					const float Wv = 0.04f * FMath::Sin(Now * 1.6f + r);
					Quad(P[0], P[1], P[2], P[3], WithA(Sea, 0.42f + Wv), WithA(Sea, 0.42f - Wv), WithA(Sea, 0.42f + Wv), WithA(Sea, 0.5f));
					Flush(Canvas);
					const FLinearColor Re = WithA(Rim, 0.4f);
					Seg(Canvas, P[0], P[3], 2.f * s, Re, Re, false);
					Seg(Canvas, P[1], P[2], 2.f * s, Re, Re);
				}
				else if (T.Rule == EBoardRule::Seal && T.Owner == APrismDirector::ReliquarySealOwner)
				{
					// content breadth: the level's Reliquary - a warm gold tile with a slow-breathing gem and its name, not a cast seal
					const float Br = 0.5f + 0.5f * FMath::Sin(Now * 2.2f);
					Quad(P[0], P[1], P[2], P[3], WithA(Gold, 0.16f + 0.06f * Br), WithA(Gold, 0.16f + 0.06f * Br), WithA(Gold, 0.24f), WithA(Gold, 0.24f));
					Flush(Canvas);
					const FLinearColor Re = WithA(Lit(Gold, 1.2f), 0.6f + 0.3f * Br);
					for (int32 k = 0; k < 4; ++k) Seg(Canvas, P[k], P[(k + 1) % 4], 2.2f * s, Re, Re, false);
					Flush(Canvas);
					const FVector2D Mid = (P[0] + P[1] + P[2] + P[3]) * 0.25f;
					Twinkle(Canvas, Mid.X, Mid.Y - 6 * s, 14 * s * (0.8f + 0.2f * Br), WithA(GoldHi, 0.7f));
					Gem(Canvas, Mid.X, Mid.Y - 6 * s, 9 * s, Gold);
					const FString Word = TEXT("RELIQUARY");
					const float Pw = TxtWidth(Word, 9 * s, true) + 12 * s;
					Glass(Mid.X - Pw * 0.5f, Mid.Y + 9 * s, Pw, 15 * s, 7.5f * s, s, WithA(Gold, 0.9f), WithA(Gold, 0.4f), FLinearColor(0.08f, 0.06f, 0.02f, 0.8f), false);
					Txt(Word, Mid.X, Mid.Y + 16.5f * s, 9 * s, GoldHi, 1, true, 0.8f);
				}
				else if (T.Rule == EBoardRule::Seal)
				{
					Quad(P[0], P[1], P[2], P[3], WithA(C, 0.3f), WithA(C, 0.3f), WithA(C, 0.3f), WithA(C, 0.3f));
					Flush(Canvas);
					const FLinearColor Cx = WithA(Lit(C, 1.25f), 0.85f);
					const FVector2D A = FMath::Lerp(P[0], P[2], 0.2f), Bq = FMath::Lerp(P[0], P[2], 0.8f);
					const FVector2D Cq = FMath::Lerp(P[1], P[3], 0.2f), Dq = FMath::Lerp(P[1], P[3], 0.8f);
					Seg(Canvas, A, Bq, 4.f * s, Cx, Cx, false);
					Seg(Canvas, Cq, Dq, 4.f * s, Cx, Cx);
				}
				else if (T.Rule == EBoardRule::Flood)
				{
					const float Wv = 0.03f * FMath::Sin(Now * 2.f + c);
					Quad(P[0], P[1], P[2], P[3], WithA(C, 0.3f + Wv), WithA(C, 0.24f - Wv), WithA(C, 0.3f + Wv), WithA(C, 0.36f));
					Flush(Canvas);
				}
			}
		}
	}

	// Emberwaste vents: a low ember glow on each vent, and in the last seconds before a flare a pulsing
	// outline plus a FLARE tag with the seconds to go (the warning reads by word and count, not hue alone)
	{
		const FLinearColor Ember(1.f, 0.42f, 0.12f);
		for (const APrismDirector::FVent& V : D->Vents)
		{
			FVector2D P[4];
			if (!Corners(V.Row, V.Row, V.Col, V.Col, P)) continue;
			const bool bWarn = D->VentWarning(V);
			const float Gl = bWarn ? 0.18f + 0.22f * Pulse : 0.12f;
			Quad(P[0], P[1], P[2], P[3], WithA(Ember, Gl * 0.6f), WithA(Ember, Gl * 0.6f), WithA(Ember, Gl), WithA(Ember, Gl));
			Flush(Canvas);
			if (!bWarn) continue;
			const FLinearColor Ck = WithA(Lit(Ember, 1.25f), 0.55f + 0.45f * Pulse);
			for (int32 k = 0; k < 4; ++k)
			{
				Seg(Canvas, P[k], P[(k + 1) % 4], 8.f * s, WithA(Ember, 0.22f * Pulse), WithA(Ember, 0.22f * Pulse), false);
				Seg(Canvas, P[k], P[(k + 1) % 4], 2.6f * s, Ck, Ck, false);
			}
			Flush(Canvas);
			const FVector2D Mid = (P[0] + P[1] + P[2] + P[3]) * 0.25f;
			const FString Word = TEXT("FLARE"), Sec = FString::Printf(TEXT("%ds"), FMath::Max(1, FMath::CeilToInt(V.Cycle)));
			const float Px = 12 * s, Ph = 22 * s;
			const float Pw = 30 * s + TxtWidth(Word, Px, true) + 8 * s + TxtWidth(TEXT("00s"), Px, true) + 10 * s;
			const float X = Mid.X - Pw * 0.5f, Y = Mid.Y - Ph * 0.5f;
			Glass(X, Y, Pw, Ph, Ph * 0.5f, s, WithA(Lit(Ember, 1.3f), 0.95f), WithA(Ember, 0.6f), FLinearColor(0.07f, 0.03f, 0.02f, 0.86f), false);
			// a small flame: a bright core over a wider ember disc
			Disc(Canvas, X + 16 * s, Y + Ph * 0.55f, 5.5f * s, WithA(Ember, 0.9f), Lit(Ember, 1.2f));
			Disc(Canvas, X + 16 * s, Y + Ph * 0.45f, 2.8f * s, FLinearColor(1.f, 0.92f, 0.6f), FLinearColor(1.f, 0.92f, 0.6f));
			Flush(Canvas);
			Txt(Word, X + 28 * s, Mid.Y, Px, Lit(Ember, 1.35f), 0, true, 0.8f);
			TxtMono(Sec, X + Pw - 10 * s, Mid.Y, Px, FLinearColor(1.f, 0.97f, 0.9f), 2, true, 0.8f);
		}
	}

	// telegraphs: a pulsing outline where the cast will land, and one tag per rule and row that names it
	// (glyph, word, seconds to go) so a warning never relies on its hue alone
	struct FTag { EBoardRule Rule; int32 Row; FVector2D Sum; int32 N; float Left; };
	TArray<FTag> RuleTags;
	auto AddTag = [&RuleTags](EBoardRule R, int32 Row, const FVector2D& At, float Left)
	{
		for (FTag& G : RuleTags) if (G.Rule == R && G.Row == Row) { G.Sum += At; G.N++; G.Left = FMath::Max(G.Left, Left); return; }
		RuleTags.Add({ R, Row, At, 1, Left });
	};
	for (const FRuleTile& T : D->BoardRules)
	{
		if (T.Telegraph <= 0.f) continue;
		const FLinearColor C = RuleCol(T.Rule);
		const FLinearColor Ck = WithA(Lit(C, 1.2f), 0.55f + 0.45f * Pulse);
		if (T.Rule == EBoardRule::Lock) continue;   // drawn by DrawLockTelegraphs, above the top bar that holds the cards
		int32 R0, R1, C0, C1; Span(T, R0, R1, C0, C1);
		FVector2D P[4];
		if (!Corners(R0, R1, C0, C1, P)) continue;
		AddTag(T.Rule, T.Row, (P[0] + P[1] + P[2] + P[3]) * 0.25f, T.Telegraph);
		Quad(P[0], P[1], P[2], P[3], WithA(C, 0.1f * Pulse), WithA(C, 0.1f * Pulse), WithA(C, 0.1f * Pulse), WithA(C, 0.1f * Pulse));
		Flush(Canvas);
		for (int32 k = 0; k < 4; ++k)
		{
			Seg(Canvas, P[k], P[(k + 1) % 4], 8.f * s, WithA(C, 0.2f * Pulse), WithA(C, 0.2f * Pulse), false);
			Seg(Canvas, P[k], P[(k + 1) % 4], 2.6f * s, Ck, Ck, false);
		}
		Flush(Canvas);
	}
	for (const FTag& G : RuleTags)
	{
		const FLinearColor C = RuleCol(G.Rule);
		const FVector2D At = G.Sum / float(G.N);
		DrawRuleTag(G.Rule, At.X, At.Y, G.Left, C, s);
	}

	// the boss's shout while it winds up, then "Interrupted!" if the cast was broken
	const float Cx = Canvas->ClipX * 0.5f;
	if (D->BossShoutLeft > 0.f && !D->BossShout.IsEmpty())
	{
		const float A = FMath::Clamp(D->BossShoutLeft / 0.35f, 0.f, 1.f);
		const float Pw = TxtWidth(D->BossShout, 18 * s, true) + 48 * s, Ph = 38 * s;
		const float Ty = CenterTop[CsShout] >= 0.f ? CenterTop[CsShout] + Ph * 0.5f : Canvas->ClipY * 0.3f + 44 * s;
		NoteCenter(D, Cx - Pw * 0.5f, Ty - Ph * 0.5f, Pw, Ph);
		Glass(Cx - Pw * 0.5f, Ty - Ph * 0.5f, Pw, Ph, Ph * 0.5f, s, WithA(Violet, 0.9f * A), WithA(Red, 0.7f * A), FLinearColor(0.08f, 0.02f, 0.1f, 0.7f * A));
		TxtGlow(D->BossShout, Cx, Ty, 18 * s, WithA(FLinearColor(1.f, 0.86f, 0.95f), A), WithA(Violet, 0.6f * A), 6 * s, 1);
	}
	if (D->InterruptLeft > 0.f)
	{
		const float A = FMath::Clamp(D->InterruptLeft / 0.4f, 0.f, 1.f);
		const FString Msg = TEXT("Interrupted!");
		const float Pw = TxtWidth(Msg, 20 * s, true) + 52 * s, Ph = 40 * s;
		const float Y2 = CenterTop[CsInterrupt] >= 0.f ? CenterTop[CsInterrupt] + Ph * 0.5f : Canvas->ClipY * 0.3f + 44 * s;
		NoteCenter(D, Cx - Pw * 0.5f, Y2 - Ph * 0.5f, Pw, Ph);
		Glass(Cx - Pw * 0.5f, Y2 - Ph * 0.5f, Pw, Ph, Ph * 0.5f, s, WithA(GoldHi, A), WithA(Gold, 0.8f * A), FLinearColor(0.12f, 0.08f, 0.01f, 0.7f * A));
		TxtGlow(Msg, Cx, Y2, 20 * s, WithA(GoldHi, A), WithA(Gold, 0.7f * A), 8 * s, 1);
	}
}

// Greyveil: a bank of mist rolls over the far columns, so the Murk is only seen once it is close.
void APrismHUD::DrawFog(APrismDirector* D, float s)
{
	// Darken (a boss rule) takes priority over Greyveil: a dark veil with holes where light reaches
	bool bDark = false;
	for (int32 r = 0; r < Rows && !bDark; ++r) bDark = D->HasRule(EBoardRule::Darken, r);
	if (bDark)
	{
		const float Step = 0.5f;
		const int32 NX = FMath::CeilToInt((D->FieldCols + 2.f) / Step) + 1, NY = Rows * 2 + 1;
		TArray<FVector2D> Pts; Pts.SetNum(NX * NY);
		TArray<float> Al; Al.SetNum(NX * NY);
		TArray<bool> Ok; Ok.SetNum(NX * NY);
		const FLinearColor Night(0.02f, 0.01f, 0.06f, 1.f);
		for (int32 j = 0; j < NY; ++j)
		{
			const float RowF = -0.5f + j * Step;
			// how dark this line is: blend the two lanes it sits between
			const int32 Ra = FMath::Clamp(FMath::FloorToInt(RowF), 0, Rows - 1), Rb = FMath::Clamp(FMath::CeilToInt(RowF), 0, Rows - 1);
			const float Fr = FMath::Clamp(RowF - FMath::FloorToFloat(RowF), 0.f, 1.f);
			const float Dk = FMath::Lerp(D->HasRule(EBoardRule::Darken, Ra) ? 1.f : 0.f, D->HasRule(EBoardRule::Darken, Rb) ? 1.f : 0.f, Fr);
			for (int32 i = 0; i < NX; ++i)
			{
				const float Tx = -0.5f + i * Step;
				float Lt = 0.f;
				for (const APrismDirector::FLight& L : D->Lights)
				{
					const float Dx = Tx - L.X, Dy = RowF - L.Row, Dist = FMath::Sqrt(Dx * Dx + Dy * Dy);
					Lt = FMath::Max(Lt, 1.f - FMath::SmoothStep(0.6f * L.Radius, L.Radius, Dist));
				}
				const int32 Rn = FMath::Clamp(FMath::RoundToInt(RowF), 0, Rows - 1);
				if (D->Pylon[Rn] && Tx < 1.f) Lt = 1.f;
				const int32 k = j * NX + i;
				Al[k] = 0.82f * Dk * (1.f - Lt);
				Ok[k] = D->ProjectToScreen(FVector(Tx * Tile, (RowF + 0.5f) * Lane, 70.f), Pts[k]);
			}
		}
		for (int32 j = 0; j + 1 < NY; ++j)
			for (int32 i = 0; i + 1 < NX; ++i)
			{
				const int32 a = j * NX + i, b = a + 1, c = a + NX + 1, d = a + NX;
				if (!(Ok[a] && Ok[b] && Ok[c] && Ok[d])) continue;
				if (Al[a] + Al[b] + Al[c] + Al[d] <= 0.004f) continue;
				Quad(Pts[a], Pts[b], Pts[c], Pts[d], WithA(Night, Al[a]), WithA(Night, Al[b]), WithA(Night, Al[c]), WithA(Night, Al[d]));
			}
		Flush(Canvas);
		return;
	}
	const int32 FogEdge = D->FogEdgeCol();   // the Fog board's own bank, pulled nearer by a live Shroud
	if (FogEdge >= D->FieldCols) return;
	const float X0 = float(FogEdge) * Tile, X1 = float(D->FieldCols) * Tile + 260.f;
	const float Y0 = -80.f, Y1 = Rows * Lane + 80.f, Z = 70.f;
	FVector2D A, B, C, E;
	if (!D->ProjectToScreen(FVector(X0 - 60.f, Y0, Z), A) || !D->ProjectToScreen(FVector(X1, Y0, Z), B)
		|| !D->ProjectToScreen(FVector(X1, Y1, Z), C) || !D->ProjectToScreen(FVector(X0 - 60.f, Y1, Z), E)) return;
	const FLinearColor Mist(0.6f, 0.64f, 0.66f, 1.f);
	// soft leading edge one tile wide, then solid mist to the board's end
	FVector2D Am, Em;
	D->ProjectToScreen(FVector(X0 + 60.f, Y0, Z), Am);
	D->ProjectToScreen(FVector(X0 + 60.f, Y1, Z), Em);
	Quad(A, Am, Em, E, WithA(Mist, 0.f), WithA(Mist, 0.9f), WithA(Mist, 0.9f), WithA(Mist, 0.f));
	Quad(Am, B, C, Em, WithA(Mist, 0.9f), WithA(Mist, 0.93f), WithA(Mist, 0.93f), WithA(Mist, 0.9f));
	// a fringe of drifting wisps so the edge breathes instead of sitting as a hard band
	for (int32 i = 0; i < 18; ++i)
	{
		const float Ty = FMath::Lerp(Y0, Y1, (i + 0.5f) / 18.f);
		const float Tx = X0 - 20.f + FMath::Sin(Now * 0.35f + i * 1.9f) * 45.f;
		FVector2D Sc;
		if (!D->ProjectToScreen(FVector(Tx, Ty, Z), Sc)) continue;
		Disc(Canvas, Sc.X, Sc.Y, (34.f + 14.f * FMath::Sin(Now * 0.5f + i)) * s, WithA(Mist, 0.45f), WithA(Mist, 0.f), false);
	}
	Flush(Canvas);
}

// ---------------------------------------------------------------- trials and curios

void APrismHUD::DrawGoal(APrismDirector* D, float s)
{
	const FLevelDef* L = D->GoalLevel();
	if (!L || D->Phase != EPhase::Playing) return;
	auto Fit = [&](const FString& Str, float Px, float Room, bool bBold) { return FMath::Min(Px, Px * Room / FMath::Max(TxtWidth(Str, Px, bBold), 1.f)); };
	const FString Name = PrismData::GoalName(L->Goal), Text = PrismData::GoalText(*L);
	// the start card: the level's objective, centred, until the first few seconds have passed
	if (CenterTop[CsGoal] >= 0.f)
	{
		const float Wd = Canvas->ClipX, A = FMath::Clamp((GoalCardSecs - D->RunTime) / 0.6f, 0.f, 1.f);
		const FString Head = FString::Printf(TEXT("Objective: %s"), *Name);
		const float Bw = FMath::Min(FMath::Max(TxtWidth(Head, 20 * s, true), TxtWidth(Text, 12.5f * s, false)) + 90 * s, Wd - 40 * s), Bh = 66 * s;
		const float X = Wd * 0.5f - Bw * 0.5f, Y = CenterTop[CsGoal];
		Glass(X, Y, Bw, Bh, 16 * s, s, WithA(Gold, 0.85f * A), WithA(Gold, 0.3f * A), WithA(Gold, 0.14f * A));
		Gem(Canvas, X + 24 * s, Y + 22 * s, 6.5f * s, WithA(GoldHi, A));
		Gem(Canvas, X + Bw - 24 * s, Y + 22 * s, 6.5f * s, WithA(GoldHi, A));
		Twinkle(Canvas, X + 24 * s, Y + 22 * s, 11 * s * (0.75f + 0.25f * FMath::Sin(Now * 3.f)), WithA(GoldHi, 0.8f * A));
		Txt(Head, Wd * 0.5f, Y + 22 * s, Fit(Head, 20 * s, Bw - 90 * s, true), WithA(GoldHi, A), 1, true);
		Txt(Text, Wd * 0.5f, Y + 47 * s, Fit(Text, 12.5f * s, Bw - 40 * s, false), WithA(Ink, A), 1);
		NoteCenter(D, X, Y, Bw, Bh);
	}
	// the in-run pill under the wave panel: the objective and, where it counts, how it stands
	const float X0 = D->ProgressPanelLeftX() + 12 * s, X1 = X0 + 290 * s, Py = 234 * s, Ch = 24 * s, Cw = X1 - X0 + 24 * s;
	const FString Lbl = D->GoalProgress();
	bool bWarn = false;
	if (L->Goal == ELevelGoal::Cap) bWarn = D->DefenderCount() >= L->GoalValue;
	else if (L->Goal == ELevelGoal::Fusions) bWarn = D->Fusions < L->GoalValue && D->Wave >= D->TotalWaves - 1;
	const float Pulse = bWarn ? 0.5f + 0.5f * FMath::Sin(Now * 6.f) : 0.f;
	const FLinearColor C = Mix(Gold, FLinearColor::White, 0.25f * Pulse);
	Glass(X0 - 12 * s, Py, Cw, Ch, Ch * 0.5f, s, WithA(C, 0.75f), WithA(C, 0.2f), WithA(C, 0.14f + 0.1f * Pulse), false);
	Gem(Canvas, X0 + 4 * s, Py + Ch * 0.5f, 4.5f * s, C);
	Txt(Lbl, X0 + 14 * s, Py + Ch * 0.5f, Fit(Lbl, 11 * s, Cw - 34 * s, true), bWarn ? GoldHi : Ink, 0, true);
}

void APrismHUD::DrawTrial(APrismDirector* D, float s)
{
	const FTrialDef* T = D->CurTrial();
	if (!T || D->Phase != EPhase::Playing) return;
	// everything sits under the wave panel (and its next-wave chip), in the same glass
	const float X0 = D->ProgressPanelLeftX() + 12 * s, X1 = X0 + 290 * s;
	float Py = 234 * s;
	auto PillAt = [&](const FString& Lbl, const FLinearColor& C, float Pulse)
	{
		const float Ch = 24 * s, Cw = X1 - X0 + 24 * s;
		const FLinearColor Cc = Mix(C, FLinearColor::White, 0.25f * Pulse);
		Glass(X0 - 12 * s, Py, Cw, Ch, Ch * 0.5f, s, WithA(Cc, 0.75f), WithA(Cc, 0.2f), WithA(Cc, 0.14f + 0.1f * Pulse), false);
		Gem(Canvas, X0 + 4 * s, Py + Ch * 0.5f, 4.5f * s, Cc);
		Txt(Lbl, X0 + 14 * s, Py + Ch * 0.5f, 11 * s, Ink, 0, true);
		Py += Ch + 6 * s;
	};

	if (T->Curio == ECurio::Kilnwork && D->KilnGoal.Num() > 0)
	{
		// the kiln's order: each fusion it wants, how many are fired, and the clock until it goes cold
		const FLinearColor Ember(1.f, 0.62f, 0.3f, 1.f);
		const int32 N = D->KilnGoal.Num();
		const float Ph = (36 + 20 * N) * s;
		Glass(X0 - 12 * s, Py, X1 - X0 + 24 * s, Ph, 14 * s, s, RimTop, RimBot, WithA(Ember, 0.12f));
		Gem(Canvas, X0 + 5 * s, Py + 17 * s, 6 * s, Ember);
		Txt(TEXT("KILN ORDER"), X0 + 16 * s, Py + 17 * s, 12.5f * s, Ember, 0, true);
		const int32 Secs = FMath::CeilToInt(D->TrialTimer);
		const bool bLate = D->TrialTimer < 30.f;
		TxtMono(FString::Printf(TEXT("%d:%02d"), Secs / 60, Secs % 60), X1, Py + 17 * s, 14 * s,
			bLate ? Mix(Red, Ink, 0.35f + 0.35f * FMath::Sin(Now * 8.f)) : Ink, 2, true);
		for (int32 i = 0; i < N; ++i)
		{
			const int32 Have = D->KilnHave.IsValidIndex(i) ? D->KilnHave[i] : 0;
			const int32 Need = D->KilnNeed.IsValidIndex(i) ? D->KilnNeed[i] : 1;
			const bool bDone = Have >= Need;
			const float Ry = Py + (38 + 20 * i) * s;
			const FLinearColor C = bDone ? Green : Ink;
			Gem(Canvas, X0 + 5 * s, Ry, 4 * s, bDone ? Green : Dim);
			Txt(PrismData::Unit(D->KilnGoal[i]).Name, X0 + 16 * s, Ry, 11.5f * s, C, 0, bDone);
			TxtMono(FString::Printf(TEXT("%d / %d"), FMath::Min(Have, Need), Need), X1, Ry, 11.5f * s, C, 2, true);
		}
		Py += Ph + 6 * s;
	}
	else if (T->Curio == ECurio::Shiftlight)
	{
		const FLinearColor C(0.55f, 0.85f, 1.f, 1.f);
		const bool bWarn = D->ShiftTimer <= APrismDirector::ShiftTelegraph;
		if (bWarn)
		{
			// the turn is telegraphed: an arrow at each lane's keep end shows where its defenders go (the last row wraps to the top)
			const float A = 0.6f + 0.4f * FMath::Sin(Now * 10.f);
			for (int32 r = 0; r < Rows; ++r)
			{
				FVector2D P0, P1;
				const float Ax = -0.38f * Tile;
				if (!D->ProjectToScreen(FVector(Ax, LaneY(r) - Lane * 0.3f, 12.f), P0) || !D->ProjectToScreen(FVector(Ax, LaneY(r) + Lane * 0.3f, 12.f), P1)) continue;
				const FVector2D Dir = (P1 - P0).GetSafeNormal(), Nrm(-Dir.Y, Dir.X);
				const FLinearColor Ca = WithA(r == Rows - 1 ? Gold : C, A);
				const FVector2D Base = P1 - Dir * 10.f * s;
				Seg(Canvas, P0, Base, 3.5f * s, WithA(Ca, 0.3f * A), Ca, false);
				Tri(Base + Nrm * 8.f * s, Base - Nrm * 8.f * s, P1 + Dir * 2.f * s, Ca, Ca, Lit(Ca, 1.3f));
			}
			Flush(Canvas);
		}
		const int32 In = FMath::Max(0, FMath::CeilToInt(D->ShiftTimer));
		PillAt(bWarn ? FString::Printf(TEXT("The Keep turns in %d!"), In) : FString::Printf(TEXT("Shiftlight - rows turn in %ds"), In),
			bWarn ? Gold : C, bWarn ? 0.5f + 0.5f * FMath::Sin(Now * 8.f) : 0.f);
	}
	else if (T->Curio == ECurio::Mirrorglass)
		PillAt(FString::Printf(TEXT("Mirrorglass - mirrored drops %d"), D->MirrorCount), FLinearColor(0.75f, 0.9f, 1.f, 1.f), 0.f);
	else if (T->Curio == ECurio::Wispwalk)
		PillAt(TEXT("Wispwalk - follow the wisp's light"), FLinearColor(0.7f, 1.f, 0.85f, 1.f), 0.f);
	else if (T->Curio == ECurio::Weavechain)
	{
		// the drop budget, and a warning once only the glove can finish the weave
		const int32 Left = FMath::Max(0, T->Par - D->WeaveDrops);
		const FLinearColor C(1.f, 0.9f, 0.55f, 1.f);
		const bool bLow = Left <= 2;
		PillAt(FString::Printf(TEXT("Weavechain - %d of %d drops left"), Left, T->Par), bLow ? Gold : C, bLow ? 0.5f + 0.5f * FMath::Sin(Now * 6.f) : 0.f);
		PillAt(FString::Printf(TEXT("Raise a %s"), *PrismData::Unit(T->Target).Name), C, 0.f);
	}
	else if (T->Curio == ECurio::PylonRelay)
	{
		// the spark itself rides the board: a soft halo, brighter while it walks, red and pulsing while a foe holds it
		const FLinearColor C(0.55f, 0.85f, 1.f, 1.f);
		const bool bHeld = D->bRelayStalled;
		const float Frac = FMath::Clamp(D->RelayHP / APrismDirector::RelayMaxHP, 0.f, 1.f);
		FVector2D P;
		if (D->RelayHP > 0.f && D->ProjectToScreen(FVector(D->RelayX * Tile, LaneY(D->RelayRow), 40.f), P))
		{
			const FLinearColor Sc = bHeld ? Mix(Red, C, 0.5f + 0.5f * FMath::Sin(Now * 10.f)) : C;
			const float R = (11.f + 3.f * FMath::Sin(Now * 5.f)) * s;
			Disc(Canvas, P.X, P.Y, R * 2.4f, WithA(Sc, 0.35f), WithA(Sc, 0.f), true);
			Disc(Canvas, P.X, P.Y, R, WithA(Lit(Sc, 1.4f), 0.95f), WithA(Sc, 0.8f));
			Gem(Canvas, P.X, P.Y, 5.f * s, WithA(FLinearColor::White, 0.9f));
			// a little ring of spark left under it
			const float Bw = 40.f * s, Bh = 5.f * s, By = P.Y + R + 6.f * s;
			RRect(Canvas, P.X - Bw * 0.5f, By, Bw, Bh, Bh * 0.5f, FLinearColor(0.02f, 0.03f, 0.07f, 0.7f), FLinearColor(0.01f, 0.02f, 0.05f, 0.7f));
			if (Frac > 0.f) RRect(Canvas, P.X - Bw * 0.5f, By, Bw * Frac, Bh, Bh * 0.5f, WithA(Lit(Sc, 1.2f), 0.95f), WithA(Sc, 0.85f));
			Flush(Canvas);
		}
		const int32 Open = D->RelayLegsNeeded();
		PillAt(FString::Printf(TEXT("Pylon Relay - leg %d/%d, spark %d%%"), FMath::Min(D->RelayLegs + 1, Open), Open, FMath::RoundToInt(100.f * Frac)),
			bHeld ? Red : C, bHeld ? 0.5f + 0.5f * FMath::Sin(Now * 8.f) : 0.f);
		if (bHeld) PillAt(TEXT("A foe holds the spark - clear its lane!"), Red, 0.5f + 0.5f * FMath::Sin(Now * 8.f));
	}
}
