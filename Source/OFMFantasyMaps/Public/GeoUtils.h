#pragma once

#include "CoreMinimal.h"
#include "FantasyMapsTypes.h"

struct OFMFANTASYMAPS_API FVec2d
{
	double X = 0.0;
	double Y = 0.0;

	FVec2d() = default;
	FVec2d(double InX, double InY) : X(InX), Y(InY) {}
};

namespace OFMFantasyMaps
{
	OFMFANTASYMAPS_API TArray<FVec2d> ExtractPoints(const FGeoJsonGeometry& Geom);
	OFMFANTASYMAPS_API TArray<TArray<FVec2d>> ExtractLines(const FGeoJsonGeometry& Geom);
	OFMFANTASYMAPS_API TArray<TArray<TArray<FVec2d>>> ExtractPolygons(const FGeoJsonGeometry& Geom);
	OFMFANTASYMAPS_API FVec2d Centroid(const FGeoJsonGeometry& Geom);
	OFMFANTASYMAPS_API FVec2d ReadPoint(const TSharedPtr<FJsonValue>& Token);

	// Computes the axis-aligned bbox of the geometry in lon/lat.
	// Returns false if the geometry has no coordinates.
	OFMFANTASYMAPS_API bool GeometryBBox(
		const FGeoJsonGeometry& Geom,
		double& OutMinLon, double& OutMinLat,
		double& OutMaxLon, double& OutMaxLat);
}

class OFMFANTASYMAPS_API FTextTemplate
{
public:
	static FString Expand(const FString& Template, const TSharedPtr<FJsonObject>& Properties, const FString& Fallback = FString());
};
