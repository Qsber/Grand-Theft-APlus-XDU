#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "CampusWeaponTypes.h"
#include "CampusEnemy.generated.h"

class UAnimSequence;
class UMaterialInstanceDynamic;

UENUM(BlueprintType)
enum class EEnemyAIState : uint8
{
	Patrol = 0,
	Dance = 1,
	Chase = 2,
	Strafe = 3,
	Telegraph = 4,
	Attack = 5,
	Flee = 6,
	Taunt = 7,
	Dead = 8
};

UCLASS()
class XIDIANCAMPUSAIRSIM_API ACampusEnemy : public ACharacter
{
	GENERATED_BODY()

public:
	ACampusEnemy();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	EEnemyArchetype Archetype = EEnemyArchetype::Brawler;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat")
	EEnemyAIState AIState = EEnemyAIState::Patrol;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat")
	float MaxHP = 100.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat")
	float CurrentHP = 100.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat")
	bool bIsDead = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat")
	bool bIsExecutingVictim = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float ExecuteThreshold = 50.f;

	static float GetArchetypeScale(EEnemyArchetype Type) { return Type == EEnemyArchetype::Boss ? 6.f : 1.f; }
	void InitArchetype(EEnemyArchetype InType);
	void PlayFinalePose(bool bStrike);
	void PlayFinaleFall();
	FString GetDisplayName() const;
	FLinearColor GetBlipColor() const;
	bool CanBeExecuted() const { return !bIsDead && Archetype != EEnemyArchetype::Boss && CurrentHP < ExecuteThreshold; }
	void ApplyGameDamage(float Amount, const FVector& HitFrom, bool bIsExecute, float KnockbackStrength = 520.f);
	FVector GetHeadWorldPos() const;

protected:
	void SetEnemyAnim(UAnimSequence* Seq, bool bLoop, float PlayRate = 1.f);
	void UpdateTint();
	void SpawnLoot(bool bWasExecute);

	UPROPERTY()
	UAnimSequence* AnimIdle = nullptr;
	UPROPERTY()
	UAnimSequence* AnimWalk = nullptr;
	UPROPERTY()
	UAnimSequence* AnimRun = nullptr;
	UPROPERTY()
	UAnimSequence* AnimJump = nullptr;
	UPROPERTY()
	UAnimSequence* AnimAttack1 = nullptr;
	UPROPERTY()
	UAnimSequence* AnimAttack2 = nullptr;
	UPROPERTY()
	UAnimSequence* AnimDance = nullptr;
	UPROPERTY()
	UAnimSequence* AnimShoot = nullptr;

	UPROPERTY()
	UAnimSequence* CurrentAnim = nullptr;

	UPROPERTY()
	TArray<UMaterialInstanceDynamic*> DynMats;

	FLinearColor BaseTint = FLinearColor(1.0f, 0.45f, 0.42f, 1.f);
	FLinearColor BaseGlow = FLinearColor(0.24f, 0.02f, 0.02f, 1.f);
	float BaseMoveSpeed = 290.f;
	float AttackDamage = 9.f;
	float AttackRange = 175.f;
	float StrafeDir = 1.f;

	FVector HomeLocation = FVector::ZeroVector;
	FVector PatrolTarget = FVector::ZeroVector;
	float PatrolTimer = 0.f;
	float StateTimer = 0.f;
	float AttackCooldown = 0.f;
	float TelegraphTimer = 0.f;
	float AttackAnimTimer = 0.f;
	float HitFlashTimer = 0.f;
	float DeathTimer = 0.f;
	bool bFinaleFall = false;
	bool bProvoked = false;
	bool bHasFledOnce = false;
	FVector DeathSpinRate = FVector::ZeroVector;
	float MeshYawOffset = -90.f;
	float ScaleMul = 1.0f;
};
