// Copyright Epic Games, Inc. All Rights Reserved.

#include "FluidSimGameMode.h"
#include "FluidSimCharacter.h"
#include "UObject/ConstructorHelpers.h"

AFluidSimGameMode::AFluidSimGameMode()
{
	// set default pawn class to our Blueprinted character
	static ConstructorHelpers::FClassFinder<APawn> PlayerPawnBPClass(TEXT("/Game/ThirdPerson/Blueprints/BP_ThirdPersonCharacter"));
	if (PlayerPawnBPClass.Class != NULL)
	{
		DefaultPawnClass = PlayerPawnBPClass.Class;
	}
}
