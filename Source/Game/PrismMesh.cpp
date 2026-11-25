#include "PrismMesh.h"

#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "UObject/Package.h"

namespace
{
	// Unreal treats the opposite winding as the front face; the generator thinks in maths terms
	constexpr bool kFlipWinding = true;

	FVector3f Ring(float R, float A, float Z) { return FVector3f(R * FMath::Cos(A), R * FMath::Sin(A), Z); }

	FMeshBuild Lathe(const TArray<FVector2f>& Prof, int32 Seg)
	{
		FMeshBuild B;
		B.Surface(Seg, Prof.Num() - 1, [&](int32 i, int32 j)
		{
			return Ring(Prof[j].X, 2.f * PI * i / Seg, Prof[j].Y);
		});
		return B;
	}

	struct FNoise
	{
		FVector3f Dir[6]; float Freq[6]; float Phase[6];
		explicit FNoise(int32 Seed)
		{
			FRandomStream R(Seed);
			for (int32 k = 0; k < 6; ++k)
			{
				Dir[k] = FVector3f(R.GetUnitVector());
				Freq[k] = R.FRandRange(1.5f, 4.5f);
				Phase[k] = R.FRandRange(0.f, 2.f * PI);
			}
		}
		float operator()(const FVector3f& D) const
		{
			float S = 0.f;
			for (int32 k = 0; k < 6; ++k) S += FMath::Sin(FVector3f::DotProduct(D, Dir[k]) * Freq[k] + Phase[k]) / (1.f + k * 0.35f);
			return S / 3.2f;
		}
	};

	// front surface plus a back surface a hair below it, so thin shapes show from both sides
	void TwoSided(FMeshBuild& B, int32 NU, int32 NV, TFunctionRef<FVector3f(int32, int32)> F, float Gap = 0.6f)
	{
		B.Surface(NU, NV, F);
		B.Surface(NU, NV, [&](int32 i, int32 j) { return F(i, NV - j) - FVector3f(0.f, 0.f, Gap); });
	}
}

int32 FMeshBuild::Add(const FVector3f& Pos, const FVector2f& Uv)
{
	P.Add(Pos);
	N.Add(FVector3f::ZeroVector);
	UV.Add(Uv);
	return P.Num() - 1;
}

void FMeshBuild::Surface(int32 NU, int32 NV, TFunctionRef<FVector3f(int32, int32)> F)
{
	const int32 Base = P.Num();
	for (int32 j = 0; j <= NV; ++j)
		for (int32 i = 0; i <= NU; ++i)
			Add(F(i, j), FVector2f(float(i) / NU, float(j) / NV));
	auto Id = [&](int32 i, int32 j) { return Base + j * (NU + 1) + i; };
	for (int32 j = 0; j < NV; ++j)
		for (int32 i = 0; i < NU; ++i)
		{
			I.Append({ Id(i, j), Id(i + 1, j), Id(i + 1, j + 1) });
			I.Append({ Id(i, j), Id(i + 1, j + 1), Id(i, j + 1) });
		}
}

void FMeshBuild::Append(const FMeshBuild& O, const FTransform3f& T)
{
	const int32 Base = P.Num();
	for (int32 k = 0; k < O.P.Num(); ++k)
	{
		P.Add(T.TransformPosition(O.P[k]));
		N.Add(T.TransformVector(O.N[k]).GetSafeNormal());
		UV.Add(O.UV[k]);
	}
	for (int32 Idx : O.I) I.Add(Base + Idx);
}

void FMeshBuild::SmoothNormals(float WeldCos)
{
	TArray<FVector3f> Raw;
	Raw.Init(FVector3f::ZeroVector, P.Num());
	for (int32 k = 0; k + 2 < I.Num(); k += 3)
	{
		const FVector3f Fn = FVector3f::CrossProduct(P[I[k + 1]] - P[I[k]], P[I[k + 2]] - P[I[k]]);
		Raw[I[k]] += Fn; Raw[I[k + 1]] += Fn; Raw[I[k + 2]] += Fn;
	}
	TMap<FIntVector, TArray<int32>> Groups;
	for (int32 v = 0; v < P.Num(); ++v)
		Groups.FindOrAdd(FIntVector(FMath::RoundToInt(P[v].X * 20.f), FMath::RoundToInt(P[v].Y * 20.f), FMath::RoundToInt(P[v].Z * 20.f))).Add(v);
	for (auto& G : Groups)
	{
		for (int32 a : G.Value)
		{
			const FVector3f Na = Raw[a].GetSafeNormal();
			FVector3f S = FVector3f::ZeroVector;
			for (int32 b : G.Value)
				if (a == b || FVector3f::DotProduct(Na, Raw[b].GetSafeNormal()) > WeldCos) S += Raw[b];
			N[a] = S.GetSafeNormal();
		}
	}
}

void FMeshBuild::FlatNormals()
{
	FMeshBuild O;
	for (int32 k = 0; k + 2 < I.Num(); k += 3)
	{
		const FVector3f A = P[I[k]], B = P[I[k + 1]], C = P[I[k + 2]];
		const FVector3f Fn = FVector3f::CrossProduct(B - A, C - A);
		if (Fn.SizeSquared() < 1e-8f) continue;
		const FVector3f Nn = Fn.GetSafeNormal();
		const int32 a = O.Add(A, UV[I[k]]), b = O.Add(B, UV[I[k + 1]]), c = O.Add(C, UV[I[k + 2]]);
		O.N[a] = Nn; O.N[b] = Nn; O.N[c] = Nn;
		O.I.Append({ a, b, c });
	}
	*this = MoveTemp(O);
}

UStaticMesh* FMeshBuild::Make(UMaterialInterface* Mat, const TCHAR* Name) const
{
	FMeshDescription MD;
	FStaticMeshAttributes Attr(MD);
	Attr.Register();
	TVertexAttributesRef<FVector3f> Pos = Attr.GetVertexPositions();
	TVertexInstanceAttributesRef<FVector3f> Nrm = Attr.GetVertexInstanceNormals();
	TVertexInstanceAttributesRef<FVector3f> Tan = Attr.GetVertexInstanceTangents();
	TVertexInstanceAttributesRef<float> Sgn = Attr.GetVertexInstanceBinormalSigns();
	TVertexInstanceAttributesRef<FVector2f> Uvs = Attr.GetVertexInstanceUVs();
	TVertexInstanceAttributesRef<FVector4f> Col = Attr.GetVertexInstanceColors();
	TPolygonGroupAttributesRef<FName> Slots = Attr.GetPolygonGroupMaterialSlotNames();
	Uvs.SetNumChannels(1);

	const FName Slot(TEXT("Main"));
	const FPolygonGroupID G = MD.CreatePolygonGroup();
	Slots[G] = Slot;

	MD.ReserveNewVertices(P.Num());
	MD.ReserveNewVertexInstances(P.Num());
	MD.ReserveNewTriangles(I.Num() / 3);
	TArray<FVertexInstanceID> VI;
	VI.SetNum(P.Num());
	for (int32 k = 0; k < P.Num(); ++k)
	{
		const FVertexID V = MD.CreateVertex();
		Pos[V] = P[k];
		const FVertexInstanceID Inst = MD.CreateVertexInstance(V);
		FVector3f Nn = N[k].GetSafeNormal();
		if (Nn.IsNearlyZero()) Nn = FVector3f::UpVector;
		const FVector3f Ref = FMath::Abs(Nn.Z) < 0.95f ? FVector3f::UpVector : FVector3f::ForwardVector;
		Nrm[Inst] = Nn;
		Tan[Inst] = FVector3f::CrossProduct(Ref, Nn).GetSafeNormal();
		Sgn[Inst] = 1.f;
		Uvs.Set(Inst, 0, UV[k]);
		Col[Inst] = FVector4f(1.f, 1.f, 1.f, 1.f);
		VI[k] = Inst;
	}
	for (int32 k = 0; k + 2 < I.Num(); k += 3)
	{
		const int32 a = I[k], b = I[k + 1], c = I[k + 2];
		if (FVector3f::CrossProduct(P[b] - P[a], P[c] - P[a]).SizeSquared() < 1e-8f) continue;
		TArray<FVertexInstanceID, TInlineAllocator<3>> T;
		if (kFlipWinding) T = { VI[a], VI[c], VI[b] };
		else T = { VI[a], VI[b], VI[c] };
		MD.CreateTriangle(G, T);
	}

	UStaticMesh* SM = NewObject<UStaticMesh>(GetTransientPackage(), MakeUniqueObjectName(GetTransientPackage(), UStaticMesh::StaticClass(), FName(Name)));
	FStaticMaterial SMat(Mat, Slot);
	SMat.UVChannelData = FMeshUVChannelInfo(1.f);
	SM->GetStaticMaterials().Add(SMat);
	UStaticMesh::FBuildMeshDescriptionsParams Params;
	Params.bBuildSimpleCollision = false;
	Params.bFastBuild = true;
	Params.bAllowCpuAccess = false;
	TArray<const FMeshDescription*> List;
	List.Add(&MD);
	SM->BuildFromMeshDescriptions(List, Params);
	SM->AddToRoot();
	return SM;
}

namespace PrismMesh
{
	FMeshBuild Ball(int32 Seg, int32 Rings)
	{
		TArray<FVector2f> Pr;
		for (int32 j = 0; j <= Rings; ++j)
		{
			const float A = -HALF_PI + PI * j / Rings;
			Pr.Add(FVector2f(50.f * FMath::Cos(A), 50.f * FMath::Sin(A)));
		}
		Pr[0].X = 0.f; Pr.Last().X = 0.f;
		FMeshBuild B = Lathe(Pr, Seg);
		B.SmoothNormals();
		return B;
	}

	FMeshBuild Cylinder(int32 Seg)
	{
		FMeshBuild B = Lathe({ {0, -50}, {50, -50}, {50, -50}, {50, 50}, {50, 50}, {0, 50} }, Seg);
		B.SmoothNormals();
		return B;
	}

	FMeshBuild Cone(int32 Seg)
	{
		FMeshBuild B = Lathe({ {0, -50}, {50, -50}, {50, -50}, {25, 0}, {0, 50} }, Seg);
		B.SmoothNormals();
		return B;
	}

	FMeshBuild Torus(float Major, float Minor)
	{
		FMeshBuild B;
		B.Surface(40, 16, [&](int32 i, int32 j)
		{
			const float U = 2.f * PI * i / 40, V = 2.f * PI * j / 16;
			const float R = Major + Minor * FMath::Cos(V);
			return FVector3f(R * FMath::Cos(U), R * FMath::Sin(U), Minor * FMath::Sin(V));
		});
		B.SmoothNormals();
		return B;
	}

	FMeshBuild Leaf()
	{
		FMeshBuild B;
		const int32 NU = 16, NV = 6;
		TwoSided(B, NU, NV, [&](int32 i, int32 j)
		{
			const float U = float(i) / NU, V = -1.f + 2.f * j / NV;
			const float W = 24.f * FMath::Pow(FMath::Sin(PI * U), 0.75f) * (1.f - 0.25f * U);
			const float Z = 22.f * U * U + 0.3f * W * V * V + 2.f * (1.f - FMath::Abs(V)) * FMath::Sin(PI * U);
			return FVector3f(100.f * U, V * W, Z);
		});
		B.SmoothNormals();
		return B;
	}

	FMeshBuild Petal()
	{
		FMeshBuild B;
		const int32 NU = 12, NV = 6;
		TwoSided(B, NU, NV, [&](int32 i, int32 j)
		{
			const float U = float(i) / NU, V = -1.f + 2.f * j / NV;
			const float W = 30.f * FMath::Pow(FMath::Sin(PI * U), 0.55f) * (0.55f + 0.45f * U);
			return FVector3f(100.f * U, V * W, 12.f * U * U + 0.2f * W * V * V);
		});
		B.SmoothNormals();
		return B;
	}

	FMeshBuild Rock(int32 Seed)
	{
		FMeshBuild B = Ball(14, 9);
		const FNoise Nz(Seed);
		for (FVector3f& V : B.P)
		{
			const FVector3f D = V.GetSafeNormal();
			V *= 1.f + 0.22f * Nz(D);
			V.Z *= 0.8f;
		}
		B.FlatNormals();
		return B;
	}

	FMeshBuild Gem()
	{
		FMeshBuild B = Lathe({ {0, -50}, {46, -12}, {46, 22}, {0, 50} }, 6);
		B.FlatNormals();
		return B;
	}

	FMeshBuild Tile()
	{
		auto S = [](float T, float E) { return FMath::Sign(T) * FMath::Pow(FMath::Abs(T), E); };
		const float E = 0.18f;
		FMeshBuild B;
		B.Surface(48, 24, [&](int32 i, int32 j)
		{
			const float U = 2.f * PI * i / 48, V = -HALF_PI + PI * j / 24;
			const float Cv = S(FMath::Cos(V), E);
			return FVector3f(50.f * Cv * S(FMath::Cos(U), E), 50.f * Cv * S(FMath::Sin(U), E), 50.f * S(FMath::Sin(V), E));
		});
		B.SmoothNormals(0.2f);
		return B;
	}

	FMeshBuild Dome()
	{
		TArray<FVector2f> Pr = { {0, 6}, {30, 4}, {44, 1}, {50, 0}, {50, 0} };
		for (int32 k = 1; k <= 14; ++k)
		{
			const float A = HALF_PI * k / 14;
			Pr.Add(FVector2f(50.f * FMath::Cos(A), 50.f * FMath::Sin(A)));
		}
		Pr.Last().X = 0.f;
		FMeshBuild B = Lathe(Pr, 40);
		B.SmoothNormals();
		return B;
	}

	FMeshBuild Tube()
	{
		FMeshBuild B = Lathe({ {0, -50}, {42, -50}, {42, -50}, {42, -10}, {40, 22}, {45, 40}, {50, 50}, {50, 50}, {36, 50}, {36, 50}, {34, 20}, {34, 20}, {0, 20} }, 36);
		B.SmoothNormals();
		return B;
	}

	FMeshBuild Horn()
	{
		FMeshBuild B;
		const int32 NU = 20, NV = 16;
		const float R = 82.f, Th = FMath::DegreesToRadians(70.f);
		B.Surface(NU, NV, [&](int32 i, int32 j)
		{
			const float T = float(j) / NV, A = Th * T;
			const FVector3f C(R * (1.f - FMath::Cos(A)), 0.f, R * FMath::Sin(A));
			const FVector3f Bn(FMath::Cos(A), 0.f, -FMath::Sin(A)), Nn(0.f, 1.f, 0.f);
			const float Rad = 50.f * FMath::Pow(1.f - T, 0.85f) + 0.4f;
			const float U = 2.f * PI * i / NU;
			return C + Rad * (FMath::Cos(U) * Bn + FMath::Sin(U) * Nn);
		});
		// close the base
		const int32 Ctr = B.Add(FVector3f::ZeroVector);
		for (int32 i = 0; i < NU; ++i) B.I.Append({ Ctr, i + 1, i });
		B.SmoothNormals();
		return B;
	}

	FMeshBuild Drop()
	{
		TArray<FVector2f> Pr;
		for (int32 k = 0; k <= 20; ++k)
		{
			const float S = float(k) / 20;
			Pr.Add(FVector2f(52.f * FMath::Sin(PI * FMath::Pow(S, 0.75f)) * FMath::Pow(1.f - S, 0.3f), -50.f + 100.f * S));
		}
		FMeshBuild B = Lathe(Pr, 32);
		B.SmoothNormals();
		return B;
	}

	FMeshBuild Capsule()
	{
		TArray<FVector2f> Pr;
		for (int32 k = 0; k <= 10; ++k) { const float A = -HALF_PI + HALF_PI * k / 10; Pr.Add(FVector2f(30.f * FMath::Cos(A), -20.f + 30.f * FMath::Sin(A))); }
		for (int32 k = 0; k <= 10; ++k) { const float A = HALF_PI * k / 10; Pr.Add(FVector2f(30.f * FMath::Cos(A), 20.f + 30.f * FMath::Sin(A))); }
		Pr[0].X = 0.f; Pr.Last().X = 0.f;
		FMeshBuild B = Lathe(Pr, 32);
		B.SmoothNormals();
		return B;
	}

	FMeshBuild Pot()
	{
		FMeshBuild B = Lathe({ {0, -50}, {32, -50}, {32, -50}, {44, 28}, {44, 28}, {50, 31}, {50, 50}, {50, 50}, {42, 50}, {42, 50}, {40, 24}, {40, 24}, {0, 24} }, 36);
		B.SmoothNormals();
		return B;
	}

	FMeshBuild Bush(int32 Seed)
	{
		FRandomStream R(Seed);
		const FMeshBuild Unit = Ball(28, 20);
		FMeshBuild B;
		for (int32 k = 0; k < 9; ++k)
		{
			const float Rad = R.FRandRange(0.42f, 0.7f);
			const FVector3f At(R.FRandRange(-26.f, 26.f), R.FRandRange(-26.f, 26.f), R.FRandRange(-14.f, 22.f));
			FMeshBuild Ball1 = Unit;
			const FNoise Nz(Seed * 31 + k);
			for (FVector3f& V : Ball1.P) V *= 1.f + 0.12f * Nz(V.GetSafeNormal());
			B.Append(Ball1, FTransform3f(FQuat4f::Identity, At, FVector3f(Rad)));
		}
		B.SmoothNormals();
		return B;
	}

	FMeshBuild Bloom(int32 Petals)
	{
		const FMeshBuild Pt = Petal();
		FMeshBuild B;
		for (int32 k = 0; k < Petals; ++k)
		{
			const FRotator3f Rot(18.f, 360.f * k / Petals, 0.f);
			const FQuat4f Q(Rot);
			B.Append(Pt, FTransform3f(Q, Q.RotateVector(FVector3f(6.f, 0.f, 0.f)), FVector3f(0.5f)));
		}
		return B;
	}

	FMeshBuild Grass(int32 Seed, int32 Count, float Area, float HMin, float HMax)
	{
		FRandomStream R(Seed);
		FMeshBuild B;
		for (int32 k = 0; k < Count; ++k)
		{
			const FVector3f Base(R.FRandRange(-Area, Area) * 0.5f, R.FRandRange(-Area, Area) * 0.5f, 0.f);
			const float Yaw = R.FRandRange(0.f, 2.f * PI), H = R.FRandRange(HMin, HMax), Bend = R.FRandRange(0.15f, 0.6f);
			const float Wd = 1.4f + H * 0.07f;
			const FVector3f Side(-FMath::Sin(Yaw), FMath::Cos(Yaw), 0.f), Fwd(FMath::Cos(Yaw), FMath::Sin(Yaw), 0.f);
			auto F = [&](int32 i, int32 j)
			{
				const float T = float(j) / 4, V = -1.f + 2.f * i;
				return Base + Side * (V * Wd * (1.f - T)) + Fwd * (Bend * T * T * H) + FVector3f(0.f, 0.f, H * T);
			};
			B.Surface(1, 4, F);
			B.Surface(1, 4, [&](int32 i, int32 j) { return F(1 - i, j) - Fwd * 0.3f; });
		}
		B.SmoothNormals(0.9f);
		return B;
	}
}
