#include "LayerBuilders.h"

#include "CoordinateProjector.h"
#include "FantasyMapSceneBuilder.h"
#include "FantasyMapsClient.h"
#include "FeatureMapping.h"
#include "FeatureProperties.h"
#include "GeoUtils.h"
#include "MapboxFilter.h"
#include "Triangulator.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/DefaultValueHelper.h"
#include "ProceduralMeshComponent.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	using FJsonValuePtr = TSharedPtr<FJsonValue>;

	FJsonValuePtr PaintValue(const TSharedPtr<FJsonObject>& Paint, const FString& Key)
	{
		if (!Paint.IsValid()) return nullptr;
		const FJsonValuePtr* V = Paint->Values.Find(Key);
		return V ? *V : nullptr;
	}

	float ResolveNumber(const FJsonValuePtr& T, float Fallback)
	{
		if (!T.IsValid()) return Fallback;
		if (T->Type == EJson::Number) return (float)T->AsNumber();
		if (T->Type == EJson::Array)
		{
			const TArray<FJsonValuePtr>& Arr = T->AsArray();
			if (Arr.Num() > 0)
			{
				const FJsonValuePtr& Last = Arr.Last();
				if (Last.IsValid() && Last->Type == EJson::Array)
				{
					const auto& Pair = Last->AsArray();
					if (Pair.Num() == 2) return (float)Pair[1]->AsNumber();
				}
				if (Last.IsValid() && Last->Type == EJson::Number) return (float)Last->AsNumber();
			}
		}
		return Fallback;
	}

	FLinearColor ParseRgb(const FString& S, const FLinearColor& Fallback)
	{
		int32 LP, RP;
		if (!S.FindChar('(', LP) || !S.FindChar(')', RP) || RP <= LP) return Fallback;
		const FString Body = S.Mid(LP + 1, RP - LP - 1);
		TArray<FString> Parts;
		Body.ParseIntoArray(Parts, TEXT(","), true);
		if (Parts.Num() < 3) return Fallback;
		auto ParseF = [](const FString& P, float& Out) -> bool
		{
			return FDefaultValueHelper::ParseFloat(P.TrimStartAndEnd(), Out);
		};
		float R, G, B, A = 1.f;
		if (!ParseF(Parts[0], R)) return Fallback;
		if (!ParseF(Parts[1], G)) return Fallback;
		if (!ParseF(Parts[2], B)) return Fallback;
		if (Parts.Num() > 3) ParseF(Parts[3], A);
		return FLinearColor(R / 255.f, G / 255.f, B / 255.f, A);
	}

	FLinearColor ParseColor(const FJsonValuePtr& T, const FLinearColor& Fallback)
	{
		if (!T.IsValid()) return Fallback;
		if (T->Type == EJson::Array)
		{
			const auto& Arr = T->AsArray();
			if (Arr.Num() > 0) return ParseColor(Arr.Last(), Fallback);
			return Fallback;
		}
		const FString S = T->Type == EJson::String ? T->AsString() : FString();
		if (S.IsEmpty()) return Fallback;
		if (S.StartsWith(TEXT("rgba")) || S.StartsWith(TEXT("rgb"))) return ParseRgb(S, Fallback);
		if (S.StartsWith(TEXT("#"))) return FLinearColor(FColor::FromHex(S));
		return Fallback;
	}

	UStaticMesh* GetSphereMesh()
	{
		static TWeakObjectPtr<UStaticMesh> Cached;
		if (Cached.IsValid()) return Cached.Get();
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		Cached = Mesh;
		return Mesh;
	}

	UStaticMesh* GetPlaneMesh()
	{
		static TWeakObjectPtr<UStaticMesh> Cached;
		if (Cached.IsValid()) return Cached.Get();
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
		Cached = Mesh;
		return Mesh;
	}

	FString FeatureName(const FGeoJsonFeature& F)
	{
		if (F.Properties.IsValid())
		{
			FString Name;
			if (F.Properties->TryGetStringField(TEXT("name"), Name) && !Name.IsEmpty()) return Name;
		}
		const FString Id = F.IdString();
		return Id.IsEmpty() ? FString(TEXT("feature")) : Id;
	}

	AActor* SpawnChildActor(UWorld* World, AActor* Parent, const FString& Label)
	{
		FActorSpawnParameters Params;
		Params.Owner = Parent;
		AActor* A = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, Params);
		if (!A) return nullptr;
		USceneComponent* Root = NewObject<USceneComponent>(A, USceneComponent::StaticClass(), TEXT("Root"));
		A->SetRootComponent(Root);
		Root->RegisterComponent();
		if (Parent) A->AttachToActor(Parent, FAttachmentTransformRules::KeepRelativeTransform);
#if WITH_EDITOR
		A->SetActorLabel(Label);
#endif
		return A;
	}

	void AttachProperties(AActor* Actor, const FMapLayer& Layer, const FGeoJsonFeature& F)
	{
		if (!Actor) return;
		if (Actor->FindComponentByClass<UFeatureProperties>()) return;
		UFeatureProperties* Props = NewObject<UFeatureProperties>(Actor);
		Props->LayerId = Layer.Id;
		Props->FeatureId = F.IdString();
		Props->GeometryType = F.Geometry.Type;
		if (F.Properties.IsValid())
		{
			auto Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Props->PropertiesJson);
			FJsonSerializer::Serialize(F.Properties.ToSharedRef(), Writer);
		}
		Actor->AddInstanceComponent(Props);
		Props->RegisterComponent();
	}

	UMaterialInstanceDynamic* MakeColorMaterial(UObject* Outer, const FLinearColor& Color)
	{
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		if (!Base) return nullptr;
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, Outer);
		if (MID) MID->SetVectorParameterValue(TEXT("Color"), Color);
		return MID;
	}

	void BuildBackground(UFantasyMapSceneBuilder* Ctx, const FMapLayer& Layer, AActor* Parent);
	void BuildCircle(UFantasyMapSceneBuilder* Ctx, AActor* Parent, const FGeoJsonFeature& F, const TSharedPtr<FJsonObject>& Paint);
	void BuildLine(UFantasyMapSceneBuilder* Ctx, AActor* Parent, const FGeoJsonFeature& F, const TSharedPtr<FJsonObject>& Paint);
	void BuildFill(UFantasyMapSceneBuilder* Ctx, AActor* Parent, const FGeoJsonFeature& F, const TSharedPtr<FJsonObject>& Paint);
	void BuildSymbol(UFantasyMapSceneBuilder* Ctx, AActor* Parent, const FGeoJsonFeature& F, const TSharedPtr<FJsonObject>& Paint, const TSharedPtr<FJsonObject>& Layout);

	TSharedPtr<FGeoJsonFeatureCollection> LoadLayerFeatures(
		FMapStyle& Style,
		const FMapLayer& Layer,
		TMap<FString, TSharedPtr<FGeoJsonFeatureCollection>>& Cache)
	{
		if (Layer.Source.IsEmpty()) return nullptr;
		const FMapSource* Src = Style.Sources.Find(Layer.Source);
		if (!Src) return nullptr;

		if (TSharedPtr<FGeoJsonFeatureCollection>* Cached = Cache.Find(Layer.Source)) return *Cached;

		TSharedPtr<FGeoJsonFeatureCollection> Fc;
		if (Src->Data.IsValid())
		{
			if (Src->Data->Type == EJson::Object)
			{
				Fc = MakeShared<FGeoJsonFeatureCollection>();
				const TSharedPtr<FJsonObject> Obj = Src->Data->AsObject();
				if (Obj.IsValid())
				{
					Obj->TryGetStringField(TEXT("type"), Fc->Type);
					const TArray<FJsonValuePtr>* Feats = nullptr;
					if (Obj->TryGetArrayField(TEXT("features"), Feats) && Feats)
					{
						for (const auto& V : *Feats)
						{
							if (V.IsValid() && V->Type == EJson::Object)
							{
								FGeoJsonFeature Feat;
								OFMFantasyMaps::ReadFeature(V->AsObject(), Feat);
								Fc->Features.Add(MoveTemp(Feat));
							}
						}
					}
				}
			}
			else if (Src->Data->Type == EJson::String)
			{
				TFuture<TSharedPtr<FGeoJsonFeatureCollection>> Future = FFantasyMapsClient::GetGeoJson(Src->Data->AsString());
				Future.Wait();
				Fc = Future.Get();
			}
		}
		Cache.Add(Layer.Source, Fc);
		return Fc;
	}
}

void OFMFantasyMaps::BuildLayer(
	UFantasyMapSceneBuilder* Ctx,
	FMapStyle& Style,
	const FMapLayer& Layer,
	AActor* Parent,
	TMap<FString, TSharedPtr<FGeoJsonFeatureCollection>>& SourceCache,
	const FFeatureMapperRegistry& Mappers)
{
	if (Layer.Type == TEXT("background"))
	{
		BuildBackground(Ctx, Layer, Parent);
		return;
	}
	if (Layer.Type != TEXT("circle") && Layer.Type != TEXT("line")
		&& Layer.Type != TEXT("fill") && Layer.Type != TEXT("symbol"))
	{
		return;
	}

	TSharedPtr<FGeoJsonFeatureCollection> Fc = LoadLayerFeatures(Style, Layer, SourceCache);
	if (!Fc.IsValid()) return;

	UWorld* World = Parent ? Parent->GetWorld() : nullptr;
	if (!World) return;

	const TSharedPtr<FJsonObject>& Paint = Layer.Paint;
	const TSharedPtr<FJsonObject>& Layout = Layer.Layout;

	const FGeoBBox& Bounds = Ctx ? Ctx->Bounds : FGeoBBox();

	for (const FGeoJsonFeature& F : Fc->Features)
	{
		if (!FMapboxFilter::Evaluate(Layer.Filter, F)) continue;

		if (Bounds.IsValid())
		{
			double MinLon, MinLat, MaxLon, MaxLat;
			if (!OFMFantasyMaps::GeometryBBox(F.Geometry, MinLon, MinLat, MaxLon, MaxLat)) continue;
			if (!Bounds.Intersects(MinLon, MinLat, MaxLon, MaxLat)) continue;
		}

		TScriptInterface<IFantasyMapFeatureMapper> Mapper = Mappers.Find(Layer, F);
		if (Mapper.GetObject())
		{
			FFeatureBuildContext BuildCtx;
			BuildCtx.Builder = Ctx;
			BuildCtx.Style = &Style;
			BuildCtx.Layer = Layer;
			BuildCtx.Feature = F;
			BuildCtx.Parent = Parent;
			BuildCtx.World = World;
			AActor* Built = Cast<IFantasyMapFeatureMapper>(Mapper.GetObject())->Build(BuildCtx);
			if (Built) AttachProperties(Built, Layer, F);
			continue;
		}

		AActor* Child = SpawnChildActor(World, Parent, FeatureName(F));
		if (!Child) continue;
		AttachProperties(Child, Layer, F);

		if (Layer.Type == TEXT("circle")) BuildCircle(Ctx, Child, F, Paint);
		else if (Layer.Type == TEXT("line")) BuildLine(Ctx, Child, F, Paint);
		else if (Layer.Type == TEXT("fill")) BuildFill(Ctx, Child, F, Paint);
		else if (Layer.Type == TEXT("symbol")) BuildSymbol(Ctx, Child, F, Paint, Layout);
	}
}

namespace
{
	void BuildBackground(UFantasyMapSceneBuilder* Ctx, const FMapLayer& Layer, AActor* Parent)
	{
		UWorld* World = Parent ? Parent->GetWorld() : nullptr;
		if (!World) return;
		const FLinearColor Color = ParseColor(PaintValue(Layer.Paint, TEXT("background-color")), FLinearColor(0, 0, 0.05f, 1));

		AActor* Bg = SpawnChildActor(World, Parent, TEXT("background"));
		if (!Bg) return;

		UStaticMeshComponent* Smc = NewObject<UStaticMeshComponent>(Bg);
		Smc->AttachToComponent(Bg->GetRootComponent(), FAttachmentTransformRules::KeepRelativeTransform);
		Smc->SetStaticMesh(GetPlaneMesh());
		Smc->SetRelativeScale3D(FVector(1000, 1000, 1));
		if (UMaterialInstanceDynamic* M = MakeColorMaterial(Bg, Color)) Smc->SetMaterial(0, M);
		Smc->RegisterComponent();
		Bg->AddInstanceComponent(Smc);
	}

	void BuildCircle(UFantasyMapSceneBuilder* Ctx, AActor* Parent, const FGeoJsonFeature& F, const TSharedPtr<FJsonObject>& Paint)
	{
		const float Radius = ResolveNumber(PaintValue(Paint, TEXT("circle-radius")), 0.3f);
		const FLinearColor Color = ParseColor(PaintValue(Paint, TEXT("circle-color")), FLinearColor::White);
		const float Stroke = ResolveNumber(PaintValue(Paint, TEXT("circle-stroke-width")), 0.f);
		const FLinearColor StrokeColor = ParseColor(PaintValue(Paint, TEXT("circle-stroke-color")), FLinearColor::Black);

		UStaticMesh* Sphere = GetSphereMesh();
		UCoordinateProjector* Projector = Ctx ? Ctx->Projector : nullptr;
		if (!Projector) return;

		for (const FVec2d& P : OFMFantasyMaps::ExtractPoints(F.Geometry))
		{
			UStaticMeshComponent* Smc = NewObject<UStaticMeshComponent>(Parent);
			Smc->AttachToComponent(Parent->GetRootComponent(), FAttachmentTransformRules::KeepRelativeTransform);
			Smc->SetStaticMesh(Sphere);
			Smc->SetRelativeLocation(Projector->Project(P.X, P.Y));
			Smc->SetRelativeScale3D(FVector(Radius * 0.1f));
			if (UMaterialInstanceDynamic* M = MakeColorMaterial(Parent, Color)) Smc->SetMaterial(0, M);
			Smc->RegisterComponent();
			Parent->AddInstanceComponent(Smc);

			if (Stroke > 0.f)
			{
				UStaticMeshComponent* Ring = NewObject<UStaticMeshComponent>(Parent);
				Ring->AttachToComponent(Smc, FAttachmentTransformRules::KeepRelativeTransform);
				Ring->SetStaticMesh(Sphere);
				const float Mul = 1.f + Stroke / FMath::Max(Radius, 0.001f);
				Ring->SetRelativeScale3D(FVector(Mul));
				if (UMaterialInstanceDynamic* M = MakeColorMaterial(Parent, StrokeColor)) Ring->SetMaterial(0, M);
				Ring->RegisterComponent();
				Parent->AddInstanceComponent(Ring);
			}
		}
	}

	void BuildLineSection(UProceduralMeshComponent* Pmc, int32 Section, const TArray<FVector>& Path, float Width, const FLinearColor& Color)
	{
		if (Path.Num() < 2) return;
		TArray<FVector> Verts;
		TArray<int32> Tris;
		TArray<FVector> Normals;
		TArray<FVector2D> Uvs;
		TArray<FProcMeshTangent> Tangents;
		TArray<FLinearColor> Colors;

		const FVector Up = FVector::UpVector;
		const float HalfW = Width * 0.5f;

		Verts.Reserve(Path.Num() * 2);
		for (int32 I = 0; I < Path.Num(); ++I)
		{
			FVector Dir;
			if (I == 0) Dir = (Path[1] - Path[0]).GetSafeNormal();
			else if (I == Path.Num() - 1) Dir = (Path[I] - Path[I - 1]).GetSafeNormal();
			else Dir = ((Path[I + 1] - Path[I - 1])).GetSafeNormal();
			FVector Side = FVector::CrossProduct(Dir, Up).GetSafeNormal();
			if (Side.IsNearlyZero()) Side = FVector(1, 0, 0);
			Verts.Add(Path[I] + Side * HalfW);
			Verts.Add(Path[I] - Side * HalfW);
			Normals.Add(Up);
			Normals.Add(Up);
			Uvs.Add(FVector2D(0, (float)I / (Path.Num() - 1)));
			Uvs.Add(FVector2D(1, (float)I / (Path.Num() - 1)));
			Colors.Add(Color);
			Colors.Add(Color);
			Tangents.Add(FProcMeshTangent(Dir, false));
			Tangents.Add(FProcMeshTangent(Dir, false));
		}
		for (int32 I = 0; I < Path.Num() - 1; ++I)
		{
			const int32 A = I * 2;
			Tris.Add(A);     Tris.Add(A + 1); Tris.Add(A + 2);
			Tris.Add(A + 1); Tris.Add(A + 3); Tris.Add(A + 2);
		}
		Pmc->CreateMeshSection_LinearColor(Section, Verts, Tris, Normals, Uvs, Colors, Tangents, false);
	}

	void BuildLine(UFantasyMapSceneBuilder* Ctx, AActor* Parent, const FGeoJsonFeature& F, const TSharedPtr<FJsonObject>& Paint)
	{
		UCoordinateProjector* Projector = Ctx ? Ctx->Projector : nullptr;
		if (!Projector) return;

		const float Width = ResolveNumber(PaintValue(Paint, TEXT("line-width")), 0.1f) * 5.f;
		const FLinearColor Color = ParseColor(PaintValue(Paint, TEXT("line-color")), FLinearColor::White);

		UProceduralMeshComponent* Pmc = NewObject<UProceduralMeshComponent>(Parent);
		Pmc->AttachToComponent(Parent->GetRootComponent(), FAttachmentTransformRules::KeepRelativeTransform);
		Pmc->RegisterComponent();
		Parent->AddInstanceComponent(Pmc);

		int32 Section = 0;
		for (const TArray<FVec2d>& Line : OFMFantasyMaps::ExtractLines(F.Geometry))
		{
			if (Line.Num() < 2) continue;
			TArray<FVector> Path;
			Path.Reserve(Line.Num());
			for (const FVec2d& P : Line) Path.Add(Projector->Project(P.X, P.Y));
			BuildLineSection(Pmc, Section++, Path, Width, Color);
		}

		if (UMaterialInstanceDynamic* M = MakeColorMaterial(Parent, Color))
		{
			for (int32 I = 0; I < Section; ++I) Pmc->SetMaterial(I, M);
		}
	}

	void BuildFill(UFantasyMapSceneBuilder* Ctx, AActor* Parent, const FGeoJsonFeature& F, const TSharedPtr<FJsonObject>& Paint)
	{
		UCoordinateProjector* Projector = Ctx ? Ctx->Projector : nullptr;
		if (!Projector) return;

		const FLinearColor Color = ParseColor(PaintValue(Paint, TEXT("fill-color")), FLinearColor(0.5f, 0.5f, 0.5f, 0.5f));
		const FLinearColor OutlineColor = ParseColor(PaintValue(Paint, TEXT("fill-outline-color")), Color);

		UProceduralMeshComponent* Pmc = NewObject<UProceduralMeshComponent>(Parent);
		Pmc->AttachToComponent(Parent->GetRootComponent(), FAttachmentTransformRules::KeepRelativeTransform);
		Pmc->RegisterComponent();
		Parent->AddInstanceComponent(Pmc);

		int32 Section = 0;
		for (const TArray<TArray<FVec2d>>& Rings : OFMFantasyMaps::ExtractPolygons(F.Geometry))
		{
			if (Rings.Num() == 0) continue;
			const TArray<FVec2d>& Outer = Rings[0];
			if (Outer.Num() < 3) continue;

			TArray<FVector2D> V2;
			TArray<FVector> Verts;
			V2.Reserve(Outer.Num());
			Verts.Reserve(Outer.Num());
			for (const FVec2d& P : Outer)
			{
				const FVector V = Projector->Project(P.X, P.Y);
				V2.Add(FVector2D(V.X, V.Y));
				Verts.Add(FVector(V.X, V.Y, V.Z));
			}

			TArray<int32> Tris = OFMFantasyMaps::Triangulate(V2);
			TArray<FVector> Normals; Normals.Init(FVector::UpVector, Verts.Num());
			TArray<FVector2D> Uvs; Uvs.Reserve(Verts.Num());
			for (const FVector2D& P : V2) Uvs.Add(P);
			TArray<FLinearColor> Colors; Colors.Init(Color, Verts.Num());
			TArray<FProcMeshTangent> Tangents; Tangents.Init(FProcMeshTangent(1, 0, 0), Verts.Num());
			Pmc->CreateMeshSection_LinearColor(Section++, Verts, Tris, Normals, Uvs, Colors, Tangents, false);

			TArray<FVector> OutlinePath;
			OutlinePath.Reserve(Outer.Num() + 1);
			for (const FVec2d& P : Outer) OutlinePath.Add(Projector->Project(P.X, P.Y));
			OutlinePath.Add(OutlinePath[0]);
			BuildLineSection(Pmc, Section++, OutlinePath, 2.f, OutlineColor);
		}
		if (UMaterialInstanceDynamic* M = MakeColorMaterial(Parent, Color))
		{
			for (int32 I = 0; I < Section; ++I) Pmc->SetMaterial(I, M);
		}
	}

	void BuildSymbol(UFantasyMapSceneBuilder* Ctx, AActor* Parent, const FGeoJsonFeature& F, const TSharedPtr<FJsonObject>& Paint, const TSharedPtr<FJsonObject>& Layout)
	{
		UCoordinateProjector* Projector = Ctx ? Ctx->Projector : nullptr;
		if (!Projector) return;

		FString Template;
		if (Layout.IsValid()) Layout->TryGetStringField(TEXT("text-field"), Template);
		const FString Text = FTextTemplate::Expand(Template, F.Properties, FString());

		const FLinearColor Color = ParseColor(PaintValue(Paint, TEXT("text-color")), FLinearColor::White);
		FJsonValuePtr TextSize;
		if (Layout.IsValid()) TextSize = Layout->TryGetField(TEXT("text-size"));
		const float Size = ResolveNumber(TextSize, 12.f);

		for (const FVec2d& P : OFMFantasyMaps::ExtractPoints(F.Geometry))
		{
			UTextRenderComponent* Tr = NewObject<UTextRenderComponent>(Parent);
			Tr->AttachToComponent(Parent->GetRootComponent(), FAttachmentTransformRules::KeepRelativeTransform);
			Tr->SetRelativeLocation(Projector->Project(P.X, P.Y));
			Tr->SetText(FText::FromString(Text));
			Tr->SetTextRenderColor(Color.ToFColor(true));
			Tr->SetWorldSize(Size);
			Tr->SetHorizontalAlignment(EHTA_Center);
			Tr->SetVerticalAlignment(EVRTA_TextCenter);
			Tr->RegisterComponent();
			Parent->AddInstanceComponent(Tr);
		}
	}
}
