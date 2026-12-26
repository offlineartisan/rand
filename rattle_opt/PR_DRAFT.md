<!-- Suggested PR title: Optimize Xoshiro256PlusPlus and Xoshiro128PlusPlus fill_bytes on x86_64 AVX2 -->

- [ ] Added a `CHANGELOG.md` entry

# Summary

This PR speeds up `Xoshiro256PlusPlus::try_fill_bytes` and `Xoshiro128PlusPlus::try_fill_bytes` on `x86_64` AVX2 CPUs. It uses GF(2) jump-ahead with 4-lane `u64` and 8-lane `u32` SIMD stepping. Both generators keep the exact byte stream and final state of scalar `next_u64`/`next_u32`.

> **AI disclosure:** Parts of this PR (implementation, polynomial script, tests, and benchmarks) used AI assistance. I reviewed all code and ran the local test suite.
> **Parity scope:** Unit tests check byte-for-byte output and final state against `next_u64`/`next_u32`. They cover three seeds and lengths from `0` to `65_555` bytes on `x86_64` Linux (`rustc 1.100.1`).
> **Proof scope:** A separate formal proof of the jump-ahead and block-fill algorithm lives on a local Rattle branch (`rattle-opt`, not included here). The Rust code in this PR relies on the unit tests and lint checks below, not that proof tool.

# Motivation

`Xoshiro256PlusPlus` and `Xoshiro128PlusPlus` back `SmallRng` on 64-bit and 32-bit targets. Currently `try_fill_bytes` calls `utils::fill_bytes_via_next_word`, which generates one word per step along a serial dependency chain. On an AMD Ryzen 9 7900X3D, that runs at ~10.5 GB/s for `Xoshiro256PlusPlus` and ~5.3 GB/s for `Xoshiro128PlusPlus`.

Xoshiro's state update is linear over GF(2). Jumping ahead to 4 or 8 evenly spaced offsets lets AVX2 step all lanes in parallel and store contiguous blocks without changing any output byte or the final state.

# Details

## Algorithm and Thresholds

- **`Xoshiro256PlusPlus` (`src/rngs/xoshiro256plusplus.rs`):**
  - Uses AVX2 for `dst.len() >= 16_384` bytes (`4 lanes × 512 steps × 8 bytes`). Smaller buffers stay on the scalar loop via an early return to an out-of-line `fill_bytes_and_tail` helper.
  - Precomputed bit-reversed GF(2) polynomials (`JUMP_512`, 128 bytes in `.rodata`) jump lanes `1..3` to `+512`, `+1024`, and `+1536` steps in YMM registers (`vpaddq` + `vpcmpgtq`).
  - Four SIMD steps feed a 4×4 `u64` transpose for contiguous 32-byte little-endian stores. Lane 3's final state (`+2048` steps) updates `self.s`.
- **`Xoshiro128PlusPlus` (`src/rngs/xoshiro128plusplus.rs`):**
  - Uses AVX2 for `dst.len() >= 4_096` bytes (`8 lanes × 128 steps × 4 bytes`).
  - Loops over 8 KiB blocks (`B = 256`, 1024 B stride to avoid 4 KiB L1D set aliasing), then handles one 4 KiB block (`B = 128`) before the scalar tail. Both tables (`JUMP_256` and `JUMP_128`) total 256 bytes in `.rodata`.
  - Evaluates jumps in YMM registers (`vpaddd` + `vpsrad`) and uses an in-lane 4×4 `u32` transpose for 16-byte stores. Lane 7's final state updates `self.s`.
- **Target gating and MSRV:**
  - Gated behind `#[cfg(all(target_arch = "x86_64", not(miri), any(target_feature = "avx2", feature = "std")))]`.
  - Uses runtime `std::arch::is_x86_feature_detected!("avx2")` with `std`, or compile-time AVX2 under `-C target-feature=+avx2` in `no_std`.
  - Preserves MSRV 1.85 (`#[allow(unused_unsafe)]` on the private `avx2` module, with `// SAFETY:` comments on every `unsafe` block).

## Benchmarks

Measured on Linux `x86_64` (AMD Ryzen 9 7900X3D, `rustc 1.100.1`, default `cargo build --release`, runtime AVX2 dispatch, pinned to one core, median of 25 rounds):

| Generator | Buffer | `master` (`173fb5e`) | This PR | Speedup |
|---|---:|---:|---:|---:|
| `Xoshiro256PlusPlus` | 1 KiB | 96.0 ns (10.66 GB/s) | 81.6 ns (12.55 GB/s) | 1.18× |
| `Xoshiro256PlusPlus` | 16 KiB | 1552.2 ns (10.56 GB/s) | 937.1 ns (17.48 GB/s) | 1.66× |
| `Xoshiro256PlusPlus` | 32 KiB | 3057.7 ns (10.72 GB/s) | 1873.2 ns (17.49 GB/s) | 1.63× |
| `Xoshiro256PlusPlus` | 64 KiB | 6211.3 ns (10.55 GB/s) | 3776.8 ns (17.35 GB/s) | 1.64× |
| `Xoshiro128PlusPlus` | 1 KiB | 190.9 ns (5.36 GB/s) | 165.4 ns (6.19 GB/s) | 1.15× |
| `Xoshiro128PlusPlus` | 4 KiB | 777.5 ns (5.27 GB/s) | 322.1 ns (12.72 GB/s) | 2.41× |
| `Xoshiro128PlusPlus` | 8 KiB | 1549.6 ns (5.29 GB/s) | 489.4 ns (16.74 GB/s) | 3.17× |
| `Xoshiro128PlusPlus` | 16 KiB | 3102.4 ns (5.28 GB/s) | 995.4 ns (16.46 GB/s) | 3.12× |
| `Xoshiro128PlusPlus` | 64 KiB | 12151.0 ns (5.39 GB/s) | 3998.5 ns (16.39 GB/s) | 3.04× |

- Upstream Criterion 1 KiB bench (`benches/generators.rs`, `random_bytes/xoshiro`): `xoshiro128++` moved from `184.72 ns` to `183.72 ns`, and `xoshiro256++` moved from `96.64 ns` to `100.36 ns` (within run-to-run noise).
- Linked release binary size delta for a benchmark calling both RNGs: `.text` `+5336 B` and `.rodata` tables `384 B`.

## Verification

- Added `fill_bytes_matches_next_u64` and `fill_bytes_matches_next_u32` unit tests.
- Passed `cargo test`, `--no-default-features`, `--no-default-features` with `-C target-feature=+avx2`, `--features=alloc,sys_rng`, `--features=serde,log`, and `--examples`.
- Passed `cargo clippy --workspace --lib --bins --tests -- -D warnings`, `cargo clippy --lib --tests --no-default-features -- -D warnings`, and `cargo fmt --all -- --check`.
