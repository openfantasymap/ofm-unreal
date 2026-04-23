#pragma once

#include "CoreMinimal.h"
#include "FantasyMapsTypes.h"
#include "Templates/SharedPointer.h"

class OFMFANTASYMAPS_API FFantasyMapsClient
{
public:
	static const FString BaseUrl;

	static FString ResolveUrl(const FString& UrlOrPath);

	static TFuture<TSharedPtr<FTimelineCatalog>> GetTimelines();
	static TFuture<TSharedPtr<FMapStyle>> GetMap(const FString& MapName);
	static TFuture<TSharedPtr<FGeoJsonFeatureCollection>> GetGeoJson(const FString& UrlOrPath);

	static TFuture<FString> GetString(const FString& Url);
};
