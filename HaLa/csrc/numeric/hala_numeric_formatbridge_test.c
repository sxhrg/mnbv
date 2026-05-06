#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "../include/hala_formatbridge.h"
#include "../include/hala_float_model.h"
#include "../include/hala_multiprecision.h"
#include "../tests/hala_test.h"

#include <stdio.h>
#include <string.h>

#define ASSERT_MATRIX_NEAR(actual, expected, count) do { \
    for (int32_t hala_matrix_i = 0; hala_matrix_i < (count); ++hala_matrix_i) { \
        ASSERT_NEAR((actual)[hala_matrix_i], (expected)[hala_matrix_i], 1e-12); \
    } \
} while (0)

static int s_read_text_file(const char* path, char* buf, size_t cap) {
    FILE* fp = NULL;
    size_t nread = 0u;

    if (!path || !buf || cap < 2u) {
        return 0;
    }
    fp = fopen(path, "rb");
    if (!fp) {
        buf[0] = '\0';
        return 0;
    }
    nread = fread(buf, 1u, cap - 1u, fp);
    buf[nread] = '\0';
    fclose(fp);
    if (nread == cap - 1u) {
        return 0;
    }
    return 1;
}

TEST(csv_roundtrip_with_probe) {
    const double data[] = {
        1.25, -2.5, 3.75,
        4.0, 5.5, -6.25
    };
    double restored[6] = {0.0};
    char text[512];
    int32_t rows = -1;
    int32_t cols = -1;
    int32_t written = 0;

    ASSERT_EQ(hala_fmt_write_csv(data, 2, 3, text, (int32_t)sizeof(text), &written), HALA_OK);
    ASSERT_TRUE(written > 0);
    ASSERT_EQ(hala_fmt_probe_csv_shape(text, &rows, &cols), HALA_OK);
    ASSERT_EQ(rows, 2);
    ASSERT_EQ(cols, 3);
    ASSERT_EQ(hala_fmt_read_csv(text, restored, rows, cols), HALA_OK);
    ASSERT_MATRIX_NEAR(restored, data, 6);
    PASS();
}

TEST(tsv_roundtrip_with_probe) {
    const double data[] = {
        -1.0, 2.0,
        3.125, 4.5,
        -5.75, 6.875
    };
    double restored[6] = {0.0};
    char text[512];
    int32_t rows = -1;
    int32_t cols = -1;
    int32_t written = 0;

    ASSERT_EQ(hala_fmt_write_tsv(data, 3, 2, text, (int32_t)sizeof(text), &written), HALA_OK);
    ASSERT_TRUE(written > 0);
    ASSERT_EQ(hala_fmt_probe_tsv_shape(text, &rows, &cols), HALA_OK);
    ASSERT_EQ(rows, 3);
    ASSERT_EQ(cols, 2);
    ASSERT_EQ(hala_fmt_read_tsv(text, restored, rows, cols), HALA_OK);
    ASSERT_MATRIX_NEAR(restored, data, 6);
    PASS();
}

TEST(header_and_comments_are_roundtrippable) {
    static const char text[] =
        "\xEF\xBB\xBF# HaLa numeric data\r\n"
        "# rows: 2\r\n"
        "# cols: 2\r\n"
        "# label: demo case\r\n"
        "\r\n"
        " 1.0 , 2.5 \r\n"
        "# ignored comment\r\n"
        " 3.5 , 4.75 \r\n";
    const double expected[] = {1.0, 2.5, 3.5, 4.75};
    double restored[4] = {0.0};
    char label[64];
    int32_t rows = -1;
    int32_t cols = -1;

    ASSERT_EQ(hala_fmt_parse_header(text, &rows, &cols, label, (int32_t)sizeof(label)), HALA_OK);
    ASSERT_EQ(rows, 2);
    ASSERT_EQ(cols, 2);
    ASSERT_TRUE(strcmp(label, "demo case") == 0);
    ASSERT_EQ(hala_fmt_probe_csv_shape(text, &rows, &cols), HALA_OK);
    ASSERT_EQ(rows, 2);
    ASSERT_EQ(cols, 2);
    ASSERT_EQ(hala_fmt_read_csv(text, restored, 2, 2), HALA_OK);
    ASSERT_MATRIX_NEAR(restored, expected, 4);
    PASS();
}

TEST(empty_text_is_empty_matrix) {
    int32_t rows = -1;
    int32_t cols = -1;

    ASSERT_EQ(hala_fmt_probe_csv_shape("", &rows, &cols), HALA_OK);
    ASSERT_EQ(rows, 0);
    ASSERT_EQ(cols, 0);
    ASSERT_EQ(hala_fmt_read_csv("", NULL, 0, 0), HALA_OK);
    ASSERT_EQ(hala_fmt_probe_tsv_shape("\r\n# only comment\r\n", &rows, &cols), HALA_OK);
    ASSERT_EQ(rows, 0);
    ASSERT_EQ(cols, 0);
    PASS();
}

TEST(error_paths) {
    static const char ragged_csv[] = "1,2\n3\n";
    static const char invalid_csv[] = "1,2\n3,abc\n";
    static const char tsv_with_empty_field[] = "1\t\t2\n";
    static const char header_missing_shape[] = "# label: missing shape\n";
    double out[4] = {0.0};
    int32_t rows = 0;
    int32_t cols = 0;

    ASSERT_EQ(hala_fmt_probe_csv_shape(NULL, &rows, &cols), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_fmt_probe_csv_shape(ragged_csv, &rows, &cols), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_fmt_read_csv(invalid_csv, out, 2, 2), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_fmt_read_csv("1,2\n3,4\n", out, 1, 2), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_fmt_probe_tsv_shape(tsv_with_empty_field, &rows, &cols), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_fmt_parse_header(header_missing_shape, &rows, &cols, NULL, 0), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_fmt_parse_header("# rows: 1\n# cols: 1\n# label: x\n", &rows, &cols, NULL, 0), HALA_OK);
    ASSERT_EQ(hala_fmt_read_csv("1,2\n", NULL, 1, 2), HALA_ERR_NULL_PTR);
    PASS();
}

TEST(multiprecision_result_pack_roundtrip_preserves_formal_objects) {
    hala_mp_session_t session;
    hala_mp_trusted_result_t trusted;
    hala_fmt_multiprecision_pack_t pack;
    hala_fmt_multiprecision_pack_t restored;
    char text[8192];
    int32_t written = 0;

    ASSERT_EQ(hala_mp_session_init(&session, HALA_MP_PREC_F64, HALA_MP_PROMOTE_ALWAYS), HALA_OK);
    ASSERT_EQ(hala_mp_session_promote(&session, "loss_of_digits"), HALA_MP_PREC_DD);
    ASSERT_EQ(hala_mp_session_promote(&session, "ill_conditioned"), HALA_MP_PREC_QD);
    ASSERT_EQ(hala_mp_session_demote(&session, "stabilized"), HALA_MP_PREC_DD);

    trusted = hala_mp_trusted_from_dd(hala_mp_dd_pi(), 1.0e-20);
    ASSERT_EQ(hala_mp_trusted_verify(&trusted, hala_mp_dd_pi()), HALA_OK);

    ASSERT_EQ(hala_fmt_multiprecision_pack_from_parts(&pack, &session, &trusted, "batch-demo"), HALA_OK);
    ASSERT_EQ(hala_fmt_write_multiprecision_pack(&pack, text, (int32_t)sizeof(text), &written), HALA_OK);
    ASSERT_TRUE(written > 0);
    ASSERT_TRUE(strstr(text, "pack_id: multiprecision_result_object_pack") != NULL);
    ASSERT_TRUE(strstr(text, "schema_version: 1") != NULL);
    ASSERT_TRUE(strstr(text, "version_tag: hala.numeric.multiprecision.foundation.v1") != NULL);
    ASSERT_TRUE(strstr(text, "asset_bundle: project_package.multiprecision_foundation") != NULL);
    ASSERT_TRUE(strstr(text, "encoding: utf-8") != NULL);
    ASSERT_TRUE(strstr(text, "unit: dimensionless") != NULL);
    ASSERT_TRUE(strstr(text, "declared_precision: DD") != NULL);
    ASSERT_TRUE(strstr(text, "route.multiprecision_session_summary: hala://project/numeric/multiprecision/result-pack/multiprecision_session_summary") != NULL);
    ASSERT_TRUE(strstr(text, "route.precision_switch_trace_archive: hala://project/numeric/multiprecision/result-pack/precision_switch_trace_archive") != NULL);
    ASSERT_TRUE(strstr(text, "route.promotion_strategy_card_record: hala://project/numeric/multiprecision/result-pack/promotion_strategy_card_record") != NULL);
    ASSERT_TRUE(strstr(text, "route.trusted_result_archive: hala://project/numeric/multiprecision/result-pack/trusted_result_archive") != NULL);
    ASSERT_TRUE(strstr(text, "trace.0.reason: loss_of_digits") != NULL);
    ASSERT_TRUE(strstr(text, "trace.2.reason: stabilized") != NULL);

    ASSERT_EQ(hala_fmt_read_multiprecision_pack(text, &restored), HALA_OK);
    ASSERT_EQ(restored.schema_version, 1);
    ASSERT_TRUE(strcmp(restored.pack_id, "multiprecision_result_object_pack") == 0);
    ASSERT_TRUE(strcmp(restored.version_tag, "hala.numeric.multiprecision.foundation.v1") == 0);
    ASSERT_TRUE(strcmp(restored.asset_bundle, "project_package.multiprecision_foundation") == 0);
    ASSERT_TRUE(strcmp(restored.label, "batch-demo") == 0);
    ASSERT_TRUE(strcmp(restored.encoding, "utf-8") == 0);
    ASSERT_TRUE(strcmp(restored.unit, "dimensionless") == 0);
    ASSERT_TRUE(restored.package_timestamp_ns > 0u);
    ASSERT_EQ(restored.declared_precision, HALA_MP_PREC_DD);
    ASSERT_TRUE(strcmp(restored.session_route,
                       "hala://project/numeric/multiprecision/result-pack/multiprecision_session_summary") == 0);
    ASSERT_TRUE(strcmp(restored.trace_route,
                       "hala://project/numeric/multiprecision/result-pack/precision_switch_trace_archive") == 0);
    ASSERT_TRUE(strcmp(restored.promotion_route,
                       "hala://project/numeric/multiprecision/result-pack/promotion_strategy_card_record") == 0);
    ASSERT_TRUE(strcmp(restored.trusted_route,
                       "hala://project/numeric/multiprecision/result-pack/trusted_result_archive") == 0);
    ASSERT_EQ(restored.session.active_prec, HALA_MP_PREC_DD);
    ASSERT_EQ(restored.session.operation_count, 3);
    ASSERT_EQ(restored.session.promote.policy, HALA_MP_PROMOTE_ALWAYS);
    ASSERT_EQ(restored.session.promote.promotions_done, 2);
    ASSERT_EQ(restored.session.promote.demotions_done, 1);
    ASSERT_EQ(restored.session.trace.count, 3);
    ASSERT_EQ(restored.session.trace.current_prec, HALA_MP_PREC_DD);
    ASSERT_TRUE(restored.session.trace.events[0].timestamp_ns > 0u);
    ASSERT_EQ(restored.session.trace.events[0].timestamp_ns, session.trace.events[0].timestamp_ns);
    ASSERT_EQ(restored.session.trace.events[1].timestamp_ns, session.trace.events[1].timestamp_ns);
    ASSERT_EQ(restored.session.trace.events[2].timestamp_ns, session.trace.events[2].timestamp_ns);
    ASSERT_TRUE(strcmp(restored.session.trace.events[0].reason, "loss_of_digits") == 0);
    ASSERT_TRUE(strcmp(restored.session.trace.events[1].reason, "ill_conditioned") == 0);
    ASSERT_TRUE(strcmp(restored.session.trace.events[2].reason, "stabilized") == 0);
    ASSERT_EQ(restored.trusted.computed_at, HALA_MP_PREC_DD);
    ASSERT_EQ(restored.trusted.verified, 1);
    ASSERT_TRUE(restored.trusted.reliable_digits >= 15);
    ASSERT_NEAR(restored.trusted.value_f64, trusted.value_f64, 1e-30);
    ASSERT_NEAR(restored.trusted.value_dd.hi, trusted.value_dd.hi, 1e-30);
    ASSERT_NEAR(restored.trusted.value_dd.lo, trusted.value_dd.lo, 1e-30);
    ASSERT_NEAR(restored.trusted.estimated_error, trusted.estimated_error, 1e-30);
    PASS();
}

TEST(multiprecision_result_pack_error_paths_are_rejected) {
    hala_fmt_multiprecision_pack_t pack;
    hala_mp_session_t session;
    hala_mp_trusted_result_t trusted;
    char text[128];
    int32_t written = 0;
    static const char invalid_pack_id_text[] =
        "pack_id: wrong\n"
        "schema_version: 1\n"
        "version_tag: hala.numeric.multiprecision.foundation.v1\n"
        "asset_bundle: project_package.multiprecision_foundation\n"
        "label: demo\n"
        "encoding: utf-8\n"
        "unit: dimensionless\n"
        "package_timestamp_ns: 12\n"
        "declared_precision: F64\n"
        "route.multiprecision_session_summary: hala://project/numeric/multiprecision/result-pack/multiprecision_session_summary\n"
        "route.precision_switch_trace_archive: hala://project/numeric/multiprecision/result-pack/precision_switch_trace_archive\n"
        "route.promotion_strategy_card_record: hala://project/numeric/multiprecision/result-pack/promotion_strategy_card_record\n"
        "route.trusted_result_archive: hala://project/numeric/multiprecision/result-pack/trusted_result_archive\n"
        "session.active_prec: F64\n"
        "session.operation_count: 0\n"
        "promote.policy: NEVER\n"
        "promote.max_prec: ARB\n"
        "promote.loss_threshold: 5\n"
        "promote.condition_threshold: 1e8\n"
        "promote.promotions_done: 0\n"
        "promote.demotions_done: 0\n"
        "trace.count: 0\n"
        "trace.current_prec: F64\n"
        "trusted.value_f64: 0\n"
        "trusted.value_dd_hi: 0\n"
        "trusted.value_dd_lo: 0\n"
        "trusted.computed_at: F64\n"
        "trusted.estimated_error: 0\n"
        "trusted.reliable_digits: 0\n"
        "trusted.verified: 0\n";
    static const char missing_trace_field_text[] =
        "pack_id: multiprecision_result_object_pack\n"
        "schema_version: 1\n"
        "version_tag: hala.numeric.multiprecision.foundation.v1\n"
        "asset_bundle: project_package.multiprecision_foundation\n"
        "label: demo\n"
        "encoding: utf-8\n"
        "unit: dimensionless\n"
        "package_timestamp_ns: 12\n"
        "declared_precision: DD\n"
        "route.multiprecision_session_summary: hala://project/numeric/multiprecision/result-pack/multiprecision_session_summary\n"
        "route.precision_switch_trace_archive: hala://project/numeric/multiprecision/result-pack/precision_switch_trace_archive\n"
        "route.promotion_strategy_card_record: hala://project/numeric/multiprecision/result-pack/promotion_strategy_card_record\n"
        "route.trusted_result_archive: hala://project/numeric/multiprecision/result-pack/trusted_result_archive\n"
        "session.active_prec: DD\n"
        "session.operation_count: 1\n"
        "promote.policy: ALWAYS\n"
        "promote.max_prec: ARB\n"
        "promote.loss_threshold: 5\n"
        "promote.condition_threshold: 1e8\n"
        "promote.promotions_done: 1\n"
        "promote.demotions_done: 0\n"
        "trace.count: 1\n"
        "trace.current_prec: DD\n"
        "trace.0.from: F64\n"
        "trace.0.to: DD\n"
        "trace.0.reason: loss_of_digits\n"
        "trusted.value_f64: 1\n"
        "trusted.value_dd_hi: 1\n"
        "trusted.value_dd_lo: 0\n"
        "trusted.computed_at: DD\n"
        "trusted.estimated_error: 0\n"
        "trusted.reliable_digits: 15\n"
        "trusted.verified: 1\n";

    ASSERT_EQ(hala_fmt_multiprecision_pack_init(NULL), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_fmt_write_multiprecision_pack(NULL, text, (int32_t)sizeof(text), &written), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_fmt_read_multiprecision_pack(NULL, &pack), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_fmt_read_multiprecision_pack(invalid_pack_id_text, &pack), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_fmt_read_multiprecision_pack(missing_trace_field_text, &pack), HALA_ERR_INVALID_ARG);

    ASSERT_EQ(hala_mp_session_init(&session, HALA_MP_PREC_F64, HALA_MP_PROMOTE_ALWAYS), HALA_OK);
    trusted = hala_mp_trusted_from_f64(1.0, 0.0);
    ASSERT_EQ(hala_fmt_multiprecision_pack_from_parts(&pack, &session, &trusted,
              "this-label-is-deliberately-longer-than-the-pack-capacity-and-must-fail"),
              HALA_ERR_INVALID_ARG);
    PASS();
}

TEST(interval_result_pack_roundtrip_preserves_formal_objects) {
    hala_iv_t before = hala_iv_from_bounds(1.0, 2.0);
    hala_iv_t after = hala_iv_from_bounds(1.25, 1.5);
    hala_iv_bound_evidence_t evidence;
    hala_iv_contraction_log_t log;
    hala_iv_assertion_t assertion;
    hala_fmt_interval_pack_t pack;
    hala_fmt_interval_pack_t restored;
    char text[8192];
    int32_t written = 0;

    ASSERT_EQ(hala_iv_bound_evidence(after, "newton_seed", &evidence), HALA_OK);
    ASSERT_EQ(hala_iv_contraction_log_init(&log), HALA_OK);
    ASSERT_EQ(hala_iv_contraction_record(&log, before, after, "newton", 1u), HALA_OK);
    assertion = hala_iv_assert_bounded(after, 0.5, "width under threshold");

    ASSERT_EQ(hala_fmt_interval_pack_from_parts(&pack, &after, &evidence, &log, &assertion, "interval-demo"),
              HALA_OK);
    ASSERT_EQ(hala_fmt_write_interval_pack(&pack, text, (int32_t)sizeof(text), &written), HALA_OK);
    ASSERT_TRUE(written > 0);
    ASSERT_TRUE(strstr(text, "pack_id: interval_result_object_pack") != NULL);
    ASSERT_TRUE(strstr(text, "version_tag: hala.numeric.interval.foundation.v1") != NULL);
    ASSERT_TRUE(strstr(text, "asset_bundle: project_package.interval_foundation") != NULL);
    ASSERT_TRUE(strstr(text, "declared_precision: F64") != NULL);
    ASSERT_TRUE(strstr(text, "route.interval_object: hala://data/numeric/interval/result-pack/interval_object") != NULL);
    ASSERT_TRUE(strstr(text, "contractions.0.method: newton") != NULL);
    ASSERT_TRUE(strstr(text, "assertion.description: width under threshold") != NULL);

    ASSERT_EQ(hala_fmt_read_interval_pack(text, &restored), HALA_OK);
    ASSERT_EQ(restored.schema_version, 1);
    ASSERT_TRUE(strcmp(restored.pack_id, "interval_result_object_pack") == 0);
    ASSERT_TRUE(strcmp(restored.version_tag, "hala.numeric.interval.foundation.v1") == 0);
    ASSERT_TRUE(strcmp(restored.asset_bundle, "project_package.interval_foundation") == 0);
    ASSERT_TRUE(strcmp(restored.label, "interval-demo") == 0);
    ASSERT_TRUE(strcmp(restored.encoding, "utf-8") == 0);
    ASSERT_TRUE(strcmp(restored.unit, "dimensionless") == 0);
    ASSERT_TRUE(strcmp(restored.declared_precision, "F64") == 0);
    ASSERT_TRUE(restored.package_timestamp_ns > 0u);
    ASSERT_TRUE(strcmp(restored.interval_route, "hala://data/numeric/interval/result-pack/interval_object") == 0);
    ASSERT_TRUE(strcmp(restored.evidence_route, "hala://data/numeric/interval/result-pack/bounding_error_evidence") == 0);
    ASSERT_TRUE(strcmp(restored.contraction_route, "hala://data/numeric/interval/result-pack/range_contraction_record") == 0);
    ASSERT_TRUE(strcmp(restored.assertion_route, "hala://data/numeric/interval/result-pack/trusted_assertion_card") == 0);
    ASSERT_EQ(restored.interval_class, HALA_IV_PROPER);
    ASSERT_NEAR(restored.interval.lo, after.lo, 0.0);
    ASSERT_NEAR(restored.interval.hi, after.hi, 0.0);
    ASSERT_NEAR(restored.evidence.interval.lo, after.lo, 0.0);
    ASSERT_NEAR(restored.evidence.interval.hi, after.hi, 0.0);
    ASSERT_NEAR(restored.evidence.width, evidence.width, 0.0);
    ASSERT_NEAR(restored.evidence.midpoint, evidence.midpoint, 0.0);
    ASSERT_NEAR(restored.evidence.radius, evidence.radius, 0.0);
    ASSERT_NEAR(restored.evidence.relative_width, evidence.relative_width, 0.0);
    ASSERT_TRUE(strcmp(restored.evidence.source, "newton_seed") == 0);
    ASSERT_EQ(restored.contraction_log.count, 1u);
    ASSERT_NEAR(restored.contraction_log.items[0].before.lo, before.lo, 0.0);
    ASSERT_NEAR(restored.contraction_log.items[0].before.hi, before.hi, 0.0);
    ASSERT_NEAR(restored.contraction_log.items[0].after.lo, after.lo, 0.0);
    ASSERT_NEAR(restored.contraction_log.items[0].after.hi, after.hi, 0.0);
    ASSERT_NEAR(restored.contraction_log.items[0].contraction_ratio, 0.25, 1e-12);
    ASSERT_TRUE(strcmp(restored.contraction_log.items[0].method, "newton") == 0);
    ASSERT_EQ(restored.contraction_log.items[0].iteration, 1u);
    ASSERT_EQ(restored.assertion.type, HALA_IV_ASSERT_BOUNDED);
    ASSERT_NEAR(restored.assertion.interval.lo, after.lo, 0.0);
    ASSERT_NEAR(restored.assertion.interval.hi, after.hi, 0.0);
    ASSERT_NEAR(restored.assertion.threshold, 0.5, 0.0);
    ASSERT_EQ(restored.assertion.passed, 1);
    ASSERT_TRUE(strcmp(restored.assertion.description, "width under threshold") == 0);
    PASS();
}

TEST(interval_result_pack_error_paths_are_rejected) {
    hala_iv_t interval = hala_iv_from_bounds(1.25, 1.5);
    hala_iv_bound_evidence_t evidence;
    hala_iv_contraction_log_t log;
    hala_iv_assertion_t assertion;
    hala_fmt_interval_pack_t pack;
    static const char invalid_pack_id_text[] =
        "pack_id: wrong\n"
        "schema_version: 1\n"
        "version_tag: hala.numeric.interval.foundation.v1\n"
        "asset_bundle: project_package.interval_foundation\n"
        "label: broken\n"
        "encoding: utf-8\n"
        "unit: dimensionless\n"
        "declared_precision: F64\n"
        "package_timestamp_ns: 11\n"
        "route.interval_object: hala://data/numeric/interval/result-pack/interval_object\n"
        "route.bounding_error_evidence: hala://data/numeric/interval/result-pack/bounding_error_evidence\n"
        "route.range_contraction_record: hala://data/numeric/interval/result-pack/range_contraction_record\n"
        "route.trusted_assertion_card: hala://data/numeric/interval/result-pack/trusted_assertion_card\n"
        "interval.lo: 1.25\n"
        "interval.hi: 1.5\n"
        "interval.class: PROPER\n"
        "evidence.interval.lo: 1.25\n"
        "evidence.interval.hi: 1.5\n"
        "evidence.width: 0.25\n"
        "evidence.midpoint: 1.375\n"
        "evidence.radius: 0.125\n"
        "evidence.relative_width: 0.18181818181818182\n"
        "evidence.source: seed\n"
        "contractions.count: 0\n"
        "assertion.type: BOUNDED\n"
        "assertion.interval.lo: 1.25\n"
        "assertion.interval.hi: 1.5\n"
        "assertion.test_value: 0\n"
        "assertion.threshold: 0.5\n"
        "assertion.passed: 1\n"
        "assertion.description: ok\n";
    static const char missing_contraction_field_text[] =
        "pack_id: interval_result_object_pack\n"
        "schema_version: 1\n"
        "version_tag: hala.numeric.interval.foundation.v1\n"
        "asset_bundle: project_package.interval_foundation\n"
        "label: broken\n"
        "encoding: utf-8\n"
        "unit: dimensionless\n"
        "declared_precision: F64\n"
        "package_timestamp_ns: 11\n"
        "route.interval_object: hala://data/numeric/interval/result-pack/interval_object\n"
        "route.bounding_error_evidence: hala://data/numeric/interval/result-pack/bounding_error_evidence\n"
        "route.range_contraction_record: hala://data/numeric/interval/result-pack/range_contraction_record\n"
        "route.trusted_assertion_card: hala://data/numeric/interval/result-pack/trusted_assertion_card\n"
        "interval.lo: 1.25\n"
        "interval.hi: 1.5\n"
        "interval.class: PROPER\n"
        "evidence.interval.lo: 1.25\n"
        "evidence.interval.hi: 1.5\n"
        "evidence.width: 0.25\n"
        "evidence.midpoint: 1.375\n"
        "evidence.radius: 0.125\n"
        "evidence.relative_width: 0.18181818181818182\n"
        "evidence.source: seed\n"
        "contractions.count: 1\n"
        "contractions.0.before.lo: 1\n"
        "contractions.0.before.hi: 2\n"
        "contractions.0.after.lo: 1.25\n"
        "contractions.0.after.hi: 1.5\n"
        "contractions.0.ratio: 0.25\n"
        "contractions.0.iteration: 1\n"
        "assertion.type: BOUNDED\n"
        "assertion.interval.lo: 1.25\n"
        "assertion.interval.hi: 1.5\n"
        "assertion.test_value: 0\n"
        "assertion.threshold: 0.5\n"
        "assertion.passed: 1\n"
        "assertion.description: ok\n";

    ASSERT_EQ(hala_iv_bound_evidence(interval, "seed", &evidence), HALA_OK);
    ASSERT_EQ(hala_iv_contraction_log_init(&log), HALA_OK);
    assertion = hala_iv_assert_bounded(interval, 0.5, "ok");

    ASSERT_EQ(hala_fmt_interval_pack_init(NULL), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_fmt_read_interval_pack(NULL, &pack), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_fmt_read_interval_pack(invalid_pack_id_text, &pack), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_fmt_read_interval_pack(missing_contraction_field_text, &pack), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_fmt_interval_pack_from_parts(&pack, &interval, &evidence, &log, &assertion,
              "this-label-is-deliberately-longer-than-the-interval-pack-capacity-and-must-fail"),
              HALA_ERR_INVALID_ARG);
    PASS();
}

TEST(float_model_result_pack_roundtrip_preserves_formal_objects) {
    hala_fp_precision_family_t family;
    hala_fp_round_snapshot_t baseline;
    hala_fp_round_snapshot_t snapshot;
    hala_fp_exception_flags_t flags;
    hala_fp_reference_compare_t compare;
    hala_fmt_float_model_pack_t pack;
    hala_fmt_float_model_pack_t restored;
    char text[16384];
    int32_t written = 0;

    ASSERT_EQ(hala_fp_get_family_f64(&family), HALA_OK);
    ASSERT_EQ(hala_fp_save_round_snapshot(&baseline), HALA_OK);
    ASSERT_EQ(hala_fp_set_round_mode(HALA_FP_ROUND_TOWARD_ZERO), HALA_OK);
    ASSERT_EQ(hala_fp_save_round_snapshot(&snapshot), HALA_OK);
    ASSERT_EQ(hala_fp_restore_round_snapshot(&baseline), HALA_OK);

    ASSERT_EQ(hala_fp_clear_exceptions(HALA_FP_EXC_ALL), HALA_OK);
    ASSERT_EQ(hala_fp_raise_exception(HALA_FP_EXC_OVERFLOW, 42.0, "float_model.asset.overflow"), HALA_OK);
    ASSERT_EQ(hala_fp_get_exception_flags(&flags), HALA_OK);
    ASSERT_EQ(hala_fp_reference_compare(1.4142135623730951, sqrt(2.0), 1e-15, 1e-15, 4, &compare), HALA_OK);

    ASSERT_EQ(hala_fmt_float_model_pack_from_parts(&pack, &family, &snapshot, &flags, &compare, "float-demo"),
              HALA_OK);
    ASSERT_EQ(hala_fmt_write_float_model_pack(&pack, text, (int32_t)sizeof(text), &written), HALA_OK);
    ASSERT_TRUE(written > 0);
    ASSERT_TRUE(strstr(text, "pack_id: float_model_result_object_pack") != NULL);
    ASSERT_TRUE(strstr(text, "version_tag: hala.numeric.float_model.foundation.v1") != NULL);
    ASSERT_TRUE(strstr(text, "asset_bundle: workspace_entry.numeric_float_model") != NULL);
    ASSERT_TRUE(strstr(text, "precision.object_id: precision_family_declaration") != NULL);
    ASSERT_TRUE(strstr(text, "precision.project_route: hala://project/numeric/float-model-assets/precision_family_declaration") != NULL);
    ASSERT_TRUE(strstr(text, "route.precision_family_declaration: hala://project/numeric/float-model-assets/precision_family_declaration") != NULL);
    ASSERT_TRUE(strstr(text, "rounding.object_id: rounding_mode_snapshot") != NULL);
    ASSERT_TRUE(strstr(text, "rounding.project_route: hala://project/numeric/float-model-assets/rounding_mode_snapshot") != NULL);
    ASSERT_TRUE(strstr(text, "rounding.thread_local: 1") != NULL);
    ASSERT_TRUE(strstr(text, "exception.project_route: hala://project/numeric/float-model-assets/exception_flag_record") != NULL);
    ASSERT_TRUE(strstr(text, "route.reference_comparison_archive: hala://project/numeric/float-model-assets/reference_comparison_archive") != NULL);
    ASSERT_TRUE(strstr(text, "reference.project_route: hala://project/numeric/float-model-assets/reference_comparison_archive") != NULL);
    ASSERT_TRUE(strstr(text, "reference.archive.object_id: reference_comparison_archive") != NULL);
    ASSERT_TRUE(strstr(text, "precision.name: float64") != NULL);
    ASSERT_TRUE(strstr(text, "rounding.current_mode: toward_zero") != NULL);
    ASSERT_TRUE(strstr(text, "exceptions.overflow.first_trigger_loc: float_model.asset.overflow") != NULL);
    ASSERT_TRUE(strstr(text, "exception.archive.overflow.first_trigger_location: float_model.asset.overflow") != NULL);
    ASSERT_TRUE(strstr(text, "reference.archive.comparison.passed: 1") != NULL);
    ASSERT_TRUE(strstr(text, "reference.archive.comparison.interpretation: comparison passes only when abs, rel, and ulp gates all pass") != NULL);

    ASSERT_EQ(hala_fmt_read_float_model_pack(text, &restored), HALA_OK);
    ASSERT_EQ(restored.schema_version, 1);
    ASSERT_TRUE(strcmp(restored.pack_id, "float_model_result_object_pack") == 0);
    ASSERT_TRUE(strcmp(restored.version_tag, "hala.numeric.float_model.foundation.v1") == 0);
    ASSERT_TRUE(strcmp(restored.asset_bundle, "workspace_entry.numeric_float_model") == 0);
    ASSERT_TRUE(strcmp(restored.label, "float-demo") == 0);
    ASSERT_TRUE(strcmp(restored.encoding, "utf-8") == 0);
    ASSERT_TRUE(strcmp(restored.unit, "dimensionless") == 0);
    ASSERT_TRUE(restored.package_timestamp_ns > 0u);
    ASSERT_TRUE(strcmp(restored.precision_route, "hala://project/numeric/float-model-assets/precision_family_declaration") == 0);
    ASSERT_TRUE(strcmp(restored.rounding_route, "hala://project/numeric/float-model-assets/rounding_mode_snapshot") == 0);
    ASSERT_TRUE(strcmp(restored.exception_route, "hala://project/numeric/float-model-assets/exception_flag_record") == 0);
    ASSERT_TRUE(strcmp(restored.comparison_route, "hala://project/numeric/float-model-assets/reference_comparison_archive") == 0);
    ASSERT_TRUE(strcmp(restored.precision_family.name, "float64") == 0);
    ASSERT_EQ(restored.precision_family.total_bits, 64);
    ASSERT_EQ(restored.rounding_snapshot.current_mode, HALA_FP_ROUND_TOWARD_ZERO);
    ASSERT_EQ(restored.rounding_snapshot.previous_mode, baseline.current_mode);
    ASSERT_TRUE(restored.rounding_snapshot.timestamp_ns > 0u);
    ASSERT_TRUE(restored.exception_flags.active_flags & HALA_FP_EXC_OVERFLOW);
    ASSERT_EQ_I64(restored.exception_flags.overflow.trigger_count, 1);
    ASSERT_TRUE(strcmp(restored.exception_flags.overflow.first_trigger_loc, "float_model.asset.overflow") == 0);
    ASSERT_TRUE(restored.reference_compare.within_abs_tol);
    ASSERT_TRUE(restored.reference_compare.within_rel_tol);
    ASSERT_TRUE(restored.reference_compare.within_ulp_tol);
    PASS();
}

TEST(float_model_result_pack_error_paths_are_rejected) {
    hala_fp_precision_family_t family;
    hala_fp_round_snapshot_t snapshot;
    hala_fp_exception_flags_t flags;
    hala_fp_reference_compare_t compare;
    hala_fmt_float_model_pack_t pack;
    char text[16384];
    char broken[16384];
    int32_t written = 0;
    char* field = NULL;
    char* line_end = NULL;

    ASSERT_EQ(hala_fp_get_family_f64(&family), HALA_OK);
    ASSERT_EQ(hala_fp_save_round_snapshot(&snapshot), HALA_OK);
    ASSERT_EQ(hala_fp_clear_exceptions(HALA_FP_EXC_ALL), HALA_OK);
    ASSERT_EQ(hala_fp_raise_exception(HALA_FP_EXC_OVERFLOW, 42.0, "float_model.asset.overflow"), HALA_OK);
    ASSERT_EQ(hala_fp_get_exception_flags(&flags), HALA_OK);
    ASSERT_EQ(hala_fp_reference_compare(1.4142135623730951, sqrt(2.0), 1e-15, 1e-15, 4, &compare), HALA_OK);

    ASSERT_EQ(hala_fmt_float_model_pack_init(NULL), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_fmt_read_float_model_pack(NULL, &pack), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_fmt_float_model_pack_from_parts(&pack, &family, &snapshot, &flags, &compare,
              "this-label-is-deliberately-longer-than-the-float-pack-capacity-and-must-fail"),
              HALA_ERR_INVALID_ARG);

    ASSERT_EQ(hala_fmt_float_model_pack_from_parts(&pack, &family, &snapshot, &flags, &compare, "float-demo"),
              HALA_OK);
    ASSERT_EQ(hala_fmt_write_float_model_pack(&pack, text, (int32_t)sizeof(text), &written), HALA_OK);

    memcpy(broken, text, (size_t)written + 1u);
    field = strstr(broken, "pack_id: float_model_result_object_pack");
    ASSERT_NOT_NULL(field);
    memcpy(field, "pack_id: wrong_pack_id______________", strlen("pack_id: wrong_pack_id______________"));
    ASSERT_EQ(hala_fmt_read_float_model_pack(broken, &pack), HALA_ERR_INVALID_ARG);

    memcpy(broken, text, (size_t)written + 1u);
    field = strstr(broken, "rounding.current_mode: ");
    ASSERT_NOT_NULL(field);
    line_end = strchr(field, '\n');
    ASSERT_NOT_NULL(line_end);
    memcpy(field, "rounding.current_mode: SIDEWAYS", strlen("rounding.current_mode: SIDEWAYS"));
    memset(field + strlen("rounding.current_mode: SIDEWAYS"), ' ',
           (size_t)(line_end - field) - strlen("rounding.current_mode: SIDEWAYS"));
    ASSERT_EQ(hala_fmt_read_float_model_pack(broken, &pack), HALA_ERR_INVALID_ARG);

    memcpy(broken, text, (size_t)written + 1u);
    field = strstr(broken, "exceptions.overflow.first_trigger_loc:");
    ASSERT_NOT_NULL(field);
    line_end = strchr(field, '\n');
    ASSERT_NOT_NULL(line_end);
    memmove(field, line_end + 1, strlen(line_end + 1) + 1u);
    ASSERT_EQ(hala_fmt_read_float_model_pack(broken, &pack), HALA_ERR_INVALID_ARG);

    memcpy(broken, text, (size_t)written + 1u);
    field = strstr(broken, "precision.object_id: ");
    ASSERT_NOT_NULL(field);
    line_end = strchr(field, '\n');
    ASSERT_NOT_NULL(line_end);
    memmove(field, line_end + 1, strlen(line_end + 1) + 1u);
    ASSERT_EQ(hala_fmt_read_float_model_pack(broken, &pack), HALA_ERR_INVALID_ARG);

    memcpy(broken, text, (size_t)written + 1u);
    field = strstr(broken, "precision.project_route: ");
    ASSERT_NOT_NULL(field);
    line_end = strchr(field, '\n');
    ASSERT_NOT_NULL(line_end);
    memmove(field, line_end + 1, strlen(line_end + 1) + 1u);
    ASSERT_TRUE(strstr(broken, "route.precision_family_declaration: hala://project/numeric/float-model-assets/precision_family_declaration") != NULL);
    ASSERT_EQ(hala_fmt_read_float_model_pack(broken, &pack), HALA_ERR_INVALID_ARG);

    memcpy(broken, text, (size_t)written + 1u);
    field = strstr(broken, "rounding.object_id: ");
    ASSERT_NOT_NULL(field);
    line_end = strchr(field, '\n');
    ASSERT_NOT_NULL(line_end);
    memmove(field, line_end + 1, strlen(line_end + 1) + 1u);
    ASSERT_EQ(hala_fmt_read_float_model_pack(broken, &pack), HALA_ERR_INVALID_ARG);

    memcpy(broken, text, (size_t)written + 1u);
    field = strstr(broken, "rounding.thread_local: ");
    ASSERT_NOT_NULL(field);
    line_end = strchr(field, '\n');
    ASSERT_NOT_NULL(line_end);
    memmove(field, line_end + 1, strlen(line_end + 1) + 1u);
    ASSERT_EQ(hala_fmt_read_float_model_pack(broken, &pack), HALA_ERR_INVALID_ARG);

    memcpy(broken, text, (size_t)written + 1u);
    field = strstr(broken, "reference.project_route: ");
    ASSERT_NOT_NULL(field);
    line_end = strchr(field, '\n');
    ASSERT_NOT_NULL(line_end);
    memmove(field, line_end + 1, strlen(line_end + 1) + 1u);
    ASSERT_TRUE(strstr(broken, "route.reference_comparison_archive: hala://project/numeric/float-model-assets/reference_comparison_archive") != NULL);
    ASSERT_EQ(hala_fmt_read_float_model_pack(broken, &pack), HALA_ERR_INVALID_ARG);
    PASS();
}

TEST(formal_pack_assets_remain_aligned_with_c_bridges) {
    hala_mp_session_t session;
    hala_mp_trusted_result_t trusted;
    hala_fmt_multiprecision_pack_t mp_pack;
    hala_iv_t before = hala_iv_from_bounds(1.0, 2.0);
    hala_iv_t after = hala_iv_from_bounds(1.25, 1.5);
    hala_iv_bound_evidence_t evidence;
    hala_iv_contraction_log_t log;
    hala_iv_assertion_t assertion;
    hala_fmt_interval_pack_t iv_pack;
    char pack_text[8192];
    char asset_text[262144];
    int32_t written = 0;

    ASSERT_EQ(hala_mp_session_init(&session, HALA_MP_PREC_F64, HALA_MP_PROMOTE_ALWAYS), HALA_OK);
    ASSERT_EQ(hala_mp_session_promote(&session, "loss_of_digits"), HALA_MP_PREC_DD);
    trusted = hala_mp_trusted_from_dd(hala_mp_dd_pi(), 1.0e-20);
    ASSERT_EQ(hala_fmt_multiprecision_pack_from_parts(&mp_pack, &session, &trusted, "asset-check"),
              HALA_OK);
    ASSERT_EQ(hala_fmt_write_multiprecision_pack(&mp_pack, pack_text, (int32_t)sizeof(pack_text), &written),
              HALA_OK);
    ASSERT_TRUE(strstr(pack_text, "asset_bundle: project_package.multiprecision_foundation") != NULL);
    ASSERT_TRUE(strstr(pack_text, "route.multiprecision_session_summary: hala://project/numeric/multiprecision/result-pack/multiprecision_session_summary") != NULL);

    ASSERT_TRUE(s_read_text_file("rsrc/hala-numeric/documentation/multiprecision_foundation_contract.json",
                                 asset_text, sizeof(asset_text)));
    ASSERT_TRUE(strstr(asset_text, "hala.numeric.multiprecision.foundation.v1") != NULL);
    ASSERT_TRUE(strstr(asset_text, "project_package.multiprecision_foundation") != NULL);
    ASSERT_TRUE(strstr(asset_text, "hala://project/numeric/multiprecision/multiprecision_session_summary") != NULL);

    ASSERT_TRUE(s_read_text_file("rsrc/hala-numeric/packages/multiprecision_result_object_pack.json",
                                 asset_text, sizeof(asset_text)));
    ASSERT_TRUE(strstr(asset_text, "multiprecision_result_object_pack") != NULL);
    ASSERT_TRUE(strstr(asset_text, "hala://project/numeric/multiprecision/result-pack/multiprecision_session_summary") != NULL);
    ASSERT_TRUE(strstr(asset_text, "hala://project/numeric/multiprecision/result-pack/trusted_result_archive") != NULL);

    ASSERT_EQ(hala_iv_bound_evidence(after, "asset_seed", &evidence), HALA_OK);
    ASSERT_EQ(hala_iv_contraction_log_init(&log), HALA_OK);
    ASSERT_EQ(hala_iv_contraction_record(&log, before, after, "newton", 1u), HALA_OK);
    assertion = hala_iv_assert_bounded(after, 0.5, "asset assertion");
    ASSERT_EQ(hala_fmt_interval_pack_from_parts(&iv_pack, &after, &evidence, &log, &assertion, "asset-interval"),
              HALA_OK);
    ASSERT_EQ(hala_fmt_write_interval_pack(&iv_pack, pack_text, (int32_t)sizeof(pack_text), &written),
              HALA_OK);
    ASSERT_TRUE(strstr(pack_text, "asset_bundle: project_package.interval_foundation") != NULL);
    ASSERT_TRUE(strstr(pack_text, "route.interval_object: hala://data/numeric/interval/result-pack/interval_object") != NULL);

    ASSERT_TRUE(s_read_text_file("rsrc/hala-numeric/documentation/interval_foundation_contract.json",
                                 asset_text, sizeof(asset_text)));
    ASSERT_TRUE(strstr(asset_text, "hala.numeric.interval.foundation.v1") != NULL);
    ASSERT_TRUE(strstr(asset_text, "project_package.interval_foundation") != NULL);
    ASSERT_TRUE(strstr(asset_text, "range_contraction_record") != NULL);
    ASSERT_TRUE(strstr(asset_text, "trusted_assertion_card") != NULL);

    ASSERT_TRUE(s_read_text_file("rsrc/hala-numeric/packages/interval_result_object_pack.json",
                                 asset_text, sizeof(asset_text)));
    ASSERT_TRUE(strstr(asset_text, "interval_result_object_pack") != NULL);
    ASSERT_TRUE(strstr(asset_text, "hala://data/numeric/interval/result-pack/interval_object") != NULL);
    ASSERT_TRUE(strstr(asset_text, "hala://data/numeric/interval/result-pack/trusted_assertion_card") != NULL);

    {
        hala_fp_precision_family_t family;
        hala_fp_round_snapshot_t snap;
        hala_fp_exception_flags_t flags;
        hala_fp_reference_compare_t compare;
        hala_fmt_float_model_pack_t fm_pack;

        ASSERT_EQ(hala_fp_get_family_f64(&family), HALA_OK);
        ASSERT_EQ(hala_fp_save_round_snapshot(&snap), HALA_OK);
        ASSERT_EQ(hala_fp_clear_exceptions(HALA_FP_EXC_ALL), HALA_OK);
        ASSERT_EQ(hala_fp_raise_exception(HALA_FP_EXC_OVERFLOW, 42.0, "asset.float.overflow"), HALA_OK);
        ASSERT_EQ(hala_fp_get_exception_flags(&flags), HALA_OK);
        ASSERT_EQ(hala_fp_reference_compare(1.4142135623730951, sqrt(2.0), 1e-15, 1e-15, 4, &compare), HALA_OK);
        ASSERT_EQ(hala_fmt_float_model_pack_from_parts(&fm_pack, &family, &snap, &flags, &compare, "asset-float"),
                  HALA_OK);
        ASSERT_EQ(hala_fmt_write_float_model_pack(&fm_pack, pack_text, (int32_t)sizeof(pack_text), &written),
                  HALA_OK);
        ASSERT_TRUE(strstr(pack_text, "asset_bundle: workspace_entry.numeric_float_model") != NULL);
        ASSERT_TRUE(strstr(pack_text, "route.precision_family_declaration: hala://project/numeric/float-model-assets/precision_family_declaration") != NULL);

        ASSERT_TRUE(s_read_text_file("rsrc/hala-numeric/documentation/float_model_foundation_contract.json",
                                     asset_text, sizeof(asset_text)));
        ASSERT_TRUE(strstr(asset_text, "hala.numeric.float_model.foundation.v1") != NULL);
        ASSERT_TRUE(strstr(asset_text, "precision_family_declaration") != NULL);
        ASSERT_TRUE(strstr(asset_text, "reference_comparison_archive") != NULL);

        ASSERT_TRUE(s_read_text_file("rsrc/hala-numeric/packages/float_model_result_object_pack.json",
                                     asset_text, sizeof(asset_text)));
        ASSERT_TRUE(strstr(asset_text, "float_model_result_object_pack") != NULL);
        ASSERT_TRUE(strstr(asset_text, "数值内核结果对象包/precision_family_declaration") != NULL);
        ASSERT_TRUE(strstr(asset_text, "数值内核结果对象包/reference_comparison_archive") != NULL);

        ASSERT_TRUE(s_read_text_file("rsrc/hala-numeric/workspace_entry/float_model_workspace_entry.json",
                                     asset_text, sizeof(asset_text)));
        ASSERT_TRUE(strstr(asset_text, "workspace_entry.numeric_float_model") != NULL);
        ASSERT_TRUE(strstr(asset_text, "hala://project/numeric/float-model-assets/precision_family_declaration") != NULL);
        ASSERT_TRUE(strstr(asset_text, "hala://project/numeric/float-model-assets/reference_comparison_archive") != NULL);
    }
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_numeric_formatbridge");

    RUN_TEST(csv_roundtrip_with_probe);
    RUN_TEST(tsv_roundtrip_with_probe);
    RUN_TEST(header_and_comments_are_roundtrippable);
    RUN_TEST(empty_text_is_empty_matrix);
    RUN_TEST(error_paths);
    RUN_TEST(multiprecision_result_pack_roundtrip_preserves_formal_objects);
    RUN_TEST(multiprecision_result_pack_error_paths_are_rejected);
    RUN_TEST(interval_result_pack_roundtrip_preserves_formal_objects);
    RUN_TEST(interval_result_pack_error_paths_are_rejected);
    RUN_TEST(float_model_result_pack_roundtrip_preserves_formal_objects);
    RUN_TEST(float_model_result_pack_error_paths_are_rejected);
    RUN_TEST(formal_pack_assets_remain_aligned_with_c_bridges);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
