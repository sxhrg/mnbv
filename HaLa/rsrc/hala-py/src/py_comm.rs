use pyo3::prelude::*;

pub fn register(m: &Bound<'_, PyModule>) -> PyResult<()> {
    #[pyfn(m)]
    fn bpsk_modulate(bits: Vec<u8>) -> Vec<f64> {
        bits.iter().map(|&b| if b == 0 { -1.0 } else { 1.0 }).collect()
    }

    #[pyfn(m)]
    fn bpsk_demodulate(signal: Vec<f64>) -> Vec<u8> {
        signal.iter().map(|&s| if s >= 0.0 { 1 } else { 0 }).collect()
    }

    #[pyfn(m)]
    fn qpsk_modulate(bits: Vec<u8>) -> Vec<(f64, f64)> {
        let inv_sqrt2 = 1.0 / std::f64::consts::SQRT_2;
        bits.chunks(2).map(|chunk| {
            let i = if chunk[0] == 0 { -inv_sqrt2 } else { inv_sqrt2 };
            let q = if chunk.len() > 1 && chunk[1] == 1 { inv_sqrt2 } else { -inv_sqrt2 };
            (i, q)
        }).collect()
    }

    #[pyfn(m)]
    fn qpsk_demodulate(signal: Vec<(f64, f64)>) -> Vec<u8> {
        let mut bits = Vec::new();
        for (i, q) in signal {
            bits.push(if i >= 0.0 { 1 } else { 0 });
            bits.push(if q >= 0.0 { 1 } else { 0 });
        }
        bits
    }

    #[pyfn(m)]
    fn awgn_channel(signal: Vec<f64>, snr_db: f64, seed: u64) -> Vec<f64> {
        let mut rng = SimpleRng::new(seed);
        let signal_power: f64 = signal.iter().map(|s| s * s).sum::<f64>() / signal.len() as f64;
        let noise_power = signal_power / (10.0f64).powf(snr_db / 10.0);
        let sigma = noise_power.sqrt();
        signal.iter().map(|&s| s + sigma * rng.normal()).collect()
    }

    #[pyfn(m)]
    fn hamming74_encode(data: Vec<u8>) -> Vec<u8> {
        let mut encoded = Vec::new();
        for chunk in data.chunks(4) {
            let d = [
                if chunk.len() > 0 { chunk[0] } else { 0 },
                if chunk.len() > 1 { chunk[1] } else { 0 },
                if chunk.len() > 2 { chunk[2] } else { 0 },
                if chunk.len() > 3 { chunk[3] } else { 0 },
            ];
            let p1 = d[0] ^ d[1] ^ d[3];
            let p2 = d[0] ^ d[2] ^ d[3];
            let p3 = d[1] ^ d[2] ^ d[3];
            encoded.extend_from_slice(&[p1, p2, d[0], p3, d[1], d[2], d[3]]);
        }
        encoded
    }

    #[pyfn(m)]
    fn crc32(data: Vec<u8>) -> u32 {
        let mut crc: u32 = 0xFFFFFFFF;
        for &byte in &data {
            crc ^= byte as u32;
            for _ in 0..8 {
                if crc & 1 != 0 {
                    crc = (crc >> 1) ^ 0xEDB88320;
                } else {
                    crc >>= 1;
                }
            }
        }
        crc ^ 0xFFFFFFFF
    }

    #[pyfn(m)]
    fn entropy(probs: Vec<f64>) -> f64 {
        -probs.iter().filter(|&&p| p > 0.0).map(|&p| p * p.log2()).sum::<f64>()
    }

    #[pyfn(m)]
    fn ber(tx: Vec<u8>, rx: Vec<u8>) -> f64 {
        let errors: usize = tx.iter().zip(rx.iter()).filter(|(&a, &b)| a != b).count();
        errors as f64 / tx.len() as f64
    }

    Ok(())
}

struct SimpleRng { state: u64 }
impl SimpleRng {
    fn new(seed: u64) -> Self { SimpleRng { state: seed.wrapping_add(1) } }
    fn next_u64(&mut self) -> u64 {
        self.state ^= self.state << 13;
        self.state ^= self.state >> 7;
        self.state ^= self.state << 17;
        self.state
    }
    fn next_f64(&mut self) -> f64 { (self.next_u64() >> 11) as f64 / (1u64 << 53) as f64 }
    fn normal(&mut self) -> f64 {
        let u1 = self.next_f64().max(1e-15);
        let u2 = self.next_f64();
        (-2.0 * u1.ln()).sqrt() * (2.0 * std::f64::consts::PI * u2).cos()
    }
}
