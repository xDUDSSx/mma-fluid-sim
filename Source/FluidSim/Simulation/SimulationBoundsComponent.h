// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "SimulationBoundsComponent.generated.h"


UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class FLUIDSIM_API USimulationBoundsComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Simulation Bounds")
	bool drawBounds = true;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Simulation Bounds")
	float lineThickness = 3.0f;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Simulation Bounds")
	TObjectPtr<UStaticMeshComponent> editorMesh;	
	
	FBox3f simulationBounds;
	
	// Sets default values for this component's properties
	USimulationBoundsComponent();
	
protected:
	// Called when the game starts
	virtual void BeginPlay() override;
	
	void UpdateBounds();
	void DrawBounds();
	
public:	
	// Called every frame
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
};
