#define HALA_BUILDING
#include "float_model_bridge.h"
#include "../tests/hala_test.h"

#include <math.h>
#include <stdint.h>
#include <string.h>
#ifdef _WIN32
#  include <float.h>
#else
#  include <fenv.h>
#endif

static double s_bits_to_f64(uint64_t bits) {
    double value = 0.0;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static float s_bits_to_f32(uint32_t bits) {
    float value = 0.0f;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static int s_contains(const char* text, const char* needle)
{
    return text != NULL && needle != NULL && strstr(text, needle) != NULL;
}

TEST(classification_and_family_queries_work) {
    hala_fp_precision_family_t family;

    ASSERT_EQ(hala_fp_get_family_f64(&family), HALA_OK);
    ASSERT_EQ(family.total_bits, 64);
    ASSERT_EQ(family.mantissa_bits, 52);
    ASSERT_NEAR(family.epsilon, 2.220446049250313e-16, 1e-30);

    ASSERT_EQ(hala_fp_get_family_by_dtype(HALA_F32, &family), HALA_OK);
    ASSERT_EQ(family.total_bits, 32);

    ASSERT_EQ(hala_fp_classify_f64(0.0), HALA_FP_ZERO);
    ASSERT_EQ(hala_fp_classify_f64(-0.0), HALA_FP_NEGATIVE_ZERO);
    ASSERT_EQ(hala_fp_classify_f64(s_bits_to_f64(UINT64_C(0x0000000000000001))), HALA_FP_SUBNORMAL);
    ASSERT_EQ(hala_fp_classify_f64(s_bits_to_f64(UINT64_C(0x7FF0000000000000))), HALA_FP_INFINITE);
    ASSERT_EQ(hala_fp_classify_f64(s_bits_to_f64(UINT64_C(0xFFF0000000000000))), HALA_FP_NEGATIVE_INFINITE);
    ASSERT_EQ(hala_fp_classify_f64(s_bits_to_f64(UINT64_C(0x7FF8000000000000))), HALA_FP_QUIET_NAN);
    ASSERT_EQ(hala_fp_classify_f32(s_bits_to_f32(UINT32_C(0xFF800000))), HALA_FP_NEGATIVE_INFINITE);
    PASS();
}

TEST(rounding_safe_compare_and_epsilon_helpers_work) {
    double eps_zero = hala_fp_epsilon_at_f64(0.0);
    double eps_eight = hala_fp_epsilon_at_f64(8.0);

    ASSERT_NEAR(hala_fp_round_nearest_even_f64(2.5), 2.0, 0.0);
    ASSERT_NEAR(hala_fp_round_nearest_even_f64(3.5), 4.0, 0.0);
    ASSERT_NEAR(hala_fp_round_toward_zero_f64(-2.9), -2.0, 0.0);
    ASSERT_NEAR(hala_fp_round_toward_pos_inf_f64(-2.1), -2.0, 0.0);
    ASSERT_NEAR(hala_fp_round_toward_pos_inf_f64(2.1), 3.0, 0.0);
    ASSERT_NEAR(hala_fp_round_toward_neg_inf_f64(2.1), 2.0, 0.0);
    ASSERT_NEAR(hala_fp_round_toward_neg_inf_f64(-2.1), -3.0, 0.0);

    ASSERT_TRUE(hala_fp_safe_eq_f64(0.0, -0.0, 0.0));
    ASSERT_TRUE(hala_fp_safe_eq_f64(1.0, 1.0 + 5e-13, 1e-12));
    ASSERT_FALSE(hala_fp_safe_eq_f64(1.0, 1.0 + 5e-13, 1e-14));
    ASSERT_FALSE(hala_fp_safe_eq_f64(s_bits_to_f64(UINT64_C(0x7FF8000000000000)), 1.0, 1e-12));

    ASSERT_TRUE(eps_zero > 0.0);
    ASSERT_TRUE(eps_zero < 1e-320);
    ASSERT_NEAR(eps_eight, 1.7763568394002505e-15, 1e-30);
    PASS();
}

TEST(round_mode_exception_and_reference_compare_work) {
    const char* location = "unit-test";
    hala_fp_round_snapshot_t snap;
    hala_fp_round_snapshot_t nearest_away_snap;
    hala_fp_round_mode_t mode = HALA_FP_ROUND_NEAREST_EVEN;
    hala_fp_exception_flags_t flags;
    hala_fp_reference_compare_t compare;
    uint32_t active = 0;

    ASSERT_EQ(hala_fp_save_round_snapshot(&snap), HALA_OK);
    ASSERT_EQ(hala_fp_set_round_mode(HALA_FP_ROUND_TOWARD_ZERO), HALA_OK);
    ASSERT_EQ(hala_fp_get_round_mode(&mode), HALA_OK);
    ASSERT_EQ(mode, HALA_FP_ROUND_TOWARD_ZERO);
    ASSERT_EQ(hala_fp_restore_round_snapshot(&snap), HALA_OK);
    ASSERT_EQ(hala_fp_get_round_mode(&mode), HALA_OK);
    ASSERT_EQ(mode, snap.current_mode);

    ASSERT_EQ(hala_fp_set_round_mode(HALA_FP_ROUND_NEAREST_AWAY), HALA_OK);
    ASSERT_EQ(hala_fp_get_round_mode(&mode), HALA_OK);
    ASSERT_EQ(mode, HALA_FP_ROUND_NEAREST_AWAY);
    ASSERT_EQ(hala_fp_save_round_snapshot(&nearest_away_snap), HALA_OK);
    ASSERT_EQ(nearest_away_snap.current_mode, HALA_FP_ROUND_NEAREST_AWAY);
    ASSERT_TRUE(nearest_away_snap.timestamp_ns > 0);
    ASSERT_EQ(hala_fp_restore_round_snapshot(&snap), HALA_OK);

    ASSERT_EQ(hala_fp_clear_exceptions(HALA_FP_EXC_ALL), HALA_OK);
    ASSERT_EQ(hala_fp_raise_exception(HALA_FP_EXC_OVERFLOW, 42.0, location), HALA_OK);
    ASSERT_EQ(hala_fp_test_exceptions(HALA_FP_EXC_OVERFLOW, &active), HALA_OK);
    ASSERT_TRUE((active & HALA_FP_EXC_OVERFLOW) != 0);
    ASSERT_EQ(hala_fp_get_exception_flags(&flags), HALA_OK);
    ASSERT_TRUE((flags.active_flags & HALA_FP_EXC_OVERFLOW) != 0);
    ASSERT_EQ_I64(flags.overflow.trigger_count, 1);
    ASSERT_NOT_NULL(flags.overflow.first_trigger_loc);
    ASSERT_TRUE(strcmp(flags.overflow.first_trigger_loc, location) == 0);

    ASSERT_EQ(hala_fp_reference_compare(1.4142135623730951, sqrt(2.0), 1e-15, 1e-15, 4, &compare), HALA_OK);
    ASSERT_TRUE(hala_fp_ref_passed(&compare));
    ASSERT_EQ(hala_fp_reference_compare(1.5, sqrt(2.0), 1e-15, 1e-15, 4, &compare), HALA_OK);
    ASSERT_FALSE(hala_fp_ref_passed(&compare));
    ASSERT_EQ(hala_fp_reference_compare(
        s_bits_to_f64(UINT64_C(0x7FF8000000000000)),
        s_bits_to_f64(UINT64_C(0x7FF8000000000001)),
        0.0, 0.0, 0, &compare), HALA_OK);
    ASSERT_TRUE(compare.both_nan);
    ASSERT_TRUE(hala_fp_ref_passed(&compare));
    ASSERT_EQ(hala_fp_reference_compare(
        s_bits_to_f64(UINT64_C(0x7FF0000000000000)),
        s_bits_to_f64(UINT64_C(0xFFF0000000000000)),
        0.0, 0.0, 0, &compare), HALA_OK);
    ASSERT_FALSE(hala_fp_ref_passed(&compare));
    PASS();
}

TEST(env_and_error_metrics_work) {
    hala_fp_env_t env;
    hala_fp_round_mode_t mode = HALA_FP_ROUND_NEAREST_EVEN;
    double next_f64 = s_bits_to_f64(UINT64_C(0x3FF0000000000001));
    float next_f32 = s_bits_to_f32(UINT32_C(0x3F800001));

    ASSERT_EQ(hala_fp_env_create(&env), HALA_OK);
    ASSERT_EQ(env.precision.total_bits, 64);

    ASSERT_EQ(hala_fp_set_round_mode(HALA_FP_ROUND_TOWARD_NEG_INF), HALA_OK);
    ASSERT_EQ(hala_fp_env_save(&env), HALA_OK);
    ASSERT_EQ(env.rounding.current_mode, HALA_FP_ROUND_TOWARD_NEG_INF);

    ASSERT_EQ(hala_fp_set_round_mode(HALA_FP_ROUND_NEAREST_EVEN), HALA_OK);
    ASSERT_EQ(hala_fp_env_restore(&env), HALA_OK);
    ASSERT_EQ(hala_fp_get_round_mode(&mode), HALA_OK);
    ASSERT_EQ(mode, HALA_FP_ROUND_TOWARD_NEG_INF);

    ASSERT_NEAR(hala_fp_abs_error(3.0, 1.0), 2.0, 0.0);
    ASSERT_NEAR(hala_fp_rel_error(3.0, 1.0), 2.0, 0.0);
    ASSERT_EQ_I64(hala_fp_ulp_dist_f64(1.0, 1.0), 0);
    ASSERT_EQ_I64(hala_fp_ulp_dist_f64(1.0, next_f64), 1);
    ASSERT_EQ_I64(hala_fp_ulp_dist_f32(1.0f, next_f32), 1);

    ASSERT_EQ(hala_fp_env_destroy(&env), HALA_OK);
    PASS();
}

TEST(exception_mask_reset_and_env_restore_work) {
    hala_fp_exception_flags_t flags;
    hala_fp_exception_flags_t reset_flags;
    hala_fp_env_t env;
    hala_fp_round_mode_t mode = HALA_FP_ROUND_NEAREST_EVEN;
    uint32_t active = 0;

    ASSERT_EQ(hala_fp_clear_exceptions(HALA_FP_EXC_ALL), HALA_OK);
    ASSERT_EQ(hala_fp_raise_exception(HALA_FP_EXC_INEXACT, 0.5, "mask-clear"), HALA_OK);
    ASSERT_EQ(hala_fp_test_exceptions(HALA_FP_EXC_INEXACT, &active), HALA_OK);
    ASSERT_TRUE((active & HALA_FP_EXC_INEXACT) != 0);
    ASSERT_EQ(hala_fp_clear_exceptions(HALA_FP_EXC_INEXACT), HALA_OK);
    ASSERT_EQ(hala_fp_get_exception_flags(&flags), HALA_OK);
    ASSERT_FALSE((flags.active_flags & HALA_FP_EXC_INEXACT) != 0);
    ASSERT_EQ_I64(flags.inexact.trigger_count, 0);

    ASSERT_EQ(hala_fp_env_create(&env), HALA_OK);
    ASSERT_EQ(hala_fp_set_round_mode(HALA_FP_ROUND_NEAREST_AWAY), HALA_OK);
    ASSERT_EQ(hala_fp_raise_exception(HALA_FP_EXC_UNDERFLOW, 1.0e-308, "env-save"), HALA_OK);
    ASSERT_EQ(hala_fp_env_save(&env), HALA_OK);

    ASSERT_EQ(hala_fp_set_round_mode(HALA_FP_ROUND_TOWARD_ZERO), HALA_OK);
    ASSERT_EQ(hala_fp_reset_exception_flags(&reset_flags), HALA_OK);
    ASSERT_EQ(reset_flags.active_flags, 0u);

    ASSERT_EQ(hala_fp_env_restore(&env), HALA_OK);
    ASSERT_EQ(hala_fp_get_round_mode(&mode), HALA_OK);
    ASSERT_EQ(mode, HALA_FP_ROUND_NEAREST_AWAY);
    ASSERT_EQ(hala_fp_get_exception_flags(&flags), HALA_OK);
    ASSERT_TRUE((flags.active_flags & HALA_FP_EXC_UNDERFLOW) != 0);
    ASSERT_EQ_I64(flags.underflow.trigger_count, 1);
    ASSERT_NOT_NULL(flags.underflow.first_trigger_loc);
    ASSERT_TRUE(strcmp(flags.underflow.first_trigger_loc, "env-save") == 0);

    ASSERT_EQ(hala_fp_reset_exception_flags(&reset_flags), HALA_OK);
    ASSERT_EQ(hala_fp_get_exception_flags(&flags), HALA_OK);
    ASSERT_EQ(flags.active_flags, 0u);
    ASSERT_EQ(hala_fp_env_destroy(&env), HALA_OK);
    PASS();
}

TEST(teaching_and_repro_samples_match_acceptance_intent) {
    hala_fp_reference_compare_t compare;
    double cancellation = (1.0e16 + 1.0) - 1.0e16;

    ASSERT_NEAR(hala_fp_round_nearest_even_f64(0.5), 0.0, 0.0);
    ASSERT_NEAR(hala_fp_round_nearest_even_f64(1.5), 2.0, 0.0);
    ASSERT_NEAR(hala_fp_round_nearest_even_f64(2.5), 2.0, 0.0);
    ASSERT_NEAR(hala_fp_round_nearest_even_f64(3.5), 4.0, 0.0);

    ASSERT_EQ(hala_fp_reference_compare(cancellation, 1.0, 1.0, 1.0, INT64_C(1) << 20, &compare), HALA_OK);
    ASSERT_FALSE(hala_fp_ref_passed(&compare));
    ASSERT_TRUE(compare.within_abs_tol != 0);
    ASSERT_TRUE(compare.within_rel_tol != 0);
    ASSERT_FALSE(compare.within_ulp_tol != 0);
    ASSERT_NEAR(compare.absolute_error, 1.0, 0.0);
    ASSERT_NEAR(compare.relative_error, 1.0, 0.0);
    ASSERT_TRUE(compare.ulp_error > 0);
    PASS();
}

TEST(wide_precision_proxy_and_negative_tolerance_normalization_work) {
    hala_fp_precision_family_t family;
    hala_fp_reference_compare_t compare;

    ASSERT_EQ(hala_fp_get_family_f80(&family), HALA_OK);
    ASSERT_EQ(family.total_bits, 80);
    ASSERT_TRUE(hala_fp_is_inf_f64(family.max_finite));

    ASSERT_EQ(hala_fp_get_family_f128(&family), HALA_OK);
    ASSERT_EQ(family.total_bits, 128);
    ASSERT_TRUE(hala_fp_is_inf_f64(family.max_finite));

    ASSERT_EQ(hala_fp_reference_compare(1.414213562373095, sqrt(2.0), -1e-15, -1e-15, -4, &compare), HALA_OK);
    ASSERT_NEAR(compare.tolerance_abs, 1e-15, 0.0);
    ASSERT_NEAR(compare.tolerance_rel, 1e-15, 0.0);
    ASSERT_EQ_I64(compare.tolerance_ulp, 4);
    ASSERT_TRUE(hala_fp_ref_passed(&compare));
    PASS();
}

TEST(round_snapshot_switch_count_only_tracks_mode_changes) {
    hala_fp_round_snapshot_t baseline;
    hala_fp_round_snapshot_t current;

    ASSERT_EQ(hala_fp_set_round_mode(HALA_FP_ROUND_NEAREST_EVEN), HALA_OK);
    ASSERT_EQ(hala_fp_save_round_snapshot(&baseline), HALA_OK);

    ASSERT_EQ(hala_fp_set_round_mode(HALA_FP_ROUND_NEAREST_EVEN), HALA_OK);
    ASSERT_EQ(hala_fp_save_round_snapshot(&current), HALA_OK);
    ASSERT_EQ(current.current_mode, HALA_FP_ROUND_NEAREST_EVEN);
    ASSERT_EQ(current.switch_count, baseline.switch_count);

    ASSERT_EQ(hala_fp_set_round_mode(HALA_FP_ROUND_TOWARD_ZERO), HALA_OK);
    ASSERT_EQ(hala_fp_save_round_snapshot(&current), HALA_OK);
    ASSERT_EQ(current.current_mode, HALA_FP_ROUND_TOWARD_ZERO);
    ASSERT_EQ(current.previous_mode, HALA_FP_ROUND_NEAREST_EVEN);
    ASSERT_EQ(current.switch_count, baseline.switch_count + 1u);

    ASSERT_EQ(hala_fp_restore_round_snapshot(&baseline), HALA_OK);
    PASS();
}

TEST(external_round_mode_changes_update_snapshot_history) {
    hala_fp_round_snapshot_t baseline;
    hala_fp_round_snapshot_t current;
    hala_fp_round_mode_t mode = HALA_FP_ROUND_NEAREST_EVEN;

    ASSERT_EQ(hala_fp_set_round_mode(HALA_FP_ROUND_NEAREST_EVEN), HALA_OK);
    ASSERT_EQ(hala_fp_save_round_snapshot(&baseline), HALA_OK);

#ifdef _WIN32
    {
        unsigned int control_word = 0;
        ASSERT_EQ(_controlfp_s(&control_word, _RC_DOWN, _MCW_RC), 0);
    }
#else
    ASSERT_EQ(fesetround(FE_DOWNWARD), 0);
#endif

    ASSERT_EQ(hala_fp_get_round_mode(&mode), HALA_OK);
    ASSERT_EQ(mode, HALA_FP_ROUND_TOWARD_NEG_INF);

    ASSERT_EQ(hala_fp_save_round_snapshot(&current), HALA_OK);
    ASSERT_EQ(current.current_mode, HALA_FP_ROUND_TOWARD_NEG_INF);
    ASSERT_EQ(current.previous_mode, HALA_FP_ROUND_NEAREST_EVEN);
    ASSERT_EQ(current.switch_count, baseline.switch_count + 1u);
    ASSERT_TRUE(current.timestamp_ns >= baseline.timestamp_ns);

    ASSERT_EQ(hala_fp_restore_round_snapshot(&baseline), HALA_OK);
    PASS();
}

TEST(reference_compare_batch_validation_supports_internal_gate) {
    hala_fp_reference_compare_t compare;
    int pass_count = 0;
    int index = 0;

    for (index = 0; index < 1024; ++index) {
        double computed = (index & 1) ? 1.414213562373095 : sqrt(2.0);
        ASSERT_EQ(
            hala_fp_reference_compare(
                computed,
                sqrt(2.0),
                1e-15,
                1e-15,
                4,
                &compare
            ),
            HALA_OK
        );
        ASSERT_TRUE(hala_fp_ref_passed(&compare));
        pass_count += 1;
    }

    ASSERT_EQ(pass_count, 1024);
    PASS();
}

TEST(native_reference_compare_batch_probe_preserves_baseline_state) {
    hala_fp_reference_compare_batch_probe_t probe;
    hala_fp_exception_flags_t baseline_flags;
    hala_fp_exception_flags_t restored_flags;
    hala_fp_round_snapshot_t baseline_rounding;
    hala_fp_round_snapshot_t restored_rounding;

    ASSERT_EQ(hala_fp_reset_exception_flags(&baseline_flags), HALA_OK);
    ASSERT_EQ(hala_fp_set_round_mode(HALA_FP_ROUND_TOWARD_NEG_INF), HALA_OK);
    ASSERT_EQ(hala_fp_raise_exception(HALA_FP_EXC_OVERFLOW, 9.0, "batch-baseline"), HALA_OK);
    ASSERT_EQ(hala_fp_get_exception_flags(&baseline_flags), HALA_OK);
    ASSERT_EQ(hala_fp_save_round_snapshot(&baseline_rounding), HALA_OK);

    ASSERT_EQ(hala_fp_probe_reference_compare_batch(1024u, &probe), HALA_OK);
    ASSERT_EQ(probe.batch_size, 1024u);
    ASSERT_EQ(probe.passed_count, 1024u);
    ASSERT_EQ(probe.formal_object_batch_size, 256u);
    ASSERT_TRUE(probe.worst_ulp_error >= 0);
    ASSERT_TRUE(probe.worst_ulp_error <= 1);

    ASSERT_EQ(hala_fp_get_exception_flags(&restored_flags), HALA_OK);
    ASSERT_EQ(hala_fp_save_round_snapshot(&restored_rounding), HALA_OK);
    ASSERT_EQ(restored_rounding.current_mode, baseline_rounding.current_mode);
    ASSERT_EQ(restored_rounding.previous_mode, baseline_rounding.previous_mode);
    ASSERT_EQ(restored_rounding.switch_count, baseline_rounding.switch_count);
    ASSERT_EQ(restored_flags.active_flags, baseline_flags.active_flags);
    ASSERT_EQ_I64(restored_flags.overflow.trigger_count, baseline_flags.overflow.trigger_count);
    ASSERT_NOT_NULL(restored_flags.overflow.first_trigger_loc);
    ASSERT_TRUE(strcmp(restored_flags.overflow.first_trigger_loc, "batch-baseline") == 0);
    PASS();
}

TEST(exception_detail_tracks_first_and_last_trigger_values) {
    hala_fp_exception_flags_t flags;

    ASSERT_EQ(hala_fp_reset_exception_flags(&flags), HALA_OK);
    ASSERT_EQ(hala_fp_raise_exception(HALA_FP_EXC_INVALID, 1.0, "first-invalid"), HALA_OK);
    ASSERT_EQ(hala_fp_raise_exception(HALA_FP_EXC_INVALID, 2.0, "second-invalid"), HALA_OK);
    ASSERT_EQ(hala_fp_get_exception_flags(&flags), HALA_OK);

    ASSERT_EQ_I64(flags.invalid.trigger_count, 2);
    ASSERT_NEAR(flags.invalid.first_trigger_val, 1.0, 0.0);
    ASSERT_NEAR(flags.invalid.last_trigger_val, 2.0, 0.0);
    ASSERT_NOT_NULL(flags.invalid.first_trigger_loc);
    ASSERT_TRUE(strcmp(flags.invalid.first_trigger_loc, "first-invalid") == 0);
    ASSERT_TRUE(flags.invalid.last_trigger_ns >= flags.invalid.first_trigger_ns);
    PASS();
}

TEST(native_exception_batch_replay_preserves_baseline_state) {
    hala_fp_exception_flags_t baseline_flags;
    hala_fp_exception_flags_t replayed_flags;
    hala_fp_exception_flags_t restored_flags;
    hala_fp_round_snapshot_t baseline_rounding;
    hala_fp_round_snapshot_t restored_rounding;

    ASSERT_EQ(hala_fp_reset_exception_flags(&baseline_flags), HALA_OK);
    ASSERT_EQ(hala_fp_set_round_mode(HALA_FP_ROUND_TOWARD_NEG_INF), HALA_OK);
    ASSERT_EQ(hala_fp_raise_exception(HALA_FP_EXC_OVERFLOW, 9.0, "baseline-overflow"), HALA_OK);
    ASSERT_EQ(hala_fp_get_exception_flags(&baseline_flags), HALA_OK);
    ASSERT_EQ(hala_fp_save_round_snapshot(&baseline_rounding), HALA_OK);

    ASSERT_EQ(hala_fp_replay_exception_batch(3u, &replayed_flags), HALA_OK);
    ASSERT_TRUE((replayed_flags.active_flags & HALA_FP_EXC_INVALID) != 0u);
    ASSERT_TRUE((replayed_flags.active_flags & HALA_FP_EXC_DIVBYZERO) != 0u);
    ASSERT_TRUE((replayed_flags.active_flags & HALA_FP_EXC_OVERFLOW) != 0u);
    ASSERT_TRUE((replayed_flags.active_flags & HALA_FP_EXC_UNDERFLOW) != 0u);
    ASSERT_TRUE((replayed_flags.active_flags & HALA_FP_EXC_INEXACT) != 0u);
    ASSERT_EQ_I64(replayed_flags.invalid.trigger_count, 3);
    ASSERT_EQ_I64(replayed_flags.divbyzero.trigger_count, 3);
    ASSERT_EQ_I64(replayed_flags.overflow.trigger_count, 3);
    ASSERT_EQ_I64(replayed_flags.underflow.trigger_count, 3);
    ASSERT_EQ_I64(replayed_flags.inexact.trigger_count, 3);
    ASSERT_NEAR(replayed_flags.invalid.first_trigger_val, 0.5, 0.0);
    ASSERT_NEAR(replayed_flags.invalid.last_trigger_val, 2.5, 0.0);
    ASSERT_NEAR(replayed_flags.underflow.first_trigger_val, 1.0e-308, 0.0);
    ASSERT_TRUE(replayed_flags.underflow.last_trigger_val > 0.0);
    ASSERT_NEAR(replayed_flags.underflow.last_trigger_val, 8.0e-309, 1.0e-320);
    ASSERT_NOT_NULL(replayed_flags.invalid.first_trigger_loc);
    ASSERT_NOT_NULL(replayed_flags.divbyzero.first_trigger_loc);
    ASSERT_NOT_NULL(replayed_flags.overflow.first_trigger_loc);
    ASSERT_NOT_NULL(replayed_flags.underflow.first_trigger_loc);
    ASSERT_NOT_NULL(replayed_flags.inexact.first_trigger_loc);
    ASSERT_TRUE(strcmp(replayed_flags.invalid.first_trigger_loc, "batch-invalid") == 0);
    ASSERT_TRUE(strcmp(replayed_flags.divbyzero.first_trigger_loc, "batch-divzero") == 0);
    ASSERT_TRUE(strcmp(replayed_flags.overflow.first_trigger_loc, "batch-overflow") == 0);
    ASSERT_TRUE(strcmp(replayed_flags.underflow.first_trigger_loc, "batch-underflow") == 0);
    ASSERT_TRUE(strcmp(replayed_flags.inexact.first_trigger_loc, "batch-inexact") == 0);
    ASSERT_TRUE(replayed_flags.inexact.last_trigger_ns >= replayed_flags.inexact.first_trigger_ns);

    ASSERT_EQ(hala_fp_get_exception_flags(&restored_flags), HALA_OK);
    ASSERT_EQ(hala_fp_save_round_snapshot(&restored_rounding), HALA_OK);
    ASSERT_EQ(restored_rounding.current_mode, baseline_rounding.current_mode);
    ASSERT_EQ(restored_rounding.previous_mode, baseline_rounding.previous_mode);
    ASSERT_EQ(restored_rounding.switch_count, baseline_rounding.switch_count);
    ASSERT_EQ(restored_flags.active_flags, baseline_flags.active_flags);
    ASSERT_EQ_I64(restored_flags.overflow.trigger_count, baseline_flags.overflow.trigger_count);
    ASSERT_NOT_NULL(restored_flags.overflow.first_trigger_loc);
    ASSERT_TRUE(strcmp(restored_flags.overflow.first_trigger_loc, "baseline-overflow") == 0);
    PASS();
}

TEST(native_round_snapshot_benchmark_and_clean_exception_baseline_work) {
    hala_fp_round_snapshot_t snap;
    hala_fp_exception_flags_t flags;
    uint64_t average_ns = 0;

    ASSERT_EQ(hala_fp_reset_exception_flags(&flags), HALA_OK);
    ASSERT_EQ(flags.active_flags, 0u);

    ASSERT_EQ(hala_fp_save_round_snapshot(&snap), HALA_OK);
    ASSERT_TRUE(snap.timestamp_ns > 0);
    ASSERT_TRUE(snap.timestamp_ns < UINT64_C(0x8000000000000000));

    ASSERT_EQ(hala_fp_get_exception_flags(&flags), HALA_OK);
    ASSERT_EQ(flags.active_flags, 0u);

    ASSERT_EQ(hala_fp_benchmark_round_snapshot(4096u, &average_ns), HALA_OK);
    ASSERT_TRUE(average_ns > 0);
    ASSERT_TRUE(average_ns < UINT64_C(1000000));

    ASSERT_EQ(hala_fp_get_exception_flags(&flags), HALA_OK);
    ASSERT_EQ(flags.active_flags, 0u);
    PASS();
}

TEST(native_wide_descriptor_f80_dd_and_f128_qd_compare_work) {
    hala_fp_native_wide_precision_desc_t f80;
    hala_fp_native_wide_precision_desc_t f128;
    hala_fp_reference_compare_t compare;
    hala_mp_dd_t reference = hala_mp_dd_one();
    hala_mp_dd_t epsilon80 = hala_mp_dd_from_f64(1.0842021724855044e-19);
    hala_mp_dd_t computed = hala_mp_dd_add(reference, hala_mp_dd_mul_f64(epsilon80, 8.0));
    hala_fp_qd_t qd_reference = { 1.0, 0.0, 0.0, 0.0 };
    hala_fp_qd_t qd_computed = { 1.0, ldexp(1.0, -112), 0.0, 0.0 };

    ASSERT_EQ(hala_fp_get_native_wide_family_f80(&f80), HALA_OK);
    ASSERT_EQ(f80.total_bits, 80);
    ASSERT_EQ(f80.backing_precision, HALA_MP_PREC_DD);
    ASSERT_EQ(f80.native_roundtrip_ready, 1);
    ASSERT_EQ(f80.surface_range_proxy, 1);
    ASSERT_EQ(f80.min_subnormal_exp2, -16445);
    ASSERT_EQ(f80.min_normal_exp2, -16382);
    ASSERT_EQ(f80.max_finite_exp2, 16383);
    ASSERT_NEAR(hala_mp_dd_to_f64(f80.epsilon_dd), 1.0842021724855044e-19, 0.0);

    ASSERT_EQ(hala_fp_get_native_wide_family_f128(&f128), HALA_OK);
    ASSERT_EQ(f128.total_bits, 128);
    ASSERT_EQ(f128.backing_precision, HALA_MP_PREC_QD);
    ASSERT_EQ(f128.native_roundtrip_ready, 0);
    ASSERT_EQ(f128.surface_range_proxy, 1);
    ASSERT_EQ(f128.min_subnormal_exp2, -16494);

    ASSERT_EQ(
        hala_fp_reference_compare_f80_dd(
            computed,
            reference,
            1e-18,
            1e-18,
            8,
            &compare
        ),
        HALA_OK
    );
    ASSERT_TRUE(compare.within_abs_tol != 0);
    ASSERT_TRUE(compare.within_rel_tol != 0);
    ASSERT_TRUE(compare.within_ulp_tol != 0);
    ASSERT_TRUE(hala_fp_ref_passed(&compare));
    ASSERT_NEAR(compare.absolute_error, 8.673617379884035e-19, 1e-30);
    ASSERT_TRUE(compare.ulp_error >= 7);
    ASSERT_TRUE(compare.ulp_error <= 9);

    ASSERT_EQ(
        hala_fp_reference_compare_f128_qd(
            qd_computed,
            qd_reference,
            2.0 * ldexp(1.0, -112),
            2.0 * ldexp(1.0, -112),
            1,
            &compare
        ),
        HALA_OK
    );
    ASSERT_TRUE(compare.within_abs_tol != 0);
    ASSERT_TRUE(compare.within_rel_tol != 0);
    ASSERT_TRUE(compare.within_ulp_tol != 0);
    ASSERT_TRUE(hala_fp_ref_passed(&compare));
    ASSERT_NEAR(compare.absolute_error, ldexp(1.0, -112), 0.0);
    ASSERT_EQ(compare.ulp_error, 1);
    PASS();
}

TEST(formal_object_json_exports_close_bridge_level_object_loop) {
    hala_fp_precision_family_t family;
    hala_fp_round_snapshot_t snapshot;
    hala_fp_exception_flags_t flags;
    hala_fp_reference_compare_t compare;
    char json[1024];
    size_t needed = 0u;

    ASSERT_EQ(hala_fp_get_family_f64(&family), HALA_OK);
    ASSERT_EQ(hala_fp_export_precision_family_json(&family, NULL, 0u, &needed), HALA_OK);
    ASSERT_TRUE(needed > 0u);
    ASSERT_EQ(hala_fp_export_precision_family_json(&family, json, sizeof(json), &needed), HALA_OK);
    ASSERT_TRUE(s_contains(json, "\"object_id\":\"precision_family_declaration\""));
    ASSERT_TRUE(s_contains(json, "\"name\":\"float64\""));
    ASSERT_TRUE(s_contains(json, "\"total_bits\":64"));

    ASSERT_EQ(hala_fp_set_round_mode(HALA_FP_ROUND_TOWARD_ZERO), HALA_OK);
    ASSERT_EQ(hala_fp_save_round_snapshot(&snapshot), HALA_OK);
    ASSERT_EQ(hala_fp_export_round_snapshot_json(&snapshot, json, sizeof(json), &needed), HALA_OK);
    ASSERT_TRUE(s_contains(json, "\"object_id\":\"rounding_mode_snapshot\""));
    ASSERT_TRUE(s_contains(json, "\"current_mode\":\"toward_zero\""));
    ASSERT_TRUE(s_contains(json, "\"thread_local\":true"));

    ASSERT_EQ(hala_fp_reset_exception_flags(&flags), HALA_OK);
    ASSERT_EQ(hala_fp_raise_exception(HALA_FP_EXC_OVERFLOW, 42.0, "json-export"), HALA_OK);
    ASSERT_EQ(hala_fp_get_exception_flags(&flags), HALA_OK);
    ASSERT_EQ(hala_fp_export_exception_flags_json(&flags, json, sizeof(json), &needed), HALA_OK);
    ASSERT_TRUE(s_contains(json, "\"object_id\":\"exception_flag_record\""));
    ASSERT_TRUE(s_contains(json, "\"active_flags\":[\"overflow\"]"));
    ASSERT_TRUE(s_contains(json, "\"first_trigger_loc\":\"json-export\""));

    ASSERT_EQ(
        hala_fp_reference_compare(1.4142135623730951, sqrt(2.0), 1e-15, 1e-15, 4, &compare),
        HALA_OK
    );
    ASSERT_EQ(hala_fp_export_reference_compare_json(&compare, json, sizeof(json), &needed), HALA_OK);
    ASSERT_TRUE(s_contains(json, "\"object_id\":\"reference_comparison_archive\""));
    ASSERT_TRUE(s_contains(json, "\"passed\":true"));
    ASSERT_TRUE(s_contains(json, "\"within_ulp_tol\":true"));

    ASSERT_EQ(hala_fp_export_reference_compare_json(&compare, json, 32u, &needed), HALA_ERR_INVALID_ARG);
    ASSERT_TRUE(needed > 32u);
    PASS();
}

TEST(foundation_carrier_exports_pack_and_whole_machine_routes) {
    hala_fp_foundation_carrier_t carrier;
    char json[4096];
    size_t needed = 0u;

    ASSERT_EQ(hala_fp_get_foundation_carrier(&carrier), HALA_OK);
    ASSERT_TRUE(strcmp(carrier.packet_id, "P1-FLOAT-MODEL-001") == 0);
    ASSERT_TRUE(strcmp(carrier.stage, "foundation_freeze") == 0);
    ASSERT_TRUE(strcmp(carrier.result_object_pack_id, "float_model_result_object_pack") == 0);
    ASSERT_TRUE(strcmp(carrier.diagnostic_cache_pack_id, "float_model_diagnostic_cache_pack") == 0);
    ASSERT_TRUE(strcmp(carrier.workspace_entry_id, "workspace_entry.numeric_float_model") == 0);
    ASSERT_EQ(carrier.formal_object_count, 4u);
    ASSERT_NOT_NULL(carrier.formal_object_routes);

    ASSERT_TRUE(strcmp(carrier.formal_object_routes[0].object_id, "precision_family_declaration") == 0);
    ASSERT_TRUE(strcmp(carrier.formal_object_routes[1].object_id, "rounding_mode_snapshot") == 0);
    ASSERT_TRUE(strcmp(carrier.formal_object_routes[2].object_id, "exception_flag_record") == 0);
    ASSERT_TRUE(strcmp(carrier.formal_object_routes[3].object_id, "reference_comparison_archive") == 0);
    ASSERT_TRUE(s_contains(
        carrier.formal_object_routes[3].project_space_route,
        "hala://project/numeric/float-model-assets/reference_comparison_archive"
    ));

    ASSERT_EQ(hala_fp_export_foundation_carrier_json(&carrier, NULL, 0u, &needed), HALA_OK);
    ASSERT_TRUE(needed > 0u);
    ASSERT_EQ(hala_fp_export_foundation_carrier_json(&carrier, json, sizeof(json), &needed), HALA_OK);
    ASSERT_TRUE(s_contains(json, "\"object_id\":\"float_model_foundation_carrier\""));
    ASSERT_TRUE(s_contains(json, "\"packet_id\":\"P1-FLOAT-MODEL-001\""));
    ASSERT_TRUE(s_contains(json, "\"result_object_pack_id\":\"float_model_result_object_pack\""));
    ASSERT_TRUE(s_contains(json, "\"diagnostic_cache_pack_id\":\"float_model_diagnostic_cache_pack\""));
    ASSERT_TRUE(s_contains(json, "\"workspace_entry_id\":\"workspace_entry.numeric_float_model\""));
    ASSERT_TRUE(s_contains(json, "\"runtime.error_model\""));
    ASSERT_TRUE(s_contains(json, "\"precision_family_declaration\""));
    ASSERT_TRUE(s_contains(json, "\"rounding_mode_snapshot\""));
    ASSERT_TRUE(s_contains(json, "\"exception_flag_record\""));
    ASSERT_TRUE(s_contains(json, "\"reference_comparison_archive\""));
    ASSERT_TRUE(s_contains(json, "\"desktop_shell_workspace\""));
    ASSERT_TRUE(s_contains(json, "\"task_scheduler\""));
    ASSERT_TRUE(s_contains(json, "\"project_space\""));

    ASSERT_EQ(hala_fp_export_foundation_carrier_json(&carrier, json, 64u, &needed), HALA_ERR_INVALID_ARG);
    ASSERT_TRUE(needed > 64u);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_numeric_float_model");

    RUN_TEST(classification_and_family_queries_work);
    RUN_TEST(rounding_safe_compare_and_epsilon_helpers_work);
    RUN_TEST(round_mode_exception_and_reference_compare_work);
    RUN_TEST(env_and_error_metrics_work);
    RUN_TEST(exception_mask_reset_and_env_restore_work);
    RUN_TEST(teaching_and_repro_samples_match_acceptance_intent);
    RUN_TEST(wide_precision_proxy_and_negative_tolerance_normalization_work);
    RUN_TEST(round_snapshot_switch_count_only_tracks_mode_changes);
    RUN_TEST(external_round_mode_changes_update_snapshot_history);
    RUN_TEST(reference_compare_batch_validation_supports_internal_gate);
    RUN_TEST(native_reference_compare_batch_probe_preserves_baseline_state);
    RUN_TEST(exception_detail_tracks_first_and_last_trigger_values);
    RUN_TEST(native_exception_batch_replay_preserves_baseline_state);
    RUN_TEST(native_round_snapshot_benchmark_and_clean_exception_baseline_work);
    RUN_TEST(native_wide_descriptor_f80_dd_and_f128_qd_compare_work);
    RUN_TEST(formal_object_json_exports_close_bridge_level_object_loop);
    RUN_TEST(foundation_carrier_exports_pack_and_whole_machine_routes);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
