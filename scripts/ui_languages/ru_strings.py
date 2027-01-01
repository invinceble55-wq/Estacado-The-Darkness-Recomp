# Russian interface texts (7b): English text -> Russian. Source of
# config/ui_languages/ru.toml (scripts/generate-ui-language.py ru). Keys are
# the exact English texts (scripts/extract-ui-strings.py lists them); "{}"
# marks a value filled in by the code. Technical names (FXAA, SMAA, TAA,
# NVIDIA DLAA, F1 ...) stay as they are and need no entry.
# Corrections from Russian players are welcome (GitHub issues).

NAME = "Русский (Russian)"
WINDOWS = ["ru"]

STRINGS = {
    # Presets and bindings
    "Enhanced (recommended)": "Улучшенный (рекомендуется)",
    "Performance (for weaker PCs)": "Производительность (для слабых ПК)",
    "Original (console look)": "Оригинал (как на консоли)",
    "Custom": "Свой",
    "(none)": "(нет)",
    "Left mouse": "Левая кнопка мыши",
    "Right mouse": "Правая кнопка мыши",
    "Middle mouse": "Средняя кнопка мыши",
    "Mouse 4": "Кнопка мыши 4",
    "Mouse 5": "Кнопка мыши 5",
    "Wheel up": "Колесо вверх",
    "Wheel down": "Колесо вниз",
    "degrees": "градусов",

    # Launcher status and messages
    "No settings saved yet: Steam Deck settings are ready to save.":
        "Настройки ещё не сохранены: настройки для Steam Deck готовы к сохранению.",
    "No settings saved yet: the game starts with the Enhanced settings.":
        "Настройки ещё не сохранены: игра запустится с набором «Улучшенный».",
    "Saved: {}": "Сохранено: {}",
    "Saved: custom settings": "Сохранено: свои настройки",
    "Settings unavailable": "Настройки недоступны",
    "Settings file problem": "Проблема с файлом настроек",
    "Preset unavailable": "Набор недоступен",
    "Loaded preset {}. Save to use it.": "Загружен набор {}. Сохраните, чтобы применить.",
    "Settings not saved": "Настройки не сохранены",
    "The Enhanced preset is missing from the package.": "В пакете нет набора «Улучшенный».",
    "Nothing to save.": "Нечего сохранять.",
    "Saved. The game uses these settings the next time it starts.":
        "Сохранено. Игра применит эти настройки при следующем запуске.",
    "Already running": "Игра уже запущена",
    "The game is already running. Saved settings apply at its next start.":
        "Игра уже запущена. Сохранённые настройки применятся при следующем запуске.",
    "Launch failed": "Не удалось запустить",
    "Unable to check whether the game is running.": "Не удалось проверить, запущена ли игра.",
    "Unable to start TheDarkness.exe.": "Не удалось запустить TheDarkness.exe.",
    "Choose the game folder (it contains default.xex)": "Выберите папку игры (в ней лежит default.xex)",
    "Choose the folder of the older version (it contains TheDarkness.exe)":
        "Выберите папку старой версии (в ней лежит TheDarkness.exe)",
    "Choose the disc image": "Выберите образ диска",
    "Choose the language pack (.zip)": "Выберите языковой пакет (.zip)",
    "No default.xex in that folder. Choose the folder that contains default.xex.":
        "В этой папке нет default.xex. Выберите папку, в которой лежит default.xex.",
    "Unable to read default.xex.": "Не удалось прочитать default.xex.",
    "Unable to save the game location.": "Не удалось сохранить расположение игры.",
    "Game files ready.": "Файлы игры готовы.",
    "Unable to use this disc image.": "Этот образ диска не подходит.",
    "The disc image has no default.xex.": "В образе диска нет default.xex.",
    "The extraction folder already exists. Choose that game folder if it contains default.xex, or move it before trying again.":
        "Папка для распаковки уже существует. Если в ней есть default.xex, выберите её как папку игры. Иначе переместите её и повторите попытку.",
    "Not enough free disk space for extraction.": "Недостаточно места на диске для распаковки.",
    " MB needed": " МБ требуется",
    "Extraction cancelled.": "Распаковка отменена.",
    "Extraction failed.": "Не удалось распаковать.",
    "Unable to rename the extracted folder.": "Не удалось переименовать распакованную папку.",
    "Game files": "Файлы игры",
    "The game needs your own copy of The Darkness for Xbox 360 (the USA/Europe disc, or a release with the same code such as a localised one). Choose a disc image (.iso) or a folder with the extracted game files (the folder that contains default.xex). Disc image extraction folder (about 7 GB)":
        "Для игры нужна ваша собственная копия The Darkness для Xbox 360 (диск USA/Europe или издание с тем же кодом, например локализованное). Выберите образ диска (.iso) или папку с распакованными файлами игры (папку, в которой лежит default.xex). Папка для распаковки образа диска (около 7 ГБ)",
    "Choose game folder...": "Выбрать папку игры...",
    "Choose disc image...": "Выбрать образ диска...",
    "Checking the game files...": "Проверка файлов игры...",
    "Extracting the disc image: {} of {} MB": "Распаковка образа диска: {} из {} МБ",
    "Cancel": "Отмена",
    "Download failed.": "Не удалось скачать.",
    "Downloading the language pack: {} of {} MB": "Загрузка языкового пакета: {} из {} МБ",
    "Installing the language pack...": "Установка языкового пакета...",
    "The game's own text (menus, messages, subtitles) needs the Arabic language pack.":
        "Для текста самой игры (меню, сообщения, субтитры) нужен арабский языковой пакет.",
    "Set up the game files first.": "Сначала подготовьте файлы игры.",
    "Install": "Установить",
    "Download and install": "Скачать и установить",
    "Install from file...": "Установить из файла...",
    "Language pack installed.": "Языковой пакет установлен.",
    "Automatic here: {}": "Автоматически здесь: {}",
    " for a {} x {} screen": " для экрана {} x {}",
    " (measured on this graphics card)": " (измерено на этой видеокарте)",
    " (estimated; the game measures the card on its first start)":
        " (оценка; игра измерит видеокарту при первом запуске)",
    "The Darkness (Xbox 360)  |  Settings": "The Darkness (Xbox 360)  |  Настройки",
    "About": "О программе",
    "Checking the release...": "Проверка выпуска...",
    "Downloading update...": "Загрузка обновления...",
    "Verifying files...": "Проверка файлов...",
    "Installing and restarting...": "Установка и перезапуск...",
    "Update failed": "Ошибка обновления",
    "Update": "Обновление",
    "Wait for setup to finish.": "Дождитесь завершения установки.",
    "Update available: {}": "Доступно обновление: {}",
    "Downloads, verifies and installs the update, then restarts the launcher.":
        "Скачивает, проверяет и устанавливает обновление, затем перезапускает лаунчер.",
    "Automatic": "Автоматически",
    "The launcher's language. The game's own language is in the Language section.":
        "Язык лаунчера. Язык самой игры выбирается в разделе «Язык».",
    "Preset": "Набор",
    "{} unsaved change": "Несохранённых изменений: {}",
    "{} unsaved changes": "Несохранённых изменений: {}",
    "No changes. Play starts with these settings.": "Изменений нет. «Играть» запускает игру с этими настройками.",
    "All settings saved.": "Все настройки сохранены.",
    "Revert": "Отменить",
    "Reverted to the saved settings.": "Возвращены сохранённые настройки.",
    "Save": "Сохранить",
    "Safe mode": "Безопасный режим",
    "Starts once with the Original preset. Your saved settings are kept.":
        "Один запуск с набором «Оригинал». Ваши сохранённые настройки не меняются.",
    "Save and play": "Сохранить и играть",
    "Play": "Играть",
    "OK": "ОК",
    "Close the game first": "Сначала закройте игру",
    "Saves can be imported while the game is not running.": "Сохранения можно импортировать, только когда игра не запущена.",
    "Saves imported": "Сохранения импортированы",
    "Saves not imported": "Сохранения не импортированы",
    "Open saves folder": "Папка сохранений",
    "This folder has saves of an older version that were not copied, because {} already has saves.":
        "В этой папке есть сохранения старой версии, которые не были скопированы, потому что в {} уже есть сохранения.",
    "Use this folder's saves": "Взять сохранения отсюда",
    "Keep the current saves": "Оставить текущие",
    "{} runs The Darkness (Xbox 360) as a native Windows program, recompiled from your own copy of the game. It is a fan project, not affiliated with or endorsed by the game's publishers or rights holders.":
        "{} запускает The Darkness (Xbox 360) как обычную программу Windows, перекомпилированную из вашей собственной копии игры. Это фанатский проект, не связанный с издателями игры и правообладателями и не одобренный ими.",
    "Version {}": "Версия {}",
    "Check for updates when the launcher starts": "Проверять обновления при запуске лаунчера",
    "Built with ReXGlue (BSD-3-Clause, based on Xenia), XenonRecomp (MIT), Dear ImGui, SDL3, toml++, FFmpeg and libmspack (LGPL-2.1) and other open-source components.":
        "Создано с помощью ReXGlue (BSD-3-Clause, на основе Xenia), XenonRecomp (MIT), Dear ImGui, SDL3, toml++, FFmpeg и libmspack (LGPL-2.1) и других компонентов с открытым исходным кодом.",
    "Upscalers in this folder: {}.": "Апскейлеры в этой папке: {}.",
    "NVIDIA DLSS: this program uses NVIDIA DLSS. NVIDIA, GeForce RTX and NVIDIA DLSS are trademarks of NVIDIA Corporation.":
        "NVIDIA DLSS: эта программа использует NVIDIA DLSS. NVIDIA, GeForce RTX и NVIDIA DLSS — товарные знаки NVIDIA Corporation.",
    "The licence texts are in the licenses folder. Crash reports (runtime_crash.log and .dmp files) are in the logs folder: attach them to a bug report.":
        "Тексты лицензий — в папке licenses. Отчёты о сбоях (runtime_crash.log и файлы .dmp) — в папке logs: приложите их к сообщению об ошибке.",
    "Saves and settings: {}": "Сохранения и настройки: {}",
    "Saves and settings: in this folder ({}).": "Сохранения и настройки: в этой папке ({}).",
    "Import saves...": "Импорт сохранений...",
    "Licences": "Лицензии",
    "Logs": "Журналы",
    "Your saves and settings could not be copied to {}: {}. The game keeps using this folder and tries again at its next start.":
        "Не удалось скопировать сохранения и настройки в {}: {}. Игра продолжит использовать эту папку и попробует снова при следующем запуске.",
    "Your saves and settings were copied to {} and every copy was checked. The game uses them from there now; the originals in this folder stay unchanged as a backup.":
        "Сохранения и настройки скопированы в {}, каждая копия проверена. Теперь игра берёт их оттуда; оригиналы в этой папке остаются без изменений как резервная копия.",

    # Settings panel and F1 overlay
    "(not set)": "(не задано)",
    "Press a key or mouse button": "Нажмите клавишу или кнопку мыши",
    "{} is reserved - press another key": "{} занята — нажмите другую клавишу",
    "On": "Вкл.",
    "Off": "Выкл.",
    "applies now": "сразу",
    "next start": "после перезапуска",
    "Reset": "Сброс",
    "Back to the default ({})": "Вернуть значение по умолчанию ({})",
    "Also bound to {}": "Также назначено на {}",
    "Advanced": "Дополнительно",
    "SETTINGS": "НАСТРОЙКИ",
    "{} or Esc to return to the game (controller: Back + Start or B)":
        "{} или Esc — вернуться в игру (геймпад: Back + Start или B)",
    "{} or Esc to return to the game": "{} или Esc — вернуться в игру",
    "Settings are not available in this build.": "В этой сборке настройки недоступны.",
    "Changes are not saved in this session (safe mode or test launch).":
        "В этом сеансе изменения не сохраняются (безопасный режим или тестовый запуск).",
    "Changes are saved automatically. \"next start\" settings take effect the next time the game starts.":
        "Изменения сохраняются автоматически. Настройки с пометкой «после перезапуска» вступят в силу при следующем запуске игры.",
    "Resume": "Продолжить",
    "Quit game": "Выйти из игры",
    "Quit the game? Progress since the last checkpoint or save is lost.":
        "Выйти из игры? Прогресс после последней контрольной точки или сохранения будет потерян.",

    # Detection notes
    "Uncapped (with VSync Off)": "Без ограничения (с выключенной VSync)",
    "Half the display refresh": "Половина частоты экрана",
    "Display refresh": "Частота экрана",
    " (Original)": " (оригинал)",
    " - Recommended": " — рекомендуется",
    " - may stutter without G-SYNC/FreeSync": " — возможны рывки без G-SYNC/FreeSync",
    "Your monitor: {} Hz": "Ваш монитор: {} Гц",
    " - recommended {} FPS": " — рекомендуется {} FPS",
    "Arabic language pack installed: menus, messages and subtitles in Arabic (speech stays English).":
        "Арабский языковой пакет установлен: меню, сообщения и субтитры на арабском (речь остаётся английской).",
    "Arabic language pack installed: menus and messages in Arabic (speech stays English).":
        "Арабский языковой пакет установлен: меню и сообщения на арабском (речь остаётся английской).",
    "Arabic sets this launcher and the in-game settings to Arabic. The game's own text needs an Arabic language pack in {}.":
        "Арабский переводит лаунчер и внутриигровые настройки на арабский. Для текста самой игры нужен арабский языковой пакет в {}.",
    "No texture pack installed. Packs go in {}.": "Пакет текстур не установлен. Пакеты кладутся в {}.",
    "Installed: {} texture, {} on disk. Needs about {} more video memory":
        "Установлено: текстур — {}, на диске {}. Нужно примерно на {} больше видеопамяти",
    "Installed: {} textures, {} on disk. Needs about {} more video memory":
        "Установлено: текстур — {}, на диске {}. Нужно примерно на {} больше видеопамяти",
    " (this graphics card has {})": " (у этой видеокарты {})",
    "That is more than a quarter of this card's video memory: the game may stutter or fail to load the pack. Lower the internal scale or leave this off.":
        "Это больше четверти видеопамяти этой видеокарты: игра может подтормаживать или не загрузить пакет. Уменьшите внутренний масштаб или оставьте выключенным.",
    " - needs an NVIDIA RTX card, TAA is used": " — нужна видеокарта NVIDIA RTX, используется TAA",
    " - not installed, TAA is used": " — не установлено, используется TAA",
    "A detailed report is in ": "Подробный отчёт: ",
    "This version of The Darkness runs different code, which this release cannot run yet. Supported: the Xbox 360 USA/Europe disc and copies with the same code (for example localised releases).":
        "Эта версия The Darkness содержит другой код, который этот выпуск пока не запускает. Поддерживается диск Xbox 360 USA/Europe и копии с тем же кодом (например, локализованные издания).",

    # Sections
    "Display": "Экран",
    "Performance / Frame Rate": "Частота кадров",
    "Graphics Quality": "Качество графики",
    "Camera": "Камера",
    "Controls": "Управление",
    "Key bindings": "Назначение клавиш",
    "Audio": "Звук",
    "Achievements": "Достижения",
    "Language": "Язык",

    # Settings and choices
    "Output resolution": "Разрешение вывода",
    "Native desktop": "Как у рабочего стола",
    "Window mode": "Режим окна",
    "Windowed": "В окне",
    "Borderless": "Без рамки",
    "Fill wide and tall screens": "Заполнять широкие и высокие экраны",
    "On (recommended)": "Вкл. (рекомендуется)",
    "Off, falling back to On without tearing support": "Выкл. (Вкл., если разрывы не поддерживаются)",
    "Low latency": "Низкая задержка",
    "Frame queue": "Очередь кадров",
    "Frame rate": "Частота кадров",
    "30 (Original)": "30 (оригинал)",
    "Custom cap (Advanced)": "Своё ограничение (дополнительно)",
    "Custom frame cap (FPS, 0 = off)": "Своё ограничение кадров (FPS, 0 = выкл.)",
    "Game simulation rate": "Частота игровой симуляции",
    "30 per second (Original)": "30 в секунду (оригинал)",
    "60 per second": "60 в секунду",
    "120 per second": "120 в секунду",
    "How often movement, physics, characters and scripts advance. The console game used 30; higher rates move everything in smaller steps at the same speed. If something in the story misbehaves, choose 30 and restart.":
        "Как часто обновляются движение, физика, персонажи и сценарии. На консоли было 30; при более высокой частоте всё движется меньшими шагами с той же скоростью. Если что-то в сюжете работает неправильно, выберите 30 и перезапустите игру.",
    "Menu frame rate": "Частота кадров в меню",
    "Frame generation (NVIDIA DLSS)": "Генерация кадров (NVIDIA DLSS)",
    " - needs an NVIDIA RTX card, off": " — нужна видеокарта NVIDIA RTX, выкл.",
    "Experimental. Shows extra frames that NVIDIA's AI model generates between the rendered ones (2x shows twice the rendered frame rate). Needs a GeForce RTX 40 or 50 card (3x and 4x: RTX 50) and turns NVIDIA Reflex on. The HUD and subtitles are generated too, so they may smear a little. Applies at the next start.":
        "Экспериментально. Показывает дополнительные кадры, которые ИИ-модель NVIDIA создаёт между отрисованными (2x — вдвое больше кадров, чем отрисовано). Нужна видеокарта GeForce RTX 40 или 50 (3x и 4x: RTX 50); включает NVIDIA Reflex. Интерфейс и субтитры тоже генерируются, поэтому могут слегка размываться. Применяется после перезапуска.",
    "Reduced (saves power)": "Пониженная (экономит энергию)",
    "Same as gameplay": "Как в игре",
    "Internal scale": "Внутренний масштаб",
    "Anti-aliasing": "Сглаживание",
    "Environment reflections": "Отражения окружения",
    "Path tracing (DirectX 12)": "Трассировка путей (DirectX 12)",
    "Low (1 bounce)": "Низкое (1 отскок)",
    "High (2 bounces)": "Высокое (2 отскока)",
    "Experimental. Reflects nearby surfaces using screen depth and a 3D cache of recent views. Missing or moving objects can leave gaps or trails. Restart to apply.": "Экспериментально. Отражения рассчитываются по глубине кадра и 3D-кэшу недавних ракурсов. Возможны пробелы и следы движения. Требуется перезапуск.",
    "Full (scene lighting, 3 bounces)": "Полная (освещение сцены, 3 отскока)",
    "Low and High add indirect light from recent views. Full traces six paths through campaign geometry with direct shadows, reflections and up to three bounces. Builds the scene locally while you play. High GPU cost. Restart to apply.": "Низкое и высокое качество добавляют непрямой свет по недавним кадрам. Полная трассировка рассчитывает шесть путей по геометрии уровня, включая тени, отражения и до трёх отскоков. Сцена строится локально во время игры. Высокая нагрузка на видеокарту. Требуется перезапуск.",
    "Ray tracing (screen-space AO)": "Трассировка лучей (экранное затенение)",
    "Low (6 rays)": "Низкая (6 лучей)",
    "High (12 rays)": "Высокая (12 лучей)",
    "Traces short rays against visible scene depth to shade corners and contact areas. Off-screen objects cannot cast shadows. This effect uses compute shaders, without hardware DXR. Higher settings cost more GPU time. Applies at the next start.":
        "Короткие лучи по видимой глубине сцены затеняют углы и места соприкосновения. Объекты за пределами экрана не отбрасывают тени. Используются вычислительные шейдеры без аппаратного DXR. Высокое качество требует больше ресурсов видеокарты. Изменения вступят в силу при следующем запуске.",
    "Multisampling (MSAA)": "Мультисэмплинг (MSAA)",
    "Always 4x (recommended)": "Всегда 4x (рекомендуется)",
    "Automatic (game)": "Автоматически (как в игре)",
    "Always 2x": "Всегда 2x",
    "Glow reconstruction": "Восстановление свечения",
    "Upscaling": "Масштабирование",
    "Off (bilinear)": "Выкл. (билинейное)",
    "AMD CAS sharpening": "Резкость AMD CAS",
    "Anisotropic filtering": "Анизотропная фильтрация",
    "Title-selected": "Как выбрала игра",
    "Motion blur": "Размытие в движении",
    "Graphics API": "Графический API",
    "DirectX 12": "DirectX 12",
    "Vulkan (experimental)": "Vulkan (экспериментально)",
    "Automatic uses DirectX 12 on hardware and Vulkan on Wine with llvmpipe. Experimental Vulkan supports 1x to 3x (4K). Automatic scale uses 1x. HD textures, advanced lighting, upscaling and frame generation require DirectX 12. Your settings are preserved. Restart to apply. Use Safe mode to recover.": "Автовыбор использует DirectX 12 на видеокарте и Vulkan в Wine с llvmpipe. Экспериментальный Vulkan поддерживает масштаб от 1x до 3x (4K). Автоматический масштаб равен 1x. HD-текстуры, улучшенное освещение, масштабирование и генерация кадров требуют DirectX 12. Настройки сохраняются. Перезапустите игру. При сбое выберите безопасный режим.",
    "Automatic HD textures": "Автоматические HD-текстуры",
    "2x (recommended)": "2x (рекомендуется)",
    "4x (more detail)": "4x (больше деталей)",
    "Builds sharper close-up textures from your own game as you play. No downloads or texture pack needed. Start with 2x. 4x uses more video memory and falls back to 2x for large textures. Installed packs take priority. Restart to apply.": "Улучшает текстуры вблизи во время игры. Скачивать или устанавливать пакеты не нужно. Начните с 2x. Режим 4x требует больше видеопамяти и использует 2x для крупных текстур. Установленные пакеты имеют приоритет. Требуется перезапуск.",
    "Subtitle size": "Размер субтитров",
    "Subtitle background": "Фон субтитров",
    "Skip startup logos": "Пропускать заставки",
    "Large": "Крупный",
    "Extra large": "Очень крупный",
    "PlayStation buttons": "Кнопки PlayStation",
    "Enlarge dialogue when subtitles are enabled in the game. Restart to apply.": "Увеличить текст диалогов, если в игре включены субтитры. Требуется перезапуск.",
    "Place a dark panel behind dialogue subtitles. Restart to apply.": "Затемнить фон субтитров в диалогах. Требуется перезапуск.",
    "Advance skippable logos at startup. Stops at the title screen.": "Пропускает заставки при запуске до титульного экрана.",
    "The buttons the game's prompts show. Automatic shows the keys you bound while you play with keyboard and mouse, and Xbox buttons again as soon as you use a controller. Choose PlayStation for Cross, Circle, Square and Triangle.": "Автоматический режим показывает клавиши или кнопки Xbox в зависимости от устройства. Выберите PlayStation для обозначений кнопок этого геймпада.",
    "HD texture packs": "HD-пакеты текстур",
    "Temporal anti-aliasing": "Временное сглаживание",
    "AMD FSR 3.1 (native AA)": "AMD FSR 3.1 (сглаживание без масштабирования)",
    "Intel XeSS (native AA)": "Intel XeSS (сглаживание без масштабирования)",
    "Field of view (degrees)": "Поле зрения (градусы)",
    "Keyboard / mouse": "Клавиатура и мышь",
    "Mouse look": "Обзор мышью",
    "Native (1:1)": "Прямой (1:1)",
    "Right-stick bridge": "Через правый стик",
    "Controller sensitivity": "Чувствительность геймпада",
    "Medium": "Средняя",
    "Low": "Низкая",
    "High": "Высокая",
    "Invert controller Y": "Инверсия оси Y геймпада",
    "Vibration strength": "Сила вибрации",
    "5.1 surround sound": "Объёмный звук 5.1",
    "Send six channels to your playback device. Configure 5.1 speakers in your system first. Falls back to stereo if the device rejects 5.1. Restart the game to apply.":
        "Вывод шести каналов звука. Сначала настройте систему 5.1 в параметрах звука. Если устройство не поддерживает 5.1, игра переключится на стерео. Перезапустите игру для применения.",
    "Master volume": "Общая громкость",
    "Mouse sensitivity": "Чувствительность мыши",
    "Invert mouse Y": "Инверсия оси Y мыши",
    "Achievement notifications": "Уведомления о достижениях",
    "Cheats": "Читы",
    "God mode": "Режим бога",
    "Give all weapons and Darkness powers": "Всё оружие и силы Тьмы",
    "Nothing can kill Jackie. This is the game developers' own god mode. Not kept in your saves: turn it off and the game is normal again. Achievements still unlock while it is on.":
        "Джеки ничто не может убить. Это собственный режим бога разработчиков игры. В сохранения не попадает: выключите — и игра снова обычная. Достижения при этом открываются как обычно.",
    "Gives every weapon and the highest Darkness and Demon Arm levels (the developers' own give-all), at each game start while on and as soon as you turn it on in game. This permanently changes your save and can break story events or leave weapons invisible. Back up your save first. Achievements still unlock.":
        "Даёт всё оружие и высшие уровни Тьмы и Руки демона (собственная команда разработчиков) при каждом запуске игры, пока включено, и сразу при включении в игре. Это необратимо меняет сохранение. Сюжетные события могут перестать срабатывать, а оружие может стать невидимым. Сначала сделайте резервную копию сохранения. Достижения открываются как обычно.",
    "Automatic (Windows language)": "Автоматически (язык Windows)",
    "English": "Английский",
    "German": "Немецкий",
    "French": "Французский",
    "Spanish": "Испанский",
    "Italian": "Итальянский",
    "Mouse/keyboard slot (0-3)": "Слот мыши и клавиатуры (0-3)",
    "0 - Player 1": "0 — игрок 1",
    "1 - Player 2": "1 — игрок 2",
    "2 - Player 3": "2 — игрок 3",
    "3 - Player 4": "3 — игрок 4",
    "Stick-bridge acceleration": "Ускорение (через стик)",
    "Stick-bridge smoothing": "Сглаживание (через стик)",
    "4x Detail (surface contrast)": "4x Детали (контраст поверхностей)",
    "Photo Mode key": "Клавиша фоторежима",
    "Photo Mode with both sticks": "Фоторежим нажатием обоих стиков",
    "Open or close Photo Mode during play. If this matches the settings key, Photo Mode uses F6 (F5 if settings uses F6). Restart to apply.": "Открыть или закрыть фоторежим во время игры. При совпадении с клавишей настроек используется F6 (или F5, если настройки открываются по F6). Нужен перезапуск игры.",
    "Click both sticks together to open or close Photo Mode. Disable to pass stick clicks directly to the game. Restart to apply.": "Нажмите оба стика одновременно, чтобы открыть или закрыть фоторежим. При отключении игра получает нажатия напрямую. Нужен перезапуск игры.",
    "Settings overlay key": "Клавиша меню настроек",
    "Button prompts": "Подсказки кнопок",
    "Xbox buttons": "Кнопки Xbox",
    "Keyboard keys": "Клавиши клавиатуры",
    "Move forward (left stick up)": "Вперёд (левый стик вверх)",
    "Move back (left stick down)": "Назад (левый стик вниз)",
    "Move left (left stick left)": "Влево (левый стик влево)",
    "Move right (left stick right)": "Вправо (левый стик вправо)",
    "A button: use": "Кнопка A: использовать",
    "B button: reload": "Кнопка B: перезарядка",
    "X button: redirect": "Кнопка X: перенаправить",
    "Y button: jump": "Кнопка Y: прыжок",
    "Right trigger (RT): fire right hand": "Правый курок (RT): огонь правой рукой",
    "Left trigger (LT): fire left hand": "Левый курок (LT): огонь левой рукой",
    "Right bumper (RB): Darkness power": "Правый бампер (RB): сила Тьмы",
    "Left bumper (LB): manifest the Darkness": "Левый бампер (LB): призвать Тьму",
    "Left stick click (LS): crouch": "Нажатие левого стика (LS): присесть",
    "Right stick click (RS): aim": "Нажатие правого стика (RS): прицелиться",
    "D-pad up: Darkness powers": "Крестовина вверх: силы Тьмы",
    "D-pad down: Darkness powers": "Крестовина вниз: силы Тьмы",
    "D-pad left: weapons": "Крестовина влево: оружие",
    "D-pad right: weapons": "Крестовина вправо: оружие",
    "Back button: journal": "Кнопка Back: журнал",
    "Start button: pause": "Кнопка Start: пауза",
    "Guide button": "Кнопка Guide",

    # Descriptions
    "Which display the game opens on.": "На каком мониторе открывается игра.",
    "Size of the game image on screen. Native uses your desktop resolution.":
        "Размер изображения игры на экране. «Как у рабочего стола» — разрешение вашего рабочего стола.",
    "Borderless fills the screen without changing display modes; Windowed opens a movable window.":
        "«Без рамки» заполняет экран без смены видеорежима; «В окне» открывает перемещаемое окно.",
    "Off keeps the original 16:9 picture, with black bars on wider or taller screens. On renders a wider picture on 21:9 and 32:9 screens (more view at the sides) or a taller one on 16:10, so it fills the screen. No change on 16:9 screens. Applies at the next start.":
        "Выкл. оставляет исходную картинку 16:9 с чёрными полосами на более широких или высоких экранах. Вкл. рисует более широкую картинку на экранах 21:9 и 32:9 (больше обзора по бокам) или более высокую на 16:10, чтобы заполнить экран. На экранах 16:9 ничего не меняется. Применяется после перезапуска.",
    "On waits for the display: no tearing, and G-SYNC/FreeSync displays still follow the frame rate. Off shows each frame at once: lowest latency, may tear; needed for Uncapped.":
        "Вкл. ждёт монитор: без разрывов, а мониторы с G-SYNC/FreeSync по-прежнему следуют частоте кадров. Выкл. показывает каждый кадр сразу: минимальная задержка, возможны разрывы; нужно для режима «Без ограничения».",
    "On keeps the game at most two frames ahead of the display, so the picture answers the controls sooner: about a third less delay at 144 Hz with the same frame rate. At 60 FPS the game is never further ahead, so nothing changes there, and with VSync Off frames are shown at once, so it does nothing. Off lets more frames queue up.":
        "Вкл. держит игру не более чем на два кадра впереди монитора, поэтому картинка быстрее отвечает на управление: примерно на треть меньше задержки при 144 Гц с той же частотой кадров. При 60 FPS игра и так не уходит дальше вперёд, поэтому там ничего не меняется, а с выключенной VSync кадры показываются сразу, и настройка ни на что не влияет. Выкл. позволяет копить больше кадров в очереди.",
    "Frames that may wait for the display. 1 responds fastest; 2 evens out uneven frames.":
        "Сколько кадров может ждать монитор. 1 — самый быстрый отклик; 2 выравнивает неровные кадры.",
    "Game speed is the same at every frame rate. With VSync, a rate that divides your monitor's refresh moves evenly; other rates are even only on G-SYNC/FreeSync displays. 30 (Original) keeps the console's pacing.":
        "Скорость игры одинакова при любой частоте кадров. С VSync плавно идёт частота, на которую делится частота монитора; другие частоты плавны только на мониторах с G-SYNC/FreeSync. «30 (оригинал)» сохраняет темп консоли.",
    "Highest frame rate for the Custom setting (0 = no cap).":
        "Наибольшая частота кадров для варианта «Своё ограничение» (0 = без ограничения).",
    "PC SETTINGS": "НАСТРОЙКИ ПК",
    "Options": "Параметры",
    "Back": "Назад",
    "Battery saver (30 FPS)": "Экономия заряда (30 FPS)",
    "Low power (720p, 30 FPS)": "Энергосбережение (720p, 30 FPS)",
    "Reduced targets up to 60 FPS in menus and loading screens. Battery saver targets up to 30 FPS there. Gameplay keeps its own frame rate.":
        "В меню и при загрузке пониженная частота ограничена 60 FPS, а режим экономии заряда ограничен 30 FPS. Частота кадров в игре остаётся прежней.",
    "Renders the 3D scene at a multiple of the console's 1280 x 720, then fits it to your screen (2x on a 1080p screen is supersampling). Automatic times your graphics card on the title screen once, then picks the highest scale that keeps the busiest street at your recommended frame rate (60-120 FPS); until then it guesses from video memory. With Upscaling on Automatic, a scale below your screen uses AMD FSR 1. 3x costs about twice 2x on the graphics card (about 100 FPS on a current high-end card in the busiest street).":
        "Рисует 3D-сцену в кратном консольному 1280 x 720 разрешении и затем подгоняет её под экран (2x на экране 1080p — это суперсэмплинг). «Автоматически» один раз замеряет видеокарту на заставке и выбирает наибольший масштаб, при котором самая нагруженная улица идёт с рекомендуемой частотой кадров (60-120 FPS); до замера масштаб оценивается по объёму видеопамяти. Если «Масштабирование» стоит на «Автоматически», масштаб ниже разрешения экрана использует AMD FSR 1. 3x нагружает видеокарту примерно вдвое сильнее, чем 2x (около 100 FPS на современной топовой видеокарте на самой нагруженной улице).",
    "Smooths jagged edges after rendering. FXAA Extreme is smoother but softer; SMAA finds real edges and keeps textures and text sharper.":
        "Сглаживает зубчатые края после отрисовки. FXAA Extreme сглаживает сильнее, но мягче; SMAA находит настоящие края и сохраняет текстуры и текст более чёткими.",
    "How the rendered image is fitted to your screen. AMD FSR 1 upscales with sharp edges and runs on any graphics card; it also sharpens an image that already matches the screen. Automatic uses FSR 1 only when upscaling (for example 1x internal scale on a 1440p screen) and leaves a 1:1 image untouched. Off stretches with plain bilinear filtering.":
        "Как готовое изображение подгоняется под экран. AMD FSR 1 увеличивает с чёткими краями и работает на любой видеокарте; оно также повышает резкость изображения, которое уже совпадает с экраном. «Автоматически» использует FSR 1 только при увеличении (например, внутренний масштаб 1x на экране 1440p) и не трогает изображение 1:1. «Выкл.» растягивает обычной билинейной фильтрацией.",
    "Keeps textures sharp at glancing angles. 16x is recommended.":
        "Сохраняет чёткость текстур под острыми углами. Рекомендуется 16x.",
    "The game's own edge smoothing of the 3D scene. The console dropped from 4x to 2x when it ran short of graphics time; on PC that switch also reacts to loading hitches and slow menus (37.5 FPS on a 75 Hz screen) and can stay on 2x. Always 4x keeps the console's quality and, above internal scale 1x, is also the faster mode on PC. Always 2x is faster only at 1x. Automatic is the game's own switch.":
        "Собственное сглаживание краёв 3D-сцены. Консоль переходила с 4x на 2x, когда не хватало времени видеочипа; на ПК это переключение реагирует ещё и на подвисания при загрузке и медленные меню (37,5 FPS на экране 75 Гц) и может застрять на 2x. «Всегда 4x» сохраняет консольное качество и при внутреннем масштабе выше 1x на ПК ещё и быстрее. «Всегда 2x» быстрее только при 1x. «Автоматически» — собственное переключение игры.",
    "Above internal scale 1x, keeps the glow around lights and in bright flashes as smooth as on the console. Off draws the glow as in 0.9.0, with a little banding in bright flashes; use it if the glow looks wrong on your graphics card.":
        "При внутреннем масштабе выше 1x свечение вокруг источников света и в ярких вспышках остаётся таким же плавным, как на консоли. «Выкл.» рисует свечение как в 0.9.0, с лёгкими полосами в ярких вспышках; включите этот вариант, если свечение на вашей видеокарте выглядит неправильно.",
    "The game's camera motion blur.": "Размытие камеры в движении, как в игре.",
    "Removes shimmering and jagged edges by combining several frames, at the internal scale (no upscaling). TAA is built in and works on any graphics card. NVIDIA DLAA uses NVIDIA's AI model on GeForce RTX cards. AMD FSR 3.1 and Intel XeSS run on most modern cards. If the chosen one can't start, TAA is used. Best with Anti-aliasing set to Off. Applies at the next start.":
        "Убирает мерцание и зубчатые края, объединяя несколько кадров, во внутреннем масштабе (без увеличения). TAA встроено и работает на любой видеокарте. NVIDIA DLAA использует ИИ-модель NVIDIA на видеокартах GeForce RTX. AMD FSR 3.1 и Intel XeSS работают на большинстве современных видеокарт. Если выбранный вариант не запускается, используется TAA. Лучше всего со «Сглаживанием» в положении «Выкл.». Применяется после перезапуска.",
    "Shows an installed HD texture pack instead of the game's own textures. Packs are made by players and don't come with the game. The whole pack loads in the background from the start (540 MB took under 2 seconds from an NVMe SSD; each original shows until its replacement is ready) and then stays in video memory. Off loads nothing: the game looks and runs as before.":
        "Показывает установленный HD-пакет текстур вместо собственных текстур игры. Пакеты делают игроки, с игрой они не поставляются. Весь пакет загружается в фоне с самого начала (540 МБ — меньше 2 секунд с NVMe SSD; пока замена не готова, показывается оригинал) и остаётся в видеопамяти. «Выкл.» ничего не загружает: игра выглядит и работает как прежде.",
    "Shows \"Achievement unlocked\" with its name at the bottom right of the game when you earn one. Your unlocks are kept either way (in the saves folder, content\\achievements).":
        "Показывает в правом нижнем углу игры «Achievement unlocked» и название, когда вы получаете достижение. Полученные достижения сохраняются в любом случае (в папке сохранений, content\\achievements).",
    "How wide the view is, in horizontal degrees on a 16:9 screen (wider screens see more at the sides). The original is 86. Zooming keeps its magnification.":
        "Ширина обзора в градусах по горизонтали на экране 16:9 (на более широких экранах видно больше по бокам). В оригинале 86. Приближение сохраняет своё увеличение.",
    "Play with keyboard and mouse. A connected controller keeps working.":
        "Игра с клавиатурой и мышью. Подключённый геймпад продолжает работать.",
    "Native turns the camera directly with the mouse (recommended). Right-stick bridge sends the mouse through the controller stick, with its dead zone and ramp.":
        "«Прямой» поворачивает камеру мышью напрямую (рекомендуется). «Через правый стик» передаёт движение мыши через стик геймпада, с его мёртвой зоной и разгоном.",
    "Mouse turning speed. 1.0 turns 0.066 degrees per mouse count.":
        "Скорость поворота мышью. 1.0 — поворот на 0,066 градуса за отсчёт мыши.",
    "Moving the mouse forward looks down.": "Движение мыши вперёд наклоняет взгляд вниз.",
    "Extra speed for fast flicks through the right-stick bridge.":
        "Дополнительная скорость для резких движений в режиме «Через правый стик».",
    "Blends each mouse step with the previous one in the right-stick bridge.":
        "Смешивает каждый шаг мыши с предыдущим в режиме «Через правый стик».",
    "Which controller slot the keyboard and mouse play as.":
        "Каким слотом геймпада считаются клавиатура и мышь.",
    "The game's own controller look sensitivity.": "Собственная чувствительность обзора геймпадом в игре.",
    "Pushing the right stick forward looks down.": "Наклон правого стика вперёд опускает взгляд вниз.",
    "Controller rumble strength.": "Сила вибрации геймпада.",
    "Opens these settings during play (Esc also closes them).":
        "Открывает эти настройки во время игры (Esc тоже закрывает их).",
    "The buttons the game's prompts show. Automatic shows the keys you bound while you play with keyboard and mouse, and Xbox buttons again as soon as you use a controller.":
        "Какие кнопки показывают подсказки игры. «Автоматически» показывает назначенные клавиши, пока вы играете клавиатурой и мышью, и снова кнопки Xbox, как только вы берёте геймпад.",
    "Overall game volume.": "Общая громкость игры.",
    "Language of the game's text and speech. Automatic follows the Windows display language, like the console's dashboard language (English when the game has no such language).":
        "Язык текста и речи игры. «Автоматически» следует языку интерфейса Windows, как язык панели консоли (английский, если в игре нет такого языка). Русского языка в этой версии игры нет; язык лаунчера выбирается вверху справа.",
    "The game's prompts show Xbox buttons; these are the keys and mouse buttons that press them, each named with its action in the game's default controller layout. Click a binding, then press a key or mouse button (F1-F12 are reserved).":
        "Подсказки игры показывают кнопки Xbox; здесь — клавиши и кнопки мыши, которые их нажимают, с действием из стандартной раскладки геймпада. Щёлкните назначение, затем нажмите клавишу или кнопку мыши (F1-F12 зарезервированы).",
    "The Xbox Guide button; the game does not use it.": "Кнопка Xbox Guide; игра её не использует.",
    'Temporal upscaler': 'Временное масштабирование',
    'Upscaler detail': 'Детализация масштабирования',
    'NVIDIA DLSS': 'NVIDIA DLSS',
    'AMD FSR 3.1': 'AMD FSR 3.1',
    'Intel XeSS': 'Intel XeSS',
    'Native AA (DLAA)': 'Только сглаживание (DLAA)',
    'Quality (1.5x)': 'Качество (1,5x)',
    'Balanced (1.7x)': 'Баланс (1,7x)',
    'Performance (2x)': 'Производительность (2x)',
    'Ultra Performance (3x)': 'Ультрапроизводительность (3x)',
    ' - not installed, off': ' — не установлено, выкл.',
    "Draws the game at the internal scale and lets the chosen upscaler build a larger, sharper image from several frames, so a low internal scale looks close to a higher one for much less graphics time. NVIDIA DLSS needs a GeForce RTX card; AMD FSR 3.1 and Intel XeSS run on most modern cards. The HUD and subtitles are kept from the game's own frame. If the upscaler can't start, the game runs as with Off. Applies at the next start.": 'Игра рисуется во внутреннем масштабе, а выбранный апскейлер строит из нескольких кадров изображение крупнее и чётче: низкий внутренний масштаб выглядит почти как более высокий при гораздо меньшей нагрузке на видеокарту. NVIDIA DLSS требует видеокарту GeForce RTX; AMD FSR 3.1 и Intel XeSS работают на большинстве современных видеокарт. Интерфейс и субтитры берутся из собственного кадра игры. Если апскейлер не запускается, игра работает как с «Выкл.». Применяется после перезапуска.',
    'How much larger the upscaled image is than the internal scale: Quality 1.5x, Balanced 1.7x, Performance 2x, Ultra Performance 3x (internal scale 1x with Performance gives a 1440p image for about the cost of 1x). Native AA keeps the size and only removes jagged edges and shimmering (NVIDIA DLAA with DLSS). Used only with a temporal upscaler. Applies at the next start.': 'Во сколько раз увеличенное изображение больше внутреннего масштаба: «Качество» 1,5x, «Баланс» 1,7x, «Производительность» 2x, «Ультрапроизводительность» 3x (внутренний масштаб 1x с «Производительностью» даёт изображение 1440p примерно по цене 1x). «Только сглаживание» сохраняет размер и лишь убирает зубчатые края и мерцание (NVIDIA DLAA с DLSS). Используется только с временным масштабированием. Применяется после перезапуска.',
    'This product uses NVIDIA DLSS.': 'В этом продукте используется NVIDIA DLSS.',
    'NVIDIA, GeForce RTX and DLSS are trademarks of NVIDIA Corporation.': 'NVIDIA, GeForce RTX и DLSS являются товарными знаками NVIDIA Corporation.',
}
