#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FeatureProperties.generated.h"

UCLASS(ClassGroup = (OFM), meta = (BlueprintSpawnableComponent))
class OFMFANTASYMAPS_API UFeatureProperties : public UActorComponent
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "OFM")
	FString FeatureId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "OFM")
	FString LayerId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "OFM")
	FString GeometryType;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "OFM", meta = (MultiLine = true))
	FString PropertiesJson;
};
