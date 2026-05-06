#pragma once

#include "hola/editing/edit_history.h"
#include "hola/timeline/asset_ingest.h"

namespace hola::editing {

using TimelineIngressValidationProfile = ::hola::timeline::AssetIngressValidationProfile;
using TimelineIngressValidator = ::hola::timeline::AssetIngressValidator;
using TimelineIngressDisposition = ::hola::timeline::PlacementPreviewDisposition;
using TimelineIngressPreflightItem = ::hola::timeline::BatchPlacementPreflightItem;
using TimelineIngressPreflightSummary = ::hola::timeline::BatchPlacementPreflightSummary;
using TimelineIngressPreflightReport = ::hola::timeline::BatchPlacementPreflightReport;

class TimelineIngressSession {
public:
    explicit TimelineIngressSession(::hola::timeline::AssetIngress& ingress,
                                    EditHistory* history = nullptr,
                                    TimelineIngressValidationProfile profile = {});

    Result<TimelineIngressPreflightReport> preflight(
        const ::hola::timeline::BatchPlacementRequest& request) const;

    Result<::hola::timeline::BatchPlacementResult> place(
        const ::hola::timeline::BatchPlacementRequest& request);

    TimelineIngressValidator& validator() { return validator_; }
    const TimelineIngressValidator& validator() const { return validator_; }

private:
    ::hola::timeline::AssetIngress* ingress_ = nullptr;
    EditHistory* history_ = nullptr;
    TimelineIngressValidator validator_;
};

inline TimelineIngressSession::TimelineIngressSession(
    ::hola::timeline::AssetIngress& ingress,
    EditHistory* history,
    TimelineIngressValidationProfile profile)
    : ingress_(&ingress)
    , history_(history)
    , validator_(profile) {}

inline Result<TimelineIngressPreflightReport> TimelineIngressSession::preflight(
    const ::hola::timeline::BatchPlacementRequest& request) const {
    if (!ingress_) {
        return Status::failed_precondition("Timeline ingress session is not attached",
                                           "editing.timeline_ingress");
    }
    return ingress_->preflight(request, &validator_);
}

inline Result<::hola::timeline::BatchPlacementResult> TimelineIngressSession::place(
    const ::hola::timeline::BatchPlacementRequest& request) {
    if (!ingress_) {
        return Status::failed_precondition("Timeline ingress session is not attached",
                                           "editing.timeline_ingress");
    }

    auto result = ingress_->place(request, &validator_);
    if (!result.ok()) {
        return result.error();
    }

    if (history_ && request.sequence && !result.value().placed.empty()) {
        history_->record("timeline_ingest",
                         "Placed " + std::to_string(result.value().placed.size())
                             + " item(s) into " + request.sequence->name());
    }

    return result;
}

} // namespace hola::editing
