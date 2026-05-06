#include "hola/audio/audio_project_model.h"
#include "hola/audio/audio_project_model_internal.h"

#include <algorithm>
#include <functional>
#include <unordered_map>
#include <unordered_set>

namespace hola::audio {
namespace {

constexpr std::string_view kAudioProjectModelDomain = "audio_project_model";

struct AudioIdentityVersionKey {
    AudioProjectObjectKind kind = AudioProjectObjectKind::None;
    StableId object_id;
    AudioVersionId version_id;

    bool operator==(const AudioIdentityVersionKey& other) const {
        return kind == other.kind && object_id == other.object_id && version_id == other.version_id;
    }
};

struct AudioIdentityVersionKeyHash {
    size_t operator()(const AudioIdentityVersionKey& key) const {
        size_t hash = StableIdHash{}(key.object_id);
        hash ^= TypedIdHash<AudioVersionIdTag>{}(key.version_id) + 0x9e3779b9u + (hash << 6u) + (hash >> 2u);
        hash ^= std::hash<i32>{}(static_cast<i32>(key.kind)) + 0x9e3779b9u + (hash << 6u) + (hash >> 2u);
        return hash;
    }
};

struct AudioObjectKey {
    AudioProjectObjectKind kind = AudioProjectObjectKind::None;
    StableId object_id;

    bool operator==(const AudioObjectKey& other) const {
        return kind == other.kind && object_id == other.object_id;
    }
};

struct AudioObjectKeyHash {
    size_t operator()(const AudioObjectKey& key) const {
        size_t hash = StableIdHash{}(key.object_id);
        hash ^= std::hash<i32>{}(static_cast<i32>(key.kind)) + 0x9e3779b9u + (hash << 6u) + (hash >> 2u);
        return hash;
    }
};

AudioIdentityVersionKey make_identity_version_key(const AudioIdentityRef& ref) {
    return {ref.object.kind, ref.object.id, ref.version_id};
}

AudioObjectKey make_object_key(const AudioIdentityRef& ref) {
    return {ref.object.kind, ref.object.id};
}

bool timeline_binding_required(AudioProjectObjectKind kind) {
    return kind == AudioProjectObjectKind::Session || kind == AudioProjectObjectKind::Track ||
           kind == AudioProjectObjectKind::Clip ||
           kind == AudioProjectObjectKind::MediaReference;
}

AudioTimelineObjectKind expected_timeline_kind(AudioProjectObjectKind kind) {
    switch (kind) {
    case AudioProjectObjectKind::Session:
        return AudioTimelineObjectKind::Session;
    case AudioProjectObjectKind::Track:
        return AudioTimelineObjectKind::Track;
    case AudioProjectObjectKind::Clip:
        return AudioTimelineObjectKind::Clip;
    case AudioProjectObjectKind::MediaReference:
        return AudioTimelineObjectKind::MediaReference;
    default:
        return AudioTimelineObjectKind::None;
    }
}

Result<void> validate_reference_states(AudioApprovalState approval_state,
                                       AudioDeliveryState delivery_state) {
    const bool requires_approval =
        delivery_state == AudioDeliveryState::ReadyForDelivery ||
        delivery_state == AudioDeliveryState::Delivered ||
        delivery_state == AudioDeliveryState::Published ||
        delivery_state == AudioDeliveryState::Archived;
    if (requires_approval && approval_state != AudioApprovalState::Approved) {
        return Status::failed_precondition("Deliverable audio references must point to approved versions",
                                           std::string(kAudioProjectModelDomain));
    }
    if (approval_state == AudioApprovalState::Superseded &&
        delivery_state != AudioDeliveryState::Working &&
        delivery_state != AudioDeliveryState::Archived) {
        return Status::failed_precondition("Superseded audio references may only be working or archived",
                                           std::string(kAudioProjectModelDomain));
    }
    return {};
}

bool is_formal_delivery_state(AudioDeliveryState state) {
    return state == AudioDeliveryState::ReadyForDelivery ||
           state == AudioDeliveryState::Delivered ||
           state == AudioDeliveryState::Published ||
           state == AudioDeliveryState::Archived;
}

Result<void> register_unique_timeline_binding(
    const AudioTimelineBinding& binding,
    std::unordered_set<StableId, StableIdHash>& seen_timeline_ids,
    std::string_view object_name) {
    if (!binding.is_valid()) {
        return {};
    }
    if (!seen_timeline_ids.insert(binding.timeline_object_id).second) {
        return Status::failed_precondition(std::string(object_name) +
                                               " reuses a formal timeline object binding",
                                           std::string(kAudioProjectModelDomain));
    }
    return {};
}

Result<void> validate_same_identity_root(const AudioIdentityRef& expected_root,
                                         const AudioIdentityRef& child,
                                         std::string_view object_name) {
    if (child.database_id != expected_root.database_id || child.project_id != expected_root.project_id) {
        return Status::failed_precondition(std::string(object_name) +
                                               " points to a different audio project database",
                                           std::string(kAudioProjectModelDomain));
    }
    return {};
}

Result<void> validate_version_link_kind(const AudioVersionedObjectLink& link,
                                        AudioProjectObjectKind expected_kind,
                                        std::string_view object_name) {
    HOLA_TRY(link.validate());
    if (link.object.kind != expected_kind) {
        return Status::failed_precondition(std::string(object_name) + " points to the wrong audio object kind",
                                           std::string(kAudioProjectModelDomain));
    }
    return {};
}

template <typename LinkRange>
Result<void> validate_unique_links(const LinkRange& links,
                                   AudioProjectObjectKind expected_kind,
                                   std::string_view object_name) {
    std::unordered_set<StableId, StableIdHash> seen_ids;
    std::unordered_set<StableId, StableIdHash> seen_timeline_ids;
    for (const auto& link : links) {
        HOLA_TRY(validate_version_link_kind(link, expected_kind, object_name));
        if (!seen_ids.insert(link.object.id).second) {
            return Status::failed_precondition(std::string(object_name) + " contains duplicate audio objects",
                                               std::string(kAudioProjectModelDomain));
        }
        HOLA_TRY(register_unique_timeline_binding(link.timeline_binding,
                                                  seen_timeline_ids,
                                                  object_name));
    }
    return {};
}

template <typename Id, typename Hash>
Result<void> validate_id_version_pairs(const std::vector<Id>& ids,
                                       const std::vector<AudioVersionId>& versions,
                                       std::string_view label) {
    if (ids.size() != versions.size()) {
        return Status::invalid_argument(std::string(label) + " ids and versions must match in size",
                                        std::string(kAudioProjectModelDomain));
    }

    std::unordered_set<Id, Hash> seen_ids;
    seen_ids.reserve(ids.size());
    for (size_t index = 0; index < ids.size(); ++index) {
        if (ids[index].is_nil() || versions[index].is_nil()) {
            return Status::invalid_argument(std::string(label) + " contains a nil identifier",
                                            std::string(kAudioProjectModelDomain));
        }
        if (!seen_ids.insert(ids[index]).second) {
            return Status::already_exists(std::string(label) + " contains duplicate identifiers",
                                          std::string(kAudioProjectModelDomain));
        }
    }
    return {};
}

template <typename Id, typename Hash>
Result<void> validate_distinct_id_version_pairs(const std::vector<Id>& ids,
                                                const std::vector<AudioVersionId>& versions,
                                                std::string_view label) {
    if (ids.size() != versions.size()) {
        return Status::invalid_argument(std::string(label) + " ids and versions must match in size",
                                        std::string(kAudioProjectModelDomain));
    }

    std::unordered_map<Id, std::unordered_set<AudioVersionId, TypedIdHash<AudioVersionIdTag>>, Hash>
        seen_versions;
    seen_versions.reserve(ids.size());
    for (size_t index = 0; index < ids.size(); ++index) {
        if (ids[index].is_nil() || versions[index].is_nil()) {
            return Status::invalid_argument(std::string(label) + " contains a nil identifier",
                                            std::string(kAudioProjectModelDomain));
        }
        auto& versions_for_id = seen_versions[ids[index]];
        if (!versions_for_id.insert(versions[index]).second) {
            return Status::already_exists(
                std::string(label) + " contains duplicate identifier/version pairs",
                std::string(kAudioProjectModelDomain));
        }
    }
    return {};
}

Result<void> collect_clip_identity_timeline_bindings(
    const AudioClipIdentityNode& node,
    std::unordered_set<StableId, StableIdHash>& seen_timeline_ids) {
    HOLA_TRY(register_unique_timeline_binding(node.clip.timeline_binding,
                                              seen_timeline_ids,
                                              "Audio clip identity node"));
    for (const auto& reference : node.media_references) {
        HOLA_TRY(register_unique_timeline_binding(reference.timeline_binding,
                                                  seen_timeline_ids,
                                                  "Audio clip identity node"));
    }
    return {};
}

Result<void> collect_track_identity_timeline_bindings(
    const AudioTrackIdentityNode& node,
    std::unordered_set<StableId, StableIdHash>& seen_timeline_ids) {
    HOLA_TRY(register_unique_timeline_binding(node.track.timeline_binding,
                                              seen_timeline_ids,
                                              "Audio track identity node"));
    for (const auto& clip_node : node.clips) {
        HOLA_TRY(collect_clip_identity_timeline_bindings(clip_node, seen_timeline_ids));
    }
    return {};
}

Result<void> collect_session_identity_timeline_bindings(
    const AudioSessionIdentityGraph& graph,
    std::unordered_set<StableId, StableIdHash>& seen_timeline_ids) {
    HOLA_TRY(register_unique_timeline_binding(graph.session.timeline_binding,
                                              seen_timeline_ids,
                                              "Audio session identity graph"));
    for (const auto& track_node : graph.tracks) {
        HOLA_TRY(collect_track_identity_timeline_bindings(track_node, seen_timeline_ids));
    }
    return {};
}

} // namespace

const char* audio_project_object_kind_name(AudioProjectObjectKind kind) {
    switch (kind) {
    case AudioProjectObjectKind::None:
        return "none";
    case AudioProjectObjectKind::Session:
        return "session";
    case AudioProjectObjectKind::Track:
        return "track";
    case AudioProjectObjectKind::Clip:
        return "clip";
    case AudioProjectObjectKind::MediaSource:
        return "media_source";
    case AudioProjectObjectKind::MediaReference:
        return "media_reference";
    case AudioProjectObjectKind::Project:
        return "project";
    }
    return "unknown";
}

const char* audio_timeline_object_kind_name(AudioTimelineObjectKind kind) {
    switch (kind) {
    case AudioTimelineObjectKind::None:
        return "none";
    case AudioTimelineObjectKind::Session:
        return "session";
    case AudioTimelineObjectKind::Track:
        return "track";
    case AudioTimelineObjectKind::Clip:
        return "clip";
    case AudioTimelineObjectKind::MediaReference:
        return "media_reference";
    }
    return "unknown";
}

const char* audio_approval_state_name(AudioApprovalState state) {
    switch (state) {
    case AudioApprovalState::Draft:
        return "draft";
    case AudioApprovalState::InReview:
        return "in_review";
    case AudioApprovalState::ChangesRequested:
        return "changes_requested";
    case AudioApprovalState::Approved:
        return "approved";
    case AudioApprovalState::Rejected:
        return "rejected";
    case AudioApprovalState::Superseded:
        return "superseded";
    }
    return "unknown";
}

const char* audio_delivery_state_name(AudioDeliveryState state) {
    switch (state) {
    case AudioDeliveryState::Working:
        return "working";
    case AudioDeliveryState::ReadyForDelivery:
        return "ready_for_delivery";
    case AudioDeliveryState::Delivered:
        return "delivered";
    case AudioDeliveryState::Published:
        return "published";
    case AudioDeliveryState::Archived:
        return "archived";
    case AudioDeliveryState::Recalled:
        return "recalled";
    }
    return "unknown";
}

const char* audio_track_role_name(AudioTrackRole role) {
    switch (role) {
    case AudioTrackRole::Dialogue:
        return "dialogue";
    case AudioTrackRole::Music:
        return "music";
    case AudioTrackRole::Effects:
        return "effects";
    case AudioTrackRole::Foley:
        return "foley";
    case AudioTrackRole::VoiceOver:
        return "voice_over";
    case AudioTrackRole::Ambience:
        return "ambience";
    case AudioTrackRole::Bus:
        return "bus";
    case AudioTrackRole::Master:
        return "master";
    }
    return "unknown";
}

const char* audio_media_origin_name(AudioMediaOrigin origin) {
    switch (origin) {
    case AudioMediaOrigin::ImportedFile:
        return "imported_file";
    case AudioMediaOrigin::ConformedFile:
        return "conformed_file";
    case AudioMediaOrigin::RecordedTake:
        return "recorded_take";
    case AudioMediaOrigin::RenderedStem:
        return "rendered_stem";
    case AudioMediaOrigin::GeneratedAsset:
        return "generated_asset";
    }
    return "unknown";
}

const char* audio_transfer_policy_name(AudioTransferPolicy policy) {
    switch (policy) {
    case AudioTransferPolicy::FormalObjectsOnly:
        return "formal_objects_only";
    }
    return "unknown";
}

const char* audio_formal_state_blocker_kind_name(AudioFormalStateBlockerKind kind) {
    switch (kind) {
    case AudioFormalStateBlockerKind::ApprovalPending:
        return "approval_pending";
    case AudioFormalStateBlockerKind::DeliveryPending:
        return "delivery_pending";
    }
    return "unknown";
}

bool AudioIdentityRef::is_valid() const {
    return !database_id.is_nil() && !project_id.is_nil() && object.is_valid() && !version_id.is_nil() &&
           !interface_name.empty();
}

bool AudioIdentityRef::has_version() const {
    return !version_id.is_nil();
}

bool AudioIdentityRef::has_timeline_binding() const {
    return timeline_binding.is_valid();
}

bool AudioIdentityRef::matches_subject(const AudioObjectHandle& subject) const {
    return object.kind == subject.kind && object.id == subject.id;
}

Result<void> AudioIdentityRef::validate() const {
    if (!is_valid()) {
        return Status::invalid_argument("Audio identity reference is incomplete",
                                        std::string(kAudioProjectModelDomain));
    }
    HOLA_TRY(validate_reference_states(approval_state, delivery_state));

    const AudioTimelineObjectKind expected_binding_kind = expected_timeline_kind(object.kind);
    if (timeline_binding_required(object.kind)) {
        if (!timeline_binding.is_valid() || timeline_binding.timeline_kind != expected_binding_kind) {
            return Status::failed_precondition(
                "Audio identity reference timeline binding does not match the formal object kind",
                std::string(kAudioProjectModelDomain));
        }
    } else if (timeline_binding.is_valid() && expected_binding_kind == AudioTimelineObjectKind::None) {
        return Status::failed_precondition(
            "Audio identity reference carries an unexpected timeline binding",
            std::string(kAudioProjectModelDomain));
    }
    return {};
}

Result<void> AudioVersionTreeNode::validate() const {
    HOLA_TRY(version.validate());
    if (label.empty()) {
        return Status::invalid_argument("Audio version tree node label is required",
                                        std::string(kAudioProjectModelDomain));
    }
    if (branch_name.empty()) {
        return Status::invalid_argument("Audio version tree node branch name is required",
                                        std::string(kAudioProjectModelDomain));
    }
    if (created_at_us <= 0 || updated_at_us < created_at_us) {
        return Status::invalid_argument("Audio version tree node timestamps are invalid",
                                        std::string(kAudioProjectModelDomain));
    }
    if (!parent_id.is_nil() && parent_id == version.version_id) {
        return Status::failed_precondition("Audio version tree node cannot parent itself",
                                           std::string(kAudioProjectModelDomain));
    }

    std::unordered_set<AudioVersionId, TypedIdHash<AudioVersionIdTag>> seen_child_ids;
    for (const auto child_id : child_ids) {
        if (child_id.is_nil()) {
            return Status::invalid_argument("Audio version tree node child id is missing",
                                            std::string(kAudioProjectModelDomain));
        }
        if (child_id == version.version_id) {
            return Status::failed_precondition("Audio version tree node cannot own itself as a child",
                                               std::string(kAudioProjectModelDomain));
        }
        if (!seen_child_ids.insert(child_id).second) {
            return Status::failed_precondition("Audio version tree node child list contains duplicates",
                                               std::string(kAudioProjectModelDomain));
        }
    }

    if (is_head_version && !is_branch_head) {
        return Status::failed_precondition("Audio head version must also be a branch head",
                                           std::string(kAudioProjectModelDomain));
    }
    if (is_head_version && !child_ids.empty()) {
        return Status::failed_precondition("Audio head version must not have children",
                                           std::string(kAudioProjectModelDomain));
    }
    if (is_latest_approved && version.approval_state != AudioApprovalState::Approved) {
        return Status::failed_precondition("Audio latest-approved version tree node must be approved",
                                           std::string(kAudioProjectModelDomain));
    }
    if (is_latest_deliverable &&
        (version.approval_state != AudioApprovalState::Approved ||
         !is_formal_delivery_state(version.delivery_state))) {
        return Status::failed_precondition(
            "Audio latest-deliverable version tree node must be approved for delivery",
            std::string(kAudioProjectModelDomain));
    }
    return {};
}

Result<void> AudioVersionTree::validate() const {
    if (!subject.is_valid()) {
        return Status::invalid_argument("Audio version tree subject is incomplete",
                                        std::string(kAudioProjectModelDomain));
    }
    if (root_version_id.is_nil() || head_version_id.is_nil()) {
        return Status::invalid_argument("Audio version tree identity is incomplete",
                                        std::string(kAudioProjectModelDomain));
    }
    if (nodes.empty()) {
        return Status::failed_precondition("Audio version tree must include at least one version",
                                           std::string(kAudioProjectModelDomain));
    }
    if (!latest_deliverable_version_id.is_nil() && latest_approved_version_id.is_nil()) {
        return Status::failed_precondition(
            "Audio deliverable version tree state requires a latest approved version",
            std::string(kAudioProjectModelDomain));
    }

    std::unordered_map<AudioVersionId,
                       const AudioVersionTreeNode*,
                       TypedIdHash<AudioVersionIdTag>>
        nodes_by_id;
    std::unordered_set<AudioVersionId, TypedIdHash<AudioVersionIdTag>> expected_branch_heads;
    size_t root_count = 0;
    bool saw_head = false;
    bool saw_latest_approved = latest_approved_version_id.is_nil();
    bool saw_latest_deliverable = latest_deliverable_version_id.is_nil();
    const AudioIdentityRef* first_ref = nullptr;

    for (const auto& node : nodes) {
        HOLA_TRY(node.validate());
        if (!node.version.matches_subject(subject)) {
            return Status::failed_precondition("Audio version tree node points to the wrong subject",
                                               std::string(kAudioProjectModelDomain));
        }
        if (!nodes_by_id.emplace(node.version.version_id, &node).second) {
            return Status::failed_precondition("Audio version tree contains duplicate versions",
                                               std::string(kAudioProjectModelDomain));
        }

        if (first_ref == nullptr) {
            first_ref = &node.version;
        } else {
            const bool bindings_match =
                first_ref->has_timeline_binding() == node.version.has_timeline_binding() &&
                (!first_ref->has_timeline_binding() ||
                 (first_ref->timeline_binding.timeline_kind ==
                      node.version.timeline_binding.timeline_kind &&
                  first_ref->timeline_binding.timeline_object_id ==
                      node.version.timeline_binding.timeline_object_id));
            if (first_ref->database_id != node.version.database_id ||
                first_ref->project_id != node.version.project_id ||
                first_ref->interface_name != node.version.interface_name || !bindings_match) {
                return Status::failed_precondition(
                    "Audio version tree mixes inconsistent database identity or timeline bindings",
                    std::string(kAudioProjectModelDomain));
            }
        }

        if (node.parent_id.is_nil()) {
            ++root_count;
        }
        if (node.is_branch_head) {
            expected_branch_heads.insert(node.version.version_id);
        }
        if (node.is_head_version) {
            if (node.version.version_id != head_version_id) {
                return Status::failed_precondition("Audio head version flag does not match the tree head",
                                                   std::string(kAudioProjectModelDomain));
            }
            saw_head = true;
        }
        if (node.is_latest_approved) {
            if (latest_approved_version_id.is_nil() ||
                node.version.version_id != latest_approved_version_id) {
                return Status::failed_precondition(
                    "Audio latest-approved version flag does not match the tree state",
                    std::string(kAudioProjectModelDomain));
            }
            saw_latest_approved = true;
        }
        if (node.is_latest_deliverable) {
            if (latest_deliverable_version_id.is_nil() ||
                node.version.version_id != latest_deliverable_version_id) {
                return Status::failed_precondition(
                    "Audio latest-deliverable version flag does not match the tree state",
                    std::string(kAudioProjectModelDomain));
            }
            saw_latest_deliverable = true;
        }
    }

    if (root_count != 1) {
        return Status::failed_precondition("Audio version tree must contain exactly one root version",
                                           std::string(kAudioProjectModelDomain));
    }
    const auto root_it = nodes_by_id.find(root_version_id);
    if (root_it == nodes_by_id.end()) {
        return Status::failed_precondition("Audio version tree root version is missing",
                                           std::string(kAudioProjectModelDomain));
    }
    if (!root_it->second->parent_id.is_nil()) {
        return Status::failed_precondition("Audio version tree root version must not have a parent",
                                           std::string(kAudioProjectModelDomain));
    }
    const auto head_it = nodes_by_id.find(head_version_id);
    if (head_it == nodes_by_id.end()) {
        return Status::failed_precondition("Audio version tree head version is missing",
                                           std::string(kAudioProjectModelDomain));
    }
    if (!head_it->second->is_head_version) {
        return Status::failed_precondition("Audio version tree head version is not flagged as head",
                                           std::string(kAudioProjectModelDomain));
    }
    if (!head_it->second->is_branch_head) {
        return Status::failed_precondition("Audio version tree head version must be a branch head",
                                           std::string(kAudioProjectModelDomain));
    }
    if (!saw_head) {
        return Status::failed_precondition("Audio version tree is missing a head version flag",
                                           std::string(kAudioProjectModelDomain));
    }
    if (!saw_latest_approved) {
        return Status::failed_precondition(
            "Audio version tree is missing the latest approved version flag",
            std::string(kAudioProjectModelDomain));
    }
    if (!saw_latest_deliverable) {
        return Status::failed_precondition(
            "Audio version tree is missing the latest deliverable version flag",
            std::string(kAudioProjectModelDomain));
    }

    std::unordered_set<AudioVersionId, TypedIdHash<AudioVersionIdTag>> declared_branch_heads;
    for (const auto branch_head_id : branch_head_ids) {
        if (branch_head_id.is_nil()) {
            return Status::invalid_argument("Audio version tree branch head id is missing",
                                            std::string(kAudioProjectModelDomain));
        }
        if (!declared_branch_heads.insert(branch_head_id).second) {
            return Status::failed_precondition(
                "Audio version tree branch head list contains duplicates",
                std::string(kAudioProjectModelDomain));
        }
        const auto branch_it = nodes_by_id.find(branch_head_id);
        if (branch_it == nodes_by_id.end() || !branch_it->second->is_branch_head) {
            return Status::failed_precondition(
                "Audio version tree branch head list does not match the node flags",
                std::string(kAudioProjectModelDomain));
        }
    }
    if (declared_branch_heads != expected_branch_heads) {
        return Status::failed_precondition("Audio version tree branch heads do not match the node set",
                                           std::string(kAudioProjectModelDomain));
    }

    for (const auto& node : nodes) {
        if (!node.parent_id.is_nil()) {
            const auto parent_it = nodes_by_id.find(node.parent_id);
            if (parent_it == nodes_by_id.end()) {
                return Status::failed_precondition("Audio version tree parent version is missing",
                                                   std::string(kAudioProjectModelDomain));
            }
            if (std::find(parent_it->second->child_ids.begin(),
                          parent_it->second->child_ids.end(),
                          node.version.version_id) == parent_it->second->child_ids.end()) {
                return Status::failed_precondition(
                    "Audio version tree parent-child relationship is inconsistent",
                    std::string(kAudioProjectModelDomain));
            }
        }

        for (const auto child_id : node.child_ids) {
            const auto child_it = nodes_by_id.find(child_id);
            if (child_it == nodes_by_id.end()) {
                return Status::failed_precondition("Audio version tree child version is missing",
                                                   std::string(kAudioProjectModelDomain));
            }
            if (child_it->second->parent_id != node.version.version_id) {
                return Status::failed_precondition(
                    "Audio version tree child-parent relationship is inconsistent",
                    std::string(kAudioProjectModelDomain));
            }
        }
    }

    std::unordered_map<AudioVersionId, i32, TypedIdHash<AudioVersionIdTag>> visit_state;
    size_t visited_count = 0;
    std::function<Result<void>(AudioVersionId)> visit =
        [&](AudioVersionId version_id) -> Result<void> {
        const i32 current_state =
            visit_state.contains(version_id) ? visit_state[version_id] : 0;
        if (current_state == 1) {
            return Status::failed_precondition("Audio version tree contains a cycle",
                                               std::string(kAudioProjectModelDomain));
        }
        if (current_state == 2) {
            return {};
        }

        visit_state[version_id] = 1;
        ++visited_count;
        const auto* node = nodes_by_id.at(version_id);
        for (const auto child_id : node->child_ids) {
            HOLA_TRY(visit(child_id));
        }
        visit_state[version_id] = 2;
        return {};
    };
    HOLA_TRY(visit(root_version_id));
    if (visited_count != nodes.size()) {
        return Status::failed_precondition(
            "Audio version tree contains disconnected or unreachable versions",
            std::string(kAudioProjectModelDomain));
    }
    return {};
}

Result<void> AudioMediaReferenceSourceBinding::validate() const {
    HOLA_TRY(media_reference.validate());
    HOLA_TRY(media_source.validate());
    if (media_reference.object.kind != AudioProjectObjectKind::MediaReference) {
        return Status::failed_precondition(
            "Audio media reference to source binding must target a media reference",
            std::string(kAudioProjectModelDomain));
    }
    if (media_source.object.kind != AudioProjectObjectKind::MediaSource) {
        return Status::failed_precondition(
            "Audio media reference to source binding must target a media source",
            std::string(kAudioProjectModelDomain));
    }
    HOLA_TRY(validate_same_identity_root(media_reference, media_source, "Audio media source binding"));
    return {};
}

bool AudioVersionedObjectLink::is_valid() const {
    return object.is_valid() && !version_id.is_nil();
}

Result<void> AudioVersionedObjectLink::validate() const {
    if (!is_valid()) {
        return Status::invalid_argument("Audio versioned object link is incomplete",
                                        std::string(kAudioProjectModelDomain));
    }
    const AudioTimelineObjectKind expected_binding_kind = expected_timeline_kind(object.kind);
    if (timeline_binding_required(object.kind)) {
        if (!timeline_binding.is_valid() || timeline_binding.timeline_kind != expected_binding_kind) {
            return Status::failed_precondition(
                "Audio versioned object link timeline binding does not match the formal object kind",
                std::string(kAudioProjectModelDomain));
        }
    } else if (timeline_binding.is_valid()) {
        return Status::failed_precondition(
            "Audio versioned object link carries an unexpected timeline binding",
            std::string(kAudioProjectModelDomain));
    }
    return {};
}

Result<void> AudioProjectVersionSnapshot::validate() const {
    if (name.empty()) {
        return Status::invalid_argument("Audio project version name is required",
                                        std::string(kAudioProjectModelDomain));
    }
    HOLA_TRY(validate_unique_links(sessions, AudioProjectObjectKind::Session, "Audio project version session"));
    if (active_session_id.is_nil() && !sessions.empty()) {
        return Status::failed_precondition(
            "Audio project version active session is required when sessions exist",
            std::string(kAudioProjectModelDomain));
    }
    if (!active_session_id.is_nil()) {
        const auto active_it =
            std::find_if(sessions.begin(), sessions.end(), [&](const AudioVersionedObjectLink& link) {
                return link.object.id == active_session_id.raw();
            });
        if (active_it == sessions.end()) {
            return Status::failed_precondition("Audio project version active session is missing",
                                               std::string(kAudioProjectModelDomain));
        }
    }
    return {};
}

Result<void> AudioSessionVersionSnapshot::validate() const {
    HOLA_TRY(validate_audio_format(
        {settings.sample_rate, settings.channel_count, settings.sample_format, settings.channel_layout}));
    HOLA_TRY(validate_audio_time_context(
        {settings.sample_rate, settings.frame_rate, settings.start_sample}));
    HOLA_TRY(validate_unique_links(tracks, AudioProjectObjectKind::Track, "Audio session version track"));
    return {};
}

Result<void> AudioTrackVersionSnapshot::validate() const {
    if (channel_count <= 0) {
        return Status::invalid_argument("Audio track version channel count must be positive",
                                        std::string(kAudioProjectModelDomain));
    }
    if (order < 0) {
        return Status::invalid_argument("Audio track version order must not be negative",
                                        std::string(kAudioProjectModelDomain));
    }
    HOLA_TRY(validate_unique_links(clips, AudioProjectObjectKind::Clip, "Audio track version clip"));
    return {};
}

Result<void> AudioClipVersionSnapshot::validate() const {
    if (timeline_start_samples < 0 || duration_samples <= 0) {
        return Status::invalid_argument("Audio clip version timing is invalid",
                                        std::string(kAudioProjectModelDomain));
    }
    HOLA_TRY(validate_unique_links(media_references,
                                   AudioProjectObjectKind::MediaReference,
                                   "Audio clip version media reference"));
    if (media_references.empty()) {
        if (primary_media_reference.is_valid()) {
            return Status::failed_precondition(
                "Audio clip version cannot name a primary media reference when no references exist",
                std::string(kAudioProjectModelDomain));
        }
        return Status::failed_precondition(
            "Audio clip version must include at least one formal media reference",
            std::string(kAudioProjectModelDomain));
    }
    HOLA_TRY(validate_version_link_kind(primary_media_reference,
                                        AudioProjectObjectKind::MediaReference,
                                        "Audio clip version primary media reference"));
    const auto primary_it =
        std::find_if(media_references.begin(), media_references.end(), [&](const AudioVersionedObjectLink& link) {
            return link.object.id == primary_media_reference.object.id &&
                   link.version_id == primary_media_reference.version_id &&
                   link.timeline_binding.timeline_kind ==
                       primary_media_reference.timeline_binding.timeline_kind &&
                   link.timeline_binding.timeline_object_id ==
                       primary_media_reference.timeline_binding.timeline_object_id;
        });
    if (primary_it == media_references.end()) {
        return Status::failed_precondition(
            "Audio clip version primary media reference must match an exact formal media reference version",
                                           std::string(kAudioProjectModelDomain));
    }
    return {};
}

Result<void> AudioMediaSourceVersionSnapshot::validate() const {
    if (total_samples < 0) {
        return Status::invalid_argument("Audio media source version sample count must not be negative",
                                        std::string(kAudioProjectModelDomain));
    }
    HOLA_TRY(validate_audio_format({sample_rate, channel_count, sample_format, channel_layout}));
    HOLA_TRY(validate_unique_links(references,
                                   AudioProjectObjectKind::MediaReference,
                                   "Audio media source version reference"));
    return {};
}

Result<void> AudioMediaReferenceVersionSnapshot::validate() const {
    HOLA_TRY(validate_version_link_kind(session,
                                        AudioProjectObjectKind::Session,
                                        "Audio media reference version session"));
    HOLA_TRY(validate_version_link_kind(track,
                                        AudioProjectObjectKind::Track,
                                        "Audio media reference version track"));
    HOLA_TRY(validate_version_link_kind(clip,
                                        AudioProjectObjectKind::Clip,
                                        "Audio media reference version clip"));
    HOLA_TRY(validate_version_link_kind(media_source,
                                        AudioProjectObjectKind::MediaSource,
                                        "Audio media reference version media source"));
    if (source_in_samples < 0 || source_duration_samples < 0 || rate_scalar <= 0.0) {
        return Status::invalid_argument("Audio media reference version timing is invalid",
                                        std::string(kAudioProjectModelDomain));
    }
    std::unordered_set<StableId, StableIdHash> seen_timeline_ids;
    HOLA_TRY(register_unique_timeline_binding(session.timeline_binding,
                                              seen_timeline_ids,
                                              "Audio media reference version"));
    HOLA_TRY(register_unique_timeline_binding(track.timeline_binding,
                                              seen_timeline_ids,
                                              "Audio media reference version"));
    HOLA_TRY(register_unique_timeline_binding(clip.timeline_binding,
                                              seen_timeline_ids,
                                              "Audio media reference version"));
    return {};
}

Result<void> AudioImportReceipt::validate() const {
    HOLA_TRY(media_source.validate());
    if (media_source.object.kind != AudioProjectObjectKind::MediaSource) {
        return Status::failed_precondition("Audio import receipt must target a media source",
                                           std::string(kAudioProjectModelDomain));
    }
    if (display_name.empty()) {
        return Status::invalid_argument("Audio import receipt display name is required",
                                        std::string(kAudioProjectModelDomain));
    }
    if (project_asset_id.is_nil() && source_path.empty()) {
        return Status::failed_precondition(
            "Audio import receipt requires a project asset id or source path",
            std::string(kAudioProjectModelDomain));
    }
    if (total_samples < 0) {
        return Status::invalid_argument("Audio import receipt sample count must not be negative",
                                        std::string(kAudioProjectModelDomain));
    }
    if (imported_at_us <= 0) {
        return Status::invalid_argument("Audio import receipt import timestamp is invalid",
                                        std::string(kAudioProjectModelDomain));
    }
    if (policy != AudioTransferPolicy::FormalObjectsOnly) {
        return Status::failed_precondition("Audio import receipt must use formal audio objects only",
                                           std::string(kAudioProjectModelDomain));
    }
    HOLA_TRY(validate_audio_format({sample_rate, channel_count, sample_format, channel_layout}));
    return {};
}

Result<void> AudioExportManifest::validate() const {
    if (request.id.is_nil()) {
        return Status::invalid_argument("Audio export manifest requires a formal export id",
                                        std::string(kAudioProjectModelDomain));
    }
    if (database_id.is_nil() || project_id.is_nil() || session_id.is_nil() || session_version_id.is_nil()) {
        return Status::invalid_argument("Audio export manifest identity is incomplete",
                                        std::string(kAudioProjectModelDomain));
    }
    if (request.session_id.is_nil() || request.version_id.is_nil()) {
        return Status::invalid_argument("Audio export manifest request identity is incomplete",
                                        std::string(kAudioProjectModelDomain));
    }
    if (request.session_id != session_id || request.version_id != session_version_id) {
        return Status::failed_precondition(
            "Audio export manifest request identity does not match the formal manifest identity",
            std::string(kAudioProjectModelDomain));
    }
    const bool request_has_project_version = !request.project_version_id.is_nil();
    const bool manifest_has_project_version = !project_version_id.is_nil();
    if (request_has_project_version != manifest_has_project_version ||
        (request_has_project_version && request.project_version_id != project_version_id)) {
        return Status::failed_precondition(
            "Audio export manifest project version identity does not match the formal manifest identity",
            std::string(kAudioProjectModelDomain));
    }
    if (request.destination_path.empty()) {
        return Status::invalid_argument("Audio export destination path is required",
                                        std::string(kAudioProjectModelDomain));
    }
    if (request.container.empty()) {
        return Status::invalid_argument("Audio export container is required",
                                        std::string(kAudioProjectModelDomain));
    }
    if (request.policy != AudioTransferPolicy::FormalObjectsOnly) {
        return Status::failed_precondition("Audio export manifest must use formal audio objects only",
                                           std::string(kAudioProjectModelDomain));
    }
    HOLA_TRY(validate_reference_states(approval_state, delivery_state));
    HOLA_TRY(validate_audio_format(session_format));
    HOLA_TRY(validate_audio_time_context(session_time_context));
    auto track_pairs = validate_id_version_pairs<AudioTrackId, TypedIdHash<AudioTrackIdTag>>(
        track_ids, track_version_ids, "Audio export manifest track");
    if (!track_pairs.ok()) {
        return track_pairs.error();
    }
    auto clip_pairs = validate_id_version_pairs<AudioClipId, TypedIdHash<AudioClipIdTag>>(
        clip_ids, clip_version_ids, "Audio export manifest clip");
    if (!clip_pairs.ok()) {
        return clip_pairs.error();
    }
    auto reference_pairs =
        validate_id_version_pairs<AudioMediaReferenceId, TypedIdHash<AudioMediaReferenceIdTag>>(
            media_reference_ids,
            media_reference_version_ids,
            "Audio export manifest media reference");
    if (!reference_pairs.ok()) {
        return reference_pairs.error();
    }
    auto source_pairs =
        validate_distinct_id_version_pairs<AudioMediaSourceId, TypedIdHash<AudioMediaSourceIdTag>>(
            media_source_ids,
            media_source_version_ids,
            "Audio export manifest media source");
    if (!source_pairs.ok()) {
        return source_pairs.error();
    }
    return {};
}

Result<void> AudioClipIdentityNode::validate() const {
    HOLA_TRY(clip.validate());
    if (clip.object.kind != AudioProjectObjectKind::Clip) {
        return Status::failed_precondition("Audio clip identity node must target a clip",
                                           std::string(kAudioProjectModelDomain));
    }
    if (media_references.empty()) {
        return Status::failed_precondition(
            "Audio clip identity node must include at least one formal media reference",
            std::string(kAudioProjectModelDomain));
    }

    std::unordered_map<StableId, const AudioIdentityRef*, StableIdHash> owned_refs;
    std::unordered_set<StableId, StableIdHash> seen_refs;
    std::unordered_set<StableId, StableIdHash> seen_timeline_ids;
    HOLA_TRY(register_unique_timeline_binding(clip.timeline_binding,
                                              seen_timeline_ids,
                                              "Audio clip identity node"));
    for (const auto& ref : media_references) {
        HOLA_TRY(ref.validate());
        HOLA_TRY(validate_same_identity_root(clip, ref, "Audio media reference"));
        if (ref.object.kind != AudioProjectObjectKind::MediaReference) {
            return Status::failed_precondition("Audio clip identity node may only own media references",
                                               std::string(kAudioProjectModelDomain));
        }
        if (!seen_refs.insert(ref.object.id).second) {
            return Status::failed_precondition("Audio clip identity node contains duplicate media references",
                                               std::string(kAudioProjectModelDomain));
        }
        HOLA_TRY(register_unique_timeline_binding(ref.timeline_binding,
                                                  seen_timeline_ids,
                                                  "Audio clip identity node"));
        owned_refs.emplace(ref.object.id, &ref);
    }

    std::unordered_set<StableId, StableIdHash> bound_refs;
    for (const auto& binding : media_reference_source_bindings) {
        HOLA_TRY(binding.validate());
        HOLA_TRY(validate_same_identity_root(clip, binding.media_reference, "Audio media reference"));
        HOLA_TRY(validate_same_identity_root(clip, binding.media_source, "Audio media source"));

        const auto ref_it = owned_refs.find(binding.media_reference.object.id);
        if (ref_it == owned_refs.end()) {
            return Status::failed_precondition(
                "Audio clip identity node contains a media source binding for an unknown media reference",
                std::string(kAudioProjectModelDomain));
        }

        const AudioIdentityRef& owned_ref = *ref_it->second;
        if (binding.media_reference.version_id != owned_ref.version_id ||
            binding.media_reference.approval_state != owned_ref.approval_state ||
            binding.media_reference.delivery_state != owned_ref.delivery_state ||
            binding.media_reference.timeline_binding.timeline_kind !=
                owned_ref.timeline_binding.timeline_kind ||
            binding.media_reference.timeline_binding.timeline_object_id !=
                owned_ref.timeline_binding.timeline_object_id) {
            return Status::failed_precondition(
                "Audio clip identity node media source binding does not match the formal media reference",
                std::string(kAudioProjectModelDomain));
        }

        if (!bound_refs.insert(binding.media_reference.object.id).second) {
            return Status::failed_precondition(
                "Audio clip identity node media reference to source mapping is ambiguous",
                std::string(kAudioProjectModelDomain));
        }
    }

    if (bound_refs.size() != media_references.size()) {
        return Status::failed_precondition(
            "Audio clip identity node must explicitly map each formal media reference to one media source",
            std::string(kAudioProjectModelDomain));
    }
    return {};
}

Result<void> AudioTrackIdentityNode::validate() const {
    HOLA_TRY(track.validate());
    if (track.object.kind != AudioProjectObjectKind::Track) {
        return Status::failed_precondition("Audio track identity node must target a track",
                                           std::string(kAudioProjectModelDomain));
    }

    std::unordered_set<StableId, StableIdHash> seen_clips;
    std::unordered_set<StableId, StableIdHash> seen_timeline_ids;
    HOLA_TRY(register_unique_timeline_binding(track.timeline_binding,
                                              seen_timeline_ids,
                                              "Audio track identity node"));
    for (const auto& clip_node : clips) {
        HOLA_TRY(clip_node.validate());
        HOLA_TRY(validate_same_identity_root(track, clip_node.clip, "Audio clip"));
        if (!seen_clips.insert(clip_node.clip.object.id).second) {
            return Status::failed_precondition("Audio track identity node contains duplicate clips",
                                               std::string(kAudioProjectModelDomain));
        }
        HOLA_TRY(collect_clip_identity_timeline_bindings(clip_node, seen_timeline_ids));
    }
    return {};
}

Result<void> AudioSessionIdentityGraph::validate() const {
    HOLA_TRY(project.validate());
    HOLA_TRY(session.validate());
    HOLA_TRY(validate_audio_format(session_format));
    HOLA_TRY(validate_audio_time_context(session_time_context));

    if (project.object.kind != AudioProjectObjectKind::Project) {
        return Status::failed_precondition("Audio session identity graph project ref is not a project",
                                           std::string(kAudioProjectModelDomain));
    }
    if (session.object.kind != AudioProjectObjectKind::Session) {
        return Status::failed_precondition("Audio session identity graph session ref is not a session",
                                           std::string(kAudioProjectModelDomain));
    }
    HOLA_TRY(validate_same_identity_root(project, session, "Audio session"));
    std::unordered_set<StableId, StableIdHash> seen_timeline_ids;
    HOLA_TRY(register_unique_timeline_binding(session.timeline_binding,
                                              seen_timeline_ids,
                                              "Audio session identity graph"));

    std::unordered_map<AudioIdentityVersionKey,
                       const AudioIdentityRef*,
                       AudioIdentityVersionKeyHash>
        declared_sources;
    std::unordered_set<StableId, StableIdHash> declared_source_ids;
    std::unordered_set<AudioIdentityVersionKey, AudioIdentityVersionKeyHash> seen_sources;
    for (const auto& source : media_sources) {
        HOLA_TRY(source.validate());
        HOLA_TRY(validate_same_identity_root(session, source, "Audio media source"));
        if (source.object.kind != AudioProjectObjectKind::MediaSource) {
            return Status::failed_precondition("Audio session identity graph media source list is invalid",
                                               std::string(kAudioProjectModelDomain));
        }
        const AudioIdentityVersionKey source_key = make_identity_version_key(source);
        if (!seen_sources.insert(source_key).second) {
            return Status::failed_precondition("Audio session identity graph contains duplicate media sources",
                                               std::string(kAudioProjectModelDomain));
        }
        declared_sources.emplace(source_key, &source);
        declared_source_ids.insert(source.object.id);
    }

    std::unordered_set<AudioIdentityVersionKey, AudioIdentityVersionKeyHash> bound_source_ids;
    std::unordered_set<StableId, StableIdHash> seen_tracks;
    for (const auto& track_node : tracks) {
        HOLA_TRY(track_node.validate());
        HOLA_TRY(validate_same_identity_root(session, track_node.track, "Audio track"));
        if (!seen_tracks.insert(track_node.track.object.id).second) {
            return Status::failed_precondition("Audio session identity graph contains duplicate tracks",
                                               std::string(kAudioProjectModelDomain));
        }
        HOLA_TRY(collect_track_identity_timeline_bindings(track_node, seen_timeline_ids));
        for (const auto& clip_node : track_node.clips) {
            if (!clip_node.media_references.empty()) {
                if (media_sources.empty()) {
                    return Status::failed_precondition(
                        internal::kAudioSessionIdentityGraphMissingFormalMediaSourcesMessage,
                        std::string(kAudioProjectModelDomain));
                }
            }
            for (const auto& binding : clip_node.media_reference_source_bindings) {
                const AudioIdentityVersionKey source_key =
                    make_identity_version_key(binding.media_source);
                const auto source_it = declared_sources.find(source_key);
                if (source_it == declared_sources.end()) {
                    if (declared_source_ids.contains(binding.media_source.object.id)) {
                        return Status::failed_precondition(
                            internal::kAudioSessionIdentityGraphAmbiguousMediaSourceMappingMessage,
                            std::string(kAudioProjectModelDomain));
                    }
                    return Status::failed_precondition(
                        internal::kAudioSessionIdentityGraphMissingMediaSourceMessage,
                        std::string(kAudioProjectModelDomain));
                }

                const AudioIdentityRef& source_ref = *source_it->second;
                if (binding.media_source.version_id != source_ref.version_id ||
                    binding.media_source.approval_state != source_ref.approval_state ||
                    binding.media_source.delivery_state != source_ref.delivery_state ||
                    binding.media_source.timeline_binding.timeline_kind !=
                        source_ref.timeline_binding.timeline_kind ||
                    binding.media_source.timeline_binding.timeline_object_id !=
                        source_ref.timeline_binding.timeline_object_id) {
                    return Status::failed_precondition(
                        internal::kAudioSessionIdentityGraphAmbiguousMediaSourceMappingMessage,
                        std::string(kAudioProjectModelDomain));
                }

                bound_source_ids.insert(source_key);
            }
        }
    }
    for (const auto& source : media_sources) {
        if (!bound_source_ids.contains(make_identity_version_key(source))) {
            return Status::failed_precondition(
                internal::kAudioSessionIdentityGraphOrphanMediaSourceMessage,
                std::string(kAudioProjectModelDomain));
        }
    }
    return {};
}

Result<void> AudioProjectIdentityGraph::validate() const {
    HOLA_TRY(project.validate());
    if (project.object.kind != AudioProjectObjectKind::Project) {
        return Status::failed_precondition("Audio project identity graph root ref is not a project",
                                           std::string(kAudioProjectModelDomain));
    }

    std::unordered_set<StableId, StableIdHash> seen_sessions;
    std::unordered_set<StableId, StableIdHash> seen_timeline_ids;
    bool saw_active_session = active_session_id.is_nil();
    for (const auto& session_graph : sessions) {
        HOLA_TRY(session_graph.validate());
        HOLA_TRY(validate_same_identity_root(project, session_graph.project, "Audio project"));
        HOLA_TRY(validate_same_identity_root(project, session_graph.session, "Audio session"));
        if (!session_graph.project.matches_subject(project.object)) {
            return Status::failed_precondition(
                "Audio project identity graph contains a session from another project root",
                std::string(kAudioProjectModelDomain));
        }
        if (session_graph.project.version_id != project.version_id ||
            session_graph.project.approval_state != project.approval_state ||
            session_graph.project.delivery_state != project.delivery_state) {
            return Status::failed_precondition(
                "Audio project identity graph session roots do not match the project head reference",
                std::string(kAudioProjectModelDomain));
        }
        if (session_graph.includes_all_media_references != includes_all_media_references) {
            return Status::failed_precondition(
                "Audio project identity graph session media reference coverage does not match the root",
                std::string(kAudioProjectModelDomain));
        }
        if (!seen_sessions.insert(session_graph.session.object.id).second) {
            return Status::failed_precondition("Audio project identity graph contains duplicate sessions",
                                               std::string(kAudioProjectModelDomain));
        }
        HOLA_TRY(collect_session_identity_timeline_bindings(session_graph, seen_timeline_ids));
        if (!active_session_id.is_nil() && session_graph.session.object.kind == AudioProjectObjectKind::Session &&
            session_graph.session.object.id == active_session_id.raw()) {
            saw_active_session = true;
        }
    }

    if (!saw_active_session) {
        return Status::failed_precondition("Audio project identity graph active session is missing",
                                           std::string(kAudioProjectModelDomain));
    }
    return {};
}

Result<void> AudioTimelineBindingRecord::validate() const {
    HOLA_TRY(object.validate());
    if (!object.timeline_binding.is_valid()) {
        return Status::failed_precondition(
            "Audio timeline binding record must target a timeline-bound formal object",
            std::string(kAudioProjectModelDomain));
    }

    switch (object.object.kind) {
    case AudioProjectObjectKind::Session:
        if (session_id.is_nil() || session_id.raw() != object.object.id || !track_id.is_nil() ||
            !clip_id.is_nil()) {
            return Status::failed_precondition(
                "Audio timeline binding record session scope does not match its formal object",
                std::string(kAudioProjectModelDomain));
        }
        break;
    case AudioProjectObjectKind::Track:
        if (session_id.is_nil() || track_id.is_nil() || track_id.raw() != object.object.id ||
            !clip_id.is_nil()) {
            return Status::failed_precondition(
                "Audio timeline binding record track scope does not match its formal object",
                std::string(kAudioProjectModelDomain));
        }
        break;
    case AudioProjectObjectKind::Clip:
        if (session_id.is_nil() || track_id.is_nil() || clip_id.is_nil() ||
            clip_id.raw() != object.object.id) {
            return Status::failed_precondition(
                "Audio timeline binding record clip scope does not match its formal object",
                std::string(kAudioProjectModelDomain));
        }
        break;
    case AudioProjectObjectKind::MediaReference:
        if (session_id.is_nil() || track_id.is_nil() || clip_id.is_nil()) {
            return Status::failed_precondition(
                "Audio timeline binding record media reference scope is incomplete",
                std::string(kAudioProjectModelDomain));
        }
        break;
    default:
        return Status::failed_precondition(
            "Audio timeline binding record may only target timeline-bound formal objects",
            std::string(kAudioProjectModelDomain));
    }
    return {};
}

Result<void> AudioTimelineBindingCatalog::validate() const {
    HOLA_TRY(project.validate());
    if (project.object.kind != AudioProjectObjectKind::Project) {
        return Status::failed_precondition("Audio timeline binding catalog root ref is not a project",
                                           std::string(kAudioProjectModelDomain));
    }

    std::unordered_set<StableId, StableIdHash> seen_timeline_ids;
    std::unordered_set<AudioObjectKey, AudioObjectKeyHash> seen_objects;
    bool saw_active_session = active_session_id.is_nil();
    for (const auto& record : records) {
        HOLA_TRY(record.validate());
        HOLA_TRY(validate_same_identity_root(project, record.object, "Audio timeline binding record"));
        if (!seen_timeline_ids.insert(record.object.timeline_binding.timeline_object_id).second) {
            return Status::failed_precondition(
                "Audio timeline binding catalog contains duplicate timeline object bindings",
                std::string(kAudioProjectModelDomain));
        }
        if (!seen_objects.insert(make_object_key(record.object)).second) {
            return Status::failed_precondition(
                "Audio timeline binding catalog contains duplicate formal audio objects",
                std::string(kAudioProjectModelDomain));
        }
        if (!active_session_id.is_nil() &&
            record.object.object.kind == AudioProjectObjectKind::Session &&
            record.session_id == active_session_id) {
            saw_active_session = true;
        }
    }

    if (!saw_active_session) {
        return Status::failed_precondition("Audio timeline binding catalog active session is missing",
                                           std::string(kAudioProjectModelDomain));
    }
    return {};
}

Result<void> AudioFormalObjectRecord::validate() const {
    HOLA_TRY(object.validate());
    switch (object.object.kind) {
    case AudioProjectObjectKind::Project:
        if (!session_id.is_nil() || !track_id.is_nil() || !clip_id.is_nil()) {
            return Status::failed_precondition(
                "Audio formal object record project scope must be empty",
                std::string(kAudioProjectModelDomain));
        }
        break;
    case AudioProjectObjectKind::Session:
        if (session_id.is_nil() || session_id.raw() != object.object.id || !track_id.is_nil() ||
            !clip_id.is_nil()) {
            return Status::failed_precondition(
                "Audio formal object record session scope does not match its object",
                std::string(kAudioProjectModelDomain));
        }
        break;
    case AudioProjectObjectKind::Track:
        if (session_id.is_nil() || track_id.is_nil() || track_id.raw() != object.object.id ||
            !clip_id.is_nil()) {
            return Status::failed_precondition(
                "Audio formal object record track scope does not match its object",
                std::string(kAudioProjectModelDomain));
        }
        break;
    case AudioProjectObjectKind::Clip:
        if (session_id.is_nil() || track_id.is_nil() || clip_id.is_nil() ||
            clip_id.raw() != object.object.id) {
            return Status::failed_precondition(
                "Audio formal object record clip scope does not match its object",
                std::string(kAudioProjectModelDomain));
        }
        break;
    case AudioProjectObjectKind::MediaReference:
        if (session_id.is_nil() || track_id.is_nil() || clip_id.is_nil()) {
            return Status::failed_precondition(
                "Audio formal object record media reference scope is incomplete",
                std::string(kAudioProjectModelDomain));
        }
        break;
    case AudioProjectObjectKind::MediaSource:
        if (!session_id.is_nil() || !track_id.is_nil() || !clip_id.is_nil()) {
            return Status::failed_precondition(
                "Audio formal object record media source scope must be project-wide",
                std::string(kAudioProjectModelDomain));
        }
        break;
    default:
        return Status::failed_precondition(
            "Audio formal object record has an unsupported object kind",
            std::string(kAudioProjectModelDomain));
    }
    return {};
}

Result<void> AudioFormalObjectCatalog::validate() const {
    HOLA_TRY(project.validate());
    if (project.object.kind != AudioProjectObjectKind::Project) {
        return Status::failed_precondition("Audio formal object catalog root ref is not a project",
                                           std::string(kAudioProjectModelDomain));
    }

    std::unordered_set<AudioIdentityVersionKey, AudioIdentityVersionKeyHash> seen_objects;
    std::unordered_set<StableId, StableIdHash> session_ids;
    std::unordered_set<StableId, StableIdHash> track_ids;
    std::unordered_set<StableId, StableIdHash> clip_ids;
    bool saw_project = false;
    bool saw_active_session = active_session_id.is_nil();
    for (const auto& record : records) {
        HOLA_TRY(record.validate());
        HOLA_TRY(validate_same_identity_root(project, record.object, "Audio formal object record"));
        if (!seen_objects.insert(make_identity_version_key(record.object)).second) {
            return Status::failed_precondition(
                "Audio formal object catalog contains duplicate formal audio object versions",
                std::string(kAudioProjectModelDomain));
        }
        if (record.object.matches_subject(project.object) &&
            record.object.version_id == project.version_id) {
            saw_project = true;
        }
        if (!active_session_id.is_nil() &&
            record.object.object.kind == AudioProjectObjectKind::Session &&
            record.session_id == active_session_id) {
            saw_active_session = true;
        }
        switch (record.object.object.kind) {
        case AudioProjectObjectKind::Session:
            session_ids.insert(record.object.object.id);
            break;
        case AudioProjectObjectKind::Track:
            track_ids.insert(record.object.object.id);
            break;
        case AudioProjectObjectKind::Clip:
            clip_ids.insert(record.object.object.id);
            break;
        default:
            break;
        }
    }

    if (!saw_project) {
        return Status::failed_precondition("Audio formal object catalog is missing the project object version",
                                           std::string(kAudioProjectModelDomain));
    }
    if (!saw_active_session) {
        return Status::failed_precondition("Audio formal object catalog active session is missing",
                                           std::string(kAudioProjectModelDomain));
    }
    for (const auto& record : records) {
        switch (record.object.object.kind) {
        case AudioProjectObjectKind::Track:
            if (!session_ids.contains(record.session_id.raw())) {
                return Status::failed_precondition(
                    "Audio formal object catalog track scope is missing its session",
                    std::string(kAudioProjectModelDomain));
            }
            break;
        case AudioProjectObjectKind::Clip:
            if (!session_ids.contains(record.session_id.raw()) ||
                !track_ids.contains(record.track_id.raw())) {
                return Status::failed_precondition(
                    "Audio formal object catalog clip scope is missing its parent objects",
                    std::string(kAudioProjectModelDomain));
            }
            break;
        case AudioProjectObjectKind::MediaReference:
            if (!session_ids.contains(record.session_id.raw()) ||
                !track_ids.contains(record.track_id.raw()) ||
                !clip_ids.contains(record.clip_id.raw())) {
                return Status::failed_precondition(
                    "Audio formal object catalog media reference scope is missing its parent objects",
                    std::string(kAudioProjectModelDomain));
            }
            break;
        default:
            break;
        }
    }
    return {};
}

Result<void> AudioFormalStateBlocker::validate() const {
    HOLA_TRY(object.validate());
    HOLA_TRY(validate_reference_states(required_approval_state, required_delivery_state));
    if (reason.empty()) {
        return Status::invalid_argument("Audio formal state blocker reason is required",
                                        std::string(kAudioProjectModelDomain));
    }

    switch (kind) {
    case AudioFormalStateBlockerKind::ApprovalPending:
        if (object.approval_state == required_approval_state) {
            return Status::failed_precondition(
                "Audio approval blocker must target an object that still needs approval",
                std::string(kAudioProjectModelDomain));
        }
        break;
    case AudioFormalStateBlockerKind::DeliveryPending:
        if (object.approval_state != required_approval_state) {
            return Status::failed_precondition(
                "Audio delivery blocker requires an object that already reached the required approval state",
                std::string(kAudioProjectModelDomain));
        }
        if (object.delivery_state == required_delivery_state ||
            is_formal_delivery_state(object.delivery_state)) {
            return Status::failed_precondition(
                "Audio delivery blocker must target an object that still needs delivery promotion",
                std::string(kAudioProjectModelDomain));
        }
        break;
    }

    return {};
}

Result<void> AudioSessionDeliveryReadiness::validate() const {
    HOLA_TRY(project.validate());
    HOLA_TRY(session.validate());
    if (project.object.kind != AudioProjectObjectKind::Project) {
        return Status::failed_precondition("Audio session delivery readiness root is not a project",
                                           std::string(kAudioProjectModelDomain));
    }
    if (session.object.kind != AudioProjectObjectKind::Session) {
        return Status::failed_precondition("Audio session delivery readiness target is not a session",
                                           std::string(kAudioProjectModelDomain));
    }
    HOLA_TRY(validate_same_identity_root(project, session, "Audio session"));
    if (project.version_id != project_version_id || session.version_id != session_version_id) {
        return Status::failed_precondition(
            "Audio session delivery readiness version ids do not match the formal identity refs",
            std::string(kAudioProjectModelDomain));
    }
    if (policy != AudioTransferPolicy::FormalObjectsOnly) {
        return Status::failed_precondition(
            "Audio session delivery readiness must use the formal objects-only transfer policy",
            std::string(kAudioProjectModelDomain));
    }
    HOLA_TRY(validate_audio_format(session_format));
    HOLA_TRY(validate_audio_time_context(session_time_context));

    std::unordered_set<StableId, StableIdHash> seen_blockers;
    for (const auto& blocker : blockers) {
        HOLA_TRY(blocker.validate());
        HOLA_TRY(validate_same_identity_root(project, blocker.object, "Audio readiness blocker"));
        if (!seen_blockers.insert(blocker.object.object.id).second) {
            return Status::failed_precondition(
                "Audio session delivery readiness contains duplicate blockers for the same object",
                std::string(kAudioProjectModelDomain));
        }
        if (!blocker.blocks_export) {
            return Status::failed_precondition(
                "Audio session delivery readiness blockers must block formal export",
                std::string(kAudioProjectModelDomain));
        }
    }

    if (export_ready != blockers.empty()) {
        return Status::failed_precondition(
            "Audio session delivery readiness export flag does not match blocker presence",
            std::string(kAudioProjectModelDomain));
    }
    return {};
}

} // namespace hola::audio
