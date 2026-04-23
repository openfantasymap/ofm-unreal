#include "GeoUtils.h"

#include "Dom/JsonValue.h"

namespace OFMFantasyMaps
{
	FVec2d ReadPoint(const TSharedPtr<FJsonValue>& Token)
	{
		if (!Token.IsValid() || Token->Type != EJson::Array) return FVec2d();
		const TArray<TSharedPtr<FJsonValue>>& Arr = Token->AsArray();
		if (Arr.Num() < 2) return FVec2d();
		return FVec2d(Arr[0]->AsNumber(), Arr[1]->AsNumber());
	}

	static const TArray<TSharedPtr<FJsonValue>>* AsArrayPtr(const TSharedPtr<FJsonValue>& V)
	{
		if (!V.IsValid() || V->Type != EJson::Array) return nullptr;
		return &V->AsArray();
	}

	TArray<FVec2d> ExtractPoints(const FGeoJsonGeometry& Geom)
	{
		TArray<FVec2d> Result;
		if (!Geom.Coordinates.IsValid()) return Result;
		const TArray<TSharedPtr<FJsonValue>>* Outer = nullptr;

		if (Geom.Type == TEXT("Point"))
		{
			Result.Add(ReadPoint(Geom.Coordinates));
			return Result;
		}

		Outer = AsArrayPtr(Geom.Coordinates);
		if (!Outer) return Result;

		if (Geom.Type == TEXT("MultiPoint") || Geom.Type == TEXT("LineString"))
		{
			for (const auto& P : *Outer) Result.Add(ReadPoint(P));
		}
		else if (Geom.Type == TEXT("MultiLineString"))
		{
			for (const auto& Line : *Outer)
			{
				if (const auto* LineArr = AsArrayPtr(Line))
					for (const auto& P : *LineArr) Result.Add(ReadPoint(P));
			}
		}
		else if (Geom.Type == TEXT("Polygon"))
		{
			for (const auto& Ring : *Outer)
			{
				if (const auto* RingArr = AsArrayPtr(Ring))
					for (const auto& P : *RingArr) Result.Add(ReadPoint(P));
			}
		}
		else if (Geom.Type == TEXT("MultiPolygon"))
		{
			for (const auto& Poly : *Outer)
			{
				if (const auto* PolyArr = AsArrayPtr(Poly))
					for (const auto& Ring : *PolyArr)
					{
						if (const auto* RingArr = AsArrayPtr(Ring))
							for (const auto& P : *RingArr) Result.Add(ReadPoint(P));
					}
			}
		}
		return Result;
	}

	TArray<TArray<FVec2d>> ExtractLines(const FGeoJsonGeometry& Geom)
	{
		TArray<TArray<FVec2d>> Out;
		if (!Geom.Coordinates.IsValid()) return Out;
		const TArray<TSharedPtr<FJsonValue>>* Outer = AsArrayPtr(Geom.Coordinates);
		if (!Outer) return Out;

		if (Geom.Type == TEXT("LineString"))
		{
			TArray<FVec2d> Line;
			for (const auto& P : *Outer) Line.Add(ReadPoint(P));
			Out.Add(MoveTemp(Line));
		}
		else if (Geom.Type == TEXT("MultiLineString"))
		{
			for (const auto& Ls : *Outer)
			{
				if (const auto* LsArr = AsArrayPtr(Ls))
				{
					TArray<FVec2d> Line;
					for (const auto& P : *LsArr) Line.Add(ReadPoint(P));
					Out.Add(MoveTemp(Line));
				}
			}
		}
		return Out;
	}

	TArray<TArray<TArray<FVec2d>>> ExtractPolygons(const FGeoJsonGeometry& Geom)
	{
		TArray<TArray<TArray<FVec2d>>> Out;
		if (!Geom.Coordinates.IsValid()) return Out;
		const TArray<TSharedPtr<FJsonValue>>* Outer = AsArrayPtr(Geom.Coordinates);
		if (!Outer) return Out;

		auto ReadRings = [](const TArray<TSharedPtr<FJsonValue>>* PolyArr)
		{
			TArray<TArray<FVec2d>> Rings;
			if (!PolyArr) return Rings;
			for (const auto& Ring : *PolyArr)
			{
				if (const auto* RingArr = AsArrayPtr(Ring))
				{
					TArray<FVec2d> R;
					for (const auto& P : *RingArr) R.Add(ReadPoint(P));
					Rings.Add(MoveTemp(R));
				}
			}
			return Rings;
		};

		if (Geom.Type == TEXT("Polygon"))
		{
			Out.Add(ReadRings(Outer));
		}
		else if (Geom.Type == TEXT("MultiPolygon"))
		{
			for (const auto& Poly : *Outer)
			{
				Out.Add(ReadRings(AsArrayPtr(Poly)));
			}
		}
		return Out;
	}

	FVec2d Centroid(const FGeoJsonGeometry& Geom)
	{
		const TArray<FVec2d> Pts = ExtractPoints(Geom);
		if (Pts.Num() == 0) return FVec2d();
		double X = 0, Y = 0;
		for (const auto& P : Pts) { X += P.X; Y += P.Y; }
		return FVec2d(X / Pts.Num(), Y / Pts.Num());
	}

	bool GeometryBBox(
		const FGeoJsonGeometry& Geom,
		double& OutMinLon, double& OutMinLat,
		double& OutMaxLon, double& OutMaxLat)
	{
		const TArray<FVec2d> Pts = ExtractPoints(Geom);
		if (Pts.Num() == 0) return false;
		OutMinLon = OutMaxLon = Pts[0].X;
		OutMinLat = OutMaxLat = Pts[0].Y;
		for (int32 I = 1; I < Pts.Num(); ++I)
		{
			OutMinLon = FMath::Min(OutMinLon, Pts[I].X);
			OutMaxLon = FMath::Max(OutMaxLon, Pts[I].X);
			OutMinLat = FMath::Min(OutMinLat, Pts[I].Y);
			OutMaxLat = FMath::Max(OutMaxLat, Pts[I].Y);
		}
		return true;
	}
}

FString FTextTemplate::Expand(const FString& Template, const TSharedPtr<FJsonObject>& Properties, const FString& Fallback)
{
	if (Template.IsEmpty()) return Fallback;
	if (!Properties.IsValid()) return Template;
	FString Result = Template;
	for (const auto& Pair : Properties->Values)
	{
		FString Value;
		if (Pair.Value.IsValid())
		{
			switch (Pair.Value->Type)
			{
				case EJson::String: Value = Pair.Value->AsString(); break;
				case EJson::Number: Value = LexToString(Pair.Value->AsNumber()); break;
				case EJson::Boolean: Value = Pair.Value->AsBool() ? TEXT("true") : TEXT("false"); break;
				case EJson::Null: Value = FString(); break;
				default: Value = Pair.Value->AsString(); break;
			}
		}
		Result = Result.Replace(*(FString(TEXT("{")) + Pair.Key + TEXT("}")), *Value);
	}
	return Result;
}
