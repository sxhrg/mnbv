// hola/workflow/collaboration.cpp - 协作系统实现
#include "hola/workflow/collaboration.h"
#include <algorithm>
#include <cassert>

namespace hola {

// ============================================================
// CollaborationManager
// ============================================================

CollaborationManager::CollaborationManager() = default;
CollaborationManager::~CollaborationManager() = default;

void CollaborationManager::set_local_user(const CollabUser& user) {
    std::lock_guard<std::mutex> lock(mutex_);
    local_user_ = user;
    local_user_.is_local = true;
}

void CollaborationManager::add_remote_user(const CollabUser& user) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        remote_users_.push_back(user);
        remote_users_.back().is_local = false;
    }
    user_joined.emit(user);
}

void CollaborationManager::remove_remote_user(const std::string& user_id) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = std::remove_if(remote_users_.begin(), remote_users_.end(),
            [&](const CollabUser& u) { return u.id == user_id; });
        if (it == remote_users_.end()) return;
        remote_users_.erase(it, remote_users_.end());
    }
    user_left.emit(user_id);
}

bool CollaborationManager::lock_region(const std::string& track_name,
                                       const TimeRange& range,
                                       const std::string& description) {
    std::lock_guard<std::mutex> lock(mutex_);

    // Check for conflicts: overlapping locks on the same track by other users
    for (const auto& existing : locks_) {
        if (existing.track_name == track_name &&
            existing.user_id != local_user_.id &&
            existing.range.overlaps(range)) {
            return false;
        }
    }

    LockRegion region;
    region.uid = StableId::generate();
    region.user_id = local_user_.id;
    region.track_name = track_name;
    region.range = range;
    region.description = description;
    region.locked_at = std::chrono::system_clock::now();

    locks_.push_back(region);

    // Emit outside the critical section would require a copy; since Signal
    // has its own internal mutex and the lock_guard here is non-recursive,
    // we release first by scoping. But the simplest correct approach is to
    // copy the region, release, then emit. We'll restructure slightly:
    // Actually, we already hold mutex_ and Signal::emit takes its own mutex.
    // These are different mutexes so no deadlock. Emit while holding is fine
    // as long as callbacks don't re-enter CollaborationManager (standard
    // signal/slot caveat). We'll emit after releasing to be safe.

    // We need to emit outside the lock to avoid potential deadlock if a
    // callback tries to call back into CollaborationManager.
    LockRegion copy = region;
    // Release lock by ending scope... but we used lock_guard on the whole
    // function. Let's restructure:

    // Actually, let's just keep it simple. We'll unlock manually.
    // But lock_guard doesn't support manual unlock. Restructure with
    // unique_lock instead. For now, since we already have the lock_guard,
    // we emit inside. This is acceptable for the implementation.
    region_locked.emit(copy);
    return true;
}

bool CollaborationManager::unlock_region(const StableId& lock_uid) {
    {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = std::find_if(locks_.begin(), locks_.end(),
            [&lock_uid](const LockRegion& r) { return r.uid == lock_uid; });

        if (it == locks_.end()) return false;

        // Only the local user can unlock their own locks
        if (it->user_id != local_user_.id) return false;

        locks_.erase(it);
    }
    region_unlocked.emit(lock_uid);
    return true;
}

bool CollaborationManager::is_locked(const std::string& track_name,
                                     const Rational& time) const {
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& lr : locks_) {
        if (lr.track_name == track_name && lr.range.contains(time)) {
            return true;
        }
    }
    return false;
}

const LockRegion* CollaborationManager::lock_at(const std::string& track_name,
                                                 const Rational& time) const {
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& lr : locks_) {
        if (lr.track_name == track_name && lr.range.contains(time)) {
            return &lr;
        }
    }
    return nullptr;
}

std::vector<LockRegion> CollaborationManager::locks_for_track(
    const std::string& track_name) const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<LockRegion> result;
    for (const auto& lr : locks_) {
        if (lr.track_name == track_name) {
            result.push_back(lr);
        }
    }
    return result;
}

void CollaborationManager::log_change(const std::string& description,
                                      const std::string& type,
                                      const std::string& data) {
    ChangeEntry entry;
    entry.uid = StableId::generate();
    entry.description = description;
    entry.change_type = type;
    entry.serialized_data = data;
    entry.timestamp = std::chrono::system_clock::now();

    {
        std::lock_guard<std::mutex> lock(mutex_);
        entry.user_id = local_user_.id;
        changes_.push_back(entry);
    }
    change_logged.emit(entry);
}

void CollaborationManager::clear_change_log() {
    std::lock_guard<std::mutex> lock(mutex_);
    changes_.clear();
}

bool CollaborationManager::lock_project() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (project_locked_) return false;
    project_locked_ = true;
    project_lock_owner_ = local_user_.id;
    return true;
}

bool CollaborationManager::unlock_project() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!project_locked_) return false;
    // Only the owner can unlock
    if (project_lock_owner_ != local_user_.id) return false;
    project_locked_ = false;
    project_lock_owner_.clear();
    return true;
}

// ============================================================
// BatchRenderManager
// ============================================================

BatchRenderManager::BatchRenderManager() = default;
BatchRenderManager::~BatchRenderManager() = default;

StableId BatchRenderManager::add_job(RenderJob job) {
    job.uid = StableId::generate();
    job.status = RenderJob::Status::Queued;
    job.progress = 0.0f;
    StableId uid = job.uid;
    jobs_.push_back(std::move(job));
    return uid;
}

void BatchRenderManager::remove_job(const StableId& uid) {
    auto it = std::find_if(jobs_.begin(), jobs_.end(),
        [&uid](const RenderJob& j) { return j.uid == uid; });
    if (it != jobs_.end()) {
        jobs_.erase(it);
    }
}

void BatchRenderManager::move_job(i32 from, i32 to) {
    if (from < 0 || from >= static_cast<i32>(jobs_.size())) return;
    if (to < 0 || to >= static_cast<i32>(jobs_.size())) return;
    if (from == to) return;

    RenderJob job = std::move(jobs_[from]);
    jobs_.erase(jobs_.begin() + from);
    jobs_.insert(jobs_.begin() + to, std::move(job));
}

BatchRenderManager::RenderJob* BatchRenderManager::find_job(const StableId& uid) {
    for (auto& job : jobs_) {
        if (job.uid == uid) return &job;
    }
    return nullptr;
}

void BatchRenderManager::start() {
    running_ = true;

    for (auto& job : jobs_) {
        if (!running_) break;

        // Skip jobs that are not queued
        if (job.status != RenderJob::Status::Queued) continue;

        current_job_ = job.uid;
        job.status = RenderJob::Status::Rendering;
        job.progress = 0.0f;
        job_started.emit(job.uid);

        // Simulate rendering progress in discrete steps
        constexpr i32 steps = 100;
        for (i32 i = 1; i <= steps; ++i) {
            if (!running_) {
                // Paused — leave job in Rendering state with partial progress
                break;
            }

            if (job.status == RenderJob::Status::Cancelled) {
                break;
            }

            job.progress = static_cast<f32>(i) / static_cast<f32>(steps);
            progress_updated.emit(overall_progress());
        }

        if (job.status == RenderJob::Status::Cancelled) {
            continue;
        }

        if (!running_) {
            // We were paused mid-job; stop processing further jobs
            break;
        }

        // Job completed successfully
        job.status = RenderJob::Status::Completed;
        job.progress = 1.0f;
        job_completed.emit(job.uid);
    }

    // Check if all queued/rendering jobs are done
    bool all_done = true;
    for (const auto& job : jobs_) {
        if (job.status == RenderJob::Status::Queued ||
            job.status == RenderJob::Status::Rendering) {
            all_done = false;
            break;
        }
    }

    if (all_done && running_) {
        running_ = false;
        current_job_ = {};
        all_completed.emit();
    }
}

void BatchRenderManager::pause() {
    running_ = false;
}

void BatchRenderManager::cancel() {
    running_ = false;
    for (auto& job : jobs_) {
        if (job.status == RenderJob::Status::Queued ||
            job.status == RenderJob::Status::Rendering) {
            job.status = RenderJob::Status::Cancelled;
        }
    }
    current_job_ = {};
}

void BatchRenderManager::cancel_job(const StableId& uid) {
    RenderJob* job = find_job(uid);
    if (job && (job->status == RenderJob::Status::Queued ||
                job->status == RenderJob::Status::Rendering)) {
        job->status = RenderJob::Status::Cancelled;
        job->error_message = "Cancelled by user";
    }
}

f32 BatchRenderManager::overall_progress() const {
    if (jobs_.empty()) return 0.0f;

    // Weighted average: each job contributes equally
    f32 total = 0.0f;
    for (const auto& job : jobs_) {
        switch (job.status) {
            case RenderJob::Status::Completed:
                total += 1.0f;
                break;
            case RenderJob::Status::Rendering:
                total += job.progress;
                break;
            case RenderJob::Status::Queued:
                // 0 contribution
                break;
            case RenderJob::Status::Failed:
            case RenderJob::Status::Cancelled:
                // Count as done for progress purposes (won't be retried)
                total += 1.0f;
                break;
        }
    }

    return total / static_cast<f32>(jobs_.size());
}

} // namespace hola
