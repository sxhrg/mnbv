#include "experiment.h"
#include "tracker.h"
#include "backends.h"
#include "analysis.h"
#include "distributed.h"
#include <iostream>
#include <cassert>

using namespace hala::experiments;

void test_basic_experiment() {
    std::cout << "Testing basic experiment..." << std::endl;

    // 创建实验
    auto exp = std::make_shared<Experiment>("test_experiment", "Test description");
    assert(exp->get_name() == "test_experiment");
    assert(exp->get_status() == ExperimentStatus::CREATED);

    // 启动实验
    exp->start();
    assert(exp->get_status() == ExperimentStatus::RUNNING);

    // 设置参数
    exp->set_parameter("learning_rate", 0.001);
    exp->set_parameter("batch_size", 32);
    exp->set_parameter("epochs", 100);

    // 记录指标
    for (int i = 0; i < 10; ++i) {
        exp->log_metric("loss", 1.0 / (i + 1), i);
        exp->log_metric("accuracy", i * 0.1, i);
    }

    // 记录向量
    std::vector<double> weights = {0.1, 0.2, 0.3, 0.4, 0.5};
    exp->log_vector("weights", weights, 5);

    // 设置标签
    exp->set_tag("model", "resnet50");
    exp->set_tag("dataset", "imagenet");

    // 记录工件
    exp->log_artifact("model", "/path/to/model.pth");
    exp->log_checkpoint("/path/to/checkpoint.pth", 10, {{"loss", 0.5}, {"accuracy", 0.9}});

    // 完成实验
    exp->finish();
    assert(exp->get_status() == ExperimentStatus::COMPLETED);

    std::cout << "Basic experiment test passed!" << std::endl;
}

void test_experiment_tracker() {
    std::cout << "Testing experiment tracker..." << std::endl;

    // 添加内存后端
    auto backend = std::make_shared<MemoryBackend>();
    ExperimentTracker::instance().add_backend("memory", backend);
    ExperimentTracker::instance().set_active_backend("memory");

    // 创建实验
    auto exp = create_experiment("tracked_experiment", "Tracked test");
    set_experiment(exp);

    exp->start();

    // 使用全局函数记录
    log_param("lr", 0.01);
    log_param("momentum", 0.9);

    log_metric("train_loss", 0.5, 1);
    log_metric("train_loss", 0.3, 2);
    log_metric("train_loss", 0.1, 3);

    log_metrics({{"val_loss", 0.4}, {"val_acc", 0.85}}, 3);

    exp->finish();

    // 列出实验
    auto exp_list = ExperimentTracker::instance().list_experiments();
    assert(!exp_list.empty());

    std::cout << "Experiment tracker test passed!" << std::endl;
}

void test_local_file_backend() {
    std::cout << "Testing local file backend..." << std::endl;

    // 创建本地文件后端
    auto backend = std::make_shared<LocalFileBackend>("./test_experiments");
    ExperimentTracker::instance().add_backend("local", backend);
    ExperimentTracker::instance().set_active_backend("local");

    // 创建实验
    auto exp = create_experiment("file_experiment", "File backend test");
    set_experiment(exp);

    exp->start();

    // 记录数据
    exp->set_parameter("learning_rate", 0.001);
    exp->set_parameter("batch_size", 64);

    for (int i = 0; i < 5; ++i) {
        exp->log_metric("loss", 1.0 - i * 0.1, i);
    }

    exp->finish();

    std::cout << "Local file backend test passed!" << std::endl;
}

void test_experiment_analysis() {
    std::cout << "Testing experiment analysis..." << std::endl;

    ExperimentAnalyzer analyzer;

    // 测试统计计算
    std::vector<double> values = {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0};
    auto stats = analyzer.compute_statistics(values);

    assert(stats.mean == 5.5);
    assert(stats.min == 1.0);
    assert(stats.max == 10.0);
    assert(stats.median == 5.5);

    // 测试移动平均
    auto ma = analyzer.compute_moving_average(values, 3);
    assert(!ma.empty());

    // 测试趋势分析
    std::vector<double> steps = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    double slope = analyzer.compute_trend_slope(steps, values);
    assert(slope > 0); // 上升趋势

    // 测试异常检测
    std::vector<double> values_with_outlier = {1, 2, 3, 4, 5, 100, 6, 7, 8, 9};
    auto outliers = analyzer.detect_outliers(values_with_outlier, 2.0);
    assert(!outliers.empty());

    std::cout << "Experiment analysis test passed!" << std::endl;
}

void test_learning_curve() {
    std::cout << "Testing learning curve analysis..." << std::endl;

    ExperimentAnalyzer analyzer;

    // 创建学习曲线
    LearningCurve curve;
    curve.metric_name = "loss";

    for (int i = 0; i < 100; ++i) {
        curve.steps.push_back(i);
        curve.train_values.push_back(1.0 / (i + 1));
        curve.val_values.push_back(1.0 / (i + 1) + 0.1); // 验证损失稍高
    }

    // 检测过拟合
    bool overfitting = analyzer.detect_overfitting(curve, 0.05);
    assert(overfitting); // 应该检测到过拟合

    // 估计收敛步数
    double convergence_step = analyzer.estimate_convergence_step(curve, 0.01);
    assert(convergence_step > 0);

    std::cout << "Learning curve analysis test passed!" << std::endl;
}

void test_visualization() {
    std::cout << "Testing visualization..." << std::endl;

    VisualizationGenerator viz;

    // 生成学习曲线图
    LearningCurve curve;
    curve.metric_name = "loss";
    for (int i = 0; i < 10; ++i) {
        curve.steps.push_back(i);
        curve.train_values.push_back(1.0 - i * 0.1);
        curve.val_values.push_back(1.0 - i * 0.08);
    }

    std::string plot_path = viz.generate_learning_curve_plot(curve, "./test_curve.csv");
    assert(!plot_path.empty());

    // 生成HTML报告
    std::vector<std::string> exp_ids = {"exp1", "exp2", "exp3"};
    std::string report_path = viz.generate_html_report(exp_ids, "./test_report.html");
    assert(!report_path.empty());

    std::cout << "Visualization test passed!" << std::endl;
}

void test_report_generation() {
    std::cout << "Testing report generation..." << std::endl;

    ReportGenerator reporter;
    reporter.set_format("markdown");

    // 生成实验报告
    std::string report = reporter.generate_experiment_report("test_exp_123");
    assert(!report.empty());

    // 添加自定义部分
    reporter.add_section("Results", "The model achieved 95% accuracy.");
    reporter.add_table("Metrics", {
        {"Metric", "Value"},
        {"Accuracy", "0.95"},
        {"Loss", "0.05"}
    });

    std::cout << "Report generation test passed!" << std::endl;
}

void test_distributed_experiment() {
    std::cout << "Testing distributed experiment..." << std::endl;

    // 配置分布式环境
    DistributedConfig config;
    config.role = DistributedRole::MASTER;
    config.rank = 0;
    config.world_size = 4;
    config.master_addr = "localhost";
    config.master_port = 29500;
    config.backend = "gloo";

    // 初始化分布式
    init_distributed(config);

    assert(get_rank() == 0);
    assert(get_world_size() == 4);
    assert(is_master());

    // 创建分布式实验
    auto exp = create_experiment("distributed_exp", "Distributed test");
    set_experiment(exp);

    exp->start();

    // 记录分布式指标
    auto manager = DistributedTracker::instance().get_manager();
    if (manager) {
        manager->log_metric_distributed("loss", 0.5, 1);
        manager->log_metrics_distributed({{"acc", 0.9}, {"f1", 0.85}}, 1);
    }

    exp->finish();

    // 清理
    finalize_distributed();

    std::cout << "Distributed experiment test passed!" << std::endl;
}

void test_batch_operations() {
    std::cout << "Testing batch operations..." << std::endl;

    auto backend = std::make_shared<MemoryBackend>();
    ExperimentTracker::instance().add_backend("memory_batch", backend);
    ExperimentTracker::instance().set_active_backend("memory_batch");

    auto exp = create_experiment("batch_exp", "Batch test");
    set_experiment(exp);

    exp->start();

    // 开始批量模式
    ExperimentTracker::instance().start_batch();

    // 记录大量指标
    for (int i = 0; i < 100; ++i) {
        log_metric("metric", i * 0.01, i);
    }

    // 结束批量模式并刷新
    ExperimentTracker::instance().end_batch();

    exp->finish();

    std::cout << "Batch operations test passed!" << std::endl;
}

int main() {
    std::cout << "Running HaLa Experiments Tests..." << std::endl << std::endl;

    try {
        test_basic_experiment();
        test_experiment_tracker();
        test_local_file_backend();
        test_experiment_analysis();
        test_learning_curve();
        test_visualization();
        test_report_generation();
        test_distributed_experiment();
        test_batch_operations();

        std::cout << std::endl << "All tests passed successfully!" << std::endl;
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Test failed with exception: " << e.what() << std::endl;
        return 1;
    }
}
