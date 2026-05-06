#include "test_framework.h"

#include "hola/core/buffer.h"

#include <cstring>

using namespace hola;

TEST(buffer_alloc) {
    auto buf = Buffer::Alloc(1024);
    ASSERT_TRUE(buf != nullptr);
    ASSERT_EQ(buf->size(), 1024u);
    ASSERT_TRUE(buf->data() != nullptr);

    std::memset(buf->data(), 0xAB, 1024);
    ASSERT_EQ(buf->data()[0], 0xAB);
    ASSERT_EQ(buf->data()[1023], 0xAB);
    return true;
}

TEST(buffer_describe_view_tracks_slice_offset) {
    auto root = Buffer::Alloc(256);
    ASSERT_TRUE(root != nullptr);

    auto slice = root->slice(32, 64);
    ASSERT_TRUE(slice != nullptr);
    ASSERT_EQ(slice->byte_offset(), 32u);

    auto view = slice->describe_view();
    ASSERT_TRUE(view.is_valid());
    ASSERT_EQ(view.byte_offset, 32);
    ASSERT_EQ(view.byte_size, 64);
    ASSERT_EQ(view.end_offset(), 96);
    return true;
}

TEST(buffer_describe_view_rejects_out_of_range_requests) {
    auto root = Buffer::Alloc(64);
    ASSERT_TRUE(root != nullptr);

    auto invalid_slice = root->slice(48, 32);
    ASSERT_TRUE(invalid_slice == nullptr);

    auto invalid_view = root->describe_view(40, 32);
    ASSERT_TRUE(!invalid_view.is_valid());
    return true;
}

TEST(buffer_wrap) {
    bool freed = false;
    u8* raw = static_cast<u8*>(std::malloc(512));
    std::memset(raw, 0x42, 512);

    {
        auto buf = Buffer::Wrap(
            raw,
            512,
            [&freed](u8* data, void*) {
                std::free(data);
                freed = true;
            });
        ASSERT_TRUE(buf != nullptr);
        ASSERT_EQ(buf->data()[0], 0x42);
        ASSERT_EQ(buf->size(), 512u);
    }

    ASSERT_TRUE(freed);
    return true;
}

TEST(buffer_slice_readonly_state_propagates_and_make_writable_detaches_aliases) {
    auto root = Buffer::Alloc(64);
    ASSERT_TRUE(root != nullptr);
    std::memset(root->data(), 0x11, root->size());

    auto slice = root->slice(16, 16);
    ASSERT_TRUE(slice != nullptr);
    ASSERT_TRUE(!root->writable());

    root->set_readonly(true);
    ASSERT_TRUE(!slice->writable());
    ASSERT_EQ(root->describe_view().access, algo::AccessMode::ReadOnly);
    ASSERT_EQ(slice->describe_view().access, algo::AccessMode::ReadOnly);

    slice->set_readonly(false);
    ASSERT_EQ(root->describe_view().access, algo::AccessMode::ReadWrite);

    auto writable = slice->make_writable();
    ASSERT_TRUE(writable != nullptr);
    ASSERT_TRUE(writable.get() != slice.get());
    ASSERT_TRUE(writable->writable());
    ASSERT_EQ(writable->size(), 16u);
    ASSERT_EQ(writable->byte_offset(), 0u);
    ASSERT_EQ(std::memcmp(writable->data(), slice->data(), 16), 0);

    writable->data()[0] = 0x7A;
    ASSERT_EQ(slice->data()[0], 0x11);
    return true;
}

TEST(buffer_pool) {
    BufferPool pool(4096, 4);

    auto b1 = pool.get();
    ASSERT_TRUE(b1 != nullptr);
    ASSERT_EQ(b1->size(), 4096u);

    auto b2 = pool.get();
    ASSERT_TRUE(b2 != nullptr);

    u8* b1_data = b1->data();
    b1.reset();

    ASSERT_EQ(pool.available(), 1);

    auto b3 = pool.get();
    ASSERT_TRUE(b3 != nullptr);
    ASSERT_EQ(b3->data(), b1_data);
    return true;
}

TEST(buffer_pool_buffers_can_outlive_pool) {
    BufferPtr first;
    BufferPtr second;

    {
        BufferPool pool(128, 2);
        first = pool.get();
        second = pool.get();

        ASSERT_TRUE(first != nullptr);
        ASSERT_TRUE(second != nullptr);

        first->data()[0] = 0x21;
        second->data()[0] = 0x43;
    }

    ASSERT_EQ(first->data()[0], 0x21);
    ASSERT_EQ(second->data()[0], 0x43);

    first.reset();
    second.reset();
    return true;
}
