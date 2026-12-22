/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos_internal.h"
#include "jaos_sys.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

constexpr double  CONIC_TOL        = 1e-10;
constexpr double  CONIC_TOL_STALL  = 1e-8;
constexpr double  CONIC_TOL_ROUGH  = 1e-6;
constexpr double  CONIC_TOL_INFEAS = 1e-8;
constexpr double  CONIC_TOL_INFEAS_STALL = 1e-5;
constexpr int64_t CONIC_MAX_ITER   = 200;
constexpr double  CONIC_STEP       = 0.99;
constexpr double  CONIC_REG        = 1e-7;
constexpr double  CONIC_PIVOT      = 1e-13;
constexpr int64_t CONIC_REFINE     = 10;
constexpr double  CONIC_REFINE_CUT = 0.5;
constexpr double  CONIC_REFINE_NEAR = 1e-12;
constexpr int64_t CONIC_REFINE_LARGE = 1000;
constexpr int64_t CONIC_RUIZ       = 10;
constexpr double  CONIC_SCALE_MIN  = 1e-4;
constexpr double  CONIC_SCALE_MAX  = 1e4;
constexpr double  CONIC_STALL_STEP = 1e-10;
constexpr int64_t CONIC_STALL_ITERS = 3;
constexpr int64_t CONIC_NEWTON_WIDE = 64;
constexpr double  CONIC_EXP_START[3] = {1.2909277098569579, 0.80510200158479539,
                                        -0.82783839906567858};
constexpr double  CONIC_EXP_BACK   = 0.8;
constexpr double  CONIC_EXP_SPREAD = 1e-6;
constexpr double  CONIC_EXP_ROUGH  = 1e-4;

typedef enum { CK_ZERO, CK_NONNEG, CK_SOC, CK_EXP } ck_kind;

typedef struct {
    ck_kind kind;
    int64_t start, dim;
    double eta;
    int64_t aux;
} ck_cone;

typedef struct {
    const jaos_model *log;
    int64_t n, m, ncone, degree;
    ck_cone *cone;
    int64_t *cone_of;
    int64_t nexp;
    jm_exp_block *exp;
    double *trial;

    int64_t *ps, *pi;
    double *pv;
    int64_t *as, *ai;
    double *av;
    int64_t *rs, *ri;
    double *rv;
    double *q, *b;

    double *dcol, *erow, cscale;

    double *x, *s, *z, tau, kappa;
    double *w, *lambda;

    int64_t kn;
    int64_t *ks, *ki;
    double *kv;
    int8_t *ksign;
    int64_t *kdiag;
    int64_t *hpos;
    int64_t hn;
    jm_chol ldl;

    double *rx, *rz, *dx1, *dz1, *dx2, *dz2, *dxa, *dza, *dsa, *ds;
    double *t1, *t2, *t3, *kr, *ksol, *kres, *kwas;
    double *px, *atz;
    double *xi, *pxi, *g, *wg, *tm, *tm2, *rhx, *rhz, *e;

    jm_work work;
} ck;

static void ck_free(ck *c)
{
    free(c->exp);
    free(c->trial);
    free(c->cone); free(c->cone_of);
    free(c->ps); free(c->pi); free(c->pv);
    free(c->as); free(c->ai); free(c->av);
    free(c->rs); free(c->ri); free(c->rv);
    free(c->q); free(c->b);
    free(c->dcol); free(c->erow);
    free(c->x); free(c->s); free(c->z);
    free(c->w); free(c->lambda);
    free(c->ks); free(c->ki); free(c->kv); free(c->ksign); free(c->kdiag);
    free(c->hpos);
    jm_chol_free(&c->ldl);
    free(c->rx); free(c->rz); free(c->dx1); free(c->dz1); free(c->dx2);
    free(c->dz2); free(c->dxa); free(c->dza); free(c->dsa); free(c->ds);
    free(c->t1); free(c->t2); free(c->t3); free(c->kr); free(c->ksol);
    free(c->kres); free(c->kwas); free(c->px); free(c->atz);
    free(c->xi); free(c->pxi); free(c->g); free(c->wg); free(c->tm);
    free(c->tm2); free(c->rhx); free(c->rhz); free(c->e);
    memset(c, 0, sizeof *c);
}

static double inf_norm(const double *v, int64_t n)
{
    double r = 0.0;
    for (int64_t i = 0; i < n; i++)
        if (fabs(v[i]) > r)
            r = fabs(v[i]);
    return r;
}

static double dot(const double *a, const double *b, int64_t n)
{
    double r = 0.0;
    for (int64_t i = 0; i < n; i++)
        r += a[i] * b[i];
    return r;
}

static void mul_p(ck *c, const double *x, double *out)
{
    for (int64_t j = 0; j < c->n; j++)
        out[j] = 0.0;
    for (int64_t j = 0; j < c->n; j++)
        for (int64_t p = c->ps[j]; p < c->ps[j + 1]; p++)
            out[c->pi[p]] += c->pv[p] * x[j];
    jm_work_add(&c->work, (c->n + c->ps[c->n]) * JM_WORK_NONZERO);
}

static void mul_a(ck *c, const double *x, double *out)
{
    for (int64_t i = 0; i < c->m; i++)
        out[i] = 0.0;
    for (int64_t j = 0; j < c->n; j++) {
        const double xj = x[j];
        if (xj == 0.0)
            continue;
        for (int64_t p = c->as[j]; p < c->as[j + 1]; p++)
            out[c->ai[p]] += c->av[p] * xj;
    }
    jm_work_add(&c->work, (c->m + c->as[c->n]) * JM_WORK_NONZERO);
}

static void mul_at(ck *c, const double *z, double *out)
{
    for (int64_t j = 0; j < c->n; j++) {
        double t = 0.0;
        for (int64_t p = c->as[j]; p < c->as[j + 1]; p++)
            t += c->av[p] * z[c->ai[p]];
        out[j] = t;
    }
    jm_work_add(&c->work, (c->n + c->as[c->n]) * JM_WORK_NONZERO);
}

static double dot2(const double *a, const double *b, int64_t n)
{
    double s = 0.0, c = 0.0;
    for (int64_t i = 0; i < n; i++) {
        const double p = a[i] * b[i];
        jm_obj_add(&s, &c, p);
        c += jm_two_product_residue(a[i], b[i], p);
    }
    return s + c;
}

static double lorentz(const double *a, const double *b, int64_t d)
{
    double s = 0.0, c = 0.0;
    for (int64_t i = 0; i < d; i++) {
        const double q = a[i] * b[i];
        const double e = jm_two_product_residue(a[i], b[i], q);
        jm_obj_add(&s, &c, i == 0 ? q : -q);
        c += i == 0 ? e : -e;
    }
    return s + c;
}

static double soc_det(const double *v, int64_t d)
{
    return lorentz(v, v, d);
}

static void cone_identity(ck *c, double *v)
{
    for (int64_t k = 0; k < c->ncone; k++) {
        const ck_cone *cn = &c->cone[k];
        for (int64_t t = 0; t < cn->dim; t++)
            v[cn->start + t] = 0.0;
        if (cn->kind == CK_NONNEG)
            for (int64_t t = 0; t < cn->dim; t++)
                v[cn->start + t] = 1.0;
        else if (cn->kind == CK_SOC)
            v[cn->start] = 1.0;
        else if (cn->kind == CK_EXP)
            for (int64_t t = 0; t < 3; t++)
                v[cn->start + t] = CONIC_EXP_START[t];
    }
}

static bool nt_scaling(ck *c)
{
    for (int64_t k = 0; k < c->ncone; k++) {
        ck_cone *cn = &c->cone[k];
        const int64_t o = cn->start, d = cn->dim;
        if (cn->kind == CK_ZERO) {
            for (int64_t t = 0; t < d; t++) {
                c->w[o + t] = 0.0;
                c->lambda[o + t] = 0.0;
            }
        } else if (cn->kind == CK_NONNEG) {
            for (int64_t t = 0; t < d; t++) {
                const double si = c->s[o + t], zi = c->z[o + t];
                c->w[o + t] = sqrt(si / zi);
                c->lambda[o + t] = sqrt(si * zi);
            }
        } else if (cn->kind == CK_EXP) {
            if (!jm_exp_scale(&c->exp[cn->aux], c->s + o, c->z + o))
                return false;
        } else {
            const double *s = c->s + o, *z = c->z + o;
            const double sd = soc_det(s, d), zd = soc_det(z, d);
            const double ss = sqrt(sd), zs = sqrt(zd);
            const double sz = dot2(s, z, d) / (ss * zs);
            const double gamma = sqrt(0.5 * (1.0 + sz));
            double *wb = c->w + o;
            wb[0] = (s[0] / ss + z[0] / zs) / (2.0 * gamma);
            for (int64_t t = 1; t < d; t++)
                wb[t] = (s[t] / ss - z[t] / zs) / (2.0 * gamma);
            cn->eta = sqrt(sqrt(sd / zd));
            double *lam = c->lambda + o;
            const double w1z1 = dot2(wb + 1, z + 1, d - 1);
            lam[0] = cn->eta * dot2(wb, z, d);
            const double f = z[0] + w1z1 / (1.0 + wb[0]);
            for (int64_t t = 1; t < d; t++)
                lam[t] = cn->eta * (z[t] + f * wb[t]);
        }
    }
    jm_work_add(&c->work, (4 * c->m + 60 * c->nexp) * JM_WORK_NONZERO);
    return true;
}

static void apply_w(const ck *c, const double *v, double *out, bool inverse)
{
    for (int64_t k = 0; k < c->ncone; k++) {
        const ck_cone *cn = &c->cone[k];
        const int64_t o = cn->start, d = cn->dim;
        if (cn->kind == CK_ZERO || cn->kind == CK_EXP) {
            for (int64_t t = 0; t < d; t++)
                out[o + t] = 0.0;
        } else if (cn->kind == CK_NONNEG) {
            for (int64_t t = 0; t < d; t++)
                out[o + t] = inverse ? v[o + t] / c->w[o + t]
                                     : v[o + t] * c->w[o + t];
        } else {
            const double *wb = c->w + o, *vv = v + o;
            const double sg = inverse ? -1.0 : 1.0;
            const double sc = inverse ? 1.0 / cn->eta : cn->eta;
            const double w1v1 = dot2(wb + 1, vv + 1, d - 1);
            const double v0 = vv[0];
            out[o] = sc * (inverse ? lorentz(wb, vv, d) : dot2(wb, vv, d));
            const double f = sg * v0 + w1v1 / (1.0 + wb[0]);
            for (int64_t t = 1; t < d; t++)
                out[o + t] = sc * (vv[t] + f * wb[t]);
        }
    }
}

static void jordan_div(const ck *c, const double *lam, const double *d,
                       double *out)
{
    for (int64_t k = 0; k < c->ncone; k++) {
        const ck_cone *cn = &c->cone[k];
        const int64_t o = cn->start, dim = cn->dim;
        if (cn->kind == CK_ZERO || cn->kind == CK_EXP) {
            for (int64_t t = 0; t < dim; t++)
                out[o + t] = 0.0;
        } else if (cn->kind == CK_NONNEG) {
            for (int64_t t = 0; t < dim; t++)
                out[o + t] = d[o + t] / lam[o + t];
        } else {
            const double *l = lam + o, *dd = d + o;
            const double x0 = lorentz(l, dd, dim) / soc_det(l, dim);
            out[o] = x0;
            for (int64_t t = 1; t < dim; t++)
                out[o + t] = (dd[t] - l[t] * x0) / l[0];
        }
    }
}

static void jordan_prod(const ck *c, const double *u, const double *v,
                        double *out)
{
    for (int64_t k = 0; k < c->ncone; k++) {
        const ck_cone *cn = &c->cone[k];
        const int64_t o = cn->start, dim = cn->dim;
        if (cn->kind == CK_ZERO || cn->kind == CK_EXP) {
            for (int64_t t = 0; t < dim; t++)
                out[o + t] = 0.0;
        } else if (cn->kind == CK_NONNEG) {
            for (int64_t t = 0; t < dim; t++)
                out[o + t] = u[o + t] * v[o + t];
        } else {
            const double u0 = u[o], v0 = v[o];
            out[o] = dot2(u + o, v + o, dim);
            for (int64_t t = 1; t < dim; t++)
                out[o + t] = u0 * v[o + t] + v0 * u[o + t];
        }
    }
}

static double soc_step(const double *v, const double *dv, int64_t d)
{
    const double a = lorentz(dv, dv, d), b = 2.0 * lorentz(v, dv, d);
    const double cc = lorentz(v, v, d);
    if (!(cc > 0.0))
        return 0.0;
    double best = HUGE_VAL;
    if (a == 0.0) {
        if (b < 0.0)
            best = -cc / b;
    } else {
        const double disc = b * b - 4.0 * a * cc;
        if (disc >= 0.0) {
            const double sq = sqrt(disc);
            const double t = -0.5 * (b + (b >= 0.0 ? sq : -sq));
            const double r1 = t / a, rr2 = t != 0.0 ? cc / t : HUGE_VAL;
            if (r1 > 0.0 && r1 < best)
                best = r1;
            if (rr2 > 0.0 && rr2 < best)
                best = rr2;
        }
    }
    if (dv[0] < 0.0 && -v[0] / dv[0] < best)
        best = -v[0] / dv[0];
    return best;
}

static double cone_step(const ck *c, const double *v, const double *dv)
{
    double best = HUGE_VAL;
    for (int64_t k = 0; k < c->ncone; k++) {
        const ck_cone *cn = &c->cone[k];
        const int64_t o = cn->start;
        if (cn->kind == CK_NONNEG) {
            for (int64_t t = 0; t < cn->dim; t++)
                if (dv[o + t] < 0.0 && -v[o + t] / dv[o + t] < best)
                    best = -v[o + t] / dv[o + t];
        } else if (cn->kind == CK_SOC) {
            const double a = soc_step(v + o, dv + o, cn->dim);
            if (a < best)
                best = a;
        }
    }
    return best;
}

static bool build_kkt(ck *c)
{
    const int64_t n = c->n, m = c->m;
    int64_t kn = n + m;
    for (int64_t k = 0; k < c->ncone; k++)
        if (c->cone[k].kind == CK_SOC) {
            c->cone[k].aux = kn;
            kn += 2;
        }
    c->kn = kn;
    int64_t *cnt = jm_calloc_array(kn + 1, sizeof *cnt);
    if (cnt == nullptr)
        return false;
    for (int64_t j = 0; j < n; j++) {
        bool diag = false;
        for (int64_t p = c->ps[j]; p < c->ps[j + 1]; p++)
            diag |= c->pi[p] == j;
        cnt[j + 1] += (c->ps[j + 1] - c->ps[j]) + (diag ? 0 : 1) +
                      (c->as[j + 1] - c->as[j]);
    }
    for (int64_t i = 0; i < m; i++) {
        const ck_cone *cn = &c->cone[c->cone_of[i]];
        cnt[n + i + 1] += (c->rs[i + 1] - c->rs[i]) +
                          (cn->kind == CK_SOC || cn->kind == CK_EXP ? 3 : 1);
    }
    for (int64_t k = 0; k < c->ncone; k++)
        if (c->cone[k].kind == CK_SOC) {
            cnt[c->cone[k].aux + 1] += c->cone[k].dim + 1;
            cnt[c->cone[k].aux + 2] += c->cone[k].dim + 1;
        }
    for (int64_t k = 0; k < kn; k++)
        cnt[k + 1] += cnt[k];
    const int64_t nnz = cnt[kn];
    c->ks = cnt;
    c->ki = jm_alloc_array(nnz > 0 ? nnz : 1, sizeof *c->ki);
    c->kv = jm_calloc_array(nnz > 0 ? nnz : 1, sizeof *c->kv);
    c->ksign = jm_alloc_array(kn > 0 ? kn : 1, sizeof *c->ksign);
    c->kdiag = jm_alloc_array(kn > 0 ? kn : 1, sizeof *c->kdiag);
    int64_t hn = 0;
    for (int64_t k = 0; k < c->ncone; k++)
        hn += c->cone[k].kind == CK_SOC   ? 5 * c->cone[k].dim + 2
              : c->cone[k].kind == CK_EXP ? 9
                                          : c->cone[k].dim;
    c->hn = hn;
    c->hpos = jm_alloc_array(hn > 0 ? hn : 1, sizeof *c->hpos);
    if (c->ki == nullptr || c->kv == nullptr || c->ksign == nullptr ||
        c->kdiag == nullptr || c->hpos == nullptr)
        return false;
    for (int64_t j = 0; j < n; j++) {
        int64_t at = c->ks[j];
        bool diag = false;
        for (int64_t p = c->ps[j]; p < c->ps[j + 1]; p++) {
            c->ki[at] = c->pi[p];
            c->kv[at] = c->pv[p];
            if (c->pi[p] == j) {
                diag = true;
                c->kdiag[j] = at;
            }
            at++;
        }
        if (!diag) {
            c->ki[at] = j;
            c->kv[at] = 0.0;
            c->kdiag[j] = at;
            at++;
        }
        for (int64_t p = c->as[j]; p < c->as[j + 1]; p++) {
            c->ki[at] = n + c->ai[p];
            c->kv[at] = c->av[p];
            at++;
        }
        c->ksign[j] = 1;
    }
    int64_t h = 0;
    for (int64_t i = 0; i < m; i++) {
        int64_t at = c->ks[n + i];
        for (int64_t p = c->rs[i]; p < c->rs[i + 1]; p++) {
            c->ki[at] = c->ri[p];
            c->kv[at] = c->rv[p];
            at++;
        }
        const ck_cone *cn = &c->cone[c->cone_of[i]];
        for (int64_t r = cn->start; cn->kind == CK_EXP && r < i; r++)
            c->ki[at++] = n + r;
        c->ki[at] = n + i;
        c->kdiag[n + i] = at;
        at++;
        for (int64_t r = i + 1; cn->kind == CK_EXP && r < cn->start + 3; r++)
            c->ki[at++] = n + r;
        if (cn->kind == CK_SOC) {
            c->ki[at++] = cn->aux;
            c->ki[at++] = cn->aux + 1;
        }
        c->ksign[n + i] = -1;
    }
    for (int64_t k = 0; k < c->ncone; k++) {
        const ck_cone *cn = &c->cone[k];
        for (int64_t e = 0; cn->kind == CK_SOC && e < 2; e++) {
            const int64_t col = cn->aux + e;
            int64_t at = c->ks[col];
            for (int64_t t = 0; t < cn->dim; t++)
                c->ki[at++] = n + cn->start + t;
            c->ki[at] = col;
            c->kdiag[col] = at;
            c->ksign[col] = e == 0 ? 1 : -1;
        }
    }
    for (int64_t k = 0; k < c->ncone; k++) {
        const ck_cone *cn = &c->cone[k];
        if (cn->kind == CK_EXP) {
            for (int64_t i = 0; i < 3; i++)
                for (int64_t r = 0; r < 3; r++)
                    c->hpos[h++] = c->kdiag[n + cn->start + i] + r - i;
        } else if (cn->kind == CK_SOC) {
            for (int64_t t = 0; t < cn->dim; t++) {
                const int64_t i = cn->start + t;
                c->hpos[h++] = c->kdiag[n + i];
                c->hpos[h++] = c->ks[n + i + 1] - 2;
                c->hpos[h++] = c->ks[n + i + 1] - 1;
                c->hpos[h++] = c->ks[cn->aux] + t;
                c->hpos[h++] = c->ks[cn->aux + 1] + t;
            }
            c->hpos[h++] = c->kdiag[cn->aux];
            c->hpos[h++] = c->kdiag[cn->aux + 1];
        } else {
            for (int64_t t = 0; t < cn->dim; t++)
                c->hpos[h++] = c->kdiag[n + cn->start + t];
        }
    }
    return jm_chol_symbolic_dense(&c->ldl, kn, c->ks, c->ki,
                                  jm_chol_dense_limit(kn), &c->work) == JAOS_OK;
}

static void fill_h(ck *c)
{
    int64_t h = 0;
    for (int64_t k = 0; k < c->ncone; k++) {
        const ck_cone *cn = &c->cone[k];
        const int64_t o = cn->start, d = cn->dim;
        if (cn->kind == CK_ZERO) {
            for (int64_t t = 0; t < d; t++)
                c->kv[c->hpos[h++]] = -CONIC_REG;
        } else if (cn->kind == CK_NONNEG) {
            for (int64_t t = 0; t < d; t++) {
                const double wi = c->w[o + t];
                c->kv[c->hpos[h++]] = -(wi * wi + CONIC_REG);
            }
        } else if (cn->kind == CK_EXP) {
            const double *const e = c->exp[cn->aux].h;
            for (int64_t i = 0; i < 3; i++)
                for (int64_t r = 0; r < 3; r++)
                    c->kv[c->hpos[h++]] =
                        -(i >= r ? e[i * (i + 1) / 2 + r] : e[r * (r + 1) / 2 + i]) -
                        (i == r ? CONIC_REG : 0.0);
        } else {
            const double *wb = c->w + o;
            const double eta = cn->eta, e2 = eta * eta;
            double r2 = 0.0;
            for (int64_t t = 1; t < d; t++)
                r2 += wb[t] * wb[t];
            const double r = sqrt(r2);
            const double lm = (r + r2 / (wb[0] + 1.0)) * (wb[0] + r + 1.0);
            const double pa = sqrt(0.5 * lm), pb = sqrt(0.5 * lm / (1.0 + lm));
            for (int64_t t = 0; t < d; t++) {
                const double e = t == 0 ? 1.0 : r > 0.0 ? wb[t] / r : 0.0;
                const double ut = pa * e, vt = t == 0 ? pb : -pb * e;
                c->kv[c->hpos[h++]] = -(e2 + CONIC_REG);
                c->kv[c->hpos[h++]] = -eta * ut;
                c->kv[c->hpos[h++]] = eta * vt;
                c->kv[c->hpos[h++]] = -eta * ut;
                c->kv[c->hpos[h++]] = eta * vt;
            }
            c->kv[c->hpos[h++]] = 1.0;
            c->kv[c->hpos[h++]] = -1.0;
        }
    }
    for (int64_t j = 0; j < c->n; j++) {
        double pjj = 0.0;
        for (int64_t p = c->ps[j]; p < c->ps[j + 1]; p++)
            if (c->pi[p] == j)
                pjj += c->pv[p];
        c->kv[c->kdiag[j]] = pjj + CONIC_REG;
    }
    jm_work_add(&c->work, c->hn * JM_WORK_NONZERO);
}

static void mul_h(const ck *c, const double *v, double *out)
{
    for (int64_t k = 0; k < c->ncone; k++) {
        const ck_cone *cn = &c->cone[k];
        const int64_t o = cn->start, d = cn->dim;
        if (cn->kind == CK_ZERO) {
            for (int64_t t = 0; t < d; t++)
                out[o + t] = 0.0;
        } else if (cn->kind == CK_NONNEG) {
            for (int64_t t = 0; t < d; t++)
                out[o + t] = c->w[o + t] * c->w[o + t] * v[o + t];
        } else if (cn->kind == CK_EXP) {
            jm_exp_mul(&c->exp[cn->aux], v + o, out + o);
        } else {
            const double *wb = c->w + o;
            const double e2 = cn->eta * cn->eta;
            const double wv = dot2(wb, v + o, d);
            out[o] = e2 * (2.0 * wb[0] * wv - v[o]);
            for (int64_t t = 1; t < d; t++)
                out[o + t] = e2 * (2.0 * wb[t] * wv + v[o + t]);
        }
    }
}

static void kkt_solve(ck *c, const double *rhs_x, const double *rhs_z,
                      double *sx, double *sz)
{
    const int64_t n = c->n, m = c->m, kn = c->kn;
    double *sol = c->ksol, *res = c->kres, *was = c->kwas;
    const bool large = n + m >= CONIC_REFINE_LARGE;
    double last = INFINITY;
    for (int64_t j = 0; j < n; j++)
        sol[j] = rhs_x[j];
    for (int64_t i = 0; i < m; i++)
        sol[n + i] = rhs_z[i];
    for (int64_t k = n + m; k < kn; k++)
        sol[k] = 0.0;
    jm_ldlt_solve(&c->ldl, sol, &c->work);
    for (int64_t pass = 0; pass < CONIC_REFINE; pass++) {
        mul_p(c, sol, c->t1);
        mul_at(c, sol + n, c->t2);
        double worst = 0.0, scale = 1.0;
        for (int64_t j = 0; j < n; j++) {
            res[j] = rhs_x[j] - c->t1[j] - c->t2[j];
            if (fabs(res[j]) > worst)
                worst = fabs(res[j]);
            if (fabs(rhs_x[j]) > scale)
                scale = fabs(rhs_x[j]);
        }
        mul_a(c, sol, c->t3);
        mul_h(c, sol + n, c->t1);
        jm_work_add(&c->work, 2 * m * JM_WORK_NONZERO);
        for (int64_t i = 0; i < m; i++) {
            res[n + i] = rhs_z[i] - c->t3[i] + c->t1[i];
            if (fabs(res[n + i]) > worst)
                worst = fabs(res[n + i]);
            if (fabs(rhs_z[i]) > scale)
                scale = fabs(rhs_z[i]);
        }
        const bool rose = large && worst > last;
        const bool stalled = large && !(worst <= CONIC_REFINE_CUT * last);
        if (rose) {
            memcpy(sol, was, (size_t)(n + m) * sizeof *sol);
            worst = last;
        }
        if (worst <= 1e-14 * scale ||
            (stalled && worst <= CONIC_REFINE_NEAR * scale))
            break;
        last = worst;
        memcpy(was, sol, (size_t)(n + m) * sizeof *was);
        for (int64_t k = n + m; k < kn; k++)
            res[k] = 0.0;
        jm_ldlt_solve(&c->ldl, res, &c->work);
        for (int64_t k = 0; k < kn; k++)
            sol[k] += res[k];
    }
    for (int64_t j = 0; j < n; j++)
        sx[j] = sol[j];
    for (int64_t i = 0; i < m; i++)
        sz[i] = sol[n + i];
}

static void ruiz(ck *c)
{
    const int64_t n = c->n, m = c->m;
    for (int64_t j = 0; j < n; j++)
        c->dcol[j] = 1.0;
    for (int64_t i = 0; i < m; i++)
        c->erow[i] = 1.0;
    double *cn = c->t1, *rn = c->t3;
    for (int64_t round = 0; round < CONIC_RUIZ; round++) {
        for (int64_t j = 0; j < n; j++)
            cn[j] = 0.0;
        for (int64_t i = 0; i < m; i++)
            rn[i] = 0.0;
        for (int64_t j = 0; j < n; j++) {
            for (int64_t p = c->ps[j]; p < c->ps[j + 1]; p++)
                if (fabs(c->pv[p]) > cn[j])
                    cn[j] = fabs(c->pv[p]);
            for (int64_t p = c->as[j]; p < c->as[j + 1]; p++) {
                const double v = fabs(c->av[p]);
                if (v > cn[j])
                    cn[j] = v;
                if (v > rn[c->ai[p]])
                    rn[c->ai[p]] = v;
            }
        }
        for (int64_t k = 0; k < c->ncone; k++) {
            const ck_cone *cc = &c->cone[k];
            if (cc->kind != CK_SOC && cc->kind != CK_EXP)
                continue;
            double mx = 0.0;
            for (int64_t t = 0; t < cc->dim; t++)
                if (rn[cc->start + t] > mx)
                    mx = rn[cc->start + t];
            for (int64_t t = 0; t < cc->dim; t++)
                rn[cc->start + t] = mx;
        }
        for (int64_t j = 0; j < n; j++) {
            double f = cn[j] > 0.0 ? 1.0 / sqrt(cn[j]) : 1.0;
            if (f < CONIC_SCALE_MIN) f = CONIC_SCALE_MIN;
            if (f > CONIC_SCALE_MAX) f = CONIC_SCALE_MAX;
            cn[j] = f;
            c->dcol[j] *= f;
        }
        for (int64_t i = 0; i < m; i++) {
            double f = rn[i] > 0.0 ? 1.0 / sqrt(rn[i]) : 1.0;
            if (f < CONIC_SCALE_MIN) f = CONIC_SCALE_MIN;
            if (f > CONIC_SCALE_MAX) f = CONIC_SCALE_MAX;
            rn[i] = f;
            c->erow[i] *= f;
        }
        for (int64_t j = 0; j < n; j++) {
            for (int64_t p = c->ps[j]; p < c->ps[j + 1]; p++)
                c->pv[p] *= cn[c->pi[p]] * cn[j];
            for (int64_t p = c->as[j]; p < c->as[j + 1]; p++)
                c->av[p] *= rn[c->ai[p]] * cn[j];
        }
        jm_work_add(&c->work, 2 * (c->ps[n] + c->as[n] + n + m) *
                                  JM_WORK_NONZERO);
    }
    for (int64_t j = 0; j < n; j++)
        c->q[j] *= c->dcol[j];
    for (int64_t i = 0; i < m; i++)
        c->b[i] *= c->erow[i];
    double qm = inf_norm(c->q, n);
    for (int64_t p = 0; p < c->ps[n]; p++)
        if (fabs(c->pv[p]) > qm)
            qm = fabs(c->pv[p]);
    double cs = 1.0;
    if (qm > 0.0) {
        cs = 1.0 / qm;
        if (cs < CONIC_SCALE_MIN) cs = CONIC_SCALE_MIN;
        if (cs > CONIC_SCALE_MAX) cs = CONIC_SCALE_MAX;
    }
    c->cscale = cs;
    for (int64_t j = 0; j < n; j++)
        c->q[j] *= cs;
    for (int64_t p = 0; p < c->ps[n]; p++)
        c->pv[p] *= cs;
}

static bool rowwise(ck *c)
{
    const int64_t n = c->n, m = c->m, nz = c->as[n];
    c->rs = jm_calloc_array(m + 1, sizeof *c->rs);
    c->ri = jm_alloc_array(nz > 0 ? nz : 1, sizeof *c->ri);
    c->rv = jm_alloc_array(nz > 0 ? nz : 1, sizeof *c->rv);
    int64_t *fill = jm_alloc_array(m > 0 ? m : 1, sizeof *fill);
    if (c->rs == nullptr || c->ri == nullptr || c->rv == nullptr ||
        fill == nullptr) {
        free(fill);
        return false;
    }
    for (int64_t p = 0; p < nz; p++)
        c->rs[c->ai[p] + 1]++;
    for (int64_t i = 0; i < m; i++)
        c->rs[i + 1] += c->rs[i];
    for (int64_t i = 0; i < m; i++)
        fill[i] = c->rs[i];
    for (int64_t j = 0; j < n; j++)
        for (int64_t p = c->as[j]; p < c->as[j + 1]; p++) {
            const int64_t i = c->ai[p];
            c->ri[fill[i]] = j;
            c->rv[fill[i]] = c->av[p];
            fill[i]++;
        }
    free(fill);
    return true;
}

static bool ck_vectors(ck *c)
{
    const int64_t n = c->n > 0 ? c->n : 1, m = c->m > 0 ? c->m : 1;
    int64_t k = n + m;
    for (int64_t t = 0; t < c->ncone; t++)
        k += c->cone[t].kind == CK_SOC ? 2 : 0;
    double **nv[] = {&c->q, &c->dcol, &c->x, &c->rx, &c->dx1, &c->dx2,
                     &c->dxa, &c->px, &c->atz, &c->xi, &c->pxi, &c->rhx};
    double **mv[] = {&c->b, &c->erow, &c->s, &c->z, &c->w, &c->lambda,
                     &c->rz, &c->dz1, &c->dz2, &c->dza, &c->dsa, &c->ds,
                     &c->g, &c->wg, &c->rhz, &c->e};
    double **kv[] = {&c->t1, &c->t2, &c->t3, &c->kr, &c->ksol, &c->kres, &c->kwas,
                     &c->tm, &c->tm2};
    for (size_t t = 0; t < sizeof nv / sizeof *nv; t++)
        if ((*nv[t] = jm_calloc_array(n, sizeof(double))) == nullptr)
            return false;
    for (size_t t = 0; t < sizeof mv / sizeof *mv; t++)
        if ((*mv[t] = jm_calloc_array(m, sizeof(double))) == nullptr)
            return false;
    for (size_t t = 0; t < sizeof kv / sizeof *kv; t++)
        if ((*kv[t] = jm_calloc_array(k, sizeof(double))) == nullptr)
            return false;
    return true;
}

static bool exp_holds(ck *c, const double *ds, const double *dz, double dt,
                      double dk, double a, bool centred)
{
    double *const s = c->trial, *const z = c->trial + 3;
    double mu = 0.0;
    if (centred) {
        for (int64_t i = 0; i < c->m; i++)
            mu += (c->s[i] + a * ds[i]) * (c->z[i] + a * dz[i]);
        mu = (mu + (c->tau + a * dt) * (c->kappa + a * dk)) /
             (double)(c->degree + 1);
    }
    for (int64_t k = c->ncone - c->nexp; k < c->ncone; k++) {
        const int64_t o = c->cone[k].start;
        for (int64_t t = 0; t < 3; t++) {
            s[t] = c->s[o + t] + a * ds[o + t];
            z[t] = c->z[o + t] + a * dz[o + t];
        }
        if (!jm_exp_inside(s) || !jm_exp_dual_inside(z) ||
            (centred && !(CONIC_EXP_SPREAD * mu * jm_exp_spread(s, z) <= 1.0)))
            return false;
    }
    return true;
}

static double exp_step(ck *c, const double *ds, const double *dz, double dt,
                       double dk, double a, bool centred)
{
    if (c->nexp == 0)
        return a;
    while (a > CONIC_STALL_STEP && !exp_holds(c, ds, dz, dt, dk, a, centred)) {
        a *= CONIC_EXP_BACK;
        jm_work_add(&c->work, (2 * c->m + 40 * c->nexp) * JM_WORK_NONZERO);
    }
    return a;
}

static void exp_shift(const ck *c, const double *ds, double *out)
{
    for (int64_t k = c->ncone - c->nexp; k < c->ncone; k++)
        for (int64_t t = 0; t < 3; t++)
            out[c->cone[k].start + t] = ds[c->cone[k].start + t];
}

static double step_to_boundary(const ck *c, const double *ds,
                               const double *dz, double dt, double dk)
{
    double a = cone_step(c, c->s, ds);
    const double az = cone_step(c, c->z, dz);
    if (az < a)
        a = az;
    if (dt < 0.0 && -c->tau / dt < a)
        a = -c->tau / dt;
    if (dk < 0.0 && -c->kappa / dk < a)
        a = -c->kappa / dk;
    return a;
}

static double direction(ck *c, const double *ds, double dk, double scale,
                        double rt, double den, double *dx, double *dz,
                        double *dsout, double *dkout)
{
    const int64_t n = c->n, m = c->m;
    jordan_div(c, c->lambda, ds, c->g);
    apply_w(c, c->g, c->wg, false);
    exp_shift(c, ds, c->wg);
    for (int64_t j = 0; j < n; j++)
        c->rhx[j] = -scale * c->rx[j];
    for (int64_t i = 0; i < m; i++)
        c->rhz[i] = -scale * c->rz[i] + c->wg[i];
    kkt_solve(c, c->rhx, c->rhz, c->dx1, c->dz1);
    double num = -scale * rt + dk / c->tau;
    for (int64_t j = 0; j < n; j++)
        num -= (c->q[j] + 2.0 * c->pxi[j]) * c->dx1[j];
    num -= dot(c->b, c->dz1, m);
    const double dt = num / den;
    for (int64_t j = 0; j < n; j++)
        dx[j] = c->dx1[j] + dt * c->dx2[j];
    for (int64_t i = 0; i < m; i++)
        dz[i] = c->dz1[i] + dt * c->dz2[i];
    apply_w(c, dz, c->tm, false);
    for (int64_t i = 0; i < m; i++)
        c->tm[i] += c->g[i];
    apply_w(c, c->tm, dsout, false);
    for (int64_t k = c->ncone - c->nexp; k < c->ncone; k++) {
        const int64_t o = c->cone[k].start;
        jm_exp_mul(&c->exp[c->cone[k].aux], dz + o, dsout + o);
        for (int64_t t = 0; t < 3; t++)
            dsout[o + t] += c->wg[o + t];
    }
    for (int64_t i = 0; i < m; i++)
        dsout[i] = -dsout[i];
    *dkout = -(dk + c->kappa * dt) / c->tau;
    jm_work_add(&c->work, 12 * (n + m) * JM_WORK_NONZERO);
    return dt;
}

static void set_infeasible(const ck *c, jm_cone_result *out, double bz)
{
    out->status = JAOS_SOLVE_INFEASIBLE;
    for (int64_t i = 0; i < c->m; i++) {
        out->z[i] = c->z[i] * c->erow[i] / -bz;
        out->s[i] = 0.0;
    }
    for (int64_t j = 0; j < c->n; j++)
        out->x[j] = 0.0;
}

static void set_unbounded(const ck *c, jm_cone_result *out, double rate)
{
    out->status = JAOS_SOLVE_UNBOUNDED;
    for (int64_t j = 0; j < c->n; j++)
        out->x[j] = c->x[j] * c->dcol[j] / rate;
    for (int64_t i = 0; i < c->m; i++) {
        out->s[i] = c->s[i] / c->erow[i] / rate;
        out->z[i] = 0.0;
    }
}

jaos_status jm_cone_solve(const jm_cone_problem *pb, const jaos_model *log,
                          jm_work *work, jm_cone_result *out)
{
    ck cc;
    ck *c = &cc;
    memset(c, 0, sizeof *c);
    jm_chol_init(&c->ldl);
    c->log = log;
    c->work = *work;
    const double started = jm_monotonic_seconds();
    const int64_t n = pb->n, m = pb->m;
    c->n = n;
    c->m = m;
    out->status = JAOS_SOLVE_NUMERICAL_ERROR;
    out->iters = 0;
    out->pobj = out->dobj = 0.0;
    out->relaxed = false;
    jaos_status st = JAOS_ERR_OUT_OF_MEMORY;

    c->nexp = pb->nexp;
    c->exp = jm_calloc_array(pb->nexp + 1, sizeof *c->exp);
    c->trial = jm_calloc_array(6, sizeof *c->trial);
    c->ncone = (pb->nzero > 0) + (pb->nnonneg > 0) + pb->nsoc + pb->nexp;
    c->cone = jm_calloc_array(c->ncone > 0 ? c->ncone : 1, sizeof *c->cone);
    c->cone_of = jm_alloc_array(m > 0 ? m : 1, sizeof *c->cone_of);
    if (c->cone == nullptr || c->cone_of == nullptr || c->exp == nullptr ||
        c->trial == nullptr)
        goto done;
    {
        int64_t k = 0, at = 0;
        if (pb->nzero > 0)
            c->cone[k++] = (ck_cone){CK_ZERO, at, pb->nzero, 1.0, -1};
        at += pb->nzero;
        if (pb->nnonneg > 0)
            c->cone[k++] = (ck_cone){CK_NONNEG, at, pb->nnonneg, 1.0, -1};
        at += pb->nnonneg;
        for (int64_t t = 0; t < pb->nsoc; t++) {
            if (pb->soc_dim[t] < 1) {
                st = JAOS_ERR_INVALID_INPUT;
                goto done;
            }
            c->cone[k++] = (ck_cone){CK_SOC, at, pb->soc_dim[t], 1.0, -1};
            at += pb->soc_dim[t];
        }
        for (int64_t t = 0; t < pb->nexp; t++) {
            c->cone[k++] = (ck_cone){CK_EXP, at, 3, 1.0, t};
            at += 3;
        }
        if (at != m) {
            st = JAOS_ERR_INVALID_INPUT;
            goto done;
        }
        for (int64_t t = 0; t < c->ncone; t++)
            for (int64_t r = 0; r < c->cone[t].dim; r++)
                c->cone_of[c->cone[t].start + r] = t;
        c->degree = pb->nnonneg + pb->nsoc + 3 * pb->nexp;
    }

    {
        int64_t *cnt = jm_calloc_array(n + 1, sizeof *cnt);
        if (cnt == nullptr)
            goto done;
        for (int64_t j = 0; j < n; j++)
            for (int64_t p = pb->p_start[j]; p < pb->p_start[j + 1]; p++) {
                const int64_t i = pb->p_index[p];
                cnt[j + 1]++;
                if (i != j)
                    cnt[i + 1]++;
            }
        for (int64_t j = 0; j < n; j++)
            cnt[j + 1] += cnt[j];
        const int64_t pn = cnt[n];
        c->ps = cnt;
        c->pi = jm_alloc_array(pn > 0 ? pn : 1, sizeof *c->pi);
        c->pv = jm_alloc_array(pn > 0 ? pn : 1, sizeof *c->pv);
        int64_t *fill = jm_alloc_array(n > 0 ? n : 1, sizeof *fill);
        if (c->pi == nullptr || c->pv == nullptr || fill == nullptr) {
            free(fill);
            goto done;
        }
        for (int64_t j = 0; j < n; j++)
            fill[j] = c->ps[j];
        for (int64_t j = 0; j < n; j++)
            for (int64_t p = pb->p_start[j]; p < pb->p_start[j + 1]; p++) {
                const int64_t i = pb->p_index[p];
                c->pi[fill[j]] = i;
                c->pv[fill[j]++] = pb->p_value[p];
                if (i != j) {
                    c->pi[fill[i]] = j;
                    c->pv[fill[i]++] = pb->p_value[p];
                }
            }
        free(fill);
    }
    {
        const int64_t an = pb->a_start[n];
        c->as = jm_alloc_array(n + 1, sizeof *c->as);
        c->ai = jm_alloc_array(an > 0 ? an : 1, sizeof *c->ai);
        c->av = jm_alloc_array(an > 0 ? an : 1, sizeof *c->av);
        if (c->as == nullptr || c->ai == nullptr || c->av == nullptr)
            goto done;
        memcpy(c->as, pb->a_start, (size_t)(n + 1) * sizeof *c->as);
        if (an > 0) {
            memcpy(c->ai, pb->a_index, (size_t)an * sizeof *c->ai);
            memcpy(c->av, pb->a_value, (size_t)an * sizeof *c->av);
        }
    }
    if (!ck_vectors(c))
        goto done;
    if (n > 0)
        memcpy(c->q, pb->q, (size_t)n * sizeof *c->q);
    if (m > 0)
        memcpy(c->b, pb->b, (size_t)m * sizeof *c->b);

    ruiz(c);
    if (!rowwise(c) || !build_kkt(c))
        goto done;
    st = JAOS_OK;

    cone_identity(c, c->e);
    cone_identity(c, c->s);
    cone_identity(c, c->z);
    c->tau = 1.0;
    c->kappa = 1.0;

    double norm_q = 0.0, norm_b = 0.0;
    for (int64_t j = 0; j < n; j++)
        if (fabs(pb->q[j]) > norm_q)
            norm_q = fabs(pb->q[j]);
    for (int64_t i = 0; i < m; i++)
        if (fabs(pb->b[i]) > norm_b)
            norm_b = fabs(pb->b[i]);

    const double *dcol = c->dcol, *erow = c->erow;
    const double cs = c->cscale;
    bool near = false, rough = false;
    const double loose = c->nexp > 0 ? CONIC_EXP_ROUGH : CONIC_TOL_ROUGH;
    double best_merit = HUGE_VAL;
    int64_t since = 0;
    int64_t it;
    for (it = 0; it < CONIC_MAX_ITER; it++) {
        mul_p(c, c->x, c->px);
        mul_at(c, c->z, c->atz);
        for (int64_t j = 0; j < n; j++)
            c->rx[j] = c->px[j] + c->atz[j] + c->q[j] * c->tau;
        mul_a(c, c->x, c->t3);
        for (int64_t i = 0; i < m; i++)
            c->rz[i] = c->t3[i] + c->s[i] - c->b[i] * c->tau;
        const double xpx = dot(c->x, c->px, n);
        const double qx = dot(c->q, c->x, n), bz = dot(c->b, c->z, m);
        const double rt = qx + bz + c->kappa + xpx / c->tau;

        double pres = 0.0, dres = 0.0, xn = 0.0, sn = 0.0, zn = 0.0;
        for (int64_t i = 0; i < m; i++) {
            const double r = fabs(c->rz[i] / erow[i]) / c->tau;
            if (r > pres) pres = r;
            const double sv = fabs(c->s[i] / erow[i]) / c->tau;
            if (sv > sn) sn = sv;
            const double zv = fabs(c->z[i] * erow[i] / cs) / c->tau;
            if (zv > zn) zn = zv;
        }
        for (int64_t j = 0; j < n; j++) {
            const double r = fabs(c->rx[j] / (dcol[j] * cs)) / c->tau;
            if (r > dres) dres = r;
            const double xv = fabs(c->x[j] * dcol[j]) / c->tau;
            if (xv > xn) xn = xv;
        }
        const double t2 = c->tau * c->tau;
        const double pobj = (0.5 * xpx / t2 + qx / c->tau) / cs;
        const double dobj = (-0.5 * xpx / t2 - bz / c->tau) / cs;
        const double prel = pres / (1.0 + norm_b + xn + sn);
        const double drel = dres / (1.0 + norm_q + xn + zn);
        const double small = fabs(pobj) < fabs(dobj) ? fabs(pobj) : fabs(dobj);
        const double comp = dot(c->s, c->z, m) / cs / t2 / (1.0 + small);
        const double gap = fmax(fabs(pobj - dobj) / (1.0 + small), comp);
        const double mu = (dot(c->s, c->z, m) + c->tau * c->kappa) /
                          (double)(c->degree + 1);
        jm_log(log, JAOS_LOG_DETAIL,
               "conic %3lld: pobj %+.10e dobj %+.10e pres %.2e dres %.2e "
               "gap %.2e mu %.2e tau %.2e kappa %.2e",
               (long long)it, pobj, dobj, prel, drel, gap, mu, c->tau,
               c->kappa);
        const bool within = prel <= CONIC_TOL_STALL &&
                            drel <= CONIC_TOL_STALL && gap <= CONIC_TOL_STALL;
        if (within || (!near && prel <= loose && drel <= loose &&
                       gap <= loose)) {
            near = near || within;
            rough = true;
            out->pobj = pobj;
            out->dobj = dobj;
            for (int64_t j = 0; j < n; j++)
                out->x[j] = c->x[j] * dcol[j] / c->tau;
            for (int64_t i = 0; i < m; i++) {
                out->s[i] = c->s[i] / erow[i] / c->tau;
                out->z[i] = c->z[i] * erow[i] / cs / c->tau;
            }
            if (prel <= CONIC_TOL && drel <= CONIC_TOL && gap <= CONIC_TOL) {
                out->status = JAOS_SOLVE_OPTIMAL;
                break;
            }
        }
        double inf_ratio = HUGE_VAL, unb_ratio = HUGE_VAL;
        if (bz < 0.0 && c->tau < c->kappa) {
            double worst = 0.0;
            for (int64_t j = 0; j < n; j++) {
                const double v = fabs(c->atz[j] / dcol[j]);
                if (v > worst)
                    worst = v;
            }
            inf_ratio = worst / -bz;
        }
        if (qx < 0.0 && c->tau < c->kappa) {
            double worst = 0.0;
            for (int64_t i = 0; i < m; i++) {
                const double v = fabs((c->t3[i] + c->s[i]) / erow[i]);
                if (v > worst)
                    worst = v;
            }
            for (int64_t j = 0; j < n; j++) {
                const double v = fabs(c->px[j] / (dcol[j] * cs));
                if (v > worst)
                    worst = v;
            }
            unb_ratio = worst / (-qx / cs);
        }
        if (inf_ratio <= CONIC_TOL_INFEAS) {
            set_infeasible(c, out, bz);
            break;
        }
        if (unb_ratio <= CONIC_TOL_INFEAS) {
            set_unbounded(c, out, -qx / cs);
            break;
        }
        const double merit = fmax(fmax(prel, drel), gap);
        if (merit < best_merit) {
            best_merit = merit;
            since = 0;
        } else if (rough && ++since >= CONIC_STALL_ITERS) {
            jm_log(log, JAOS_LOG_SUMMARY, "conic: no progress for %lld "
                   "iterations; stopping", (long long)since);
            break;
        }

        if (log != nullptr && log->cfg.work_limit > 0 &&
            c->work.units >= log->cfg.work_limit) {
            out->status = JAOS_SOLVE_WORK_LIMIT;
            break;
        }
        if (log != nullptr && log->cfg.time_limit > 0.0 &&
            jm_monotonic_seconds() - started >= log->cfg.time_limit) {
            out->status = JAOS_SOLVE_TIME_LIMIT;
            break;
        }

        if (!nt_scaling(c)) {
            jm_log(log, JAOS_LOG_SUMMARY, "conic: an exponential cone's point "
                   "has no scaling left at iteration %lld; stopping",
                   (long long)it);
            break;
        }
        fill_h(c);
        st = jm_ldlt_numeric(&c->ldl, c->kv, c->ksign, CONIC_PIVOT, &c->work);
        if (st != JAOS_OK)
            break;

        for (int64_t j = 0; j < n; j++)
            c->rhx[j] = -c->q[j];
        for (int64_t i = 0; i < m; i++)
            c->rhz[i] = c->b[i];
        kkt_solve(c, c->rhx, c->rhz, c->dx2, c->dz2);
        for (int64_t j = 0; j < n; j++)
            c->xi[j] = c->x[j] / c->tau;
        mul_p(c, c->xi, c->pxi);
        double den;
        {
            for (int64_t j = 0; j < n; j++)
                c->tm[j] = c->xi[j] - c->dx2[j];
            mul_p(c, c->tm, c->tm2);
            const double apart = dot(c->tm, c->tm2, n);
            mul_p(c, c->dx2, c->tm2);
            const double aown = dot(c->dx2, c->tm2, n);
            den = -(c->kappa / c->tau - dot(c->q, c->dx2, n) -
                    dot(c->b, c->dz2, m) + apart - aown);
        }

        jordan_prod(c, c->lambda, c->lambda, c->kr);
        for (int64_t i = 0; i < m; i++)
            c->ds[i] = c->kr[i];
        exp_shift(c, c->s, c->ds);
        double dka = 0.0;
        const double dta = direction(c, c->ds, c->tau * c->kappa, 1.0, rt,
                                     den, c->dxa, c->dza, c->dsa, &dka);
        const double ab = step_to_boundary(c, c->dsa, c->dza, dta, dka);
        const double aa = exp_step(c, c->dsa, c->dza, dta, dka,
                                   ab < 1.0 ? ab : 1.0, false);
        const double om = 1.0 - (aa < 1.0 ? aa : 1.0);
        const double sigma = om * om * om;

        apply_w(c, c->dsa, c->tm, true);
        apply_w(c, c->dza, c->tm2, false);
        jordan_prod(c, c->tm, c->tm2, c->ds);
        for (int64_t i = 0; i < m; i++)
            c->ds[i] += c->kr[i] - sigma * mu * c->e[i];
        for (int64_t k = c->ncone - c->nexp; k < c->ncone; k++) {
            const int64_t o = c->cone[k].start;
            const jm_exp_block *const b = &c->exp[c->cone[k].aux];
            jm_exp_third(b, c->dsa + o, c->dza + o, c->tm + o);
            for (int64_t t = 0; t < 3; t++)
                c->ds[o + t] = c->s[o + t] - sigma * mu * b->mate[t] -
                               c->tm[o + t];
        }
        const double dk = c->tau * c->kappa + dta * dka - sigma * mu;
        double dkk = 0.0;
        double *dx = c->dxa, *dz = c->dza, *dsn = c->dsa;
        const double dt = direction(c, c->ds, dk, 1.0 - sigma, rt, den, dx,
                                    dz, dsn, &dkk);
        double alpha = CONIC_STEP * step_to_boundary(c, dsn, dz, dt, dkk);
        if (alpha > 1.0)
            alpha = 1.0;
        alpha = exp_step(c, dsn, dz, dt, dkk, alpha, true);
        bool finite = isfinite(dt) && isfinite(dkk);
        for (int64_t j = 0; j < n && finite; j++)
            finite = isfinite(dx[j]);
        for (int64_t i = 0; i < m && finite; i++)
            finite = isfinite(dz[i]) && isfinite(dsn[i]);
        if (!finite || !(alpha > CONIC_STALL_STEP)) {
            jm_log(log, JAOS_LOG_SUMMARY,
                   "conic: the step fell to %.3e at iteration %lld%s; stopping",
                   finite ? alpha : 0.0, (long long)it,
                   finite ? "" : ", the direction not finite");
            if (inf_ratio <= CONIC_TOL_INFEAS_STALL) {
                set_infeasible(c, out, bz);
                out->relaxed = true;
            } else if (unb_ratio <= CONIC_TOL_INFEAS_STALL) {
                set_unbounded(c, out, -qx / cs);
                out->relaxed = true;
            }
            it++;
            break;
        }
        for (int64_t j = 0; j < n; j++)
            c->x[j] += alpha * dx[j];
        for (int64_t i = 0; i < m; i++) {
            c->z[i] += alpha * dz[i];
            c->s[i] += alpha * dsn[i];
        }
        c->tau += alpha * dt;
        c->kappa += alpha * dkk;
    }
    out->iters = it;
    if (st == JAOS_OK && rough && out->status == JAOS_SOLVE_NUMERICAL_ERROR) {
        out->status = JAOS_SOLVE_OPTIMAL;
        out->relaxed = !near;
        jm_log(log, JAOS_LOG_SUMMARY,
               "conic: the walk stopped short of %.0e and its last point "
               "within %.0e stands%s", CONIC_TOL,
               near ? CONIC_TOL_STALL : loose,
               near ? "" : " if the checker passes it");
    }

done:
    *work = c->work;
    ck_free(c);
    return st;
}

constexpr double  CONIC_PSD_TOL  = 1e-10;
constexpr int64_t CONIC_QC_DENSE = 3000;
constexpr int64_t CONIC_QC_GROUP = 64;
constexpr int64_t CONIC_QC_SPLIT = 300;
constexpr int64_t CONIC_QC_SPARSE = 8;
constexpr double  CONIC_QC_RIDGE = 1e-10;
constexpr double  CONIC_RAY_ZERO = 1e-7;
constexpr int64_t CONIC_CERT_TILT = 32;
constexpr int64_t CONIC_CERT_SWEEPS = 1;
constexpr int64_t CONIC_CERT_CALLS = 1024;
constexpr double  CONIC_RAY_ACTIVE = 1e-6;
constexpr int64_t CONIC_RAY_ITERS = 100;
constexpr double  CONIC_RAY_TOL   = 1e-24;

typedef struct {
    int64_t row, col;
    double v;
} cm_trip;

typedef struct {
    cm_trip *t;
    int64_t n, cap;
    double *b;
    int64_t nb, bcap;
} cm_rows;

static bool cm_put(cm_rows *r, int64_t col, double v)
{
    if (!JM_GROW(r->t, r->cap, r->n + 1))
        return false;
    r->t[r->n++] = (cm_trip){r->nb, col, v};
    return true;
}

static bool cm_end(cm_rows *r, double b)
{
    if (!JM_GROW(r->b, r->bcap, r->nb + 1))
        return false;
    r->b[r->nb++] = b;
    return true;
}

typedef struct {
    int sgn;
    int64_t k, r;
    int64_t *cols;
    double *f;
    double u;
} cm_qc;

static void cm_qc_free(cm_qc *q)
{
    free(q->cols);
    free(q->f);
    memset(q, 0, sizeof *q);
}

int64_t jm_row_quadratic_count(const jaos_model *m, int64_t i)
{
    return m->rq_start != nullptr ? m->rq_start[i + 1] - m->rq_start[i] : 0;
}

static int cmp_i64(const void *a, const void *b)
{
    const int64_t x = *(const int64_t *)a, y = *(const int64_t *)b;
    return (x > y) - (x < y);
}

static int64_t cm_col_at(const int64_t *cols, int64_t k, int64_t c)
{
    for (int64_t lo = 0, hi = k - 1; lo <= hi;) {
        const int64_t mid = lo + (hi - lo) / 2;
        if (cols[mid] == c)
            return mid;
        if (cols[mid] < c)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return -1;
}

jaos_status jm_row_quadratic_factor(jaos_model *m, int64_t i, int sgn,
                                    const uint8_t *spare, int64_t *k_out,
                                    int64_t *r_out, int64_t **cols_out,
                                    double **f_out)
{
    *k_out = *r_out = 0;
    *cols_out = nullptr;
    *f_out = nullptr;
    const int64_t b = m->rq_start[i], e = m->rq_start[i + 1];
    int64_t *cols = jm_alloc_array(2 * (e - b) > 0 ? 2 * (e - b) : 1,
                                   sizeof *cols);
    if (cols == nullptr)
        return JAOS_ERR_OUT_OF_MEMORY;
    int64_t k = 0;
    for (int64_t p = b; p < e; p++) {
        cols[k++] = m->rq_i[p];
        cols[k++] = m->rq_j[p];
    }
    qsort(cols, (size_t)k, sizeof *cols, cmp_i64);
    int64_t u = 0;
    for (int64_t t = 0; t < k; t++)
        if ((u == 0 || cols[u - 1] != cols[t]) &&
            (spare == nullptr || !spare[cols[t]]))
            cols[u++] = cols[t];
    k = u;
    if (k > CONIC_QC_DENSE) {
        free(cols);
        jm_set_err(m, "row %lld has a quadratic part over %lld "
                   "columns; JAOS factors one of at most %lld",
                   (long long)i, (long long)k, (long long)CONIC_QC_DENSE);
        return JAOS_ERR_INVALID_INPUT;
    }
    double *a = jm_calloc_array(k * k > 0 ? k * k : 1, sizeof *a);
    double *l = jm_calloc_array(k * k > 0 ? k * k : 1, sizeof *l);
    int64_t *perm = jm_alloc_array(k > 0 ? k : 1, sizeof *perm);
    if (a == nullptr || l == nullptr || perm == nullptr) {
        free(cols); free(a); free(l); free(perm);
        return JAOS_ERR_OUT_OF_MEMORY;
    }
    for (int64_t p = b; p < e; p++) {
        const int64_t ri = cm_col_at(cols, k, m->rq_i[p]);
        const int64_t ci = cm_col_at(cols, k, m->rq_j[p]);
        if (ri < 0 || ci < 0)
            continue;
        const double v = sgn * m->rq_v[p];
        a[ri * k + ci] += v;
        if (ri != ci)
            a[ci * k + ri] += v;
    }
    double big = 0.0;
    for (int64_t t = 0; t < k * k; t++)
        if (fabs(a[t]) > big)
            big = fabs(a[t]);
    const double tol = CONIC_PSD_TOL * (big > 0.0 ? big : 1.0);
    for (int64_t t = 0; t < k; t++)
        perm[t] = t;
    int64_t r = 0;
    jaos_status st = JAOS_OK;
    for (; r < k; r++) {
        int64_t piv = r;
        for (int64_t t = r + 1; t < k; t++)
            if (a[t * k + t] > a[piv * k + piv])
                piv = t;
        if (a[piv * k + piv] <= tol) {
            for (int64_t s = r; s < k && st == JAOS_OK; s++)
                for (int64_t t = r; t < k; t++)
                    if (fabs(a[s * k + t]) > tol ||
                        (s == t && a[s * k + t] < -tol)) {
                        st = JAOS_ERR_INVALID_INPUT;
                        break;
                    }
            break;
        }
        if (piv != r) {
            for (int64_t t = 0; t < k; t++) {
                double x = a[r * k + t];
                a[r * k + t] = a[piv * k + t];
                a[piv * k + t] = x;
            }
            for (int64_t t = 0; t < k; t++) {
                double x = a[t * k + r];
                a[t * k + r] = a[t * k + piv];
                a[t * k + piv] = x;
            }
            for (int64_t t = 0; t < r; t++) {
                double x = l[r * k + t];
                l[r * k + t] = l[piv * k + t];
                l[piv * k + t] = x;
            }
            int64_t x = perm[r];
            perm[r] = perm[piv];
            perm[piv] = x;
        }
        const double d = sqrt(a[r * k + r]);
        l[r * k + r] = d;
        for (int64_t s = r + 1; s < k; s++)
            l[s * k + r] = a[s * k + r] / d;
        for (int64_t s = r + 1; s < k; s++)
            for (int64_t t = r + 1; t < k; t++)
                a[s * k + t] -= l[s * k + r] * l[t * k + r];
    }
    free(a);
    if (st != JAOS_OK) {
        free(cols); free(l); free(perm);
        return st;
    }
    double *f = jm_calloc_array(r * k > 0 ? r * k : 1, sizeof *f);
    if (f == nullptr) {
        free(cols); free(l); free(perm);
        return JAOS_ERR_OUT_OF_MEMORY;
    }
    for (int64_t t = 0; t < r; t++)
        for (int64_t s = t; s < k; s++)
            f[t * k + perm[s]] = l[s * k + t];
    free(l);
    free(perm);
    *k_out = k;
    *r_out = r;
    *cols_out = cols;
    *f_out = f;
    return JAOS_OK;
}

constexpr int64_t CONIC_NEWTON_STEPS = 2;
constexpr double CONIC_FINISH_REG = 1e-11;
constexpr int64_t CONIC_NEWTON_ROUNDS = 4;
constexpr int64_t CONIC_SQP_ROUNDS = 8;
constexpr double  CONIC_SQP_PROX = 1e-4;
constexpr double  CONIC_LOOSE_MARGIN = 1e-9;

static void cm_add_product(double *s, double *c, double a, double b)
{
    const double p = a * b;
    jm_obj_add(s, c, p);
    const double e = jm_two_product_residue(a, b, p);
    if (e != 0.0)
        jm_obj_add(s, c, e);
}

static bool cm_active(double v, double lo, double hi, double dual,
                      double *target)
{
    if (isfinite(lo) && lo == hi) {
        *target = lo;
        return true;
    }
    const double dl = isfinite(lo) ? fabs(v - lo) : HUGE_VAL;
    const double du = isfinite(hi) ? fabs(v - hi) : HUGE_VAL;
    const double slack = dl < du ? dl : du;
    if (!(slack <= fabs(dual)))
        return false;
    *target = dl < du ? lo : hi;
    return true;
}

static double cm_soc_gap(const jaos_model *m, int64_t k, const double *v,
                         bool by_col, double scale, double *big)
{
    const int64_t b = m->cone_start[k], d = m->cone_start[k + 1] - b;
    constexpr double RT = 0.70710678118654752440;
    double head = 0.0, r2 = 0.0;
    *big = 0.0;
    for (int64_t t = 0; t < d; t++) {
        const double e = scale * (by_col ? v[m->cone_col[b + t]] : v[b + t]);
        if (fabs(e) > *big)
            *big = fabs(e);
        if (t == 0)
            head = e;
        else if (t > 1 || m->cone_type[k] != JAOS_CONE_ROTATED)
            r2 += e * e;
    }
    if (m->cone_type[k] == JAOS_CONE_ROTATED) {
        const double e0 = head;
        const double e1 = scale * (by_col ? v[m->cone_col[b + 1]] : v[b + 1]);
        head = RT * (e0 + e1);
        const double q = RT * (e0 - e1);
        r2 += q * q;
    }
    return head - sqrt(r2);
}

static int cm_cone_face(const jaos_model *m, int64_t k, const double *x,
                        const double *z, double sigma, double *w)
{
    const int64_t b = m->cone_start[k], d = m->cone_start[k + 1] - b;
    const int64_t *c = m->cone_col + b;
    double xbig = 0.0, zbig = 0.0;
    if (m->cone_type[k] == JAOS_CONE_EXPONENTIAL) {
        double s[3], y[3];
        for (int64_t t = 0; t < 3; t++) {
            s[t] = x[c[t]];
            y[t] = sigma * z[b + t];
            xbig = fmax(xbig, fabs(s[t]));
            zbig = fmax(zbig, fabs(y[t]));
        }
        double gap = 0.0, grad[3], bend[3];
        if (zbig <= jm_exp_depth(s, false))
            return 1;
        if (xbig <= jm_exp_depth(y, true))
            return 0;
        const bool high = s[2] > 0.0;
        if (jm_exp_surface(s, high, &gap, grad, bend) &&
            -gap < (high ? -y[2] : y[0]))
            return high ? 5 : 2;
        return s[2] < 0.0 && s[1] < y[1] ? 3 : 4;
    }
    const double xgap = cm_soc_gap(m, k, x, true, 1.0, &xbig);
    const double zgap = cm_soc_gap(m, k, z, false, sigma, &zbig);
    if (zbig <= xgap)
        return 1;
    if (xbig <= zgap)
        return 0;
    if (m->cone_type[k] == JAOS_CONE_ROTATED) {
        w[0] = x[c[1]];
        w[1] = x[c[0]];
        for (int64_t t = 2; t < d; t++)
            w[t] = -x[c[t]];
    } else {
        w[0] = x[c[0]];
        for (int64_t t = 1; t < d; t++)
            w[t] = -x[c[t]];
    }
    return 2;
}

typedef struct {
    int64_t r, c, seq;
    double v;
} cm_ent;

typedef struct {
    cm_ent *e;
    int64_t n, cap;
} cm_ents;

static int cmp_ent(const void *pa, const void *pb)
{
    const cm_ent *a = pa, *b = pb;
    if (a->c != b->c)
        return (a->c > b->c) - (a->c < b->c);
    if (a->r != b->r)
        return (a->r > b->r) - (a->r < b->r);
    return (a->seq > b->seq) - (a->seq < b->seq);
}

static bool ent_put(cm_ents *s, int64_t r, int64_t c, double v)
{
    if (!JM_GROW(s->e, s->cap, s->n + 2))
        return false;
    s->e[s->n] = (cm_ent){r, c, s->n, v};
    s->n++;
    if (r != c) {
        s->e[s->n] = (cm_ent){c, r, s->n, v};
        s->n++;
    }
    return true;
}

static const double cm_rt = 0.70710678118654752440;

static double cm_head(bool rot, int64_t t)
{
    if (rot)
        return t < 2 ? cm_rt : 0.0;
    return t == 0 ? 1.0 : 0.0;
}

static int64_t cm_member(bool rot, int64_t t, double *coef)
{
    *coef = 1.0;
    if (rot && t < 2) {
        *coef = t == 0 ? cm_rt : -cm_rt;
        return 0;
    }
    return t - 1;
}

static void cm_cone_grad(const jaos_model *m, int64_t k, const double *x,
                         double *v, double *g, double *vn, double *hval)
{
    const int64_t b = m->cone_start[k], d = m->cone_start[k + 1] - b;
    const int64_t *c = m->cone_col + b;
    const bool rot = m->cone_type[k] == JAOS_CONE_ROTATED;
    double h = 0.0;
    for (int64_t t = 0; t < d; t++)
        if (cm_head(rot, t) != 0.0)
            h += cm_head(rot, t) * x[c[t]];
    for (int64_t a = 0; a + 1 < d; a++)
        v[a] = 0.0;
    for (int64_t t = 0; t < d; t++) {
        double coef;
        const int64_t a = cm_member(rot, t, &coef);
        if (a >= 0)
            v[a] += coef * x[c[t]];
    }
    double r2 = 0.0;
    for (int64_t a = 0; a + 1 < d; a++)
        r2 += v[a] * v[a];
    const double nv = sqrt(r2);
    for (int64_t t = 0; t < d; t++) {
        double coef;
        const int64_t a = cm_member(rot, t, &coef);
        double s = -cm_head(rot, t);
        if (a >= 0)
            s += coef * v[a] / nv;
        g[t] = s;
    }
    *vn = nv;
    *hval = h;
}

static bool cm_exp_surface(const jaos_model *m, int64_t k, const double *x,
                           bool high, double *gap, double *grad, double *bend)
{
    const int64_t *const c = m->cone_col + m->cone_start[k];
    const double s[3] = {x[c[0]], x[c[1]], x[c[2]]};
    return jm_exp_surface(s, high, gap, grad, bend);
}

static void cm_term_sizes(const jaos_model *m, const double *x, double *fs)
{
    const int64_t n = m->num_col;
    for (int64_t j = 0; j < n; j++) {
        fs[j] = fabs(m->col_cost[j]);
        if (m->col_quad != nullptr)
            fs[j] += fabs(m->col_quad[j] * x[j]);
        for (int64_t p = m->a_start[j]; p < m->a_start[j + 1]; p++)
            fs[j] += fabs(m->a_value[p] * m->sol_dual[m->a_index[p]]);
    }
    for (int64_t j = 0; m->q_start != nullptr && j < n; j++)
        for (int64_t p = m->q_start[j]; p < m->q_start[j + 1]; p++) {
            fs[m->q_index[p]] += fabs(m->q_value[p] * x[j]);
            fs[j] += fabs(m->q_value[p] * x[m->q_index[p]]);
        }
    for (int64_t i = 0; m->rq_start != nullptr && i < m->num_row; i++)
        for (int64_t p = m->rq_start[i]; p < m->rq_start[i + 1]; p++) {
            const int64_t r = m->rq_i[p], c = m->rq_j[p];
            const double yv = m->sol_dual[i] * m->rq_v[p];
            fs[r] += fabs(yv * x[c]);
            if (r != c)
                fs[c] += fabs(yv * x[r]);
        }
    for (int64_t k = 0; k < m->num_cone; k++)
        for (int64_t t = m->cone_start[k]; t < m->cone_start[k + 1]; t++)
            fs[m->cone_col[t]] += fabs(m->sol_cone[t]);
    for (int64_t j = 0; j < n; j++)
        if (!(fs[j] > 1.0) || !isfinite(fs[j]))
            fs[j] = 1.0;
    double obj = m->obj_offset;
    for (int64_t j = 0; j < n; j++) {
        obj += m->col_cost[j] * x[j];
        if (m->col_quad != nullptr)
            obj += 0.5 * m->col_quad[j] * x[j] * x[j];
    }
    for (int64_t j = 0; m->q_start != nullptr && j < n; j++)
        for (int64_t p = m->q_start[j]; p < m->q_start[j + 1]; p++)
            obj += m->q_value[p] * x[j] * x[m->q_index[p]];
    const double room = 1.0 + 2.0 * fabs(obj);
    for (int64_t j = 0; j < n && isfinite(room); j++) {
        double far = 0.0;
        if (isfinite(m->col_lower[j]) && fabs(x[j] - m->col_lower[j]) > far)
            far = fabs(x[j] - m->col_lower[j]);
        if (isfinite(m->col_upper[j]) && fabs(x[j] - m->col_upper[j]) > far)
            far = fabs(x[j] - m->col_upper[j]);
        if (far > 0.0 && room / far < fs[j])
            fs[j] = room / far;
    }
}

static jaos_status newton_polish(jaos_model *m, jm_work *work,
                                 const bool *skip, bool *moved, int mode,
                                 bool wide, bool fine)
{
    const int64_t n = m->num_col, nr = m->num_row, nk = m->num_cone;
    const int64_t members = nk > 0 ? m->cone_start[nk] : 0;
    const double sigma = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    jaos_status st = JAOS_OK;
    int64_t na = 0, widest = 1;
    for (int64_t k = 0; k < nk; k++) {
        const int64_t d = m->cone_start[k + 1] - m->cone_start[k];
        if (d > widest)
            widest = d;
    }
    const int64_t acap = nr + n + nk + members + 1;
    int64_t *akind = jm_alloc_array(acap, sizeof *akind);
    int64_t *aidx = jm_alloc_array(acap, sizeof *aidx);
    int64_t *yat = jm_alloc_array(acap, sizeof *yat);
    double *atgt = jm_alloc_array(acap, sizeof *atgt);
    int *face = jm_calloc_array(nk > 0 ? nk : 1, sizeof *face);
    double *cv = jm_alloc_array(widest, sizeof *cv);
    double *cg = jm_alloc_array(widest, sizeof *cg);
    double *x = jm_alloc_array(n > 0 ? n : 1, sizeof *x);
    double *best = jm_alloc_array(n > 0 ? n : 1, sizeof *best);
    double *fr = jm_alloc_array(n > 0 ? n : 1, sizeof *fr);
    double *frc = jm_alloc_array(n > 0 ? n : 1, sizeof *frc);
    double *ny = jm_calloc_array(nr > 0 ? nr : 1, sizeof *ny);
    double *nz = jm_calloc_array(members > 0 ? members : 1, sizeof *nz);
    double *nd = jm_calloc_array(n > 0 ? n : 1, sizeof *nd);
    double *nact = jm_calloc_array(nr > 0 ? nr : 1, sizeof *nact);
    double *fs = jm_calloc_array(n > 0 ? n : 1, sizeof *fs);
    double *lam = nullptr, *lbest = nullptr, *rhs = nullptr, *sol = nullptr;
    double *res = nullptr, *kv = nullptr;
    int64_t *ks = nullptr, *ki = nullptr;
    int8_t *sign = nullptr;
    cm_ents ents = {0};
    jm_chol ldl;
    jm_chol_init(&ldl);
    if (akind == nullptr || aidx == nullptr || yat == nullptr ||
        atgt == nullptr || face == nullptr || cv == nullptr ||
        cg == nullptr || x == nullptr || best == nullptr || fr == nullptr ||
        frc == nullptr || ny == nullptr || nz == nullptr || nd == nullptr ||
        nact == nullptr || fs == nullptr) {
        st = JAOS_ERR_OUT_OF_MEMORY;
        goto done;
    }
    memcpy(x, m->sol_col, (size_t)n * sizeof *x);
    cm_term_sizes(m, x, fs);
    double fsmax = 1.0;
    for (int64_t j = 0; j < n; j++)
        if (fs[j] > fsmax)
            fsmax = fs[j];
    const double dtol = jm_primal_tolerance(m);
    for (int64_t i = 0; i < nr; i++) {
        if (!cm_active(m->sol_row[i], m->row_lower[i], m->row_upper[i],
                       m->sol_dual[i], &atgt[na])) {
            const double lo = m->row_lower[i], hi = m->row_upper[i];
            const double v = m->sol_row[i];
            const double dl = isfinite(lo) ? fabs(v - lo) : HUGE_VAL;
            const double du = isfinite(hi) ? fabs(v - hi) : HUGE_VAL;
            if (mode == 0 || !wide || !(fabs(m->sol_dual[i]) > dtol) ||
                (dl == HUGE_VAL && du == HUGE_VAL))
                continue;
            atgt[na] = dl < du ? lo : hi;
        }
        akind[na] = 0;
        aidx[na++] = i;
    }
    for (int64_t k = 0; k < nk; k++) {
        face[k] = cm_cone_face(m, k, x, m->sol_cone, sigma,
                               nz + m->cone_start[k]);
        if (face[k] != 2 && face[k] != 5)
            continue;
        akind[na] = 1;
        aidx[na] = k;
        atgt[na++] = 0.0;
    }
    for (int64_t t = 0; t < members; t++)
        nz[t] = 0.0;
    for (int64_t k = 0; k < nk; k++)
        for (int64_t t = m->cone_start[k];
             face[k] == 0 && t < m->cone_start[k + 1]; t++) {
            akind[na] = 3;
            aidx[na] = t;
            atgt[na++] = 0.0;
        }
    for (int64_t k = 0; k < nk; k++)
        for (int64_t t = m->cone_start[k];
             face[k] == 3 && t < m->cone_start[k] + 2; t++)
            if (x[m->cone_col[t]] < fabs(m->sol_cone[t])) {
                akind[na] = 3;
                aidx[na] = t;
                atgt[na++] = 0.0;
            }
    for (int64_t j = 0; j < n; j++) {
        if (skip != nullptr && skip[j])
            continue;
        if (!cm_active(x[j], m->col_lower[j], m->col_upper[j],
                       m->sol_redcost[j], &atgt[na]))
            continue;
        akind[na] = 2;
        aidx[na++] = j;
    }
    if (na == 0)
        goto done;
    int64_t kn = n + na;
    for (int64_t a = 0; a < na; a++) {
        yat[a] = -1;
        if (mode == 0 && akind[a] == 1 &&
            m->cone_start[aidx[a] + 1] - m->cone_start[aidx[a]] >
                CONIC_NEWTON_WIDE)
            yat[a] = kn++;
    }
    lam = jm_alloc_array(na, sizeof *lam);
    lbest = jm_alloc_array(na, sizeof *lbest);
    rhs = jm_alloc_array(kn, sizeof *rhs);
    sol = jm_alloc_array(kn, sizeof *sol);
    res = jm_alloc_array(kn, sizeof *res);
    sign = jm_alloc_array(kn, sizeof *sign);
    if (lam == nullptr || lbest == nullptr || rhs == nullptr ||
        sol == nullptr || res == nullptr || sign == nullptr) {
        st = JAOS_ERR_OUT_OF_MEMORY;
        goto done;
    }
    for (int64_t k = 0; k < kn; k++)
        sign[k] = k < n ? 1 : -1;
    for (int64_t a = 0; a < na; a++) {
        if (akind[a] == 0) {
            lam[a] = sigma * m->sol_dual[aidx[a]];
        } else if (akind[a] == 2) {
            lam[a] = sigma * m->sol_redcost[aidx[a]];
        } else if (akind[a] == 3) {
            lam[a] = sigma * m->sol_cone[aidx[a]];
        } else {
            const int64_t k = aidx[a], b = m->cone_start[k];
            const int64_t d = m->cone_start[k + 1] - b;
            double vn, hv, bend[3];
            if (m->cone_type[k] == JAOS_CONE_EXPONENTIAL)
                (void)cm_exp_surface(m, k, x, face[k] == 5, &hv, cg, bend);
            else
                cm_cone_grad(m, k, x, cv, cg, &vn, &hv);
            double zg = 0.0, gg = 0.0;
            for (int64_t t = 0; t < d; t++) {
                zg += sigma * m->sol_cone[b + t] * cg[t];
                gg += cg[t] * cg[t];
            }
            lam[a] = gg > 0.0 ? zg / gg : 0.0;
        }
    }

    double worst_best = HUGE_VAL;
    const double row_reg = mode == 0 && fine ? CONIC_FINISH_REG : CONIC_REG;
    int64_t step = 0;
    bool symbolic = false;
    for (;; step++) {
        for (int64_t j = 0; j < n; j++) {
            fr[j] = 0.0;
            frc[j] = 0.0;
        }
        for (int64_t j = 0; j < n; j++) {
            jm_obj_add(&fr[j], &frc[j], sigma * m->col_cost[j]);
            if (m->col_quad != nullptr && m->col_quad[j] != 0.0)
                cm_add_product(&fr[j], &frc[j], sigma * m->col_quad[j], x[j]);
            for (int64_t p = m->q_start != nullptr ? m->q_start[j] : 0;
                 m->q_start != nullptr && p < m->q_start[j + 1]; p++) {
                const int64_t i = m->q_index[p];
                cm_add_product(&fr[i], &frc[i], sigma * m->q_value[p], x[j]);
                cm_add_product(&fr[j], &frc[j], sigma * m->q_value[p], x[i]);
            }
        }
        ents.n = 0;
        bool ok = true;
        for (int64_t j = 0; j < n && ok; j++) {
            double h = CONIC_REG;
            if (m->col_quad != nullptr)
                h += sigma * m->col_quad[j];
            double wj = fs[j] / fsmax;
            wj = wj * wj > CONIC_REG ? wj * wj : CONIC_REG;
            ok = ent_put(&ents, j, j, mode == 2 ? wj : mode == 1 ? 1.0 : h);
            for (int64_t p = m->q_start != nullptr ? m->q_start[j] : 0;
                 ok && mode == 0 && m->q_start != nullptr &&
                 p < m->q_start[j + 1]; p++)
                ok = ent_put(&ents, m->q_index[p], j, sigma * m->q_value[p]);
        }
        double worst = 0.0;
        bool lost = false;
        for (int64_t a = 0; a < na && ok; a++) {
            const int64_t row = n + a;
            double cval = 0.0, cvalc = 0.0;
            if (akind[a] == 0) {
                const int64_t i = aidx[a];
                for (int64_t p = m->ar_start[i]; p < m->ar_start[i + 1]; p++) {
                    const int64_t j = m->ar_index[p];
                    cm_add_product(&cval, &cvalc, m->ar_value[p], x[j]);
                    cm_add_product(&fr[j], &frc[j], -lam[a], m->ar_value[p]);
                    ok = ok && ent_put(&ents, row, j, m->ar_value[p]);
                }
                for (int64_t p = m->rq_start != nullptr ? m->rq_start[i] : 0;
                     ok && m->rq_start != nullptr && p < m->rq_start[i + 1];
                     p++) {
                    const int64_t r = m->rq_i[p], c = m->rq_j[p];
                    const double v = m->rq_v[p];
                    cm_add_product(&cval, &cvalc,
                                   (r == c ? 0.5 : 1.0) * v * x[r], x[c]);
                    cm_add_product(&fr[r], &frc[r], -lam[a] * v, x[c]);
                    ok = ent_put(&ents, row, r, v * x[c]) &&
                         (mode != 0 || ent_put(&ents, r, c, -lam[a] * v));
                    if (r != c) {
                        cm_add_product(&fr[c], &frc[c], -lam[a] * v, x[r]);
                        ok = ok && ent_put(&ents, row, c, v * x[r]);
                    }
                }
                jm_obj_add(&cval, &cvalc, -atgt[a]);
            } else if (akind[a] == 1 &&
                       m->cone_type[aidx[a]] == JAOS_CONE_EXPONENTIAL) {
                const int64_t *const c = m->cone_col + m->cone_start[aidx[a]];
                double bend[3];
                if (!cm_exp_surface(m, aidx[a], x, face[aidx[a]] == 5, &cval,
                                    cg, bend)) {
                    lost = true;
                    break;
                }
                for (int64_t t = 0; t < 3 && ok; t++) {
                    cm_add_product(&fr[c[t]], &frc[c[t]], -lam[a], cg[t]);
                    ok = ent_put(&ents, row, c[t], cg[t]);
                    for (int64_t s = 0; s <= t && ok && mode == 0; s++)
                        ok = ent_put(&ents, c[t], c[s],
                                     -lam[a] * bend[t] * bend[s]);
                }
            } else if (akind[a] == 1) {
                const int64_t k = aidx[a], b = m->cone_start[k];
                const int64_t d = m->cone_start[k + 1] - b;
                const bool rot = m->cone_type[k] == JAOS_CONE_ROTATED;
                double vn, hv;
                cm_cone_grad(m, k, x, cv, cg, &vn, &hv);
                cval = vn - hv;
                const double gam = -lam[a] / vn, root = sqrt(fabs(gam));
                for (int64_t t = 0; t < d && ok; t++) {
                    const int64_t j = m->cone_col[b + t];
                    cm_add_product(&fr[j], &frc[j], -lam[a], cg[t]);
                    ok = ent_put(&ents, row, j, cg[t]);
                    if (mode != 0)
                        continue;
                    double ct;
                    const int64_t at = cm_member(rot, t, &ct);
                    const double ut = at >= 0 ? 0.0 + ct * cv[at] / vn : 0.0;
                    if (yat[a] >= 0) {
                        ok = ok && ent_put(&ents, j, yat[a],
                                           gam >= 0.0 ? -root * ut : root * ut);
                        for (int64_t s = rot && t == 1 ? 0 : t; s <= t && ok;
                             s++) {
                            double cs;
                            const int64_t as = cm_member(rot, s, &cs);
                            const double p = at >= 0 && at == as ? ct * cs : 0.0;
                            ok = ent_put(&ents, j, m->cone_col[b + s], gam * p);
                        }
                        continue;
                    }
                    for (int64_t s = 0; s <= t && ok; s++) {
                        double cs;
                        const int64_t as = cm_member(rot, s, &cs);
                        const double us = as >= 0 ? 0.0 + cs * cv[as] / vn : 0.0;
                        double hts = at >= 0 && at == as ? 0.0 + ct * cs : 0.0;
                        hts = (hts - ut * us) / vn;
                        ok = ent_put(&ents, j, m->cone_col[b + s],
                                     -lam[a] * hts);
                    }
                }
                if (yat[a] >= 0) {
                    ok = ok && ent_put(&ents, yat[a], yat[a],
                                       gam >= 0.0 ? 1.0 : -1.0);
                    sign[yat[a]] = gam >= 0.0 ? 1 : -1;
                    rhs[yat[a]] = 0.0;
                }
            } else {
                const int64_t j = akind[a] == 2 ? aidx[a]
                                                : m->cone_col[aidx[a]];
                cval = x[j] - atgt[a];
                cm_add_product(&fr[j], &frc[j], -lam[a], 1.0);
                ok = ent_put(&ents, row, j, 1.0);
            }
            const double c = mode == 2 ? 0.0 : cval + cvalc;
            rhs[row] = -c;
            if (fabs(c) > worst)
                worst = fabs(c);
        }
        if (!ok) {
            st = JAOS_ERR_OUT_OF_MEMORY;
            goto done;
        }
        for (int64_t j = 0; j < n; j++) {
            const double f = mode == 1 ? 0.0 : fr[j] + frc[j];
            rhs[j] = -f;
            const double fj = mode == 2 ? fabs(f) / fs[j] : fabs(f);
            if (fj > worst)
                worst = fj;
        }
        for (int64_t a = 0; a < na && ok; a++)
            ok = ent_put(&ents, n + a, n + a, -row_reg);
        if (!ok) {
            st = JAOS_ERR_OUT_OF_MEMORY;
            goto done;
        }
        jm_log(m, JAOS_LOG_DETAIL, "conic: %s step %lld on %lld active "
               "constraints, %s residual %.3e",
               mode == 1 ? "projection" : mode == 2 ? "dual refit"
                                                    : "Newton polish",
               (long long)step, (long long)na,
               mode == 1 ? "constraint" : mode == 2 ? "stationarity" : "KKT",
               worst);
        if (lost || !(worst < worst_best)) {
            if (worst_best == HUGE_VAL)
                goto done;
            memcpy(x, best, (size_t)n * sizeof *x);
            memcpy(lam, lbest, (size_t)na * sizeof *lam);
            break;
        }
        worst_best = worst;
        memcpy(best, x, (size_t)n * sizeof *x);
        memcpy(lbest, lam, (size_t)na * sizeof *lam);
        if (step >= CONIC_NEWTON_STEPS || worst == 0.0)
            break;

        qsort(ents.e, (size_t)ents.n, sizeof *ents.e, cmp_ent);
        int64_t u = 0;
        for (int64_t t = 0; t < ents.n; t++) {
            if (u > 0 && ents.e[u - 1].r == ents.e[t].r &&
                ents.e[u - 1].c == ents.e[t].c) {
                ents.e[u - 1].v += ents.e[t].v;
                continue;
            }
            ents.e[u++] = ents.e[t];
        }
        if (!symbolic) {
            ks = jm_calloc_array(kn + 1, sizeof *ks);
            ki = jm_alloc_array(u > 0 ? u : 1, sizeof *ki);
            kv = jm_alloc_array(u > 0 ? u : 1, sizeof *kv);
            if (ks == nullptr || ki == nullptr || kv == nullptr) {
                st = JAOS_ERR_OUT_OF_MEMORY;
                goto done;
            }
            for (int64_t t = 0; t < u; t++) {
                ks[ents.e[t].c + 1]++;
                ki[t] = ents.e[t].r;
            }
            for (int64_t k = 0; k < kn; k++)
                ks[k + 1] += ks[k];
            if (jm_chol_symbolic_dense(&ldl, kn, ks, ki, jm_chol_dense_limit(kn),
                                       work) != JAOS_OK)
                goto done;
            symbolic = true;
        } else if (u != ks[kn]) {
            break;
        }
        for (int64_t t = 0; t < u; t++)
            kv[t] = ents.e[t].v;
        if (jm_ldlt_numeric(&ldl, kv, sign, CONIC_PIVOT, work) != JAOS_OK)
            break;
        memcpy(sol, rhs, (size_t)kn * sizeof *sol);
        jm_ldlt_solve(&ldl, sol, work);
        for (int64_t pass = 0; pass < CONIC_REFINE; pass++) {
            for (int64_t k = 0; k < kn; k++)
                res[k] = rhs[k];
            for (int64_t col = 0; col < kn; col++)
                for (int64_t p = ks[col]; p < ks[col + 1]; p++) {
                    double v = kv[p];
                    if (ki[p] == col && col < n + na && mode == 0)
                        v -= col < n ? CONIC_REG : -row_reg;
                    res[ki[p]] -= v * sol[col];
                }
            double rmax = 0.0, bmax = 0.0;
            for (int64_t k = 0; k < kn; k++) {
                if (fabs(res[k]) > rmax)
                    rmax = fabs(res[k]);
                if (fabs(rhs[k]) > bmax)
                    bmax = fabs(rhs[k]);
            }
            if (rmax <= 1e-15 * bmax)
                break;
            jm_ldlt_solve(&ldl, res, work);
            for (int64_t k = 0; k < kn; k++)
                sol[k] += res[k];
        }
        jm_work_add(work, (CONIC_REFINE + 2) * u * JM_WORK_NONZERO);
        for (int64_t j = 0; j < n && mode != 2; j++)
            x[j] += sol[j];
        for (int64_t a = 0; a < na && mode != 1; a++)
            lam[a] -= sol[n + a];
    }

    for (int64_t a = 0; a < na; a++)
        if (akind[a] == 2)
            x[aidx[a]] = atgt[a];
        else if (akind[a] == 3)
            x[m->cone_col[aidx[a]]] = 0.0;
    if (mode == 1) {
        memcpy(ny, m->sol_dual, (size_t)nr * sizeof *ny);
        if (members > 0)
            memcpy(nz, m->sol_cone, (size_t)members * sizeof *nz);
    }
    for (int64_t a = 0; a < na && mode != 1; a++) {
        if (akind[a] == 0) {
            ny[aidx[a]] = sigma * lam[a] == 0.0 ? 0.0 : sigma * lam[a];
        } else if (akind[a] == 3) {
            nz[aidx[a]] = sigma * lam[a] == 0.0 ? 0.0 : sigma * lam[a];
        } else if (akind[a] == 1) {
            const int64_t k = aidx[a], b = m->cone_start[k];
            const int64_t d = m->cone_start[k + 1] - b;
            double vn, hv, bend[3];
            if (m->cone_type[k] == JAOS_CONE_EXPONENTIAL)
                (void)cm_exp_surface(m, k, x, face[k] == 5, &hv, cg, bend);
            else
                cm_cone_grad(m, k, x, cv, cg, &vn, &hv);
            for (int64_t t = 0; t < d; t++) {
                const double v = sigma * lam[a] * cg[t];
                nz[b + t] = v == 0.0 ? 0.0 : v;
            }
        }
    }

    const double tol = jm_dual_tolerance(m);
    jaos_check_report was, now;
    st = jaos_check_conic_solution(m, m->sol_col, m->sol_dual,
                                   nk > 0 ? m->sol_cone : nullptr, tol, &was);
    if (st != JAOS_OK ||
        jaos_check_conic_solution(m, x, ny, nk > 0 ? nz : nullptr, tol,
                                  &now) != JAOS_OK) {
        st = JAOS_OK;
        goto done;
    }
    const double wb = fmax(fmax(was.max_row_violation_relative,
                                was.max_col_violation),
                           fmax(was.max_cone_violation,
                                was.max_dual_violation_relative));
    const double nb = fmax(fmax(now.max_row_violation_relative,
                                now.max_col_violation),
                           fmax(now.max_cone_violation,
                                now.max_dual_violation_relative));
    const bool was_ok = was.primal_feasible && was.dual_feasible;
    const bool better = now.primal_feasible && now.dual_feasible
                            ? !was_ok || nb < wb
                            : !was_ok && nb < wb;
    jm_log(m, JAOS_LOG_DETAIL, "conic: %s %s: worst violation %.3e to %.3e",
           mode == 1 ? "projection" : mode == 2 ? "dual refit"
                                                : "Newton polish",
           better ? "taken" : "refused", wb, nb);
    if (!better)
        goto done;

    for (int64_t i = 0; i < nr; i++) {
        double act = 0.0, comp = 0.0;
        for (int64_t p = m->ar_start[i]; p < m->ar_start[i + 1]; p++)
            cm_add_product(&act, &comp, m->ar_value[p], x[m->ar_index[p]]);
        for (int64_t p = m->rq_start != nullptr ? m->rq_start[i] : 0;
             m->rq_start != nullptr && p < m->rq_start[i + 1]; p++) {
            const int64_t r = m->rq_i[p], c = m->rq_j[p];
            cm_add_product(&act, &comp,
                           (r == c ? 0.5 : 1.0) * m->rq_v[p] * x[r], x[c]);
        }
        const double a = act + comp;
        nact[i] = a == 0.0 ? 0.0 : a;
    }
    for (int64_t j = 0; j < n; j++) {
        fr[j] = 0.0;
        frc[j] = 0.0;
    }
    if (mode == 1)
        memcpy(nd, m->sol_redcost, (size_t)n * sizeof *nd);
    for (int64_t a = 0; a < na && mode != 1; a++)
        if (akind[a] == 2)
            nd[aidx[a]] = sigma * lam[a] == 0.0 ? 0.0 : sigma * lam[a];
    for (int64_t j = 0; j < n; j++)
        m->sol_col[j] = x[j] == 0.0 ? 0.0 : x[j];
    memcpy(m->sol_row, nact, (size_t)nr * sizeof *nact);
    memcpy(m->sol_dual, ny, (size_t)nr * sizeof *ny);
    memcpy(m->sol_redcost, nd, (size_t)n * sizeof *nd);
    if (members > 0)
        memcpy(m->sol_cone, nz, (size_t)members * sizeof *nz);
    *moved = true;

done:
    jm_chol_free(&ldl);
    free(ents.e);
    free(akind); free(aidx); free(yat); free(atgt); free(face);
    free(cv); free(cg); free(x); free(best); free(fr); free(frc); free(ny);
    free(fs);
    free(nz); free(nd); free(nact); free(lam); free(lbest); free(rhs);
    free(sol); free(res); free(kv); free(ks); free(ki); free(sign);
    return st;
}

static bool cm_refused(const jaos_model *m, jaos_check_report *ck)
{
    return jaos_check_conic_solution(m, m->sol_col, m->sol_dual,
                                     m->num_cone > 0 ? m->sol_cone : nullptr,
                                     jm_primal_tolerance(m), ck) != JAOS_OK ||
           !ck->primal_feasible || !ck->dual_feasible;
}

static bool cm_point_save(const jaos_model *m, double **out)
{
    const int64_t n = m->num_col, nr = m->num_row;
    const int64_t members = m->num_cone > 0 ? m->cone_start[m->num_cone] : 0;
    double *p = jm_alloc_array(2 * n + 2 * nr + members + 1, sizeof *p);
    *out = p;
    if (p == nullptr)
        return false;
    memcpy(p, m->sol_col, (size_t)n * sizeof *p);
    memcpy(p + n, m->sol_redcost, (size_t)n * sizeof *p);
    memcpy(p + 2 * n, m->sol_row, (size_t)nr * sizeof *p);
    memcpy(p + 2 * n + nr, m->sol_dual, (size_t)nr * sizeof *p);
    if (members > 0)
        memcpy(p + 2 * n + 2 * nr, m->sol_cone, (size_t)members * sizeof *p);
    return true;
}

static void cm_point_load(jaos_model *m, const double *p)
{
    const int64_t n = m->num_col, nr = m->num_row;
    const int64_t members = m->num_cone > 0 ? m->cone_start[m->num_cone] : 0;
    memcpy(m->sol_col, p, (size_t)n * sizeof *p);
    memcpy(m->sol_redcost, p + n, (size_t)n * sizeof *p);
    memcpy(m->sol_row, p + 2 * n, (size_t)nr * sizeof *p);
    memcpy(m->sol_dual, p + 2 * n + nr, (size_t)nr * sizeof *p);
    if (members > 0)
        memcpy(m->sol_cone, p + 2 * n + 2 * nr, (size_t)members * sizeof *p);
}

static jaos_status cm_newton_rounds(jaos_model *m, jm_work *work, bool fine)
{
    const int64_t n = m->num_col;
    const double sigma = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    bool *loose = jm_calloc_array(n > 0 ? n : 1, sizeof *loose);
    if (loose == nullptr)
        return JAOS_ERR_OUT_OF_MEMORY;
    jaos_status st = JAOS_OK;
    for (int64_t r = 0; r < CONIC_NEWTON_ROUNDS; r++) {
        bool moved = false;
        st = newton_polish(m, work, r > 0 ? loose : nullptr, &moved, 0, false,
                           fine);
        if (st != JAOS_OK)
            break;
        int64_t wrong = 0;
        for (int64_t j = 0; moved && j < n; j++) {
            const double w = sigma * m->sol_redcost[j];
            if (loose[j] || w == 0.0 || m->col_lower[j] == m->col_upper[j])
                continue;
            if ((w > 0.0 && m->sol_col[j] == m->col_upper[j]) ||
                (w < 0.0 && m->sol_col[j] == m->col_lower[j])) {
                loose[j] = true;
                wrong++;
            }
        }
        if (wrong == 0)
            break;
        jm_log(m, JAOS_LOG_DETAIL, "conic: %lld columns leave the Newton "
               "finish's active set with the wrong sign", (long long)wrong);
    }
    free(loose);
    return st;
}

static jaos_status cm_fine_finish(jaos_model *m, jm_work *work,
                                  const double *walk, jaos_check_report *ck,
                                  bool *refused)
{
    double *coarse = nullptr;
    if (!cm_point_save(m, &coarse))
        return JAOS_ERR_OUT_OF_MEMORY;
    cm_point_load(m, walk);
    jaos_status st = cm_newton_rounds(m, work, true);
    if (st == JAOS_OK) {
        *refused = cm_refused(m, ck);
        if (*refused) {
            cm_point_load(m, coarse);
            *refused = cm_refused(m, ck);
        } else {
            jm_log(m, JAOS_LOG_SUMMARY,
                   "conic: the checker refused the finish's point; the finish "
                   "run again from the walk's point, its active rows "
                   "regularised less, gives a point it takes");
        }
    }
    free(coarse);
    return st;
}

static jaos_status cm_settle(jaos_model *m, jm_work *work,
                             jaos_check_report *ck, bool *refused)
{
    const int64_t n = m->num_col, nr = m->num_row;
    const int64_t members = m->num_cone > 0 ? m->cone_start[m->num_cone] : 0;
    double *keep = jm_alloc_array(2 * n + 2 * nr + members + 1, sizeof *keep);
    if (keep == nullptr)
        return JAOS_ERR_OUT_OF_MEMORY;
    double *kc = keep, *kd = kc + n, *kr = kd + n, *ky = kr + nr;
    double *kz = ky + nr;
    memcpy(kc, m->sol_col, (size_t)n * sizeof *kc);
    memcpy(kd, m->sol_redcost, (size_t)n * sizeof *kd);
    memcpy(kr, m->sol_row, (size_t)nr * sizeof *kr);
    memcpy(ky, m->sol_dual, (size_t)nr * sizeof *ky);
    if (members > 0)
        memcpy(kz, m->sol_cone, (size_t)members * sizeof *kz);
    jaos_status st = JAOS_OK;
    for (int wide = 0; wide < 2 && *refused; wide++) {
        if (wide) {
            memcpy(m->sol_col, kc, (size_t)n * sizeof *kc);
            memcpy(m->sol_redcost, kd, (size_t)n * sizeof *kd);
            memcpy(m->sol_row, kr, (size_t)nr * sizeof *kr);
            memcpy(m->sol_dual, ky, (size_t)nr * sizeof *ky);
            if (members > 0)
                memcpy(m->sol_cone, kz, (size_t)members * sizeof *kz);
        }
        bool moved = false;
        st = newton_polish(m, work, nullptr, &moved, 1, wide, false);
        if (st == JAOS_OK)
            st = newton_polish(m, work, nullptr, &moved, 2, wide, false);
        if (st != JAOS_OK)
            break;
        *refused = cm_refused(m, ck);
        if (!*refused)
            jm_log(m, JAOS_LOG_SUMMARY,
                   "conic: the checker refused the finish's point; moving "
                   "the rows whose dual is %s onto their side and refitting "
                   "the duals gives a point it takes",
                   wide ? "over the tolerance" : "larger than their slack");
    }
    if (st == JAOS_OK && *refused) {
        memcpy(m->sol_col, kc, (size_t)n * sizeof *kc);
        memcpy(m->sol_redcost, kd, (size_t)n * sizeof *kd);
        memcpy(m->sol_row, kr, (size_t)nr * sizeof *kr);
        memcpy(m->sol_dual, ky, (size_t)nr * sizeof *ky);
        if (members > 0)
            memcpy(m->sol_cone, kz, (size_t)members * sizeof *kz);
        *refused = cm_refused(m, ck);
    }
    free(keep);
    return st;
}

static void cm_free_rows(cm_rows *r)
{
    free(r->t);
    free(r->b);
    memset(r, 0, sizeof *r);
}

static int cmp_trip(const void *pa, const void *pb)
{
    const cm_trip *a = pa, *b = pb;
    if (a->col != b->col)
        return (a->col > b->col) - (a->col < b->col);
    return (a->row > b->row) - (a->row < b->row);
}

static void cm_ray_apply(const int64_t *rs, const int64_t *rc,
                         const double *rv, int64_t nrow, const double *w,
                         double *out, int64_t n)
{
    for (int64_t j = 0; j < n; j++)
        out[j] = 0.0;
    for (int64_t t = 0; t < nrow; t++)
        for (int64_t p = rs[t]; p < rs[t + 1]; p++)
            out[rc[p]] += rv[p] * w[t];
}

static void cm_ray_rows(const int64_t *rs, const int64_t *rc, const double *rv,
                        int64_t nrow, const double *v, double *out)
{
    for (int64_t t = 0; t < nrow; t++) {
        double s = 0.0;
        for (int64_t p = rs[t]; p < rs[t + 1]; p++)
            s += rv[p] * v[rc[p]];
        out[t] = s;
    }
}

static jaos_status ray_polish(jaos_model *m, const cm_qc *qc, double *d,
                              jm_work *work)
{
    const int64_t n = m->num_col, nr = m->num_row;
    int64_t nrow = 0, nent = 0;
    for (int64_t i = 0; i < nr; i++) {
        nrow += 1 + qc[i].r;
        nent += m->ar_start[i + 1] - m->ar_start[i] + qc[i].r * qc[i].k;
    }
    int64_t *rs = jm_alloc_array(nrow + 1, sizeof *rs);
    int64_t *rc = jm_alloc_array(nent > 0 ? nent : 1, sizeof *rc);
    double *rv = jm_alloc_array(nent > 0 ? nent : 1, sizeof *rv);
    double *b = jm_alloc_array(nrow > 0 ? nrow : 1, sizeof *b);
    double *w = jm_calloc_array(nrow > 0 ? nrow : 1, sizeof *w);
    double *r = jm_alloc_array(nrow > 0 ? nrow : 1, sizeof *r);
    double *p = jm_alloc_array(nrow > 0 ? nrow : 1, sizeof *p);
    double *q = jm_alloc_array(nrow > 0 ? nrow : 1, sizeof *q);
    double *v = jm_alloc_array(n > 0 ? n : 1, sizeof *v);
    jaos_status st = JAOS_OK;
    if (rs == nullptr || rc == nullptr || rv == nullptr || b == nullptr ||
        w == nullptr || r == nullptr || p == nullptr || q == nullptr ||
        v == nullptr) {
        st = JAOS_ERR_OUT_OF_MEMORY;
        goto done;
    }
    int64_t t = 0, at = 0;
    rs[0] = 0;
    for (int64_t i = 0; i < nr; i++) {
        const double lo = m->row_lower[i], hi = m->row_upper[i];
        double move = 0.0, traffic = 0.0;
        for (int64_t e = m->ar_start[i]; e < m->ar_start[i + 1]; e++) {
            move += m->ar_value[e] * d[m->ar_index[e]];
            traffic += fabs(m->ar_value[e] * d[m->ar_index[e]]);
        }
        const bool sided = isfinite(lo) || isfinite(hi);
        if (sided && ((isfinite(lo) && lo == hi) ||
                      fabs(move) <= CONIC_RAY_ACTIVE * traffic)) {
            for (int64_t e = m->ar_start[i]; e < m->ar_start[i + 1]; e++)
                if (d[m->ar_index[e]] != 0.0) {
                    rc[at] = m->ar_index[e];
                    rv[at++] = m->ar_value[e];
                }
            if (at > rs[t])
                rs[++t] = at;
        }
        for (int64_t f = 0; f < qc[i].r; f++) {
            for (int64_t c = 0; c < qc[i].k; c++) {
                const double fv = qc[i].f[f * qc[i].k + c];
                if (fv != 0.0 && d[qc[i].cols[c]] != 0.0) {
                    rc[at] = qc[i].cols[c];
                    rv[at++] = fv;
                }
            }
            if (at > rs[t])
                rs[++t] = at;
        }
    }
    nrow = t;
    if (nrow == 0)
        goto done;
    cm_ray_rows(rs, rc, rv, nrow, d, b);
    double rr = 0.0;
    for (int64_t k = 0; k < nrow; k++) {
        r[k] = p[k] = b[k];
        rr += b[k] * b[k];
    }
    const double rr0 = rr;
    int64_t it = 0;
    for (; it < CONIC_RAY_ITERS && rr > CONIC_RAY_TOL * rr0; it++) {
        cm_ray_apply(rs, rc, rv, nrow, p, v, n);
        cm_ray_rows(rs, rc, rv, nrow, v, q);
        const double pq = dot(p, q, nrow);
        if (!(pq > 0.0))
            break;
        const double alpha = rr / pq;
        double next = 0.0;
        for (int64_t k = 0; k < nrow; k++) {
            w[k] += alpha * p[k];
            r[k] -= alpha * q[k];
            next += r[k] * r[k];
        }
        const double beta = next / rr;
        for (int64_t k = 0; k < nrow; k++)
            p[k] = r[k] + beta * p[k];
        rr = next;
    }
    jm_work_add(work, (it + 2) * (2 * at + n + nrow) * JM_WORK_NONZERO);
    cm_ray_apply(rs, rc, rv, nrow, w, v, n);
    for (int64_t j = 0; j < n; j++)
        if (d[j] != 0.0)
            d[j] -= v[j];

done:
    free(rs); free(rc); free(rv); free(b); free(w); free(r); free(p);
    free(q); free(v);
    return st;
}

static int cm_trip_order(const void *pa, const void *pb)
{
    const cm_trip *a = pa, *b = pb;
    if (a->col != b->col)
        return (a->col > b->col) - (a->col < b->col);
    if (a->row != b->row)
        return (a->row > b->row) - (a->row < b->row);
    return (a->v > b->v) - (a->v < b->v);
}

static void cm_row_activity(jaos_model *m)
{
    for (int64_t i = 0; i < m->num_row; i++) {
        double act = 0.0, comp = 0.0;
        for (int64_t p = m->ar_start[i]; p < m->ar_start[i + 1]; p++)
            jm_obj_add(&act, &comp, m->ar_value[p] * m->sol_col[m->ar_index[p]]);
        for (int64_t p = m->rq_start[i]; p < m->rq_start[i + 1]; p++) {
            const double v = m->rq_v[p] * m->sol_col[m->rq_i[p]] *
                             m->sol_col[m->rq_j[p]];
            jm_obj_add(&act, &comp, m->rq_i[p] == m->rq_j[p] ? 0.5 * v : v);
        }
        const double a = act + comp;
        m->sol_row[i] = a == 0.0 ? 0.0 : a;
    }
}

static double cm_sqp_weight(const jaos_model *m, const double *y, int64_t i)
{
    if (!isfinite(m->row_lower[i]) && y[i] > 0.0)
        return 0.0;
    if (!isfinite(m->row_upper[i]) && y[i] < 0.0)
        return 0.0;
    return y[i];
}

static jaos_status cm_sqp_round(jaos_model *m, jm_work *work, double *x,
                                double *y, double *qx, double sigma,
                                bool *solved)
{
    const int64_t n = m->num_col, nr = m->num_row;
    *solved = false;
    const int64_t nh = 2 * n + m->q_nz + m->rq_nz;
    const int64_t na = m->a_start[n] + 2 * m->rq_nz;
    cm_trip *h = jm_alloc_array(nh > 0 ? nh : 1, sizeof *h);
    cm_trip *a = jm_alloc_array(na > 0 ? na : 1, sizeof *a);
    double *lin = jm_alloc_array(n > 0 ? n : 1, sizeof *lin);
    double *rl = jm_alloc_array(nr > 0 ? nr : 1, sizeof *rl);
    double *ru = jm_alloc_array(nr > 0 ? nr : 1, sizeof *ru);
    int64_t *cs = jm_calloc_array(n + 1, sizeof *cs);
    int64_t *ai = jm_alloc_array(na > 0 ? na : 1, sizeof *ai);
    double *av = jm_alloc_array(na > 0 ? na : 1, sizeof *av);
    int64_t *hr = jm_alloc_array(nh > 0 ? nh : 1, sizeof *hr);
    int64_t *hc = jm_alloc_array(nh > 0 ? nh : 1, sizeof *hc);
    double *hv = jm_alloc_array(nh > 0 ? nh : 1, sizeof *hv);
    jaos_model *q = nullptr;
    jaos_status st = JAOS_ERR_OUT_OF_MEMORY;
    if (h == nullptr || a == nullptr || lin == nullptr || rl == nullptr ||
        ru == nullptr || cs == nullptr || ai == nullptr || av == nullptr ||
        hr == nullptr || hc == nullptr || hv == nullptr)
        goto out;
    int64_t kh = 0, ka = 0;
    for (int64_t j = 0; j < n; j++) {
        lin[j] = sigma * m->col_cost[j] - CONIC_SQP_PROX * x[j];
        h[kh++] = (cm_trip){j, j, CONIC_SQP_PROX};
        if (m->col_quad != nullptr && m->col_quad[j] != 0.0)
            h[kh++] = (cm_trip){j, j, sigma * m->col_quad[j]};
        for (int64_t p = m->q_start != nullptr ? m->q_start[j] : 0;
             m->q_start != nullptr && p < m->q_start[j + 1]; p++)
            h[kh++] = (cm_trip){m->q_index[p], j, sigma * m->q_value[p]};
        for (int64_t p = m->a_start[j]; p < m->a_start[j + 1]; p++)
            a[ka++] = (cm_trip){m->a_index[p], j, m->a_value[p]};
    }
    for (int64_t i = 0; i < nr; i++) {
        rl[i] = m->row_lower[i];
        ru[i] = m->row_upper[i];
        if (m->rq_start[i + 1] == m->rq_start[i])
            continue;
        const double w = cm_sqp_weight(m, y, i);
        double half = 0.0;
        for (int64_t p = m->rq_start[i]; p < m->rq_start[i + 1]; p++) {
            const int64_t r = m->rq_i[p], c = m->rq_j[p];
            const double v = m->rq_v[p];
            h[kh++] = (cm_trip){r > c ? r : c, r > c ? c : r, -w * v};
            qx[r] += v * x[c];
            if (r != c)
                qx[c] += v * x[r];
            half += (r == c ? 0.5 : 1.0) * v * x[r] * x[c];
        }
        rl[i] += half;
        ru[i] += half;
        for (int64_t p = m->rq_start[i]; p < m->rq_start[i + 1]; p++)
            for (int s = 0; s < 2; s++) {
                const int64_t c = s ? m->rq_j[p] : m->rq_i[p];
                if (qx[c] != 0.0) {
                    lin[c] += w * qx[c];
                    a[ka++] = (cm_trip){i, c, qx[c]};
                    qx[c] = 0.0;
                }
            }
    }
    qsort(h, (size_t)kh, sizeof *h, cm_trip_order);
    qsort(a, (size_t)ka, sizeof *a, cm_trip_order);
    int64_t hz = 0;
    for (int64_t p = 0; p < kh; p++) {
        if (hz > 0 && hr[hz - 1] == h[p].row && hc[hz - 1] == h[p].col) {
            hv[hz - 1] += h[p].v;
            continue;
        }
        hr[hz] = h[p].row;
        hc[hz] = h[p].col;
        hv[hz++] = h[p].v;
    }
    int64_t nz = 0, last = -1;
    for (int64_t p = 0; p < ka; p++) {
        if (nz > 0 && last == a[p].col && ai[nz - 1] == a[p].row) {
            av[nz - 1] += a[p].v;
            continue;
        }
        ai[nz] = a[p].row;
        av[nz++] = a[p].v;
        cs[a[p].col + 1]++;
        last = a[p].col;
    }
    for (int64_t j = 0; j < n; j++)
        cs[j + 1] += cs[j];
    jm_work_add(work, (kh + ka) * JM_WORK_NONZERO);
    st = jaos_model_new(&q);
    if (st != JAOS_OK)
        goto out;
    if (jaos_load_lp(q, n, nr, JAOS_MINIMIZE, 0.0, lin, m->col_lower,
                     m->col_upper, rl, ru, nz, cs, ai, av) != JAOS_OK ||
        (hz > 0 && jaos_set_quadratic(q, hz, hr, hc, hv) != JAOS_OK))
        goto out;
    q->cfg.work_limit = m->cfg.work_limit > 0
        ? (m->cfg.work_limit > work->units ? m->cfg.work_limit - work->units : 1)
        : 0;
    q->cfg.primal_tol = m->cfg.primal_tol;
    q->cfg.dual_tol = m->cfg.dual_tol;
    const jaos_status qs = jaos_solve(q);
    work->units += jaos_work_units(q);
    if (qs == JAOS_OK && jaos_status_of(q) == JAOS_SOLVE_OPTIMAL &&
        jaos_solution(q, x, nullptr, y, nullptr) == JAOS_OK)
        *solved = true;
out:
    if (q != nullptr)
        jaos_model_free(q);
    free(h); free(a); free(lin); free(rl); free(ru); free(cs); free(ai);
    free(av); free(hr); free(hc); free(hv);
    return st;
}

static void cm_sqp_redcost(jaos_model *m, const double *y, double sigma)
{
    const int64_t n = m->num_col;
    const double *x = m->sol_col;
    double *d = m->sol_redcost;
    for (int64_t j = 0; j < n; j++)
        d[j] = sigma * m->col_cost[j] +
               (m->col_quad != nullptr ? sigma * m->col_quad[j] * x[j] : 0.0);
    for (int64_t j = 0; m->q_start != nullptr && j < n; j++)
        for (int64_t p = m->q_start[j]; p < m->q_start[j + 1]; p++) {
            d[j] += sigma * m->q_value[p] * x[m->q_index[p]];
            d[m->q_index[p]] += sigma * m->q_value[p] * x[j];
        }
    for (int64_t j = 0; j < n; j++)
        for (int64_t p = m->a_start[j]; p < m->a_start[j + 1]; p++)
            d[j] -= m->a_value[p] * y[m->a_index[p]];
    for (int64_t i = 0; i < m->num_row; i++)
        for (int64_t p = m->rq_start[i]; p < m->rq_start[i + 1]; p++) {
            const int64_t r = m->rq_i[p], c = m->rq_j[p];
            d[r] -= y[i] * m->rq_v[p] * x[c];
            if (r != c)
                d[c] -= y[i] * m->rq_v[p] * x[r];
        }
    for (int64_t j = 0; j < n; j++) {
        const double v = sigma * d[j];
        d[j] = v == 0.0 ? 0.0 : v;
    }
}

static jaos_status cm_sqp(jaos_model *m, jm_work *work, jaos_check_report *ck,
                          bool *refused, const char *from)
{
    const int64_t n = m->num_col, nr = m->num_row;
    if (m->rq_nz == 0 || m->num_cone > 0 || jm_model_has_integer(m) ||
        m->row_ind_col != nullptr || m->num_sos > 0)
        return JAOS_OK;
    const double sigma = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    double *x = jm_alloc_array(n > 0 ? n : 1, sizeof *x);
    double *y = jm_alloc_array(nr > 0 ? nr : 1, sizeof *y);
    double *qx = jm_calloc_array(n > 0 ? n : 1, sizeof *qx);
    double *keep = jm_alloc_array(2 * n + 2 * nr + 1, sizeof *keep);
    jaos_status st = JAOS_ERR_OUT_OF_MEMORY;
    if (x == nullptr || y == nullptr || qx == nullptr || keep == nullptr)
        goto out;
    double *kc = keep, *kd = kc + n, *ky = kd + n, *kr = ky + nr;
    memcpy(kc, m->sol_col, (size_t)n * sizeof *kc);
    memcpy(kd, m->sol_redcost, (size_t)n * sizeof *kd);
    memcpy(ky, m->sol_dual, (size_t)nr * sizeof *ky);
    memcpy(kr, m->sol_row, (size_t)nr * sizeof *kr);
    memcpy(x, m->sol_col, (size_t)n * sizeof *x);
    for (int64_t i = 0; i < nr; i++)
        y[i] = sigma * m->sol_dual[i];
    st = JAOS_OK;
    int64_t round = 0;
    while (round < CONIC_SQP_ROUNDS && *refused) {
        bool solved = false;
        st = cm_sqp_round(m, work, x, y, qx, sigma, &solved);
        if (st != JAOS_OK || !solved)
            break;
        round++;
        for (int64_t j = 0; j < n; j++)
            m->sol_col[j] = x[j] == 0.0 ? 0.0 : x[j];
        for (int64_t i = 0; i < nr; i++) {
            const double v = sigma * y[i];
            m->sol_dual[i] = v == 0.0 ? 0.0 : v;
        }
        cm_row_activity(m);
        *refused = cm_refused(m, ck);
    }
    jm_log(m, JAOS_LOG_SUMMARY,
           "conic: from %s, %lld quadratic programs on the quadratic rows' "
           "linearisation; %s", from, (long long)round,
           *refused ? "the checker passes none of them"
                    : "the checker passes the last one");
    if (*refused) {
        memcpy(m->sol_col, kc, (size_t)n * sizeof *kc);
        memcpy(m->sol_redcost, kd, (size_t)n * sizeof *kd);
        memcpy(m->sol_dual, ky, (size_t)nr * sizeof *ky);
        memcpy(m->sol_row, kr, (size_t)nr * sizeof *kr);
        *refused = cm_refused(m, ck);
    } else {
        cm_sqp_redcost(m, y, sigma);
    }
out:
    free(x); free(y); free(qx); free(keep);
    return st;
}

static jaos_status conic_solve(jaos_model *m, int64_t work0, int64_t iters0);

jaos_status jm_conic(jaos_model *m)
{
    return conic_solve(m, 0, 0);
}

jaos_status jm_conic_after_barrier(jaos_model *m)
{
    const double limit = m->cfg.time_limit, spent = m->solve_time;
    if (limit > 0.0 && spent >= limit)
        return JAOS_OK;
    const bool node = m->cfg.node_solve;
    jm_log(m, JAOS_LOG_SUMMARY, "the barrier ended without an answer after "
           "%lld iterations and %lld work units; the conic interior point "
           "solves the model again", (long long)m->solve_iters,
           (long long)m->solve_work);
    m->err[0] = '\0';
    m->cfg.node_solve = false;
    if (limit > 0.0)
        m->cfg.time_limit = limit - spent;
    const jaos_status st = conic_solve(m, m->solve_work, m->solve_iters);
    m->cfg.node_solve = node;
    m->cfg.time_limit = limit;
    m->solve_time += spent;
    return st;
}

enum { CM_ZERO = 1, CM_HEAD = 2, CM_FREE = 4, CM_ONCE = 8, CM_TWICE = 16,
       CM_QUAD = 32 };
enum { CM_DEAD = 1, CM_IDLE = 2 };

static bool cm_fixed_at(const jaos_model *m, const uint8_t *flag, int64_t j,
                        double *v)
{
    *v = m->col_lower[j];
    return !(flag[j] & (CM_ZERO | CM_FREE)) && isfinite(m->col_lower[j]) &&
           m->col_lower[j] == m->col_upper[j];
}

static bool cm_at_zero(const jaos_model *m, int64_t j)
{
    return m->col_lower[j] == 0.0 && m->col_upper[j] == 0.0;
}

static void cm_obj_curve(const jaos_model *m, const double *x, double *g)
{
    for (int64_t j = 0; j < m->num_col; j++)
        g[j] = m->col_quad != nullptr ? m->col_quad[j] * x[j] : 0.0;
    for (int64_t k = 0; m->q_start != nullptr && k < m->num_col; k++)
        for (int64_t p = m->q_start[k]; p < m->q_start[k + 1]; p++) {
            g[k] += m->q_value[p] * x[m->q_index[p]];
            g[m->q_index[p]] += m->q_value[p] * x[k];
        }
}

static int64_t cm_drop_cones(const jaos_model *m, uint8_t *drop,
                             uint8_t *flag)
{
    const int64_t nk = m->num_cone, n = m->num_col;
    for (int64_t k = 0; k < nk; k++) {
        const int64_t b = m->cone_start[k];
        flag[m->cone_col[b]] |= CM_HEAD;
        if (m->cone_type[k] == JAOS_CONE_ROTATED)
            flag[m->cone_col[b + 1]] |= CM_HEAD;
        for (int64_t t = b; t < m->cone_start[k + 1]; t++)
            flag[m->cone_col[t]] |= flag[m->cone_col[t]] & CM_ONCE ? CM_TWICE
                                                                    : CM_ONCE;
    }
    for (int64_t p = 0; p < m->rq_nz; p++) {
        flag[m->rq_i[p]] |= CM_QUAD;
        flag[m->rq_j[p]] |= CM_QUAD;
    }
    for (int64_t j = 0; j < n; j++) {
        if (m->col_quad != nullptr && m->col_quad[j] != 0.0)
            flag[j] |= CM_QUAD;
        for (int64_t p = m->q_start != nullptr ? m->q_start[j] : 0;
             m->q_start != nullptr && p < m->q_start[j + 1]; p++) {
            flag[j] |= CM_QUAD;
            flag[m->q_index[p]] |= CM_QUAD;
        }
    }
    int64_t count = 0;
    for (int64_t k = 0; k < nk; k++) {
        const int64_t b = m->cone_start[k], e = m->cone_start[k + 1];
        const int64_t h = m->cone_col[b];
        if (m->cone_type[k] != JAOS_CONE_QUADRATIC)
            continue;
        if (m->col_upper[h] == INFINITY && m->col_cost[h] == 0.0 &&
            m->a_start[h + 1] == m->a_start[h] &&
            (flag[h] & (CM_TWICE | CM_QUAD)) == 0) {
            drop[k] = CM_IDLE;
            flag[h] |= CM_FREE;
            count++;
            continue;
        }
        if (m->col_upper[h] != 0.0)
            continue;
        bool ok = true;
        for (int64_t t = b + 1; t < e && ok; t++) {
            const int64_t c = m->cone_col[t];
            ok = (flag[c] & CM_HEAD) == 0 && m->col_lower[c] <= 0.0 &&
                 m->col_upper[c] >= 0.0;
        }
        if (!ok)
            continue;
        drop[k] = CM_DEAD;
        count++;
        for (int64_t t = b; t < e; t++)
            flag[m->cone_col[t]] |= CM_ZERO;
    }
    return count;
}

static void cm_void_duals(jaos_model *m)
{
    const int64_t members = m->num_cone > 0 ? m->cone_start[m->num_cone] : 0;
    for (int64_t j = 0; j < m->num_col; j++)
        m->sol_redcost[j] = NAN;
    for (int64_t i = 0; i < m->num_row; i++)
        m->sol_dual[i] = NAN;
    for (int64_t t = 0; m->sol_cone != nullptr && t < members; t++)
        m->sol_cone[t] = NAN;
}

static void cm_idle_heads(const jaos_model *m, const uint8_t *drop, double *v,
                          bool ray)
{
    for (int64_t k = 0; k < m->num_cone; k++) {
        const int64_t b = m->cone_start[k], e = m->cone_start[k + 1];
        if (drop[k] != CM_IDLE)
            continue;
        double rest = 0.0;
        for (int64_t t = b + 1; t < e; t++)
            rest += v[m->cone_col[t]] * v[m->cone_col[t]];
        const double lo = m->col_lower[m->cone_col[b]];
        const double r = sqrt(rest);
        v[m->cone_col[b]] = !ray && lo > r ? lo : r;
    }
}

static void cm_dead_fill(const jaos_model *m, const uint8_t *dead,
                         uint8_t *seen, double *r, double *z)
{
    const int64_t nk = m->num_cone;
    for (int64_t k = 0; k < nk; k++) {
        const int64_t b = m->cone_start[k], e = m->cone_start[k + 1];
        if (dead[k] != CM_DEAD)
            continue;
        for (int64_t t = b + 1; t < e; t++) {
            const int64_t c = m->cone_col[t];
            z[t] = seen[c] ? 0.0 : r[c];
            if (!seen[c])
                r[c] = 0.0;
            seen[c] = 1;
        }
        double rest = 0.0;
        for (int64_t t = b + 1; t < e; t++)
            rest += z[t] * z[t];
        z[b] = sqrt(rest);
        r[m->cone_col[b]] -= z[b];
    }
    for (int64_t k = 0; k < nk; k++) {
        const int64_t b = m->cone_start[k], h = m->cone_col[b];
        if (dead[k] != CM_DEAD || seen[h] == 2)
            continue;
        seen[h] = 2;
        if (m->col_lower[h] < 0.0 && r[h] > 0.0) {
            z[b] += r[h];
            r[h] = 0.0;
        }
    }
}

static jaos_status cm_dead_duals(jaos_model *m, const uint8_t *dead,
                                 const uint8_t *flag, double sigma)
{
    const int64_t n = m->num_col, members = m->cone_start[m->num_cone];
    uint8_t *seen = jm_calloc_array(n > 0 ? n : 1, sizeof *seen);
    if (seen == nullptr)
        return JAOS_ERR_OUT_OF_MEMORY;
    for (int64_t j = 0; j < n; j++) {
        if (flag[j] & CM_ZERO)
            m->sol_col[j] = 0.0;
        if (flag[j] & CM_FREE)
            m->sol_redcost[j] = 0.0;
        m->sol_redcost[j] *= sigma;
    }
    cm_idle_heads(m, dead, m->sol_col, false);
    for (int64_t t = 0; t < members; t++)
        m->sol_cone[t] *= sigma;
    cm_dead_fill(m, dead, seen, m->sol_redcost, m->sol_cone);
    for (int64_t j = 0; j < n; j++)
        m->sol_redcost[j] = sigma * m->sol_redcost[j] == 0.0
                                ? 0.0 : sigma * m->sol_redcost[j];
    for (int64_t t = 0; t < members; t++)
        m->sol_cone[t] = sigma * m->sol_cone[t] == 0.0
                             ? 0.0 : sigma * m->sol_cone[t];
    free(seen);
    return JAOS_OK;
}

static jaos_status cm_dead_certificate(jaos_model *m, const uint8_t *dead,
                                       const uint8_t *flag)
{
    const int64_t n = m->num_col, nk = m->num_cone;
    uint8_t *seen = jm_calloc_array(n > 0 ? n : 1, sizeof *seen);
    double *a = jm_calloc_array(n > 0 ? n : 1, sizeof *a);
    double *ac = jm_calloc_array(n > 0 ? n : 1, sizeof *ac);
    if (seen == nullptr || a == nullptr || ac == nullptr) {
        free(seen); free(a); free(ac);
        return JAOS_ERR_OUT_OF_MEMORY;
    }
    for (int64_t j = 0; j < n; j++) {
        if (!(flag[j] & CM_ZERO))
            continue;
        for (int64_t p = m->a_start[j]; p < m->a_start[j + 1]; p++)
            cm_add_product(&a[j], &ac[j], m->a_value[p],
                           m->sol_farkas[m->a_index[p]]);
    }
    for (int64_t k = 0; k < nk; k++)
        for (int64_t t = m->cone_start[k];
             !dead[k] && t < m->cone_start[k + 1]; t++)
            if (flag[m->cone_col[t]] & CM_ZERO)
                jm_obj_add(&a[m->cone_col[t]], &ac[m->cone_col[t]],
                           m->sol_cone[t]);
    for (int64_t j = 0; j < n; j++)
        a[j] = -(a[j] + ac[j]);
    cm_dead_fill(m, dead, seen, a, m->sol_cone);
    free(seen); free(a); free(ac);
    return JAOS_OK;
}

constexpr double CONIC_RAY_PROBE_TOL = 1e-6;

static jaos_status cm_zero_row(jaos_model *r, double *row, int64_t *idx,
                               int64_t nc)
{
    int64_t n = 0;
    for (int64_t k = 0; k < nc; k++)
        if (row[k] != 0.0) {
            idx[n] = k;
            row[n] = row[k];
            n++;
        }
    if (n == 0)
        return JAOS_OK;
    const double zero = 0.0;
    const int64_t rs[2] = {0, n};
    return jaos_add_rows(r, 1, &zero, &zero, n, rs, idx, row);
}

static jaos_status cm_ray_probe(jaos_model *m, jm_work *work, bool *found)
{
    *found = false;
    const int64_t nc = m->num_col, nr = m->num_row;
    const double sigma = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    jaos_model *r = nullptr;
    uint8_t *flat = nullptr;
    double *cost = jm_alloc_array(nc > 0 ? nc : 1, sizeof *cost);
    double *lo = jm_alloc_array(nc > 0 ? nc : 1, sizeof *lo);
    double *hi = jm_alloc_array(nc > 0 ? nc : 1, sizeof *hi);
    double *d = jm_alloc_array(nc > 0 ? nc : 1, sizeof *d);
    double *qrow = jm_calloc_array(nc > 0 ? nc : 1, sizeof *qrow);
    uint8_t *touched = jm_calloc_array(nc > 0 ? nc : 1, sizeof *touched);
    int64_t *idx = jm_alloc_array(nc > 0 ? nc : 1, sizeof *idx);
    jaos_status st = JAOS_ERR_OUT_OF_MEMORY;
    if (cost == nullptr || lo == nullptr || hi == nullptr || d == nullptr ||
        qrow == nullptr || touched == nullptr || idx == nullptr)
        goto out;
    for (int64_t j = 0; j < nc; j++) {
        cost[j] = sigma * m->col_cost[j];
        lo[j] = isfinite(m->col_lower[j]) ? 0.0 : -1.0;
        hi[j] = isfinite(m->col_upper[j]) ? 0.0 : 1.0;
    }
    flat = jm_calloc_array(m->num_cone > 0 ? m->num_cone : 1, sizeof *flat);
    if (flat == nullptr) {
        st = JAOS_ERR_OUT_OF_MEMORY;
        goto out;
    }
    for (int64_t j = 0; j < nc; j++)
        idx[j] = -1;
    for (int64_t j = 0; m->q_start != nullptr && j < nc; j++)
        for (int64_t p = m->q_start[j]; p < m->q_start[j + 1]; p++)
            idx[j] = idx[m->q_index[p]] = nr;
    for (int64_t j = 0; m->col_quad != nullptr && j < nc; j++)
        if (m->col_quad[j] != 0.0 && idx[j] != nr)
            lo[j] = hi[j] = 0.0;
    for (int64_t i = 0; m->rq_start != nullptr && i < nr; i++) {
        for (int64_t p = m->rq_start[i]; p < m->rq_start[i + 1]; p++)
            if (m->rq_i[p] != m->rq_j[p])
                idx[m->rq_i[p]] = idx[m->rq_j[p]] = i;
        for (int64_t p = m->rq_start[i]; p < m->rq_start[i + 1]; p++)
            if (m->rq_i[p] == m->rq_j[p] && m->rq_v[p] != 0.0 &&
                idx[m->rq_i[p]] != i)
                lo[m->rq_i[p]] = hi[m->rq_i[p]] = 0.0;
    }
    for (int64_t k = 0; k < m->num_cone; k++) {
        const int64_t b = m->cone_start[k], e = m->cone_start[k + 1];
        const bool bent = m->cone_type[k] == JAOS_CONE_EXPONENTIAL;
        const bool rot = bent ||
                         (m->cone_type[k] == JAOS_CONE_ROTATED && b + 1 < e);
        const int64_t h[2] = {m->cone_col[b], m->cone_col[rot ? b + 1 : b]};
        if (hi[h[0]] > 0.0 && hi[h[1]] > 0.0)
            continue;
        flat[k] = 1;
        if (bent) {
            const int64_t w = m->cone_col[b + 2];
            hi[h[1]] = 0.0;
            hi[w] = 0.0;
            lo[w] = fmin(lo[w], 0.0);
        }
        for (int64_t t = rot ? b + 2 : b + 1; !bent && t < e; t++)
            lo[m->cone_col[t]] = hi[m->cone_col[t]] = 0.0;
        for (int s = 0; s < 2; s++) {
            if (hi[h[s]] <= 0.0)
                hi[h[s]] = 0.0;
            if (lo[h[s]] < 0.0)
                lo[h[s]] = 0.0;
        }
    }
    st = jaos_model_new(&r);
    if (st != JAOS_OK)
        goto out;
    st = jaos_load_lp(r, nc, 0, JAOS_MINIMIZE, 0.0, cost, lo, hi, nullptr,
                      nullptr, 0, nullptr, nullptr, nullptr);
    if (st != JAOS_OK)
        goto out;
    st = jm_model_ensure_rowwise(m);
    if (st != JAOS_OK)
        goto out;
    for (int64_t i = 0; i < nr && st == JAOS_OK; i++) {
        const double rl = isfinite(m->row_lower[i]) ? 0.0 : -INFINITY;
        const double ru = isfinite(m->row_upper[i]) ? 0.0 : INFINITY;
        const int64_t n = m->ar_start[i + 1] - m->ar_start[i];
        const int64_t rs[2] = {0, n};
        if (isfinite(rl) || isfinite(ru))
            st = jaos_add_rows(r, 1, &rl, &ru, n, rs,
                               m->ar_index + m->ar_start[i],
                               m->ar_value + m->ar_start[i]);
    }
    for (int64_t j = 0; j < nc; j++) {
        if (m->col_quad != nullptr && m->col_quad[j] != 0.0)
            touched[j] = 1;
        for (int64_t p = m->q_start != nullptr ? m->q_start[j] : 0;
             m->q_start != nullptr && p < m->q_start[j + 1]; p++)
            touched[j] = touched[m->q_index[p]] = 1;
    }
    for (int64_t j = 0; j < nc && st == JAOS_OK; j++) {
        if (!touched[j])
            continue;
        for (int64_t k = 0; k < nc; k++)
            qrow[k] = 0.0;
        if (m->col_quad != nullptr)
            qrow[j] += m->col_quad[j];
        for (int64_t p = m->q_start != nullptr ? m->q_start[j] : 0;
             m->q_start != nullptr && p < m->q_start[j + 1]; p++)
            qrow[m->q_index[p]] += m->q_value[p];
        for (int64_t k = 0; k < nc; k++)
            for (int64_t p = m->q_start != nullptr ? m->q_start[k] : 0;
                 m->q_start != nullptr && p < m->q_start[k + 1]; p++)
                if (m->q_index[p] == j)
                    qrow[k] += m->q_value[p];
        st = cm_zero_row(r, qrow, idx, nc);
    }
    for (int64_t i = 0; m->rq_start != nullptr && i < nr && st == JAOS_OK;
         i++) {
        for (int64_t p = m->rq_start[i]; p < m->rq_start[i + 1]; p++)
            touched[m->rq_i[p]] = touched[m->rq_j[p]] = 2;
        for (int64_t j = 0; j < nc && st == JAOS_OK; j++) {
            if (touched[j] != 2)
                continue;
            for (int64_t k = 0; k < nc; k++)
                qrow[k] = 0.0;
            for (int64_t p = m->rq_start[i]; p < m->rq_start[i + 1]; p++) {
                if (m->rq_i[p] == j)
                    qrow[m->rq_j[p]] += m->rq_v[p];
                else if (m->rq_j[p] == j)
                    qrow[m->rq_i[p]] += m->rq_v[p];
            }
            st = cm_zero_row(r, qrow, idx, nc);
        }
        for (int64_t p = m->rq_start[i]; p < m->rq_start[i + 1]; p++)
            touched[m->rq_i[p]] = touched[m->rq_j[p]] = 0;
    }
    for (int64_t k = 0; k < m->num_cone && st == JAOS_OK; k++)
        if (!flat[k])
            st = jaos_add_cone(r, m->cone_type[k],
                               m->cone_start[k + 1] - m->cone_start[k],
                               m->cone_col + m->cone_start[k]);
    if (st != JAOS_OK)
        goto out;
    r->cfg.log_cb = nullptr;
    r->cfg.progress_cb = nullptr;
    r->cfg.incumbent_cb = nullptr;
    if (m->cfg.work_limit > 0) {
        const int64_t left = m->cfg.work_limit - work->units;
        r->cfg.work_limit = left > 0 ? left : 1;
    }
    st = jaos_solve(r);
    jm_work_add(work, r->solve_work);
    if (st != JAOS_OK || jaos_status_of(r) != JAOS_SOLVE_OPTIMAL)
        goto out;
    st = jaos_solution(r, d, nullptr, nullptr, nullptr);
    if (st != JAOS_OK)
        goto out;
    double big = 0.0;
    for (int64_t j = 0; j < nc; j++)
        if (fabs(d[j]) > big)
            big = fabs(d[j]);
    for (int64_t j = 0; j < nc; j++) {
        if (fabs(d[j]) <= CONIC_RAY_ZERO * big)
            d[j] = 0.0;
        d[j] = d[j] < lo[j] ? lo[j] : d[j] > hi[j] ? hi[j] : d[j];
    }
    jaos_ray_report rr;
    st = jaos_check_ray(m, d, CONIC_RAY_PROBE_TOL, &rr);
    jm_log(m, JAOS_LOG_DETAIL, "conic: the direction solve ends %s, its "
           "direction rated %.3g, past a column bound %.3g, past a row side "
           "%.3g, curvature %.3g",
           jaos_solve_status_str(jaos_status_of(r)), rr.rate,
           rr.max_col_escape, rr.max_row_escape, rr.curvature);
    if (st == JAOS_OK && rr.certified) {
        for (int64_t j = 0; j < nc; j++)
            m->sol_ray[j] = d[j] == 0.0 ? 0.0 : d[j];
        m->ray_ok = true;
        *found = true;
    }
out:
    jaos_model_free(r);
    free(cost); free(lo); free(hi); free(d); free(qrow); free(touched);
    free(idx); free(flat);
    return st;
}

static double cm_cert_gap(jaos_model *m, const double *base, double t,
                          double tol, jaos_certificate_report *cr,
                          int64_t *calls)
{
    for (int64_t i = 0; i < m->num_row; i++)
        m->sol_farkas[i] = m->rq_start[i + 1] > m->rq_start[i]
                               ? t * base[i] : base[i];
    (*calls)++;
    if (jaos_check_conic_certificate(m, m->sol_farkas,
                                     m->num_cone > 0 ? m->sol_cone : nullptr,
                                     tol, cr) != JAOS_OK)
        return -INFINITY;
    return cr->gap;
}

static bool cm_cert_tilt(jaos_model *m, double tol,
                         jaos_certificate_report *cr, int64_t *calls)
{
    if (m->rq_start == nullptr || m->rq_nz == 0 || m->num_row == 0)
        return false;
    double *base = jm_alloc_array(m->num_row, sizeof *base);
    if (base == nullptr)
        return false;
    memcpy(base, m->sol_farkas, (size_t)m->num_row * sizeof *base);
    double lo = 0.0, at = 1.0, best = -INFINITY;
    for (int64_t k = -CONIC_CERT_TILT; k <= CONIC_CERT_TILT; k++) {
        const double t = ldexp(1.0, (int)k);
        const double g = cm_cert_gap(m, base, t, tol, cr, calls);
        if (g > best) {
            best = g;
            at = t;
        }
    }
    double hi = 2.0 * at;
    lo = 0.5 * at;
    for (int64_t k = 0; k < CONIC_CERT_TILT; k++) {
        const double ml = lo + (hi - lo) / 3.0, mr = hi - (hi - lo) / 3.0;
        const double gl = cm_cert_gap(m, base, ml, tol, cr, calls);
        const double gr = cm_cert_gap(m, base, mr, tol, cr, calls);
        if (gl > best) { best = gl; at = ml; }
        if (gr > best) { best = gr; at = mr; }
        if (gl < gr)
            lo = ml;
        else
            hi = mr;
    }
    const bool ok = cm_cert_gap(m, base, at, tol, cr, calls) > -INFINITY &&
                    cr->certified;
    if (!ok)
        memcpy(m->sol_farkas, base, (size_t)m->num_row * sizeof *base);
    free(base);
    return ok;
}

static bool cm_row_curves(const jaos_model *m, int64_t i, double y)
{
    if (m->rq_start == nullptr || y == 0.0)
        return true;
    for (int64_t p = m->rq_start[i]; p < m->rq_start[i + 1]; p++)
        if (m->rq_i[p] != m->rq_j[p] || y * m->rq_v[p] > 0.0)
            return false;
    return true;
}

static bool cm_cert_signs(jaos_model *m)
{
    bool moved = false;
    for (int64_t i = 0; i < m->num_row; i++) {
        if (cm_row_curves(m, i, m->sol_farkas[i]) ||
            !cm_row_curves(m, i, -m->sol_farkas[i]))
            continue;
        m->sol_farkas[i] = -m->sol_farkas[i];
        moved = true;
    }
    return moved;
}

static void cm_tidy_cones(const jaos_model *m, double *z, double tiny)
{
    for (int64_t k = 0; k < m->num_cone; k++) {
        double *const c = z + m->cone_start[k];
        if (m->cone_type[k] != JAOS_CONE_EXPONENTIAL) {
            for (int64_t t = 0; t < m->cone_start[k + 1] - m->cone_start[k]; t++)
                if (fabs(c[t]) <= tiny)
                    c[t] = 0.0;
            continue;
        }
        if (fabs(c[2]) > tiny || c[1] < -tiny)
            continue;
        c[2] = 0.0;
        for (int t = 0; t < 2; t++)
            if (fabs(c[t]) <= tiny)
                c[t] = 0.0;
    }
}

void jm_cone_project(const jaos_model *m, double *v)
{
    constexpr double RT = 0.70710678118654752440;
    for (int64_t k = 0; k < m->num_cone; k++) {
        if (m->cone_type[k] == JAOS_CONE_EXPONENTIAL)
            continue;
        const int64_t b = m->cone_start[k], e = m->cone_start[k + 1];
        const bool rot = m->cone_type[k] == JAOS_CONE_ROTATED && b + 1 < e;
        double head = v[b], second = 0.0, rest = 0.0;
        if (rot) {
            head = (v[b] + v[b + 1]) * RT;
            second = (v[b] - v[b + 1]) * RT;
            rest = second * second;
        }
        for (int64_t t = rot ? b + 2 : b + 1; t < e; t++)
            rest += v[t] * v[t];
        const double norm = sqrt(rest);
        if (norm <= head)
            continue;
        const double s = norm <= -head ? 0.0 : 0.5 * (head + norm) / norm;
        const double h = norm <= -head ? 0.0 : 0.5 * (head + norm);
        if (rot) {
            const double u = second * s;
            v[b] = (h + u) * RT;
            v[b + 1] = (h - u) * RT;
        } else {
            v[b] = h;
        }
        for (int64_t t = rot ? b + 2 : b + 1; t < e; t++)
            v[t] *= s;
    }
}

static double cm_cert_at(jaos_model *m, int64_t i, double v, double tol,
                         jaos_certificate_report *cr, int64_t *calls)
{
    const double keep = m->sol_farkas[i];
    m->sol_farkas[i] = v;
    (*calls)++;
    const bool ok = jaos_check_conic_certificate(
                        m, m->sol_farkas,
                        m->num_cone > 0 ? m->sol_cone : nullptr, tol, cr) ==
                    JAOS_OK;
    m->sol_farkas[i] = keep;
    return ok ? cr->gap : -INFINITY;
}

static bool cm_cert_climb(jaos_model *m, double tol,
                          jaos_certificate_report *cr, int64_t *calls)
{
    const int64_t nr = m->num_row;
    if (nr == 0 || *calls >= CONIC_CERT_CALLS)
        return false;
    double big = 0.0;
    for (int64_t i = 0; i < nr; i++)
        if (fabs(m->sol_farkas[i]) > big)
            big = fabs(m->sol_farkas[i]);
    if (!(big > 0.0))
        return false;
    double best = cm_cert_at(m, 0, m->sol_farkas[0], tol, cr, calls);
    bool certified = best > -INFINITY && cr->certified;
    for (int64_t sweep = 0; sweep < CONIC_CERT_SWEEPS && !certified; sweep++) {
        bool moved = false;
        for (int64_t i = 0; i < nr && !certified; i++) {
            const double at = m->sol_farkas[i];
            double pick = at;
            for (int64_t k = -CONIC_CERT_TILT;
                 k <= CONIC_CERT_TILT && *calls < CONIC_CERT_CALLS; k++) {
                const double step = ldexp(big, (int)k);
                for (int s = -1; s <= 1; s += 2) {
                    const double v = at + (double)s * step;
                    const double g = cm_cert_at(m, i, v, tol, cr, calls);
                    if (g > best) {
                        best = g;
                        pick = v;
                        certified = cr->certified;
                    }
                    if (certified)
                        break;
                }
                if (certified)
                    break;
            }
            if (pick != at) {
                m->sol_farkas[i] = pick;
                moved = true;
            }
        }
        if (!moved)
            break;
    }
    if (!certified)
        return false;
    return cm_cert_at(m, 0, m->sol_farkas[0], tol, cr, calls) > -INFINITY &&
           cr->certified;
}

static bool cm_cert_search(jaos_model *m, double tol, int64_t members,
                           jaos_certificate_report *cr, int64_t *calls)
{
    if (cm_cert_tilt(m, tol, cr, calls))
        return true;
    if (cm_cert_climb(m, tol, cr, calls))
        return true;
    if (cm_cert_signs(m) && cm_cert_climb(m, tol, cr, calls))
        return true;
    if (members > 0) {
        jm_cone_project(m, m->sol_cone);
        if (cm_cert_climb(m, tol, cr, calls))
            return true;
    }
    return false;
}

static jaos_status cm_cert_trim(jaos_model *m, double big, double tol)
{
    const int64_t n = m->num_col, nk = m->num_cone;
    const int64_t members = nk > 0 ? m->cone_start[nk] : 0;
    double *a = jm_calloc_array(n > 0 ? n : 1, sizeof *a);
    double *traf = jm_calloc_array(n > 0 ? n : 1, sizeof *traf);
    if (a == nullptr || traf == nullptr) {
        free(a); free(traf);
        return JAOS_ERR_OUT_OF_MEMORY;
    }
    for (int64_t j = 0; j < n; j++)
        for (int64_t p = m->a_start[j]; p < m->a_start[j + 1]; p++) {
            const double v = m->a_value[p] * m->sol_farkas[m->a_index[p]];
            a[j] += v;
            traf[j] += fabs(v);
        }
    for (int64_t t = 0; t < members; t++) {
        a[m->cone_col[t]] += m->sol_cone[t];
        traf[m->cone_col[t]] += fabs(m->sol_cone[t]);
    }
    const double tiny = CONIC_RAY_ZERO * big;
    for (int64_t j = 0; j < n; j++) {
        if (!(fabs(a[j]) > tol * traf[j]) || traf[j] > tiny ||
            isfinite(a[j] > 0.0 ? m->col_upper[j] : m->col_lower[j]))
            continue;
        for (int64_t p = m->a_start[j]; p < m->a_start[j + 1]; p++)
            if (fabs(m->sol_farkas[m->a_index[p]]) <= tiny)
                m->sol_farkas[m->a_index[p]] = 0.0;
        for (int64_t k = 0; k < nk; k++) {
            const int64_t b = m->cone_start[k], e = m->cone_start[k + 1];
            const int64_t heads = m->cone_type[k] == JAOS_CONE_EXPONENTIAL ? 3
                                  : m->cone_type[k] == JAOS_CONE_ROTATED   ? 2
                                                                           : 1;
            for (int64_t t = b; t < e; t++) {
                if (m->cone_col[t] != j)
                    continue;
                bool small = true;
                for (int64_t u = b; u < e && t < b + heads; u++)
                    small = small && fabs(m->sol_cone[u]) <= tiny;
                if (t >= b + heads)
                    m->sol_cone[t] = 0.0;
                else if (small)
                    for (int64_t u = b; u < e; u++)
                        m->sol_cone[u] = 0.0;
            }
        }
    }
    free(a); free(traf);
    return JAOS_OK;
}

static jaos_status cm_cert_close(jaos_model *m)
{
    const int64_t n = m->num_col, members = m->cone_start[m->num_cone];
    int64_t *seen = jm_calloc_array(n > 0 ? n : 1, sizeof *seen);
    if (seen == nullptr)
        return JAOS_ERR_OUT_OF_MEMORY;
    for (int64_t t = 0; t < members; t++)
        seen[m->cone_col[t]]++;
    for (int64_t t = 0; t < members; t++) {
        const int64_t j = m->cone_col[t];
        if (seen[j] != 1 || isfinite(m->col_lower[j]) ||
            isfinite(m->col_upper[j]))
            continue;
        double a = 0.0, ac = 0.0;
        for (int64_t p = m->a_start[j]; p < m->a_start[j + 1]; p++)
            cm_add_product(&a, &ac, -m->a_value[p], m->sol_farkas[m->a_index[p]]);
        m->sol_cone[t] = a + ac;
    }
    for (int64_t k = 0; k < m->num_cone; k++) {
        const int64_t b = m->cone_start[k], j = m->cone_col[b + 1];
        double *const z = m->sol_cone + b;
        if (m->cone_type[k] != JAOS_CONE_EXPONENTIAL || !(z[0] >= 0.0) ||
            (!isfinite(m->col_lower[j]) && !isfinite(m->col_upper[j])))
            continue;
        const double need = z[2] < 0.0 ? z[2] * (1.0 + jm_ln(z[0] / -z[2])) : 0.0;
        if (z[2] <= 0.0 && z[1] < need && isfinite(need))
            z[1] = need;
    }
    free(seen);
    return JAOS_OK;
}

static int64_t cm_new_col(double *cost, double *lo, double *hi, int64_t *k,
                          double c, double l, double h)
{
    cost[*k] = c;
    lo[*k] = l;
    hi[*k] = h;
    return (*k)++;
}

static void cm_trip_put(cm_trip *tr, int64_t *kt, int64_t row, int64_t col,
                        double v)
{
    if (col >= 0 && v != 0.0)
        tr[(*kt)++] = (cm_trip){row, col, v};
}

static jaos_status cm_cert_solve(jaos_model *m, double tol, bool plain,
                                 int64_t *spent, jaos_certificate_report *cr,
                                 bool *found)
{
    const int64_t n = m->num_col, nr = m->num_row, nk = m->num_cone;
    const int64_t members = nk > 0 ? m->cone_start[nk] : 0;
    const int64_t nv = 2 * nr + members + 3 * n;
    const int64_t nt = 2 * m->a_start[n] + 2 * members + 2 * m->rq_nz +
                       2 * nr + 7 * n + 1;
    *found = false;
    int64_t *at = jm_alloc_array(2 * nr + members + 4 * n + 1, sizeof *at);
    cm_trip *tr = jm_alloc_array(nt, sizeof *tr);
    double *cost = jm_alloc_array(nv > 0 ? nv : 1, sizeof *cost);
    double *lo = jm_alloc_array(nv > 0 ? nv : 1, sizeof *lo);
    double *hi = jm_alloc_array(nv > 0 ? nv : 1, sizeof *hi);
    double *rl = jm_alloc_array(2 * n + 1, sizeof *rl);
    double *ru = jm_alloc_array(2 * n + 1, sizeof *ru);
    int64_t *cs = jm_calloc_array(nv + 1, sizeof *cs);
    int64_t *ri = jm_alloc_array(nt, sizeof *ri);
    double *rv = jm_alloc_array(nt, sizeof *rv);
    double *x = jm_alloc_array(nv > 0 ? nv : 1, sizeof *x);
    jaos_model *q = nullptr;
    jaos_status st = JAOS_ERR_OUT_OF_MEMORY;
    if (at == nullptr || tr == nullptr || cost == nullptr || lo == nullptr ||
        hi == nullptr || rl == nullptr || ru == nullptr || cs == nullptr ||
        ri == nullptr || rv == nullptr || x == nullptr)
        goto out;
    int64_t *pc = at, *nc = pc + nr, *zc = nc + nr, *c1 = zc + members;
    int64_t *c2 = c1 + n, *c3 = c2 + n, *wr = c3 + n;
    int64_t k = 0, kt = 0, nq = n;
    for (int64_t j = 0; j < n; j++)
        wr[j] = -1;
    for (int64_t i = 0; i < nr; i++) {
        const int64_t qb = m->rq_start != nullptr ? m->rq_start[i] : 0;
        const int64_t qe = m->rq_start != nullptr ? m->rq_start[i + 1] : 0;
        bool up = isfinite(m->row_lower[i]), dn = isfinite(m->row_upper[i]);
        if (plain && qe > qb)
            up = dn = false;
        for (int64_t p = qb; p < qe; p++) {
            if (m->rq_i[p] != m->rq_j[p])
                up = dn = false;
            if (m->rq_v[p] > 0.0)
                up = false;
            if (m->rq_v[p] < 0.0)
                dn = false;
        }
        pc[i] = up ? cm_new_col(cost, lo, hi, &k, 1.0, 0.0, INFINITY) : -1;
        nc[i] = dn ? cm_new_col(cost, lo, hi, &k, 1.0, 0.0, INFINITY) : -1;
        for (int64_t p = qb; (up || dn) && p < qe; p++)
            if (m->rq_v[p] != 0.0 && wr[m->rq_i[p]] < 0)
                wr[m->rq_i[p]] = nq++;
    }
    for (int64_t c = 0; c < nk; c++) {
        const int64_t b = m->cone_start[c];
        const bool rot = m->cone_type[c] != JAOS_CONE_QUADRATIC;
        for (int64_t t = b; t < m->cone_start[c + 1]; t++)
            zc[t] = cm_new_col(cost, lo, hi, &k,
                               t == b || (rot && t == b + 1) ? 1.0 : 0.0,
                               -INFINITY, INFINITY);
    }
    for (int64_t j = 0; j < n; j++) {
        if (wr[j] >= 0) {
            c1[j] = cm_new_col(cost, lo, hi, &k, 0.0, 0.0, INFINITY);
            c2[j] = cm_new_col(cost, lo, hi, &k, 0.0, 0.0, INFINITY);
            c3[j] = cm_new_col(cost, lo, hi, &k, 0.0, -INFINITY, INFINITY);
        } else {
            c1[j] = isfinite(m->col_upper[j])
                        ? cm_new_col(cost, lo, hi, &k, 0.0, 0.0, INFINITY)
                        : -1;
            c2[j] = isfinite(m->col_lower[j])
                        ? cm_new_col(cost, lo, hi, &k, 0.0, 0.0, INFINITY)
                        : -1;
            c3[j] = -1;
        }
    }
    for (int64_t r = 0; r < nq; r++)
        rl[r] = ru[r] = 0.0;
    rl[nq] = 1.0;
    ru[nq] = INFINITY;
    for (int64_t j = 0; j < n; j++) {
        for (int64_t p = m->a_start[j]; p < m->a_start[j + 1]; p++) {
            cm_trip_put(tr, &kt, j, pc[m->a_index[p]], m->a_value[p]);
            cm_trip_put(tr, &kt, j, nc[m->a_index[p]], -m->a_value[p]);
        }
        if (wr[j] >= 0) {
            cm_trip_put(tr, &kt, j, c3[j], -1.0);
            cm_trip_put(tr, &kt, wr[j], c2[j], 1.0);
            cm_trip_put(tr, &kt, nq, c1[j], -1.0);
        } else {
            cm_trip_put(tr, &kt, j, c1[j], -1.0);
            cm_trip_put(tr, &kt, j, c2[j], 1.0);
            cm_trip_put(tr, &kt, nq, c1[j], -m->col_upper[j]);
            cm_trip_put(tr, &kt, nq, c2[j], m->col_lower[j]);
        }
    }
    for (int64_t c = 0; c < nk; c++) {
        const int64_t b = m->cone_start[c];
        const bool bent = m->cone_type[c] == JAOS_CONE_EXPONENTIAL;
        for (int64_t t = b; t < (bent ? b + 1 : m->cone_start[c + 1]); t++)
            cm_trip_put(tr, &kt, m->cone_col[t], zc[t], 1.0);
        if (bent) {
            cm_trip_put(tr, &kt, m->cone_col[b + 1], zc[b + 1], -1.0);
            cm_trip_put(tr, &kt, m->cone_col[b + 1], zc[b + 2], -1.0);
            cm_trip_put(tr, &kt, m->cone_col[b + 2], zc[b + 1], -1.0);
        }
    }
    for (int64_t i = 0; i < nr; i++) {
        for (int64_t p = m->rq_start != nullptr ? m->rq_start[i] : 0;
             m->rq_start != nullptr && p < m->rq_start[i + 1]; p++) {
            const int64_t j = m->rq_i[p];
            if (wr[j] < 0)
                continue;
            cm_trip_put(tr, &kt, wr[j], pc[i], m->rq_v[p]);
            cm_trip_put(tr, &kt, wr[j], nc[i], -m->rq_v[p]);
        }
        if (pc[i] >= 0)
            cm_trip_put(tr, &kt, nq, pc[i], m->row_lower[i]);
        if (nc[i] >= 0)
            cm_trip_put(tr, &kt, nq, nc[i], -m->row_upper[i]);
    }
    qsort(tr, (size_t)kt, sizeof *tr, cm_trip_order);
    int64_t nz = 0;
    for (int64_t p = 0; p < kt; p++) {
        if (nz > 0 && p > 0 && tr[p - 1].col == tr[p].col &&
            tr[p - 1].row == tr[p].row) {
            rv[nz - 1] += tr[p].v;
            continue;
        }
        ri[nz] = tr[p].row;
        rv[nz++] = tr[p].v;
        cs[tr[p].col + 1]++;
    }
    for (int64_t j = 0; j < k; j++)
        cs[j + 1] += cs[j];
    *spent += kt * JM_WORK_NONZERO;
    if (k == 0) {
        st = JAOS_OK;
        goto out;
    }
    st = jaos_model_new(&q);
    if (st != JAOS_OK)
        goto out;
    st = jaos_load_lp(q, k, nq + 1, JAOS_MINIMIZE, 0.0, cost, lo, hi, rl, ru,
                      nz, cs, ri, rv);
    for (int64_t c = 0; c < nk && st == JAOS_OK; c++)
        st = jaos_add_cone(q, m->cone_type[c],
                           m->cone_start[c + 1] - m->cone_start[c],
                           zc + m->cone_start[c]);
    for (int64_t j = 0; j < n && st == JAOS_OK; j++)
        if (wr[j] >= 0)
            st = jaos_add_cone(q, JAOS_CONE_ROTATED, 3,
                               (int64_t[]){c1[j], c2[j], c3[j]});
    if (st != JAOS_OK)
        goto out;
    if (m->cfg.work_limit > 0) {
        const int64_t left = m->cfg.work_limit - m->solve_work - *spent;
        q->cfg.work_limit = left > 0 ? left : 1;
    }
    q->cfg.primal_tol = m->cfg.primal_tol;
    q->cfg.dual_tol = m->cfg.dual_tol;
    q->cfg.no_cert_solve = true;
    st = jaos_solve(q);
    *spent += jaos_work_units(q);
    if (st != JAOS_OK)
        goto out;
    if (jaos_status_of(q) != JAOS_SOLVE_OPTIMAL)
        goto report;
    st = jaos_solution(q, x, nullptr, nullptr, nullptr);
    if (st != JAOS_OK)
        goto out;
    double big = 0.0;
    for (int64_t i = 0; i < nr; i++) {
        m->sol_farkas[i] = (pc[i] >= 0 ? x[pc[i]] : 0.0) -
                           (nc[i] >= 0 ? x[nc[i]] : 0.0);
        if (fabs(m->sol_farkas[i]) > big)
            big = fabs(m->sol_farkas[i]);
    }
    for (int64_t t = 0; t < members; t++)
        m->sol_cone[t] = x[zc[t]];
    for (int64_t c = 0; c < nk; c++)
        if (m->cone_type[c] == JAOS_CONE_EXPONENTIAL) {
            const int64_t b = m->cone_start[c];
            m->sol_cone[b + 1] = -x[zc[b + 1]] - x[zc[b + 2]];
            m->sol_cone[b + 2] = -x[zc[b + 1]];
        }
    for (int64_t t = 0; t < members; t++)
        if (fabs(m->sol_cone[t]) > big)
            big = fabs(m->sol_cone[t]);
    for (int64_t i = 0; i < nr; i++)
        if (fabs(m->sol_farkas[i]) <= CONIC_RAY_ZERO * big)
            m->sol_farkas[i] = 0.0;
    cm_tidy_cones(m, m->sol_cone, CONIC_RAY_ZERO * big);
    *spent += m->num_nz + n + nr + 1;
    *found = jaos_check_conic_certificate(m, m->sol_farkas,
                                          nk > 0 ? m->sol_cone : nullptr, tol,
                                          cr) == JAOS_OK &&
             cr->certified;
    if (!*found && jm_model_has_exponential(m)) {
        st = cm_cert_close(m);
        if (st != JAOS_OK)
            goto out;
        *found = jaos_check_conic_certificate(m, m->sol_farkas, m->sol_cone,
                                              tol, cr) == JAOS_OK &&
                 cr->certified;
    }
report:
    jm_log(m, JAOS_LOG_SUMMARY, "conic: a solve over the certificate's "
           "multipliers ends %s; the certificate checker %s its point",
           jaos_solve_status_str(jaos_status_of(q)),
           *found ? "takes" : "does not take");
out:
    jaos_model_free(q);
    free(at); free(tr); free(cost); free(lo); free(hi); free(rl); free(ru);
    free(cs); free(ri); free(rv); free(x);
    return st;
}

static int64_t cm_alone(const jaos_model *m, uint8_t *used, double *val)
{
    const int64_t n = m->num_col;
    const double sigma = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    for (int64_t k = 0; k < m->num_cone; k++)
        for (int64_t t = m->cone_start[k]; t < m->cone_start[k + 1]; t++)
            used[m->cone_col[t]] = 1;
    for (int64_t p = 0; p < m->rq_nz; p++)
        used[m->rq_i[p]] = used[m->rq_j[p]] = 1;
    for (int64_t j = 0; m->q_start != nullptr && j < n; j++)
        for (int64_t p = m->q_start[j]; p < m->q_start[j + 1]; p++)
            used[j] = used[m->q_index[p]] = 1;
    for (int64_t k = 0; k < m->num_sos; k++)
        for (int64_t t = m->sos_start[k]; t < m->sos_start[k + 1]; t++)
            used[m->sos_col[t]] = 1;
    int64_t count = 0;
    for (int64_t j = 0; j < n; j++) {
        const double lo = m->col_lower[j], hi = m->col_upper[j];
        if (used[j] || m->a_start[j + 1] > m->a_start[j] || lo >= hi ||
            (m->col_integer != nullptr && m->col_integer[j]) ||
            (m->col_semi != nullptr && m->col_semi[j])) {
            used[j] = 1;
            continue;
        }
        const double c = sigma * m->col_cost[j];
        const double q = m->col_quad != nullptr ? sigma * m->col_quad[j] : 0.0;
        double v = q > 0.0 ? -c / q : c > 0.0 ? lo : c < 0.0 ? hi : 0.0;
        if (v < lo)
            v = lo;
        if (v > hi)
            v = hi;
        if (!isfinite(v) || q < 0.0) {
            used[j] = 1;
            continue;
        }
        val[j] = v;
        count++;
    }
    return count;
}

typedef struct {
    int64_t *up, *at, *list, *order;
    int64_t *ri, *rj;
    double *rv;
    int64_t touched, pieces;
} cm_wide;

static void cm_wide_free(cm_wide *w)
{
    free(w->up); free(w->at); free(w->list); free(w->order);
    free(w->ri); free(w->rj); free(w->rv);
}

static int64_t cm_root(int64_t *up, int64_t j)
{
    while (up[j] != j) {
        up[j] = up[up[j]];
        j = up[j];
    }
    return j;
}

static bool cm_held_at_zero(const jaos_model *m, int64_t j)
{
    return m->col_lower[j] == 0.0 && m->col_upper[j] == 0.0;
}

static int64_t cm_touched(const jaos_model *m, int64_t i, cm_wide *w)
{
    w->touched = 0;
    for (int64_t p = m->rq_start[i]; p < m->rq_start[i + 1]; p++) {
        const int64_t e[2] = {m->rq_i[p], m->rq_j[p]};
        if (cm_held_at_zero(m, e[0]) || cm_held_at_zero(m, e[1]) ||
            m->rq_v[p] == 0.0)
            continue;
        for (int t = 0; t < 2; t++)
            if (w->up[e[t]] < 0) {
                w->up[e[t]] = e[t];
                w->list[w->touched++] = e[t];
            }
        const int64_t a = cm_root(w->up, e[0]), b = cm_root(w->up, e[1]);
        w->up[a > b ? a : b] = a > b ? b : a;
    }
    w->pieces = 0;
    for (int64_t t = 0; t < w->touched; t++)
        w->pieces += w->up[w->list[t]] == w->list[t];
    return w->touched;
}

static int64_t cm_whole(const jaos_model *m, int64_t i, const cm_wide *w)
{
    return m->rq_start[i + 1] - m->rq_start[i] <= CONIC_QC_SPARSE * w->touched
               ? CONIC_QC_SPLIT : CONIC_QC_DENSE;
}

static void cm_untouch(cm_wide *w)
{
    for (int64_t t = 0; t < w->touched; t++)
        w->up[w->list[t]] = -1;
}

static jaos_status cm_piece(jaos_model *red, int64_t row, double side,
                            int64_t n, const int64_t *ri, const int64_t *rj,
                            const double *rv)
{
    const double cost = 0.0, lo = -INFINITY, hi = INFINITY, zero = 0.0;
    const int64_t start[2] = {0, 1}, r0[2] = {0, 1};
    const int64_t t = red->num_col, at = red->num_row;
    const double minus = -1.0;
    jaos_status st = jaos_add_cols(red, 1, &cost, &lo, &hi, 1, start, &row, &side);
    if (st == JAOS_OK)
        st = jaos_add_rows(red, 1, &lo, &zero, 1, r0, &t, &minus);
    if (st == JAOS_OK)
        st = jaos_set_row_quadratic(red, at, n, ri, rj, rv);
    return st;
}

static jaos_status cm_linked(jaos_model *red, const jaos_model *m, int64_t i,
                             double sgn, const int64_t *cols, int64_t k,
                             cm_wide *w, jm_work *work)
{
    if (k < 1 || k >= INT32_MAX)
        return JAOS_ERR_INVALID_INPUT;
    int64_t *start = jm_calloc_array(k > 0 ? k + 1 : 1, sizeof *start);
    int64_t *fill = jm_calloc_array(k, sizeof *fill);
    jm_chol c;
    jm_chol_init(&c);
    int64_t *index = nullptr;
    double *value = nullptr;
    jaos_status st = JAOS_ERR_OUT_OF_MEMORY;
    if (start == nullptr || fill == nullptr)
        goto done;
    for (int64_t t = 0; t < k; t++) {
        w->at[cols[t]] = t;
        start[t + 1] = 1;
    }
    double big = 0.0;
    for (int64_t p = m->rq_start[i]; p < m->rq_start[i + 1]; p++) {
        const int64_t a = w->at[m->rq_i[p]], b = w->at[m->rq_j[p]];
        if (a < 0 || b < 0)
            continue;
        big = fmax(big, fabs(m->rq_v[p]));
        if (a != b) {
            start[a + 1]++;
            start[b + 1]++;
        }
    }
    for (int64_t t = 0; t < k; t++)
        start[t + 1] += start[t];
    const int64_t held = start[k];
    if (held < 1 || held > k + 2 * m->rq_nz)
        goto done;
    index = jm_alloc_array(held, sizeof *index);
    value = jm_calloc_array(held, sizeof *value);
    if (index == nullptr || value == nullptr)
        goto done;
    const double ridge = CONIC_QC_RIDGE * (big > 0.0 ? big : 1.0);
    for (int64_t t = 0; t < k; t++) {
        index[start[t]] = t;
        value[start[t]] = ridge;
        fill[t] = 1;
    }
    for (int64_t p = m->rq_start[i]; p < m->rq_start[i + 1]; p++) {
        const int64_t a = w->at[m->rq_i[p]], b = w->at[m->rq_j[p]];
        if (a < 0 || b < 0)
            continue;
        const double v = sgn * m->rq_v[p];
        if (a == b) {
            value[start[a]] += v;
            continue;
        }
        index[start[a] + fill[a]] = b;
        value[start[a] + fill[a]++] = v;
        index[start[b] + fill[b]] = a;
        value[start[b] + fill[b]++] = v;
    }
    st = jm_chol_symbolic(&c, k, start, index, work);
    if (st == JAOS_OK)
        st = jm_ldlt_numeric(&c, value, nullptr, ridge * 1e-6, work);
    for (int64_t t = 0; st == JAOS_OK && t < k; t++)
        if (c.d[t] < 0.5 * ridge) {
            jm_set_err(red, "row %lld has a quadratic part that is not convex "
                       "on its %s side", (long long)i, sgn > 0.0 ? "upper" : "lower");
            st = JAOS_ERR_INVALID_INPUT;
        }
    const int64_t base = red->num_col;
    for (int64_t t = 0; st == JAOS_OK && t < k; t++) {
        const double cost = 0.0, lo = -INFINITY, hi = INFINITY;
        const int64_t none[2] = {0, 0};
        st = jaos_add_cols(red, 1, &cost, &lo, &hi, 0, none, nullptr, nullptr);
    }
    for (int64_t t = 0; st == JAOS_OK && t < k; t++) {
        const double root = sqrt(c.d[t]), zero = 0.0;
        int64_t n = 0;
        w->ri[n] = base + t;
        w->rv[n++] = -1.0;
        w->ri[n] = cols[c.perm[t]];
        w->rv[n++] = root;
        for (int64_t p = c.l_start[t] + 1; p < c.l_start[t + 1]; p++) {
            w->ri[n] = cols[c.perm[c.l_index[p]]];
            w->rv[n++] = root * c.l_value[p];
        }
        const int64_t span[2] = {0, n};
        st = jaos_add_rows(red, 1, &zero, &zero, n, span, w->ri, w->rv);
    }
    for (int64_t t = 0; st == JAOS_OK && t < k; t += CONIC_QC_GROUP) {
        int64_t n = 0;
        for (int64_t u = t; u < k && u < t + CONIC_QC_GROUP; u++) {
            w->ri[n] = w->rj[n] = base + u;
            w->rv[n++] = 1.0;
        }
        st = cm_piece(red, i, sgn, n, w->ri, w->rj, w->rv);
    }
done:
    for (int64_t t = 0; t < k; t++)
        w->at[cols[t]] = -1;
    jm_chol_free(&c);
    free(start); free(fill); free(index); free(value);
    return st;
}

static int cm_group_order(const void *a, const void *b)
{
    const int64_t *const x = a, *const y = b;
    if (x[0] != y[0])
        return x[0] < y[0] ? -1 : 1;
    return (x[1] > y[1]) - (x[1] < y[1]);
}

static jaos_status cm_split_row(jaos_model *red, const jaos_model *m, int64_t i,
                                cm_wide *w, jm_work *work)
{
    const double sgn = isfinite(m->row_upper[i]) ? 1.0 : -1.0;
    const int64_t n = w->touched;
    for (int64_t t = 0; t < n; t++) {
        w->order[2 * t] = cm_root(w->up, w->list[t]);
        w->order[2 * t + 1] = w->list[t];
    }
    if (n > 1)
        qsort(w->order, (size_t)n, 2 * sizeof *w->order, cm_group_order);
    jaos_status st = jaos_set_row_quadratic(red, i, 0, nullptr, nullptr, nullptr);
    int64_t *cols = jm_alloc_array(n > 0 ? n : 1, sizeof *cols);
    if (cols == nullptr)
        return JAOS_ERR_OUT_OF_MEMORY;
    int64_t group = 0;
    for (int64_t a = 0; st == JAOS_OK && a < n;) {
        int64_t b = a, k = 0;
        while (b < n) {
            int64_t e = b + 1;
            while (e < n && w->order[2 * e] == w->order[2 * b])
                e++;
            if (k > 0 && k + e - b > CONIC_QC_GROUP)
                break;
            for (; b < e; b++)
                cols[k++] = w->order[2 * b + 1];
        }
        a = b;
        if (k > cm_whole(m, i, w)) {
            st = cm_linked(red, m, i, sgn, cols, k, w, work);
            continue;
        }
        for (int64_t t = 0; t < k; t++)
            w->at[cols[t]] = group;
        group++;
    }
    int64_t *first = jm_calloc_array(group > 0 ? group + 1 : 1, sizeof *first);
    int64_t *slot = nullptr;
    const int64_t pb = m->rq_start[i], pe = m->rq_start[i + 1];
    if (first == nullptr)
        st = JAOS_ERR_OUT_OF_MEMORY;
    if (st == JAOS_OK) {
        for (int64_t p = pb; p < pe; p++) {
            const int64_t g = w->at[m->rq_i[p]];
            if (g >= 0 && w->at[m->rq_j[p]] == g)
                first[g + 1]++;
        }
        for (int64_t g = 0; g < group; g++)
            first[g + 1] += first[g];
        slot = jm_alloc_array(group > 0 ? group : 1, sizeof *slot);
        if (slot == nullptr)
            st = JAOS_ERR_OUT_OF_MEMORY;
        for (int64_t g = 0; st == JAOS_OK && g < group; g++)
            slot[g] = first[g];
        for (int64_t p = pb; st == JAOS_OK && p < pe; p++) {
            const int64_t g = w->at[m->rq_i[p]];
            if (g < 0 || w->at[m->rq_j[p]] != g)
                continue;
            w->ri[slot[g]] = m->rq_i[p];
            w->rj[slot[g]] = m->rq_j[p];
            w->rv[slot[g]++] = sgn * m->rq_v[p];
        }
        for (int64_t g = 0; st == JAOS_OK && g < group; g++)
            st = cm_piece(red, i, sgn, first[g + 1] - first[g], w->ri + first[g],
                          w->rj + first[g], w->rv + first[g]);
    }
    for (int64_t t = 0; t < n; t++)
        w->at[w->list[t]] = -1;
    free(first);
    free(slot);
    free(cols);
    return st;
}

static jaos_status cm_adopt_first(jaos_model *m, jaos_model *red, double started,
                                  int64_t work0, int64_t iters0)
{
    const int64_t n = m->num_col, nr = m->num_row;
    const int64_t members = m->num_cone > 0 ? m->cone_start[m->num_cone] : 0;
    jaos_status st = jm_model_ensure_solution_arrays(m);
    if (st == JAOS_OK)
        st = jm_model_ensure_rowwise(m);
    if (st == JAOS_OK && members > 0 && m->sol_cone == nullptr &&
        (m->sol_cone = jm_calloc_array(members, sizeof *m->sol_cone)) == nullptr)
        st = JAOS_ERR_OUT_OF_MEMORY;
    if (st != JAOS_OK)
        return st;
    m->solve_status = jaos_status_of(red);
    m->solve_iters = iters0 + jaos_iterations(red);
    m->solve_barrier_iters = m->solve_iters;
    m->solve_work = work0 + jaos_work_units(red);
    m->solve_time = jm_monotonic_seconds() - started;
    m->sol_basis_ok = false;
    m->conic_rough = red->conic_rough;
    m->farkas_ok = red->farkas_ok;
    m->ray_ok = red->ray_ok;
    m->cone_ok = red->cone_ok;
    for (int64_t j = 0; j < n; j++) {
        m->sol_col_status[j] = JAOS_BASIS_BASIC;
        m->sol_col[j] = red->sol_col[j];
        m->sol_redcost[j] = red->sol_redcost[j];
        m->sol_ray[j] = red->sol_ray[j];
    }
    for (int64_t i = 0; i < nr; i++) {
        m->sol_row_status[i] = JAOS_BASIS_BASIC;
        m->sol_dual[i] = red->sol_dual[i];
        m->sol_farkas[i] = red->sol_farkas[i];
        double act = 0.0, comp = 0.0;
        for (int64_t p = m->ar_start[i]; p < m->ar_start[i + 1]; p++)
            cm_add_product(&act, &comp, m->ar_value[p], m->sol_col[m->ar_index[p]]);
        for (int64_t p = m->rq_start[i]; p < m->rq_start[i + 1]; p++)
            cm_add_product(&act, &comp,
                           (m->rq_i[p] == m->rq_j[p] ? 0.5 : 1.0) * m->rq_v[p] *
                               m->sol_col[m->rq_i[p]],
                           m->sol_col[m->rq_j[p]]);
        m->sol_row[i] = act + comp == 0.0 ? 0.0 : act + comp;
    }
    if (members > 0 && red->sol_cone != nullptr)
        memcpy(m->sol_cone, red->sol_cone, (size_t)members * sizeof *m->sol_cone);
    if (jm_model_no_duals(red))
        cm_void_duals(m);
    if (m->solve_status == JAOS_SOLVE_OPTIMAL)
        jm_model_publish_objective(m);
    else if (jaos_model_error(red)[0] != '\0')
        jm_set_err(m, "%s", jaos_model_error(red));
    return JAOS_OK;
}

static jaos_status cm_split_wide(jaos_model *m, int64_t work0, int64_t iters0,
                                 bool *done)
{
    *done = false;
    if (m->rq_nz == 0)
        return JAOS_OK;
    const double started = jm_monotonic_seconds();
    const int64_t n = m->num_col;
    cm_wide w = {0};
    if (n < 1)
        return JAOS_OK;
    w.up = jm_alloc_array(n, sizeof *w.up);
    w.at = jm_alloc_array(n, sizeof *w.at);
    w.list = jm_alloc_array(n, sizeof *w.list);
    w.order = jm_alloc_array(2 * n, sizeof *w.order);
    w.ri = jm_alloc_array(m->rq_nz + n + 2, sizeof *w.ri);
    w.rj = jm_alloc_array(m->rq_nz + n + 2, sizeof *w.rj);
    w.rv = jm_alloc_array(m->rq_nz + n + 2, sizeof *w.rv);
    jaos_model *red = nullptr;
    jm_work work = {0};
    jaos_status st = JAOS_ERR_OUT_OF_MEMORY;
    if (!w.up || !w.at || !w.list || !w.order || !w.ri || !w.rj || !w.rv)
        goto done;
    for (int64_t j = 0; j < n; j++)
        w.up[j] = w.at[j] = -1;
    st = JAOS_OK;
    int64_t wide = 0;
    for (int64_t i = 0; st == JAOS_OK && i < m->num_row; i++) {
        const bool one = isfinite(m->row_lower[i]) != isfinite(m->row_upper[i]);
        if (!one || m->rq_start[i + 1] - m->rq_start[i] < CONIC_QC_SPLIT / 2)
            continue;
        const int64_t over = cm_touched(m, i, &w);
        if (over > cm_whole(m, i, &w) ||
            (over > CONIC_QC_SPLIT && w.pieces > 1)) {
            if (red == nullptr)
                st = jaos_model_copy(m, &red);
            if (st == JAOS_OK)
                st = cm_split_row(red, m, i, &w, &work);
            wide++;
        }
        cm_untouch(&w);
    }
    if (st != JAOS_OK || wide == 0)
        goto done;
    if (m->cfg.work_limit > 0) {
        const int64_t left = m->cfg.work_limit - work0 - work.units;
        red->cfg.work_limit = left > 0 ? left : 1;
    }
    jm_log(m, JAOS_LOG_SUMMARY, "conic: %lld quadratic rows over more than "
           "%lld columns are split into %lld rows of their own",
           (long long)wide, (long long)CONIC_QC_SPLIT,
           (long long)(red->num_row - m->num_row));
    st = jaos_solve(red);
    if (st == JAOS_OK)
        st = cm_adopt_first(m, red, started, work0 + work.units, iters0);
    *done = st == JAOS_OK;
done:
    if (st != JAOS_OK && red != nullptr && jaos_model_error(red)[0] != '\0')
        jm_set_err(m, "%s", jaos_model_error(red));
    jaos_model_free(red);
    cm_wide_free(&w);
    return st;
}

static jaos_status cm_without_alone(jaos_model *m, const uint8_t *used,
                                    const double *val, int64_t count,
                                    int64_t work0, int64_t iters0)
{
    const int64_t n = m->num_col, nr = m->num_row;
    const int64_t members = m->num_cone > 0 ? m->cone_start[m->num_cone] : 0;
    const double started = jm_monotonic_seconds();
    jaos_model *red = nullptr;
    int64_t *gone = jm_alloc_array(count, sizeof *gone);
    jaos_status st = jaos_model_copy(m, &red);
    if (st != JAOS_OK || gone == nullptr) {
        free(gone);
        jaos_model_free(red);
        return st == JAOS_OK ? JAOS_ERR_OUT_OF_MEMORY : st;
    }
    double off = red->obj_offset, offc = 0.0;
    int64_t at = 0;
    for (int64_t j = 0; j < n; j++) {
        if (used[j])
            continue;
        gone[at++] = j;
        cm_add_product(&off, &offc, m->col_cost[j], val[j]);
        if (m->col_quad != nullptr && m->col_quad[j] != 0.0)
            cm_add_product(&off, &offc, 0.5 * m->col_quad[j] * val[j],
                           val[j]);
    }
    red->obj_offset = off + offc;
    st = jaos_delete_cols(red, count, gone);
    free(gone);
    if (st == JAOS_OK && m->cfg.work_limit > 0) {
        const int64_t left = m->cfg.work_limit - work0;
        red->cfg.work_limit = left > 0 ? left : 1;
    }
    if (st == JAOS_OK) {
        jm_log(m, JAOS_LOG_SUMMARY, "conic: %lld columns touch no row, no "
               "cone and no other column; each takes the minimiser of its "
               "own objective term and the walk solves the rest",
               (long long)count);
        st = jaos_solve(red);
    }
    if (st == JAOS_OK)
        st = jm_model_ensure_solution_arrays(m);
    if (st == JAOS_OK && members > 0 && m->sol_cone == nullptr &&
        (m->sol_cone = jm_calloc_array(members, sizeof *m->sol_cone)) ==
            nullptr)
        st = JAOS_ERR_OUT_OF_MEMORY;
    if (st != JAOS_OK) {
        if (red != nullptr && jaos_model_error(red)[0] != '\0')
            jm_set_err(m, "%s", jaos_model_error(red));
        jaos_model_free(red);
        return st;
    }
    m->solve_status = jaos_status_of(red);
    m->solve_iters = iters0 + jaos_iterations(red);
    m->solve_barrier_iters = m->solve_iters;
    m->solve_work = work0 + jaos_work_units(red);
    m->solve_time = jm_monotonic_seconds() - started;
    m->sol_basis_ok = false;
    m->conic_rough = red->conic_rough;
    m->farkas_ok = red->farkas_ok;
    m->ray_ok = red->ray_ok;
    m->cone_ok = red->cone_ok;
    for (int64_t j = 0, k = 0; j < n; j++) {
        m->sol_col_status[j] = JAOS_BASIS_BASIC;
        if (!used[j]) {
            m->sol_col[j] = val[j];
            m->sol_redcost[j] = m->col_cost[j] +
                (m->col_quad != nullptr ? m->col_quad[j] * val[j] : 0.0);
            m->sol_ray[j] = 0.0;
            continue;
        }
        m->sol_col[j] = red->sol_col[k];
        m->sol_redcost[j] = red->sol_redcost[k];
        m->sol_ray[j] = red->sol_ray[k];
        k++;
    }
    if (nr > 0) {
        memcpy(m->sol_row, red->sol_row, (size_t)nr * sizeof *m->sol_row);
        memcpy(m->sol_dual, red->sol_dual, (size_t)nr * sizeof *m->sol_dual);
        memcpy(m->sol_farkas, red->sol_farkas,
               (size_t)nr * sizeof *m->sol_farkas);
    }
    for (int64_t i = 0; i < nr; i++)
        m->sol_row_status[i] = JAOS_BASIS_BASIC;
    if (members > 0 && red->sol_cone != nullptr)
        memcpy(m->sol_cone, red->sol_cone,
               (size_t)members * sizeof *m->sol_cone);
    if (jm_model_no_duals(red))
        cm_void_duals(m);
    m->objective = red->objective;
    if (m->solve_status != JAOS_SOLVE_OPTIMAL && m->err[0] == '\0' &&
        jaos_model_error(red)[0] != '\0')
        jm_set_err(m, "%s", jaos_model_error(red));
    jaos_model_free(red);
    return JAOS_OK;
}

static int64_t cm_loose_rows(const jaos_model *m, uint8_t *loose)
{
    int64_t count = 0;
    for (int64_t i = 0; i < m->num_row; i++) {
        loose[i] = 0;
        if ((m->rq_start != nullptr && m->rq_start[i + 1] > m->rq_start[i]) ||
            (m->row_ind_col != nullptr && m->row_ind_col[i] >= 0))
            continue;
        double lo = 0.0, loc = 0.0, hi = 0.0, hic = 0.0, size = 0.0;
        bool lo_fin = true, hi_fin = true;
        for (int64_t p = m->ar_start[i]; p < m->ar_start[i + 1]; p++) {
            const int64_t j = m->ar_index[p];
            const double a = m->ar_value[p];
            if (a == 0.0)
                continue;
            if (m->col_semi != nullptr && m->col_semi[j]) {
                lo_fin = hi_fin = false;
                break;
            }
            const double down = a > 0.0 ? m->col_lower[j] : m->col_upper[j];
            const double up = a > 0.0 ? m->col_upper[j] : m->col_lower[j];
            if (isfinite(down)) {
                cm_add_product(&lo, &loc, a, down);
                size += fabs(a * down);
            } else {
                lo_fin = false;
            }
            if (isfinite(up)) {
                cm_add_product(&hi, &hic, a, up);
                size += fabs(a * up);
            } else {
                hi_fin = false;
            }
        }
        const double margin = CONIC_LOOSE_MARGIN * (1.0 + size);
        const double rl = m->row_lower[i], ru = m->row_upper[i];
        const bool lo_holds = !isfinite(rl) || (lo_fin && lo + loc >= rl + margin);
        const bool hi_holds = !isfinite(ru) || (hi_fin && hi + hic <= ru - margin);
        if (lo_holds && hi_holds) {
            loose[i] = 1;
            count++;
        }
    }
    return count;
}

static jaos_status cm_without_rows(jaos_model *m, const uint8_t *loose,
                                   int64_t count, int64_t work0,
                                   int64_t iters0)
{
    const int64_t n = m->num_col, nr = m->num_row;
    const int64_t members = m->num_cone > 0 ? m->cone_start[m->num_cone] : 0;
    const double started = jm_monotonic_seconds();
    jaos_model *red = nullptr;
    int64_t *gone = jm_alloc_array(count, sizeof *gone);
    jaos_status st = jaos_model_copy(m, &red);
    if (st != JAOS_OK || gone == nullptr) {
        free(gone);
        jaos_model_free(red);
        return st == JAOS_OK ? JAOS_ERR_OUT_OF_MEMORY : st;
    }
    for (int64_t i = 0, at = 0; i < nr; i++)
        if (loose[i])
            gone[at++] = i;
    st = jaos_delete_rows(red, count, gone);
    free(gone);
    if (st == JAOS_OK && m->cfg.work_limit > 0) {
        const int64_t left = m->cfg.work_limit - work0;
        red->cfg.work_limit = left > 0 ? left : 1;
    }
    if (st == JAOS_OK) {
        jm_log(m, JAOS_LOG_SUMMARY, "conic: %lld rows hold at every point of "
               "their columns' boxes; the walk solves the model without them "
               "and their duals are 0", (long long)count);
        st = jaos_solve(red);
    }
    if (st == JAOS_OK)
        st = jm_model_ensure_solution_arrays(m);
    if (st == JAOS_OK && members > 0 && m->sol_cone == nullptr &&
        (m->sol_cone = jm_calloc_array(members, sizeof *m->sol_cone)) ==
            nullptr)
        st = JAOS_ERR_OUT_OF_MEMORY;
    if (st != JAOS_OK) {
        if (red != nullptr && jaos_model_error(red)[0] != '\0')
            jm_set_err(m, "%s", jaos_model_error(red));
        jaos_model_free(red);
        return st;
    }
    m->solve_status = jaos_status_of(red);
    m->solve_iters = iters0 + jaos_iterations(red);
    m->solve_barrier_iters = m->solve_iters;
    m->solve_work = work0 + jaos_work_units(red) + m->num_nz;
    m->solve_time = jm_monotonic_seconds() - started;
    m->sol_basis_ok = false;
    m->conic_rough = red->conic_rough;
    m->farkas_ok = red->farkas_ok;
    m->ray_ok = red->ray_ok;
    m->cone_ok = red->cone_ok;
    for (int64_t j = 0; j < n; j++) {
        m->sol_col_status[j] = JAOS_BASIS_BASIC;
        m->sol_col[j] = red->sol_col[j];
        m->sol_redcost[j] = red->sol_redcost[j];
        m->sol_ray[j] = red->sol_ray[j];
    }
    for (int64_t i = 0, k = 0; i < nr; i++) {
        m->sol_row_status[i] = JAOS_BASIS_BASIC;
        if (!loose[i]) {
            m->sol_row[i] = red->sol_row[k];
            m->sol_dual[i] = red->sol_dual[k];
            m->sol_farkas[i] = red->sol_farkas[k];
            k++;
            continue;
        }
        double act = 0.0, comp = 0.0;
        for (int64_t p = m->ar_start[i]; p < m->ar_start[i + 1]; p++)
            cm_add_product(&act, &comp, m->ar_value[p],
                           m->sol_col[m->ar_index[p]]);
        m->sol_row[i] = act + comp == 0.0 ? 0.0 : act + comp;
        m->sol_dual[i] = 0.0;
        m->sol_farkas[i] = 0.0;
    }
    if (members > 0 && red->sol_cone != nullptr)
        memcpy(m->sol_cone, red->sol_cone,
               (size_t)members * sizeof *m->sol_cone);
    if (jm_model_no_duals(red))
        cm_void_duals(m);
    m->objective = red->objective;
    if (m->solve_status != JAOS_SOLVE_OPTIMAL && m->err[0] == '\0' &&
        jaos_model_error(red)[0] != '\0')
        jm_set_err(m, "%s", jaos_model_error(red));
    jaos_model_free(red);
    return JAOS_OK;
}

static jaos_status cm_without_cones(jaos_model *m, const uint8_t *drop,
                                    const uint8_t *flag, int64_t work0,
                                    int64_t iters0)
{
    const int64_t n = m->num_col, nr = m->num_row;
    const int64_t nk = m->num_cone, members = m->cone_start[nk];
    const double started = jm_monotonic_seconds();
    jaos_model *red = nullptr;
    int64_t *all = jm_alloc_array(nk, sizeof *all);
    jaos_status st = jaos_model_copy(m, &red);
    if (st != JAOS_OK || all == nullptr) {
        free(all);
        jaos_model_free(red);
        return st == JAOS_OK ? JAOS_ERR_OUT_OF_MEMORY : st;
    }
    for (int64_t k = 0; k < nk; k++)
        all[k] = k;
    st = jaos_delete_cones(red, nk, all);
    free(all);
    for (int64_t j = 0; j < n && st == JAOS_OK; j++) {
        if (flag[j] & CM_ZERO)
            st = jaos_set_col_bounds(red, j, 0.0, 0.0);
        else if (flag[j] & CM_FREE) {
            const double v = isfinite(m->col_lower[j]) ? m->col_lower[j] : 0.0;
            st = jaos_set_col_bounds(red, j, v, v);
        }
    }
    if (st == JAOS_OK && m->cfg.work_limit > 0) {
        const int64_t left = m->cfg.work_limit - work0;
        red->cfg.work_limit = left > 0 ? left : 1;
    }
    if (st == JAOS_OK) {
        jm_log(m, JAOS_LOG_SUMMARY, "conic: every cone is left out and no row "
               "is quadratic, so the model goes to the algorithm it would "
               "have taken without them");
        st = jaos_solve(red);
    }
    if (st != JAOS_OK) {
        jm_set_err(m, "%s", jaos_model_error(red));
        jaos_model_free(red);
        return st;
    }
    st = jm_model_ensure_solution_arrays(m);
    if (st == JAOS_OK && members > 0 && m->sol_cone == nullptr &&
        (m->sol_cone = jm_calloc_array(members, sizeof *m->sol_cone)) ==
            nullptr)
        st = JAOS_ERR_OUT_OF_MEMORY;
    if (st != JAOS_OK) {
        jaos_model_free(red);
        return st;
    }
    m->solve_status = jaos_status_of(red);
    m->solve_iters = iters0 + jaos_iterations(red);
    m->solve_barrier_iters = m->solve_iters;
    m->solve_work = work0 + jaos_work_units(red);
    m->solve_time = jm_monotonic_seconds() - started;
    m->sol_basis_ok = false;
    m->conic_rough = false;
    m->farkas_ok = false;
    m->ray_ok = false;
    m->cone_ok = false;
    for (int64_t t = 0; t < members; t++)
        m->sol_cone[t] = 0.0;
    if (n > 0) {
        memcpy(m->sol_col, red->sol_col, (size_t)n * sizeof *m->sol_col);
        memcpy(m->sol_redcost, red->sol_redcost,
               (size_t)n * sizeof *m->sol_redcost);
        memcpy(m->sol_ray, red->sol_ray, (size_t)n * sizeof *m->sol_ray);
    }
    if (nr > 0) {
        memcpy(m->sol_row, red->sol_row, (size_t)nr * sizeof *m->sol_row);
        memcpy(m->sol_dual, red->sol_dual, (size_t)nr * sizeof *m->sol_dual);
        memcpy(m->sol_farkas, red->sol_farkas,
               (size_t)nr * sizeof *m->sol_farkas);
    }
    for (int64_t j = 0; j < n; j++)
        m->sol_col_status[j] = JAOS_BASIS_BASIC;
    for (int64_t i = 0; i < nr; i++)
        m->sol_row_status[i] = JAOS_BASIS_BASIC;
    m->objective = red->objective;
    if (m->solve_status == JAOS_SOLVE_OPTIMAL) {
        const double sigma = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
        st = cm_dead_duals(m, drop, flag, sigma);
        m->cone_ok = st == JAOS_OK;
        if (st == JAOS_OK && jm_model_no_duals(red))
            cm_void_duals(m);
        if (st == JAOS_OK) {
            for (int64_t i = 0; i < nr; i++) {
                double act = 0.0, comp = 0.0;
                for (int64_t p = m->ar_start[i]; p < m->ar_start[i + 1]; p++)
                    cm_add_product(&act, &comp, m->ar_value[p],
                                   m->sol_col[m->ar_index[p]]);
                const double a = act + comp;
                m->sol_row[i] = a == 0.0 ? 0.0 : a;
            }
            jm_model_publish_objective(m);
        }
    } else if (m->solve_status == JAOS_SOLVE_INFEASIBLE && red->farkas_ok) {
        st = cm_dead_certificate(m, drop, flag);
        m->farkas_ok = st == JAOS_OK;
        m->cone_ok = m->farkas_ok;
    } else if (m->solve_status == JAOS_SOLVE_UNBOUNDED && red->ray_ok) {
        for (int64_t j = 0; j < n; j++)
            if (flag[j] & CM_ZERO)
                m->sol_ray[j] = 0.0;
        cm_idle_heads(m, drop, m->sol_ray, true);
        jaos_ray_report rr;
        m->ray_ok = jaos_check_ray(m, m->sol_ray, jm_primal_tolerance(m),
                                   &rr) == JAOS_OK && rr.certified;
    }
    if (m->solve_status != JAOS_SOLVE_OPTIMAL && m->err[0] == '\0' &&
        jaos_model_error(red)[0] != '\0')
        jm_set_err(m, "%s", jaos_model_error(red));
    jaos_model_free(red);
    return st;
}

constexpr int64_t CONIC_FLAT_ROWS = 8;
constexpr int64_t CONIC_FLAT_CONES = 8;

static void cm_quiet(const jaos_model *m, jaos_model *c, const jm_work *work)
{
    c->cfg.log_cb = nullptr;
    c->cfg.progress_cb = nullptr;
    c->cfg.incumbent_cb = nullptr;
    c->cfg.no_flat_rows = true;
    if (m->cfg.work_limit > 0) {
        const int64_t left = m->cfg.work_limit - work->units;
        c->cfg.work_limit = left > 0 ? left : 1;
    }
}

static jaos_status cm_flat_probe(const jaos_model *m, int64_t i, jm_work *work,
                                 jaos_model **out)
{
    const int64_t n = m->num_col;
    const int64_t qn = m->rq_start[i + 1] - m->rq_start[i];
    jaos_model *p = nullptr;
    int64_t *qr = jm_alloc_array(qn, sizeof *qr);
    int64_t *qc = jm_alloc_array(qn, sizeof *qc);
    double *qv = jm_alloc_array(qn, sizeof *qv);
    jaos_status st = jaos_model_copy(m, &p);
    if (st == JAOS_OK && (qr == nullptr || qc == nullptr || qv == nullptr))
        st = JAOS_ERR_OUT_OF_MEMORY;
    for (int64_t j = 0; st == JAOS_OK && j < n; j++) {
        st = jaos_set_col_cost(p, j, 0.0);
        if (st == JAOS_OK && m->col_quad != nullptr && m->col_quad[j] != 0.0)
            st = jaos_set_col_quadratic(p, j, 0.0);
    }
    if (st == JAOS_OK && m->q_nz > 0)
        st = jaos_set_quadratic(p, 0, qr, qc, qv);
    for (int64_t t = m->ar_start[i]; st == JAOS_OK && t < m->ar_start[i + 1];
         t++)
        st = jaos_set_col_cost(p, m->ar_index[t], m->ar_value[t]);
    int64_t off = 0;
    for (int64_t t = m->rq_start[i]; st == JAOS_OK && t < m->rq_start[i + 1];
         t++) {
        if (m->rq_i[t] == m->rq_j[t]) {
            st = jaos_set_col_quadratic(p, m->rq_i[t], m->rq_v[t]);
        } else {
            qr[off] = m->rq_i[t];
            qc[off] = m->rq_j[t];
            qv[off++] = m->rq_v[t];
        }
    }
    if (st == JAOS_OK && off > 0)
        st = jaos_set_quadratic(p, off, qr, qc, qv);
    if (st == JAOS_OK)
        st = jaos_set_objective_offset(p, 0.0);
    if (st == JAOS_OK)
        st = jaos_set_objective_sense(p, isfinite(m->row_upper[i])
                                             ? JAOS_MINIMIZE : JAOS_MAXIMIZE);
    if (st == JAOS_OK)
        st = jaos_set_row_quadratic(p, i, 0, qr, qc, qv);
    if (st == JAOS_OK)
        st = jaos_set_row_bounds(p, i, -INFINITY, INFINITY);
    if (st == JAOS_OK) {
        cm_quiet(m, p, work);
        st = jaos_solve(p);
        jm_work_add(work, jaos_work_units(p));
    }
    free(qr);
    free(qc);
    free(qv);
    if (st != JAOS_OK) {
        jaos_model_free(p);
        p = nullptr;
    }
    *out = p;
    return st;
}

static jaos_status cm_flat_hold(const jaos_model *m, jaos_model *red, int64_t i,
                                const double *xs)
{
    const int64_t n = m->num_col;
    const int64_t b = m->rq_start[i], e = m->rq_start[i + 1];
    int64_t *idx = jm_alloc_array(n > 0 ? n : 1, sizeof *idx);
    double *val = jm_alloc_array(n > 0 ? n : 1, sizeof *val);
    uint8_t *seen = jm_calloc_array(n > 0 ? n : 1, sizeof *seen);
    jaos_status st = idx == nullptr || val == nullptr || seen == nullptr
                         ? JAOS_ERR_OUT_OF_MEMORY : JAOS_OK;
    for (int64_t t = b; st == JAOS_OK && t < e; t++)
        for (int side = 0; st == JAOS_OK && side < 2; side++) {
            const int64_t r = side == 0 ? m->rq_i[t] : m->rq_j[t];
            if (seen[r])
                continue;
            seen[r] = 1;
            int64_t k = 0;
            double rhs = 0.0;
            bool cross = false;
            for (int64_t c = 0; c < n; c++) {
                double v = 0.0;
                for (int64_t u = b; u < e; u++)
                    if ((m->rq_i[u] == r && m->rq_j[u] == c) ||
                        (m->rq_i[u] == c && m->rq_j[u] == r))
                        v += m->rq_v[u];
                if (v == 0.0)
                    continue;
                cross = cross || c != r;
                idx[k] = c;
                val[k++] = v;
                rhs += v * xs[c];
            }
            if (k == 0)
                continue;
            if (cross) {
                const int64_t start[2] = {0, k};
                st = jaos_add_rows(red, 1, &rhs, &rhs, k, start, idx, val);
            } else {
                double v = xs[r];
                if (v < m->col_lower[r])
                    v = m->col_lower[r];
                if (v > m->col_upper[r])
                    v = m->col_upper[r];
                st = jaos_set_col_bounds(red, r, v, v);
            }
        }
    double lin = 0.0;
    const bool has_lin = m->ar_start[i + 1] > m->ar_start[i];
    for (int64_t t = m->ar_start[i]; t < m->ar_start[i + 1]; t++)
        lin += m->ar_value[t] * xs[m->ar_index[t]];
    if (st == JAOS_OK)
        st = jaos_set_row_quadratic(red, i, 0, idx, idx, val);
    if (st == JAOS_OK) {
        const bool upper = isfinite(m->row_upper[i]);
        st = jaos_set_row_bounds(red, i,
                                 has_lin && !upper ? lin : -INFINITY,
                                 has_lin && upper ? lin : INFINITY);
    }
    free(idx);
    free(val);
    free(seen);
    return st;
}

static double cm_cone_margin(const jaos_model *m, int64_t k, const double *x,
                             double *size)
{
    constexpr double RT = 0.70710678118654752440;
    const int64_t b = m->cone_start[k], e = m->cone_start[k + 1];
    double head = x[m->cone_col[b]], rest = 0.0;
    int64_t from = b + 1;
    *size = fabs(head);
    if (m->cone_type[k] == JAOS_CONE_ROTATED) {
        const double h2 = x[m->cone_col[b + 1]];
        const double u = (head - h2) * RT;
        head = (head + h2) * RT;
        rest = u * u;
        from = b + 2;
        if (fabs(h2) > *size)
            *size = fabs(h2);
    }
    for (int64_t t = from; t < e; t++) {
        const double v = x[m->cone_col[t]];
        rest += v * v;
        if (fabs(v) > *size)
            *size = fabs(v);
    }
    return head - sqrt(rest);
}

static jaos_status cm_probe_base(const jaos_model *base, jaos_model **out)
{
    const int64_t n = base->num_col;
    const double one = 1.0, zero = 0.0, ninf = -INFINITY;
    const int64_t zi = 0;
    jaos_model *p = nullptr;
    jaos_status st = jaos_model_copy(base, &p);
    for (int64_t j = 0; st == JAOS_OK && j < n; j++) {
        st = jaos_set_col_cost(p, j, 0.0);
        if (st == JAOS_OK && base->col_quad != nullptr &&
            base->col_quad[j] != 0.0)
            st = jaos_set_col_quadratic(p, j, 0.0);
    }
    if (st == JAOS_OK && base->q_nz > 0)
        st = jaos_set_quadratic(p, 0, &zi, &zi, &zero);
    if (st == JAOS_OK)
        st = jaos_set_objective_offset(p, 0.0);
    if (st == JAOS_OK)
        st = jaos_set_objective_sense(p, JAOS_MAXIMIZE);
    if (st == JAOS_OK)
        st = jaos_add_cols(p, 1, &one, &ninf, &one, 0, nullptr, nullptr,
                           nullptr);
    if (st != JAOS_OK) {
        jaos_model_free(p);
        p = nullptr;
    }
    *out = p;
    return st;
}

static jaos_status cm_probe_shift_cone(jaos_model *p, int64_t k, int64_t tc)
{
    const int64_t b = p->cone_start[k], e = p->cone_start[k + 1];
    const jaos_cone_type type = (jaos_cone_type)p->cone_type[k];
    const int64_t heads = type == JAOS_CONE_ROTATED ? 2 : 1;
    const double zero = 0.0, ninf = -INFINITY, inf = INFINITY;
    int64_t *cols = jm_alloc_array(e - b, sizeof *cols);
    if (cols == nullptr)
        return JAOS_ERR_OUT_OF_MEMORY;
    memcpy(cols, p->cone_col + b, (size_t)(e - b) * sizeof *cols);
    jaos_status st = JAOS_OK;
    for (int64_t q = 0; st == JAOS_OK && q < heads; q++) {
        const int64_t h = jaos_num_col(p);
        const int64_t rs[2] = {0, 3}, ri[3] = {h, cols[q], tc};
        const double rv[3] = {1.0, -1.0, 1.0};
        st = jaos_add_cols(p, 1, &zero, &ninf, &inf, 0, nullptr, nullptr,
                           nullptr);
        if (st == JAOS_OK)
            st = jaos_add_rows(p, 1, &zero, &zero, 3, rs, ri, rv);
        cols[q] = h;
    }
    if (st == JAOS_OK)
        st = jaos_add_cone(p, type, e - b, cols);
    free(cols);
    return st;
}

static jaos_status cm_probe_solve(const jaos_model *m, jaos_model **p,
                                  jaos_status st, jm_work *work)
{
    if (st == JAOS_OK) {
        cm_quiet(m, *p, work);
        st = jaos_solve(*p);
        jm_work_add(work, jaos_work_units(*p));
    }
    if (st != JAOS_OK) {
        jaos_model_free(*p);
        *p = nullptr;
    }
    return st;
}

static jaos_status cm_flat_cone_probe(const jaos_model *m, int64_t k,
                                      jm_work *work, jaos_model **out)
{
    jaos_status st = cm_probe_base(m, out);
    if (st == JAOS_OK)
        st = cm_probe_shift_cone(*out, k, m->num_col);
    if (st == JAOS_OK)
        st = jaos_delete_cones(*out, 1, &k);
    return cm_probe_solve(m, out, st, work);
}

static jaos_status cm_flat_cone_hold(const jaos_model *m, jaos_model *red,
                                     int64_t k, const double *xs, double t,
                                     double ptol, double dtol, bool *held)
{
    const int64_t b = m->cone_start[k], e = m->cone_start[k + 1];
    const bool rot = m->cone_type[k] == JAOS_CONE_ROTATED;
    const int64_t heads = rot ? 2 : 1;
    double size = 0.0;
    *held = false;
    for (int64_t q = b; q < e; q++)
        if (fabs(xs[m->cone_col[q]]) > size)
            size = fabs(xs[m->cone_col[q]]);
    jaos_status st = JAOS_OK;
    if (size <= ptol) {
        for (int64_t q = b; q < e; q++) {
            const int64_t c = m->cone_col[q];
            if (fabs(t) > ptol || red->col_lower[c] > 0.0 ||
                red->col_upper[c] < 0.0)
                return JAOS_OK;
        }
        for (int64_t q = b; st == JAOS_OK && q < e; q++)
            st = jaos_set_col_bounds(red, m->cone_col[q], 0.0, 0.0);
        *held = st == JAOS_OK;
        return st;
    }
    if (fabs(t) > dtol)
        return JAOS_OK;
    int64_t r = m->cone_col[b], o = -1;
    if (rot) {
        o = m->cone_col[b + 1];
        if (xs[o] > xs[r]) {
            o = r;
            r = m->cone_col[b + 1];
        }
    }
    if (xs[r] <= 0.0 || red->col_upper[r] < 0.0)
        return JAOS_OK;
    double norm = 0.0;
    for (int64_t q = b + heads; q < e; q++) {
        const double d = xs[m->cone_col[q]] / xs[r];
        norm += d * d;
    }
    if (!rot && norm == 0.0)
        return JAOS_OK;
    const double scale = rot ? 1.0 : 1.0 / sqrt(norm);
    const int64_t start[2] = {0, 2};
    for (int64_t q = b + heads; st == JAOS_OK && q <= e; q++) {
        if (q == e && !rot)
            break;
        const int64_t c = q < e ? m->cone_col[q] : o;
        const double d = q < e ? xs[c] / xs[r] * scale : 0.5 * norm;
        const int64_t idx[2] = {c, r};
        const double val[2] = {1.0, -d};
        const double z = 0.0;
        st = jaos_add_rows(red, 1, &z, &z, 2, start, idx, val);
    }
    if (st == JAOS_OK && red->col_lower[r] < 0.0)
        st = jaos_set_col_bounds(red, r, 0.0, red->col_upper[r]);
    *held = st == JAOS_OK;
    return st;
}

static jaos_status cm_flat_rows(jaos_model *m, jm_work *work, bool *refused)
{
    const int64_t n = m->num_col, nr = m->num_row, nk = m->num_cone;
    const int64_t members = nk > 0 ? m->cone_start[nk] : 0;
    const double ptol = jm_primal_tolerance(m), dtol = jm_dual_tolerance(m);
    jaos_model *red = nullptr;
    int64_t probes = 0, flat = 0, cprobes = 0, ngone = 0;
    int64_t *gone = jm_alloc_array(nk > 0 ? nk : 1, sizeof *gone);
    jaos_check_report ck = {};
    jaos_status st = gone == nullptr ? JAOS_ERR_OUT_OF_MEMORY
                                     : jaos_model_copy(m, &red);
    const bool ref = st == JAOS_OK && nk > 0 &&
                     jaos_check_solution(m, m->sol_col, nullptr, ptol, &ck) ==
                         JAOS_OK &&
                     ck.primal_feasible;
    const double fref = ck.primal_objective;
    for (int64_t i = 0; st == JAOS_OK && m->rq_start != nullptr && i < nr &&
                        probes < CONIC_FLAT_ROWS;
         i++) {
        if (m->rq_start[i + 1] == m->rq_start[i] ||
            isfinite(m->row_lower[i]) == isfinite(m->row_upper[i]))
            continue;
        const double side = isfinite(m->row_upper[i]) ? m->row_upper[i]
                                                      : m->row_lower[i];
        if (fabs(m->sol_row[i] - side) > ptol * (1.0 + fabs(side)))
            continue;
        probes++;
        jaos_model *p = nullptr;
        st = cm_flat_probe(m, i, work, &p);
        if (st != JAOS_OK)
            break;
        if (jaos_status_of(p) == JAOS_SOLVE_OPTIMAL &&
            fabs(p->objective - side) <= dtol * (1.0 + fabs(side))) {
            st = cm_flat_hold(m, red, i, p->sol_col);
            flat++;
        }
        jaos_model_free(p);
    }
    bool held = false;
    for (int round = 0; st == JAOS_OK && !held && round < 2; round++) {
        for (int64_t k = 0; st == JAOS_OK && round == 1 && ref && k < nk &&
                            cprobes < CONIC_FLAT_CONES; k++) {
            double size = 0.0;
            if (cm_cone_margin(m, k, m->sol_col, &size) > ptol * (1.0 + size))
                continue;
            cprobes++;
            jaos_model *p = nullptr;
            st = cm_flat_cone_probe(m, k, work, &p);
            if (st != JAOS_OK)
                break;
            bool hold = false;
            const bool optimal = jaos_status_of(p) == JAOS_SOLVE_OPTIMAL;
            if (optimal)
                st = cm_flat_cone_hold(m, red, k, p->sol_col, p->objective,
                                       ptol, dtol, &hold);
            jm_log(m, JAOS_LOG_DETAIL, "conic: cone %lld can be tightened by "
                   "%.3g over the rest of the model (%s)%s", (long long)k,
                   optimal ? p->objective : NAN,
                   jaos_solve_status_str(jaos_status_of(p)),
                   hold ? "; held" : "");
            if (hold)
                gone[ngone++] = k;
            jaos_model_free(p);
        }
        if (st == JAOS_OK && round == 1 && ngone > 0)
            st = jaos_delete_cones(red, ngone, gone);
        if (st != JAOS_OK || (round == 0 ? flat : ngone) == 0)
            continue;
        cm_quiet(m, red, work);
        st = jaos_solve(red);
        jm_work_add(work, jaos_work_units(red));
        held = st == JAOS_OK && jaos_status_of(red) == JAOS_SOLVE_OPTIMAL &&
               jaos_check_solution(m, red->sol_col, nullptr, ptol, &ck) ==
                   JAOS_OK &&
               ck.primal_feasible;
        jm_log(m, JAOS_LOG_DETAIL, "conic: the model with %lld rows and "
               "%lld cones held ends %s at %.10g, the refused point's "
               "objective %.10g", (long long)flat, (long long)ngone,
               jaos_solve_status_str(jaos_status_of(red)),
               held ? ck.primal_objective : NAN, ref ? fref : NAN);
        held = held && (ngone == 0 || fabs(ck.primal_objective - fref) <=
                                          sqrt(CONIC_TOL_ROUGH) *
                                              (1.0 + fabs(fref)));
    }
    free(gone);
    if (held) {
        for (int64_t j = 0; j < n; j++) {
            m->sol_col[j] = red->sol_col[j];
            m->sol_redcost[j] = NAN;
        }
        for (int64_t i = 0; i < nr; i++) {
            double act = 0.0, comp = 0.0;
            for (int64_t p = m->ar_start[i]; p < m->ar_start[i + 1]; p++)
                cm_add_product(&act, &comp, m->ar_value[p],
                               m->sol_col[m->ar_index[p]]);
            for (int64_t p = m->rq_start != nullptr ? m->rq_start[i] : 0;
                 m->rq_start != nullptr && p < m->rq_start[i + 1]; p++) {
                const int64_t r = m->rq_i[p], c = m->rq_j[p];
                cm_add_product(&act, &comp, (r == c ? 0.5 : 1.0) * m->rq_v[p] *
                                                m->sol_col[r], m->sol_col[c]);
            }
            m->sol_row[i] = act + comp;
            m->sol_dual[i] = NAN;
        }
        for (int64_t t = 0; t < members; t++)
            m->sol_cone[t] = NAN;
        jm_log(m, JAOS_LOG_SUMMARY, "conic: %lld quadratic rows and %lld "
               "cones have no point strictly inside over the rest of the "
               "model; each row is held at its value and each cone on its "
               "ray or at its tip, and the model solved again. The optimum "
               "has no finite duals, and they are published as NaN",
               (long long)flat, (long long)ngone);
        *refused = false;
    }
    jaos_model_free(red);
    return st == JAOS_ERR_OUT_OF_MEMORY ? st : JAOS_OK;
}

static jaos_status conic_solve(jaos_model *m, int64_t work0, int64_t iters0)
{
    const int64_t n = m->num_col, nr = m->num_row;
    const double sigma = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    constexpr double RT = 0.70710678118654752440;
    jaos_status st = JAOS_OK;
    cm_rows zr = {0}, lr = {0}, sr = {0};
    cm_qc *qc = jm_calloc_array(nr > 0 ? nr : 1, sizeof *qc);
    int64_t *soc_dim = nullptr, nsoc = 0;
    int64_t *slot_lo = jm_alloc_array(nr + n > 0 ? nr + n : 1, sizeof *slot_lo);
    int64_t *slot_up = jm_alloc_array(nr + n > 0 ? nr + n : 1, sizeof *slot_up);
    int64_t *slot_eq = jm_alloc_array(nr + n > 0 ? nr + n : 1, sizeof *slot_eq);
    int64_t *qc_at = jm_alloc_array(nr > 0 ? nr : 1, sizeof *qc_at);
    int64_t *cone_at = jm_alloc_array(m->num_cone > 0 ? m->num_cone : 1,
                                      sizeof *cone_at);
    int64_t *ps = nullptr, *pi = nullptr, *as = nullptr, *ai = nullptr;
    double *pv = nullptr, *av = nullptr, *q = nullptr, *b = nullptr;
    double *x = nullptr, *s = nullptr, *z = nullptr, *feas = nullptr;
    uint8_t *dead = jm_calloc_array(m->num_cone > 0 ? m->num_cone : 1,
                                    sizeof *dead);
    uint8_t *flag = jm_calloc_array(n > 0 ? n : 1, sizeof *flag);
    uint8_t *spare = nullptr;
    jm_work work = {work0};
    const double started = jm_monotonic_seconds();
    if (qc == nullptr || slot_lo == nullptr || slot_up == nullptr ||
        slot_eq == nullptr || qc_at == nullptr || cone_at == nullptr ||
        dead == nullptr || flag == nullptr) {
        st = JAOS_ERR_OUT_OF_MEMORY;
        goto done;
    }
    st = jm_model_ensure_rowwise(m);
    if (st != JAOS_OK)
        goto done;
    const bool curved = jm_model_has_exponential(m);
    if (m->rq_nz > 0 && !curved) {
        bool split = false;
        st = cm_split_wide(m, work0, iters0, &split);
        if (st != JAOS_OK || split)
            goto done;
    }
    if (!m->cfg.node_solve && nr > 0 && !curved) {
        uint8_t *loose = jm_calloc_array(nr, sizeof *loose);
        if (loose == nullptr) {
            st = JAOS_ERR_OUT_OF_MEMORY;
            goto done;
        }
        const int64_t nloose = cm_loose_rows(m, loose);
        if (nloose > 0) {
            st = cm_without_rows(m, loose, nloose, work0, iters0);
            free(loose);
            goto done;
        }
        free(loose);
    }
    if ((m->num_cone > 0 || m->rq_nz > 0) && !curved) {
        double *val = jm_calloc_array(n > 0 ? n : 1, sizeof *val);
        if (val == nullptr) {
            st = JAOS_ERR_OUT_OF_MEMORY;
            goto done;
        }
        const int64_t alone = cm_alone(m, flag, val);
        if (alone > 0 && alone < n) {
            st = cm_without_alone(m, flag, val, alone, work0, iters0);
            free(val);
            goto done;
        }
        free(val);
        memset(flag, 0, (size_t)(n > 0 ? n : 1) * sizeof *flag);
    }
    const int64_t ndead = curved ? 0 : cm_drop_cones(m, dead, flag);
    if (ndead == m->num_cone && m->num_cone > 0 && m->rq_nz == 0) {
        st = cm_without_cones(m, dead, flag, work0, iters0);
        goto done;
    }
    if (ndead > 0) {
        int64_t idle = 0;
        for (int64_t k = 0; k < m->num_cone; k++)
            idle += dead[k] == CM_IDLE;
        jm_log(m, JAOS_LOG_SUMMARY, "conic: the walk leaves out %lld cones "
               "whose head an upper bound of 0 holds at 0, their columns "
               "fixed at 0, and %lld whose head is free above, costs "
               "nothing and appears nowhere else, set after the walk to the "
               "norm of the rest", (long long)(ndead - idle),
               (long long)idle);
    }
    for (int64_t t = 0; t < nr + n; t++)
        slot_lo[t] = slot_up[t] = slot_eq[t] = -1;
    for (int64_t i = 0; i < nr; i++) {
        qc_at[i] = -1;
        if (jm_row_quadratic_count(m, i) == 0)
            continue;
        const double lo = m->row_lower[i], hi = m->row_upper[i];
        if (isfinite(lo) && isfinite(hi)) {
            jm_set_err(m, "row %lld has a quadratic part and two finite "
                          "bounds, which is not a convex set; JAOS takes a "
                          "quadratic row with one side", (long long)i);
            st = JAOS_ERR_INVALID_INPUT;
            goto done;
        }
        if (!isfinite(lo) && !isfinite(hi))
            continue;
        qc[i].sgn = isfinite(hi) ? 1 : -1;
        qc[i].u = isfinite(hi) ? hi : -lo;
        if (spare == nullptr) {
            spare = jm_alloc_array(n > 0 ? n : 1, sizeof *spare);
            if (spare == nullptr) {
                st = JAOS_ERR_OUT_OF_MEMORY;
                goto done;
            }
            for (int64_t j = 0; j < n; j++)
                spare[j] = m->col_lower[j] == 0.0 && m->col_upper[j] == 0.0 &&
                           m->a_start[j + 1] == m->a_start[j];
            for (int64_t t = 0; m->num_cone > 0 &&
                                t < m->cone_start[m->num_cone]; t++)
                spare[m->cone_col[t]] = 0;
        }
        st = jm_row_quadratic_factor(m, i, qc[i].sgn, spare, &qc[i].k,
                                     &qc[i].r, &qc[i].cols, &qc[i].f);
        if (st == JAOS_ERR_INVALID_INPUT && m->err[0] == '\0')
            jm_set_err(m, "row %lld has a quadratic part that is not convex "
                          "on its %s side", (long long)i,
                       qc[i].sgn > 0 ? "upper" : "lower");
        if (st != JAOS_OK)
            goto done;
    }

    for (int64_t i = 0; i < nr && st == JAOS_OK; i++) {
        if (jm_row_quadratic_count(m, i) > 0)
            continue;
        const double lo = m->row_lower[i], hi = m->row_upper[i];
        if (isfinite(lo) && lo == hi) {
            slot_eq[i] = zr.nb;
            for (int64_t p = m->ar_start[i]; p < m->ar_start[i + 1]; p++)
                if (!cm_put(&zr, m->ar_index[p], m->ar_value[p]))
                    st = JAOS_ERR_OUT_OF_MEMORY;
            if (!cm_end(&zr, hi))
                st = JAOS_ERR_OUT_OF_MEMORY;
            continue;
        }
        if (isfinite(hi)) {
            slot_up[i] = lr.nb;
            for (int64_t p = m->ar_start[i]; p < m->ar_start[i + 1]; p++)
                if (!cm_put(&lr, m->ar_index[p], m->ar_value[p]))
                    st = JAOS_ERR_OUT_OF_MEMORY;
            if (!cm_end(&lr, hi))
                st = JAOS_ERR_OUT_OF_MEMORY;
        }
        if (isfinite(lo)) {
            slot_lo[i] = lr.nb;
            for (int64_t p = m->ar_start[i]; p < m->ar_start[i + 1]; p++)
                if (!cm_put(&lr, m->ar_index[p], -m->ar_value[p]))
                    st = JAOS_ERR_OUT_OF_MEMORY;
            if (!cm_end(&lr, -lo))
                st = JAOS_ERR_OUT_OF_MEMORY;
        }
    }
    for (int64_t j = 0; j < n && st == JAOS_OK; j++) {
        double lo = m->col_lower[j], hi = m->col_upper[j];
        if (flag[j] & CM_ZERO)
            lo = hi = 0.0;
        else if (flag[j] & CM_FREE)
            lo = hi = isfinite(lo) ? lo : 0.0;
        if (isfinite(lo) && lo == hi) {
            slot_eq[nr + j] = zr.nb;
            if (!cm_put(&zr, j, 1.0) || !cm_end(&zr, lo))
                st = JAOS_ERR_OUT_OF_MEMORY;
            continue;
        }
        if (isfinite(hi)) {
            slot_up[nr + j] = lr.nb;
            if (!cm_put(&lr, j, 1.0) || !cm_end(&lr, hi))
                st = JAOS_ERR_OUT_OF_MEMORY;
        }
        if (isfinite(lo)) {
            slot_lo[nr + j] = lr.nb;
            if (!cm_put(&lr, j, -1.0) || !cm_end(&lr, -lo))
                st = JAOS_ERR_OUT_OF_MEMORY;
        }
    }
    if (st != JAOS_OK)
        goto done;

    {
        int64_t count = m->num_cone;
        for (int64_t i = 0; i < nr; i++)
            count += qc[i].sgn != 0;
        soc_dim = jm_alloc_array(count > 0 ? count : 1, sizeof *soc_dim);
        if (soc_dim == nullptr) {
            st = JAOS_ERR_OUT_OF_MEMORY;
            goto done;
        }
    }
    for (int64_t k = 0; k < m->num_cone && st == JAOS_OK; k++) {
        const int64_t bb = m->cone_start[k], ee = m->cone_start[k + 1];
        cone_at[k] = -1;
        if (dead[k] || m->cone_type[k] == JAOS_CONE_EXPONENTIAL)
            continue;
        cone_at[k] = sr.nb;
        const bool rot = m->cone_type[k] == JAOS_CONE_ROTATED;
        if (rot) {
            const int64_t c0 = m->cone_col[bb], c1 = m->cone_col[bb + 1];
            if (!cm_put(&sr, c0, -RT) || !cm_put(&sr, c1, -RT) ||
                !cm_end(&sr, 0.0) ||
                !cm_put(&sr, c0, -RT) || !cm_put(&sr, c1, RT) ||
                !cm_end(&sr, 0.0))
                st = JAOS_ERR_OUT_OF_MEMORY;
        }
        for (int64_t t = rot ? bb + 2 : bb; t < ee && st == JAOS_OK; t++)
            if ((t == bb || !cm_at_zero(m, m->cone_col[t])) &&
                (!cm_put(&sr, m->cone_col[t], -1.0) || !cm_end(&sr, 0.0)))
                st = JAOS_ERR_OUT_OF_MEMORY;
        soc_dim[nsoc++] = sr.nb - cone_at[k];
    }
    for (int64_t i = 0; i < nr && st == JAOS_OK; i++) {
        if (qc[i].sgn == 0)
            continue;
        const double sg = qc[i].sgn, u = qc[i].u;
        qc_at[i] = sr.nb;
        for (int half = 0; half < 2 && st == JAOS_OK; half++) {
            for (int64_t p = m->ar_start[i]; p < m->ar_start[i + 1]; p++)
                if (!cm_put(&sr, m->ar_index[p], sg * m->ar_value[p] * RT))
                    st = JAOS_ERR_OUT_OF_MEMORY;
            if (!cm_end(&sr, (half == 0 ? u + 1.0 : u - 1.0) * RT))
                st = JAOS_ERR_OUT_OF_MEMORY;
        }
        for (int64_t t = 0; t < qc[i].r && st == JAOS_OK; t++) {
            for (int64_t c = 0; c < qc[i].k; c++) {
                const double f = qc[i].f[t * qc[i].k + c];
                if (f != 0.0 && !cm_put(&sr, qc[i].cols[c], -f))
                    st = JAOS_ERR_OUT_OF_MEMORY;
            }
            if (!cm_end(&sr, 0.0))
                st = JAOS_ERR_OUT_OF_MEMORY;
        }
        soc_dim[nsoc++] = qc[i].r + 2;
    }
    int64_t nexp = 0;
    for (int64_t k = 0; curved && k < m->num_cone && st == JAOS_OK; k++) {
        if (m->cone_type[k] != JAOS_CONE_EXPONENTIAL)
            continue;
        cone_at[k] = sr.nb;
        nexp++;
        for (int64_t t = m->cone_start[k]; t < m->cone_start[k + 1]; t++)
            if (!cm_put(&sr, m->cone_col[t], -1.0) || !cm_end(&sr, 0.0))
                st = JAOS_ERR_OUT_OF_MEMORY;
    }
    if (st != JAOS_OK)
        goto done;

    const int64_t mz = zr.nb, ml = lr.nb, msoc = sr.nb, mt = mz + ml + msoc;
    const int64_t nz = zr.n + lr.n + sr.n;
    {
        cm_trip *all = jm_alloc_array(nz > 0 ? nz : 1, sizeof *all);
        as = jm_calloc_array(n + 1, sizeof *as);
        ai = jm_alloc_array(nz > 0 ? nz : 1, sizeof *ai);
        av = jm_alloc_array(nz > 0 ? nz : 1, sizeof *av);
        b = jm_alloc_array(mt > 0 ? mt : 1, sizeof *b);
        if (all == nullptr || as == nullptr || ai == nullptr || av == nullptr ||
            b == nullptr) {
            free(all);
            st = JAOS_ERR_OUT_OF_MEMORY;
            goto done;
        }
        int64_t at = 0;
        for (int64_t t = 0; t < zr.n; t++)
            all[at++] = zr.t[t];
        for (int64_t t = 0; t < lr.n; t++) {
            all[at] = lr.t[t];
            all[at++].row += mz;
        }
        for (int64_t t = 0; t < sr.n; t++) {
            all[at] = sr.t[t];
            all[at++].row += mz + ml;
        }
        qsort(all, (size_t)nz, sizeof *all, cmp_trip);
        for (int64_t t = 0; t < nz; t++) {
            as[all[t].col + 1]++;
            ai[t] = all[t].row;
            av[t] = all[t].v;
        }
        for (int64_t j = 0; j < n; j++)
            as[j + 1] += as[j];
        free(all);
        for (int64_t t = 0; t < mz; t++)
            b[t] = zr.b[t];
        for (int64_t t = 0; t < ml; t++)
            b[mz + t] = lr.b[t];
        for (int64_t t = 0; t < msoc; t++)
            b[mz + ml + t] = sr.b[t];
    }
    {
        int64_t pn = 0;
        for (int64_t j = 0; j < n; j++) {
            pn += m->col_quad != nullptr && m->col_quad[j] != 0.0;
            if (m->q_start != nullptr)
                pn += m->q_start[j + 1] - m->q_start[j];
        }
        cm_trip *pt = jm_alloc_array(pn > 0 ? pn : 1, sizeof *pt);
        ps = jm_calloc_array(n + 1, sizeof *ps);
        pi = jm_alloc_array(pn > 0 ? pn : 1, sizeof *pi);
        pv = jm_alloc_array(pn > 0 ? pn : 1, sizeof *pv);
        q = jm_alloc_array(n > 0 ? n : 1, sizeof *q);
        if (pt == nullptr || ps == nullptr || pi == nullptr || pv == nullptr ||
            q == nullptr) {
            free(pt);
            st = JAOS_ERR_OUT_OF_MEMORY;
            goto done;
        }
        for (int64_t j = 0; j < n; j++)
            q[j] = sigma * m->col_cost[j];
        int64_t at = 0;
        for (int64_t j = 0; j < n; j++) {
            double vj = 0.0;
            const bool fj = cm_fixed_at(m, flag, j, &vj);
            if (m->col_quad != nullptr && m->col_quad[j] != 0.0 && !fj)
                pt[at++] = (cm_trip){j, j, sigma * m->col_quad[j]};
            if (m->q_start != nullptr)
                for (int64_t p = m->q_start[j]; p < m->q_start[j + 1]; p++) {
                    const int64_t i = m->q_index[p];
                    double vi = 0.0;
                    const bool fi = cm_fixed_at(m, flag, i, &vi);
                    if (fi && !fj)
                        q[j] += sigma * m->q_value[p] * vi;
                    else if (fj && !fi)
                        q[i] += sigma * m->q_value[p] * vj;
                    if (fi || fj)
                        continue;
                    pt[at++] = (cm_trip){i > j ? i : j, i > j ? j : i,
                                         sigma * m->q_value[p]};
                }
        }
        qsort(pt, (size_t)at, sizeof *pt, cmp_trip);
        for (int64_t t = 0; t < at; t++) {
            ps[pt[t].col + 1]++;
            pi[t] = pt[t].row;
            pv[t] = pt[t].v;
        }
        for (int64_t j = 0; j < n; j++)
            ps[j + 1] += ps[j];
        free(pt);
    }

    x = jm_calloc_array(n > 0 ? n : 1, sizeof *x);
    s = jm_calloc_array(mt > 0 ? mt : 1, sizeof *s);
    z = jm_calloc_array(mt > 0 ? mt : 1, sizeof *z);
    if (x == nullptr || s == nullptr || z == nullptr) {
        st = JAOS_ERR_OUT_OF_MEMORY;
        goto done;
    }
    const jm_cone_problem pb = {
        .n = n, .m = mt, .p_start = ps, .p_index = pi, .p_value = pv, .q = q,
        .a_start = as, .a_index = ai, .a_value = av, .b = b, .nzero = mz,
        .nnonneg = ml, .nsoc = nsoc, .soc_dim = soc_dim, .nexp = nexp};
    jm_cone_result res = {.x = x, .s = s, .z = z};
    jm_log(m, JAOS_LOG_SUMMARY,
           "conic interior point: %lld columns, %lld rows in %lld equalities, "
           "%lld inequalities, %lld second-order and %lld exponential cones",
           (long long)n, (long long)mt, (long long)mz, (long long)ml,
           (long long)nsoc, (long long)nexp);
    st = jm_cone_solve(&pb, m, &work, &res);
    if (st != JAOS_OK)
        goto done;
    const bool stalled = res.status == JAOS_SOLVE_NUMERICAL_ERROR;
    if (res.status == JAOS_SOLVE_UNBOUNDED || stalled) {
        double *q0 = jm_calloc_array(n > 0 ? n : 1, sizeof *q0);
        int64_t *p0 = jm_calloc_array(n + 1, sizeof *p0);
        double *fx = jm_calloc_array(n > 0 ? n : 1, sizeof *fx);
        double *fs = jm_calloc_array(mt > 0 ? mt : 1, sizeof *fs);
        double *fz = jm_calloc_array(mt > 0 ? mt : 1, sizeof *fz);
        if (q0 != nullptr && p0 != nullptr && fx != nullptr && fs != nullptr &&
            fz != nullptr) {
            jm_cone_problem fp = pb;
            fp.q = q0;
            fp.p_start = p0;
            jm_cone_result fr = {.x = fx, .s = fs, .z = fz};
            jm_log(m, JAOS_LOG_SUMMARY, "conic: %s; looking for a feasible "
                   "point first", stalled ? "the walk ends with no answer"
                                          : "an improving ray");
            st = jm_cone_solve(&fp, m, &work, &fr);
            res.iters += fr.iters;
            if (st == JAOS_OK && fr.status == JAOS_SOLVE_INFEASIBLE) {
                memcpy(x, fx, (size_t)(n > 0 ? n : 1) * sizeof *x);
                memcpy(s, fs, (size_t)(mt > 0 ? mt : 1) * sizeof *s);
                memcpy(z, fz, (size_t)(mt > 0 ? mt : 1) * sizeof *z);
                res.status = JAOS_SOLVE_INFEASIBLE;
                res.relaxed = fr.relaxed;
            } else if (st == JAOS_OK && fr.status != JAOS_SOLVE_OPTIMAL) {
                res.status = fr.status == JAOS_SOLVE_WORK_LIMIT ||
                             fr.status == JAOS_SOLVE_TIME_LIMIT
                                 ? fr.status : JAOS_SOLVE_NUMERICAL_ERROR;
            } else if (stalled) {
                res.status = JAOS_SOLVE_UNBOUNDED;
                for (int64_t j = 0; j < n; j++)
                    x[j] = 0.0;
                feas = fx;
                fx = nullptr;
            }
        } else {
            st = JAOS_ERR_OUT_OF_MEMORY;
        }
        free(q0); free(p0); free(fx); free(fs); free(fz);
        if (st != JAOS_OK)
            goto done;
    }

    st = jm_model_ensure_solution_arrays(m);
    if (st != JAOS_OK)
        goto done;
    if (m->num_cone > 0 && m->sol_cone == nullptr) {
        m->sol_cone = jm_calloc_array(m->cone_start[m->num_cone],
                                      sizeof *m->sol_cone);
        if (m->sol_cone == nullptr) {
            st = JAOS_ERR_OUT_OF_MEMORY;
            goto done;
        }
    }
    m->solve_status = res.status;
    m->solve_iters = iters0 + res.iters;
    m->solve_barrier_iters = iters0 + res.iters;
    m->solve_work = work.units;
    m->solve_time = jm_monotonic_seconds() - started;
    m->farkas_ok = false;
    m->ray_ok = false;
    m->cone_ok = false;
    m->conic_rough = false;
    m->sol_basis_ok = false;
    for (int64_t j = 0; j < n; j++) {
        m->sol_col[j] = 0.0;
        m->sol_redcost[j] = 0.0;
        m->sol_col_status[j] = JAOS_BASIS_BASIC;
        m->sol_ray[j] = 0.0;
    }
    for (int64_t i = 0; i < nr; i++) {
        m->sol_row[i] = 0.0;
        m->sol_dual[i] = 0.0;
        m->sol_row_status[i] = JAOS_BASIS_BASIC;
        m->sol_farkas[i] = 0.0;
    }
    for (int64_t t = 0; m->num_cone > 0 && t < m->cone_start[m->num_cone]; t++)
        m->sol_cone[t] = 0.0;
    m->objective = 0.0;

    const double *zz = z;
    const double *zl = zz + mz;
    const double *zs = zz + mz + ml;
    const double yscale = res.status == JAOS_SOLVE_OPTIMAL ? sigma : 1.0;
    if (res.status == JAOS_SOLVE_OPTIMAL || res.status == JAOS_SOLVE_INFEASIBLE) {
        for (int64_t i = 0; i < nr; i++) {
            double y = 0.0;
            if (slot_eq[i] >= 0)
                y -= zz[slot_eq[i]];
            if (slot_lo[i] >= 0)
                y += zl[slot_lo[i]];
            if (slot_up[i] >= 0)
                y -= zl[slot_up[i]];
            if (qc_at[i] >= 0) {
                const double lam = (zs[qc_at[i]] + zs[qc_at[i] + 1]) * RT;
                y = -qc[i].sgn * lam;
            }
            if (res.status == JAOS_SOLVE_OPTIMAL)
                m->sol_dual[i] = yscale * y == 0.0 ? 0.0 : yscale * y;
            else
                m->sol_farkas[i] = y == 0.0 ? 0.0 : y;
        }
        for (int64_t k = 0; k < m->num_cone; k++) {
            if (dead[k])
                continue;
            const int64_t bb = m->cone_start[k], ee = m->cone_start[k + 1];
            const double *zk = zs + cone_at[k];
            double *out = m->sol_cone + bb;
            if (m->cone_type[k] == JAOS_CONE_EXPONENTIAL) {
                for (int64_t t = 0; t < 3; t++)
                    out[t] = yscale * zk[t];
                continue;
            }
            const bool rot = m->cone_type[k] == JAOS_CONE_ROTATED;
            if (rot) {
                out[0] = yscale * (zk[0] + zk[1]) * RT;
                out[1] = yscale * (zk[0] - zk[1]) * RT;
            }
            for (int64_t t = rot ? 2 : 0, at = t; t < ee - bb; t++)
                if (t == 0 || !cm_at_zero(m, m->cone_col[bb + t]))
                    out[t] = yscale * zk[at++];
        }
        m->cone_ok = m->num_cone > 0;
    }
    if (res.status == JAOS_SOLVE_OPTIMAL) {
        double *g = nullptr, fv = 0.0;
        bool fixed = false;
        for (int64_t j = 0; j < n && !fixed; j++)
            fixed = cm_fixed_at(m, flag, j, &fv);
        if (fixed && (m->col_quad != nullptr || m->q_start != nullptr)) {
            g = jm_alloc_array(n > 0 ? n : 1, sizeof *g);
            if (g == nullptr) {
                st = JAOS_ERR_OUT_OF_MEMORY;
                goto done;
            }
            cm_obj_curve(m, x, g);
            jm_work_add(&work, (n + m->q_nz) * JM_WORK_NONZERO);
        }
        for (int64_t j = 0; j < n; j++) {
            m->sol_col[j] = x[j] == 0.0 ? 0.0 : x[j];
            double d = 0.0, v = 0.0;
            if (g != nullptr && cm_fixed_at(m, flag, j, &v))
                d += sigma * g[j];
            if (slot_eq[nr + j] >= 0)
                d -= zz[slot_eq[nr + j]];
            if (slot_lo[nr + j] >= 0)
                d += zl[slot_lo[nr + j]];
            if (slot_up[nr + j] >= 0)
                d -= zl[slot_up[nr + j]];
            m->sol_redcost[j] = sigma * d == 0.0 ? 0.0 : sigma * d;
        }
        free(g);
        if (ndead > 0) {
            st = cm_dead_duals(m, dead, flag, sigma);
            if (st != JAOS_OK)
                goto done;
        }
        for (int64_t i = 0; i < nr; i++) {
            double act = 0.0, comp = 0.0;
            for (int64_t p = m->ar_start[i]; p < m->ar_start[i + 1]; p++)
                jm_obj_add(&act, &comp, m->ar_value[p] * m->sol_col[m->ar_index[p]]);
            for (int64_t p = m->rq_start != nullptr ? m->rq_start[i] : 0;
                 m->rq_start != nullptr && p < m->rq_start[i + 1]; p++) {
                const double v = m->rq_v[p] * m->sol_col[m->rq_i[p]] *
                                 m->sol_col[m->rq_j[p]];
                jm_obj_add(&act, &comp, m->rq_i[p] == m->rq_j[p] ? 0.5 * v : v);
            }
            const double a = act + comp;
            m->sol_row[i] = a == 0.0 ? 0.0 : a;
        }
        double *walk = nullptr;
        if (!m->cfg.node_solve && !cm_point_save(m, &walk)) {
            st = JAOS_ERR_OUT_OF_MEMORY;
            goto done;
        }
        st = cm_newton_rounds(m, &work, false);
        if (st != JAOS_OK) {
            free(walk);
            goto done;
        }
        m->solve_work = work.units;
        jaos_check_report ck;
        bool refused = (res.relaxed || !m->cfg.node_solve) &&
                       (jaos_check_conic_solution(
                            m, m->sol_col, m->sol_dual,
                            m->num_cone > 0 ? m->sol_cone : nullptr,
                            jm_primal_tolerance(m), &ck) != JAOS_OK ||
                        !ck.primal_feasible || !ck.dual_feasible);
        if (refused && !m->cfg.node_solve)
            st = cm_fine_finish(m, &work, walk, &ck, &refused);
        free(walk);
        if (st != JAOS_OK)
            goto done;
        if (refused && !m->cfg.node_solve) {
            st = cm_settle(m, &work, &ck, &refused);
            if (st == JAOS_OK && refused && !curved)
                st = cm_sqp(m, &work, &ck, &refused, "the refused optimum");
            if (st == JAOS_OK && refused && !curved &&
                (m->rq_nz > 0 || m->num_cone > 0) &&
                !m->cfg.no_flat_rows && !jm_model_has_integer(m))
                st = cm_flat_rows(m, &work, &refused);
            if (st != JAOS_OK)
                goto done;
            m->solve_work = work.units;
        }
        if (refused) {
            if (m->cfg.node_solve) {
                m->conic_rough = true;
                jm_model_publish_objective(m);
            } else {
                m->solve_status = JAOS_SOLVE_NUMERICAL_ERROR;
                m->cone_ok = false;
                jm_set_err(m, "the conic interior point ended at a point "
                              "the checker does not pass as an optimum "
                              "(columns off by %.3g, rows by %.3g, %.3g of "
                              "their traffic, cones by %.3g, duals by %.3g)",
                           ck.max_col_violation, ck.max_row_violation,
                           ck.max_row_violation_relative,
                           ck.max_cone_violation,
                           ck.max_dual_violation_relative);
            }
        } else {
            jm_model_publish_objective(m);
        }
    } else if (res.status == JAOS_SOLVE_INFEASIBLE) {
        jaos_certificate_report cr;
        int64_t calls = 0;
        const int64_t members = m->num_cone > 0 ? m->cone_start[m->num_cone]
                                                : 0;
        if (ndead > 0) {
            st = cm_dead_certificate(m, dead, flag);
            if (st != JAOS_OK)
                goto done;
        }
        bool certified = jaos_check_conic_certificate(
                             m, m->sol_farkas,
                             m->num_cone > 0 ? m->sol_cone : nullptr,
                             jm_primal_tolerance(m), &cr) == JAOS_OK &&
                         cr.certified;
        if (!certified) {
            double big = 0.0;
            for (int64_t i = 0; i < nr; i++)
                if (fabs(m->sol_farkas[i]) > big)
                    big = fabs(m->sol_farkas[i]);
            for (int64_t t = 0; t < members; t++)
                if (fabs(m->sol_cone[t]) > big)
                    big = fabs(m->sol_cone[t]);
            double *keep = jm_alloc_array(nr + members > 0 ? nr + members : 1,
                                          sizeof *keep);
            if (keep == nullptr) {
                st = JAOS_ERR_OUT_OF_MEMORY;
                goto done;
            }
            if (nr > 0)
                memcpy(keep, m->sol_farkas, (size_t)nr * sizeof *keep);
            if (members > 0)
                memcpy(keep + nr, m->sol_cone, (size_t)members * sizeof *keep);
            for (int round = 0; round < 2 && !certified; round++) {
                if (round == 0) {
                    st = cm_cert_trim(m, big, jm_primal_tolerance(m));
                    if (st != JAOS_OK) {
                        free(keep);
                        goto done;
                    }
                } else {
                    if (nr > 0)
                        memcpy(m->sol_farkas, keep, (size_t)nr * sizeof *keep);
                    if (members > 0)
                        memcpy(m->sol_cone, keep + nr,
                               (size_t)members * sizeof *keep);
                    for (int64_t i = 0; i < nr; i++)
                        if (fabs(m->sol_farkas[i]) <= CONIC_RAY_ZERO * big)
                            m->sol_farkas[i] = 0.0;
                    if (members > 0)
                        cm_tidy_cones(m, m->sol_cone, CONIC_RAY_ZERO * big);
                }
                if (ndead > 0) {
                    st = cm_dead_certificate(m, dead, flag);
                    if (st != JAOS_OK) {
                        free(keep);
                        goto done;
                    }
                }
                certified = jaos_check_conic_certificate(
                                m, m->sol_farkas,
                                m->num_cone > 0 ? m->sol_cone : nullptr,
                                jm_primal_tolerance(m), &cr) == JAOS_OK &&
                            cr.certified;
                if (!certified && curved) {
                    st = cm_cert_close(m);
                    if (st != JAOS_OK) {
                        free(keep);
                        goto done;
                    }
                    certified = jaos_check_conic_certificate(
                                    m, m->sol_farkas, m->sol_cone,
                                    jm_primal_tolerance(m), &cr) == JAOS_OK &&
                                cr.certified;
                }
                if (!certified && !m->cfg.node_solve)
                    certified = cm_cert_search(m, jm_primal_tolerance(m),
                                               members, &cr, &calls);
            }
            free(keep);
            if (!certified && !m->cfg.no_cert_solve &&
                (!m->cfg.node_solve || m->rq_nz == 0 || res.relaxed)) {
                int64_t spent = 0;
                st = cm_cert_solve(m, jm_primal_tolerance(m), false, &spent,
                                   &cr, &certified);
                if (st == JAOS_OK && !certified && m->rq_nz > 0)
                    st = cm_cert_solve(m, jm_primal_tolerance(m), true,
                                       &spent, &cr, &certified);
                m->solve_work += spent;
                if (st != JAOS_OK)
                    goto done;
            }
        }
        m->solve_work += calls * (m->num_nz + m->num_col + m->num_row + 1);
        if (certified) {
            m->farkas_ok = true;
        } else if (res.relaxed) {
            m->cone_ok = false;
            m->solve_status = JAOS_SOLVE_NUMERICAL_ERROR;
            jm_set_err(m, "the conic interior point stalled next to an "
                          "infeasibility certificate that the certificate "
                          "checker does not confirm");
        } else if (m->rq_nz == 0) {
            m->cone_ok = false;
            m->solve_status = JAOS_SOLVE_NUMERICAL_ERROR;
            jm_set_err(m, "the conic interior point ended at an "
                          "infeasibility certificate that the certificate "
                          "checker does not confirm (columns reach %.3g, "
                          "rows need %.3g), and with no quadratic row the "
                          "checker's test is exact", cr.sup_columns,
                       cr.inf_rows);
        } else {
            m->cone_ok = false;
            jm_log(m, JAOS_LOG_SUMMARY, "conic: the certificate does not "
                   "pass the certificate checker (columns reach %.3g, rows "
                   "need %.3g); none is published", cr.sup_columns,
                   cr.inf_rows);
        }
    } else if (res.status == JAOS_SOLVE_UNBOUNDED) {
        double big = 0.0;
        for (int64_t j = 0; j < n; j++)
            if (fabs(x[j]) > big)
                big = fabs(x[j]);
        for (int64_t j = 0; j < n; j++)
            m->sol_ray[j] = fabs(x[j]) <= CONIC_RAY_ZERO * big ||
                                    (flag[j] & CM_ZERO) ? 0.0 : x[j];
        if (ndead > 0)
            cm_idle_heads(m, dead, m->sol_ray, true);
        jaos_ray_report rr;
        m->ray_ok = jaos_check_ray(m, m->sol_ray, jm_primal_tolerance(m),
                                   &rr) == JAOS_OK && rr.certified;
        if (!m->ray_ok && !curved) {
            st = ray_polish(m, qc, m->sol_ray, &work);
            if (st != JAOS_OK)
                goto done;
            big = 0.0;
            for (int64_t j = 0; j < n; j++)
                if (fabs(m->sol_ray[j]) > big)
                    big = fabs(m->sol_ray[j]);
            for (int64_t j = 0; j < n; j++)
                if (fabs(m->sol_ray[j]) <= CONIC_RAY_ZERO * big ||
                    (flag[j] & CM_ZERO))
                    m->sol_ray[j] = 0.0;
            if (ndead > 0)
                cm_idle_heads(m, dead, m->sol_ray, true);
            m->ray_ok = jaos_check_ray(m, m->sol_ray, jm_primal_tolerance(m),
                                       &rr) == JAOS_OK && rr.certified;
            m->solve_work = work.units;
        }
        if (!m->ray_ok) {
            bool probed = false;
            st = cm_ray_probe(m, &work, &probed);
            if (st != JAOS_OK)
                goto done;
            m->solve_work = work.units;
            if (probed)
                jm_log(m, JAOS_LOG_SUMMARY, "conic: the walk's direction "
                       "does not pass the ray checker; a solve over the "
                       "directions the rows, the bounds and the cones leave "
                       "open found one that does");
        }
        if (!m->ray_ok && stalled && feas != nullptr && m->rq_nz > 0 &&
            !m->cfg.node_solve) {
            memcpy(m->sol_col, feas, (size_t)n * sizeof *feas);
            cm_row_activity(m);
            jaos_check_report ck;
            bool refused = true;
            st = cm_sqp(m, &work, &ck, &refused, "the feasibility walk's point");
            if (st != JAOS_OK)
                goto done;
            m->solve_work = work.units;
            for (int64_t j = 0; j < n; j++) {
                m->sol_ray[j] = 0.0;
                if (refused)
                    m->sol_col[j] = 0.0;
            }
            for (int64_t i = 0; i < nr && refused; i++)
                m->sol_row[i] = 0.0;
            if (!refused) {
                m->solve_status = JAOS_SOLVE_OPTIMAL;
                jm_model_publish_objective(m);
            }
        }
        if (!m->ray_ok && m->solve_status != JAOS_SOLVE_OPTIMAL) {
            m->solve_status = JAOS_SOLVE_NUMERICAL_ERROR;
            if (stalled)
                jm_set_err(m, "the conic interior point stopped after %lld "
                              "iterations without an answer, and the model's "
                              "rows, bounds and cones leave open no improving "
                              "direction the ray checker takes",
                           (long long)res.iters);
            else
                jm_set_err(m, "the conic interior point found an improving "
                              "direction that the ray checker does not "
                              "confirm: rate %.3g, push past a column bound "
                              "%.3g, past a row side %.3g", rr.rate,
                           rr.max_col_escape, rr.max_row_escape);
        }
    } else {
        jm_set_err(m, "the conic interior point stopped after %lld "
                      "iterations without an answer", (long long)res.iters);
    }
    jm_log(m, JAOS_LOG_SUMMARY, "%s after %lld conic iterations, %lld work "
           "units", jaos_solve_status_str(m->solve_status),
           (long long)res.iters, (long long)work.units);

done:
    for (int64_t i = 0; qc != nullptr && i < nr; i++)
        cm_qc_free(&qc[i]);
    free(qc);
    cm_free_rows(&zr);
    cm_free_rows(&lr);
    cm_free_rows(&sr);
    free(soc_dim); free(slot_lo); free(slot_up); free(slot_eq); free(qc_at);
    free(cone_at); free(dead); free(flag); free(spare);
    free(ps); free(pi); free(pv); free(as); free(ai); free(av);
    free(q); free(b); free(x); free(s); free(z); free(feas);
    return st;
}
