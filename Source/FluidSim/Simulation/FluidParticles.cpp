#include "FluidParticles.h"

#include "SimulationBoundsComponent.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "GeometryCollection/GeometryCollectionSimulationTypes.h"

DEFINE_LOG_CATEGORY(FluidParticles);

AFluidParticles::AFluidParticles() {
	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;

	// Create the particle instanced static mesh component
	instancedMesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("InstancedMesh"));
	instancedMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	instancedMesh->SetSimulatePhysics(false);
	RootComponent = instancedMesh;

	// Assign a default sphere mesh (can be overridden in the editor)
	ConstructorHelpers::FObjectFinder<UStaticMesh> particleMesh(TEXT("/Engine/BasicShapes/Sphere"));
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
}

// Called every frame
void AFluidParticles::Tick(float DeltaTime) {
	Super::Tick(DeltaTime);

	// Update bounds
	bounds = boundsComponent->simulationBounds;

	UpdateSimulation(DeltaTime);
	UpdateParticles();
}

void AFluidParticles::UpdateSimulation(float DeltaTime) {
	FVector boundsCenter, boundsExtent;
	bounds.GetCenterAndExtents(boundsCenter, boundsExtent);
	for (int32 i = 0; i < positions.Num(); i++) {
		velocities[i] += FVector::DownVector * gravity * DeltaTime;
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
		velocities[i] *= -1 * collisionDamping;
	}
	if (adist.Y > aExtent.Y) {
		pos.Y = aExtent.Y * FMath::Sign(pos.Y);
		velocities[i] *= -1 * collisionDamping;
	}
	if (adist.Z > aExtent.Z) {
		pos.Z = aExtent.Z * FMath::Sign(pos.Z);
		velocities[i] *= -1 * collisionDamping;
	}
}

void AFluidParticles::CreateParticles() {
	UE_LOG(FluidParticles, Log, TEXT("Initializing %d particles"), particleCount);
	positions.Empty();
	positions.Reserve(particleCount);

	velocities.Empty();
	velocities.Init(FVector::ZeroVector, particleCount);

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
