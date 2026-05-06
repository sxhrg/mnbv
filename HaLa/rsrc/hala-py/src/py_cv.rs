use pyo3::prelude::*;
use numpy::{PyArray2, PyReadonlyArray2, IntoPyArray};

pub fn register(m: &Bound<'_, PyModule>) -> PyResult<()> {
    #[pyfn(m)]
    fn harris_corners(img: Vec<Vec<f64>>, k: f64, threshold: f64) -> Vec<(usize, usize, f64)> {
        let h = img.len();
        if h < 3 { return Vec::new(); }
        let w = img[0].len();
        if w < 3 { return Vec::new(); }

        // Compute gradients
        let mut ix = vec![vec![0.0; w]; h];
        let mut iy = vec![vec![0.0; w]; h];
        for y in 1..h - 1 {
            for x in 1..w - 1 {
                ix[y][x] = (img[y][x + 1] - img[y][x - 1]) / 2.0;
                iy[y][x] = (img[y + 1][x] - img[y - 1][x]) / 2.0;
            }
        }

        let mut corners = Vec::new();
        let win = 1i32;
        for y in 2..h - 2 {
            for x in 2..w - 2 {
                let mut sxx = 0.0;
                let mut syy = 0.0;
                let mut sxy = 0.0;
                for dy in -win..=win {
                    for dx in -win..=win {
                        let yy = (y as i32 + dy) as usize;
                        let xx = (x as i32 + dx) as usize;
                        sxx += ix[yy][xx] * ix[yy][xx];
                        syy += iy[yy][xx] * iy[yy][xx];
                        sxy += ix[yy][xx] * iy[yy][xx];
                    }
                }
                let det = sxx * syy - sxy * sxy;
                let trace = sxx + syy;
                let response = det - k * trace * trace;
                if response > threshold {
                    corners.push((x, y, response));
                }
            }
        }
        corners
    }

    #[pyfn(m)]
    fn lucas_kanade(img1: Vec<Vec<f64>>, img2: Vec<Vec<f64>>, points: Vec<(f64, f64)>, window: usize) -> Vec<(f64, f64)> {
        let h = img1.len();
        let w = if h > 0 { img1[0].len() } else { 0 };
        let half = window as i32 / 2;
        let mut flows = Vec::new();

        for &(px, py) in &points {
            let cx = px as i32;
            let cy = py as i32;
            let mut atb = [0.0f64; 2];
            let mut ata = [[0.0f64; 2]; 2];

            for dy in -half..=half {
                for dx in -half..=half {
                    let x = cx + dx;
                    let y = cy + dy;
                    if x < 1 || x >= w as i32 - 1 || y < 1 || y >= h as i32 - 1 { continue; }
                    let (xu, yu) = (x as usize, y as usize);
                    let ix = (img1[yu][xu + 1] - img1[yu][xu - 1]) / 2.0;
                    let iy = (img1[yu + 1][xu] - img1[yu - 1][xu]) / 2.0;
                    let it = img2[yu][xu] - img1[yu][xu];
                    ata[0][0] += ix * ix;
                    ata[0][1] += ix * iy;
                    ata[1][0] += ix * iy;
                    ata[1][1] += iy * iy;
                    atb[0] += -ix * it;
                    atb[1] += -iy * it;
                }
            }

            let det = ata[0][0] * ata[1][1] - ata[0][1] * ata[1][0];
            if det.abs() < 1e-10 {
                flows.push((0.0, 0.0));
            } else {
                let vx = (ata[1][1] * atb[0] - ata[0][1] * atb[1]) / det;
                let vy = (-ata[1][0] * atb[0] + ata[0][0] * atb[1]) / det;
                flows.push((vx, vy));
            }
        }
        flows
    }

    #[pyfn(m)]
    fn template_match_ncc(img: Vec<Vec<f64>>, template: Vec<Vec<f64>>) -> (usize, usize, f64) {
        let ih = img.len();
        let iw = img[0].len();
        let th = template.len();
        let tw = template[0].len();
        let t_mean: f64 = template.iter().flat_map(|r| r.iter()).sum::<f64>() / (th * tw) as f64;
        let t_std: f64 = template.iter().flat_map(|r| r.iter()).map(|v| (v - t_mean).powi(2)).sum::<f64>().sqrt();

        let mut best_x = 0;
        let mut best_y = 0;
        let mut best_ncc = f64::NEG_INFINITY;

        for y in 0..=ih - th {
            for x in 0..=iw - tw {
                let mut sum = 0.0;
                let mut i_mean = 0.0;
                for dy in 0..th {
                    for dx in 0..tw {
                        i_mean += img[y + dy][x + dx];
                    }
                }
                i_mean /= (th * tw) as f64;
                let mut i_std = 0.0;
                for dy in 0..th {
                    for dx in 0..tw {
                        let iv = img[y + dy][x + dx] - i_mean;
                        let tv = template[dy][dx] - t_mean;
                        sum += iv * tv;
                        i_std += iv * iv;
                    }
                }
                i_std = i_std.sqrt();
                let ncc = if i_std * t_std > 1e-10 { sum / (i_std * t_std) } else { 0.0 };
                if ncc > best_ncc { best_ncc = ncc; best_x = x; best_y = y; }
            }
        }
        (best_x, best_y, best_ncc)
    }

    Ok(())
}
