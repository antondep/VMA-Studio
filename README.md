# How to run the VMA analyzer

Tested on Ubuntu 24.04.

## 1. Install dependencies

```bash
sudo apt install -y git build-essential cmake clang-18 llvm-18-dev libclang-18-dev libzstd-dev nodejs npm
```

## 2. Clone and build

```bash
git clone https://github.com/<your-account>/VMA-Studio.git
cd VMA-Studio
cmake -S . -B build
cmake --build build -j$(nproc)
```

## 3. Check that it works

```bash
./build/analyzer main.cpp -- -std=c++20
```

You should see 8 warnings with the problematic code underlined.

## 4. Make it available everywhere

```bash
sudo ln -sf "$(pwd)/build/analyzer" /usr/local/bin/vma-analyzer
vma-analyzer --list-rules
```

Now you can check any file from any folder:

```bash
vma-analyzer myfile.cpp -- -std=c++20
```

## 5. Install the VS Code extension

```bash
cd vscode-extension
npx --yes @vscode/vsce package --allow-missing-repository
code --install-extension vma-analyzer-*.vsix
```

Then in VS Code: `Ctrl+Shift+P` → **Developer: Reload Window**.

## 6. Use it

Open any C/C++ project in VS Code (**File → Open Folder**).

- The whole project is checked automatically.
- Problems are underlined right in the code. Hover to see the message.
- All problems are listed in the **Problems** tab (`Ctrl+Shift+M`).
- A file is checked again every time you save it.
- The status bar at the bottom shows `⚠ VMA 8` (number of warnings) or `✓ VMA` (no issues).

No extra setup is needed for other projects.

---

## If something doesn't work

Click **VMA** in the bottom status bar to open the log.

- **`⊘ VMA` in the status bar.** The analyzer was not found. Repeat step 4.
- **Red marks with the source `clang`.** This is not a rule warning. It means the analyzer could not compile that part of the code, so that part was not checked. You can hide these marks in Settings (`Ctrl+,`) → `vmaAnalyzer.showCompilerErrors`.
- **`libclangBasic.a does not exist` during build.** Run `sudo apt install libclang-18-dev llvm-18-dev`, then `rm -rf build` and build again.