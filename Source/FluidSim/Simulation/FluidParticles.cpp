#include "FluidParticles.h"

#include "SimulationBoundsComponent.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "ProceduralMeshComponent.h"

DEFINE_LOG_CATEGORY(FluidParticles);

AFluidParticles::AFluidParticles() {
	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	bAsyncPhysicsTickEnabled = true; // Enable async physics tick

	// Create the particle instanced static mesh component
	instancedMesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("InstancedMesh"));
	instancedMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	instancedMesh->SetSimulatePhysics(false);
	instancedMesh->NumCustomDataFloats = 3;
	RootComponent = instancedMesh;

	// Assign a default sphere mesh (can be overridden in the editor)
	ConstructorHelpers::FObjectFinder<UStaticMesh> particleMesh(
		TEXT("/Script/Engine.StaticMesh'/Game/FluidSim/particleSphere.particleSphere'"));
	instancedMesh->SetStaticMesh(particleMesh.Object);

	// Snippet for assigning material later (copy the one from SingleParticle.h)
	// DynamicMaterialInst = UMaterialInstanceDynamic::Create(StoredMaterial, MeshComp);
	// MeshComp->SetMaterial(0, DynamicMaterialInst);

	// Create bounds child
	boundsComponent = CreateDefaultSubobject<USimulationBoundsComponent>(TEXT("SimulationBounds"));
	boundsComponent->SetupAttachment(RootComponent);

	// Create density debug mesh
	if (debugDensity) {
		densityMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("DensityMesh"));
		densityMesh->SetupAttachment(RootComponent);
		densityMesh->SetVisibility(true);
		densityMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		densityMesh->SetCastShadow(false);

		static ConstructorHelpers::FObjectFinder<UMaterialInterface> densityMaterial(
			TEXT("/Script/Engine.Material'/Game/FluidSim/DensityMaterial.DensityMaterial'"));
		if (densityMaterial.Succeeded())
			densityMesh->SetMaterial(0, densityMaterial.Object);
		else
			UE_LOG(FluidParticles, Log, TEXT("Failed to find density debug mesh material!"));
	}
}

// Called when the game starts or when spawned
void AFluidParticles::BeginPlay() {
	Super::BeginPlay();

	UpdateBounds();
	CreateParticles();
}

// Called every frame
void AFluidParticles::Tick(float DeltaTime) {
	Super::Tick(DeltaTime);

	if (visualizeSmoothingRadius) {
		DrawDebugSphere(GetWorld(), FVector((bounds.GetCenter() + debugOrigin) * 100.0f), smoothingRadius, 16,
		                FColor::Red);
	}
}

// Async physics tick, should be fixed and independent of framerate. The tick rate is set in physics settings.
void AFluidParticles::AsyncPhysicsTickActor(float DeltaTime, float SimTime) {
	Super::AsyncPhysicsTickActor(DeltaTime, SimTime);

	UpdateBounds();
	UpdateSimulation(DeltaTime);
	UpdateParticles();
}

void AFluidParticles::UpdateSimulation(float DeltaTime) {
	int32 numParticles = positions.Num();

	// Apply gravity and predict positions
	ParallelFor(numParticles, [&](int32 i) {
		if (gravityEnabled) {
			velocities[i] += FVector3f::DownVector * gravity * DeltaTime;
		}
		predictedPositions[i] = positions[i] + velocities[i] * DeltaTime;
	});

	UpdateSpacialLookup(predictedPositions, smoothingRadius);

	// Calculate density for each particle
	ParallelFor(numParticles, [&](int32 i) {
		densities[i] = CalculateDensity(predictedPositions[i], predictedPositions);
	});

	// Calculate and apply pressure forces
	ParallelFor(numParticles, [&](int32 i) {
		FVector3f pressureForce = CalculatePressureForce(i, predictedPositions);
		FVector3f pressureAcceleration = pressureForce / densities[i];
		velocities[i] += pressureAcceleration * DeltaTime;
	});

	// Update positions and apply boundary constraints
	FVector3f boundsCenter, boundsExtent;
	bounds.GetCenterAndExtents(boundsCenter, boundsExtent);

	ParallelFor(numParticles, [&](int32 i) {
		positions[i] += velocities[i] * DeltaTime;
		ResolveBoundaryCollisions(i, boundsCenter, boundsExtent);
		if (debugSpacialLookup)
			colors[i] = FVector3f(1.0, 0.0, 0.0);
		else
			ColorParticleByVelocity(i);
	});

	if (debugSpacialLookup) {
		ForEachNearParticle(debugOrigin, predictedPositions, smoothingRadius, [&](int32 i) {
			colors[i] = FVector3f(0.0, 1.0, 0.0);
		});
	}
}

void AFluidParticles::ResolveBoundaryCollisions(int32 i, const FVector3f& boundsCenter,
                                                const FVector3f& boundsExtent) {
	FVector3f& pos = positions[i];
	FVector3f adist = pos.GetAbs();
	FVector3f aExtent = boundsExtent.GetAbs();

	float randOffset = FMath::FRandRange(0.0f, boundsFuzziness);

	if (adist.X > aExtent.X) {
		pos.X = (aExtent.X - randOffset) * FMath::Sign(pos.X);
		velocities[i].X *= -1 * collisionDamping;
	}
	if (adist.Y > aExtent.Y) {
		pos.Y = (aExtent.Y - randOffset) * FMath::Sign(pos.Y);
		velocities[i].Y *= -1 * collisionDamping;
	}
	if (adist.Z > aExtent.Z) {
		pos.Z = (aExtent.Z - randOffset) * FMath::Sign(pos.Z);
		velocities[i].Z *= -1 * collisionDamping;
	}
}

void AFluidParticles::CreateParticles() {
	UE_LOG(FluidParticles, Log, TEXT("Initializing %d particles"), particleCount);
	positions.Empty();
	positions.Reserve(particleCount);

	predictedPositions.Init(FVector3f::ZeroVector, particleCount);

	velocities.Init(FVector3f::ZeroVector, particleCount);

	densities.Init(0.0f, particleCount);

	particleCells.Init(TPair<int32, uint32>(INT32_MAX, UINT32_MAX), particleCount);
	cellParticlesLookup.Init(INT32_MAX, particleCount);

	colors.Init(FVector3f::ZeroVector, particleCount);

	instancedMesh->ClearInstances();
	instancedMesh->PreAllocateInstancesMemory(particleCount);

	if (scatterRandomly) {
		FVector3f boundsCenter, boundsExtent;
		bounds.GetCenterAndExtents(boundsCenter, boundsExtent);

		for (int32 i = 0; i < particleCount; ++i) {
			FVector3f randPos = FVector3f(
				FMath::FRandRange(-boundsExtent.X, boundsExtent.X), 0.0f,
				FMath::FRandRange(-boundsExtent.Z, boundsExtent.Z));
			positions.Emplace(randPos);
			instancedMesh->AddInstance(
				FTransform(FRotator::ZeroRotator, FVector(positions[i]), FVector(particleSize / 100)));
		}
	}
	else {
		int particlesPerRow = (int)FMath::Sqrt((float)particleCount);
		int particlesPerCol = (particleCount - 1) / particlesPerRow + 1;
		float spacing = (particleSize / 100) + 2 * particleSpacing;

		for (int32 i = 0; i < particleCount; ++i) {
			float x = (i % particlesPerRow - particlesPerRow / 2.0f + 0.5f) * spacing;
			float y = (i / particlesPerRow - particlesPerCol / 2.0f + 0.5f) * spacing;
			positions.Emplace(x, 0, y);
			instancedMesh->AddInstance(FTransform(FRotator::ZeroRotator, FVector(positions[i]),
			                                      FVector(particleSize / 100)));
		}
	}

	if (debugDensity)
		GenerateDensityDebugMesh();
}

void AFluidParticles::ColorParticleByVelocity(int32 i) {
	float velocity = velocities[i].Length();
	if (velocity < minVelocity)
		minVelocity = velocity;
	if (velocity > maxVelocity)
		maxVelocity = velocity;
	float mappedVelocity = FMath::GetMappedRangeValueClamped(TRange<float>(minVelocity, maxVelocity),
	                                                         TRange<float>(0.0f, 1.0f),
	                                                         velocity);
	float hue = FMath::Lerp(190.0f, 0.0f, mappedVelocity);
	auto c = HSLColor::fromHSL(hue, 1.0f, 0.5f).getRGB();
	colors[i] = FVector3f(c[0], c[1], c[2]);
}

void AFluidParticles::UpdateParticles() {
	for (int32 i = 0; i < positions.Num(); i++) {
		instancedMesh->SetCustomDataValue(i, 0, colors[i].X);
		instancedMesh->SetCustomDataValue(i, 1, colors[i].Y);
		instancedMesh->SetCustomDataValue(i, 2, colors[i].Z);
		instancedMesh->UpdateInstanceTransform(i,
		                                       FTransform(FRotator::ZeroRotator, FVector(positions[i]),
		                                                  FVector(particleSize / 100)),
		                                       false,
		                                       false,
		                                       true);
	}
	instancedMesh->MarkRenderStateDirty();

	if (debugDensity && densityMesh)
		UpdateDensityDebugMesh();
}

void AFluidParticles::UpdateBounds() {
	realBounds = boundsComponent->simulationBounds;
	bounds = FBox3f(realBounds.Min / 100.0f, realBounds.Max / 100.0f);
}

float AFluidParticles::SmoothingKernel(float dst, float radius) {
	if (dst >= radius) return 0;
	float volume = (PI * FMath::Pow(radius, 4)) / 6;
	return ((radius - dst) * (radius - dst)) / volume;
}

float AFluidParticles::SmoothingKernelDerivative(float dst, float radius) {
	if (dst >= radius) return 0;

	float scale = 12 / (FMath::Pow(radius, 4) * PI);
	return (dst - radius) * scale;
}

float AFluidParticles::CalculateDensity(FVector3f origin, const TArray<FVector3f>& particlePositions) {
	float density = 0;
	ForEachNearParticle(origin, particlePositions, smoothingRadius, [&](int32 i) {
		FVector3f p = particlePositions[i];
		float dst = (p - origin).Length();
		float influence = SmoothingKernel(dst, smoothingRadius);
		density += particleMass * influence;
	});
	return density;
}

float AFluidParticles::CalculatePressure(float density) {
	return (density - targetDensity) * pressureMultiplier;
}

float AFluidParticles::CalculateSharedPressure(float density1, float density2) {
	float pressure1 = CalculatePressure(density1);
	float pressure2 = CalculatePressure(density2);
	return (pressure1 + pressure2) / 2;
}

FVector3f AFluidParticles::CalculatePressureForce(int32 idx, const TArray<FVector3f>& particlePositions) {
	FVector3f position = particlePositions[idx];
	FVector3f pressureForce = FVector3f::ZeroVector;
	ForEachNearParticle(position, particlePositions, smoothingRadius, [&](int32 i) {
		if (i == idx) return;
		FVector3f diff = particlePositions[i] - position;
		FVector3f dir = diff.GetSafeNormal();
		if (dir == FVector3f::ZeroVector)
			dir = GetRandomDirection();
		float slope = SmoothingKernelDerivative(diff.Length(), smoothingRadius);
		float density = densities[i];
		pressureForce += CalculateSharedPressure(density, densities[idx]) * dir * slope * particleMass / density;
	});
	return pressureForce;
}

FVector3f AFluidParticles::GetRandomDirection() {
	return FVector3f(FMath::FRandRange(-1.0f, 1.0f),
	                 0,
	                 FMath::FRandRange(-1.0f, 1.0f)).GetSafeNormal();
}

void AFluidParticles::UpdateSpacialLookup(const TArray<FVector3f>& lookupPositions, float cellSize) {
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

void AFluidParticles::ForEachNearParticle(FVector3f origin, const TArray<FVector3f>& particlePositions, float cellSize,
                                          TFunctionRef<void(int32 i)> body) {
	FIntVector originCell = getCellCoords(origin, cellSize);

	// Note: On the GPU we would essentially take this code and inline it everywhere we use it
	// For now on the CPU using the lambda argument seems fine for low code complexity
	// Iterate over all 9 cells in vicinity of the origin // TODO: Will be 27 in 3D
	for (int k = 0; k < 9; k++) {
		FIntVector offset = offsets2D[k];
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

uint32 AFluidParticles::getCellIndex(const FIntVector& cellCoords, int32 maxRange) {
	static const FUint32Vector3 hashPrimes = FUint32Vector3(15823, 440817757, 9737333);
	FUint32Vector3 unsignedCoords = FUint32Vector3(static_cast<uint32>(cellCoords.X),
	                                               static_cast<uint32>(cellCoords.Y),
	                                               static_cast<uint32>(cellCoords.Z));
	unsignedCoords *= hashPrimes;
	return (unsignedCoords.X + unsignedCoords.Y + unsignedCoords.Z) % static_cast<uint32>(maxRange);
}

FIntVector AFluidParticles::getCellCoords(FVector3f position, float cellSize) {
	return floorVector(position / cellSize);
}

FIntVector AFluidParticles::floorVector(FVector3f v) {
	return FIntVector(FMath::FloorToInt(v.X), FMath::FloorToInt(v.Y), FMath::FloorToInt(v.Z));
}

void AFluidParticles::GenerateDensityDebugMesh() {
	densityMeshVertices.Empty();
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FLinearColor> VertexColors;

	float gridSize = densityMeshGridSize;
	gridWidth = bounds.GetSize().X / gridSize;
	gridHeight = bounds.GetSize().Z / gridSize;

	for (int32 z = FMath::CeilToInt(-gridHeight / 2.0f); z <= gridHeight / 2.0; z++) {
		for (int32 x = FMath::CeilToInt(-gridWidth / 2.0f); x <= gridWidth / 2.0; x++) {
			densityMeshVertices.Add(FVector(x * gridSize, 0.0f, z * gridSize));
			Normals.Add(FVector(0, -1, 0));
			UVs.Add(FVector2D::ZeroVector);
			VertexColors.Add(FColor::Magenta);
		}
	}

	for (int32 z = 0; z < gridHeight; ++z) {
		for (int32 x = 0; x < gridWidth; ++x) {
			int32 TL = z * (gridWidth + 1) + x;
			int32 TR = TL + 1;
			int32 BL = TL + (gridWidth + 1);
			int32 BR = BL + 1;

			Triangles.Add(TL);
			Triangles.Add(BL);
			Triangles.Add(TR);

			Triangles.Add(TR);
			Triangles.Add(BL);
			Triangles.Add(BR);
		}
	}
	densityMesh->CreateMeshSection_LinearColor(0, densityMeshVertices, Triangles, Normals, UVs, VertexColors,
	                                           TArray<FProcMeshTangent>(), false);
	densityMesh->MarkRenderStateDirty();
}

void AFluidParticles::UpdateDensityDebugMesh() {
	if (densityMesh) {
		TArray<FLinearColor> VertexColors;

		float prevMinDensity = minDensity;
		float prevMaxDensity = maxDensity;
		minDensity = FLT_MAX;
		maxDensity = FLT_MIN;

		float gridSize = densityMeshGridSize;
		int counter = 0;
		float densitySum = 0.0f;
		for (int32 z = FMath::CeilToInt(-gridHeight / 2.0f); z <= gridHeight / 2.0; z++) {
			for (int32 x = FMath::CeilToInt(-gridWidth / 2.0f); x <= gridWidth / 2.0; x++) {
				float density = CalculateDensity(FVector3f(x * gridSize, 0.0f, z * gridSize), positions);
				if (density < minDensity)
					minDensity = density;
				if (density > maxDensity)
					maxDensity = density;
				densitySum += density;
				counter++;
				float densityDiff = density - targetDensity;
				float densityDiffAbs = FMath::Abs(densityDiff);

				FLinearColor color = FLinearColor::Black;
				if (densityDiffAbs > densityTargetRange) {
					float t = FMath::GetMappedRangeValueClamped(TRange<float>(densityTargetRange, densityRange),
					                                            TRange<float>(0.0f, 1.0f),
					                                            densityDiffAbs);
					if (densityDiff > 0.0f) {
						color.R = t;
					}
					else {
						color.B = t;
					}
				}
				else {
					float t = FMath::GetMappedRangeValueClamped(TRange<float>(0, densityTargetRange),
					                                            TRange<float>(0.0f, 1.0f),
					                                            densityDiffAbs);
					color.R = t;
					color.G = t;
					color.B = t;
				}
				VertexColors.Add(color);

				// density = FMath::GetMappedRangeValueClamped(TRange<float>(prevMinDensity, prevMaxDensity),
				//                                             TRange<float>(0.0f, 1.0f),
				//                                             density);
				// VertexColors.Add(FLinearColor(density, density, density));
			}
		}
		avgDensity = densitySum / counter;
		densityMesh->UpdateMeshSection_LinearColor(0, densityMeshVertices, {}, {}, VertexColors, {}, true);
		densityMesh->MarkRenderStateDirty();
	}
}
