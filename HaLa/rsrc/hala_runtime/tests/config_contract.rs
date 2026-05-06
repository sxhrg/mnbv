use hala_runtime::{ConfigLayer, ConfigLayerKind, ConfigValue, LayeredConfig};

#[test]
fn layer_precedence_is_deterministic() {
    let mut defaults = ConfigLayer::new("defaults", ConfigLayerKind::Default).unwrap();
    defaults.insert("runtime.scheduler.threads", 4_i64).unwrap();
    defaults.insert("runtime.snapshot.enabled", false).unwrap();

    let mut project = ConfigLayer::new("project", ConfigLayerKind::Project).unwrap();
    project.insert("runtime.scheduler.threads", 8_i64).unwrap();

    let mut overrides = ConfigLayer::new("override", ConfigLayerKind::Override).unwrap();
    overrides.insert("runtime.snapshot.enabled", true).unwrap();

    let mut config = LayeredConfig::new();
    config.push_layer(defaults).unwrap();
    config.push_layer(project).unwrap();
    config.push_layer(overrides).unwrap();

    assert_eq!(config.get_integer("runtime.scheduler.threads").unwrap(), Some(8));
    assert_eq!(config.get_bool("runtime.snapshot.enabled").unwrap(), Some(true));
}

#[test]
fn merged_view_reflects_highest_precedence_values() {
    let mut defaults = ConfigLayer::new("defaults", ConfigLayerKind::Default).unwrap();
    defaults.insert("runtime.logs.level", "info").unwrap();

    let mut session = ConfigLayer::new("session", ConfigLayerKind::Session).unwrap();
    session.insert("runtime.logs.level", "debug").unwrap();

    let mut config = LayeredConfig::new();
    config.push_layer(defaults).unwrap();
    config.push_layer(session).unwrap();

    let merged = config.merged_view();
    assert_eq!(
        merged.get("runtime.logs.level"),
        Some(&ConfigValue::Text("debug".to_string()))
    );
}

#[test]
fn invalid_keys_are_rejected() {
    let mut layer = ConfigLayer::new("defaults", ConfigLayerKind::Default).unwrap();
    assert!(layer.insert("", true).is_err());
    assert!(layer.insert("runtime..threads", 2_i64).is_err());
}
