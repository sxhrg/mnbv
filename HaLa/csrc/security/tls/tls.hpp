#pragma once

#include "../security_common.hpp"
#include <string>
#include <memory>

namespace hala {
namespace security {
namespace tls {

// TLS protocol versions
enum class TLSVersion {
    TLS_1_2,
    TLS_1_3
};

// TLS mode
enum class TLSMode {
    CLIENT,
    SERVER
};

// TLS context configuration
struct TLSConfig {
    TLSVersion min_version = TLSVersion::TLS_1_2;
    TLSVersion max_version = TLSVersion::TLS_1_3;

    // Certificate and key paths
    std::string cert_file;
    std::string key_file;
    std::string ca_file;
    std::string ca_path;

    // Cipher suites
    std::string cipher_list;

    // Verification
    bool verify_peer = true;
    int verify_depth = 10;

    // Session resumption
    bool enable_session_cache = true;

    // ALPN protocols
    std::vector<std::string> alpn_protocols;
};

// TLS context
class TLSContext {
public:
    explicit TLSContext(TLSMode mode);
    ~TLSContext();

    // Non-copyable
    TLSContext(const TLSContext&) = delete;
    TLSContext& operator=(const TLSContext&) = delete;

    // Configure context
    void configure(const TLSConfig& config);

    // Load certificate from memory
    void load_certificate(const uint8_t* cert_data, size_t cert_len);

    // Load private key from memory
    void load_private_key(const uint8_t* key_data, size_t key_len,
                         const char* password = nullptr);

    // Load CA certificates from memory
    void load_ca_certificates(const uint8_t* ca_data, size_t ca_len);

    // Set cipher list
    void set_cipher_list(const std::string& ciphers);

    // Set ALPN protocols
    void set_alpn_protocols(const std::vector<std::string>& protocols);

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
    friend class TLSConnection;
};

// TLS connection
class TLSConnection {
public:
    explicit TLSConnection(TLSContext& ctx);
    ~TLSConnection();

    // Non-copyable
    TLSConnection(const TLSConnection&) = delete;
    TLSConnection& operator=(const TLSConnection&) = delete;

    // Set file descriptor
    void set_fd(int fd);

    // Set hostname for SNI
    void set_hostname(const std::string& hostname);

    // Perform handshake
    void handshake();

    // Read data
    size_t read(uint8_t* buffer, size_t len);

    // Write data
    size_t write(const uint8_t* data, size_t len);

    // Shutdown connection
    void shutdown();

    // Get peer certificate
    std::vector<uint8_t> get_peer_certificate() const;

    // Verify peer certificate
    bool verify_peer_certificate() const;

    // Get negotiated protocol (ALPN)
    std::string get_negotiated_protocol() const;

    // Get cipher name
    std::string get_cipher_name() const;

    // Get TLS version
    std::string get_version() const;

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace tls
} // namespace security
} // namespace hala
