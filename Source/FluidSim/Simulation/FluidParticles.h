// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FluidParticles.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(FluidParticles, All, All);

class USimulationBoundsComponent;

UCLASS()
class FLUIDSIM_API AFluidParticles : public AActor {
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings")
	int particleCount = 24;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings")
	float particleSize = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings")
	float particleSpacing = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings")
	float gravity = 800.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Settings")
	float collisionDamping = 0.7f;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Fluid Settings")
	FBox bounds;

	// Sets default values for this actor's properties
	AFluidParticles();

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

public:
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	void UpdateSimulation(float DeltaTime);
	void ResolveBoundaryCollisions(int32 i, const FVector& boundsCenter, const FVector& boundsExtent);

	void CreateParticles();
	void UpdateParticles();

private:
	/// Positions of the particles in local coordinates relative to the actor transform.
	TArray<FVector> positions;
	TArray<FVector> velocities;

public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Fluid Settings")
	TObjectPtr<UInstancedStaticMeshComponent> instancedMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Fluid Settings")
	TObjectPtr<USimulationBoundsComponent> boundsComponent;
};
