# VMA-Studio

**VMA-Studio** is a static analyzer for C and C++ built on top of **Clang LibTooling**. It finds common logical errors that compile without problems but are almost always bugs, such as `if (a = 3)`, `x = x` or a loop that never runs, and shows them:

- in the **terminal**, in the same format as Clang/GCC, with the faulty code underlined;
- directly in **VS Code**, through the included extension.

```
main.cpp:7:11: warning: suspicious precedence between bitwise '&' and comparison operator [502]
    7 |     if (a & 1 == 0){}
      |         ~~^~~~~~~~
```

---

## Rules

| ID   | What it detects | Example |
|------|-----------------|---------|
| V501 | Identical sub-expressions on both sides of an operator | `b - b`, `x == x` |
| V502 | Bitwise operator mixed with a comparison without parentheses | `a & 1 == 0` |
| V517 | The same condition repeated in an `if` / `else if` chain | `if (x == 1) … else if (x == 1)` |
| V523 | `then` branch is identical to the `else` branch | `if (c) x = 42; else x = 42;` |
| V533 | Loop condition checks one variable, increment changes another | `for (i = 0; i < 10; ++j)` |
| V534 | Loop counter moves away from its bound | `for (i = 0; i > 10; ++i)` |
| V560 | Part of a condition is a constant `true` / `false` | `if (a && true)` |
| V570 | Variable is assigned to itself | `a = a;` |
| V593 | Assignment used as a condition | `if (a = 3)` |
| V606 | Expression is always true / false | `x == 1 && x == 2` |
| V621 | Unsigned loop counter compared with zero | `for (unsigned i = 10; i >= 0; --i)` |
| V654 | Loop condition is false on the first iteration | `for (i = 10; i < 5; ++i)` |

`main.cpp` in the repository contains an example of every rule.

---

## How it works

```
source file → ClangTool → AST → rules → DiagnosticReporter → terminal / JSON → VS Code
```

1. **ClangTool** parses each file exactly like the compiler, using the given flags or a `compile_commands.json`.
2. The result is an **Abstract Syntax Tree (AST)**: a tree of declarations, statements and expressions with full type information.
3. `ASTVisitor` (a `RecursiveASTVisitor`) walks the tree and passes the relevant nodes to the rules:
   - `VisitBinaryOperator` → 501, 502, 570, 606
   - `VisitIfStmt` → 517, 523, 560, 593
   - `VisitForStmt` → 533, 534, 621, 654
4. Each rule is an independent module with one `check()` function. To compare expressions, rules strip parentheses and implicit casts (`IgnoreParenImpCasts`) and compare the structural fingerprints of the sub-trees (`Stmt::Profile`), so `(b) - b` and `b - b` are treated the same way.
5. Rules do not print anything themselves. They pass the location and the source range of the problem to **`DiagnosticReporter`**, which sorts and de-duplicates the warnings and prints them either as clang-style text or as JSON.
6. The **VS Code extension** runs the analyzer with `--format=json` and turns the result into native editor diagnostics (underlines and the *Problems* panel).

---

## Project structure

```
VMA-Studio/
├── CMakeLists.txt
├── main.cpp                  # sample file with one bug for every rule
├── include/
│   ├── parser.hpp            # ASTVisitor, ASTConsumer, FrontendAction
│   ├── diagnostics.hpp       # DiagnosticReporter, list of rules
│   └── rules/ruleNNN.hpp
├── src/
│   ├── parser.cpp            # main(), command-line options, rule dispatch
│   ├── diagnostics.cpp       # text and JSON output
│   └── rules/ruleNNN.cpp     # one file per rule
└── vscode-extension/
    ├── package.json          # extension manifest: commands, settings
    ├── extension.js          # integration with VS Code
    └── lib/
        ├── runner.js         # runs the analyzer and parses its output
        └── detect.js         # detects project build settings
```

---

## How to run the VMA analyzer

Tested on Ubuntu 24.04.

### 1. Install dependencies

```bash
sudo apt install -y git build-essential cmake clang-18 llvm-18-dev libclang-18-dev libzstd-dev
```

### 2. Clone and build

```bash
git clone https://github.com/<your-account>/VMA-Studio.git
cd VMA-Studio
cmake -S . -B build
cmake --build build -j$(nproc)
```

### 3. Check that it works

```bash
./build/analyzer main.cpp -- -std=c++20
```

You should see 13 warnings (one or more for every rule) with the problematic code underlined.

### 4. Make it available everywhere

```bash
sudo ln -sf "$(pwd)/build/analyzer" /usr/local/bin/vma-analyzer
vma-analyzer --list-rules
```

Now you can check any file from any folder:

```bash
vma-analyzer myfile.cpp -- -std=c++20
```

### 5. Install the VS Code extension

In VS Code: `Ctrl+Shift+P` → **Developer: Install Extension from Location...** → select the `vscode-extension` folder of this repository.

Then: `Ctrl+Shift+P` → **Developer: Reload Window**.

VS Code runs the extension directly from this folder, so after `git pull` or any change to the extension code, just reload the window. Do not move or delete the repository folder: both the extension and the `vma-analyzer` link from step 4 point to it.

> If you installed an older `.vsix` version before, remove it first with `code --uninstall-extension vma-studio.vma-analyzer` and restart VS Code.

### 6. Use it

Open any C/C++ project in VS Code (**File → Open Folder**).

- The whole project is checked automatically.
- Problems are underlined right in the code. Hover to see the message.
- All problems are listed in the **Problems** tab (`Ctrl+Shift+M`).
- A file is checked again every time you save it.
- The status bar at the bottom shows `⚠ VMA 13` (number of warnings) or `✓ VMA` (no issues).

No extra setup is needed for other projects.

### If something doesn't work

Click **VMA** in the bottom status bar to open the log.

- **`⊘ VMA` in the status bar.** The analyzer was not found. Repeat step 4.
- **The extension is not listed in the Extensions tab.** Repeat step 5 and make sure you selected the `vscode-extension` folder itself, not the repository root.
- **Red marks with the source `clang`.** This is not a rule warning. It means the analyzer could not compile that part of the code, so that part was not checked. You can hide these marks in Settings (`Ctrl+,`) → `vmaAnalyzer.showCompilerErrors`.
- **`libclangBasic.a does not exist` during build.** Run `sudo apt install libclang-18-dev llvm-18-dev`, then `rm -rf build` and build again.

---

## Command-line reference

```
vma-analyzer [options] <file>... -- [compiler flags]
vma-analyzer [options] -p <build-dir> <file>...
```

Everything after `--` is passed to the compiler (`-std=c++20`, `-Iinclude`, `-DDEBUG`, …). Instead of `--`, `-p <dir>` reads the flags from `compile_commands.json` in that folder. For a CMake project, generate it with `cmake -B build -DCMAKE_EXPORT_COMPILE_COMMANDS=ON`.

| Option | Description |
|--------|-------------|
| `--rules=501,517` | Run only the listed rules (`V501` is accepted too) |
| `--list-rules` | Print all rules and exit |
| `--format=json` | Machine-readable output with exact ranges (used by the extension) |
| `--no-color` | Disable colors (also disabled automatically when output is not a terminal, or when `NO_COLOR` is set) |
| `--no-summary` | Do not print the per-rule summary |
| `--include-headers` | Also report issues inside included headers (by default only the checked file) |
| `--compiler-warnings` | Also show Clang's own warnings (hidden by default; compilation errors are always shown) |

**Exit codes:** `0` — no issues, `1` — warnings found, `2` — invalid options or compilation error. This makes the analyzer easy to use in CI, for example:

```bash
vma-analyzer -p build src/*.cpp || exit 1
```

---

## VS Code extension

The extension contains no analysis logic. It is installed directly from the `vscode-extension` folder, runs `vma-analyzer --format=json` and shows the results using the standard VS Code diagnostics API.

**Build settings are detected automatically.** To compile a file, the analyzer needs the project's include paths and flags. For every file the extension picks, in this order:

1. an existing `compile_commands.json` in the project root, `build/`, `cmake-build-*` and similar folders;
2. if there is a `CMakeLists.txt`, it runs CMake **configure only** (no build) once in its own private folder to generate `compile_commands.json`. Nothing is written into your project;
3. otherwise it uses `-std=c++20` plus `-I` for the file's folder and existing `include/` and `src/` folders.

**Commands** (`Ctrl+Shift+P`): *VMA: Analyze Whole Project*, *VMA: Analyze Current File*, *VMA: Re-detect Project Configuration*, *VMA: Clear Warnings*, *VMA: Show Log*.

**Settings:** open the *Extensions* tab → **VMA Static Analyzer** → ⚙ → **Settings** to see all options (path to the analyzer, rules to run, excluded folders, compiler flags, etc.).

---

## Known limitations

- Only constructs written explicitly in the code are checked. Values are not tracked across statements or functions.
- Some rules can give false positives, for example V501 on `sizeof(uintptr_t) <= sizeof(uint64_t)` on platforms where both types are the same.
- A file that does not compile with the detected flags is only partially analyzed (marked with red `clang` errors).

---
