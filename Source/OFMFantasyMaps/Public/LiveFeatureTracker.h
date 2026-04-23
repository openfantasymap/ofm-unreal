#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FantasyMapsTypes.h"
#include "LiveFeatureTracker.generated.h"

class AActor;
class UFantasyMapSceneBuilder;

UCLASS(ClassGroup = (OFM), meta = (BlueprintSpawnableComponent))
class OFMFANTASYMAPS_API ULiveFeatureTrackerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	ULiveFeatureTrackerComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "OFM")
	UFantasyMapSceneBuilder* Builder = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "OFM")
	FString VirtualLayerId = TEXT("live");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "OFM")
	FString VirtualLayerType = TEXT("circle");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "OFM")
	FString VirtualSourceLayer;

	UFUNCTION(BlueprintCallable, Category = "OFM")
	void Configure(UFantasyMapSceneBuilder* InBuilder, const FString& InVirtualLayerId, const FString& InVirtualLayerType = TEXT("circle"));

	AActor* Upsert(const FGeoJsonFeature& Feature);

	UFUNCTION(BlueprintCallable, Category = "OFM")
	bool Remove(const FString& Id);

	UFUNCTION(BlueprintCallable, Category = "OFM")
	void Clear();

	UFUNCTION(BlueprintCallable, Category = "OFM")
	AActor* Get(const FString& Id) const;

	UFUNCTION(BlueprintPure, Category = "OFM")
	int32 GetTrackedCount() const { return Instances.Num(); }

private:
	TMap<FString, TWeakObjectPtr<AActor>> Instances;
	FMapLayer VirtualLayer;
	bool bInitialized = false;

	void EnsureInit();
};
