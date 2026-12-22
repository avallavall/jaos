/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos_internal.h"

#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

constexpr int64_t CHECK_CURVE_BLOCK = 3000;

static double max2(double a, double b)
{
    if (isnan(a) || isnan(b))
        return INFINITY;
    return a > b ? a : b;
}

static double interval_violation(double v, double lo, double hi)
{
    double viol = 0.0;
    if (isfinite(lo))
        viol = max2(viol, lo - v);
    if (isfinite(hi))
        viol = max2(viol, v - hi);
    return viol;
}

typedef struct {
    double dual_obj, dual_objc;
    double pos, posc, neg, negc;

    double pos_model, pos_modelc, neg_model, neg_modelc;

    double dropped_max;
    int64_t dropped_n;

    double certified;

    int64_t rays;
} dual_acc;

static double acc_value(double sum, double comp)
{
    return (isfinite(sum) && isfinite(comp)) ? sum + comp : sum;
}

static double acc_difference(double sum_a, double comp_a,
                             double sum_b, double comp_b)
{
    if (!(isfinite(sum_a) && isfinite(comp_a) &&
          isfinite(sum_b) && isfinite(comp_b)))
        return sum_a - sum_b;
    return (sum_a - sum_b) + (comp_a - comp_b);
}

static double two_sum_residue(double a, double b, double s)
{
    if (!isfinite(s))
        return 0.0;
    const double bb = s - a;
    return (a - (s - bb)) + (b - bb);
}

static void split_term(double t, double e, double *pos, double *posc,
                       double *neg, double *negc)
{
    const double v = t + e;
    if (v > 0.0 || (v == 0.0 && t > 0.0)) {
        jm_obj_add(pos, posc, t);
        if (e != 0.0)
            jm_obj_add(pos, posc, e);
    } else {
        jm_obj_add(neg, negc, -t);
        if (e != 0.0)
            jm_obj_add(neg, negc, -e);
    }
}

static void add_product(double *sum, double *comp, double a, double b)
{
    const double p = a * b;
    const double e = jm_two_product_residue(a, b, p);
    jm_obj_add(sum, comp, p);
    if (e != 0.0)
        jm_obj_add(sum, comp, e);
}

static double bound_term(double w, double v, double b, double *e)
{
    const double dv = v - b;
    const double dve = two_sum_residue(v, -b, dv);
    const double t = w * dv;

    if (!isfinite(t)) {
        *e = 0.0;
        return t;
    }
    *e = jm_two_product_residue(w, dv, t);
    if (dve != 0.0)
        *e += w * dve;
    return t;
}

static void note_dropped(dual_acc *a, double w)
{
    a->dropped_n++;
    if (fabs(w) > a->dropped_max)
        a->dropped_max = fabs(w);
}

static void curved_term(dual_acc *a, double v, double lo, double hi,
                        double w, double q)
{
    double s = -w / q;
    if (s < lo - v)
        s = lo - v;
    if (s > hi - v)
        s = hi - v;
    double charge = -(w * s + 0.5 * q * s * s);
    if (!(charge > 0.0))
        charge = 0.0;
    add_product(&a->dual_obj, &a->dual_objc, w, v);
    jm_obj_add(&a->dual_obj, &a->dual_objc, -charge);
    jm_obj_add(&a->pos, &a->posc, charge);
}

static double certified_step(const jaos_model *m, int64_t j, double dir,
                             const double *act)
{

    assert(!isfinite(dir < 0.0 ? m->col_lower[j] : m->col_upper[j]));
    double t = HUGE_VAL;
    for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++) {
        int64_t i = m->a_index[k];

        const double per_t = m->a_value[k] * dir;
        if (per_t == 0.0)
            continue;

        double room, limit;
        if (per_t > 0.0) {
            if (!isfinite(m->row_upper[i]))
                continue;
            room = m->row_upper[i] - act[i];
            limit = (room > 0.0 ? room : 0.0) / per_t;
        } else {
            if (!isfinite(m->row_lower[i]))
                continue;
            room = act[i] - m->row_lower[i];
            limit = (room > 0.0 ? room : 0.0) / -per_t;
        }
        if (limit < t)
            t = limit;
    }

    assert(t >= 0.0);
    return t;
}

constexpr int64_t IMPLIED_ROUNDS = 64;

static void implied_bounds(const jaos_model *m, double *cl, double *cu,
                           double *lo_sum, double *lo_comp,
                           double *up_sum, double *up_comp,
                           int64_t *lo_inf, int64_t *up_inf)
{
    const int64_t nr = m->num_row, nc = m->num_col;

    for (int64_t j = 0; j < nc; j++) {
        cl[j] = m->col_lower[j];
        cu[j] = m->col_upper[j];
    }

    for (int64_t pass = 0; pass < IMPLIED_ROUNDS; pass++) {
    bool moved = false;

    for (int64_t i = 0; i < nr; i++) {
        lo_sum[i] = 0.0;
        lo_comp[i] = 0.0;
        up_sum[i] = 0.0;
        up_comp[i] = 0.0;
        lo_inf[i] = 0;
        up_inf[i] = 0;
    }

    for (int64_t j = 0; j < nc; j++) {
        const double xl = cl[j], xu = cu[j];
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++) {
            const int64_t i = m->a_index[k];
            const double aij = m->a_value[k];
            const double t_lo = aij > 0.0 ? xl : xu;
            const double t_up = aij > 0.0 ? xu : xl;
            if (isfinite(t_lo)) {
                const double p = aij * t_lo;
                const double e = jm_two_product_residue(aij, t_lo, p);
                jm_obj_add(&lo_sum[i], &lo_comp[i], p);
                if (e != 0.0)
                    jm_obj_add(&lo_sum[i], &lo_comp[i], e);
            } else {
                lo_inf[i]++;
            }
            if (isfinite(t_up)) {
                const double p = aij * t_up;
                const double e = jm_two_product_residue(aij, t_up, p);
                jm_obj_add(&up_sum[i], &up_comp[i], p);
                if (e != 0.0)
                    jm_obj_add(&up_sum[i], &up_comp[i], e);
            } else {
                up_inf[i]++;
            }
        }
    }

    for (int64_t j = 0; j < nc; j++) {
        const bool want_lo = !isfinite(cl[j]), want_up = !isfinite(cu[j]);
        if (!want_lo && !want_up)
            continue;

        const double xl = cl[j], xu = cu[j];
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++) {
            const int64_t i = m->a_index[k];
            const double aij = m->a_value[k];
            if (aij == 0.0)
                continue;

            const double t_lo = aij > 0.0 ? xl : xu;
            const double t_up = aij > 0.0 ? xu : xl;
            const bool rest_lo_finite =
                lo_inf[i] == (isfinite(t_lo) ? 0 : 1);
            const bool rest_up_finite =
                up_inf[i] == (isfinite(t_up) ? 0 : 1);

            const double own_lo = isfinite(t_lo) ? aij * t_lo : 0.0;
            const double own_up = isfinite(t_up) ? aij * t_up : 0.0;
            const double own_lo_e = isfinite(t_lo)
                ? jm_two_product_residue(aij, t_lo, own_lo) : 0.0;
            const double own_up_e = isfinite(t_up)
                ? jm_two_product_residue(aij, t_up, own_up) : 0.0;
            const double rest_lo =
                acc_difference(lo_sum[i], lo_comp[i], own_lo, own_lo_e);
            const double rest_up =
                acc_difference(up_sum[i], up_comp[i], own_up, own_up_e);

            if (rest_lo_finite && isfinite(m->row_upper[i])) {
                const double lim = (m->row_upper[i] - rest_lo) / aij;
                if (!isfinite(lim)) {

                } else if (aij > 0.0) {
                    if (want_up && lim < cu[j]) {
                        cu[j] = lim;
                        moved = true;
                    }
                } else if (want_lo && lim > cl[j]) {
                    cl[j] = lim;
                    moved = true;
                }
            }
            if (rest_up_finite && isfinite(m->row_lower[i])) {
                const double lim = (m->row_lower[i] - rest_up) / aij;
                if (!isfinite(lim)) {

                } else if (aij > 0.0) {
                    if (want_lo && lim > cl[j]) {
                        cl[j] = lim;
                        moved = true;
                    }
                } else if (want_up && lim < cu[j]) {
                    cu[j] = lim;
                    moved = true;
                }
            }
        }
    }

    if (!moved)
        break;
    }

#ifndef NDEBUG
    for (int64_t j = 0; j < nc; j++) {
        assert(cl[j] >= m->col_lower[j]);
        assert(cu[j] <= m->col_upper[j]);
    }
#endif
}

jaos_status jm_implied_bounds(const jaos_model *m, double *cl, double *cu)
{
    const int64_t nr = m->num_row > 0 ? m->num_row : 1;
    double *s = jm_alloc_array(4 * nr, sizeof *s);
    int64_t *n = jm_alloc_array(2 * nr, sizeof *n);
    if (s == nullptr || n == nullptr) {
        free(s);
        free(n);
        return JAOS_ERR_OUT_OF_MEMORY;
    }
    implied_bounds(m, cl, cu, s, s + nr, s + 2 * nr, s + 3 * nr, n, n + nr);
    free(s);
    free(n);
    return JAOS_OK;
}

static double sign_condition(double v, double lo, double hi, double w,
                             double q, double tol, double scale, double wtol,
                             dual_acc *a, bool lo_implied, bool hi_implied)
{
    double window = tol * scale;
    bool at_lo = isfinite(lo) && v <= lo + window;
    bool at_hi = isfinite(hi) && v >= hi - window;

    bool negligible = fabs(w) <= wtol;
    const bool curved = q > 0.0 && !(v < lo) && !(v > hi);

    if (w > 0.0) {
        if (!isfinite(lo)) {
            if (curved)
                curved_term(a, v, lo, hi, w, q);
            else
                note_dropped(a, w);
            return negligible ? 0.0 : w;
        }
        double e;
        const double t = bound_term(w, v, lo, &e);
        if (curved) {
            curved_term(a, v, lo, hi, w, q);
        } else {
            const double c = w * lo;
            jm_obj_add(&a->dual_obj, &a->dual_objc, c);
            const double ce = jm_two_product_residue(w, lo, c);
            if (ce != 0.0)
                jm_obj_add(&a->dual_obj, &a->dual_objc, ce);
            split_term(t, e, &a->pos, &a->posc, &a->neg, &a->negc);
        }
        if (!lo_implied)
            split_term(t, e, &a->pos_model, &a->pos_modelc,
                       &a->neg_model, &a->neg_modelc);
        return (negligible || at_lo) ? 0.0 : w;
    }
    if (w < 0.0) {
        if (!isfinite(hi)) {
            if (curved)
                curved_term(a, v, lo, hi, w, q);
            else
                note_dropped(a, w);
            return negligible ? 0.0 : -w;
        }
        double e;
        const double t = bound_term(w, v, hi, &e);
        if (curved) {
            curved_term(a, v, lo, hi, w, q);
        } else {
            const double c = w * hi;
            jm_obj_add(&a->dual_obj, &a->dual_objc, c);
            const double ce = jm_two_product_residue(w, hi, c);
            if (ce != 0.0)
                jm_obj_add(&a->dual_obj, &a->dual_objc, ce);
            split_term(t, e, &a->pos, &a->posc, &a->neg, &a->negc);
        }
        if (!hi_implied)
            split_term(t, e, &a->pos_model, &a->pos_modelc,
                       &a->neg_model, &a->neg_modelc);
        return (negligible || at_hi) ? 0.0 : -w;
    }
    return 0.0;
}

static double cone_distance(const jaos_model *m, int64_t k, const double *v,
                            bool by_col, double sign)
{
    const int64_t b = m->cone_start[k], e = m->cone_start[k + 1];
    if (m->cone_type[k] == JAOS_CONE_EXPONENTIAL) {
        double s[3], most = 1.0;
        for (int64_t t = 0; t < 3; t++) {
            s[t] = sign * v[by_col ? m->cone_col[b + t] : b + t];
            most = fmax(most, fabs(s[t]));
        }
        return jm_exp_distance(s, !by_col) / most;
    }
    const double at0 = sign * v[by_col ? m->cone_col[b] : b];
    const double at1 = sign * v[by_col ? m->cone_col[b + 1 < e ? b + 1 : b]
                                       : (b + 1 < e ? b + 1 : b)];
    double head = at0, rest = 0.0, size = fabs(at0);
    int64_t from = b + 1;
    if (m->cone_type[k] == JAOS_CONE_ROTATED) {
        constexpr double RT = 0.70710678118654752440;
        head = (at0 + at1) * RT;
        const double u = (at0 - at1) * RT;
        rest = u * u;
        from = b + 2;
        if (fabs(at1) > size)
            size = fabs(at1);
    }
    for (int64_t t = from; t < e; t++) {
        const double x = sign * v[by_col ? m->cone_col[t] : t];
        rest += x * x;
        if (fabs(x) > size)
            size = fabs(x);
    }
    const double gap = sqrt(rest) - head;
    return (gap > 0.0 ? gap : 0.0) / (size > 1.0 ? size : 1.0);
}

static jaos_status check_answer(const jaos_model *m, const double *col_value,
                                const double *row_dual,
                                const double *cone_dual, double tol,
                                jaos_check_report *out);

jaos_status jaos_check_solution(const jaos_model *m,
    const double *col_value, const double *row_dual, double tol,
    jaos_check_report *out)
{
    return check_answer(m, col_value, row_dual, nullptr, tol, out);
}

jaos_status jaos_check_conic_solution(const jaos_model *m,
    const double *col_value, const double *row_dual, const double *cone_dual,
    double tol, jaos_check_report *out)
{
    if (m == nullptr || (m->num_cone > 0 && cone_dual == nullptr))
        return JAOS_ERR_INVALID_INPUT;
    return check_answer(m, col_value, row_dual, cone_dual, tol, out);
}

static jaos_status check_answer(const jaos_model *m, const double *col_value,
                                const double *row_dual,
                                const double *cone_dual, double tol,
                                jaos_check_report *out)
{
    if (m == nullptr || out == nullptr)
        return JAOS_ERR_INVALID_INPUT;
    if (!(isfinite(tol) && tol >= 0.0))
        return JAOS_ERR_INVALID_INPUT;
    if (m->num_col > 0 && col_value == nullptr)
        return JAOS_ERR_INVALID_INPUT;
    for (int64_t j = 0; j < m->num_col; j++)
        if (isnan(col_value[j]))
            return JAOS_ERR_INVALID_INPUT;
    if (row_dual != nullptr) {
        const int64_t members =
            cone_dual != nullptr && m->num_cone > 0 ? m->cone_start[m->num_cone]
                                                    : 0;
        bool none = m->num_row + members > 0;
        for (int64_t i = 0; none && i < m->num_row; i++)
            none = isnan(row_dual[i]);
        for (int64_t t = 0; none && t < members; t++)
            none = isnan(cone_dual[t]);
        if (none) {
            row_dual = nullptr;
            cone_dual = nullptr;
        }
    }
    if (row_dual != nullptr)
        for (int64_t i = 0; i < m->num_row; i++)
            if (isnan(row_dual[i]))
                return JAOS_ERR_INVALID_INPUT;
    if (cone_dual != nullptr && m->num_cone > 0)
        for (int64_t t = 0; t < m->cone_start[m->num_cone]; t++)
            if (isnan(cone_dual[t]))
                return JAOS_ERR_INVALID_INPUT;

    memset(out, 0, sizeof *out);

    double *acts = jm_calloc_array(m->num_row, sizeof(double));
    double *actc = jm_calloc_array(m->num_row, sizeof(double));

    double *traffics = jm_calloc_array(m->num_row, sizeof(double));
    double *trafficc = jm_calloc_array(m->num_row, sizeof(double));

    double *qx = nullptr, *qxc = nullptr;
    const bool has_q = m->col_quad != nullptr || m->q_nz > 0;
    if (has_q) {
        qx = jm_calloc_array(m->num_col > 0 ? m->num_col : 1, sizeof(double));
        qxc = jm_calloc_array(m->num_col > 0 ? m->num_col : 1, sizeof(double));
    }
    if (acts == nullptr || actc == nullptr ||
        traffics == nullptr || trafficc == nullptr ||
        (has_q && (qx == nullptr || qxc == nullptr))) {
        free(acts);
        free(actc);
        free(traffics);
        free(trafficc);
        free(qx);
        free(qxc);
        return JAOS_ERR_OUT_OF_MEMORY;
    }
    if (has_q) {

        for (int64_t j = 0; j < m->num_col; j++) {
            if (m->col_quad != nullptr && m->col_quad[j] != 0.0) {
                const double q = m->col_quad[j], x = col_value[j];
                const double t = q * x;
                jm_obj_add(&qx[j], &qxc[j], t);
                const double e = jm_two_product_residue(q, x, t);
                if (e != 0.0)
                    jm_obj_add(&qx[j], &qxc[j], e);
            }
        }
        for (int64_t j = 0; m->q_start != nullptr && j < m->num_col; j++)
            for (int64_t p = m->q_start[j]; p < m->q_start[j + 1]; p++) {
                const int64_t i = m->q_index[p];
                const double q = m->q_value[p];
                double t = q * col_value[j];
                jm_obj_add(&qx[i], &qxc[i], t);
                double e = jm_two_product_residue(q, col_value[j], t);
                if (e != 0.0)
                    jm_obj_add(&qx[i], &qxc[i], e);
                t = q * col_value[i];
                jm_obj_add(&qx[j], &qxc[j], t);
                e = jm_two_product_residue(q, col_value[i], t);
                if (e != 0.0)
                    jm_obj_add(&qx[j], &qxc[j], e);
            }
        for (int64_t j = 0; j < m->num_col; j++)
            qx[j] = acc_value(qx[j], qxc[j]);
    }
    for (int64_t j = 0; j < m->num_col; j++) {
        const double xj = col_value[j];
        if (xj == 0.0)
            continue;
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++) {
            const int64_t i = m->a_index[k];
            const double t = m->a_value[k] * xj;
            const double e = jm_two_product_residue(m->a_value[k], xj, t);
            jm_obj_add(&acts[i], &actc[i], t);
            if (e != 0.0)
                jm_obj_add(&acts[i], &actc[i], e);

            jm_obj_add(&traffics[i], &trafficc[i], fabs(t));
        }
    }
    for (int64_t i = 0; m->rq_start != nullptr && i < m->num_row; i++)
        for (int64_t p = m->rq_start[i]; p < m->rq_start[i + 1]; p++) {
            const double h = (m->rq_i[p] == m->rq_j[p] ? 0.5 : 1.0) *
                             m->rq_v[p] * col_value[m->rq_i[p]];
            const double xj = col_value[m->rq_j[p]];
            const double t = h * xj;
            jm_obj_add(&acts[i], &actc[i], t);
            const double e = jm_two_product_residue(h, xj, t);
            if (e != 0.0)
                jm_obj_add(&acts[i], &actc[i], e);
            jm_obj_add(&traffics[i], &trafficc[i], fabs(t));
        }
    for (int64_t i = 0; i < m->num_row; i++) {
        acts[i] = acc_value(acts[i], actc[i]);
        traffics[i] = acc_value(traffics[i], trafficc[i]);
    }
    free(actc);
    free(trafficc);

    const double *const act = acts;
    const double *const traffic = traffics;

    double col_viol = 0.0, row_viol = 0.0, row_viol_rel = 0.0;
    double primal_obj = m->obj_offset, primal_objc = 0.0;
    for (int64_t j = 0; j < m->num_col; j++) {
        double cv = interval_violation(col_value[j], m->col_lower[j],
                                       m->col_upper[j]);
        if (m->col_semi != nullptr && m->col_semi[j] &&
            m->col_lower[j] > 0.0 && fabs(col_value[j]) < cv)
            cv = fabs(col_value[j]);
        col_viol = max2(col_viol, cv);
        const double c = m->col_cost[j], x = col_value[j];

        const double t = c * x;
        jm_obj_add(&primal_obj, &primal_objc, t);
        const double e = jm_two_product_residue(c, x, t);
        if (e != 0.0)
            jm_obj_add(&primal_obj, &primal_objc, e);
        if (qx != nullptr && qx[j] != 0.0) {
            const double h = 0.5 * qx[j];
            const double tq = h * x;
            jm_obj_add(&primal_obj, &primal_objc, tq);
            const double eq = jm_two_product_residue(h, x, tq);
            if (eq != 0.0)
                jm_obj_add(&primal_obj, &primal_objc, eq);
        }
    }

    const double pobj = acc_value(primal_obj, primal_objc);
    for (int64_t i = 0; i < m->num_row; i++) {
        double viol = interval_violation(act[i], m->row_lower[i],
                                         m->row_upper[i]);
        if (m->row_ind_col != nullptr && m->row_ind_col[i] >= 0 &&
            fabs(col_value[m->row_ind_col[i]] - (double)m->row_ind_val[i]) >
                0.5)
            viol = 0.0;
        row_viol = max2(row_viol, viol);

        row_viol_rel = max2(row_viol_rel,
                            viol / max2(1.0, traffic[i]));
    }

    double int_viol = 0.0;
    if (m->col_integer != nullptr)
        for (int64_t j = 0; j < m->num_col; j++)
            if (m->col_integer[j]) {
                const double f = fabs(col_value[j] - jm_round(col_value[j]));
                int_viol = max2(int_viol, f);
            }
    for (int64_t k = 0; k < m->num_sos; k++) {
        const int64_t b = m->sos_start[k], e = m->sos_start[k + 1];
        double total = 0.0, best = 0.0;
        for (int64_t t = b; t < e; t++)
            total += fabs(col_value[m->sos_col[t]]);
        for (int64_t t = b; t < e; t++) {
            double here = fabs(col_value[m->sos_col[t]]);
            if (m->sos_type[k] == 2 && t + 1 < e)
                here += fabs(col_value[m->sos_col[t + 1]]);
            if (here > best)
                best = here;
        }
        int_viol = max2(int_viol, total - best);
    }
    out->max_integrality_violation = int_viol;

    double cone_viol = 0.0;
    for (int64_t k = 0; k < m->num_cone; k++)
        cone_viol = max2(cone_viol, cone_distance(m, k, col_value, true, 1.0));
    out->max_cone_violation = cone_viol;

    out->max_col_violation = col_viol;
    out->max_row_violation = row_viol;
    out->max_row_violation_relative = row_viol_rel;
    out->primal_objective = pobj;
    out->primal_feasible = col_viol <= tol && row_viol_rel <= tol &&
                           int_viol <= tol && cone_viol <= tol;

    if (row_dual != nullptr && !jm_model_has_integer(m) &&
        (m->num_cone == 0 || cone_dual != nullptr)) {
        const double sigma = (m->sense == JAOS_MAXIMIZE) ? -1.0 : 1.0;
        double dual_viol = 0.0, dual_viol_rel = 0.0;
        dual_acc a = {0};
        a.dual_obj = sigma * m->obj_offset;

        double *icl = jm_calloc_array(m->num_col, sizeof(double));
        double *icu = jm_calloc_array(m->num_col, sizeof(double));

        double *rlo = jm_calloc_array(m->num_row, sizeof(double));
        double *rloc = jm_calloc_array(m->num_row, sizeof(double));
        double *rup = jm_calloc_array(m->num_row, sizeof(double));
        double *rupc = jm_calloc_array(m->num_row, sizeof(double));
        int64_t *rli = jm_calloc_array(m->num_row, sizeof(int64_t));
        int64_t *rui = jm_calloc_array(m->num_row, sizeof(int64_t));
        const bool implied = icl != nullptr && icu != nullptr &&
                             rlo != nullptr && rloc != nullptr &&
                             rup != nullptr && rupc != nullptr &&
                             rli != nullptr && rui != nullptr &&
                             m->row_ind_col == nullptr && m->rq_nz == 0;
        if (implied)
            implied_bounds(m, icl, icu, rlo, rloc, rup, rupc, rli, rui);

        for (int64_t i = 0; i < m->num_row; i++) {
            double rl = m->row_lower[i], ru = m->row_upper[i];
            bool rl_imp = false, ru_imp = false;
            if (m->row_ind_col != nullptr && m->row_ind_col[i] >= 0 &&
                fabs(col_value[m->row_ind_col[i]] -
                     (double)m->row_ind_val[i]) > 0.5) {
                rl = -INFINITY;
                ru = INFINITY;
            }
            if (implied) {
                if (!isfinite(rl) && rli[i] == 0) {
                    rl = acc_value(rlo[i], rloc[i]);
                    rl_imp = true;
                }
                if (!isfinite(ru) && rui[i] == 0) {
                    ru = acc_value(rup[i], rupc[i]);
                    ru_imp = true;
                }
            }
            const double yv =
                sign_condition(act[i], rl, ru, sigma * row_dual[i], 0.0,
                               tol, max2(1.0, traffic[i]), tol, &a,
                               rl_imp, ru_imp);
            dual_viol = max2(dual_viol, yv);
            dual_viol_rel = max2(dual_viol_rel, yv);
        }

        double *gq_rows = nullptr, *gq_rowsc = nullptr, *gq_size = nullptr;
        if (m->rq_nz > 0 || m->num_cone > 0) {
            gq_rows = jm_calloc_array(m->num_col > 0 ? m->num_col : 1,
                                      sizeof *gq_rows);
            gq_rowsc = jm_calloc_array(m->num_col > 0 ? m->num_col : 1,
                                       sizeof *gq_rowsc);
            gq_size = jm_calloc_array(m->num_col > 0 ? m->num_col : 1,
                                      sizeof *gq_size);
            if (gq_rows == nullptr || gq_rowsc == nullptr ||
                gq_size == nullptr) {
                free(gq_rows);
                free(gq_rowsc);
                free(gq_size);
                free(icl); free(icu); free(rlo); free(rloc); free(rup);
                free(rupc); free(rli); free(rui);
                free(qx); free(qxc); free(acts); free(traffics);
                return JAOS_ERR_OUT_OF_MEMORY;
            }
        }
        double *curv = nullptr;
        if (m->col_quad != nullptr && m->rq_nz == 0 && m->num_cone == 0) {
            curv = jm_calloc_array(m->num_col > 0 ? m->num_col : 1,
                                   sizeof *curv);
            if (curv == nullptr) {
                free(gq_rows);
                free(gq_rowsc);
                free(gq_size);
                free(icl); free(icu); free(rlo); free(rloc); free(rup);
                free(rupc); free(rli); free(rui);
                free(qx); free(qxc); free(acts); free(traffics);
                return JAOS_ERR_OUT_OF_MEMORY;
            }
            for (int64_t j = 0; j < m->num_col; j++)
                curv[j] = sigma * m->col_quad[j] > 0.0
                              ? sigma * m->col_quad[j] : 0.0;
            for (int64_t j = 0; m->q_start != nullptr && j < m->num_col; j++)
                for (int64_t p = m->q_start[j]; p < m->q_start[j + 1]; p++)
                    if (m->q_value[p] != 0.0)
                        curv[j] = curv[m->q_index[p]] = 0.0;
        }
        for (int64_t i = 0; m->rq_start != nullptr && i < m->num_row; i++) {
            const double y = row_dual[i];
            if (y == 0.0)
                continue;
            double xqx = 0.0, xqxc = 0.0;
            for (int64_t p = m->rq_start[i]; p < m->rq_start[i + 1]; p++) {
                const int64_t r = m->rq_i[p], c = m->rq_j[p];
                const double v = m->rq_v[p];
                add_product(&gq_rows[r], &gq_rowsc[r], y * v, col_value[c]);
                gq_size[r] += fabs(y * v * col_value[c]);
                if (r != c) {
                    add_product(&gq_rows[c], &gq_rowsc[c], y * v, col_value[r]);
                    gq_size[c] += fabs(y * v * col_value[r]);
                }
                add_product(&xqx, &xqxc, (r == c ? 1.0 : 2.0) * v * col_value[r],
                            col_value[c]);
            }
            add_product(&a.dual_obj, &a.dual_objc, 0.5 * sigma * y,
                        acc_value(xqx, xqxc));
        }
        for (int64_t k = 0; k < m->num_cone; k++)
            for (int64_t t = m->cone_start[k]; t < m->cone_start[k + 1]; t++) {
                jm_obj_add(&gq_rows[m->cone_col[t]], &gq_rowsc[m->cone_col[t]],
                           cone_dual[t]);
                gq_size[m->cone_col[t]] += fabs(cone_dual[t]);
            }

        for (int64_t j = 0; j < m->num_col; j++) {

            double dw = m->col_cost[j], dwc = 0.0;
            double size = fabs(m->col_cost[j]);
            if (gq_rows != nullptr) {
                const double g = acc_value(gq_rows[j], gq_rowsc[j]);
                if (g != 0.0)
                    jm_obj_add(&dw, &dwc, -g);
                size += gq_size[j];
            }
            if (qx != nullptr && qx[j] != 0.0) {
                const double x = col_value[j];
                const double gq = qx[j];
                jm_obj_add(&dw, &dwc, gq);
                size += fabs(gq);
                const double h = -0.5 * sigma * gq;
                const double th = h * x;
                jm_obj_add(&a.dual_obj, &a.dual_objc, th);
                const double eh = jm_two_product_residue(h, x, th);
                if (eh != 0.0)
                    jm_obj_add(&a.dual_obj, &a.dual_objc, eh);
            }
            for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++) {
                const double aij = m->a_value[k];
                const double y = row_dual[m->a_index[k]];
                const double p = aij * y;
                const double e = jm_two_product_residue(aij, y, p);
                jm_obj_add(&dw, &dwc, -p);
                if (e != 0.0)
                    jm_obj_add(&dw, &dwc, -e);
                size += fabs(p);
            }
            const double d = acc_value(dw, dwc);
            const double dscale = isfinite(size) ? max2(1.0, size) : 1.0;

            const double dv =
                sign_condition(col_value[j],
                               implied ? icl[j] : m->col_lower[j],
                               implied ? icu[j] : m->col_upper[j],
                               sigma * d, curv != nullptr ? curv[j] : 0.0,
                               tol, max2(1.0, fabs(col_value[j])),
                               tol * dscale, &a,
                               implied && !isfinite(m->col_lower[j]),
                               implied && !isfinite(m->col_upper[j]));
            dual_viol = max2(dual_viol, dv);
            dual_viol_rel = max2(dual_viol_rel, dv / dscale);

            const double w = sigma * d;
            const bool drops = (w > 0.0 && !isfinite(m->col_lower[j])) ||
                               (w < 0.0 && !isfinite(m->col_upper[j]));
            if (drops) {
                const double t = certified_step(m, j, w > 0.0 ? -1.0 : 1.0,
                                                act);
                if (isinf(t) && fabs(w) <= tol * dscale) {

                    a.rays++;
                } else {
                    const double gain = fabs(w) * t;
                    if (gain > a.certified)
                        a.certified = gain;
                }
            }
        }
        free(gq_rows);
        free(gq_rowsc);
        free(gq_size);
        free(curv);
        for (int64_t k = 0; k < m->num_cone; k++) {
            const double kv = cone_distance(m, k, cone_dual, false, sigma);
            dual_viol = max2(dual_viol, kv);
            dual_viol_rel = max2(dual_viol_rel, kv);
            double t = 0.0, tc = 0.0;
            for (int64_t p = m->cone_start[k]; p < m->cone_start[k + 1]; p++)
                add_product(&t, &tc, sigma * cone_dual[p],
                            col_value[m->cone_col[p]]);
            split_term(t, tc, &a.pos, &a.posc, &a.neg, &a.negc);
            split_term(t, tc, &a.pos_model, &a.pos_modelc, &a.neg_model,
                       &a.neg_modelc);
        }

        assert(a.pos >= 0.0 && a.neg >= 0.0);
        assert(a.pos_model >= 0.0 && a.neg_model >= 0.0);
        const double true_dual_obj = sigma * acc_value(a.dual_obj, a.dual_objc);
        const double scale = 1.0 + fabs(pobj) + fabs(true_dual_obj);

        const double gap =
            fabs(acc_difference(a.pos_model, a.pos_modelc,
                                a.neg_model, a.neg_modelc)) / scale;

        out->checked_duals = true;
        out->max_dual_violation = dual_viol;
        out->max_dual_violation_relative = dual_viol_rel;
        out->dual_objective = true_dual_obj;
        out->objective_gap = gap;

        out->relative_suboptimality =
            acc_value(a.pos, a.posc) / (1.0 + fabs(pobj));

        out->max_dropped_multiplier = a.dropped_max;
        out->dropped_terms = a.dropped_n;
        out->gap_certified = a.dropped_n == 0;
        out->certified_suboptimality = a.certified;
        out->unquantified_rays = a.rays;

        out->gap_positive = acc_value(a.pos, a.posc);
        out->gap_negative = acc_value(a.neg, a.negc);
        out->dual_feasible = dual_viol_rel <= tol && gap <= tol;

        free(icl);
        free(icu);
        free(rlo);
        free(rloc);
        free(rup);
        free(rupc);
        free(rli);
        free(rui);
    }

    free(qx);
    free(qxc);
    free(acts);
    free(traffics);
    return JAOS_OK;
}

typedef struct {
    int64_t r, c, root;
    double v;
} curve_ent;

static int64_t curve_root(int64_t *up, int64_t j)
{
    while (up[j] != j) {
        up[j] = up[up[j]];
        j = up[j];
    }
    return j;
}

static int cmp_curve(const void *pa, const void *pb)
{
    const curve_ent *a = pa, *b = pb;
    if (a->root != b->root)
        return (a->root > b->root) - (a->root < b->root);
    if (a->r != b->r)
        return (a->r > b->r) - (a->r < b->r);
    return (a->c > b->c) - (a->c < b->c);
}

static bool col_fixed(const jaos_model *m, int64_t j)
{
    return isfinite(m->col_lower[j]) && m->col_lower[j] == m->col_upper[j];
}

static bool curve_block(double *mat, double *a, double *traf, bool *used,
                        int64_t k, double tol, double *sup, double *supc)
{
    double dmax = 0.0;
    for (int64_t i = 0; i < k; i++) {
        used[i] = false;
        if (fabs(mat[i * k + i]) > dmax)
            dmax = fabs(mat[i * k + i]);
    }
    for (int64_t s = 0; s < k; s++) {
        int64_t p = -1;
        for (int64_t i = 0; i < k; i++)
            if (!used[i] && (p < 0 || mat[i * k + i] > mat[p * k + p]))
                p = i;
        if (p < 0 || !(mat[p * k + p] > tol * dmax))
            break;
        const double d = sqrt(mat[p * k + p]);
        const double t = a[p] / d;
        add_product(sup, supc, 0.5 * t, t);
        used[p] = true;
        a[p] = 0.0;
        for (int64_t i = 0; i < k; i++) {
            if (used[i])
                continue;
            const double li = mat[i * k + p] / d;
            a[i] -= li * t;
            traf[i] += fabs(li * t);
            for (int64_t j = 0; j < k; j++)
                if (!used[j])
                    mat[i * k + j] -= li * (mat[j * k + p] / d);
        }
    }
    for (int64_t i = 0; i < k; i++) {
        if (used[i])
            continue;
        for (int64_t j = 0; j < k; j++)
            if (!used[j] && (i == j ? mat[i * k + j] < -tol * dmax
                                    : fabs(mat[i * k + j]) > tol * dmax))
                return false;
    }
    return true;
}

static jaos_status certificate_core(const jaos_model *m, const double *row_ray,
                                    const double *cone_ray, double tol,
                                    jaos_certificate_report *out);

jaos_status jaos_check_certificate(const jaos_model *m,
    const double *row_ray, double tol, jaos_certificate_report *out)
{
    return certificate_core(m, row_ray, nullptr, tol, out);
}

jaos_status jaos_check_conic_certificate(const jaos_model *m,
    const double *row_ray, const double *cone_ray, double tol,
    jaos_certificate_report *out)
{
    if (m == nullptr || (m->num_cone > 0 && cone_ray == nullptr))
        return JAOS_ERR_INVALID_INPUT;
    return certificate_core(m, row_ray, cone_ray, tol, out);
}

static jaos_status certificate_core(const jaos_model *m, const double *row_ray,
                                    const double *cone_ray, double tol,
                                    jaos_certificate_report *out)
{
    if (m == nullptr || (m->num_row > 0 && row_ray == nullptr) ||
        out == nullptr || !isfinite(tol) || tol < 0.0)
        return JAOS_ERR_INVALID_INPUT;
    out->sup_columns = 0.0;
    out->inf_rows = 0.0;
    out->gap = 0.0;
    out->certified = false;

    for (int64_t i = 0; i < m->num_row; i++)
        if (!isfinite(row_ray[i]))
            return JAOS_ERR_INVALID_INPUT;
    const int64_t ncone = cone_ray != nullptr ? m->num_cone : 0;
    for (int64_t t = 0; ncone > 0 && t < m->cone_start[ncone]; t++)
        if (!isfinite(cone_ray[t]))
            return JAOS_ERR_INVALID_INPUT;

    const int64_t n = m->num_col, cap = n > 0 ? n : 1;
    const bool curved = m->rq_nz > 0;
    jaos_status st = JAOS_OK;
    bool bounded = true;
    for (int64_t k = 0; k < ncone; k++)
        if (cone_distance(m, k, cone_ray, false, 1.0) > tol)
            bounded = false;

    double *acol = jm_calloc_array(cap, sizeof *acol);
    double *traf = jm_calloc_array(cap, sizeof *traf);
    double *hdiag = curved ? jm_calloc_array(cap, sizeof *hdiag) : nullptr;
    int64_t *up = curved ? jm_alloc_array(cap, sizeof *up) : nullptr;
    int64_t *pos = curved ? jm_alloc_array(cap, sizeof *pos) : nullptr;
    curve_ent *ent = curved ? jm_alloc_array(m->rq_nz, sizeof *ent) : nullptr;
    double *mat = nullptr, *ba = nullptr, *bt = nullptr;
    int64_t *bcol = nullptr;
    bool *bused = nullptr;
    if (acol == nullptr || traf == nullptr ||
        (curved && (hdiag == nullptr || up == nullptr || pos == nullptr ||
                    ent == nullptr))) {
        st = JAOS_ERR_OUT_OF_MEMORY;
        goto done;
    }

    double sup_cols = 0.0, sup_colsc = 0.0;
    int64_t nent = 0;
    for (int64_t j = 0; curved && j < n; j++) {
        up[j] = j;
        pos[j] = -1;
    }
    for (int64_t k = 0; k < ncone; k++)
        for (int64_t t = m->cone_start[k]; t < m->cone_start[k + 1]; t++) {
            acol[m->cone_col[t]] += cone_ray[t];
            traf[m->cone_col[t]] += fabs(cone_ray[t]);
        }
    for (int64_t i = 0; curved && i < m->num_row; i++) {
        const double y = row_ray[i];
        if (y == 0.0)
            continue;
        for (int64_t p = m->rq_start[i]; p < m->rq_start[i + 1]; p++) {
            const int64_t r = m->rq_i[p], c = m->rq_j[p];
            const double h = y * m->rq_v[p];
            const bool fr = col_fixed(m, r), fc = col_fixed(m, c);
            if (r == c) {
                if (fr)
                    add_product(&sup_cols, &sup_colsc,
                                0.5 * h * m->col_lower[r], m->col_lower[r]);
                else
                    hdiag[r] += h;
            } else if (fr && fc) {
                add_product(&sup_cols, &sup_colsc, h * m->col_lower[r],
                            m->col_lower[c]);
            } else if (fr || fc) {
                const int64_t free_col = fr ? c : r, held = fr ? r : c;
                const double t = h * m->col_lower[held];
                acol[free_col] += t;
                traf[free_col] += fabs(t);
            } else if (h != 0.0) {
                up[curve_root(up, r)] = curve_root(up, c);
                ent[nent++] = (curve_ent){r, c, 0, h};
            }
        }
    }
    for (int64_t j = 0; j < n; j++) {
        double asum = acol[j], acomp = 0.0;
        double traffic = traf[j], trafficc = 0.0;
        for (int64_t p = m->a_start[j]; p < m->a_start[j + 1]; p++) {
            const double aij = m->a_value[p];
            const double y = row_ray[m->a_index[p]];
            const double t = aij * y;
            const double e = jm_two_product_residue(aij, y, t);
            jm_obj_add(&asum, &acomp, t);
            if (e != 0.0)
                jm_obj_add(&asum, &acomp, e);

            jm_obj_add(&traffic, &trafficc, fabs(t));
        }
        acol[j] = acc_value(asum, acomp);
        traf[j] = acc_value(traffic, trafficc);
    }

    for (int64_t e = 0; e < nent; e++)
        ent[e].root = curve_root(up, ent[e].r);
    if (nent > 1)
        qsort(ent, (size_t)nent, sizeof *ent, cmp_curve);
    for (int64_t b = 0; b < nent && bounded;) {
        int64_t e = b, k = 0;
        while (e < nent && ent[e].root == ent[b].root)
            e++;
        for (int64_t t = b; t < e; t++) {
            if (pos[ent[t].r] < 0)
                pos[ent[t].r] = k++;
            if (pos[ent[t].c] < 0)
                pos[ent[t].c] = k++;
        }
        if (k > CHECK_CURVE_BLOCK) {
            bounded = false;
            break;
        }
        free(mat); free(ba); free(bt); free(bcol); free(bused);
        mat = jm_calloc_array(k * k, sizeof *mat);
        ba = jm_alloc_array(k, sizeof *ba);
        bt = jm_alloc_array(k, sizeof *bt);
        bcol = jm_alloc_array(k, sizeof *bcol);
        bused = jm_alloc_array(k, sizeof *bused);
        if (mat == nullptr || ba == nullptr || bt == nullptr ||
            bcol == nullptr || bused == nullptr) {
            st = JAOS_ERR_OUT_OF_MEMORY;
            goto done;
        }
        for (int64_t t = b; t < e; t++) {
            const int64_t r = pos[ent[t].r], c = pos[ent[t].c];
            bcol[r] = ent[t].r;
            bcol[c] = ent[t].c;
            mat[r * k + c] -= ent[t].v;
            mat[c * k + r] -= ent[t].v;
        }
        for (int64_t i = 0; i < k; i++) {
            const int64_t j = bcol[i];
            mat[i * k + i] = -hdiag[j];
            ba[i] = fabs(acol[j]) <= tol * traf[j] ? 0.0 : acol[j];
            bt[i] = traf[j];
        }
        if (!curve_block(mat, ba, bt, bused, k, tol, &sup_cols, &sup_colsc))
            bounded = false;
        for (int64_t i = 0; i < k; i++) {
            const int64_t j = bcol[i];
            acol[j] = ba[i];
            traf[j] = bt[i];
            hdiag[j] = 0.0;
        }
        b = e;
    }

    for (int64_t j = 0; j < n && bounded; j++) {
        const double a = fabs(acol[j]) <= tol * traf[j] ? 0.0 : acol[j];
        const double h = hdiag != nullptr ? hdiag[j] : 0.0;
        if (h > 0.0) {
            bounded = false;
            break;
        }
        if (h < 0.0) {
            const double peak = a / -h;
            const double at = peak < m->col_lower[j] ? m->col_lower[j]
                            : peak > m->col_upper[j] ? m->col_upper[j] : peak;
            if (at == peak) {
                if (a != 0.0)
                    add_product(&sup_cols, &sup_colsc, a, a / (-2.0 * h));
            } else {
                add_product(&sup_cols, &sup_colsc, a, at);
                add_product(&sup_cols, &sup_colsc, 0.5 * h * at, at);
            }
            continue;
        }
        if (a > 0.0) {
            if (isfinite(m->col_upper[j]))
                add_product(&sup_cols, &sup_colsc, a, m->col_upper[j]);
            else
                bounded = false;
        } else if (a < 0.0) {
            if (isfinite(m->col_lower[j]))
                add_product(&sup_cols, &sup_colsc, a, m->col_lower[j]);
            else
                bounded = false;
        }
    }

    double inf_rows = 0.0, inf_rowsc = 0.0;
    for (int64_t i = 0; i < m->num_row && bounded; i++) {
        const double y = row_ray[i];
        if (y > 0.0) {
            if (isfinite(m->row_lower[i]))
                add_product(&inf_rows, &inf_rowsc, y, m->row_lower[i]);
            else
                bounded = false;
        } else if (y < 0.0) {
            if (isfinite(m->row_upper[i]))
                add_product(&inf_rows, &inf_rowsc, y, m->row_upper[i]);
            else
                bounded = false;
        }
    }

    if (!bounded) {

        out->sup_columns = INFINITY;
        out->inf_rows = -INFINITY;
        out->gap = -INFINITY;
        goto done;
    }

    out->sup_columns = acc_value(sup_cols, sup_colsc);
    out->inf_rows = acc_value(inf_rows, inf_rowsc);

    out->gap = acc_difference(inf_rows, inf_rowsc, sup_cols, sup_colsc);
    out->certified = out->gap >
        tol * (1.0 + fabs(out->sup_columns) + fabs(out->inf_rows));

done:
    free(acol); free(traf); free(hdiag); free(up); free(pos); free(ent);
    free(mat); free(ba); free(bt); free(bcol); free(bused);
    return st;
}

jaos_status jaos_check_ray(const jaos_model *m, const double *col_ray,
                           double tol, jaos_ray_report *out)
{
    if (m == nullptr || col_ray == nullptr || out == nullptr ||
        !isfinite(tol) || tol < 0.0)
        return JAOS_ERR_INVALID_INPUT;
    out->rate = 0.0;
    out->max_col_escape = 0.0;
    out->max_row_escape = 0.0;
    out->certified = false;

    for (int64_t j = 0; j < m->num_col; j++)
        if (!isfinite(col_ray[j]))
            return JAOS_ERR_INVALID_INPUT;

    for (int64_t j = 0; j < m->num_col; j++) {
        const double d = col_ray[j];
        if (d > 0.0 && isfinite(m->col_upper[j])) {
            if (d > out->max_col_escape)
                out->max_col_escape = d;
        } else if (d < 0.0 && isfinite(m->col_lower[j])) {
            if (-d > out->max_col_escape)
                out->max_col_escape = -d;
        }
    }

    const size_t nrow = (size_t)(m->num_row > 0 ? m->num_row : 1);
    double *move = calloc(nrow, sizeof *move);
    double *movec = calloc(nrow, sizeof *movec);
    double *traf = calloc(nrow, sizeof *traf);
    double *trafc = calloc(nrow, sizeof *trafc);
    if (move == nullptr || movec == nullptr ||
        traf == nullptr || trafc == nullptr) {
        free(move);
        free(movec);
        free(traf);
        free(trafc);
        return JAOS_ERR_OUT_OF_MEMORY;
    }
    for (int64_t j = 0; j < m->num_col; j++) {
        const double d = col_ray[j];
        if (d == 0.0)
            continue;
        for (int64_t p = m->a_start[j]; p < m->a_start[j + 1]; p++) {
            const int64_t i = m->a_index[p];
            const double aij = m->a_value[p];
            add_product(&move[i], &movec[i], aij, d);
            jm_obj_add(&traf[i], &trafc[i], fabs(aij * d));
        }
    }
    for (int64_t i = 0; i < m->num_row; i++) {
        const double r = acc_value(move[i], movec[i]);
        if (fabs(r) <= tol * acc_value(traf[i], trafc[i]))
            continue;
        if (r > 0.0 && isfinite(m->row_upper[i])) {
            if (r > out->max_row_escape)
                out->max_row_escape = r;
        } else if (r < 0.0 && isfinite(m->row_lower[i])) {
            if (-r > out->max_row_escape)
                out->max_row_escape = -r;
        }
    }
    free(move);
    free(movec);
    free(traf);
    free(trafc);

    if (m->rq_nz > 0) {
        double *qd = jm_calloc_array(m->num_col > 0 ? m->num_col : 1,
                                     sizeof *qd);
        double *qt = jm_calloc_array(m->num_col > 0 ? m->num_col : 1,
                                     sizeof *qt);
        if (qd == nullptr || qt == nullptr) {
            free(qd);
            free(qt);
            return JAOS_ERR_OUT_OF_MEMORY;
        }
        for (int64_t i = 0; i < m->num_row; i++) {
            if (m->rq_start[i + 1] == m->rq_start[i])
                continue;
            for (int64_t p = m->rq_start[i]; p < m->rq_start[i + 1]; p++) {
                const int64_t r = m->rq_i[p], c = m->rq_j[p];
                qd[r] = qd[c] = qt[r] = qt[c] = 0.0;
            }
            for (int64_t p = m->rq_start[i]; p < m->rq_start[i + 1]; p++) {
                const int64_t r = m->rq_i[p], c = m->rq_j[p];
                const double v = m->rq_v[p];
                qd[r] += v * col_ray[c];
                qt[r] += fabs(v * col_ray[c]);
                if (r != c) {
                    qd[c] += v * col_ray[r];
                    qt[c] += fabs(v * col_ray[r]);
                }
            }
            for (int64_t p = m->rq_start[i]; p < m->rq_start[i + 1]; p++) {
                const int64_t r = m->rq_i[p], c = m->rq_j[p];
                if (fabs(qd[r]) > tol * qt[r] && fabs(qd[r]) > out->max_row_escape)
                    out->max_row_escape = fabs(qd[r]);
                if (fabs(qd[c]) > tol * qt[c] && fabs(qd[c]) > out->max_row_escape)
                    out->max_row_escape = fabs(qd[c]);
            }
        }
        free(qd);
        free(qt);
    }
    for (int64_t k = 0; k < m->num_cone; k++) {
        const double dist = cone_distance(m, k, col_ray, true, 1.0);
        if (dist > tol && dist > out->max_col_escape)
            out->max_col_escape = dist;
    }

    double rate = 0.0, ratec = 0.0, ctraf = 0.0, ctrafc = 0.0;
    for (int64_t j = 0; j < m->num_col; j++) {
        const double c = m->col_cost[j], d = col_ray[j];
        const double t = c * d;
        const double e = jm_two_product_residue(c, d, t);
        jm_obj_add(&rate, &ratec, t);
        if (e != 0.0)
            jm_obj_add(&rate, &ratec, e);
        jm_obj_add(&ctraf, &ctrafc, fabs(t));
    }
    out->rate = acc_value(rate, ratec);
    const double sigma = (m->sense == JAOS_MAXIMIZE) ? -1.0 : 1.0;
    const bool improves =
        sigma * out->rate < -tol * (1.0 + acc_value(ctraf, ctrafc));

    double curv = 0.0, curvc = 0.0, qmax = 0.0, dmax = 0.0;
    for (int64_t j = 0; j < m->num_col; j++) {
        const double d = col_ray[j];
        dmax = max2(dmax, fabs(d));
        if (m->col_quad != nullptr && m->col_quad[j] != 0.0) {
            qmax = max2(qmax, fabs(m->col_quad[j]));
            add_product(&curv, &curvc, m->col_quad[j] * d, d);
        }
    }
    for (int64_t j = 0; m->q_start != nullptr && j < m->num_col; j++)
        for (int64_t p = m->q_start[j]; p < m->q_start[j + 1]; p++) {
            qmax = max2(qmax, fabs(m->q_value[p]));
            add_product(&curv, &curvc, 2.0 * m->q_value[p] * col_ray[j],
                        col_ray[m->q_index[p]]);
        }
    out->curvature = acc_value(curv, curvc);
    const bool flat = fabs(out->curvature) <= tol * qmax * dmax * dmax;

    out->certified = improves && flat && out->max_col_escape == 0.0 &&
                     out->max_row_escape == 0.0;
    return JAOS_OK;
}
