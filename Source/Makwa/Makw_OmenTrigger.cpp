#include "Makw_OmenTrigger.h"
#include "Makwa.h"
#include "Makw_OmenDirector.h"
#include "Makw_ReputationSubsystem.h"
#include "MakwaCharacter.h"
#include "Camera/CameraModifier_CameraShake.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "Shakes/PerlinNoiseCameraShakePattern.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	void DestroyEffects(TArray<TWeakObjectPtr<USceneComponent>>& Effects)
	{
		for (const TWeakObjectPtr<USceneComponent>& Effect : Effects)
		{
			if (USceneComponent* Component = Effect.Get())
			{
				Component->DestroyComponent();
			}
		}
		Effects.Reset();
	}
}

UMakw_OmenTriggerState::UMakw_OmenTriggerState()
{
	static ConstructorHelpers::FObjectFinder<USoundBase> Thud(TEXT("/Game/SFX/Gameplay/SW_Makw_PassageReady"));
	PassageReadySound = Thud.Object;
}

void UMakw_OmenTriggerState::NotifyPassageReady(bool bWasRevealed)
{
	if (!bWasRevealed && IsPassageRevealed())
	{
		OnPassageRevealed.Broadcast();
		UGameplayStatics::PlaySound2D(GetWorld(), PassageReadySound);
	}
}

void UMakw_OmenTriggerState::FinishDiscoveryScene()
{
	const bool bWasRevealed = IsPassageRevealed();
	bDiscoverySceneFinished = true;
	NotifyPassageReady(bWasRevealed);
}

void UMakw_OmenTriggerState::CompleteBonfireReview()
{
	const bool bWasRevealed = IsPassageRevealed();
	bBonfireReviewComplete = true;
	NotifyPassageReady(bWasRevealed);
}

UMakw_CaveTremorShake::UMakw_CaveTremorShake(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	UPerlinNoiseCameraShakePattern* Pattern =
		CreateDefaultSubobject<UPerlinNoiseCameraShakePattern>(TEXT("TremorPattern"));
	Pattern->Duration = 4.0f;
	Pattern->BlendInTime = 0.35f;
	Pattern->BlendOutTime = 0.65f;
	Pattern->X.Amplitude = 2.0f;
	Pattern->Y.Amplitude = 2.0f;
	Pattern->Z.Amplitude = 3.0f;
	Pattern->LocationFrequencyMultiplier = 9.0f;
	Pattern->Pitch.Amplitude = 0.85f;
	Pattern->Yaw.Amplitude = 0.45f;
	Pattern->Roll.Amplitude = 0.7f;
	Pattern->RotationFrequencyMultiplier = 7.0f;
	Pattern->FOV.Amplitude = 0.0f;
	SetRootShakePattern(Pattern);
}

AMakw_OmenTrigger::AMakw_OmenTrigger()
{
	PrimaryActorTick.bCanEverTick = false;
	TriggerVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("TriggerVolume"));
	SetRootComponent(TriggerVolume);
	TriggerVolume->InitBoxExtent(FVector(150.0f, 150.0f, 125.0f));
	TriggerVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	TriggerVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	TriggerVolume->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	TriggerVolume->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	TriggerVolume->SetGenerateOverlapEvents(true);

	TunnelEntryVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("TunnelEntryVolume"));
	TunnelEntryVolume->SetupAttachment(TriggerVolume);
	TunnelEntryVolume->InitBoxExtent(FVector(100.0f, 150.0f, 125.0f));
	TunnelEntryVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	TunnelEntryVolume->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	TunnelEntryVolume->SetGenerateOverlapEvents(true);
	TunnelEntryVolume->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static ConstructorHelpers::FObjectFinder<UParticleSystem> CaveDust(
		TEXT("/Game/VFX/P_Makw_ImpactDust"));
	PassageDust = CaveDust.Object;
	CameraShake = UMakw_CaveTremorShake::StaticClass();
	static ConstructorHelpers::FObjectFinder<USoundBase> CaveRumble(TEXT("/Game/SFX/Gameplay/SW_Makw_CaveRumble"));
	RumbleSound = CaveRumble.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> StonePush(TEXT("/Game/SFX/Gameplay/SW_Makw_StonePush"));
	DislodgeSound = StonePush.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> StonesFalling(TEXT("/Game/SFX/Gameplay/SW_Makw_StonesFalling"));
	TunnelEntrySound = StonesFalling.Object;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> LooseStone(
		TEXT("/Game/Fab/SoulCave/Environment/Meshes/Rocks/SM_Cave_Rock_Small01"));
	FallingRockMesh = LooseStone.Object;
}

void AMakw_OmenTrigger::BeginPlay()
{
	Super::BeginPlay();
	TriggerVolume->OnComponentBeginOverlap.AddUniqueDynamic(this, &AMakw_OmenTrigger::OnPlayerEntered);
	TriggerVolume->OnComponentEndOverlap.AddUniqueDynamic(this, &AMakw_OmenTrigger::OnPlayerExited);
	TunnelEntryVolume->OnComponentBeginOverlap.AddUniqueDynamic(this, &AMakw_OmenTrigger::OnTunnelEntered);
	if (IsValid(TunnelBlockingRock))
	{
		FVector RockCenter;
		FVector RockExtent;
		TunnelBlockingRock->GetActorBounds(false, RockCenter, RockExtent);
		if (!RockExtent.IsNearlyZero())
		{
			TunnelEntryVolume->SetWorldLocation(RockCenter);
			FVector EntryExtent = TunnelEntryVolume->GetUnscaledBoxExtent();
			const double VerticalScale = FMath::Abs(TunnelEntryVolume->GetComponentScale().Z);
			if (VerticalScale > UE_SMALL_NUMBER)
			{
				EntryExtent.Z = FMath::Max(EntryExtent.Z, (RockExtent.Z + 35.0) / VerticalScale);
				TunnelEntryVolume->SetBoxExtent(EntryExtent);
			}
		}
		TunnelEntryVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		UE_LOG(LogMakwa, Verbose, TEXT("%s tunnel entry at %s (extent %s)."), *GetName(),
			*TunnelEntryVolume->GetComponentLocation().ToCompactString(), *TunnelEntryVolume->GetScaledBoxExtent().ToCompactString());
	}
	if (UMakw_OmenTriggerState* State = GetWorld()->GetSubsystem<UMakw_OmenTriggerState>())
	{
		bPassageOpened = State->OpenedPassages.Contains(FName(*GetPathName(GetWorld())));
		State->OnPassageRevealed.AddUObject(this, &AMakw_OmenTrigger::RefreshPassageVisibility);
	}
	RefreshPassageVisibility();
}

void AMakw_OmenTrigger::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UMakw_OmenTriggerState* State = GetWorld()->GetSubsystem<UMakw_OmenTriggerState>())
	{
		State->OnPassageRevealed.RemoveAll(this);
	}
	TriggerVolume->OnComponentBeginOverlap.RemoveDynamic(this, &AMakw_OmenTrigger::OnPlayerEntered);
	TriggerVolume->OnComponentEndOverlap.RemoveDynamic(this, &AMakw_OmenTrigger::OnPlayerExited);
	TunnelEntryVolume->OnComponentBeginOverlap.RemoveDynamic(this, &AMakw_OmenTrigger::OnTunnelEntered);
	TArray<AActor*> Nearby;
	TriggerVolume->GetOverlappingActors(Nearby, AMakwaCharacter::StaticClass());
	for (AActor* Actor : Nearby)
	{
		CastChecked<AMakwaCharacter>(Actor)->Makw_SetNearbyInteractable(this, false);
	}
	StopEffects();
	StopRockEffects();
	Super::EndPlay(EndPlayReason);
}

void AMakw_OmenTrigger::OnTunnelEntered(UPrimitiveComponent*, AActor* OtherActor, UPrimitiveComponent* OtherComponent,
	int32, bool, const FHitResult&)
{
	const AMakwaCharacter* Player = Cast<AMakwaCharacter>(OtherActor);
	if (bPassageOpened && IsValid(TunnelBlockingRock) && TunnelBlockingRock->IsHidden() &&
		!TunnelBlockingRock->GetActorEnableCollision() && IsValid(Player) &&
		OtherComponent == Player->GetCapsuleComponent() && Player->IsLocallyControlled() &&
		Player->Makw_IsAlive() && !Player->Makw_IsSpirit())
	{
		PlayOpeningOmen(Player);
	}
}

void AMakw_OmenTrigger::OnPlayerEntered(UPrimitiveComponent*, AActor* OtherActor,
	UPrimitiveComponent* OtherComponent, int32, bool, const FHitResult&)
{
	if (AMakwaCharacter* Player = Cast<AMakwaCharacter>(OtherActor);
		IsValid(Player) && OtherComponent == Player->GetCapsuleComponent() && bPassageAvailable)
	{
		Player->Makw_SetNearbyInteractable(this, true);
	}
}

void AMakw_OmenTrigger::OnPlayerExited(UPrimitiveComponent*, AActor* OtherActor, UPrimitiveComponent* OtherComponent, int32)
{
	if (AMakwaCharacter* Player = Cast<AMakwaCharacter>(OtherActor);
		IsValid(Player) && OtherComponent == Player->GetCapsuleComponent())
	{
		Player->Makw_SetNearbyInteractable(this, false);
	}
}

void AMakw_OmenTrigger::Makw_InteractNative(AMakwaCharacter* Player)
{
	if (!IsValid(Player) || !Player->IsLocallyControlled() || !Player->Makw_IsAlive() || Player->Makw_IsSpirit() ||
		!bPassageAvailable || !TriggerVolume->IsOverlappingActor(Player))
	{
		return;
	}
	if (!Player->Makw_CanOpenPassage())
	{
		Player->Makw_ForwardHUDMessage(NSLOCTEXT("MakwPassage", "Locked", "It won't budge."), 3.0f);
		return;
	}

	if (!IsValid(BlockingRock) || BlockingRock == this)
	{
		return;
	}

	FVector RockCenter;
	FVector RockExtent;
	BlockingRock->GetActorBounds(false, RockCenter, RockExtent);
	const FVector RockEffectLocation = RockCenter + FVector(0, 0, RockExtent.Z + 20.0f);
	bPassageOpened = true;
	if (UMakw_OmenTriggerState* State = GetWorld()->GetSubsystem<UMakw_OmenTriggerState>())
	{
		State->OpenedPassages.Add(FName(*GetPathName(GetWorld())));
	}
	RefreshPassageVisibility();
	Player->Makw_SetNearbyInteractable(this, false);
	UGameplayStatics::PlaySound2D(this, DislodgeSound);
	SpawnPassageEffects(RockEffectLocation, RockEffects);
	UE_LOG(LogMakwa, Display, TEXT("Passage opened. Rock effects requested at %s."), *RockEffectLocation.ToCompactString());
	GetWorldTimerManager().SetTimer(RockEffectsTimer, this, &AMakw_OmenTrigger::StopRockEffects, 4.0f, false);
}

void AMakw_OmenTrigger::RefreshPassageVisibility()
{
	const UMakw_OmenTriggerState* State = GetWorld()->GetSubsystem<UMakw_OmenTriggerState>();
	const bool bHasRock = IsValid(BlockingRock) && BlockingRock != this;
	bPassageAvailable = bHasRock && !bPassageOpened && State && State->IsPassageRevealed();
	if (bHasRock)
	{
		BlockingRock->SetActorHiddenInGame(!bPassageAvailable);
		BlockingRock->SetActorEnableCollision(bPassageAvailable);
	}
	if (bPassageOpened && IsValid(TunnelBlockingRock) && TunnelBlockingRock != this)
	{
		TunnelBlockingRock->SetActorHiddenInGame(true);
		TunnelBlockingRock->SetActorEnableCollision(false);
	}
	SetActorHiddenInGame(!bPassageAvailable);
	TriggerVolume->SetCollisionEnabled(bPassageAvailable ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
}

void AMakw_OmenTrigger::SpawnPassageEffects(const FVector& Location, TArray<TWeakObjectPtr<USceneComponent>>& Effects)
{
	if (DustEffect)
	{
		Effects.Add(UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, DustEffect, Location,
			FRotator::ZeroRotator, FVector::OneVector, true, true, ENCPoolMethod::None, false));
	}
	else if (PassageDust)
	{
		Effects.Add(UGameplayStatics::SpawnEmitterAtLocation(this, PassageDust, Location,
			FRotator::ZeroRotator, FVector(1.5f)));
	}
	if (DebrisEffect)
	{
		Effects.Add(UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, DebrisEffect, Location,
			FRotator::ZeroRotator, FVector::OneVector, true, true, ENCPoolMethod::None, false));
	}
}

void AMakw_OmenTrigger::StopRockEffects()
{
	GetWorldTimerManager().ClearTimer(RockEffectsTimer);
	DestroyEffects(RockEffects);
}

void AMakw_OmenTrigger::PlayOpeningOmen(const AMakwaCharacter* Player)
{
	UWorld* World = GetWorld();
	const UGameInstance* Instance = GetGameInstance();
	const APlayerController* Controller = Cast<APlayerController>(Player->GetController());
	if (!World || World->bIsTearingDown || !Instance || !IsValid(Controller) ||
		World->GetTimerManager().IsTimerActive(EffectTimer))
	{
		return;
	}

	const UMakw_ReputationSubsystem* Reputation = Instance->GetSubsystem<UMakw_ReputationSubsystem>();
	const int32 FirstBadThreshold = AMakw_OmenDirector::DefaultSubtleGreedThreshold;
	const int32 GreedScore = Reputation ? Reputation->Makw_GetGreedScore() : 0;
	if (GreedScore <= FirstBadThreshold)
	{
		UE_LOG(LogMakwa, Display, TEXT("Cleared tunnel entered at greed %d. Entry omen requires greed above %d."),
			GreedScore, FirstBadThreshold);
		return;
	}
	const bool bSevereOmen = AMakw_OmenDirector::Makw_GetOmenTier(GreedScore, FirstBadThreshold, MinimumGreed) >= 2;

	UMakw_OmenTriggerState* State = World->GetSubsystem<UMakw_OmenTriggerState>();
	const FName TriggerID(*GetPathName(World));
	if (bTriggerOnce && State && State->FiredTriggers.Contains(TriggerID))
	{
		return;
	}
	UGameplayStatics::PlaySound2D(this, TunnelEntrySound);

	const float EffectDuration = FMath::IsFinite(Duration) ? FMath::Max(0.1f, Duration) : 4.0f;
	if (APlayerCameraManager* Camera = Controller->PlayerCameraManager;
		IsValid(Camera) && CameraShake && ShakeIntensity > 0.0f)
	{
		FAddCameraShakeParams Params;
		Params.Scale = ShakeIntensity * (bSevereOmen ? 1.0f : 0.75f);
		Params.DurationOverride = EffectDuration;
		// Keep this shake out of the reuse pool until the trigger releases it.
		Params.Initializer.BindLambda([](UCameraShakeBase*) {});
		TArray<FActiveCameraShakeInfo> ExistingShakes;
		if (GetDefault<UCameraShakeBase>(CameraShake)->bSingleInstance)
		{
			if (const UCameraModifier_CameraShake* Modifier = Cast<UCameraModifier_CameraShake>(
				Camera->FindCameraModifierByClass(UCameraModifier_CameraShake::StaticClass())))
			{
				Modifier->GetActiveCameraShakes(ExistingShakes);
			}
		}
		if (!ExistingShakes.ContainsByPredicate([this](const FActiveCameraShakeInfo& Existing)
			{ return Existing.ShakeInstance && Existing.ShakeInstance->GetClass() == CameraShake; }))
		{
			ActiveCamera = Camera;
			ActiveShake = Camera->StartCameraShake(CameraShake, Params);
		}
	}

	const FVector EffectLocation = Player->GetActorLocation() +
		FVector(0, 0, Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 20.0f);
	if (bSevereOmen && RumbleSound && RumbleVolume > 0.0f)
	{
		UAudioComponent* Audio = NewObject<UAudioComponent>(this);
		Audio->SetWorldLocation(EffectLocation);
		Audio->bAutoActivate = false;
		Audio->SetSound(RumbleSound);
		Audio->SetVolumeMultiplier(RumbleVolume);
		if (RumbleAttenuation)
		{
			Audio->AttenuationSettings = RumbleAttenuation;
		}
		else
		{
			FSoundAttenuationSettings Attenuation;
			Attenuation.bAttenuate = true;
			Attenuation.bSpatialize = true;
			Attenuation.AttenuationShapeExtents = FVector(250.0f, 0.0f, 0.0f);
			Attenuation.FalloffDistance = 1200.0f;
			Audio->bOverrideAttenuation = true;
			Audio->SetAttenuationOverrides(Attenuation);
		}
		Audio->RegisterComponent();
		Audio->Play();
		ActiveRumble = Audio;
	}

	if (DebrisEffect)
	{
		TunnelEffects.Add(UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, DebrisEffect, EffectLocation,
			FRotator::ZeroRotator, FVector::OneVector, true, true, ENCPoolMethod::None, false));
	}
	else
	{
		SpawnFallingRocks(EffectLocation, Player->GetActorForwardVector());
	}
	UE_LOG(LogMakwa, Display, TEXT("Tunnel omen played at greed %d. Shake started: %s. Effect components: %d."),
		GreedScore, ActiveShake.IsValid() ? TEXT("yes") : TEXT("no"), TunnelEffects.Num());

	if (bTriggerOnce && State)
	{
		State->FiredTriggers.Add(TriggerID);
	}
	World->GetTimerManager().SetTimer(EffectTimer, this, &AMakw_OmenTrigger::StopEffects, EffectDuration, false);
}

void AMakw_OmenTrigger::SpawnFallingRocks(const FVector& Location, const FVector& Forward)
{
	if (!FallingRockMesh) { return; }
	FActorSpawnParameters SpawnParameters;
	SpawnParameters.ObjectFlags |= RF_Transient;
	AActor* DebrisActor = GetWorld()->SpawnActor<AActor>(SpawnParameters);
	if (!DebrisActor) { return; }
	FallingRocksActor = DebrisActor;

	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
	const double MeshRadius = FMath::Max(1.0, FallingRockMesh->GetBounds().SphereRadius);
	TArray<FVector> StartPositions;
	for (int32 Index = 0; Index < 7; ++Index)
	{
		UStaticMeshComponent* Rock = NewObject<UStaticMeshComponent>(DebrisActor);
		Rock->SetStaticMesh(FallingRockMesh);
		Rock->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Rock->SetCastShadow(false);
		Rock->RegisterComponent();
		Rock->SetVisibility(true);
		const FVector Start = Location + Forward * FMath::FRandRange(45.0f, 155.0f) +
			Right * FMath::FRandRange(-100.0f, 100.0f) + FVector(0, 0, FMath::FRandRange(95.0f, 165.0f));
		Rock->SetWorldLocation(Start);
		Rock->SetWorldRotation(FRotator(FMath::FRandRange(-90.0f, 90.0f), FMath::FRandRange(-180.0f, 180.0f), 0));
		Rock->SetWorldScale3D(FVector(FMath::FRandRange(6.0f, 15.0f) / MeshRadius));
		TunnelEffects.Add(Rock);
		StartPositions.Add(Start);
	}
	const double StartTime = GetWorld()->GetTimeSeconds();
	GetWorldTimerManager().SetTimer(FallingRocksTimer, FTimerDelegate::CreateWeakLambda(this,
		[this, StartTime, StartPositions = MoveTemp(StartPositions)]
		{
			const double Elapsed = GetWorld()->GetTimeSeconds() - StartTime;
			if (Elapsed >= 0.95)
			{
				DestroyEffects(TunnelEffects);
				if (AActor* Actor = FallingRocksActor.Get()) { Actor->Destroy(); }
				FallingRocksActor.Reset();
				GetWorldTimerManager().ClearTimer(FallingRocksTimer);
				return;
			}
			for (int32 Index = 0; Index < StartPositions.Num(); ++Index)
			{
				if (USceneComponent* Rock = TunnelEffects[Index].Get())
				{
					const double FallTime = FMath::Max(0.0, Elapsed - Index * 0.035);
					Rock->SetWorldLocation(StartPositions[Index] - FVector(0, 0, 490.0 * FallTime * FallTime));
					Rock->SetWorldRotation(FRotator(120.0 * FallTime, Index * 47.0, 190.0 * FallTime));
				}
			}
		}), 1.0f / 30.0f, FTimerManagerTimerParameters{ .bLoop = true, .bMaxOncePerFrame = true });
}

void AMakw_OmenTrigger::StopEffects()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(EffectTimer);
		World->GetTimerManager().ClearTimer(FallingRocksTimer);
	}
	if (APlayerCameraManager* Camera = ActiveCamera.Get())
	{
		if (UCameraShakeBase* Shake = ActiveShake.Get())
		{
			Camera->StopCameraShake(Shake);
		}
	}
	if (UAudioComponent* Audio = ActiveRumble.Get())
	{
		Audio->Stop();
		Audio->DestroyComponent();
	}
	DestroyEffects(TunnelEffects);
	if (AActor* Actor = FallingRocksActor.Get()) { Actor->Destroy(); }
	FallingRocksActor.Reset();
	ActiveShake.Reset();
	ActiveCamera.Reset();
	ActiveRumble.Reset();
}
