#include "CampusProjectile.h"
#include "CampusCharacter.h"
#include "CampusEnemy.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

ACampusProjectile::ACampusProjectile()
{
	PrimaryActorTick.bCanEverTick = true;

	CollisionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionSphere"));
	CollisionSphere->InitSphereRadius(22.f);
	CollisionSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RootComponent = CollisionSphere;

	MeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComp"));
	MeshComp->SetupAttachment(RootComponent);
	MeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MeshComp->SetCastShadow(false);
	MeshComp->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	MeshComp->SetRelativeScale3D(FVector(120.f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> RktA(TEXT("/Game/CampusGame/Props/SM_Rocket"));
	if (RktA.Succeeded()) RocketMesh = RktA.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> ExpS(TEXT("/Game/CampusGame/SFX/sfx_explosion"));
	if (ExpS.Succeeded()) ExplosionSound = ExpS.Object;

	if (RocketMesh) MeshComp->SetStaticMesh(RocketMesh);
}

void ACampusProjectile::BeginPlay()
{
	Super::BeginPlay();
}

void ACampusProjectile::InitRocket(const FVector& Dir, AActor* InInstigator, float InDamage)
{
	bIsEnemyOrb = false;
	MoveDir = Dir.GetSafeNormal();
	ShooterActor = InInstigator;
	Damage = InDamage;
	Speed = 2400.f;
	SplashRadius = 680.f;
	LifeLeft = 4.5f;
	SetActorRotation(MoveDir.Rotation());
	if (RocketMesh) MeshComp->SetStaticMesh(RocketMesh);
	MeshComp->SetRelativeScale3D(FVector(135.f));
}

void ACampusProjectile::InitEnemyOrb(const FVector& Dir, AActor* InInstigator, float InDamage)
{
	bIsEnemyOrb = true;
	MoveDir = Dir.GetSafeNormal();
	ShooterActor = InInstigator;
	Damage = InDamage;
	Speed = 980.f;
	SplashRadius = 0.f;
	LifeLeft = 3.5f;
	SetActorRotation(MoveDir.Rotation());
	if (RocketMesh) MeshComp->SetStaticMesh(RocketMesh);
	MeshComp->SetRelativeScale3D(FVector(85.f));
}

void ACampusProjectile::ExplodeAt(const FVector& HitPos)
{
	if (ExplosionSound)
	{
		UGameplayStatics::PlaySound2D(this, ExplosionSound, 0.9f, FMath::FRandRange(0.9f, 1.08f));
	}

	ACampusCharacter* Player = Cast<ACampusCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (Player)
	{
		Player->NotifyExplosionVisual(HitPos, SplashRadius);
		Player->ScreenFlashColor = FLinearColor(1.f, 0.55f, 0.12f, 1.f);
		Player->ScreenFlashAlpha = FMath::Max(Player->ScreenFlashAlpha, 0.42f);
		Player->AddWantedHeat(1);
	}

	for (TActorIterator<ACampusEnemy> It(GetWorld()); It; ++It)
	{
		ACampusEnemy* E = *It;
		if (!E || E->bIsDead) continue;
		const float Dist = FVector::Dist(HitPos, E->GetActorLocation());
		if (Dist <= SplashRadius)
		{
			const float Falloff = FMath::Lerp(1.0f, 0.38f, Dist / FMath::Max(1.f, SplashRadius));
			E->ApplyGameDamage(Damage * Falloff, HitPos, false, 980.f * Falloff);
		}
	}

	Destroy();
}

void ACampusProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	LifeLeft -= DeltaSeconds;
	if (LifeLeft <= 0.f)
	{
		if (!bIsEnemyOrb) ExplodeAt(GetActorLocation());
		else Destroy();
		return;
	}

	// Pulse flame slightly for lively cartoon look
	const float Pulse = 1.0f + 0.18f * FMath::Sin(Age * 36.f);
	if (!bIsEnemyOrb)
	{
		MeshComp->SetRelativeScale3D(FVector(135.f * Pulse, 135.f, 135.f));
	}
	else
	{
		AddActorLocalRotation(FRotator(0.f, 360.f * DeltaSeconds, 0.f));
		MeshComp->SetRelativeScale3D(FVector(85.f * Pulse));
	}

	const FVector CurPos = GetActorLocation();
	const FVector NextPos = CurPos + MoveDir * Speed * DeltaSeconds;

	FCollisionQueryParams Query(SCENE_QUERY_STAT(CampusProjectileTrace), true, this);
	if (ShooterActor) Query.AddIgnoredActor(ShooterActor);
	FHitResult Hit;
	if (GetWorld()->SweepSingleByChannel(Hit, CurPos, NextPos, FQuat::Identity, ECC_Visibility,
		FCollisionShape::MakeSphere(18.f), Query))
	{
		if (!bIsEnemyOrb)
		{
			ExplodeAt(Hit.ImpactPoint);
			return;
		}
		if (auto* Player = Cast<ACampusCharacter>(Hit.GetActor()))
		{
			if (!Player->bIsPlayerDead)
			{
				Player->ApplyPlayerDamage(Damage, CurPos);
				Player->AddFloatingText(Player->GetActorLocation() + FVector(0.f, 0.f, 120.f),
					TEXT("挂科警告球!"), FLinearColor(1.f, .35f, .2f), .9f);
			}
		}
		Destroy();
		return;
	}

	SetActorLocation(NextPos);
}
