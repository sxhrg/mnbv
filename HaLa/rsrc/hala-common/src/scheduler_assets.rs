use std::cmp::Reverse;
use std::collections::{BTreeMap, BTreeSet};
use std::ffi::{CStr, CString};
use std::fmt::Write as _;
use std::fs;
use std::io;
use std::path::{Path, PathBuf};

use crate::error::{invalid_argument, null_pointer, HalaResult};
use crate::ffi::{
    hala_sched_first_usable_readiness_report_format, hala_sched_first_usable_readiness_report_get,
    hala_sched_first_usable_readiness_report_t, hala_sched_foundation_integrity_report_format,
    hala_sched_foundation_integrity_report_get, hala_sched_foundation_integrity_report_t,
    hala_sched_foundation_is_consistent, hala_sched_foundation_packet_format,
    hala_sched_foundation_packet_get, hala_sched_hardware_evaluation_lane_at,
    hala_sched_hardware_evaluation_lane_count, hala_sched_integration_target_at,
    hala_sched_integration_target_count, hala_sched_reference_profile_at,
    hala_sched_reference_profile_count, hala_sched_role_target_at, hala_sched_role_target_count,
    hala_sched_runtime_archive_count, hala_sched_runtime_archive_name_at,
    hala_sched_workflow_bundle_count, hala_sched_workflow_bundle_format,
    hala_sched_workflow_bundle_name_at, hala_sched_workspace_entry_format,
    hala_sched_workspace_entry_get, HALA_ERR_ALLOC, HALA_ERR_DEVICE, HALA_ERR_INVALID_ARG,
    HALA_ERR_NOT_IMPLEMENTED, HALA_ERR_NULL_PTR, HALA_OK,
};
use hala_runtime::{ErrorCode, RuntimeError};
use libc::c_char;

pub const TASK_GRAPH_DEFINITION_SPEC_JSON: &str =
    include_str!("../../../src/hala/parallel/assets/task_graph_definition_spec.json");
pub const THREAD_POOL_CONFIG_TEMPLATES_JSON: &str =
    include_str!("../../../src/hala/parallel/assets/thread_pool_config_templates.json");
pub const DEVICE_CAPABILITY_CATALOG_TEMPLATE_JSON: &str =
    include_str!("../../../src/hala/parallel/assets/device_capability_catalog_template.json");
pub const DEVICE_TOPOLOGY_SNAPSHOT_TEMPLATE_JSON: &str =
    include_str!("../../../src/hala/parallel/assets/device_topology_snapshot_template.json");
pub const GPU_JOB_TICKET_TEMPLATE_JSON: &str =
    include_str!("../../../src/hala/parallel/assets/gpu_job_ticket_template.json");
pub const OPERATOR_PROMOTION_LIST_JSON: &str =
    include_str!("../../../src/hala/parallel/assets/operator_promotion_list.json");
pub const SCHEDULER_WORKSPACE_ENTRY_JSON: &str =
    include_str!("../../../src/hala/parallel/assets/scheduler_workspace_entry.json");
pub const SCHEDULER_ACCEPTANCE_GATES_JSON: &str =
    include_str!("../../../src/hala/parallel/assets/scheduler_acceptance_gates.json");
pub const SCHEDULER_ACCEPTANCE_SAMPLES_JSON: &str =
    include_str!("../../../src/hala/parallel/assets/scheduler_acceptance_samples.json");
pub const SCHEDULER_FOUNDATION_FREEZE_MANIFEST_JSON: &str =
    include_str!("../../../src/hala/parallel/assets/scheduler_foundation_freeze_manifest.json");
pub const SCHEDULER_FOUNDATION_PACKET_JSON: &str =
    include_str!("../../../src/hala/parallel/assets/scheduler_foundation_packet.json");

const HALA_SCHED_NATIVE_TEXT_CAPACITY: usize = 1024 * 1024;

fn hala_scheduler_native_status_error(operation: &'static str, status: i32) -> RuntimeError {
    let code = match status {
        HALA_ERR_NULL_PTR => ErrorCode::InvalidState,
        HALA_ERR_ALLOC => ErrorCode::OutOfMemory,
        HALA_ERR_INVALID_ARG => ErrorCode::InvalidArgument,
        HALA_ERR_NOT_IMPLEMENTED => ErrorCode::UnsupportedOperation,
        _ => ErrorCode::RuntimeFault,
    };

    RuntimeError::new(code, "native scheduler call failed")
        .with_context("operation", operation)
        .with_context("status", status.to_string())
}

fn hala_scheduler_native_text(
    operation: &'static str,
    mut invoke: impl FnMut(*mut c_char, i32, *mut i32) -> i32,
) -> HalaResult<String> {
    let mut buffer = vec![0 as c_char; HALA_SCHED_NATIVE_TEXT_CAPACITY];
    let mut written = 0i32;
    let status = invoke(
        buffer.as_mut_ptr(),
        i32::try_from(buffer.len()).expect("scheduler text buffer should fit in i32"),
        &mut written,
    );
    if status != HALA_OK {
        return Err(hala_scheduler_native_status_error(operation, status));
    }

    let text = unsafe { CStr::from_ptr(buffer.as_ptr()) }
        .to_string_lossy()
        .into_owned();
    Ok(text)
}

fn hala_scheduler_native_name(name: &str, operation: &'static str) -> HalaResult<CString> {
    CString::new(name).map_err(|_| {
        invalid_argument(format!(
            "{operation} requires a workflow name without interior NUL bytes"
        ))
    })
}

fn hala_scheduler_native_decode_string(
    value: *const c_char,
    operation: &'static str,
) -> HalaResult<String> {
    if value.is_null() {
        return Err(null_pointer(operation));
    }
    Ok(unsafe { CStr::from_ptr(value) }
        .to_string_lossy()
        .into_owned())
}

fn hala_scheduler_native_string_values(
    count: usize,
    at: unsafe extern "C" fn(usize) -> *const c_char,
    operation: &'static str,
) -> HalaResult<Vec<String>> {
    let mut values = Vec::with_capacity(count);

    for index in 0..count {
        values.push(hala_scheduler_native_decode_string(
            unsafe { at(index) },
            operation,
        )?);
    }

    Ok(values)
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct SchedulerAssetManifestEntry {
    pub asset_name: &'static str,
    pub version: &'static str,
    pub sha256: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct SchedulerFormalObject {
    pub object_name: String,
    pub object_type: String,
    pub asset_name: String,
    pub asset_path: String,
    pub commitment: String,
    pub required_by_workflows: Vec<String>,
    pub integration_targets: Vec<String>,
    pub version: String,
    pub digest: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct SchedulerFoundationIntegrityReport {
    pub passes: bool,
    pub issues: Vec<String>,
    pub checked_workflows: Vec<String>,
    pub checked_template_count: usize,
    pub checked_device_capability_count: usize,
    pub required_static_objects: Vec<String>,
    pub required_runtime_objects: Vec<String>,
    pub formal_object_count: usize,
    pub runtime_archive_count: usize,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct SchedulerStageDeliverable {
    pub deliverable_id: String,
    pub category: String,
    pub asset_path: String,
    pub stage: String,
    pub commitment: String,
    pub audience: Vec<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct SchedulerCapabilityCommitment {
    pub capability_id: String,
    pub commitment: String,
    pub stage: String,
    pub promotion_stage: String,
    pub related_objects: Vec<String>,
    pub related_workflows: Vec<String>,
    pub entry_criteria: Vec<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct SchedulerExternalBridge {
    pub bridge_id: String,
    pub upstream: String,
    pub scope: String,
    pub commitment: String,
    pub replacement_plan: String,
    pub exit_condition: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct SchedulerCoordinationContract {
    pub contract_id: String,
    pub counterpart: String,
    pub relationship: String,
    pub frozen_assets: Vec<String>,
    pub exit_condition: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct SchedulerSharedFoundationRecoveryPoint {
    pub scheduler_surface: String,
    pub shared_foundation: String,
    pub freeze_rule: String,
    pub exit_condition: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct SchedulerWorkspaceRoute {
    pub route_id: String,
    pub target: String,
    pub source: String,
    pub object_types: Vec<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct SchedulerPhaseProgressionStep {
    pub stage: String,
    pub focus: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct SchedulerFirstUsableReadinessReport {
    pub packet_id: String,
    pub current_stage: String,
    pub target_stage: String,
    pub target_stage_focus: String,
    pub status: String,
    pub foundation_integrity_passes: bool,
    pub acceptance_all_passed: bool,
    pub public_capability_count: usize,
    pub internal_validation_capability_count: usize,
    pub deliverable_count: usize,
    pub external_bridge_count: usize,
    pub integration_target_count: usize,
    pub reference_profile_count: usize,
    pub hardware_evaluation_lane_count: usize,
    pub pending_promotion_capability_ids: Vec<String>,
    pub blocking_bridge_ids: Vec<String>,
    pub missing_delivery_categories: Vec<String>,
    pub blocking_reasons: Vec<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct SchedulerAssetDiffEntry {
    pub asset_name: String,
    pub left_digest: String,
    pub right_digest: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct SchedulerAssetComparison {
    pub added: Vec<String>,
    pub removed: Vec<String>,
    pub changed: Vec<SchedulerAssetDiffEntry>,
}

fn hala_scheduler_asset_file(name: &str) -> Option<&'static str> {
    match name {
        "task_graph_definition_spec" => Some("task_graph_definition_spec.json"),
        "thread_pool_config_templates" => Some("thread_pool_config_templates.json"),
        "device_capability_catalog_template" => Some("device_capability_catalog_template.json"),
        "device_topology_snapshot_template" => Some("device_topology_snapshot_template.json"),
        "gpu_job_ticket_template" => Some("gpu_job_ticket_template.json"),
        "operator_promotion_list" => Some("operator_promotion_list.json"),
        "scheduler_workspace_entry" => Some("scheduler_workspace_entry.json"),
        "scheduler_acceptance_gates" => Some("scheduler_acceptance_gates.json"),
        "scheduler_acceptance_samples" => Some("scheduler_acceptance_samples.json"),
        "scheduler_foundation_freeze_manifest" => Some("scheduler_foundation_freeze_manifest.json"),
        "scheduler_foundation_packet" => Some("scheduler_foundation_packet.json"),
        _ => None,
    }
}

fn hala_scheduler_json_string_field(text: &'static str, field: &str) -> Option<&'static str> {
    let needle = format!("\"{}\":", field);
    let start = text.find(&needle)?;
    let rest = &text[start + needle.len()..];
    let first_quote = rest.find('"')?;
    let after_quote = &rest[first_quote + 1..];
    let end_quote = after_quote.find('"')?;
    Some(&after_quote[..end_quote])
}

fn hala_scheduler_invalid_data(message: &'static str) -> io::Error {
    io::Error::new(io::ErrorKind::InvalidData, message)
}

fn hala_scheduler_sha256_hex(text: &str) -> String {
    const INITIAL: [u32; 8] = [
        0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab,
        0x5be0cd19,
    ];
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

    fn rotr(value: u32, bits: u32) -> u32 {
        (value >> bits) | (value << (32 - bits))
    }

    let mut state = INITIAL;
    let mut data = text.as_bytes().to_vec();
    let bit_len = (data.len() as u64) * 8;

    data.push(0x80);
    while (data.len() % 64) != 56 {
        data.push(0);
    }
    data.extend_from_slice(&bit_len.to_be_bytes());

    for chunk in data.chunks_exact(64) {
        let mut schedule = [0u32; 64];
        let mut index = 0usize;
        while index < 16 {
            let base = index * 4;
            schedule[index] = u32::from_be_bytes([
                chunk[base],
                chunk[base + 1],
                chunk[base + 2],
                chunk[base + 3],
            ]);
            index += 1;
        }
        while index < 64 {
            let s0 = rotr(schedule[index - 15], 7)
                ^ rotr(schedule[index - 15], 18)
                ^ (schedule[index - 15] >> 3);
            let s1 = rotr(schedule[index - 2], 17)
                ^ rotr(schedule[index - 2], 19)
                ^ (schedule[index - 2] >> 10);
            schedule[index] = schedule[index - 16]
                .wrapping_add(s0)
                .wrapping_add(schedule[index - 7])
                .wrapping_add(s1);
            index += 1;
        }

        let mut a = state[0];
        let mut b = state[1];
        let mut c = state[2];
        let mut d = state[3];
        let mut e = state[4];
        let mut f = state[5];
        let mut g = state[6];
        let mut h = state[7];

        index = 0;
        while index < 64 {
            let sum1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            let choose = (e & f) ^ ((!e) & g);
            let temp1 = h
                .wrapping_add(sum1)
                .wrapping_add(choose)
                .wrapping_add(K[index])
                .wrapping_add(schedule[index]);
            let sum0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            let majority = (a & b) ^ (a & c) ^ (b & c);
            let temp2 = sum0.wrapping_add(majority);

            h = g;
            g = f;
            f = e;
            e = d.wrapping_add(temp1);
            d = c;
            c = b;
            b = a;
            a = temp1.wrapping_add(temp2);
            index += 1;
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

fn hala_scheduler_skip_ws(bytes: &[u8], mut index: usize) -> usize {
    while index < bytes.len() && bytes[index].is_ascii_whitespace() {
        index += 1;
    }
    index
}

fn hala_scheduler_extract_balanced_range(
    text: &str,
    start: usize,
    open: u8,
    close: u8,
) -> Option<(usize, usize)> {
    let bytes = text.as_bytes();
    let mut index = start;
    let mut depth = 0usize;
    let mut in_string = false;
    let mut escaped = false;

    if start >= bytes.len() || bytes[start] != open {
        return None;
    }

    while index < bytes.len() {
        let byte = bytes[index];
        if in_string {
            if escaped {
                escaped = false;
            } else if byte == b'\\' {
                escaped = true;
            } else if byte == b'"' {
                in_string = false;
            }
            index += 1;
            continue;
        }

        if byte == b'"' {
            in_string = true;
        } else if byte == open {
            depth += 1;
        } else if byte == close {
            depth -= 1;
            if depth == 0 {
                return Some((start, index + 1));
            }
        }
        index += 1;
    }
    None
}

fn hala_scheduler_parse_json_string(bytes: &[u8], mut index: usize) -> Option<(String, usize)> {
    let mut value = String::new();
    let mut escaped = false;

    if index >= bytes.len() || bytes[index] != b'"' {
        return None;
    }
    index += 1;

    while index < bytes.len() {
        let byte = bytes[index];
        if escaped {
            match byte {
                b'"' => value.push('"'),
                b'\\' => value.push('\\'),
                b'/' => value.push('/'),
                b'b' => value.push('\u{0008}'),
                b'f' => value.push('\u{000c}'),
                b'n' => value.push('\n'),
                b'r' => value.push('\r'),
                b't' => value.push('\t'),
                b'u' => {
                    if index + 4 >= bytes.len() {
                        return None;
                    }
                    let hex = std::str::from_utf8(&bytes[index + 1..index + 5]).ok()?;
                    let codepoint = u16::from_str_radix(hex, 16).ok()?;
                    value.push(char::from_u32(u32::from(codepoint))?);
                    index += 4;
                }
                _ => return None,
            }
            escaped = false;
            index += 1;
            continue;
        }

        if byte == b'\\' {
            escaped = true;
            index += 1;
            continue;
        }
        if byte == b'"' {
            return Some((value, index + 1));
        }

        value.push(byte as char);
        index += 1;
    }
    None
}

fn hala_scheduler_json_string_field_owned(text: &str, field: &str) -> Option<String> {
    let needle = format!("\"{}\"", field);
    let mut search_from = 0usize;

    while search_from < text.len() {
        let relative = text[search_from..].find(&needle)?;
        let key_start = search_from + relative + needle.len();
        let bytes = text.as_bytes();
        let mut index = hala_scheduler_skip_ws(bytes, key_start);

        if index >= bytes.len() || bytes[index] != b':' {
            search_from = key_start;
            continue;
        }
        index = hala_scheduler_skip_ws(bytes, index + 1);
        return hala_scheduler_parse_json_string(bytes, index).map(|(value, _)| value);
    }
    None
}

fn hala_scheduler_extract_named_array<'a>(text: &'a str, field: &str) -> Option<&'a str> {
    let needle = format!("\"{}\"", field);
    let start = text.find(&needle)?;
    let bytes = text.as_bytes();
    let mut index = start + needle.len();

    while index < bytes.len() && bytes[index] != b'[' {
        index += 1;
    }
    let (array_start, array_end) = hala_scheduler_extract_balanced_range(text, index, b'[', b']')?;
    Some(&text[array_start..array_end])
}

fn hala_scheduler_json_array_objects<'a>(text: &'a str) -> Vec<&'a str> {
    let bytes = text.as_bytes();
    let mut objects = Vec::new();
    let mut index = 1usize;

    while index + 1 < bytes.len() {
        index = hala_scheduler_skip_ws(bytes, index);
        if index + 1 >= bytes.len() {
            break;
        }
        if bytes[index] == b',' {
            index += 1;
            continue;
        }
        if bytes[index] != b'{' {
            break;
        }
        if let Some((start, end)) = hala_scheduler_extract_balanced_range(text, index, b'{', b'}') {
            objects.push(&text[start..end]);
            index = end;
            continue;
        }
        break;
    }

    objects
}

fn hala_scheduler_json_string_array_field(text: &str, field: &str) -> Option<Vec<String>> {
    let array = hala_scheduler_extract_named_array(text, field)?;
    let bytes = array.as_bytes();
    let mut values = Vec::new();
    let mut index = 1usize;

    while index + 1 < bytes.len() {
        index = hala_scheduler_skip_ws(bytes, index);
        if index + 1 >= bytes.len() {
            break;
        }
        if bytes[index] == b',' {
            index += 1;
            continue;
        }
        if bytes[index] != b'"' {
            break;
        }
        let (value, next_index) = hala_scheduler_parse_json_string(bytes, index)?;
        values.push(value);
        index = next_index;
    }

    Some(values)
}

fn hala_scheduler_array_object_names(
    text: &str,
    array_field: &str,
    name_field: &str,
) -> Vec<String> {
    match hala_scheduler_extract_named_array(text, array_field) {
        Some(array_text) => hala_scheduler_json_array_objects(array_text)
            .into_iter()
            .filter_map(|object_text| {
                hala_scheduler_json_string_field_owned(object_text, name_field)
            })
            .collect(),
        None => Vec::new(),
    }
}

fn hala_scheduler_find_object_in_array(
    text: &str,
    array_field: &str,
    match_field: &str,
    match_value: &str,
) -> Option<String> {
    let array_text = hala_scheduler_extract_named_array(text, array_field)?;

    for object_text in hala_scheduler_json_array_objects(array_text) {
        if hala_scheduler_json_string_field_owned(object_text, match_field).as_deref()
            == Some(match_value)
        {
            return Some(object_text.to_string());
        }
    }
    None
}

fn hala_scheduler_json_escape(text: &str) -> String {
    let mut escaped = String::new();

    for ch in text.chars() {
        match ch {
            '"' => escaped.push_str("\\\""),
            '\\' => escaped.push_str("\\\\"),
            '\n' => escaped.push_str("\\n"),
            '\r' => escaped.push_str("\\r"),
            '\t' => escaped.push_str("\\t"),
            ch if ch.is_control() => {
                let _ = write!(&mut escaped, "\\u{:04x}", ch as u32);
            }
            ch => escaped.push(ch),
        }
    }

    escaped
}

fn hala_scheduler_extract_named_value<'a>(text: &'a str, field: &str) -> Option<&'a str> {
    let needle = format!("\"{}\"", field);
    let bytes = text.as_bytes();
    let mut search_from = 0usize;

    while search_from < text.len() {
        let relative = text[search_from..].find(&needle)?;
        let key_start = search_from + relative + needle.len();
        let mut index = hala_scheduler_skip_ws(bytes, key_start);

        if index >= bytes.len() || bytes[index] != b':' {
            search_from = key_start;
            continue;
        }
        index = hala_scheduler_skip_ws(bytes, index + 1);
        if index >= bytes.len() {
            return None;
        }

        return match bytes[index] {
            b'{' => hala_scheduler_extract_balanced_range(text, index, b'{', b'}')
                .map(|(start, end)| &text[start..end]),
            b'[' => hala_scheduler_extract_balanced_range(text, index, b'[', b']')
                .map(|(start, end)| &text[start..end]),
            b'"' => {
                hala_scheduler_parse_json_string(bytes, index).map(|(_, end)| &text[index..end])
            }
            _ => {
                let mut end = index;
                while end < bytes.len()
                    && bytes[end] != b','
                    && bytes[end] != b'}'
                    && bytes[end] != b']'
                {
                    end += 1;
                }
                Some(text[index..end].trim())
            }
        };
    }

    None
}

fn hala_scheduler_extract_named_object<'a>(text: &'a str, field: &str) -> Option<&'a str> {
    let value = hala_scheduler_extract_named_value(text, field)?;
    if value.as_bytes().first().copied() == Some(b'{') {
        Some(value)
    } else {
        None
    }
}

fn hala_scheduler_json_string_array(text: &str) -> Option<Vec<String>> {
    let bytes = text.as_bytes();
    let mut values = Vec::new();
    let mut index = 1usize;

    while index + 1 < bytes.len() {
        index = hala_scheduler_skip_ws(bytes, index);
        if index + 1 >= bytes.len() {
            break;
        }
        if bytes[index] == b',' {
            index += 1;
            continue;
        }
        if bytes[index] != b'"' {
            break;
        }
        let (value, next_index) = hala_scheduler_parse_json_string(bytes, index)?;
        values.push(value);
        index = next_index;
    }

    Some(values)
}

fn hala_scheduler_json_u64_field(text: &str, field: &str) -> Option<u64> {
    hala_scheduler_extract_named_value(text, field)?
        .trim()
        .parse::<u64>()
        .ok()
}

fn hala_scheduler_json_usize_field(text: &str, field: &str) -> Option<usize> {
    hala_scheduler_extract_named_value(text, field)?
        .trim()
        .parse::<usize>()
        .ok()
}

fn hala_scheduler_json_u32_field(text: &str, field: &str) -> Option<u32> {
    hala_scheduler_extract_named_value(text, field)?
        .trim()
        .parse::<u32>()
        .ok()
}

fn hala_scheduler_json_f64_field(text: &str, field: &str) -> Option<f64> {
    hala_scheduler_extract_named_value(text, field)?
        .trim()
        .parse::<f64>()
        .ok()
}

fn hala_scheduler_json_optional_u32_field(text: &str, field: &str) -> Option<Option<u32>> {
    let value = hala_scheduler_extract_named_value(text, field)?.trim();
    if value == "null" {
        Some(None)
    } else {
        value.parse::<u32>().ok().map(Some)
    }
}

fn hala_scheduler_json_bool_field(text: &str, field: &str) -> Option<bool> {
    match hala_scheduler_extract_named_value(text, field)?.trim() {
        "true" => Some(true),
        "false" => Some(false),
        _ => None,
    }
}

fn hala_scheduler_json_bool_name(value: bool) -> &'static str {
    if value {
        "true"
    } else {
        "false"
    }
}

fn hala_scheduler_json_f64(value: f64) -> String {
    if !value.is_finite() {
        return "0.0".to_string();
    }
    if value.fract() == 0.0 {
        return format!("{value:.1}");
    }

    let mut text = format!("{value:.12}");
    while text.contains('.') && text.ends_with('0') {
        text.pop();
    }
    if text.ends_with('.') {
        text.push('0');
    }
    text
}

fn hala_scheduler_json_u64_array(values: &[u64]) -> String {
    let mut json = String::from("[");

    for (index, value) in values.iter().enumerate() {
        if index > 0 {
            json.push_str(", ");
        }
        let _ = write!(&mut json, "{value}");
    }

    json.push(']');
    json
}

fn hala_scheduler_json_string_array_json(values: &[String], indent: &str) -> String {
    if values.is_empty() {
        return "[]".to_string();
    }

    let mut json = String::from("[\n");
    for (index, value) in values.iter().enumerate() {
        if index > 0 {
            json.push_str(",\n");
        }
        let _ = write!(
            &mut json,
            "{}\"{}\"",
            indent,
            hala_scheduler_json_escape(value),
        );
    }
    json.push_str("\n");
    let close_indent = indent.strip_prefix("  ").unwrap_or("");
    json.push_str(close_indent);
    json.push(']');
    json
}

#[derive(Clone, Debug)]
struct SchedulerTaskAsset {
    task_id: u64,
    name: String,
    kind: String,
    executor: String,
    priority: u32,
    flags: Vec<String>,
    retry_budget: u32,
    estimated_cost_us: f64,
    memory_bytes_hint: f64,
    queue_hint: Option<u32>,
    affinity_group: Option<u32>,
    diagnostic_tag: String,
    user_tag: String,
}

#[derive(Clone, Debug)]
struct SchedulerDependencyAsset {
    from_task_id: u64,
    to_task_id: u64,
    kind: String,
    label: String,
}

#[derive(Clone, Debug)]
struct SchedulerExpectedSnapshot {
    task_count: usize,
    dependency_count: usize,
    max_dependency_depth: u32,
    critical_path_cost_us: f64,
    expected_trace_record_count: usize,
}

#[derive(Clone, Debug)]
struct SchedulerAcceptanceSampleAsset {
    sample_name: String,
    graph_id: u64,
    thread_pool_template: String,
    tasks: Vec<SchedulerTaskAsset>,
    dependencies: Vec<SchedulerDependencyAsset>,
    expected_snapshot: SchedulerExpectedSnapshot,
    expected_topology_order: Vec<u64>,
}

#[derive(Clone, Debug)]
struct SchedulerResolvedDependency {
    parent_index: usize,
    child_index: usize,
}

#[derive(Clone, Debug)]
struct SchedulerSnapshotAsset {
    graph_id: u64,
    task_count: usize,
    dependency_count: usize,
    cpu_task_count: usize,
    gpu_task_count: usize,
    io_task_count: usize,
    background_task_count: usize,
    max_layer_width: u32,
    max_dependency_depth: u32,
    diagnostic_flags: u32,
    total_estimated_cost_us: f64,
    critical_path_cost_us: f64,
    graph_name: String,
}

#[derive(Clone, Debug)]
struct SchedulerTopologyEntryAsset {
    task_id: u64,
    task_index: usize,
    order_index: usize,
    layer_index: u32,
    dependency_count: u32,
    fanout_count: u32,
    suggested_lane: i32,
    steal_domain: i32,
    kind: String,
    executor: String,
    priority: u32,
    estimated_cost_us: f64,
    critical_chain_cost_us: f64,
    task_name: String,
}

#[derive(Clone, Debug)]
struct SchedulerTraceRecordAsset {
    sequence_id: usize,
    task_id: u64,
    related_ticket_id: u64,
    event: String,
    status: i32,
    worker_lane: i32,
    device_slot: i32,
    value: f64,
    message: String,
}

#[derive(Clone, Debug)]
struct SchedulerRuntimeAsset {
    task_graph_snapshot_json: String,
    schedule_log_json: String,
    scheduler_topology_chain_json: String,
    device_capability_catalog_json: String,
    device_topology_snapshot_json: String,
    gpu_job_ticket_json: Option<String>,
    scheduler_acceptance_profile_json: String,
    scheduler_acceptance_evidence_json: String,
}

const HALA_SCHED_TASK_FLAG_DETERMINISTIC: u32 = 0x00000008;
const HALA_SCHED_TASK_FLAG_REALTIME: u32 = 0x00000010;
const HALA_SCHED_TASK_FLAG_ALLOW_DEGRADE: u32 = 0x00000020;
const HALA_SCHED_TASK_FLAG_INTERNAL_ONLY: u32 = 0x00000040;

const HALA_SCHED_DIAG_MIXED_EXECUTION: u32 = 0x00000001;
const HALA_SCHED_DIAG_HAS_REALTIME: u32 = 0x00000002;
const HALA_SCHED_DIAG_HAS_DEGRADE: u32 = 0x00000004;
const HALA_SCHED_DIAG_HAS_INTERNAL_ONLY: u32 = 0x00000008;
const HALA_SCHED_DIAG_HAS_GPU_BRIDGE: u32 = 0x00000010;
const HALA_SCHED_DIAG_HAS_CROSS_DEVICE: u32 = 0x00000020;

fn hala_scheduler_task_kind_rank(kind: &str) -> u32 {
    match kind {
        "cpu" => 0,
        "gpu" => 1,
        "io" => 2,
        "background" => 3,
        _ => 4,
    }
}

fn hala_scheduler_task_flag_bits(flags: &[String]) -> u32 {
    let mut bits = 0u32;

    for flag in flags {
        bits |= match flag.as_str() {
            "deterministic" => HALA_SCHED_TASK_FLAG_DETERMINISTIC,
            "realtime" => HALA_SCHED_TASK_FLAG_REALTIME,
            "allow_degrade" => HALA_SCHED_TASK_FLAG_ALLOW_DEGRADE,
            "internal_only" => HALA_SCHED_TASK_FLAG_INTERNAL_ONLY,
            _ => 0u32,
        };
    }

    bits
}

fn hala_scheduler_executor_matches(kind: &str, executor: &str) -> bool {
    match kind {
        "cpu" => matches!(executor, "inline" | "thread_pool"),
        "gpu" => executor == "gpu_queue",
        "io" => matches!(executor, "io_queue" | "thread_pool"),
        "background" => matches!(executor, "background" | "thread_pool"),
        _ => false,
    }
}

fn hala_scheduler_default_lane_count(kind: &str, executor: &str) -> u32 {
    match executor {
        "gpu_queue" => 2,
        "io_queue" => 2,
        "background" => 1,
        "inline" => 1,
        _ => {
            if kind == "background" {
                2
            } else {
                4
            }
        }
    }
}

fn hala_scheduler_compute_lane(task: &SchedulerTaskAsset, lane_cursor: &mut [u32; 4]) -> i32 {
    if let Some(queue_hint) = task.queue_hint {
        return queue_hint as i32;
    }

    let rank = usize::try_from(hala_scheduler_task_kind_rank(&task.kind)).unwrap_or(0);
    let lanes = hala_scheduler_default_lane_count(&task.kind, &task.executor).max(1);
    let slot = lane_cursor[rank] % lanes;
    lane_cursor[rank] += 1;
    slot as i32
}

fn hala_scheduler_compute_steal_domain(task: &SchedulerTaskAsset, suggested_lane: i32) -> i32 {
    if task.executor != "thread_pool" {
        return -1;
    }

    let flags = hala_scheduler_task_flag_bits(&task.flags);
    if (flags & (HALA_SCHED_TASK_FLAG_REALTIME | HALA_SCHED_TASK_FLAG_DETERMINISTIC)) != 0 {
        return -1;
    }
    if let Some(affinity_group) = task.affinity_group {
        return affinity_group as i32;
    }
    if matches!(task.kind.as_str(), "cpu" | "background") {
        if suggested_lane >= 0 {
            return suggested_lane % 2;
        }
        return 0;
    }
    -1
}

fn hala_scheduler_parse_task(task_json: &str) -> io::Result<SchedulerTaskAsset> {
    Ok(SchedulerTaskAsset {
        task_id: hala_scheduler_json_u64_field(task_json, "task_id")
            .ok_or_else(|| hala_scheduler_invalid_data("scheduler task missing task_id"))?,
        name: hala_scheduler_json_string_field_owned(task_json, "name")
            .ok_or_else(|| hala_scheduler_invalid_data("scheduler task missing name"))?,
        kind: hala_scheduler_json_string_field_owned(task_json, "kind")
            .ok_or_else(|| hala_scheduler_invalid_data("scheduler task missing kind"))?,
        executor: hala_scheduler_json_string_field_owned(task_json, "executor")
            .ok_or_else(|| hala_scheduler_invalid_data("scheduler task missing executor"))?,
        priority: hala_scheduler_json_u32_field(task_json, "priority")
            .ok_or_else(|| hala_scheduler_invalid_data("scheduler task missing priority"))?,
        flags: hala_scheduler_json_string_array_field(task_json, "flags").unwrap_or_default(),
        retry_budget: hala_scheduler_json_u32_field(task_json, "retry_budget").unwrap_or(1),
        estimated_cost_us: hala_scheduler_json_f64_field(task_json, "estimated_cost_us")
            .ok_or_else(|| {
                hala_scheduler_invalid_data("scheduler task missing estimated_cost_us")
            })?,
        memory_bytes_hint: hala_scheduler_json_f64_field(task_json, "memory_bytes_hint")
            .unwrap_or(0.0),
        queue_hint: hala_scheduler_json_optional_u32_field(task_json, "queue_hint").unwrap_or(None),
        affinity_group: hala_scheduler_json_optional_u32_field(task_json, "affinity_group")
            .unwrap_or(None),
        diagnostic_tag: hala_scheduler_json_string_field_owned(task_json, "diagnostic_tag")
            .unwrap_or_else(|| "foundation-freeze".to_string()),
        user_tag: hala_scheduler_json_string_field_owned(task_json, "user_tag").unwrap_or_default(),
    })
}

fn hala_scheduler_parse_dependency(dependency_json: &str) -> io::Result<SchedulerDependencyAsset> {
    Ok(SchedulerDependencyAsset {
        from_task_id: hala_scheduler_json_u64_field(dependency_json, "from_task_id").ok_or_else(
            || hala_scheduler_invalid_data("scheduler dependency missing from_task_id"),
        )?,
        to_task_id: hala_scheduler_json_u64_field(dependency_json, "to_task_id").ok_or_else(
            || hala_scheduler_invalid_data("scheduler dependency missing to_task_id"),
        )?,
        kind: hala_scheduler_json_string_field_owned(dependency_json, "kind")
            .ok_or_else(|| hala_scheduler_invalid_data("scheduler dependency missing kind"))?,
        label: hala_scheduler_json_string_field_owned(dependency_json, "label").unwrap_or_default(),
    })
}

fn hala_scheduler_parse_u64_array(text: &str) -> Vec<u64> {
    let bytes = text.as_bytes();
    let mut values = Vec::new();
    let mut index = 1usize;

    while index + 1 < bytes.len() {
        index = hala_scheduler_skip_ws(bytes, index);
        if index + 1 >= bytes.len() {
            break;
        }
        if bytes[index] == b',' {
            index += 1;
            continue;
        }
        let mut end = index;
        while end < bytes.len() && bytes[end] != b',' && bytes[end] != b']' {
            end += 1;
        }
        if let Ok(value) = text[index..end].trim().parse::<u64>() {
            values.push(value);
        }
        index = end;
    }

    values
}

fn hala_scheduler_parse_acceptance_sample_asset(
    sample_name: &str,
) -> io::Result<SchedulerAcceptanceSampleAsset> {
    let sample_json = hala_scheduler_acceptance_sample(sample_name)
        .ok_or_else(|| hala_scheduler_invalid_data("scheduler acceptance sample missing"))?;
    let graph_json = hala_scheduler_extract_named_object(&sample_json, "graph")
        .ok_or_else(|| hala_scheduler_invalid_data("scheduler acceptance sample missing graph"))?;
    let expected_snapshot_json =
        hala_scheduler_extract_named_object(&sample_json, "expected_snapshot").ok_or_else(
            || hala_scheduler_invalid_data("scheduler acceptance sample missing expected_snapshot"),
        )?;
    let tasks_json = hala_scheduler_extract_named_array(graph_json, "tasks")
        .ok_or_else(|| hala_scheduler_invalid_data("scheduler sample graph missing tasks"))?;
    let dependencies_json = hala_scheduler_extract_named_array(graph_json, "dependencies")
        .ok_or_else(|| {
            hala_scheduler_invalid_data("scheduler sample graph missing dependencies")
        })?;
    let expected_order_json =
        hala_scheduler_extract_named_value(&sample_json, "expected_topology_order").ok_or_else(
            || hala_scheduler_invalid_data("scheduler sample missing expected_topology_order"),
        )?;

    let mut tasks = Vec::new();
    for task_json in hala_scheduler_json_array_objects(tasks_json) {
        tasks.push(hala_scheduler_parse_task(task_json)?);
    }

    let mut dependencies = Vec::new();
    for dependency_json in hala_scheduler_json_array_objects(dependencies_json) {
        dependencies.push(hala_scheduler_parse_dependency(dependency_json)?);
    }

    Ok(SchedulerAcceptanceSampleAsset {
        sample_name: sample_name.to_string(),
        graph_id: hala_scheduler_json_u64_field(graph_json, "graph_id").ok_or_else(|| {
            hala_scheduler_invalid_data("scheduler sample graph missing graph_id")
        })?,
        thread_pool_template: hala_scheduler_json_string_field_owned(
            &sample_json,
            "thread_pool_template",
        )
        .ok_or_else(|| {
            hala_scheduler_invalid_data("scheduler sample missing thread_pool_template")
        })?,
        tasks,
        dependencies,
        expected_snapshot: SchedulerExpectedSnapshot {
            task_count: hala_scheduler_json_usize_field(expected_snapshot_json, "task_count")
                .ok_or_else(|| {
                    hala_scheduler_invalid_data("scheduler sample missing task_count")
                })?,
            dependency_count: hala_scheduler_json_usize_field(
                expected_snapshot_json,
                "dependency_count",
            )
            .ok_or_else(|| {
                hala_scheduler_invalid_data("scheduler sample missing dependency_count")
            })?,
            max_dependency_depth: hala_scheduler_json_u32_field(
                expected_snapshot_json,
                "max_dependency_depth",
            )
            .ok_or_else(|| {
                hala_scheduler_invalid_data("scheduler sample missing max_dependency_depth")
            })?,
            critical_path_cost_us: hala_scheduler_json_f64_field(
                expected_snapshot_json,
                "critical_path_cost_us",
            )
            .ok_or_else(|| {
                hala_scheduler_invalid_data("scheduler sample missing critical_path_cost_us")
            })?,
            expected_trace_record_count: hala_scheduler_json_usize_field(
                expected_snapshot_json,
                "expected_trace_record_count",
            )
            .ok_or_else(|| {
                hala_scheduler_invalid_data("scheduler sample missing expected_trace_record_count")
            })?,
        },
        expected_topology_order: hala_scheduler_parse_u64_array(expected_order_json),
    })
}

fn hala_scheduler_build_runtime_model(
    sample_name: &str,
) -> io::Result<(
    SchedulerAcceptanceSampleAsset,
    SchedulerSnapshotAsset,
    Vec<SchedulerTopologyEntryAsset>,
    Vec<SchedulerTraceRecordAsset>,
)> {
    let sample = hala_scheduler_parse_acceptance_sample_asset(sample_name)?;
    let task_count = sample.tasks.len();
    let mut task_index_by_id = BTreeMap::new();
    let mut indegree = vec![0u32; task_count];
    let mut original_indegree = vec![0u32; task_count];
    let mut fanout = vec![0u32; task_count];
    let mut depth = vec![0u32; task_count];
    let mut critical_cost = vec![0.0f64; task_count];
    let mut scheduled = vec![false; task_count];
    let mut layer_widths = vec![0u32; task_count.max(1)];
    let mut lane_cursor = [0u32; 4];
    let mut resolved_dependencies = Vec::new();
    let mut snapshot = SchedulerSnapshotAsset {
        graph_id: sample.graph_id,
        task_count: 0,
        dependency_count: sample.dependencies.len(),
        cpu_task_count: 0,
        gpu_task_count: 0,
        io_task_count: 0,
        background_task_count: 0,
        max_layer_width: 0,
        max_dependency_depth: 0,
        diagnostic_flags: 0,
        total_estimated_cost_us: 0.0,
        critical_path_cost_us: 0.0,
        graph_name: sample.sample_name.clone(),
    };

    for (index, task) in sample.tasks.iter().enumerate() {
        if task_index_by_id.insert(task.task_id, index).is_some() {
            return Err(hala_scheduler_invalid_data(
                "duplicate task id in scheduler sample",
            ));
        }
        if !hala_scheduler_executor_matches(&task.kind, &task.executor) {
            return Err(hala_scheduler_invalid_data(
                "invalid executor assignment for scheduler sample",
            ));
        }

        snapshot.task_count += 1;
        snapshot.total_estimated_cost_us += task.estimated_cost_us;
        critical_cost[index] = task.estimated_cost_us;

        match task.kind.as_str() {
            "cpu" => snapshot.cpu_task_count += 1,
            "gpu" => {
                snapshot.gpu_task_count += 1;
                snapshot.diagnostic_flags |= HALA_SCHED_DIAG_HAS_GPU_BRIDGE;
            }
            "io" => snapshot.io_task_count += 1,
            "background" => snapshot.background_task_count += 1,
            _ => {}
        }

        let flags = hala_scheduler_task_flag_bits(&task.flags);
        if (flags & HALA_SCHED_TASK_FLAG_REALTIME) != 0 {
            snapshot.diagnostic_flags |= HALA_SCHED_DIAG_HAS_REALTIME;
        }
        if (flags & HALA_SCHED_TASK_FLAG_ALLOW_DEGRADE) != 0 {
            snapshot.diagnostic_flags |= HALA_SCHED_DIAG_HAS_DEGRADE;
        }
        if (flags & HALA_SCHED_TASK_FLAG_INTERNAL_ONLY) != 0 {
            snapshot.diagnostic_flags |= HALA_SCHED_DIAG_HAS_INTERNAL_ONLY;
        }
    }

    for dependency in &sample.dependencies {
        let Some(&parent_index) = task_index_by_id.get(&dependency.from_task_id) else {
            return Err(hala_scheduler_invalid_data(
                "scheduler dependency parent missing",
            ));
        };
        let Some(&child_index) = task_index_by_id.get(&dependency.to_task_id) else {
            return Err(hala_scheduler_invalid_data(
                "scheduler dependency child missing",
            ));
        };
        indegree[child_index] += 1;
        original_indegree[child_index] += 1;
        fanout[parent_index] += 1;
        resolved_dependencies.push(SchedulerResolvedDependency {
            parent_index,
            child_index,
        });
    }

    if ((snapshot.cpu_task_count > 0 && snapshot.gpu_task_count > 0)
        || (snapshot.cpu_task_count > 0 && snapshot.io_task_count > 0)
        || (snapshot.gpu_task_count > 0 && snapshot.io_task_count > 0)
        || (snapshot.background_task_count > 0 && snapshot.cpu_task_count > 0))
    {
        snapshot.diagnostic_flags |= HALA_SCHED_DIAG_MIXED_EXECUTION;
    }
    if snapshot.gpu_task_count > 0
        && (snapshot.cpu_task_count > 0
            || snapshot.io_task_count > 0
            || snapshot.background_task_count > 0)
    {
        snapshot.diagnostic_flags |= HALA_SCHED_DIAG_HAS_CROSS_DEVICE;
    }

    let mut entries = Vec::with_capacity(task_count);
    for order_index in 0..task_count {
        let best_index = (0..task_count)
            .filter(|task_index| !scheduled[*task_index] && indegree[*task_index] == 0)
            .min_by_key(|task_index| {
                let task = &sample.tasks[*task_index];
                (
                    Reverse(task.priority),
                    depth[*task_index],
                    hala_scheduler_task_kind_rank(&task.kind),
                    task.task_id,
                    *task_index,
                )
            })
            .ok_or_else(|| hala_scheduler_invalid_data("cycle detected in scheduler sample"))?;

        scheduled[best_index] = true;
        layer_widths[depth[best_index] as usize] += 1;
        snapshot.max_layer_width = snapshot
            .max_layer_width
            .max(layer_widths[depth[best_index] as usize]);
        snapshot.max_dependency_depth = snapshot.max_dependency_depth.max(depth[best_index]);
        snapshot.critical_path_cost_us = snapshot
            .critical_path_cost_us
            .max(critical_cost[best_index]);

        let task = &sample.tasks[best_index];
        let suggested_lane = hala_scheduler_compute_lane(task, &mut lane_cursor);
        entries.push(SchedulerTopologyEntryAsset {
            task_id: task.task_id,
            task_index: best_index,
            order_index,
            layer_index: depth[best_index],
            dependency_count: original_indegree[best_index],
            fanout_count: fanout[best_index],
            suggested_lane,
            steal_domain: hala_scheduler_compute_steal_domain(task, suggested_lane),
            kind: task.kind.clone(),
            executor: task.executor.clone(),
            priority: task.priority,
            estimated_cost_us: task.estimated_cost_us,
            critical_chain_cost_us: critical_cost[best_index],
            task_name: task.name.clone(),
        });

        for dependency in &resolved_dependencies {
            if dependency.parent_index != best_index {
                continue;
            }
            let next_critical =
                critical_cost[best_index] + sample.tasks[dependency.child_index].estimated_cost_us;
            depth[dependency.child_index] =
                depth[dependency.child_index].max(depth[best_index] + 1);
            critical_cost[dependency.child_index] =
                critical_cost[dependency.child_index].max(next_critical);
            if indegree[dependency.child_index] > 0 {
                indegree[dependency.child_index] -= 1;
            }
        }
    }

    let mut records = Vec::new();
    let mut sequence_id = 1usize;
    let gpu_entry = entries.iter().find(|entry| entry.kind == "gpu");
    let gpu_ticket_id = gpu_entry
        .map(|entry| (snapshot.graph_id * 1000) + entry.task_id)
        .unwrap_or(0);

    for entry in &entries {
        let task = &sample.tasks[entry.task_index];
        let related_ticket_id = if entry.kind == "gpu" {
            gpu_ticket_id
        } else {
            0
        };
        let device_slot = if entry.kind == "gpu" {
            entry.suggested_lane
        } else {
            -1
        };

        let mut append_record =
            |event: &str, status: i32, worker_lane: i32, device_slot: i32, value: f64| {
                let message = if entry.task_name.is_empty() {
                    event.to_string()
                } else {
                    format!("{event}:{}", entry.task_name)
                };
                records.push(SchedulerTraceRecordAsset {
                    sequence_id,
                    task_id: entry.task_id,
                    related_ticket_id,
                    event: event.to_string(),
                    status,
                    worker_lane,
                    device_slot,
                    value,
                    message,
                });
                sequence_id += 1;
            };

        append_record(
            "submitted",
            HALA_OK,
            entry.suggested_lane,
            device_slot,
            entry.estimated_cost_us,
        );
        append_record(
            "ready",
            HALA_OK,
            entry.suggested_lane,
            device_slot,
            entry.critical_chain_cost_us,
        );
        if entry.steal_domain >= 0 {
            append_record(
                "steal_attempt",
                HALA_OK,
                entry.suggested_lane,
                -1,
                entry.steal_domain as f64,
            );
            append_record(
                "steal_success",
                HALA_OK,
                entry.suggested_lane,
                -1,
                entry.steal_domain as f64,
            );
        }
        append_record(
            "dispatched",
            HALA_OK,
            entry.suggested_lane,
            device_slot,
            entry.priority as f64,
        );
        if entry.kind == "gpu" {
            append_record(
                "gpu_enqueued",
                HALA_OK,
                entry.suggested_lane,
                device_slot,
                (entry.order_index + 1) as f64,
            );
        }
        append_record(
            "started",
            HALA_OK,
            entry.suggested_lane,
            device_slot,
            entry.estimated_cost_us,
        );
        if hala_scheduler_task_has_retry_gate_dependency(&sample, entry.task_id) {
            append_record(
                "failed",
                HALA_ERR_DEVICE,
                entry.suggested_lane,
                device_slot,
                task.retry_budget as f64,
            );
        }
        if hala_scheduler_task_allows_degrade(task) {
            append_record(
                "degraded",
                HALA_OK,
                entry.suggested_lane,
                device_slot,
                task.retry_budget as f64,
            );
        }
        append_record(
            "completed",
            HALA_OK,
            entry.suggested_lane,
            device_slot,
            entry.critical_chain_cost_us,
        );
    }

    Ok((sample, snapshot, entries, records))
}

fn hala_scheduler_task_allows_degrade(task: &SchedulerTaskAsset) -> bool {
    (hala_scheduler_task_flag_bits(&task.flags) & HALA_SCHED_TASK_FLAG_ALLOW_DEGRADE) != 0
}

fn hala_scheduler_task_has_retry_gate_dependency(
    sample: &SchedulerAcceptanceSampleAsset,
    task_id: u64,
) -> bool {
    sample
        .dependencies
        .iter()
        .any(|dependency| dependency.from_task_id == task_id && dependency.kind == "retry_gate")
}

fn hala_scheduler_snapshot_json(snapshot: &SchedulerSnapshotAsset) -> String {
    format!(
        concat!(
            "{{\n",
            "  \"schema_version\": 1,\n",
            "  \"freeze_stage\": 1,\n",
            "  \"graph_id\": {},\n",
            "  \"task_count\": {},\n",
            "  \"dependency_count\": {},\n",
            "  \"cpu_task_count\": {},\n",
            "  \"gpu_task_count\": {},\n",
            "  \"io_task_count\": {},\n",
            "  \"background_task_count\": {},\n",
            "  \"max_layer_width\": {},\n",
            "  \"max_dependency_depth\": {},\n",
            "  \"diagnostic_flags\": {},\n",
            "  \"total_estimated_cost_us\": {},\n",
            "  \"critical_path_cost_us\": {},\n",
            "  \"object_type\": \"hala.task_graph_snapshot\",\n",
            "  \"graph_name\": \"{}\",\n",
            "  \"trace_object_type\": \"hala.schedule_log\",\n",
            "  \"version_trace\": \"freeze.1\",\n",
            "  \"runtime_contract\": \"hala.runtime.v1\",\n",
            "  \"error_contract\": \"hala.error.v1\"\n",
            "}}"
        ),
        snapshot.graph_id,
        snapshot.task_count,
        snapshot.dependency_count,
        snapshot.cpu_task_count,
        snapshot.gpu_task_count,
        snapshot.io_task_count,
        snapshot.background_task_count,
        snapshot.max_layer_width,
        snapshot.max_dependency_depth,
        snapshot.diagnostic_flags,
        hala_scheduler_json_f64(snapshot.total_estimated_cost_us),
        hala_scheduler_json_f64(snapshot.critical_path_cost_us),
        hala_scheduler_json_escape(&snapshot.graph_name),
    )
}

fn hala_scheduler_topology_json(
    workflow_id: &str,
    graph_id: u64,
    graph_name: &str,
    entries: &[SchedulerTopologyEntryAsset],
) -> String {
    let mut entry_json = String::new();

    for (index, entry) in entries.iter().enumerate() {
        if index > 0 {
            entry_json.push_str(",\n");
        }
        let _ = write!(
            &mut entry_json,
            concat!(
                "    {{\n",
                "      \"task_id\": {},\n",
                "      \"task_index\": {},\n",
                "      \"order_index\": {},\n",
                "      \"layer_index\": {},\n",
                "      \"dependency_count\": {},\n",
                "      \"fanout_count\": {},\n",
                "      \"suggested_lane\": {},\n",
                "      \"steal_domain\": {},\n",
                "      \"kind\": \"{}\",\n",
                "      \"executor\": \"{}\",\n",
                "      \"priority\": {},\n",
                "      \"estimated_cost_us\": {},\n",
                "      \"critical_chain_cost_us\": {},\n",
                "      \"task_name\": \"{}\"\n",
                "    }}"
            ),
            entry.task_id,
            entry.task_index,
            entry.order_index,
            entry.layer_index,
            entry.dependency_count,
            entry.fanout_count,
            entry.suggested_lane,
            entry.steal_domain,
            hala_scheduler_json_escape(&entry.kind),
            hala_scheduler_json_escape(&entry.executor),
            entry.priority,
            hala_scheduler_json_f64(entry.estimated_cost_us),
            hala_scheduler_json_f64(entry.critical_chain_cost_us),
            hala_scheduler_json_escape(&entry.task_name),
        );
    }

    format!(
        concat!(
            "{{\n",
            "  \"schema_version\": 1,\n",
            "  \"freeze_stage\": 1,\n",
            "  \"object_type\": \"hala.scheduler_topology_chain\",\n",
            "  \"workflow_id\": \"{}\",\n",
            "  \"graph_id\": {},\n",
            "  \"graph_name\": \"{}\",\n",
            "  \"entry_count\": {},\n",
            "  \"version_trace\": \"freeze.1\",\n",
            "  \"runtime_contract\": \"hala.runtime.v1\",\n",
            "  \"error_contract\": \"hala.error.v1\",\n",
            "  \"entries\": [\n{}\n  ]\n",
            "}}"
        ),
        hala_scheduler_json_escape(workflow_id),
        graph_id,
        hala_scheduler_json_escape(graph_name),
        entries.len(),
        entry_json,
    )
}

fn hala_scheduler_device_catalog_json(workflow_id: &str) -> io::Result<String> {
    let metadata_json =
        hala_scheduler_extract_named_object(DEVICE_CAPABILITY_CATALOG_TEMPLATE_JSON, "metadata")
            .ok_or_else(|| {
                hala_scheduler_invalid_data("scheduler device capability catalog missing metadata")
            })?;
    let devices_json = hala_scheduler_extract_named_array(
        DEVICE_CAPABILITY_CATALOG_TEMPLATE_JSON,
        "sample_entries",
    )
    .ok_or_else(|| {
        hala_scheduler_invalid_data("scheduler device capability catalog missing sample_entries")
    })?;
    let device_count = hala_scheduler_json_array_objects(devices_json).len();
    let catalog_revision = device_count + 2;
    let catalog_name = hala_scheduler_json_string_field_owned(metadata_json, "catalog_name")
        .unwrap_or_else(|| "foundation_freeze_device_catalog".to_string());
    let metadata_version =
        hala_scheduler_json_string_field_owned(metadata_json, "metadata_version")
            .unwrap_or_else(|| "1.0.0".to_string());
    let diagnostic_session =
        hala_scheduler_json_string_field_owned(metadata_json, "diagnostic_session")
            .unwrap_or_else(|| "foundation-freeze".to_string());
    let version_trace = hala_scheduler_json_string_field_owned(metadata_json, "version_trace")
        .unwrap_or_else(|| "freeze.1".to_string());
    let catalog_trace_id =
        hala_scheduler_json_string_field_owned(metadata_json, "catalog_trace_id")
            .unwrap_or_else(|| "sched.device.catalog.freeze.1".to_string());
    let provenance = hala_scheduler_json_string_field_owned(metadata_json, "provenance")
        .unwrap_or_else(|| "hala.parallel.scheduler.foundation".to_string());
    let runtime_contract =
        hala_scheduler_json_string_field_owned(metadata_json, "runtime_contract")
            .unwrap_or_else(|| "hala.runtime.v1".to_string());
    let error_contract = hala_scheduler_json_string_field_owned(metadata_json, "error_contract")
        .unwrap_or_else(|| "hala.error.v1".to_string());

    Ok(format!(
        concat!(
            "{{\n",
            "  \"schema_version\": 1,\n",
            "  \"catalog_revision\": {},\n",
            "  \"device_count\": {},\n",
            "  \"object_type\": \"hala.device_capability_catalog\",\n",
            "  \"catalog_name\": \"{}\",\n",
            "  \"metadata_version\": \"{}\",\n",
            "  \"diagnostic_session\": \"{}\",\n",
            "  \"version_trace\": \"{}\",\n",
            "  \"catalog_trace_id\": \"{}\",\n",
            "  \"provenance\": \"{}\",\n",
            "  \"runtime_contract\": \"{}\",\n",
            "  \"error_contract\": \"{}\",\n",
            "  \"workflow_id\": \"{}\",\n",
            "  \"devices\": {}\n",
            "}}"
        ),
        catalog_revision,
        device_count,
        hala_scheduler_json_escape(&catalog_name),
        hala_scheduler_json_escape(&metadata_version),
        hala_scheduler_json_escape(&diagnostic_session),
        hala_scheduler_json_escape(&version_trace),
        hala_scheduler_json_escape(&catalog_trace_id),
        hala_scheduler_json_escape(&provenance),
        hala_scheduler_json_escape(&runtime_contract),
        hala_scheduler_json_escape(&error_contract),
        hala_scheduler_json_escape(workflow_id),
        devices_json,
    ))
}

fn hala_scheduler_build_device_topology_snapshot_json(
    workflow_id: &str,
    device_catalog_json: &str,
) -> io::Result<String> {
    let metadata_json =
        hala_scheduler_extract_named_object(DEVICE_TOPOLOGY_SNAPSHOT_TEMPLATE_JSON, "metadata")
            .ok_or_else(|| {
                hala_scheduler_invalid_data("scheduler device topology snapshot missing metadata")
            })?;
    let links_json =
        hala_scheduler_extract_named_array(DEVICE_TOPOLOGY_SNAPSHOT_TEMPLATE_JSON, "sample_links")
            .ok_or_else(|| {
                hala_scheduler_invalid_data(
                    "scheduler device topology snapshot missing sample_links",
                )
            })?;
    let nodes_json = hala_scheduler_extract_named_array(device_catalog_json, "devices")
        .ok_or_else(|| {
            hala_scheduler_invalid_data("scheduler device topology snapshot missing devices")
        })?;
    let node_count = hala_scheduler_json_array_objects(nodes_json).len();
    let link_count = hala_scheduler_json_array_objects(links_json).len();
    let snapshot_revision =
        hala_scheduler_json_u64_field(device_catalog_json, "catalog_revision").unwrap_or(0) + 1;
    let snapshot_name = hala_scheduler_json_string_field_owned(metadata_json, "snapshot_name")
        .unwrap_or_else(|| "foundation_freeze_device_topology".to_string());
    let metadata_version =
        hala_scheduler_json_string_field_owned(metadata_json, "metadata_version")
            .unwrap_or_else(|| "1.0.0".to_string());
    let diagnostic_session =
        hala_scheduler_json_string_field_owned(metadata_json, "diagnostic_session")
            .unwrap_or_else(|| "foundation-freeze".to_string());
    let version_trace = hala_scheduler_json_string_field_owned(metadata_json, "version_trace")
        .unwrap_or_else(|| "freeze.1".to_string());
    let encoding = hala_scheduler_json_string_field_owned(metadata_json, "encoding")
        .unwrap_or_else(|| "utf-8".to_string());
    let node_index_unit = hala_scheduler_json_string_field_owned(metadata_json, "node_index_unit")
        .unwrap_or_else(|| "numa_node_index".to_string());
    let bandwidth_unit = hala_scheduler_json_string_field_owned(metadata_json, "bandwidth_unit")
        .unwrap_or_else(|| "gbps".to_string());
    let latency_unit = hala_scheduler_json_string_field_owned(metadata_json, "latency_unit")
        .unwrap_or_else(|| "ns".to_string());
    let numeric_precision =
        hala_scheduler_json_string_field_owned(metadata_json, "numeric_precision")
            .unwrap_or_else(|| "float64".to_string());
    let runtime_contract =
        hala_scheduler_json_string_field_owned(metadata_json, "runtime_contract")
            .unwrap_or_else(|| "hala.runtime.v1".to_string());
    let error_contract = hala_scheduler_json_string_field_owned(metadata_json, "error_contract")
        .unwrap_or_else(|| "hala.error.v1".to_string());

    Ok(format!(
        concat!(
            "{{\n",
            "  \"schema_version\": 1,\n",
            "  \"snapshot_revision\": {},\n",
            "  \"node_count\": {},\n",
            "  \"link_count\": {},\n",
            "  \"object_type\": \"hala.device_topology_snapshot\",\n",
            "  \"snapshot_name\": \"{}\",\n",
            "  \"metadata_version\": \"{}\",\n",
            "  \"diagnostic_session\": \"{}\",\n",
            "  \"version_trace\": \"{}\",\n",
            "  \"encoding\": \"{}\",\n",
            "  \"node_index_unit\": \"{}\",\n",
            "  \"bandwidth_unit\": \"{}\",\n",
            "  \"latency_unit\": \"{}\",\n",
            "  \"numeric_precision\": \"{}\",\n",
            "  \"runtime_contract\": \"{}\",\n",
            "  \"error_contract\": \"{}\",\n",
            "  \"workflow_id\": \"{}\",\n",
            "  \"nodes\": {},\n",
            "  \"links\": {}\n",
            "}}"
        ),
        snapshot_revision,
        node_count,
        link_count,
        hala_scheduler_json_escape(&snapshot_name),
        hala_scheduler_json_escape(&metadata_version),
        hala_scheduler_json_escape(&diagnostic_session),
        hala_scheduler_json_escape(&version_trace),
        hala_scheduler_json_escape(&encoding),
        hala_scheduler_json_escape(&node_index_unit),
        hala_scheduler_json_escape(&bandwidth_unit),
        hala_scheduler_json_escape(&latency_unit),
        hala_scheduler_json_escape(&numeric_precision),
        hala_scheduler_json_escape(&runtime_contract),
        hala_scheduler_json_escape(&error_contract),
        hala_scheduler_json_escape(workflow_id),
        nodes_json,
        links_json,
    ))
}

fn hala_scheduler_build_gpu_job_ticket_json(
    sample: &SchedulerAcceptanceSampleAsset,
    entries: &[SchedulerTopologyEntryAsset],
) -> Option<String> {
    let entry = entries.iter().find(|item| item.kind == "gpu")?;
    let task = sample.tasks.get(entry.task_index)?;
    let lane = if entry.suggested_lane >= 0 {
        entry.suggested_lane as u64
    } else {
        0
    };
    let memory_bytes = if task.memory_bytes_hint <= 0.0 {
        0u64
    } else {
        task.memory_bytes_hint as u64
    };

    Some(format!(
        concat!(
            "{{\n",
            "  \"schema_version\": 1,\n",
            "  \"ticket_id\": {},\n",
            "  \"graph_id\": {},\n",
            "  \"task_id\": {},\n",
            "  \"correlation_id\": {},\n",
            "  \"capability_revision\": 1,\n",
            "  \"submission_ordinal\": {},\n",
            "  \"input_bytes\": {},\n",
            "  \"output_bytes\": {},\n",
            "  \"scratch_bytes\": {},\n",
            "  \"dependency_count\": {},\n",
            "  \"retry_budget\": {},\n",
            "  \"state\": \"ready\",\n",
            "  \"object_type\": \"hala.gpu_job_ticket\",\n",
            "  \"queue_name\": \"gpu-main-{}\",\n",
            "  \"kernel_name\": \"{}\",\n",
            "  \"diagnostic_tag\": \"{}\",\n",
            "  \"version_trace\": \"freeze.1\",\n",
            "  \"runtime_contract\": \"hala.runtime.v1\",\n",
            "  \"error_contract\": \"hala.error.v1\"\n",
            "}}"
        ),
        (sample.graph_id * 1000) + entry.task_id,
        sample.graph_id,
        entry.task_id,
        ((sample.graph_id + 100) * 1000) + entry.task_id,
        entry.order_index + 1,
        memory_bytes,
        memory_bytes,
        memory_bytes / 8,
        entry.dependency_count,
        task.retry_budget,
        lane,
        hala_scheduler_json_escape(&task.name),
        hala_scheduler_json_escape(&task.diagnostic_tag),
    ))
}

fn hala_scheduler_schedule_log_payload_json(
    workflow_id: &str,
    graph_id: u64,
    records: &[SchedulerTraceRecordAsset],
) -> String {
    let mut record_json = String::new();

    for (index, record) in records.iter().enumerate() {
        if index > 0 {
            record_json.push_str(",\n");
        }
        let _ = write!(
            &mut record_json,
            concat!(
                "    {{\n",
                "      \"sequence_id\": {},\n",
                "      \"task_id\": {},\n",
                "      \"related_ticket_id\": {},\n",
                "      \"event\": \"{}\",\n",
                "      \"status\": {},\n",
                "      \"worker_lane\": {},\n",
                "      \"device_slot\": {},\n",
                "      \"value\": {},\n",
                "      \"message\": \"{}\"\n",
                "    }}"
            ),
            record.sequence_id,
            record.task_id,
            record.related_ticket_id,
            hala_scheduler_json_escape(&record.event),
            record.status,
            record.worker_lane,
            record.device_slot,
            hala_scheduler_json_f64(record.value),
            hala_scheduler_json_escape(&record.message),
        );
    }

    format!(
        concat!(
            "{{\n",
            "  \"schema_version\": 1,\n",
            "  \"graph_id\": {},\n",
            "  \"next_sequence_id\": {},\n",
            "  \"record_count\": {},\n",
            "  \"object_type\": \"hala.schedule_log\",\n",
            "  \"stream_name\": \"{}\",\n",
            "  \"version_trace\": \"freeze.1\",\n",
            "  \"diagnostic_tag\": \"foundation-freeze\",\n",
            "  \"runtime_contract\": \"hala.runtime.v1\",\n",
            "  \"error_contract\": \"hala.error.v1\",\n",
            "  \"records\": [\n{}\n  ]\n",
            "}}"
        ),
        graph_id,
        records.len() + 1,
        records.len(),
        hala_scheduler_json_escape(workflow_id),
        record_json,
    )
}

fn hala_scheduler_acceptance_profile_json_from_sample(
    sample: &SchedulerAcceptanceSampleAsset,
    snapshot: &SchedulerSnapshotAsset,
    entries: &[SchedulerTopologyEntryAsset],
    records: &[SchedulerTraceRecordAsset],
) -> String {
    let actual_order = entries
        .iter()
        .map(|entry| entry.task_id)
        .collect::<Vec<_>>();
    let order_match_count = actual_order
        .iter()
        .zip(sample.expected_topology_order.iter())
        .filter(|(actual_task_id, expected_task_id)| actual_task_id == expected_task_id)
        .count();
    let correctness = if sample.expected_topology_order.is_empty() {
        1.0
    } else {
        order_match_count as f64 / sample.expected_topology_order.len() as f64
    };
    let performance = if snapshot.total_estimated_cost_us > 0.0 {
        snapshot.critical_path_cost_us / snapshot.total_estimated_cost_us
    } else {
        0.0
    };
    let degradation = if records.len() == sample.expected_snapshot.expected_trace_record_count {
        1.0
    } else {
        0.0
    };
    let passes = correctness >= 1.0 && performance >= 0.88 && degradation >= 0.99;

    format!(
        concat!(
            "{{\n",
            "  \"schema_version\": 1,\n",
            "  \"gate_count\": 3,\n",
            "  \"object_type\": \"hala.scheduler_acceptance_profile\",\n",
            "  \"stage_name\": \"foundation_freeze\",\n",
            "  \"diagnostic_tag\": \"foundation-freeze\",\n",
            "  \"version_trace\": \"freeze.1\",\n",
            "  \"runtime_contract\": \"hala.runtime.v1\",\n",
            "  \"error_contract\": \"hala.error.v1\",\n",
            "  \"passes\": {},\n",
            "  \"gates\": [\n",
            "    {{\n",
            "      \"axis\": \"correctness\",\n",
            "      \"label\": \"dag_replay_match_rate\",\n",
            "      \"minimum_pass\": 1.0,\n",
            "      \"stretch_goal\": 1.0,\n",
            "      \"observed_value\": {},\n",
            "      \"unit\": \"ratio\"\n",
            "    }},\n",
            "    {{\n",
            "      \"axis\": \"performance_ceiling\",\n",
            "      \"label\": \"useful_work_share\",\n",
            "      \"minimum_pass\": 0.88,\n",
            "      \"stretch_goal\": 0.95,\n",
            "      \"observed_value\": {},\n",
            "      \"unit\": \"ratio\"\n",
            "    }},\n",
            "    {{\n",
            "      \"axis\": \"degradation_stability\",\n",
            "      \"label\": \"fallback_success_rate\",\n",
            "      \"minimum_pass\": 0.99,\n",
            "      \"stretch_goal\": 0.995,\n",
            "      \"observed_value\": {},\n",
            "      \"unit\": \"ratio\"\n",
            "    }}\n",
            "  ]\n",
            "}}"
        ),
        hala_scheduler_json_bool_name(passes),
        hala_scheduler_json_f64(correctness),
        hala_scheduler_json_f64(performance),
        hala_scheduler_json_f64(degradation),
    )
}

fn hala_scheduler_acceptance_evidence_json_from_sample(
    sample: &SchedulerAcceptanceSampleAsset,
    snapshot: &SchedulerSnapshotAsset,
    entries: &[SchedulerTopologyEntryAsset],
    records: &[SchedulerTraceRecordAsset],
) -> String {
    let object_type = hala_scheduler_runtime_payload_object_type("scheduler_acceptance_evidence")
        .unwrap_or("hala.scheduler_acceptance_evidence");
    let actual_order = entries
        .iter()
        .map(|entry| entry.task_id)
        .collect::<Vec<_>>();
    let actual_trace_record_count = records.len();
    let critical_path_matches =
        snapshot.critical_path_cost_us == sample.expected_snapshot.critical_path_cost_us;
    let task_count_matches = snapshot.task_count == sample.expected_snapshot.task_count;
    let dependency_count_matches =
        snapshot.dependency_count == sample.expected_snapshot.dependency_count;
    let depth_matches =
        snapshot.max_dependency_depth == sample.expected_snapshot.max_dependency_depth;
    let topology_passes = actual_order == sample.expected_topology_order;
    let trace_passes =
        actual_trace_record_count == sample.expected_snapshot.expected_trace_record_count;
    let snapshot_passes =
        task_count_matches && dependency_count_matches && depth_matches && critical_path_matches;

    format!(
        concat!(
            "{{\n",
            "  \"schema_version\": 1,\n",
            "  \"graph_id\": {},\n",
            "  \"object_type\": \"{}\",\n",
            "  \"workflow_id\": \"{}\",\n",
            "  \"version_trace\": \"freeze.1\",\n",
            "  \"runtime_contract\": \"hala.runtime.v1\",\n",
            "  \"error_contract\": \"hala.error.v1\",\n",
            "  \"snapshot_matches\": {{\n",
            "    \"task_count\": {},\n",
            "    \"dependency_count\": {},\n",
            "    \"max_dependency_depth\": {},\n",
            "    \"critical_path_cost_us\": {}\n",
            "  }},\n",
            "  \"snapshot_passes\": {},\n",
            "  \"expected_topology_order\": {},\n",
            "  \"actual_topology_order\": {},\n",
            "  \"topology_passes\": {},\n",
            "  \"expected_trace_record_count\": {},\n",
            "  \"actual_trace_record_count\": {},\n",
            "  \"trace_passes\": {}\n",
            "}}"
        ),
        snapshot.graph_id,
        hala_scheduler_json_escape(object_type),
        hala_scheduler_json_escape(&sample.sample_name),
        hala_scheduler_json_bool_name(task_count_matches),
        hala_scheduler_json_bool_name(dependency_count_matches),
        hala_scheduler_json_bool_name(depth_matches),
        hala_scheduler_json_bool_name(critical_path_matches),
        hala_scheduler_json_bool_name(snapshot_passes),
        hala_scheduler_json_u64_array(&sample.expected_topology_order),
        hala_scheduler_json_u64_array(&actual_order),
        hala_scheduler_json_bool_name(topology_passes),
        sample.expected_snapshot.expected_trace_record_count,
        actual_trace_record_count,
        hala_scheduler_json_bool_name(trace_passes),
    )
}

fn hala_scheduler_runtime_json(workflow_id: &str, runtime: &SchedulerRuntimeAsset) -> String {
    let gpu_job_ticket_json = runtime.gpu_job_ticket_json.as_deref().unwrap_or("null");

    format!(
        concat!(
            "{{\n",
            "  \"workflow_id\": \"{}\",\n",
            "  \"task_graph_snapshot\": {},\n",
            "  \"schedule_log\": {},\n",
            "  \"scheduler_topology_chain\": {},\n",
            "  \"device_capability_catalog\": {},\n",
            "  \"device_topology_snapshot\": {},\n",
            "  \"gpu_job_ticket\": {},\n",
            "  \"topology\": {},\n",
            "  \"scheduler_acceptance_profile\": {},\n",
            "  \"scheduler_acceptance_evidence\": {},\n",
            "  \"acceptance_profile\": {},\n",
            "  \"acceptance_evidence\": {}\n",
            "}}"
        ),
        hala_scheduler_json_escape(workflow_id),
        runtime.task_graph_snapshot_json,
        runtime.schedule_log_json,
        runtime.scheduler_topology_chain_json,
        runtime.device_capability_catalog_json,
        runtime.device_topology_snapshot_json,
        gpu_job_ticket_json,
        runtime.scheduler_topology_chain_json,
        runtime.scheduler_acceptance_profile_json,
        runtime.scheduler_acceptance_evidence_json,
        runtime.scheduler_acceptance_profile_json,
        runtime.scheduler_acceptance_evidence_json,
    )
}

fn hala_scheduler_workflow_runtime_asset(name: &str) -> io::Result<SchedulerRuntimeAsset> {
    let (sample, snapshot, entries, records) = hala_scheduler_build_runtime_model(name)?;
    let task_graph_snapshot_json = hala_scheduler_snapshot_json(&snapshot);
    let schedule_log_json =
        hala_scheduler_schedule_log_payload_json(name, snapshot.graph_id, &records);
    let device_capability_catalog_json = hala_scheduler_device_catalog_json(name)?;
    let scheduler_topology_chain_json =
        hala_scheduler_topology_json(name, snapshot.graph_id, &snapshot.graph_name, &entries);
    let device_topology_snapshot_json =
        hala_scheduler_build_device_topology_snapshot_json(name, &device_capability_catalog_json)?;
    let gpu_job_ticket_json = hala_scheduler_build_gpu_job_ticket_json(&sample, &entries);
    let acceptance_profile_json =
        hala_scheduler_acceptance_profile_json_from_sample(&sample, &snapshot, &entries, &records);
    let acceptance_evidence_json =
        hala_scheduler_acceptance_evidence_json_from_sample(&sample, &snapshot, &entries, &records);

    Ok(SchedulerRuntimeAsset {
        task_graph_snapshot_json,
        schedule_log_json,
        scheduler_topology_chain_json,
        device_capability_catalog_json,
        device_topology_snapshot_json,
        gpu_job_ticket_json,
        scheduler_acceptance_profile_json: acceptance_profile_json,
        scheduler_acceptance_evidence_json: acceptance_evidence_json,
    })
}

fn hala_scheduler_runtime_archive_object_type(name: &str) -> Option<&'static str> {
    match name {
        "task_graph_snapshot" => Some("hala.task_graph_snapshot_archive"),
        "schedule_log" => Some("hala.schedule_log_archive"),
        "scheduler_topology_chain" => Some("hala.scheduler_topology_chain_archive"),
        "device_capability_catalog" => Some("hala.device_capability_catalog_archive"),
        "device_topology_snapshot" => Some("hala.device_topology_snapshot_archive"),
        "gpu_job_ticket" => Some("hala.gpu_job_ticket_archive"),
        "scheduler_acceptance_profile" => Some("hala.scheduler_acceptance_profile_archive"),
        "scheduler_acceptance_evidence" => Some("hala.scheduler_acceptance_evidence_archive"),
        _ => None,
    }
}

fn hala_scheduler_runtime_payload_object_type(name: &str) -> Option<&'static str> {
    match name {
        "task_graph_snapshot" => Some("hala.task_graph_snapshot"),
        "schedule_log" => Some("hala.schedule_log"),
        "scheduler_topology_chain" => Some("hala.scheduler_topology_chain"),
        "device_capability_catalog" => Some("hala.device_capability_catalog"),
        "device_topology_snapshot" => Some("hala.device_topology_snapshot"),
        "gpu_job_ticket" => Some("hala.gpu_job_ticket"),
        "scheduler_acceptance_profile" => Some("hala.scheduler_acceptance_profile"),
        "scheduler_acceptance_evidence" => Some("hala.scheduler_acceptance_evidence"),
        _ => None,
    }
}

fn hala_scheduler_asset_root() -> io::Result<PathBuf> {
    let root = PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("../../src/hala/parallel/assets");
    match root.canonicalize() {
        Ok(path) => Ok(path),
        Err(_) => Ok(root),
    }
}

fn hala_scheduler_asset_path_internal(name: &str) -> io::Result<Option<PathBuf>> {
    let Some(file_name) = hala_scheduler_asset_file(name) else {
        return Ok(None);
    };
    let path = hala_scheduler_asset_root()?.join(file_name);
    let resolved = path.canonicalize().unwrap_or(path);
    Ok(Some(resolved))
}

fn hala_scheduler_asset_manifest_json() -> String {
    let manifest = hala_scheduler_asset_manifest();
    let mut json = String::from("[\n");

    for (index, entry) in manifest.iter().enumerate() {
        if index > 0 {
            json.push_str(",\n");
        }
        let _ = write!(
            &mut json,
            "  {{\n    \"asset_name\": \"{}\",\n    \"version\": \"{}\",\n    \"sha256\": \"{}\"\n  }}",
            hala_scheduler_json_escape(entry.asset_name),
            hala_scheduler_json_escape(entry.version),
            hala_scheduler_json_escape(&entry.sha256)
        );
    }

    json.push_str("\n]");
    json
}

fn hala_scheduler_formal_objects_json(objects: &[SchedulerFormalObject]) -> String {
    let mut json = String::from("[\n");

    for (index, object) in objects.iter().enumerate() {
        if index > 0 {
            json.push_str(",\n");
        }

        let workflow_lines = object
            .required_by_workflows
            .iter()
            .map(|workflow| format!("      \"{}\"", hala_scheduler_json_escape(workflow)))
            .collect::<Vec<_>>()
            .join(",\n");
        let integration_target_lines = object
            .integration_targets
            .iter()
            .map(|target| format!("      \"{}\"", hala_scheduler_json_escape(target)))
            .collect::<Vec<_>>()
            .join(",\n");

        let _ = write!(
            &mut json,
            "  {{\n    \"object_name\": \"{}\",\n    \"object_type\": \"{}\",\n    \"asset_name\": \"{}\",\n    \"asset_path\": \"{}\",\n    \"commitment\": \"{}\",\n    \"required_by_workflows\": [\n{}\n    ],\n    \"integration_targets\": [\n{}\n    ],\n    \"version\": \"{}\",\n    \"digest\": \"{}\"\n  }}",
            hala_scheduler_json_escape(&object.object_name),
            hala_scheduler_json_escape(&object.object_type),
            hala_scheduler_json_escape(&object.asset_name),
            hala_scheduler_json_escape(&object.asset_path),
            hala_scheduler_json_escape(&object.commitment),
            workflow_lines,
            integration_target_lines,
            hala_scheduler_json_escape(&object.version),
            hala_scheduler_json_escape(&object.digest)
        );
    }

    json.push_str("\n]");
    json
}

pub fn hala_scheduler_asset_names() -> &'static [&'static str] {
    &[
        "task_graph_definition_spec",
        "thread_pool_config_templates",
        "device_capability_catalog_template",
        "device_topology_snapshot_template",
        "gpu_job_ticket_template",
        "operator_promotion_list",
        "scheduler_workspace_entry",
        "scheduler_acceptance_gates",
        "scheduler_acceptance_samples",
        "scheduler_foundation_freeze_manifest",
        "scheduler_foundation_packet",
    ]
}

pub fn hala_scheduler_asset(name: &str) -> Option<&'static str> {
    match name {
        "task_graph_definition_spec" => Some(TASK_GRAPH_DEFINITION_SPEC_JSON),
        "thread_pool_config_templates" => Some(THREAD_POOL_CONFIG_TEMPLATES_JSON),
        "device_capability_catalog_template" => Some(DEVICE_CAPABILITY_CATALOG_TEMPLATE_JSON),
        "device_topology_snapshot_template" => Some(DEVICE_TOPOLOGY_SNAPSHOT_TEMPLATE_JSON),
        "gpu_job_ticket_template" => Some(GPU_JOB_TICKET_TEMPLATE_JSON),
        "operator_promotion_list" => Some(OPERATOR_PROMOTION_LIST_JSON),
        "scheduler_workspace_entry" => Some(SCHEDULER_WORKSPACE_ENTRY_JSON),
        "scheduler_acceptance_gates" => Some(SCHEDULER_ACCEPTANCE_GATES_JSON),
        "scheduler_acceptance_samples" => Some(SCHEDULER_ACCEPTANCE_SAMPLES_JSON),
        "scheduler_foundation_freeze_manifest" => Some(SCHEDULER_FOUNDATION_FREEZE_MANIFEST_JSON),
        "scheduler_foundation_packet" => Some(SCHEDULER_FOUNDATION_PACKET_JSON),
        _ => None,
    }
}

pub fn hala_scheduler_asset_path(name: &str) -> io::Result<Option<String>> {
    Ok(hala_scheduler_asset_path_internal(name)?.map(|path| path.display().to_string()))
}

pub fn hala_scheduler_asset_version(name: &str) -> Option<&'static str> {
    hala_scheduler_asset(name).and_then(|text| hala_scheduler_json_string_field(text, "version"))
}

pub fn hala_scheduler_asset_digest(name: &str) -> Option<String> {
    hala_scheduler_asset(name).map(hala_scheduler_sha256_hex)
}

pub fn hala_scheduler_asset_manifest() -> Vec<SchedulerAssetManifestEntry> {
    hala_scheduler_asset_names()
        .iter()
        .filter_map(|name| {
            Some(SchedulerAssetManifestEntry {
                asset_name: *name,
                version: hala_scheduler_asset_version(name)?,
                sha256: hala_scheduler_asset_digest(name)?,
            })
        })
        .collect()
}

pub fn hala_scheduler_assets() -> BTreeMap<&'static str, &'static str> {
    let mut assets = BTreeMap::new();
    for name in hala_scheduler_asset_names() {
        if let Some(value) = hala_scheduler_asset(name) {
            assets.insert(*name, value);
        }
    }
    assets
}

pub fn hala_scheduler_compare_assets<K, V>(
    left: &BTreeMap<K, V>,
    right: &BTreeMap<K, V>,
) -> SchedulerAssetComparison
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
        let left_value = &left_map[name];
        let right_value = &right_map[name];
        if left_value != right_value {
            changed.push(SchedulerAssetDiffEntry {
                asset_name: name.clone(),
                left_digest: hala_scheduler_sha256_hex(left_value),
                right_digest: hala_scheduler_sha256_hex(right_value),
            });
        }
    }

    SchedulerAssetComparison {
        added: right_names.difference(&left_names).cloned().collect(),
        removed: left_names.difference(&right_names).cloned().collect(),
        changed,
    }
}

pub fn hala_scheduler_thread_pool_template_names() -> Vec<String> {
    hala_scheduler_array_object_names(
        THREAD_POOL_CONFIG_TEMPLATES_JSON,
        "templates",
        "template_name",
    )
}

pub fn hala_scheduler_thread_pool_config_templates() -> &'static str {
    THREAD_POOL_CONFIG_TEMPLATES_JSON
}

pub fn hala_scheduler_thread_pool_template(name: &str) -> Option<String> {
    hala_scheduler_find_object_in_array(
        THREAD_POOL_CONFIG_TEMPLATES_JSON,
        "templates",
        "template_name",
        name,
    )
    .or_else(|| {
        hala_scheduler_find_object_in_array(
            THREAD_POOL_CONFIG_TEMPLATES_JSON,
            "templates",
            "workflow",
            name,
        )
    })
}

pub fn hala_scheduler_acceptance_sample_names() -> Vec<String> {
    hala_scheduler_array_object_names(SCHEDULER_ACCEPTANCE_SAMPLES_JSON, "samples", "sample_name")
}

pub fn hala_scheduler_acceptance_samples() -> &'static str {
    SCHEDULER_ACCEPTANCE_SAMPLES_JSON
}

pub fn hala_scheduler_acceptance_sample(name: &str) -> Option<String> {
    hala_scheduler_find_object_in_array(
        SCHEDULER_ACCEPTANCE_SAMPLES_JSON,
        "samples",
        "sample_name",
        name,
    )
}

pub fn hala_scheduler_task_graph_definition_spec() -> &'static str {
    TASK_GRAPH_DEFINITION_SPEC_JSON
}

pub fn hala_scheduler_device_capability_catalog_template() -> &'static str {
    DEVICE_CAPABILITY_CATALOG_TEMPLATE_JSON
}

pub fn hala_scheduler_device_topology_snapshot_template() -> &'static str {
    DEVICE_TOPOLOGY_SNAPSHOT_TEMPLATE_JSON
}

pub fn hala_scheduler_gpu_job_ticket_template() -> &'static str {
    GPU_JOB_TICKET_TEMPLATE_JSON
}

pub fn hala_scheduler_operator_promotion_list() -> &'static str {
    OPERATOR_PROMOTION_LIST_JSON
}

pub fn hala_scheduler_acceptance_gates() -> &'static str {
    SCHEDULER_ACCEPTANCE_GATES_JSON
}

pub fn hala_scheduler_workspace_entry() -> &'static str {
    SCHEDULER_WORKSPACE_ENTRY_JSON
}

pub fn hala_scheduler_workspace_routes() -> Vec<SchedulerWorkspaceRoute> {
    let mut routes = Vec::new();

    if let Some(array_text) =
        hala_scheduler_extract_named_array(SCHEDULER_WORKSPACE_ENTRY_JSON, "routes")
    {
        for object_text in hala_scheduler_json_array_objects(array_text) {
            routes.push(SchedulerWorkspaceRoute {
                route_id: hala_scheduler_json_string_field_owned(object_text, "route_id")
                    .unwrap_or_default(),
                target: hala_scheduler_json_string_field_owned(object_text, "target")
                    .unwrap_or_default(),
                source: hala_scheduler_json_string_field_owned(object_text, "source")
                    .unwrap_or_default(),
                object_types: hala_scheduler_json_string_array_field(object_text, "object_types")
                    .unwrap_or_default(),
            });
        }
    }

    routes
}

pub fn hala_scheduler_workspace_route(route_id: &str) -> Option<SchedulerWorkspaceRoute> {
    hala_scheduler_workspace_routes()
        .into_iter()
        .find(|route| route.route_id == route_id)
}

pub fn hala_scheduler_foundation_manifest() -> &'static str {
    SCHEDULER_FOUNDATION_FREEZE_MANIFEST_JSON
}

pub fn hala_scheduler_foundation_packet() -> &'static str {
    SCHEDULER_FOUNDATION_PACKET_JSON
}

fn hala_scheduler_public_asset_names() -> BTreeSet<String> {
    hala_scheduler_json_string_array_field(hala_scheduler_foundation_manifest(), "public_assets")
        .unwrap_or_default()
        .into_iter()
        .collect()
}

pub fn hala_scheduler_public_foundation_packet() -> io::Result<String> {
    let formal_objects: Vec<SchedulerFormalObject> = hala_scheduler_formal_objects()?
        .into_iter()
        .filter(|object| object.commitment == "public_mainline")
        .collect();
    let public_capability_commitments = match hala_scheduler_extract_named_array(
        hala_scheduler_foundation_packet(),
        "capability_commitments",
    ) {
        Some(array_text) => {
            let filtered = hala_scheduler_json_array_objects(array_text)
                .into_iter()
                .filter(|object_text| {
                    hala_scheduler_json_string_field_owned(object_text, "commitment").as_deref()
                        == Some("public_mainline")
                })
                .map(|object_text| object_text.replace('\n', "\n  "))
                .collect::<Vec<_>>();
            if filtered.is_empty() {
                "[]".to_string()
            } else {
                format!("[\n  {}\n]", filtered.join(",\n  "))
            }
        }
        None => "[]".to_string(),
    };
    let formal_objects_json = hala_scheduler_formal_objects_json(&formal_objects);
    let packet = hala_scheduler_foundation_packet();
    let object_type = hala_scheduler_json_string_field(packet, "object_type")
        .unwrap_or("hala.scheduler_foundation_packet");
    let version =
        hala_scheduler_json_string_field(packet, "version").unwrap_or("1.0.0-foundation-freeze");
    let packet_id =
        hala_scheduler_json_string_field(packet, "packet_id").unwrap_or("P1-SCHED-FOUNDATION-001");
    let stage = hala_scheduler_json_string_field(packet, "stage").unwrap_or("foundation_freeze");
    let public_capabilities =
        hala_scheduler_extract_named_array(packet, "public_capabilities").unwrap_or("[]");
    let stage_deliverables =
        hala_scheduler_extract_named_array(packet, "stage_deliverables").unwrap_or("[]");
    let external_bridges =
        hala_scheduler_extract_named_array(packet, "external_bridges").unwrap_or("[]");
    let coordination_contracts =
        hala_scheduler_extract_named_array(packet, "coordination_contracts").unwrap_or("[]");
    let shared_foundation_recovery_points =
        hala_scheduler_extract_named_array(packet, "shared_foundation_recovery_points")
            .unwrap_or("[]");
    let integration_targets =
        hala_scheduler_extract_named_array(packet, "integration_targets").unwrap_or("[]");
    let role_targets = hala_scheduler_extract_named_array(packet, "role_targets").unwrap_or("[]");
    let reference_profiles =
        hala_scheduler_extract_named_array(packet, "reference_profiles").unwrap_or("[]");
    let hardware_evaluation_lanes =
        hala_scheduler_extract_named_array(packet, "hardware_evaluation_lanes").unwrap_or("[]");
    let phase_progression =
        hala_scheduler_extract_named_array(packet, "phase_progression").unwrap_or("[]");
    let asset_paths = hala_scheduler_extract_named_array(packet, "asset_paths").unwrap_or("[]");

    Ok(format!(
        "{{\n  \"object_type\": \"{}\",\n  \"version\": \"{}\",\n  \"packet_id\": \"{}\",\n  \"stage\": \"{}\",\n  \"public_capabilities\": {},\n  \"capability_commitments\": {},\n  \"formal_objects\": {},\n  \"stage_deliverables\": {},\n  \"external_bridges\": {},\n  \"coordination_contracts\": {},\n  \"shared_foundation_recovery_points\": {},\n  \"integration_targets\": {},\n  \"role_targets\": {},\n  \"reference_profiles\": {},\n  \"hardware_evaluation_lanes\": {},\n  \"phase_progression\": {},\n  \"asset_paths\": {}\n}}",
        hala_scheduler_json_escape(object_type),
        hala_scheduler_json_escape(version),
        hala_scheduler_json_escape(packet_id),
        hala_scheduler_json_escape(stage),
        public_capabilities,
        public_capability_commitments,
        formal_objects_json,
        stage_deliverables,
        external_bridges,
        coordination_contracts,
        shared_foundation_recovery_points,
        integration_targets,
        role_targets,
        reference_profiles,
        hardware_evaluation_lanes,
        phase_progression,
        asset_paths,
    ))
}

pub fn hala_scheduler_acceptance_profile_json(name: &str) -> io::Result<Option<String>> {
    if hala_scheduler_acceptance_sample(name).is_none() {
        return Ok(None);
    }
    let runtime = hala_scheduler_workflow_runtime_asset(name)?;
    Ok(Some(runtime.scheduler_acceptance_profile_json))
}

pub fn hala_scheduler_acceptance_evidence_json(name: &str) -> io::Result<Option<String>> {
    if hala_scheduler_acceptance_sample(name).is_none() {
        return Ok(None);
    }
    let runtime = hala_scheduler_workflow_runtime_asset(name)?;
    Ok(Some(runtime.scheduler_acceptance_evidence_json))
}

pub fn hala_scheduler_task_graph_snapshot_json(name: &str) -> io::Result<Option<String>> {
    if hala_scheduler_acceptance_sample(name).is_none() {
        return Ok(None);
    }
    let runtime = hala_scheduler_workflow_runtime_asset(name)?;
    Ok(Some(runtime.task_graph_snapshot_json))
}

pub fn hala_scheduler_schedule_log_json(name: &str) -> io::Result<Option<String>> {
    if hala_scheduler_acceptance_sample(name).is_none() {
        return Ok(None);
    }
    let runtime = hala_scheduler_workflow_runtime_asset(name)?;
    Ok(Some(runtime.schedule_log_json))
}

pub fn hala_scheduler_topology_chain_json(name: &str) -> io::Result<Option<String>> {
    if hala_scheduler_acceptance_sample(name).is_none() {
        return Ok(None);
    }
    let runtime = hala_scheduler_workflow_runtime_asset(name)?;
    Ok(Some(runtime.scheduler_topology_chain_json))
}

pub fn hala_scheduler_device_capability_catalog_json(name: &str) -> io::Result<Option<String>> {
    if hala_scheduler_acceptance_sample(name).is_none() {
        return Ok(None);
    }
    let runtime = hala_scheduler_workflow_runtime_asset(name)?;
    Ok(Some(runtime.device_capability_catalog_json))
}

pub fn hala_scheduler_device_topology_snapshot_json(name: &str) -> io::Result<Option<String>> {
    if hala_scheduler_acceptance_sample(name).is_none() {
        return Ok(None);
    }
    let runtime = hala_scheduler_workflow_runtime_asset(name)?;
    Ok(Some(runtime.device_topology_snapshot_json))
}

pub fn hala_scheduler_gpu_job_ticket_json(name: &str) -> io::Result<Option<String>> {
    if hala_scheduler_acceptance_sample(name).is_none() {
        return Ok(None);
    }
    let runtime = hala_scheduler_workflow_runtime_asset(name)?;
    Ok(runtime.gpu_job_ticket_json)
}

pub fn hala_scheduler_formal_objects() -> io::Result<Vec<SchedulerFormalObject>> {
    let packet_version =
        hala_scheduler_json_string_field(SCHEDULER_FOUNDATION_PACKET_JSON, "version")
            .unwrap_or("1.0.0-foundation-freeze")
            .to_string();
    let formal_object_names = hala_scheduler_array_object_names(
        SCHEDULER_FOUNDATION_PACKET_JSON,
        "formal_objects",
        "object_name",
    );
    let mut objects = Vec::new();

    for object_name in formal_object_names {
        let Some(object_json) = hala_scheduler_find_object_in_array(
            SCHEDULER_FOUNDATION_PACKET_JSON,
            "formal_objects",
            "object_name",
            &object_name,
        ) else {
            continue;
        };

        let asset_name = match hala_scheduler_json_string_field_owned(&object_json, "asset_name") {
            Some(value) => value,
            None => continue,
        };
        let object_type = hala_scheduler_json_string_field_owned(&object_json, "object_type")
            .unwrap_or_else(|| object_name.clone());
        let asset_path =
            hala_scheduler_json_string_field_owned(&object_json, "asset_path").unwrap_or_default();
        let commitment = hala_scheduler_json_string_field_owned(&object_json, "commitment")
            .unwrap_or_else(|| "internal_validation".to_string());
        let required_by_workflows =
            hala_scheduler_json_string_array_field(&object_json, "required_by_workflows")
                .unwrap_or_default();
        let integration_targets =
            hala_scheduler_json_string_array_field(&object_json, "integration_targets")
                .unwrap_or_default();
        let (version, digest) = match hala_scheduler_asset(&asset_name) {
            Some(asset_text) => (
                hala_scheduler_asset_version(&asset_name)
                    .unwrap_or(packet_version.as_str())
                    .to_string(),
                hala_scheduler_asset_digest(&asset_name)
                    .unwrap_or_else(|| hala_scheduler_sha256_hex(asset_text)),
            ),
            None => match hala_scheduler_runtime_archive_json(&object_name)? {
                Some(runtime_json) => (
                    packet_version.clone(),
                    hala_scheduler_sha256_hex(&runtime_json),
                ),
                None => (
                    packet_version.clone(),
                    hala_scheduler_sha256_hex(&object_json),
                ),
            },
        };

        objects.push(SchedulerFormalObject {
            object_name,
            object_type,
            asset_name,
            asset_path,
            commitment,
            required_by_workflows,
            integration_targets,
            version,
            digest,
        });
    }

    Ok(objects)
}

pub fn hala_scheduler_formal_object(
    object_name: &str,
) -> io::Result<Option<SchedulerFormalObject>> {
    Ok(hala_scheduler_formal_objects()?
        .into_iter()
        .find(|object| object.object_name == object_name))
}

pub fn hala_scheduler_formal_object_payload_json(object_name: &str) -> io::Result<Option<String>> {
    let Some(formal_object) = hala_scheduler_formal_object(object_name)? else {
        return Ok(None);
    };

    if hala_scheduler_runtime_archive_object_type(object_name).is_some() {
        return hala_scheduler_runtime_archive_json(object_name);
    }

    if let Some(template_name) = object_name.strip_prefix("thread_pool_template.") {
        return Ok(hala_scheduler_thread_pool_template(template_name));
    }

    Ok(hala_scheduler_asset(&formal_object.asset_name).map(str::to_string))
}

pub fn hala_scheduler_public_capabilities() -> Vec<String> {
    hala_scheduler_json_string_array_field(SCHEDULER_FOUNDATION_PACKET_JSON, "public_capabilities")
        .unwrap_or_default()
}

pub fn hala_scheduler_internal_validation_capabilities() -> Vec<String> {
    hala_scheduler_json_string_array_field(
        SCHEDULER_FOUNDATION_PACKET_JSON,
        "internal_validation_capabilities",
    )
    .unwrap_or_default()
}

pub fn hala_scheduler_capability_commitments() -> Vec<SchedulerCapabilityCommitment> {
    let mut commitments = Vec::new();

    if let Some(array_text) = hala_scheduler_extract_named_array(
        SCHEDULER_FOUNDATION_PACKET_JSON,
        "capability_commitments",
    ) {
        for object_text in hala_scheduler_json_array_objects(array_text) {
            commitments.push(SchedulerCapabilityCommitment {
                capability_id: hala_scheduler_json_string_field_owned(object_text, "capability_id")
                    .unwrap_or_default(),
                commitment: hala_scheduler_json_string_field_owned(object_text, "commitment")
                    .unwrap_or_default(),
                stage: hala_scheduler_json_string_field_owned(object_text, "stage")
                    .unwrap_or_default(),
                promotion_stage: hala_scheduler_json_string_field_owned(
                    object_text,
                    "promotion_stage",
                )
                .unwrap_or_default(),
                related_objects: hala_scheduler_json_string_array_field(
                    object_text,
                    "related_objects",
                )
                .unwrap_or_default(),
                related_workflows: hala_scheduler_json_string_array_field(
                    object_text,
                    "related_workflows",
                )
                .unwrap_or_default(),
                entry_criteria: hala_scheduler_json_string_array_field(
                    object_text,
                    "entry_criteria",
                )
                .unwrap_or_default(),
            });
        }
    }

    commitments
}

pub fn hala_scheduler_capability_commitment(
    capability_id: &str,
) -> Option<SchedulerCapabilityCommitment> {
    hala_scheduler_capability_commitments()
        .into_iter()
        .find(|commitment| commitment.capability_id == capability_id)
}

pub fn hala_scheduler_pending_promotion_capability_ids() -> Vec<String> {
    let mut capability_ids = hala_scheduler_capability_commitments()
        .into_iter()
        .filter_map(|commitment| {
            if commitment.commitment == "internal_validation"
                && commitment.promotion_stage == "first_usable_capabilities"
                && !commitment.capability_id.is_empty()
            {
                Some(commitment.capability_id)
            } else {
                None
            }
        })
        .collect::<Vec<_>>();
    capability_ids.sort();
    capability_ids
}

pub fn hala_scheduler_stage_deliverables() -> Vec<SchedulerStageDeliverable> {
    let mut deliverables = Vec::new();

    if let Some(array_text) =
        hala_scheduler_extract_named_array(SCHEDULER_FOUNDATION_PACKET_JSON, "stage_deliverables")
    {
        for object_text in hala_scheduler_json_array_objects(array_text) {
            deliverables.push(SchedulerStageDeliverable {
                deliverable_id: hala_scheduler_json_string_field_owned(
                    object_text,
                    "deliverable_id",
                )
                .unwrap_or_default(),
                category: hala_scheduler_json_string_field_owned(object_text, "category")
                    .unwrap_or_default(),
                asset_path: hala_scheduler_json_string_field_owned(object_text, "asset_path")
                    .unwrap_or_default(),
                stage: hala_scheduler_json_string_field_owned(object_text, "stage")
                    .unwrap_or_default(),
                commitment: hala_scheduler_json_string_field_owned(object_text, "commitment")
                    .unwrap_or_default(),
                audience: hala_scheduler_json_string_array_field(object_text, "audience")
                    .unwrap_or_default(),
            });
        }
    }

    deliverables
}

pub fn hala_scheduler_stage_deliverable(deliverable_id: &str) -> Option<SchedulerStageDeliverable> {
    hala_scheduler_stage_deliverables()
        .into_iter()
        .find(|deliverable| deliverable.deliverable_id == deliverable_id)
}

pub fn hala_scheduler_coordination_contracts() -> Vec<SchedulerCoordinationContract> {
    let mut contracts = Vec::new();

    if let Some(array_text) = hala_scheduler_extract_named_array(
        SCHEDULER_FOUNDATION_PACKET_JSON,
        "coordination_contracts",
    ) {
        for object_text in hala_scheduler_json_array_objects(array_text) {
            contracts.push(SchedulerCoordinationContract {
                contract_id: hala_scheduler_json_string_field_owned(object_text, "contract_id")
                    .unwrap_or_default(),
                counterpart: hala_scheduler_json_string_field_owned(object_text, "counterpart")
                    .unwrap_or_default(),
                relationship: hala_scheduler_json_string_field_owned(object_text, "relationship")
                    .unwrap_or_default(),
                frozen_assets: hala_scheduler_json_string_array_field(object_text, "frozen_assets")
                    .unwrap_or_default(),
                exit_condition: hala_scheduler_json_string_field_owned(
                    object_text,
                    "exit_condition",
                )
                .unwrap_or_default(),
            });
        }
    }

    contracts
}

pub fn hala_scheduler_coordination_contract(
    contract_id: &str,
) -> Option<SchedulerCoordinationContract> {
    hala_scheduler_coordination_contracts()
        .into_iter()
        .find(|contract| contract.contract_id == contract_id)
}

pub fn hala_scheduler_shared_foundation_recovery_points(
) -> Vec<SchedulerSharedFoundationRecoveryPoint> {
    let mut recovery_points = Vec::new();

    if let Some(array_text) = hala_scheduler_extract_named_array(
        SCHEDULER_FOUNDATION_PACKET_JSON,
        "shared_foundation_recovery_points",
    ) {
        for object_text in hala_scheduler_json_array_objects(array_text) {
            recovery_points.push(SchedulerSharedFoundationRecoveryPoint {
                scheduler_surface: hala_scheduler_json_string_field_owned(
                    object_text,
                    "scheduler_surface",
                )
                .unwrap_or_default(),
                shared_foundation: hala_scheduler_json_string_field_owned(
                    object_text,
                    "shared_foundation",
                )
                .unwrap_or_default(),
                freeze_rule: hala_scheduler_json_string_field_owned(object_text, "freeze_rule")
                    .unwrap_or_default(),
                exit_condition: hala_scheduler_json_string_field_owned(
                    object_text,
                    "exit_condition",
                )
                .unwrap_or_default(),
            });
        }
    }

    recovery_points
}

pub fn hala_scheduler_shared_foundation_recovery_point(
    scheduler_surface: &str,
) -> Option<SchedulerSharedFoundationRecoveryPoint> {
    hala_scheduler_shared_foundation_recovery_points()
        .into_iter()
        .find(|point| point.scheduler_surface == scheduler_surface)
}

pub fn hala_scheduler_external_bridges() -> Vec<SchedulerExternalBridge> {
    let mut bridges = Vec::new();

    if let Some(array_text) =
        hala_scheduler_extract_named_array(SCHEDULER_FOUNDATION_PACKET_JSON, "external_bridges")
    {
        for object_text in hala_scheduler_json_array_objects(array_text) {
            bridges.push(SchedulerExternalBridge {
                bridge_id: hala_scheduler_json_string_field_owned(object_text, "bridge_id")
                    .unwrap_or_default(),
                upstream: hala_scheduler_json_string_field_owned(object_text, "upstream")
                    .unwrap_or_default(),
                scope: hala_scheduler_json_string_field_owned(object_text, "scope")
                    .unwrap_or_default(),
                commitment: hala_scheduler_json_string_field_owned(object_text, "commitment")
                    .unwrap_or_default(),
                replacement_plan: hala_scheduler_json_string_field_owned(
                    object_text,
                    "replacement_plan",
                )
                .unwrap_or_default(),
                exit_condition: hala_scheduler_json_string_field_owned(
                    object_text,
                    "exit_condition",
                )
                .unwrap_or_default(),
            });
        }
    }

    bridges
}

pub fn hala_scheduler_external_bridge(bridge_id: &str) -> Option<SchedulerExternalBridge> {
    hala_scheduler_external_bridges()
        .into_iter()
        .find(|bridge| bridge.bridge_id == bridge_id)
}

pub fn hala_scheduler_integration_targets() -> Vec<String> {
    hala_scheduler_native_string_values(
        unsafe { hala_sched_integration_target_count() },
        hala_sched_integration_target_at,
        "hala_sched_integration_target_at",
    )
    .unwrap_or_else(|_| {
        hala_scheduler_json_string_array_field(
            SCHEDULER_FOUNDATION_PACKET_JSON,
            "integration_targets",
        )
        .unwrap_or_default()
    })
}

pub fn hala_scheduler_role_targets() -> Vec<String> {
    hala_scheduler_native_string_values(
        unsafe { hala_sched_role_target_count() },
        hala_sched_role_target_at,
        "hala_sched_role_target_at",
    )
    .unwrap_or_else(|_| {
        hala_scheduler_json_string_array_field(SCHEDULER_FOUNDATION_PACKET_JSON, "role_targets")
            .unwrap_or_default()
    })
}

pub fn hala_scheduler_reference_profiles() -> Vec<String> {
    hala_scheduler_native_string_values(
        unsafe { hala_sched_reference_profile_count() },
        hala_sched_reference_profile_at,
        "hala_sched_reference_profile_at",
    )
    .unwrap_or_else(|_| {
        hala_scheduler_json_string_array_field(
            SCHEDULER_FOUNDATION_PACKET_JSON,
            "reference_profiles",
        )
        .unwrap_or_default()
    })
}

pub fn hala_scheduler_hardware_evaluation_lanes() -> Vec<String> {
    hala_scheduler_native_string_values(
        unsafe { hala_sched_hardware_evaluation_lane_count() },
        hala_sched_hardware_evaluation_lane_at,
        "hala_sched_hardware_evaluation_lane_at",
    )
    .unwrap_or_else(|_| {
        hala_scheduler_json_string_array_field(
            SCHEDULER_FOUNDATION_PACKET_JSON,
            "hardware_evaluation_lanes",
        )
        .unwrap_or_default()
    })
}

pub fn hala_scheduler_phase_progression() -> Vec<SchedulerPhaseProgressionStep> {
    let mut stages = Vec::new();

    if let Some(array_text) =
        hala_scheduler_extract_named_array(SCHEDULER_FOUNDATION_PACKET_JSON, "phase_progression")
    {
        for object_text in hala_scheduler_json_array_objects(array_text) {
            stages.push(SchedulerPhaseProgressionStep {
                stage: hala_scheduler_json_string_field_owned(object_text, "stage")
                    .unwrap_or_default(),
                focus: hala_scheduler_json_string_field_owned(object_text, "focus")
                    .unwrap_or_default(),
            });
        }
    }

    stages
}

pub fn hala_scheduler_delivery_coverage() -> BTreeMap<String, Vec<String>> {
    let mut coverage = BTreeMap::from([
        ("function".to_string(), Vec::new()),
        ("performance".to_string(), Vec::new()),
        ("diagnostic".to_string(), Vec::new()),
        ("document".to_string(), Vec::new()),
        ("template".to_string(), Vec::new()),
        ("public_sample".to_string(), Vec::new()),
        ("integration".to_string(), Vec::new()),
    ]);

    for deliverable in hala_scheduler_stage_deliverables() {
        if deliverable.category.is_empty() || deliverable.deliverable_id.is_empty() {
            continue;
        }
        coverage
            .entry(deliverable.category.clone())
            .or_default()
            .push(deliverable.deliverable_id);
    }

    coverage
}

pub fn hala_scheduler_first_usable_readiness_report(
) -> io::Result<SchedulerFirstUsableReadinessReport> {
    let packet_id = hala_scheduler_json_string_field(SCHEDULER_FOUNDATION_PACKET_JSON, "packet_id")
        .unwrap_or_default()
        .to_string();
    let current_stage = hala_scheduler_json_string_field(SCHEDULER_FOUNDATION_PACKET_JSON, "stage")
        .unwrap_or_default()
        .to_string();
    let target_stage = "first_usable_capabilities".to_string();
    let integrity = hala_scheduler_foundation_integrity_report()?;
    let delivery_coverage = hala_scheduler_delivery_coverage();
    let pending_promotion_capability_ids = hala_scheduler_pending_promotion_capability_ids();
    let mut blocking_bridge_ids = hala_scheduler_external_bridges()
        .into_iter()
        .filter_map(|item| {
            if item.bridge_id.is_empty() {
                None
            } else {
                Some(item.bridge_id)
            }
        })
        .collect::<Vec<_>>();
    let mut target_stage_focus = String::new();

    for step in hala_scheduler_phase_progression() {
        if step.stage == target_stage {
            target_stage_focus = step.focus;
            break;
        }
    }

    blocking_bridge_ids.sort();

    let missing_delivery_categories = [
        "function",
        "performance",
        "diagnostic",
        "document",
        "template",
        "public_sample",
        "integration",
    ]
    .into_iter()
    .filter_map(|category| match delivery_coverage.get(category) {
        Some(entries) if !entries.is_empty() => None,
        _ => Some(category.to_string()),
    })
    .collect::<Vec<_>>();

    let mut blocking_reasons = Vec::new();
    if !integrity.passes {
        blocking_reasons.push("foundation_integrity".to_string());
    }
    if !missing_delivery_categories.is_empty() {
        blocking_reasons.push("delivery_coverage".to_string());
    }
    if pending_promotion_capability_ids.is_empty() {
        blocking_reasons.push("promotion_candidates".to_string());
    }
    if !blocking_bridge_ids.is_empty() {
        blocking_reasons.push("external_bridges".to_string());
    }

    Ok(SchedulerFirstUsableReadinessReport {
        packet_id,
        current_stage,
        target_stage,
        target_stage_focus,
        status: if blocking_reasons.is_empty() {
            "ready".to_string()
        } else {
            "blocked".to_string()
        },
        foundation_integrity_passes: integrity.passes,
        acceptance_all_passed: integrity.passes,
        public_capability_count: hala_scheduler_public_capabilities().len(),
        internal_validation_capability_count: hala_scheduler_internal_validation_capabilities()
            .len(),
        deliverable_count: hala_scheduler_stage_deliverables().len(),
        external_bridge_count: blocking_bridge_ids.len(),
        integration_target_count: hala_scheduler_integration_targets().len(),
        reference_profile_count: hala_scheduler_reference_profiles().len(),
        hardware_evaluation_lane_count: hala_scheduler_hardware_evaluation_lanes().len(),
        pending_promotion_capability_ids,
        blocking_bridge_ids,
        missing_delivery_categories,
        blocking_reasons,
    })
}

pub fn hala_scheduler_first_usable_readiness_report_json() -> io::Result<String> {
    let report = hala_scheduler_first_usable_readiness_report()?;

    Ok(format!(
        "{{\n  \"object_type\": \"hala.scheduler_first_usable_readiness_report\",\n  \"packet_id\": \"{}\",\n  \"current_stage\": \"{}\",\n  \"target_stage\": \"{}\",\n  \"target_stage_focus\": \"{}\",\n  \"status\": \"{}\",\n  \"foundation_integrity_passes\": {},\n  \"acceptance_all_passed\": {},\n  \"public_capability_count\": {},\n  \"internal_validation_capability_count\": {},\n  \"deliverable_count\": {},\n  \"external_bridge_count\": {},\n  \"integration_target_count\": {},\n  \"reference_profile_count\": {},\n  \"hardware_evaluation_lane_count\": {},\n  \"pending_promotion_capability_ids\": {},\n  \"blocking_bridge_ids\": {},\n  \"missing_delivery_categories\": {},\n  \"blocking_reasons\": {}\n}}",
        hala_scheduler_json_escape(&report.packet_id),
        hala_scheduler_json_escape(&report.current_stage),
        hala_scheduler_json_escape(&report.target_stage),
        hala_scheduler_json_escape(&report.target_stage_focus),
        hala_scheduler_json_escape(&report.status),
        hala_scheduler_json_bool_name(report.foundation_integrity_passes),
        hala_scheduler_json_bool_name(report.acceptance_all_passed),
        report.public_capability_count,
        report.internal_validation_capability_count,
        report.deliverable_count,
        report.external_bridge_count,
        report.integration_target_count,
        report.reference_profile_count,
        report.hardware_evaluation_lane_count,
        hala_scheduler_json_string_array_json(&report.pending_promotion_capability_ids, "    "),
        hala_scheduler_json_string_array_json(&report.blocking_bridge_ids, "    "),
        hala_scheduler_json_string_array_json(&report.missing_delivery_categories, "    "),
        hala_scheduler_json_string_array_json(&report.blocking_reasons, "    "),
    ))
}

pub fn hala_scheduler_runtime_archive_names() -> &'static [&'static str] {
    &[
        "task_graph_snapshot",
        "schedule_log",
        "scheduler_topology_chain",
        "device_capability_catalog",
        "device_topology_snapshot",
        "gpu_job_ticket",
        "scheduler_acceptance_profile",
        "scheduler_acceptance_evidence",
    ]
}

pub fn hala_scheduler_workflow_runtime_json(name: &str) -> io::Result<Option<String>> {
    if hala_scheduler_acceptance_sample(name).is_none() {
        return Ok(None);
    }
    let runtime = hala_scheduler_workflow_runtime_asset(name)?;
    Ok(Some(hala_scheduler_runtime_json(name, &runtime)))
}

pub fn hala_scheduler_runtime_archive_json(name: &str) -> io::Result<Option<String>> {
    let Some(archive_object_type) = hala_scheduler_runtime_archive_object_type(name) else {
        return Ok(None);
    };
    let version = hala_scheduler_json_string_field(SCHEDULER_FOUNDATION_PACKET_JSON, "version")
        .unwrap_or("1.0.0-foundation-freeze");
    let workflows = hala_scheduler_acceptance_sample_names();
    let mut entries = String::new();

    for (index, workflow) in workflows.iter().enumerate() {
        let runtime = hala_scheduler_workflow_runtime_asset(workflow)?;
        let payload_json = match name {
            "task_graph_snapshot" => runtime.task_graph_snapshot_json.as_str(),
            "schedule_log" => runtime.schedule_log_json.as_str(),
            "scheduler_topology_chain" => runtime.scheduler_topology_chain_json.as_str(),
            "device_capability_catalog" => runtime.device_capability_catalog_json.as_str(),
            "device_topology_snapshot" => runtime.device_topology_snapshot_json.as_str(),
            "gpu_job_ticket" => runtime.gpu_job_ticket_json.as_deref().unwrap_or("null"),
            "scheduler_acceptance_profile" => runtime.scheduler_acceptance_profile_json.as_str(),
            "scheduler_acceptance_evidence" => runtime.scheduler_acceptance_evidence_json.as_str(),
            _ => return Ok(None),
        };
        if index > 0 {
            entries.push_str(",\n");
        }
        let _ = write!(
            &mut entries,
            "    {{\n      \"workflow_id\": \"{}\",\n      \"payload\": {}\n    }}",
            hala_scheduler_json_escape(workflow),
            payload_json,
        );
    }

    Ok(Some(format!(
        "{{\n  \"schema_version\": 1,\n  \"freeze_stage\": 1,\n  \"object_type\": \"{}\",\n  \"version\": \"{}\",\n  \"diagnostic_tag\": \"foundation-freeze\",\n  \"version_trace\": \"freeze.1\",\n  \"runtime_contract\": \"hala.runtime.v1\",\n  \"error_contract\": \"hala.error.v1\",\n  \"workflow_count\": {},\n  \"entry_count\": {},\n  \"entries\": [\n{}\n  ]\n}}",
        hala_scheduler_json_escape(archive_object_type),
        hala_scheduler_json_escape(version),
        workflows.len(),
        workflows.len(),
        entries
    )))
}

fn hala_scheduler_known_runtime_archive_json(name: &'static str) -> io::Result<String> {
    hala_scheduler_runtime_archive_json(name)?
        .ok_or_else(|| hala_scheduler_invalid_data("scheduler runtime archive missing"))
}

pub fn hala_scheduler_task_graph_snapshot_archive_json() -> io::Result<String> {
    hala_scheduler_known_runtime_archive_json("task_graph_snapshot")
}

pub fn hala_scheduler_schedule_log_archive_json() -> io::Result<String> {
    hala_scheduler_known_runtime_archive_json("schedule_log")
}

pub fn hala_scheduler_topology_chain_archive_json() -> io::Result<String> {
    hala_scheduler_known_runtime_archive_json("scheduler_topology_chain")
}

pub fn hala_scheduler_device_capability_catalog_archive_json() -> io::Result<String> {
    hala_scheduler_known_runtime_archive_json("device_capability_catalog")
}

pub fn hala_scheduler_device_topology_snapshot_archive_json() -> io::Result<String> {
    hala_scheduler_known_runtime_archive_json("device_topology_snapshot")
}

pub fn hala_scheduler_gpu_job_ticket_archive_json() -> io::Result<String> {
    hala_scheduler_known_runtime_archive_json("gpu_job_ticket")
}

pub fn hala_scheduler_acceptance_profile_archive_json() -> io::Result<String> {
    hala_scheduler_known_runtime_archive_json("scheduler_acceptance_profile")
}

pub fn hala_scheduler_acceptance_evidence_archive_json() -> io::Result<String> {
    hala_scheduler_known_runtime_archive_json("scheduler_acceptance_evidence")
}

pub fn hala_scheduler_runtime_archives() -> io::Result<BTreeMap<String, String>> {
    let mut archives = BTreeMap::new();

    for name in hala_scheduler_runtime_archive_names() {
        if let Some(value) = hala_scheduler_runtime_archive_json(name)? {
            archives.insert((*name).to_string(), value);
        }
    }

    Ok(archives)
}

pub fn hala_scheduler_foundation_integrity_report() -> io::Result<SchedulerFoundationIntegrityReport>
{
    let asset_manifest = hala_scheduler_asset_manifest();
    let scheduler_asset_names: BTreeSet<String> = hala_scheduler_asset_names()
        .iter()
        .map(|name| (*name).to_string())
        .collect();
    let asset_manifest_names: BTreeSet<String> = asset_manifest
        .iter()
        .map(|entry| entry.asset_name.to_string())
        .collect();
    let required_static_objects = vec![
        "operator_promotion_list".to_string(),
        "scheduler_workspace_entry".to_string(),
        "scheduler_foundation_freeze_manifest".to_string(),
        "scheduler_foundation_packet".to_string(),
    ];
    let required_runtime_objects = hala_scheduler_runtime_archive_names()
        .iter()
        .map(|name| (*name).to_string())
        .collect::<Vec<_>>();
    let required_mainline_flows: BTreeSet<String> = [
        "task_graph_modeling_and_execution".to_string(),
        "thread_pool_and_work_stealing_tuning".to_string(),
        "gpu_job_submission_and_reclamation".to_string(),
    ]
    .into_iter()
    .collect();
    let required_coordination_counterparts: BTreeSet<String> = [
        "task graph modeling and execution".to_string(),
        "thread pool and work stealing tuning".to_string(),
        "self owned scheduler baseline packs".to_string(),
        "uniform runtime and error model".to_string(),
    ]
    .into_iter()
    .collect();
    let required_recovery_surfaces: BTreeSet<String> = [
        "runtime_and_error_model".to_string(),
        "allocator_and_intermediate_buffers".to_string(),
        "array_and_tensor_interop".to_string(),
        "hardware_promotion_and_degradation".to_string(),
    ]
    .into_iter()
    .collect();
    let required_workspace_view_assets: BTreeSet<String> = [
        "assets/task_graph_definition_spec.json".to_string(),
        "assets/thread_pool_config_templates.json".to_string(),
        "assets/device_capability_catalog_template.json".to_string(),
        "assets/device_topology_snapshot_template.json".to_string(),
        "assets/gpu_job_ticket_template.json".to_string(),
        "assets/operator_promotion_list.json".to_string(),
        "assets/scheduler_acceptance_gates.json".to_string(),
        "assets/scheduler_acceptance_samples.json".to_string(),
        "assets/scheduler_foundation_freeze_manifest.json".to_string(),
        "assets/scheduler_foundation_packet.json".to_string(),
        "assets/scheduler_workspace_entry.json".to_string(),
        "workflow_runtime/task_graph_snapshot.json".to_string(),
        "workflow_runtime/schedule_log.json".to_string(),
        "workflow_runtime/scheduler_topology_chain.json".to_string(),
        "workflow_runtime/device_capability_catalog.json".to_string(),
        "workflow_runtime/device_topology_snapshot.json".to_string(),
        "workflow_runtime/gpu_job_ticket.json".to_string(),
        "workflow_runtime/scheduler_acceptance_profile.json".to_string(),
        "workflow_runtime/scheduler_acceptance_evidence.json".to_string(),
    ]
    .into_iter()
    .collect();
    let required_workspace_compare_assets: BTreeSet<String> = [
        "assets/task_graph_definition_spec.json".to_string(),
        "assets/thread_pool_config_templates.json".to_string(),
        "assets/device_capability_catalog_template.json".to_string(),
        "assets/device_topology_snapshot_template.json".to_string(),
        "assets/gpu_job_ticket_template.json".to_string(),
        "assets/operator_promotion_list.json".to_string(),
        "assets/scheduler_acceptance_gates.json".to_string(),
        "assets/scheduler_acceptance_samples.json".to_string(),
        "assets/scheduler_foundation_freeze_manifest.json".to_string(),
        "assets/scheduler_foundation_packet.json".to_string(),
        "assets/scheduler_workspace_entry.json".to_string(),
        "workflow_runtime/task_graph_snapshot.json".to_string(),
        "workflow_runtime/schedule_log.json".to_string(),
        "workflow_runtime/scheduler_topology_chain.json".to_string(),
        "workflow_runtime/device_capability_catalog.json".to_string(),
        "workflow_runtime/device_topology_snapshot.json".to_string(),
        "workflow_runtime/gpu_job_ticket.json".to_string(),
        "workflow_runtime/scheduler_acceptance_profile.json".to_string(),
        "workflow_runtime/scheduler_acceptance_evidence.json".to_string(),
    ]
    .into_iter()
    .collect();
    let required_workspace_archive_assets: BTreeSet<String> = [
        "assets".to_string(),
        "asset_manifest.json".to_string(),
        "formal_objects.json".to_string(),
        "workspace_entry.json".to_string(),
        "foundation_integrity_report.json".to_string(),
        "first_usable_readiness_report.json".to_string(),
        "workflow_runtime".to_string(),
        "workflow_bundles".to_string(),
    ]
    .into_iter()
    .collect();
    let required_workspace_routes: [(&str, &str, &str, &[&str]); 3] = [
        (
            "hala.scheduler.foundation.desktop_workspace",
            "desktop_shell.workspace",
            "workflow_bundles",
            &[
                "hala.scheduler_workspace_entry",
                "hala.task_graph_definition_spec",
                "hala.thread_pool_config_template_set",
                "hala.thread_pool_config_template",
                "hala.operator_promotion_list",
                "hala.scheduler_acceptance_gates",
                "hala.scheduler_acceptance_sample_set",
                "hala.scheduler_foundation_freeze_manifest",
                "hala.scheduler_foundation_packet",
                "hala.task_graph_snapshot",
                "hala.schedule_log",
                "hala.scheduler_topology_chain",
                "hala.device_capability_catalog",
                "hala.device_topology_snapshot",
                "hala.gpu_job_ticket",
                "hala.scheduler_acceptance_profile",
                "hala.scheduler_acceptance_evidence",
            ],
        ),
        (
            "hala.scheduler.foundation.unified_scheduler",
            "unified_task_scheduler",
            "workflow_runtime",
            &[
                "hala.task_graph_snapshot",
                "hala.schedule_log",
                "hala.scheduler_topology_chain",
                "hala.device_capability_catalog",
                "hala.device_topology_snapshot",
                "hala.gpu_job_ticket",
                "hala.scheduler_acceptance_profile",
                "hala.scheduler_acceptance_evidence",
            ],
        ),
        (
            "hala.scheduler.foundation.project_space",
            "project_space",
            "workflow_bundles",
            &[
                "hala.scheduler_workspace_entry",
                "hala.task_graph_definition_spec",
                "hala.thread_pool_config_template_set",
                "hala.thread_pool_config_template",
                "hala.operator_promotion_list",
                "hala.scheduler_acceptance_gates",
                "hala.scheduler_acceptance_sample_set",
                "hala.scheduler_foundation_freeze_manifest",
                "hala.scheduler_foundation_packet",
                "hala.task_graph_snapshot",
                "hala.schedule_log",
                "hala.scheduler_topology_chain",
                "hala.device_capability_catalog",
                "hala.device_topology_snapshot",
                "hala.gpu_job_ticket",
                "hala.scheduler_acceptance_profile",
                "hala.scheduler_acceptance_evidence",
            ],
        ),
    ];

    let public_assets = hala_scheduler_public_asset_names();
    let manifest_formal_types: BTreeSet<String> = hala_scheduler_json_string_array_field(
        SCHEDULER_FOUNDATION_FREEZE_MANIFEST_JSON,
        "formal_object_types",
    )
    .unwrap_or_default()
    .into_iter()
    .collect();
    let formal_objects = hala_scheduler_formal_objects()?;
    let formal_object_names: BTreeSet<String> = formal_objects
        .iter()
        .map(|object| object.object_name.clone())
        .collect();
    let formal_object_types: BTreeSet<String> = formal_objects
        .iter()
        .map(|object| object.object_type.clone())
        .collect();
    let spec_outputs: BTreeSet<String> =
        hala_scheduler_json_string_array_field(TASK_GRAPH_DEFINITION_SPEC_JSON, "formal_outputs")
            .unwrap_or_default()
            .into_iter()
            .collect();
    let spec_task_fields: BTreeSet<String> =
        hala_scheduler_array_object_names(TASK_GRAPH_DEFINITION_SPEC_JSON, "task_fields", "name")
            .into_iter()
            .collect();
    let topology_chain_fields: BTreeSet<String> = hala_scheduler_json_string_array_field(
        TASK_GRAPH_DEFINITION_SPEC_JSON,
        "topology_chain_fields",
    )
    .unwrap_or_default()
    .into_iter()
    .collect();
    let workflow_names = hala_scheduler_acceptance_sample_names();
    let sample_names: BTreeSet<String> = workflow_names.iter().cloned().collect();
    let declared_mainline_flows: BTreeSet<String> = hala_scheduler_json_string_array_field(
        SCHEDULER_ACCEPTANCE_SAMPLES_JSON,
        "mainline_flows_covered",
    )
    .unwrap_or_default()
    .into_iter()
    .collect();
    let sample_objects =
        match hala_scheduler_extract_named_array(SCHEDULER_ACCEPTANCE_SAMPLES_JSON, "samples") {
            Some(array) => hala_scheduler_json_array_objects(array),
            None => Vec::new(),
        };
    let sample_mainline_flows: BTreeSet<String> = sample_objects
        .iter()
        .filter_map(|sample| hala_scheduler_json_string_field_owned(sample, "mainline_flow"))
        .collect();
    let template_objects =
        match hala_scheduler_extract_named_array(THREAD_POOL_CONFIG_TEMPLATES_JSON, "templates") {
            Some(array) => hala_scheduler_json_array_objects(array),
            None => Vec::new(),
        };
    let template_names: BTreeSet<String> = template_objects
        .iter()
        .filter_map(|template| hala_scheduler_json_string_field_owned(template, "template_name"))
        .collect();
    let workspace_targets: BTreeSet<String> = hala_scheduler_json_string_array_field(
        SCHEDULER_WORKSPACE_ENTRY_JSON,
        "integration_targets",
    )
    .unwrap_or_default()
    .into_iter()
    .collect();
    let workspace_view_assets: BTreeSet<String> =
        hala_scheduler_json_string_array_field(SCHEDULER_WORKSPACE_ENTRY_JSON, "view_assets")
            .unwrap_or_default()
            .into_iter()
            .collect();
    let workspace_compare_assets: BTreeSet<String> =
        hala_scheduler_json_string_array_field(SCHEDULER_WORKSPACE_ENTRY_JSON, "compare_assets")
            .unwrap_or_default()
            .into_iter()
            .collect();
    let workspace_archive_assets: BTreeSet<String> =
        hala_scheduler_json_string_array_field(SCHEDULER_WORKSPACE_ENTRY_JSON, "archive_assets")
            .unwrap_or_default()
            .into_iter()
            .collect();
    let workspace_routes =
        match hala_scheduler_extract_named_array(SCHEDULER_WORKSPACE_ENTRY_JSON, "routes") {
            Some(array) => hala_scheduler_json_array_objects(array),
            None => Vec::new(),
        };
    let coordination_counterparts: BTreeSet<String> = hala_scheduler_array_object_names(
        SCHEDULER_FOUNDATION_PACKET_JSON,
        "coordination_contracts",
        "counterpart",
    )
    .into_iter()
    .collect();
    let recovery_surfaces: BTreeSet<String> = hala_scheduler_array_object_names(
        SCHEDULER_FOUNDATION_PACKET_JSON,
        "shared_foundation_recovery_points",
        "scheduler_surface",
    )
    .into_iter()
    .collect();
    let runtime_archives = hala_scheduler_runtime_archives()?;
    let workflow_objects =
        match hala_scheduler_extract_named_array(SCHEDULER_FOUNDATION_PACKET_JSON, "workflows") {
            Some(array) => hala_scheduler_json_array_objects(array),
            None => Vec::new(),
        };
    let checked_device_capability_count = match hala_scheduler_extract_named_array(
        DEVICE_CAPABILITY_CATALOG_TEMPLATE_JSON,
        "sample_entries",
    ) {
        Some(array) => hala_scheduler_json_array_objects(array).len(),
        None => 0,
    };
    let mut issues = Vec::new();

    if public_assets != scheduler_asset_names {
        issues.push(
            "foundation manifest public asset set drifted from scheduler asset registry"
                .to_string(),
        );
    }
    if asset_manifest_names != scheduler_asset_names {
        issues.push("scheduler asset manifest drifted from scheduler asset registry".to_string());
    }
    for required_asset in &scheduler_asset_names {
        if !public_assets.contains(required_asset) {
            issues.push(format!(
                "foundation manifest missing public asset: {required_asset}"
            ));
        }
        if !asset_manifest_names.contains(required_asset) {
            issues.push(format!(
                "asset manifest missing digest entry: {required_asset}"
            ));
        }
    }
    for entry in &asset_manifest {
        let expected_version =
            hala_scheduler_asset_version(entry.asset_name).unwrap_or("1.0.0-foundation-freeze");
        let expected_digest = hala_scheduler_asset_digest(entry.asset_name).unwrap_or_default();
        if entry.version != expected_version {
            issues.push(format!(
                "asset manifest version drift: {}",
                entry.asset_name
            ));
        }
        if entry.sha256 != expected_digest {
            issues.push(format!("asset manifest digest drift: {}", entry.asset_name));
        }
    }

    for object_name in required_static_objects
        .iter()
        .chain(required_runtime_objects.iter())
    {
        if !formal_object_names.contains(object_name) {
            issues.push(format!("missing formal object: {object_name}"));
        }
    }

    for object_type in formal_object_types {
        if !object_type.is_empty() && !manifest_formal_types.contains(&object_type) {
            issues.push(format!(
                "foundation manifest missing formal object type: {object_type}"
            ));
        }
    }

    for required_task_field in ["preferred_numa_node", "memory_affinity_policy"] {
        if !spec_task_fields.contains(required_task_field) {
            issues.push(format!(
                "task graph spec missing task field: {required_task_field}"
            ));
        }
        if !topology_chain_fields.contains(required_task_field) {
            issues.push(format!(
                "topology chain fields missing scheduler diagnostic: {required_task_field}"
            ));
        }
    }

    for object_name in &required_runtime_objects {
        if !spec_outputs.contains(object_name) {
            issues.push(format!(
                "task graph spec missing formal output: {object_name}"
            ));
        }
        match runtime_archives.get(object_name) {
            Some(archive_json) => {
                if hala_scheduler_json_usize_field(archive_json, "entry_count")
                    != Some(workflow_names.len())
                {
                    issues.push(format!(
                        "runtime archive entry count mismatch: {object_name}"
                    ));
                }
            }
            None => issues.push(format!("missing runtime archive: {object_name}")),
        }
    }
    if runtime_archives.keys().cloned().collect::<BTreeSet<_>>()
        != required_runtime_objects
            .iter()
            .cloned()
            .collect::<BTreeSet<_>>()
    {
        issues.push("runtime archive set drifted from frozen formal output set".to_string());
    }

    for required_target in [
        "desktop_shell.workspace",
        "unified_task_scheduler",
        "project_space",
    ] {
        if !workspace_targets.contains(required_target) {
            issues.push(format!(
                "scheduler workspace entry missing integration target: {required_target}"
            ));
        }
    }
    if workspace_routes.len() < 3 {
        issues.push("scheduler workspace entry missing formal route coverage".to_string());
    }
    for (required_route_id, required_target, required_source, required_object_types) in
        &required_workspace_routes
    {
        let expected_object_types: BTreeSet<String> = required_object_types
            .iter()
            .map(|item| (*item).to_string())
            .collect();
        let Some(route_json) = workspace_routes.iter().find(|route_json| {
            hala_scheduler_json_string_field_owned(route_json, "route_id").as_deref()
                == Some(*required_route_id)
        }) else {
            issues.push(format!(
                "scheduler workspace route missing frozen coverage: {required_route_id}"
            ));
            continue;
        };
        if hala_scheduler_json_string_field_owned(route_json, "target").as_deref()
            != Some(*required_target)
        {
            issues.push(format!(
                "scheduler workspace route target drift: {required_route_id}"
            ));
        }
        if hala_scheduler_json_string_field_owned(route_json, "source").as_deref()
            != Some(*required_source)
        {
            issues.push(format!(
                "scheduler workspace route source drift: {required_route_id}"
            ));
        }
        let actual_object_types: BTreeSet<String> =
            hala_scheduler_json_string_array_field(route_json, "object_types")
                .unwrap_or_default()
                .into_iter()
                .collect();
        for object_type in expected_object_types.difference(&actual_object_types) {
            issues.push(format!(
                "scheduler workspace route missing object_type: {required_route_id}: {object_type}"
            ));
        }
        for object_type in actual_object_types.difference(&expected_object_types) {
            issues.push(format!(
                "scheduler workspace route has unexpected object_type: {required_route_id}: {object_type}"
            ));
        }
    }
    for route_json in workspace_routes {
        if hala_scheduler_json_string_field_owned(route_json, "route_id")
            .unwrap_or_default()
            .is_empty()
        {
            issues.push("scheduler workspace route missing route_id".to_string());
        }
        if hala_scheduler_json_string_field_owned(route_json, "target")
            .unwrap_or_default()
            .is_empty()
        {
            issues.push("scheduler workspace route missing target".to_string());
        }
        if hala_scheduler_json_string_array_field(route_json, "object_types")
            .unwrap_or_default()
            .is_empty()
        {
            let route_id =
                hala_scheduler_json_string_field_owned(route_json, "route_id").unwrap_or_default();
            issues.push(format!(
                "scheduler workspace route missing object_types: {route_id}"
            ));
        }
    }

    for required_asset in &required_workspace_view_assets {
        if !workspace_view_assets.contains(required_asset) {
            issues.push(format!(
                "scheduler workspace entry missing view asset: {required_asset}"
            ));
        }
    }
    for required_asset in &required_workspace_compare_assets {
        if !workspace_compare_assets.contains(required_asset) {
            issues.push(format!(
                "scheduler workspace entry missing compare asset: {required_asset}"
            ));
        }
    }
    for required_asset in &required_workspace_archive_assets {
        if !workspace_archive_assets.contains(required_asset) {
            issues.push(format!(
                "scheduler workspace entry missing archive asset: {required_asset}"
            ));
        }
    }

    for counterpart in &required_coordination_counterparts {
        if !coordination_counterparts.contains(counterpart) {
            issues.push(format!(
                "scheduler foundation packet missing coordination contract: {counterpart}"
            ));
        }
    }
    for surface in &required_recovery_surfaces {
        if !recovery_surfaces.contains(surface) {
            issues.push(format!(
                "scheduler foundation packet missing recovery point: {surface}"
            ));
        }
    }

    if declared_mainline_flows != required_mainline_flows {
        issues.push("scheduler acceptance samples missing mainline flow coverage".to_string());
    }
    if sample_mainline_flows != required_mainline_flows {
        issues.push(
            "scheduler acceptance sample entries do not cover all mainline flows".to_string(),
        );
    }

    for workflow_json in workflow_objects {
        let workflow_id = hala_scheduler_json_string_field_owned(workflow_json, "workflow_id")
            .unwrap_or_default();
        let thread_pool_template =
            hala_scheduler_json_string_field_owned(workflow_json, "thread_pool_template")
                .unwrap_or_default();
        if !template_names.contains(&thread_pool_template) {
            issues.push(format!(
                "workflow references unknown thread pool template: {workflow_id}"
            ));
        }
        let outputs: BTreeSet<String> =
            hala_scheduler_json_string_array_field(workflow_json, "outputs")
                .unwrap_or_default()
                .into_iter()
                .collect();
        for object_name in &required_runtime_objects {
            if !outputs.contains(object_name) {
                issues.push(format!(
                    "workflow output missing {object_name}: {workflow_id}"
                ));
            }
        }
        if !outputs.contains("scheduler_workspace_entry") {
            issues.push(format!(
                "workflow output missing scheduler_workspace_entry: {workflow_id}"
            ));
        }

        match hala_scheduler_acceptance_profile_json(&workflow_id)? {
            Some(profile_json) => {
                if !hala_scheduler_json_bool_field(&profile_json, "passes").unwrap_or(false) {
                    issues.push(format!("acceptance profile failed: {workflow_id}"));
                }
                if let Some(gates_json) = hala_scheduler_extract_named_array(&profile_json, "gates")
                {
                    for gate_json in hala_scheduler_json_array_objects(gates_json) {
                        let observed = hala_scheduler_json_f64_field(gate_json, "observed_value")
                            .unwrap_or(0.0);
                        let minimum =
                            hala_scheduler_json_f64_field(gate_json, "minimum_pass").unwrap_or(0.0);
                        if observed < minimum {
                            let label = hala_scheduler_json_string_field_owned(gate_json, "label")
                                .unwrap_or_default();
                            issues.push(format!(
                                "acceptance gate below minimum for {workflow_id}: {label}"
                            ));
                        }
                    }
                }
            }
            None => issues.push(format!("missing acceptance profile: {workflow_id}")),
        }

        match hala_scheduler_acceptance_evidence_json(&workflow_id)? {
            Some(evidence_json) => {
                if hala_scheduler_json_string_field_owned(&evidence_json, "object_type").as_deref()
                    != Some("hala.scheduler_acceptance_evidence")
                {
                    issues.push(format!(
                        "acceptance evidence missing formal object type: {workflow_id}"
                    ));
                }
                for field in ["snapshot_passes", "topology_passes", "trace_passes"] {
                    if !hala_scheduler_json_bool_field(&evidence_json, field).unwrap_or(false) {
                        let label = field.trim_end_matches("_passes");
                        issues.push(format!("{label} evidence failed: {workflow_id}"));
                    }
                }
            }
            None => issues.push(format!("missing acceptance evidence: {workflow_id}")),
        }

        let device_catalog_json = hala_scheduler_device_catalog_json(&workflow_id)?;
        if hala_scheduler_json_string_field_owned(&device_catalog_json, "catalog_trace_id")
            .unwrap_or_default()
            .is_empty()
        {
            issues.push(format!(
                "device catalog missing catalog_trace_id: {workflow_id}"
            ));
        }
        if hala_scheduler_json_string_field_owned(&device_catalog_json, "provenance")
            .unwrap_or_default()
            .is_empty()
        {
            issues.push(format!("device catalog missing provenance: {workflow_id}"));
        }
    }

    for template_json in template_objects {
        let template_name = hala_scheduler_json_string_field_owned(template_json, "template_name")
            .unwrap_or_default();
        if template_name.is_empty() {
            issues.push("thread pool template missing template_name".to_string());
            continue;
        }
        if hala_scheduler_json_string_field_owned(template_json, "workflow")
            .unwrap_or_default()
            .is_empty()
        {
            issues.push(format!(
                "thread pool template missing workflow: {template_name}"
            ));
        }
        let mainline_flow = hala_scheduler_json_string_field_owned(template_json, "mainline_flow")
            .unwrap_or_default();
        if !required_mainline_flows.contains(&mainline_flow) {
            issues.push(format!(
                "thread pool template missing mainline flow: {template_name}"
            ));
        }
        let acceptance_sample =
            hala_scheduler_json_string_field_owned(template_json, "acceptance_sample")
                .unwrap_or_default();
        if !sample_names.contains(&acceptance_sample) {
            issues.push(format!(
                "thread pool template references unknown acceptance sample: {template_name}"
            ));
        }
        let gpu_submission_json =
            hala_scheduler_extract_named_object(template_json, "gpu_submission").unwrap_or("{}");
        if hala_scheduler_json_string_field_owned(gpu_submission_json, "fallback")
            .unwrap_or_default()
            .is_empty()
        {
            issues.push(format!(
                "thread pool template missing gpu fallback: {template_name}"
            ));
        }
        let numa_json = hala_scheduler_extract_named_object(template_json, "numa").unwrap_or("{}");
        if hala_scheduler_extract_named_value(numa_json, "allow_cross_node_steal").is_none() {
            issues.push(format!(
                "thread pool template missing numa cross-node steal flag: {template_name}"
            ));
        }
        if hala_scheduler_json_string_array_field(template_json, "degradation_path")
            .unwrap_or_default()
            .is_empty()
        {
            issues.push(format!(
                "thread pool template missing degradation path: {template_name}"
            ));
        }
    }

    for sample_name in &workflow_names {
        let sample_json = hala_scheduler_acceptance_sample(sample_name)
            .ok_or_else(|| hala_scheduler_invalid_data("scheduler acceptance sample missing"))?;
        let thread_pool_template =
            hala_scheduler_json_string_field_owned(&sample_json, "thread_pool_template")
                .unwrap_or_default();
        if !template_names.contains(&thread_pool_template) {
            issues.push(format!(
                "acceptance sample references unknown thread pool template: {sample_name}"
            ));
        }
        let mainline_flow = hala_scheduler_json_string_field_owned(&sample_json, "mainline_flow")
            .unwrap_or_default();
        if !required_mainline_flows.contains(&mainline_flow) {
            issues.push(format!(
                "acceptance sample missing mainline flow: {sample_name}"
            ));
        }
        let _ = hala_scheduler_parse_acceptance_sample_asset(sample_name)?;
    }

    let catalog_metadata =
        hala_scheduler_extract_named_object(DEVICE_CAPABILITY_CATALOG_TEMPLATE_JSON, "metadata")
            .unwrap_or("{}");
    if hala_scheduler_json_string_field_owned(catalog_metadata, "catalog_trace_id")
        .unwrap_or_default()
        .is_empty()
    {
        issues.push("device capability catalog metadata missing catalog_trace_id".to_string());
    }
    if hala_scheduler_json_string_field_owned(catalog_metadata, "provenance")
        .unwrap_or_default()
        .is_empty()
    {
        issues.push("device capability catalog metadata missing provenance".to_string());
    }

    if let Some(entries_json) = hala_scheduler_extract_named_array(
        DEVICE_CAPABILITY_CATALOG_TEMPLATE_JSON,
        "sample_entries",
    ) {
        for entry_json in hala_scheduler_json_array_objects(entries_json) {
            let capability_id =
                hala_scheduler_json_u64_field(entry_json, "capability_id").unwrap_or(0);
            if hala_scheduler_json_string_field_owned(entry_json, "version_trace")
                .unwrap_or_default()
                .is_empty()
            {
                issues.push(format!(
                    "device capability entry missing version_trace: {capability_id}"
                ));
            }
            if hala_scheduler_json_string_field_owned(entry_json, "probe_source")
                .unwrap_or_default()
                .is_empty()
            {
                issues.push(format!(
                    "device capability entry missing probe_source: {capability_id}"
                ));
            }
        }
    }

    let required_node_fields: BTreeSet<String> = hala_scheduler_json_string_array_field(
        hala_scheduler_extract_named_object(DEVICE_TOPOLOGY_SNAPSHOT_TEMPLATE_JSON, "node_schema")
            .unwrap_or("{}"),
        "required_fields",
    )
    .unwrap_or_default()
    .into_iter()
    .collect();
    for field_name in ["version_trace", "probe_source"] {
        if !required_node_fields.contains(field_name) {
            issues.push(format!(
                "device topology node schema missing field: {field_name}"
            ));
        }
    }

    Ok(SchedulerFoundationIntegrityReport {
        passes: issues.is_empty(),
        issues,
        checked_workflows: workflow_names,
        checked_template_count: template_names.len(),
        checked_device_capability_count,
        required_static_objects,
        required_runtime_objects,
        formal_object_count: formal_object_names.len(),
        runtime_archive_count: runtime_archives.len(),
    })
}

pub fn hala_scheduler_foundation_integrity_report_json() -> io::Result<String> {
    let report = hala_scheduler_foundation_integrity_report()?;
    Ok(format!(
        "{{\n  \"object_type\": \"hala.scheduler_foundation_integrity_report\",\n  \"passes\": {},\n  \"issue_count\": {},\n  \"issues\": {},\n  \"checked_workflows\": {},\n  \"checked_template_count\": {},\n  \"checked_device_capability_count\": {},\n  \"required_static_objects\": {},\n  \"required_runtime_objects\": {},\n  \"formal_object_count\": {},\n  \"runtime_archive_count\": {}\n}}",
        hala_scheduler_json_bool_name(report.passes),
        report.issues.len(),
        hala_scheduler_json_string_array_json(&report.issues, "    "),
        hala_scheduler_json_string_array_json(&report.checked_workflows, "    "),
        report.checked_template_count,
        report.checked_device_capability_count,
        hala_scheduler_json_string_array_json(&report.required_static_objects, "    "),
        hala_scheduler_json_string_array_json(&report.required_runtime_objects, "    "),
        report.formal_object_count,
        report.runtime_archive_count,
    ))
}

pub fn hala_scheduler_foundation_is_consistent() -> io::Result<bool> {
    Ok(hala_scheduler_foundation_integrity_report()?.passes)
}

pub fn hala_scheduler_workflow_bundle_names() -> Vec<String> {
    hala_scheduler_acceptance_sample_names()
}

pub fn hala_scheduler_workflow_bundle_json(name: &str) -> io::Result<Option<String>> {
    let Some(sample_json) = hala_scheduler_acceptance_sample(name) else {
        return Ok(None);
    };
    let sample = hala_scheduler_parse_acceptance_sample_asset(name)?;
    let Some(template_json) = hala_scheduler_thread_pool_template(&sample.thread_pool_template)
    else {
        return Err(hala_scheduler_invalid_data(
            "scheduler thread pool template missing for workflow bundle",
        ));
    };
    let formal_objects = hala_scheduler_formal_objects()?;
    let formal_objects_json = hala_scheduler_formal_objects_json(&formal_objects);
    let asset_manifest_json = hala_scheduler_asset_manifest_json();
    let foundation_integrity_report_json = hala_scheduler_foundation_integrity_report_json()?;
    let first_usable_readiness_report_json = hala_scheduler_first_usable_readiness_report_json()?;
    let workflow_runtime_json = hala_scheduler_workflow_runtime_json(name)?
        .ok_or_else(|| hala_scheduler_invalid_data("scheduler workflow runtime missing"))?;
    let mut json = String::new();

    let _ = write!(
        &mut json,
        "{{\n  \"workflow_id\": \"{}\",\n  \"task_graph_definition_spec\": {},\n  \"thread_pool_template\": {},\n  \"device_capability_catalog_template\": {},\n  \"device_topology_snapshot_template\": {},\n  \"gpu_job_ticket_template\": {},\n  \"operator_promotion_list\": {},\n  \"workspace_entry\": {},\n  \"acceptance_gates\": {},\n  \"acceptance_sample\": {},\n  \"foundation_manifest\": {},\n  \"foundation_packet\": {},\n  \"foundation_integrity_report\": {},\n  \"first_usable_readiness_report\": {},\n  \"asset_manifest\": {},\n  \"formal_objects\": {},\n  \"workflow_runtime\": {}\n}}",
        hala_scheduler_json_escape(name),
        hala_scheduler_task_graph_definition_spec(),
        template_json,
        hala_scheduler_device_capability_catalog_template(),
        hala_scheduler_device_topology_snapshot_template(),
        hala_scheduler_gpu_job_ticket_template(),
        OPERATOR_PROMOTION_LIST_JSON,
        hala_scheduler_workspace_entry(),
        hala_scheduler_acceptance_gates(),
        sample_json,
        hala_scheduler_foundation_manifest(),
        hala_scheduler_foundation_packet(),
        foundation_integrity_report_json,
        first_usable_readiness_report_json,
        asset_manifest_json,
        formal_objects_json,
        workflow_runtime_json
    );

    Ok(Some(json))
}

pub fn hala_scheduler_workflow_bundles() -> io::Result<BTreeMap<String, String>> {
    let mut bundles = BTreeMap::new();

    for workflow_name in hala_scheduler_workflow_bundle_names() {
        if let Some(bundle) = hala_scheduler_workflow_bundle_json(&workflow_name)? {
            bundles.insert(workflow_name, bundle);
        }
    }

    Ok(bundles)
}

pub fn hala_scheduler_archive_assets<P: AsRef<Path>>(
    root: P,
) -> io::Result<BTreeMap<String, String>> {
    let root = root.as_ref();
    let mut written = BTreeMap::new();

    fs::create_dir_all(root)?;
    for name in hala_scheduler_asset_names() {
        if let (Some(file), Some(text)) =
            (hala_scheduler_asset_file(name), hala_scheduler_asset(name))
        {
            let path = root.join(file);
            fs::write(&path, text)?;
            written.insert((*name).to_string(), path.display().to_string());
        }
    }
    Ok(written)
}

pub fn hala_scheduler_archive_workspace<P: AsRef<Path>>(
    root: P,
) -> io::Result<BTreeMap<String, String>> {
    let root = root.as_ref();
    let mut written = BTreeMap::new();
    let formal_objects = hala_scheduler_formal_objects()?;
    let asset_manifest_json = hala_scheduler_asset_manifest_json();
    let formal_objects_json = hala_scheduler_formal_objects_json(&formal_objects);
    let foundation_integrity_report_json = hala_scheduler_foundation_integrity_report_json()?;
    let first_usable_readiness_report_json = hala_scheduler_first_usable_readiness_report_json()?;
    let runtime_root = root.join("workflow_runtime");
    let bundle_root = root.join("workflow_bundles");

    fs::create_dir_all(root)?;
    for (name, path) in hala_scheduler_archive_assets(root.join("assets"))? {
        written.insert(format!("asset:{name}"), path);
    }

    let asset_manifest_path = root.join("asset_manifest.json");
    fs::write(&asset_manifest_path, asset_manifest_json)?;
    written.insert(
        "asset_manifest".to_string(),
        asset_manifest_path.display().to_string(),
    );

    let formal_objects_path = root.join("formal_objects.json");
    fs::write(&formal_objects_path, formal_objects_json)?;
    written.insert(
        "formal_objects".to_string(),
        formal_objects_path.display().to_string(),
    );

    let workspace_entry_path = root.join("workspace_entry.json");
    fs::write(&workspace_entry_path, SCHEDULER_WORKSPACE_ENTRY_JSON)?;
    written.insert(
        "workspace_entry".to_string(),
        workspace_entry_path.display().to_string(),
    );

    let foundation_integrity_report_path = root.join("foundation_integrity_report.json");
    fs::write(
        &foundation_integrity_report_path,
        foundation_integrity_report_json,
    )?;
    written.insert(
        "foundation_integrity_report".to_string(),
        foundation_integrity_report_path.display().to_string(),
    );

    let first_usable_readiness_report_path = root.join("first_usable_readiness_report.json");
    fs::write(
        &first_usable_readiness_report_path,
        first_usable_readiness_report_json,
    )?;
    written.insert(
        "first_usable_readiness_report".to_string(),
        first_usable_readiness_report_path.display().to_string(),
    );

    fs::create_dir_all(&runtime_root)?;
    for (name, archive_json) in hala_scheduler_runtime_archives()? {
        let archive_path = runtime_root.join(format!("{name}.json"));
        fs::write(&archive_path, archive_json)?;
        written.insert(
            format!("runtime_archive:{name}"),
            archive_path.display().to_string(),
        );
    }

    fs::create_dir_all(&bundle_root)?;
    for (name, bundle_json) in hala_scheduler_workflow_bundles()? {
        let bundle_path = bundle_root.join(format!("{name}.json"));
        fs::write(&bundle_path, bundle_json)?;
        written.insert(
            format!("workflow_bundle:{name}"),
            bundle_path.display().to_string(),
        );
    }

    Ok(written)
}

#[cfg(test)]
mod tests {
    use super::{
        hala_scheduler_acceptance_evidence_archive_json, hala_scheduler_acceptance_evidence_json,
        hala_scheduler_acceptance_gates, hala_scheduler_acceptance_profile_archive_json,
        hala_scheduler_acceptance_profile_json, hala_scheduler_acceptance_samples,
        hala_scheduler_archive_workspace, hala_scheduler_asset_digest, hala_scheduler_asset_names,
        hala_scheduler_asset_version, hala_scheduler_capability_commitment,
        hala_scheduler_capability_commitments, hala_scheduler_coordination_contract,
        hala_scheduler_coordination_contracts, hala_scheduler_delivery_coverage,
        hala_scheduler_device_capability_catalog_archive_json,
        hala_scheduler_device_capability_catalog_json,
        hala_scheduler_device_capability_catalog_template, hala_scheduler_device_catalog_json,
        hala_scheduler_device_topology_snapshot_archive_json,
        hala_scheduler_device_topology_snapshot_json,
        hala_scheduler_device_topology_snapshot_template, hala_scheduler_external_bridge,
        hala_scheduler_external_bridges, hala_scheduler_extract_named_object,
        hala_scheduler_first_usable_readiness_report,
        hala_scheduler_first_usable_readiness_report_json, hala_scheduler_formal_object,
        hala_scheduler_formal_object_payload_json, hala_scheduler_formal_objects,
        hala_scheduler_foundation_integrity_report,
        hala_scheduler_foundation_integrity_report_json, hala_scheduler_foundation_manifest,
        hala_scheduler_foundation_packet, hala_scheduler_gpu_job_ticket_archive_json,
        hala_scheduler_gpu_job_ticket_json, hala_scheduler_gpu_job_ticket_template,
        hala_scheduler_internal_validation_capabilities, hala_scheduler_json_u64_field,
        hala_scheduler_json_usize_field, hala_scheduler_operator_promotion_list,
        hala_scheduler_pending_promotion_capability_ids, hala_scheduler_phase_progression,
        hala_scheduler_public_capabilities, hala_scheduler_public_foundation_packet,
        hala_scheduler_role_targets, hala_scheduler_runtime_archive_json,
        hala_scheduler_schedule_log_archive_json, hala_scheduler_schedule_log_json,
        hala_scheduler_shared_foundation_recovery_point,
        hala_scheduler_shared_foundation_recovery_points, hala_scheduler_stage_deliverable,
        hala_scheduler_stage_deliverables, hala_scheduler_task_graph_definition_spec,
        hala_scheduler_task_graph_snapshot_archive_json, hala_scheduler_task_graph_snapshot_json,
        hala_scheduler_thread_pool_config_templates, hala_scheduler_thread_pool_template,
        hala_scheduler_topology_chain_archive_json, hala_scheduler_topology_chain_json,
        hala_scheduler_workflow_bundle_json, hala_scheduler_workflow_bundle_names,
        hala_scheduler_workflow_runtime_json, hala_scheduler_workspace_entry,
        hala_scheduler_workspace_route, hala_scheduler_workspace_routes,
    };
    use crate::ffi::{
        hala_sched_asset_count, hala_sched_asset_find, hala_sched_asset_format,
        hala_sched_asset_name_at,
        hala_sched_capability_commitment_at, hala_sched_capability_commitment_count,
        hala_sched_capability_commitment_find, hala_sched_capability_commitment_format,
        hala_sched_coordination_contract_at, hala_sched_coordination_contract_count,
        hala_sched_coordination_contract_find, hala_sched_coordination_contract_format,
        hala_sched_delivery_coverage_format, hala_sched_delivery_coverage_get,
        hala_sched_delivery_coverage_t, hala_sched_device_capability_catalog_archive_format,
        hala_sched_device_topology_snapshot_archive_format, hala_sched_external_bridge_at,
        hala_sched_external_bridge_count, hala_sched_external_bridge_find,
        hala_sched_external_bridge_format, hala_sched_first_usable_blocking_bridge_at,
        hala_sched_first_usable_blocking_bridge_count, hala_sched_first_usable_blocking_reason_at,
        hala_sched_first_usable_blocking_reason_count,
        hala_sched_first_usable_missing_delivery_category_at,
        hala_sched_first_usable_missing_delivery_category_count,
        hala_sched_first_usable_readiness_report_get, hala_sched_first_usable_readiness_report_t,
        hala_sched_formal_object_at, hala_sched_formal_object_count, hala_sched_formal_object_find,
        hala_sched_formal_object_format, hala_sched_formal_object_payload_format,
        hala_sched_foundation_integrity_report_get, hala_sched_foundation_integrity_report_t,
        hala_sched_gpu_job_ticket_archive_format, hala_sched_hardware_evaluation_lane_at,
        hala_sched_hardware_evaluation_lane_count, hala_sched_integration_target_at,
        hala_sched_integration_target_count, hala_sched_internal_validation_capability_at,
        hala_sched_internal_validation_capability_count,
        hala_sched_pending_promotion_capability_at, hala_sched_pending_promotion_capability_count,
        hala_sched_phase_progression_at, hala_sched_phase_progression_count,
        hala_sched_phase_progression_step_t, hala_sched_public_capability_at,
        hala_sched_public_capability_count, hala_sched_reference_profile_at,
        hala_sched_reference_profile_count, hala_sched_role_target_at,
        hala_sched_role_target_count, hala_sched_runtime_archive_find,
        hala_sched_runtime_archive_format, hala_sched_schedule_log_archive_format,
        hala_sched_scheduler_acceptance_evidence_archive_format,
        hala_sched_scheduler_acceptance_profile_archive_format,
        hala_sched_scheduler_topology_chain_archive_format,
        hala_sched_shared_foundation_recovery_point_at,
        hala_sched_shared_foundation_recovery_point_count,
        hala_sched_shared_foundation_recovery_point_find,
        hala_sched_shared_foundation_recovery_point_format, hala_sched_stage_deliverable_at,
        hala_sched_stage_deliverable_count, hala_sched_stage_deliverable_find,
        hala_sched_stage_deliverable_format, hala_sched_task_graph_snapshot_archive_format,
        hala_sched_workflow_bundle_count, hala_sched_workflow_bundle_find,
        hala_sched_workflow_bundle_format, hala_sched_workflow_bundle_name_at,
        hala_sched_workflow_runtime_count,
        hala_sched_workflow_runtime_find, hala_sched_workflow_runtime_format,
        hala_sched_workflow_runtime_name_at, hala_sched_workspace_route_at,
        hala_sched_workspace_route_count, hala_sched_workspace_route_find,
        hala_sched_workspace_route_format, HALA_OK,
    };
    use libc::c_char;
    use std::collections::{BTreeMap, BTreeSet};
    use std::ffi::{CStr, CString};
    use std::mem::MaybeUninit;
    use std::time::{SystemTime, UNIX_EPOCH};

    fn native_key_values(text: &str) -> BTreeMap<String, String> {
        text.lines()
            .filter_map(|line| line.split_once('='))
            .map(|(key, value)| (key.trim().to_string(), value.trim().to_string()))
            .collect()
    }

    fn native_indexed_values(values: &BTreeMap<String, String>, prefix: &str) -> Vec<String> {
        let mut items = Vec::new();

        for index in 0usize.. {
            let key = format!("{prefix}[{index}]");
            let Some(value) = values.get(&key) else {
                break;
            };
            items.push(value.clone());
        }

        items
    }

    fn native_string_values(
        count: usize,
        at: unsafe extern "C" fn(usize) -> *const c_char,
        operation: &'static str,
    ) -> Vec<String> {
        let mut values = Vec::with_capacity(count);

        for index in 0..count {
            values.push(
                super::hala_scheduler_native_decode_string(unsafe { at(index) }, operation)
                    .expect(operation),
            );
        }

        values
    }

    fn native_text(
        operation: &'static str,
        invoke: impl FnMut(*mut c_char, i32, *mut i32) -> i32,
    ) -> String {
        super::hala_scheduler_native_text(operation, invoke).expect(operation)
    }

    fn native_inline_text(value: &[c_char]) -> String {
        unsafe { CStr::from_ptr(value.as_ptr()) }
            .to_string_lossy()
            .into_owned()
    }

    fn native_workflow_bundle_names() -> Vec<String> {
        let count = unsafe { hala_sched_workflow_bundle_count() };
        let mut names = Vec::with_capacity(count);

        for index in 0..count {
            let name = unsafe { hala_sched_workflow_bundle_name_at(index) };
            names.push(
                super::hala_scheduler_native_decode_string(
                    name,
                    "hala_sched_workflow_bundle_name_at",
                )
                .expect("native workflow bundle name"),
            );
        }

        names
    }

    fn native_asset_names() -> Vec<String> {
        let count = unsafe { hala_sched_asset_count() };
        let mut names = Vec::with_capacity(count);

        for index in 0..count {
            let name = unsafe { hala_sched_asset_name_at(index) };
            names.push(
                super::hala_scheduler_native_decode_string(name, "hala_sched_asset_name_at")
                    .expect("native asset name"),
            );
        }

        names
    }

    fn native_asset_name_find(name: &str) -> Option<String> {
        let name = CString::new(name).expect("native asset lookup name");
        let asset_name = unsafe { hala_sched_asset_find(name.as_ptr()) };

        if asset_name.is_null() {
            return None;
        }

        Some(
            super::hala_scheduler_native_decode_string(asset_name, "hala_sched_asset_find")
                .expect("native asset lookup result"),
        )
    }

    fn native_asset_text(name: &str) -> String {
        let name = super::hala_scheduler_native_name(name, "hala_sched_asset_format")
            .expect("native asset name");

        native_text(
            "hala_sched_asset_format",
            |buffer, buffer_size, written| unsafe {
                hala_sched_asset_format(name.as_ptr(), buffer, buffer_size, written)
            },
        )
    }

    fn native_workflow_runtime_names() -> Vec<String> {
        let count = unsafe { hala_sched_workflow_runtime_count() };
        let mut names = Vec::with_capacity(count);

        for index in 0..count {
            let name = unsafe { hala_sched_workflow_runtime_name_at(index) };
            names.push(
                super::hala_scheduler_native_decode_string(
                    name,
                    "hala_sched_workflow_runtime_name_at",
                )
                .expect("native workflow runtime name"),
            );
        }

        names
    }

    fn native_workflow_runtime_name_find(name: &str) -> Option<String> {
        let name = CString::new(name).expect("native workflow runtime lookup name");
        let workflow_name = unsafe { hala_sched_workflow_runtime_find(name.as_ptr()) };

        if workflow_name.is_null() {
            return None;
        }

        Some(
            super::hala_scheduler_native_decode_string(
                workflow_name,
                "hala_sched_workflow_runtime_find",
            )
            .expect("native workflow runtime lookup result"),
        )
    }

    fn native_workflow_bundle_name_find(name: &str) -> Option<String> {
        let name = CString::new(name).expect("native workflow bundle lookup name");
        let workflow_name = unsafe { hala_sched_workflow_bundle_find(name.as_ptr()) };

        if workflow_name.is_null() {
            return None;
        }

        Some(
            super::hala_scheduler_native_decode_string(
                workflow_name,
                "hala_sched_workflow_bundle_find",
            )
            .expect("native workflow bundle lookup result"),
        )
    }

    fn native_workflow_runtime_text(name: &str) -> String {
        let name = super::hala_scheduler_native_name(name, "hala_sched_workflow_runtime_format")
            .expect("native workflow runtime name");

        native_text(
            "hala_sched_workflow_runtime_format",
            |buffer, buffer_size, written| unsafe {
                hala_sched_workflow_runtime_format(name.as_ptr(), buffer, buffer_size, written)
            },
        )
    }

    fn native_workflow_bundle_text(name: &str) -> String {
        let name = super::hala_scheduler_native_name(name, "hala_sched_workflow_bundle_format")
            .expect("native workflow bundle name");

        native_text(
            "hala_sched_workflow_bundle_format",
            |buffer, buffer_size, written| unsafe {
                hala_sched_workflow_bundle_format(name.as_ptr(), buffer, buffer_size, written)
            },
        )
    }

    fn native_runtime_archive_text(name: &str) -> String {
        let name = super::hala_scheduler_native_name(name, "hala_sched_runtime_archive_format")
            .expect("native runtime archive name");

        native_text(
            "hala_sched_runtime_archive_format",
            |buffer, buffer_size, written| unsafe {
                hala_sched_runtime_archive_format(name.as_ptr(), buffer, buffer_size, written)
            },
        )
    }

    fn native_runtime_archive_names() -> Vec<String> {
        let count = unsafe { hala_sched_runtime_archive_count() };
        let mut names = Vec::with_capacity(count);

        for index in 0..count {
            let name = unsafe { hala_sched_runtime_archive_name_at(index) };
            names.push(
                super::hala_scheduler_native_decode_string(name, "hala_sched_runtime_archive_name_at")
                    .expect("native runtime archive name"),
            );
        }

        names
    }

    fn native_runtime_archive_name_find(name: &str) -> Option<String> {
        let name = CString::new(name).expect("native runtime archive lookup name");
        let archive_name = unsafe { hala_sched_runtime_archive_find(name.as_ptr()) };

        if archive_name.is_null() {
            return None;
        }

        Some(
            super::hala_scheduler_native_decode_string(
                archive_name,
                "hala_sched_runtime_archive_find",
            )
            .expect("native runtime archive lookup result"),
        )
    }

    fn native_task_graph_snapshot_archive_text() -> String {
        native_text(
            "hala_sched_task_graph_snapshot_archive_format",
            |buffer, buffer_size, written| unsafe {
                hala_sched_task_graph_snapshot_archive_format(buffer, buffer_size, written)
            },
        )
    }

    fn native_schedule_log_archive_text() -> String {
        native_text(
            "hala_sched_schedule_log_archive_format",
            |buffer, buffer_size, written| unsafe {
                hala_sched_schedule_log_archive_format(buffer, buffer_size, written)
            },
        )
    }

    fn native_scheduler_topology_chain_archive_text() -> String {
        native_text(
            "hala_sched_scheduler_topology_chain_archive_format",
            |buffer, buffer_size, written| unsafe {
                hala_sched_scheduler_topology_chain_archive_format(buffer, buffer_size, written)
            },
        )
    }

    fn native_device_capability_catalog_archive_text() -> String {
        native_text(
            "hala_sched_device_capability_catalog_archive_format",
            |buffer, buffer_size, written| unsafe {
                hala_sched_device_capability_catalog_archive_format(buffer, buffer_size, written)
            },
        )
    }

    fn native_device_topology_snapshot_archive_text() -> String {
        native_text(
            "hala_sched_device_topology_snapshot_archive_format",
            |buffer, buffer_size, written| unsafe {
                hala_sched_device_topology_snapshot_archive_format(buffer, buffer_size, written)
            },
        )
    }

    fn native_gpu_job_ticket_archive_text() -> String {
        native_text(
            "hala_sched_gpu_job_ticket_archive_format",
            |buffer, buffer_size, written| unsafe {
                hala_sched_gpu_job_ticket_archive_format(buffer, buffer_size, written)
            },
        )
    }

    fn native_scheduler_acceptance_profile_archive_text() -> String {
        native_text(
            "hala_sched_scheduler_acceptance_profile_archive_format",
            |buffer, buffer_size, written| unsafe {
                hala_sched_scheduler_acceptance_profile_archive_format(buffer, buffer_size, written)
            },
        )
    }

    fn native_scheduler_acceptance_evidence_archive_text() -> String {
        native_text(
            "hala_sched_scheduler_acceptance_evidence_archive_format",
            |buffer, buffer_size, written| unsafe {
                hala_sched_scheduler_acceptance_evidence_archive_format(
                    buffer,
                    buffer_size,
                    written,
                )
            },
        )
    }

    fn native_formal_object_payload_text(name: &str) -> String {
        let name =
            super::hala_scheduler_native_name(name, "hala_sched_formal_object_payload_format")
                .expect("native formal object payload name");

        native_text(
            "hala_sched_formal_object_payload_format",
            |buffer, buffer_size, written| unsafe {
                hala_sched_formal_object_payload_format(name.as_ptr(), buffer, buffer_size, written)
            },
        )
    }

    fn native_formal_object_text_by_name(name: &str) -> String {
        let name = CString::new(name).expect("native formal object lookup name");
        let object = unsafe { hala_sched_formal_object_find(name.as_ptr()) };

        assert!(
            !object.is_null(),
            "native formal object lookup should return a value"
        );

        native_text(
            "hala_sched_formal_object_format",
            |buffer, buffer_size, written| unsafe {
                hala_sched_formal_object_format(object, buffer, buffer_size, written)
            },
        )
    }

    fn native_workspace_routes() -> Vec<super::SchedulerWorkspaceRoute> {
        let count = unsafe { hala_sched_workspace_route_count() };
        let mut routes = Vec::with_capacity(count);

        for index in 0..count {
            let route = unsafe { hala_sched_workspace_route_at(index) };
            assert!(
                !route.is_null(),
                "native workspace route pointer should exist"
            );

            let values = native_key_values(&native_text(
                "hala_sched_workspace_route_format",
                |buffer, buffer_size, written| unsafe {
                    hala_sched_workspace_route_format(route, buffer, buffer_size, written)
                },
            ));

            routes.push(super::SchedulerWorkspaceRoute {
                route_id: values
                    .get("route_id")
                    .cloned()
                    .expect("native workspace route id"),
                target: values.get("target").cloned().unwrap_or_default(),
                source: values.get("source").cloned().unwrap_or_default(),
                object_types: native_indexed_values(&values, "object_type"),
            });
        }

        routes
    }

    fn native_workspace_route_text_by_id(route_id: &str) -> Option<String> {
        let route_id = CString::new(route_id).expect("native workspace route id");
        let route = unsafe { hala_sched_workspace_route_find(route_id.as_ptr()) };

        if route.is_null() {
            return None;
        }

        Some(native_text(
            "hala_sched_workspace_route_format",
            |buffer, buffer_size, written| unsafe {
                hala_sched_workspace_route_format(route, buffer, buffer_size, written)
            },
        ))
    }

    fn native_external_bridge_text_by_name(name: &str) -> Option<String> {
        let name = CString::new(name).expect("native external bridge lookup name");
        let bridge = unsafe { hala_sched_external_bridge_find(name.as_ptr()) };

        if bridge.is_null() {
            return None;
        }

        Some(native_text(
            "hala_sched_external_bridge_format",
            |buffer, buffer_size, written| unsafe {
                hala_sched_external_bridge_format(bridge, buffer, buffer_size, written)
            },
        ))
    }

    fn native_stage_deliverables() -> Vec<super::SchedulerStageDeliverable> {
        let count = unsafe { hala_sched_stage_deliverable_count() };
        let mut deliverables = Vec::with_capacity(count);

        for index in 0..count {
            let deliverable = unsafe { hala_sched_stage_deliverable_at(index) };
            assert!(
                !deliverable.is_null(),
                "native stage deliverable pointer should exist"
            );

            let values = native_key_values(&native_text(
                "hala_sched_stage_deliverable_format",
                |buffer, buffer_size, written| unsafe {
                    hala_sched_stage_deliverable_format(deliverable, buffer, buffer_size, written)
                },
            ));

            deliverables.push(super::SchedulerStageDeliverable {
                deliverable_id: values
                    .get("deliverable_id")
                    .cloned()
                    .expect("native stage deliverable id"),
                category: values.get("category").cloned().unwrap_or_default(),
                asset_path: values.get("asset_path").cloned().unwrap_or_default(),
                stage: values.get("stage").cloned().unwrap_or_default(),
                commitment: values.get("commitment").cloned().unwrap_or_default(),
                audience: native_indexed_values(&values, "audience"),
            });
        }

        deliverables
    }

    fn native_stage_deliverable_text_by_id(deliverable_id: &str) -> Option<String> {
        let deliverable_id = CString::new(deliverable_id).expect("native stage deliverable id");
        let deliverable = unsafe { hala_sched_stage_deliverable_find(deliverable_id.as_ptr()) };

        if deliverable.is_null() {
            return None;
        }

        Some(native_text(
            "hala_sched_stage_deliverable_format",
            |buffer, buffer_size, written| unsafe {
                hala_sched_stage_deliverable_format(deliverable, buffer, buffer_size, written)
            },
        ))
    }

    fn native_capability_commitments() -> Vec<super::SchedulerCapabilityCommitment> {
        let count = unsafe { hala_sched_capability_commitment_count() };
        let mut commitments = Vec::with_capacity(count);

        for index in 0..count {
            let commitment = unsafe { hala_sched_capability_commitment_at(index) };
            assert!(
                !commitment.is_null(),
                "native capability commitment pointer should exist"
            );

            let values = native_key_values(&native_text(
                "hala_sched_capability_commitment_format",
                |buffer, buffer_size, written| unsafe {
                    hala_sched_capability_commitment_format(
                        commitment,
                        buffer,
                        buffer_size,
                        written,
                    )
                },
            ));

            commitments.push(super::SchedulerCapabilityCommitment {
                capability_id: values
                    .get("capability_id")
                    .cloned()
                    .expect("native capability commitment id"),
                commitment: values.get("commitment").cloned().unwrap_or_default(),
                stage: values.get("stage").cloned().unwrap_or_default(),
                promotion_stage: values.get("promotion_stage").cloned().unwrap_or_default(),
                related_objects: native_indexed_values(&values, "related_object"),
                related_workflows: native_indexed_values(&values, "related_workflow"),
                entry_criteria: native_indexed_values(&values, "entry_criteria"),
            });
        }

        commitments
    }

    fn native_capability_commitment_text_by_id(capability_id: &str) -> Option<String> {
        let capability_id = CString::new(capability_id).expect("native capability commitment id");
        let commitment = unsafe { hala_sched_capability_commitment_find(capability_id.as_ptr()) };

        if commitment.is_null() {
            return None;
        }

        Some(native_text(
            "hala_sched_capability_commitment_format",
            |buffer, buffer_size, written| unsafe {
                hala_sched_capability_commitment_format(commitment, buffer, buffer_size, written)
            },
        ))
    }

    fn native_coordination_contracts() -> Vec<super::SchedulerCoordinationContract> {
        let count = unsafe { hala_sched_coordination_contract_count() };
        let mut contracts = Vec::with_capacity(count);

        for index in 0..count {
            let contract = unsafe { hala_sched_coordination_contract_at(index) };
            assert!(
                !contract.is_null(),
                "native coordination contract pointer should exist"
            );

            let values = native_key_values(&native_text(
                "hala_sched_coordination_contract_format",
                |buffer, buffer_size, written| unsafe {
                    hala_sched_coordination_contract_format(contract, buffer, buffer_size, written)
                },
            ));

            contracts.push(super::SchedulerCoordinationContract {
                contract_id: values
                    .get("contract_id")
                    .cloned()
                    .expect("native coordination contract id"),
                counterpart: values.get("counterpart").cloned().unwrap_or_default(),
                relationship: values.get("relationship").cloned().unwrap_or_default(),
                frozen_assets: native_indexed_values(&values, "frozen_asset"),
                exit_condition: values.get("exit_condition").cloned().unwrap_or_default(),
            });
        }

        contracts
    }

    fn native_coordination_contract_text_by_id(contract_id: &str) -> Option<String> {
        let contract_id = CString::new(contract_id).expect("native coordination contract id");
        let contract = unsafe { hala_sched_coordination_contract_find(contract_id.as_ptr()) };

        if contract.is_null() {
            return None;
        }

        Some(native_text(
            "hala_sched_coordination_contract_format",
            |buffer, buffer_size, written| unsafe {
                hala_sched_coordination_contract_format(contract, buffer, buffer_size, written)
            },
        ))
    }

    fn native_shared_foundation_recovery_points(
    ) -> Vec<super::SchedulerSharedFoundationRecoveryPoint> {
        let count = unsafe { hala_sched_shared_foundation_recovery_point_count() };
        let mut recovery_points = Vec::with_capacity(count);

        for index in 0..count {
            let recovery_point = unsafe { hala_sched_shared_foundation_recovery_point_at(index) };
            assert!(
                !recovery_point.is_null(),
                "native shared foundation recovery point pointer should exist"
            );

            let values = native_key_values(&native_text(
                "hala_sched_shared_foundation_recovery_point_format",
                |buffer, buffer_size, written| unsafe {
                    hala_sched_shared_foundation_recovery_point_format(
                        recovery_point,
                        buffer,
                        buffer_size,
                        written,
                    )
                },
            ));

            recovery_points.push(super::SchedulerSharedFoundationRecoveryPoint {
                scheduler_surface: values
                    .get("scheduler_surface")
                    .cloned()
                    .expect("native shared foundation recovery point surface"),
                shared_foundation: values.get("shared_foundation").cloned().unwrap_or_default(),
                freeze_rule: values.get("freeze_rule").cloned().unwrap_or_default(),
                exit_condition: values.get("exit_condition").cloned().unwrap_or_default(),
            });
        }

        recovery_points
    }

    fn native_shared_foundation_recovery_point_text_by_surface(
        scheduler_surface: &str,
    ) -> Option<String> {
        let scheduler_surface =
            CString::new(scheduler_surface).expect("native recovery point surface");
        let recovery_point =
            unsafe { hala_sched_shared_foundation_recovery_point_find(scheduler_surface.as_ptr()) };

        if recovery_point.is_null() {
            return None;
        }

        Some(native_text(
            "hala_sched_shared_foundation_recovery_point_format",
            |buffer, buffer_size, written| unsafe {
                hala_sched_shared_foundation_recovery_point_format(
                    recovery_point,
                    buffer,
                    buffer_size,
                    written,
                )
            },
        ))
    }

    fn native_phase_progression() -> Vec<super::SchedulerPhaseProgressionStep> {
        let count = unsafe { hala_sched_phase_progression_count() };
        let mut steps = Vec::with_capacity(count);

        for index in 0..count {
            let step = unsafe { hala_sched_phase_progression_at(index) };
            assert!(
                !step.is_null(),
                "native phase progression pointer should exist"
            );

            let hala_sched_phase_progression_step_t { stage, focus } = unsafe { *step };
            steps.push(super::SchedulerPhaseProgressionStep {
                stage: super::hala_scheduler_native_decode_string(
                    stage,
                    "hala_sched_phase_progression_at.stage",
                )
                .expect("native phase progression stage"),
                focus: super::hala_scheduler_native_decode_string(
                    focus,
                    "hala_sched_phase_progression_at.focus",
                )
                .expect("native phase progression focus"),
            });
        }

        steps
    }

    fn native_delivery_coverage() -> hala_sched_delivery_coverage_t {
        let mut coverage = MaybeUninit::<hala_sched_delivery_coverage_t>::zeroed();
        let status = unsafe { hala_sched_delivery_coverage_get(coverage.as_mut_ptr()) };
        assert_eq!(status, HALA_OK);
        unsafe { coverage.assume_init() }
    }

    fn native_delivery_coverage_text(coverage: &hala_sched_delivery_coverage_t) -> String {
        native_text(
            "hala_sched_delivery_coverage_format",
            |buffer, buffer_size, written| unsafe {
                hala_sched_delivery_coverage_format(coverage, buffer, buffer_size, written)
            },
        )
    }

    fn native_foundation_integrity_report() -> super::SchedulerFoundationIntegrityReport {
        let mut report = MaybeUninit::<hala_sched_foundation_integrity_report_t>::zeroed();
        let status = unsafe { hala_sched_foundation_integrity_report_get(report.as_mut_ptr()) };
        assert_eq!(status, HALA_OK);

        let report = unsafe { report.assume_init() };
        let mut issues = Vec::with_capacity(report.issue_count);
        let mut checked_workflows = Vec::with_capacity(report.checked_workflow_count);
        let mut required_static_objects = Vec::with_capacity(report.required_static_object_count);
        let mut required_runtime_objects = Vec::with_capacity(report.required_runtime_object_count);

        for issue in report.issues.iter().take(report.issue_count) {
            issues.push(native_inline_text(issue));
        }
        for workflow in report
            .checked_workflows
            .iter()
            .take(report.checked_workflow_count)
        {
            checked_workflows.push(
                super::hala_scheduler_native_decode_string(
                    *workflow,
                    "hala_sched_foundation_integrity_report_get.checked_workflows",
                )
                .expect("native checked workflow"),
            );
        }
        for object in report
            .required_static_objects
            .iter()
            .take(report.required_static_object_count)
        {
            required_static_objects.push(
                super::hala_scheduler_native_decode_string(
                    *object,
                    "hala_sched_foundation_integrity_report_get.required_static_objects",
                )
                .expect("native required static object"),
            );
        }
        for object in report
            .required_runtime_objects
            .iter()
            .take(report.required_runtime_object_count)
        {
            required_runtime_objects.push(
                super::hala_scheduler_native_decode_string(
                    *object,
                    "hala_sched_foundation_integrity_report_get.required_runtime_objects",
                )
                .expect("native required runtime object"),
            );
        }

        super::SchedulerFoundationIntegrityReport {
            passes: report.passes,
            issues,
            checked_workflows,
            checked_template_count: report.checked_template_count,
            checked_device_capability_count: report.checked_device_capability_count,
            required_static_objects,
            required_runtime_objects,
            formal_object_count: report.formal_object_count,
            runtime_archive_count: report.runtime_archive_count,
        }
    }

    fn native_first_usable_readiness_report() -> super::SchedulerFirstUsableReadinessReport {
        let mut report = MaybeUninit::<hala_sched_first_usable_readiness_report_t>::zeroed();
        let status = unsafe { hala_sched_first_usable_readiness_report_get(report.as_mut_ptr()) };
        assert_eq!(status, HALA_OK);

        let report = unsafe { report.assume_init() };
        let mut pending_promotion_capability_ids =
            Vec::with_capacity(report.pending_promotion_capability_count);
        let mut blocking_bridge_ids = Vec::with_capacity(report.blocking_bridge_count);
        let mut missing_delivery_categories =
            Vec::with_capacity(report.missing_delivery_category_count);
        let mut blocking_reasons = Vec::with_capacity(report.blocking_reason_count);

        for item in report
            .pending_promotion_capability_ids
            .iter()
            .take(report.pending_promotion_capability_count)
        {
            pending_promotion_capability_ids.push(
                super::hala_scheduler_native_decode_string(
                    *item,
                    "hala_sched_first_usable_readiness_report_get.pending_promotion_capability_ids",
                )
                .expect("native pending promotion capability"),
            );
        }
        for item in report
            .blocking_bridge_ids
            .iter()
            .take(report.blocking_bridge_count)
        {
            blocking_bridge_ids.push(
                super::hala_scheduler_native_decode_string(
                    *item,
                    "hala_sched_first_usable_readiness_report_get.blocking_bridge_ids",
                )
                .expect("native blocking bridge"),
            );
        }
        for item in report
            .missing_delivery_categories
            .iter()
            .take(report.missing_delivery_category_count)
        {
            missing_delivery_categories.push(
                super::hala_scheduler_native_decode_string(
                    *item,
                    "hala_sched_first_usable_readiness_report_get.missing_delivery_categories",
                )
                .expect("native missing delivery category"),
            );
        }
        for item in report
            .blocking_reasons
            .iter()
            .take(report.blocking_reason_count)
        {
            blocking_reasons.push(
                super::hala_scheduler_native_decode_string(
                    *item,
                    "hala_sched_first_usable_readiness_report_get.blocking_reasons",
                )
                .expect("native blocking reason"),
            );
        }

        super::SchedulerFirstUsableReadinessReport {
            packet_id: super::hala_scheduler_native_decode_string(
                report.packet_id,
                "hala_sched_first_usable_readiness_report_get.packet_id",
            )
            .expect("native packet id"),
            current_stage: super::hala_scheduler_native_decode_string(
                report.current_stage,
                "hala_sched_first_usable_readiness_report_get.current_stage",
            )
            .expect("native current stage"),
            target_stage: super::hala_scheduler_native_decode_string(
                report.target_stage,
                "hala_sched_first_usable_readiness_report_get.target_stage",
            )
            .expect("native target stage"),
            target_stage_focus: super::hala_scheduler_native_decode_string(
                report.target_stage_focus,
                "hala_sched_first_usable_readiness_report_get.target_stage_focus",
            )
            .expect("native target stage focus"),
            status: super::hala_scheduler_native_decode_string(
                report.status,
                "hala_sched_first_usable_readiness_report_get.status",
            )
            .expect("native status"),
            foundation_integrity_passes: report.foundation_integrity_passes,
            acceptance_all_passed: report.acceptance_all_passed,
            public_capability_count: report.public_capability_count,
            internal_validation_capability_count: report.internal_validation_capability_count,
            deliverable_count: report.deliverable_count,
            external_bridge_count: report.external_bridge_count,
            integration_target_count: report.integration_target_count,
            reference_profile_count: report.reference_profile_count,
            hardware_evaluation_lane_count: report.hardware_evaluation_lane_count,
            pending_promotion_capability_ids,
            blocking_bridge_ids,
            missing_delivery_categories,
            blocking_reasons,
        }
    }

    #[test]
    fn device_catalog_revision_matches_seeded_native_lifecycle() {
        let json = hala_scheduler_device_catalog_json("desktop_research_batch")
            .expect("scheduler device catalog json");

        assert_eq!(
            hala_scheduler_json_u64_field(&json, "catalog_revision"),
            Some(6)
        );
        assert_eq!(
            hala_scheduler_json_usize_field(&json, "device_count"),
            Some(4)
        );
        assert!(json.contains("\"catalog_trace_id\": \"sched.device.catalog.freeze.1\""));
        assert!(json.contains("\"provenance\": \"hala.parallel.scheduler.foundation\""));
    }

    #[test]
    fn acceptance_runtime_objects_are_formalized() {
        let objects = hala_scheduler_formal_objects().expect("scheduler formal objects");

        assert!(objects.iter().any(|object| {
            object.object_name == "operator_promotion_list"
                && object.object_type == "hala.operator_promotion_list"
        }));
        assert!(objects.iter().any(|object| {
            object.object_name == "scheduler_acceptance_profile"
                && object.object_type == "hala.scheduler_acceptance_profile"
        }));
        assert!(objects.iter().any(|object| {
            object.object_name == "scheduler_acceptance_evidence"
                && object.object_type == "hala.scheduler_acceptance_evidence"
        }));
        assert!(objects.iter().any(|object| {
            object.object_name == "scheduler_workspace_entry"
                && object.object_type == "hala.scheduler_workspace_entry"
        }));
        assert!(objects.iter().any(|object| {
            object.object_name == "scheduler_foundation_freeze_manifest"
                && object.object_type == "hala.scheduler_foundation_freeze_manifest"
        }));
        assert!(objects.iter().any(|object| {
            object.object_name == "scheduler_foundation_packet"
                && object.object_type == "hala.scheduler_foundation_packet"
        }));
        assert!(objects.iter().any(|object| {
            object.object_name == "thread_pool_template.desktop_research_batch"
                && object.object_type == "hala.thread_pool_config_template"
        }));
    }

    #[test]
    fn operator_promotion_inventory_is_registered_as_static_asset() {
        let version =
            hala_scheduler_asset_version("operator_promotion_list").expect("operator version");
        let digest =
            hala_scheduler_asset_digest("operator_promotion_list").expect("operator digest");
        let objects = hala_scheduler_formal_objects().expect("scheduler formal objects");
        let object = objects
            .iter()
            .find(|object| object.object_name == "operator_promotion_list")
            .expect("operator formal object");

        assert!(hala_scheduler_asset_names().contains(&"operator_promotion_list"));
        assert_eq!(object.object_type, "hala.operator_promotion_list");
        assert_eq!(object.asset_name, "operator_promotion_list");
        assert_eq!(object.asset_path, "assets/operator_promotion_list.json");
        assert_eq!(object.version, version);
        assert_eq!(object.digest, digest);
    }

    #[test]
    fn public_foundation_packet_filters_non_public_formal_objects() {
        let packet =
            hala_scheduler_public_foundation_packet().expect("public scheduler foundation packet");
        let public_formal_object_names: BTreeSet<String> =
            super::hala_scheduler_array_object_names(&packet, "formal_objects", "object_name")
                .into_iter()
                .collect();
        let all_formal_objects = hala_scheduler_formal_objects().expect("scheduler formal objects");
        let expected_public_formal_object_names: BTreeSet<String> = all_formal_objects
            .iter()
            .filter(|object| object.commitment == "public_mainline")
            .map(|object| object.object_name.clone())
            .collect();

        assert_eq!(
            super::hala_scheduler_json_string_field_owned(&packet, "object_type"),
            Some("hala.scheduler_foundation_packet".to_string())
        );
        assert_eq!(
            public_formal_object_names,
            expected_public_formal_object_names
        );
        assert_eq!(
            super::hala_scheduler_json_string_array_field(
                &packet,
                "internal_validation_capabilities",
            ),
            None
        );
        assert!(public_formal_object_names.contains(&"scheduler_foundation_packet".to_string()));
        assert!(public_formal_object_names
            .contains(&"thread_pool_template.desktop_research_batch".to_string()));
        assert!(public_formal_object_names.contains(&"task_graph_snapshot".to_string()));
        assert!(public_formal_object_names.contains(&"scheduler_acceptance_profile".to_string()));
        let capability_commitments =
            super::hala_scheduler_extract_named_array(&packet, "capability_commitments")
                .map(super::hala_scheduler_json_array_objects)
                .unwrap_or_default();
        assert!(capability_commitments.iter().all(|object_text| {
            super::hala_scheduler_json_string_field_owned(object_text, "commitment").as_deref()
                == Some("public_mainline")
        }));
    }

    #[test]
    fn foundation_alignment_helpers_preserve_frozen_packet_surfaces() {
        let packet = hala_scheduler_foundation_packet();
        let public_packet =
            hala_scheduler_public_foundation_packet().expect("public scheduler foundation packet");
        let coordination_contracts = hala_scheduler_coordination_contracts();
        let recovery_points = hala_scheduler_shared_foundation_recovery_points();
        let coordination_ids = super::hala_scheduler_array_object_names(
            packet,
            "coordination_contracts",
            "contract_id",
        );
        let recovery_surfaces = super::hala_scheduler_array_object_names(
            packet,
            "shared_foundation_recovery_points",
            "scheduler_surface",
        );
        let public_coordination_ids = super::hala_scheduler_array_object_names(
            &public_packet,
            "coordination_contracts",
            "contract_id",
        );
        let public_recovery_surfaces = super::hala_scheduler_array_object_names(
            &public_packet,
            "shared_foundation_recovery_points",
            "scheduler_surface",
        );

        assert_eq!(
            coordination_contracts
                .iter()
                .map(|contract| contract.contract_id.clone())
                .collect::<Vec<_>>(),
            coordination_ids
        );
        assert_eq!(
            recovery_points
                .iter()
                .map(|point| point.scheduler_surface.clone())
                .collect::<Vec<_>>(),
            recovery_surfaces
        );
        assert_eq!(public_coordination_ids, coordination_ids);
        assert_eq!(public_recovery_surfaces, recovery_surfaces);
        assert!(
            super::hala_scheduler_extract_named_array(&public_packet, "runtime_alignment")
                .is_none()
        );
        assert!(super::hala_scheduler_extract_named_array(
            &public_packet,
            "shared_foundation_alignment",
        )
        .is_none());

        let runtime_alignment =
            hala_scheduler_coordination_contract("runtime_error_model_alignment")
                .expect("runtime alignment contract");
        let runtime_recovery =
            hala_scheduler_shared_foundation_recovery_point("runtime_and_error_model")
                .expect("runtime recovery point");

        assert_eq!(
            runtime_alignment.counterpart,
            "uniform runtime and error model"
        );
        assert!(runtime_alignment
            .frozen_assets
            .contains(&"scheduler_foundation_packet".to_string()));
        assert_eq!(runtime_recovery.shared_foundation, "hala.runtime.v1");
        assert_eq!(
            runtime_recovery.freeze_rule,
            "reuse the shared runtime contract and diagnostic tags directly"
        );
    }

    #[test]
    fn formal_object_lookup_and_payload_helpers_bridge_assets_templates_and_archives() {
        let formal_object = hala_scheduler_formal_object("scheduler_acceptance_profile")
            .expect("scheduler formal object lookup")
            .expect("scheduler formal object");

        assert_eq!(formal_object.object_name, "scheduler_acceptance_profile");
        assert_eq!(
            formal_object.asset_path,
            "workflow_runtime/scheduler_acceptance_profile.json"
        );
        assert_eq!(formal_object.commitment, "public_mainline");

        assert_eq!(
            hala_scheduler_formal_object_payload_json("scheduler_foundation_packet")
                .expect("scheduler formal object payload"),
            Some(hala_scheduler_foundation_packet().to_string())
        );
        assert_eq!(
            hala_scheduler_formal_object_payload_json(
                "thread_pool_template.desktop_research_batch"
            )
            .expect("scheduler template payload"),
            hala_scheduler_thread_pool_template("desktop_research_batch")
        );
        assert_eq!(
            hala_scheduler_formal_object_payload_json("scheduler_acceptance_profile")
                .expect("scheduler archive payload"),
            hala_scheduler_runtime_archive_json("scheduler_acceptance_profile")
                .expect("scheduler acceptance profile archive payload")
        );
        assert_eq!(
            hala_scheduler_formal_object("missing_formal_object")
                .expect("missing scheduler formal object lookup"),
            None
        );
        assert_eq!(
            hala_scheduler_formal_object_payload_json("missing_formal_object")
                .expect("missing scheduler formal object payload"),
            None
        );
    }

    #[test]
    fn capability_commitment_helpers_track_pending_first_usable_promotions() {
        let commitments = hala_scheduler_capability_commitments();
        let public_commitment =
            hala_scheduler_capability_commitment("operator_promotion_inventory")
                .expect("operator_promotion_inventory commitment");
        let commitment = hala_scheduler_capability_commitment("work_stealing_scheduler")
            .expect("work_stealing_scheduler commitment");

        assert!(commitments.contains(&public_commitment));
        assert_eq!(public_commitment.commitment, "public_mainline");
        assert_eq!(public_commitment.stage, "foundation_freeze");
        assert!(public_commitment.promotion_stage.is_empty());
        assert_eq!(
            public_commitment.related_workflows,
            vec![
                "desktop_research_batch".to_string(),
                "interactive_realtime_analysis".to_string(),
                "gpu_submission_recovery".to_string(),
            ]
        );
        assert!(public_commitment.entry_criteria.is_empty());
        assert!(commitments.contains(&commitment));
        assert_eq!(commitment.commitment, "internal_validation");
        assert_eq!(commitment.stage, "foundation_freeze");
        assert_eq!(commitment.promotion_stage, "first_usable_capabilities");
        assert!(commitment
            .related_objects
            .contains(&"scheduler_topology_chain".to_string()));
        assert!(commitment.related_workflows.is_empty());
        assert!(commitment.entry_criteria.iter().any(|criteria| {
            criteria == "cpu heavy graph shows positive tail latency improvement"
        }));
        assert_eq!(
            hala_scheduler_pending_promotion_capability_ids(),
            vec![
                "topological_sort_mainline".to_string(),
                "work_stealing_scheduler".to_string(),
            ]
        );
        assert!(hala_scheduler_capability_commitment("missing_capability").is_none());
        assert_eq!(
            hala_scheduler_role_targets(),
            vec![
                "runtime_and_performance_architect".to_string(),
                "parallel_algorithm_engineer".to_string(),
            ]
        );
    }

    #[test]
    fn stage_deliverable_lookup_preserves_frozen_contracts() {
        let deliverable = hala_scheduler_stage_deliverable("scheduler_public_workflow_bundles")
            .expect("stage deliverable should exist");

        assert!(hala_scheduler_stage_deliverables().contains(&deliverable));
        assert_eq!(deliverable.category, "public_sample");
        assert_eq!(deliverable.asset_path, "workflow_bundles");
        assert_eq!(deliverable.stage, "foundation_freeze");
        assert_eq!(deliverable.commitment, "public_mainline");
        assert_eq!(
            deliverable.audience,
            vec![
                "runtime_and_performance_architect".to_string(),
                "parallel_algorithm_engineer".to_string(),
            ]
        );
    }

    #[test]
    fn lookup_helpers_return_none_for_unknown_scheduler_ids() {
        assert!(hala_scheduler_stage_deliverable("missing.deliverable").is_none());
        assert!(hala_scheduler_external_bridges().is_empty());
        assert!(hala_scheduler_external_bridge("missing.bridge").is_none());
        assert!(hala_scheduler_workspace_route("missing.route").is_none());
    }

    #[test]
    fn workspace_route_helpers_freeze_workspace_integration_contracts() {
        let routes = hala_scheduler_workspace_routes();
        let desktop_route =
            hala_scheduler_workspace_route("hala.scheduler.foundation.desktop_workspace")
                .expect("desktop workspace route should exist");
        let unified_route =
            hala_scheduler_workspace_route("hala.scheduler.foundation.unified_scheduler")
                .expect("unified scheduler route should exist");
        let project_route =
            hala_scheduler_workspace_route("hala.scheduler.foundation.project_space")
                .expect("project space route should exist");

        assert_eq!(routes.len(), 3);
        assert!(routes.contains(&desktop_route));
        assert!(routes.contains(&unified_route));
        assert!(routes.contains(&project_route));
        assert_eq!(desktop_route.target, "desktop_shell.workspace");
        assert_eq!(desktop_route.source, "workflow_bundles");
        assert_eq!(
            desktop_route.object_types,
            vec![
                "hala.scheduler_workspace_entry".to_string(),
                "hala.task_graph_definition_spec".to_string(),
                "hala.thread_pool_config_template_set".to_string(),
                "hala.thread_pool_config_template".to_string(),
                "hala.operator_promotion_list".to_string(),
                "hala.scheduler_acceptance_gates".to_string(),
                "hala.scheduler_acceptance_sample_set".to_string(),
                "hala.scheduler_foundation_freeze_manifest".to_string(),
                "hala.scheduler_foundation_packet".to_string(),
                "hala.task_graph_snapshot".to_string(),
                "hala.schedule_log".to_string(),
                "hala.scheduler_topology_chain".to_string(),
                "hala.device_capability_catalog".to_string(),
                "hala.device_topology_snapshot".to_string(),
                "hala.gpu_job_ticket".to_string(),
                "hala.scheduler_acceptance_profile".to_string(),
                "hala.scheduler_acceptance_evidence".to_string(),
            ]
        );
        assert_eq!(unified_route.target, "unified_task_scheduler");
        assert_eq!(unified_route.source, "workflow_runtime");
        assert_eq!(
            unified_route.object_types,
            vec![
                "hala.task_graph_snapshot".to_string(),
                "hala.schedule_log".to_string(),
                "hala.scheduler_topology_chain".to_string(),
                "hala.device_capability_catalog".to_string(),
                "hala.device_topology_snapshot".to_string(),
                "hala.gpu_job_ticket".to_string(),
                "hala.scheduler_acceptance_profile".to_string(),
                "hala.scheduler_acceptance_evidence".to_string(),
            ]
        );
        assert_eq!(project_route.target, "project_space");
        assert_eq!(project_route.source, "workflow_bundles");
        assert_eq!(
            project_route.object_types,
            vec![
                "hala.scheduler_workspace_entry".to_string(),
                "hala.task_graph_definition_spec".to_string(),
                "hala.thread_pool_config_template_set".to_string(),
                "hala.thread_pool_config_template".to_string(),
                "hala.operator_promotion_list".to_string(),
                "hala.scheduler_acceptance_gates".to_string(),
                "hala.scheduler_acceptance_sample_set".to_string(),
                "hala.scheduler_foundation_freeze_manifest".to_string(),
                "hala.scheduler_foundation_packet".to_string(),
                "hala.task_graph_snapshot".to_string(),
                "hala.schedule_log".to_string(),
                "hala.scheduler_topology_chain".to_string(),
                "hala.device_capability_catalog".to_string(),
                "hala.device_topology_snapshot".to_string(),
                "hala.gpu_job_ticket".to_string(),
                "hala.scheduler_acceptance_profile".to_string(),
                "hala.scheduler_acceptance_evidence".to_string(),
            ]
        );
        assert!(hala_scheduler_workspace_entry().contains("\"routes\": ["));
    }

    #[test]
    fn direct_formal_asset_accessors_match_asset_registry() {
        assert_eq!(
            hala_scheduler_thread_pool_config_templates(),
            super::hala_scheduler_asset("thread_pool_config_templates")
                .expect("thread pool config templates asset should exist")
        );
        assert_eq!(
            hala_scheduler_acceptance_samples(),
            super::hala_scheduler_asset("scheduler_acceptance_samples")
                .expect("acceptance samples asset should exist")
        );
        assert_eq!(
            hala_scheduler_task_graph_definition_spec(),
            super::hala_scheduler_asset("task_graph_definition_spec")
                .expect("task graph definition spec asset should exist")
        );
        assert_eq!(
            hala_scheduler_operator_promotion_list(),
            super::hala_scheduler_asset("operator_promotion_list")
                .expect("operator promotion list asset should exist")
        );
        assert_eq!(
            hala_scheduler_device_capability_catalog_template(),
            super::hala_scheduler_asset("device_capability_catalog_template")
                .expect("device capability catalog template asset should exist")
        );
        assert_eq!(
            hala_scheduler_device_topology_snapshot_template(),
            super::hala_scheduler_asset("device_topology_snapshot_template")
                .expect("device topology snapshot template asset should exist")
        );
        assert_eq!(
            hala_scheduler_gpu_job_ticket_template(),
            super::hala_scheduler_asset("gpu_job_ticket_template")
                .expect("gpu job ticket template asset should exist")
        );
        assert_eq!(
            hala_scheduler_acceptance_gates(),
            super::hala_scheduler_asset("scheduler_acceptance_gates")
                .expect("acceptance gates asset should exist")
        );
        assert_eq!(
            hala_scheduler_workspace_entry(),
            super::hala_scheduler_asset("scheduler_workspace_entry")
                .expect("workspace entry asset should exist")
        );
        assert_eq!(
            hala_scheduler_foundation_manifest(),
            super::hala_scheduler_asset("scheduler_foundation_freeze_manifest")
                .expect("foundation manifest asset should exist")
        );
        assert_eq!(
            hala_scheduler_foundation_packet(),
            super::hala_scheduler_asset("scheduler_foundation_packet")
                .expect("foundation packet asset should exist")
        );
    }

    #[test]
    fn native_asset_surface_matches_rust_exports() {
        let rust_names: Vec<String> = hala_scheduler_asset_names()
            .iter()
            .map(|name| (*name).to_string())
            .collect();
        let native_names = native_asset_names();
        let task_graph_definition_spec = native_asset_text("task_graph_definition_spec");
        let acceptance_gates = native_asset_text("scheduler_acceptance_gates");

        assert_eq!(unsafe { hala_sched_asset_count() }, rust_names.len());
        assert_eq!(native_names, rust_names);
        assert_eq!(
            native_asset_name_find("task_graph_definition_spec").as_deref(),
            Some("task_graph_definition_spec")
        );
        assert_eq!(native_asset_name_find("missing_asset"), None);
        assert_eq!(
            task_graph_definition_spec,
            super::hala_scheduler_asset("task_graph_definition_spec")
                .expect("task graph definition spec asset"),
        );
        assert_eq!(
            acceptance_gates,
            super::hala_scheduler_asset("scheduler_acceptance_gates")
                .expect("scheduler acceptance gates asset"),
        );
    }

    #[test]
    fn acceptance_runtime_archives_are_exported() {
        let archive = hala_scheduler_runtime_archive_json("scheduler_acceptance_profile")
            .expect("scheduler acceptance profile archive")
            .expect("scheduler acceptance profile archive payload");

        assert!(archive.contains("\"object_type\": \"hala.scheduler_acceptance_profile_archive\""));
        assert!(archive.contains("\"schema_version\": 1"));
        assert!(archive.contains("\"freeze_stage\": 1"));
        assert!(archive.contains("\"diagnostic_tag\": \"foundation-freeze\""));
        assert!(archive.contains("\"version_trace\": \"freeze.1\""));
        assert!(archive.contains("\"runtime_contract\": \"hala.runtime.v1\""));
        assert!(archive.contains("\"error_contract\": \"hala.error.v1\""));
        assert!(archive.contains("\"workflow_count\": 3"));
        assert!(archive.contains("\"entry_count\": 3"));
    }

    #[test]
    fn workflow_runtime_exposes_acceptance_results() {
        let runtime_json = hala_scheduler_workflow_runtime_json("interactive_realtime_analysis")
            .expect("scheduler workflow runtime")
            .expect("scheduler workflow runtime payload");
        let profile_json = hala_scheduler_acceptance_profile_json("interactive_realtime_analysis")
            .expect("scheduler acceptance profile")
            .expect("scheduler acceptance profile payload");
        let evidence_json =
            hala_scheduler_acceptance_evidence_json("interactive_realtime_analysis")
                .expect("scheduler acceptance evidence")
                .expect("scheduler acceptance evidence payload");

        assert!(runtime_json.contains("\"scheduler_acceptance_profile\": {"));
        assert!(runtime_json.contains("\"scheduler_acceptance_evidence\": {"));
        assert!(profile_json.contains("\"object_type\": \"hala.scheduler_acceptance_profile\""));
        assert!(evidence_json.contains("\"workflow_id\": \"interactive_realtime_analysis\""));
    }

    #[test]
    fn schedule_logs_capture_degradation_and_retry_failure_paths() {
        let desktop_log = hala_scheduler_schedule_log_json("desktop_research_batch")
            .expect("desktop scheduler schedule log")
            .expect("desktop scheduler schedule log payload");
        let interactive_log = hala_scheduler_schedule_log_json("interactive_realtime_analysis")
            .expect("interactive scheduler schedule log")
            .expect("interactive scheduler schedule log payload");
        let recovery_log = hala_scheduler_schedule_log_json("gpu_submission_recovery")
            .expect("recovery scheduler schedule log")
            .expect("recovery scheduler schedule log payload");

        assert!(desktop_log.contains("\"record_count\": 24"));
        assert!(desktop_log.contains("\"event\": \"degraded\""));
        assert!(!desktop_log.contains("\"event\": \"failed\""));
        assert!(interactive_log.contains("\"record_count\": 17"));
        assert!(interactive_log.contains("\"event\": \"degraded\""));
        assert!(!interactive_log.contains("\"event\": \"failed\""));
        assert!(recovery_log.contains("\"record_count\": 20"));
        assert!(recovery_log.contains("\"event\": \"failed\""));
        assert!(recovery_log.contains("\"event\": \"degraded\""));
        assert!(recovery_log.contains("\"status\": -23"));
    }

    #[test]
    fn foundation_integrity_report_passes() {
        let report = hala_scheduler_foundation_integrity_report()
            .expect("scheduler foundation integrity report");
        let report_json = hala_scheduler_foundation_integrity_report_json()
            .expect("scheduler foundation integrity report json");

        assert!(report.passes);
        assert_eq!(report.issues.len(), 0);
        assert!(report
            .required_static_objects
            .iter()
            .any(|object| object == "operator_promotion_list"));
        assert!(report
            .required_static_objects
            .iter()
            .any(|object| object == "scheduler_foundation_packet"));
        assert_eq!(
            report.required_runtime_objects,
            vec![
                "task_graph_snapshot".to_string(),
                "schedule_log".to_string(),
                "scheduler_topology_chain".to_string(),
                "device_capability_catalog".to_string(),
                "device_topology_snapshot".to_string(),
                "gpu_job_ticket".to_string(),
                "scheduler_acceptance_profile".to_string(),
                "scheduler_acceptance_evidence".to_string(),
            ]
        );
        assert_eq!(report.runtime_archive_count, 8);
        assert!(report_json.contains("\"passes\": true"));
        assert!(report_json.contains("\"required_static_objects\": ["));
    }

    #[test]
    fn workspace_compare_surface_covers_frozen_scheduler_assets() {
        let workspace_entry = hala_scheduler_workspace_entry();

        for required_asset in [
            "assets/task_graph_definition_spec.json",
            "assets/thread_pool_config_templates.json",
            "assets/device_capability_catalog_template.json",
            "assets/device_topology_snapshot_template.json",
            "assets/gpu_job_ticket_template.json",
            "assets/operator_promotion_list.json",
            "assets/scheduler_workspace_entry.json",
            "workflow_runtime/task_graph_snapshot.json",
            "workflow_runtime/schedule_log.json",
            "workflow_runtime/scheduler_topology_chain.json",
            "workflow_runtime/device_capability_catalog.json",
            "workflow_runtime/device_topology_snapshot.json",
            "workflow_runtime/gpu_job_ticket.json",
            "workflow_runtime/scheduler_acceptance_profile.json",
            "workflow_runtime/scheduler_acceptance_evidence.json",
        ] {
            assert!(
                workspace_entry.contains(required_asset),
                "workspace compare surface should include {required_asset}"
            );
        }
    }

    #[test]
    fn workspace_view_surface_covers_frozen_scheduler_assets() {
        let workspace_entry = hala_scheduler_workspace_entry();

        for required_asset in [
            "assets/task_graph_definition_spec.json",
            "assets/thread_pool_config_templates.json",
            "assets/device_capability_catalog_template.json",
            "assets/device_topology_snapshot_template.json",
            "assets/gpu_job_ticket_template.json",
            "assets/operator_promotion_list.json",
            "assets/scheduler_foundation_packet.json",
            "workflow_runtime/task_graph_snapshot.json",
            "workflow_runtime/device_capability_catalog.json",
            "workflow_runtime/gpu_job_ticket.json",
            "workflow_runtime/scheduler_acceptance_profile.json",
            "workflow_runtime/scheduler_acceptance_evidence.json",
        ] {
            assert!(
                workspace_entry.contains(required_asset),
                "workspace view surface should include {required_asset}"
            );
        }
    }

    #[test]
    fn first_usable_readiness_report_is_promotion_ready() {
        let coverage = hala_scheduler_delivery_coverage();
        let report = hala_scheduler_first_usable_readiness_report()
            .expect("scheduler first usable readiness report");
        let report_json = hala_scheduler_first_usable_readiness_report_json()
            .expect("scheduler first usable readiness report json");

        assert!(!coverage
            .get("function")
            .map_or(true, |items| items.is_empty()));
        assert_eq!(report.target_stage, "first_usable_capabilities");
        assert_eq!(report.status, "ready");
        assert_eq!(report.external_bridge_count, 0);
        assert!(report.blocking_bridge_ids.is_empty());
        assert!(report.blocking_reasons.is_empty());
        assert!(report
            .pending_promotion_capability_ids
            .iter()
            .any(|capability| capability == "work_stealing_scheduler"));
        assert!(report
            .pending_promotion_capability_ids
            .iter()
            .any(|capability| capability == "topological_sort_mainline"));
        assert!(report_json.contains("\"target_stage\": \"first_usable_capabilities\""));
        assert!(report_json.contains("\"status\": \"ready\""));
    }

    #[test]
    fn runtime_direct_helpers_match_workflow_runtime_projection() {
        for workflow_name in hala_scheduler_workflow_bundle_names() {
            let runtime_json = hala_scheduler_workflow_runtime_json(&workflow_name)
                .expect("scheduler workflow runtime")
                .expect("scheduler workflow runtime payload");

            assert_eq!(
                hala_scheduler_extract_named_object(&runtime_json, "task_graph_snapshot")
                    .expect("task graph snapshot projection"),
                hala_scheduler_task_graph_snapshot_json(&workflow_name)
                    .expect("task graph snapshot helper")
                    .expect("task graph snapshot payload")
            );
            assert_eq!(
                hala_scheduler_extract_named_object(&runtime_json, "schedule_log")
                    .expect("schedule log projection"),
                hala_scheduler_schedule_log_json(&workflow_name)
                    .expect("schedule log helper")
                    .expect("schedule log payload")
            );
            assert_eq!(
                hala_scheduler_extract_named_object(&runtime_json, "scheduler_topology_chain")
                    .expect("scheduler topology projection"),
                hala_scheduler_topology_chain_json(&workflow_name)
                    .expect("scheduler topology helper")
                    .expect("scheduler topology payload")
            );
            assert_eq!(
                hala_scheduler_extract_named_object(&runtime_json, "device_capability_catalog")
                    .expect("device capability catalog projection"),
                hala_scheduler_device_capability_catalog_json(&workflow_name)
                    .expect("device capability catalog helper")
                    .expect("device capability catalog payload")
            );
            assert_eq!(
                hala_scheduler_extract_named_object(&runtime_json, "device_topology_snapshot")
                    .expect("device topology snapshot projection"),
                hala_scheduler_device_topology_snapshot_json(&workflow_name)
                    .expect("device topology snapshot helper")
                    .expect("device topology snapshot payload")
            );
            let runtime_gpu_job_ticket =
                hala_scheduler_extract_named_object(&runtime_json, "gpu_job_ticket")
                    .map(str::to_string);
            assert_eq!(
                runtime_gpu_job_ticket,
                hala_scheduler_gpu_job_ticket_json(&workflow_name).expect("gpu job ticket helper")
            );
        }

        assert!(hala_scheduler_task_graph_snapshot_json("missing_workflow")
            .expect("missing task graph snapshot")
            .is_none());
        assert!(hala_scheduler_schedule_log_json("missing_workflow")
            .expect("missing schedule log")
            .is_none());
        assert!(hala_scheduler_topology_chain_json("missing_workflow")
            .expect("missing topology chain")
            .is_none());
        assert!(
            hala_scheduler_device_capability_catalog_json("missing_workflow")
                .expect("missing device capability catalog")
                .is_none()
        );
        assert!(
            hala_scheduler_device_topology_snapshot_json("missing_workflow")
                .expect("missing device topology snapshot")
                .is_none()
        );
        assert!(hala_scheduler_gpu_job_ticket_json("missing_workflow")
            .expect("missing gpu job ticket")
            .is_none());
    }

    #[test]
    fn runtime_archive_direct_helpers_match_generic_archive_surface() {
        let archive_helpers: [(&str, fn() -> std::io::Result<String>); 8] = [
            (
                "task_graph_snapshot",
                hala_scheduler_task_graph_snapshot_archive_json,
            ),
            ("schedule_log", hala_scheduler_schedule_log_archive_json),
            (
                "scheduler_topology_chain",
                hala_scheduler_topology_chain_archive_json,
            ),
            (
                "device_capability_catalog",
                hala_scheduler_device_capability_catalog_archive_json,
            ),
            (
                "device_topology_snapshot",
                hala_scheduler_device_topology_snapshot_archive_json,
            ),
            ("gpu_job_ticket", hala_scheduler_gpu_job_ticket_archive_json),
            (
                "scheduler_acceptance_profile",
                hala_scheduler_acceptance_profile_archive_json,
            ),
            (
                "scheduler_acceptance_evidence",
                hala_scheduler_acceptance_evidence_archive_json,
            ),
        ];

        for (archive_name, direct_helper) in archive_helpers {
            assert_eq!(
                direct_helper().expect("direct runtime archive helper"),
                hala_scheduler_runtime_archive_json(archive_name)
                    .expect("generic runtime archive helper")
                    .expect("runtime archive payload")
            );
        }
    }

    #[test]
    fn workflow_bundle_carries_readiness_reports() {
        let bundle_json = hala_scheduler_workflow_bundle_json("desktop_research_batch")
            .expect("scheduler workflow bundle")
            .expect("scheduler workflow bundle payload");

        assert!(bundle_json.contains(hala_scheduler_task_graph_definition_spec()));
        assert!(bundle_json.contains(hala_scheduler_device_capability_catalog_template()));
        assert!(bundle_json.contains(hala_scheduler_device_topology_snapshot_template()));
        assert!(bundle_json.contains(hala_scheduler_gpu_job_ticket_template()));
        assert!(bundle_json.contains(hala_scheduler_acceptance_gates()));
        assert!(bundle_json.contains("\"operator_promotion_list\": {"));
        assert!(bundle_json.contains("\"object_type\": \"hala.operator_promotion_list\""));
        assert!(bundle_json.contains("\"foundation_integrity_report\": {"));
        assert!(bundle_json.contains("\"first_usable_readiness_report\": {"));
    }

    #[test]
    fn native_formal_objects_match_rust_exports() {
        let rust_objects = hala_scheduler_formal_objects().expect("scheduler formal objects");
        let native_count = unsafe { hala_sched_formal_object_count() };
        let mut native_objects = BTreeMap::new();

        assert_eq!(native_count, rust_objects.len());

        for index in 0..native_count {
            let object = unsafe { hala_sched_formal_object_at(index) };
            assert!(
                !object.is_null(),
                "native formal object pointer should exist"
            );

            let text = native_text(
                "hala_sched_formal_object_format",
                |buffer, buffer_size, written| unsafe {
                    hala_sched_formal_object_format(object, buffer, buffer_size, written)
                },
            );
            let values = native_key_values(&text);
            let object_name = values
                .get("object_name")
                .cloned()
                .expect("native formal object name");

            native_objects.insert(object_name, values);
        }

        for object in rust_objects {
            let native = native_objects
                .get(&object.object_name)
                .expect("native formal object should exist");

            assert_eq!(
                native.get("object_type").map(String::as_str),
                Some(object.object_type.as_str())
            );
            assert_eq!(
                native.get("asset_name").map(String::as_str),
                Some(object.asset_name.as_str())
            );
            assert_eq!(
                native.get("asset_path").map(String::as_str),
                Some(object.asset_path.as_str())
            );
            assert_eq!(
                native.get("commitment").map(String::as_str),
                Some(object.commitment.as_str())
            );
            assert_eq!(
                native.get("version").map(String::as_str),
                Some(object.version.as_str())
            );
            assert_eq!(
                native.get("digest").map(String::as_str),
                Some(object.digest.as_str())
            );
            assert_eq!(
                native_indexed_values(native, "required_by_workflow"),
                object.required_by_workflows
            );
            assert_eq!(
                native_indexed_values(native, "integration_target"),
                object.integration_targets
            );
        }
    }

    #[test]
    fn native_external_bridge_surface_matches_rust_exports() {
        let rust_bridges = hala_scheduler_external_bridges();
        let native_count = unsafe { hala_sched_external_bridge_count() };
        let mut native_bridges = BTreeMap::new();

        assert_eq!(native_count, rust_bridges.len());

        for index in 0..native_count {
            let bridge = unsafe { hala_sched_external_bridge_at(index) };
            assert!(
                !bridge.is_null(),
                "native external bridge pointer should exist"
            );

            let text = native_text(
                "hala_sched_external_bridge_format",
                |buffer, buffer_size, written| unsafe {
                    hala_sched_external_bridge_format(bridge, buffer, buffer_size, written)
                },
            );
            let values = native_key_values(&text);
            let bridge_id = values
                .get("bridge_id")
                .cloned()
                .expect("native external bridge id");

            native_bridges.insert(bridge_id, values);
        }

        for bridge in rust_bridges {
            let native = native_bridges
                .get(&bridge.bridge_id)
                .expect("native external bridge should exist");

            assert_eq!(
                native.get("upstream").map(String::as_str),
                Some(bridge.upstream.as_str())
            );
            assert_eq!(
                native.get("scope").map(String::as_str),
                Some(bridge.scope.as_str())
            );
            assert_eq!(
                native.get("commitment").map(String::as_str),
                Some(bridge.commitment.as_str())
            );
            assert_eq!(
                native.get("replacement_plan").map(String::as_str),
                Some(bridge.replacement_plan.as_str())
            );
            assert_eq!(
                native.get("exit_condition").map(String::as_str),
                Some(bridge.exit_condition.as_str())
            );
        }

        assert_eq!(native_external_bridge_text_by_name("missing.bridge"), None);
        assert_eq!(
            unsafe {
                hala_sched_external_bridge_format(
                    std::ptr::null(),
                    std::ptr::null_mut(),
                    0,
                    std::ptr::null_mut(),
                )
            },
            crate::ffi::HALA_ERR_NULL_PTR
        );
    }

    #[test]
    fn native_workspace_route_surface_matches_rust_exports() {
        let rust_routes = hala_scheduler_workspace_routes();
        let native_routes = native_workspace_routes();

        assert_eq!(
            unsafe { hala_sched_workspace_route_count() },
            rust_routes.len()
        );
        assert_eq!(native_routes, rust_routes);
        assert!(unsafe { hala_sched_workspace_route_at(native_routes.len()) }.is_null());

        for route_id in [
            "hala.scheduler.foundation.desktop_workspace",
            "hala.scheduler.foundation.unified_scheduler",
            "hala.scheduler.foundation.project_space",
        ] {
            let rust_lookup = hala_scheduler_workspace_route(route_id)
                .expect("rust workspace route should exist");
            let native_lookup = native_key_values(
                &native_workspace_route_text_by_id(route_id)
                    .expect("native workspace route should exist"),
            );
            let object_type_count = rust_lookup.object_types.len().to_string();

            assert_eq!(
                native_lookup.get("target").map(String::as_str),
                Some(rust_lookup.target.as_str())
            );
            assert_eq!(
                native_lookup.get("source").map(String::as_str),
                Some(rust_lookup.source.as_str())
            );
            assert_eq!(
                native_lookup.get("object_type_count").map(String::as_str),
                Some(object_type_count.as_str())
            );
            assert_eq!(
                native_indexed_values(&native_lookup, "object_type"),
                rust_lookup.object_types
            );
        }
        assert_eq!(native_workspace_route_text_by_id("missing.route"), None);
        assert_eq!(
            unsafe {
                hala_sched_workspace_route_format(
                    std::ptr::null(),
                    std::ptr::null_mut(),
                    0,
                    std::ptr::null_mut(),
                )
            },
            crate::ffi::HALA_ERR_NULL_PTR
        );
    }

    #[test]
    fn native_foundation_packet_string_query_surfaces_match_rust_exports() {
        let rust_public_capabilities = super::hala_scheduler_public_capabilities();
        let rust_internal_validation_capabilities =
            super::hala_scheduler_internal_validation_capabilities();
        let rust_integration_targets = super::hala_scheduler_integration_targets();
        let rust_role_targets = super::hala_scheduler_role_targets();
        let rust_reference_profiles = super::hala_scheduler_reference_profiles();
        let rust_hardware_lanes = super::hala_scheduler_hardware_evaluation_lanes();
        let rust_pending_promotion_capability_ids =
            super::hala_scheduler_pending_promotion_capability_ids();

        assert_eq!(
            unsafe { hala_sched_public_capability_count() },
            rust_public_capabilities.len()
        );
        assert_eq!(
            native_string_values(
                rust_public_capabilities.len(),
                hala_sched_public_capability_at,
                "hala_sched_public_capability_at",
            ),
            rust_public_capabilities
        );
        assert!(
            unsafe { hala_sched_public_capability_at(rust_public_capabilities.len()) }.is_null()
        );

        assert_eq!(
            unsafe { hala_sched_internal_validation_capability_count() },
            rust_internal_validation_capabilities.len()
        );
        assert_eq!(
            native_string_values(
                rust_internal_validation_capabilities.len(),
                hala_sched_internal_validation_capability_at,
                "hala_sched_internal_validation_capability_at",
            ),
            rust_internal_validation_capabilities
        );
        assert!(unsafe {
            hala_sched_internal_validation_capability_at(
                rust_internal_validation_capabilities.len(),
            )
        }
        .is_null());

        assert_eq!(
            unsafe { hala_sched_integration_target_count() },
            rust_integration_targets.len()
        );
        assert_eq!(
            native_string_values(
                rust_integration_targets.len(),
                hala_sched_integration_target_at,
                "hala_sched_integration_target_at",
            ),
            rust_integration_targets
        );
        assert!(
            unsafe { hala_sched_integration_target_at(rust_integration_targets.len()) }.is_null()
        );

        assert_eq!(
            unsafe { hala_sched_role_target_count() },
            rust_role_targets.len()
        );
        assert_eq!(
            native_string_values(
                rust_role_targets.len(),
                hala_sched_role_target_at,
                "hala_sched_role_target_at",
            ),
            rust_role_targets
        );
        assert!(unsafe { hala_sched_role_target_at(rust_role_targets.len()) }.is_null());

        assert_eq!(
            unsafe { hala_sched_reference_profile_count() },
            rust_reference_profiles.len()
        );
        assert_eq!(
            native_string_values(
                rust_reference_profiles.len(),
                hala_sched_reference_profile_at,
                "hala_sched_reference_profile_at",
            ),
            rust_reference_profiles
        );
        assert!(
            unsafe { hala_sched_reference_profile_at(rust_reference_profiles.len()) }.is_null()
        );

        assert_eq!(
            unsafe { hala_sched_hardware_evaluation_lane_count() },
            rust_hardware_lanes.len()
        );
        assert_eq!(
            native_string_values(
                rust_hardware_lanes.len(),
                hala_sched_hardware_evaluation_lane_at,
                "hala_sched_hardware_evaluation_lane_at",
            ),
            rust_hardware_lanes
        );
        assert!(
            unsafe { hala_sched_hardware_evaluation_lane_at(rust_hardware_lanes.len()) }.is_null()
        );

        assert_eq!(
            unsafe { hala_sched_pending_promotion_capability_count() },
            rust_pending_promotion_capability_ids.len()
        );
        assert_eq!(
            native_string_values(
                rust_pending_promotion_capability_ids.len(),
                hala_sched_pending_promotion_capability_at,
                "hala_sched_pending_promotion_capability_at",
            ),
            rust_pending_promotion_capability_ids
        );
        assert!(unsafe {
            hala_sched_pending_promotion_capability_at(rust_pending_promotion_capability_ids.len())
        }
        .is_null());
    }

    #[test]
    fn native_first_usable_string_query_surfaces_match_rust_exports() {
        let rust_report = hala_scheduler_first_usable_readiness_report()
            .expect("scheduler first usable readiness report");

        assert_eq!(
            unsafe { hala_sched_first_usable_blocking_bridge_count() },
            rust_report.blocking_bridge_ids.len()
        );
        assert_eq!(
            native_string_values(
                rust_report.blocking_bridge_ids.len(),
                hala_sched_first_usable_blocking_bridge_at,
                "hala_sched_first_usable_blocking_bridge_at",
            ),
            rust_report.blocking_bridge_ids
        );
        assert!(unsafe {
            hala_sched_first_usable_blocking_bridge_at(rust_report.blocking_bridge_ids.len())
        }
        .is_null());

        assert_eq!(
            unsafe { hala_sched_first_usable_missing_delivery_category_count() },
            rust_report.missing_delivery_categories.len()
        );
        assert_eq!(
            native_string_values(
                rust_report.missing_delivery_categories.len(),
                hala_sched_first_usable_missing_delivery_category_at,
                "hala_sched_first_usable_missing_delivery_category_at",
            ),
            rust_report.missing_delivery_categories
        );
        assert!(unsafe {
            hala_sched_first_usable_missing_delivery_category_at(
                rust_report.missing_delivery_categories.len(),
            )
        }
        .is_null());

        assert_eq!(
            unsafe { hala_sched_first_usable_blocking_reason_count() },
            rust_report.blocking_reasons.len()
        );
        assert_eq!(
            native_string_values(
                rust_report.blocking_reasons.len(),
                hala_sched_first_usable_blocking_reason_at,
                "hala_sched_first_usable_blocking_reason_at",
            ),
            rust_report.blocking_reasons
        );
        assert!(unsafe {
            hala_sched_first_usable_blocking_reason_at(rust_report.blocking_reasons.len())
        }
        .is_null());
    }

    #[test]
    fn native_stage_deliverable_surface_matches_rust_exports() {
        let rust_deliverables = hala_scheduler_stage_deliverables();
        let native_deliverables = native_stage_deliverables();

        assert_eq!(
            unsafe { hala_sched_stage_deliverable_count() },
            rust_deliverables.len()
        );
        assert_eq!(native_deliverables, rust_deliverables);
        assert!(unsafe { hala_sched_stage_deliverable_at(native_deliverables.len()) }.is_null());

        let rust_lookup = hala_scheduler_stage_deliverable("scheduler_public_workflow_bundles")
            .expect("rust stage deliverable should exist");
        let native_lookup = native_key_values(
            &native_stage_deliverable_text_by_id("scheduler_public_workflow_bundles")
                .expect("native stage deliverable should exist"),
        );

        assert_eq!(
            native_lookup.get("category").map(String::as_str),
            Some(rust_lookup.category.as_str())
        );
        assert_eq!(
            native_lookup.get("asset_path").map(String::as_str),
            Some(rust_lookup.asset_path.as_str())
        );
        assert_eq!(
            native_lookup.get("stage").map(String::as_str),
            Some(rust_lookup.stage.as_str())
        );
        assert_eq!(
            native_lookup.get("commitment").map(String::as_str),
            Some(rust_lookup.commitment.as_str())
        );
        assert_eq!(
            native_indexed_values(&native_lookup, "audience"),
            rust_lookup.audience
        );
        assert_eq!(
            native_stage_deliverable_text_by_id("missing.deliverable"),
            None
        );
        assert_eq!(
            unsafe {
                hala_sched_stage_deliverable_format(
                    std::ptr::null(),
                    std::ptr::null_mut(),
                    0,
                    std::ptr::null_mut(),
                )
            },
            crate::ffi::HALA_ERR_INVALID_ARG
        );
    }

    #[test]
    fn native_capability_commitment_surface_matches_rust_exports() {
        let rust_commitments = hala_scheduler_capability_commitments();
        let native_commitments = native_capability_commitments();

        assert_eq!(
            unsafe { hala_sched_capability_commitment_count() },
            rust_commitments.len()
        );
        assert_eq!(native_commitments, rust_commitments);
        assert!(unsafe { hala_sched_capability_commitment_at(native_commitments.len()) }.is_null());

        let rust_lookup = hala_scheduler_capability_commitment("work_stealing_scheduler")
            .expect("rust capability commitment should exist");
        let native_lookup = native_key_values(
            &native_capability_commitment_text_by_id("work_stealing_scheduler")
                .expect("native capability commitment should exist"),
        );

        assert_eq!(
            native_lookup.get("commitment").map(String::as_str),
            Some(rust_lookup.commitment.as_str())
        );
        assert_eq!(
            native_lookup.get("stage").map(String::as_str),
            Some(rust_lookup.stage.as_str())
        );
        assert_eq!(
            native_lookup.get("promotion_stage").map(String::as_str),
            Some(rust_lookup.promotion_stage.as_str())
        );
        assert_eq!(
            native_indexed_values(&native_lookup, "related_object"),
            rust_lookup.related_objects
        );
        assert_eq!(
            native_indexed_values(&native_lookup, "related_workflow"),
            rust_lookup.related_workflows
        );
        assert_eq!(
            native_indexed_values(&native_lookup, "entry_criteria"),
            rust_lookup.entry_criteria
        );
        assert_eq!(
            native_capability_commitment_text_by_id("missing_capability"),
            None
        );
        assert_eq!(
            unsafe {
                hala_sched_capability_commitment_format(
                    std::ptr::null(),
                    std::ptr::null_mut(),
                    0,
                    std::ptr::null_mut(),
                )
            },
            crate::ffi::HALA_ERR_NULL_PTR
        );
    }

    #[test]
    fn native_coordination_contract_surface_matches_rust_exports() {
        let rust_contracts = hala_scheduler_coordination_contracts();
        let native_contracts = native_coordination_contracts();

        assert_eq!(
            unsafe { hala_sched_coordination_contract_count() },
            rust_contracts.len()
        );
        assert_eq!(native_contracts, rust_contracts);
        assert!(unsafe { hala_sched_coordination_contract_at(native_contracts.len()) }.is_null());

        let rust_lookup = hala_scheduler_coordination_contract("runtime_error_model_alignment")
            .expect("rust coordination contract should exist");
        let native_lookup = native_key_values(
            &native_coordination_contract_text_by_id("runtime_error_model_alignment")
                .expect("native coordination contract should exist"),
        );

        assert_eq!(
            native_lookup.get("counterpart").map(String::as_str),
            Some(rust_lookup.counterpart.as_str())
        );
        assert_eq!(
            native_lookup.get("relationship").map(String::as_str),
            Some(rust_lookup.relationship.as_str())
        );
        assert_eq!(
            native_indexed_values(&native_lookup, "frozen_asset"),
            rust_lookup.frozen_assets
        );
        assert_eq!(
            native_lookup.get("exit_condition").map(String::as_str),
            Some(rust_lookup.exit_condition.as_str())
        );
        assert_eq!(
            native_coordination_contract_text_by_id("missing.contract"),
            None
        );
        assert_eq!(
            unsafe {
                hala_sched_coordination_contract_format(
                    std::ptr::null(),
                    std::ptr::null_mut(),
                    0,
                    std::ptr::null_mut(),
                )
            },
            crate::ffi::HALA_ERR_NULL_PTR
        );
    }

    #[test]
    fn native_shared_foundation_recovery_point_surface_matches_rust_exports() {
        let rust_recovery_points = hala_scheduler_shared_foundation_recovery_points();
        let native_recovery_points = native_shared_foundation_recovery_points();

        assert_eq!(
            unsafe { hala_sched_shared_foundation_recovery_point_count() },
            rust_recovery_points.len()
        );
        assert_eq!(native_recovery_points, rust_recovery_points);
        assert!(unsafe {
            hala_sched_shared_foundation_recovery_point_at(native_recovery_points.len())
        }
        .is_null());

        let rust_lookup =
            hala_scheduler_shared_foundation_recovery_point("runtime_and_error_model")
                .expect("rust shared foundation recovery point should exist");
        let native_lookup = native_key_values(
            &native_shared_foundation_recovery_point_text_by_surface("runtime_and_error_model")
                .expect("native shared foundation recovery point should exist"),
        );

        assert_eq!(
            native_lookup.get("shared_foundation").map(String::as_str),
            Some(rust_lookup.shared_foundation.as_str())
        );
        assert_eq!(
            native_lookup.get("freeze_rule").map(String::as_str),
            Some(rust_lookup.freeze_rule.as_str())
        );
        assert_eq!(
            native_lookup.get("exit_condition").map(String::as_str),
            Some(rust_lookup.exit_condition.as_str())
        );
        assert_eq!(
            native_shared_foundation_recovery_point_text_by_surface("missing.surface"),
            None
        );
        assert_eq!(
            unsafe {
                hala_sched_shared_foundation_recovery_point_format(
                    std::ptr::null(),
                    std::ptr::null_mut(),
                    0,
                    std::ptr::null_mut(),
                )
            },
            crate::ffi::HALA_ERR_NULL_PTR
        );
    }

    #[test]
    fn native_phase_progression_surface_matches_rust_exports() {
        let rust_steps = hala_scheduler_phase_progression();
        let native_steps = native_phase_progression();

        assert_eq!(
            unsafe { hala_sched_phase_progression_count() },
            rust_steps.len()
        );
        assert_eq!(native_steps, rust_steps);
        assert!(unsafe { hala_sched_phase_progression_at(native_steps.len()) }.is_null());
    }

    #[test]
    fn native_delivery_coverage_matches_rust_exports() {
        let rust_coverage = hala_scheduler_delivery_coverage();
        let native = native_delivery_coverage();
        let native_text = native_key_values(&native_delivery_coverage_text(&native));

        for (category, native_count) in [
            ("function", native.function_count),
            ("performance", native.performance_count),
            ("diagnostic", native.diagnostic_count),
            ("document", native.document_count),
            ("template", native.template_count),
            ("public_sample", native.public_sample_count),
            ("integration", native.integration_count),
        ] {
            assert_eq!(
                rust_coverage.get(category).map_or(0usize, Vec::len),
                native_count
            );

            let key = format!("{category}_count");
            let value = native_count.to_string();
            assert_eq!(
                native_text.get(&key).map(String::as_str),
                Some(value.as_str())
            );
        }

        let public_capability_count = hala_scheduler_public_capabilities().len();
        let internal_validation_capability_count =
            hala_scheduler_internal_validation_capabilities().len();
        let public_capability_count_text = public_capability_count.to_string();
        let internal_validation_capability_count_text =
            internal_validation_capability_count.to_string();

        assert_eq!(native.public_capability_count, public_capability_count);
        assert_eq!(
            native.internal_validation_capability_count,
            internal_validation_capability_count
        );
        assert_eq!(
            native_text
                .get("public_capability_count")
                .map(String::as_str),
            Some(public_capability_count_text.as_str())
        );
        assert_eq!(
            native_text
                .get("internal_validation_capability_count")
                .map(String::as_str),
            Some(internal_validation_capability_count_text.as_str())
        );
    }

    #[test]
    fn native_reports_match_rust_exports() {
        let rust_integrity = hala_scheduler_foundation_integrity_report()
            .expect("scheduler foundation integrity report");
        let rust_readiness = hala_scheduler_first_usable_readiness_report()
            .expect("scheduler first usable readiness report");

        assert_eq!(native_foundation_integrity_report(), rust_integrity);
        assert_eq!(native_first_usable_readiness_report(), rust_readiness);
    }

    #[test]
    fn ffi_foundation_integrity_report_keeps_all_runtime_objects() {
        let native = native_foundation_integrity_report();

        assert_eq!(crate::ffi::HALA_SCHED_REQUIRED_RUNTIME_OBJECT_COUNT, 8);
        assert_eq!(
            native.required_runtime_objects.len(),
            crate::ffi::HALA_SCHED_REQUIRED_RUNTIME_OBJECT_COUNT
        );
        assert_eq!(
            native.required_runtime_objects,
            vec![
                "task_graph_snapshot".to_string(),
                "schedule_log".to_string(),
                "scheduler_topology_chain".to_string(),
                "device_capability_catalog".to_string(),
                "device_topology_snapshot".to_string(),
                "gpu_job_ticket".to_string(),
                "scheduler_acceptance_profile".to_string(),
                "scheduler_acceptance_evidence".to_string(),
            ]
        );
    }

    #[test]
    fn native_runtime_archive_surface_exposes_formal_archive_entries() {
        let rust_archive_names: Vec<String> = super::hala_scheduler_runtime_archive_names()
            .iter()
            .map(|name| (*name).to_string())
            .collect();
        let archive_text = native_runtime_archive_text("scheduler_acceptance_profile");
        let gpu_archive_text = native_runtime_archive_text("gpu_job_ticket");

        assert_eq!(
            unsafe { hala_sched_runtime_archive_count() },
            rust_archive_names.len()
        );
        assert_eq!(native_runtime_archive_names(), rust_archive_names);
        assert_eq!(
            native_runtime_archive_name_find("scheduler_acceptance_profile").as_deref(),
            Some("scheduler_acceptance_profile")
        );
        assert_eq!(native_runtime_archive_name_find("missing_archive"), None);
        assert!(archive_text.contains("object_type=hala.scheduler_acceptance_profile_archive"));
        assert!(archive_text.contains("entry_count=3"));
        assert!(archive_text.contains("entry[0].workflow_id=desktop_research_batch"));
        assert!(archive_text.contains("entry[0].payload.present=1"));
        assert!(
            archive_text.contains("entry[0].payload.object_type=hala.scheduler_acceptance_profile")
        );
        assert!(gpu_archive_text.contains("object_type=hala.gpu_job_ticket_archive"));
        assert!(gpu_archive_text.contains("entry[1].payload.present=0"));
        assert!(gpu_archive_text.contains("entry[2].payload.present=1"));
    }

    #[test]
    fn native_direct_runtime_archive_bridges_match_generic_archive_surface() {
        assert_eq!(
            native_task_graph_snapshot_archive_text(),
            native_runtime_archive_text("task_graph_snapshot")
        );
        assert_eq!(
            native_schedule_log_archive_text(),
            native_runtime_archive_text("schedule_log")
        );
        assert_eq!(
            native_scheduler_topology_chain_archive_text(),
            native_runtime_archive_text("scheduler_topology_chain")
        );
        assert_eq!(
            native_device_capability_catalog_archive_text(),
            native_runtime_archive_text("device_capability_catalog")
        );
        assert_eq!(
            native_device_topology_snapshot_archive_text(),
            native_runtime_archive_text("device_topology_snapshot")
        );
        assert_eq!(
            native_gpu_job_ticket_archive_text(),
            native_runtime_archive_text("gpu_job_ticket")
        );
        assert_eq!(
            native_scheduler_acceptance_profile_archive_text(),
            native_runtime_archive_text("scheduler_acceptance_profile")
        );
        assert_eq!(
            native_scheduler_acceptance_evidence_archive_text(),
            native_runtime_archive_text("scheduler_acceptance_evidence")
        );
    }

    #[test]
    fn native_formal_object_payload_surface_covers_assets_templates_and_archives() {
        let asset_text = native_formal_object_payload_text("scheduler_foundation_packet");
        let template_text =
            native_formal_object_payload_text("thread_pool_template.desktop_research_batch");
        let archive_text = native_formal_object_payload_text("scheduler_acceptance_profile");

        assert!(asset_text.contains("\"object_type\": \"hala.scheduler_foundation_packet\""));
        assert!(template_text.contains("template_name=desktop_research_batch"));
        assert!(template_text.contains("workflow_name=desktop_research_batch"));
        assert!(archive_text.contains("object_type=hala.scheduler_acceptance_profile_archive"));
        assert!(archive_text.contains("entry[2].workflow_id=gpu_submission_recovery"));
    }

    #[test]
    fn native_formal_object_lookup_supports_named_access() {
        let values = native_key_values(&native_formal_object_text_by_name(
            "scheduler_acceptance_profile",
        ));

        assert_eq!(
            values.get("object_name").map(String::as_str),
            Some("scheduler_acceptance_profile")
        );
        assert_eq!(
            values.get("asset_path").map(String::as_str),
            Some("workflow_runtime/scheduler_acceptance_profile.json")
        );
        assert_eq!(
            values.get("commitment").map(String::as_str),
            Some("public_mainline")
        );
    }

    #[test]
    fn native_workflow_runtime_surface_matches_rust_exports() {
        let rust_names = hala_scheduler_workflow_bundle_names();
        let runtime_archive_names: Vec<String> = super::hala_scheduler_runtime_archive_names()
            .iter()
            .map(|name| (*name).to_string())
            .collect();
        let runtime_archive_count = runtime_archive_names.len().to_string();
        let workflow_name = "interactive_realtime_analysis";
        let runtime_json = hala_scheduler_workflow_runtime_json(workflow_name)
            .expect("scheduler workflow runtime")
            .expect("scheduler workflow runtime payload");
        let native_runtime = native_key_values(&native_workflow_runtime_text(workflow_name));

        assert_eq!(
            unsafe { hala_sched_workflow_runtime_count() },
            rust_names.len()
        );
        assert_eq!(native_workflow_runtime_names(), rust_names);
        assert_eq!(
            native_workflow_runtime_name_find(workflow_name).as_deref(),
            Some(workflow_name)
        );
        assert_eq!(native_workflow_runtime_name_find("missing_workflow"), None);
        assert_eq!(
            native_runtime.get("workflow_id").map(String::as_str),
            Some(workflow_name)
        );
        assert_eq!(
            native_runtime
                .get("runtime_archive_count")
                .map(String::as_str),
            Some(runtime_archive_count.as_str())
        );
        assert_eq!(
            native_indexed_values(&native_runtime, "runtime_archive"),
            runtime_archive_names
        );
        assert_eq!(
            native_runtime
                .get("task_graph_snapshot.object_type")
                .map(String::as_str),
            super::hala_scheduler_json_string_field_owned(
                hala_scheduler_extract_named_object(&runtime_json, "task_graph_snapshot")
                    .expect("task graph snapshot projection"),
                "object_type",
            )
            .as_deref()
        );
        assert_eq!(
            native_runtime
                .get("schedule_log.object_type")
                .map(String::as_str),
            super::hala_scheduler_json_string_field_owned(
                hala_scheduler_extract_named_object(&runtime_json, "schedule_log")
                    .expect("schedule log projection"),
                "object_type",
            )
            .as_deref()
        );
        assert_eq!(
            native_runtime
                .get("scheduler_topology_chain.object_type")
                .map(String::as_str),
            super::hala_scheduler_json_string_field_owned(
                hala_scheduler_extract_named_object(&runtime_json, "scheduler_topology_chain")
                    .expect("scheduler topology projection"),
                "object_type",
            )
            .as_deref()
        );
        assert_eq!(
            native_runtime
                .get("device_capability_catalog.object_type")
                .map(String::as_str),
            super::hala_scheduler_json_string_field_owned(
                hala_scheduler_extract_named_object(&runtime_json, "device_capability_catalog")
                    .expect("device capability catalog projection"),
                "object_type",
            )
            .as_deref()
        );
        assert_eq!(
            native_runtime
                .get("device_topology_snapshot.object_type")
                .map(String::as_str),
            super::hala_scheduler_json_string_field_owned(
                hala_scheduler_extract_named_object(&runtime_json, "device_topology_snapshot")
                    .expect("device topology snapshot projection"),
                "object_type",
            )
            .as_deref()
        );
        assert_eq!(
            native_runtime
                .get("scheduler_acceptance_profile.object_type")
                .map(String::as_str),
            super::hala_scheduler_json_string_field_owned(
                hala_scheduler_extract_named_object(&runtime_json, "scheduler_acceptance_profile")
                    .expect("scheduler acceptance profile projection"),
                "object_type",
            )
            .as_deref()
        );
        assert_eq!(
            native_runtime
                .get("scheduler_acceptance_evidence.object_type")
                .map(String::as_str),
            super::hala_scheduler_json_string_field_owned(
                hala_scheduler_extract_named_object(&runtime_json, "scheduler_acceptance_evidence")
                    .expect("scheduler acceptance evidence projection"),
                "object_type",
            )
            .as_deref()
        );
        assert_eq!(
            native_runtime
                .get("scheduler_acceptance_evidence.workflow_id")
                .map(String::as_str),
            super::hala_scheduler_json_string_field_owned(
                hala_scheduler_extract_named_object(&runtime_json, "scheduler_acceptance_evidence")
                    .expect("scheduler acceptance evidence projection"),
                "workflow_id",
            )
            .as_deref()
        );
        match hala_scheduler_gpu_job_ticket_json(workflow_name).expect("gpu job ticket helper") {
            Some(gpu_job_ticket_json) => assert_eq!(
                native_runtime
                    .get("gpu_job_ticket.object_type")
                    .map(String::as_str),
                super::hala_scheduler_json_string_field_owned(&gpu_job_ticket_json, "object_type",)
                    .as_deref()
            ),
            None => assert_eq!(
                native_runtime
                    .get("gpu_job_ticket.present")
                    .map(String::as_str),
                Some("false")
            ),
        }
    }

    #[test]
    fn native_workflow_bundle_surface_matches_frozen_exports() {
        let rust_names = hala_scheduler_workflow_bundle_names();
        let native_names = native_workflow_bundle_names();
        let native_bundle = native_workflow_bundle_text("desktop_research_batch");

        assert_eq!(
            unsafe { hala_sched_workflow_bundle_count() },
            rust_names.len()
        );
        assert_eq!(native_names, rust_names);
        assert_eq!(
            native_workflow_bundle_name_find("desktop_research_batch").as_deref(),
            Some("desktop_research_batch")
        );
        assert_eq!(native_workflow_bundle_name_find("missing_workflow"), None);
        assert!(native_bundle.contains(
            "task_graph_definition_spec.  \"object_type\": \"hala.task_graph_definition_spec\","
        ));
        assert!(native_bundle.contains("device_capability_catalog_template.  \"object_type\": \"hala.device_capability_catalog\","));
        assert!(native_bundle.contains("device_topology_snapshot_template.  \"object_type\": \"hala.device_topology_snapshot\","));
        assert!(native_bundle
            .contains("gpu_job_ticket_template.  \"object_type\": \"hala.gpu_job_ticket\","));
        assert!(native_bundle.contains(
            "operator_promotion_list.  \"object_type\": \"hala.operator_promotion_list\","
        ));
        assert!(native_bundle
            .contains("acceptance_gates.  \"object_type\": \"hala.scheduler_acceptance_gates\","));
        assert!(native_bundle.contains(
            "foundation_manifest.  \"object_type\": \"hala.scheduler_foundation_freeze_manifest\","
        ));
        assert!(native_bundle.contains("foundation_integrity_report.passes=1"));
        assert!(native_bundle.contains("first_usable_readiness_report.status=ready"));
    }

    #[test]
    fn archive_workspace_writes_readiness_reports() {
        let unique = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .expect("unix epoch")
            .as_nanos();
        let root = std::env::temp_dir().join(format!("hala_scheduler_workspace_{unique}"));
        let written = hala_scheduler_archive_workspace(&root).expect("scheduler archive workspace");
        let integrity_report_path = root.join("foundation_integrity_report.json");
        let first_usable_report_path = root.join("first_usable_readiness_report.json");

        assert!(written.contains_key("foundation_integrity_report"));
        assert!(written.contains_key("first_usable_readiness_report"));
        assert!(integrity_report_path.exists());
        assert!(first_usable_report_path.exists());

        let _ = std::fs::remove_dir_all(&root);
    }
}
