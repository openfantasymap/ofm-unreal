#pragma once

#include "CoreMinimal.h"
#include "FantasyMapsTypes.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Input/SComboBox.h"

class UFantasyMapFeatureMapperSet;

class SFantasyMapsBuildWidget : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFantasyMapsBuildWidget) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	FText MapNameText = FText::FromString(TEXT("sta"));
	float Zoom = 6.f;
	float ProjectionScale = 100.f;
	float OriginLon = 0.f;
	float OriginLat = 0.f;
	float BaseZ = 0.f;
	bool bFlipY = false;

	bool bUseBounds = false;
	float BoundsMinLon = -180.f;
	float BoundsMinLat = -90.f;
	float BoundsMaxLon = 180.f;
	float BoundsMaxLat = 90.f;

	UFantasyMapFeatureMapperSet* MapperSet = nullptr;

	TSharedPtr<FMapStyle> PreviewStyle;
	FText StatusText;

	TArray<TSharedPtr<FString>> CatalogOptions;
	TSharedPtr<FString> SelectedCatalogItem;
	TSharedPtr<SComboBox<TSharedPtr<FString>>> CatalogCombo;

	bool bBusy = false;

	void OnMapNameChanged(const FText& NewText);
	FReply OnLoadCatalog();
	FReply OnPreviewLayers();
	FReply OnBuild();
	FReply OnCancel();

	TSharedRef<SWidget> MakeCatalogRow(TSharedPtr<FString> Item);
	void OnCatalogSelected(TSharedPtr<FString> Item, ESelectInfo::Type SelectInfo);

	FText GetStatusText() const { return StatusText; }
	FText GetLayersSummaryText() const;
	EVisibility GetLayersSummaryVisibility() const;

	void SetStatus(const FText& Text);
};
