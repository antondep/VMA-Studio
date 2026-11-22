# VMA Static Analyzer for VS Code

Підкреслює прямо в коді проблеми, знайдені аналізатором VMA-Studio
(правила 501, 502, 517, 523, 560, 570, 593, 606).

- При відкритті папки перевіряються **всі** C/C++ файли проєкту – усі попередження одразу у вкладці **Problems**.
- Далі кожен файл перевіряється заново при збереженні.
- Підкреслюється весь проблемний вираз, при наведенні видно повідомлення і номер правила (`V501`).
- Усі попередження – на вкладці **Problems** (`Ctrl+Shift+M`).
- Статус у рядку стану: `✓ VMA` / `⚠ VMA 3`. Клік відкриває лог.

## Встановлення

```bash
code --install-extension vma-analyzer-0.3.0.vsix
```

## Автоматичне визначення проєкту

Нічого налаштовувати для кожного проєкту не потрібно. Для кожного файлу розширення саме вибирає прапорці:

1. `compile_commands.json` у проєкті (корінь, `build/`, `out/`, `cmake-build-*`, …);
2. якщо його немає, але є `CMakeLists.txt` – один раз запускає `cmake` і генерує
   `compile_commands.json` у службовій папці VS Code (у ваш проєкт нічого не пишеться);
   при зміні `CMakeLists.txt` – генерує заново;
3. інакше – `compilerArgs` + автоматичні `-I` для папки файлу та `include/`, `inc/`, `src/` вище по дереву.

Що саме вибрано, видно в лозі (**VMA: Show Log**).

## Налаштування (`settings.json`)

| Опція | За замовчуванням | Опис |
|---|---|---|
| `vmaAnalyzer.executablePath` | `vma-analyzer` | Шлях до бінарника або ім'я в `PATH` (порожнє = за замовчуванням) |
| `vmaAnalyzer.compilerArgs` | `["-std=c++20"]` | Прапорці компілятора (`-Iinclude` тощо) |
| `vmaAnalyzer.compileCommandsDir` | `""` | Примусово вказати папку з `compile_commands.json` (зазвичай не потрібно) |
| `vmaAnalyzer.autoDetect` | `true` | Автоматичне визначення (див. вище) |
| `vmaAnalyzer.autoGenerateCompileCommands` | `true` | Генерувати `compile_commands.json` для CMake-проєктів |
| `vmaAnalyzer.cmakeArgs` | `[]` | Додаткові аргументи для цього `cmake` |
| `vmaAnalyzer.rules` | `""` | Лише вибрані правила, напр. `501,517` |
| `vmaAnalyzer.runOnSave` / `runOnOpen` | `true` | Коли запускати |
| `vmaAnalyzer.analyzeProjectOnStartup` | `true` | Перевіряти весь проєкт при відкритті папки |
| `vmaAnalyzer.exclude` | `build`, `third_party`, … | Що пропускати при перевірці проєкту |
| `vmaAnalyzer.parallelJobs` | `0` (½ ядер) | Скільки файлів перевіряти паралельно |
| `vmaAnalyzer.showCompilerErrors` | `true` | Показувати помилки компіляції Clang |

## Команди (`Ctrl+Shift+P`)

- **VMA: Analyze Whole Project** (також у контекстному меню Explorer)
- **VMA: Analyze Current File**
- **VMA: Clear Warnings**
- **VMA: Show Log**
- **VMA: Re-detect Project Configuration**

Потрібна версія аналізатора з підтримкою `--format=json`.
