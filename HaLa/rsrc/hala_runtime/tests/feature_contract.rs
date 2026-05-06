use hala_runtime::{FeatureDecisionSource, FeatureGate, FeatureRegistry, FeatureStage};

#[test]
fn experimental_features_require_opt_in_by_default() {
    let mut registry = FeatureRegistry::new();
    registry
        .register(
            FeatureGate::new(
                "runtime.experimental_snapshot",
                FeatureStage::Experimental,
                "runtime",
                "cross-module snapshot exports",
            )
            .unwrap(),
        )
        .unwrap();

    let decision = registry.evaluate("runtime.experimental_snapshot").unwrap();
    assert!(!decision.is_enabled());
    assert_eq!(decision.source(), FeatureDecisionSource::Default);
    assert_eq!(decision.reason(), Some("explicit opt-in required"));
}

#[test]
fn stable_features_default_to_enabled() {
    let mut registry = FeatureRegistry::new();
    registry
        .register(
            FeatureGate::new(
                "runtime.core_identity",
                FeatureStage::Stable,
                "runtime",
                "stable object identity support",
            )
            .unwrap(),
        )
        .unwrap();

    assert!(registry.is_enabled("runtime.core_identity").unwrap());
}

#[test]
fn overrides_take_precedence_over_defaults() {
    let mut registry = FeatureRegistry::new();
    registry
        .register(
            FeatureGate::new(
                "runtime.preview_migrations",
                FeatureStage::Preview,
                "runtime",
                "migration preview hooks",
            )
            .unwrap(),
        )
        .unwrap();

    registry.set_override("runtime.preview_migrations", true).unwrap();
    let decision = registry.evaluate("runtime.preview_migrations").unwrap();
    assert!(decision.is_enabled());
    assert_eq!(decision.source(), FeatureDecisionSource::Override);
}
