#include "FantasyMapSceneBuilder.h"

#include "Async/Async.h"
#include "Engine/World.h"
#include "FantasyMapsClient.h"
#include "GameFramework/Actor.h"
#include "LayerBuilders.h"
#include "Components/SceneComponent.h"

UFantasyMapSceneBuilder::UFantasyMapSceneBuilder()
{
	Projector = CreateDefaultSubobject<UCoordinateProjector>(TEXT("Projector"));
	if (!Projector)
	{
		Projector = NewObject<UCoordinateProjector>(this, TEXT("ProjectorRuntime"));
	}
}

FFeatureMapperRegistry UFantasyMapSceneBuilder::BuildActiveRegistry() const
{
	FFeatureMapperRegistry Reg;
	for (UObject* M : Mappers)
	{
		if (!M) continue;
		IFantasyMapFeatureMapper* I = Cast<IFantasyMapFeatureMapper>(M);
		if (!I) continue;
		TScriptInterface<IFantasyMapFeatureMapper> SI;
		SI.SetObject(M);
		SI.SetInterface(I);
		Reg.Add(SI);
	}
	if (MapperSet) Reg.AddRange(MapperSet->BuildMappers());
	return Reg;
}

AActor* UFantasyMapSceneBuilder::Build(UWorld* World, const FString& MapName, double Zoom, AActor* Parent)
{
	if (!World) return nullptr;
	TFuture<TSharedPtr<FMapStyle>> Future = FFantasyMapsClient::GetMap(MapName);
	Future.Wait();
	TSharedPtr<FMapStyle> Style = Future.Get();
	if (!Style.IsValid()) return nullptr;
	return BuildFromStyle(World, *Style, Zoom, MapName, Parent);
}

AActor* UFantasyMapSceneBuilder::BuildFromStyle(UWorld* World, FMapStyle& Style, double Zoom, const FString& Label, AActor* Parent)
{
	if (!World) return nullptr;

	const FString RootLabel = Label.IsEmpty()
		? FString::Printf(TEXT("FantasyMap@z%.0f"), Zoom)
		: FString::Printf(TEXT("FantasyMap[%s@z%.0f]"), *Label, Zoom);

	FActorSpawnParameters Params;
	Params.Owner = Parent;
	AActor* Root = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, Params);
	if (!Root) return nullptr;
	USceneComponent* RootComp = NewObject<USceneComponent>(Root, USceneComponent::StaticClass(), TEXT("Root"));
	Root->SetRootComponent(RootComp);
	RootComp->RegisterComponent();
	if (Parent) Root->AttachToActor(Parent, FAttachmentTransformRules::KeepRelativeTransform);
#if WITH_EDITOR
	Root->SetActorLabel(RootLabel);
#endif

	if (Style.Layers.Num() == 0) return Root;

	FFeatureMapperRegistry Active = BuildActiveRegistry();
	TMap<FString, TSharedPtr<FGeoJsonFeatureCollection>> SourceCache;
	int32 LayerIndex = 0;

	for (const FMapLayer& Layer : Style.Layers)
	{
		if (!Layer.IsVisibleAtZoom(Zoom)) continue;

		const FString LayerLabel = FString::Printf(TEXT("%03d_%s[%s]"), LayerIndex, *Layer.Id, *Layer.Type);
		AActor* LayerActor = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, Params);
		if (!LayerActor) continue;
		USceneComponent* LayerRoot = NewObject<USceneComponent>(LayerActor, USceneComponent::StaticClass(), TEXT("Root"));
		LayerActor->SetRootComponent(LayerRoot);
		LayerRoot->RegisterComponent();
		LayerActor->AttachToActor(Root, FAttachmentTransformRules::KeepRelativeTransform);
		LayerActor->SetActorRelativeLocation(FVector(0, 0, LayerIndex * LayerStepZ));
#if WITH_EDITOR
		LayerActor->SetActorLabel(LayerLabel);
#endif

		OFMFantasyMaps::BuildLayer(this, Style, Layer, LayerActor, SourceCache, Active);
		++LayerIndex;
	}
	return Root;
}

UAsyncAction_BuildFantasyMap* UAsyncAction_BuildFantasyMap::BuildFantasyMap(
	UObject* WorldContext,
	UFantasyMapSceneBuilder* Builder,
	const FString& MapName,
	double Zoom,
	AActor* Parent)
{
	UAsyncAction_BuildFantasyMap* Action = NewObject<UAsyncAction_BuildFantasyMap>();
	Action->World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	Action->BuilderRef = Builder;
	Action->MapName = MapName;
	Action->Zoom = Zoom;
	Action->ParentRef = Parent;
	return Action;
}

void UAsyncAction_BuildFantasyMap::Activate()
{
	if (!World || !BuilderRef)
	{
		OnFailed.Broadcast(nullptr);
		SetReadyToDestroy();
		return;
	}

	const FString Map = MapName;
	TWeakObjectPtr<UAsyncAction_BuildFantasyMap> Weak(this);
	FFantasyMapsClient::GetMap(Map).Next([Weak](TSharedPtr<FMapStyle> Style)
	{
		AsyncTask(ENamedThreads::GameThread, [Weak, Style]()
		{
			UAsyncAction_BuildFantasyMap* Self = Weak.Get();
			if (!Self) return;
			if (!Style.IsValid())
			{
				Self->OnFailed.Broadcast(nullptr);
				Self->SetReadyToDestroy();
				return;
			}
			AActor* Root = Self->BuilderRef->BuildFromStyle(Self->World, *Style, Self->Zoom, Self->MapName, Self->ParentRef);
			if (Root) Self->OnCompleted.Broadcast(Root);
			else Self->OnFailed.Broadcast(nullptr);
			Self->SetReadyToDestroy();
		});
	});
}
