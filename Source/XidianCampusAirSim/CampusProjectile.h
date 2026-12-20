#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CampusProjectile.generated.h"

class UStaticMeshComponent;
class USphereComponent;
class USoundBase;

UCLASS()
class XIDIANCAMPUSAIRSIM_API ACampusProjectile : public AActor
{
	GENERATED_BODY()

public:
	ACampusProjectile();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Projectile")
	USphereComponent* CollisionSphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Projectile")
	UStaticMeshComponent* MeshComp;

	bool bIsEnemyOrb = false;
	FVector MoveDir = FVector::ForwardVector;
	float Speed = 2400.f;
	float Damage = 88.f;
	float SplashRadius = 650.f;
	float LifeLeft = 4.5f;

	void InitRocket(const FVector& Dir, AActor* InInstigator, float InDamage = 92.f);
	void InitEnemyOrb(const FVector& Dir, AActor* InInstigator, float InDamage = 11.f);

protected:
	void ExplodeAt(const FVector& HitPos);

	UPROPERTY()
	AActor* ShooterActor = nullptr;
	UPROPERTY()
	class UStaticMesh* RocketMesh = nullptr;
	UPROPERTY()
	USoundBase* ExplosionSound = nullptr;
	float Age = 0.f;
};
