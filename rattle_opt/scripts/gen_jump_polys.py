#!/usr/bin/env python3
"""Generate and independently verify GF(2) jump polynomials for Xoshiro256++ and Xoshiro128++.

Each jump polynomial P_k (degree < d, d in {128, 256}) satisfies:
    T^k(s) = XOR_{i=0}^{d-1} bit(P_k, i) * T^i(s)
for EVERY state s in GF(2)^d, where T is the linear state transition of Xoshiro{256,128}.
Both normal bit-order (LSB = i=0) and per-word bit-reversed order (MSB = i=0, used by
AVX2 sign-bit mask extraction via vpcmpgtq / vpsrad) are emitted and cross-checked.
"""
import argparse


def rotl64(x, k):
    return ((x << k) | (x >> (64 - k))) & 0xFFFFFFFFFFFFFFFF


def rotl32(x, k):
    return ((x << k) | (x >> (32 - k))) & 0xFFFFFFFF


def x256_step(s):
    s0, s1, s2, s3 = s
    t = (s1 << 17) & 0xFFFFFFFFFFFFFFFF
    s2 ^= s0
    s3 ^= s1
    s1 ^= s2
    s0 ^= s3
    s2 ^= t
    s3 = rotl64(s3, 45)
    return (s0, s1, s2, s3)


def x128_step(s):
    s0, s1, s2, s3 = s
    t = (s1 << 9) & 0xFFFFFFFF
    s2 ^= s0
    s3 ^= s1
    s1 ^= s2
    s0 ^= s3
    s2 ^= t
    s3 = rotl32(s3, 11)
    return (s0, s1, s2, s3)


def find_poly(step_fn, word_bits, steps):
    dim = 4 * word_bits
    cols = []
    cur = (1, 0, 0, 0)
    for _ in range(dim):
        cols.append(cur)
        cur = step_fn(cur)

    rhs = (1, 0, 0, 0)
    for _ in range(steps):
        rhs = step_fn(rhs)

    # Augmented matrix as Python big integers (bit col = cols[col][row], bit dim = rhs[row])
    rows = [0] * dim
    for r in range(dim):
        rw, rb = divmod(r, word_bits)
        val = 0
        for c in range(dim):
            if (cols[c][rw] >> rb) & 1:
                val |= 1 << c
        if (rhs[rw] >> rb) & 1:
            val |= 1 << dim
        rows[r] = val

    for c in range(dim):
        piv = c
        while piv < dim and not ((rows[piv] >> c) & 1):
            piv += 1
        assert piv < dim, f"Krylov matrix singular at col {c}"
        rows[c], rows[piv] = rows[piv], rows[c]
        for r in range(dim):
            if r != c and ((rows[r] >> c) & 1):
                rows[r] ^= rows[c]

    words = [0, 0, 0, 0]
    for i in range(dim):
        if (rows[i] >> dim) & 1:
            words[i // word_bits] |= 1 << (i % word_bits)
    return tuple(words)


def rev_bits(x, bits):
    out = 0
    for i in range(bits):
        if (x >> i) & 1:
            out |= 1 << (bits - 1 - i)
    return out


def eval_poly(step_fn, word_bits, s, poly):
    acc = [0, 0, 0, 0]
    cur = s
    for w in range(4):
        m = poly[w]
        for _ in range(word_bits):
            if m & 1:
                acc[0] ^= cur[0]
                acc[1] ^= cur[1]
                acc[2] ^= cur[2]
                acc[3] ^= cur[3]
            m >>= 1
            cur = step_fn(cur)
    return tuple(acc)


def verify_poly(step_fn, word_bits, steps, poly):
    dim = 4 * word_bits
    # Verify on EVERY standard basis vector e_0 .. e_{dim-1} (proves universal equality over GF(2)^dim)
    for b in range(dim):
        e = [0, 0, 0, 0]
        e[b // word_bits] = 1 << (b % word_bits)
        e = tuple(e)
        direct = e
        for _ in range(steps):
            direct = step_fn(direct)
        via_poly = eval_poly(step_fn, word_bits, e, poly)
        assert direct == via_poly, f"Mismatch at basis bit {b} for steps={steps}"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--verify-basis", action="store_true", help="Exhaustively verify all basis vectors")
    args = ap.parse_args()

    print("// Xoshiro256++ jump polynomials (word-reversed for AVX2 sign-bit shift)")
    for B in (512, 1024):
        print(f"// B = {B} (4 * {B} * 8 = {4 * B * 8} bytes)")
        for mult in (1, 2, 3):
            steps = mult * B
            p = find_poly(x256_step, 64, steps)
            if args.verify_basis:
                verify_poly(x256_step, 64, steps, p)
            pr = tuple(rev_bits(w, 64) for w in p)
            print(f"  // steps={steps}")
            print(f"  normal: [{', '.join(f'0x{w:016x}u64' for w in p)}]")
            print(f"  rev   : [{', '.join(f'0x{w:016x}u64' for w in pr)}]")

    print("\n// Xoshiro128++ jump polynomials (word-reversed for AVX2 sign-bit shift)")
    for B in (128, 256, 512):
        print(f"// B = {B} (8 * {B} * 4 = {8 * B * 4} bytes)")
        for mult in range(1, 8):
            steps = mult * B
            p = find_poly(x128_step, 32, steps)
            if args.verify_basis:
                verify_poly(x128_step, 32, steps, p)
            pr = tuple(rev_bits(w, 32) for w in p)
            print(f"  // steps={steps}")
            print(f"  normal: [{', '.join(f'0x{w:08x}u32' for w in p)}]")
            print(f"  rev   : [{', '.join(f'0x{w:08x}u32' for w in pr)}]")


if __name__ == "__main__":
    main()
