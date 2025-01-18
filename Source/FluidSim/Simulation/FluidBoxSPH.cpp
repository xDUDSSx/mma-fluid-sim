// Fill out your copyright notice in the Description page of Project Settings.

#include "FluidBoxSPH.h"

#include "SimulationBoundsComponent.h"
#include "Components/InstancedStaticMeshComponent.h"

DEFINE_LOG_CATEGORY(FluidBoxSPH);

// Sets default values
AFluidBoxSPH::AFluidBoxSPH()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = true;
    bAsyncPhysicsTickEnabled = true; // Enable async physics tick

    // Create the particle instanced static mesh component
    instancedMesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("InstancedMesh"));
    instancedMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    instancedMesh->SetSimulatePhysics(false);
    instancedMesh->NumCustomDataFloats = 3;
    instancedMesh->bSelectable = false;
    instancedMesh->bRenderCustomDepth = false;
    RootComponent = instancedMesh;

    instancedBorderMesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("InstancedBorderMesh"));
    instancedBorderMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    instancedBorderMesh->SetSimulatePhysics(false);
    instancedBorderMesh->NumCustomDataFloats = 3;
    instancedBorderMesh->SetupAttachment(RootComponent);
    instancedBorderMesh->bSelectable = false;
    instancedBorderMesh->bRenderCustomDepth = false;

    // Assign a default sphere mesh (can be overridden in the editor)
    static ConstructorHelpers::FObjectFinder<UStaticMesh> ParticleMesh(
        TEXT("/Script/Engine.StaticMesh'/Game/FluidSim/particleSphere.particleSphere'"));
    instancedMesh->SetStaticMesh(ParticleMesh.Object);
    instancedBorderMesh->SetStaticMesh(ParticleMesh.Object);

    boundsComponent = CreateDefaultSubobject<USimulationBoundsComponent>(TEXT("SimulationBounds"));
    boundsComponent->SetupAttachment(RootComponent);

    //create box in the scene
    //obstacle = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Obstacle"));
    //obstacle->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    //obstacle->SetSimulatePhysics(false);
    //obstacle->SetupAttachment(RootComponent);
    //
    //static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Script/Engine.StaticMesh'/Engine/BasicShapes/Cube.Cube'"));
    //obstacle->SetStaticMesh(CubeMesh.Object);
}

// Called when the game starts or when spawned
void AFluidBoxSPH::BeginPlay()
{
    Super::BeginPlay();

    UpdateBounds();
    CreateParticles();
    CreateBorderParticles();

    auto center = bounds.GetCenter();
    auto extend = bounds.GetExtent();
    center.Y -= extend.Y;
    DrawDebugSphere(GetWorld(), FVector(center.X, center.Y, center.Z), smoothingRadius, 16, FColor::Red);
}

void AFluidBoxSPH::AddBorderWall(FVector3f origin, FVector3f stepU, FVector3f stepV, int32 countU, int32 countV)
{
    FVector start(origin);
    FVector sU(stepU), sV(stepV);
    FVector shiftU(0.f);
    for (int32 i = 0; i < countU; ++i, shiftU += sU)
    {
        FVector shiftV(0.f);
        for (int32 j = 0; j < countV; ++j, shiftV += sV)
        {
            const FVector position = start + shiftU + shiftV;
            borderPositions.Emplace(position);
        }
    }
}

void AFluidBoxSPH::ParticleBoxWrap(FVector3f min, FVector3f diffX, FVector3f diffY, FVector3f diffZ, bool inside)
{
    const int32 xLen = diffX.Length();
    const int32 yLen = diffY.Length();
    const int32 zLen = diffZ.Length();

    const FVector3f max = min + diffX + diffY + diffZ;

    const FVector3f normalX = diffX / xLen;
    const FVector3f normalY = diffY / yLen;
    const FVector3f normalZ = diffZ / zLen;

    const FVector3f particleSpacingX = normalX * particleSize;
    const FVector3f particleSpacingY = normalY * particleSize;
    const FVector3f particleSpacingZ = normalZ * particleSize;
    
    const float shiftDirection = static_cast<float>(static_cast<int32>(inside) * 2 - 1);
    const FVector3f originShift = shiftDirection * (particleSpacingX + particleSpacingY + particleSpacingZ);

    const float topShift = -shiftDirection * (particleRadius + particleSize);
    const float bottomShift = topShift - shiftDirection * particleRadius;

    const FVector3f minTopLayerOrigin = min + 0.5f * originShift;
    const FVector3f minBottomLayerOrigin = minTopLayerOrigin + 0.5f * originShift;

    const FVector3f maxTopLayerOrigin = max - 0.5f * originShift;
    const FVector3f maxBottomLayerOrigin = maxTopLayerOrigin - 0.5f * originShift;

    const float xLenTop = xLen + topShift;
    const float yLenTop = yLen + topShift;
    const float zLenTop = zLen + topShift;
    
    const float xLenBottom = xLen + bottomShift;
    const float yLenBottom = yLen + bottomShift;
    const float zLenBottom = zLen + bottomShift;

    const int32 xCountTop = static_cast<int32>(xLenTop / particleSize) + 1;
    const int32 yCountTop = static_cast<int32>(yLenTop / particleSize) + 1;
    const int32 zCountTop = static_cast<int32>(zLenTop / particleSize) + 1;

    const int32 xCountBottom = static_cast<int32>(xLenBottom / particleSize) + 1;
    const int32 yCountBottom = static_cast<int32>(yLenBottom / particleSize) + 1;
    const int32 zCountBottom = static_cast<int32>(zLenBottom / particleSize) + 1;

    AddBorderWall(minTopLayerOrigin, particleSpacingX, particleSpacingY, xCountTop, yCountTop);
    AddBorderWall(minTopLayerOrigin, particleSpacingX, particleSpacingZ, xCountTop, zCountTop);
    AddBorderWall(minTopLayerOrigin, particleSpacingY, particleSpacingZ, yCountTop, zCountTop);

    AddBorderWall(minBottomLayerOrigin, particleSpacingX, particleSpacingY, xCountBottom-1, yCountBottom-1);
    AddBorderWall(minBottomLayerOrigin, particleSpacingX, particleSpacingZ, xCountBottom-1, zCountBottom-1);
    AddBorderWall(minBottomLayerOrigin, particleSpacingY, particleSpacingZ, yCountBottom-1, zCountBottom-1);

    AddBorderWall(maxTopLayerOrigin, -particleSpacingX, -particleSpacingY, xCountTop, yCountTop);
    AddBorderWall(maxTopLayerOrigin, -particleSpacingX, -particleSpacingZ, xCountTop, zCountTop);
    AddBorderWall(maxTopLayerOrigin, -particleSpacingY, -particleSpacingZ, yCountTop, zCountTop);

    AddBorderWall(maxBottomLayerOrigin, -particleSpacingX, -particleSpacingY, xCountBottom - 1, yCountBottom - 1);
    AddBorderWall(maxBottomLayerOrigin, -particleSpacingX, -particleSpacingZ, xCountBottom - 1, zCountBottom - 1);
    AddBorderWall(maxBottomLayerOrigin, -particleSpacingY, -particleSpacingZ, yCountBottom - 1, zCountBottom - 1);
}

void AFluidBoxSPH::CreateBorderParticles()
{
    FVector3f actorLocation(GetActorLocation());
    {
        FVector3f min = bounds.Min - actorLocation;
        FVector3f max = bounds.Max - actorLocation;

        float xLen = max.X - min.X;
        float yLen = max.Y - min.Y;
        float zLen = max.Z - min.Z;

        FVector3f xVec(xLen, 0, 0);
        FVector3f yVec(0, yLen, 0);
        FVector3f zVec(0, 0, zLen);

        ParticleBoxWrap(min, xVec, yVec, zVec, false);
    }

    TInlineComponentArray<UStaticMeshComponent*> obstacles;
    GetComponents(obstacles);

    for (auto* obstacle : obstacles)
    {
        FTransform obstacleToWorld = obstacle->GetComponentTransform();
        //FTransform worldToObstacle = obstacleToWorld.Inverse();
        //FBox bbWorld = obstacle->GetStaticMesh()->GetBoundingBox().TransformBy(obstacleToWorld);
        //FBox bb = bbWorld.TransformBy(worldToObstacle);

        FBox bb = obstacle->GetStaticMesh()->GetBoundingBox();

        FVector localCornerX(bb.Max.X, bb.Min.Y, bb.Min.Z);
        FVector localCornerY(bb.Min.X, bb.Max.Y, bb.Min.Z);
        FVector localCornerZ(bb.Min.X, bb.Min.Y, bb.Max.Z);

        FVector3f min(obstacleToWorld.TransformPosition(bb.Min));
        FVector3f cornerX(obstacleToWorld.TransformPosition(localCornerX));
        FVector3f cornerY(obstacleToWorld.TransformPosition(localCornerY));
        FVector3f cornerZ(obstacleToWorld.TransformPosition(localCornerZ));

        FVector3f xVec = cornerX - min;
        FVector3f yVec = cornerY - min;
        FVector3f zVec = cornerZ - min;

        min -= actorLocation;

        ParticleBoxWrap(min, xVec, yVec, zVec, true);
    }
    //float particleScale = particleSize * simulationScaleInv;
    //FVector3f borderColor(0.2f, 1.f, 1.f);
    //for (int32 i = 0; i < borderPositions.Num(); ++i)
    //{
    //    instancedBorderMesh->AddInstance(FTransform(FRotator::ZeroRotator, FVector(borderPositions[i]), FVector(particleScale)));
    //    instancedBorderMesh->SetCustomDataValue(i, 0, borderColor.X);
    //    instancedBorderMesh->SetCustomDataValue(i, 1, borderColor.Y);
    //    instancedBorderMesh->SetCustomDataValue(i, 2, borderColor.Z);
    //}

    borderParticleCells.Init(TPair<int32, uint32>(INT32_MAX, UINT32_MAX), borderPositions.Num());
    cellBorderParticlesLookup.Init(INT32_MAX, borderPositions.Num());

    SetSpatialLookup(borderPositions, smoothingRadius, borderParticleCells, cellBorderParticlesLookup);
}

// Called every frame
void AFluidBoxSPH::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
}

void AFluidBoxSPH::UpdateBounds() {
    particleSize = particleRadius * 2.f;

    bounds = boundsComponent->simulationBounds;

    //auto boundsScale = boundsComponent->GetRelativeScale3D();
    //FVector invScale(1.0 / boundsScale.X, 1.0 / boundsScale.Y, 1.0 / boundsScale.Z);
    //instancedMesh->SetRelativeScale3D(invScale);
    //instancedBorderMesh->SetRelativeScale3D(invScale);
}

// Async physics tick, should be fixed and independent of framerate. The tick rate is set in physics settings.
void AFluidBoxSPH::AsyncPhysicsTickActor(float DeltaTime, float SimTime) {
    Super::AsyncPhysicsTickActor(DeltaTime, SimTime);

    UpdateBounds();
    
    SmoothingRadiusInMeters = smoothingRadius * simulationScaleInv;
    SmoothingKernelVolumeFactor3D = 15 / (2 * UE_PI * FMath::Pow(SmoothingRadiusInMeters, 5));
    SmoothingKernelDerivateiveVolumeFactor3D = 15 / (UE_PI * FMath::Pow(SmoothingRadiusInMeters, 5));
    NearSmoothingKernelVolumeFactor3D = 15 / (UE_PI * FMath::Pow(SmoothingRadiusInMeters, 6));
    NearSmoothingKernelDerivateVolumeFactor3D = 45 / (UE_PI * FMath::Pow(SmoothingRadiusInMeters, 6));
    ViscositySmoothingKernelVolumeFactor3D = 315.f / (64.f * UE_PI * FMath::Pow(SmoothingRadiusInMeters, 9));
    
    UpdateSimulation(DeltaTime, SimTime);
    UpdateParticles();
}

void AFluidBoxSPH::CreateParticles() {
    UE_LOG(FluidBoxSPH, Log, TEXT("Initializing %d particles"), particleCount);
    
    positions.Empty();
    positions.Reserve(particleCount);

    predictedPositions.Init(FVector3f::ZeroVector, particleCount);

    velocities.Init(FVector3f::ZeroVector, particleCount);
    velocityIncrements.Init(FVector3f::ZeroVector, particleCount);

    densities.Init(FVector2f::ZeroVector, particleCount);

    particleCells.Init(TPair<int32, uint32>(INT32_MAX, UINT32_MAX), particleCount);
    cellParticlesLookup.Init(INT32_MAX, particleCount);

    colors.Init(FVector3f::ZeroVector, particleCount);

    instancedMesh->ClearInstances();
    instancedMesh->PreAllocateInstancesMemory(particleCount);

    float particleScale = particleSize * simulationScaleInv;
    particleMassInKg = CalculateParticleMass(particleScale * massScalar);
    int cubeRoot = FMath::CeilToInt(cbrt((float)particleCount));
    float spacing = particleSize + 0.1;
    
    int i = 0;
    float half = cubeRoot / 2;
    //FTransform localToWorld = GetActorTransform();
    for (int x = 0; x < cubeRoot && i < particleCount; ++x) {
        for (int y = 0; y < cubeRoot && i < particleCount; ++y) {
            for (int z = 0; z < cubeRoot && i < particleCount; ++z) {
                float posx = (x - half) * spacing;
                float posy = (y - half) * spacing;
                float posz = (z - half) * spacing;
                //float posx = (x - half);
                //float posy = (y - half);
                //float posz = (z - half);
                positions.Emplace(posx, posy, posz);
                instancedMesh->AddInstance(FTransform(FRotator::ZeroRotator, positions[i],
                    FVector(particleScale)));
                ++i;
            }
        }
    }

}

float AFluidBoxSPH::CalculateParticleMass(float radiusInMeters)
{
    return (4.f / 3.f) * UE_PI * radiusInMeters * radiusInMeters * radiusInMeters * 1000.f;
}

void AFluidBoxSPH::UpdateParticles() {
    particleSize = particleRadius * 2.f;
    float particleScale = particleSize * simulationScaleInv;
    particleMassInKg = CalculateParticleMass(particleScale * massScalar);

    for (int32 i = 0; i < positions.Num(); i++) {
        instancedMesh->SetCustomDataValue(i, 0, colors[i].X);
        instancedMesh->SetCustomDataValue(i, 1, colors[i].Y);
        instancedMesh->SetCustomDataValue(i, 2, colors[i].Z);
        instancedMesh->UpdateInstanceTransform(i,
            FTransform(FRotator::ZeroRotator, FVector(positions[i]),
                FVector(particleScale)),
            false,
            false,
            true);
    }
    instancedMesh->MarkRenderStateDirty();
}

void AFluidBoxSPH::ColorParticleByVelocity(int32 i) {
    float velocity = velocities[i].Length();
    float mappedVelocity = FMath::GetMappedRangeValueClamped(TRange<float>(0.f, maxVelocity),
        TRange<float>(0.0f, 1.0f),
        velocity);
    float hue = FMath::Lerp(190.0f, 0.0f, mappedVelocity);
    auto c = HSLColor::fromHSL(hue, 1.0f, 0.5f).getRGB();
    colors[i] = FVector3f(c[0], c[1], c[2]);
}

void AFluidBoxSPH::UpdateSimulation(float DeltaTime, float SimTime) {
    int32 numParticles = positions.Num();

    constexpr float constantTimeStep = 1.f / 120.f;

    // Apply gravity and predict positions
    ParallelFor(numParticles, [&](int32 i) {
        if (gravityEnabled) {
            velocities[i] += FVector3f::DownVector * gravity * DeltaTime;
        }
        FVector3f pos(positions[i]);
        predictedPositions[i] = pos + velocities[i] * simulationScale * constantTimeStep;
    });

    UpdateSpatialLookup(predictedPositions, smoothingRadius);

    // Calculate density for each particle
    ParallelFor(numParticles, [&](int32 i) {
        densities[i] = CalculateDensities(i, predictedPositions);
    });

    // Calculate and apply pressure forces
    ParallelFor(numParticles, [&](int32 i) {
        velocityIncrements[i] = CalculateParticleForces(i, predictedPositions) * DeltaTime;
    });

    // Update positions and apply boundary constraints
    FVector3f boundsCenter, boundsExtent;
    bounds.GetCenterAndExtents(boundsCenter, boundsExtent);

    ParallelFor(numParticles, [&](int32 i) {
        velocities[i] += velocityIncrements[i];
        FVector3f posDelta = velocities[i] * simulationScale * DeltaTime;
        positions[i] += FVector(posDelta);
        //ResolveBoundaryCollisions(i, boundsCenter, boundsExtent);
        ColorParticleByVelocity(i);
    });
}

void AFluidBoxSPH::ResolveBoundaryCollisions(int32 i, const FVector3f& boundsCenter,
    const FVector3f& boundsExtent) {
    FVector& pos = positions[i];
    FVector adist = pos.GetAbs();
    FVector aExtent(boundsExtent.GetAbs());

    if (adist.X > aExtent.X - particleSize) {
        pos.X = (aExtent.X - particleSize) * FMath::Sign(pos.X);
        velocities[i].X *= collisionDamping;
    }
    if (adist.Y > aExtent.Y - particleSize) {
        pos.Y = (aExtent.Y - particleSize) * FMath::Sign(pos.Y);
        velocities[i].Y *= collisionDamping;
    }
    if (adist.Z > aExtent.Z - particleSize) {
        pos.Z = (aExtent.Z - particleSize) * FMath::Sign(pos.Z);
        velocities[i].Z *= collisionDamping;
    }
}

void AFluidBoxSPH::SetSpatialLookup(const TArray<FVector3f>& lookupPositions, float cellSize, TArray<TPair<int32, uint32>>& cells, TArray<int32>& cellLookup)
{
    // For each particle we determine what "cell" it is in and save that info into the particleCells array
    // Each cell is identified by a single uint32 number determined from the hash of its coordinates
    ParallelFor(lookupPositions.Num(), [&cells, &cellLookup, &lookupPositions, cellSize](int32 i) {
        FIntVector cellCoords = getCellCoords(lookupPositions[i], cellSize);
        uint32 cellIndex = getCellIndex(cellCoords, lookupPositions.Num());

        cells[i] = TPair<int32, uint32>(i, cellIndex); // Assign cell to particle
        cellLookup[i] = INT32_MAX; // Just to clear the array  
    });

    // Sort the particle cells by the cell ID
    cells.Sort([](const TPair<int32, uint32>& a, const TPair<int32, uint32>& b) {
        return a.Value < b.Value;
    });

    // Fill the cellParticlesLookup array
    ParallelFor(lookupPositions.Num(), [&cells, &cellLookup](int32 i) {
        uint32 cell = cells[i].Value;
        uint32 prevCell = i == 0 ? UINT32_MAX : cells[i - 1].Value;
        if (cell != prevCell)
            cellLookup[cell] = i;
    });
}

void AFluidBoxSPH::UpdateSpatialLookup(const TArray<FVector3f>& lookupPositions, float cellSize) {
    SetSpatialLookup(lookupPositions, cellSize, particleCells, cellParticlesLookup);
}

void AFluidBoxSPH::ForEachNearParticle(int32 index, float cellSize, const TArray<FVector3f>& particlePositions,
    TFunctionRef<void(int32 i, FVector3f dir, float dst)> body, TFunctionRef<void(int32 i, FVector3f dir, float dst)> borderBody) const
{
    FVector3f origin = particlePositions[index];
    FIntVector originCell = getCellCoords(origin, cellSize);

    // Note: On the GPU we would essentially take this code and inline it everywhere we use it
    // For now on the CPU using the lambda argument seems fine for low code complexity
    // Iterate over all 27 cells in vicinity of the origin
    for (int k = 0; k < 27; k++) {
        FIntVector offset = offsets3D[k];
        uint32 particlesCell = getCellIndex(originCell + offset, particlePositions.Num());
        uint32 borderParticlesCell = getCellIndex(originCell + offset, borderPositions.Num());

        int32 particlesCellStartIndex = cellParticlesLookup[particlesCell];
        int32 borderParticlesCellStartIndex = cellBorderParticlesLookup[borderParticlesCell];

        int32 j = particlesCellStartIndex;
        while (j < particleCells.Num() && particleCells[j].Value == particlesCell)
        {
            int32 particleIdx = particleCells[j].Key;
            FVector3f diff = particlePositions[particleIdx] - origin;
            float particleDistance = diff.Length();
            if (particleIdx != index && particleDistance > UE_SMALL_NUMBER && particleDistance <= cellSize) {
                body(particleIdx, diff / particleDistance, particleDistance);
            }
            ++j;
        }
        j = borderParticlesCellStartIndex;
        while (j < borderParticleCells.Num() && borderParticleCells[j].Value == borderParticlesCell)
        {
            int particleIdx = borderParticleCells[j].Key;
            FVector3f diff = borderPositions[particleIdx] - origin;
            float particleDistance = diff.Length();
            if (particleIdx != index && particleDistance > UE_SMALL_NUMBER && particleDistance <= cellSize) {
                borderBody(particleIdx, diff / particleDistance, particleDistance);
            }
            ++j;
        }
    }
}

uint32 AFluidBoxSPH::getCellIndex(const FIntVector& cellCoords, int32 maxRange) {
    static const FUint32Vector3 hashPrimes = FUint32Vector3(15823, 440817757, 9737333);
    FUint32Vector3 unsignedCoords = FUint32Vector3(static_cast<uint32>(cellCoords.X),
        static_cast<uint32>(cellCoords.Y),
        static_cast<uint32>(cellCoords.Z));
    unsignedCoords *= hashPrimes;
    return (unsignedCoords.X + unsignedCoords.Y + unsignedCoords.Z) % static_cast<uint32>(maxRange);
}

FIntVector AFluidBoxSPH::getCellCoords(FVector3f position, float cellSize) {
    auto gridSnap = position / cellSize;
    return FIntVector(FMath::FloorToInt(gridSnap.X), FMath::FloorToInt(gridSnap.Y), FMath::FloorToInt(gridSnap.Z));
}

FVector3f AFluidBoxSPH::GetRandomDirection() {
    return FVector3f(FMath::FRandRange(-1.0f, 1.0f),
        0,
        FMath::FRandRange(-1.0f, 1.0f)).GetSafeNormal();
}

float AFluidBoxSPH::ViscositySmoothingKernel3D(float dstInMeters, float radiusInMeters) const {
    float value = radiusInMeters * radiusInMeters - dstInMeters * dstInMeters;
    return value * value * value * ViscositySmoothingKernelVolumeFactor3D;
}

float AFluidBoxSPH::SmoothingKernel3D(float dstInMeters, float radiusInMeters) const {
    if (dstInMeters >= radiusInMeters) return 0;
    const float diff = (radiusInMeters - dstInMeters);
    return (diff * diff) * SmoothingKernelVolumeFactor3D;
}

float AFluidBoxSPH::SmoothingKernelDerivative3D(float dstInMeters, float radiusInMeters) const {
    if (dstInMeters >= radiusInMeters) return 0;
    return (dstInMeters - radiusInMeters) * SmoothingKernelDerivateiveVolumeFactor3D;
}

float AFluidBoxSPH::NearSmoothingKernel3D(float dstInMeters, float radiusInMeters) const {
    if (dstInMeters >= radiusInMeters) return 0;
    const float diff = (radiusInMeters - dstInMeters);
    return diff * diff * diff * NearSmoothingKernelVolumeFactor3D;
}

float AFluidBoxSPH::NearSmoothingKernelDerivative3D(float dstInMeters, float radiusInMeters) const {
    if (dstInMeters >= radiusInMeters) return 0;
    const float diff = radiusInMeters - dstInMeters;
    return -diff * diff * NearSmoothingKernelDerivateVolumeFactor3D;
}

FVector2f AFluidBoxSPH::ComputeBoundaryDensityContribution(FVector3f origin) const
{
    FVector3f adist = origin.GetAbs();
    FVector3f aExtent = bounds.GetExtent().GetAbs();

    FVector2f boundaryDensities(0.f, 0.f);

    constexpr float minValue = 1e-4f;
    float xDist = FMath::Max(particleRadius + aExtent.X - adist.X, minValue) * simulationScaleInv;
    float yDist = FMath::Max(particleRadius + aExtent.Y - adist.Y, minValue) * simulationScaleInv;
    float zDist = FMath::Max(particleRadius + aExtent.Z - adist.Z, minValue) * simulationScaleInv;

    //float xDist = particleRadius + aExtent.X - adist.X * simulationScaleInv;
    //float yDist = particleRadius + aExtent.Y - adist.Y * simulationScaleInv;
    //float zDist = particleRadius + aExtent.Z - adist.Z * simulationScaleInv;

    boundaryDensities.X += boundaryDensity * SmoothingKernel3D(xDist, SmoothingRadiusInMeters);
    //boundaryDensities.Y += boundaryDensity * NearSmoothingKernel3D(xDist, NormalizedSmoothingKernel);
    boundaryDensities.X += boundaryDensity * SmoothingKernel3D(yDist, SmoothingRadiusInMeters);
    //boundaryDensities.Y += boundaryDensity * NearSmoothingKernel3D(yDist, NormalizedSmoothingKernel);
    boundaryDensities.X += boundaryDensity * SmoothingKernel3D(zDist, SmoothingRadiusInMeters);
    //boundaryDensities.Y += boundaryDensity * NearSmoothingKernel3D(zDist, NormalizedSmoothingKernel);

    return boundaryDensities;
}

FVector2f AFluidBoxSPH::CalculateDensities(int32 index, const TArray<FVector3f>& particlePositions) const {
    
    FVector3f origin = particlePositions[index];

    float density = particleMassInKg * SmoothingKernel3D(0.f, SmoothingRadiusInMeters);
    float nearDensity = particleMassInKg * NearSmoothingKernel3D(0.f, SmoothingRadiusInMeters);

    ForEachNearParticle(index, smoothingRadius, particlePositions, [&](int32 i, FVector3f dir, float dst) {
        const float destinationInMeters = dst * simulationScaleInv;

        density += particleMassInKg * SmoothingKernel3D(destinationInMeters, SmoothingRadiusInMeters);
        nearDensity += particleMassInKg * NearSmoothingKernel3D(destinationInMeters, SmoothingRadiusInMeters);
    }, [&](int32 i, FVector3f dir, float dst) {
        float destinationInMeters = dst * simulationScaleInv;
        density += boundaryDensity * SmoothingKernel3D(destinationInMeters, SmoothingRadiusInMeters);
        nearDensity += boundaryDensity * NearSmoothingKernel3D(destinationInMeters, SmoothingRadiusInMeters);
    });

    return FVector2f(density, nearDensity);
}

float AFluidBoxSPH::CalculatePressure(float density) const {
    return (density - targetDensity) * pressureMultiplier;
}

float AFluidBoxSPH::CalculateNearPressure(float nearDensity) const {
    return nearDensity * nearPressureMultiplier;
}
float AFluidBoxSPH::CalculateSharedPressure(float density1, float density2) const {
    float pressure1 = CalculatePressure(density1);
    float pressure2 = CalculatePressure(density2);
    return (pressure1 + pressure2) * 0.5f;
}

float AFluidBoxSPH::CalculateSharedNearPressure(float nearDensity1, float nearDensity2) const
{
    float pressure1 = CalculateNearPressure(nearDensity1);
    float pressure2 = CalculateNearPressure(nearDensity2);
    return (pressure1 + pressure2) * 0.5f;
}

FVector3f AFluidBoxSPH::CalculateParticleForces(int32 idx, const TArray<FVector3f>& particlePositions) const
{
    const FVector3f position = particlePositions[idx];
    const FVector2f density = densities[idx];
    const FVector3f velocity = velocities[idx];
    FVector3f viscosityForce = FVector3f::ZeroVector;
    FVector3f pressureForce = FVector3f::ZeroVector;
    ForEachNearParticle(idx, smoothingRadius, particlePositions, [&](int32 i, FVector3f dir, float dst) {
        const float distanceInMeters = dst * simulationScaleInv;
        const float densitySlope = SmoothingKernelDerivative3D(distanceInMeters, SmoothingRadiusInMeters);
        const float nearDensitySlope = NearSmoothingKernelDerivative3D(distanceInMeters, SmoothingRadiusInMeters);
        const float viscosityInfluence = ViscositySmoothingKernel3D(distanceInMeters, SmoothingRadiusInMeters);

        const FVector2f neighbourDensity = densities[i];

        pressureForce += CalculateSharedPressure(neighbourDensity.X, density.X) * dir * densitySlope * particleMassInKg / neighbourDensity.X;
        pressureForce += CalculateSharedNearPressure(neighbourDensity.Y, density.Y) * dir * nearDensitySlope * particleMassInKg / neighbourDensity.Y;

        viscosityForce += (velocities[i] - velocity) * particleMassInKg * viscosityInfluence / neighbourDensity.X;
    }, [&](int32 i, FVector3f dir, float dst) {
        FVector2f boundaryDensities(0.f);
        const float distanceInMeters = dst * simulationScaleInv;
        boundaryDensities.X = boundaryDensity * SmoothingKernel3D(distanceInMeters, SmoothingRadiusInMeters);
        boundaryDensities.Y = boundaryDensity * NearSmoothingKernel3D(distanceInMeters, SmoothingRadiusInMeters);
        
        const float pressure = CalculateSharedPressure(density.X, boundaryDensities.X);
        const float nearPressure = CalculateSharedNearPressure(density.Y, boundaryDensities.Y);
        const float densitySlope = SmoothingKernelDerivative3D(distanceInMeters, SmoothingRadiusInMeters);
        const float nearDensitySlope = NearSmoothingKernelDerivative3D(distanceInMeters, SmoothingRadiusInMeters);
        const float viscosityInfluence = ViscositySmoothingKernel3D(distanceInMeters, SmoothingRadiusInMeters);

        pressureForce += pressure * particleMassInKg * densitySlope * dir / boundaryDensity;
        pressureForce -= nearPressure * particleMassInKg * nearDensitySlope * dir / boundaryDensity;

        //viscosityForce += (-velocity) * particleMassInKg * viscosityInfluence / boundaryDensity;
    });

    //ComputeBoundaryInteractionForce(position, density, velocity, pressureForce, viscosityForce);

    const FVector3f pressureAcceleration = pressureForce / densities[idx].X;
    return viscosityForce * viscosityStrength + pressureAcceleration;
}

void AFluidBoxSPH::ComputeBoundaryInteractionForce(const FVector3f origin, FVector2f density, FVector3f velocity, FVector3f& pressureForce, FVector3f& viscosityForce) const
{
    FVector3f adist = origin.GetAbs();
    FVector3f aExtent = bounds.GetExtent().GetAbs();

    FVector2f boundaryDensities(0.f, 0.f);

    constexpr float minValue = 1e-4f;
    float xDist = FMath::Max(particleRadius + aExtent.X - adist.X, minValue) * simulationScaleInv;
    float yDist = FMath::Max(particleRadius + aExtent.Y - adist.Y, minValue) * simulationScaleInv;
    float zDist = FMath::Max(particleRadius + aExtent.Z - adist.Z, minValue) * simulationScaleInv;

    //float xDist = particleRadius + aExtent.X - adist.X * simulationScaleInv;
    //float yDist = particleRadius + aExtent.Y - adist.Y * simulationScaleInv;
    //float zDist = particleRadius + aExtent.Z - adist.Z * simulationScaleInv;


    const FVector3f normalX(FMath::Sign(origin.X), 0.f, 0.f);
    const FVector3f normalY(0.f, FMath::Sign(origin.Y), 0.f);
    const FVector3f normalZ(0.f, 0.f, FMath::Sign(origin.Z));

    FVector2f boundaryDensitiesX(0.f);
    FVector2f boundaryDensitiesY(0.f);
    FVector2f boundaryDensitiesZ(0.f);

    boundaryDensitiesX.X += boundaryDensity * SmoothingKernel3D(xDist, SmoothingRadiusInMeters);
    //boundaryDensitiesX.Y += boundaryDensity * NearSmoothingKernel3D(xDist, NormalizedSmoothingKernel);
    boundaryDensitiesY.X += boundaryDensity * SmoothingKernel3D(yDist, SmoothingRadiusInMeters);
    //boundaryDensitiesY.Y += boundaryDensity * NearSmoothingKernel3D(yDist, NormalizedSmoothingKernel);
    boundaryDensitiesZ.X += boundaryDensity * SmoothingKernel3D(zDist, SmoothingRadiusInMeters);
    //boundaryDensitiesZ.Y += boundaryDensity * NearSmoothingKernel3D(zDist, NormalizedSmoothingKernel);

    //boundaryDensities = boundaryDensitiesX + boundaryDensitiesY + boundaryDensitiesZ;

    const float pressureX = CalculateSharedPressure(density.X, boundaryDensitiesX.X);
    //const float nearPressureX = CalculateSharedNearPressure(density.Y, boundaryDensitiesX.Y);
    const float pressureY = CalculateSharedPressure(density.X, boundaryDensitiesY.X);
    //const float nearPressureY = CalculateSharedNearPressure(density.Y, boundaryDensitiesY.Y);
    const float pressureZ = CalculateSharedPressure(density.X, boundaryDensitiesZ.X);
    //const float nearPressureZ = CalculateSharedNearPressure(density.Y, boundaryDensitiesZ.Y);

    //const float pressure = CalculateSharedPressure(density.X, boundaryDensity);
    //const float nearPressure = CalculateSharedNearPressure(density.Y, boundaryDensity);

    const float densitySlopeX = SmoothingKernelDerivative3D(xDist, SmoothingRadiusInMeters);
    //const float nearDensitySlopeX = NearSmoothingKernelDerivative3D(xDist, NormalizedSmoothingKernel);
    //const float viscosityInfluenceX = ViscositySmoothingKernel3D(xDist, NormalizedSmoothingKernel);

    const float densitySlopeY = SmoothingKernelDerivative3D(yDist, SmoothingRadiusInMeters);
    //const float nearDensitySlopeY = NearSmoothingKernelDerivative3D(yDist, NormalizedSmoothingKernel);
    //const float viscosityInfluenceY = ViscositySmoothingKernel3D(yDist, NormalizedSmoothingKernel);

    const float densitySlopeZ = SmoothingKernelDerivative3D(zDist, SmoothingRadiusInMeters);
    //const float nearDensitySlopeZ = NearSmoothingKernelDerivative3D(zDist, NormalizedSmoothingKernel);
    //const float viscosityInfluenceZ = ViscositySmoothingKernel3D(zDist, NormalizedSmoothingKernel);

    //const float densityDivConstant = particleMassInKg / boundaryDensity;
    //const float pressureConstant = pressure * densityDivConstant;
    //const float nearPressureConstant = nearPressure * particleMassInKg / boundaryDensity;

    constexpr float eps = 1e-7;
    FVector3f boundaryForce(0.f, 0.f, 0.f);
    boundaryForce += pressureX * particleMassInKg * densitySlopeX * normalX / boundaryDensity;
    boundaryForce += pressureY * particleMassInKg * densitySlopeY * normalY / boundaryDensity;
    boundaryForce += pressureZ * particleMassInKg * densitySlopeZ * normalZ / boundaryDensity;

    //boundaryForce += nearPressure * particleMassInKg * nearDensitySlopeX * normalX / boundaryDensity;
    //boundaryForce += nearPressure * particleMassInKg * nearDensitySlopeY * normalY / boundaryDensity;
    //boundaryForce += nearPressure * particleMassInKg * nearDensitySlopeZ * normalZ / boundaryDensity;

    //if (boundaryDensitiesX.X > eps)
    //	boundaryForce += pressureX * particleMassInKg * densitySlopeX * normalX / (boundaryDensitiesX.X);
    //if (boundaryDensitiesY.X > eps)
    //	boundaryForce += pressureY * particleMassInKg * densitySlopeY * normalY / (boundaryDensitiesY.X);
    //if (boundaryDensitiesZ.X > eps)
    //	boundaryForce += pressureZ * particleMassInKg * densitySlopeZ * normalZ / (boundaryDensitiesZ.X);
    //
    //if (boundaryDensitiesX.Y > eps)
    //	boundaryForce += nearPressureX * particleMassInKg * nearDensitySlopeX * normalX / boundaryDensitiesX.Y;
    //if (boundaryDensitiesY.Y > eps)
    //	boundaryForce += nearPressureY * particleMassInKg * nearDensitySlopeY * normalY / boundaryDensitiesY.Y;
    //if (boundaryDensitiesZ.Y > eps)
    //	boundaryForce += nearPressureZ * particleMassInKg * nearDensitySlopeZ * normalZ / boundaryDensitiesZ.Y;

    pressureForce += boundaryForce;
    //FVector3f boundaryVelocity = boundaryForce / boundaryDensity;
    //pressureForce -= boundaryVelocity;

    //FVector3f sharedVelocity = -velocity;
    //viscosityForce += viscosityInfluenceX * densityDivConstant * sharedVelocity;
    //viscosityForce += viscosityInfluenceY * densityDivConstant * sharedVelocity;
    //viscosityForce += viscosityInfluenceZ * densityDivConstant * sharedVelocity;
}