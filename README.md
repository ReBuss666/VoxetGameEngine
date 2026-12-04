# VoxetGameEngine

2.5D секторный игровой движок на C++17 и SFML 3, вдохновлённый Doom и Build Engine.

![Preview](docs/preview.gif)

## Возможности

- **Секторный рендеринг и порталы.** Отрисовка комнат с разными высотами пола и потолка, рекурсивный обход порталов с вертикальным отсечением, поддержка верхних, средних и нижних текстур стен, вертикальный обзор (pitch) и батчинг вершин по текстурам.
- **Ретро-рендер и масштабирование UI.** Игровая сцена рендерится во внутренний буфер `480x300` без сглаживания. Интерфейс работает в виртуальном разрешении `1920x1200` с сохранением пропорций (letterboxing/pillarboxing).
- **Освещение.** Индивидуальный уровень освещённости секторов и затухание яркости с расстоянием.
- **Передвижение и физика.** Коллизия со стенами, автоматический подъём на ступеньки (`MAX_STEP_HEIGHT`), прыжки, спринт, приседание и покачивание камеры при ходьбе.
- **Оружие.** Спрайтовая анимация стрельбы (15 кадров), покачивание при движении, инерция при повороте мыши (sway) и отдача.
- **Главное меню.** Процедурный эффект огня в стиле PSX/Doom (`FireEffect`), GLSL-шейдер диагонального блика с квантованием яркости на логотипе и переключение доступных карт.
- **Карты в JSON и редактор.** Уровни хранятся в JSON-файлах (`assets/maps/`). В репозитории есть графический редактор карт на Python/PySide6 (`instruments/MapEditor/map_editor.py`).
- **Режим отладки.** Переключение между 3D-видом и 2D-картой сверху на лету.

## Структура проекта

```text
VoxetGameEngine/
├── assets/
│   ├── fonts/               # Шрифты (Orbitron-Black.ttf)
│   ├── maps/                # Карты уровней в формате JSON
│   ├── textures/walls/      # Текстуры стен
│   ├── weapons/pistol/      # Кадры анимации пистолета
│   └── VOXET.png            # Логотип главного меню
├── docs/
│   └── preview.gif
├── include/
│   ├── Core/                # StateManager, ResourceManager, GameSettings
│   ├── Entities/            # Player
│   ├── Rendering/           # SectorRenderer, FireEffect
│   ├── States/              # MenuState, PlayState, PauseState, OptionsState
│   ├── UI/                  # Button
│   ├── Utils/               # Константы и настройки (settings.h)
│   ├── World/               # Sector, Wall, SectorMap, MapLoader
│   └── weapon/              # Gun
├── instruments/
│   └── MapEditor/           # Редактор секторных карт (PySide6)
├── src/                     # Исходный код
├── CMakeLists.txt
└── settings.cfg             # Пользовательские настройки
```

## Сборка

### Зависимости

- Компилятор с поддержкой C++17 (GCC, Clang, MSVC)
- CMake 3.14+
- SFML 3 (Graphics, Window, Audio, Network, System)
- OpenGL (для работы фрагментного шейдера в меню)

### Сборка через CMake (Linux)

```bash
git clone https://github.com/ReBuss666/VoxetGameEngine.git
cd VoxetGameEngine

cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
```

После сборки ассеты и `settings.cfg` автоматически копируются в директорию с бинарником. Запуск:

```bash
cd build
./Voxet
```

### Редактор карт

Редактор требует Python 3 и `PySide6`:

```bash
pip install PySide6
python instruments/MapEditor/map_editor.py
```

## Конфигурация

Основные параметры задаются в `settings.cfg` рядом с исполняемым файлом:

```ini
resolution_width=1920
resolution_height=1200
fullscreen=0
vsync=0
fps_limit=60
mouse_sensitivity=1
master_volume=1
music_volume=0.7
sfx_volume=1
fov=45
```

## Управление

### Главное меню

| Клавиша | Действие |
| --- | --- |
| `Left` / `Right` | Выбор карты |
| `ЛКМ` / `Enter` | Выбор пункта / пропуск вступительной анимации |

### Игра

| Клавиша | Действие |
| --- | --- |
| `W`, `A`, `S`, `D` | Передвижение |
| `Мышь` / `Стрелки` | Обзор |
| `Space` | Прыжок |
| `Shift` | Спринт |
| `C` / `LCtrl` | Присесть (переключение / удержание) |
| `ЛКМ` | Захват мыши / выстрел |
| `M` | Захват / освобождение мыши |
| `Tab` | Переключение 3D / 2D вида |
| `Esc` | Освободить мышь / меню паузы |
