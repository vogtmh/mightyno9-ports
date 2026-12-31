//! numpy's `np.random.default_rng(seed)`: SeedSequence -> PCG64 (XSL-RR), as far as the exporters draw from it.

const INIT_A: u32 = 0x43b0_d7e5;
const MULT_A: u32 = 0x931e_8875;
const INIT_B: u32 = 0x8b51_f9dd;
const MULT_B: u32 = 0x58f3_8ded;
const MIX_MULT_L: u32 = 0xca01_f9dd;
const MIX_MULT_R: u32 = 0x4973_f715;
const PCG_MULT: u128 = 0x2360_ed05_1fc6_5da4_4385_df64_9fcc_f645;

fn hashmix(value: u32, hash: &mut u32) -> u32 {
    let mut value = value ^ *hash;
    *hash = hash.wrapping_mul(MULT_A);
    value = value.wrapping_mul(*hash);
    value ^ (value >> 16)
}

fn mix(x: u32, y: u32) -> u32 {
    let result = MIX_MULT_L
        .wrapping_mul(x)
        .wrapping_sub(MIX_MULT_R.wrapping_mul(y));
    result ^ (result >> 16)
}

/// SeedSequence(seed).generate_state(4, uint64) for a seed below 2**32.
fn seed_state(seed: u32) -> [u64; 4] {
    let mut pool = [0u32; 4];
    let mut hash = INIT_A;
    for (i, slot) in pool.iter_mut().enumerate() {
        *slot = hashmix(if i == 0 { seed } else { 0 }, &mut hash);
    }
    for src in 0..4 {
        for dst in 0..4 {
            if src != dst {
                pool[dst] = mix(pool[dst], hashmix(pool[src], &mut hash));
            }
        }
    }
    let mut hash = INIT_B;
    let words: Vec<u32> = (0..8)
        .map(|i| {
            let mut value = pool[i % 4] ^ hash;
            hash = hash.wrapping_mul(MULT_B);
            value = value.wrapping_mul(hash);
            value ^ (value >> 16)
        })
        .collect();
    std::array::from_fn(|k| words[2 * k] as u64 | (words[2 * k + 1] as u64) << 32)
}

pub struct Generator {
    state: u128,
    inc: u128,
}

impl Generator {
    pub fn new(seed: u32) -> Self {
        let words = seed_state(seed);
        let initstate = (words[0] as u128) << 64 | words[1] as u128;
        let initseq = (words[2] as u128) << 64 | words[3] as u128;
        let mut rng = Generator {
            state: 0,
            inc: initseq << 1 | 1,
        };
        rng.step();
        rng.state = rng.state.wrapping_add(initstate);
        rng.step();
        rng
    }

    fn step(&mut self) {
        self.state = self.state.wrapping_mul(PCG_MULT).wrapping_add(self.inc);
    }

    fn next_u64(&mut self) -> u64 {
        self.step();
        ((self.state >> 64) as u64 ^ self.state as u64).rotate_right((self.state >> 122) as u32)
    }

    pub fn random(&mut self) -> f64 {
        (self.next_u64() >> 11) as f64 * (1.0 / 9_007_199_254_740_992.0)
    }

    /// Generator.uniform(low, high, n).
    pub fn uniform(&mut self, low: f64, high: f64, n: usize) -> Vec<f64> {
        let range = high - low;
        (0..n).map(|_| low + range * self.random()).collect()
    }
}

#[cfg(test)]
mod tests {
    use super::Generator;

    #[test]
    fn matches_numpy_default_rng_0() {
        let mut rng = Generator::new(0);
        assert_eq!(rng.state, 35399562948360463058890781895381311971);
        assert_eq!(rng.inc, 87136372517582989555478159403783844777);
        assert_eq!(rng.random(), 0.6369616873214543);
        assert_eq!(rng.uniform(0.9, 0.995, 1)[0], 0.9256297378075677);
        assert_eq!(rng.uniform(0.0, 1.0, 1)[0], 0.04097352393619469);
    }
}
