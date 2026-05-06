#include "protection.hpp"
#include "../crypto/symmetric.hpp"
#include <fstream>
#include <cstring>

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/mman.h>
#include <unistd.h>
#include <sys/stat.h>
#endif

namespace hala {
namespace security {
namespace protection {

// DataProtection implementation
class DataProtection::Impl {
public:
    SecureBuffer master_key;

    Impl() : master_key(32) {}
};

DataProtection::DataProtection() : impl_(std::make_unique<Impl>()) {}
DataProtection::~DataProtection() = default;

void DataProtection::set_master_key(const uint8_t* key, size_t key_len) {
    if (!key || key_len != 32) {
        throw SecurityException("Invalid master key", SecurityError::INVALID_PARAMETER);
    }
    std::memcpy(impl_->master_key.data(), key, key_len);
}

void DataProtection::generate_master_key() {
    SecureRandom::generate(impl_->master_key.data(), impl_->master_key.size());
}

std::vector<uint8_t> DataProtection::encrypt(const uint8_t* data, size_t len) {
    if (!data || len == 0) {
        return std::vector<uint8_t>();
    }

    // Generate random IV
    auto iv = SecureRandom::generate_bytes(12);

    // Encrypt with AES-256-GCM
    auto ciphertext = crypto::SymmetricCipher::encrypt(
        crypto::SymmetricAlgorithm::AES_256_GCM,
        data, len,
        impl_->master_key.data(), impl_->master_key.size(),
        iv.data(), iv.size()
    );

    // Prepend IV to ciphertext
    std::vector<uint8_t> result;
    result.reserve(iv.size() + ciphertext.size());
    result.insert(result.end(), iv.begin(), iv.end());
    result.insert(result.end(), ciphertext.begin(), ciphertext.end());

    return result;
}

std::vector<uint8_t> DataProtection::decrypt(const uint8_t* data, size_t len) {
    if (!data || len < 12 + 16) { // IV + tag
        throw SecurityException("Invalid encrypted data", SecurityError::INVALID_PARAMETER);
    }

    // Extract IV
    const uint8_t* iv = data;
    size_t iv_len = 12;

    // Extract ciphertext and tag
    const uint8_t* ciphertext = data + iv_len;
    size_t ciphertext_len = len - iv_len - 16;
    const uint8_t* tag = data + len - 16;

    // Decrypt
    return crypto::SymmetricCipher::decrypt(
        crypto::SymmetricAlgorithm::AES_256_GCM,
        ciphertext, ciphertext_len,
        impl_->master_key.data(), impl_->master_key.size(),
        iv, iv_len,
        tag, 16
    );
}

std::vector<uint8_t> DataProtection::encrypt_string(const std::string& str) {
    return encrypt(reinterpret_cast<const uint8_t*>(str.data()), str.size());
}

std::string DataProtection::decrypt_string(const uint8_t* data, size_t len) {
    auto plaintext = decrypt(data, len);
    return std::string(reinterpret_cast<const char*>(plaintext.data()), plaintext.size());
}

// SecureAllocator implementation
void* SecureAllocator::allocate(size_t size) {
    if (size == 0) {
        return nullptr;
    }

#ifdef _WIN32
    void* ptr = VirtualAlloc(nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (ptr) {
        VirtualLock(ptr, size);
    }
    return ptr;
#else
    void* ptr = mmap(nullptr, size, PROT_READ | PROT_WRITE,
                     MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (ptr != MAP_FAILED) {
        mlock(ptr, size);
        return ptr;
    }
    return nullptr;
#endif
}

void SecureAllocator::deallocate(void* ptr, size_t size) {
    if (!ptr || size == 0) {
        return;
    }

    secure_zero(ptr, size);

#ifdef _WIN32
    VirtualUnlock(ptr, size);
    VirtualFree(ptr, 0, MEM_RELEASE);
#else
    munlock(ptr, size);
    munmap(ptr, size);
#endif
}

bool SecureAllocator::lock_memory(void* ptr, size_t size) {
    if (!ptr || size == 0) {
        return false;
    }

#ifdef _WIN32
    return VirtualLock(ptr, size) != 0;
#else
    return mlock(ptr, size) == 0;
#endif
}

bool SecureAllocator::unlock_memory(void* ptr, size_t size) {
    if (!ptr || size == 0) {
        return false;
    }

#ifdef _WIN32
    return VirtualUnlock(ptr, size) != 0;
#else
    return munlock(ptr, size) == 0;
#endif
}

// SecureString implementation
SecureString::SecureString() : data_(nullptr), size_(0), capacity_(0) {}

SecureString::SecureString(const std::string& str)
    : SecureString(str.c_str(), str.size()) {}

SecureString::SecureString(const char* str)
    : SecureString(str, std::strlen(str)) {}

SecureString::SecureString(const char* str, size_t len)
    : data_(nullptr), size_(0), capacity_(0) {
    if (str && len > 0) {
        resize(len + 1);
        std::memcpy(data_, str, len);
        data_[len] = '\0';
        size_ = len;
    }
}

SecureString::~SecureString() {
    clear();
}

SecureString::SecureString(SecureString&& other) noexcept
    : data_(other.data_), size_(other.size_), capacity_(other.capacity_) {
    other.data_ = nullptr;
    other.size_ = 0;
    other.capacity_ = 0;
}

SecureString& SecureString::operator=(SecureString&& other) noexcept {
    if (this != &other) {
        clear();
        data_ = other.data_;
        size_ = other.size_;
        capacity_ = other.capacity_;
        other.data_ = nullptr;
        other.size_ = 0;
        other.capacity_ = 0;
    }
    return *this;
}

const char* SecureString::c_str() const {
    return data_ ? data_ : "";
}

size_t SecureString::size() const {
    return size_;
}

bool SecureString::empty() const {
    return size_ == 0;
}

void SecureString::clear() {
    if (data_) {
        secure_zero(data_, capacity_);
        SecureAllocator::deallocate(data_, capacity_);
        data_ = nullptr;
        size_ = 0;
        capacity_ = 0;
    }
}

void SecureString::append(const char* str, size_t len) {
    if (!str || len == 0) {
        return;
    }

    size_t new_size = size_ + len;
    if (new_size + 1 > capacity_) {
        resize(new_size + 1);
    }

    std::memcpy(data_ + size_, str, len);
    size_ = new_size;
    data_[size_] = '\0';
}

void SecureString::append(const std::string& str) {
    append(str.c_str(), str.size());
}

void SecureString::resize(size_t new_capacity) {
    char* new_data = static_cast<char*>(SecureAllocator::allocate(new_capacity));
    if (!new_data) {
        throw SecurityException("Failed to allocate memory", SecurityError::RESOURCE_EXHAUSTED);
    }

    if (data_) {
        std::memcpy(new_data, data_, size_);
        SecureAllocator::deallocate(data_, capacity_);
    }

    data_ = new_data;
    capacity_ = new_capacity;
}

// MemoryProtection implementation
bool MemoryProtection::make_readonly(void* ptr, size_t size) {
    if (!ptr || size == 0) {
        return false;
    }

#ifdef _WIN32
    DWORD old_protect;
    return VirtualProtect(ptr, size, PAGE_READONLY, &old_protect) != 0;
#else
    return mprotect(ptr, size, PROT_READ) == 0;
#endif
}

bool MemoryProtection::make_readwrite(void* ptr, size_t size) {
    if (!ptr || size == 0) {
        return false;
    }

#ifdef _WIN32
    DWORD old_protect;
    return VirtualProtect(ptr, size, PAGE_READWRITE, &old_protect) != 0;
#else
    return mprotect(ptr, size, PROT_READ | PROT_WRITE) == 0;
#endif
}

bool MemoryProtection::make_noaccess(void* ptr, size_t size) {
    if (!ptr || size == 0) {
        return false;
    }

#ifdef _WIN32
    DWORD old_protect;
    return VirtualProtect(ptr, size, PAGE_NOACCESS, &old_protect) != 0;
#else
    return mprotect(ptr, size, PROT_NONE) == 0;
#endif
}

bool MemoryProtection::is_readable(const void* ptr, size_t size) {
    if (!ptr || size == 0) {
        return false;
    }

#ifdef _WIN32
    MEMORY_BASIC_INFORMATION mbi;
    if (VirtualQuery(ptr, &mbi, sizeof(mbi)) == 0) {
        return false;
    }
    return (mbi.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_EXECUTE_READ |
                          PAGE_EXECUTE_READWRITE)) != 0;
#else
    // Try to read first byte
    volatile char c;
    __try {
        c = *static_cast<const volatile char*>(ptr);
        return true;
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
#endif
}

size_t MemoryProtection::get_page_size() {
#ifdef _WIN32
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    return si.dwPageSize;
#else
    return static_cast<size_t>(sysconf(_SC_PAGESIZE));
#endif
}

// SecureFile implementation
void SecureFile::write(const std::string& path, const uint8_t* data, size_t len) {
    if (!data || len == 0) {
        throw SecurityException("Invalid data", SecurityError::INVALID_PARAMETER);
    }

    // Write to temporary file first
    std::string temp_path = path + ".tmp";
    std::ofstream file(temp_path, std::ios::binary);
    if (!file) {
        throw SecurityException("Failed to open file", SecurityError::INTERNAL_ERROR);
    }

    file.write(reinterpret_cast<const char*>(data), len);
    if (!file) {
        throw SecurityException("Failed to write file", SecurityError::INTERNAL_ERROR);
    }

    file.close();

    // Atomic rename
#ifdef _WIN32
    if (!MoveFileExA(temp_path.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        throw SecurityException("Failed to rename file", SecurityError::INTERNAL_ERROR);
    }
#else
    if (rename(temp_path.c_str(), path.c_str()) != 0) {
        throw SecurityException("Failed to rename file", SecurityError::INTERNAL_ERROR);
    }
#endif
}

std::vector<uint8_t> SecureFile::read(const std::string& path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) {
        throw SecurityException("Failed to open file", SecurityError::INTERNAL_ERROR);
    }

    auto size = file.tellg();
    file.seekg(0, std::ios::beg);

    std::vector<uint8_t> data(size);
    if (!file.read(reinterpret_cast<char*>(data.data()), size)) {
        throw SecurityException("Failed to read file", SecurityError::INTERNAL_ERROR);
    }

    return data;
}

void SecureFile::secure_delete(const std::string& path) {
    // Get file size
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) {
        return; // File doesn't exist
    }

    auto size = file.tellg();
    file.close();

    // Overwrite with random data
    std::ofstream out(path, std::ios::binary);
    if (out) {
        std::vector<uint8_t> random_data(4096);
        for (std::streamsize written = 0; written < size;) {
            std::streamsize to_write = std::min(static_cast<std::streamsize>(random_data.size()),
                                               size - written);
            SecureRandom::generate(random_data.data(), to_write);
            out.write(reinterpret_cast<const char*>(random_data.data()), to_write);
            written += to_write;
        }
        out.close();
    }

    // Delete file
#ifdef _WIN32
    DeleteFileA(path.c_str());
#else
    unlink(path.c_str());
#endif
}

void SecureFile::set_permissions(const std::string& path, uint32_t mode) {
#ifdef _WIN32
    // Windows doesn't have Unix-style permissions
    // Set read-only attribute if needed
    if ((mode & 0200) == 0) {
        SetFileAttributesA(path.c_str(), FILE_ATTRIBUTE_READONLY);
    }
#else
    chmod(path.c_str(), mode);
#endif
}

} // namespace protection
} // namespace security
} // namespace hala
