#pragma once

#include "CoreMinimal.h"

struct OFMFANTASYMAPS_API FTileXY
{
	int32 X = 0;
	int32 Y = 0;

	FTileXY() = default;
	FTileXY(int32 InX, int32 InY) : X(InX), Y(InY) {}
};

class OFMFANTASYMAPS_API FTileMath
{
public:
	static FTileXY LonLatToTile(double Lon, double Lat, int32 Z);
	static void TileNWCorner(int32 X, int32 Y, int32 Z, double& OutLon, double& OutLat);
	static TArray<FTileXY> TilesCoveringBbox(double MinLon, double MinLat, double MaxLon, double MaxLat, int32 Z);
	static FString Topic(const FString& Set, int32 Z, int32 X, int32 Y);
	static FString TopicWildcard(const FString& Set, int32 Z);
};
