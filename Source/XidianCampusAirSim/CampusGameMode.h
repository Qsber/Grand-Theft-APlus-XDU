#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "CampusWeaponTypes.h"
#include "CampusGameMode.generated.h"

class ACampusEnemy;
class ACameraActor;
class ACampusCharacter;

enum class ECampusFinalePhase : uint8
{
	Inactive,
	Pending,
	Entrance,
	Fight,
	Defeat,
	Ended,
	VictoryFall,
	VictoryView,
	VictoryRest
};

UCLASS()
class XIDIANCAMPUSAIRSIM_API ACampusGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ACampusGameMode();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	virtual APawn* SpawnDefaultPawnFor_Implementation(AController* NewPlayer, AActor* StartSpot) override;

	// Title screen & AAA intro cutscene
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flow")
	bool bInTitleScreen = true;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flow")
	bool bInIntroCutscene = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flow")
	bool bLowSpecMode = false;

	int32 TitleMenuIndex = 0;
	float TitleOrbitAngle = 0.f;
	float IntroTimer = 0.f;
	FString IntroSubtitle;

	void StartIntroCutscene();
	void FinishIntroCutscene();
	void StartInstantPlay();
	void ToggleLowSpecMode();

	// Waves, story & progress
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Game")
	int32 WaveNumber = 1;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Game")
	int32 KillCount = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Game")
	int32 ExecuteCount = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Game")
	int32 AliveEnemies = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Story")
	int32 StoryAct = 1;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Story")
	bool bMissionPassed = false;

	FString MissionTitle;
	FString MissionDesc;
	FVector WaypointWorldPos = FVector::ZeroVector;
	FString ToastMsg;
	float ToastTimer = 0.f;
	float MissionBannerTimer = 0.f;

	void PushToast(const FString& Msg, float Duration = 4.5f);
	void SpawnEnemiesNearPlayer(int32 Count, bool bStudyWave = false);
	void RefreshStudyWave();
	bool IsFinaleCinematic() const;
	bool HasFinaleEnded() const { return FinalePhase == ECampusFinalePhase::Ended; }
	bool IsAtVictoryView() const { return FinalePhase == ECampusFinalePhase::VictoryRest; }
	bool IsGameplayBlocked() const
	{
		return bInTitleScreen || bInIntroCutscene || IsFinaleCinematic()
			|| HasFinaleEnded() || FinalePhase == ECampusFinalePhase::VictoryRest;
	}
	const ACampusEnemy* GetFinaleBoss() const { return FinaleBoss; }
	void StartFinaleDefeat();
	void ResolveBossFinishingHit(ACampusEnemy& Boss);
	float GetFinaleBlackout() const;
	void NotifyEnemyKilled(ACampusEnemy* Enemy, bool bWasExecute);
	void RespawnPlayer(ACampusCharacter& Player);
	void FastTravelTo(int32 LandmarkIdx);
	FString GetZoneName(const FVector& Pos) const;

protected:
	void SetupTitleCamera();
	void UpdateStoryProgress();
	ACampusEnemy* SpawnCampusEnemy(EEnemyArchetype Type, FVector Position, const FVector& FacePoint);
	bool TryStartFinale();
	void TickFinale(float DeltaSeconds);
	void StartTowerView(ACampusCharacter& Player);
	void SetFinaleControls(ACampusCharacter& Player, bool bLock);

	UPROPERTY()
	ACameraActor* TitleCamActor = nullptr;

	bool bInitialSpawnDone = false;
	float InitialSpawnDelay = 0.35f;
	float NextWaveTimer = 0.f;
	UPROPERTY()
	ACampusEnemy* FinaleBoss = nullptr;

	ECampusFinalePhase FinalePhase = ECampusFinalePhase::Inactive;
	float FinaleTime = 0.f;
	float FinaleRetryTime = 0.f;
	float StudyCooldown = 0.f;
	bool bFinaleInputLocked = false;
	int32 ActKills = 0;
};
