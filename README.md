# OFM Fantasy Maps for Unreal Engine

Generate Unreal Engine scenes from [Open Fantasy Maps](https://map.fantasymaps.org) styles. Point the plugin at a map name and a zoom level — every visible layer becomes an actor hierarchy, every feature becomes a primitive or your own Blueprint class.

![CI](https://github.com/openfantasymap/ofm-unreal/actions/workflows/ci.yml/badge.svg)
![Release](https://github.com/openfantasymap/ofm-unreal/actions/workflows/release.yml/badge.svg)

## Features

- Fetches any map from `static.fantasymaps.org` at runtime or in the editor
- Filters layers by zoom level (`minzoom` / `maxzoom` from the Mapbox style spec)
- Evaluates Mapbox-style `filter` expressions — legacy and expression syntax
- Renders `background`, `circle`, `line`, `fill`, `symbol` layers to static meshes / procedural meshes / `UTextRenderComponent`
- Feature-to-actor mapping: wire your Blueprint classes to layers via a `FantasyMapFeatureMapperSet` data asset, or implement `IFantasyMapFeatureMapper` for full control
- No Mapbox SDK dependency

## Installation

### Drop-in

1. Copy this repository into your project's `Plugins/OFMFantasyMaps/` directory.
2. Regenerate project files (`Right-click .uproject → Generate Visual Studio project files` or the equivalent on your platform).
3. Build and launch the editor. Enable the plugin in `Edit → Plugins → World Building` if it isn't on by default.

### Marketplace

Import through the Epic Games Launcher once the listing is live.

## Usage

### Editor window

`Window → OFM → Fantasy Maps`

Click **Load catalog** to pull the available maps from `timelines.json`, pick one (or type a map name like `sta`), set a zoom, optionally attach a `FantasyMapFeatureMapperSet`, then **Build Scene**.

### From C++

```cpp
#include "FantasyMapSceneBuilder.h"
#include "CoordinateProjector.h"

UFantasyMapSceneBuilder* Builder = NewObject<UFantasyMapSceneBuilder>(this);
Builder->Projector->Scale = 100.0;          // cm per degree — tune per map
Builder->MapperSet = MyMapperSetAsset;
AActor* Root = Builder->Build(GetWorld(), TEXT("sta"), /*Zoom=*/ 6.0);
```

### From Blueprint

Use the `BuildFantasyMap` async action (search for it in the graph). It takes a builder, map name, zoom, and optional parent actor, and fires `OnCompleted` on the game thread with the root actor.

## Viewport bounds

Large source maps often cover a continent when you only care about a city. Set
`UFantasyMapSceneBuilder::Bounds` (`FGeoBBox`) or toggle **Limit to bounding box**
in the editor window to drop every feature whose lon/lat bbox does not intersect
the user-specified bbox. The source file is still fetched once; the bbox gate
runs alongside the Mapbox `filter` gate and skips work before any actor is
spawned.

```cpp
Builder->Bounds.bEnabled = true;
Builder->Bounds.MinLon = 12.40; Builder->Bounds.MaxLon = 12.55;
Builder->Bounds.MinLat = 41.85; Builder->Bounds.MaxLat = 41.95;
```

## Feature mapping

### Data asset wiring

Create a `FantasyMapFeatureMapperSet` data asset via `Content Browser → Miscellaneous → Data Asset → Fantasy Map Feature Mapper Set`.

Each `BlueprintFeatureMapper` entry matches by regex on `LayerIdPattern` (+ optional `SourceLayerPattern`, `GeometryType`) and spawns your Blueprint class with one of three placement strategies:

| Field                | Meaning                                                   |
|----------------------|-----------------------------------------------------------|
| LayerIdPattern       | Regex matched against `FMapLayer::Id`                     |
| SourceLayerPattern   | Regex matched against `FMapLayer::SourceLayer`            |
| GeometryType         | Optional filter: `Point`, `LineString`, `Polygon`, …      |
| ActorClass           | `TSubclassOf<AActor>` to spawn                            |
| Placement            | `Centroid` / `EachPoint` / `FirstPoint`                   |
| ScaleMultiplier      | Multiplied into the instance's relative scale             |
| NameTemplate         | `{property}` placeholders expanded against feature props  |

### Custom `IFantasyMapFeatureMapper`

```cpp
UCLASS()
class USystemMapper : public UObject, public IFantasyMapFeatureMapper
{
	GENERATED_BODY()
public:
	UPROPERTY() TSubclassOf<AActor> StarActor;

	virtual bool Matches(const FMapLayer& Layer, const FGeoJsonFeature& F) const override
	{
		return Layer.Id == TEXT("systems-circle");
	}
	virtual AActor* Build(const FFeatureBuildContext& Ctx) override
	{
		FVec2d C = OFMFantasyMaps::Centroid(Ctx.Feature.Geometry);
		AActor* A = Ctx.World->SpawnActor<AActor>(StarActor);
		A->SetActorRelativeLocation(Ctx.GetProjector()->Project(C.X, C.Y));
		return A;
	}
};

Builder->Mappers.Add(NewMapper);
```

Or `UDelegateFeatureMapper` for inline lambdas. Mappers are tried in insertion order; the first `Matches` wins. Features with no mapper fall through to the default primitive renderer.

## Mapbox filter support

`Layer.Filter` is evaluated per feature before rendering:

- Combinators: `all`, `any`, `none`, `!`
- Comparisons: `==`, `!=`, `<`, `<=`, `>`, `>=`
- Set: `in`, `!in` (incl. `["literal", [...]]`)
- Existence: `has`, `!has`
- `match` with label arrays and fallback
- Legacy key refs: bare property name, `$type`, `$id`
- Expression refs: `["get", k]`, `["geometry-type"]`, `["id"]`, `["literal", v]`

Features that fail the filter are silently dropped.

## Live data — geomqtt interop

Pair this plugin with [geomqtt](https://github.com/openfantasymap/geomqtt) to overlay moving objects (vehicles, NPCs, players) onto the static scene. geomqtt publishes GeoJSON on slippy-tile topics (`geo/<set>/<z>/<x>/<y>`); this plugin provides the glue:

- `FTileMath` — slippy-tile ↔ lon/lat, bbox → tile enumeration, and a `Topic(set, z, x, y)` helper
- `ULiveFeatureTrackerComponent` — `UActorComponent` that upserts GeoJSON features into live actors, reusing the same `FFeatureMapperRegistry` the static builder uses

```cpp
ULiveFeatureTrackerComponent* Tracker = NewObject<ULiveFeatureTrackerComponent>(Owner);
Tracker->RegisterComponent();
Tracker->Configure(Builder, /*VirtualLayerId=*/ TEXT("vehicles"));

for (const FTileXY& Tile : FTileMath::TilesCoveringBbox(MinLon, MinLat, MaxLon, MaxLat, /*Z=*/ 10))
{
	Mqtt->Subscribe(FTileMath::Topic(TEXT("vehicles"), 10, Tile.X, Tile.Y));
}

Mqtt->OnFeature.AddLambda([Tracker](const FGeoJsonFeature& F) { Tracker->Upsert(F); });
Mqtt->OnDelete .AddLambda([Tracker](const FString& Id) { Tracker->Remove(Id); });
```

Add a mapper entry whose `LayerIdPattern` matches the virtual layer id (e.g. `vehicles`) and your actor class is spawned at each live position and moved in place on subsequent updates. The MQTT transport itself stays in geomqtt's UE client — this plugin is transport-agnostic.

## Architecture

```
Source/
  OFMFantasyMaps/             Runtime module
    Public/FantasyMapsClient.h    HTTP client (timelines.json / map.json / GeoJSON sources)
    Public/FantasyMapsTypes.h     FMapStyle, FMapLayer, FMapSource, FGeoJson*, FTimelineCatalog
    Public/FantasyMapSceneBuilder.h  Orchestrator — zoom filter + actor hierarchy + async action
    Public/LayerBuilders.h        background / circle / line / fill / symbol defaults
    Public/FeatureMapping.h       IFantasyMapFeatureMapper + UBlueprintFeatureMapper + UFantasyMapFeatureMapperSet
    Public/MapboxFilter.h         Filter evaluator
    Public/GeoUtils.h             Geometry helpers (extract points/lines/polygons, centroid)
    Public/Triangulator.h         Ear-clipping for fill polygons
    Public/CoordinateProjector.h  Flat lon→X, lat→Y projection with Z base
    Public/TileMath.h             Slippy-tile ↔ lon/lat + geomqtt topic helpers
    Public/LiveFeatureTracker.h   Upsert/remove live features through the mapper registry
    Public/FeatureProperties.h    Component mirror of the static map feature props

  OFMFantasyMapsEditor/        Editor module
    Public/FantasyMapsEditorModule.h  Nomad tab + ToolMenus entry under Window → OFM
    Public/SFantasyMapsBuildWidget.h  Slate build window
```

## Coordinate convention

GeoJSON `[lon, lat]` → UE `FVector(X = (lon − OriginLon) × Scale, Y = (lat − OriginLat) × Scale × (FlipY ? −1 : 1), Z = BaseZ)`.

UE is Z-up. `Scale` is in cm-per-degree; tune it per map — the Unity defaults do not carry over.

## Requirements

- Unreal Engine 5.2 or newer
- Runtime module: `Core`, `CoreUObject`, `Engine`, `HTTP`, `Json`, `JsonUtilities`, `ProceduralMeshComponent`
- Editor module (editor only): `Slate`, `SlateCore`, `UnrealEd`, `EditorStyle`, `EditorSubsystem`, `ToolMenus`, `PropertyEditor`

## Releasing

1. Bump `VersionName` in `OFMFantasyMaps.uplugin`.
2. Commit, then tag `vX.Y.Z` matching the version.
3. Push the tag. `.github/workflows/release.yml` zips the plugin and attaches it to a GitHub Release.
4. For the Marketplace, download the zip from the release and upload it through the [Epic Publisher Portal](https://publish.unrealengine.com/) — Epic offers no public publish API.

## License

TBD.
