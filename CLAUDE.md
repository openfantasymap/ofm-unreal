# CLAUDE.md

Guidance for Claude Code working in this repository.

## Project

Unreal Engine plugin that builds actor hierarchies from Open Fantasy Maps (map.fantasymaps.org) styles. It is a drop-in `Plugins/OFMFantasyMaps/` plugin — `OFMFantasyMaps.uplugin` at the root, `Source/OFMFantasyMaps/` (runtime) and `Source/OFMFantasyMapsEditor/` (editor) each with their own `.Build.cs`.

## Architecture

`UFantasyMapSceneBuilder::Build(World, MapName, Zoom, Parent)` is the entry point:

1. `FFantasyMapsClient` fetches `https://static.fantasymaps.org/{MapName}/map.json`
2. Layers are filtered by `Zoom` vs `MinZoom` / `MaxZoom`
3. For each visible layer, `LayerBuilders` loads the GeoJSON source (resolving relative URLs via `FFantasyMapsClient::ResolveUrl`) and iterates features
4. Per feature: `FMapboxFilter::Evaluate(Layer.Filter, Feature)` gate → mapper registry lookup → primitive default
5. Mappers come from code (`Builder->Mappers.Add(...)`) or a `UFantasyMapFeatureMapperSet` data asset

Runtime module has no editor-only includes. Editor-only behavior (SObjectPropertyEntryBox, Slate tab, selection) lives in `OFMFantasyMapsEditor`.

## Conventions

- All async I/O returns `TFuture<T>`. `FHttpModule::CreateRequest()` wraps complete callbacks into a `TPromise`.
- JSON parsing uses `FJsonSerializer::Deserialize`; no third-party JSON.
- Polymorphic JSON tree nodes (Mapbox filter expressions, GeoJSON coordinates) live on structs as `TSharedPtr<FJsonObject>` / `TArray<TSharedPtr<FJsonValue>>` — not `UPROPERTY` since UE reflection can't carry them.
- Naming: `F` structs, `U` UObjects, `A` Actors, `I` interfaces. `#pragma once` in every header. No `m_` prefix.

## Coordinate convention

GeoJSON `[lon, lat]` → UE `FVector(X = (lon − OriginLon) × Scale, Y = (lat − OriginLat) × Scale × (FlipY ? −1 : 1), Z = BaseZ)`.

Unreal is Z-up. `bFlipY` exists for parity with the Unity plugin's axis flip; usually leave it off. `Scale` is in cm-per-degree — expect values 50–500× larger than Unity defaults because UE's base unit is cm.

## Commands

### Build

```bash
# From your host .uproject:
UnrealBuildTool <ProjectName> Win64 Development -Project=<ProjectName>.uproject -WaitMutex -FromMsBuild
```

(On Linux/macOS replace `Win64` with `Linux` / `Mac`.)

### Regenerate project files

Right-click the host `.uproject` → `Generate Visual Studio project files`, or run the platform equivalent (`UnrealBuildTool -projectfiles`).

### Package the plugin as a zip (no UE install needed)

```bash
git archive --format=zip --prefix=OFMFantasyMaps/ HEAD \
  OFMFantasyMaps.uplugin Source README.md CLAUDE.md \
  > OFMFantasyMaps-dev.zip
```

## Release flow

1. Bump `VersionName` in `OFMFantasyMaps.uplugin`.
2. Commit and tag `vX.Y.Z`.
3. Push the tag. `.github/workflows/release.yml`:
   - Verifies tag version matches the `.uplugin`
   - Zips `Source/`, `Content/` (if present), `Resources/` (if present), `*.uplugin`, `README.md`, `CLAUDE.md`, `LICENSE*`
   - Attaches the zip to a GitHub Release
4. For the Marketplace, download the zip from the release and upload through the [Epic Publisher Portal](https://publish.unrealengine.com/). There is no automated publish API.

## geomqtt interoperability

[geomqtt](https://github.com/openfantasymap/geomqtt) fans Redis GEO sets out over MQTT on slippy-tile topics (`geo/<set>/<z>/<x>/<y>`, GeoJSON payloads). This plugin stays transport-agnostic and provides:

- `FTileMath` — Web Mercator slippy-tile math (`LonLatToTile`, `TileNWCorner`, `TilesCoveringBbox`), plus `Topic(Set, Z, X, Y)` and `TopicWildcard(Set, Z)`
- `ULiveFeatureTrackerComponent` — keeps a `featureId → AActor` map and reuses the builder's `FFeatureMapperRegistry`. One mapper set drives both the static base map and the moving live overlay.

Design intent: a live "virtual layer" is a synthesized `FMapLayer` with `Id = VirtualLayerId` (e.g. `vehicles`) that the tracker feeds into the mapper lookup. Entries whose `LayerIdPattern` matches the virtual id handle the live features. On upsert with an existing id, the tracker **re-positions** the actor in place instead of re-spawning it.

## Gotchas

- `Triangulator` is ear-clipping and assumes simple (non-self-intersecting) polygons. Polygons with holes use only the outer ring.
- `LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"))` ties the default circle/background renderer to the engine's basic shapes. Custom projects that strip those need to provide their own mapper.
- `BasicShapeMaterial` is used as the default material template; it exposes a `Color` vector parameter. If a project forks that material, default colors may not apply.
- `UFantasyMapSceneBuilder::Build` calls `TFuture::Wait()` on the HTTP promise and blocks the calling thread. From Blueprint always prefer `UAsyncAction_BuildFantasyMap`. From C++ game-thread code, prefer chaining `FFantasyMapsClient::GetMap(...).Next(...)` yourself.
- Mapbox filter `in` has two syntaxes — legacy `["in", key, v1, v2]` and expression `["in", key, ["literal", [v1, v2]]]`. Both are supported.
- When parsing numbers from strings, we use `FDefaultValueHelper::ParseDouble` which is invariant-culture by construction.

## Ports from the Unity reference

This plugin is a feature-for-feature port of the Unity plugin in `ofm-unity`. The translation table:

| Unity                                 | Unreal                                           |
|---------------------------------------|--------------------------------------------------|
| `FantasyMapSceneBuilder.BuildAsync`   | `UFantasyMapSceneBuilder::Build`                 |
| `FeatureMapperSet` (ScriptableObject) | `UFantasyMapFeatureMapperSet` (UDataAsset)       |
| `PrefabFeatureMapper` (+ prefab)      | `UBlueprintFeatureMapper` (+ `TSubclassOf<AActor>`) |
| `LineRenderer`                        | `UProceduralMeshComponent` line strip            |
| `TextMesh`                            | `UTextRenderComponent`                           |
| `LiveFeatureTracker` MonoBehaviour    | `ULiveFeatureTrackerComponent` `UActorComponent` |

When reading the Unity source as a reference: the primitives layer (`LayerBuilders.cs`) uses `Shader.Find("Standard")`. The UE port uses `BasicShapeMaterial` with a vector `Color` parameter applied via `UMaterialInstanceDynamic`.
