/*
 * SPDX-FileCopyrightText: 2026 AIoT Agent Platform Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include "aiot_ed25519.h"

#include <string.h>

/* ==========================================================================
 * Pure C11 FIPS 180-4 SHA-512
 * ========================================================================== */

static const uint64_t SHA512_K[80] = {
    0x428a2f98d728ae22ULL, 0x7137449123ef65cdULL,
    0xb5c0fbcfec4d3b2fULL, 0xe9b5dba58189dbbcULL,
    0x3956c25bf348b538ULL, 0x59f111f1b605d019ULL,
    0x923f82a4af194f9bULL, 0xab1c5ed5da6d8118ULL,
    0xd807aa98a3030242ULL, 0x12835b0145706fbeULL,
    0x243185be4ee4b28cULL, 0x550c7dc3d5ffb4e2ULL,
    0x72be5d74f27b896fULL, 0x80deb1fe3b1696b1ULL,
    0x9bdc06a725c71235ULL, 0xc19bf174cf692694ULL,
    0xe49b69c19ef14ad2ULL, 0xefbe4786384f25e3ULL,
    0x0fc19dc68b8cd5b5ULL, 0x240ca1cc77ac9c65ULL,
    0x2de92c6f592b0275ULL, 0x4a7484aa6ea6e483ULL,
    0x5cb0a9dcbd41fbd4ULL, 0x76f988da831153b5ULL,
    0x983e5152ee66dfabULL, 0xa831c66d2db43210ULL,
    0xb00327c898fb213fULL, 0xbf597fc7beef0ee4ULL,
    0xc6e00bf33da88fc2ULL, 0xd5a79147930aa725ULL,
    0x06ca6351e003826fULL, 0x142929670a0e6e70ULL,
    0x27b70a8546d22ffcULL, 0x2e1b21385c26c926ULL,
    0x4d2c6dfc5ac42aedULL, 0x53380d139d95b3dfULL,
    0x650a73548baf63deULL, 0x766a0abb3c77b2a8ULL,
    0x81c2c92e47edaee6ULL, 0x92722c851482353bULL,
    0xa2bfe8a14cf10364ULL, 0xa81a664bbc423001ULL,
    0xc24b8b70d0f89791ULL, 0xc76c51a30654be30ULL,
    0xd192e819d6ef5218ULL, 0xd69906245565a910ULL,
    0xf40e35855771202aULL, 0x106aa07032bbd1b8ULL,
    0x19a4c116b8d2d0c8ULL, 0x1e376c085141ab53ULL,
    0x2748774cdf8eeb99ULL, 0x34b0bcb5e19b48a8ULL,
    0x391c0cb3c5c95a63ULL, 0x4ed8aa4ae3418acbULL,
    0x5b9cca4f7763e373ULL, 0x682e6ff3d6b2b8a3ULL,
    0x748f82ee5defb2fcULL, 0x78a5636f43172f60ULL,
    0x84c87814a1f0ab72ULL, 0x8cc702081a6439ecULL,
    0x90befffa23631e28ULL, 0xa4506cebde82bde9ULL,
    0xbef9a3f7b2c67915ULL, 0xc67178f2e372532bULL,
    0xca273eceea26619cULL, 0xd186b8c721c0c207ULL,
    0xeada7dd6cde0eb1eULL, 0xf57d4f7fee6ed178ULL,
    0x06f067aa72176fbaULL, 0x0a637dc5a2c898a6ULL,
    0x113f9804bef90daeULL, 0x1b710b35131c471bULL,
    0x28db77f523047d84ULL, 0x32caab7b40c72493ULL,
    0x3c9ebe0a15c9bebcULL, 0x431d67c49c100d4cULL,
    0x4cc5d4becb3e42b6ULL, 0x597f299cfc657e2aULL,
    0x5fcb6fab3ad6faecULL, 0x6c44198c4a475817ULL
};

typedef struct {
    uint64_t h[8];
    uint8_t buf[128];
    size_t buf_len;
    uint64_t total_hi;
    uint64_t total_lo;
} sha512_ctx_t;

static uint64_t rotr64(uint64_t x, unsigned n)
{
    return (x >> n) | (x << (64U - n));
}

static uint64_t load_be64(const uint8_t *p)
{
    return ((uint64_t)p[0] << 56) | ((uint64_t)p[1] << 48) |
           ((uint64_t)p[2] << 40) | ((uint64_t)p[3] << 32) |
           ((uint64_t)p[4] << 24) | ((uint64_t)p[5] << 16) |
           ((uint64_t)p[6] << 8)  | ((uint64_t)p[7]);
}

static void store_be64(uint8_t *p, uint64_t v)
{
    p[0] = (uint8_t)(v >> 56);
    p[1] = (uint8_t)(v >> 48);
    p[2] = (uint8_t)(v >> 40);
    p[3] = (uint8_t)(v >> 32);
    p[4] = (uint8_t)(v >> 24);
    p[5] = (uint8_t)(v >> 16);
    p[6] = (uint8_t)(v >> 8);
    p[7] = (uint8_t)(v);
}

static void sha512_compress(sha512_ctx_t *ctx, const uint8_t block[128])
{
    uint64_t w[80];
    for (int i = 0; i < 16; i++) {
        w[i] = load_be64(block + (size_t)i * 8U);
    }
    for (int i = 16; i < 80; i++) {
        uint64_t s0 = rotr64(w[i - 15], 1U) ^ rotr64(w[i - 15], 8U) ^ (w[i - 15] >> 7U);
        uint64_t s1 = rotr64(w[i - 2], 19U) ^ rotr64(w[i - 2], 61U) ^ (w[i - 2] >> 6U);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }

    uint64_t a = ctx->h[0];
    uint64_t b = ctx->h[1];
    uint64_t c = ctx->h[2];
    uint64_t d = ctx->h[3];
    uint64_t e = ctx->h[4];
    uint64_t f = ctx->h[5];
    uint64_t g = ctx->h[6];
    uint64_t h = ctx->h[7];

    for (int i = 0; i < 80; i++) {
        uint64_t S1 = rotr64(e, 14U) ^ rotr64(e, 18U) ^ rotr64(e, 41U);
        uint64_t ch = (e & f) ^ ((~e) & g);
        uint64_t t1 = h + S1 + ch + SHA512_K[i] + w[i];
        uint64_t S0 = rotr64(a, 28U) ^ rotr64(a, 34U) ^ rotr64(a, 39U);
        uint64_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint64_t t2 = S0 + maj;

        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }

    ctx->h[0] += a;
    ctx->h[1] += b;
    ctx->h[2] += c;
    ctx->h[3] += d;
    ctx->h[4] += e;
    ctx->h[5] += f;
    ctx->h[6] += g;
    ctx->h[7] += h;
}

static void sha512_init(sha512_ctx_t *ctx)
{
    ctx->h[0] = 0x6a09e667f3bcc908ULL;
    ctx->h[1] = 0xbb67ae8584caa73bULL;
    ctx->h[2] = 0x3c6ef372fe94f82bULL;
    ctx->h[3] = 0xa54ff53a5f1d36f1ULL;
    ctx->h[4] = 0x510e527fade682d1ULL;
    ctx->h[5] = 0x9b05688c2b3e6c1fULL;
    ctx->h[6] = 0x1f83d9abfb41bd6bULL;
    ctx->h[7] = 0x5be0cd19137e2179ULL;
    ctx->buf_len = 0;
    ctx->total_hi = 0;
    ctx->total_lo = 0;
}

static void sha512_update(sha512_ctx_t *ctx, const uint8_t *data, size_t len)
{
    if (len == 0) {
        return;
    }

    uint64_t bits_lo = (uint64_t)len << 3;
    uint64_t bits_hi = (uint64_t)len >> 61;
    uint64_t new_lo = ctx->total_lo + bits_lo;
    if (new_lo < ctx->total_lo) {
        ctx->total_hi++;
    }
    ctx->total_lo = new_lo;
    ctx->total_hi += bits_hi;

    while (len > 0) {
        size_t take = 128U - ctx->buf_len;
        if (take > len) {
            take = len;
        }
        memcpy(ctx->buf + ctx->buf_len, data, take);
        ctx->buf_len += take;
        data += take;
        len -= take;

        if (ctx->buf_len == 128U) {
            sha512_compress(ctx, ctx->buf);
            ctx->buf_len = 0;
        }
    }
}

static void sha512_final(sha512_ctx_t *ctx, uint8_t out[64])
{
    ctx->buf[ctx->buf_len++] = 0x80U;
    if (ctx->buf_len > 112U) {
        memset(ctx->buf + ctx->buf_len, 0, 128U - ctx->buf_len);
        sha512_compress(ctx, ctx->buf);
        ctx->buf_len = 0;
    }
    memset(ctx->buf + ctx->buf_len, 0, 112U - ctx->buf_len);
    store_be64(ctx->buf + 112U, ctx->total_hi);
    store_be64(ctx->buf + 120U, ctx->total_lo);
    sha512_compress(ctx, ctx->buf);

    for (int i = 0; i < 8; i++) {
        store_be64(out + (size_t)i * 8U, ctx->h[i]);
    }
}

/* ==========================================================================
 * Pure C11 RFC 8032 Ed25519 Verify (16-bit limb GF(2^255-19), no __int128)
 * ========================================================================== */

typedef int64_t gf[16];

static const gf GF0 = {0};
static const gf GF1 = {1};

static const gf ED_D = {
    0x78a3, 0x1359, 0x4dca, 0x75eb, 0xd8ab, 0x4141, 0x0a4d, 0x0070,
    0xe898, 0x7779, 0x4079, 0x8cc7, 0xfe73, 0x2b6f, 0x6cee, 0x5203
};

static const gf ED_D2 = {
    0xf159, 0x26b2, 0x9b94, 0xebd6, 0xb156, 0x8283, 0x149a, 0x00e0,
    0xd130, 0xeef3, 0x80f2, 0x198e, 0xfce7, 0x56df, 0xd9dc, 0x2406
};

static const gf ED_X = {
    0xd51a, 0x8f25, 0x2d60, 0xc956, 0xa7b2, 0x9525, 0xc760, 0x692c,
    0xdc5c, 0xfdd6, 0xe231, 0xc0a4, 0x53fe, 0xcd6e, 0x36d3, 0x2169
};

static const gf ED_Y = {
    0x6658, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666,
    0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666
};

static const gf ED_I = {
    0xa0b0, 0x4a0e, 0x1b27, 0xc4ee, 0xe478, 0xad2f, 0x1806, 0x2f43,
    0xd7a7, 0x3dfb, 0x0099, 0x2b4d, 0xdf0b, 0x4fc1, 0x2480, 0x2b83
};

static const uint8_t ED_L[32] = {
    0xed, 0xd3, 0xf5, 0x5c, 0x1a, 0x63, 0x12, 0x58,
    0xd6, 0x9c, 0xf7, 0xa2, 0xde, 0xf9, 0xde, 0x14,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10
};

static void gf_set(gf r, const gf a)
{
    for (int i = 0; i < 16; i++) {
        r[i] = a[i];
    }
}

static void gf_car(gf o)
{
    for (int i = 0; i < 16; i++) {
        o[i] += (1LL << 16);
        int64_t c = o[i] >> 16;
        o[(i + 1) * (i < 15)] += c - 1 + 37 * (c - 1) * (i == 15);
        o[i] -= (c << 16);
    }
}

static void gf_sel(gf p, gf q, int b)
{
    int64_t c = ~(int64_t)(b - 1);
    for (int i = 0; i < 16; i++) {
        int64_t t = c & (p[i] ^ q[i]);
        p[i] ^= t;
        q[i] ^= t;
    }
}

static void gf_pack(uint8_t o[32], const gf n)
{
    gf t, m;
    for (int i = 0; i < 16; i++) {
        t[i] = n[i];
    }
    gf_car(t);
    gf_car(t);
    gf_car(t);

    for (int j = 0; j < 2; j++) {
        m[0] = t[0] - 0xffed;
        for (int i = 1; i < 15; i++) {
            m[i] = t[i] - 0xffff - ((m[i - 1] >> 16) & 1);
            m[i - 1] &= 0xffff;
        }
        m[15] = t[15] - 0x7fff - ((m[14] >> 16) & 1);
        int b = (int)((m[15] >> 16) & 1);
        m[14] &= 0xffff;
        gf_sel(t, m, 1 - b);
    }

    for (int i = 0; i < 16; i++) {
        o[2 * i] = (uint8_t)(t[i] & 0xff);
        o[2 * i + 1] = (uint8_t)(t[i] >> 8);
    }
}

static int gf_neq(const gf a, const gf b)
{
    uint8_t c[32], d[32];
    gf_pack(c, a);
    gf_pack(d, b);
    uint8_t diff = 0;
    for (int i = 0; i < 32; i++) {
        diff |= (uint8_t)(c[i] ^ d[i]);
    }
    return diff != 0;
}

static uint8_t gf_par(const gf a)
{
    uint8_t d[32];
    gf_pack(d, a);
    return (uint8_t)(d[0] & 1U);
}

static void gf_unpack(gf o, const uint8_t n[32])
{
    for (int i = 0; i < 16; i++) {
        o[i] = (int64_t)n[2 * i] + ((int64_t)n[2 * i + 1] << 8);
    }
    o[15] &= 0x7fff;
}

static void gf_add(gf o, const gf a, const gf b)
{
    for (int i = 0; i < 16; i++) {
        o[i] = a[i] + b[i];
    }
}

static void gf_sub(gf o, const gf a, const gf b)
{
    for (int i = 0; i < 16; i++) {
        o[i] = a[i] - b[i];
    }
}

static void gf_mul(gf o, const gf a, const gf b)
{
    int64_t t[31];
    for (int i = 0; i < 31; i++) {
        t[i] = 0;
    }
    for (int i = 0; i < 16; i++) {
        for (int j = 0; j < 16; j++) {
            t[i + j] += a[i] * b[j];
        }
    }
    for (int i = 0; i < 15; i++) {
        t[i] += 38 * t[i + 16];
    }
    for (int i = 0; i < 16; i++) {
        o[i] = t[i];
    }
    gf_car(o);
    gf_car(o);
}

static void gf_sq(gf o, const gf a)
{
    gf_mul(o, a, a);
}

static void gf_inv(gf o, const gf i)
{
    gf c;
    gf_set(c, i);
    for (int a = 253; a >= 0; a--) {
        gf_sq(c, c);
        if (a != 2 && a != 4) {
            gf_mul(c, c, i);
        }
    }
    gf_set(o, c);
}

static void gf_pow2523(gf o, const gf i)
{
    gf c;
    gf_set(c, i);
    for (int a = 250; a >= 0; a--) {
        gf_sq(c, c);
        if (a != 1) {
            gf_mul(c, c, i);
        }
    }
    gf_set(o, c);
}

static bool is_canonical_scalar(const uint8_t s[32])
{
    for (int i = 31; i >= 0; i--) {
        if (s[i] < ED_L[i]) {
            return true;
        }
        if (s[i] > ED_L[i]) {
            return false;
        }
    }
    return false; /* s == L is non-canonical */
}

static bool is_canonical_y(const uint8_t pk[32])
{
    uint8_t top = (uint8_t)(pk[31] & 0x7fU);
    if (top < 0x7fU) {
        return true;
    }
    for (int i = 30; i >= 1; i--) {
        if (pk[i] < 0xffU) {
            return true;
        }
    }
    return pk[0] < 0xedU;
}

static void pt_cswap(gf p[4], gf q[4], int b)
{
    for (int i = 0; i < 4; i++) {
        gf_sel(p[i], q[i], b);
    }
}

static void pt_pack(uint8_t r[32], gf p[4])
{
    gf tx, ty, zi;
    gf_inv(zi, p[2]);
    gf_mul(tx, p[0], zi);
    gf_mul(ty, p[1], zi);
    gf_pack(r, ty);
    r[31] ^= (uint8_t)(gf_par(tx) << 7);
}

static void pt_add(gf p[4], gf q[4])
{
    gf a, b, c, d, t, e, f, g, h;

    gf_sub(a, p[1], p[0]);
    gf_sub(t, q[1], q[0]);
    gf_mul(a, a, t);
    gf_add(b, p[0], p[1]);
    gf_add(t, q[0], q[1]);
    gf_mul(b, b, t);
    gf_mul(c, p[3], q[3]);
    gf_mul(c, c, ED_D2);
    gf_mul(d, p[2], q[2]);
    gf_add(d, d, d);
    gf_sub(e, b, a);
    gf_sub(f, d, c);
    gf_add(g, d, c);
    gf_add(h, b, a);

    gf_mul(p[0], e, f);
    gf_mul(p[1], h, g);
    gf_mul(p[2], g, f);
    gf_mul(p[3], e, h);
}

static void pt_scalarmult(gf p[4], gf q[4], const uint8_t s[32])
{
    gf_set(p[0], GF0);
    gf_set(p[1], GF1);
    gf_set(p[2], GF1);
    gf_set(p[3], GF0);

    for (int i = 255; i >= 0; i--) {
        int b = (int)((s[i / 8] >> (i & 7)) & 1U);
        pt_cswap(p, q, b);
        pt_add(q, p);
        pt_add(p, p);
        pt_cswap(p, q, b);
    }
}

static void pt_scalarbase(gf p[4], const uint8_t s[32])
{
    gf q[4];
    gf_set(q[0], ED_X);
    gf_set(q[1], ED_Y);
    gf_set(q[2], GF1);
    gf_mul(q[3], ED_X, ED_Y);
    pt_scalarmult(p, q, s);
}

static bool pt_unpack_neg(gf r[4], const uint8_t p[32])
{
    if (!is_canonical_y(p)) {
        return false;
    }

    gf t, chk, num, den, den2, den4, den6;
    gf_set(r[2], GF1);
    gf_unpack(r[1], p);
    gf_sq(num, r[1]);
    gf_mul(den, num, ED_D);
    gf_sub(num, num, r[2]);
    gf_add(den, r[2], den);

    gf_sq(den2, den);
    gf_sq(den4, den2);
    gf_mul(den6, den4, den2);
    gf_mul(t, den6, num);
    gf_mul(t, t, den);

    gf_pow2523(t, t);
    gf_mul(t, t, num);
    gf_mul(t, t, den2);
    gf_mul(t, t, den); /* t = num * den^3 * (num * den^7)^((p-5)/8) */

    gf_sq(chk, t);
    gf_mul(chk, chk, den);
    if (gf_neq(chk, num)) {
        gf_mul(t, t, ED_I);
    }

    gf_sq(chk, t);
    gf_mul(chk, chk, den);
    if (gf_neq(chk, num)) {
        return false;
    }

    uint8_t sign = (uint8_t)(p[31] >> 7);
    if (!gf_neq(t, GF0) && sign != 0U) {
        return false; /* RFC 8032 Section 5.1.3: reject x == 0 with sign bit 1 */
    }

    if (gf_par(t) == sign) {
        gf_sub(t, GF0, t);
    }

    gf_set(r[0], t);
    gf_mul(r[3], r[0], r[1]);
    return true;
}

static void mod_l(uint8_t r[32], int64_t x[64])
{
    for (int i = 63; i >= 32; i--) {
        int64_t carry = 0;
        int j = i - 32;
        int k = i - 12;
        for (; j < k; j++) {
            x[j] += carry - 16 * x[i] * (int64_t)ED_L[j - (i - 32)];
            carry = (x[j] + 128) >> 8;
            x[j] -= carry << 8;
        }
        x[j] += carry;
        x[i] = 0;
    }

    int64_t carry = 0;
    for (int j = 0; j < 32; j++) {
        x[j] += carry - (x[31] >> 4) * (int64_t)ED_L[j];
        carry = x[j] >> 8;
        x[j] &= 255;
    }

    for (int j = 0; j < 32; j++) {
        x[j] -= carry * (int64_t)ED_L[j];
    }

    for (int i = 0; i < 32; i++) {
        x[i + 1] += x[i] >> 8;
        r[i] = (uint8_t)(x[i] & 255);
    }
}

static void reduce_scalar(uint8_t h[64])
{
    int64_t x[64];
    for (int i = 0; i < 64; i++) {
        x[i] = (int64_t)h[i];
        h[i] = 0;
    }
    mod_l(h, x);
}

static bool ct_eq32(const uint8_t a[32], const uint8_t b[32])
{
    uint8_t diff = 0;
    for (int i = 0; i < 32; i++) {
        diff |= (uint8_t)(a[i] ^ b[i]);
    }
    return diff == 0U;
}

bool aiot_ed25519_verify(const uint8_t sig[64],
                         const uint8_t *msg,
                         size_t msg_len,
                         const uint8_t pubkey[32])
{
    if (sig == NULL || pubkey == NULL || (msg == NULL && msg_len > 0U)) {
        return false;
    }

    if (!is_canonical_scalar(sig + 32)) {
        return false;
    }

    gf p[4], q[4];
    if (!pt_unpack_neg(q, pubkey)) {
        return false;
    }

    sha512_ctx_t ctx;
    uint8_t h[64];
    sha512_init(&ctx);
    sha512_update(&ctx, sig, 32U);
    sha512_update(&ctx, pubkey, 32U);
    if (msg_len > 0U) {
        sha512_update(&ctx, msg, msg_len);
    }
    sha512_final(&ctx, h);
    reduce_scalar(h);

    pt_scalarmult(p, q, h);
    pt_scalarbase(q, sig + 32);
    pt_add(p, q);

    uint8_t check[32];
    pt_pack(check, p);
    return ct_eq32(check, sig);
}

/* ==========================================================================
 * Strict RFC 4648 Base64 Decoder
 * ========================================================================== */

static int b64_val(char c)
{
    if (c >= 'A' && c <= 'Z') {
        return (int)(c - 'A');
    }
    if (c >= 'a' && c <= 'z') {
        return (int)(c - 'a') + 26;
    }
    if (c >= '0' && c <= '9') {
        return (int)(c - '0') + 52;
    }
    if (c == '+') {
        return 62;
    }
    if (c == '/') {
        return 63;
    }
    return -1;
}

bool aiot_base64_decode(const char *b64,
                        size_t b64_len,
                        uint8_t *out,
                        size_t out_cap,
                        size_t *out_len)
{
    if (b64 == NULL || out == NULL || (b64_len % 4U) != 0U) {
        return false;
    }

    size_t w = 0;
    for (size_t i = 0; i < b64_len; i += 4U) {
        char c0 = b64[i];
        char c1 = b64[i + 1U];
        char c2 = b64[i + 2U];
        char c3 = b64[i + 3U];

        int v0 = b64_val(c0);
        int v1 = b64_val(c1);
        if (v0 < 0 || v1 < 0) {
            return false;
        }

        if (c2 == '=') {
            if (c3 != '=' || (i + 4U) != b64_len) {
                return false;
            }
            if ((v1 & 0x0f) != 0) {
                return false;
            }
            if (w + 1U > out_cap) {
                return false;
            }
            out[w++] = (uint8_t)((v0 << 2) | (v1 >> 4));
            break;
        }

        int v2 = b64_val(c2);
        if (v2 < 0) {
            return false;
        }

        if (c3 == '=') {
            if ((i + 4U) != b64_len) {
                return false;
            }
            if ((v2 & 0x03) != 0) {
                return false;
            }
            if (w + 2U > out_cap) {
                return false;
            }
            out[w++] = (uint8_t)((v0 << 2) | (v1 >> 4));
            out[w++] = (uint8_t)(((v1 & 0x0f) << 4) | (v2 >> 2));
            break;
        }

        int v3 = b64_val(c3);
        if (v3 < 0) {
            return false;
        }
        if (w + 3U > out_cap) {
            return false;
        }
        out[w++] = (uint8_t)((v0 << 2) | (v1 >> 4));
        out[w++] = (uint8_t)(((v1 & 0x0f) << 4) | (v2 >> 2));
        out[w++] = (uint8_t)(((v2 & 0x03) << 6) | v3);
    }

    if (out_len != NULL) {
        *out_len = w;
    }
    return true;
}
