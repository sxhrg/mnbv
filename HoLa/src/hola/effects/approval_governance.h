#pragma once

#include "hola/core/stable_id.h"
#include "hola/core/status.h"
#include "hola/core/types.h"
#include "hola/node/object_model.h"

#include <memory>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace hola::effects {

enum class ApprovalState : i32 {
    Draft = 0,
    Submitted,
    InReview,
    ChangesRequested,
    Approved,
    Rejected,
    Archived,
    Superseded,
};

const char* approval_state_name(ApprovalState state);
bool approval_state_is_terminal(ApprovalState state);

struct ApprovalTicket {
    StableId ticket_id = StableId::generate();
    node::ObjectRef target;
    ApprovalState state = ApprovalState::Submitted;
    std::string workflow_name = "default";
    StableId supersedes_ticket_id;
    StableId approved_version_id;
    i64 created_at = 0;
    i64 updated_at = 0;

    bool applies_to_exact(const node::ObjectRef& object) const;
    bool is_terminal() const;
    Result<void> validate() const;
    node::ObjectRef to_ref() const;
};

class ApprovalGovernanceHub {
public:
    ApprovalGovernanceHub() = default;

    Result<std::shared_ptr<ApprovalTicket>> create_ticket(const node::ObjectRef& target,
                                                          std::string workflow_name = "default",
                                                          StableId supersedes_ticket_id = {});
    std::shared_ptr<ApprovalTicket> find_ticket(const StableId& ticket_id) const;
    std::vector<std::shared_ptr<ApprovalTicket>> all_tickets() const;
    std::vector<std::shared_ptr<ApprovalTicket>> tickets_for_object(const node::ObjectRef& object) const;
    Result<bool> remove_ticket(const StableId& ticket_id);
    Result<size_t> remove_tickets_for_object(const node::ObjectRef& object);
    Result<ApprovalState> state_for_exact(const node::ObjectRef& object) const;
    Result<void> set_ticket_state(const StableId& ticket_id,
                                  ApprovalState state,
                                  StableId approved_version_id = {});

    size_t ticket_count() const;
    void clear();

private:
    mutable std::shared_mutex mutex_;
    std::unordered_map<StableId, std::shared_ptr<ApprovalTicket>, StableIdHash> tickets_;
};

void register_approval_governance_types();

} // namespace hola::effects
