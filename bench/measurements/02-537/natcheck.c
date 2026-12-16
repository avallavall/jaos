/* natcheck.c — reads "op a b" lines in decimal and writes the result of src/exact.c's operation; natfuzz.py compares it with Python's integers. Build it against libjaos.a with -Isrc -Iinclude */
#include "jaos_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void put(const jm_nat *a)
{
    jm_rational r = {0};
    jm_rational_set_i64(&r, 1);
    if (!jm_nat_copy(&r.num.mag, a))
        exit(3);
    r.num.sign = jm_nat_is_zero(a) ? 0 : 1;
    char *const s = jm_rational_decimal(&r);
    if (s == nullptr)
        exit(4);
    fputs(s, stdout);
    free(s);
    jm_rational_free(&r);
}

int main(void)
{
    char *line = nullptr;
    size_t cap = 0;
    (void)jm_exact_limbs_set(INT32_MAX);
    while (getline(&line, &cap, stdin) > 0) {
        char *const op = strtok(line, " \n"), *const x = strtok(nullptr, " \n"),
                    *const y = strtok(nullptr, " \n");
        jm_rational a = {0}, b = {0};
        if (!jm_rational_from_decimal(&a, x) || !jm_rational_from_decimal(&b, y))
            return 2;
        jm_nat r = {0}, s = {0};
        bool ok = true, found = true;
        int32_t sign = 1;
        switch (*op) {
        case '*': ok = jm_nat_mul(&r, &a.num.mag, &b.num.mag); break;
        case '/': ok = jm_nat_divmod(&r, &s, &a.num.mag, &b.num.mag); break;
        case 'e': ok = jm_nat_divexact(&r, &a.num.mag, &b.num.mag); break;
        case 'g': ok = jm_nat_gcd(&r, &a.num.mag, &b.num.mag); break;
        default: ok = jm_nat_reconstruct(&a.num.mag, &b.num.mag, 64, &r, &s, &sign, &found);
        }
        if (!ok || !found) {
            puts(ok ? "none" : "fail");
        } else {
            if (sign < 0)
                putchar('-');
            put(&r);
            putchar(' ');
            put(&s);
            putchar('\n');
        }
        jm_rational_free(&a);
        jm_rational_free(&b);
        jm_nat_free(&r);
        jm_nat_free(&s);
    }
    free(line);
    return 0;
}
