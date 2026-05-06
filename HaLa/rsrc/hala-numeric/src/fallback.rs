//! Fallback policy and precision-degradation helpers.

use std::time::Instant;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum FallbackPolicy {
    NeverFallback,
    FallbackOnError,
    FallbackOnTimeout,
    AlwaysFallback,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum FallbackStatus {
    Ok,
    Degraded,
    AllFailed,
}

#[derive(Debug, Clone)]
pub struct ImplDesc {
    pub name: &'static str,
    pub priority: i32,
    pub expected_cost: f64,
    pub precision_bits: f64,
}

#[derive(Debug, Clone)]
pub struct FallbackChain {
    pub impls: Vec<ImplDesc>,
    pub policy: FallbackPolicy,
    pub timeout_ms: f64,
    pub error_thresh: f64,
}

#[derive(Debug, Clone)]
pub struct FallbackResult {
    pub status: FallbackStatus,
    pub impl_used_index: usize,
    pub impl_used_name: &'static str,
    pub n_attempts: usize,
    pub value: f64,
    pub error_estimate: f64,
    pub elapsed_ms: f64,
    pub perf_ratio: f64,
    pub degraded: bool,
}

/// Records one fallback transition.
#[derive(Debug, Clone)]
pub struct FallbackDecision {
    pub reason: &'static str,
    pub from_impl: usize,
    pub to_impl: usize,
    pub trigger_value: f64,
}

impl FallbackChain {
    /// Builds the default chain: double -> float -> rough estimate.
    pub fn default_chain(policy: FallbackPolicy) -> Self {
        Self {
            impls: vec![
                ImplDesc {
                    name: "double_precision",
                    priority: 0,
                    expected_cost: 1.0,
                    precision_bits: 52.0,
                },
                ImplDesc {
                    name: "float_precision",
                    priority: 1,
                    expected_cost: 0.5,
                    precision_bits: 23.0,
                },
                ImplDesc {
                    name: "rough_estimate",
                    priority: 2,
                    expected_cost: 0.1,
                    precision_bits: 10.0,
                },
            ],
            policy,
            timeout_ms: 0.0,
            error_thresh: 1e-6,
        }
    }

    /// Sorts implementations by priority.
    pub fn sorted(&self) -> Vec<(usize, &ImplDesc)> {
        let mut indexed: Vec<(usize, &ImplDesc)> = self.impls.iter().enumerate().collect();
        indexed.sort_by_key(|(_, desc)| desc.priority);
        indexed
    }
}

fn build_success_result(
    desc: &ImplDesc,
    impl_index: usize,
    sorted_index: usize,
    n_attempts: usize,
    value: f64,
    error_estimate: f64,
    elapsed_ms: f64,
    timed_out: bool,
    error_exceeded: bool,
) -> FallbackResult {
    let degraded = sorted_index > 0 || timed_out || error_exceeded;

    FallbackResult {
        status: if degraded {
            FallbackStatus::Degraded
        } else {
            FallbackStatus::Ok
        },
        impl_used_index: impl_index,
        impl_used_name: desc.name,
        n_attempts,
        value,
        error_estimate,
        elapsed_ms,
        perf_ratio: if sorted_index == 0 {
            1.0
        } else {
            desc.expected_cost
        },
        degraded,
    }
}

fn should_continue_after_success(
    policy: FallbackPolicy,
    timed_out: bool,
    error_exceeded: bool,
    has_next: bool,
) -> bool {
    has_next
        && match policy {
            FallbackPolicy::NeverFallback => false,
            FallbackPolicy::FallbackOnError => error_exceeded,
            FallbackPolicy::FallbackOnTimeout => timed_out,
            FallbackPolicy::AlwaysFallback => true,
        }
}

fn should_continue_after_error(policy: FallbackPolicy, timed_out: bool, has_next: bool) -> bool {
    has_next
        && match policy {
            FallbackPolicy::NeverFallback => false,
            FallbackPolicy::FallbackOnError => true,
            FallbackPolicy::FallbackOnTimeout => timed_out,
            FallbackPolicy::AlwaysFallback => true,
        }
}

fn success_decision_reason(
    policy: FallbackPolicy,
    timed_out: bool,
    error_exceeded: bool,
) -> &'static str {
    match policy {
        FallbackPolicy::FallbackOnError if error_exceeded => "error_threshold",
        FallbackPolicy::FallbackOnTimeout if timed_out => "timeout",
        FallbackPolicy::AlwaysFallback => "always",
        _ => "success",
    }
}

fn error_decision_reason(policy: FallbackPolicy, timed_out: bool) -> &'static str {
    match policy {
        FallbackPolicy::FallbackOnTimeout if timed_out => "timeout",
        FallbackPolicy::AlwaysFallback => "always",
        FallbackPolicy::FallbackOnError => "error",
        _ => "error",
    }
}

/// Runs a scalar function with fallback behavior.
///
/// Each function in `fns` corresponds to one entry in `chain.impls` and
/// returns `(value, error_estimate)` on success.
pub fn try_with_fallback<F>(chain: &FallbackChain, fns: &[F], input: f64) -> FallbackResult
where
    F: Fn(f64) -> Result<(f64, f64), &'static str>,
{
    assert_eq!(
        chain.impls.len(),
        fns.len(),
        "impls and fns must have same length"
    );

    let sorted = chain.sorted();
    let started = Instant::now();
    let mut n_attempts = 0usize;
    let mut last_success: Option<FallbackResult> = None;
    let mut _decisions: Vec<FallbackDecision> = Vec::new();

    for (sorted_index, (impl_index, desc)) in sorted.iter().enumerate() {
        n_attempts += 1;

        let attempt_started = Instant::now();
        let result = fns[*impl_index](input);
        let attempt_elapsed_ms = attempt_started.elapsed().as_secs_f64() * 1000.0;
        let total_elapsed_ms = started.elapsed().as_secs_f64() * 1000.0;
        let timed_out = chain.timeout_ms > 0.0 && attempt_elapsed_ms > chain.timeout_ms;
        let has_next = sorted_index + 1 < sorted.len();

        match result {
            Ok((value, error_estimate)) => {
                let error_exceeded = error_estimate > chain.error_thresh;
                let current = build_success_result(
                    desc,
                    *impl_index,
                    sorted_index,
                    n_attempts,
                    value,
                    error_estimate,
                    total_elapsed_ms,
                    timed_out,
                    error_exceeded,
                );

                if should_continue_after_success(chain.policy, timed_out, error_exceeded, has_next)
                {
                    last_success = Some(current);
                    _decisions.push(FallbackDecision {
                        reason: success_decision_reason(chain.policy, timed_out, error_exceeded),
                        from_impl: *impl_index,
                        to_impl: sorted[sorted_index + 1].0,
                        trigger_value: if timed_out {
                            attempt_elapsed_ms
                        } else if error_exceeded {
                            error_estimate
                        } else {
                            0.0
                        },
                    });
                    continue;
                }

                return current;
            }
            Err(_reason) => {
                if should_continue_after_error(chain.policy, timed_out, has_next) {
                    _decisions.push(FallbackDecision {
                        reason: error_decision_reason(chain.policy, timed_out),
                        from_impl: *impl_index,
                        to_impl: sorted[sorted_index + 1].0,
                        trigger_value: if timed_out { attempt_elapsed_ms } else { 0.0 },
                    });
                    continue;
                }

                break;
            }
        }
    }

    if let Some(mut result) = last_success {
        result.n_attempts = n_attempts;
        result.elapsed_ms = started.elapsed().as_secs_f64() * 1000.0;
        return result;
    }

    FallbackResult {
        status: FallbackStatus::AllFailed,
        impl_used_index: 0,
        impl_used_name: "none",
        n_attempts,
        value: f64::NAN,
        error_estimate: f64::INFINITY,
        elapsed_ms: started.elapsed().as_secs_f64() * 1000.0,
        perf_ratio: f64::INFINITY,
        degraded: true,
    }
}

/// Builds a compact difference report.
pub fn diff_report(result: &FallbackResult) -> String {
    format!(
        "FallbackReport {{ status={:?}, impl={}, attempts={}, value={:.6e}, err={:.2e}, elapsed={:.2}ms, perf_ratio={:.2}x, degraded={} }}",
        result.status,
        result.impl_used_name,
        result.n_attempts,
        result.value,
        result.error_estimate,
        result.elapsed_ms,
        result.perf_ratio,
        result.degraded,
    )
}

/// User-facing hint strings.
pub fn user_hint(status: FallbackStatus) -> &'static str {
    match status {
        FallbackStatus::Ok => "计算成功，使用首选精度实现。",
        FallbackStatus::Degraded => "警告：已降级至低精度实现，结果精度可能不足，请检查误差估计。",
        FallbackStatus::AllFailed => "错误：所有实现均失败，请检查输入参数或扩大容差。",
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::thread::sleep;
    use std::time::Duration;

    type TestFn = Box<dyn Fn(f64) -> Result<(f64, f64), &'static str>>;

    fn boxed_ok(value: f64, error_estimate: f64) -> TestFn {
        Box::new(move |_x| Ok((value, error_estimate)))
    }

    fn boxed_err(message: &'static str) -> TestFn {
        Box::new(move |_x| Err(message))
    }

    fn boxed_sleep_ok(sleep_ms: u64, value: f64, error_estimate: f64) -> TestFn {
        Box::new(move |_x| {
            sleep(Duration::from_millis(sleep_ms));
            Ok((value, error_estimate))
        })
    }

    #[test]
    fn test_no_fallback_needed() {
        let chain = FallbackChain::default_chain(FallbackPolicy::FallbackOnError);
        let fns: Vec<TestFn> = vec![
            boxed_ok(1.0_f64.sin(), 1e-12),
            boxed_ok(0.0, 1e-12),
            boxed_ok(0.0, 1e-12),
        ];

        let result = try_with_fallback(&chain, &fns, 1.0);

        assert_eq!(result.status, FallbackStatus::Ok);
        assert!(!result.degraded);
        assert_eq!(result.impl_used_name, "double_precision");
        assert_eq!(result.n_attempts, 1);
        assert!((result.value - 1.0_f64.sin()).abs() < 1e-10);
    }

    #[test]
    fn test_fallback_on_error_uses_next_impl() {
        let chain = FallbackChain::default_chain(FallbackPolicy::FallbackOnError);
        let fns: Vec<TestFn> = vec![
            boxed_err("simulated failure"),
            boxed_ok(0.5, 1e-12),
            boxed_ok(0.25, 1e-12),
        ];

        let result = try_with_fallback(&chain, &fns, 1.0);

        assert_eq!(result.status, FallbackStatus::Degraded);
        assert!(result.degraded);
        assert_eq!(result.impl_used_name, "float_precision");
        assert_eq!(result.n_attempts, 2);
        assert_eq!(result.value, 0.5);
    }

    #[test]
    fn test_fallback_on_error_uses_error_threshold() {
        let mut chain = FallbackChain::default_chain(FallbackPolicy::FallbackOnError);
        chain.error_thresh = 1e-6;
        let fns: Vec<TestFn> = vec![
            boxed_ok(1.0, 1e-3),
            boxed_ok(2.0, 1e-9),
            boxed_ok(3.0, 1e-9),
        ];

        let result = try_with_fallback(&chain, &fns, 1.0);

        assert_eq!(result.status, FallbackStatus::Degraded);
        assert_eq!(result.impl_used_name, "float_precision");
        assert_eq!(result.n_attempts, 2);
        assert_eq!(result.value, 2.0);
        assert!(result.error_estimate <= chain.error_thresh);
    }

    #[test]
    fn test_fallback_on_timeout_uses_next_impl() {
        let mut chain = FallbackChain::default_chain(FallbackPolicy::FallbackOnTimeout);
        chain.timeout_ms = 1.0;
        let fns: Vec<TestFn> = vec![
            boxed_sleep_ok(20, 1.0, 1e-12),
            boxed_ok(2.0, 1e-12),
            boxed_ok(3.0, 1e-12),
        ];

        let result = try_with_fallback(&chain, &fns, 1.0);

        assert_eq!(result.status, FallbackStatus::Degraded);
        assert_eq!(result.impl_used_name, "float_precision");
        assert_eq!(result.n_attempts, 2);
        assert_eq!(result.value, 2.0);
    }

    #[test]
    fn test_fallback_on_timeout_does_not_fallback_on_error() {
        let mut chain = FallbackChain::default_chain(FallbackPolicy::FallbackOnTimeout);
        chain.timeout_ms = 50.0;
        let fns: Vec<TestFn> = vec![
            boxed_err("simulated failure"),
            boxed_ok(2.0, 1e-12),
            boxed_ok(3.0, 1e-12),
        ];

        let result = try_with_fallback(&chain, &fns, 1.0);

        assert_eq!(result.status, FallbackStatus::AllFailed);
        assert_eq!(result.n_attempts, 1);
        assert!(result.value.is_nan());
    }

    #[test]
    fn test_fallback_on_error_does_not_fallback_on_timeout_alone() {
        let mut chain = FallbackChain::default_chain(FallbackPolicy::FallbackOnError);
        chain.timeout_ms = 1.0;
        let fns: Vec<TestFn> = vec![
            boxed_sleep_ok(20, 1.0, 1e-12),
            boxed_ok(2.0, 1e-12),
            boxed_ok(3.0, 1e-12),
        ];

        let result = try_with_fallback(&chain, &fns, 1.0);

        assert_eq!(result.status, FallbackStatus::Degraded);
        assert_eq!(result.impl_used_name, "double_precision");
        assert_eq!(result.n_attempts, 1);
        assert_eq!(result.value, 1.0);
    }

    #[test]
    fn test_always_fallback_prefers_last_successful_impl() {
        let chain = FallbackChain::default_chain(FallbackPolicy::AlwaysFallback);
        let fns: Vec<TestFn> = vec![
            boxed_ok(1.0, 1e-12),
            boxed_ok(2.0, 1e-12),
            boxed_ok(3.0, 1e-12),
        ];

        let result = try_with_fallback(&chain, &fns, 1.0);

        assert_eq!(result.status, FallbackStatus::Degraded);
        assert_eq!(result.impl_used_name, "rough_estimate");
        assert_eq!(result.n_attempts, 3);
        assert_eq!(result.value, 3.0);
    }

    #[test]
    fn test_always_fallback_returns_last_success_when_final_impl_fails() {
        let chain = FallbackChain::default_chain(FallbackPolicy::AlwaysFallback);
        let fns: Vec<TestFn> = vec![
            boxed_ok(1.0, 1e-12),
            boxed_ok(2.0, 1e-12),
            boxed_err("final failure"),
        ];

        let result = try_with_fallback(&chain, &fns, 1.0);

        assert_eq!(result.status, FallbackStatus::Degraded);
        assert_eq!(result.impl_used_name, "float_precision");
        assert_eq!(result.n_attempts, 3);
        assert_eq!(result.value, 2.0);
    }

    #[test]
    fn test_all_failed() {
        let chain = FallbackChain::default_chain(FallbackPolicy::FallbackOnError);
        let fns: Vec<TestFn> = vec![
            boxed_err("fail 1"),
            boxed_err("fail 2"),
            boxed_err("fail 3"),
        ];

        let result = try_with_fallback(&chain, &fns, 1.0);

        assert_eq!(result.status, FallbackStatus::AllFailed);
        assert!(result.value.is_nan());
    }

    #[test]
    fn test_never_fallback() {
        let chain = FallbackChain::default_chain(FallbackPolicy::NeverFallback);
        let fns: Vec<TestFn> = vec![
            boxed_err("fail"),
            boxed_ok(2.0, 1e-12),
            boxed_ok(3.0, 1e-12),
        ];

        let result = try_with_fallback(&chain, &fns, 1.0);

        assert_eq!(result.status, FallbackStatus::AllFailed);
        assert_eq!(result.n_attempts, 1);
    }

    #[test]
    fn test_diff_report() {
        let chain = FallbackChain::default_chain(FallbackPolicy::FallbackOnError);
        let fns: Vec<TestFn> = vec![
            boxed_ok(0.5, 1e-12),
            boxed_ok(0.25, 1e-12),
            boxed_ok(0.125, 1e-12),
        ];

        let result = try_with_fallback(&chain, &fns, 0.5);
        let report = diff_report(&result);

        assert!(report.contains("FallbackReport"));
        assert!(report.contains("double_precision"));
    }

    #[test]
    fn test_user_hints() {
        assert!(user_hint(FallbackStatus::Ok).contains("成功"));
        assert!(user_hint(FallbackStatus::Degraded).contains("降级"));
        assert!(user_hint(FallbackStatus::AllFailed).contains("失败"));
    }
}
