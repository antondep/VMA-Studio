# VMA Static Analyzer for VS Code
 
Underlines problems found by the VMA-Studio static analyzer directly in your C/C++ code.
 
- When a folder is opened, **all** C/C++ files of the project are checked, and every warning appears in the **Problems** tab right away.
- After that, each file is checked again every time you save it.
- The whole problematic expression is underlined. Hover over it to see the message and the rule ID (e.g. `V501`).
- All warnings are listed in the **Problems** tab (`Ctrl+Shift+M`).
- The status bar shows `✓ VMA` or `⚠ VMA 3`. Click it to open the log.
## Installation
 
```bash
code --install-extension vma-analyzer-0.3.0.vsix
```
 
The extension runs the `vma-analyzer` command, so the analyzer itself must be built and installed first (see the main README of the VMA-Studio repository).
 
## Automatic project detection
 
No per-project setup is needed. For every file the extension chooses the compiler flags itself:
 
1. `compile_commands.json` in the project (root, `build/`, `out/`, `cmake-build-*`, …);
2. if there is none but there is a `CMakeLists.txt`, it runs `cmake` once and generates `compile_commands.json` in its own storage folder (nothing is written into your project). It is regenerated whenever `CMakeLists.txt` changes;
3. otherwise it uses `compilerArgs` plus automatic `-I` flags for the file's folder and any `include/`, `inc/`, `src/` folders above it.
The log shows which option was used (**VMA: Show Log**).
 
## Settings (`settings.json`)
 
| Setting | Default | Description |
|---|---|---|
| `vmaAnalyzer.executablePath` | `vma-analyzer` | Path to the analyzer binary or its name on `PATH` (empty = default) |
| `vmaAnalyzer.compilerArgs` | `["-std=c++20"]` | Compiler flags (`-Iinclude`, etc.) |
| `vmaAnalyzer.compileCommandsDir` | `""` | Force a folder with `compile_commands.json` (usually not needed) |
| `vmaAnalyzer.autoDetect` | `true` | Automatic detection (see above) |
| `vmaAnalyzer.autoGenerateCompileCommands` | `true` | Generate `compile_commands.json` for CMake projects |
| `vmaAnalyzer.cmakeArgs` | `[]` | Extra arguments for that `cmake` run |
| `vmaAnalyzer.rules` | `""` | Run only selected rules, e.g. `501,517` |
| `vmaAnalyzer.runOnSave` / `runOnOpen` | `true` | When to run |
| `vmaAnalyzer.analyzeProjectOnStartup` | `true` | Check the whole project when a folder is opened |
| `vmaAnalyzer.exclude` | `build`, `third_party`, … | What to skip when checking the project |
| `vmaAnalyzer.parallelJobs` | `0` (½ of cores) | How many files to check in parallel |
| `vmaAnalyzer.showCompilerErrors` | `true` | Show Clang compilation errors |
 
## Commands (`Ctrl+Shift+P`)
 
- **VMA: Analyze Whole Project** (also in the Explorer context menu)
- **VMA: Analyze Current File**
- **VMA: Clear Warnings**
- **VMA: Show Log**
- **VMA: Re-detect Project Configuration**
Requires a version of the analyzer that supports `--format=json`.
 