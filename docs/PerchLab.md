# Окунь, плотва и малёк в SwimLab

Запустите `FryLab.cmd` для управления серебристым мальком или `FryLab.cmd demo` для демонстрации. На стенде длина малька 6 см, масса 2 г. Камера сужает поле зрения при приближении к голове. Тестовая леска мягче, чтобы сохранять устойчивость физики при такой малой массе.

Для проверки плотвы запустите `RoachLab.cmd`. В бассейне будет плотва массой 200 г и длиной около 24,3 см. Управление такое же, как у окуня. Команда `RoachLab.cmd demo` запускает демонстрацию плавания и захвата корма.

Запустите `PerchLab.cmd` или `SwimLab.cmd` для ручного управления в бассейне 8 × 4 м глубиной 1,5 м. Окунь длиной 28,9 см и массой 350 г начинает на глубине 40 см. Режим `PerchLab.cmd demo` повторяет 12-секундную демонстрацию. Для сравнения с прежним окунем запустите `PerchLab.cmd legacy`. Для прежнего стенда с сеткой используйте `SwimLab.cmd grid`. Все эти режимы работают на карте Entry в Unreal Engine 5.9 и не изменяют основное озеро.

| Клавиша | Действие |
| --- | --- |
| V | Весь бассейн сверху или возврат к окуню. Колесо и вращение мышью тоже возвращают к рыбе |
| Колесо мыши | Назад — отдалить камеру, вперёд — приблизить. Общий и крупный планы запоминают расстояние отдельно |
| Удерживать ПКМ и двигать мышь | Вращать камеру вокруг окуня или его головы. После отпускания ракурс сохраняется относительно рыбы |
| Z | Приблизить голову или вернуться к общему плану |
| B | Показать движение челюстей при захвате корма |
| W, Shift + W | Плыть, ускориться |
| A, D | Повернуть |
| Q, E | Плыть вверх или вниз |
| C | Переключить боковой вид и вид сверху под углом. При приближении переключает вид сбоку и спереди |
| F | Прикрепить или отсоединить леску |
| T, G | Выбрать или отпустить леску |
| Пробел | Сопротивляться на леске |
| R | Вернуть рыбу в начальную точку, восстановить вид сбоку и сбросить расстояние камеры для обоих планов |

На третьей секунде демонстрации камера показывает рот и движение жаберных крышек. На седьмой секунде камера поднимается над обоими грудными плавниками. Затем окунь замедляется и скользит по инерции. Захват корма моделирует только движение рта. За перемещение и леску отвечает `FLakeSwimmer`, а `FLabPerchPose` каждый кадр рассчитывает положение 31 кости. В Blender сохранена исходная поза со скелетом. Движения рассчитывает Unreal.

## Подготовка модели

Границы бассейна и упреждение поворота заданы в `Source/QuietLake/SwimPool.h`. Решение о повороте принимается с шагом 1/120 с. При контакте со стенкой смещается вся цепочка тела, гасится только направленная в стенку составляющая скорости. На леске автоматический поворот отключается. Вода отображается отдельным материалом с движущимися бликами. Координаты воды, плитки и стен в `Tools/CreateSwimPool.py` заданы в сантиметрах и должны совпадать с размерами бассейна в коде.

Ресурсы новой версии находятся в `Content/SwimLab/PerchV5`. Модель для крупного плана одной рыбы содержит 250 404 треугольника. Цветовая карта имеет разрешение 8K, карты нормалей и свойств поверхности — 4K. Эти карты использует и основное озеро.

Исходник `Design/MeshyFishReferences/V5/Model/Perch-Detailed.glb` имеет открытый рот и расправленные грудные плавники. В покое нижняя челюсть поворачивается на 34,5°, верхняя на 7,59° в другую сторону. При захвате корма скелет возвращается к исходному раскрытию. Кости PecTipL и PecTipR управляют гибкими концами плавников. Цвета мягких тканей и зубов передаются через UV1 и UV2. Сохраняйте все три UV-канала при экспорте.

Для пересборки выполните команды ниже из корня проекта. Ключ `-LabPerchV5` при импорте выбирает новый пакет. Без него импорт обновляет старую модель в `Content/SwimLab/Perch` из `Saved/LabPerch`. Старый скрипт `Tools/PrepareLabPerch.py` и `Tools/PerchAnatomy.py` относятся к версии v3.

```powershell
& 'F:\Programm Files\blender.exe' --background --factory-startup --python-exit-code 1 --python Tools/PrepareLabPerchV5.py
& .\Tools\Build.ps1
$ue = 'C:\Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
& $ue "$PWD/QuietLake.uproject" -run=pythonscript "-script=$PWD/Tools/CreateSwimPool.py" -unattended -nop4 -nosound -AllowCommandletRendering -NoSplash
& $ue "$PWD/QuietLake.uproject" -run=pythonscript -LabPerchV5 "-script=$PWD/Tools/ImportLabPerch.py" -unattended -nop4 -nosound -AllowCommandletRendering -NoSplash -NoAssetRegistryCache -ini:Engine:[ConsoleVariables]:Interchange.FeatureFlags.Import.FBX=False
& $ue "$PWD/QuietLake.uproject" /Engine/Maps/Entry -nullrhi -RenderOffscreen -nosound -unattended -nosplash -NoLiveCoding -nop4 '-ExecCmds=Automation RunTests QuietLake.Prototype;Quit' '-TestExit=Automation Test Queue Empty'
```

Чтобы записать 288 кадров в `Saved/LabPerchV5/Frames`, добавьте `-PerchCapture -NoTextureStreaming -NoScreenMessages` к параметрам запуска Unreal в режиме `-game -LabPerch`. Запись заменит предыдущую последовательность PNG.

## Окунь в основном озере

Паспорт `Content/LiveFish/Species/perch.json` задаёт 200 окуней массой от 30 г до 2 кг. Все используют `Content/Fish/PerchV5/SM_LakePerch`. Четыре уровня детализации получены из одного исходника V5. При экспорте в них остаётся 250 404, 24 000, 4 200 и 900 треугольников соответственно. Зубы есть только на первом уровне.

Игровой материал использует веса челюстей, жабр и плавников из UV3–UV5. Анимация выполняется на видеокарте. Каналы Custom Primitive Data 0–16 задают движение тела, изгиб на леске и работу плавников. Канал 17 задаёт оттенок и сдвиг фаз дыхания, канал 18 усиливает дыхание на крючке, канал 19 управляет раскрытием рта при поклёвке.

После подготовки исходника V5 и импорта его текстур запустите из корня проекта

```powershell
& 'F:\Programm Files\blender.exe' -b Saved/LabPerchV5/Perch.blend --python-exit-code 1 --python Tools/PrepareLakePerch.py
& $ue "$PWD/QuietLake.uproject" /Engine/Maps/Entry "-ExecutePythonScript=$PWD/Tools/ImportLakePerch.py" -RenderOffscreen -unattended -nop4 -nosound -NoLiveCoding -ini:Engine:[ConsoleVariables]:Interchange.FeatureFlags.Import.FBX=False
```

Для сравнения размеров добавьте к запуску игры `-FishPreview -PerchSizes -ClearWater -NoScreenMessages`. В этом режиме камера показывает по одной рыбе из каждой группы на одинаковом расстоянии, затем приближает крупного окуня. Снимки сохраняются в `Saved/PerchSizes.png` и `Saved/PerchDetail.png`, после чего игра закрывается.

## Плотва

В бассейне плотвой управляет тот же контроллер 31 кости. У плотвы исходное положение губ закрытое. Когда рыба берёт корм, нижняя челюсть опускается на 17°, верхняя губа слегка поднимается. Грудные плавники имеют собственные точки крепления и гибкие концы.

Паспорт `Content/LiveFish/Species/roach.json` задаёт 250 рыб от 50 до 800 г. В озере используется `Content/Fish/Roach/SM_LakeRoach`. Все четыре уровня детализации получены из модели для бассейна. При экспорте они содержат 484 690, 24 000, 4 200 и 2 000 треугольников. Цветовая карта 8K и обе карты 4K общие для бассейна и озера.

Для сравнения размеров используйте `-FishPreview -RoachSizes -ClearWater -NoScreenMessages`. Игра сохраняет `Saved/RoachSizes.png` и `Saved/RoachDetail.png`. Для пересборки из `Design/MeshyFishReferences/Roach8K/Roach.glb` выполните из корня проекта

```powershell
$ue = 'C:\Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$blender = 'F:\Programm Files\blender.exe'
& $blender -b --factory-startup --python-exit-code 1 --python Tools/PrepareLabRoach.py
& $ue "$PWD/QuietLake.uproject" -run=pythonscript -LabRoach "-script=$PWD/Tools/ImportLabPerch.py" -unattended -nop4 -nosound -AllowCommandletRendering -NoSplash -NoAssetRegistryCache -ini:Engine:[ConsoleVariables]:Interchange.FeatureFlags.Import.FBX=False
& $blender -b Saved/LabRoach/Roach.blend --python-exit-code 1 --python Tools/PrepareLakePerch.py
& $ue "$PWD/QuietLake.uproject" /Engine/Maps/Entry -LabRoach "-ExecutePythonScript=$PWD/Tools/ImportLakePerch.py" -RenderOffscreen -unattended -nop4 -nosound -NoLiveCoding -ini:Engine:[ConsoleVariables]:Interchange.FeatureFlags.Import.FBX=False
```

## Серебристый малёк

В бассейне используется `SK_LabFry` с 31 костью и цветовой картой 8K. Масса для стенда оценена по объёму модели около 2,04 см³. В озере малёк остаётся кормовой рыбой. Сервер управляет стайкой целиком, клиент показывает каждую рыбку через `SM_LakeFry` с четырьмя уровнями детализации (42 000, 7 998, 2 200 и 480 треугольников при экспорте). Длины 4,5–7,5 см и начальные фазы движений определяются отдельно для каждой рыбки.

Для просмотра живой стайки запустите карту озера с параметрами `-FishPreview -FryPreview -ClearWater -NoScreenMessages`. Кадры до и после испуга и крупный план сохраняются в `Saved/FrySchool.png`, `Saved/FryScatter.png` и `Saved/FryDetail.png`.

Для пересборки из `Design/MeshyFishReferences/Fry8K/Fry.glb` используйте те же пути к программам, что для плотвы.

```powershell
& $blender -b --factory-startup --python-exit-code 1 --python Tools/PrepareLabRoach.py -- --fry
& $ue "$PWD/QuietLake.uproject" -run=pythonscript -LabFry "-script=$PWD/Tools/ImportLabPerch.py" -unattended -nop4 -nosound -AllowCommandletRendering -NoSplash -NoAssetRegistryCache -ini:Engine:[ConsoleVariables]:Interchange.FeatureFlags.Import.FBX=False
& $blender -b Saved/LabFry/Fry.blend --python-exit-code 1 --python Tools/PrepareLakePerch.py
& $ue "$PWD/QuietLake.uproject" /Engine/Maps/Entry -LabFry "-ExecutePythonScript=$PWD/Tools/ImportLakePerch.py" -RenderOffscreen -unattended -nop4 -nosound -NoLiveCoding -ini:Engine:[ConsoleVariables]:Interchange.FeatureFlags.Import.FBX=False
```
