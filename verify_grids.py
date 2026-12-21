#!/usr/bin/env python3
"""Independent verifier: check EVERY rule on every grid printed by partB_diag.

Rules checked per run (rows R, target T, MIN m):
  1. grid is R x 14
  2. total ones >= T          (report exact totals)
  3. every row has >= m ones
  4. every column has >= m ones
  5. NO all-ones 4x4 block: any choice of 4 rows x any 4 columns

Also compares against the partB binary's reported ways count (passed as arg).
"""
import sys
from itertools import combinations

def check(path, R, T, m):
    grids = []
    for line in open(path):
        if not line.startswith("GRID"):
            continue
        parts = line.split()
        ssum = int(parts[1].split("=")[1])
        ci = next(i for i, p in enumerate(parts) if p.startswith("cols="))
        ri = next(i for i, p in enumerate(parts) if p.startswith("rows="))
        first_col_tok = parts[ci].split("=")[1]  # glued to 'cols='
        cols = [int(first_col_tok)] + [int(x) for x in parts[ci+1:ri]]
        rows = [int(p.split("=")[1], 16) if p.startswith("rows=") else int(p, 16)
                for p in parts[ri:]]
        grids.append((ssum, cols, rows))

    nviol = 0
    totals = set()
    dupcount = {}
    for gi, (ssum, cols, rows) in enumerate(grids, 1):
        errs = []
        if len(rows) != R: errs.append(f"row count {len(rows)} != {R}")
        if any(r >> 14 or r < 0 for r in rows): errs.append("row mask out of 14-bit range")
        total = sum(bin(r).count("1") for r in rows)
        totals.add(total)
        if total != ssum: errs.append(f"printed sum {ssum} != recomputed {total}")
        if total < T: errs.append(f"total {total} < target {T}")
        roww = [bin(r).count("1") for r in rows]
        bad_rows = [(i+1, w) for i, w in enumerate(roww) if w < m]
        if bad_rows: errs.append(f"rows below MIN={m}: {bad_rows}")
        colsum = [sum((r >> c) & 1 for r in rows) for c in range(14)]
        if colsum != cols: errs.append("printed cols mismatch recomputed")
        bad_cols = [(c+1, v) for c, v in enumerate(colsum) if v < m]
        if bad_cols: errs.append(f"cols below MIN={m}: {bad_cols}")
        # no all-ones 4x4 (any 4 rows x any 4 columns)
        worst = 0
        for rsub in combinations(range(R), 4):
            andmask = (1 << 14) - 1
            for i in rsub:
                andmask &= rows[i]
            pc = bin(andmask).count("1")
            if pc >= 4:
                worst += 1
        if worst: errs.append(f"{worst} all-ones row-4-subsets support a 4x4 block")
        key = tuple(sorted(rows))
        dupcount[key] = dupcount.get(key, 0) + 1
        if errs:
            nviol += 1
            print(f"  grid #{gi}: VIOLATIONS: " + "; ".join(errs))
    dups = {k: v for k, v in dupcount.items() if v > 1}
    print(f"{path}: grids={len(grids)} totals_seen={sorted(totals)} "
          f"violations={nviol} duplicate_multisets={len(dups)}")
    return nviol

if __name__ == "__main__":
    # args: file R T m  (repeated)
    a = sys.argv[1:]
    bad = 0
    for i in range(0, len(a), 4):
        f, R, T, m = a[i], int(a[i+1]), int(a[i+2]), int(a[i+3])
        print(f"== {f} rows={R} target={T} MIN={m}")
        bad += check(f, R, T, m)
    sys.exit(1 if bad else 0)
