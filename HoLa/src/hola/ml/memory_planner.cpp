#include "hola/ml/memory_planner.h"

#include <algorithm>

namespace hola::ml {

const MemoryPlanner::Entry* MemoryPlanner::find_entry(i32 tensor_id) const {
    for (const auto& entry : entries_) {
        if (entry.tensor_id == tensor_id) {
            return &entry;
        }
    }
    return nullptr;
}

MemoryPlanner::Entry* MemoryPlanner::find_entry_mut(i32 tensor_id) {
    for (auto& entry : entries_) {
        if (entry.tensor_id == tensor_id) {
            return &entry;
        }
    }
    return nullptr;
}

Status MemoryPlanner::request(i32 tensor_id, i64 size_bytes) {
    if (size_bytes <= 0) {
        return Status::invalid_argument("request: size must be positive", "ml");
    }
    if (find_entry(tensor_id) != nullptr) {
        return Status::invalid_argument("request: duplicate tensor_id", "ml");
    }

    entries_.push_back({tensor_id, size_bytes, true});
    events_.push_back({Event::Alloc, tensor_id, event_order_++});
    return {};
}

Status MemoryPlanner::release(i32 tensor_id) {
    Entry* entry = find_entry_mut(tensor_id);
    if (entry == nullptr) {
        return Status::not_found("release: tensor_id not found", "ml");
    }
    if (!entry->alive) {
        return Status::failed_precondition("release: tensor already released", "ml");
    }

    entry->alive = false;
    events_.push_back({Event::Free, tensor_id, event_order_++});
    return {};
}

Result<MemoryPlan> MemoryPlanner::plan() const {
    if (entries_.empty()) {
        return Status::failed_precondition("plan: no tensors requested", "ml");
    }

    struct Segment {
        i64 offset = 0;
        i64 size = 0;
    };
    struct Allocation {
        i64 offset = 0;
        i64 size = 0;
        i32 tensor_id = -1;
    };

    std::vector<Segment> free_segments;
    std::vector<Allocation> allocations;
    i64 watermark = 0;
    i64 peak = 0;

    const auto get_size = [this](i32 tensor_id) -> i64 {
        for (const auto& entry : entries_) {
            if (entry.tensor_id == tensor_id) {
                return entry.size_bytes;
            }
        }
        return 0;
    };

    const auto find_alloc = [&allocations](i32 tensor_id) -> Allocation* {
        for (auto& allocation : allocations) {
            if (allocation.tensor_id == tensor_id) {
                return &allocation;
            }
        }
        return nullptr;
    };

    for (const auto& event : events_) {
        if (event.kind == Event::Alloc) {
            const i64 needed = get_size(event.tensor_id);
            bool placed = false;
            for (auto it = free_segments.begin(); it != free_segments.end(); ++it) {
                if (it->size < needed) {
                    continue;
                }

                allocations.push_back({it->offset, needed, event.tensor_id});
                if (it->size == needed) {
                    free_segments.erase(it);
                } else {
                    it->offset += needed;
                    it->size -= needed;
                }
                placed = true;
                break;
            }

            if (!placed) {
                allocations.push_back({watermark, needed, event.tensor_id});
                watermark += needed;
            }

            i64 total_free = 0;
            for (const auto& segment : free_segments) {
                total_free += segment.size;
            }
            peak = std::max(peak, watermark - total_free);
            continue;
        }

        Allocation* allocation = find_alloc(event.tensor_id);
        if (allocation == nullptr) {
            continue;
        }

        free_segments.push_back({allocation->offset, allocation->size});
        std::sort(free_segments.begin(),
                  free_segments.end(),
                  [](const Segment& lhs, const Segment& rhs) {
                      return lhs.offset < rhs.offset;
                  });
        for (size_t i = 0; i + 1 < free_segments.size();) {
            if (free_segments[i].offset + free_segments[i].size ==
                free_segments[i + 1].offset) {
                free_segments[i].size += free_segments[i + 1].size;
                free_segments.erase(free_segments.begin() +
                                    static_cast<std::ptrdiff_t>(i + 1));
            } else {
                ++i;
            }
        }
    }

    MemoryPlan result;
    result.total_bytes = watermark;
    result.peak_bytes = peak;
    result.blocks.reserve(allocations.size());
    for (const auto& allocation : allocations) {
        result.blocks.push_back(
            {allocation.offset, allocation.size, allocation.tensor_id, true});
    }
    return result;
}

void MemoryPlanner::reset() {
    entries_.clear();
    events_.clear();
    event_order_ = 0;
}

} // namespace hola::ml
