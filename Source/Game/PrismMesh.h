// Prism Keep - runtime mesh generator. Every shape in the game is built from code here at start-up
// (surfaces of revolution, sweeps, blades, noisy rocks), so nothing has to be cooked.
#pragma once

#include "CoreMinimal.h"

class UStaticMesh;
class UMaterialInterface;

struct FMeshBuild
{
	TArray<FVector3f> P;
	TArray<FVector3f> N;
	TArray<FVector2f> UV;
	TArray<int32> I;

	int32 Add(const FVector3f& Pos, const FVector2f& Uv = FVector2f::ZeroVector);
	// (NU+1) x (NV+1) grid; the front side is the one dP/du x dP/dv points to
	void Surface(int32 NU, int32 NV, TFunctionRef<FVector3f(int32, int32)> F);
	void Append(const FMeshBuild& O, const FTransform3f& T);
	void SmoothNormals(float WeldCos = 0.5f);
	void FlatNormals();
	UStaticMesh* Make(UMaterialInterface* Mat, const TCHAR* Name) const;
};

namespace PrismMesh
{
	// all shapes fit roughly in a 100 uu box like the engine's basic shapes
	FMeshBuild Ball(int32 Seg = 64, int32 Rings = 40);
	FMeshBuild Cylinder(int32 Seg = 64);
	FMeshBuild Cone(int32 Seg = 64);
	FMeshBuild Torus(float Major = 38.f, float Minor = 12.f);
	FMeshBuild Leaf();          // base at origin, length 100 along +X, top faces +Z, two-sided
	FMeshBuild Petal();         // rounder leaf, same pivot
	FMeshBuild Rock(int32 Seed);
	FMeshBuild Gem();
	FMeshBuild Tile();          // rounded slab, half extents 50
	FMeshBuild Dome();          // mushroom cap / roof, base at z 0, top at z 50
	FMeshBuild Tube();          // barrel with a flared, hollow muzzle at +Z
	FMeshBuild Horn();          // tapered curved spike, base at origin, curls from +Z to +X
	FMeshBuild Drop();          // teardrop / flame, point at +Z
	FMeshBuild Capsule();
	FMeshBuild Pot();
	FMeshBuild Bush(int32 Seed);
	FMeshBuild Bloom(int32 Petals);
	FMeshBuild Grass(int32 Seed, int32 Count, float Area, float HMin, float HMax);
}
