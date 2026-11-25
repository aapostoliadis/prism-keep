#include "PrismGameMode.h"

#include "Engine/World.h"
#include "PrismDirector.h"
#include "PrismHUD.h"
#include "PrismPlayerController.h"

APrismGameMode::APrismGameMode()
{
	PlayerControllerClass = APrismPlayerController::StaticClass();
	HUDClass = APrismHUD::StaticClass();
	DefaultPawnClass = nullptr;   // fixed camera, no avatar
}

void APrismGameMode::StartPlay()
{
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Director = GetWorld()->SpawnActor<APrismDirector>(APrismDirector::StaticClass(), FTransform::Identity, P);
	Super::StartPlay();
}
