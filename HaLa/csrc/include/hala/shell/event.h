/**
 * hala/shell/event.h - Event system
 *
 * Publish-subscribe event bus for the HaLa desktop shell.
 * Thread-safe, lock-based implementation.
 */
#pragma once

#include "types.h"

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>
#include <thread>
#include <condition_variable>
#include <queue>

namespace hala::shell {

// ── EventType ─────────────────────────────────────────────────────

enum class EventType : uint32_t {
    // Window events
    WindowCreated        = 100,
    WindowDestroyed      = 101,
    WindowResized        = 102,
    WindowMoved          = 103,
    WindowFocusGained    = 104,
    WindowFocusLost      = 105,
    WindowMinimized      = 106,
    WindowMaximized      = 107,
    WindowRestored       = 108,
    WindowCloseRequested = 109,

    // Panel events
    PanelOpened          = 200,
    PanelClosed          = 201,
    PanelActivated       = 202,
    PanelDeactivated     = 203,
    PanelResized         = 204,
    PanelDocked          = 205,
    PanelUndocked        = 206,
    PanelMoved           = 207,

    // Project events
    ProjectOpened        = 300,
    ProjectClosed        = 301,
    ProjectSaved         = 302,
    ProjectModified      = 303,
    ProjectSettingsChanged = 304,

    // Task events
    TaskStarted          = 400,
    TaskProgress         = 401,
    TaskCompleted        = 402,
    TaskFailed           = 403,
    TaskCancelled        = 404,

    // Result events
    ResultReady          = 500,
    ResultUpdated        = 501,
    ResultDiscarded      = 502,

    // Navigation events
    NavigationRequested  = 600,
    NavigationCompleted  = 601,
    NavigationBack       = 602,
    NavigationForward    = 603,

    // Command events
    CommandExecuted      = 700,
    CommandUndone        = 701,
    CommandRedone        = 702,

    // System events
    ShellStartup         = 900,
    ShellShutdown        = 901,
    ThemeChanged         = 902,
    LocaleChanged        = 903,

    // User-defined events start here
    UserDefined          = 10000,
};

// ── Event ─────────────────────────────────────────────────────────

/// Base class for all shell events.
class Event {
public:
    explicit Event(EventType type, UniqueId source = UniqueId::null())
        : type_(type)
        , timestamp_(current_timestamp())
        , source_id_(source)
        , handled_(false)
    {}

    virtual ~Event() = default;

    // Non-copyable, movable.
    Event(const Event&) = delete;
    Event& operator=(const Event&) = delete;
    Event(Event&&) noexcept = default;
    Event& operator=(Event&&) noexcept = default;

    [[nodiscard]] EventType  type()      const noexcept { return type_; }
    [[nodiscard]] Timestamp  timestamp() const noexcept { return timestamp_; }
    [[nodiscard]] UniqueId   source_id() const noexcept { return source_id_; }

    [[nodiscard]] bool handled() const noexcept { return handled_; }
    void mark_handled() noexcept { handled_ = true; }

private:
    EventType type_;
    Timestamp timestamp_;
    UniqueId  source_id_;
    bool      handled_;
};

// ── EventListener ─────────────────────────────────────────────────

/// Interface for objects that want to receive events via virtual dispatch.
class EventListener {
public:
    virtual ~EventListener() = default;

    /// Called when a subscribed event is published.
    virtual void on_event(const Event& event) = 0;
};

// ── Subscription handle ───────────────────────────────────────────

/// Opaque subscription identifier returned by EventBus::subscribe.
using SubscriptionId = uint64_t;

// ── EventBus ──────────────────────────────────────────────────────

/// Thread-safe publish-subscribe event bus.
///
/// Subscribers are invoked synchronously on the publishing thread for
/// publish(), or on a dedicated dispatch thread for publish_async().
class EventBus {
public:
    using Callback = std::function<void(const Event&)>;

    EventBus();
    ~EventBus();

    // Non-copyable, non-movable.
    EventBus(const EventBus&) = delete;
    EventBus& operator=(const EventBus&) = delete;

    /// Subscribe a callback to a specific event type.
    /// Returns a SubscriptionId that can be used to unsubscribe.
    [[nodiscard]] SubscriptionId subscribe(EventType type, Callback callback);

    /// Subscribe an EventListener to a specific event type.
    [[nodiscard]] SubscriptionId subscribe(EventType type, EventListener* listener);

    /// Remove a subscription by id.
    void unsubscribe(SubscriptionId id);

    /// Publish an event synchronously. All matching subscribers are called
    /// on the caller's thread before this function returns.
    void publish(const Event& event);

    /// Publish an event asynchronously. The event is cloned into an internal
    /// queue and dispatched on a background thread.
    /// Note: uses a type-erased clone via EventHolder.
    void publish_async(std::unique_ptr<Event> event);

    /// Drain the async queue and stop the background dispatch thread.
    /// Called automatically by the destructor.
    void shutdown();

    /// Returns the total number of active subscriptions.
    [[nodiscard]] size_t subscription_count() const;

private:
    struct Subscription {
        SubscriptionId id;
        EventType      type;
        Callback       callback;
    };

    // Synchronous dispatch helpers
    void dispatch(const Event& event);

    // Async dispatch thread
    void async_dispatch_loop();

    mutable std::mutex                                   mutex_;
    std::unordered_map<EventType, std::vector<Subscription>> subscribers_;
    std::atomic<SubscriptionId>                          next_id_{1};

    // Async infrastructure
    std::mutex                              async_mutex_;
    std::condition_variable                 async_cv_;
    std::queue<std::unique_ptr<Event>>      async_queue_;
    std::thread                             async_thread_;
    std::atomic<bool>                       running_{false};
};

} // namespace hala::shell
