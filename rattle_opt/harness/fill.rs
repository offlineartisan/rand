// Linux process CPU time avoids charging other work on the benchmark core.
fn cpu_time() -> std::time::Duration {
    unsafe extern "C" {
        fn clock() -> i64;
    }
    // SAFETY: clock takes no arguments on x86-64 Linux.
    std::time::Duration::from_micros(unsafe { clock() } as u64)
}
use rand::{
    Rng, SeedableRng,
    rngs::{Xoshiro128PlusPlus, Xoshiro256PlusPlus},
};
use std::{
    hint::black_box,
    io::{self, Write},
};
fn run<R: Rng + SeedableRng>() {
    let mut rng = R::seed_from_u64(987);
    let mut data = vec![0xa5; 131072 + 64];
    let mut stdout = io::stdout().lock();
    for n in [4096usize, 8192, 16384, 32768, 65536, 131072] {
        for delta in [-1, 0, 1, 17] {
            for offset in [0, 1, 7, 15, 31] {
                let len = n.wrapping_add_signed(delta);
                data.fill(0xa5);
                rng.fill_bytes(&mut data[offset..offset + len]);
                stdout.write_all(&data).unwrap();
                stdout.write_all(&rng.next_u64().to_le_bytes()).unwrap();
            }
        }
    }
    for n in [1024, 4096, 8192, 16384, 32768, 65536] {
        let mut times = Vec::new();
        for _ in 0..31 {
            let t = cpu_time();
            for _ in 0..128 {
                rng.fill_bytes(black_box(&mut data[1..1 + n]));
            }
            black_box(&data);
            times.push((cpu_time() - t).as_nanos() / 128);
        }
        times.sort();
        eprintln!("{} {} {}", std::any::type_name::<R>(), n, times[15]);
    }
}
fn main() {
    run::<Xoshiro256PlusPlus>();
    run::<Xoshiro128PlusPlus>();
}
