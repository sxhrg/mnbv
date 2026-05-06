#include "io_base.hpp"
#include <cstring>
#include <algorithm>

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#endif

namespace hala {
namespace io {

// BufferManager实现
BufferManager::BufferManager(size_t buffer_size)
    : buffer_size_(buffer_size), used_size_(0) {
    buffer_.resize(buffer_size_);
}

BufferManager::~BufferManager() {
    clear();
}

void* BufferManager::allocate(size_t size) {
    if (used_size_ + size > buffer_size_) {
        throw IOError("Buffer overflow");
    }
    void* ptr = buffer_.data() + used_size_;
    used_size_ += size;
    return ptr;
}

void BufferManager::deallocate(void* ptr) {
    // 简单实现，实际可以使用更复杂的内存管理
}

void BufferManager::resize(size_t new_size) {
    buffer_.resize(new_size);
    buffer_size_ = new_size;
    if (used_size_ > new_size) {
        used_size_ = new_size;
    }
}

void BufferManager::clear() {
    used_size_ = 0;
}

// MemoryMappedFile实现
MemoryMappedFile::MemoryMappedFile()
    : data_(nullptr), size_(0), handle_(nullptr), mode_(IOMode::READ) {
}

MemoryMappedFile::~MemoryMappedFile() {
    close();
}

bool MemoryMappedFile::open(const std::string& filename, IOMode mode, size_t size) {
    close();
    mode_ = mode;

#ifdef _WIN32
    DWORD access = 0;
    DWORD protect = 0;
    DWORD map_access = 0;

    if (mode == IOMode::READ) {
        access = GENERIC_READ;
        protect = PAGE_READONLY;
        map_access = FILE_MAP_READ;
    } else {
        access = GENERIC_READ | GENERIC_WRITE;
        protect = PAGE_READWRITE;
        map_access = FILE_MAP_WRITE;
    }

    HANDLE file = CreateFileA(filename.c_str(), access, FILE_SHARE_READ,
                              nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }

    LARGE_INTEGER file_size;
    if (!GetFileSizeEx(file, &file_size)) {
        CloseHandle(file);
        return false;
    }
    size_ = static_cast<size_t>(file_size.QuadPart);

    HANDLE mapping = CreateFileMappingA(file, nullptr, protect, 0, 0, nullptr);
    CloseHandle(file);
    if (mapping == nullptr) {
        return false;
    }

    data_ = MapViewOfFile(mapping, map_access, 0, 0, 0);
    handle_ = mapping;

    return data_ != nullptr;
#else
    int flags = 0;
    int prot = 0;

    if (mode == IOMode::READ) {
        flags = O_RDONLY;
        prot = PROT_READ;
    } else {
        flags = O_RDWR;
        prot = PROT_READ | PROT_WRITE;
    }

    int fd = ::open(filename.c_str(), flags);
    if (fd == -1) {
        return false;
    }

    struct stat sb;
    if (fstat(fd, &sb) == -1) {
        ::close(fd);
        return false;
    }
    size_ = sb.st_size;

    data_ = mmap(nullptr, size_, prot, MAP_SHARED, fd, 0);
    ::close(fd);

    return data_ != MAP_FAILED;
#endif
}

void MemoryMappedFile::close() {
    if (data_ == nullptr) return;

#ifdef _WIN32
    UnmapViewOfFile(data_);
    if (handle_) {
        CloseHandle(static_cast<HANDLE>(handle_));
    }
#else
    munmap(data_, size_);
#endif

    data_ = nullptr;
    size_ = 0;
    handle_ = nullptr;
}

void MemoryMappedFile::sync() {
    if (data_ == nullptr) return;

#ifdef _WIN32
    FlushViewOfFile(data_, size_);
#else
    msync(data_, size_, MS_SYNC);
#endif
}

// ChunkProcessor实现
ChunkProcessor::ChunkProcessor(size_t chunk_size)
    : chunk_size_(chunk_size) {
}

void ChunkProcessor::process_file(const std::string& filename, ChunkCallback callback) {
    MemoryMappedFile mmap;
    if (!mmap.open(filename, IOMode::READ)) {
        throw IOError("Failed to open file: " + filename);
    }

    const uint8_t* data = static_cast<const uint8_t*>(mmap.data());
    size_t total_size = mmap.size();
    size_t chunk_index = 0;

    for (size_t offset = 0; offset < total_size; offset += chunk_size_) {
        size_t chunk_size = std::min(chunk_size_, total_size - offset);
        if (!callback(data + offset, chunk_size, chunk_index++)) {
            break;
        }
    }
}

// DataTypeUtils实现
size_t DataTypeUtils::size_of(DataType type) {
    switch (type) {
        case DataType::INT8:
        case DataType::UINT8:
        case DataType::BOOL:
            return 1;
        case DataType::INT16:
        case DataType::UINT16:
            return 2;
        case DataType::INT32:
        case DataType::UINT32:
        case DataType::FLOAT32:
            return 4;
        case DataType::INT64:
        case DataType::UINT64:
        case DataType::FLOAT64:
        case DataType::COMPLEX64:
            return 8;
        case DataType::COMPLEX128:
            return 16;
        default:
            return 0;
    }
}

std::string DataTypeUtils::to_string(DataType type) {
    switch (type) {
        case DataType::INT8: return "int8";
        case DataType::INT16: return "int16";
        case DataType::INT32: return "int32";
        case DataType::INT64: return "int64";
        case DataType::UINT8: return "uint8";
        case DataType::UINT16: return "uint16";
        case DataType::UINT32: return "uint32";
        case DataType::UINT64: return "uint64";
        case DataType::FLOAT32: return "float32";
        case DataType::FLOAT64: return "float64";
        case DataType::COMPLEX64: return "complex64";
        case DataType::COMPLEX128: return "complex128";
        case DataType::STRING: return "string";
        case DataType::BOOL: return "bool";
        default: return "unknown";
    }
}

DataType DataTypeUtils::from_string(const std::string& str) {
    if (str == "int8") return DataType::INT8;
    if (str == "int16") return DataType::INT16;
    if (str == "int32") return DataType::INT32;
    if (str == "int64") return DataType::INT64;
    if (str == "uint8") return DataType::UINT8;
    if (str == "uint16") return DataType::UINT16;
    if (str == "uint32") return DataType::UINT32;
    if (str == "uint64") return DataType::UINT64;
    if (str == "float32") return DataType::FLOAT32;
    if (str == "float64") return DataType::FLOAT64;
    if (str == "complex64") return DataType::COMPLEX64;
    if (str == "complex128") return DataType::COMPLEX128;
    if (str == "string") return DataType::STRING;
    if (str == "bool") return DataType::BOOL;
    throw IOError("Unknown data type: " + str);
}

bool DataTypeUtils::is_integer(DataType type) {
    return type >= DataType::INT8 && type <= DataType::UINT64;
}

bool DataTypeUtils::is_floating(DataType type) {
    return type == DataType::FLOAT32 || type == DataType::FLOAT64;
}

bool DataTypeUtils::is_complex(DataType type) {
    return type == DataType::COMPLEX64 || type == DataType::COMPLEX128;
}

} // namespace io
} // namespace hala
