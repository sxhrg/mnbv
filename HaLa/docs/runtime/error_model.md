# HaLa Runtime Error Model

`hala_runtime::error` defines the shared Phase 1 error surface.

## Canonical Types

- `RuntimeResult<T> = Result<T, RuntimeError>`
- `ErrorCode`
- `ErrorCategory`
- `RuntimeError`
- `normalize_panic(...)`

## Stable Error Codes

| Code | Numeric | Category | Meaning |
|---|---:|---|---|
| `InvalidArgument` | 1000 | `InvalidInput` | Invalid caller-provided argument or derived layout |
| `InvalidState` | 1001 | `InvalidInput` | Runtime state or ownership precondition violation |
| `UnsupportedOperation` | 1002 | `InvalidInput` | Requested operation is intentionally outside the current contract surface |
| `OutOfMemory` | 2000 | `Resource` | Allocation or reallocation failed explicitly |
| `UnsupportedAlignment` | 2001 | `Resource` | Alignment was zero or not a power of two |
| `Cancelled` | 3000 | `Execution` | Cooperative cancellation was observed |
| `RuntimeFault` | 3001 | `Execution` | Panic/fault crossed the execution boundary |
| `Internal` | 9000 | `Internal` | Internal invariant failure |

## RuntimeError Contract

`RuntimeError` carries:
- stable `code()` and derived `category()`
- human-readable `message()`
- ordered string context map from `context()`
- optional source chain via `with_cause(...)`

Formatting includes the symbolic code, numeric code, message, and any attached context entries.

## Panic/Fault Normalization

`normalize_panic` converts Rust panic payloads into `RuntimeError` with:
- `ErrorCode::RuntimeFault`
- execution-boundary context entry `boundary=execution`
- message text preserving string panic payloads when available

Downstream crates should not expose competing top-level result or error types once they adopt this crate.
