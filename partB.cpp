// partB.cpp - given one seed grid (6 rows), try every way to extend it to a
// full NC-column grid of `total` rows with >= `target` ones, no all-ones 4x4
// block, and MIN applied as both row minimum and column minimum.
//
// Input:  partB <gridfile> <total_rows> <target> <MIN>
//   gridfile: one seed grid, k rows (hex bitmask per line, bit j = col j).
//             Rows are re-sorted fullest->emptiest on load.
// Output: exact number of ways found; prints the first full grid found.
//
// Algorithm (per spec):
//   * Candidate list C = all NC-bit row patterns r with popcount(r) >= MIN and
//     popcount(r) <= min weight among seed rows, that keep the grid GOOD when
//     appended.  No isomorphism checks are performed; grids are never stored
//     (only counters + one printed result).
//   * Rows are added in a fixed order: index ascending in C, where C is sorted
//     by weight descending then mask value ascending.  At each step the next
//     chosen candidate index is >= the last chosen one, so every MULTISET of
//     added rows is tried exactly once (repeats allowed).
//   * After appending a row, candidates that no longer fit (weight > new
//     emptiest weight) are removed from C permanently.  Safe: in any full grid
//     extending the current prefix with non-increasing appended weights, every
//     remaining candidate c satisfies popcount(c) <= last appended weight <=
//     min weight over all rows of that full grid; such c can only appear at or
//     below the position of the emptiest seed row after re-sorting, hence it
//     still "fits" (weight-wise) in the final grid.  Removing candidates with
//     weight strictly greater than a later appended row would drop no valid
//     completion: such a row could never be placed under an existing row of
//     larger/equal weight without violating the non-increasing arrangement,
//     and arrangements are only required up to row permutation.
//   * Terminal rule: a finished grid is counted only if its total >= target
//     AND every column has at least MIN ones (row minimums hold by candidate
//     construction).
//   * Pruning (stop a branch only when unreachable):
//       P1 target total: if sum + (remaining_slots) * cap < target, no
//          completion can reach `target` even filling every remaining slot
//          with the heaviest legal row (cap = current min weight).  Safe.
//       P2 column minimum: each remaining row contributes AT MOST ONE one to
//          any single column c (bit c of a row mask is binary), so the best a
//          branch can ever do for column c is cnt[c] + remaining.  If that is
//          < MIN, prune.  When cnt[c] + remaining == MIN exactly (the column
//          "just reaches" MIN), EVERY remaining row must fill c; candidates
//          missing any such column are skipped here.
//   * GOOD test after each append uses only quads containing the new row:
//     for every triple {a,b,c} of existing rows, common columns = pm[a][b] &
//     pm[a][c]; a new all-ones 4x4 through the new row exists iff some triple
//     has |common_cols & newrow| >= 4.  This is exactly good_slow restricted to
//     quads containing the last row, so no BAD grid is ever extended.

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <string>
#include <vector>
#include <algorithm>
#include <chrono>
#include <sys/stat.h>
#include <unistd.h>

static const int NC = 14;
typedef uint16_t Row;

struct PairMasks { uint16_t pm[20][20]; };   // up to 20 rows

static void compute_pairmasks(const std::vector<Row>& rows, int k, PairMasks& P) {
    for (int i = 0; i < k; i++)
        for (int j = i + 1; j < k; j++) {
            uint16_t v = rows[i] & rows[j];
            P.pm[i][j] = P.pm[j][i] = v;
        }
}

// Incremental GOOD check: only quads containing row `newrow` (index k) can be
// newly bad.  Same logic as release_v5 good_after_append.
static bool good_after_append(const std::vector<Row>& rows, int k,
                              const PairMasks& P) {
    uint16_t nr = rows[k];
    for (int a = 0; a < k - 2; a++)
        for (int b = a + 1; b < k - 1; b++) {
            uint16_t ab = P.pm[a][b];
            for (int c = b + 1; c < k; c++) {
                uint16_t cols = ab & P.pm[a][c];
                if (__builtin_popcount(cols & nr) >= 4) return false;
            }
        }
    return true;
}

static bool good_slow(const Row* rows, int k) {   // independent verifier
    if (k < 4) return true;
    for (int q = 0; q < (1 << k); q++) {
        if (__builtin_popcount(q) != 4) continue;
        int full_cols = 0;
        for (int c = 0; c < NC; c++) {
            uint16_t m = 0; int t = 0;
            for (int i = 0; i < k; i++)
                if (q & (1 << i)) {
                    if (rows[i] & (1u << c)) m |= (uint16_t)(1u << t);
                    t++;
                }
            if (m == 0xF) { full_cols++; if (full_cols >= 4) return false; }
        }
    }
    return true;
}

static long long ways = 0;
static long long nodes = 0;          // progress reporting only (stderr)
static std::vector<std::vector<Row>>* collect = nullptr;  // batch mode only: collect EVERY counted grid; null in single-grid mode (search behavior unchanged)
static int total_rows, MINW_, target;
static std::vector<Row> first_grid;
static bool found_first = false;

// colcnt[c] = ones so far in column c.
struct Ctx {
    PairMasks P;
    int cnt[NC];
};

static auto T_START = std::chrono::steady_clock::now();

// `cand` is sorted by weight desc, mask asc.  The legal continuations after
// choosing index i with new row weight w are the contiguous range
// [i, hi) where hi = first index > i whose weight exceeds min(capw, w).
// Passing ranges instead of copying vectors preserves order and membership
// exactly (same candidate set, same multiset order rule), only faster.
static void dfs(std::vector<Row>& rows, long long sum,
                const std::vector<Row>& cand, size_t lo, size_t hi, Ctx& cx) {
    int k = (int)rows.size();
    nodes++;
    if ((nodes & 0xFFFFFF) == 0) {
        fprintf(stderr, "[progress] nodes=%lld ways=%lld elapsed=%.0fs\n",
                nodes, ways,
                std::chrono::duration<double>(std::chrono::steady_clock::now() - T_START).count());
    }
    if (k == total_rows) {
        // Terminal rule: count only grids meeting BOTH the target total and
        // the column minimum MIN in every column.  (Row minimums already hold:
        // seed rows are checked >= MIN at load, candidates are built with
        // popcount >= MIN.)
        if (sum >= target) {
            bool colok = true;
            for (int c = 0; c < NC; c++)
                if (cx.cnt[c] < MINW_) { colok = false; break; }
            if (colok) {
                ways++;
                if (collect) collect->push_back(rows);   // batch mode records every completion; no search change
                if (!found_first) { found_first = true; first_grid = rows; }
            }
        }
        return;
    }

    // ---- Prune P1: target unreachable even with best-case fill.
    int capw = __builtin_popcount(rows.back());   // current emptiest weight
    int remaining = total_rows - k;
    if (sum + (long long)remaining * capw < target) return;

    // ---- Prune P2: column minimum unreachable.  (FIXED: the old bound used
    // `remaining * capw`, but a row adds at most ONE one per column.)
    // SAFETY of pruning when cnt[c] + remaining < MINW_: each of the `remaining`
    // rows still to be placed contributes AT MOST 1 one to column c, because
    // bit c of a row mask is either 0 or 1.  Hence cnt[c] + remaining is an
    // upper bound on what this branch can ever achieve for column c; if it is
    // below MINW_, no completion of this branch satisfies the column minimum.
    // Descendant nodes only have fewer remaining rows and never fewer ones in
    // any column, so every descendant fails the same test: pruning here drops
    // no valid grid.  (The old bound `need > remaining * capw` was far too
    // weak to ever fire -- it let grids with columns under MIN be counted.)
    // SAFETY of skipping candidates that miss a "just-reaching" column:
    // if cnt[c] + remaining == MINW_, then every remaining row MUST contain c,
    // or the column ends one short and is pruned by the rule above at the very
    // next node anyway; skipping such candidates here drops only branches that
    // are provably invalid, so no valid grid is lost.
    uint16_t tight = 0;                            // columns that must be filled from now on
    for (int c = 0; c < NC; c++) {
        int need = MINW_ - cx.cnt[c];
        if (need <= 0) continue;
        if (need > remaining) return;              // column can no longer reach MIN
        if (need == remaining) tight |= (uint16_t)(1u << c);  // just reaches: fill it every time
    }
    for (size_t i = lo; i < hi; i++) {
        Row r = cand[i];
        int w = __builtin_popcount(r);
        if (w > capw) continue;                   // stale candidate guard
        if ((tight & r) != tight) continue;       // a just-reaching column left empty -> pruned below anyway
        rows.push_back(r);

        // Update column counts.
        for (int c = 0; c < NC; c++)
            if (r & (1u << c)) cx.cnt[c]++;

        // Appended row is at index k (rows.size() == k+1); P covers rows
        // 0..k-1.  Passing k+1 would read out of bounds (v5 FIX note).
        bool ok = good_after_append(rows, k, cx.P);
        // Extend pair masks with the new row (index k).
        for (int a = 0; a < k; a++) {
            uint16_t v = rows[a] & r;
            cx.P.pm[a][k] = cx.P.pm[k][a] = v;
        }

        if (ok) {
            int newcap = w < capw ? w : capw;     // min weight now
            // Contiguous suffix of cand with weight <= newcap, starting >= i.
            size_t nhi = hi;
            while (nhi > i && __builtin_popcount(cand[nhi - 1]) > newcap) nhi--;
            dfs(rows, sum + w, cand, i, nhi, cx);
        }

        rows.pop_back();
        for (int c = 0; c < NC; c++)
            if (r & (1u << c)) cx.cnt[c]--;
    }
}

// Run the full search for ONE seed grid.  `rows` must already be sorted
// fullest->emptiest and validated.  Sets globals ways/nodes/found_first/
// first_grid; appends every counted grid to *collect when collect != null.
// Returns candidate count; *dfs_dt receives the dfs-only elapsed seconds
// (same span single-grid mode has always timed).
static size_t run_seed(std::vector<Row>& rows, double* dfs_dt) {
    int k = (int)rows.size();
    int capw = __builtin_popcount(rows.back());   // emptiest seed weight

    // Build candidate list: all NC-bit patterns with >= MIN ones and <= capw
    // that keep the seed GOOD when appended.  Sorted by weight desc, mask asc.
    std::vector<Row> cand;
    for (uint32_t m = 0; m < (1u << NC); m++) {
        int w = __builtin_popcount(m);
        if (w < MINW_ || w > capw) continue;
        Row r = (Row)m;
        std::vector<Row> tr = rows;
        tr.push_back(r);
        PairMasks P; compute_pairmasks(tr, k + 1, P);
        // New row is at index k (tr.size() == k+1).
        if (!good_after_append(tr, k, P)) continue;
        cand.push_back(r);
    }
    std::stable_sort(cand.begin(), cand.end(), [](Row a, Row b) {
        int pa = __builtin_popcount(a), pb = __builtin_popcount(b);
        if (pa != pb) return pa > pb;
        return a < b;
    });

    long long sum = 0;
    for (Row r : rows) sum += __builtin_popcount(r);

    Ctx cx;
    memset(&cx.P, 0, sizeof(cx.P));
    compute_pairmasks(rows, k, cx.P);
    memset(cx.cnt, 0, sizeof(cx.cnt));
    for (int i = 0; i < k; i++)
        for (int c = 0; c < NC; c++)
            if (rows[i] & (1u << c)) cx.cnt[c]++;

    auto t0 = std::chrono::steady_clock::now();
    dfs(rows, sum, cand, 0, cand.size(), cx);
    auto t1 = std::chrono::steady_clock::now();
    *dfs_dt = std::chrono::duration<double>(t1 - t0).count();
    return cand.size();
}

// ---------------- BATCH MODE (added for Stage 2; search rules unchanged) --
// usage: partB --batch <gridfile> <first_idx> <last_idx> <total_rows> <target>
//        <MIN> <resultpath> <foundir>
// Indices are 0-based, INCLUSIVE, into the lines of <gridfile> (kept-file
// format: "sum minrow colmin hexmasks...").  Per grid prints one line to
// stdout: GRID idx=<i> ways=<w> candidates=<c> time=<t>s.  If a grid yields
// ways>0, every completed grid is written immediately to <foundir>/ as
// "GRID sum=... cols=... rows=..." lines (verify_grids.py format), tmp file +
// rename so partial files can never appear.  After the range, one summary
// line "<first> <last> <grids_done> <total_ways> <total_candidates> <wall_s>"
// is written to <resultpath>.tmp.<pid> and then renamed onto <resultpath>,
// so a crash can never leave a half-written chunk result.
static int write_tmp_rename(const std::string& path, const std::string& data) {
    std::string tmp = path + ".tmp." + std::to_string((long)getpid());
    FILE* f = fopen(tmp.c_str(), "w");
    if (!f) { perror(tmp.c_str()); return 1; }
    fputs(data.c_str(), f);
    if (fclose(f) != 0) { perror("fclose"); return 1; }
    if (rename(tmp.c_str(), path.c_str()) != 0) { perror("rename"); return 1; }
    return 0;
}

static int run_batch(int argc, char** argv) {
    if (argc != 10) {
        fprintf(stderr, "usage: %s --batch <gridfile> <first_idx> <last_idx>"
                        " <total_rows> <target> <MIN> <resultpath> <foundir>\n",
                argv[0]);
        return 1;
    }
    const char* gfile = argv[2];
    long first = atol(argv[3]);
    long last  = atol(argv[4]);
    total_rows = atoi(argv[5]);
    target     = atoi(argv[6]);
    MINW_      = atoi(argv[7]);
    std::string resultpath = argv[8];
    std::string foundir    = argv[9];
    if (first < 0 || last < first) { fprintf(stderr, "bad index range\n"); return 1; }
    mkdir(foundir.c_str(), 0755);

    // Load all grid lines once.
    std::vector<std::string> lines;
    {
        FILE* f = fopen(gfile, "r");
        if (!f) { perror(gfile); return 1; }
        char buf[4096];
        while (fgets(buf, sizeof buf, f)) {
            size_t len = strlen(buf);
            while (len && (buf[len-1] == '\n' || buf[len-1] == '\r')) buf[--len] = 0;
            lines.push_back(std::string(buf));
        }
        fclose(f);
    }
    if (last >= (long)lines.size()) {
        fprintf(stderr, "index %ld beyond file (%zu lines)\n", last, lines.size());
        return 1;
    }

    long long total_ways = 0, total_cand = 0;
    auto T_CHUNK = std::chrono::steady_clock::now();
    for (long idx = first; idx <= last; idx++) {
        // Parse kept-file line: "sum minrow colmin hexmasks...".
        std::vector<Row> rows;
        {
            char lbuf[4096];
            snprintf(lbuf, sizeof lbuf, "%s", lines[idx].c_str());
            char* p = lbuf;
            int field = 0;
            while (*p) {
                while (*p == ' ' || *p == '\t') p++;
                if (!*p) break;
                char* start = (char*)p;
                while (*p && *p != ' ' && *p != '\t') p++;
                char savedc = *p;
                *p = 0;
                field++;
                if (field > 3) rows.push_back((Row)(uint16_t)strtoul(start, nullptr, 16));
                if (!savedc) break;
                *p = savedc;
            }
        }
        int k = (int)rows.size();
        if (k < 4 || k > 18) {
            fprintf(stderr, "idx %ld: unexpected seed row count %d\n", idx, k);
            return 2;
        }
        std::stable_sort(rows.begin(), rows.end(), [](Row a, Row b) {
            int pa = __builtin_popcount(a), pb = __builtin_popcount(b);
            if (pa != pb) return pa > pb;
            return a < b;
        });
        for (Row r : rows)
            if (__builtin_popcount(r) < MINW_) {
                fprintf(stderr, "idx %ld: seed row below MIN\n", idx);
                return 2;
            }
        if (!good_slow(rows.data(), k)) {
            fprintf(stderr, "idx %ld: seed grid is not GOOD\n", idx);
            return 2;
        }

        // Reset per-grid state.  collect != null => every completion recorded.
        ways = 0; nodes = 0; found_first = false; first_grid.clear();
        std::vector<std::vector<Row>> founds;
        collect = &founds;
        double dfs_dt = 0;
        auto tg0 = std::chrono::steady_clock::now();
        size_t ncand = run_seed(rows, &dfs_dt);
        double gt = std::chrono::duration<double>(
            std::chrono::steady_clock::now() - tg0).count();
        collect = nullptr;

        total_ways += ways;
        total_cand += (long long)ncand;
        printf("GRID idx=%ld ways=%lld candidates=%zu time=%.3fs\n",
               idx, ways, ncand, gt);
        fflush(stdout);

        if (ways > 0) {
            // Save EVERY completed grid for this seed immediately (spec item 4).
            for (size_t j = 0; j < founds.size(); j++) {
                long long s = 0;
                int cc[NC] = {};
                for (Row r : founds[j]) {
                    s += __builtin_popcount(r);
                    for (int c = 0; c < NC; c++)
                        if (r & (1u << c)) cc[c]++;
                }
                std::string data;
                char line[512];
                int off = snprintf(line, sizeof line, "GRID sum=%lld cols=", s);
                data.append(line, off);
                for (int c = 0; c < NC; c++) {
                    off = snprintf(line, sizeof line, "%s%d", c ? " " : "", cc[c]);
                    data.append(line, off);
                }
                // verify_grids.py expects the first row mask glued to "rows="
                // (same layout as the diag files): "rows=xxxx yyyy ...".
                data += " rows=";
                for (size_t k = 0; k < founds[j].size(); k++) {
                    off = snprintf(line, sizeof line, "%s%04x",
                                   k ? " " : "", founds[j][k]);
                    data.append(line, off);
                }
                data += "\n";
                char path[512];
                snprintf(path, sizeof path, "%s/g%ld_w%zu.txt",
                         foundir.c_str(), idx, j);
                if (write_tmp_rename(path, data)) return 3;
            }
        }
    }

    double wall = std::chrono::duration<double>(
        std::chrono::steady_clock::now() - T_CHUNK).count();
    char res[256];
    snprintf(res, sizeof res, "%ld %ld %ld %lld %lld %.3f\n",
             first, last, last - first + 1, total_ways, total_cand, wall);
    if (write_tmp_rename(resultpath, std::string(res))) return 3;
    printf("SUMMARY %s", res);
    fflush(stdout);
    return 0;
}
// ---------------- end batch mode -------------------------------------------

int main(int argc, char** argv) {
    if (argc >= 2 && strcmp(argv[1], "--batch") == 0)
        return run_batch(argc, argv);
    if (argc != 5) {
        fprintf(stderr, "usage: %s <gridfile> <total_rows> <target> <MIN>\n",
                argv[0]);
        return 1;
    }
    const char* fn = argv[1];
    total_rows = atoi(argv[2]);
    target     = atoi(argv[3]);
    MINW_      = atoi(argv[4]);

    FILE* f = fopen(fn, "r");
    if (!f) { perror(fn); return 1; }
    std::vector<Row> rows;
    char buf[256];
    while (fgets(buf, sizeof buf, f)) {
        // Two accepted formats:
        //  1) binary row: exactly NC chars of '0'/'1' (test files)
        //  2) kept-file line: "sum minrow colmin %04x ..." hex masks
        size_t len = strlen(buf);
        while (len && (buf[len-1] == '\n' || buf[len-1] == '\r')) buf[--len] = 0;
        // Format 2: first field is a decimal number followed by more fields.
        char* sp = strchr(buf, ' ');
        bool looks_kept = false;
        if (sp) {
            for (char* p = buf; *p; p++)
                if (*p < '0' || *p > '9') { looks_kept = true; break; }
        }
        if (!looks_kept && len == NC) {
            bool allbits = true;
            for (size_t i = 0; i < len; i++)
                if (buf[i] != '0' && buf[i] != '1') { allbits = false; break; }
            if (allbits) {
                Row v = 0;
                for (int c = 0; c < NC; c++)
                    if (buf[c] == '1') v |= (uint16_t)(1u << c);
                rows.push_back(v);
                continue;
            }
        }
        // Fallback: kept-file line -> "sum minrow colmin hexmasks...".
        int field = 0;
        char* p = buf;
        while (*p) {
            while (*p == ' ' || *p == '\t') p++;
            if (!*p) break;
            char* start = p;
            while (*p && *p != ' ' && *p != '\t') p++;
            char savedc = *p;
            *p = 0;
            field++;
            // Skip first three decimal fields (sum, minrow, colmin); parse
            // subsequent hex masks.
            if (field > 3) {
                unsigned v = (unsigned)strtoul(start, nullptr, 16);
                rows.push_back((Row)v);
            }
            if (!savedc) break;
            *p = savedc;
        }
    }
    fclose(f);
    int k = (int)rows.size();
    if (k < 4 || k > 18) {
        fprintf(stderr, "unexpected seed row count %d\n", k); return 2;
    }
    // Sort fullest -> emptiest (spec: representative ordering).
    std::stable_sort(rows.begin(), rows.end(), [](Row a, Row b) {
        int pa = __builtin_popcount(a), pb = __builtin_popcount(b);
        if (pa != pb) return pa > pb;
        return a < b;
    });

    // Seed must itself be GOOD and satisfy row minimum.
    for (Row r : rows)
        if (__builtin_popcount(r) < MINW_) {
            fprintf(stderr, "seed row below MIN\n"); return 2;
        }
    if (!good_slow(rows.data(), k)) {
        fprintf(stderr, "seed grid is not GOOD\n"); return 2;
    }

    double dfs_dt = 0;
    size_t ncand = run_seed(rows, &dfs_dt);

    printf("seed=%s rows=%d total_rows=%d target=%d MIN=%d\n",
           fn, k, total_rows, target, MINW_);
    printf("candidates=%zu ways=%lld time=%.3fs\n", ncand, ways, dfs_dt);
    if (found_first) {
        // Verify the first found grid before printing.
        if (!good_slow(first_grid.data(), total_rows)) {
            fprintf(stderr, "INTERNAL ERROR: found grid not GOOD\n");
            return 5;
        }
        long long s = 0;
        int cc[NC] = {};
        for (Row r : first_grid) s += __builtin_popcount(r);
        for (int i = 0; i < total_rows; i++)
            for (int c = 0; c < NC; c++)
                if (first_grid[i] & (1u << c)) cc[c]++;
        printf("first grid (%d rows, %lld ones):", total_rows, s);
        for (Row r : first_grid) printf(" %04x", r);
        printf("\n");
    } else {
        printf("no full grid found\n");
    }
    return 0;
}
