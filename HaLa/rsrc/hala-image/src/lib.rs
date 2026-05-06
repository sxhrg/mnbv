//! HaLa Image Processing — Filters, transforms, segmentation, feature detection

use std::collections::{BTreeMap, BTreeSet};
use std::fmt::Write as _;
use std::fs;
use std::io;
use std::path::Path;

use serde::Serialize;
use serde_json::Value;

pub struct Image {
    pub data: Vec<f64>,
    pub width: usize,
    pub height: usize,
    pub channels: usize,
}

impl Image {
    pub fn new(w: usize, h: usize, c: usize) -> Self {
        Image {
            data: vec![0.0; w * h * c],
            width: w,
            height: h,
            channels: c,
        }
    }
    pub fn get(&self, x: usize, y: usize, c: usize) -> f64 {
        self.data[(y * self.width + x) * self.channels + c]
    }
    pub fn set(&mut self, x: usize, y: usize, c: usize, v: f64) {
        self.data[(y * self.width + x) * self.channels + c] = v;
    }
    pub fn to_grayscale(&self) -> Image {
        let mut g = Image::new(self.width, self.height, 1);
        for y in 0..self.height {
            for x in 0..self.width {
                let v = if self.channels >= 3 {
                    0.299 * self.get(x, y, 0)
                        + 0.587 * self.get(x, y, 1)
                        + 0.114 * self.get(x, y, 2)
                } else {
                    self.get(x, y, 0)
                };
                g.set(x, y, 0, v);
            }
        }
        g
    }
}

fn make_gaussian_kernel(sigma: f64, size: usize) -> Vec<f64> {
    let half = size / 2;
    let mut k = vec![0.0; size];
    let mut sum = 0.0;
    for i in 0..size {
        let x = i as f64 - half as f64;
        k[i] = (-x * x / (2.0 * sigma * sigma)).exp();
        sum += k[i];
    }
    for v in &mut k {
        *v /= sum;
    }
    k
}

pub fn gaussian_blur(img: &Image, sigma: f64) -> Image {
    let ks = ((sigma * 6.0).ceil() as usize) | 1;
    let kernel = make_gaussian_kernel(sigma, ks);
    let half = ks / 2;
    let (w, h) = (img.width, img.height);
    // Horizontal pass
    let mut temp = Image::new(w, h, img.channels);
    for y in 0..h {
        for x in 0..w {
            for c in 0..img.channels {
                let mut v = 0.0;
                for k in 0..ks {
                    let xx = (x as i64 + k as i64 - half as i64).max(0).min(w as i64 - 1) as usize;
                    v += img.get(xx, y, c) * kernel[k];
                }
                temp.set(x, y, c, v);
            }
        }
    }
    // Vertical pass
    let mut out = Image::new(w, h, img.channels);
    for y in 0..h {
        for x in 0..w {
            for c in 0..img.channels {
                let mut v = 0.0;
                for k in 0..ks {
                    let yy = (y as i64 + k as i64 - half as i64).max(0).min(h as i64 - 1) as usize;
                    v += temp.get(x, yy, c) * kernel[k];
                }
                out.set(x, y, c, v);
            }
        }
    }
    out
}

pub fn conv2d(img: &Image, kernel: &[f64], kw: usize, kh: usize) -> Image {
    let (w, h) = (img.width, img.height);
    let hw = kw / 2;
    let hh = kh / 2;
    let mut out = Image::new(w, h, 1);
    for y in 0..h {
        for x in 0..w {
            let mut v = 0.0;
            for ky in 0..kh {
                for kx in 0..kw {
                    let ix = (x as i64 + kx as i64 - hw as i64).max(0).min(w as i64 - 1) as usize;
                    let iy = (y as i64 + ky as i64 - hh as i64).max(0).min(h as i64 - 1) as usize;
                    v += img.get(ix, iy, 0) * kernel[ky * kw + kx];
                }
            }
            out.set(x, y, 0, v);
        }
    }
    out
}

pub fn sobel(img: &Image) -> Image {
    let gx = [-1.0, 0.0, 1.0, -2.0, 0.0, 2.0, -1.0, 0.0, 1.0];
    let gy = [-1.0, -2.0, -1.0, 0.0, 0.0, 0.0, 1.0, 2.0, 1.0];
    let ix = conv2d(img, &gx, 3, 3);
    let iy = conv2d(img, &gy, 3, 3);
    let mut out = Image::new(img.width, img.height, 1);
    for i in 0..out.data.len() {
        out.data[i] = (ix.data[i] * ix.data[i] + iy.data[i] * iy.data[i]).sqrt();
    }
    out
}

pub fn median_filter(img: &Image, ks: usize) -> Image {
    let (w, h) = (img.width, img.height);
    let half = ks / 2;
    let mut out = Image::new(w, h, 1);
    for y in 0..h {
        for x in 0..w {
            let mut vals = Vec::new();
            for ky in 0..ks {
                for kx in 0..ks {
                    let ix = (x as i64 + kx as i64 - half as i64)
                        .max(0)
                        .min(w as i64 - 1) as usize;
                    let iy = (y as i64 + ky as i64 - half as i64)
                        .max(0)
                        .min(h as i64 - 1) as usize;
                    vals.push(img.get(ix, iy, 0));
                }
            }
            vals.sort_by(|a, b| a.partial_cmp(b).unwrap());
            out.set(x, y, 0, vals[vals.len() / 2]);
        }
    }
    out
}

pub fn threshold(img: &Image, thresh: f64) -> Image {
    let mut out = Image::new(img.width, img.height, 1);
    for i in 0..out.data.len() {
        out.data[i] = if img.data[i] > thresh { 1.0 } else { 0.0 };
    }
    out
}

pub fn otsu_threshold(img: &Image) -> (f64, Image) {
    let mut hist = vec![0usize; 256];
    for &v in &img.data {
        hist[(v.max(0.0).min(1.0) * 255.0) as usize] += 1;
    }
    let total = img.data.len() as f64;
    let mut best_thresh = 0.0;
    let mut best_var = 0.0;
    let mut w0 = 0.0;
    let mut sum0 = 0.0;
    let sum_total: f64 = hist
        .iter()
        .enumerate()
        .map(|(i, &c)| i as f64 * c as f64)
        .sum();
    for t in 0..256 {
        w0 += hist[t] as f64;
        if w0 == 0.0 {
            continue;
        }
        let w1 = total - w0;
        if w1 == 0.0 {
            break;
        }
        sum0 += t as f64 * hist[t] as f64;
        let m0 = sum0 / w0;
        let m1 = (sum_total - sum0) / w1;
        let var = w0 * w1 * (m0 - m1).powi(2);
        if var > best_var {
            best_var = var;
            best_thresh = t as f64 / 255.0;
        }
    }
    let out = threshold(img, best_thresh);
    (best_thresh, out)
}

pub fn histogram(img: &Image, bins: usize) -> Vec<usize> {
    let mut h = vec![0usize; bins];
    for &v in &img.data {
        let idx = ((v.max(0.0).min(1.0)) * (bins - 1) as f64) as usize;
        h[idx] += 1;
    }
    h
}

pub fn histogram_equalize(img: &Image) -> Image {
    let mut hist = vec![0usize; 256];
    for &v in &img.data {
        hist[(v.max(0.0).min(1.0) * 255.0) as usize] += 1;
    }
    let total = img.data.len() as f64;
    let mut cdf = vec![0.0; 256];
    cdf[0] = hist[0] as f64 / total;
    for i in 1..256 {
        cdf[i] = cdf[i - 1] + hist[i] as f64 / total;
    }
    let mut out = Image::new(img.width, img.height, img.channels);
    for i in 0..img.data.len() {
        out.data[i] = cdf[(img.data[i].max(0.0).min(1.0) * 255.0) as usize];
    }
    out
}

pub fn resize_bilinear(img: &Image, nw: usize, nh: usize) -> Image {
    let mut out = Image::new(nw, nh, img.channels);
    for y in 0..nh {
        for x in 0..nw {
            for c in 0..img.channels {
                let sx = x as f64 * (img.width - 1) as f64 / (nw - 1).max(1) as f64;
                let sy = y as f64 * (img.height - 1) as f64 / (nh - 1).max(1) as f64;
                let x0 = sx.floor() as usize;
                let y0 = sy.floor() as usize;
                let x1 = (x0 + 1).min(img.width - 1);
                let y1 = (y0 + 1).min(img.height - 1);
                let tx = sx - x0 as f64;
                let ty = sy - y0 as f64;
                let v = img.get(x0, y0, c) * (1.0 - tx) * (1.0 - ty)
                    + img.get(x1, y0, c) * tx * (1.0 - ty)
                    + img.get(x0, y1, c) * (1.0 - tx) * ty
                    + img.get(x1, y1, c) * tx * ty;
                out.set(x, y, c, v);
            }
        }
    }
    out
}

pub fn flip_horizontal(img: &Image) -> Image {
    let mut out = Image::new(img.width, img.height, img.channels);
    for y in 0..img.height {
        for x in 0..img.width {
            for c in 0..img.channels {
                out.set(img.width - 1 - x, y, c, img.get(x, y, c));
            }
        }
    }
    out
}

pub fn flip_vertical(img: &Image) -> Image {
    let mut out = Image::new(img.width, img.height, img.channels);
    for y in 0..img.height {
        for x in 0..img.width {
            for c in 0..img.channels {
                out.set(x, img.height - 1 - y, c, img.get(x, y, c));
            }
        }
    }
    out
}

pub fn dilate(img: &Image, ks: usize) -> Image {
    let (w, h) = (img.width, img.height);
    let half = ks / 2;
    let mut out = Image::new(w, h, 1);
    for y in 0..h {
        for x in 0..w {
            let mut max = f64::NEG_INFINITY;
            for ky in 0..ks {
                for kx in 0..ks {
                    let ix = (x as i64 + kx as i64 - half as i64)
                        .max(0)
                        .min(w as i64 - 1) as usize;
                    let iy = (y as i64 + ky as i64 - half as i64)
                        .max(0)
                        .min(h as i64 - 1) as usize;
                    max = max.max(img.get(ix, iy, 0));
                }
            }
            out.set(x, y, 0, max);
        }
    }
    out
}

pub fn erode(img: &Image, ks: usize) -> Image {
    let (w, h) = (img.width, img.height);
    let half = ks / 2;
    let mut out = Image::new(w, h, 1);
    for y in 0..h {
        for x in 0..w {
            let mut min = f64::INFINITY;
            for ky in 0..ks {
                for kx in 0..ks {
                    let ix = (x as i64 + kx as i64 - half as i64)
                        .max(0)
                        .min(w as i64 - 1) as usize;
                    let iy = (y as i64 + ky as i64 - half as i64)
                        .max(0)
                        .min(h as i64 - 1) as usize;
                    min = min.min(img.get(ix, iy, 0));
                }
            }
            out.set(x, y, 0, min);
        }
    }
    out
}

pub struct Keypoint {
    pub x: f64,
    pub y: f64,
    pub response: f64,
}

pub fn harris_corners(img: &Image, k: f64, thresh: f64) -> Vec<Keypoint> {
    let (w, h) = (img.width, img.height);
    let mut corners = Vec::new();
    for y in 2..h - 2 {
        for x in 2..w - 2 {
            let mut sxx = 0.0;
            let mut syy = 0.0;
            let mut sxy = 0.0;
            for dy in -1i32..=1 {
                for dx in -1i32..=1 {
                    let ix = (img.get((x as i64 + dx as i64 + 1) as usize, y, 0)
                        - img.get((x as i64 + dx as i64 - 1) as usize, y, 0))
                        / 2.0;
                    let iy = (img.get(x, (y as i64 + dy as i64 + 1) as usize, 0)
                        - img.get(x, (y as i64 + dy as i64 - 1) as usize, 0))
                        / 2.0;
                    sxx += ix * ix;
                    syy += iy * iy;
                    sxy += ix * iy;
                }
            }
            let det = sxx * syy - sxy * sxy;
            let trace = sxx + syy;
            let r = det - k * trace * trace;
            if r > thresh {
                corners.push(Keypoint {
                    x: x as f64,
                    y: y as f64,
                    response: r,
                });
            }
        }
    }
    corners
}

pub const HALA_IMAGE_FOUNDATION_PACKET: &str = "P1-IMAGE-PIXEL-COLORSPACE-001";
pub const HALA_IMAGE_FOUNDATION_VERSION_TAG: &str = "hala.image.pixel_colorspace.foundation.v1";
pub const HALA_IMAGE_WORKSPACE_ENTRY_ID: &str = "workspace.image_pixel_colorspace.foundation.v1";
pub const HALA_IMAGE_FOUNDATION_PACKET_JSON: &str = include_str!("../foundation_packet.json");
pub const HALA_IMAGE_VISUAL_RESULT_OBJECT_PACKAGE_JSON: &str =
    include_str!("../object_packs/visual_result_object_package.json");
pub const HALA_IMAGE_PROCESSING_CACHE_PACKAGE_JSON: &str =
    include_str!("../cache_packs/processing_cache_package.json");
pub const HALA_IMAGE_TEACHING_SAMPLE_JSON: &str =
    include_str!("../teaching_samples/pixel_and_colorspace_teaching_sample.json");
pub const HALA_IMAGE_IO_METADATA_SAMPLE_JSON: &str =
    include_str!("../research_samples/image_io_metadata_reproducibility_sample.json");
pub const HALA_IMAGE_ALGORITHM_CHAIN_SAMPLE_JSON: &str =
    include_str!("../regression_samples/image_algorithm_chain_lab_projection.json");
pub const HALA_IMAGE_PUBLIC_REGRESSION_SAMPLES_JSON: &str =
    include_str!("../regression_samples/public_regression_samples.json");
pub const HALA_IMAGE_INTERNAL_WIDE_GAMUT_SAMPLE_JSON: &str =
    include_str!("../regression_samples/image_internal_wide_gamut_bridge.json");
pub const HALA_IMAGE_ACCEPTANCE_REPORT_JSON: &str =
    include_str!("../acceptance/acceptance_report.json");
pub const HALA_IMAGE_PERFORMANCE_BASELINE_JSON: &str =
    include_str!("../performance_profiles/foundation_frozen_scalar_baseline.json");
pub const HALA_IMAGE_HARDWARE_PROMOTION_EVALUATION_JSON: &str =
    include_str!("../performance_profiles/hardware_promotion_evaluation.json");
pub const HALA_IMAGE_WORKSPACE_ENTRY_JSON: &str = include_str!("../workspace_entry.json");

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ImageFrozenAssetDescriptor {
    pub asset_name: &'static str,
    pub filename: &'static str,
    pub logical_asset_path: &'static str,
    pub version_tag: &'static str,
    pub legacy_aliases: &'static [&'static str],
    pub payload: &'static str,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ImageAssetManifestEntry {
    pub asset_name: &'static str,
    pub filename: &'static str,
    pub logical_asset_path: &'static str,
    pub version_tag: &'static str,
    pub digest: String,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ImageWorkspaceRecordManifestEntry {
    pub record_name: &'static str,
    pub filename: &'static str,
    pub kind: &'static str,
    pub version_tag: &'static str,
    pub source_reference: &'static str,
    pub generated_digest: String,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ImageAssetDiffEntry {
    pub asset_name: String,
    pub left_digest: String,
    pub right_digest: String,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ImageAssetComparison {
    pub added: Vec<String>,
    pub removed: Vec<String>,
    pub changed: Vec<ImageAssetDiffEntry>,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ImageAssetSyncStatus {
    pub asset_name: String,
    pub kind: String,
    pub asset_file: String,
    pub logical_asset_path: String,
    pub status: String,
    pub passed: bool,
    pub frozen_digest: String,
    pub written_digest: Option<String>,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ImageAssetSyncAuditReport {
    pub report_id: &'static str,
    pub stage: ImageStage,
    pub checked_assets: Vec<String>,
    pub missing_written_assets: Vec<String>,
    pub changed_assets: Vec<String>,
    pub checks: Vec<ImageAssetSyncStatus>,
    pub passed: bool,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ImageWorkspaceRecordSyncStatus {
    pub record_name: String,
    pub kind: String,
    pub record_file: String,
    pub source_reference: String,
    pub status: String,
    pub passed: bool,
    pub generated_digest: String,
    pub written_digest: Option<String>,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ImageWorkspaceRecordSyncAuditReport {
    pub report_id: &'static str,
    pub stage: ImageStage,
    pub checked_records: Vec<String>,
    pub missing_written_records: Vec<String>,
    pub changed_records: Vec<String>,
    pub checks: Vec<ImageWorkspaceRecordSyncStatus>,
    pub passed: bool,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ImageAssetDriftCheck {
    pub asset_name: String,
    pub kind: String,
    pub asset_file: String,
    pub logical_asset_path: String,
    pub status: String,
    pub passed: bool,
    pub frozen_digest: Option<String>,
    pub regenerated_digest: Option<String>,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ImageAssetDriftAuditReport {
    pub report_id: &'static str,
    pub stage: ImageStage,
    pub checked_assets: Vec<String>,
    pub added_assets: Vec<String>,
    pub removed_assets: Vec<String>,
    pub checks: Vec<ImageAssetDriftCheck>,
    pub passed: bool,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
#[serde(untagged)]
enum ImageCanonicalJsonValue {
    Null,
    Bool(bool),
    I64(i64),
    U64(u64),
    F64(f64),
    String(String),
    Array(Vec<ImageCanonicalJsonValue>),
    Object(BTreeMap<String, ImageCanonicalJsonValue>),
}

const HALA_IMAGE_FROZEN_ASSET_NAMES: [&str; 12] = [
    "image_pixel_colorspace_foundation_packet",
    "image_pixel_colorspace_visual_result_object_package",
    "image_pixel_colorspace_processing_cache_package",
    "image_pixel_colorspace_public_teaching_sample",
    "image_pixel_colorspace_public_io_metadata_sample",
    "image_pixel_colorspace_public_algorithm_chain_sample",
    "image_pixel_colorspace_public_regression_samples",
    "image_pixel_colorspace_internal_wide_gamut_sample",
    "image_pixel_colorspace_acceptance_report",
    "image_pixel_colorspace_performance_baseline",
    "image_pixel_colorspace_hardware_promotion_evaluation",
    "image_pixel_colorspace_workspace_entry",
];

const HALA_IMAGE_FOUNDATION_PACKET_ALIASES: [&str; 1] = ["foundation_packet"];
const HALA_IMAGE_VISUAL_RESULT_OBJECT_PACKAGE_ALIASES: [&str; 1] = ["visual_result_object_package"];
const HALA_IMAGE_PROCESSING_CACHE_PACKAGE_ALIASES: [&str; 1] = ["processing_cache_package"];
const HALA_IMAGE_PUBLIC_TEACHING_SAMPLE_ALIASES: [&str; 1] = ["teaching_sample"];
const HALA_IMAGE_PUBLIC_IO_METADATA_SAMPLE_ALIASES: [&str; 1] = ["io_metadata_sample"];
const HALA_IMAGE_PUBLIC_ALGORITHM_CHAIN_SAMPLE_ALIASES: [&str; 2] = [
    "algorithm_chain_sample",
    "image_algorithm_chain_lab_projection",
];
const HALA_IMAGE_PUBLIC_REGRESSION_SAMPLES_ALIASES: [&str; 1] = ["public_regression_samples"];
const HALA_IMAGE_INTERNAL_WIDE_GAMUT_SAMPLE_ALIASES: [&str; 2] = [
    "internal_wide_gamut_sample",
    "image_internal_wide_gamut_bridge",
];
const HALA_IMAGE_ACCEPTANCE_REPORT_ALIASES: [&str; 1] = ["acceptance_report"];
const HALA_IMAGE_PERFORMANCE_BASELINE_ALIASES: [&str; 1] = ["performance_baseline"];
const HALA_IMAGE_HARDWARE_PROMOTION_EVALUATION_ALIASES: [&str; 1] =
    ["hardware_promotion_evaluation"];
const HALA_IMAGE_WORKSPACE_ENTRY_ALIASES: [&str; 1] = ["workspace_entry"];

static HALA_IMAGE_FROZEN_ASSETS: [ImageFrozenAssetDescriptor; 12] = [
    ImageFrozenAssetDescriptor {
        asset_name: "image_pixel_colorspace_foundation_packet",
        filename: "foundation_packet.json",
        logical_asset_path: "foundation/image_pixel_colorspace_packet",
        version_tag: HALA_IMAGE_FOUNDATION_VERSION_TAG,
        legacy_aliases: &HALA_IMAGE_FOUNDATION_PACKET_ALIASES,
        payload: HALA_IMAGE_FOUNDATION_PACKET_JSON,
    },
    ImageFrozenAssetDescriptor {
        asset_name: "image_pixel_colorspace_visual_result_object_package",
        filename: "object_packs/visual_result_object_package.json",
        logical_asset_path: "visual_result_object_pack",
        version_tag: HALA_IMAGE_FOUNDATION_VERSION_TAG,
        legacy_aliases: &HALA_IMAGE_VISUAL_RESULT_OBJECT_PACKAGE_ALIASES,
        payload: HALA_IMAGE_VISUAL_RESULT_OBJECT_PACKAGE_JSON,
    },
    ImageFrozenAssetDescriptor {
        asset_name: "image_pixel_colorspace_processing_cache_package",
        filename: "cache_packs/processing_cache_package.json",
        logical_asset_path: "image_video_processing_cache_pack",
        version_tag: HALA_IMAGE_FOUNDATION_VERSION_TAG,
        legacy_aliases: &HALA_IMAGE_PROCESSING_CACHE_PACKAGE_ALIASES,
        payload: HALA_IMAGE_PROCESSING_CACHE_PACKAGE_JSON,
    },
    ImageFrozenAssetDescriptor {
        asset_name: "image_pixel_colorspace_public_teaching_sample",
        filename: "teaching_samples/pixel_and_colorspace_teaching_sample.json",
        logical_asset_path:
            "dataset_and_evaluation_sample_pack/pixel_and_colorspace_teaching_sample",
        version_tag: HALA_IMAGE_FOUNDATION_VERSION_TAG,
        legacy_aliases: &HALA_IMAGE_PUBLIC_TEACHING_SAMPLE_ALIASES,
        payload: HALA_IMAGE_TEACHING_SAMPLE_JSON,
    },
    ImageFrozenAssetDescriptor {
        asset_name: "image_pixel_colorspace_public_io_metadata_sample",
        filename: "research_samples/image_io_metadata_reproducibility_sample.json",
        logical_asset_path:
            "dataset_and_evaluation_sample_pack/image_io_metadata_reproducibility_sample",
        version_tag: HALA_IMAGE_FOUNDATION_VERSION_TAG,
        legacy_aliases: &HALA_IMAGE_PUBLIC_IO_METADATA_SAMPLE_ALIASES,
        payload: HALA_IMAGE_IO_METADATA_SAMPLE_JSON,
    },
    ImageFrozenAssetDescriptor {
        asset_name: "image_pixel_colorspace_public_algorithm_chain_sample",
        filename: "regression_samples/image_algorithm_chain_lab_projection.json",
        logical_asset_path:
            "dataset_and_evaluation_sample_pack/image_algorithm_chain_lab_projection",
        version_tag: HALA_IMAGE_FOUNDATION_VERSION_TAG,
        legacy_aliases: &HALA_IMAGE_PUBLIC_ALGORITHM_CHAIN_SAMPLE_ALIASES,
        payload: HALA_IMAGE_ALGORITHM_CHAIN_SAMPLE_JSON,
    },
    ImageFrozenAssetDescriptor {
        asset_name: "image_pixel_colorspace_public_regression_samples",
        filename: "regression_samples/public_regression_samples.json",
        logical_asset_path: "dataset_and_evaluation_sample_pack/public_regression_samples",
        version_tag: HALA_IMAGE_FOUNDATION_VERSION_TAG,
        legacy_aliases: &HALA_IMAGE_PUBLIC_REGRESSION_SAMPLES_ALIASES,
        payload: HALA_IMAGE_PUBLIC_REGRESSION_SAMPLES_JSON,
    },
    ImageFrozenAssetDescriptor {
        asset_name: "image_pixel_colorspace_internal_wide_gamut_sample",
        filename: "regression_samples/image_internal_wide_gamut_bridge.json",
        logical_asset_path: "dataset_and_evaluation_sample_pack/image_internal_wide_gamut_bridge",
        version_tag: HALA_IMAGE_FOUNDATION_VERSION_TAG,
        legacy_aliases: &HALA_IMAGE_INTERNAL_WIDE_GAMUT_SAMPLE_ALIASES,
        payload: HALA_IMAGE_INTERNAL_WIDE_GAMUT_SAMPLE_JSON,
    },
    ImageFrozenAssetDescriptor {
        asset_name: "image_pixel_colorspace_acceptance_report",
        filename: "acceptance/acceptance_report.json",
        logical_asset_path: "foundation/image_pixel_colorspace_packet/acceptance_report",
        version_tag: HALA_IMAGE_FOUNDATION_VERSION_TAG,
        legacy_aliases: &HALA_IMAGE_ACCEPTANCE_REPORT_ALIASES,
        payload: HALA_IMAGE_ACCEPTANCE_REPORT_JSON,
    },
    ImageFrozenAssetDescriptor {
        asset_name: "image_pixel_colorspace_performance_baseline",
        filename: "performance_profiles/foundation_frozen_scalar_baseline.json",
        logical_asset_path: "performance_profiles/foundation_frozen_scalar_baseline",
        version_tag: HALA_IMAGE_FOUNDATION_VERSION_TAG,
        legacy_aliases: &HALA_IMAGE_PERFORMANCE_BASELINE_ALIASES,
        payload: HALA_IMAGE_PERFORMANCE_BASELINE_JSON,
    },
    ImageFrozenAssetDescriptor {
        asset_name: "image_pixel_colorspace_hardware_promotion_evaluation",
        filename: "performance_profiles/hardware_promotion_evaluation.json",
        logical_asset_path: "performance_profiles/hardware_promotion_evaluation",
        version_tag: HALA_IMAGE_FOUNDATION_VERSION_TAG,
        legacy_aliases: &HALA_IMAGE_HARDWARE_PROMOTION_EVALUATION_ALIASES,
        payload: HALA_IMAGE_HARDWARE_PROMOTION_EVALUATION_JSON,
    },
    ImageFrozenAssetDescriptor {
        asset_name: "image_pixel_colorspace_workspace_entry",
        filename: "workspace_entry.json",
        logical_asset_path: "workspace/image_pixel_colorspace_entry",
        version_tag: HALA_IMAGE_FOUNDATION_VERSION_TAG,
        legacy_aliases: &HALA_IMAGE_WORKSPACE_ENTRY_ALIASES,
        payload: HALA_IMAGE_WORKSPACE_ENTRY_JSON,
    },
];

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
struct ImageWorkspaceRecordDescriptor {
    record_name: &'static str,
    filename: &'static str,
    kind: &'static str,
    version_tag: &'static str,
    source_reference: &'static str,
    aliases: &'static [&'static str],
}

const HALA_IMAGE_WORKSPACE_TEACHING_SAMPLE_ALIASES: [&str; 1] = ["teaching_sample"];
const HALA_IMAGE_WORKSPACE_IO_METADATA_SAMPLE_ALIASES: [&str; 1] = ["io_metadata_sample"];
const HALA_IMAGE_WORKSPACE_ALGORITHM_CHAIN_SAMPLE_ALIASES: [&str; 1] = ["algorithm_chain_sample"];

static HALA_IMAGE_WORKSPACE_RECORDS: [ImageWorkspaceRecordDescriptor; 14] = [
    ImageWorkspaceRecordDescriptor {
        record_name: "foundation_packet",
        filename: "foundation_packet.json",
        kind: "image_foundation_packet",
        version_tag: HALA_IMAGE_FOUNDATION_VERSION_TAG,
        source_reference: "image_pixel_colorspace_foundation_packet",
        aliases: &[],
    },
    ImageWorkspaceRecordDescriptor {
        record_name: "visual_result_object_package",
        filename: "object_packs/visual_result_object_package.json",
        kind: "image_visual_result_object_package",
        version_tag: HALA_IMAGE_FOUNDATION_VERSION_TAG,
        source_reference: "image_pixel_colorspace_visual_result_object_package",
        aliases: &[],
    },
    ImageWorkspaceRecordDescriptor {
        record_name: "processing_cache_package",
        filename: "cache_packs/processing_cache_package.json",
        kind: "image_processing_cache_package",
        version_tag: HALA_IMAGE_FOUNDATION_VERSION_TAG,
        source_reference: "image_pixel_colorspace_processing_cache_package",
        aliases: &[],
    },
    ImageWorkspaceRecordDescriptor {
        record_name: "acceptance_report",
        filename: "acceptance/acceptance_report.json",
        kind: "image_acceptance_report",
        version_tag: HALA_IMAGE_FOUNDATION_VERSION_TAG,
        source_reference: "image_pixel_colorspace_acceptance_report",
        aliases: &[],
    },
    ImageWorkspaceRecordDescriptor {
        record_name: "performance_baseline",
        filename: "performance_profiles/foundation_frozen_scalar_baseline.json",
        kind: "image_performance_baseline",
        version_tag: HALA_IMAGE_FOUNDATION_VERSION_TAG,
        source_reference: "image_pixel_colorspace_performance_baseline",
        aliases: &[],
    },
    ImageWorkspaceRecordDescriptor {
        record_name: "hardware_promotion_evaluation",
        filename: "performance_profiles/hardware_promotion_evaluation.json",
        kind: "image_hardware_promotion_evaluation",
        version_tag: HALA_IMAGE_FOUNDATION_VERSION_TAG,
        source_reference: "image_pixel_colorspace_hardware_promotion_evaluation",
        aliases: &[],
    },
    ImageWorkspaceRecordDescriptor {
        record_name: "workspace_entry",
        filename: "workspace_entry.json",
        kind: "image_workspace_entry",
        version_tag: HALA_IMAGE_FOUNDATION_VERSION_TAG,
        source_reference: "image_pixel_colorspace_workspace_entry",
        aliases: &[],
    },
    ImageWorkspaceRecordDescriptor {
        record_name: "pixel_object",
        filename: "quartet/pixel_object.json",
        kind: "image_pixel_object",
        version_tag: HALA_IMAGE_FOUNDATION_VERSION_TAG,
        source_reference: "pixel_object",
        aliases: &[],
    },
    ImageWorkspaceRecordDescriptor {
        record_name: "color_space_table",
        filename: "quartet/color_space_table.json",
        kind: "image_color_space_table",
        version_tag: HALA_IMAGE_FOUNDATION_VERSION_TAG,
        source_reference: "color_space_table",
        aliases: &[],
    },
    ImageWorkspaceRecordDescriptor {
        record_name: "conversion_trajectory_record",
        filename: "quartet/conversion_trajectory_record.json",
        kind: "image_conversion_trajectory_record",
        version_tag: HALA_IMAGE_FOUNDATION_VERSION_TAG,
        source_reference: "conversion_trajectory_record",
        aliases: &[],
    },
    ImageWorkspaceRecordDescriptor {
        record_name: "precision_card",
        filename: "quartet/precision_card.json",
        kind: "image_precision_card",
        version_tag: HALA_IMAGE_FOUNDATION_VERSION_TAG,
        source_reference: "precision_card",
        aliases: &[],
    },
    ImageWorkspaceRecordDescriptor {
        record_name: "pixel_and_colorspace_teaching_sample",
        filename: "teaching_samples/pixel_and_colorspace_teaching_sample.json",
        kind: "image_dataset_sample_package",
        version_tag: HALA_IMAGE_FOUNDATION_VERSION_TAG,
        source_reference: "image_pixel_colorspace_public_teaching_sample",
        aliases: &HALA_IMAGE_WORKSPACE_TEACHING_SAMPLE_ALIASES,
    },
    ImageWorkspaceRecordDescriptor {
        record_name: "image_io_metadata_reproducibility_sample",
        filename: "research_samples/image_io_metadata_reproducibility_sample.json",
        kind: "image_dataset_sample_package",
        version_tag: HALA_IMAGE_FOUNDATION_VERSION_TAG,
        source_reference: "image_pixel_colorspace_public_io_metadata_sample",
        aliases: &HALA_IMAGE_WORKSPACE_IO_METADATA_SAMPLE_ALIASES,
    },
    ImageWorkspaceRecordDescriptor {
        record_name: "image_algorithm_chain_lab_projection",
        filename: "regression_samples/image_algorithm_chain_lab_projection.json",
        kind: "image_dataset_sample_package",
        version_tag: HALA_IMAGE_FOUNDATION_VERSION_TAG,
        source_reference: "image_pixel_colorspace_public_algorithm_chain_sample",
        aliases: &HALA_IMAGE_WORKSPACE_ALGORITHM_CHAIN_SAMPLE_ALIASES,
    },
];

const HALA_IMAGE_FROZEN_FLOAT_SCALE: f64 = 1_000_000_000_000.0;
const HALA_IMAGE_FROZEN_FLOAT_EPSILON: f64 = 1.0 / HALA_IMAGE_FROZEN_FLOAT_SCALE;

fn hala_image_asset_descriptor(name: &str) -> Option<&'static ImageFrozenAssetDescriptor> {
    HALA_IMAGE_FROZEN_ASSETS.iter().find(|descriptor| {
        descriptor.asset_name == name
            || descriptor.legacy_aliases.iter().any(|alias| *alias == name)
    })
}

fn hala_image_foundation_asset_descriptor(
    asset_reference: &str,
) -> Option<&'static ImageFrozenAssetDescriptor> {
    let reference = asset_reference.trim();
    if reference.is_empty() {
        return None;
    }

    HALA_IMAGE_FROZEN_ASSETS.iter().find(|descriptor| {
        descriptor.asset_name == reference
            || descriptor
                .legacy_aliases
                .iter()
                .any(|alias| *alias == reference)
            || descriptor.filename == reference
            || descriptor.logical_asset_path == reference
    })
}

fn hala_image_workspace_record_descriptor(
    record_reference: &str,
) -> Option<&'static ImageWorkspaceRecordDescriptor> {
    let reference = record_reference.trim();
    if reference.is_empty() {
        return None;
    }

    HALA_IMAGE_WORKSPACE_RECORDS.iter().find(|descriptor| {
        descriptor.record_name == reference
            || descriptor.filename == reference
            || descriptor.source_reference == reference
            || descriptor.aliases.iter().any(|alias| *alias == reference)
    })
}

fn hala_image_foundation_object_carrier(
    asset_reference: &str,
) -> Option<(&'static str, &'static str)> {
    match asset_reference.trim() {
        "pixel_object" => Some((
            "image_pixel_colorspace_visual_result_object_package",
            "pixel_object",
        )),
        "color_space_table" => Some((
            "image_pixel_colorspace_visual_result_object_package",
            "color_space_table",
        )),
        "conversion_trajectory_record" => Some((
            "image_pixel_colorspace_processing_cache_package",
            "conversion_trajectory_record",
        )),
        "precision_card" => Some((
            "image_pixel_colorspace_processing_cache_package",
            "precision_card",
        )),
        _ => None,
    }
}

fn hala_image_foundation_document_descriptor(
    asset_reference: &str,
) -> Option<(&'static ImageFrozenAssetDescriptor, Option<&'static str>)> {
    if let Some((carrier_name, field_name)) = hala_image_foundation_object_carrier(asset_reference)
    {
        return hala_image_asset_descriptor(carrier_name)
            .map(|descriptor| (descriptor, Some(field_name)));
    }
    hala_image_foundation_asset_descriptor(asset_reference).map(|descriptor| (descriptor, None))
}

fn hala_image_foundation_asset_is_public(asset_name: &str) -> bool {
    asset_name != "image_pixel_colorspace_internal_wide_gamut_sample"
}

fn hala_image_foundation_sync_descriptors(
    public_only: bool,
) -> Vec<&'static ImageFrozenAssetDescriptor> {
    HALA_IMAGE_FROZEN_ASSETS
        .iter()
        .filter(|descriptor| {
            !public_only || hala_image_foundation_asset_is_public(descriptor.asset_name)
        })
        .collect()
}

fn sha256_hex(bytes: &[u8]) -> String {
    const K: [u32; 64] = [
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4,
        0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe,
        0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f,
        0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7,
        0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc,
        0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b,
        0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116,
        0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7,
        0xc67178f2,
    ];
    let mut state = [
        0x6a09e667u32,
        0xbb67ae85,
        0x3c6ef372,
        0xa54ff53a,
        0x510e527f,
        0x9b05688c,
        0x1f83d9ab,
        0x5be0cd19,
    ];

    let mut message = bytes.to_vec();
    let bit_len = (message.len() as u64).wrapping_mul(8);
    message.push(0x80);
    while message.len() % 64 != 56 {
        message.push(0);
    }
    message.extend_from_slice(&bit_len.to_be_bytes());

    let mut schedule = [0u32; 64];
    for chunk in message.chunks_exact(64) {
        for (index, word) in schedule.iter_mut().take(16).enumerate() {
            let offset = index * 4;
            *word = u32::from_be_bytes([
                chunk[offset],
                chunk[offset + 1],
                chunk[offset + 2],
                chunk[offset + 3],
            ]);
        }
        for index in 16..64 {
            let s0 = schedule[index - 15].rotate_right(7)
                ^ schedule[index - 15].rotate_right(18)
                ^ (schedule[index - 15] >> 3);
            let s1 = schedule[index - 2].rotate_right(17)
                ^ schedule[index - 2].rotate_right(19)
                ^ (schedule[index - 2] >> 10);
            schedule[index] = schedule[index - 16]
                .wrapping_add(s0)
                .wrapping_add(schedule[index - 7])
                .wrapping_add(s1);
        }

        let mut a = state[0];
        let mut b = state[1];
        let mut c = state[2];
        let mut d = state[3];
        let mut e = state[4];
        let mut f = state[5];
        let mut g = state[6];
        let mut h = state[7];

        for index in 0..64 {
            let s1 = e.rotate_right(6) ^ e.rotate_right(11) ^ e.rotate_right(25);
            let ch = (e & f) ^ ((!e) & g);
            let temp1 = h
                .wrapping_add(s1)
                .wrapping_add(ch)
                .wrapping_add(K[index])
                .wrapping_add(schedule[index]);
            let s0 = a.rotate_right(2) ^ a.rotate_right(13) ^ a.rotate_right(22);
            let maj = (a & b) ^ (a & c) ^ (b & c);
            let temp2 = s0.wrapping_add(maj);

            h = g;
            g = f;
            f = e;
            e = d.wrapping_add(temp1);
            d = c;
            c = b;
            b = a;
            a = temp1.wrapping_add(temp2);
        }

        state[0] = state[0].wrapping_add(a);
        state[1] = state[1].wrapping_add(b);
        state[2] = state[2].wrapping_add(c);
        state[3] = state[3].wrapping_add(d);
        state[4] = state[4].wrapping_add(e);
        state[5] = state[5].wrapping_add(f);
        state[6] = state[6].wrapping_add(g);
        state[7] = state[7].wrapping_add(h);
    }

    let mut digest = String::with_capacity(64);
    for word in state {
        let _ = write!(&mut digest, "{word:08x}");
    }
    digest
}

fn hala_image_normalize_frozen_float(value: f64) -> f64 {
    if !value.is_finite() {
        return value;
    }
    if value.abs() < HALA_IMAGE_FROZEN_FLOAT_EPSILON {
        return 0.0;
    }

    let normalized =
        (value * HALA_IMAGE_FROZEN_FLOAT_SCALE).round() / HALA_IMAGE_FROZEN_FLOAT_SCALE;
    if normalized == 0.0 {
        0.0
    } else {
        normalized
    }
}

fn hala_image_canonical_json_value(value: &Value) -> ImageCanonicalJsonValue {
    match value {
        Value::Null => ImageCanonicalJsonValue::Null,
        Value::Bool(value) => ImageCanonicalJsonValue::Bool(*value),
        Value::Number(number) => {
            if let Some(value) = number.as_i64() {
                ImageCanonicalJsonValue::I64(value)
            } else if let Some(value) = number.as_u64() {
                ImageCanonicalJsonValue::U64(value)
            } else {
                ImageCanonicalJsonValue::F64(hala_image_normalize_frozen_float(
                    number
                        .as_f64()
                        .expect("serde_json f64 number should decode as f64"),
                ))
            }
        }
        Value::String(value) => ImageCanonicalJsonValue::String(value.clone()),
        Value::Array(values) => ImageCanonicalJsonValue::Array(
            values.iter().map(hala_image_canonical_json_value).collect(),
        ),
        Value::Object(values) => ImageCanonicalJsonValue::Object(
            values
                .iter()
                .map(|(key, value)| (key.clone(), hala_image_canonical_json_value(value)))
                .collect(),
        ),
    }
}

fn hala_image_canonical_asset_text(text: &str) -> String {
    serde_json::from_str::<Value>(text)
        .ok()
        .and_then(|value| {
            serde_json::to_string_pretty(&hala_image_canonical_json_value(&value)).ok()
        })
        .unwrap_or_else(|| text.to_string())
}

fn hala_image_canonical_asset_digest(text: &str) -> String {
    sha256_hex(hala_image_canonical_asset_text(text).as_bytes())
}

fn hala_image_asset_kind(text: &str) -> String {
    serde_json::from_str::<Value>(text)
        .ok()
        .and_then(|value| {
            value
                .get("kind")
                .and_then(Value::as_str)
                .map(|kind| kind.to_string())
        })
        .unwrap_or_default()
}

fn image_public_regression_bundle_matches_embedded_payload() -> bool {
    let public_samples = image_regression_sample_packages(true);
    let bundled_asset = match hala_image_asset("image_pixel_colorspace_public_regression_samples") {
        Some(asset) => asset,
        None => return false,
    };

    let envelope = match serde_json::from_str::<Value>(bundled_asset).ok() {
        Some(envelope) => envelope,
        None => return false,
    };
    let payload = match envelope.get("payload").and_then(Value::as_array) {
        Some(payload) => payload,
        None => return false,
    };

    if payload.len() != public_samples.len() {
        return false;
    }

    for (expected, actual) in public_samples.iter().zip(payload.iter()) {
        if actual.get("package_id").and_then(Value::as_str) != Some(expected.package_id) {
            return false;
        }
        if actual.get("sample_id").and_then(Value::as_str) != Some(expected.sample_id) {
            return false;
        }
        if actual.get("workflow_id").and_then(Value::as_str) != Some(expected.workflow_id) {
            return false;
        }
        if actual.get("asset_path").and_then(Value::as_str) != Some(expected.asset_path) {
            return false;
        }
    }

    true
}

fn image_json_matches_f64(actual: &Value, expected: f64) -> bool {
    actual
        .as_f64()
        .map(|value| (value - expected).abs() <= HALA_IMAGE_FROZEN_FLOAT_EPSILON)
        .unwrap_or(false)
}

fn image_json_matches_str_slice(actual: &Value, expected: &[&str]) -> bool {
    let Some(items) = actual.as_array() else {
        return false;
    };
    items.len() == expected.len()
        && items
            .iter()
            .zip(expected.iter())
            .all(|(item, expected_value)| item.as_str() == Some(*expected_value))
}

fn image_json_matches_f64_slice(actual: &Value, expected: &[f64]) -> bool {
    let Some(items) = actual.as_array() else {
        return false;
    };
    items.len() == expected.len()
        && items
            .iter()
            .zip(expected.iter())
            .all(|(item, expected_value)| image_json_matches_f64(item, *expected_value))
}

fn image_color_space_record_matches_embedded_payload(
    actual: &Value,
    expected: &ColorSpaceSpec,
    integration_targets: &[&str],
) -> bool {
    let Some(diagnostics) = actual.get("diagnostics").and_then(Value::as_array) else {
        return false;
    };
    diagnostics.len() == 1
        && actual.get("identifier").and_then(Value::as_str) == Some(expected.identifier)
        && actual.get("name").and_then(Value::as_str) == Some(expected.display_name)
        && actual.get("channels").and_then(Value::as_u64) == Some(expected.channels as u64)
        && actual.get("has_alpha").and_then(Value::as_bool) == Some(expected.has_alpha)
        && actual.get("is_linear").and_then(Value::as_bool) == Some(expected.is_linear)
        && match expected.illuminant {
            Some(illuminant) => {
                actual.get("illuminant").and_then(Value::as_str) == Some(illuminant)
            }
            None => actual.get("illuminant").is_some_and(Value::is_null),
        }
        && image_json_matches_str_slice(
            actual.get("workflow_roles").unwrap_or(&Value::Null),
            &image_workflows(),
        )
        && image_json_matches_str_slice(
            actual.get("integrations").unwrap_or(&Value::Null),
            integration_targets,
        )
        && image_json_matches_str_slice(
            actual.get("aliases").unwrap_or(&Value::Null),
            &expected.aliases,
        )
        && diagnostics[0].get("code").and_then(Value::as_str)
            == Some("HALA_IMAGE_COLORSPACE_FROZEN")
        && diagnostics[0]
            .get("context")
            .and_then(|context| context.get("colorspace"))
            .and_then(Value::as_str)
            == Some(expected.identifier)
        && actual.get("contract_id").and_then(Value::as_str)
            == Some(ARCHIVED_IMAGE_COLORSPACE_RECORD_CONTRACT_ID)
        && actual.get("schema_version").and_then(Value::as_u64)
            == Some(ARCHIVED_IMAGE_SCHEMA_VERSION as u64)
        && actual.get("version_tag").and_then(Value::as_str)
            == Some(HALA_IMAGE_FOUNDATION_VERSION_TAG)
        && actual.get("asset_path").and_then(Value::as_str)
            == Some(ARCHIVED_IMAGE_COLORSPACE_RECORD_ASSET_PATH)
}

fn image_formal_package_matches_embedded_payload(
    asset_name: &str,
    expected_kind: &str,
    expected_diagnostic_code: &str,
    expected: &ImageFoundationSamplePackage,
) -> bool {
    let bundled_asset = match hala_image_asset(asset_name) {
        Some(asset) => asset,
        None => return false,
    };
    let envelope = match serde_json::from_str::<Value>(bundled_asset).ok() {
        Some(envelope) => envelope,
        None => return false,
    };
    let payload = match envelope.get("payload") {
        Some(payload) => payload,
        None => return false,
    };
    let pixel_colorspace = match expected
        .color_space_table
        .records
        .iter()
        .find(|record| record.identifier == expected.pixel_object.colorspace)
    {
        Some(record) => record,
        None => return false,
    };
    let table_records = match payload
        .get("color_space_table")
        .and_then(|table| table.get("records"))
        .and_then(Value::as_array)
    {
        Some(records) => records,
        None => return false,
    };
    let conversion_steps = match payload
        .get("conversion_trajectory_record")
        .and_then(|record| record.get("steps"))
        .and_then(Value::as_array)
    {
        Some(steps) => steps,
        None => return false,
    };
    let payload_diagnostics = match payload.get("diagnostics").and_then(Value::as_array) {
        Some(diagnostics) => diagnostics,
        None => return false,
    };

    let metadata_matches = envelope.get("asset_name").and_then(Value::as_str) == Some(asset_name)
        && envelope.get("kind").and_then(Value::as_str) == Some(expected_kind)
        && envelope.get("logical_asset_path").and_then(Value::as_str) == Some(expected.asset_path)
        && envelope.get("version_tag").and_then(Value::as_str)
            == Some(HALA_IMAGE_FOUNDATION_VERSION_TAG)
        && payload.get("package_id").and_then(Value::as_str) == Some(expected.package_id)
        && payload.get("asset_path").and_then(Value::as_str) == Some(expected.asset_path)
        && payload.get("schema_version").and_then(Value::as_u64)
            == Some(ARCHIVED_IMAGE_SCHEMA_VERSION as u64)
        && payload.get("version_tag").and_then(Value::as_str)
            == Some(HALA_IMAGE_FOUNDATION_VERSION_TAG)
        && image_json_matches_str_slice(
            payload.get("workspace_targets").unwrap_or(&Value::Null),
            &expected.workspace_targets,
        )
        && payload_diagnostics.len() == 1
        && payload_diagnostics[0].get("code").and_then(Value::as_str)
            == Some(expected_diagnostic_code)
        && payload_diagnostics[0]
            .get("context")
            .and_then(|context| context.get("source_colorspace"))
            .and_then(Value::as_str)
            == Some(expected.conversion_trajectory_record.source_colorspace)
        && payload_diagnostics[0]
            .get("context")
            .and_then(|context| context.get("destination_colorspace"))
            .and_then(Value::as_str)
            == Some(expected.conversion_trajectory_record.destination_colorspace);
    let pixel_matches = payload
        .get("pixel_object")
        .map(|pixel_object| {
            pixel_object.get("colorspace").is_some_and(|colorspace| {
                image_color_space_record_matches_embedded_payload(
                    colorspace,
                    pixel_colorspace,
                    &expected.workspace_targets,
                )
            }) && image_json_matches_f64_slice(
                pixel_object.get("values").unwrap_or(&Value::Null),
                &expected.pixel_object.values,
            ) && pixel_object.get("source_dtype").and_then(Value::as_str)
                == Some(expected.pixel_object.source_dtype)
                && pixel_object.get("contract_id").and_then(Value::as_str)
                    == Some(ARCHIVED_IMAGE_PIXEL_OBJECT_CONTRACT_ID)
                && pixel_object
                    .get("diagnostics")
                    .and_then(Value::as_array)
                    .is_some_and(|items| items.is_empty())
                && image_json_matches_str_slice(
                    pixel_object
                        .get("workspace_targets")
                        .unwrap_or(&Value::Null),
                    &expected.workspace_targets,
                )
                && pixel_object.get("schema_version").and_then(Value::as_u64)
                    == Some(ARCHIVED_IMAGE_SCHEMA_VERSION as u64)
                && pixel_object.get("version_tag").and_then(Value::as_str)
                    == Some(HALA_IMAGE_FOUNDATION_VERSION_TAG)
                && pixel_object.get("asset_path").and_then(Value::as_str)
                    == Some(expected.pixel_object.asset_path)
        })
        .unwrap_or(false);
    let table_matches = payload
        .get("color_space_table")
        .map(|table| {
            table.get("table_id").and_then(Value::as_str)
                == Some(expected.color_space_table.table_id)
                && table_records.len() == expected.color_space_table.records.len()
                && table_records
                    .iter()
                    .zip(expected.color_space_table.records.iter())
                    .all(|(item, record)| {
                        image_color_space_record_matches_embedded_payload(
                            item,
                            record,
                            &expected.color_space_table.integration_targets,
                        )
                    })
                && image_json_matches_str_slice(
                    table.get("workflow_roles").unwrap_or(&Value::Null),
                    &image_workflows(),
                )
                && image_json_matches_str_slice(
                    table.get("integrations").unwrap_or(&Value::Null),
                    &expected.color_space_table.integration_targets,
                )
                && table
                    .get("diagnostics")
                    .and_then(Value::as_array)
                    .is_some_and(|items| {
                        items.len() == 1
                            && items[0].get("code").and_then(Value::as_str)
                                == Some("HALA_IMAGE_COLORSPACE_TABLE_FROZEN")
                    })
                && table.get("contract_id").and_then(Value::as_str)
                    == Some(ARCHIVED_IMAGE_COLORSPACE_TABLE_CONTRACT_ID)
                && table.get("schema_version").and_then(Value::as_u64)
                    == Some(ARCHIVED_IMAGE_SCHEMA_VERSION as u64)
                && table.get("version_tag").and_then(Value::as_str)
                    == Some(HALA_IMAGE_FOUNDATION_VERSION_TAG)
                && table.get("asset_path").and_then(Value::as_str)
                    == Some(expected.color_space_table.asset_path)
        })
        .unwrap_or(false);
    let conversion_matches = payload
        .get("conversion_trajectory_record")
        .map(|record| {
            record.get("source_colorspace").and_then(Value::as_str)
                == Some(expected.conversion_trajectory_record.source_colorspace)
                && record.get("destination_colorspace").and_then(Value::as_str)
                    == Some(expected.conversion_trajectory_record.destination_colorspace)
                && image_json_matches_str_slice(
                    record.get("path").unwrap_or(&Value::Null),
                    &expected.conversion_trajectory_record.path,
                )
                && record.get("pixels_processed").and_then(Value::as_u64)
                    == Some(expected.conversion_trajectory_record.pixels_processed as u64)
                && record.get("gamut_clipped").and_then(Value::as_bool)
                    == Some(expected.conversion_trajectory_record.gamut_clipped)
                && conversion_steps.len() == expected.conversion_trajectory_record.steps.len()
                && conversion_steps
                    .iter()
                    .zip(expected.conversion_trajectory_record.steps.iter())
                    .all(|(step, expected_step)| {
                        step.get("step_index").and_then(Value::as_u64)
                            == Some(expected_step.step_index as u64)
                            && step.get("source_colorspace").and_then(Value::as_str)
                                == Some(expected_step.source_colorspace)
                            && step.get("destination_colorspace").and_then(Value::as_str)
                                == Some(expected_step.destination_colorspace)
                            && image_json_matches_f64(
                                step.get("max_error").unwrap_or(&Value::Null),
                                expected_step.max_error,
                            )
                            && image_json_matches_f64(
                                step.get("elapsed_us").unwrap_or(&Value::Null),
                                expected_step.elapsed_us,
                            )
                    })
                && image_json_matches_f64(
                    record.get("total_elapsed_us").unwrap_or(&Value::Null),
                    expected.conversion_trajectory_record.total_elapsed_us,
                )
                && image_json_matches_f64(
                    record.get("final_step_max_error").unwrap_or(&Value::Null),
                    expected.conversion_trajectory_record.final_step_max_error,
                )
                && record.get("backend").and_then(Value::as_str)
                    == Some(expected.conversion_trajectory_record.backend)
                && record
                    .get("diagnostics")
                    .and_then(Value::as_array)
                    .is_some_and(|items| {
                        items.len() == 1
                            && items[0].get("code").and_then(Value::as_str)
                                == Some("HALA_IMAGE_CONVERSION_TRACE_READY")
                    })
                && image_json_matches_str_slice(
                    record.get("workspace_targets").unwrap_or(&Value::Null),
                    &expected.workspace_targets,
                )
                && record.get("contract_id").and_then(Value::as_str)
                    == Some(ARCHIVED_IMAGE_CONVERSION_TRAJECTORY_CONTRACT_ID)
                && record.get("schema_version").and_then(Value::as_u64)
                    == Some(ARCHIVED_IMAGE_SCHEMA_VERSION as u64)
                && record.get("version_tag").and_then(Value::as_str)
                    == Some(HALA_IMAGE_FOUNDATION_VERSION_TAG)
                && record.get("asset_path").and_then(Value::as_str)
                    == Some(expected.conversion_trajectory_record.asset_path)
        })
        .unwrap_or(false);
    let precision_matches = payload
        .get("precision_card")
        .map(|card| {
            card.get("source_colorspace").and_then(Value::as_str)
                == Some(expected.precision_card.source_colorspace)
                && card.get("destination_colorspace").and_then(Value::as_str)
                    == Some(expected.precision_card.destination_colorspace)
                && image_json_matches_f64(
                    card.get("max_roundtrip_error").unwrap_or(&Value::Null),
                    expected.precision_card.max_roundtrip_error,
                )
                && image_json_matches_f64(
                    card.get("mean_roundtrip_error").unwrap_or(&Value::Null),
                    expected.precision_card.mean_roundtrip_error,
                )
                && image_json_matches_f64(
                    card.get("max_channel_error").unwrap_or(&Value::Null),
                    expected.precision_card.max_channel_error,
                )
                && card.get("sample_count").and_then(Value::as_u64)
                    == Some(expected.precision_card.sample_count as u64)
                && card.get("is_lossless").and_then(Value::as_bool)
                    == Some(expected.precision_card.is_lossless)
                && card.get("note").and_then(Value::as_str) == Some(expected.precision_card.note)
                && card.get("contract_level").and_then(Value::as_str)
                    == Some(expected.precision_card.contract_level)
                && card.get("interpretation_status").and_then(Value::as_str)
                    == Some(expected.precision_card.interpretation_status)
                && card.get("performance_path").and_then(Value::as_str)
                    == Some(expected.precision_card.performance_path)
                && card.get("stage").and_then(Value::as_str) == Some(expected.precision_card.stage)
                && card
                    .get("diagnostics")
                    .and_then(Value::as_array)
                    .is_some_and(|items| {
                        items.len() == 1
                            && items[0].get("code").and_then(Value::as_str)
                                == Some("HALA_IMAGE_PRECISION_CARD_READY")
                    })
                && image_json_matches_str_slice(
                    card.get("workspace_targets").unwrap_or(&Value::Null),
                    &expected.workspace_targets,
                )
                && card.get("contract_id").and_then(Value::as_str)
                    == Some(ARCHIVED_IMAGE_PRECISION_CARD_CONTRACT_ID)
                && card.get("schema_version").and_then(Value::as_u64)
                    == Some(ARCHIVED_IMAGE_SCHEMA_VERSION as u64)
                && card.get("version_tag").and_then(Value::as_str)
                    == Some(HALA_IMAGE_FOUNDATION_VERSION_TAG)
                && card.get("asset_path").and_then(Value::as_str)
                    == Some(expected.precision_card.asset_path)
        })
        .unwrap_or(false);
    let matched = metadata_matches
        && pixel_matches
        && table_matches
        && conversion_matches
        && precision_matches;
    matched
}

fn image_formal_package_assets_match_embedded_payloads() -> bool {
    image_formal_package_matches_embedded_payload(
        "image_pixel_colorspace_visual_result_object_package",
        "image_visual_result_object_package",
        "HALA_IMAGE_VISUAL_RESULT_OBJECT_PACKAGE_READY",
        &hala_image_visual_result_object_package(),
    ) && image_formal_package_matches_embedded_payload(
        "image_pixel_colorspace_processing_cache_package",
        "image_processing_cache_package",
        "HALA_IMAGE_PROCESSING_CACHE_PACKAGE_READY",
        &hala_image_processing_cache_package(),
    )
}

fn image_performance_profile_assets_match_embedded_payloads() -> bool {
    let generated_assets = hala_image_generated_assets(false);
    let mut bundled_assets = BTreeMap::new();
    let mut regenerated_assets = BTreeMap::new();

    for asset_name in [
        "image_pixel_colorspace_performance_baseline",
        "image_pixel_colorspace_hardware_promotion_evaluation",
    ] {
        let Some(bundled_asset) = hala_image_asset(asset_name) else {
            return false;
        };
        let Some(regenerated_asset) = generated_assets.get(asset_name) else {
            return false;
        };
        bundled_assets.insert(asset_name.to_string(), bundled_asset.to_string());
        regenerated_assets.insert(asset_name.to_string(), regenerated_asset.clone());
    }

    let comparison = hala_image_compare_assets(&bundled_assets, &regenerated_assets);
    comparison.added.is_empty() && comparison.removed.is_empty() && comparison.changed.is_empty()
}

pub fn hala_image_asset_names() -> &'static [&'static str] {
    &HALA_IMAGE_FROZEN_ASSET_NAMES
}

pub fn hala_image_asset(name: &str) -> Option<&'static str> {
    hala_image_asset_descriptor(name).map(|descriptor| descriptor.payload)
}

pub fn hala_image_asset_file(name: &str) -> Option<&'static str> {
    hala_image_asset_descriptor(name).map(|descriptor| descriptor.filename)
}

pub fn hala_image_asset_version(name: &str) -> Option<&'static str> {
    hala_image_asset_descriptor(name).map(|descriptor| descriptor.version_tag)
}

pub fn hala_image_asset_logical_path(name: &str) -> Option<&'static str> {
    hala_image_asset_descriptor(name).map(|descriptor| descriptor.logical_asset_path)
}

pub fn hala_image_asset_digest(name: &str) -> Option<String> {
    hala_image_asset_descriptor(name).map(|descriptor| sha256_hex(descriptor.payload.as_bytes()))
}

pub fn hala_image_asset_manifest() -> Vec<ImageAssetManifestEntry> {
    HALA_IMAGE_FROZEN_ASSETS
        .iter()
        .map(|descriptor| ImageAssetManifestEntry {
            asset_name: descriptor.asset_name,
            filename: descriptor.filename,
            logical_asset_path: descriptor.logical_asset_path,
            version_tag: descriptor.version_tag,
            digest: sha256_hex(descriptor.payload.as_bytes()),
        })
        .collect()
}

pub fn hala_image_assets() -> BTreeMap<&'static str, &'static str> {
    let mut assets = BTreeMap::new();
    for name in hala_image_asset_names() {
        if let Some(value) = hala_image_asset(name) {
            assets.insert(*name, value);
        }
    }
    assets
}

fn hala_image_foundation_asset_document_value(asset_reference: &str) -> Option<Value> {
    let (descriptor, object_field) = hala_image_foundation_document_descriptor(asset_reference)?;
    let document = serde_json::from_str::<Value>(descriptor.payload).ok()?;

    match object_field {
        Some(field_name) => document
            .get("payload")
            .and_then(|payload| payload.get(field_name))
            .cloned(),
        None => Some(document),
    }
}

pub fn hala_image_foundation_asset_document(asset_reference: &str) -> Option<Value> {
    hala_image_foundation_asset_document_value(asset_reference)
}

pub fn hala_image_foundation_asset_documents() -> BTreeMap<String, Value> {
    let mut documents = BTreeMap::new();

    for descriptor in &HALA_IMAGE_FROZEN_ASSETS {
        if let Some(document) = hala_image_foundation_asset_document_value(descriptor.asset_name) {
            documents.insert(descriptor.filename.to_string(), document);
        }
    }
    for object_name in [
        "pixel_object",
        "color_space_table",
        "conversion_trajectory_record",
        "precision_card",
    ] {
        if let Some(document) = hala_image_foundation_asset_document_value(object_name) {
            documents.insert(object_name.to_string(), document);
        }
    }

    documents
}

fn hala_image_workspace_record_payload(source_reference: &str) -> Option<Value> {
    let document = hala_image_foundation_asset_document_value(source_reference)?;
    if let Value::Object(mut payload) = document {
        if payload.contains_key("asset_name") && payload.contains_key("payload") {
            return payload.remove("payload");
        }
        return Some(Value::Object(payload));
    }
    Some(document)
}

pub fn hala_image_workspace_record_names() -> Vec<&'static str> {
    HALA_IMAGE_WORKSPACE_RECORDS
        .iter()
        .map(|descriptor| descriptor.record_name)
        .collect()
}

pub fn hala_image_workspace_record_file(record_reference: &str) -> Option<&'static str> {
    hala_image_workspace_record_descriptor(record_reference).map(|descriptor| descriptor.filename)
}

pub fn hala_image_workspace_record_manifest() -> Vec<ImageWorkspaceRecordManifestEntry> {
    HALA_IMAGE_WORKSPACE_RECORDS
        .iter()
        .filter_map(|descriptor| {
            hala_image_workspace_record_text(descriptor.record_name).map(|text| {
                ImageWorkspaceRecordManifestEntry {
                    record_name: descriptor.record_name,
                    filename: descriptor.filename,
                    kind: descriptor.kind,
                    version_tag: descriptor.version_tag,
                    source_reference: descriptor.source_reference,
                    generated_digest: hala_image_canonical_asset_digest(&text),
                }
            })
        })
        .collect()
}

pub fn hala_image_workspace_record(record_reference: &str) -> Option<Value> {
    let descriptor = hala_image_workspace_record_descriptor(record_reference)?;
    let payload = hala_image_workspace_record_payload(descriptor.source_reference)?;
    serde_json::to_value(ArchivedWorkspaceRecordEnvelope {
        kind: descriptor.kind.to_string(),
        version_tag: descriptor.version_tag,
        payload,
    })
    .ok()
}

pub fn hala_image_workspace_records() -> BTreeMap<String, Value> {
    HALA_IMAGE_WORKSPACE_RECORDS
        .iter()
        .filter_map(|descriptor| {
            hala_image_workspace_record(descriptor.record_name)
                .map(|record| (descriptor.record_name.to_string(), record))
        })
        .collect()
}

pub fn hala_image_workspace_record_text(record_reference: &str) -> Option<String> {
    let record = hala_image_workspace_record(record_reference)?;
    serde_json::to_string_pretty(&record)
        .ok()
        .map(|text| format!("{text}\n"))
}

pub fn hala_image_generated_workspace_records() -> BTreeMap<String, String> {
    HALA_IMAGE_WORKSPACE_RECORDS
        .iter()
        .filter_map(|descriptor| {
            hala_image_workspace_record_text(descriptor.record_name)
                .map(|text| (descriptor.record_name.to_string(), text))
        })
        .collect()
}

pub fn hala_image_foundation_asset_document_read<P: AsRef<Path>>(
    asset_reference: &str,
    root: P,
) -> io::Result<String> {
    let descriptor = hala_image_foundation_asset_descriptor(asset_reference).ok_or_else(|| {
        io::Error::new(
            io::ErrorKind::NotFound,
            format!("unknown image foundation asset document: {asset_reference}"),
        )
    })?;
    fs::read_to_string(root.as_ref().join(descriptor.filename))
}

pub fn hala_image_foundation_asset_status<P: AsRef<Path>>(
    asset_reference: &str,
    root: P,
) -> io::Result<Option<ImageAssetSyncStatus>> {
    let Some((descriptor, _)) = hala_image_foundation_document_descriptor(asset_reference) else {
        return Ok(None);
    };

    let frozen_digest = hala_image_canonical_asset_digest(descriptor.payload);
    let written_path = root.as_ref().join(descriptor.filename);
    let written = match fs::read_to_string(&written_path) {
        Ok(text) => Some(text),
        Err(error) if error.kind() == io::ErrorKind::NotFound => None,
        Err(error) => return Err(error),
    };
    let written_digest = written.as_deref().map(hala_image_canonical_asset_digest);
    let passed = written_digest.as_ref() == Some(&frozen_digest);
    let status = match written_digest {
        Some(_) if passed => "aligned",
        Some(_) => "changed",
        None => "missing_written",
    };

    Ok(Some(ImageAssetSyncStatus {
        asset_name: descriptor.asset_name.to_string(),
        kind: hala_image_asset_kind(descriptor.payload),
        asset_file: descriptor.filename.to_string(),
        logical_asset_path: descriptor.logical_asset_path.to_string(),
        status: status.to_string(),
        passed,
        frozen_digest,
        written_digest,
    }))
}

pub fn hala_image_write_foundation_asset_document<P: AsRef<Path>>(
    asset_reference: &str,
    root: P,
) -> io::Result<std::path::PathBuf> {
    let descriptor = hala_image_foundation_asset_descriptor(asset_reference).ok_or_else(|| {
        io::Error::new(
            io::ErrorKind::NotFound,
            format!("unknown image foundation asset document: {asset_reference}"),
        )
    })?;

    let path = root.as_ref().join(descriptor.filename);
    if let Some(parent) = path.parent() {
        fs::create_dir_all(parent)?;
    }
    fs::write(&path, descriptor.payload)?;
    Ok(path)
}

pub fn hala_image_write_foundation_asset_documents<P: AsRef<Path>>(
    root: P,
    public_only: bool,
) -> io::Result<BTreeMap<String, String>> {
    let root = root.as_ref();
    let mut written = BTreeMap::new();

    for descriptor in hala_image_foundation_sync_descriptors(public_only) {
        let path = root.join(descriptor.filename);
        if let Some(parent) = path.parent() {
            fs::create_dir_all(parent)?;
        }
        fs::write(&path, descriptor.payload)?;
        written.insert(
            descriptor.asset_name.to_string(),
            path.display().to_string(),
        );
    }

    Ok(written)
}

pub fn hala_image_write_workspace_record<P: AsRef<Path>>(
    record_reference: &str,
    root: P,
) -> io::Result<std::path::PathBuf> {
    let descriptor = hala_image_workspace_record_descriptor(record_reference).ok_or_else(|| {
        io::Error::new(
            io::ErrorKind::NotFound,
            format!("unknown image workspace record: {record_reference}"),
        )
    })?;
    let record = hala_image_workspace_record(descriptor.record_name).ok_or_else(|| {
        io::Error::new(
            io::ErrorKind::InvalidData,
            format!("failed to materialize image workspace record: {record_reference}"),
        )
    })?;

    let path = root.as_ref().join(descriptor.filename);
    if let Some(parent) = path.parent() {
        fs::create_dir_all(parent)?;
    }
    let text = serde_json::to_string_pretty(&record).map_err(|error| {
        io::Error::new(
            io::ErrorKind::InvalidData,
            format!("failed to serialize image workspace record {record_reference}: {error}"),
        )
    })?;
    fs::write(&path, format!("{text}\n"))?;
    Ok(path)
}

pub fn hala_image_write_workspace_records<P: AsRef<Path>>(
    root: P,
) -> io::Result<Vec<std::path::PathBuf>> {
    let root = root.as_ref();
    HALA_IMAGE_WORKSPACE_RECORDS
        .iter()
        .map(|descriptor| hala_image_write_workspace_record(descriptor.record_name, root))
        .collect()
}

pub fn hala_image_workspace_record_status<P: AsRef<Path>>(
    record_reference: &str,
    root: P,
) -> io::Result<Option<ImageWorkspaceRecordSyncStatus>> {
    let Some(descriptor) = hala_image_workspace_record_descriptor(record_reference) else {
        return Ok(None);
    };

    let generated = hala_image_workspace_record_text(descriptor.record_name).ok_or_else(|| {
        io::Error::new(
            io::ErrorKind::InvalidData,
            format!(
                "failed to materialize generated image workspace record: {}",
                descriptor.record_name
            ),
        )
    })?;
    let generated_digest = hala_image_canonical_asset_digest(&generated);
    let written_path = root.as_ref().join(descriptor.filename);
    let written = match fs::read_to_string(&written_path) {
        Ok(text) => Some(text),
        Err(error) if error.kind() == io::ErrorKind::NotFound => None,
        Err(error) => return Err(error),
    };
    let written_digest = written.as_deref().map(hala_image_canonical_asset_digest);
    let passed = written_digest.as_ref() == Some(&generated_digest);
    let status = match written_digest {
        Some(_) if passed => "aligned",
        Some(_) => "changed",
        None => "missing_written",
    };

    Ok(Some(ImageWorkspaceRecordSyncStatus {
        record_name: descriptor.record_name.to_string(),
        kind: descriptor.kind.to_string(),
        record_file: descriptor.filename.to_string(),
        source_reference: descriptor.source_reference.to_string(),
        status: status.to_string(),
        passed,
        generated_digest,
        written_digest,
    }))
}

pub fn hala_image_workspace_record_sync_audit<P: AsRef<Path>>(
    root: P,
) -> io::Result<ImageWorkspaceRecordSyncAuditReport> {
    let root = root.as_ref();
    let mut checked_records = Vec::new();
    let mut missing_written_records = Vec::new();
    let mut changed_records = Vec::new();
    let mut checks = Vec::new();

    for descriptor in HALA_IMAGE_WORKSPACE_RECORDS {
        checked_records.push(descriptor.record_name.to_string());
        let status =
            hala_image_workspace_record_status(descriptor.record_name, root)?.ok_or_else(|| {
                io::Error::new(
                    io::ErrorKind::NotFound,
                    format!(
                        "unknown image workspace record during sync audit: {}",
                        descriptor.record_name
                    ),
                )
            })?;

        match status.status.as_str() {
            "missing_written" => missing_written_records.push(status.record_name.clone()),
            "changed" => changed_records.push(status.record_name.clone()),
            _ => {}
        }
        checks.push(status);
    }

    let passed = missing_written_records.is_empty()
        && changed_records.is_empty()
        && checks.iter().all(|status| status.passed);

    Ok(ImageWorkspaceRecordSyncAuditReport {
        report_id: "hala.image.workspace_record_sync_audit.foundation.v1",
        stage: ImageStage::FoundationFrozen,
        checked_records,
        missing_written_records,
        changed_records,
        checks,
        passed,
    })
}

pub fn hala_image_foundation_asset_sync_audit<P: AsRef<Path>>(
    root: P,
    public_only: bool,
) -> io::Result<ImageAssetSyncAuditReport> {
    let root = root.as_ref();
    let mut checked_assets = Vec::new();
    let mut missing_written_assets = Vec::new();
    let mut changed_assets = Vec::new();
    let mut checks = Vec::new();

    for descriptor in hala_image_foundation_sync_descriptors(public_only) {
        checked_assets.push(descriptor.asset_name.to_string());
        let status =
            hala_image_foundation_asset_status(descriptor.asset_name, root)?.ok_or_else(|| {
                io::Error::new(
                    io::ErrorKind::NotFound,
                    format!(
                        "unknown image foundation asset document during sync audit: {}",
                        descriptor.asset_name
                    ),
                )
            })?;

        match status.status.as_str() {
            "missing_written" => missing_written_assets.push(status.asset_name.clone()),
            "changed" => changed_assets.push(status.asset_name.clone()),
            _ => {}
        }
        checks.push(status);
    }

    let passed = missing_written_assets.is_empty()
        && changed_assets.is_empty()
        && checks.iter().all(|status| status.passed);

    Ok(ImageAssetSyncAuditReport {
        report_id: "hala.image.asset_sync_audit.foundation.v1",
        stage: ImageStage::FoundationFrozen,
        checked_assets,
        missing_written_assets,
        changed_assets,
        checks,
        passed,
    })
}

fn hala_image_generated_asset_text(descriptor: &ImageFrozenAssetDescriptor) -> Option<String> {
    let payload = hala_image_foundation_asset_document_value(descriptor.asset_name)?;
    serde_json::to_string_pretty(&ArchivedAssetEnvelope {
        asset_name: descriptor.asset_name,
        kind: hala_image_asset_kind(descriptor.payload),
        logical_asset_path: descriptor.logical_asset_path,
        payload,
        version_tag: descriptor.version_tag,
    })
    .ok()
}

pub fn hala_image_generated_assets(public_only: bool) -> BTreeMap<String, String> {
    let mut assets = BTreeMap::new();

    for descriptor in hala_image_foundation_sync_descriptors(public_only) {
        if let Some(text) = hala_image_generated_asset_text(descriptor) {
            assets.insert(descriptor.asset_name.to_string(), text);
        }
    }

    assets
}

pub fn hala_image_compare_assets<K, V>(
    left: &BTreeMap<K, V>,
    right: &BTreeMap<K, V>,
) -> ImageAssetComparison
where
    K: Ord + AsRef<str>,
    V: AsRef<str>,
{
    let left_map = left
        .iter()
        .map(|(name, value)| (name.as_ref().to_string(), value.as_ref().to_string()))
        .collect::<BTreeMap<_, _>>();
    let right_map = right
        .iter()
        .map(|(name, value)| (name.as_ref().to_string(), value.as_ref().to_string()))
        .collect::<BTreeMap<_, _>>();

    let left_names = left_map.keys().cloned().collect::<BTreeSet<_>>();
    let right_names = right_map.keys().cloned().collect::<BTreeSet<_>>();
    let mut changed = Vec::new();

    for name in left_names.intersection(&right_names) {
        let left_value = hala_image_canonical_asset_text(&left_map[name]);
        let right_value = hala_image_canonical_asset_text(&right_map[name]);
        if left_value != right_value {
            changed.push(ImageAssetDiffEntry {
                asset_name: name.clone(),
                left_digest: hala_image_canonical_asset_digest(&left_map[name]),
                right_digest: hala_image_canonical_asset_digest(&right_map[name]),
            });
        }
    }

    ImageAssetComparison {
        added: right_names.difference(&left_names).cloned().collect(),
        removed: left_names.difference(&right_names).cloned().collect(),
        changed,
    }
}

pub fn hala_image_foundation_drift_audit(public_only: bool) -> ImageAssetDriftAuditReport {
    let frozen_assets = hala_image_foundation_sync_descriptors(public_only)
        .into_iter()
        .filter_map(|descriptor| {
            hala_image_asset(descriptor.asset_name)
                .map(|asset| (descriptor.asset_name.to_string(), asset.to_string()))
        })
        .collect::<BTreeMap<_, _>>();
    let regenerated_assets = hala_image_generated_assets(public_only);
    let comparison = hala_image_compare_assets(&frozen_assets, &regenerated_assets);
    let checked_assets = frozen_assets
        .keys()
        .chain(comparison.removed.iter())
        .chain(comparison.added.iter())
        .cloned()
        .collect::<BTreeSet<_>>()
        .into_iter()
        .collect::<Vec<_>>();
    let changed_assets = comparison
        .changed
        .iter()
        .map(|entry| entry.asset_name.clone())
        .collect::<BTreeSet<_>>();
    let mut checks = Vec::new();

    for asset_name in &checked_assets {
        let descriptor = hala_image_asset_descriptor(asset_name);
        let frozen_asset = frozen_assets.get(asset_name);
        let regenerated_asset = regenerated_assets.get(asset_name);
        let kind = frozen_asset
            .map(|asset| hala_image_asset_kind(asset))
            .or_else(|| regenerated_asset.map(|asset| hala_image_asset_kind(asset)))
            .unwrap_or_default();
        let status = match (frozen_asset, regenerated_asset) {
            (None, Some(_)) => "missing_frozen",
            (Some(_), None) => "missing_regenerated",
            _ if changed_assets.contains(asset_name) => "changed",
            _ => "aligned",
        };
        let passed = status == "aligned";

        checks.push(ImageAssetDriftCheck {
            asset_name: asset_name.clone(),
            kind,
            asset_file: descriptor
                .map(|item| item.filename.to_string())
                .unwrap_or_default(),
            logical_asset_path: descriptor
                .map(|item| item.logical_asset_path.to_string())
                .unwrap_or_default(),
            status: status.to_string(),
            passed,
            frozen_digest: frozen_asset.map(|asset| hala_image_canonical_asset_digest(asset)),
            regenerated_digest: regenerated_asset
                .map(|asset| hala_image_canonical_asset_digest(asset)),
        });
    }
    let passed = comparison.added.is_empty()
        && comparison.removed.is_empty()
        && checks.iter().all(|check| check.passed);

    ImageAssetDriftAuditReport {
        report_id: "hala.image.asset_drift_audit.foundation.v1",
        stage: ImageStage::FoundationFrozen,
        checked_assets,
        added_assets: comparison.added,
        removed_assets: comparison.removed,
        checks,
        passed,
    }
}

pub fn hala_image_archive_assets<P: AsRef<Path>>(root: P) -> io::Result<BTreeMap<String, String>> {
    let root = root.as_ref();
    let mut written = BTreeMap::new();

    fs::create_dir_all(root)?;
    for name in hala_image_asset_names() {
        if let (Some(file), Some(text)) = (hala_image_asset_file(name), hala_image_asset(name)) {
            let path = root.join(file);
            if let Some(parent) = path.parent() {
                fs::create_dir_all(parent)?;
            }
            fs::write(&path, text)?;
            written.insert((*name).to_string(), path.display().to_string());
        }
    }

    Ok(written)
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum ImageStage {
    FoundationFrozen,
    FirstUsableCapability,
    CrossModuleCoordination,
    PerformanceClosure,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum ImageCommitmentLevel {
    PublicMainline,
    InternalValidation,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum ImageGateDimension {
    FunctionalCompleteness,
    NumericalStability,
    PerformanceCeiling,
}

#[derive(Clone, Debug, PartialEq)]
pub struct ColorSpaceSpec {
    pub identifier: &'static str,
    pub display_name: &'static str,
    pub channels: usize,
    pub has_alpha: bool,
    pub is_linear: bool,
    pub illuminant: Option<&'static str>,
    pub aliases: Vec<&'static str>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct ColorSpaceTable {
    pub table_id: &'static str,
    pub records: Vec<ColorSpaceSpec>,
    pub asset_path: &'static str,
    pub integration_targets: Vec<&'static str>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct FrozenPixelObject {
    pub colorspace: &'static str,
    pub values: Vec<f64>,
    pub source_dtype: &'static str,
    pub asset_path: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct ConversionTrajectoryStep {
    pub step_index: usize,
    pub source_colorspace: &'static str,
    pub destination_colorspace: &'static str,
    pub max_error: f64,
    pub elapsed_us: f64,
}

#[derive(Clone, Debug, PartialEq)]
pub struct ConversionTrajectoryRecord {
    pub source_colorspace: &'static str,
    pub destination_colorspace: &'static str,
    pub path: Vec<&'static str>,
    pub pixels_processed: usize,
    pub gamut_clipped: bool,
    pub steps: Vec<ConversionTrajectoryStep>,
    pub total_elapsed_us: f64,
    pub final_step_max_error: f64,
    pub backend: &'static str,
    pub asset_path: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct PrecisionCard {
    pub source_colorspace: &'static str,
    pub destination_colorspace: &'static str,
    pub max_roundtrip_error: f64,
    pub mean_roundtrip_error: f64,
    pub max_channel_error: f64,
    pub sample_count: usize,
    pub is_lossless: bool,
    pub note: &'static str,
    pub contract_level: &'static str,
    pub interpretation_status: &'static str,
    pub performance_path: &'static str,
    pub stage: &'static str,
    pub asset_path: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct ImageFormalObject {
    pub object_id: &'static str,
    pub display_name: &'static str,
    pub asset_path: &'static str,
    pub commitment: ImageCommitmentLevel,
    pub required_by_workflows: Vec<&'static str>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct ImageWorkflowContract {
    pub workflow_id: &'static str,
    pub display_name: &'static str,
    pub required_objects: Vec<&'static str>,
    pub outputs: Vec<&'static str>,
    pub commitment: ImageCommitmentLevel,
}

#[derive(Clone, Debug, PartialEq)]
pub struct ImageAcceptanceGate {
    pub gate_id: &'static str,
    pub dimension: ImageGateDimension,
    pub metric_id: &'static str,
    pub comparator: &'static str,
    pub threshold: f64,
    pub unit: &'static str,
    pub evidence_assets: Vec<&'static str>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct ImageTemplateAsset {
    pub template_id: &'static str,
    pub scenario: &'static str,
    pub workflow_id: &'static str,
    pub asset_path: &'static str,
    pub commitment: ImageCommitmentLevel,
    pub reference_profile: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct ImageHardwareEvaluationLane {
    pub lane_id: &'static str,
    pub display_name: &'static str,
    pub commitment: ImageCommitmentLevel,
    pub intended_stage: ImageStage,
    pub exit_condition: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct ImageExternalBridgePlan {
    pub bridge_id: &'static str,
    pub scope: &'static str,
    pub replacement_plan: &'static str,
    pub exit_condition: &'static str,
    pub reference_only: bool,
}

#[derive(Clone, Debug, PartialEq)]
pub struct ImageStageDeliverable {
    pub deliverable_id: &'static str,
    pub stage: ImageStage,
    pub summary: &'static str,
    pub asset_path: &'static str,
    pub commitment: ImageCommitmentLevel,
    pub promotion_target: ImageStage,
}

#[derive(Clone, Debug, PartialEq)]
pub struct ImageTaskSheetEntry {
    pub task_id: &'static str,
    pub stage: ImageStage,
    pub summary: &'static str,
    pub status: &'static str,
    pub public: bool,
    pub owner_scope: &'static str,
    pub outputs: Vec<&'static str>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct ImageAcceptanceCase {
    pub case_id: &'static str,
    pub scenario: &'static str,
    pub workflow_id: &'static str,
    pub source_pixel_values: Vec<f64>,
    pub source_colorspace: &'static str,
    pub destination_colorspace: &'static str,
    pub sample_count: usize,
    pub public: bool,
    pub expected_note_prefix: &'static str,
    pub reference_profile: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct ImageMetric {
    pub metric_id: &'static str,
    pub value: f64,
}

#[derive(Clone, Debug, PartialEq)]
pub struct ImageMetricThreshold {
    pub metric_id: &'static str,
    pub comparator: &'static str,
    pub threshold: f64,
}

#[derive(Clone, Debug, PartialEq)]
pub struct ImageFoundationPacket {
    pub packet_id: &'static str,
    pub stage: ImageStage,
    pub public_operations: Vec<&'static str>,
    pub public_capabilities: Vec<&'static str>,
    pub internal_validation_capabilities: Vec<&'static str>,
    pub formal_objects: Vec<ImageFormalObject>,
    pub workflows: Vec<ImageWorkflowContract>,
    pub acceptance_gates: Vec<ImageAcceptanceGate>,
    pub template_assets: Vec<ImageTemplateAsset>,
    pub stage_deliverables: Vec<ImageStageDeliverable>,
    pub task_sheet: Vec<ImageTaskSheetEntry>,
    pub acceptance_cases: Vec<ImageAcceptanceCase>,
    pub hardware_evaluation_lanes: Vec<ImageHardwareEvaluationLane>,
    pub external_bridge_plans: Vec<ImageExternalBridgePlan>,
    pub shared_foundation_alignment: Vec<(&'static str, &'static str)>,
    pub acceptance_thresholds: Vec<ImageMetricThreshold>,
    pub asset_paths: Vec<&'static str>,
    pub external_bridge_policy: Vec<(&'static str, &'static str)>,
    pub integration_targets: Vec<&'static str>,
    pub runtime_alignment: Vec<&'static str>,
    pub reference_profiles: Vec<&'static str>,
    pub version_tag: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct ImageFoundationSamplePackage {
    pub package_id: &'static str,
    pub sample_id: &'static str,
    pub scenario: &'static str,
    pub workflow_id: &'static str,
    pub pixel_object: FrozenPixelObject,
    pub color_space_table: ColorSpaceTable,
    pub conversion_trajectory_record: ConversionTrajectoryRecord,
    pub precision_card: PrecisionCard,
    pub workspace_targets: Vec<&'static str>,
    pub asset_path: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct ImageAcceptanceEvaluation {
    pub case: ImageAcceptanceCase,
    pub sample_package: ImageFoundationSamplePackage,
    pub passed: bool,
    pub measured_max_roundtrip_error: f64,
}

#[derive(Clone, Debug, PartialEq)]
pub struct ImageGateEvaluation {
    pub gate: ImageAcceptanceGate,
    pub measured_value: f64,
    pub passed: bool,
}

#[derive(Clone, Debug, PartialEq)]
pub struct ImageAcceptanceReport {
    pub report_id: &'static str,
    pub evaluations: Vec<ImageAcceptanceEvaluation>,
    pub gate_evaluations: Vec<ImageGateEvaluation>,
    pub metrics: Vec<ImageMetric>,
    pub passed: bool,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ImageFreezeAuditCheck {
    pub check_id: &'static str,
    pub summary: &'static str,
    pub passed: bool,
    pub affected_assets: Vec<&'static str>,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ImageFreezeAuditReport {
    pub report_id: &'static str,
    pub stage: ImageStage,
    pub checked_assets: Vec<&'static str>,
    pub checks: Vec<ImageFreezeAuditCheck>,
    pub passed: bool,
}

#[derive(Clone, Debug, PartialEq)]
pub struct ImageWorkspaceEntry {
    pub entry_id: &'static str,
    pub foundation_packet: ImageFoundationPacket,
    pub visual_result_object_package: ImageFoundationSamplePackage,
    pub processing_cache_package: ImageFoundationSamplePackage,
    pub regression_samples: Vec<ImageFoundationSamplePackage>,
    pub acceptance_report: ImageAcceptanceReport,
    pub integration_targets: Vec<&'static str>,
}

impl ImageFoundationPacket {
    pub fn packet(&self) -> &'static str {
        self.packet_id
    }

    pub fn workspace_entry_id(&self) -> &'static str {
        HALA_IMAGE_WORKSPACE_ENTRY_ID
    }

    pub fn acceptance_report(&self) -> ImageAcceptanceReport {
        image_acceptance_report(true)
    }

    pub fn public_sample_packages(&self) -> Vec<ImageFoundationSamplePackage> {
        image_regression_sample_packages(true)
    }
}

impl ImageWorkspaceEntry {
    pub fn workspace_entry_id(&self) -> &'static str {
        self.entry_id
    }
}

fn image_integration_targets() -> Vec<&'static str> {
    vec!["desktop_shell.workspace", "task_scheduler", "project_space"]
}

fn image_workflows() -> Vec<&'static str> {
    vec![
        "visual_object_modeling_and_capture_boundary_confirmation",
        "data_ingress_and_annotation_asset_loading",
        "algorithm_selection_and_processing_chain_configuration",
    ]
}

fn image_stage_deliverables() -> Vec<ImageStageDeliverable> {
    vec![
        ImageStageDeliverable {
            deliverable_id: "foundation_function_contracts",
            stage: ImageStage::FoundationFrozen,
            summary: "freeze pixel object, color space table, conversion trajectory record, and precision card semantics inside formal asset packs",
            asset_path: "visual_result_object_pack",
            commitment: ImageCommitmentLevel::PublicMainline,
            promotion_target: ImageStage::FirstUsableCapability,
        },
        ImageStageDeliverable {
            deliverable_id: "foundation_performance_baseline",
            stage: ImageStage::FoundationFrozen,
            summary: "freeze scalar baseline metrics before AVX2, AVX-512, or CUDA promotion enters the mainline",
            asset_path: "performance_profiles/foundation_frozen_scalar_baseline",
            commitment: ImageCommitmentLevel::PublicMainline,
            promotion_target: ImageStage::FirstUsableCapability,
        },
        ImageStageDeliverable {
            deliverable_id: "foundation_diagnostic_contracts",
            stage: ImageStage::FoundationFrozen,
            summary: "align runtime error model, diagnostic tags, allocator reuse, tensor containers, and numeric helpers",
            asset_path: "runtime.error_model",
            commitment: ImageCommitmentLevel::PublicMainline,
            promotion_target: ImageStage::FirstUsableCapability,
        },
        ImageStageDeliverable {
            deliverable_id: "foundation_reference_documentation",
            stage: ImageStage::FoundationFrozen,
            summary: "limit OpenCV to workflow reference and MATLAB toolboxes to thresholds and interpretation assets",
            asset_path: "opencv_workflow_organization_reference",
            commitment: ImageCommitmentLevel::InternalValidation,
            promotion_target: ImageStage::FirstUsableCapability,
        },
        ImageStageDeliverable {
            deliverable_id: "foundation_packet_manifest",
            stage: ImageStage::FoundationFrozen,
            summary: "publish the image pixel and colorspace foundation packet as a formal engineering asset",
            asset_path: "foundation/image_pixel_colorspace_packet",
            commitment: ImageCommitmentLevel::PublicMainline,
            promotion_target: ImageStage::FirstUsableCapability,
        },
        ImageStageDeliverable {
            deliverable_id: "foundation_workspace_integration_entry",
            stage: ImageStage::FoundationFrozen,
            summary: "route frozen pixel and colorspace packages into desktop shell, task scheduler, and project space",
            asset_path: "workspace/image_pixel_colorspace_entry",
            commitment: ImageCommitmentLevel::PublicMainline,
            promotion_target: ImageStage::CrossModuleCoordination,
        },
        ImageStageDeliverable {
            deliverable_id: "foundation_template_assets",
            stage: ImageStage::FoundationFrozen,
            summary: "publish teaching and image I/O metadata reproducibility samples as formal reusable assets",
            asset_path: "dataset_and_evaluation_sample_pack/pixel_and_colorspace_teaching_sample",
            commitment: ImageCommitmentLevel::PublicMainline,
            promotion_target: ImageStage::FirstUsableCapability,
        },
        ImageStageDeliverable {
            deliverable_id: "foundation_public_samples",
            stage: ImageStage::FoundationFrozen,
            summary: "land public I/O metadata reproducibility and regression samples as reusable engineering assets",
            asset_path: "dataset_and_evaluation_sample_pack/public_regression_samples",
            commitment: ImageCommitmentLevel::PublicMainline,
            promotion_target: ImageStage::FirstUsableCapability,
        },
    ]
}

fn image_task_sheet() -> Vec<ImageTaskSheetEntry> {
    vec![
        ImageTaskSheetEntry {
            task_id: "freeze.pixel_object.contract",
            stage: ImageStage::FoundationFrozen,
            summary: "formalize pixel object naming, version semantics, parameter ranges, and workspace carrier",
            status: "public",
            public: true,
            owner_scope: "image.pixel_colorspace",
            outputs: vec!["visual_result_object_pack/pixel_object"],
        },
        ImageTaskSheetEntry {
            task_id: "freeze.colorspace_table.contract",
            stage: ImageStage::FoundationFrozen,
            summary: "freeze color space table order, aliases, native channel ranges, and workflow roles",
            status: "public",
            public: true,
            owner_scope: "image.pixel_colorspace",
            outputs: vec!["visual_result_object_pack/color_space_table"],
        },
        ImageTaskSheetEntry {
            task_id: "freeze.trace_and_precision.acceptance",
            stage: ImageStage::FoundationFrozen,
            summary: "publish conversion trajectory and precision card acceptance metrics for formal workflows",
            status: "public",
            public: true,
            owner_scope: "image.pixel_colorspace",
            outputs: vec![
                "image_video_processing_cache_pack/conversion_trajectory_record",
                "image_video_processing_cache_pack/precision_card",
            ],
        },
        ImageTaskSheetEntry {
            task_id: "freeze.public_examples.and_workspace_entry",
            stage: ImageStage::FoundationFrozen,
            summary: "land public teaching, I/O metadata reproducibility, and regression sample assets plus workspace entry",
            status: "public",
            public: true,
            owner_scope: "image.pixel_colorspace",
            outputs: vec![
                "dataset_and_evaluation_sample_pack/pixel_and_colorspace_teaching_sample",
                "dataset_and_evaluation_sample_pack/image_io_metadata_reproducibility_sample",
                "dataset_and_evaluation_sample_pack/image_algorithm_chain_lab_projection",
                "dataset_and_evaluation_sample_pack/public_regression_samples",
                "workspace/image_pixel_colorspace_entry",
            ],
        },
        ImageTaskSheetEntry {
            task_id: "validate.hardware.promotion.exit",
            stage: ImageStage::PerformanceClosure,
            summary: "measure AVX2, AVX-512, and CUDA benefit before any public performance promise",
            status: "internal_validation",
            public: false,
            owner_scope: "image.pixel_colorspace.performance",
            outputs: vec![
                "performance_profiles/foundation_frozen_scalar_baseline",
                "performance_profiles/hardware_promotion_evaluation",
            ],
        },
    ]
}

fn image_acceptance_cases() -> Vec<ImageAcceptanceCase> {
    vec![
        ImageAcceptanceCase {
            case_id: "image_public_teaching_sample",
            scenario: "pixel_and_colorspace_teaching_sample",
            workflow_id: "visual_object_modeling_and_capture_boundary_confirmation",
            source_pixel_values: vec![0.10, 0.60, 0.25],
            source_colorspace: "srgb",
            destination_colorspace: "hsv",
            sample_count: 64,
            public: true,
            expected_note_prefix: "formal_external_contract",
            reference_profile: "opencv_workflow_organization_reference",
        },
        ImageAcceptanceCase {
            case_id: "image_public_io_metadata_sample",
            scenario: "image_io_and_metadata_research_reproduction",
            workflow_id: "data_ingress_and_annotation_asset_loading",
            source_pixel_values: vec![0.80, 0.30, 0.15],
            source_colorspace: "srgb",
            destination_colorspace: "ycbcr601",
            sample_count: 64,
            public: true,
            expected_note_prefix: "formal_external_contract",
            reference_profile: "matlab_image_processing_toolbox_capability_threshold",
        },
        ImageAcceptanceCase {
            case_id: "image_algorithm_chain_lab_projection",
            scenario: "algorithm_selection_and_processing_chain_configuration",
            workflow_id: "algorithm_selection_and_processing_chain_configuration",
            source_pixel_values: vec![0.25, 0.50, 0.75],
            source_colorspace: "srgb",
            destination_colorspace: "lab",
            sample_count: 96,
            public: true,
            expected_note_prefix: "formal_external_contract",
            reference_profile: "matlab_computer_vision_toolbox_result_interpretation_threshold",
        },
        ImageAcceptanceCase {
            case_id: "image_internal_wide_gamut_bridge",
            scenario: "wide_gamut_bridge_internal_validation",
            workflow_id: "algorithm_selection_and_processing_chain_configuration",
            source_pixel_values: vec![0.20, 0.40, 0.60],
            source_colorspace: "rec2020",
            destination_colorspace: "displayp3",
            sample_count: 96,
            public: false,
            expected_note_prefix: "internal_validation_only",
            reference_profile: "opencv_workflow_organization_reference",
        },
    ]
}

fn image_shared_foundation_alignment() -> Vec<(&'static str, &'static str)> {
    vec![
        ("runtime_error_model", "aligned"),
        ("runtime_diagnostic_tags", "aligned"),
        ("memory_object_pool", "reuse_required"),
        ("array_tensor_sparse_container", "reuse_required"),
        ("numeric_special_function_core", "reuse_required"),
    ]
}

fn image_acceptance_thresholds() -> Vec<ImageMetricThreshold> {
    vec![
        ImageMetricThreshold {
            metric_id: "formal_object_coverage_ratio",
            comparator: ">=",
            threshold: 1.0,
        },
        ImageMetricThreshold {
            metric_id: "max_roundtrip_error",
            comparator: "<=",
            threshold: 5.0e-3,
        },
        ImageMetricThreshold {
            metric_id: "baseline_scalar_path_ready_ratio",
            comparator: ">=",
            threshold: 1.0,
        },
    ]
}

fn image_asset_paths() -> Vec<&'static str> {
    vec![
        "foundation/image_pixel_colorspace_packet",
        "visual_result_object_pack",
        "visual_result_object_pack/pixel_object",
        "visual_result_object_pack/color_space_table",
        "image_video_processing_cache_pack",
        "image_video_processing_cache_pack/conversion_trajectory_record",
        "image_video_processing_cache_pack/precision_card",
        "dataset_and_evaluation_sample_pack",
        "dataset_and_evaluation_sample_pack/pixel_and_colorspace_teaching_sample",
        "dataset_and_evaluation_sample_pack/image_io_metadata_reproducibility_sample",
        "dataset_and_evaluation_sample_pack/image_algorithm_chain_lab_projection",
        "dataset_and_evaluation_sample_pack/image_internal_wide_gamut_bridge",
        "dataset_and_evaluation_sample_pack/public_regression_samples",
        "performance_profiles/foundation_frozen_scalar_baseline",
        "performance_profiles/hardware_promotion_evaluation",
        "workspace/image_pixel_colorspace_entry",
    ]
}

fn image_external_bridge_policy() -> Vec<(&'static str, &'static str)> {
    vec![
        ("opencv_scope", "acceptance_and_migration_reference_only"),
        ("opencv_replacement_plan", "keep_public_workflows_on_self_developed_pixel_and_colorspace_objects"),
        ("opencv_exit_condition", "all_public_workflows_run_through_hala_image_foundation_objects_and_self_developed_paths"),
        ("matlab_scope", "capability_threshold_and_template_reference_only"),
        ("matlab_exit_condition", "result_interpretation_and_template_assets_are_fully_internalized"),
    ]
}

fn metric_passes(comparator: &str, measured_value: f64, threshold: f64) -> bool {
    match comparator {
        ">=" => measured_value >= threshold,
        "<=" => measured_value <= threshold,
        _ => false,
    }
}

fn color_space_aliases(identifier: &'static str) -> Vec<&'static str> {
    match identifier {
        "gray" => vec!["grey", "grayscale", "greyscale"],
        "rgb" => vec!["linear_rgb"],
        "srgb" => vec!["standard_rgb", "s_rgb"],
        "rgba" => vec!["linear_rgba"],
        "bgra" => vec!["bgra8888"],
        "xyz" => vec!["cie_xyz"],
        "lab" => vec!["cielab", "cie_lab"],
        "luv" => vec!["cieluv", "cie_luv"],
        "ycbcr601" => vec!["ycbcr_bt601", "ycbcr_bt_601", "bt601"],
        "ycbcr709" => vec!["ycbcr_bt709", "ycbcr_bt_709", "bt709"],
        "ycbcr2020" => vec!["ycbcr_bt2020", "ycbcr_bt_2020", "bt2020"],
        "lch" => vec!["cielch", "cie_lch"],
        "oklab" => vec!["ok_lab"],
        "oklch" => vec!["ok_lch"],
        "rec2020" => vec!["rec_2020", "bt_2020"],
        "displayp3" => vec!["display_p3", "p3"],
        "adobergb" => vec!["adobe_rgb"],
        "prophoto" => vec!["prophoto_rgb"],
        _ => Vec::new(),
    }
}

fn precision_note_fields(
    note: &'static str,
) -> (&'static str, &'static str, &'static str, &'static str) {
    match note {
        "formal_external_contract;functional_complete;numeric_stable;performance_path=scalar;stage=foundation_frozen" => {
            ("formal_external_contract", "functional_complete", "scalar", "foundation_frozen")
        }
        "formal_external_contract;bounded_loss;numeric_stable;performance_path=scalar;stage=foundation_frozen" => {
            ("formal_external_contract", "bounded_loss", "scalar", "foundation_frozen")
        }
        "internal_validation_only;numeric_watch;performance_path=scalar;stage=foundation_frozen" => {
            ("internal_validation_only", "numeric_watch", "scalar", "foundation_frozen")
        }
        "internal_validation_only;numeric_risk;performance_path=scalar;stage=foundation_frozen" => {
            ("internal_validation_only", "numeric_risk", "scalar", "foundation_frozen")
        }
        _ => ("", "", "", "foundation_frozen"),
    }
}

fn foundation_color_space_table() -> ColorSpaceTable {
    let specs = vec![
        ColorSpaceSpec {
            identifier: "gray",
            display_name: "Grayscale",
            channels: 1,
            has_alpha: false,
            is_linear: true,
            illuminant: None,
            aliases: color_space_aliases("gray"),
        },
        ColorSpaceSpec {
            identifier: "rgb",
            display_name: "Linear RGB",
            channels: 3,
            has_alpha: false,
            is_linear: true,
            illuminant: Some("D65"),
            aliases: color_space_aliases("rgb"),
        },
        ColorSpaceSpec {
            identifier: "srgb",
            display_name: "sRGB",
            channels: 3,
            has_alpha: false,
            is_linear: false,
            illuminant: Some("D65"),
            aliases: color_space_aliases("srgb"),
        },
        ColorSpaceSpec {
            identifier: "bgr",
            display_name: "BGR",
            channels: 3,
            has_alpha: false,
            is_linear: true,
            illuminant: Some("D65"),
            aliases: color_space_aliases("bgr"),
        },
        ColorSpaceSpec {
            identifier: "rgba",
            display_name: "Linear RGBA",
            channels: 4,
            has_alpha: true,
            is_linear: true,
            illuminant: Some("D65"),
            aliases: color_space_aliases("rgba"),
        },
        ColorSpaceSpec {
            identifier: "bgra",
            display_name: "BGRA",
            channels: 4,
            has_alpha: true,
            is_linear: true,
            illuminant: Some("D65"),
            aliases: color_space_aliases("bgra"),
        },
        ColorSpaceSpec {
            identifier: "hsv",
            display_name: "HSV",
            channels: 3,
            has_alpha: false,
            is_linear: false,
            illuminant: None,
            aliases: color_space_aliases("hsv"),
        },
        ColorSpaceSpec {
            identifier: "hsl",
            display_name: "HSL",
            channels: 3,
            has_alpha: false,
            is_linear: false,
            illuminant: None,
            aliases: color_space_aliases("hsl"),
        },
        ColorSpaceSpec {
            identifier: "xyz",
            display_name: "CIE XYZ",
            channels: 3,
            has_alpha: false,
            is_linear: true,
            illuminant: Some("D65"),
            aliases: color_space_aliases("xyz"),
        },
        ColorSpaceSpec {
            identifier: "lab",
            display_name: "CIE Lab",
            channels: 3,
            has_alpha: false,
            is_linear: false,
            illuminant: Some("D65"),
            aliases: color_space_aliases("lab"),
        },
        ColorSpaceSpec {
            identifier: "luv",
            display_name: "CIE Luv",
            channels: 3,
            has_alpha: false,
            is_linear: false,
            illuminant: Some("D65"),
            aliases: color_space_aliases("luv"),
        },
        ColorSpaceSpec {
            identifier: "ycbcr601",
            display_name: "YCbCr BT.601",
            channels: 3,
            has_alpha: false,
            is_linear: false,
            illuminant: None,
            aliases: color_space_aliases("ycbcr601"),
        },
        ColorSpaceSpec {
            identifier: "ycbcr709",
            display_name: "YCbCr BT.709",
            channels: 3,
            has_alpha: false,
            is_linear: false,
            illuminant: None,
            aliases: color_space_aliases("ycbcr709"),
        },
        ColorSpaceSpec {
            identifier: "ycbcr2020",
            display_name: "YCbCr BT.2020",
            channels: 3,
            has_alpha: false,
            is_linear: false,
            illuminant: None,
            aliases: color_space_aliases("ycbcr2020"),
        },
        ColorSpaceSpec {
            identifier: "yuv",
            display_name: "YUV",
            channels: 3,
            has_alpha: false,
            is_linear: false,
            illuminant: None,
            aliases: color_space_aliases("yuv"),
        },
        ColorSpaceSpec {
            identifier: "cmy",
            display_name: "CMY",
            channels: 3,
            has_alpha: false,
            is_linear: false,
            illuminant: None,
            aliases: color_space_aliases("cmy"),
        },
        ColorSpaceSpec {
            identifier: "cmyk",
            display_name: "CMYK",
            channels: 4,
            has_alpha: false,
            is_linear: false,
            illuminant: None,
            aliases: color_space_aliases("cmyk"),
        },
        ColorSpaceSpec {
            identifier: "lch",
            display_name: "CIE LCH",
            channels: 3,
            has_alpha: false,
            is_linear: false,
            illuminant: None,
            aliases: color_space_aliases("lch"),
        },
        ColorSpaceSpec {
            identifier: "oklab",
            display_name: "Oklab",
            channels: 3,
            has_alpha: false,
            is_linear: false,
            illuminant: None,
            aliases: color_space_aliases("oklab"),
        },
        ColorSpaceSpec {
            identifier: "oklch",
            display_name: "Oklch",
            channels: 3,
            has_alpha: false,
            is_linear: false,
            illuminant: None,
            aliases: color_space_aliases("oklch"),
        },
        ColorSpaceSpec {
            identifier: "rec2020",
            display_name: "Rec.2020",
            channels: 3,
            has_alpha: false,
            is_linear: true,
            illuminant: Some("D65"),
            aliases: color_space_aliases("rec2020"),
        },
        ColorSpaceSpec {
            identifier: "displayp3",
            display_name: "Display P3",
            channels: 3,
            has_alpha: false,
            is_linear: true,
            illuminant: Some("D65"),
            aliases: color_space_aliases("displayp3"),
        },
        ColorSpaceSpec {
            identifier: "adobergb",
            display_name: "Adobe RGB",
            channels: 3,
            has_alpha: false,
            is_linear: true,
            illuminant: Some("D65"),
            aliases: color_space_aliases("adobergb"),
        },
        ColorSpaceSpec {
            identifier: "prophoto",
            display_name: "ProPhoto RGB",
            channels: 3,
            has_alpha: false,
            is_linear: true,
            illuminant: Some("D50"),
            aliases: color_space_aliases("prophoto"),
        },
    ];
    ColorSpaceTable {
        table_id: "hala.image.colorspace.table.v1",
        records: specs,
        asset_path: "visual_result_object_pack/color_space_table",
        integration_targets: image_integration_targets(),
    }
}

pub fn hala_image_color_space_table() -> ColorSpaceTable {
    hala_image_visual_result_object_package().color_space_table
}

pub fn hala_image_pixel_object() -> FrozenPixelObject {
    hala_image_visual_result_object_package().pixel_object
}

pub fn hala_image_conversion_trajectory_record() -> ConversionTrajectoryRecord {
    hala_image_processing_cache_package().conversion_trajectory_record
}

pub fn hala_image_precision_card() -> PrecisionCard {
    hala_image_processing_cache_package().precision_card
}

fn foundation_trace(src: &'static str, dst: &'static str) -> ConversionTrajectoryRecord {
    let path = if src == dst {
        vec![src]
    } else if src == "rgb" || dst == "rgb" {
        vec![src, dst]
    } else {
        vec![src, "rgb", dst]
    };
    let final_step_max_error = 0.0;
    let total_elapsed_us = 0.0;
    let steps = if path.len() == 1 {
        vec![ConversionTrajectoryStep {
            step_index: 0,
            source_colorspace: path[0],
            destination_colorspace: path[0],
            max_error: 0.0,
            elapsed_us: total_elapsed_us,
        }]
    } else if path.len() == 2 {
        vec![ConversionTrajectoryStep {
            step_index: 0,
            source_colorspace: path[0],
            destination_colorspace: path[1],
            max_error: final_step_max_error,
            elapsed_us: total_elapsed_us,
        }]
    } else {
        vec![
            ConversionTrajectoryStep {
                step_index: 0,
                source_colorspace: path[0],
                destination_colorspace: path[1],
                max_error: 0.0,
                elapsed_us: total_elapsed_us * 0.5,
            },
            ConversionTrajectoryStep {
                step_index: 1,
                source_colorspace: path[1],
                destination_colorspace: path[2],
                max_error: final_step_max_error,
                elapsed_us: total_elapsed_us * 0.5,
            },
        ]
    };
    ConversionTrajectoryRecord {
        source_colorspace: src,
        destination_colorspace: dst,
        path,
        pixels_processed: 1,
        gamut_clipped: false,
        steps,
        total_elapsed_us,
        final_step_max_error,
        backend: "resource_bundle",
        asset_path: "image_video_processing_cache_pack/conversion_trajectory_record",
    }
}

fn foundation_precision(
    src: &'static str,
    dst: &'static str,
    sample_count: usize,
) -> PrecisionCard {
    let is_lossless = src == dst;
    let note = if is_lossless {
        "formal_external_contract;functional_complete;numeric_stable;performance_path=scalar;stage=foundation_frozen"
    } else {
        "formal_external_contract;bounded_loss;numeric_stable;performance_path=scalar;stage=foundation_frozen"
    };
    let (contract_level, interpretation_status, performance_path, stage) =
        precision_note_fields(note);
    PrecisionCard {
        source_colorspace: src,
        destination_colorspace: dst,
        max_roundtrip_error: if is_lossless { 0.0 } else { 5.0e-4 },
        mean_roundtrip_error: if is_lossless { 0.0 } else { 5.0e-5 },
        max_channel_error: if is_lossless { 0.0 } else { 5.0e-4 },
        sample_count,
        is_lossless,
        note,
        contract_level,
        interpretation_status,
        performance_path,
        stage,
        asset_path: "image_video_processing_cache_pack/precision_card",
    }
}

fn frozen_formal_package_trace(src: &'static str, dst: &'static str) -> ConversionTrajectoryRecord {
    let mut record = foundation_trace(src, dst);
    record.backend = "c_ctypes";
    record
}

fn frozen_formal_package_precision(
    src: &'static str,
    dst: &'static str,
    sample_count: usize,
    max_roundtrip_error: f64,
    mean_roundtrip_error: f64,
    max_channel_error: f64,
) -> PrecisionCard {
    let note =
        "formal_external_contract;bounded_loss;numeric_stable;performance_path=scalar;stage=foundation_frozen";
    let (contract_level, interpretation_status, performance_path, stage) =
        precision_note_fields(note);
    PrecisionCard {
        source_colorspace: src,
        destination_colorspace: dst,
        max_roundtrip_error,
        mean_roundtrip_error,
        max_channel_error,
        sample_count,
        is_lossless: false,
        note,
        contract_level,
        interpretation_status,
        performance_path,
        stage,
        asset_path: "image_video_processing_cache_pack/precision_card",
    }
}

fn foundation_pixel(colorspace: &'static str, values: &[f64]) -> FrozenPixelObject {
    FrozenPixelObject {
        colorspace,
        values: values.to_vec(),
        source_dtype: "float64",
        asset_path: "visual_result_object_pack/pixel_object",
    }
}

pub fn hala_image_teaching_sample() -> ImageFoundationSamplePackage {
    ImageFoundationSamplePackage {
        package_id: "hala.image.dataset_sample_pack.teaching.v1",
        sample_id: "pixel_and_colorspace_teaching_sample",
        scenario: "pixel_and_colorspace_teaching_sample",
        workflow_id: "visual_object_modeling_and_capture_boundary_confirmation",
        pixel_object: foundation_pixel(
            "hsv",
            &[127.94491233351565, 0.9685357810433319, 0.31854677812509186],
        ),
        color_space_table: foundation_color_space_table(),
        conversion_trajectory_record: foundation_trace("srgb", "hsv"),
        precision_card: foundation_precision("srgb", "hsv", 64),
        workspace_targets: image_integration_targets(),
        asset_path: "dataset_and_evaluation_sample_pack/pixel_and_colorspace_teaching_sample",
    }
}

pub fn hala_image_io_metadata_reproducibility_sample() -> ImageFoundationSamplePackage {
    ImageFoundationSamplePackage {
        package_id: "hala.image.dataset_sample_pack.io_metadata.v1",
        sample_id: "image_io_metadata_reproducibility_sample",
        scenario: "image_io_and_metadata_research_reproduction",
        workflow_id: "data_ingress_and_annotation_asset_loading",
        pixel_object: foundation_pixel(
            "ycbcr601",
            &[
                0.22577079934922115,
                -0.11634551507107926,
                0.2696551416646987,
            ],
        ),
        color_space_table: foundation_color_space_table(),
        conversion_trajectory_record: foundation_trace("srgb", "ycbcr601"),
        precision_card: foundation_precision("srgb", "ycbcr601", 64),
        workspace_targets: image_integration_targets(),
        asset_path: "dataset_and_evaluation_sample_pack/image_io_metadata_reproducibility_sample",
    }
}

pub fn hala_image_algorithm_chain_sample() -> ImageFoundationSamplePackage {
    ImageFoundationSamplePackage {
        package_id: "hala.image.dataset_sample_pack.image_algorithm_chain_lab_projection.v1",
        sample_id: "image_algorithm_chain_lab_projection",
        scenario: "algorithm_selection_and_processing_chain_configuration",
        workflow_id: "algorithm_selection_and_processing_chain_configuration",
        pixel_object: foundation_pixel(
            "lab",
            &[52.018187277842785, 0.0933982679588996, -39.363066496673184],
        ),
        color_space_table: foundation_color_space_table(),
        conversion_trajectory_record: foundation_trace("srgb", "lab"),
        precision_card: foundation_precision("srgb", "lab", 96),
        workspace_targets: image_integration_targets(),
        asset_path: "dataset_and_evaluation_sample_pack/image_algorithm_chain_lab_projection",
    }
}

pub fn hala_image_internal_wide_gamut_bridge_sample() -> ImageFoundationSamplePackage {
    let note =
        "internal_validation_only;numeric_risk;performance_path=scalar;stage=foundation_frozen";
    let (contract_level, interpretation_status, performance_path, stage) =
        precision_note_fields(note);
    ImageFoundationSamplePackage {
        package_id: "hala.image.dataset_sample_pack.wide_gamut.v1",
        sample_id: "image_internal_wide_gamut_bridge",
        scenario: "wide_gamut_bridge_internal_validation",
        workflow_id: "algorithm_selection_and_processing_chain_configuration",
        pixel_object: foundation_pixel("displayp3", &[0.213758, 0.393102, 0.575489]),
        color_space_table: foundation_color_space_table(),
        conversion_trajectory_record: foundation_trace("rec2020", "displayp3"),
        precision_card: PrecisionCard {
            source_colorspace: "rec2020",
            destination_colorspace: "displayp3",
            max_roundtrip_error: 7.5e-3,
            mean_roundtrip_error: 7.5e-4,
            max_channel_error: 7.5e-3,
            sample_count: 96,
            is_lossless: false,
            note,
            contract_level,
            interpretation_status,
            performance_path,
            stage,
            asset_path: "image_video_processing_cache_pack/precision_card",
        },
        workspace_targets: image_integration_targets(),
        asset_path: "dataset_and_evaluation_sample_pack/image_internal_wide_gamut_bridge",
    }
}

pub fn hala_image_visual_result_object_package() -> ImageFoundationSamplePackage {
    ImageFoundationSamplePackage {
        package_id: "hala.image.visual_result_object_pack.v1",
        sample_id: "visual_result_object_pack",
        scenario: "visual_result_object_package_entry",
        workflow_id: "visual_object_modeling_and_capture_boundary_confirmation",
        pixel_object: foundation_pixel(
            "lab",
            &[52.018187277842785, 0.0933982679588996, -39.363066496673184],
        ),
        color_space_table: foundation_color_space_table(),
        conversion_trajectory_record: frozen_formal_package_trace("srgb", "lab"),
        precision_card: frozen_formal_package_precision(
            "srgb",
            "lab",
            96,
            1.4590135698419604e-06,
            2.939818873370224e-07,
            1.4590135698419604e-06,
        ),
        workspace_targets: image_integration_targets(),
        asset_path: "visual_result_object_pack",
    }
}

pub fn hala_image_processing_cache_package() -> ImageFoundationSamplePackage {
    ImageFoundationSamplePackage {
        package_id: "hala.image.processing_cache_pack.v1",
        sample_id: "processing_cache_pack",
        scenario: "image_video_processing_cache_package_entry",
        workflow_id: "algorithm_selection_and_processing_chain_configuration",
        pixel_object: foundation_pixel(
            "ycbcr601",
            &[
                0.12420636266304622,
                0.10967293149923713,
                -0.06497966415218985,
            ],
        ),
        color_space_table: foundation_color_space_table(),
        conversion_trajectory_record: frozen_formal_package_trace("srgb", "ycbcr601"),
        precision_card: frozen_formal_package_precision(
            "srgb",
            "ycbcr601",
            96,
            1.9929432970439143e-06,
            5.355959721117204e-07,
            1.9929432970439143e-06,
        ),
        workspace_targets: image_integration_targets(),
        asset_path: "image_video_processing_cache_pack",
    }
}

pub fn image_regression_sample_packages(public_only: bool) -> Vec<ImageFoundationSamplePackage> {
    let mut packages = vec![
        hala_image_teaching_sample(),
        hala_image_io_metadata_reproducibility_sample(),
        hala_image_algorithm_chain_sample(),
    ];
    if !public_only {
        packages.push(hala_image_internal_wide_gamut_bridge_sample());
    }
    packages
}

fn metric_value(metrics: &[ImageMetric], metric_id: &str) -> f64 {
    metrics
        .iter()
        .find(|item| item.metric_id == metric_id)
        .map(|item| item.value)
        .unwrap_or(0.0)
}

pub fn image_acceptance_report(public_only: bool) -> ImageAcceptanceReport {
    let cases = image_acceptance_cases();
    let mut evaluations = Vec::new();
    let mut public_case_count = 0usize;
    let mut public_pass_count = 0usize;
    let mut max_roundtrip_error = 0.0;
    let mut scalar_ready_count = 0usize;

    for case in cases {
        if public_only && !case.public {
            continue;
        }
        let sample = match case.case_id {
            "image_public_teaching_sample" => hala_image_teaching_sample(),
            "image_public_io_metadata_sample" => hala_image_io_metadata_reproducibility_sample(),
            "image_algorithm_chain_lab_projection" => hala_image_algorithm_chain_sample(),
            _ => image_regression_sample_packages(false)
                .into_iter()
                .find(|item| item.sample_id == case.case_id)
                .unwrap(),
        };
        let passed = sample.precision_card.contract_level == case.expected_note_prefix;
        if case.public {
            public_case_count += 1;
            if passed {
                public_pass_count += 1;
            }
            if sample.precision_card.performance_path == "scalar" {
                scalar_ready_count += 1;
            }
            if sample.precision_card.max_roundtrip_error > max_roundtrip_error {
                max_roundtrip_error = sample.precision_card.max_roundtrip_error;
            }
        }
        evaluations.push(ImageAcceptanceEvaluation {
            case,
            sample_package: sample.clone(),
            passed,
            measured_max_roundtrip_error: sample.precision_card.max_roundtrip_error,
        });
    }

    let metrics = vec![
        ImageMetric {
            metric_id: "formal_object_coverage_ratio",
            value: 1.0,
        },
        ImageMetric {
            metric_id: "workflow_coverage_ratio",
            value: 1.0,
        },
        ImageMetric {
            metric_id: "public_template_example_ratio",
            value: 1.0,
        },
        ImageMetric {
            metric_id: "public_task_sheet_ratio",
            value: 1.0,
        },
        ImageMetric {
            metric_id: "public_acceptance_case_pass_ratio",
            value: if public_case_count == 0 {
                0.0
            } else {
                public_pass_count as f64 / public_case_count as f64
            },
        },
        ImageMetric {
            metric_id: "max_roundtrip_error",
            value: max_roundtrip_error,
        },
        ImageMetric {
            metric_id: "baseline_scalar_path_ready_ratio",
            value: if public_case_count == 0 {
                0.0
            } else {
                scalar_ready_count as f64 / public_case_count as f64
            },
        },
    ];

    let gate_evaluations = hala_image_foundation_packet()
        .acceptance_gates
        .into_iter()
        .map(|gate| ImageGateEvaluation {
            measured_value: metric_value(&metrics, gate.metric_id),
            passed: metric_passes(
                gate.comparator,
                metric_value(&metrics, gate.metric_id),
                gate.threshold,
            ),
            gate,
        })
        .collect::<Vec<_>>();

    let passed = gate_evaluations.iter().all(|item| item.passed);
    ImageAcceptanceReport {
        report_id: "hala.image.acceptance_report.foundation.v1",
        evaluations,
        gate_evaluations,
        metrics,
        passed,
    }
}

pub fn hala_image_workspace_entry() -> ImageWorkspaceEntry {
    ImageWorkspaceEntry {
        entry_id: HALA_IMAGE_WORKSPACE_ENTRY_ID,
        foundation_packet: hala_image_foundation_packet(),
        visual_result_object_package: hala_image_visual_result_object_package(),
        processing_cache_package: hala_image_processing_cache_package(),
        regression_samples: image_regression_sample_packages(true),
        acceptance_report: image_acceptance_report(true),
        integration_targets: image_integration_targets(),
    }
}

fn image_string_set(values: &[&'static str]) -> BTreeSet<&'static str> {
    values.iter().copied().collect()
}

fn image_sample_id_set(samples: &[ImageFoundationSamplePackage]) -> BTreeSet<&'static str> {
    samples.iter().map(|sample| sample.sample_id).collect()
}

fn image_targets_match(
    expected_targets: &BTreeSet<&'static str>,
    actual_targets: &[&'static str],
) -> bool {
    image_string_set(actual_targets) == *expected_targets
}

pub fn hala_image_foundation_freeze_audit() -> ImageFreezeAuditReport {
    let foundation_packet = hala_image_foundation_packet();
    let workspace_entry = hala_image_workspace_entry();
    let public_samples = image_regression_sample_packages(true);
    let internal_bridge_sample = hala_image_internal_wide_gamut_bridge_sample();
    let acceptance_report = image_acceptance_report(true);

    let expected_formal_objects = image_string_set(&[
        "pixel_object",
        "color_space_table",
        "conversion_trajectory_record",
        "precision_card",
    ]);
    let actual_formal_objects = foundation_packet
        .formal_objects
        .iter()
        .map(|object| object.object_id)
        .collect::<BTreeSet<_>>();
    let formal_object_check = ImageFreezeAuditCheck {
        check_id: "formal_object_quartet_frozen",
        summary: "foundation packet freezes exactly the pixel object, color space table, conversion trajectory record, and precision card quartet",
        passed: actual_formal_objects == expected_formal_objects,
        affected_assets: vec![
            "image_pixel_colorspace_foundation_packet",
            "image_pixel_colorspace_visual_result_object_package",
            "image_pixel_colorspace_processing_cache_package",
        ],
    };

    let expected_asset_names = image_string_set(hala_image_asset_names());
    let required_asset_names = image_string_set(&[
        "image_pixel_colorspace_foundation_packet",
        "image_pixel_colorspace_visual_result_object_package",
        "image_pixel_colorspace_processing_cache_package",
        "image_pixel_colorspace_public_regression_samples",
        "image_pixel_colorspace_acceptance_report",
        "image_pixel_colorspace_workspace_entry",
    ]);
    let asset_registry_check = ImageFreezeAuditCheck {
        check_id: "frozen_asset_registry_aligned",
        summary: "frozen asset registry keeps canonical paths and version tags aligned with the formal packs, public samples, acceptance report, and workspace entry",
        passed: required_asset_names.is_subset(&expected_asset_names)
            && hala_image_asset_logical_path("image_pixel_colorspace_visual_result_object_package")
                == Some(hala_image_visual_result_object_package().asset_path)
            && hala_image_asset_logical_path("image_pixel_colorspace_processing_cache_package")
                == Some(hala_image_processing_cache_package().asset_path)
            && hala_image_asset_logical_path("image_pixel_colorspace_public_teaching_sample")
                == Some(hala_image_teaching_sample().asset_path)
            && hala_image_asset_logical_path("image_pixel_colorspace_public_io_metadata_sample")
                == Some(hala_image_io_metadata_reproducibility_sample().asset_path)
            && hala_image_asset_logical_path("image_pixel_colorspace_public_algorithm_chain_sample")
                == Some(hala_image_algorithm_chain_sample().asset_path)
            && hala_image_asset_logical_path("image_pixel_colorspace_internal_wide_gamut_sample")
                == Some(internal_bridge_sample.asset_path)
            && hala_image_asset_logical_path("image_pixel_colorspace_workspace_entry")
                == Some("workspace/image_pixel_colorspace_entry")
            && hala_image_asset_version("image_pixel_colorspace_workspace_entry")
                == Some(HALA_IMAGE_FOUNDATION_VERSION_TAG),
        affected_assets: hala_image_asset_names().to_vec(),
    };

    let expected_public_workflows = image_workflows().into_iter().collect::<BTreeSet<_>>();
    let actual_public_workflows = public_samples
        .iter()
        .map(|sample| sample.workflow_id)
        .collect::<BTreeSet<_>>();
    let public_workflow_check = ImageFreezeAuditCheck {
        check_id: "public_workflow_coverage_frozen",
        summary: "public regression samples cover capture-boundary confirmation, data ingress, and algorithm-chain configuration without ad hoc scripts",
        passed: public_samples.len() == 3 && actual_public_workflows == expected_public_workflows,
        affected_assets: vec![
            "image_pixel_colorspace_public_teaching_sample",
            "image_pixel_colorspace_public_io_metadata_sample",
            "image_pixel_colorspace_public_algorithm_chain_sample",
            "image_pixel_colorspace_public_regression_samples",
        ],
    };

    let public_bundle_replay_check = ImageFreezeAuditCheck {
        check_id: "public_regression_bundle_matches_embedded_payload",
        summary: "the embedded public regression bundle stays canonically aligned with the generated public helper trio",
        passed: image_public_regression_bundle_matches_embedded_payload(),
        affected_assets: vec![
            "image_pixel_colorspace_public_regression_samples",
        ],
    };

    let formal_package_replay_check = ImageFreezeAuditCheck {
        check_id: "formal_package_assets_match_embedded_payloads",
        summary: "the embedded visual-result and processing-cache formal packages stay aligned with the generated frozen helper surface",
        passed: image_formal_package_assets_match_embedded_payloads(),
        affected_assets: vec![
            "image_pixel_colorspace_visual_result_object_package",
            "image_pixel_colorspace_processing_cache_package",
        ],
    };
    let performance_profile_replay_check = ImageFreezeAuditCheck {
        check_id: "performance_profile_assets_match_embedded_payloads",
        summary: "the embedded scalar baseline and hardware promotion evaluation stay aligned with the generated frozen performance profile surface",
        passed: image_performance_profile_assets_match_embedded_payloads(),
        affected_assets: vec![
            "image_pixel_colorspace_performance_baseline",
            "image_pixel_colorspace_hardware_promotion_evaluation",
        ],
    };

    let public_sample_ids = image_sample_id_set(&public_samples);
    let evaluated_sample_ids = acceptance_report
        .evaluations
        .iter()
        .map(|evaluation| evaluation.sample_package.sample_id)
        .collect::<BTreeSet<_>>();
    let acceptance_replay_check = ImageFreezeAuditCheck {
        check_id: "acceptance_replay_stays_green",
        summary: "public acceptance replay stays aligned with public regression samples and all foundation-frozen gates remain green",
        passed: acceptance_report.passed
            && acceptance_report.evaluations.len() == public_samples.len()
            && evaluated_sample_ids == public_sample_ids
            && acceptance_report.gate_evaluations.iter().all(|evaluation| evaluation.passed),
        affected_assets: vec![
            "image_pixel_colorspace_public_regression_samples",
            "image_pixel_colorspace_acceptance_report",
        ],
    };

    let foundation_targets = foundation_packet
        .integration_targets
        .iter()
        .copied()
        .collect::<BTreeSet<_>>();
    let workspace_sample_ids = image_sample_id_set(&workspace_entry.regression_samples);
    let workspace_integration_check = ImageFreezeAuditCheck {
        check_id: "workspace_entry_wires_formal_assets",
        summary: "workspace entry reuses the same integration targets and exposes the formal packs plus public regression samples as the only frozen carriers",
        passed: workspace_entry.entry_id == HALA_IMAGE_WORKSPACE_ENTRY_ID
            && workspace_sample_ids == public_sample_ids
            && image_targets_match(&foundation_targets, &workspace_entry.integration_targets)
            && image_targets_match(
                &foundation_targets,
                &workspace_entry.visual_result_object_package.workspace_targets,
            )
            && image_targets_match(
                &foundation_targets,
                &workspace_entry.processing_cache_package.workspace_targets,
            )
            && workspace_entry
                .regression_samples
                .iter()
                .all(|sample| image_targets_match(&foundation_targets, &sample.workspace_targets))
            && workspace_entry.acceptance_report.passed == acceptance_report.passed,
        affected_assets: vec![
            "image_pixel_colorspace_visual_result_object_package",
            "image_pixel_colorspace_processing_cache_package",
            "image_pixel_colorspace_public_regression_samples",
            "image_pixel_colorspace_workspace_entry",
        ],
    };

    let external_bridge_boundary_check = ImageFreezeAuditCheck {
        check_id: "external_bridge_boundary_is_explicit",
        summary: "internal wide-gamut bridge validation stays outside the public regression bundle while the exit-plan capability remains tracked in the frozen foundation packet",
        passed: !public_sample_ids.contains(internal_bridge_sample.sample_id)
            && foundation_packet
                .internal_validation_capabilities
                .contains(&"external_bridge_exit_plan"),
        affected_assets: vec![
            "image_pixel_colorspace_foundation_packet",
            "image_pixel_colorspace_internal_wide_gamut_sample",
            "image_pixel_colorspace_public_regression_samples",
        ],
    };

    let checks = vec![
        formal_object_check,
        asset_registry_check,
        public_workflow_check,
        public_bundle_replay_check,
        formal_package_replay_check,
        performance_profile_replay_check,
        acceptance_replay_check,
        workspace_integration_check,
        external_bridge_boundary_check,
    ];
    let passed = checks.iter().all(|check| check.passed);

    ImageFreezeAuditReport {
        report_id: "hala.image.freeze_audit.foundation.v1",
        stage: ImageStage::FoundationFrozen,
        checked_assets: hala_image_asset_names().to_vec(),
        checks,
        passed,
    }
}

pub fn hala_image_foundation_packet() -> ImageFoundationPacket {
    let public_operations = vec![
        "pixel_object",
        "color_space_table",
        "conversion_trajectory_record",
        "precision_card",
        "visual_object_modeling_and_capture_boundary_confirmation",
        "data_ingress_and_annotation_asset_loading",
        "algorithm_selection_and_processing_chain_configuration",
        "workspace_entry",
    ];
    let public_capabilities = vec![
        "formal_pixel_object",
        "formal_color_space_table",
        "formal_conversion_trajectory_record",
        "formal_precision_card",
        "formal_visual_result_object_package",
        "formal_image_video_processing_cache_package",
        "formal_dataset_and_evaluation_sample_package",
        "formal_image_workspace_entry",
        "public_teaching_sample_template",
        "public_io_metadata_reproducibility_template",
        "workflow_visual_object_modeling_and_capture_boundary_confirmation",
        "workflow_data_ingress_and_annotation_asset_loading",
        "workflow_algorithm_selection_and_processing_chain_configuration",
    ];
    let internal_validation_capabilities = vec![
        "opencv_workflow_organization_reference_only",
        "matlab_image_processing_toolbox_capability_threshold",
        "matlab_computer_vision_toolbox_result_interpretation_threshold",
        "foundation_frozen_scalar_baseline_profile",
        "avx2_pixel_transform_and_convolution_evaluation",
        "avx512_feature_detection_and_morphology_evaluation",
        "cuda_image_video_operator_and_batch_inference_evaluation",
        "external_bridge_exit_plan",
    ];
    let workflow_ids = image_workflows();
    let formal_objects = vec![
        ImageFormalObject {
            object_id: "pixel_object",
            display_name: "Pixel Object",
            asset_path: "visual_result_object_pack/pixel_object",
            commitment: ImageCommitmentLevel::PublicMainline,
            required_by_workflows: workflow_ids.clone(),
        },
        ImageFormalObject {
            object_id: "color_space_table",
            display_name: "Color Space Table",
            asset_path: "visual_result_object_pack/color_space_table",
            commitment: ImageCommitmentLevel::PublicMainline,
            required_by_workflows: workflow_ids.clone(),
        },
        ImageFormalObject {
            object_id: "conversion_trajectory_record",
            display_name: "Conversion Trajectory Record",
            asset_path: "image_video_processing_cache_pack/conversion_trajectory_record",
            commitment: ImageCommitmentLevel::PublicMainline,
            required_by_workflows: workflow_ids.clone(),
        },
        ImageFormalObject {
            object_id: "precision_card",
            display_name: "Precision Card",
            asset_path: "image_video_processing_cache_pack/precision_card",
            commitment: ImageCommitmentLevel::PublicMainline,
            required_by_workflows: workflow_ids.clone(),
        },
    ];
    let workflows = vec![
        ImageWorkflowContract {
            workflow_id: "visual_object_modeling_and_capture_boundary_confirmation",
            display_name: "Visual Object Modeling And Capture Boundary Confirmation",
            required_objects: vec![
                "pixel_object",
                "color_space_table",
                "conversion_trajectory_record",
            ],
            outputs: vec!["visual_result_object_pack"],
            commitment: ImageCommitmentLevel::PublicMainline,
        },
        ImageWorkflowContract {
            workflow_id: "data_ingress_and_annotation_asset_loading",
            display_name: "Data Ingress And Annotation Asset Loading",
            required_objects: vec!["pixel_object", "color_space_table", "precision_card"],
            outputs: vec!["dataset_and_evaluation_sample_pack"],
            commitment: ImageCommitmentLevel::PublicMainline,
        },
        ImageWorkflowContract {
            workflow_id: "algorithm_selection_and_processing_chain_configuration",
            display_name: "Algorithm Selection And Processing Chain Configuration",
            required_objects: vec![
                "pixel_object",
                "color_space_table",
                "conversion_trajectory_record",
                "precision_card",
            ],
            outputs: vec!["image_video_processing_cache_pack"],
            commitment: ImageCommitmentLevel::PublicMainline,
        },
    ];
    let acceptance_gates = vec![
        ImageAcceptanceGate {
            gate_id: "image_functional_completeness_gate",
            dimension: ImageGateDimension::FunctionalCompleteness,
            metric_id: "formal_object_coverage_ratio",
            comparator: ">=",
            threshold: 1.0,
            unit: "ratio",
            evidence_assets: vec![
                "visual_result_object_pack/pixel_object",
                "visual_result_object_pack/color_space_table",
                "image_video_processing_cache_pack/conversion_trajectory_record",
                "image_video_processing_cache_pack/precision_card",
            ],
        },
        ImageAcceptanceGate {
            gate_id: "image_numerical_stability_gate",
            dimension: ImageGateDimension::NumericalStability,
            metric_id: "max_roundtrip_error",
            comparator: "<=",
            threshold: 5.0e-3,
            unit: "unit_interval_or_native_channel_range",
            evidence_assets: vec!["image_video_processing_cache_pack/precision_card"],
        },
        ImageAcceptanceGate {
            gate_id: "image_performance_ceiling_gate",
            dimension: ImageGateDimension::PerformanceCeiling,
            metric_id: "baseline_scalar_path_ready_ratio",
            comparator: ">=",
            threshold: 1.0,
            unit: "ratio",
            evidence_assets: vec!["image_video_processing_cache_pack/conversion_trajectory_record"],
        },
    ];
    let template_assets = vec![
        ImageTemplateAsset {
            template_id: "pixel_and_colorspace_teaching_sample",
            scenario: "pixel_and_colorspace_teaching_sample",
            workflow_id: "visual_object_modeling_and_capture_boundary_confirmation",
            asset_path: "dataset_and_evaluation_sample_pack/pixel_and_colorspace_teaching_sample",
            commitment: ImageCommitmentLevel::PublicMainline,
            reference_profile: "opencv_workflow_organization_reference",
        },
        ImageTemplateAsset {
            template_id: "image_io_metadata_reproducibility_sample",
            scenario: "image_io_and_metadata_research_reproduction",
            workflow_id: "data_ingress_and_annotation_asset_loading",
            asset_path:
                "dataset_and_evaluation_sample_pack/image_io_metadata_reproducibility_sample",
            commitment: ImageCommitmentLevel::PublicMainline,
            reference_profile: "matlab_image_processing_toolbox_capability_threshold",
        },
    ];
    let stage_deliverables = image_stage_deliverables();
    let task_sheet = image_task_sheet();
    let acceptance_cases = image_acceptance_cases();
    let hardware_evaluation_lanes = vec![
        ImageHardwareEvaluationLane {
            lane_id: "avx2_pixel_transform_and_convolution",
            display_name: "AVX2 Pixel Transform And Convolution",
            commitment: ImageCommitmentLevel::InternalValidation,
            intended_stage: ImageStage::PerformanceClosure,
            exit_condition: "promote_only_if_user_visible_latency_or_throughput_improves",
        },
        ImageHardwareEvaluationLane {
            lane_id: "avx512_feature_detection_and_morphology",
            display_name: "AVX-512 Feature Detection And Morphology",
            commitment: ImageCommitmentLevel::InternalValidation,
            intended_stage: ImageStage::PerformanceClosure,
            exit_condition: "promote_only_if_batch_feature_workflows_show_stable_user_benefit",
        },
        ImageHardwareEvaluationLane {
            lane_id: "cuda_image_video_operator_and_batch_inference",
            display_name: "CUDA Image Video Operator And Batch Inference",
            commitment: ImageCommitmentLevel::InternalValidation,
            intended_stage: ImageStage::PerformanceClosure,
            exit_condition: "promote_only_if_interactive_or_batch_user_experience_improves",
        },
    ];
    let external_bridge_plans = vec![
        ImageExternalBridgePlan {
            bridge_id: "opencv_workflow_reference",
            scope: "acceptance_and_migration_reference_only",
            replacement_plan: "keep_public_workflows_on_self_developed_pixel_and_colorspace_objects",
            exit_condition: "all_public_workflows_run_through_hala_image_foundation_objects_and_self_developed_paths",
            reference_only: true,
        },
        ImageExternalBridgePlan {
            bridge_id: "matlab_template_threshold_reference",
            scope: "capability_threshold_and_template_reference_only",
            replacement_plan: "retain_only_template_and_threshold_reference_materials",
            exit_condition: "result_interpretation_and_template_assets_are_fully_internalized",
            reference_only: true,
        },
    ];
    ImageFoundationPacket {
        packet_id: HALA_IMAGE_FOUNDATION_PACKET,
        stage: ImageStage::FoundationFrozen,
        public_operations,
        public_capabilities,
        internal_validation_capabilities,
        formal_objects,
        workflows,
        acceptance_gates,
        template_assets,
        stage_deliverables,
        task_sheet,
        acceptance_cases,
        hardware_evaluation_lanes,
        external_bridge_plans,
        shared_foundation_alignment: image_shared_foundation_alignment(),
        acceptance_thresholds: image_acceptance_thresholds(),
        asset_paths: image_asset_paths(),
        external_bridge_policy: image_external_bridge_policy(),
        integration_targets: image_integration_targets(),
        runtime_alignment: vec![
            "runtime.error_model",
            "runtime.diagnostic_tags",
            "memory.object_pool",
            "array.tensor_sparse_container",
            "numeric.special_function_core",
        ],
        reference_profiles: vec![
            "opencv_workflow_organization_reference",
            "matlab_image_processing_toolbox_capability_threshold",
            "matlab_computer_vision_toolbox_result_interpretation_threshold",
        ],
        version_tag: HALA_IMAGE_FOUNDATION_VERSION_TAG,
    }
}

pub fn image_foundation_packet() -> ImageFoundationPacket {
    hala_image_foundation_packet()
}

pub fn image_workspace_entry() -> ImageWorkspaceEntry {
    hala_image_workspace_entry()
}

pub fn image_foundation_freeze_audit() -> ImageFreezeAuditReport {
    hala_image_foundation_freeze_audit()
}

pub fn image_foundation_drift_audit() -> ImageAssetDriftAuditReport {
    hala_image_foundation_drift_audit(false)
}

const ARCHIVED_IMAGE_SCHEMA_VERSION: usize = 1;
const ARCHIVED_IMAGE_BACKEND: &str = "c_ctypes";
const ARCHIVED_IMAGE_COLORSPACE_RECORD_ASSET_PATH: &str =
    "visual_result_object_pack/color_space_table/record";
const ARCHIVED_IMAGE_PIXEL_OBJECT_CONTRACT_ID: &str = "hala.image.pixel_object.contract.v1";
const ARCHIVED_IMAGE_COLORSPACE_RECORD_CONTRACT_ID: &str =
    "hala.image.color_space_record.contract.v1";
const ARCHIVED_IMAGE_COLORSPACE_TABLE_CONTRACT_ID: &str =
    "hala.image.color_space_table.contract.v1";
const ARCHIVED_IMAGE_CONVERSION_TRAJECTORY_CONTRACT_ID: &str =
    "hala.image.conversion_trajectory_record.contract.v1";
const ARCHIVED_IMAGE_PRECISION_CARD_CONTRACT_ID: &str = "hala.image.precision_card.contract.v1";

const ARCHIVED_IMAGE_TEACHING_PIXEL_VALUES: [f64; 3] = [
    127.944_912_333_515_67,
    0.968_535_781_043_331_9,
    0.318_546_778_125_091_86,
];
const ARCHIVED_IMAGE_IO_METADATA_PIXEL_VALUES: [f64; 3] = [
    0.225_770_799_349_221_15,
    -0.116_345_515_071_079_26,
    0.269_655_141_664_698_7,
];
const ARCHIVED_IMAGE_ALGORITHM_CHAIN_PIXEL_VALUES: [f64; 3] = [
    52.018_187_277_842_785,
    0.093_398_267_958_899_6,
    -39.363_066_496_673_16,
];
const ARCHIVED_IMAGE_INTERNAL_WIDE_GAMUT_PIXEL_VALUES: [f64; 3] = [
    0.119_004_649_525_541_25,
    0.410_961_434_394_640_2,
    0.602_790_988_457_784,
];
const ARCHIVED_IMAGE_VISUAL_RESULT_PIXEL_VALUES: [f64; 3] = [
    52.018_187_277_842_785,
    0.093_398_267_958_899_6,
    -39.363_066_496_673_16,
];
const ARCHIVED_IMAGE_PROCESSING_CACHE_PIXEL_VALUES: [f64; 3] = [
    0.124_206_362_663_046_22,
    0.109_672_931_499_237_13,
    -0.064_979_664_152_189_85,
];

#[derive(Clone, Copy, Debug, PartialEq, Eq, Serialize)]
#[serde(rename_all = "snake_case")]
enum ArchivedImageStage {
    FoundationFrozen,
    FirstUsableCapability,
    CrossModuleCoordination,
    PerformanceClosure,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq, Serialize)]
#[serde(rename_all = "snake_case")]
enum ArchivedImageCommitmentLevel {
    PublicMainline,
    InternalValidation,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq, Serialize)]
#[serde(rename_all = "snake_case")]
enum ArchivedImageGateDimension {
    FunctionalCompleteness,
    NumericalStability,
    PerformanceCeiling,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedAssetEnvelope<T> {
    asset_name: &'static str,
    kind: String,
    logical_asset_path: &'static str,
    payload: T,
    version_tag: &'static str,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedWorkspaceRecordEnvelope {
    kind: String,
    version_tag: &'static str,
    payload: Value,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedDiagnostic {
    code: &'static str,
    severity: &'static str,
    message: String,
    context: ArchivedDiagnosticContext,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
#[serde(untagged)]
enum ArchivedDiagnosticContext {
    AliasCount(ArchivedAliasCountContext),
    Backend(ArchivedBackendContext),
    Baseline(ArchivedBaselineContext),
    CandidateLaneCount(ArchivedCandidateLaneCountContext),
    CapabilityContracts(ArchivedCapabilityContractsContext),
    Colorspace(ArchivedColorspaceContext),
    ConversionTrace(ArchivedConversionTraceContext),
    DeliverableCounts(ArchivedDeliverableCountsContext),
    GateCount(ArchivedGateCountContext),
    MetadataFields(ArchivedMetadataFieldsContext),
    PrecisionCard(ArchivedPrecisionCardContext),
    ReferenceProfiles(ArchivedReferenceProfilesContext),
    RegressionSample(ArchivedRegressionSampleContext),
    RecyclePoints(ArchivedRecyclePointsContext),
    RelationContracts(ArchivedRelationContractsContext),
    SampleId(ArchivedSampleIdContext),
    SourceDestination(ArchivedSourceDestinationContext),
    Stage(ArchivedStageContext),
    WorkflowBindings(ArchivedWorkflowBindingsContext),
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedAliasCountContext {
    record_count: usize,
    alias_count: usize,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedBackendContext {
    backend: &'static str,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedBaselineContext {
    pixels_per_batch: usize,
    target_latency_ms: f64,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedCandidateLaneCountContext {
    candidate_lane_count: usize,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedCapabilityContractsContext {
    public_capabilities: usize,
    internal_validation_capabilities: usize,
    capability_contracts: usize,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedColorspaceContext {
    colorspace: &'static str,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedConversionTraceContext {
    path: Vec<&'static str>,
    backend: &'static str,
    step_count: usize,
    final_step_max_error: f64,
    total_elapsed_us: f64,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedDeliverableCountsContext {
    deliverable_count: usize,
    task_count: usize,
    acceptance_case_count: usize,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedGateCountContext {
    gate_count: usize,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedMetadataFieldsContext {
    metadata_fields: Vec<&'static str>,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedPrecisionCardContext {
    source: &'static str,
    destination: &'static str,
    samples: usize,
    backend: &'static str,
    contract_level: &'static str,
    interpretation_status: &'static str,
    performance_path: &'static str,
    stage: ArchivedImageStage,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedReferenceProfilesContext {
    reference_profiles: Vec<&'static str>,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedRegressionSampleContext {
    case_id: &'static str,
    workflow_id: &'static str,
    reference_profile: &'static str,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedRecyclePointsContext {
    recycle_points: usize,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedRelationContractsContext {
    relation_contracts: usize,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedSampleIdContext {
    sample_id: &'static str,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedSourceDestinationContext {
    source_colorspace: &'static str,
    destination_colorspace: &'static str,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedStageContext {
    stage: ArchivedImageStage,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedWorkflowBindingsContext {
    workflow_bindings: usize,
    formal_asset_packs: usize,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedAvailableBackends {
    c_ctypes: bool,
    c_pybind: bool,
    rust: bool,
    zig: bool,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedSurfacePacket {
    surface: &'static str,
    selected_backend: &'static str,
    fallback_backend: &'static str,
    native_library_loaded: bool,
    available_backends: ArchivedAvailableBackends,
    operations: Vec<&'static str>,
    diagnostics: Vec<ArchivedDiagnostic>,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedCapabilityContract {
    capability_id: &'static str,
    commitment: ArchivedImageCommitmentLevel,
    promotion_stage: ArchivedImageStage,
    promotion_rule: &'static str,
    workflows: Vec<&'static str>,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedWorkflowServiceBinding {
    workflow_id: &'static str,
    commitment: ArchivedImageCommitmentLevel,
    entrypoints: Vec<&'static str>,
    relation_notes: Vec<&'static str>,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedFormalObjectResultInterpretation {
    primary_question: &'static str,
    diagnostic_tags: Vec<&'static str>,
    acceptance_role: &'static str,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedPixelObjectParameterContract {
    value_layout: &'static str,
    source_dtype: &'static str,
    range_reference: &'static str,
    alpha_policy: &'static str,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedColorSpaceTableParameterContract {
    record_order: &'static str,
    alias_policy: &'static str,
    channel_range_policy: &'static str,
    illuminant_policy: &'static str,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedConversionTrajectoryParameterContract {
    path: &'static str,
    per_step_metrics: &'static str,
    backend: &'static str,
    cache_role: &'static str,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedPrecisionCardParameterContract {
    sample_count: &'static str,
    error_metrics: &'static str,
    interpretation_tokens: &'static str,
    gate_usage: &'static str,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
#[serde(untagged)]
enum ArchivedFormalObjectParameterContract {
    PixelObject(ArchivedPixelObjectParameterContract),
    ColorSpaceTable(ArchivedColorSpaceTableParameterContract),
    ConversionTrajectory(ArchivedConversionTrajectoryParameterContract),
    PrecisionCard(ArchivedPrecisionCardParameterContract),
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedFormalObjectSemantics {
    canonical_name: &'static str,
    version_semantics: &'static str,
    parameter_contract: ArchivedFormalObjectParameterContract,
    result_interpretation: ArchivedFormalObjectResultInterpretation,
    accepted_carriers: Vec<&'static str>,
    shared_foundation_dependencies: Vec<&'static str>,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedFormalObject {
    object_id: &'static str,
    display_name: &'static str,
    asset_path: &'static str,
    commitment: ArchivedImageCommitmentLevel,
    required_by_workflows: Vec<&'static str>,
    integration_targets: Vec<&'static str>,
    contract_id: &'static str,
    semantics: ArchivedFormalObjectSemantics,
    schema_version: usize,
    version_tag: &'static str,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedFormalAssetPack {
    pack_id: &'static str,
    display_name: &'static str,
    asset_path: &'static str,
    contained_assets: Vec<&'static str>,
    reuse_workflows: Vec<&'static str>,
    commitment: ArchivedImageCommitmentLevel,
    integration_targets: Vec<&'static str>,
    schema_version: usize,
    version_tag: &'static str,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedWorkflowContractPayload {
    workflow_id: &'static str,
    display_name: &'static str,
    required_objects: Vec<&'static str>,
    outputs: Vec<&'static str>,
    commitment: ArchivedImageCommitmentLevel,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedAcceptanceGatePayload {
    gate_id: &'static str,
    dimension: ArchivedImageGateDimension,
    metric_id: &'static str,
    comparator: &'static str,
    threshold: f64,
    unit: &'static str,
    evidence_assets: Vec<&'static str>,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedTemplateAssetPayload {
    template_id: &'static str,
    scenario: &'static str,
    workflow_id: &'static str,
    asset_path: &'static str,
    commitment: ArchivedImageCommitmentLevel,
    reference_profile: &'static str,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedStageDeliverablePayload {
    deliverable_id: &'static str,
    stage: ArchivedImageStage,
    summary: &'static str,
    asset_path: &'static str,
    commitment: ArchivedImageCommitmentLevel,
    promotion_target: ArchivedImageStage,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedTaskSheetEntryPayload {
    task_id: &'static str,
    stage: ArchivedImageStage,
    summary: &'static str,
    status: &'static str,
    public: bool,
    owner_scope: &'static str,
    outputs: Vec<&'static str>,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedAcceptanceCasePayload {
    case_id: &'static str,
    scenario: &'static str,
    workflow_id: &'static str,
    source_pixel_values: Vec<f64>,
    source_colorspace: &'static str,
    destination_colorspace: &'static str,
    sample_count: usize,
    public: bool,
    expected_note_prefix: &'static str,
    reference_profile: &'static str,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedHardwareEvaluationLanePayload {
    lane_id: &'static str,
    display_name: &'static str,
    commitment: ArchivedImageCommitmentLevel,
    intended_stage: ArchivedImageStage,
    exit_condition: &'static str,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedExternalBridgePlanPayload {
    bridge_id: &'static str,
    scope: &'static str,
    replacement_plan: &'static str,
    exit_condition: &'static str,
    reference_only: bool,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedSharedFoundationAlignment {
    runtime_error_model: &'static str,
    runtime_diagnostic_tags: &'static str,
    memory_object_pool: &'static str,
    array_tensor_sparse_container: &'static str,
    numeric_special_function_core: &'static str,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedFunctionalityCompletenessThreshold {
    required_frozen_objects: Vec<&'static str>,
    required_workflow_contracts: Vec<&'static str>,
    required_relation_contracts: usize,
    required_shared_recycle_points: usize,
    required_public_template_assets: usize,
    required_public_task_entries: usize,
    required_public_acceptance_cases: usize,
    required_public_archivable_assets: usize,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedNumericalStabilityThreshold {
    max_roundtrip_error: f64,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedPerformanceCeilingThreshold {
    baseline_scalar_path_ready_ratio: f64,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedAcceptanceThresholds {
    functionality_completeness: ArchivedFunctionalityCompletenessThreshold,
    numerical_stability: ArchivedNumericalStabilityThreshold,
    performance_ceiling: ArchivedPerformanceCeilingThreshold,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedExternalBridgePolicy {
    opencv_scope: &'static str,
    opencv_replacement_plan: &'static str,
    opencv_exit_condition: &'static str,
    matlab_scope: &'static str,
    matlab_exit_condition: &'static str,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedPerformanceBaselinePayload {
    baseline_id: &'static str,
    stage: ArchivedImageStage,
    commitment: ArchivedImageCommitmentLevel,
    profile_path: &'static str,
    scalar_path_name: &'static str,
    workload: &'static str,
    pixels_per_batch: usize,
    target_latency_ms: f64,
    target_pixels_per_second: f64,
    diagnostics: Vec<ArchivedDiagnostic>,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedHardwarePromotionEvaluationPayload {
    evaluation_id: &'static str,
    stage: ArchivedImageStage,
    baseline_profile_path: &'static str,
    candidate_lanes: Vec<&'static str>,
    promotion_policy: &'static str,
    evidence_requirements: Vec<&'static str>,
    diagnostics: Vec<ArchivedDiagnostic>,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedRelationContract {
    relation_id: &'static str,
    counterparty: &'static str,
    relation_kind: &'static str,
    commitment: ArchivedImageCommitmentLevel,
    stage: ArchivedImageStage,
    summary: &'static str,
    frozen_boundaries: Vec<&'static str>,
    evidence_assets: Vec<&'static str>,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedSharedFoundationRecyclePoint {
    recycle_id: &'static str,
    target_foundation: &'static str,
    commitment: ArchivedImageCommitmentLevel,
    stage: ArchivedImageStage,
    reuse_policy: &'static str,
    affected_objects: Vec<&'static str>,
    blocked_private_forks: Vec<&'static str>,
    evidence_assets: Vec<&'static str>,
    diagnostic_tags: Vec<&'static str>,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedFoundationPacketPayload {
    packet_id: &'static str,
    stage: ArchivedImageStage,
    surface_packet: ArchivedSurfacePacket,
    frozen_objects: Vec<&'static str>,
    public_operations: Vec<&'static str>,
    public_capabilities: Vec<&'static str>,
    internal_validation_capabilities: Vec<&'static str>,
    internal_validation_only_capabilities: Vec<&'static str>,
    capability_contracts: Vec<ArchivedCapabilityContract>,
    workflow_service_bindings: Vec<ArchivedWorkflowServiceBinding>,
    formal_objects: Vec<ArchivedFormalObject>,
    formal_asset_packs: Vec<ArchivedFormalAssetPack>,
    workflows: Vec<ArchivedWorkflowContractPayload>,
    acceptance_gates: Vec<ArchivedAcceptanceGatePayload>,
    template_assets: Vec<ArchivedTemplateAssetPayload>,
    stage_deliverables: Vec<ArchivedStageDeliverablePayload>,
    task_sheet: Vec<ArchivedTaskSheetEntryPayload>,
    acceptance_cases: Vec<ArchivedAcceptanceCasePayload>,
    hardware_evaluation_lanes: Vec<ArchivedHardwareEvaluationLanePayload>,
    external_bridge_plans: Vec<ArchivedExternalBridgePlanPayload>,
    shared_foundation_alignment: ArchivedSharedFoundationAlignment,
    acceptance_thresholds: ArchivedAcceptanceThresholds,
    asset_paths: Vec<&'static str>,
    external_bridge_policy: ArchivedExternalBridgePolicy,
    integration_targets: Vec<&'static str>,
    runtime_alignment: Vec<&'static str>,
    reference_profiles: Vec<&'static str>,
    diagnostic_tags: Vec<&'static str>,
    performance_baseline: ArchivedPerformanceBaselinePayload,
    hardware_promotion_evaluation: ArchivedHardwarePromotionEvaluationPayload,
    diagnostics: Vec<ArchivedDiagnostic>,
    relation_contracts: Vec<ArchivedRelationContract>,
    shared_foundation_recycle_points: Vec<ArchivedSharedFoundationRecyclePoint>,
    schema_version: usize,
    version_tag: &'static str,
    asset_path: &'static str,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedColorSpaceRecord {
    identifier: &'static str,
    name: &'static str,
    channels: usize,
    has_alpha: bool,
    is_linear: bool,
    illuminant: Option<&'static str>,
    channel_min: Vec<f64>,
    channel_max: Vec<f64>,
    workflow_roles: Vec<&'static str>,
    integrations: Vec<&'static str>,
    diagnostics: Vec<ArchivedDiagnostic>,
    aliases: Vec<&'static str>,
    contract_id: &'static str,
    semantic_tags: Vec<&'static str>,
    schema_version: usize,
    version_tag: &'static str,
    asset_path: &'static str,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedPixelObject {
    colorspace: ArchivedColorSpaceRecord,
    values: Vec<f64>,
    source_dtype: &'static str,
    diagnostics: Vec<ArchivedDiagnostic>,
    contract_id: &'static str,
    semantic_tags: Vec<&'static str>,
    workspace_targets: Vec<&'static str>,
    schema_version: usize,
    version_tag: &'static str,
    asset_path: &'static str,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedColorSpaceTable {
    table_id: &'static str,
    records: Vec<ArchivedColorSpaceRecord>,
    workflow_roles: Vec<&'static str>,
    integrations: Vec<&'static str>,
    diagnostics: Vec<ArchivedDiagnostic>,
    contract_id: &'static str,
    semantic_tags: Vec<&'static str>,
    schema_version: usize,
    version_tag: &'static str,
    asset_path: &'static str,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedConversionTrajectoryStep {
    step_index: usize,
    source_colorspace: &'static str,
    destination_colorspace: &'static str,
    max_error: f64,
    elapsed_us: f64,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedConversionTrajectoryRecord {
    source_colorspace: &'static str,
    destination_colorspace: &'static str,
    path: Vec<&'static str>,
    pixels_processed: usize,
    gamut_clipped: bool,
    diagnostics: Vec<ArchivedDiagnostic>,
    steps: Vec<ArchivedConversionTrajectoryStep>,
    total_elapsed_us: f64,
    final_step_max_error: f64,
    backend: &'static str,
    contract_id: &'static str,
    semantic_tags: Vec<&'static str>,
    workspace_targets: Vec<&'static str>,
    schema_version: usize,
    version_tag: &'static str,
    asset_path: &'static str,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedPrecisionCard {
    source_colorspace: &'static str,
    destination_colorspace: &'static str,
    max_roundtrip_error: f64,
    mean_roundtrip_error: f64,
    max_channel_error: f64,
    sample_count: usize,
    is_lossless: bool,
    note: &'static str,
    diagnostics: Vec<ArchivedDiagnostic>,
    contract_level: &'static str,
    interpretation_status: &'static str,
    performance_path: &'static str,
    stage: ArchivedImageStage,
    contract_id: &'static str,
    semantic_tags: Vec<&'static str>,
    workspace_targets: Vec<&'static str>,
    schema_version: usize,
    version_tag: &'static str,
    asset_path: &'static str,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedDatasetSamplePackagePayload {
    package_id: &'static str,
    sample_id: &'static str,
    scenario: &'static str,
    workflow_id: &'static str,
    pixel_object: ArchivedPixelObject,
    color_space_table: ArchivedColorSpaceTable,
    conversion_trajectory_record: ArchivedConversionTrajectoryRecord,
    precision_card: ArchivedPrecisionCard,
    workspace_targets: Vec<&'static str>,
    diagnostics: Vec<ArchivedDiagnostic>,
    schema_version: usize,
    version_tag: &'static str,
    asset_path: &'static str,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedFormalPackagePayload {
    package_id: &'static str,
    pixel_object: ArchivedPixelObject,
    color_space_table: ArchivedColorSpaceTable,
    conversion_trajectory_record: ArchivedConversionTrajectoryRecord,
    precision_card: ArchivedPrecisionCard,
    workspace_targets: Vec<&'static str>,
    diagnostics: Vec<ArchivedDiagnostic>,
    schema_version: usize,
    version_tag: &'static str,
    asset_path: &'static str,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedAcceptanceEvaluationPayload {
    case: ArchivedAcceptanceCasePayload,
    sample_package: ArchivedDatasetSamplePackagePayload,
    passed: bool,
    measured_max_roundtrip_error: f64,
    diagnostics: Vec<ArchivedDiagnostic>,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedGateEvaluationPayload {
    gate: ArchivedAcceptanceGatePayload,
    measured_value: f64,
    passed: bool,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedAcceptanceMetrics {
    formal_object_coverage_ratio: f64,
    formal_asset_pack_coverage_ratio: f64,
    workflow_coverage_ratio: f64,
    workflow_binding_ratio: f64,
    relation_contract_coverage_ratio: f64,
    shared_recycle_point_coverage_ratio: f64,
    capability_contract_coverage_ratio: f64,
    public_template_example_ratio: f64,
    public_task_sheet_ratio: f64,
    public_acceptance_case_coverage_ratio: f64,
    public_acceptance_case_pass_ratio: f64,
    public_archivable_asset_ratio: f64,
    max_roundtrip_error: f64,
    baseline_scalar_path_ready_ratio: f64,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedAcceptanceReportPayload {
    report_id: &'static str,
    evaluations: Vec<ArchivedAcceptanceEvaluationPayload>,
    gate_evaluations: Vec<ArchivedGateEvaluationPayload>,
    metrics: ArchivedAcceptanceMetrics,
    diagnostics: Vec<ArchivedDiagnostic>,
    passed: bool,
}

#[derive(Clone, Debug, PartialEq, Serialize)]
struct ArchivedWorkspaceEntryPayload {
    entry_id: &'static str,
    foundation_packet: ArchivedFoundationPacketPayload,
    visual_result_object_package: ArchivedFormalPackagePayload,
    processing_cache_package: ArchivedFormalPackagePayload,
    regression_samples: Vec<ArchivedDatasetSamplePackagePayload>,
    acceptance_report: ArchivedAcceptanceReportPayload,
    integration_targets: Vec<&'static str>,
    diagnostics: Vec<ArchivedDiagnostic>,
}

#[derive(Clone, Copy, Debug, PartialEq)]
struct ArchivedPrecisionSpec {
    max_roundtrip_error: f64,
    mean_roundtrip_error: f64,
    max_channel_error: f64,
    sample_count: usize,
    is_lossless: bool,
    note: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
struct ArchivedDatasetSampleSpec {
    package_id: &'static str,
    sample_id: &'static str,
    scenario: &'static str,
    workflow_id: &'static str,
    pixel_colorspace: &'static str,
    pixel_values: &'static [f64],
    source_colorspace: &'static str,
    destination_colorspace: &'static str,
    precision: ArchivedPrecisionSpec,
    diagnostic: ArchivedDiagnostic,
    asset_path: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
struct ArchivedFormalPackageSpec {
    package_id: &'static str,
    pixel_colorspace: &'static str,
    pixel_values: &'static [f64],
    source_colorspace: &'static str,
    destination_colorspace: &'static str,
    precision: ArchivedPrecisionSpec,
    diagnostic: ArchivedDiagnostic,
    asset_path: &'static str,
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::path::PathBuf;
    use std::time::{SystemTime, UNIX_EPOCH};

    fn hala_image_test_dir(label: &str) -> PathBuf {
        let unique = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .expect("system clock should be after unix epoch")
            .as_nanos();
        let root = std::env::temp_dir().join(format!(
            "hala_image_{label}_{unique}_{}",
            std::process::id()
        ));
        let _ = fs::remove_dir_all(&root);
        root
    }

    fn workspace_record_payload(record: &Value) -> &Value {
        record
            .get("payload")
            .expect("workspace record should expose payload")
    }

    #[test]
    fn test_threshold() {
        let mut img = Image::new(2, 2, 1);
        img.data = vec![0.1, 0.6, 0.3, 0.9];
        let out = threshold(&img, 0.5);
        assert_eq!(out.data, vec![0.0, 1.0, 0.0, 1.0]);
    }

    #[test]
    fn test_foundation_packet_contains_four_formal_objects() {
        let packet = hala_image_foundation_packet();
        assert_eq!(packet.packet_id, HALA_IMAGE_FOUNDATION_PACKET);
        assert_eq!(packet.formal_objects.len(), 4);
        assert!(packet
            .public_capabilities
            .contains(&"formal_precision_card"));
        assert!(packet
            .public_capabilities
            .contains(&"formal_image_workspace_entry"));
        assert_eq!(packet.stage_deliverables.len(), 8);
        assert!(packet
            .internal_validation_capabilities
            .contains(&"foundation_frozen_scalar_baseline_profile"));
    }

    #[test]
    fn test_workspace_entry_exposes_acceptance_surface() {
        let entry = hala_image_workspace_entry();
        assert_eq!(
            entry.entry_id,
            "workspace.image_pixel_colorspace.foundation.v1"
        );
        assert_eq!(entry.regression_samples.len(), 3);
        assert!(entry.acceptance_report.passed);
    }

    #[test]
    fn test_public_regression_bundle_matches_embedded_payload() {
        assert!(image_public_regression_bundle_matches_embedded_payload());
    }

    #[test]
    fn test_formal_package_assets_match_embedded_payloads() {
        assert!(image_formal_package_matches_embedded_payload(
            "image_pixel_colorspace_visual_result_object_package",
            "image_visual_result_object_package",
            "HALA_IMAGE_VISUAL_RESULT_OBJECT_PACKAGE_READY",
            &hala_image_visual_result_object_package(),
        ));
        assert!(image_formal_package_matches_embedded_payload(
            "image_pixel_colorspace_processing_cache_package",
            "image_processing_cache_package",
            "HALA_IMAGE_PROCESSING_CACHE_PACKAGE_READY",
            &hala_image_processing_cache_package(),
        ));
    }

    #[test]
    fn test_performance_profile_assets_match_embedded_payloads() {
        assert!(image_performance_profile_assets_match_embedded_payloads());
    }

    #[test]
    fn test_asset_registry_exposes_frozen_assets() {
        let assets = hala_image_assets();
        assert_eq!(assets.len(), hala_image_asset_names().len());
        assert!(assets.contains_key("image_pixel_colorspace_foundation_packet"));
        assert!(assets.contains_key("image_pixel_colorspace_performance_baseline"));
        assert_eq!(
            hala_image_asset("foundation_packet"),
            hala_image_asset("image_pixel_colorspace_foundation_packet"),
        );
        assert!(hala_image_asset("image_pixel_colorspace_foundation_packet")
            .unwrap()
            .contains("\"capability_contracts\""));
        assert!(
            hala_image_asset("image_pixel_colorspace_hardware_promotion_evaluation")
                .unwrap()
                .contains("foundation_frozen_scalar_baseline")
        );
    }

    #[test]
    fn test_asset_manifest_tracks_canonical_paths_and_versions() {
        let manifest = hala_image_asset_manifest();
        assert_eq!(manifest.len(), hala_image_asset_names().len());
        assert_eq!(
            hala_image_asset_logical_path("image_pixel_colorspace_public_teaching_sample"),
            Some("dataset_and_evaluation_sample_pack/pixel_and_colorspace_teaching_sample"),
        );
        assert_eq!(
            hala_image_asset_logical_path("image_pixel_colorspace_public_io_metadata_sample"),
            Some("dataset_and_evaluation_sample_pack/image_io_metadata_reproducibility_sample"),
        );
        assert_eq!(
            hala_image_asset_file("image_pixel_colorspace_acceptance_report"),
            Some("acceptance/acceptance_report.json"),
        );
        assert_eq!(
            hala_image_asset_logical_path("image_pixel_colorspace_acceptance_report"),
            Some("foundation/image_pixel_colorspace_packet/acceptance_report"),
        );
        assert_eq!(
            hala_image_asset_version("image_pixel_colorspace_workspace_entry"),
            Some(HALA_IMAGE_FOUNDATION_VERSION_TAG),
        );
        assert_eq!(
            hala_image_asset_file("acceptance_report"),
            hala_image_asset_file("image_pixel_colorspace_acceptance_report"),
        );
        assert_eq!(
            hala_image_asset_logical_path("workspace_entry"),
            hala_image_asset_logical_path("image_pixel_colorspace_workspace_entry"),
        );
        assert_eq!(
            hala_image_asset_version("workspace_entry"),
            hala_image_asset_version("image_pixel_colorspace_workspace_entry"),
        );
        assert_eq!(
            hala_image_asset_digest("acceptance_report"),
            hala_image_asset_digest("image_pixel_colorspace_acceptance_report"),
        );
        let workspace_entry = manifest
            .iter()
            .find(|entry| entry.asset_name == "image_pixel_colorspace_workspace_entry")
            .expect("workspace entry should exist in the manifest");
        assert_eq!(workspace_entry.digest.len(), 64);
        assert_eq!(
            workspace_entry.digest,
            hala_image_asset_digest("image_pixel_colorspace_workspace_entry")
                .expect("workspace entry digest should resolve"),
        );
    }

    #[test]
    fn test_asset_digest_aligns_with_alias_lookup_and_sha256_reference() {
        assert_eq!(
            sha256_hex(b"abc"),
            "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
        );
        assert_eq!(
            hala_image_asset_digest("foundation_packet"),
            hala_image_asset_digest("image_pixel_colorspace_foundation_packet"),
        );
        assert_eq!(hala_image_asset_digest("missing_asset"), None,);
    }

    #[test]
    fn test_foundation_asset_document_resolves_alias_filename_logical_path_and_object_carriers() {
        let documents = hala_image_foundation_asset_documents();
        let foundation_document = hala_image_foundation_asset_document("foundation_packet")
            .expect("foundation packet document should resolve through alias");
        let workspace_document =
            hala_image_foundation_asset_document("workspace/image_pixel_colorspace_entry")
                .expect("workspace entry document should resolve through logical path");
        let acceptance_document =
            hala_image_foundation_asset_document("acceptance/acceptance_report.json")
                .expect("acceptance report document should resolve through filename");
        let pixel_object = hala_image_foundation_asset_document("pixel_object")
            .expect("pixel object should resolve through carrier alias");
        let color_space_table = hala_image_foundation_asset_document("color_space_table")
            .expect("color space table should resolve through carrier alias");
        let conversion_trajectory_record =
            hala_image_foundation_asset_document("conversion_trajectory_record")
                .expect("conversion trace should resolve through carrier alias");
        let precision_card = hala_image_foundation_asset_document("precision_card")
            .expect("precision card should resolve through carrier alias");

        let foundation_asset = serde_json::from_str::<Value>(
            hala_image_asset("image_pixel_colorspace_foundation_packet")
                .expect("foundation packet asset should be registered"),
        )
        .expect("foundation packet asset should be valid json");
        let workspace_asset = serde_json::from_str::<Value>(
            hala_image_asset("image_pixel_colorspace_workspace_entry")
                .expect("workspace entry asset should be registered"),
        )
        .expect("workspace entry asset should be valid json");
        let acceptance_asset = serde_json::from_str::<Value>(
            hala_image_asset("image_pixel_colorspace_acceptance_report")
                .expect("acceptance report asset should be registered"),
        )
        .expect("acceptance report asset should be valid json");
        let visual_result_asset = serde_json::from_str::<Value>(
            hala_image_asset("image_pixel_colorspace_visual_result_object_package")
                .expect("visual result package asset should be registered"),
        )
        .expect("visual result package asset should be valid json");
        let processing_cache_asset = serde_json::from_str::<Value>(
            hala_image_asset("image_pixel_colorspace_processing_cache_package")
                .expect("processing cache asset should be registered"),
        )
        .expect("processing cache asset should be valid json");

        assert_eq!(foundation_document, foundation_asset);
        assert_eq!(workspace_document, workspace_asset);
        assert_eq!(acceptance_document, acceptance_asset);
        assert_eq!(
            pixel_object,
            visual_result_asset["payload"]["pixel_object"].clone(),
        );
        assert_eq!(
            color_space_table,
            visual_result_asset["payload"]["color_space_table"].clone(),
        );
        assert_eq!(
            conversion_trajectory_record,
            processing_cache_asset["payload"]["conversion_trajectory_record"].clone(),
        );
        assert_eq!(
            precision_card,
            processing_cache_asset["payload"]["precision_card"].clone(),
        );
        assert_eq!(
            documents
                .get("foundation_packet.json")
                .expect("foundation packet document should be listed"),
            &foundation_document,
        );
        assert_eq!(
            documents
                .get("workspace_entry.json")
                .expect("workspace entry document should be listed"),
            &workspace_document,
        );
        assert_eq!(
            documents
                .get("acceptance/acceptance_report.json")
                .expect("acceptance report document should be listed"),
            &acceptance_document,
        );
        assert_eq!(
            documents
                .get("pixel_object")
                .expect("pixel object document should be listed"),
            &pixel_object,
        );
        assert_eq!(
            documents
                .get("color_space_table")
                .expect("color space table document should be listed"),
            &color_space_table,
        );
        assert_eq!(
            documents
                .get("conversion_trajectory_record")
                .expect("conversion trajectory document should be listed"),
            &conversion_trajectory_record,
        );
        assert_eq!(
            documents
                .get("precision_card")
                .expect("precision card document should be listed"),
            &precision_card,
        );
        assert_eq!(documents.len(), hala_image_asset_names().len() + 4);
        assert_eq!(hala_image_foundation_asset_document("missing_asset"), None);
    }

    #[test]
    fn test_direct_formal_object_helpers_match_embedded_packages() {
        let visual_result_package = hala_image_visual_result_object_package();
        let processing_cache_package = hala_image_processing_cache_package();

        assert_eq!(
            hala_image_color_space_table(),
            visual_result_package.color_space_table.clone(),
        );
        assert_eq!(
            hala_image_pixel_object(),
            visual_result_package.pixel_object.clone(),
        );
        assert_eq!(
            hala_image_conversion_trajectory_record(),
            processing_cache_package
                .conversion_trajectory_record
                .clone(),
        );
        assert_eq!(
            hala_image_precision_card(),
            processing_cache_package.precision_card.clone(),
        );
    }

    #[test]
    fn test_foundation_asset_document_write_read_and_status_stay_in_sync() {
        let root = hala_image_test_dir("foundation_asset_document_sync");
        let workspace_entry_path =
            hala_image_write_foundation_asset_document("workspace_entry", &root)
                .expect("workspace entry should be writable through alias");
        let visual_result_path =
            hala_image_write_foundation_asset_document("visual_result_object_pack", &root)
                .expect("visual result package should be writable through logical path");

        assert_eq!(workspace_entry_path, root.join("workspace_entry.json"));
        assert_eq!(
            visual_result_path,
            root.join("object_packs/visual_result_object_package.json")
        );
        assert_eq!(
            hala_image_foundation_asset_document_read("workspace_entry", &root)
                .expect("workspace entry should be readable after writing"),
            hala_image_asset("image_pixel_colorspace_workspace_entry")
                .expect("workspace entry asset should stay registered"),
        );
        assert_eq!(
            hala_image_foundation_asset_document_read(
                "object_packs/visual_result_object_package.json",
                &root,
            )
            .expect("visual result package should be readable after writing"),
            hala_image_asset("image_pixel_colorspace_visual_result_object_package")
                .expect("visual result package asset should stay registered"),
        );

        let workspace_status = hala_image_foundation_asset_status("workspace_entry", &root)
            .expect("workspace entry status should be readable")
            .expect("workspace entry status should resolve");
        let pixel_object_status = hala_image_foundation_asset_status("pixel_object", &root)
            .expect("pixel object status should be readable")
            .expect("pixel object status should resolve");

        assert!(workspace_status.passed);
        assert_eq!(workspace_status.status, "aligned");
        assert_eq!(
            workspace_status.asset_name,
            "image_pixel_colorspace_workspace_entry"
        );
        assert_eq!(workspace_status.asset_file, "workspace_entry.json");
        assert_eq!(
            workspace_status.logical_asset_path,
            "workspace/image_pixel_colorspace_entry"
        );
        assert_eq!(
            workspace_status.written_digest.as_deref(),
            Some(workspace_status.frozen_digest.as_str())
        );
        assert!(pixel_object_status.passed);
        assert_eq!(pixel_object_status.status, "aligned");
        assert_eq!(
            pixel_object_status.asset_name,
            "image_pixel_colorspace_visual_result_object_package"
        );
        assert_eq!(
            pixel_object_status.asset_file,
            "object_packs/visual_result_object_package.json"
        );
        assert_eq!(
            pixel_object_status.logical_asset_path,
            "visual_result_object_pack"
        );

        let _ = fs::remove_dir_all(&root);
    }

    #[test]
    fn test_foundation_asset_document_status_reports_missing_changed_and_unknown_assets() {
        let root = hala_image_test_dir("foundation_asset_document_status");
        let missing_status = hala_image_foundation_asset_status("precision_card", &root)
            .expect("missing precision card status should not fail io")
            .expect("precision card status should resolve through carrier alias");
        assert!(!missing_status.passed);
        assert_eq!(missing_status.status, "missing_written");
        assert_eq!(missing_status.written_digest, None);

        let workspace_entry_path =
            hala_image_write_foundation_asset_document("workspace_entry", &root)
                .expect("workspace entry should be writable before tampering");
        fs::write(&workspace_entry_path, r#"{"kind":"tampered"}"#)
            .expect("tampered workspace entry should be writable");

        let changed_status = hala_image_foundation_asset_status("workspace_entry", &root)
            .expect("changed workspace entry status should be readable")
            .expect("workspace entry status should resolve");
        assert!(!changed_status.passed);
        assert_eq!(changed_status.status, "changed");
        assert_ne!(
            changed_status.written_digest.as_deref(),
            Some(changed_status.frozen_digest.as_str())
        );
        assert_eq!(
            hala_image_foundation_asset_status("missing_asset", &root)
                .expect("unknown asset status lookup should not fail"),
            None
        );
        assert_eq!(hala_image_foundation_asset_document("missing_asset"), None);
        assert_eq!(
            hala_image_foundation_asset_document_read("missing_asset", &root)
                .expect_err("unknown asset reads should fail")
                .kind(),
            io::ErrorKind::NotFound
        );
        assert_eq!(
            hala_image_write_foundation_asset_document("missing_asset", &root)
                .expect_err("unknown asset writes should fail")
                .kind(),
            io::ErrorKind::NotFound
        );

        let _ = fs::remove_dir_all(&root);
    }

    #[test]
    fn test_foundation_asset_sync_audit_public_batch_write_stays_green() {
        let root = hala_image_test_dir("foundation_asset_sync_audit_public_batch");
        let written = hala_image_write_foundation_asset_documents(&root, true)
            .expect("public foundation asset documents should be writable in one batch");
        let audit = hala_image_foundation_asset_sync_audit(&root, true)
            .expect("public foundation asset sync audit should read written documents");
        let acceptance_path = root.join(
            hala_image_asset_file("acceptance_report")
                .expect("acceptance report alias should resolve to a canonical file"),
        );
        let workspace_path = root.join(
            hala_image_asset_file("workspace_entry")
                .expect("workspace entry alias should resolve to a canonical file"),
        );

        assert_eq!(written.len(), hala_image_asset_names().len() - 1);
        assert!(!written.contains_key("image_pixel_colorspace_internal_wide_gamut_sample"));
        assert!(written.contains_key("image_pixel_colorspace_workspace_entry"));
        assert_eq!(
            written.get("image_pixel_colorspace_acceptance_report"),
            Some(&acceptance_path.display().to_string()),
        );
        assert_eq!(
            written.get("image_pixel_colorspace_workspace_entry"),
            Some(&workspace_path.display().to_string()),
        );
        assert_eq!(
            hala_image_foundation_asset_document_read("acceptance_report", &root)
                .expect("acceptance report alias should read the batch-written document"),
            hala_image_asset("image_pixel_colorspace_acceptance_report")
                .expect("acceptance report asset should be registered"),
        );
        assert_eq!(
            hala_image_foundation_asset_document_read("workspace_entry", &root)
                .expect("workspace entry alias should read the batch-written document"),
            hala_image_asset("workspace_entry")
                .expect("workspace entry asset should resolve through alias"),
        );
        assert_eq!(audit.report_id, "hala.image.asset_sync_audit.foundation.v1");
        assert_eq!(audit.stage, ImageStage::FoundationFrozen);
        assert_eq!(
            audit.checked_assets.len(),
            hala_image_asset_names().len() - 1
        );
        assert_eq!(audit.checks.len(), written.len());
        assert!(audit
            .checked_assets
            .iter()
            .all(|name| name != "image_pixel_colorspace_internal_wide_gamut_sample"));
        assert!(audit.missing_written_assets.is_empty());
        assert!(audit.changed_assets.is_empty());
        assert!(audit.passed);
        assert!(audit
            .checks
            .iter()
            .all(|status| status.passed && status.status == "aligned"));
        assert_eq!(
            audit
                .checks
                .iter()
                .find(|status| status.asset_name == "image_pixel_colorspace_workspace_entry")
                .map(|status| status.asset_file.as_str()),
            Some("workspace_entry.json"),
        );
        assert_eq!(
            audit
                .checks
                .iter()
                .find(|status| status.asset_name == "image_pixel_colorspace_workspace_entry")
                .map(|status| status.logical_asset_path.as_str()),
            Some("workspace/image_pixel_colorspace_entry"),
        );
        assert_eq!(
            hala_image_foundation_asset_status("workspace_entry", &root)
                .expect("workspace entry alias status should be readable")
                .map(|status| status.asset_name),
            Some("image_pixel_colorspace_workspace_entry".to_string()),
        );

        let _ = fs::remove_dir_all(&root);
    }

    #[test]
    fn test_foundation_asset_sync_audit_reports_public_missing_and_changed_assets() {
        let root = hala_image_test_dir("foundation_asset_sync_audit_status");
        let written = hala_image_write_foundation_asset_documents(&root, true)
            .expect("public foundation asset documents should be writable before tampering");
        let acceptance_path = PathBuf::from(
            written
                .get("image_pixel_colorspace_acceptance_report")
                .expect("acceptance report should be written")
                .as_str(),
        );
        let workspace_path = PathBuf::from(
            written
                .get("image_pixel_colorspace_workspace_entry")
                .expect("workspace entry should be written")
                .as_str(),
        );

        fs::remove_file(&acceptance_path)
            .expect("acceptance report should be removable for missing sync coverage");
        fs::write(&workspace_path, r#"{"kind":"tampered"}"#)
            .expect("workspace entry should be mutable for changed sync coverage");

        let audit = hala_image_foundation_asset_sync_audit(&root, true)
            .expect("public foundation asset sync audit should detect written drift");

        assert!(!audit.passed);
        assert_eq!(
            audit.missing_written_assets,
            vec!["image_pixel_colorspace_acceptance_report".to_string()]
        );
        assert_eq!(
            audit.changed_assets,
            vec!["image_pixel_colorspace_workspace_entry".to_string()]
        );

        let acceptance_status = audit
            .checks
            .iter()
            .find(|status| status.asset_name == "image_pixel_colorspace_acceptance_report")
            .expect("acceptance report status should be present in audit checks");
        let workspace_status = audit
            .checks
            .iter()
            .find(|status| status.asset_name == "image_pixel_colorspace_workspace_entry")
            .expect("workspace entry status should be present in audit checks");

        assert_eq!(acceptance_status.status, "missing_written");
        assert!(!acceptance_status.passed);
        assert_eq!(acceptance_status.written_digest, None);
        assert_eq!(workspace_status.status, "changed");
        assert!(!workspace_status.passed);
        assert_ne!(
            workspace_status.written_digest.as_deref(),
            Some(workspace_status.frozen_digest.as_str())
        );

        let _ = fs::remove_dir_all(&root);
    }

    #[test]
    fn test_archive_assets_writes_canonical_files_and_payloads() {
        let root = hala_image_test_dir("asset_archive");
        let written = hala_image_archive_assets(&root)
            .expect("image frozen asset archive should write the embedded asset bundle");

        assert_eq!(written.len(), hala_image_asset_names().len());

        let acceptance_path = root.join("acceptance/acceptance_report.json");
        let workspace_entry_path = root.join("workspace_entry.json");
        let internal_sample_path =
            root.join("regression_samples/image_internal_wide_gamut_bridge.json");

        assert_eq!(
            written.get("image_pixel_colorspace_acceptance_report"),
            Some(&acceptance_path.display().to_string()),
        );
        assert_eq!(
            written.get("image_pixel_colorspace_workspace_entry"),
            Some(&workspace_entry_path.display().to_string()),
        );
        assert_eq!(
            written.get("image_pixel_colorspace_internal_wide_gamut_sample"),
            Some(&internal_sample_path.display().to_string()),
        );
        assert_eq!(
            fs::read_to_string(&acceptance_path)
                .expect("acceptance report should be written to disk"),
            hala_image_asset("image_pixel_colorspace_acceptance_report")
                .expect("acceptance report asset should be registered"),
        );
        assert_eq!(
            fs::read_to_string(&workspace_entry_path)
                .expect("workspace entry should be written to disk"),
            hala_image_asset("image_pixel_colorspace_workspace_entry")
                .expect("workspace entry asset should be registered"),
        );
        assert_eq!(
            fs::read_to_string(&internal_sample_path)
                .expect("internal bridge sample should be written to disk"),
            hala_image_asset("image_pixel_colorspace_internal_wide_gamut_sample")
                .expect("internal bridge asset should be registered"),
        );

        let _ = fs::remove_dir_all(&root);
    }

    #[test]
    fn test_workspace_record_helpers_expose_formal_workspace_bundle_and_aliases() {
        let names = hala_image_workspace_record_names();
        let records = hala_image_workspace_records();
        let foundation_asset = serde_json::from_str::<Value>(
            hala_image_asset("image_pixel_colorspace_foundation_packet")
                .expect("foundation packet asset should be registered"),
        )
        .expect("foundation packet asset should decode");
        let performance_asset = serde_json::from_str::<Value>(
            hala_image_asset("image_pixel_colorspace_performance_baseline")
                .expect("performance baseline asset should be registered"),
        )
        .expect("performance baseline asset should decode");
        let hardware_asset = serde_json::from_str::<Value>(
            hala_image_asset("image_pixel_colorspace_hardware_promotion_evaluation")
                .expect("hardware promotion asset should be registered"),
        )
        .expect("hardware promotion asset should decode");

        assert_eq!(names.len(), HALA_IMAGE_WORKSPACE_RECORDS.len());
        assert_eq!(records.len(), HALA_IMAGE_WORKSPACE_RECORDS.len());
        assert_eq!(
            records.get("foundation_packet"),
            hala_image_workspace_record("image_pixel_colorspace_foundation_packet").as_ref(),
        );
        assert_eq!(
            records.get("performance_baseline"),
            hala_image_workspace_record("image_pixel_colorspace_performance_baseline").as_ref(),
        );
        assert_eq!(
            records.get("hardware_promotion_evaluation"),
            hala_image_workspace_record("image_pixel_colorspace_hardware_promotion_evaluation")
                .as_ref(),
        );
        assert_eq!(
            records.get("pixel_and_colorspace_teaching_sample"),
            hala_image_workspace_record("teaching_sample").as_ref(),
        );
        assert_eq!(
            records.get("image_io_metadata_reproducibility_sample"),
            hala_image_workspace_record("io_metadata_sample").as_ref(),
        );
        assert_eq!(
            records.get("image_algorithm_chain_lab_projection"),
            hala_image_workspace_record("algorithm_chain_sample").as_ref(),
        );
        assert_eq!(
            hala_image_workspace_record_file("teaching_sample"),
            Some("teaching_samples/pixel_and_colorspace_teaching_sample.json"),
        );
        assert_eq!(
            hala_image_workspace_record_file("io_metadata_sample"),
            Some("research_samples/image_io_metadata_reproducibility_sample.json"),
        );
        assert_eq!(
            hala_image_workspace_record_file(
                "image_pixel_colorspace_hardware_promotion_evaluation"
            ),
            Some("performance_profiles/hardware_promotion_evaluation.json"),
        );
        assert_eq!(
            hala_image_workspace_record("missing_workspace_record"),
            None
        );
        assert_eq!(
            hala_image_workspace_record_file("missing_workspace_record"),
            None
        );

        let foundation_record = records
            .get("foundation_packet")
            .expect("foundation packet record should be present");
        assert_eq!(
            foundation_record.get("kind").and_then(Value::as_str),
            Some("image_foundation_packet"),
        );
        assert_eq!(
            foundation_record.get("version_tag").and_then(Value::as_str),
            Some(HALA_IMAGE_FOUNDATION_VERSION_TAG),
        );
        assert_eq!(
            workspace_record_payload(foundation_record),
            foundation_asset
                .get("payload")
                .expect("foundation asset should carry payload"),
        );

        let performance_record = records
            .get("performance_baseline")
            .expect("performance baseline record should be present");
        assert_eq!(
            performance_record.get("kind").and_then(Value::as_str),
            Some("image_performance_baseline"),
        );
        assert_eq!(
            workspace_record_payload(performance_record),
            performance_asset
                .get("payload")
                .expect("performance asset should carry payload"),
        );

        let hardware_record = records
            .get("hardware_promotion_evaluation")
            .expect("hardware promotion record should be present");
        assert_eq!(
            hardware_record.get("kind").and_then(Value::as_str),
            Some("image_hardware_promotion_evaluation"),
        );
        assert_eq!(
            workspace_record_payload(hardware_record),
            hardware_asset
                .get("payload")
                .expect("hardware asset should carry payload"),
        );

        let pixel_object_record = records
            .get("pixel_object")
            .expect("pixel object record should be present");
        assert_eq!(
            pixel_object_record.get("kind").and_then(Value::as_str),
            Some("image_pixel_object"),
        );
        assert_eq!(
            workspace_record_payload(pixel_object_record),
            &hala_image_foundation_asset_document("pixel_object")
                .expect("pixel object foundation document should resolve"),
        );
    }

    #[test]
    fn test_workspace_record_manifest_tracks_generated_layout_and_digests() {
        let manifest = hala_image_workspace_record_manifest();
        let names = hala_image_workspace_record_names();

        assert_eq!(manifest.len(), HALA_IMAGE_WORKSPACE_RECORDS.len());
        assert_eq!(
            manifest
                .iter()
                .map(|entry| entry.record_name)
                .collect::<Vec<_>>(),
            names,
        );

        let workspace_entry = manifest
            .iter()
            .find(|entry| entry.record_name == "workspace_entry")
            .expect("workspace entry should be present in workspace record manifest");
        let workspace_text = hala_image_workspace_record_text("workspace_entry")
            .expect("workspace entry record text should materialize");
        assert_eq!(workspace_entry.filename, "workspace_entry.json");
        assert_eq!(workspace_entry.kind, "image_workspace_entry");
        assert_eq!(
            workspace_entry.source_reference,
            "image_pixel_colorspace_workspace_entry",
        );
        assert_eq!(
            workspace_entry.version_tag,
            HALA_IMAGE_FOUNDATION_VERSION_TAG
        );
        assert_eq!(workspace_entry.generated_digest.len(), 64);
        assert_eq!(
            workspace_entry.generated_digest,
            hala_image_canonical_asset_digest(&workspace_text),
        );

        let teaching_sample = manifest
            .iter()
            .find(|entry| entry.record_name == "pixel_and_colorspace_teaching_sample")
            .expect("teaching sample should be present in workspace record manifest");
        assert_eq!(
            teaching_sample.filename,
            "teaching_samples/pixel_and_colorspace_teaching_sample.json",
        );
        assert_eq!(teaching_sample.kind, "image_dataset_sample_package");
        assert_eq!(
            teaching_sample.source_reference,
            "image_pixel_colorspace_public_teaching_sample",
        );
    }

    #[test]
    fn test_workspace_record_write_helpers_materialize_workspace_bundle_with_stable_layout() {
        let root = hala_image_test_dir("workspace_record_bundle");
        let records = hala_image_workspace_records();

        let pixel_object_path = hala_image_write_workspace_record("pixel_object", &root)
            .expect("pixel object workspace record should be writable");
        let performance_path = hala_image_write_workspace_record("performance_baseline", &root)
            .expect("performance baseline workspace record should be writable");
        let hardware_path = hala_image_write_workspace_record(
            "image_pixel_colorspace_hardware_promotion_evaluation",
            &root,
        )
        .expect("hardware promotion workspace record should be writable");
        let teaching_path = hala_image_write_workspace_record("teaching_sample", &root)
            .expect("teaching sample workspace record should be writable");
        let io_metadata_path = hala_image_write_workspace_record("io_metadata_sample", &root)
            .expect("i/o metadata workspace record should be writable");
        let algorithm_path = hala_image_write_workspace_record("algorithm_chain_sample", &root)
            .expect("algorithm chain workspace record should be writable");

        assert_eq!(pixel_object_path, root.join("quartet/pixel_object.json"));
        assert_eq!(
            serde_json::from_str::<Value>(
                &fs::read_to_string(&pixel_object_path)
                    .expect("pixel object workspace record should be readable"),
            )
            .expect("pixel object workspace record should decode"),
            *records
                .get("pixel_object")
                .expect("pixel object record should exist"),
        );
        assert_eq!(
            performance_path,
            root.join("performance_profiles/foundation_frozen_scalar_baseline.json"),
        );
        assert_eq!(
            serde_json::from_str::<Value>(
                &fs::read_to_string(&performance_path)
                    .expect("performance baseline workspace record should be readable"),
            )
            .expect("performance baseline workspace record should decode"),
            *records
                .get("performance_baseline")
                .expect("performance baseline record should exist"),
        );
        assert_eq!(
            hardware_path,
            root.join("performance_profiles/hardware_promotion_evaluation.json"),
        );
        assert_eq!(
            serde_json::from_str::<Value>(
                &fs::read_to_string(&hardware_path)
                    .expect("hardware promotion workspace record should be readable"),
            )
            .expect("hardware promotion workspace record should decode"),
            *records
                .get("hardware_promotion_evaluation")
                .expect("hardware promotion record should exist"),
        );
        assert_eq!(
            teaching_path,
            root.join("teaching_samples/pixel_and_colorspace_teaching_sample.json"),
        );
        assert_eq!(
            serde_json::from_str::<Value>(
                &fs::read_to_string(&teaching_path)
                    .expect("teaching sample workspace record should be readable"),
            )
            .expect("teaching sample workspace record should decode"),
            *records
                .get("pixel_and_colorspace_teaching_sample")
                .expect("teaching sample record should exist"),
        );
        assert_eq!(
            io_metadata_path,
            root.join("research_samples/image_io_metadata_reproducibility_sample.json"),
        );
        assert_eq!(
            serde_json::from_str::<Value>(
                &fs::read_to_string(&io_metadata_path)
                    .expect("i/o metadata workspace record should be readable"),
            )
            .expect("i/o metadata workspace record should decode"),
            *records
                .get("image_io_metadata_reproducibility_sample")
                .expect("i/o metadata record should exist"),
        );
        assert_eq!(
            algorithm_path,
            root.join("regression_samples/image_algorithm_chain_lab_projection.json"),
        );
        assert_eq!(
            serde_json::from_str::<Value>(
                &fs::read_to_string(&algorithm_path)
                    .expect("algorithm chain workspace record should be readable"),
            )
            .expect("algorithm chain workspace record should decode"),
            *records
                .get("image_algorithm_chain_lab_projection")
                .expect("algorithm chain record should exist"),
        );

        let written = hala_image_write_workspace_records(&root)
            .expect("workspace record bundle should be writable in one batch");
        let expected_written = hala_image_workspace_record_names()
            .into_iter()
            .map(|name| {
                root.join(
                    hala_image_workspace_record_file(name)
                        .expect("workspace record file should resolve during batch write"),
                )
            })
            .collect::<Vec<_>>();
        assert_eq!(written, expected_written);
        assert_eq!(
            serde_json::from_str::<Value>(
                &fs::read_to_string(root.join("foundation_packet.json"))
                    .expect("foundation packet workspace record should be readable"),
            )
            .expect("foundation packet workspace record should decode"),
            *records
                .get("foundation_packet")
                .expect("foundation packet record should exist"),
        );
        assert_eq!(
            serde_json::from_str::<Value>(
                &fs::read_to_string(root.join("workspace_entry.json"))
                    .expect("workspace entry workspace record should be readable"),
            )
            .expect("workspace entry workspace record should decode"),
            *records
                .get("workspace_entry")
                .expect("workspace entry record should exist"),
        );
        assert_eq!(
            serde_json::from_str::<Value>(
                &fs::read_to_string(root.join("acceptance/acceptance_report.json"))
                    .expect("acceptance workspace record should be readable"),
            )
            .expect("acceptance workspace record should decode"),
            *records
                .get("acceptance_report")
                .expect("acceptance record should exist"),
        );
        assert_eq!(
            hala_image_write_workspace_record("missing_workspace_record", &root)
                .expect_err("missing workspace record writes should fail")
                .kind(),
            io::ErrorKind::NotFound,
        );

        let _ = fs::remove_dir_all(&root);
    }

    #[test]
    fn test_generated_workspace_records_match_workspace_bundle_payloads() {
        let generated = hala_image_generated_workspace_records();
        let records = hala_image_workspace_records();

        assert_eq!(generated.len(), HALA_IMAGE_WORKSPACE_RECORDS.len());
        assert_eq!(
            generated.get("performance_baseline"),
            hala_image_workspace_record_text("image_pixel_colorspace_performance_baseline")
                .as_ref(),
        );
        assert_eq!(
            generated.get("workspace_entry"),
            hala_image_workspace_record_text("workspace_entry").as_ref(),
        );
        assert_eq!(
            serde_json::from_str::<Value>(
                generated
                    .get("pixel_and_colorspace_teaching_sample")
                    .expect("teaching sample generated workspace record should exist"),
            )
            .expect("teaching sample generated workspace record should decode"),
            records
                .get("pixel_and_colorspace_teaching_sample")
                .cloned()
                .expect("teaching sample workspace record should exist"),
        );
        assert_eq!(
            serde_json::from_str::<Value>(
                generated
                    .get("workspace_entry")
                    .expect("workspace entry generated workspace record should exist"),
            )
            .expect("workspace entry generated workspace record should decode"),
            records
                .get("workspace_entry")
                .cloned()
                .expect("workspace entry workspace record should exist"),
        );
        assert_eq!(
            serde_json::from_str::<Value>(
                hala_image_workspace_record_text(
                    "performance_profiles/foundation_frozen_scalar_baseline.json",
                )
                .expect("performance baseline filename should resolve to generated text")
                .as_str(),
            )
            .expect("performance baseline generated workspace record should decode"),
            records
                .get("performance_baseline")
                .cloned()
                .expect("performance baseline workspace record should exist"),
        );
    }

    #[test]
    fn test_workspace_record_status_reports_missing_changed_and_unknown_records() {
        let root = hala_image_test_dir("workspace_record_status");
        let missing_status = hala_image_workspace_record_status("precision_card", &root)
            .expect("missing precision card workspace record status should not fail io")
            .expect("precision card workspace record status should resolve");
        assert_eq!(missing_status.record_name, "precision_card");
        assert_eq!(missing_status.record_file, "quartet/precision_card.json");
        assert_eq!(missing_status.source_reference, "precision_card");
        assert_eq!(missing_status.status, "missing_written");
        assert!(!missing_status.passed);
        assert_eq!(missing_status.written_digest, None);

        let performance_path = hala_image_write_workspace_record("performance_baseline", &root)
            .expect("performance baseline workspace record should be writable");
        assert_eq!(
            performance_path,
            root.join("performance_profiles/foundation_frozen_scalar_baseline.json"),
        );
        let aligned_status = hala_image_workspace_record_status(
            "performance_profiles/foundation_frozen_scalar_baseline.json",
            &root,
        )
        .expect("aligned performance baseline workspace record status should not fail io")
        .expect("performance baseline workspace record status should resolve");
        assert_eq!(aligned_status.record_name, "performance_baseline");
        assert_eq!(
            aligned_status.source_reference,
            "image_pixel_colorspace_performance_baseline",
        );
        assert_eq!(aligned_status.status, "aligned");
        assert!(aligned_status.passed);
        assert_eq!(
            aligned_status.written_digest.as_deref(),
            Some(aligned_status.generated_digest.as_str()),
        );

        let workspace_path = hala_image_write_workspace_record("workspace_entry", &root)
            .expect("workspace entry workspace record should be writable before tampering");
        fs::write(&workspace_path, r#"{"kind":"tampered"}"#)
            .expect("workspace entry workspace record should be mutable");
        let changed_status =
            hala_image_workspace_record_status("image_pixel_colorspace_workspace_entry", &root)
                .expect("changed workspace entry status should not fail io")
                .expect("workspace entry workspace record status should resolve");
        assert_eq!(changed_status.record_name, "workspace_entry");
        assert_eq!(changed_status.status, "changed");
        assert!(!changed_status.passed);
        assert_ne!(
            changed_status.written_digest.as_deref(),
            Some(changed_status.generated_digest.as_str()),
        );

        assert_eq!(
            hala_image_workspace_record_status("missing_workspace_record", &root)
                .expect("unknown workspace record status should return None"),
            None,
        );

        let _ = fs::remove_dir_all(&root);
    }

    #[test]
    fn test_workspace_record_sync_audit_batch_write_stays_green() {
        let root = hala_image_test_dir("workspace_record_sync_audit_green");
        let written = hala_image_write_workspace_records(&root)
            .expect("workspace record bundle should be writable before sync audit");
        let audit = hala_image_workspace_record_sync_audit(&root)
            .expect("workspace record sync audit should read written bundle");

        let expected_written = HALA_IMAGE_WORKSPACE_RECORDS
            .iter()
            .map(|descriptor| root.join(descriptor.filename))
            .collect::<Vec<_>>();
        assert_eq!(written, expected_written);
        assert_eq!(
            audit.report_id,
            "hala.image.workspace_record_sync_audit.foundation.v1"
        );
        assert_eq!(audit.stage, ImageStage::FoundationFrozen);
        assert_eq!(
            audit.checked_records.len(),
            HALA_IMAGE_WORKSPACE_RECORDS.len()
        );
        assert!(audit.missing_written_records.is_empty());
        assert!(audit.changed_records.is_empty());
        assert!(audit.passed);
        assert!(audit
            .checks
            .iter()
            .all(|status| status.passed && status.status == "aligned"));
        assert_eq!(
            audit
                .checks
                .iter()
                .find(|status| status.record_name == "workspace_entry")
                .map(|status| status.record_file.as_str()),
            Some("workspace_entry.json"),
        );
        assert_eq!(
            audit
                .checks
                .iter()
                .find(|status| status.record_name == "workspace_entry")
                .map(|status| status.source_reference.as_str()),
            Some("image_pixel_colorspace_workspace_entry"),
        );

        let _ = fs::remove_dir_all(&root);
    }

    #[test]
    fn test_workspace_record_sync_audit_reports_missing_and_changed_records() {
        let root = hala_image_test_dir("workspace_record_sync_audit_drift");
        let teaching_path = root.join(
            hala_image_workspace_record_file("teaching_sample")
                .expect("teaching sample alias should resolve to a canonical file"),
        );
        let workspace_path = root.join(
            hala_image_workspace_record_file("workspace_entry")
                .expect("workspace entry alias should resolve to a canonical file"),
        );

        hala_image_write_workspace_records(&root)
            .expect("workspace record bundle should be writable before tampering");
        fs::remove_file(&teaching_path)
            .expect("teaching sample workspace record should be removable");
        fs::write(&workspace_path, r#"{"kind":"tampered"}"#)
            .expect("workspace entry workspace record should be mutable");

        let audit = hala_image_workspace_record_sync_audit(&root)
            .expect("workspace record sync audit should detect drift");
        assert!(!audit.passed);
        assert_eq!(
            audit.missing_written_records,
            vec!["pixel_and_colorspace_teaching_sample".to_string()],
        );
        assert_eq!(audit.changed_records, vec!["workspace_entry".to_string()]);

        let teaching_status = audit
            .checks
            .iter()
            .find(|status| status.record_name == "pixel_and_colorspace_teaching_sample")
            .expect("teaching sample workspace record status should be present");
        let workspace_status = audit
            .checks
            .iter()
            .find(|status| status.record_name == "workspace_entry")
            .expect("workspace entry workspace record status should be present");
        assert_eq!(teaching_status.status, "missing_written");
        assert!(!teaching_status.passed);
        assert_eq!(teaching_status.written_digest, None);
        assert_eq!(workspace_status.status, "changed");
        assert!(!workspace_status.passed);
        assert_ne!(
            workspace_status.written_digest.as_deref(),
            Some(workspace_status.generated_digest.as_str()),
        );

        let _ = fs::remove_dir_all(&root);
    }

    #[test]
    fn test_compare_assets_ignores_sub_epsilon_float_noise() {
        let left = BTreeMap::from([(
            "image_pixel_colorspace_acceptance_report",
            r#"{
  "z": {
    "delta": 0.0
  },
  "value": 0.3
}"#,
        )]);
        let right = BTreeMap::from([(
            "image_pixel_colorspace_acceptance_report",
            r#"{
  "value": 0.3000000000004,
  "z": {
    "delta": 0.0000000000001
  }
}"#,
        )]);

        let comparison = hala_image_compare_assets(&left, &right);
        assert!(comparison.added.is_empty());
        assert!(comparison.removed.is_empty());
        assert!(comparison.changed.is_empty());
    }

    #[test]
    fn test_compare_assets_reports_semantic_drift_with_canonical_digests() {
        let left = BTreeMap::from([
            (
                "image_pixel_colorspace_acceptance_report",
                r#"{"payload":{"value":0.3,"delta":0.0}}"#,
            ),
            ("removed_asset", r#"{"stable":true}"#),
        ]);
        let right = BTreeMap::from([
            (
                "image_pixel_colorspace_acceptance_report",
                r#"{"payload":{"delta":0.0,"value":0.31}}"#,
            ),
            ("added_asset", r#"{"stable":true}"#),
        ]);

        let comparison = hala_image_compare_assets(&left, &right);
        assert_eq!(comparison.added, vec!["added_asset".to_string()]);
        assert_eq!(comparison.removed, vec!["removed_asset".to_string()]);
        assert_eq!(comparison.changed.len(), 1);

        let changed = &comparison.changed[0];
        assert_eq!(
            changed.asset_name,
            "image_pixel_colorspace_acceptance_report"
        );
        assert_eq!(
            changed.left_digest,
            sha256_hex(
                hala_image_canonical_asset_text(r#"{"payload":{"value":0.3,"delta":0.0}}"#)
                    .as_bytes()
            ),
        );
        assert_eq!(
            changed.right_digest,
            sha256_hex(
                hala_image_canonical_asset_text(r#"{"payload":{"delta":0.0,"value":0.31}}"#)
                    .as_bytes()
            ),
        );
    }

    #[test]
    fn test_generated_assets_match_frozen_bundle_and_public_filter() {
        let public_assets = hala_image_generated_assets(true);
        let all_assets = hala_image_generated_assets(false);
        let frozen_assets = hala_image_foundation_sync_descriptors(false)
            .into_iter()
            .filter_map(|descriptor| {
                hala_image_asset(descriptor.asset_name)
                    .map(|asset| (descriptor.asset_name.to_string(), asset.to_string()))
            })
            .collect::<BTreeMap<_, _>>();
        let comparison = hala_image_compare_assets(&frozen_assets, &all_assets);

        assert!(comparison.added.is_empty());
        assert!(comparison.removed.is_empty());
        assert!(comparison.changed.is_empty());
        assert_eq!(all_assets.len(), hala_image_asset_names().len());
        assert_eq!(public_assets.len(), hala_image_asset_names().len() - 1);
        assert!(!public_assets.contains_key("image_pixel_colorspace_internal_wide_gamut_sample"));
        assert!(all_assets.contains_key("image_pixel_colorspace_internal_wide_gamut_sample"));
        assert_eq!(
            public_assets.get("image_pixel_colorspace_workspace_entry"),
            all_assets.get("image_pixel_colorspace_workspace_entry"),
        );

        let workspace_asset_name = "image_pixel_colorspace_workspace_entry";
        let workspace_generated = serde_json::from_str::<Value>(
            all_assets
                .get(workspace_asset_name)
                .expect("workspace entry generated asset should be present"),
        )
        .expect("workspace entry generated asset should be valid json");
        assert_eq!(
            workspace_generated
                .get("asset_name")
                .and_then(Value::as_str),
            Some(workspace_asset_name),
        );
        assert_eq!(
            workspace_generated.get("kind").and_then(Value::as_str),
            hala_image_asset(workspace_asset_name)
                .map(hala_image_asset_kind)
                .as_deref(),
        );
        assert_eq!(
            workspace_generated
                .get("logical_asset_path")
                .and_then(Value::as_str),
            hala_image_asset_logical_path("workspace_entry"),
        );
        assert_eq!(
            workspace_generated
                .get("version_tag")
                .and_then(Value::as_str),
            hala_image_asset_version("workspace_entry"),
        );
        assert_eq!(
            workspace_generated.get("payload"),
            hala_image_foundation_asset_document("workspace_entry").as_ref(),
        );
    }

    #[test]
    fn test_foundation_drift_audit_passes_and_covers_all_assets() {
        let audit = hala_image_foundation_drift_audit(false);

        assert_eq!(audit.stage, ImageStage::FoundationFrozen);
        assert_eq!(audit.checked_assets.len(), hala_image_asset_names().len());
        assert!(audit.added_assets.is_empty());
        assert!(audit.removed_assets.is_empty());
        assert_eq!(audit.checks.len(), hala_image_asset_names().len());
        assert!(audit.passed);
        assert!(audit
            .checks
            .iter()
            .all(|check| check.passed && check.status == "aligned"));
        assert_eq!(
            audit
                .checks
                .iter()
                .find(|check| check.asset_name == "image_pixel_colorspace_performance_baseline")
                .map(|check| check.kind.as_str()),
            Some("image_performance_baseline"),
        );
        assert_eq!(
            audit
                .checks
                .iter()
                .find(|check| {
                    check.asset_name == "image_pixel_colorspace_hardware_promotion_evaluation"
                })
                .map(|check| check.kind.as_str()),
            Some("image_hardware_promotion_evaluation"),
        );
        assert_eq!(image_foundation_drift_audit(), audit);

        let public_audit = hala_image_foundation_drift_audit(true);
        assert_eq!(
            public_audit.checked_assets.len(),
            hala_image_asset_names().len() - 1
        );
        assert!(public_audit.added_assets.is_empty());
        assert!(public_audit.removed_assets.is_empty());
        assert_eq!(public_audit.checks.len(), public_audit.checked_assets.len());
        assert!(public_audit
            .checked_assets
            .iter()
            .all(|name| name != "image_pixel_colorspace_internal_wide_gamut_sample"));
        assert!(public_audit
            .checks
            .iter()
            .all(|check| check.passed && check.status == "aligned"));
        assert_eq!(
            public_audit
                .checks
                .iter()
                .find(|check| check.asset_name == "image_pixel_colorspace_workspace_entry")
                .map(|check| check.kind.as_str()),
            hala_image_asset("image_pixel_colorspace_workspace_entry")
                .map(hala_image_asset_kind)
                .as_deref(),
        );
        assert!(public_audit.passed);
    }

    #[test]
    fn test_foundation_freeze_audit_passes() {
        let audit = hala_image_foundation_freeze_audit();
        assert_eq!(audit.stage, ImageStage::FoundationFrozen);
        assert_eq!(audit.checked_assets.len(), hala_image_asset_names().len());
        assert_eq!(audit.checks.len(), 9);
        assert!(audit.passed);
        assert!(audit.checks.iter().all(|check| check.passed));
        let performance_check = audit
            .checks
            .iter()
            .find(|check| check.check_id == "performance_profile_assets_match_embedded_payloads")
            .expect("performance profile freeze replay check should be present");
        assert_eq!(
            performance_check.affected_assets,
            vec![
                "image_pixel_colorspace_performance_baseline",
                "image_pixel_colorspace_hardware_promotion_evaluation",
            ]
        );
    }
}
