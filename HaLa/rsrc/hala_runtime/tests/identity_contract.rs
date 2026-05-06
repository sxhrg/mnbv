use hala_runtime::{ObjectId, ObjectNamespace, StableRef};

#[test]
fn generated_ids_encode_namespace_and_roundtrip() {
    let object_id = ObjectId::new(ObjectNamespace::Task);

    assert_eq!(object_id.namespace(), ObjectNamespace::Task);
    assert_eq!(ObjectId::parse(&object_id.to_string()).unwrap(), object_id);
}

#[test]
fn stable_refs_roundtrip_with_generation_and_fragment() {
    let stable_ref = ObjectId::new(ObjectNamespace::Asset)
        .stable_ref()
        .with_generation(7)
        .with_fragment("render.outputs[0]")
        .unwrap();

    let parsed: StableRef = stable_ref.to_string().parse().unwrap();
    assert_eq!(parsed.namespace(), ObjectNamespace::Asset);
    assert_eq!(parsed.generation(), 7);
    assert_eq!(parsed.fragment(), Some("render.outputs[0]"));
}

#[test]
fn invalid_identity_strings_are_rejected() {
    assert!(ObjectId::parse("abc").is_err());
    assert!("hala:asset:deadbeef@x".parse::<StableRef>().is_err());
}
