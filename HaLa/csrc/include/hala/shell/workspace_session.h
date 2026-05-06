/**
 * hala/shell/workspace_session.h - Workspace session management
 *
 * Represents a single user workspace session with lifecycle management,
 * project binding, environment variable storage, and JSON serialization.
 * C++20, no external dependencies.
 */
#pragma once

#include "types.h"
#include "event.h"

#include <optional>
#include <unordered_map>
#include <mutex>

namespace hala::shell {

// ── SessionState ─────────────────────────────────────────────────────

enum class SessionState : uint8_t {
    Initializing = 0,
    Active       = 1,
    Suspended    = 2,
    Closing      = 3,
    Closed       = 4,
};

/// Human-readable session state name.
constexpr StringView session_state_to_string(SessionState s) noexcept {
    switch (s) {
        case SessionState::Initializing: return "Initializing";
        case SessionState::Active:       return "Active";
        case SessionState::Suspended:    return "Suspended";
        case SessionState::Closing:      return "Closing";
        case SessionState::Closed:       return "Closed";
    }
    return "Unknown";
}

/// Parse session state from string.
SessionState session_state_from_string(StringView sv) noexcept;

// ── Session Events ───────────────────────────────────────────────────

/// Event emitted on session state transitions.
class SessionStateChangedEvent : public Event {
public:
    SessionStateChangedEvent(UniqueId session_id,
                             SessionState old_state,
                             SessionState new_state)
        : Event(EventType::ShellStartup, session_id)
        , session_id_(session_id)
        , old_state_(old_state)
        , new_state_(new_state)
    {}

    [[nodiscard]] UniqueId     session_id() const noexcept { return session_id_; }
    [[nodiscard]] SessionState old_state()  const noexcept { return old_state_; }
    [[nodiscard]] SessionState new_state()  const noexcept { return new_state_; }

private:
    UniqueId     session_id_;
    SessionState old_state_;
    SessionState new_state_;
};

// ── WorkspaceSession ─────────────────────────────────────────────────

/// Represents a single workspace session with lifecycle, project binding,
/// and environment variable storage.  Thread-safe for concurrent access.
class WorkspaceSession {
public:
    /// Create a new session in Initializing state, then auto-transition to Active.
    [[nodiscard]] static ShellResult<WorkspaceSession> create(String name);

    /// Create with an explicit EventBus for state-change notifications.
    [[nodiscard]] static ShellResult<WorkspaceSession> create(String name, EventBus* bus);

    // Movable, not copyable (owns mutex).
    WorkspaceSession(WorkspaceSession&& other) noexcept;
    WorkspaceSession& operator=(WorkspaceSession&& other) noexcept;
    WorkspaceSession(const WorkspaceSession&) = delete;
    WorkspaceSession& operator=(const WorkspaceSession&) = delete;
    ~WorkspaceSession() = default;

    // ── Lifecycle ────────────────────────────────────────────────

    /// Transition to Active.  Valid from: Initializing, Suspended.
    [[nodiscard]] ShellStatus activate();

    /// Transition to Suspended.  Valid from: Active.
    [[nodiscard]] ShellStatus suspend();

    /// Transition through Closing to Closed.  Valid from: Active, Suspended.
    [[nodiscard]] ShellStatus close();

    // ── Accessors ────────────────────────────────────────────────

    [[nodiscard]] UniqueId      session_id()     const noexcept { return session_id_; }
    [[nodiscard]] const String& session_name()   const noexcept { return session_name_; }
    [[nodiscard]] Timestamp     created_at()     const noexcept { return created_at_; }
    [[nodiscard]] Timestamp     last_active_at() const noexcept;
    [[nodiscard]] SessionState  get_state()      const noexcept;

    void set_session_name(String name);

    // ── Project binding ──────────────────────────────────────────

    /// Bind a project to this session.  Requires Active state.
    [[nodiscard]] ShellStatus set_active_project(UniqueId project_id);

    /// Clear the active project binding.
    void clear_active_project();

    /// Get the currently bound project id, if any.
    [[nodiscard]] std::optional<UniqueId> active_project_id() const;

    // ── Environment variables ────────────────────────────────────

    void set_env(const String& key, String value);
    [[nodiscard]] std::optional<String> get_env(const String& key) const;
    bool remove_env(const String& key);
    [[nodiscard]] std::unordered_map<String, String> environment_variables() const;

    // ── Serialization ────────────────────────────────────────────

    /// Serialize to a JSON string.
    [[nodiscard]] String to_json() const;

    /// Deserialize from a JSON string.
    [[nodiscard]] static ShellResult<WorkspaceSession> from_json(StringView json);

private:
    /// Private constructor used by create() and from_json().
    WorkspaceSession(UniqueId id, String name, Timestamp created,
                     Timestamp last_active, SessionState state,
                     std::optional<UniqueId> project,
                     std::unordered_map<String, String> env,
                     EventBus* bus);

    /// Attempt a state transition; returns InvalidState on illegal transitions.
    [[nodiscard]] ShellStatus transition_to(SessionState target);

    /// Emit a state-change event if an EventBus is attached.
    void emit_state_change(SessionState old_state, SessionState new_state);

    UniqueId                            session_id_;
    String                              session_name_;
    Timestamp                           created_at_;
    Timestamp                           last_active_at_;
    SessionState                        state_;
    std::optional<UniqueId>             active_project_id_;
    std::unordered_map<String, String>  env_vars_;
    EventBus*                           event_bus_ = nullptr;
    mutable std::mutex                  mutex_;
};

} // namespace hala::shell
