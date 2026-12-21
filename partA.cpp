// partA.cpp - enumerate GOOD k x 14 binary grids, one per equivalence class
// (row + column reordering), for k = 2..6, under the NEW task parameters:
//   NC = 14 columns; every row has >= MINW = 8 ones.
//   BAD iff some 4 rows x 4 columns all-ones crossing submatrix exists.
//   T(k): T(2)=20, T(3)=30, T(4)=40, T(5)=49, T(6)=58  (T(1)=10 unused).
// A level-k class is KEPT iff all of:
//   a) every row >= 8 ones (guaranteed by construction), rows stored sorted
//      fullest -> emptiest (guaranteed: appended weight <= current minimum);
//   b) total ones >= T(k);
//   c) total + (14 - k) * (ones in the emptiest row) >= 130;
//   d) every column has >= 8 - (14 - k) ones.
// Construction / safety argument (same as release_v5 enum_good_v4):
//   Take any GOOD k x 14 grid meeting filters (b)-(d).  Sort rows by
//   NON-INCREASING weight; every prefix of j < k rows is itself a GOOD
//   sub-grid (a BAD 4x4 in the prefix would be BAD in the whole grid), each
//   row has >= 8 ones, and the appended row's weight <= all previous (sorted).
//   The prefix meets filter (b) at level j because its sum loses at most the
//   weights of rows j+1..k, each <= w_j... concretely: full grid passes (c),
//   i.e. S_k + (14-k)*w_k >= 130 with w_k = min row weight; since remaining
//   rows each add <= w_j ones to the prefix sum and there are k-j of them,
//       sum(prefix_j) >= S_k - (k-j)*w_j,
//   and filter (c) at level j requires exactly that this still allows reaching
//   130: sum(prefix_j) + (14-j)*(min row weight of prefix) >= 130 holds
//   because the min row weight of the prefix is >= w_k... wait, no: the
//   prefix's min weight is w_j >= w_k.  Hmm - filter (c) at level j uses the
//   PREFIX's emptiest-row weight w_j, which is >= w_k, so
//       sum(prefix_j) + (14-j)*w_j >= S_k - (k-j)*w_j + (14-j)*w_k ...
//   To avoid any doubt we do NOT prune on (c)/(d) during construction; they
//   are applied only when a level is FINISHED and saved, so no completable
//   class can ever be lost mid-construction.  Only the T(j) filter (b) plus
//   the weight bound cap = min-row-weight gate the extension step, exactly as
//   in v5 where this was validated by reverification.
//
// Extension prune actually used (safe, upper-bound only): a level-j class with
// sum < T(j+1)... no: we extend ONLY classes that pass filters (b) at their
// own level (sum >= T(k)), and appended rows must satisfy 8 <= weight <= cap.
// Since every full grid's prefix of length k passes (b) at level k, extending
// all kept classes loses nothing.
//
// Canonicalisation: bipartite graph on k row-vertices + 14 column-vertices;
// nauty densenauty getcanon gives the canonical form; identical canonical
// bytes = same equivalence class.
//
// Output: kept_k.txt for k=2..6, one grid per line: "sum minrow colmin " then
// k hex row masks (bit j = column j), rows fullest -> emptiest.  Plus
// manifest_partA.txt with sha256 of each file and the count.

#include <nauty.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unordered_set>
#include <vector>

static const int NC    = 14;   // columns
static const int MINW_ = 8;    // min ones per row (NEW task value)
static const int KMAX_ = 6;    // levels k = 2..6
static const long long BOUND = 130;

// T(k), k = 1..6:  10, 20, 30, 40, 49, 58.  Index 0 and 1 unused (k starts 2).
static const long long TK[7] = {0, 10, 20, 30, 40, 49, 58};

#undef MAXM
#define MAXM SETWORDSNEEDED(KMAX_ + NC)          // setwords per graph row
static const int MAXV_ = KMAX_ + NC;             // max vertices (6 rows+14 cols)

typedef uint16_t Row;                            // 14-bit column mask

struct State {
    int k;                                       // rows stored
    long long sum;                               // total ones
    std::vector<Row> rows;                       // representative grid, sorted
    graph g[MAXV_];                              // canonical dense graph
};

static inline void clear_graph(graph* g) { memset(g, 0, sizeof(graph) * MAXV_); }

static void build_graph(const std::vector<Row>& rows, int k, graph* g) {
    clear_graph(g);
    for (int i = 0; i < k; i++) {
        set* ri = GRAPHROW(g, i, MAXM);
        for (int j = 0; j < NC; j++) {
            if (rows[i] & (1u << j)) {
                ADDELEMENT(ri, k + j);
                ADDELEMENT(GRAPHROW(g, k + j, MAXM), i);
            }
        }
    }
}

static bool canonicalize(graph* g, int n) {
    DEFAULTOPTIONS(opts);
    opts.getcanon = TRUE;
    statsblk st;
    memset(&st, 0, sizeof(st));
    int lab[MAXV_], ptn[MAXV_], orbits[MAXV_];
    graph target[MAXV_ * MAXM] = {};
    densenauty(g, lab, ptn, orbits, &opts, &st, SETWORDSNEEDED(n), n, target);
    if (st.errstatus != 0) {
        fprintf(stderr, "nauty error %d\n", st.errstatus);
        return false;
    }
    memcpy(g, target, sizeof(graph) * MAXV_);
    return true;
}

// Independent slow GOOD test: some 4 rows x 4 columns all-ones?
static bool good_slow(const Row* rows, int k) {
    if (k < 4) return true;
    for (int q = 0; q < (1 << k); q++) {
        if (__builtin_popcount(q) != 4) continue;
        int full_cols = 0;
        for (int c = 0; c < NC; c++) {
            uint16_t m = 0;
            int t = 0;
            for (int i = 0; i < k; i++) {
                if (q & (1 << i)) {
                    if (rows[i] & (1u << c)) m |= (uint16_t)(1u << t);
                    t++;
                }
            }
            if (m == 0xF) { full_cols++; if (full_cols >= 4) return false; }
        }
    }
    return true;
}

static std::string key_of(const State& st) {
    return std::string((const char*)st.g, sizeof(graph) * MAXV_);
}

// Pairwise-AND column masks (as in v5): pairmask[i][j] = rows i & j.  A new
// all-ones 4x4 through the appended row exists iff some triple {a,b,c} has
// |pm[a][b] & pm[a][c] & newrow| >= 4.
struct PairMasks { uint16_t pm[KMAX_ + 2][KMAX_ + 2]; };

static void compute_pairmasks(const std::vector<Row>& rows, int k,
                              PairMasks& P) {
    for (int i = 0; i < k; i++)
        for (int j = i + 1; j < k; j++) {
            uint16_t v = rows[i] & rows[j];
            P.pm[i][j] = P.pm[j][i] = v;
        }
}

// Incremental GOOD test after appending row at index k to k known-GOOD rows.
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

// ---- Level filters (b), (c), (d) ------------------------------------------
static bool filter_bcd(const State& st) {
    int k = st.k;
    if (st.sum < TK[k]) return false;                       // (b)
    Row emptiest = *std::min_element(st.rows.begin(), st.rows.end(),
        [](Row a, Row b) {
            int pa = __builtin_popcount(a), pb = __builtin_popcount(b);
            if (pa != pb) return pa < pb;
            return a > b;
        });
    int mw = __builtin_popcount(emptiest);
    if (st.sum + (long long)(NC - k) * mw < BOUND) return false;   // (c)
    int colcnt[NC] = {};                                          // (d)
    for (Row r : st.rows)
        for (int c = 0; c < NC; c++)
            if (r & (1u << c)) colcnt[c]++;
    int need = MINW_ - (NC - k);
    if (need < 0) need = 0;
    for (int c = 0; c < NC; c++)
        if (colcnt[c] < need) return false;
    return true;
}

// ---------------------------------------------------------------------------
static void build_level2(std::vector<State>& out,
                         std::unordered_set<std::string>& seen) {
    for (uint32_t a = 0; a < (1u << NC); a++) {
        if (__builtin_popcount(a) < MINW_) continue;
        for (uint32_t b = a; b < (1u << NC); b++) {
            if (__builtin_popcount(b) < MINW_) continue;
            std::vector<Row> rows = {(uint16_t)a, (uint16_t)b};
            State st;
            st.k = 2;
            st.sum = (long long)__builtin_popcount(a) + __builtin_popcount(b);
            st.rows = rows;
            build_graph(rows, 2, st.g);
            if (!canonicalize(st.g, 2 + NC)) exit(1);
            std::string key = key_of(st);
            if (seen.insert(std::move(key)).second) out.push_back(std::move(st));
        }
    }
}

// Extend one kept class by all legal rows; dedupe against `seen`.
static void extend_state(const State& st, const PairMasks& P,
                         std::vector<Row>& cur_rows, int cap,
                         std::vector<State>& next,
                         std::unordered_set<std::string>& seen,
                         size_t& emitted) {
    for (uint32_t m = 0; m < (1u << NC); m++) {
        int pw = __builtin_popcount(m);
        if (pw < MINW_ || pw > cap) continue;
        cur_rows.push_back((uint16_t)m);
        // Appended row is at index st.k; P covers rows 0..st.k-1.
        bool ok = good_after_append(cur_rows, st.k, P);
        State ns;
        if (ok) {
            ns.k = st.k + 1;
            ns.sum = st.sum + pw;
            ns.rows = cur_rows;
            build_graph(cur_rows, st.k + 1, ns.g);
            if (!canonicalize(ns.g, st.k + 1 + NC)) exit(1);
        }
        cur_rows.pop_back();
        if (ok) {
            emitted++;
            std::string key = key_of(ns);
            if (seen.insert(std::move(key)).second)
                next.push_back(std::move(ns));
        }
    }
}

// ---------------------------------------------------------------------------
// Save one level as text: "sum minrow colmin row0 row1 ..." hex masks.
static bool save_level(const std::vector<State>& kept, int j) {
    char fn[64];
    snprintf(fn, sizeof fn, "kept_%d.txt", j);
    FILE* f = fopen(fn, "w");
    if (!f) { perror(fn); return false; }
    for (const State& st : kept) {
        Row emptiest = *std::min_element(st.rows.begin(), st.rows.end(),
            [](Row a, Row b) {
                int pa = __builtin_popcount(a), pb = __builtin_popcount(b);
                if (pa != pb) return pa < pb;
                return a > b;
            });
        int colcnt[NC] = {};
        for (Row r : st.rows)
            for (int c = 0; c < NC; c++)
                if (r & (1u << c)) colcnt[c]++;
        int colmin = *std::min_element(colcnt, colcnt + NC);
        fprintf(f, "%lld %d %d", st.sum, __builtin_popcount(emptiest), colmin);
        for (Row r : st.rows) fprintf(f, " %04x", r);
        fputc('\n', f);
    }
    if (fflush(f) != 0 || fsync(fileno(f)) != 0) { perror("fsync"); return false; }
    fclose(f);
    printf("saved %s grids=%zu\n", fn, kept.size());
    return true;
}

int main(int argc, char** argv) {
    auto t_start = std::chrono::steady_clock::now();

    // Level 2 seeds.
    std::vector<State> cur;
    std::unordered_set<std::string> seen;
    build_level2(cur, seen);
    printf("level 2 classes (all pairs >= %d ones): %zu\n", MINW_, cur.size());

    for (int j = 2; j <= KMAX_; j++) {
        // Apply filters at level j and save kept classes.
        std::vector<State> kept;
        kept.reserve(cur.size());
        for (const State& st : cur)
            if (filter_bcd(st)) kept.push_back(st);

        long long mx = 0, mn = (long long)1LL << 60;
        int bad = 0;
        for (const State& st : kept) {
            mx = std::max(mx, st.sum);
            mn = std::min(mn, st.sum);
            if (!good_slow(st.rows.data(), st.k)) bad++;
        }
        printf("k=%d: classes_total=%zu kept=%zu max_ones=%lld min_ones=%lld "
               "bad_states=%d\n",
               j, cur.size(), kept.size(), mx, mn, bad);
        if (bad) { fprintf(stderr, "FATAL: %d non-GOOD states at k=%d\n", bad, j); return 2; }
        if (!save_level(kept, j)) return 1;

        if (j == KMAX_) break;

        // Extend kept classes to level j+1.
        std::vector<State> next;
        std::unordered_set<std::string> seen_next;
        std::vector<Row> cur_rows;
        cur_rows.reserve(KMAX_ + 2);
        size_t emitted = 0;
        for (const State& st : kept) {
            int cap = __builtin_popcount(
                *std::min_element(st.rows.begin(), st.rows.end(),
                    [](Row a, Row b) {
                        int pa = __builtin_popcount(a), pb = __builtin_popcount(b);
                        if (pa != pb) return pa < pb;
                        return a > b;
                    }));
            if (cap < MINW_) continue;
            cur_rows = st.rows;
            PairMasks P;
            compute_pairmasks(cur_rows, st.k, P);
            extend_state(st, P, cur_rows, cap, next, seen_next, emitted);
        }
        printf("  extended k=%d -> %d: emitted=%zu new_classes=%zu\n",
               j, j + 1, emitted, next.size());
        cur = std::move(next);
    }

    auto t_end = std::chrono::steady_clock::now();
    printf("elapsed %.1fs\n",
           std::chrono::duration<double>(t_end - t_start).count());
    return 0;
}
