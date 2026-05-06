from __future__ import annotations

import unittest

import hala.bioinformatics as bio_package
import hala.bioinformatics.foundation as bio_foundation
from hala.bioinformatics import (
    BioSequenceAssetKind,
    BioSequenceCommitmentLevel,
    BioSequenceFormatKind,
    BioSequenceObjectKind,
    BioSequenceSupportLevel,
    bio_sequence_acceptance_sample_find,
    bio_sequence_degradation_paths,
    bio_sequence_handoff_contracts,
    bio_sequence_input_route_contract_find,
    bio_sequence_input_route_contracts,
    bio_sequence_integration_targets,
    bio_sequence_internal_validation_capabilities,
    bio_sequence_public_capabilities,
    bio_sequence_reference_alignment,
    bio_sequence_shared_foundation_alignment,
)


class BioSequenceInputRouteContractTests(unittest.TestCase):
    def test_input_route_contracts_freeze_intake_semantics(self) -> None:
        contracts = bio_sequence_input_route_contracts()
        fastq = bio_sequence_input_route_contract_find(BioSequenceFormatKind.FASTQ)
        fasta_index = bio_sequence_input_route_contract_find("fasta_index")
        sequence_index_repo = bio_sequence_input_route_contract_find(
            BioSequenceFormatKind.SEQUENCE_INDEX_REPO
        )
        variant_bridge = bio_sequence_input_route_contract_find(BioSequenceFormatKind.VCF)
        variant_package = bio_sequence_input_route_contract_find(
            BioSequenceFormatKind.VARIANT_RESULT_PACKAGE
        )

        self.assertEqual(len(contracts), 13)
        self.assertIsNotNone(fastq)
        assert fastq is not None
        self.assertEqual(fastq.route_id, "route.fastq.sequence_batch")
        self.assertEqual(fastq.object_kind, BioSequenceObjectKind.SEQUENCE_BATCH)
        self.assertEqual(fastq.asset_kind, BioSequenceAssetKind.SEQUENCE_BATCH)
        self.assertEqual(
            fastq.promoted_object_kind, BioSequenceObjectKind.SEQUENCE_BATCH
        )
        self.assertEqual(
            fastq.promoted_asset_kind, BioSequenceAssetKind.SEQUENCE_BATCH
        )
        self.assertEqual(fastq.commitment, BioSequenceCommitmentLevel.PUBLIC_FREEZE)
        self.assertEqual(fastq.read_level, BioSequenceSupportLevel.FORMAL_PUBLIC)
        self.assertEqual(fastq.write_level, BioSequenceSupportLevel.FORMAL_PUBLIC)
        self.assertTrue(fastq.formal_asset)
        self.assertFalse(fastq.external_bridge_required)
        self.assertEqual(
            fastq.workflow_lanes,
            (
                "sequence_and_omics_data_ingress",
                "quality_control_and_preprocessing",
                "variation_and_expression_analysis",
            ),
        )

        self.assertIsNotNone(fasta_index)
        assert fasta_index is not None
        self.assertEqual(fasta_index.route_id, "route.fasta_index.raw_index_bridge")
        self.assertEqual(fasta_index.object_kind, BioSequenceObjectKind.RAW_INDEX)
        self.assertEqual(
            fasta_index.asset_kind, BioSequenceAssetKind.SEQUENCE_INDEX_REPOSITORY
        )
        self.assertEqual(
            fasta_index.promoted_object_kind,
            BioSequenceObjectKind.SEQUENCE_INDEX_REPOSITORY,
        )
        self.assertEqual(
            fasta_index.promoted_asset_kind,
            BioSequenceAssetKind.SEQUENCE_INDEX_REPOSITORY,
        )
        self.assertEqual(
            fasta_index.commitment, BioSequenceCommitmentLevel.INTERNAL_VALIDATION
        )
        self.assertTrue(fasta_index.external_bridge_required)
        self.assertEqual(fasta_index.diagnostic_tag, "input.bridge.index")
        self.assertIn(
            "formal sequence index repository", fasta_index.diagnostic_message
        )

        self.assertIsNotNone(sequence_index_repo)
        assert sequence_index_repo is not None
        self.assertEqual(
            sequence_index_repo.route_id, "route.sequence_index_repo.formal_asset"
        )
        self.assertEqual(
            sequence_index_repo.object_kind,
            BioSequenceObjectKind.SEQUENCE_INDEX_REPOSITORY,
        )
        self.assertEqual(
            sequence_index_repo.asset_kind,
            BioSequenceAssetKind.SEQUENCE_INDEX_REPOSITORY,
        )
        self.assertEqual(
            sequence_index_repo.promoted_object_kind,
            BioSequenceObjectKind.SEQUENCE_INDEX_REPOSITORY,
        )
        self.assertEqual(
            sequence_index_repo.promoted_asset_kind,
            BioSequenceAssetKind.SEQUENCE_INDEX_REPOSITORY,
        )
        self.assertEqual(
            sequence_index_repo.commitment, BioSequenceCommitmentLevel.PUBLIC_FREEZE
        )
        self.assertEqual(
            sequence_index_repo.read_level, BioSequenceSupportLevel.FORMAL_PUBLIC
        )
        self.assertEqual(
            sequence_index_repo.write_level, BioSequenceSupportLevel.FORMAL_PUBLIC
        )
        self.assertTrue(sequence_index_repo.formal_asset)
        self.assertFalse(sequence_index_repo.external_bridge_required)
        self.assertEqual(
            sequence_index_repo.workflow_lanes,
            (
                "quality_control_and_preprocessing",
                "variation_and_expression_analysis",
            ),
        )

        self.assertIsNotNone(variant_bridge)
        assert variant_bridge is not None
        self.assertEqual(variant_bridge.object_kind, BioSequenceObjectKind.RAW_VARIANT)
        self.assertEqual(
            variant_bridge.promoted_object_kind,
            BioSequenceObjectKind.VARIANT_RESULT_PACKAGE,
        )
        self.assertEqual(
            variant_bridge.promoted_asset_kind,
            BioSequenceAssetKind.VARIANT_RESULT_PACKAGE,
        )
        self.assertEqual(variant_bridge.diagnostic_tag, "input.bridge.variant")
        self.assertEqual(
            variant_bridge.workflow_lanes, ("variation_and_expression_analysis",)
        )

        self.assertIsNotNone(variant_package)
        assert variant_package is not None
        self.assertEqual(
            variant_package.object_kind, BioSequenceObjectKind.VARIANT_RESULT_PACKAGE
        )
        self.assertEqual(
            variant_package.promoted_object_kind,
            BioSequenceObjectKind.VARIANT_RESULT_PACKAGE,
        )
        self.assertTrue(variant_package.formal_asset)
        self.assertFalse(variant_package.external_bridge_required)

        self.assertIsNone(
            bio_sequence_input_route_contract_find(BioSequenceFormatKind.UNKNOWN)
        )
        self.assertIsNone(bio_sequence_input_route_contract_find("missing_route"))
        self.assertIsNone(bio_sequence_input_route_contract_find(None))

    def test_raw_index_acceptance_samples_align_with_frozen_route_contract(self) -> None:
        fasta_index_sample = bio_sequence_acceptance_sample_find(
            "raw_fasta_index_bridge_internal"
        )
        gzip_index_sample = bio_sequence_acceptance_sample_find(
            "raw_gzip_index_bridge_internal"
        )
        fasta_index_contract = bio_sequence_input_route_contract_find(
            BioSequenceFormatKind.FASTA_INDEX
        )
        gzip_index_contract = bio_sequence_input_route_contract_find(
            BioSequenceFormatKind.GZIP_INDEX
        )

        self.assertIsNotNone(fasta_index_sample)
        self.assertIsNotNone(gzip_index_sample)
        self.assertIsNotNone(fasta_index_contract)
        self.assertIsNotNone(gzip_index_contract)
        assert fasta_index_sample is not None
        assert gzip_index_sample is not None
        assert fasta_index_contract is not None
        assert gzip_index_contract is not None

        self.assertEqual(
            fasta_index_sample.expected_asset_kind,
            BioSequenceAssetKind.SEQUENCE_INDEX_REPOSITORY,
        )
        self.assertEqual(
            gzip_index_sample.expected_asset_kind,
            BioSequenceAssetKind.SEQUENCE_INDEX_REPOSITORY,
        )
        self.assertEqual(
            fasta_index_sample.expected_asset_kind, fasta_index_contract.asset_kind
        )
        self.assertEqual(
            gzip_index_sample.expected_asset_kind, gzip_index_contract.asset_kind
        )

    def test_root_package_exports_cover_foundation_surface_and_boundary_helpers(
        self,
    ) -> None:
        package_exports = set(bio_package.__all__)
        foundation_exports = set(bio_foundation.__all__)

        self.assertFalse(foundation_exports - package_exports)
        self.assertIn("BIO_SEQUENCE_ACCEPTANCE_GATES", package_exports)
        self.assertIn("bio_sequence_asset", package_exports)
        self.assertIn("build_sequence_index_repository", bio_sequence_public_capabilities())
        self.assertIn(
            "bridge_raw_fai_gzi_into_index_repository",
            bio_sequence_internal_validation_capabilities(),
        )
        self.assertEqual(
            bio_sequence_integration_targets(),
            (
                "desktop_workspace",
                "scheduler",
                "project_space",
                "visualization",
                "reporting",
                "database",
            ),
        )
        self.assertIn("GATK", bio_sequence_reference_alignment())
        self.assertIn(
            "reuse hala_runtime status codes, diagnostic tags, and failure semantics",
            bio_sequence_shared_foundation_alignment().values(),
        )
        self.assertIn("desktop_workspace", bio_sequence_handoff_contracts())
        self.assertIn(
            "cuda_three_dimensional_reconstruction",
            bio_sequence_degradation_paths(),
        )


if __name__ == "__main__":
    unittest.main()
