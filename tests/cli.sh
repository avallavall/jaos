#!/usr/bin/env bash
set -u

JAOS=${1:-build/cli/jaos}
DATA=tests/data
fail=0
tmp=$(mktemp -d) || exit 1
trap 'rm -rf "$tmp"' EXIT

pass() { echo "ok   $1"; }
flunk() { echo "FAIL $1"; fail=1; }

out=""
err=""
expect_exit() {
    local want=$1 name=$2; shift 2
    out=$("$@" 2>"$tmp/err"); local got=$?
    err=$(cat "$tmp/err")
    if [ "$got" -eq "$want" ]; then pass "$name"
    else flunk "$name (exit $got, wanted $want)"; echo "$err" | sed 's/^/     /'; fi
}

line_of() { printf '%s\n' "$out" | grep "^$1 "; }

faulty=0
case "${JAOS_CLI_TEST_FLAGS:-}" in *JAOS_PRESOLVE_FAULT*) faulty=1 ;; esac
nopresolve=0
case "${JAOS_CLI_TEST_FLAGS:-}" in *JAOS_NO_PRESOLVE*) nopresolve=1 ;; esac
[ "$faulty" -eq 1 ] && echo "note fault build: positive analysis checks skipped"

if [ ! -x "$JAOS" ]; then
    echo "FAIL $JAOS is not an executable; build it with make cli"
    exit 1
fi

want=$(sed -n 's/^#define JAOS_VERSION_STRING "\([^"]*\)".*/\1/p' include/jaos.h)
expect_exit 0 "--version exits 0" "$JAOS" --version
[ -n "$want" ] && [ "$out" = "$want" ] \
    && pass "--version prints $want" \
    || flunk "--version printed '$out', jaos.h says '$want'"
expect_exit 0 "--commit exits 0" "$JAOS" --commit
printf '%s\n' "$out" | grep -Eq '^([0-9a-f]{12})?$' \
    && pass "--commit prints the build's commit or nothing" \
    || flunk "--commit printed '$out'"

expect_exit 0 "--help exits 0" "$JAOS" --help
printf '%s\n' "$out" | grep -q '^Usage:' \
    && pass "--help prints the usage" || flunk "--help printed no usage"
full_help=$(printf '%s\n' "$out" | wc -l)

for v in solve convert check iis relax verify stats ranging; do
    expect_exit 0 "help $v exits 0" "$JAOS" help "$v"
    printf '%s\n' "$out" | grep -q "^  jaos $v " \
        && pass "and shows its own synopsis" \
        || flunk "help $v has no '  jaos $v ' line"
    [ "$(printf '%s\n' "$out" | wc -l)" -lt "$full_help" ] \
        && pass "and is shorter than the whole text" \
        || flunk "help $v printed everything"
done
"$JAOS" help convert | grep -q '^solve reads FILE' \
    && flunk "help convert printed solve's text" \
    || pass "help convert leaves solve's text out"
"$JAOS" --help | grep -q '^solve reads FILE' \
    && pass "and the full help still has it" \
    || flunk "the full help lost solve's text"
expect_exit 5 "help of an unknown command is a usage error" \
    "$JAOS" help frobnicate
expect_exit 5 "help of two commands is a usage error" \
    "$JAOS" help solve check

expect_exit 5 "no arguments is a usage error" "$JAOS"
expect_exit 5 "an unknown command is a usage error" "$JAOS" frobnicate
expect_exit 5 "an unknown option is a usage error" \
    "$JAOS" solve "$DATA/solve1.mps" --bogus
expect_exit 5 "solve without a file is a usage error" "$JAOS" solve
expect_exit 5 "a missing file is an error" "$JAOS" solve "$tmp/no-such.mps"
[ -n "$err" ] && pass "a missing file says so on stderr" \
    || flunk "a missing file said nothing on stderr"
expect_exit 5 "an unreadable model is an error" \
    "$JAOS" solve "$DATA/e_badnum.mps"
expect_exit 5 "--work-limit refuses zero" \
    "$JAOS" solve "$DATA/solve1.mps" --work-limit 0
expect_exit 5 "--work-limit refuses a word" \
    "$JAOS" solve "$DATA/solve1.mps" --work-limit ten
expect_exit 5 "--work-limit refuses a partial number" \
    "$JAOS" solve "$DATA/solve1.mps" --work-limit 10x
expect_exit 5 "--time-limit refuses a negative" \
    "$JAOS" solve "$DATA/solve1.mps" --time-limit -1
expect_exit 5 "--log refuses an unknown level" \
    "$JAOS" solve "$DATA/solve1.mps" --log loud
expect_exit 5 "a missing option value is a usage error" \
    "$JAOS" solve "$DATA/solve1.mps" --solution
expect_exit 5 "--primal-tol refuses a negative" \
    "$JAOS" solve "$DATA/solve1.mps" --primal-tol -1e-7

expect_exit 0 "solve of an optimal model exits 0" "$JAOS" solve "$DATA/solve1.mps"
[ "$(line_of status)" = "status optimal" ] \
    && pass "it prints 'status optimal'" \
    || flunk "status line is '$(line_of status)'"
printf '%s\n' "$out" | awk '$1 == "objective" { d = $2 - 29; if (d < 0) d = -d;
    found = 1; exit !(d < 1e-6) } END { if (!found) exit 1 }' \
    && pass "the objective line reads 29" \
    || flunk "objective line is '$(line_of objective)'"
for k in iterations work_units time; do
    [ -n "$(line_of $k)" ] && pass "it prints a $k line" \
        || flunk "no $k line in: $out"
done
want=5
[ "$nopresolve" -eq 0 ] && [ -n "$(line_of presolve_rounds)" ] && want=9
[ "$(printf '%s\n' "$out" | wc -l)" -eq "$want" ] \
    && pass "$want lines, one fact each" \
    || flunk "expected $want lines, got: $out"
[ "$(printf '%s\n' "$out" | tail -n 1 | cut -d' ' -f1)" = "time" ] \
    && pass "time is the last line" || flunk "time is not the last line"
mps_objective=$(line_of objective)

"$JAOS" solve "$DATA/solve1.mps" | grep -v '^time ' > "$tmp/run1"
"$JAOS" solve "$DATA/solve1.mps" | grep -v '^time ' > "$tmp/run2"
cmp -s "$tmp/run1" "$tmp/run2" \
    && pass "two runs agree without the time line" \
    || { flunk "two runs differ"; diff "$tmp/run1" "$tmp/run2"; }

expect_exit 0 "--quiet exits 0" "$JAOS" solve --quiet "$DATA/solve1.mps"
[ "$out" = "status optimal" ] \
    && pass "--quiet prints the status line only" \
    || flunk "--quiet printed: $out"

"$JAOS" solve "$DATA/solve1.mps" --log detail 2>"$tmp/log" \
    | grep -v '^time ' > "$tmp/run3"
[ -s "$tmp/log" ] && pass "--log detail writes to stderr" \
    || flunk "--log detail wrote nothing to stderr"
cmp -s "$tmp/run1" "$tmp/run3" \
    && pass "--log leaves stdout unchanged" \
    || { flunk "--log changed stdout"; diff "$tmp/run1" "$tmp/run3"; }

expect_exit 0 "a gzip MPS file solves" "$JAOS" solve "$DATA/solve1.mps.gz"
[ "$(line_of objective)" = "$mps_objective" ] \
    && pass "the gzip file gives the same objective line" \
    || flunk "gzip objective '$(line_of objective)' vs '$mps_objective'"

expect_exit 3 "a solve stopped by --work-limit exits 3" \
    "$JAOS" solve "$DATA/solve1.mps" --no-presolve --work-limit 1
[ "$(line_of status)" = "status work_limit" ] \
    && pass "it prints 'status work_limit'" \
    || flunk "status line is '$(line_of status)'"
[ -z "$(line_of objective)" ] \
    && pass "no objective line for a stopped solve" \
    || flunk "a stopped solve printed '$(line_of objective)'"

awk -v n=2000 'BEGIN {
    print "NAME CHAIN"; print "ROWS"; print " N COST"
    for (i = 0; i < n; i++) print " E R" i
    print "COLUMNS"
    for (j = 0; j < n; j++) {
        printf "    X%d COST 1 R%d 1\n", j, j
        if (j < n - 1) printf "    X%d R%d -1\n", j, j + 1
    }
    print "RHS"; print "    RHS R0 1"; print "BOUNDS"
    for (j = 0; j < n; j++) printf " UP BND X%d 100\n", j
    print "ENDATA" }' > "$tmp/chain.mps"
expect_exit 0 "a chain of 2000 equalities solves" "$JAOS" solve "$tmp/chain.mps"
if [ "$nopresolve" -eq 0 ]; then
  [ -n "$(line_of presolve_rounds)" ] && pass "and presolve runs its rounds" \
      || flunk "no presolve rounds on the chain: $out"
fi
expect_exit 3 "a time limit the read spends stops the solve with exit 3" \
    "$JAOS" solve "$tmp/chain.mps" --time-limit 0.000001
[ "$(line_of status)" = "status time_limit" ] \
    && pass "it prints 'status time_limit'" \
    || flunk "status line is '$(line_of status)'"
[ -z "$(line_of presolve_rounds)" ] && pass "and presolve runs no round" \
    || flunk "presolve ran under a spent limit: $(line_of presolve_rounds)"
[ "$(line_of iterations)" = "iterations 0" ] && pass "and the simplex none" \
    || flunk "iterations under a spent limit: $(line_of iterations)"
expect_exit 3 "a time limit from --opt counts the read too" \
    "$JAOS" solve "$tmp/chain.mps" --opt time_limit=0.000001
[ "$(line_of status)" = "status time_limit" ] \
    && pass "it prints 'status time_limit'" \
    || flunk "status line is '$(line_of status)'"
expect_exit 3 "a time limit the read spends stops a MIP before its root" \
    "$JAOS" solve "$DATA/t4_int.mps" --time-limit 0.000001
[ "$(line_of status)" = "status time_limit" ] && [ -z "$(line_of nodes)" ] \
    && pass "it prints 'status time_limit' and no node" \
    || flunk "a spent limit on a MIP printed: $out"

awk -v k=30 -v b=30 'BEGIN {
    print "NAME BINS"; print "ROWS"; print " N COST"
    for (i = 0; i < k; i++) print " E I" i
    for (j = 0; j < b; j++) print " L B" j
    print "COLUMNS"; print "    M1 \047MARKER\047 \047INTORG\047"
    for (i = 0; i < k; i++) for (j = 0; j < b; j++)
        printf "    X%d_%d COST 1 I%d 1\n    X%d_%d B%d 1\n", i, j, i, i, j, j
    print "    M2 \047MARKER\047 \047INTEND\047"; print "RHS"
    for (i = 0; i < k; i++) printf "    RHS I%d 1\n", i
    for (j = 0; j < b; j++) printf "    RHS B%d 2\n", j
    print "BOUNDS"
    for (i = 0; i < k; i++) for (j = 0; j < b; j++)
        printf " UP BND X%d_%d 1\n", i, j
    print "ENDATA" }' > "$tmp/bins.mps"
expect_exit 3 "a work limit stops a MIP inside its symmetry search" \
    "$JAOS" solve "$tmp/bins.mps" --work-limit 30000 --threads 1
units=$(line_of work_units | awk '{print $2}')
[ "$(line_of status)" = "status work_limit" ] && [ -n "$units" ] \
    && [ "$units" -ge 30000 ] && [ "$units" -le 36000 ] \
    && pass "it ends at $units work units, within the model's size of 30000" \
    || flunk "a work limit of 30000 on the bins printed: $out"

expect_exit 1 "an infeasible model exits 1" "$JAOS" solve "$DATA/t1.mps"
[ "$(line_of status)" = "status infeasible" ] \
    && pass "it prints 'status infeasible'" \
    || flunk "status line is '$(line_of status)'"
[ -z "$(line_of objective)" ] \
    && pass "no objective line without an optimum" \
    || flunk "an infeasible solve printed '$(line_of objective)'"

expect_exit 0 "--solution on an optimum exits 0" \
    "$JAOS" solve "$DATA/solve1.mps" --solution "$tmp/a.sol"
[ "$(head -n 1 "$tmp/a.sol" 2>/dev/null)" = "# JAOS solution file, format 1" ] \
    && pass "the solution file starts with its format line" \
    || flunk "solution file head: $(head -n 1 "$tmp/a.sol" 2>&1)"
grep -q '^status optimal$' "$tmp/a.sol" \
    && pass "the solution file carries the status" \
    || flunk "no status in the solution file"

expect_exit 1 "--solution on an infeasible model keeps exit 1" \
    "$JAOS" solve "$DATA/t1.mps" --solution "$tmp/b.sol"
grep -q '^status infeasible$' "$tmp/b.sol" 2>/dev/null \
    && pass "and writes the certificate (D285)" \
    || flunk "no certificate file for an infeasible model: $(head -n 3 "$tmp/b.sol" 2>&1)"
if [ "$faulty" -eq 0 ]; then
expect_exit 1 "--solution on a MIP whose relaxation is infeasible keeps exit 1" \
    "$JAOS" solve "$DATA/mip_infeasible_root.mps" --solution "$tmp/m.sol"
grep -q '^status infeasible$' "$tmp/m.sol" 2>/dev/null && grep -q '^ray ' "$tmp/m.sol" \
    && pass "and writes the root relaxation's certificate" \
    || flunk "no certificate file for a MIP with an infeasible relaxation: $(head -n 3 "$tmp/m.sol" 2>&1)"
fi
expect_exit 3 "--solution on a work-limited solve keeps exit 3" \
    "$JAOS" solve "$DATA/solve1.mps" --no-presolve --work-limit 1 --solution "$tmp/w.sol"
[ ! -e "$tmp/w.sol" ] && pass "and writes no file" \
    || flunk "a solution file was written for a solve that did not finish"
[ -n "$err" ] && pass "and says so on stderr" \
    || flunk "nothing on stderr about the missing solution file"

expect_exit 5 "--solution to an unwritable path is an error" \
    "$JAOS" solve "$DATA/solve1.mps" --solution "$tmp/no/such/dir/c.sol"

if [ "$faulty" -eq 0 ]; then
expect_exit 0 "a mixed-integer model solves" "$JAOS" solve "$DATA/t4_int.mps"
[ "$(line_of objective)" = "objective 3.5" ] && pass "to its integer optimum" \
    || flunk "MIP objective '$(line_of objective)'"
[ -n "$(line_of nodes)" ] && [ "$(line_of bound)" = "bound 3.5" ] \
    && pass "and prints its nodes and bound" \
    || flunk "MIP lines: $(line_of nodes) / $(line_of bound)"
[ -n "$(line_of cuts)" ] && pass "and a cuts line" \
    || flunk "no cuts line: $(line_of cuts)"
expect_exit 0 "a MIP writes its optimum as a solution and a point" \
    "$JAOS" solve "$DATA/t4_int.mps" --solution "$tmp/t4.sol" \
    --write-point "$tmp/t4.pt"
expect_exit 0 "--mip-start takes the optimum back" \
    "$JAOS" solve "$DATA/t4_int.mps" --mip-start "$tmp/t4.sol"
[ "$(line_of start_accepted)" = "start_accepted 1" ] \
    && [ "$(line_of objective)" = "objective 3.5" ] \
    && pass "and says it took it" \
    || flunk "mip start: $(line_of start_accepted) / $(line_of objective)"
grep -v '^#' "$tmp/t4.pt" | head -1 > "$tmp/t4-part.pt"
expect_exit 0 "--partial-start completes one column's start" \
    "$JAOS" solve "$DATA/t4_int.mps" --partial-start "$tmp/t4-part.pt"
[ "$(line_of start_accepted)" = "start_accepted 1" ] \
    && [ "$(line_of objective)" = "objective 3.5" ] \
    && pass "and says it took it" \
    || flunk "partial start: $(line_of start_accepted) / $(line_of objective)"
printf 'no_such_column 1\n' > "$tmp/t4-bad.pt"
expect_exit 5 "--partial-start refuses a name the model lacks" \
    "$JAOS" solve "$DATA/t4_int.mps" --partial-start "$tmp/t4-bad.pt"
printf '%s\n' "$err" | grep -q "no column is named 'no_such_column'" \
    && pass "and names it" || flunk "partial start error: $err"
expect_exit 0 "a gap of 0 under the relative rule still solves it" \
    "$JAOS" solve "$DATA/t4_int.mps" --opt mip_gap=0 \
    --opt mip_gap_rule=relative
[ "$(line_of objective)" = "objective 3.5" ] \
    && [ "$(line_of bound)" = "bound 3.5" ] \
    && pass "to 3.5 with the bound on it" \
    || flunk "gap 0: $(line_of objective) / $(line_of bound)"
"$JAOS" options --opt mip_gap=0 --opt mip_gap_rule=relative \
    | grep -c '^mip_gap 0$\|^mip_gap_rule relative$' | grep -q '^2$' \
    && pass "jaos options reads back mip_gap 0 and mip_gap_rule relative" \
    || flunk "options: $("$JAOS" options --opt mip_gap=0 --opt mip_gap_rule=relative | grep '^mip_gap')"
expect_exit 0 "no cuts and a dive still solve it" \
    "$JAOS" solve "$DATA/t4_int.mps" --cut-rounds 0 --cover-rounds 0 --mir-rounds 0 --cut-depth 0 --dive
[ "$(line_of objective)" = "objective 3.5" ] && [ "$(line_of cuts)" = "cuts 0" ] \
    && pass "to 3.5 with cuts 0" \
    || flunk "switched-off MIP: $(line_of objective) / $(line_of cuts)"
expect_exit 0 "and the rounding heuristic switches off" \
    "$JAOS" solve "$DATA/t4_int.mps" --no-heuristics
[ "$(line_of objective)" = "objective 3.5" ] \
    && [ "$(line_of heuristic_points)" = "heuristic_points 0" ] \
    && [ -n "$(line_of first_incumbent)" ] \
    && pass "to 3.5 with heuristic_points 0 and a first_incumbent line" \
    || flunk "no-heuristics MIP: $(line_of objective) / $(line_of heuristic_points)"
expect_exit 5 "a negative round count is a usage error" \
    "$JAOS" solve "$DATA/t4_int.mps" --cut-rounds -1
expect_exit 0 "cuts to depth 3 still solve it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --cover-rounds 0 --mir-rounds 0 --cut-depth 3
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "cut depth: $(line_of objective)"
expect_exit 5 "--cut-depth refuses a negative" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-depth -1
expect_exit 0 "a round of cover cuts still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --cover-rounds 1
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "cover rounds: $(line_of objective)"
expect_exit 0 "--clique-rounds 1 solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --cover-rounds 0 --mir-rounds 0 --clique-rounds 1
expect_exit 5 "--clique-rounds refuses a negative" \
    "$JAOS" solve "$DATA/nl_int.lp" --clique-rounds -1
expect_exit 0 "--zero-half-rounds 1 solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --cover-rounds 0 --mir-rounds 0 --clique-rounds 0 --zero-half-rounds 1
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "zero-half: $(line_of objective)"
expect_exit 0 "--flow-cover-rounds 1 solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --cover-rounds 0 --mir-rounds 0 --clique-rounds 0 --flow-cover-rounds 1
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "flow-cover: $(line_of objective)"
expect_exit 5 "--flow-cover-rounds refuses a negative" \
    "$JAOS" solve "$DATA/nl_int.lp" --flow-cover-rounds -1
"$JAOS" options | grep -q '^mip_flow_cover_rounds ' \
    && pass "jaos options lists mip_flow_cover_rounds" \
    || flunk "jaos options does not list mip_flow_cover_rounds"
expect_exit 0 "--hull-rounds 1 solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --cover-rounds 0 --mir-rounds 0 --clique-rounds 0 --hull-rounds 1
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "hull: $(line_of objective)"
expect_exit 5 "--hull-rounds refuses a negative" \
    "$JAOS" solve "$DATA/nl_int.lp" --hull-rounds -1
"$JAOS" options | grep -q '^mip_hull_rounds ' \
    && pass "jaos options lists mip_hull_rounds" \
    || flunk "jaos options does not list mip_hull_rounds"
expect_exit 0 "--period-rounds 1 solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --period-rounds 1
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "period: $(line_of objective)"
expect_exit 5 "--period-rounds refuses a negative" \
    "$JAOS" solve "$DATA/nl_int.lp" --period-rounds -1
"$JAOS" options | grep -q '^mip_period_rounds ' \
    && pass "jaos options lists mip_period_rounds" \
    || flunk "jaos options does not list mip_period_rounds"
if [ "$faulty" -eq 0 ]; then
    expect_exit 0 "--exact proves solve1.mps" \
        "$JAOS" solve "$DATA/solve1.mps" --exact
    [ -n "$(line_of objective_exact)" ] && pass "and prints objective_exact" \
        || flunk "--exact printed no objective_exact"
fi
if [ "$faulty" -eq 0 ]; then
    expect_exit 0 "--exact proves a MIP" \
        "$JAOS" solve "$DATA/mip_hull_stale.mps" --exact
    [ "$(line_of objective_exact)" = "objective_exact -62" ] \
        && pass "at -62" || flunk "--exact on a MIP: $(line_of objective_exact)"
fi
if [ "$faulty" -eq 0 ]; then
    for f in g_semi.lp g_sos.lp g_ind.mps; do
        expect_exit 0 "--exact proves $f" "$JAOS" solve "$DATA/$f"
        want=$(line_of objective)
        expect_exit 0 "over the rationals" "$JAOS" solve "$DATA/$f" --exact
        [ -n "$(line_of objective_exact)" ] \
            && [ "$(line_of objective)" = "$want" ] && pass "to $want" \
            || flunk "--exact on $f: $(line_of objective), not $want"
    done
    for f in g_semi.lp sos_line.lp ind_both_caps.lp ind_one_cap.lp \
             mip_hull_stale.mps tree_proof.lp; do
        "$JAOS" convert "$DATA/$f" "$tmp/tree.mps" > /dev/null
        "$JAOS" solve "$tmp/tree.mps" --exact --proof "$tmp/tree.proof" \
            > "$tmp/tree.out"
        grep -q '^proof_file ' "$tmp/tree.out" \
            && pass "--exact --proof writes the tree of $f" \
            || flunk "no tree proof of $f"
        expect_exit 0 "check judges it" \
            "$JAOS" check "$tmp/tree.mps" --proof "$tmp/tree.proof"
        [ "$(line_of proof)" = "proof holds" ] && pass "and it holds" \
            || flunk "check printed '$(line_of proof)'"
        if command -v python3 > /dev/null; then
            if python3 -I tools/proofcheck.py "$tmp/tree.mps" "$tmp/tree.proof" \
                > "$tmp/tree.py"; then
                pass "tools/proofcheck.py agrees: $(cat "$tmp/tree.py")"
            else
                flunk "tools/proofcheck.py: $(cat "$tmp/tree.py")"
            fi
        fi
    done
    expect_exit 0 "check still judges a tree proof of format 1" \
        "$JAOS" check "$DATA/tree_proof.lp" --proof "$DATA/tree_proof.tree"
    [ "$(line_of proof)" = "proof holds" ] && pass "and it holds" \
        || flunk "a format 1 tree: '$(line_of proof)'"
    grep -q '^proof tree 3$' "$tmp/tree.proof" && pass "new trees say format 3" \
        || flunk "the new tree's format is not 3"
    sed 's/^objective .*/objective 48/' "$tmp/tree.proof" > "$tmp/tree.bad"
    expect_exit 1 "check refuses a tree with another objective" \
        "$JAOS" check "$tmp/tree.mps" --proof "$tmp/tree.bad"
    [ -n "$(line_of at_line)" ] && pass "and names the line" \
        || flunk "no at_line for a broken tree"
fi
expect_exit 5 "--proof of a MIP needs --exact" \
    "$JAOS" solve "$DATA/tree_proof.lp" --proof "$tmp/tree.none"
if [ "$faulty" -eq 0 ]; then
    expect_exit 0 "--exact proves a mixed-integer quadratic program" \
        "$JAOS" solve "$DATA/miqp_small.lp" --exact --proof "$tmp/miqp.proof"
    [ "$(line_of objective_exact)" = "objective_exact 4/9" ] && pass "at 4/9" \
        || flunk "a quadratic objective: $(line_of objective_exact)"
    expect_exit 0 "and its tree holds" \
        "$JAOS" check "$DATA/miqp_small.lp" --proof "$tmp/miqp.proof"
    awk 'BEGIN { print "minimize\n obj:"
        for (j = 0; j < 750; j++) printf " - %.15g x%d\n", 0.5 + (j * 7919 % 1000) / 1013, j
        print " + ["
        for (j = 0; j < 750; j++) printf " + %.15g x%d ^ 2\n", j < 150 ? 4 + (j * 7907 % 1000) / 1019 : 1, j
        for (j = 1; j < 150; j++) printf " + %.15g x%d * x%d\n", 0.5 + (j * 7901 % 1000) / 1021, j - 1, j
        print " ] / 2\nsubject to\n c: x0 <= 100\nend" }' > "$tmp/chain.lp"
    expect_exit 4 "--opt exact_memory=1 stops a long exact proof" \
        "$JAOS" solve "$tmp/chain.lp" --exact --opt exact_memory=1
    expect_exit 0 "and 64 MiB let it through" \
        "$JAOS" solve "$tmp/chain.lp" --exact --opt exact_memory=64 \
        --proof "$tmp/chain.proof"
    expect_exit 4 "a proof past 100 limbs cannot be judged with 100" \
        "$JAOS" check "$tmp/chain.lp" --proof "$tmp/chain.proof" --opt exact_limbs=100
    expect_exit 0 "and is with 5000" \
        "$JAOS" check "$tmp/chain.lp" --proof "$tmp/chain.proof" --opt exact_limbs=5000
fi
if [ "$faulty" -eq 0 ]; then
    for f in g_cone g_qcp; do
        expect_exit 0 "--exact bounds the optimum of $f" \
            "$JAOS" solve "$DATA/$f.mps" --exact --proof "$tmp/$f.proof"
        [ -n "$(line_of objective_at_least)" ] &&
            [ -n "$(line_of objective_at_most)" ] \
            && pass "on both sides" || flunk "$f: no exact bounds"
        expect_exit 0 "and its proof holds" \
            "$JAOS" check "$DATA/$f.mps" --proof "$tmp/$f.proof"
        [ "$(line_of claims)" = "claims bounds" ] && pass "and claims bounds" \
            || flunk "$f: $(line_of claims)"
    done
    sed "s/^col x 3 /col x 4 /" "$tmp/g_cone.proof" > "$tmp/g_cone.bad"
    expect_exit 1 "check refuses bounds from another point" \
        "$JAOS" check "$DATA/g_cone.mps" --proof "$tmp/g_cone.bad"
fi
expect_exit 5 "--exact refuses cones beside integer columns" \
    "$JAOS" solve "$DATA/g_misocp.mps" --exact
"$JAOS" options | grep -q '^crossover true$' \
    && pass "jaos options lists crossover" \
    || flunk "jaos options does not list crossover"
if [ "$faulty" -eq 0 ]; then
    expect_exit 0 "pdlp keeps its point under --no-crossover" \
        "$JAOS" solve bench/instances/afiro.mps --algorithm pdlp --no-crossover --check
    [ "$(line_of primal_feasible)" = "primal_feasible yes" ] \
        && awk '/^objective /{f=1; exit !($2 < -464.75 && $2 > -464.76)} END{if (!f) exit 1}' <<<"$out" \
        && pass "and it is feasible at the optimum" \
        || flunk "pdlp without a crossover: $(line_of objective) / $(line_of primal_feasible)"
fi
"$JAOS" options | grep -q '^presolve true$' \
    && pass "jaos options lists presolve" \
    || flunk "jaos options does not list presolve"
"$JAOS" options | grep -q '^exact ' \
    && pass "jaos options lists exact" \
    || flunk "jaos options does not list exact"
if [ "$faulty" -eq 0 ]; then
    expect_exit 1 "--exact finds 0.1 + 0.2 = 0.3 infeasible in binary" \
        "$JAOS" solve "$DATA/lp_tenths.mps" --exact
    expect_exit 0 "--exact-decimal proves it" \
        "$JAOS" solve "$DATA/lp_tenths.mps" --exact --exact-decimal
    [ "$(line_of objective_exact)" = "objective_exact 3/10" ] \
        && pass "at 3/10" \
        || flunk "--exact-decimal: $(line_of objective_exact)"
    expect_exit 0 "verify --exact-decimal writes a proof" \
        "$JAOS" verify "$DATA/lp_tenths.mps" --exact-decimal \
        --proof "$tmp/tenths.proof"
    grep -qx 'data decimal' "$tmp/tenths.proof" \
        && pass "that says data decimal" \
        || flunk "the decimal proof does not say data decimal"
    expect_exit 0 "check reads the model as the proof says" \
        "$JAOS" check "$DATA/lp_tenths.mps" --proof "$tmp/tenths.proof"
fi
"$JAOS" options | grep -q '^exact_decimal ' \
    && pass "jaos options lists exact_decimal" \
    || flunk "jaos options does not list exact_decimal"
expect_exit 5 "--zero-half-rounds refuses a negative" \
    "$JAOS" solve "$DATA/nl_int.lp" --zero-half-rounds -1
"$JAOS" options | grep -q '^mip_zero_half_rounds ' \
    && pass "jaos options lists mip_zero_half_rounds" \
    || flunk "jaos options does not list mip_zero_half_rounds"
expect_exit 5 "--cover-rounds refuses a negative" \
    "$JAOS" solve "$DATA/nl_int.lp" --cover-rounds -1
expect_exit 0 "a node cut cap still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --cut-depth 2 --node-cut-cap 1
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "node cut cap: $(line_of objective)"
expect_exit 5 "--node-cut-cap refuses a negative" \
    "$JAOS" solve "$DATA/nl_int.lp" --node-cut-cap -1
expect_exit 0 "a cut stall still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 3 --cover-rounds 0 --mir-rounds 0 --cut-depth 0 --cut-stall 0.01
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "cut stall: $(line_of objective)"
expect_exit 5 "--cut-stall refuses a negative" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-stall -1
expect_exit 0 "a node cut stall still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --cover-rounds 0 --mir-rounds 0 --cut-depth 3 --node-cut-stall 0.01
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "node cut stall: $(line_of objective)"
expect_exit 5 "--node-cut-stall refuses a word" \
    "$JAOS" solve "$DATA/nl_int.lp" --node-cut-stall some
expect_exit 0 "root cuts that may leave still solve it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 1 --cover-rounds 0 --mir-rounds 0 --cut-depth 0 --root-cut-drop
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "root cut drop: $(line_of objective)"
expect_exit 0 "and kept by name" \
    "$JAOS" solve "$DATA/nl_int.lp" --no-root-cut-drop
expect_exit 0 "lifted covers still solve it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --mir-rounds 0 --cover-rounds 1 --cover-lift
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "cover lift: $(line_of objective)"
expect_exit 0 "and the extended cover by name" \
    "$JAOS" solve "$DATA/nl_int.lp" --no-cover-lift
expect_exit 0 "a round of MIR cuts still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --cover-rounds 0 --mir-rounds 0 --cut-depth 0 --mir-rounds 1
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "mir rounds: $(line_of objective)"
expect_exit 5 "--mir-rounds refuses a negative" \
    "$JAOS" solve "$DATA/nl_int.lp" --mir-rounds -1
expect_exit 0 "a backtracking dive still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --cover-rounds 0 --mir-rounds 0 --cut-depth 0 --dive --dive-backtrack 2
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "dive backtrack: $(line_of objective)"
expect_exit 5 "--dive-backtrack refuses a negative" \
    "$JAOS" solve "$DATA/nl_int.lp" --dive --dive-backtrack -1
expect_exit 0 "MIR cuts at the nodes still solve it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --cover-rounds 0 --mir-rounds 0 --cut-depth 3 --node-mir
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "node mir: $(line_of objective)"
expect_exit 0 "and the Gomory round alone by name" \
    "$JAOS" solve "$DATA/nl_int.lp" --no-node-mir
expect_exit 0 "a thin slab of general integers closes on a reduced basis" \
    "$JAOS" solve "$DATA/lattice_slab.lp" --log progress
[ "$(line_of objective)" = "objective 426" ] && pass "to 426" \
    || flunk "lattice: $(line_of objective)"
printf '%s\n' "$err" | grep -q "^lattice: after [0-9]* nodes the tree starts again on 6 integer combinations" \
    && pass "after some nodes over the columns" \
    || flunk "no lattice line in the log"
expect_exit 0 "and --no-lattice closes it over the columns" \
    "$JAOS" solve "$DATA/lattice_slab.lp" --log progress --no-lattice
[ "$(line_of objective)" = "objective 426" ] && pass "to 426" \
    || flunk "no lattice: $(line_of objective)"
printf '%s\n' "$err" | grep -q "^lattice:" \
    && flunk "--no-lattice still reformulated" \
    || pass "with no lattice line"
"$JAOS" options | grep -q '^mip_zi_round true$' \
    && pass "options lists mip_zi_round, on" \
    || flunk "options: no mip_zi_round true"
expect_exit 0 "ZI rounding finds incumbents on the knapsack" \
    "$JAOS" solve "$DATA/zi_knapsack.lp" --log progress --zi-round
[ "$(line_of objective)" = "objective -767" ] && pass "to -767" \
    || flunk "zi: $(line_of objective)"
printf '%s\n' "$err" | grep -q "^node 2: incumbent -767 by ZI rounding" \
    && pass "at node 2" \
    || flunk "no ZI incumbent at node 2"
expect_exit 0 "and --no-zi-round solves it without" \
    "$JAOS" solve "$DATA/zi_knapsack.lp" --log progress --no-zi-round
[ "$(line_of objective)" = "objective -767" ] && pass "to -767" \
    || flunk "no zi: $(line_of objective)"
printf '%s\n' "$err" | grep -q "ZI rounding" \
    && flunk "--no-zi-round still ran ZI rounding" \
    || pass "with no ZI line"
expect_exit 0 "a dive bounded by the gap still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --cover-rounds 0 --mir-rounds 0 --cut-depth 0 --dive --dive-gap 0.1
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "dive gap: $(line_of objective)"
expect_exit 5 "--dive-gap refuses a negative" \
    "$JAOS" solve "$DATA/nl_int.lp" --dive --dive-gap -1
expect_exit 0 "an aggregated MIR round still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --cover-rounds 0 --cut-depth 0 --mir-rounds 2 --mir-aggregate 2
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "mir aggregate: $(line_of objective)"
expect_exit 5 "--mir-aggregate refuses a negative" \
    "$JAOS" solve "$DATA/nl_int.lp" --mir-aggregate -1
expect_exit 0 "the dive heuristic still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --cover-rounds 0 --mir-rounds 0 --cut-depth 0 --no-heuristics --dive-heuristic 5
[ "$(line_of objective)" = "objective 3" ] \
    && [ "$(line_of first_incumbent)" = "first_incumbent 1" ] \
    && pass "to 3 with the first incumbent at the root" \
    || flunk "dive heuristic: $(line_of objective) / $(line_of first_incumbent)"
expect_exit 5 "--dive-heuristic refuses a negative" \
    "$JAOS" solve "$DATA/nl_int.lp" --dive-heuristic -1
expect_exit 0 "a dive at every node still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --cover-rounds 0 --mir-rounds 0 --cut-depth 0 --no-heuristics --dive-heuristic 5 --dive-heuristic-depth 20
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "dive heuristic depth: $(line_of objective)"
expect_exit 5 "--dive-heuristic-depth refuses a negative" \
    "$JAOS" solve "$DATA/nl_int.lp" --dive-heuristic-depth -1
expect_exit 0 "RINS still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --cover-rounds 0 --mir-rounds 0 --cut-depth 0 --dive-heuristic 0 --rins 10
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "rins: $(line_of objective)"
expect_exit 5 "--rins refuses a negative" \
    "$JAOS" solve "$DATA/nl_int.lp" --rins -1
expect_exit 0 "local branching still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --cover-rounds 0 --mir-rounds 0 --cut-depth 0 --dive-heuristic 0 --local-branching 3
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "local branching: $(line_of objective)"
expect_exit 5 "--local-branching refuses a negative" \
    "$JAOS" solve "$DATA/nl_int.lp" --local-branching -1
expect_exit 0 "the bound order still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --node-select bound
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "node select: $(line_of objective)"
expect_exit 0 "rounds of four nodes on two threads still solve it" \
    "$JAOS" solve "$DATA/nl_int.lp" --tree-batch 4 --threads 2
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "tree batch: $(line_of objective)"
expect_exit 5 "--node-select refuses another word" \
    "$JAOS" solve "$DATA/nl_int.lp" --node-select depth
expect_exit 0 "a restart still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --restart
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "restart: $(line_of objective)"
expect_exit 0 "a dive bounded by the degradation still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --dive --dive-degrade 0.01
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "dive degrade: $(line_of objective)"
expect_exit 5 "--dive-degrade refuses a negative" \
    "$JAOS" solve "$DATA/nl_int.lp" --dive --dive-degrade -1
expect_exit 0 "the feasibility pump still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --cover-rounds 0 --mir-rounds 0 --cut-depth 0 --no-heuristics --dive-heuristic 0 --feaspump 5
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "feaspump: $(line_of objective)"
expect_exit 5 "--feaspump refuses a negative" \
    "$JAOS" solve "$DATA/nl_int.lp" --feaspump -1
expect_exit 0 "the general pump still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --cover-rounds 0 --mir-rounds 0 --cut-depth 0 --no-heuristics --dive-heuristic 0 --feaspump 5 --pump-general 1
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "pump general: $(line_of objective)"
expect_exit 0 "the objective pump still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --cover-rounds 0 --mir-rounds 0 --cut-depth 0 --no-heuristics --dive-heuristic 0 --feaspump 5 --pump-obj 0.9
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "pump obj: $(line_of objective)"
expect_exit 5 "--pump-general refuses 2" \
    "$JAOS" solve "$DATA/nl_int.lp" --pump-general 2
expect_exit 5 "--pump-obj refuses 1" \
    "$JAOS" solve "$DATA/nl_int.lp" --pump-obj 1
expect_exit 0 "the pump past the guard still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --cover-rounds 0 --mir-rounds 0 --cut-depth 0 --feaspump 5 --pump-always
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "pump always: $(line_of objective)"
expect_exit 0 "reduced-cost fixing still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --cover-rounds 0 --mir-rounds 0 --cut-depth 0 --rcfix
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "rcfix: $(line_of objective)"
expect_exit 0 "propagation still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --cover-rounds 0 --mir-rounds 0 --cut-depth 0 --propagate 4
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "propagate: $(line_of objective)"
expect_exit 0 "every one of the three off still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --propagate 0 --no-rcfix --no-pump-always
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "propagate off: $(line_of objective)"
expect_exit 0 "--no-tighten still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --no-tighten
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "no-tighten: $(line_of objective)"
expect_exit 0 "--tighten is accepted" \
    "$JAOS" solve "$DATA/nl_int.lp" --tighten
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "tighten: $(line_of objective)"
"$JAOS" options | grep -q '^mip_tighten ' \
    && pass "jaos options lists mip_tighten" \
    || flunk "jaos options does not list mip_tighten"
"$JAOS" solve "$DATA/mp_path.lp" --log summary 2>"$tmp/mplog" >"$tmp/mpout"
grep -q '^MIP presolve: .* substituted out by an equality row' "$tmp/mplog" \
    && awk '/^objective /{f=1; exit !($2 > 4.4999999 && $2 < 4.5000001)} END{if (!f) exit 1}' "$tmp/mpout" \
    && pass "the MIP presolve substitutes the path's two middle flows" \
    || flunk "MIP presolve: $(grep -h 'MIP presolve\|^objective' "$tmp/mplog" "$tmp/mpout")"
"$JAOS" solve "$DATA/mp_path.lp" --no-mip-presolve --log summary 2>"$tmp/mplog" >"$tmp/mpout"
! grep -q 'MIP presolve' "$tmp/mplog" \
    && awk '/^objective /{f=1; exit !($2 > 4.4999999 && $2 < 4.5000001)} END{if (!f) exit 1}' "$tmp/mpout" \
    && pass "--no-mip-presolve solves it whole" \
    || flunk "no-mip-presolve: $(grep -h 'MIP presolve\|^objective' "$tmp/mplog" "$tmp/mpout")"
expect_exit 0 "--mip-presolve is accepted" \
    "$JAOS" solve "$DATA/mp_path.lp" --mip-presolve
far=$(awk '{ h = int($1 / 2); print (h > 60 ? h : 60) }' /proc/uptime 2>/dev/null)
[ -n "$far" ] || far=60
"$JAOS" solve "$DATA/mp_path.lp" --threads 1 | grep -v '^time ' >"$tmp/far0"
for lim in 1e6 "$far"; do
    "$JAOS" solve "$DATA/mp_path.lp" --threads 1 --time-limit "$lim" \
        | grep -v '^time ' >"$tmp/far1"
    grep -q '^status optimal' "$tmp/far0" && cmp -s "$tmp/far0" "$tmp/far1" \
        && pass "a time limit of $lim s it never reaches leaves the MIP's report as it was" \
        || flunk "a time limit of $lim s moved the MIP: $(diff "$tmp/far0" "$tmp/far1" | tr '\n' ' ')"
done
"$JAOS" options | grep -q '^mip_presolve ' \
    && pass "jaos options lists mip_presolve" \
    || flunk "jaos options does not list mip_presolve"
expect_exit 0 "--no-probing still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --no-probing
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "no-probing: $(line_of objective)"
expect_exit 0 "--probing is accepted" \
    "$JAOS" solve "$DATA/nl_int.lp" --probing
"$JAOS" options | grep -q '^mip_probing ' \
    && pass "jaos options lists mip_probing" \
    || flunk "jaos options does not list mip_probing"
expect_exit 0 "--probing-cap is accepted" \
    "$JAOS" solve "$DATA/nl_int.lp" --probing --probing-cap 0.5
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "probing-cap: $(line_of objective)"
expect_exit 5 "--probing-cap refuses a negative" \
    "$JAOS" solve "$DATA/nl_int.lp" --probing-cap -1
"$JAOS" options | grep -q '^mip_probing_cap ' \
    && pass "jaos options lists mip_probing_cap" \
    || flunk "jaos options does not list mip_probing_cap"
expect_exit 0 "--threads 1 is accepted" \
    "$JAOS" solve "$DATA/nl_int.lp" --threads 1
expect_exit 0 "--threads 3 is accepted" \
    "$JAOS" solve "$DATA/nl_int.lp" --threads 3
expect_exit 0 "--threads 0 takes every core" \
    "$JAOS" solve "$DATA/nl_int.lp" --threads 0
expect_exit 5 "--threads -1 is refused" \
    "$JAOS" solve "$DATA/nl_int.lp" --threads -1
"$JAOS" options --opt threads=0 | grep -Eq '^threads [1-9][0-9]*$' \
    && pass "the threads option 0 reads back as the core count" \
    || flunk "threads=0 reads back as $("$JAOS" options --opt threads=0 | grep '^threads ')"
[ "$("$JAOS" options | grep '^threads ')" = \
  "$("$JAOS" options --opt threads=0 | grep '^threads ')" ] \
    && pass "the thread count is every core by default" \
    || flunk "the default thread count reads $("$JAOS" options | grep '^threads ')"
expect_exit 0 "a MIP on one thread" \
    "$JAOS" solve "$DATA/mip_hull_stale.mps" --threads 1
mip_one="$(line_of objective) $(line_of work_units) $(line_of nodes)"
expect_exit 0 "and on three threads" \
    "$JAOS" solve "$DATA/mip_hull_stale.mps" --threads 3
[ "$(line_of objective) $(line_of work_units) $(line_of nodes)" = "$mip_one" ] \
    && pass "gives the same objective, work units and nodes" \
    || flunk "three threads: $(line_of objective) $(line_of work_units) $(line_of nodes) against $mip_one"
for f in mip_hull_stale.mps g_sos.mps; do
    expect_exit 0 "$f in rounds of eight nodes on one thread" \
        "$JAOS" solve "$DATA/$f" --tree-batch 8 --no-mip-presolve --threads 1 --log summary
    round_one="$(line_of status) $(line_of objective) $(line_of work_units) $(line_of nodes) $(line_of bound)"
    round_log=$(printf '%s\n' "$err" | grep 'rounds of up to 8 nodes')
    [ -n "$round_log" ] \
        && pass "the summary counts the rounds" \
        || flunk "no rounds line in the summary of $f"
    expect_exit 0 "and on four threads" \
        "$JAOS" solve "$DATA/$f" --tree-batch 8 --no-mip-presolve --threads 4 --log summary
    [ "$(line_of status) $(line_of objective) $(line_of work_units) $(line_of nodes) $(line_of bound)" = "$round_one" ] \
        && [ "$(printf '%s\n' "$err" | grep 'rounds of up to 8 nodes')" = "$round_log" ] \
        && pass "gives the same answer, work units, nodes, bound and rounds" \
        || flunk "four threads: $(line_of objective) $(line_of work_units) $(line_of nodes) against $round_one"
done
expect_exit 0 "--algorithm concurrent on one thread" \
    "$JAOS" solve "$DATA/solve1.mps" --algorithm concurrent --threads 1
conc_one="$(line_of objective) $(line_of work_units)"
expect_exit 0 "and on three threads" \
    "$JAOS" solve "$DATA/solve1.mps" --algorithm concurrent --threads 3
[ "$(line_of objective) $(line_of work_units)" = "$conc_one" ] \
    && pass "gives the same objective and the same work units" \
    || flunk "three threads: $(line_of objective) $(line_of work_units) against $conc_one"
"$JAOS" options | grep -q '^threads ' \
    && pass "jaos options lists threads" \
    || flunk "jaos options does not list threads"
expect_exit 0 "an .nl file is read by its extension" \
    "$JAOS" solve "$DATA/t_lin.nl"
[ "$(line_of objective)" = "objective -4" ] && pass "to -4" \
    || flunk "nl: $(line_of objective)"
expect_exit 5 "an .nl body JAOS does not read is refused" \
    "$JAOS" solve "$DATA/e_nl_log.nl"
expect_exit 5 "a bilinear .nl row reads and the solve refuses it" \
    "$JAOS" solve "$DATA/e_nonlin.nl"
expect_exit 0 "an .nl quadratic objective reads and solves" \
    "$JAOS" solve "$DATA/t_quad.nl"
[ "$(line_of objective)" = "objective 0" ] && pass "to 0" \
    || flunk "nl quadratic objective: $(line_of objective)"
expect_exit 0 "an .nl sqrt of a sum of squares reads as a cone and solves" \
    "$JAOS" solve "$DATA/t_nl_norm.nl"
case "$(line_of objective)" in
    "objective 1.41421356"*) pass "to sqrt 2" ;;
    *) flunk "nl norm row: $(line_of objective)" ;;
esac
expect_exit 0 "an .nl sum of squares over a linear form solves" \
    "$JAOS" solve "$DATA/t_nl_ratio.nl"
case "$(line_of objective)" in
    "objective 1"|"objective 0.99999999"*|"objective 1.00000000"*) pass "to 1" ;;
    *) flunk "nl ratio row: $(line_of objective)" ;;
esac
expect_exit 5 "an .nl body with exp is refused by name" \
    "$JAOS" solve "$DATA/e_nl_exp.nl"
case "$err" in
    *"o44 (exp)"*) pass "and the message names the operator" ;;
    *) flunk "the exp refusal said '$err'" ;;
esac
expect_exit 5 "an .nl norm on a row's lower side is refused" \
    "$JAOS" solve "$DATA/e_nl_side.nl"
case "$err" in
    *"not a convex set"*) pass "and the message says why" ;;
    *) flunk "the lower-side refusal said '$err'" ;;
esac
cp "$DATA/t_nl_soc.nl" "$tmp/ampsoc.nl"
expect_exit 0 "jaos STUB -AMPL solves a row that reads as a cone" \
    "$JAOS" "$tmp/ampsoc" -AMPL
[ "$(sed -n '8,11p' "$tmp/ampsoc.sol" | tr '\n' ' ')" = "2 2 3 3 " ] \
    && [ "$(tail -1 "$tmp/ampsoc.sol")" = "objno 0 0" ] \
    && pass "and STUB.sol gives a dual for each of the file's rows" \
    || flunk "ampsoc.sol: $(tr '\n' ' ' < "$tmp/ampsoc.sol")"
cp "$DATA/t_ampl_lp.nl" "$tmp/amp.nl"
expect_exit 0 "jaos STUB -AMPL solves STUB.nl for AMPL" \
    "$JAOS" "$tmp/amp" -AMPL
[ "$(head -1 "$tmp/amp.sol")" = "JAOS $("$JAOS" --version): optimal; objective -7" ] \
    && [ "$(tail -1 "$tmp/amp.sol")" = "objno 0 0" ] \
    && [ "$(sed -n '3,16p' "$tmp/amp.sol" | tr '\n' ' ')" = "Options 3 1 1 0 3 3 2 2 0 0 -2 4 1 " ] \
    && pass "and writes STUB.sol with the options, duals and values" \
    || flunk "amp.sol: $(tr '\n' ' ' < "$tmp/amp.sol")"
rm -f "$tmp/amp.sol"
expect_exit 0 "a stub given with its .nl is the same stub" \
    env jaos_options="work_limit 1" "$JAOS" "$tmp/amp.nl" -AMPL
[ "$(tail -1 "$tmp/amp.sol")" = "objno 0 401" ] \
    && [ "$(sed -n '8,11p' "$tmp/amp.sol" | tr '\n' ' ')" = "3 0 2 0 " ] \
    && pass "and \$jaos_options sets the work limit that stops it" \
    || flunk "amp.sol under work_limit 1: $(tr '\n' ' ' < "$tmp/amp.sol")"
expect_exit 0 "a command-line option after -AMPL overrides it" \
    env jaos_options="work_limit=1" "$JAOS" "$tmp/amp" -AMPL WORK_LIMIT=0
[ "$(tail -1 "$tmp/amp.sol")" = "objno 0 0" ] \
    && pass "and the solve finishes" \
    || flunk "amp.sol with the override: $(tail -1 "$tmp/amp.sol")"
expect_exit 0 "an unknown option is reported in STUB.sol" \
    env jaos_options="nosuch=1" "$JAOS" "$tmp/amp" -AMPL
grep -q "nosuch" "$tmp/amp.sol" && [ "$(tail -1 "$tmp/amp.sol")" = "objno 0 500" ] \
    && pass "with AMPL's failure code" \
    || flunk "amp.sol with nosuch: $(tr '\n' ' ' < "$tmp/amp.sol")"
cp "$DATA/e_nl_log.nl" "$tmp/ampnl.nl"
expect_exit 0 "a file the reader refuses is reported in STUB.sol" \
    "$JAOS" "$tmp/ampnl" -AMPL
grep -q "cannot read" "$tmp/ampnl.sol" \
    && [ "$(tail -1 "$tmp/ampnl.sol")" = "objno 0 500" ] \
    && [ "$(sed -n '8,11p' "$tmp/ampnl.sol" | tr '\n' ' ')" = "1 0 2 0 " ] \
    && pass "with the file's counts, no values and the failure code" \
    || flunk "ampnl.sol: $(tr '\n' ' ' < "$tmp/ampnl.sol")"
expect_exit 0 "--no-orbital still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --no-orbital
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "no-orbital: $(line_of objective)"
expect_exit 0 "--orbital is accepted" \
    "$JAOS" solve "$DATA/nl_int.lp" --orbital
"$JAOS" options | grep -q '^mip_orbital ' \
    && pass "jaos options lists mip_orbital" \
    || flunk "jaos options does not list mip_orbital"
expect_exit 0 "--no-symmetry still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --no-symmetry
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "no-symmetry: $(line_of objective)"
expect_exit 0 "--symmetry is accepted" \
    "$JAOS" solve "$DATA/nl_int.lp" --symmetry
[ -n "$(line_of symmetry_orbits)" ] && pass "and reports the orbits" \
    || flunk "no symmetry_orbits line"
"$JAOS" options | grep -q '^mip_symmetry ' \
    && pass "jaos options lists mip_symmetry" \
    || flunk "jaos options does not list mip_symmetry"
expect_exit 0 "--no-conflicts still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --no-conflicts
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "no-conflicts: $(line_of objective)"
expect_exit 0 "--conflicts is accepted" \
    "$JAOS" solve "$DATA/nl_int.lp" --conflicts
"$JAOS" options | grep -q '^mip_conflicts ' \
    && pass "jaos options lists mip_conflicts" \
    || flunk "jaos options does not list mip_conflicts"
expect_exit 0 "--dual-proofs 0 still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --dual-proofs 0
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "dual-proofs 0: $(line_of objective)"
expect_exit 0 "--dual-proofs 5 still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --dual-proofs 5
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "dual-proofs 5: $(line_of objective)"
expect_exit 5 "--dual-proofs refuses a negative" \
    "$JAOS" solve "$DATA/nl_int.lp" --dual-proofs -1
"$JAOS" options | grep -q '^mip_dual_proofs ' \
    && pass "jaos options lists mip_dual_proofs" \
    || flunk "jaos options does not list mip_dual_proofs"
expect_exit 0 "--no-clique-fix still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --no-clique-fix
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "no-clique-fix: $(line_of objective)"
expect_exit 0 "--clique-fix is accepted" \
    "$JAOS" solve "$DATA/nl_int.lp" --clique-fix
"$JAOS" options | grep -q '^mip_clique_fix ' \
    && pass "jaos options lists mip_clique_fix" \
    || flunk "jaos options does not list mip_clique_fix"
expect_exit 0 "propagation at the root alone still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --cover-rounds 0 --mir-rounds 0 --cut-depth 0 --propagate 4 --propagate-depth 0
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "propagate depth: $(line_of objective)"
expect_exit 5 "--propagate refuses a negative" \
    "$JAOS" solve "$DATA/nl_int.lp" --propagate -1
expect_exit 0 "slack cuts kept still solve it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --cover-rounds 0 --mir-rounds 0 --cut-depth 2 --no-cut-drop
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "no-cut-drop: $(line_of objective)"
expect_exit 0 "probing at the root only still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --cover-rounds 0 --mir-rounds 0 --cut-depth 0 --reliability 1 --probe-depth 0
[ "$(line_of objective)" = "objective 3" ] && [ -z "$(line_of pool_points)" ] \
    && pass "to 3 with no pool line" \
    || flunk "probe depth: $(line_of objective) / $(line_of pool_points)"
expect_exit 5 "--probe-depth refuses a negative" \
    "$JAOS" solve "$DATA/nl_int.lp" --probe-depth -1
expect_exit 0 "a pool of two still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --cover-rounds 0 --mir-rounds 0 --cut-depth 0 --pool-size 2
[ "$(line_of objective)" = "objective 3" ] && [ -n "$(line_of pool_points)" ] \
    && [ "$(line_of pool_points)" != "pool_points 0" ] \
    && pass "to 3 with a pool_points line" \
    || flunk "pool: $(line_of objective) / $(line_of pool_points)"
expect_exit 5 "--pool-size refuses zero" \
    "$JAOS" solve "$DATA/nl_int.lp" --pool-size 0
rm -f "$tmp"/pl-*.pt
expect_exit 0 "--pool-out writes the pool" \
    "$JAOS" solve "$DATA/nl_int.lp" --pool-size 2 --pool-out "$tmp/pl"
[ -n "$(line_of pool_files)" ] && pass "and says how many" \
    || flunk "no pool_files line"
[ "$(ls "$tmp"/pl-*.pt 2>/dev/null | wc -l)" \
  -eq "$(line_of pool_files | cut -d' ' -f2)" ] \
    && pass "and the count matches the files" \
    || flunk "pool_files says $(line_of pool_files), files: $(ls "$tmp"/pl-*.pt 2>/dev/null | wc -l)"
expect_exit 0 "and the best one checks out" \
    "$JAOS" check "$DATA/nl_int.lp" --point "$tmp/pl-0.pt"
[ "$(line_of primal_feasible)" = "primal_feasible yes" ] \
    && pass "as a feasible point" \
    || flunk "the pool point printed '$(line_of primal_feasible)'"
rm -f "$tmp"/lp-*.pt
expect_exit 0 "--pool-out on an LP writes nothing" \
    "$JAOS" solve "$DATA/solve1.mps" --pool-out "$tmp/lp"
[ -z "$(ls "$tmp"/lp-*.pt 2>/dev/null)" ] && pass "and leaves no files" \
    || flunk "an LP wrote pool files"
[ -n "$err" ] && pass "and says why on stderr" || flunk "no message on stderr"
expect_exit 3 "a node limit stops the tree" \
    "$JAOS" solve "$DATA/nl_step.lp" --no-mip-presolve --cut-rounds 0 --cover-rounds 0 --mir-rounds 0 --cut-depth 0 --node-limit 1
[ "$(line_of status)" = "status node_limit" ] && [ "$(line_of nodes)" = "nodes 1" ] \
    && [ "$(line_of first_incumbent)" = "first_incumbent 1" ] \
    && [ -n "$(line_of incumbent)" ] \
    && pass "as node_limit after one node with an incumbent" \
    || flunk "node limit: $(line_of status) / $(line_of nodes) / $(line_of first_incumbent) / $(line_of incumbent)"
expect_exit 5 "--node-limit refuses zero" \
    "$JAOS" solve "$DATA/nl_int.lp" --node-limit 0
expect_exit 0 "most-fractional branching still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --cover-rounds 0 --mir-rounds 0 --cut-depth 0 --branching most-fractional
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "most-fractional: $(line_of objective)"
expect_exit 0 "and pseudocost branching by name" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --cover-rounds 0 --mir-rounds 0 --cut-depth 0 --branching pseudocost
expect_exit 5 "--branching refuses an unknown rule" \
    "$JAOS" solve "$DATA/nl_int.lp" --branching random
expect_exit 0 "stats counts the SOS sets" \
    "$JAOS" stats "$DATA/g_sos.lp"
[ "$(line_of sos_sets)" = "sos_sets 2" ] && pass "two of them" || flunk "stats sos: $(line_of sos_sets)"
expect_exit 0 "stats counts semi-continuous columns and indicator rows" \
    "$JAOS" stats "$DATA/g_ind.lp"
[ "$(line_of indicator_rows)" = "indicator_rows 1" ] && [ "$(line_of semicontinuous_columns)" = "semicontinuous_columns 0" ] \
    && pass "one row, no column" || flunk "stats ind: $(line_of indicator_rows)"
expect_exit 0 "options prints every option" \
    "$JAOS" options
[ "$(line_of mip_cut_rounds)" = "mip_cut_rounds 1" ] && pass "with its default" \
    || flunk "options: $(line_of mip_cut_rounds)"
[ "$(printf '%s\n' "$out" | wc -l)" -gt 40 ] && pass "all of them" || flunk "options: too few lines"
expect_exit 0 "options reflects --opt" \
    "$JAOS" options --opt mip_cut_rounds=7 --opt algorithm=primal
[ "$(line_of mip_cut_rounds)" = "mip_cut_rounds 7" ] && [ "$(line_of algorithm)" = "algorithm primal" ] \
    && pass "in its lines" || flunk "options --opt: $(line_of algorithm)"
printf '%s\n' "$out" > "$tmp/saved.txt"
expect_exit 0 "and --params reads what options printed" \
    "$JAOS" options --params "$tmp/saved.txt"
[ "$(line_of algorithm)" = "algorithm primal" ] && pass "back unchanged" \
    || flunk "options round trip: $(line_of algorithm)"
expect_exit 5 "options refuses an unknown option" \
    "$JAOS" options --opt nonsense=1
expect_exit 0 "--opt sets options by name" \
    "$JAOS" solve "$DATA/g_int.lp" --opt mip_cut_rounds=0 --opt mip_heuristics=false --opt algorithm=dual
[ "$(line_of objective)" = "objective 2" ] && pass "and the answer stands" \
    || flunk "--opt: $(line_of objective)"
expect_exit 5 "--opt refuses an unknown option" \
    "$JAOS" solve "$DATA/g_int.lp" --opt nonsense=1
expect_exit 5 "--opt refuses a value of the wrong kind" \
    "$JAOS" solve "$DATA/g_int.lp" --opt mip_cut_rounds=many
expect_exit 5 "--opt refuses a node selection rule out of range" \
    "$JAOS" options --opt mip_node_select=4
printf '%s\n' "$err" | grep -q "node selection rule must be 0" && pass "and says why" \
    || flunk "mip_node_select=4: $err"
expect_exit 5 "--opt wants NAME=VALUE" \
    "$JAOS" solve "$DATA/g_int.lp" --opt mip_cut_rounds
printf 'mip_cut_rounds 0\n# a comment\nalgorithm = primal\n' > "$tmp/opts.txt"
expect_exit 0 "--params reads a file of options" \
    "$JAOS" solve "$DATA/g_int.lp" --params "$tmp/opts.txt"
printf 'mip_cut_rounds zero\n' > "$tmp/bad.txt"
expect_exit 5 "--params names the bad line" \
    "$JAOS" solve "$DATA/g_int.lp" --params "$tmp/bad.txt"
expect_exit 0 "check --point takes a SCIP solution file" \
    "$JAOS" check "$DATA/g1.lp" --point "$DATA/sol_scip.sol"
expect_exit 0 "and a HiGHS one with its duals" \
    "$JAOS" check "$DATA/g1.lp" --point "$DATA/sol_highs.sol" --duals "$DATA/sol_highs.sol"
expect_exit 0 "an indicator LP file solves through the tree" \
    "$JAOS" solve "$DATA/g_ind.lp"
[ "$(line_of objective)" = "objective 10" ] && pass "to 10, the row switched off" \
    || flunk "indicator: $(line_of objective)"
expect_exit 0 "an LP file as other tools write it solves" \
    "$JAOS" solve "$DATA/g_other_writers.lp"
[ "$(line_of objective)" = "objective 6.7999999999999998" ] && pass "to 6.8" \
    || flunk "other writers: $(line_of objective)"
expect_exit 0 "an LP file with no Subject To solves" \
    "$JAOS" solve "$DATA/g_no_rows.lp"
expect_exit 0 "an SOS2 LP file solves through the tree" \
    "$JAOS" solve "$DATA/g_sos.lp"
[ "$(line_of objective)" = "objective 2" ] && pass "to 2, two adjacent members" \
    || flunk "sos: $(line_of objective)"
expect_exit 0 "a semi-continuous LP file solves through the tree" \
    "$JAOS" solve "$DATA/g_semi.lp"
[ "$(line_of objective)" = "objective 2" ] && pass "to 2, the floor of x" \
    || flunk "semi-continuous: $(line_of objective)"
expect_exit 0 "--algorithm dual solves an LP" \
    "$JAOS" solve "$DATA/solve1.mps" --algorithm dual
dual_obj="$(line_of objective)"
expect_exit 0 "--algorithm primal solves it too" \
    "$JAOS" solve "$DATA/solve1.mps" --algorithm primal
[ "$(line_of objective)" = "$dual_obj" ] && pass "to the same objective" \
    || flunk "primal: $(line_of objective) against $dual_obj"
expect_exit 0 "--algorithm barrier solves it as well" \
    "$JAOS" solve "$DATA/solve1.mps" --algorithm barrier
[ "$(line_of objective)" = "$dual_obj" ] && pass "to the same objective" \
    || flunk "barrier: $(line_of objective) against $dual_obj"
expect_exit 0 "--algorithm concurrent solves it as well" \
    "$JAOS" solve "$DATA/solve1.mps" --algorithm concurrent
[ "$(line_of objective)" = "$dual_obj" ] && pass "to the same objective" \
    || flunk "concurrent: $(line_of objective) against $dual_obj"
expect_exit 5 "--algorithm concurrent refuses a quadratic objective" \
    "$JAOS" solve "$DATA/g_quad.lp" --algorithm concurrent
expect_exit 5 "--algorithm needs a name it knows" \
    "$JAOS" solve "$DATA/solve1.mps" --algorithm sideways
expect_exit 0 "a separable QP in LP format solves through the barrier" \
    "$JAOS" solve "$DATA/g_quad.lp"
case "$(line_of objective)" in
    "objective 4"|"objective 4.0000"*|"objective 3.9999"*) pass "to objective 4" ;;
    *) flunk "QP objective '$(line_of objective)'" ;;
esac
expect_exit 0 "a mixed-integer QP solves through the tree" \
    "$JAOS" solve "$DATA/g_miqp.lp"
case "$(line_of objective)" in
    "objective -8"|"objective -8.0000"*|"objective -7.9999"*) pass "to objective -8" ;;
    *) flunk "MIQP objective '$(line_of objective)'" ;;
esac
expect_exit 0 "a mixed-integer QP's root rounds and solves for the rest" \
    "$JAOS" solve "$DATA/g_miqp_round.lp" --log progress
case "$(line_of objective)" in
    "objective 0.5700000"*|"objective 0.5699999"*) pass "to objective 0.57" ;;
    *) flunk "rounded MIQP objective '$(line_of objective)'" ;;
esac
printf '%s\n' "$err" | grep -q "by the relaxation rounded and the rest solved" \
    && pass "with its incumbent from that solve" \
    || flunk "no incumbent from the rounded relaxation in the log"
expect_exit 0 "and --no-heuristics solves it without that solve" \
    "$JAOS" solve "$DATA/g_miqp_round.lp" --log progress --no-heuristics
printf '%s\n' "$err" | grep -q "by the relaxation rounded" \
    && flunk "--no-heuristics still rounded the relaxation" \
    || pass "so the log has no such incumbent"
expect_exit 0 "a QP whose walk stalls recentres and solves" \
    "$JAOS" solve "$DATA/g_qp_stall.lp"
case "$(line_of objective)" in
    "objective -27.453125"|"objective -27.4531250"*|"objective -27.4531249"*) pass "to objective -27.453125" ;;
    *) flunk "stalled QP objective '$(line_of objective)'" ;;
esac
expect_exit 0 "a QP whose factorisation loses pivots refactors and solves" \
    "$JAOS" solve "$DATA/g_qp_pivots.lp"
case "$(line_of objective)" in
    "objective -327.125"|"objective -327.1250"*|"objective -327.1249"*) pass "to objective -327.125" ;;
    *) flunk "pivot-losing QP objective '$(line_of objective)'" ;;
esac
expect_exit 2 "a QP whose cost falls along a flat ray exits 2" \
    "$JAOS" solve "$DATA/g_qp_unbounded.lp" --solution "$tmp/qu.sol"
[ "$(line_of status)" = "status unbounded" ] \
    && pass "and prints 'status unbounded'" \
    || flunk "unbounded QP printed '$(line_of status)'"
expect_exit 0 "and the checker certifies the ray it wrote" \
    "$JAOS" check "$DATA/g_qp_unbounded.lp" "$tmp/qu.sol"
[ "$(line_of curvature)" = "curvature 0" ] && [ "$(line_of certified)" = "certified yes" ] \
    && pass "with no curvature along it" \
    || flunk "unbounded QP ray: $(line_of curvature) / $(line_of certified)"
expect_exit 5 "--algorithm primal refuses a quadratic objective" \
    "$JAOS" solve "$DATA/g_quad.lp" --algorithm primal
expect_exit 0 "convert of a QP to MPS exits 0" \
    "$JAOS" convert "$DATA/g_quad.lp" "$tmp/gq.mps"
grep -q '^QUADOBJ$' "$tmp/gq.mps" \
    && pass "and writes a QUADOBJ section" \
    || flunk "no QUADOBJ in the converted MPS"
expect_exit 0 "the converted QP solves" "$JAOS" solve "$tmp/gq.mps"
case "$(line_of objective)" in
    "objective 4"|"objective 4.0000"*|"objective 3.9999"*) pass "to the same objective" ;;
    *) flunk "converted QP objective '$(line_of objective)'" ;;
esac
expect_exit 0 "stats of a QP exits 0" "$JAOS" stats "$DATA/g_quad.lp"
[ "$(line_of quadratic_columns)" = "quadratic_columns 2" ] \
    && pass "and counts the quadratic columns" \
    || flunk "stats printed '$(line_of quadratic_columns)'"
expect_exit 0 "stats of a cone model exits 0" "$JAOS" stats "$DATA/g_cone.mps"
[ "$(line_of cones)" = "cones 1" ] && [ "$(line_of quadratic_rows)" = "quadratic_rows 0" ] \
    && pass "and counts one cone" \
    || flunk "stats printed '$(line_of cones)' '$(line_of quadratic_rows)'"
expect_exit 0 "a cone model solves" \
    "$JAOS" solve "$DATA/g_cone.mps" --solution "$tmp/cone.sol" --check
case "$(line_of objective)" in
    "objective 5"|"objective 5.0000000"*|"objective 4.9999999"*) pass "to the norm" ;;
    *) flunk "cone objective '$(line_of objective)'" ;;
esac
[ "$(line_of check_ok)" = "check_ok yes" ] && [ -n "$(line_of max_cone_violation)" ] \
    && pass "and --check judges the cone duals" \
    || flunk "cone --check: '$(line_of check_ok)' '$(line_of max_cone_violation)'"
grep -q '^cones 1$' "$tmp/cone.sol" && grep -q '^cone 0 2 ' "$tmp/cone.sol" \
    && pass "and the solution file carries the cone records" \
    || flunk "no cone records in the solution file"
expect_exit 0 "a quadratic row with no interior solves" \
    "$JAOS" solve "$DATA/qc_flat_row.mps" --solution "$tmp/flat.sol" --check
[ "$(line_of check_ok)" = "check_ok yes" ] && [ "$(line_of checked_duals)" = "checked_duals no" ] \
    && pass "and --check judges the point alone, since no finite duals exist" \
    || flunk "flat row --check: '$(line_of check_ok)' '$(line_of checked_duals)'"
grep -q '^row .* nan ' "$tmp/flat.sol" \
    && pass "and the solution file writes its duals as nan" \
    || flunk "no nan duals in the solution file"
expect_exit 0 "check reads that file back and passes the point" \
    "$JAOS" check "$DATA/qc_flat_row.mps" "$tmp/flat.sol"
[ "$(line_of checked_duals)" = "checked_duals no" ] \
    && pass "with no dual verdict" \
    || flunk "check of a file with nan duals printed '$(line_of checked_duals)'"
expect_exit 0 "that solve keeps exit 0 when asked for a duals file" \
    "$JAOS" solve "$DATA/qc_flat_row.mps" --write-duals "$tmp/flat.du"
[ "$(line_of duals)" = "duals none" ] \
    && pass "and prints 'duals none'" \
    || flunk "no 'duals none' line: '$(line_of duals)'"
case "$err" in
    *"no finite duals"*) pass "and stderr says that no duals exist" ;;
    *) flunk "the duals file refusal said '$err'" ;;
esac
[ ! -e "$tmp/flat.du" ] \
    && pass "and no duals file is written" \
    || flunk "a duals file was written for an optimum with no duals"
expect_exit 0 "an LP optimum has duals" "$JAOS" solve "$DATA/solve1.mps"
[ -z "$(line_of duals)" ] \
    && pass "and prints no 'duals' line" \
    || flunk "an LP printed '$(line_of duals)'"
expect_exit 0 "a cone whose points all lie on one ray solves" \
    "$JAOS" solve "$DATA/cone_no_interior_ray.mps" --check
[ "$(line_of duals)" = "duals none" ] && [ "$(line_of check_ok)" = "check_ok yes" ] \
    && pass "and prints 'duals none', its point taken by --check" \
    || flunk "cone with no interior: '$(line_of duals)' '$(line_of check_ok)'"
expect_exit 0 "a cone held at its tip and an idle cone solve" \
    "$JAOS" solve "$DATA/g_cone_left_out.mps" --check --log summary
case "$(line_of objective)" in
    "objective 2"|"objective 2.0000000"*|"objective 1.9999999"*) pass "to 2" ;;
    *) flunk "left-out cones objective '$(line_of objective)'" ;;
esac
[ "$(line_of check_ok)" = "check_ok yes" ] \
    && pass "and --check takes the duals rebuilt for the two cones" \
    || flunk "left-out cones --check: '$(line_of check_ok)'"
printf '%s\n' "$err" | grep -q "leaves out 1 cones whose head an upper bound of 0 holds at 0, their columns fixed at 0, and 1 whose head is free above" \
    && pass "and the log names the two cones the walk leaves out" \
    || flunk "no left-out cones in the log"
expect_exit 0 "a conic MIP solves in rounds of four nodes on four threads" \
    "$JAOS" solve "$DATA/g_misocp.mps" --tree-batch 4 --threads 4 --log summary
batch_obj="$(line_of objective)"
printf '%s\n' "$err" | grep -q "4 open nodes to a round on up to 4 threads" \
    && pass "and the log says so" \
    || flunk "no round size in the log"
expect_exit 0 "the same model solves one node at a time" \
    "$JAOS" solve "$DATA/g_misocp.mps"
[ "$(line_of objective)" = "$batch_obj" ] \
    && pass "to the same objective" \
    || flunk "rounds gave '$batch_obj', one node '$(line_of objective)'"
expect_exit 5 "a negative tree batch is a usage error" \
    "$JAOS" solve "$DATA/g_misocp.mps" --tree-batch -1
expect_exit 0 "a tree batch of 0 lets the tree choose" \
    "$JAOS" solve "$DATA/mip_hull_stale.mps" --opt mip_tree_batch=8 --tree-batch 0
batch_own="$(line_of objective) $(line_of work_units) $(line_of nodes)"
expect_exit 0 "which is what no flag does" \
    "$JAOS" solve "$DATA/mip_hull_stale.mps"
[ "$(line_of objective) $(line_of work_units) $(line_of nodes)" = "$batch_own" ] \
    && pass "with the same tree" \
    || flunk "no flag: $(line_of objective) $(line_of work_units) $(line_of nodes) against $batch_own"
expect_exit 0 "an SOS set that bounds an unbounded relaxation solves" \
    "$JAOS" solve "$DATA/g_sos_ray.lp" --log summary
[ "$(line_of status)" = "status optimal" ] && [ "$(line_of objective)" = "objective -1" ] \
    && pass "to -1" \
    || flunk "SOS over a ray: '$(line_of status)' '$(line_of objective)'"
printf '%s\n' "$err" | grep -q "1 nodes with an unbounded relaxation were split on an SOS set" \
    && pass "and the log names the split" \
    || flunk "no split of the unbounded node in the log"
expect_exit 0 "an SOS set beside a cone solves" \
    "$JAOS" solve "$DATA/g_cone_sos.mps" --check --log summary
case "$(line_of objective)" in
    "objective 3"|"objective 3.0000000"*|"objective 2.9999999"*) pass "to 3" ;;
    *) flunk "SOS beside a cone objective '$(line_of objective)'" ;;
esac
[ "$(line_of check_ok)" = "check_ok yes" ] \
    && pass "and --check takes the answer with its SOS set" \
    || flunk "SOS beside a cone --check: '$(line_of check_ok)'"
printf '%s\n' "$err" | grep -q "and 1 SOS sets and 0 indicator rows branched on once those hold" \
    && pass "and the log names the SOS set the conic tree branches on" \
    || flunk "no SOS set in the conic tree's log"
expect_exit 2 "a model whose walk gives no answer ends unbounded" \
    "$JAOS" solve "$DATA/g_ray_stall.mps" --log summary
printf '%s\n' "$err" | grep -q "the walk ends with no answer; looking for a feasible point first" \
    && pass "after a feasible point and a direction solve" \
    || flunk "no feasibility solve in the log"
expect_exit 2 "a model whose walk's direction the checker refuses ends unbounded" \
    "$JAOS" solve "$DATA/g_ray_probe.mps" --log detail
printf '%s\n' "$err" | grep -q "a solve over the directions the rows, the bounds and the cones leave open found one that does" \
    && pass "on a direction the solve over directions found" \
    || flunk "no direction solve in the log"
expect_exit 1 "a ball with a half-space past it is infeasible" \
    "$JAOS" solve "$DATA/g_ball_infeas.mps" --solution "$tmp/ball.sol"
grep -q '^status infeasible$' "$tmp/ball.sol" 2>/dev/null && grep -q '^ray ' "$tmp/ball.sol" \
    && pass "and writes the certificate the ball's curvature carries" \
    || flunk "no certificate for the ball: $(head -n 3 "$tmp/ball.sol" 2>&1)"
expect_exit 0 "check of that certificate exits 0" \
    "$JAOS" check "$DATA/g_ball_infeas.mps" "$tmp/ball.sol"
[ "$(line_of certified)" = "certified yes" ] \
    && pass "and certifies it" \
    || flunk "ball certificate check: '$(line_of certified)'"
expect_exit 0 "a model whose cones all go leaves the walk" \
    "$JAOS" solve "$DATA/g_cone_dropbox.mps" --check --log summary
case "$(line_of objective)" in
    "objective 73622257.8"*) pass "and reaches 73622257.83" ;;
    *) flunk "dropped-cones objective '$(line_of objective)'" ;;
esac
printf '%s\n' "$err" | grep -q "every cone is left out and no row is quadratic" \
    && pass "by the algorithm it would have taken without cones" \
    || flunk "no such line in the log"
expect_exit 0 "the badly scaled box beside a live cone solves" \
    "$JAOS" solve "$DATA/g_cone_badbox.mps" --check --log summary
case "$(line_of objective)" in
    "objective 73622258.8"*) pass "and reaches 73622258.83" ;;
    *) flunk "badly scaled box objective '$(line_of objective)'" ;;
esac
printf '%s\n' "$err" | grep -q "15 columns touch no row, no cone and no other column" \
    && pass "with its box columns set to their own minimisers" \
    || flunk "no such line in the log"
expect_exit 0 "check of the cone answer exits 0" \
    "$JAOS" check "$DATA/g_cone.mps" "$tmp/cone.sol"
[ "$(line_of dual_feasible)" = "dual_feasible yes" ] \
    && pass "and finds the duals feasible" \
    || flunk "cone check: '$(line_of dual_feasible)'"
sed 's/^cone 0 0 .*/cone 0 0 -1/' "$tmp/cone.sol" > "$tmp/cone_bad.sol"
expect_exit 1 "a cone dual outside the cone fails the check" \
    "$JAOS" check "$DATA/g_cone.mps" "$tmp/cone_bad.sol"
grep -v '^cone' "$tmp/cone.sol" > "$tmp/cone_none.sol"
expect_exit 5 "a conic answer without its cone records is refused" \
    "$JAOS" check "$DATA/g_cone.mps" "$tmp/cone_none.sol"
case "$err" in
    *cone*) pass "and says the cone records are missing" ;;
    *) flunk "check without cone records said '$err'" ;;
esac
expect_exit 0 "a cone model with integer columns solves" \
    "$JAOS" solve "$DATA/g_misocp.mps" --solution "$tmp/misocp.sol" --check
case "$(line_of objective)" in
    "objective 0.5"|"objective 0.5000000"*|"objective 0.4999999"*)
        pass "to the nearest integer point" ;;
    *) flunk "misocp objective '$(line_of objective)'" ;;
esac
[ "$(line_of check_ok)" = "check_ok yes" ] && [ -n "$(line_of nodes)" ] \
    && pass "and the checker takes it after a tree" \
    || flunk "misocp: '$(line_of check_ok)' '$(line_of nodes)'"
grep -q '^col x 2 ' "$tmp/misocp.sol" && grep -q '^col y 2 ' "$tmp/misocp.sol" \
    && pass "and the integer columns are exactly 2" \
    || flunk "misocp solution: $(grep '^col [xy] ' "$tmp/misocp.sol" | tr '\n' ' ')"
[ "$(line_of first_incumbent)" = "first_incumbent 1" ] \
    && [ "$(line_of heuristic_points)" != "heuristic_points 0" ] \
    && pass "and the rounded root is the first incumbent" \
    || flunk "misocp: '$(line_of first_incumbent)' '$(line_of heuristic_points)'"
expect_exit 0 "the conic tree runs with the rounding and the dive off" \
    "$JAOS" solve "$DATA/g_misocp.mps" --no-heuristics --dive-heuristic 0
[ "$(line_of heuristic_points)" = "heuristic_points 0" ] \
    && [ "$(line_of first_incumbent)" != "first_incumbent 1" ] \
    && pass "and then finds its first incumbent by branching" \
    || flunk "misocp off: '$(line_of first_incumbent)' '$(line_of heuristic_points)'"
expect_exit 1 "an infeasible cone model exits 1" \
    "$JAOS" solve "$DATA/e_cone_infeas.mps" --solution "$tmp/cinf.sol"
expect_exit 0 "and its certificate checks with the cone part" \
    "$JAOS" check "$DATA/e_cone_infeas.mps" "$tmp/cinf.sol"
[ "$(line_of certified)" = "certified yes" ] && pass "and is certified" \
    || flunk "cone certificate: '$(line_of certified)'"
expect_exit 5 "an IIS of a cone model is refused" \
    "$JAOS" iis "$DATA/e_cone_infeas.mps"
expect_exit 5 "the primal simplex refuses a cone model" \
    "$JAOS" solve "$DATA/g_cone.mps" --algorithm primal
expect_exit 5 "the LP writer refuses a cone" \
    "$JAOS" convert "$DATA/g_cone.mps" "$tmp/cone.lp"
expect_exit 0 "a quadratic row solves" "$JAOS" solve "$DATA/g_qcp.mps" --check
case "$(line_of objective)" in
    "objective -2"|"objective -2.0000000"*|"objective -1.9999999"*) pass "to -2" ;;
    *) flunk "QCP objective '$(line_of objective)'" ;;
esac
[ "$(line_of check_ok)" = "check_ok yes" ] && pass "and checks" \
    || flunk "QCP --check: '$(line_of check_ok)'"
expect_exit 0 "show prints a row's quadratic part" \
    "$JAOS" show "$DATA/g_qcp.mps" --row ball
[ "$(line_of quadratic_entries)" = "quadratic_entries 2" ] \
    && [ "$(line_of qterm | head -1)" = "qterm x x 2" ] \
    && pass "in the model's own convention" \
    || flunk "show --row ball: '$(line_of quadratic_entries)' '$(line_of qterm | head -1)'"
for ext in lp qplib mps; do
    expect_exit 0 "a quadratic row converts to .$ext" \
        "$JAOS" convert "$DATA/g_qcp.mps" "$tmp/qcp.$ext"
    expect_exit 0 "and the .$ext solves" "$JAOS" solve "$tmp/qcp.$ext"
    case "$(line_of objective)" in
        "objective -2"|"objective -2.0000000"*|"objective -1.9999999"*) pass "to -2" ;;
        *) flunk "QCP .$ext objective '$(line_of objective)'" ;;
    esac
done
expect_exit 0 "a cone converts to MPS" \
    "$JAOS" convert "$DATA/g_cone.mps" "$tmp/cone2.mps"
grep -q '^CSECTION' "$tmp/cone2.mps" && pass "with a CSECTION" \
    || flunk "no CSECTION in the converted MPS"
expect_exit 0 "and diff finds it the same model" \
    "$JAOS" diff "$DATA/g_cone.mps" "$tmp/cone2.mps"
expect_exit 0 "diff finds a quadratic row the same through LP" \
    "$JAOS" diff "$DATA/g_qcp.mps" "$tmp/qcp.lp"
sed 's/^\( *y *y *\)1$/\12/' "$DATA/g_qcp.mps" > "$tmp/qcp_other.mps"
expect_exit 1 "diff tells two quadratic rows apart" \
    "$JAOS" diff "$DATA/g_qcp.mps" "$tmp/qcp_other.mps"
case "$(line_of row_quadratic)" in
    "row_quadratic ball y y 2 4") pass "by entry" ;;
    *) flunk "diff of quadratic rows printed '$(line_of row_quadratic)'" ;;
esac
expect_exit 0 "a cone converts to CBF" \
    "$JAOS" convert "$DATA/g_cone.mps" "$tmp/cone.cbf"
grep -q '^Q 3$' "$tmp/cone.cbf" && pass "with a Q block" \
    || flunk "no Q block in the converted CBF"
expect_exit 0 "and the CBF solves" "$JAOS" solve "$tmp/cone.cbf"
case "$(line_of objective)" in
    "objective 5"|"objective 5.0000000"*|"objective 4.9999999"*) pass "to the norm" ;;
    *) flunk "CBF cone objective '$(line_of objective)'" ;;
esac
expect_exit 0 "an exponential cone solves and checks" \
    "$JAOS" solve "$DATA/g_expcone.mps" --check --solution "$tmp/exp.sol"
case "$(line_of objective)" in
    "objective 7.38905609893"*) pass "to e squared" ;;
    *) flunk "exponential cone objective '$(line_of objective)'" ;;
esac
expect_exit 0 "and its solution file checks" \
    "$JAOS" check "$DATA/g_expcone.mps" "$tmp/exp.sol"
expect_exit 0 "and converts to CBF" \
    "$JAOS" convert "$DATA/g_expcone.mps" "$tmp/exp.cbf"
grep -q '^EXP 3$' "$tmp/exp.cbf" && pass "with an EXP block" \
    || flunk "no EXP block in the converted CBF"
expect_exit 0 "and to MPS" \
    "$JAOS" convert "$DATA/g_expcone.mps" "$tmp/exp.mps"
expect_exit 0 "and diff finds it the same model" \
    "$JAOS" diff "$DATA/g_expcone.mps" "$tmp/exp.mps"
sed 's/PEXP/QUAD/' "$tmp/exp.mps" > "$tmp/exp_quad.mps"
expect_exit 1 "diff tells an exponential cone from a quadratic one" \
    "$JAOS" diff "$DATA/g_expcone.mps" "$tmp/exp_quad.mps"
case "$(line_of cone)" in
    "cone 0 exponential:3 quadratic:3") pass "by name" ;;
    *) flunk "diff of cones printed '$(line_of cone)'" ;;
esac
expect_exit 5 "an exponential cone does not convert to .nl" \
    "$JAOS" convert "$DATA/g_expcone.mps" "$tmp/exp.nl"
case "$err" in
    *"exponential cones"*) pass "by name" ;;
    *) flunk "the .nl refusal said '$err'" ;;
esac
expect_exit 0 "a CBF cone over expressions reads" \
    "$JAOS" stats "$DATA/g_cbf_cone.cbf"
[ "$(line_of columns)" = "columns 7" ] && [ "$(line_of cones)" = "cones 1" ] \
    && pass "with its three new columns" \
    || flunk "CBF stats: '$(line_of columns)' '$(line_of cones)'"
expect_exit 5 "a semidefinite CBF is refused" \
    "$JAOS" solve "$DATA/e_cbf_psd.cbf"
case "$err" in
    *semidefinite*"line 8"*|*"line 8"*semidefinite*) pass "by line" ;;
    *) flunk "CBF PSD refusal said '$err'" ;;
esac
expect_exit 5 "a quadratic objective does not convert to CBF" \
    "$JAOS" convert "$DATA/g_quad.lp" "$tmp/quad.cbf"
[ ! -e "$tmp/quad.cbf" ] && pass "and leaves no file" \
    || flunk "a refused CBF write left a file"
grep -v '^    y$' "$DATA/g_cone.mps" > "$tmp/cone_short.mps"
expect_exit 1 "diff tells two cones apart" \
    "$JAOS" diff "$DATA/g_cone.mps" "$tmp/cone_short.mps"
case "$(line_of cone)" in
    "cone 0 quadratic:3 quadratic:2") pass "by size" ;;
    *) flunk "diff of cones printed '$(line_of cone)'" ;;
esac
expect_exit 0 "--algorithm pdlp solves it as well" \
    "$JAOS" solve "$DATA/solve1.mps" --algorithm pdlp
[ "$(line_of objective)" = "$dual_obj" ] && pass "to the same objective" \
    || flunk "pdlp: $(line_of objective) against $dual_obj"
expect_exit 1 "--algorithm pdlp on an infeasible model exits 1" \
    "$JAOS" solve "$DATA/t1.mps" --algorithm pdlp
expect_exit 1 "--algorithm barrier on an infeasible model exits 1" \
    "$JAOS" solve "$DATA/t1.mps" --algorithm barrier
[ "$(line_of status)" = "status infeasible" ] \
    && pass "and prints 'status infeasible'" \
    || flunk "barrier on an infeasible model printed '$(line_of status)'"
expect_exit 2 "--algorithm barrier on an unbounded model exits 2" \
    "$JAOS" solve "$DATA/unbounded.mps" --algorithm barrier
[ "$(line_of status)" = "status unbounded" ] \
    && pass "and prints 'status unbounded'" \
    || flunk "barrier on an unbounded model printed '$(line_of status)'"
expect_exit 5 "--algorithm refuses an unknown method" \
    "$JAOS" solve "$DATA/solve1.mps" --algorithm newton
expect_exit 0 "reliability zero still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --cover-rounds 0 --mir-rounds 0 --cut-depth 0 --reliability 0
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "reliability 0: $(line_of objective)"
expect_exit 5 "--reliability refuses a negative" \
    "$JAOS" solve "$DATA/nl_int.lp" --reliability -1
expect_exit 0 "a capped probe still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --cover-rounds 0 --mir-rounds 0 --cut-depth 0 --reliability 1 --probe-cap 0.5
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "probe cap: $(line_of objective)"
expect_exit 5 "--probe-cap refuses a negative" \
    "$JAOS" solve "$DATA/nl_int.lp" --probe-cap -1
expect_exit 0 "a dive up first still solves it" \
    "$JAOS" solve "$DATA/nl_int.lp" --cut-rounds 0 --cover-rounds 0 --mir-rounds 0 --cut-depth 0 --dive --dive-child up
[ "$(line_of objective)" = "objective 3" ] && pass "to 3" \
    || flunk "dive child up: $(line_of objective)"
expect_exit 5 "--dive-child refuses an unknown rule" \
    "$JAOS" solve "$DATA/nl_int.lp" --dive --dive-child sideways
expect_exit 0 "and converts to LP with its marks" \
    "$JAOS" convert "$DATA/t4_int.mps" "$tmp/t4.lp"
grep -q '^General$' "$tmp/t4.lp" && pass "the LP carries a General section" \
    || flunk "no General section in the converted LP"
expect_exit 0 "and the LP solves to the same optimum" "$JAOS" solve "$tmp/t4.lp"
[ "$(line_of objective)" = "objective 3.5" ] && pass "objective 3.5 again" \
    || flunk "converted MIP objective '$(line_of objective)'"
expect_exit 0 "an LP model prints no nodes line" "$JAOS" solve "$DATA/solve1.mps"
[ -z "$(line_of nodes)" ] && pass "and it does not" || flunk "an LP printed nodes"
fi

if [ "$faulty" -eq 0 ]; then
expect_exit 0 "--start from the model's own solution exits 0" \
    "$JAOS" solve "$DATA/solve1.mps" --start "$tmp/a.sol"
[ "$(line_of iterations)" = "iterations 0" ] \
    && pass "and the warm start needs no iteration" \
    || flunk "warm start printed '$(line_of iterations)'"
[ "$(line_of objective)" = "$mps_objective" ] \
    && pass "and gives the same objective line" \
    || flunk "warm objective '$(line_of objective)' vs '$mps_objective'"
fi
expect_exit 5 "--start with a file for another model exits 5" \
    "$JAOS" solve "$DATA/g2.lp" --start "$tmp/a.sol"
expect_exit 1 "--start from a certificate exits 1, the model's own verdict" \
    "$JAOS" solve "$DATA/t1.mps" --start "$tmp/b.sol"
[ "$(line_of status)" = "status infeasible" ] \
    && pass "and the warm run reaches the same verdict" \
    || flunk "warm from a certificate printed '$(line_of status)'"
grep -q '^basis ' "$tmp/b.sol" \
    && pass "the certificate file carries a basis section" \
    || flunk "no basis records in the certificate file"

if [ "$faulty" -eq 0 ]; then
expect_exit 0 "solve --check exits with the solve's code" \
    "$JAOS" solve "$DATA/solve1.mps" --check
[ "$(line_of check_ok)" = "check_ok yes" ] \
    && pass "and says the answer checks out" \
    || flunk "solve --check printed '$(line_of check_ok)'"
[ -n "$(line_of primal_feasible)" ] && [ -n "$(line_of gap_certified)" ] \
    && [ -n "$(line_of max_dual_violation_relative)" ] \
    && pass "and prints the checker's own report" \
    || flunk "solve --check printed no report"
expect_exit 1 "--check on an infeasible model still exits 1" \
    "$JAOS" solve "$DATA/t1.mps" --check
[ -z "$(line_of check_ok)" ] && pass "and checks nothing, since there is no optimum" \
    || flunk "solve --check judged a non-optimum"
[ -n "$err" ] && pass "and says so on stderr" || flunk "no message on stderr"
fi

if [ "$faulty" -eq 0 ]; then
expect_exit 0 "--write-basis writes a basis file" \
    "$JAOS" solve "$DATA/solve1.mps" --write-basis "$tmp/a.bas"
[ -s "$tmp/a.bas" ] && pass "and the file is not empty" \
    || flunk "--write-basis left nothing"
grep -q '^ENDATA$' "$tmp/a.bas" && pass "and it ends with ENDATA" \
    || flunk "no ENDATA in the basis file"
grep -qE '^ (XU|XL|UL) ' "$tmp/a.bas" && pass "and carries cards" \
    || flunk "no cards in the basis file"
expect_exit 0 "--basis warm-starts from it" \
    "$JAOS" solve "$DATA/solve1.mps" --basis "$tmp/a.bas"
[ "$(line_of iterations)" = "iterations 0" ] \
    && pass "and needs no iteration" \
    || flunk "--basis printed '$(line_of iterations)'"
[ "$(line_of objective)" = "$mps_objective" ] \
    && pass "and gives the same objective line" \
    || flunk "--basis objective '$(line_of objective)' vs '$mps_objective'"
expect_exit 5 "--basis with a file for another model exits 5" \
    "$JAOS" solve "$DATA/g2.lp" --basis "$tmp/a.bas"
expect_exit 5 "--basis and --start together is a usage error" \
    "$JAOS" solve "$DATA/solve1.mps" --basis "$tmp/a.bas" --start "$tmp/a.sol"
expect_exit 1 "--write-basis after an infeasible answer exits 1" \
    "$JAOS" solve "$DATA/t1.mps" --write-basis "$tmp/b.bas"
fi
expect_exit 5 "--basis with a missing file exits 5" \
    "$JAOS" solve "$DATA/solve1.mps" --basis "$tmp/no-such.bas"

expect_exit 0 "convert MPS to LP exits 0" \
    "$JAOS" convert "$DATA/solve1.mps" "$tmp/solve1.lp"
expect_exit 0 "the written LP solves" "$JAOS" solve "$tmp/solve1.lp"
[ "$(line_of objective)" = "$mps_objective" ] \
    && pass "and gives the same objective line as the MPS" \
    || flunk "LP objective '$(line_of objective)' vs MPS '$mps_objective'"

expect_exit 0 "convert MPS to MPS exits 0" \
    "$JAOS" convert "$DATA/solve1.mps" "$tmp/solve1b.mps"
expect_exit 0 "the written MPS solves" "$JAOS" solve "$tmp/solve1b.mps"
[ "$(line_of objective)" = "$mps_objective" ] \
    && pass "and gives the same objective line" \
    || flunk "MPS objective '$(line_of objective)' vs '$mps_objective'"

expect_exit 0 "convert MPS to NL exits 0" \
    "$JAOS" convert "$DATA/solve1.mps" "$tmp/solve1.nl"
[ -f "$tmp/solve1.col" ] && [ -f "$tmp/solve1.row" ] \
    && pass "and writes the .col and .row files beside it" \
    || flunk "no .col or .row beside the written .nl"
expect_exit 0 "the written NL solves" "$JAOS" solve "$tmp/solve1.nl"
[ "$(line_of objective)" = "$mps_objective" ] \
    && pass "and gives the same objective line as the MPS" \
    || flunk "NL objective '$(line_of objective)' vs MPS '$mps_objective'"
expect_exit 0 "convert MPS to QPLIB exits 0" \
    "$JAOS" convert "$DATA/solve1.mps" "$tmp/solve1.qplib"
expect_exit 0 "the written QPLIB solves" "$JAOS" solve "$tmp/solve1.qplib"
[ "$(line_of objective)" = "$mps_objective" ] \
    && pass "and gives the same objective line as the MPS" \
    || flunk "QPLIB objective '$(line_of objective)' vs MPS '$mps_objective'"
expect_exit 0 "a QP converts to QPLIB and solves" \
    "$JAOS" convert "$DATA/g_quad.lp" "$tmp/gq.qplib"
expect_exit 0 "the QPLIB QP solves" "$JAOS" solve "$tmp/gq.qplib"
case "$(line_of objective)" in
    "objective 4"|"objective 4.0000"*|"objective 3.9999"*) pass "to objective 4" ;;
    *) flunk "QPLIB QP objective '$(line_of objective)'" ;;
esac
expect_exit 0 "a QPLIB pair entry is half of it, the model of its LP twin" \
    "$JAOS" diff "$DATA/g_pair.qplib" "$DATA/g_pair.lp"
[ "$(line_of differences)" = "differences 0" ] \
    && pass "with no difference" \
    || flunk "g_pair diff: '$(line_of differences)'"
expect_exit 0 "and the pair converts back to QPLIB unchanged" \
    "$JAOS" convert "$DATA/g_pair.lp" "$tmp/pair.qplib"
grep -q '^2 1 2$' "$tmp/pair.qplib" && grep -q '^1 2 1 2$' "$tmp/pair.qplib" \
    && pass "each pair written as twice its coefficient" \
    || flunk "pair entries: $(grep -E '^[12] [12]( [12])? ' "$tmp/pair.qplib" | tr '\n' ' ')"
expect_exit 0 "convert to OSiL exits 0" \
    "$JAOS" convert "$DATA/g_quad.lp" "$tmp/gq.osil"
grep -q '<qTerm idx="-1"' "$tmp/gq.osil" \
    && pass "and the OSiL carries the quadratic term" \
    || flunk "no qTerm in the written OSiL"
expect_exit 0 "the written OSiL solves" "$JAOS" solve "$tmp/gq.osil"
case "$(line_of objective)" in
    "objective 4"|"objective 4.0000"*|"objective 3.9999"*) pass "to objective 4" ;;
    *) flunk "OSiL QP objective '$(line_of objective)'" ;;
esac
expect_exit 0 "a QP converts to .nl" \
    "$JAOS" convert "$DATA/g_quad.lp" "$tmp/gq.nl"
expect_exit 0 "and the .nl QP solves" "$JAOS" solve "$tmp/gq.nl"
case "$(line_of objective)" in
    "objective 4"|"objective 4.0000"*|"objective 3.9999"*) pass "to objective 4" ;;
    *) flunk ".nl QP objective '$(line_of objective)'" ;;
esac
expect_exit 0 "a cone model converts to .nl" \
    "$JAOS" convert "$DATA/g_cone.mps" "$tmp/gcone.nl"
expect_exit 0 "and the .nl cone model solves" "$JAOS" solve "$tmp/gcone.nl"
case "$(line_of objective)" in
    "objective 5"|"objective 5.0000"*|"objective 4.9999"*) pass "to t = 5" ;;
    *) flunk ".nl cone objective '$(line_of objective)'" ;;
esac
[ "$(head -1 "$tmp/gcone.row")" = "_cone1" ] \
    && [ "$(sed -n 3p "$tmp/gcone.nl")" = " 1 0" ] \
    && pass "with the cone as the file's first row, nonlinear, named _cone1" \
    || flunk "gcone.nl: $(head -12 "$tmp/gcone.nl" | tr '\n' ' ')"
expect_exit 0 "an OSiL name with spaces converts to MPS" \
    "$JAOS" convert "$DATA/g_osil_spaces.osil" "$tmp/spaces.mps"
expect_exit 0 "and the MPS is the same model, names with underscores" \
    "$JAOS" diff "$DATA/g_osil_spaces.osil" "$tmp/spaces.mps"
expect_exit 0 "convert OSiL back to MPS exits 0" \
    "$JAOS" convert "$tmp/gq.osil" "$tmp/gq_osil.mps"
expect_exit 0 "the MPS written from OSiL solves" "$JAOS" solve "$tmp/gq_osil.mps"
expect_exit 0 "convert to a compressed OSiL exits 0" \
    "$JAOS" convert "$DATA/solve1.mps" "$tmp/solve1z.osil.gz"
expect_exit 0 "the compressed OSiL solves" "$JAOS" solve "$tmp/solve1z.osil.gz"
[ "$(line_of objective)" = "$mps_objective" ] \
    && pass "and gives the same objective line as the MPS" \
    || flunk "OSiL objective '$(line_of objective)' vs MPS '$mps_objective'"
expect_exit 5 "an OSiL with a nonlinear block is refused" \
    "$JAOS" solve "$DATA/e_osil_nonlinear.osil"
expect_exit 5 "convert to an unknown extension is a usage error" \
    "$JAOS" convert "$DATA/solve1.mps" "$tmp/solve1.xyz"
expect_exit 0 "convert to a compressed NL exits 0" \
    "$JAOS" convert "$DATA/solve1.mps" "$tmp/solve1z.nl.gz"
[ -f "$tmp/solve1z.col" ] \
    && pass "and the names file sits under the name without .gz" \
    || flunk "no solve1z.col beside solve1z.nl.gz"
expect_exit 0 "the compressed NL solves" "$JAOS" solve "$tmp/solve1z.nl.gz"

expect_exit 0 "an LP file solves" "$JAOS" solve "$DATA/g1.lp"
lp_objective=$(line_of objective)
expect_exit 0 "a gzip LP file solves" "$JAOS" solve "$DATA/g1.lp.gz"
[ -n "$lp_objective" ] && [ "$(line_of objective)" = "$lp_objective" ] \
    && pass ".lp.gz gives the same objective line as .lp" \
    || flunk ".lp.gz objective '$(line_of objective)' vs '$lp_objective'"
expect_exit 0 "convert LP to MPS exits 0" "$JAOS" convert "$DATA/g1.lp" "$tmp/g1.mps"
expect_exit 0 "the MPS written from LP solves" "$JAOS" solve "$tmp/g1.mps"
[ "$(line_of objective)" = "$lp_objective" ] \
    && pass "and gives the same objective line as the LP" \
    || flunk "MPS-from-LP objective '$(line_of objective)' vs '$lp_objective'"

expect_exit 0 "convert to .mps.gz exits 0" \
    "$JAOS" convert "$DATA/solve1.mps" "$tmp/z.mps.gz"
expect_exit 0 "the compressed MPS solves" "$JAOS" solve "$tmp/z.mps.gz"
[ "$(line_of objective)" = "$mps_objective" ] \
    && pass "and gives the same objective line" \
    || flunk "gz objective '$(line_of objective)' vs '$mps_objective'"
expect_exit 0 "convert to .lp.gz exits 0" \
    "$JAOS" convert "$DATA/solve1.mps" "$tmp/z.lp.gz"
expect_exit 0 "the compressed LP solves" "$JAOS" solve "$tmp/z.lp.gz"
[ "$(line_of objective)" = "$mps_objective" ] \
    && pass "and gives the same objective line too" \
    || flunk "gz LP objective '$(line_of objective)' vs '$mps_objective'"
if command -v gzip >/dev/null 2>&1; then
    gzip -t "$tmp/z.mps.gz" 2>/dev/null \
        && pass "the system gzip accepts what JAOS wrote" \
        || flunk "gzip -t refused the file JAOS wrote"
    "$JAOS" convert "$DATA/solve1.mps" "$tmp/z2.mps" >/dev/null 2>&1
    gzip -dc "$tmp/z.mps.gz" > "$tmp/z2.back" 2>/dev/null
    cmp -s "$tmp/z2.mps" "$tmp/z2.back" \
        && pass "and it decompresses to the plain file byte for byte" \
        || flunk "gzip -dc of the .gz differs from the plain write"
fi
if [ "$faulty" -eq 0 ]; then
expect_exit 0 "--write-point and --write-duals together" \
    "$JAOS" solve "$DATA/solve1.mps" --write-point "$tmp/wp.pt" \
    --write-duals "$tmp/wd.du"
expect_exit 0 "and check reads both back" \
    "$JAOS" check "$DATA/solve1.mps" --point "$tmp/wp.pt" --duals "$tmp/wd.du"
[ "$(line_of checked_duals)" = "checked_duals yes" ] \
    && [ "$(line_of dual_feasible)" = "dual_feasible yes" ] \
    && pass "with the dual half running and holding" \
    || flunk "check printed '$(line_of checked_duals)' / '$(line_of dual_feasible)'"
fi

expect_exit 0 "--solution takes a .gz name" \
    "$JAOS" solve "$DATA/solve1.mps" --solution "$tmp/z.sol.gz"
[ -s "$tmp/z.sol.gz" ] && pass "and the file is there" \
    || flunk "the .gz solution is missing"
expect_exit 0 "and check reads the .gz solution back" \
    "$JAOS" check "$DATA/solve1.mps" "$tmp/z.sol.gz"
if [ "$faulty" -eq 0 ]; then
expect_exit 0 "--write-basis takes one too" \
    "$JAOS" solve "$DATA/solve1.mps" --write-basis "$tmp/z.bas.gz"
[ -s "$tmp/z.bas.gz" ] && pass "and that file is there" \
    || flunk "the .gz basis is missing"
expect_exit 0 "and a solve warm-starts from the .gz basis" \
    "$JAOS" solve "$DATA/solve1.mps" --basis "$tmp/z.bas.gz"
[ "$(line_of iterations)" = "iterations 0" ] \
    && pass "with no iteration left to take" \
    || flunk "the warm start from the .gz basis took '$(line_of iterations)'"
expect_exit 0 "--write-point and --write-duals take .gz names" \
    "$JAOS" solve "$DATA/solve1.mps" --write-point "$tmp/z.pt.gz" \
    --write-duals "$tmp/z.du.gz"
expect_exit 0 "and check reads both back" \
    "$JAOS" check "$DATA/solve1.mps" --point "$tmp/z.pt.gz" \
    --duals "$tmp/z.du.gz"
fi

expect_exit 0 "convert --positional exits 0" \
    "$JAOS" convert "$DATA/solve1.mps" "$tmp/pos.lp" --positional
grep -q 'C1' "$tmp/pos.lp" && pass "and the file uses positional names" \
    || flunk "no C1 in the positional file"
grep -q 'X1' "$tmp/pos.lp" && flunk "the positional file kept a real name" \
    || pass "and none of the model's own"
expect_exit 0 "the positional LP solves" "$JAOS" solve "$tmp/pos.lp"
[ "$(line_of objective)" = "$mps_objective" ] \
    && pass "to the same objective, so only the names were lost" \
    || flunk "positional objective '$(line_of objective)'"
expect_exit 0 "convert without it keeps the names" \
    "$JAOS" convert "$DATA/solve1.mps" "$tmp/named.lp"
grep -q 'X1' "$tmp/named.lp" && pass "and X1 is in the file" \
    || flunk "the plain conversion lost the names"

expect_exit 5 "convert to an unknown extension is a usage error" \
    "$JAOS" convert "$DATA/solve1.mps" "$tmp/out.txt"
[ ! -e "$tmp/out.txt" ] && pass "and writes nothing" || flunk "out.txt was written"
expect_exit 5 "convert with one argument is a usage error" \
    "$JAOS" convert "$DATA/solve1.mps"
expect_exit 5 "convert of an unreadable input is an error" \
    "$JAOS" convert "$DATA/e_badnum.mps" "$tmp/bad.lp"
[ ! -e "$tmp/bad.lp" ] && pass "and leaves no file" || flunk "bad.lp was written"

expect_exit 5 "a refused LP write exits 5" \
    "$JAOS" convert "$DATA/g_no_cols.mps" "$tmp/nocols.lp"
printf '%s\n' "$err" | grep -q "no columns" && pass "and prints the writer's refusal" \
    || flunk "a refused write said: '$err'"
[ ! -e "$tmp/nocols.lp" ] && pass "and leaves no file" \
    || flunk "a refused write left nocols.lp behind"
expect_exit 0 "the same model converts to MPS" \
    "$JAOS" convert "$DATA/g_no_cols.mps" "$tmp/nocols.mps"
expect_exit 0 "a model with a free row converts to LP" \
    "$JAOS" convert "$DATA/t3_objname.mps" "$tmp/freerow.lp"
grep -q ">= -inf$" "$tmp/freerow.lp" && pass "and writes the free row as '>= -inf'" \
    || flunk "no '>= -inf' row in $(cat "$tmp/freerow.lp" 2>&1)"
expect_exit 0 "and diff of the model against its LP conversion exits 0" \
    "$JAOS" diff "$DATA/t3_objname.mps" "$tmp/freerow.lp"
expect_exit 0 "a ranged row converts to LP" \
    "$JAOS" convert "$DATA/g_ranged.lp" "$tmp/ranged.lp"
expect_exit 0 "and the written LP solves" "$JAOS" solve "$tmp/ranged.lp"

expect_exit 0 "convert then diff exits 0" \
    "$JAOS" convert "$DATA/solve1.mps" "$tmp/dd.lp"
expect_exit 0 "diff of a model against its own conversion exits 0" \
    "$JAOS" diff "$DATA/solve1.mps" "$tmp/dd.lp"
[ "$(line_of differences)" = "differences 0" ] \
    && pass "and reports no difference" \
    || flunk "diff printed '$(line_of differences)'"
cmp -s "$DATA/solve1.mps" "$tmp/dd.lp" \
    && flunk "the two files are byte-identical, so the test proves nothing" \
    || pass "and the two files are not byte-identical, so it proves something"
expect_exit 1 "diff of two different models exits 1" \
    "$JAOS" diff "$DATA/solve1.mps" "$DATA/t1.mps"
[ "$(line_of differences)" != "differences 0" ] \
    && pass "and says how many differences" \
    || flunk "diff called two different models the same"
sed '/^SOS/,$d' "$DATA/g_sos.mps" > "$tmp/nosos.mps"
printf 'ENDATA\n' >> "$tmp/nosos.mps"
expect_exit 1 "diff sees an SOS set the other model has not got" \
    "$JAOS" diff "$DATA/g_sos.mps" "$tmp/nosos.mps"
[ "$(line_of sos_sets)" = "sos_sets 1 0" ] \
    && pass "and names the count on each side" \
    || flunk "diff printed '$(line_of sos_sets)'"

sed 's/^ SC B x 5/ UP B x 5/' "$DATA/e_sc.mps" > "$tmp/nosc.mps"
expect_exit 1 "diff sees a semi-continuous mark the other model has not got" \
    "$JAOS" diff "$DATA/e_sc.mps" "$tmp/nosc.mps"
[ "$(line_of semicontinuous)" = "semicontinuous x yes no" ] \
    && pass "and names the column" \
    || flunk "diff printed '$(line_of semicontinuous)'"

expect_exit 0 "diff of an SOS model against its own conversion exits 0" \
    "$JAOS" convert "$DATA/g_sos.mps" "$tmp/sos.lp"
expect_exit 0 "and the round trip carries the set" \
    "$JAOS" diff "$DATA/g_sos.mps" "$tmp/sos.lp"
[ "$(line_of differences)" = "differences 0" ] \
    && pass "and reports no difference" \
    || flunk "diff printed '$(line_of differences)'"

expect_exit 5 "diff with one file is a usage error" \
    "$JAOS" diff "$DATA/solve1.mps"
expect_exit 5 "diff of a missing file exits 5" \
    "$JAOS" diff "$DATA/solve1.mps" "$tmp/no-such.mps"

expect_exit 0 "show --row exits 0" \
    "$JAOS" show "$DATA/solve1.mps" --row DEMAND
[ "$(line_of entries)" = "entries 3" ] && pass "and counts the row's terms" \
    || flunk "show --row printed '$(line_of entries)'"
printf '%s\n' "$out" | grep -q '^term X1 ' \
    && pass "and names them by column" || flunk "no 'term X1' line"
expect_exit 0 "show --col exits 0" "$JAOS" show "$DATA/solve1.mps" --col X1
[ -n "$(line_of cost)" ] && pass "and a column carries its cost" \
    || flunk "show --col printed no cost"
printf '%s\n' "$out" | grep -q '^term DEMAND ' \
    && pass "and names its terms by row" || flunk "no 'term DEMAND' line"
expect_exit 5 "show of a name nothing carries exits 5" \
    "$JAOS" show "$DATA/solve1.mps" --row nosuch
expect_exit 5 "show without --row or --col is a usage error" \
    "$JAOS" show "$DATA/solve1.mps"
expect_exit 5 "show with both is a usage error" \
    "$JAOS" show "$DATA/solve1.mps" --row DEMAND --col X1
if [ "$faulty" -eq 0 ]; then
expect_exit 0 "check of a model's own solution exits 0" \
    "$JAOS" check "$DATA/solve1.mps" "$tmp/a.sol"
for k in "primal_feasible yes" "dual_feasible yes" "checked_duals yes"; do
    [ "$(line_of "${k% *}")" = "$k" ] && pass "it prints '$k'" \
        || flunk "check printed '$(line_of "${k% *}")', wanted '$k'"
done
[ "$(printf '%s\n' "$out" | head -n 1)" = "status optimal" ] \
    && pass "check says first what kind of answer the file holds" \
    || flunk "check began with '$(printf '%s\n' "$out" | head -n 1)'"
[ "$(printf '%s\n' "$out" | wc -l)" -eq 20 ] \
    && pass "check prints the status and the report's 19 fields" \
    || flunk "check printed $(printf '%s\n' "$out" | wc -l) lines"
"$JAOS" check "$DATA/solve1.mps" "$tmp/a.sol" > "$tmp/chk1"
"$JAOS" check "$DATA/solve1.mps" "$tmp/a.sol" > "$tmp/chk2"
cmp -s "$tmp/chk1" "$tmp/chk2" && pass "two check runs agree byte for byte" \
    || { flunk "two check runs differ"; diff "$tmp/chk1" "$tmp/chk2"; }

sed 's/^col X1 [^ ]* /col X1 400 /' "$tmp/a.sol" > "$tmp/bad.sol"
grep -q '^col X1 400 ' "$tmp/bad.sol" || flunk "the tampered file was not built"
expect_exit 1 "check of an infeasible answer exits 1" \
    "$JAOS" check "$DATA/solve1.mps" "$tmp/bad.sol"
[ "$(line_of primal_feasible)" = "primal_feasible no" ] \
    && pass "it prints 'primal_feasible no'" \
    || flunk "check printed '$(line_of primal_feasible)'"
fi

expect_exit 5 "check with a solution for another model exits 5" \
    "$JAOS" check "$DATA/g2.lp" "$tmp/a.sol"
[ -n "$err" ] && pass "and says why on stderr" || flunk "no message on stderr"
expect_exit 5 "check with a missing solution file exits 5" \
    "$JAOS" check "$DATA/solve1.mps" "$tmp/no-such.sol"
expect_exit 5 "check without SOLUTION is a usage error" \
    "$JAOS" check "$DATA/solve1.mps"
expect_exit 5 "check --tol refuses a word" \
    "$JAOS" check "$DATA/solve1.mps" "$tmp/a.sol" --tol wide
[ "$faulty" -eq 0 ] && expect_exit 0 "check --tol takes a number" \
    "$JAOS" check "$DATA/solve1.mps" "$tmp/a.sol" --tol 1e-6

if [ "$faulty" -eq 0 ]; then
expect_exit 0 "--write-point writes a point file" \
    "$JAOS" solve "$DATA/solve1.mps" --write-point "$tmp/p.pt"
[ "$(grep -cv '^#' "$tmp/p.pt")" -eq 3 ] \
    && pass "one line per column and nothing else" \
    || flunk "the point file has $(grep -cv '^#' "$tmp/p.pt") records"
expect_exit 0 "check --point judges it" \
    "$JAOS" check "$DATA/solve1.mps" --point "$tmp/p.pt"
[ "$(printf '%s\n' "$out" | head -n 1)" = "status point" ] \
    && pass "and says which reader ran" \
    || flunk "check --point began with '$(printf '%s\n' "$out" | head -n 1)'"
[ "$(line_of primal_feasible)" = "primal_feasible yes" ] \
    && pass "and calls the point feasible" \
    || flunk "check --point printed '$(line_of primal_feasible)'"
[ "$(line_of checked_duals)" = "checked_duals no" ] \
    && pass "and says the duals were not checked" \
    || flunk "check --point printed '$(line_of checked_duals)'"
awk '$1 == "row" { print $2, $4 }' "$tmp/a.sol" > "$tmp/p.du"
expect_exit 0 "check --point --duals runs the dual half too" \
    "$JAOS" check "$DATA/solve1.mps" --point "$tmp/p.pt" --duals "$tmp/p.du"
[ "$(line_of checked_duals)" = "checked_duals yes" ] \
    && pass "and says so" \
    || flunk "check --duals printed '$(line_of checked_duals)'"
[ "$(line_of dual_feasible)" = "dual_feasible yes" ] \
    && pass "and the answer is dual feasible" \
    || flunk "check --duals printed '$(line_of dual_feasible)'"
awk '!/^#/ { print $1, $2 + 5 }' "$tmp/p.pt" > "$tmp/bad.pt"
expect_exit 1 "check --point of a point that is not feasible exits 1" \
    "$JAOS" check "$DATA/solve1.mps" --point "$tmp/bad.pt"
[ "$(line_of primal_feasible)" = "primal_feasible no" ] \
    && pass "and says so" \
    || flunk "check of a bad point printed '$(line_of primal_feasible)'"
head -2 "$tmp/p.pt" > "$tmp/short.pt"
expect_exit 5 "check --point of a short file exits 5" \
    "$JAOS" check "$DATA/solve1.mps" --point "$tmp/short.pt"
[ -n "$err" ] && pass "and names what is missing" \
    || flunk "no message on stderr"
fi
expect_exit 5 "check --point and a solution file together is a usage error" \
    "$JAOS" check "$DATA/solve1.mps" "$tmp/a.sol" --point "$tmp/p.pt"
expect_exit 5 "check --duals without --point is a usage error" \
    "$JAOS" check "$DATA/solve1.mps" "$tmp/a.sol" --duals "$tmp/p.du"
expect_exit 5 "check --point with a missing file exits 5" \
    "$JAOS" check "$DATA/solve1.mps" --point "$tmp/no-such.pt"

expect_exit 1 "solve --solution on an infeasible model exits 1" \
    "$JAOS" solve "$DATA/t1.mps" --solution "$tmp/t1.sol"
grep -q '^status infeasible$' "$tmp/t1.sol" \
    && pass "and writes a file that says infeasible" \
    || flunk "t1.sol: $(head -n 3 "$tmp/t1.sol" 2>&1)"
[ "$(grep -c '^ray \(LIM1\|LIM2\|EQ1\) ' "$tmp/t1.sol")" -eq 3 ] \
    && pass "with one ray record per row, under the file's names" \
    || flunk "ray records: $(grep '^ray' "$tmp/t1.sol")"
expect_exit 0 "check of a certificate exits 0" \
    "$JAOS" check "$DATA/t1.mps" "$tmp/t1.sol"
[ "$(printf '%s\n' "$out" | head -n 1)" = "status infeasible" ] \
    && pass "and says the file holds a certificate" \
    || flunk "check began with '$(printf '%s\n' "$out" | head -n 1)'"
[ "$(line_of certified)" = "certified yes" ] && pass "and certifies it" \
    || flunk "check printed '$(line_of certified)'"
for k in sup_columns inf_rows gap; do
    [ -n "$(line_of $k)" ] && pass "it prints a $k line" \
        || flunk "no $k line in: $out"
done
sed 's/^ray \([^ ]*\) .*/ray \1 0/' "$tmp/t1.sol" > "$tmp/t1zero.sol"
expect_exit 1 "check of a zeroed certificate exits 1" \
    "$JAOS" check "$DATA/t1.mps" "$tmp/t1zero.sol"
[ "$(line_of certified)" = "certified no" ] && pass "and says it certifies nothing" \
    || flunk "check printed '$(line_of certified)'"
expect_exit 5 "check of a certificate against another model exits 5" \
    "$JAOS" check "$DATA/solve1.mps" "$tmp/t1.sol"

expect_exit 0 "iis of an infeasible model exits 0" "$JAOS" iis "$DATA/t1.mps"
[ "$(printf '%s\n' "$out" | head -n 1)" = "status infeasible" ] \
    && pass "its first line is the status" \
    || flunk "iis began with '$(printf '%s\n' "$out" | head -n 1)'"
members=$(line_of members | cut -d' ' -f2)
sides=$(printf '%s\n' "$out" | grep -c '^\(row\|col\) [^ ]* \(lower\|upper\)$')
[ -n "$members" ] && [ "$members" -ge 1 ] && [ "$sides" -eq "$members" ] \
    && pass "one side line per member ($members)" \
    || flunk "members=$members but $sides side lines"
[ "$(printf '%s\n' "$out" | grep -c '^\(row \(LIM1\|LIM2\|EQ1\)\|col X[123]\) \(lower\|upper\)$')" -eq "$sides" ] \
    && pass "every side carries the file's own name" \
    || flunk "a side is not named by the file: $(printf '%s\n' "$out" | grep '^\(row\|col\) ')"
for k in candidates solves work_units from_certificate; do
    [ -n "$(line_of $k)" ] && pass "it prints a $k line" \
        || flunk "no $k line in: $out"
done
"$JAOS" iis "$DATA/t1.mps" > "$tmp/iis1"
"$JAOS" iis "$DATA/t1.mps" > "$tmp/iis2"
cmp -s "$tmp/iis1" "$tmp/iis2" && pass "two iis runs agree byte for byte" \
    || { flunk "two iis runs differ"; diff "$tmp/iis1" "$tmp/iis2"; }

expect_exit 1 "iis of an optimal model exits 1" "$JAOS" iis "$DATA/solve1.mps"
[ "$out" = "status optimal" ] && pass "and prints only the status" \
    || flunk "iis of an optimal model printed: $out"
[ -n "$err" ] && pass "and says so on stderr" || flunk "no message on stderr"
if [ "$faulty" -eq 0 ]; then
expect_exit 0 "verify of an infeasible model exits 0" \
    "$JAOS" verify "$DATA/t1.mps" --proof "$tmp/t1.proof"
[ "$(line_of certificate)" = "certificate exact" ] \
    && pass "and says the certificate is exact" \
    || flunk "verify printed '$(line_of certificate)'"
for k in bound_bits capacity_bits blocks largest_block terms; do
    [ -n "$(line_of $k)" ] && pass "verify prints a $k line" \
        || flunk "no $k line in: $out"
done
expect_exit 0 "the derived certificate is judged and holds" \
    "$JAOS" check "$DATA/t1.mps" --proof "$tmp/t1.proof"
[ "$(line_of proof)" = "proof holds" ] \
    && pass "and the independent checker says so" \
    || flunk "check printed '$(line_of proof)'"
grep -q '^ray ' "$tmp/t1.proof" \
    && pass "the proof file carries ray records" \
    || flunk "no ray records in the derived proof file"
fi

expect_exit 5 "iis without a file is a usage error" "$JAOS" iis
expect_exit 5 "iis of a missing file exits 5" "$JAOS" iis "$tmp/no-such.mps"

if [ "$faulty" -eq 0 ]; then
expect_exit 0 "iis --write writes the subsystem" \
    "$JAOS" iis "$DATA/t1.mps" --write "$tmp/sub.mps"
[ -n "$(line_of subsystem_file)" ] && pass "and says where" \
    || flunk "no subsystem_file line"
expect_exit 1 "and the file it wrote is infeasible" \
    "$JAOS" solve "$tmp/sub.mps"
[ "$(line_of status)" = "status infeasible" ] \
    && pass "which is what a subsystem has to be" \
    || flunk "the subsystem solved '$(line_of status)'"
expect_exit 0 "iis --write to LP works too" \
    "$JAOS" iis "$DATA/t1.mps" --write "$tmp/sub.lp"
[ "$(line_of subsystem_rows)" = "subsystem_rows 2" ] \
    && pass "and the subsystem has two of the three rows" \
    || flunk "iis --write printed '$(line_of subsystem_rows)'"
expect_exit 1 "and the LP it wrote is infeasible as well" \
    "$JAOS" solve "$tmp/sub.lp"
expect_exit 0 "iis --write --positional exits 0" \
    "$JAOS" iis "$DATA/t1.mps" --write "$tmp/sp.lp" --positional
grep -q 'C1' "$tmp/sp.lp" && pass "and the subsystem uses positional names" \
    || flunk "no C1 in the positional subsystem"
expect_exit 1 "and it is still infeasible" "$JAOS" solve "$tmp/sp.lp"
expect_exit 0 "relax --apply --positional exits 0" \
    "$JAOS" relax "$DATA/t1.mps" --apply "$tmp/rp.lp" --positional
grep -q 'C1' "$tmp/rp.lp" && pass "and the relaxed model uses them too" \
    || flunk "no C1 in the positional relaxation"
expect_exit 0 "and the relaxed model is feasible" "$JAOS" solve "$tmp/rp.lp"
fi
expect_exit 5 "iis --write to an unknown extension is a usage error" \
    "$JAOS" iis "$DATA/t1.mps" --write "$tmp/sub.txt"
[ ! -e "$tmp/sub.txt" ] && pass "and writes nothing" \
    || flunk "sub.txt was written"
expect_exit 5 "iis --write needs a path" "$JAOS" iis "$DATA/t1.mps" --write
expect_exit 5 "iis refuses an unknown option" \
    "$JAOS" iis "$DATA/t1.mps" --bogus
expect_exit 1 "iis --write on an optimal model exits 1" \
    "$JAOS" iis "$DATA/solve1.mps" --write "$tmp/none.mps"
[ ! -e "$tmp/none.mps" ] && pass "and leaves no file" \
    || flunk "none.mps was written"

expect_exit 0 "relax of an infeasible model exits 0" "$JAOS" relax "$DATA/t1.mps"
for k in total rows_moved cols_moved largest work_units; do
    [ -n "$(line_of $k)" ] && pass "relax prints a $k line" \
        || flunk "no $k line in: $out"
done
moves=$(printf '%s\n' "$out" | grep -c '^\(row\|col\) [^ ]* \(lower\|upper\) ')
counted=$(( $(line_of rows_moved | cut -d' ' -f2) \
          + $(line_of cols_moved | cut -d' ' -f2) ))
[ "$moves" -eq "$counted" ] && pass "one move line per counted move ($moves)" \
    || flunk "rows_moved+cols_moved is $counted and there are $moves lines"
[ "$moves" -ge 1 ] && pass "an infeasible model needs at least one move" \
    || flunk "relax of an infeasible model moved nothing"
[ "$(printf '%s\n' "$out" | grep -c '^\(row \(LIM1\|LIM2\|EQ1\)\|col X[123]\) \(lower\|upper\) ')" -eq "$moves" ] \
    && pass "every move carries the file's own name" \
    || flunk "a move is not named by the file: $out"
"$JAOS" relax "$DATA/t1.mps" > "$tmp/relax1"
"$JAOS" relax "$DATA/t1.mps" > "$tmp/relax2"
cmp -s "$tmp/relax1" "$tmp/relax2" && pass "two relax runs agree byte for byte" \
    || { flunk "two relax runs differ"; diff "$tmp/relax1" "$tmp/relax2"; }

expect_exit 0 "relax of a feasible model exits 0" "$JAOS" relax "$DATA/solve1.mps"
[ "$(line_of total)" = "total 0" ] && pass "and its total is 0" \
    || flunk "relax of a feasible model printed '$(line_of total)'"
expect_exit 0 "relax --rows exits 0" "$JAOS" relax "$DATA/t1.mps" --rows
[ "$(line_of cols_moved)" = "cols_moved 0" ] \
    && pass "and moves no column bound" \
    || flunk "relax --rows printed '$(line_of cols_moved)'"
expect_exit 0 "relax --cols exits 0" "$JAOS" relax "$DATA/t1.mps" --cols
[ "$(line_of rows_moved)" = "rows_moved 0" ] \
    && pass "and moves no row bound" \
    || flunk "relax --cols printed '$(line_of rows_moved)'"
expect_exit 0 "relax --apply exits 0" \
    "$JAOS" relax "$DATA/t1.mps" --apply "$tmp/relaxed.mps"
expect_exit 0 "and the model it wrote solves" \
    "$JAOS" solve "$tmp/relaxed.mps"
[ "$(line_of status)" = "status optimal" ] \
    && pass "to an optimum, where the original was infeasible" \
    || flunk "the relaxed model solved '$(line_of status)'"
expect_exit 0 "solve --check on a MIP exits 0" \
    "$JAOS" solve "$DATA/t4_int.mps" --check
[ "$(line_of checked_duals)" = "checked_duals no" ] \
    && pass "and leaves the dual half alone" \
    || flunk "a MIP printed '$(line_of checked_duals)'"
if [ "$faulty" -eq 0 ]; then
[ "$(line_of check_ok)" = "check_ok yes" ] \
    && pass "and the primal half passes it" \
    || flunk "a MIP printed '$(line_of check_ok)'"
fi
expect_exit 0 "solve --check on an LP still judges the duals" \
    "$JAOS" solve "$DATA/solve1.mps" --check
[ "$(line_of checked_duals)" = "checked_duals yes" ] \
    && pass "and says so" \
    || flunk "an LP printed '$(line_of checked_duals)'"
if [ "$faulty" -eq 0 ]; then
[ "$(line_of check_ok)" = "check_ok yes" ] \
    && pass "and passes" \
    || flunk "an LP printed '$(line_of check_ok)'"
fi

expect_exit 1 "the SOS model is infeasible" "$JAOS" solve "$DATA/relax_sos.mps"
expect_exit 0 "relax of it exits 0" "$JAOS" relax "$DATA/relax_sos.mps" --rows
[ "$(line_of total)" = "total 2" ] \
    && pass "and the SOS set costs a move of 2" \
    || flunk "relax of the SOS model printed '$(line_of total)'"
expect_exit 0 "relax --apply on it exits 0" \
    "$JAOS" relax "$DATA/relax_sos.mps" --rows --apply "$tmp/rsos.mps"
expect_exit 0 "and the model it wrote solves" "$JAOS" solve "$tmp/rsos.mps"
[ "$(line_of status)" = "status optimal" ] \
    && pass "to an optimum, the SOS set carried through" \
    || flunk "the relaxed SOS model solved '$(line_of status)'"
expect_exit 5 "relax --apply to a name neither writer takes is a usage error" \
    "$JAOS" relax "$DATA/t1.mps" --apply "$tmp/relaxed.txt"
expect_exit 5 "relax --apply without a path is a usage error" \
    "$JAOS" relax "$DATA/t1.mps" --apply
if [ "$faulty" -eq 0 ]; then
expect_exit 0 "relax --cols finds the integer point four box rounds out" \
    "$JAOS" relax "$DATA/relax_rounds.mps" --cols
[ "$(line_of total)" = "total 5" ] \
    && pass "and the total is the move to (3, 2)" \
    || flunk "relax --cols on relax_rounds.mps printed '$(line_of total)'"
[ "$(line_of cols_moved)" = "cols_moved 2" ] \
    && pass "and both columns moved" \
    || flunk "relax --cols printed '$(line_of cols_moved)'"
expect_exit 0 "relax --cols --apply writes the moved snap model" \
    "$JAOS" relax "$DATA/relax_snap.mps" --cols --apply "$tmp/snap.mps"
expect_exit 0 "and the moved model solves" "$JAOS" solve "$tmp/snap.mps"
[ "$(line_of status)" = "status optimal" ] \
    && pass "to an optimum: the integer column's move landed on the integer" \
    || flunk "the moved snap model solved '$(line_of status)'"
fi
expect_exit 5 "relax --cols on the runaway model stops at a work limit" \
    "$JAOS" relax "$DATA/relax_runaway.mps" --cols --work-limit 2000000
if [ "$faulty" -eq 0 ]; then
case "$err" in
    *"work limit"*) pass "and says the work limit stopped it" ;;
    *) flunk "the stopped relax said '$err'" ;;
esac
fi
expect_exit 5 "relax --cols on the runaway model ends with no work limit" \
    "$JAOS" relax "$DATA/relax_runaway.mps" --cols
if [ "$faulty" -eq 0 ]; then
case "$err" in
    *"no point in the columns' box widened by"*)
        pass "and names the widest box it tried" ;;
    *) flunk "the capped relax said '$err'" ;;
esac
case "$err" in
    *"none in any box"*)
        pass "and proves from the equality rows that no box holds a point" ;;
    *) flunk "the capped relax proved nothing: '$err'" ;;
esac
fi
expect_exit 5 "relax --cols on Pugh's four one-sided rows ends by itself" \
    "$JAOS" relax "$DATA/relax_pugh.mps" --cols
if [ "$faulty" -eq 0 ]; then
case "$err" in
    *"none in any box: the rows together"*"leave no integer point")
        pass "and proves from the rows together that no box holds a point" ;;
    *) flunk "relax --cols on relax_pugh.mps said '$err'" ;;
esac
fi
expect_exit 5 "relax --work-limit needs a number" \
    "$JAOS" relax "$DATA/t1.mps" --work-limit x
expect_exit 5 "relax --work-limit needs a positive number" \
    "$JAOS" relax "$DATA/t1.mps" --work-limit 0
expect_exit 5 "relax --work-limit needs a value" \
    "$JAOS" relax "$DATA/t1.mps" --work-limit
expect_exit 5 "ranging --work-limit stops the solve" \
    "$JAOS" ranging bench/instances/afiro.mps --work-limit 100
expect_exit 5 "iis --work-limit stops the solve" \
    "$JAOS" iis "$DATA/t1.mps" --work-limit 100
expect_exit 5 "verify --work-limit stops the solve" \
    "$JAOS" verify bench/instances/afiro.mps --work-limit 100
if [ "$faulty" -eq 0 ]; then
expect_exit 0 "verify --work-limit large enough still proves" \
    "$JAOS" verify "$DATA/solve1.mps" --work-limit 100000000
fi
expect_exit 5 "relax without a file is a usage error" "$JAOS" relax
expect_exit 5 "relax of a missing file exits 5" "$JAOS" relax "$tmp/no-such.mps"
expect_exit 5 "relax with an unknown option is a usage error" \
    "$JAOS" relax "$DATA/t1.mps" --both

if [ "$faulty" -eq 0 ]; then
expect_exit 0 "verify of a small optimum exits 0" "$JAOS" verify "$DATA/solve1.mps"
[ "$(line_of proof)" = "proof optimal" ] && pass "it prints 'proof optimal'" \
    || flunk "verify printed '$(line_of proof)'"
[ "$(line_of stage)" = "stage none" ] && pass "and 'stage none'" \
    || flunk "verify printed '$(line_of stage)'"
for k in bound_bits capacity_bits blocks largest_block bytes_held terms; do
    [ -n "$(line_of $k)" ] && pass "it prints a $k line" \
        || flunk "no $k line in: $out"
done
[ -z "$(line_of at_row)" ] && [ -z "$(line_of violation)" ] \
    && pass "a proved basis names no breaking row" \
    || flunk "a proved basis printed a breaking row or a violation"
"$JAOS" verify "$DATA/solve1.mps" > "$tmp/ver1"
"$JAOS" verify "$DATA/solve1.mps" > "$tmp/ver2"
cmp -s "$tmp/ver1" "$tmp/ver2" && pass "two verify runs agree byte for byte" \
    || { flunk "two verify runs differ"; diff "$tmp/ver1" "$tmp/ver2"; }
expect_exit 0 "verify --values exits 0 on a proved optimum" \
    "$JAOS" verify "$DATA/solve1.mps" --values
[ "$(line_of 'x X1')" = "x X1 4" ] && [ "$(line_of 'x X2')" = "x X2 3" ] \
    && [ "$(line_of 'x X3')" = "x X3 3" ] \
    && pass "it prints every column's exact value under its name" \
    || flunk "exact values: $(printf '%s\n' "$out" | grep '^x ')"
[ "$(printf '%s\n' "$out" | grep -c '^y \(DEMAND\|CAP1\|CAP2\) ')" -eq 3 ] \
    && pass "and every row's exact dual" \
    || flunk "exact duals: $(printf '%s\n' "$out" | grep '^y ')"
[ "$(line_of objective_exact)" = "objective_exact 29" ] \
    && pass "and the exact objective" \
    || flunk "verify printed '$(line_of objective_exact)'"
expect_exit 0 "verify without --values prints no values" \
    "$JAOS" verify "$DATA/solve1.mps"
[ -z "$(line_of objective_exact)" ] && pass "and no objective_exact line" \
    || flunk "verify printed values without being asked"
fi
expect_exit 5 "verify refuses an unknown option" \
    "$JAOS" verify "$DATA/solve1.mps" --bogus

if [ "$faulty" -eq 0 ]; then
expect_exit 0 "verify of an unbounded model exits 0" \
    "$JAOS" verify "$DATA/unbounded.mps" --proof "$tmp/u.proof"
[ "$(line_of ray)" = "ray exact" ] && pass "and says the ray is exact" \
    || flunk "verify printed '$(line_of ray)'"
expect_exit 0 "the derived ray is judged and holds" \
    "$JAOS" check "$DATA/unbounded.mps" --proof "$tmp/u.proof"
[ "$(line_of proof)" = "proof holds" ] \
    && pass "and the independent checker says so" \
    || flunk "check printed '$(line_of proof)'"
fi
expect_exit 5 "verify without a file is a usage error" "$JAOS" verify

if [ "$faulty" -eq 0 ]; then
expect_exit 0 "--write-basis then verify --basis exits 0" \
    "$JAOS" solve "$DATA/solve1.mps" --write-basis "$tmp/v.bas"
expect_exit 0 "verify --basis proves the solve's own basis" \
    "$JAOS" verify "$DATA/solve1.mps" --basis "$tmp/v.bas"
[ "$(line_of proof)" = "proof optimal" ] && pass "and says optimal" \
    || flunk "verify --basis printed '$(line_of proof)'"
[ -z "$(line_of status)" ] && pass "and never solved the model" \
    || flunk "verify --basis printed a status line, so it solved"
printf 'NAME          SLACK\nENDATA\n' > "$tmp/slack.bas"
expect_exit 1 "verify --basis of the slack basis exits 1" \
    "$JAOS" verify "$DATA/solve1.mps" --basis "$tmp/slack.bas"
[ "$(line_of proof)" = "proof broken" ] && pass "and says broken" \
    || flunk "verify --basis printed '$(line_of proof)'"
expect_exit 0 "verify --basis writes a proof file of an outside basis" \
    "$JAOS" verify "$DATA/solve1.mps" --basis "$tmp/v.bas" \
    --proof "$tmp/v.proof"
expect_exit 0 "and the independent checker judges it" \
    "$JAOS" check "$DATA/solve1.mps" --proof "$tmp/v.proof"
[ "$(line_of proof)" = "proof holds" ] && pass "and it holds" \
    || flunk "check printed '$(line_of proof)'"
fi
expect_exit 5 "verify --basis needs a path" \
    "$JAOS" verify "$DATA/solve1.mps" --basis
expect_exit 5 "verify --basis with a missing file exits 5" \
    "$JAOS" verify "$DATA/solve1.mps" --basis "$tmp/no-such.bas"

if [ "$faulty" -eq 0 ]; then
if [ "$faulty" -eq 0 ]; then
  P="$tmp/g1.proof"
  expect_exit 0 "verify --proof writes a proof file" \
      "$JAOS" verify "$DATA/g1.lp" --proof "$P"
  [ -s "$P" ] && pass "the file is not empty" || flunk "no proof file"
  grep -q "^proof optimal$" "$P" && pass "it says what it proves" \
      || flunk "no proof line"
  grep -q "^objective " "$P" && pass "and carries an exact objective" \
      || flunk "no objective line"
  expect_exit 0 "check --proof takes it" \
      "$JAOS" check "$DATA/g1.lp" --proof "$P"
  [ "$(line_of primal)" = "primal ok" ] && pass "primal ok" \
      || flunk "primal: $(line_of primal)"
  [ "$(line_of dual)" = "dual ok" ] && pass "dual ok" \
      || flunk "dual: $(line_of dual)"
  [ "$(line_of objective)" = "objective ok" ] && pass "objective ok" \
      || flunk "objective: $(line_of objective)"
  sed -i "s/^col z 8$/col z 7/" "$P"
  expect_exit 1 "check --proof refuses a moved value" \
      "$JAOS" check "$DATA/g1.lp" --proof "$P"
  [ "$(line_of proof)" = "proof broken" ] && pass "and says so" \
      || flunk "verdict: $(line_of proof)"
  Q="$tmp/inf.proof"
  expect_exit 1 "solve --proof writes an infeasible certificate" \
      "$JAOS" solve bench/instances-infeas/bgdbg1.mps --proof "$Q"
  grep -q "^proof infeasible$" "$Q" && pass "and says what it claims" \
      || flunk "no infeasible line"
  expect_exit 0 "check --proof takes the certificate" \
      "$JAOS" check bench/instances-infeas/bgdbg1.mps --proof "$Q"
  [ "$(line_of claims)" = "claims infeasible" ] && pass "as a certificate" \
      || flunk "claims: $(line_of claims)"
  [ "$(line_of proof)" = "proof holds" ] && pass "and it holds exactly" \
      || flunk "verdict: $(line_of proof)"
  rm -f "$Q"
  rm -f "$P"
fi
expect_exit 5 "check refuses a solution and a proof at once" \
    "$JAOS" check "$DATA/g1.lp" some.sol --proof some.proof
expect_exit 5 "check refuses --proof with no path" \
    "$JAOS" check "$DATA/g1.lp" --proof
expect_exit 0 "solve prints what presolve removed" \
    "$JAOS" solve bench/instances/afiro.mps
if [ "$nopresolve" -eq 1 ]; then
  [ -z "$(line_of presolve_rounds)" ] && pass "and prints none with presolve out" \
      || flunk "presolve lines under -DJAOS_NO_PRESOLVE: $(line_of presolve_rounds)"
else
  [ "$(line_of presolve_rounds)" = "presolve_rounds 1" ] && pass "in one round" \
      || flunk "rounds: $(line_of presolve_rounds)"
  [ "$(line_of presolve_rows)" = "presolve_rows 17" ] && pass "27 rows down to 17 with the aggregator" \
      || flunk "rows: $(line_of presolve_rows)"
fi
expect_exit 0 "stats reads a model" \
    "$JAOS" stats "$DATA/g_int.lp"
r=$(line_of rows | cut -d" " -f2)
c=$(line_of columns | cut -d" " -f2)
rk=$(( $(line_of equality_rows | cut -d" " -f2) + $(line_of ranged_rows | cut -d" " -f2) + $(line_of one_sided_rows | cut -d" " -f2) + $(line_of free_rows | cut -d" " -f2) ))
ck=$(( $(line_of fixed_columns | cut -d" " -f2) + $(line_of ranged_columns | cut -d" " -f2) + $(line_of one_sided_columns | cut -d" " -f2) + $(line_of free_columns | cut -d" " -f2) ))
[ "$rk" = "$r" ] && pass "the row kinds partition the rows" \
    || flunk "row kinds $rk of $r"
[ "$ck" = "$c" ] && pass "the column kinds partition the columns" \
    || flunk "column kinds $ck of $c"
[ "$(line_of integer_columns)" = "integer_columns 2" ] && pass "and count the integers" \
    || flunk "integers: $(line_of integer_columns)"
expect_exit 5 "stats takes one file" \
    "$JAOS" stats "$DATA/g_int.lp" "$DATA/g1.lp"
expect_exit 0 "--cutoff parses" \
    "$JAOS" solve "$DATA/g_int.lp" --cutoff 1e9
expect_exit 1 "a cutoff nothing beats ends infeasible" \
    "$JAOS" solve "$DATA/g_int.lp" --cutoff -1e9
expect_exit 5 "--cutoff needs a number" \
    "$JAOS" solve "$DATA/g_int.lp" --cutoff banana
expect_exit 0 "ranging of an optimum exits 0" "$JAOS" ranging "$DATA/solve1.mps"
[ "$(printf '%s\n' "$out" | head -n 1)" = "status optimal" ] \
    && pass "its first line is the status" \
    || flunk "ranging began with '$(printf '%s\n' "$out" | head -n 1)'"
[ "$(printf '%s\n' "$out" | grep -c '^cost X[123] [^ ]* [^ ]*$')" -eq 3 ] \
    && pass "three cost lines of two numbers, named by the file" \
    || flunk "cost lines: $(printf '%s\n' "$out" | grep '^cost')"
[ "$(printf '%s\n' "$out" | grep -c '^rhs \(DEMAND\|CAP1\|CAP2\) [^ ]* [^ ]* [^ ]* [^ ]*$')" -eq 3 ] \
    && pass "three rhs lines of four numbers, named by the file" \
    || flunk "rhs lines: $(printf '%s\n' "$out" | grep '^rhs')"
[ "$(printf '%s\n' "$out" | grep -c '^bound X[123] [^ ]* [^ ]* [^ ]* [^ ]*$')" -eq 3 ] \
    && pass "three bound lines of four numbers, named by the file" \
    || flunk "bound lines: $(printf '%s\n' "$out" | grep '^bound')"
[ "$(printf '%s\n' "$out" | wc -l)" -eq 10 ] \
    && pass "and nothing else" \
    || flunk "ranging printed $(printf '%s\n' "$out" | wc -l) lines"
printf '%s\n' "$out" | grep -qi 'nan' && flunk "ranging printed a NaN" \
    || pass "no NaN in the intervals"
printf '%s\n' "$out" | awk '$1 == "cost" && $2 == "X1" {
    lo = ($3 == "-inf") ? -1e300 : $3 + 0; hi = ($4 == "inf") ? 1e300 : $4 + 0;
    found = 1; exit !(lo <= 2 && 2 <= hi) } END { if (!found) exit 1 }' \
    && pass "the cost interval of column X1 contains its cost" \
    || flunk "cost X1 interval does not contain 2: $(line_of 'cost X1')"
"$JAOS" ranging "$DATA/solve1.mps" > "$tmp/rng1"
"$JAOS" ranging "$DATA/solve1.mps" > "$tmp/rng2"
cmp -s "$tmp/rng1" "$tmp/rng2" && pass "two ranging runs agree byte for byte" \
    || { flunk "two ranging runs differ"; diff "$tmp/rng1" "$tmp/rng2"; }
fi

expect_exit 5 "ranging of an infeasible model exits 5" "$JAOS" ranging "$DATA/t1.mps"
[ -n "$err" ] && pass "and says so on stderr" || flunk "no message on stderr"
expect_exit 5 "ranging with two files is a usage error" \
    "$JAOS" ranging "$DATA/solve1.mps" "$DATA/t1.mps"

expect_exit 5 "ranging of a QP exits 5" "$JAOS" ranging "$DATA/g_quad.lp"
case "$err" in
    *quadratic*) pass "and names the quadratic term" ;;
    *) flunk "ranging of a QP said '$err'" ;;
esac
expect_exit 5 "verify of a QP exits 5" "$JAOS" verify "$DATA/g_quad.lp"
case "$err" in
    *quadratic*) pass "and names the quadratic term" ;;
    *) flunk "verify of a QP said '$err'" ;;
esac

expect_exit 5 "ranging of a MIP exits 5" "$JAOS" ranging "$DATA/t4_int.mps"
case "$err" in
    *MIP*) pass "and says the model is a MIP" ;;
    *) flunk "ranging of a MIP said '$err'" ;;
esac
expect_exit 5 "verify of a MIP exits 5" "$JAOS" verify "$DATA/t4_int.mps"
case "$err" in
    *MIP*) pass "and says the model is a MIP" ;;
    *) flunk "verify of a MIP said '$err'" ;;
esac
expect_exit 5 "ranging refuses a MIP before it solves" \
    "$JAOS" ranging "$DATA/t4_int.mps" --work-limit 1
case "$err" in
    *MIP*) pass "and names the MIP, not the work limit" ;;
    *) flunk "ranging of a MIP under a work limit said '$err'" ;;
esac
expect_exit 5 "verify refuses a MIP before it solves" \
    "$JAOS" verify "$DATA/t4_int.mps" --work-limit 1
case "$err" in
    *MIP*) pass "and names the MIP, not the work limit" ;;
    *) flunk "verify of a MIP under a work limit said '$err'" ;;
esac
expect_exit 5 "ranging of an SOS model exits 5" "$JAOS" ranging "$DATA/g_sos.mps"
case "$err" in
    *MIP*) pass "and says the model is a MIP" ;;
    *) flunk "ranging of an SOS model said '$err'" ;;
esac
expect_exit 5 "verify of an SOS model exits 5" "$JAOS" verify "$DATA/g_sos.mps"
case "$err" in
    *MIP*) pass "and says the model is a MIP" ;;
    *) flunk "verify of an SOS model said '$err'" ;;
esac
"$JAOS" verify "$DATA/solve1.mps" --proof "$tmp/lp.proof" > /dev/null 2>&1
expect_exit 5 "an LP's proof is not checked against a MIP" \
    "$JAOS" check "$DATA/t4_int.mps" --proof "$tmp/lp.proof"
case "$err" in
    *MIP*) pass "and says the model is a MIP" ;;
    *) flunk "check --proof against a MIP said '$err'" ;;
esac

if [ "$fail" -ne 0 ]; then
    echo "tests/cli.sh: FAILED"
    exit 1
fi
echo "tests/cli.sh: all checks passed"
