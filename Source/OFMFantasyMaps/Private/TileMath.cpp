#include "TileMath.h"

#include "Math/UnrealMathUtility.h"

FTileXY FTileMath::LonLatToTile(double Lon, double Lat, int32 Z)
{
	const int32 N = 1 << Z;
	const double LatRad = Lat * PI / 180.0;
	int32 X = (int32)FMath::Floor((Lon + 180.0) / 360.0 * N);
	int32 Y = (int32)FMath::Floor((1.0 - FMath::Loge(FMath::Tan(LatRad) + 1.0 / FMath::Cos(LatRad)) / PI) / 2.0 * N);
	X = FMath::Clamp(X, 0, N - 1);
	Y = FMath::Clamp(Y, 0, N - 1);
	return FTileXY(X, Y);
}

void FTileMath::TileNWCorner(int32 X, int32 Y, int32 Z, double& OutLon, double& OutLat)
{
	const int32 N = 1 << Z;
	OutLon = X / (double)N * 360.0 - 180.0;
	const double LatRad = FMath::Atan(FMath::Sinh(PI * (1.0 - 2.0 * Y / (double)N)));
	OutLat = LatRad * 180.0 / PI;
}

TArray<FTileXY> FTileMath::TilesCoveringBbox(double MinLon, double MinLat, double MaxLon, double MaxLat, int32 Z)
{
	TArray<FTileXY> Out;
	const FTileXY Nw = LonLatToTile(MinLon, MaxLat, Z);
	const FTileXY Se = LonLatToTile(MaxLon, MinLat, Z);
	const int32 X0 = FMath::Min(Nw.X, Se.X), X1 = FMath::Max(Nw.X, Se.X);
	const int32 Y0 = FMath::Min(Nw.Y, Se.Y), Y1 = FMath::Max(Nw.Y, Se.Y);
	for (int32 X = X0; X <= X1; ++X)
		for (int32 Y = Y0; Y <= Y1; ++Y)
			Out.Emplace(X, Y);
	return Out;
}

FString FTileMath::Topic(const FString& Set, int32 Z, int32 X, int32 Y)
{
	return FString::Printf(TEXT("geo/%s/%d/%d/%d"), *Set, Z, X, Y);
}

FString FTileMath::TopicWildcard(const FString& Set, int32 Z)
{
	return FString::Printf(TEXT("geo/%s/%d/+/+"), *Set, Z);
}
