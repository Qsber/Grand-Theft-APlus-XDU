#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Styling/SlateBrush.h"
#include "CampusHUD.generated.h"

struct FCompositeFont;

struct FCampusMapLabel
{
 FString Name;
 FString ShortName;
 FVector2D UV;
 float MinZoom = 1.f;
};
class UTexture2D;

UCLASS()
class XIDIANCAMPUSAIRSIM_API ACampusHUD : public AHUD
{
	GENERATED_BODY()

public:
	ACampusHUD();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void DrawHUD() override;

	float SmoothFPS = 60.f;
	TSharedPtr<const FCompositeFont> CompositeFont;

	UPROPERTY() UTexture2D* TexExecuteIcon = nullptr;
	UPROPERTY() UTexture2D* TexRadar = nullptr;
	UPROPERTY() UTexture2D* TexFullMap = nullptr;

	UPROPERTY() TArray<UTexture2D*> RuntimeUITextures;
 TArray<FCampusMapLabel> CampusLabels;
 FSlateBrush TitleArt, DefeatArt, MapSeal;
 FSlateBrush FlatClearGlyphs, FlatClearHeart, FlatClearStars[2], FlatClearWeapons[5];
 bool bTitleStartPrompt=false;
 bool bRegisteredMapStyle=false;
 TSharedPtr<const FCompositeFont> MapFont;
 TSharedPtr<const FCompositeFont> NumberFont;
 FSlateBrush BrushExecuteIcon;
	FSlateBrush BrushRadar;
	FSlateBrush BrushFullMap;

protected:
	TSharedPtr<class SWidget> OverlayWidget;
};
