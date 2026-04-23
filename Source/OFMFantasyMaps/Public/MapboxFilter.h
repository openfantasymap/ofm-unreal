#pragma once

#include "CoreMinimal.h"
#include "FantasyMapsTypes.h"

class OFMFANTASYMAPS_API FMapboxFilter
{
public:
	static bool Evaluate(const TArray<TSharedPtr<FJsonValue>>& Filter, const FGeoJsonFeature& Feature);
};
