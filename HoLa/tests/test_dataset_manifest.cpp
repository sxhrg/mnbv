// tests/test_dataset_manifest.cpp - DatasetManifest 测试
#include "test_framework.h"
#include "hola/ml/dataset_manifest.h"
#include <cstdio>
#include <string>

using namespace hola;
using namespace hola::ml;

TEST(dataset_manifest_add_find) {
    DatasetManifest m;
    DatasetEntry e1{"data/img001.png", "cat", 1024, "abc123"};
    auto s = m.add(e1);
    ASSERT_TRUE(s.ok());
    ASSERT_EQ(m.count(), 1);

    auto* found = m.find("data/img001.png");
    ASSERT_TRUE(found != nullptr);
    ASSERT_TRUE(found->path == "data/img001.png");
    ASSERT_TRUE(found->label == "cat");
    ASSERT_EQ(found->size_bytes, 1024);
    ASSERT_TRUE(found->checksum == "abc123");
    return true;
}

TEST(dataset_manifest_add_duplicate) {
    DatasetManifest m;
    m.add({"data/a.png", "cat", 100, "x"});
    auto s = m.add({"data/a.png", "dog", 200, "y"});
    ASSERT_TRUE(!s.ok());
    ASSERT_EQ(m.count(), 1);
    return true;
}

TEST(dataset_manifest_add_empty_path) {
    DatasetManifest m;
    auto s = m.add({"", "cat", 100, "x"});
    ASSERT_TRUE(!s.ok());
    return true;
}

TEST(dataset_manifest_remove) {
    DatasetManifest m;
    m.add({"a.png", "cat", 100, "x"});
    m.add({"b.png", "dog", 200, "y"});
    ASSERT_EQ(m.count(), 2);

    auto s = m.remove("a.png");
    ASSERT_TRUE(s.ok());
    ASSERT_EQ(m.count(), 1);
    ASSERT_TRUE(m.find("a.png") == nullptr);
    ASSERT_TRUE(m.find("b.png") != nullptr);
    return true;
}

TEST(dataset_manifest_remove_not_found) {
    DatasetManifest m;
    auto s = m.remove("nonexistent.png");
    ASSERT_TRUE(!s.ok());
    return true;
}

TEST(dataset_manifest_entries_span) {
    DatasetManifest m;
    m.add({"a.png", "cat", 100, "x"});
    m.add({"b.png", "dog", 200, "y"});
    m.add({"c.png", "cat", 300, "z"});

    auto entries = m.entries();
    ASSERT_EQ(static_cast<i32>(entries.size()), 3);
    ASSERT_TRUE(entries[0].path == "a.png");
    ASSERT_TRUE(entries[1].path == "b.png");
    ASSERT_TRUE(entries[2].path == "c.png");
    return true;
}

TEST(dataset_manifest_filter_by_label) {
    DatasetManifest m;
    m.add({"a.png", "cat", 100, "x"});
    m.add({"b.png", "dog", 200, "y"});
    m.add({"c.png", "cat", 300, "z"});
    m.add({"d.png", "bird", 400, "w"});

    auto cats = m.filter_by_label("cat");
    ASSERT_EQ(static_cast<i32>(cats.size()), 2);
    ASSERT_TRUE(cats[0]->path == "a.png");
    ASSERT_TRUE(cats[1]->path == "c.png");

    auto dogs = m.filter_by_label("dog");
    ASSERT_EQ(static_cast<i32>(dogs.size()), 1);

    auto fish = m.filter_by_label("fish");
    ASSERT_EQ(static_cast<i32>(fish.size()), 0);
    return true;
}

TEST(dataset_manifest_total_size) {
    DatasetManifest m;
    m.add({"a.png", "cat", 100, "x"});
    m.add({"b.png", "dog", 200, "y"});
    m.add({"c.png", "cat", 300, "z"});
    ASSERT_EQ(m.total_size_bytes(), 600);
    return true;
}

TEST(dataset_manifest_clear) {
    DatasetManifest m;
    m.add({"a.png", "cat", 100, "x"});
    m.add({"b.png", "dog", 200, "y"});
    ASSERT_EQ(m.count(), 2);
    m.clear();
    ASSERT_EQ(m.count(), 0);
    ASSERT_EQ(m.total_size_bytes(), 0);
    return true;
}

TEST(dataset_manifest_save_load_roundtrip) {
    // 写入临时文件
    const char* tmp_path = "_test_manifest_tmp.json";

    {
        DatasetManifest m;
        m.add({"train/img001.png", "cat", 1024, "sha256_aaa"});
        m.add({"train/img002.png", "dog", 2048, "sha256_bbb"});
        m.add({"val/img003.png", "cat", 512, "sha256_ccc"});
        auto s = m.save_json(tmp_path);
        ASSERT_TRUE(s.ok());
    }

    {
        DatasetManifest m;
        auto s = m.load_json(tmp_path);
        ASSERT_TRUE(s.ok());
        ASSERT_EQ(m.count(), 3);
        ASSERT_EQ(m.total_size_bytes(), 1024 + 2048 + 512);

        auto* e1 = m.find("train/img001.png");
        ASSERT_TRUE(e1 != nullptr);
        ASSERT_TRUE(e1->label == "cat");
        ASSERT_EQ(e1->size_bytes, 1024);
        ASSERT_TRUE(e1->checksum == "sha256_aaa");

        auto* e2 = m.find("train/img002.png");
        ASSERT_TRUE(e2 != nullptr);
        ASSERT_TRUE(e2->label == "dog");
        ASSERT_EQ(e2->size_bytes, 2048);

        auto* e3 = m.find("val/img003.png");
        ASSERT_TRUE(e3 != nullptr);
        ASSERT_TRUE(e3->label == "cat");
        ASSERT_EQ(e3->size_bytes, 512);
        ASSERT_TRUE(e3->checksum == "sha256_ccc");

        auto cats = m.filter_by_label("cat");
        ASSERT_EQ(static_cast<i32>(cats.size()), 2);
    }

    // 清理临时文件
    std::remove(tmp_path);
    return true;
}

TEST(dataset_manifest_load_nonexistent) {
    DatasetManifest m;
    auto s = m.load_json("__nonexistent_file_12345.json");
    ASSERT_TRUE(!s.ok());
    return true;
}

TEST(dataset_manifest_save_load_empty_fields) {
    const char* tmp_path = "_test_manifest_empty_tmp.json";

    {
        DatasetManifest m;
        m.add({"file.bin", "", 0, ""});
        auto s = m.save_json(tmp_path);
        ASSERT_TRUE(s.ok());
    }

    {
        DatasetManifest m;
        auto s = m.load_json(tmp_path);
        ASSERT_TRUE(s.ok());
        ASSERT_EQ(m.count(), 1);
        auto* e = m.find("file.bin");
        ASSERT_TRUE(e != nullptr);
        ASSERT_TRUE(e->label.empty());
        ASSERT_EQ(e->size_bytes, 0);
        ASSERT_TRUE(e->checksum.empty());
    }

    std::remove(tmp_path);
    return true;
}
