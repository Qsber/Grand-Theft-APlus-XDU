#include "CampusEnemy.h"
#include "CampusCharacter.h"
#include "CampusGameMode.h"
#include "CampusPickup.h"
#include "CampusProjectile.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Animation/AnimSequence.h"
#include "Engine/World.h"

ACampusEnemy::ACampusEnemy()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(38.f, 76.f);
	GetCapsuleComponent()->SetCollisionProfileName(TEXT("Pawn"));
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	GetCapsuleComponent()->bTraceComplexOnMove = true;

	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	// The enemy state machine provides movement input without a controller.
	Move->bRunPhysicsWithNoController = true;
	Move->RotationRate = FRotator(0.f, 460.f, 0.f);
	Move->MaxWalkSpeed = 290.f;
	Move->JumpZVelocity = 440.f;

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> MeshAsset(TEXT("/Game/CampusGame/Character/SK_Xixiaodian"));
	if (MeshAsset.Succeeded())
	{
		GetMesh()->SetSkeletalMesh(MeshAsset.Object);
		GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -76.f));
		GetMesh()->SetRelativeRotation(FRotator(0.f, MeshYawOffset, 0.f));
		GetMesh()->SetRelativeScale3D(FVector(100.f));
		GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	static ConstructorHelpers::FObjectFinder<UAnimSequence> IdleA(TEXT("/Game/CampusGame/Character/Anims/Anim_Idle"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> WalkA(TEXT("/Game/CampusGame/Character/Anims/Anim_Walk"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> RunA(TEXT("/Game/CampusGame/Character/Anims/Anim_Run"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> JumpA(TEXT("/Game/CampusGame/Character/Anims/Anim_Jump"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Atk1A(TEXT("/Game/CampusGame/Character/Anims/Anim_Attack1"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Atk2A(TEXT("/Game/CampusGame/Character/Anims/Anim_Attack2"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> DanceA(TEXT("/Game/CampusGame/Character/Anims/Anim_Dance"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> ShootA(TEXT("/Game/CampusGame/Character/Anims/Anim_Shoot"));

	if (IdleA.Succeeded()) AnimIdle = IdleA.Object;
	if (WalkA.Succeeded()) AnimWalk = WalkA.Object;
	if (RunA.Succeeded()) AnimRun = RunA.Object;
	if (JumpA.Succeeded()) AnimJump = JumpA.Object;
	if (Atk1A.Succeeded()) AnimAttack1 = Atk1A.Object;
	if (Atk2A.Succeeded()) AnimAttack2 = Atk2A.Object;
	if (DanceA.Succeeded()) AnimDance = DanceA.Object;
	if (ShootA.Succeeded()) AnimShoot = ShootA.Object;

	AutoPossessAI = EAutoPossessAI::Disabled;
	StrafeDir = FMath::RandBool() ? 1.f : -1.f;
}

void ACampusEnemy::BeginPlay()
{
	Super::BeginPlay();
	HomeLocation = GetActorLocation();
	PatrolTarget = HomeLocation;

	const int32 NumMats = GetMesh()->GetNumMaterials();
	for (int32 i = 0; i < NumMats; ++i)
	{
		if (UMaterialInstanceDynamic* DMI = GetMesh()->CreateAndSetMaterialInstanceDynamic(i))
		{
			DynMats.Add(DMI);
		}
	}
	InitArchetype(Archetype);
}

void ACampusEnemy::InitArchetype(EEnemyArchetype InType)
{
	Archetype = InType;
	ScaleMul = GetArchetypeScale(Archetype);
	bProvoked = false;
	bHasFledOnce = false;

	switch (Archetype)
	{
	case EEnemyArchetype::Brawler:
		MaxHP = 100.f; BaseMoveSpeed = 290.f; AttackDamage = 8.f; AttackRange = 170.f;
		BaseTint = FLinearColor(1.00f, 0.42f, 0.42f, 1.f);
		BaseGlow = FLinearColor(0.28f, 0.03f, 0.05f, 1.f);
		AIState = EEnemyAIState::Patrol;
		break;
	case EEnemyArchetype::Rusher:
		MaxHP = 80.f; BaseMoveSpeed = 420.f; AttackDamage = 10.f; AttackRange = 165.f;
		BaseTint = FLinearColor(0.76f, 0.30f, 1.00f, 1.f);
		BaseGlow = FLinearColor(0.24f, 0.04f, 0.36f, 1.f);
		AIState = EEnemyAIState::Chase;
		bProvoked = true;
		break;
	case EEnemyArchetype::Shooter:
		MaxHP = 95.f; BaseMoveSpeed = 250.f; AttackDamage = 11.f; AttackRange = 980.f;
		BaseTint = FLinearColor(1.00f, 0.62f, 0.16f, 1.f);
		BaseGlow = FLinearColor(0.32f, 0.14f, 0.02f, 1.f);
		AIState = EEnemyAIState::Patrol;
		break;
	case EEnemyArchetype::Dancer:
		MaxHP = 75.f; BaseMoveSpeed = 270.f; AttackDamage = 6.f; AttackRange = 160.f;
		BaseTint = FLinearColor(0.22f, 0.96f, 0.86f, 1.f);
		BaseGlow = FLinearColor(0.02f, 0.30f, 0.28f, 1.f);
		AIState = EEnemyAIState::Dance;
		break;
	case EEnemyArchetype::Boss:
		MaxHP = 520.f; BaseMoveSpeed = 320.f; AttackDamage = 23.f; AttackRange = 520.f;
		BaseTint = FLinearColor(.32f, .17f, .58f, 1.f);
		BaseGlow = FLinearColor(.12f, .035f, .28f, 1.f);
		AIState = EEnemyAIState::Chase;
		bProvoked = true;
		break;
	}

	CurrentHP = MaxHP;
	GetCharacterMovement()->MaxWalkSpeed = BaseMoveSpeed;
	SetActorScale3D(FVector(ScaleMul));
	UpdateTint();
	SetEnemyAnim(AIState == EEnemyAIState::Dance ? AnimDance : AnimIdle, true, 1.f);
}

FString ACampusEnemy::GetDisplayName() const
{
	switch (Archetype)
	{
	case EEnemyArchetype::Brawler: return TEXT("补考小电");
	case EEnemyArchetype::Rusher:  return TEXT("查寝督察");
	case EEnemyArchetype::Shooter: return TEXT("教务处保安");
	case EEnemyArchetype::Dancer:  return TEXT("摸鱼学长");
	case EEnemyArchetype::Boss:    return TEXT("西老电");
	default: return TEXT("西小电");
	}
}

FLinearColor ACampusEnemy::GetBlipColor() const
{
	if (CanBeExecuted()) return FLinearColor(1.f, 0.82f, 0.10f, 1.f);
	switch (Archetype)
	{
	case EEnemyArchetype::Boss:   return FLinearColor(1.f, 0.12f, 0.56f, 1.f);
	case EEnemyArchetype::Dancer: return FLinearColor(0.20f, 0.98f, 0.86f, 1.f);
	case EEnemyArchetype::Shooter:return FLinearColor(1.f, 0.58f, 0.12f, 1.f);
	default: return FLinearColor(1.f, 0.22f, 0.26f, 1.f);
	}
}

void ACampusEnemy::SetEnemyAnim(UAnimSequence* Seq, bool bLoop, float PlayRate)
{
	if (!Seq || !GetMesh()) return;
	if (CurrentAnim != Seq || !GetMesh()->IsPlaying())
	{
		CurrentAnim = Seq;
		GetMesh()->PlayAnimation(Seq, bLoop);
	}
	GetMesh()->SetPlayRate(PlayRate);
}

void ACampusEnemy::UpdateTint()
{
	FLinearColor Tint = BaseTint;
	FLinearColor Glow = BaseGlow;

	if (HitFlashTimer > 0.f)
	{
		Tint = FLinearColor(2.4f, 2.2f, 1.3f, 1.f);
		Glow = FLinearColor(1.4f, 1.0f, 0.2f, 1.f);
	}
	else if (AIState == EEnemyAIState::Telegraph)
	{
		Tint = FLinearColor(1.9f, 0.8f, 0.1f, 1.f);
		Glow = FLinearColor(1.2f, 0.45f, 0.05f, 1.f);
	}
	else if (CanBeExecuted())
	{
		const float Pulse = 0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * 14.f);
		Tint = FMath::Lerp(BaseTint, FLinearColor(1.6f, 0.24f, 0.18f, 1.f), Pulse);
		Glow = FMath::Lerp(BaseGlow, FLinearColor(1.2f, 0.16f, 0.04f, 1.f), Pulse);
	}

	for (UMaterialInstanceDynamic* DMI : DynMats)
	{
		if (DMI)
		{
			DMI->SetVectorParameterValue(TEXT("Tint"), Tint);
			DMI->SetVectorParameterValue(TEXT("EmissiveTint"), Glow);
		}
	}
}

FVector ACampusEnemy::GetHeadWorldPos() const
{
	return GetActorLocation() + FVector(0.f, 0.f, 108.f * ScaleMul);
}

void ACampusEnemy::SpawnLoot(bool bWasExecute)
{
	if (!GetWorld()) return;
	int32 CoinCount = (Archetype == EEnemyArchetype::Boss) ? 10 : ((Archetype == EEnemyArchetype::Dancer) ? 5 : 3);
	if (bWasExecute) CoinCount = FMath::RoundToInt(CoinCount * 1.8f);

	for (int32 i = 0; i < CoinCount; ++i)
	{
		const float Ang = FMath::FRandRange(0.f, 360.f);
		const float Spd = FMath::FRandRange(180.f, 420.f);
		const FVector Vel(FMath::Cos(FMath::DegreesToRadians(Ang)) * Spd, FMath::Sin(FMath::DegreesToRadians(Ang)) * Spd, FMath::FRandRange(340.f, 560.f));
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ACampusPickup* P = GetWorld()->SpawnActor<ACampusPickup>(ACampusPickup::StaticClass(), GetActorLocation() + FVector(0, 0, 60.f), FRotator::ZeroRotator, SP))
		{
			P->InitPickup(ECampusPickupType::CreditCoin, Archetype == EEnemyArchetype::Boss ? 2.0f : 0.5f, Vel);
		}
	}

	if (Archetype == EEnemyArchetype::Boss || FMath::FRand() < 0.34f)
	{
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ACampusPickup* C = GetWorld()->SpawnActor<ACampusPickup>(ACampusPickup::StaticClass(), GetActorLocation() + FVector(0, 0, 80.f), FRotator::ZeroRotator, SP))
		{
			C->InitPickup(ECampusPickupType::HealthCoffee, Archetype == EEnemyArchetype::Boss ? 60.f : 30.f, FVector(FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(-120.f, 120.f), 420.f));
		}
	}
}

void ACampusEnemy::PlayFinalePose(bool bStrike)
{
	if (bStrike) CurrentAnim = nullptr;
	SetEnemyAnim(bStrike ? AnimAttack2 : AnimIdle, !bStrike, bStrike ? .74f : .8f);
}

void ACampusEnemy::PlayFinaleFall()
{
	bFinaleFall = true;
	bIsDead = true;
	AIState = EEnemyAIState::Dead;
	CurrentHP = 0.f;
	DeathTimer = 0.f;
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	SetEnemyAnim(AnimIdle, true, .18f);
}

void ACampusEnemy::ApplyGameDamage(float Amount, const FVector& HitFrom, bool bIsExecute, float KnockbackStrength)
{
	ACampusGameMode* GM = GetWorld()->GetAuthGameMode<ACampusGameMode>();
	if (bIsDead || (GM && GM->IsGameplayBlocked())) return;
	if (GM && GM->GetFinaleBoss() == this && CurrentHP - Amount <= 0.f)
	{
		GM->ResolveBossFinishingHit(*this);
		return;
	}

	bProvoked = true;
	CurrentHP = FMath::Max(0.f, CurrentHP - Amount);
	HitFlashTimer = bIsExecute ? 0.38f : 0.14f;
	UpdateTint();

	FVector PushDir = GetActorLocation() - HitFrom;
	PushDir.Z = 0.f;
	if (!PushDir.Normalize()) PushDir = FVector::ForwardVector;

	ACampusCharacter* Player = Cast<ACampusCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (Player)
	{
		const FString Msg = bIsExecute ? TEXT("斩杀! -9999") : FString::Printf(TEXT("-%d"), FMath::RoundToInt(Amount));
		const FLinearColor Col = bIsExecute ? FLinearColor(1.f, 0.85f, 0.15f, 1.f) : FLinearColor(1.f, 0.96f, 0.88f, 1.f);
		Player->AddFloatingText(GetHeadWorldPos() + FVector(0, 0, 26.f), Msg, Col, bIsExecute ? 1.4f : 0.75f);
	}

	if (CurrentHP <= 0.f || bIsExecute)
	{
		bIsDead = true;
		AIState = EEnemyAIState::Dead;
		bIsExecutingVictim = bIsExecute;
		CurrentHP = 0.f;
		DeathTimer = 0.f;
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		GetCharacterMovement()->DisableMovement();
		GetCharacterMovement()->SetComponentTickEnabled(false);
		DeathSpinRate = FVector(FMath::FRandRange(-480.f, 480.f), FMath::FRandRange(-520.f, 520.f), FMath::FRandRange(300.f, 680.f));
		SetActorLocation(GetActorLocation() + PushDir * (bIsExecute ? 90.f : 40.f) + FVector(0, 0, 25.f));
		SpawnLoot(bIsExecute);
		if (GM)
		{
			GM->NotifyEnemyKilled(this, bIsExecute);
		}
		return;
	}

	if (CanBeExecuted() && !bHasFledOnce && Archetype != EEnemyArchetype::Boss && FMath::FRand() < 0.35f)
	{
		bHasFledOnce = true;
		AIState = EEnemyAIState::Flee;
		StateTimer = 1.6f;
	}
	if (Archetype != EEnemyArchetype::Boss)
	{
		LaunchCharacter(PushDir * KnockbackStrength + FVector(0, 0, bIsExecute ? 360.f : 200.f), true, true);
	}
}

void ACampusEnemy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bIsDead)
	{
		DeathTimer += DeltaSeconds;
		if (bFinaleFall)
		{
			const float Collapse = FMath::SmoothStep(.23f, 2.45f, DeathTimer);
			GetMesh()->SetRelativeRotation(FRotator(0.f, MeshYawOffset, 84.f * Collapse));
			GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -76.f - 9.f * Collapse));
			return;
		}
		AddActorWorldRotation(FRotator(DeathSpinRate.X * DeltaSeconds, DeathSpinRate.Y * DeltaSeconds, DeathSpinRate.Z * DeltaSeconds));
		const float PopZ = (DeathTimer < 0.35f) ? 380.f : -260.f;
		AddActorWorldOffset(FVector(0.f, 0.f, PopZ * DeltaSeconds));
		const float Shrink = FMath::Clamp(1.f - FMath::Max(0.f, DeathTimer - 0.55f) / 0.55f, 0.05f, 1.f) * ScaleMul;
		SetActorScale3D(FVector(Shrink));
		if (DeathTimer > 1.15f) Destroy();
		return;
	}

	if (HitFlashTimer > 0.f)
	{
		HitFlashTimer -= DeltaSeconds;
	}
	UpdateTint();

	if (AttackCooldown > 0.f) AttackCooldown -= DeltaSeconds;
	if (AttackAnimTimer > 0.f) AttackAnimTimer -= DeltaSeconds;

	ACampusGameMode* GM = Cast<ACampusGameMode>(UGameplayStatics::GetGameMode(this));
	if (GM && (GM->IsFinaleCinematic() || GM->HasFinaleEnded())) return;
	if (GM && (GM->bInTitleScreen || GM->bInIntroCutscene))
	{
		// Live animated campus title screen background!
		if (Archetype == EEnemyArchetype::Dancer || Archetype == EEnemyArchetype::Brawler)
		{
			SetEnemyAnim(AnimDance, true, 1.1f);
		}
		else
		{
			SetEnemyAnim(AnimIdle, true, 1.0f);
		}
		return;
	}

	ACampusCharacter* Player = Cast<ACampusCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (!Player || Player->bIsPlayerDead)
	{
		// Taunt dancing over defeated player!
		AIState = EEnemyAIState::Taunt;
		SetEnemyAnim(AnimDance, true, 1.35f);
		return;
	}

	const FVector PPos = Player->GetActorLocation();
	const FVector MyPos = GetActorLocation();
	const float Dist = FVector::Dist2D(PPos, MyPos);
	const FVector ToPlayer = (PPos - MyPos).GetSafeNormal2D();

	// Provoke nearby enemies (dancers stay goofy dancing until close or hit!)
	if (!bProvoked && Dist < (Archetype == EEnemyArchetype::Dancer ? 420.f : 1550.f))
	{
		bProvoked = true;
		AIState = EEnemyAIState::Chase;
	}

	if (AttackAnimTimer > 0.f) return;

	if (AIState == EEnemyAIState::Flee)
	{
		StateTimer -= DeltaSeconds;
		AddMovementInput(-ToPlayer, 1.1f);
		SetEnemyAnim(AnimRun, true, 1.25f);
		if (StateTimer <= 0.f || Dist > 1200.f)
		{
			AIState = EEnemyAIState::Chase;
		}
		return;
	}

	if (AIState == EEnemyAIState::Dance)
	{
		SetEnemyAnim(AnimDance, true, 1.15f);
		return;
	}

	if (!bProvoked)
	{
		PatrolTimer -= DeltaSeconds;
		if (PatrolTimer <= 0.f || FVector::Dist2D(MyPos, PatrolTarget) < 90.f)
		{
			PatrolTimer = FMath::FRandRange(2.2f, 4.5f);
			PatrolTarget = HomeLocation + FVector(FMath::FRandRange(-450.f, 450.f), FMath::FRandRange(-450.f, 450.f), 0.f);
		}
		const FVector PDir = (PatrolTarget - MyPos).GetSafeNormal2D();
		AddMovementInput(PDir, 0.45f);
		SetEnemyAnim(AnimWalk, true, 0.9f);
		return;
	}

	const bool bBoss = Archetype == EEnemyArchetype::Boss;
	const bool bShooter = Archetype == EEnemyArchetype::Shooter;
	const float ReachZ = GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 90.f;
	const bool bUseOrb = bShooter || (bBoss && (Dist > AttackRange || FMath::Abs(PPos.Z - MyPos.Z) > ReachZ));
	const float EngageRange = bBoss && bUseOrb ? 1300.f : AttackRange;
	auto HasClearPath = [&](const FVector& Origin)
	{
		FHitResult Hit;
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(CampusEnemySight), true, this);
		return !GetWorld()->LineTraceSingleByChannel(Hit, Origin, PPos, ECC_Visibility, Query) || Hit.GetActor() == Player;
	};

	// Telegraph wind-up before executing attack!
	if (AIState == EEnemyAIState::Telegraph)
	{
		TelegraphTimer -= DeltaSeconds;
		SetActorRotation(ToPlayer.Rotation());
		if (TelegraphTimer <= 0.f)
		{
			AIState = EEnemyAIState::Attack;
			AttackCooldown = (Archetype == EEnemyArchetype::Shooter) ? 2.4f : (Archetype == EEnemyArchetype::Boss ? 1.85f : 1.55f);
			AttackAnimTimer = 0.48f;

			if (bUseOrb)
			{
				SetEnemyAnim(AnimShoot, false, 1.2f);
				const int32 Shots = (Archetype == EEnemyArchetype::Boss) ? 3 : 1;
				for (int32 s = 0; s < Shots; ++s)
				{
					const float YawOff = (Shots == 1) ? 0.f : (s - 1) * 14.f;
					const float SpawnDistance = GetCapsuleComponent()->GetScaledCapsuleRadius() + 36.f;
					const FVector SpawnPoint = MyPos + ToPlayer * SpawnDistance + FVector(0.f, 0.f, 35.f * ScaleMul);
					const FVector Dir = (PPos - SpawnPoint).GetSafeNormal().RotateAngleAxis(YawOff, FVector::UpVector);
					FActorSpawnParameters SP;
					SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					if (ACampusProjectile* Orb = GetWorld()->SpawnActor<ACampusProjectile>(ACampusProjectile::StaticClass(), SpawnPoint, Dir.Rotation(), SP))
					{
						Orb->InitEnemyOrb(Dir, this, AttackDamage);
					}
				}
			}
			else
			{
				SetEnemyAnim(bBoss || !FMath::RandBool() ? AnimAttack2 : AnimAttack1, false, bBoss ? .9f : 1.2f);
				if (bBoss)
				{
					const FVector Ground = MyPos - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
					Player->NotifyExplosionVisual(Ground, AttackRange + 55.f);
				}
				if (Dist < AttackRange + 55.f && FMath::Abs(PPos.Z - MyPos.Z) < ReachZ &&
					HasClearPath(MyPos))
				{
					Player->ApplyPlayerDamage(AttackDamage, MyPos);
				}
			}
			AIState = EEnemyAIState::Strafe;
			StateTimer = FMath::FRandRange(0.7f, 1.4f);
			StrafeDir = FMath::RandBool() ? 1.f : -1.f;
		}
		return;
	}

	// Strafe / flank behavior
	if (AIState == EEnemyAIState::Strafe)
	{
		StateTimer -= DeltaSeconds;
		const FVector Side = FVector(-ToPlayer.Y, ToPlayer.X, 0.f) * StrafeDir;
		AddMovementInput((Side + ToPlayer * 0.25f).GetSafeNormal2D(), 0.72f);
		SetEnemyAnim(AnimWalk, true, 1.05f);
		if (StateTimer <= 0.f)
		{
			AIState = EEnemyAIState::Chase;
		}
		return;
	}

	// Chase & engage
	const float IdealMin = (Archetype == EEnemyArchetype::Shooter) ? 480.f : 0.f;
	const float IdealMax = EngageRange;
	if (Dist > IdealMax || !HasClearPath(MyPos))
	{
		AddMovementInput(ToPlayer, 1.0f);
		SetEnemyAnim(Dist > 420.f ? AnimRun : AnimWalk, true, Archetype == EEnemyArchetype::Rusher ? 1.25f : 1.0f);
	}
	else if (Dist < IdealMin)
	{
		AddMovementInput(-ToPlayer, 0.85f);
		SetEnemyAnim(AnimWalk, true, 1.0f);
	}
	else if (AttackCooldown <= 0.f)
	{
		AIState = EEnemyAIState::Telegraph;
		TelegraphTimer = bBoss ? .82f : (Archetype == EEnemyArchetype::Rusher ? .22f : .36f);
		SetEnemyAnim(AnimIdle, true, 1.0f);
	}
	else
	{
		AIState = EEnemyAIState::Strafe;
		StateTimer = 0.65f;
	}
}
