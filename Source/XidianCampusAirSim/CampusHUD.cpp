#include "CampusHUD.h"
#include "CampusCharacter.h"
#include "CampusEnemy.h"
#include "CampusGameMode.h"
#include "CampusPickup.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Fonts/CompositeFont.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Misc/FileHelper.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "Fonts/FontMeasure.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

static constexpr float MAP_MIN_X = -82500.f;
static constexpr float MAP_MAX_X =  96500.f;
static constexpr float MAP_MIN_Y = -121000.f;
static constexpr float MAP_MAX_Y =  58000.f;

static FVector2D WorldToMapUV(const FVector& W)
{
	return FVector2D(
		(W.X - MAP_MIN_X) / (MAP_MAX_X - MAP_MIN_X),
		(W.Y - MAP_MIN_Y) / (MAP_MAX_Y - MAP_MIN_Y)
	);
}

namespace
{
FVector2D MapHalfSpan(const FVector2D& View, const FSlateBrush& Brush, float Zoom)
{
	const FVector2D Image(FMath::Max(1.f, Brush.ImageSize.X), FMath::Max(1.f, Brush.ImageSize.Y));
	const float CoverScale = FMath::Max(View.X / Image.X, View.Y / Image.Y);
	const FVector2D Half = View / (Image * (2.f * CoverScale * Zoom));
	return FVector2D(FMath::Min(.5f, Half.X), FMath::Min(.5f, Half.Y));
}

FVector2D ClampMapCenter(const FVector2D& Center, const FVector2D& Half)
{
	return FVector2D(FMath::Clamp(Center.X, Half.X, 1.f - Half.X), FMath::Clamp(Center.Y, Half.Y, 1.f - Half.Y));
}

FBox2D SettingsPanel(const FVector2D& View)
{
	const FVector2D Extent(FMath::Min(View.X * .91f, 860.f), FMath::Min(View.Y * .88f, 520.f));
	return FBox2D((View - Extent) * .5f, (View + Extent) * .5f);
}

FBox2D SettingsButton(const FBox2D& Panel, int32 Index)
{
	const FVector2D Size = Panel.GetSize();
	const FVector2D Min = Panel.Min + FVector2D(Size.X * .64f, Size.Y * (.27f + .14f * Index));
	return FBox2D(Min, Min + FVector2D(Size.X * .30f, Size.Y * .105f));
}
}

class SCampusHUDOverlay : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SCampusHUDOverlay) : _OwnerHUD(nullptr) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ACampusHUD>, OwnerHUD)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
		OwnerHUD = InArgs._OwnerHUD;
		SetVisibility(EVisibility::Visible);
	}

	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override
	{
		SetVisibility(IsMenuInteractive() ? EVisibility::Visible : EVisibility::HitTestInvisible);
	}

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1280.f, 720.f); }

	bool IsMenuInteractive() const
	{
		ACampusHUD* HUD = OwnerHUD.Get();
		if (!HUD) return false;
		ACampusGameMode* GM = Cast<ACampusGameMode>(UGameplayStatics::GetGameMode(HUD));
		ACampusCharacter* P = Cast<ACampusCharacter>(UGameplayStatics::GetPlayerCharacter(HUD, 0));
		return (GM && GM->bInTitleScreen) || (P && (P->bShowSettings || P->bShowWeaponWheel || P->bShowFullMap));
	}

 virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& MouseEvent) override
 {
  if (!HasMouseCapture()) return FReply::Unhandled();
  ACampusHUD* HUD = OwnerHUD.Get();
  if (!HUD) return FReply::Unhandled();
  auto* Player = Cast<ACampusCharacter>(UGameplayStatics::GetPlayerCharacter(HUD, 0));
  if (!Player || !Player->bShowFullMap) return FReply::Handled().ReleaseMouseCapture();
  const FVector2D Size = Geometry.GetLocalSize();
  if (Size.X <= 0.f || Size.Y <= 0.f) return FReply::Handled();
  const FVector2D Delta = Geometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition())
   - Geometry.AbsoluteToLocal(MouseEvent.GetLastScreenSpacePosition());
  const FVector2D Half = MapHalfSpan(Size, HUD->BrushFullMap, Player->CampusMapZoom);
  const FVector2D Center = ClampMapCenter(Player->CampusMapCenter, Half);
  Player->CampusMapCenter = ClampMapCenter(Center - (Delta / Size) * (2.f * Half), Half);
  return FReply::Handled();
 }

 virtual FReply OnMouseButtonUp(const FGeometry&, const FPointerEvent&) override
 {
  return HasMouseCapture() ? FReply::Handled().ReleaseMouseCapture() : FReply::Unhandled();
 }

 virtual FReply OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event) override
 {
  ACampusHUD* HUD = OwnerHUD.Get();
  if (!HUD) return FReply::Unhandled();
  auto* Player = Cast<ACampusCharacter>(UGameplayStatics::GetPlayerCharacter(HUD, 0));
  if (!Player || !Player->bShowFullMap) return FReply::Unhandled();
  const FVector2D Size = Geometry.GetLocalSize();
  if (Size.X <= 0.f || Size.Y <= 0.f) return FReply::Handled();
  const FVector2D Offset = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition()) / Size - FVector2D(.5f, .5f);
  const float Old = Player->CampusMapZoom;
  const float Zoom = FMath::Clamp(Old * FMath::Pow(1.35f, Event.GetWheelDelta()), 1.f, 6.f);
  const FVector2D OldHalf = MapHalfSpan(Size, HUD->BrushFullMap, Old);
  const FVector2D NewHalf = MapHalfSpan(Size, HUD->BrushFullMap, Zoom);
  const FVector2D Center = ClampMapCenter(Player->CampusMapCenter, OldHalf);
  Player->CampusMapCenter = ClampMapCenter(Center + Offset * (2.f * (OldHalf - NewHalf)), NewHalf);
  Player->CampusMapZoom = Zoom;
  return FReply::Handled();
 }

	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		ACampusHUD* HUD = OwnerHUD.Get();
		if (!HUD) return FReply::Unhandled();
		ACampusGameMode* GM = Cast<ACampusGameMode>(UGameplayStatics::GetGameMode(HUD));
		ACampusCharacter* P = Cast<ACampusCharacter>(UGameplayStatics::GetPlayerCharacter(HUD, 0));
		const FVector2D Local = MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
		const FVector2D Size = MyGeometry.GetLocalSize();

		if (P && P->bShowSettings)
		{
			if (MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
			{
				const FBox2D Panel = SettingsPanel(Size);
				if (SettingsButton(Panel, 0).IsInside(Local)) P->ToggleSettings();
				else if (SettingsButton(Panel, 1).IsInside(Local) && GM) GM->ToggleLowSpecMode();
				else if (SettingsButton(Panel, 2).IsInside(Local)) P->ReturnToTitle();
				else if (SettingsButton(Panel, 3).IsInside(Local)) P->ExitToDesktop();
			}
			return FReply::Handled().ReleaseMouseCapture();
		}
		if (GM && GM->bInIntroCutscene)
		{
			GM->FinishIntroCutscene();
			return FReply::Handled();
		}
  if (GM && GM->bInTitleScreen)
  {
   if (MouseEvent.GetEffectingButton()==EKeys::LeftMouseButton) GM->StartIntroCutscene();
   return FReply::Handled();
  }
  if (P && P->bShowFullMap && MouseEvent.GetEffectingButton()==EKeys::LeftMouseButton)
   return FReply::Handled().CaptureMouse(SharedThis(this));
		if (P && P->bShowWeaponWheel)
		{
			const FVector2D Center = Size * 0.5f;
			const FVector2D D = Local - Center;
			if (D.Size() < 260.f && D.Size() > 30.f)
			{
				float Ang = FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)) + 90.f;
				if (Ang < 0.f) Ang += 360.f;
				const int32 Slot = FMath::Clamp(FMath::FloorToInt(Ang / 72.f), 0, 4);
				P->SelectWeapon(static_cast<ECampusWeaponType>(Slot));
				P->bShowWeaponWheel = false;
				if (APlayerController* PC = HUD->GetOwningPlayerController())
				{
					PC->bShowMouseCursor = false;
					FInputModeGameOnly Mode; PC->SetInputMode(Mode);
				}
				return FReply::Handled();
			}
		}
		return FReply::Unhandled();
	}

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
	{
		ACampusHUD* HUD = OwnerHUD.Get();
		if (!HUD || !HUD->GetWorld()) return LayerId;

		const FVector2D Size = AllottedGeometry.GetLocalSize();
		const FSlateBrush* White = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
		APlayerController* PC = HUD->GetOwningPlayerController();
		ACampusCharacter* Player = Cast<ACampusCharacter>(UGameplayStatics::GetPlayerCharacter(HUD, 0));
		ACampusGameMode* GM = Cast<ACampusGameMode>(UGameplayStatics::GetGameMode(HUD));
		const float TimeNow = HUD->GetWorld()->GetTimeSeconds();

		// GTA 6 Vice-City color palette
		const FLinearColor ColNavy(0.05f, 0.06f, 0.14f, 0.80f);
		const FLinearColor ColMagenta(1.00f, 0.22f, 0.62f, 1.0f);
		const FLinearColor ColSunset(1.00f, 0.62f, 0.16f, 1.0f);
		const FLinearColor ColCyan(0.16f, 0.92f, 1.00f, 1.0f);
		const FLinearColor ColGold(1.00f, 0.85f, 0.20f, 1.0f);
		const FLinearColor ColGreen(0.18f, 0.92f, 0.45f, 1.0f);

		auto MakeFont = [&](int32 Pt) -> FSlateFontInfo {
			return HUD->CompositeFont.IsValid() ? FSlateFontInfo(HUD->CompositeFont, Pt) : FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), Pt);
		};
		auto DrawBox = [&](float X, float Y, float W, float H, const FLinearColor& Col, int32 Lyr) {
			FSlateDrawElement::MakeBox(OutDrawElements, Lyr, AllottedGeometry.ToPaintGeometry(FVector2D(X, Y), FVector2D(W, H)), White, ESlateDrawEffect::None, Col);
		};
		auto DrawBorder = [&](float X, float Y, float W, float H, float T, const FLinearColor& Col, int32 Lyr) {
			DrawBox(X, Y, W, T, Col, Lyr);
			DrawBox(X, Y + H - T, W, T, Col, Lyr);
			DrawBox(X, Y, T, H, Col, Lyr);
			DrawBox(X + W - T, Y, T, H, Col, Lyr);
		};
		auto DrawStr = [&](const FString& Str, float X, float Y, int32 Pt, const FLinearColor& Col, int32 Lyr) {
			FSlateFontInfo FI = MakeFont(Pt);
			FSlateDrawElement::MakeText(OutDrawElements, Lyr, AllottedGeometry.ToPaintGeometry(FVector2D(X + 2.f, Y + 2.f), FVector2D(1.f, 1.f)), Str, FI, ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.88f * Col.A));
			FSlateDrawElement::MakeText(OutDrawElements, Lyr + 1, AllottedGeometry.ToPaintGeometry(FVector2D(X, Y), FVector2D(1.f, 1.f)), Str, FI, ESlateDrawEffect::None, Col);
		};
		auto DrawTex = [&](const FSlateBrush& Brush, float X, float Y, float W, float H, const FLinearColor& Tint, int32 Lyr) {
			FSlateDrawElement::MakeBox(OutDrawElements, Lyr, AllottedGeometry.ToPaintGeometry(FVector2D(X, Y), FVector2D(W, H)), &Brush, ESlateDrawEffect::None, Tint);
		};

		if (Player && Player->bShowSettings)
		{
			const FBox2D Panel = SettingsPanel(Size);
			const FVector2D P = Panel.Min;
			const FVector2D Dim = Panel.GetSize();
			const float S = FMath::Min(Dim.X / 860.f, Dim.Y / 520.f);
			const int32 HeadingPt = FMath::Max(12, FMath::RoundToInt(30.f * S));
			const int32 BodyPt = FMath::Max(8, FMath::RoundToInt(18.f * S));
			const FLinearColor Ink(.83f, .87f, .95f);
			DrawBox(0.f, 0.f, Size.X, Size.Y, FLinearColor(.01f, .02f, .045f, .86f), LayerId + 1);
			DrawBox(P.X, P.Y, Dim.X, Dim.Y, FLinearColor(.025f, .045f, .08f, .98f), LayerId + 2);
			DrawBox(P.X, P.Y, Dim.X, 3.f * S, ColCyan, LayerId + 3);
			DrawStr(TEXT("设置"), P.X + Dim.X * .06f, P.Y + Dim.Y * .06f, HeadingPt, FLinearColor::White, LayerId + 4);
			DrawStr(TEXT("已暂停"), P.X + Dim.X * .064f, P.Y + Dim.Y * .148f, BodyPt, ColCyan, LayerId + 4);
			DrawStr(TEXT("操作说明"), P.X + Dim.X * .064f, P.Y + Dim.Y * .237f, BodyPt, FLinearColor::White, LayerId + 4);
			const TCHAR* Controls[] = {
				TEXT("WASD / 方向键    移动"),
				TEXT("Shift 奔跑    Space 跳跃"),
				TEXT("V 起飞或降落    P 停止旋转"),
				TEXT("飞行中 Space 上升    Ctrl 下降"),
				TEXT("鼠标左键 射击    按住右键 瞄准"),
				TEXT("R 换弹或复活    1–5 切换武器"),
				TEXT("M 地图    B 武器轮盘    Esc 设置")
			};
			for (int32 I = 0; I < UE_ARRAY_COUNT(Controls); ++I)
			{
				DrawStr(Controls[I], P.X + Dim.X * .064f, P.Y + Dim.Y * (.32f + .079f * I), BodyPt, Ink, LayerId + 4);
			}
			const TCHAR* Buttons[] = {
				TEXT("继续游戏"), GM && GM->bLowSpecMode ? TEXT("画质  低配") : TEXT("画质  标准"),
				TEXT("返回标题页面"), TEXT("返回桌面")
			};
			const FVector2D PointerPosition = AllottedGeometry.AbsoluteToLocal(FSlateApplication::Get().GetCursorPos());
			const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
			for (int32 I = 0; I < UE_ARRAY_COUNT(Buttons); ++I)
			{
				const FBox2D Button = SettingsButton(Panel, I);
				const FVector2D ButtonSize = Button.GetSize();
				const bool bHover = Button.IsInside(PointerPosition);
				DrawBox(Button.Min.X, Button.Min.Y, ButtonSize.X, ButtonSize.Y,
					bHover ? FLinearColor(.12f, .25f, .34f) : FLinearColor(.07f, .11f, .17f), LayerId + 4);
				const FVector2D TextSize = Measure->Measure(Buttons[I], MakeFont(BodyPt));
				const FVector2D At = Button.GetCenter() - TextSize * .5f;
				DrawStr(Buttons[I], At.X, At.Y, BodyPt, bHover ? ColCyan : Ink, LayerId + 5);
			}
			return LayerId + 7;
		}


		// ============================================================
		// Title screen
		// ============================================================
		if (GM && GM->bInTitleScreen)
		{
			DrawBox(0.f, 0.f, Size.X, Size.Y, FLinearColor(.024f, .019f, .044f), LayerId);
			const float W = FMath::Min(Size.X, Size.Y * (16.f / 9.f));
			const float H = W * (9.f / 16.f);
			const float X = (Size.X - W) * .5f;
			const float Y = (Size.Y - H) * .5f;
			const bool bHasArt = HUD->TitleArt.GetResourceObject() != nullptr;
			if (bHasArt)
			{
				DrawTex(HUD->TitleArt, X, Y, W, H, FLinearColor::White, LayerId + 1);
			}

			const auto MeasureTitle = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
			auto DrawTitleText = [&](const FString& Text, float AnchorX, float AnchorY, int32 Pt)
			{
				const float TextWidth = MeasureTitle->Measure(Text, MakeFont(Pt)).X;
				DrawStr(Text, X + W * AnchorX - TextWidth * .5f, Y + H * AnchorY, Pt,
					FLinearColor::White, LayerId + 2);
			};
			if (bHasArt)
			{
				DrawTitleText(TEXT("侠盗绩点手"), .925f, .665f, FMath::Clamp(FMath::RoundToInt(H * .026f), 11, 40));
			}
			else
			{
				DrawTitleText(TEXT("侠盗绩点手"), .5f, .38f, FMath::Clamp(FMath::RoundToInt(H * .057f), 15, 60));
				DrawTitleText(TEXT("Grand Theft A+: XDU"), .5f, .49f, FMath::Clamp(FMath::RoundToInt(H * .033f), 12, 46));
			}
			if (!bHasArt || HUD->bTitleStartPrompt)
			{
				DrawTitleText(TEXT("点击或按 Enter 开始"), .5f, .915f, FMath::Clamp(FMath::RoundToInt(H * .025f), 11, 34));
			}
			return LayerId + 3;
		}

		auto DrawCentered = [&](const FString& Text, float Y, int32 Pt, const FLinearColor& Color, int32 Layer)
		{
			const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
			const float Width = Measure->Measure(Text, MakeFont(Pt)).X;
			DrawStr(Text, (Size.X - Width) * .5f, Y, Pt, Color, Layer);
		};

		const bool bFinaleEnded = GM && GM->HasFinaleEnded();
		const bool bInCinematic = GM && (GM->bInIntroCutscene || GM->IsFinaleCinematic());
		if ((Player && Player->CanShowDefeatScreen() && !bInCinematic) || (bFinaleEnded && !Player))
		{
			DrawBox(0.f, 0.f, Size.X, Size.Y, FLinearColor::Black, LayerId + 1);
			if (HUD->DefeatArt.GetResourceObject())
			{
				const FVector2D ArtSize = HUD->DefeatArt.ImageSize;
				const float Scale = FMath::Min(Size.X / ArtSize.X, Size.Y * .87f / ArtSize.Y);
				const FVector2D DrawSize = ArtSize * Scale;
				const FVector2D Position = (Size - DrawSize) * .5f;
				DrawTex(HUD->DefeatArt, Position.X, Position.Y, DrawSize.X, DrawSize.Y, FLinearColor::White, LayerId + 2);
			}
			else
			{
				const int32 Pt = FMath::Clamp(FMath::RoundToInt(FMath::Min(Size.X * .22f, Size.Y * .34f)), 18, 245);
				const FLinearColor Red = FLinearColor::FromSRGBColor(FColor(197, 58, 75));
				const float TextHeight = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()
					->Measure(TEXT("挂科"), MakeFont(Pt)).Y;
				DrawCentered(TEXT("挂科"), (Size.Y - TextHeight) * .5f, Pt, Red, LayerId + 2);
			}
			const int32 PromptPt = FMath::Clamp(FMath::RoundToInt(Size.Y * .026f), 10, 28);
			DrawCentered(bFinaleEnded ? TEXT("R 重试终章 · Esc 设置") : TEXT("R 复活 · Esc 设置"),
				Size.Y * .9f, PromptPt, FLinearColor(.68f, .68f, .68f), LayerId + 3);
			return LayerId + 5;
		}

		if (bInCinematic)
		{
			const float BarH = Size.Y * .12f;
			const float Fade = GM->GetFinaleBlackout();
			if (GM->IsFinaleCinematic() && Player && Player->bIsPlayerDead && Player->ScreenFlashAlpha > .01f)
			{
				FLinearColor Impact = Player->ScreenFlashColor;
				Impact.A = Player->ScreenFlashAlpha;
				DrawBox(0.f, 0.f, Size.X, Size.Y, Impact, LayerId + 1);
			}
			if (Fade > 0.f) DrawBox(0.f, 0.f, Size.X, Size.Y, FLinearColor(0.f, 0.f, 0.f, Fade), LayerId + 1);
			DrawBox(0.f, 0.f, Size.X, BarH, FLinearColor(0.f, 0.f, 0.f, .98f), LayerId + 2);
			DrawBox(0.f, Size.Y - BarH, Size.X, BarH, FLinearColor(0.f, 0.f, 0.f, .98f), LayerId + 2);
			const int32 Pt = FMath::Clamp(FMath::RoundToInt(Size.Y * .031f), 14, 32);
			DrawCentered(GM->IntroSubtitle, Size.Y - BarH * .7f, Pt, FLinearColor::White, LayerId + 5);
			return LayerId + 8;
		}

		if (GM && GM->IsAtVictoryView())
		{
			DrawCentered(TEXT("Esc 设置"), Size.Y * .92f, 15, FLinearColor::White, LayerId + 2);
			return LayerId + 4;
		}

		if (Player && Player->bIsPlayerDead)
		{
			return LayerId;
		}

		// ============================================================
		// Gameplay HUD
		// ============================================================
		if (Player && Player->ScreenFlashAlpha > 0.01f)
		{
			FLinearColor FC = Player->ScreenFlashColor; FC.A = Player->ScreenFlashAlpha;
			DrawBox(0.f, 0.f, Size.X, Size.Y, FC, LayerId++);
		}

		// World combat visuals: tracers, explosion shockwaves, floating HP + fiery ExecuteIcon!
		const float DPIScale = FMath::Max(0.01f, AllottedGeometry.Scale);
		if (PC && Player)
		{
			if (!Player->bIsPlayerDead && !Player->bShowFullMap && !Player->bShowWeaponWheel)
			{
				if (Player->CurrentWeapon != ECampusWeaponType::Fist && !Player->bRidingBike)
				{
					const FVector2D Center = Size * .5f;
					DrawBox(Center.X - 2.f, Center.Y - 2.f, 4.f, 4.f, FLinearColor(0.f, 0.f, 0.f, .8f), LayerId + 2);
					DrawBox(Center.X - 1.f, Center.Y - 1.f, 2.f, 2.f, FLinearColor::White, LayerId + 3);
				}
				if (Player->GetCharacterMovement()->IsFlying())
				{
					DrawCentered(TEXT("P 停止旋转 · V 结束飞行 · Space 上升 · Ctrl 下降"), Size.Y - 36.f, 15, ColCyan, LayerId + 5);
				}
			}

			if (Player->MuzzleFlashTimer > 0.f)
			{
				FVector2D Flash;
				if (UGameplayStatics::ProjectWorldToScreen(PC, Player->MuzzleFlashWorldPos, Flash, false))
				{
					Flash /= DPIScale;
					const float Alpha = FMath::Clamp(Player->MuzzleFlashTimer / .085f, 0.f, 1.f);
					DrawBox(Flash.X - 5.f, Flash.Y - 1.5f, 10.f, 3.f, FLinearColor(1.f, .71f, .24f, Alpha), LayerId + 3);
					DrawBox(Flash.X - 1.5f, Flash.Y - 5.f, 3.f, 10.f, FLinearColor(1.f, .93f, .65f, Alpha), LayerId + 4);
				}
			}
			for (const FWeaponTracer& Tr : Player->Tracers)
			{
				FVector2D P0, P1;
				if (UGameplayStatics::ProjectWorldToScreen(PC, Tr.Start, P0, false) && UGameplayStatics::ProjectWorldToScreen(PC, Tr.End, P1, false))
				{
					TArray<FVector2D> Pts = { P0 / DPIScale, P1 / DPIScale };
					FLinearColor C = Tr.Color; C.A = FMath::Clamp(Tr.Life / FMath::Max(0.01f, Tr.MaxLife), 0.f, 1.f);
					FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 1, AllottedGeometry.ToPaintGeometry(), Pts, ESlateDrawEffect::None, C, true, Tr.Thickness);
				}
			}
			for (const FExplosionRing& Ex : Player->Explosions)
			{
				const float Prog = 1.f - FMath::Clamp(Ex.Life / FMath::Max(0.01f, Ex.MaxLife), 0.f, 1.f);
				const float CurR = Ex.Radius * (0.25f + 0.85f * Prog);
				TArray<FVector2D> Ring;
				for (int32 s = 0; s <= 18; ++s)
				{
					const float A = float(s) / 18.f * 2.f * PI;
					FVector2D SP;
					if (UGameplayStatics::ProjectWorldToScreen(PC, Ex.Center + FVector(FMath::Cos(A) * CurR, FMath::Sin(A) * CurR, 30.f), SP, false))
					{
						Ring.Add(SP / DPIScale);
					}
				}
				if (Ring.Num() >= 3)
				{
					FLinearColor C = Ex.Color; C.A = 1.f - Prog;
					FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 2, AllottedGeometry.ToPaintGeometry(), Ring, ESlateDrawEffect::None, C, true, 6.f * (1.f - Prog) + 1.f);
				}
			}

			const int32 NamePt = FMath::Clamp(FMath::RoundToInt(Size.Y * .022f), 12, 24);
			const auto NameMeasure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
			auto DrawName = [&](const FString& Name, const FVector2D& At, const FLinearColor& Color)
			{
				const float Width = NameMeasure->Measure(Name, MakeFont(NamePt)).X;
				DrawStr(Name, At.X - Width * .5f, At.Y, NamePt, Color, LayerId + 5);
			};

			FVector ViewLocation;
			FRotator ViewRotation;
			PC->GetPlayerViewPoint(ViewLocation, ViewRotation);
			const FCollisionQueryParams NameQuery(SCENE_QUERY_STAT(CampusNameVisibility), true, Player);
			ACampusEnemy* ExecTarget = Player->FindExecutableEnemy();
			for (TActorIterator<ACampusEnemy> It(HUD->GetWorld()); It; ++It)
			{
				ACampusEnemy* E = *It;
				if (!E || E->bIsDead) continue;
				if (FVector::Dist(Player->GetActorLocation(), E->GetActorLocation()) > 4800.f) continue;

				const FVector NameWorldPos = E->GetHeadWorldPos();
				FVector2D SP;
				if (!UGameplayStatics::ProjectWorldToScreen(PC, NameWorldPos, SP, false)) continue;
				SP /= DPIScale;
				if (SP.X < -100.f || SP.X > Size.X + 100.f || SP.Y < -100.f || SP.Y > Size.Y + 100.f) continue;

				FHitResult NameOccluder;
				if (HUD->GetWorld()->LineTraceSingleByChannel(NameOccluder, ViewLocation, NameWorldPos, ECC_Visibility, NameQuery) &&
					NameOccluder.GetActor() != E) continue;
				const bool bBoss = E->Archetype == EEnemyArchetype::Boss;
				DrawName(E->GetDisplayName(), SP - FVector2D(0.f, 18.f + NamePt * 1.3f),
					bBoss ? ColGold : FLinearColor::White);
				if (bBoss) continue;

				const float BarW = 116.f;
				const float BarH = 11.f;
				const float X = SP.X - BarW * 0.5f;
				const float Y = SP.Y - 12.f;
				const float Pct = FMath::Clamp(E->CurrentHP / FMath::Max(1.f, E->MaxHP), 0.f, 1.f);

				DrawBox(X - 2.f, Y - 2.f, BarW + 4.f, BarH + 4.f, FLinearColor(0.02f, 0.02f, 0.06f, 0.85f), LayerId + 2);
				FLinearColor Fill = E->CanBeExecuted()
					? FMath::Lerp(FLinearColor(1.f, 0.14f, 0.08f, 1.f), ColGold, 0.5f + 0.5f * FMath::Sin(TimeNow * 14.f))
					: E->GetBlipColor();
				DrawBox(X, Y, BarW * Pct, BarH, Fill, LayerId + 3);

				// USER UPLOADED FIERY SLASH EXECUTE ICON above <50 HP enemies!
				if (E->CanBeExecuted())
				{
					const bool bInR = (E == ExecTarget);
					const float Pulse = 1.0f + 0.18f * FMath::Sin(TimeNow * 16.f);
					const float ISz = (bInR ? 44.f : 32.f) * Pulse;
					if (HUD->TexExecuteIcon)
					{
						DrawTex(HUD->BrushExecuteIcon, SP.X - ISz * 0.5f, Y - 22.f - NamePt * 1.3f - ISz, ISz, ISz, FLinearColor::White, LayerId + 5);
					}
				}
			}

			for (const FFloatingCombatText& FT : Player->FloatingTexts)
			{
				FVector2D SP;
				if (!UGameplayStatics::ProjectWorldToScreen(PC, FT.WorldLoc, SP, false)) continue;
				SP /= DPIScale;
				FLinearColor C = FT.Color; C.A = FMath::Clamp(FT.Life / FMath::Max(0.01f, FT.MaxLife), 0.f, 1.f);
				DrawStr(FT.Text, SP.X - 34.f, SP.Y - 14.f, 17, C, LayerId + 6);
			}
		}

		// Dramatic screen-center Execute fiery slash icon flash burst!
		if (Player && Player->ExecuteBurstTimer > 0.f && HUD->TexExecuteIcon)
		{
			const float T = Player->ExecuteBurstTimer / 0.55f;
			const float Sz = FMath::Lerp(290.f, 140.f, T);
			FLinearColor Tint(1.f, 1.f, 1.f, FMath::Clamp(T * 1.4f, 0.f, 1.f));
			DrawTex(HUD->BrushExecuteIcon, Size.X * 0.5f - Sz * 0.5f, Size.Y * 0.5f - Sz * 0.5f, Sz, Sz, Tint, LayerId + 12);
		}

		// Subtle center crosshair when wielding gun
		if (Player && Player->CurrentWeapon != ECampusWeaponType::Fist && !Player->bRidingBike && !Player->bShowFullMap)
		{
			const float CX = Size.X * 0.5f, CY = Size.Y * 0.5f;
			DrawBox(CX - 9.f, CY - 1.f, 6.f, 2.f, ColCyan, LayerId + 6);
			DrawBox(CX + 3.f, CY - 1.f, 6.f, 2.f, ColCyan, LayerId + 6);
			DrawBox(CX - 1.f, CY - 9.f, 2.f, 6.f, ColCyan, LayerId + 6);
			DrawBox(CX - 1.f, CY + 3.f, 2.f, 6.f, ColCyan, LayerId + 6);
		}

  const float Scale=FMath::Clamp(FMath::Min(Size.X/1280.f,Size.Y/720.f),.58f,1.8f);
  auto Circle=[&](const FSlateBrush& Brush,FVector2D Center,float Radius,FVector2D UVCenter,float UVRadius,int32 Layer)
  {
   if(!Brush.GetResourceObject())return;
   TArray<FSlateVertex> Vertices;
   TArray<SlateIndex> Triangles;
   const auto Transform=AllottedGeometry.GetAccumulatedRenderTransform();
   Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform,Center,UVCenter,FColor::White));
   for(int32 I=0;I<=64;++I)
   {
    const float Angle=2.f*PI*I/64.f;
    const FVector2D Dir(FMath::Cos(Angle),FMath::Sin(Angle));
    const FVector2D UV=UVCenter+Dir*UVRadius;
    Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform,Center+Dir*Radius,UV,FColor::White));
    if(I) { Triangles.Add(0); Triangles.Add(I); Triangles.Add(I+1); }
   }
   FSlateDrawElement::MakeCustomVerts(OutDrawElements,Layer,FSlateApplication::Get().GetRenderer()->GetResourceHandle(Brush),Vertices,Triangles,nullptr,0,0);
  };
  auto Ring=[&](FVector2D Center,float Radius,const FLinearColor& Color,float Width,int32 Layer)
  {
   TArray<FVector2D> Points;
   for(int32 I=0;I<=64;++I) {const float A=2.f*PI*I/64.f;Points.Add(Center+FVector2D(FMath::Cos(A),FMath::Sin(A))*Radius);}
   FSlateDrawElement::MakeLines(OutDrawElements,Layer,AllottedGeometry.ToPaintGeometry(),Points,ESlateDrawEffect::None,Color,true,Width);
  };
  auto Stat=[&](const FString& Text,FVector2D Pos,int32 Point,const FLinearColor& Color,int32 Layer)
  {
   auto Font=HUD->NumberFont.IsValid()?FSlateFontInfo(HUD->NumberFont,Point):MakeFont(Point);
   Font.OutlineSettings.OutlineSize=2;
   Font.OutlineSettings.OutlineColor=FLinearColor(.04f,.022f,.09f,1.f);
   FSlateDrawElement::MakeText(OutDrawElements,Layer,AllottedGeometry.ToPaintGeometry(Pos,FVector2D(1,1)),Text,Font,ESlateDrawEffect::None,Color);
  };
  // 474x355 reference: measure from viewport height so the 16:9 corners do not stretch.
  const float RefUnit=FMath::Clamp(FMath::Min(Size.X/474.f,Size.Y/355.f),.55f,3.2f);
  if (Player && !Player->bShowFullMap)
  {
   const FVector2D RadarCenter(65.5f*RefUnit,Size.Y-52.f*RefUnit);
   const float RadarRadius=37.5f*RefUnit;
   const FVector2D UV=WorldToMapUV(Player->GetActorLocation());
   Circle(HUD->BrushRadar,RadarCenter,RadarRadius,UV,.073f,LayerId+7);
   Ring(RadarCenter,RadarRadius,FLinearColor(.006f,.006f,.006f,.97f),2.7f*RefUnit,LayerId+9);
   const float Yaw=FMath::DegreesToRadians(Player->GetActorRotation().Yaw);
   const FVector2D Heading(FMath::Cos(Yaw),FMath::Sin(Yaw)), Flank(-Heading.Y,Heading.X);
   TArray<FVector2D> Arrow={RadarCenter+Heading*9*Scale,RadarCenter-Heading*4*Scale+Flank*5*Scale,RadarCenter-Heading*4*Scale-Flank*5*Scale,RadarCenter+Heading*9*Scale};
   FSlateDrawElement::MakeLines(OutDrawElements,LayerId+11,AllottedGeometry.ToPaintGeometry(),Arrow,ESlateDrawEffect::None,FLinearColor(.03f,.02f,.06f),true,5.f*Scale);
   FSlateDrawElement::MakeLines(OutDrawElements,LayerId+12,AllottedGeometry.ToPaintGeometry(),Arrow,ESlateDrawEffect::None,FLinearColor::White,true,2.f*Scale);
   // Artwork compass from the registered R202-derived map. Player heading and the UV sampling are unchanged.
   const FVector2D NorthAt=HUD->bRegisteredMapStyle
    ? RadarCenter+FVector2D(0.469977f,0.882679f)*(RadarRadius-12.f*Scale)-FVector2D(6.f,6.f)*Scale
    : RadarCenter+FVector2D(-6.f,RadarRadius-12.f*Scale);
   Stat(TEXT("N"),NorthAt,FMath::RoundToInt(12*Scale),FLinearColor::White,LayerId+12);
   // Transparent Flat v2: all four rows share a visible cap height and right edge.
   const float S=FMath::Min(Scale,FMath::Min((Size.X-32.f)/330.f,(Size.Y-24.f)/122.f));
   if (S > .25f)
   {
    const float Right=Size.X-133.f*S;
    const float Cell=25.f*S; // 52 colored pixels in each 64-pixel cell -> 20.3125 design units.
    const float Top=13.f*S;
    const float Step=27.f*S;
    const float Edge=56.f/64.f; // Aligned to the right edge of the solid ink, excluding shadow.
    const int32 Layer=LayerId+9;
    const auto Measure=FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    const int32 TextPt=FMath::Max(1,FMath::RoundToInt(18.f*S));
    const FLinearColor Blue=FLinearColor::FromSRGBColor(FColor(113,192,245));
    const FLinearColor Green=FLinearColor::FromSRGBColor(FColor(26,205,133));
    const FLinearColor Red=FLinearColor::FromSRGBColor(FColor(244,99,131));
    const FLinearColor Lit=FLinearColor::FromSRGBColor(FColor(248,160,220));
    const FLinearColor Dark=FLinearColor::FromSRGBColor(FColor(19,94,145));
    const FLinearColor Shade=FLinearColor::FromSRGBColor(FColor(21,13,33));
    const FString Alphabet=TEXT("0123456789:GPA.-");

    auto DrawFlatLine=[&](const FString& Text,int32 Row,float Y,const FLinearColor& Color,float AlignRight=-1.f)
    {
     const float RightEdge = AlignRight >= 0.f ? AlignRight : Right;
     if (!HUD->FlatClearGlyphs.GetResourceObject())
     {
      const FString Fallback=Text.Replace(TEXT("："),TEXT(":"));
      const float Left=RightEdge-Measure->Measure(Fallback,MakeFont(TextPt)).X;
      DrawStr(Fallback,Left,Y,TextPt,Color,Layer);
      return Left;
     }
     float Cursor=RightEdge;
     for (int32 I=Text.Len()-1; I>=0; --I)
     {
      const TCHAR C=Text[I]==TEXT('：')?TEXT(':'):Text[I];
      int32 Index=0;
      if (Alphabet.FindChar(C,Index))
      {
       FSlateBrush Glyph=HUD->FlatClearGlyphs;
       Glyph.SetUVRegion(FBox2D(FVector2D(Index/16.f,Row/4.f),FVector2D((Index+1)/16.f,(Row+1)/4.f)));
       DrawTex(Glyph,Cursor-Edge*Cell,Y,Cell,Cell,FLinearColor::White,Layer+1);
      }
      Cursor-=(C==TEXT(':')?.50f:(C==TEXT('.')?.34f:(C==TEXT(' ')?.42f:.76f)))*Cell;
     }
     return Cursor;
    };
    const FDateTime Clock=FDateTime::Now();
    DrawFlatLine(FString::Printf(TEXT("%02d:%02d"),Clock.GetHour(),Clock.GetMinute()),0,Top,Blue);
    const float DisplayGPA=FMath::Clamp(Player->Credits,0.f,4.f);
    DrawFlatLine(FString::Printf(TEXT("GPA：%.3f"),DisplayGPA),1,Top+Step,Green);

    const float HealthY=Top+2.f*Step;
    const FString HP=FString::FromInt(FMath::CeilToInt(FMath::Max(0.f,Player->CurrentHP)));
    const float HealthLeft=DrawFlatLine(HP,2,HealthY,Red);
    const float HeartX=HealthLeft-Edge*Cell-2.f*S;
    if (HUD->FlatClearHeart.GetResourceObject())
     DrawTex(HUD->FlatClearHeart,HeartX,HealthY,Cell,Cell,FLinearColor::White,Layer+1);
    else
    {
     const FVector2D C(HeartX+Cell*.5f,HealthY+Cell*.49f);
     const TArray<FVector2D> Points={C+FVector2D(-9,-4)*S,C+FVector2D(-7,-8)*S,C+FVector2D(-3,-8)*S,
      C+FVector2D(0,-5)*S,C+FVector2D(3,-8)*S,C+FVector2D(7,-8)*S,C+FVector2D(9,-4)*S,
      C+FVector2D(7,1)*S,C+FVector2D(0,8)*S,C+FVector2D(-7,1)*S,C+FVector2D(-9,-4)*S};
     FSlateDrawElement::MakeLines(OutDrawElements,Layer+1,AllottedGeometry.ToPaintGeometry(),Points,ESlateDrawEffect::None,Red,true,2.f*S);
    }

    constexpr int32 WantedSlotCount=5;
    for (int32 I=0; I<WantedSlotCount; ++I)
    {
     const bool bActive=I<Player->WantedStars;
     const float StarRight=Right-float(WantedSlotCount-1-I)*26.f*S;
     const float StarY=Top+3.f*Step;
     const FSlateBrush& Brush=HUD->FlatClearStars[bActive?1:0];
     if (Brush.GetResourceObject())
      DrawTex(Brush,StarRight-Edge*Cell,StarY,Cell,Cell,FLinearColor::White,Layer+1);
     else
     {
      TArray<FVector2D> Points;
      const FVector2D Center(StarRight-8.8f*S,StarY+.50f*Cell);
      for (int32 J=0; J<=12; ++J)
      {
       const float A=-.5f*PI+PI*float(J)/6.f;
       const float R=(J%2?6.f:10.15f)*S;
       Points.Add(Center+FVector2D(R*FMath::Cos(A),R*FMath::Sin(A)));
      }
      FSlateDrawElement::MakeLines(OutDrawElements,Layer+1,AllottedGeometry.ToPaintGeometry(),Points,ESlateDrawEffect::None,Shade,true,2.5f*S);
      FSlateDrawElement::MakeLines(OutDrawElements,Layer+2,AllottedGeometry.ToPaintGeometry(),Points,ESlateDrawEffect::None,bActive?Lit:Dark,true,1.4f*S);
     }
    }

    const int32 Slot=FMath::Clamp(static_cast<int32>(Player->CurrentWeapon),0,4);
    const FSlateBrush& Equip=HUD->FlatClearWeapons[Slot];
    const float WeaponCenter=Size.X-69.f*S;
    if (Equip.GetResourceObject())
     DrawTex(Equip,WeaponCenter-53.f*S,Top+((3.f*Step+Cell)-106.f*S)*.5f,106.f*S,106.f*S,FLinearColor::White,Layer+1);
    else
    {
     const TCHAR* Names[]={TEXT("空手"),TEXT("手枪"),TEXT("步枪"),TEXT("霰弹枪"),TEXT("RPG")};
     const FString Label(Names[Slot]);
     DrawStr(Label,WeaponCenter-Measure->Measure(Label,MakeFont(TextPt)).X*.5f,Top+Step,TextPt,Blue,Layer);
    }

    if (Player->GetMagazineCapacity() > 0)
    {
     const bool bReloading = Player->IsReloading();
     const int32 Reserve = Player->GetReserveRounds();
     const FString Ammo = FString::Printf(TEXT("%02d:%03d"), Player->GetMagazineRounds(), Reserve);
     const float AmmoRight = Size.X - 20.f*S;
     const float AmmoY = Top + 109.f*S;
     DrawFlatLine(Ammo, bReloading ? 2 : 0, AmmoY, bReloading ? ColGold : Blue, AmmoRight);

     const FString ReloadLabel = bReloading ? TEXT("换弹中") : (Reserve > 0 ? TEXT("R 换弹") : TEXT("R 换弹 · 无备弹"));
     const int32 AmmoPt = FMath::Max(10, FMath::RoundToInt(15.f*S));
     DrawStr(ReloadLabel, AmmoRight - Measure->Measure(ReloadLabel,MakeFont(AmmoPt)).X,
      AmmoY + Cell + 3.f*S, AmmoPt, bReloading ? ColGold : FLinearColor::White, Layer+1);
    }
   }
  }

  // One upper-left prompt: explicit overlays keep their original precedence and gameplay timers.
  if (GM && Player && !Player->bShowFullMap && !Player->bShowWeaponWheel && !Player->bIsPlayerDead)
  {
   FString Message;
   if (GM->MissionBannerTimer>0.f && !GM->MissionTitle.IsEmpty())
    Message=GM->MissionTitle+(GM->MissionDesc.IsEmpty()?FString():FString(TEXT("\n"))+GM->MissionDesc);
   else if (GM->ToastTimer>0.f && !GM->ToastMsg.IsEmpty())
    Message=GM->ToastMsg;
   else
    Message=GM->MissionDesc;

   if (!Message.IsEmpty())
   {
    const float BoxX=20.f*RefUnit, BoxY=21.f*RefUnit;
    const float PadX=4.5f*RefUnit, PadY=3.f*RefUnit;
    const float MinW=154.f*RefUnit;
    const float MaxW=FMath::Min(184.f*RefUnit,.42f*Size.X);
    const auto Measure=FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    const float ProbeHeight=FMath::Max(1.f,Measure->Measure(TEXT("任务"),MakeFont(18)).Y);
    const int32 Pt=FMath::Clamp(FMath::RoundToInt(18.f*13.4f*RefUnit/ProbeHeight),7,62);
    FSlateFontInfo Font=MakeFont(Pt);
    Font.OutlineSettings.OutlineSize=FMath::Max(1,FMath::RoundToInt(.55f*RefUnit));
    Font.OutlineSettings.OutlineColor=FLinearColor(0,0,0,.88f);
    const float TextW=FMath::Max(1.f,MaxW-2.f*PadX);
    const float Step=FMath::Max(15.f*RefUnit,Measure->Measure(TEXT("任务"),Font).Y);
    if (NoticeCacheText!=Message || NoticeCachePt!=Pt || NoticeCacheWidth!=FMath::FloorToInt(TextW))
    {
     NoticeCacheText=Message;
     NoticeCachePt=Pt;
     NoticeCacheWidth=FMath::FloorToInt(TextW);
     NoticeCacheRows.Reset();
     TArray<FString> Parts;
     Message.ParseIntoArray(Parts,TEXT("\n"),true);
     for (const FString& Part:Parts)
     {
      FString Row;
      for (TCHAR C:Part)
      {
       FString Next=Row;
       Next.AppendChar(C);
       if (!Row.IsEmpty() && Measure->Measure(Next,Font).X>TextW)
       {
        int32 BreakAt=INDEX_NONE;
        for (int32 J=Row.Len()-1;J>Row.Len()*3/5;--J)
         if (Row[J]==TEXT('/') || Row[J]==TEXT(' ') || Row[J]==TEXT('，') || Row[J]==TEXT('。') || Row[J]==TEXT('！'))
         { BreakAt=J; break; }
        if (BreakAt!=INDEX_NONE)
        {
         NoticeCacheRows.Add(Row.Left(BreakAt+1).TrimStartAndEnd());
         Row=Row.Mid(BreakAt+1).TrimStartAndEnd();
        }
        else
        {
         NoticeCacheRows.Add(Row.TrimStartAndEnd());
         Row.Reset();
        }
       }
       if (!Row.IsEmpty() || C!=TEXT(' '))
        Row.AppendChar(C);
      }
      if (!Row.IsEmpty())
       NoticeCacheRows.Add(Row.TrimStartAndEnd());
     }
     if (NoticeCacheRows.Num()>3)
     {
      NoticeCacheRows.SetNum(3);
      FString& Last=NoticeCacheRows[2];
      while (!Last.IsEmpty() && Measure->Measure(Last+TEXT("..."),Font).X>TextW)
       Last=Last.LeftChop(1);
      Last+=TEXT("...");
     }
    }
    float W=MinW;
    for (const FString& Row:NoticeCacheRows)
     W=FMath::Max(W,Measure->Measure(Row,Font).X+2.f*PadX);
    const int32 NoticeLayer=LayerId+13;
    DrawBox(BoxX,BoxY,FMath::Min(W,MaxW),2.f*PadY+Step*NoticeCacheRows.Num(),FLinearColor(0,0,0,.67f),NoticeLayer);
    for (int32 I=0;I<NoticeCacheRows.Num();++I)
    {
     const FVector2D At(BoxX+PadX,BoxY+PadY+I*Step);
     FSlateDrawElement::MakeText(OutDrawElements,NoticeLayer+1,AllottedGeometry.ToPaintGeometry(At,FVector2D(1.f,1.f)),NoticeCacheRows[I],Font,ESlateDrawEffect::None,FLinearColor::White);
    }
   }
  }

  if (Player && Player->bShowFullMap)
  {
   if (Size.X <= 0.f || Size.Y <= 0.f) return LayerId;
   const FVector2D Half = MapHalfSpan(Size, HUD->BrushFullMap, Player->CampusMapZoom);
   const FVector2D Center = ClampMapCenter(Player->CampusMapCenter, Half);
   const FVector2D Min = Center - Half;
   const FVector2D MapScale = Size / (2.f * Half);
   FSlateBrush Map = HUD->BrushFullMap;
   Map.SetUVRegion(FBox2D(Min, Center + Half));
   DrawBox(0.f, 0.f, Size.X, Size.Y, FLinearColor(.67f, .65f, .57f), LayerId + 13);
   DrawTex(Map, 0.f, 0.f, Size.X, Size.Y, FLinearColor::White, LayerId + 14);
   DrawStr(TEXT("已暂停 · 拖动平移 · 滚轮缩放 · M 关闭"), 24.f * Scale, Size.Y - 42.f * Scale,
    FMath::Max(11, FMath::RoundToInt(15.f * Scale)), FLinearColor::White, LayerId+19);
   const float Stamp=160*Scale;
   if (HUD->MapSeal.GetResourceObject())
    DrawTex(HUD->MapSeal,24*Scale,20*Scale,Stamp,Stamp*(170.f/416.f),FLinearColor::White,LayerId+19);
   TArray<FBox2D> Used;
   if (HUD->MapSeal.GetResourceObject()) Used.Add(FBox2D(FVector2D(22*Scale,18*Scale),FVector2D(26*Scale+Stamp,24*Scale+Stamp*(170.f/416.f))));
   const auto Measure=FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
   for (const FCampusMapLabel& Label:HUD->CampusLabels)
   {
    if (Player->CampusMapZoom<Label.MinZoom) continue;
    const FVector2D Pos = (Label.UV - Min) * MapScale;
    const FString& Name=!Label.ShortName.IsEmpty() && Player->CampusMapZoom<2.6f ? Label.ShortName : Label.Name;
    auto Font=HUD->MapFont.IsValid()?FSlateFontInfo(HUD->MapFont,FMath::RoundToInt(13*Scale)):MakeFont(FMath::RoundToInt(13*Scale));
    Font.OutlineSettings.OutlineSize=1;
    Font.OutlineSettings.OutlineColor=FLinearColor(.83f,.69f,.46f);
    const FVector2D TextSize=Measure->Measure(Name,Font);
    const FVector2D P=Pos-FVector2D(TextSize.X*.5f,TextSize.Y);
    const FBox2D Bounds(P-FVector2D(2,1),P+TextSize+FVector2D(2,1));
    if (Bounds.Min.X < 0.f || Bounds.Min.Y < 0.f || Bounds.Max.X > Size.X || Bounds.Max.Y > Size.Y) continue;
    if (Used.ContainsByPredicate([&](const FBox2D& Other){return Other.Intersect(Bounds);})) continue;
    Used.Add(Bounds);
    FSlateDrawElement::MakeText(OutDrawElements,LayerId+16,AllottedGeometry.ToPaintGeometry(P,FVector2D(1,1)),Name,Font,ESlateDrawEffect::None,FLinearColor(.09f,.045f,.02f));
   }
   const FVector2D Marker = (WorldToMapUV(Player->GetActorLocation()) - Min) * MapScale;
   if (Marker.X >= 0.f && Marker.X <= Size.X && Marker.Y >= 0.f && Marker.Y <= Size.Y)
   {
    Ring(Marker,5*Scale,FLinearColor(.72f,.05f,.23f),3.f*Scale,LayerId+18);
   }
   return LayerId+20;
  }


		// ============================================================
		if (Player && Player->bShowWeaponWheel)
		{
			const FVector2D C = Size * 0.5f;
			DrawBox(C.X - 245.f, C.Y - 245.f, 490.f, 490.f, FLinearColor(0.03f, 0.04f, 0.12f, 0.86f), LayerId + 14);
			DrawBorder(C.X - 245.f, C.Y - 245.f, 490.f, 490.f, 2.5f, ColCyan, LayerId + 15);
			const TCHAR* Names[5] = { TEXT("1 拳脚连击"), TEXT("2 教务手枪"), TEXT("3 高数步枪"), TEXT("4 答辩喷子"), TEXT("5 绩点RPG") };
			for (int32 i = 0; i < 5; ++i)
			{
				const float Ang = FMath::DegreesToRadians(-90.f + i * 72.f + 36.f);
				const FVector2D SlotPos = C + FVector2D(FMath::Cos(Ang), FMath::Sin(Ang)) * 145.f;
				const bool Act = (static_cast<int32>(Player->CurrentWeapon) == i);
				DrawBox(SlotPos.X - 70.f, SlotPos.Y - 28.f, 140.f, 56.f, Act ? ColMagenta : ColNavy, LayerId + 15);
				DrawBorder(SlotPos.X - 70.f, SlotPos.Y - 28.f, 140.f, 56.f, 2.f, Act ? ColGold : ColCyan, LayerId + 16);
				DrawStr(Names[i], SlotPos.X - 54.f, SlotPos.Y - 10.f, 14, FLinearColor::White, LayerId + 17);
			}
		}

		if (GM && Player && !Player->bShowFullMap && !Player->bShowWeaponWheel)
		{
			if (const ACampusEnemy* Boss = GM->GetFinaleBoss())
			{
				const float BarWidth = FMath::Min(Size.X * .42f, 510.f);
				const float X = (Size.X - BarWidth) * .5f;
				const float Y = Size.Y * .10f;
				const float Fraction = FMath::Clamp(Boss->CurrentHP / Boss->MaxHP, 0.f, 1.f);
				DrawCentered(Boss->GetDisplayName(), Y - 37.f, 24, ColGold, LayerId + 12);
				DrawBox(X - 2.f, Y - 2.f, BarWidth + 4.f, 15.f, FLinearColor(.04f, .01f, .035f, .9f), LayerId + 11);
				DrawBox(X, Y, BarWidth * Fraction, 11.f, FLinearColor(.91f, .15f, .39f), LayerId + 12);
			}
		}

		return LayerId + 20;
	}

private:
	TWeakObjectPtr<ACampusHUD> OwnerHUD;
 mutable FString NoticeCacheText;
 mutable int32 NoticeCachePt=-1;
 mutable int32 NoticeCacheWidth=-1;
 mutable TArray<FString> NoticeCacheRows;
};

ACampusHUD::ACampusHUD() {}

void ACampusHUD::BeginPlay()
{
	Super::BeginPlay();
	FString FontFilePath;
	const FString PackagedFont = FPaths::ProjectContentDir() / TEXT("CampusGame/UI/simhei.ttf");
	const FString FallbackWinFont = TEXT("C:/Windows/Fonts/simhei.ttf");
	if (FPaths::FileExists(PackagedFont)) FontFilePath = PackagedFont;
	else if (FPaths::FileExists(FallbackWinFont)) FontFilePath = FallbackWinFont;
	if (!FontFilePath.IsEmpty())
	{
		CompositeFont = MakeShared<const FCompositeFont>(FName(TEXT("Default")), FontFilePath, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
	}

	TexExecuteIcon = LoadObject<UTexture2D>(nullptr, TEXT("/Game/CampusGame/UI/T_ExecuteIcon.T_ExecuteIcon"));
	TexRadar       = LoadObject<UTexture2D>(nullptr, TEXT("/Game/CampusGame/UI/T_CampusRadar.T_CampusRadar"));
	TexFullMap     = LoadObject<UTexture2D>(nullptr, TEXT("/Game/CampusGame/UI/T_CampusMapFull.T_CampusMapFull"));

	auto InitBrush = [](FSlateBrush& B, UTexture2D* T, FVector2D Sz) {
		if (T)
		{
			B.SetResourceObject(T);
			B.ImageSize = Sz;
			B.DrawAs = ESlateBrushDrawType::Image;
		}
	};
	InitBrush(BrushExecuteIcon, TexExecuteIcon, FVector2D(128.f, 128.f));
	InitBrush(BrushRadar, TexRadar, FVector2D(1024.f, 1024.f));
	InitBrush(BrushFullMap, TexFullMap, FVector2D(1024.f, 1024.f));
 
 const FString ArtDir=FPaths::ProjectContentDir()/TEXT("CampusGame/UI/Art");
 auto LoadArt=[&](FSlateBrush& Brush,const TCHAR* Name)
 {
  if (UTexture2D* Texture=UKismetRenderingLibrary::ImportFileAsTexture2D(this, ArtDir/Name))
  {
   RuntimeUITextures.Add(Texture);
   Brush.SetResourceObject(Texture);
   Brush.ImageSize=FVector2D(Texture->GetSizeX(), Texture->GetSizeY());
   Brush.DrawAs=ESlateBrushDrawType::Image;
  }
 };
 LoadArt(TitleArt,TEXT("Title.png"));
 LoadArt(DefeatArt,TEXT("Defeat.png"));
 TArray<FString> TitleOptions;
 if (FFileHelper::LoadFileToStringArray(TitleOptions,*(ArtDir/TEXT("TitleSettings.ini"))))
 {
  for (const FString& Option:TitleOptions)
   if (Option.TrimStartAndEnd().Equals(TEXT("ShowStartPrompt=true"),ESearchCase::IgnoreCase))
    bTitleStartPrompt=true;
 }
 // Use the registered pair when valid, with the legacy maps as the fallback.
 const FString StyleContract=TEXT("XDU_UI_MAP_V1|-82500|96500|-121000|58000|X_RIGHT|Y_DOWN|NO_BAKED_LABELS");
 FString MapRegistration;
 if (FFileHelper::LoadFileToString(MapRegistration, *(ArtDir/TEXT("MapStyle/Registration.txt"))) &&
     MapRegistration.TrimStartAndEnd()==StyleContract)
 {
  FSlateBrush ProposedFull, ProposedRadar;
  LoadArt(ProposedFull,TEXT("MapStyle/FullBase.png"));
  LoadArt(ProposedRadar,TEXT("MapStyle/RadarBase.png"));
  const UTexture2D* Full=Cast<UTexture2D>(ProposedFull.GetResourceObject());
  const UTexture2D* Radar=Cast<UTexture2D>(ProposedRadar.GetResourceObject());
  if (Full && Radar && Full->GetSizeX()==Full->GetSizeY() &&
      Full->GetSizeX()>=512 && Full->GetSizeX()<=4096 &&
      Full->GetSizeX()==Radar->GetSizeX() && Full->GetSizeY()==Radar->GetSizeY())
  {
   BrushFullMap=ProposedFull;
   BrushRadar=ProposedRadar;
   bRegisteredMapStyle=true;
  }
  else
   UE_LOG(LogTemp,Warning,TEXT("MapStyle: invalid registered texture pair; keeping existing map and radar."));
 }
 LoadArt(FlatClearGlyphs,TEXT("FlatV2Clear/Glyphs.png"));
 LoadArt(FlatClearHeart,TEXT("FlatV2Clear/Heart.png"));
 LoadArt(FlatClearStars[0],TEXT("FlatV2Clear/StarOff.png"));
 LoadArt(FlatClearStars[1],TEXT("FlatV2Clear/StarOn.png"));
 const TCHAR* FlatClearNames[]={TEXT("FlatV2Clear/Fist.png"),TEXT("FlatV2Clear/Pistol.png"),TEXT("FlatV2Clear/Rifle.png"),TEXT("FlatV2Clear/Shotgun.png"),TEXT("FlatV2Clear/RPG.png")};
 bool bFlatClearReady=FlatClearGlyphs.GetResourceObject() && FlatClearHeart.GetResourceObject() &&
  FlatClearStars[0].GetResourceObject() && FlatClearStars[1].GetResourceObject();
 for (int32 I=0;I<5;++I)
 {
  LoadArt(FlatClearWeapons[I],FlatClearNames[I]);
  bFlatClearReady=bFlatClearReady && (FlatClearWeapons[I].GetResourceObject()!=nullptr);
 }
 if (!bFlatClearReady)
  UE_LOG(LogTemp, Warning, TEXT("Flat HUD: missing one or more textures under CampusGame/UI/Art/FlatV2Clear; using frameless fallback."));
 TArray<FString> Lines;
 if (bRegisteredMapStyle)
  FFileHelper::LoadFileToStringArray(Lines,*(ArtDir/TEXT("MapStyle/MapLabels.tsv")));
 else
 {
  LoadArt(BrushFullMap,TEXT("MapBase.png"));
  LoadArt(BrushRadar,TEXT("Radar.png"));
  LoadArt(MapSeal,TEXT("MapSeal.png"));
  FFileHelper::LoadFileToStringArray(Lines,*(ArtDir/TEXT("MapLabels.tsv")));
 }
 for(const FString& Line:Lines)
 {
  TArray<FString> Parts;
  Line.ParseIntoArray(Parts,TEXT("\t"),false);
  if(Parts.Num()!=5) continue;
  FCampusMapLabel& Label=CampusLabels.AddDefaulted_GetRef();
  Label.Name=Parts[0];
  Label.ShortName=Parts[1];
  Label.UV=FVector2D(FCString::Atof(*Parts[2]),FCString::Atof(*Parts[3]));
  Label.MinZoom=FCString::Atof(*Parts[4]);
 }
 auto LoadFont=[](const TCHAR* File)->TSharedPtr<const FCompositeFont>
 {
  if (!FPaths::FileExists(File)) return nullptr;
  return MakeShared<const FCompositeFont>(FName(TEXT("Default")), FString(File), EFontHinting::Default,EFontLoadingPolicy::LazyLoad);
 };
 MapFont=LoadFont(TEXT("C:/Windows/Fonts/simkai.ttf"));
 NumberFont=LoadFont(TEXT("C:/Windows/Fonts/ariblk.ttf"));

	if (GEngine && GEngine->GameViewport)
	{
		OverlayWidget = SNew(SCampusHUDOverlay).OwnerHUD(this);
		GEngine->GameViewport->AddViewportWidgetContent(OverlayWidget.ToSharedRef(), 10);
	}
}

void ACampusHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (OverlayWidget.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(OverlayWidget.ToSharedRef());
		OverlayWidget.Reset();
	}
	Super::EndPlay(EndPlayReason);
}

void ACampusHUD::DrawHUD()
{
	Super::DrawHUD();
	const float Dt = FMath::Max(0.001f, GetWorld()->GetDeltaSeconds());
	SmoothFPS = FMath::Lerp(SmoothFPS, 1.f / Dt, 0.08f);
}

