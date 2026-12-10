# Core Game Logic Differential Tester

Differential CP-style test harness comparing the production `Board` engine (`include/GameLogic.hpp`, `src/GameLogic.cpp` — DSU + `std::bitset` liberties + 128-bit Zobrist Positional Superko) against the minimal flood-fill reference oracle `BoardReference` (`scripts/BoardReference.hpp` — BFS flood fill + full-board Positional Superko history).

---

## Directory Structure

```text
tests/game-logic-tests/
├── data/                   # Raw .sgf fixture files referenced by .in tests
├── tests/                  # Test input files (*.in), including optional subfolders
├── results/                # Generated outputs grouped per test (<stem>/*.out, *.diff, summary.txt)
├── scripts/
│   ├── BoardReference.hpp  # BFS + naive full-board Superko oracle class
│   ├── rig.cpp             # Shared test driver compiled into rig_main.exe & rig_ref.exe
│   ├── run_tests.py        # Compiler + batch differential runner
│   ├── rig_main.exe        # Compiled main engine rig (Board)
│   └── rig_ref.exe         # Compiled reference oracle rig (BoardReference, -DUSE_REFERENCE)
└── README.md
```

---

## Running Tests

Run all commands from the repository root (`d:\CODING\Go-game`).

### Build and run all `.in` tests under `tests/game-logic-tests/tests/`
```bash
python tests/game-logic-tests/scripts/run_tests.py
```

### Build binaries only (no test execution)
```bash
python tests/game-logic-tests/scripts/run_tests.py --build-only
```

### Run without recompiling
```bash
python tests/game-logic-tests/scripts/run_tests.py --no-build
```

### Run specific `.in` file(s)
```bash
python tests/game-logic-tests/scripts/run_tests.py tests/game-logic-tests/tests/TC41.in tests/game-logic-tests/tests/ko/TC101.in
```

### Run a single rig directly via stdin
```bash
tests\game-logic-tests\scripts\rig_main.exe < tests\game-logic-tests\tests\TC41.in
tests\game-logic-tests\scripts\rig_ref.exe  < tests\game-logic-tests\tests\TC41.in
```

---

## Verdicts & Output Files

For each test `<path>/<Name>.in`, `run_tests.py` creates a dedicated folder under `results/` (mirroring any subfolder under `tests/`):

```text
tests/game-logic-tests/results/
├── summary.txt
└── <Name>/
    ├── <Name>.main.out     # stdout from rig_main.exe (Board)
    ├── <Name>.ref.out      # stdout from rig_ref.exe  (BoardReference)
    └── <Name>.diff         # created only on WA (unified diff) or RE (stderr/exit codes)
```

| Verdict | Meaning |
| :--- | :--- |
| `AC` | Both `rig_main.exe` and `rig_ref.exe` exited `0` with identical `stdout`. |
| `WA` | Both exited `0`, but `stdout` differed (check `<Name>.diff`). |
| `RE` | Either binary returned a non-zero exit code (e.g., missing SGF, syntax error). |

`run_tests.py` exits `0` only if every test is `AC`.

---

## Input File Format (`.in`)

```text
<EMPTY <board_size> [handicap] | <sgf_path>>
<NO. COMMANDS>
<COMMAND> [PARAMETERS...]
...
```

### Line 1 — Initial Board State
- `EMPTY <board_size> [handicap]`: Starts from an empty `board_size × board_size` board (`2 <= board_size <= 19`, e.g., `EMPTY 9` or `EMPTY 9 2` for a 2-stone handicap game where White plays after the 2 handicap stones; `handicap` may be `0` or `>= 2`).
- `<sgf_path>`: Loads and replays an SGF file onto both `Board` + `HistoryTracker` and `BoardReference` + `HistoryReference`. The path may be:
  - A bare filename inside `tests/game-logic-tests/data/` (e.g., `triple_ko.sgf`),
  - A repo-relative path (e.g., `tests/game-logic-tests/data/triple_ko.sgf`), or
  - An absolute path.
  - Setup stones (`AB`, `AW`), `B`/`W` placements, `B[]`/`W[]` passes, and `RE[...]` resignations in the mainline are replayed (including endgame state).

### Line 2 — Command Count
- Non-negative integer `<NO. COMMANDS>` (`0`-indexed `0 .. N - 1`).

### Coordinates & Colors
- **Coordinates (`<coord>`):** Both formats are accepted interchangeably on every coordinate command:
  - **SGF coordinate:** Two lowercase letters `xy` where column `c = x - 'a'` and row `r = y - 'a'` (e.g., `aa` = `(0, 0)`, `fe` = `(4, 5)`, `jj` = `(9, 9)` which tests `OutOfBounds` on a `9×9` board).
  - **Integer row/col:** Two 0-indexed signed integers `r c` (e.g., `4 5`, or `-1 0` for negative `OutOfBounds`).
- **Color (`<color>`):** `B` / `b` (Black) or `W` / `w` (White).

### Supported Commands

| Command | Arguments | Behavior & Output |
| :--- | :--- | :--- |
| `PLACE` | `<coord> <color>` | Calls `play_move()` (checks endgame first, then `place()`). Silent on `Success`; **stops command execution immediately** on failure (`GameEnded`, `Suicide`, `Ko`, `Occupied`, `OutOfBounds`, etc.) and records `<STATUS> <cmd_idx>`. |
| `SETUP` | `<coord> <color>` | Calls `place_setup()` (valid before any `PLACE`/`PASS`/`RESIGN` moves). Silent on `Success`; stops on failure (`InvalidCommand`, `GameEnded`, etc.). |
| `HANDICAP` | `<coord>` | Shorthand for `SETUP <coord> B` (`place_setup()` for Black handicap stones). Silent on `Success`; stops on failure. |
| `PASS` | `<color>` | Records a pass via `pass()`. Silent on `Success`; stops with `GameEnded <cmd_idx>` if the game has already ended. |
| `RESIGN` | `<color>` | Records a resignation via `resign()`. Silent on `Success`; stops with `GameEnded <cmd_idx>` if the game has already ended. |
| `UNDO` | *(none)* | Reverts the latest move (`Place`, `Pass`, or `Resign`) via `undo_move()` (no-op if empty). Silent. |
| `LEGAL` | `<coord> <color>` | Non-mutating legality check (returns `0` if game is over, else `is_legal()`). Prints `LEGAL <r> <c> <color> <0|1>`. |
| `COUNTS` | *(none)* | Prints `COUNTS <black_cnt> <white_cnt> <total_cnt>`. |
| `ENDGAME` | *(none)* | Prints `ENDGAME <NotOver\|Pass\|Resignation>`. |
| `TURN` | *(none)* | Prints `TURN <B\|W>` via `get_turn()`. |
| `LIB` | `<coord>` | Prints `LIB <r> <c> <count_lib> <only_lib_id_or_-1>` (`0 -1` if empty or OOB). |
| `GROUP` | `<coord>` | Prints `GROUP <r> <c> <size> <sgf_coords...>` (`0` if empty or OOB). |
| `SAME_GROUP` | `<coord1> <coord2>` | Prints `SAME_GROUP <r1> <c1> <r2> <c2> <0\|1>` (`1` iff both occupied and connected; `0` otherwise). |
| `DISPLAY` | *(none)* | Calls `display(std::cout)` (human-readable `.`/`X`/`O` board with Go coordinates). |

---

## Output Format

1. **Query output lines** (in execution order for any `LEGAL`, `COUNTS`, `ENDGAME`, `TURN`, `LIB`, `GROUP`, `SAME_GROUP`, `DISPLAY` commands executed before any failing mutating command).
2. **Final status line:** `<STATUS> <fail_idx>`
   - `Success -1` if all commands completed cleanly, or
   - `<Status> <0-based cmd_idx>` (e.g., `Ko 14`, `Suicide 4`, `Occupied 2`, `OutOfBounds 0`, `GameEnded 3`, `InvalidCommand 2`) on the first failed `PLACE`, `SETUP`, `HANDICAP`, `PASS`, or `RESIGN`.
3. **Stone count line:** `COUNTS <black_cnt> <white_cnt> <total_cnt>` (where `total_cnt = black_cnt + white_cnt`).
4. **Board grid:** `N` rows of `N` space-separated integers (`0` = Empty, `1` = Black, `2` = White), printed even when a command fails so you can verify illegal moves leave the board untouched.

---

## Examples

### Example 1 — `EMPTY 9` Ko, Queries, Undo, and Ko Rejection (`tests/ko_example.in`)
**Input:**
```text
EMPTY 9
17
PLACE fd B
PLACE ff B
PLACE ee B
PLACE ge B
PLACE gd W
PLACE gf W
PLACE he W
PLACE fe W
LIB fe
GROUP fe
SAME_GROUP fe gd
LEGAL ge B
PLACE aa B
UNDO
PLACE ge B
LIB fe
PLACE ge W
```

**Output (`results/ko_example/ko_example.main.out` & `.ref.out`):**
```text
LIB 4 5 1 42
GROUP 4 5 1 fe
SAME_GROUP 4 5 3 6 0
LEGAL 4 6 B 0
Ko 14
COUNTS 3 4 7
0 0 0 0 0 0 0 0 0
0 0 0 0 0 0 0 0 0
0 0 0 0 0 0 0 0 0
0 0 0 0 0 1 2 0 0
0 0 0 0 1 2 0 2 0
0 0 0 0 0 1 2 0 0
0 0 0 0 0 0 0 0 0
0 0 0 0 0 0 0 0 0
0 0 0 0 0 0 0 0 0
```
*(Command `14` `PLACE ge B` stops execution with `Ko 14`, so commands `15`–`16` are skipped and the board remains unchanged at `3B / 4W`.)*

### Example 2 — Loading an `.sgf` Fixture from `data/`
Place `sample_pos.sgf` in `tests/game-logic-tests/data/`:
```text
sample_pos.sgf
4
DISPLAY
LIB dd
GROUP dd
LEGAL ee B
```
