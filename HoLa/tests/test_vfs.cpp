// tests/test_vfs.cpp - 路径抽象与虚拟文件系统测试
#include "test_framework.h"

#include "hola/core/vfs.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <string>

using namespace hola;

// ============================================================================
// VfsPath 构造与基本操作
// ============================================================================

TEST(vfs_path_empty) {
    VfsPath p;
    ASSERT_TRUE(p.empty());
    ASSERT_EQ(p.str(), std::string(""));
    return true;
}

TEST(vfs_path_from_string) {
    VfsPath p("hello/world");
    ASSERT_EQ(p.str(), std::string("hello/world"));
    return true;
}

TEST(vfs_path_backslash_normalized) {
    VfsPath p("a\\b\\c");
    ASSERT_EQ(p.str(), std::string("a/b/c"));
    return true;
}

TEST(vfs_path_dot_segments_normalized) {
    VfsPath p("assets/./plates/../shots/frame.exr");
    ASSERT_EQ(p.str(), std::string("assets/shots/frame.exr"));
    return true;
}

TEST(vfs_path_scheme_dot_segments_normalized) {
    VfsPath p("mem:///cache/./renders/../preview.png");
    ASSERT_EQ(p.str(), std::string("mem:///cache/preview.png"));
    ASSERT_EQ(p.scheme(), std::string_view("mem"));
    ASSERT_EQ(p.path_without_scheme(), std::string_view("/cache/preview.png"));
    return true;
}

TEST(vfs_path_from_native) {
#ifdef _WIN32
    auto p = VfsPath::from_native("C:\\Users\\test\\file.txt");
    ASSERT_EQ(p.str(), std::string("C:/Users/test/file.txt"));
#else
    auto p = VfsPath::from_native("/home/test/file.txt");
    ASSERT_EQ(p.str(), std::string("/home/test/file.txt"));
#endif
    return true;
}

TEST(vfs_path_to_native) {
    VfsPath p("a/b/c.txt");
#ifdef _WIN32
    ASSERT_EQ(p.to_native(), std::string("a\\b\\c.txt"));
#else
    ASSERT_EQ(p.to_native(), std::string("a/b/c.txt"));
#endif
    return true;
}

TEST(vfs_path_to_native_strips_scheme) {
    VfsPath p("file:///a/b/c.txt");
    auto native = p.to_native();
#ifdef _WIN32
    ASSERT_EQ(native, std::string("\\a\\b\\c.txt"));
#else
    ASSERT_EQ(native, std::string("/a/b/c.txt"));
#endif
    return true;
}

// ============================================================================
// VfsPath scheme解析
// ============================================================================

TEST(vfs_path_scheme_file) {
    VfsPath p("file:///tmp/test.txt");
    ASSERT_EQ(p.scheme(), std::string_view("file"));
    ASSERT_EQ(p.path_without_scheme(), std::string_view("/tmp/test.txt"));
    return true;
}

TEST(vfs_path_scheme_mem) {
    VfsPath p("mem:///data/cache");
    ASSERT_EQ(p.scheme(), std::string_view("mem"));
    ASSERT_EQ(p.path_without_scheme(), std::string_view("/data/cache"));
    return true;
}

TEST(vfs_path_scheme_asset) {
    VfsPath p("asset://textures/sky.png");
    ASSERT_EQ(p.scheme(), std::string_view("asset"));
    ASSERT_EQ(p.path_without_scheme(), std::string_view("textures/sky.png"));
    return true;
}

TEST(vfs_path_no_scheme) {
    VfsPath p("/usr/local/bin");
    ASSERT_TRUE(p.scheme().empty());
    ASSERT_EQ(p.path_without_scheme(), std::string_view("/usr/local/bin"));
    return true;
}

// ============================================================================
// VfsPath 拼接
// ============================================================================

TEST(vfs_path_join_basic) {
    VfsPath a("a/b");
    VfsPath b("c/d");
    auto result = a.join(b);
    ASSERT_EQ(result.str(), std::string("a/b/c/d"));
    return true;
}

TEST(vfs_path_join_trailing_slash) {
    VfsPath a("a/b/");
    VfsPath b("c");
    auto result = a.join(b);
    ASSERT_EQ(result.str(), std::string("a/b/c"));
    return true;
}

TEST(vfs_path_join_empty_child) {
    VfsPath a("a/b");
    VfsPath b;
    auto result = a.join(b);
    ASSERT_EQ(result.str(), std::string("a/b"));
    return true;
}

TEST(vfs_path_join_empty_parent) {
    VfsPath a;
    VfsPath b("c/d");
    auto result = a.join(b);
    ASSERT_EQ(result.str(), std::string("c/d"));
    return true;
}

TEST(vfs_path_join_absolute_child) {
    VfsPath a("a/b");
    VfsPath b("/abs/path");
    auto result = a.join(b);
    ASSERT_EQ(result.str(), std::string("/abs/path"));
    return true;
}

TEST(vfs_path_join_child_with_scheme) {
    VfsPath a("a/b");
    VfsPath b("mem:///data");
    auto result = a.join(b);
    ASSERT_EQ(result.str(), std::string("mem:///data"));
    return true;
}

TEST(vfs_path_join_normalizes_result) {
    VfsPath a("project/cache");
    VfsPath b("./frames/../preview.png");
    auto result = a.join(b);
    ASSERT_EQ(result.str(), std::string("project/cache/preview.png"));
    return true;
}

TEST(vfs_path_operator_slash) {
    VfsPath a("project");
    auto result = a / VfsPath("src") / "main.cpp";
    ASSERT_EQ(result.str(), std::string("project/src/main.cpp"));
    return true;
}

// ============================================================================
// VfsPath parent / filename / stem / extension
// ============================================================================

TEST(vfs_path_parent_basic) {
    VfsPath p("a/b/file.txt");
    ASSERT_EQ(p.parent().str(), std::string("a/b"));
    return true;
}

TEST(vfs_path_parent_root) {
    VfsPath p("/file.txt");
    ASSERT_EQ(p.parent().str(), std::string("/"));
    return true;
}

TEST(vfs_path_parent_no_slash) {
    VfsPath p("file.txt");
    ASSERT_TRUE(p.parent().empty());
    return true;
}

TEST(vfs_path_parent_with_scheme) {
    VfsPath p("mem:///data/cache/file.bin");
    ASSERT_EQ(p.parent().str(), std::string("mem:///data/cache"));
    return true;
}

TEST(vfs_path_filename_basic) {
    VfsPath p("a/b/file.txt");
    ASSERT_EQ(p.filename(), std::string_view("file.txt"));
    return true;
}

TEST(vfs_path_filename_no_dir) {
    VfsPath p("file.txt");
    ASSERT_EQ(p.filename(), std::string_view("file.txt"));
    return true;
}

TEST(vfs_path_stem_basic) {
    VfsPath p("a/b/file.txt");
    ASSERT_EQ(p.stem(), std::string_view("file"));
    return true;
}

TEST(vfs_path_stem_no_ext) {
    VfsPath p("a/b/file");
    ASSERT_EQ(p.stem(), std::string_view("file"));
    return true;
}

TEST(vfs_path_stem_hidden) {
    VfsPath p("a/b/.hidden");
    ASSERT_EQ(p.stem(), std::string_view(".hidden"));
    return true;
}

TEST(vfs_path_extension_basic) {
    VfsPath p("a/b/file.txt");
    ASSERT_EQ(p.extension(), std::string_view(".txt"));
    return true;
}

TEST(vfs_path_extension_none) {
    VfsPath p("a/b/file");
    ASSERT_TRUE(p.extension().empty());
    return true;
}

TEST(vfs_path_extension_double) {
    VfsPath p("archive.tar.gz");
    ASSERT_EQ(p.extension(), std::string_view(".gz"));
    return true;
}

TEST(vfs_path_extension_hidden) {
    VfsPath p(".gitignore");
    ASSERT_TRUE(p.extension().empty());
    return true;
}

// ============================================================================
// VfsPath is_absolute / is_relative
// ============================================================================

TEST(vfs_path_is_absolute_unix) {
    ASSERT_TRUE(VfsPath("/foo/bar").is_absolute());
    ASSERT_TRUE(VfsPath("file:///tmp").is_absolute());
    ASSERT_TRUE(VfsPath("mem:///data").is_absolute());
    return true;
}

TEST(vfs_path_is_relative) {
    ASSERT_TRUE(VfsPath("foo/bar").is_relative());
    ASSERT_TRUE(VfsPath("").is_relative());
    return true;
}

#ifdef _WIN32
TEST(vfs_path_is_absolute_win) {
    ASSERT_TRUE(VfsPath("C:/foo").is_absolute());
    ASSERT_TRUE(VfsPath("D:/bar").is_absolute());
    return true;
}
#endif

// ============================================================================
// VfsPath 比较
// ============================================================================

TEST(vfs_path_compare_equal) {
    VfsPath a("a/b/c");
    VfsPath b("a/b/c");
    ASSERT_TRUE(a == b);
    ASSERT_TRUE(!(a != b));
    return true;
}

TEST(vfs_path_compare_not_equal) {
    VfsPath a("a/b/c");
    VfsPath b("a/b/d");
    ASSERT_TRUE(a != b);
    ASSERT_TRUE(!(a == b));
    return true;
}

TEST(vfs_path_compare_less) {
    VfsPath a("aaa");
    VfsPath b("bbb");
    ASSERT_TRUE(a < b);
    ASSERT_TRUE(!(b < a));
    return true;
}

// ============================================================================
// NativeFileSystem 基本读写（临时目录）
// ============================================================================

TEST(native_fs_write_read) {
    NativeFileSystem nfs;
    namespace fs = std::filesystem;

    auto tmp = fs::temp_directory_path() / "hola_vfs_test";
    fs::create_directories(tmp);
    auto file_path = VfsPath::from_native((tmp / "test.bin").string());

    // 写入
    std::vector<u8> data = {0x48, 0x6F, 0x4C, 0x61}; // "HoLa"
    auto ws = nfs.write_all(file_path, data);
    ASSERT_TRUE(ws.ok());

    // 存在性
    ASSERT_TRUE(nfs.exists(file_path));
    ASSERT_TRUE(nfs.is_file(file_path));
    ASSERT_TRUE(!nfs.is_directory(file_path));

    // 读取
    auto rd = nfs.read_all(file_path);
    ASSERT_TRUE(rd.ok());
    ASSERT_EQ(rd.value().size(), size_t(4));
    ASSERT_EQ(rd.value()[0], u8(0x48));
    ASSERT_EQ(rd.value()[3], u8(0x61));

    // 文件大小
    auto sz = nfs.file_size(file_path);
    ASSERT_TRUE(sz.ok());
    ASSERT_EQ(sz.value(), i64(4));

    // last_modified
    auto lm = nfs.last_modified(file_path);
    ASSERT_TRUE(lm.ok());
    ASSERT_TRUE(lm.value() >= 0);

    // 清理
    fs::remove_all(tmp);
    return true;
}

TEST(native_fs_directory_ops) {
    NativeFileSystem nfs;
    namespace fs = std::filesystem;

    auto tmp = fs::temp_directory_path() / "hola_vfs_test_dir";
    fs::remove_all(tmp); // 确保干净

    auto dir_path = VfsPath::from_native(tmp.string());
    auto sub_path = VfsPath::from_native((tmp / "sub").string());

    // create_directories
    auto cs = nfs.create_directories(sub_path);
    ASSERT_TRUE(cs.ok());
    ASSERT_TRUE(nfs.is_directory(dir_path));
    ASSERT_TRUE(nfs.is_directory(sub_path));

    // 写入子文件
    auto f1 = VfsPath::from_native((tmp / "a.txt").string());
    auto f2 = VfsPath::from_native((tmp / "b.txt").string());
    std::vector<u8> d = {1, 2, 3};
    nfs.write_all(f1, d);
    nfs.write_all(f2, d);

    // list_directory
    auto ls = nfs.list_directory(dir_path);
    ASSERT_TRUE(ls.ok());
    ASSERT_TRUE(ls.value().size() >= 3); // sub, a.txt, b.txt

    // remove
    auto rs = nfs.remove(dir_path);
    ASSERT_TRUE(rs.ok());
    ASSERT_TRUE(!nfs.exists(dir_path));

    return true;
}

TEST(native_fs_not_found) {
    NativeFileSystem nfs;
    VfsPath p("/nonexistent_hola_vfs_path_12345/file.txt");
    ASSERT_TRUE(!nfs.exists(p));
    auto rd = nfs.read_all(p);
    ASSERT_TRUE(!rd.ok());
    ASSERT_EQ(rd.error().code(), StatusCode::NotFound);
    return true;
}

// ============================================================================
// MemoryFileSystem 完整CRUD
// ============================================================================

TEST(memfs_write_read) {
    MemoryFileSystem mfs;
    VfsPath p("/data/test.bin");

    std::vector<u8> data = {10, 20, 30, 40, 50};
    auto ws = mfs.write_all(p, data);
    ASSERT_TRUE(ws.ok());

    ASSERT_TRUE(mfs.exists(p));
    ASSERT_TRUE(mfs.is_file(p));
    ASSERT_TRUE(!mfs.is_directory(p));

    auto rd = mfs.read_all(p);
    ASSERT_TRUE(rd.ok());
    ASSERT_EQ(rd.value().size(), size_t(5));
    ASSERT_EQ(rd.value()[0], u8(10));
    ASSERT_EQ(rd.value()[4], u8(50));

    return true;
}

TEST(memfs_overwrite) {
    MemoryFileSystem mfs;
    VfsPath p("/file.dat");

    std::vector<u8> d1 = {1, 2, 3};
    mfs.write_all(p, d1);

    std::vector<u8> d2 = {4, 5};
    mfs.write_all(p, d2);

    auto rd = mfs.read_all(p);
    ASSERT_TRUE(rd.ok());
    ASSERT_EQ(rd.value().size(), size_t(2));
    ASSERT_EQ(rd.value()[0], u8(4));
    ASSERT_EQ(rd.value()[1], u8(5));

    return true;
}

TEST(memfs_file_size) {
    MemoryFileSystem mfs;
    VfsPath p("/sized.bin");

    std::vector<u8> data(1024, 0xAB);
    mfs.write_all(p, data);

    auto sz = mfs.file_size(p);
    ASSERT_TRUE(sz.ok());
    ASSERT_EQ(sz.value(), i64(1024));

    return true;
}

TEST(memfs_last_modified) {
    MemoryFileSystem mfs;
    VfsPath p("/timed.bin");

    std::vector<u8> data = {1};
    mfs.write_all(p, data);

    auto lm = mfs.last_modified(p);
    ASSERT_TRUE(lm.ok());
    ASSERT_TRUE(lm.value() > 0);

    return true;
}

TEST(memfs_remove_file) {
    MemoryFileSystem mfs;
    VfsPath p("/to_delete.txt");

    std::vector<u8> data = {1};
    mfs.write_all(p, data);
    ASSERT_TRUE(mfs.exists(p));

    auto rs = mfs.remove(p);
    ASSERT_TRUE(rs.ok());
    ASSERT_TRUE(!mfs.exists(p));

    return true;
}

TEST(memfs_remove_not_found) {
    MemoryFileSystem mfs;
    VfsPath p("/ghost.txt");
    auto rs = mfs.remove(p);
    ASSERT_TRUE(!rs.ok());
    ASSERT_EQ(rs.code(), StatusCode::NotFound);

    return true;
}

TEST(memfs_read_not_found) {
    MemoryFileSystem mfs;
    VfsPath p("/nope.bin");
    auto rd = mfs.read_all(p);
    ASSERT_TRUE(!rd.ok());
    ASSERT_EQ(rd.error().code(), StatusCode::NotFound);

    return true;
}

// ============================================================================
// MemoryFileSystem 目录操作
// ============================================================================

TEST(memfs_create_directories) {
    MemoryFileSystem mfs;
    VfsPath p("/a/b/c");

    auto cs = mfs.create_directories(p);
    ASSERT_TRUE(cs.ok());
    ASSERT_TRUE(mfs.is_directory(p));
    ASSERT_TRUE(mfs.is_directory(VfsPath("/a/b")));
    ASSERT_TRUE(mfs.is_directory(VfsPath("/a")));
    ASSERT_TRUE(mfs.is_directory(VfsPath("/")));

    return true;
}

TEST(memfs_auto_create_parent_on_write) {
    MemoryFileSystem mfs;
    VfsPath p("/x/y/z/file.dat");

    std::vector<u8> data = {99};
    auto ws = mfs.write_all(p, data);
    ASSERT_TRUE(ws.ok());

    // 父目录应自动创建
    ASSERT_TRUE(mfs.is_directory(VfsPath("/x/y/z")));
    ASSERT_TRUE(mfs.is_directory(VfsPath("/x/y")));
    ASSERT_TRUE(mfs.is_directory(VfsPath("/x")));

    return true;
}

TEST(memfs_list_directory) {
    MemoryFileSystem mfs;

    std::vector<u8> d = {1};
    mfs.write_all(VfsPath("/root/a.txt"), d);
    mfs.write_all(VfsPath("/root/b.txt"), d);
    mfs.create_directories(VfsPath("/root/sub"));
    mfs.write_all(VfsPath("/root/sub/deep.txt"), d);

    auto ls = mfs.list_directory(VfsPath("/root"));
    ASSERT_TRUE(ls.ok());
    ASSERT_EQ(ls.value().size(), size_t(3)); // a.txt, b.txt, sub

    // 不应包含深层文件
    bool found_deep = false;
    for (auto& entry : ls.value()) {
        if (entry.str().find("deep") != std::string::npos) {
            found_deep = true;
        }
    }
    ASSERT_TRUE(!found_deep);

    return true;
}

TEST(memfs_list_not_a_directory) {
    MemoryFileSystem mfs;
    VfsPath p("/file.txt");
    std::vector<u8> d = {1};
    mfs.write_all(p, d);

    auto ls = mfs.list_directory(p);
    ASSERT_TRUE(!ls.ok());
    ASSERT_EQ(ls.error().code(), StatusCode::InvalidArgument);

    return true;
}

TEST(memfs_remove_directory_recursive) {
    MemoryFileSystem mfs;

    std::vector<u8> d = {1};
    mfs.write_all(VfsPath("/dir/a.txt"), d);
    mfs.write_all(VfsPath("/dir/sub/b.txt"), d);

    ASSERT_TRUE(mfs.exists(VfsPath("/dir/a.txt")));
    ASSERT_TRUE(mfs.exists(VfsPath("/dir/sub/b.txt")));

    auto rs = mfs.remove(VfsPath("/dir"));
    ASSERT_TRUE(rs.ok());

    ASSERT_TRUE(!mfs.exists(VfsPath("/dir")));
    ASSERT_TRUE(!mfs.exists(VfsPath("/dir/a.txt")));
    ASSERT_TRUE(!mfs.exists(VfsPath("/dir/sub")));
    ASSERT_TRUE(!mfs.exists(VfsPath("/dir/sub/b.txt")));

    return true;
}

TEST(memfs_read_directory_fails) {
    MemoryFileSystem mfs;
    mfs.create_directories(VfsPath("/mydir"));

    auto rd = mfs.read_all(VfsPath("/mydir"));
    ASSERT_TRUE(!rd.ok());
    ASSERT_EQ(rd.error().code(), StatusCode::InvalidArgument);

    return true;
}

// ============================================================================
// VfsRegistry mount和resolve
// ============================================================================

TEST(vfs_registry_default_file_mount) {
    auto& reg = VfsRegistry::instance();
    VfsPath p("file:///tmp/test.txt");
    auto [fs, resolved] = reg.resolve(p);
    ASSERT_TRUE(fs != nullptr);
    ASSERT_EQ(resolved.str(), std::string("/tmp/test.txt"));
    return true;
}

TEST(vfs_registry_no_scheme_uses_file) {
    auto& reg = VfsRegistry::instance();
    VfsPath p("/some/path");
    auto [fs, resolved] = reg.resolve(p);
    ASSERT_TRUE(fs != nullptr);
    ASSERT_EQ(resolved.str(), std::string("/some/path"));
    return true;
}

TEST(vfs_registry_mount_mem) {
    auto& reg = VfsRegistry::instance();
    auto memfs = std::make_shared<MemoryFileSystem>();
    ASSERT_TRUE(reg.mount("mem", memfs).ok() || reg.is_mounted("mem"));

    VfsPath p("mem:///cache/data.bin");
    auto [fs, resolved] = reg.resolve(p);
    ASSERT_TRUE(fs != nullptr);
    ASSERT_TRUE(fs == memfs.get());
    ASSERT_EQ(resolved.str(), std::string("/cache/data.bin"));

    return true;
}

TEST(vfs_registry_unknown_scheme) {
    auto& reg = VfsRegistry::instance();
    VfsPath p("ftp://server/file");
    auto [fs, resolved] = reg.resolve(p);
    ASSERT_TRUE(fs == nullptr);
    return true;
}

TEST(vfs_registry_roundtrip_mem) {
    auto& reg = VfsRegistry::instance();
    auto memfs = std::make_shared<MemoryFileSystem>();
    ASSERT_TRUE(reg.mount("test", memfs).ok() || reg.is_mounted("test"));

    VfsPath vp("test:///hello.txt");
    auto [fs, resolved] = reg.resolve(vp);
    ASSERT_TRUE(fs != nullptr);

    std::vector<u8> data = {72, 101, 108, 108, 111}; // "Hello"
    auto ws = fs->write_all(resolved, data);
    ASSERT_TRUE(ws.ok());

    auto rd = fs->read_all(resolved);
    ASSERT_TRUE(rd.ok());
    ASSERT_EQ(rd.value().size(), size_t(5));
    ASSERT_EQ(rd.value()[0], u8(72));

    return true;
}

TEST(vfs_registry_mount_rejects_empty_scheme) {
    auto& reg = VfsRegistry::instance();
    auto memfs = std::make_shared<MemoryFileSystem>();

    auto st = reg.mount("", memfs);
    ASSERT_TRUE(!st.ok());
    ASSERT_EQ(st.code(), StatusCode::InvalidArgument);
    return true;
}

TEST(vfs_registry_mount_rejects_null_filesystem) {
    auto& reg = VfsRegistry::instance();
    auto st = reg.mount("nullfs", nullptr);
    ASSERT_TRUE(!st.ok());
    ASSERT_EQ(st.code(), StatusCode::InvalidArgument);
    return true;
}

TEST(vfs_registry_duplicate_scheme_rejected) {
    auto& reg = VfsRegistry::instance();
    const std::string scheme = "dup_vfs_scheme";

    auto first = reg.mount(scheme, std::make_shared<MemoryFileSystem>());
    ASSERT_TRUE(first.ok());

    auto second = reg.mount(scheme, std::make_shared<MemoryFileSystem>());
    ASSERT_TRUE(!second.ok());
    ASSERT_EQ(second.code(), StatusCode::AlreadyExists);

    ASSERT_TRUE(reg.unmount(scheme).ok());
    return true;
}

TEST(vfs_registry_unmount_removes_scheme) {
    auto& reg = VfsRegistry::instance();
    const std::string scheme = "unmount_vfs_scheme";

    ASSERT_TRUE(reg.mount(scheme, std::make_shared<MemoryFileSystem>()).ok());
    ASSERT_TRUE(reg.is_mounted(scheme));

    auto unmount = reg.unmount(scheme);
    ASSERT_TRUE(unmount.ok());
    ASSERT_TRUE(!reg.is_mounted(scheme));

    VfsPath path("unmount_vfs_scheme:///payload.bin");
    auto [fs, resolved] = reg.resolve(path);
    ASSERT_TRUE(fs == nullptr);
    ASSERT_EQ(resolved.str(), std::string("unmount_vfs_scheme:///payload.bin"));
    return true;
}

TEST(vfs_registry_unmount_unknown_scheme_fails) {
    auto& reg = VfsRegistry::instance();
    auto st = reg.unmount("missing_vfs_scheme");
    ASSERT_TRUE(!st.ok());
    ASSERT_EQ(st.code(), StatusCode::NotFound);
    return true;
}

TEST(vfs_registry_cannot_unmount_default_file) {
    auto& reg = VfsRegistry::instance();
    auto st = reg.unmount("file");
    ASSERT_TRUE(!st.ok());
    ASSERT_EQ(st.code(), StatusCode::FailedPrecondition);
    ASSERT_TRUE(reg.is_mounted("file"));
    return true;
}

TEST(vfs_registry_mount_count_tracks_non_default_mounts) {
    auto& reg = VfsRegistry::instance();
    const auto before = reg.mount_count();
    const std::string scheme = "count_vfs_scheme";

    ASSERT_TRUE(reg.mount(scheme, std::make_shared<MemoryFileSystem>()).ok());
    ASSERT_EQ(reg.mount_count(), before + size_t(1));
    ASSERT_TRUE(reg.is_mounted("COUNT_VFS_SCHEME"));

    ASSERT_TRUE(reg.unmount(scheme).ok());
    ASSERT_EQ(reg.mount_count(), before);
    return true;
}
