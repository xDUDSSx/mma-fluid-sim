// Fill out your copyright notice in the Description page of Project Settings.


#include "StaticObstacleComponent.h"

UStaticObstacleComponent::UStaticObstacleComponent()
{
    PrimaryComponentTick.bCanEverTick = true;

    static ConstructorHelpers::FObjectFinder<UStaticMesh> cubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (cubeMesh.Succeeded())
    {
        SetStaticMesh(cubeMesh.Object);
    }
}