#!/bin/bash
# Stage-2 full/batch run driver (item 8) + restart-safe chunk runner (items 2,3).
# Usage: ./stage2_run.sh <gridfile> <first> <last> <rows> <target> <MIN> \
#                        <workdir> [nworkers] [chunksize]
# Chunks of [s, e] run via:
#   partB_batch --batch <gridfile> s e rows target MIN <work>/chunks/c_<s>.res <work>/found
# Each chunk result file is written atomically by the binary (tmp+rename).
# Restart skips any chunk whose c_<s>.res already exists and parses.
set -u
cd "$(dirname "$0")"

GRID=$1; FIRST=$2; LAST=$3; ROWS=$4; TARGET=$5; MINV=$6; WORK=$7
NW=${8:-20}; CHUNK=${9:-500}
BIN=./partB_batch

mkdir -p "$WORK/chunks" "$WORK/found"

# Enumerate chunk start indices.
CHUNKS=()
s=$FIRST
while [ $s -le $LAST ]; do
  e=$((s + CHUNK - 1)); [ $e -gt $LAST ] && e=$LAST
  CHUNKS+=("$s:$e")
  s=$((e + 1))
done

# Filter out finished chunks (result file exists and first field == chunk start).
TODO=()
for c in "${CHUNKS[@]}"; do
  st=${c%%:*}
  f="$WORK/chunks/c_${st}.res"
  if [ -s "$f" ] && [ "$(awk '{print $1}' "$f" 2>/dev/null)" = "$st" ]; then
    continue
  fi
  TODO+=("$c")
done

echo "DRIVER start $(date -Is) grid=$GRID range=[$FIRST,$LAST] chunks=${#CHUNKS[@]} todo=${#TODO[@]} workers=$NW chunksize=$CHUNK"
if [ ${#TODO[@]} -eq 0 ]; then
  echo "DRIVER nothing to do (all chunks finished)"
else
  printf '%s\n' "${TODO[@]}" | \
    xargs -P "$NW" -I{} bash -c '
      s=${1%%:*}; e=${1##*:}
      ./partB_batch --batch '"$GRID"' $s $e '"$ROWS"' '"$TARGET"' '"$MINV"' \
        '"$WORK"'/chunks/c_${s}.res '"$WORK"'/found \
        > '"$WORK"'/chunks/log_c_${s}.txt 2>&1
      rc=$?
      [ $rc -ne 0 ] && echo "CHUNK_FAIL start=$s rc=$rc" >&2
      exit $rc
    ' _ {} || echo "DRIVER: at least one chunk failed (see chunks/ logs)"
fi

python3 - "$WORK" "$FIRST" "$LAST" <<'PYEOF'
import sys, os, re
work, first, last = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
cov = {}
bad = []
for fn in sorted(os.listdir(os.path.join(work, "chunks"))):
    if not (fn.startswith("c_") and fn.endswith(".res")): continue
    st = int(fn[2:-4])
    parts = open(os.path.join(work, "chunks", fn)).read().split()
    if len(parts) < 5 or parts[0] != str(st):
        bad.append((fn, "malformed")); continue
    a, b = int(parts[0]), int(parts[1])
    for i in range(a, b + 1):
        if i in cov: bad.append((i, f"covered twice by {fn} and {cov[i]}"))
        else: cov[i] = fn
missing = [i for i in range(first, last + 1) if i not in cov]
extra   = [i for i in cov if i < first or i > last]
if missing: print(f"COVERAGE_FAIL missing={len(missing)} first_few={missing[:5]}")
elif extra: print(f"COVERAGE_FAIL out_of_range={len(extra)} first_few={extra[:5]}")
elif bad:   print(f"COVERAGE_FAIL malformed/dup: {bad[:5]}")
else:       print(f"COVERAGE_OK indices [{first},{last}] each covered exactly once ({len(cov)} grids)")
PYEOF

# Totals over all chunk result files.
awk '
  { ways += $4; cands += $5; n += $3 }
  END { printf "TOTALS grids=%d total_ways=%d total_candidates=%d\n", n, ways, cands }
' "$WORK"/chunks/c_*.res

echo "DRIVER_DONE $(date -Is)"
