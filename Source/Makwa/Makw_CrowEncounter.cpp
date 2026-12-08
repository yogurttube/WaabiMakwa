#include "Makw_CrowEncounter.h"
#include "Makw_HUD.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "MakwaCharacter.h"
#include "Makw_ReputationSubsystem.h"
#include "Makw_SurvivalSubsystem.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/BoxComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/InputComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

TSharedRef<SWidget> UMakw_CrowPrompt::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
		WidgetTree->RootWidget = Canvas;
		UTextBlock* Prompt = WidgetTree->ConstructWidget<UTextBlock>();
		Prompt->SetText(NSLOCTEXT("MakwCrow", "FeedPrompt", "Feed the crow?   [E] Feed   [N] Decline"));
		UCanvasPanelSlot* PromptSlot = Canvas->AddChildToCanvas(Prompt);
		PromptSlot->SetAnchors(FAnchors(0.5f, 0.8f));
		PromptSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		PromptSlot->SetPosition(FVector2D::ZeroVector);
		PromptSlot->SetAutoSize(true);

		// Reuse the live HUD typeface instead of relying on an asset path.
		bool bMatchedHudFont = false;
		if (APlayerController* PC = GetOwningPlayer())
		{
			TArray<UUserWidget*> HudWidgets;
			UWidgetBlueprintLibrary::GetAllWidgetsOfClass(PC, HudWidgets, UMakw_HUD::StaticClass(), true);
			for (UUserWidget* HudWidget : HudWidgets)
			{
				if (!IsValid(HudWidget) || HudWidget->GetOwningPlayer() != PC)
				{
					continue;
				}
				const UTextBlock* HudText = Cast<UTextBlock>(HudWidget->GetWidgetFromName(FName(TEXT("Makw_FoodCount"))));
				if (!IsValid(HudText))
				{
					continue;
				}
				FSlateFontInfo HudFontInfo = HudText->GetFont();
				HudFontInfo.Size = Prompt->GetFont().Size;
				Prompt->SetFont(HudFontInfo);
				Prompt->SetShadowColorAndOpacity(HudText->GetShadowColorAndOpacity());
				Prompt->SetShadowOffset(HudText->GetShadowOffset());
				bMatchedHudFont = true;
				UE_LOG(LogTemp, Display, TEXT("Makw Crow: copied HUD font from %s (typeface %s)."),
					*GetNameSafe(HudText), *HudFontInfo.TypefaceFontName.ToString());
				break;
			}
		}
		if (!bMatchedHudFont)
		{
			UE_LOG(LogTemp, Warning, TEXT("Makw Crow: could not find owning player's HUD font; using fallback."));
		}

		// Match the HUD's sRGB fill and enforce a black outline independently of HUD lookup.
		FSlateFontInfo PromptFont = Prompt->GetFont();
		PromptFont.OutlineSettings.OutlineSize = 1;
		PromptFont.OutlineSettings.OutlineColor = FLinearColor::Black;
		Prompt->SetFont(PromptFont);
		Prompt->SetColorAndOpacity(FSlateColor(FLinearColor::FromSRGBColor(FColor(0xA8, 0xA4, 0x98, 0xFF))));
	}
	return Super::RebuildWidget();
}

AMakw_CrowCorpse::AMakw_CrowCorpse()
{
	PrimaryActorTick.bCanEverTick = false;
	Makw_Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Makw_Mesh"));
	SetRootComponent(Makw_Mesh);
	Makw_Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> MeshAsset(
		TEXT("/Game/AnimalVarietyPack/Crow/Meshes/SK_Crow.SK_Crow"));
	if (MeshAsset.Succeeded())
	{
		Makw_Mesh->SetSkeletalMesh(MeshAsset.Object.Get());
	}
	static ConstructorHelpers::FObjectFinder<UAnimSequence> GroundedAsset(
		TEXT("/Game/AnimalVarietyPack/Crow/Animations/ANIM_Crow_DeathGrounded.ANIM_Crow_DeathGrounded"));
	if (GroundedAsset.Succeeded())
	{
		Makw_GroundedAnimation = GroundedAsset.Object.Get();
	}
	static ConstructorHelpers::FObjectFinder<UAnimSequence> ImpactAsset(
		TEXT("/Game/AnimalVarietyPack/Crow/Animations/ANIM_Crow_DeathHitTheGround.ANIM_Crow_DeathHitTheGround"));
	if (ImpactAsset.Succeeded())
	{
		Makw_ImpactAnimation = ImpactAsset.Object.Get();
	}
}

void AMakw_CrowCorpse::BeginPlay()
{
	Super::BeginPlay();
	Makw_FreezePose();
}

float AMakw_CrowCorpse::Makw_PlayImpact()
{
	if (Makw_ImpactAnimation)
	{
		Makw_Mesh->PlayAnimation(Makw_ImpactAnimation, false);
		Makw_Mesh->SetPlayRate(1.0f);
		GetWorldTimerManager().SetTimer(Makw_PoseTimer, this, &AMakw_CrowCorpse::Makw_FreezePose,
			FMath::Max(0.01f, Makw_ImpactAnimation->GetPlayLength()), false);
		return Makw_ImpactAnimation->GetPlayLength();
	}
	return 0.0f;
}

void AMakw_CrowCorpse::Makw_FreezePose()
{
	if (Makw_GroundedAnimation)
	{
		Makw_Mesh->PlayAnimation(Makw_GroundedAnimation, false);
		Makw_Mesh->SetPosition(Makw_GroundedAnimation->GetPlayLength(), false);
		Makw_Mesh->SetPlayRate(0.0f);
	}
}

bool AMakw_DeadCrow::Makw_HasCorpseClass() const
{
	return Makw_CorpseClass && !Makw_CorpseClass->HasAnyClassFlags(CLASS_Abstract);
}

AMakw_DeadCrow::AMakw_DeadCrow()
{
	PrimaryActorTick.bCanEverTick = false;
	Makw_Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Makw_Collision"));
	SetRootComponent(Makw_Collision);
	Makw_Collision->InitSphereRadius(10.0f);
	Makw_Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Makw_Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Makw_Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Makw_Collision->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Makw_Collision->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	Makw_Collision->SetGenerateOverlapEvents(false);

	Makw_Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Makw_Mesh"));
	Makw_Mesh->SetupAttachment(Makw_Collision);
	Makw_Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> MeshAsset(
		TEXT("/Game/AnimalVarietyPack/Crow/Meshes/SK_Crow.SK_Crow"));
	if (MeshAsset.Succeeded())
	{
		Makw_Mesh->SetSkeletalMesh(MeshAsset.Object.Get());
	}
	static ConstructorHelpers::FObjectFinder<UAnimSequence> FallingAsset(
		TEXT("/Game/AnimalVarietyPack/Crow/Animations/ANIM_Crow_Falling.ANIM_Crow_Falling"));
	if (FallingAsset.Succeeded())
	{
		Makw_FallingAnimation = FallingAsset.Object.Get();
	}
	static ConstructorHelpers::FObjectFinder<UAnimSequence> DeathAsset(
		TEXT("/Game/AnimalVarietyPack/Crow/Animations/ANIM_Crow_DeathHitTheGround.ANIM_Crow_DeathHitTheGround"));
	if (DeathAsset.Succeeded())
	{
		Makw_DeathAnimation = DeathAsset.Object.Get();
	}
	Makw_CorpseClass = AMakw_CrowCorpse::StaticClass();

	Makw_FallMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Makw_FallMovement"));
	Makw_FallMovement->SetUpdatedComponent(Makw_Collision);
	Makw_FallMovement->bAutoActivate = false;
	Makw_FallMovement->Velocity = FVector(0.0f, 0.0f, -50.0f);
	Makw_FallMovement->bRotationFollowsVelocity = false;
	Makw_FallMovement->bInitialVelocityInLocalSpace = false;
	Makw_FallMovement->bShouldBounce = false;
	Makw_FallMovement->ProjectileGravityScale = 1.0f;
}

void AMakw_DeadCrow::BeginPlay()
{
	Super::BeginPlay();
	Makw_FallMovement->Deactivate();
	Makw_FallMovement->SetComponentTickEnabled(false);
	Makw_Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (Makw_FallingAnimation)
	{
		Makw_Mesh->PlayAnimation(Makw_FallingAnimation, true);
	}
}

float AMakw_DeadCrow::Makw_StartFall(const FVector& LandingPoint)
{
	Makw_FallStart = GetActorLocation();
	Makw_FallEnd = LandingPoint;
	Makw_FallStartTime = GetWorld()->GetTimeSeconds();
	const float Height = static_cast<float>(Makw_FallStart.Z - Makw_FallEnd.Z);
	Makw_FallDuration = FMath::Max(0.25f, FMath::Sqrt(2.0f * FMath::Max(Height, 0.0f) / 980.0f));
	// Follow the authored cinematic path rather than the cave's simplified collision.
	GetWorldTimerManager().SetTimer(Makw_FallTimer, this, &AMakw_DeadCrow::Makw_AdvanceFall, 0.016f,
		FTimerManagerTimerParameters{ .bLoop = true, .bMaxOncePerFrame = true });
	return Makw_FallDuration;
}

void AMakw_DeadCrow::Makw_AdvanceFall()
{
	const float Elapsed = static_cast<float>(GetWorld()->GetTimeSeconds() - Makw_FallStartTime);
	const float Alpha = FMath::Clamp(Elapsed / Makw_FallDuration, 0.0f, 1.0f);
	SetActorLocation(FMath::Lerp(Makw_FallStart, Makw_FallEnd, Alpha * Alpha), false);
	if (Alpha >= 1.0f)
	{
		GetWorldTimerManager().ClearTimer(Makw_FallTimer);
		Makw_OnImpact(Makw_FallEnd);
	}
}

void AMakw_DeadCrow::Makw_OnImpact(const FVector& ImpactPoint)
{
	if (bMakw_Impacted)
	{
		return;
	}
	bMakw_Impacted = true;
	Makw_Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (Makw_ImpactSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Makw_ImpactSound, ImpactPoint);
	}

	FActorSpawnParameters Params;
	Params.OverrideLevel = GetLevel();
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FTransform CorpseTransform(FRotator(0.0f, GetActorRotation().Yaw, 0.0f), ImpactPoint);
	AMakw_CrowCorpse* Corpse = Makw_HasCorpseClass() && GetWorld()
		? GetWorld()->SpawnActor<AMakw_CrowCorpse>(Makw_CorpseClass, CorpseTransform, Params) : nullptr;
	if (IsValid(Corpse))
	{
		const float AnimationDuration = Corpse->Makw_PlayImpact();
		Makw_OnLanded.Broadcast(ImpactPoint, AnimationDuration);
		Destroy();
		return;
	}

	// Keep a visible body if spawning fails.
	UE_LOG(LogTemp, Warning, TEXT("Crow corpse spawn failed for %s."), *GetName());
	if (Makw_DeathAnimation)
	{
		Makw_Mesh->PlayAnimation(Makw_DeathAnimation, false);
	}
	Makw_OnLanded.Broadcast(ImpactPoint, Makw_DeathAnimation ? Makw_DeathAnimation->GetPlayLength() : 0.0f);
}

AMakw_CrowEncounter::AMakw_CrowEncounter()
{
	PrimaryActorTick.bCanEverTick = false;
	Makw_Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Makw_Mesh"));
	SetRootComponent(Makw_Mesh);
	Makw_Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> MeshAsset(
		TEXT("/Game/AnimalVarietyPack/Crow/Meshes/SK_Crow.SK_Crow"));
	if (MeshAsset.Succeeded())
	{
		Makw_Mesh->SetSkeletalMesh(MeshAsset.Object.Get());
	}
	static ConstructorHelpers::FObjectFinder<UAnimSequence> IdleAsset(
		TEXT("/Game/AnimalVarietyPack/Crow/Animations/ANIM_Crow_IdleLookAround.ANIM_Crow_IdleLookAround"));
	if (IdleAsset.Succeeded())
	{
		Makw_IdleAnimation = IdleAsset.Object.Get();
	}
	static ConstructorHelpers::FObjectFinder<UAnimSequence> EatAsset(
		TEXT("/Game/AnimalVarietyPack/Crow/Animations/ANIM_Crow_EatSomething.ANIM_Crow_EatSomething"));
	if (EatAsset.Succeeded())
	{
		Makw_EatAnimation = EatAsset.Object.Get();
	}
	Makw_DeadCrowClass = AMakw_DeadCrow::StaticClass();

	Makw_InteractionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("Makw_InteractionBox"));
	Makw_InteractionBox->SetupAttachment(Makw_Mesh);
	Makw_InteractionBox->InitBoxExtent(FVector(100.0f));
	Makw_InteractionBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Makw_InteractionBox->SetCollisionObjectType(ECC_WorldDynamic);
	Makw_InteractionBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	Makw_InteractionBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Makw_InteractionBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Makw_InteractionBox->SetGenerateOverlapEvents(true);
}

void AMakw_CrowEncounter::BeginPlay()
{
	Super::BeginPlay();
	Makw_PlayIdle();

	UGameInstance* Instance = GetGameInstance();
	UMakw_ReputationSubsystem* Reputation = Instance ? Instance->GetSubsystem<UMakw_ReputationSubsystem>() : nullptr;
	if (!Reputation || Makw_ChoiceID.IsNone())
	{
		SetActorEnableCollision(false);
		UE_LOG(LogTemp, Warning, TEXT("Crow encounter %s has no valid choice ID or reputation subsystem."), *GetName());
		return;
	}

	const TMap<FName, int32> Choices = Reputation->Makw_GetChoices();
	if (const int32* Choice = Choices.Find(Makw_ChoiceID))
	{
		if (*Choice != -1)
		{
			Makw_ReplaceOriginal();
		}
		Makw_ResolveVisuals(*Choice == -1);
		return;
	}

	Makw_InteractionBox->OnComponentBeginOverlap.AddUniqueDynamic(this, &AMakw_CrowEncounter::Makw_OnBeginOverlap);
	Makw_InteractionBox->OnComponentEndOverlap.AddUniqueDynamic(this, &AMakw_CrowEncounter::Makw_OnEndOverlap);
	TArray<AActor*> Actors;
	Makw_InteractionBox->GetOverlappingActors(Actors, AMakwaCharacter::StaticClass());
	for (AActor* Actor : Actors)
	{
		Makw_ShowPrompt(Cast<AMakwaCharacter>(Actor));
	}
}

void AMakw_CrowEncounter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(Makw_AnimationTimer);
	Makw_RestoreControl();
	Makw_ClosePrompt();
	Super::EndPlay(EndPlayReason);
}

bool AMakw_CrowEncounter::Makw_CanChoose() const
{
	const AMakwaCharacter* Character = Makw_ActiveCharacter.Get();
	const APlayerController* PC = Makw_ActiveController.Get();
	return !bMakw_Resolved && IsValid(Character) && Character->Makw_IsAlive() && IsValid(PC) &&
		PC->GetPawn() == Character && !PC->IsLookInputIgnored() && !PC->IsMoveInputIgnored() &&
		GetActorEnableCollision() && Makw_InteractionBox->IsOverlappingActor(Character);
}

void AMakw_CrowEncounter::Makw_ShowPrompt(AMakwaCharacter* Character)
{
	if (bMakw_Resolved || Makw_ActiveCharacter.IsValid() || !IsValid(Character) || !Character->Makw_IsAlive())
	{
		return;
	}
	APlayerController* PC = Cast<APlayerController>(Character->GetController());
	if (!IsValid(PC) || !PC->IsLocalController() || PC->IsMoveInputIgnored() || PC->IsLookInputIgnored())
	{
		return;
	}
	Makw_Prompt = CreateWidget<UMakw_CrowPrompt>(PC, UMakw_CrowPrompt::StaticClass());
	if (!IsValid(Makw_Prompt) || !Makw_Prompt->AddToPlayerScreen(20))
	{
		Makw_Prompt = nullptr;
		return;
	}
	Makw_Prompt->SetVisibility(ESlateVisibility::HitTestInvisible);
	Makw_ActiveCharacter = Character;
	Makw_ActiveController = PC;
	EnableInput(PC);
	if (!InputComponent)
	{
		Makw_ClosePrompt();
		return;
	}
	if (!bMakw_InputBound)
	{
		InputComponent->BindKey(EKeys::E, IE_Pressed, this, &AMakw_CrowEncounter::Makw_Feed).bConsumeInput = true;
		InputComponent->BindKey(EKeys::N, IE_Pressed, this, &AMakw_CrowEncounter::Makw_Decline).bConsumeInput = true;
		bMakw_InputBound = true;
	}
}

void AMakw_CrowEncounter::Makw_ClosePrompt()
{
	if (APlayerController* PC = Makw_ActiveController.Get())
	{
		DisableInput(PC);
	}
	if (IsValid(Makw_Prompt))
	{
		Makw_Prompt->RemoveFromParent();
		Makw_Prompt = nullptr;
	}
	Makw_ActiveCharacter.Reset();
	Makw_ActiveController.Reset();
}

void AMakw_CrowEncounter::Makw_InteractNative(AMakwaCharacter* Interactor)
{
	if (Interactor == Makw_ActiveCharacter.Get())
	{
		Makw_Feed();
	}
}

void AMakw_CrowEncounter::Makw_Feed()
{
	if (AMakwaCharacter* Character = Makw_ActiveCharacter.Get())
	{
		if (!Character->Makw_IsAlive())
		{
			Makw_ClosePrompt();
			Character->Makw_TryInteract();
			return;
		}
	}
	if (!Makw_CanChoose())
	{
		return;
	}
	AMakwaCharacter* Interactor = Makw_ActiveCharacter.Get();
	UGameInstance* Instance = GetGameInstance();
	UMakw_SurvivalSubsystem* Survival = Instance ? Instance->GetSubsystem<UMakw_SurvivalSubsystem>() : nullptr;
	if (!Survival)
	{
		return;
	}

	FText Message;
	if (Survival->Makw_FeedAnimal(Makw_ChoiceID, Message))
	{
		if (IsValid(Interactor)) { Interactor->Makw_RecordCrowJournal(true); }
		Makw_ResolveVisuals(true);
		if (Makw_EatAnimation)
		{
			Makw_Mesh->PlayAnimation(Makw_EatAnimation, false);
			GetWorldTimerManager().SetTimer(Makw_AnimationTimer, this, &AMakw_CrowEncounter::Makw_PlayIdle,
				FMath::Max(0.01f, Makw_EatAnimation->GetPlayLength()), false);
		}
	}
	if (IsValid(Interactor) && !Message.IsEmpty())
	{
		Interactor->Makw_ForwardHUDMessage(Message, 3.0f);
	}
}

void AMakw_CrowEncounter::Makw_Decline()
{
	if (!Makw_CanChoose())
	{
		return;
	}
	UGameInstance* Instance = GetGameInstance();
	UMakw_ReputationSubsystem* Reputation = Instance ? Instance->GetSubsystem<UMakw_ReputationSubsystem>() : nullptr;
	if (!Reputation || Reputation->Makw_HasResolvedChoice(Makw_ChoiceID))
	{
		return;
	}
	AMakwaCharacter* Character = Makw_ActiveCharacter.Get();
	APlayerController* PC = Makw_ActiveController.Get();
	UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	const AMakw_DeadCrow* FallingDefaults = Makw_DeadCrowClass.GetDefaultObject();
	if (!IsValid(Makw_DropPoint) || !IsValid(Makw_LandingPoint) || !IsValid(Makw_DeathCamera) ||
		!IsValid(FallingDefaults) ||
		!FallingDefaults->Makw_HasCorpseClass() || !GetWorld() || !Movement)
	{
		UE_LOG(LogTemp, Warning, TEXT("Crow encounter %s is missing its drop point, landing point, camera, falling class or corpse class."), *GetName());
		Character->Makw_ForwardHUDMessage(NSLOCTEXT("MakwCrow", "MissingSetup", "Crow encounter is not configured."), 3.0f);
		return;
	}

	const FVector LandingPoint = Makw_LandingPoint->GetActorLocation();
	if (LandingPoint.Z >= Makw_DropPoint->GetActorLocation().Z)
	{
		Character->Makw_ForwardHUDMessage(NSLOCTEXT("MakwCrow", "InvalidLanding", "Crow landing point must be below the drop point."), 3.0f);
		return;
	}

	FActorSpawnParameters Params;
	Params.OverrideLevel = GetLevel();
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AMakw_DeadCrow* FallingCrow = GetWorld()->SpawnActor<AMakw_DeadCrow>(Makw_DeadCrowClass,
		Makw_DropPoint->GetActorTransform(), Params);
	if (!IsValid(FallingCrow))
	{
		UE_LOG(LogTemp, Warning, TEXT("Crow encounter %s could not spawn the falling crow."), *GetName());
		return;
	}

	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACameraActor* Camera = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(),
		Makw_DeathCamera->GetActorTransform(), Params);
	if (!IsValid(Camera))
	{
		FallingCrow->Destroy();
		return;
	}
	Camera->GetCameraComponent()->SetFieldOfView(Makw_DeathCamera->GetCameraComponent()->FieldOfView);
	Camera->GetCameraComponent()->bConstrainAspectRatio = false;

	// Decline is neutral until the reputation rules for neglect are decided.
	if (!Reputation->Makw_RecordChoice(Makw_ChoiceID, 0))
	{
		FallingCrow->Destroy();
		Camera->Destroy();
		return;
	}

	bMakw_Resolved = true;
	bMakw_CinematicActive = true;
	bMakw_CrowLanded = false;
	Makw_RuntimeCamera = Camera;
	Makw_FallingCrow = FallingCrow;
	Makw_PreviousViewTarget = PC->GetViewTarget();
	Makw_PreviousMovementMode = static_cast<uint8>(Movement->MovementMode);
	Makw_PreviousCustomMode = Movement->CustomMovementMode;
	FallingCrow->Makw_OnLanded.AddUObject(this, &AMakw_CrowEncounter::Makw_OnCrowLanded);

	// Keep the input binding active so E and N cannot reach other interactions during the cut.
	if (IsValid(Makw_Prompt))
	{
		Makw_Prompt->RemoveFromParent();
		Makw_Prompt = nullptr;
	}
	SetActorEnableCollision(false);
	PC->SetIgnoreMoveInput(true);
	PC->SetIgnoreLookInput(true);
	Character->StopJumping();
	Movement->StopMovementImmediately();
	Movement->DisableMovement();
	Makw_DeathFocus = FallingCrow->GetActorLocation();
	Makw_TrackFallingCrow();
	PC->SetViewTargetWithBlend(Camera, 0.0f);
	GetWorldTimerManager().SetTimer(Makw_CameraTimer, this, &AMakw_CrowEncounter::Makw_TrackFallingCrow, 0.016f,
		FTimerManagerTimerParameters{ .bLoop = true, .bMaxOncePerFrame = true });
	const float FallDuration = FallingCrow->Makw_StartFall(LandingPoint);
	GetWorldTimerManager().SetTimer(Makw_SequenceTimer, this, &AMakw_CrowEncounter::Makw_FinishDeathSequence,
		FMath::Max(FallDuration + 1.0f, Makw_FallTimeout), false);
}

void AMakw_CrowEncounter::Makw_TrackFallingCrow()
{
	if (const AMakw_DeadCrow* FallingCrow = Makw_FallingCrow.Get())
	{
		Makw_DeathFocus = FallingCrow->GetActorLocation();
	}
	if (ACameraActor* Camera = Makw_RuntimeCamera.Get())
	{
		const FVector Direction = Makw_DeathFocus - Camera->GetActorLocation();
		if (!Direction.IsNearlyZero())
		{
			Camera->SetActorRotation(Direction.Rotation());
		}
	}
}

void AMakw_CrowEncounter::Makw_OnCrowLanded(const FVector& ImpactPoint, float AnimationDuration)
{
	if (!bMakw_CinematicActive)
	{
		return;
	}
	bMakw_CrowLanded = true;
	if (AMakwaCharacter* Character = Makw_ActiveCharacter.Get())
	{
		Character->Makw_RecordCrowJournal(false);
	}
	Makw_FallingCrow.Reset();
	Makw_DeathFocus = ImpactPoint;
	Makw_TrackFallingCrow();
	GetWorldTimerManager().ClearTimer(Makw_CameraTimer);
	GetWorldTimerManager().SetTimer(Makw_SequenceTimer, this, &AMakw_CrowEncounter::Makw_FinishDeathSequence,
		FMath::Max(FMath::Max(0.1f, Makw_ImpactHold), AnimationDuration), false);
}

void AMakw_CrowEncounter::Makw_FinishDeathSequence()
{
	if (!bMakw_CinematicActive)
	{
		return;
	}
	if (AMakw_DeadCrow* FallingCrow = Makw_FallingCrow.Get())
	{
		// A missed floor must not leave the player locked in the cinematic.
		FallingCrow->Destroy();
		UE_LOG(LogTemp, Warning, TEXT("Crow drop timed out for %s. Check floor collision."), *GetName());
	}
	// ClosePrompt clears the character reference, so capture it before cleanup.
	TWeakObjectPtr<AMakwaCharacter> CharacterRef = Makw_ActiveCharacter;
	const bool bWitnessedDeath = bMakw_CrowLanded;
	bMakw_CrowLanded = false;
	Makw_ReplaceOriginal();
	Makw_RestoreControl();
	Makw_ClosePrompt();

	AMakwaCharacter* Character = CharacterRef.Get();
	if (!bWitnessedDeath || !IsValid(Character) || !Character->IsLocallyControlled())
	{
		return;
	}

	// Reuse the bear's one-time discovery queue, with an encounter-specific key.
	const FName DiscoveryID(*(FString(TEXT("CrowDeath.")) + Makw_ChoiceID.ToString()));
	Character->Makw_RecordReflection(DiscoveryID, Makw_DeathBonfireThought);

	if (!Makw_DeathThought.IsEmpty())
	{
		// Give the player camera a moment to update its cached FOV after the cut.
		// Bind weakly to the character, so travel/destruction cannot leave a dangling callback.
		FTimerHandle ThoughtTimer;
		const FText Thought = Makw_DeathThought;
		const float Duration = Makw_DeathThoughtDuration;
		GetWorldTimerManager().SetTimer(ThoughtTimer,
			FTimerDelegate::CreateWeakLambda(Character, [CharacterRef, Thought, Duration]()
			{
				if (AMakwaCharacter* Player = CharacterRef.Get())
				{
					if (Player->IsLocallyControlled())
					{
						Player->Makw_ShowMonologue(Thought, Duration);
					}
				}
			}), 0.1f, false);
	}
}

void AMakw_CrowEncounter::Makw_RestoreControl()
{
	GetWorldTimerManager().ClearTimer(Makw_CameraTimer);
	GetWorldTimerManager().ClearTimer(Makw_SequenceTimer);
	if (!bMakw_CinematicActive)
	{
		return;
	}
	bMakw_CinematicActive = false;
	if (AMakw_DeadCrow* FallingCrow = Makw_FallingCrow.Get())
	{
		FallingCrow->Makw_OnLanded.RemoveAll(this);
		FallingCrow->Destroy();
	}
	if (AMakwaCharacter* Character = Makw_ActiveCharacter.Get())
	{
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			if (Movement->MovementMode == MOVE_None)
			{
				Movement->SetMovementMode(static_cast<EMovementMode>(Makw_PreviousMovementMode), Makw_PreviousCustomMode);
			}
		}
	}
	if (APlayerController* PC = Makw_ActiveController.Get())
	{
		if (PC->GetViewTarget() == Makw_RuntimeCamera.Get())
		{
			AActor* Previous = Makw_PreviousViewTarget.Get();
			if (!IsValid(Previous))
			{
				Previous = PC->GetPawn();
			}
			if (IsValid(Previous))
			{
				PC->SetViewTargetWithBlend(Previous, 0.0f);
			}
		}
		PC->SetIgnoreMoveInput(false);
		PC->SetIgnoreLookInput(false);
	}
	if (ACameraActor* Camera = Makw_RuntimeCamera.Get())
	{
		Camera->Destroy();
	}
	Makw_RuntimeCamera.Reset();
	Makw_PreviousViewTarget.Reset();
	Makw_FallingCrow.Reset();
}

void AMakw_CrowEncounter::Makw_ReplaceOriginal()
{
	const AMakw_DeadCrow* Defaults = Makw_DeadCrowClass.GetDefaultObject();
	if (!IsValid(Defaults) || !Defaults->Makw_HasCorpseClass() || !GetWorld())
	{
		UE_LOG(LogTemp, Warning, TEXT("Original crow corpse class missing for %s."), *GetName());
		return;
	}
	FActorSpawnParameters Params;
	Params.OverrideLevel = GetLevel();
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (IsValid(GetWorld()->SpawnActor<AMakw_CrowCorpse>(Defaults->Makw_GetCorpseClass(), GetActorTransform(), Params)))
	{
		SetActorHiddenInGame(true);
	}
}

void AMakw_CrowEncounter::Makw_PlayIdle()
{
	if (Makw_IdleAnimation && !IsHidden())
	{
		Makw_Mesh->PlayAnimation(Makw_IdleAnimation, true);
	}
}

void AMakw_CrowEncounter::Makw_ResolveVisuals(bool bFed)
{
	bMakw_Resolved = true;
	Makw_ClosePrompt();
	SetActorEnableCollision(false);
	SetActorHiddenInGame(!bFed);
}

void AMakw_CrowEncounter::Makw_OnBeginOverlap(UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex,
	bool bFromSweep, const FHitResult& SweepResult)
{
	Makw_ShowPrompt(Cast<AMakwaCharacter>(OtherActor));
}

void AMakw_CrowEncounter::Makw_OnEndOverlap(UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	AMakwaCharacter* Character = Makw_ActiveCharacter.Get();
	if (!bMakw_CinematicActive && IsValid(Character) && Character == OtherActor && !Makw_InteractionBox->IsOverlappingActor(Character))
	{
		Makw_ClosePrompt();
	}
}
