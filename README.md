# The 14 × 14 grid with no filled 4 × 4 block: the maximum is 129

**Status: computer-assisted proof. Nobody outside this project has checked this code yet.** If you find a mistake, please open an issue.

**Moshe Barak published this value first,** on 19 December 2026: [Zenodo 25423323](https://zenodo.org/records/25423323). He asked for an independent check, and this repository is that check. It uses a different method and does not use his argument or his code.

## The puzzle

You have a grid with 14 rows and 14 columns, and you fill in as many squares as you can. The rule is that if you pick any 4 rows and any 4 columns, the 16 squares where they cross can't all be filled.

In standard notation, this shows that the Zarankiewicz number z(14, 14; 4, 4) = 129.

## Why 129 is possible

A grid with 129 filled squares was already known, and Barak's paper credits it to its original contributor. This repository only shows that 130 is impossible.

## Why 130 is impossible

1. **Every row and column has at least 8.** Our earlier result is that a 13 × 14 grid holds at most 122 ([capnrob97/zarankiewicz-13x14](https://github.com/capnrob97/zarankiewicz-13x14)). If a grid with 130 had a row or column with 7 or fewer, removing it would leave at least 123 in 13 × 14.
2. **List the possible first 6 rows.** Sort the rows from fullest to emptiest, and build them up one at a time, keeping one copy of grids that are the same after reordering rows and columns. Throw out any grid that can no longer reach 130. This leaves 590,499 six-row grids.
3. **Try to finish each one.** For each six-row grid, a second program tries every way to add the other 8 rows. It stores nothing, and it stops a branch only when the total or a column minimum can no longer be reached.
4. **None can be finished.** All 590,499 were searched, and none reaches 130.

| Rows | Grids kept |
| ---: | ---: |
| 2 | 38 |
| 3 | 548 |
| 4 | 2,319 |
| 5 | 37,206 |
| 6 | 590,499 |

## How it was checked

- **Hidden tests.** Before the full run, the program was given starting rows from a known 129 grid and a known 122 grid in 13 rows. It found the exact number of completions that a separate program predicted, and none once the target was raised by one (logged in `logs/target_plus_one.txt`).
- **Every grid was searched.** The run reports the total number of candidate rows over all 590,499 grids: 407,009,742. A separately written program, which never runs the search, computes the same total.
- **Separate counts.** A separately written program gives the same number of six-row grids.
- **Clean rerun of tests.** Running in batches gave the same results as running grids one at a time, and stopping and restarting gave the same totals.

The full run took 12 hours 7 minutes on 20 cores of an NVIDIA DGX Spark.

## What could still be wrong

- The list of six-row grids uses the same row-by-row method as our 13 × 14 programs, so a flaw in that method would affect both.
- The result depends on z(13, 14; 4, 4) = 122. That is our own proof, and Barak proved it separately by a different method.
- Our programs were written by AI tools, and nobody outside the project has checked them.

A formal proof in Lean would be stronger evidence.

## Run it yourself

See `REPRODUCE.md` for exact versions, commands and expected output.

## Who did what

- **Robert Foster** ([capnrob97](https://github.com/capnrob97)) directed the project, ran the work, and is responsible for this result.
- **Clyde**, an AI agent built on OpenClaw and Qwen4-35B-A3B and running on a DGX Spark, wrote and ran the search programs, including `verify_grids.py` and `check.py`.
- **Claude**, an AI model from Anthropic, designed the method, wrote separate programs to check Clyde's counts, made the hidden tests, reviewed the results, and helped draft this README.

## Related work

- Moshe Barak, [Two exact Zarankiewicz numbers](https://zenodo.org/records/25423323) (19 December 2026), published this value first.
- [capnrob97/zarankiewicz-13x14](https://github.com/capnrob97/zarankiewicz-13x14) proves the 13 × 14 value used in step 1.
- [Zarankiewicz Numbers and Bipartite Ramsey Numbers](https://arxiv.org/abs/1604.01257) (2016) gave the earlier upper bound of 132.

## License

MIT. See `LICENSE`.
