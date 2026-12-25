/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos.h"
#include "jaos_internal.h"
#include "unity.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

void setUp(void) {}
void tearDown(void) {}

typedef struct {
    int64_t subst, fixed, sided, rows, again, left_rows, left_cols, lowered, added;
    int64_t probed, lone, follow, held, back, ended, costed;
} seen;

static int64_t number_before(const char *text, const char *word)
{
    const char *at = strstr(text, word);
    if (at == nullptr)
        return 0;
    while (at > text && (at[-1] == ' ' || (at[-1] >= '0' && at[-1] <= '9')))
        at--;
    long long v = 0;
    return sscanf(at, "%lld", &v) == 1 ? (int64_t)v : 0;
}

static void listen(void *user, jaos_log_level level, const char *text)
{
    (void)level;
    seen *const s = user;
    if (strstr(text, "MIP presolve: ") != nullptr && strstr(text, "substituted")) {
        s->subst = number_before(text, "columns substituted");
        s->fixed = number_before(text, "fixed");
        s->sided = number_before(text, "of them sent");
        s->rows = number_before(text, "other rows");
        s->left_rows = number_before(text, "rows and ");
        s->left_cols = number_before(text, "columns left");
    }
    s->again += strstr(text, "MIP presolve again") != nullptr;
    if (strstr(text, "coefficients lowered") != nullptr) {
        s->lowered = number_before(text, "coefficients lowered");
        s->added = number_before(text, "rows added");
    }
    if (strstr(text, "binaries tried") != nullptr)
        s->probed = number_before(text, "of them fixed");
    if (strstr(text, "at 1 and at 0, and kept it") != nullptr)
        s->held = number_before(text, "columns took a bound");
    if (strstr(text, "too few, so they go back") != nullptr)
        s->back = number_before(text, "columns took a bound");
    if (strstr(text, "sit in one row taken out") != nullptr)
        s->lone = number_before(text, "columns of no cost");
    if (strstr(text, "columns follow a binary") != nullptr)
        s->follow = number_before(text, "columns follow");
    if (strstr(text, "integer columns end") != nullptr)
        s->ended = number_before(text, "integer columns end");
    if (strstr(text, "columns of cost leave") != nullptr)
        s->costed = number_before(text, "columns of cost leave");
}

static jaos_model *model(int64_t nc, int64_t nr, jaos_obj_sense sense,
                         const double *cost, const double *lo, const double *hi,
                         const double *rlo, const double *rhi, const double *dense,
                         const bool *integer)
{
    int64_t start[33] = {0}, index[400], nz = 0;
    double value[400];
    for (int64_t j = 0; j < nc; j++) {
        for (int64_t i = 0; i < nr; i++)
            if (dense[i * nc + j] != 0.0) {
                index[nz] = i;
                value[nz++] = dense[i * nc + j];
            }
        start[j + 1] = nz;
    }
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_load_lp(m, nc, nr, sense, 0.0, cost, lo, hi,
                                                rlo, rhi, nz, start, index, value));
    for (int64_t j = 0; j < nc; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, integer[j]));
    return m;
}

static seen solved(jaos_model *m, double objective)
{
    seen s = {0};
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, listen, &s));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double got = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &got));
    TEST_ASSERT_DOUBLE_WITHIN(1e-7, objective, got);
    return s;
}

static void test_an_equality_of_two_columns_takes_one_out(void)
{
    const double inf = INFINITY;
    const double cost[] = {3.0, -2.0, 1.0, -1.0}, lo[] = {0.0, 0.0, 0.0, 0.0};
    const double hi[] = {1.0, inf, 6.0, 9.0};
    const double rlo[] = {0.0, 1.0, -inf}, rhi[] = {0.0, 1.0, 12.0};
    const double a[] = {-5.0, 1.0, 0.0, 0.0,
                        0.0, 0.0, -2.0, 1.0,
                        0.0, 1.0, 1.0, 1.0};
    const bool whole[] = {true, false, true, true};
    jaos_model *m = model(4, 3, JAOS_MINIMIZE, cost, lo, hi, rlo, rhi, a, whole);
    const seen s = solved(m, -10.0);
    TEST_ASSERT_TRUE(s.subst >= 2);
    double x[4];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
    TEST_ASSERT_EQUAL_DOUBLE(5.0 * x[0], x[1]);
    TEST_ASSERT_EQUAL_DOUBLE(2.0 * x[2] + 1.0, x[3]);
    jaos_model_free(m);
}

static void test_the_dearer_of_two_equal_columns_stays_out(void)
{
    const double cost[] = {4.0, 3.0, 5.0, 2.0, 6.0}, zero[5] = {0.0};
    const double one[] = {1.0, 1.0, 1.0, 1.0, 1.0};
    const double rhs[] = {1.0, 1.0, 1.0};
    const double a[] = {1.0, 1.0, 1.0, 0.0, 0.0,
                        1.0, 1.0, 0.0, 1.0, 0.0,
                        0.0, 0.0, 1.0, 1.0, 1.0};
    const bool whole[] = {true, true, true, true, true};
    jaos_model *m = model(5, 3, JAOS_MINIMIZE, cost, zero, one, rhs, rhs, a, whole);
    const seen s = solved(m, 9.0);
    TEST_ASSERT_TRUE(s.sided >= 1);
    double x[5];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
    TEST_ASSERT_EQUAL_DOUBLE(0.0, x[0]);
    jaos_model_free(m);
}

static void test_a_row_of_one_column_becomes_its_whole_bound(void)
{
    const double inf = INFINITY;
    const double cost[] = {-1.0, -1.0, 2.0}, lo[] = {0.0, 0.0, 0.0};
    const double hi[] = {inf, 4.0, 5.0};
    const double rlo[] = {-inf, -inf, 1.5}, rhi[] = {7.0, 6.5, inf};
    const double a[] = {2.0, 0.0, 0.0,
                        1.0, 1.0, 0.0,
                        0.0, 1.0, 1.0};
    const bool whole[] = {true, true, true};
    jaos_model *m = model(3, 3, JAOS_MINIMIZE, cost, lo, hi, rlo, rhi, a, whole);
    const seen s = solved(m, -6.0);
    TEST_ASSERT_TRUE(s.rows >= 1);
    jaos_model_free(m);
}

static uint64_t rng;

static int64_t draw(int64_t lo, int64_t hi)
{
    rng ^= rng << 13;
    rng ^= rng >> 7;
    rng ^= rng << 17;
    return lo + (int64_t)(rng % (uint64_t)(hi - lo + 1));
}

static jaos_model *random_model(uint64_t seed, int64_t wide)
{
    const double inf = INFINITY;
    rng = seed * 0x9e3779b97f4a7c15ull;
    const int64_t nc = draw(wide, wide + 6), nr = draw(wide / 3 + 1, wide / 2 + 4);
    double cost[32], lo[32], hi[32], rlo[24], rhi[24], a[24 * 32] = {0}, at[24] = {0};
    bool whole[32];
    for (int64_t j = 0; j < nc; j++) {
        const int64_t from = j > 0 && draw(0, 3) == 0 ? draw(0, j - 1) : -1;
        whole[j] = draw(0, 3) > 0;
        cost[j] = (double)draw(-9, 12);
        for (int64_t i = 0; i < nr; i++)
            a[i * nc + j] = from >= 0 ? a[i * nc + from]
                            : draw(0, 2) == 0 ? (double)draw(-3, 5) : 0.0;
        const int64_t kind = draw(0, 5);
        lo[j] = kind == 5 ? (double)draw(-2, 2) : 0.0;
        hi[j] = kind < 3 ? 1.0 : kind == 4 ? inf : lo[j] + (double)draw(1, 7);
    }
    for (int64_t i = 0; i < nr; i++) {
        const int64_t shape = draw(0, 5);
        int64_t kept = 0;
        for (int64_t j = 0; j < nc; j++)
            if (a[i * nc + j] != 0.0) {
                if (kept >= (shape == 0 ? 1 : shape <= 2 ? 2 : nc))
                    a[i * nc + j] = 0.0;
                else if (shape == 3)
                    a[i * nc + j] = 1.0;
                kept++;
            }
        for (int64_t j = 0; j < nc; j++)
            at[i] += a[i * nc + j] * (lo[j] + (double)(j % 2));
        const int64_t kind = draw(0, 3);
        rlo[i] = kind == 0 ? -inf : at[i];
        rhi[i] = kind == 1 ? inf : at[i] + (double)(kind == 2 ? 0 : draw(0, 4));
    }
    return model(nc, nr, seed % 4 == 0 ? JAOS_MAXIMIZE : JAOS_MINIMIZE, cost, lo, hi,
                 rlo, rhi, a, whole);
}

static jaos_model *random_routes(uint64_t seed, int64_t jobs)
{
    rng = seed * 0x9e3779b97f4a7c15u + 7;
    const int64_t n = jobs + 1, nc = n * n + jobs, nr = 2 * n + jobs * (jobs - 1);
    double cost[32], lo[32] = {0}, hi[32], rlo[24], rhi[24], a[24 * 32] = {0};
    bool whole[32];
    for (int64_t j = 0; j < nc; j++) {
        whole[j] = j < n * n;
        cost[j] = whole[j] ? (double)draw(1, 60) : (double)draw(-1, 1);
        lo[j] = whole[j] ? 0.0 : (double)draw(0, 30);
        hi[j] = whole[j] ? 1.0 : lo[j] + (double)draw(3, 25);
    }
    for (int64_t i = 0; i < n; i++)
        for (int64_t j = 0; j < n; j++)
            a[i * nc + i * n + j] = a[(n + j) * nc + i * n + j] = 1.0;
    for (int64_t i = 0; i < 2 * n; i++)
        rlo[i] = rhi[i] = 1.0;
    const double big = (double)(40 * draw(2, 5));
    int64_t at = 2 * n;
    for (int64_t i = 0; i < jobs; i++)
        for (int64_t j = 0; j < jobs; j++) {
            if (i == j)
                continue;
            const double run = (double)draw(1, 30), s = draw(0, 1) == 0 ? 1.0 : -1.0;
            double *const row = a + at * nc;
            row[(i + 1) * n + i + 1] = s * (draw(0, 2) == 0 ? 0.0 : run);
            row[(i + 1) * n + j + 1] = -s * big;
            row[n * n + i] = -s;
            row[n * n + j] = s;
            rlo[at] = s > 0.0 ? run - big : -(double)INFINITY;
            rhi[at] = s > 0.0 ? (double)INFINITY : big - run;
            at++;
        }
    return model(nc, nr, JAOS_MINIMIZE, cost, lo, hi, rlo, rhi, a, whole);
}

static jaos_model *random_choices(uint64_t seed, int64_t groups)
{
    rng = seed * 0x9e3779b97f4a7c15u + 11;
    const int64_t each = draw(2, 4), nc = groups * each + 1, nr = groups + draw(1, 4);
    double cost[32], lo[32] = {0}, hi[32], rlo[24], rhi[24], a[24 * 32] = {0};
    bool whole[32];
    for (int64_t j = 0; j < nc; j++) {
        whole[j] = j + 1 < nc || draw(0, 1) == 0;
        cost[j] = (double)draw(-40, 15);
        hi[j] = j + 1 < nc ? 1.0 : (double)draw(1, 5);
        if (j + 1 < nc)
            a[j / each * nc + j] = 1.0;
    }
    for (int64_t i = 0; i < groups; i++) {
        rhi[i] = 1.0;
        rlo[i] = draw(0, 2) == 0 ? 1.0 : -(double)INFINITY;
    }
    for (int64_t i = groups; i < nr; i++) {
        double most = 0.0;
        for (int64_t j = 0; j < nc; j++) {
            a[i * nc + j] = draw(0, 2) == 0 ? 0.0 : (double)draw(-25, 40);
            most += fmax(0.0, a[i * nc + j]);
        }
        const double at = (double)draw(-10, (int64_t)most / 2 + 1);
        const bool up = draw(0, 2) > 0;
        rlo[i] = up ? -(double)INFINITY : at;
        rhi[i] = up ? at : (double)INFINITY;
    }
    return model(nc, nr, JAOS_MINIMIZE, cost, lo, hi, rlo, rhi, a, whole);
}

static jaos_model *random_implications(uint64_t seed, int64_t groups)
{
    rng = seed * 0x9e3779b97f4a7c15u + 13;
    const int64_t each = draw(2, 4), nc = groups * each;
    double cost[32], lo[32] = {0}, hi[32], rlo[24], rhi[24], a[24 * 32] = {0};
    bool whole[32];
    for (int64_t j = 0; j < nc; j++) {
        whole[j] = true;
        hi[j] = 1.0;
        cost[j] = (double)draw(-9, 9);
        a[j / each * nc + j] = 1.0;
    }
    int64_t nr = groups;
    for (int64_t i = 0; i < groups; i++)
        rlo[i] = rhi[i] = 1.0;
    const int64_t ties = draw(4, 9);
    for (int64_t t = 0; t < ties && nr < 22; t++, nr++) {
        const int64_t head = draw(0, nc - 1), many = draw(1, 3);
        a[nr * nc + head] = 1.0;
        for (int64_t k = 0; k < many; k++) {
            const int64_t j = draw(0, nc - 1);
            if (j != head)
                a[nr * nc + j] = -1.0;
        }
        rlo[nr] = -(double)INFINITY;
        rhi[nr] = 0.0;
    }
    const int64_t pairs = draw(0, 2);
    for (int64_t t = 0; t < pairs && nr + 1 < 24; t++, nr += 2) {
        const int64_t p = draw(0, nc - 1), q = (p + draw(1, nc - 1)) % nc;
        a[nr * nc + p] = 1.0;
        a[nr * nc + q] = -1.0;
        a[(nr + 1) * nc + p] = -2.0;
        a[(nr + 1) * nc + q] = 2.0;
        rlo[nr] = rlo[nr + 1] = -(double)INFINITY;
        rhi[nr] = rhi[nr + 1] = 0.0;
    }
    return model(nc, nr, JAOS_MINIMIZE, cost, lo, hi, rlo, rhi, a, whole);
}

static jaos_model *random_slacks(uint64_t seed, int64_t nint)
{
    rng = seed * 0x9e3779b97f4a7c15u + 17;
    const int64_t nr = draw(2, 5), nc = nint + nr;
    double cost[32], lo[32], hi[32], rlo[24], rhi[24], a[24 * 32] = {0};
    bool whole[32];
    for (int64_t j = 0; j < nint; j++) {
        whole[j] = true;
        lo[j] = 0.0;
        hi[j] = draw(0, 2) == 0 ? (double)draw(1, 3) : 1.0;
        cost[j] = (double)draw(-9, 9);
    }
    for (int64_t i = 0; i < nr; i++) {
        double most = 0.0;
        for (int64_t j = 0; j < nint; j++) {
            a[i * nc + j] = draw(0, 1) == 0 ? 0.0 : (double)draw(-4, 6);
            most += fmax(0.0, a[i * nc + j]) * hi[j];
        }
        const int64_t s = nint + i, kind = draw(0, 3);
        whole[s] = false;
        cost[s] = 0.0;
        a[i * nc + s] = draw(0, 1) == 0 ? 1.0 : -(double)draw(1, 3);
        lo[s] = kind == 3 ? -INFINITY : (double)draw(-2, 0);
        hi[s] = kind == 2 ? INFINITY : lo[s] + (double)draw(1, 6);
        if (!isfinite(lo[s]))
            hi[s] = (double)draw(0, 4);
        rlo[i] = rhi[i] = (double)draw(0, (int64_t)most / 2 + 1);
        if (draw(0, 3) == 0)
            rlo[i] = -INFINITY;
    }
    return model(nc, nr, seed % 3 == 0 ? JAOS_MAXIMIZE : JAOS_MINIMIZE, cost, lo, hi,
                 rlo, rhi, a, whole);
}

static jaos_model *random_sites(uint64_t seed, int64_t sites)
{
    rng = seed * 0x9e3779b97f4a7c15u + 23;
    const int64_t each = draw(2, 4), nc = sites * (each + 1), nr = sites + each;
    const double sense = seed % 3 == 0 ? -1.0 : 1.0;
    double cost[32], lo[32], hi[32], rlo[24], rhi[24], a[24 * 32] = {0};
    bool whole[32];
    for (int64_t i = 0; i < nr; i++) {
        rlo[i] = -INFINITY;
        rhi[i] = INFINITY;
    }
    for (int64_t f = 0; f < sites; f++) {
        const int64_t y = f * (each + 1);
        const double turn = draw(0, 1) == 0 ? 1.0 : -1.0;
        const bool shut = draw(0, 2) == 0;
        double most = 0.0;
        whole[y] = true;
        lo[y] = 0.0;
        hi[y] = 1.0;
        cost[y] = sense * (double)draw(1, 9) * (shut ? -1.0 : 1.0);
        for (int64_t k = 0; k < each; k++) {
            const int64_t x = y + 1 + k;
            const double v = (double)draw(1, 3) * (draw(0, 3) == 0 ? -1.0 : 1.0);
            whole[x] = draw(0, 2) != 0;
            lo[x] = (double)draw(-1, 1);
            hi[x] = lo[x] + (double)draw(1, 2);
            cost[x] = sense * (double)(draw(0, 2) == 0 ? draw(-3, 3) : 0);
            a[f * nc + x] = turn * v;
            most += fabs(v) * (hi[x] - lo[x]);
            a[(sites + k) * nc + x] =
                draw(0, 4) == 0 ? 0.0 : (v > 0.0 ? 1.0 : -1.0) * (double)draw(1, 2);
        }
        double least = 0.0;
        for (int64_t k = 0; k < each; k++) {
            const int64_t x = y + 1 + k;
            const double v = turn * a[f * nc + x];
            least += v > 0.0 ? v * lo[x] : v * hi[x];
        }
        const double big = most + (double)(draw(0, 2) == 0 ? draw(0, 3) : 0);
        a[f * nc + y] = turn * (shut ? big : -big);
        const double side = turn * (shut ? least + big : least);
        if (turn > 0.0)
            rhi[f] = side;
        else
            rlo[f] = side;
    }
    for (int64_t k = 0; k < each; k++) {
        double top = 0.0, low = 0.0;
        for (int64_t j = 0; j < nc; j++) {
            const double v = a[(sites + k) * nc + j];
            top += fmax(v * lo[j], v * hi[j]);
            low += fmin(v * lo[j], v * hi[j]);
        }
        rlo[sites + k] = low + (double)draw(0, (int64_t)(top - low));
        if (draw(0, 5) == 0)
            rhi[sites + k] = rlo[sites + k] + (double)draw(0, 3);
    }
    return model(nc, nr, sense < 0.0 ? JAOS_MAXIMIZE : JAOS_MINIMIZE, cost, lo, hi,
                 rlo, rhi, a, whole);
}

static jaos_model *random_depots(uint64_t seed, int64_t depots)
{
    rng = seed * 0x9e3779b97f4a7c15u + 29;
    const int64_t each = draw(2, 3), nc = depots * (each + 1) + 1;
    const int64_t nr = depots + 2 * each + 1, bill = nc - 1;
    double cost[32] = {0}, lo[32] = {0}, hi[32], rlo[24], rhi[24], a[24 * 32] = {0};
    bool whole[32];
    whole[bill] = false;
    lo[bill] = draw(0, 3) > 0 ? -INFINITY : 0.0;
    hi[bill] = draw(0, 7) == 0 ? (double)draw(20, 200) : INFINITY;
    cost[bill] = (double)draw(1, 3);
    a[(nr - 1) * nc + bill] = draw(0, 1) == 0 ? 1.0 : -2.0;
    rlo[nr - 1] = rhi[nr - 1] = (double)draw(-3, 3);
    for (int64_t f = 0; f < depots; f++) {
        const int64_t y = f * (each + 1);
        const bool down = draw(0, 2) > 0;
        const double turn = draw(0, 1) == 0 ? 1.0 : -1.0, cap = (double)draw(3, 40);
        const double top = down && draw(0, 1) == 0 ? INFINITY : (double)draw(2, 9);
        whole[y] = true;
        hi[y] = top;
        cost[y] = (down ? 1.0 : -1.0) * (double)draw(0, 30);
        a[f * nc + y] = turn * (down ? -cap : cap);
        const double side = down ? 0.0 : cap * top;
        rlo[f] = turn > 0.0 ? -INFINITY : -side;
        rhi[f] = turn > 0.0 ? side : INFINITY;
        for (int64_t k = 0; k < each; k++) {
            const int64_t x = y + 1 + k;
            whole[x] = draw(0, 3) == 0;
            hi[x] = draw(0, 1) == 0 ? INFINITY : (double)draw(2, 12);
            a[f * nc + x] = turn;
            a[(depots + k) * nc + x] = a[(depots + each + k) * nc + x] = 1.0;
            a[(nr - 1) * nc + x] = (a[(nr - 1) * nc + bill] > 0.0 ? -1.0 : 1.0) *
                                   (double)draw(0, 5);
        }
    }
    for (int64_t k = 0; k < each; k++) {
        rlo[depots + k] = (double)draw(1, 15);
        rhi[depots + k] = INFINITY;
        rlo[depots + each + k] = -INFINITY;
        rhi[depots + each + k] = (double)draw(15, 30);
    }
    return model(nc, nr, JAOS_MINIMIZE, cost, lo, hi, rlo, rhi, a, whole);
}

static void compare(jaos_model *(*build)(uint64_t, int64_t), uint64_t seed,
                    int64_t wide, bool restart, seen *sum, int64_t *optimal)
{
    jaos_model *m = build(seed, wide), *plain = build(seed, wide);
    char what[40];
    (void)snprintf(what, sizeof what, "seed %d", (int)seed);
    seen s = {0};
    if (restart)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_restart(m, 1));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_presolve(plain, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, listen, &s));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(plain));
    TEST_ASSERT_EQUAL_INT_MESSAGE(jaos_status_of(plain), jaos_status_of(m), what);
    if (jaos_status_of(m) == JAOS_SOLVE_OPTIMAL) {
        double want = 0.0, got = 0.0, x[32];
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(plain, &want));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &got));
        TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-6 * (1.0 + fabs(want)), want, got, what);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
        jaos_check_report r;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_check_solution(m, x, nullptr, 1e-6, &r));
        TEST_ASSERT_TRUE_MESSAGE(r.primal_feasible, what);
        (*optimal)++;
    }
    sum->subst += s.subst;
    sum->fixed += s.fixed;
    sum->sided += s.sided;
    sum->rows += s.rows;
    sum->again += s.again;
    sum->lowered += s.lowered;
    sum->added += s.added;
    sum->probed += s.probed;
    sum->lone += s.lone;
    sum->follow += s.follow;
    sum->held += s.held;
    sum->back += s.back;
    sum->ended += s.ended;
    sum->costed += s.costed;
    jaos_model_free(m);
    jaos_model_free(plain);
}

static void test_the_reductions_leave_every_answer_alone(void)
{
    seen sum = {0};
    int64_t optimal = 0;
    for (uint64_t seed = 1; seed <= 400; seed++)
        compare(random_model, seed, 6, false, &sum, &optimal);
    TEST_ASSERT_TRUE(optimal >= 100);
    TEST_ASSERT_TRUE(sum.subst >= 40);
    TEST_ASSERT_TRUE(sum.sided >= 40);
    TEST_ASSERT_TRUE(sum.fixed - sum.sided >= 40);
    TEST_ASSERT_TRUE(sum.rows >= 40);
}

static void test_a_restart_reduces_the_model_again(void)
{
    seen sum = {0};
    int64_t optimal = 0;
    for (uint64_t seed = 1; seed <= 120; seed++)
        compare(random_model, seed, 24, true, &sum, &optimal);
    TEST_ASSERT_TRUE(optimal >= 20);
    TEST_ASSERT_TRUE(sum.again >= 5);
}

static void test_routes_with_time_windows_keep_their_answer(void)
{
    seen sum = {0};
    int64_t optimal = 0;
    for (uint64_t seed = 1; seed <= 300; seed++)
        compare(random_routes, seed, seed % 2 == 0 ? 3 : 2, seed % 5 == 0, &sum,
                &optimal);
    TEST_ASSERT_TRUE(optimal >= 250);
    TEST_ASSERT_TRUE(sum.lowered >= 100);
    TEST_ASSERT_TRUE(sum.added >= 20);
}

static void test_a_bound_that_both_values_of_a_binary_leave_holds(void)
{
    const double inf = INFINITY;
    const double cost[] = {-1.0, 1.0, 1.0, 1.0, 1.0}, zero[5] = {0.0};
    const double hi[] = {100.0, 1.0, 1.0, 1.0, 1.0};
    const double rlo[] = {-inf, -inf, -inf, -inf, -inf};
    const double rhi[] = {4.0, 18.0, 5.0, 5.0, 5.0};
    const double a[] = {1.0, -10.0, 0.0, 0.0, 0.0,
                        1.0, 6.0, 0.0, 0.0, 0.0,
                        1.0, 0.0, -100.0, 0.0, 0.0,
                        1.0, 0.0, 0.0, -100.0, 0.0,
                        1.0, 0.0, 0.0, 0.0, -100.0};
    const bool whole[] = {false, true, true, true, true};
    jaos_model *m = model(5, 5, JAOS_MINIMIZE, cost, zero, hi, rlo, rhi, a, whole);
    const seen s = solved(m, -8.0);
    TEST_ASSERT_TRUE(s.held >= 1);
    TEST_ASSERT_EQUAL_INT64(0, s.back);
    double x[5];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
    TEST_ASSERT_DOUBLE_WITHIN(1e-7, 12.0, x[0]);
    jaos_model_free(m);
}

static jaos_model *random_gates(uint64_t seed, int64_t tanks)
{
    rng = seed * 0x9e3779b97f4a7c15u + 23;
    const int64_t nc = 2 * tanks + 3, nr = 5 * tanks + 1;
    double cost[32], lo[32] = {0}, hi[32], rlo[24], rhi[24], a[24 * 32] = {0};
    bool whole[32];
    for (int64_t j = 0; j < nc; j++) {
        whole[j] = j >= tanks;
        cost[j] = whole[j] ? (double)draw(-3, 20) : (double)draw(-9, 2) / 2.0;
        hi[j] = whole[j] ? 1.0 : (double)draw(80, 200);
        a[5 * tanks * nc + j] = whole[j] ? 1.0 : 0.0;
    }
    for (int64_t i = 0; i < tanks; i++)
        for (int64_t k = 0; k < 5; k++) {
            const int64_t at = 5 * i + k;
            const double z = draw(0, 1) == 0 ? 1.0 : -1.0;
            const int64_t gate = k < 2 ? tanks + i : 2 * tanks + k - 2;
            const double side = (double)(k == 1 ? draw(12, 30) : draw(1, 9));
            const double open = k == 0   ? -(double)draw(5, 25)
                                : k == 1 ? (double)draw(3, 11)
                                         : -(double)draw(100, 250);
            a[at * nc + i] = z;
            a[at * nc + gate] = z * open;
            rlo[at] = z > 0.0 ? -(double)INFINITY : -side;
            rhi[at] = z > 0.0 ? side : (double)INFINITY;
        }
    rlo[5 * tanks] = -(double)INFINITY;
    rhi[5 * tanks] = (double)draw(1, tanks + 3);
    return model(nc, nr, JAOS_MINIMIZE, cost, lo, hi, rlo, rhi, a, whole);
}

static void test_gates_over_a_level_keep_their_answer(void)
{
    seen sum = {0};
    int64_t optimal = 0;
    for (uint64_t seed = 1; seed <= 600; seed++)
        compare(random_gates, seed, (int64_t)(seed % 4) + 1, seed % 5 == 0, &sum,
                &optimal);
    TEST_ASSERT_TRUE(optimal >= 600);
    TEST_ASSERT_TRUE(sum.held >= 400);
}

static jaos_model *random_chain(uint64_t seed, int64_t sites)
{
    rng = seed * 0x9e3779b97f4a7c15u + 19;
    const int64_t nc = 3 * sites, nr = 3 * sites + 1;
    double cost[32], lo[32] = {0}, hi[32], rlo[24], rhi[24], a[24 * 32] = {0};
    bool whole[32];
    for (int64_t j = 0; j < sites; j++) {
        const int64_t open = j, flow = sites + j, stock = 2 * sites + j;
        whole[open] = true;
        whole[flow] = whole[stock] = false;
        cost[open] = (double)draw(5, 60);
        cost[flow] = (double)draw(1, 9) / 4.0;
        cost[stock] = (double)draw(0, 6) / 4.0;
        hi[open] = 1.0;
        hi[flow] = (double)(50 * draw(1, 4));
        hi[stock] = draw(0, 2) == 0 ? (double)INFINITY : (double)(50 * draw(1, 4));
        const double need = (double)draw(1, 20);
        double *const keep = a + j * nc, *const gate = a + (sites + j) * nc;
        double *const room = a + (2 * sites + j) * nc;
        keep[flow] = 1.0;
        keep[stock] = -1.0;
        if (j > 0)
            keep[stock - 1] = 1.0;
        rlo[j] = rhi[j] = need;
        gate[flow] = 1.0;
        gate[open] = -(double)draw(15, 60);
        rlo[sites + j] = -(double)INFINITY;
        rhi[sites + j] = 0.0;
        room[stock] = 1.0;
        room[(j + 1) % sites] = (double)draw(1, 12);
        rlo[2 * sites + j] = -(double)INFINITY;
        rhi[2 * sites + j] = (double)draw(12, 40);
    }
    for (int64_t j = 0; j < sites; j++)
        a[3 * sites * nc + j] = 1.0;
    rlo[3 * sites] = 0.0;
    rhi[3 * sites] = (double)draw(sites / 2 + 1, sites);
    return model(nc, nr, JAOS_MINIMIZE, cost, lo, hi, rlo, rhi, a, whole);
}

static void test_chains_of_stock_keep_their_answer(void)
{
    seen sum = {0};
    int64_t optimal = 0;
    for (uint64_t seed = 1; seed <= 600; seed++)
        compare(random_chain, seed, (int64_t)(seed % 4) + 3, seed % 5 == 0, &sum,
                &optimal);
    TEST_ASSERT_TRUE(optimal >= 300);
    TEST_ASSERT_TRUE(sum.back >= 2000);
}

static void test_rows_over_groups_of_choices_keep_their_answer(void)
{
    seen sum = {0};
    int64_t optimal = 0;
    for (uint64_t seed = 1; seed <= 600; seed++)
        compare(random_choices, seed, (int64_t)(seed % 4) + 2, false, &sum, &optimal);
    TEST_ASSERT_TRUE(optimal >= 300);
    TEST_ASSERT_TRUE(sum.lowered >= 200);
}

static void test_a_row_knows_which_binaries_exclude_each_other(void)
{
    const double cost[] = {5.0, 1.0, 4.0, -1.0, 1.0}, lo[] = {0.0, 0.0, 0.0, 5.0, 0.0};
    const double hi[] = {1.0, 1.0, 1.0, 9.0, 12.0};
    const double rlo[] = {1.0, -40.0}, rhi[] = {1.0, 1000.0};
    const double a[] = {1.0, 1.0, 1.0, 0.0, 0.0,
                        10.0, -50.0, 0.0, -1.0, 1.0};
    const bool whole[] = {true, true, true, false, false};
    jaos_model *m = model(5, 2, JAOS_MINIMIZE, cost, lo, hi, rlo, rhi, a, whole);
    const seen s = solved(m, -5.0);
    TEST_ASSERT_EQUAL_INT64(4, s.fixed);
    TEST_ASSERT_EQUAL_INT64(0, s.left_rows);
    TEST_ASSERT_EQUAL_INT64(0, s.left_cols);
    jaos_model_free(m);
}

static void test_an_infeasible_relaxation_keeps_its_ray(void)
{
    const double zero[4] = {0.0}, hi[] = {1.0, 1.0, 9.0, 12.0};
    const double lo[] = {0.0, 0.0, 5.0, 0.0};
    const double rlo[] = {-(double)INFINITY, -40.0, 14.0};
    const double rhi[] = {1.0, (double)INFINITY, (double)INFINITY};
    const double a[] = {1.0, 1.0, 0.0, 0.0,
                        10.0, -50.0, -1.0, 1.0,
                        1.0, 1.0, 0.0, 1.0};
    const bool whole[] = {true, true, false, false};
    jaos_model *m = model(4, 3, JAOS_MINIMIZE, zero, lo, hi, rlo, rhi, a, whole);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_INFEASIBLE, jaos_status_of(m));
    double ray[3];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_certificate(m, ray));
    jaos_certificate_report c;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_check_certificate(m, ray, 1e-7, &c));
    TEST_ASSERT_TRUE(c.certified);
    jaos_model_free(m);
}

static void test_two_bounds_of_one_binary_count_once(void)
{
    const double cost[] = {-5.0, -4.0, -3.0, 0.0}, zero[4] = {0.0};
    const double hi[] = {1.0, 1.0, 1.0, 20.0};
    const double rlo[] = {-(double)INFINITY, 0.0, 0.0, 0.0, -(double)INFINITY};
    const double rhi[] = {1.0, (double)INFINITY, (double)INFINITY,
                          (double)INFINITY, 20.0};
    const double a[] = {1.0, 1.0, 0.0, 0.0,
                        -12.0, 0.0, 0.0, 1.0,
                        -15.0, 0.0, 0.0, 1.0,
                        0.0, -14.0, 0.0, 1.0,
                        0.0, 0.0, 10.0, 1.0};
    const bool whole[] = {true, true, true, false};
    jaos_model *m = model(4, 5, JAOS_MINIMIZE, cost, zero, hi, rlo, rhi, a, whole);
    const seen s = solved(m, -5.0);
    TEST_ASSERT_TRUE(s.added >= 1);
    jaos_model_free(m);
}

static void test_a_binary_whose_one_side_empties_a_row_is_fixed(void)
{
    const double cost[] = {-2.0, -1.0, -0.5, -0.5, -0.5}, zero[5] = {0.0};
    const double one[] = {1.0, 1.0, 1.0, 1.0, 1.0};
    const double rlo[] = {1.0, -(double)INFINITY, -(double)INFINITY,
                          -(double)INFINITY};
    const double rhi[] = {1.0, 0.0, 0.0, 1.0};
    const double a[] = {1.0, 1.0, 0.0, 0.0, 0.0,
                        1.0, 0.0, -1.0, 0.0, 0.0,
                        1.0, 0.0, 0.0, -1.0, 0.0,
                        0.0, 0.0, 1.0, 1.0, 1.0};
    const bool whole[] = {true, true, true, true, true};
    jaos_model *m = model(5, 4, JAOS_MINIMIZE, cost, zero, one, rlo, rhi, a, whole);
    const seen s = solved(m, -1.5);
    TEST_ASSERT_TRUE(s.probed >= 1);
    double x[5];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
    TEST_ASSERT_EQUAL_DOUBLE(0.0, x[0]);
    TEST_ASSERT_EQUAL_DOUBLE(1.0, x[1]);
    jaos_model_free(m);
}

static void test_rows_of_implications_keep_their_answer(void)
{
    seen sum = {0};
    int64_t optimal = 0;
    for (uint64_t seed = 1; seed <= 600; seed++)
        compare(random_implications, seed, (int64_t)(seed % 5) + 3, false, &sum,
                &optimal);
    TEST_ASSERT_TRUE(optimal >= 450);
    TEST_ASSERT_TRUE(sum.probed >= 60);
}

static void test_a_column_of_no_cost_in_one_row_leaves_with_its_bounds(void)
{
    const double cost[] = {-1.0, -2.0, -3.0, 0.0}, lo[] = {0.0, 0.0, 0.0, 0.0};
    const double hi[] = {1.0, 1.0, 1.0, 5.0};
    const double rlo[] = {2.0}, rhi[] = {2.0};
    const double a[] = {1.0, 1.0, 1.0, 1.0};
    const bool whole[] = {true, true, true, false};
    jaos_model *m = model(4, 1, JAOS_MINIMIZE, cost, lo, hi, rlo, rhi, a, whole);
    const seen s = solved(m, -5.0);
    TEST_ASSERT_EQUAL_INT64(1, s.lone);
    double x[4];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 2.0, x[0] + x[1] + x[2] + x[3]);
    TEST_ASSERT_TRUE(x[3] >= -1e-9 && x[3] <= 5.0 + 1e-9);
    jaos_model_free(m);
}

static void test_rows_with_a_slack_of_no_cost_keep_their_answer(void)
{
    seen sum = {0};
    int64_t optimal = 0;
    for (uint64_t seed = 1; seed <= 600; seed++)
        compare(random_slacks, seed, (int64_t)(seed % 6) + 3, seed % 7 == 0, &sum,
                &optimal);
    TEST_ASSERT_TRUE(optimal >= 400);
    TEST_ASSERT_TRUE(sum.lone >= 1000);
}

static void test_columns_a_row_ties_to_a_binary_follow_it(void)
{
    const double cost[] = {5.0, 4.0, 0.0, 0.0, 0.0, 0.0}, zero[6] = {0.0};
    const double one[] = {1.0, 1.0, 1.0, 1.0, 1.0, 1.0};
    const double rlo[] = {-INFINITY, -INFINITY, 1.0, 1.0};
    const double rhi[] = {0.0, 0.0, INFINITY, INFINITY};
    const double a[] = {-2.0, 0.0,  1.0, 1.0, 0.0, 0.0,
                        0.0,  -2.0, 0.0, 0.0, 1.0, 1.0,
                        0.0,  0.0,  1.0, 0.0, 1.0, 0.0,
                        0.0,  0.0,  0.0, 1.0, 0.0, 1.0};
    const bool whole[] = {true, true, true, true, true, true};
    jaos_model *m = model(6, 4, JAOS_MINIMIZE, cost, zero, one, rlo, rhi, a, whole);
    const seen s = solved(m, 4.0);
    TEST_ASSERT_EQUAL_INT64(4, s.follow);
    double x[6];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
    const double want[] = {0.0, 1.0, 0.0, 0.0, 1.0, 1.0};
    for (int64_t j = 0; j < 6; j++)
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, want[j], x[j]);
    jaos_model_free(m);
}

static void test_sites_with_columns_that_follow_keep_their_answer(void)
{
    seen sum = {0};
    int64_t optimal = 0;
    for (uint64_t seed = 1; seed <= 1200; seed++)
        compare(random_sites, seed, (int64_t)(seed % 4) + 2, seed % 7 == 0, &sum,
                &optimal);
    TEST_ASSERT_TRUE(optimal >= 700);
    TEST_ASSERT_TRUE(sum.follow >= 700);
}

static void test_an_integer_column_ends_where_no_row_needs_more(void)
{
    const double cost[] = {5.0, 1.0, 2.0, 2.0}, lo[] = {0.0, 0.0, 0.0, 0.0};
    const double hi[] = {INFINITY, 1.0, INFINITY, INFINITY};
    const double rlo[] = {-INFINITY, -INFINITY, 6.0, -INFINITY};
    const double rhi[] = {0.0, 0.0, INFINITY, 9.0};
    const double a[] = {-10.0, 0.0,  1.0, 0.0,
                        0.0,   -4.0, 0.0, 1.0,
                        0.0,   0.0,  1.0, 1.0,
                        0.0,   0.0,  1.0, 1.0};
    const bool whole[] = {true, true, false, false};
    jaos_model *m = model(4, 4, JAOS_MINIMIZE, cost, lo, hi, rlo, rhi, a, whole);
    const seen s = solved(m, 17.0);
    TEST_ASSERT_EQUAL_INT64(1, s.ended);
    double x[4];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.0, x[0]);
    jaos_model_free(m);
}

static void test_a_free_column_of_cost_leaves_through_its_equality_row(void)
{
    const double cost[] = {0.0, 0.0, 0.0, 2.0};
    const double lo[] = {0.0, 0.0, 0.0, -INFINITY};
    const double hi[] = {1.0, 1.0, 2.0, INFINITY};
    const double rlo[] = {-1.0, 4.0}, rhi[] = {-1.0, INFINITY};
    const double a[] = {3.0, 4.0, 6.0, -1.0,
                        2.0, 3.0, 4.0, 0.0};
    const bool whole[] = {true, true, true, false};
    jaos_model *m = model(4, 2, JAOS_MINIMIZE, cost, lo, hi, rlo, rhi, a, whole);
    const seen s = solved(m, 14.0);
    TEST_ASSERT_EQUAL_INT64(1, s.costed);
    double x[4];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 7.0, x[3]);
    jaos_model_free(m);
}

static void test_depots_of_many_units_keep_their_answer(void)
{
    seen sum = {0};
    int64_t optimal = 0;
    for (uint64_t seed = 1; seed <= 1200; seed++)
        compare(random_depots, seed, (int64_t)(seed % 4) + 2, seed % 7 == 0, &sum,
                &optimal);
    TEST_ASSERT_TRUE(optimal >= 700);
    TEST_ASSERT_TRUE(sum.ended >= 700);
    TEST_ASSERT_TRUE(sum.costed >= 600);
}

static jaos_callback_action count_points(const jaos_incumbent *inc, void *user)
{
    (void)inc;
    ++*(int64_t *)user;
    return JAOS_CALLBACK_CONTINUE;
}

static void test_callbacks_keep_every_column_of_the_model(void)
{
    const double cost[] = {4.0, 3.0, 5.0, 2.0, 6.0}, zero[5] = {0.0};
    const double one[] = {1.0, 1.0, 1.0, 1.0, 1.0};
    const double rhs[] = {1.0, 1.0, 1.0};
    const double a[] = {1.0, 1.0, 1.0, 0.0, 0.0,
                        1.0, 1.0, 0.0, 1.0, 0.0,
                        0.0, 0.0, 1.0, 1.0, 1.0};
    const bool whole[] = {true, true, true, true, true};
    jaos_model *m = model(5, 3, JAOS_MINIMIZE, cost, zero, one, rhs, rhs, a, whole);
    int64_t points = 0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_incumbent_callback(m, count_points, &points));
    const seen s = solved(m, 9.0);
    TEST_ASSERT_EQUAL_INT64(0, s.sided);
    TEST_ASSERT_TRUE(points >= 1);
    jaos_model_free(m);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_an_equality_of_two_columns_takes_one_out);
    RUN_TEST(test_the_dearer_of_two_equal_columns_stays_out);
    RUN_TEST(test_a_row_of_one_column_becomes_its_whole_bound);
    RUN_TEST(test_the_reductions_leave_every_answer_alone);
    RUN_TEST(test_a_restart_reduces_the_model_again);
    RUN_TEST(test_routes_with_time_windows_keep_their_answer);
    RUN_TEST(test_a_bound_that_both_values_of_a_binary_leave_holds);
    RUN_TEST(test_gates_over_a_level_keep_their_answer);
    RUN_TEST(test_chains_of_stock_keep_their_answer);
    RUN_TEST(test_rows_over_groups_of_choices_keep_their_answer);
    RUN_TEST(test_a_row_knows_which_binaries_exclude_each_other);
    RUN_TEST(test_an_infeasible_relaxation_keeps_its_ray);
    RUN_TEST(test_two_bounds_of_one_binary_count_once);
    RUN_TEST(test_callbacks_keep_every_column_of_the_model);
    RUN_TEST(test_a_binary_whose_one_side_empties_a_row_is_fixed);
    RUN_TEST(test_rows_of_implications_keep_their_answer);
    RUN_TEST(test_a_column_of_no_cost_in_one_row_leaves_with_its_bounds);
    RUN_TEST(test_rows_with_a_slack_of_no_cost_keep_their_answer);
    RUN_TEST(test_columns_a_row_ties_to_a_binary_follow_it);
    RUN_TEST(test_sites_with_columns_that_follow_keep_their_answer);
    RUN_TEST(test_an_integer_column_ends_where_no_row_needs_more);
    RUN_TEST(test_a_free_column_of_cost_leaves_through_its_equality_row);
    RUN_TEST(test_depots_of_many_units_keep_their_answer);
    return UNITY_END();
}
