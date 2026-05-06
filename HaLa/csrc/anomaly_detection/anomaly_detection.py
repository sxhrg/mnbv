"""
HaLa异常检测模块Python绑定
"""

import numpy as np
from typing import List, Tuple, Dict, Optional
from dataclasses import dataclass
from enum import Enum


@dataclass
class AnomalyResult:
    """异常检测结果"""
    is_anomaly: np.ndarray
    scores: np.ndarray
    anomaly_indices: np.ndarray
    threshold: float
    method: str


@dataclass
class TimeSeriesAnomalyResult(AnomalyResult):
    """时间序列异常检测结果"""
    changepoints: Optional[np.ndarray] = None
    trend: Optional[np.ndarray] = None
    seasonal: Optional[np.ndarray] = None
    residual: Optional[np.ndarray] = None


class DetectorType(Enum):
    """检测器类型"""
    Z_SCORE = "z_score"
    IQR = "iqr"
    GRUBBS = "grubbs"
    MAHALANOBIS = "mahalanobis"
    ISOLATION_FOREST = "isolation_forest"
    LOF = "lof"
    DBSCAN = "dbscan"
    KMEANS = "kmeans"
    AUTOENCODER = "autoencoder"
    VAE = "vae"
    LSTM = "lstm"
    TRANSFORMER = "transformer"
    TIMESERIES = "timeseries"


class AnomalyDetector:
    """异常检测器基类"""

    def __init__(self, contamination: float = 0.1):
        self.contamination = contamination
        self._fitted = False

    def fit(self, X: np.ndarray) -> 'AnomalyDetector':
        """训练检测器"""
        raise NotImplementedError

    def detect(self, X: np.ndarray) -> AnomalyResult:
        """检测异常"""
        raise NotImplementedError

    def fit_detect(self, X: np.ndarray) -> AnomalyResult:
        """训练并检测"""
        self.fit(X)
        return self.detect(X)


class ZScoreDetector(AnomalyDetector):
    """Z-Score异常检测"""

    def __init__(self, threshold: float = 3.0, contamination: float = 0.1):
        super().__init__(contamination)
        self.threshold = threshold

    def fit(self, X: np.ndarray) -> 'ZScoreDetector':
        self._fitted = True
        return self

    def detect(self, X: np.ndarray) -> AnomalyResult:
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        # 计算Z-Score
        mean = np.mean(X, axis=0)
        std = np.std(X, axis=0)
        z_scores = np.abs((X - mean) / (std + 1e-10))

        # 取最大Z-Score
        scores = np.max(z_scores, axis=1)
        is_anomaly = scores > self.threshold
        anomaly_indices = np.where(is_anomaly)[0]

        return AnomalyResult(
            is_anomaly=is_anomaly,
            scores=scores,
            anomaly_indices=anomaly_indices,
            threshold=self.threshold,
            method="Z-Score"
        )


class IQRDetector(AnomalyDetector):
    """IQR异常检测"""

    def __init__(self, multiplier: float = 1.5, contamination: float = 0.1):
        super().__init__(contamination)
        self.multiplier = multiplier

    def fit(self, X: np.ndarray) -> 'IQRDetector':
        self._fitted = True
        return self

    def detect(self, X: np.ndarray) -> AnomalyResult:
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        scores = np.zeros(len(X))
        is_anomaly = np.zeros(len(X), dtype=bool)

        for j in range(X.shape[1]):
            q1, q3 = np.percentile(X[:, j], [25, 75])
            iqr = q3 - q1
            lower_bound = q1 - self.multiplier * iqr
            upper_bound = q3 + self.multiplier * iqr

            # 计算分数
            feature_scores = np.zeros(len(X))
            feature_scores[X[:, j] < lower_bound] = (lower_bound - X[X[:, j] < lower_bound, j]) / (iqr + 1e-10)
            feature_scores[X[:, j] > upper_bound] = (X[X[:, j] > upper_bound, j] - upper_bound) / (iqr + 1e-10)

            scores = np.maximum(scores, feature_scores)
            is_anomaly |= (X[:, j] < lower_bound) | (X[:, j] > upper_bound)

        anomaly_indices = np.where(is_anomaly)[0]

        return AnomalyResult(
            is_anomaly=is_anomaly,
            scores=scores,
            anomaly_indices=anomaly_indices,
            threshold=self.multiplier,
            method="IQR"
        )


class IsolationForest(AnomalyDetector):
    """孤立森林"""

    def __init__(self, n_estimators: int = 100, max_samples: int = 256,
                 contamination: float = 0.1, random_state: int = 42):
        super().__init__(contamination)
        self.n_estimators = n_estimators
        self.max_samples = max_samples
        self.random_state = random_state
        self.trees_ = []

    def fit(self, X: np.ndarray) -> 'IsolationForest':
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        np.random.seed(self.random_state)
        self.trees_ = []

        for _ in range(self.n_estimators):
            # 随机采样
            sample_size = min(self.max_samples, len(X))
            indices = np.random.choice(len(X), sample_size, replace=False)
            sample = X[indices]

            # 构建树（简化版）
            tree = self._build_tree(sample, 0, 10)
            self.trees_.append(tree)

        self._fitted = True
        return self

    def _build_tree(self, X: np.ndarray, depth: int, max_depth: int) -> Dict:
        if depth >= max_depth or len(X) <= 1:
            return {'is_leaf': True, 'size': len(X)}

        # 随机选择特征和分割点
        feature = np.random.randint(0, X.shape[1])
        min_val, max_val = X[:, feature].min(), X[:, feature].max()

        if max_val - min_val < 1e-10:
            return {'is_leaf': True, 'size': len(X)}

        split_value = np.random.uniform(min_val, max_val)

        left_mask = X[:, feature] < split_value
        right_mask = ~left_mask

        return {
            'is_leaf': False,
            'feature': feature,
            'split_value': split_value,
            'left': self._build_tree(X[left_mask], depth + 1, max_depth) if left_mask.any() else None,
            'right': self._build_tree(X[right_mask], depth + 1, max_depth) if right_mask.any() else None,
            'size': len(X)
        }

    def detect(self, X: np.ndarray) -> AnomalyResult:
        if not self._fitted:
            raise ValueError("Detector must be fitted before detection")

        if X.ndim == 1:
            X = X.reshape(-1, 1)

        # 计算异常分数
        scores = np.zeros(len(X))
        for i in range(len(X)):
            path_lengths = []
            for tree in self.trees_:
                path_lengths.append(self._path_length(tree, X[i], 0))
            scores[i] = np.mean(path_lengths)

        # 归一化分数
        c = self._compute_c(self.max_samples)
        scores = 2 ** (-scores / c)

        # 确定阈值
        threshold = np.percentile(scores, (1 - self.contamination) * 100)
        is_anomaly = scores > threshold
        anomaly_indices = np.where(is_anomaly)[0]

        return AnomalyResult(
            is_anomaly=is_anomaly,
            scores=scores,
            anomaly_indices=anomaly_indices,
            threshold=threshold,
            method="Isolation Forest"
        )

    def _path_length(self, tree: Dict, x: np.ndarray, depth: int) -> float:
        if tree['is_leaf']:
            return depth + self._compute_c(tree['size'])

        if x[tree['feature']] < tree['split_value'] and tree['left']:
            return self._path_length(tree['left'], x, depth + 1)
        elif tree['right']:
            return self._path_length(tree['right'], x, depth + 1)

        return depth

    def _compute_c(self, n: int) -> float:
        if n <= 1:
            return 0.0
        return 2.0 * (np.log(n - 1) + 0.5772156649) - 2.0 * (n - 1) / n


class TimeSeriesAnomalyDetector(AnomalyDetector):
    """时间序列异常检测"""

    def __init__(self, period: int = 24, threshold: float = 3.0,
                 contamination: float = 0.1):
        super().__init__(contamination)
        self.period = period
        self.threshold = threshold

    def fit(self, X: np.ndarray) -> 'TimeSeriesAnomalyDetector':
        self._fitted = True
        return self

    def detect(self, X: np.ndarray) -> TimeSeriesAnomalyResult:
        # 季节性分解
        trend, seasonal, residual = self._seasonal_decompose(X)

        # 变点检测
        changepoints = self._detect_changepoints(X)

        # 残差异常检测
        mean = np.mean(residual)
        std = np.std(residual)
        z_scores = np.abs((residual - mean) / (std + 1e-10))

        is_anomaly = z_scores > self.threshold
        anomaly_indices = np.where(is_anomaly)[0]

        return TimeSeriesAnomalyResult(
            is_anomaly=is_anomaly,
            scores=z_scores,
            anomaly_indices=anomaly_indices,
            threshold=self.threshold,
            method="Time Series Anomaly",
            changepoints=changepoints,
            trend=trend,
            seasonal=seasonal,
            residual=residual
        )

    def _seasonal_decompose(self, X: np.ndarray) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
        n = len(X)

        # 计算趋势（移动平均）
        trend = np.zeros(n)
        window = self.period
        for i in range(n):
            start = max(0, i - window // 2)
            end = min(n, i + window // 2 + 1)
            trend[i] = np.mean(X[start:end])

        # 去趋势
        detrended = X - trend

        # 计算季节性成分
        seasonal = np.zeros(n)
        seasonal_avg = np.zeros(self.period)
        seasonal_count = np.zeros(self.period)

        for i in range(n):
            season_idx = i % self.period
            seasonal_avg[season_idx] += detrended[i]
            seasonal_count[season_idx] += 1

        seasonal_avg /= (seasonal_count + 1e-10)
        seasonal_avg -= np.mean(seasonal_avg)

        for i in range(n):
            seasonal[i] = seasonal_avg[i % self.period]

        # 计算残差
        residual = X - trend - seasonal

        return trend, seasonal, residual

    def _detect_changepoints(self, X: np.ndarray) -> np.ndarray:
        changepoints = []

        mean = np.mean(X)
        std = np.std(X)

        cusum_pos = np.zeros(len(X))
        cusum_neg = np.zeros(len(X))

        for i in range(1, len(X)):
            z = (X[i] - mean) / (std + 1e-10)
            cusum_pos[i] = max(0, cusum_pos[i-1] + z - 0.5)
            cusum_neg[i] = max(0, cusum_neg[i-1] - z - 0.5)

            if cusum_pos[i] > 2.0 or cusum_neg[i] > 2.0:
                if not changepoints or i - changepoints[-1] >= self.period // 2:
                    changepoints.append(i)
                    cusum_pos[i] = 0
                    cusum_neg[i] = 0

        return np.array(changepoints)


class EnsembleAnomalyDetector(AnomalyDetector):
    """集成异常检测器"""

    def __init__(self, detectors: List[Tuple[AnomalyDetector, float]],
                 voting_strategy: str = "weighted_average",
                 contamination: float = 0.1):
        super().__init__(contamination)
        self.detectors = detectors
        self.voting_strategy = voting_strategy

    def fit(self, X: np.ndarray) -> 'EnsembleAnomalyDetector':
        for detector, _ in self.detectors:
            detector.fit(X)
        self._fitted = True
        return self

    def detect(self, X: np.ndarray) -> AnomalyResult:
        results = [detector.detect(X) for detector, _ in self.detectors]
        weights = [weight for _, weight in self.detectors]

        n_samples = len(X)
        combined_scores = np.zeros(n_samples)

        if self.voting_strategy == "weighted_average":
            total_weight = sum(weights)
            for result, weight in zip(results, weights):
                combined_scores += result.scores * (weight / total_weight)

            threshold = np.percentile(combined_scores, (1 - self.contamination) * 100)
            is_anomaly = combined_scores > threshold

        elif self.voting_strategy == "majority":
            votes = np.zeros(n_samples)
            for result in results:
                votes += result.is_anomaly.astype(int)

            is_anomaly = votes > len(self.detectors) / 2
            combined_scores = votes / len(self.detectors)
            threshold = 0.5

        else:  # max
            for result in results:
                combined_scores = np.maximum(combined_scores, result.scores)

            threshold = np.percentile(combined_scores, (1 - self.contamination) * 100)
            is_anomaly = combined_scores > threshold

        anomaly_indices = np.where(is_anomaly)[0]

        return AnomalyResult(
            is_anomaly=is_anomaly,
            scores=combined_scores,
            anomaly_indices=anomaly_indices,
            threshold=threshold,
            method="Ensemble"
        )


# 应用场景类
class NetworkIntrusionDetector:
    """网络入侵检测"""

    def __init__(self):
        self.detector = IsolationForest(contamination=0.01)

    def train(self, packets: List[Dict]) -> None:
        features = self._extract_features(packets)
        self.detector.fit(features)

    def detect(self, packets: List[Dict]) -> AnomalyResult:
        features = self._extract_features(packets)
        return self.detector.detect(features)

    def _extract_features(self, packets: List[Dict]) -> np.ndarray:
        features = []
        for packet in packets:
            features.append([
                packet.get('duration', 0),
                packet.get('src_bytes', 0),
                packet.get('dst_bytes', 0),
                packet.get('wrong_fragment', 0),
                packet.get('urgent', 0)
            ])
        return np.array(features)


class FraudDetector:
    """欺诈检测"""

    def __init__(self):
        self.detector = IsolationForest(contamination=0.001)

    def train(self, transactions: List[Dict]) -> None:
        features = self._extract_features(transactions)
        self.detector.fit(features)

    def detect(self, transactions: List[Dict]) -> AnomalyResult:
        features = self._extract_features(transactions)
        return self.detector.detect(features)

    def _extract_features(self, transactions: List[Dict]) -> np.ndarray:
        features = []
        for trans in transactions:
            features.append([
                np.log(trans.get('amount', 0) + 1),
                trans.get('time', 0),
                trans.get('distance_from_home', 0),
                trans.get('num_transactions_last_hour', 0),
                1.0 if trans.get('is_online', False) else 0.0,
                1.0 if trans.get('is_foreign', False) else 0.0
            ])
        return np.array(features)


__all__ = [
    'AnomalyResult',
    'TimeSeriesAnomalyResult',
    'DetectorType',
    'AnomalyDetector',
    'ZScoreDetector',
    'IQRDetector',
    'IsolationForest',
    'TimeSeriesAnomalyDetector',
    'EnsembleAnomalyDetector',
    'NetworkIntrusionDetector',
    'FraudDetector'
]
