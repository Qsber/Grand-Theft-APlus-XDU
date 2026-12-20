#include "CampusGameMode.h"
#include "CampusCharacter.h"
#include "CampusEnemy.h"
#include "CampusPickup.h"
#include "CampusProjectile.h"
#include "CampusHUD.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

ACampusGameMode::ACampusGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = ACampusCharacter::StaticClass();
	HUDClass = ACampusHUD::StaticClass();
	bPauseable = true;
}

namespace
{
const FVector TeachingPlaza(579.f, 9708.f, 100.f);
// The registered campus map places the clock tower at UV (.474860, .664804).
const FVector ClockTower(2500.f, -2000.f, 0.f);

bool FindWalkableCharacterLocation(const UWorld& World, const ACharacter& Character, FVector& Location, float Scale = 1.f, float SearchUp = 1200.f, float SearchDown = 2000.f)
{
	const UCapsuleComponent& Capsule = *Character.GetCapsuleComponent();
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(
		Capsule.GetScaledCapsuleRadius() * Scale, Capsule.GetScaledCapsuleHalfHeight() * Scale);
	const ECollisionChannel Channel = Capsule.GetCollisionObjectType();
	FCollisionQueryParams Query(SCENE_QUERY_STAT(CampusPlayerPlacement), false, &Character);
	FCollisionResponseParams Responses;
	Capsule.InitSweepCollisionParams(Query, Responses);
	const FVector Offsets[] = {
		FVector::ZeroVector, FVector(160.f, 0.f, 0.f), FVector(-160.f, 0.f, 0.f),
		FVector(0.f, 160.f, 0.f), FVector(0.f, -160.f, 0.f)
	};

	for (const FVector& Offset : Offsets)
	{
		const FVector Target = Location + Offset;
		FHitResult Floor;
		if (!World.SweepSingleByChannel(Floor, Target + FVector(0.f, 0.f, SearchUp),
			Target - FVector(0.f, 0.f, SearchDown), FQuat::Identity, Channel, Shape, Query, Responses) ||
			!Character.GetCharacterMovement()->IsWalkable(Floor))
		{
			continue;
		}

		// Place the capsule just clear of the contact surface so the movement component can settle.
		const FVector ClearLocation = Floor.Location + FVector(0.f, 0.f, 3.f);
		if (!World.OverlapBlockingTestByChannel(ClearLocation, FQuat::Identity, Channel, Shape, Query, Responses))
		{
			Location = ClearLocation;
			return true;
		}
	}
	return false;
}
}

AActor* ACampusGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	if (GetWorld())
	{
		for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
		{
			if (*It) return *It;
		}
	}
	return Super::ChoosePlayerStart_Implementation(Player);
}

APawn* ACampusGameMode::SpawnDefaultPawnFor_Implementation(AController* NewPlayer, AActor* StartSpot)
{
	FVector SpawnLoc = TeachingPlaza;
	const ACharacter* Defaults = DefaultPawnClass ? Cast<ACharacter>(DefaultPawnClass->GetDefaultObject()) : nullptr;
	if (!Defaults || !FindWalkableCharacterLocation(*GetWorld(), *Defaults, SpawnLoc))
	{
		return Super::SpawnDefaultPawnFor_Implementation(NewPlayer, StartSpot);
	}

	const FRotator SpawnRot(0.f, -90.f, 0.f);
	FActorSpawnParameters SP;
	SP.Owner = this;
	SP.Instigator = GetInstigator();
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding;
	APawn* P = GetWorld()->SpawnActor<APawn>(DefaultPawnClass, SpawnLoc, SpawnRot, SP);
	if (!P)
	{
		return Super::SpawnDefaultPawnFor_Implementation(NewPlayer, StartSpot);
	}
	if (NewPlayer)
	{
		NewPlayer->SetControlRotation(FRotator(-8.f, -90.f, 0.f));
	}
	UE_LOG(LogTemp, Warning, TEXT("XXD_PLAYER_SPAWN loc=%s zone=礼仪广场(教学楼前)"), *SpawnLoc.ToString());
	return P;
}

void ACampusGameMode::BeginPlay()
{
	Super::BeginPlay();
	WaveNumber = 1;
	KillCount = 0;
	ExecuteCount = 0;
	StoryAct = 1;
	ActKills = 0;
	FinalePhase = ECampusFinalePhase::Inactive;
	bMissionPassed = false;
	bInitialSpawnDone = false;
	InitialSpawnDelay = 0.35f;

	const bool bSkipTitle = FParse::Param(FCommandLine::Get(), TEXT("SkipTitle"))
		&& !UGameplayStatics::HasOption(OptionsString, TEXT("ShowTitle"));
	bInTitleScreen = !bSkipTitle;
	bInIntroCutscene = false;

	if (FParse::Param(FCommandLine::Get(), TEXT("LowSpec")))
	{
		bLowSpecMode = true;
		if (GEngine)
		{
			GEngine->Exec(GetWorld(), TEXT("sg.ShadowQuality 0"));
			GEngine->Exec(GetWorld(), TEXT("sg.PostProcessQuality 0"));
			GEngine->Exec(GetWorld(), TEXT("sg.EffectsQuality 0"));
			GEngine->Exec(GetWorld(), TEXT("sg.FoliageQuality 0"));
			GEngine->Exec(GetWorld(), TEXT("r.ScreenPercentage 65"));
		}
	}

	MissionTitle = TEXT("第一章 · 求真路突围");
	MissionDesc = TEXT("击败 5 名「补考小电/查寝督察」夺回学分！");
	WaypointWorldPos = FVector(9500.f, 2193.f, 20.f);

	if (bInTitleScreen)
	{
		SetupTitleCamera();
		if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
		{
			PC->bShowMouseCursor = true;
			FInputModeGameAndUI Mode;
			Mode.SetHideCursorDuringCapture(false);
			PC->SetInputMode(Mode);
		}
	}
	else
	{
		PushToast(TEXT("『西电快讯』期末周前夜！掏出 1-5 武器，在教学楼群杀出重围！"), 5.5f);
		MissionBannerTimer = 3.5f;
	}
}

void ACampusGameMode::SetupTitleCamera()
{
	if (!GetWorld()) return;
	if (!TitleCamActor)
	{
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		TitleCamActor = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FVector(1500.f, 11400.f, 450.f), FRotator(-14.f, -110.f, 0.f), SP);
		if (TitleCamActor && TitleCamActor->GetCameraComponent())
		{
			TitleCamActor->GetCameraComponent()->bConstrainAspectRatio = false;
			TitleCamActor->GetCameraComponent()->SetFieldOfView(72.f);
		}
	}
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (TitleCamActor) PC->SetViewTarget(TitleCamActor);
	}
}

void ACampusGameMode::StartIntroCutscene()
{
	bInTitleScreen = false;
	bInIntroCutscene = true;
	IntroTimer = 0.f;
	IntroSubtitle = TEXT("西安电子科技大学 · 南校区 · 期末周前夜");
	SetupTitleCamera();
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		PC->bShowMouseCursor = false;
		FInputModeGameOnly Mode;
		PC->SetInputMode(Mode);
	}
}

void ACampusGameMode::FinishIntroCutscene()
{
	if (!bInIntroCutscene && !bInTitleScreen) return;
	bInTitleScreen = false;
	bInIntroCutscene = false;
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		APawn* P = PC->GetPawn();
		if (P) PC->SetViewTargetWithBlend(P, 0.45f);
		PC->bShowMouseCursor = false;
		FInputModeGameOnly Mode;
		PC->SetInputMode(Mode);
	}
	MissionBannerTimer = 3.6f;
	PushToast(TEXT("『教务处广播』警告！西小电已持械进入礼仪广场！按 1-5 切换武器，Q 斩杀残血！"), 6.0f);
}

void ACampusGameMode::StartInstantPlay()
{
	bInTitleScreen = false;
	bInIntroCutscene = false;
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		APawn* P = PC->GetPawn();
		if (P) PC->SetViewTarget(P);
		PC->bShowMouseCursor = false;
		FInputModeGameOnly Mode;
		PC->SetInputMode(Mode);
	}
	MissionBannerTimer = 3.2f;
	PushToast(TEXT("『速战模式』已部署至礼仪广场（教学楼群前），开火！"), 4.5f);
}

void ACampusGameMode::ToggleLowSpecMode()
{
	bLowSpecMode = !bLowSpecMode;
	if (GEngine && GetWorld())
	{
		if (bLowSpecMode)
		{
			GEngine->Exec(GetWorld(), TEXT("sg.ShadowQuality 0"));
			GEngine->Exec(GetWorld(), TEXT("sg.PostProcessQuality 0"));
			GEngine->Exec(GetWorld(), TEXT("sg.EffectsQuality 0"));
			GEngine->Exec(GetWorld(), TEXT("sg.FoliageQuality 0"));
			GEngine->Exec(GetWorld(), TEXT("r.ScreenPercentage 65"));
			PushToast(TEXT("已开启：低配流畅模式（65%渲染分辨率 + 关闭高开销阴影）"), 3.5f);
		}
		else
		{
			GEngine->Exec(GetWorld(), TEXT("sg.ShadowQuality 2"));
			GEngine->Exec(GetWorld(), TEXT("sg.PostProcessQuality 2"));
			GEngine->Exec(GetWorld(), TEXT("sg.EffectsQuality 2"));
			GEngine->Exec(GetWorld(), TEXT("sg.FoliageQuality 2"));
			GEngine->Exec(GetWorld(), TEXT("r.ScreenPercentage 100"));
			PushToast(TEXT("已切换：标准画质模式（100%原生分辨率）"), 3.5f);
		}
	}
}

void ACampusGameMode::PushToast(const FString& Msg, float Duration)
{
	ToastMsg = Msg;
	ToastTimer = Duration;
}

ACampusEnemy* ACampusGameMode::SpawnCampusEnemy(EEnemyArchetype Type, FVector Position, const FVector& FacePoint)
{
	const auto* Defaults = GetDefault<ACampusEnemy>();
	const float Scale = ACampusEnemy::GetArchetypeScale(Type);
	if (!FindWalkableCharacterLocation(*GetWorld(), *Defaults, Position, Scale)) return nullptr;
	const FTransform Transform((FacePoint - Position).GetSafeNormal2D().Rotation(), Position, FVector(Scale));
	ACampusEnemy* Enemy = GetWorld()->SpawnActorDeferred<ACampusEnemy>(
		ACampusEnemy::StaticClass(), Transform, this, nullptr, ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding);
	if (!Enemy) return nullptr;
	Enemy->Archetype = Type;
	Enemy->FinishSpawning(Transform);
	return IsValid(Enemy) ? Enemy : nullptr;
}

void ACampusGameMode::SpawnEnemiesNearPlayer(int32 Count, bool bStudyWave)
{
	ACharacter* Player = UGameplayStatics::GetPlayerCharacter(this, 0);
	if (!Player || !GetWorld()) return;
	if (FinalePhase >= ECampusFinalePhase::Entrance && !(bStudyWave && FinalePhase == ECampusFinalePhase::Fight)) return;

	const FVector PPos = Player->GetActorLocation();
	const float BaseYaw = Player->GetActorRotation().Yaw;
	const EEnemyArchetype Types[] = { EEnemyArchetype::Brawler, EEnemyArchetype::Rusher,
		EEnemyArchetype::Shooter, EEnemyArchetype::Dancer };
	int32 Spawned = 0;
	for (int32 I = 0; I < Count; ++I)
	{
		const float Angle = Count == 1 ? 0.f : FMath::Lerp(-58.f, 58.f, float(I) / float(Count - 1));
		const FRotator Direction(0.f, BaseYaw + Angle + FMath::FRandRange(-6.f, 6.f), 0.f);
		const FVector Position = PPos + Direction.Vector() * FMath::FRandRange(600.f, 960.f);
		if (SpawnCampusEnemy(Types[I % UE_ARRAY_COUNT(Types)], Position, PPos)) ++Spawned;
	}
	UE_LOG(LogTemp, Display, TEXT("XXD_ENEMY_SPAWN req=%d ok=%d boss=0 around=%s"), Count, Spawned, *PPos.ToString());
}

void ACampusGameMode::RefreshStudyWave()
{
	if (StudyCooldown > 0.f || IsGameplayBlocked()) return;
	StudyCooldown = 1.2f;
	for (TActorIterator<ACampusEnemy> It(GetWorld()); It; ++It)
	{
		if (*It != FinaleBoss) It->Destroy();
	}
	SpawnEnemiesNearPlayer(6, true);
	PushToast(TEXT("刷题 · 新一轮对手已到场，拾取掉落增加 GPA。"), 4.2f);
}

bool ACampusGameMode::IsFinaleCinematic() const
{
	return FinalePhase == ECampusFinalePhase::Entrance || FinalePhase == ECampusFinalePhase::Defeat
		|| FinalePhase == ECampusFinalePhase::VictoryFall || FinalePhase == ECampusFinalePhase::VictoryView;
}

float ACampusGameMode::GetFinaleBlackout() const
{
	if (FinalePhase == ECampusFinalePhase::Ended) return 1.f;
	if (FinalePhase != ECampusFinalePhase::Defeat) return 0.f;
	return FMath::SmoothStep(3.65f, 5.25f, FinaleTime);
}

void ACampusGameMode::SetFinaleControls(ACampusCharacter& Player, bool bLock)
{
	if (APlayerController* PC = Cast<APlayerController>(Player.GetController()))
	{
		if (bFinaleInputLocked != bLock)
		{
			PC->SetIgnoreMoveInput(bLock);
			PC->SetIgnoreLookInput(bLock);
			bFinaleInputLocked = bLock;
		}
		PC->bShowMouseCursor = false;
		PC->SetInputMode(FInputModeGameOnly());
	}
}

bool ACampusGameMode::TryStartFinale()
{
	ACampusCharacter* Player = Cast<ACampusCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (!Player || !Player->GetController() || Player->bIsPlayerDead) return false;

	const FVector BossMark = TeachingPlaza + FVector(-240.f, -1260.f, 0.f);
	FVector PlayerMark = TeachingPlaza;
	if (!FindWalkableCharacterLocation(*GetWorld(), *Player, PlayerMark)) return false;

	ACampusEnemy* Boss = SpawnCampusEnemy(EEnemyArchetype::Boss, BossMark, PlayerMark);
	if (!Boss) return false;
	const FRotator Facing = (Boss->GetActorLocation() - PlayerMark).GetSafeNormal2D().Rotation();
	if (!Player->TeleportTo(PlayerMark, Facing))
	{
		Boss->Destroy();
		return false;
	}

	for (TActorIterator<ACampusEnemy> It(GetWorld()); It; ++It)
	{
		if (*It != Boss) It->Destroy();
	}
	for (TActorIterator<ACampusProjectile> It(GetWorld()); It; ++It) It->Destroy();

	FinaleBoss = Boss;
	FinalePhase = ECampusFinalePhase::Entrance;
	FinaleTime = 0.f;
	AliveEnemies = 1;
	Player->PrepareForFinale();
	Player->GetController()->SetControlRotation(FRotator(-4.f, Facing.Yaw, 0.f));
	SetFinaleControls(*Player, true);
	SetupTitleCamera();
	Boss->PlayFinalePose(false);
	UE_LOG(LogTemp, Display, TEXT("Campus finale: entrance; boss=%s scale=%.1f"), *Boss->GetActorLocation().ToString(), Boss->GetActorScale3D().X);
	return true;
}

void ACampusGameMode::StartFinaleDefeat()
{
	if (FinalePhase != ECampusFinalePhase::Fight || !IsValid(FinaleBoss)) return;
	ACampusCharacter* Player = Cast<ACampusCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (!Player || Player->bIsPlayerDead) return;

	FinalePhase = ECampusFinalePhase::Defeat;
	FinaleTime = 0.f;
	Player->PrepareForFinale();
	SetFinaleControls(*Player, true);
	FinaleBoss->GetCharacterMovement()->StopMovementImmediately();
	FVector FaceDir = (Player->GetActorLocation() - FinaleBoss->GetActorLocation()).GetSafeNormal2D();
	if (FaceDir.IsNearlyZero()) FaceDir = FinaleBoss->GetActorForwardVector();
	FVector Mark = FinaleBoss->GetActorLocation() + FaceDir * 740.f;
	if (FindWalkableCharacterLocation(*GetWorld(), *Player, Mark))
	{
		Player->TeleportTo(Mark, (-FaceDir).Rotation());
	}
	FinaleBoss->SetActorRotation(FaceDir.Rotation());
	FinaleBoss->PlayFinalePose(false);
	for (TActorIterator<ACampusProjectile> It(GetWorld()); It; ++It) It->Destroy();
	SetupTitleCamera();
	UE_LOG(LogTemp, Display, TEXT("Campus finale: scripted defeat"));
}

void ACampusGameMode::ResolveBossFinishingHit(ACampusEnemy& Boss)
{
	if (FinalePhase != ECampusFinalePhase::Fight || FinaleBoss != &Boss) return;
	ACampusCharacter* Player = Cast<ACampusCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (!Player || Player->bIsPlayerDead) return;
	if (Player->Credits < 4.f)
	{
		Boss.CurrentHP = FMath::Max(1.f, Boss.CurrentHP);
		StartFinaleDefeat();
		return;
	}

	FinalePhase = ECampusFinalePhase::VictoryFall;
	FinaleTime = 0.f;
	bMissionPassed = true;
	++KillCount;
	Boss.PlayFinaleFall();
	Player->PrepareForFinale();
	SetFinaleControls(*Player, true);
	for (TActorIterator<ACampusProjectile> It(GetWorld()); It; ++It) It->Destroy();
	SetupTitleCamera();
}

void ACampusGameMode::StartTowerView(ACampusCharacter& Player)
{
	// Sample the registered tower footprint from above. Pick a walkable roof rather than the plaza below it.
	const FVector Offsets[] = {
		FVector::ZeroVector, FVector(380.f, 0.f, 0.f), FVector(-380.f, 0.f, 0.f),
		FVector(0.f, 380.f, 0.f), FVector(0.f, -380.f, 0.f)
	};
	FVector Roof = ClockTower + FVector(0.f, 0.f, 3600.f);
	bool bFoundRoof = false;
	for (const FVector& Offset : Offsets)
	{
		FVector Candidate = ClockTower + Offset + FVector(0.f, 0.f, 6800.f);
		if (FindWalkableCharacterLocation(*GetWorld(), Player, Candidate, 1.f, 3600.f, 6100.f) &&
			Candidate.Z > 1100.f && (!bFoundRoof || Candidate.Z > Roof.Z))
		{
			Roof = Candidate;
			bFoundRoof = true;
		}
	}
	if (!bFoundRoof)
	{
		FHitResult Hit;
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(CampusClockTower), true, &Player);
		if (GetWorld()->LineTraceSingleByChannel(Hit, ClockTower + FVector(0.f, 0.f, 10400.f),
			ClockTower + FVector(0.f, 0.f, 1100.f), ECC_Visibility, Query))
		{
			Roof = Hit.ImpactPoint + FVector(0.f, 0.f, Player.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.f);
		}
	}
	const FRotator Facing = (TeachingPlaza - Roof).GetSafeNormal2D().Rotation();
	Player.SetActorLocationAndRotation(Roof, Facing, false, nullptr, ETeleportType::TeleportPhysics);
	Player.SitForFinale();
	FinalePhase = ECampusFinalePhase::VictoryView;
	FinaleTime = 0.f;
	IntroSubtitle = TEXT("干掉千人，提高一分。你实在太会做题了，成为西电之王吧！");
}

void ACampusGameMode::TickFinale(float DeltaSeconds)
{
	ACampusCharacter* Player = Cast<ACampusCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (!Player)
	{
		FinalePhase = ECampusFinalePhase::Pending;
		return;
	}

	const float PreviousTime = FinaleTime;
	FinaleTime += DeltaSeconds;
	if (FinalePhase == ECampusFinalePhase::VictoryView)
	{
		const FVector Pos = Player->GetActorLocation();
		const FVector Forward = Player->GetActorForwardVector();
		const FVector Side = Player->GetActorRightVector();
		const float Pan = FMath::SmoothStep(0.f, 8.f, FinaleTime);
		const FVector CameraPoint = Pos - Forward * FMath::Lerp(310.f, 880.f, Pan)
			+ Side * FMath::Lerp(240.f, 360.f, Pan) + FVector(0.f, 0.f, 158.f + 220.f * Pan);
		const FVector LookAt = Pos + Forward * FMath::Lerp(230.f, 1700.f, Pan) + FVector(0.f, 0.f, 55.f);
		if (TitleCamActor) TitleCamActor->SetActorLocationAndRotation(CameraPoint, (LookAt - CameraPoint).Rotation());
		if (FinaleTime >= 8.f)
		{
			FinalePhase = ECampusFinalePhase::VictoryRest;
			SetFinaleControls(*Player, false);
		}
		return;
	}
	if (FinalePhase == ECampusFinalePhase::VictoryFall)
	{
		if (!IsValid(FinaleBoss) || FinaleTime >= 3.25f)
		{
			StartTowerView(*Player);
			return;
		}
		const FVector Pos = FinaleBoss->GetActorLocation();
		const FVector Side = FinaleBoss->GetActorRightVector();
		const FVector Forward = FinaleBoss->GetActorForwardVector();
		const float Pan = FMath::SmoothStep(0.f, 3.25f, FinaleTime);
		const FVector CameraPoint = Pos + Side * 950.f + Forward * FMath::Lerp(940.f, 1230.f, Pan) + FVector(0.f, 0.f, 90.f);
		const FVector LookAt = Pos - Side * 210.f * Pan + FVector(0.f, 0.f, FMath::Lerp(115.f, -185.f, Pan));
		if (TitleCamActor) TitleCamActor->SetActorLocationAndRotation(CameraPoint, (LookAt - CameraPoint).Rotation());
		IntroSubtitle = TEXT("西老电倒下了。");
		return;
	}
	if (!IsValid(FinaleBoss))
	{
		if (FinalePhase == ECampusFinalePhase::Defeat) Player->ApplyFinaleDefeat();
		FinalePhase = Player->bIsPlayerDead ? ECampusFinalePhase::Ended : ECampusFinalePhase::Pending;
		SetFinaleControls(*Player, false);
		if (!Player->bIsPlayerDead)
			if (APlayerController* PC = Cast<APlayerController>(Player->GetController())) PC->SetViewTarget(Player);
		return;
	}

	const FVector BossPos = FinaleBoss->GetActorLocation();
	const FVector PlayerPos = Player->GetActorLocation();
	const FVector Forward = FinaleBoss->GetActorForwardVector();
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Forward);
	const float FramingScale = FinaleBoss->GetActorScale3D().X / 5.f;
	FVector CameraPoint;
	FVector LookAt;

	if (FinalePhase == ECampusFinalePhase::Entrance)
	{
		const float Pan = FMath::SmoothStep(0.f, 2.6f, FinaleTime);
		const FVector CameraOffset = Forward * FMath::Lerp(1020.f, 850.f, Pan)
			+ Side * FMath::Lerp(-840.f, -310.f, Pan) + FVector(0.f, 0.f, -170.f + 220.f * Pan);
		CameraPoint = BossPos + CameraOffset * FramingScale;
		LookAt = BossPos + FVector(0.f, 0.f, (105.f + 155.f * Pan) * FramingScale);
		IntroSubtitle = FinaleTime < 1.25f ? TEXT("最终章 · 礼仪广场") : TEXT("西老电：这张成绩单，我亲自来收。");
		if (FinaleTime >= 3.9f)
		{
			FinalePhase = ECampusFinalePhase::Fight;
			MissionTitle = TEXT("最终章 · 西老电");
			MissionDesc = TEXT("迎战西老电。按 V 起飞，躲开地面冲击。");
			MissionBannerTimer = 5.f;
			if (APlayerController* PC = Cast<APlayerController>(Player->GetController())) PC->SetViewTargetWithBlend(Player, .4f);
			SetFinaleControls(*Player, false);
			UE_LOG(LogTemp, Display, TEXT("Campus finale: playable encounter"));
			return;
		}
	}
	else
	{
		const float Pan = FMath::SmoothStep(0.f, 2.1f, FinaleTime);
		CameraPoint = PlayerPos + Side * FMath::Lerp(850.f, 665.f, Pan) + Forward * 330.f + FVector(0.f, 0.f, 260.f);
		LookAt = FMath::Lerp(PlayerPos, BossPos, .40f) + FVector(0.f, 0.f, 155.f);
		IntroSubtitle = FinaleTime < 2.25f ? TEXT("西老电：到此为止。这门课，重修。") : TEXT("主角倒下了。最后一门课，挂了。");
		if (PreviousTime < .92f && FinaleTime >= .92f) FinaleBoss->PlayFinalePose(true);
		if (PreviousTime < 2.25f && FinaleTime >= 2.25f) Player->ApplyFinaleDefeat();
		if (FinaleTime >= 2.25f)
		{
			const float PullBack = FMath::SmoothStep(2.25f, 4.8f, FinaleTime);
			CameraPoint = PlayerPos - Forward * (480.f + 230.f * PullBack)
				+ Side * (420.f + 200.f * PullBack) + FVector(0.f, 0.f, 135.f + 100.f * PullBack);
			LookAt = PlayerPos - Forward * 35.f + FVector(0.f, 0.f, 20.f + 20.f * PullBack);
		}
		if (FinaleTime >= 5.25f)
		{
			FinalePhase = ECampusFinalePhase::Ended;
			SetFinaleControls(*Player, false);
			UE_LOG(LogTemp, Display, TEXT("Campus finale: ending; HP=%.0f"), Player->CurrentHP);
			return;
		}
	}
	if (TitleCamActor) TitleCamActor->SetActorLocationAndRotation(CameraPoint, (LookAt - CameraPoint).Rotation());
}

void ACampusGameMode::NotifyEnemyKilled(ACampusEnemy* Enemy, bool bWasExecute)
{
	KillCount++;
	ActKills++;
	if (bWasExecute) ExecuteCount++;

	if (ACampusCharacter* P = Cast<ACampusCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
	{
		P->AddWantedHeat(bWasExecute ? 2 : 1);
	}
	UpdateStoryProgress();
}

void ACampusGameMode::UpdateStoryProgress()
{
	if (bMissionPassed) return;

	if (StoryAct == 1 && ActKills >= 5)
	{
		StoryAct = 2; ActKills = 0;
		MissionTitle = TEXT("第二章 · 教学楼大道清剿");
		MissionDesc = TEXT("前往 [求真路] 击败 6 名保安与督察，试试 [Q] 斩杀残血！");
		WaypointWorldPos = FVector(9500.f, 2193.f, 20.f);
		MissionBannerTimer = 4.2f;
		PushToast(TEXT("『教务处广播』警告！某西小电已升至二星通缉！按 3 切步枪按住左键扫射！"), 6.0f);
	}
	else if (StoryAct == 2 && ActKills >= 6)
	{
		StoryAct = 3; ActKills = 0;
		MissionTitle = TEXT("第三章 · 双倍学分劫案");
		MissionDesc = TEXT("前往 [A/B楼南口] 或就地歼灭 7 名敌人收缴双倍学分！");
		WaypointWorldPos = FVector(38000.f, 4000.f, 0.f);
		MissionBannerTimer = 4.2f;
		PushToast(TEXT("『神秘短信』摸鱼学长掉落双倍学分！提示：按 [5] 掏出绩点清零 RPG 轰飞全场！"), 6.5f);
	}
	else if (StoryAct == 3 && ActKills >= 7)
	{
		StoryAct = 4; ActKills = 0;
		MissionTitle = TEXT("最终章 · 西老电");
		MissionDesc = TEXT("成绩单出现了异常，礼仪广场传来震动。");
		WaypointWorldPos = TeachingPlaza;
		MissionBannerTimer = 5.f;
		FinalePhase = ECampusFinalePhase::Pending;
		FinaleRetryTime = 0.f;
	}
}

void ACampusGameMode::FastTravelTo(int32 LandmarkIdx)
{
	ACampusCharacter* P = Cast<ACampusCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (!P || FinalePhase >= ECampusFinalePhase::Entrance) return;

	FVector Dest = TeachingPlaza;
	FString Label = TEXT("礼仪广场");
	switch (LandmarkIdx)
	{
	case 1: Dest = FVector(9500.f, 2193.f, 100.f);  Label = TEXT("求真路 · 教学楼群"); break;
	case 2: break;
	case 3: Dest = FVector(62700.f, 36500.f, 100.f);Label = TEXT("北操场"); break;
	case 4: Dest = FVector(-4000.f, 7219.f, 100.f); Label = TEXT("钟楼西侧广场"); break;
	default: break;
	}
	if (!FindWalkableCharacterLocation(*GetWorld(), *P, Dest) || !P->TeleportTo(Dest, P->GetActorRotation()))
	{
		PushToast(TEXT("目的地附近没有安全落点"), 3.0f);
		return;
	}
	P->GetCharacterMovement()->StopMovementImmediately();
	PushToast(FString::Printf(TEXT("快速传送 -> %s"), *Label), 3.0f);
	SpawnEnemiesNearPlayer(4);
}

FString ACampusGameMode::GetZoneName(const FVector& Pos) const
{
	if (FVector::Dist2D(Pos, FVector(579.f, 9708.f, 0.f)) < 8500.f) return TEXT("礼仪广场 · D楼");
	if (FVector::Dist2D(Pos, FVector(18015.f, -284.f, 0.f)) < 9000.f) return TEXT("C楼 · 求真路");
	if (FVector::Dist2D(Pos, FVector(46189.f, -52.f, 0.f)) < 11000.f) return TEXT("A/B楼 教学区");
	if (FVector::Dist2D(Pos, FVector(18969.f, -13750.f, 0.f)) < 9000.f) return TEXT("图书馆");
	if (FVector::Dist2D(Pos, FVector(-1328.f, 7219.f, 0.f)) < 4500.f) return TEXT("钟楼广场");
	if (FVector::Dist2D(Pos, FVector(62700.f, 36500.f, 0.f)) < 15000.f) return TEXT("北操场");
	if (FVector::Dist2D(Pos, FVector(60020.f, -26070.f, 0.f)) < 15000.f) return TEXT("南操场");
	if (FVector::Dist2D(Pos, FVector(-36107.f, 12763.f, 0.f)) < 11000.f) return TEXT("信远楼");
	if (FVector::Dist2D(Pos, FVector(-42061.f, -15537.f, 0.f)) < 11000.f) return TEXT("行政楼 · 东门");
	return TEXT("西电南校区");
}

void ACampusGameMode::RespawnPlayer(ACampusCharacter& Player)
{
	if (StoryAct == 4 && FinalePhase != ECampusFinalePhase::Inactive)
	{
		if (IsValid(FinaleBoss)) FinaleBoss->Destroy();
		FinaleBoss = nullptr;
		FinalePhase = ECampusFinalePhase::Pending;
		FinaleRetryTime = 0.f;
		FinaleTime = 0.f;
	}

	for (TActorIterator<ACampusProjectile> It(GetWorld()); It; ++It) It->Destroy();
	FVector Pos = TeachingPlaza;
	const FRotator Facing(0.f, -90.f, 0.f);
	if (FindWalkableCharacterLocation(*GetWorld(), Player, Pos)) Player.TeleportTo(Pos, Facing);
	Player.GetCharacterMovement()->StopMovementImmediately();
	SetFinaleControls(Player, false);
	if (APlayerController* PC = Cast<APlayerController>(Player.GetController()))
	{
		PC->SetViewTarget(&Player);
		PC->SetControlRotation(Facing);
	}
}

void ACampusGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (ToastTimer > 0.f) ToastTimer -= DeltaSeconds;
	if (StudyCooldown > 0.f) StudyCooldown -= DeltaSeconds;
	if (MissionBannerTimer > 0.f) MissionBannerTimer -= DeltaSeconds;

	if (!bInitialSpawnDone)
	{
		InitialSpawnDelay -= DeltaSeconds;
		if (InitialSpawnDelay <= 0.f)
		{
			bInitialSpawnDone = true;
			SpawnEnemiesNearPlayer(6);
			// Scatter 3 welcoming glowing 学分 coins right in the plaza!
			if (ACharacter* P = UGameplayStatics::GetPlayerCharacter(this, 0))
			{
				for (int32 i = 0; i < 3; ++i)
				{
					FVector CPos = P->GetActorLocation() + P->GetActorForwardVector() * (640.f + i * 95.f) + FVector(FMath::FRandRange(-80.f, 80.f), 0.f, 60.f);
					FActorSpawnParameters SP;
					SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					if (ACampusPickup* C = GetWorld()->SpawnActor<ACampusPickup>(ACampusPickup::StaticClass(), CPos, FRotator::ZeroRotator, SP))
					{
						C->InitPickup(ECampusPickupType::CreditCoin, 1.0f, FVector(0, 0, 180.f));
					}
				}
			}
		}
		return;
	}

	// Animate AAA Title Screen Camera Orbit: heroic low-angle GTA-6 sweep framing 西小电, squad, trees & Teaching Buildings!
	ACharacter* Player = UGameplayStatics::GetPlayerCharacter(this, 0);
	if (bInTitleScreen && TitleCamActor && Player)
	{
		TitleOrbitAngle += DeltaSeconds * 9.f;
		const float Rad = FMath::DegreesToRadians(TitleOrbitAngle);
		const FVector PPos = Player->GetActorLocation();
		const FVector LookAt = PPos + FVector(-110.f, -380.f, 128.f);
		const float SwayX = 280.f + FMath::Sin(Rad) * 260.f;
		const float SwayY = 390.f + FMath::Cos(Rad * 0.7f) * 90.f;
		const FVector CamPos = PPos + FVector(SwayX, SwayY, 105.f + FMath::Sin(Rad * 1.4f) * 22.f);
		TitleCamActor->SetActorLocationAndRotation(CamPos, (LookAt - CamPos).Rotation());
		return;
	}

	// Animate 3-Shot Opening Intro Cutscene (~5.2s)!
	if (bInIntroCutscene && TitleCamActor && Player)
	{
		IntroTimer += DeltaSeconds;
		const FVector PPos = Player->GetActorLocation();
		if (IntroTimer < 1.85f)
		{
			const float T = IntroTimer / 1.85f;
			IntroSubtitle = TEXT("西安电子科技大学 · 南校区 · 期末周前夜");
			const FVector StartCam = PPos + FVector(2200.f, 1600.f, 1350.f);
			const FVector EndCam   = PPos + FVector(650.f,  -450.f, 420.f);
			const FVector CamPos = FMath::Lerp(StartCam, EndCam, FMath::InterpEaseInOut(0.f, 1.f, T, 2.f));
			TitleCamActor->SetActorLocationAndRotation(CamPos, (PPos + FVector(0, -180, 90) - CamPos).Rotation());
		}
		else if (IntroTimer < 3.65f)
		{
			const float T = (IntroTimer - 1.85f) / 1.80f;
			IntroSubtitle = TEXT("教务处全面封锁求真路：你的学分正面临清零危机！");
			const FVector StartCam = PPos + FVector(-580.f, -920.f, 180.f);
			const FVector EndCam   = PPos + FVector(520.f,  -780.f, 220.f);
			const FVector CamPos = FMath::Lerp(StartCam, EndCam, T);
			TitleCamActor->SetActorLocationAndRotation(CamPos, (PPos + FVector(0, -450, 95) - CamPos).Rotation());
		}
		else if (IntroTimer < 5.20f)
		{
			const float T = (IntroTimer - 3.65f) / 1.55f;
			IntroSubtitle = TEXT("第一章 · 逃离早八，夺回学分！");
			const FVector BackCam = PPos - Player->GetActorForwardVector() * 440.f + FVector(0, 0, 175.f);
			const FVector StartCam = PPos + FVector(480.f, -200.f, 260.f);
			const FVector CamPos = FMath::Lerp(StartCam, BackCam, FMath::InterpEaseOut(0.f, 1.f, T, 2.2f));
			TitleCamActor->SetActorLocationAndRotation(CamPos, (PPos + FVector(0, 0, 80) - CamPos).Rotation());
		}
		else
		{
			FinishIntroCutscene();
		}
		return;
	}

	if (IsFinaleCinematic())
	{
		TickFinale(DeltaSeconds);
		return;
	}
	if (FinalePhase == ECampusFinalePhase::Pending)
	{
		FinaleRetryTime -= DeltaSeconds;
		if (FinaleRetryTime <= 0.f && !TryStartFinale()) FinaleRetryTime = 1.f;
		return;
	}
	if (FinalePhase == ECampusFinalePhase::Fight || IsGameplayBlocked()) return;

	int32 Alive = 0;
	for (TActorIterator<ACampusEnemy> It(GetWorld()); It; ++It)
	{
		if (*It && !(*It)->bIsDead) Alive++;
	}
	AliveEnemies = Alive;

	if (Alive == 0)
	{
		if (NextWaveTimer <= 0.f)
		{
			NextWaveTimer = 2.6f;
			PushToast(TEXT("波次清空！2.6 秒后增援赶到教学楼广场！"), 2.4f);
		}
		else
		{
			NextWaveTimer -= DeltaSeconds;
			if (NextWaveTimer <= 0.f)
			{
				WaveNumber++;
				SpawnEnemiesNearPlayer(FMath::Clamp(5 + WaveNumber, 6, 10));
			}
		}
	}
}

