#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "FantasyMapsTypes.generated.h"

USTRUCT(BlueprintType)
struct OFMFANTASYMAPS_API FGeoBBox
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "OFM|BBox")
	bool bEnabled = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "OFM|BBox")
	double MinLon = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "OFM|BBox")
	double MinLat = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "OFM|BBox")
	double MaxLon = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "OFM|BBox")
	double MaxLat = 0.0;

	bool IsValid() const { return bEnabled && MaxLon >= MinLon && MaxLat >= MinLat; }

	bool Contains(double Lon, double Lat) const
	{
		return Lon >= MinLon && Lon <= MaxLon && Lat >= MinLat && Lat <= MaxLat;
	}

	bool Intersects(double OtherMinLon, double OtherMinLat, double OtherMaxLon, double OtherMaxLat) const
	{
		return !(OtherMaxLon < MinLon || OtherMinLon > MaxLon
			|| OtherMaxLat < MinLat || OtherMinLat > MaxLat);
	}
};

USTRUCT(BlueprintType)
struct OFMFANTASYMAPS_API FMapSource
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "OFM|Map")
	FString Type;

	UPROPERTY(BlueprintReadWrite, Category = "OFM|Map")
	FString Url;

	UPROPERTY(BlueprintReadWrite, Category = "OFM|Map")
	TArray<FString> Tiles;

	UPROPERTY(BlueprintReadWrite, Category = "OFM|Map")
	bool bHasMinZoom = false;

	UPROPERTY(BlueprintReadWrite, Category = "OFM|Map")
	int32 MinZoom = 0;

	UPROPERTY(BlueprintReadWrite, Category = "OFM|Map")
	bool bHasMaxZoom = false;

	UPROPERTY(BlueprintReadWrite, Category = "OFM|Map")
	int32 MaxZoom = 0;

	UPROPERTY(BlueprintReadWrite, Category = "OFM|Map")
	FString Attribution;

	// Either an inline FeatureCollection (JObject) or a string URL (wrapped in a JsonValue).
	TSharedPtr<FJsonValue> Data;
};

USTRUCT(BlueprintType)
struct OFMFANTASYMAPS_API FMapLayer
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "OFM|Map")
	FString Id;

	UPROPERTY(BlueprintReadWrite, Category = "OFM|Map")
	FString Type;

	UPROPERTY(BlueprintReadWrite, Category = "OFM|Map")
	FString Source;

	UPROPERTY(BlueprintReadWrite, Category = "OFM|Map")
	FString SourceLayer;

	UPROPERTY(BlueprintReadWrite, Category = "OFM|Map")
	bool bHasMinZoom = false;

	UPROPERTY(BlueprintReadWrite, Category = "OFM|Map")
	double MinZoom = 0.0;

	UPROPERTY(BlueprintReadWrite, Category = "OFM|Map")
	bool bHasMaxZoom = false;

	UPROPERTY(BlueprintReadWrite, Category = "OFM|Map")
	double MaxZoom = 0.0;

	TArray<TSharedPtr<FJsonValue>> Filter;
	TSharedPtr<FJsonObject> Layout;
	TSharedPtr<FJsonObject> Paint;

	bool IsVisibleAtZoom(double Zoom) const;
};

USTRUCT(BlueprintType)
struct OFMFANTASYMAPS_API FMapStyle
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "OFM|Map")
	int32 Version = 0;

	UPROPERTY(BlueprintReadWrite, Category = "OFM|Map")
	FString Name;

	UPROPERTY(BlueprintReadWrite, Category = "OFM|Map")
	TArray<double> Center;

	UPROPERTY(BlueprintReadWrite, Category = "OFM|Map")
	bool bHasDefaultZoom = false;

	UPROPERTY(BlueprintReadWrite, Category = "OFM|Map")
	double DefaultZoom = 0.0;

	UPROPERTY(BlueprintReadWrite, Category = "OFM|Map")
	FString Sprite;

	UPROPERTY(BlueprintReadWrite, Category = "OFM|Map")
	FString Glyphs;

	TMap<FString, FMapSource> Sources;

	UPROPERTY(BlueprintReadWrite, Category = "OFM|Map")
	TArray<FMapLayer> Layers;

	TSharedPtr<FJsonObject> Metadata;
};

USTRUCT(BlueprintType)
struct OFMFANTASYMAPS_API FGeoJsonGeometry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "OFM|GeoJSON")
	FString Type;

	TSharedPtr<FJsonValue> Coordinates;
};

USTRUCT(BlueprintType)
struct OFMFANTASYMAPS_API FGeoJsonFeature
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "OFM|GeoJSON")
	FString Type;

	UPROPERTY(BlueprintReadWrite, Category = "OFM|GeoJSON")
	FGeoJsonGeometry Geometry;

	TSharedPtr<FJsonObject> Properties;
	TSharedPtr<FJsonValue> Id;

	FString IdString() const;
};

USTRUCT(BlueprintType)
struct OFMFANTASYMAPS_API FGeoJsonFeatureCollection
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "OFM|GeoJSON")
	FString Type;

	UPROPERTY(BlueprintReadWrite, Category = "OFM|GeoJSON")
	TArray<FGeoJsonFeature> Features;
};

USTRUCT(BlueprintType)
struct OFMFANTASYMAPS_API FTimelineCatalog
{
	GENERATED_BODY()

	TSharedPtr<FJsonObject> Root;

	TArray<FString> MapNames() const;
	bool Contains(const FString& Name) const;
	TSharedPtr<FJsonObject> Get(const FString& Name) const;
};

namespace OFMFantasyMaps
{
	OFMFANTASYMAPS_API bool ParseMapStyle(const FString& Json, FMapStyle& OutStyle);
	OFMFANTASYMAPS_API bool ParseFeatureCollection(const FString& Json, FGeoJsonFeatureCollection& OutCollection);
	OFMFANTASYMAPS_API bool ParseTimelineCatalog(const FString& Json, FTimelineCatalog& OutCatalog);

	OFMFANTASYMAPS_API void ReadMapSource(const TSharedPtr<FJsonObject>& Obj, FMapSource& OutSource);
	OFMFANTASYMAPS_API void ReadMapLayer(const TSharedPtr<FJsonObject>& Obj, FMapLayer& OutLayer);
	OFMFANTASYMAPS_API void ReadFeature(const TSharedPtr<FJsonObject>& Obj, FGeoJsonFeature& OutFeature);
	OFMFANTASYMAPS_API void ReadGeometry(const TSharedPtr<FJsonObject>& Obj, FGeoJsonGeometry& OutGeom);
}
