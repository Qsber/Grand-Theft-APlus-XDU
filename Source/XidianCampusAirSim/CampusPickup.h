#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CampusPickup.generated.h"

class UStaticMeshComponent;
class USoundBase;

UENUM(BlueprintType)
enum class ECampusPickupType : uint8
{
	CreditCoin = 0,
	HealthCoffee = 1
};

UCLASS()
class XIDIANCAMPUSAIRSIM_API ACampusPickup : public AActor
{
	GENERATED_BODY()

public:
	ACampusPickup();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pickup")
	UStaticMeshComponent* MeshComp;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pickup")
	ECampusPickupType PickupType = ECampusPickupType::CreditCoin;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pickup")
	float Value = 1.0f;

	void InitPickup(ECampusPickupType Type, float InValue, const FVector& LaunchVel);

protected:
	FVector Velocity = FVector::ZeroVector;
	float GroundZ = 0.f;
	float Age = 0.f;
	float SpinSpeed = 200.f;
	bool bSettled = false;

	UPROPERTY()
	class UStaticMesh* CoinMesh = nullptr;
	UPROPERTY()
	class UStaticMesh* CoffeeMesh = nullptr;
	UPROPERTY()
	USoundBase* CoinSound = nullptr;
};
