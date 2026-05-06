"""
HaLa异常检测模块测试
"""

import numpy as np
from anomaly_detection import (
    ZScoreDetector,
    IQRDetector,
    IsolationForest,
    TimeSeriesAnomalyDetector,
    EnsembleAnomalyDetector,
    NetworkIntrusionDetector,
    FraudDetector
)


def generate_normal_data(n_samples=100, n_features=3, seed=42):
    """生成正常数据"""
    np.random.seed(seed)
    return np.random.randn(n_samples, n_features)


def inject_anomalies(data, n_anomalies=5, seed=123):
    """注入异常"""
    np.random.seed(seed)
    data = data.copy()
    indices = np.random.choice(len(data), n_anomalies, replace=False)
    data[indices] += np.random.uniform(5, 10, size=(n_anomalies, data.shape[1]))
    return data, indices


def test_statistical_detectors():
    print("=== Testing Statistical Detectors ===\n")

    # 生成测试数据
    data = generate_normal_data(100, 3)
    data, true_anomalies = inject_anomalies(data, 5)

    # Z-Score检测
    print("1. Z-Score Detector:")
    z_detector = ZScoreDetector(threshold=3.0)
    z_result = z_detector.detect(data)
    print(f"   Detected {len(z_result.anomaly_indices)} anomalies")
    print(f"   Anomaly indices: {z_result.anomaly_indices}")
    print(f"   True anomalies: {sorted(true_anomalies)}")
    print()

    # IQR检测
    print("2. IQR Detector:")
    iqr_detector = IQRDetector(multiplier=1.5)
    iqr_result = iqr_detector.detect(data)
    print(f"   Detected {len(iqr_result.anomaly_indices)} anomalies")
    print()


def test_ml_detectors():
    print("=== Testing Machine Learning Detectors ===\n")

    data = generate_normal_data(200, 5)
    data, true_anomalies = inject_anomalies(data, 10)

    # Isolation Forest
    print("1. Isolation Forest:")
    iso_forest = IsolationForest(n_estimators=100, contamination=0.05)
    iso_forest.fit(data)
    iso_result = iso_forest.detect(data)
    print(f"   Detected {len(iso_result.anomaly_indices)} anomalies")
    print(f"   Threshold: {iso_result.threshold:.4f}")
    print(f"   True anomalies: {sorted(true_anomalies)}")
    print()


def test_timeseries_detectors():
    print("=== Testing Time Series Detectors ===\n")

    # 生成时间序列数据
    np.random.seed(42)
    t = np.arange(200)
    trend = 0.05 * t
    seasonal = 2.0 * np.sin(2 * np.pi * t / 24)
    noise = np.random.randn(200) * 0.1
    ts_data = trend + seasonal + noise

    # 注入异常
    ts_data[50] += 5.0
    ts_data[100] += -4.0
    ts_data[150] += 6.0

    print("1. Time Series Anomaly Detector:")
    ts_detector = TimeSeriesAnomalyDetector(period=24, threshold=3.0)
    ts_result = ts_detector.detect(ts_data)
    print(f"   Detected {len(ts_result.anomaly_indices)} anomalies")
    print(f"   Anomaly indices: {ts_result.anomaly_indices}")
    print(f"   Changepoints: {ts_result.changepoints}")
    print()


def test_ensemble_detector():
    print("=== Testing Ensemble Detector ===\n")

    data = generate_normal_data(150, 4)
    data, true_anomalies = inject_anomalies(data, 8)

    # 创建集成检测器
    detectors = [
        (ZScoreDetector(threshold=3.0), 1.0),
        (IQRDetector(multiplier=1.5), 1.0),
        (IsolationForest(n_estimators=50, contamination=0.05), 2.0)
    ]

    ensemble = EnsembleAnomalyDetector(
        detectors=detectors,
        voting_strategy="weighted_average",
        contamination=0.05
    )

    ensemble.fit(data)
    result = ensemble.detect(data)

    print("Ensemble Detector Results:")
    print(f"  Detected {len(result.anomaly_indices)} anomalies")
    print(f"  Threshold: {result.threshold:.4f}")
    print(f"  True anomalies: {sorted(true_anomalies)}")
    print()


def test_applications():
    print("=== Testing Application Scenarios ===\n")

    # 网络入侵检测
    print("1. Network Intrusion Detection:")
    nid = NetworkIntrusionDetector()

    # 生成正常流量
    normal_packets = []
    for i in range(100):
        normal_packets.append({
            'duration': np.random.uniform(0, 1),
            'src_bytes': np.random.randint(0, 10000),
            'dst_bytes': np.random.randint(0, 10000),
            'wrong_fragment': 0,
            'urgent': 0
        })

    nid.train(normal_packets)

    # 生成测试流量（包含异常）
    test_packets = normal_packets.copy()
    test_packets[50]['src_bytes'] = 100000  # 异常
    test_packets[75]['wrong_fragment'] = 100  # 异常

    result = nid.detect(test_packets)
    print(f"   Detected {len(result.anomaly_indices)} intrusions")
    print(f"   Intrusion indices: {result.anomaly_indices}")
    print()

    # 欺诈检测
    print("2. Fraud Detection:")
    fraud_detector = FraudDetector()

    # 生成正常交易
    normal_transactions = []
    for i in range(100):
        normal_transactions.append({
            'amount': np.random.uniform(10, 1000),
            'time': i,
            'distance_from_home': np.random.uniform(0, 50),
            'num_transactions_last_hour': np.random.randint(0, 5),
            'is_online': np.random.choice([True, False]),
            'is_foreign': False
        })

    fraud_detector.train(normal_transactions)

    # 生成测试交易（包含欺诈）
    test_transactions = normal_transactions.copy()
    test_transactions[60]['amount'] = 10000  # 异常金额
    test_transactions[60]['is_foreign'] = True  # 异常位置

    result = fraud_detector.detect(test_transactions)
    print(f"   Detected {len(result.anomaly_indices)} fraudulent transactions")
    print(f"   Fraud indices: {result.anomaly_indices}")
    print()


def test_evaluation():
    print("=== Testing Evaluation Metrics ===\n")

    data = generate_normal_data(100, 3)
    data, true_anomalies = inject_anomalies(data, 5)

    # 创建真实标签
    ground_truth = np.zeros(len(data), dtype=bool)
    ground_truth[true_anomalies] = True

    # 检测
    detector = IsolationForest(contamination=0.05)
    result = detector.fit_detect(data)

    # 计算指标
    tp = np.sum(result.is_anomaly & ground_truth)
    fp = np.sum(result.is_anomaly & ~ground_truth)
    tn = np.sum(~result.is_anomaly & ~ground_truth)
    fn = np.sum(~result.is_anomaly & ground_truth)

    precision = tp / (tp + fp) if (tp + fp) > 0 else 0
    recall = tp / (tp + fn) if (tp + fn) > 0 else 0
    f1_score = 2 * precision * recall / (precision + recall) if (precision + recall) > 0 else 0
    accuracy = (tp + tn) / len(data)

    print("Evaluation Metrics:")
    print(f"  Precision: {precision:.4f}")
    print(f"  Recall: {recall:.4f}")
    print(f"  F1-Score: {f1_score:.4f}")
    print(f"  Accuracy: {accuracy:.4f}")
    print(f"  True Positives: {tp}")
    print(f"  False Positives: {fp}")
    print(f"  True Negatives: {tn}")
    print(f"  False Negatives: {fn}")
    print()


def main():
    print("HaLa Anomaly Detection Module - Python Test\n")
    print("=" * 50 + "\n")

    try:
        test_statistical_detectors()
        test_ml_detectors()
        test_timeseries_detectors()
        test_ensemble_detector()
        test_applications()
        test_evaluation()

        print("All tests completed successfully!")

    except Exception as e:
        print(f"Error: {e}")
        import traceback
        traceback.print_exc()
        return 1

    return 0


if __name__ == "__main__":
    exit(main())
