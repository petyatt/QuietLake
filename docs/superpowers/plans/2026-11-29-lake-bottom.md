# Дно озера как у настоящего озера — план работ

> **For agentic workers:** REQUIRED SUB-SKILL: Use subagent-driven-development (recommended) or executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Сделать подводную часть озера похожей на настоящий лесной водоём: светлый илисто-галечный грунт с каустикой, густые заросли подводных трав до поверхности, донный реквизит и чуть более зелёная прозрачная вода — так, как это видно с берега и мостков на глубине 0,5–1,5 м и на превью.

**Architecture:** Три независимых слоя поверх существующего мира: (1) подводные слои и каустика в процедурном материале дна (`Tools/CreateTerrainMaterial.py` → `M_LakeLandscape`/`M_TerrainScanned`); (2) детерминированная раскладка зарослей и реквизита в новом модуле `Source/QuietLake/LakeBottom.*`, которую `ALakeEnvironment::BeginPlay` превращает в HISM-компоненты; (3) подстройка цвета воды в `Tools/TuneVillageWater.py`. Всё проверяется кадрами превью до/после, замерами читаемости поплавка, FPS и автотестами.

**Tech Stack:** UE 5.9 (C++), Python для редактора UE, Blender для трав, MCP-инструменты редактора (Fab, Python, уровни), PowerShell/Git Bash для сборки и запусков.

**Spec:** `docs/superpowers/specs/2026-11-29-lake-bottom-design.md`

## Global Constraints

- Только бесплатные ассеты Fab (правило проекта); платные не ставим.
- Коммитить только по просьбе пользователя. Задачи ниже меняют файлы, но не коммитят их без просьбы.
- Сборка: `C:\Games\UE_5.9\Engine\Build\BatchFiles\Build.bat QuietLakeEditor Win64 Development -Project=C:/Fish/QuietLake.uproject -WaitMutex`; перед сборкой редактор закрыть (DLL занята).
- Тесты: `UnrealEditor-Cmd.exe C:/Fish/QuietLake.uproject -ExecCmds="Automation RunTests QuietLake;Quit" -unattended -nopause -nosplash -NullRHI`; прогонять дважды, результат — строки `Test Completed`.
- Мир `/Game/Maps/Lake`; `LakeMap::SurfaceZ = -25`; глубина воды = `LakeMap::Depth(X,Y)` см.
- Приёмка глубины: полоса 0,5–1,5 м обязательна; 1,5–2,0 м — по возможности, без потери читаемости поплавка.
- Читаемость поплавка: контраст антенны с водой падает не больше чем на ~15 % (кадры + скрипт), плюс глазами пользователя.
- FPS: падение не больше 10 % от базовой линии (замер `-ScenePreview=Camp -SceneWind=0.5 -csvGpuStats … CSVProfile Frames=140`).
- Автотесты: 38 из 38 дважды после каждой задачи, которая меняет C++.
- Документация на русском; комментарии в коде — по-английски, коротко.
- MCP-сервер редактора на `127.0.0.1:8000/mcp`; Fab-инструменты работают, пока редактор открыт и пользователь залогинен.
- Контент Fab (`Content/Fab/...`) в git не попадает (gitignore) — ставится заново на другой машине.

## Review Focus

1. **Трава и реквизит в клиренсах мест ловли и в дорожках заброса** — тест `BottomBeds` проверяет `LakeMap::SpotAmount(P) <= 0.2` для каждого инстанса.
2. **Растения висят в воздухе или утоплены в дно на склонах** — тест проверяет `|Position.Z - LakeMap::Ground(P)| <= 10` см и глубину 25–260 см.
3. **Пропавшие текстуры Fab / неверные пути** — скрипт материала падает с понятной ошибкой (`RuntimeError('Missing texture …')`), задача 1 фиксирует фактические пути и проверяет загрузку.
4. **Вода стала настолько прозрачной, что пропал поплавок** — задача 7 меряет контраст на кадрах до/после; при падении >15 % числа откатываются.
5. **Просадка FPS от тысяч инстансов** — тест ограничивает суммарное число инстансов, задача 8 сверяет FPS до/после.
6. **Каустика светится ночью и в дождь** — задача 3 проверяет кадр ночью (каустики нет) и днём (есть), каустика завязана на `Sunshine`/`Daylight`/`Rain` из `MPC_Weather`.

---

### Task 1: Ассеты Fab, эталонные кадры и базовые замеры

**Files:**
- Create: `Saved/References/LakeBottom/` (уже есть — референсы), `Saved/Bottom/` (кадры и замеры; в git не попадает)
- Modify: ничего в проекте (только Content через Fab)
- Test: проверка ассетов скриптом в этой же задаче

**Interfaces:**
- Consumes: Fab-инструменты MCP `FabToolset.FabToolset.InstallFabListing`, `SearchFabListings`.
- Produces: точные пути текстур дна (`/Game/Fab/Megascans/Surfaces/<набор>/...`) для задачи 2; базовые кадры/замеры для задач 2–8; имена файлов-эталонов: `Saved/Bottom/before_Bottom_*.png`, `Saved/Bottom/before_Water_*.png`, `Saved/Bottom/before_Scene_Shore.png`, `Saved/Logs/Bottom_Before.log`, `Saved/Logs/Water_Before.log`, `Saved/Logs/Scene_Before.log`, `Saved/Logs/FPSCamp_Before.log`, `Saved/Logs/BenchRead_Before.log`, `Saved/Bench/Bench_*.png` (кадры с поплавком).

- [ ] **Step 1: Закрыть редактор, снять эталонные кадры превью**

```powershell
& "C:\Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe" C:/Fish/QuietLake.uproject /Game/Maps/Lake -game -windowed -ResX=1280 -ResY=720 -BottomPreview -ClearWater -nosound -log=Bottom_Before.log
& "C:\Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe" C:/Fish/QuietLake.uproject /Game/Maps/Lake -game -windowed -ResX=1280 -ResY=720 -WaterPreview -WaterQuick -nosound -log=Water_Before.log
powershell -ExecutionPolicy Bypass -File C:\Fish\Tools\PreviewScene.ps1 -View Shore
```

Expected: в `Saved/` появились `Bottom_*.png`, `Waves_*.png`, `Scene_Shore.png`; логи закрылись без фатальных ошибок.

- [ ] **Step 2: Снять кадры с поплавком и замер читаемости**

```powershell
& "C:\Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe" C:/Fish/QuietLake.uproject /Game/Maps/Lake -game -windowed -ResX=1280 -ResY=720 -FishingBench -BenchCases=cast:1.5,perch:0.7,crucian:0.8 -BenchRead -BenchShots -nosound -log=BenchRead_Before.log
```

Expected: строки `BENCH read` и `BENCH result` в логе, кадры `Saved/Bench_*.png`.

- [ ] **Step 3: Снять базовый FPS у лагеря**

```powershell
& "C:\Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe" C:/Fish/QuietLake.uproject /Game/Maps/Lake -game -RenderOffscreen -unattended -nosound -windowed -ResX=2560 -ResY=1440 -ScenePreview=Camp -SceneWind=0.5 -csvGpuStats -ExecCmds="r.VSync 0,t.MaxFPS 0,r.ScreenPercentage 100,r.Nanite.ProgrammableRaster 1,CSVProfile Frames=140" -log=FPSCamp_Before.log
```

Expected: `Saved/Profiling/CSV/Profile(*).csv` и лог; записать средний FrameTime в комментарий задачи (например, в `Saved/Bottom/baseline.txt`).

- [ ] **Step 4: Скопировать эталонные кадры в одну папку**

```powershell
New-Item -ItemType Directory -Force C:\Fish\Saved\Bottom | Out-Null
Get-ChildItem C:\Fish\Saved\Bottom_*.png, C:\Fish\Saved\Waves_*.png, C:\Fish\Saved\Scene_Shore.png, C:\Fish\Saved\Bench_*.png | ForEach-Object { Copy-Item $_.FullName ("C:\Fish\Saved\Bottom\before_" + $_.Name) -Force }
"FrameTime baseline: <число из Step 3>" | Set-Content C:\Fish\Saved\Bottom\baseline.txt
```

Expected: папка `Saved/Bottom/` содержит `before_*.png` (включая `before_Bench_*.png`) и `baseline.txt`.

- [ ] **Step 5: Открыть редактор и поставить два набора текстур**

```powershell
Start-Process "C:\Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList "C:/Fish/QuietLake.uproject"
```

Дождаться MCP-сервера (`Get-NetTCPConnection -LocalPort 8000 -State Listen`), затем вызвать через MCP по очереди:
`FabToolset.FabToolset.InstallFabListing` с `ListingId=49d69b88-25a0-4ee0-92fc-4cc6bbe4c00e` (Silty Soil), `AssetFormat="gltf"`, `Title="Silty Soil"`;
`FabToolset.FabToolset.InstallFabListing` с `ListingId=9f06d2c3-7986-4b5b-93b4-533e90281649` (Beach Pebbles), `AssetFormat="gltf"`, `Title="Beach Pebbles"`;
если у набора несколько файлов — `status: choose-file`, спросить качество у пользователя и повторить с нужным `fileId`.

Expected: ответы `handed-to-editor`/`already-in-progress`; скачивание идёт в редакторе.

- [ ] **Step 6: Дождаться импорта и записать фактические пути текстур**

Опрашивать `Content/Fab/Megascans/Surfaces` (или соседние папки Fab) до появления новых наборов; затем вывести пути текстур через MCP Python:

```python
import unreal
paths = []
for root in ['/Game/Fab/Megascans/Surfaces', '/Game/Fab']:
    paths += [a.get_path_name() for a in unreal.EditorAssetLibrary.list_assets(root, recursive=True, include_folder=False) if 'Silty' in a.get_path_name() or 'Beach_Pebbles' in a.get_path_name()]
paths
```

Expected: пути вида `/Game/Fab/Megascans/Surfaces/<Набор>/High/<id>_tier_1/Textures/T_<id>_4K_B|N|ORM` (как у Uncut Grass / Mossy Forest Floor). Записать оба пути и идентификаторы в `Saved/Bottom/textures.txt`.

- [ ] **Step 7: Проверить, что текстуры грузятся**

```python
import unreal
b = unreal.load_asset('/Game/Fab/Megascans/Surfaces/.../T_..._B')  # точный путь из Step 6
{'blue': b is not None, 'size': b and b.blueprint_get_size_x()}
```

Expected: `True` и ненулевой размер у B/N/ORM всех трёх суффиксов обоих наборов. Если раскладка другая — привести её к виду `SURF + '<Набор>/High/<id>_tier_1/Textures/'` скриптом-одноразовиком и повторить проверку.

- [ ] **Step 8: Закрыть редактор**

Закрыть окно редактора (штатно), дождаться выхода процесса.

Expected: процесса `UnrealEditor` нет, MCP-сервер погас.

---

### Task 2: Подводный грунт в материале дна

**Files:**
- Modify: `Tools/CreateTerrainMaterial.py` (словарь `LAYERS`, функция `build`, HLSL `weights`/`color`/`normal`/`rough`)
- Create: `Saved/read_bottom.py` (замер кадров; вне git)
- Test: `Saved/read_bottom.py` по кадрам до/после

**Interfaces:**
- Consumes: пути текстур из Task 1 (`Saved/Bottom/textures.txt`); константа воды `Z = -25`.
- Produces: обновлённые `M_LakeLandscape` и `M_TerrainScanned`; лог-маркер `QUIET_LAKE_TERRAIN_MATERIAL_READY`; кадры `Saved/Bottom/after_substrate_*.png`.

- [ ] **Step 1: Написать замер `Saved/read_bottom.py`**

Скрипт на PIL: берёт две картинки (before/after) одинакового размера, считает по нижней половине кадра среднюю яркость V и среднюю насыщенность/тон в HSV, печатает `BOTTOM before=(V,H,S) after=(V,H,S) deltaV=…`.

- [ ] **Step 2: Дополнить `LAYERS` двумя наборами**

В `Tools/CreateTerrainMaterial.py` добавить в `LAYERS`:
`'S': (SURF + '<Silty Soil папка из Task 1>', '<id>', 180.0)` и `'P': (SURF + '<Beach Pebbles папка>', '<id>', 140.0)`.
Плитки — свободный выбор строителя, но ил крупнее гальки.

- [ ] **Step 3: Добавить подводную смесь в HLSL цвета**

В `build` в `color_code`: вычислить `float underwater = smoothstep(8.0, 45.0, -25.0 - P.z);` (ниже уреза воды), `float deep = saturate(((-25.0 - P.z) - 40.0) / 260.0);`, `float pebble = saturate((n - 0.45) * 2.0);` (шум `n` уже есть в weights — передать его в color или пересчитать), и вставить после смеси слоёв:
`float3 bed = lerp(S, P, pebble) * lerp(1.0, 0.72, deep); bed *= lerp(1.0, 0.85, 0.35 * deep); c = lerp(c, bed, underwater);`
Для N/ORM-кода: те же маски, нормали `n = lerp(n, normalize(lerp(SN, PN, pebble)), underwater)`, `rough = lerp(rough, lerp(SR, PR, pebble) * 0.9, underwater)`.

- [ ] **Step 4: Прогнать сборку материала**

```powershell
& "C:\Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" C:/Fish/QuietLake.uproject -run=pythonscript -script=C:/Fish/Tools/CreateTerrainMaterial.py -unattended -nosplash -NullRHI -log=TerrainMaterial.log
```

Expected: `QUIET_LAKE_TERRAIN_MATERIAL /Game/Materials/M_TerrainScanned`, `… M_LakeLandscape`, `QUIET_LAKE_TERRAIN_MATERIAL_READY`.

- [ ] **Step 5: Снять кадры после и сравнить**

```powershell
& "C:\Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe" C:/Fish/QuietLake.uproject /Game/Maps/Lake -game -windowed -ResX=1280 -ResY=720 -BottomPreview -ClearWater -nosound -log=Bottom_Substrate.log
Copy-Item C:\Fish\Saved\Bottom_*.png C:\Fish\Saved\Bottom\ -Force
Get-ChildItem C:\Fish\Saved\Bottom_*.png | ForEach-Object { Copy-Item $_.FullName ("C:\Fish\Saved\Bottom\after_substrate_" + $_.Name) -Force }
python C:\Fish\Saved\read_bottom.py C:\Fish\Saved\Bottom\before_Bottom_1.png C:\Fish\Saved\Bottom\after_substrate_Bottom_1.png
```

Expected: дно в кадре светлее и уходит от коричневой глины (V выше, тон ближе к жёлто-зелёному); кадр без «плавающих» текстур и швов.

- [ ] **Step 6: Записать числа замера в отчёт задачи**

Сохранить вывод `read_bottom.py` в `Saved/Bottom/substrate.txt`.

Expected: файл с двумя строками before/after и дельтами.

---

### Task 3: Каустика на дне

**Files:**
- Modify: `Tools/CreateTerrainMaterial.py` (HLSL цвета, узлы `MPC_Weather`: `Sunshine`, `Daylight`, `Rain`)
- Test: кадры днём/в пасмурно/ночью + `Saved/read_caustics.py`

**Interfaces:**
- Consumes: материал и слои из Task 2.
- Produces: каустика в Base Color; кадры `Saved/Bottom/after_caustics_*.png`; замер `Saved/Bottom/caustics.txt`.

- [ ] **Step 1: Добавить в материал коллекционные параметры**

Рядом с существующим узлом `Wetness` создать `MaterialExpressionCollectionParameter` для `Sunshine`, `Daylight`, `Rain` из `/Game/Weather/MPC_Weather` и передать их входами в custom-узел цвета.

- [ ] **Step 2: Написать каустику в HLSL**

В `color_code` после подводной смеси:
`float2 cuv = P.xy / 110.0; float t = Time * 0.35; float c1 = 0.5 + 0.5 * sin((cuv.x + sin(cuv.y * 1.7 + t)) * 8.0 + t); float c2 = 0.5 + 0.5 * sin((cuv.y + sin(cuv.x * 1.3 - t * 1.2)) * 9.0 - t); float caustic = pow(saturate(c1 * c2), 3.0); c += float3(0.55, 0.6, 0.42) * caustic * underwater * (1.0 - deep) * Sun * (1.0 - RainAmount);`
где `Sun = Sunshine` (или `Sunshine * Daylight`), сила подобрана так, чтобы днём пятна читались, ночью и в дождь — нет. Входы `Time`, `Sun`, `RainAmount` — новые входы custom-узла.

- [ ] **Step 3: Пересобрать материал**

Команда из Task 2 Step 4, лог `TerrainCaustics.log`.
Expected: те же маркеры, без ошибок компиляции шейдера (ошибки видны в логе как `LogMaterial: Error`).

- [ ] **Step 4: Снять кадры днём, вечером и ночью**

```powershell
& "C:\Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe" C:/Fish/QuietLake.uproject /Game/Maps/Lake -game -windowed -ResX=1280 -ResY=720 -BottomPreview -ClearWater -nosound -log=Bottom_Caustics.log
& "C:\Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe" C:/Fish/QuietLake.uproject /Game/Maps/Lake -game -windowed -ResX=1280 -ResY=720 -NightPreview -nosound -log=Bottom_Night.log
```

Expected: днём в кадрах дна есть светлые полосы/пятна; ночью дно не светится (кадр тёмный).

- [ ] **Step 5: Замерить контраст каустики**

`Saved/read_caustics.py` на PIL: стандартное отклонение яркости по ROI дна днём и ночью, печатает `CAUSTICS day_std=… night_std=… ratio=…`.

Expected: `day_std` заметно больше `night_std` (день/ночь ≥ 2). Записать в `Saved/Bottom/caustics.txt`.

---

### Task 4: Высокие варианты подводных трав

**Files:**
- Modify: `Tools/GenerateLakeWeeds.py` (новые функции и список сборки), `Tools/ImportLakeWeeds.py` (список `PARTS`/`PLANTS`)
- Create: `Tools/GeneratedLakeWeeds/SM_Weed_RibbonTall.fbx`, `SM_Weed_PondweedTall.fbx`
- Test: проверка габаритов через MCP Python

**Interfaces:**
- Consumes: существующий пайплайн трав (Blender 5.x `F:\Programm Files\blender.exe`, импорт `-run=pythonscript`).
- Produces: меши `/Game/Plants/Weeds/SM_Weed_RibbonTall` (высота ≥ 1,8 м) и `SM_Weed_PondweedTall` (≥ 1,4 м) для задач 5–6.

- [ ] **Step 1: Добавить в `GenerateLakeWeeds.py` две функции**

`vallisneria_tall(seed)` = `tuft(seed, 22, 0.2, 1.1, 2.2, 0.028, 8, 70, (0.04,0.11,0.04), (0.09,0.21,0.08), twist=0.5)`;
`pondweed_tall(seed)` = `tuft(seed, 18, 0.18, 1.0, 1.8, 0.02, 10, 60, (0.05,0.10,0.04), (0.10,0.19,0.07), twist=0.3)`.
Добавить их в список видов, который скрипт экспортирует (рядом с существующими), имена мешей — `SM_Weed_RibbonTall`, `SM_Weed_PondweedTall`.

- [ ] **Step 2: Сгенерировать FBX в Blender**

```powershell
& "F:\Programm Files\blender.exe" --background --factory-startup --python C:\Fish\Tools\GenerateLakeWeeds.py
```

Expected: в `Tools/GeneratedLakeWeeds/` появились `SM_Weed_RibbonTall.fbx` и `SM_Weed_PondweedTall.fbx`.

- [ ] **Step 3: Импортировать и проверить габариты**

Добавить новые имена в `PARTS` в `Tools/ImportLakeWeeds.py`, затем:
```powershell
& "C:\Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" C:/Fish/QuietLake.uproject -run=pythonscript -script=C:/Fish/Tools/ImportLakeWeeds.py -unattended -nosplash -NullRHI -log=WeedsTall.log
```
Проверить через MCP Python:
```python
import unreal
out = {}
for name in ['RibbonTall', 'PondweedTall']:
    m = unreal.load_asset('/Game/Plants/Weeds/SM_Weed_' + name)
    b = m.get_bounding_box() if m else None
    out[name] = (b.max.z - b.min.z) if b else None
out
```
Expected: `RibbonTall >= 180`, `PondweedTall >= 140` (см), оба ассета с материалом `M_WeedBlades` и Nanite.

- [ ] **Step 4: Записать числа**

Сохранить вывод в `Saved/Bottom/tall_weeds.txt`.

Expected: файл с двумя высотами.

---

### Task 5: Раскладка подводных зарослей

**Files:**
- Create: `Source/QuietLake/LakeBottom.h`, `Source/QuietLake/LakeBottom.cpp`
- Modify: `Source/QuietLake/LakeEnvironment.cpp` (после `AddCampBed`, до блока уровня), `Source/QuietLake/LakeWorldTest.cpp` (новый тест)
- Test: `LakeWorldTest.cpp` — `QuietLake.World.BottomBeds`

**Interfaces:**
- Consumes: меши трав из Task 4 и существующие `/Game/Plants/Weeds/SM_Weed_*`; `LakeMap::{Depth, Ground, IsWater, SpotAmount, WeedAmount, LilyAllowed, SurfaceZ}`.
- Produces: `namespace LakeBottom`:
  - `struct FLakeBottomGroup { const TCHAR* MeshPath; TArray<FTransform> Instances; };`
  - `void BuildLayout(FRandomStream& Random, TArray<FLakeBottomGroup>& OutGroups);` — детерминированно заполняет группы (трава + реквизит, см. задачу 6); задачи 5 и 6 вместе доводят её содержимое.
  - `TConstArrayView<FLakeBottomGroup> BuildDefaultLayout();` — обёртка с фиксированным seed (для теста и `BeginPlay`).

- [ ] **Step 1: Написать падающий тест `QuietLake.World.BottomBeds` в `LakeWorldTest.cpp`**

Тест: `TArray<FLakeBottomGroup> Groups = LakeBottom::BuildDefaultLayout();` затем:
- сумма инстансов по всем группам ≥ 2400 и ≤ 9000;
- у каждой группы `MeshPath` грузится: `LoadObject<UStaticMesh>(nullptr, Group.MeshPath) != nullptr`;
- для каждого инстанса: `LakeMap::IsWater(P)`; `25 <= LakeMap::SurfaceZ - P.Z <= 260`; `FMath::Abs(P.Z - LakeMap::Ground(P.X, P.Y)) <= 10`; `LakeMap::SpotAmount(P) <= 0.2`;
- высокие травы (`SM_Weed_RibbonTall`, `SM_Weed_PondweedTall`) есть только на глубине 60–150 см и в сумме ≥ 300 инстансов;
- повторный вызов с тем же seed даёт те же количества и первую/последнюю позицию (детерминизм).

Expected: тест падает с «LakeBottom не определён» (до реализации).

- [ ] **Step 2: Прогнать тест и убедиться, что он падает**

Команда тестов с фильтром:
```powershell
& "C:\Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" C:/Fish/QuietLake.uproject -ExecCmds="Automation RunTests QuietLake.World.BottomBeds;Quit" -unattended -nopause -nosplash -NullRHI -log=BottomBeds_Fail.log
```
Expected: `Test Completed Result={Fail}` или ошибка компиляции — тест ещё не может пройти.

- [ ] **Step 3: Создать `LakeBottom.h/.cpp` с каркасом раскладки**

В заголовке — структуры и две функции из блока Interfaces (`QUIETLAKE_API`). В `.cpp` — `BuildLayout` с параметрами-константами в начале файла:
`TotalWeedBudget = 4200`, `TallShare = 0.35`, `MinDepth = 25`, `MaxDepth = 260`; раскладка трав по зонам `LakeMap::WeedAmount > 0.2` (густо) и по шуму вдоль пологих берегов (`SpotAmount <= 0.2`, `LilyAllowed`, глубина 25–150) — как в дизайне; вид по глубине: Chara/Elodea до 60 см, Grass/Hornwort 40–140, Pondweed/Ribbon 70–200, Tall-варианты 60–150.

- [ ] **Step 4: Подключить раскладку в `ALakeEnvironment::BeginPlay`**

После блока `AddCampBed(...)` (строки ~208–212) добавить: получить `LakeBottom::BuildDefaultLayout()`, для каждой группы вызвать `AddCampBed(Group.MeshPath, Group.Instances)` и залогировать `QUIET_LAKE_BOTTOM_BEDS groups %d, instances %d`.

- [ ] **Step 5: Собрать и прогнать тест**

```powershell
& "C:\Games\UE_5.9\Engine\Build\BatchFiles\Build.bat" QuietLakeEditor Win64 Development -Project=C:/Fish/QuietLake.uproject -WaitMutex
& "C:\Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" C:/Fish/QuietLake.uproject -ExecCmds="Automation RunTests QuietLake.World.BottomBeds;Quit" -unattended -nopause -nosplash -NullRHI -log=BottomBeds_Pass.log
```
Expected: `Test Completed Result={Success}`.

- [ ] **Step 6: Проверить кадрами**

```powershell
& "C:\Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe" C:/Fish/QuietLake.uproject /Game/Maps/Lake -game -windowed -ResX=1280 -ResY=720 -BottomPreview -ClearWater -nosound -log=Bottom_Beds.log
Get-Process UnrealEditor -ErrorAction SilentlyContinue
```
Expected: в кадрах видны плотные пятна зарослей на мелководье; в логе `QUIET_LAKE_BOTTOM_BEDS` с числом групп и инстансов; процесс закрылся сам.

---

### Task 6: Донный реквизит (галька, коряги, ракушки, раки)

**Files:**
- Modify: `Source/QuietLake/LakeBottom.cpp` (новые группы в `BuildLayout`), `Source/QuietLake/LakeWorldTest.cpp` (расширение теста `BottomBeds`)
- Test: тот же `QuietLake.World.BottomBeds`

**Interfaces:**
- Consumes: `BuildLayout` из Task 5; меши `/Game/Bottom/SM_BottomLog`, `SM_BottomBranch1..3`, `SM_BottomShell`, `SM_BottomCrayfish`, `SM_Pebble_FlatOval/Round/Asymmetric/Teardrop`.
- Produces: группы реквизита в `BuildLayout`; те же проверки, что и для трав.

- [ ] **Step 1: Расширить тест**

В `BottomBeds` добавить проверки: в наборе есть все три группы коряг (`SM_BottomLog`, `SM_BottomBranch*`), ракушки и раки; гальки ≥ 250 инстансов, коряг/веток 40–200, ракушек 10–80, раков 5–30; реквизит только на глубине 30–220 см и не в клиренсах (`SpotAmount <= 0.2`).

Expected: тест падает — групп реквизита ещё нет.

- [ ] **Step 2: Добавить раскладку реквизита**

В `BuildLayout` после трав: кластеры гальки у берега (глубина 30–120), коряги/ветки (80–220, у мысов и в зарослях), ракушки/раки редко (20–150, у коряг), повороты случайные, масштаб 0.6–1.0, Z = `Ground - 2`.

- [ ] **Step 3: Собрать, прогнать тест**

Команды из Task 5 Step 5.
Expected: `Test Completed Result={Success}`.

- [ ] **Step 4: Проверить кадрами**

Повторить запуск `-BottomPreview -ClearWater` (лог `Bottom_Props.log`).
Expected: видна галька, коряги и ракушки без «парения» и без мусора в местах ловли.

---

### Task 7: Цвет и прозрачность воды

**Files:**
- Modify: `Tools/TuneVillageWater.py` (`LAKE`, `RIVER`, `LAKE_SCALARS`)
- Create: `Saved/read_water.py` (замер контраста поплавка; вне git)
- Test: кадры с поплавком до/после + скрипт контраста

**Interfaces:**
- Consumes: базовые кадры `Saved/Bench/Bench_*.png` из Task 1; инстансы воды `/Game/Water/MI_Village*`.
- Produces: новые числа `MI_VillageLake/LakeLOD`; отчёт `Saved/Bottom/water.txt`.

- [ ] **Step 1: Написать `Saved/read_water.py`**

Скрипт на PIL: на двух кадрах с поплавком (до/после, одинаковое разрешение) находит яркую антенну (порог по яркости+насыщенности), берёт вокруг неё кольцо воды, считает отношение |I_tip - I_water| / I_water; печатает `WATER before=… after=… ratio=…`.

- [ ] **Step 2: Подставить новые параметры в `TuneVillageWater.py`**

`LAKE['Absorption'] = (11.0, 13.0, 8.5, 8.0)`, `LAKE['Scattering'] = (0.45, 0.42, 0.32, 0.5)`, `LAKE['Water Albedo'] = (0.34, 0.36, 0.27, 0.5)`; `RIVER` — те же пропорции +7 % к поглощению. Остальные скаляры не трогать.

- [ ] **Step 3: Пересобрать инстансы воды**

```powershell
& "C:\Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" C:/Fish/QuietLake.uproject -run=pythonscript -script=C:/Fish/Tools/TuneVillageWater.py -unattended -nosplash -NullRHI -log=WaterTune.log
& "C:\Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" C:/Fish/QuietLake.uproject -run=pythonscript -script=C:/Fish/Tools/ApplyWaterMaterials.py -unattended -nosplash -NullRHI -log=WaterApply.log
```
Expected: логи без ошибок, `QUIET_LAKE_*` маркеры применения воды.

- [ ] **Step 4: Снять кадры с поплавком и посчитать контраст**

```powershell
& "C:\Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe" C:/Fish/QuietLake.uproject /Game/Maps/Lake -game -windowed -ResX=1280 -ResY=720 -FishingBench -BenchCases=cast:1.5 -BenchRead -BenchShots -nosound -log=BenchRead_After.log
python C:\Fish\Saved\read_water.py C:\Fish\Saved\Bottom\before_Bench_1.png C:\Fish\Saved\Bench_1.png
```
Expected: `ratio` не ниже 0.85 (падение контраста ≤15 %). Если ниже — вернуть `Absorption`/`Scattering` на шаг ближе к прежним значениям и повторить.

- [ ] **Step 5: Снять воду/дно и сравнить глазами**

Запустить `-WaterPreview -WaterQuick` (лог `Water_After.log`) и `-BottomPreview -ClearWater` (лог `Bottom_Water.log`); сравнить с `Saved/Bottom/before_*`.
Expected: вода зеленее и прозрачнее, дно читается глубже; без «морской голубизны».

- [ ] **Step 6: Записать отчёт**

`Saved/Bottom/water.txt`: старые и новые параметры, `ratio`, список кадров.

---

### Task 8: Документация и финальная проверка

**Files:**
- Modify: `WORLD.md`, `docs/CHECKS.md`, `README.md`, `CLAUDE.md`
- Test: полный прогон тестов дважды, FPS после, кадры

**Interfaces:**
- Consumes: все изменения задач 1–7.
- Produces: документация и подтверждённые замеры; список изменённых файлов для отчёта пользователю.

- [ ] **Step 1: Обновить `WORLD.md`**

В раздел про озеро/дно добавить: подводные слои и каустика в материале дна, заросли по `LakeMap::WeedAmount` и мелководьям, реквизит, новые параметры воды; одно-два предложения на пункт, со ссылками на файлы.

- [ ] **Step 2: Добавить запись в `docs/CHECKS.md`**

Новый раздел «Проверено … — дно как у настоящего озера» по формату последних записей: кадры до/после (имена файлов), числа `read_bottom`, `read_caustics`, `read_water`, FPS до/после, результаты тестов, что осталось на потом. Обновить счётчик разделов и TOC.

- [ ] **Step 3: Обновить `README.md` и `CLAUDE.md`**

README — последние проверки (убрать самую старую, оставить 4). CLAUDE — новые команды/флаги/тесты (если появились), обновить число тестов и записей CHECKS.

- [ ] **Step 4: Собрать проект заново и прогнать все тесты дважды**

```powershell
& "C:\Games\UE_5.9\Engine\Build\BatchFiles\Build.bat" QuietLakeEditor Win64 Development -Project=C:/Fish/QuietLake.uproject -WaitMutex
```
и дважды
```powershell
& "C:\Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" C:/Fish/QuietLake.uproject -ExecCmds="Automation RunTests QuietLake;Quit" -unattended -nopause -nosplash -NullRHI -log=Final_1.log
```
Expected: `39` (или больше — с новым тестом) `Test Completed`, `Result={Success}` у всех, оба прогона.

- [ ] **Step 5: Снять финальный FPS и сравнить с базой**

Команда из Task 1 Step 3, лог `FPSCamp_After.log`; сравнить средний FrameTime с `Saved/Bottom/baseline.txt`.
Expected: падение ≤10 %.

- [ ] **Step 6: Проверить `check_docs.py`**

```powershell
python C:\Fish\Saved\check_docs.py
```
Expected: `RESULT: ok`, число ссылок и разделов сходится с документацией.

- [ ] **Step 7: Отчёт пользователю**

Собрать: какие файлы изменены, кадры до/после (ссылки на `Saved/Bottom/`), числа замеров, что осталось открытым (например, субъективная оценка воды и густоты трав), предложить коммит по просьбе.

Expected: пользователь видит результат и решает, что подкрутить.
