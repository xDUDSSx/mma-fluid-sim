// Fill out your copyright notice in the Description page of Project Settings.

#include "FluidBoxSPH.h"

#include "SimulationBoundsComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
// #include "ProceduralMeshComponent.h"

DEFINE_LOG_CATEGORY(FluidBoxSPH);

// Sets default values
AFluidBoxSPH::AFluidBoxSPH()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	bAsyncPhysicsTickEnabled = true; // Enable async physics tick

	boundsComponent = CreateDefaultSubobject<USimulationBoundsComponent>(TEXT("SimulationBounds"));
	RootComponent = boundsComponent;

	// Create the particle instanced static mesh component
	instancedMesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("InstancedMesh"));
	instancedMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	instancedMesh->SetSimulatePhysics(false);
	instancedMesh->NumCustomDataFloats = 3;
	instancedMesh->SetupAttachment(RootComponent);
	instancedMesh->bSelectable = false;
	instancedMesh->bRenderCustomDepth = false;

	// Assign a default sphere mesh (can be overridden in the editor)
	ConstructorHelpers::FObjectFinder<UStaticMesh> particleMesh(
		TEXT("/Script/Engine.StaticMesh'/Game/FluidSim/particleSphere.particleSphere'"));
	instancedMesh->SetStaticMesh(particleMesh.Object);
}

// Called when the game starts or when spawned
void AFluidBoxSPH::BeginPlay()
{
	Super::BeginPlay();

	UpdateBounds();
	CreateParticles();

	auto center = bounds.GetCenter();
	auto extend = bounds.GetExtent();
	center.Y -= extend.Y;
	DrawDebugSphere(GetWorld(), FVector(center.X, center.Y, center.Z), smoothingRadius, 16, FColor::Red);
}

// Called every frame
void AFluidBoxSPH::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
}

void AFluidBoxSPH::UpdateBounds() {
	bounds = boundsComponent->simulationBounds;

	auto boundsScale = boundsComponent->GetRelativeScale3D();
	instancedMesh->SetRelativeScale3D(FVector(1.0 / boundsScale.X, 1.0 / boundsScale.Y, 1.0 / boundsScale.Z));
}

// Async physics tick, should be fixed and independent of framerate. The tick rate is set in physics settings.
void AFluidBoxSPH::AsyncPhysicsTickActor(float DeltaTime, float SimTime) {
	Super::AsyncPhysicsTickActor(DeltaTime, SimTime);

	UpdateBounds();
	
	NormalizedSmoothingKernel = smoothingRadius * simulationScaleInv;
	SmoothingKernelVolumeFactor3D = 15 / (2 * UE_PI * FMath::Pow(NormalizedSmoothingKernel, 5));
	SmoothingKernelDerivateiveVolumeFactor3D = 15 / (UE_PI * FMath::Pow(NormalizedSmoothingKernel, 5));
	NearSmoothingKernelVolumeFactor3D = 15 / (UE_PI * FMath::Pow(NormalizedSmoothingKernel, 6));
	NearSmoothingKernelDerivateVolumeFactor3D = 45 / (UE_PI * FMath::Pow(NormalizedSmoothingKernel, 6));
	ViscositySmoothingKernelVolumeFactor3D = 315.f / (64.f * UE_PI * FMath::Pow(NormalizedSmoothingKernel, 9));
	
	UpdateSimulation(DeltaTime, SimTime);
	UpdateParticles();
}

void AFluidBoxSPH::CreateParticles() {
	UE_LOG(FluidBoxSPH, Log, TEXT("Initializing %d particles"), particleCount);

	particleSize = particleRadius * 2.f;
	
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
	for (int x = 0; x < cubeRoot && i < particleCount; ++x) {
		for (int y = 0; y < cubeRoot && i < particleCount; ++y) {
			for (int z = 0; z < cubeRoot && i < particleCount; ++z) {
				float posx = (x - half) * spacing;
				float posy = (y - half) * spacing;
				float posz = (z - half) * spacing;
				positions.Emplace(posx, posy, posz);
				instancedMesh->AddInstance(FTransform(FRotator::ZeroRotator, FVector(positions[i]),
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
		predictedPositions[i] = positions[i] + velocities[i] * simulationScale * constantTimeStep;
		});

	UpdateSpacialLookup(predictedPositions, smoothingRadius);

	// Calculate density for each particle
	ParallelFor(numParticles, [&](int32 i) {
		densities[i] = CalculateDensities(predictedPositions[i], predictedPositions);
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
		positions[i] += velocities[i] * simulationScale * DeltaTime;
		//ResolveBoundaryCollisions(i, boundsCenter, boundsExtent);
		ColorParticleByVelocity(i);
	});
}

void AFluidBoxSPH::ResolveBoundaryCollisions(int32 i, const FVector3f& boundsCenter,
	const FVector3f& boundsExtent) {
	FVector3f& pos = positions[i];
	FVector3f adist = pos.GetAbs();
	FVector3f aExtent = boundsExtent.GetAbs();

	if (adist.X > aExtent.X - particleRadius) {
		//pos.X = (aExtent.X - randOffset) * FMath::Sign(pos.X);
		velocities[i].X *= collisionDamping;
	}
	if (adist.Y > aExtent.Y - particleRadius) {
		//pos.Y = (aExtent.Y - randOffset) * FMath::Sign(pos.Y);
		velocities[i].Y *= collisionDamping;
	}
	if (adist.Z > aExtent.Z - particleRadius) {
		//pos.Z = (aExtent.Z - randOffset) * FMath::Sign(pos.Z);
		velocities[i].Z *= collisionDamping;
	}
}

void AFluidBoxSPH::UpdateSpacialLookup(const TArray<FVector3f>& lookupPositions, float cellSize) {
	// For each particle we determine what "cell" it is in and save that info into the particleCells array
	// Each cell is identified by a single uint32 number determined from the hash of its coordinates
	ParallelFor(lookupPositions.Num(), [&](int32 i) {
		FIntVector cellCoords = getCellCoords(lookupPositions[i], cellSize);
		uint32 cellIndex = getCellIndex(cellCoords, lookupPositions.Num());

		particleCells[i] = TPair<int32, uint32>(i, cellIndex); // Assign cell to particle
		cellParticlesLookup[i] = INT32_MAX; // Just to clear the array  
		});

	// Sort the particle cells by the cell ID
	particleCells.Sort([](const TPair<int32, uint32>& a, const TPair<int32, uint32>& b) {
		return a.Value < b.Value;
		});

	// Fill the cellParticlesLookup array
	ParallelFor(lookupPositions.Num(), [&](int32 i) {
		uint32 cell = particleCells[i].Value;
		uint32 prevCell = i == 0 ? UINT32_MAX : particleCells[i - 1].Value;
		if (cell != prevCell)
			cellParticlesLookup[cell] = i;
		});
}

void AFluidBoxSPH::ForEachNearParticle(FVector3f origin, const TArray<FVector3f>& particlePositions, float cellSize,
	TFunctionRef<void(int32 i)> body) const {
	FIntVector originCell = getCellCoords(origin, cellSize);

	// Note: On the GPU we would essentially take this code and inline it everywhere we use it
	// For now on the CPU using the lambda argument seems fine for low code complexity
	// Iterate over all 27 cells in vicinity of the origin
	for (int k = 0; k < 27; k++) {
		FIntVector offset = offsets3D[k];
		uint32 cell = getCellIndex(originCell + offset, particlePositions.Num());
		int32 cellStartIndex = cellParticlesLookup[cell];

		for (int32 j = cellStartIndex; j < particleCells.Num(); j++) {
			if (particleCells[j].Value != cell) break; // End loop when the particle cell ID changes
			int32 particleIdx = particleCells[j].Key;
			float particleDistance = (particlePositions[particleIdx] - origin).Length();
			if (particleDistance <= cellSize) {
				body(particleIdx);
			}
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

	constexpr float minValue = 1e-7f;
	float xDist = FMath::Max(particleRadius + aExtent.X - adist.X, minValue) * simulationScaleInv;
	float yDist = FMath::Max(particleRadius + aExtent.Y - adist.Y, minValue) * simulationScaleInv;
	float zDist = FMath::Max(particleRadius + aExtent.Z - adist.Z, minValue) * simulationScaleInv;

	boundaryDensities.X += boundaryDensity * SmoothingKernel3D(xDist, NormalizedSmoothingKernel);
	boundaryDensities.Y += boundaryDensity * NearSmoothingKernel3D(xDist, NormalizedSmoothingKernel);
	boundaryDensities.X += boundaryDensity * SmoothingKernel3D(yDist, NormalizedSmoothingKernel);
	boundaryDensities.Y += boundaryDensity * NearSmoothingKernel3D(yDist, NormalizedSmoothingKernel);
	boundaryDensities.X += boundaryDensity * SmoothingKernel3D(zDist, NormalizedSmoothingKernel);
	boundaryDensities.Y += boundaryDensity * NearSmoothingKernel3D(zDist, NormalizedSmoothingKernel);

	return boundaryDensities;
}

FVector2f AFluidBoxSPH::CalculateDensities(FVector3f origin, const TArray<FVector3f>& particlePositions) const {
	float density = 0;
	float nearDensity = 0;
	ForEachNearParticle(origin, particlePositions, smoothingRadius, [&](int32 i) {
		FVector3f p = particlePositions[i];
		float dst = (p - origin).Length() * simulationScaleInv;
		if (dst > NormalizedSmoothingKernel) return;

		density += particleMassInKg * SmoothingKernel3D(dst, NormalizedSmoothingKernel);
		nearDensity += particleMassInKg * NearSmoothingKernel3D(dst, NormalizedSmoothingKernel);
	});

	//solve boundary conditions for density
	FVector2f boundaryDensities = ComputeBoundaryDensityContribution(origin);

	return FVector2f(density, nearDensity) + boundaryDensities;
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
	ForEachNearParticle(position, particlePositions, smoothingRadius, [&](int32 i) {
		FVector3f diff = particlePositions[i] - position;
		FVector3f dir = diff.GetSafeNormal();
		if (i == idx || dir == FVector3f::ZeroVector)
			return;

		float distance = diff.Length() * simulationScaleInv;
		float densitySlope = SmoothingKernelDerivative3D(distance, NormalizedSmoothingKernel);
		float nearDensitySlope = NearSmoothingKernelDerivative3D(distance, NormalizedSmoothingKernel);
		float viscosityInfluence = ViscositySmoothingKernel3D(distance, NormalizedSmoothingKernel);

		const FVector2f neighbourDensity = densities[i];

		pressureForce += CalculateSharedPressure(neighbourDensity.X, density.X) * dir * densitySlope * particleMassInKg / neighbourDensity.X;
		pressureForce += CalculateSharedNearPressure(neighbourDensity.Y, density.Y) * dir * nearDensitySlope * particleMassInKg / neighbourDensity.Y;

		viscosityForce += (velocities[i] - velocity) * particleMassInKg * viscosityInfluence / neighbourDensity.X;
	});

	ComputeBoundaryInteractionForce(position, density, velocity, pressureForce, viscosityForce);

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

	const FVector3f normalX(FMath::Sign(origin.X), 0.f, 0.f);
	const FVector3f normalY(0.f, FMath::Sign(origin.Y), 0.f);
	const FVector3f normalZ(0.f, 0.f, FMath::Sign(origin.Z));

	boundaryDensities.X += boundaryDensity * SmoothingKernel3D(xDist, NormalizedSmoothingKernel);
	boundaryDensities.Y += boundaryDensity * NearSmoothingKernel3D(xDist, NormalizedSmoothingKernel);
	boundaryDensities.X += boundaryDensity * SmoothingKernel3D(yDist, NormalizedSmoothingKernel);
	boundaryDensities.Y += boundaryDensity * NearSmoothingKernel3D(yDist, NormalizedSmoothingKernel);
	boundaryDensities.X += boundaryDensity * SmoothingKernel3D(zDist, NormalizedSmoothingKernel);
	boundaryDensities.Y += boundaryDensity * NearSmoothingKernel3D(zDist, NormalizedSmoothingKernel);

	// možná si uložit celou pùvodní pressure force sem
	const float pressure = CalculateSharedPressure(density.X, boundaryDensities.X);
	const float nearPressure = CalculateSharedNearPressure(density.Y, boundaryDensities.Y);

	const float densitySlopeX = SmoothingKernelDerivative3D(xDist, NormalizedSmoothingKernel);
	const float nearDensitySlopeX = NearSmoothingKernelDerivative3D(xDist, NormalizedSmoothingKernel);
	const float viscosityInfluenceX = ViscositySmoothingKernel3D(xDist, NormalizedSmoothingKernel);

	const float densitySlopeY = SmoothingKernelDerivative3D(yDist, NormalizedSmoothingKernel);
	const float nearDensitySlopeY = NearSmoothingKernelDerivative3D(yDist, NormalizedSmoothingKernel);
	const float viscosityInfluenceY = ViscositySmoothingKernel3D(yDist, NormalizedSmoothingKernel);

	const float densitySlopeZ = SmoothingKernelDerivative3D(zDist, NormalizedSmoothingKernel);
	const float nearDensitySlopeZ = NearSmoothingKernelDerivative3D(zDist, NormalizedSmoothingKernel);
	const float viscosityInfluenceZ = ViscositySmoothingKernel3D(zDist, NormalizedSmoothingKernel);

	const float densityDivConstant = particleMassInKg / boundaryDensity;
	const float pressureConstant = pressure * densityDivConstant;
	const float nearPressureConstant = nearPressure * particleMassInKg / boundaryDensity;

	FVector3f boundaryForce(0.f, 0.f, 0.f);
	boundaryForce += pressureConstant * densitySlopeX * normalX;
	boundaryForce += pressureConstant * densitySlopeY * normalY;
	boundaryForce += pressureConstant * densitySlopeZ * normalZ;
	boundaryForce += nearPressureConstant * nearDensitySlopeX * normalX;
	boundaryForce += nearPressureConstant * nearDensitySlopeY * normalY;
	boundaryForce += nearPressureConstant * nearDensitySlopeZ * normalZ;

	pressureForce += boundaryForce * collisionDamping;
	//FVector3f boundaryVelocity = boundaryForce / boundaryDensity;
	//pressureForce -= boundaryVelocity;

	//FVector3f sharedVelocity = -velocity;
	//viscosityForce += viscosityInfluenceX * densityDivConstant * sharedVelocity;
	//viscosityForce += viscosityInfluenceY * densityDivConstant * sharedVelocity;
	//viscosityForce += viscosityInfluenceZ * densityDivConstant * sharedVelocity;
}