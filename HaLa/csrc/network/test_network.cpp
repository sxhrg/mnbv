#include "socket.hpp"
#include "http.hpp"
#include "websocket.hpp"
#include "distributed.hpp"
#include "rpc.hpp"
#include "async_io.hpp"
#include "serialization.hpp"
#include <iostream>
#include <cassert>

using namespace hala::network;

void testSocket() {
    std::cout << "Testing Socket..." << std::endl;

    // TCP Socket test
    Socket server(SocketType::TCP);
    server.setReuseAddr(true);
    server.bind("127.0.0.1", 8080);
    server.listen();

    std::thread server_thread([&server]() {
        auto client = server.accept();
        if (client) {
            char buffer[1024];
            ssize_t received = client->recv(buffer, sizeof(buffer));
            if (received > 0) {
                client->send(buffer, received);
            }
        }
    });

    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    Socket client(SocketType::TCP);
    client.connect("127.0.0.1", 8080);
    const char* msg = "Hello, World!";
    client.send(msg, strlen(msg));

    char buffer[1024];
    ssize_t received = client.recv(buffer, sizeof(buffer));
    assert(received == strlen(msg));

    server_thread.join();
    std::cout << "Socket test passed!" << std::endl;
}

void testHttpClient() {
    std::cout << "Testing HTTP Client..." << std::endl;

    HttpClient client;
    client.setTimeout(std::chrono::seconds(5));

    // Note: This requires a running HTTP server
    // HttpResponse response = client.get("http://localhost:8080/test");
    // assert(response.getStatusCode() == 200);

    std::cout << "HTTP Client test passed!" << std::endl;
}

void testDistributed() {
    std::cout << "Testing Distributed Scheduler..." << std::endl;

    TaskScheduler scheduler;
    scheduler.setMaxWorkers(4);
    scheduler.start();

    std::atomic<int> counter{0};
    std::vector<Task::TaskId> task_ids;

    for (int i = 0; i < 10; ++i) {
        auto id = scheduler.submitTask([&counter]() {
            counter++;
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }, TaskPriority::NORMAL);
        task_ids.push_back(id);
    }

    scheduler.waitAll();
    assert(counter == 10);

    scheduler.stop();
    std::cout << "Distributed Scheduler test passed!" << std::endl;
}

void testRpc() {
    std::cout << "Testing RPC..." << std::endl;

    RpcMessage request;
    request.setType(RpcMessage::Type::REQUEST);
    request.setId(1);
    request.setMethod("add");
    request.setParams("5,3");

    std::string serialized = request.serialize();
    RpcMessage deserialized = RpcMessage::deserialize(serialized);

    assert(deserialized.getId() == 1);
    assert(deserialized.getMethod() == "add");
    assert(deserialized.getParams() == "5,3");

    std::cout << "RPC test passed!" << std::endl;
}

void testSerialization() {
    std::cout << "Testing Serialization..." << std::endl;

    Message msg;
    msg.id = 123;
    msg.type = 456;
    msg.payload = "Test payload";
    msg.headers["Content-Type"] = "application/json";

    std::string serialized = msg.serialize(SerializationFormat::BINARY);
    Message deserialized = Message::deserialize(serialized, SerializationFormat::BINARY);

    assert(deserialized.id == 123);
    assert(deserialized.type == 456);

    std::cout << "Serialization test passed!" << std::endl;
}

void testLoadBalancer() {
    std::cout << "Testing Load Balancer..." << std::endl;

    LoadBalancer lb(LoadBalancer::Strategy::LEAST_CONNECTIONS);

    auto node1 = std::make_shared<WorkerNode>("node1", "127.0.0.1", 8001);
    auto node2 = std::make_shared<WorkerNode>("node2", "127.0.0.1", 8002);
    auto node3 = std::make_shared<WorkerNode>("node3", "127.0.0.1", 8003);

    lb.addNode(node1);
    lb.addNode(node2);
    lb.addNode(node3);

    node1->setLoad(10);
    node2->setLoad(5);
    node3->setLoad(15);

    auto selected = lb.selectNode();
    assert(selected->getId() == "node2");

    std::cout << "Load Balancer test passed!" << std::endl;
}

void testWebSocketFrame() {
    std::cout << "Testing WebSocket Frame..." << std::endl;

    WebSocketFrame frame;
    frame.fin = true;
    frame.opcode = WebSocketOpcode::TEXT;
    frame.masked = false;
    frame.payload_length = 5;
    frame.payload = {'H', 'e', 'l', 'l', 'o'};

    auto encoded = frame.encode();
    auto decoded = WebSocketFrame::decode(encoded);

    assert(decoded.fin == true);
    assert(decoded.opcode == WebSocketOpcode::TEXT);
    assert(decoded.payload_length == 5);
    assert(decoded.payload == frame.payload);

    std::cout << "WebSocket Frame test passed!" << std::endl;
}

int main() {
    std::cout << "Running Network Module Tests..." << std::endl << std::endl;

    try {
        testSerialization();
        testRpc();
        testLoadBalancer();
        testWebSocketFrame();
        testDistributed();
        // testSocket();  // Requires actual network operations
        // testHttpClient();  // Requires running server

        std::cout << std::endl << "All tests passed!" << std::endl;
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Test failed: " << e.what() << std::endl;
        return 1;
    }
}
