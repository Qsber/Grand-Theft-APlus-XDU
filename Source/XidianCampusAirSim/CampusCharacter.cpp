#include "CampusCharacter.h"
#include "CampusEnemy.h"
#include "CampusGameMode.h"
#include "CampusProjectile.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"

ACampusCharacter::ACampusCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(36.f, 76.f);
	GetCapsuleComponent()->SetCollisionProfileName(TEXT("Pawn"));
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	// Imported campus meshes have coarse collision hulls that span open plazas.
	GetCapsuleComponent()->bTraceComplexOnMove = true;

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 680.f, 0.f);
	Move->JumpZVelocity = 540.f;
	Move->AirControl = 0.38f;
	Move->MaxWalkSpeed = 490.f;
	Move->MaxFlySpeed = 880.f;
	Move->BrakingDecelerationFlying = 900.f;
	Move->GravityScale = 1.2f;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 460.f;
	CameraBoom->SocketOffset = FVector(0.f, 38.f, 102.f); // Slight GTA over-shoulder framing!
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bDoCollisionTest = false;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	AimCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("AimCamera"));
	AimCamera->SetupAttachment(RootComponent);
	AimCamera->SetRelativeLocation(FVector(0.f, 0.f, 68.f));
	AimCamera->bUsePawnControlRotation = true;
	AimCamera->FieldOfView = 62.f;
	AimCamera->SetAutoActivate(false);

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> MeshAsset(TEXT("/Game/CampusGame/Character/SK_Xixiaodian"));
	if (MeshAsset.Succeeded())
	{
		GetMesh()->SetSkeletalMesh(MeshAsset.Object);
		GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, BaseMeshZ));
		GetMesh()->SetRelativeRotation(FRotator(0.f, BaseMeshYaw, 0.f));
		GetMesh()->SetRelativeScale3D(FVector(100.f));
		GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	BikeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BikeMesh"));
	BikeMesh->SetupAttachment(RootComponent);
	BikeMesh->SetRelativeLocation(BaseBikeRelLoc);
	BikeMesh->SetRelativeRotation(FRotator(0.f, BaseMeshYaw, 0.f));
	BikeMesh->SetRelativeScale3D(FVector(100.f));
	BikeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BikeMesh->SetVisibility(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> BikeAsset(TEXT("/Game/CampusGame/Bike/SM_CampusBike"));
	if (BikeAsset.Succeeded()) BikeMesh->SetStaticMesh(BikeAsset.Object);

	WeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeaponMesh"));
	WeaponMesh->SetupAttachment(RootComponent);
	WeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WeaponMesh->SetCastShadow(false);
	WeaponMesh->SetRelativeScale3D(FVector(82.f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> PistolA(TEXT("/Game/CampusGame/Props/SM_Gun_Pistol"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> RifleA(TEXT("/Game/CampusGame/Props/SM_Gun_Rifle"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ShotA(TEXT("/Game/CampusGame/Props/SM_Gun_Shotgun"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> RpgA(TEXT("/Game/CampusGame/Props/SM_Gun_RPG"));
	if (PistolA.Succeeded()) MeshPistol = PistolA.Object;
	if (RifleA.Succeeded())  MeshRifle = RifleA.Object;
	if (ShotA.Succeeded())   MeshShotgun = ShotA.Object;
	if (RpgA.Succeeded())    MeshRPG = RpgA.Object;

	static ConstructorHelpers::FObjectFinder<UAnimSequence> IdleA(TEXT("/Game/CampusGame/Character/Anims/Anim_Idle"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> WalkA(TEXT("/Game/CampusGame/Character/Anims/Anim_Walk"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> RunA(TEXT("/Game/CampusGame/Character/Anims/Anim_Run"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> JumpA(TEXT("/Game/CampusGame/Character/Anims/Anim_Jump"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Atk1A(TEXT("/Game/CampusGame/Character/Anims/Anim_Attack1"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Atk2A(TEXT("/Game/CampusGame/Character/Anims/Anim_Attack2"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Atk3A(TEXT("/Game/CampusGame/Character/Anims/Anim_Attack3"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> SpinA(TEXT("/Game/CampusGame/Character/Anims/Anim_SpinAttack"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> ExecA(TEXT("/Game/CampusGame/Character/Anims/Anim_Execute"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> ShootA(TEXT("/Game/CampusGame/Character/Anims/Anim_Shoot"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> DanceA(TEXT("/Game/CampusGame/Character/Anims/Anim_Dance"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> BikeA(TEXT("/Game/CampusGame/Character/Anims/Anim_Bike"));

	if (IdleA.Succeeded())  AnimIdle = IdleA.Object;
	if (WalkA.Succeeded())  AnimWalk = WalkA.Object;
	if (RunA.Succeeded())   AnimRun = RunA.Object;
	if (JumpA.Succeeded())  AnimJump = JumpA.Object;
	if (Atk1A.Succeeded())  AnimAttack1 = Atk1A.Object;
	if (Atk2A.Succeeded())  AnimAttack2 = Atk2A.Object;
	if (Atk3A.Succeeded())  AnimAttack3 = Atk3A.Object;
	if (SpinA.Succeeded())  AnimSpinAttack = SpinA.Object;
	if (ExecA.Succeeded())  AnimExecute = ExecA.Object;
	if (ShootA.Succeeded()) AnimShoot = ShootA.Object;
	if (DanceA.Succeeded()) AnimDance = DanceA.Object;
	if (BikeA.Succeeded())  AnimBike = BikeA.Object;

	static ConstructorHelpers::FObjectFinder<USoundBase> SPistol(TEXT("/Game/CampusGame/SFX/sfx_pistol"));
	static ConstructorHelpers::FObjectFinder<USoundBase> SRifle(TEXT("/Game/CampusGame/SFX/sfx_rifle"));
	static ConstructorHelpers::FObjectFinder<USoundBase> SShotgun(TEXT("/Game/CampusGame/SFX/sfx_shotgun"));
	static ConstructorHelpers::FObjectFinder<USoundBase> SRpg(TEXT("/Game/CampusGame/SFX/sfx_rpg_fire"));
	static ConstructorHelpers::FObjectFinder<USoundBase> SPunch(TEXT("/Game/CampusGame/SFX/sfx_punch"));
	static ConstructorHelpers::FObjectFinder<USoundBase> SExec(TEXT("/Game/CampusGame/SFX/sfx_execute"));
	static ConstructorHelpers::FObjectFinder<USoundBase> SBell(TEXT("/Game/CampusGame/SFX/sfx_bike_bell"));
	if (SPistol.Succeeded())  SfxPistol = SPistol.Object;
	if (SRifle.Succeeded())   SfxRifle = SRifle.Object;
	if (SShotgun.Succeeded()) SfxShotgun = SShotgun.Object;
	if (SRpg.Succeeded())     SfxRpgFire = SRpg.Object;
	if (SPunch.Succeeded())   SfxPunch = SPunch.Object;
	if (SExec.Succeeded())    SfxExecute = SExec.Object;
	if (SBell.Succeeded())    SfxBikeBell = SBell.Object;
}

void ACampusCharacter::BeginPlay()
{
	Super::BeginPlay();
	CurrentHP = MaxHP;
	Armor = MaxArmor;
	Energy = 100.f;
	ResetMagazines();
	SelectWeapon(ECampusWeaponType::Fist);

	// Align camera strictly behind player facing -Y (D/C Teaching Buildings & squad directly ahead!)
	SetActorRotation(FRotator(0.f, -90.f, 0.f));
	if (APlayerController* PC = Cast<APlayerController>(Controller))
	{
		PC->SetControlRotation(FRotator(-6.f, -90.f, 0.f));
	}

	SetCharAnim(AnimIdle, true, 1.f);
	UpdateWeaponMeshTransform();
	UE_LOG(LogTemp, Warning, TEXT("XXD_WEAPON_STATE vis=%d mesh=%s loc=%s"),
		WeaponMesh && WeaponMesh->IsVisible() ? 1 : 0,
		WeaponMesh && WeaponMesh->GetStaticMesh() ? *WeaponMesh->GetStaticMesh()->GetName() : TEXT("NULL"),
		WeaponMesh ? *WeaponMesh->GetComponentLocation().ToString() : TEXT("NONE"));
}

void ACampusCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	check(PlayerInputComponent);

	PlayerInputComponent->BindAxis(TEXT("MoveForward"), this, &ACampusCharacter::MoveForward);
	PlayerInputComponent->BindAxis(TEXT("MoveRight"), this, &ACampusCharacter::MoveRight);
	PlayerInputComponent->BindAxis(TEXT("Turn"), this, &ACampusCharacter::Turn);
	PlayerInputComponent->BindAxis(TEXT("LookUp"), this, &ACampusCharacter::LookUp);

	PlayerInputComponent->BindKey(EKeys::LeftShift, IE_Pressed, this, &ACampusCharacter::StartSprint);
	PlayerInputComponent->BindKey(EKeys::LeftShift, IE_Released, this, &ACampusCharacter::StopSprint);
	PlayerInputComponent->BindKey(EKeys::RightShift, IE_Pressed, this, &ACampusCharacter::StartSprint);
	PlayerInputComponent->BindKey(EKeys::RightShift, IE_Released, this, &ACampusCharacter::StopSprint);
	PlayerInputComponent->BindKey(EKeys::SpaceBar, IE_Pressed, this, &ACampusCharacter::DoJump);
	PlayerInputComponent->BindKey(EKeys::V, IE_Pressed, this, &ACampusCharacter::ToggleFlight);
	PlayerInputComponent->BindKey(EKeys::P, IE_Pressed, this, &ACampusCharacter::StopFlightSpin);
	PlayerInputComponent->BindKey(EKeys::E, IE_Pressed, this, &ACampusCharacter::ToggleBike);
	PlayerInputComponent->BindKey(EKeys::F, IE_Pressed, this, &ACampusCharacter::StudyRefresh);
	PlayerInputComponent->BindKey(EKeys::M, IE_Pressed, this, &ACampusCharacter::ToggleFullMap).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::B, IE_Pressed, this, &ACampusCharacter::ToggleWeaponWheel);
	PlayerInputComponent->BindKey(EKeys::C, IE_Pressed, this, &ACampusCharacter::CycleWeapon);
	PlayerInputComponent->BindKey(EKeys::One, IE_Pressed, this, &ACampusCharacter::SelectWeapon0);
	PlayerInputComponent->BindKey(EKeys::Two, IE_Pressed, this, &ACampusCharacter::SelectWeapon1);
	PlayerInputComponent->BindKey(EKeys::Three, IE_Pressed, this, &ACampusCharacter::SelectWeapon2);
	PlayerInputComponent->BindKey(EKeys::Four, IE_Pressed, this, &ACampusCharacter::SelectWeapon3);
	PlayerInputComponent->BindKey(EKeys::Five, IE_Pressed, this, &ACampusCharacter::SelectWeapon4);
	PlayerInputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &ACampusCharacter::StartFire);
	PlayerInputComponent->BindKey(EKeys::LeftMouseButton, IE_Released, this, &ACampusCharacter::StopFire);
	PlayerInputComponent->BindKey(EKeys::J, IE_Pressed, this, &ACampusCharacter::DoPrimaryAction);
	PlayerInputComponent->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &ACampusCharacter::StartAim);
	PlayerInputComponent->BindKey(EKeys::RightMouseButton, IE_Released, this, &ACampusCharacter::StopAim);
	PlayerInputComponent->BindKey(EKeys::K, IE_Pressed, this, &ACampusCharacter::DoSpinAttack);
	PlayerInputComponent->BindKey(EKeys::Q, IE_Pressed, this, &ACampusCharacter::DoExecute);
	PlayerInputComponent->BindKey(EKeys::G, IE_Pressed, this, &ACampusCharacter::SummonMoreEnemies);
	PlayerInputComponent->BindKey(EKeys::R, IE_Pressed, this, &ACampusCharacter::ReloadOrRevive);
	PlayerInputComponent->BindKey(EKeys::F1, IE_Pressed, this, &ACampusCharacter::TravelF1);
	PlayerInputComponent->BindKey(EKeys::F2, IE_Pressed, this, &ACampusCharacter::TravelF2);
	PlayerInputComponent->BindKey(EKeys::F3, IE_Pressed, this, &ACampusCharacter::TravelF3);
	PlayerInputComponent->BindKey(EKeys::F4, IE_Pressed, this, &ACampusCharacter::TravelF4);
	PlayerInputComponent->BindKey(EKeys::MouseScrollUp, IE_Pressed, this, &ACampusCharacter::ZoomIn);
	PlayerInputComponent->BindKey(EKeys::MouseScrollDown, IE_Pressed, this, &ACampusCharacter::ZoomOut);
	PlayerInputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &ACampusCharacter::ToggleCursorMode);
	PlayerInputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ACampusCharacter::ToggleSettings).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::Up, IE_Pressed, this, &ACampusCharacter::MenuUp);
	PlayerInputComponent->BindKey(EKeys::Down, IE_Pressed, this, &ACampusCharacter::MenuDown);
	PlayerInputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &ACampusCharacter::MenuConfirm);
}

static ACampusGameMode* GetCGM(const AActor* A)
{
	return Cast<ACampusGameMode>(UGameplayStatics::GetGameMode(A));
}

void ACampusCharacter::MenuUp()
{
	if (ACampusGameMode* GM = GetCGM(this))
	{
		if (GM->bInTitleScreen) GM->TitleMenuIndex = (GM->TitleMenuIndex + 4) % 5;
	}
}

void ACampusCharacter::MenuDown()
{
	if (ACampusGameMode* GM = GetCGM(this))
	{
		if (GM->bInTitleScreen) GM->TitleMenuIndex = (GM->TitleMenuIndex + 1) % 5;
	}
}

void ACampusCharacter::MenuConfirm()
{
	if (ACampusGameMode* GM = GetCGM(this))
	{
		if (GM->bInIntroCutscene) { GM->FinishIntroCutscene(); return; }
		if (!GM->bInTitleScreen) return;
		GM->StartIntroCutscene();
	}
}

FString ACampusCharacter::GetWeaponName(ECampusWeaponType W) const
{
	switch (W)
	{
	case ECampusWeaponType::Fist:    return TEXT("拳脚连击");
	case ECampusWeaponType::Pistol:  return TEXT("教务点名手枪");
	case ECampusWeaponType::Rifle:   return TEXT("高数连发步枪");
	case ECampusWeaponType::Shotgun: return TEXT("答辩喷子");
	case ECampusWeaponType::RPG:     return TEXT("绩点清零RPG");
	default: return TEXT("未知");
	}
}

void ACampusCharacter::SelectWeapon(ECampusWeaponType NewWeapon)
{
	if (const auto* GM = GetCGM(this))
	{
		if (GM->IsFinaleCinematic() || GM->HasFinaleEnded()) return;
	}
	if (NewWeapon == ECampusWeaponType::Fist) StopAim();
	if (NewWeapon != CurrentWeapon) ReloadTimeRemaining[static_cast<int32>(CurrentWeapon)] = 0.f;
	CurrentWeapon = NewWeapon;
	if (!WeaponMesh) return;
	switch (NewWeapon)
	{
	case ECampusWeaponType::Pistol:  WeaponMesh->SetStaticMesh(MeshPistol);  WeaponMesh->SetWorldScale3D(FVector(142.f)); break;
	case ECampusWeaponType::Rifle:   WeaponMesh->SetStaticMesh(MeshRifle);   WeaponMesh->SetWorldScale3D(FVector(118.f)); break;
	case ECampusWeaponType::Shotgun: WeaponMesh->SetStaticMesh(MeshShotgun); WeaponMesh->SetWorldScale3D(FVector(118.f)); break;
	case ECampusWeaponType::RPG:     WeaponMesh->SetStaticMesh(MeshRPG);     WeaponMesh->SetWorldScale3D(FVector(112.f)); break;
	default: WeaponMesh->SetStaticMesh(nullptr); break;
	}
	WeaponMesh->SetVisibility(NewWeapon != ECampusWeaponType::Fist && !bRidingBike && !bDancing);
	if (ACampusGameMode* GM = GetCGM(this))
	{
		if (!GM->IsGameplayBlocked())
		{
			AddFloatingText(GetActorLocation() + FVector(0, 0, 128.f), GetWeaponName(NewWeapon), FLinearColor(0.24f, 0.92f, 1.f, 1.f), 0.9f);
		}
	}
}

void ACampusCharacter::CycleWeapon()
{
	const int32 Next = (static_cast<int32>(CurrentWeapon) + 1) % 5;
	SelectWeapon(static_cast<ECampusWeaponType>(Next));
}

void ACampusCharacter::SyncModalInput()
{
	if (APlayerController* PC = Cast<APlayerController>(Controller))
	{
		const bool bPause = bShowSettings || bShowFullMap;
		if (UGameplayStatics::IsGamePaused(this) != bPause) PC->SetPause(bPause);
		const auto* GM = GetCGM(this);
		PC->bShowMouseCursor = bPause || bShowWeaponWheel || bCursorVisible || (GM && GM->bInTitleScreen);
		if (PC->bShowMouseCursor)
		{
			FInputModeGameAndUI Mode;
			Mode.SetHideCursorDuringCapture(false);
			PC->SetInputMode(Mode);
		}
		else
		{
			PC->SetInputMode(FInputModeGameOnly());
		}
	}
}

void ACampusCharacter::ToggleSettings()
{
	bFireHeld = false;
	StopAim();
	bShowFullMap = false;
	bShowWeaponWheel = false;
	bShowSettings = !bShowSettings;
	SyncModalInput();
}

void ACampusCharacter::ReturnToTitle()
{
	if (!bShowSettings) return;
	bShowSettings = false;
	SyncModalInput();
	RestoreTimeDilation();
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)), true, TEXT("ShowTitle"));
}

void ACampusCharacter::ExitToDesktop()
{
	if (!bShowSettings) return;
	UKismetSystemLibrary::QuitGame(this, Cast<APlayerController>(Controller), EQuitPreference::Quit, false);
}

void ACampusCharacter::ToggleFullMap()
{
	if (bIsPlayerDead || bShowSettings) return;
	if (const auto* GM = GetCGM(this)) if (GM->IsGameplayBlocked()) return;

	bFireHeld = false;
	StopAim();
	bShowFullMap = !bShowFullMap;
	if (bShowFullMap)
	{
		CampusMapZoom = 1.f;
		CampusMapCenter = FVector2D(.5f, .5f);
		bShowWeaponWheel = false;
	}
	SyncModalInput();
}

void ACampusCharacter::ToggleWeaponWheel()
{
	if (bIsPlayerDead || bShowSettings || bShowFullMap) return;
	if (const auto* GM = GetCGM(this)) if (GM->IsGameplayBlocked()) return;
	bFireHeld = false;
	StopAim();
	bShowWeaponWheel = !bShowWeaponWheel;
	SyncModalInput();
}

void ACampusCharacter::TravelF1() { if (auto* GM = GetCGM(this)) if (!GM->IsGameplayBlocked()) GM->FastTravelTo(1); }
void ACampusCharacter::TravelF2() { if (auto* GM = GetCGM(this)) if (!GM->IsGameplayBlocked()) GM->FastTravelTo(2); }
void ACampusCharacter::TravelF3() { if (auto* GM = GetCGM(this)) if (!GM->IsGameplayBlocked()) GM->FastTravelTo(3); }
void ACampusCharacter::TravelF4() { if (auto* GM = GetCGM(this)) if (!GM->IsGameplayBlocked()) GM->FastTravelTo(4); }

void ACampusCharacter::MoveForward(float Value)
{
	if (auto* GM = GetCGM(this)) if (GM->IsGameplayBlocked()) return;
	if (bIsPlayerDead || bShowFullMap || !Controller || FMath::Abs(Value) < 0.01f) return;
	if (bDancing && FMath::Abs(Value) > 0.2f) bDancing = false;
	const FRotator YawRot(0.f, Controller->GetControlRotation().Yaw, 0.f);
	AddMovementInput(FRotationMatrix(YawRot).GetUnitAxis(EAxis::X), Value);
}

void ACampusCharacter::MoveRight(float Value)
{
	if (auto* GM = GetCGM(this)) if (GM->IsGameplayBlocked()) return;
	if (bIsPlayerDead || bShowFullMap || !Controller || FMath::Abs(Value) < 0.01f) return;
	if (bDancing && FMath::Abs(Value) > 0.2f) bDancing = false;
	const FRotator YawRot(0.f, Controller->GetControlRotation().Yaw, 0.f);
	AddMovementInput(FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y), Value);
}

void ACampusCharacter::Turn(float Value)
{
	if (auto* GM = GetCGM(this)) if (GM->IsGameplayBlocked()) return;
	if (!bCursorVisible && !bShowWeaponWheel && !bShowFullMap) AddControllerYawInput(Value);
}

void ACampusCharacter::LookUp(float Value)
{
	if (auto* GM = GetCGM(this)) if (GM->IsGameplayBlocked()) return;
	if (!bCursorVisible && !bShowWeaponWheel && !bShowFullMap) AddControllerPitchInput(Value);
}

void ACampusCharacter::ZoomIn()  {
 if (bShowFullMap) { CampusMapZoom = FMath::Min(6.f, CampusMapZoom * 1.35f); return; } CameraBoom->TargetArmLength = FMath::Clamp(CameraBoom->TargetArmLength - 45.f, 220.f, 980.f); }
void ACampusCharacter::ZoomOut() {
 if (bShowFullMap) { CampusMapZoom = FMath::Max(1.f, CampusMapZoom / 1.35f); return; } CameraBoom->TargetArmLength = FMath::Clamp(CameraBoom->TargetArmLength + 45.f, 220.f, 980.f); }

void ACampusCharacter::UpdateMovementSpeed()
{
	float Spd = 490.f;
	if (bRidingBike) Spd = bSprinting ? 1420.f : 980.f;
	else if (bSprinting && Energy > 5.f) Spd = 840.f;
	GetCharacterMovement()->MaxWalkSpeed = Spd;
}

void ACampusCharacter::StartSprint() { bSprinting = true; UpdateMovementSpeed(); }
void ACampusCharacter::StopSprint()  { bSprinting = false; UpdateMovementSpeed(); }

void ACampusCharacter::DoJump()
{
	if (auto* GM = GetCGM(this))
	{
		if (GM->bInIntroCutscene) { GM->FinishIntroCutscene(); return; }
		if (GM->bInTitleScreen) { MenuConfirm(); return; }
		if (GM->IsGameplayBlocked()) return;
	}
	if (bIsPlayerDead || bShowFullMap || GetCharacterMovement()->IsFlying()) return;
	bDancing = false;
	Jump();
}

void ACampusCharacter::ToggleFlight()
{
	if (const auto* GM = GetCGM(this))
	{
		if (GM->IsGameplayBlocked()) return;
	}
	if (bIsPlayerDead || bShowFullMap || bShowWeaponWheel) return;
	if (GetCharacterMovement()->IsFlying())
	{
		StopFlight();
		return;
	}

	FallPeakZ.Reset();
	bFlightSpinning = true;
	FlightSpinYaw = 0.f;
	bDancing = false;
	bRidingBike = false;
	BikeMesh->SetVisibility(false);
	WeaponMesh->SetVisibility(CurrentWeapon != ECampusWeaponType::Fist);
	UpdateMovementSpeed();
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	FlightTakeoffTimer = FlightTakeoffDuration;
	ActionAnimTimer = 0.f;
	CurrentAnim = nullptr;
	SetCharAnim(AnimJump, false, 1.35f);
}

void ACampusCharacter::StopFlight()
{
	FlightTakeoffTimer = 0.f;
	StopFlightSpin();
	if (GetCharacterMovement()->IsFlying())
	{
		GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	}
	GetMesh()->SetRelativeRotation(FRotator(0.f, BaseMeshYaw, 0.f));
	CurrentAnim = nullptr;
}

void ACampusCharacter::StopFlightSpin()
{
	bFlightSpinning = false;
	FlightSpinYaw = 0.f;
}

void ACampusCharacter::TeleportSucceeded(bool bIsATest)
{
	Super::TeleportSucceeded(bIsATest);
	if (bIsATest) return;
	FallPeakZ.Reset();
	if (GetCharacterMovement()->IsFalling()) FallPeakZ = GetActorLocation().Z;
}

void ACampusCharacter::OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode)
{
	Super::OnMovementModeChanged(PreviousMovementMode, PreviousCustomMode);
	FallPeakZ.Reset();
	if (GetCharacterMovement()->IsFalling()) FallPeakZ = GetActorLocation().Z;
}

void ACampusCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	if (!FallPeakZ.IsSet()) return;
	const float Drop = FallPeakZ.GetValue() - GetActorLocation().Z;
	FallPeakZ.Reset();
	const auto* GM = GetCGM(this);
	if (bIsPlayerDead || (GM && GM->IsGameplayBlocked())) return;

	constexpr float SafeDrop = 400.f;
	constexpr float LethalDrop = 1400.f;
	if (Drop <= SafeDrop) return;
	const float Damage = Drop >= LethalDrop ? CurrentHP
		: MaxHP * FMath::GetMappedRangeValueClamped(FVector2D(SafeDrop, LethalDrop), FVector2D(0.f, .9f), Drop);
	CurrentHP = FMath::Max(0.f, CurrentHP - Damage);
	if (CurrentHP <= 0.f)
	{
		DefeatPlayer();
		return;
	}

	ScreenFlashColor = FLinearColor(1.f, .2f, .23f);
	ScreenFlashAlpha = .22f;
	AddFloatingText(GetActorLocation() + FVector(0.f, 0.f, 122.f),
		FString::Printf(TEXT("摔落 -%.0f HP"), Damage), ScreenFlashColor, 1.1f);
}

void ACampusCharacter::UpdateFlight(float DeltaSeconds)
{
	FlightTakeoffTimer = FMath::Max(0.f, FlightTakeoffTimer - DeltaSeconds);
	const auto* GM = GetCGM(this);
	if (const auto* PC = Cast<APlayerController>(Controller))
	{
		if ((!GM || !GM->IsGameplayBlocked()) && !bShowFullMap && !bShowWeaponWheel)
		{
			const bool bRise = PC->IsInputKeyDown(EKeys::SpaceBar);
			const bool bDescend = PC->IsInputKeyDown(EKeys::LeftControl) || PC->IsInputKeyDown(EKeys::RightControl);
			AddMovementInput(FVector::UpVector, FlightTakeoffTimer > 0.f ? 1.f : float(bRise) - float(bDescend));
		}
	}
	if (ActionAnimTimer > 0.f) return;

	const float TakeoffProgress = 1.f - FlightTakeoffTimer / FlightTakeoffDuration;
	const float Tilt = FMath::Lerp(22.f * FMath::Sin(PI * TakeoffProgress), -13.f, TakeoffProgress);
	const float Bank = FMath::Clamp(FVector::DotProduct(GetVelocity(), GetActorRightVector()) * .025f, -18.f, 18.f);
	if (bFlightSpinning) FlightSpinYaw = FMath::Fmod(FlightSpinYaw + DeltaSeconds * 155.f, 360.f);
	const FQuat Spin(FVector::UpVector, FMath::DegreesToRadians(FlightSpinYaw));
	const FQuat Pitch(FVector::RightVector, FMath::DegreesToRadians(Tilt));
	GetMesh()->SetRelativeRotation(Spin * Pitch * FRotator(0.f, BaseMeshYaw, Bank).Quaternion());

	if (FlightTakeoffTimer <= 0.f && AnimJump)
	{
		if (CurrentAnim != AnimJump) SetCharAnim(AnimJump, false);
		if (UAnimSingleNodeInstance* Animation = GetMesh()->GetSingleNodeInstance())
		{
			Animation->SetPosition(AnimJump->GetPlayLength() * .48f, false);
			Animation->SetPlaying(false);
		}
	}
}

void ACampusCharacter::PrepareForFinale()
{
	StopAim();
	bFireHeld = false;
	ReloadTimeRemaining[static_cast<int32>(CurrentWeapon)] = 0.f;
	bDancing = false;
	bSprinting = false;
	bRidingBike = false;
	bShowFullMap = false;
	bShowWeaponWheel = false;
	bCursorVisible = false;
	BikeMesh->SetVisibility(false);
	StopFlight();
	RestoreTimeDilation();
	HitStopTimer = 0.f;
	UpdateMovementSpeed();
	GetCharacterMovement()->StopMovementImmediately();
	ConsumeMovementInputVector();
	SetCharAnim(AnimIdle, true);
}

void ACampusCharacter::ApplyFinaleDefeat()
{
	DefeatPlayer(false);
	ScreenFlashColor = FLinearColor(1.f, .74f, .24f);
	ScreenFlashAlpha = .62f;
}

void ACampusCharacter::SitForFinale()
{
	PrepareForFinale();
	GetCharacterMovement()->DisableMovement();
	WeaponMesh->SetVisibility(false);
	GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, BaseMeshZ - 16.f));
	GetMesh()->SetRelativeRotation(FRotator(0.f, BaseMeshYaw, 0.f));
	SetCharAnim(AnimBike ? AnimBike : AnimIdle, false);
	if (UAnimSingleNodeInstance* Pose = GetMesh()->GetSingleNodeInstance())
	{
		if (AnimBike) Pose->SetPosition(AnimBike->GetPlayLength() * .26f, false);
		Pose->SetPlaying(false);
	}
}

void ACampusCharacter::ToggleBike()
{
	if (auto* GM = GetCGM(this)) if (GM->IsGameplayBlocked()) return;
	if (bIsPlayerDead || GetCharacterMovement()->IsFlying()) return;
	StopAim();
	bRidingBike = !bRidingBike;
	bDancing = false;
	BikeMesh->SetVisibility(bRidingBike);
	WeaponMesh->SetVisibility(!bRidingBike && CurrentWeapon != ECampusWeaponType::Fist);
	UpdateMovementSpeed();
	if (SfxBikeBell) UGameplayStatics::PlaySound2D(this, SfxBikeBell, 0.7f);
	AddFloatingText(GetActorLocation() + FVector(0, 0, 125.f), bRidingBike ? TEXT("已上车 · 滴滴!") : TEXT("已下车"), FLinearColor(0.3f, 0.94f, 1.f, 1.f), 1.0f);
}

void ACampusCharacter::StudyRefresh()
{
	if (bIsPlayerDead || bShowSettings || bShowFullMap || bShowWeaponWheel) return;
	if (auto* GM = GetCGM(this)) GM->RefreshStudyWave();
}

void ACampusCharacter::StartFire()
{
	if (auto* GM = GetCGM(this))
	{
		if (GM->bInIntroCutscene) { GM->FinishIntroCutscene(); return; }
		if (GM->IsGameplayBlocked()) return;
	}
	if (bShowWeaponWheel || bShowFullMap || bIsPlayerDead) return;
	bFireHeld = true;
	DoPrimaryAction();
}

void ACampusCharacter::StopFire() { bFireHeld = false; }

void ACampusCharacter::DoPrimaryAction()
{
	if (auto* GM = GetCGM(this)) if (GM->IsGameplayBlocked()) return;
	if (bIsPlayerDead || bShowFullMap || bShowWeaponWheel) return;
	if (CurrentWeapon == ECampusWeaponType::Fist || bRidingBike)
	{
		DoMeleeCombo();
	}
	else
	{
		FireCurrentWeapon();
	}
}

void ACampusCharacter::SpawnTracer(const FVector& Start, const FVector& End, const FLinearColor& Col, float Thick, float Dur)
{
	FWeaponTracer T;
	T.Start = Start; T.End = End; T.Color = Col; T.Thickness = Thick; T.Life = Dur; T.MaxLife = Dur;
	Tracers.Add(T);
}

void ACampusCharacter::NotifyExplosionVisual(const FVector& Center, float Radius)
{
	FExplosionRing R;
	R.Center = Center; R.Radius = Radius; R.Life = 0.40f; R.MaxLife = 0.40f;
	R.Color = FLinearColor(1.f, 0.50f, 0.08f, 1.f);
	Explosions.Add(R);
}

namespace
{
constexpr int32 MagazineCapacity[] = { 0, 12, 24, 6, 1 };
constexpr int32 StartingReserve[] = { 0, 108, 216, 48, 15 };
constexpr float ReloadDuration[] = { 0.f, .8f, 1.05f, 1.15f, 1.4f };
}

int32 ACampusCharacter::GetMagazineRounds() const
{
	return MagazineRounds[static_cast<int32>(CurrentWeapon)];
}

int32 ACampusCharacter::GetMagazineCapacity() const
{
	return MagazineCapacity[static_cast<int32>(CurrentWeapon)];
}

int32 ACampusCharacter::GetReserveRounds() const
{
	return ReserveRounds[static_cast<int32>(CurrentWeapon)];
}

bool ACampusCharacter::IsReloading() const
{
	return ReloadTimeRemaining[static_cast<int32>(CurrentWeapon)] > 0.f;
}

void ACampusCharacter::ResetMagazines()
{
	static_assert(UE_ARRAY_COUNT(MagazineCapacity) == WeaponSlotCount, "Each weapon needs a magazine capacity");
	static_assert(UE_ARRAY_COUNT(StartingReserve) == WeaponSlotCount, "Each weapon needs a reserve limit");
	static_assert(UE_ARRAY_COUNT(ReloadDuration) == WeaponSlotCount, "Each weapon needs a reload time");
	for (int32 I = 0; I < WeaponSlotCount; ++I)
	{
		MagazineRounds[I] = MagazineCapacity[I];
		ReserveRounds[I] = StartingReserve[I];
		ReloadTimeRemaining[I] = 0.f;
	}
}

void ACampusCharacter::StartAim()
{
	const auto* GM = GetCGM(this);
	if (bIsPlayerDead || bShowFullMap || bShowWeaponWheel || bCursorVisible || (GM && GM->IsGameplayBlocked())) return;
	if (CurrentWeapon == ECampusWeaponType::Fist || bRidingBike)
	{
		DoSpinAttack();
		return;
	}
	SetAimCameraActive(true);
}

void ACampusCharacter::StopAim()
{
	SetAimCameraActive(false);
}

void ACampusCharacter::SetAimCameraActive(bool bActive)
{
	if (bAiming == bActive) return;
	bAiming = bActive;
	FollowCamera->SetActive(!bAiming);
	AimCamera->SetActive(bAiming);
	GetMesh()->SetOwnerNoSee(bAiming);
	UpdateWeaponMeshTransform();
}

void ACampusCharacter::FireCurrentWeapon()
{
	if (FireCooldown > 0.f) return;
	bDancing = false;

	if (const auto* GM = GetCGM(this))
	{
		if (GM->IsGameplayBlocked()) return;
	}
	if (bIsPlayerDead || bShowFullMap || bShowWeaponWheel || bRidingBike) return;
	const int32 Slot = static_cast<int32>(CurrentWeapon);
	if (MagazineRounds[Slot] <= 0 || IsReloading()) return;
	--MagazineRounds[Slot];

	if (Controller)
	{
		SetActorRotation(FRotator(0.f, Controller->GetControlRotation().Yaw, 0.f));
	}
	UpdateWeaponMeshTransform();

	const FVector Forward = GetActorForwardVector();
	const FVector ViewDirection = bAiming && Controller ? GetControlRotation().Vector() : FollowCamera->GetForwardVector();
	const FVector CamStart = bAiming ? AimCamera->GetComponentLocation() : FollowCamera->GetComponentLocation();
	const FVector MuzzlePos = bAiming ? CamStart
		: (WeaponMesh->IsVisible()
			? WeaponMesh->GetComponentLocation() + Forward * 45.f + FVector(0.f, 0.f, 12.f)
			: GetActorLocation() + Forward * 55.f + FVector(0.f, 0.f, 32.f));
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(CampusShot), true, this);
	const FVector CamEnd = CamStart + ViewDirection * 6500.f;
	FVector AimDir = ViewDirection;
	if (!bAiming)
	{
		FHitResult AimHit;
		const bool bHit = GetWorld()->LineTraceSingleByChannel(AimHit, CamStart, CamEnd, ECC_Visibility, Query);
		const FVector Target = bHit ? AimHit.ImpactPoint : CamEnd;
		const bool bInFrontOfMuzzle = FVector::DotProduct(Target - MuzzlePos, ViewDirection) > 0.f;
		AimDir = ((bInFrontOfMuzzle ? Target : CamEnd) - MuzzlePos).GetSafeNormal();
	}

	auto HitscanShot = [&](float Range, float Damage, float SpreadDeg, const FLinearColor& TraceCol, float Knock)
	{
		const FVector ShotDir = FMath::VRandCone(AimDir, FMath::DegreesToRadians(SpreadDeg));
		const FVector End = MuzzlePos + ShotDir * Range;
		FHitResult Hit;
		const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, MuzzlePos, End, ECC_Visibility, Query);
		if (auto* Enemy = Cast<ACampusEnemy>(Hit.GetActor()))
		{
			Enemy->ApplyGameDamage(Damage, MuzzlePos, false, Knock);
		}
		SpawnTracer(MuzzlePos, bHit ? Hit.ImpactPoint : End, TraceCol, 2.8f, .16f);
	};
	if (CurrentWeapon != ECampusWeaponType::RPG)
	{
		MuzzleFlashTimer = .085f;
		MuzzleFlashWorldPos = bAiming ? WeaponMesh->GetComponentLocation() + AimDir * 25.f : MuzzlePos;
	}

	switch (CurrentWeapon)
	{
	case ECampusWeaponType::Pistol:
		FireCooldown = 0.24f;
		ActionAnimTimer = 0.20f;
		SetCharAnim(AnimShoot, false, 1.35f);
		HitscanShot(4500.f, 28.f, 1.2f, FLinearColor(1.f, 0.92f, 0.30f, 1.f), 320.f);
		if (SfxPistol) UGameplayStatics::PlaySound2D(this, SfxPistol, 0.72f, FMath::FRandRange(0.95f, 1.08f));
		break;
	case ECampusWeaponType::Rifle:
		FireCooldown = 0.105f;
		ActionAnimTimer = 0.14f;
		SetCharAnim(AnimShoot, false, 1.85f);
		HitscanShot(5200.f, 19.f, 2.5f, FLinearColor(0.24f, 0.96f, 1.f, 1.f), 220.f);
		if (SfxRifle) UGameplayStatics::PlaySound2D(this, SfxRifle, 0.58f, FMath::FRandRange(0.92f, 1.12f));
		break;
	case ECampusWeaponType::Shotgun:
		FireCooldown = 0.62f;
		ActionAnimTimer = 0.35f;
		SetCharAnim(AnimShoot, false, 0.95f);
		for (int32 p = 0; p < 7; ++p)
		{
			HitscanShot(1800.f, 16.f, 8.5f, FLinearColor(1.f, 0.48f, 0.12f, 1.f), 620.f);
		}
		if (SfxShotgun) UGameplayStatics::PlaySound2D(this, SfxShotgun, 0.85f, FMath::FRandRange(0.94f, 1.04f));
		break;
	case ECampusWeaponType::RPG:
	{
		FireCooldown = 1.15f;
		ActionAnimTimer = 0.42f;
		SetCharAnim(AnimShoot, false, 0.85f);
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ACampusProjectile* Rkt = GetWorld()->SpawnActor<ACampusProjectile>(ACampusProjectile::StaticClass(), MuzzlePos + AimDir * 40.f, AimDir.Rotation(), SP))
		{
			Rkt->InitRocket(AimDir, this, 92.f);
		}
		if (SfxRpgFire) UGameplayStatics::PlaySound2D(this, SfxRpgFire, 0.88f);
		ScreenFlashColor = FLinearColor(1.f, 0.62f, 0.15f, 1.f);
		ScreenFlashAlpha = FMath::Max(ScreenFlashAlpha, 0.16f);
		break;
	}
	default: break;
	}
}

void ACampusCharacter::DoMeleeCombo()
{
	if (FireCooldown > 0.f) return;
	bDancing = false;
	ComboStep = (ComboStep + 1) % 3;
	ComboResetTimer = 1.1f;

	UAnimSequence* Seq = (ComboStep == 0) ? AnimAttack1 : (ComboStep == 1 ? AnimAttack2 : AnimAttack3);
	const float Dmg = (ComboStep == 2) ? 46.f : 28.f;
	const float Knock = (ComboStep == 2) ? 720.f : 420.f;
	FireCooldown = (ComboStep == 2) ? 0.50f : 0.28f;
	ActionAnimTimer = (ComboStep == 2) ? 0.52f : 0.34f;
	SetCharAnim(Seq, false, 1.35f);
	if (SfxPunch) UGameplayStatics::PlaySound2D(this, SfxPunch, 0.72f, FMath::FRandRange(0.9f, 1.18f));

	const FVector MyPos = GetActorLocation();
	const FVector Fwd = GetActorForwardVector();
	for (TActorIterator<ACampusEnemy> It(GetWorld()); It; ++It)
	{
		ACampusEnemy* E = *It;
		if (!E || E->bIsDead) continue;
		const float Dist = FVector::Dist2D(MyPos, E->GetActorLocation());
		if (Dist < 360.f && FVector::DotProduct(Fwd, (E->GetActorLocation() - MyPos).GetSafeNormal2D()) > -0.25f)
		{
			E->ApplyGameDamage(Dmg, MyPos, false, Knock);
		}
	}
}

void ACampusCharacter::DoSpinAttack()
{
	if (auto* GM = GetCGM(this)) if (GM->IsGameplayBlocked()) return;
	if (bIsPlayerDead || SpinAtkCooldown > 0.f) return;
	bDancing = false;
	SpinAtkCooldown = 0.85f;
	ActionAnimTimer = 0.60f;
	Energy = FMath::Max(0.f, Energy - 16.f);
	SetCharAnim(AnimSpinAttack, false, 1.45f);
	if (SfxPunch) UGameplayStatics::PlaySound2D(this, SfxPunch, 0.82f, 0.78f);

	const FVector MyPos = GetActorLocation();
	for (TActorIterator<ACampusEnemy> It(GetWorld()); It; ++It)
	{
		ACampusEnemy* E = *It;
		if (!E || E->bIsDead) continue;
		if (FVector::Dist2D(MyPos, E->GetActorLocation()) < 440.f)
		{
			E->ApplyGameDamage(36.f, MyPos, false, 680.f);
		}
	}
}

ACampusEnemy* ACampusCharacter::FindExecutableEnemy() const
{
	ACampusEnemy* Best = nullptr;
	float BestDist = ExecuteRange;
	for (TActorIterator<ACampusEnemy> It(GetWorld()); It; ++It)
	{
		ACampusEnemy* E = *It;
		if (!E || !E->CanBeExecuted()) continue;
		const float D = FVector::Dist2D(GetActorLocation(), E->GetActorLocation());
		if (D < BestDist) { BestDist = D; Best = E; }
	}
	return Best;
}

void ACampusCharacter::DoExecute()
{
	if (auto* GM = GetCGM(this)) if (GM->IsGameplayBlocked()) return;
	if (bIsPlayerDead) return;
	ACampusEnemy* Victim = FindExecutableEnemy();
	if (!Victim)
	{
		AddFloatingText(GetActorLocation() + FVector(0, 0, 120.f), TEXT("附近无 <50 血可斩杀目标!"), FLinearColor(1.f, 0.75f, 0.25f, 1.f), 0.9f);
		return;
	}
	bDancing = false;
	const FVector ToV = (Victim->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	SetActorLocation(Victim->GetActorLocation() - ToV * 135.f + FVector(0, 0, 15.f));
	SetActorRotation(ToV.Rotation());
	ActionAnimTimer = 0.65f;
	SetCharAnim(AnimExecute, false, 1.25f);
	if (SfxExecute) UGameplayStatics::PlaySound2D(this, SfxExecute, 0.95f);

	Victim->ApplyGameDamage(9999.f, GetActorLocation(), true, 920.f);
	ScreenFlashColor = FLinearColor(1.f, 0.42f, 0.06f, 1.f);
	ScreenFlashAlpha = 0.55f;
	ExecuteBurstTimer = 0.55f;
	HealPlayer(8.f);

	UGameplayStatics::SetGlobalTimeDilation(this, 0.22f);
	HitStopTimer = 0.08f;
}

void ACampusCharacter::RestoreTimeDilation() { UGameplayStatics::SetGlobalTimeDilation(this, 1.f); }

void ACampusCharacter::ApplyPlayerDamage(float Amount, const FVector& HitFrom)
{
	ACampusGameMode* GM = GetCGM(this);
	if (bIsPlayerDead || (GM && GM->IsGameplayBlocked())) return;
	float Rem = Amount;
	if (Armor > 0.f)
	{
		const float Absorbed = FMath::Min(Armor, Rem * 0.6f);
		Armor -= Absorbed;
		Rem -= Absorbed;
	}
	CurrentHP = FMath::Max(0.f, CurrentHP - Rem);
	ScreenFlashColor = FLinearColor(1.f, 0.08f, 0.14f, 1.f);
	ScreenFlashAlpha = FMath::Max(ScreenFlashAlpha, 0.35f);
	if (CurrentHP <= 0.f)
	{
		if (GM && GM->GetFinaleBoss())
		{
			GM->StartFinaleDefeat();
			if (GM->IsFinaleCinematic()) return;
		}
		DefeatPlayer();
	}
}

void ACampusCharacter::DefeatPlayer(bool bSlowWorld)
{
	if (bIsPlayerDead) return;
	CurrentHP = 0.f;
	bFireHeld = false;
	StopAim();
	StopFlight();
	FallPeakZ.Reset();
	WeaponMesh->SetVisibility(false);
	BikeMesh->SetVisibility(false);
	ReloadTimeRemaining[static_cast<int32>(CurrentWeapon)] = 0.f;
	bIsPlayerDead = true;
	DeathPoseTime = 0.f;
	HitStopTimer = 0.f;
	bDeathSlowMotion = bSlowWorld;
	if (bDeathSlowMotion) UGameplayStatics::SetGlobalTimeDilation(this, .35f);
	GetCharacterMovement()->StopMovementImmediately();
	SetCharAnim(AnimIdle, true, .32f);
}

void ACampusCharacter::UpdateDeathPose(float RealDelta)
{
	DeathPoseTime = FMath::Min(DeathPoseTime + RealDelta, DeathPoseDuration);
	const float T = FMath::SmoothStep(0.f, DeathPoseDuration, DeathPoseTime);
	GetMesh()->SetRelativeRotation(FRotator(0.f, BaseMeshYaw, 80.f * T));
	GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, BaseMeshZ - 8.f * T));
	if (CanShowDefeatScreen() && bDeathSlowMotion)
	{
		bDeathSlowMotion = false;
		RestoreTimeDilation();
	}
}

void ACampusCharacter::HealPlayer(float Amount)
{
	CurrentHP = FMath::Min(MaxHP, CurrentHP + Amount);
	Armor = FMath::Min(MaxArmor, Armor + Amount * 0.35f);
}

float ACampusCharacter::AddCredits(float Amount)
{
	const float Previous = Credits;
	Credits = FMath::Clamp(FMath::RoundToInt((Credits + Amount) * 1000.f) * .001f, 0.f, 4.f);
	return Credits - Previous;
}

void ACampusCharacter::AddWantedHeat(int32 Delta)
{
	WantedStars = FMath::Clamp(WantedStars + Delta, 0, 5);
	WantedDecayTimer = 18.f;
}

void ACampusCharacter::AddFloatingText(const FVector& WorldLoc, const FString& Text, const FLinearColor& Color, float Duration)
{
	FFloatingCombatText FT;
	FT.WorldLoc = WorldLoc; FT.Text = Text; FT.Color = Color; FT.Life = Duration; FT.MaxLife = Duration;
	FloatingTexts.Add(FT);
}

void ACampusCharacter::SummonMoreEnemies()
{
	if (auto* GM = GetCGM(this)) if (!GM->IsGameplayBlocked()) GM->SpawnEnemiesNearPlayer(5);
}

void ACampusCharacter::ReloadOrRevive()
{
	if (bShowSettings || bShowFullMap || bShowWeaponWheel) return;
	ACampusGameMode* GM = GetCGM(this);
	if (bIsPlayerDead)
	{
		if (CanShowDefeatScreen() && (!GM || !GM->IsFinaleCinematic())) Revive();
		return;
	}
	if (bRidingBike || (GM && GM->IsGameplayBlocked())) return;
	const int32 Slot = static_cast<int32>(CurrentWeapon);
	if (MagazineRounds[Slot] >= MagazineCapacity[Slot] || ReserveRounds[Slot] <= 0 || IsReloading()) return;
	ReloadTimeRemaining[Slot] = ReloadDuration[Slot];
}

void ACampusCharacter::Revive()
{
	StopAim();
	StopFlight();
	RestoreTimeDilation();
	FallPeakZ.Reset();
	bDeathSlowMotion = false;
	DeathPoseTime = 0.f;
	bFireHeld = false;
	FireCooldown = 0.f;
	ActionAnimTimer = 0.f;
	ScreenFlashAlpha = 0.f;
	bIsPlayerDead = false;
	bRidingBike = false;
	bDancing = false;
	bCursorVisible = false;
	CurrentHP = MaxHP;
	Armor = MaxArmor;
	Energy = 100.f;
	GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, BaseMeshZ));
	WeaponMesh->SetVisibility(CurrentWeapon != ECampusWeaponType::Fist);
	UpdateMovementSpeed();
	GetCharacterMovement()->SetDefaultMovementMode();
	if (auto* GM = GetCGM(this)) GM->RespawnPlayer(*this);
	SyncModalInput();
}

void ACampusCharacter::ToggleCursorMode()
{
	if (bShowSettings || bShowFullMap || bIsPlayerDead) return;
	if (const auto* GM = GetCGM(this)) if (GM->IsGameplayBlocked()) return;
	StopAim();
	bCursorVisible = !bCursorVisible;
	SyncModalInput();
}

void ACampusCharacter::SetCharAnim(UAnimSequence* Seq, bool bLoop, float PlayRate)
{
	if (!Seq || !GetMesh()) return;
	if (CurrentAnim != Seq || !GetMesh()->IsPlaying())
	{
		CurrentAnim = Seq;
		GetMesh()->PlayAnimation(Seq, bLoop);
	}
	GetMesh()->SetPlayRate(PlayRate);
}

void ACampusCharacter::UpdateWeaponMeshTransform()
{
	if (!WeaponMesh || !WeaponMesh->IsVisible()) return;
	// Clean right-hand mascot anchor so every gun (Pistol/Rifle/Shotgun/RPG) is 100% visible & aimed straight forward!
	const float RecoilBack = FMath::Clamp(FireCooldown * 22.f, 0.f, 12.f);
	if (bAiming)
	{
		const FQuat View = GetControlRotation().Quaternion();
		const FVector Offset(76.f - RecoilBack, 25.f, -23.f);
		WeaponMesh->SetWorldLocation(AimCamera->GetComponentLocation() + View.RotateVector(Offset));
		WeaponMesh->SetWorldRotation(View * FRotator(0.f, -90.f, 0.f).Quaternion());
		return;
	}
	FVector Anchor = GetActorLocation() + GetActorRightVector() * 44.f + GetActorForwardVector() * (28.f - RecoilBack) + FVector(0.f, 0.f, -2.f);
	if (CurrentWeapon == ECampusWeaponType::RPG) Anchor += FVector(0.f, 0.f, 16.f) - GetActorForwardVector() * 10.f;
	else if (CurrentWeapon == ECampusWeaponType::Rifle || CurrentWeapon == ECampusWeaponType::Shotgun) Anchor += FVector(0.f, 0.f, 4.f);

	WeaponMesh->SetWorldLocation(Anchor);
	WeaponMesh->SetWorldRotation(FRotator(0.f, GetActorRotation().Yaw - 90.f, 0.f));
}

void ACampusCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Unscaled timers (hit-stop)
	const float RawDt = GetWorld() ? (DeltaSeconds / FMath::Max(0.05f, UGameplayStatics::GetGlobalTimeDilation(this))) : DeltaSeconds;
	if (HitStopTimer > 0.f)
	{
		HitStopTimer -= RawDt;
		if (HitStopTimer <= 0.f) RestoreTimeDilation();
	}

	if (bIsPlayerDead && !CanShowDefeatScreen()) UpdateDeathPose(RawDt);

	if (FallPeakZ.IsSet())
	{
		FallPeakZ = FMath::Max(FallPeakZ.GetValue(), GetActorLocation().Z);
	}

	for (int32 I = 1; I < WeaponSlotCount; ++I)
	{
		if (ReloadTimeRemaining[I] <= 0.f) continue;
		ReloadTimeRemaining[I] -= RawDt;
		if (ReloadTimeRemaining[I] <= 0.f)
		{
			const int32 Added = FMath::Min(MagazineCapacity[I] - MagazineRounds[I], ReserveRounds[I]);
			MagazineRounds[I] += Added;
			ReserveRounds[I] -= Added;
		}
	}
	if (FireCooldown > 0.f) FireCooldown -= RawDt;
	MuzzleFlashTimer = FMath::Max(0.f, MuzzleFlashTimer - RawDt);
	if (SpinAtkCooldown > 0.f) SpinAtkCooldown -= RawDt;
	if (ActionAnimTimer > 0.f) ActionAnimTimer -= RawDt;
	if (ExecuteBurstTimer > 0.f) ExecuteBurstTimer -= RawDt;
	if (ScreenFlashAlpha > 0.f) ScreenFlashAlpha = FMath::Max(0.f, ScreenFlashAlpha - RawDt * 1.6f);
	if (ComboResetTimer > 0.f) { ComboResetTimer -= RawDt; if (ComboResetTimer <= 0.f) ComboStep = 0; }
	if (WantedDecayTimer > 0.f)
	{
		WantedDecayTimer -= RawDt;
		if (WantedDecayTimer <= 0.f && WantedStars > 0) { WantedStars--; WantedDecayTimer = 14.f; }
	}

	// Auto-fire for Rifle when holding LMB!
	if (bFireHeld && CurrentWeapon == ECampusWeaponType::Rifle && FireCooldown <= 0.f)
	{
		FireCurrentWeapon();
	}

	// Energy regen / sprint drain
	const float Speed2D = GetVelocity().Size2D();
	if (bSprinting && Speed2D > 100.f && !bRidingBike)
	{
		Energy = FMath::Max(0.f, Energy - DeltaSeconds * 16.f);
		if (Energy <= 1.f) UpdateMovementSpeed();
	}
	else
	{
		Energy = FMath::Min(100.f, Energy + DeltaSeconds * 14.f);
	}

	// Floating texts, tracers, explosions decay
	for (int32 i = FloatingTexts.Num() - 1; i >= 0; --i)
	{
		FloatingTexts[i].Life -= RawDt;
		FloatingTexts[i].WorldLoc.Z += 42.f * RawDt;
		if (FloatingTexts[i].Life <= 0.f) FloatingTexts.RemoveAt(i);
	}
	for (int32 i = Tracers.Num() - 1; i >= 0; --i)
	{
		Tracers[i].Life -= RawDt;
		if (Tracers[i].Life <= 0.f) Tracers.RemoveAt(i);
	}
	for (int32 i = Explosions.Num() - 1; i >= 0; --i)
	{
		Explosions[i].Life -= RawDt;
		if (Explosions[i].Life <= 0.f) Explosions.RemoveAt(i);
	}

	// Flight owns the jump pose until the player returns to ground locomotion.
	if (GetCharacterMovement()->IsFlying() && !bIsPlayerDead)
	{
		UpdateFlight(DeltaSeconds);
	}
	else if (ActionAnimTimer <= 0.f && !bIsPlayerDead)
	{
		if (bRidingBike)
		{
			SetCharAnim(AnimBike, true, FMath::Clamp(Speed2D / 420.f, 0.35f, 2.2f));
		}
		else if (bDancing)
		{
			SetCharAnim(AnimDance, true, 1.15f);
		}
		else if (GetCharacterMovement()->IsFalling())
		{
			SetCharAnim(AnimJump, false, 1.0f);
		}
		else if (Speed2D > 560.f)
		{
			SetCharAnim(AnimRun, true, FMath::Clamp(Speed2D / 720.f, 0.85f, 1.5f));
		}
		else if (Speed2D > 40.f)
		{
			SetCharAnim(AnimWalk, true, FMath::Clamp(Speed2D / 360.f, 0.7f, 1.4f));
		}
		else
		{
			SetCharAnim(AnimIdle, true, 1.0f);
		}
	}

	UpdateWeaponMeshTransform();
}

