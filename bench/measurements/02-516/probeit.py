# probeit.py TREE — a strong-branching probe's cap is also JAOS_PIT iterations at the node's work per iteration; JAOS_PIT_ROOT keeps it to the root
import io, sys
p = sys.argv[1] + '/src/mip.c'
s = io.open(p, encoding='utf-8').read()
def rep(a, b):
    global s
    assert s.count(a) == 1, a
    s = s.replace(a, b)
rep("""        int64_t node_work = rec.node_work;
""", """        int64_t node_work = rec.node_work;
        const int64_t node_iters = rec.last_iters;
""")
rep("""                const double c = ceil(probe_cap * (double)node_work);
                cap = c < 1.0 ? 1 : (int64_t)c;
            }
""", """                const double c = ceil(probe_cap * (double)node_work);
                cap = c < 1.0 ? 1 : (int64_t)c;
            }
            {
                const char *pe = getenv("JAOS_PIT");
                const int64_t pit = pe != nullptr ? atoll(pe) : 0;
                if (pit > 0 && node_iters > 0 &&
                    (getenv("JAOS_PIT_ROOT") == nullptr || nodes == 1)) {
                    const double c = ceil((double)node_work * (double)pit /
                                          (double)node_iters);
                    const int64_t ci = c < 1.0 ? 1 : (int64_t)c;
                    if (cap == 0 || ci < cap)
                        cap = ci;
                }
            }
""")
io.open(p, 'w', encoding='utf-8', newline='\n').write(s)
