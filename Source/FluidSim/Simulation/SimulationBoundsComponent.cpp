#include "SimulationBoundsComponent.h"

USimulationBoundsComponent::USimulationBoundsComponent() {
	PrimaryComponentTick.bCanEverTick = true;

	// Editor mesh is the static mesh visible in the editor
	// It disappears in play mode and is replaced with a dynamically updated DebugBox
	editorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BoundsEditorMesh"));
	editorMesh->SetupAttachment(this);
	editorMesh->RegisterComponent();
	editorMesh->bEditableWhenInherited = false;

	// Set cube mesh
	static ConstructorHelpers::FObjectFinder<UStaticMesh> cubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (cubeMesh.Succeeded()) {
		editorMesh->SetStaticMesh(cubeMesh.Object);
		editorMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		editorMesh->SetVisibility(true);
		editorMesh->SetCastShadow(false);
		editorMesh->SetHiddenInGame(true); // Only visible in the editor
	}

	// Use transparent material
	static ConstructorHelpers::FObjectFinder<UMaterial> transparentMaterial(
		TEXT("/Script/Engine.Material'/Game/FluidSim/Transparent.Transparent'"));
	if (transparentMaterial.Succeeded()) {
		editorMesh->SetMaterial(0, transparentMaterial.Object);
	}
}

// Called when the game starts
void USimulationBoundsComponent::BeginPlay() {
	Super::BeginPlay();
}

void USimulationBoundsComponent::UpdateBounds() {
	FVector boundsExtent = GetComponentScale() * 50.0f;
	FVector boundsCenter = GetComponentLocation();

	FTransform ActorTransform = GetComponentTransform();
	FVector WorldLocation = ActorTransform.GetLocation();

	simulationBounds = FBox(boundsCenter - boundsExtent, boundsCenter + boundsExtent);
}

void USimulationBoundsComponent::DrawBounds() {
	if (GetWorld() && drawBounds) {
		DrawDebugBox(GetWorld(), simulationBounds.GetCenter(), simulationBounds.GetExtent(), FColor::Blue, false, -1.0f,
		             0, lineThickness);
	}
}

// Called every frame
void USimulationBoundsComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                               FActorComponentTickFunction* ThisTickFunction) {
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	UpdateBounds();
	DrawBounds();
}
