#pragma once

#include "model_server.hpp"
#include <string>
#include <memory>
#include <functional>
#include <unordered_map>
#include <thread>
#include <atomic>
#include <sstream>
#include <regex>

namespace hala {
namespace serving {

// HTTP请求
struct HttpRequest {
    std::string method;
    std::string path;
    std::string version;
    std::unordered_map<std::string, std::string> headers;
    std::string body;
    std::unordered_map<std::string, std::string> query_params;
    std::unordered_map<std::string, std::string> path_params;
};

// HTTP响应
struct HttpResponse {
    int status_code = 200;
    std::string status_message = "OK";
    std::unordered_map<std::string, std::string> headers;
    std::string body;

    std::string to_string() const {
        std::ostringstream oss;
        oss << "HTTP/1.1 " << status_code << " " << status_message << "\r\n";

        for (const auto& header : headers) {
            oss << header.first << ": " << header.second << "\r\n";
        }

        oss << "Content-Length: " << body.size() << "\r\n";
        oss << "\r\n";
        oss << body;

        return oss.str();
    }
};

// 路由处理器
using RouteHandler = std::function<HttpResponse(const HttpRequest&)>;

// REST服务器
class RestServer {
public:
    RestServer(int port, ModelManager* model_manager)
        : port_(port), model_manager_(model_manager), running_(false) {}

    ~RestServer() {
        stop();
    }

    void start() {
        running_ = true;
        setup_routes();
        // 实际实现需要使用网络库如libhttpserver或自己实现
        // 这里提供接口框架
    }

    void stop() {
        running_ = false;
    }

    void add_route(const std::string& method, const std::string& path,
                  RouteHandler handler) {
        std::string key = method + ":" + path;
        routes_[key] = handler;
    }

    HttpResponse handle_request(const HttpRequest& request) {
        std::string key = request.method + ":" + request.path;

        auto it = routes_.find(key);
        if (it != routes_.end()) {
            return it->second(request);
        }

        // 尝试匹配路径参数
        for (const auto& route : routes_) {
            if (match_route(route.first, key, request)) {
                return route.second(request);
            }
        }

        HttpResponse response;
        response.status_code = 404;
        response.status_message = "Not Found";
        response.body = "{\"error\": \"Route not found\"}";
        response.headers["Content-Type"] = "application/json";
        return response;
    }

private:
    void setup_routes() {
        // 健康检查
        add_route("GET", "/health", [this](const HttpRequest& req) {
            return handle_health(req);
        });

        // 预测接口
        add_route("POST", "/predict", [this](const HttpRequest& req) {
            return handle_predict(req);
        });

        // 批量预测
        add_route("POST", "/batch_predict", [this](const HttpRequest& req) {
            return handle_batch_predict(req);
        });

        // 模型列表
        add_route("GET", "/models", [this](const HttpRequest& req) {
            return handle_list_models(req);
        });

        // 模型版本
        add_route("GET", "/models/:name/versions", [this](const HttpRequest& req) {
            return handle_list_versions(req);
        });

        // 加载模型
        add_route("POST", "/models/:name/load", [this](const HttpRequest& req) {
            return handle_load_model(req);
        });

        // 卸载模型
        add_route("DELETE", "/models/:name/versions/:version", [this](const HttpRequest& req) {
            return handle_unload_model(req);
        });

        // 激活版本
        add_route("POST", "/models/:name/activate", [this](const HttpRequest& req) {
            return handle_activate_version(req);
        });
    }

    HttpResponse handle_health(const HttpRequest& req) {
        HttpResponse response;
        response.status_code = 200;
        response.body = "{\"status\": \"healthy\"}";
        response.headers["Content-Type"] = "application/json";
        return response;
    }

    HttpResponse handle_predict(const HttpRequest& req) {
        HttpResponse response;
        response.headers["Content-Type"] = "application/json";

        try {
            // 解析请求体（实际需要JSON解析库）
            // 这里简化处理
            std::string model_name = "default";

            auto model = model_manager_->get_active_version(model_name);
            if (!model) {
                response.status_code = 404;
                response.body = "{\"error\": \"Model not found\"}";
                return response;
            }

            Request predict_req;
            predict_req.id = generate_request_id();
            predict_req.model_name = model_name;
            predict_req.timestamp = std::chrono::steady_clock::now();

            auto result = model->predict(predict_req);

            if (result.success) {
                response.status_code = 200;
                response.body = "{\"success\": true, \"latency_ms\": " +
                              std::to_string(result.latency_ms) + "}";
            } else {
                response.status_code = 500;
                response.body = "{\"error\": \"" + result.error_message + "\"}";
            }
        } catch (const std::exception& e) {
            response.status_code = 500;
            response.body = "{\"error\": \"" + std::string(e.what()) + "\"}";
        }

        return response;
    }

    HttpResponse handle_batch_predict(const HttpRequest& req) {
        HttpResponse response;
        response.headers["Content-Type"] = "application/json";
        response.status_code = 200;
        response.body = "{\"success\": true, \"message\": \"Batch prediction completed\"}";
        return response;
    }

    HttpResponse handle_list_models(const HttpRequest& req) {
        HttpResponse response;
        response.headers["Content-Type"] = "application/json";

        auto models = model_manager_->list_models();

        std::ostringstream oss;
        oss << "{\"models\": [";
        for (size_t i = 0; i < models.size(); ++i) {
            if (i > 0) oss << ", ";
            oss << "\"" << models[i] << "\"";
        }
        oss << "]}";

        response.status_code = 200;
        response.body = oss.str();
        return response;
    }

    HttpResponse handle_list_versions(const HttpRequest& req) {
        HttpResponse response;
        response.headers["Content-Type"] = "application/json";

        std::string model_name = req.path_params.at("name");
        auto versions = model_manager_->list_versions(model_name);

        std::ostringstream oss;
        oss << "{\"versions\": [";
        for (size_t i = 0; i < versions.size(); ++i) {
            if (i > 0) oss << ", ";
            oss << "\"" << versions[i] << "\"";
        }
        oss << "]}";

        response.status_code = 200;
        response.body = oss.str();
        return response;
    }

    HttpResponse handle_load_model(const HttpRequest& req) {
        HttpResponse response;
        response.headers["Content-Type"] = "application/json";

        // 解析请求体获取版本和路径
        std::string model_name = req.path_params.at("name");
        std::string version = "1.0.0";  // 从请求体解析
        std::string path = "/models/";  // 从请求体解析
        std::string type = "default";   // 从请求体解析

        bool success = model_manager_->load_model(model_name, version, path, type);

        if (success) {
            response.status_code = 200;
            response.body = "{\"success\": true, \"message\": \"Model loaded\"}";
        } else {
            response.status_code = 500;
            response.body = "{\"error\": \"Failed to load model\"}";
        }

        return response;
    }

    HttpResponse handle_unload_model(const HttpRequest& req) {
        HttpResponse response;
        response.headers["Content-Type"] = "application/json";

        std::string model_name = req.path_params.at("name");
        std::string version = req.path_params.at("version");

        bool success = model_manager_->unload_version(model_name, version);

        if (success) {
            response.status_code = 200;
            response.body = "{\"success\": true, \"message\": \"Model unloaded\"}";
        } else {
            response.status_code = 500;
            response.body = "{\"error\": \"Failed to unload model\"}";
        }

        return response;
    }

    HttpResponse handle_activate_version(const HttpRequest& req) {
        HttpResponse response;
        response.headers["Content-Type"] = "application/json";

        std::string model_name = req.path_params.at("name");
        std::string version = "1.0.0";  // 从请求体解析

        bool success = model_manager_->activate_version(model_name, version);

        if (success) {
            response.status_code = 200;
            response.body = "{\"success\": true, \"message\": \"Version activated\"}";
        } else {
            response.status_code = 500;
            response.body = "{\"error\": \"Failed to activate version\"}";
        }

        return response;
    }

    bool match_route(const std::string& pattern, const std::string& path,
                    const HttpRequest& request) {
        // 简化的路径匹配实现
        // 实际需要更复杂的路径参数提取
        return false;
    }

    std::string generate_request_id() {
        static std::atomic<uint64_t> counter{0};
        return "req_" + std::to_string(counter.fetch_add(1));
    }

    int port_;
    ModelManager* model_manager_;
    std::atomic<bool> running_;
    std::unordered_map<std::string, RouteHandler> routes_;
};

} // namespace serving
} // namespace hala
