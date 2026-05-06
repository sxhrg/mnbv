# HaLa Runtime Execution Contract

`hala_runtime::exec` defines the minimal scheduler-facing Phase 1 execution boundary.

## Canonical Types

- `CancellationToken`
- `TaskOutcome<T>`
- `execute_task(...)`

## Cancellation Contract

Cancellation is cooperative and non-exceptional.

`CancellationToken` provides:
- `cancel()` to request stop
- `is_cancelled()` to poll state
- `check_cancelled()` to convert the state into `RuntimeResult<()>`
- `check()` as a shorthand alias used by current tests and downstream call sites

When cancellation is observed, the canonical error code is `ErrorCode::Cancelled`.

## TaskOutcome Contract

`TaskOutcome<T>` distinguishes:
- `Success(T)`
- `Error(RuntimeError)`
- `Cancelled`
- `Fault(RuntimeError)`

This keeps cancellation and execution-boundary faults separate from ordinary failures.

## Execution Boundary Normalization

`execute_task(token, operation)` enforces three rules:
- pre-start cancellation returns `TaskOutcome::Cancelled`
- `ErrorCode::Cancelled` returned by the operation becomes `TaskOutcome::Cancelled`
- panics crossing the boundary are normalized through `normalize_panic(...)` into `TaskOutcome::Fault` carrying `ErrorCode::RuntimeFault`

This packet does not implement a scheduler; it defines the reusable boundary contract that a scheduler must honor.
