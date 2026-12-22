/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos_internal.h"

#include <math.h>

#if defined(__x86_64__) && defined(__GNUC__) && !defined(_WIN32)
#define VEC_WIDE
#include <immintrin.h>
#define WIDE __attribute__((target("avx2")))
#endif

static_assert(sizeof(jm_var_status) == sizeof(int32_t));
static_assert(sizeof(int64_t) == sizeof(long long));

bool jm_vec_wide(void)
{
#ifdef VEC_WIDE
    return __builtin_cpu_supports("avx2");
#else
    return false;
#endif
}

int64_t jm_vec_admit_plain(const jm_vec_vars *x, const double *alpha,
                           double least, bool below, const jm_vec_cands *out)
{
    int64_t *const cand = out->cand;
    int64_t m = 0, n = 0;
    for (int64_t v = 0; v < x->n; v++) {
        cand[m] = v;
        m += !(fabs(alpha[v]) < least) & (x->status[v] != JM_BASIC);
    }
    for (int64_t t = 0; t < m; t++) {
        const int64_t v = cand[t];
        const double a = alpha[v], toward = below ? -a : a;
        const bool lower = x->status[v] == JM_AT_LOWER;
        const bool upper = x->status[v] == JM_AT_UPPER;
        const double dist = lower ? x->d[v] : upper ? -x->d[v] : 0.0;
        cand[n] = v;
        out->num[n] = dist > 0.0 ? dist : 0.0;
        out->den[n] = fabs(a);
        out->range[n] = x->up[v] - x->lo[v];
        n += (lower ? toward > 0.0 : upper ? toward < 0.0 : true) &
             (x->lo[v] != x->up[v]);
    }
    return n;
}

static inline void shift_one(const jm_vec_vars *x, int64_t v)
{
    const double before = x->cost[v];
    x->cost[v] += -x->d[v];
    x->shift[v] += x->cost[v] - before;
    x->d[v] = 0.0;
}

static inline bool off_one(const jm_vec_vars *x, int64_t v)
{
    const jm_var_status at = x->status[v];
    const double d = x->d[v];
    return (((at == JM_AT_LOWER) & (d < 0.0)) |
            ((at == JM_AT_UPPER) & (d > 0.0)) |
            ((at == JM_FREE) & (d != 0.0))) && x->lo[v] != x->up[v];
}

void jm_vec_duals_plain(const jm_vec_vars *x, const double *alpha, double step,
                        bool shift)
{
    double *restrict const d = x->d;
    for (int64_t v = 0; v < x->n; v++)
        d[v] -= step * alpha[v];
    for (int64_t v = 0; shift && v < x->n; v++)
        if (off_one(x, v))
            shift_one(x, v);
}

double jm_vec_window_plain(int64_t n, const double *num, const double *den,
                           double tol)
{
    double window = HUGE_VAL;
    for (int64_t k = 0; k < n; k++) {
        const double t = (num[k] + tol) / den[k];
        window = t < window ? t : window;
    }
    return window;
}

int64_t jm_vec_widest_plain(int64_t n, const double *num, const double *den,
                            double window)
{
    int64_t best = 0;
    double most = 0.0;
    for (int64_t k = 0; k < n; k++)
        if (num[k] / den[k] <= window && den[k] > most) {
            most = den[k];
            best = k;
        }
    return best;
}

void jm_vec_ratios_plain(int64_t n, const double *num, const double *den,
                         double *ratio)
{
    for (int64_t k = 0; k < n; k++)
        ratio[k] = num[k] / den[k];
}

int64_t jm_vec_least_plain(int64_t n, const double *ratio)
{
    int64_t at = -1;
    double least = HUGE_VAL;
    for (int64_t k = 0; k < n; k++)
        if (ratio[k] < least) {
            least = ratio[k];
            at = k;
        }
    return at;
}

void jm_vec_violations_plain(int64_t n, const double *lo, const double *up,
                             const double *x, double tol, double *viol,
                             uint64_t *bits)
{
    for (int64_t i = 0; i < n; i++) {
        const double under = lo[i] - x[i], over = x[i] - up[i];
        const double below = isfinite(lo[i]) ? under : 0.0;
        const double above = isfinite(up[i]) ? over : 0.0;
        viol[i] = below >= above ? below : above;
    }
    for (int64_t at = 0; at < n; at += 64) {
        const int64_t m = n - at < 64 ? n - at : 64;
        uint64_t word = 0;
        for (int64_t k = 0; k < m; k++)
            word |= (uint64_t)!(viol[at + k] <= tol) << k;
        bits[at >> 6] = word;
    }
}

void jm_vec_weights_plain(int64_t n, double *w, const double *alpha,
                          const double *tau, double pivot, double wr,
                          double least)
{
    for (int64_t i = 0; i < n; i++) {
        if (alpha[i] == 0.0)
            continue;
        const double k = alpha[i] / pivot;
        const double t = w[i] - 2.0 * k * tau[i] + k * k * wr;
        w[i] = t > least ? t : least;
    }
}

void jm_vec_raise_plain(int64_t n, double *w, const double *col, double inv,
                        double ref)
{
    for (int64_t i = 0; i < n; i++) {
        const double ratio = col[i] * inv;
        const double t = ratio * ratio * ref;
        w[i] = t > w[i] ? t : w[i];
    }
}

double jm_vec_squares_plain(int64_t n, const double *x, const uint64_t *in,
                            double sum)
{
    for (int64_t k = 0; k < n; k++)
        if (x[k] != 0.0 && (in[k >> 6] >> (k & 63) & 1) != 0)
            sum += x[k] * x[k];
    return sum;
}

void jm_vec_four_plain(int64_t n, int64_t k, const double *const *col,
                       const double *by, double *out)
{
    int64_t r = 0;
    for (; r + 4 <= n; r += 4) {
        double t[4][4] = {};
        for (int64_t i = 0; i < k; i++)
            for (int c = 0; c < 4; c++)
                for (int l = 0; l < 4; l++)
                    t[c][l] += col[i][r + l] * by[4 * i + c];
        for (int c = 0; c < 4; c++)
            for (int l = 0; l < 4; l++)
                out[c * n + r + l] = t[c][l];
    }
    for (; r < n; r++)
        for (int c = 0; c < 4; c++) {
            double t = 0.0;
            for (int64_t i = 0; i < k; i++)
                t += col[i][r] * by[4 * i + c];
            out[c * n + r] = t;
        }
}

void jm_vec_sum_plain(int64_t n, int64_t k, const double *const *col,
                      const double *by, double *out)
{
    for (int64_t r = 0; r < n; r++)
        out[r] = 0.0;
    for (int64_t i = 0; i < k; i++) {
        const double *const a = col[i];
        const double u = by[i];
        for (int64_t r = 0; r < n; r++)
            out[r] += a[r] * u;
    }
}

void jm_vec_dots_plain(int64_t n, int64_t k, const double *const *col,
                       const double *x, double *out)
{
    for (int64_t i = 0; i < k; i++) {
        const double *const a = col[i];
        double s[4] = {}, rest = 0.0;
        int64_t r = 0;
        for (; r + 4 <= n; r += 4)
            for (int l = 0; l < 4; l++)
                s[l] += a[r + l] * x[r + l];
        for (; r < n; r++)
            rest += a[r] * x[r];
        out[i] = ((s[0] + s[1]) + (s[2] + s[3])) + rest;
    }
}

#ifdef VEC_WIDE

static const int32_t VEC_PACK[16][8] = {
    {0, 1, 2, 3, 4, 5, 6, 7}, {0, 1, 2, 3, 4, 5, 6, 7},
    {2, 3, 0, 1, 4, 5, 6, 7}, {0, 1, 2, 3, 4, 5, 6, 7},
    {4, 5, 0, 1, 2, 3, 6, 7}, {0, 1, 4, 5, 2, 3, 6, 7},
    {2, 3, 4, 5, 0, 1, 6, 7}, {0, 1, 2, 3, 4, 5, 6, 7},
    {6, 7, 0, 1, 2, 3, 4, 5}, {0, 1, 6, 7, 2, 3, 4, 5},
    {2, 3, 6, 7, 0, 1, 4, 5}, {0, 1, 2, 3, 6, 7, 4, 5},
    {4, 5, 6, 7, 0, 1, 2, 3}, {0, 1, 4, 5, 6, 7, 2, 3},
    {2, 3, 4, 5, 6, 7, 0, 1}, {0, 1, 2, 3, 4, 5, 6, 7},
};

WIDE static inline void pack_store(double *to, __m256d v, __m256i order)
{
    _mm256_storeu_pd(to, _mm256_castsi256_pd(_mm256_permutevar8x32_epi32(
        _mm256_castpd_si256(v), order)));
}

WIDE static inline __m256d is_status(__m256i at, jm_var_status st)
{
    return _mm256_castsi256_pd(
        _mm256_cmpeq_epi64(at, _mm256_set1_epi64x((int64_t)st)));
}

WIDE static inline __m256i load_status(const jm_var_status *at)
{
    return _mm256_cvtepi32_epi64(_mm_loadu_si128((const __m128i *)(const void *)at));
}

WIDE int64_t jm_vec_admit_wide(const jm_vec_vars *x, const double *alpha,
                               double least, bool below,
                               const jm_vec_cands *out)
{
    const __m256d zero = _mm256_setzero_pd(), minus = _mm256_set1_pd(-0.0);
    const __m256d turn = below ? minus : zero;
    const __m256d small = _mm256_set1_pd(least);
    int64_t n = 0, v = 0;
    for (; v + 4 <= x->n; v += 4) {
        const __m256d a = _mm256_loadu_pd(alpha + v);
        const __m256d size = _mm256_andnot_pd(minus, a);
        const __m256d big = _mm256_cmp_pd(size, small, _CMP_NLT_UQ);
        if (_mm256_movemask_pd(big) == 0)
            continue;
        const __m256i at = load_status(x->status + v);
        const __m256d basic = is_status(at, JM_BASIC);
        const __m256d lower = is_status(at, JM_AT_LOWER);
        const __m256d upper = is_status(at, JM_AT_UPPER);
        const __m256d toward = _mm256_xor_pd(a, turn);
        const __m256d lo = _mm256_loadu_pd(x->lo + v);
        const __m256d up = _mm256_loadu_pd(x->up + v);
        const __m256d wrong = _mm256_or_pd(
            _mm256_and_pd(lower, _mm256_cmp_pd(toward, zero, _CMP_NGT_UQ)),
            _mm256_and_pd(upper, _mm256_cmp_pd(toward, zero, _CMP_NLT_UQ)));
        const __m256d keep = _mm256_andnot_pd(
            _mm256_or_pd(basic, wrong),
            _mm256_and_pd(big, _mm256_cmp_pd(lo, up, _CMP_NEQ_UQ)));
        const int mask = _mm256_movemask_pd(keep);
        if (mask == 0)
            continue;
        const __m256d d = _mm256_loadu_pd(x->d + v);
        const __m256d dist = _mm256_or_pd(
            _mm256_and_pd(lower, d),
            _mm256_and_pd(upper, _mm256_xor_pd(d, minus)));
        const __m256d num = _mm256_and_pd(
            _mm256_cmp_pd(dist, zero, _CMP_GT_OQ), dist);
        const __m256i order = _mm256_loadu_si256(
            (const __m256i *)(const void *)VEC_PACK[mask]);
        const __m256i who = _mm256_add_epi64(_mm256_set1_epi64x(v),
                                             _mm256_setr_epi64x(0, 1, 2, 3));
        _mm256_storeu_si256((__m256i *)(void *)(out->cand + n),
                            _mm256_permutevar8x32_epi32(who, order));
        pack_store(out->num + n, num, order);
        pack_store(out->den + n, size, order);
        pack_store(out->range + n, _mm256_sub_pd(up, lo), order);
        n += __builtin_popcount((unsigned)mask);
    }
    if (v < x->n) {
        jm_vec_vars rest = *x;
        rest.n = x->n - v;
        rest.status += v;
        rest.lo += v;
        rest.up += v;
        rest.d += v;
        const jm_vec_cands end = {out->cand + n, out->num + n, out->den + n,
                                  out->range + n};
        const int64_t k = jm_vec_admit_plain(&rest, alpha + v, least, below,
                                             &end);
        for (int64_t t = 0; t < k; t++)
            end.cand[t] += v;
        n += k;
    }
    return n;
}

WIDE void jm_vec_duals_wide(const jm_vec_vars *x, const double *alpha,
                            double step, bool shift)
{
    const __m256d zero = _mm256_setzero_pd(), by = _mm256_set1_pd(step);
    int64_t v = 0;
    for (; v + 4 <= x->n; v += 4) {
        const __m256d d = _mm256_sub_pd(
            _mm256_loadu_pd(x->d + v),
            _mm256_mul_pd(by, _mm256_loadu_pd(alpha + v)));
        _mm256_storeu_pd(x->d + v, d);
        if (!shift)
            continue;
        const __m256i at = load_status(x->status + v);
        const __m256d off = _mm256_or_pd(
            _mm256_or_pd(
                _mm256_and_pd(is_status(at, JM_AT_LOWER),
                              _mm256_cmp_pd(d, zero, _CMP_LT_OQ)),
                _mm256_and_pd(is_status(at, JM_AT_UPPER),
                              _mm256_cmp_pd(d, zero, _CMP_GT_OQ))),
            _mm256_and_pd(is_status(at, JM_FREE),
                          _mm256_cmp_pd(d, zero, _CMP_NEQ_UQ)));
        for (int m = _mm256_movemask_pd(off); m != 0; m &= m - 1) {
            const int64_t k = v + __builtin_ctz((unsigned)m);
            if (x->lo[k] != x->up[k])
                shift_one(x, k);
        }
    }
    for (; v < x->n; v++) {
        x->d[v] -= step * alpha[v];
        if (shift && off_one(x, v))
            shift_one(x, v);
    }
}

WIDE double jm_vec_window_wide(int64_t n, const double *num, const double *den,
                               double tol)
{
    __m256d low = _mm256_set1_pd(HUGE_VAL);
    const __m256d add = _mm256_set1_pd(tol);
    int64_t k = 0;
    for (; k + 4 <= n; k += 4)
        low = _mm256_min_pd(_mm256_div_pd(
            _mm256_add_pd(_mm256_loadu_pd(num + k), add),
            _mm256_loadu_pd(den + k)), low);
    double part[4];
    _mm256_storeu_pd(part, low);
    double window = jm_vec_window_plain(n - k, num + k, den + k, tol);
    for (int t = 0; t < 4; t++)
        window = part[t] < window ? part[t] : window;
    return window;
}

WIDE int64_t jm_vec_widest_wide(int64_t n, const double *num, const double *den,
                                double window)
{
    __m256d most = _mm256_setzero_pd();
    __m256i best = _mm256_setzero_si256(), at = _mm256_setr_epi64x(0, 1, 2, 3);
    const __m256d cap = _mm256_set1_pd(window);
    const __m256i four = _mm256_set1_epi64x(4);
    int64_t k = 0;
    for (; k + 4 <= n; k += 4) {
        const __m256d b = _mm256_loadu_pd(den + k);
        const __m256d in = _mm256_cmp_pd(
            _mm256_div_pd(_mm256_loadu_pd(num + k), b), cap, _CMP_LE_OQ);
        const __m256d up = _mm256_and_pd(in,
                                         _mm256_cmp_pd(b, most, _CMP_GT_OQ));
        most = _mm256_blendv_pd(most, b, up);
        best = _mm256_blendv_epi8(best, at, _mm256_castpd_si256(up));
        at = _mm256_add_epi64(at, four);
    }
    double size[4];
    int64_t who[4];
    _mm256_storeu_pd(size, most);
    _mm256_storeu_si256((__m256i *)(void *)who, best);
    int64_t pick = 0;
    double top = 0.0;
    for (int t = 0; t < 4; t++)
        if (size[t] > top || (size[t] == top && top > 0.0 && who[t] < pick)) {
            top = size[t];
            pick = who[t];
        }
    for (; k < n; k++)
        if (num[k] / den[k] <= window && den[k] > top) {
            top = den[k];
            pick = k;
        }
    return pick;
}

WIDE void jm_vec_ratios_wide(int64_t n, const double *num, const double *den,
                             double *ratio)
{
    int64_t k = 0;
    for (; k + 4 <= n; k += 4)
        _mm256_storeu_pd(ratio + k, _mm256_div_pd(_mm256_loadu_pd(num + k),
                                                  _mm256_loadu_pd(den + k)));
    jm_vec_ratios_plain(n - k, num + k, den + k, ratio + k);
}

WIDE int64_t jm_vec_least_wide(int64_t n, const double *ratio)
{
    __m256d low = _mm256_set1_pd(HUGE_VAL);
    int64_t k = 0;
    for (; k + 4 <= n; k += 4)
        low = _mm256_min_pd(_mm256_loadu_pd(ratio + k), low);
    double part[4], least = HUGE_VAL;
    _mm256_storeu_pd(part, low);
    for (int t = 0; t < 4; t++)
        least = part[t] < least ? part[t] : least;
    for (; k < n; k++)
        least = ratio[k] < least ? ratio[k] : least;
    if (!(least < HUGE_VAL))
        return -1;
    const __m256d want = _mm256_set1_pd(least);
    for (k = 0; k + 4 <= n; k += 4) {
        const int m = _mm256_movemask_pd(
            _mm256_cmp_pd(_mm256_loadu_pd(ratio + k), want, _CMP_EQ_OQ));
        if (m != 0)
            return k + __builtin_ctz((unsigned)m);
    }
    while (ratio[k] != least)
        k++;
    return k;
}

WIDE void jm_vec_violations_wide(int64_t n, const double *lo, const double *up,
                                 const double *x, double tol, double *viol,
                                 uint64_t *bits)
{
    const __m256d zero = _mm256_setzero_pd(), minus = _mm256_set1_pd(-0.0);
    const __m256d inf = _mm256_set1_pd(HUGE_VAL), cap = _mm256_set1_pd(tol);
    const int64_t whole = n / 64 * 64;
    for (int64_t at = 0; at < whole; at += 64) {
        uint64_t word = 0;
        for (int64_t k = 0; k < 64; k += 4) {
            const __m256d l = _mm256_loadu_pd(lo + at + k);
            const __m256d u = _mm256_loadu_pd(up + at + k);
            const __m256d y = _mm256_loadu_pd(x + at + k);
            const __m256d below = _mm256_blendv_pd(zero, _mm256_sub_pd(l, y),
                _mm256_cmp_pd(_mm256_andnot_pd(minus, l), inf, _CMP_LT_OQ));
            const __m256d above = _mm256_blendv_pd(zero, _mm256_sub_pd(y, u),
                _mm256_cmp_pd(_mm256_andnot_pd(minus, u), inf, _CMP_LT_OQ));
            const __m256d v = _mm256_blendv_pd(above, below,
                _mm256_cmp_pd(below, above, _CMP_GE_OQ));
            _mm256_storeu_pd(viol + at + k, v);
            word |= (uint64_t)(unsigned)_mm256_movemask_pd(
                        _mm256_cmp_pd(v, cap, _CMP_NLE_UQ)) << k;
        }
        bits[at >> 6] = word;
    }
    if (whole < n)
        jm_vec_violations_plain(n - whole, lo + whole, up + whole, x + whole,
                                tol, viol + whole, bits + (whole >> 6));
}

WIDE void jm_vec_weights_wide(int64_t n, double *w, const double *alpha,
                              const double *tau, double pivot, double wr,
                              double least)
{
    const __m256d zero = _mm256_setzero_pd(), two = _mm256_set1_pd(2.0);
    const __m256d p = _mm256_set1_pd(pivot), r = _mm256_set1_pd(wr);
    const __m256d floor = _mm256_set1_pd(least);
    int64_t i = 0;
    for (; i + 4 <= n; i += 4) {
        const __m256d a = _mm256_loadu_pd(alpha + i);
        const __m256d on = _mm256_cmp_pd(a, zero, _CMP_NEQ_UQ);
        if (_mm256_movemask_pd(on) == 0)
            continue;
        const __m256d k = _mm256_div_pd(a, p), old = _mm256_loadu_pd(w + i);
        const __m256d t = _mm256_add_pd(
            _mm256_sub_pd(old, _mm256_mul_pd(_mm256_mul_pd(two, k),
                                             _mm256_loadu_pd(tau + i))),
            _mm256_mul_pd(_mm256_mul_pd(k, k), r));
        _mm256_storeu_pd(w + i, _mm256_blendv_pd(old, _mm256_max_pd(t, floor),
                                                 on));
    }
    jm_vec_weights_plain(n - i, w + i, alpha + i, tau + i, pivot, wr, least);
}

WIDE void jm_vec_raise_wide(int64_t n, double *w, const double *col, double inv,
                            double ref)
{
    const __m256d by = _mm256_set1_pd(inv), r = _mm256_set1_pd(ref);
    int64_t i = 0;
    for (; i + 4 <= n; i += 4) {
        const __m256d q = _mm256_mul_pd(_mm256_loadu_pd(col + i), by);
        _mm256_storeu_pd(w + i, _mm256_max_pd(
            _mm256_mul_pd(_mm256_mul_pd(q, q), r), _mm256_loadu_pd(w + i)));
    }
    jm_vec_raise_plain(n - i, w + i, col + i, inv, ref);
}

WIDE double jm_vec_squares_wide(int64_t n, const double *x, const uint64_t *in,
                                double sum)
{
    const __m256d zero = _mm256_setzero_pd();
    const __m256i lanes = _mm256_setr_epi64x(1, 2, 4, 8);
    int64_t k = 0;
    for (; k + 4 <= n; k += 4) {
        const int64_t bits = (int64_t)(in[k >> 6] >> (k & 63) & 15);
        if (bits == 0)
            continue;
        const __m256d v = _mm256_loadu_pd(x + k);
        const __m256d on = _mm256_and_pd(
            _mm256_cmp_pd(v, zero, _CMP_NEQ_UQ),
            _mm256_castsi256_pd(_mm256_cmpeq_epi64(
                _mm256_and_si256(_mm256_set1_epi64x(bits), lanes), lanes)));
        if (_mm256_movemask_pd(on) == 0)
            continue;
        double part[4];
        _mm256_storeu_pd(part, _mm256_and_pd(on, _mm256_mul_pd(v, v)));
        sum += part[0];
        sum += part[1];
        sum += part[2];
        sum += part[3];
    }
    for (; k < n; k++)
        if (x[k] != 0.0 && (in[k >> 6] >> (k & 63) & 1) != 0)
            sum += x[k] * x[k];
    return sum;
}

WIDE void jm_vec_four_wide(int64_t n, int64_t k, const double *const *col,
                           const double *by, double *out)
{
    int64_t r = 0;
    for (; r + 8 <= n; r += 8) {
        __m256d a0 = _mm256_setzero_pd(), b0 = a0, a1 = a0, b1 = a0;
        __m256d a2 = a0, b2 = a0, a3 = a0, b3 = a0;
        for (int64_t i = 0; i < k; i++) {
            const __m256d x = _mm256_loadu_pd(col[i] + r);
            const __m256d y = _mm256_loadu_pd(col[i] + r + 4);
            const __m256d u0 = _mm256_broadcast_sd(by + 4 * i);
            const __m256d u1 = _mm256_broadcast_sd(by + 4 * i + 1);
            const __m256d u2 = _mm256_broadcast_sd(by + 4 * i + 2);
            const __m256d u3 = _mm256_broadcast_sd(by + 4 * i + 3);
            a0 = _mm256_add_pd(a0, _mm256_mul_pd(x, u0));
            b0 = _mm256_add_pd(b0, _mm256_mul_pd(y, u0));
            a1 = _mm256_add_pd(a1, _mm256_mul_pd(x, u1));
            b1 = _mm256_add_pd(b1, _mm256_mul_pd(y, u1));
            a2 = _mm256_add_pd(a2, _mm256_mul_pd(x, u2));
            b2 = _mm256_add_pd(b2, _mm256_mul_pd(y, u2));
            a3 = _mm256_add_pd(a3, _mm256_mul_pd(x, u3));
            b3 = _mm256_add_pd(b3, _mm256_mul_pd(y, u3));
        }
        _mm256_storeu_pd(out + r, a0);
        _mm256_storeu_pd(out + r + 4, b0);
        _mm256_storeu_pd(out + n + r, a1);
        _mm256_storeu_pd(out + n + r + 4, b1);
        _mm256_storeu_pd(out + 2 * n + r, a2);
        _mm256_storeu_pd(out + 2 * n + r + 4, b2);
        _mm256_storeu_pd(out + 3 * n + r, a3);
        _mm256_storeu_pd(out + 3 * n + r + 4, b3);
    }
    for (; r + 4 <= n; r += 4) {
        __m256d t[4] = {_mm256_setzero_pd(), _mm256_setzero_pd(),
                        _mm256_setzero_pd(), _mm256_setzero_pd()};
        for (int64_t i = 0; i < k; i++) {
            const __m256d x = _mm256_loadu_pd(col[i] + r);
            for (int c = 0; c < 4; c++)
                t[c] = _mm256_add_pd(
                    t[c],
                    _mm256_mul_pd(x, _mm256_broadcast_sd(by + 4 * i + c)));
        }
        for (int c = 0; c < 4; c++)
            _mm256_storeu_pd(out + c * n + r, t[c]);
    }
    for (; r < n; r++) {
        __m256d t = _mm256_setzero_pd();
        for (int64_t i = 0; i < k; i++)
            t = _mm256_add_pd(t, _mm256_mul_pd(_mm256_set1_pd(col[i][r]),
                                               _mm256_loadu_pd(by + 4 * i)));
        double one[4];
        _mm256_storeu_pd(one, t);
        for (int c = 0; c < 4; c++)
            out[c * n + r] = one[c];
    }
}

WIDE void jm_vec_sum_wide(int64_t n, int64_t k, const double *const *col,
                          const double *by, double *out)
{
    int64_t r = 0;
    for (; r + 16 <= n; r += 16) {
        __m256d a = _mm256_setzero_pd(), b = a, c = a, d = a;
        for (int64_t i = 0; i < k; i++) {
            const double *const x = col[i] + r;
            const __m256d u = _mm256_broadcast_sd(by + i);
            a = _mm256_add_pd(a, _mm256_mul_pd(_mm256_loadu_pd(x), u));
            b = _mm256_add_pd(b, _mm256_mul_pd(_mm256_loadu_pd(x + 4), u));
            c = _mm256_add_pd(c, _mm256_mul_pd(_mm256_loadu_pd(x + 8), u));
            d = _mm256_add_pd(d, _mm256_mul_pd(_mm256_loadu_pd(x + 12), u));
        }
        _mm256_storeu_pd(out + r, a);
        _mm256_storeu_pd(out + r + 4, b);
        _mm256_storeu_pd(out + r + 8, c);
        _mm256_storeu_pd(out + r + 12, d);
    }
    for (; r + 4 <= n; r += 4) {
        __m256d a = _mm256_setzero_pd();
        for (int64_t i = 0; i < k; i++)
            a = _mm256_add_pd(a, _mm256_mul_pd(_mm256_loadu_pd(col[i] + r),
                                               _mm256_broadcast_sd(by + i)));
        _mm256_storeu_pd(out + r, a);
    }
    for (; r < n; r++) {
        double t = 0.0;
        for (int64_t i = 0; i < k; i++)
            t += col[i][r] * by[i];
        out[r] = t;
    }
}

WIDE static inline double lanes_sum(__m256d v)
{
    double s[4];
    _mm256_storeu_pd(s, v);
    return (s[0] + s[1]) + (s[2] + s[3]);
}

WIDE void jm_vec_dots_wide(int64_t n, int64_t k, const double *const *col,
                           const double *x, double *out)
{
    const int64_t whole = n - n % 4;
    int64_t i = 0;
    for (; i + 4 <= k; i += 4) {
        const double *const a = col[i], *const b = col[i + 1];
        const double *const c = col[i + 2], *const d = col[i + 3];
        __m256d s0 = _mm256_setzero_pd(), s1 = s0, s2 = s0, s3 = s0;
        for (int64_t r = 0; r < whole; r += 4) {
            const __m256d y = _mm256_loadu_pd(x + r);
            s0 = _mm256_add_pd(s0, _mm256_mul_pd(_mm256_loadu_pd(a + r), y));
            s1 = _mm256_add_pd(s1, _mm256_mul_pd(_mm256_loadu_pd(b + r), y));
            s2 = _mm256_add_pd(s2, _mm256_mul_pd(_mm256_loadu_pd(c + r), y));
            s3 = _mm256_add_pd(s3, _mm256_mul_pd(_mm256_loadu_pd(d + r), y));
        }
        double t0 = 0.0, t1 = 0.0, t2 = 0.0, t3 = 0.0;
        for (int64_t r = whole; r < n; r++) {
            t0 += a[r] * x[r];
            t1 += b[r] * x[r];
            t2 += c[r] * x[r];
            t3 += d[r] * x[r];
        }
        out[i] = lanes_sum(s0) + t0;
        out[i + 1] = lanes_sum(s1) + t1;
        out[i + 2] = lanes_sum(s2) + t2;
        out[i + 3] = lanes_sum(s3) + t3;
    }
    for (; i < k; i++) {
        const double *const a = col[i];
        __m256d s = _mm256_setzero_pd();
        double rest = 0.0;
        for (int64_t r = 0; r < whole; r += 4)
            s = _mm256_add_pd(s, _mm256_mul_pd(_mm256_loadu_pd(a + r),
                                               _mm256_loadu_pd(x + r)));
        for (int64_t r = whole; r < n; r++)
            rest += a[r] * x[r];
        out[i] = lanes_sum(s) + rest;
    }
}

#else

int64_t jm_vec_admit_wide(const jm_vec_vars *x, const double *alpha,
                          double least, bool below, const jm_vec_cands *out)
{
    return jm_vec_admit_plain(x, alpha, least, below, out);
}

void jm_vec_duals_wide(const jm_vec_vars *x, const double *alpha, double step,
                       bool shift)
{
    jm_vec_duals_plain(x, alpha, step, shift);
}

double jm_vec_window_wide(int64_t n, const double *num, const double *den,
                          double tol)
{
    return jm_vec_window_plain(n, num, den, tol);
}

int64_t jm_vec_widest_wide(int64_t n, const double *num, const double *den,
                           double window)
{
    return jm_vec_widest_plain(n, num, den, window);
}

void jm_vec_ratios_wide(int64_t n, const double *num, const double *den,
                        double *ratio)
{
    jm_vec_ratios_plain(n, num, den, ratio);
}

int64_t jm_vec_least_wide(int64_t n, const double *ratio)
{
    return jm_vec_least_plain(n, ratio);
}

void jm_vec_violations_wide(int64_t n, const double *lo, const double *up,
                            const double *x, double tol, double *viol,
                            uint64_t *bits)
{
    jm_vec_violations_plain(n, lo, up, x, tol, viol, bits);
}

void jm_vec_weights_wide(int64_t n, double *w, const double *alpha,
                         const double *tau, double pivot, double wr,
                         double least)
{
    jm_vec_weights_plain(n, w, alpha, tau, pivot, wr, least);
}

void jm_vec_raise_wide(int64_t n, double *w, const double *col, double inv,
                       double ref)
{
    jm_vec_raise_plain(n, w, col, inv, ref);
}

double jm_vec_squares_wide(int64_t n, const double *x, const uint64_t *in,
                           double sum)
{
    return jm_vec_squares_plain(n, x, in, sum);
}

void jm_vec_four_wide(int64_t n, int64_t k, const double *const *col,
                    const double *by, double *out)
{
    jm_vec_four_plain(n, k, col, by, out);
}

void jm_vec_sum_wide(int64_t n, int64_t k, const double *const *col,
                    const double *by, double *out)
{
    jm_vec_sum_plain(n, k, col, by, out);
}

void jm_vec_dots_wide(int64_t n, int64_t k, const double *const *col,
                    const double *x, double *out)
{
    jm_vec_dots_plain(n, k, col, x, out);
}
#endif

#define VEC_CALL(name, ...) \
    (jm_vec_wide() ? jm_vec_##name##_wide(__VA_ARGS__) \
                   : jm_vec_##name##_plain(__VA_ARGS__))

int64_t jm_vec_admit(const jm_vec_vars *x, const double *alpha,
                     double least, bool below, const jm_vec_cands *out)
{
    return VEC_CALL(admit, x, alpha, least, below, out);
}

void jm_vec_duals(const jm_vec_vars *x, const double *alpha, double step,
                  bool shift)
{
    VEC_CALL(duals, x, alpha, step, shift);
}

double jm_vec_window(int64_t n, const double *num, const double *den,
                     double tol)
{
    return VEC_CALL(window, n, num, den, tol);
}

int64_t jm_vec_widest(int64_t n, const double *num, const double *den,
                      double window)
{
    return VEC_CALL(widest, n, num, den, window);
}

void jm_vec_ratios(int64_t n, const double *num, const double *den,
                   double *ratio)
{
    VEC_CALL(ratios, n, num, den, ratio);
}

int64_t jm_vec_least(int64_t n, const double *ratio)
{
    return VEC_CALL(least, n, ratio);
}

void jm_vec_violations(int64_t n, const double *lo, const double *up,
                       const double *x, double tol, double *viol,
                       uint64_t *bits)
{
    VEC_CALL(violations, n, lo, up, x, tol, viol, bits);
}

void jm_vec_weights(int64_t n, double *w, const double *alpha,
                    const double *tau, double pivot, double wr, double least)
{
    VEC_CALL(weights, n, w, alpha, tau, pivot, wr, least);
}

void jm_vec_raise(int64_t n, double *w, const double *col, double inv,
                  double ref)
{
    VEC_CALL(raise, n, w, col, inv, ref);
}

double jm_vec_squares(int64_t n, const double *x, const uint64_t *in,
                      double sum)
{
    return VEC_CALL(squares, n, x, in, sum);
}

void jm_vec_four(int64_t n, int64_t k, const double *const *col,
               const double *by, double *out)
{
    VEC_CALL(four, n, k, col, by, out);
}

void jm_vec_sum(int64_t n, int64_t k, const double *const *col,
               const double *by, double *out)
{
    VEC_CALL(sum, n, k, col, by, out);
}

void jm_vec_dots(int64_t n, int64_t k, const double *const *col,
               const double *x, double *out)
{
    VEC_CALL(dots, n, k, col, x, out);
}
