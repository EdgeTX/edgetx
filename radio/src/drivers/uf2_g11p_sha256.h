/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 G11P rollback tool contributors.
 *
 * Original implementation of the standard SHA-256 algorithm, not a new
 * cryptographic scheme. Algorithm reference: NIST FIPS PUB 180-4 (2015),
 * sections 4.1.2, 4.2.2, 5 and 6.2:
 * https://doi.org/10.6028/NIST.FIPS.180-4
 * Constants and processing rules below are those specified by that standard.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace g11p_sd_hash {
#define G11P_SHA256_DIGEST_SIZE 32u
#define G11P_SHA256_BLOCK_SIZE 64u

typedef struct g11p_sha256_ctx {
    uint32_t state[8];
    uint64_t total_bytes;
    uint8_t block[G11P_SHA256_BLOCK_SIZE];
    size_t block_used;
} g11p_sha256_ctx;



static const uint32_t round_constants[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u,
    0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
    0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu,
    0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u,
    0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
    0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u,
    0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u,
    0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
    0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
};

/* All callers use rotation counts in 1..31. */
static uint32_t rotate_right(uint32_t value, unsigned int count)
{
    return (value >> count) | (value << (32u - count));
}

static void transform(g11p_sha256_ctx *ctx, const uint8_t block[64])
{
    uint32_t w[64];
    uint32_t a, b, c, d, e, f, g, h;
    size_t i;

    /* Byte loads avoid alignment, host-endianness and aliasing assumptions. */
    for (i = 0; i < 16; ++i) {
        w[i] = ((uint32_t)block[4 * i] << 24)
             | ((uint32_t)block[4 * i + 1] << 16)
             | ((uint32_t)block[4 * i + 2] << 8)
             | (uint32_t)block[4 * i + 3];
    }
    for (i = 16; i < 64; ++i) {
        uint32_t s0 = rotate_right(w[i - 15], 7)
                    ^ rotate_right(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = rotate_right(w[i - 2], 17)
                    ^ rotate_right(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    a = ctx->state[0]; b = ctx->state[1];
    c = ctx->state[2]; d = ctx->state[3];
    e = ctx->state[4]; f = ctx->state[5];
    g = ctx->state[6]; h = ctx->state[7];
    for (i = 0; i < 64; ++i) {
        uint32_t sum1 = rotate_right(e, 6) ^ rotate_right(e, 11)
                      ^ rotate_right(e, 25);
        uint32_t choose = (e & f) ^ ((~e) & g);
        uint32_t t1 = h + sum1 + choose + round_constants[i] + w[i];
        uint32_t sum0 = rotate_right(a, 2) ^ rotate_right(a, 13)
                      ^ rotate_right(a, 22);
        uint32_t majority = (a & b) ^ (a & c) ^ (b & c);
        uint32_t t2 = sum0 + majority;
        h = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }
    ctx->state[0] += a; ctx->state[1] += b;
    ctx->state[2] += c; ctx->state[3] += d;
    ctx->state[4] += e; ctx->state[5] += f;
    ctx->state[6] += g; ctx->state[7] += h;
}

static inline void g11p_sha256_init(g11p_sha256_ctx *ctx)
{
    ctx->state[0] = 0x6a09e667u;
    ctx->state[1] = 0xbb67ae85u;
    ctx->state[2] = 0x3c6ef372u;
    ctx->state[3] = 0xa54ff53au;
    ctx->state[4] = 0x510e527fu;
    ctx->state[5] = 0x9b05688cu;
    ctx->state[6] = 0x1f83d9abu;
    ctx->state[7] = 0x5be0cd19u;
    ctx->total_bytes = 0;
    ctx->block_used = 0;
}

static inline void g11p_sha256_update(g11p_sha256_ctx *ctx, const void *data, size_t length)
{
    const uint8_t *input = (const uint8_t *)data;
    ctx->total_bytes += (uint64_t)length;
    while (length != 0) {
        if (ctx->block_used == 0 && length >= G11P_SHA256_BLOCK_SIZE) {
            transform(ctx, input);
            input += G11P_SHA256_BLOCK_SIZE;
            length -= G11P_SHA256_BLOCK_SIZE;
        } else {
            size_t amount = G11P_SHA256_BLOCK_SIZE - ctx->block_used;
            size_t i;
            if (amount > length) {
                amount = length;
            }
            for (i = 0; i < amount; ++i) {
                ctx->block[ctx->block_used + i] = input[i];
            }
            ctx->block_used += amount;
            input += amount;
            length -= amount;
            if (ctx->block_used == G11P_SHA256_BLOCK_SIZE) {
                transform(ctx, ctx->block);
                ctx->block_used = 0;
            }
        }
    }
}

static inline void g11p_sha256_final(g11p_sha256_ctx *ctx,
                       uint8_t digest[G11P_SHA256_DIGEST_SIZE])
{
    uint64_t bit_length = ctx->total_bytes << 3;
    size_t i;
    ctx->block[ctx->block_used++] = 0x80u;
    if (ctx->block_used > 56) {
        while (ctx->block_used < G11P_SHA256_BLOCK_SIZE) {
            ctx->block[ctx->block_used++] = 0;
        }
        transform(ctx, ctx->block);
        ctx->block_used = 0;
    }
    while (ctx->block_used < 56) {
        ctx->block[ctx->block_used++] = 0;
    }
    for (i = 0; i < 8; ++i) {
        ctx->block[63 - i] = (uint8_t)(bit_length >> (8 * i));
    }
    transform(ctx, ctx->block);
    for (i = 0; i < 8; ++i) {
        digest[4 * i] = (uint8_t)(ctx->state[i] >> 24);
        digest[4 * i + 1] = (uint8_t)(ctx->state[i] >> 16);
        digest[4 * i + 2] = (uint8_t)(ctx->state[i] >> 8);
        digest[4 * i + 3] = (uint8_t)ctx->state[i];
    }
    ctx->block_used = 0;
}

} // namespace g11p_sd_hash
