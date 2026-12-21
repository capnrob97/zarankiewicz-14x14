# Reproducing the 14x14 check

This document gives the exact environment, build commands, run commands and
expected output for every step of the work described in README.md.

## Files in this release

| File | What it is |
| --- | --- |
| `partA.cpp` | Part A: enumerates all GOOD k-row grids (k = 2..6), one per equivalence class, with filters a)-d) from the project spec. Uses nauty for canonical forms. |
| `partB.cpp` | Part B: given one seed grid, tries every way to add rows up to `total_rows`. Contains both single-grid mode and `--batch` mode over an index range of a kept file. |
| `stage2_run.sh` | Batch driver used for the full run: parallel chunks, atomic per-chunk result files, restart skips finished chunks, coverage check at the end. |
| `verify_grids.py` | Independent verifier: re-checks every rule (size, total, row minimums, column minimums, no all-ones 4x4) on grids printed by partB's batch mode. Never runs a search itself. |
| `check.py` | Standalone checker for one 0/1 grid file: size, number of ones, GOOD/BAD (no all-ones 4x4 submatrix). |
| `test_A.txt` | Seed test grid A: six rows in binary, from a known 129-one 14x14 grid. |
| `test_B.txt` | Seed test grid B: six rows in binary, from a known 122-one 13x14 grid. |
| `manifest_partA.txt` | SHA256 of each Part A output file `kept_2.txt` .. `kept_6.txt`. |
| `logs/` | Logs from the Stage-1 tests and the full run (checksums below). |

## Versions used

- OS: Ubuntu 24.04 LTS (noble), arm64 (aarch64), on an NVIDIA DGX Spark, 20 cores (`nproc` = 20).
- Compiler: `g++ (Ubuntu 13.3.0-6ubuntu2~24.04.2) 13.3.0`.
- Python: `Python 3.12.3` (only the standard library is used).
- nauty: package `libnauty-dev` version `2.8.8+ds-5` from Ubuntu noble/universe arm64
  (`apt-get install libnauty-dev`). Headers at `/usr/include/aarch64-linux-gnu/nauty/`,
  static library at `/usr/lib/aarch64-linux-gnu/libnauty.a`.

## Build

From the directory containing this document:

```sh
# Part A (needs nauty)
g++ -O2 -std=c++17 -Wall \
    -I/usr/include/aarch64-linux-gnu/nauty \
    partA.cpp /usr/lib/aarch64-linux-gnu/libnauty.a -o partA

# Part B (no external dependencies; one binary serves both modes)
g++ -O2 -std=c++17 -Wall partB.cpp -o partB_batch
```

Both compile clean with `-Wall`.

## Step 1: run Part A

Part A writes `kept_2.txt` .. `kept_6.txt` into the current directory. Run it
in a scratch directory so those files do not mix with anything else.

```sh
mkdir -p partA_out && cd partA_out
/path/to/partA
```

Runtime on the reference machine: about 4-5 minutes for the full k = 2..6 sweep,
single-threaded. Expected stdout (counts are what matter; `classes_total` and
timing vary with machine speed):

```text
level 2 classes (all pairs >= 8 ones): ...
k=2: classes_total=... kept=38 max_ones=... min_ones=... bad_states=0
saved kept_2.txt grids=38
k=3: classes_total=... kept=548 ...
saved kept_3.txt grids=548
k=4: classes_total=... kept=2319 ...
saved kept_4.txt grids=2319
k=5: classes_total=... kept=37206 ...
saved kept_5.txt grids=37206
k=6: classes_total=... kept=590499 ...
saved kept_6.txt grids=590499
```

`bad_states=0` at every level is required; a nonzero value aborts with `FATAL`.

### Output file format (`kept_N.txt`)

One line per equivalence class:

```text
<sum> <minrowweight> <colmin> <hex mask row 1> ... <hex mask row N>
```

- `<sum>`: total ones in the grid (decimal).
- `<minrowweight>`: number of ones in the emptiest row.
- `<colmin>`: smallest column total.
- Row masks are 4-digit lowercase hex, bit c = column c (bit 0 = leftmost).

The SHA256 of each output file must match `manifest_partA.txt`:

```text
1a556eb3bae12cafba5b8e54d1a15a2d1105788806fc1633396a6707cc6b6b0e  kept_2.txt
aaa33ebb40bb438d762ee9da6d3afd2776a50581c1cbaaaf9504b9c686c621f5  kept_3.txt
474b462e99783992d8109a196886428215320dbff984b8aef555d615485adc55  kept_4.txt
078ed69ece30406b7742899af7b1f99f4b638479525194f5ffd9afd2d8e1ceb5  kept_5.txt
194c5bbf9737fdd6bf402f59713c79429dd3436e992f9afaa583d2af0bab562e  kept_6.txt
```

Check with `sha256sum -c manifest_partA.txt` (run where the kept files are).

## Step 2: Part B single-grid mode

```text
usage: ./partB_batch <gridfile> <total_rows> <target> <MIN>
```

Input grid file formats (auto-detected, one row per line):

1. Sixteen-bit binary rows of exactly 14 `0`/`1` characters (as in `test_A.txt`, `test_B.txt`).
2. A kept-file line: `<sum> <minrowweight> <colmin> <hex...>`; the first three decimal fields are skipped.

Rows are re-sorted fullest-to-emptiest on load. `MIN` applies to rows and columns.

Expected output for each Stage-1 test (progress lines omitted here; they appear
on stderr every 2^24 search nodes):

```text
$ ./partB_batch test_A.txt 14 129 7        # ~612 s on the reference machine
seed=test_A.txt rows=6 total_rows=14 target=129 MIN=7
candidates=3746 ways=4 time=612.401s
first grid (14 rows, 129 ones): 175f 36f5 3dcd 0bfc 3d39 3e6a 0cbf 1be3 1f96 25fa 2adb 2f27 32af 3976

$ ./partB_batch test_A.txt 14 129 8        # ~175 s
candidates=1660 ways=4 time=174.882s

$ ./partB_batch test_A.txt 14 129 9        # ~5.5 s
candidates=439 ways=4 time=5.474s

$ ./partB_batch test_B.txt 13 122 6        # ~7.6 s
candidates=4338 ways=52 time=7.607s

$ ./partB_batch test_B.txt 13 122 5        # ~11.3 s
candidates=6029 ways=54 time=11.331s

$ ./partB_batch test_B.txt 13 122 7        # ~3.5 s
candidates=2349 ways=24 time=3.484s
```

The `first grid` line is identical for all three MIN values on test_A:
`175f 36f5 3dcd 0bfc 3d39 3e6a 0cbf 1be3 1f96 25fa 2adb 2f27 32af 3976`.

## Step 3: verify every grid found (independent of partB)

Batch mode writes each completed grid to a file in the `found/` directory, one
GRID line per grid:

```text
GRID sum=<N> cols=<hex col totals...> rows=<hex row masks...>
```

(the first token after `cols=` and the first after `rows=` are glued to the tag).

Verify with the independent checker (exit status 0 = no violations):

```sh
python3 verify_grids.py <foundfile> <R> <target> <MIN> [<foundfile> <R> <target> <MIN> ...]
```

It re-checks, for every grid: size R x 14, printed total matches recomputed,
total >= target, every row and column >= MIN, and no all-ones 4x4 block (all
row-quadruples). Expected on the full run: none, because no grid was found.

For a single finished grid as plain binary rows, use `check.py`:

```sh
python3 check.py <gridfile>     # prints "<R> x <C>", "ones: N", GOOD or BAD
```

## Step 4: the full run (batch mode)

Batch invocation of partB (used by the driver):

```text
./partB_batch --batch <gridfile> <first_idx> <last_idx> <total_rows> <target> <MIN> <resultpath> <foundir>
```

Indices are 0-based, inclusive, into lines of `<gridfile>` (kept-file format).
The result file holds one line: `first last grids_done total_ways total_candidates time_seconds`
(written to a temp name and renamed, so it is atomic). Found grids go to `<foundir>`.

Driver (`stage2_run.sh`), which was used for the full run:

```text
./stage2_run.sh <gridfile> <first_idx> <last_idx> <total_rows> <target> <MIN> <workdir> [nworkers] [chunksize]
```

It splits the range into chunks of `chunksize`, runs up to `nworkers` in parallel
via xargs, skips chunk result files that already exist (restart support), then
checks coverage and prints totals. The full run command actually used:

```sh
./stage2_run.sh kept_6.txt 0 590498 14 130 8 stage2_full 20 500
```

Expected final output (from `logs/stage2_full.log`):

```text
DRIVER start ... grid=kept_6.txt range=[0,590498] chunks=1181 todo=1181 workers=20 chunksize=500
COVERAGE_OK indices [0,590498] each covered exactly once (590499 grids)
TOTALS grids=590499 total_ways=0 total_candidates=407009742
DRIVER_DONE ...
```

Wall time on the reference machine: 12 h 07 m (43635 s), 20 workers, chunk size 500.
`total_ways=0` means no seed grid could be completed to 130 ones — the result.

## Logs included and their checksums

| Log | Content | SHA256 |
| --- | --- | --- |
| `logs/testA_battery_postfix.txt` | Stage-1 test_A battery (MIN 7, 8, 9; target 129) with progress lines | `6c79d5c79946d2c41050c60b81a65d8cb4ffbc8f2520a704acf21dbeeddbaf04` |
| `logs/run500_results_postfix.txt` | 500-grid run (rows 14, target 130, MIN 8): totals and slowest grid | `6aadbea3b0c1c04919a0b982ea103fcfed0c7f6c3394c970fa835b157e212706` |
| `logs/stage2_t5.log` | Test 5: batch mode vs one-at-a-time over the same 500 grids (must match) | `5c87d24aefde57647e57f58b5a6326701c7c80614d65b64ebaa541c441b0da56` |
| `logs/stage2_t7_master.log` | Test 7: kill-and-restart totals == uninterrupted totals on a 20-grid range | `88954a5e96bf2ebd822e9caabb114f4577edb32327d0704cc1e8a4a8697c0cc3` |
| `logs/stage2_full.log` | Full run: coverage check and totals (see Step 4) | `cc8af12ba2e403ab8bcd3ac0ed54524346c684900519882ba28ca6a736135e3f` |
| `logs/target_plus_one.txt` | Target+1 tests (test_A rows 14 target 130 MIN 9; test_B rows 13 target 123 MIN 7): both ways=0 | `373c631abdeda3f9835918b2ef58cceb5d126c518c802e825f004c095aef2597` |
| `logs/stage2_chunks.txt` | Full-run chunk results: 1181 lines sorted by first index; totals match stage2_full.log | `1b78e31c11b1b4ef263cfb4d0ab36553c1c207bbea7d0c468425840b65adbddb` |

SHA256 of the rebuilt 6-row grid file (`kept_6.txt`, produced by Part A):
`194c5bbf9737fdd6bf402f59713c79429dd3436e992f9afaa583d2af0bab562e`.

Source checksums of the files in this release: see `SHA256SUMS` (created last,
verify with `sha256sum -c SHA256SUMS`).
