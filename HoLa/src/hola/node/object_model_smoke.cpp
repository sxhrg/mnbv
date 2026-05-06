#include "hola/node/object_model.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

using namespace hola;
using namespace hola::node;

namespace {

[[noreturn]] void fail(const std::string& message) {
    std::cerr << message << std::endl;
    std::exit(1);
}

void require(bool condition, const std::string& message) {
    if (!condition) {
        fail(message);
    }
}

void require_ok(const Result<void>& result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
}

template <typename T>
T require_ok(Result<T> result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
    return std::move(result).value();
}

void require_close(f64 actual, f64 expected, const std::string& message) {
    if (std::abs(actual - expected) > 1e-6) {
        fail(message + ": expected " + std::to_string(expected) +
             ", got " + std::to_string(actual));
    }
}

void assert_clamp_mapping() {
    NestedTimeMap clamp;
    clamp.container_in = Rational(10, 1);
    clamp.source_in = Rational(20, 1);
    clamp.duration = Rational(2, 1);
    clamp.source_duration = Rational(4, 1);
    clamp.speed = 2.0;
    clamp.wrap = TimeWrapContract::Clamp;

    require_close(require_ok(clamp.map_container_to_source(Rational(10, 1)),
                             "clamp start mapping")
                      .to_double(),
                  20.0,
                  "clamp start source mismatch");
    require_close(require_ok(clamp.map_container_to_source(Rational(11, 1)),
                             "clamp midpoint mapping")
                      .to_double(),
                  22.0,
                  "clamp midpoint source mismatch");
    require_close(require_ok(clamp.map_container_to_source(Rational(12, 1)),
                             "clamp end mapping")
                      .to_double(),
                  24.0,
                  "clamp end source mismatch");
    require(!clamp.map_container_to_source(Rational(9, 1)).ok(),
            "clamp should reject container time before range");
    require(!clamp.map_container_to_source(Rational(13, 1)).ok(),
            "clamp should reject container time after range");

    require_close(require_ok(clamp.map_source_to_container(Rational(22, 1)),
                             "clamp source to container")
                      .to_double(),
                  11.0,
                  "clamp source to container mismatch");
    require(!clamp.map_source_to_container(Rational(25, 1)).ok(),
            "clamp should reject source time outside range");

    const auto clamp_source =
        require_ok(clamp.map_container_to_source(Rational(21, 2)), "clamp roundtrip source");
    require_close(require_ok(clamp.map_source_to_container(clamp_source),
                             "clamp roundtrip container")
                      .to_double(),
                  10.5,
                  "clamp container roundtrip mismatch");

    NestedTimeMap reverse;
    reverse.container_in = Rational(5, 1);
    reverse.source_in = Rational(2, 1);
    reverse.duration = Rational(3, 2);
    reverse.source_duration = Rational(3, 1);
    reverse.speed = -2.0;
    reverse.wrap = TimeWrapContract::Clamp;

    require_close(require_ok(reverse.map_container_to_source(Rational(5, 1)),
                             "reverse clamp start mapping")
                      .to_double(),
                  5.0,
                  "reverse clamp start mismatch");
    require_close(require_ok(reverse.map_container_to_source(Rational(11, 2)),
                             "reverse clamp midpoint mapping")
                      .to_double(),
                  4.0,
                  "reverse clamp midpoint mismatch");
    require_close(require_ok(reverse.map_source_to_container(Rational(4, 1)),
                             "reverse clamp source to container")
                      .to_double(),
                  5.5,
                  "reverse clamp source to container mismatch");
    require_close(
        require_ok(reverse.map_source_to_container(
                       require_ok(reverse.map_container_to_source(Rational(6, 1)),
                                  "reverse clamp roundtrip source")),
                   "reverse clamp roundtrip container")
            .to_double(),
        6.0,
        "reverse clamp container roundtrip mismatch");
}

void assert_loop_mapping() {
    NestedTimeMap loop;
    loop.container_in = Rational(0, 1);
    loop.source_in = Rational(100, 1);
    loop.duration = Rational(3, 1);
    loop.source_duration = Rational(1, 1);
    loop.speed = 1.0;
    loop.wrap = TimeWrapContract::Loop;

    require_close(require_ok(loop.map_container_to_source(Rational(0, 1)),
                             "loop start mapping")
                      .to_double(),
                  100.0,
                  "loop start mismatch");
    require_close(require_ok(loop.map_container_to_source(Rational(1, 1)),
                             "loop endpoint mapping")
                      .to_double(),
                  100.0,
                  "loop endpoint should wrap to start");
    require_close(require_ok(loop.map_container_to_source(Rational(5, 4)),
                             "loop overflow mapping")
                      .to_double(),
                  100.25,
                  "loop overflow mismatch");
    require_close(require_ok(loop.map_container_to_source(Rational(-1, 4)),
                             "loop pre-roll mapping")
                      .to_double(),
                  100.75,
                  "loop pre-roll mismatch");

    const auto canonical_loop_container =
        require_ok(loop.map_source_to_container(Rational(405, 4)),
                   "loop canonical source to container");
    require_close(canonical_loop_container.to_double(),
                  0.25,
                  "loop canonical container mismatch");
    require_close(require_ok(loop.map_container_to_source(canonical_loop_container),
                             "loop source roundtrip")
                      .to_double(),
                  100.25,
                  "loop source roundtrip mismatch");
}

void assert_ping_pong_mapping() {
    NestedTimeMap ping_pong;
    ping_pong.container_in = Rational(0, 1);
    ping_pong.source_in = Rational(0, 1);
    ping_pong.duration = Rational(4, 1);
    ping_pong.source_duration = Rational(1, 1);
    ping_pong.speed = 1.0;
    ping_pong.wrap = TimeWrapContract::PingPong;

    require_close(require_ok(ping_pong.map_container_to_source(Rational(0, 1)),
                             "ping-pong start mapping")
                      .to_double(),
                  0.0,
                  "ping-pong start mismatch");
    require_close(require_ok(ping_pong.map_container_to_source(Rational(1, 1)),
                             "ping-pong far endpoint mapping")
                      .to_double(),
                  1.0,
                  "ping-pong far endpoint mismatch");
    require_close(require_ok(ping_pong.map_container_to_source(Rational(3, 2)),
                             "ping-pong reflected mapping")
                      .to_double(),
                  0.5,
                  "ping-pong reflected mismatch");
    require_close(require_ok(ping_pong.map_container_to_source(Rational(2, 1)),
                             "ping-pong full cycle mapping")
                      .to_double(),
                  0.0,
                  "ping-pong full cycle mismatch");
    require_close(require_ok(ping_pong.map_container_to_source(Rational(-1, 4)),
                             "ping-pong pre-roll mapping")
                      .to_double(),
                  0.25,
                  "ping-pong pre-roll mismatch");

    const auto canonical_ping_pong_container =
        require_ok(ping_pong.map_source_to_container(Rational(5, 4)),
                   "ping-pong canonical source to container");
    require_close(canonical_ping_pong_container.to_double(),
                  0.75,
                  "ping-pong canonical container mismatch");
    require_close(require_ok(ping_pong.map_container_to_source(canonical_ping_pong_container),
                             "ping-pong source roundtrip")
                      .to_double(),
                  0.75,
                  "ping-pong source roundtrip mismatch");
    require_close(
        require_ok(ping_pong.map_source_to_container(
                       require_ok(ping_pong.map_container_to_source(Rational(1, 4)),
                                  "ping-pong container roundtrip source")),
                   "ping-pong container roundtrip")
            .to_double(),
        0.25,
        "ping-pong first-leg container roundtrip mismatch");

    NestedTimeMap reverse;
    reverse.container_in = Rational(3, 1);
    reverse.source_in = Rational(10, 1);
    reverse.duration = Rational(4, 1);
    reverse.source_duration = Rational(2, 1);
    reverse.speed = -1.0;
    reverse.wrap = TimeWrapContract::PingPong;

    require_close(require_ok(reverse.map_container_to_source(Rational(3, 1)),
                             "reverse ping-pong start mapping")
                      .to_double(),
                  12.0,
                  "reverse ping-pong start mismatch");
    require_close(require_ok(reverse.map_container_to_source(Rational(4, 1)),
                             "reverse ping-pong midpoint mapping")
                      .to_double(),
                  11.0,
                  "reverse ping-pong midpoint mismatch");
    require_close(require_ok(reverse.map_container_to_source(Rational(5, 1)),
                             "reverse ping-pong low endpoint mapping")
                      .to_double(),
                  10.0,
                  "reverse ping-pong low endpoint mismatch");
    require_close(require_ok(reverse.map_container_to_source(Rational(6, 1)),
                             "reverse ping-pong reflected mapping")
                      .to_double(),
                  11.0,
                  "reverse ping-pong reflected mismatch");
    require_close(require_ok(reverse.map_container_to_source(Rational(7, 1)),
                             "reverse ping-pong full cycle mapping")
                      .to_double(),
                  12.0,
                  "reverse ping-pong full cycle mismatch");

    const auto reverse_container =
        require_ok(reverse.map_source_to_container(Rational(13, 1)),
                   "reverse ping-pong canonical source to container");
    require_close(reverse_container.to_double(),
                  4.0,
                  "reverse ping-pong canonical container mismatch");
    require_close(require_ok(reverse.map_container_to_source(reverse_container),
                             "reverse ping-pong source roundtrip")
                      .to_double(),
                  11.0,
                  "reverse ping-pong source roundtrip mismatch");
    require_close(
        require_ok(reverse.map_source_to_container(
                       require_ok(reverse.map_container_to_source(Rational(7, 2)),
                                  "reverse ping-pong container roundtrip source")),
                   "reverse ping-pong container roundtrip")
            .to_double(),
        3.5,
        "reverse ping-pong first-leg container roundtrip mismatch");
}

} // namespace

int main() {
    assert_clamp_mapping();
    assert_loop_mapping();
    assert_ping_pong_mapping();
    std::cout << "node_object_model_smoke_ok" << std::endl;
    return 0;
}
