# Graph Report - Fish  (2026-12-07)

## Corpus Check
- 203 files · ~337,789 words
- Verdict: corpus is large enough that graph structure adds value.
- Unclassified: 630 file(s) not represented in the graph (top: .uasset 506, .fbx 113, .ini 4)
- WARNING: 630 of 868 files seen (73%) have no supported extractor and are missing from this graph entirely. It may look complete while representing only part of the codebase.

## Summary
- 4526 nodes · 8532 edges · 245 communities (186 shown, 59 thin omitted)
- Extraction: 87% EXTRACTED · 13% INFERRED · 0% AMBIGUOUS · INFERRED: 1096 edges (avg confidence: 0.86)
- Token cost: 977,674 input · 11,000 output

## Graph Freshness
- Built from commit: `836ed922`
- Run `git rev-parse HEAD` and compare to check if the graph is stale.
- Run `graphify update .` after code changes (no API cost).

## Community Hubs (Navigation)
- Рыбак: ALakeCharacter
- Live Fish: ALakeLife
- Рыба ALakeFish
- Удочка ALakeRod (вид)
- LakeFish.cpp
- SpawnFish
- Погода ALakeWeather
- ULakeLevelLibrary
- LakeGame.cpp
- Генерация текстур (Blender)
- Три удочки и чехол (сервер)
- ULakeWaves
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
- os
- LakeMap.h
- FLakePondLifeTest::RunTest
- Разметка карты LakeMap.h
- Состояние боя FLakeFishFight
- Сетка ряби FLakeRippleSim
- runpy
- .Tick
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
- SpotList
- Деревня: участки и мостки
- Стиль боя вида
- FishLook.py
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
- FPlace
- FVector2D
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
- FLakeBaitFoundTest::RunTest
- Реструктуризация документации QuietLake — дизайн
- Изоляция и разбиение тестов — дизайн
- ALakeGameMode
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
- LakeWaves.cpp
- FFryShoal
- EBait
- LakeRipples: Tick
- WORLD: Physical pole rod, line, float and rig (LakeRod, XPBD
- FisherAnim: FCsGrip
- LakeFish: AllSpecies
- LakeWeather: FPreset
- .StockPond
- WorldBuild.ps1
- LakeFish: FFishDiet
- LakeFish: FFishGait
- LakeFish: FFishHabitat
- LakeLife: FPreyWatch
- LakeMenu: Label
- LakeWeather: FStrike
- CreateTrackMaterials.py
- FJump
- LakeLife: FShownStats
- ImportTackle.py
- ImportTexturedFish.py
- ImportVillageAssets.py
- Time of day and weather (LakeWeather, 48-min day)
- ALakeCampfire
- LakeRod: FCastTuning
- FLakeBottomGroup
- FStats
- CreateTerrainMaterial.py
- GenerateFisherClothes: side_of
- LakeVillage: actor
- LakeBench: FBenchCase
- LakeFish: EState
- LakeFish: FFishGroupSize
- LakeMap: FSpotSeed
- T_Sign_Village: Horizontally Mirrored Sign Lettering
- coreminimal
- fish-landing-fix: Hooked fish as physical body (FLakeSwimmer, MoveHooked, Drawn
- LakeMap: FZones
- AddFishSpine.py
- CreateLifeAssets.py
- T_CloudShape - cloud base shape 3D noise slices
- GenerateFisherClothes: boot_rings
- .OnRigLanded
- Дно озера как у настоящего озера
- ALakeCharacter::RunPreviews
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
- RefineLakeOutline.py
- .CreateLandscape
- LakeMap: FBank
- LakeMap: FStep
- LakeRipples: FQueued
- LICENSE: Lake nature sounds (radio aporee, Public Domain Mark 1.0
- Review Focus
- Review Focus
- LakeGame: EPlacing
- .Get
- LakeMap: FDescent
- FStroke
- Local bait discovery and distributed feeding implementation plan
- GenerateFisherClothes: drape
- TuneVillageWater.py
- ALakeEnvironment::GroundHeight
- FFishLearning
- ALakeWindTest
- LakeBiomes.h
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
- .SpawnLake
- FSpan
- FValley
- ApplyTreeWind.py
- ExportWindTrees.py
- LakeWaves.h
- EFishingState
- CreateWeatherAssets.py
- FLilyBed
- ApplyHardwareRayTracing
- .ShowPage
- CreateCloudMaterial.py
- CreateWorldAssets.py
- ImportPebbles.py
- FBedPatch
- FFlat
- FHole
- Масштаб деревенских домов
- Проверено 8 ноября 2026 — деревья не «штампованные»

## God Nodes (most connected - your core abstractions)
1. `ALakeCharacter` - 427 edges
2. `ALakeFish` - 297 edges
3. `ALakeLife` - 183 edges
4. `ALakeWeather` - 142 edges
5. `Журнал проверок «Тихого озера»` - 140 edges
6. `ALakeRod` - 114 edges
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
- `Проверено 9 ноября 2026 — деревня на холме над плёсом` --references--> `ALakeEnvironment`  [INFERRED]
  docs/CHECKS.md → Source/QuietLake/LakeGame.h
- `Проверено 9 ноября 2026 — дно озера: рельеф и подводная жизнь` --references--> `GroundExact()`  [INFERRED]
  docs/CHECKS.md → Source/QuietLake/LakeMap.cpp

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

## Communities (245 total, 59 thin omitted)

### Community 0 - "Рыбак: ALakeCharacter"
Cohesion: 0.01
Nodes (174): ALakeCharacter, AimCampfire, AimChoice, AimOptions, AimRod, ArmGiveForce, ArmGiveShown, ArmReach (+166 more)

### Community 1 - "Live Fish: ALakeLife"
Cohesion: 0.03
Nodes (59): ALakeLife, AllFish, Attenuation, BallMeshes, BallsInFlight, BallViews, bStockLogged, BubbleSound (+51 more)

### Community 2 - "Рыба ALakeFish"
Cohesion: 0.02
Nodes (109): ALakeFish, Agility, AtBait, AvoidFrom, AvoidStrength, AvoidUntil, BaitShy, BankHits (+101 more)

### Community 3 - "Удочка ALakeRod (вид)"
Cohesion: 0.02
Nodes (72): ALakeRod, Baits, bBobberInWater, bCatchLaunched, BendDamp, bInitialised, BiteAnchor, BiteDipStart (+64 more)

### Community 4 - "LakeFish.cpp"
Cohesion: 0.06
Nodes (20): Проверено 29 октября 2026 (нестабильный сетевой тест плавности рыб), ALakeFish::AtSurfaceMoment(), ALakeFish::ChooseLie(), ALakeFish::Clout(), ALakeFish::ContactRadius(), ALakeFish::DropBait(), ALakeFish::Leader(), ALakeFish::LookForPrey() (+12 more)

### Community 5 - "SpawnFish"
Cohesion: 0.10
Nodes (16): Проверено 25 ноября 2026 — изоляция и разбиение тестов, FLakeBaitTheftTest::RunTest(), FLakeCastingTest::RunTest(), FLakeContactPhysicsTest::RunTest(), FLakeFeedingSpaceTest::RunTest(), FLakeFishingTest::RunTest(), FLakeLocalBaitTest::RunTest(), FLakeRodCaseTest::RunTest() (+8 more)

### Community 6 - "Погода ALakeWeather"
Cohesion: 0.03
Nodes (67): ALakeWeather, Atmosphere, bBound, BlendSeconds, BlendStart, bLoggedClock, bMeasureFrames, bOwnClouds (+59 more)

### Community 7 - "ULakeLevelLibrary"
Cohesion: 0.11
Nodes (10): Проверено 15 ноября 2026 — круги ряби на Water, ULakeLevelLibrary::BakeGround(), ULakeLevelLibrary::ConnectStreamMouths(), ULakeLevelLibrary::UpdateLandscape(), ULakeLevelLibrary::WaterAlignmentLog(), EditorWorld(), ExtendStreamIntoLake(), FindLakeSpline() (+2 more)

### Community 8 - "LakeGame.cpp"
Cohesion: 0.04
Nodes (26): Проверено 26 ноября 2026 — выход рыбы из воды без «пробки», FLakeRodControlTest::RunTest(), ALakeCharacter::ServerThrowGroundbait_Implementation(), ALakeCharacter::CancelReleased(), ALakeCharacter::CastRestElevation(), ALakeCharacter::CreateFisherOutfit(), ALakeCharacter::FlyBoostPressed(), ALakeCharacter::FlyBoostReleased() (+18 more)

### Community 9 - "Генерация текстур (Blender)"
Cohesion: 0.06
Nodes (29): fbm_perlin(), fbm_worley(), grid(), normalise(), perlin(), remap(), save(), worley() (+21 more)

### Community 10 - "Три удочки и чехол (сервер)"
Cohesion: 0.06
Nodes (28): ALakeCharacter::AimGround(), ALakeCharacter::CanPutRodAway(), ALakeCharacter::CloseCaseWindow(), ALakeCharacter::DistanceToRod(), ALakeCharacter::EscapeParked(), ALakeCharacter::GroundAt(), ALakeCharacter::GroundHoldAt(), ALakeCharacter::InteractPressed() (+20 more)

### Community 11 - "ULakeWaves"
Cohesion: 0.07
Nodes (16): Проверено 15 ноября 2026 — штиль без ряби, рябь по ветру, круги меньше, ULakeWaves::GetStatId(), ULakeWaves, Built, BuiltYaw, FineDrift, Generator, Lake (+8 more)

### Community 12 - "Стенд ловли FishingBench"
Cohesion: 0.04
Nodes (48): FBench, ActAt, Attempts, bByItself, bHeld, BiteSeen, bNamed, bStruck (+40 more)

### Community 13 - "Скрипты редактора Unreal"
Cohesion: 0.04
Nodes (14): material(), import_texture(), new_material(), log(), copy_group(), tick(), assign_materials(), import_skeletal() (+6 more)

### Community 14 - "Деревенские ассеты (Blender)"
Cohesion: 0.07
Nodes (17): decimate(), thin(), tris(), clean_foliage(), export_garden_crops(), extend_pier_piles(), main(), mesh_bvh() (+9 more)

### Community 15 - "Тело рыбы FLakeSwimmer"
Cohesion: 0.05
Nodes (41): FLakeSwimmer, Accumulator, Along, Back, Beat, BeatScale, Bend, Buoyancy (+33 more)

### Community 16 - "Паспорт вида FFishSpeciesInfo"
Cohesion: 0.05
Nodes (40): FFishSpeciesInfo, Acceleration, Baits, Bite, BurstSpeed, Condition, CruiseSpeed, DepthMax (+32 more)

### Community 17 - "Модели снастей и чехла"
Cohesion: 0.10
Nodes (28): arc(), band(), blob(), bobber(), bread(), extrude(), face(), handle() (+20 more)

### Community 18 - "Связи рыбы и рыбака"
Cohesion: 0.05
Nodes (12): ALakeCharacter, ECastResult, Early, Good, TestChooseRoamTarget(), TestLieFacing(), TestPrey(), TestRandom() (+4 more)

### Community 19 - "Чехол и призрак ALakeRodCase"
Cohesion: 0.06
Nodes (21): ALakeGhost, ALakeGhost::ALakeGhost(), CaseBody, CaseLid, RodBlank, RodHandle, ShownMode, ShownValid (+13 more)

### Community 20 - "LakeMap.cpp"
Cohesion: 0.15
Nodes (26): ShoreDistance, BankAt(), BankBed(), ChannelDepth(), Fbm(), GroundExact(), GroundGrid(), LakeMap::BeachAmount() (+18 more)

### Community 21 - "Рябь ALakeRipples"
Cohesion: 0.05
Nodes (35): Проверено 15 ноября 2026 — вода деревенского пруда на Water, Проверено 15 ноября 2026 — штатный материал Water, ALakeRipples, Applied, BackH, BackOrigin, bBackReady, FloatWave (+27 more)

### Community 22 - "Прибрежные растения (Blender)"
Cohesion: 0.10
Nodes (22): bellflower(), Builder, bulrush(), buttercup(), chamomile(), clover(), cornflower(), culm() (+14 more)

### Community 23 - "Слоты удочек FLakeRodSlot"
Cohesion: 0.05
Nodes (31): ALakeCampfire, ECasePlace, Back, Ground, ERodPlace, Case, Ground, Hands (+23 more)

### Community 24 - "LakeLife.cpp"
Cohesion: 0.08
Nodes (15): CellOf(), ALakeLife::BuildStockPlaces(), ALakeLife::RunFishPreview(), ALakeLife::SamplePrey(), ALakeLife::SampleSpots(), ALakeLife::ServerTime(), ALakeLife::SetupVisuals(), ALakeLife::SpawnFry() (+7 more)

### Community 25 - "Ввод удочки FRodInput"
Cohesion: 0.06
Nodes (34): FRodInput, Bait, bBaitPresent, bFishHeld, bFishLowered, bFreeRig, BiteAmount, BiteDuration (+26 more)

### Community 27 - "os"
Cohesion: 0.05
Nodes (13): main(), main(), main(), main(), main(), import_texture(), connect(), custom() (+5 more)

### Community 29 - "FLakePondLifeTest::RunTest"
Cohesion: 0.29
Nodes (6): Activity, FLakeBottomBedsTest::RunTest(), FLakePondLifeTest::RunTest(), FLakeVillageFencesTest::RunTest(), FLakeWaterTest::RunTest(), FLakeWeatherMoodTest::RunTest()

### Community 30 - "Разметка карты LakeMap.h"
Cohesion: 0.10
Nodes (18): FSnag, bSunken, Radius, Root, Tip, FStream, bOutflow, Surface (+10 more)

### Community 31 - "Состояние боя FLakeFishFight"
Cohesion: 0.06
Nodes (30): FLakeFishFight, bFightAwake, bFightJump, bFirstRunDone, bShoreRun, bShoreTried, bSurfaceRest, bSwimming (+22 more)

### Community 32 - "Сетка ряби FLakeRippleSim"
Cohesion: 0.08
Nodes (19): FLakeRippleSim, Cell, Corner, Damping, Decay, DecayDamping, H, N (+11 more)

### Community 35 - "Биомы BuildLakeBiomes"
Cohesion: 0.19
Nodes (15): biome_actors(), box_actor(), box_size(), check(), clear_village_planting(), entry(), fresh(), instance_counts() (+7 more)

### Community 36 - "Вода: кислород и условия"
Cohesion: 0.06
Nodes (47): Size01, EFishSpecies, Crucian, MaxSpecies, Perch, Pike, Roach, FFishConditions (+39 more)

### Community 37 - "FShoreField"
Cohesion: 0.07
Nodes (29): BackwaterSpine(), FGroundGrid, bBaked, H, Min, NX, NY, Field() (+21 more)

### Community 38 - "Поклёвка FFishAtBait"
Cohesion: 0.07
Nodes (26): Проверено 15 ноября 2026 — рыба разделена на части (без изменения поведения), FBiteState, bDone, bTried, Felt, Phase, Tries, Variant (+18 more)

### Community 39 - "Физика удилища и поплавка"
Cohesion: 0.11
Nodes (12): Проверено 26 ноября 2026 — видимость поклёвки на дистанции и кивок поплавка, ALakeRod::ALakeRod(), Apart(), BlankRadius(), FFloatSlice, Radius, S, Volume (+4 more)

### Community 40 - "Стенд SwimLab"
Cohesion: 0.07
Nodes (21): ALakeSwimLab, bAuto, bHooked, Body, BodyGrams, BodyLength, bSideView, Camera (+13 more)

### Community 41 - "Генерация звуков"
Cohesion: 0.11
Nodes (17): add_burst(), save(), smooth_noise(), drop(), main(), noise(), save(), crack() (+9 more)

### Community 42 - "Виджет меню"
Cohesion: 0.08
Nodes (12): ULakeMenuWidget::OnExit(), ULakeMenuWidget, bInGame, HelpLine, Pages, PlayLabel, RayTracing, Resolution (+4 more)

### Community 45 - "FBankThing"
Cohesion: 0.14
Nodes (17): FBankThing, Facing, Location, FSoundPlace, Location, Sound, Volume, LakeMap::Lookout() (+9 more)

### Community 46 - "Модели растений (Blender)"
Cohesion: 0.21
Nodes (12): blade(), face(), flower(), flowers(), meadowsweet(), mix(), new_bm(), pad() (+4 more)

### Community 47 - "SpotList"
Cohesion: 0.17
Nodes (17): FSpot, bBoards, HalfWidth, Location, Name, Outward, LakeMap::LilyAllowed(), LakeMap::LilyBeds() (+9 more)

### Community 48 - "Деревня: участки и мостки"
Cohesion: 0.08
Nodes (24): FFootbridge, A, B, FPier, Dir, Length, Root, Width (+16 more)

### Community 49 - "Стиль боя вида"
Cohesion: 0.08
Nodes (24): FFishFightStyle, AlongWeight, AwayWeight, BurstChance, BurstMax, BurstMin, DiveWeight, EffortCost (+16 more)

### Community 50 - "FishLook.py"
Cohesion: 0.29
Nodes (6): apply(), colour_code(), _connect(), _custom(), _node(), refresh()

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
Cohesion: 0.29
Nodes (3): FLakeSwimmerLineTest::RunTest(), FLakeSwimmerTest::RunTest(), Swim()

### Community 56 - "Время суток и условия клёва"
Cohesion: 0.16
Nodes (10): ALakeCharacter::ServerDevWeather_Implementation(), ALakeWeather::Daylight(), ALakeWeather::Describe(), ALakeWeather::EffectiveFog(), ALakeWeather::FishConditions(), ALakeWeather::PickNextWeather(), ALakeWeather::StormAmount(), ALakeWeather::TemperatureC() (+2 more)

### Community 57 - "Манифест моделей Meshy"
Cohesion: 0.09
Nodes (21): Bleak, length_cm, triangles, Bream, length_cm, triangles, Crucian, length_cm (+13 more)

### Community 58 - "Карты биомов"
Cohesion: 0.12
Nodes (3): ULakeBiomeLibrary::VillageLawnMapRect(), ULakeBiomeLibrary::BiomeColor(), ULakeBiomeLibrary::BiomeNames()

### Community 59 - "Тесты вынимания рыбы"
Cohesion: 0.26
Nodes (5): FLakeFightProfilesTest::RunTest(), FLakeFishAirborneTest::RunTest(), FLakeFishDrawnHeadTest::RunTest(), FLakeFishSurfaceRestTest::RunTest(), LandingFish()

### Community 60 - "Хребты рельефа FSpine"
Cohesion: 0.11
Nodes (17): FControl, W, X, Y, Z, FHit, Along, bSouth (+9 more)

### Community 61 - "FPlace"
Cohesion: 0.33
Nodes (6): FPlace, bWater, NearBank, Outward, Rich, Shallow

### Community 62 - "FVector2D"
Cohesion: 0.10
Nodes (26): At(), E(), FEllipse, Axes, C, Seed, Yaw, FShallow (+18 more)

### Community 63 - "ALakeHUD"
Cohesion: 0.07
Nodes (17): ALakeHUD, bShowLife, bShowMap, DragRod, LastStatus, MapOrigin, MapTexture, MapWorldSize (+9 more)

### Community 64 - "Модели рыб (Blender)"
Cohesion: 0.28
Nodes (10): body_colour(), build_fish(), add_face(), fin(), curve(), hash2(), lerp(), main() (+2 more)

### Community 65 - "Запас и размеры вида"
Cohesion: 0.10
Nodes (17): FFishSigns, Bubbles, Jump, Rise, Scatter, Splash, Swirl, FFishSizeBand (+9 more)

### Community 66 - "Рябь: камера и запуск"
Cohesion: 0.13
Nodes (3): ALakeRipples::BeginPlay(), ALakeRipples::FindWater(), ALakeRipples::FinishStep()

### Community 67 - "FLakeFoodField"
Cohesion: 0.05
Nodes (48): Проверено 1 ноября 2026 (тест прикормки), EFishFood, Benthos, Fish, Fry, Groundbait, Insects, None (+40 more)

### Community 68 - "Props/manifest.json"
Cohesion: 0.11
Nodes (18): BottomBranch1, size_m, triangles, BottomBranch2, size_m, triangles, BottomBranch3, size_m (+10 more)

### Community 69 - "LakeFish: FFishNetSmoothing"
Cohesion: 0.11
Nodes (17): FFishNetSmoothing, bReady, bRestarted, LastReceive, LastReceiveReal, Location, NetLocation, NetRotation (+9 more)

### Community 70 - "FLakeTackle"
Cohesion: 0.11
Nodes (11): Проверено 12 ноября 2026 — ловля: прицельный заброс, борьба с рыбой, снасть, FLakeTackle, HookSafe, LineBreak, RodBreak, RodSpring, ERodKind, Count (+3 more)

### Community 71 - "Журнал проверок «Тихого озера»"
Cohesion: 0.02
Nodes (112): Журнал проверок «Тихого озера», Проверено 12 ноября 2026 — рыба у поверхности, слабина, поломка удилища, рыба в руке, Проверено 13 ноября 2026 — заброс маятником по удержанию ЛКМ, Проверено 14 ноября 2026 — вываживание и подъём рыбы по физике, Проверено 14 ноября 2026 — гибкий скелет рыбы на крючке, Проверено 14 ноября 2026 — отдельный прототип плавания окуня, Проверено 14 ноября 2026 — прототип плавания окуня: вода вместо условных коэффициентов, Проверено 14 ноября 2026 — рыба доходит до руки (+104 more)

### Community 73 - "FLakeWeatherState"
Cohesion: 0.14
Nodes (12): ALakeWeather::Current(), ALakeWeather::Hours(), ALakeWeather::MarkChange(), ALakeWeather::Shock(), ALakeWeather::StableHours(), FLakeWeatherState, Cloud, Fog (+4 more)

### Community 75 - "GenerateVillageModels.py"
Cohesion: 0.14
Nodes (14): brook(), cuckoo(), frogs(), lowpass(), save(), wrap_add(), boat(), half_beam() (+6 more)

### Community 76 - "LakeBiomes: ULakeBiomeLibrary"
Cohesion: 0.23
Nodes (3): FindProperty(), FindTreeWindSpecies(), ULakeBiomeLibrary

### Community 77 - "ALakeBirds"
Cohesion: 0.14
Nodes (5): ALakeBirds, bReady, Centres, Mesh, ALakeBirds::BeginPlay()

### Community 78 - "ALakeEnvironment"
Cohesion: 0.14
Nodes (11): ALakeEnvironment::BeginPlay(), ALakeEnvironment::LakeRadius(), ALakeEnvironment::TerrainLayers(), ForestStart(), PierApproach(), SegmentDistance2D(), Woodland(), YawOf() (+3 more)

### Community 79 - "LakeWeather: SetWeather"
Cohesion: 0.13
Nodes (7): ALakeWeather::BeginPlay(), FCloudSky, Drift, FrontDir, FrontKm, FrontWidthKm, Phase

### Community 81 - "GenerateLakeWeeds.py"
Cohesion: 0.21
Nodes (14): Builder, chara(), elodea(), horizontal(), hornwort(), jitter(), lake_grass(), leaf() (+6 more)

### Community 83 - "FisherAnim.h"
Cohesion: 0.13
Nodes (12): FFisherPoseInput, AimPitch, Left, Right, Speed, FHandGrip, Alpha, Axis (+4 more)

### Community 84 - "LakeFishTools.cpp"
Cohesion: 0.21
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
Cohesion: 0.17
Nodes (5): UFisherAnimInstance, IdleSequence, JogSequence, PoseInput, WalkSequence

### Community 90 - "README: FLakeSwimmer physical fish body"
Cohesion: 0.09
Nodes (24): Aimed/automatic cast (removed), ALakeRod physical rod (blank chain, BendDamp), Tu & Terzopoulos, Artificial Fishes (1994), QuietLake.Fishing automation tests, FFishSpine six-point flexible body (removed), Species fight profiles (passport fight), Fin marking (ULakeFishTools::MarkFishFins), Seven-segment buoyancy / immersion model (+16 more)

### Community 91 - "README: Fish species passports (Content/LiveFish/Species/*.json"
Cohesion: 0.20
Nodes (14): Bite as per-step fish decision (NextBiteStep), FFishAtBait (bite state, AtBait), Fish learning and spot pressure (passport learning), Fish species passports (Content/LiveFish/Species/*.json), Staged lake stocking (1100 fish, stock fields), FOOD-001 false test failure (BUGS.md), Groundbait balls (G key, LakeFood::Scent), Mouth-hook contact and strike impulse (mouthPoint, mouthRadius) (+6 more)

### Community 92 - "LakeBiomes: EBiome"
Cohesion: 0.14
Nodes (14): EBiome, Alder, BiomeCount, Birch, Cattail, Edge, Meadow, Mixed (+6 more)

### Community 93 - "FLakeBaitFoundTest::RunTest"
Cohesion: 0.17
Nodes (5): ALakeFish::AvoidNeighbours(), LakeFish::NumSpecies(), LakeFish::UsualSchool(), FLakeBaitFoundTest::RunTest(), FLakeLearningTest::RunTest()

### Community 94 - "Реструктуризация документации QuietLake — дизайн"
Cohesion: 0.10
Nodes (18): Global Constraints, Review Focus, Task 1: Перенос журнала проверок в `docs/CHECKS.md`, Task 2: README — короткое руководство, Task 3: WORLD — экосистема и перенос уникальных фактов, Task 4: CLAUDE.md — только операции, Task 5: `Tools/FishTraining/README.md`, Task 6: Финальная проверка документации (+10 more)

### Community 95 - "Изоляция и разбиение тестов — дизайн"
Cohesion: 0.12
Nodes (15): Global Constraints, Review Focus, Task 1: `LakeTestCommon.h` и детерминированный seed, Task 2: Разбиение на четыре файла, Task 3: Документация и два прогона, Изоляция и разбиение тестов — план реализации, Зачем, Изоляция и разбиение тестов — дизайн (+7 more)

### Community 96 - "ALakeGameMode"
Cohesion: 0.13
Nodes (6): Проверено 11 ноября 2026 — пустые руки на старте и на выделенном сервере, Проверено 8 ноября 2026 — в начале игры руки свободны, удочки в чехле, ALakeGameMode, NextSpawnSlot, ALakeCharacter::BeginPlay(), ALakeGameMode::BeginPlay()

### Community 97 - "CLAUDE: QuietLake.Fishing automation tests (LakeFishingTest.cpp"
Cohesion: 0.14
Nodes (10): FOOD-001: crucian does not move to richer food patch in test, Test seed from GetUniqueID() order dependence, QuietLake.Fishing automation tests (LakeFishingTest.cpp), QuietLake (Тихое озеро) memo for Claude, BanksAndDepth order-dependent failure (no fixed seed), Main menu (LakeMenu, no widget blueprints), Тихое озеро (QuietLake) prototype README, Free fish swimming (ALakeFish::Move, FFishGait, arcs) (+2 more)

### Community 98 - "WORLD: LakeMap single source of lake layout"
Cohesion: 0.21
Nodes (11): BuildLakeBiomes.py Biome Core vegetation bake, BuildLakeLevel.py level pipeline (Landscape + Water, RebuildLandWithoutBrush, bake), Biome Core vegetation (BiomeAt, LakeVegetation HISM), Design lake bottom without Water brush, underwater weeds, Procedural Vegetation Editor plants (SM_PV_*, custom bark), Baked ground heights LakeGround.bin (LakeMap::Ground), Lake layout 'Деревня над плёсом' (plyos, bays, 17 fishing spots), LakeMap single source of lake layout (+3 more)

### Community 99 - "LakeLife: FMotionStats"
Cohesion: 0.17
Nodes (12): FMotionStats, MaxTurn, MaxTurnAccel, Order, Samples, SchoolSamples, Spacing, Speed (+4 more)

### Community 100 - "LakeRod: FVector"
Cohesion: 0.16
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

### Community 110 - "LakeWaves.cpp"
Cohesion: 0.14
Nodes (7): Проверено 15 ноября 2026 — волны вдвое ниже, без ряби поверх, Проверено 15 ноября 2026 — волны от ветра, ULakeWaves::Setup(), ULakeWaveGenerator, WindSpeed, WindYaw, FLakeWavesTest::RunTest()

### Community 111 - "FFryShoal"
Cohesion: 0.07
Nodes (28): ELakeSign, Bubbles, Count, Gulp, Jump, Rise, Scatter, Splash (+20 more)

### Community 112 - "EBait"
Cohesion: 0.09
Nodes (18): ALakeFish::Decide(), EBait, Bread, Count, Maggot, Worm, EFishGoal, Count (+10 more)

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

### Community 119 - "WorldBuild.ps1"
Cohesion: 0.28
Nodes (13): Assert-Markers(), Invoke-AlignmentStep(), Invoke-BiomesStep(), Invoke-BuildStep(), Invoke-Commandlet(), Invoke-EditorScript(), Invoke-LevelStep(), Invoke-Step() (+5 more)

### Community 120 - "LakeFish: FFishDiet"
Cohesion: 0.20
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

### Community 127 - "FJump"
Cohesion: 0.12
Nodes (11): ALakeLife::MulticastSign_Implementation(), FJump, bLanded, Dir, Duration, FishLength, From, Height (+3 more)

### Community 128 - "LakeLife: FShownStats"
Cohesion: 0.17
Nodes (11): ALakeLife::LogShownMotion(), FShownStats, Accel, BurstAccel, BurstSamples, BySpecies, JerkyBySpecies, MaxAccel (+3 more)

### Community 129 - "ImportTackle.py"
Cohesion: 0.44
Nodes (8): build_base_materials(), custom(), build_cloth_material(), build_ghost_material(), connect(), fresh(), node(), prop()

### Community 130 - "ImportTexturedFish.py"
Cohesion: 0.39
Nodes (6): connect(), custom(), import_texture(), node(), prim_data(), texture_node()

### Community 131 - "ImportVillageAssets.py"
Cohesion: 0.36
Nodes (8): import_asset(), import_mesh(), import_surface_texture(), is_building(), main(), make_material(), refresh_lods(), refresh_textures()

### Community 132 - "Time of day and weather (LakeWeather, 48-min day)"
Cohesion: 0.11
Nodes (20): FFishNetSmoothing client smoothing, Bite activity by time/temp/pressure (FFishMood, Activity), bNetBurst immediate update for fish bursts, Smooth fish swimming (arcs, gait, schools), Lightning and thunder (emissive clouds), Network test (Tools/TestNetwork.ps1), Night exposure and skylight (own PostProcessVolume), Night sky material (M_NightSky, CreateNightSky.py) (+12 more)

### Community 133 - "ALakeCampfire"
Cohesion: 0.08
Nodes (14): ALakeCampfire, bLit, Flames, Interaction, Light, Logs, Stones, ALakeCampfire::BeginPlay() (+6 more)

### Community 134 - "LakeRod: FCastTuning"
Cohesion: 0.22
Nodes (8): ALakeRod::CastTuning(), FCastTuning, Follow, LayAfter, LayTime, Raise, RaiseTime, Start

### Community 135 - "FLakeBottomGroup"
Cohesion: 0.11
Nodes (12): FLakeBottomGroup, Instances, MeshPath, FWeedMesh, bTall, Height, MaxDepth, MinDepth (+4 more)

### Community 136 - "FStats"
Cohesion: 0.06
Nodes (27): ALakeLife::MulticastBall_Implementation(), FBallInFlight, bLanded, BottomAt, LandAt, Target, With, FBallView (+19 more)

### Community 137 - "CreateTerrainMaterial.py"
Cohesion: 0.29
Nodes (8): bed_light(), apply_lawn_colour(), build(), connect(), custom(), node(), sampler_for(), with_lawn_colour()

### Community 138 - "GenerateFisherClothes: side_of"
Cohesion: 0.28
Nodes (7): arm_param(), bone(), cuff(), in_hands(), in_jacket(), neck_gap(), side_of()

### Community 139 - "LakeVillage: actor"
Cohesion: 0.33
Nodes (3): Проверено 9 ноября 2026 — деревня на холме над плёсом, ALakeVillage, ALakeVillage::BeginPlay()

### Community 140 - "LakeBench: FBenchCase"
Cohesion: 0.22
Nodes (9): FBenchCase, bCastOnly, bEases, bSlackBreak, bWild, Hold, Rod, Species (+1 more)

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

### Community 145 - "coreminimal"
Cohesion: 0.16
Nodes (3): ALakeFish, ALakeSwimLabMode, ALakeSwimLabMode::BeginPlay()

### Community 146 - "fish-landing-fix: Hooked fish as physical body (FLakeSwimmer, MoveHooked, Drawn"
Cohesion: 0.43
Nodes (5): Fish landing fix, 15 Nov 2026, DrawnHead and SurfaceRest regression tests, Hooked fish as physical body (FLakeSwimmer, MoveHooked, Drawn), Tired fish surface rest (85 deg roll, 8% buoyancy, hysteresis), Physical swimming stand SwimLab (FLakeSwimmer)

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

### Community 154 - ".OnRigLanded"
Cohesion: 0.14
Nodes (6): ALakeCharacter::ServerCancel_Implementation(), ALakeCharacter::ServerFish_Implementation(), ALakeCharacter::ServerRelease_Implementation(), ALakeCharacter::ConstrainFloat(), ALakeCharacter::Escape(), FLakeFishingFixture

### Community 155 - "Дно озера как у настоящего озера"
Cohesion: 0.11
Nodes (17): 1. Подводный грунт и каустика (материал), 2. Заросли подводных трав, 3. Реквизит на дне, 4. Вода, 5. Глубина и видимость (решение), Анти-цели, Дно озера как у настоящего озера, Зачем (+9 more)

### Community 156 - "ALakeCharacter::RunPreviews"
Cohesion: 0.13
Nodes (4): ALakeCharacter::StartCast(), ALakeCharacter::Strike(), ALakeCharacter::RunPreviews(), ALakeCharacter::RunRodDiagnostics()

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
Cohesion: 0.25
Nodes (6): FBiomeInfo, Color, Name, FTreeWindSpecies, DataAsset, MeshSuffix

### Community 166 - "BiomeOf"
Cohesion: 0.47
Nodes (6): BiomeOf(), Clearing(), Noise(), S(), SegmentDistance(), VillageLawnCover()

### Community 167 - "LakeFishFight: EFightPhase"
Cohesion: 0.40
Nodes (5): EFightPhase, Burst, Gap, Pause, Pull

### Community 168 - "RefineLakeOutline.py"
Cohesion: 0.21
Nodes (9): log(), tick(), align_source(), error(), actors(), finish(), lakes(), log() (+1 more)

### Community 170 - ".CreateLandscape"
Cohesion: 0.21
Nodes (3): ULakeLevelLibrary::RebuildLandWithoutBrush(), EncodeHeight(), ULakeLevelLibrary::CreateLayerInfo()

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

### Community 176 - "Review Focus"
Cohesion: 0.17
Nodes (11): Global Constraints, Review Focus, Task 1: Ассеты Fab, эталонные кадры и базовые замеры, Task 2: Подводный грунт в материале дна, Task 3: Каустика на дне, Task 4: Высокие варианты подводных трав, Task 5: Раскладка подводных зарослей, Task 6: Донный реквизит (галька, коряги, ракушки, раки) (+3 more)

### Community 177 - "LakeGame: EPlacing"
Cohesion: 0.50
Nodes (4): EPlacing, Case, None, Rod

### Community 178 - ".Get"
Cohesion: 0.06
Nodes (23): ALakeLife::LogFood(), ALakeLife::LogMotion(), ALakeLife::LogPrey(), ALakeLife::LogSchools(), ALakeLife::LogSpots(), ALakeLife::LogStats(), ALakeLife::LogWater(), FNote (+15 more)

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

### Community 185 - "ALakeEnvironment::GroundHeight"
Cohesion: 0.22
Nodes (7): ALakeEnvironment::GroundHeight(), ALakeEnvironment::IsWater(), FLakeCastHoldTest::RunTest(), ALakeCharacter::UpdateLanding(), ALakeRod::FloatDown(), ALakeCharacter::ServerToggleRod_Implementation(), ALakeCharacter::UpdateParkedRods()

### Community 186 - "FFishLearning"
Cohesion: 0.50
Nodes (4): FFishLearning, ForgetHours, Fright, SchoolShare

### Community 187 - "ALakeWindTest"
Cohesion: 0.20
Nodes (7): Проверено 30 ноября 2026 — деревья ожили на Dynamic Wind, ALakeWindTest, Root, Skinned, WindData, UInstancedSkinnedMeshComponent, UTransformProviderData

### Community 189 - "T_Birch_Bark_C: Tree bark atlas layout (trunk / branch / twig bands"
Cohesion: 0.67
Nodes (3): T_Alder_Bark_C - alder bark color atlas, T_Birch_Bark_C - birch bark color atlas, Tree bark atlas layout (trunk / branch / twig bands)

### Community 196 - "Оглавление"
Cohesion: 0.67
Nodes (3): Ноябрь 2026, Оглавление, Октябрь 2026

### Community 215 - ".SpawnLake"
Cohesion: 0.32
Nodes (4): Contours(), Resample(), SignedArea(), SpawnWithFactory()

### Community 216 - "FSpan"
Cohesion: 0.20
Nodes (6): FSpan, bStreetSide, End, Start, LakeVillageFences::IsNear(), LakeVillageFences::Layout()

### Community 218 - "FValley"
Cohesion: 0.25
Nodes (9): FValley, bOutflow, bWater, HalfWidth, Points, LakeMap::StreamDistance(), LakeMap::Streams(), StreamLevel() (+1 more)

### Community 219 - "ApplyTreeWind.py"
Cohesion: 0.47
Nodes (6): apply(), compile_and_save(), duplicate(), load(), make_master(), save()

### Community 220 - "ExportWindTrees.py"
Cohesion: 0.69
Nodes (8): begin_export(), current(), finish(), log(), on_export_done(), start_species(), tick(), tick_inner()

### Community 222 - "EFishingState"
Cohesion: 0.33
Nodes (6): EFishingState, Bite, Fight, Idle, Landing, Waiting

### Community 223 - "CreateWeatherAssets.py"
Cohesion: 0.47
Nodes (3): custom(), node(), weather()

### Community 224 - "FLilyBed"
Cohesion: 0.40
Nodes (5): FLilyBed, bYellow, Centre, MaxDepth, Radius

### Community 225 - "ApplyHardwareRayTracing"
Cohesion: 0.50
Nodes (5): ApplyHardwareRayTracing(), ALakePlayerController::LoadVolume(), ULakeMenuWidget::FillSettings(), ULakeMenuWidget::OnApply(), SupportsHardwareRayTracing()

### Community 226 - ".ShowPage"
Cohesion: 0.40
Nodes (3): ULakeMenuWidget::OnBack(), ULakeMenuWidget::OnHelp(), ULakeMenuWidget::OnSettings()

### Community 227 - "CreateCloudMaterial.py"
Cohesion: 0.60
Nodes (3): custom(), link(), node()

### Community 228 - "CreateWorldAssets.py"
Cohesion: 0.60
Nodes (3): connect(), custom(), expression()

### Community 230 - "FBedPatch"
Cohesion: 0.50
Nodes (4): FBedPatch, Area, Inner, Shoulder

### Community 231 - "FFlat"
Cohesion: 0.50
Nodes (4): FFlat, Reach, X, Y

### Community 232 - "FHole"
Cohesion: 0.50
Nodes (4): FHole, Amp, bAnyBed, Shape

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
- **1479 isolated node(s):** `bCastOnly`, `bWild`, `Species`, `Weight`, `bEases` (+1474 more)
  These have ≤1 connection - possible missing edges or undocumented components. (Counts symbols only; 2419 node(s) total have ≤1 connection when file, concept and rationale nodes are included.)
- **59 thin communities (<3 nodes) omitted from report** — run `graphify query` to explore isolated nodes.

## Suggested Questions
_Questions this graph is uniquely positioned to answer:_

- **Why does `Журнал проверок «Тихого озера»` connect `Журнал проверок «Тихого озера»` to `LakeFish.cpp`, `SpawnFish`, `ULakeLevelLibrary`, `LakeGame.cpp`, `ULakeWaves`, `LakeVillage: actor`, `Рябь ALakeRipples`, `Поклёвка FFishAtBait`, `Физика удилища и поплавка`, `ALakeWindTest`, `FLakeFoodField`, `Оглавление`, `FLakeTackle`, `.Escape`, `Проверено 9 ноября 2026 — дно озера: рельеф и подводная жизнь`, `Проверено 8 ноября 2026 — F12 сохраняет скриншот`, `Проверено 8 ноября 2026 — свободная камера для осмотра карты (только разработка)`, `ALakeGameMode`, `CLAUDE: QuietLake.Fishing automation tests (LakeFishingTest.cpp`, `QuietLake.Build: QuietLake`, `Проверено 8 ноября 2026 — деревья не «штампованные»`, `LakeWaves.cpp`, `.StockPond`?**
  _High betweenness centrality (0.377) - this node is a cross-community bridge._
- **Are the 23 inferred relationships involving `ALakeCharacter` (e.g. with `.ChooseFightTarget()` and `.ChooseEscapeTarget()`) actually correct?**
  _`ALakeCharacter` has 23 INFERRED edges - model-reasoned connections that need verification._
- **What connects `bCastOnly`, `bWild`, `Species` to the rest of the system?**
  _1479 weakly-connected nodes found - possible documentation gaps or missing edges._
- **Should `Рыбак: ALakeCharacter` be split into smaller, more focused modules?**
  _Cohesion score 0.01013868962219034 - nodes in this community are weakly interconnected._
- **Why does `Проверено 8 ноября 2026 — деревья не «штампованные»` connect `Проверено 8 ноября 2026 — деревья не «штампованные»` to `Журнал проверок «Тихого озера»`?**
  _High betweenness centrality (0.244) - this node is a cross-community bridge._

### Low-confidence Hints
_AMBIGUOUS edges — the extractor was unsure. Verify before acting on these._

- **What is the exact relationship between `Horizontally Mirrored Sign Lettering` and `Fish Sign Texture (РЫБА)`?**
  _Edge tagged AMBIGUOUS (relation: conceptually_related_to) - confidence is low._
- **What is the exact relationship between `Horizontally Mirrored Sign Lettering` and `Fishing Shop Sign Texture (РЫБОЛОВНЫЙ МАГАЗИН)`?**
  _Edge tagged AMBIGUOUS (relation: conceptually_related_to) - confidence is low._