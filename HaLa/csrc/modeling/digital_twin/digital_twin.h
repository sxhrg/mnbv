#ifndef HALA_DIGITAL_TWIN_H
#define HALA_DIGITAL_TWIN_H

#include "../modeling.h"
#include "../../optim/optimizer.h"
#include <vector>
#include <map>
#include <memory>

namespace hala {
namespace modeling {
namespace digital_twin {

// Parameter identification
class ParameterIdentifier {
public:
    struct IdentificationResult {
        bool success;
        std::map<std::string, double> parameters;
        double error;
        int iterations;
        std::string message;
    };

    struct MeasurementData {
        std::vector<double> time;
        std::map<std::string, std::vector<double>> measurements;
    };

    ParameterIdentifier(std::shared_ptr<Model> model);

    void setMeasurementData(const MeasurementData& data);
    void setParametersToIdentify(const std::vector<std::string>& params);
    void setInitialGuess(const std::map<std::string, double>& guess);
    void setBounds(const std::map<std::string, std::pair<double, double>>& bounds);

    IdentificationResult identify();

private:
    std::shared_ptr<Model> model_;
    MeasurementData measurement_data_;
    std::vector<std::string> parameters_to_identify_;
    std::map<std::string, double> initial_guess_;
    std::map<std::string, std::pair<double, double>> bounds_;

    double computeError(const std::map<std::string, double>& params);
    SimulationResult runSimulation(const std::map<std::string, double>& params);
};

// State estimator (Kalman filter)
class StateEstimator {
public:
    struct EstimationResult {
        std::vector<double> estimated_state;
        std::vector<std::vector<double>> covariance;
        double confidence;
    };

    StateEstimator(std::shared_ptr<Model> model);

    void setProcessNoise(const std::vector<std::vector<double>>& Q);
    void setMeasurementNoise(const std::vector<std::vector<double>>& R);
    void setInitialState(const std::vector<double>& x0);
    void setInitialCovariance(const std::vector<std::vector<double>>& P0);

    EstimationResult predict(double dt);
    EstimationResult update(const std::vector<double>& measurement);

    std::vector<double> getCurrentState() const { return state_; }

private:
    std::shared_ptr<Model> model_;
    std::vector<double> state_;
    std::vector<std::vector<double>> covariance_;
    std::vector<std::vector<double>> process_noise_;
    std::vector<std::vector<double>> measurement_noise_;

    std::vector<std::vector<double>> computeJacobian();
};

// Predictive maintenance
class PredictiveMaintenance {
public:
    struct HealthIndicator {
        std::string name;
        double value;
        double threshold;
        bool critical;
    };

    struct MaintenanceRecommendation {
        std::string component;
        std::string action;
        double urgency;  // 0-1
        double estimated_time_to_failure;
        std::string reason;
    };

    PredictiveMaintenance(std::shared_ptr<Model> model);

    void addHealthIndicator(const std::string& name, double threshold);
    void updateMeasurements(const std::map<std::string, double>& measurements);

    std::vector<HealthIndicator> computeHealthIndicators();
    std::vector<MaintenanceRecommendation> generateRecommendations();
    double estimateRemainingUsefulLife(const std::string& component);

private:
    std::shared_ptr<Model> model_;
    std::map<std::string, double> health_thresholds_;
    std::map<std::string, std::vector<double>> measurement_history_;

    double computeTrend(const std::vector<double>& data);
    bool detectAnomaly(const std::vector<double>& data);
};

// Model-based controller
class ModelBasedController {
public:
    struct ControlResult {
        std::vector<double> control_inputs;
        double cost;
        bool feasible;
    };

    ModelBasedController(std::shared_ptr<Model> model);

    void setObjective(std::function<double(const std::vector<double>&)> objective);
    void setConstraints(std::function<bool(const std::vector<double>&)> constraints);
    void setHorizon(int horizon);
    void setTimeStep(double dt);

    ControlResult computeControl(const std::vector<double>& current_state,
                                 const std::vector<double>& reference);

private:
    std::shared_ptr<Model> model_;
    std::function<double(const std::vector<double>&)> objective_;
    std::function<bool(const std::vector<double>&)> constraints_;
    int horizon_;
    double time_step_;

    std::vector<double> predictTrajectory(const std::vector<double>& state,
                                         const std::vector<double>& control);
};

// Digital twin synchronizer
class DigitalTwinSynchronizer {
public:
    struct SyncStatus {
        bool synchronized;
        double sync_error;
        double last_sync_time;
        std::map<std::string, double> state_differences;
    };

    DigitalTwinSynchronizer(std::shared_ptr<Model> model);

    void setRealSystemState(const std::map<std::string, double>& state);
    void setUpdateRate(double rate);
    void enableAutoSync(bool enable);

    SyncStatus synchronize();
    void updateModel(const std::map<std::string, double>& measurements);

    SyncStatus getStatus() const { return status_; }

private:
    std::shared_ptr<Model> model_;
    std::shared_ptr<StateEstimator> state_estimator_;
    std::map<std::string, double> real_system_state_;
    double update_rate_;
    bool auto_sync_;
    SyncStatus status_;

    void computeStateDifferences();
    void correctModelState();
};

// Digital twin manager
class DigitalTwinManager {
private:
    std::shared_ptr<Model> model_;
    std::shared_ptr<ParameterIdentifier> param_identifier_;
    std::shared_ptr<StateEstimator> state_estimator_;
    std::shared_ptr<PredictiveMaintenance> predictive_maintenance_;
    std::shared_ptr<ModelBasedController> controller_;
    std::shared_ptr<DigitalTwinSynchronizer> synchronizer_;

    bool initialized_;

public:
    DigitalTwinManager(std::shared_ptr<Model> model);

    // Initialization
    void initialize();
    void calibrate(const ParameterIdentifier::MeasurementData& data);

    // Real-time operation
    void updateMeasurements(const std::map<std::string, double>& measurements);
    void synchronize();

    // State estimation
    StateEstimator::EstimationResult estimateState();

    // Predictive maintenance
    std::vector<PredictiveMaintenance::HealthIndicator> getHealthStatus();
    std::vector<PredictiveMaintenance::MaintenanceRecommendation> getMaintenanceRecommendations();

    // Control
    ModelBasedController::ControlResult computeOptimalControl(
        const std::vector<double>& reference);

    // Access components
    std::shared_ptr<Model> getModel() { return model_; }
    std::shared_ptr<StateEstimator> getStateEstimator() { return state_estimator_; }
    std::shared_ptr<PredictiveMaintenance> getPredictiveMaintenance() { return predictive_maintenance_; }
    std::shared_ptr<ModelBasedController> getController() { return controller_; }
};

} // namespace digital_twin
} // namespace modeling
} // namespace hala

#endif // HALA_DIGITAL_TWIN_H
