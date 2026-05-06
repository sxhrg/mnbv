#include "tls.hpp"
#include <openssl/ssl.h>
#include <openssl/err.h>
#include <openssl/x509.h>
#include <cstring>

namespace hala {
namespace security {
namespace tls {

// TLSContext implementation
class TLSContext::Impl {
public:
    SSL_CTX* ctx;
    TLSMode mode;

    Impl(TLSMode m) : ctx(nullptr), mode(m) {
        SSL_library_init();
        SSL_load_error_strings();
        OpenSSL_add_all_algorithms();

        const SSL_METHOD* method;
        if (mode == TLSMode::CLIENT) {
            method = TLS_client_method();
        } else {
            method = TLS_server_method();
        }

        ctx = SSL_CTX_new(method);
        if (!ctx) {
            throw SecurityException("Failed to create TLS context", SecurityError::CRYPTO_ERROR);
        }

        // Set default options
        SSL_CTX_set_options(ctx, SSL_OP_NO_SSLv2 | SSL_OP_NO_SSLv3 | SSL_OP_NO_TLSv1 | SSL_OP_NO_TLSv1_1);
    }

    ~Impl() {
        if (ctx) {
            SSL_CTX_free(ctx);
        }
    }
};

TLSContext::TLSContext(TLSMode mode) : impl_(std::make_unique<Impl>(mode)) {}
TLSContext::~TLSContext() = default;

void TLSContext::configure(const TLSConfig& config) {
    // Set TLS version
    int min_version = (config.min_version == TLSVersion::TLS_1_2) ? TLS1_2_VERSION : TLS1_3_VERSION;
    int max_version = (config.max_version == TLSVersion::TLS_1_2) ? TLS1_2_VERSION : TLS1_3_VERSION;

    SSL_CTX_set_min_proto_version(impl_->ctx, min_version);
    SSL_CTX_set_max_proto_version(impl_->ctx, max_version);

    // Load certificate
    if (!config.cert_file.empty()) {
        if (SSL_CTX_use_certificate_file(impl_->ctx, config.cert_file.c_str(),
                                         SSL_FILETYPE_PEM) != 1) {
            throw SecurityException("Failed to load certificate", SecurityError::CRYPTO_ERROR);
        }
    }

    // Load private key
    if (!config.key_file.empty()) {
        if (SSL_CTX_use_PrivateKey_file(impl_->ctx, config.key_file.c_str(),
                                        SSL_FILETYPE_PEM) != 1) {
            throw SecurityException("Failed to load private key", SecurityError::CRYPTO_ERROR);
        }

        // Verify key matches certificate
        if (SSL_CTX_check_private_key(impl_->ctx) != 1) {
            throw SecurityException("Private key does not match certificate",
                                  SecurityError::CRYPTO_ERROR);
        }
    }

    // Load CA certificates
    if (!config.ca_file.empty() || !config.ca_path.empty()) {
        const char* ca_file = config.ca_file.empty() ? nullptr : config.ca_file.c_str();
        const char* ca_path = config.ca_path.empty() ? nullptr : config.ca_path.c_str();

        if (SSL_CTX_load_verify_locations(impl_->ctx, ca_file, ca_path) != 1) {
            throw SecurityException("Failed to load CA certificates", SecurityError::CRYPTO_ERROR);
        }
    }

    // Set verification mode
    int verify_mode = config.verify_peer ? SSL_VERIFY_PEER : SSL_VERIFY_NONE;
    if (impl_->mode == TLSMode::SERVER && config.verify_peer) {
        verify_mode |= SSL_VERIFY_FAIL_IF_NO_PEER_CERT;
    }
    SSL_CTX_set_verify(impl_->ctx, verify_mode, nullptr);
    SSL_CTX_set_verify_depth(impl_->ctx, config.verify_depth);

    // Set cipher list
    if (!config.cipher_list.empty()) {
        set_cipher_list(config.cipher_list);
    }

    // Set ALPN protocols
    if (!config.alpn_protocols.empty()) {
        set_alpn_protocols(config.alpn_protocols);
    }

    // Enable session cache
    if (config.enable_session_cache) {
        SSL_CTX_set_session_cache_mode(impl_->ctx, SSL_SESS_CACHE_BOTH);
    }
}

void TLSContext::load_certificate(const uint8_t* cert_data, size_t cert_len) {
    BIO* bio = BIO_new_mem_buf(cert_data, static_cast<int>(cert_len));
    if (!bio) {
        throw SecurityException("Failed to create BIO", SecurityError::CRYPTO_ERROR);
    }

    X509* cert = PEM_read_bio_X509(bio, nullptr, nullptr, nullptr);
    BIO_free(bio);

    if (!cert) {
        throw SecurityException("Failed to parse certificate", SecurityError::CRYPTO_ERROR);
    }

    if (SSL_CTX_use_certificate(impl_->ctx, cert) != 1) {
        X509_free(cert);
        throw SecurityException("Failed to use certificate", SecurityError::CRYPTO_ERROR);
    }

    X509_free(cert);
}

void TLSContext::load_private_key(const uint8_t* key_data, size_t key_len,
                                  const char* password) {
    BIO* bio = BIO_new_mem_buf(key_data, static_cast<int>(key_len));
    if (!bio) {
        throw SecurityException("Failed to create BIO", SecurityError::CRYPTO_ERROR);
    }

    EVP_PKEY* pkey = PEM_read_bio_PrivateKey(bio, nullptr, nullptr,
                                             const_cast<char*>(password));
    BIO_free(bio);

    if (!pkey) {
        throw SecurityException("Failed to parse private key", SecurityError::CRYPTO_ERROR);
    }

    if (SSL_CTX_use_PrivateKey(impl_->ctx, pkey) != 1) {
        EVP_PKEY_free(pkey);
        throw SecurityException("Failed to use private key", SecurityError::CRYPTO_ERROR);
    }

    EVP_PKEY_free(pkey);
}

void TLSContext::load_ca_certificates(const uint8_t* ca_data, size_t ca_len) {
    BIO* bio = BIO_new_mem_buf(ca_data, static_cast<int>(ca_len));
    if (!bio) {
        throw SecurityException("Failed to create BIO", SecurityError::CRYPTO_ERROR);
    }

    X509_STORE* store = SSL_CTX_get_cert_store(impl_->ctx);
    X509* cert;

    while ((cert = PEM_read_bio_X509(bio, nullptr, nullptr, nullptr)) != nullptr) {
        X509_STORE_add_cert(store, cert);
        X509_free(cert);
    }

    BIO_free(bio);
}

void TLSContext::set_cipher_list(const std::string& ciphers) {
    if (SSL_CTX_set_cipher_list(impl_->ctx, ciphers.c_str()) != 1) {
        throw SecurityException("Failed to set cipher list", SecurityError::CRYPTO_ERROR);
    }
}

void TLSContext::set_alpn_protocols(const std::vector<std::string>& protocols) {
    // Build ALPN protocol list
    std::vector<uint8_t> alpn_list;
    for (const auto& proto : protocols) {
        alpn_list.push_back(static_cast<uint8_t>(proto.size()));
        alpn_list.insert(alpn_list.end(), proto.begin(), proto.end());
    }

    if (SSL_CTX_set_alpn_protos(impl_->ctx, alpn_list.data(),
                                static_cast<unsigned int>(alpn_list.size())) != 0) {
        throw SecurityException("Failed to set ALPN protocols", SecurityError::CRYPTO_ERROR);
    }
}

// TLSConnection implementation
class TLSConnection::Impl {
public:
    SSL* ssl;
    TLSContext& ctx;

    Impl(TLSContext& c) : ssl(nullptr), ctx(c) {
        ssl = SSL_new(ctx.impl_->ctx);
        if (!ssl) {
            throw SecurityException("Failed to create TLS connection", SecurityError::CRYPTO_ERROR);
        }
    }

    ~Impl() {
        if (ssl) {
            SSL_free(ssl);
        }
    }
};

TLSConnection::TLSConnection(TLSContext& ctx) : impl_(std::make_unique<Impl>(ctx)) {}
TLSConnection::~TLSConnection() = default;

void TLSConnection::set_fd(int fd) {
    if (SSL_set_fd(impl_->ssl, fd) != 1) {
        throw SecurityException("Failed to set file descriptor", SecurityError::CRYPTO_ERROR);
    }
}

void TLSConnection::set_hostname(const std::string& hostname) {
    if (SSL_set_tlsext_host_name(impl_->ssl, hostname.c_str()) != 1) {
        throw SecurityException("Failed to set hostname", SecurityError::CRYPTO_ERROR);
    }
}

void TLSConnection::handshake() {
    int ret;
    if (impl_->ctx.impl_->mode == TLSMode::CLIENT) {
        ret = SSL_connect(impl_->ssl);
    } else {
        ret = SSL_accept(impl_->ssl);
    }

    if (ret != 1) {
        int err = SSL_get_error(impl_->ssl, ret);
        throw SecurityException("TLS handshake failed", SecurityError::CRYPTO_ERROR);
    }
}

size_t TLSConnection::read(uint8_t* buffer, size_t len) {
    if (!buffer || len == 0) {
        return 0;
    }

    int ret = SSL_read(impl_->ssl, buffer, static_cast<int>(len));
    if (ret <= 0) {
        int err = SSL_get_error(impl_->ssl, ret);
        if (err == SSL_ERROR_ZERO_RETURN) {
            return 0; // Connection closed
        }
        throw SecurityException("TLS read failed", SecurityError::CRYPTO_ERROR);
    }

    return static_cast<size_t>(ret);
}

size_t TLSConnection::write(const uint8_t* data, size_t len) {
    if (!data || len == 0) {
        return 0;
    }

    int ret = SSL_write(impl_->ssl, data, static_cast<int>(len));
    if (ret <= 0) {
        throw SecurityException("TLS write failed", SecurityError::CRYPTO_ERROR);
    }

    return static_cast<size_t>(ret);
}

void TLSConnection::shutdown() {
    SSL_shutdown(impl_->ssl);
}

std::vector<uint8_t> TLSConnection::get_peer_certificate() const {
    X509* cert = SSL_get_peer_certificate(impl_->ssl);
    if (!cert) {
        return std::vector<uint8_t>();
    }

    BIO* bio = BIO_new(BIO_s_mem());
    if (!bio) {
        X509_free(cert);
        throw SecurityException("Failed to create BIO", SecurityError::CRYPTO_ERROR);
    }

    if (PEM_write_bio_X509(bio, cert) != 1) {
        BIO_free(bio);
        X509_free(cert);
        throw SecurityException("Failed to export certificate", SecurityError::CRYPTO_ERROR);
    }

    BUF_MEM* mem;
    BIO_get_mem_ptr(bio, &mem);
    std::vector<uint8_t> result(mem->data, mem->data + mem->length);

    BIO_free(bio);
    X509_free(cert);

    return result;
}

bool TLSConnection::verify_peer_certificate() const {
    long result = SSL_get_verify_result(impl_->ssl);
    return result == X509_V_OK;
}

std::string TLSConnection::get_negotiated_protocol() const {
    const unsigned char* data;
    unsigned int len;

    SSL_get0_alpn_selected(impl_->ssl, &data, &len);
    if (data && len > 0) {
        return std::string(reinterpret_cast<const char*>(data), len);
    }

    return std::string();
}

std::string TLSConnection::get_cipher_name() const {
    const char* cipher = SSL_get_cipher_name(impl_->ssl);
    return cipher ? std::string(cipher) : std::string();
}

std::string TLSConnection::get_version() const {
    const char* version = SSL_get_version(impl_->ssl);
    return version ? std::string(version) : std::string();
}

} // namespace tls
} // namespace security
} // namespace hala
