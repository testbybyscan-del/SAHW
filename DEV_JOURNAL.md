# DEV_JOURNAL — технический журнал разработки SAHW

Подробный журнал разработки: что и **как** устроено в коде, с объяснением
механизмов C++ / Qt / QML / CMake, чтобы журнал служил учебным пособием по
проекту. В отличие от `CHANGELOG.md` (что заметил пользователь), здесь фиксируется
**внутреннее устройство**: классы, сигналы, приёмы Qt, решения по сборке.

## Правила ведения

1. **Каждый коммит** (или группа логически связанных коммитов) получает запись
   в журнале: дата, хеш, краткая суть, затронутые файлы, подробный технический
   разбор с фрагментами кода.
2. Записи добавляются **сверху** (новые сначала), внутри даты — в порядке коммитов.
3. Каждый разбор отвечает на вопрос «как это работает и почему так, а не иначе»:
   указываются механизмы языка/фреймворка (виртуальные функции, сигналы Qt,
   QML-свойства, правила CMake), с короткими цитатами кода.
4. Формат даты — ISO 8601 (`ГГГГ-ММ-ДД`). Указывать хеш коммита.
5. Журнал ведётся параллельно с CHANGELOG: CHANGELOG — для пользователя,
   DEV_JOURNAL — для разработчика/изучающего. Оба обновляются в одном коммите.
6. Записи на русском; комментарии в коде проекта — на английском.

---

## 2026-12-30

### `8c5fae9` — Исправлено положение переносимого предмета в виде со спины

**Файлы:** `src/scenepainter.cpp`, `CHANGELOG.md`.

**Суть:** в виде со спины (`facingUp`) предмет держали на высоте `0.98`
world-юнитов — это уровень лица, а не рук. Спрайт `back_hold.png` (151×197 px)
показывает согнутые руки, кулаки которых на строках ~145–154 снизу вверх
(т.е. ~0.42 высоты спрайта). Исправление: `iy = baseY + 0.42` для `facingUp`,
и порядок отрисовки изменён так, чтобы предмет всегда рисовался **после**
спрайта.

**Технический разбор:**

1. **Порядок рисования в QPainter.** `QPainter` рисует на холст послойно: то,
   что нарисовано позже, перекрывает раннее. До правки в `drawCharacter()`
   стоял условный порядок:
   ```cpp
   if (facingUp)
       drawCarriedItem();   // сначала предмет
   drawBillboard(...);      // потом спрайт — он перекрывал предмет
   if (!facingUp)
       drawCarriedItem();
   ```
   В виде со спины тело (спинка) рисовалось поверх предмета, скрытого «за
   корпусом», — предмет становился невидимым или обрезанным. После правки
   `drawCarriedItem()` вызывается один раз после `drawBillboard()` — предмет
   всегда виден, а в `facingUp` он «лежит» на кулаках `back_hold`.

2. **Лямбда с захватом по ссылке.** Предмет рисуется замыканием:
   ```cpp
   const auto drawCarriedItem = [&]() {
       if (c.carrying == GameEngine::CarryKind::None)
           return;
       ...
   };
   ```
   `[&]` — захват всех внешних переменных по ссылке, поэтому лямбда видит
   локальные `x`, `baseY`, `z`, `c`, `facingUp` без передачи параметров.
   `const auto` — тип лямбды-объекта выводится компилятором (closure type).

3. **Мировые единицы vs пиксели.** `baseY`, `iy`, `itemScale` — величины в
   мировых координатах (юниты ≈ рост персонажа = 1.0). Перевод в экранные
   пиксели делает метод `project()` (строка ~235 в `scenepainter.cpp`):
   он проецирует мировую точку (x, y, z) в экранные координаты с учётом
   камеры (константы камеры — строки 21–26). Высота спрайта задаётся в
   мировых единицах (`height`), поэтому «кулаки на 0.42» — это 42% роста
   персонажа, а не пиксели.

4. **Проверка.** Одноразовый харнесс вне репозитория (`/tmp/opencode/sahw_preview`,
   компиляция исходников игры с `#define private public` + `const_cast` для
   доступа к `engine.character()`): после `render()` выводит экранные якоря
   (ступни/руки/голова) и сохраняет PNG. На `carry_up_zoom5.png` миска видна
   на уровне кулаков в виде со спины. Важный факт: `project()` работает
   только **после** `render()` — камера инициализируется внутри рендера.

---

### `8b5f007` — Анимация ходьбы спиной и починка воспроизведения звука

**Файлы:** `assets/sprites/housewife/back_walk0–3.png` (новые), `resources.qrc`,
`src/gameengine.cpp` (initAudio), `src/scenepainter.cpp`, 11 `.ogg` → `.wav`.

**Суть (две части):**

**A. Анимация ходьбы спиной.** Кадры `back_walk0–3.png` сгенерированы из
статичного `back.png` (небольшое покачивание/шаг). Ветка `facingUp` в
`drawCharacter()` теперь выбирает:
- при переноске — `back_hold` (согнутые руки),
- при движении — `back_walk%1` по фазе ходьбы,
- стоя — `back`.

Механика выбора кадра (C++): `int(std::floor(c.walkPhase)) % 8` — фазы
накапливаются в `updateControlledCharacter()` как `c.walkPhase += dt * 8.0`
(домохозяйка) или `12.0` (питомцы); дробная часть фазы задаёт кадр цикла.
`QStringLiteral("housewife/back_walk%1").arg(frame)` — Qt-строковый литерал
(компилируется в `QString` без рантайм-конвертации UTF-8) с подстановкой
номера кадра.

**B. Звук: почему `.ogg` молчал.** `QSoundEffect` в Qt 5.15 на Linux работает
через бэкенд PulseAudio (`QPulseAudioBackend`). Этот бэкенд декодирует **только
WAV (PCM)** нативно — Vorbis/Opus в `.ogg` он не умеет, и файлы из `.ogg`
молча не проигрывались (без ошибки в логе, если не включать QT_LOGGING_RULES).
Решение: все 11 `.ogg`-эффектов сконвертированы в WAV (PCM 16-bit, 44.1 кГц)
через `ffmpeg`/`sox`; `resources.qrc` и карта имён в `initAudio()` обновлены:
```cpp
{QStringLiteral("pickup"), QStringLiteral("pickup.wav")},
...
```
`QSoundEffect::setSource(QUrl(QStringLiteral("qrc:/assets/sounds/pickup.wav")))`
— ресурсы читаются из встроенного Qt-ресурса (`qrc:`), а не с диска.

**Проверка звука:** одноразовый зонд `playcheck.cpp` (компиляция:
`g++ -fPIC playcheck.cpp -o playcheck $(pkg-config --cflags --libs Qt5Gui Qt5Multimedia Qt5Core)`) —
в Qt 5.15.13 сигналы `QSoundEffect::statusChanged`/`playingChanged` идут **без
аргументов** (важный нюанс этой версии API). Все 13 WAV проверены.

---

### `6d45715` — Доработка кадров боковой анимации ходьбы

**Файлы:** `assets/sprites/housewife/side_walk{0,2,3,4,6,7}.png`, CHANGELOG.

**Суть:** исправлено положение ног и ступней в цикле шага (8 кадров
`side_walk0–7`). Чисто ассет-правка: кадры перерисованы, логика не менялась.

**Технический разбор:** цикл боковой ходьбы — 8 кадров, выбор кадра тот же,
что у других анимаций: `int(std::floor(c.walkPhase)) % 8`, фаза растёт
`dt * 8.0` в секунду. Рисуется через `drawBillboard(p, img, x, baseY, z,
height, facingLeft)` — последний параметр `flip` зеркалит спрайт по горизонтали
(для движения влево используется тот же правый спрайт, отражённый:
`QTransform::scale(-1, 1)` внутри `drawBillboard`/`QPainter::scale`).
Отрисовка billboard-а: спрайт вписывается в мировую высоту `height` и
прижимается к точке `(x, baseY, z)` — «ноги на земле».

---

### `4cdb446` — Согнутые руки с предметом в виде со спины (`back_hold.png`)

**Файлы:** `assets/sprites/housewife/back_hold.png` (новый), `resources.qrc`,
`src/scenepainter.cpp`, CHANGELOG.

**Суть:** для `facingUp` при переноске добавлен спрайт `back_hold.png` —
домохозяйка со спины с согнутыми, занятыми предметом руками (ранее
использовался обычный `back`, и руки выглядели пустыми).

**Технический разбор:**

1. **Регистрация в Qt-ресурсах.** Новый файл добавлен в `resources.qrc`:
   ```xml
   <qresource prefix="/">
       <file>assets/sprites/housewife/back_hold.png</file>
   </qresource>
   ```
   `rcc` (Resource Compiler) вшивает файл в бинарь (или в `qrc_resources.cpp`
   при AUTORCC). Путь в коде: `qrc:/assets/sprites/housewife/back_hold.png`.

2. **Кэш спрайтов.** `ScenePainter::sprite(name)` загружает `QImage` из
   `qrc:/assets/sprites/<name>.png` один раз и кэширует (HashMap имён → QImage),
   чтобы не декодировать PNG каждый кадр. При ошибке загрузки возвращается
   `QImage()` (null) — проверка `if (!img.isNull())` в `drawCharacter()`.

3. **Важный факт про бинарь `build/sahw`:** в нём `strings`/`grep -a` не
   находят имён ресурсов (`assets/...`) — это **не баг**: rcc 5.15 хранит имена
   в бинарной таблице (`qt_resource_name` + zlib-сжатие), а не в строковой
   секции. 174 совпадения `assets/` в `qrc_resources.cpp` — это комментарии
   генератора. Бинарь проверен headless-рендером (`--render-preview`): все
   спрайты рисуются из `qrc:`.

---

### `70f3670` — Спрайты вида сбоку для движения влево/вправо

**Файлы:** `assets/sprites/housewife/side_idle.png`, `side_hold.png`,
`side_walk0–7.png` (новые), `resources.qrc`, `src/scenepainter.cpp`, CHANGELOG.

**Суть:** для горизонтального движения (`facing == Left/Right`) домохозяйка
отображается в профиль: 8-кадровый цикл ходьбы `side_walk0–7`, стоя —
`side_idle`, при переноске — `side_hold`.

**Технический разбор:**

1. **Ветвление в `drawCharacter()`:**
   ```cpp
   } else if (facingSide) {
       if (c.carrying != GameEngine::CarryKind::None) {
           spriteName = QStringLiteral("housewife/side_hold");
       } else if (c.moving) {
           const int frame = int(std::floor(c.walkPhase)) % 8;
           spriteName = QStringLiteral("housewife/side_walk%1").arg(frame);
       } else {
           spriteName = QStringLiteral("housewife/side_idle");
       }
   }
   ```
2. **Зеркалирование:** все спрайты нарисованы «вправо»; для движения влево
   используется тот же кадр с отражением — параметр `flip` у `drawBillboard`
   применяет горизонтальный mirror (`QPainter::scale(-1, 1)` вокруг центра
   спрайта). Один набор файлов заменяет два directions — экономия ассетов.
3. **Приоритет состояний:** переноска > движение > покой — сначала проверяется
   `carrying`, потом `moving`, иначе `idle`. Такой порядок гарантирует, что
   « идёт с предметом » никогда не покажет idle-кадр.

---

### `2636c06` — Ориентация спрайта домохозяйки по направлению движения

**Файлы:** `src/gameengine.cpp/.h`, `src/scenepainter.cpp`,
`assets/sprites/housewife/back.png` (новый), `resources.qrc`,
`tests/test_gameengine.cpp`, README, CHANGELOG.

**Суть:** ранее был только флаг `facingLeft` (вид спереди, зеркальный).
Добавлено 4-направленное состояние `FacingDirection { Up, Down, Left, Right }`
и выбор спрайта: вниз — лицом к камере (`front`-кадры), вверх — спиной
(`back`), влево/вправо — профиль.

**Технический разбор:**

1. **Новая функция-хелпер (C++, file-static в .cpp):**
   ```cpp
   void setFacingFromVector(GameEngine::CharacterState &c, double dx, double dz)
   {
       if (std::fabs(dx) < 1e-6 && std::fabs(dz) < 1e-6)
           return;                      // нулевой вектор — направление не меняем
       if (std::fabs(dx) >= std::fabs(dz)) {
           c.facing = dx < 0.0 ? GameEngine::FacingDirection::Left
                               : GameEngine::FacingDirection::Right;
           c.facingLeft = dx < 0.0;
       } else {
           c.facing = dz < 0.0 ? GameEngine::FacingDirection::Up
                               : GameEngine::FacingDirection::Down;
       }
   }
   ```
   Доминанта оси выбирает направление: если `|dx| >= |dz|` — движение по X
   (лево/право), иначе по Z (вверх/вниз). `1e-6` — защита от деления/сравнения
   с почти-нулём (float-погрешность). Функция объявлена **до** использования в
   anonymous-пространстве имён файла (`namespace { }` не требуется — достаточно
   file-scope без `static` в .cpp, но это неheader-символы; в проекте Style:
   хелперы — свободные функции в `.cpp`).

2. **`facingVector()`** — обратное отображение: направление → единичный
   вектор (`Up → (0,-1)` и т.д.). Используется в `findDropPosition()` и
   `spawnPetPoop()`: там смещения считались через вектор `f` и перпендикуляр
   `side(-f.y(), f.x())` (поворот на 90°):
   ```cpp
   const QPointF f = facingVector(c);
   const QPointF side(-f.y(), f.x());
   const QVector<QPointF> offsets{
       f * 0.36,                        // прямо перед персонажем
       f * 0.18 + side * 0.38,         // вперёд-вправо
       f * 0.18 - side * 0.38,         // вперёд-влево
       f * -0.38,                      // позади
       QPointF(0.0, 0.0),
   };
   ```
   Композиция векторов `f * a + side * b` — стандартный способ описать точку
   в локальной системе координат персонажа (вперёд/вбок).

3. **`faceTowards()`** (AI-питомцы смотрят на цель) теперь использует
   `setFacingFromVector` для обеих осей.

4. **Селектор кадра в `drawCharacter()`** (scenepainter.cpp): ветка
   `facingUp` выбирает `housewife/back`, плюс вертикальное покачивание при
   движении (`spriteBaseY += 0.03 * std::fabs(std::sin(c.walkPhase * π/2))`) —
   имитация шага, т.к. анимации спины ещё не было (добавлена в `8b5f007`).

5. **Тесты (`tests/test_gameengine.cpp`, QtTest):** автотест
   `housewifeFacingDirection` — 13 сценариев (движение по каждой оси, диагонали,
   развороты, нулевой ввод). Запуск: `ctest` в build-каталоге (1/1 Passed).
   Тесты компилируются отдельной целью `test_gameengine` (см. CMake ниже).

---

### `d7f4658` — Правила ведения CHANGELOG

**Файлы:** `CHANGELOG.md`. Документация: добавлены правила ведения (категории
Keep a Changelog, формат записей, SemVer-релизы) и шаблон. Параллельно с этим
создан DEV_JOURNAL (этот файл) — правила ведения журнала описаны выше.

### `fd08fdf` — Раздел «Установка» в README

**Файлы:** `README.md`. Документация: требования, зависимости
Ubuntu/Debian/Fedora/Arch, клонирование, сборка (Debug, `CMAKE_PREFIX_PATH`,
`BUILD_TESTING=OFF`), проверка установки, обновление, удаление, диагностика.

### `ff8f79e` — Обновление README

**Файлы:** `README.md`. Мелкая правка описания проекта.

---

### `8d3c034` — SAHW 0.1.0: начальная версия (3D-сцена, домохозяйка, питомцы, секретный ключ)

**Файлы:** весь проект (CMake, main.cpp, src/*, qml/*, assets/*, tests/*).

**Суть:** базовая игра: 3D-сцена на QPainter с домом, питомцами (собака,
кошка) и домохозяйкой; механика кормления/уборки; секретный ключ роли.

**Технический разбор (архитектура и стек):**

#### Сборка (CMake)

`CMakeLists.txt` (54 строки) — ключевые механизмы:

```cmake
cmake_minimum_required(VERSION 3.16)
project(SAHW VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)     # авто-запуск moc для Q_OBJECT-классов
set(CMAKE_AUTORCC ON)     # авто-компиляция resources.qrc → qrc_resources.cpp

find_package(Qt5 5.15 COMPONENTS Core Gui Qml Quick Multimedia REQUIRED)
```

- `AUTOMOC`: для каждого класса с `Q_OBJECT` CMake автоматически запускает moc
  (Meta-Object Compiler) и добавляет `moc_*.cpp` к сборке — писать moc-файлы
  вручную не нужно. Без него сигналы/слоты/свойства Qt не работали бы
  (ошибка линковки).
- `AUTORCC`: `resources.qrc` компилируется в `qrc_resources.cpp`, который
  вшивает ассеты (спрайты, звуки) в бинарь — игра не зависит от рабочей
  директории при запуске.
- `find_package(Qt5 ... COMPONENTS ...)`: находит Qt в системе (пакеты
  `qtbase5-dev` и т.п.); `REQUIRED` — ошибка настройки, если чего-то нет.
- Тесты: `include(CTest)` + отдельная цель `test_gameengine` (компилируется
  из `tests/test_gameengine.cpp` + `gameengine.cpp`, БЕЗ `scenepainter` —
  юнит-тестируется только логика, рендер не нужен) + `add_test(NAME gameengine
  COMMAND test_gameengine)`. Запуск — `ctest`.
- Флаги сборки: `-DBUILD_TESTING=OFF` отключает тесты; `CMAKE_PREFIX_PATH` —
  если Qt не в стандартных путях.

#### Запуск (main.cpp)

```cpp
qmlRegisterType<Scene3DItem>("SAHW", 1, 0, "Scene3DItem");   // тип для QML
...
QQmlApplicationEngine qmlEngine;
qmlEngine.rootContext()->setContextProperty(QStringLiteral("game"), &engine);
qmlEngine.load(QUrl(QStringLiteral("qrc:/qml/main.qml")));
```

- `qmlRegisterType<T>(uri, major, minor, name)` — регистрация C++-класса в
  QML-типах под URI `SAHW 1.0`; в QML: `import SAHW 1.0` → `Scene3DItem { }`.
- `setContextProperty("game", &engine)` — объект `GameEngine` становится
  доступен в QML как глобальная переменная `game` (у него есть `Q_PROPERTY` и
  `Q_INVOKABLE`-методы — см. ниже).
- CLI-флаги: `--windowed`, `--size WxH`, `--seed N`, `--advance <сек>`,
  `--mute`, `--render-preview <файл>` (headless-рендер кадра в PNG — удобно
  для тестов/скриншотов без дисплея; работает с `QT_QPA_PLATFORM=offscreen`).
- `--advance N` — детерминированное «прокрутить» игровое время на N секунд и
  отрисовать кадр (используется в автотестах и проверках).

#### Логика (GameEngine, QObject)

`src/gameengine.h` (241 строка) — ядро игры, класс `GameEngine : public QObject`:

- **Игровой цикл:** `QTimer m_timer` тикает ~60 Гц; каждый тик —
  `update(dt)`: движение персонажей, ИИ питомцев (голод, таймер «каки»),
  анимации, HUD. Детерминизм: игровой RNG инициализируется сидом (`--seed`),
  `advance()` прокручивает время без отрисовки.
- **Состояние:** `CharacterState` (позиция, фаза ходьбы, направление,
  переносимый предмет, прыжок) — plain struct в `world.h`.
- **Интеграция с QML:**
  - `Q_PROPERTY(int score READ score NOTIFY hudChanged)` — свойство Qt:
    QML читает `game.score`, при `emit hudChanged()` значение обновляется в
    UI. 12 таких свойств (score, fedCount, hintText, carryText, toastText…).
  - `Q_INVOKABLE void newGame()` / `keyPress(int key, ...)` — методы,
    вызываемые из QML (`game.keyPress(Qt.Key_Left)`).
  - Сигналы — QML-обработчики: `onHudChanged`, `onToastChanged` и т.п.
- **Звук:** `initAudio()` заполняет карту `m_sounds` (имя → `QSoundEffect`);
  `playSound(name)` проигрывает эффект. Все эффекты — WAV (см. `8b5f007`).
  `--mute` — флаг `m_muted`, `playSound` ничего не проигрывает.

#### Рендер (ScenePainter + Scene3DItem)

- `Scene3DItem : public QQuickPaintedItem` (`scene3ditem.h`, 31 строка) —
  мост C++→QML: QML-элемент, который рисует себя через `paint(QPainter*)`.
  Перерисовывается по сигналу кадра от движка (`m_frameConnection` —
  `QMetaObject::Connection` от `connect(engine, &GameEngine::frameReady, ...)`)
  и вызывает `QQuickPaintedItem::update()` → `paint()`.
- `ScenePainter` (2542 строки) — **программный 3D-рендер на QPainter 2D**:
  нет OpenGL/QSG; мировые точки проецируются в экранные координаты методом
  `project()` (перспектива, константы камеры — строки 21–26), спрайты
  рисуются как billboard-ы (`drawBillboard`: вписывание QImage в мировую
  высоту, зеркальный `flip`), сортировка по глубины (z-порядок отрисовки).
  Сцена: земля, дом, предметы, персонажи, предметы в руках, речевые пузыри.
- Спрайты кэшируются: `sprite(name)` — HashMap `QString → QImage`, загрузка
  из `qrc:/assets/sprites/...` один раз.

#### QML-интерфейс (qml/main.qml, 423 строки)

- `import QtQuick 2.15`, `import SAHW 1.0`; окно `Window` с `color: "#78b8e2"`.
- Контекстные свойства из C++: `startWindowed`, `initialWidth/Height`
  (см. main.cpp).
- Обвязка: `Scene3DItem { engine: game }` — 3D-сцена; поверх — HUD-карточки
  (счёт, питомцы, подсказки), режим питомцев (`game.petsPlayer`), обработка
  клавиш (`Keys.onPressed` → `game.keyPress(key)`), таймер-обратный отсчёт.
- Свойства-алиасы для удобства: `property bool petsMode: game.petsPlayer`,
  цветовые константы (`ink`, `cream`, `gold`...).
- QML-двигатель — `QQmlApplicationEngine`: сам создаёт окно из
  `qml/main.qml`, не нужен `QGuiApplication::setMainWidget`.

#### Тесты (tests/test_gameengine.cpp, 635 строк, QtTest)

- `QT += testlib`-подход в CMake: цель `test_gameengine` линкует
  `Qt5::Test`; `add_test` регистрирует в CTest.
- Покрытия: движение, подбор/сброс предметов, кормление, уборка, ИИ питомцев,
  направление (см. `2636c06`), секретный ключ.
- Запуск: `cd build && ctest` → `1/1 Passed`.

#### Ассеты

- `assets/sprites/housewife/` — кадры спрайтов домохозяйки (Kenney-паки,
  лицензии в `assets/licenses/`, авторы в `assets/CREDITS.md`).
- `assets/sounds/` — 13 звуков (WAV).
- `resources.qrc` — регистрация всех ассетов (89 строк); путь в коде —
  `qrc:/assets/...`.

---

## Как собирать и запускать (шпаргалка)

```bash
cd /home/majorov/DEV/SAHW
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug   # если Qt не найден: -DCMAKE_PREFIX_PATH=...
cmake --build build -j4
cd build && ctest                              # автотесты (1/1)
./build/sahw --windowed                        # запуск игры
# headless-проверка кадра:
QT_QPA_PLATFORM=offscreen ./build/sahw --windowed --size 800x600 --seed 7 \
  --advance 2 --mute --render-preview /tmp/frame.png
```

- `--render-preview` — рендерит один кадр в PNG и выходит (для скриншотов/CI).
- `--mute` — без звука.
- `--seed N` — детерминированная генерация (питомцы, спавн).

## Словарь механизмов (кратко)

| Механизм | Что делает | Где в проекте |
|---|---|---|
| `Q_OBJECT` + moc | сигналы/слоты/свойства Qt | все классы с `Q_OBJECT` |
| `Q_PROPERTY` | свойство для чтения/записи из QML | `gameengine.h` (12 шт.), `scene3ditem.h` |
| `Q_INVOKABLE` | метод, вызываемый из QML | `game.newGame()`, `game.keyPress()` |
| сигналы/слоты | событийная связь C++↔QML | `hudChanged` → `onHudChanged` в QML |
| `setContextProperty` | глобальный C++-объект в QML | `game`, `startWindowed` в `main.cpp` |
| `qmlRegisterType` | C++-тип как QML-элемент | `Scene3DItem` в `SAHW 1.0` |
| `QQuickPaintedItem` | QML-элемент с `paint(QPainter*)` | `Scene3DItem` |
| AUTORCC / `rcc` | вшивание ассетов в бинарь | `resources.qrc` |
| `QSoundEffect` | короткие звуковые эффекты | `initAudio()`/`playSound()` |
| CTest | запуск автотестов | `ctest` в `build/` |
