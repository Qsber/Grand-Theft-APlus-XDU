#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "CampusWeaponTypes.h"
#include "CampusCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UStaticMeshComponent;
class UStaticMesh;
class UAnimSequence;
class USoundBase;
class ACampusEnemy;

USTRUCT()
struct FFloatingCombatText
{
	GENERATED_BODY()

	FVector WorldLoc = FVector::ZeroVector;
	FString Text;
	FLinearColor Color = FLinearColor::White;
	float Life = 1.f;
	float MaxLife = 1.f;
};

UCLASS()
class XIDIANCAMPUSAIRSIM_API ACampusCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ACampusCharacter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual void OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode = 0) override;
	virtual void TeleportSucceeded(bool bIsATest) override;
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	USpringArmComponent* CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	UCameraComponent* FollowCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	UCameraComponent* AimCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bike")
	UStaticMeshComponent* BikeMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weapon")
	UStaticMeshComponent* WeaponMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats")
	float MaxHP = 100.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats")
	float CurrentHP = 100.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats")
	float MaxArmor = 50.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats")
	float Armor = 50.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats")
	float Energy = 100.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats")
	float Credits = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats")
	int32 WantedStars = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats")
	bool bIsPlayerDead = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "State")
	bool bRidingBike = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "State")
	bool bDancing = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "State")
	bool bShowFullMap = false;
	float CampusMapZoom = 1.f;
	FVector2D CampusMapCenter = FVector2D(0.5f, 0.5f);
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "State")
	bool bShowWeaponWheel = false;
	bool bShowSettings = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weapon")
	ECampusWeaponType CurrentWeapon = ECampusWeaponType::Pistol;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat")
	float ExecuteRange = 920.f;

	float MuzzleFlashTimer = 0.f;
	FVector MuzzleFlashWorldPos = FVector::ZeroVector;
	float ScreenFlashAlpha = 0.f;
	FLinearColor ScreenFlashColor = FLinearColor::Red;
	float ExecuteBurstTimer = 0.f;
	TArray<FFloatingCombatText> FloatingTexts;
	TArray<FWeaponTracer> Tracers;
	TArray<FExplosionRing> Explosions;

	void PrepareForFinale();
	void ApplyFinaleDefeat();
	void SitForFinale();
	void ToggleSettings();
	void ReturnToTitle();
	void ExitToDesktop();
	bool CanShowDefeatScreen() const { return bIsPlayerDead && DeathPoseTime >= DeathPoseDuration; }
	void ApplyPlayerDamage(float Amount, const FVector& HitFrom);
	void HealPlayer(float Amount);
	float AddCredits(float Amount);
	void AddWantedHeat(int32 Delta);
	void AddFloatingText(const FVector& WorldLoc, const FString& Text, const FLinearColor& Color, float Duration = 1.0f);
	void NotifyExplosionVisual(const FVector& Center, float Radius);
	void SelectWeapon(ECampusWeaponType NewWeapon);
	bool IsAiming() const { return bAiming; }
	int32 GetMagazineRounds() const;
	int32 GetMagazineCapacity() const;
	int32 GetReserveRounds() const;
	bool IsReloading() const;
	FString GetWeaponName(ECampusWeaponType W) const;
	ACampusEnemy* FindExecutableEnemy() const;

protected:
	void MoveForward(float Value);
	void MoveRight(float Value);
	void Turn(float Value);
	void LookUp(float Value);
	void ZoomIn();
	void ZoomOut();
	void StartSprint();
	void StopSprint();
	void DoJump();
	void ToggleFlight();
	void StopFlight();
	void StopFlightSpin();
	void UpdateFlight(float DeltaSeconds);
	void ToggleBike();
	void StudyRefresh();
	void ToggleFullMap();
	void ToggleWeaponWheel();
	void StartFire();
	void StopFire();
	void DoPrimaryAction();
	void StartAim();
	void StopAim();
	void SetAimCameraActive(bool bActive);
	void DefeatPlayer(bool bSlowWorld = true);
	void UpdateDeathPose(float RealDelta);
	void SyncModalInput();
	void ReloadOrRevive();
	void Revive();
	void ResetMagazines();
	void FireCurrentWeapon();
	void DoMeleeCombo();
	void DoSpinAttack();
	void DoExecute();
	void CycleWeapon();
	void SelectWeapon0() { SelectWeapon(ECampusWeaponType::Fist); }
	void SelectWeapon1() { SelectWeapon(ECampusWeaponType::Pistol); }
	void SelectWeapon2() { SelectWeapon(ECampusWeaponType::Rifle); }
	void SelectWeapon3() { SelectWeapon(ECampusWeaponType::Shotgun); }
	void SelectWeapon4() { SelectWeapon(ECampusWeaponType::RPG); }
	void TravelF1();
	void TravelF2();
	void TravelF3();
	void TravelF4();
	void SummonMoreEnemies();
	void ToggleCursorMode();
	void MenuUp();
	void MenuDown();
	void MenuConfirm();
	void RestoreTimeDilation();
	void UpdateMovementSpeed();
	void UpdateWeaponMeshTransform();
	void SetCharAnim(UAnimSequence* Seq, bool bLoop, float PlayRate = 1.f);
	void SpawnTracer(const FVector& Start, const FVector& End, const FLinearColor& Col, float Thick = 2.6f, float Dur = 0.09f);

	UPROPERTY() UAnimSequence* AnimIdle = nullptr;
	UPROPERTY() UAnimSequence* AnimWalk = nullptr;
	UPROPERTY() UAnimSequence* AnimRun = nullptr;
	UPROPERTY() UAnimSequence* AnimJump = nullptr;
	UPROPERTY() UAnimSequence* AnimAttack1 = nullptr;
	UPROPERTY() UAnimSequence* AnimAttack2 = nullptr;
	UPROPERTY() UAnimSequence* AnimAttack3 = nullptr;
	UPROPERTY() UAnimSequence* AnimSpinAttack = nullptr;
	UPROPERTY() UAnimSequence* AnimExecute = nullptr;
	UPROPERTY() UAnimSequence* AnimShoot = nullptr;
	UPROPERTY() UAnimSequence* AnimDance = nullptr;
	UPROPERTY() UAnimSequence* AnimBike = nullptr;
	UPROPERTY() UAnimSequence* CurrentAnim = nullptr;

	UPROPERTY() UStaticMesh* MeshPistol = nullptr;
	UPROPERTY() UStaticMesh* MeshRifle = nullptr;
	UPROPERTY() UStaticMesh* MeshShotgun = nullptr;
	UPROPERTY() UStaticMesh* MeshRPG = nullptr;

	UPROPERTY() USoundBase* SfxPistol = nullptr;
	UPROPERTY() USoundBase* SfxRifle = nullptr;
	UPROPERTY() USoundBase* SfxShotgun = nullptr;
	UPROPERTY() USoundBase* SfxRpgFire = nullptr;
	UPROPERTY() USoundBase* SfxPunch = nullptr;
	UPROPERTY() USoundBase* SfxExecute = nullptr;
	UPROPERTY() USoundBase* SfxBikeBell = nullptr;

	static constexpr float FlightTakeoffDuration = .52f;
	float FlightTakeoffTimer = 0.f;
	float FlightSpinYaw = 0.f;
	bool bFlightSpinning = false;
	TOptional<float> FallPeakZ;
	static constexpr float DeathPoseDuration = 1.65f;
	float DeathPoseTime = 0.f;
	bool bDeathSlowMotion = false;
	bool bAiming = false;
	static constexpr int32 WeaponSlotCount = static_cast<int32>(ECampusWeaponType::RPG) + 1;
	int32 MagazineRounds[WeaponSlotCount] = {};
	int32 ReserveRounds[WeaponSlotCount] = {};
	float ReloadTimeRemaining[WeaponSlotCount] = {};
	bool bSprinting = false;
	bool bCursorVisible = false;
	bool bFireHeld = false;
	int32 ComboStep = 0;
	float ComboResetTimer = 0.f;
	float ActionAnimTimer = 0.f;
	float FireCooldown = 0.f;
	float SpinAtkCooldown = 0.f;
	float ExecuteFlashHold = 0.f;
	float WantedDecayTimer = 0.f;
	float HitStopTimer = 0.f;
	float BaseMeshYaw = -90.f;
	float BaseMeshZ = -76.f;
	FVector BaseBikeRelLoc = FVector(0.f, 0.f, -76.f);
};
