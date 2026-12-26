# Target Sheet — `rust-random/rand`

## 1. Integration & Policy Rules

- **Repository:** `rust-random/rand` (`master`, head `173fb5e2d7fa265bd85ea63a4c49126328c4f640`)
- **Effective license:** Dual-licensed `MIT OR Apache-2.0` (`Cargo.toml`, `LICENSE-APACHE`, `LICENSE-MIT`, and per-file headers in `src/rngs/xoshiro256plusplus.rs` and `src/rngs/xoshiro128plusplus.rs`). Permissive; `copyleft_flag: false`.
- **AI policy:** Permitted with disclosure. Open PR `#1854` updates `.github/PULL_REQUEST_TEMPLATE.md` to add `# AI usage disclosure` ("Disclose usage of AI / LLM tools here.").
- **Issue-first rule:** None.
- **PR base branch & template:** `master`; `.github/PULL_REQUEST_TEMPLATE.md` includes a `CHANGELOG.md` checkbox, `# Summary`, `# Motivation`, `# Details` (plus PR `#1854` adds `# AI usage disclosure`).
- **Formatter & lint gates (`.github/workflows/test.yml`):**
  - `cargo fmt --all -- --check`
  - `cargo clippy --workspace --lib --bins --tests -- -D warnings`
  - `RUSTDOCFLAGS="-Dwarnings ..." cargo doc --all-features --no-deps`
  - `typos`
- **MSRV & edition:** Rust `1.85`, `edition = "2024"`.
- **Open PR conflicts:** Checked via `gh pr list --repo rust-random/rand --state open`:
  - `#1854` (`.github/` templates only)
  - `#1853` (`src/seq/iterator.rs`, `src/seq/index.rs`, `benches/benches/seq_choose.rs`, `CHANGELOG.md`)
  - `#1750` (`src/rngs/thread.rs`, `src/rngs/mod.rs`, `CHANGELOG.md`)
  - **Zero overlap** with `src/rngs/xoshiro256plusplus.rs` or `src/rngs/xoshiro128plusplus.rs`.

## 2. Execution Targets, Backends & Configuration Options

- **Targets tested in CI:** `x86_64-unknown-linux-gnu`, `x86_64-apple-darwin`, `x86_64-pc-windows-{gnu,msvc}`, `i686-unknown-linux-gnu`, `powerpc-unknown-linux-gnu` (big-endian!), `thumbv6m-none-eabi` (`no_std`), `aarch64-apple-ios`, Miri (`cargo miri test --no-default-features` and `--features=log`).
- **Feature matrix:**
  - Default: `["std", "std_rng", "sys_rng", "thread_rng"]`
  - `--no-default-features` (pure `core`, `#![no_std]`)
  - `--no-default-features --features alloc,sys_rng,unbiased`
  - `--features serde,log`
  - `--all-features` (nightly `simd_support`)
- **Shipped impact map:**
  - `Xoshiro256PlusPlus::try_fill_bytes` (`src/rngs/xoshiro256plusplus.rs:98`) — also backs `SmallRng::try_fill_bytes` on all 64-bit platforms (`src/rngs/small.rs:17`).
  - `Xoshiro128PlusPlus::try_fill_bytes` (`src/rngs/xoshiro128plusplus.rs:97`) — also backs `SmallRng::try_fill_bytes` on 16/32-bit platforms (`src/rngs/small.rs:15`).
  - Default builds on x86-64 compile with baseline SSE2 (not `-C target-feature=+avx2`), so runtime `std::arch::is_x86_feature_detected!("avx2")` (when `feature = "std"`) or compile-time `#[cfg(target_feature = "avx2")]` is required for default desktop/server builds to execute the AVX2 path, while `no_std`, big-endian (`powerpc`), Miri, ARM, and non-AVX2 CPUs cleanly fall back to the existing scalar `utils::fill_bytes_via_next_word`.

## 3. Numerical Contract & Oracle

- **Numerical regime:** **Regime A** (exact modular `u64` / `u32` integer & GF(2) bitwise arithmetic; 0 LSB drift).
- **Exact sequence & state preservation:** For every initial state `s` (including all-zero and reference seeds) and every buffer length `0..N`, `try_fill_bytes` MUST emit the exact same byte sequence AND leave `self.s` in the exact same state as `utils::fill_bytes_via_next_word(dst, || self.try_next_u64())` / `self.try_next_u32()`.
- **Big-endian safety:** x86-64 is little-endian, matching `to_le_bytes()` in `fill_bytes_via_next_word`. The AVX2 fast path is gated to `#[cfg(target_arch = "x86_64")]` (strictly little-endian), preserving big-endian compatibility on PowerPC/s390x.
- **Stack budget:** No large stack arrays (state fits in registers + 128 bytes of stack scratch at most).
- **Constant table budget:** Tiny `.rodata` footprint (≤ 224 bytes of jump polynomials per generator, generated and basis-verified by `rattle_opt/scripts/gen_jump_polys.py`).

## 4. Verification Coverage

- **Native on this host (`AMD Ryzen 9 7900X3D`, x86-64 Linux with AVX2, `rustc` stable):**
  - Rattle proofs (`bazel test --disk_cache="$RATTLE_BAZEL_DISK_CACHE" @rattle_dsp_proofs//dsp_core:dsp_core_test //base:... //opt:...`) + `lib_rand_xoshiro_rattle.so` FFI parity & benchmark harness.
  - Full `cargo test` across default features, `--no-default-features`, `--no-default-features --features alloc,sys_rng`, `--features serde,log`, `--examples`.
  - `cargo clippy --workspace --lib --bins --tests -- -D warnings`, `cargo fmt --all -- --check`.
  - Pinned CPU-0 (`taskset -c 0`) multi-arm benchmarks across `1 KiB`, `4 KiB`, `8 KiB`, `16 KiB`, `32 KiB`, `64 KiB` plus `rand`'s own `benches/benches/generators.rs`.
- **Not run locally:** Windows/macOS/iOS/PowerPC/Miri CI runners (marked accordingly in PR testing notes).
