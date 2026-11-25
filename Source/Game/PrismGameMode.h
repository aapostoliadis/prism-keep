#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "PrismGameMode.generated.h"

class APrismDirector;

// Builds the whole level from code: spawns the director, which spawns everything else.
UCLASS()
class APrismGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	APrismGameMode();
	virtual void StartPlay() override;

	UPROPERTY()
	TObjectPtr<APrismDirector> Director;
};
