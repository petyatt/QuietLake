# Берега Тихого озера

[Общий альбом](index.html) · [Лагерь в игре](01_Camp/Game/index.html) · [Мостки в игре](02_Pier/Game/index.html) · [Ольхи в игре](03_Alders/Game/index.html) · [Исток в игре](04_Outflow/Game/index.html) · [Описания референсов](Prompts.md)

Для просмотра с переключателем откройте локальный файл `index.html` в браузере. Для всех 19 мест есть игровые ракурсы. [Обзор № 05–19](Review.jpg) · [Начать с «Омута»](05_Pool/Game/index.html#pair).

| № | Место | Референс | Этап |
|---:|---|---|---|
| 01 | [Лагерь](index.html#1) | [PNG](01_Camp_Reference.png) | [В игре · первая версия](01_Camp/Game/index.html) |
| 02 | [Мостки](index.html#2) | [PNG](02_Pier_Reference.png) | [В игре · первая версия](02_Pier/Game/index.html) |
| 03 | [Ольхи](index.html#3) | [PNG](03_Alders_Reference.png) | [В игре · Meshy](03_Alders/Game/index.html) |
| 04 | [Исток](index.html#4) | [PNG](04_Outflow_Reference.png) | [В игре · первая версия](04_Outflow/Game/index.html) |
| 05 | [Омут](index.html#5) | [PNG](05_Pool_Reference.png) | [В игре · до и после](05_Pool/Game/index.html#pair) |
| 06 | [Берёзовая гряда](index.html#6) | [PNG](06_BirchRidge_Reference.png) | [В игре · до и после](06_BirchRidge/Game/index.html#pair) |
| 07 | [Овраг](index.html#7) | [PNG](07_Ravine_Reference.png) | [В игре · до и после](07_Ravine/Game/index.html#pair) |
| 08 | [Под яром](index.html#8) | [PNG](08_ClayBluff_Reference.png) | [В игре · до и после](08_ClayBluff/Game/index.html#pair) |
| 09 | [Северный плёс](index.html#9) | [PNG](09_NorthReach_Reference.png) | [В игре · до и после](09_NorthReach/Game/index.html#pair) |
| 10 | [Лесной берег](index.html#10) | [PNG](10_ForestBank_Reference.png) | [В игре · до и после](10_ForestBank/Game/index.html#pair) |
| 11 | [Отмель](index.html#11) | [PNG](11_Sandbar_Reference.png) | [В игре · до и после](11_Sandbar/Game/index.html#pair) |
| 12 | [Плёс](index.html#12) | [PNG](12_Reach_Reference.png) | [В игре · до и после](12_Reach/Game/index.html#pair) |
| 13 | [Сосновый яр](index.html#13) | [PNG](13_PineBluff_Reference.png) | [В игре · до и после](13_PineBluff/Game/index.html#pair) |
| 14 | [Коряжник](index.html#14) | [PNG](14_Snags_Reference.png) | [В игре · до и после](14_Snags/Game/index.html#pair) |
| 15 | [Верховье](index.html#15) | [PNG](15_Headwaters_Reference.png) | [В игре · до и после](15_Headwaters/Game/index.html#pair) |
| 16 | [Залив](index.html#16) | [PNG](16_Bay_Reference.png) | [В игре · до и после](16_Bay/Game/index.html#pair) |
| 17 | [Луговая бровка](index.html#17) | [PNG](17_Meadow_Reference.png) | [В игре · до и после](17_Meadow/Game/index.html#pair) |
| 18 | [У гряды](index.html#18) | [PNG](18_ByRidge_Reference.png) | [В игре · до и после](18_ByRidge/Game/index.html#pair) |
| 19 | [За деревней](index.html#19) | [PNG](19_VillageEdge_Reference.png) | [В игре · до и после](19_VillageEdge/Game/index.html#pair) |

## Повторные правки

Исходные файлы `*_Bank.png`, `*_Cast.png` и `*_Reference.png` относятся к первому проходу. Для следующих итераций сравниваем новые кадры с референсом и предыдущей версией. В каталоге каждого места сохраняем ракурсы со стороны воды и с места заброса. История утверждённых версий остаётся в Git.

Для повторной съёмки мостков запустите карту `/Game/Maps/Lake` с `-game -ScenePreview=PierAlbum -SceneHour=9.15 -SceneCloud=0.105 -SceneWind=0.49`. Ракурсы `PierLane`, `PierWalk`, `PierRope` и `PierCast` показывают дорогу, сход, швартовку и вид с конца настила. Контрольная пара для сравнения снята с воды при `-SceneHour=9.5 -SceneCloud=0.3 -SceneWind=0.44`. Параметры применяются только при предпросмотре.

Для съёмки «Ольхи» на той же карте используйте `-game -ScenePreview=AldersAlbum -SceneHour=9.05 -SceneCloud=0.23 -SceneWind=0.39`. Другие камеры — `AldersRoots` у корней, `AldersPath` на подходе и `AldersCast` на площадке у воды. В режиме «Исходный берег» оба кадра сняты в 09:30. [Сравнение до и после Meshy](03_Alders/Game/index.html#mesh) показывает две версии из одной точки в 09:03.

[Четыре исходные модели Meshy](03_Alders/Models) хранятся рядом с [параметрами, номерами заданий и контрольными суммами](03_Alders/Manifest.json). В игре используются готовые ассеты из `Content/Plants/Banks/Alders`. Для дополнительного рельефа коры нужны локальные текстуры `T_Black_Alder_Bark_C` и `T_Black_Alder_Bark_NAH` из `Content/Megaplant_Library/Tree_Black_Alder/Textures`. Эту библиотеку проект исключает из Git.

Для повторного импорта запускайте `Tools/PrepareAlders.py` в Blender с параметрами `--background --factory-startup --python-exit-code 1 --python` перед путём к скрипту. Скрипт проверит GLB и запишет FBX, карты и размеры в `Saved/Alders03/Meshy/Prepared`. Затем запустите UnrealEditor с проектом и параметрами `/Engine/Maps/Entry -ExecutePythonScript=<абсолютный_путь_к_ImportAlders.py> -ini:Engine:[ConsoleVariables]:Interchange.FeatureFlags.Import.FBX=False`. Скрипт `Tools/ImportAlders.py` проверит размеры и четыре уровня детализации каждой модели. Для обновления только материалов добавьте `-AldersMaterialsOnly` после полного импорта.

Для «Истока» в [сравнении до и после](04_Outflow/Game/index.html#pair) использован ракурс `-game -ScenePreview=OutflowAlbum -SceneHour=9.2 -SceneCloud=0.22 -SceneWind=0.43`. Ракурс ближе к берегу — `OutflowClose`. Варианты `OutflowStones`, `OutflowReeds`, `OutflowPath`, `OutflowWalk`, `OutflowCast` и `OutflowWater` показывают детали и подход. Три материала берега можно пересобрать через `Tools/BuildBankFinishes.py` с флагом `-OutflowOnly`. Геометрия камней и папоротников создаётся при загрузке по данным берега в `LakeOutflow.cpp`. Осока использует готовую модель из локации «Ольхи».

В `01_Camp/Models` лежат десять моделей в масштабе сцены. Для повторного импорта скопируйте `Models` и `Manifest.json` из `01_Camp` в `Saved/Camp01`, если их там ещё нет. Подготовка выполняется в Blender через `Tools/PrepareCampAssets.py`, импорт в Unreal через `Tools/ImportCampAssets.py`. Для запуска игры повторный импорт не нужен.

## Серия 05–19

Внутри альбома места можно сравнить берег с референсом, первым вариантом и предыдущей сборкой. Режим «До и после» использует одинаковые камеры и погоду. Под сравнением находятся крупный план, подход и вид с места рыболова.

Для повторной съёмки всей серии на карте `/Game/Maps/Lake` используйте `-game -ScenePreview=ShoreAlbum -ShoreFirst=5 -SceneShots=60 -SceneShotGap=3.25 -SceneHour=9.2 -SceneCloud=0.22 -SceneWind=0.43 -FPS=12 -UseFixedTimeStep -ResX=1920 -ResY=1080`. Для одного места укажите его номер в `-ShoreFirst` и `-SceneShots=4`. Ракурсы идут в порядке «Берег», «Крупный план», «Подход», «Заброс». Снимки лежат в `Saved/Scene_ShoreAlbum_Wind0.43_s*.png`. Перед повтором скопируйте предыдущую серию в отдельную папку, если хотите её сохранить. Фиксированный шаг предназначен для сравнения кадров.
