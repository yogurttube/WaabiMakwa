#include "Makw_OmenTrigger.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Makw_ReputationSubsystem.h"
#include "MakwaCharacter.h"
#include "Camera/CameraModifier_CameraShake.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "Tests/AutomationCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMakw_OmenTriggerTest, "Makwa.Omen.TunnelTrigger",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMakw_OmenTriggerTest::RunTest(const FString& Parameters)
{
	AddExpectedError(TEXT("/Game/DynamicFalling/Animation/RM_Roll_front :"),
		EAutomationExpectedErrorFlags::Contains, -1, false);
	AddExpectedError(TEXT("Only Local Player Controllers can be assigned to widgets."),
		EAutomationExpectedErrorFlags::Contains, -1, false);
	FTestWorldWrapper TestWorld;
	if (!TestWorld.CreateTestWorld(EWorldType::Game) || !TestWorld.BeginPlayInTestWorld())
	{
		TestWorld.ForwardErrorMessages(this);
		return false;
	}

	UWorld* World = TestWorld.GetTestWorld();
	const FVector Outside(600.0f, 0.0f, 0.0f);
	APlayerController* Controller = World->SpawnActor<APlayerController>();
	UClass* PlayerClass = World->GetAuthGameMode()->GetDefaultPawnClassForController(Controller);
	AMakwaCharacter* Player = World->SpawnActor<AMakwaCharacter>(PlayerClass, Outside, FRotator::ZeroRotator);
	AMakw_OmenTrigger* Trigger = World->SpawnActor<AMakw_OmenTrigger>();
	AStaticMeshActor* Rock = World->SpawnActor<AStaticMeshActor>(FVector(0, 0, 200), FRotator::ZeroRotator);
	AStaticMeshActor* TunnelRock = World->SpawnActor<AStaticMeshActor>(FVector(300, 0, 200), FRotator::ZeroRotator);
	if (!TestTrue(TEXT("Test actors and camera spawned"), Player && Controller && Controller->PlayerCameraManager && Trigger && Rock && TunnelRock))
	{
		return false;
	}
	ULocalPlayer* LocalPlayer = NewObject<ULocalPlayer>(GEngine);
	Controller->Player = LocalPlayer;
	LocalPlayer->PlayerController = Controller;
	Controller->Possess(Player);
	Trigger->BlockingRock = Rock;
	Trigger->TunnelBlockingRock = TunnelRock;
	const FVector TunnelEntry(300, 0, 0);
	Trigger->TunnelEntryVolume->SetRelativeLocation(TunnelEntry);
	Trigger->TunnelEntryVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Trigger->RefreshPassageVisibility();
	TestTrue(TEXT("Rock and interaction are hidden before the reveal"), Rock->IsHidden() &&
		!Rock->GetActorEnableCollision() && Trigger->IsHidden() && !Trigger->TriggerVolume->IsCollisionEnabled());
	if (!TestTrue(TEXT("The possessed player is local and alive"), Player->IsLocallyControlled() && Player->Makw_IsAlive()))
	{
		return false;
	}
	Player->GetCharacterMovement()->DisableMovement();
	const UCameraModifier_CameraShake* Shakes = Cast<UCameraModifier_CameraShake>(
		Controller->PlayerCameraManager->FindCameraModifierByClass(UCameraModifier_CameraShake::StaticClass()));
	UMakw_ReputationSubsystem* Reputation = World->GetGameInstance()->GetSubsystem<UMakw_ReputationSubsystem>();
	if (!TestTrue(TEXT("Camera shake modifier and reputation are available"), Shakes && Reputation))
	{
		return false;
	}

	auto CountShakes = [Shakes]()
	{
		TArray<FActiveCameraShakeInfo> Active;
		Shakes->GetActiveCameraShakes(Active);
		return Active.Num();
	};

	Reputation->Makw_RecordChoice(TEXT("TunnelTest.First"), 1);
	Reputation->Makw_RecordChoice(TEXT("TunnelTest.Second"), 1);
	Player->SetActorLocation(FVector::ZeroVector);

	Player->SetActorLocation(Outside);
	Reputation->Makw_RecordChoice(TEXT("TunnelTest.Third"), 1);
	Player->SetActorLocation(FVector::ZeroVector);
	TestEqual(TEXT("Entering at greed three does not trigger a shake"), CountShakes(), 0);
	Player->Makw_RecordSpearDiscovery();
	Player->Makw_ConfirmRestDiscoveries();
	TestFalse(TEXT("Spear cannot be confirmed away from the bonfire"),
		Player->Makw_ConfirmedPassageDiscoveries[static_cast<int32>(EMakw_PassageDiscovery::Spear)]);
	Player->Makw_ReadQuestNote();
	Player->Makw_RecordBeamJournal(0);
	Player->Makw_RecordCrowJournal(true);
	Controller->SetViewTarget(Player);
	Player->Makw_SetJournalResting(true);
	Player->Makw_ConfirmRestDiscoveries();
	TestEqual(TEXT("Rest confirms only the discoveries already made"), Player->Makw_ConfirmedPassageDiscoveries.CountSetBits(), 4);
	Player->Makw_SetJournalResting(false);
	Trigger->Makw_InteractNative(Player);
	TestFalse(TEXT("One missing confirmation keeps the rock in place"), Trigger->bPassageOpened);
	Controller->SetIgnoreLookInput(true);
	Player->Makw_RecordBearJournal();
	TestFalse(TEXT("A new discovery still needs a bonfire rest"), Player->Makw_CanOpenPassage());
	for (int32 Frame = 0; Frame < 4; ++Frame)
	{
		TestWorld.TickTestWorld(0.1f);
	}
	TestFalse(TEXT("Reveal waits for an existing camera lock"), Player->bMakw_RevealPassageAfterMonologue);
	Controller->SetIgnoreLookInput(false);
	for (int32 Frame = 0; Frame < 4; ++Frame)
	{
		TestWorld.TickTestWorld(0.1f);
	}
	TestTrue(TEXT("Fifth discovery starts the cutscene and locks movement"),
		Player->bMakw_RevealPassageAfterMonologue && Controller->IsMoveInputIgnored());
	TestTrue(TEXT("Rock remains hidden during the line"), Rock->IsHidden());
	for (int32 Frame = 0; Frame < 32; ++Frame)
	{
		TestWorld.TickTestWorld(0.1f);
	}
	TestTrue(TEXT("The cutscene restores movement and keeps the rock hidden pending review"),
		Rock->IsHidden() && !Rock->GetActorEnableCollision() && Trigger->IsHidden() && !Controller->IsMoveInputIgnored());
	Player->SetActorLocation(TunnelEntry);
	TestEqual(TEXT("Entering the tunnel before the rock is cleared plays no omen"), CountShakes(), 0);
	TestFalse(TEXT("Early tunnel entry does not consume the effect"), World->GetTimerManager().IsTimerActive(Trigger->EffectTimer));
	TestFalse(TEXT("The passage still requires a bonfire rest"), Player->Makw_CanOpenPassage());
	Player->Makw_SetJournalResting(true);
	Player->Makw_ConfirmRestDiscoveries();
	Player->Makw_SetJournalResting(false);
	TestTrue(TEXT("The completed bonfire review reveals the rock and interaction"),
		!Rock->IsHidden() && Rock->GetActorEnableCollision() && !Trigger->IsHidden());
	Player->SetActorLocation(Outside);
	Player->SetActorLocation(FVector::ZeroVector);
	Trigger->Makw_InteractNative(Player);
	TestTrue(TEXT("Opening hides the linked rock and removes its collision"), Rock->IsHidden() && !Rock->GetActorEnableCollision());
	TestTrue(TEXT("Opening also clears the tunnel rock"), TunnelRock->IsHidden() && !TunnelRock->GetActorEnableCollision());
	TestTrue(TEXT("Opening starts the local dust effect"), World->GetTimerManager().IsTimerActive(Trigger->RockEffectsTimer));
	TestEqual(TEXT("Opening does not start the tunnel omen"), CountShakes(), 0);
	Reputation->Makw_RecordChoice(TEXT("TunnelTest.CancelFirst"), -1);
	Reputation->Makw_RecordChoice(TEXT("TunnelTest.CancelSecond"), -1);
	Player->SetActorLocation(TunnelEntry);
	TestFalse(TEXT("Greed one does not play tunnel effects"), World->GetTimerManager().IsTimerActive(Trigger->EffectTimer));
	Player->SetActorLocation(FVector::ZeroVector);
	Reputation->Makw_RecordChoice(TEXT("TunnelTest.RestoreFirst"), 1);
	Player->SetActorLocation(TunnelEntry);
	TestEqual(TEXT("Entering the cleared tunnel starts a shake at greed two"), CountShakes(), 1);
	TestTrue(TEXT("The tunnel starts falling mesh debris"), Trigger->FallingRocksActor.IsValid());
	TestEqual(TEXT("The trigger leaves greed alone"), Reputation->Makw_GetGreedScore(), 2);
	TestTrue(TEXT("The trigger leaves look input alone"), !Controller->IsLookInputIgnored());

	Player->SetActorLocation(Outside);
	for (int32 Frame = 0; Frame < 44; ++Frame)
	{
		TestWorld.TickTestWorld(0.1f);
	}
	TestEqual(TEXT("The shake ends after the effect duration"), CountShakes(), 0);
	Player->SetActorLocation(TunnelEntry);
	TestEqual(TEXT("The default trigger fires only once"), CountShakes(), 0);
	Player->Makw_ShowMonologue(FText::FromString(TEXT("Test thought")), 0.5f);
	TestTrue(TEXT("An ordinary monologue locks movement"), Controller->IsMoveInputIgnored());
	for (int32 Frame = 0; Frame < 12; ++Frame)
	{
		TestWorld.TickTestWorld(0.1f);
	}
	TestFalse(TEXT("An ordinary monologue releases movement"), Controller->IsMoveInputIgnored());
	return true;
}
#endif
