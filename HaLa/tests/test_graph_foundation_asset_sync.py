import hala.graph as graph


EXPECTED_EXTERNAL_BRIDGE_POLICY_KEYS = {
    "temporary_bridges_must_declare_scope",
    "replacement_plan_required",
    "core_storage_and_path_chain_stays_in_house",
}


def test_graph_foundation_packet_is_public_and_quantified_asset_sync() -> None:
    records = graph.hala_graph_builtin_workspace_records()
    external_bridge_policy_records = [
        record
        for record in records
        if record.get("artifact_kind") == "graph_external_bridge_policy"
    ]
    selfcheck = graph.hala_graph_run_builtin_selfcheck()
    packet = graph.hala_graph_foundation_packet()

    assert len(records) == 72
    assert len(external_bridge_policy_records) == 1
    assert set(external_bridge_policy_records[0].get("payload", {}).keys()) == (
        EXPECTED_EXTERNAL_BRIDGE_POLICY_KEYS
    )
    assert selfcheck["external_bridge_policy_record_ready"] is True
    assert type(packet.external_bridge_policy) is dict
