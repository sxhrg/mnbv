# HaLa Security Module

安全和加密模块，提供全面的安全功能。

## 功能特性

### 加密算法

#### 对称加密
- AES-128/192/256-GCM (认证加密)
- AES-128/192/256-CBC
- ChaCha20-Poly1305

#### 非对称加密
- RSA-2048/3072/4096
- ECC (P-256, P-384, P-521)
- Ed25519

#### 哈希函数
- SHA-256/384/512
- SHA3-256/384/512
- BLAKE3 (占位符)

#### 消息认证码
- HMAC-SHA256/384/512

#### 密钥派生
- PBKDF2-SHA256/512
- HKDF-SHA256/512
- Argon2 (占位符，需要外部库)

### 安全通信

#### TLS/SSL
- TLS 1.2/1.3 支持
- 客户端和服务器模式
- 证书验证
- ALPN 协议协商
- 会话缓存

### 访问控制

#### 用户认证
- 密码哈希 (PBKDF2)
- 令牌生成和验证
- 用户管理
- 角色和权限

#### 访问控制列表 (ACL)
- 细粒度权限控制
- 资源级别访问控制

### 数据保护

#### 敏感数据加密
- 静态数据加密
- 自动密钥管理

#### 安全内存
- 安全内存分配
- 自动清零
- 内存锁定
- 内存保护

#### 安全文件操作
- 原子写入
- 安全删除
- 权限管理

## 使用示例

### 对称加密

```cpp
#include "security/crypto/symmetric.hpp"

using namespace hala::security::crypto;

// 生成密钥和IV
auto key = SecureRandom::generate_bytes(32);
auto iv = SecureRandom::generate_bytes(12);

// 加密
std::string plaintext = "Hello, World!";
auto ciphertext = SymmetricCipher::encrypt(
    SymmetricAlgorithm::AES_256_GCM,
    reinterpret_cast<const uint8_t*>(plaintext.data()), plaintext.size(),
    key.data(), key.size(),
    iv.data(), iv.size()
);

// 解密
size_t tag_size = SymmetricCipher::get_tag_size(SymmetricAlgorithm::AES_256_GCM);
auto decrypted = SymmetricCipher::decrypt(
    SymmetricAlgorithm::AES_256_GCM,
    ciphertext.data(), ciphertext.size() - tag_size,
    key.data(), key.size(),
    iv.data(), iv.size(),
    ciphertext.data() + ciphertext.size() - tag_size, tag_size
);
```

### 非对称加密

```cpp
#include "security/crypto/asymmetric.hpp"

using namespace hala::security::crypto;

// 生成密钥对
PrivateKey private_key;
private_key.generate(KeyType::RSA_2048);

// 获取公钥
PublicKey public_key = private_key.get_public_key();

// 签名
std::string message = "Important message";
auto signature = private_key.sign(
    reinterpret_cast<const uint8_t*>(message.data()),
    message.size()
);

// 验证
bool valid = public_key.verify(
    reinterpret_cast<const uint8_t*>(message.data()),
    message.size(),
    signature.data(),
    signature.size()
);
```

### 哈希和HMAC

```cpp
#include "security/crypto/hash.hpp"

using namespace hala::security::crypto;

// 计算哈希
std::string data = "Data to hash";
auto hash = Hash::compute(
    HashAlgorithm::SHA256,
    reinterpret_cast<const uint8_t*>(data.data()),
    data.size()
);

// 计算HMAC
auto key = SecureRandom::generate_bytes(32);
auto mac = HMAC::compute(
    HashAlgorithm::SHA256,
    key.data(), key.size(),
    reinterpret_cast<const uint8_t*>(data.data()),
    data.size()
);
```

### TLS连接

```cpp
#include "security/tls/tls.hpp"

using namespace hala::security::tls;

// 创建TLS上下文
TLSContext ctx(TLSMode::CLIENT);

// 配置
TLSConfig config;
config.ca_file = "/path/to/ca.pem";
config.verify_peer = true;
ctx.configure(config);

// 创建连接
TLSConnection conn(ctx);
conn.set_fd(socket_fd);
conn.set_hostname("example.com");

// 握手
conn.handshake();

// 发送数据
std::string request = "GET / HTTP/1.1\r\n\r\n";
conn.write(reinterpret_cast<const uint8_t*>(request.data()), request.size());

// 接收数据
uint8_t buffer[4096];
size_t received = conn.read(buffer, sizeof(buffer));
```

### 用户认证

```cpp
#include "security/auth/auth.hpp"

using namespace hala::security::auth;

// 创建认证器
Authenticator auth;

// 创建用户
auth.create_user("alice", "password123", Role::USER,
                Permission::READ | Permission::WRITE);

// 认证
auto token = auth.authenticate("alice", "password123");

// 验证令牌
if (auth.verify_token(token.token)) {
    auto user_info = auth.get_user_info(token.token);
    // 使用用户信息
}
```

### 访问控制

```cpp
#include "security/auth/auth.hpp"

using namespace hala::security::auth;

// 创建ACL
ACL acl;

// 授予权限
acl.grant("user_id", "/resource/path", Permission::READ | Permission::WRITE);

// 检查权限
if (acl.check("user_id", "/resource/path", Permission::READ)) {
    // 允许访问
}

// 撤销权限
acl.revoke("user_id", "/resource/path", Permission::WRITE);
```

### 数据保护

```cpp
#include "security/protection/protection.hpp"

using namespace hala::security::protection;

// 创建数据保护实例
DataProtection dp;
dp.generate_master_key();

// 加密敏感数据
std::string sensitive = "Credit card: 1234-5678-9012-3456";
auto encrypted = dp.encrypt_string(sensitive);

// 解密
auto decrypted = dp.decrypt_string(encrypted.data(), encrypted.size());
```

### 安全字符串

```cpp
#include "security/protection/protection.hpp"

using namespace hala::security::protection;

// 创建安全字符串（自动清零）
SecureString password("my_password");

// 使用
const char* pwd = password.c_str();

// 销毁时自动清零内存
```

## 依赖

- OpenSSL 1.1.1+ 或 BoringSSL
- C++17 编译器

## 编译

```bash
mkdir build
cd build
cmake ..
make
```

## 安全注意事项

1. 始终使用安全随机数生成器
2. 密钥应安全存储，不要硬编码
3. 使用强密码策略
4. 定期更新加密库
5. 遵循最小权限原则
6. 启用所有安全编译选项
7. 定期进行安全审计

## 性能优化

- 使用硬件加速 (AES-NI)
- 会话缓存和重用
- 批量操作
- 异步I/O

## 许可证

与HaLa项目相同
