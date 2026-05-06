#include "../modeling.h"
#include "../components/mechanical.h"
#include "../components/electrical.h"
#include "../simulation/simulation_engine.h"
#include <iostream>
#include <memory>

using namespace hala::modeling;
using namespace hala::modeling::components;
using namespace hala::modeling::simulation;

void test_mass_spring_damper() {
    std::cout << "Testing Mass-Spring-Damper System..." << std::endl;

    // Create model
    auto model = std::make_shared<Model>("mass_spring_damper");

    // Create components
    auto mass = std::make_shared<Mass>("mass1", 1.0);
    mass->setInitialPosition(1.0);
    mass->setInitialVelocity(0.0);

    auto spring = std::make_shared<Spring>("spring1", 10.0);
    auto damper = std::make_shared<Damper>("damper1", 0.5);

    // Add components to model
    model->addComponent(mass);
    model->addComponent(spring);
    model->addComponent(damper);

    // Create connections
    model->addConnection(Connection("spring1", "force", "mass1", "force"));
    model->addConnection(Connection("damper1", "force", "mass1", "force"));

    // Create simulation engine
    AdvancedSimulationEngine engine(model);
    engine.setTimeRange(0.0, 10.0);
    engine.setTimeStep(0.01);

    // Run simulation
    auto result = engine.run();

    if (result.success) {
        std::cout << "Simulation successful!" << std::endl;
        std::cout << "Number of time steps: " << result.time.size() << std::endl;
    } else {
        std::cout << "Simulation failed: " << result.message << std::endl;
    }
}

void test_rlc_circuit() {
    std::cout << "\nTesting RLC Circuit..." << std::endl;

    // Create model
    auto model = std::make_shared<Model>("rlc_circuit");

    // Create components
    auto resistor = std::make_shared<Resistor>("R1", 100.0);
    auto inductor = std::make_shared<Inductor>("L1", 0.1);
    auto capacitor = std::make_shared<Capacitor>("C1", 1e-6);
    auto voltage_source = std::make_shared<VoltageSource>("V1", 10.0);

    // Add components to model
    model->addComponent(resistor);
    model->addComponent(inductor);
    model->addComponent(capacitor);
    model->addComponent(voltage_source);

    // Create simulation engine
    AdvancedSimulationEngine engine(model);
    engine.setTimeRange(0.0, 0.01);
    engine.setTimeStep(1e-6);

    // Run simulation
    auto result = engine.run();

    if (result.success) {
        std::cout << "Simulation successful!" << std::endl;
    } else {
        std::cout << "Simulation failed: " << result.message << std::endl;
    }
}

void test_model_parser() {
    std::cout << "\nTesting Model Parser..." << std::endl;

    std::string model_source = R"(
        model SimpleSystem
            component Mass m1(mass=1.0);
            component Spring k1(stiffness=10.0);
            equation m1.acceleration = -k1.force / m1.mass;
            connect m1.position, k1.position1;
        end
    )";

    try {
        auto model = ModelLoader::loadFromString(model_source);
        std::cout << "Model parsed successfully!" << std::endl;
    } catch (const std::exception& e) {
        std::cout << "Parser error: " << e.what() << std::endl;
    }
}

void test_event_handling() {
    std::cout << "\nTesting Event Handling..." << std::endl;

    auto model = std::make_shared<Model>("event_test");
    auto mass = std::make_shared<Mass>("mass1", 1.0);
    model->addComponent(mass);

    AdvancedSimulationEngine engine(model);
    engine.setTimeRange(0.0, 5.0);
    engine.setTimeStep(0.01);

    // Add time event
    engine.addTimeEvent(2.5, []() {
        std::cout << "Time event triggered at t=2.5s" << std::endl;
    });

    auto result = engine.run();
    std::cout << "Event handling test completed" << std::endl;
}

void test_real_time_simulation() {
    std::cout << "\nTesting Real-Time Simulation..." << std::endl;

    auto model = std::make_shared<Model>("realtime_test");
    auto mass = std::make_shared<Mass>("mass1", 1.0);
    model->addComponent(mass);

    AdvancedSimulationEngine engine(model);
    engine.setTimeRange(0.0, 2.0);
    engine.setTimeStep(0.1);
    engine.setRealTime(true, 1.0);  // Real-time factor = 1.0

    std::cout << "Starting real-time simulation (should take ~2 seconds)..." << std::endl;
    auto start = std::chrono::steady_clock::now();

    auto result = engine.run();

    auto end = std::chrono::steady_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);

    std::cout << "Simulation completed in " << duration.count() << " ms" << std::endl;
}

int main() {
    std::cout << "HaLa Modeling and Simulation Framework Tests\n" << std::endl;
    std::cout << "============================================\n" << std::endl;

    try {
        test_mass_spring_damper();
        test_rlc_circuit();
        test_model_parser();
        test_event_handling();
        test_real_time_simulation();

        std::cout << "\n============================================" << std::endl;
        std::cout << "All tests completed!" << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "Test error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
