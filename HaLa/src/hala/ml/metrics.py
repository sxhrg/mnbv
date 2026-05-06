"""
HaLa 机器学习评估指标库

完全对标 scikit-learn 的评估指标功能。

分类指标：
- 准确率、精确率、召回率、F1
- 混淆矩阵
- ROC 曲线和 AUC
- 精确率-召回率曲线

回归指标：
- MSE, RMSE, MAE
- R² 分数
- 解释方差

聚类指标：
- 轮廓系数
- Calinski-Harabasz 指数
- Davies-Bouldin 指数

所有代码从底层实现。
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Dict


# ==================== 第一部分：分类指标 ====================

def accuracy_score(y_true: np.ndarray, y_pred: np.ndarray,
                   normalize: bool = True) -> float:
    """
    准确率

    Args:
        y_true: 真实标签
        y_pred: 预测标签
        normalize: 是否归一化

    Returns:
        准确率

    Examples:
        >>> accuracy_score([0, 1, 1, 0], [0, 1, 0, 0])
        0.75
    """
    y_true = np.asarray(y_true)
    y_pred = np.asarray(y_pred)

    correct = np.sum(y_true == y_pred)

    if normalize:
        return correct / len(y_true)
    else:
        return correct


def precision_score(y_true: np.ndarray, y_pred: np.ndarray,
                    average: str = 'binary', pos_label: int = 1,
                    zero_division: float = 0.0) -> Union[float, np.ndarray]:
    """
    精确率

    Precision = TP / (TP + FP)

    Args:
        y_true: 真实标签
        y_pred: 预测标签
        average: 平均方式 ('binary', 'micro', 'macro', 'weighted', None)
        pos_label: 正类标签
        zero_division: 除零时的返回值

    Returns:
        精确率
    """
    y_true = np.asarray(y_true)
    y_pred = np.asarray(y_pred)

    classes = np.unique(np.concatenate([y_true, y_pred]))

    if average == 'binary':
        tp = np.sum((y_true == pos_label) & (y_pred == pos_label))
        fp = np.sum((y_true != pos_label) & (y_pred == pos_label))

        if tp + fp == 0:
            return zero_division
        return tp / (tp + fp)

    precisions = []
    supports = []

    for c in classes:
        tp = np.sum((y_true == c) & (y_pred == c))
        fp = np.sum((y_true != c) & (y_pred == c))

        if tp + fp == 0:
            precisions.append(zero_division)
        else:
            precisions.append(tp / (tp + fp))

        supports.append(np.sum(y_true == c))

    precisions = np.array(precisions)
    supports = np.array(supports)

    if average == 'micro':
        tp_total = np.sum([np.sum((y_true == c) & (y_pred == c)) for c in classes])
        fp_total = np.sum([np.sum((y_true != c) & (y_pred == c)) for c in classes])
        if tp_total + fp_total == 0:
            return zero_division
        return tp_total / (tp_total + fp_total)
    elif average == 'macro':
        return np.mean(precisions)
    elif average == 'weighted':
        return np.average(precisions, weights=supports)
    else:
        return precisions


def recall_score(y_true: np.ndarray, y_pred: np.ndarray,
                 average: str = 'binary', pos_label: int = 1,
                 zero_division: float = 0.0) -> Union[float, np.ndarray]:
    """
    召回率

    Recall = TP / (TP + FN)

    Args:
        y_true: 真实标签
        y_pred: 预测标签
        average: 平均方式
        pos_label: 正类标签
        zero_division: 除零时的返回值

    Returns:
        召回率
    """
    y_true = np.asarray(y_true)
    y_pred = np.asarray(y_pred)

    classes = np.unique(np.concatenate([y_true, y_pred]))

    if average == 'binary':
        tp = np.sum((y_true == pos_label) & (y_pred == pos_label))
        fn = np.sum((y_true == pos_label) & (y_pred != pos_label))

        if tp + fn == 0:
            return zero_division
        return tp / (tp + fn)

    recalls = []
    supports = []

    for c in classes:
        tp = np.sum((y_true == c) & (y_pred == c))
        fn = np.sum((y_true == c) & (y_pred != c))

        if tp + fn == 0:
            recalls.append(zero_division)
        else:
            recalls.append(tp / (tp + fn))

        supports.append(np.sum(y_true == c))

    recalls = np.array(recalls)
    supports = np.array(supports)

    if average == 'micro':
        tp_total = np.sum([np.sum((y_true == c) & (y_pred == c)) for c in classes])
        fn_total = np.sum([np.sum((y_true == c) & (y_pred != c)) for c in classes])
        if tp_total + fn_total == 0:
            return zero_division
        return tp_total / (tp_total + fn_total)
    elif average == 'macro':
        return np.mean(recalls)
    elif average == 'weighted':
        return np.average(recalls, weights=supports)
    else:
        return recalls


def f1_score(y_true: np.ndarray, y_pred: np.ndarray,
             average: str = 'binary', pos_label: int = 1,
             zero_division: float = 0.0) -> Union[float, np.ndarray]:
    """
    F1 分数

    F1 = 2 * (precision * recall) / (precision + recall)

    Args:
        y_true: 真实标签
        y_pred: 预测标签
        average: 平均方式
        pos_label: 正类标签
        zero_division: 除零时的返回值

    Returns:
        F1 分数
    """
    p = precision_score(y_true, y_pred, average=average,
                        pos_label=pos_label, zero_division=zero_division)
    r = recall_score(y_true, y_pred, average=average,
                     pos_label=pos_label, zero_division=zero_division)

    if isinstance(p, np.ndarray):
        with np.errstate(divide='ignore', invalid='ignore'):
            f1 = 2 * p * r / (p + r)
            f1 = np.nan_to_num(f1, nan=zero_division)
        return f1
    else:
        if p + r == 0:
            return zero_division
        return 2 * p * r / (p + r)


def fbeta_score(y_true: np.ndarray, y_pred: np.ndarray,
                beta: float, average: str = 'binary',
                pos_label: int = 1) -> Union[float, np.ndarray]:
    """
    F-beta 分数

    F_beta = (1 + beta²) * (precision * recall) / (beta² * precision + recall)
    """
    p = precision_score(y_true, y_pred, average=average, pos_label=pos_label)
    r = recall_score(y_true, y_pred, average=average, pos_label=pos_label)

    beta2 = beta ** 2

    if isinstance(p, np.ndarray):
        with np.errstate(divide='ignore', invalid='ignore'):
            fb = (1 + beta2) * p * r / (beta2 * p + r)
            fb = np.nan_to_num(fb, nan=0.0)
        return fb
    else:
        if beta2 * p + r == 0:
            return 0.0
        return (1 + beta2) * p * r / (beta2 * p + r)


def confusion_matrix(y_true: np.ndarray, y_pred: np.ndarray,
                     labels: np.ndarray = None,
                     normalize: str = None) -> np.ndarray:
    """
    混淆矩阵

    Args:
        y_true: 真实标签
        y_pred: 预测标签
        labels: 标签列表
        normalize: 归一化方式 ('true', 'pred', 'all', None)

    Returns:
        混淆矩阵

    Examples:
        >>> confusion_matrix([0, 1, 1, 0], [0, 1, 0, 0])
        array([[2, 0],
               [1, 1]])
    """
    y_true = np.asarray(y_true)
    y_pred = np.asarray(y_pred)

    if labels is None:
        labels = np.unique(np.concatenate([y_true, y_pred]))

    n_labels = len(labels)
    cm = np.zeros((n_labels, n_labels), dtype=int)

    label_to_idx = {label: i for i, label in enumerate(labels)}

    for t, p in zip(y_true, y_pred):
        if t in label_to_idx and p in label_to_idx:
            cm[label_to_idx[t], label_to_idx[p]] += 1

    if normalize == 'true':
        cm = cm.astype(float) / (cm.sum(axis=1, keepdims=True) + 1e-10)
    elif normalize == 'pred':
        cm = cm.astype(float) / (cm.sum(axis=0, keepdims=True) + 1e-10)
    elif normalize == 'all':
        cm = cm.astype(float) / (cm.sum() + 1e-10)

    return cm


def classification_report(y_true: np.ndarray, y_pred: np.ndarray,
                          labels: np.ndarray = None,
                          target_names: List[str] = None,
                          output_dict: bool = False) -> Union[str, Dict]:
    """
    分类报告

    Args:
        y_true: 真实标签
        y_pred: 预测标签
        labels: 标签列表
        target_names: 类别名称
        output_dict: 是否返回字典

    Returns:
        分类报告
    """
    y_true = np.asarray(y_true)
    y_pred = np.asarray(y_pred)

    if labels is None:
        labels = np.unique(np.concatenate([y_true, y_pred]))

    if target_names is None:
        target_names = [str(l) for l in labels]

    report = {}

    for i, (label, name) in enumerate(zip(labels, target_names)):
        mask_true = y_true == label
        mask_pred = y_pred == label

        tp = np.sum(mask_true & mask_pred)
        fp = np.sum(~mask_true & mask_pred)
        fn = np.sum(mask_true & ~mask_pred)

        precision = tp / (tp + fp) if (tp + fp) > 0 else 0.0
        recall = tp / (tp + fn) if (tp + fn) > 0 else 0.0
        f1 = 2 * precision * recall / (precision + recall) if (precision + recall) > 0 else 0.0
        support = np.sum(mask_true)

        report[name] = {
            'precision': precision,
            'recall': recall,
            'f1-score': f1,
            'support': int(support)
        }

    # 汇总
    report['accuracy'] = accuracy_score(y_true, y_pred)
    report['macro avg'] = {
        'precision': np.mean([report[n]['precision'] for n in target_names]),
        'recall': np.mean([report[n]['recall'] for n in target_names]),
        'f1-score': np.mean([report[n]['f1-score'] for n in target_names]),
        'support': len(y_true)
    }

    weights = np.array([report[n]['support'] for n in target_names])
    weights = weights / weights.sum()

    report['weighted avg'] = {
        'precision': np.sum([report[n]['precision'] * w for n, w in zip(target_names, weights)]),
        'recall': np.sum([report[n]['recall'] * w for n, w in zip(target_names, weights)]),
        'f1-score': np.sum([report[n]['f1-score'] * w for n, w in zip(target_names, weights)]),
        'support': len(y_true)
    }

    if output_dict:
        return report

    # 格式化输出
    lines = []
    lines.append(f"{'':>15} {'precision':>10} {'recall':>10} {'f1-score':>10} {'support':>10}")
    lines.append("")

    for name in target_names:
        r = report[name]
        lines.append(f"{name:>15} {r['precision']:>10.2f} {r['recall']:>10.2f} "
                    f"{r['f1-score']:>10.2f} {r['support']:>10}")

    lines.append("")
    lines.append(f"{'accuracy':>15} {'':>10} {'':>10} {report['accuracy']:>10.2f} {len(y_true):>10}")

    for avg_name in ['macro avg', 'weighted avg']:
        r = report[avg_name]
        lines.append(f"{avg_name:>15} {r['precision']:>10.2f} {r['recall']:>10.2f} "
                    f"{r['f1-score']:>10.2f} {r['support']:>10}")

    return "\n".join(lines)


def roc_curve(y_true: np.ndarray, y_score: np.ndarray,
              pos_label: int = 1) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """
    ROC 曲线

    Args:
        y_true: 真实标签
        y_score: 预测分数
        pos_label: 正类标签

    Returns:
        (fpr, tpr, thresholds)

    Examples:
        >>> fpr, tpr, thresholds = roc_curve(y_true, y_score)
    """
    y_true = np.asarray(y_true)
    y_score = np.asarray(y_score)

    # 二值化
    y_binary = (y_true == pos_label).astype(int)

    # 排序
    desc_indices = np.argsort(y_score)[::-1]
    y_score = y_score[desc_indices]
    y_binary = y_binary[desc_indices]

    # 唯一阈值
    distinct_indices = np.where(np.diff(y_score))[0]
    threshold_indices = np.concatenate([[0], distinct_indices + 1])

    thresholds = y_score[threshold_indices]

    # 计算 TPR 和 FPR
    tps = np.cumsum(y_binary)[threshold_indices]
    fps = threshold_indices + 1 - tps

    # 添加起点
    tps = np.concatenate([[0], tps])
    fps = np.concatenate([[0], fps])
    thresholds = np.concatenate([[thresholds[0] + 1], thresholds])

    # 归一化
    tpr = tps / tps[-1] if tps[-1] > 0 else tps
    fpr = fps / fps[-1] if fps[-1] > 0 else fps

    return fpr, tpr, thresholds


def roc_auc_score(y_true: np.ndarray, y_score: np.ndarray) -> float:
    """
    ROC 曲线下面积 (AUC)

    Args:
        y_true: 真实标签
        y_score: 预测分数

    Returns:
        AUC 值

    Examples:
        >>> auc = roc_auc_score(y_true, y_score)
    """
    fpr, tpr, _ = roc_curve(y_true, y_score)

    # 梯形积分
    auc = np.trapz(tpr, fpr)

    return auc


def precision_recall_curve(y_true: np.ndarray, y_score: np.ndarray,
                           pos_label: int = 1) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """
    精确率-召回率曲线

    Args:
        y_true: 真实标签
        y_score: 预测分数
        pos_label: 正类标签

    Returns:
        (precision, recall, thresholds)
    """
    y_true = np.asarray(y_true)
    y_score = np.asarray(y_score)

    y_binary = (y_true == pos_label).astype(int)

    desc_indices = np.argsort(y_score)[::-1]
    y_score = y_score[desc_indices]
    y_binary = y_binary[desc_indices]

    # 累计
    tps = np.cumsum(y_binary)
    fps = np.arange(1, len(y_binary) + 1) - tps

    precision = tps / (tps + fps)
    recall = tps / tps[-1] if tps[-1] > 0 else tps

    # 添加终点
    precision = np.concatenate([precision, [1.0]])
    recall = np.concatenate([recall, [0.0]])

    return precision, recall, y_score


def average_precision_score(y_true: np.ndarray, y_score: np.ndarray) -> float:
    """
    平均精确率

    Args:
        y_true: 真实标签
        y_score: 预测分数

    Returns:
        平均精确率
    """
    precision, recall, _ = precision_recall_curve(y_true, y_score)

    # 计算面积
    recall_diff = np.diff(recall)
    ap = -np.sum(recall_diff * precision[:-1])

    return ap


def log_loss(y_true: np.ndarray, y_pred: np.ndarray,
             eps: float = 1e-15) -> float:
    """
    对数损失

    Args:
        y_true: 真实标签
        y_pred: 预测概率
        eps: 小值防止 log(0)

    Returns:
        对数损失
    """
    y_true = np.asarray(y_true)
    y_pred = np.asarray(y_pred)

    y_pred = np.clip(y_pred, eps, 1 - eps)

    if y_pred.ndim == 1:
        # 二分类
        loss = -np.mean(y_true * np.log(y_pred) + (1 - y_true) * np.log(1 - y_pred))
    else:
        # 多分类
        n = len(y_true)
        loss = -np.sum(np.log(y_pred[np.arange(n), y_true.astype(int)])) / n

    return loss


def hinge_loss(y_true: np.ndarray, y_pred: np.ndarray) -> float:
    """
    铰链损失

    Args:
        y_true: 真实标签 (-1 或 1)
        y_pred: 预测值

    Returns:
        铰链损失
    """
    y_true = np.asarray(y_true)
    y_pred = np.asarray(y_pred)

    return np.mean(np.maximum(1 - y_true * y_pred, 0))


# ==================== 第二部分：回归指标 ====================

def mean_squared_error(y_true: np.ndarray, y_pred: np.ndarray,
                       squared: bool = True) -> float:
    """
    均方误差

    Args:
        y_true: 真实值
        y_pred: 预测值
        squared: 是否返回 MSE（False 返回 RMSE）

    Returns:
        MSE 或 RMSE

    Examples:
        >>> mse = mean_squared_error(y_true, y_pred)
        >>> rmse = mean_squared_error(y_true, y_pred, squared=False)
    """
    y_true = np.asarray(y_true)
    y_pred = np.asarray(y_pred)

    mse = np.mean((y_true - y_pred) ** 2)

    if squared:
        return mse
    else:
        return np.sqrt(mse)


def mean_absolute_error(y_true: np.ndarray, y_pred: np.ndarray) -> float:
    """
    平均绝对误差

    Args:
        y_true: 真实值
        y_pred: 预测值

    Returns:
        MAE
    """
    y_true = np.asarray(y_true)
    y_pred = np.asarray(y_pred)

    return np.mean(np.abs(y_true - y_pred))


def r2_score(y_true: np.ndarray, y_pred: np.ndarray) -> float:
    """
    R² 决定系数

    R² = 1 - SS_res / SS_tot

    Args:
        y_true: 真实值
        y_pred: 预测值

    Returns:
        R² 分数

    Examples:
        >>> r2 = r2_score(y_true, y_pred)
    """
    y_true = np.asarray(y_true)
    y_pred = np.asarray(y_pred)

    ss_res = np.sum((y_true - y_pred) ** 2)
    ss_tot = np.sum((y_true - np.mean(y_true)) ** 2)

    if ss_tot == 0:
        return 0.0

    return 1 - ss_res / ss_tot


def explained_variance_score(y_true: np.ndarray, y_pred: np.ndarray) -> float:
    """
    解释方差分数

    Args:
        y_true: 真实值
        y_pred: 预测值

    Returns:
        解释方差分数
    """
    y_true = np.asarray(y_true)
    y_pred = np.asarray(y_pred)

    diff = y_true - y_pred
    var_diff = np.var(diff)
    var_true = np.var(y_true)

    if var_true == 0:
        return 0.0

    return 1 - var_diff / var_true


def max_error(y_true: np.ndarray, y_pred: np.ndarray) -> float:
    """
    最大误差

    Args:
        y_true: 真实值
        y_pred: 预测值

    Returns:
        最大误差
    """
    y_true = np.asarray(y_true)
    y_pred = np.asarray(y_pred)

    return np.max(np.abs(y_true - y_pred))


def mean_absolute_percentage_error(y_true: np.ndarray, y_pred: np.ndarray) -> float:
    """
    平均绝对百分比误差 (MAPE)

    Args:
        y_true: 真实值
        y_pred: 预测值

    Returns:
        MAPE
    """
    y_true = np.asarray(y_true)
    y_pred = np.asarray(y_pred)

    epsilon = 1e-10
    return np.mean(np.abs((y_true - y_pred) / (y_true + epsilon))) * 100


def median_absolute_error(y_true: np.ndarray, y_pred: np.ndarray) -> float:
    """
    中位绝对误差

    Args:
        y_true: 真实值
        y_pred: 预测值

    Returns:
        中位绝对误差
    """
    y_true = np.asarray(y_true)
    y_pred = np.asarray(y_pred)

    return np.median(np.abs(y_true - y_pred))


# ==================== 第三部分：聚类指标 ====================

def silhouette_score(X: np.ndarray, labels: np.ndarray,
                     metric: str = 'euclidean') -> float:
    """
    轮廓系数

    衡量聚类质量，范围 [-1, 1]，越高越好。

    Args:
        X: 特征矩阵
        labels: 聚类标签
        metric: 距离度量

    Returns:
        轮廓系数

    Examples:
        >>> score = silhouette_score(X, labels)
    """
    X = np.asarray(X)
    labels = np.asarray(labels)

    n = len(X)
    unique_labels = np.unique(labels)

    if len(unique_labels) < 2:
        return 0.0

    # 计算距离矩阵
    distances = _compute_distances(X, metric)

    silhouettes = np.zeros(n)

    for i in range(n):
        cluster_i = labels[i]
        same_cluster = labels == cluster_i

        # a: 同簇平均距离
        if np.sum(same_cluster) > 1:
            a = np.mean(distances[i, same_cluster & (np.arange(n) != i)])
        else:
            a = 0

        # b: 最近其他簇的平均距离
        b = np.inf
        for c in unique_labels:
            if c != cluster_i:
                other_cluster = labels == c
                if np.sum(other_cluster) > 0:
                    b_c = np.mean(distances[i, other_cluster])
                    b = min(b, b_c)

        if b == np.inf:
            b = 0

        if max(a, b) > 0:
            silhouettes[i] = (b - a) / max(a, b)
        else:
            silhouettes[i] = 0

    return np.mean(silhouettes)


def silhouette_samples(X: np.ndarray, labels: np.ndarray,
                       metric: str = 'euclidean') -> np.ndarray:
    """
    各样本的轮廓系数

    Args:
        X: 特征矩阵
        labels: 聚类标签
        metric: 距离度量

    Returns:
        各样本的轮廓系数
    """
    X = np.asarray(X)
    labels = np.asarray(labels)

    n = len(X)
    unique_labels = np.unique(labels)

    distances = _compute_distances(X, metric)
    silhouettes = np.zeros(n)

    for i in range(n):
        cluster_i = labels[i]
        same_cluster = labels == cluster_i

        if np.sum(same_cluster) > 1:
            a = np.mean(distances[i, same_cluster & (np.arange(n) != i)])
        else:
            a = 0

        b = np.inf
        for c in unique_labels:
            if c != cluster_i:
                other_cluster = labels == c
                if np.sum(other_cluster) > 0:
                    b_c = np.mean(distances[i, other_cluster])
                    b = min(b, b_c)

        if b == np.inf:
            b = 0

        if max(a, b) > 0:
            silhouettes[i] = (b - a) / max(a, b)

    return silhouettes


def calinski_harabasz_score(X: np.ndarray, labels: np.ndarray) -> float:
    """
    Calinski-Harabasz 指数

    又称方差比准则，值越高越好。

    Args:
        X: 特征矩阵
        labels: 聚类标签

    Returns:
        Calinski-Harabasz 指数
    """
    X = np.asarray(X)
    labels = np.asarray(labels)

    n, p = X.shape
    unique_labels = np.unique(labels)
    k = len(unique_labels)

    if k < 2:
        return 0.0

    # 总体中心
    overall_mean = np.mean(X, axis=0)

    # 组间散度
    bgss = 0
    for c in unique_labels:
        mask = labels == c
        n_c = np.sum(mask)
        cluster_mean = np.mean(X[mask], axis=0)
        bgss += n_c * np.sum((cluster_mean - overall_mean) ** 2)

    # 组内散度
    wgss = 0
    for c in unique_labels:
        mask = labels == c
        cluster_mean = np.mean(X[mask], axis=0)
        wgss += np.sum((X[mask] - cluster_mean) ** 2)

    if wgss == 0:
        return 0.0

    return (bgss / (k - 1)) / (wgss / (n - k))


def davies_bouldin_score(X: np.ndarray, labels: np.ndarray) -> float:
    """
    Davies-Bouldin 指数

    簇内离散度与簇间距离之比，值越低越好。

    Args:
        X: 特征矩阵
        labels: 聚类标签

    Returns:
        Davies-Bouldin 指数
    """
    X = np.asarray(X)
    labels = np.asarray(labels)

    unique_labels = np.unique(labels)
    k = len(unique_labels)

    if k < 2:
        return 0.0

    # 计算簇中心和簇内散度
    centroids = np.zeros((k, X.shape[1]))
    dispersions = np.zeros(k)

    for i, c in enumerate(unique_labels):
        mask = labels == c
        centroids[i] = np.mean(X[mask], axis=0)
        dispersions[i] = np.mean(np.sqrt(np.sum((X[mask] - centroids[i]) ** 2, axis=1)))

    # 计算 Davies-Bouldin 指数
    db = 0
    for i in range(k):
        max_ratio = 0
        for j in range(k):
            if i != j:
                centroid_dist = np.sqrt(np.sum((centroids[i] - centroids[j]) ** 2))
                if centroid_dist > 0:
                    ratio = (dispersions[i] + dispersions[j]) / centroid_dist
                    max_ratio = max(max_ratio, ratio)
        db += max_ratio

    return db / k


def adjusted_rand_score(labels_true: np.ndarray, labels_pred: np.ndarray) -> float:
    """
    调整兰德指数

    衡量两个聚类结果的相似度，范围 [-1, 1]。

    Args:
        labels_true: 真实标签
        labels_pred: 预测标签

    Returns:
        调整兰德指数
    """
    labels_true = np.asarray(labels_true)
    labels_pred = np.asarray(labels_pred)

    n = len(labels_true)

    # 构建列联表
    classes = np.unique(labels_true)
    clusters = np.unique(labels_pred)

    contingency = np.zeros((len(classes), len(clusters)), dtype=int)

    for i, c in enumerate(classes):
        for j, k in enumerate(clusters):
            contingency[i, j] = np.sum((labels_true == c) & (labels_pred == k))

    # 计算各项
    sum_comb_c = sum([_comb2(n_c) for n_c in contingency.sum(axis=1)])
    sum_comb_k = sum([_comb2(n_k) for n_k in contingency.sum(axis=0)])
    sum_comb = sum([_comb2(n_ij) for n_ij in contingency.flatten()])

    expected = sum_comb_c * sum_comb_k / _comb2(n) if _comb2(n) > 0 else 0
    max_index = (sum_comb_c + sum_comb_k) / 2

    if max_index == expected:
        return 1.0

    return (sum_comb - expected) / (max_index - expected)


def normalized_mutual_info_score(labels_true: np.ndarray,
                                  labels_pred: np.ndarray) -> float:
    """
    归一化互信息

    Args:
        labels_true: 真实标签
        labels_pred: 预测标签

    Returns:
        归一化互信息
    """
    labels_true = np.asarray(labels_true)
    labels_pred = np.asarray(labels_pred)

    n = len(labels_true)

    # 熵
    H_true = _entropy(labels_true)
    H_pred = _entropy(labels_pred)

    # 互信息
    mi = 0
    classes = np.unique(labels_true)
    clusters = np.unique(labels_pred)

    for c in classes:
        for k in clusters:
            p_ck = np.sum((labels_true == c) & (labels_pred == k)) / n
            p_c = np.sum(labels_true == c) / n
            p_k = np.sum(labels_pred == k) / n

            if p_ck > 0 and p_c > 0 and p_k > 0:
                mi += p_ck * np.log(p_ck / (p_c * p_k))

    # 归一化
    if H_true + H_pred == 0:
        return 0.0

    return 2 * mi / (H_true + H_pred)


# ==================== 辅助函数 ====================

def _compute_distances(X: np.ndarray, metric: str = 'euclidean') -> np.ndarray:
    """计算距离矩阵"""
    n = X.shape[0]

    if metric == 'euclidean':
        XX = np.sum(X ** 2, axis=1, keepdims=True)
        distances = np.sqrt(np.maximum(XX + XX.T - 2 * X @ X.T, 0))
    elif metric == 'manhattan':
        distances = np.zeros((n, n))
        for i in range(n):
            distances[i] = np.sum(np.abs(X - X[i]), axis=1)
    else:
        distances = np.zeros((n, n))
        for i in range(n):
            for j in range(n):
                distances[i, j] = np.sqrt(np.sum((X[i] - X[j]) ** 2))

    return distances


def _comb2(n: int) -> int:
    """计算 C(n, 2)"""
    return n * (n - 1) // 2


def _entropy(labels: np.ndarray) -> float:
    """计算熵"""
    n = len(labels)
    _, counts = np.unique(labels, return_counts=True)
    probs = counts / n
    return -np.sum(probs * np.log(probs + 1e-10))


# ==================== 导出 ====================

__all__ = [
    # 分类指标
    'accuracy_score', 'precision_score', 'recall_score', 'f1_score', 'fbeta_score',
    'confusion_matrix', 'classification_report',
    'roc_curve', 'roc_auc_score', 'precision_recall_curve', 'average_precision_score',
    'log_loss', 'hinge_loss',

    # 回归指标
    'mean_squared_error', 'mean_absolute_error', 'r2_score',
    'explained_variance_score', 'max_error',
    'mean_absolute_percentage_error', 'median_absolute_error',

    # 聚类指标
    'silhouette_score', 'silhouette_samples',
    'calinski_harabasz_score', 'davies_bouldin_score',
    'adjusted_rand_score', 'normalized_mutual_info_score',
]
