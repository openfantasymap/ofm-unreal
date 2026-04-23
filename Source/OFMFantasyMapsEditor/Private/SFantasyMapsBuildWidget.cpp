#include "SFantasyMapsBuildWidget.h"

#include "CoordinateProjector.h"
#include "FantasyMapSceneBuilder.h"
#include "FantasyMapsClient.h"
#include "FeatureMapping.h"

#include "Async/Async.h"
#include "Editor.h"
#include "Engine/Selection.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "PropertyCustomizationHelpers.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SNumericEntryBox.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "SFantasyMapsBuildWidget"

void SFantasyMapsBuildWidget::Construct(const FArguments& InArgs)
{
	ChildSlot
	[
		SNew(SScrollBox)
		+ SScrollBox::Slot().Padding(8)
		[
			SNew(SVerticalBox)

			+ SVerticalBox::Slot().AutoHeight().Padding(2)
			[
				SNew(STextBlock).Text(LOCTEXT("Heading", "Open Fantasy Maps → Unreal"))
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 14))
			]

			+ SVerticalBox::Slot().AutoHeight().Padding(2)
			[
				SNew(STextBlock).Text(LOCTEXT("MapSection", "Map"))
			]

			+ SVerticalBox::Slot().AutoHeight().Padding(2)
			[
				SNew(SEditableTextBox)
				.Text_Lambda([this]() { return MapNameText; })
				.OnTextChanged(this, &SFantasyMapsBuildWidget::OnMapNameChanged)
			]

			+ SVerticalBox::Slot().AutoHeight().Padding(2)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(2)
				[
					SNew(SButton)
					.IsEnabled_Lambda([this]() { return !bBusy; })
					.Text(LOCTEXT("LoadCatalog", "Load catalog"))
					.OnClicked(this, &SFantasyMapsBuildWidget::OnLoadCatalog)
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(2)
				[
					SNew(SButton)
					.IsEnabled_Lambda([this]() { return !bBusy; })
					.Text(LOCTEXT("PreviewLayers", "Preview layers"))
					.OnClicked(this, &SFantasyMapsBuildWidget::OnPreviewLayers)
				]
			]

			+ SVerticalBox::Slot().AutoHeight().Padding(2)
			[
				SAssignNew(CatalogCombo, SComboBox<TSharedPtr<FString>>)
				.OptionsSource(&CatalogOptions)
				.OnGenerateWidget(this, &SFantasyMapsBuildWidget::MakeCatalogRow)
				.OnSelectionChanged(this, &SFantasyMapsBuildWidget::OnCatalogSelected)
				.Visibility_Lambda([this]() { return CatalogOptions.Num() > 0 ? EVisibility::Visible : EVisibility::Collapsed; })
				[
					SNew(STextBlock).Text_Lambda([this]()
					{
						return SelectedCatalogItem.IsValid() ? FText::FromString(*SelectedCatalogItem) : LOCTEXT("ChooseMap", "Select a map");
					})
				]
			]

			+ SVerticalBox::Slot().AutoHeight().Padding(2, 12, 2, 2)
			[
				SNew(STextBlock).Text(LOCTEXT("BuildSection", "Build"))
			]

			+ SVerticalBox::Slot().AutoHeight().Padding(2)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(2).VAlign(VAlign_Center)
				[
					SNew(STextBlock).Text(LOCTEXT("ZoomLabel", "Zoom"))
				]
				+ SHorizontalBox::Slot().FillWidth(1).Padding(2)
				[
					SNew(SSlider).MinValue(0.f).MaxValue(24.f)
					.Value_Lambda([this]() { return Zoom; })
					.OnValueChanged_Lambda([this](float V) { Zoom = V; })
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(2)
				[
					SNew(STextBlock).Text_Lambda([this]() { return FText::AsNumber(Zoom); })
				]
			]

			+ SVerticalBox::Slot().AutoHeight().Padding(2)
			[
				SNew(SNumericEntryBox<float>)
				.Label()[SNew(STextBlock).Text(LOCTEXT("Scale", "Projection scale"))]
				.Value_Lambda([this]() { return TOptional<float>(ProjectionScale); })
				.OnValueChanged_Lambda([this](float V) { ProjectionScale = V; })
			]

			+ SVerticalBox::Slot().AutoHeight().Padding(2)
			[
				SNew(SNumericEntryBox<float>)
				.Label()[SNew(STextBlock).Text(LOCTEXT("OriginLon", "Origin longitude"))]
				.Value_Lambda([this]() { return TOptional<float>(OriginLon); })
				.OnValueChanged_Lambda([this](float V) { OriginLon = V; })
			]

			+ SVerticalBox::Slot().AutoHeight().Padding(2)
			[
				SNew(SNumericEntryBox<float>)
				.Label()[SNew(STextBlock).Text(LOCTEXT("OriginLat", "Origin latitude"))]
				.Value_Lambda([this]() { return TOptional<float>(OriginLat); })
				.OnValueChanged_Lambda([this](float V) { OriginLat = V; })
			]

			+ SVerticalBox::Slot().AutoHeight().Padding(2)
			[
				SNew(SNumericEntryBox<float>)
				.Label()[SNew(STextBlock).Text(LOCTEXT("BaseZ", "Base Z"))]
				.Value_Lambda([this]() { return TOptional<float>(BaseZ); })
				.OnValueChanged_Lambda([this](float V) { BaseZ = V; })
			]

			+ SVerticalBox::Slot().AutoHeight().Padding(2)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(2).VAlign(VAlign_Center)
				[
					SNew(SCheckBox)
					.IsChecked_Lambda([this]() { return bFlipY ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
					.OnCheckStateChanged_Lambda([this](ECheckBoxState S) { bFlipY = (S == ECheckBoxState::Checked); })
					[
						SNew(STextBlock).Text(LOCTEXT("FlipY", "Flip Y axis"))
					]
				]
			]

			+ SVerticalBox::Slot().AutoHeight().Padding(2, 12, 2, 2)
			[
				SNew(STextBlock).Text(LOCTEXT("BoundsSection", "Viewport bounds (lon/lat)"))
			]

			+ SVerticalBox::Slot().AutoHeight().Padding(2)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(2).VAlign(VAlign_Center)
				[
					SNew(SCheckBox)
					.IsChecked_Lambda([this]() { return bUseBounds ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
					.OnCheckStateChanged_Lambda([this](ECheckBoxState S) { bUseBounds = (S == ECheckBoxState::Checked); })
					[
						SNew(STextBlock).Text(LOCTEXT("BoundsEnable", "Limit to bounding box"))
					]
				]
			]

			+ SVerticalBox::Slot().AutoHeight().Padding(2)
			[
				SNew(SNumericEntryBox<float>)
				.Label()[SNew(STextBlock).Text(LOCTEXT("BoundsMinLon", "Min longitude"))]
				.IsEnabled_Lambda([this]() { return bUseBounds; })
				.Value_Lambda([this]() { return TOptional<float>(BoundsMinLon); })
				.OnValueChanged_Lambda([this](float V) { BoundsMinLon = V; })
			]

			+ SVerticalBox::Slot().AutoHeight().Padding(2)
			[
				SNew(SNumericEntryBox<float>)
				.Label()[SNew(STextBlock).Text(LOCTEXT("BoundsMinLat", "Min latitude"))]
				.IsEnabled_Lambda([this]() { return bUseBounds; })
				.Value_Lambda([this]() { return TOptional<float>(BoundsMinLat); })
				.OnValueChanged_Lambda([this](float V) { BoundsMinLat = V; })
			]

			+ SVerticalBox::Slot().AutoHeight().Padding(2)
			[
				SNew(SNumericEntryBox<float>)
				.Label()[SNew(STextBlock).Text(LOCTEXT("BoundsMaxLon", "Max longitude"))]
				.IsEnabled_Lambda([this]() { return bUseBounds; })
				.Value_Lambda([this]() { return TOptional<float>(BoundsMaxLon); })
				.OnValueChanged_Lambda([this](float V) { BoundsMaxLon = V; })
			]

			+ SVerticalBox::Slot().AutoHeight().Padding(2)
			[
				SNew(SNumericEntryBox<float>)
				.Label()[SNew(STextBlock).Text(LOCTEXT("BoundsMaxLat", "Max latitude"))]
				.IsEnabled_Lambda([this]() { return bUseBounds; })
				.Value_Lambda([this]() { return TOptional<float>(BoundsMaxLat); })
				.OnValueChanged_Lambda([this](float V) { BoundsMaxLat = V; })
			]

			+ SVerticalBox::Slot().AutoHeight().Padding(2, 12, 2, 2)
			[
				SNew(STextBlock).Text(LOCTEXT("MapperSection", "Feature mapping"))
			]

			+ SVerticalBox::Slot().AutoHeight().Padding(2)
			[
				SNew(SObjectPropertyEntryBox)
				.AllowedClass(UFantasyMapFeatureMapperSet::StaticClass())
				.ObjectPath_Lambda([this]() { return MapperSet ? MapperSet->GetPathName() : FString(); })
				.OnObjectChanged_Lambda([this](const FAssetData& Asset)
				{
					MapperSet = Cast<UFantasyMapFeatureMapperSet>(Asset.GetAsset());
				})
			]

			+ SVerticalBox::Slot().AutoHeight().Padding(2, 12, 2, 2)
			[
				SNew(STextBlock)
				.Visibility(this, &SFantasyMapsBuildWidget::GetLayersSummaryVisibility)
				.Text(this, &SFantasyMapsBuildWidget::GetLayersSummaryText)
				.AutoWrapText(true)
			]

			+ SVerticalBox::Slot().AutoHeight().Padding(2, 8, 2, 2)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1).Padding(2)
				[
					SNew(SButton)
					.IsEnabled_Lambda([this]() { return !bBusy; })
					.Text(LOCTEXT("Build", "Build Scene"))
					.OnClicked(this, &SFantasyMapsBuildWidget::OnBuild)
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(2)
				[
					SNew(SButton)
					.IsEnabled_Lambda([this]() { return bBusy; })
					.Text(LOCTEXT("Cancel", "Cancel"))
					.OnClicked(this, &SFantasyMapsBuildWidget::OnCancel)
				]
			]

			+ SVerticalBox::Slot().AutoHeight().Padding(2, 8, 2, 2)
			[
				SNew(STextBlock)
				.Text(this, &SFantasyMapsBuildWidget::GetStatusText)
				.AutoWrapText(true)
			]
		]
	];
}

void SFantasyMapsBuildWidget::OnMapNameChanged(const FText& NewText)
{
	MapNameText = NewText;
	PreviewStyle.Reset();
}

TSharedRef<SWidget> SFantasyMapsBuildWidget::MakeCatalogRow(TSharedPtr<FString> Item)
{
	return SNew(STextBlock).Text(Item.IsValid() ? FText::FromString(*Item) : FText());
}

void SFantasyMapsBuildWidget::OnCatalogSelected(TSharedPtr<FString> Item, ESelectInfo::Type SelectInfo)
{
	SelectedCatalogItem = Item;
	if (Item.IsValid())
	{
		MapNameText = FText::FromString(*Item);
		PreviewStyle.Reset();
	}
}

void SFantasyMapsBuildWidget::SetStatus(const FText& Text)
{
	StatusText = Text;
}

FText SFantasyMapsBuildWidget::GetLayersSummaryText() const
{
	if (!PreviewStyle.IsValid()) return FText();
	int32 Visible = 0;
	for (const FMapLayer& L : PreviewStyle->Layers) if (L.IsVisibleAtZoom(Zoom)) ++Visible;
	return FText::Format(
		LOCTEXT("LayersSummary", "'{0}' — {1}/{2} layers visible at zoom {3}"),
		FText::FromString(PreviewStyle->Name.IsEmpty() ? MapNameText.ToString() : PreviewStyle->Name),
		FText::AsNumber(Visible),
		FText::AsNumber(PreviewStyle->Layers.Num()),
		FText::AsNumber(Zoom));
}

EVisibility SFantasyMapsBuildWidget::GetLayersSummaryVisibility() const
{
	return PreviewStyle.IsValid() ? EVisibility::Visible : EVisibility::Collapsed;
}

FReply SFantasyMapsBuildWidget::OnLoadCatalog()
{
	bBusy = true;
	SetStatus(LOCTEXT("LoadingCatalog", "Loading catalog..."));
	TWeakPtr<SFantasyMapsBuildWidget> Weak = StaticCastSharedRef<SFantasyMapsBuildWidget>(AsShared());
	FFantasyMapsClient::GetTimelines().Next([Weak](TSharedPtr<FTimelineCatalog> Cat)
	{
		AsyncTask(ENamedThreads::GameThread, [Weak, Cat]()
		{
			TSharedPtr<SFantasyMapsBuildWidget> Self = Weak.Pin();
			if (!Self.IsValid()) return;
			Self->bBusy = false;
			if (!Cat.IsValid())
			{
				Self->SetStatus(LOCTEXT("CatalogFailed", "Catalog load failed"));
				return;
			}
			TArray<FString> Names = Cat->MapNames();
			Names.Sort();
			Self->CatalogOptions.Reset();
			for (const FString& N : Names) Self->CatalogOptions.Add(MakeShared<FString>(N));
			if (Self->CatalogCombo.IsValid()) Self->CatalogCombo->RefreshOptions();
			Self->SetStatus(FText::Format(LOCTEXT("CatalogLoaded", "Catalog loaded: {0} maps"), FText::AsNumber(Names.Num())));
		});
	});
	return FReply::Handled();
}

FReply SFantasyMapsBuildWidget::OnPreviewLayers()
{
	bBusy = true;
	const FString Map = MapNameText.ToString();
	SetStatus(FText::Format(LOCTEXT("LoadingMap", "Loading '{0}'..."), FText::FromString(Map)));
	TWeakPtr<SFantasyMapsBuildWidget> Weak = StaticCastSharedRef<SFantasyMapsBuildWidget>(AsShared());
	FFantasyMapsClient::GetMap(Map).Next([Weak, Map](TSharedPtr<FMapStyle> Style)
	{
		AsyncTask(ENamedThreads::GameThread, [Weak, Map, Style]()
		{
			TSharedPtr<SFantasyMapsBuildWidget> Self = Weak.Pin();
			if (!Self.IsValid()) return;
			Self->bBusy = false;
			if (!Style.IsValid())
			{
				Self->SetStatus(LOCTEXT("PreviewFailed", "Preview load failed"));
				return;
			}
			Self->PreviewStyle = Style;
			Self->SetStatus(FText::Format(
				LOCTEXT("PreviewLoaded", "Loaded '{0}' ({1} layers)"),
				FText::FromString(Style->Name.IsEmpty() ? Map : Style->Name),
				FText::AsNumber(Style->Layers.Num())));
		});
	});
	return FReply::Handled();
}

FReply SFantasyMapsBuildWidget::OnBuild()
{
	bBusy = true;
	const FString Map = MapNameText.ToString();
	const double ZoomCopy = Zoom;
	SetStatus(FText::Format(LOCTEXT("Building", "Building '{0}' at zoom {1}..."), FText::FromString(Map), FText::AsNumber(Zoom)));

	UFantasyMapSceneBuilder* Builder = NewObject<UFantasyMapSceneBuilder>(GetTransientPackage());
	Builder->AddToRoot();
	Builder->MapperSet = MapperSet;
	if (Builder->Projector)
	{
		Builder->Projector->Scale = ProjectionScale;
		Builder->Projector->OriginLon = OriginLon;
		Builder->Projector->OriginLat = OriginLat;
		Builder->Projector->BaseZ = BaseZ;
		Builder->Projector->bFlipY = bFlipY;
	}
	Builder->Bounds.bEnabled = bUseBounds;
	Builder->Bounds.MinLon = BoundsMinLon;
	Builder->Bounds.MinLat = BoundsMinLat;
	Builder->Bounds.MaxLon = BoundsMaxLon;
	Builder->Bounds.MaxLat = BoundsMaxLat;

	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	TSharedPtr<FMapStyle> Cached = PreviewStyle;
	TWeakPtr<SFantasyMapsBuildWidget> Weak = StaticCastSharedRef<SFantasyMapsBuildWidget>(AsShared());

	auto OnStyle = [Weak, Builder, World, Map, ZoomCopy](TSharedPtr<FMapStyle> Style)
	{
		AsyncTask(ENamedThreads::GameThread, [Weak, Builder, World, Map, ZoomCopy, Style]()
		{
			TSharedPtr<SFantasyMapsBuildWidget> Self = Weak.Pin();
			if (!Self.IsValid()) { Builder->RemoveFromRoot(); return; }
			Self->bBusy = false;
			if (!Style.IsValid() || !World)
			{
				Self->SetStatus(LOCTEXT("BuildFailed", "Build failed"));
				Builder->RemoveFromRoot();
				return;
			}
			AActor* Root = Builder->BuildFromStyle(World, *Style, ZoomCopy, Map, nullptr);
			Builder->RemoveFromRoot();
			if (Root && GEditor)
			{
				GEditor->SelectNone(false, true);
				GEditor->SelectActor(Root, true, true);
			}
			Self->SetStatus(FText::Format(
				LOCTEXT("BuildDone", "Built '{0}' at zoom {1}"),
				FText::FromString(Map),
				FText::AsNumber(ZoomCopy)));
		});
	};

	if (Cached.IsValid()) OnStyle(Cached);
	else FFantasyMapsClient::GetMap(Map).Next(OnStyle);

	return FReply::Handled();
}

FReply SFantasyMapsBuildWidget::OnCancel()
{
	bBusy = false;
	SetStatus(LOCTEXT("Cancelled", "Cancelled"));
	return FReply::Handled();
}

#undef LOCTEXT_NAMESPACE
