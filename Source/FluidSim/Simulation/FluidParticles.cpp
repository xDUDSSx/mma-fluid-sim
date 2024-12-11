#include "FluidParticles.h"

#include "SimulationBoundsComponent.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "GeometryCollection/GeometryCollectionSimulationTypes.h"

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
	RootComponent = instancedMesh;

	// Assign a default sphere mesh (can be overridden in the editor)
	ConstructorHelpers::FObjectFinder<UStaticMesh> particleMesh(TEXT("/Script/Engine.StaticMesh'/Game/FluidSim/particleSphere.particleSphere'"));
	instancedMesh->SetStaticMesh(particleMesh.Object);

	// Snippet for assigning material later (copy the one from SingleParticle.h)
	// DynamicMaterialInst = UMaterialInstanceDynamic::Create(StoredMaterial, MeshComp);
	// MeshComp->SetMaterial(0, DynamicMaterialInst);

	// Create bounds child
	boundsComponent = CreateDefaultSubobject<USimulationBoundsComponent>(TEXT("SimulationBounds"));
	boundsComponent->SetupAttachment(RootComponent);
}

// Called when the game starts or when spawned
void AFluidParticles::BeginPlay() {
	Super::BeginPlay();

	CreateParticles();
	
	// Debug: Check if async physics is enabled
	if (GetWorld()->GetPhysicsScene())
	{
		UE_LOG(LogTemp, Warning, TEXT("Async Physics is enabled in this world."));
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("Async Physics is NOT enabled in this world."));
	}
}

// Called every frame
void AFluidParticles::Tick(float DeltaTime) {
	Super::Tick(DeltaTime);
}

// Async physics tick, should be fixed and independent of framerate. The tick rate is set in physics settings.
void AFluidParticles::AsyncPhysicsTickActor(float DeltaTime, float SimTime) {
	Super::AsyncPhysicsTickActor(DeltaTime, SimTime);
	
	// Update bounds
	bounds = boundsComponent->simulationBounds;

	UpdateSimulation(DeltaTime);
	UpdateParticles();
}

void AFluidParticles::UpdateSimulation(float DeltaTime) {
	// Apply gravity and calculate density for each particle
	for (int32 i = 0; i < positions.Num(); i++) {
		if (gravityEnabled) {
			velocities[i] += FVector::DownVector * gravity * DeltaTime;
		}
		densities[i] = CalculateDensity(positions[i]);
	}

	// Calculate and apply pressure forces
	for (int32 i = 0; i < positions.Num(); i++) {
		FVector pressureForce = CalculatePressureForce(i);
		FVector pressureAcceleration = pressureForce / densities[i];
		velocities[i] += pressureAcceleration * DeltaTime;
	}

	// Update positions and apply boundary constraints
	FVector boundsCenter, boundsExtent;
	bounds.GetCenterAndExtents(boundsCenter, boundsExtent);
	for (int32 i = 0; i < positions.Num(); i++) {
		positions[i] += velocities[i] * DeltaTime;
		ResolveBoundaryCollisions(i, boundsCenter, boundsExtent);
	}
}


void AFluidParticles::ResolveBoundaryCollisions(int32 i, const FVector& boundsCenter, const FVector& boundsExtent) {
	FVector& pos = positions[i];
	FVector adist = pos.GetAbs();
	FVector aExtent = boundsExtent.GetAbs();

	if (adist.X > aExtent.X) {
		pos.X = aExtent.X * FMath::Sign(pos.X);
		velocities[i].X *= -1 * collisionDamping;
	}
	if (adist.Y > aExtent.Y) {
		pos.Y = aExtent.Y * FMath::Sign(pos.Y);
		velocities[i].Y *= -1 * collisionDamping;
	}
	if (adist.Z > aExtent.Z) {
		pos.Z = aExtent.Z * FMath::Sign(pos.Z);
		velocities[i].Z *= -1 * collisionDamping;
	}
}

void AFluidParticles::CreateParticles() {
	UE_LOG(FluidParticles, Log, TEXT("Initializing %d particles"), particleCount);
	positions.Empty();
	positions.Reserve(particleCount);

	velocities.Empty();
	velocities.Init(FVector::ZeroVector, particleCount);

	densities.Empty();
	densities.Init(0.0f, particleCount);

	instancedMesh->ClearInstances();
	instancedMesh->PreAllocateInstancesMemory(particleCount);

	int particlesPerRow = (int)FMath::Sqrt((float)particleCount);
	int particlesPerCol = (particleCount - 1) / particlesPerRow + 1;
	float spacing = particleSize * 2 + particleSpacing;

	for (int32 i = 0; i < particleCount; ++i) {
		float x = (i % particlesPerRow - particlesPerRow / 2.0f + 0.5f) * spacing;
		float y = (i / particlesPerRow - particlesPerCol / 2.0f + 0.5f) * spacing;
		positions.Emplace(bounds.GetCenter().X + x, bounds.GetCenter().Y, bounds.GetCenter().Z + y);
		instancedMesh->AddInstance(FTransform(FRotator::ZeroRotator, positions[i], FVector(particleSize)));
	}
}

void AFluidParticles::UpdateParticles() {
	// Update particle instance positions
	for (int32 i = 0; i < positions.Num(); i++) {
		instancedMesh->UpdateInstanceTransform(i,
		                                       FTransform(FRotator::ZeroRotator, positions[i], FVector(particleSize)),
		                                       false,
		                                       false,
		                                       true);
	}
	instancedMesh->MarkRenderStateDirty();
}

float AFluidParticles::SmoothingKernel(float dst, float radius) {
	if (dst >= radius) return 0;
	float volume = (PI * FMath::Pow(radius, 4)) / 6;
	return (radius - dst) * (radius - dst) / volume;
}

float AFluidParticles::SmoothingKernelDerivative(float dst, float radius) {
	if (dst >= radius) return 0;

	float scale = 12 / (FMath::Pow(radius, 4) * PI);
	return (dst - radius) * scale;
}

float AFluidParticles::CalculateDensity(FVector position) {
	float density = 0;
	for (FVector p : positions) {
		float dst = (p - position).Length();
		float influence = SmoothingKernel(dst, smoothingRadius);
		density += particleMass * influence;
	}
	return density;
}

float AFluidParticles::CalculatePressure(float density) {
	return (density - targetDensity) * -pressureMultiplier;
}

float AFluidParticles::CalculateSharedPressure(float density1, float density2) {
	float pressure1 = CalculatePressure(density1);
	float pressure2 = CalculatePressure(density2);
	return (pressure1 + pressure2) / 2;
}

FVector AFluidParticles::CalculatePressureForce(int32 idx) {
	FVector position = positions[idx];
	FVector pressureForce = FVector::ZeroVector;
	for (int32 i = 0; i < positions.Num(); i++) {
		if (i == idx) continue;
		FVector diff = positions[i] - position;
		FVector dir = diff.GetSafeNormal();
		if (dir == FVector::ZeroVector)
			dir = GetRandomDirection();
		float slope = SmoothingKernelDerivative(diff.Length(), smoothingRadius);
		float density = densities[i];
		pressureForce += CalculateSharedPressure(density, densities[idx]) * dir * slope * particleMass / density;
	}
	return pressureForce;
}

FVector AFluidParticles::GetRandomDirection() {
	return FVector(FMath::FRandRange(-1.0f, 1.0f),
	               0,
	               FMath::FRandRange(-1.0f, 1.0f)).GetSafeNormal();
}
