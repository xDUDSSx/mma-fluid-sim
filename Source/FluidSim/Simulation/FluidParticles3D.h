// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "HSLColor.h"

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "GameFramework/Actor.h"
#include "FluidParticles3D.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(FluidParticles3D, All, All);

class USimulationBoundsComponent;
class UProceduralMeshComponent;

/**
 * Fluid simulation actor represented as an instanced static mesh renderer of fluid particles.
 * Uses Smoothed Particle Hydrodynamics (SPH) as the fluid simulation model.
 * The simulation implementation is heavily inspired by the "Coding Adventure: Simulating Fluids" by Sebastian Lague.
 */
UCLASS()
class FLUIDSIM_API AFluidParticles3D : public AActor {
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings", meta=(ClampMin=0))
	int particleCount = 400;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings")
	float particleSize = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings")
	bool scatterRandomly = false;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings")
	float particleSpacing = 0.06f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings")
	bool gravityEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings")
	float gravity = 9.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings")
	float particleMass = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings", meta=(ClampMin=0.0f, ClampMax=1.0f))
	float collisionDamping = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings", meta=(ClampMin=0.0f))
	float smoothingRadius = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings")
	float targetDensity = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings")
	float pressureMultiplier = 25.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fluid Settings")
	float nearPressureMultiplier = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fluid Settings")
	float viscosityStrength = 0.5f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Fluid Settings")
	FBox3f bounds;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Fluid Settings")
	FBox3f realBounds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings", meta=(ClampMin=0.0f))
	float boundsFuzziness = 0.02f;

	// Debug variables

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings|Debug")
	bool visualizeSmoothingRadius = false;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings|Debug")
	FVector3f debugOrigin = FVector3f(0.0f, 0.0f, 0.0f);
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings|Debug")
	bool debugSpacialLookup = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings|Debug")
	bool debugDensity = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings|Debug")
	float densityGridSize = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings|Debug")
	float densityRange = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings|Debug")
	float densityTargetRange = 2.0f;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings|Debug")
	float minVelocity = 0.0f;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings|Debug")
	float maxVelocity = 6.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Fluid Settings|Debug")
	float minDensity = FLT_MAX;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Fluid Settings|Debug")
	float maxDensity = FLT_MIN;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Fluid Settings|Debug")
	float avgDensity = 0.0f;

	// Sets default values for this actor's properties
	AFluidParticles3D();

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

	float SmoothingKernelVolumeFactor3D = 0;
	float SmoothingKernelDerivateiveVolumeFactor3D = 0;
	float NearSmoothingKernelVolumeFactor3D = 0;
	float NearSmoothingKernelDerivateVolumeFactor3D = 0;
	float ViscositySmoothingKernelVolumeFactor3D = 0;
public:
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	virtual void AsyncPhysicsTickActor(float DeltaTime, float SimTime) override;

private:
	const float simScale = 100.0f;
	
	/// Positions of the particles in local coordinates relative to the actor transform.
	TArray<FVector3f> positions;
	TArray<FVector3f> velocities;
	TArray<FVector2f> densities;
	TArray<FVector3f> predictedPositions;
	TArray<FVector3f> colors;

	void UpdateSimulation(float DeltaTime);
	void ResolveBoundaryCollisions(int32 i, const FVector3f& boundsCenter, const FVector3f& boundsExtent);

	void CreateParticles();
	void UpdateParticles();
	void UpdateBounds();

	float SmoothingKernel3D(float dst, float radius) const;
	float SmoothingKernelDerivative3D(float dst, float radius) const;

	float NearSmoothingKernel3D(float dst, float radius) const;
	float NearSmoothingKernelDerivative3D(float dst, float radius) const;

	float ViscositySmoothingKernel3D(float dst, float radius) const;

	FVector2f CalculateDensities(FVector3f position, const TArray<FVector3f>& particlePositions) const;
	
	float CalculatePressure(float density) const;
	float CalculateNearPressure(float nearDensity) const;
	float CalculateSharedPressure(float density1, float density2) const;
	float CalculateSharedNearPressure(float nearDensity1, float nearDensity2) const;

	FVector3f CalculatePressureForce(int32 idx, const TArray<FVector3f>& particlePositions) const;

	FVector3f CalculateViscosityForce(int32 idx, const TArray<FVector3f>& particlePositions) const;

	static FVector3f GetRandomDirection();

	void UpdateSpacialLookup(const TArray<FVector3f>& lookupPositions, float cellSize);
	void ForEachNearParticle(FVector3f origin, const TArray<FVector3f>& particlePositions, float cellSize,
	                         TFunctionRef<void (int32 i)> body) const;

	/// This array holds a pair consisting of a particle index and its cell ID.  
	TArray<TPair<int32, uint32>> particleCells;

	/// This array holds the starting index of a particle range belonging to a specific cell at the index of the cell ID 
	/// Iterating over the particleCells array from the starting index until the cell ID of the particle changes allows
	/// us to find all particle indicies belonging to the cell.
	TArray<int32> cellParticlesLookup;

	static uint32 getCellIndex(const FIntVector& cellCoords, int32 maxRange);
	static FIntVector getCellCoords(FVector3f position, float cellSize);
	static FIntVector floorVector(FVector3f v);
	
	static inline const FIntVector offsets3D[27] =
	{
		FIntVector(-1, -1, -1),
		FIntVector(-1, -1, 0),
		FIntVector(-1, -1, 1),
		FIntVector(-1, 0, -1),
		FIntVector(-1, 0, 0),
		FIntVector(-1, 0, 1),
		FIntVector(-1, 1, -1),
		FIntVector(-1, 1, 0),
		FIntVector(-1, 1, 1),
		FIntVector(0, -1, -1),
		FIntVector(0, -1, 0),
		FIntVector(0, -1, 1),
		FIntVector(0, 0, -1),
		FIntVector(0, 0, 0),
		FIntVector(0, 0, 1),
		FIntVector(0, 1, -1),
		FIntVector(0, 1, 0),
		FIntVector(0, 1, 1),
		FIntVector(1, -1, -1),
		FIntVector(1, -1, 0),
		FIntVector(1, -1, 1),
		FIntVector(1, 0, -1),
		FIntVector(1, 0, 0),
		FIntVector(1, 0, 1),
		FIntVector(1, 1, -1),
		FIntVector(1, 1, 0),
		FIntVector(1, 1, 1)
	};

	void ColorParticleByVelocity(int32 i);
	void GenerateDensityDebugMesh();
	void UpdateDensityDebugMesh();
	
	int gridWidth;
	int gridHeight;
	TArray<FVector> densityMeshVertices;
	
public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Fluid Settings")
	TObjectPtr<UInstancedStaticMeshComponent> instancedMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Fluid Settings")
	TObjectPtr<USimulationBoundsComponent> boundsComponent;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Fluid Settings")
	TObjectPtr<UProceduralMeshComponent> densityMesh;
};
