#include "hola/effects/approval_governance.h"

#include "hola/core/type_meta.h"

#include <algorithm>
#include <chrono>
#include <mutex>
#include <unordered_set>

namespace hola::effects {
namespace {

template <typename T>
void register_named_type(std::string_view name) {
    auto status = TypeRegistry::instance().register_type(make_type_meta<T>(std::string(name)));
    if (!status.ok() && status.code() != StatusCode::AlreadyExists) {
        // Best-effort metadata registration.
    }
}

i64 now_ms() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

bool ticket_less(const std::shared_ptr<ApprovalTicket>& lhs,
                 const std::shared_ptr<ApprovalTicket>& rhs) {
    if (!lhs) return static_cast<bool>(rhs);
    if (!rhs) return false;
    if (lhs->updated_at != rhs->updated_at) return lhs->updated_at < rhs->updated_at;
    if (lhs->created_at != rhs->created_at) return lhs->created_at < rhs->created_at;
    return lhs->ticket_id < rhs->ticket_id;
}

std::shared_ptr<ApprovalTicket> latest_effective_ticket(
    const std::vector<std::shared_ptr<ApprovalTicket>>& tickets) {
    std::unordered_set<StableId, StableIdHash> superseded_ticket_ids;
    for (const auto& ticket : tickets) {
        if (ticket && !ticket->supersedes_ticket_id.is_nil()) {
            superseded_ticket_ids.insert(ticket->supersedes_ticket_id);
        }
    }

    std::shared_ptr<ApprovalTicket> latest;
    auto consider = [&](const std::shared_ptr<ApprovalTicket>& ticket) {
        if (!ticket) {
            return;
        }
        if (!latest || ticket_less(latest, ticket)) {
            latest = ticket;
        }
    };

    for (const auto& ticket : tickets) {
        if (!ticket ||
            superseded_ticket_ids.find(ticket->ticket_id) != superseded_ticket_ids.end()) {
            continue;
        }
        consider(ticket);
    }
    if (latest) {
        return latest;
    }

    for (const auto& ticket : tickets) {
        consider(ticket);
    }
    return latest;
}

} // namespace

const char* approval_state_name(ApprovalState state) {
    switch (state) {
    case ApprovalState::Draft: return "draft";
    case ApprovalState::Submitted: return "submitted";
    case ApprovalState::InReview: return "in_review";
    case ApprovalState::ChangesRequested: return "changes_requested";
    case ApprovalState::Approved: return "approved";
    case ApprovalState::Rejected: return "rejected";
    case ApprovalState::Archived: return "archived";
    case ApprovalState::Superseded: return "superseded";
    }
    return "draft";
}

bool approval_state_is_terminal(ApprovalState state) {
    return state == ApprovalState::Approved || state == ApprovalState::Rejected ||
           state == ApprovalState::Archived || state == ApprovalState::Superseded;
}

bool ApprovalTicket::applies_to_exact(const node::ObjectRef& object) const {
    return target.has_version() && target.matches_exact(object);
}

bool ApprovalTicket::is_terminal() const {
    return approval_state_is_terminal(state);
}

Result<void> ApprovalTicket::validate() const {
    if (ticket_id.is_nil()) {
        return Status::invalid_argument("approval ticket id cannot be nil", "effects.approval_governance");
    }
    HOLA_TRY(target.validate());
    if (workflow_name.empty()) {
        return Status::invalid_argument("approval ticket workflow name cannot be empty", "effects.approval_governance");
    }
    if (updated_at < created_at) {
        return Status::failed_precondition("approval ticket updated time cannot precede created time", "effects.approval_governance");
    }
    return {};
}

node::ObjectRef ApprovalTicket::to_ref() const {
    return node::make_internal_ref(node::ObjectKind::ApprovalTicket,
                                   ticket_id,
                                   {},
                                   "hola.effects.ApprovalTicket",
                                   "hola.effects.approval_ticket");
}

Result<std::shared_ptr<ApprovalTicket>> ApprovalGovernanceHub::create_ticket(const node::ObjectRef& target,
                                                                              std::string workflow_name,
                                                                              StableId supersedes_ticket_id) {
    HOLA_TRY(target.validate());
    if (workflow_name.empty()) {
        return Status::invalid_argument("approval workflow name cannot be empty", "effects.approval_governance");
    }

    auto ticket = std::make_shared<ApprovalTicket>();
    ticket->target = target;
    ticket->workflow_name = std::move(workflow_name);
    ticket->supersedes_ticket_id = supersedes_ticket_id;
    ticket->created_at = now_ms();
    ticket->updated_at = ticket->created_at;
    if (target.has_version()) ticket->approved_version_id = target.version_id;
    HOLA_TRY(ticket->validate());

    std::unique_lock<std::shared_mutex> lock(mutex_);
    if (!supersedes_ticket_id.is_nil() && tickets_.find(supersedes_ticket_id) == tickets_.end()) {
        return Status::not_found("superseded approval ticket was not found", "effects.approval_governance");
    }
    tickets_[ticket->ticket_id] = ticket;
    return ticket;
}

std::shared_ptr<ApprovalTicket> ApprovalGovernanceHub::find_ticket(const StableId& ticket_id) const {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    auto it = tickets_.find(ticket_id);
    return it != tickets_.end() ? it->second : nullptr;
}

std::vector<std::shared_ptr<ApprovalTicket>> ApprovalGovernanceHub::all_tickets() const {
    std::vector<std::shared_ptr<ApprovalTicket>> result;
    std::shared_lock<std::shared_mutex> lock(mutex_);
    result.reserve(tickets_.size());
    for (const auto& [ticket_id, ticket] : tickets_) {
        (void)ticket_id;
        if (ticket) {
            result.push_back(ticket);
        }
    }
    std::sort(result.begin(), result.end(), ticket_less);
    return result;
}

std::vector<std::shared_ptr<ApprovalTicket>> ApprovalGovernanceHub::tickets_for_object(const node::ObjectRef& object) const {
    std::vector<std::shared_ptr<ApprovalTicket>> result;
    std::shared_lock<std::shared_mutex> lock(mutex_);
    for (const auto& [ticket_id, ticket] : tickets_) {
        (void)ticket_id;
        if (ticket && ticket->target.matches(object)) result.push_back(ticket);
    }
    std::sort(result.begin(), result.end(), ticket_less);
    return result;
}

Result<bool> ApprovalGovernanceHub::remove_ticket(const StableId& ticket_id) {
    if (ticket_id.is_nil()) {
        return Status::invalid_argument("approval ticket id cannot be nil", "effects.approval_governance");
    }

    std::unique_lock<std::shared_mutex> lock(mutex_);
    auto it = tickets_.find(ticket_id);
    if (it == tickets_.end()) {
        return false;
    }
    tickets_.erase(it);
    return true;
}

Result<size_t> ApprovalGovernanceHub::remove_tickets_for_object(const node::ObjectRef& object) {
    HOLA_TRY(object.validate());

    std::unique_lock<std::shared_mutex> lock(mutex_);
    size_t removed = 0;
    for (auto it = tickets_.begin(); it != tickets_.end();) {
        if (it->second && it->second->target.matches(object)) {
            it = tickets_.erase(it);
            ++removed;
            continue;
        }
        ++it;
    }
    return removed;
}

Result<ApprovalState> ApprovalGovernanceHub::state_for_exact(const node::ObjectRef& object) const {
    HOLA_TRY(object.validate());
    auto tickets = tickets_for_object(object);
    if (tickets.empty()) {
        return Status::not_found("approval state not found for object", "effects.approval_governance");
    }
    auto latest = latest_effective_ticket(tickets);
    if (!latest) {
        return Status::not_found("approval state not found for object", "effects.approval_governance");
    }
    return latest->state;
}

Result<void> ApprovalGovernanceHub::set_ticket_state(const StableId& ticket_id,
                                                     ApprovalState state,
                                                     StableId approved_version_id) {
    std::unique_lock<std::shared_mutex> lock(mutex_);
    auto it = tickets_.find(ticket_id);
    if (it == tickets_.end() || !it->second) {
        return Status::not_found("approval ticket not found", "effects.approval_governance");
    }
    it->second->state = state;
    if (!approved_version_id.is_nil()) {
        it->second->approved_version_id = approved_version_id;
    } else if (state == ApprovalState::Approved && it->second->target.has_version()) {
        it->second->approved_version_id = it->second->target.version_id;
    }
    it->second->updated_at = now_ms();
    return it->second->validate();
}

size_t ApprovalGovernanceHub::ticket_count() const {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    return tickets_.size();
}

void ApprovalGovernanceHub::clear() {
    std::unique_lock<std::shared_mutex> lock(mutex_);
    tickets_.clear();
}

void register_approval_governance_types() {
    static std::once_flag once;
    std::call_once(once, []() {
        node::register_object_model_types();
        register_named_type<ApprovalTicket>("hola.effects.ApprovalTicket");
    });
}

} // namespace hola::effects
