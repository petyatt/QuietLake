# «Тихое озеро» (QuietLake) — памятка для Claude

Сетевая игра про рыбалку с поплавочной удочкой на UE 5.9. Почти всё мира создаётся из C++ при запуске
(рельеф, растения, предметы, рыбы), ассеты генерируются скриптами из `Tools/`.
Как играть и что проверено — [README.md](README.md); как устроен мир и механики — [WORLD.md](WORLD.md).

## Документация

- [README.md](README.md) — короткое руководство: запуск, управление, сборка, последние проверки.
- [WORLD.md](WORLD.md) — мир и механики, единственный источник истины.
- [docs/CHECKS.md](docs/CHECKS.md) — журнал проверок (144 записи); новые проверки — туда, в README только последние.
- [CLAUDE.md](CLAUDE.md) — операции для агента (этот файл).

## Правила работы

- Общаться с пользователем по-русски, включая промежуточные сообщения и сообщения коммитов.
  Комментарии в коде — по-английски, коротко и по делу.
- Коммитить только по просьбе пользователя.
- Изменения проекта и запуск работы в других чатах сначала согласовывать с пользователем; выполнять работу в пределах согласованной задачи.
- Никогда не коммитить `Content/Fab`, `Content/Megaplant_Library`, `Content/Characters/Mannequins`, `Content/Characters/MetaHumans`
  (они в `.gitignore`; восстанавливаются через Fab в редакторе, `Tools/CopyMannequin.ps1` и `Tools/CreateFisherMetaHuman.py`;
  Megaplant в ветке `experiment/landscape-water` больше не используется).
- Fab: только бесплатные лицензии; не входить в аккаунты и не вводить пароли за пользователя.
- После изменения механики обновлять [WORLD.md](WORLD.md), а после проверки — запись в [docs/CHECKS.md](docs/CHECKS.md) (в README держать только последние три-четыре).

## Художественный характер

Деревенское озеро: часть берегов лесная, часть открытая луговая. Пользователь позже сам добавит деревню на открытых участках — сохранять их свободными, не засаживать лесом и не занимать постоянными постройками. У причала — протоптанная земля, старое дерево, лодки и рабочие детали; лесные берега оформлять отдельно.

## Пути

- Проект: `C:\Fish`, движок: `C:\Games\UE_5.9`, Blender: `F:\Programm Files\blender.exe`.
- Shell — Git Bash на Windows: для `Build.bat` нужен `MSYS_NO_PATHCONV=1`.
- Правки, которые трудно сделать через Edit, удобно писать `.py`-скриптом в scratchpad и запускать
  `python file.py` (heredoc с кавычками в Bash часто ломается).

## MCP (редактор через Unreal MCP)

В движок 5.9 встроен Unreal MCP (плагин `ModelContextProtocol`, все наборы инструментов —
`AllToolsets`): сервер слушает `http://127.0.0.1:8000/mcp`, к нему подключается DSH-клиент
`@local/dsh-unreal-mcp` (бандл `Tools/DshPlugins/unreal-mcp`, не отслеживается git).
Поднимается сам при каждом запуске редактора: `bAutoStartServer=True` в
`Config/DefaultEditorPerProjectUserSettings.ini`, плюс `OpenEditor.cmd` передаёт
`-ModelContextProtocolStartServer`. Руками: консольная команда `ModelContextProtocol.StartServer`,
флаги `-ModelContextProtocolStartServer`, `-ModelContextProtocolPort=<порт>`.
Пока редактор занят длинной задачей (загрузка уровня, шейдеры, сборка), инструменты отвечают
«running a slow task» — повторить вызов после её окончания. В режиме `-game` сервер тоже стартует:
не держать редактор и игру открытыми одновременно — второй экземпляр не займёт порт 8000.
Перед сборкой проекта редактор нужно закрыть: MCP-сервер живёт в редакторе и с закрытием гаснет.

### Быстрый цикл через MCP (проверено 30 ноября 2026)

Пока редактор открыт, мелочи не требуют запуска `UnrealEditor-Cmd` или `-game`: инструменты зовутся
`toolset_name` + короткое имя (`ConsoleToolset.ConsoleToolset` + `GetCVarValue`); полное имя вида
`ConsoleToolset.ConsoleToolset.GetCVarValue` не находится. В DSH это инструменты `mcp__unreal__*`.

- Консоль: `GetCVarValue(name)`, `SetCVarValue(name, value)`, `SearchCVars(name)` (пачкой отдаёт
  значения и help, удобно смотреть дефолты движка), `RunConsoleCommand(command)` — Python через него
  отклоняется. Пример: `GetCVarValue("r.Water.SingleLayer.Reflection")` → `3` (наш `[SystemSettings]`),
  `SearchCVars("r.AVBOIT")` → Support 1, Nanite 1, NonNanite 0.
- Python в редакторе: один раз `PythonScriptingTools.read_me()`, затем
  `execute_python({script: {content, language: "Python"}})`; `print` уходит в `LogPython`, значение —
  последним выражением; API искать `search_symbols`/`get_symbol`, а не писать по памяти. Пример:
  `get_editor_world()` и `get_all_level_actors()` → `{"world": "Lake", "actors": 12, ...}` за секунду.
  Это заменяет `-run=pythonscript` для разовых проверок (скрипты, вызывающие `quit_editor()`, так не
  запускать).
- Тесты: `AutomationTestToolset.AutomationTestToolset.DiscoverTests()` один раз за сессию,
  `ListTests(nameFilter: "QuietLake")` → все 41, `RunTestsByFilter(filterExpression: "QuietLake.Prototype.Swimmer")`
  → 2 успешно за 0,38 с. Полный набор — `RunTestsByFilter("QuietLake.")`. В редакторе RHI настоящий,
  не `-NullRHI`: для итоговой проверки перед коммитом по-прежнему командлет.
- Производительность: `PerfToolset.StatsToolset.GetFrameTimings()` (frame/game/render/RHI/GPU, мс),
  `GetFrameTree(...)`, `GetStatCounters(groupName, false)`; CSV-профили читает `PerfToolset.CsvProfilerToolset`
  (`TopStats`, `ReduceStat`, `ReadStatValues`) прямо из `Saved/Profiling/CSV`.
- Снимок: `SceneCaptureToolset.SceneCaptureToolset.Capture(world, camera, mode, options)`, мир из
  `ListWorlds` (`/Game/Maps/Lake.Lake`), камеру задавать вручную (`FinalImage`/`Lit`, 960×540).
  **В этом окружении offscreen-кадр редактора приходит чёрным**, `ListViews` пуст — для визуальных
  проверок остаются `Tools/PreviewScene.ps1` и `-ScenePreview` в `-game`.
- Live Coding: `IsLiveCodingReady()` → true, `CompileLiveCoding()` собирает C++ без закрытия редактора —
  для мелких правок; полная сборка и доки-проверки — как раньше, с закрытым редактором.
- Акторы, ассеты, уровни и материалы — наборы `EditorToolset.*` (Actor/Asset/Level/Object/Material/
  StaticMesh/Texture/…), файлы — `FileSystemToolset`; список и схемы — `list_toolsets`/`describe_toolsets`.
- Во время долгих задач (загрузка уровня, шейдеры, сборка) инструменты отвечают «running a slow task» —
  повторить после; `-game` тоже поднимает сервер, второй экземпляр порт 8000 не займёт.

## Сборка, тесты, превью

Сборка (редактор нужно закрыть, иначе DLL занята):

```bash
MSYS_NO_PATHCONV=1 "/c/Games/UE_5.9/Engine/Build/BatchFiles/Build.bat" QuietLakeEditor Win64 Development "-Project=C:/Fish/QuietLake.uproject" -WaitMutex
```

Мир целиком — один сценарий (сборка → уровень → вода → биомы → проверки; логи в `Saved/Logs/WorldBuild_<дата-время>/`, шаг без ожидаемых строк в логе валит сборку):

```powershell
powershell -ExecutionPolicy Bypass -File Tools/WorldBuild.ps1
powershell -ExecutionPolicy Bypass -File Tools/WorldBuild.ps1 -CheckOnly    # только проверки
powershell -ExecutionPolicy Bypass -File Tools/WorldBuild.ps1 -SkipBuild -NoBiomes   # быстрая итерация
```

После правки рельефа, воды или биомов запускать именно его: он сам проверит `QUIET_LAKE_LEVEL`, `QUIET_LAKE_BIOMES`, воду и выравнивание (`QUIET_LAKE_ALIGN`, порог среднего 10 см).

Автотесты — 41 в шести файлах.
`LakeFishingTest.cpp` (13), `LakeFishTest.cpp` (12), `LakeWorldTest.cpp` (9: добавлены проверки тёплого мелководья и испуга от птиц, `QuietLake.World.FrightSources`), `LakeSwimmerTest.cpp` (2), `LakeHeavyLandingTest.cpp` (2), `LakeFishLandingTest.cpp` (3).
Общие фикстуры и детерминированный `SpawnFish` — `Source/QuietLake/LakeTestCommon.h`: seed считается из вида, веса, места и школы, а не из `GetUniqueID`, поэтому результат не зависит от порядка тестов.
результат — строки `Test Completed` в `Saved/Logs/QuietLake.log`. Запускать дважды: часть тестов случайна.

```bash
"/c/Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" C:/Fish/QuietLake.uproject -ExecCmds="Automation RunTests QuietLake;Quit" -unattended -nopause -nosplash -NullRHI
```

Сетевой тест (сервер и два клиента) — через инструмент PowerShell, без `-ExecutionPolicy Bypass`:
`& C:\Fish\Tools\TestNetwork.ps1`.

Для локальных правок окружения сначала использовать короткий прицельный просмотр: `& Tools/PreviewScene.ps1 -View Shore` (кромка у лагеря), `-View Camp`, `-View Pier`, `-View Air` (всё озеро сверху), `-View Bowl` (Landscape без воды: чаша, прорезанная Water) или имя места ловли. `-StayOpen` оставляет окно открытым. Камера сразу направляется на выбранное место, один кадр через 8 с после постройки мира, затем выход. Для серии кадров движку можно передать `-SceneShots=<n>` и `-SceneShotGap=<с>` (имена `Scene_<вид>_Wind<ветер>_s<i>.png`), а `-WindTest` добавляет перед камерой три тестовые берёзы; `-ScenePreview=Ducks` смотрит на семью уток у лагеря (серия кадров показывает, как кряква с утятами идёт по кругу, а на 12-й секунде пугается и уплывает). Полный облёт `-LakePreview` запускать только для общей проверки: пользователь попросил не ждать обзора всего озера ради одного участка.

Превью — сценарии, которые сами снимают кадры в `Saved/*.png`, пишут замеры строками `QUIET_LAKE_*`
в лог и закрывают игру (`MSYS_NO_PATHCONV=1` обязателен, иначе Git Bash испортит путь карты). Карта игры — `/Game/Maps/Lake` (Landscape и движковая Water, ветка `experiment/landscape-water`); со старой `/Engine/Maps/Entry` мир, как прежде, целиком строится кодом:

```bash
MSYS_NO_PATHCONV=1 "/c/Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe" C:/Fish/QuietLake.uproject /Game/Maps/Lake -game -windowed -ResX=1280 -ResY=720 -LandPreview -nosound -log=Land.log
```

| Флаг | Что показывает | Где код |
|---|---|---|
| `-LakePreview` | места озера с воздуха и с берега, кусты и опушка вблизи, затем рыбака: заброс, поплавок, рогатка | `LakeEnvironment.cpp`, `LakePreviews.cpp` |
| `-BitePreview` | каждое движение поплавка при поклёвке крупным планом | `LakePreviews.cpp` |
| `-LandPreview` | рыба на леске выходит из воды и попадает в руку | `LakePreviews.cpp` |
| `-FightPreview` | вываживание сбоку под водой: глубина, ход, повороты, натяжение; лог `QUIET_LAKE_FIGHT` | `LakePreviews.cpp` |
| `-MouthPreview` | рот каждого вида рыб крупным планом, кадр `Saved/Mouth_<вид>.png`, и рыба целиком сбоку `Saved/Fin_<вид>.png` (`-FinDebug` раздувает размеченные плавники, `-ClearWater` — видно под водой) | `LakePreviews.cpp` |
| `-CarpPreview` | шесть карасей разного веса в ряд под водой — новый карп на 17–45 см (`Saved/Carp_Sizes.png`, свет 10,5 ч); лог `QUIET_LAKE_CARP_PREVIEW` | `LakeLife.cpp` |
| `-CastPreview` | заброс с руки сбоку и вблизи, ранний и ближний заброс, тяжёлое и лёгкое удилища, вынимание с ловлей рукой, ходьба с оснасткой, глубокий спуск и спуск глубже воды | `LakePreviews.cpp` |
| `-RodPreview` | удилище: изгиб кончика при забросе лёгким, средним и тяжёлым, при вываживании | `LakePreviews.cpp` |
| `-LeaderPreview` | поводок крупным планом: оснастка в руке, замах, полёт, приводнение, лежащая снасть, подъём с остановкой (ЛКМ отпущена и снова зажата), вынимание; лог `QUIET_LAKE_LEADER` (`-Depth=`) | `LakePreviews.cpp` |
| `-RetrievePreview` | вынимание снасти: удилище вверх, снасть подлетает, левая рука берёт грузило — сбоку, из-за плеча, от первого лица с остановкой; `-LongCast` — дальний заброс; лог `QUIET_LAKE_RETRIEVE` | `LakePreviews.cpp` |
| `-WavePreview` | волны и рябь от ветра у лагеря: заброс, затем штиль, бриз, сильный ветер и дождь в штиль по ~26 с — поплавок у самой воды `Saved/Waves_<ветер>_Float.png`, озеро `Waves_<ветер>_Lake.png`; лог `QUIET_LAKE_WAVES_FLOAT` (поверхность и поплавок 4 раза в секунду), `QUIET_LAKE_WAVES` | `LakePreviews.cpp`, `LakeWaves.cpp` |
| `-LinePreview` | боковой ветер у лагеря сверху: парус лески, снос поплавка, оснастка на дне стоит | `LakePreviews.cpp` |
| `-GroundbaitPreview` | три шара прикормки у лагеря (полёт, круги), 4 минуты замера: рыба у прикормки и у такого же места без неё, панель F3; лог `QUIET_LAKE_GROUNDBAIT` | `LakePreviews.cpp` |
| `-LifePreview` | знаки на воде, малёк, панель F3, время кадра | `LakeLife.cpp` |
| `-FishPreview` | плавание: пути рыб сверху, стаи, карась у дна, засада и бросок щуки под водой, разворот стаи от всплеска, размеры, рыба у поверхности; лог `QUIET_LAKE_FISH_MOTION`, `QUIET_LAKE_FISH_SMOOTH` | `LakeLife.cpp` |
| `-WaterPreview` | вода с берега, с мостков, сверху и из-под воды при солнце, в пасмурно, вечером и ночью, рыбы на 15/40/80 см; `-WaterQuick` — только солнце | `LakeLife.cpp` |
| `-WeatherPreview` | погода и время суток | `LakeWeather.cpp` |
| `-CloudPreview` | объёмные облака: ясно с кучевыми, кучевые, почти сплошные, пасмурно, морось, ливень, закат, рассвет, тени облаков с высоты, молния днём и ночью, ночь с облаками (`Saved/Clouds_*.png`); время кадра в логе `QUIET_LAKE_WEATHER_SHOT`, удары `QUIET_LAKE_LIGHTNING`, гром `QUIET_LAKE_THUNDER` | `LakeWeather.cpp` |
| `-FrontPreview` | приход ливня фронтом: ясный полдень, облака из-за горизонта, край над озером, ливень (`Saved/Front_1…8.png`); лог `QUIET_LAKE_FRONT` | `LakeWeather.cpp` |
| `-NightPreview` | сразу ночь: три кадра — берег, в сторону луны, густой туман; по 10–12 с на кадр (~50 с всего) | `LakeWeather.cpp` |
| `-MapPreview` | миникарта и большая карта озера (M): `Saved/Map_Minimap.png`, `Saved/Map_Full.png` | `LakeHUD.cpp` |
| `-CasePreview` | чехол для удочек: за спиной и от первого лица, призрак после B, на земле, подсказка «Открыть / Надеть», открытая крышка и окно, все удочки в чехле, контур удочки при удержании R и удочка на земле, три снасти на рогатках; лог `QUIET_LAKE_CASE` | `LakePreviews.cpp` |
| `-FisherPreview` | рыбак-MetaHuman в одежде: вид спереди, сбоку, сзади и лицо крупно (`Saved/Fisher_Front/Side/Back/Face.png`) | `LakePreviews.cpp` |
| `-PlantPreview` | растения нового мира в ряд за лагерем в ясный полдень: весь ряд, хвойные, лиственные с кустами, тростник с рогозом и осокой, кора берёзы, ольхи и сосны крупно (`Saved/Plants_*.png`); размеры в логе `QUIET_LAKE_PLANT` | `LakePreviews.cpp` |
| `-FishingBench` | стенд ловли: скриптовая рука забрасывает (`cast:<секунды удержания ЛКМ>`), ждёт поклёвку, подсекает, вываживает и пишет замеры строками `BENCH` (куда легла снасть, натяжение, глубина и силы рыбы 4 раза в секунду, итог); `-BenchCases=cast:1.5,perch:0.8,pike:2`, `-BenchRead` — что видит глаз на реальной дистанции (`BENCH read`: кончик антенны в пикселях кадра, расстояние до камеры, высота над водой 10 раз в секунду), `-BenchHold=<с>` — удержание ЛКМ на забросе рыбного случая (дальше 6,9 м не забросить: махалка 6 м), `-BenchWind=<0..1>` — ветер замера (по умолчанию штиль), `-BenchStrike=<с>` — задержка подсечки (0,35 с — рефлекс человека), `-BenchTrace` — рыба у поверхности 30 раз в секунду (`BENCH trace`: высота рта над водой, погружение, скорость, сила лески, угол удилища — как она выходит из воды), `-BenchHour=<ч>` — час суток замера (9 по умолчанию, игра открывается в 5,5), `-BenchWait=<с>` — сколько ждать дикую рыбу в случае `wild:<с>` (рыба к наживке не подкладывается, ловля как в игре; 180 с), `-BenchPath` — путь снасти в забросе и вынимании, `-CastTune=Start,Raise,RaiseTime,Follow,LayAfter,LayTime` — другие числа маха без пересборки, `-BenchDirect` — рыба сразу на крючке, `-BenchShots` — кадры от первого лица `Saved/Bench_*.png` (вынимание, рыба в руке), `-BenchSide` — камера сбоку от рыбы `Saved/BenchSide_*.png` (с `-ClearWater` видно под водой); третье поле случая: `ease` — отпустить ЛКМ с 4 до 7 с боя, `light`/`heavy` — это удилище. Запускать по одному окну: несколько экземпляров роняют частоту кадров, и физика замедляется | `LakeBench.cpp` |
| `-ExposureProbe` | свободная экспозиция с ShowFlag.VisualizeHDR, для калибровки света | `LakeWeather.cpp` |
| `-ScreenshotTest` | нажимает F12 через настоящий путь ввода и проверяет, что снимок появился | `LakePreviews.cpp` |
| `-LookFrom=X,Y,Yaw,Pitch` | камера ровно в точке (мировые см, градусы), кадр `Saved/LookFrom.png` и профиль высот вперёд | `LakePreviews.cpp` |
| `-AutoStart` | сразу в игру мимо меню, без превью-режима (для проверки настоящего старта) | `LakeMenu.cpp` |
| `-BottomPreview` | дно озера: над травяной банкой, под водой среди трав, коряги, глубокое дно, тёплый залив, поверхность (`Saved/Bottom_*.png`); `-ClearWater` — ясно под водой | `LakePreviews.cpp` |
| `-VillagePreview` | деревня: сверху, улица, магазин, причал (`Saved/LakesideVillage_Air/Lane/Shop/Pier.png`); `-VillageDetails` — крыльца, фундамент, дом и сарай вблизи; `-VillageTexturePreview` — забор, сарай, дом и крыша (`Saved/VillageTextures_*.png`); `-VillageLawnPreview` — трава у двора и дороги, обзор (`Saved/VillageLawn_*.png`) и проверка, не перекрыты ли дорожки; лог `QUIET_LAKE_LAKESIDE` (постройки, столкновения причала и домов) | `LakeVillage.cpp` |

Скрипты ассетов в `Tools/`: `GenerateVillageSigns.py` — обычный python (Pillow), вывески прежней деревни (текст отражён намеренно: щит повёрнут к зрителю обратной стороной; в игре сейчас не используются), `GenerateLakeWeeds.py` — Blender для подводных трав (импорт `ImportLakeWeeds.py`); `Generate*.py` запускаются Blender (`--background --factory-startup --python …`; кроме `GenerateLifeSounds.py`, `GenerateLakeSounds.py` и `GenerateThunder.py` — это обычный `python`),
`Create*.py` и `Import*.py` — питоном редактора (`GenerateFishModels.py`/`ImportFish.py` с `QUIETLAKE_FISH=Bream,Rudd` в окружении делают только эти виды) (`CreateGrownPlants.py` готовит графы редактора растений, `QUIETLAKE_PLANTS=Pine_B,Alder_A` — только эти; выгрузить меш можно только из окна графа: `ExportGrownPlants.py` в полном редакторе (`-ExecCmds="py …"`) открывает графы, в каждом — «Экспорт» и подтверждения; после выгрузки `GeneratePlantTextures.py` (Blender) и `TunePlantMaterials.py` дают берёзе и ольхе свою кору; `GenerateShorePlants.py` (Blender) и `ImportShorePlants.py` — тростник, рогоз, осока, луговые травы, цветы и кувшинки в `Content/Plants/Shore`; `TuneFishMaterials.py` даёт готовым материалам рыб вид под водой из `FishLook.py`): `UnrealEditor-Cmd.exe C:/Fish/QuietLake.uproject -run=pythonscript -script=C:/Fish/Tools/<имя>.py`.
Готовая (купленная) модель рыбы — конвейер с тремя LOD: `PrepareMeshyLODs.py` в Blender переставляет модель (нос в начало координат, тело по +X, координата волны в красном канале вершинных цветов) и облегчает её по бюджету вида; `ImportMeshyLODs.py` запускается **в полном редакторе** (`UnrealEditor.exe … -ExecutePythonScript=`, в commandlet нет `StaticMeshEditorSubsystem`) через `ImportMeshyLODsRun.py`, импортирует LOD0 и подкладывает LOD1/2, собирает материал `M_Meshy_<Вид>`. Список видов — `QUIETLAKE_FISH`, папка источников — `QUIETLAKE_MESHY_SOURCE` (по умолчанию `Saved/AssetReview/Meshy-20261101/<вид>`), длины моделей пишутся в `meshLength` паспорта. Простой вариант без LOD — `ProcessMeshyFish.py` + `ImportTexturedFish.py`. Новый карась (Tripo, 8 декабря 2026): `PrepareCarpFish.py` в Blender джойнит 10 частей, упаковывает их UV в один атлас 4096 и облегчает до трёх LOD, план кладёт в `Tools/GeneratedFish/Meshy/CrucianAtlasPlan.json`; `BuildCarpAtlas.py` (обычный Python, Pillow + numpy) копирует исходные текстуры частей в атлас по UV пиксель в пиксель — не перезапекает, иначе чешуйные нормали теряются; `CheckCarpAtlas.py` рендерит проверку (`Saved/CarpAtlas_*.png`); `ImportMeshyLODs.py` импортирует меш с одной секцией материала (старый ассет удалить заранее), затем `MarkFishFins.py` и `AddFishSpine.py` (второй — только в полном редакторе без `-NullRHI`), `meshLength`/`mouthPoint` в паспорте пересчитать. Утка (`LakeDucks`): `PrepareBirdDuck.py` в Blender ставит купленную крякву Tripo, добавляет кости крыльев и печёт цикл гребка лапами с покачиванием корпуса и заметным шевелением крыльев (`Tools/GeneratedBirds/SKM_Duck.fbx` плюс текстуры), второй клип — бегство с машущими крыльями (`Duck_Flee`); `ImportBirdDuck.py` в полном редакторе (`UnrealEditor.exe … -ExecutePythonScript=`, **без `-NullRHI`** — иначе материал не компилируется) собирает `SKM_Duck`, `SKM_Duck_Skeleton`, `AS_Duck_Swim`, `AS_Duck_Flee`, `M_Bird_Duck`, `M_Bird_Duckling` в `/Game/Birds`; скелетные меши в питоне не имеют `set_material` — материал назначается через слоты `materials`, маскам ORM нужны `TC_MASKS` и `SAMPLERTYPE_MASKS`, а материалу — `used_with_skeletal_mesh` (иначе движок рисует утку серым). Диагностика берега/воды: `ULakeLevelLibrary::WaterAlignmentLog()` питоном редактора выводит в лог `QUIET_LAKE_ALIGN` — где фактическая кромка воды относительно сплайна, глубины у мест ловли, свежесть запечённого дна и профили берега. Уровень озера: `CreateTerrainMaterial.py` (commandlet) собирает и `M_LakeLandscape` (материал Landscape со слоями Meadow/Forest/Clay), затем `UnrealEditor.exe C:/Fish/QuietLake.uproject -ExecCmds="py C:/Fish/Tools/BuildLakeLevel.py"` — **полный редактор, именно `-ExecCmds="py …"`** (`-ExecutePythonScript` выходит сразу после скрипта, а кистям Water нужны кадры) — строит `/Game/Maps/Lake` с нуля: Landscape из `LakeMap` (`ULakeLevelLibrary`, `LakeLevel.cpp`), озеро Water по контуру берега и реки Water по ручьям, поднимает мели «островами» Water, ждёт прорезки, возвращает к дизайну всю землю, включая дно (`ULakeLevelLibrary::RebuildLandWithoutBrush()`: всё по `DesignGround`, кисть Water давала ровный профиль рельефа от берега — дно с ямами и отмелями берётся из дизайна, Landscape пересобирается уже без кисти Water), запекает высоты в `Content/Maps/LakeGround.bin` (их читает `LakeMap::Ground`; без файла — исходная формула `LakeMap::DesignGround`) и сохраняет; в логе `QUIET_LAKE_LEVEL … deepest stored point`, `… baked … camp bank`. После правки дна в редакторе — пересобрать уровень скриптом, иначе файл высот устареет. Вода (всё commandlet, по порядку): `CreateVillageWater.py` — `M_VillageWater` в `Content/Water`, копия `Water_Material` с кругами `ALakeRipples` в нормали; `TuneVillageWater.py` — экземпляры `MI_Village*` на ней (цвет и муть — числа `Absorption`/`Scattering` и сила ряби `RIPPLE_STRENGTH` в начале скрипта); `ApplyWaterMaterials.py` назначает их озеру и ручьям; `CheckVillageWater.py` проверяет карту. Вид — `-WaterPreview -WaterQuick`, круги — `-LifePreview -LifeShotsOnly`. Растительность уровня: `UnrealEditor.exe C:/Fish/QuietLake.uproject -ExecCmds="py C:/Fish/Tools/BuildLakeBiomes.py"` (полный редактор, ~7 мин) — карты биомов из `LakeMap` (деревья: пять весовых вариантов высоты на вид и случайный поворот, `vary_heights` в скрипте) (`ULakeBiomeLibrary`, `LakeBiomes.cpp`; картинки `Saved/T_Lake*Biomes.png`), генераторы, определения и наборы растений в `Content/Biomes`, генерация PCG Biome Core, проверка `QUIET_LAKE_BIOMES check`, затем растения «запекаются» в актор `LakeVegetation`: 15 видов остаются HISM, а семь деревьев — `UInstancedSkinnedMeshComponent` с Dynamic Wind (лог `QUIET_LAKE_BIOMES dynamic wind trees: …`), а акторы Biome Core с их кэшами (~170 МБ) в уровень не сохраняются; `QUIETLAKE_BIOMES_ONLY=ReedBelt,PineForest` — только эти биомы. После пересборки уровня (`BuildLakeLevel.py`) запускать снова. Скелетные деревья для Dynamic Wind: `Tools/CreateLakeWindSettings.py` (commandlet) собирает пресет `/Game/Plants/PV/Wind/DA_LakeTreeWindSettings` из штатного `DefaultTreeWindSettings` — отклик ствола 6, ветвей 3, stiffness compensation 1,15; `Tools/ExportWindTrees.py` (полный редактор, `-ExecCmds="py …"`) выгружает все семь `PV_*` с этим пресетом в `/Game/Plants/PV/Wind` и создаёт (или переиспользует) `DA_Wind_*`; после него — пересборка биомов. Генерация PCG из Python в 5.9 идёт через `ULakeBiomeLibrary::GeneratePCGComponent` (`GenerateLocal` помечен ScriptNoExport). Облака: `GenerateCloudNoise.py` (Blender) — бесшовные 3D-шумы в `Tools/GeneratedClouds`, `ImportCloudNoise.py` — объёмные текстуры `Content/Weather/Noise`, `CreateCloudMaterial.py` — материал `M_LakeClouds`. Купленные деревья (ива, дуб): `PrepareTrees.py` в Blender ставит дерево комлем в начало координат и задаёт высоту, `PrepareTreeFoliage.py` в Blender заменяет комки кроны листовыми карточками и рисует текстуры листьев (проверочный рендер `Saved/TreeRender_*.png`), `ImportTrees.py` (commandlet) импортирует их Nanite-мешами в `Content/Plants/Trees`; источники распаковываются в `Saved/TreeAssets`.
Рыбак (MetaHuman + своя одежда), по порядку: `CreateFisherMetaHuman.py` — **в полном редакторе** (`UnrealEditor.exe … -ExecutePythonScript=`; нужны MetaHuman Creator Core Data из лаунчера и вход в Epic для облачного рига и текстур; флаги `QUIETLAKE_MH_PRESET=Bruce`, `QUIETLAKE_MH_CLOUD=1`, `QUIETLAKE_MH_BUILD=1`, `QUIETLAKE_MH_EXPORT=1`) создаёт `MH_Fisher` (лицо из пресета, тело 180 см), собирает `Content/Characters/MetaHumans/Fisher` и выгружает FBX тела и головы в `Saved/FisherBody`; `GenerateFisherClothes.py` (Blender, аргументы — эти два FBX и папка) шьёт по телу ватник со стоячим воротником, свитер с горлом, штаны, сапоги и кепку (`Fisher_Outfit.fbx`, `Fisher_Cap.fbx`, кадры `Saved/FisherClothes_*.png`); `GenerateFisherTextures.py` (Blender) — текстуры ткани в `Tools/GeneratedFisher`; `CreateFisherMaterials.py` — `M_Fisher_Cloth` и `MI_Fisher_*`; `ImportFisherOutfit.py` (commandlet) — `SKM_Fisher`, `SKM_Fisher_Cap`, LOD и материалы. Если в Creator поменять лицо или причёску — пересобрать (`QUIETLAKE_MH_BUILD=1 QUIETLAKE_MH_EXPORT=1`) и повторить три последних шага, чтобы кепка и ворот сели по новой голове.

## Код (`Source/QuietLake`)

- `LakeGame.h/.cpp` — рыбак `ALakeCharacter` (заброс, поклёвка, подсечка, вываживание, вынимание рыбы,
  и его вид: тело — `SKM_Fisher` (кисти и одежда на скелете MetaHuman, совместимом с манекеном, — клипы
  манекена и IK рук `FisherAnim` работают как раньше); `CreateFisherOutfit` берёт лицо и пряди из собранного
  `BP_MH_Fisher` (лицо со своим `ABP_Face` копирует позу тела) и надевает кепку; от первого лица они не
  рисуются для самого рыбака (`SetOwnerNoSee`), на выделенном сервере не создаются; проверка — `-FisherPreview`;
  поза удилища), `ALakeEnvironment` (объявление), `ALakeGameMode`.
- `LakePreviews.cpp` — сценарии `-LakePreview`, `-BitePreview`, `-LandPreview`.
- `LakeBench.cpp` — стенд `-FishingBench`: замер заброса, поклёвки и вываживания (`ALakeCharacter::RunFishingBench`).
- `LakeRods.cpp` — три удочки рыбака (`ALakeCharacter::Rods`: чехол, руки, рогатка, земля; снасть удочки на рогатке ловит сама, рыба выбирает снасть по `ALakeFish::TargetRig`) и чехол (на спине / на земле, открыт): серверные запросы и локальный интерфейс владельца — призрак (B, R 2 с), подсказка над чехлом (колесо, F), окно чехла. Вид чехла и призрака — `LakeRodCase.h/.cpp` (`ALakeRodCase`, `ALakeGhost`); окно и подсказки рисует `LakeHUD.cpp`. Модели — `GenerateTackleModels.py`/`ImportTackle.py` с `QUIETLAKE_TACKLE=RodCase,RodCaseLid,RodCaseStrap,RodPacked_Light,RodPacked_Medium,RodPacked_Heavy`.
- `LakeHUD.h/.cpp` — экран: карточка статуса, полосы натяжения и заброса, погода, панель F3.
- `LakeRod.h/.cpp` — удочка только для вида (`ALakeRod`): физическое удилище (цепочка с упругостью),
  физическая основная леска (ветер, вода), физический поплавок, дробь, крючок, рыба на леске. Считается на каждой машине из реплицируемого состояния рыбака
  (`FRodInput`), по сети не передаётся. В первый момент взятия (`Bite`) крючок опускается на 12 см и возвращается за 0,35 с (`BiteDipStart`) — кивок, чтобы поклёвка читалась на дистанции.
- `LakeFishTools.h/.cpp` — инструмент редактора `ULakeFishTools::MarkFishFins`: находит плавники модели и пишет их в цвет вершин (`Tools/MarkFishFins.py` для всех `SM_Fish_Meshy_*`; после переимпорта модели запускать снова, затем `Tools/AddFishSpine.py`).
- `LakeSwimmer.h/.cpp` — физическое тело рыбы (`FLakeSwimmer`: шесть свободных точек, мышцы в суставах, вода держит бок рыбы, вес, поверхность, леска за рот, `SteerTo` — куда гнуться); это рыба на крючке (`FLakeFishFight::MoveHooked`, `HangOnLine`), модель гнётся по нему материалом (Custom Primitive Data 5..12, `Tools/AddFishSpine.py` для `M_Meshy_<Вид>`); `-SwimDebug` — строки `SWIM` в логе. Стенд — `LakeSwimLab.h/.cpp` (`SwimLab.cmd`, автопрогон `-SwimLabAuto`), тест — `LakeSwimmerTest.cpp` (`QuietLake.Prototype.Swimmer`). Описание — WORLD.md, «Опытный стенд физического плавания».
- `LakeFish.h/.cpp` — рыба: паспорта видов (`FFishSpeciesInfo`, читаются из `Content/LiveFish/Species/*.json`, описание полей — README.md там же; новый вид — новый файл, код видов по именам не различает), походка (`FFishGait`), наживки, поклёвки (`NextBiteStep`: рыба решает каждый шаг, возвращается после промаха), плавание (`Move`: повороты дугой, сглаженное желание), стая, распорядок, сглаживание на клиентах (`FFishNetSmoothing`); состояние поклёвки — `FFishAtBait` (`AtBait`). Наживку рыба замечает зрением до 3,5 м (`ALakeFish::NoticeBait`: меньше ночью, в траве, позади и выше/ниже 1,5 м) и запахом до `scentRadius` (1,5–4,2 м; работает и в темноте, и в траве, но только в своём слое), берёт большее из двух; тест `QuietLake.Fishing.BaitFound`. Добычу хищник выбирает с поправкой на усталость, а шанс поимки выше у утомлённой рыбы (`ScoreHabitat`, `LookForPrey`, `UpdateStrike`). Тесты обращаются к закрытому состоянию рыбы только через публичные `Test…()` (при `WITH_DEV_AUTOMATION_TESTS`), без `friend`.
- `LakeFishFight.h/.cpp` — рыба на леске, часть рыбы (`ALakeFish::Fight`, `GetFight()`): бой (`UpdateFightMotion`, `ChooseFightTarget`, рывки, прыжок, последний рывок у берега, `ReadyToLand`, крючок `HookGrip`) и тело на крючке (`MoveHooked`, `HangOnLine`, `ImmersionAt`, `FLakeSwimmer` в поле `Swim`).
  Здесь же общие перечисления, включая `EFishingState`.
- `LakeFood.h/.cpp` — естественный корм пруда: планктон, насекомые, мотыль, растения (`FLakeFoodField`: что где есть, выедание и отрастание; глубина планктона по времени суток; водоросли на светлых мелководьях до 1,5 м); рыба выбирает корм по рациону паспорта (`diet`).
- `LakeWater.h/.cpp` — вода по глубине: расслоение и скачок температуры, кислород (застойное дно, трава ночью), где рыба может жить (`oxygenMin` в паспорте); `TempAt` — температура с прогревом мелководья, `TempComfort` — насколько вода нравится виду (используется при выборе места).
- `LakeWaves.h/.cpp` — волны от ветра на озере Water: `ULakeWaveGenerator` (постоянный набор волн Гёрстнера, от ветра меняются только высоты) и `ULakeWaves` (подсистема мира: волны в такт погоде на сервере и клиентах, серверное время волн; `SurfaceAt` — высота воды в точке для поплавка, лески и рыбы на крючке).
- `LakeRipples.h/.cpp` — живые волны у игрока: волновое уравнение на сетке вокруг камеры (`FLakeRippleSim`), источники — рыба у поверхности, поплавок, дождь (`ALakeRipples`), высоты уходят в материал воды текстурой.
- `LakeLife.h/.cpp` — «Live Fish»: стаи, малёк, хищники, знаки на воде, испуг от заброса и шагов и птиц (`Disturb`, `UpdateWaterFright`), замеры плавания, панель F3; в `QUIET_LAKE_LIFE` — средние голод и силы по видам и сколько рыб на кормовом месте.
- `LakeBirds.h/.cpp` — три стаи птиц-силуэтов над озером: круги и низкие проходы над водой по общему для сервера и клиентов расписанию (`LakeBirds::Swoop`, лог `QUIET_LAKE_BIRDS`).
- `LakeDucks.h/.cpp` — пять семей уток на пяти дорожках у лагеря, в западном заливе, у кувшинок и посреди озера: мама и 3–4 утёнка (всего 24 птицы, 19 утят), круги по карте (`LakeDucks::Lanes`), утята идут за мамой цепочкой и различаются размером (0,21–0,27 против 0,55, тёмный пух), покачивание на волнах `ULakeWaves::SurfaceAt`, кольца `ALakeRipples::Splash`, цикл гребка `AS_Duck_Swim` с шевелением крыльев; испуг (`FrightenAt`, `FrightenFromShore`) от рыбака ближе 14 м и от низкого прохода птиц — бегство 5,5 с на 3 м/с с клипом `AS_Duck_Flee`; только вид, на выделенном сервере не создаются (лог `QUIET_LAKE_DUCKS`). Модель — Tripo, подготовка `Tools/PrepareBirdDuck.py` (Blender), импорт `Tools/ImportBirdDuck.py` (`/Game/Birds`).
- `LakeMap.h/.cpp` — форма озера (SDF), глубины, рельеф дна (ямы, широкие поднятия и впадины, мягкий шум — без ступенек), места рыбалки, зоны; разметка деревни `Village()` и её мостовых `VillagePaved()`.
- `LakeVillage.h/.cpp` — `ALakeVillage`: деревня у озера по разметке `LakeMap::Village()` из готовых моделей `Content/Village/Lakeside` (дома `SM_House01…08`, магазин `SM_Shop`, избушка, сараи и навесы, заборы с воротами, причал, огороды, дрова, бельё, цветы, камни, тростник; подготовка — `Tools/PrepareVillageAssets.py`/`RebakeVillageAssets.py` в Blender, импорт — `Tools/ImportVillageAssets.py` в полном редакторе через `-ExecutePythonScript=`); дома на каменных подушках, улицы и тропинки. Нарисованных вывесок с 10.11 нет (`M_SignText` и `T_Sign_*` в `Content/Village` остались без применения). Превью `-VillagePreview`.
- Подводные травы дна — `Tools/GenerateLakeWeeds.py` (Blender) и `Tools/ImportLakeWeeds.py` (материал `M_WeedBlades` в `/Game/Plants/Weeds`); расставляет их `ALakeEnvironment` по глубине и `LakeMap::WeedAmount` (лог `QUIET_LAKE_WEEDS`), там же старые деревья, кучи брёвен и камни на дне.
- `Tools/CreateTerrainMaterial.py` для подводного дна требует текстуры Fab `/Game/Fab/Megascans/Surfaces/Silty_Soil_pjDrX0` и `Beach_Pebbles_udsicdffw` (Content/Fab в gitignore: на новой машине поставить оба набора через Fab, 4K, бесплатные).
- `LakeBottom.h/.cpp` — подводные заросли и донный реквизит: детерминированная раскладка `LakeBottom::DefaultLayout()` (сид 29112026) по зонам `LakeMap::WeedAmount` и мелководьям, травами/галькой/корягами; HISM-компоненты ставит `ALakeEnvironment::BeginPlay`; тест `QuietLake.World.BottomBeds`.
- `LakeEnvironment.cpp` — построение мира: рельеф (без Landscape), мостки, лодки, кладки, колья, лагерь, свет, звуки; коряги и валежник (сухие деревья `SM_PV_Snag_*` по `LakeMap::Snags`) и кувшинки по гнёздам `LakeMap` (они плавают, Biome Core их не ставит). Леса, кусты, тростник и травы — в уровне (`LakeVegetation`, `Tools/BuildLakeBiomes.py`). На уровне с Landscape и Water (`/Game/Maps/Lake`) свой рельеф и плоскость воды не строит.
- `LakeBiomes.h/.cpp` — `ULakeBiomeLibrary`: какой биом где (`BiomeAt`, правила по `LakeMap`), карты биомов для Biome Core, запекание растений (15 HISM + 7 скелетных деревьев Dynamic Wind), запись свойств блюпринтов Biome Core текстом; `GeneratePCGComponent` — обход ScriptNoExport у `GenerateLocal`.
- `LakeWindTest.h/.cpp` — диагностический актор `ALakeWindTest` для `-WindTest`: три берёзы `SK_PV_Birch_A_Wind` с провайдером `DA_Wind_Birch` перед камерой и четыре кадра `Saved/WindTest_<i>.png`.
- `LakeLevel.h/.cpp` — инструмент редактора `ULakeLevelLibrary` для `Tools/BuildLakeLevel.py`: Landscape из `LakeMap`, контур берега, озеро и реки Water, замер прорезки; `RebuildLandWithoutBrush()` ставит по дизайну всю землю, включая дно (кисть Water давала ровный профиль от берега).
- `LakeWeather.h/.cpp` — время суток, погода, экспозиция, туман, состояние воды, условия клёва.
- `LakeMenu.h/.cpp` — главное меню и `ALakePlayerController`; `FisherAnim.h/.cpp` — анимация рыбака.
- Свободная камера для осмотра карты (только Development, временно): клавиша 8 у `ALakeCharacter` — WASD/QE, Shift ×3 (`FlyCamera`/`FlyUp`/`FlyBoost` в `Config/DefaultInput.ini`).
- `LakeFishingTest.cpp` — автотесты.

## Устройство

- Сервер решает всё: рыбы, погода, поклёвки, улов. Клиенты получают состояние и анимируют сами
  (удочку, поплавок, рыбу на леске, знаки на воде).
- Цикл ловли — `EFishingState`: `Idle` → `Waiting` (наживка в воде) → `Bite` (рыба держит наживку,
  время на подсечку) → `Fight` → `Landing` (рыба на леске в воздухе, засчитывается в руке).
  `bRetrieving` — снасть поднимается из воды в состоянии `Waiting`. Заброс маятником: `bCharging` — ЛКМ зажата, пальцы отпускают грузило, снасть качается под кончиком,
  удилище поднимается и подаётся вперёд (`ALakeRod::CastTuning`, время — `CastClock` по симуляции); чем дольше держать, тем дальше;
  отпускание (`DoCast`) — удилище опускается, `bRigFlying` — снасть ложится по физике; приводнение — по симуляции сервера
  (`OnRigLanded`). ЛКМ после заброса — вытаскивание (`StartRetrieve`, `bRetrieveReturns`), ПКМ — подсечка
  (`Strike`). Мышь ведёт удилище и камеру (`MoveRodAxis`); ловля оснастки рукой — `bRigInHand`. Вес удилища (`ERodKind`, `RodHeft`) замедляет
  и смягчает все движения.
- Вываживание: леска не тянется, сила на рыбу — от кончика несогнутого удилища (`LoadOnFish`, `LineLoad`), пружинят бланк и руки,
  и только поперёк удилища (`LineSpring`). `UpdateRodHands`: ЛКМ поднимает удилище от наведения до `RodTopElevation`, пока поворачивающая
  его нагрузка с учётом изгиба (`HandLoad`) меньше предела рук (`HandLiftLimit`: ровная тяга `HandPullForce`, у рыбы над водой — рывок до `HandHeaveForce`
  на запасе `HeaveReserve`, ~3 с); сильная рыба утягивает удилище вниз, `RodLift` может уйти ниже нуля. Уставшую рыбу, которую не вытащить рывком,
  ведут к мели (`bLeadAshore`, подсказка 10) и берут рукой — в воде на мели или на берегу (`UpdateLanding`).
  Сценария подъёма нет: `Landing` начинается, когда всё тело рыбы вышло из воды (`BodyInWater`), и рыба висит на той же пружине
  (`UpdateLiftedFish`, в симуляции удилища — `bFishOut`); с мели у ног её берут рукой (`TakeInHand`). Прочность лески, крючка и удилища —
  `FLakeTackle` (`TackleOf`): бой проигрывается по слабому звену. Рыба на крючке — `UpdateFightMotion` решает (первый рывок,
  тяга против лески и в глубину, упор в передышках, усталость), `MoveHooked` двигает её физическим телом `FLakeSwimmer`. Сход на слабине зависит от того, как сидит крючок (`HookGrip`);
  самозасечка без подсечки — в `ResolveHook`. Настраивать по стенду `-FishingBench`.
- Рыба видна игроку в радиусе 150 м (`NetCullDistance`), вдали её симуляция грубее.
- Новые превью: добавить ветку в `ALakeCharacter::RunPreviews` (или `RunPreview` у нужного актора)
  и флаг в список пропуска меню в `LakeMenu.cpp`.
