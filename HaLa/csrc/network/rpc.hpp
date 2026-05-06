#pragma once

#include <string>
#include <memory>
#include <functional>
#include <map>
#include <vector>
#include <chrono>

namespace hala {
namespace network {

class RpcException : public std::runtime_error {
public:
    explicit RpcException(const std::string& msg) : std::runtime_error(msg) {}
};

class RpcMessage {
public:
    enum class Type {
        REQUEST,
        RESPONSE,
        ERROR
    };

    RpcMessage() : type_(Type::REQUEST), id_(0) {}

    void setType(Type type) { type_ = type; }
    void setId(uint64_t id) { id_ = id; }
    void setMethod(const std::string& method) { method_ = method; }
    void setParams(const std::string& params) { params_ = params; }
    void setResult(const std::string& result) { result_ = result; }
    void setError(const std::string& error) { error_ = error; }

    Type getType() const { return type_; }
    uint64_t getId() const { return id_; }
    const std::string& getMethod() const { return method_; }
    const std::string& getParams() const { return params_; }
    const std::string& getResult() const { return result_; }
    const std::string& getError() const { return error_; }

    std::string serialize() const;
    static RpcMessage deserialize(const std::string& data);

private:
    Type type_;
    uint64_t id_;
    std::string method_;
    std::string params_;
    std::string result_;
    std::string error_;
};

using RpcHandler = std::function<std::string(const std::string&)>;

class RpcServer {
public:
    RpcServer(const std::string& address, uint16_t port);
    ~RpcServer();

    void registerMethod(const std::string& name, RpcHandler handler);
    void unregisterMethod(const std::string& name);

    void start();
    void stop();

    void setThreadPoolSize(size_t size) { thread_pool_size_ = size; }

private:
    void handleClient(int client_fd);
    RpcMessage processRequest(const RpcMessage& request);

    std::string address_;
    uint16_t port_;
    bool running_;
    size_t thread_pool_size_;
    int server_fd_;
    std::map<std::string, RpcHandler> methods_;
};

class RpcClient {
public:
    RpcClient();
    ~RpcClient();

    void connect(const std::string& address, uint16_t port);
    void disconnect();

    std::string call(const std::string& method, const std::string& params);
    void asyncCall(const std::string& method, const std::string& params,
                   std::function<void(const std::string&)> callback);

    void setTimeout(std::chrono::milliseconds timeout) { timeout_ = timeout; }
    bool isConnected() const { return connected_; }

private:
    std::string sendRequest(const RpcMessage& request);

    std::string address_;
    uint16_t port_;
    bool connected_;
    int socket_fd_;
    uint64_t next_request_id_;
    std::chrono::milliseconds timeout_;
};

class ServiceRegistry {
public:
    struct ServiceInfo {
        std::string name;
        std::string address;
        uint16_t port;
        std::map<std::string, std::string> metadata;
        std::chrono::steady_clock::time_point last_heartbeat;
    };

    ServiceRegistry();

    void registerService(const std::string& name, const std::string& address,
                        uint16_t port, const std::map<std::string, std::string>& metadata = {});
    void unregisterService(const std::string& name);
    void updateHeartbeat(const std::string& name);

    std::vector<ServiceInfo> findService(const std::string& name);
    std::vector<ServiceInfo> getAllServices();

    void setHeartbeatTimeout(std::chrono::milliseconds timeout) { heartbeat_timeout_ = timeout; }
    void startHealthCheck();
    void stopHealthCheck();

private:
    void healthCheckThread();
    void removeStaleServices();

    std::map<std::string, std::vector<ServiceInfo>> services_;
    std::chrono::milliseconds heartbeat_timeout_;
    bool health_check_running_;
    std::thread health_check_thread_;
};

class RpcRouter {
public:
    enum class Strategy {
        ROUND_ROBIN,
        RANDOM,
        LEAST_CONNECTIONS,
        HASH
    };

    RpcRouter(std::shared_ptr<ServiceRegistry> registry, Strategy strategy = Strategy::ROUND_ROBIN);

    std::string route(const std::string& service_name, const std::string& method,
                     const std::string& params);

    void setStrategy(Strategy strategy) { strategy_ = strategy; }
    void setRetryCount(int count) { retry_count_ = count; }
    void setRetryDelay(std::chrono::milliseconds delay) { retry_delay_ = delay; }

private:
    ServiceRegistry::ServiceInfo selectService(const std::vector<ServiceRegistry::ServiceInfo>& services);

    std::shared_ptr<ServiceRegistry> registry_;
    Strategy strategy_;
    size_t round_robin_index_;
    int retry_count_;
    std::chrono::milliseconds retry_delay_;
    std::map<std::string, size_t> connection_counts_;
};

} // namespace network
} // namespace hala
