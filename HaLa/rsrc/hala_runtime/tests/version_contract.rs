use hala_runtime::{CompatibilityLevel, CompatibilityWindow, MigrationTag, SemanticVersion};

#[test]
fn semantic_versions_parse_and_render_stably() {
    let version: SemanticVersion = "1.2.3".parse().unwrap();

    assert_eq!(version.major(), 1);
    assert_eq!(version.minor(), 2);
    assert_eq!(version.patch(), 3);
    assert_eq!(version.to_string(), "1.2.3");
}

#[test]
fn compatibility_windows_classify_peers_and_gate_readers() {
    let current = SemanticVersion::new(1, 4, 0);
    let window = CompatibilityWindow::new(
        current,
        SemanticVersion::new(1, 2, 0),
        SemanticVersion::new(1, 3, 0),
    )
    .unwrap();

    assert_eq!(window.classify_peer(current), CompatibilityLevel::Exact);
    assert_eq!(
        window.classify_peer(SemanticVersion::new(1, 5, 0)),
        CompatibilityLevel::ForwardCompatible
    );
    assert_eq!(
        window.classify_peer(SemanticVersion::new(1, 3, 0)),
        CompatibilityLevel::BackwardCompatible
    );
    assert_eq!(
        window.classify_peer(SemanticVersion::new(2, 0, 0)),
        CompatibilityLevel::Breaking
    );
    assert!(window.allows_reader(SemanticVersion::new(1, 2, 1)));
    assert!(!window.allows_reader(SemanticVersion::new(1, 1, 9)));
    assert!(window.allows_writer(SemanticVersion::new(1, 3, 0)));
    assert!(!window.allows_writer(SemanticVersion::new(1, 5, 0)));
}

#[test]
fn migration_tags_require_real_version_spans() {
    let tag = MigrationTag::new(
        "scheduler.task-priority.v2",
        SemanticVersion::new(1, 3, 0),
        SemanticVersion::new(1, 4, 0),
        false,
    )
    .unwrap();

    assert_eq!(tag.name(), "scheduler.task-priority.v2");
    assert_eq!(tag.from(), SemanticVersion::new(1, 3, 0));
    assert_eq!(tag.to(), SemanticVersion::new(1, 4, 0));
    assert!(!tag.is_breaking());
    assert!(
        MigrationTag::new(
            "",
            SemanticVersion::new(1, 0, 0),
            SemanticVersion::new(1, 1, 0),
            false,
        )
        .is_err()
    );
}
