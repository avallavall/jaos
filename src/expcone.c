/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos_internal.h"

#include <math.h>

constexpr double  LN2_HIGH = 0x1.62e42fefa38p-1;
constexpr double  LN2_LOW  = 0x1.ef35793c7673p-45;
constexpr int     EXP_NEWTON = 40;
constexpr double  EXP_CENTRAL = 1e-10;

static double ln_series(double s2)
{
    double r = 0.0;
    for (int k = 31; k >= 3; k -= 2)
        r = s2 * (2.0 / k + r);
    return r;
}

double jm_ln(double x)
{
    if (!(x > 0.0))
        return x == 0.0 ? -INFINITY : NAN;
    if (isinf(x))
        return x;
    int k = 0;
    double f = frexp(x, &k);
    if (f < 0.70710678118654752440) {
        f *= 2.0;
        k--;
    }
    f -= 1.0;
    const double s = f / (2.0 + f), r = ln_series(s * s);
    return k * LN2_HIGH + (f - s * (f - r) + k * LN2_LOW);
}

double jm_ln1p(double x)
{
    if (!(fabs(x) < 0.4))
        return jm_ln(1.0 + x);
    const double s = x / (2.0 + x), r = ln_series(s * s);
    return x - s * (x - r);
}

double jm_exp(double x)
{
    if (isnan(x))
        return x;
    if (x > 709.782712893384)
        return INFINITY;
    if (x < -745.2)
        return 0.0;
    const double k = floor(x / (LN2_HIGH + LN2_LOW) + 0.5);
    const double r = (x - k * LN2_HIGH) - k * LN2_LOW;
    double p = 0.0;
    for (int i = 15; i >= 2; i--)
        p = (r / i) * (1.0 + p);
    return scalbn(1.0 + (r + r * p), (int)k);
}

static bool exp_at(const double *s, jm_exp_point *p)
{
    p->u = s[0];
    p->v = s[1];
    if (!(s[0] > 0.0) || !(s[1] > 0.0) || !isfinite(s[0]) || !isfinite(s[1]) ||
        !isfinite(s[2]))
        return false;
    p->l = jm_ln(s[0] / s[1]);
    p->psi = s[1] * p->l - s[2];
    p->k = s[1] / p->psi;
    return p->psi > 0.0 && isfinite(p->k);
}

bool jm_exp_inside(const double *s)
{
    jm_exp_point p;
    return exp_at(s, &p);
}

bool jm_exp_dual_inside(const double *z)
{
    return z[0] > 0.0 && z[2] < 0.0 && isfinite(z[0]) && isfinite(z[1]) &&
           isfinite(z[2]) && 1.0 - z[1] / z[2] + jm_ln(z[0] / -z[2]) > 0.0;
}

static void exp_pull(const jm_exp_point *p, double *z)
{
    z[0] = (p->k + 1.0) / p->u;
    z[1] = (p->l - 1.0) / p->psi + 1.0 / p->v;
    z[2] = -1.0 / p->psi;
}

static bool exp_mate(const double *z, jm_exp_point *p, double *s)
{
    if (!jm_exp_dual_inside(z))
        return false;
    const double g = jm_ln(z[0] / -z[2]);
    const double c = 1.0 - z[1] / z[2] + g;
    double t = fmax(0.5 * c, c - jm_ln1p(c));
    for (int i = 0; i < EXP_NEWTON; i++) {
        const double step = (c - t - jm_ln1p(t)) * (1.0 + t) / (2.0 + t);
        if (!(step > 0.0) || t + step == t)
            break;
        t += step;
    }
    p->k = 1.0 / t;
    p->v = p->k / -z[2];
    p->u = (1.0 + p->k) / z[0];
    p->psi = -1.0 / z[2];
    p->l = jm_ln1p(t) - g;
    s[0] = p->u;
    s[1] = p->v;
    s[2] = p->v * p->l - p->psi;
    return isfinite(p->k) && isfinite(p->u) && isfinite(p->v) && isfinite(s[2]);
}

static void exp_to_frame(const jm_exp_point *p, const double *d, double *y)
{
    y[0] = d[0] / p->u;
    y[1] = d[1] / p->v;
    y[2] = (p->v * y[0] + (p->l - 1.0) * d[1] - d[2]) / p->psi;
}

static void exp_from_frame(const jm_exp_point *p, const double *y, double *d)
{
    d[0] = p->u * y[0];
    d[1] = p->v * y[1];
    d[2] = p->v * y[0] + (p->l - 1.0) * d[1] - p->psi * y[2];
}

static void exp_pull_frame(const jm_exp_point *p, const double *z, double *y)
{
    y[0] = p->u * z[0] + p->v * z[2];
    y[1] = p->v * (z[1] + (p->l - 1.0) * z[2]);
    y[2] = -p->psi * z[2];
}

static void exp_undo(const jm_exp_point *p, double *y)
{
    const double f = 1.0 / (1.0 + 2.0 * p->k), a = y[0], b = y[1];
    y[0] = f * ((1.0 + p->k) * a + p->k * b);
    y[1] = f * (p->k * a + (1.0 + p->k) * b);
}

double jm_exp_spread(const double *s, const double *z)
{
    jm_exp_point ps, pz;
    double zt[3], st[3];
    if (!exp_at(s, &ps) || !exp_mate(z, &pz, st))
        return INFINITY;
    exp_pull(&ps, zt);
    return (st[0] * zt[0] + st[1] * zt[1] + st[2] * zt[2]) / 3.0;
}

static void exp_square(double *v, const double *to)
{
    const double size = to[0] * to[0] + to[1] * to[1] + to[2] * to[2];
    for (int pass = 0; pass < 2; pass++) {
        const double off = (v[0] * to[0] + v[1] * to[1] + v[2] * to[2]) / size;
        for (int t = 0; t < 3; t++)
            v[t] -= off * to[t];
    }
}

bool jm_exp_scale(jm_exp_block *b, const double *s, const double *z)
{
    jm_exp_point ps;
    double zt[3], ds[3], dz[3], a[3], y[3];
    if (!exp_at(s, &ps) || !exp_mate(z, &b->at, b->mate))
        return false;
    exp_pull(&ps, zt);
    const double mu = (s[0] * z[0] + s[1] * z[1] + s[2] * z[2]) / 3.0;
    for (int t = 0; t < 3; t++) {
        ds[t] = s[t] - mu * b->mate[t];
        dz[t] = z[t] - mu * zt[t];
    }
    exp_square(ds, z);
    exp_square(dz, s);
    const double apart = ds[0] * dz[0] + ds[1] * dz[1] + ds[2] * dz[2];
    a[0] = z[1] * dz[2] - z[2] * dz[1];
    a[1] = z[2] * dz[0] - z[0] * dz[2];
    a[2] = z[0] * dz[1] - z[1] * dz[0];
    const double size = sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
    if (apart > EXP_CENTRAL * mu && size > 0.0) {
        for (int t = 0; t < 3; t++)
            a[t] /= size;
        exp_square(a, z);
        exp_to_frame(&b->at, a, y);
        const double e = y[0] - y[1];
        const double f = mu / (y[2] * y[2] + b->at.k * e * e + y[0] * y[0] +
                               y[1] * y[1]);
        for (int i = 0, k = 0; i < 3; i++)
            for (int j = 0; j <= i; j++, k++)
                b->h[k] = s[i] * s[j] / (3.0 * mu) + ds[i] * ds[j] / apart +
                          f * a[i] * a[j];
    } else {
        for (int j = 0; j < 3; j++) {
            double e[3] = {0.0, 0.0, 0.0}, c[3];
            e[j] = 1.0;
            exp_pull_frame(&b->at, e, y);
            exp_undo(&b->at, y);
            exp_from_frame(&b->at, y, c);
            for (int i = j; i < 3; i++)
                b->h[i * (i + 1) / 2 + j] = mu * c[i];
        }
    }
    for (int k = 0; k < 6; k++)
        if (!isfinite(b->h[k]))
            return false;
    return true;
}

void jm_exp_mul(const jm_exp_block *b, const double *v, double *out)
{
    const double *const h = b->h;
    out[0] = h[0] * v[0] + h[1] * v[1] + h[3] * v[2];
    out[1] = h[1] * v[0] + h[2] * v[1] + h[4] * v[2];
    out[2] = h[3] * v[0] + h[4] * v[1] + h[5] * v[2];
}

void jm_exp_third(const jm_exp_block *b, const double *ds, const double *dz,
                  double *out)
{
    const jm_exp_point *const p = &b->at;
    double f[3], g[3], c[3];
    exp_pull_frame(p, dz, f);
    exp_undo(p, f);
    exp_to_frame(p, ds, g);
    const double k = p->k, x = f[0] - f[1], y = g[0] - g[1];
    const double m = k * (x * g[2] + y * f[2]);
    c[0] = -m - k * (2.0 * f[0] * g[0] - f[0] * g[1] - f[1] * g[0]) -
           2.0 * f[0] * g[0];
    c[1] = m - k * (f[1] * g[1] - f[0] * g[0]) - 2.0 * f[1] * g[1];
    c[2] = -2.0 * f[2] * g[2] - k * x * y;
    exp_undo(p, c);
    for (int t = 0; t < 3; t++)
        c[t] *= 0.5;
    exp_from_frame(p, c, out);
}

static double exp_away(double u, double v, double w)
{
    double away = fmax(fmax(-u, fabs(v)), w);
    if (v > 0.0) {
        away = fmin(away, v * jm_exp(w / v) - u);
        if (u > 0.0)
            away = fmin(away, w - v * jm_ln(u / v));
    }
    return away > 0.0 ? away : 0.0;
}

double jm_exp_distance(const double *s, bool dual)
{
    if (!dual)
        return exp_away(s[0], s[1], s[2]);
    double away = fmax(fmax(-s[0], fabs(s[2])), -s[1]);
    if (s[2] < 0.0) {
        away = fmin(away, -s[2] * jm_exp(s[1] / s[2] - 1.0) - s[0]);
        if (s[0] > 0.0)
            away = fmin(away, s[2] * (1.0 + jm_ln(s[0] / -s[2])) - s[1]);
    }
    return away > 0.0 ? away : 0.0;
}

double jm_exp_depth(const double *s, bool dual)
{
    const double t[3] = {s[0], dual ? -s[2] : s[1], dual ? s[2] - s[1] : s[2]};
    jm_exp_point p;
    if (!exp_at(t, &p))
        return -1.0;
    const double steep = fmax(fmax(p.v / p.u, fabs(p.l - 1.0)), 1.0);
    return fmin(fmin(p.u, p.v), p.psi / steep);
}

bool jm_exp_surface(const double *s, bool high, double *gap, double *grad,
                    double *bend)
{
    if (!(s[1] > 0.0) || (high && !(s[0] > 0.0)))
        return false;
    if (high) {
        const double l = jm_ln(s[0] / s[1]), root = sqrt(s[1]);
        *gap = s[2] - s[1] * l;
        grad[0] = -s[1] / s[0];
        grad[1] = 1.0 - l;
        grad[2] = 1.0;
        bend[0] = root / s[0];
        bend[1] = -1.0 / root;
        bend[2] = 0.0;
        return isfinite(*gap) && isfinite(l) && isfinite(bend[0]);
    }
    const double r = s[2] / s[1], e = jm_exp(r), root = sqrt(e / s[1]);
    *gap = s[1] * e - s[0];
    grad[0] = -1.0;
    grad[1] = e > 0.0 ? e * (1.0 - r) : 0.0;
    grad[2] = e;
    bend[0] = 0.0;
    bend[1] = e > 0.0 ? -r * root : 0.0;
    bend[2] = root;
    return isfinite(*gap) && isfinite(grad[1]) && isfinite(bend[1]) &&
           isfinite(root);
}
