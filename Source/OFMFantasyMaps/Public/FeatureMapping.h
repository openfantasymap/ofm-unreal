#pragma once

#include "CoreMinimal.h"
#include "FantasyMapsTypes.h"
#include "UObject/Interface.h"
#include "Engine/DataAsset.h"
#include "Engine/EngineTypes.h"
#include "FeatureMapping.generated.h"

class AActor;
class UWorld;
class UFantasyMapSceneBuilder;
class UCoordinateProjector;

USTRUCT(BlueprintType)
struct OFMFANTASYMAPS_API FFeatureBuildContext
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "OFM")
	UFantasyMapSceneBuilder* Builder = nullptr;

	UPROPERTY(BlueprintReadWrite, Category = "OFM")
	FMapLayer Layer;

	UPROPERTY(BlueprintReadWrite, Category = "OFM")
	FGeoJsonFeature Feature;

	UPROPERTY(BlueprintReadWrite, Category = "OFM")
	AActor* Parent = nullptr;

	UPROPERTY(BlueprintReadWrite, Category = "OFM")
	UWorld* World = nullptr;

	FMapStyle* Style = nullptr;

	UCoordinateProjector* GetProjector() const;
};

UINTERFACE(MinimalAPI, BlueprintType, meta = (CannotImplementInterfaceInBlueprint))
class UFantasyMapFeatureMapper : public UInterface
{
	GENERATED_BODY()
};

class OFMFANTASYMAPS_API IFantasyMapFeatureMapper
{
	GENERATED_BODY()

public:
	virtual bool Matches(const FMapLayer& Layer, const FGeoJsonFeature& Feature) const = 0;
	virtual AActor* Build(const FFeatureBuildContext& Ctx) = 0;
};

UENUM(BlueprintType)
enum class EPrefabPlacement : uint8
{
	Centroid,
	EachPoint,
	FirstPoint
};

UCLASS(BlueprintType, EditInlineNew)
class OFMFANTASYMAPS_API UBlueprintFeatureMapper : public UObject, public IFantasyMapFeatureMapper
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "OFM|Match")
	FString LayerIdPattern = TEXT(".*");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "OFM|Match")
	FString SourceLayerPattern;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "OFM|Match")
	FString GeometryType;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "OFM|Spawn")
	TSubclassOf<AActor> ActorClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "OFM|Spawn")
	EPrefabPlacement Placement = EPrefabPlacement::Centroid;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "OFM|Spawn", meta = (ClampMin = "0.0001"))
	float ScaleMultiplier = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "OFM|Spawn")
	FString NameTemplate = TEXT("{name}");

	virtual bool Matches(const FMapLayer& Layer, const FGeoJsonFeature& Feature) const override;
	virtual AActor* Build(const FFeatureBuildContext& Ctx) override;

private:
	TArray<FVec2d> ResolvePositions(const FGeoJsonGeometry& Geom) const;
};

DECLARE_DELEGATE_RetVal_TwoParams(bool, FFeatureMatchDelegate, const FMapLayer& /*Layer*/, const FGeoJsonFeature& /*Feature*/);
DECLARE_DELEGATE_RetVal_OneParam(AActor*, FFeatureBuildDelegate, const FFeatureBuildContext& /*Ctx*/);

UCLASS(BlueprintType)
class OFMFANTASYMAPS_API UDelegateFeatureMapper : public UObject, public IFantasyMapFeatureMapper
{
	GENERATED_BODY()

public:
	FFeatureMatchDelegate MatchDelegate;
	FFeatureBuildDelegate BuildDelegate;

	virtual bool Matches(const FMapLayer& Layer, const FGeoJsonFeature& Feature) const override;
	virtual AActor* Build(const FFeatureBuildContext& Ctx) override;
};

UCLASS(BlueprintType)
class OFMFANTASYMAPS_API UFantasyMapFeatureMapperSet : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "OFM", Instanced)
	TArray<UBlueprintFeatureMapper*> Entries;

	TArray<TScriptInterface<IFantasyMapFeatureMapper>> BuildMappers() const;
};

class OFMFANTASYMAPS_API FFeatureMapperRegistry
{
public:
	TArray<TScriptInterface<IFantasyMapFeatureMapper>> Mappers;

	void Add(const TScriptInterface<IFantasyMapFeatureMapper>& Mapper);
	void AddRange(const TArray<TScriptInterface<IFantasyMapFeatureMapper>>& In);
	void Clear();
	int32 Num() const { return Mappers.Num(); }

	TScriptInterface<IFantasyMapFeatureMapper> Find(const FMapLayer& Layer, const FGeoJsonFeature& Feature) const;
};
