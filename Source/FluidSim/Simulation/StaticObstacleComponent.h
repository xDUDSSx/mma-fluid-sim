// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "StaticObstacleComponent.generated.h"

/**
 * Wrapper class to specifically distringuish UstaticMeshComponent as an obstacle to be recognized in simulation class
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class FLUIDSIM_API UStaticObstacleComponent : public UStaticMeshComponent
{
	GENERATED_BODY()
public:
	UStaticObstacleComponent();
};
