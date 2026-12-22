/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos.h"
#include "jaos_internal.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

constexpr int MIR_DIVISORS = 8;
constexpr int MIR_PATH = 6;
constexpr double MIR_NEAR = 1e-9;
constexpr double MIR_AWAY = 1e-5;
constexpr double MIR_DEPTH = 1e-6;
constexpr double MIR_SHARE = 1e-3;
constexpr double MIR_LAMBDA = 1e6;
constexpr double MIR_GAIN = 1e-9;
constexpr int64_t MIR_WORK = 4000;
constexpr int64_t MIR_WORK_MOST = 200000000;
constexpr int64_t HULL_POINTS = 1024;
constexpr int HULL_PARTS = 64;
constexpr double HULL_NEAR = 1e-6;

typedef enum {
    SIDES_NEAREST = 0,
    SIDES_UP,
    SIDES_DOWN,
    SIDES_COUNT,
} mirsides;

typedef struct {
    int64_t v;
    double h, t;
    bool whole, inside;
} mirterm;

typedef struct {
    const jm_mir_view *V;
    const jaos_model *lp;
    int64_t nc, nr;
    const double *x, *act;

    double *g, *w, *pi, *keep_g, *keep_w;
    bool *on, *ron, *high;
    int64_t *col, *row, ncol, nrow, keep_ncol, keep_nrow;

    int64_t *vub, *vlb;
    double *vub_at, *vlb_at;
    double *dist[2];
    double *rnorm;
    bool *used;
    int64_t *used_row, nused;

    mirterm *term;
    int64_t nterm;
    double beta, norm, most;

    jm_mir_step *step;
    int64_t nstep, step_cap;
    int64_t work;
} mirsep;

double jm_mir_side(const jm_mir_view *V, int64_t v, bool high)
{
    const jaos_model *const lp = V->lp;
    const int64_t nc = lp->num_col;
    if (v >= nc)
        return high ? lp->row_upper[v - nc] : lp->row_lower[v - nc];
    const double own = high ? lp->col_upper[v] : lp->col_lower[v];
    return isfinite(own) ? own : high ? V->implied_hi[v] : V->implied_lo[v];
}

bool jm_mir_nearer_high(const jm_mir_view *V, int64_t v)
{
    const jaos_model *const lp = V->lp;
    const double lo = jm_mir_side(V, v, false), hi = jm_mir_side(V, v, true);
    if (!isfinite(lo) || !isfinite(hi))
        return !isfinite(lo);
    const double at = v >= lp->num_col ? lp->sol_row[v - lp->num_col]
                                       : lp->sol_col[v];
    return hi - at < at - lo;
}

bool jm_mir_whole(const jm_mir_view *V, int64_t v)
{
    const int64_t nc = V->lp->num_col;
    return v < nc ? V->integer[v] : V->whole_row[v - nc];
}

bool jm_mir_fixed(const jm_mir_view *V, int64_t v)
{
    if (V->decimal && v < V->lp->num_col &&
        isfinite(V->lp->col_lower[v]) != isfinite(V->lp->col_upper[v]))
        return false;
    return jm_mir_side(V, v, false) == jm_mir_side(V, v, true);
}

void jm_mir_list_free(jm_mir_list *L)
{
    free(L->cut);
    free(L->step);
    free(L->flip);
    free(L->index);
    free(L->value);
    *L = (jm_mir_list){0};
}

static double apart(double hi, double lo)
{
    return hi - lo > 0.0 ? hi - lo : 0.0;
}

static void variable_bounds(mirsep *S)
{
    const jaos_model *const lp = S->lp;
    for (int64_t j = 0; j < S->nc; j++) {
        S->vub[j] = S->vlb[j] = -1;
        S->vub_at[j] = S->vlb_at[j] = INFINITY;
    }
    S->work += S->nc + S->nr;
    for (int64_t i = 0; i < S->nr; i++) {
        const int64_t p = lp->ar_start[i];
        const double lo = lp->row_lower[i], hi = lp->row_upper[i];
        if (lp->ar_start[i + 1] - p != 2 || lo == hi)
            continue;
        for (int t = 0; t < 2; t++) {
            const int64_t j = lp->ar_index[p + t], y = lp->ar_index[p + 1 - t];
            const double a = lp->ar_value[p + t];
            if (S->V->integer[j] || !S->V->integer[y] || a == 0.0 ||
                lp->ar_value[p + 1 - t] == 0.0)
                continue;
            for (int up = 0; up < 2; up++) {
                const double end = up ? hi : lo;
                if (!isfinite(end))
                    continue;
                const double gap = fabs(end - S->act[i]) / fabs(a);
                const bool caps = (a > 0.0) == (up == 1);
                double *const at = caps ? &S->vub_at[j] : &S->vlb_at[j];
                if (gap < *at) {
                    *at = gap;
                    *(caps ? &S->vub[j] : &S->vlb[j]) = i;
                }
            }
        }
    }
}

static void distances(mirsep *S)
{
    S->work += S->nc + S->nr;
    for (int64_t j = 0; j < S->nc; j++) {
        S->dist[0][j] = S->dist[1][j] = 0.0;
        if (S->V->integer[j])
            continue;
        double d = INFINITY;
        for (int up = 0; up < 2; up++) {
            const double b = jm_mir_side(S->V, j, up == 1);
            if (isfinite(b))
                d = fmin(d, fabs(b - S->x[j]));
        }
        S->dist[1][j] = d > MIR_NEAR ? d : 0.0;
        d = fmin(d, fmin(S->vub_at[j], S->vlb_at[j]));
        S->dist[0][j] = d > MIR_NEAR ? d : 0.0;
    }
    for (int64_t i = 0; i < S->nr; i++) {
        double s = 0.0;
        for (int64_t k = S->lp->ar_start[i]; k < S->lp->ar_start[i + 1]; k++)
            s += S->lp->ar_value[k] * S->lp->ar_value[k];
        S->rnorm[i] = s;
    }
}

static void clear(mirsep *S)
{
    for (int64_t k = 0; k < S->ncol; k++) {
        S->on[S->col[k]] = false;
        S->g[S->col[k]] = 0.0;
    }
    for (int64_t k = 0; k < S->nrow; k++) {
        S->ron[S->row[k]] = false;
        S->w[S->row[k]] = 0.0;
    }
    S->ncol = S->nrow = 0;
}

static void add_row(mirsep *S, int64_t i, double by)
{
    const jaos_model *const lp = S->lp;
    if (!S->ron[i]) {
        S->ron[i] = true;
        S->row[S->nrow++] = i;
    }
    S->w[i] += by;
    S->work += lp->ar_start[i + 1] - lp->ar_start[i];
    for (int64_t k = lp->ar_start[i]; k < lp->ar_start[i + 1]; k++) {
        const int64_t j = lp->ar_index[k];
        if (!S->on[j]) {
            S->on[j] = true;
            S->col[S->ncol++] = j;
        }
        S->g[j] += by * lp->ar_value[k];
    }
}

static double entry(const mirsep *S, int64_t i, int64_t j)
{
    for (int64_t k = S->lp->ar_start[i]; k < S->lp->ar_start[i + 1]; k++)
        if (S->lp->ar_index[k] == j)
            return S->lp->ar_value[k];
    return 0.0;
}

static bool eliminate(mirsep *S, int64_t i, int64_t j)
{
    const double a = entry(S, i, j), by = -S->g[j] / a;
    if (a == 0.0 || !isfinite(by) || by == 0.0 ||
        !JM_GROW(S->step, S->step_cap, S->nstep + 1))
        return false;
    S->step[S->nstep++] = (jm_mir_step){ .row = i, .col = j };
    add_row(S, i, by);
    S->g[j] = 0.0;
    return true;
}

static void keep_state(mirsep *S)
{
    S->keep_ncol = S->ncol;
    S->keep_nrow = S->nrow;
    for (int64_t k = 0; k < S->ncol; k++)
        S->keep_g[k] = S->g[S->col[k]];
    for (int64_t k = 0; k < S->nrow; k++)
        S->keep_w[k] = S->w[S->row[k]];
}

static void back_state(mirsep *S)
{
    while (S->ncol > S->keep_ncol) {
        const int64_t j = S->col[--S->ncol];
        S->on[j] = false;
        S->g[j] = 0.0;
    }
    while (S->nrow > S->keep_nrow) {
        const int64_t i = S->row[--S->nrow];
        S->ron[i] = false;
        S->w[i] = 0.0;
    }
    for (int64_t k = 0; k < S->ncol; k++)
        S->g[S->col[k]] = S->keep_g[k];
    for (int64_t k = 0; k < S->nrow; k++)
        S->w[S->row[k]] = S->keep_w[k];
}

static bool take_sides(mirsep *S, mirsides how, bool simple, bool *any)
{
    const int64_t n = S->ncol;
    *any = false;
    S->work += n;
    for (int64_t k = 0; k < n; k++) {
        const int64_t j = S->col[k];
        if (S->V->integer[j] || S->g[j] == 0.0)
            continue;
        *any = true;
        const double lo = jm_mir_side(S->V, j, false);
        const double hi = jm_mir_side(S->V, j, true);
        double low = isfinite(lo) ? fabs(S->x[j] - lo) : INFINITY;
        double up = isfinite(hi) ? fabs(hi - S->x[j]) : INFINITY;
        const bool by_low = !simple && S->vlb_at[j] <= low;
        const bool by_up = !simple && S->vub_at[j] <= up;
        low = by_low ? S->vlb_at[j] : low;
        up = by_up ? S->vub_at[j] : up;
        if (!isfinite(low) && !isfinite(up))
            return false;
        bool high = up < low;
        if (isfinite(low) && isfinite(up) && how != SIDES_NEAREST)
            high = (S->g[j] > 0.0) != (how == SIDES_UP);
        S->high[j] = high;
        const int64_t r = high ? (by_up ? S->vub[j] : -1)
                               : (by_low ? S->vlb[j] : -1);
        if (r >= 0 && !eliminate(S, r, j))
            return false;
    }
    return true;
}

static double frac(double v)
{
    return v - floor(v);
}

static double rounded(double h, bool whole, double f0)
{
    if (!whole)
        return h >= 0.0 ? h * (1.0 - f0) : -h * f0;
    const double f = frac(h);
    return f <= f0 ? f * (1.0 - f0) : (1.0 - f) * f0;
}

static double worth(const mirsep *S, double d)
{
    const double f0 = frac(S->beta / d);
    if (!(fmin(f0, 1.0 - f0) >= MIR_AWAY))
        return -1.0;
    double viol = f0 * (1.0 - f0), norm = 0.0;
    for (int64_t k = 0; k < S->nterm; k++) {
        const mirterm *const t = &S->term[k];
        const double q = rounded(t->h / d, t->whole, f0);
        viol -= q * t->t;
        norm += t->v < S->nc ? q * q : q * q * S->rnorm[t->v - S->nc];
    }
    return norm > 0.0 ? viol / sqrt(norm) : viol > 0.0 ? DBL_MAX : -1.0;
}

static bool read_terms(mirsep *S, double *most)
{
    const jm_mir_view *const V = S->V;
    S->nterm = 0;
    S->beta = 0.0;
    *most = 0.0;
    for (int64_t k = 0; k < S->ncol; k++)
        *most = fmax(*most, fabs(S->g[S->col[k]]));
    for (int64_t k = 0; k < S->ncol + S->nrow; k++) {
        const int64_t v = k < S->ncol ? S->col[k] : S->nc + S->row[k - S->ncol];
        const double g = v < S->nc ? S->g[v] : -S->w[v - S->nc];
        if (v < S->nc && fabs(g) <= 1e-12 * *most) {
            S->g[v] = 0.0;
            continue;
        }
        if (g == 0.0)
            continue;
        if (v >= S->nc || V->integer[v])
            S->high[v] = jm_mir_nearer_high(V, v);
        const double b = jm_mir_side(V, v, S->high[v]);
        if (!isfinite(b))
            return false;
        S->beta -= g * b;
        const double at = v < S->nc ? S->x[v] : S->act[v - S->nc];
        const double t = S->high[v] ? apart(b, at) : apart(at, b);
        const bool whole = jm_mir_whole(V, v);
        if (t <= MIR_NEAR || jm_mir_fixed(V, v))
            continue;
        const double other = jm_mir_side(V, v, !S->high[v]);
        S->term[S->nterm++] = (mirterm){
            .v = v, .h = S->high[v] ? -g : g, .t = t, .whole = whole,
            .inside = whole && (!isfinite(other) || fabs(other - at) > MIR_NEAR) };
    }
    S->work += S->ncol + S->nrow;
    return isfinite(S->beta);
}

static bool flip_one(mirsep *S, mirterm *t)
{
    const bool high = S->high[t->v];
    const double a = jm_mir_side(S->V, t->v, high);
    const double b = jm_mir_side(S->V, t->v, !high);
    if (!isfinite(b))
        return false;
    S->beta += t->h * (high ? b - a : a - b);
    t->h = -t->h;
    t->t = fabs(b - a) - t->t;
    S->high[t->v] = !high;
    return true;
}

static double lean(mirsep *S, double d, int way)
{
    const jaos_model *const lp = S->lp;
    const double f0 = frac(S->beta / d);
    double rhs = f0 * (1.0 - f0), act = 0.0, norm = 0.0, most = 0.0;
    for (int64_t k = 0; k < S->ncol + S->nrow; k++) {
        const int64_t v = k < S->ncol ? S->col[k] : S->nc + S->row[k - S->ncol];
        const double g = v < S->nc ? S->g[v] : -S->w[v - S->nc];
        const bool fixed = jm_mir_fixed(S->V, v);
        if (g == 0.0 || (fixed && v < S->nc))
            continue;
        if (fixed && way == 0)
            continue;
        if (fixed)
            S->high[v] = (g < 0.0) == (way > 0);
        const bool high = S->high[v];
        double q = rounded((high ? -g : g) / d, jm_mir_whole(S->V, v), f0);
        q = high ? -q : q;
        rhs += q * jm_mir_side(S->V, v, high);
        if (v < S->nc) {
            S->pi[v] += q;
            continue;
        }
        const int64_t i = v - S->nc;
        for (int64_t p = lp->ar_start[i]; p < lp->ar_start[i + 1]; p++)
            S->pi[lp->ar_index[p]] += q * lp->ar_value[p];
        S->work += lp->ar_start[i + 1] - lp->ar_start[i];
    }
    for (int64_t k = 0; k < S->ncol; k++)
        most = fmax(most, fabs(S->pi[S->col[k]]));
    for (int64_t k = 0; k < S->ncol; k++) {
        double *const p = &S->pi[S->col[k]];
        *p = fabs(*p) > 1e-12 * most ? *p : 0.0;
        act += *p * S->x[S->col[k]];
        norm += *p * *p;
    }
    S->work += S->ncol + S->nrow;
    S->norm = sqrt(norm);
    S->most = most;
    return norm > 0.0 ? (rhs - act) / S->norm : -1.0;
}

static void unlean(mirsep *S)
{
    for (int64_t k = 0; k < S->ncol; k++)
        S->pi[S->col[k]] = 0.0;
}

static bool push_cut(mirsep *S, jm_mir_list *L, double d, int64_t over,
                     int halves)
{
    const int64_t n0 = S->ncol;
    double depth = -1.0;
    int way = 0;
    for (int k = -1; k <= 1; k += 2) {
        const double e = lean(S, d, k);
        unlean(S);
        if (e > depth) {
            depth = e;
            way = k;
        }
    }
    depth = lean(S, d, way);
    bool ok = true;
    if (depth > MIR_DEPTH && depth * S->norm > MIR_SHARE * S->most &&
        isfinite(depth)) {
        jm_mir_cut cut = { .depth = depth, .row = S->row[0], .step = L->nstep,
                           .flip = L->nflip, .term = L->nterm, .over = over,
                           .halves = halves, .lean = way };
        ok = JM_GROW(L->cut, L->cut_cap, L->n + 1) &&
             JM_GROW(L->step, L->step_cap, L->nstep + S->nstep) &&
             JM_GROW(L->flip, L->flip_cap, L->nflip + S->ncol + S->nrow) &&
             JM_GROW(L->index, L->index_cap, L->nterm + n0) &&
             JM_GROW(L->value, L->value_cap, L->nterm + n0);
        for (int64_t k = 0; ok && k < S->nstep; k++)
            L->step[L->nstep++] = S->step[k];
        for (int64_t k = 0; ok && k < S->ncol + S->nrow; k++) {
            const int64_t v = k < S->ncol ? S->col[k]
                                          : S->nc + S->row[k - S->ncol];
            const double g = v < S->nc ? S->g[v] : S->w[v - S->nc];
            if (g != 0.0 && !jm_mir_fixed(S->V, v) &&
                S->high[v] != jm_mir_nearer_high(S->V, v))
                L->flip[L->nflip++] = v;
        }
        for (int64_t k = 0; ok && k < n0; k++) {
            const double p = S->pi[S->col[k]];
            if (p != 0.0) {
                L->index[L->nterm] = S->col[k];
                L->value[L->nterm++] = p / S->norm;
            }
        }
        cut.nstep = L->nstep - cut.step;
        cut.nflip = L->nflip - cut.flip;
        cut.nterm = L->nterm - cut.term;
        if (ok)
            L->cut[L->n++] = cut;
    }
    unlean(S);
    return ok;
}

static bool try_here(mirsep *S, jm_mir_list *L)
{
    double most = 0.0;
    if (!read_terms(S, &most))
        return true;
    double size[MIR_DIVISORS];
    int64_t over[MIR_DIVISORS];
    int nd = 0;
    for (int64_t k = 0; k < S->nterm && nd < MIR_DIVISORS; k++) {
        const mirterm *const t = &S->term[k];
        if (!t->inside || t->v >= S->nc)
            continue;
        const double d = fabs(t->h);
        bool seen = false;
        for (int q = 0; q < nd && !seen; q++)
            seen = fabs(size[q] - d) <= 1e-12 * d;
        if (!seen) {
            size[nd] = d;
            over[nd++] = t->v;
        }
    }
    double best = 0.0, by = 0.0;
    int64_t who = -1;
    int halves = 1;
    S->work += nd * S->nterm;
    for (int q = 0; q < nd; q++) {
        const double e = worth(S, size[q]);
        if (e > best) {
            best = e;
            by = size[q];
            who = over[q];
        }
    }
    if (who < 0)
        return true;
    S->work += 3 * S->nterm;
    const double whole = by;
    for (int q = 2; q <= 8; q *= 2) {
        const double e = worth(S, whole / q);
        if (e > best) {
            best = e;
            by = whole / q;
            halves = q;
        }
    }
    for (int64_t k = 0; k < S->nterm; k++) {
        mirterm *const t = &S->term[k];
        const double was = S->beta, far = t->t;
        if (!t->inside || !flip_one(S, t))
            continue;
        const double e = worth(S, by);
        S->work += S->nterm;
        if (e > best + MIR_GAIN) {
            best = e;
        } else {
            (void)flip_one(S, t);
            S->beta = was;
            t->t = far;
        }
    }
    return push_cut(S, L, by, who, halves);
}

static bool try_sides(mirsep *S, jm_mir_list *L, bool simple)
{
    const int64_t steps = S->nstep;
    const int64_t r = S->row[0];
    const double lo = S->lp->row_lower[r], hi = S->lp->row_upper[r];
    bool ok = true;
    keep_state(S);
    for (int how = 0; ok && how < SIDES_COUNT; how++) {
        if ((how == SIDES_UP && !isfinite(hi)) ||
            (how == SIDES_DOWN && !isfinite(lo)))
            continue;
        bool any = false;
        if (take_sides(S, (mirsides)how, simple, &any))
            ok = try_here(S, L);
        back_state(S);
        S->nstep = steps;
        if (!any)
            break;
    }
    return ok;
}

static bool next_row(mirsep *S, bool simple, int64_t *row, int64_t *col)
{
    const jaos_model *const lp = S->lp;
    const double *const dist = S->dist[simple];
    int64_t pick = -1;
    S->work += S->ncol;
    for (int64_t k = 0; k < S->ncol; k++) {
        const int64_t j = S->col[k];
        if (S->g[j] == 0.0 || dist[j] == 0.0)
            continue;
        const double a = fabs(S->g[j]), b = pick >= 0 ? fabs(S->g[pick]) : 0.0;
        if (pick < 0 || a > b || (a == b && j < pick))
            pick = j;
    }
    if (pick < 0)
        return false;
    *col = pick;
    *row = -1;
    int64_t fewest = 0;
    double least = 0.0;
    for (int64_t k = lp->a_start[pick]; k < lp->a_start[pick + 1]; k++) {
        const int64_t r = lp->a_index[k];
        const double a = lp->a_value[k];
        if (S->used[r] || a == 0.0)
            continue;
        const double by = -S->g[pick] / a;
        if (!isfinite(by) || fabs(by) > MIR_LAMBDA || fabs(by) < 1.0 / MIR_LAMBDA)
            continue;
        const double room = fmin(fabs(S->act[r] - lp->row_lower[r]),
                                 fabs(lp->row_upper[r] - S->act[r]));
        int64_t open = 0;
        double mass = fabs(by) * room;
        S->work += lp->ar_start[r + 1] - lp->ar_start[r];
        for (int64_t q = lp->ar_start[r]; q < lp->ar_start[r + 1]; q++) {
            const int64_t j = lp->ar_index[q];
            if (dist[j] == 0.0)
                continue;
            const double was = S->g[j];
            const double now = j == pick ? 0.0 : was + by * lp->ar_value[q];
            if (isinf(dist[j]))
                open += (now != 0.0) - (was != 0.0);
            else
                mass += (fabs(now) - fabs(was)) * dist[j];
        }
        if (*row >= 0 && (open > fewest || (open == fewest && !(mass < least))))
            continue;
        *row = r;
        fewest = open;
        least = mass;
    }
    return *row >= 0;
}

static bool from_row(mirsep *S, jm_mir_list *L, int64_t i, bool simple)
{
    S->nstep = 0;
    clear(S);
    add_row(S, i, 1.0);
    S->used[i] = true;
    S->used_row[0] = i;
    S->nused = 1;
    bool ok = true, mixed = false;
    for (int64_t k = 0; k < S->ncol && !mixed; k++)
        mixed = !S->V->integer[S->col[k]];
    if (!simple || mixed)
        ok = try_sides(S, L, simple);
    const int path = S->V->local ? 0 : MIR_PATH;
    for (int s = 0; ok && s < path; s++) {
        int64_t r = -1, j = -1;
        if (!next_row(S, simple, &r, &j) || !eliminate(S, r, j))
            break;
        S->used[r] = true;
        S->used_row[S->nused++] = r;
        ok = try_sides(S, L, simple);
    }
    for (int64_t k = 0; k < S->nused; k++)
        S->used[S->used_row[k]] = false;
    return ok;
}

static void sep_free(mirsep *S)
{
    void *const all[] = {S->g, S->w, S->pi, S->keep_g, S->keep_w, S->on, S->ron,
                         S->high, S->col, S->row, S->vub, S->vlb,
                         S->vub_at, S->vlb_at, S->dist[0], S->dist[1], S->rnorm,
                         S->used, S->used_row, S->term, S->step};
    for (size_t k = 0; k < sizeof all / sizeof *all; k++)
        free(all[k]);
}

bool jm_mir_separate(const jm_mir_view *V, jm_mir_list *L, int64_t *work)
{
    const jaos_model *const lp = V->lp;
    const int64_t nc = lp->num_col, nr = lp->num_row;
    const int64_t c1 = nc + 1, r1 = nr + 1, v1 = nc + nr + 1;
    mirsep S = { .V = V, .lp = lp, .nc = nc, .nr = nr, .x = lp->sol_col,
                 .act = lp->sol_row };
    S.g = jm_calloc_array(c1, sizeof *S.g);
    S.w = jm_calloc_array(r1, sizeof *S.w);
    S.pi = jm_calloc_array(c1, sizeof *S.pi);
    S.keep_g = jm_alloc_array(c1, sizeof *S.keep_g);
    S.keep_w = jm_alloc_array(r1, sizeof *S.keep_w);
    S.on = jm_calloc_array(c1, sizeof *S.on);
    S.ron = jm_calloc_array(r1, sizeof *S.ron);
    S.high = jm_calloc_array(v1, sizeof *S.high);
    S.col = jm_alloc_array(c1, sizeof *S.col);
    S.row = jm_alloc_array(r1, sizeof *S.row);
    S.vub = jm_alloc_array(c1, sizeof *S.vub);
    S.vlb = jm_alloc_array(c1, sizeof *S.vlb);
    S.vub_at = jm_alloc_array(c1, sizeof *S.vub_at);
    S.vlb_at = jm_alloc_array(c1, sizeof *S.vlb_at);
    S.dist[0] = jm_alloc_array(c1, sizeof *S.dist[0]);
    S.dist[1] = jm_alloc_array(c1, sizeof *S.dist[1]);
    S.rnorm = jm_alloc_array(r1, sizeof *S.rnorm);
    S.used = jm_calloc_array(r1, sizeof *S.used);
    S.used_row = jm_alloc_array(MIR_PATH + 2, sizeof *S.used_row);
    S.term = jm_alloc_array(v1, sizeof *S.term);
    bool ok = S.g && S.w && S.pi && S.keep_g && S.keep_w && S.on && S.ron &&
              S.high && S.col && S.row && S.vub && S.vlb && S.vub_at &&
              S.vlb_at && S.dist[0] && S.dist[1] && S.rnorm && S.used &&
              S.used_row && S.term;
    if (ok) {
        variable_bounds(&S);
        distances(&S);
    }
    const int64_t size = lp->num_nz + nc + nr;
    const int64_t most = size < MIR_WORK_MOST / MIR_WORK ? MIR_WORK * size
                                                         : MIR_WORK_MOST;
    bool mixed = false;
    for (int64_t j = 0; ok && j < nc && !mixed; j++)
        mixed = !V->integer[j];
    for (int64_t i = 0; ok && i < nr && S.work < most; i++) {
        ok = from_row(&S, L, i, false);
        if (ok && mixed && !V->local)
            ok = from_row(&S, L, i, true);
    }
    *work += S.work;
    sep_free(&S);
    return ok;
}

bool jm_hull_next(const double *lo, const double *hi, int n, double *v)
{
    int t = 0;
    while (t < n && v[t] >= hi[t]) {
        v[t] = lo[t];
        t++;
    }
    if (t < n)
        v[t] += 1.0;
    return t < n;
}

static bool hull_box(const jm_mir_view *V, int64_t i, jm_hull_cut *cut,
                     int64_t *box)
{
    const jaos_model *const lp = V->lp;
    const int64_t p = lp->ar_start[i], n = lp->ar_start[i + 1] - p;
    bool split = false, unit = true;
    *box = 1;
    if (n < 2 || n > JM_HULL_COLS)
        return false;
    cut->n = (int)n;
    for (int t = 0; t < cut->n; t++) {
        const int64_t j = lp->ar_index[p + t];
        const double x = lp->sol_col[j];
        cut->col[t] = j;
        cut->a[t] = lp->ar_value[p + t];
        cut->lo[t] = jm_mir_side(V, j, false);
        cut->hi[t] = jm_mir_side(V, j, true);
        const double width = cut->hi[t] - cut->lo[t] + 1.0;
        if (!V->integer[j] || !isfinite(width) || !(width >= 1.0) ||
            !(width * (double)*box <= (double)HULL_POINTS))
            return false;
        *box *= (int64_t)width;
        split = split || fmin(x - floor(x), ceil(x) - x) > HULL_NEAR;
        unit = unit && fabs(cut->a[t]) == fabs(cut->a[0]);
    }
    const double by = fabs(cut->a[0]);
    const double lo = lp->row_lower[i] / by, hi = lp->row_upper[i] / by;
    return split && !(unit && (isinf(lo) || lo == floor(lo)) &&
                      (isinf(hi) || hi == floor(hi)));
}

static bool hull_whole(const double *pi, jm_hull_cut *cut)
{
    for (int d = 1; d <= HULL_PARTS; d++) {
        bool fit = true;
        for (int t = 0; fit && t < cut->n; t++) {
            cut->q[t] = -floor(pi[t] * d + 0.5);
            fit = fabs(cut->q[t] + pi[t] * d) < HULL_NEAR * d;
        }
        if (fit)
            return true;
    }
    for (int t = 0; t < cut->n; t++)
        cut->q[t] = -floor(pi[t] * (double)HULL_POINTS + 0.5);
    return true;
}

bool jm_hull_separate(const jm_mir_view *V, int64_t i, jm_hull_cut *cut,
                      int64_t *work)
{
    const jaos_model *const lp = V->lp;
    int64_t box = 0, np = 0, nz = 0;
    if (!hull_box(V, i, cut, &box)) {
        cut->n = 0;
        return true;
    }
    const int n = cut->n;
    const int64_t cols = n + 1, most = cols * box;
    double *const pts = jm_alloc_array(box * n + 1, sizeof *pts);
    int64_t *const start = jm_alloc_array(cols + 1, sizeof *start);
    int64_t *const index = jm_alloc_array(most + 1, sizeof *index);
    double *const value = jm_alloc_array(most + 1, sizeof *value);
    double *const lo = jm_alloc_array(box + 1, sizeof *lo);
    double *const hi = jm_alloc_array(box + 1, sizeof *hi);
    jaos_model *s = nullptr;
    bool ok = pts && start && index && value && lo && hi &&
              jaos_model_new(&s) == JAOS_OK;
    double v[JM_HULL_COLS], pi[JM_HULL_COLS + 1];
    double cost[JM_HULL_COLS + 1], clo[JM_HULL_COLS + 1], chi[JM_HULL_COLS + 1];
    const double rl = lp->row_lower[i], ru = lp->row_upper[i];
    const double near = HULL_NEAR * (1.0 + (isfinite(rl) ? fabs(rl) : 0.0) +
                                     (isfinite(ru) ? fabs(ru) : 0.0));
    memcpy(v, cut->lo, sizeof v);
    for (bool more = ok; more; more = jm_hull_next(cut->lo, cut->hi, n, v)) {
        double act = 0.0;
        for (int t = 0; t < n; t++)
            act += cut->a[t] * v[t];
        if (act < rl - near || act > ru + near)
            continue;
        memcpy(&pts[np * n], v, (size_t)n * sizeof *pts);
        lo[np] = -INFINITY;
        hi[np++] = 0.0;
    }
    *work += box * n;
    for (int64_t t = 0; ok && t < cols; t++) {
        start[t] = nz;
        cost[t] = t < n ? lp->sol_col[cut->col[t]] : -1.0;
        clo[t] = t < n ? -1.0 : -INFINITY;
        chi[t] = t < n ? 1.0 : INFINITY;
        for (int64_t k = 0; k < np; k++) {
            const double e = t < n ? pts[k * n + t] : -1.0;
            if (e == 0.0)
                continue;
            index[nz] = k;
            value[nz++] = e;
        }
    }
    if (ok)
        start[cols] = nz;
    bool got = ok && np > 0 &&
               jaos_load_lp(s, cols, np, JAOS_MAXIMIZE, 0.0, cost, clo, chi, lo,
                            hi, nz, start, index, value) == JAOS_OK &&
               jaos_solve(s) == JAOS_OK &&
               jaos_status_of(s) == JAOS_SOLVE_OPTIMAL &&
               jaos_solution(s, pi, nullptr, nullptr, nullptr) == JAOS_OK;
    if (s != nullptr)
        *work += jaos_work_units(s);
    got = got && hull_whole(pi, cut);
    cut->n = got ? n : 0;
    jaos_model_free(s);
    free(pts);
    free(start);
    free(index);
    free(value);
    free(lo);
    free(hi);
    return ok;
}
