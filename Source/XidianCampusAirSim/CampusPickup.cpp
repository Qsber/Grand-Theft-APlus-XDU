#include "CampusPickup.h"
#include "CampusCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

ACampusPickup::ACampusPickup()
{
	PrimaryActorTick.bCanEverTick = true;

	MeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComp"));
	RootComponent = MeshComp;
	MeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MeshComp->SetCastShadow(false);
	MeshComp->SetRelativeScale3D(FVector(100.f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CoinA(TEXT("/Game/CampusGame/Props/SM_CreditCoin"));
	if (CoinA.Succeeded()) CoinMesh = CoinA.Object;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CoffeeA(TEXT("/Game/CampusGame/Props/SM_HealthCoffee"));
	if (CoffeeA.Succeeded()) CoffeeMesh = CoffeeA.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> CoinS(TEXT("/Game/CampusGame/SFX/sfx_coin"));
	if (CoinS.Succeeded()) CoinSound = CoinS.Object;

	if (CoinMesh) MeshComp->SetStaticMesh(CoinMesh);
}

void ACampusPickup::BeginPlay()
{
	Super::BeginPlay();
	GroundZ = GetActorLocation().Z - 22.f;
	if (GetWorld())
	{
		FHitResult Hit;
		FCollisionQueryParams QP(SCENE_QUERY_STAT(PickupGround), true, this);
		if (GetWorld()->LineTraceSingleByChannel(Hit, GetActorLocation() + FVector(0, 0, 120.f), GetActorLocation() - FVector(0, 0, 800.f), ECC_Visibility, QP))
		{
			GroundZ = Hit.ImpactPoint.Z + 8.f;
		}
	}
}

void ACampusPickup::InitPickup(ECampusPickupType Type, float InValue, const FVector& LaunchVel)
{
	PickupType = Type;
	Value = InValue;
	Velocity = LaunchVel;
	bSettled = false;
	if (Type == ECampusPickupType::CreditCoin && CoinMesh)
	{
		MeshComp->SetStaticMesh(CoinMesh);
		MeshComp->SetRelativeScale3D(FVector(115.f));
		SpinSpeed = 230.f;
	}
	else if (Type == ECampusPickupType::HealthCoffee && CoffeeMesh)
	{
		MeshComp->SetStaticMesh(CoffeeMesh);
		MeshComp->SetRelativeScale3D(FVector(125.f));
		SpinSpeed = 120.f;
	}
}

void ACampusPickup::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (Age > 45.f)
	{
		Destroy();
		return;
	}

	AddActorLocalRotation(FRotator(0.f, SpinSpeed * DeltaSeconds, 0.f));

	FVector Loc = GetActorLocation();
	if (!bSettled)
	{
		Velocity.Z -= 1150.f * DeltaSeconds;
		Loc += Velocity * DeltaSeconds;
		if (Loc.Z <= GroundZ)
		{
			Loc.Z = GroundZ;
			if (FMath::Abs(Velocity.Z) > 150.f)
			{
				Velocity.Z = -Velocity.Z * 0.42f;
				Velocity.X *= 0.6f;
				Velocity.Y *= 0.6f;
			}
			else
			{
				Velocity = FVector::ZeroVector;
				bSettled = true;
			}
		}
		SetActorLocation(Loc);
	}
	else
	{
		Loc.Z = GroundZ + 10.f + FMath::Sin(Age * 4.5f) * 9.f;
		SetActorLocation(Loc);
	}

	// Magnetic pull toward player!
	ACampusCharacter* Player = Cast<ACampusCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (Player && !Player->bIsPlayerDead && Age > 0.25f)
	{
		const FVector PPos = Player->GetActorLocation();
		const float Dist = FVector::Dist(Loc, PPos);
		if (Dist < 420.f)
		{
			const FVector Dir = (PPos - Loc).GetSafeNormal();
			const float Pull = FMath::Lerp(1100.f, 450.f, Dist / 420.f);
			Loc += Dir * Pull * DeltaSeconds;
			SetActorLocation(Loc);
		}
		if (Dist < 95.f)
		{
			if (PickupType == ECampusPickupType::CreditCoin)
			{
				const int32 RewardCentiGPA = FMath::RoundToInt(FMath::GetMappedRangeValueClamped(
					FVector2D(.5f, 2.f), FVector2D(5.f, 10.f), Value));
				const float Awarded = Player->AddCredits(RewardCentiGPA * .01f);
				if (Awarded > 0.f)
				{
					Player->AddFloatingText(PPos + FVector(0, 0, 125.f), FString::Printf(TEXT("+%.3f GPA"), Awarded),
						FLinearColor(1.f, .88f, .20f), 1.1f);
				}
			}
			else
			{
				Player->HealPlayer(Value);
				Player->AddFloatingText(PPos + FVector(0, 0, 125.f), FString::Printf(TEXT("+%d HP 续命美式"), FMath::RoundToInt(Value)), FLinearColor(0.25f, 1.f, 0.55f, 1.f), 1.2f);
			}
			if (CoinSound)
			{
				UGameplayStatics::PlaySound2D(this, CoinSound, 0.65f, PickupType == ECampusPickupType::CreditCoin ? FMath::FRandRange(0.95f, 1.18f) : 0.82f);
			}
			Destroy();
		}
	}
}
