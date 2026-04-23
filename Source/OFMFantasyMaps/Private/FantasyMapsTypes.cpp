#include "FantasyMapsTypes.h"

#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

bool FMapLayer::IsVisibleAtZoom(double Zoom) const
{
	if (bHasMinZoom && Zoom < MinZoom) return false;
	if (bHasMaxZoom && Zoom > MaxZoom) return false;
	if (Layout.IsValid())
	{
		FString Visibility;
		if (Layout->TryGetStringField(TEXT("visibility"), Visibility) && Visibility == TEXT("none"))
		{
			return false;
		}
	}
	return true;
}

FString FGeoJsonFeature::IdString() const
{
	if (!Id.IsValid()) return FString();
	if (Id->Type == EJson::String) return Id->AsString();
	if (Id->Type == EJson::Number) return LexToString(Id->AsNumber());
	FString Out;
	auto Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
	FJsonSerializer::Serialize(Id.ToSharedRef(), FString(), Writer);
	return Out;
}

TArray<FString> FTimelineCatalog::MapNames() const
{
	TArray<FString> Names;
	if (!Root.IsValid()) return Names;
	for (const auto& Pair : Root->Values)
	{
		FString Name = Pair.Key;
		while (Name.StartsWith(TEXT("/"))) Name = Name.RightChop(1);
		Names.Add(Name);
	}
	return Names;
}

bool FTimelineCatalog::Contains(const FString& Name) const
{
	return Get(Name).IsValid();
}

TSharedPtr<FJsonObject> FTimelineCatalog::Get(const FString& Name) const
{
	if (Name.IsEmpty() || !Root.IsValid()) return nullptr;
	FString Trimmed = Name;
	while (Trimmed.StartsWith(TEXT("/"))) Trimmed = Trimmed.RightChop(1);
	const FString Slashed = FString(TEXT("/")) + Trimmed;
	const TSharedPtr<FJsonObject>* Found = nullptr;
	if (Root->TryGetObjectField(Slashed, Found) && Found) return *Found;
	if (Root->TryGetObjectField(Trimmed, Found) && Found) return *Found;
	return nullptr;
}

namespace OFMFantasyMaps
{
	static TSharedPtr<FJsonObject> ParseObject(const FString& Json)
	{
		TSharedPtr<FJsonObject> Obj;
		TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Json);
		if (!FJsonSerializer::Deserialize(Reader, Obj) || !Obj.IsValid()) return nullptr;
		return Obj;
	}

	void ReadGeometry(const TSharedPtr<FJsonObject>& Obj, FGeoJsonGeometry& OutGeom)
	{
		if (!Obj.IsValid()) return;
		Obj->TryGetStringField(TEXT("type"), OutGeom.Type);
		const TSharedPtr<FJsonValue> Coords = Obj->TryGetField(TEXT("coordinates"));
		OutGeom.Coordinates = Coords;
	}

	void ReadFeature(const TSharedPtr<FJsonObject>& Obj, FGeoJsonFeature& OutFeature)
	{
		if (!Obj.IsValid()) return;
		Obj->TryGetStringField(TEXT("type"), OutFeature.Type);

		const TSharedPtr<FJsonObject>* PropsObj = nullptr;
		if (Obj->TryGetObjectField(TEXT("properties"), PropsObj) && PropsObj)
		{
			OutFeature.Properties = *PropsObj;
		}

		const TSharedPtr<FJsonObject>* GeomObj = nullptr;
		if (Obj->TryGetObjectField(TEXT("geometry"), GeomObj) && GeomObj)
		{
			ReadGeometry(*GeomObj, OutFeature.Geometry);
		}

		const TSharedPtr<FJsonValue> IdVal = Obj->TryGetField(TEXT("id"));
		if (IdVal.IsValid() && IdVal->Type != EJson::Null)
		{
			OutFeature.Id = IdVal;
		}
	}

	void ReadMapSource(const TSharedPtr<FJsonObject>& Obj, FMapSource& OutSource)
	{
		if (!Obj.IsValid()) return;
		Obj->TryGetStringField(TEXT("type"), OutSource.Type);
		Obj->TryGetStringField(TEXT("url"), OutSource.Url);
		Obj->TryGetStringField(TEXT("attribution"), OutSource.Attribution);

		int32 MinZ = 0;
		if (Obj->TryGetNumberField(TEXT("minzoom"), MinZ))
		{
			OutSource.bHasMinZoom = true;
			OutSource.MinZoom = MinZ;
		}
		int32 MaxZ = 0;
		if (Obj->TryGetNumberField(TEXT("maxzoom"), MaxZ))
		{
			OutSource.bHasMaxZoom = true;
			OutSource.MaxZoom = MaxZ;
		}

		const TArray<TSharedPtr<FJsonValue>>* TilesArr = nullptr;
		if (Obj->TryGetArrayField(TEXT("tiles"), TilesArr) && TilesArr)
		{
			for (const auto& V : *TilesArr)
			{
				OutSource.Tiles.Add(V->AsString());
			}
		}

		const TSharedPtr<FJsonValue> DataVal = Obj->TryGetField(TEXT("data"));
		if (DataVal.IsValid() && DataVal->Type != EJson::Null)
		{
			OutSource.Data = DataVal;
		}
	}

	void ReadMapLayer(const TSharedPtr<FJsonObject>& Obj, FMapLayer& OutLayer)
	{
		if (!Obj.IsValid()) return;
		Obj->TryGetStringField(TEXT("id"), OutLayer.Id);
		Obj->TryGetStringField(TEXT("type"), OutLayer.Type);
		Obj->TryGetStringField(TEXT("source"), OutLayer.Source);
		Obj->TryGetStringField(TEXT("source-layer"), OutLayer.SourceLayer);

		double MinZ = 0;
		if (Obj->TryGetNumberField(TEXT("minzoom"), MinZ))
		{
			OutLayer.bHasMinZoom = true;
			OutLayer.MinZoom = MinZ;
		}
		double MaxZ = 0;
		if (Obj->TryGetNumberField(TEXT("maxzoom"), MaxZ))
		{
			OutLayer.bHasMaxZoom = true;
			OutLayer.MaxZoom = MaxZ;
		}

		const TArray<TSharedPtr<FJsonValue>>* FilterArr = nullptr;
		if (Obj->TryGetArrayField(TEXT("filter"), FilterArr) && FilterArr)
		{
			OutLayer.Filter = *FilterArr;
		}

		const TSharedPtr<FJsonObject>* LayoutObj = nullptr;
		if (Obj->TryGetObjectField(TEXT("layout"), LayoutObj) && LayoutObj)
		{
			OutLayer.Layout = *LayoutObj;
		}

		const TSharedPtr<FJsonObject>* PaintObj = nullptr;
		if (Obj->TryGetObjectField(TEXT("paint"), PaintObj) && PaintObj)
		{
			OutLayer.Paint = *PaintObj;
		}
	}

	bool ParseMapStyle(const FString& Json, FMapStyle& OutStyle)
	{
		TSharedPtr<FJsonObject> Root = ParseObject(Json);
		if (!Root.IsValid()) return false;

		int32 Version = 0;
		if (Root->TryGetNumberField(TEXT("version"), Version)) OutStyle.Version = Version;
		Root->TryGetStringField(TEXT("name"), OutStyle.Name);
		Root->TryGetStringField(TEXT("sprite"), OutStyle.Sprite);
		Root->TryGetStringField(TEXT("glyphs"), OutStyle.Glyphs);

		double DZ = 0;
		if (Root->TryGetNumberField(TEXT("zoom"), DZ))
		{
			OutStyle.bHasDefaultZoom = true;
			OutStyle.DefaultZoom = DZ;
		}

		const TArray<TSharedPtr<FJsonValue>>* CenterArr = nullptr;
		if (Root->TryGetArrayField(TEXT("center"), CenterArr) && CenterArr)
		{
			for (const auto& V : *CenterArr) OutStyle.Center.Add(V->AsNumber());
		}

		const TSharedPtr<FJsonObject>* MetaObj = nullptr;
		if (Root->TryGetObjectField(TEXT("metadata"), MetaObj) && MetaObj)
		{
			OutStyle.Metadata = *MetaObj;
		}

		const TSharedPtr<FJsonObject>* SourcesObj = nullptr;
		if (Root->TryGetObjectField(TEXT("sources"), SourcesObj) && SourcesObj)
		{
			for (const auto& Pair : (*SourcesObj)->Values)
			{
				if (Pair.Value.IsValid() && Pair.Value->Type == EJson::Object)
				{
					FMapSource Src;
					ReadMapSource(Pair.Value->AsObject(), Src);
					OutStyle.Sources.Add(Pair.Key, Src);
				}
			}
		}

		const TArray<TSharedPtr<FJsonValue>>* LayersArr = nullptr;
		if (Root->TryGetArrayField(TEXT("layers"), LayersArr) && LayersArr)
		{
			for (const auto& V : *LayersArr)
			{
				if (V.IsValid() && V->Type == EJson::Object)
				{
					FMapLayer Layer;
					ReadMapLayer(V->AsObject(), Layer);
					OutStyle.Layers.Add(Layer);
				}
			}
		}
		return true;
	}

	bool ParseFeatureCollection(const FString& Json, FGeoJsonFeatureCollection& OutCollection)
	{
		TSharedPtr<FJsonObject> Root = ParseObject(Json);
		if (!Root.IsValid()) return false;
		Root->TryGetStringField(TEXT("type"), OutCollection.Type);

		const TArray<TSharedPtr<FJsonValue>>* FeatsArr = nullptr;
		if (Root->TryGetArrayField(TEXT("features"), FeatsArr) && FeatsArr)
		{
			OutCollection.Features.Reserve(FeatsArr->Num());
			for (const auto& V : *FeatsArr)
			{
				if (V.IsValid() && V->Type == EJson::Object)
				{
					FGeoJsonFeature F;
					ReadFeature(V->AsObject(), F);
					OutCollection.Features.Add(MoveTemp(F));
				}
			}
		}
		return true;
	}

	bool ParseTimelineCatalog(const FString& Json, FTimelineCatalog& OutCatalog)
	{
		TSharedPtr<FJsonObject> Root = ParseObject(Json);
		if (!Root.IsValid()) return false;
		OutCatalog.Root = Root;
		return true;
	}
}
