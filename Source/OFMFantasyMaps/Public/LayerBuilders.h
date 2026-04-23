#pragma once

#include "CoreMinimal.h"
#include "FantasyMapsTypes.h"

class UWorld;
class AActor;
class UFantasyMapSceneBuilder;
class FFeatureMapperRegistry;

namespace OFMFantasyMaps
{
	void BuildLayer(
		UFantasyMapSceneBuilder* Ctx,
		FMapStyle& Style,
		const FMapLayer& Layer,
		AActor* Parent,
		TMap<FString, TSharedPtr<FGeoJsonFeatureCollection>>& SourceCache,
		const FFeatureMapperRegistry& Mappers);
}
