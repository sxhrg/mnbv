#include "hola/timeline/sequence_governance.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

using namespace hola;
using namespace hola::timeline;

namespace {

[[noreturn]] void fail(const std::string& message) {
    std::cerr << message << std::endl;
    std::exit(1);
}

void require(bool condition, const std::string& message) {
    if (!condition) {
        fail(message);
    }
}

bool contains_lock(const std::vector<SequenceGovernanceLockKind>& locks,
                   SequenceGovernanceLockKind lock) {
    return std::find(locks.begin(), locks.end(), lock) != locks.end();
}

void assert_duplicate_template_registration_is_rejected() {
    SequenceSpecRegistry registry;

    SequenceSpecTemplate spec;
    spec.id = "team.master";
    spec.name = "Team Master";
    spec.category = "Team";
    spec.scope = SequenceTemplateScope::TeamTemplate;
    spec.overrides.width = 2048;
    spec.overrides.height = 858;

    auto first = registry.register_template(spec);
    require(first.ok(), "first template registration should succeed");

    auto duplicate = registry.register_template(spec);
    require(!duplicate.ok(), "duplicate template registration should fail");
    require(duplicate.error().code() == StatusCode::AlreadyExists,
            "duplicate template registration should surface AlreadyExists");
}

void assert_template_resolution_applies_inheritance() {
    SequenceSpecRegistry registry;

    SequenceSpecTemplate base;
    base.id = "show.base";
    base.name = "Show Base";
    base.category = "Show";
    base.scope = SequenceTemplateScope::ShowTemplate;
    base.overrides.width = 3840;
    base.overrides.height = 2160;
    base.overrides.frame_rate = Rational(24, 1);
    base.overrides.governance.program_spec_name = "uhd-master";
    require(registry.register_template(base).ok(),
            "base template registration should succeed");

    SequenceSpecTemplate child;
    child.id = "show.review";
    child.name = "Show Review";
    child.category = "Show";
    child.scope = SequenceTemplateScope::ShowTemplate;
    child.inherits_from_template_id = "show.base";
    child.overrides.preview_width = 1280;
    child.overrides.preview_height = 720;
    child.overrides.governance.review_profile_name = "daily";
    require(registry.register_template(child).ok(),
            "child template registration should succeed");

    auto resolved = registry.resolve_template("show.review");
    require(resolved.ok(), "resolving child template should succeed");

    const auto& value = resolved.value();
    require(value.settings.width == 3840 && value.settings.height == 2160,
            "resolved template should inherit raster size from its parent");
    require(value.settings.preview_width == 1280 &&
                value.settings.preview_height == 720,
            "resolved template should preserve child preview overrides");
    require(value.settings.governance.program_spec_name == "uhd-master",
            "resolved template should inherit governance fields");
    require(value.settings.governance.review_profile_name == "daily",
            "resolved template should apply child governance overrides");
    require(value.settings.governance.template_id == "show.review",
            "resolved template should bind governance to the resolved template id");
    require(value.settings.governance.inherited_template_id == "show.base",
            "resolved template should preserve inheritance lineage");
    require(value.inheritance_chain.size() >= 2 &&
                value.inheritance_chain[value.inheritance_chain.size() - 2] == "show.base" &&
                value.inheritance_chain.back() == "show.review",
            "inheritance chain should end with parent -> child");
}

void assert_change_assessment_reports_locks_and_impacts() {
    SequenceSettings current;
    current.name = "Review Cut";
    current.width = 1920;
    current.height = 1080;
    current.preview_width = 960;
    current.preview_height = 540;
    current.governance.sequence_spec_locked = true;

    SequenceSettings proposed = current;
    proposed.width = 2048;
    proposed.preview_width = 1024;

    const auto report = assess_sequence_spec_change(current, proposed);
    require(report.has_changes(), "spec report should detect raster changes");
    require(!report.can_apply(),
            "sequence spec lock should block raster changes");
    require(contains_lock(report.blocking_locks, SequenceGovernanceLockKind::SequenceSpec),
            "spec report should record the sequence lock");
    require(report.summary.invalidate_proxy,
            "raster changes should invalidate proxies");
    require(report.summary.invalidate_cache,
            "raster changes should invalidate cache");
    require(report.summary.relayout_subtitles,
            "raster changes should relayout subtitles");

    const std::string exported = export_sequence_spec_change_report(report);
    require(exported.find("raster_size") != std::string::npos,
            "exported change report should include the raster diff");
    require(exported.find("sequence_spec") != std::string::npos,
            "exported change report should include the blocking lock");
}

void assert_apply_and_rollback_change_restores_sequence_state() {
    SequenceSettings initial;
    initial.name = "Cut";
    initial.width = 1920;
    initial.height = 1080;
    initial.frame_rate = Rational(24, 1);

    Sequence sequence(initial);

    SequenceSettings proposed = initial;
    proposed.name = "Cut v2";
    proposed.width = 1280;
    proposed.height = 720;
    proposed.frame_rate = Rational(30000, 1001);
    proposed.governance.review_profile_name = "daily";

    auto transaction = apply_sequence_spec_change(sequence, proposed);
    require(transaction.ok(), "applying an unlocked spec change should succeed");
    require(sequence.settings().name == "Cut v2",
            "applied settings should update the sequence name");
    require(sequence.settings().width == 1280 &&
                sequence.settings().height == 720,
            "applied settings should update the raster size");
    require(sequence.settings().governance.review_profile_name == "daily",
            "applied settings should update governance metadata");

    auto rollback = rollback_sequence_spec_change(sequence, transaction.value());
    require(rollback.ok(), "rolling back the transaction should succeed");
    require(sequence.settings().name == "Cut",
            "rollback should restore the original sequence name");
    require(sequence.settings().width == 1920 &&
                sequence.settings().height == 1080,
            "rollback should restore the original raster size");
    require(sequence.settings().frame_rate == Rational(24, 1),
            "rollback should restore the original frame rate");
}

void assert_create_sequence_from_template_uses_resolved_settings() {
    SequenceSpecRegistry registry;

    SequenceSpecTemplate spec;
    spec.id = "team.delivery";
    spec.name = "Team Delivery";
    spec.category = "Team";
    spec.scope = SequenceTemplateScope::TeamTemplate;
    spec.overrides.name = "Delivery Sequence";
    spec.overrides.width = 4096;
    spec.overrides.height = 2160;
    spec.overrides.governance.delivery_spec_name = "dcp";
    require(registry.register_template(spec).ok(),
            "delivery template registration should succeed");

    SequenceManager manager;
    auto created = create_sequence_from_template(manager, registry, "team.delivery");
    require(created.ok(), "creating a sequence from a registered template should succeed");
    require(created.value() != nullptr, "created sequence pointer should be non-null");
    require(manager.count() == 1, "manager should own the created sequence");
    require(created.value()->settings().name == "Delivery Sequence",
            "created sequence should inherit the template display name");
    require(created.value()->settings().width == 4096 &&
                created.value()->settings().height == 2160,
            "created sequence should inherit the template raster size");
    require(created.value()->settings().governance.template_id == "team.delivery",
            "created sequence should preserve template governance binding");
    require(created.value()->settings().governance.delivery_spec_name == "dcp",
            "created sequence should preserve delivery governance settings");
}

} // namespace

int main() {
    assert_duplicate_template_registration_is_rejected();
    assert_template_resolution_applies_inheritance();
    assert_change_assessment_reports_locks_and_impacts();
    assert_apply_and_rollback_change_restores_sequence_state();
    assert_create_sequence_from_template_uses_resolved_settings();
    std::cout << "sequence_governance_smoke_ok" << std::endl;
    return 0;
}
