# quake2-zaero-rerelease

Неофициальный порт одиночной кампании **Zaero** от Team Evolve для Quake II Enhanced (2023) в Steam. Цель проекта — пройти всю кампанию от вступления до финала в штатном `quake2ex_steam.exe`, сохранив оригинальные файлы игры.

Прототип основан на [Yamagi Zaero](https://github.com/yquake2/zaero) и [официальном SDK Quake II Rerelease](https://github.com/id-Software/quake2-rerelease-dll). Под Proton проверены загрузка всех 14 карт, сохранения и переходы с телепортацией к выходам. Полное прохождение без консоли ещё предстоит проверить.

## Запуск в Steam

В параметрах запуска укажи каталог мода `zaero`:

```text
+set game zaero
```

В Quake II Enhanced выбери **Один игрок → Новая игра → Zaero** и сложность. Пункт запускает вступление и первую карту.

## Сборка и установка

Нужны CMake 3.24+, Git, Python 3 и LLVM-MinGW. Укажи каталог исходников Yamagi Zaero и каталог оригинальных ресурсов:

```sh
cmake -S . -B build -DCMAKE_SYSTEM_NAME=Windows \
  -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-clang++ -DCMAKE_BUILD_TYPE=Release \
  -DZAERO_ROOT="/путь/к/zaero-master" -DZAERO_DATA="/путь/к/zaero"
cmake --build build --parallel
cmake --install build --prefix "/путь/к/zaero"
```

Устанавливай в `Saved Games/Nightdive Studios/Quake II/zaero`. На Linux этот путь находится под `steamapps/compatdata/2320/pfx/drive_c/users/steamuser/`. Рядом с DLL и файлами меню должны лежать оригинальные `pak*.pak`, `sprites/` и `video/`. Для роликов Enhanced нужны одноимённые OGV; подготовь их через `python3 videos.py "/путь/к/исходным/ресурсам" "/путь/к/zaero/video"` (FFmpeg с Theora и Vorbis, плюс `ffprobe`).

Если в каталоге мода уже есть свой `autoexec.cfg`, перед установкой сохрани его и затем объедини с `menu/autoexec.cfg`. Файлы меню предназначены для каталога мода.
