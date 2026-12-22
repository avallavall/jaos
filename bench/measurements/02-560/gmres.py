import sys
D=sys.argv[1]
p=D+'/src/conic.c'; s=open(p,newline='').read()
def sub(a,b,n=1):
    global s
    assert s.count(a)==n,(a[:90],s.count(a)); s=s.replace(a,b)
sub('''static void kkt_solve(ck *c, const double *rhs_x, const double *rhs_z,
                      double *sx, double *sz)
{
''','''#ifndef KRY
#define KRY 5
#endif
#ifndef KPASS
#define KPASS 10
#endif
#ifndef KCUT
#define KCUT 0.5
#endif
#ifndef KNEAR
#define KNEAR 1e-12
#endif
constexpr int64_t CONIC_KRYLOV = KRY;

static double dot4(const double *a, const double *b, int64_t n)
{
    double s[4] = {0.0, 0.0, 0.0, 0.0};
    int64_t i = 0;
    for (; i + 4 <= n; i += 4)
        for (int t = 0; t < 4; t++)
            s[t] += a[i + t] * b[i + t];
    double tail = 0.0;
    for (; i < n; i++)
        tail += a[i] * b[i];
    return ((s[0] + s[1]) + (s[2] + s[3])) + tail;
}

static void kkt_times(ck *c, const double *v, double *out)
{
    const int64_t n = c->n, m = c->m;
    mul_p(c, v, c->t1);
    mul_at(c, v + n, c->t2);
    for (int64_t j = 0; j < n; j++)
        out[j] = c->t1[j] + c->t2[j];
    mul_a(c, v, c->t3);
    mul_h(c, v + n, c->t1);
    for (int64_t i = 0; i < m; i++)
        out[n + i] = c->t3[i] - c->t1[i];
    jm_work_add(&c->work, (n + 2 * m) * JM_WORK_NONZERO);
}

static double kkt_left(ck *c, const double *rhs_x, const double *rhs_z,
                       const double *sol, double *res)
{
    const int64_t n = c->n, m = c->m;
    double worst = 0.0;
    kkt_times(c, sol, res);
    for (int64_t j = 0; j < n; j++) {
        res[j] = rhs_x[j] - res[j];
        worst = fmax(worst, fabs(res[j]));
    }
    for (int64_t i = 0; i < m; i++) {
        res[n + i] = rhs_z[i] - res[n + i];
        worst = fmax(worst, fabs(res[n + i]));
    }
    return worst;
}

static void kkt_krylov(ck *c, const double *rhs_x, const double *rhs_z,
                       double *sol)
{
    const int64_t n = c->n, m = c->m, kn = c->kn, len = n + m;
    double *res = c->kres, *was = c->kwas;
    double scale = 1.0;
    for (int64_t j = 0; j < n; j++)
        scale = fmax(scale, fabs(rhs_x[j]));
    for (int64_t i = 0; i < m; i++)
        scale = fmax(scale, fabs(rhs_z[i]));
    double worst = kkt_left(c, rhs_x, rhs_z, sol, res);
    int64_t left = KPASS;
    while (left > 0 && worst > 1e-14 * scale) {
        double h[KRY + 1][KRY], cs[KRY], sn[KRY], g[KRY + 1], y[KRY];
        const double beta = sqrt(dot4(res, res, len));
        double *v = c->kry;
        for (int64_t i = 0; i < len; i++)
            v[i] = res[i] / beta;
        g[0] = beta;
        int64_t k = 0;
        double seen = beta;
        while (k < CONIC_KRYLOV && left > 0) {
            double *z = c->krz + k * len, *w = c->kry + (k + 1) * len;
            memcpy(res, c->kry + k * len, (size_t)len * sizeof *res);
            for (int64_t i = len; i < kn; i++)
                res[i] = 0.0;
            jm_ldlt_solve(&c->ldl, res, &c->work);
            left--;
            memcpy(z, res, (size_t)len * sizeof *z);
            kkt_times(c, z, w);
            for (int64_t t = 0; t <= k; t++) {
                const double *u = c->kry + t * len;
                const double q = dot4(w, u, len);
                h[t][k] = q;
                for (int64_t i = 0; i < len; i++)
                    w[i] -= q * u[i];
            }
            const double size = sqrt(dot4(w, w, len));
            jm_work_add(&c->work, 2 * (k + 2) * len * JM_WORK_NONZERO);
            for (int64_t t = 0; t < k; t++) {
                const double a = h[t][k], b = h[t + 1][k];
                h[t][k] = cs[t] * a + sn[t] * b;
                h[t + 1][k] = cs[t] * b - sn[t] * a;
            }
            const double r = sqrt(h[k][k] * h[k][k] + size * size);
            if (!(r > 0.0) || !isfinite(r))
                break;
            cs[k] = h[k][k] / r;
            sn[k] = size / r;
            h[k][k] = r;
            g[k + 1] = -sn[k] * g[k];
            g[k] *= cs[k];
            k++;
            const double now = fabs(g[k]);
            if (now <= 1e-14 * scale || size == 0.0 ||
                (now > KCUT * seen && now <= KNEAR * scale))
                break;
            seen = now;
            for (int64_t i = 0; i < len; i++)
                w[i] /= size;
        }
        if (k == 0)
            break;
        for (int64_t t = k - 1; t >= 0; t--) {
            double q = g[t];
            for (int64_t i = t + 1; i < k; i++)
                q -= h[t][i] * y[i];
            y[t] = q / h[t][t];
        }
        memcpy(was, sol, (size_t)len * sizeof *was);
        for (int64_t t = 0; t < k; t++) {
            const double *z = c->krz + t * len;
            for (int64_t i = 0; i < len; i++)
                sol[i] += y[t] * z[i];
        }
        jm_work_add(&c->work, k * len * JM_WORK_NONZERO);
        const double now = kkt_left(c, rhs_x, rhs_z, sol, res);
#ifdef KLOG
        fprintf(stderr, " %.1e>%.1e(%lld:%.0e)", worst/scale, now/scale, (long long)k, fabs(g[k])/scale);
#endif
        if (!(now < worst)) {
            memcpy(sol, was, (size_t)len * sizeof *sol);
            break;
        }
        const bool slow = now > KCUT * worst;
        worst = now;
        if (slow && worst <= KNEAR * scale)
            break;
    }
#ifdef KLOG
    fprintf(stderr, " K %lld %.1e\\n", (long long)(KPASS - left), worst / scale);
#endif
}

static void kkt_solve(ck *c, const double *rhs_x, const double *rhs_z,
                      double *sx, double *sz)
{
''')
sub('''    for (int64_t pass = 0; pass < CONIC_REFINE; pass++) {
        mul_p(c, sol, c->t1);
''','''    if (large)
        kkt_krylov(c, rhs_x, rhs_z, sol);
    for (int64_t pass = 0; !large && pass < CONIC_REFINE; pass++) {
        mul_p(c, sol, c->t1);
''')
open(p,'w',newline='').write(s)
import re
print([l for l in s.split('\n') if 'kwas' in l])
