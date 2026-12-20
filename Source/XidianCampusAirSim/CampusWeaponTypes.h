#pragma once

#include "CoreMinimal.h"
#include "CampusWeaponTypes.generated.h"

UENUM(BlueprintType)
enum class ECampusWeaponType : uint8
{
	Fist = 0,
	Pistol = 1,
	Rifle = 2,
	Shotgun = 3,
	RPG = 4
};

UENUM(BlueprintType)
enum class EEnemyArchetype : uint8
{
	Brawler = 0,
	Rusher = 1,
	Shooter = 2,
	Dancer = 3,
	Boss = 4
};

USTRUCT()
struct FWeaponTracer
{
	GENERATED_BODY()

	FVector Start = FVector::ZeroVector;
	FVector End = FVector::ZeroVector;
	FLinearColor Color = FLinearColor(1.f, 0.85f, 0.25f, 1.f);
	float Life = 0.08f;
	float MaxLife = 0.08f;
	float Thickness = 2.5f;
};

USTRUCT()
struct FExplosionRing
{
	GENERATED_BODY()

	FVector Center = FVector::ZeroVector;
	float Radius = 600.f;
	float Life = 0.35f;
	float MaxLife = 0.35f;
	FLinearColor Color = FLinearColor(1.f, 0.45f, 0.1f, 1.f);
};
