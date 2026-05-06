import unittest
from dataclasses import replace
from pathlib import Path
import tempfile
from unittest import mock

import hala.text as text_package_module
from hala.text import (
    TEXT_FOUNDATION_WORKSPACE_ENTRY_ID as PACKAGE_WORKSPACE_ENTRY_ID,
    TEXT_FOUNDATION_WORKSPACE_OBJECT_KIND as PACKAGE_WORKSPACE_OBJECT_KIND,
    hala_text_foundation_packet_acceptance_cases as package_hala_text_foundation_packet_acceptance_cases,
    hala_text_foundation_packet_acceptance_gates as package_hala_text_foundation_packet_acceptance_gates,
    hala_text_foundation_packet_lexical_trace_samples as package_hala_text_foundation_packet_lexical_trace_samples,
    hala_text_foundation_supplemental_acceptance_cases as package_hala_text_foundation_supplemental_acceptance_cases,
    hala_text_foundation_workspace_entry as package_hala_text_foundation_workspace_entry,
    hala_text_foundation_supplemental_acceptance_case_ids as package_hala_text_foundation_supplemental_acceptance_case_ids,
    hala_text_foundation_supplemental_acceptance_gate_ids as package_hala_text_foundation_supplemental_acceptance_gate_ids,
    hala_text_foundation_supplemental_acceptance_gates as package_hala_text_foundation_supplemental_acceptance_gates,
    hala_text_foundation_supplemental_lexical_trace_ids as package_hala_text_foundation_supplemental_lexical_trace_ids,
    hala_text_foundation_supplemental_lexical_trace_samples as package_hala_text_foundation_supplemental_lexical_trace_samples,
    text_foundation_packet_acceptance_cases as package_text_foundation_packet_acceptance_cases,
    text_foundation_packet_acceptance_gates as package_text_foundation_packet_acceptance_gates,
    text_foundation_packet_lexical_trace_samples as package_text_foundation_packet_lexical_trace_samples,
    text_foundation_supplemental_acceptance_cases as package_text_foundation_supplemental_acceptance_cases,
    text_foundation_workspace_entry as package_text_foundation_workspace_entry,
    text_foundation_supplemental_acceptance_case_ids as package_text_foundation_supplemental_acceptance_case_ids,
    text_foundation_supplemental_acceptance_gate_ids as package_text_foundation_supplemental_acceptance_gate_ids,
    text_foundation_supplemental_acceptance_gates as package_text_foundation_supplemental_acceptance_gates,
    text_foundation_supplemental_lexical_trace_ids as package_text_foundation_supplemental_lexical_trace_ids,
    text_foundation_supplemental_lexical_trace_samples as package_text_foundation_supplemental_lexical_trace_samples,
)
import hala.text.foundation as text_foundation_module
from hala.text.foundation import (
    TEXT_FOUNDATION_VERSION,
    TEXT_FOUNDATION_WORKSPACE_ENTRY_ID,
    TEXT_FOUNDATION_WORKSPACE_OBJECT_KIND,
    TextEncodingKind,
    TextFormatKind,
    detect_text_encoding,
    hala_text_foundation_packet_acceptance_cases,
    hala_text_foundation_packet_acceptance_gates,
    hala_text_foundation_packet_lexical_trace_samples,
    hala_text_foundation_supplemental_acceptance_cases,
    hala_text_foundation_workspace_entry,
    hala_text_foundation_supplemental_acceptance_case_ids,
    hala_text_foundation_supplemental_acceptance_gate_ids,
    hala_text_foundation_supplemental_acceptance_gates,
    hala_text_foundation_supplemental_lexical_trace_ids,
    hala_text_foundation_supplemental_lexical_trace_samples,
    read_text_intake_report,
    text_corpus_catalog,
    text_foundation_packet_acceptance_cases,
    text_foundation_packet_acceptance_gates,
    text_foundation_packet_lexical_trace_samples,
    text_foundation_supplemental_acceptance_cases,
    text_foundation_supplemental_acceptance_case_ids,
    text_foundation_supplemental_acceptance_gate_ids,
    text_foundation_supplemental_acceptance_gates,
    text_foundation_supplemental_lexical_trace_ids,
    text_foundation_supplemental_lexical_trace_samples,
    text_foundation_workspace_entry,
)


class TextFoundationEncodingTests(unittest.TestCase):
    def test_detect_text_encoding_prefers_utf16_heuristic_before_ascii(self) -> None:
        utf16_le = '{"paper_id":"p1","section":"intro","text":"ASCII only"}\n'.encode("utf-16-le")
        utf16_be = '{"paper_id":"p1","section":"intro","text":"ASCII only"}\n'.encode("utf-16-be")

        le_probe = detect_text_encoding(utf16_le)
        be_probe = detect_text_encoding(utf16_be)

        self.assertEqual(le_probe.encoding, TextEncodingKind.UTF16_LE)
        self.assertEqual(be_probe.encoding, TextEncodingKind.UTF16_BE)
        self.assertFalse(le_probe.has_bom)
        self.assertFalse(be_probe.has_bom)
        self.assertFalse(le_probe.valid_utf8)
        self.assertFalse(be_probe.valid_utf8)
        self.assertIn("HALA_TEXT_UTF16_HEURISTIC", tuple(diag.code for diag in le_probe.diagnostics))
        self.assertIn("HALA_TEXT_UTF16_HEURISTIC", tuple(diag.code for diag in be_probe.diagnostics))

    def test_read_text_intake_report_normalizes_bomless_utf16_jsonl(self) -> None:
        payload = '{"paper_id":"p1","section":"intro","text":"ASCII only"}\n'

        with tempfile.TemporaryDirectory(dir=str(text_foundation_module._asset_dir())) as tmpdir:
            path = Path(tmpdir) / "bomless_utf16.jsonl"
            path.write_bytes(payload.encode("utf-16-le"))
            report = read_text_intake_report(path, document_id="doc.bomless_utf16")

        self.assertEqual(report.document_id, "doc.bomless_utf16")
        self.assertEqual(report.source_encoding, TextEncodingKind.UTF16_LE)
        self.assertEqual(report.normalized_encoding, TextEncodingKind.UTF8)
        self.assertEqual(report.format_kind, TextFormatKind.JSONL)
        self.assertEqual(report.record_count, 1)
        self.assertEqual(report.metadata_fields, ("paper_id", "section", "text"))
        self.assertIn("detect:utf-16-le", report.normalization_actions)


class TextFoundationWorkspaceEntryTests(unittest.TestCase):
    def test_package_surface_exports_frozen_workspace_identifiers(self) -> None:
        entry = text_foundation_workspace_entry()

        self.assertEqual(PACKAGE_WORKSPACE_OBJECT_KIND, TEXT_FOUNDATION_WORKSPACE_OBJECT_KIND)
        self.assertEqual(PACKAGE_WORKSPACE_ENTRY_ID, TEXT_FOUNDATION_WORKSPACE_ENTRY_ID)
        self.assertEqual(entry.workspace_object_kind, PACKAGE_WORKSPACE_OBJECT_KIND)
        self.assertEqual(entry.entry_id, PACKAGE_WORKSPACE_ENTRY_ID)

    def test_package_surface_exports_supplemental_packet_boundary_helpers(self) -> None:
        packet = text_foundation_module.text_foundation_packet()
        expected_case_ids = (
            "csv_enterprise_knowledge_rows",
            "jsonl_paper_sections_stream",
            "xml_jats_metadata_probe",
            "xml_tei_metadata_probe",
        )
        expected_gate_ids = ("gate.text.lexical_trace_fields",)
        expected_trace_ids = ("corpus.tei.metadata.v1.lexical_trace",)

        self.assertEqual(text_foundation_supplemental_acceptance_case_ids(), expected_case_ids)
        self.assertEqual(text_foundation_supplemental_acceptance_gate_ids(), expected_gate_ids)
        self.assertEqual(text_foundation_supplemental_lexical_trace_ids(), expected_trace_ids)
        self.assertEqual(hala_text_foundation_supplemental_acceptance_case_ids(), expected_case_ids)
        self.assertEqual(hala_text_foundation_supplemental_acceptance_gate_ids(), expected_gate_ids)
        self.assertEqual(hala_text_foundation_supplemental_lexical_trace_ids(), expected_trace_ids)
        self.assertEqual(
            package_text_foundation_supplemental_acceptance_case_ids(),
            expected_case_ids,
        )
        self.assertEqual(
            package_text_foundation_supplemental_acceptance_gate_ids(),
            expected_gate_ids,
        )
        self.assertEqual(
            package_text_foundation_supplemental_lexical_trace_ids(),
            expected_trace_ids,
        )
        self.assertEqual(
            package_hala_text_foundation_supplemental_acceptance_case_ids(),
            expected_case_ids,
        )
        self.assertEqual(
            package_hala_text_foundation_supplemental_acceptance_gate_ids(),
            expected_gate_ids,
        )
        self.assertEqual(
            package_hala_text_foundation_supplemental_lexical_trace_ids(),
            expected_trace_ids,
        )
        self.assertEqual(text_foundation_packet_acceptance_cases(), packet.acceptance_cases)
        self.assertEqual(hala_text_foundation_packet_acceptance_cases(), packet.acceptance_cases)
        self.assertEqual(package_text_foundation_packet_acceptance_cases(), packet.acceptance_cases)
        self.assertEqual(package_hala_text_foundation_packet_acceptance_cases(), packet.acceptance_cases)
        self.assertEqual(text_foundation_packet_acceptance_gates(), packet.acceptance_gates)
        self.assertEqual(hala_text_foundation_packet_acceptance_gates(), packet.acceptance_gates)
        self.assertEqual(package_text_foundation_packet_acceptance_gates(), packet.acceptance_gates)
        self.assertEqual(package_hala_text_foundation_packet_acceptance_gates(), packet.acceptance_gates)
        self.assertEqual(text_foundation_packet_lexical_trace_samples(), packet.lexical_trace_samples)
        self.assertEqual(hala_text_foundation_packet_lexical_trace_samples(), packet.lexical_trace_samples)
        self.assertEqual(
            package_text_foundation_packet_lexical_trace_samples(),
            packet.lexical_trace_samples,
        )
        self.assertEqual(
            package_hala_text_foundation_packet_lexical_trace_samples(),
            packet.lexical_trace_samples,
        )
        self.assertEqual(
            tuple(case.case_id for case in text_foundation_supplemental_acceptance_cases()),
            expected_case_ids,
        )
        self.assertEqual(
            tuple(case.case_id for case in hala_text_foundation_supplemental_acceptance_cases()),
            expected_case_ids,
        )
        self.assertEqual(
            tuple(case.case_id for case in package_text_foundation_supplemental_acceptance_cases()),
            expected_case_ids,
        )
        self.assertEqual(
            tuple(case.case_id for case in package_hala_text_foundation_supplemental_acceptance_cases()),
            expected_case_ids,
        )
        self.assertEqual(
            tuple(gate.gate_id for gate in text_foundation_supplemental_acceptance_gates()),
            expected_gate_ids,
        )
        self.assertEqual(
            tuple(gate.gate_id for gate in hala_text_foundation_supplemental_acceptance_gates()),
            expected_gate_ids,
        )

        self.assertEqual(
            tuple(gate.gate_id for gate in package_text_foundation_supplemental_acceptance_gates()),
            expected_gate_ids,
        )
        self.assertEqual(
            tuple(gate.gate_id for gate in package_hala_text_foundation_supplemental_acceptance_gates()),
            expected_gate_ids,
        )
        self.assertEqual(
            tuple(trace.trace_id for trace in text_foundation_supplemental_lexical_trace_samples()),
            expected_trace_ids,
        )
        self.assertEqual(
            tuple(trace.trace_id for trace in hala_text_foundation_supplemental_lexical_trace_samples()),
            expected_trace_ids,
        )
        self.assertEqual(
            tuple(trace.trace_id for trace in package_text_foundation_supplemental_lexical_trace_samples()),
            expected_trace_ids,
        )
        self.assertEqual(
            tuple(
                trace.trace_id
                for trace in package_hala_text_foundation_supplemental_lexical_trace_samples()
            ),
            expected_trace_ids,
        )
        self.assertEqual(packet.supplemental_acceptance_case_ids, expected_case_ids)
        self.assertEqual(packet.supplemental_acceptance_gate_ids, expected_gate_ids)
        self.assertEqual(packet.supplemental_lexical_trace_ids, expected_trace_ids)
        self.assertEqual(
            tuple(case.case_id for case in packet.supplemental_acceptance_cases),
            expected_case_ids,
        )
        self.assertEqual(
            tuple(gate.gate_id for gate in packet.supplemental_acceptance_gates),
            expected_gate_ids,
        )
        self.assertEqual(
            tuple(trace.trace_id for trace in packet.supplemental_lexical_trace_samples),
            expected_trace_ids,
        )

    def test_foundation_packet_capability_surfaces_cover_commitment_boundary(self) -> None:
        packet = text_foundation_module.text_foundation_packet()
        public_commitments = tuple(
            item.capability_id
            for item in packet.capability_commitments
            if item.commitment.value == "public_mainline"
        )
        internal_commitments = tuple(
            item.capability_id
            for item in packet.capability_commitments
            if item.commitment.value == "internal_validation"
        )

        for capability_id in public_commitments:
            self.assertIn(capability_id, packet.public_capabilities)
        for capability_id in internal_commitments:
            self.assertIn(capability_id, packet.internal_validation_only_capabilities)

    def test_workspace_entry_exposes_frozen_public_acceptance_results(self) -> None:
        entry = text_foundation_workspace_entry()
        case_ids = tuple(report.case_id for report in entry.acceptance_case_reports)
        gate_ids = tuple(report.gate_id for report in entry.acceptance_gate_reports)
        packet_case_ids = tuple(report.case_id for report in entry.packet_acceptance_case_reports)
        supplemental_case_ids = tuple(report.case_id for report in entry.supplemental_acceptance_case_reports)
        packet_gate_ids = tuple(report.gate_id for report in entry.packet_acceptance_gate_reports)
        supplemental_gate_ids = tuple(report.gate_id for report in entry.supplemental_acceptance_gate_reports)
        return_targets = tuple(item.return_target for item in entry.formal_asset_return_paths)
        template_ids = tuple(item.template_id for item in entry.template_assets)
        runtime_binding_ids = tuple(item.binding_id for item in entry.runtime_bindings)
        capability_ids = tuple(item.capability_id for item in entry.capability_commitments)
        milestone_ids = tuple(item.milestone_id for item in entry.promotion_milestones)
        dependency_relation_ids = tuple(item.relation_id for item in entry.dependency_alignments)
        documentation_ids = tuple(item.document_id for item in entry.documentation_assets)
        checklist_ids = tuple(item.checklist_id for item in entry.stage_checklist)
        supplemental_trace_ids = tuple(trace.trace_id for trace in entry.supplemental_lexical_trace_samples)
        record = entry.to_workspace_record()

        self.assertEqual(entry.schema_version, 1)
        self.assertEqual(entry.version_tag, TEXT_FOUNDATION_VERSION)
        self.assertEqual(entry.workspace_object_kind, TEXT_FOUNDATION_WORKSPACE_OBJECT_KIND)
        self.assertEqual(entry.entry_id, TEXT_FOUNDATION_WORKSPACE_ENTRY_ID)
        self.assertEqual(
            case_ids,
            (
                "txt_research_review_utf8",
                "txt_research_review_latin1",
                "csv_enterprise_knowledge_cp1252_rows",
                "jsonl_paper_sections_utf16_stream",
            ),
        )
        self.assertEqual(entry.acceptance_case_reports, entry.acceptance_evaluation.case_reports)
        self.assertEqual(entry.acceptance_gate_reports, entry.acceptance_evaluation.gate_reports)
        self.assertEqual(entry.failing_gate_ids, entry.acceptance_evaluation.failing_gate_ids)
        self.assertEqual(entry.template_assets, entry.foundation_packet.template_assets)
        self.assertEqual(entry.runtime_bindings, entry.foundation_packet.runtime_bindings)
        self.assertEqual(entry.capability_commitments, entry.foundation_packet.capability_commitments)
        self.assertEqual(entry.promotion_milestones, entry.foundation_packet.promotion_milestones)
        self.assertEqual(entry.dependency_alignments, entry.foundation_packet.dependency_alignments)
        self.assertEqual(entry.documentation_assets, entry.foundation_packet.documentation_assets)
        self.assertEqual(entry.stage_checklist, entry.foundation_packet.stage_checklist)
        self.assertEqual(entry.formal_asset_return_paths, entry.foundation_packet.formal_asset_return_paths)
        self.assertEqual(
            entry.supplemental_lexical_trace_samples,
            entry.foundation_packet.supplemental_lexical_trace_samples,
        )
        self.assertEqual(packet_case_ids, case_ids)
        self.assertEqual(
            supplemental_case_ids,
            (
                "csv_enterprise_knowledge_rows",
                "jsonl_paper_sections_stream",
                "xml_jats_metadata_probe",
                "xml_tei_metadata_probe",
            ),
        )
        self.assertEqual(
            packet_gate_ids,
            (
                "gate.text.public_case_pass_ratio",
                "gate.text.public_encoding_variants",
                "gate.text.decoded_character_ratio",
                "gate.text.control_code_residue",
                "gate.text.term_fields",
                "gate.text.relation_fields",
                "gate.text.task_sheet_fields",
                "gate.text.bytes_per_character",
                "gate.text.metadata_overhead",
            ),
        )
        self.assertEqual(
            supplemental_gate_ids,
            ("gate.text.lexical_trace_fields",),
        )
        self.assertEqual(
            gate_ids,
            (
                "gate.text.public_case_pass_ratio",
                "gate.text.public_encoding_variants",
                "gate.text.decoded_character_ratio",
                "gate.text.control_code_residue",
                "gate.text.term_fields",
                "gate.text.relation_fields",
                "gate.text.task_sheet_fields",
                "gate.text.bytes_per_character",
                "gate.text.metadata_overhead",
                "gate.text.lexical_trace_fields",
            ),
        )
        self.assertEqual(
            return_targets,
            (
                "text_intake_report",
                "text_corpus_catalog",
                "literature_parsing_task_sheet",
                "term_alias_glossary",
                "entity_relation_sample_set",
            ),
        )
        self.assertEqual(
            template_ids,
            (
                "template.review.txt",
                "template.review.latin1.txt",
                "template.enterprise.csv",
                "template.enterprise.cp1252.csv",
                "template.sections.jsonl",
                "template.sections.utf16.jsonl",
                "template.jats.xml",
                "template.tei.xml",
            ),
        )
        self.assertEqual(
            runtime_binding_ids,
            (
                "runtime.error_model",
                "runtime.diagnostic_tags",
                "memory.object_pool",
                "array.tensor_sparse_container",
                "task_scheduler",
            ),
        )
        self.assertEqual(
            capability_ids[:4],
            (
                "encoding_detection_and_repair",
                "text_cleaning_and_utf8_normalization",
                "corpus_metadata_backbone",
                "rule_lexical_analysis",
            ),
        )
        self.assertEqual(
            milestone_ids,
            (
                "promote.encoding_detection_and_repair.mainline",
                "promote.rule_lexical_analysis.mainline",
                "promote.subword_tokenization_and_benchmarking.mainline",
                "promote.entity_relation_seeding.coord",
                "promote.inverted_index_and_bm25_alignment.coord",
            ),
        )
        self.assertEqual(
            dependency_relation_ids[:4],
            (
                "relation.workflow.text_intake",
                "relation.workflow.terminology",
                "relation.workflow.semantic_modeling",
                "relation.foundation.runtime",
            ),
        )
        self.assertEqual(
            documentation_ids,
            (
                "doc.text.foundation.freeze.packet",
                "doc.text.corpus.catalog",
                "doc.text.literature.tasks",
                "doc.text.lexical.trace.samples",
                "doc.text.acceptance.samples",
                "doc.text.tei.validation.sample",
            ),
        )
        self.assertEqual(
            checklist_ids,
            (
                "freeze.object_semantics",
                "freeze.shared_foundation_bindings",
                "freeze.acceptance_samples",
                "freeze.promotion_and_bridge_boundary",
            ),
        )
        self.assertEqual(
            supplemental_trace_ids,
            ("corpus.tei.metadata.v1.lexical_trace",),
        )
        self.assertTrue(all(report.passed for report in entry.acceptance_case_reports))
        self.assertTrue(all(report.passed for report in entry.acceptance_gate_reports))
        self.assertEqual(entry.failing_gate_ids, ())
        self.assertTrue(entry.audit_passed)
        self.assertTrue(entry.passed)
        self.assertEqual(record["artifact_kind"], "workspace_entry")
        self.assertEqual(record["version_tag"], TEXT_FOUNDATION_VERSION)
        self.assertIn("acceptance_case_reports", record["payload"])
        self.assertIn("acceptance_gate_reports", record["payload"])
        self.assertIn("packet_acceptance_case_reports", record["payload"])
        self.assertIn("supplemental_acceptance_case_reports", record["payload"])
        self.assertIn("packet_acceptance_gate_reports", record["payload"])
        self.assertIn("supplemental_acceptance_gate_reports", record["payload"])
        self.assertIn("failing_gate_ids", record["payload"])
        self.assertIn("runtime_bindings", record["payload"])
        self.assertIn("capability_commitments", record["payload"])
        self.assertIn("promotion_milestones", record["payload"])
        self.assertIn("dependency_alignments", record["payload"])
        self.assertIn("formal_asset_return_paths", record["payload"])
        self.assertIn("template_assets", record["payload"])
        self.assertIn("documentation_assets", record["payload"])
        self.assertIn("stage_checklist", record["payload"])
        self.assertIn("supplemental_lexical_trace_samples", record["payload"])
        self.assertTrue(record["payload"]["audit_passed"])
        self.assertTrue(record["payload"]["passed"])

    def test_workspace_entry_lookup_helpers_expose_frozen_formal_assets(self) -> None:
        entry = text_foundation_workspace_entry()
        corpus = entry.catalog_find("corpus.paper.sections.v1")
        task = entry.task_sheet_find("task.review.jats.validation.001")
        term = entry.term_alias_find("term.bm25")
        relation = entry.relation_sample_find("sample.review.001")
        template = entry.template_asset_find("template.jats.xml")
        runtime_binding = entry.runtime_binding_find("runtime.error_model")
        commitment = entry.capability_commitment_find("encoding_detection_and_repair")
        milestone = entry.promotion_milestone_find("promote.rule_lexical_analysis.mainline")
        dependency = entry.dependency_alignment_find("relation.foundation.runtime")
        documentation = entry.documentation_asset_find("doc.text.acceptance.samples")
        bridge = entry.external_bridge_plan_find("bridge.xml_structure_probe")
        return_path = entry.formal_asset_return_path_find("text_corpus_catalog")
        checklist = entry.stage_checklist_find("freeze.promotion_and_bridge_boundary")
        trace = entry.lexical_trace_sample_find("corpus.tei.metadata.v1.lexical_trace")
        case_report = entry.acceptance_case_report_find("jsonl_paper_sections_utf16_stream")
        gate_report = entry.acceptance_gate_report_find("gate.text.lexical_trace_fields")

        self.assertIsNotNone(corpus)
        self.assertEqual(corpus.format_kind, TextFormatKind.JSONL)
        self.assertEqual(corpus.workflow_id, "text_intake_and_encoding_governance")
        self.assertIsNotNone(task)
        self.assertEqual(task.required_bridge_ids, ("bridge.xml_structure_probe",))
        self.assertIsNotNone(term)
        self.assertEqual(term.revision, "bm25.r2")
        self.assertEqual(term.alias_count, 2)
        self.assertIsNotNone(relation)
        self.assertEqual(relation.relation_type, "supports_after")
        self.assertEqual(relation.entity_ids, ("e1", "e2"))
        self.assertIsNotNone(template)
        self.assertEqual(template.workflow_id, "terminology_and_structure_parsing")
        self.assertIsNotNone(runtime_binding)
        self.assertEqual(runtime_binding.shared_layer, "unified_runtime_and_error_model")
        self.assertIsNotNone(commitment)
        self.assertEqual(commitment.promotion_target, "frozen_public_mainline")
        self.assertIsNotNone(milestone)
        self.assertEqual(milestone.target_stage, "first_usable_capability")
        self.assertIsNotNone(dependency)
        self.assertEqual(dependency.target_id, "unified_runtime_and_error_model")
        self.assertIsNotNone(documentation)
        self.assertEqual(documentation.primary_audience, "release_reviewer")
        self.assertIsNotNone(bridge)
        self.assertEqual(bridge.diagnostic_code, "HALA_TEXT_BRIDGE_SCOPE_XML")
        self.assertIsNotNone(return_path)
        self.assertEqual(return_path.return_target, "text_corpus_catalog")
        self.assertIsNotNone(checklist)
        self.assertEqual(checklist.area, "promotion_boundaries")
        self.assertIsNotNone(trace)
        self.assertEqual(trace.document_id, "corpus.tei.metadata.v1")
        self.assertIsNotNone(case_report)
        self.assertTrue(case_report.passed)
        self.assertEqual(case_report.observed_encoding, TextEncodingKind.UTF16_LE)
        self.assertIsNotNone(gate_report)
        self.assertTrue(gate_report.passed)
        self.assertEqual(gate_report.metric_id, "lexical_trace_field_completion")

        self.assertEqual(
            text_foundation_module.text_foundation_workspace_entry_catalog_find(
                entry,
                "corpus.paper.sections.v1",
            ),
            corpus,
        )
        self.assertEqual(
            text_foundation_module.text_foundation_workspace_entry_task_sheet_find(
                entry,
                "task.review.jats.validation.001",
            ),
            task,
        )
        self.assertEqual(
            text_foundation_module.text_foundation_workspace_entry_term_alias_find(
                entry,
                "term.bm25",
            ),
            term,
        )
        self.assertEqual(
            text_foundation_module.text_foundation_workspace_entry_relation_sample_find(
                entry,
                "sample.review.001",
            ),
            relation,
        )
        self.assertEqual(
            text_foundation_module.text_foundation_workspace_entry_template_asset_find(
                entry,
                "template.jats.xml",
            ),
            template,
        )
        self.assertEqual(
            text_foundation_module.text_foundation_workspace_entry_runtime_binding_find(
                entry,
                "runtime.error_model",
            ),
            runtime_binding,
        )
        self.assertEqual(
            text_foundation_module.text_foundation_workspace_entry_capability_commitment_find(
                entry,
                "encoding_detection_and_repair",
            ),
            commitment,
        )
        self.assertEqual(
            text_foundation_module.text_foundation_workspace_entry_promotion_milestone_find(
                entry,
                "promote.rule_lexical_analysis.mainline",
            ),
            milestone,
        )
        self.assertEqual(
            text_foundation_module.text_foundation_workspace_entry_dependency_alignment_find(
                entry,
                "relation.foundation.runtime",
            ),
            dependency,
        )
        self.assertEqual(
            text_foundation_module.text_foundation_workspace_entry_documentation_asset_find(
                entry,
                "doc.text.acceptance.samples",
            ),
            documentation,
        )
        self.assertEqual(
            text_foundation_module.text_foundation_workspace_entry_external_bridge_plan_find(
                entry,
                "bridge.xml_structure_probe",
            ),
            bridge,
        )
        self.assertEqual(
            text_foundation_module.text_foundation_workspace_entry_formal_asset_return_path_find(
                entry,
                "text_corpus_catalog",
            ),
            return_path,
        )
        self.assertEqual(
            text_foundation_module.text_foundation_workspace_entry_stage_checklist_find(
                entry,
                "freeze.promotion_and_bridge_boundary",
            ),
            checklist,
        )
        self.assertEqual(
            text_foundation_module.text_foundation_workspace_entry_lexical_trace_sample_find(
                entry,
                "corpus.tei.metadata.v1.lexical_trace",
            ),
            trace,
        )
        self.assertEqual(
            text_foundation_module.text_foundation_workspace_entry_acceptance_case_report_find(
                entry,
                "jsonl_paper_sections_utf16_stream",
            ),
            case_report,
        )
        self.assertEqual(
            text_foundation_module.text_foundation_workspace_entry_acceptance_gate_report_find(
                entry,
                "gate.text.lexical_trace_fields",
            ),
            gate_report,
        )
        self.assertEqual(
            text_foundation_module.hala_text_foundation_workspace_entry_catalog_find(
                entry,
                "corpus.paper.sections.v1",
            ),
            corpus,
        )
        self.assertEqual(
            text_package_module.text_foundation_workspace_entry_catalog_find(
                entry,
                "corpus.paper.sections.v1",
            ),
            corpus,
        )
        self.assertEqual(
            text_package_module.text_foundation_workspace_entry_runtime_binding_find(
                entry,
                "runtime.error_model",
            ),
            runtime_binding,
        )
        self.assertEqual(
            text_package_module.hala_text_foundation_workspace_entry_dependency_alignment_find(
                entry,
                "relation.foundation.runtime",
            ),
            dependency,
        )
        self.assertEqual(
            text_package_module.hala_text_foundation_workspace_entry_acceptance_gate_report_find(
                entry,
                "gate.text.lexical_trace_fields",
            ),
            gate_report,
        )
        self.assertIsNone(entry.catalog_find("missing.corpus"))
        self.assertIsNone(entry.runtime_binding_find(""))
        self.assertIsNone(entry.task_sheet_find(""))
        self.assertIsNone(text_foundation_module.text_foundation_workspace_entry_catalog_find(None, "missing"))
        self.assertIsNone(
            text_package_module.hala_text_foundation_workspace_entry_acceptance_case_report_find(
                None,
                "missing",
            )
        )
        self.assertIsNone(
            text_foundation_module.text_foundation_workspace_entry_capability_commitment_find(
                None,
                "missing",
            )
        )

    def test_workspace_entry_freezes_metadata_order_drift_and_alias_surface(self) -> None:
        target_catalog_entry = next(
            entry for entry in text_corpus_catalog() if entry.corpus_id == "corpus.research.review.v1"
        )
        original_read_intake_report = text_foundation_module.read_text_intake_report

        def reordered_read_intake_report(path, *, document_id=None):
            report = original_read_intake_report(path, document_id=document_id)
            if document_id == target_catalog_entry.corpus_id:
                self.assertGreaterEqual(len(report.metadata_fields), 2)
                return replace(report, metadata_fields=tuple(reversed(report.metadata_fields)))
            return report

        with mock.patch.object(
            text_foundation_module,
            "read_text_intake_report",
            side_effect=reordered_read_intake_report,
        ):
            canonical_entry = text_foundation_workspace_entry()
            alias_entry = hala_text_foundation_workspace_entry()
            package_canonical_entry = package_text_foundation_workspace_entry()
            package_alias_entry = package_hala_text_foundation_workspace_entry()

        drift_codes = tuple(
            diagnostic.code
            for diagnostic in canonical_entry.diagnostics
            if diagnostic.context.get("corpus_id") == target_catalog_entry.corpus_id
        )

        self.assertIn("HALA_TEXT_WORKSPACE_CATALOG_METADATA_ORDER_DRIFT", drift_codes)
        self.assertNotIn("HALA_TEXT_WORKSPACE_CATALOG_METADATA_MISSING", drift_codes)
        self.assertNotIn("HALA_TEXT_WORKSPACE_CATALOG_METADATA_DRIFT", drift_codes)
        self.assertFalse(canonical_entry.audit_passed)
        self.assertFalse(canonical_entry.passed)
        self.assertEqual(canonical_entry, alias_entry)
        self.assertEqual(canonical_entry, package_canonical_entry)
        self.assertEqual(alias_entry, package_alias_entry)

    def test_workspace_entry_freezes_catalog_encoding_contract(self) -> None:
        original_catalog = text_foundation_module.text_corpus_catalog

        def drifted_catalog():
            entries = list(original_catalog())
            target_index = next(
                index
                for index, catalog_entry in enumerate(entries)
                if catalog_entry.corpus_id == "corpus.research.review.latin1.v1"
            )
            entries[target_index] = replace(
                entries[target_index],
                encoding=text_foundation_module.TextEncodingKind.UTF8,
            )
            return tuple(entries)

        with mock.patch.object(
            text_foundation_module,
            "text_corpus_catalog",
            side_effect=drifted_catalog,
        ):
            entry = text_foundation_workspace_entry()

        matching_diagnostics = tuple(
            diagnostic
            for diagnostic in entry.diagnostics
            if diagnostic.context.get("corpus_id") == "corpus.research.review.latin1.v1"
        )
        drift_codes = tuple(diagnostic.code for diagnostic in matching_diagnostics)
        encoding_pairs = tuple(
            (
                diagnostic.context.get("expected_encoding"),
                diagnostic.context.get("observed_encoding"),
            )
            for diagnostic in matching_diagnostics
            if diagnostic.code == "HALA_TEXT_WORKSPACE_CATALOG_ENCODING_MISMATCH"
        )

        self.assertIn("HALA_TEXT_WORKSPACE_CATALOG_ENCODING_MISMATCH", drift_codes)
        self.assertIn(("utf-8", "latin-1"), encoding_pairs)
        self.assertFalse(entry.audit_passed)
        self.assertFalse(entry.passed)

    def test_workspace_entry_flags_catalog_primary_workflow_lane_drift(self) -> None:
        original_catalog = text_foundation_module.text_corpus_catalog

        def drifted_catalog():
            entries = list(original_catalog())
            target_index = next(
                index
                for index, catalog_entry in enumerate(entries)
                if catalog_entry.corpus_id == "corpus.paper.sections.v1"
            )
            entries[target_index] = replace(
                entries[target_index],
                workflow_id="semantic_modeling_and_knowledge_extraction",
            )
            return tuple(entries)

        with mock.patch.object(
            text_foundation_module,
            "text_corpus_catalog",
            side_effect=drifted_catalog,
        ):
            entry = text_foundation_workspace_entry()

        drift_codes = tuple(
            diagnostic.code
            for diagnostic in entry.diagnostics
            if diagnostic.context.get("corpus_id") == "corpus.paper.sections.v1"
        )

        self.assertIn("HALA_TEXT_WORKSPACE_CATALOG_LANE_MISMATCH", drift_codes)
        self.assertFalse(entry.audit_passed)
        self.assertFalse(entry.passed)

    def test_workspace_entry_flags_catalog_primary_acceptance_case_set_drift(self) -> None:
        original_catalog = text_foundation_module.text_corpus_catalog

        def drifted_catalog():
            entries = list(original_catalog())
            target_index = next(
                index
                for index, catalog_entry in enumerate(entries)
                if catalog_entry.corpus_id == "corpus.paper.sections.v1"
            )
            entries[target_index] = replace(
                entries[target_index],
                acceptance_case_id="txt_research_review_utf8",
            )
            return tuple(entries)

        with mock.patch.object(
            text_foundation_module,
            "text_corpus_catalog",
            side_effect=drifted_catalog,
        ):
            entry = text_foundation_workspace_entry()

        drift_codes = tuple(
            diagnostic.code
            for diagnostic in entry.diagnostics
            if diagnostic.context.get("corpus_id") == "corpus.paper.sections.v1"
        )

        self.assertIn("HALA_TEXT_WORKSPACE_CATALOG_CASESET_MISMATCH", drift_codes)
        self.assertFalse(entry.audit_passed)
        self.assertFalse(entry.passed)

    def test_workspace_entry_freezes_task_template_workflow_routing(self) -> None:
        original_template_assets = text_foundation_module.text_template_assets

        def rerouted_template_assets():
            templates = list(original_template_assets())
            target_index = next(
                index
                for index, template in enumerate(templates)
                if template.template_id == "template.sections.jsonl"
            )
            templates[target_index] = replace(
                templates[target_index],
                workflow_id="semantic_modeling_and_knowledge_extraction",
            )
            return tuple(templates)

        with mock.patch.object(
            text_foundation_module,
            "text_template_assets",
            side_effect=rerouted_template_assets,
        ):
            entry = text_foundation_workspace_entry()

        drift_codes = tuple(
            diagnostic.code
            for diagnostic in entry.diagnostics
            if diagnostic.context.get("template_id") == "template.sections.jsonl"
        )

        self.assertIn("HALA_TEXT_WORKSPACE_TASK_TEMPLATE_WORKFLOW_MISMATCH", drift_codes)
        self.assertFalse(entry.audit_passed)
        self.assertFalse(entry.passed)

    def test_workspace_entry_flags_task_primary_workflow_drift_against_frozen_asset(self) -> None:
        original_tasks = text_foundation_module.literature_parsing_task_sheet

        def drifted_tasks():
            rows = list(original_tasks())
            target_index = next(
                index
                for index, task in enumerate(rows)
                if task.task_id == "task.review.intake.001"
            )
            rows[target_index] = replace(
                rows[target_index],
                workflow_id="terminology_and_structure_parsing",
            )
            return tuple(rows)

        with mock.patch.object(
            text_foundation_module,
            "literature_parsing_task_sheet",
            side_effect=drifted_tasks,
        ):
            entry = text_foundation_workspace_entry()

        drift_codes = tuple(
            diagnostic.code
            for diagnostic in entry.diagnostics
            if diagnostic.context.get("task_id") == "task.review.intake.001"
        )

        self.assertIn("HALA_TEXT_WORKSPACE_TASK_LANE_MISMATCH", drift_codes)
        self.assertFalse(entry.audit_passed)
        self.assertFalse(entry.passed)

    def test_workspace_entry_freezes_task_template_scenario_routing(self) -> None:
        original_template_assets = text_foundation_module.text_template_assets

        def drifted_template_assets():
            templates = list(original_template_assets())
            target_index = next(
                index
                for index, template in enumerate(templates)
                if template.template_id == "template.sections.jsonl"
            )
            templates[target_index] = replace(
                templates[target_index],
                scenario="enterprise_knowledge_base_construction",
            )
            return tuple(templates)

        with mock.patch.object(
            text_foundation_module,
            "text_template_assets",
            side_effect=drifted_template_assets,
        ):
            entry = text_foundation_workspace_entry()

        drift_codes = tuple(
            diagnostic.code
            for diagnostic in entry.diagnostics
            if diagnostic.context.get("template_id") == "template.sections.jsonl"
        )

        self.assertIn("HALA_TEXT_WORKSPACE_TASK_TEMPLATE_SCENARIO_MISMATCH", drift_codes)
        self.assertFalse(entry.audit_passed)
        self.assertFalse(entry.passed)

    def test_workspace_entry_flags_missing_xml_bridge_declaration_on_task(self) -> None:
        original_tasks = text_foundation_module.literature_parsing_task_sheet

        def drifted_tasks():
            rows = list(original_tasks())
            target_index = next(
                index
                for index, task in enumerate(rows)
                if task.task_id == "task.review.jats.validation.001"
            )
            rows[target_index] = replace(rows[target_index], required_bridge_ids=())
            return tuple(rows)

        with mock.patch.object(
            text_foundation_module,
            "literature_parsing_task_sheet",
            side_effect=drifted_tasks,
        ):
            entry = text_foundation_workspace_entry()

        missing_bridge_ids = tuple(
            diagnostic.context.get("missing_bridge_ids")
            for diagnostic in entry.diagnostics
            if diagnostic.code == "HALA_TEXT_WORKSPACE_TASK_BRIDGE_DECLARATION_MISSING"
            and diagnostic.context.get("task_id") == "task.review.jats.validation.001"
        )

        self.assertIn(("bridge.xml_structure_probe",), missing_bridge_ids)
        self.assertFalse(entry.audit_passed)
        self.assertFalse(entry.passed)

    def test_workspace_entry_exposes_failing_gate_ids_when_acceptance_metrics_drift(self) -> None:
        with mock.patch.object(
            text_foundation_module,
            "text_rule_lexical_trace_samples",
            return_value=(),
        ):
            entry = text_foundation_workspace_entry()

        gate_ids = tuple(report.gate_id for report in entry.acceptance_gate_reports if not report.passed)

        self.assertFalse(entry.acceptance_evaluation.passed)
        self.assertEqual(entry.failing_gate_ids, entry.acceptance_evaluation.failing_gate_ids)
        self.assertEqual(tuple(sorted(entry.failing_gate_ids)), tuple(sorted(gate_ids)))
        self.assertIn("gate.text.lexical_trace_fields", entry.failing_gate_ids)
        stage_checklist_gaps = tuple(
            diagnostic.context.get("missing_deliverables")
            for diagnostic in entry.diagnostics
            if diagnostic.code == "HALA_TEXT_STAGE_CHECKLIST_DELIVERABLE_GAP"
            and diagnostic.context.get("checklist_id") == "freeze.acceptance_samples"
        )
        self.assertIn(("rule_lexical_trace_samples",), stage_checklist_gaps)
        self.assertFalse(entry.passed)

    def test_workspace_entry_audits_supplemental_lexical_trace_corpus_links(self) -> None:
        original_traces = text_foundation_module.text_rule_lexical_trace_samples

        def drifted_traces():
            rows = list(original_traces())
            tei_index = next(
                index
                for index, trace in enumerate(rows)
                if trace.trace_id == "corpus.tei.metadata.v1.lexical_trace"
            )
            rows[tei_index] = replace(rows[tei_index], document_id="corpus.tei.metadata.missing")
            return tuple(rows)

        with mock.patch.object(
            text_foundation_module,
            "text_rule_lexical_trace_samples",
            side_effect=drifted_traces,
        ):
            entry = text_foundation_workspace_entry()

        missing_corpus_contexts = tuple(
            diagnostic.context
            for diagnostic in entry.diagnostics
            if diagnostic.code == "HALA_TEXT_WORKSPACE_LEXICAL_CORPUS_MISSING"
        )

        self.assertEqual(entry.failing_gate_ids, ())
        self.assertIn(
            {
                "trace_id": "corpus.tei.metadata.v1.lexical_trace",
                "document_id": "corpus.tei.metadata.missing",
            },
            missing_corpus_contexts,
        )
        self.assertEqual(
            tuple(trace.trace_id for trace in entry.supplemental_lexical_trace_samples),
            ("corpus.tei.metadata.v1.lexical_trace",),
        )
        self.assertFalse(entry.audit_passed)
        self.assertFalse(entry.passed)

    def test_workspace_entry_flags_formal_asset_return_path_stage_mismatch(self) -> None:
        original_return_paths = text_foundation_module.text_formal_asset_return_paths

        def drifted_return_paths():
            rows = list(original_return_paths())
            rows[0] = replace(rows[0], required_stage="promotion_readiness")
            return tuple(rows)

        with mock.patch.object(
            text_foundation_module,
            "text_formal_asset_return_paths",
            side_effect=drifted_return_paths,
        ):
            entry = text_foundation_workspace_entry()

        drift_codes = tuple(
            diagnostic.code
            for diagnostic in entry.diagnostics
            if diagnostic.context.get("required_stage") == "promotion_readiness"
        )

        self.assertIn("HALA_TEXT_WORKSPACE_RETURN_STAGE_MISMATCH", drift_codes)
        self.assertFalse(entry.audit_passed)
        self.assertFalse(entry.passed)

    def test_workspace_entry_flags_external_bridge_plan_missing_diagnostic_code(self) -> None:
        original_bridge_plans = text_foundation_module.text_external_bridge_plans

        def drifted_bridge_plans():
            rows = list(original_bridge_plans())
            rows[0] = replace(rows[0], diagnostic_code=" ")
            return tuple(rows)

        with mock.patch.object(
            text_foundation_module,
            "text_external_bridge_plans",
            side_effect=drifted_bridge_plans,
        ):
            entry = text_foundation_workspace_entry()

        drift_codes = tuple(
            diagnostic.code
            for diagnostic in entry.diagnostics
            if diagnostic.context.get("bridge_id") == "bridge.pdf_import"
        )

        self.assertIn("HALA_TEXT_WORKSPACE_BRIDGE_DIAGNOSTIC_CODE_MISSING", drift_codes)
        self.assertFalse(entry.audit_passed)
        self.assertFalse(entry.passed)

    def test_workspace_entry_flags_external_bridge_plan_missing_fallback_path(self) -> None:
        original_bridge_plans = text_foundation_module.text_external_bridge_plans

        def drifted_bridge_plans():
            rows = list(original_bridge_plans())
            rows[0] = replace(rows[0], fallback_path=" ")
            return tuple(rows)

        with mock.patch.object(
            text_foundation_module,
            "text_external_bridge_plans",
            side_effect=drifted_bridge_plans,
        ):
            entry = text_foundation_workspace_entry()

        matching_diagnostics = tuple(
            diagnostic
            for diagnostic in entry.diagnostics
            if diagnostic.context.get("bridge_id") == "bridge.pdf_import"
        )
        drift_codes = tuple(diagnostic.code for diagnostic in matching_diagnostics)
        missing_fields = tuple(
            diagnostic.context.get("missing_fields")
            for diagnostic in matching_diagnostics
            if diagnostic.code == "HALA_TEXT_WORKSPACE_BRIDGE_EXIT_PLAN_INCOMPLETE"
        )

        self.assertIn("HALA_TEXT_WORKSPACE_BRIDGE_EXIT_PLAN_INCOMPLETE", drift_codes)
        self.assertIn(("fallback_path",), missing_fields)
        self.assertFalse(entry.audit_passed)
        self.assertFalse(entry.passed)

    def test_workspace_entry_flags_formal_asset_return_path_asset_id_drift(self) -> None:
        original_return_paths = text_foundation_module.text_formal_asset_return_paths

        def drifted_return_paths():
            rows = list(original_return_paths())
            rows[0] = replace(rows[0], asset_id="missing.text.workspace.asset")
            return tuple(rows)

        with mock.patch.object(
            text_foundation_module,
            "text_formal_asset_return_paths",
            side_effect=drifted_return_paths,
        ):
            entry = text_foundation_workspace_entry()

        drift_codes = tuple(
            diagnostic.code
            for diagnostic in entry.diagnostics
            if diagnostic.context.get("asset_id") == "missing.text.workspace.asset"
        )

        self.assertIn("HALA_TEXT_WORKSPACE_RETURN_ASSET_MISSING", drift_codes)
        self.assertFalse(entry.audit_passed)
        self.assertFalse(entry.passed)

    def test_workspace_entry_flags_formal_asset_return_path_return_target_contract_drift(self) -> None:
        original_return_paths = text_foundation_module.text_formal_asset_return_paths

        def drifted_return_paths():
            rows = list(original_return_paths())
            rows[0] = replace(rows[0], return_target="term_alias_glossary")
            return tuple(rows)

        with mock.patch.object(
            text_foundation_module,
            "text_formal_asset_return_paths",
            side_effect=drifted_return_paths,
        ):
            entry = text_foundation_workspace_entry()

        matching_diagnostics = tuple(
            diagnostic
            for diagnostic in entry.diagnostics
            if diagnostic.context.get("asset_id") == "text_intake_report"
        )
        drift_codes = tuple(diagnostic.code for diagnostic in matching_diagnostics)
        expected_targets = tuple(
            diagnostic.context.get("expected_return_target")
            for diagnostic in matching_diagnostics
            if diagnostic.code == "HALA_TEXT_WORKSPACE_RETURN_TARGET_CONTRACT_MISMATCH"
        )

        self.assertIn("HALA_TEXT_WORKSPACE_RETURN_TARGET_CONTRACT_MISMATCH", drift_codes)
        self.assertIn("text_intake_report", expected_targets)
        self.assertFalse(entry.audit_passed)
        self.assertFalse(entry.passed)

    def test_workspace_entry_flags_formal_asset_return_path_workflow_contract_drift(self) -> None:
        original_return_paths = text_foundation_module.text_formal_asset_return_paths

        def drifted_return_paths():
            rows = list(original_return_paths())
            rows[0] = replace(rows[0], source_workflows=("semantic_modeling_and_knowledge_extraction",))
            return tuple(rows)

        with mock.patch.object(
            text_foundation_module,
            "text_formal_asset_return_paths",
            side_effect=drifted_return_paths,
        ):
            entry = text_foundation_workspace_entry()

        drift_codes = tuple(
            diagnostic.code
            for diagnostic in entry.diagnostics
            if diagnostic.context.get("source_workflows") == ("semantic_modeling_and_knowledge_extraction",)
        )

        self.assertIn("HALA_TEXT_WORKSPACE_RETURN_WORKFLOW_CONTRACT_MISMATCH", drift_codes)
        self.assertFalse(entry.audit_passed)
        self.assertFalse(entry.passed)

    def test_workspace_entry_flags_missing_formal_asset_return_path_inventory_member(self) -> None:
        original_return_paths = text_foundation_module.text_formal_asset_return_paths

        def drifted_return_paths():
            rows = list(original_return_paths())
            return tuple(rows[1:])

        with mock.patch.object(
            text_foundation_module,
            "text_formal_asset_return_paths",
            side_effect=drifted_return_paths,
        ):
            entry = text_foundation_workspace_entry()

        inventory_diagnostics = tuple(
            diagnostic
            for diagnostic in entry.diagnostics
            if diagnostic.code == "HALA_TEXT_WORKSPACE_RETURN_INVENTORY_MISMATCH"
        )
        observed_asset_ids = tuple(
            diagnostic.context.get("observed_asset_ids")
            for diagnostic in inventory_diagnostics
        )
        expected_asset_ids = tuple(
            diagnostic.context.get("expected_asset_ids")
            for diagnostic in inventory_diagnostics
        )

        self.assertIn(
            (
                "text_corpus_catalog",
                "literature_parsing_task_sheet",
                "term_alias_glossary",
                "entity_relation_sample_set",
            ),
            observed_asset_ids,
        )
        self.assertIn(
            (
                "text_intake_report",
                "text_corpus_catalog",
                "literature_parsing_task_sheet",
                "term_alias_glossary",
                "entity_relation_sample_set",
            ),
            expected_asset_ids,
        )
        self.assertFalse(entry.audit_passed)
        self.assertFalse(entry.passed)

    def test_workspace_entry_flags_formal_asset_return_path_inventory_order_drift(self) -> None:
        original_return_paths = text_foundation_module.text_formal_asset_return_paths

        def drifted_return_paths():
            rows = list(original_return_paths())
            rows[0], rows[1] = rows[1], rows[0]
            return tuple(rows)

        with mock.patch.object(
            text_foundation_module,
            "text_formal_asset_return_paths",
            side_effect=drifted_return_paths,
        ):
            entry = text_foundation_workspace_entry()

        observed_asset_orders = tuple(
            diagnostic.context.get("observed_asset_ids")
            for diagnostic in entry.diagnostics
            if diagnostic.code == "HALA_TEXT_WORKSPACE_RETURN_INVENTORY_MISMATCH"
        )

        self.assertIn(
            (
                "text_corpus_catalog",
                "text_intake_report",
                "literature_parsing_task_sheet",
                "term_alias_glossary",
                "entity_relation_sample_set",
            ),
            observed_asset_orders,
        )
        self.assertFalse(entry.audit_passed)
        self.assertFalse(entry.passed)

    def test_workspace_entry_flags_stage_checklist_unknown_deliverable_surface(self) -> None:
        original_stage_checklist = text_foundation_module.text_stage_checklist

        def drifted_stage_checklist():
            rows = list(original_stage_checklist())
            rows[0] = replace(
                rows[0],
                deliverables=rows[0].deliverables + ("unknown.freeze.surface",),
            )
            return tuple(rows)

        with mock.patch.object(
            text_foundation_module,
            "text_stage_checklist",
            side_effect=drifted_stage_checklist,
        ):
            entry = text_foundation_workspace_entry()

        unknown_deliverables = tuple(
            diagnostic.context.get("deliverables")
            for diagnostic in entry.diagnostics
            if diagnostic.code == "HALA_TEXT_STAGE_CHECKLIST_DELIVERABLE_UNKNOWN"
            and diagnostic.context.get("checklist_id") == "freeze.object_semantics"
        )

        self.assertIn(("unknown.freeze.surface",), unknown_deliverables)
        self.assertFalse(entry.audit_passed)
        self.assertFalse(entry.passed)


if __name__ == "__main__":
    unittest.main()
