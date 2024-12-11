// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FluidParticles.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(FluidParticles, All, All);

class USimulationBoundsComponent;

/**
 * Fluid simulation actor represented as an instanced static mesh renderer of fluid particles.
 * Uses Smoothed Particle Hydrodynamics (SPH) as the fluid simulation model.
 * The simulation implementation is heavily inspired by the "Coding Adventure: Simulating Fluids" by Sebastian Lague.
 */
UCLASS()
class FLUIDSIM_API AFluidParticles : public AActor {
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings")
	int particleCount = 400;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings")
	float particleSize = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings")
	float particleSpacing = 34.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings")
	bool gravityEnabled = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings")
	float gravity = 800.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings")
	float particleMass = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings")
	float collisionDamping = 0.07f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings")
	float smoothingRadius = 60.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings")
	float targetDensity = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings")
	float pressureMultiplier = 6.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Fluid Settings")
	FBox3f bounds;

	// Sets default values for this actor's properties
	AFluidParticles();

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

public:
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	virtual void AsyncPhysicsTickActor(float DeltaTime, float SimTime) override;

private:
	/// Positions of the particles in local coordinates relative to the actor transform.
	TArray<FVector3f> positions;
	TArray<FVector3f> velocities;
	TArray<float> densities;
	
	void UpdateSimulation(float DeltaTime);
	void ResolveBoundaryCollisions(int32 i, const FVector3f& boundsCenter, const FVector3f& boundsExtent);

	void CreateParticles();
	void UpdateParticles();

	static float SmoothingKernel(float dst, float radius);
	static float SmoothingKernelDerivative(float dst, float radius);

	float CalculateDensity(FVector3f position);
	float CalculatePressure(float density);
	float CalculateSharedPressure(float density1, float density2);
	FVector3f CalculatePressureForce(int32 idx);

	static FVector3f GetRandomDirection();

	void UpdateSpacialLookup(float cellSize);
	void ForEachNearParticle(FVector3f origin, float cellSize, TFunctionRef<void (int32 i)> body);
	
	/// This array holds a pair consisting of a particle index and its cell ID.  
	TArray<TPair<int32, uint32>> particleCells;

	/// This array holds the starting index of a particle range belonging to a specific cell at the index of the cell ID 
	/// Iterating over the particleCells array from the starting index until the cell ID of the particle changes allows
	/// us to find all particle indicies belonging to the cell.
	TArray<int32> cellParticlesLookup;

	static uint32 getCellIndex(const FIntVector& cellCoords, int32 maxRange);
	static FIntVector getCellCoords(FVector3f position, float cellSize);
	static FIntVector floorVector(FVector3f v);

	static inline const FIntVector offsets2D[9] =
	{
		FIntVector(-1, 0, 1),
		FIntVector(0, 0, 1),
		FIntVector(1, 0, 1),
		FIntVector(-1, 0, 0),
		FIntVector(0, 0, 0),
		FIntVector(1, 0, 0),
		FIntVector(-1, 0, -1),
		FIntVector(0, 0, -1),
		FIntVector(1, 0, -1)
	};

public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Fluid Settings")
	TObjectPtr<UInstancedStaticMeshComponent> instancedMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Fluid Settings")
	TObjectPtr<USimulationBoundsComponent> boundsComponent;
};
