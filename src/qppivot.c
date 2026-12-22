/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos_internal.h"
#include "jaos_sys.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

constexpr int64_t QP_DOUBLED_ROWS   = 200;
constexpr int64_t QP_DOUBLED_WORK   = 1000000000;
constexpr int     QP_DOUBLED_BLOCKS = 10;
constexpr double  QP_DOUBLED_REG    = 1e-25;
constexpr double  QP_DOUBLED_TOL    = 1e-9;

typedef struct {
    double hi, lo;
} dd;

static dd dd_of(double a)
{
    return (dd){ a, 0.0 };
}

static dd dd_near(double a, double b)
{
    const double s = a + b;
    return (dd){ s, b - (s - a) };
}

static dd dd_add(dd a, dd b)
{
    const double s = a.hi + b.hi, t = s - a.hi;
    const double e = (a.hi - (s - t)) + (b.hi - t);
    return dd_near(s, e + a.lo + b.lo);
}

static dd dd_neg(dd a)
{
    return (dd){ -a.hi, -a.lo };
}

static dd dd_mul(dd a, dd b)
{
    const double p = a.hi * b.hi;
    const double e = jm_two_product_residue(a.hi, b.hi, p);
    return dd_near(p, e + a.hi * b.lo + a.lo * b.hi);
}

static dd dd_div(dd a, dd b)
{
    const double q = a.hi / b.hi;
    const dd r = dd_add(a, dd_neg(dd_mul(dd_of(q), b)));
    return dd_near(q, r.hi / b.hi);
}

typedef struct {
    jaos_model *m;
    int64_t nr, nc;
    int8_t *col, *row;
    dd *s, *y, *x, *act, *d;
    int64_t work;
} qpp;

static void qpp_free(qpp *q)
{
    free(q->col);
    free(q->row);
    free(q->s);
    free(q->y);
    free(q->x);
    free(q->act);
    free(q->d);
}

static bool qpp_suits(const jaos_model *m)
{
    if (m->num_row > QP_DOUBLED_ROWS || m->q_nz > 0 || m->col_quad == nullptr ||
        jm_model_has_integer(m) || jm_model_has_conic(m))
        return false;
    for (int64_t j = 0; j < m->num_col; j++)
        if (m->col_quad[j] == 0.0 && m->col_lower[j] < m->col_upper[j])
            return false;
    return true;
}

static double qpp_side(double lo, double up, int8_t at)
{
    return at < 0 ? lo : up;
}

static bool qpp_solve(qpp *q)
{
    const jaos_model *const m = q->m;
    const int64_t nr = q->nr;
    const double sigma = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    dd *const s = q->s, *const y = q->y;
    memset(s, 0, (size_t)(nr * nr) * sizeof *s);
    for (int64_t i = 0; i < nr; i++)
        y[i] = q->row[i] == 0
            ? dd_of(0.0)
            : dd_of(qpp_side(m->row_lower[i], m->row_upper[i], q->row[i]));
    for (int64_t j = 0; j < q->nc; j++) {
        const int64_t p0 = m->a_start[j], p1 = m->a_start[j + 1];
        const dd inv = q->col[j] == 0
            ? dd_div(dd_of(1.0), dd_of(sigma * m->col_quad[j])) : dd_of(0.0);
        const dd at = q->col[j] == 0
            ? dd_mul(dd_of(-sigma * m->col_cost[j]), inv)
            : dd_of(qpp_side(m->col_lower[j], m->col_upper[j], q->col[j]));
        for (int64_t p = p0; p < p1; p++) {
            const int64_t i = m->a_index[p];
            if (q->row[i] == 0)
                continue;
            const dd v = dd_of(m->a_value[p]);
            y[i] = dd_add(y[i], dd_neg(dd_mul(v, at)));
            if (q->col[j] != 0)
                continue;
            const dd vi = dd_mul(v, inv);
            for (int64_t r = p0; r < p1; r++) {
                const int64_t k = m->a_index[r];
                if (k <= i && q->row[k] != 0)
                    s[i * nr + k] = dd_add(s[i * nr + k],
                                           dd_mul(vi, dd_of(m->a_value[r])));
            }
        }
        q->work += (p1 - p0) * (p1 - p0 + 1);
    }
    double most = 0.0;
    for (int64_t i = 0; i < nr; i++)
        if (s[i * nr + i].hi > most)
            most = s[i * nr + i].hi;
    const dd reg = dd_of(QP_DOUBLED_REG * (most > 0.0 ? most : 1.0));
    for (int64_t i = 0; i < nr; i++)
        s[i * nr + i] = q->row[i] == 0 ? dd_of(1.0)
                                       : dd_add(s[i * nr + i], reg);
    for (int64_t k = 0; k < nr; k++) {
        const dd piv = s[k * nr + k];
        if (!(piv.hi > 0.0) || !isfinite(piv.hi))
            return false;
        for (int64_t i = k + 1; i < nr; i++) {
            const dd a = s[i * nr + k];
            if (a.hi == 0.0)
                continue;
            const dd f = dd_div(a, piv);
            for (int64_t j = k + 1; j <= i; j++)
                if (s[j * nr + k].hi != 0.0)
                    s[i * nr + j] = dd_add(s[i * nr + j],
                                           dd_neg(dd_mul(f, s[j * nr + k])));
            y[i] = dd_add(y[i], dd_neg(dd_mul(f, y[k])));
            q->work += 4 * (i - k);
        }
        q->work += nr - k;
    }
    for (int64_t k = nr; k-- > 0;) {
        for (int64_t i = k + 1; i < nr; i++)
            if (s[i * nr + k].hi != 0.0)
                y[k] = dd_add(y[k], dd_neg(dd_mul(s[i * nr + k], y[i])));
        y[k] = dd_div(y[k], s[k * nr + k]);
    }
    q->work += 2 * nr * nr;

    for (int64_t i = 0; i < nr; i++)
        q->act[i] = dd_of(0.0);
    for (int64_t j = 0; j < q->nc; j++) {
        const dd c = dd_of(sigma * m->col_cost[j]);
        const dd h = dd_of(m->col_quad[j] == 0.0 ? 0.0 : sigma * m->col_quad[j]);
        dd ay = dd_of(0.0);
        for (int64_t p = m->a_start[j]; p < m->a_start[j + 1]; p++)
            ay = dd_add(ay, dd_mul(dd_of(m->a_value[p]), y[m->a_index[p]]));
        q->x[j] = q->col[j] == 0
            ? dd_div(dd_add(ay, dd_neg(c)), h)
            : dd_of(qpp_side(m->col_lower[j], m->col_upper[j], q->col[j]));
        q->d[j] = dd_add(dd_add(c, dd_mul(h, q->x[j])), dd_neg(ay));
        for (int64_t p = m->a_start[j]; p < m->a_start[j + 1]; p++)
            q->act[m->a_index[p]] = dd_add(q->act[m->a_index[p]],
                                           dd_mul(dd_of(m->a_value[p]), q->x[j]));
    }
    q->work += 4 * m->num_nz + nr;
    return true;
}

static int8_t qpp_want(double lo, double up, int8_t at, double v, double d,
                       double scale)
{
    if (at == 0) {
        const double tol = QP_DOUBLED_TOL * (1.0 + fabs(v));
        return v < lo - tol ? -1 : v > up + tol ? 1 : 0;
    }
    return lo < up && at * d > QP_DOUBLED_TOL * (1.0 + scale) ? 0 : at;
}

static int64_t qpp_turn(qpp *q, bool all, bool count)
{
    const jaos_model *const m = q->m;
    int64_t bad = 0;
    for (int64_t k = q->nc + q->nr; k-- > 0;) {
        const bool is_row = k >= q->nc;
        const int64_t i = is_row ? k - q->nc : k;
        int8_t *const at = is_row ? &q->row[i] : &q->col[i];
        const int8_t to = is_row
            ? qpp_want(m->row_lower[i], m->row_upper[i], *at, q->act[i].hi,
                       q->y[i].hi, 0.0)
            : qpp_want(m->col_lower[i], m->col_upper[i], *at, q->x[i].hi,
                       q->d[i].hi, fabs(m->col_cost[i]));
        if (to == *at)
            continue;
        bad++;
        if (count)
            continue;
        *at = to;
        if (!all)
            break;
    }
    return bad;
}

static double plain(double v)
{
    return v == 0.0 ? 0.0 : v;
}

static jaos_basis_status status_at(double lo, double up, int8_t at)
{
    return at < 0 ? JAOS_BASIS_AT_LOWER
         : at > 0 ? JAOS_BASIS_AT_UPPER
         : isinf(lo) && isinf(up) ? JAOS_BASIS_FREE : JAOS_BASIS_BASIC;
}

static bool qpp_publish(qpp *q)
{
    jaos_model *const m = q->m;
    const double sigma = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    if (jm_model_ensure_solution_arrays(m) != JAOS_OK)
        return false;
    memset(m->sol_farkas, 0, (size_t)m->num_row * sizeof(double));
    memset(m->sol_ray, 0, (size_t)m->num_col * sizeof(double));
    memset(m->sol_row, 0, (size_t)m->num_row * sizeof(double));
    for (int64_t j = 0; j < q->nc; j++) {
        m->sol_col[j] = plain(fmin(fmax(q->x[j].hi, m->col_lower[j]),
                                   m->col_upper[j]));
        m->sol_redcost[j] = q->col[j] == 0 ? 0.0 : plain(sigma * q->d[j].hi);
        m->sol_col_status[j] = status_at(m->col_lower[j], m->col_upper[j],
                                         q->col[j]);
    }
    for (int64_t i = 0; i < q->nr; i++) {
        m->sol_row[i] = plain(q->act[i].hi);
        m->sol_dual[i] = q->row[i] == 0 ? 0.0 : plain(sigma * q->y[i].hi);
        m->sol_row_status[i] = status_at(m->row_lower[i], m->row_upper[i],
                                         q->row[i]);
    }
    jaos_check_report ck = {};
    if (jaos_check_solution(m, m->sol_col, m->sol_dual, jm_primal_tolerance(m),
                            &ck) != JAOS_OK ||
        !ck.primal_feasible || !ck.dual_feasible)
        return false;
    m->solve_status = JAOS_SOLVE_OPTIMAL;
    m->err[0] = '\0';
    jm_model_publish_objective(m);
    m->sol_basis_ok = jm_model_basis_count_ok(m);
    if (m->sol_basis_ok)
        (void)jm_model_remember_basis(m);
    return true;
}

jaos_status jm_qp_pivot(jaos_model *m)
{
    if (!qpp_suits(m))
        return JAOS_OK;
    const double t0 = jm_monotonic_seconds();
    const double left = m->cfg.time_limit > 0.0
        ? m->cfg.time_limit - m->solve_time : INFINITY;
    int64_t room = QP_DOUBLED_WORK;
    if (m->cfg.work_limit > 0 && m->cfg.work_limit - m->solve_work < room)
        room = m->cfg.work_limit - m->solve_work;
    qpp q = { .m = m, .nr = m->num_row, .nc = m->num_col };
    const int64_t nr = q.nr > 0 ? q.nr : 1, nc = q.nc > 0 ? q.nc : 1;
    q.col = jm_calloc_array(nc, sizeof *q.col);
    q.row = jm_calloc_array(nr, sizeof *q.row);
    q.s = jm_alloc_array(nr * nr, sizeof *q.s);
    q.y = jm_alloc_array(nr, sizeof *q.y);
    q.act = jm_alloc_array(nr, sizeof *q.act);
    q.x = jm_alloc_array(nc, sizeof *q.x);
    q.d = jm_alloc_array(nc, sizeof *q.d);
    if (q.col == nullptr || q.row == nullptr || q.s == nullptr ||
        q.y == nullptr || q.act == nullptr || q.x == nullptr || q.d == nullptr) {
        qpp_free(&q);
        return JAOS_ERR_OUT_OF_MEMORY;
    }
    for (int64_t j = 0; j < q.nc; j++)
        q.col[j] = m->col_lower[j] >= m->col_upper[j] ? -1 : 0;
    for (int64_t i = 0; i < q.nr; i++)
        q.row[i] = m->row_lower[i] >= m->row_upper[i] ? -1 : 0;
    int64_t rounds = 0, fewest = INT64_MAX, bad = -1;
    int blocks = 0;
    while (q.work < room && jm_monotonic_seconds() - t0 < left) {
        rounds++;
        if (!qpp_solve(&q))
            break;
        bad = qpp_turn(&q, true, true);
        if (bad == 0)
            break;
        if (bad < fewest) {
            fewest = bad;
            blocks = QP_DOUBLED_BLOCKS;
        } else {
            blocks -= blocks > 0;
        }
        (void)qpp_turn(&q, blocks > 0, false);
    }
    const bool done = bad == 0 && qpp_publish(&q);
    m->solve_work += q.work;
    m->solve_time += jm_monotonic_seconds() - t0;
    jm_log(m, JAOS_LOG_SUMMARY, "principal pivoting in doubled precision: %s "
           "after %lld rounds and %lld work units",
           done ? "an optimum the checker passes"
           : bad == 0 ? "the checker refuses its point" : "no optimum",
           (long long)rounds, (long long)q.work);
    if (!done)
        m->solve_status = JAOS_SOLVE_NUMERICAL_ERROR;
    qpp_free(&q);
    return JAOS_OK;
}
