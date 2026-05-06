#pragma once

#include "hola/audio/audio_format.h"
#include "hola/core/rational.h"
#include "hola/core/status.h"
#include "hola/core/typed_id.h"
#include "hola/core/types.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace hola::audio {

struct AudioDatabaseIdTag {};
struct AudioSessionIdTag {};
struct AudioTrackIdTag {};
struct AudioClipIdTag {};
struct AudioMediaSourceIdTag {};
struct AudioMediaReferenceIdTag {};
struct AudioVersionIdTag {};
struct AudioExportIdTag {};

using AudioDatabaseId = TypedId<AudioDatabaseIdTag>;
using AudioSessionId = TypedId<AudioSessionIdTag>;
using AudioTrackId = TypedId<AudioTrackIdTag>;
using AudioClipId = TypedId<AudioClipIdTag>;
using AudioMediaSourceId = TypedId<AudioMediaSourceIdTag>;
using AudioMediaReferenceId = TypedId<AudioMediaReferenceIdTag>;
using AudioVersionId = TypedId<AudioVersionIdTag>;
using AudioExportId = TypedId<AudioExportIdTag>;

enum class AudioProjectObjectKind : i32 {
    None = 0,
    Session,
    Track,
    Clip,
    MediaSource,
    MediaReference,
    Project,
};

enum class AudioTimelineObjectKind : i32 {
    None = 0,
    Session,
    Track,
    Clip,
    MediaReference,
};

enum class AudioApprovalState : i32 {
    Draft = 0,
    InReview,
    ChangesRequested,
    Approved,
    Rejected,
    Superseded,
};

enum class AudioDeliveryState : i32 {
    Working = 0,
    ReadyForDelivery,
    Delivered,
    Published,
    Archived,
    Recalled,
};

enum class AudioTrackRole : i32 {
    Dialogue = 0,
    Music,
    Effects,
    Foley,
    VoiceOver,
    Ambience,
    Bus,
    Master,
};

enum class AudioMediaOrigin : i32 {
    ImportedFile = 0,
    ConformedFile,
    RecordedTake,
    RenderedStem,
    GeneratedAsset,
};

enum class AudioTransferPolicy : i32 {
    FormalObjectsOnly = 0,
};

enum class AudioFormalStateBlockerKind : i32 {
    ApprovalPending = 0,
    DeliveryPending,
};

const char* audio_project_object_kind_name(AudioProjectObjectKind kind);
const char* audio_timeline_object_kind_name(AudioTimelineObjectKind kind);
const char* audio_approval_state_name(AudioApprovalState state);
const char* audio_delivery_state_name(AudioDeliveryState state);
const char* audio_track_role_name(AudioTrackRole role);
const char* audio_media_origin_name(AudioMediaOrigin origin);
const char* audio_transfer_policy_name(AudioTransferPolicy policy);
const char* audio_formal_state_blocker_kind_name(AudioFormalStateBlockerKind kind);

struct AudioObjectHandle {
    AudioProjectObjectKind kind = AudioProjectObjectKind::None;
    StableId id;

    bool is_valid() const {
        return kind != AudioProjectObjectKind::None && !id.is_nil();
    }
};

struct AudioTimelineBinding {
    StableId timeline_object_id;
    AudioTimelineObjectKind timeline_kind = AudioTimelineObjectKind::None;

    bool is_valid() const {
        return timeline_kind != AudioTimelineObjectKind::None && !timeline_object_id.is_nil();
    }
};

struct AudioLifecycleState {
    AudioVersionId head_version_id;
    AudioApprovalState approval_state = AudioApprovalState::Draft;
    AudioDeliveryState delivery_state = AudioDeliveryState::Working;
    i64 created_at_us = 0;
    i64 updated_at_us = 0;
};

struct AudioIdentityRef {
    AudioDatabaseId database_id;
    ProjectId project_id;
    AudioObjectHandle object;
    AudioVersionId version_id;
    AudioTimelineBinding timeline_binding;
    AudioApprovalState approval_state = AudioApprovalState::Draft;
    AudioDeliveryState delivery_state = AudioDeliveryState::Working;
    std::string display_name;
    std::string interface_name = "hola.audio.AudioProjectDatabase";

    bool is_valid() const;
    bool has_version() const;
    bool has_timeline_binding() const;
    bool matches_subject(const AudioObjectHandle& subject) const;
    Result<void> validate() const;
};

struct AudioImportReceipt {
    AudioIdentityRef media_source;
    StableId project_asset_id;
    std::string display_name;
    std::string source_path;
    std::string conformed_path;
    std::string checksum;
    std::string codec;
    AudioMediaOrigin origin = AudioMediaOrigin::ImportedFile;
    i32 sample_rate = 48000;
    i32 channel_count = 2;
    i64 total_samples = 0;
    SampleFormat sample_format = SampleFormat::F32P;
    AudioChannelLayout channel_layout = AudioChannelLayout::Stereo;
    i64 imported_at_us = 0;
    AudioTransferPolicy policy = AudioTransferPolicy::FormalObjectsOnly;

    Result<void> validate() const;
};

struct AudioGovernanceRules {
    bool require_project_database_identity = true;
    bool require_unique_timeline_binding = true;
    bool require_formal_object_import = true;
    bool require_formal_object_export = true;
    bool require_version_head_for_objects = true;
    bool require_formal_state_transitions = true;
    bool require_approved_delivery = true;
};

struct AudioProjectCreateInfo {
    ProjectId project_id;
    std::string name = "Audio Project";
    std::string owner;
    std::string notes;
    AudioGovernanceRules rules;
};

struct AudioProjectUpdateInfo {
    std::optional<std::string> name;
    std::optional<std::string> owner;
    std::optional<std::string> notes;
    std::optional<AudioGovernanceRules> rules;
    std::optional<AudioSessionId> active_session_id;
    std::string label = "project_update";
    std::string author;
    std::string note = "project metadata updated";
};

struct AudioSessionSettings {
    std::string name = "Audio Session";
    i32 sample_rate = 48000;
    i32 channel_count = 2;
    SampleFormat sample_format = SampleFormat::F32P;
    AudioChannelLayout channel_layout = AudioChannelLayout::Stereo;
    Rational frame_rate{24, 1};
    i64 start_sample = 0;
    i32 tempo_milli_bpm = 120000;
};

struct AudioSessionCreateInfo {
    AudioSessionSettings settings;
    AudioTimelineBinding timeline_binding;
    std::string owner;
    std::string notes;
};

struct AudioSessionUpdateInfo {
    AudioSessionSettings settings;
    std::string owner;
    std::string notes;
    std::string label = "session_update";
    std::string author;
    std::string note = "session metadata updated";
};

struct AudioTrackCreateInfo {
    AudioSessionId session_id;
    AudioTimelineBinding timeline_binding;
    std::string name = "Track";
    AudioTrackRole role = AudioTrackRole::Dialogue;
    i32 channel_count = 1;
    i32 order = -1;
    bool record_enabled = false;
};

struct AudioTrackUpdateInfo {
    std::optional<std::string> name;
    std::optional<AudioTrackRole> role;
    std::optional<i32> channel_count;
    std::optional<i32> order;
    std::optional<bool> muted;
    std::optional<bool> solo;
    std::optional<bool> record_enabled;
    std::optional<bool> locked;
    std::string label = "track_update";
    std::string author;
    std::string note = "track metadata updated";
};

struct AudioMediaImportSpec {
    StableId project_asset_id;
    std::string display_name;
    std::string source_path;
    std::string conformed_path;
    std::string checksum;
    std::string codec;
    AudioMediaOrigin origin = AudioMediaOrigin::ImportedFile;
    i32 sample_rate = 48000;
    i32 channel_count = 2;
    i64 total_samples = 0;
    SampleFormat sample_format = SampleFormat::F32P;
    AudioChannelLayout channel_layout = AudioChannelLayout::Stereo;
    AudioTransferPolicy policy = AudioTransferPolicy::FormalObjectsOnly;
};

struct AudioMediaSourceUpdateInfo {
    std::optional<std::string> display_name;
    std::optional<std::string> source_path;
    std::optional<std::string> conformed_path;
    std::optional<std::string> checksum;
    std::optional<std::string> codec;
    std::optional<AudioMediaOrigin> origin;
    std::optional<i32> sample_rate;
    std::optional<i32> channel_count;
    std::optional<i64> total_samples;
    std::optional<SampleFormat> sample_format;
    std::optional<AudioChannelLayout> channel_layout;
    std::string label = "media_source_update";
    std::string author;
    std::string note = "media source updated";
};

struct AudioMediaReferenceCreateInfo {
    AudioSessionId session_id;
    AudioTrackId track_id;
    AudioClipId clip_id;
    AudioMediaSourceId media_source_id;
    AudioImportReceipt media_source_receipt;
    AudioTimelineBinding timeline_binding;
    std::string role = "source";
    i64 source_in_samples = 0;
    i64 source_duration_samples = 0;
    f64 rate_scalar = 1.0;
    bool preserve_pitch = false;
};

struct AudioMediaReferenceUpdateInfo {
    std::optional<AudioMediaSourceId> media_source_id;
    AudioImportReceipt media_source_receipt;
    std::optional<std::string> role;
    std::optional<i64> source_in_samples;
    std::optional<i64> source_duration_samples;
    std::optional<f64> rate_scalar;
    std::optional<bool> preserve_pitch;
    std::string label = "media_reference_update";
    std::string author;
    std::string note = "media reference updated";
};

struct AudioClipCreateInfo {
    AudioSessionId session_id;
    AudioTrackId track_id;
    AudioTimelineBinding timeline_binding;
    AudioTimelineBinding primary_media_reference_binding;
    std::string name = "Clip";
    AudioMediaSourceId media_source_id;
    AudioImportReceipt media_source_receipt;
    i64 timeline_start_samples = 0;
    i64 duration_samples = 0;
    i64 source_in_samples = 0;
    f64 rate_scalar = 1.0;
    bool preserve_pitch = false;
    bool locked_to_picture = true;
};

struct AudioClipUpdateInfo {
    std::optional<std::string> name;
    std::optional<i64> timeline_start_samples;
    std::optional<i64> duration_samples;
    std::optional<bool> locked_to_picture;
    std::optional<AudioMediaReferenceId> primary_media_reference_id;
    std::optional<AudioMediaSourceId> primary_media_source_id;
    AudioImportReceipt primary_media_source_receipt;
    std::optional<std::string> primary_media_reference_role;
    std::optional<i64> primary_source_in_samples;
    std::optional<i64> primary_source_duration_samples;
    std::optional<f64> primary_rate_scalar;
    std::optional<bool> primary_preserve_pitch;
    std::string label = "clip_update";
    std::string author;
    std::string note = "clip updated";
};

struct AudioVersionCreateInfo {
    AudioObjectHandle subject;
    AudioVersionId parent_id;
    std::string label = "revision";
    std::string branch_name = "main";
    std::string author;
    std::string note;
    AudioApprovalState approval_state = AudioApprovalState::Draft;
    AudioDeliveryState delivery_state = AudioDeliveryState::Working;
};

struct AudioExportRequest {
    AudioExportId id;
    AudioSessionId session_id;
    AudioVersionId version_id;
    AudioVersionId project_version_id;
    std::string destination_path;
    std::string container = "wav";
    bool include_all_media_references = false;
    AudioTransferPolicy policy = AudioTransferPolicy::FormalObjectsOnly;
};

struct AudioProjectObject {
    AudioDatabaseId database_id;
    ProjectId project_id;
    AudioLifecycleState lifecycle;
    std::string name = "Audio Project";
    std::string owner;
    std::string notes;
    AudioGovernanceRules governance;
    AudioSessionId active_session_id;
    std::vector<AudioSessionId> session_ids;
};

struct AudioSessionObject {
    AudioSessionId id;
    ProjectId project_id;
    AudioTimelineBinding timeline_binding;
    AudioLifecycleState lifecycle;
    AudioSessionSettings settings;
    std::string owner;
    std::string notes;
    std::vector<AudioTrackId> track_ids;
};

struct AudioTrackObject {
    AudioTrackId id;
    AudioSessionId session_id;
    AudioTimelineBinding timeline_binding;
    AudioLifecycleState lifecycle;
    std::string name = "Track";
    AudioTrackRole role = AudioTrackRole::Dialogue;
    i32 channel_count = 1;
    i32 order = 0;
    bool muted = false;
    bool solo = false;
    bool record_enabled = false;
    bool locked = false;
    std::vector<AudioClipId> clip_ids;
};

struct AudioClipObject {
    AudioClipId id;
    AudioSessionId session_id;
    AudioTrackId track_id;
    AudioTimelineBinding timeline_binding;
    AudioLifecycleState lifecycle;
    std::string name = "Clip";
    i64 timeline_start_samples = 0;
    i64 duration_samples = 0;
    bool locked_to_picture = true;
    AudioMediaReferenceId primary_media_reference_id;
    std::vector<AudioMediaReferenceId> media_reference_ids;
};

struct AudioMediaSource {
    AudioMediaSourceId id;
    ProjectId project_id;
    AudioLifecycleState lifecycle;
    StableId project_asset_id;
    std::string display_name;
    std::string source_path;
    std::string conformed_path;
    std::string checksum;
    std::string codec;
    AudioMediaOrigin origin = AudioMediaOrigin::ImportedFile;
    i32 sample_rate = 48000;
    i32 channel_count = 2;
    i64 total_samples = 0;
    SampleFormat sample_format = SampleFormat::F32P;
    AudioChannelLayout channel_layout = AudioChannelLayout::Stereo;
    i64 imported_at_us = 0;
    std::vector<AudioMediaReferenceId> reference_ids;
};

struct AudioMediaReference {
    AudioMediaReferenceId id;
    ProjectId project_id;
    AudioSessionId session_id;
    AudioTrackId track_id;
    AudioClipId clip_id;
    AudioMediaSourceId media_source_id;
    AudioVersionId media_source_version_id;
    AudioTimelineBinding timeline_binding;
    AudioLifecycleState lifecycle;
    std::string role = "source";
    i64 source_in_samples = 0;
    i64 source_duration_samples = 0;
    f64 rate_scalar = 1.0;
    bool preserve_pitch = false;
};

struct AudioVersionNode {
    AudioVersionId id;
    AudioVersionId parent_id;
    AudioObjectHandle subject;
    std::string label = "revision";
    std::string branch_name = "main";
    std::string author;
    std::string note;
    AudioApprovalState approval_state = AudioApprovalState::Draft;
    AudioDeliveryState delivery_state = AudioDeliveryState::Working;
    i64 created_at_us = 0;
    i64 updated_at_us = 0;
    std::vector<AudioVersionId> child_ids;
};

struct AudioVersionedObjectLink {
    AudioObjectHandle object;
    AudioVersionId version_id;
    AudioTimelineBinding timeline_binding;
    std::string display_name;

    bool is_valid() const;
    Result<void> validate() const;
};

struct AudioProjectVersionSnapshot {
    std::string name = "Audio Project";
    std::string owner;
    std::string notes;
    AudioGovernanceRules governance;
    AudioSessionId active_session_id;
    std::vector<AudioVersionedObjectLink> sessions;

    Result<void> validate() const;
};

struct AudioSessionVersionSnapshot {
    AudioSessionSettings settings;
    std::string owner;
    std::string notes;
    std::vector<AudioVersionedObjectLink> tracks;

    Result<void> validate() const;
};

struct AudioTrackVersionSnapshot {
    std::string name = "Track";
    AudioTrackRole role = AudioTrackRole::Dialogue;
    i32 channel_count = 1;
    i32 order = 0;
    bool muted = false;
    bool solo = false;
    bool record_enabled = false;
    bool locked = false;
    std::vector<AudioVersionedObjectLink> clips;

    Result<void> validate() const;
};

struct AudioClipVersionSnapshot {
    std::string name = "Clip";
    i64 timeline_start_samples = 0;
    i64 duration_samples = 0;
    bool locked_to_picture = true;
    AudioVersionedObjectLink primary_media_reference;
    std::vector<AudioVersionedObjectLink> media_references;

    Result<void> validate() const;
};

struct AudioMediaSourceVersionSnapshot {
    StableId project_asset_id;
    std::string display_name;
    std::string source_path;
    std::string conformed_path;
    std::string checksum;
    std::string codec;
    AudioMediaOrigin origin = AudioMediaOrigin::ImportedFile;
    i32 sample_rate = 48000;
    i32 channel_count = 2;
    i64 total_samples = 0;
    SampleFormat sample_format = SampleFormat::F32P;
    AudioChannelLayout channel_layout = AudioChannelLayout::Stereo;
    i64 imported_at_us = 0;
    std::vector<AudioVersionedObjectLink> references;

    Result<void> validate() const;
};

struct AudioMediaReferenceVersionSnapshot {
    AudioVersionedObjectLink session;
    AudioVersionedObjectLink track;
    AudioVersionedObjectLink clip;
    AudioVersionedObjectLink media_source;
    std::string role = "source";
    i64 source_in_samples = 0;
    i64 source_duration_samples = 0;
    f64 rate_scalar = 1.0;
    bool preserve_pitch = false;

    Result<void> validate() const;
};

struct AudioExportManifest {
    AudioExportRequest request;
    AudioDatabaseId database_id;
    ProjectId project_id;
    AudioVersionId project_version_id;
    std::string project_name;
    AudioSessionId session_id;
    AudioVersionId session_version_id;
    AudioFormatDescriptor session_format;
    AudioTimeContext session_time_context;
    AudioApprovalState approval_state = AudioApprovalState::Draft;
    AudioDeliveryState delivery_state = AudioDeliveryState::Working;
    i64 generated_at_us = 0;
    std::vector<AudioTrackId> track_ids;
    std::vector<AudioVersionId> track_version_ids;
    std::vector<AudioClipId> clip_ids;
    std::vector<AudioVersionId> clip_version_ids;
    std::vector<AudioMediaReferenceId> media_reference_ids;
    std::vector<AudioVersionId> media_reference_version_ids;
    std::vector<AudioMediaSourceId> media_source_ids;
    std::vector<AudioVersionId> media_source_version_ids;

    Result<void> validate() const;
};

struct AudioVersionTreeNode {
    AudioIdentityRef version;
    AudioVersionId parent_id;
    std::vector<AudioVersionId> child_ids;
    std::string label = "revision";
    std::string branch_name = "main";
    std::string author;
    std::string note;
    i64 created_at_us = 0;
    i64 updated_at_us = 0;
    bool is_branch_head = false;
    bool is_head_version = false;
    bool is_latest_approved = false;
    bool is_latest_deliverable = false;

    Result<void> validate() const;
};

struct AudioVersionTree {
    AudioObjectHandle subject;
    AudioVersionId root_version_id;
    AudioVersionId head_version_id;
    AudioVersionId latest_approved_version_id;
    AudioVersionId latest_deliverable_version_id;
    std::vector<AudioVersionId> branch_head_ids;
    std::vector<AudioVersionTreeNode> nodes;

    Result<void> validate() const;
};

struct AudioMediaReferenceSourceBinding {
    AudioIdentityRef media_reference;
    AudioIdentityRef media_source;

    Result<void> validate() const;
};

struct AudioClipIdentityNode {
    AudioIdentityRef clip;
    std::vector<AudioIdentityRef> media_references;
    std::vector<AudioMediaReferenceSourceBinding> media_reference_source_bindings;

    Result<void> validate() const;
};

struct AudioTrackIdentityNode {
    AudioIdentityRef track;
    std::vector<AudioClipIdentityNode> clips;

    Result<void> validate() const;
};

struct AudioSessionIdentityGraph {
    AudioIdentityRef project;
    AudioIdentityRef session;
    AudioFormatDescriptor session_format;
    AudioTimeContext session_time_context;
    std::vector<AudioTrackIdentityNode> tracks;
    std::vector<AudioIdentityRef> media_sources;
    bool includes_all_media_references = false;

    Result<void> validate() const;
};

struct AudioProjectIdentityGraph {
    AudioIdentityRef project;
    AudioSessionId active_session_id;
    std::vector<AudioSessionIdentityGraph> sessions;
    bool includes_all_media_references = false;

    Result<void> validate() const;
};

struct AudioTimelineBindingRecord {
    AudioIdentityRef object;
    AudioSessionId session_id;
    AudioTrackId track_id;
    AudioClipId clip_id;

    Result<void> validate() const;
};

struct AudioTimelineBindingCatalog {
    AudioIdentityRef project;
    AudioSessionId active_session_id;
    bool includes_all_media_references = false;
    std::vector<AudioTimelineBindingRecord> records;

    Result<void> validate() const;
};

struct AudioFormalObjectRecord {
    AudioIdentityRef object;
    AudioSessionId session_id;
    AudioTrackId track_id;
    AudioClipId clip_id;

    Result<void> validate() const;
};

struct AudioFormalObjectCatalog {
    AudioIdentityRef project;
    AudioSessionId active_session_id;
    bool includes_all_media_references = false;
    std::vector<AudioFormalObjectRecord> records;

    Result<void> validate() const;
};

struct AudioFormalStateBlocker {
    AudioFormalStateBlockerKind kind = AudioFormalStateBlockerKind::ApprovalPending;
    AudioIdentityRef object;
    AudioApprovalState required_approval_state = AudioApprovalState::Approved;
    AudioDeliveryState required_delivery_state = AudioDeliveryState::ReadyForDelivery;
    std::string reason;
    bool blocks_export = true;

    Result<void> validate() const;
};

struct AudioSessionDeliveryReadiness {
    AudioIdentityRef project;
    AudioIdentityRef session;
    AudioVersionId project_version_id;
    AudioVersionId session_version_id;
    AudioTransferPolicy policy = AudioTransferPolicy::FormalObjectsOnly;
    AudioFormatDescriptor session_format;
    AudioTimeContext session_time_context;
    bool includes_all_media_references = false;
    bool export_ready = false;
    std::vector<AudioFormalStateBlocker> blockers;

    Result<void> validate() const;
};

} // namespace hola::audio
