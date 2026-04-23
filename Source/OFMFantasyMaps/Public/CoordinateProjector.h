#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "CoordinateProjector.generated.h"

UCLASS(BlueprintType)
class OFMFANTASYMAPS_API UCoordinateProjector : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "OFM|Projection")
	double Scale = 100.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "OFM|Projection")
	double OriginLon = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "OFM|Projection")
	double OriginLat = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "OFM|Projection")
	double BaseZ = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "OFM|Projection")
	bool bFlipY = false;

	UFUNCTION(BlueprintCallable, Category = "OFM|Projection")
	FVector Project(double Lon, double Lat) const
	{
		const double X = (Lon - OriginLon) * Scale;
		const double Y = (Lat - OriginLat) * Scale * (bFlipY ? -1.0 : 1.0);
		return FVector(X, Y, BaseZ);
	}

	FVector ProjectZ(double Lon, double Lat, double Z) const
	{
		const double X = (Lon - OriginLon) * Scale;
		const double Y = (Lat - OriginLat) * Scale * (bFlipY ? -1.0 : 1.0);
		return FVector(X, Y, Z);
	}
};
