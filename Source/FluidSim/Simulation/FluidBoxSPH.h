// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HSLColor.h"

#include "FluidBoxSPH.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(FluidBoxSPH, All, All);

class USimulationBoundsComponent;

UCLASS()
class FLUIDSIM_API AFluidBoxSPH : public AActor
{
    GENERATED_BODY()
    
public:	
    // Sets default values for this actor's properties
    AFluidBoxSPH();

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fluid Settings", meta = (ClampMin = 0))
    int particleCount = 16000;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fluid Settings")
    float particleRadius = 10.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fluid Settings")
    float massScalar = 0.5f;

    //UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fluid Settings")
    //bool scatterRandomly = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fluid Settings")
    bool gravityEnabled = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fluid Settings")
    float gravity = 9.8f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fluid Settings", meta = (ClampMin = 0.0f, ClampMax = 1.0f))
    float collisionDamping = 0.05f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fluid Settings", meta = (ClampMin = 0.0f))
    float smoothingRadius = 30.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fluid Settings")
    float targetDensity = 600.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fluid Settings")
    float pressureMultiplier = 80.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fluid Settings")
    float nearPressureMultiplier = 10.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fluid Settings")
    float viscosityStrength = 10.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fluid Settings")
    float boundaryDensity = 300.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fluid Settings")
    float maxVelocity = 6.f;
protected:
    // Called when the game starts or when spawned
    virtual void BeginPlay() override;

    void ParticleAddTick();

    static constexpr float simulationScale = 100.f;
    static constexpr float simulationScaleInv = 1.f / simulationScale;

    float particleMassInKg = 1.0f;
    float particleSize = 0.f;

    FTimerHandle ParticleAddTickTimerHandle;
    float ParticleAddTickInterval;
    int32 ParticleAddAmount;

    float SmoothingRadiusInMeters = 0;
    float SmoothingKernelVolumeFactor3D = 0;
    float SmoothingKernelDerivateiveVolumeFactor3D = 0;
    float NearSmoothingKernelVolumeFactor3D = 0;
    float NearSmoothingKernelDerivateVolumeFactor3D = 0;
    float ViscositySmoothingKernelVolumeFactor3D = 0;
private:
    FBox3f bounds;

    /// Positions of the particles in local coordinates relative to the actor transform.
    TArray<FVector> positions;
    TArray<FVector3f> borderPositions;
    TArray<FVector3f> predictedPositions;
    TArray<FVector3f> velocities;
    TArray<FVector3f> velocityIncrements;
    TArray<FVector2f> densities;
    TArray<FVector3f> colors;

    int32 activeParticles;

    /// This array holds a pair consisting of a particle index and its cell ID.  
    TArray<TPair<int32, uint32>> particleCells;

    /// This array holds a pair consisting of a border particle index and its cell ID.  
    TArray<TPair<int32, uint32>> borderParticleCells;

    /// This array holds the starting index of a particle range belonging to a specific cell at the index of the cell ID 
    /// Iterating over the particleCells array from the starting index until the cell ID of the particle changes allows
    /// us to find all particle indicies belonging to the cell.
    TArray<int32> cellParticlesLookup;

    /// the same for border particles
    TArray<int32> cellBorderParticlesLookup;

    void UpdateSimulation(float DeltaTime, float SimTime);
    void ResolveBoundaryCollisions(int32 i, const FVector3f& boundsCenter, const FVector3f& boundsExtent);

    void CreateParticles();
    void CreateBorderParticles();
    void ParticleBoxWrap(FVector3f min, FVector3f diffX, FVector3f diffY, FVector3f diffZ, bool inside);
    void AddBorderWall(FVector3f origin, FVector3f stepU, FVector3f stepV, int32 countU, int32 countV);
    void GenerateParticles(int32 count);
    void UpdateParticles();
    void UpdateBounds();

    static float CalculateParticleMass(float radiusInMeters);

    float SmoothingKernel3D(float dstInMeters, float radiusInMeters) const;
    float SmoothingKernelDerivative3D(float dstInMeters, float radiusInMeters) const;

    float NearSmoothingKernel3D(float dstInMeters, float radiusInMeters) const;
    float NearSmoothingKernelDerivative3D(float dstInMeters, float radiusInMeters) const;

    float ViscositySmoothingKernel3D(float dstInMeters, float radiusInMeters) const;

    FVector2f CalculateDensities(int32 index, const TArray<FVector3f>& particlePositions) const;

    float CalculatePressure(float density) const;
    float CalculateNearPressure(float nearDensity) const;
    float CalculateSharedPressure(float density1, float density2) const;
    float CalculateSharedNearPressure(float nearDensity1, float nearDensity2) const;

    FVector3f CalculateParticleForces(int32 idx, const TArray<FVector3f>& particlePositions) const;

    static FVector3f GetRandomDirection();

    static void SetSpatialLookup(const TArray<FVector3f>& lookupPositions, int32 particleCount, float cellSize, TArray<TPair<int32, uint32>>& cells, TArray<int32>& cellLookup);

    void UpdateSpatialLookup(const TArray<FVector3f>& lookupPositions, float cellSize);
    void ForEachNearParticle(int32 index, float cellSize, const TArray<FVector3f>& particlePositions,
        TFunctionRef<void(int32 i, FVector3f dir, float dst)> body, TFunctionRef<void(int32 i, FVector3f dir, float dst)> borderBody) const;

    static uint32 getCellIndex(const FIntVector& cellCoords, int32 maxRange);
    static FIntVector getCellCoords(FVector3f position, float cellSize);
    //static FIntVector floorVector(FVector3f v);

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
public:	
    // Called every frame
    virtual void Tick(float DeltaTime) override;

    virtual void AsyncPhysicsTickActor(float DeltaTime, float SimTime) override;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fluid Settings")
    TObjectPtr<UInstancedStaticMeshComponent> instancedMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fluid Settings")
    TObjectPtr<UInstancedStaticMeshComponent> instancedBorderMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fluid Settings")
    TObjectPtr<USimulationBoundsComponent> boundsComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fluid Settings")
    TObjectPtr<USceneComponent> obstacleRootComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fluid Settings")
    TObjectPtr<USceneComponent> fluidEmitterComponent;
};
