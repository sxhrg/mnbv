"""
HaLa 机器学习模块

提供分类、回归、聚类、降维、模型评估等机器学习功能。
对标 MATLAB Machine Learning Toolbox 和 scikit-learn。

所有实现均使用纯 numpy 从底层实现，无外部依赖。

模块结构：
- supervised: 监督学习算法（分类、回归）
- unsupervised: 无监督学习算法（聚类、降维）
- ensemble: 集成学习方法
- preprocessing: 数据预处理
- metrics: 评估指标
- model_selection: 模型选择与验证
"""

# ==================== 监督学习 ====================
from hala.ml.supervised import (
    ClassificationResult,
    RegressionResult,
    # 线性回归
    LinearRegression,
    Ridge,
    Lasso,
    ElasticNet,
    # 逻辑回归
    LogisticRegression,
    # 决策树
    DecisionTreeClassifier,
    DecisionTreeRegressor,
    # 近邻
    KNeighborsClassifier,
    KNeighborsRegressor,
    # 朴素贝叶斯
    GaussianNB,
    MultinomialNB,
    BernoulliNB,
    # SVM
    LinearSVC,
    LinearSVR,
    SVC,
    SVR,
    # 感知机
    Perceptron,
)

# ==================== 无监督学习 ====================
from hala.ml.unsupervised import (
    # K-Means 聚类
    KMeans,
    MiniBatchKMeans,
    # 层次聚类
    AgglomerativeClustering,
    # 密度聚类
    DBSCAN,
    # 高斯混合模型
    GaussianMixture,
    # PCA 降维
    PCA,
    IncrementalPCA,
    KernelPCA,
    # ICA
    FastICA,
    # t-SNE
    TSNE,
)

# ==================== 集成学习 ====================
from hala.ml.ensemble import (
    # Bagging
    BaggingClassifier,
    BaggingRegressor,
    # 随机森林
    RandomForestClassifier,
    RandomForestRegressor,
    # AdaBoost
    AdaBoostClassifier,
    AdaBoostRegressor,
    # 梯度提升
    GradientBoostingClassifier,
    GradientBoostingRegressor,
    XGBoostClassifier,
    XGBoostRegressor,
    # 投票/堆叠
    VotingClassifier,
    StackingClassifier,
)

# ==================== 数据预处理 ====================
from hala.ml.preprocessing import (
    # 缩放器
    StandardScaler,
    MinMaxScaler,
    MaxAbsScaler,
    RobustScaler,
    Normalizer,
    # 编码器
    LabelEncoder,
    OneHotEncoder,
    OrdinalEncoder,
    LabelBinarizer,
    # 缺失值处理
    SimpleImputer,
    KNNImputer,
    # 特征变换
    PolynomialFeatures,
    Binarizer,
    FunctionTransformer,
    PowerTransformer,
    QuantileTransformer,
    # 特征选择
    VarianceThreshold,
    SelectKBest,
    f_classif,
    f_regression,
    mutual_info_classif,
)

# ==================== 评估指标 ====================
from hala.ml.metrics import (
    # 分类指标
    accuracy_score,
    precision_score,
    recall_score,
    f1_score,
    fbeta_score,
    confusion_matrix,
    classification_report,
    roc_curve,
    roc_auc_score,
    precision_recall_curve,
    average_precision_score,
    log_loss,
    hinge_loss,
    # 回归指标
    mean_squared_error,
    mean_absolute_error,
    r2_score,
    explained_variance_score,
    max_error,
    mean_absolute_percentage_error,
    median_absolute_error,
    # 聚类指标
    silhouette_score,
    silhouette_samples,
    calinski_harabasz_score,
    davies_bouldin_score,
    adjusted_rand_score,
    normalized_mutual_info_score,
)

# ==================== 模型选择 ====================
from hala.ml.model_selection import (
    # 数据划分
    train_test_split,
    KFold,
    StratifiedKFold,
    LeaveOneOut,
    TimeSeriesSplit,
    ShuffleSplit,
    RepeatedKFold,
    GroupKFold,
    # 交叉验证
    cross_val_score,
    cross_val_predict,
    # 超参数搜索
    GridSearchCV,
    RandomizedSearchCV,
    # 学习曲线
    learning_curve,
    validation_curve,
    # 参数分布
    ParameterSampler,
    uniform,
    loguniform,
    randint,
)


__all__ = [
    # ========== 监督学习 ==========
    "ClassificationResult", "RegressionResult",
    # 线性模型
    "LinearRegression", "Ridge", "Lasso", "ElasticNet",
    "LogisticRegression",
    # 决策树
    "DecisionTreeClassifier", "DecisionTreeRegressor",
    # 近邻
    "KNeighborsClassifier", "KNeighborsRegressor",
    # 朴素贝叶斯
    "GaussianNB", "MultinomialNB", "BernoulliNB",
    # SVM
    "LinearSVC", "LinearSVR", "SVC", "SVR",
    # 感知机
    "Perceptron",

    # ========== 无监督学习 ==========
    # 聚类
    "KMeans", "MiniBatchKMeans",
    "AgglomerativeClustering",
    "DBSCAN",
    "GaussianMixture",
    # 降维
    "PCA", "IncrementalPCA", "KernelPCA",
    "FastICA",
    "TSNE",

    # ========== 集成学习 ==========
    # Bagging
    "BaggingClassifier", "BaggingRegressor",
    # 随机森林
    "RandomForestClassifier", "RandomForestRegressor",
    # AdaBoost
    "AdaBoostClassifier", "AdaBoostRegressor",
    # 梯度提升
    "GradientBoostingClassifier", "GradientBoostingRegressor",
    "XGBoostClassifier", "XGBoostRegressor",
    # 投票/堆叠
    "VotingClassifier", "StackingClassifier",

    # ========== 预处理 ==========
    # 缩放
    "StandardScaler", "MinMaxScaler", "MaxAbsScaler",
    "RobustScaler", "Normalizer",
    # 编码
    "LabelEncoder", "OneHotEncoder", "OrdinalEncoder", "LabelBinarizer",
    # 缺失值
    "SimpleImputer", "KNNImputer",
    # 特征变换
    "PolynomialFeatures", "Binarizer", "FunctionTransformer",
    "PowerTransformer", "QuantileTransformer",
    # 特征选择
    "VarianceThreshold", "SelectKBest",
    "f_classif", "f_regression", "mutual_info_classif",

    # ========== 评估指标 ==========
    # 分类
    "accuracy_score", "precision_score", "recall_score",
    "f1_score", "fbeta_score",
    "confusion_matrix", "classification_report",
    "roc_curve", "roc_auc_score",
    "precision_recall_curve", "average_precision_score",
    "log_loss", "hinge_loss",
    # 回归
    "mean_squared_error", "mean_absolute_error", "r2_score",
    "explained_variance_score", "max_error",
    "mean_absolute_percentage_error", "median_absolute_error",
    # 聚类
    "silhouette_score", "silhouette_samples",
    "calinski_harabasz_score", "davies_bouldin_score",
    "adjusted_rand_score", "normalized_mutual_info_score",

    # ========== 模型选择 ==========
    # 数据划分
    "train_test_split",
    "KFold", "StratifiedKFold", "LeaveOneOut",
    "TimeSeriesSplit", "ShuffleSplit", "RepeatedKFold", "GroupKFold",
    # 交叉验证
    "cross_val_score", "cross_val_predict",
    # 超参数搜索
    "GridSearchCV", "RandomizedSearchCV",
    # 学习曲线
    "learning_curve", "validation_curve",
    # 参数分布
    "ParameterSampler", "uniform", "loguniform", "randint",
]

# ==================== C-accelerated forwarding ====================
# Monkey-patch .fit / .predict on classes that have C implementations.
# If the C library is unavailable the original pure-Python methods are
# kept untouched — zero behaviour change.

def _patch_ml_classes():
    """Install C-accelerated methods when libhala is available."""
    import numpy as np
    try:
        from hala.backends._clib import get_lib
        from hala.backends._array import as_double_p, as_int_p, out_double, out_int
    except ImportError:
        return

    lib = get_lib()
    if lib is None:
        return

    # ---- KMeans.fit ------------------------------------------------
    _kmeans_fit_py = KMeans.fit

    def _kmeans_fit_c(self, X):
        try:
            X = np.asarray(X, dtype=float)
            n, d = X.shape
            src_p, src = as_double_p(X.ravel())
            lbl_p, labels = out_int(n)
            ctr_p, centers = out_double(self.n_clusters * d)
            lib.hala_ml_kmeans(src_p, lbl_p, ctr_p, n, d,
                               self.n_clusters, self.max_iter)
            self.cluster_centers_ = centers.reshape(self.n_clusters, d)
            self.labels_ = labels
            self.inertia_ = float(np.sum(
                np.sum((X - self.cluster_centers_[labels]) ** 2, axis=1)))
            self.n_iter_ = self.max_iter
            return self
        except Exception:
            return _kmeans_fit_py(self, X)

    KMeans.fit = _kmeans_fit_c

    # ---- KNeighborsClassifier.predict ------------------------------
    _knn_predict_py = KNeighborsClassifier.predict

    def _knn_predict_c(self, X):
        try:
            X = np.asarray(X, dtype=float)
            if X.ndim == 1:
                X = X.reshape(1, -1)
            n_test = X.shape[0]
            n_train, d = self.X_train.shape
            train_p, _ = as_double_p(self.X_train.ravel())
            train_lbl_p, _ = as_int_p(self.y_train.astype(np.int32))
            query_p, _ = as_double_p(X.ravel())
            out_lbl_p, out_labels = out_int(n_test)
            lib.hala_ml_knn_classify(train_p, train_lbl_p, n_train,
                                     query_p, out_lbl_p, n_test,
                                     d, self.n_neighbors)
            return out_labels
        except Exception:
            return _knn_predict_py(self, X)

    KNeighborsClassifier.predict = _knn_predict_c

    # ---- LinearRegression.fit --------------------------------------
    _linreg_fit_py = LinearRegression.fit

    def _linreg_fit_c(self, X, y):
        try:
            X = np.asarray(X, dtype=float)
            y = np.asarray(y, dtype=float)
            if getattr(self, "solver", "normal") != "normal":
                return _linreg_fit_py(self, X, y)
            if X.ndim == 1:
                X = X.reshape(-1, 1)
            n, p = X.shape
            # C function solves with intercept baked in via design matrix
            if self.fit_intercept:
                Xa = np.column_stack([np.ones(n), X])
                p_full = p + 1
            else:
                Xa = X
                p_full = p
            src_p, _ = as_double_p(Xa.ravel())
            y_p, _ = as_double_p(y)
            beta_p, beta = out_double(p_full)
            lib.hala_ml_linear_regression(src_p, y_p, beta_p, n, p_full)
            if self.fit_intercept:
                self.intercept_ = beta[0]
                self.coef_ = beta[1:]
            else:
                self.intercept_ = 0.0
                self.coef_ = beta
            self.fit_report_ = None
            self.training_backend_ = "c_legacy"
            return self
        except Exception:
            return _linreg_fit_py(self, X, y)

    LinearRegression.fit = _linreg_fit_c

    # ---- LogisticRegression.fit ------------------------------------
    _logreg_fit_py = LogisticRegression.fit

    def _logreg_fit_c(self, X, y):
        try:
            X = np.asarray(X, dtype=float)
            y = np.asarray(y)
            if getattr(self, "solver", None) == "autodiff":
                return _logreg_fit_py(self, X, y)
            if X.ndim == 1:
                X = X.reshape(-1, 1)
            n, p = X.shape
            classes = np.unique(y)
            self.classes_ = classes
            if len(classes) != 2:
                # C path only handles binary; fall back for multiclass
                return _logreg_fit_py(self, X, y)
            y_bin = (y == classes[1]).astype(np.int32)
            if self.fit_intercept:
                Xa = np.column_stack([np.ones(n), X])
                p_full = p + 1
            else:
                Xa = X
                p_full = p
            src_p, _ = as_double_p(Xa.ravel())
            lbl_p, _ = as_int_p(y_bin)
            beta_p, beta = out_double(p_full)
            lr = 1.0 / max(self.C, 1e-12)
            lib.hala_ml_logistic_regression(src_p, lbl_p, beta_p,
                                            n, p_full, lr, self.max_iter)
            if self.fit_intercept:
                self.intercept_ = np.array([beta[0]])
                self.coef_ = beta[1:].reshape(1, -1)
            else:
                self.intercept_ = np.array([0.0])
                self.coef_ = beta.reshape(1, -1)
            self.fit_report_ = None
            self.training_backend_ = "c_legacy"
            return self
        except Exception:
            return _logreg_fit_py(self, X, y)

    LogisticRegression.fit = _logreg_fit_c

    # ---- PCA.fit ---------------------------------------------------
    _pca_fit_py = PCA.fit

    def _pca_fit_c(self, X):
        try:
            X = np.asarray(X, dtype=float)
            n, p = X.shape
            self.n_features_ = p
            k = self.n_components if self.n_components is not None else min(n, p)
            self.n_components = k
            self.mean_ = np.mean(X, axis=0)
            Xc = (X - self.mean_)
            src_p, _ = as_double_p(Xc.ravel())
            comp_p, components = out_double(k * p)
            var_p, explained = out_double(k)
            lib.hala_ml_pca(src_p, comp_p, var_p, n, p, k)
            self.components_ = components.reshape(k, p)
            self.explained_variance_ = explained
            total_var = np.sum(np.linalg.svd(Xc, compute_uv=False) ** 2) / (n - 1)
            self.explained_variance_ratio_ = self.explained_variance_ / total_var
            self.singular_values_ = np.sqrt(self.explained_variance_ * (n - 1))
            return self
        except Exception:
            return _pca_fit_py(self, X)

    PCA.fit = _pca_fit_c

    # ---- DBSCAN.fit ------------------------------------------------
    _dbscan_fit_py = DBSCAN.fit

    def _dbscan_fit_c(self, X):
        try:
            X = np.asarray(X, dtype=float)
            n, d = X.shape
            src_p, _ = as_double_p(X.ravel())
            lbl_p, labels = out_int(n)
            lib.hala_ml_dbscan(src_p, lbl_p, n, d,
                               self.eps, self.min_samples)
            self.labels_ = labels
            core_mask = labels >= 0
            self.core_sample_indices_ = np.where(core_mask)[0]
            return self
        except Exception:
            return _dbscan_fit_py(self, X)

    DBSCAN.fit = _dbscan_fit_c

try:
    _patch_ml_classes()
except Exception:
    pass

from hala.ml.autodiff import (
    HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET,
    HALA_ML_AUTODIFF_BACKPROPAGATION_TRACE_ASSET,
    HALA_ML_AUTODIFF_COMPUTATION_GRAPH_SNAPSHOT_ASSET,
    HALA_ML_AUTODIFF_DATA_INGRESS_SAMPLE_ASSET,
    HALA_ML_AUTODIFF_DERIVATIVE_CONSISTENCY_REPORT_ASSET,
    HALA_ML_AUTODIFF_EXPERIMENT_BOUNDARY_SAMPLE_ASSET,
    HALA_ML_AUTODIFF_FOUNDATION_DOC_ASSET,
    HALA_ML_AUTODIFF_FOUNDATION_PACKET,
    HALA_ML_AUTODIFF_FOUNDATION_PACKET_ASSET,
    HALA_ML_AUTODIFF_GRADIENT_OBJECT_ASSET,
    HALA_ML_AUTODIFF_HARDWARE_PROFILE_ASSET,
    HALA_ML_AUTODIFF_LEGACY_FOUNDATION_ASSET,
    HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION,
    HALA_ML_AUTODIFF_OBJECT_VERSION_TAG,
    HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET,
    HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET,
    HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET,
    AutodiffAcceptanceGate,
    AutodiffAcceptanceCase,
    AutodiffAcceptanceEvaluation,
    AutodiffAcceptanceSamplePacket,
    AutodiffAssetConsistencyReport,
    AutodiffAssetPack,
    AutodiffBackpropagationTrace,
    AutodiffBinaryLogisticRegressionFitReport,
    AutodiffBinaryLogisticRegressionFitResult,
    AutodiffBinaryLogisticRegressionModel,
    AutodiffBinaryLogisticRegressionTrainConfig,
    AutodiffMulticlassLogisticRegressionFitReport,
    AutodiffMulticlassLogisticRegressionFitResult,
    AutodiffMulticlassLogisticRegressionModel,
    AutodiffMulticlassLogisticRegressionTrainConfig,
    AutodiffCapabilityContract,
    AutodiffCommitmentLevel,
    AutodiffComputationGraphSnapshot,
    AutodiffDerivativeConsistencyReport,
    AutodiffExternalBridgePlan,
    AutodiffFormalObject,
    AutodiffFormalObjectAsset,
    AutodiffFoundationPacket,
    AutodiffGateDimension,
    AutodiffGradientObject,
    AutodiffHardwareLanePromotion,
    AutodiffHardwarePromotionEvaluation,
    AutodiffIntegrationEntry,
    AutodiffLinearRegressionFitReport,
    AutodiffLinearRegressionFitResult,
    AutodiffLinearRegressionModel,
    AutodiffLinearRegressionTrainConfig,
    AutodiffPromotionRule,
    AutodiffRelationshipContract,
    AutodiffRoleContract,
    AutodiffSharedFoundationReusePoint,
    AutodiffStage,
    AutodiffTensor,
    AutodiffTemplateAsset,
    AutodiffWorkflowContract,
    AutodiffWorkspaceEntry,
    AutodiffWorkspaceRoute,
    hala_ml_autodiff_acceptance_case_find,
    hala_ml_autodiff_acceptance_evaluation,
    hala_ml_autodiff_acceptance_sample_packet,
    hala_ml_autodiff_acceptance_sample_packets,
    hala_ml_autodiff_acceptance_gates,
    hala_ml_autodiff_acceptance_gate_find,
    hala_ml_autodiff_acceptance_cases,
    hala_ml_autodiff_asset_bundle,
    hala_ml_autodiff_asset_consistency_report,
    hala_ml_autodiff_asset_json,
    hala_ml_autodiff_asset_pack_find,
    hala_ml_autodiff_asset_packs,
    hala_ml_autodiff_backpropagation_trace,
    hala_ml_autodiff_binary_logistic_reg_fit,
    hala_ml_autodiff_capability_contracts,
    hala_ml_autodiff_computation_graph_snapshot,
    hala_ml_autodiff_data_ingress_sample_packet,
    hala_ml_autodiff_derivative_consistency_report,
    hala_ml_autodiff_documentation_assets,
    hala_ml_autodiff_experiment_boundary_sample_packet,
    hala_ml_autodiff_external_bridge_plan,
    hala_ml_autodiff_formal_object_find,
    hala_ml_autodiff_formal_object_asset,
    hala_ml_autodiff_formal_object_assets,
    hala_ml_autodiff_formal_objects,
    hala_ml_autodiff_foundation_packet,
    hala_ml_autodiff_gradient_object,
    hala_ml_autodiff_hardware_evaluation_lanes,
    hala_ml_autodiff_hardware_lane_promotion_find,
    hala_ml_autodiff_hardware_lane_promotions,
    hala_ml_autodiff_hardware_promotion_evaluation,
    hala_ml_autodiff_integration_entries,
    hala_ml_autodiff_integration_entry_find,
    hala_ml_autodiff_integration_targets,
    hala_ml_autodiff_internal_validation_capabilities,
    hala_ml_autodiff_capability_contract_find,
    hala_ml_autodiff_linear_reg_fit,
    hala_ml_autodiff_multiclass_logistic_reg_fit,
    hala_ml_autodiff_pack_to_json,
    hala_ml_autodiff_promotion_rule_find,
    hala_ml_autodiff_promotion_rules,
    hala_ml_autodiff_public_capabilities,
    hala_ml_autodiff_refresh_assets,
    hala_ml_autodiff_reference_profiles,
    hala_ml_autodiff_relationship_contract_find,
    hala_ml_autodiff_relationship_contracts,
    hala_ml_autodiff_research_reproduction_sample_packet,
    hala_ml_autodiff_runtime_alignment,
    hala_ml_autodiff_role_contract_find,
    hala_ml_autodiff_role_contracts,
    hala_ml_autodiff_sgd_step,
    hala_ml_autodiff_surface_packet,
    hala_ml_autodiff_shared_foundation_alignment,
    hala_ml_autodiff_shared_foundation_reuse_point_find,
    hala_ml_autodiff_shared_foundation_reuse_points,
    hala_ml_autodiff_stage_exit_criteria,
    hala_ml_autodiff_template_asset_find,
    hala_ml_autodiff_template_assets,
    hala_ml_autodiff_teaching_sample_packet,
    hala_ml_autodiff_training_sample_packet,
    hala_ml_autodiff_tensor,
    hala_ml_autodiff_tensor_scalar,
    hala_ml_autodiff_workflow_contract_find,
    hala_ml_autodiff_workflow_contracts,
    hala_ml_autodiff_write_asset,
    hala_ml_autodiff_workspace_entry,
    hala_ml_autodiff_workspace_route_find,
    hala_ml_autodiff_workspace_routes,
)

__all__.extend([
    "HALA_ML_AUTODIFF_ACCEPTANCE_EVALUATION_ASSET",
    "HALA_ML_AUTODIFF_BACKPROPAGATION_TRACE_ASSET",
    "HALA_ML_AUTODIFF_COMPUTATION_GRAPH_SNAPSHOT_ASSET",
    "HALA_ML_AUTODIFF_DATA_INGRESS_SAMPLE_ASSET",
    "HALA_ML_AUTODIFF_DERIVATIVE_CONSISTENCY_REPORT_ASSET",
    "HALA_ML_AUTODIFF_EXPERIMENT_BOUNDARY_SAMPLE_ASSET",
    "HALA_ML_AUTODIFF_FOUNDATION_DOC_ASSET",
    "HALA_ML_AUTODIFF_FOUNDATION_PACKET",
    "HALA_ML_AUTODIFF_FOUNDATION_PACKET_ASSET",
    "HALA_ML_AUTODIFF_GRADIENT_OBJECT_ASSET",
    "HALA_ML_AUTODIFF_HARDWARE_PROFILE_ASSET",
    "HALA_ML_AUTODIFF_LEGACY_FOUNDATION_ASSET",
    "HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION",
    "HALA_ML_AUTODIFF_OBJECT_VERSION_TAG",
    "HALA_ML_AUTODIFF_RESEARCH_SAMPLE_ASSET",
    "HALA_ML_AUTODIFF_TEACHING_SAMPLE_ASSET",
    "HALA_ML_AUTODIFF_WORKSPACE_ENTRY_ASSET",
    "AutodiffAcceptanceGate",
    "AutodiffAcceptanceCase",
    "AutodiffAcceptanceEvaluation",
    "AutodiffAcceptanceSamplePacket",
    "AutodiffAssetConsistencyReport",
    "AutodiffAssetPack",
    "AutodiffBackpropagationTrace",
    "AutodiffBinaryLogisticRegressionFitReport",
    "AutodiffBinaryLogisticRegressionFitResult",
    "AutodiffBinaryLogisticRegressionModel",
    "AutodiffBinaryLogisticRegressionTrainConfig",
    "AutodiffMulticlassLogisticRegressionFitReport",
    "AutodiffMulticlassLogisticRegressionFitResult",
    "AutodiffMulticlassLogisticRegressionModel",
    "AutodiffMulticlassLogisticRegressionTrainConfig",
    "AutodiffCapabilityContract",
    "AutodiffCommitmentLevel",
    "AutodiffComputationGraphSnapshot",
    "AutodiffDerivativeConsistencyReport",
    "AutodiffExternalBridgePlan",
    "AutodiffFormalObject",
    "AutodiffFormalObjectAsset",
    "AutodiffFoundationPacket",
    "AutodiffGateDimension",
    "AutodiffGradientObject",
    "AutodiffHardwareLanePromotion",
    "AutodiffHardwarePromotionEvaluation",
    "AutodiffIntegrationEntry",
    "AutodiffLinearRegressionFitReport",
    "AutodiffLinearRegressionFitResult",
    "AutodiffLinearRegressionModel",
    "AutodiffLinearRegressionTrainConfig",
    "AutodiffPromotionRule",
    "AutodiffRelationshipContract",
    "AutodiffRoleContract",
    "AutodiffSharedFoundationReusePoint",
    "AutodiffStage",
    "AutodiffTensor",
    "AutodiffTemplateAsset",
    "AutodiffWorkflowContract",
    "AutodiffWorkspaceEntry",
    "AutodiffWorkspaceRoute",
    "hala_ml_autodiff_acceptance_case_find",
    "hala_ml_autodiff_acceptance_evaluation",
    "hala_ml_autodiff_acceptance_sample_packet",
    "hala_ml_autodiff_acceptance_sample_packets",
    "hala_ml_autodiff_acceptance_gates",
    "hala_ml_autodiff_acceptance_gate_find",
    "hala_ml_autodiff_acceptance_cases",
    "hala_ml_autodiff_asset_bundle",
    "hala_ml_autodiff_asset_consistency_report",
    "hala_ml_autodiff_asset_json",
    "hala_ml_autodiff_asset_pack_find",
    "hala_ml_autodiff_asset_packs",
    "hala_ml_autodiff_backpropagation_trace",
    "hala_ml_autodiff_binary_logistic_reg_fit",
    "hala_ml_autodiff_capability_contracts",
    "hala_ml_autodiff_computation_graph_snapshot",
    "hala_ml_autodiff_data_ingress_sample_packet",
    "hala_ml_autodiff_derivative_consistency_report",
    "hala_ml_autodiff_documentation_assets",
    "hala_ml_autodiff_experiment_boundary_sample_packet",
    "hala_ml_autodiff_external_bridge_plan",
    "hala_ml_autodiff_formal_object_asset",
    "hala_ml_autodiff_formal_object_assets",
    "hala_ml_autodiff_formal_objects",
    "hala_ml_autodiff_foundation_packet",
    "hala_ml_autodiff_gradient_object",
    "hala_ml_autodiff_hardware_evaluation_lanes",
    "hala_ml_autodiff_hardware_lane_promotion_find",
    "hala_ml_autodiff_hardware_lane_promotions",
    "hala_ml_autodiff_hardware_promotion_evaluation",
    "hala_ml_autodiff_integration_entries",
    "hala_ml_autodiff_integration_entry_find",
    "hala_ml_autodiff_integration_targets",
    "hala_ml_autodiff_internal_validation_capabilities",
    "hala_ml_autodiff_capability_contract_find",
    "hala_ml_autodiff_linear_reg_fit",
    "hala_ml_autodiff_multiclass_logistic_reg_fit",
    "hala_ml_autodiff_pack_to_json",
    "hala_ml_autodiff_promotion_rule_find",
    "hala_ml_autodiff_promotion_rules",
    "hala_ml_autodiff_public_capabilities",
    "hala_ml_autodiff_refresh_assets",
    "hala_ml_autodiff_reference_profiles",
    "hala_ml_autodiff_relationship_contract_find",
    "hala_ml_autodiff_relationship_contracts",
    "hala_ml_autodiff_research_reproduction_sample_packet",
    "hala_ml_autodiff_runtime_alignment",
    "hala_ml_autodiff_role_contract_find",
    "hala_ml_autodiff_role_contracts",
    "hala_ml_autodiff_sgd_step",
    "hala_ml_autodiff_surface_packet",
    "hala_ml_autodiff_shared_foundation_alignment",
    "hala_ml_autodiff_shared_foundation_reuse_point_find",
    "hala_ml_autodiff_shared_foundation_reuse_points",
    "hala_ml_autodiff_stage_exit_criteria",
    "hala_ml_autodiff_formal_object_find",
    "hala_ml_autodiff_template_asset_find",
    "hala_ml_autodiff_template_assets",
    "hala_ml_autodiff_teaching_sample_packet",
    "hala_ml_autodiff_training_sample_packet",
    "hala_ml_autodiff_tensor",
    "hala_ml_autodiff_tensor_scalar",
    "hala_ml_autodiff_workflow_contract_find",
    "hala_ml_autodiff_workflow_contracts",
    "hala_ml_autodiff_write_asset",
    "hala_ml_autodiff_workspace_entry",
    "hala_ml_autodiff_workspace_route_find",
    "hala_ml_autodiff_workspace_routes",
])
