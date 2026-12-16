# Берега Тихого озера

[Общий альбом](index.html) · [Лагерь в игре](01_Camp/Game/index.html) · [Описания референсов](Prompts.md)

Для просмотра с переключателем откройте локальный файл `index.html` в браузере. На следующем проходе начинаем с № 02 «Мостки».

| № | Место | Референс | Этап |
|---:|---|---|---|
| 01 | [Лагерь](index.html#1) | [PNG](01_Camp_Reference.png) | [В игре · первая версия](01_Camp/Game/index.html) |
| 02 | [Мостки](index.html#2) | [PNG](02_Pier_Reference.png) | К доработке |
| 03 | [Ольхи](index.html#3) | [PNG](03_Alders_Reference.png) | К доработке |
| 04 | [Исток](index.html#4) | [PNG](04_Outflow_Reference.png) | К доработке |
| 05 | [Омут](index.html#5) | [PNG](05_Pool_Reference.png) | К доработке |
| 06 | [Берёзовая гряда](index.html#6) | [PNG](06_BirchRidge_Reference.png) | К доработке |
| 07 | [Овраг](index.html#7) | [PNG](07_Ravine_Reference.png) | К доработке |
| 08 | [Под яром](index.html#8) | [PNG](08_ClayBluff_Reference.png) | К доработке |
| 09 | [Северный плёс](index.html#9) | [PNG](09_NorthReach_Reference.png) | К доработке |
| 10 | [Лесной берег](index.html#10) | [PNG](10_ForestBank_Reference.png) | К доработке |
| 11 | [Отмель](index.html#11) | [PNG](11_Sandbar_Reference.png) | К доработке |
| 12 | [Плёс](index.html#12) | [PNG](12_Reach_Reference.png) | К доработке |
| 13 | [Сосновый яр](index.html#13) | [PNG](13_PineBluff_Reference.png) | К доработке |
| 14 | [Коряжник](index.html#14) | [PNG](14_Snags_Reference.png) | К доработке |
| 15 | [Верховье](index.html#15) | [PNG](15_Headwaters_Reference.png) | К доработке |
| 16 | [Залив](index.html#16) | [PNG](16_Bay_Reference.png) | К доработке |
| 17 | [Луговая бровка](index.html#17) | [PNG](17_Meadow_Reference.png) | К доработке |
| 18 | [У гряды](index.html#18) | [PNG](18_ByRidge_Reference.png) | К доработке |
| 19 | [За деревней](index.html#19) | [PNG](19_VillageEdge_Reference.png) | К доработке |

## Повторные правки

Исходные файлы `*_Bank.png`, `*_Cast.png` и `*_Reference.png` относятся к первому проходу. Для следующих итераций сравниваем новые кадры с референсом и предыдущей версией. В каталоге каждого места сохраняем ракурсы со стороны воды и с места заброса. История утверждённых версий остаётся в Git.

В `01_Camp/Models` лежат десять моделей в масштабе сцены. Для повторного импорта скопируйте `Models` и `Manifest.json` из `01_Camp` в `Saved/Camp01`, если их там ещё нет. Подготовка выполняется в Blender через `Tools/PrepareCampAssets.py`, импорт в Unreal через `Tools/ImportCampAssets.py`. Для запуска игры повторный импорт не нужен.
