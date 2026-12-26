# Xoshiro bulk filling

Use `RATTLE_DSP=/path/to/rattle bash rattle_opt/scripts/check.sh` with Rattle installed. The comparison used revision 2bf953f98f2ade10b7aca31f5a43814709d453fe.

The separate Rattle block contracts require lanes at the specified offsets. They cover the order of output words and the final state given those inputs. The Python script checks the offsets against scalar iteration on every basis vector. The Rust intrinsics, runtime dispatch and final partial bytes rely on native tests.

For a native comparison copy `rattle_opt/harness/fill.rs` to `examples/fill.rs` on the upstream base and the native topic branch. Build with `cargo build --release --example fill` and run `taskset -c 8 target/release/examples/fill > output.bin` on Linux x86-64. Compare the output files with cmp. They include the sentinel bytes on both sides of each slice and a follow-up draw. Standard error lists generator, length and median process CPU nanoseconds per fill over 31 batches of 128 calls.
