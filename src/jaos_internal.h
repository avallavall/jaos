/* SPDX-License-Identifier: Apache-2.0 */
#ifndef JAOS_INTERNAL_H
#define JAOS_INTERNAL_H

#include "jaos.h"

#include <float.h>
#include <math.h>
#include <stddef.h>

constexpr int JM_NL_OPTIONS = 9;

typedef struct {
    int64_t work_limit;
    double time_limit;

    double primal_tol;
    double dual_tol;

    jaos_log_fn log_cb;
    void *log_user;
    jaos_log_level log_level;

    jaos_progress_fn progress_cb;
    void *progress_user;

    int64_t threads;
    int64_t probe_lane_work;
    int64_t round_trial_work;
    int64_t node_pool_work;
    int64_t node_propagate;
    int64_t dear_root_work;

    bool force_primal;
    bool barrier;
    bool pdlp;
    bool concurrent;
    bool concurrent_arm;
    bool barrier_no_crossover;
    bool barrier_augmented;
    bool barrier_refine;
    bool primal_dantzig;
    bool primal_devex;
    bool node_solve;
    bool node_keep;
    bool node_probe;
    bool node_no_presolve;
    bool node_devex;
    bool node_cutoff_set;
    bool node_stop_duals;
    double node_cutoff;
    bool no_cert_solve;
    bool no_flat_rows;
    bool cut_resolve;
    bool perturb_degenerate;
    bool perturb_node;
    bool no_aggregate;
    bool no_presolve;
    bool no_column_presolve;
    bool presolve_off;
    int64_t conic_outer_after;

    double mip_gap;
    bool mip_gap_set;
    jaos_gap_rule mip_gap_rule;

    bool mip_dive;
    bool mip_cut_rounds_set;
    int64_t mip_cut_rounds;

    bool mip_cut_depth_set;
    int64_t mip_cut_depth;
    bool mip_no_cut_drop;

    bool mip_node_cut_cap_set;
    int64_t mip_node_cut_cap;

    bool mip_cover_rounds_set;
    int64_t mip_cover_rounds;
    bool mip_clique_rounds_set;
    int64_t mip_clique_rounds;

    bool mip_zero_half_rounds_set;
    int64_t mip_zero_half_rounds;

    bool mip_flow_cover_rounds_set;
    int64_t mip_flow_cover_rounds;

    bool mip_hull_rounds_set;
    int64_t mip_hull_rounds;

    bool mip_period_rounds_set;
    int64_t mip_period_rounds;

    bool exact;
    bool exact_decimal;
    bool exact_proof;
    int64_t exact_limbs;
    int64_t exact_memory;
    bool exact_convex;

    bool mip_cut_stall_set;
    double mip_cut_stall;

    bool mip_node_cut_stall_set;
    double mip_node_cut_stall;

    bool mip_root_cut_drop_set;
    bool mip_root_cut_drop;

    bool mip_cover_lift_set;
    bool mip_cover_lift;

    bool mip_mir_rounds_set;
    int64_t mip_mir_rounds;

    bool mip_dive_backtrack_set;
    int64_t mip_dive_backtrack;

    bool mip_dive_gap_set;
    double mip_dive_gap;

    bool mip_node_mir_set;
    bool mip_node_mir;

    bool mip_lattice_set;
    bool mip_lattice;

    bool mip_zi_round_set;
    bool mip_zi_round;

    bool mip_mir_aggregate_set;
    int64_t mip_mir_aggregate;

    bool mip_dive_heuristic_set;
    int64_t mip_dive_heuristic;
    bool mip_dive_heuristic_depth_set;
    int64_t mip_dive_heuristic_depth;
    bool mip_rins_set;
    int64_t mip_rins;
    bool mip_local_branching_set;
    int64_t mip_local_branching;
    bool mip_node_select_set;
    int64_t mip_node_select;
    bool mip_restart_set;
    bool mip_restart;
    bool mip_feaspump_set;
    int64_t mip_feaspump;
    bool mip_pump_general_set;
    bool mip_pump_general;
    bool mip_pump_obj_set;
    double mip_pump_obj;

    bool mip_pump_always_set;
    bool mip_pump_always;

    bool mip_rcfix_set;
    bool mip_rcfix;

    bool mip_tighten_set;
    bool mip_tighten;

    bool mip_presolve_set;
    bool mip_presolve;
    bool mip_presolved;
    bool mip_sub;
    bool no_aim, no_node_jump;
    bool mip_mir_steps_off;

    bool mip_probing_set;
    bool mip_probing;

    bool mip_probing_cap_set;
    double mip_probing_cap;

    bool mip_clique_fix_set;
    bool mip_clique_fix;

    bool mip_conflicts_set;
    bool mip_conflicts;
    bool mip_dual_proofs_set;
    int64_t mip_dual_proofs;

    bool mip_symmetry_set;
    bool mip_symmetry;

    bool mip_orbital_set;
    bool mip_orbital;

    bool mip_propagate_set;
    int64_t mip_propagate;

    bool mip_cutoff_set;
    bool mip_keep_pseudo;
    double mip_cutoff;

    bool mip_propagate_depth_set;
    int64_t mip_propagate_depth;
    bool mip_dive_degrade_set;
    double mip_dive_degrade;

    bool mip_no_heuristics;

    int64_t mip_node_limit;
    int64_t mip_node_soft;
    int64_t mip_tree_batch;
    int mip_branching;
    int64_t mip_forms, mip_forms_held;

    bool mip_reliability_set;
    int64_t mip_reliability;

    bool mip_probe_cap_set;
    double mip_probe_cap;

    bool mip_probe_depth_set;
    int64_t mip_probe_depth;
    int64_t mip_pool_size;
    int mip_dive_child;
    jaos_incumbent_fn incumbent_cb;
    void *incumbent_user;
    jaos_node_fn node_cb;
    void *node_user;
} jm_config;

typedef struct {
    char *pool;
    int64_t pool_len, pool_cap;
    int64_t *off, *val;
    int64_t n, cap;
    int64_t *slot;
    int64_t nslot;
} jm_nmap;

void jm_nmap_free(jm_nmap *m);
bool jm_nmap_get(const jm_nmap *m, const char *name, int64_t *val);

bool jm_nmap_insert(jm_nmap *m, const char *name, int64_t value);

char *jm_name_copy(const char *name);

char **jm_nmap_to_names(const jm_nmap *m, int64_t n);

typedef struct {
    int64_t *slot;
    int64_t nslot;
} jm_pairs;

int64_t jm_pairs_find(const jm_pairs *m, const int64_t *row,
                      const int64_t *col, int64_t i, int64_t j);
bool jm_pairs_add(jm_pairs *m, const int64_t *row, const int64_t *col,
                  int64_t at);

typedef struct {
    int64_t fixed_col;
    int64_t empty_row;
    int64_t empty_col;
    int64_t singleton_row;
    int64_t singleton_col;
    int64_t free_col_singleton;
    int64_t forcing_row;
    int64_t redundant_row;
    int64_t implied_free_col;
    int64_t tightened_bound;
    int64_t duplicate_row;
    int64_t duplicate_col;
    int64_t dominated_col;
    int64_t aggregated_col;
    int64_t rounds;
} jm_presolve_counts;

struct jaos_model {
    int64_t num_col;
    int64_t num_row;
    int64_t num_nz;

    jaos_obj_sense sense;
    double obj_offset;

    double *col_cost;
    double *col_lower, *col_upper;
    double *row_lower, *row_upper;

    char **col_name;
    char **row_name;
    char *obj_name;

    char *model_name;
    bool name_map_valid;
    jm_nmap col_map, row_map;

    int nl_nopt;
    int64_t nl_opt[JM_NL_OPTIONS];
    int64_t nl_rows, nl_cols;
    int64_t *nl_row_at;
    double *nl_row_scale;
    int64_t nl_kept_rows, nl_kept_cols, nl_kept_cones;

    bool *col_integer;
    bool *col_semi;
    double *col_quad;

    int64_t q_nz;
    int64_t *q_start;
    int64_t *q_index;
    double  *q_value;

    int64_t *row_ind_col;
    int *row_ind_val;

    int64_t num_sos;
    int *sos_type;
    int64_t *sos_start;
    int64_t *sos_col;
    double *sos_weight;

    int64_t num_cone;
    int *cone_type;
    int64_t *cone_start;
    int64_t *cone_col;

    int64_t rq_nz;
    int64_t *rq_start;
    int64_t *rq_i, *rq_j;
    double *rq_v;

    int64_t mip_nodes, mip_solves, mip_cuts, mip_heur, mip_first_inc;
    int64_t mip_rcfix_n, mip_prop_n;
    int64_t mip_sym_gen, mip_sym_orbits;
    bool mip_ties_by_rows;
    double mip_bound;
    double mip_started;
    bool mip_has_incumbent;
    bool mip_start_taken;
    double mip_inc_obj;
    int64_t mip_base_nodes, mip_base_work, mip_base_iters;

    double *mip_start;
    double *mip_inc_x;

    double *mip_pool_x;
    double *mip_pool_obj;
    int64_t mip_pool_n;
    const void *mip_user;
    int64_t mip_soft_work;
    double mip_soft_bound;
    bool mip_soft_lost;

    int64_t *a_start;
    int64_t *a_index;
    double  *a_value;

    bool rowwise_valid;
    int64_t *ar_start;
    int64_t *ar_index;
    double  *ar_value;

    bool scale_valid;
    double *row_scale;
    double *col_scale;

    bool scale_clamped;

    jm_config cfg;

    jaos_solve_status solve_status;
    double objective;
    double *sol_col;
    double *sol_row;
    double *sol_dual;
    double *sol_redcost;
    jaos_basis_status *sol_col_status;
    jaos_basis_status *sol_row_status;

    bool sol_basis_ok;

    double *sol_farkas;
    bool farkas_ok;

    double *sol_ray;
    bool ray_ok;

    double *sol_cone;
    bool cone_ok;
    bool conic_rough;

    double stop_bound;
    bool stop_bound_ok;
    double *mip_pseudo;
    int64_t *mip_form, mip_nform;
    bool cutoff_hit;
    bool barrier_refused;
    bool stop_duals_ok;

    char **exact_col;
    char **exact_dual;
    void *exact_whole;
    bool exact_flip;
    char *exact_obj;

    char **exact_farkas;

    char **exact_uray;
    char *exact_tree;
    char **exact_at, **exact_own;
    char *exact_lower, *exact_upper;
    int64_t solve_work;
    int64_t solve_iters;

    int64_t solve_primal_iters, solve_phase1_iters;
    int64_t solve_barrier_iters;

    double solve_time;

    int64_t presolve_num_row, presolve_num_col, presolve_num_nz;

    jm_presolve_counts presolve_counts;

    jaos_basis_status *start_col_status;
    jaos_basis_status *start_row_status;

    bool crossover_pushed;

    void *parked;
    void *lu_spare;
    void *probe_spare;
    void *kept;

    char err[256];
};

typedef enum {
    JM_BASIC = 0,
    JM_AT_LOWER,
    JM_AT_UPPER,
    JM_FREE,
} jm_var_status;

JAOS_NODISCARD jaos_status jm_dual_simplex(jaos_model *m);
void jm_model_drop_parked(jaos_model *m);

typedef struct jm_pool jm_pool;

typedef struct {
    int64_t col;
    double lo, hi;
    int64_t cap;
    double bound;
    jaos_solve_status out;
    int64_t work, iters;
    jaos_status st;
} jm_probe_task;

JAOS_NODISCARD jaos_status jm_probe_many(jaos_model *m, jm_probe_task *task,
                                         int64_t n, int64_t lanes,
                                         jm_pool *pool);
JAOS_NODISCARD jaos_status jm_probe(jaos_model *m, int64_t j, double lo,
                                    double hi, int64_t cap, double *bound,
                                    jaos_solve_status *out, int64_t *work,
                                    int64_t *iters);

double jm_primal_tolerance(const jaos_model *m);
double jm_dual_tolerance(const jaos_model *m);

enum jm_mip_key {
    JM_DEF_GAP, JM_DEF_CUT_ROUNDS, JM_DEF_CUT_DEPTH, JM_DEF_NODE_CUT_CAP,
    JM_DEF_COVER_ROUNDS, JM_DEF_CUT_STALL, JM_DEF_NODE_CUT_STALL,
    JM_DEF_ROOT_CUT_DROP, JM_DEF_COVER_LIFT, JM_DEF_MIR_ROUNDS,
    JM_DEF_MIR_AGGREGATE, JM_DEF_DIVE_HEURISTIC, JM_DEF_DIVE_HEURISTIC_DEPTH,
    JM_DEF_RINS, JM_DEF_DIVE_BACKTRACK, JM_DEF_DIVE_GAP, JM_DEF_DIVE_DEGRADE,
    JM_DEF_FEASPUMP, JM_DEF_PUMP_GENERAL, JM_DEF_PUMP_OBJ, JM_DEF_PUMP_ALWAYS,
    JM_DEF_RCFIX, JM_DEF_TIGHTEN, JM_DEF_MIP_PRESOLVE, JM_DEF_PROBING, JM_DEF_PROBING_CAP, JM_DEF_CLIQUE_FIX, JM_DEF_CONFLICTS, JM_DEF_SYMMETRY, JM_DEF_ORBITAL, JM_DEF_PROPAGATE, JM_DEF_PROPAGATE_DEPTH, JM_DEF_NODE_MIR,
    JM_DEF_RELIABILITY, JM_DEF_CLIQUE_ROUNDS, JM_DEF_ZERO_HALF_ROUNDS,
    JM_DEF_FLOW_COVER_ROUNDS, JM_DEF_LOCAL_BRANCHING, JM_DEF_NODE_SELECT,
    JM_DEF_RESTART, JM_DEF_HULL_ROUNDS, JM_DEF_PROBE_CAP, JM_DEF_LATTICE,
    JM_DEF_ZI_ROUND, JM_DEF_DUAL_PROOFS, JM_DEF_PERIOD_ROUNDS,
};
double jm_mip_default(enum jm_mip_key key);
bool jm_open_piece(const jaos_model *m, const double *lo, const double *hi,
                   int64_t *dcol, double *dlo, double *dhi, int64_t *nd,
                   int64_t *ucol, double *ulo, double *uhi, int64_t *nu);
JAOS_NODISCARD jaos_status jm_piece_bounds(jaos_model *f, const jaos_model *m,
                                           const double *lo, const double *hi,
                                           const double *ilo,
                                           const double *ihi);

typedef struct jm_tableau jm_tableau;
JAOS_NODISCARD jaos_status jm_tableau_build(jaos_model *m, jm_tableau **out);
void jm_tableau_free(jm_tableau *t);
int64_t jm_tableau_position(const jm_tableau *t, int64_t v);
int64_t jm_tableau_variable(const jm_tableau *t, int64_t p);
double jm_tableau_value(const jm_tableau *t, int64_t p);
int64_t jm_tableau_work(const jm_tableau *t);
JAOS_NODISCARD jaos_status jm_tableau_row(jm_tableau *t, int64_t p, double *row,
                                          uint64_t *mark);

typedef struct {
    int64_t n;
    const jm_var_status *status;
    const double *lo, *up;
    double *d, *cost, *shift;
} jm_vec_vars;

typedef struct {
    int64_t *cand;
    double *num, *den, *range;
} jm_vec_cands;

bool jm_vec_wide(void);

void jm_vec_four(int64_t n, int64_t k, const double *const *col,
                 const double *by, double *out);
void jm_vec_four_plain(int64_t n, int64_t k, const double *const *col,
                       const double *by, double *out);
void jm_vec_four_wide(int64_t n, int64_t k, const double *const *col,
                      const double *by, double *out);
void jm_vec_sum(int64_t n, int64_t k, const double *const *col,
                const double *by, double *out);
void jm_vec_sum_plain(int64_t n, int64_t k, const double *const *col,
                      const double *by, double *out);
void jm_vec_sum_wide(int64_t n, int64_t k, const double *const *col,
                     const double *by, double *out);
void jm_vec_dots(int64_t n, int64_t k, const double *const *col,
                 const double *x, double *out);
void jm_vec_dots_plain(int64_t n, int64_t k, const double *const *col,
                       const double *x, double *out);
void jm_vec_dots_wide(int64_t n, int64_t k, const double *const *col,
                      const double *x, double *out);
double jm_vec_squares(int64_t n, const double *x, const uint64_t *in,
                      double sum);
double jm_vec_squares_plain(int64_t n, const double *x, const uint64_t *in,
                            double sum);
double jm_vec_squares_wide(int64_t n, const double *x, const uint64_t *in,
                           double sum);
int64_t jm_vec_admit(const jm_vec_vars *x, const double *alpha, double least,
                     bool below, const jm_vec_cands *out);
int64_t jm_vec_admit_plain(const jm_vec_vars *x, const double *alpha,
                           double least, bool below, const jm_vec_cands *out);
int64_t jm_vec_admit_wide(const jm_vec_vars *x, const double *alpha,
                          double least, bool below, const jm_vec_cands *out);
void jm_vec_duals(const jm_vec_vars *x, const double *alpha, double step,
                  bool shift);
void jm_vec_duals_plain(const jm_vec_vars *x, const double *alpha, double step,
                        bool shift);
void jm_vec_duals_wide(const jm_vec_vars *x, const double *alpha, double step,
                       bool shift);
double jm_vec_window(int64_t n, const double *num, const double *den,
                     double tol);
double jm_vec_window_plain(int64_t n, const double *num, const double *den,
                           double tol);
double jm_vec_window_wide(int64_t n, const double *num, const double *den,
                          double tol);
int64_t jm_vec_widest(int64_t n, const double *num, const double *den,
                      double window);
int64_t jm_vec_widest_plain(int64_t n, const double *num, const double *den,
                            double window);
int64_t jm_vec_widest_wide(int64_t n, const double *num, const double *den,
                           double window);
void jm_vec_ratios(int64_t n, const double *num, const double *den,
                   double *ratio);
void jm_vec_ratios_plain(int64_t n, const double *num, const double *den,
                         double *ratio);
void jm_vec_ratios_wide(int64_t n, const double *num, const double *den,
                        double *ratio);
int64_t jm_vec_least(int64_t n, const double *ratio);
int64_t jm_vec_least_plain(int64_t n, const double *ratio);
int64_t jm_vec_least_wide(int64_t n, const double *ratio);
void jm_vec_violations(int64_t n, const double *lo, const double *up,
                       const double *x, double tol, double *viol,
                       uint64_t *bits);
void jm_vec_violations_plain(int64_t n, const double *lo, const double *up,
                             const double *x, double tol, double *viol,
                             uint64_t *bits);
void jm_vec_violations_wide(int64_t n, const double *lo, const double *up,
                            const double *x, double tol, double *viol,
                            uint64_t *bits);
void jm_vec_weights(int64_t n, double *w, const double *alpha,
                    const double *tau, double pivot, double wr, double least);
void jm_vec_weights_plain(int64_t n, double *w, const double *alpha,
                          const double *tau, double pivot, double wr,
                          double least);
void jm_vec_weights_wide(int64_t n, double *w, const double *alpha,
                         const double *tau, double pivot, double wr,
                         double least);
void jm_vec_raise(int64_t n, double *w, const double *col, double inv,
                  double ref);
void jm_vec_raise_plain(int64_t n, double *w, const double *col, double inv,
                        double ref);
void jm_vec_raise_wide(int64_t n, double *w, const double *col, double inv,
                       double ref);

bool jm_dse_update(int64_t n, double *w, int64_t r,
                   const double *alpha, const double *tau,
                   double exact_r, double drift_factor,
                   const int64_t *pat, int64_t npat);

int64_t jm_harris_pick(int64_t n, const double *num, const double *den,
                       double dual_tol);

int64_t jm_bland_pick(int64_t n, const int64_t *var, const double *num,
                      const double *den);

bool jm_primal_row_wins(double step, int64_t var,
                        double best_step, int64_t best_var, bool bland);

int64_t jm_pattern_order(int64_t n, int64_t *pos, uint64_t *mark,
                         int64_t limit, int64_t *words);

int64_t jm_nonbasic_build(int64_t nvar, const jm_var_status *status,
                          uint64_t *mark);
void jm_nonbasic_insert(uint64_t *mark, int64_t v);
void jm_nonbasic_remove(uint64_t *mark, int64_t v);
int64_t jm_nonbasic_expand(int64_t nvar, const uint64_t *mark, int64_t *out);

void *jm_alloc_array(int64_t n, size_t elsize);
void *jm_calloc_array(int64_t n, size_t elsize);
void *jm_realloc_array(void *p, int64_t n, size_t elsize);

typedef struct jm_percut jm_percut;
bool jm_percut_new(const jaos_model *m, const double *lo, const double *hi,
                   jm_percut **out, int64_t *work);
void jm_percut_free(jm_percut *g);
int64_t jm_percut_round(jm_percut *g, const jaos_model *m, const double *x,
                        int64_t cap, int64_t *work);
double jm_percut_get(const jm_percut *g, const jaos_model *m, int64_t k,
                     double *cut);

typedef struct jm_netcut jm_netcut;

typedef struct {
    int64_t n, plain, col_cap, y_cap, u_cap, c_cap;
    int64_t *col, *y;
    double *u, *c;
} jm_vubs;

bool jm_vubs_read(const jaos_model *m, const jaos_model *lp, const double *lo,
                  const double *hi, jm_vubs *v, int64_t *work);
void jm_vubs_free(jm_vubs *v);

bool jm_netcut_new(const jaos_model *m, const double *lo, const double *hi,
                   jm_netcut **out, int64_t *work);
void jm_netcut_free(jm_netcut *g);
int64_t jm_netcut_nodes(const jm_netcut *g);
bool jm_netcut_stock(const jm_netcut *g);
bool jm_netcut_vub(const jm_netcut *g, int64_t j, const double *x, double lo,
                   double d, int64_t *y, double *u, double *c);
bool jm_netcut_round(jm_netcut *g, const double *x, int64_t cap, int64_t *work);
int64_t jm_netcut_sets(const jm_netcut *g);
bool jm_netcut_paths(jm_netcut *g, const double *x, int64_t cap, int64_t *work);
int64_t jm_netcut_path_count(const jm_netcut *g);
int64_t jm_netcut_path(const jm_netcut *g, int64_t k, const int64_t **col,
                       const double **val, double *rhs);
int64_t jm_netcut_set(const jm_netcut *g, int64_t k, const int64_t **row,
                      const double **times);

bool jm_grow(void **arr, int64_t *cap, int64_t need, size_t elsize);
char *jm_token(char **cursor, const char *delims);
#define JM_GROW(a, cap, need) \
    ((need) <= (cap) ? true : jm_grow((void **)&(a), &(cap), (need), sizeof *(a)))

constexpr int JM_NAME_BUF = 24;
const char *jm_col_name(const jaos_model *m, int64_t j, char *buf);
const char *jm_row_name(const jaos_model *m, int64_t i, char *buf);
const char *jm_obj_name(const jaos_model *m);

void jm_model_take_names(jaos_model *m, char **col, char **row, char *obj);

bool jm_name_ok(const char *name);

bool jm_lp_name_ok(const char *s);

void jm_model_drop_exact(jaos_model *m);
jaos_status jm_exact_finish(jaos_model *m);
jaos_status jm_exact_qp(jaos_model *m);
jaos_status jm_exact_conic(jaos_model *m);
JAOS_NODISCARD jaos_status jm_exact_branch_and_bound(jaos_model *m);
typedef struct {
    const jaos_model *lp;
    const bool *integer, *whole_row;
    const double *implied_lo, *implied_hi;
    bool local, decimal;
} jm_mir_view;

typedef struct {
    int64_t row, col;
} jm_mir_step;

typedef struct {
    double depth;
    int64_t row, over;
    int halves, lean;
    int64_t step, nstep, flip, nflip, term, nterm;
} jm_mir_cut;

typedef struct {
    jm_mir_cut *cut;
    jm_mir_step *step;
    int64_t *flip, *index;
    double *value;
    int64_t n, nstep, nflip, nterm;
    int64_t cut_cap, step_cap, flip_cap, index_cap, value_cap;
} jm_mir_list;

double jm_mir_side(const jm_mir_view *V, int64_t v, bool high);
bool jm_mir_nearer_high(const jm_mir_view *V, int64_t v);
bool jm_mir_whole(const jm_mir_view *V, int64_t v);
bool jm_mir_fixed(const jm_mir_view *V, int64_t v);
JAOS_NODISCARD bool jm_mir_separate(const jm_mir_view *V, jm_mir_list *L,
                                    int64_t *work);
void jm_mir_list_free(jm_mir_list *L);

typedef struct {
    const jaos_model *m;
    int64_t nr;
    const bool *integer;
    const double *lo, *hi;
    bool costed;
} jm_open_view;

JAOS_NODISCARD jaos_status jm_point_search(const jaos_model *m, const double *lo,
                                           const double *hi, const double *ilo,
                                           const double *ihi, double time_left,
                                           int64_t most, int64_t *work,
                                           jaos_model **out);
int64_t jm_open_forms(const jm_open_view *V, int64_t **form, int64_t *held,
                      int64_t *work);

constexpr int JM_HULL_COLS = 8;

typedef struct {
    int n;
    int64_t col[JM_HULL_COLS];
    double lo[JM_HULL_COLS], hi[JM_HULL_COLS], a[JM_HULL_COLS], q[JM_HULL_COLS];
} jm_hull_cut;

JAOS_NODISCARD bool jm_hull_separate(const jm_mir_view *V, int64_t i,
                                     jm_hull_cut *cut, int64_t *work);
bool jm_hull_next(const double *lo, const double *hi, int n, double *v);

JAOS_NODISCARD jaos_status jm_exact_root_cuts(jaos_model *m, jaos_model **out);
jaos_status jm_exact_judge(jaos_model *m, bool *holds);

typedef struct {
    char *s;
    int64_t n, cap;
    bool bad;
} jm_text;

void jm_text_free(jm_text *t);
[[gnu::format(printf, 2, 3)]] void jm_text_put(jm_text *t, const char *fmt, ...);

JAOS_NODISCARD jaos_status jm_tree_proof_write(jaos_model *m, const char *path);
bool jm_proof_is(const char *text, const char *form);
JAOS_NODISCARD jaos_status jm_bounds_proof_write(jaos_model *m, const char *path);
JAOS_NODISCARD jaos_status jm_bounds_proof_check(jaos_model *m, const char *path,
                                                 char *text,
                                                 jaos_proof_report *out);
JAOS_NODISCARD jaos_status jm_tree_proof_check(jaos_model *m, const char *path,
                                               char *text,
                                               jaos_proof_report *out);

JAOS_NODISCARD jaos_status jm_branch_and_bound(jaos_model *m);
void jm_mip_take_published(jaos_model *m);
void jm_mip_progress_end(jaos_model *m, int64_t nodes, int64_t work,
                         int64_t iters);
bool jm_mip_start_partial(const jaos_model *m);
JAOS_NODISCARD int jm_mip_start_complete(const jaos_model *m, int64_t work,
                                         double *xout, int64_t *spent);

JAOS_NODISCARD jaos_status jm_solve_concurrent(jaos_model *m);

typedef struct {
    int64_t nc, ngen, found, norbit, largest;
    int64_t *gen;
    int64_t *orbit;
} jm_symmetry;
JAOS_NODISCARD jaos_status jm_symmetry_find(const jaos_model *m,
                                            int64_t work_cap, double deadline,
                                            jm_symmetry *out, int64_t *work);
bool jm_symmetry_close(jm_symmetry *s, int64_t room, int64_t *work);
void jm_symmetry_free(jm_symmetry *s);
bool jm_model_has_integer(const jaos_model *m);

void jm_node_spend(jaos_node *ev, int64_t work);

static inline double jm_no_bound(const jaos_model *m)
{
    return m->sense == JAOS_MAXIMIZE ? INFINITY : -INFINITY;
}

static inline double jm_round(double x)
{
    const double t = trunc(x);
    const double d = x - t;
    if (d >= 0.5)
        return t + 1.0;
    if (d <= -0.5)
        return t - 1.0;
    return t;
}
bool jm_model_has_quadratic(const jaos_model *m);
bool jm_starts_from_basis(const jaos_model *m);
void jm_model_drop_quadratic(jaos_model *m);
bool jm_model_has_offdiagonal(const jaos_model *m);

JAOS_NODISCARD jaos_status jm_slurp(jaos_model *m, const char *path,
                                    char **out, int64_t *out_len);

constexpr int64_t JM_READ_DECLARED_FLOOR = (int64_t)1 << 20;
bool jm_declared_fits(int64_t count, int64_t bytes);

double jm_deadline(double started, double limit);
bool jm_past(double deadline);

bool jm_path_is_gz(const char *path);
JAOS_NODISCARD bool jm_gzip(const char *data, int64_t n, char **out,
                            int64_t *out_n);

bool jm_box_inverted(double lower, double upper);

JAOS_NODISCARD jaos_status jm_model_ensure_rowwise(jaos_model *m);

JAOS_NODISCARD jaos_status jm_model_ensure_solution_arrays(jaos_model *m);

JAOS_NODISCARD jaos_status jm_model_remember_basis(jaos_model *m);

JAOS_NODISCARD bool jm_model_basis_count_ok(const jaos_model *m);

double jm_model_objective_at(const jaos_model *m, const double *xv);
void jm_model_publish_objective(jaos_model *m);
bool jm_model_no_duals(const jaos_model *m);
double jm_row_sign(const jaos_model *m, int64_t i);
bool jm_column_mirrors(const jaos_model *m, int64_t j, const double *sign);

static_assert(FLT_EVAL_METHOD == 0,
              "Dekker's split needs double arithmetic evaluated at double");

#ifdef __FAST_MATH__
#error "JAOS cannot be built with -ffast-math or -Ofast: associative maths deletes the compensated-summation residue (D34, D175, D219)"
#endif

void jm_obj_add(double *sum, double *comp, double t);
JAOS_NODISCARD double jm_two_product_residue(double a, double b, double p);

[[gnu::format(printf, 2, 3)]]
void jm_set_err(jaos_model *m, const char *fmt, ...);

static inline bool jm_logging_at(const jaos_model *m, jaos_log_level level)
{
    return m != nullptr && m->cfg.log_cb != nullptr && m->cfg.log_level >= level;
}

[[gnu::format(printf, 3, 4)]]
void jm_log(const jaos_model *m, jaos_log_level level, const char *fmt, ...);

typedef enum {
    JM_SCALE_NONE = 0,
    JM_SCALE_CURTIS_REID,
    JM_SCALE_GEOMETRIC,
} jm_scale_mode;

JAOS_NODISCARD jaos_status jm_model_scale(jaos_model *m, jm_scale_mode mode);

double jm_scaled_abs(const jaos_model *m, int64_t j, int64_t k);

typedef struct { int64_t units; } jm_work;

constexpr int64_t JM_WORK_NONZERO    = 1;
constexpr int64_t JM_WORK_ELIMINATED = 2;
constexpr int64_t JM_WORK_FACTOR     = 4096;
constexpr int64_t JM_WORK_UPDATE     = 64;

static inline void jm_work_add(jm_work *w, int64_t n)
{
    if (w != nullptr)
        w->units += n;
}

typedef enum {
    JM_PS_FIXED_COL,
    JM_PS_EMPTY_ROW,
    JM_PS_EMPTY_COL,
    JM_PS_SINGLETON_ROW,
    JM_PS_SINGLETON_COL,
    JM_PS_FREE_COL_SINGLETON,
    JM_PS_REDUNDANT_ROW,
    JM_PS_FORCING_ROW,
    JM_PS_IMPLIED_FREE_COL,
    JM_PS_DUPLICATE_COL,
} jm_presolve_tag;

typedef struct {
    jm_presolve_tag tag;
    int64_t index;
    int64_t index2;
    double value;
    double cost;
    double coef;
    double lo, hi;
    double row_lo, row_hi;
    bool row_tightens_lo, row_tightens_hi;
} jm_presolve_rec;

typedef enum {
    JM_PRESOLVE_NONE,
    JM_PRESOLVE_REDUCED,
    JM_PRESOLVE_INFEASIBLE,
    JM_PRESOLVE_UNBOUNDED,
    JM_PRESOLVE_SOLVED,
} jm_presolve_outcome;

typedef struct {
    int64_t row, col;
    double coef, rhs, cost;
    int64_t row_at, row_n;
    int64_t col_at, col_n;
} jm_agg_rec;

typedef struct {
    jaos_model reduced;
    int64_t *orig_col, *orig_row;
    int64_t *col_map, *row_map;
    jm_presolve_rec *arena;
    int64_t arena_len, arena_cap;
    jm_presolve_counts counts;
    jm_presolve_outcome outcome;

    int64_t proof_index;
    double proof_sign;
    jaos_model *orig;

    double started, deadline;

    bool aggregated;
    jaos_model stage1;
    jm_agg_rec *agg;
    int64_t agg_len, agg_cap;
    int64_t *agg_pidx;
    double *agg_pval;
    int64_t agg_plen, agg_pcap;
    int64_t *agg_col_map, *agg_row_map;
    int64_t *agg_orig_col, *agg_orig_row;
} jm_presolve;

void jm_presolve_init(jm_presolve *p);
void jm_presolve_free(jm_presolve *p);

JAOS_NODISCARD jaos_status jm_presolve_run(const jaos_model *m, jm_presolve *p,
                                           jm_work *w);

JAOS_NODISCARD jaos_status jm_postsolve_expand(jm_presolve *p);

JAOS_NODISCARD jaos_status jm_aggregate(jm_presolve *p, const jaos_model *src,
                                        jm_work *w);

JAOS_NODISCARD jaos_status jm_aggregate_expand(jm_presolve *p);

JAOS_NODISCARD jaos_status jm_postsolve_solved(jm_presolve *p);

JAOS_NODISCARD jaos_status jm_postsolve_infeasible_or_unbounded(
    jm_presolve *p, jaos_solve_status status);

JAOS_NODISCARD jaos_status jm_barrier(jaos_model *m, jaos_model *target,
                                      jm_presolve *p, jm_work *work,
                                      bool *crossover, bool *handoff,
                                      int64_t *iters);

typedef struct {
    double u, v, l, psi, k;
} jm_exp_point;

typedef struct {
    double h[6], mate[3];
    jm_exp_point at;
} jm_exp_block;

double jm_ln(double x);
double jm_ln1p(double x);
double jm_exp(double x);
bool jm_exp_inside(const double *s);
bool jm_exp_dual_inside(const double *z);
double jm_exp_spread(const double *s, const double *z);
bool jm_exp_scale(jm_exp_block *b, const double *s, const double *z);
void jm_exp_mul(const jm_exp_block *b, const double *v, double *out);
void jm_exp_third(const jm_exp_block *b, const double *ds, const double *dz,
                  double *out);
double jm_exp_distance(const double *s, bool dual);
double jm_exp_depth(const double *s, bool dual);
bool jm_exp_surface(const double *s, bool high, double *gap, double *grad,
                    double *bend);

typedef struct {
    int64_t n, m;
    const int64_t *p_start, *p_index;
    const double *p_value;
    const double *q;
    const int64_t *a_start, *a_index;
    const double *a_value;
    const double *b;
    int64_t nzero, nnonneg, nsoc;
    const int64_t *soc_dim;
    int64_t nexp;
} jm_cone_problem;

typedef struct {
    jaos_solve_status status;
    int64_t iters;
    double pobj, dobj;
    double *x, *s, *z;
    bool relaxed;
} jm_cone_result;

JAOS_NODISCARD jaos_status jm_cone_solve(const jm_cone_problem *pb,
                                         const jaos_model *log, jm_work *work,
                                         jm_cone_result *out);

JAOS_NODISCARD jaos_status jm_conic(jaos_model *m);
JAOS_NODISCARD jaos_status jm_conic_after_barrier(jaos_model *m);
JAOS_NODISCARD jaos_status jm_qp_pivot(jaos_model *m);
JAOS_NODISCARD jaos_status jm_conic_branch_and_bound(jaos_model *m);
void jm_cone_project(const jaos_model *m, double *v);
JAOS_NODISCARD jaos_status jm_implied_bounds(const jaos_model *m, double *cl,
                                             double *cu);

bool jm_model_has_exponential(const jaos_model *m);
bool jm_model_has_conic(const jaos_model *m);

int64_t jm_row_quadratic_count(const jaos_model *m, int64_t i);

JAOS_NODISCARD jaos_status jm_row_quadratic_factor(jaos_model *m, int64_t i,
                                                   int sgn,
                                                   const uint8_t *spare,
                                                   int64_t *k_out,
                                                   int64_t *r_out,
                                                   int64_t **cols_out,
                                                   double **f_out);

JAOS_NODISCARD jaos_status jm_pdlp(jaos_model *m, jaos_model *target,
                                   jm_presolve *p, jm_work *work,
                                   bool *crossover, bool *handoff,
                                   int64_t *iters);

enum { JM_BX_LO = 1, JM_BX_UP = 2, JM_BX_FIXED = 4 };

JAOS_NODISCARD jaos_status jm_crash_basis(jaos_model *m, const uint8_t *kind,
                                          const double *w, const double *v,
                                          const double *zl, const double *zu,
                                          const double *av, jm_work *work);

typedef struct {
    int64_t *idx;
    double  *val;
    int64_t n, cap;
} jm_svec;

void jm_svec_free(jm_svec *v);
bool jm_svec_push(jm_svec *v, int64_t i, double x);
void jm_svec_erase(jm_svec *v, int64_t i);

typedef struct {
    int64_t dim;
    int64_t rank;

    int64_t *l_start;
    int64_t *l_index;
    double  *l_value;

    jm_svec *urow;
    jm_svec *ucol;
    int64_t *uarena_idx;
    double  *uarena_val;
    int64_t *rarena_idx;
    double  *rarena_val;
    double  *u_diag;

    jm_svec ft;
    int64_t *ft_source;
    int64_t ft_source_cap;
    int64_t n_updates;

    int64_t *slot_at;
    int64_t *pos_of;
    int64_t top;
    int64_t pos_cap;
    int64_t *dead;
    int64_t ndead;
    int64_t *heap;

    int64_t *perm_row;
    int64_t *perm_col;
    int64_t *inv_col;

    double drop;

    double *tmp;
    double *ys;
    int64_t *inv_row;
    int64_t *cand;
    double *spike;
    double *zrow;
    bool spike_kept;
    int64_t spike_work;
    int64_t *spike_pat;
    int64_t nspike;
    int64_t spike_live;

    int64_t *mark;
    int64_t stamp;
    int64_t *dfs_node;
    int64_t *dfs_next;
    int64_t *pattern;
    uint64_t *bits;
    double ftran_density[2];
    int64_t prefix_nz[2];
    double btran_reach;

    int64_t *lrow_start;
    int64_t *lrow_index;

    struct jm_lu_keep *keep;
    int64_t keep_dim;
} jm_lu;

constexpr double LU_PIVOT_TOL = 0.1;

void jm_lu_init(jm_lu *lu);
void jm_lu_free(jm_lu *lu);
void *jm_lu_stash(jm_lu *lu);
void jm_lu_unstash(jm_lu *lu, void *spare);
void jm_lu_spare_free(void *spare);
void jm_probe_spare_free(void *spare);
void jm_probe_done(jaos_model *m);

JAOS_NODISCARD jaos_status jm_lu_factor(jm_lu *lu, int64_t dim,
    const int64_t *start, const int64_t *index, const double *value,
    double pivot_tol, jm_work *w);

void jm_lu_ftran(jm_lu *lu, double *x, jm_work *w);
void jm_lu_btran(jm_lu *lu, double *x, jm_work *w);

void jm_lu_ftran_sparse(jm_lu *lu, double *x, jm_work *w,
                        int64_t *pat, int64_t *npat);

void jm_lu_ftran_keep(jm_lu *lu, double *x, jm_work *w,
                      int64_t *pat, int64_t *npat);

void jm_lu_btran_sparse(jm_lu *lu, double *x, jm_work *w,
                        int64_t *pat, int64_t *npat);

void jm_lu_ftran_in(jm_lu *lu, double *x, const int64_t *in, int64_t nin,
                    int cls, bool keep, jm_work *w, int64_t *pat,
                    int64_t *npat, int64_t *wrote, int64_t *nwrote);

void jm_lu_btran_in(jm_lu *lu, double *x, const int64_t *in, int64_t nin,
                    jm_work *w, int64_t *pat, int64_t *npat, int64_t *wrote,
                    int64_t *nwrote);

JAOS_NODISCARD jaos_status jm_lu_update(jm_lu *lu, int64_t col_out,
    const double *new_col, double min_pivot_ratio, jm_work *w);

JAOS_NODISCARD jaos_status jm_lu_update_kept(jm_lu *lu, int64_t col_out,
    const double *new_col, double min_pivot_ratio, jm_work *w);

typedef struct {
    int64_t n;
    int64_t nnz;
    int64_t replaced;
    bool symbolic;

    int64_t *perm;
    int64_t *inv;
    int64_t *parent;

    int64_t *a_start;
    int64_t *a_index;
    int64_t *a_src;

    int64_t *l_start;
    int64_t *l_index;
    double  *l_value;

    double  *d;

    int64_t nsup;
    int64_t *sup;
    int64_t *sup_of;
    int64_t *a_to;
    int64_t *sup_head;
    int64_t *sup_next;
    int64_t *sup_pos;
    int64_t nrun;
    int64_t *run;
    double  *panel;

    int64_t *fill;
    double  *x;
    int64_t *s;
    int64_t *path;
    int64_t *mark;
    int64_t *row_work;

    int64_t threads;
} jm_chol;

void jm_chol_init(jm_chol *c);
void jm_chol_free(jm_chol *c);

JAOS_NODISCARD jaos_status jm_chol_symbolic(jm_chol *c, int64_t n,
    const int64_t *start, const int64_t *index, jm_work *w);

JAOS_NODISCARD jaos_status jm_chol_symbolic_dense(jm_chol *c, int64_t n,
    const int64_t *start, const int64_t *index, int64_t dense, jm_work *w);

int64_t jm_chol_dense_limit(int64_t n);

JAOS_NODISCARD jaos_status jm_chol_numeric(jm_chol *c, const double *value,
                                           jm_work *w);

void jm_chol_solve(const jm_chol *c, double *b, jm_work *w);

JAOS_NODISCARD jaos_status jm_ldlt_symbolic(jm_chol *c, int64_t n,
                                            const int64_t *start,
                                            const int64_t *index,
                                            int64_t dense, jm_work *w);
JAOS_NODISCARD jaos_status jm_ldlt_numeric(jm_chol *c, const double *value,
                                           const int8_t *sign, double floor,
                                           jm_work *w);

void jm_ldlt_solve(const jm_chol *c, double *b, jm_work *w);

#ifndef JM_EXACT_LIMBS
#define JM_EXACT_LIMBS 4096
#endif
constexpr int64_t JM_EXACT_LIMBS_MOST = (int64_t)1 << 26;
constexpr int64_t JM_EXACT_MEMORY = 512;
constexpr int64_t JM_EXACT_MEMORY_MOST = (int64_t)1 << 20;

typedef struct {
    int64_t n;
    int64_t cap;
    union {
        uint32_t  in[2];
        uint32_t *w;
    };
} jm_nat;

typedef struct {
    jm_nat  mag;
    int32_t sign;
} jm_bigint;

typedef struct {
    jm_bigint num;
    jm_nat    den;
} jm_rational;

typedef struct {
    int64_t limbs;
    int64_t bytes;
} jm_exact_budget;

int64_t jm_exact_limbs(void);
int64_t jm_exact_limbs_set(int64_t limbs);
int64_t jm_exact_bytes(void);
int64_t jm_exact_work(int64_t at_default);
jm_exact_budget jm_exact_budget_of(const jaos_model *m);
void    jm_exact_budget_set(jm_exact_budget b);

constexpr int64_t JM_WORDS_SPLIT = 48;

int64_t jm_words_mul_room(int64_t xn, int64_t yn);
void    jm_words_mul(uint64_t *z, const uint64_t *x, int64_t xn, const uint64_t *y,
                     int64_t yn, uint64_t *t);
uint64_t jm_words_div_pair(uint64_t hi, uint64_t lo, uint64_t d);
uint64_t jm_words_div_one(uint64_t *a, int64_t n, uint64_t d);
int64_t jm_words_div_size(int64_t qn, int64_t n);
void    jm_words_div(uint64_t *q, uint64_t *a, int64_t qn, const uint64_t *b, int64_t n,
                     uint64_t *t);
void    jm_words_div_exact(uint64_t *z, uint64_t *a, int64_t qn, const uint64_t *b,
                           int64_t n);

void    jm_nat_free(jm_nat *a);
void    jm_nat_swap(jm_nat *a, jm_nat *b);
int64_t jm_nat_bytes(const jm_nat *a);
void    jm_nat_set_zero(jm_nat *a);
void    jm_nat_set_u64(jm_nat *a, uint64_t v);
bool    jm_nat_is_zero(const jm_nat *a);
bool    jm_nat_is_one(const jm_nat *a);
int64_t jm_nat_bits(const jm_nat *a);
int64_t jm_nat_twos(const jm_nat *a);
int     jm_nat_cmp(const jm_nat *a, const jm_nat *b);

JAOS_NODISCARD bool jm_nat_copy(jm_nat *r, const jm_nat *a);
JAOS_NODISCARD bool jm_nat_add(jm_nat *r, const jm_nat *a, const jm_nat *b);
JAOS_NODISCARD bool jm_nat_sub(jm_nat *r, const jm_nat *a, const jm_nat *b);
JAOS_NODISCARD bool jm_nat_mul(jm_nat *r, const jm_nat *a, const jm_nat *b);
JAOS_NODISCARD bool jm_nat_shl(jm_nat *r, const jm_nat *a, int64_t bits);
JAOS_NODISCARD bool jm_nat_shr(jm_nat *r, const jm_nat *a, int64_t bits);
JAOS_NODISCARD bool jm_nat_divexact(jm_nat *q, const jm_nat *a,
                                    const jm_nat *b);
JAOS_NODISCARD bool jm_nat_divmod(jm_nat *q, jm_nat *rem, const jm_nat *a,
                                  const jm_nat *b);
JAOS_NODISCARD bool jm_nat_gcd(jm_nat *r, const jm_nat *a, const jm_nat *b);
int64_t jm_nat_limbs64(const jm_nat *a, uint64_t *w);
JAOS_NODISCARD bool jm_nat_from_limbs64(jm_nat *r, const uint64_t *w, int64_t n);
JAOS_NODISCARD bool jm_nat_reconstruct(const jm_nat *x, const jm_nat *m,
                                       int64_t gap, jm_nat *num, jm_nat *den,
                                       int32_t *sign, bool *found);

void    jm_bigint_free(jm_bigint *a);
void    jm_bigint_swap(jm_bigint *a, jm_bigint *b);
void    jm_bigint_set_zero(jm_bigint *a);
void    jm_bigint_set_i64(jm_bigint *a, int64_t v);
bool    jm_bigint_is_zero(const jm_bigint *a);
int32_t jm_bigint_sign(const jm_bigint *a);
void    jm_bigint_neg(jm_bigint *a);
int     jm_bigint_cmp(const jm_bigint *a, const jm_bigint *b);
JAOS_NODISCARD bool jm_bigint_copy(jm_bigint *r, const jm_bigint *a);
JAOS_NODISCARD bool jm_bigint_add(jm_bigint *r, const jm_bigint *a,
                                  const jm_bigint *b);
JAOS_NODISCARD bool jm_bigint_sub(jm_bigint *r, const jm_bigint *a,
                                  const jm_bigint *b);
JAOS_NODISCARD bool jm_bigint_mul(jm_bigint *r, const jm_bigint *a,
                                  const jm_bigint *b);

JAOS_NODISCARD bool jm_bigint_shl(jm_bigint *r, const jm_bigint *a,
                                  int64_t bits);

JAOS_NODISCARD bool jm_bigint_divexact(jm_bigint *q, const jm_bigint *a,
                                       const jm_bigint *b);

void    jm_rational_free(jm_rational *r);
void    jm_rational_swap(jm_rational *a, jm_rational *b);
void    jm_rational_set_zero(jm_rational *r);
void    jm_rational_set_i64(jm_rational *r, int64_t v);
bool    jm_rational_is_zero(const jm_rational *r);
int32_t jm_rational_sign(const jm_rational *r);
void    jm_rational_neg(jm_rational *r);
void    jm_rational_free_array(jm_rational *r, int64_t n);
JAOS_NODISCARD bool jm_rational_copy(jm_rational *r, const jm_rational *a);
JAOS_NODISCARD bool jm_rational_from_bigint(jm_rational *r,
                                            const jm_bigint *v);
JAOS_NODISCARD bool jm_rational_scale2(jm_rational *r, int64_t e);
JAOS_NODISCARD bool jm_rational_gcd(jm_rational *g, const jm_rational *a);
JAOS_NODISCARD bool jm_rational_reduce(jm_rational *r);

int     jm_rational_cmp(const jm_rational *a, const jm_rational *c);

JAOS_NODISCARD bool jm_rational_cmp_checked(const jm_rational *a,
                                            const jm_rational *c, int *out);

double  jm_rational_to_double(const jm_rational *r);

char   *jm_rational_decimal(const jm_rational *r);
JAOS_NODISCARD bool jm_rational_from_decimal(jm_rational *r, const char *s);

JAOS_NODISCARD bool jm_rational_from_double(jm_rational *r, double d);
JAOS_NODISCARD bool jm_rational_from_double_decimal(jm_rational *r, double d);
JAOS_NODISCARD bool jm_rational_from_value(jm_rational *r, double d,
                                           bool decimal);

JAOS_NODISCARD bool jm_rational_add(jm_rational *r, const jm_rational *a,
                                    const jm_rational *c);
JAOS_NODISCARD bool jm_rational_sub(jm_rational *r, const jm_rational *a,
                                    const jm_rational *c);
JAOS_NODISCARD bool jm_rational_mul(jm_rational *r, const jm_rational *a,
                                    const jm_rational *c);
JAOS_NODISCARD bool jm_rational_div(jm_rational *r, const jm_rational *a,
                                    const jm_rational *c);

JAOS_NODISCARD bool jm_common_den(const jm_rational *r, int64_t k, jm_nat *den);
JAOS_NODISCARD bool jm_over_den(const jm_rational *r, const jm_nat *den,
                                jm_bigint *out);

typedef struct {
    jm_bigint n, t;
    jm_nat d, up, down;
} jm_ratsum;

void jm_ratsum_free(jm_ratsum *s);
JAOS_NODISCARD bool jm_ratsum_start(jm_ratsum *s, const jm_rational *v);
JAOS_NODISCARD bool jm_ratsum_sub(jm_ratsum *s, const jm_bigint *c,
                                  const jm_rational *x);
JAOS_NODISCARD bool jm_ratsum_take(jm_ratsum *s, jm_rational *out, bool reduce);

typedef struct {
    int64_t n;
    jm_bigint *v;
    jm_nat den;
} jm_ratvec;

JAOS_NODISCARD bool jm_rational_is_spelled(const char *s);
JAOS_NODISCARD bool jm_exact_keep(jaos_model *m, jm_ratvec *z, bool flip);
char *jm_exact_spell(const jaos_model *m, bool row, int64_t k);
JAOS_NODISCARD bool jm_exact_fill(jaos_model *m);

void jm_ratvec_free(jm_ratvec *z);
JAOS_NODISCARD bool jm_ratvec_set(jm_ratvec *z, const jm_rational *r, int64_t n);
JAOS_NODISCARD bool jm_ratvec_dot(const jm_ratvec *z, int64_t n,
                                  const int64_t *index, const double *value,
                                  bool decimal, const jm_rational *plus,
                                  bool minus, jm_ratsum *s, jm_rational *out);

typedef struct jm_dixon jm_dixon;

jm_dixon *jm_dixon_new(int64_t k, const int64_t *start, const int64_t *row,
                       const jm_bigint *const *value);

typedef enum {
    JM_DIXON_DONE = 0,
    JM_DIXON_FAILED,
    JM_DIXON_WORK,
    JM_DIXON_BYTES,
} jm_dixon_end;

JAOS_NODISCARD jm_dixon_end jm_dixon_solve(const jm_dixon *D, bool transpose,
                                           const jm_bigint *b, int64_t most_work,
                                           int64_t most_bytes, jm_bigint *num,
                                           jm_nat *den, int64_t *work);
JAOS_NODISCARD jm_dixon_end jm_dixon_over(const jm_dixon *D, bool transpose,
                                          const jm_rational *b, int64_t most_work,
                                          int64_t most_bytes, jm_ratvec *x,
                                          int64_t *work);
JAOS_NODISCARD bool jm_dixon_independent(int64_t k, const int64_t *start,
                                         const int64_t *row,
                                         const jm_bigint *const *value, bool *keep);
void jm_dixon_free(jm_dixon *D);

typedef enum {
    JM_PSD_YES = 0,
    JM_PSD_NO,
    JM_PSD_UNKNOWN,
} jm_psd;

jm_psd jm_quadratic_psd(const jaos_model *m, bool decimal);

typedef struct {
    int64_t n;
    int64_t *start, *index;
    double *value;
} jm_symmetric;

void jm_symmetric_free(jm_symmetric *q);
jm_psd jm_symmetric_psd(const jm_symmetric *q, bool decimal);
JAOS_NODISCARD bool jm_symmetric_of(const jaos_model *m, double sigma,
                                    jm_symmetric *q);
JAOS_NODISCARD bool jm_quadratic_value(const jaos_model *m, const jm_symmetric *q,
                                       double sigma, bool decimal,
                                       const jm_ratvec *x, jm_rational *out);

typedef struct {
    jm_rational lower, upper;
    bool above, below;
    int64_t bad_row, bad_col;
    const char *why;
} jm_conic_verdict;

JAOS_NODISCARD bool jm_conic_interval(jaos_model *m, bool decimal,
                                      const jm_rational *x, const jm_rational *y,
                                      const jm_rational *at, const jm_rational *own,
                                      jm_conic_verdict *out);

typedef struct {
    jm_bigint m;
    int64_t   e;
} jm_dyadic;

void    jm_dyadic_free(jm_dyadic *d);
void    jm_dyadic_set_zero(jm_dyadic *d);
bool    jm_dyadic_is_zero(const jm_dyadic *d);
int32_t jm_dyadic_sign(const jm_dyadic *d);

double  jm_dyadic_to_double(const jm_dyadic *d);

JAOS_NODISCARD bool jm_dyadic_from_double(jm_dyadic *d, double v);

JAOS_NODISCARD bool jm_dyadic_add(jm_dyadic *r, const jm_dyadic *a,
                                  const jm_dyadic *b);
JAOS_NODISCARD bool jm_dyadic_sub(jm_dyadic *r, const jm_dyadic *a,
                                  const jm_dyadic *b);
JAOS_NODISCARD bool jm_dyadic_mul(jm_dyadic *r, const jm_dyadic *a,
                                  const jm_dyadic *b);
JAOS_NODISCARD bool jm_dyadic_cmp(const jm_dyadic *a, const jm_dyadic *b,
                                  int *out);

typedef struct {
    double  objective;
    double  row_violation;
    double  col_violation;
    int64_t row_at;
    int64_t col_at;
    int64_t terms;
} jm_exact_point;

JAOS_NODISCARD bool jm_exact_evaluate(jaos_model *m, const double *x,
                                      jm_exact_point *out);
#endif
