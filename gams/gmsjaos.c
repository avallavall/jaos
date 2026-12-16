/* SPDX-License-Identifier: Apache-2.0 */
#define _DEFAULT_SOURCE
#include "jaos.h"

#include <dlfcn.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef void *handle;

typedef int (*fn_i)(handle);
typedef int (*fn_i_i)(handle, int);
typedef double (*fn_d)(handle);
typedef void (*fn_v)(handle);
typedef void (*fn_v_i)(handle, int);
typedef void (*fn_v_d)(handle, double);
typedef void (*fn_v_id)(handle, int, double);
typedef int (*fn_i_s)(handle, char *);
typedef int (*fn_i_ps)(handle, handle, char *);
typedef int (*fn_i_pd)(handle, double *);
typedef int (*fn_i_cs)(handle, const char *);
typedef double (*fn_d_cs)(handle, const char *);
typedef void (*fn_v_cs)(handle, const char *);
typedef char *(*fn_s_s)(handle, char *);
typedef char *(*fn_s_is)(handle, int, char *);
typedef int (*fn_i_matrix)(handle, int *, int *, double *, int *);
typedef int (*fn_i_vector)(handle, double *, int *);
typedef int (*fn_i_q)(handle, int *, int *, double *);
typedef int (*fn_i_iq)(handle, int, int *, int *, double *);
typedef void (*fn_v_counts)(handle, int *, int *, int *);
typedef int (*fn_i_sos)(handle, int *, int *, int *, double *);
typedef int (*fn_i_x)(handle, const double *);
typedef int (*fn_i_sol)(handle, const double *, const double *, const double *,
                        const double *, int *, int *, int *, int *);
typedef void (*fn_create)(handle *);

#define GEV_LIST(X)                                                            \
    X(fn_create, gevxcreate)                                                   \
    X(fn_i_cs, cgevinitenvironmentlegacy)                                      \
    X(fn_v_cs, cgevlog)                                                        \
    X(fn_v_cs, cgevlogstat)                                                    \
    X(fn_i_cs, cgevgetintopt)                                                  \
    X(fn_d_cs, cgevgetdblopt)                                                  \
    X(fn_d, gevtimediffstart)                                                  \
    X(fn_i, gevthreads)                                                        \
    X(fn_v, gevterminateinstall)                                               \
    X(fn_i, gevterminateget)                                                   \
    X(fn_v, gevterminateuninstall)

#define GMO_LIST(X)                                                            \
    X(fn_create, gmoxcreate)                                                   \
    X(fn_i_ps, cgmoregisterenvironment)                                        \
    X(fn_i_s, cgmoloaddatalegacy)                                              \
    X(fn_i, gmounloadsolutionlegacy)                                           \
    X(fn_i, gmom)                                                              \
    X(fn_i, gmon)                                                              \
    X(fn_i, gmonz)                                                             \
    X(fn_i, gmosense)                                                          \
    X(fn_i, gmonlnz)                                                           \
    X(fn_i, gmomodeltype)                                                      \
    X(fn_i, gmohavebasis)                                                      \
    X(fn_i, gmooptfile)                                                        \
    X(fn_i, gmogetobjorder)                                                    \
    X(fn_i, gmoobjqmatnz)                                                      \
    X(fn_d, gmoobjconst)                                                       \
    X(fn_s_s, cgmonameoptfile)                                                 \
    X(fn_s_is, cgmogetvarnameone)                                              \
    X(fn_s_is, cgmogetequnameone)                                              \
    X(fn_i, gmodict)                                                           \
    X(fn_v_i, gmoobjstyleset)                                                  \
    X(fn_v_i, gmoobjreformset)                                                 \
    X(fn_v_i, gmoindexbaseset)                                                 \
    X(fn_v_i, gmouseqset)                                                      \
    X(fn_v_i, gmomodelstatset)                                                 \
    X(fn_v_i, gmosolvestatset)                                                 \
    X(fn_v_d, gmopinfset)                                                      \
    X(fn_v_d, gmominfset)                                                      \
    X(fn_v_id, gmosetheadntail)                                                \
    X(fn_i_matrix, gmogetmatrixrow)                                            \
    X(fn_i_vector, gmogetobjvector)                                            \
    X(fn_i_pd, gmogetrhs)                                                      \
    X(fn_i_pd, gmogetvarlower)                                                 \
    X(fn_i_pd, gmogetvarupper)                                                 \
    X(fn_i_pd, gmogetvarl)                                                     \
    X(fn_i_i, gmogetequtypeone)                                                \
    X(fn_i_i, gmogetequorderone)                                               \
    X(fn_i_i, gmogetvartypeone)                                                \
    X(fn_i_i, gmogetvarstatone)                                                \
    X(fn_i_i, gmogetequstatone)                                                \
    X(fn_i_i, gmogetrowqnzone)                                                 \
    X(fn_i_q, gmogetobjqmat)                                                   \
    X(fn_i_iq, gmogetrowqmat)                                                  \
    X(fn_v_counts, gmogetsoscounts)                                            \
    X(fn_i_sos, gmogetsosconstraints)                                          \
    X(fn_i_x, gmosetsolutionprimal)                                            \
    X(fn_i_sol, gmosetsolution8)

#define DECLARE(type, name) static type name;
GEV_LIST(DECLARE)
GMO_LIST(DECLARE)

enum { EQU_E, EQU_G, EQU_L, EQU_N };
enum { VAR_X, VAR_B, VAR_I, VAR_S1, VAR_S2, VAR_SC, VAR_SI };
enum { ORDER_LINEAR = 1, ORDER_QUADRATIC = 2 };
enum { BSTAT_LOWER, BSTAT_UPPER, BSTAT_BASIC, BSTAT_SUPER };
enum { MODEL_OPTIMAL = 1, MODEL_UNBOUNDED = 3, MODEL_INFEASIBLE = 4,
       MODEL_INTEGER = 8, MODEL_ERROR = 13, MODEL_NO_SOLUTION = 14,
       MODEL_UNBOUNDED_NONE = 18, MODEL_INFEASIBLE_NONE = 19 };
enum { SOLVE_NORMAL = 1, SOLVE_ITERATION = 2, SOLVE_RESOURCE = 3,
       SOLVE_TERMINATED = 4, SOLVE_CAPABILITY = 6, SOLVE_USER = 8,
       SOLVE_SETUP = 9, SOLVE_ERROR = 10 };
enum { HEAD_ITERATIONS = 3, HEAD_RESOURCE = 4, HEAD_OBJECTIVE = 5,
       HEAD_MARGINALS = 9, TAIL_NODES = 11, TAIL_BEST = 15 };

constexpr size_t TEXT = 1024;

static handle gev, gmo;

static void say(const char *format, ...)
{
    char text[256];
    va_list a;
    va_start(a, format);
    (void)vsnprintf(text, sizeof text, format, a);
    va_end(a);
    if (gev != nullptr)
        cgevlogstat(gev, text);
    else
        fprintf(stderr, "%s\n", text);
}

static void *library(const char *control, char *path)
{
    FILE *const f = fopen(control, "r");
    if (f == nullptr) {
        fprintf(stderr, "JAOS: cannot read the control file %s\n", control);
        return nullptr;
    }
    char line[TEXT];
    void *lib = nullptr;
    while (lib == nullptr && fgets(line, sizeof line, f) != nullptr) {
        size_t n = strcspn(line, "\r\n");
        if (n == 0 || (line[n - 1] != '/' && line[n - 1] != '\\'))
            continue;
        line[n] = '\0';
        (void)snprintf(path, 2 * TEXT, "%slibjoatdclib64.so", line);
        lib = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    }
    (void)fclose(f);
    if (lib == nullptr)
        fprintf(stderr, "JAOS: no directory %s names holds libjoatdclib64.so, the "
                        "library of GAMS that hands models over\n", control);
    return lib;
}

static bool symbols(const char *control)
{
    char path[2 * TEXT] = "";
    void *const lib = library(control, path);
    if (lib == nullptr)
        return false;
#define LOAD(type, name)                                                       \
    {                                                                          \
        void *const at = dlsym(lib, #name);                                    \
        if (at == nullptr) {                                                   \
            fprintf(stderr, "JAOS: %s has no %s\n", path, #name);              \
            return false;                                                      \
        }                                                                      \
        memcpy(&name, &at, sizeof name);                                       \
    }
    GEV_LIST(LOAD)
    GMO_LIST(LOAD)
    return true;
}

typedef struct {
    jaos_model *m;
    int nc, nr;
    bool discrete, conic;
} link_model;

static void *block(size_t n, size_t size)
{
    return calloc(n > 0 ? n : 1, size);
}

static bool refuse(int solve, const char *why)
{
    say("JAOS: %s", why);
    gmosolvestatset(gmo, solve);
    gmomodelstatset(gmo, solve == SOLVE_CAPABILITY ? MODEL_NO_SOLUTION : MODEL_ERROR);
    return false;
}

static bool told(const jaos_model *m, const char *what)
{
    char text[256];
    (void)snprintf(text, sizeof text, "%s: %.180s", what, jaos_model_error(m));
    return refuse(SOLVE_SETUP, text);
}

static bool quadratic(link_model *L, int row, int nz)
{
    int *a = block((size_t)nz, sizeof *a), *b = block((size_t)nz, sizeof *b);
    int64_t *i = block((size_t)nz, sizeof *i), *j = block((size_t)nz, sizeof *j);
    double *v = block((size_t)nz, sizeof *v);
    bool ok = a && b && i && j && v &&
              (row < 0 ? gmogetobjqmat(gmo, a, b, v)
                       : gmogetrowqmat(gmo, row, a, b, v)) == 0;
    for (int k = 0; ok && k < nz; k++) {
        i[k] = a[k];
        j[k] = b[k];
    }
    if (ok)
        ok = (row < 0 ? jaos_set_quadratic(L->m, nz, i, j, v)
                      : jaos_set_row_quadratic(L->m, row, nz, i, j, v)) == JAOS_OK;
    free(a); free(b); free(i); free(j); free(v);
    return ok || told(L->m, row < 0 ? "the quadratic objective" : "a quadratic equation");
}

static bool sets(link_model *L)
{
    int n1 = 0, n2 = 0, nz = 0;
    gmogetsoscounts(gmo, &n1, &n2, &nz);
    const int n = n1 + n2;
    if (n == 0)
        return true;
    int *type = block((size_t)n, sizeof *type);
    int *start = block((size_t)n + 1, sizeof *start);
    int *index = block((size_t)nz, sizeof *index);
    double *weight = block((size_t)nz, sizeof *weight);
    int64_t *cols = block((size_t)nz, sizeof *cols);
    bool ok = type && start && index && weight && cols &&
              gmogetsosconstraints(gmo, type, start, index, weight) == 0;
    for (int k = 0; ok && k < n; k++) {
        const int s = start[k], e = start[k + 1];
        for (int t = s; t < e; t++)
            cols[t - s] = index[t];
        ok = jaos_add_sos(L->m, type[k], e - s, cols, weight + s) == JAOS_OK;
    }
    free(type); free(start); free(index); free(weight); free(cols);
    L->discrete = true;
    return ok || told(L->m, "a SOS set");
}

static bool read_model(link_model *L)
{
    const int nc = L->nc = gmon(gmo), nr = L->nr = gmom(gmo), nz = gmonz(gmo);
    const int objective = gmogetobjorder(gmo);
    if (objective > ORDER_QUADRATIC)
        return refuse(SOLVE_CAPABILITY, "the objective is neither linear nor quadratic");
    for (int i = 0; i < nr; i++) {
        const int order = gmogetequorderone(gmo, i);
        if (order != ORDER_LINEAR && order != ORDER_QUADRATIC)
            return refuse(SOLVE_CAPABILITY, "an equation is neither linear nor quadratic");
        if (gmogetequtypeone(gmo, i) > EQU_N)
            return refuse(SOLVE_CAPABILITY, "only =e=, =g=, =l= and =n= equations are taken");
        L->conic |= order == ORDER_QUADRATIC;
    }
    double *cost = block((size_t)nc, sizeof *cost), *rhs = block((size_t)nr, sizeof *rhs);
    double *lo = block((size_t)nc, sizeof *lo), *hi = block((size_t)nc, sizeof *hi);
    double *rl = block((size_t)nr, sizeof *rl), *ru = block((size_t)nr, sizeof *ru);
    double *value = block((size_t)nz, sizeof *value);
    int *start = block((size_t)nr + 1, sizeof *start);
    int *index = block((size_t)nz, sizeof *index);
    int *flag = block((size_t)(nz > nc ? nz : nc), sizeof *flag);
    int64_t *as = block((size_t)nc + 1, sizeof *as), *ai = block((size_t)nz, sizeof *ai);
    double *av = block((size_t)nz, sizeof *av);
    bool ok = cost && rhs && lo && hi && rl && ru && value && start && index && flag &&
              as && ai && av;
    if (!ok)
        refuse(SOLVE_SETUP, "out of memory");
    if (ok && (gmogetobjvector(gmo, cost, flag) != 0 || gmogetrhs(gmo, rhs) != 0 ||
               gmogetvarlower(gmo, lo) != 0 || gmogetvarupper(gmo, hi) != 0 ||
               gmogetmatrixrow(gmo, start, index, value, flag) != 0))
        ok = refuse(SOLVE_SETUP, "GAMS gave no model");
    for (int i = 0; ok && i < nr; i++) {
        const int type = gmogetequtypeone(gmo, i);
        rl[i] = type == EQU_E || type == EQU_G ? rhs[i] : -INFINITY;
        ru[i] = type == EQU_E || type == EQU_L ? rhs[i] : INFINITY;
    }
    for (int k = 0; ok && k < start[nr]; k++)
        as[index[k]]++;
    for (int64_t j = 0, at = 0; ok && j <= nc; j++) {
        const int64_t n = j < nc ? as[j] : 0;
        as[j] = at;
        at += n;
    }
    for (int i = 0; ok && i < nr; i++)
        for (int k = start[i]; k < start[i + 1]; k++) {
            const int64_t at = as[index[k]]++;
            ai[at] = i;
            av[at] = value[k];
        }
    for (int j = nc; ok && j > 0; j--)
        as[j] = as[j - 1];
    as[0] = 0;
    if (ok) {
        const jaos_obj_sense sense = gmosense(gmo) == 1 ? JAOS_MAXIMIZE : JAOS_MINIMIZE;
        if (jaos_load_lp(L->m, nc, nr, sense, gmoobjconst(gmo), cost, lo, hi, rl, ru,
                         as[nc], as, ai, av) != JAOS_OK)
            ok = told(L->m, "the model");
    }
    for (int j = 0; ok && j < nc; j++) {
        const int type = gmogetvartypeone(gmo, j);
        const bool whole = type == VAR_B || type == VAR_I || type == VAR_SI;
        const bool semi = type == VAR_SC || type == VAR_SI;
        L->discrete |= whole || semi;
        if ((whole && jaos_set_col_integer(L->m, j, true) != JAOS_OK) ||
            (semi && jaos_set_col_semicontinuous(L->m, j, true) != JAOS_OK))
            ok = told(L->m, "a variable's type");
    }
    free(cost); free(rhs); free(lo); free(hi); free(rl); free(ru); free(value);
    free(start); free(index); free(flag); free(as); free(ai);
    free(av);
    if (ok && objective == ORDER_QUADRATIC)
        ok = quadratic(L, -1, gmoobjqmatnz(gmo));
    for (int i = 0; ok && i < nr; i++)
        if (gmogetequorderone(gmo, i) == ORDER_QUADRATIC)
            ok = quadratic(L, i, gmogetrowqnzone(gmo, i));
    return ok && sets(L);
}

static void relay(void *user, jaos_log_level level, const char *text)
{
    (void)user;
    (void)level;
    cgevlog(gev, text);
}

static jaos_callback_action watch(const jaos_progress *p, void *user)
{
    (void)p;
    (void)user;
    return gevterminateget(gev) != 0 ? JAOS_CALLBACK_STOP : JAOS_CALLBACK_CONTINUE;
}

static bool settings(link_model *L)
{
    jaos_model *const m = L->m;
    const double seconds = cgevgetdblopt(gev, "ResLim");
    const int nodes = cgevgetintopt(gev, "NodeLim");
    bool ok = jaos_set_log_level(m, JAOS_LOG_SUMMARY) == JAOS_OK &&
              jaos_set_log_callback(m, relay, nullptr) == JAOS_OK &&
              jaos_set_progress_callback(m, watch, nullptr) == JAOS_OK &&
              jaos_set_threads(m, gevthreads(gev)) == JAOS_OK;
    if (ok && seconds > 0.0 && seconds < 1e9)
        ok = jaos_set_time_limit(m, seconds) == JAOS_OK;
    if (ok && L->discrete) {
        ok = jaos_set_mip_gap(m, cgevgetdblopt(gev, "OptCR")) == JAOS_OK &&
             jaos_set_mip_gap_rule(m, JAOS_GAP_RELATIVE) == JAOS_OK;
        if (ok && nodes > 0)
            ok = jaos_set_mip_node_limit(m, nodes) == JAOS_OK;
        if (ok && cgevgetintopt(gev, "UseCutOff") != 0)
            ok = jaos_set_mip_cutoff(m, cgevgetdblopt(gev, "CutOff")) == JAOS_OK;
    }
    if (!ok)
        return told(m, "a GAMS option");
    if (gmooptfile(gmo) > 0) {
        char path[TEXT] = "";
        (void)cgmonameoptfile(gmo, path);
        say("JAOS: options from %s", path);
        if (jaos_read_options(m, path) != JAOS_OK)
            return told(m, "the option file");
    }
    if (gmohavebasis(gmo) != 0 && !L->discrete && !L->conic) {
        jaos_basis_status *cs = block((size_t)L->nc, sizeof *cs);
        jaos_basis_status *rs = block((size_t)L->nr, sizeof *rs);
        int basic = 0;
        for (int j = 0; cs && rs && j < L->nc; j++) {
            const int s = gmogetvarstatone(gmo, j);
            cs[j] = s == BSTAT_BASIC ? JAOS_BASIS_BASIC
                    : s == BSTAT_UPPER ? JAOS_BASIS_AT_UPPER : JAOS_BASIS_AT_LOWER;
            basic += s == BSTAT_BASIC;
        }
        for (int i = 0; cs && rs && i < L->nr; i++) {
            const int s = gmogetequstatone(gmo, i);
            rs[i] = s == BSTAT_BASIC ? JAOS_BASIS_BASIC
                    : s == BSTAT_UPPER ? JAOS_BASIS_AT_UPPER : JAOS_BASIS_AT_LOWER;
            basic += s == BSTAT_BASIC;
        }
        if (cs && rs && basic == L->nr)
            (void)!jaos_set_basis(m, cs, rs);
        free(cs);
        free(rs);
    }
    return true;
}

static int basis_of(jaos_basis_status s)
{
    return s == JAOS_BASIS_BASIC ? BSTAT_BASIC
           : s == JAOS_BASIS_AT_UPPER ? BSTAT_UPPER
           : s == JAOS_BASIS_FREE ? BSTAT_SUPER : BSTAT_LOWER;
}

static bool give_point(const link_model *L, bool duals)
{
    const size_t nc = (size_t)L->nc, nr = (size_t)L->nr;
    double *x = block(nc, sizeof *x), *d = block(nc, sizeof *d);
    double *y = block(nr, sizeof *y), *e = block(nr, sizeof *e);
    int *xb = block(nc, sizeof *xb), *xs = block(nc, sizeof *xs);
    int *yb = block(nr, sizeof *yb), *ys = block(nr, sizeof *ys);
    jaos_basis_status *cs = block(nc, sizeof *cs), *rs = block(nr, sizeof *rs);
    bool ok = x && d && y && e && xb && xs && yb && ys && cs && rs;
    if (ok && duals) {
        ok = jaos_solution(L->m, x, e, y, d) == JAOS_OK;
        const bool basis = ok && jaos_basis(L->m, cs, rs) == JAOS_OK;
        for (size_t j = 0; j < nc; j++)
            xb[j] = basis ? basis_of(cs[j]) : BSTAT_SUPER;
        for (size_t i = 0; i < nr; i++)
            yb[i] = basis ? basis_of(rs[i]) : BSTAT_SUPER;
        ok = ok && gmosetsolution8(gmo, x, d, y, e, xb, xs, yb, ys) == 0;
    } else if (ok) {
        double value = 0.0;
        ok = (L->discrete ? jaos_mip_incumbent(L->m, x, &value)
                          : jaos_solution(L->m, x, nullptr, nullptr, nullptr)) ==
                 JAOS_OK &&
             gmosetsolutionprimal(gmo, x) == 0;
    }
    free(x); free(d); free(y); free(e); free(xb); free(xs); free(yb); free(ys);
    free(cs); free(rs);
    return ok;
}

static void answer(const link_model *L)
{
    const jaos_model *const m = L->m;
    const jaos_solve_status status = jaos_status_of(m);
    jaos_mip_report rep = {0};
    const bool tree = L->discrete && jaos_mip_result(m, &rep) == JAOS_OK;
    const bool point = tree && rep.has_incumbent;
    double objective = 0.0;
    int solve = SOLVE_NORMAL, model = MODEL_NO_SOLUTION;
    switch (status) {
    case JAOS_SOLVE_OPTIMAL: model = MODEL_OPTIMAL; break;
    case JAOS_SOLVE_INFEASIBLE: model = MODEL_INFEASIBLE_NONE; break;
    case JAOS_SOLVE_UNBOUNDED: model = MODEL_UNBOUNDED_NONE; break;
    case JAOS_SOLVE_WORK_LIMIT:
    case JAOS_SOLVE_NODE_LIMIT: solve = SOLVE_TERMINATED; break;
    case JAOS_SOLVE_TIME_LIMIT: solve = SOLVE_RESOURCE; break;
    case JAOS_SOLVE_INTERRUPTED: solve = SOLVE_USER; break;
    default:
        solve = SOLVE_ERROR;
        model = MODEL_ERROR;
        say("JAOS: %s", jaos_model_error(m));
    }
    if (status == JAOS_SOLVE_OPTIMAL || point) {
        const bool duals = !L->discrete && jaos_has_duals(m);
        if (!give_point(L, duals)) {
            solve = SOLVE_ERROR;
            model = MODEL_ERROR;
        } else {
            objective = tree ? rep.incumbent : 0.0;
            if (!tree)
                (void)!jaos_objective(m, &objective);
            gmosetheadntail(gmo, HEAD_OBJECTIVE, objective);
            gmosetheadntail(gmo, HEAD_MARGINALS, duals ? 1.0 : 0.0);
            if (tree && (status != JAOS_SOLVE_OPTIMAL ||
                         rep.bound != rep.incumbent))
                model = MODEL_INTEGER;
        }
    }
    if (tree) {
        gmosetheadntail(gmo, TAIL_NODES, (double)rep.nodes);
        gmosetheadntail(gmo, TAIL_BEST, rep.bound);
    }
    gmosetheadntail(gmo, HEAD_ITERATIONS, (double)jaos_iterations(m));
    gmosetheadntail(gmo, HEAD_RESOURCE, gevtimediffstart(gev));
    gmosolvestatset(gmo, solve);
    gmomodelstatset(gmo, model);
    say("JAOS: %s, objective %.12g, %.2f seconds", jaos_solve_status_str(status),
        objective, jaos_solve_time(m));
}

static int configuration(void)
{
    char path[2 * TEXT];
    const ssize_t n = readlink("/proc/self/exe", path, sizeof path - 1);
    if (n <= 0)
        return 1;
    path[n] = '\0';
    printf("solverConfig:\n"
           "- jaos:\n"
           "    fileType: 11\n"
           "    dictType: 5\n"
           "    licCodes: 0001020304\n"
           "    defaultOkFlag: 1\n"
           "    hiddenFlag: 0\n"
           "    scriptName: gmsgenus.run\n"
           "    executableName: %s\n"
           "    modelTypes:\n"
           "    - LP\n"
           "    - RMIP\n"
           "    - MIP\n"
           "    - QCP\n"
           "    - RMIQCP\n"
           "    - MIQCP\n",
           path);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "--config") == 0)
        return configuration();
    if (argc < 2) {
        fprintf(stderr, "usage: gmsjaos --config\n"
                        "       prints the gamsconfig.yaml that tells GAMS about JAOS\n"
                        "GAMS itself runs gmsjaos CONTROL_FILE; see docs/gams.md\n");
        return 1;
    }
    if (!symbols(argv[1]))
        return 1;
    char text[TEXT] = "";
    gevxcreate(&gev);
    gmoxcreate(&gmo);
    if (gev == nullptr || gmo == nullptr)
        return 1;
    if (cgevinitenvironmentlegacy(gev, argv[1]) != 0) {
        fprintf(stderr, "JAOS: cannot read the control file %s\n", argv[1]);
        return 1;
    }
    if (cgmoregisterenvironment(gmo, gev, text) != 0 ||
        cgmoloaddatalegacy(gmo, text) != 0) {
        say("JAOS: GAMS's model does not load: %s", text);
        return 1;
    }
    gmoindexbaseset(gmo, 0);
    gmoobjstyleset(gmo, 2);
    gmoobjreformset(gmo, 1);
    gmopinfset(gmo, INFINITY);
    gmominfset(gmo, -INFINITY);
    gmouseqset(gmo, 1);
    say("JAOS %s", jaos_version());

    link_model L = {0};
    if (jaos_model_new(&L.m) != JAOS_OK) {
        refuse(SOLVE_SETUP, "out of memory");
    } else if (read_model(&L) && settings(&L)) {
        gevterminateinstall(gev);
        if (jaos_solve(L.m) != JAOS_OK)
            refuse(SOLVE_CAPABILITY, jaos_model_error(L.m));
        else
            answer(&L);
        gevterminateuninstall(gev);
    }
    jaos_model_free(L.m);
    return gmounloadsolutionlegacy(gmo) == 0 ? 0 : 1;
}
