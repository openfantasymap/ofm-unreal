#pragma once

#include "CoreMinimal.h"
#include "CoordinateProjector.h"
#include "FantasyMapsTypes.h"
#include "FeatureMapping.h"
#include "UObject/Object.h"
#include "Kismet/BlueprintAsyncActionBase.h"
#include "FantasyMapSceneBuilder.generated.h"

class UWorld;
class AActor;

UCLASS(BlueprintType)
class OFMFANTASYMAPS_API UFantasyMapSceneBuilder : public UObject
{
	GENERATED_BODY()

public:
	UFantasyMapSceneBuilder();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "OFM")
	UCoordinateProjector* Projector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "OFM")
	float LayerStepZ = 1.0f;

	// Optional viewport filter in lon/lat. When bEnabled, features whose
	// geometry bbox does not intersect this bbox are dropped before rendering.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "OFM")
	FGeoBBox Bounds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "OFM", Instanced)
	TArray<UObject*> Mappers;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "OFM")
	UFantasyMapFeatureMapperSet* MapperSet;

	UFUNCTION(BlueprintCallable, Category = "OFM")
	AActor* Build(UWorld* World, const FString& MapName, double Zoom, AActor* Parent = nullptr);

	AActor* BuildFromStyle(UWorld* World, FMapStyle& Style, double Zoom, const FString& Label = FString(), AActor* Parent = nullptr);

	FFeatureMapperRegistry BuildActiveRegistry() const;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FBuildFantasyMapResult, AActor*, Root);

UCLASS()
class OFMFANTASYMAPS_API UAsyncAction_BuildFantasyMap : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable)
	FBuildFantasyMapResult OnCompleted;

	UPROPERTY(BlueprintAssignable)
	FBuildFantasyMapResult OnFailed;

	UFUNCTION(BlueprintCallable, meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContext"), Category = "OFM")
	static UAsyncAction_BuildFantasyMap* BuildFantasyMap(
		UObject* WorldContext,
		UFantasyMapSceneBuilder* Builder,
		const FString& MapName,
		double Zoom,
		AActor* Parent);

	virtual void Activate() override;

private:
	UPROPERTY()
	UWorld* World = nullptr;

	UPROPERTY()
	UFantasyMapSceneBuilder* BuilderRef = nullptr;

	UPROPERTY()
	AActor* ParentRef = nullptr;

	FString MapName;
	double Zoom = 0;
};
