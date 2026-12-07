# Graph Report - Fish  (2026-11-26)

## Corpus Check
- 187 files · ~316,096 words
- Verdict: corpus is large enough that graph structure adds value.
- Unclassified: 588 file(s) not represented in the graph (top: .uasset 467, .fbx 111, .ini 3)
- WARNING: 588 of 810 files seen (73%) have no supported extractor and are missing from this graph entirely. It may look complete while representing only part of the codebase.

## Summary
- 4322 nodes · 8284 edges · 215 communities (169 shown, 46 thin omitted)
- Extraction: 86% EXTRACTED · 14% INFERRED · 0% AMBIGUOUS · INFERRED: 1121 edges (avg confidence: 0.85)
- Token cost: 977,674 input · 11,000 output

## Graph Freshness
- Built from commit: `98dc9d52`
- Run `git rev-parse HEAD` and compare to check if the graph is stale.
- Run `graphify update .` after code changes (no API cost).

## Community Hubs (Navigation)
- Рыбак: ALakeCharacter
- Live Fish: ALakeLife
- Рыба ALakeFish
- Удочка ALakeRod (вид)
- Рыба: настройка и виды
- .Tick
- Погода ALakeWeather
- Сборка уровня ULakeLevelLibrary
- Поза удилища и руки
- Генерация текстур (Blender)
- Три удочки и чехол (сервер)
- Волны от ветра
- Стенд ловли FishingBench
- Скрипты редактора Unreal
- Деревенские ассеты (Blender)
- Тело рыбы FLakeSwimmer
- Паспорт вида FFishSpeciesInfo
- Модели снастей и чехла
- Связи рыбы и рыбака
- Чехол и призрак ALakeRodCase
- LakeMap.cpp
- Рябь ALakeRipples
- Прибрежные растения (Blender)
- Слоты удочек FLakeRodSlot
- LakeLife.cpp
- Ввод удочки FRodInput
- Окружение и свет
- Импорт ассетов
- LakeMap.h
- .BottomZ
- Разметка карты LakeMap.h
- Состояние боя FLakeFishFight
- Сетка ряби FLakeRippleSim
- ImportBottomProps.py
- Бой и подсечка у рыбака
- Биомы BuildLakeBiomes
- Вода: кислород и условия
- FShoreField
- Поклёвка FFishAtBait
- Физика удилища и поплавка
- Стенд SwimLab
- Генерация звуков
- Виджет меню
- Меню: настройки звука
- FBankThing
- Модели растений (Blender)
- FVector2D
- Деревня: участки и мостки
- Стиль боя вида
- Вид рыб Meshy
- Контроллер игрока и меню
- Стиль поклёвки вида
- Движения поплавка при поклёвке
- Питание вида
- Тест физического плавания
- Время суток и условия клёва
- Манифест моделей Meshy
- Карты биомов
- Тесты вынимания рыбы
- Хребты рельефа FSpine
- FGroundbaitSpot
- Формы дна: ямы и отмели
- ALakeHUD
- Модели рыб (Blender)
- Запас и размеры вида
- Рябь: камера и запуск
- FLakeFoodField
- Props/manifest.json
- LakeFish: FFishNetSmoothing
- FLakeTackle
- Журнал проверок «Тихого озера»
- .Escape
- FLakeWeatherState
- CreateFisherMaterials: Graph
- GenerateVillageModels.py
- LakeBiomes: ULakeBiomeLibrary
- ALakeBirds
- ALakeEnvironment
- LakeWeather: SetWeather
- GenerateFisherClothes.py
- GenerateLakeWeeds.py
- FisherAnim.cpp
- FisherAnim.h
- LakeFishTools.cpp
- LakeGame: IsCaseWindowOpen
- README: FFishSpeciesInfo species passport JSON
- LakeFish: FFishMood
- LakeRipples: AddFloatSources
- UFisherAnimInstance
- README: FLakeSwimmer physical fish body
- README: Fish species passports (Content/LiveFish/Species/*.json
- LakeBiomes: EBiome
- .Get
- Реструктуризация документации QuietLake — дизайн
- Изоляция и разбиение тестов — дизайн
- .StowRodsAtStart
- CLAUDE: QuietLake.Fishing automation tests (LakeFishingTest.cpp
- WORLD: LakeMap single source of lake layout
- LakeLife: FMotionStats
- LakeRod: FVector
- package.json
- Meshes/manifest.json
- Единый сценарий сборки мира — дизайн
- CLAUDE: Fight and landing on fixed-length line (UpdateRodHands, LineSpring, UpdateLiftedFish
- WORLD: Fish species passports (Content/LiveFish/Species/*.json
- QuietLake.Build: QuietLake
- README: Lake «Деревня над плёсом» layout (LakeMap, 17 spots
- FFisherAnimProxy
- LakeFishFight: SurfaceAt
- FBallInFlight
- LakeLife: FFryShoal
- LakeLife: FSpotWatch
- LakeRipples: Tick
- WORLD: Physical pole rod, line, float and rig (LakeRod, XPBD
- FisherAnim: FCsGrip
- LakeFish: AllSpecies
- LakeWeather: FPreset
- LakeLife.h
- WorldBuild.ps1
- LakeFish: FFishDiet
- LakeFish: FFishGait
- LakeFish: FFishHabitat
- LakeLife: FPreyWatch
- LakeMenu: Label
- LakeWeather: FStrike
- CreateTrackMaterials.py
- LakeLife: FJump
- LakeLife: FShownStats
- ImportTackle.py
- ImportTexturedFish.py
- ImportVillageAssets.py
- Time of day and weather (LakeWeather, 48-min day)
- LakeSwimLab.cpp
- LakeRod: FCastTuning
- LakeLife: FLakeSign
- LakeLife: FStats
- CreateTerrainMaterial.py
- GenerateFisherClothes: side_of
- LakeVillage: actor
- LakeBench: FBenchCase
- LakeFish: EState
- LakeFish: FFishGroupSize
- LakeMap: FSpotSeed
- T_Sign_Village: Horizontally Mirrored Sign Lettering
- LakeGame.h
- fish-landing-fix: Hooked fish as physical body (FLakeSwimmer, MoveHooked, Drawn
- .Get
- LakeMap: FZones
- AddFishSpine.py
- CreateLifeAssets.py
- T_CloudShape - cloud base shape 3D noise slices
- GenerateFisherClothes: boot_rings
- LakeLife: FSwarmView
- LakeMap: FBluff
- LakeMap::ZonesAt
- Вываживание как в жизни: руки, рывок и подвод к берегу
- CreateWoodMaterials.py
- GenerateFisherClothes: garment_uv
- GenerateFisherClothes: collar
- ImportFish.py
- ImportTrees.py
- LakeBiomes: FBiomeInfo
- BiomeOf
- LakeFishFight: EFightPhase
- FGroundGrid
- .LayoutLine
- GenerateLakeSounds.py
- LakeMap: FBank
- LakeMap: FStep
- LakeRipples: FQueued
- LICENSE: Lake nature sounds (radio aporee, Public Domain Mark 1.0
- Review Focus
- FBallView
- LakeGame: EPlacing
- FStockPlace
- LakeMap: FDescent
- FStroke
- Local bait discovery and distributed feeding implementation plan
- GenerateFisherClothes: drape
- TuneVillageWater.py
- .RodPoseTarget
- FFishLearning
- LakeLife: Get
- T_Birch_Bark_C: Tree bark atlas layout (trunk / branch / twig bands
- GenerateFisherClothes: smooth_borders
- PrepareVillageAssets.py + RebakeVillageAssets.py
- CLAUDE: Fisher MetaHuman and clothing pipeline
- .mcp: mcp.json
- README: F12 screenshot (ALakeCharacter::TakeScreenshot
- Оглавление
- GenerateFisherClothes: cap_point
- GenerateFisherClothes: finish
- GenerateFisherClothes: garment_from_body
- GenerateFisherClothes: wear_colour
- GenerateFisherClothes: skin_from_body
- VillageAssets: Village surfaces pipeline
- README: How to add a new species (6 steps
- unreal-mcp plugin icon
- Проверено 9 ноября 2026 — дно озера: рельеф и подводная жизнь
- Проверено 8 ноября 2026 — F12 сохраняет скриншот
- Проверено 8 ноября 2026 — свободная камера для осмотра карты (только разработка)

## God Nodes (most connected - your core abstractions)
1. `ALakeCharacter` - 423 edges
2. `ALakeFish` - 296 edges
3. `ALakeLife` - 183 edges
4. `ALakeWeather` - 140 edges
5. `Журнал проверок «Тихого озера»` - 131 edges
6. `ALakeRod` - 110 edges
7. `ALakeRipples` - 76 edges
8. `FFishSpeciesInfo` - 61 edges
9. `FLakeSwimmer` - 61 edges
10. `FLakeFishFight` - 59 edges

## Surprising Connections (you probably didn't know these)
- `Проверено 16 ноября 2026 — кромка воды у берегов` --references--> `GroundExact()`  [INFERRED]
  docs/CHECKS.md → Source/QuietLake/LakeMap.cpp
- `Решение` --references--> `FLakeFishingFixture`  [INFERRED]
  docs/superpowers/specs/2026-11-25-test-isolation-design.md → Source/QuietLake/LakeTestCommon.h
- `Проверено 9 ноября 2026 — деревня на холме над плёсом` --references--> `Clearing()`  [INFERRED]
  docs/CHECKS.md → Source/QuietLake/LakeBiomes.cpp
- `Проверено 12 ноября 2026 — ловля: прицельный заброс, борьба с рыбой, снасть` --references--> `FLakeTackle`  [INFERRED]
  docs/CHECKS.md → Source/QuietLake/LakeFish.h
- `Проверено 15 ноября 2026 — рыба разделена на части (без изменения поведения)` --references--> `FLakeFishFight`  [INFERRED]
  docs/CHECKS.md → Source/QuietLake/LakeFishFight.h

## Import Cycles
- None detected.

## Hyperedges (group relationships)
- **Species passports drive stocking, food, oxygen, learning and bites** — world_species_passports, world_pond_stocking, world_fish_food, world_water_layers_oxygen, world_fish_learning, world_bite_patterns [EXTRACTED 1.00]
- **Species passport sections of FFishSpeciesInfo** — content_livefish_species_readme_ffishspeciesinfo, content_livefish_species_readme_ffishbitestyle, content_livefish_species_readme_ffishfeeding, content_livefish_species_readme_ffishdiet, content_livefish_species_readme_ffishfightstyle, content_livefish_species_readme_stock, content_livefish_species_readme_learning, content_livefish_species_readme_ffishgait [EXTRACTED 1.00]
- **Water surface rendering and shared surface height for tackle and fish** — world_village_water_material, world_wind_ripple_layers, world_lake_waves, world_live_ripples, world_physical_rod, world_hooked_fish_swimmer [EXTRACTED 1.00]
- **Physical fight and landing: rod hands, hooked swimmer body, tackle limits, surface rest** — world_fight_mechanics, world_hooked_fish_swimmer, world_tackle_strength, world_surface_rest, docs_heavy_fish_landing_held_lift, docs_fish_landing_fix_surface_rest [INFERRED 0.85]
- **Fishing cycle: cast, bite, strike, fight, landing** — readme_pendulum_cast, readme_bite_decision, readme_hook_contact, readme_physical_fight, readme_hand_landing [INFERRED 0.85]
- **Live Fish ecology stages driven by species passports** — readme_natural_food, readme_water_layers_oxygen, readme_species_interactions, readme_mixed_schools, readme_fish_learning, readme_groundbait, readme_fish_species_passports [INFERRED 0.85]
- **Water surface on engine Water: material, ripples, wind waves, colour** — readme_village_water_material, readme_ripples, readme_wind_waves, readme_water_color [INFERRED 0.85]
- **Village shop sign texture set (market, fishing shop, store, tackle, fish, village name)** — tools_generatedsigns_t_sign_fish_fish_sign, tools_generatedsigns_t_sign_fishingshop_fishing_shop_sign, tools_generatedsigns_t_sign_market_fish_market_sign, tools_generatedsigns_t_sign_store_store_sign, tools_generatedsigns_t_sign_tackle_tackle_sign, tools_generatedsigns_t_sign_village_village_name_sign [INFERRED 0.95]

## Communities (215 total, 46 thin omitted)

### Community 0 - "Рыбак: ALakeCharacter"
Cohesion: 0.01
Nodes (177): ALakeCharacter, AimChoice, AimOptions, AimRod, ArmGiveForce, ArmGiveShown, ArmReach, bAimCase (+169 more)

### Community 1 - "Live Fish: ALakeLife"
Cohesion: 0.02
Nodes (65): ALakeLife, AllFish, Attenuation, BallMeshes, BallsInFlight, BallViews, bStockLogged, BubbleSound (+57 more)

### Community 2 - "Рыба ALakeFish"
Cohesion: 0.02
Nodes (112): ALakeFish, Agility, AtBait, AvoidFrom, AvoidStrength, AvoidUntil, BaitShy, BankHits (+104 more)

### Community 3 - "Удочка ALakeRod (вид)"
Cohesion: 0.03
Nodes (70): ALakeRod, Baits, bBobberInWater, bCatchLaunched, BendDamp, bInitialised, BiteAnchor, BiteFloat (+62 more)

### Community 4 - "Рыба: настройка и виды"
Cohesion: 0.04
Nodes (52): Проверено 29 октября 2026 (нестабильный сетевой тест плавности рыб), Size01, ALakeFish::AtSurfaceMoment(), ALakeFish::AvoidNeighbours(), ALakeFish::Clout(), ALakeFish::ContactRadius(), ALakeFish::MouthOffset(), ALakeFish::OnRep_NetLocation() (+44 more)

### Community 5 - ".Tick"
Cohesion: 0.08
Nodes (16): ALakeEnvironment::GroundHeight(), ALakeEnvironment::IsWater(), FLakeCastHoldTest::RunTest(), FLakeCastingTest::RunTest(), FLakeContactPhysicsTest::RunTest(), FLakeFishingTest::RunTest(), FLakeRodCaseTest::RunTest(), FLakeRodControlTest::RunTest() (+8 more)

### Community 6 - "Погода ALakeWeather"
Cohesion: 0.03
Nodes (65): ALakeWeather, Atmosphere, bBound, BlendSeconds, BlendStart, bLoggedClock, bMeasureFrames, bOwnClouds (+57 more)

### Community 7 - "Сборка уровня ULakeLevelLibrary"
Cohesion: 0.05
Nodes (19): Проверено 15 ноября 2026 — круги ряби на Water, Contours(), ULakeLevelLibrary::BakeGround(), ULakeLevelLibrary::ConnectStreamMouths(), ULakeLevelLibrary::RebuildLandWithoutBrush(), ULakeLevelLibrary::UpdateLandscape(), ULakeLevelLibrary::WaterAlignmentLog(), EditorWorld() (+11 more)

### Community 8 - "Поза удилища и руки"
Cohesion: 0.04
Nodes (24): FLakeBaitTheftTest::RunTest(), FLakeThreeRodsTest::RunTest(), ALakeCharacter::ServerRelease_Implementation(), ALakeGameMode, NextSpawnSlot, ALakeCharacter::CastRestElevation(), ALakeCharacter::CreateFisherOutfit(), ALakeCharacter::FlyBoostPressed() (+16 more)

### Community 9 - "Генерация текстур (Blender)"
Cohesion: 0.06
Nodes (29): fbm_perlin(), fbm_worley(), grid(), normalise(), perlin(), remap(), save(), worley() (+21 more)

### Community 10 - "Три удочки и чехол (сервер)"
Cohesion: 0.05
Nodes (32): ERodKind, Count, Heavy, Light, Medium, ALakeCharacter::AimGround(), ALakeCharacter::CanPutRodAway(), ALakeCharacter::CloseCaseWindow() (+24 more)

### Community 11 - "Волны от ветра"
Cohesion: 0.05
Nodes (26): Проверено 15 ноября 2026 — волны вдвое ниже, без ряби поверх, Проверено 15 ноября 2026 — волны от ветра, Проверено 15 ноября 2026 — штиль без ряби, рябь по ветру, круги меньше, Activity, ULakeWaves::GetStatId(), ULakeWaves::Setup(), ULakeWaveGenerator, WindSpeed (+18 more)

### Community 12 - "Стенд ловли FishingBench"
Cohesion: 0.04
Nodes (45): FBench, ActAt, Attempts, bByItself, bHeld, BiteSeen, bNamed, bStruck (+37 more)

### Community 13 - "Скрипты редактора Unreal"
Cohesion: 0.04
Nodes (24): material(), log(), tick(), custom(), link(), node(), import_texture(), new_material() (+16 more)

### Community 14 - "Деревенские ассеты (Blender)"
Cohesion: 0.06
Nodes (18): decimate(), thin(), tris(), clean_foliage(), export_garden_crops(), extend_pier_piles(), main(), mesh_bvh() (+10 more)

### Community 15 - "Тело рыбы FLakeSwimmer"
Cohesion: 0.04
Nodes (41): FLakeSwimmer, Accumulator, Along, Back, Beat, BeatScale, Bend, Buoyancy (+33 more)

### Community 16 - "Паспорт вида FFishSpeciesInfo"
Cohesion: 0.05
Nodes (41): FFishSpeciesInfo, Acceleration, Baits, Bite, BurstSpeed, Condition, CruiseSpeed, DepthMax (+33 more)

### Community 17 - "Модели снастей и чехла"
Cohesion: 0.10
Nodes (28): arc(), band(), blob(), bobber(), bread(), extrude(), face(), handle() (+20 more)

### Community 18 - "Связи рыбы и рыбака"
Cohesion: 0.05
Nodes (13): ALakeCharacter, ECastResult, Early, Good, TestChooseRoamTarget(), TestLieFacing(), TestPrey(), TestRandom() (+5 more)

### Community 19 - "Чехол и призрак ALakeRodCase"
Cohesion: 0.06
Nodes (21): ALakeGhost, ALakeGhost::ALakeGhost(), CaseBody, CaseLid, RodBlank, RodHandle, ShownMode, ShownValid (+13 more)

### Community 20 - "LakeMap.cpp"
Cohesion: 0.11
Nodes (35): ShoreDistance, BackwaterSpine(), BankAt(), BankBed(), ChannelDepth(), Fbm(), FFlat, Reach (+27 more)

### Community 21 - "Рябь ALakeRipples"
Cohesion: 0.05
Nodes (35): Проверено 15 ноября 2026 — вода деревенского пруда на Water, Проверено 15 ноября 2026 — штатный материал Water, ALakeRipples, Applied, BackH, BackOrigin, bBackReady, FloatWave (+27 more)

### Community 22 - "Прибрежные растения (Blender)"
Cohesion: 0.11
Nodes (20): Builder, bulrush(), buttercup(), chamomile(), cornflower(), culm(), disc(), grass() (+12 more)

### Community 23 - "Слоты удочек FLakeRodSlot"
Cohesion: 0.05
Nodes (34): EFishingState, Bite, Fight, Idle, Landing, Waiting, ERodPlace, Case (+26 more)

### Community 24 - "LakeLife.cpp"
Cohesion: 0.06
Nodes (24): Проверено 31 октября 2026 (пруд заселён заново «Live Fish»), ALakeFish::LookForPrey(), FLakeStockingTest::RunTest(), CellOf(), ALakeLife::LogFood(), ALakeLife::LogMotion(), ALakeLife::LogPrey(), ALakeLife::LogSchools() (+16 more)

### Community 25 - "Ввод удочки FRodInput"
Cohesion: 0.06
Nodes (34): FRodInput, Bait, bBaitPresent, bFishHeld, bFishLowered, bFreeRig, BiteAmount, BiteDuration (+26 more)

### Community 26 - "Окружение и свет"
Cohesion: 0.07
Nodes (7): ALakeEnvironment::TerrainLayers(), ForestStart(), PierApproach(), SegmentDistance2D(), Woodland(), YawOf(), ALakeWeather::ServerNow()

### Community 27 - "Импорт ассетов"
Cohesion: 0.05
Nodes (10): custom(), node(), weather(), connect(), custom(), expression(), main(), main() (+2 more)

### Community 29 - ".BottomZ"
Cohesion: 0.09
Nodes (17): Проверено 25 ноября 2026 — изоляция и разбиение тестов, ALakeFish::ChooseLie(), ALakeFish::DropBait(), Depth01(), FLakeFeedingSpaceTest::RunTest(), FLakeBanksAndDepthTest::RunTest(), FLakeBitePatternsTest::RunTest(), FLakeFishBehaviourTest::RunTest() (+9 more)

### Community 30 - "Разметка карты LakeMap.h"
Cohesion: 0.10
Nodes (18): FSnag, bSunken, Radius, Root, Tip, FStream, bOutflow, Surface (+10 more)

### Community 31 - "Состояние боя FLakeFishFight"
Cohesion: 0.06
Nodes (30): FLakeFishFight, bFightAwake, bFightJump, bFirstRunDone, bShoreRun, bShoreTried, bSurfaceRest, bSwimming (+22 more)

### Community 32 - "Сетка ряби FLakeRippleSim"
Cohesion: 0.08
Nodes (19): FLakeRippleSim, Cell, Corner, Damping, Decay, DecayDamping, H, N (+11 more)

### Community 33 - "ImportBottomProps.py"
Cohesion: 0.11
Nodes (3): import_texture(), import_texture(), import_texture()

### Community 34 - "Бой и подсечка у рыбака"
Cohesion: 0.08
Nodes (12): ALakeCharacter::RunFishingBench(), ALakeCharacter::ConstrainFloat(), ALakeCharacter::Escape(), ALakeCharacter::GroundbaitTarget(), ALakeCharacter::HeldFishPoint(), ALakeCharacter::LeftShoulder(), ALakeCharacter::RodTip(), ALakeCharacter::StartCast() (+4 more)

### Community 35 - "Биомы BuildLakeBiomes"
Cohesion: 0.11
Nodes (17): Проверено 8 ноября 2026 — деревья не «штампованные», biome_actors(), box_actor(), box_size(), check(), clear_village_planting(), entry(), fresh() (+9 more)

### Community 36 - "Вода: кислород и условия"
Cohesion: 0.09
Nodes (28): FFishConditions, bMorning, Cloud, Fog, Hour, PressureTrend, Rain, Shock (+20 more)

### Community 37 - "FShoreField"
Cohesion: 0.08
Nodes (27): Field(), FShoreField, Blurred, D, Min, NX, NY, Shore (+19 more)

### Community 38 - "Поклёвка FFishAtBait"
Cohesion: 0.07
Nodes (26): Проверено 15 ноября 2026 — рыба разделена на части (без изменения поведения), FBiteState, bDone, bTried, Felt, Phase, Tries, Variant (+18 more)

### Community 39 - "Физика удилища и поплавка"
Cohesion: 0.16
Nodes (9): Apart(), BlankRadius(), FFloatSlice, Radius, S, Volume, FloatSlices(), Rope() (+1 more)

### Community 40 - "Стенд SwimLab"
Cohesion: 0.07
Nodes (21): ALakeSwimLab, bAuto, bHooked, Body, BodyGrams, BodyLength, bSideView, Camera (+13 more)

### Community 41 - "Генерация звуков"
Cohesion: 0.11
Nodes (17): add_burst(), save(), smooth_noise(), drop(), main(), noise(), save(), crack() (+9 more)

### Community 42 - "Виджет меню"
Cohesion: 0.09
Nodes (16): ULakeMenuWidget::OnApply(), ULakeMenuWidget::OnBack(), ULakeMenuWidget::OnExit(), ULakeMenuWidget::OnHelp(), ULakeMenuWidget::OnPlay(), ULakeMenuWidget::OnSettings(), ULakeMenuWidget, bInGame (+8 more)

### Community 45 - "FBankThing"
Cohesion: 0.15
Nodes (16): FBankThing, Facing, Location, FSoundPlace, Location, Sound, Volume, LakeMap::Lookout() (+8 more)

### Community 46 - "Модели растений (Blender)"
Cohesion: 0.17
Nodes (15): blade(), face(), flower(), flowers(), main(), meadowsweet(), mix(), new_bm() (+7 more)

### Community 47 - "FVector2D"
Cohesion: 0.10
Nodes (33): At(), E(), FSpot, bBoards, HalfWidth, Location, Name, Outward (+25 more)

### Community 48 - "Деревня: участки и мостки"
Cohesion: 0.07
Nodes (25): FFootbridge, A, B, FLilyBed, bYellow, Centre, MaxDepth, Radius (+17 more)

### Community 49 - "Стиль боя вида"
Cohesion: 0.08
Nodes (24): FFishFightStyle, AlongWeight, AwayWeight, BurstChance, BurstMax, BurstMin, DiveWeight, EffortCost (+16 more)

### Community 50 - "Вид рыб Meshy"
Cohesion: 0.13
Nodes (12): apply(), colour_code(), _connect(), _custom(), _node(), refresh(), connect(), custom() (+4 more)

### Community 51 - "Контроллер игрока и меню"
Cohesion: 0.11
Nodes (12): ALakeGameMode::ALakeGameMode(), ALakePlayerController, bMenuOpen, bStarted, Menu, MenuCamera, OrbitAngle, ALakePlayerController::BeginPlay() (+4 more)

### Community 52 - "Стиль поклёвки вида"
Cohesion: 0.09
Nodes (23): FFishBiteStyle, Comeback, DirectHold, EarlyStrikeText, FromBottomChance, KeepHolding, MaxTries, MaxVisits (+15 more)

### Community 53 - "Движения поплавка при поклёвке"
Cohesion: 0.09
Nodes (22): EBiteMotion, Drift, Hold, Lift, None, Peck, Sink, Tremble (+14 more)

### Community 54 - "Питание вида"
Cohesion: 0.09
Nodes (22): FFishFeeding, Bask, bHuntsFry, bJumps, bPredator, bRootsInSilt, BrowseSpeed, BrowseStep (+14 more)

### Community 55 - "Тест физического плавания"
Cohesion: 0.32
Nodes (3): FLakeSwimmerLineTest::RunTest(), FLakeSwimmerTest::RunTest(), Swim()

### Community 56 - "Время суток и условия клёва"
Cohesion: 0.18
Nodes (9): ALakeWeather::Daylight(), ALakeWeather::Describe(), ALakeWeather::EffectiveFog(), ALakeWeather::FishConditions(), ALakeWeather::PickNextWeather(), ALakeWeather::StormAmount(), ALakeWeather::TemperatureC(), ALakeWeather::WindVelocity() (+1 more)

### Community 57 - "Манифест моделей Meshy"
Cohesion: 0.09
Nodes (21): Bleak, length_cm, triangles, Bream, length_cm, triangles, Crucian, length_cm (+13 more)

### Community 58 - "Карты биомов"
Cohesion: 0.14
Nodes (3): ULakeBiomeLibrary::VillageLawnMapRect(), ULakeBiomeLibrary::BiomeColor(), ULakeBiomeLibrary::BiomeNames()

### Community 59 - "Тесты вынимания рыбы"
Cohesion: 0.27
Nodes (5): FLakeFightProfilesTest::RunTest(), FLakeFishAirborneTest::RunTest(), FLakeFishDrawnHeadTest::RunTest(), FLakeFishSurfaceRestTest::RunTest(), LandingFish()

### Community 60 - "Хребты рельефа FSpine"
Cohesion: 0.11
Nodes (17): FControl, W, X, Y, Z, FHit, Along, bSouth (+9 more)

### Community 61 - "FGroundbaitSpot"
Cohesion: 0.17
Nodes (11): FGroundbaitSpot, Added, Balls, Location, Since, FPlace, bWater, NearBank (+3 more)

### Community 62 - "Формы дна: ямы и отмели"
Cohesion: 0.10
Nodes (19): FBedPatch, Area, Inner, Shoulder, FEllipse, Axes, C, Seed (+11 more)

### Community 63 - "ALakeHUD"
Cohesion: 0.06
Nodes (17): ALakeHUD, bShowLife, bShowMap, DragRod, LastStatus, MapOrigin, MapTexture, MapWorldSize (+9 more)

### Community 64 - "Модели рыб (Blender)"
Cohesion: 0.28
Nodes (10): body_colour(), build_fish(), add_face(), fin(), curve(), hash2(), lerp(), main() (+2 more)

### Community 65 - "Запас и размеры вида"
Cohesion: 0.10
Nodes (17): FFishSigns, Bubbles, Jump, Rise, Scatter, Splash, Swirl, FFishSizeBand (+9 more)

### Community 66 - "Рябь: камера и запуск"
Cohesion: 0.11
Nodes (3): ALakeRipples::BeginPlay(), ALakeRipples::FindWater(), ALakeRipples::FinishStep()

### Community 67 - "FLakeFoodField"
Cohesion: 0.06
Nodes (32): EFishFood, Benthos, Fish, Fry, Groundbait, Insects, None, Plankton (+24 more)

### Community 68 - "Props/manifest.json"
Cohesion: 0.11
Nodes (18): BottomBranch1, size_m, triangles, BottomBranch2, size_m, triangles, BottomBranch3, size_m (+10 more)

### Community 69 - "LakeFish: FFishNetSmoothing"
Cohesion: 0.11
Nodes (17): FFishNetSmoothing, bReady, bRestarted, LastReceive, LastReceiveReal, Location, NetLocation, NetRotation (+9 more)

### Community 70 - "FLakeTackle"
Cohesion: 0.22
Nodes (6): Проверено 12 ноября 2026 — ловля: прицельный заброс, борьба с рыбой, снасть, FLakeTackle, HookSafe, LineBreak, RodBreak, RodSpring

### Community 71 - "Журнал проверок «Тихого озера»"
Cohesion: 0.02
Nodes (107): Журнал проверок «Тихого озера», Проверено 12 ноября 2026 — рыба у поверхности, слабина, поломка удилища, рыба в руке, Проверено 13 ноября 2026 — заброс маятником по удержанию ЛКМ, Проверено 14 ноября 2026 — вываживание и подъём рыбы по физике, Проверено 14 ноября 2026 — гибкий скелет рыбы на крючке, Проверено 14 ноября 2026 — отдельный прототип плавания окуня, Проверено 14 ноября 2026 — прототип плавания окуня: вода вместо условных коэффициентов, Проверено 14 ноября 2026 — рыба доходит до руки (+99 more)

### Community 73 - "FLakeWeatherState"
Cohesion: 0.14
Nodes (12): ALakeWeather::Current(), ALakeWeather::Hours(), ALakeWeather::MarkChange(), ALakeWeather::Shock(), ALakeWeather::StableHours(), FLakeWeatherState, Cloud, Fog (+4 more)

### Community 75 - "GenerateVillageModels.py"
Cohesion: 0.16
Nodes (9): boat(), half_beam(), section(), Builder, fence(), izba(), main(), mix() (+1 more)

### Community 77 - "ALakeBirds"
Cohesion: 0.20
Nodes (5): ALakeBirds, bReady, Centres, Mesh, ALakeBirds::BeginPlay()

### Community 79 - "LakeWeather: SetWeather"
Cohesion: 0.14
Nodes (7): ALakeWeather::BeginPlay(), FCloudSky, Drift, FrontDir, FrontKm, FrontWidthKm, Phase

### Community 81 - "GenerateLakeWeeds.py"
Cohesion: 0.26
Nodes (12): Builder, chara(), elodea(), horizontal(), hornwort(), jitter(), lake_grass(), leaf() (+4 more)

### Community 83 - "FisherAnim.h"
Cohesion: 0.13
Nodes (12): FFisherPoseInput, AimPitch, Left, Right, Speed, FHandGrip, Alpha, Axis (+4 more)

### Community 84 - "LakeFishTools.cpp"
Cohesion: 0.19
Nodes (5): FillAndSmooth(), Percentile(), ULakeFishTools, ULakeFishTools::MarkFishFins(), UStaticMesh

### Community 85 - "LakeGame: IsCaseWindowOpen"
Cohesion: 0.13
Nodes (6): ALakeCharacter::Cancel(), ALakeCharacter::Fish(), ALakeCharacter::Release(), ALakeCharacter::CaseKey(), ALakeCharacter::WheelDown(), ALakeCharacter::WheelUp()

### Community 86 - "README: FFishSpeciesInfo species passport JSON"
Cohesion: 0.14
Nodes (15): Live Fish species passports README, Example passport: bream.json, bite: FFishBiteStyle / FFishBiteMove float motions, diet: FFishDiet (plankton, insects, benthos, plants, fry, fish, groundbait), feeding: FFishFeeding (predator, wariness, camouflage, dominance), fight: FFishFightStyle hooked fight profile, gait: FFishGait swimming style, FFishSpeciesInfo species passport JSON (+7 more)

### Community 87 - "LakeFish: FFishMood"
Cohesion: 0.13
Nodes (15): FFishMood, Dawn, Day, Dusk, Fog, Front, HeavyRain, LightRain (+7 more)

### Community 89 - "UFisherAnimInstance"
Cohesion: 0.15
Nodes (6): UFisherAnimInstance, IdleSequence, JogSequence, PoseInput, WalkSequence, ALakeCharacter::ALakeCharacter()

### Community 90 - "README: FLakeSwimmer physical fish body"
Cohesion: 0.09
Nodes (24): Aimed/automatic cast (removed), ALakeRod physical rod (blank chain, BendDamp), Tu & Terzopoulos, Artificial Fishes (1994), QuietLake.Fishing automation tests, FFishSpine six-point flexible body (removed), Species fight profiles (passport fight), Fin marking (ULakeFishTools::MarkFishFins), Seven-segment buoyancy / immersion model (+16 more)

### Community 91 - "README: Fish species passports (Content/LiveFish/Species/*.json"
Cohesion: 0.20
Nodes (14): Bite as per-step fish decision (NextBiteStep), FFishAtBait (bite state, AtBait), Fish learning and spot pressure (passport learning), Fish species passports (Content/LiveFish/Species/*.json), Staged lake stocking (1100 fish, stock fields), FOOD-001 false test failure (BUGS.md), Groundbait balls (G key, LakeFood::Scent), Mouth-hook contact and strike impulse (mouthPoint, mouthRadius) (+6 more)

### Community 92 - "LakeBiomes: EBiome"
Cohesion: 0.14
Nodes (14): EBiome, Alder, BiomeCount, Birch, Cattail, Edge, Meadow, Mixed (+6 more)

### Community 93 - ".Get"
Cohesion: 0.17
Nodes (3): ALakeFish::Leader(), FLakeLearningTest::RunTest(), ALakeCharacter::ServerThrowGroundbait_Implementation()

### Community 94 - "Реструктуризация документации QuietLake — дизайн"
Cohesion: 0.10
Nodes (18): Global Constraints, Review Focus, Task 1: Перенос журнала проверок в `docs/CHECKS.md`, Task 2: README — короткое руководство, Task 3: WORLD — экосистема и перенос уникальных фактов, Task 4: CLAUDE.md — только операции, Task 5: `Tools/FishTraining/README.md`, Task 6: Финальная проверка документации (+10 more)

### Community 95 - "Изоляция и разбиение тестов — дизайн"
Cohesion: 0.12
Nodes (15): Global Constraints, Review Focus, Task 1: `LakeTestCommon.h` и детерминированный seed, Task 2: Разбиение на четыре файла, Task 3: Документация и два прогона, Изоляция и разбиение тестов — план реализации, Зачем, Изоляция и разбиение тестов — дизайн (+7 more)

### Community 97 - "CLAUDE: QuietLake.Fishing automation tests (LakeFishingTest.cpp"
Cohesion: 0.14
Nodes (10): FOOD-001: crucian does not move to richer food patch in test, Test seed from GetUniqueID() order dependence, QuietLake.Fishing automation tests (LakeFishingTest.cpp), QuietLake (Тихое озеро) memo for Claude, BanksAndDepth order-dependent failure (no fixed seed), Main menu (LakeMenu, no widget blueprints), Тихое озеро (QuietLake) prototype README, Free fish swimming (ALakeFish::Move, FFishGait, arcs) (+2 more)

### Community 98 - "WORLD: LakeMap single source of lake layout"
Cohesion: 0.21
Nodes (11): BuildLakeBiomes.py Biome Core vegetation bake, BuildLakeLevel.py level pipeline (Landscape + Water, RebuildLandWithoutBrush, bake), Biome Core vegetation (BiomeAt, LakeVegetation HISM), Design lake bottom without Water brush, underwater weeds, Procedural Vegetation Editor plants (SM_PV_*, custom bark), Baked ground heights LakeGround.bin (LakeMap::Ground), Lake layout 'Деревня над плёсом' (plyos, bays, 17 fishing spots), LakeMap single source of lake layout (+3 more)

### Community 99 - "LakeLife: FMotionStats"
Cohesion: 0.15
Nodes (12): FMotionStats, MaxTurn, MaxTurnAccel, Order, Samples, SchoolSamples, Spacing, Speed (+4 more)

### Community 100 - "LakeRod: FVector"
Cohesion: 0.18
Nodes (5): FLineSim, LastA, LastB, P, Prev

### Community 101 - "package.json"
Cohesion: 0.15
Nodes (12): patch, description, dsh, bundle, exports, ./icon, ./locale/*.json, files (+4 more)

### Community 102 - "Meshes/manifest.json"
Cohesion: 0.15
Nodes (12): Pebble_Asymmetric, size_m, triangles, Pebble_FlatOval, size_m, triangles, Pebble_Round, size_m (+4 more)

### Community 103 - "Единый сценарий сборки мира — дизайн"
Cohesion: 0.12
Nodes (15): Global Constraints, Review Focus, Task 1: `Tools/WaterAlignment.py`, Task 2: `Tools/WorldBuild.ps1`, Task 3: Документация, Единый сценарий сборки мира — план реализации, Единый сценарий сборки мира — дизайн, Зачем (+7 more)

### Community 104 - "CLAUDE: Fight and landing on fixed-length line (UpdateRodHands, LineSpring, UpdateLiftedFish"
Cohesion: 0.20
Nodes (11): Fight summary: LoadOnFish, LineSpring, UpdateRodHands, FLakeTackle weakest link, -FishingBench scripted fishing stand (BENCH log), EFishingState cycle Idle-Waiting-Bite-Fight-Landing, Preview scenario flags (-LakePreview, -BitePreview, -WavePreview, ...), PreviewScene.ps1 targeted view, Heavy fish: lift and tackle strength, HeavyLanding.HeldLift and PhysicalLift tests, Rod and line strength limits (2200/3000/4500 gf rods, 2600 gf line) (+3 more)

### Community 105 - "WORLD: Fish species passports (Content/LiveFish/Species/*.json"
Cohesion: 0.14
Nodes (16): Meshy fish three-LOD pipeline (PrepareMeshyLODs, ImportMeshyLODs), Species bite patterns (NextBiteStep) and self-hooking, Controls (LMB swing/lift, RMB strike, G, R, B, F, F3), Natural pond food (LakeFood, FLakeFoodField), Fish learning and spot pressure, Groundbait balls (G key), Live Fish pond life (LakeLife), Missing realism: seasons, growth, birds, sounds, bottom (+8 more)

### Community 106 - "QuietLake.Build: QuietLake"
Cohesion: 0.14
Nodes (6): Проверено 2 ноября 2026 — луна и звёзды, Проверено 31 октября 2026 — исправление теста кормления FOOD-001, Проверено 5 ноября 2026 — чехол для удочек и три снасти, QuietLake, QuietLakeTarget, QuietLakeEditorTarget

### Community 107 - "README: Lake «Деревня над плёсом» layout (LakeMap, 17 spots"
Cohesion: 0.24
Nodes (12): Biome Core vegetation baked to LakeVegetation (BuildLakeBiomes.py), Lake bottom relief and life (GSwells, noise, snags, pebbles), Baked heights Content/Maps/LakeGround.bin, Lake «Деревня над плёсом» layout (LakeMap, 17 spots), Landscape + engine Water level (BuildLakeLevel.py, /Game/Maps/Lake), Minimap and full map M (BuildMapTexture), Targeted scene preview (Tools/PreviewScene.ps1 -View), ULakeLevelLibrary::RebuildLandWithoutBrush (+4 more)

### Community 108 - "FFisherAnimProxy"
Cohesion: 0.17
Nodes (10): FFisherAnimProxy, Idle, IdleTime, Input, Jog, JogTime, Left, Right (+2 more)

### Community 109 - "LakeFishFight: SurfaceAt"
Cohesion: 0.29
Nodes (3): FFishImmersion, BuoyantMoment, Fraction

### Community 110 - "FBallInFlight"
Cohesion: 0.33
Nodes (6): FBallInFlight, bLanded, BottomAt, LandAt, Target, With

### Community 111 - "LakeLife: FFryShoal"
Cohesion: 0.17
Nodes (11): FFryShoal, Alert, AttackedAt, Count, Location, NextLook, NextWander, Panic (+3 more)

### Community 112 - "LakeLife: FSpotWatch"
Cohesion: 0.29
Nodes (6): FSpotWatch, Feeding, Fish, Nearest, Occupied, Samples

### Community 114 - "WORLD: Physical pole rod, line, float and rig (LakeRod, XPBD"
Cohesion: 0.25
Nodes (8): Village water material scripts (CreateVillageWater, TuneVillageWater, ApplyWaterMaterials, CheckVillageWater), Village lake water implementation plan (15 Nov 2026), M_LakeSurface Single Layer Water (fallback procedural world), Wind waves on Water (ULakeWaves, ULakeWaveGenerator Gerstner, SurfaceAt), Live ripples LakeRipples (FLakeRippleSim wave equation), Physical pole rod, line, float and rig (LakeRod, XPBD), Rig retrieve by raising the rod, Village water materials M_VillageWater / MI_VillageLake

### Community 115 - "FisherAnim: FCsGrip"
Cohesion: 0.18
Nodes (7): FCsGrip, Alpha, Axis, Down, Pinch, Point, Pole

### Community 116 - "LakeFish: AllSpecies"
Cohesion: 0.27
Nodes (6): AllSpecies(), CheckFields(), LakeFish::Info(), LakeFish::ReadSpecies(), LakeFish::SpeciesProblems(), LoadSpecies()

### Community 117 - "LakeWeather: FPreset"
Cohesion: 0.18
Nodes (9): FPreset, bFoggy, bRainy, Cloud, Fog, Name, Rain, Weight (+1 more)

### Community 118 - "LakeLife.h"
Cohesion: 0.22
Nodes (9): ELakeSign, Bubbles, Count, Gulp, Jump, Rise, Scatter, Splash (+1 more)

### Community 119 - "WorldBuild.ps1"
Cohesion: 0.28
Nodes (13): Assert-Markers(), Invoke-AlignmentStep(), Invoke-BiomesStep(), Invoke-BuildStep(), Invoke-Commandlet(), Invoke-EditorScript(), Invoke-LevelStep(), Invoke-Step() (+5 more)

### Community 120 - "LakeFish: FFishDiet"
Cohesion: 0.22
Nodes (9): FFishDiet, Benthos, Fish, Fry, Groundbait, Insects, Plankton, Plants (+1 more)

### Community 121 - "LakeFish: FFishGait"
Cohesion: 0.18
Nodes (11): FFishGait, HoverTurn, Kick, KickPeriod, Response, Spacing, TurnAccel, TurnRadius (+3 more)

### Community 122 - "LakeFish: FFishHabitat"
Cohesion: 0.18
Nodes (11): FFishHabitat, bAmbush, Cover, Deep, DropOff, MaxDepthM, MinDepthM, Open (+3 more)

### Community 123 - "LakeLife: FPreyWatch"
Cohesion: 0.18
Nodes (11): FPreyWatch, Mates, MatesAfraid, Samples, Seen, SeenWithin150, Spacing, SpacingAfraid (+3 more)

### Community 125 - "LakeWeather: FStrike"
Cohesion: 0.18
Nodes (10): FStrike, DistanceKm, Seed, Time, Yaw, FThunder, At, Kind (+2 more)

### Community 126 - "CreateTrackMaterials.py"
Cohesion: 0.44
Nodes (7): build(), build_garden(), build_street(), connect(), custom(), node(), sampler_for()

### Community 127 - "LakeLife: FJump"
Cohesion: 0.20
Nodes (10): FJump, bLanded, Dir, Duration, FishLength, From, Height, Length (+2 more)

### Community 128 - "LakeLife: FShownStats"
Cohesion: 0.20
Nodes (10): FShownStats, Accel, BurstAccel, BurstSamples, BySpecies, JerkyBySpecies, MaxAccel, MaxTurn (+2 more)

### Community 129 - "ImportTackle.py"
Cohesion: 0.44
Nodes (8): build_base_materials(), custom(), build_cloth_material(), build_ghost_material(), connect(), fresh(), node(), prop()

### Community 130 - "ImportTexturedFish.py"
Cohesion: 0.29
Nodes (7): connect(), custom(), import_texture(), node(), prim_data(), texture_file(), texture_node()

### Community 131 - "ImportVillageAssets.py"
Cohesion: 0.36
Nodes (8): import_asset(), import_mesh(), import_surface_texture(), is_building(), main(), make_material(), refresh_lods(), refresh_textures()

### Community 132 - "Time of day and weather (LakeWeather, 48-min day)"
Cohesion: 0.11
Nodes (20): FFishNetSmoothing client smoothing, Bite activity by time/temp/pressure (FFishMood, Activity), bNetBurst immediate update for fish bursts, Smooth fish swimming (arcs, gait, schools), Lightning and thunder (emissive clouds), Network test (Tools/TestNetwork.ps1), Night exposure and skylight (own PostProcessVolume), Night sky material (M_NightSky, CreateNightSky.py) (+12 more)

### Community 133 - "LakeSwimLab.cpp"
Cohesion: 0.15
Nodes (3): ALakeSwimLabMode, ALakeSwimLab::StartFish(), ALakeSwimLabMode::BeginPlay()

### Community 134 - "LakeRod: FCastTuning"
Cohesion: 0.22
Nodes (8): ALakeRod::CastTuning(), FCastTuning, Follow, LayAfter, LayTime, Raise, RaiseTime, Start

### Community 135 - "LakeLife: FLakeSign"
Cohesion: 0.22
Nodes (8): FLakeSign, bQuiet, Kind, Location, Size, Species, WeightKg, Yaw

### Community 136 - "LakeLife: FStats"
Cohesion: 0.22
Nodes (9): FStats, Eaten, FryAttacks, FryEaten, FryFlights, Merges, PikeStrikes, Signs (+1 more)

### Community 137 - "CreateTerrainMaterial.py"
Cohesion: 0.53
Nodes (7): apply_lawn_colour(), build(), connect(), custom(), node(), sampler_for(), with_lawn_colour()

### Community 138 - "GenerateFisherClothes: side_of"
Cohesion: 0.28
Nodes (7): arm_param(), bone(), cuff(), in_hands(), in_jacket(), neck_gap(), side_of()

### Community 139 - "LakeVillage: actor"
Cohesion: 0.33
Nodes (3): Проверено 9 ноября 2026 — деревня на холме над плёсом, ALakeVillage, ALakeVillage::BeginPlay()

### Community 140 - "LakeBench: FBenchCase"
Cohesion: 0.25
Nodes (8): FBenchCase, bCastOnly, bEases, bSlackBreak, Hold, Rod, Species, Weight

### Community 141 - "LakeFish: EState"
Cohesion: 0.25
Nodes (8): EState, Flee, Holding, Hooked, Investigate, Nibble, Roam, TestState()

### Community 142 - "LakeFish: FFishGroupSize"
Cohesion: 0.25
Nodes (8): FFishGroupSize, Apart, DeeperM, Drift, Max, Min, UpTo, LakeFish::GroupFor()

### Community 143 - "LakeMap: FSpotSeed"
Cohesion: 0.25
Nodes (7): FSpotSeed, bBoards, bLilies, HalfWidth, Name, X, Y

### Community 144 - "T_Sign_Village: Horizontally Mirrored Sign Lettering"
Cohesion: 0.50
Nodes (8): Fish Sign Texture (РЫБА), Fishing Shop Sign Texture (РЫБОЛОВНЫЙ МАГАЗИН), Fish Market Sign Texture (РЫБНЫЙ РЫНОК), Store Sign Texture (ЛАВКА), Tackle Sign Texture (СНАСТИ), Horizontally Mirrored Sign Lettering, Village Painted Sign Style (beige board, dark brown frame, bold dark sans lettering), Village Name Sign Texture (ДЕРЕВНЯ ЗАВОДЬ)

### Community 145 - "LakeGame.h"
Cohesion: 0.12
Nodes (5): ALakeFish, IsNatural(), ECasePlace, Back, Ground

### Community 146 - "fish-landing-fix: Hooked fish as physical body (FLakeSwimmer, MoveHooked, Drawn"
Cohesion: 0.43
Nodes (5): Fish landing fix, 15 Nov 2026, DrawnHead and SurfaceRest regression tests, Hooked fish as physical body (FLakeSwimmer, MoveHooked, Drawn), Tired fish surface rest (85 deg roll, 8% buoyancy, hysteresis), Physical swimming stand SwimLab (FLakeSwimmer)

### Community 147 - ".Get"
Cohesion: 0.27
Nodes (6): ALakeEnvironment::BeginPlay(), ALakeCharacter::ServerDevTime_Implementation(), ALakeCharacter::ServerDevWeather_Implementation(), ALakeLife::RunPreview(), ALakeLife::RunWaterPreview(), ALakeVillage::RunPreview()

### Community 148 - "LakeMap: FZones"
Cohesion: 0.29
Nodes (7): FZones, Cover, Deep, DropOff, Open, ReedEdge, Shallows

### Community 150 - "AddFishSpine.py"
Cohesion: 0.38
Nodes (4): local_position(), node(), prim_data(), wave_part()

### Community 151 - "CreateLifeAssets.py"
Cohesion: 0.43
Nodes (5): common_inputs(), custom(), finish(), new_material(), node()

### Community 152 - "T_CloudShape - cloud base shape 3D noise slices"
Cohesion: 0.33
Nodes (7): T_CloudErosion - cloud erosion 3D noise slices, T_CloudShape - cloud base shape 3D noise slices, Volumetric cloud noise (shape + erosion), T_Fisher_Canvas_N - plain-weave canvas normal map, Fisher clothing fabric textures, T_Fisher_Grunge - cloth dirt/wear mask, T_Fisher_Knit_N - knitted stitch normal map

### Community 153 - "GenerateFisherClothes: boot_rings"
Cohesion: 0.29
Nodes (3): adopt(), boot_rings(), build_boot()

### Community 156 - "LakeLife: FSwarmView"
Cohesion: 0.33
Nodes (6): FSwarmView, Heading, Location, NextDimple, Offsets, Seen

### Community 157 - "LakeMap: FBluff"
Cohesion: 0.33
Nodes (6): FBluff, bCliff, Height, Reach, X, Y

### Community 158 - "LakeMap::ZonesAt"
Cohesion: 0.18
Nodes (12): CoverObjects(), FCover, A, B, FLevel, Depth, Flat, Shape (+4 more)

### Community 159 - "Вываживание как в жизни: руки, рывок и подвод к берегу"
Cohesion: 0.20
Nodes (9): Анти-цели, Вываживание как в жизни: руки, рывок и подвод к берегу, Зачем, Не цели, Оставлено исполнителю, Проверка, Решения, Способы (рассмотрены) (+1 more)

### Community 160 - "CreateWoodMaterials.py"
Cohesion: 0.40
Nodes (3): custom(), fresh(), node()

### Community 161 - "GenerateFisherClothes: garment_uv"
Cohesion: 0.33
Nodes (4): axis_radial(), garment_uv(), in_sleeve(), loosen()

### Community 162 - "GenerateFisherClothes: collar"
Cohesion: 0.33
Nodes (4): collar(), extrude_border(), skirt(), move()

### Community 163 - "ImportFish.py"
Cohesion: 0.53
Nodes (4): connect(), custom(), node(), prim_data()

### Community 164 - "ImportTrees.py"
Cohesion: 0.47
Nodes (3): import_texture(), leaf_material(), node()

### Community 165 - "LakeBiomes: FBiomeInfo"
Cohesion: 0.40
Nodes (3): FBiomeInfo, Color, Name

### Community 166 - "BiomeOf"
Cohesion: 0.47
Nodes (6): BiomeOf(), Clearing(), Noise(), S(), SegmentDistance(), VillageLawnCover()

### Community 167 - "LakeFishFight: EFightPhase"
Cohesion: 0.40
Nodes (5): EFightPhase, Burst, Gap, Pause, Pull

### Community 168 - "FGroundGrid"
Cohesion: 0.25
Nodes (6): FGroundGrid, bBaked, H, Min, NX, NY

### Community 170 - "GenerateLakeSounds.py"
Cohesion: 0.47
Nodes (6): brook(), cuckoo(), frogs(), lowpass(), save(), wrap_add()

### Community 171 - "LakeMap: FBank"
Cohesion: 0.40
Nodes (5): FBank, bCliff, Bluff, Flat, Step

### Community 172 - "LakeMap: FStep"
Cohesion: 0.40
Nodes (5): FStep, Height, Reach, X, Y

### Community 173 - "LakeRipples: FQueued"
Cohesion: 0.40
Nodes (5): FQueued, Amount, At, Radius, Time

### Community 174 - "LICENSE: Lake nature sounds (radio aporee, Public Domain Mark 1.0"
Cohesion: 0.40
Nodes (4): Lake bed textures (CC0, Poly Haven), WireBedTextures.py (sand shallows, mud deeper, caustics), Lake nature sounds (radio aporee, Public Domain Mark 1.0), GenerateLifeSounds.py generated fish sounds

### Community 175 - "Review Focus"
Cohesion: 0.25
Nodes (7): Global Constraints, Review Focus, Task 1: Запас рывка рук, Task 2: Подвод к мели — подсказка и стенд, Task 3: Физический тест подъёма и подвода, Task 4: Проверка и документы, Рывок и подвод к берегу — план реализации

### Community 176 - "FBallView"
Cohesion: 0.33
Nodes (5): FBallView, Flight, From, Start, To

### Community 177 - "LakeGame: EPlacing"
Cohesion: 0.50
Nodes (4): EPlacing, Case, None, Rod

### Community 178 - "FStockPlace"
Cohesion: 0.25
Nodes (6): FPressurePlace, Amount, Location, FStockPlace, P, Score

### Community 179 - "LakeMap: FDescent"
Cohesion: 0.50
Nodes (4): FDescent, Width, X, Y

### Community 180 - "FStroke"
Cohesion: 0.33
Nodes (6): FStroke, HeadSweep, HeadYaw, Speed, Stride, TailSweep

### Community 181 - "Local bait discovery and distributed feeding implementation plan"
Cohesion: 0.40
Nodes (4): Execution record, Local bait discovery and distributed feeding implementation plan, Review focus, Tasks

### Community 183 - "GenerateFisherClothes: drape"
Cohesion: 0.67
Nodes (3): centre(), drape(), polar()

### Community 186 - "FFishLearning"
Cohesion: 0.50
Nodes (4): FFishLearning, ForgetHours, Fright, SchoolShare

### Community 189 - "T_Birch_Bark_C: Tree bark atlas layout (trunk / branch / twig bands"
Cohesion: 0.67
Nodes (3): T_Alder_Bark_C - alder bark color atlas, T_Birch_Bark_C - birch bark color atlas, Tree bark atlas layout (trunk / branch / twig bands)

### Community 196 - "Оглавление"
Cohesion: 0.67
Nodes (3): Ноябрь 2026, Оглавление, Октябрь 2026

## Ambiguous Edges - Review These
- `Horizontally Mirrored Sign Lettering` → `Fish Sign Texture (РЫБА)`  [AMBIGUOUS]
  Tools/GeneratedSigns/T_Sign_Fish.png · relation: conceptually_related_to
- `Horizontally Mirrored Sign Lettering` → `Fishing Shop Sign Texture (РЫБОЛОВНЫЙ МАГАЗИН)`  [AMBIGUOUS]
  Tools/GeneratedSigns/T_Sign_FishingShop.png · relation: conceptually_related_to
- `Horizontally Mirrored Sign Lettering` → `Fish Market Sign Texture (РЫБНЫЙ РЫНОК)`  [AMBIGUOUS]
  Tools/GeneratedSigns/T_Sign_Market.png · relation: conceptually_related_to
- `Horizontally Mirrored Sign Lettering` → `Store Sign Texture (ЛАВКА)`  [AMBIGUOUS]
  Tools/GeneratedSigns/T_Sign_Store.png · relation: conceptually_related_to
- `Horizontally Mirrored Sign Lettering` → `Tackle Sign Texture (СНАСТИ)`  [AMBIGUOUS]
  Tools/GeneratedSigns/T_Sign_Tackle.png · relation: conceptually_related_to
- `Horizontally Mirrored Sign Lettering` → `Village Name Sign Texture (ДЕРЕВНЯ ЗАВОДЬ)`  [AMBIGUOUS]
  Tools/GeneratedSigns/T_Sign_Village.png · relation: conceptually_related_to

## Knowledge Gaps
- **1445 isolated node(s):** `Point`, `Axis`, `Down`, `Pole`, `Alpha` (+1440 more)
  These have ≤1 connection - possible missing edges or undocumented components. (Counts symbols only; 2305 node(s) total have ≤1 connection when file, concept and rationale nodes are included.)
- **46 thin communities (<3 nodes) omitted from report** — run `graphify query` to explore isolated nodes.

## Suggested Questions
_Questions this graph is uniquely positioned to answer:_

- **Why does `Журнал проверок «Тихого озера»` connect `Журнал проверок «Тихого озера»` to `.StowRodsAtStart`, `CLAUDE: QuietLake.Fishing automation tests (LakeFishingTest.cpp`, `Биомы BuildLakeBiomes`, `Оглавление`, `Рыба: настройка и виды`, `FLakeTackle`, `Сборка уровня ULakeLevelLibrary`, `Поклёвка FFishAtBait`, `.Escape`, `QuietLake.Build: QuietLake`, `Волны от ветра`, `LakeVillage: actor`, `Проверено 9 ноября 2026 — дно озера: рельеф и подводная жизнь`, `Рябь ALakeRipples`, `Проверено 8 ноября 2026 — F12 сохраняет скриншот`, `Проверено 8 ноября 2026 — свободная камера для осмотра карты (только разработка)`, `LakeLife.cpp`, `.BottomZ`?**
  _High betweenness centrality (0.287) - this node is a cross-community bridge._
- **Are the 22 inferred relationships involving `ALakeCharacter` (e.g. with `.ChooseFightTarget()` and `.ChooseEscapeTarget()`) actually correct?**
  _`ALakeCharacter` has 22 INFERRED edges - model-reasoned connections that need verification._
- **What connects `Point`, `Axis`, `Down` to the rest of the system?**
  _1445 weakly-connected nodes found - possible documentation gaps or missing edges._
- **Should `Рыбак: ALakeCharacter` be split into smaller, more focused modules?**
  _Cohesion score 0.010015201645354556 - nodes in this community are weakly interconnected._
- **Why does `Проверено 8 ноября 2026 — деревья не «штампованные»` connect `Биомы BuildLakeBiomes` to `Журнал проверок «Тихого озера»`?**
  _High betweenness centrality (0.199) - this node is a cross-community bridge._

### Low-confidence Hints
_AMBIGUOUS edges — the extractor was unsure. Verify before acting on these._

- **What is the exact relationship between `Horizontally Mirrored Sign Lettering` and `Fish Sign Texture (РЫБА)`?**
  _Edge tagged AMBIGUOUS (relation: conceptually_related_to) - confidence is low._
- **What is the exact relationship between `Horizontally Mirrored Sign Lettering` and `Fishing Shop Sign Texture (РЫБОЛОВНЫЙ МАГАЗИН)`?**
  _Edge tagged AMBIGUOUS (relation: conceptually_related_to) - confidence is low._