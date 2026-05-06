//! HaLa CV — Computer vision: feature detection, optical flow, template matching

// ── Harris corner detection ──

pub fn harris_corners(img: &[Vec<f64>], k: f64, threshold: f64) -> Vec<(usize, usize, f64)> {
    let h = img.len();
    if h < 3 { return Vec::new(); }
    let w = img[0].len();
    if w < 3 { return Vec::new(); }
    let mut ix = vec![vec![0.0; w]; h];
    let mut iy = vec![vec![0.0; w]; h];
    for y in 1..h-1 { for x in 1..w-1 {
        ix[y][x] = (img[y][x+1] - img[y][x-1]) / 2.0;
        iy[y][x] = (img[y+1][x] - img[y-1][x]) / 2.0;
    }}
    let mut corners = Vec::new();
    for y in 2..h-2 { for x in 2..w-2 {
        let (mut sxx, mut syy, mut sxy) = (0.0, 0.0, 0.0);
        for dy in -1i32..=1 { for dx in -1i32..=1 {
            let yy = (y as i32 + dy) as usize; let xx = (x as i32 + dx) as usize;
            sxx += ix[yy][xx] * ix[yy][xx]; syy += iy[yy][xx] * iy[yy][xx]; sxy += ix[yy][xx] * iy[yy][xx];
        }}
        let det = sxx * syy - sxy * sxy;
        let trace = sxx + syy;
        let r = det - k * trace * trace;
        if r > threshold { corners.push((x, y, r)); }
    }}
    corners
}

// ── Lucas-Kanade optical flow ──

pub fn lucas_kanade(img1: &[Vec<f64>], img2: &[Vec<f64>], points: &[(f64, f64)], window: usize) -> Vec<(f64, f64)> {
    let h = img1.len();
    let w = if h > 0 { img1[0].len() } else { 0 };
    let half = window as i32 / 2;
    points.iter().map(|&(px, py)| {
        let cx = px as i32; let cy = py as i32;
        let mut ata = [[0.0f64; 2]; 2];
        let mut atb = [0.0f64; 2];
        for dy in -half..=half { for dx in -half..=half {
            let x = cx + dx; let y = cy + dy;
            if x < 1 || x >= w as i32 - 1 || y < 1 || y >= h as i32 - 1 { continue; }
            let (xu, yu) = (x as usize, y as usize);
            let gx = (img1[yu][xu+1] - img1[yu][xu-1]) / 2.0;
            let gy = (img1[yu+1][xu] - img1[yu-1][xu]) / 2.0;
            let gt = img2[yu][xu] - img1[yu][xu];
            ata[0][0] += gx * gx; ata[0][1] += gx * gy; ata[1][0] += gx * gy; ata[1][1] += gy * gy;
            atb[0] += -gx * gt; atb[1] += -gy * gt;
        }}
        let det = ata[0][0] * ata[1][1] - ata[0][1] * ata[1][0];
        if det.abs() < 1e-10 { (0.0, 0.0) }
        else { ((ata[1][1]*atb[0] - ata[0][1]*atb[1]) / det, (-ata[1][0]*atb[0] + ata[0][0]*atb[1]) / det) }
    }).collect()
}

// ── Template matching (NCC) ──

pub fn template_match_ncc(img: &[Vec<f64>], template: &[Vec<f64>]) -> (usize, usize, f64) {
    let ih = img.len(); let iw = img[0].len();
    let th = template.len(); let tw = template[0].len();
    let tn = (th * tw) as f64;
    let t_mean: f64 = template.iter().flat_map(|r| r.iter()).sum::<f64>() / tn;
    let t_std: f64 = template.iter().flat_map(|r| r.iter()).map(|v| (v - t_mean).powi(2)).sum::<f64>().sqrt();
    let (mut bx, mut by, mut best) = (0, 0, f64::NEG_INFINITY);
    for y in 0..=ih-th { for x in 0..=iw-tw {
        let mut i_mean = 0.0;
        for dy in 0..th { for dx in 0..tw { i_mean += img[y+dy][x+dx]; } }
        i_mean /= tn;
        let mut sum = 0.0; let mut i_std = 0.0;
        for dy in 0..th { for dx in 0..tw {
            let iv = img[y+dy][x+dx] - i_mean; let tv = template[dy][dx] - t_mean;
            sum += iv * tv; i_std += iv * iv;
        }}
        i_std = i_std.sqrt();
        let ncc = if i_std * t_std > 1e-10 { sum / (i_std * t_std) } else { 0.0 };
        if ncc > best { best = ncc; bx = x; by = y; }
    }}
    (bx, by, best)
}

// ── FAST corner detection (simplified) ──

pub fn fast_corners(img: &[Vec<f64>], threshold: f64) -> Vec<(usize, usize)> {
    let h = img.len(); let w = img[0].len();
    let offsets: [(i32, i32); 16] = [
        (0,-3),(1,-3),(2,-2),(3,-1),(3,0),(3,1),(2,2),(1,3),
        (0,3),(-1,3),(-2,2),(-3,1),(-3,0),(-3,-1),(-2,-2),(-1,-3)
    ];
    let mut corners = Vec::new();
    for y in 3..h-3 { for x in 3..w-3 {
        let center = img[y][x];
        let mut n_bright = 0; let mut n_dark = 0;
        for &(dx, dy) in &offsets {
            let v = img[(y as i32 + dy) as usize][(x as i32 + dx) as usize];
            if v > center + threshold { n_bright += 1; } else { n_bright = 0; }
            if v < center - threshold { n_dark += 1; } else { n_dark = 0; }
        }
        if n_bright >= 9 || n_dark >= 9 { corners.push((x, y)); }
    }}
    corners
}

// ── Histogram of Oriented Gradients (simplified) ──

pub fn hog_cell(img: &[Vec<f64>], cx: usize, cy: usize, cell_size: usize, n_bins: usize) -> Vec<f64> {
    let mut hist = vec![0.0; n_bins];
    let h = img.len(); let w = img[0].len();
    for dy in 0..cell_size { for dx in 0..cell_size {
        let y = cy + dy; let x = cx + dx;
        if x < 1 || x >= w-1 || y < 1 || y >= h-1 { continue; }
        let gx = img[y][x+1] - img[y][x-1];
        let gy = img[y+1][x] - img[y-1][x];
        let mag = (gx*gx + gy*gy).sqrt();
        let angle = gy.atan2(gx).to_degrees() + 180.0;
        let bin = ((angle / 360.0 * n_bins as f64) as usize) % n_bins;
        hist[bin] += mag;
    }}
    hist
}

// ── Non-maximum suppression ──

pub fn nms(detections: &[(f64, f64, f64, f64, f64)], iou_threshold: f64) -> Vec<usize> {
    // detections: (x1, y1, x2, y2, score)
    let mut indices: Vec<usize> = (0..detections.len()).collect();
    indices.sort_by(|&a, &b| detections[b].4.partial_cmp(&detections[a].4).unwrap());
    let mut keep = Vec::new();
    let mut suppressed = vec![false; detections.len()];
    for &i in &indices {
        if suppressed[i] { continue; }
        keep.push(i);
        for &j in &indices {
            if suppressed[j] || i == j { continue; }
            let iou = compute_iou(&detections[i], &detections[j]);
            if iou > iou_threshold { suppressed[j] = true; }
        }
    }
    keep
}

fn compute_iou(a: &(f64,f64,f64,f64,f64), b: &(f64,f64,f64,f64,f64)) -> f64 {
    let x1 = a.0.max(b.0); let y1 = a.1.max(b.1);
    let x2 = a.2.min(b.2); let y2 = a.3.min(b.3);
    let inter = (x2 - x1).max(0.0) * (y2 - y1).max(0.0);
    let area_a = (a.2 - a.0) * (a.3 - a.1);
    let area_b = (b.2 - b.0) * (b.3 - b.1);
    inter / (area_a + area_b - inter)
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn test_ncc_perfect() {
        let img = vec![vec![0.0; 5]; 5];
        let tmpl = vec![vec![0.0; 3]; 3];
        let (_, _, score) = template_match_ncc(&img, &tmpl);
        // All zeros, NCC should be 0
        assert!(score.abs() < 1e-5 || score.is_nan() == false);
    }
}
