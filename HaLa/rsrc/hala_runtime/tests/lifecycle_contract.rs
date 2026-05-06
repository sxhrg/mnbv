use hala_runtime::{ErrorCode, LifecycleMachine, LifecycleState};

#[test]
fn valid_transitions_advance_revision() {
    let mut machine = LifecycleMachine::new();
    machine.transition(LifecycleState::Initializing).unwrap();
    machine.transition(LifecycleState::Ready).unwrap();
    machine.transition(LifecycleState::Suspended).unwrap();
    machine.transition(LifecycleState::Ready).unwrap();

    assert_eq!(machine.state(), LifecycleState::Ready);
    assert_eq!(machine.revision(), 4);
}

#[test]
fn invalid_transitions_are_rejected() {
    let mut machine = LifecycleMachine::new();
    let error = machine.transition(LifecycleState::Ready).unwrap_err();

    assert_eq!(error.code(), ErrorCode::InvalidState);
}

#[test]
fn failure_records_error_code_and_allows_restart() {
    let mut machine = LifecycleMachine::new();
    machine.transition(LifecycleState::Initializing).unwrap();
    machine.fail(ErrorCode::Internal).unwrap();
    assert_eq!(machine.state(), LifecycleState::Failed);
    assert_eq!(machine.last_failure(), Some(ErrorCode::Internal));

    machine.transition(LifecycleState::Initializing).unwrap();
    machine.transition(LifecycleState::Ready).unwrap();
    assert_eq!(machine.state(), LifecycleState::Ready);
    assert_eq!(machine.last_failure(), None);
}
