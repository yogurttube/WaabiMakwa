#include "Makw_DeathComponent.h"
#include "Makw_DeathOverlay.h"
#include "Makw_PlayerCorpse.h"
#include "Makw_SurvivalSubsystem.h"
#include "MakwaCharacter.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/EngineTypes.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Blueprint/UserWidget.h"
#include "CollisionQueryParams.h"

UMakw_DeathComponent::UMakw_DeathComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

AMakwaCharacter* UMakw_DeathComponent::Player() const
{
    return Cast<AMakwaCharacter>(GetOwner());
}

void UMakw_DeathComponent::BeginPlay()
{
    Super::BeginPlay();
    if (AMakwaCharacter* P = Player())
    {
        InitialCheckpoint = P->GetActorTransform();
        Checkpoint = InitialCheckpoint;
        bHasCheckpoint = true;
    }
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().SetTimer(PassiveRegenTimer, this,
            &UMakw_DeathComponent::UpdatePassiveRegen, 1.0f, true);
    }
}

void UMakw_DeathComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    ReleaseInputLock();
    RemoveOverlay();
    if (IsValid(Corpse) && Reason == EEndPlayReason::Destroyed) { Corpse->Destroy(); }
    Corpse = nullptr;
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(PassiveRegenTimer);
    }
    Super::EndPlay(Reason);
}

void UMakw_DeathComponent::UpdatePassiveRegen()
{
    if (State != EMakw_LifeState::Alive || Health <= 0.0f || Health >= 100.0f ||
        !FMath::IsFinite(PassiveRegenPerSecond) || PassiveRegenPerSecond <= 0.0f)
    {
        return;
    }
    AMakwaCharacter* P = Player();
    if (!IsValid(P) || !P->IsLocallyControlled()) { return; }
    UGameInstance* Instance = P->GetGameInstance();
    const UMakw_SurvivalSubsystem* Survival = Instance
        ? Instance->GetSubsystem<UMakw_SurvivalSubsystem>() : nullptr;
    if (IsValid(Survival) && Survival->Makw_GetSatiety() > 70.0f &&
        Survival->Makw_GetHydration() > 70.0f)
    {
        Makw_Heal(PassiveRegenPerSecond);
    }
}

void UMakw_DeathComponent::NotifyHealth()
{
    if (AMakwaCharacter* P = Player()) { P->Makw_OnHealthChanged.Broadcast(Health); }
}

void UMakw_DeathComponent::Makw_ApplyDamage(float Amount)
{
    AMakwaCharacter* P = Player();
    if (!IsValid(P) || !P->IsLocallyControlled() || State != EMakw_LifeState::Alive || !FMath::IsFinite(Amount) || Amount <= 0) { return; }
    // Scripted camera/rest interactions own their movement locks; defer combat integration.
    if (const APlayerController* PC = Cast<APlayerController>(P->GetController()))
    {
        if (PC->IsMoveInputIgnored()) { return; }
    }
    Health = FMath::Clamp(Health - Amount, 0.0f, 100.0f);
    if (Health <= 0.0f) { EnterDeath(true); }
    else { NotifyHealth(); }
}

void UMakw_DeathComponent::Makw_Heal(float Amount)
{
    if (State != EMakw_LifeState::Alive || !FMath::IsFinite(Amount) || Amount <= 0) { return; }
    Health = FMath::Clamp(Health + Amount, 0.0f, 100.0f);
    NotifyHealth();
}

void UMakw_DeathComponent::Makw_HandleLanding(float DownSpeed)
{
    if (!FMath::IsFinite(DownSpeed) || State != EMakw_LifeState::Alive) { return; }
    const float Safe = FMath::Max(0.0f, SafeImpactSpeed);
    const float Lethal = FMath::Max(Safe + 1.0f, LethalImpactSpeed);
    const float Damage = 100.0f * FMath::Clamp((DownSpeed - Safe) / (Lethal - Safe), 0.0f, 1.0f);
    Makw_ApplyDamage(Damage);
}

bool UMakw_DeathComponent::Makw_SetCheckpoint()
{
    AMakwaCharacter* P = Player();
    if (!IsValid(P) || State != EMakw_LifeState::Alive || !P->GetCharacterMovement()->IsMovingOnGround()) { return false; }
    Checkpoint = P->GetActorTransform();
    bHasCheckpoint = true;
    return true;
}

void UMakw_DeathComponent::EnterDeath(bool bSpawnCorpse)
{
    AMakwaCharacter* P = Player();
    if (!IsValid(P) || State != EMakw_LifeState::Alive || !GetWorld()) { return; }
    State = EMakw_LifeState::Dead;
    Health = 0.0f;
    P->Makw_CancelNarrativeForDeath();
    P->StopAnimMontage();
    P->StopJumping();
    P->Makw_DetachLadder();
    if (bSpawnCorpse)
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Params.OverrideLevel = P->GetLevel();
        Corpse = GetWorld()->SpawnActor<AMakw_PlayerCorpse>(AMakw_PlayerCorpse::StaticClass(), P->GetActorTransform(), Params);
        if (IsValid(Corpse) && !Corpse->Makw_CopyBody(P)) { Corpse->Destroy(); Corpse = nullptr; }
    }
    if (IsValid(Corpse) && IsValid(P->GetMesh()) && P->GetMesh()->IsVisible())
    {
        P->GetMesh()->SetVisibility(false);
        bPlayerMeshHiddenByDeath = true;
    }
    SetGhostVisuals(true);
    P->GetCharacterMovement()->StopMovementImmediately();
    P->GetCharacterMovement()->DisableMovement();
    if (APlayerController* PC = Cast<APlayerController>(P->GetController()))
    {
        PC->SetIgnoreMoveInput(true);
        PC->SetIgnoreLookInput(true);
        LockedController = PC;
        bOwnInputLock = true;
    }
    // Death starts a fresh supply cycle; preserve reputation and all other progression.
    SetSurvivalRunning(false);
    if (UGameInstance* Instance = P->GetGameInstance())
    {
        if (UMakw_SurvivalSubsystem* Survival = Instance->GetSubsystem<UMakw_SurvivalSubsystem>())
        {
            // Resets meters, carried portions and collected IDs; broadcasts pickup/HUD refresh.
            Survival->Makw_ResetSurvival();
        }
    }
    NotifyHealth();
    ShowOverlay();
}

void UMakw_DeathComponent::ReleaseInputLock()
{
    if (bOwnInputLock)
    {
        if (APlayerController* PC = LockedController.Get())
        {
            PC->SetIgnoreMoveInput(false);
            PC->SetIgnoreLookInput(false);
        }
    }
    bOwnInputLock = false;
    LockedController.Reset();
}

bool UMakw_DeathComponent::TeleportToCheckpoint()
{
    AMakwaCharacter* P = Player();
    if (!IsValid(P) || !bHasCheckpoint) { return false; }
    P->Makw_DetachLadder();
    P->GetCharacterMovement()->StopMovementImmediately();
    const FTransform Candidates[] = {Checkpoint, InitialCheckpoint};
    for (const FTransform& T : Candidates)
    {
        // Allow Unreal to find a nearby non-penetrating capsule placement.
        if (P->TeleportTo(T.GetLocation(), T.Rotator(), false, false))
        {
            P->GetCharacterMovement()->StopMovementImmediately();
            if (APlayerController* PC = Cast<APlayerController>(P->GetController()))
            {
                PC->SetViewTargetWithBlend(P, 0.0f);
                PC->SetControlRotation(FRotator(0, T.Rotator().Yaw, 0));
            }
            return true;
        }
    }
    P->Makw_ForwardHUDMessage(NSLOCTEXT("MakwDeath", "BlockedCheckpoint", "Checkpoint blocked. Reload your last save."), 5.0f);
    return false;
}

bool UMakw_DeathComponent::Makw_ReleaseSpirit()
{
    AMakwaCharacter* P = Player();
    if (!IsValid(P) || State != EMakw_LifeState::Dead) { return false; }
    if (!IsValid(Corpse)) { Makw_EmergencyRecover(); return State == EMakw_LifeState::Alive; }
    if (!TeleportToCheckpoint()) { return false; }
    State = EMakw_LifeState::Spirit;
    if (bPlayerMeshHiddenByDeath && IsValid(P->GetMesh())) { P->GetMesh()->SetVisibility(true); }
    bPlayerMeshHiddenByDeath = false;
    SetGhostVisuals(true);
    P->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    ReleaseInputLock();
    NotifyHealth();
    return true;
}

bool UMakw_DeathComponent::Makw_CanReclaim() const
{
    const AMakwaCharacter* P = Player();
    if (!IsValid(P) || State != EMakw_LifeState::Spirit || !IsValid(Corpse) || !GetWorld() || P->Makw_IsClimbing()) { return false; }
    if (FVector::DistSquared(P->GetActorLocation(), Corpse->GetActorLocation()) > FMath::Square(static_cast<double>(ReclaimRange))) { return false; }
    FHitResult Hit;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(MakwCorpseReclaim), false, P);
    return !GetWorld()->LineTraceSingleByChannel(Hit, P->GetActorLocation(), Corpse->GetActorLocation(), ECC_Visibility, Params);
}

bool UMakw_DeathComponent::Makw_TryReclaim()
{
    if (!Makw_CanReclaim()) { return false; }
    RestoreLife(50.0f);
    return true;
}

void UMakw_DeathComponent::Makw_EmergencyRecover()
{
    if (State == EMakw_LifeState::Alive || !TeleportToCheckpoint()) { return; }
    if (AMakwaCharacter* P = Player()) { P->GetCharacterMovement()->SetMovementMode(MOVE_Walking); }
    RestoreLife(25.0f);
}

bool UMakw_DeathComponent::Makw_HandleVoid()
{
    if (!IsValid(Player()) || !Player()->IsLocallyControlled()) { return false; }
    if (State == EMakw_LifeState::Alive) { EnterDeath(false); }
    if (!TeleportToCheckpoint()) { return false; }
    if (State == EMakw_LifeState::Spirit && IsValid(Corpse))
    {
        Player()->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    }
    else { RestoreLife(25.0f); }
    return true;
}

void UMakw_DeathComponent::RestoreLife(float NewHealth)
{
    AMakwaCharacter* P = Player();
    if (!IsValid(P)) { return; }
    if (IsValid(Corpse)) { Corpse->Destroy(); }
    Corpse = nullptr;
    SetGhostVisuals(false);
    if (bPlayerMeshHiddenByDeath && IsValid(P->GetMesh())) { P->GetMesh()->SetVisibility(true); }
    bPlayerMeshHiddenByDeath = false;
    State = EMakw_LifeState::Alive;
    Health = FMath::Clamp(NewHealth, 1.0f, 100.0f);
    // Do not interrupt an active ladder climb when reclaiming nearby.
    if (P->GetCharacterMovement()->MovementMode == MOVE_None)
    {
        P->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    }
    ReleaseInputLock();
    SetSurvivalRunning(true);
    RemoveOverlay();
    NotifyHealth();
    P->Makw_ForwardHUDMessage(NSLOCTEXT("MakwDeath", "Restored", "You have returned."), 3.0f);
}

void UMakw_DeathComponent::SetSurvivalRunning(bool bRunning)
{
    AMakwaCharacter* P = Player();
    UGameInstance* Instance = P ? P->GetGameInstance() : nullptr;
    if (Instance)
    {
        if (UMakw_SurvivalSubsystem* Survival = Instance->GetSubsystem<UMakw_SurvivalSubsystem>())
        {
            if (bRunning) { Survival->Makw_StartDepletion(); }
            else { Survival->Makw_StopDepletion(); }
        }
    }
}

void UMakw_DeathComponent::SetGhostVisuals(bool bEnabled)
{
    AMakwaCharacter* P = Player();
    if (!IsValid(P) || bGhostVisuals == bEnabled) { return; }
    bGhostVisuals = bEnabled;
    if (UCameraComponent* Camera = P->GetFollowCamera())
    {
        if (bEnabled)
        {
            OldSaturation = Camera->PostProcessSettings.ColorSaturation;
            bOldSaturationOverride = Camera->PostProcessSettings.bOverride_ColorSaturation;
            OldBlendWeight = Camera->PostProcessBlendWeight;
            Camera->PostProcessSettings.bOverride_ColorSaturation = true;
            Camera->PostProcessSettings.ColorSaturation = FVector4(0.12, 0.12, 0.18, 1.0);
            Camera->PostProcessBlendWeight = 1.0f;
        }
        else
        {
            Camera->PostProcessSettings.ColorSaturation = OldSaturation;
            Camera->PostProcessSettings.bOverride_ColorSaturation = bOldSaturationOverride;
            Camera->PostProcessBlendWeight = OldBlendWeight;
        }
    }
    if (bEnabled)
    {
        TArray<UStaticMeshComponent*> Meshes;
        P->GetComponents<UStaticMeshComponent>(Meshes);
        for (UStaticMeshComponent* Mesh : Meshes)
        {
            if (IsValid(Mesh) && Mesh->ComponentHasTag(FName(TEXT("Makw_EquippedWeapon"))) && Mesh->IsVisible())
            {
                HiddenWeapons.Add(Mesh);
                Mesh->SetVisibility(false);
            }
        }
    }
    else
    {
        for (const TWeakObjectPtr<UStaticMeshComponent>& Mesh : HiddenWeapons)
        {
            if (Mesh.IsValid()) { Mesh->SetVisibility(true); }
        }
        HiddenWeapons.Reset();
    }
}

void UMakw_DeathComponent::ShowOverlay()
{
    AMakwaCharacter* P = Player();
    APlayerController* PC = P ? Cast<APlayerController>(P->GetController()) : nullptr;
    if (!IsValid(PC) || !PC->IsLocalController() || IsValid(Overlay)) { return; }
    Overlay = CreateWidget<UMakw_DeathOverlay>(PC, UMakw_DeathOverlay::StaticClass());
    if (IsValid(Overlay))
    {
        Overlay->SetVisibility(ESlateVisibility::HitTestInvisible);
        Overlay->AddToPlayerScreen(30);
    }
}

void UMakw_DeathComponent::RemoveOverlay()
{
    if (IsValid(Overlay)) { Overlay->RemoveFromParent(); }
    Overlay = nullptr;
}
