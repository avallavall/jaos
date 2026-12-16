/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos_internal.h"

#include <string.h>

__extension__ typedef unsigned __int128 wide;

constexpr int64_t WORDS_KARATSUBA = 32;

static uint64_t words_add(uint64_t *z, const uint64_t *x, const uint64_t *y, int64_t n)
{
    uint64_t c = 0;
    for (int64_t i = 0; i < n; i++) {
        const uint64_t s = x[i] + c, t = s + y[i];
        c = (uint64_t)(s < c) | (uint64_t)(t < s);
        z[i] = t;
    }
    return c;
}

static uint64_t words_sub(uint64_t *z, const uint64_t *x, const uint64_t *y, int64_t n)
{
    uint64_t c = 0;
    for (int64_t i = 0; i < n; i++) {
        const uint64_t a = x[i], b = y[i], s = a - b, t = s - c;
        c = (uint64_t)(a < b) | (uint64_t)(s < c);
        z[i] = t;
    }
    return c;
}

static uint64_t words_carry(uint64_t *z, int64_t n, uint64_t c)
{
    for (int64_t i = 0; c != 0 && i < n; i++) {
        z[i] += c;
        c = z[i] < c;
    }
    return c;
}

static int words_cmp(const uint64_t *x, const uint64_t *y, int64_t n)
{
    for (int64_t i = n - 1; i >= 0; i--)
        if (x[i] != y[i])
            return x[i] < y[i] ? -1 : 1;
    return 0;
}

static bool words_gap(uint64_t *z, const uint64_t *x, int64_t xn, const uint64_t *y,
                      int64_t yn)
{
    const bool longer = xn > yn && x[xn - 1] != 0;
    if (longer || words_cmp(x, y, yn) >= 0) {
        uint64_t c = words_sub(z, x, y, yn);
        for (int64_t i = yn; i < xn; i++) {
            z[i] = x[i] - c;
            c = x[i] < c;
        }
        return false;
    }
    (void)words_sub(z, y, x, yn);
    for (int64_t i = yn; i < xn; i++)
        z[i] = 0;
    return true;
}

static void mul_plain(uint64_t *z, const uint64_t *x, int64_t xn, const uint64_t *y,
                      int64_t yn)
{
    memset(z, 0, (size_t)(xn + yn) * sizeof *z);
    for (int64_t j = 0; j < yn; j++) {
        const uint64_t f = y[j];
        uint64_t c = 0;
        for (int64_t i = 0; i < xn; i++) {
            const wide t = (wide)f * x[i] + z[i + j] + c;
            z[i + j] = (uint64_t)t;
            c = (uint64_t)(t >> 64);
        }
        z[xn + j] = c;
    }
}

static void mul_same(uint64_t *z, const uint64_t *x, const uint64_t *y, int64_t n,
                     uint64_t *t)
{
    if (n < WORDS_KARATSUBA) {
        mul_plain(z, x, n, y, n);
        return;
    }
    const int64_t h = (n + 1) / 2, l = n - h;
    const bool sx = words_gap(z, x, h, x + h, l);
    const bool sy = words_gap(z + h, y, h, y + h, l);
    uint64_t *const m = t + 2 * h;
    mul_same(t, z, z + h, h, m);
    mul_same(z, x, y, h, m);
    mul_same(z + 2 * h, x + h, y + h, l, m);
    const uint64_t c = words_add(m, z, z + 2 * h, 2 * l);
    memcpy(m + 2 * l, z + 2 * l, (size_t)(2 * h - 2 * l) * sizeof *m);
    m[2 * h] = words_carry(m + 2 * l, 2 * h - 2 * l, c);
    if (sx == sy)
        m[2 * h] -= words_sub(m, m, t, 2 * h);
    else
        m[2 * h] += words_add(m, m, t, 2 * h);
    const uint64_t d = words_add(z + h, z + h, m, 2 * h + 1);
    (void)words_carry(z + 3 * h + 1, 2 * n - 3 * h - 1, d);
}

int64_t jm_words_mul_room(int64_t xn, int64_t yn)
{
    const int64_t n = xn < yn ? xn : yn;
    return n < WORDS_KARATSUBA ? 0 : 12 * n + 128;
}

void jm_words_mul(uint64_t *z, const uint64_t *x, int64_t xn, const uint64_t *y,
                  int64_t yn, uint64_t *t)
{
    if (xn < yn) {
        jm_words_mul(z, y, yn, x, xn, t);
        return;
    }
    if (yn < WORDS_KARATSUBA) {
        mul_plain(z, x, xn, y, yn);
        return;
    }
    if (xn == yn) {
        mul_same(z, x, y, xn, t);
        return;
    }
    memset(z, 0, (size_t)(xn + yn) * sizeof *z);
    for (int64_t at = 0; at < xn; at += yn) {
        const int64_t n = xn - at < yn ? xn - at : yn;
        jm_words_mul(t, y, yn, x + at, n, t + 2 * yn);
        const uint64_t c = words_add(z + at, z + at, t, yn + n);
        (void)words_carry(z + at + yn + n, xn - at - n, c);
    }
}

static uint64_t half_digit(uint64_t *rest, uint64_t next, uint64_t d)
{
    const uint64_t dh = d >> 32, dl = d & 0xffffffffu;
    uint64_t q = *rest / dh, r = *rest % dh;
    while (q >> 32 != 0 || q * dl > ((r << 32) | next)) {
        q--;
        r += dh;
        if (r >> 32 != 0)
            break;
    }
    *rest = (*rest << 32) + next - q * d;
    return q;
}

uint64_t jm_words_div_pair(uint64_t hi, uint64_t lo, uint64_t d)
{
    const uint64_t up = half_digit(&hi, lo >> 32, d);
    return (up << 32) + half_digit(&hi, lo & 0xffffffffu, d);
}

static uint64_t reciprocal(uint64_t d)
{
    return jm_words_div_pair(~d, UINT64_MAX, d);
}

static uint64_t div_word(uint64_t hi, uint64_t lo, uint64_t d, uint64_t inv, uint64_t *r)
{
    const wide p = (wide)inv * hi + (((wide)hi << 64) | lo);
    uint64_t q = (uint64_t)(p >> 64) + 1;
    uint64_t rest = lo - q * d;
    if (rest > (uint64_t)p) {
        q--;
        rest += d;
    }
    if (rest >= d) {
        q++;
        rest -= d;
    }
    *r = rest;
    return q;
}

uint64_t jm_words_div_one(uint64_t *a, int64_t n, uint64_t d)
{
    const uint64_t inv = reciprocal(d);
    uint64_t r = 0;
    for (int64_t i = n - 1; i >= 0; i--)
        a[i] = div_word(r, a[i], d, inv, &r);
    return r;
}

static void div_plain(uint64_t *q, uint64_t *a, int64_t qn, const uint64_t *b, int64_t n)
{
    const uint64_t top = b[n - 1], next = n > 1 ? b[n - 2] : 0, inv = reciprocal(top);
    for (int64_t j = qn - 1; j >= 0; j--) {
        uint64_t *const u = a + j;
        uint64_t qh, rh;
        bool over = false;
        if (u[n] >= top) {
            qh = UINT64_MAX;
            rh = u[n - 1] + top;
            over = rh < top;
        } else {
            qh = div_word(u[n], u[n - 1], top, inv, &rh);
        }
        while (!over && n > 1 && (wide)qh * next > (((wide)rh << 64) | u[n - 2])) {
            qh--;
            rh += top;
            over = rh < top;
        }
        uint64_t c = 0;
        for (int64_t i = 0; i < n; i++) {
            const wide p = (wide)qh * b[i] + c;
            const uint64_t lo = (uint64_t)p, was = u[i];
            u[i] = was - lo;
            c = (uint64_t)(p >> 64) + (uint64_t)(was < lo);
        }
        const uint64_t was = u[n];
        u[n] = was - c;
        if (was < c) {
            qh--;
            u[n] += words_add(u, u, b, n);
        }
        q[j] = qh;
    }
}

static void div_two(uint64_t *q, uint64_t *a, const uint64_t *b, int64_t n, uint64_t *t);

static void div_three(uint64_t *q, uint64_t *a, const uint64_t *b, int64_t h, uint64_t *t)
{
    int64_t over = 0;
    if (words_cmp(a + 2 * h, b + h, h) < 0) {
        div_two(q, a + h, b + h, h, t);
    } else {
        memset(q, 0xff, (size_t)h * sizeof *q);
        over = (int64_t)words_add(a + h, a + h, b + h, h);
    }
    mul_same(t, q, b, h, t + 2 * h);
    over -= (int64_t)words_sub(a, a, t, 2 * h);
    while (over < 0) {
        for (int64_t i = 0; i < h && q[i]-- == 0; i++) {}
        over += (int64_t)words_add(a, a, b, 2 * h);
    }
}

static void div_two(uint64_t *q, uint64_t *a, const uint64_t *b, int64_t n, uint64_t *t)
{
    if (n % 2 != 0 || n < JM_WORDS_SPLIT) {
        div_plain(q, a, n, b, n);
        return;
    }
    const int64_t h = n / 2;
    div_three(q + h, a + h, b, h, t);
    div_three(q, a, b, h, t);
}

int64_t jm_words_div_size(int64_t qn, int64_t n)
{
    if (qn < JM_WORDS_SPLIT || n < JM_WORDS_SPLIT)
        return n;
    int64_t piece = n, pieces = 1;
    while (piece >= JM_WORDS_SPLIT) {
        piece = (piece + 1) / 2;
        pieces *= 2;
    }
    return piece * pieces;
}

void jm_words_div(uint64_t *q, uint64_t *a, int64_t qn, const uint64_t *b, int64_t n,
                  uint64_t *t)
{
    if (t == nullptr) {
        div_plain(q, a, qn, b, n);
        return;
    }
    for (int64_t at = qn - n; at >= 0; at -= n)
        div_two(q + at, a + at, b, n, t);
}

void jm_words_div_exact(uint64_t *z, uint64_t *a, int64_t qn, const uint64_t *b, int64_t n)
{
    uint64_t inv = b[0];
    for (int k = 0; k < 5; k++)
        inv *= 2u - b[0] * inv;
    for (int64_t i = 0; i < qn; i++) {
        const uint64_t f = a[i] * inv;
        z[i] = f;
        if (f == 0)
            continue;
        const int64_t most = n < qn - i ? n : qn - i;
        uint64_t c = 0;
        for (int64_t j = 0; j < most; j++) {
            const wide p = (wide)f * b[j] + c;
            const uint64_t lo = (uint64_t)p, was = a[i + j];
            a[i + j] = was - lo;
            c = (uint64_t)(p >> 64) + (uint64_t)(was < lo);
        }
        for (int64_t j = i + most; c != 0 && j < qn; j++) {
            const uint64_t was = a[j];
            a[j] = was - c;
            c = was < c;
        }
    }
}
