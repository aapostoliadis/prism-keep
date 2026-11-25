#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "PrismPlayerController.generated.h"

class APrismDirector;

// Reads the mouse and keyboard and hands them to the director.
UCLASS()
class APrismPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	APrismPlayerController();
	virtual void BeginPlay() override;
	virtual void PlayerTick(float DeltaTime) override;

private:
	APrismDirector* FindDirector();
	TWeakObjectPtr<APrismDirector> Cached;
};
