#pragma once

#include "hola/core/status.h"
#include "hola/core/types.h"

#include <vector>

namespace hola::ml {

struct MemoryBlock {
    i64 offset = 0;
    i64 size = 0;
    i32 tensor_id = -1;
    bool is_allocated = false;
};

struct MemoryPlan {
    std::vector<MemoryBlock> blocks;
    i64 total_bytes = 0;
    i64 peak_bytes = 0;
};

class MemoryPlanner {
public:
    Status request(i32 tensor_id, i64 size_bytes);
    Status release(i32 tensor_id);
    Result<MemoryPlan> plan() const;
    void reset();

private:
    struct Entry {
        i32 tensor_id = -1;
        i64 size_bytes = 0;
        bool alive = false;
    };

    struct Event {
        enum Kind {
            Alloc,
            Free,
        };

        Kind kind = Alloc;
        i32 tensor_id = -1;
        i32 order = 0;
    };

    std::vector<Entry> entries_;
    std::vector<Event> events_;
    i32 event_order_ = 0;

    const Entry* find_entry(i32 tensor_id) const;
    Entry* find_entry_mut(i32 tensor_id);
};

} // namespace hola::ml
