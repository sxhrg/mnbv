from __future__ import annotations

import json
import tempfile
import unittest
from pathlib import Path

from hala.bioinformatics import (
    BioSequenceObjectKind,
    BioSequencePublicAcceptanceEvaluation,
    BioSequencePublicFoundationManifest,
    BioSequencePublicFoundationPacket,
    BioSequencePublicFormalOutputSample,
    BioSequencePublicWorkspaceEntry,
    bio_sequence_acceptance_sample_id_find,
    bio_sequence_acceptance_sample_ids,
    bio_sequence_public_acceptance_evaluation_contract,
    bio_sequence_public_delivery_coverage,
    bio_sequence_public_foundation_manifest_contract,
    bio_sequence_public_foundation_manifest,
    bio_sequence_public_foundation_packet_contract,
    bio_sequence_public_foundation_packet,
    bio_sequence_public_formal_output_find,
    bio_sequence_public_formal_output_inventory,
    bio_sequence_public_formal_output_sample_find,
    bio_sequence_public_formal_output_sample_id_find,
    bio_sequence_public_formal_output_sample_ids,
    bio_sequence_public_formal_output_samples,
    bio_sequence_public_freeze_readiness_report,
    bio_sequence_public_sample_id_find,
    bio_sequence_public_sample_ids,
    bio_sequence_public_workspace_asset_path,
    bio_sequence_public_workspace_entry_contract,
    bio_sequence_public_workspace_entry_id,
    bio_sequence_public_workspace_entry_acceptance_sample_id_count,
    bio_sequence_public_workspace_entry_acceptance_sample_id_find,
    bio_sequence_public_workspace_entry_acceptance_sample_id_get,
    bio_sequence_public_workspace_entry_acceptance_sample_ids,
    bio_sequence_public_workspace_entry_formal_output_count,
    bio_sequence_public_workspace_entry_formal_output_find,
    bio_sequence_public_workspace_entry_formal_output_get,
    bio_sequence_public_workspace_entry_formal_output_inventory,
    bio_sequence_public_workspace_entry_integration_target_count,
    bio_sequence_public_workspace_entry_integration_target_find,
    bio_sequence_public_workspace_entry_integration_target_get,
    bio_sequence_public_workspace_entry_integration_targets,
    bio_sequence_public_workspace_entry_public_sample_id_count,
    bio_sequence_public_workspace_entry_public_sample_id_find,
    bio_sequence_public_workspace_entry_public_sample_id_get,
    bio_sequence_public_workspace_entry_public_sample_ids,
    bio_sequence_public_workspace_integration_target_find,
    bio_sequence_public_workspace_integration_targets,
    bio_sequence_public_workspace_packet_id,
)
from hala.bioinformatics.foundation import (
    bio_sequence_archive_public_workspace,
    bio_sequence_public_acceptance_evaluation,
    bio_sequence_public_workspace_entry,
)


class BioSequencePublicWorkspaceArchiveTests(unittest.TestCase):
    def test_public_formal_output_find_supports_precise_workspace_lookup(self) -> None:
        report = bio_sequence_public_formal_output_find("transcriptome_qc_report_public")
        index_repository = bio_sequence_public_formal_output_find(
            "genome_reads_fastq_public",
            BioSequenceObjectKind.SEQUENCE_INDEX_REPOSITORY,
        )
        protein_metadata_directory = bio_sequence_public_formal_output_find(
            "protein_metadata_directory_public",
            BioSequenceObjectKind.SAMPLE_METADATA_DIRECTORY,
        )
        expected_protein_workspace_path = (
            "project://bio_sequence_foundation/proteome_reference_analysis/"
            "protein_reference_fasta_public"
        )
        expected_report_workspace_path = (
            "project://bio_sequence_foundation/transcriptome_single_cell_analysis/"
            "transcriptome_reads_fastq_public"
        )
        expected_index_workspace_path = (
            "project://bio_sequence_foundation/genome_variant_analysis/"
            "genome_reads_fastq_public"
        )

        self.assertIsNotNone(report)
        assert report is not None
        self.assertEqual(report.object_kind, BioSequenceObjectKind.QC_REPORT)
        self.assertEqual(report.template_id, "template.qc_report.core")
        self.assertEqual(report.workspace_path, expected_report_workspace_path)

        self.assertIsNotNone(index_repository)
        assert index_repository is not None
        self.assertEqual(
            index_repository.object_kind,
            BioSequenceObjectKind.SEQUENCE_INDEX_REPOSITORY,
        )
        self.assertEqual(
            index_repository.template_id,
            "template.sequence_index_repository.core",
        )
        self.assertEqual(index_repository.workspace_path, expected_index_workspace_path)
        self.assertIsNotNone(protein_metadata_directory)
        assert protein_metadata_directory is not None
        self.assertEqual(
            protein_metadata_directory.workspace_path,
            expected_protein_workspace_path,
        )
        self.assertIsNone(
            bio_sequence_public_formal_output_find(
                "genome_reads_fastq_public",
                "unknown_object_kind",
            )
        )
        self.assertIsNone(
            bio_sequence_public_formal_output_find("missing_public_sample")
        )

    def test_public_formal_output_inventory_accessor_matches_workspace_contract(self) -> None:
        inventory = bio_sequence_public_formal_output_inventory()
        payload = [item.to_dict() for item in inventory]
        workspace_entry = bio_sequence_public_workspace_entry()

        with tempfile.TemporaryDirectory(prefix="hala_bio_public_workspace_") as root:
            archived = bio_sequence_archive_public_workspace(root)
            archived_payload = json.loads(
                Path(archived["workspace_entry"]).read_text(encoding="utf-8")
            )["formal_output_inventory"]

        self.assertEqual(payload, workspace_entry["formal_output_inventory"])
        self.assertEqual(payload, archived_payload)
        self.assertEqual(len(inventory), 16)
        self.assertTrue(
            any(
                item.public_sample_id == "transcriptome_qc_report_public"
                and item.object_kind.value == "qc_report"
                for item in inventory
            )
        )
        self.assertTrue(
            all(
                item.archive_asset_path.replace("\\", "/").endswith(
                    "src/hala/bioinformatics/assets/bio_sequence_formal_asset_archive.json"
                )
                for item in inventory
            )
        )
        self.assertTrue(
            any(
                item.public_sample_id == "protein_metadata_directory_public"
                and item.object_kind is BioSequenceObjectKind.SAMPLE_METADATA_DIRECTORY
                and item.workspace_path
                == "project://bio_sequence_foundation/proteome_reference_analysis/protein_reference_fasta_public"
                for item in inventory
            )
        )
        self.assertTrue(
            any(
                item.public_sample_id == "transcriptome_qc_report_public"
                and item.object_kind is BioSequenceObjectKind.QC_REPORT
                and item.workspace_path
                == "project://bio_sequence_foundation/transcriptome_single_cell_analysis/transcriptome_reads_fastq_public"
                for item in inventory
            )
        )

    def test_public_formal_output_sample_accessors_freeze_public_output_cases(self) -> None:
        sample_ids = bio_sequence_public_formal_output_sample_ids()
        samples = bio_sequence_public_formal_output_samples()
        protein_metadata = bio_sequence_public_formal_output_sample_find(
            "protein_metadata_directory_public"
        )
        transcriptome_report = bio_sequence_public_formal_output_sample_find(
            "transcriptome_qc_report_public"
        )
        sequence_index = bio_sequence_public_formal_output_sample_find(
            "sequence_index_repository_public"
        )
        variant_package = bio_sequence_public_formal_output_sample_find(
            "variant_result_package_public"
        )
        protein_metadata_record = bio_sequence_public_formal_output_find(
            "protein_metadata_directory_public",
            BioSequenceObjectKind.SAMPLE_METADATA_DIRECTORY,
        )
        transcriptome_report_record = bio_sequence_public_formal_output_find(
            "transcriptome_qc_report_public",
            BioSequenceObjectKind.QC_REPORT,
        )
        sequence_index_record = bio_sequence_public_formal_output_find(
            "sequence_index_repository_public",
            BioSequenceObjectKind.SEQUENCE_INDEX_REPOSITORY,
        )
        variant_package_record = bio_sequence_public_formal_output_find(
            "variant_result_package_public",
            BioSequenceObjectKind.VARIANT_RESULT_PACKAGE,
        )
        expected_protein_workspace_path = (
            "project://bio_sequence_foundation/proteome_reference_analysis/"
            "protein_reference_fasta_public"
        )
        expected_transcriptome_report_workspace_path = (
            "project://bio_sequence_foundation/transcriptome_single_cell_analysis/"
            "transcriptome_reads_fastq_public"
        )
        expected_sequence_index_workspace_path = (
            "project://bio_sequence_foundation/genome_variant_analysis/"
            "sequence_index_repository_public"
        )
        expected_variant_package_workspace_path = (
            "project://bio_sequence_foundation/genome_variant_analysis/"
            "variant_result_package_public"
        )

        self.assertEqual(
            sample_ids,
            (
                "protein_metadata_directory_public",
                "transcriptome_qc_report_public",
                "sequence_index_repository_public",
                "variant_result_package_public",
            ),
        )
        self.assertTrue(
            all(isinstance(sample, BioSequencePublicFormalOutputSample) for sample in samples)
        )
        self.assertEqual(tuple(sample.sample_id for sample in samples), sample_ids)
        self.assertEqual(
            bio_sequence_public_formal_output_sample_id_find(
                "sequence_index_repository_public"
            ),
            "sequence_index_repository_public",
        )
        self.assertIsNone(
            bio_sequence_public_formal_output_sample_id_find("missing_public_output")
        )
        self.assertIsNone(bio_sequence_public_formal_output_sample_id_find(None))
        self.assertIsNotNone(protein_metadata)
        self.assertIsNotNone(transcriptome_report)
        self.assertIsNotNone(sequence_index)
        self.assertIsNotNone(variant_package)
        self.assertIsNotNone(protein_metadata_record)
        self.assertIsNotNone(transcriptome_report_record)
        self.assertIsNotNone(sequence_index_record)
        self.assertIsNotNone(variant_package_record)
        assert protein_metadata is not None
        assert transcriptome_report is not None
        assert sequence_index is not None
        assert variant_package is not None
        assert protein_metadata_record is not None
        assert transcriptome_report_record is not None
        assert sequence_index_record is not None
        assert variant_package_record is not None
        self.assertIsInstance(protein_metadata, BioSequencePublicFormalOutputSample)
        self.assertEqual(
            set(protein_metadata.to_dict()),
            {
                "sample_id",
                "title",
                "format_kind",
                "molecule",
                "workflow_role",
                "expected_object_kind",
                "expected_asset_kind",
                "source_archive_record_id",
                "expected_record_count",
                "expected_total_bases",
                "expected_ambiguous_bases",
                "expected_bridge_required",
                "template_id",
                "workspace_path",
                "workflow_lanes",
            },
        )
        self.assertEqual(
            protein_metadata.expected_object_kind,
            BioSequenceObjectKind.SAMPLE_METADATA_DIRECTORY,
        )
        self.assertEqual(
            protein_metadata.template_id,
            "template.sample_metadata_directory.core",
        )
        self.assertEqual(
            transcriptome_report.expected_object_kind,
            BioSequenceObjectKind.QC_REPORT,
        )
        self.assertEqual(transcriptome_report.template_id, "template.qc_report.core")
        self.assertEqual(
            sequence_index.expected_object_kind,
            BioSequenceObjectKind.SEQUENCE_INDEX_REPOSITORY,
        )
        self.assertEqual(
            protein_metadata.workspace_path,
            expected_protein_workspace_path,
        )
        self.assertEqual(
            transcriptome_report.workspace_path,
            expected_transcriptome_report_workspace_path,
        )
        self.assertEqual(
            sequence_index.workspace_path,
            expected_sequence_index_workspace_path,
        )
        self.assertEqual(
            variant_package.workspace_path,
            expected_variant_package_workspace_path,
        )
        self.assertEqual(
            protein_metadata.workspace_path,
            protein_metadata_record.workspace_path,
        )
        self.assertEqual(
            transcriptome_report.workspace_path,
            transcriptome_report_record.workspace_path,
        )
        self.assertEqual(
            sequence_index.workspace_path,
            sequence_index_record.workspace_path,
        )
        self.assertEqual(
            variant_package.workspace_path,
            variant_package_record.workspace_path,
        )
        self.assertIsNone(bio_sequence_public_formal_output_sample_find(None))
        self.assertIsNone(bio_sequence_public_formal_output_sample_find("missing_public_output"))
        self.assertTrue(
            all(sample_id in bio_sequence_public_sample_ids() for sample_id in sample_ids)
        )

    def test_public_workspace_string_accessors_align_with_public_contract(self) -> None:
        public_sample_ids = bio_sequence_public_sample_ids()
        acceptance_sample_ids = bio_sequence_acceptance_sample_ids()
        integration_targets = bio_sequence_public_workspace_integration_targets()

        self.assertEqual(
            public_sample_ids,
            (
                "genome_reference_fasta_public",
                "genome_reads_fastq_public",
                "transcriptome_reads_fastq_public",
                "protein_reference_fasta_public",
                "protein_metadata_directory_public",
                "transcriptome_qc_report_public",
                "sequence_index_repository_public",
                "variant_result_package_public",
            ),
        )
        self.assertEqual(
            acceptance_sample_ids,
            (
                "genome_reference_fasta_public",
                "genome_reads_fastq_public",
                "transcriptome_reads_fastq_public",
                "protein_reference_fasta_public",
            ),
        )
        self.assertEqual(
            integration_targets,
            (
                "desktop_workspace",
                "scheduler",
                "project_space",
                "visualization",
                "reporting",
                "database",
            ),
        )
        self.assertEqual(
            bio_sequence_public_sample_id_find("genome_reads_fastq_public"),
            "genome_reads_fastq_public",
        )
        self.assertEqual(
            bio_sequence_public_sample_id_find("protein_reference_fasta_public"),
            "protein_reference_fasta_public",
        )
        self.assertEqual(
            bio_sequence_public_sample_id_find("sequence_index_repository_public"),
            "sequence_index_repository_public",
        )
        self.assertEqual(
            bio_sequence_acceptance_sample_id_find("protein_reference_fasta_public"),
            "protein_reference_fasta_public",
        )
        self.assertEqual(
            bio_sequence_public_workspace_integration_target_find("reporting"),
            "reporting",
        )
        self.assertIsNone(bio_sequence_public_sample_id_find(None))
        self.assertIsNone(
            bio_sequence_acceptance_sample_id_find("missing_acceptance_sample")
        )
        self.assertIsNone(bio_sequence_acceptance_sample_id_find(None))
        self.assertIsNone(
            bio_sequence_public_workspace_integration_target_find("unknown_target")
        )
        self.assertIsNone(bio_sequence_public_workspace_integration_target_find(""))
        self.assertEqual(
            bio_sequence_public_workspace_entry()["integration_targets"],
            list(integration_targets),
        )
        self.assertEqual(
            bio_sequence_public_workspace_entry_id(),
            "workspace_entry.bio_sequence_foundation",
        )
        self.assertEqual(
            bio_sequence_public_workspace_packet_id(),
            "P25-BIO-SEQUENCE-FOUNDATION-001",
        )
        self.assertTrue(
            bio_sequence_public_workspace_asset_path()
            .replace("\\", "/")
            .endswith(
                "src/hala/bioinformatics/assets/bio_sequence_foundation_freeze_manifest.json"
            )
        )

    def test_public_workspace_entry_contract_matches_accessor_and_archive(self) -> None:
        contract = bio_sequence_public_workspace_entry_contract()
        payload = bio_sequence_public_workspace_entry()

        with tempfile.TemporaryDirectory(prefix="hala_bio_public_workspace_") as root:
            archived = bio_sequence_archive_public_workspace(root)
            archived_payload = json.loads(
                Path(archived["workspace_entry"]).read_text(encoding="utf-8")
            )

        self.assertIsInstance(contract, BioSequencePublicWorkspaceEntry)
        self.assertEqual(contract.to_dict(), payload)
        self.assertEqual(contract.to_dict(), archived_payload)
        self.assertEqual(contract.entry_id, bio_sequence_public_workspace_entry_id())
        self.assertEqual(contract.packet_id, bio_sequence_public_workspace_packet_id())
        self.assertEqual(contract.asset_path, bio_sequence_public_workspace_asset_path())
        self.assertEqual(contract.public_sample_ids, tuple(payload["public_sample_ids"]))
        self.assertEqual(
            contract.acceptance_sample_ids,
            tuple(payload["acceptance_sample_ids"]),
        )
        self.assertEqual(
            [item.to_dict() for item in contract.formal_output_inventory],
            payload["formal_output_inventory"],
        )
        self.assertEqual(contract.integration_targets, tuple(payload["integration_targets"]))

    def test_public_workspace_entry_indexed_helpers_align_with_embedded_lists(self) -> None:
        contract = bio_sequence_public_workspace_entry_contract()

        self.assertEqual(
            bio_sequence_public_workspace_entry_public_sample_id_count(),
            len(contract.public_sample_ids),
        )
        self.assertEqual(
            bio_sequence_public_workspace_entry_public_sample_id_get(0),
            contract.public_sample_ids[0],
        )
        self.assertEqual(
            bio_sequence_public_workspace_entry_public_sample_id_get(
                len(contract.public_sample_ids) - 1
            ),
            contract.public_sample_ids[-1],
        )
        self.assertIsNone(bio_sequence_public_workspace_entry_public_sample_id_get(-1))
        self.assertIsNone(
            bio_sequence_public_workspace_entry_public_sample_id_get(
                len(contract.public_sample_ids)
            )
        )

        self.assertEqual(
            bio_sequence_public_workspace_entry_acceptance_sample_id_count(),
            len(contract.acceptance_sample_ids),
        )
        self.assertEqual(
            bio_sequence_public_workspace_entry_acceptance_sample_id_get(0),
            contract.acceptance_sample_ids[0],
        )
        self.assertEqual(
            bio_sequence_public_workspace_entry_acceptance_sample_id_get(
                len(contract.acceptance_sample_ids) - 1
            ),
            contract.acceptance_sample_ids[-1],
        )
        self.assertIsNone(
            bio_sequence_public_workspace_entry_acceptance_sample_id_get(-1)
        )
        self.assertIsNone(
            bio_sequence_public_workspace_entry_acceptance_sample_id_get(
                len(contract.acceptance_sample_ids)
            )
        )

        self.assertEqual(
            bio_sequence_public_workspace_entry_formal_output_count(),
            len(contract.formal_output_inventory),
        )
        self.assertEqual(
            bio_sequence_public_workspace_entry_formal_output_get(0),
            contract.formal_output_inventory[0],
        )
        self.assertEqual(
            bio_sequence_public_workspace_entry_formal_output_get(
                len(contract.formal_output_inventory) - 1
            ),
            contract.formal_output_inventory[-1],
        )
        self.assertIsNone(bio_sequence_public_workspace_entry_formal_output_get(-1))
        self.assertIsNone(
            bio_sequence_public_workspace_entry_formal_output_get(
                len(contract.formal_output_inventory)
            )
        )

        self.assertEqual(
            bio_sequence_public_workspace_entry_integration_target_count(),
            len(contract.integration_targets),
        )
        self.assertEqual(
            bio_sequence_public_workspace_entry_integration_target_get(0),
            contract.integration_targets[0],
        )
        self.assertEqual(
            bio_sequence_public_workspace_entry_integration_target_get(
                len(contract.integration_targets) - 1
            ),
            contract.integration_targets[-1],
        )
        self.assertIsNone(
            bio_sequence_public_workspace_entry_integration_target_get(-1)
        )
        self.assertIsNone(
            bio_sequence_public_workspace_entry_integration_target_get(
                len(contract.integration_targets)
            )
        )

    def test_public_workspace_entry_accessor_matches_archived_contract(self) -> None:
        payload = bio_sequence_public_workspace_entry()

        with tempfile.TemporaryDirectory(prefix="hala_bio_public_workspace_") as root:
            archived = bio_sequence_archive_public_workspace(root)
            archived_payload = json.loads(
                Path(archived["workspace_entry"]).read_text(encoding="utf-8")
            )

        self.assertEqual(payload, archived_payload)
        self.assertEqual(
            payload["public_sample_ids"],
            [
                "genome_reference_fasta_public",
                "genome_reads_fastq_public",
                "transcriptome_reads_fastq_public",
                "protein_reference_fasta_public",
                "protein_metadata_directory_public",
                "transcriptome_qc_report_public",
                "sequence_index_repository_public",
                "variant_result_package_public",
            ],
        )
        self.assertEqual(
            payload["acceptance_sample_ids"],
            [
                "genome_reference_fasta_public",
                "genome_reads_fastq_public",
                "transcriptome_reads_fastq_public",
                "protein_reference_fasta_public",
            ],
        )
        self.assertEqual(len(payload["formal_output_inventory"]), 16)
        self.assertTrue(
            payload["asset_path"]
            .replace("\\", "/")
            .endswith(
                "src/hala/bioinformatics/assets/bio_sequence_foundation_freeze_manifest.json"
            )
        )

    def test_public_foundation_packet_accessor_matches_archived_contract(self) -> None:
        contract = bio_sequence_public_foundation_packet_contract()
        payload = bio_sequence_public_foundation_packet()

        with tempfile.TemporaryDirectory(prefix="hala_bio_public_workspace_") as root:
            archived = bio_sequence_archive_public_workspace(root)
            archived_payload = json.loads(
                Path(archived["foundation_packet"]).read_text(encoding="utf-8")
            )

        self.assertIsInstance(contract, BioSequencePublicFoundationPacket)
        self.assertEqual(contract.to_dict(), payload)
        self.assertEqual(contract.to_dict(), archived_payload)
        self.assertEqual(payload, archived_payload)
        self.assertEqual(tuple(payload["public_capabilities"]), contract.public_capabilities)
        self.assertEqual(
            tuple(item["workflow_id"] for item in payload["workflows"]),
            tuple(item.workflow_id for item in contract.workflows),
        )
        self.assertEqual(
            contract.freeze_readiness_report.to_dict(),
            payload["freeze_readiness_report"],
        )
        self.assertNotIn("surface_packet", payload)
        self.assertNotIn("diagnostics", payload)
        self.assertNotIn("formal_asset_packs", payload)
        self.assertNotIn("workflow_asset_packs", payload)
        self.assertNotIn("raw_sam_alignment_bridge_internal", json.dumps(payload, sort_keys=True))

    def test_public_workspace_operational_exports_match_archived_contract(self) -> None:
        delivery_coverage = bio_sequence_public_delivery_coverage()
        freeze_readiness_report = bio_sequence_public_freeze_readiness_report()

        with tempfile.TemporaryDirectory(prefix="hala_bio_public_workspace_") as root:
            archived = bio_sequence_archive_public_workspace(root)
            archived_delivery_coverage = json.loads(
                Path(archived["delivery_coverage"]).read_text(encoding="utf-8")
            )
            archived_freeze_readiness_report = json.loads(
                Path(archived["freeze_readiness_report"]).read_text(encoding="utf-8")
            )

        self.assertEqual(delivery_coverage, archived_delivery_coverage)
        self.assertEqual(freeze_readiness_report, archived_freeze_readiness_report)
        self.assertNotIn(
            "internal_validation_only_capabilities",
            json.dumps(delivery_coverage, sort_keys=True),
        )
        self.assertEqual(freeze_readiness_report["status"], "ready")
        self.assertTrue(freeze_readiness_report["promotion_ready"])
        self.assertEqual(freeze_readiness_report["blocking_items"], [])

    def test_public_foundation_manifest_accessor_matches_archived_contract(self) -> None:
        contract = bio_sequence_public_foundation_manifest_contract()
        payload = bio_sequence_public_foundation_manifest()

        with tempfile.TemporaryDirectory(prefix="hala_bio_public_workspace_") as root:
            archived = bio_sequence_archive_public_workspace(root)
            archived_payload = json.loads(
                Path(archived["foundation_manifest"]).read_text(encoding="utf-8")
            )

        self.assertIsInstance(contract, BioSequencePublicFoundationManifest)
        self.assertEqual(contract.to_dict(), payload)
        self.assertEqual(contract.to_dict(), archived_payload)
        self.assertEqual(payload, archived_payload)
        self.assertEqual(
            tuple(sample["sample_id"] for sample in payload["public_samples"]),
            tuple(sample.sample_id for sample in contract.public_samples),
        )
        self.assertNotIn("surface_packet", payload)
        self.assertNotIn("archive_records", payload)
        self.assertNotIn("archive_asset_packs", payload)
        self.assertNotIn("formal_asset_packs", payload)
        self.assertNotIn("workflow_asset_packs", payload)
        self.assertNotIn("archive_validation", payload)
        self.assertEqual(
            contract.foundation_packet.to_dict(),
            bio_sequence_public_foundation_packet(),
        )
        self.assertEqual(
            contract.workspace_entry.to_dict(),
            bio_sequence_public_workspace_entry(),
        )
        self.assertEqual(payload["foundation_packet"], bio_sequence_public_foundation_packet())
        self.assertEqual(payload["workspace_entry"], bio_sequence_public_workspace_entry())

    def test_public_workspace_entry_stays_on_public_contract(self) -> None:
        with tempfile.TemporaryDirectory(prefix="hala_bio_public_workspace_") as root:
            root_path = Path(root)

            written = bio_sequence_archive_public_workspace(root_path)
            workspace_entry_path = Path(written["workspace_entry"])
            foundation_packet_path = Path(written["foundation_packet"])
            acceptance_evaluation_path = Path(written["acceptance_evaluation"])
            foundation_manifest_path = Path(written["foundation_manifest"])

            workspace_entry_text = workspace_entry_path.read_text(encoding="utf-8")
            foundation_packet_text = foundation_packet_path.read_text(encoding="utf-8")
            acceptance_evaluation_text = acceptance_evaluation_path.read_text(
                encoding="utf-8"
            )
            foundation_manifest_text = foundation_manifest_path.read_text(
                encoding="utf-8"
            )

            workspace_entry = json.loads(workspace_entry_text)
            foundation_packet = json.loads(foundation_packet_text)
            acceptance_evaluation = json.loads(acceptance_evaluation_text)
            foundation_manifest = json.loads(foundation_manifest_text)

            self.assertEqual(
                sorted(workspace_entry.keys()),
                [
                    "acceptance_sample_ids",
                    "asset_path",
                    "entry_id",
                    "formal_output_inventory",
                    "integration_targets",
                    "packet_id",
                    "public_sample_ids",
                ],
            )
            self.assertGreaterEqual(len(workspace_entry["formal_output_inventory"]), 4)
            self.assertTrue(
                any(
                    item["public_sample_id"] == "protein_reference_fasta_public"
                    and item["object_kind"] == "sample_metadata_directory"
                    for item in workspace_entry["formal_output_inventory"]
                )
            )
            self.assertTrue(
                any(
                    item["public_sample_id"] == "transcriptome_qc_report_public"
                    and item["object_kind"] == "qc_report"
                    for item in workspace_entry["formal_output_inventory"]
                )
            )
            self.assertTrue(
                any(
                    item["public_sample_id"] == "sequence_index_repository_public"
                    and item["object_kind"] == "sequence_index_repository"
                    for item in workspace_entry["formal_output_inventory"]
                )
            )
            self.assertTrue(
                any(
                    item["public_sample_id"] == "variant_result_package_public"
                    and item["object_kind"] == "variant_result_package"
                    for item in workspace_entry["formal_output_inventory"]
                )
            )
            self.assertNotIn("foundation_packet", workspace_entry)
            self.assertNotIn("diagnostics", foundation_packet)
            self.assertNotIn("surface_packet", foundation_packet)
            self.assertNotIn(
                "raw_sam_alignment_bridge_internal",
                workspace_entry_text,
            )
            self.assertNotIn(
                "raw_vcf_bridge_internal",
                workspace_entry_text,
            )
            self.assertNotIn(
                "raw_sam_alignment_bridge_internal",
                foundation_packet_text,
            )
            self.assertNotIn(
                "raw_sam_alignment_bridge_internal",
                acceptance_evaluation_text,
            )
            self.assertNotIn(
                "raw_vcf_bridge_internal",
                acceptance_evaluation_text,
            )
            self.assertNotIn(
                "raw_fasta_index_bridge_internal",
                acceptance_evaluation_text,
            )
            self.assertNotIn(
                "raw_vcf_bridge_internal",
                foundation_manifest_text,
            )
            self.assertNotIn(
                "raw_fasta_index_bridge_internal",
                foundation_manifest_text,
            )
            self.assertNotIn("diagnostics", acceptance_evaluation)
            self.assertTrue(
                all("diagnostics" not in report for report in acceptance_evaluation["sample_reports"])
            )
            self.assertNotIn("formal_asset_packs", foundation_packet)
            self.assertNotIn("workflow_asset_packs", foundation_packet)
            self.assertNotIn("archive_records", foundation_manifest)
            self.assertNotIn("archive_asset_packs", foundation_manifest)
            self.assertNotIn("workflow_asset_packs", foundation_manifest)
            self.assertNotIn("formal_asset_packs", foundation_manifest)
            self.assertNotIn("archive_validation", foundation_manifest)
            self.assertNotIn("surface_packet", foundation_manifest)

    def test_public_acceptance_evaluation_accessor_matches_archived_contract(self) -> None:
        payload = bio_sequence_public_acceptance_evaluation()

        with tempfile.TemporaryDirectory(prefix="hala_bio_public_workspace_") as root:
            archived = bio_sequence_archive_public_workspace(root)
            archived_payload = json.loads(
                Path(archived["acceptance_evaluation"]).read_text(encoding="utf-8")
            )

        self.assertEqual(payload, archived_payload)
        self.assertNotIn("diagnostics", payload)
        self.assertTrue(
            all("diagnostics" not in report for report in payload["sample_reports"])
        )
        self.assertEqual(
            [report["sample_id"] for report in payload["sample_reports"]],
            [
                "genome_reference_fasta_public",
                "genome_reads_fastq_public",
                "transcriptome_reads_fastq_public",
                "protein_reference_fasta_public",
                "protein_metadata_directory_public",
                "transcriptome_qc_report_public",
                "sequence_index_repository_public",
                "variant_result_package_public",
            ],
        )
        self.assertNotIn("raw_vcf_bridge_internal", json.dumps(payload, sort_keys=True))

    def test_public_acceptance_evaluation_contract_matches_accessor_and_archive(self) -> None:
        contract = bio_sequence_public_acceptance_evaluation_contract()
        payload = bio_sequence_public_acceptance_evaluation()

        with tempfile.TemporaryDirectory(prefix="hala_bio_public_workspace_") as root:
            archived = bio_sequence_archive_public_workspace(root)
            archived_payload = json.loads(
                Path(archived["acceptance_evaluation"]).read_text(encoding="utf-8")
            )

        self.assertIsInstance(contract, BioSequencePublicAcceptanceEvaluation)
        self.assertEqual(contract.to_dict(), payload)
        self.assertEqual(contract.to_dict(), archived_payload)
        self.assertEqual(tuple(payload["metrics"].keys()), tuple(contract.metrics.keys()))
        self.assertEqual(
            tuple(report["sample_id"] for report in payload["sample_reports"]),
            tuple(report.sample_id for report in contract.sample_reports),
        )

    def test_public_workspace_entry_scoped_helpers_align_with_contract(self) -> None:
        entry = bio_sequence_public_workspace_entry_contract()
        qc_report = bio_sequence_public_workspace_entry_formal_output_find(
            "transcriptome_qc_report_public"
        )
        variant_package = bio_sequence_public_workspace_entry_formal_output_find(
            "variant_result_package_public",
            "variant_result_package",
        )

        self.assertEqual(
            bio_sequence_public_workspace_entry_public_sample_ids(),
            entry.public_sample_ids,
        )
        self.assertEqual(
            bio_sequence_public_workspace_entry_public_sample_id_find(
                "genome_reads_fastq_public"
            ),
            "genome_reads_fastq_public",
        )
        self.assertEqual(
            bio_sequence_public_workspace_entry_public_sample_id_find(
                "protein_reference_fasta_public"
            ),
            "protein_reference_fasta_public",
        )
        self.assertEqual(
            bio_sequence_public_workspace_entry_public_sample_id_find(
                "variant_result_package_public"
            ),
            "variant_result_package_public",
        )
        self.assertIsNone(bio_sequence_public_workspace_entry_public_sample_id_find(""))
        self.assertEqual(
            bio_sequence_public_workspace_entry_acceptance_sample_ids(),
            entry.acceptance_sample_ids,
        )
        self.assertEqual(
            bio_sequence_public_workspace_entry_acceptance_sample_id_find(
                "protein_reference_fasta_public"
            ),
            "protein_reference_fasta_public",
        )
        self.assertIsNone(
            bio_sequence_public_workspace_entry_acceptance_sample_id_find(
                "missing_acceptance_sample"
            )
        )
        self.assertIsNone(
            bio_sequence_public_workspace_entry_acceptance_sample_id_find(None)
        )
        self.assertEqual(
            bio_sequence_public_workspace_entry_formal_output_inventory(),
            entry.formal_output_inventory,
        )
        self.assertIsNotNone(qc_report)
        self.assertIsNotNone(variant_package)
        assert qc_report is not None
        assert variant_package is not None
        self.assertEqual(qc_report.object_kind, BioSequenceObjectKind.QC_REPORT)
        self.assertEqual(
            variant_package.object_kind,
            BioSequenceObjectKind.VARIANT_RESULT_PACKAGE,
        )
        self.assertIsNone(
            bio_sequence_public_workspace_entry_formal_output_find(
                "variant_result_package_public",
                "unknown_object_kind",
            )
        )
        self.assertIsNone(
            bio_sequence_public_workspace_entry_formal_output_find("missing_public_output")
        )
        self.assertIsNone(bio_sequence_public_workspace_entry_formal_output_find(None))
        self.assertEqual(
            bio_sequence_public_workspace_entry_integration_targets(),
            entry.integration_targets,
        )
        self.assertEqual(
            bio_sequence_public_workspace_entry_integration_target_find("reporting"),
            "reporting",
        )
        self.assertIsNone(
            bio_sequence_public_workspace_entry_integration_target_find("missing_target")
        )
        self.assertIsNone(
            bio_sequence_public_workspace_entry_integration_target_find("")
        )


if __name__ == "__main__":
    unittest.main()
