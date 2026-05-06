#pragma once

#include "hola/audio/audio_project_model.h"

#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace hola::audio {

class AudioProjectDatabase {
public:
    AudioProjectDatabase() = default;

    const AudioProjectObject& project() const { return project_; }
    const AudioDatabaseId& database_id() const { return project_.database_id; }
    const ProjectId& project_id() const { return project_.project_id; }
    const std::string& project_name() const { return project_.name; }
    const AudioGovernanceRules& rules() const { return project_.governance; }
    const AudioSessionId& active_session_id() const { return project_.active_session_id; }
    const std::vector<AudioSessionId>& session_order() const { return project_.session_ids; }
    const std::vector<AudioVersionId>& version_order() const { return version_order_; }

    size_t session_count() const { return sessions_.size(); }
    size_t track_count() const { return tracks_.size(); }
    size_t clip_count() const { return clips_.size(); }
    size_t media_source_count() const { return media_sources_.size(); }
    size_t media_reference_count() const { return media_references_.size(); }
    size_t version_count() const { return versions_.size(); }
    size_t export_manifest_count() const { return export_manifests_.size(); }

    void clear();
    Result<void> initialize_project(const AudioProjectCreateInfo& info);
    Result<AudioVersionId> update_project(const AudioProjectUpdateInfo& info);
    void set_project_identity(ProjectId project_id, std::string project_name);
    void set_rules(const AudioGovernanceRules& rules);

    Result<AudioSessionId> create_session(const AudioSessionCreateInfo& info);
    Result<AudioVersionId> update_session(AudioSessionId id, const AudioSessionUpdateInfo& info);
    Result<AudioTrackId> create_track(const AudioTrackCreateInfo& info);
    Result<AudioVersionId> update_track(AudioTrackId id, const AudioTrackUpdateInfo& info);
    Result<AudioMediaSourceId> import_media(const AudioMediaImportSpec& spec);
    Result<AudioVersionId> update_media_source(AudioMediaSourceId id,
                                               const AudioMediaSourceUpdateInfo& info);
    Result<AudioClipId> create_clip(const AudioClipCreateInfo& info);
    Result<AudioVersionId> update_clip(AudioClipId id, const AudioClipUpdateInfo& info);
    Result<AudioMediaReferenceId> create_media_reference(const AudioMediaReferenceCreateInfo& info);
    Result<AudioVersionId> update_media_reference(AudioMediaReferenceId id,
                                                  const AudioMediaReferenceUpdateInfo& info);
    Result<AudioVersionId> append_version(const AudioVersionCreateInfo& info);
    Result<void> set_subject_head_version(const AudioObjectHandle& subject, AudioVersionId version_id);
    Result<void> update_version_state(AudioVersionId id,
                                      AudioApprovalState approval_state,
                                      AudioDeliveryState delivery_state);
    Result<void> update_subject_head_status(const AudioObjectHandle& subject,
                                            AudioApprovalState approval_state,
                                            AudioDeliveryState delivery_state);
    Result<void> set_active_session(AudioSessionId id);

    AudioObjectHandle find_timeline_owner(const StableId& timeline_object_id) const;
    Result<AudioIdentityRef> timeline_owner_ref(const StableId& timeline_object_id,
                                                AudioVersionId version_id = {}) const;
    Result<AudioIdentityRef> timeline_owner_ref_for_session(
        const StableId& timeline_object_id,
        AudioSessionId session_id,
        AudioVersionId session_version_id = {},
        AudioVersionId project_version_id = {}) const;
    Result<AudioIdentityRef> timeline_owner_ref_for_project(
        const StableId& timeline_object_id,
        AudioVersionId project_version_id = {}) const;
    Result<AudioFormatDescriptor> session_format(AudioSessionId id) const;
    Result<AudioTimeContext> session_time_context(AudioSessionId id) const;
    Result<AudioFormatDescriptor> media_source_format(AudioMediaSourceId id) const;
    Result<AudioMediaSourceId> media_source_for_project_asset(StableId project_asset_id) const;
    Result<AudioImportReceipt> build_import_receipt(AudioMediaSourceId id,
                                                    AudioVersionId version_id = {}) const;
    Result<AudioImportReceipt> build_import_receipt_for_project_asset(
        StableId project_asset_id,
        AudioVersionId version_id = {}) const;
    Result<void> import_receipt_to_file(AudioMediaSourceId id,
                                        std::string_view path,
                                        AudioVersionId version_id = {}) const;

    Result<AudioIdentityRef> project_ref(AudioVersionId version_id = {}) const;
    Result<AudioIdentityRef> session_ref(AudioSessionId id, AudioVersionId version_id = {}) const;
    Result<AudioIdentityRef> track_ref(AudioTrackId id, AudioVersionId version_id = {}) const;
    Result<AudioIdentityRef> clip_ref(AudioClipId id, AudioVersionId version_id = {}) const;
    Result<AudioIdentityRef> media_source_ref(AudioMediaSourceId id, AudioVersionId version_id = {}) const;
    Result<AudioIdentityRef> media_reference_ref(AudioMediaReferenceId id,
                                                 AudioVersionId version_id = {}) const;
    Result<AudioIdentityRef> object_ref(const AudioObjectHandle& subject,
                                        AudioVersionId version_id = {}) const;
    Result<void> validate_object_ref(const AudioIdentityRef& ref) const;
    Result<AudioSessionIdentityGraph> build_session_identity_graph(
        AudioSessionId id,
        AudioVersionId version_id = {},
        bool include_all_media_references = false) const;
    Result<AudioSessionIdentityGraph> build_session_identity_graph_for_project(
        AudioSessionId id,
        AudioVersionId session_version_id,
        AudioVersionId project_version_id,
        bool include_all_media_references = false) const;
    Result<AudioProjectIdentityGraph> build_project_identity_graph(
        AudioVersionId version_id = {},
        bool include_all_media_references = false) const;
    Result<AudioTimelineBindingCatalog> build_session_timeline_binding_catalog(
        AudioSessionId id,
        AudioVersionId session_version_id = {},
        AudioVersionId project_version_id = {},
        bool include_all_media_references = false) const;
    Result<AudioTimelineBindingCatalog> build_project_timeline_binding_catalog(
        AudioVersionId project_version_id = {},
        bool include_all_media_references = false) const;
    Result<AudioFormalObjectCatalog> build_session_formal_object_catalog(
        AudioSessionId id,
        AudioVersionId session_version_id = {},
        AudioVersionId project_version_id = {},
        bool include_all_media_references = false) const;
    Result<AudioFormalObjectCatalog> build_project_formal_object_catalog(
        AudioVersionId project_version_id = {},
        bool include_all_media_references = false) const;

    const AudioSessionObject* find_session(AudioSessionId id) const;
    const AudioTrackObject* find_track(AudioTrackId id) const;
    const AudioClipObject* find_clip(AudioClipId id) const;
    const AudioMediaSource* find_media_source(AudioMediaSourceId id) const;
    const AudioMediaReference* find_media_reference(AudioMediaReferenceId id) const;
    const AudioVersionNode* find_version(AudioVersionId id) const;

    std::vector<const AudioVersionNode*> versions_for_subject(const AudioObjectHandle& subject) const;
    std::vector<AudioVersionId> version_lineage(AudioVersionId id) const;
    std::vector<const AudioVersionNode*> branch_heads_for_subject(const AudioObjectHandle& subject) const;
    Result<AudioVersionId> latest_approved_version(const AudioObjectHandle& subject) const;
    Result<AudioVersionId> latest_deliverable_version(const AudioObjectHandle& subject) const;
    Result<AudioVersionTree> build_version_tree(const AudioObjectHandle& subject) const;
    Result<AudioProjectVersionSnapshot> project_version_snapshot(AudioVersionId version_id = {}) const;
    Result<AudioSessionVersionSnapshot> session_version_snapshot(AudioSessionId id,
                                                                AudioVersionId version_id = {}) const;
    Result<AudioTrackVersionSnapshot> track_version_snapshot(AudioTrackId id,
                                                            AudioVersionId version_id = {}) const;
    Result<AudioClipVersionSnapshot> clip_version_snapshot(AudioClipId id,
                                                          AudioVersionId version_id = {}) const;
    Result<AudioMediaSourceVersionSnapshot> media_source_version_snapshot(
        AudioMediaSourceId id,
        AudioVersionId version_id = {}) const;
    Result<AudioMediaReferenceVersionSnapshot> media_reference_version_snapshot(
        AudioMediaReferenceId id,
        AudioVersionId version_id = {}) const;

    Result<void> validate() const;
    Result<std::string> serialize_snapshot() const;
    Result<void> deserialize_snapshot(std::string_view json);
    Result<void> save_snapshot(std::string_view path) const;
    Result<void> load_snapshot(std::string_view path);
    Result<AudioImportReceipt> validate_formal_import_receipt(
        const AudioImportReceipt& receipt) const;
    Result<AudioImportReceipt> validate_formal_import_receipt_file(std::string_view path) const;
    std::vector<AudioExportId> export_manifest_ids() const;
    Result<AudioExportManifest> registered_export_manifest(AudioExportId id) const;
    Result<AudioExportManifest> build_export_manifest(const AudioExportRequest& request) const;
    Result<AudioExportManifest> validate_formal_export_manifest(
        const AudioExportManifest& manifest) const;
    Result<AudioExportManifest> validate_formal_export_manifest_file(std::string_view path) const;
    Result<AudioSessionDeliveryReadiness> session_delivery_readiness(
        AudioSessionId id,
        AudioVersionId version_id = {},
        bool include_all_media_references = false) const;
    Result<AudioSessionDeliveryReadiness> session_delivery_readiness_for_project(
        AudioSessionId id,
        AudioVersionId session_version_id,
        AudioVersionId project_version_id,
        bool include_all_media_references = false) const;
    Result<void> export_manifest_to_file(const AudioExportRequest& request,
                                         std::string_view path) const;

private:
    // Formal audio objects are the single source of truth; mutation stays inside the database.
    AudioSessionObject* find_session_mutable(AudioSessionId id);
    AudioTrackObject* find_track_mutable(AudioTrackId id);
    AudioClipObject* find_clip_mutable(AudioClipId id);
    AudioMediaSource* find_media_source_mutable(AudioMediaSourceId id);
    AudioMediaReference* find_media_reference_mutable(AudioMediaReferenceId id);
    AudioVersionNode* find_version_mutable(AudioVersionId id);

    void ensure_project_identity();
    void synchronize_project_references();
    Result<void> register_timeline_binding(const AudioTimelineBinding& binding,
                                           const AudioObjectHandle& owner);
    Result<void> validate_subject(const AudioObjectHandle& subject) const;
    Result<void> validate_version_state(AudioApprovalState approval_state,
                                        AudioDeliveryState delivery_state) const;
    Result<void> validate_version_transition(AudioApprovalState current_approval_state,
                                             AudioDeliveryState current_delivery_state,
                                             AudioApprovalState next_approval_state,
                                             AudioDeliveryState next_delivery_state) const;
    Result<AudioVersionId> append_version_internal(const AudioVersionCreateInfo& info,
                                                   bool propagate_ancestors);
    Result<AudioVersionId> append_structural_revision(const AudioObjectHandle& subject,
                                                      std::string_view label,
                                                      std::string_view note,
                                                      std::string_view author = {});
    Result<void> propagate_subject_change(const AudioObjectHandle& subject,
                                          bool head_switch,
                                          std::vector<AudioVersionId>& propagated_revision_ids);
    Result<void> validate_head_version(const AudioObjectHandle& subject,
                                       const AudioLifecycleState& lifecycle_state,
                                       std::string_view object_name) const;
    AudioLifecycleState* mutable_lifecycle(const AudioObjectHandle& subject);
    const AudioLifecycleState* lifecycle(const AudioObjectHandle& subject) const;
    Result<AudioVersionId> resolve_project_version_for_session(
        AudioSessionId session_id,
        AudioVersionId session_version_id,
        AudioVersionId project_version_id = {}) const;
    Result<AudioVersionId> resolve_reference_version(const AudioObjectHandle& subject,
                                                     AudioVersionId requested_version_id,
                                                     bool require_delivery_ready) const;
    Result<AudioIdentityRef> make_identity_ref(const AudioObjectHandle& subject,
                                               AudioVersionId requested_version_id,
                                               bool require_delivery_ready) const;
    Result<AudioVersionedObjectLink> make_versioned_link(const AudioObjectHandle& subject,
                                                         AudioVersionId requested_version_id = {}) const;
    Result<void> validate_versioned_link_target(const AudioVersionedObjectLink& link,
                                                std::string_view link_name) const;
    Result<void> validate_version_snapshot_links(const AudioVersionNode& version) const;
    Result<void> validate_export_manifest_membership(const AudioExportManifest& manifest) const;
    AudioTimelineBinding timeline_binding_for(const AudioObjectHandle& subject) const;
    std::string default_author_for(const AudioObjectHandle& subject) const;
    std::string display_name_for(const AudioObjectHandle& subject) const;
    Result<AudioProjectVersionSnapshot> capture_project_version_snapshot() const;
    Result<AudioSessionVersionSnapshot> capture_session_version_snapshot(AudioSessionId id) const;
    Result<AudioTrackVersionSnapshot> capture_track_version_snapshot(AudioTrackId id) const;
    Result<AudioClipVersionSnapshot> capture_clip_version_snapshot(AudioClipId id) const;
    Result<AudioMediaSourceVersionSnapshot> capture_media_source_version_snapshot(
        AudioMediaSourceId id) const;
    Result<AudioMediaReferenceVersionSnapshot> capture_media_reference_version_snapshot(
        AudioMediaReferenceId id) const;
    void erase_version_snapshots(AudioVersionId id);
    void erase_version(AudioVersionId id);
    void rebuild_indexes();
    Result<void> rebuild_version_snapshots_from_live_state();
    void upgrade_legacy_media_reference_bindings();
    void upgrade_legacy_media_reference_source_versions();
    void upgrade_legacy_media_reference_snapshot_links();
    Result<void> deserialize_snapshot_impl(std::string_view json);

    AudioProjectObject project_;
    std::vector<AudioVersionId> version_order_;
    std::unordered_map<AudioSessionId, AudioSessionObject, TypedIdHash<AudioSessionIdTag>> sessions_;
    std::unordered_map<AudioTrackId, AudioTrackObject, TypedIdHash<AudioTrackIdTag>> tracks_;
    std::unordered_map<AudioClipId, AudioClipObject, TypedIdHash<AudioClipIdTag>> clips_;
    std::unordered_map<AudioMediaSourceId, AudioMediaSource, TypedIdHash<AudioMediaSourceIdTag>>
        media_sources_;
    std::unordered_map<AudioMediaReferenceId,
                       AudioMediaReference,
                       TypedIdHash<AudioMediaReferenceIdTag>>
        media_references_;
    std::unordered_map<AudioVersionId, AudioVersionNode, TypedIdHash<AudioVersionIdTag>> versions_;
    std::unordered_map<AudioVersionId,
                       AudioProjectVersionSnapshot,
                       TypedIdHash<AudioVersionIdTag>>
        project_version_snapshots_;
    std::unordered_map<AudioVersionId,
                       AudioSessionVersionSnapshot,
                       TypedIdHash<AudioVersionIdTag>>
        session_version_snapshots_;
    std::unordered_map<AudioVersionId,
                       AudioTrackVersionSnapshot,
                       TypedIdHash<AudioVersionIdTag>>
        track_version_snapshots_;
    std::unordered_map<AudioVersionId,
                       AudioClipVersionSnapshot,
                       TypedIdHash<AudioVersionIdTag>>
        clip_version_snapshots_;
    std::unordered_map<AudioVersionId,
                       AudioMediaSourceVersionSnapshot,
                       TypedIdHash<AudioVersionIdTag>>
        media_source_version_snapshots_;
    std::unordered_map<AudioVersionId,
                       AudioMediaReferenceVersionSnapshot,
                       TypedIdHash<AudioVersionIdTag>>
        media_reference_version_snapshots_;
    mutable std::unordered_map<AudioExportId,
                               AudioExportManifest,
                               TypedIdHash<AudioExportIdTag>>
        export_manifests_;
    std::unordered_map<StableId, AudioObjectHandle, StableIdHash> timeline_bindings_;
    std::unordered_map<StableId, AudioMediaSourceId, StableIdHash> project_asset_sources_;
};

} // namespace hola::audio
