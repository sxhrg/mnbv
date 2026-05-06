// hola/workflow/collaboration.h - 协作系统
// 支持多人协作编辑：
// - 项目锁定/解锁
// - 时间线区域锁定
// - 变更日志
// - 版本控制集成
#pragma once

#include "hola/core/types.h"
#include "hola/core/stable_id.h"
#include "hola/core/rational.h"
#include "hola/core/signal.h"
#include "hola/core/time_range.h"
#include <vector>
#include <string>
#include <memory>
#include <chrono>
#include <mutex>

namespace hola {

// ---- 用户信息 ----
struct CollabUser {
    std::string id;
    std::string name;
    std::string color;      // 用户标识色 (hex)
    bool        is_local = false;
};

// ---- 锁定区域 ----
struct LockRegion {
    StableId        uid;
    std::string     user_id;
    std::string     track_name;
    TimeRange       range;
    std::string     description;
    std::chrono::system_clock::time_point locked_at;
};

// ---- 变更记录 ----
struct ChangeEntry {
    StableId        uid;
    std::string     user_id;
    std::string     description;
    std::string     change_type;    // "edit", "add", "delete", "move"
    std::chrono::system_clock::time_point timestamp;
    // 可选：序列化的变更数据（用于回滚）
    std::string     serialized_data;
};

// ---- 协作管理器 ----
class CollaborationManager {
public:
    CollaborationManager();
    ~CollaborationManager();

    // 用户管理
    void set_local_user(const CollabUser& user);
    const CollabUser& local_user() const { return local_user_; }
    void add_remote_user(const CollabUser& user);
    void remove_remote_user(const std::string& user_id);
    const std::vector<CollabUser>& remote_users() const { return remote_users_; }

    // 区域锁定
    bool lock_region(const std::string& track_name, const TimeRange& range,
                     const std::string& description = "");
    bool unlock_region(const StableId& lock_uid);
    bool is_locked(const std::string& track_name, const Rational& time) const;
    const LockRegion* lock_at(const std::string& track_name, const Rational& time) const;
    std::vector<LockRegion> locks_for_track(const std::string& track_name) const;
    const std::vector<LockRegion>& all_locks() const { return locks_; }

    // 变更日志
    void log_change(const std::string& description, const std::string& type,
                    const std::string& data = "");
    const std::vector<ChangeEntry>& change_log() const { return changes_; }
    void clear_change_log();

    // 项目级锁定
    bool lock_project();
    bool unlock_project();
    bool is_project_locked() const { return project_locked_; }
    const std::string& project_lock_owner() const { return project_lock_owner_; }

    // 信号
    Signal<const LockRegion&>   region_locked;
    Signal<StableId>            region_unlocked;
    Signal<const ChangeEntry&>  change_logged;
    Signal<const CollabUser&>   user_joined;
    Signal<const std::string&>  user_left;

private:
    CollabUser local_user_;
    std::vector<CollabUser> remote_users_;
    std::vector<LockRegion> locks_;
    std::vector<ChangeEntry> changes_;
    bool project_locked_ = false;
    std::string project_lock_owner_;
    mutable std::mutex mutex_;

};

// ---- 批量渲染管理器 ----
class BatchRenderManager {
public:
    struct RenderJob {
        StableId        uid;
        std::string     name;
        std::string     output_path;
        std::string     format;         // "mp4", "mov", "mxf", "dpx", etc.
        std::string     codec;          // "h264", "h265", "prores", "dnxhd"
        i32             width = 0, height = 0;
        Rational        frame_rate;
        TimeRange       range;          // 渲染范围
        i64             bitrate = 0;
        i32             quality = 0;    // CRF/QP

        enum class Status : i32 {
            Queued,
            Rendering,
            Completed,
            Failed,
            Cancelled,
        } status = Status::Queued;

        f32             progress = 0.0f;    // 0~1
        std::string     error_message;
    };

    BatchRenderManager();
    ~BatchRenderManager();

    // 任务管理
    StableId add_job(RenderJob job);
    void remove_job(const StableId& uid);
    void move_job(i32 from, i32 to);
    RenderJob* find_job(const StableId& uid);
    const std::vector<RenderJob>& jobs() const { return jobs_; }

    // 执行
    void start();
    void pause();
    void cancel();
    void cancel_job(const StableId& uid);
    bool is_running() const { return running_; }

    // 当前进度
    f32 overall_progress() const;
    const StableId& current_job_uid() const { return current_job_; }

    // 信号
    Signal<StableId> job_started;
    Signal<StableId> job_completed;
    Signal<StableId> job_failed;
    Signal<f32>     progress_updated;
    Signal<>        all_completed;

private:
    std::vector<RenderJob> jobs_;
    bool running_ = false;
    StableId current_job_;
};

} // namespace hola
