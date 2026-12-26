# Flow Ledger — `rust-random/rand` (`Xoshiro256PlusPlus` / `Xoshiro128PlusPlus`)

## 1. Target & Baseline Identity

- **Upstream repository:** `rust-random/rand` (`MIT OR Apache-2.0`, MSRV 1.85, Rust edition 2024)
- **Baseline commit (`master`):** `173fb5e2d7fa265bd85ea63a4c49126328c4f640`
- **Native topic branch:** `xoshiro-avx2-fill-bytes` (local commit `9316c9e`, touches ONLY `src/rngs/xoshiro256plusplus.rs` and `src/rngs/xoshiro128plusplus.rs`)
- **Rattle proof branch:** `rattle-opt` (contains `rattle_opt/` only; not pushed)
- **Host / Toolchain:** Linux x86-64, AMD Ryzen 9 7900X3D (AVX2), `rustc 1.100.1`, `gcc 16.2.1`, `bazel 8.4.2`

## 2. Formal Proof Coverage & Verification (Rattle / AnTT)

All Rattle proof targets pass under `#![total]` with **0 axioms** and **0 duplicate proofs** (`dup_scan.py --min 2 --extra rattle_opt` clean):

| Target | Result | Proven Properties |
|---|---|---|
| `@rattle_dsp_proofs//dsp_core:dsp_core_test` | PASSED | Shared SIMD lane lemmas (`u_bin_lane`, `u_splat_lane`) |
| `//base:rand_xoshiro_base_test` | PASSED | Exactness of scalar `xoshiro256pp_fill_u64_base` & `xoshiro128pp_fill_u32_base` against pure functional specs `x256_state_after`/`x256_out` and `x128_state_after`/`x128_out`, plus Blackman–Vigna reference test vectors |
| `//opt:rand_xoshiro_opt_test` | PASSED | GF(2) linearity of `x256_step`/`x128_step` (`rotl64`/`rotl32` XOR linearity from `native.Bits`), lane-by-lane equivalence of `xoshiro256pp_step_u64x4` (4-lane AVX2) and `xoshiro128pp_step_u32x8` (8-lane AVX2), exact polynomial evaluation `xoshiro256pp_poly_word_u64x4` + `xoshiro256pp_jump3_u64x4`, and full elementwise + final-state exactness of `xoshiro256pp_fill_4lane_block` and `xoshiro128pp_fill_8lane_block` |
| `//:rand_xoshiro_bridge` + `//:librand_xoshiro_rattle.so` | BUILT | Exports `rand_xoshiro{256,128}pp_fill_u{64,32}_{base,opt}_ffi`; `objdump -d` confirms 0 `ud2` in kernel bodies (only global `_overflow`/`_panic` stubs) and AVX2 `ymm` instructions |

### GF(2) Jump Polynomial Verification
- `python3 rattle_opt/scripts/gen_jump_polys.py --verify-basis` passed: exhaustively verified all 256 basis vectors (`e_0 .. e_255`) for Xoshiro256++ (`B=512`, `B=1024`) and all 128 basis vectors (`e_0 .. e_127`) for Xoshiro128++ (`B=128`, `B=256`, `B=512`) against direct step iteration.

### Planted-Bug Checks
1. **Rattle opt proof (`opt/src/lib.rt`):** corrupted `u64x4::splat(23u64)` -> `u64x4::splat(22u64)` in `xoshiro256pp_step_u64x4` -> **REJECTED** (`//opt:rand_xoshiro_opt_test FAILED TO BUILD`, `23 (expected)` vs `22 (found)`). Restored & re-verified green.
2. **Rattle base proof (`base/src/lib.rt`):** corrupted `<< 23` -> `<< 22` in `xoshiro256pp_step` -> **REJECTED** (`//base:rand_xoshiro_base_test FAILED TO BUILD`). Restored & re-verified green.
3. **Native Rust parity tests (`xoshiro-avx2-fill-bytes`):**
   - Corrupted `JUMP_512[0][1]` LSB in `xoshiro256plusplus.rs` -> **FAILED** (`byte mismatch at len=16384`).
   - Changed final-state lane `_mm256_extract_epi64::<3>` -> `<2>` -> **FAILED** (`final state mismatch at len=16384`).
   - Corrupted `JUMP_128[0][1]` LSB in `xoshiro128plusplus.rs` -> **FAILED** (`byte mismatch at len=4096`).
   - Skipped scalar tail fallback in `xoshiro128plusplus.rs` -> **FAILED** (`byte mismatch at len=4097`).
   - Restored & re-verified full Cargo matrix green.

## 3. Parity & Test Verification

- **FFI harness (`rattle_opt/harness/test_and_bench_ffi.c`):** `PARITY_OK` — `base_ffi` and `opt_ffi` match C Blackman–Vigna reference bit-for-bit (outputs + final 4-word state) across 4 seeds (including all-zero and max-bit patterns) × 13 lengths (`0, 1, 7, 128, 511, 512, 1024, 2047, 2048, 2049, 4096, 8192, 16384`).
- **Native Rust matrix (`xoshiro-avx2-fill-bytes`):**
  - `cargo test` (110 unit + 60 doctests, 1 ignored) — PASS
  - `cargo test --lib --tests --no-default-features` — PASS
  - `RUSTFLAGS="-C target-feature=+avx2" cargo test --lib --no-default-features xoshiro` — PASS
  - `cargo test --lib --tests --no-default-features --features=alloc,sys_rng` — PASS
  - `cargo test --features=serde,log` — PASS
  - `cargo test --examples` — PASS
  - `cargo clippy --workspace --lib --bins --tests -- -D warnings` — PASS
  - `cargo clippy --lib --tests --no-default-features -- -D warnings` — PASS
  - `cargo fmt --all -- --check` — PASS

## 4. Multi-Arm Performance & Cost Measurements

### Pinned Benchmarks (default release build, runtime AVX2 dispatch, AMD Ryzen 9 7900X3D)

| PRNG | Buffer | `upstream-shipped` (`master`) | `native-backport` (`xoshiro-avx2-fill-bytes`) | Speedup (`native` vs `master`) | `rattle-base` FFI | `rattle-opt` FFI |
|---|---:|---:|---:|---:|---:|---:|
| `Xoshiro256PlusPlus` | 1 KiB | 96.0 ns (10.66 GB/s) | 81.6 ns (12.55 GB/s) | 1.18× | 106.7 ns | 92.1 ns |
| `Xoshiro256PlusPlus` | 4 KiB | 393.3 ns (10.42 GB/s) | 318.1 ns (12.88 GB/s) | 1.24× | 407.9 ns | 344.3 ns |
| `Xoshiro256PlusPlus` | 8 KiB | 778.9 ns (10.52 GB/s) | 636.6 ns (12.87 GB/s) | 1.22× | 817.1 ns | 687.8 ns |
| `Xoshiro256PlusPlus` | 16 KiB | 1552.2 ns (10.56 GB/s) | 937.1 ns (17.48 GB/s) | **1.66×** | 1610.8 ns | 1479.3 ns |
| `Xoshiro256PlusPlus` | 32 KiB | 3057.7 ns (10.72 GB/s) | 1873.2 ns (17.49 GB/s) | **1.63×** | 3222.7 ns | 2965.5 ns |
| `Xoshiro256PlusPlus` | 64 KiB | 6211.3 ns (10.55 GB/s) | 3776.8 ns (17.35 GB/s) | **1.64×** | 6419.6 ns | 5938.7 ns |
| `Xoshiro128PlusPlus` | 1 KiB | 190.9 ns (5.36 GB/s) | 165.4 ns (6.19 GB/s) | 1.15× | 207.4 ns | 206.6 ns |
| `Xoshiro128PlusPlus` | 4 KiB | 777.5 ns (5.27 GB/s) | 322.1 ns (12.72 GB/s) | **2.41×** | 808.9 ns | 808.2 ns |
| `Xoshiro128PlusPlus` | 8 KiB | 1549.6 ns (5.29 GB/s) | 489.4 ns (16.74 GB/s) | **3.17×** | 1629.5 ns | 1223.5 ns |
| `Xoshiro128PlusPlus` | 16 KiB | 3102.4 ns (5.28 GB/s) | 995.4 ns (16.46 GB/s) | **3.12×** | 3259.1 ns | 2450.4 ns |
| `Xoshiro128PlusPlus` | 32 KiB | 6191.7 ns (5.29 GB/s) | 1997.6 ns (16.40 GB/s) | **3.10×** | 6534.8 ns | 4918.3 ns |
| `Xoshiro128PlusPlus` | 64 KiB | 12151.0 ns (5.39 GB/s) | 3998.5 ns (16.39 GB/s) | **3.04×** | 13039.8 ns | 9790.5 ns |

- **Upstream Criterion `benches/generators.rs` (1 KiB, pinned CPU 0):**
  - `random_bytes/xoshiro128++`: `184.72 ns` (`master`) -> `183.72 ns` (`xoshiro-avx2-fill-bytes`) (no regression).
  - `random_bytes/xoshiro256++`: `96.64 ns` (`master`) -> `100.36 ns` (`xoshiro-avx2-fill-bytes`) (within run-to-run variance on shared host; small-buffer scalar loop is isolated behind an early-return out-of-line branch).
- **Why `native-backport` beats `rattle-opt` FFI:** The Rattle kernel proves lane-parallel stepping and exact block-offset writes via `to_array()` + scattered scalar writes (`out[off + k*b + i]`), while the native Rust AVX2 implementation adds pure-YMM sign-bit jump stepping (`vpaddq`/`vpcmpgtq` and `vpaddd`/`vpsrad`) plus an in-register 4×4 transpose for contiguous 32 B / 16 B stores, and chooses L1D-friendly block sizes (`B=512` / 16 KiB for Xoshiro256++; `B=256` / 8 KiB + `B=128` / 4 KiB for Xoshiro128++) to avoid 4 KiB L1D set aliasing.

### Binary Size & Complexity Cost
- Linked release test binary (`bench_native_rand`): `.text` `+5336 B` (`363158` -> `368494 B`), `.data` `+32 B`, `.rodata` jump tables `384 B` total (`128 B` for Xoshiro256++ + `256 B` for Xoshiro128++).
- Added internal symbols: 4 (`fill_bytes_and_tail` + `fill_4lane_block` / `fill_8lane_block`).
- Zero new crate dependencies; `#[cfg(all(target_arch = "x86_64", not(miri), any(target_feature = "avx2", feature = "std")))]` preserves `no_std` and Miri builds cleanly.
