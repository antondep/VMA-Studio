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
By this [link](https://docs.google.com/spreadsheets/d/1F_PxmYg7sTAKW9_im66rfd0tXuvqJ4x9bOGKyeN5JUE/edit?usp=sharing) you can find a table containing priority tagged PVS-studio warnings that we have implemented and are planning to implement (in the priority order). You can suggest some warnings to be implemented faster either by commenting them in the table or by filling up an issue in this GitHub repository
## Rules
The analyzer has **42 rules**, grouped by the kind of code they check. Each group is one file in `src/rules/`. Rules `V901`–`V907` are custom VMA-Studio diagnostics; the rest follow PVS-Studio numbering.

| Group | ID | What it detects | Example |
|-------|----|-----------------|---------|
| **expressions** | V501 | Identical sub-expressions on both sides of an operator | `b - b`, `x == x` |
| | V514 | `sizeof` of a pointer used to count elements | `sizeof(p) / sizeof(p[0])` with `int *p` |
| | V547 | Expression is always true / false | `x == 1 && x == 2` |
| | V557 | Constant array index out of bounds | `int a[10]; a[10] = 0;` |
| | V570 | Variable is assigned to itself | `a = a;` |
| | V609 | Division by zero | `a / 0`, `a %= 0` |
| | V610 | Shift by a negative amount or by the full bit width | `1 << 32` for a 32-bit `int` |
| | V634 | Bitwise operator mixed with a comparison without parentheses | `a & 1 == 0` |
| | V636 | Integer division converted to floating point | `double d = a / b;` |
| **conditions** | V517 | The same condition repeated in an `if` / `else if` chain | `if (x == 1) … else if (x == 1)` |
| | V523 | `then` branch is identical to the `else` branch | `if (c) x = 42; else x = 42;` |
| | V529 | Odd semicolon after `if` / `for` / `while` | `if (x > 10); x = 0;` |
| | V560 | Part of a condition is a constant `true` / `false` | `if (a && true)` |
| | V593 | Consider reviewing the expression of the `A = B == C` kind *(simplified to assignment used as a condition)* | `if (a = 3)`, `while (x = n)` |
| **loops** | V533 | Loop condition checks one variable, increment changes another | `for (i = 0; i < 10; ++j)` |
| | V534 | Loop counter moves away from its bound | `for (i = 0; i > 10; ++i)` |
| | V612 | Unconditional `break` / `return` at the end of a loop body | `while (x) { …; break; }` |
| | V621 | Unsigned counter compared with zero (`for` and `while`) | `for (unsigned i = 10; i >= 0; --i)` |
| | V654 | Loop condition is false on the first iteration | `for (i = 10; i < 5; ++i)` |
| **switch** | V622 | Statement before the first `case` is never executed | `switch (x) { r = -1; case 1: … }` |
| | V796 | A `case` falls through into the next one without `break` | `case 1: r = 1; case 2: …` |
| **statements** | V519 | Variable assigned twice in a row, the first value is lost | `x = a; x = b;` |
| | V530 | Return value of function is required to be used (`empty()`, `std::remove()`) | `v.empty();` (meant `v.clear()`) |
| | V607 | Expression result is not used | `a == b;` (meant `a = b;`) |
| **memory** | V575 | `memset` called with size 0 | `memset(buf, sizeof(buf), 0)` |
| | V579 | `sizeof` of a pointer used as a buffer size | `memcpy(dst, src, sizeof(dst))` with `char *dst` |
| | V611 | Memory allocation and deallocation methods are incompatible (`new[]` / `delete`, `new` / `delete[]`) | `int *p = new int[10]; delete p;` |
| **declarations** | V573 | Variable used in its own initialization | `int x = x + 1;` |
| | V591 | Non-void function has no `return` | `int f(int a) { a++; }` |
| | V763 | Parameter overwritten before it is used | `void f(int n) { n = 10; … }` |
| **exceptions** | V509 | `throw` inside a destructor or `noexcept` function | `~BadDtor() { throw …; }` |
| | V565 | Empty `catch` block silently swallows exceptions *(custom)* | `catch (...) {}` |
| | V746 | Exception object caught by value instead of `const&` | `catch (std::runtime_error e)` |
| | V904 | Unreachable or shadowed `catch` handler *(custom)* | `catch (std::exception&) … catch (std::runtime_error&)` |
| **containers** | V783 | Dereferencing of invalid iterator *(detects container modification inside range-based `for`)* | `for (int x : v) v.push_back(4);` |
| | V815 | Decreased performance: consider replacing expression *(detects `size()` compared with `0` instead of `empty()`)* | `v.size() == 0`, `v.size() > 0` |
| | V905 | Using `std::endl` inside a loop instead of `'\n'` *(custom)* | `for (int x : v) std::cout << x << std::endl;` |
| | V906 | Calling `std::find` on an associative container *(custom)* | `std::find(m.begin(), m.end(), k)` |
| **types** | V550 | Suspicious precise comparison of floating-point values (`==` / `!=`) | `if (d1 == d2)` |
| | V901 | Implicit narrowing conversion may lose precision or truncate *(custom)* | `int x = d1;`, `int y = big;` |
| | V902 | C-style cast used instead of C++ named cast *(custom)* | `int x = (int)d1;` |
| | V907 | Comparison between signed and unsigned integer types *(custom)* | `if (s < u)` (`int` vs `unsigned`) |

`main.cpp` in the repository contains an example of every rule, plus correct code (marked `OK`) that must not be reported.

---

## How it works

```
source file → ClangTool → AST → rules → DiagnosticReporter → terminal / JSON → VS Code
```

1. **ClangTool** parses each file exactly like the compiler, using the given flags or a `compile_commands.json`.
2. The result is an **Abstract Syntax Tree (AST)**: a tree of declarations, statements and expressions with full type information.
3. `ASTVisitor` (a `RecursiveASTVisitor`) walks the tree and passes each interesting node to its group of rules:

   | Visit method | Group entry point | File |
   |---|---|---|
   | `VisitBinaryOperator`, `VisitImplicitCastExpr`, `VisitArraySubscriptExpr` | `rules::onBinaryOperator`, `rules::onImplicitCast`, `rules::onArraySubscript` | `expressions.cpp` |
   | `VisitIfStmt` | `rules::onIf` | `conditions.cpp` |
   | `VisitForStmt`, `VisitWhileStmt` | `rules::onFor`, `rules::onWhile` | `loops.cpp` |
   | `VisitSwitchStmt` | `rules::onSwitch` | `switch.cpp` |
   | `VisitCompoundStmt` | `rules::onBlock` | `statements.cpp` |
   | `VisitCallExpr`, `VisitCXXDeleteExpr` | `rules::onCall`, `rules::onDelete` | `memory.cpp` |
   | `VisitVarDecl`, `VisitFunctionDecl` | `rules::onVarDecl`, `rules::onFunction` | `declarations.cpp` |

4. Inside a group, every rule is a small function, and the entry point simply calls all of them. Code needed by several rules lives in `utils` (`sameExpr`, `asVar`, `intValue`, `report`, …). To compare expressions, `sameExpr` strips parentheses and implicit casts (`IgnoreParenImpCasts`) and compares the structural fingerprints of the sub-trees (`Stmt::Profile`), so `(b) - b` and `b - b` are treated the same way.
5. Rules do not print anything themselves. They pass the location and the source range of the problem to **`DiagnosticReporter`**, which sorts and de-duplicates the warnings and prints them either as clang-style text or as JSON.
6. The **VS Code extension** runs the analyzer with `--format=json` and turns the result into native editor diagnostics (underlines and the *Problems* panel).

---

## Project structure

```
VMA-Studio/
├── CMakeLists.txt
├── main.cpp                  # sample file: one bug for every rule + correct code
├── include/
│   ├── parser.hpp            # ASTVisitor, ASTConsumer, FrontendAction
│   ├── diagnostics.hpp       # DiagnosticReporter, list of rules
│   ├── rules.hpp             # entry points of all rule groups
│   └── utils.hpp             # helpers shared by the rules
├── src/
│   ├── parser.cpp            # main(), command-line options, Visit methods
│   ├── diagnostics.cpp       # list of rules, text and JSON output
│   ├── utils.cpp
│   └── rules/
│       ├── expressions.cpp   # 501 502 514 557 570 606 609 610 636
│       ├── conditions.cpp    # 517 523 529 560 593
│       ├── loops.cpp         # 533 534 612 621 654
│       ├── switch.cpp        # 622 796
│       ├── statements.cpp    # 519 530 607
│       ├── memory.cpp        # 575 579 611
│       └── declarations.cpp  # 573 591 763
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
sudo apt install -y git build-essential cmake clang llvm-dev libclang-dev libzstd-dev
```

### 2. Clone and build

```bash
git clone https://github.com/antondep/VMA-Studio.git
cd VMA-Studio
cmake -S . -B build
cmake --build build -j$(nproc)
```

### 3. Check that it works

```bash
./build/analyzer main.cpp -- -std=c++20
```

You should see 38 warnings (one or more for every rule) with the problematic code underlined.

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
- The status bar at the bottom shows `⚠ VMA 38` (number of warnings) or `✓ VMA` (no issues).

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
| `--sup-rules=517` | Run all rules except the listed (`V517` is accepted too) |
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

## Adding a new rule

1. Pick the group by the kind of code the rule checks (see the table in *How it works*) and open its file in `src/rules/`.
2. Write the rule as a function in the anonymous namespace at the top of the file and report through `utils::report`:
   ```cpp
   // V609: x / 0
   void divisionByZero(const BinaryOperator *op, ASTContext &ctx)
   {
       if (op->getOpcode() == BO_Div && isZero(op->getRHS()))
           report(609, op->getOperatorLoc(), op->getSourceRange(), "division by zero", ctx);
   }
   ```
   The second argument is where `^` is placed, the third is the range that is underlined. Use the helpers from `utils.hpp` (`sameExpr`, `asVar`, `intValue`, `isZero`) instead of writing them again.
3. Call it from the group's entry point at the bottom of the file (for example `rules::onBinaryOperator`).
4. Add `{609, "expressions", "Division by zero"}` to `allRules()` in `src/diagnostics.cpp`.
5. Add an example to `main.cpp` and rebuild.

A rule for a new kind of node (for example `do … while`) needs a new group: a new file in `src/rules/`, its entry point in `include/rules.hpp`, a `Visit…` method in `include/parser.hpp` and `src/parser.cpp`, and the file in `add_executable` in `CMakeLists.txt`.

The CLI options, JSON output and the VS Code extension work with new rules automatically.

---

## Known limitations

- Only constructs written explicitly in the code are checked. Values are not tracked across statements or functions.
- Rules look only at the code pattern itself, so some unusual but intentional code can be reported; for example a `switch` case that falls through on purpose should be marked with `[[fallthrough]];`.
- A file that does not compile with the detected flags is only partially analyzed (marked with red `clang` errors).

---

## Authors

Maxim Holovin, Anton Deputat, Viktor Pakholok — Ukrainian Catholic University, Faculty of Applied Science.
