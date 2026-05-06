#include "rpc.hpp"
#include "socket.hpp"
#include <sstream>
#include <random>
#include <thread>

namespace hala {
namespace network {

std::string RpcMessage::serialize() const {
    std::ostringstream oss;
    oss << static_cast<int>(type_) << "|" << id_ << "|" << method_ << "|"
        << params_ << "|" << result_ << "|" << error_;
    return oss.str();
}

RpcMessage RpcMessage::deserialize(const std::string& data) {
    RpcMessage msg;
    std::istringstream iss(data);
    std::string token;

    int type;
    std::getline(iss, token, '|');
    type = std::stoi(token);
    msg.type_ = static_cast<Type>(type);

    std::getline(iss, token, '|');
    msg.id_ = std::stoull(token);

    std::getline(iss, msg.method_, '|');
    std::getline(iss, msg.params_, '|');
    std::getline(iss, msg.result_, '|');
    std::getline(iss, msg.error_);

    return msg;
}

RpcServer::RpcServer(const std::string& address, uint16_t port)
    : address_(address), port_(port), running_(false),
      thread_pool_size_(4), server_fd_(-1) {
}

RpcServer::~RpcServer() {
    stop();
}

void RpcServer::registerMethod(const std::string& name, RpcHandler handler) {
    methods_[name] = handler;
}

void RpcServer::unregisterMethod(const std::string& name) {
    methods_.erase(name);
}

void RpcServer::start() {
    Socket server_socket(SocketType::TCP);
    server_socket.setReuseAddr(true);
    server_socket.bind(address_, port_);
    server_socket.listen();
    server_fd_ = server_socket.getHandle();

    running_ = true;

    std::vector<std::thread> threads;
    for (size_t i = 0; i < thread_pool_size_; ++i) {
        threads.emplace_back([this, &server_socket]() {
            while (running_) {
                auto client = server_socket.accept();
                if (client) {
                    handleClient(client->getHandle());
                }
            }
        });
    }

    for (auto& thread : threads) {
        if (thread.joinable()) {
            thread.join();
        }
    }
}

void RpcServer::stop() {
    running_ = false;
}

void RpcServer::handleClient(int client_fd) {
    try {
        Socket client_socket(SocketType::TCP);
        std::vector<char> buffer(8192);
        ssize_t received = client_socket.recv(buffer.data(), buffer.size());

        if (received > 0) {
            std::string request_data(buffer.data(), received);
            RpcMessage request = RpcMessage::deserialize(request_data);
            RpcMessage response = processRequest(request);

            std::string response_data = response.serialize();
            client_socket.send(response_data.data(), response_data.size());
        }
    } catch (const std::exception&) {
        // Log error
    }
}

RpcMessage RpcServer::processRequest(const RpcMessage& request) {
    RpcMessage response;
    response.setType(RpcMessage::Type::RESPONSE);
    response.setId(request.getId());

    auto it = methods_.find(request.getMethod());
    if (it != methods_.end()) {
        try {
            std::string result = it->second(request.getParams());
            response.setResult(result);
        } catch (const std::exception& e) {
            response.setType(RpcMessage::Type::ERROR);
            response.setError(e.what());
        }
    } else {
        response.setType(RpcMessage::Type::ERROR);
        response.setError("Method not found: " + request.getMethod());
    }

    return response;
}

RpcClient::RpcClient()
    : connected_(false), socket_fd_(-1), next_request_id_(1),
      timeout_(std::chrono::seconds(30)) {
}

RpcClient::~RpcClient() {
    disconnect();
}

void RpcClient::connect(const std::string& address, uint16_t port) {
    address_ = address;
    port_ = port;
    connected_ = true;
}

void RpcClient::disconnect() {
    connected_ = false;
}

std::string RpcClient::call(const std::string& method, const std::string& params) {
    if (!connected_) {
        throw RpcException("Not connected to server");
    }

    RpcMessage request;
    request.setType(RpcMessage::Type::REQUEST);
    request.setId(next_request_id_++);
    request.setMethod(method);
    request.setParams(params);

    return sendRequest(request);
}

void RpcClient::asyncCall(const std::string& method, const std::string& params,
                         std::function<void(const std::string&)> callback) {
    std::thread([this, method, params, callback]() {
        try {
            std::string result = call(method, params);
            callback(result);
        } catch (const std::exception&) {
            callback("");
        }
    }).detach();
}

std::string RpcClient::sendRequest(const RpcMessage& request) {
    Socket socket(SocketType::TCP);
    socket.connect(address_, port_);
    socket.setSendTimeout(timeout_);
    socket.setRecvTimeout(timeout_);

    std::string request_data = request.serialize();
    socket.send(request_data.data(), request_data.size());

    std::vector<char> buffer(8192);
    ssize_t received = socket.recv(buffer.data(), buffer.size());

    if (received <= 0) {
        throw RpcException("Failed to receive response");
    }

    std::string response_data(buffer.data(), received);
    RpcMessage response = RpcMessage::deserialize(response_data);

    if (response.getType() == RpcMessage::Type::ERROR) {
        throw RpcException(response.getError());
    }

    return response.getResult();
}

ServiceRegistry::ServiceRegistry()
    : heartbeat_timeout_(std::chrono::seconds(30)), health_check_running_(false) {
}

void ServiceRegistry::registerService(const std::string& name, const std::string& address,
                                     uint16_t port, const std::map<std::string, std::string>& metadata) {
    ServiceInfo info;
    info.name = name;
    info.address = address;
    info.port = port;
    info.metadata = metadata;
    info.last_heartbeat = std::chrono::steady_clock::now();

    services_[name].push_back(info);
}

void ServiceRegistry::unregisterService(const std::string& name) {
    services_.erase(name);
}

void ServiceRegistry::updateHeartbeat(const std::string& name) {
    auto it = services_.find(name);
    if (it != services_.end()) {
        for (auto& service : it->second) {
            service.last_heartbeat = std::chrono::steady_clock::now();
        }
    }
}

std::vector<ServiceRegistry::ServiceInfo> ServiceRegistry::findService(const std::string& name) {
    auto it = services_.find(name);
    return (it != services_.end()) ? it->second : std::vector<ServiceInfo>();
}

std::vector<ServiceRegistry::ServiceInfo> ServiceRegistry::getAllServices() {
    std::vector<ServiceInfo> all_services;
    for (const auto& [name, services] : services_) {
        all_services.insert(all_services.end(), services.begin(), services.end());
    }
    return all_services;
}

void ServiceRegistry::startHealthCheck() {
    health_check_running_ = true;
    health_check_thread_ = std::thread(&ServiceRegistry::healthCheckThread, this);
}

void ServiceRegistry::stopHealthCheck() {
    health_check_running_ = false;
    if (health_check_thread_.joinable()) {
        health_check_thread_.join();
    }
}

void ServiceRegistry::healthCheckThread() {
    while (health_check_running_) {
        removeStaleServices();
        std::this_thread::sleep_for(std::chrono::seconds(5));
    }
}

void ServiceRegistry::removeStaleServices() {
    auto now = std::chrono::steady_clock::now();
    for (auto& [name, services] : services_) {
        services.erase(
            std::remove_if(services.begin(), services.end(),
                [this, now](const ServiceInfo& info) {
                    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                        now - info.last_heartbeat);
                    return elapsed > heartbeat_timeout_;
                }),
            services.end()
        );
    }
}

RpcRouter::RpcRouter(std::shared_ptr<ServiceRegistry> registry, Strategy strategy)
    : registry_(registry), strategy_(strategy), round_robin_index_(0),
      retry_count_(3), retry_delay_(std::chrono::milliseconds(100)) {
}

std::string RpcRouter::route(const std::string& service_name, const std::string& method,
                            const std::string& params) {
    auto services = registry_->findService(service_name);
    if (services.empty()) {
        throw RpcException("Service not found: " + service_name);
    }

    for (int attempt = 0; attempt <= retry_count_; ++attempt) {
        try {
            auto service = selectService(services);
            RpcClient client;
            client.connect(service.address, service.port);
            return client.call(method, params);
        } catch (const std::exception&) {
            if (attempt < retry_count_) {
                std::this_thread::sleep_for(retry_delay_);
            }
        }
    }

    throw RpcException("Failed to route request after " + std::to_string(retry_count_) + " retries");
}

ServiceRegistry::ServiceInfo RpcRouter::selectService(
    const std::vector<ServiceRegistry::ServiceInfo>& services) {

    if (services.empty()) {
        throw RpcException("No services available");
    }

    switch (strategy_) {
        case Strategy::ROUND_ROBIN: {
            auto& service = services[round_robin_index_ % services.size()];
            round_robin_index_++;
            return service;
        }

        case Strategy::RANDOM: {
            static std::random_device rd;
            static std::mt19937 gen(rd());
            std::uniform_int_distribution<> dis(0, services.size() - 1);
            return services[dis(gen)];
        }

        case Strategy::LEAST_CONNECTIONS: {
            return *std::min_element(services.begin(), services.end(),
                [this](const auto& a, const auto& b) {
                    std::string key_a = a.address + ":" + std::to_string(a.port);
                    std::string key_b = b.address + ":" + std::to_string(b.port);
                    return connection_counts_[key_a] < connection_counts_[key_b];
                });
        }

        case Strategy::HASH:
        default:
            return services[0];
    }
}

} // namespace network
} // namespace hala
