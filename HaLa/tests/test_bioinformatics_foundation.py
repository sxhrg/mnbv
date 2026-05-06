from pathlib import Path

import hala


def test_top_level_bioinformatics_surface_is_exported():
    assert "bioinformatics" in hala.__all__

    bio = hala.bioinformatics

    assert callable(bio.bio_sequence_foundation_packet)
    assert callable(bio.bio_sequence_evaluate_acceptance)
    assert callable(bio.bio_sequence_foundation_workspace_entry)


def test_bio_sequence_foundation_packet_and_workspace_are_consistent():
    bio = hala.bioinformatics

    packet = bio.bio_sequence_foundation_packet()
    evaluation = bio.bio_sequence_evaluate_acceptance()
    workspace = bio.bio_sequence_foundation_workspace_entry()
    manifest = bio.bio_sequence_foundation_manifest()
    template_assets = bio.bio_sequence_template_assets()

    assert packet.packet == "P25-BIO-SEQUENCE-FOUNDATION-001"
    assert packet.stage == "foundation_freeze"
    assert packet.version_semantics == "bio.sequence.foundation.v1"
    assert len(packet.acceptance_samples) == 4
    assert len(workspace.public_samples) == 3

    assert evaluation.passed is True
    assert evaluation.metrics["public_case_pass_ratio"] == 1.0
    assert evaluation.metrics["formal_asset_metadata_completion"] == 1.0
    assert evaluation.metrics["version_trace_completion"] == 1.0
    assert evaluation.metrics["max_bridge_scope_violations"] == 0.0
    assert evaluation.metrics["medical_image_handoff_ready_ratio"] == 1.0
    assert evaluation.failing_gate_ids == ()

    assert all(Path(template.asset_path.split("#", 1)[0]).is_file() for template in template_assets)
    assert all(
        Path(formal_object.asset_path.split("#", 1)[0]).is_file()
        for formal_object in packet.formal_objects
    )

    assert workspace.entry_id == "workspace_entry.bio_sequence_foundation"
    manifest_asset = workspace.asset_inventory["bio_sequence_foundation_freeze_manifest"]
    assert manifest_asset["exists"] == "true"
    assert len(manifest_asset["digest"]) == 64
    assert Path(manifest_asset["path"]).is_file()

    assert manifest["foundation_packet"]["packet"] == packet.packet
    assert manifest["workspace_entry"]["entry_id"] == workspace.entry_id
