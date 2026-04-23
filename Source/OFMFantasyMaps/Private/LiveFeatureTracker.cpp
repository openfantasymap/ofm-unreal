#include "LiveFeatureTracker.h"

#include "CoordinateProjector.h"
#include "Engine/World.h"
#include "FantasyMapSceneBuilder.h"
#include "FeatureMapping.h"
#include "FeatureProperties.h"
#include "GameFramework/Actor.h"
#include "GeoUtils.h"
#include "Components/SceneComponent.h"
#include "Serialization/JsonSerializer.h"

ULiveFeatureTrackerComponent::ULiveFeatureTrackerComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void ULiveFeatureTrackerComponent::Configure(UFantasyMapSceneBuilder* InBuilder, const FString& InVirtualLayerId, const FString& InVirtualLayerType)
{
	Builder = InBuilder;
	VirtualLayerId = InVirtualLayerId;
	VirtualLayerType = InVirtualLayerType;
	bInitialized = false;
}

void ULiveFeatureTrackerComponent::EnsureInit()
{
	if (bInitialized || !Builder) return;
	VirtualLayer = FMapLayer();
	VirtualLayer.Id = VirtualLayerId;
	VirtualLayer.Type = VirtualLayerType;
	VirtualLayer.SourceLayer = VirtualSourceLayer;
	bInitialized = true;
}

static void ApplyProperties(AActor* Actor, const FMapLayer& Layer, const FGeoJsonFeature& F)
{
	if (!Actor) return;
	UFeatureProperties* Props = Actor->FindComponentByClass<UFeatureProperties>();
	if (!Props)
	{
		Props = NewObject<UFeatureProperties>(Actor);
		Actor->AddInstanceComponent(Props);
		Props->RegisterComponent();
	}
	Props->LayerId = Layer.Id;
	Props->FeatureId = F.IdString();
	Props->GeometryType = F.Geometry.Type;
	Props->PropertiesJson.Reset();
	if (F.Properties.IsValid())
	{
		auto Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Props->PropertiesJson);
		FJsonSerializer::Serialize(F.Properties.ToSharedRef(), Writer);
	}
}

AActor* ULiveFeatureTrackerComponent::Upsert(const FGeoJsonFeature& Feature)
{
	EnsureInit();
	if (!Builder || !Builder->Projector) return nullptr;
	const FString Id = Feature.IdString();
	if (Id.IsEmpty()) return nullptr;

	AActor* Owner = GetOwner();
	UWorld* World = Owner ? Owner->GetWorld() : nullptr;
	if (!World) return nullptr;

	if (TWeakObjectPtr<AActor>* Existing = Instances.Find(Id))
	{
		if (AActor* Actor = Existing->Get())
		{
			const FVec2d C = OFMFantasyMaps::Centroid(Feature.Geometry);
			Actor->SetActorRelativeLocation(Builder->Projector->Project(C.X, C.Y));
			ApplyProperties(Actor, VirtualLayer, Feature);
			return Actor;
		}
		Instances.Remove(Id);
	}

	AActor* Spawned = nullptr;
	FFeatureMapperRegistry Registry = Builder->BuildActiveRegistry();
	TScriptInterface<IFantasyMapFeatureMapper> Mapper = Registry.Find(VirtualLayer, Feature);
	if (Mapper.GetObject())
	{
		FFeatureBuildContext Ctx;
		Ctx.Builder = Builder;
		Ctx.Layer = VirtualLayer;
		Ctx.Feature = Feature;
		Ctx.Parent = Owner;
		Ctx.World = World;
		Spawned = Cast<IFantasyMapFeatureMapper>(Mapper.GetObject())->Build(Ctx);
	}
	if (!Spawned)
	{
		FActorSpawnParameters Params;
		Params.Owner = Owner;
		Spawned = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, Params);
		if (!Spawned) return nullptr;
		USceneComponent* Root = NewObject<USceneComponent>(Spawned, USceneComponent::StaticClass(), TEXT("Root"));
		Spawned->SetRootComponent(Root);
		Root->RegisterComponent();
		if (Owner) Spawned->AttachToActor(Owner, FAttachmentTransformRules::KeepRelativeTransform);
		const FVec2d C = OFMFantasyMaps::Centroid(Feature.Geometry);
		Spawned->SetActorRelativeLocation(Builder->Projector->Project(C.X, C.Y));
#if WITH_EDITOR
		Spawned->SetActorLabel(Id);
#endif
	}

	ApplyProperties(Spawned, VirtualLayer, Feature);
	Instances.Add(Id, Spawned);
	return Spawned;
}

bool ULiveFeatureTrackerComponent::Remove(const FString& Id)
{
	if (Id.IsEmpty()) return false;
	TWeakObjectPtr<AActor>* Existing = Instances.Find(Id);
	if (!Existing) return false;
	if (AActor* Actor = Existing->Get()) Actor->Destroy();
	Instances.Remove(Id);
	return true;
}

void ULiveFeatureTrackerComponent::Clear()
{
	for (auto& Pair : Instances)
	{
		if (AActor* Actor = Pair.Value.Get()) Actor->Destroy();
	}
	Instances.Reset();
}

AActor* ULiveFeatureTrackerComponent::Get(const FString& Id) const
{
	if (const TWeakObjectPtr<AActor>* Existing = Instances.Find(Id))
	{
		return Existing->Get();
	}
	return nullptr;
}
