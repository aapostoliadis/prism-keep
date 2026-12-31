#include "PrismAudio.h"

#include "HAL/PlatformTime.h"
#include <cmath>

// Prism Keep's sound: every effect and both music loops are synthesised here from oscillators,
// noise and envelopes. Nothing is loaded from disk.

namespace
{
	constexpr float Pi2 = 6.28318530718f;
	constexpr float SRf = float(UPrismSynthWave::SR);

	int32 Secs(float S) { return FMath::Max(1, FMath::RoundToInt(S * SRf)); }
	float Mtof(float N) { return 440.f * FMath::Pow(2.f, (N - 69.f) / 12.f); }
	float LpCoef(float Cut) { return 1.f - FMath::Exp(-Pi2 * FMath::Clamp(Cut, 10.f, SRf * 0.45f) / SRf); }
	float AD(float T, float A, float D) { return T < A ? T / A : FMath::Exp(-(T - A) / D); }

	struct FNoise
	{
		uint32 S;
		explicit FNoise(uint32 Seed = 0x9E3779B9u) : S(Seed | 1u) {}
		float operator()() { S ^= S << 13; S ^= S >> 17; S ^= S << 5; return float(S & 0xFFFFFF) / float(0x7FFFFF) - 1.f; }
	};

	// a buffer being written; music buffers wrap so tails flow into the loop start
	struct FTrack
	{
		TArray<float>& B;
		bool bWrap;
		FORCEINLINE void Add(int32 I, float V)
		{
			const int32 N = B.Num();
			if (bWrap) { B[I % N] += V; }
			else if (I < N) { B[I] += V; }
		}
	};

	// ---------------- instruments ----------------

	// FM bell / pluck
	void Bell(FTrack& T, float Start, float Note, float Gain, float Decay, float Ratio = 3.5f, float Index = 2.f)
	{
		const float F = Mtof(Note);
		const int32 S0 = Secs(Start), N = Secs(Decay * 6.f + 0.01f);
		for (int32 i = 0; i < N; ++i)
		{
			const float t = i / SRf;
			const float Mod = Index * FMath::Exp(-t / (Decay * 0.4f)) * FMath::Sin(Pi2 * F * Ratio * t);
			T.Add(S0 + i, FMath::Sin(Pi2 * F * t + Mod) * AD(t, 0.002f, Decay) * Gain);
		}
	}

	// soft detuned-saw pad
	void Pad(FTrack& T, float Start, float Dur, float Note, float Gain, float Cut = 1300.f)
	{
		const float F = Mtof(Note);
		const int32 S0 = Secs(Start), N = Secs(Dur + 1.6f);
		const float A = LpCoef(Cut);
		float P1 = 0.f, P2 = 0.37f, P3 = 0.71f, Z1 = 0.f, Z2 = 0.f;
		for (int32 i = 0; i < N; ++i)
		{
			const float t = i / SRf;
			P1 += F * 1.0012f / SRf; P1 -= FMath::FloorToFloat(P1);
			P2 += F * 0.9988f / SRf; P2 -= FMath::FloorToFloat(P2);
			P3 += F * 0.5f / SRf;    P3 -= FMath::FloorToFloat(P3);
			const float X = (2.f * P1 - 1.f) + (2.f * P2 - 1.f) + 0.6f * FMath::Sin(Pi2 * P3);
			Z1 += A * (X - Z1); Z2 += A * (Z1 - Z2);
			float Env = FMath::Min(t / 0.55f, 1.f);
			if (t > Dur) Env *= FMath::Exp(-(t - Dur) / 0.35f);
			T.Add(S0 + i, Z2 * Env * Gain * 0.4f);
		}
	}

	void Bass(FTrack& T, float Start, float Dur, float Note, float Gain)
	{
		const float F = Mtof(Note);
		const int32 S0 = Secs(Start), N = Secs(Dur + 0.2f);
		float Ph = 0.f;
		for (int32 i = 0; i < N; ++i)
		{
			const float t = i / SRf;
			Ph += F / SRf;
			float X = FMath::Sin(Pi2 * Ph) + 0.35f * FMath::Sin(2.f * Pi2 * Ph) + 0.12f * FMath::Sin(3.f * Pi2 * Ph);
			X = X / (1.f + 0.4f * FMath::Abs(X));
			float Env = FMath::Min(t / 0.006f, 1.f) * (0.65f + 0.35f * FMath::Exp(-t / 0.12f));
			if (t > Dur) Env *= FMath::Exp(-(t - Dur) / 0.035f);
			T.Add(S0 + i, X * Env * Gain);
		}
	}

	void Kick(FTrack& T, float Start, float Gain)
	{
		FNoise R(77);
		const int32 S0 = Secs(Start), N = Secs(0.5f);
		float Ph = 0.f;
		for (int32 i = 0; i < N; ++i)
		{
			const float t = i / SRf;
			Ph += (44.f + 120.f * FMath::Exp(-t / 0.035f)) / SRf;
			T.Add(S0 + i, (FMath::Sin(Pi2 * Ph) * FMath::Exp(-t / 0.17f) + R() * 0.25f * FMath::Exp(-t / 0.003f)) * Gain);
		}
	}

	void Snare(FTrack& T, float Start, float Gain, uint32 Seed = 5)
	{
		FNoise R(Seed);
		const int32 S0 = Secs(Start), N = Secs(0.35f);
		const float A = LpCoef(1400.f);
		float Z = 0.f;
		for (int32 i = 0; i < N; ++i)
		{
			const float t = i / SRf;
			const float X = R(); Z += A * (X - Z);
			T.Add(S0 + i, ((X - Z) * 0.75f * FMath::Exp(-t / 0.085f) + FMath::Sin(Pi2 * 185.f * t) * 0.5f * FMath::Exp(-t / 0.045f)) * Gain);
		}
	}

	void Hat(FTrack& T, float Start, float Gain, float Decay = 0.03f, uint32 Seed = 9)
	{
		FNoise R(Seed);
		const int32 S0 = Secs(Start), N = Secs(Decay * 7.f);
		const float A = LpCoef(7000.f);
		float Z = 0.f;
		for (int32 i = 0; i < N; ++i)
		{
			const float t = i / SRf;
			const float X = R(); Z += A * (X - Z);
			T.Add(S0 + i, (X - Z) * FMath::Exp(-t / Decay) * Gain);
		}
	}

	void Tom(FTrack& T, float Start, float Note, float Gain)
	{
		const float F = Mtof(Note);
		const int32 S0 = Secs(Start), N = Secs(0.6f);
		float Ph = 0.f;
		for (int32 i = 0; i < N; ++i)
		{
			const float t = i / SRf;
			Ph += F * (1.f + 0.6f * FMath::Exp(-t / 0.05f)) / SRf;
			T.Add(S0 + i, FMath::Sin(Pi2 * Ph) * FMath::Exp(-t / 0.2f) * Gain);
		}
	}

	void Crash(FTrack& T, float Start, float Gain)
	{
		FNoise R(4242);
		const int32 S0 = Secs(Start), N = Secs(2.2f);
		const float A = LpCoef(4200.f);
		float Z = 0.f;
		for (int32 i = 0; i < N; ++i)
		{
			const float t = i / SRf;
			const float X = R(); Z += A * (X - Z);
			T.Add(S0 + i, (X - Z) * AD(t, 0.002f, 0.55f) * Gain);
		}
	}

	// saw lead with vibrato
	void Lead(FTrack& T, float Start, float Dur, float Note, float Gain, float Cut = 2600.f)
	{
		const float F = Mtof(Note);
		const int32 S0 = Secs(Start), N = Secs(Dur + 0.25f);
		const float A = LpCoef(Cut);
		float P1 = 0.f, P2 = 0.5f, Z1 = 0.f, Z2 = 0.f;
		for (int32 i = 0; i < N; ++i)
		{
			const float t = i / SRf;
			const float Vib = 1.f + 0.0045f * FMath::Min(FMath::Max(t - 0.15f, 0.f) * 4.f, 1.f) * FMath::Sin(Pi2 * 5.5f * t);
			P1 += F * Vib * 1.003f / SRf; P1 -= FMath::FloorToFloat(P1);
			P2 += F * Vib * 0.997f / SRf; P2 -= FMath::FloorToFloat(P2);
			const float X = (2.f * P1 - 1.f) + (2.f * P2 - 1.f);
			Z1 += A * (X - Z1); Z2 += A * (Z1 - Z2);
			float Env = FMath::Min(t / 0.02f, 1.f) * (0.8f + 0.2f * FMath::Exp(-t / 0.2f));
			if (t > Dur) Env *= FMath::Exp(-(t - Dur) / 0.08f);
			T.Add(S0 + i, Z2 * Env * Gain * 0.5f);
		}
	}

	// brass-like swell with an opening filter
	void Brass(FTrack& T, float Start, float Dur, float Note, float Gain, float Bright = 1.f)
	{
		const float F = Mtof(Note);
		const int32 S0 = Secs(Start), N = Secs(Dur + 0.4f);
		float P1 = 0.f, P2 = 0.3f, Z1 = 0.f, Z2 = 0.f;
		for (int32 i = 0; i < N; ++i)
		{
			const float t = i / SRf;
			const float Vib = 1.f + 0.004f * FMath::Min(FMath::Max(t - 0.3f, 0.f) * 2.f, 1.f) * FMath::Sin(Pi2 * 5.f * t);
			P1 += F * Vib * 1.002f / SRf; P1 -= FMath::FloorToFloat(P1);
			P2 += F * Vib * 0.998f / SRf; P2 -= FMath::FloorToFloat(P2);
			const float X = (2.f * P1 - 1.f) + (2.f * P2 - 1.f);
			const float Open = FMath::Min(t / 0.12f, 1.f);
			const float A = LpCoef((300.f + 1900.f * Open * (0.65f + 0.35f * FMath::Exp(-t / 0.3f))) * Bright);
			Z1 += A * (X - Z1); Z2 += A * (Z1 - Z2);
			float Env = FMath::Min(t / 0.06f, 1.f);
			if (t > Dur) Env *= FMath::Exp(-(t - Dur) / 0.12f);
			T.Add(S0 + i, Z2 * Env * Gain * 0.5f);
		}
	}

	// noise through a moving low-pass; Cut(t) and Env(t) are lambdas
	template <typename FCut, typename FEnv>
	void NoiseSweep(FTrack& T, float Start, float Dur, float Gain, FCut Cut, FEnv Env, bool bHigh = false, uint32 Seed = 31)
	{
		FNoise R(Seed);
		const int32 S0 = Secs(Start), N = Secs(Dur);
		float Z1 = 0.f, Z2 = 0.f;
		for (int32 i = 0; i < N; ++i)
		{
			const float t = i / SRf;
			const float A = LpCoef(Cut(t));
			const float X = R();
			Z1 += A * (X - Z1); Z2 += A * (Z1 - Z2);
			T.Add(S0 + i, (bHigh ? (X - Z2) : Z2) * Env(t) * Gain);
		}
	}

	// sine with a pitch curve F(t) and envelope Env(t)
	template <typename FFreq, typename FEnv>
	void Tone(FTrack& T, float Start, float Dur, float Gain, FFreq Freq, FEnv Env, float Grit = 0.f)
	{
		const int32 S0 = Secs(Start), N = Secs(Dur);
		float Ph = 0.f;
		for (int32 i = 0; i < N; ++i)
		{
			const float t = i / SRf;
			Ph += Freq(t) / SRf; Ph -= FMath::FloorToFloat(Ph);
			float X = FMath::Sin(Pi2 * Ph);
			if (Grit > 0.f) X = X + Grit * (2.f * Ph - 1.f);
			T.Add(S0 + i, X * Env(t) * Gain);
		}
	}

	void Normalize(TArray<float>& B, float Peak)
	{
		float M = 0.f;
		for (float V : B) M = FMath::Max(M, FMath::Abs(V));
		if (M < 1e-6f) return;
		const float K = Peak / M;
		for (float& V : B) V *= K;
		// 4 ms fade-out so no clip ends with a click
		const int32 F = FMath::Min(B.Num(), Secs(0.004f));
		for (int32 i = 0; i < F; ++i) B[B.Num() - 1 - i] *= float(i) / F;
	}

	TArray<float> Blank(float Sec) { TArray<float> B; B.SetNumZeroed(Secs(Sec)); return B; }

	// ---------------- effects ----------------

	TArray<float> MakeSfx(ESfx S)
	{
		switch (S)
		{
		case ESfx::Place:
		{
			TArray<float> B = Blank(0.55f); FTrack T{ B, false };
			Tone(T, 0.f, 0.3f, 0.9f, [](float t) { return 70.f + 170.f * FMath::Exp(-t * 18.f); }, [](float t) { return AD(t, 0.002f, 0.06f); });
			NoiseSweep(T, 0.f, 0.12f, 0.5f, [](float) { return 900.f; }, [](float t) { return AD(t, 0.001f, 0.025f); });
			Bell(T, 0.035f, 88.f, 0.32f, 0.12f, 2.f, 1.2f);
			Bell(T, 0.075f, 95.f, 0.2f, 0.1f, 2.f, 1.0f);
			Normalize(B, 0.9f); return B;
		}
		case ESfx::Fuse:
		{
			TArray<float> B = Blank(1.3f); FTrack T{ B, false };
			const float Notes[] = { 74, 78, 81, 86, 90, 93 };
			for (int32 i = 0; i < 6; ++i) Bell(T, 0.06f * i, Notes[i], 0.28f, 0.22f + 0.04f * i, 3.5f, 1.6f);
			NoiseSweep(T, 0.f, 0.9f, 0.35f, [](float t) { return 500.f + 6000.f * FMath::Min(t / 0.5f, 1.f); }, [](float t) { return AD(t, 0.25f, 0.18f); }, true);
			Tone(T, 0.f, 0.7f, 0.25f, [](float t) { return 220.f + 440.f * FMath::Min(t / 0.4f, 1.f); }, [](float t) { return AD(t, 0.05f, 0.2f); });
			Normalize(B, 0.85f); return B;
		}
		case ESfx::Shoot:
		{
			TArray<float> B = Blank(0.18f); FTrack T{ B, false };
			Tone(T, 0.f, 0.18f, 0.8f, [](float t) { return 470.f + 700.f * FMath::Exp(-t * 32.f); }, [](float t) { return AD(t, 0.002f, 0.045f); }, 0.25f);
			NoiseSweep(T, 0.f, 0.03f, 0.3f, [](float) { return 5000.f; }, [](float t) { return AD(t, 0.0005f, 0.004f); });
			Normalize(B, 0.8f); return B;
		}
		case ESfx::Hit:
		{
			TArray<float> B = Blank(0.14f); FTrack T{ B, false };
			NoiseSweep(T, 0.f, 0.1f, 0.8f, [](float) { return 2400.f; }, [](float t) { return AD(t, 0.001f, 0.018f); }, false, 11);
			Tone(T, 0.f, 0.12f, 0.7f, [](float t) { return 150.f + 120.f * FMath::Exp(-t * 40.f); }, [](float t) { return AD(t, 0.001f, 0.035f); });
			Tone(T, 0.f, 0.05f, 0.18f, [](float) { return 2200.f; }, [](float t) { return AD(t, 0.0005f, 0.012f); });
			Normalize(B, 0.8f); return B;
		}
		case ESfx::Lob:
		{
			TArray<float> B = Blank(0.32f); FTrack T{ B, false };
			Tone(T, 0.f, 0.3f, 0.8f, [](float t) { return 210.f + 330.f * FMath::Min(t / 0.2f, 1.f); }, [](float t) { return AD(t, 0.01f, 0.08f); });
			NoiseSweep(T, 0.f, 0.25f, 0.25f, [](float t) { return 600.f + 1800.f * t; }, [](float t) { return AD(t, 0.03f, 0.06f); });
			Normalize(B, 0.75f); return B;
		}
		case ESfx::Mist:
		{
			TArray<float> B = Blank(0.55f); FTrack T{ B, false };
			NoiseSweep(T, 0.f, 0.55f, 0.9f, [](float t) { return 3500.f - 2000.f * t; }, [](float t) { return AD(t, 0.03f, 0.13f); }, false, 21);
			NoiseSweep(T, 0.f, 0.4f, 0.3f, [](float) { return 2500.f; }, [](float t) { return AD(t, 0.01f, 0.06f); }, true, 22);
			Normalize(B, 0.6f); return B;
		}
		case ESfx::Boom:
		{
			TArray<float> B = Blank(1.6f); FTrack T{ B, false };
			NoiseSweep(T, 0.f, 1.6f, 1.f, [](float t) { return 180.f + 3200.f * FMath::Exp(-t * 6.f); }, [](float t) { return AD(t, 0.002f, 0.32f); }, false, 61);
			Tone(T, 0.f, 1.2f, 0.9f, [](float t) { return 34.f + 70.f * FMath::Exp(-t * 7.f); }, [](float t) { return AD(t, 0.003f, 0.35f); });
			FNoise R(62);
			for (int32 k = 0; k < 14; ++k)   // debris crackle
			{
				const float At = 0.05f + 0.6f * (R() * 0.5f + 0.5f);
				Hat(T, At, 0.25f * FMath::Exp(-At * 2.f), 0.008f, 100 + k);
			}
			Normalize(B, 0.95f); return B;
		}
		case ESfx::Freeze:
		{
			TArray<float> B = Blank(1.1f); FTrack T{ B, false };
			const float Notes[] = { 96, 100, 103, 107, 110 };
			for (int32 i = 0; i < 5; ++i) Bell(T, 0.025f * i, Notes[i], 0.22f, 0.25f, 4.07f, 2.2f);
			NoiseSweep(T, 0.f, 0.6f, 0.4f, [](float) { return 5000.f; }, [](float t) { return AD(t, 0.004f, 0.11f); }, true, 71);
			Normalize(B, 0.75f); return B;
		}
		case ESfx::Bite:
		{
			TArray<float> B = Blank(0.26f); FTrack T{ B, false };
			for (int32 k = 0; k < 2; ++k)
			{
				const float At = 0.09f * k;
				NoiseSweep(T, At, 0.1f, 0.8f, [](float) { return 1500.f; }, [](float t) { return AD(t, 0.002f, 0.022f); }, false, 81 + k);
				Tone(T, At, 0.1f, 0.6f, [](float t) { return 120.f + 60.f * FMath::Exp(-t * 50.f); }, [](float t) { return AD(t, 0.002f, 0.035f); });
			}
			Normalize(B, 0.7f); return B;
		}
		case ESfx::Smash:
		{
			TArray<float> B = Blank(0.9f); FTrack T{ B, false };
			Tone(T, 0.f, 0.8f, 1.f, [](float t) { return 36.f + 80.f * FMath::Exp(-t * 14.f); }, [](float t) { return AD(t, 0.002f, 0.2f); });
			NoiseSweep(T, 0.f, 0.5f, 0.7f, [](float t) { return 300.f + 1500.f * FMath::Exp(-t * 12.f); }, [](float t) { return AD(t, 0.001f, 0.09f); }, false, 91);
			Snare(T, 0.f, 0.3f, 92);
			Normalize(B, 0.95f); return B;
		}
		case ESfx::Pop:
		{
			TArray<float> B = Blank(0.5f); FTrack T{ B, false };
			Tone(T, 0.f, 0.45f, 0.7f, [](float t) { return (90.f + 460.f * FMath::Exp(-t * 9.f)) * (1.f + 0.08f * FMath::Sin(Pi2 * 28.f * t)); }, [](float t) { return AD(t, 0.004f, 0.13f); }, 0.2f);
			NoiseSweep(T, 0.f, 0.4f, 0.35f, [](float) { return 1800.f; }, [](float t) { return AD(t, 0.003f, 0.11f) * (0.6f + 0.4f * FMath::Sin(Pi2 * 31.f * t)); }, false, 101);
			Normalize(B, 0.75f); return B;
		}
		case ESfx::Pylon:
		{
			TArray<float> B = Blank(1.6f); FTrack T{ B, false };
			NoiseSweep(T, 0.f, 1.6f, 0.9f, [](float t) { return 300.f + 4500.f * FMath::Sin(FMath::Min(t / 1.3f, 1.f) * PI); }, [](float t) { return AD(t, 0.25f, 0.45f); }, false, 111);
			Tone(T, 0.f, 1.4f, 0.4f, [](float t) { return 440.f * (1.f + FMath::Min(t / 0.6f, 1.f)); }, [](float t) { return AD(t, 0.05f, 0.4f); }, 0.3f);
			Bell(T, 0.f, 81.f, 0.4f, 0.4f, 2.f, 1.5f);
			Normalize(B, 0.85f); return B;
		}
		case ESfx::Collect:
		{
			TArray<float> B = Blank(0.75f); FTrack T{ B, false };
			Bell(T, 0.f, 88.f, 0.45f, 0.14f, 2.f, 1.1f);
			Bell(T, 0.07f, 95.f, 0.5f, 0.22f, 2.f, 1.1f);
			Bell(T, 0.07f, 107.f, 0.12f, 0.12f, 3.f, 0.8f);
			Normalize(B, 0.8f); return B;
		}
		case ESfx::SkyMote:
		{
			TArray<float> B = Blank(0.9f); FTrack T{ B, false };
			const float Notes[] = { 100, 96, 93, 91, 88 };
			for (int32 i = 0; i < 5; ++i) Bell(T, 0.055f * i, Notes[i], 0.2f, 0.12f, 3.f, 0.9f);
			Normalize(B, 0.45f); return B;
		}
		case ESfx::Horn:
		{
			TArray<float> B = Blank(2.1f); FTrack T{ B, false };
			Brass(T, 0.f, 1.3f, 45.f, 0.6f);
			Brass(T, 0.f, 1.3f, 52.f, 0.45f);
			Brass(T, 0.05f, 1.25f, 57.f, 0.35f, 1.2f);
			Kick(T, 0.f, 0.4f);
			Normalize(B, 0.85f); return B;
		}
		case ESfx::Warn:
		{
			TArray<float> B = Blank(3.f); FTrack T{ B, false };
			for (int32 k = 0; k < 2; ++k)
			{
				const float At = 1.15f * k;
				Brass(T, At, 0.45f, 38.f, 0.6f);
				Brass(T, At + 0.45f, 0.55f, 45.f + 3.f * k, 0.6f, 1.2f);
				Brass(T, At + 0.45f, 0.55f, 50.f + 3.f * k, 0.4f, 1.2f);
				Kick(T, At, 0.6f);
				Tom(T, At + 0.45f, 43.f, 0.5f);
			}
			Crash(T, 1.6f, 0.25f);
			Normalize(B, 0.9f); return B;
		}
		case ESfx::Win:
		{
			TArray<float> B = Blank(3.6f); FTrack T{ B, false };
			const float Run[] = { 62, 66, 69, 74 };
			for (int32 i = 0; i < 4; ++i) { Brass(T, 0.13f * i, 0.12f, Run[i], 0.45f, 1.3f); Bell(T, 0.13f * i, Run[i] + 12.f, 0.2f, 0.25f); }
			for (float N : { 62.f, 69.f, 74.f, 78.f, 81.f }) Brass(T, 0.55f, 1.8f, N, 0.32f, 1.2f);
			for (int32 i = 0; i < 6; ++i) Bell(T, 0.6f + 0.1f * i, 86.f + (i % 3) * 4.f + (i / 3) * 12.f, 0.18f, 0.5f);
			Kick(T, 0.55f, 0.5f); Crash(T, 0.55f, 0.3f);
			Normalize(B, 0.85f); return B;
		}
		case ESfx::Lose:
		{
			TArray<float> B = Blank(3.6f); FTrack T{ B, false };
			const float Run[] = { 69, 65, 62, 57 };
			for (int32 i = 0; i < 4; ++i) Brass(T, 0.38f * i, 0.34f, Run[i], 0.4f, 0.8f);
			Pad(T, 1.5f, 1.2f, 38.f, 0.5f, 700.f);
			Pad(T, 1.5f, 1.2f, 45.f, 0.35f, 700.f);
			Pad(T, 1.5f, 1.2f, 48.f, 0.35f, 700.f);
			Tom(T, 1.5f, 36.f, 0.6f);
			Normalize(B, 0.8f); return B;
		}
		case ESfx::Click:
		{
			TArray<float> B = Blank(0.07f); FTrack T{ B, false };
			Tone(T, 0.f, 0.06f, 0.6f, [](float t) { return 1700.f - 600.f * t * 10.f; }, [](float t) { return AD(t, 0.0008f, 0.01f); });
			NoiseSweep(T, 0.f, 0.02f, 0.3f, [](float) { return 6000.f; }, [](float t) { return AD(t, 0.0003f, 0.003f); });
			Normalize(B, 0.55f); return B;
		}
		case ESfx::Error:
		{
			TArray<float> B = Blank(0.32f); FTrack T{ B, false };
			for (int32 k = 0; k < 2; ++k)
				Tone(T, 0.13f * k, 0.11f, 0.6f, [](float) { return 155.f; }, [](float t) { return t < 0.09f ? FMath::Min(t / 0.005f, 1.f) : FMath::Exp(-(t - 0.09f) / 0.01f); }, 0.8f);
			Normalize(B, 0.5f); return B;
		}
		case ESfx::Shovel:
		{
			TArray<float> B = Blank(0.45f); FTrack T{ B, false };
			NoiseSweep(T, 0.f, 0.2f, 0.7f, [](float t) { return 800.f + 2500.f * t; }, [](float t) { return AD(t, 0.02f, 0.05f); }, false, 131);
			NoiseSweep(T, 0.14f, 0.2f, 0.6f, [](float t) { return 1200.f + 2000.f * t; }, [](float t) { return AD(t, 0.01f, 0.04f); }, false, 132);
			Tone(T, 0.f, 0.3f, 0.6f, [](float t) { return 90.f + 60.f * FMath::Exp(-t * 30.f); }, [](float t) { return AD(t, 0.002f, 0.06f); });
			Bell(T, 0.2f, 76.f, 0.2f, 0.12f, 1.4f, 1.f);
			Normalize(B, 0.7f); return B;
		}
		default: return Blank(0.01f);
		}
	}

	// how loud, how often, how many at once, and the random pitch range.
	// Pitch rule (MECHANICS.md, "Sound pitch"): a caller's pitch other than 1.0 is used as is;
	// at 1.0 the pitch is drawn from the sound's range, so repeated sounds never sound identical.
	struct FSfxRule { float Gain; float MinGap; int32 MaxSame; float PitchLo; float PitchHi; };
	const FSfxRule Rules[(int32)ESfx::Count] =
	{
		/*Place*/   { 0.80f, 0.04f, 3, 0.8f, 1.2f },
		/*Fuse*/    { 0.90f, 0.10f, 2, 1.0f, 1.0f },
		/*Shoot*/   { 0.32f, 0.035f, 5, 1.0f, 1.3f },
		/*Hit*/     { 0.40f, 0.03f, 5, 1.0f, 1.3f },
		/*Lob*/     { 0.45f, 0.05f, 3, 1.0f, 1.5f },
		/*Mist*/    { 0.40f, 0.06f, 3, 1.0f, 1.5f },
		/*Boom*/    { 1.00f, 0.08f, 3, 0.9f, 1.1f },
		/*Freeze*/  { 0.65f, 0.10f, 2, 1.0f, 1.0f },
		/*Bite*/    { 0.40f, 0.12f, 3, 0.9f, 1.1f },
		/*Smash*/   { 0.90f, 0.10f, 2, 0.9f, 1.1f },
		/*Pop*/     { 0.55f, 0.04f, 4, 1.0f, 1.4f },
		/*Pylon*/   { 0.85f, 0.20f, 2, 1.0f, 1.0f },
		/*Collect*/ { 0.75f, 0.03f, 3, 1.0f, 1.0f },
		/*SkyMote*/ { 0.40f, 0.30f, 1, 1.0f, 1.0f },
		/*Horn*/    { 0.80f, 0.50f, 1, 1.0f, 1.0f },
		/*Warn*/    { 0.90f, 1.00f, 1, 1.0f, 1.0f },
		/*Win*/     { 0.90f, 1.00f, 1, 1.0f, 1.0f },
		/*Lose*/    { 0.90f, 1.00f, 1, 1.0f, 1.0f },
		/*Click*/   { 0.60f, 0.03f, 2, 1.0f, 1.0f },
		/*Error*/   { 0.55f, 0.15f, 1, 1.0f, 1.0f },
		/*Shovel*/  { 0.70f, 0.06f, 2, 0.8f, 1.2f },
		/*Ready*/   { 0.00f, 1.00f, 1, 1.0f, 1.0f },
	};

	// ---------------- music ----------------

	struct FChord { float Bass; float Pad[4]; };

	// "Dawn over the Keep": slow, open D-major dream for the title screen
	void ComposeTitle(TArray<float>& B)
	{
		const float Beat = 60.f / 72.f, Bar = Beat * 4.f;
		B.SetNumZeroed(Secs(Bar * 16.f));
		FTrack T{ B, true };
		const FChord Ch[8] =
		{
			{ 38, { 57, 61, 64, 66 } },   // D maj9
			{ 35, { 54, 57, 62, 66 } },   // B m7
			{ 31, { 54, 59, 62, 66 } },   // G maj7
			{ 33, { 52, 59, 62, 64 } },   // A sus
			{ 38, { 57, 61, 64, 69 } },   // D maj9
			{ 30, { 52, 57, 61, 64 } },   // F# m7
			{ 31, { 54, 59, 62, 67 } },   // G maj7
			{ 33, { 52, 57, 61, 64 } },   // A
		};
		// melody for the second half (beat in bar, note, length in beats)
		struct FN { int32 Bar; float At; float Note; float Len; };
		const FN Mel[] =
		{
			{ 8, 0, 78, 1.5f }, { 8, 1.5f, 76, 0.5f }, { 8, 2, 73, 1 }, { 8, 3, 69, 1 },
			{ 9, 0, 74, 1 }, { 9, 1, 73, 1 }, { 9, 2, 71, 1.5f }, { 9, 3.5f, 69, 0.5f },
			{ 10, 0, 71, 1 }, { 10, 1, 74, 1 }, { 10, 2, 78, 1 }, { 10, 3, 76, 1 },
			{ 11, 0, 76, 2 }, { 11, 2, 74, 1 }, { 11, 3, 71, 1 },
			{ 12, 0, 81, 1.5f }, { 12, 1.5f, 78, 0.5f }, { 12, 2, 76, 1 }, { 12, 3, 74, 1 },
			{ 13, 0, 73, 1 }, { 13, 1, 76, 1 }, { 13, 2, 81, 1 }, { 13, 3, 78, 1 },
			{ 14, 0, 79, 1 }, { 14, 1, 78, 1 }, { 14, 2, 74, 1 }, { 14, 3, 71, 1 },
			{ 15, 0, 73, 2 }, { 15, 2, 76, 1 }, { 15, 3, 69, 1 },
		};
		const int32 Arp[8] = { 0, 2, 1, 3, 2, 1, 3, 2 };
		for (int32 b = 0; b < 16; ++b)
		{
			const FChord& C = Ch[b % 8];
			const float S = b * Bar;
			for (float N : C.Pad) Pad(T, S, Bar, N, 0.06f, 1100.f);
			Bass(T, S, Beat * 2.5f, C.Bass, 0.22f);
			Bass(T, S + Beat * 2.5f, Beat * 1.3f, C.Bass + 7.f, 0.14f);
			for (int32 e = 0; e < 8; ++e)
				Bell(T, S + e * Beat * 0.5f, C.Pad[Arp[e]] + 12.f, e == 0 ? 0.075f : 0.05f, 0.45f, 2.f, 1.1f);
		}
		for (const FN& N : Mel) Bell(T, N.Bar * Bar + N.At * Beat, N.Note, 0.14f, 0.35f + 0.25f * N.Len, 3.f, 1.4f);
		for (const FN& N : Mel) Bell(T, N.Bar * Bar + N.At * Beat + Beat * 0.75f, N.Note + 12.f, 0.03f, 0.3f, 3.f, 1.f);   // soft echo
		Normalize(B, 0.7f);
	}

	// a battle theme's knobs: tempo, its eight-bar chord loop, the bass figure and the pad's brightness
	struct FBattleStyle
	{
		float Bpm;
		FChord Ch[8];
		float BassPat[8];
		float PadCut;
		bool bTomFill;   // Emberwaste: a low tom answers every second bar
	};

	// "Murk Tide": driving E-minor battle theme; Surge is an extra layer of the same length
	const FBattleStyle MurkTide =
	{
		116.f,
		{
			{ 40, { 52, 55, 59, 64 } },   // E m
			{ 36, { 52, 55, 60, 64 } },   // C
			{ 43, { 50, 55, 59, 62 } },   // G
			{ 38, { 50, 54, 57, 62 } },   // D
			{ 40, { 52, 55, 59, 64 } },   // E m
			{ 36, { 52, 55, 60, 64 } },   // C
			{ 45, { 52, 57, 60, 64 } },   // A m
			{ 47, { 51, 54, 59, 63 } },   // B
		},
		{ 0, 0, 12, 0, 0, 12, 0, 7 },
		1500.f, false,
	};

	// "Kiln Drums" (Emberwaste): slower, darker D minor with a flattened second, heavy toms
	const FBattleStyle KilnDrums =
	{
		104.f,
		{
			{ 38, { 50, 53, 57, 62 } },   // D m
			{ 39, { 51, 55, 58, 63 } },   // Eb
			{ 38, { 50, 53, 57, 62 } },   // D m
			{ 36, { 48, 52, 55, 60 } },   // C
			{ 34, { 50, 53, 58, 62 } },   // Bb
			{ 39, { 51, 55, 58, 63 } },   // Eb
			{ 33, { 49, 52, 57, 61 } },   // A
			{ 38, { 50, 53, 57, 62 } },   // D m
		},
		{ 0, 0, 0, 12, 0, 0, 7, 0 },
		900.f, true,
	};

	// "Salt Causeway" (Driftspan): brighter, quicker A dorian with an open, airy pad
	const FBattleStyle SaltCauseway =
	{
		126.f,
		{
			{ 45, { 57, 60, 64, 67 } },   // A m
			{ 43, { 55, 59, 62, 66 } },   // G
			{ 38, { 54, 57, 62, 66 } },   // D
			{ 45, { 57, 60, 64, 69 } },   // A m
			{ 41, { 57, 60, 65, 69 } },   // F
			{ 43, { 55, 59, 62, 67 } },   // G
			{ 40, { 55, 59, 64, 67 } },   // E m
			{ 38, { 54, 57, 62, 66 } },   // D
		},
		{ 0, 7, 12, 7, 0, 7, 12, 10 },
		2200.f, false,
	};

	void ComposeBattle(TArray<float>& B, TArray<float>& Surge, const FBattleStyle& St)
	{
		const float Beat = 60.f / St.Bpm, Bar = Beat * 4.f, E8 = Beat * 0.5f;
		B.SetNumZeroed(Secs(Bar * 16.f));
		Surge.SetNumZeroed(B.Num());
		FTrack T{ B, true }, U{ Surge, true };
		const FChord* Ch = St.Ch;
		const float* BassPat = St.BassPat;
		const int32 ArpPat[8] = { 0, 1, 2, 3, 2, 1, 2, 3 };
		for (int32 b = 0; b < 16; ++b)
		{
			const FChord& C = Ch[b % 8];
			const float S = b * Bar;
			for (float N : C.Pad) Pad(T, S, Bar, N, 0.04f, St.PadCut);
			if (St.bTomFill && (b & 1)) { Tom(T, S + 3.f * Beat, 40.f, 0.3f); Tom(T, S + 3.5f * Beat, 36.f, 0.34f); }
			for (int32 e = 0; e < 8; ++e)
			{
				Bass(T, S + e * E8, E8 * 0.8f, C.Bass + BassPat[e], 0.2f);
				Hat(T, S + e * E8, (e & 1) ? 0.06f : 0.035f, (e == 7 && (b & 1)) ? 0.1f : 0.025f, 200 + e);
				Bell(T, S + e * E8, C.Pad[ArpPat[e]] + 12.f, 0.04f, 0.16f, 2.f, 1.3f);
			}
			Kick(T, S, 0.5f); Kick(T, S + 2.f * Beat, 0.5f);
			if (b & 1) Kick(T, S + 2.5f * Beat, 0.35f);
			Snare(T, S + Beat, 0.28f); Snare(T, S + 3.f * Beat, 0.28f);
			if ((b % 4) == 3) { Snare(T, S + 3.5f * Beat, 0.14f, 6); Snare(T, S + 3.75f * Beat, 0.18f, 7); }

			// ---- Surge layer: lead, sixteenth hats, toms, crashes, double kick ----
			struct FM { float At, Len; int32 Idx; };
			const FM Odd[] = { { 0, 1, 3 }, { 1, 0.5f, 2 }, { 1.5f, 0.5f, 1 }, { 2, 1.5f, 2 }, { 3.5f, 0.5f, 0 } };
			const FM Even[] = { { 0, 1.5f, 2 }, { 1.5f, 0.5f, 3 }, { 2, 0.5f, 1 }, { 2.5f, 0.5f, 0 }, { 3, 1, 1 } };
			const FM* Mot = (b & 1) ? Even : Odd;
			for (int32 k = 0; k < 5; ++k) Lead(U, S + Mot[k].At * Beat, Mot[k].Len * Beat * 0.9f, C.Pad[Mot[k].Idx] + 12.f, 0.13f);
			for (int32 x = 0; x < 16; ++x) Hat(U, S + x * Beat * 0.25f, (x & 1) ? 0.03f : 0.045f, 0.018f, 300 + x);
			for (int32 q = 0; q < 4; ++q) Kick(U, S + q * Beat + E8, 0.22f);
			if ((b % 4) == 0) Crash(U, S, 0.2f);
			if ((b % 4) == 3) { Tom(U, S + 3.f * Beat, 50.f, 0.3f); Tom(U, S + 3.25f * Beat, 47.f, 0.3f); Tom(U, S + 3.5f * Beat, 43.f, 0.32f); Tom(U, S + 3.75f * Beat, 40.f, 0.35f); }
		}
		Normalize(B, 0.7f);
		Normalize(Surge, 0.45f);
	}
}

UPrismSynthWave::UPrismSynthWave(const FObjectInitializer& OI)
	: Super(OI)
{
	NumChannels = 1;
	SetSampleRate(SR);
	Duration = 10000.f;   // the engine's "loops forever" duration
	bLooping = false;
	VirtualizationMode = EVirtualizationMode::PlayWhenSilent;
	for (double& L : LastPlay) L = -100.0;
}

void UPrismSynthWave::Build()
{
	if (bBuilt) return;
	for (int32 i = 0; i < (int32)ESfx::Count; ++i) Clips[i] = MakeSfx((ESfx)i);
	ComposeTitle(TitleLoop);
	ComposeBattle(BattleLoops[0], SurgeLoops[0], MurkTide);
	ComposeBattle(BattleLoops[1], SurgeLoops[1], KilnDrums);
	ComposeBattle(BattleLoops[2], SurgeLoops[2], SaltCauseway);
	Voices.Reserve(48);
	Incoming.Reserve(32);
	bBuilt = true;
}

void UPrismSynthWave::Play(ESfx S, float Gain, float InPitch)
{
	const int32 I = (int32)S;
	if (!bBuilt || I < 0 || I >= (int32)ESfx::Count) return;
	const FSfxRule& R = Rules[I];
	if (R.Gain <= 0.f) return;
	const double Now = FPlatformTime::Seconds();
	if (Now - LastPlay[I] < R.MinGap) return;
	LastPlay[I] = Now;
	FVoice V;
	V.Data = &Clips[I];
	V.Rate = FMath::IsNearlyEqual(InPitch, 1.f) ? FMath::FRandRange(R.PitchLo, R.PitchHi) : InPitch;
	V.Gain = Gain * R.Gain;
	V.Sfx = (uint8)I;
	FScopeLock L(&Lock);
	if (Incoming.Num() < 24) Incoming.Add(V);
}

void UPrismSynthWave::SetMusic(EMusic M) { FScopeLock L(&Lock); WantMusic = M; }

int32 UPrismSynthWave::LoopSamples(EMusic M) const
{
	const int32 Slot = BattleSlot(M);
	return (bBuilt && Slot >= 0) ? BattleLoops[Slot].Num() : 0;
}

double UPrismSynthWave::LoopPrint(EMusic M) const
{
	const int32 Slot = BattleSlot(M);
	if (!bBuilt || Slot < 0) return 0.0;
	const TArray<float>& L = BattleLoops[Slot];
	double Sum = 0.0;
	const int32 N = FMath::Min(L.Num(), SR * 4);
	for (int32 i = 0; i < N; i += 7) Sum += double(L[i]) * double((i % 97) + 1);
	return Sum;
}
void UPrismSynthWave::SetSurge(float A) { FScopeLock L(&Lock); WantSurge = FMath::Clamp(A, 0.f, 1.f); }
void UPrismSynthWave::SetVolumes(float Music, float Sfx) { FScopeLock L(&Lock); WantMusicVol = Music; WantSfxVol = Sfx; }
void UPrismSynthWave::SetDuck(float A) { FScopeLock L(&Lock); WantDuck = FMath::Clamp(A, 0.f, 1.f); }

int32 UPrismSynthWave::OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples)
{
	if (!bBuilt || NumSamples <= 0) return 0;

	EMusic M; float TSurge, TMusic, TSfx, TDuck;
	{
		FScopeLock L(&Lock);
		for (const FVoice& V : Incoming)
		{
			int32 Same = 0;
			for (const FVoice& O : Voices) Same += (O.Sfx == V.Sfx);
			if (Same >= Rules[V.Sfx].MaxSame) continue;
			if (Voices.Num() >= 40) Voices.RemoveAt(0);
			Voices.Add(V);
		}
		Incoming.Reset();
		M = WantMusic; TSurge = WantSurge; TMusic = WantMusicVol; TSfx = WantSfxVol; TDuck = WantDuck;
	}

	const float TTitle = M == EMusic::Title ? 1.f : 0.f;
	const int32 Want = BattleSlot(M);
	if (TTitle > 0.f && GTitle <= 0.f) PosTitle = 0;     // a track that comes back starts from its first bar
	for (int32 k = 0; k < NumBattle; ++k)
		if (k == Want && GBattle[k] <= 0.f) PosBattle[k] = 0;

	Mix.SetNumUninitialized(NumSamples);
	const float FadeStep = 1.f / (SRf * 1.4f), VolStep = 1.f / (SRf * 0.25f);
	auto Toward = [](float& G, float T, float Step) { G = G < T ? FMath::Min(T, G + Step) : FMath::Max(T, G - Step); };
	const int32 NT = TitleLoop.Num();
	for (int32 i = 0; i < NumSamples; ++i)
	{
		Toward(GTitle, TTitle, FadeStep);
		for (int32 k = 0; k < NumBattle; ++k) Toward(GBattle[k], k == Want ? 1.f : 0.f, FadeStep);
		Toward(GSurge, TSurge, FadeStep * 0.5f);
		Toward(GMusicVol, TMusic, VolStep);
		Toward(GDuck, TDuck, VolStep);
		float S = 0.f;
		if (GTitle > 0.f) S += TitleLoop[PosTitle] * GTitle;
		for (int32 k = 0; k < NumBattle; ++k)
		{
			if (GBattle[k] <= 0.f) continue;
			S += (BattleLoops[k][PosBattle[k]] + SurgeLoops[k][PosBattle[k]] * GSurge) * GBattle[k];
			if (++PosBattle[k] >= BattleLoops[k].Num()) PosBattle[k] = 0;
		}
		Mix[i] = S * GMusicVol * (1.f - 0.6f * GDuck);
		if (++PosTitle >= NT) PosTitle = 0;
	}

	Toward(GSfxVol, TSfx, VolStep * NumSamples);
	for (int32 v = Voices.Num() - 1; v >= 0; --v)
	{
		FVoice& V = Voices[v];
		const TArray<float>& D = *V.Data;
		const int32 N = D.Num();
		const float G = V.Gain * GSfxVol;
		bool bDone = false;
		for (int32 i = 0; i < NumSamples; ++i)
		{
			const int32 I0 = int32(V.Pos);
			if (I0 + 1 >= N) { bDone = true; break; }
			const float F = float(V.Pos - I0);
			Mix[i] += (D[I0] + (D[I0 + 1] - D[I0]) * F) * G;
			V.Pos += V.Rate;
		}
		if (bDone) Voices.RemoveAtSwap(v);
	}

	OutAudio.Reset();
	OutAudio.AddUninitialized(NumSamples * sizeof(int16));
	int16* Out = reinterpret_cast<int16*>(OutAudio.GetData());
	for (int32 i = 0; i < NumSamples; ++i)
	{
		// gentle limiter: linear below 0.7, smooth knee above
		float S = Mix[i];
		const float A = FMath::Abs(S);
		if (A > 0.7f) S = FMath::Sign(S) * (0.7f + 0.3f * float(std::tanh((A - 0.7f) / 0.3f)));
		Out[i] = (int16)FMath::Clamp(FMath::RoundToInt(S * 32000.f), -32767, 32767);
	}
	return NumSamples;
}
