#include "FeatureMapping.h"

#include "CoordinateProjector.h"
#include "FantasyMapSceneBuilder.h"
#include "GeoUtils.h"
#include "FeatureProperties.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"
#include "Internationalization/Regex.h"
#include "Components/SceneComponent.h"

UCoordinateProjector* FFeatureBuildContext::GetProjector() const
{
	return Builder ? Builder->Projector : nullptr;
}

bool UBlueprintFeatureMapper::Matches(const FMapLayer& Layer, const FGeoJsonFeature& Feature) const
{
	if (!ActorClass) return false;

	if (!LayerIdPattern.IsEmpty())
	{
		FRegexPattern Pattern(LayerIdPattern);
		FRegexMatcher Matcher(Pattern, Layer.Id);
		if (!Matcher.FindNext()) return false;
	}
	if (!SourceLayerPattern.IsEmpty())
	{
		FRegexPattern Pattern(SourceLayerPattern);
		FRegexMatcher Matcher(Pattern, Layer.SourceLayer);
		if (!Matcher.FindNext()) return false;
	}
	if (!GeometryType.IsEmpty() && Feature.Geometry.Type != GeometryType)
	{
		return false;
	}
	return true;
}

TArray<FVec2d> UBlueprintFeatureMapper::ResolvePositions(const FGeoJsonGeometry& Geom) const
{
	switch (Placement)
	{
		case EPrefabPlacement::EachPoint:
			return OFMFantasyMaps::ExtractPoints(Geom);
		case EPrefabPlacement::FirstPoint:
		{
			TArray<FVec2d> Pts = OFMFantasyMaps::ExtractPoints(Geom);
			return Pts.Num() > 0 ? TArray<FVec2d>{ Pts[0] } : TArray<FVec2d>{};
		}
		case EPrefabPlacement::Centroid:
		default:
			return TArray<FVec2d>{ OFMFantasyMaps::Centroid(Geom) };
	}
}

AActor* UBlueprintFeatureMapper::Build(const FFeatureBuildContext& Ctx)
{
	if (!ActorClass || !Ctx.World) return nullptr;

	UCoordinateProjector* Projector = Ctx.GetProjector();
	if (!Projector) return nullptr;

	const TArray<FVec2d> Positions = ResolvePositions(Ctx.Feature.Geometry);
	if (Positions.Num() == 0) return nullptr;

	const FString Name = FTextTemplate::Expand(NameTemplate, Ctx.Feature.Properties, TEXT("feature"));

	FActorSpawnParameters Params;
	Params.Owner = Ctx.Parent;
#if WITH_EDITOR
	Params.ObjectFlags |= RF_Transactional;
#endif

	AActor* Container = Ctx.World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, Params);
	if (!Container) return nullptr;
#if WITH_EDITOR
	Container->SetActorLabel(Name);
#endif
	USceneComponent* Root = NewObject<USceneComponent>(Container, USceneComponent::StaticClass(), TEXT("Root"));
	Container->SetRootComponent(Root);
	Root->RegisterComponent();
	if (Ctx.Parent)
	{
		Container->AttachToActor(Ctx.Parent, FAttachmentTransformRules::KeepRelativeTransform);
	}

	for (const FVec2d& P : Positions)
	{
		AActor* Instance = Ctx.World->SpawnActor<AActor>(ActorClass, FTransform::Identity, Params);
		if (!Instance) continue;
		const FVector Loc = Projector->Project(P.X, P.Y);
		Instance->SetActorRelativeLocation(Loc);
		Instance->SetActorRelativeScale3D(Instance->GetActorRelativeScale3D() * ScaleMultiplier);
		Instance->AttachToActor(Container, FAttachmentTransformRules::KeepRelativeTransform);
	}
	return Container;
}

bool UDelegateFeatureMapper::Matches(const FMapLayer& Layer, const FGeoJsonFeature& Feature) const
{
	return MatchDelegate.IsBound() ? MatchDelegate.Execute(Layer, Feature) : false;
}

AActor* UDelegateFeatureMapper::Build(const FFeatureBuildContext& Ctx)
{
	return BuildDelegate.IsBound() ? BuildDelegate.Execute(Ctx) : nullptr;
}

TArray<TScriptInterface<IFantasyMapFeatureMapper>> UFantasyMapFeatureMapperSet::BuildMappers() const
{
	TArray<TScriptInterface<IFantasyMapFeatureMapper>> Out;
	for (UBlueprintFeatureMapper* Entry : Entries)
	{
		if (!Entry) continue;
		if (!Entry->ActorClass) continue;
		TScriptInterface<IFantasyMapFeatureMapper> SI;
		SI.SetObject(Entry);
		SI.SetInterface(Cast<IFantasyMapFeatureMapper>(Entry));
		Out.Add(SI);
	}
	return Out;
}

void FFeatureMapperRegistry::Add(const TScriptInterface<IFantasyMapFeatureMapper>& Mapper)
{
	if (Mapper.GetObject()) Mappers.Add(Mapper);
}

void FFeatureMapperRegistry::AddRange(const TArray<TScriptInterface<IFantasyMapFeatureMapper>>& In)
{
	for (const auto& M : In) Add(M);
}

void FFeatureMapperRegistry::Clear()
{
	Mappers.Reset();
}

TScriptInterface<IFantasyMapFeatureMapper> FFeatureMapperRegistry::Find(const FMapLayer& Layer, const FGeoJsonFeature& Feature) const
{
	for (const auto& M : Mappers)
	{
		IFantasyMapFeatureMapper* I = Cast<IFantasyMapFeatureMapper>(M.GetObject());
		if (I && I->Matches(Layer, Feature)) return M;
	}
	return TScriptInterface<IFantasyMapFeatureMapper>();
}
