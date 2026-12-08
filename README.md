# Go Game — CS160 Final Project

A desktop Go (Baduk / Weiqi) application built in **C++20** with **SFML 2.6.1** and a **multi-threaded Monte Carlo Tree Search (MCTS)** AI opponent.

- **Course:** CS160 — Introduction to Computer Science / Introduction to Programming
- **Department:** Department of Software Engineering, Faculty of Information Technology, VNU-HCMUS
- **Team Members:**
  - **Lê Quang Lộc** 
  - **Hồ Nhật Minh Châu** 

---

## Features

### Game Modes
- **Player vs. Player (PvP):** Local 2-player mode on the same device with automatic turn alternation between Black and White.
- **Player vs. AI (PvAI):** Single-player mode against an AI opponent with three selectable difficulty levels (`Easy`, `Medium`, `Hard`).
- **Board Sizes:** Supports standard `9×9`, `13×13`, and `19×19` Go boards.

### AI Opponent (MCTS)
- **Multi-threaded MCTS (`AIEngine` / `MCTSThreads`):** Uses PUCT child selection, progressive widening, D4-canonical `3×3` and `5×5` pattern lookup tables (`lookup-tables/`), tactical heuristics, and tree reuse across turns.
- **Difficulty Tiers:**
  - **Easy:** Lightweight tactical/heuristic move sampling (`choose_easy_move`).
  - **Medium:** Time-bounded multi-threaded MCTS (`500 ms`, `2` threads).
  - **Hard:** Deeper time-bounded multi-threaded MCTS (`3000 ms`, `MCTSThreads` default thread count — half of hardware threads).
- **Asynchronous Execution:** Searches run on a background `std::future` without freezing the UI, locking mutating actions while the AI thinks.

### Core Go Rules & Scoring
- **Fast Board Engine (`Board` & `DSU`):** Disjoint Set Union (DSU) with `std::bitset` liberty tracking and `O(1)` circular `next_stone` group traversal.
- **Full Rule Enforcement:** Stone placement validation, single- and multi-group captures, suicide prevention, and **128-bit double Zobrist Positional Superko**.
- **End-Game & Chinese Area Scoring:** Automatic detection of two consecutive passes transitions into the **Dead-Stone Marking** phase (auto-marked via Benson vitality + Monte Carlo rollouts, with manual click-to-toggle), live score preview, `Resume play`, and `Done` confirmation. Resignation (`W+R` / `B+R`) is also supported.
- **Undo / Redo / Reset:** Checkpoint-based DSU rollback (`HistoryTracker`) supporting multi-step Undo/Redo (2-ply Undo/Redo in PvAI mode) and instant board reset.

### GUI, Customization & Audio
- **Responsive SFML Interface:** Virtual `1150×800` letterbox canvas (`makeLetterboxView`) that scales cleanly across window sizes and aspect ratios without distortion.
- **Visual Feedback:** Hover ghost stone, last-move highlight marker, stone capture fade animations, turn badge, live stone counts, and HUD toast notifications (captures, Ko/Superko, suicide, occupied cells, pass, save/load status).
- **Themes & Stone Styles:** 3 board/UI themes (`Zen`, `Sumi-e`, `Dark mode`), an independent board background selector, and 3 procedural stone styles (`Classic`, `Glass`, `Cartoon / Pixel`).
- **Audio & Preferences:** Independent BGM and SFX toggles, music/effects theme pickers, per-event SFX toggles (place, capture, error, end-game scoring), volume sliders, and persistent user preferences saved to `data/prefs.cfg`.

### Save & Load (SGF FF[4])
- **SGF Serialization & Replay:** Saves and loads standard **SGF FF[4]** (`.sgf`) files (`Game::to_sgf()`, `GameLog::parse()`), preserving board size, komi, handicap/setup stones, AI configuration, and move history.
- **Crash-Safe Persistence:** Atomic saving (`.tmp` write + `std::filesystem::rename`), automatic game autosaving, a `Saved Game` recent-files browser (`data/saves/`), and native Windows file dialogs (`comdlg32`) for `Save As` and `Load`.

---

## Prerequisites

### Windows (Primary Target)
- **OS:** Windows 10 / 11 (64-bit)
- **Toolchain:** **MSYS2 UCRT64** (`C:\msys64\ucrt64\bin` added to `PATH`) with:
  - `g++` (GCC supporting **C++20**)
  - `cmake >= 3.16`
  - `ninja` (recommended) or `mingw32-make`
  - `git` (for `FetchContent` to download SFML 2.6.1 on first configure)

> **Important:** Use the **UCRT64** environment, not MSYS2 `CLANG64` (`libc++`), as SFML 2.6.1 fails to compile against `libc++`'s `std::char_traits`.

### Linux / macOS
- A C++20 compiler (`g++` or `clang++`), `cmake >= 3.16`, and either pre-installed **SFML 2.5+** (`libsfml-dev` on Debian/Ubuntu or `brew install sfml@2` on macOS) or system audio/graphics development packages for `FetchContent`.

---

## Build & Run

Run all commands from the repository root:

```bash
# 1. Configure (Release is the default and is recommended for MCTS performance)
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release

# 2. Build
cmake --build build -j

# 3. Run (must be run from the project root so data/ saves and prefs resolve cleanly)
.\build\main.exe
```

### Build Notes & CMake Options
- **Debug Build (for GDB debugging):**
  ```bash
  cmake -S . -B build-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug
  cmake --build build-debug -j
  ```
- **Automatic Asset & DLL Bundling:** `CMakeLists.txt` automatically downloads and statically links **SFML 2.6.1** via `FetchContent`, and runs `POST_BUILD` commands to copy `assets/`, `lookup-tables/`, `openal32.dll`, and `libwinpthread-1.dll` alongside `main.exe`.
- **Available CMake Options:**
  - `GO_USE_SYSTEM_SFML` (`OFF` by default; UNIX defaults to checking system SFML 2.5+ first)
  - `GO_NATIVE` (`ON` by default — enables `-march=native` when supported)
  - `GO_LTO` (`OFF` on MinGW, `ON` otherwise — enables Release link-time optimization)

---

## Controls & Shortcuts

| Input | Action |
| :--- | :--- |
| **Left Click (Board)** | Place a stone (Playing phase) or toggle dead stones (Marking phase) |
| **Left Click (HUD / Menu)** | Activate menu items, settings controls, or in-game action buttons |
| `P` | Pass turn |
| `R` | Resign current game |
| `Left Arrow` | Undo last move (undoes 2 plies in PvAI so it returns to your turn) |
| `Right Arrow` | Redo undone move |
| `S` | Save current game (`.sgf`) |
| `Shift + S` | Save As (opens file dialog) |
| `N` | Reset current board / start fresh |
| `Esc` | Return to Main Menu (auto-saves active game) / go back in submenus |

---

## Project Structure

```text
Go-game/
├── src/                    # Core C++ implementation (Game, GameLogic, GameParser, AI, main)
│   ├── mode/               # GameSession UI-logic adapter
│   └── ui/                 # SFML rendering, BoardView, HudView, MenuView, Settings, Audio, Save/Load UI
├── include/                # Public headers mirroring src/
├── assets/                 # Fonts, audio effects/BGM, and theme textures
├── lookup-tables/          # Precomputed D4-canonical 3x3 and 5x5 MCTS pattern tables
├── tests/                  # Differential core-logic test rig, AI tests, scoring tests, modification tests
├── docs/                   # Project report, checklist, and AI usage declaration
├── CMakeLists.txt          # CMake build configuration (FetchContent SFML 2.6.1)
└── README.md               # Project overview and setup guide
```

---

## Testing

To build and run the automated differential core-logic test suite (`Board` vs. `BoardReference` flood-fill oracle):

```bash
python tests/game-logic-tests/scripts/run_tests.py
```

Additional test suites and fixtures are organized under:
- `tests/game-logic-tests/` — Differential `.in` test suite and SGF fixtures
- `tests/AI-tests/` — AI tactical and behavior test fixtures/results
- `tests/scoring-tests/` — Chinese area scoring and handicap compensation tests
- `tests/modification-tests/` — Code modification verification fixtures

---

## Documentation & AI Usage Declaration

- **AI Usage Declaration:** **AI tools were used** during this project (for architecture consultation, algorithm explanation, debugging, code review/generation, testing assistance, and documentation). All usages, prompts, modified outputs, and corresponding code annotations (`// AI-assisted: see AIxx`) are documented in [docs/AI_Declaration.md](docs/AI_Declaration.md).
- **Project Reports:** See `docs/` for the project report (`docs/Report.pdf`), work division (`docs/WorkDivision.pdf`), and testing documentation.

---

## Credits & Licenses

- **SFML 2.6.1:** Licensed under the [zlib/png license](https://www.sfml-dev.org/license.php).
- **Fonts** (see `assets/fonts/README-font.md`):
  - *Tokyo Taiyaki* — 2019 by David Kerkhoff (Hanoded Fonts)
  - *Cinzel Decorative* — SIL Open Font License, Version 1.1
  - *Fauna One* — SIL Open Font License, Version 1.1
