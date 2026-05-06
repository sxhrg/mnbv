import json
from pathlib import Path

import hala


ROOT = Path(__file__).resolve().parents[1]


def test_visualization_2d_foundation_packet_tracks_frozen_contract_surface():
    packet = hala.visualization.hala_visualization_2d_foundation_packet()
    manifest_asset = json.loads(
        (
            ROOT / "src/hala/visualization/assets/visualization_2d_foundation_freeze_manifest.json"
        ).read_text(encoding="utf-8")
    )

    assert packet.packet == "P1-VIS2D-FOUNDATION-001"
    assert packet.version_tag == "hala.visualization.2d.foundation.v1"
    assert packet.version_tag == manifest_asset["version_tag"]
    assert len(packet.formal_objects) == 4
    assert len(packet.acceptance_samples) == 3
    assert packet.surface_packet.surface == "visualization"
    assert tuple(manifest_asset["public_capabilities"]) == packet.public_capabilities
