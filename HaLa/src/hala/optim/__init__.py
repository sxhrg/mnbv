"""Unified optimization facade.

Core optimization APIs are standardized on ``hala.numeric.optimize``.
Specialized toolboxes that still add unique value remain available from this
package and its submodules.
"""

from __future__ import annotations

from hala.numeric._surface import (
    PythonSurfaceBackendPacket,
    get_c_library as _get_c_lib,
    python_surface_backend_packet,
)
from hala.numeric.optimize import (
    bisect,
    brentq,
    curve_fit,
    fsolve,
    least_squares,
    linprog,
    minimize,
    minimize_global,
    minimize_scalar,
    newton,
    root,
)

from .constrained import fmincon
from .convex import admm, convex_minimize, fista, prox_l1, prox_l2, solve_elastic_net, solve_lasso
from .global_opt import (
    differential_evolution,
    genetic_algorithm,
    global_minimize,
    nelder_mead,
    particle_swarm,
    simulated_annealing,
)
from .integer_prog import branch_and_bound, branch_and_cut, cutting_plane_method, intlinprog
from .lp_packet import (
    HALA_LP_ACCEPTANCE_CASE_ASSET_ROOT,
    HALA_LP_ACCEPTANCE_GATES_ASSET_PATH,
    HALA_LP_ACCEPTANCE_REPORT_ASSET_PATH,
    HALA_LP_ACCEPTANCE_REPORT_ID,
    HALA_LP_ARCHIVE_ASSET_PATH,
    HALA_LP_ASSET_CATALOG_PATH,
    HALA_LP_BASIS_ASSET_PATH,
    HALA_LP_CAPABILITY_CONTRACTS_ASSET_PATH,
    HALA_LP_EXTERNAL_BRIDGE_PLAN_ASSET_PATH,
    HALA_LP_FOUNDATION_ASSET_PATH,
    HALA_LP_FOUNDATION_BUNDLE_ASSET_PATH,
    HALA_LP_FOUNDATION_PACKET,
    HALA_LP_FIRST_USABLE_READINESS_REPORT_ASSET_PATH,
    HALA_LP_FORMAL_OBJECTS_ASSET_PATH,
    HALA_LP_LOG_ASSET_PATH,
    HALA_LP_LOG_PACKET,
    HALA_LP_MODEL_ASSET_PATH,
    HALA_LP_MODEL_PACKET,
    HALA_LP_OBJECT_SEMANTICS_ASSET_PATH,
    HALA_LP_OPTIMALITY_ASSET_PATH,
    HALA_LP_PROMOTION_RULES_ASSET_PATH,
    HALA_LP_RESULT_ASSET_PATH,
    HALA_LP_RESULT_PACKET,
    HALA_LP_SAMPLE_ASSET_ROOT,
    HALA_LP_SAMPLE_PACKET,
    HALA_LP_SCHEMA_VERSION,
    HALA_LP_STAGE,
    HALA_LP_STAGE_DELIVERABLES_ASSET_PATH,
    HALA_LP_TEMPLATE_ASSET_PATH,
    HALA_LP_TEMPLATE_BUNDLES_ASSET_PATH,
    HALA_LP_VERSION_TAG,
    HALA_LP_WORKFLOWS_ASSET_PATH,
    HALA_LP_WORKSPACE_ENTRY_ASSET_PATH,
    HALA_LP_WORKSPACE_ENTRY_ID,
    HALA_LP_WORKSPACE_ROUTES_ASSET_PATH,
    HalaLpAcceptanceCaseBundle,
    HalaLpAcceptanceGate,
    HalaLpAcceptanceGateResult,
    HalaLpAcceptanceReport,
    HalaLpAcceptanceResult,
    HalaLpAcceptanceThresholds,
    HalaLpAssetRecord,
    HalaLpBasisRecord,
    HalaLpCapabilityContract,
    HalaLpCommitment,
    HalaLpConstraintMatrixArchive,
    HalaLpExternalBridgePlan,
    HalaLpFormalObject,
    HalaLpFirstUsableReadinessReport,
    HalaLpFrozenAssetFile,
    HalaLpFoundationBundle,
    HalaLpFoundationPacket,
    HalaLpGateDimension,
    HalaLpModelObject,
    HalaLpObjectSemanticContract,
    HalaLpOptimalityReport,
    HalaLpPromotionRule,
    HalaLpRegressionSample,
    HalaLpResultObjectBundle,
    HalaLpSolveLogCacheBundle,
    HalaLpSolveLogEntry,
    HalaLpSolverProfile,
    HalaLpStage,
    HalaLpStageDeliverable,
    HalaLpStopCriteria,
    HalaLpTemplateAsset,
    HalaLpTemplateBundle,
    HalaLpWorkflowContract,
    HalaLpWorkspaceEntry,
    HalaLpWorkspaceRoute,
    hala_lp_acceptance_case_bundles,
    hala_lp_acceptance_evaluate,
    hala_lp_acceptance_gates,
    hala_lp_acceptance_report,
    hala_lp_acceptance_thresholds_default,
    hala_lp_asset_records,
    hala_lp_capability_contracts,
    hala_lp_constraint_matrix_archive_create,
    hala_lp_constraint_matrix_archive_create_sparse,
    hala_lp_export_foundation_assets,
    hala_lp_external_bridge_plan,
    hala_lp_formal_frozen_asset,
    hala_lp_formal_frozen_asset_by_relative_path,
    hala_lp_formal_frozen_asset_json,
    hala_lp_formal_frozen_asset_json_by_relative_path,
    hala_lp_formal_frozen_asset_jsons_by_logical_id,
    hala_lp_formal_frozen_assets,
    hala_lp_formal_frozen_assets_by_logical_id,
    hala_lp_load_formal_frozen_asset,
    hala_lp_load_formal_frozen_asset_by_relative_path,
    hala_lp_load_formal_frozen_assets_by_logical_id,
    hala_lp_frozen_asset_by_relative_path,
    hala_lp_frozen_asset_file,
    hala_lp_frozen_asset_files,
    hala_lp_frozen_asset_json,
    hala_lp_frozen_asset_json_by_relative_path,
    hala_lp_frozen_asset_jsons_by_logical_id,
    hala_lp_frozen_assets_by_logical_id,
    hala_lp_load_frozen_asset,
    hala_lp_load_frozen_asset_by_relative_path,
    hala_lp_load_frozen_assets_by_logical_id,
    hala_lp_first_usable_readiness_report,
    hala_lp_formal_objects,
    hala_lp_foundation_bundle,
    hala_lp_foundation_packet,
    hala_lp_checked_in_asset_root,
    hala_lp_load_acceptance_case_bundle,
    hala_lp_load_external_bridge_plan,
    hala_lp_load_first_usable_readiness_report,
    hala_lp_load_foundation_bundle,
    hala_lp_load_foundation_packet,
    hala_lp_load_regression_sample,
    hala_lp_load_template_bundle,
    hala_lp_model_object_create,
    hala_lp_object_semantic_contracts,
    hala_lp_read_lp_format,
    hala_lp_read_mps,
    hala_lp_read_json_asset,
    hala_lp_replay_acceptance_case,
    hala_lp_regression_samples,
    hala_lp_promotion_rules,
    hala_lp_run_workflow,
    hala_lp_solver_profile_select,
    hala_lp_sensitivity_obj,
    hala_lp_sensitivity_rhs,
    hala_lp_stage_deliverables,
    hala_lp_stop_criteria_default,
    hala_lp_template_assets,
    hala_lp_template_bundles,
    hala_lp_workflow_contracts,
    hala_lp_workspace_entry,
    hala_lp_workspace_routes,
    hala_lp_write_lp_format,
    hala_lp_write_mps,
    hala_lp_write_json_asset,
)
from .minimax import fgoalattain, fminimax, nash_equilibrium, saddle_point
from .multiobjective import (
    crowding_distance,
    moead,
    mopso,
    non_dominated_sort,
    nsga2,
    nsga3,
    pareto_front,
    spea2,
)
from .stochastic import CrossEntropyMethod, EvolutionStrategy, RandomSearch, SPSA, SimulatedAnnealing
from .surrogate import (
    AcquisitionFunction,
    BayesianOptimizer,
    ConstrainedBayesianOptimizer,
    GaussianProcessSurrogate,
    RBFSurrogate,
)
from .unconstrained import (
    bfgs,
    conjugate_gradient,
    gradient_descent,
    lbfgs,
    levenberg_marquardt,
    numerical_gradient,
    numerical_hessian,
)


def optim_surface_packet() -> PythonSurfaceBackendPacket:
    """返回 optim facade 的 backend/fallback 编排视图。"""
    return python_surface_backend_packet(
        "optim",
        (
            "local_optimization",
            "global_optimization",
            "least_squares",
            "root_finding",
            "surrogate_models",
        ),
    )


__all__ = [
    "minimize",
    "minimize_scalar",
    "minimize_global",
    "fsolve",
    "root",
    "brentq",
    "newton",
    "bisect",
    "least_squares",
    "curve_fit",
    "linprog",
    "numerical_gradient",
    "numerical_hessian",
    "gradient_descent",
    "conjugate_gradient",
    "bfgs",
    "lbfgs",
    "levenberg_marquardt",
    "fmincon",
    "nelder_mead",
    "genetic_algorithm",
    "differential_evolution",
    "particle_swarm",
    "simulated_annealing",
    "global_minimize",
    "non_dominated_sort",
    "crowding_distance",
    "pareto_front",
    "nsga2",
    "nsga3",
    "moead",
    "spea2",
    "mopso",
    "branch_and_bound",
    "branch_and_cut",
    "cutting_plane_method",
    "intlinprog",
    "HALA_LP_ACCEPTANCE_CASE_ASSET_ROOT",
    "HALA_LP_ACCEPTANCE_GATES_ASSET_PATH",
    "HALA_LP_ACCEPTANCE_REPORT_ASSET_PATH",
    "HALA_LP_ACCEPTANCE_REPORT_ID",
    "HALA_LP_ARCHIVE_ASSET_PATH",
    "HALA_LP_ASSET_CATALOG_PATH",
    "HALA_LP_BASIS_ASSET_PATH",
    "HALA_LP_CAPABILITY_CONTRACTS_ASSET_PATH",
    "HALA_LP_FOUNDATION_ASSET_PATH",
    "HALA_LP_FOUNDATION_BUNDLE_ASSET_PATH",
    "HALA_LP_FOUNDATION_PACKET",
    "HALA_LP_FORMAL_OBJECTS_ASSET_PATH",
    "HALA_LP_LOG_ASSET_PATH",
    "HALA_LP_LOG_PACKET",
    "HALA_LP_MODEL_ASSET_PATH",
    "HALA_LP_MODEL_PACKET",
    "HALA_LP_OBJECT_SEMANTICS_ASSET_PATH",
    "HALA_LP_OPTIMALITY_ASSET_PATH",
    "HALA_LP_PROMOTION_RULES_ASSET_PATH",
    "HALA_LP_RESULT_ASSET_PATH",
    "HALA_LP_RESULT_PACKET",
    "HALA_LP_SAMPLE_ASSET_ROOT",
    "HALA_LP_SAMPLE_PACKET",
    "HALA_LP_SCHEMA_VERSION",
    "HALA_LP_STAGE",
    "HALA_LP_STAGE_DELIVERABLES_ASSET_PATH",
    "HALA_LP_TEMPLATE_ASSET_PATH",
    "HALA_LP_TEMPLATE_BUNDLES_ASSET_PATH",
    "HALA_LP_VERSION_TAG",
    "HALA_LP_WORKFLOWS_ASSET_PATH",
    "HALA_LP_WORKSPACE_ENTRY_ID",
    "HALA_LP_WORKSPACE_ENTRY_ASSET_PATH",
    "HALA_LP_WORKSPACE_ROUTES_ASSET_PATH",
    "HalaLpAcceptanceCaseBundle",
    "HalaLpAcceptanceGate",
    "HalaLpAcceptanceGateResult",
    "HalaLpFoundationBundle",
    "HalaLpAcceptanceReport",
    "HalaLpAcceptanceResult",
    "HalaLpAcceptanceThresholds",
    "HalaLpAssetRecord",
    "HalaLpBasisRecord",
    "HalaLpCapabilityContract",
    "HalaLpCommitment",
    "HalaLpConstraintMatrixArchive",
    "HalaLpExternalBridgePlan",
    "HalaLpFormalObject",
    "HalaLpFirstUsableReadinessReport",
    "HalaLpFrozenAssetFile",
    "HalaLpFoundationPacket",
    "HalaLpGateDimension",
    "HalaLpModelObject",
    "HalaLpObjectSemanticContract",
    "HalaLpOptimalityReport",
    "HalaLpPromotionRule",
    "HalaLpRegressionSample",
    "HalaLpResultObjectBundle",
    "HalaLpSolveLogCacheBundle",
    "HalaLpSolveLogEntry",
    "HalaLpSolverProfile",
    "HalaLpStage",
    "HalaLpStageDeliverable",
    "HalaLpStopCriteria",
    "HalaLpTemplateAsset",
    "HalaLpTemplateBundle",
    "HalaLpWorkflowContract",
    "HalaLpWorkspaceEntry",
    "HalaLpWorkspaceRoute",
    "hala_lp_acceptance_case_bundles",
    "hala_lp_acceptance_evaluate",
    "hala_lp_acceptance_gates",
    "hala_lp_acceptance_report",
    "hala_lp_acceptance_thresholds_default",
    "hala_lp_asset_records",
    "hala_lp_capability_contracts",
    "hala_lp_constraint_matrix_archive_create",
    "hala_lp_constraint_matrix_archive_create_sparse",
    "hala_lp_formal_objects",
    "hala_lp_foundation_bundle",
    "hala_lp_foundation_packet",
    "hala_lp_export_foundation_assets",
    "hala_lp_external_bridge_plan",
    "hala_lp_object_semantic_contracts",
    "hala_lp_formal_frozen_asset",
    "hala_lp_formal_frozen_asset_by_relative_path",
    "hala_lp_formal_frozen_asset_json",
    "hala_lp_formal_frozen_asset_json_by_relative_path",
    "hala_lp_formal_frozen_asset_jsons_by_logical_id",
    "hala_lp_formal_frozen_assets",
    "hala_lp_formal_frozen_assets_by_logical_id",
    "hala_lp_load_formal_frozen_asset",
    "hala_lp_load_formal_frozen_asset_by_relative_path",
    "hala_lp_load_formal_frozen_assets_by_logical_id",
    "hala_lp_frozen_asset_by_relative_path",
    "hala_lp_frozen_asset_file",
    "hala_lp_frozen_asset_files",
    "hala_lp_frozen_asset_json",
    "hala_lp_frozen_asset_json_by_relative_path",
    "hala_lp_frozen_asset_jsons_by_logical_id",
    "hala_lp_frozen_assets_by_logical_id",
    "hala_lp_load_frozen_asset",
    "hala_lp_load_frozen_asset_by_relative_path",
    "hala_lp_load_frozen_assets_by_logical_id",
    "hala_lp_checked_in_asset_root",
    "hala_lp_load_acceptance_case_bundle",
    "hala_lp_load_external_bridge_plan",
    "hala_lp_load_first_usable_readiness_report",
    "hala_lp_load_foundation_bundle",
    "hala_lp_load_foundation_packet",
    "hala_lp_load_regression_sample",
    "hala_lp_load_template_bundle",
    "hala_lp_model_object_create",
    "hala_lp_first_usable_readiness_report",
    "hala_lp_read_lp_format",
    "hala_lp_read_mps",
    "hala_lp_promotion_rules",
    "hala_lp_read_json_asset",
    "hala_lp_replay_acceptance_case",
    "hala_lp_regression_samples",
    "hala_lp_stop_criteria_default",
    "hala_lp_solver_profile_select",
    "hala_lp_run_workflow",
    "hala_lp_sensitivity_obj",
    "hala_lp_sensitivity_rhs",
    "hala_lp_stage_deliverables",
    "hala_lp_template_assets",
    "hala_lp_template_bundles",
    "hala_lp_workflow_contracts",
    "hala_lp_workspace_entry",
    "hala_lp_workspace_routes",
    "hala_lp_write_lp_format",
    "hala_lp_write_mps",
    "hala_lp_write_json_asset",
    "prox_l1",
    "prox_l2",
    "fista",
    "admm",
    "convex_minimize",
    "solve_lasso",
    "solve_elastic_net",
    "GaussianProcessSurrogate",
    "RBFSurrogate",
    "AcquisitionFunction",
    "BayesianOptimizer",
    "ConstrainedBayesianOptimizer",
    "fminimax",
    "fgoalattain",
    "saddle_point",
    "nash_equilibrium",
    "SPSA",
    "RandomSearch",
    "EvolutionStrategy",
    "CrossEntropyMethod",
    "SimulatedAnnealing",
    "PythonSurfaceBackendPacket",
    "optim_surface_packet",
]


try:
    import ctypes as _ctypes
    import numpy as _np

    _c_double_p = _ctypes.POINTER(_ctypes.c_double)
    _ObjFunc = _ctypes.CFUNCTYPE(_ctypes.c_double, _c_double_p, _ctypes.c_int, _ctypes.c_void_p)
    _GradFunc = _ctypes.CFUNCTYPE(None, _c_double_p, _c_double_p, _ctypes.c_int, _ctypes.c_void_p)
    _ResidFunc = _ctypes.CFUNCTYPE(None, _c_double_p, _c_double_p, _ctypes.c_int, _ctypes.c_int, _ctypes.c_void_p)

    def _wrap_obj(func, ndim):
        @_ObjFunc
        def _cb(x_ptr, n, _user):
            x = _np.ctypeslib.as_array(x_ptr, shape=(n,)).copy()
            return float(func(x))

        return _cb

    def _wrap_grad(func, ndim):
        @_GradFunc
        def _cb(x_ptr, g_ptr, n, _user):
            x = _np.ctypeslib.as_array(x_ptr, shape=(n,)).copy()
            values = _np.asarray(func(x), dtype=_np.float64)
            dst = _np.ctypeslib.as_array(g_ptr, shape=(n,))
            dst[:] = values

        return _cb

    def _wrap_residual(func, ndim, nresid):
        @_ResidFunc
        def _cb(x_ptr, r_ptr, n, m, _user):
            x = _np.ctypeslib.as_array(x_ptr, shape=(n,)).copy()
            values = _np.asarray(func(x), dtype=_np.float64)
            dst = _np.ctypeslib.as_array(r_ptr, shape=(m,))
            dst[:] = values

        return _cb

    _py_nelder_mead = nelder_mead

    def _c_nelder_mead(f, x0, tol=1e-8, max_iter=1000, alpha=1.0, gamma=2.0, rho=0.5, sigma=0.5):
        lib = _get_c_lib()
        if lib is not None:
            try:
                x0_arr = _np.ascontiguousarray(x0, dtype=_np.float64)
                ndim = len(x0_arr)
                x_buf = x0_arr.copy()
                callback = _wrap_obj(f, ndim)
                result = lib.hala_optim_nelder_mead(
                    callback,
                    x_buf.ctypes.data_as(_c_double_p),
                    _ctypes.c_int(ndim),
                    None,
                    _ctypes.c_double(tol),
                    _ctypes.c_int(max_iter),
                )
                return x_buf, float(f(x_buf)), {"converged": result == 0, "backend": "c"}
            except Exception:
                pass
        return _py_nelder_mead(f, x0, tol=tol, max_iter=max_iter, alpha=alpha, gamma=gamma, rho=rho, sigma=sigma)

    nelder_mead = _c_nelder_mead

    _py_bfgs = bfgs

    def _c_bfgs(f, grad_f, x0, tol=1e-8, max_iter=1000):
        lib = _get_c_lib()
        if lib is not None:
            try:
                x0_arr = _np.ascontiguousarray(x0, dtype=_np.float64)
                ndim = len(x0_arr)
                x_buf = x0_arr.copy()
                f_cb = _wrap_obj(f, ndim)
                g_cb = _wrap_grad(grad_f, ndim)
                result = lib.hala_optim_bfgs(
                    f_cb,
                    g_cb,
                    x_buf.ctypes.data_as(_c_double_p),
                    _ctypes.c_int(ndim),
                    None,
                    _ctypes.c_double(tol),
                    _ctypes.c_int(max_iter),
                )
                return x_buf, float(f(x_buf)), {"converged": result == 0, "backend": "c"}
            except Exception:
                pass
        return _py_bfgs(f, grad_f, x0, tol=tol, max_iter=max_iter)

    bfgs = _c_bfgs

    _py_lbfgs = lbfgs

    def _c_lbfgs(f, grad_f, x0, m=10, tol=1e-8, max_iter=1000):
        lib = _get_c_lib()
        if lib is not None:
            try:
                x0_arr = _np.ascontiguousarray(x0, dtype=_np.float64)
                ndim = len(x0_arr)
                x_buf = x0_arr.copy()
                f_cb = _wrap_obj(f, ndim)
                g_cb = _wrap_grad(grad_f, ndim)
                result = lib.hala_optim_lbfgs(
                    f_cb,
                    g_cb,
                    x_buf.ctypes.data_as(_c_double_p),
                    _ctypes.c_int(ndim),
                    None,
                    _ctypes.c_int(m),
                    _ctypes.c_double(tol),
                    _ctypes.c_int(max_iter),
                )
                return x_buf, float(f(x_buf)), {"converged": result == 0, "backend": "c"}
            except Exception:
                pass
        return _py_lbfgs(f, grad_f, x0, m=m, tol=tol, max_iter=max_iter)

    lbfgs = _c_lbfgs

    _py_simulated_annealing = simulated_annealing

    def _c_simulated_annealing(f, x0, bounds=None, T0=1000.0, T_min=1e-8, alpha=0.95, max_iter=10000, n_neighbors=1, seed=None):
        lib = _get_c_lib()
        if lib is not None and bounds is None and seed is None:
            try:
                x0_arr = _np.ascontiguousarray(x0, dtype=_np.float64)
                ndim = len(x0_arr)
                x_buf = x0_arr.copy()
                f_cb = _wrap_obj(f, ndim)
                result = lib.hala_optim_simulated_annealing(
                    f_cb,
                    x_buf.ctypes.data_as(_c_double_p),
                    _ctypes.c_int(ndim),
                    None,
                    _ctypes.c_double(T0),
                    _ctypes.c_double(T_min),
                    _ctypes.c_int(max_iter),
                )
                return x_buf, float(f(x_buf)), {"converged": result == 0, "backend": "c"}
            except Exception:
                pass
        return _py_simulated_annealing(
            f,
            x0,
            bounds=bounds,
            T0=T0,
            T_min=T_min,
            alpha=alpha,
            max_iter=max_iter,
            n_neighbors=n_neighbors,
            seed=seed,
        )

    simulated_annealing = _c_simulated_annealing

    _py_differential_evolution = differential_evolution

    def _c_differential_evolution(f, bounds, pop_size=50, n_generations=100, F=0.8, CR=0.9, strategy="best/1/bin", seed=None):
        del strategy

        lib = _get_c_lib()
        if lib is not None and seed is None:
            try:
                bounds_arr = _np.asarray(bounds, dtype=_np.float64)
                ndim = bounds_arr.shape[0]
                lower = _np.ascontiguousarray(bounds_arr[:, 0])
                upper = _np.ascontiguousarray(bounds_arr[:, 1])
                x_buf = _np.empty(ndim, dtype=_np.float64)
                f_cb = _wrap_obj(f, ndim)
                result = lib.hala_optim_differential_evolution(
                    f_cb,
                    x_buf.ctypes.data_as(_c_double_p),
                    _ctypes.c_int(ndim),
                    None,
                    lower.ctypes.data_as(_c_double_p),
                    upper.ctypes.data_as(_c_double_p),
                    _ctypes.c_int(pop_size),
                    _ctypes.c_int(n_generations),
                )
                return x_buf, float(f(x_buf)), {"converged": result == 0, "backend": "c"}
            except Exception:
                pass
        return _py_differential_evolution(
            f,
            bounds,
            pop_size=pop_size,
            n_generations=n_generations,
            F=F,
            CR=CR,
            strategy="best/1/bin",
            seed=seed,
        )

    differential_evolution = _c_differential_evolution

    _py_levenberg_marquardt = levenberg_marquardt

    def _c_levenberg_marquardt(residual_or_fun, jac_or_x0=None, x0_kw=None, **kwargs):
        lib = _get_c_lib()
        if lib is not None and callable(residual_or_fun) and callable(jac_or_x0) and x0_kw is not None:
            try:
                residual = residual_or_fun
                x0_arr = _np.ascontiguousarray(x0_kw, dtype=_np.float64)
                ndim = len(x0_arr)
                nresid = len(residual(x0_arr))
                x_buf = x0_arr.copy()
                r_cb = _wrap_residual(residual, ndim, nresid)
                tol = kwargs.get("tol", 1e-8)
                max_iter = kwargs.get("max_iter", 100)
                result = lib.hala_optim_levenberg_marquardt(
                    r_cb,
                    x_buf.ctypes.data_as(_c_double_p),
                    _ctypes.c_int(ndim),
                    _ctypes.c_int(nresid),
                    None,
                    _ctypes.c_double(tol),
                    _ctypes.c_int(max_iter),
                )
                residual_final = residual(x_buf)
                value = float(_np.sum(_np.asarray(residual_final) ** 2))
                return x_buf, value, {"converged": result == 0, "backend": "c"}
            except Exception:
                pass
        if x0_kw is not None:
            return _py_levenberg_marquardt(residual_or_fun, jac_or_x0, x0_kw, **kwargs)
        if jac_or_x0 is not None:
            return _py_levenberg_marquardt(residual_or_fun, jac_or_x0, **kwargs)
        return _py_levenberg_marquardt(residual_or_fun, **kwargs)

    levenberg_marquardt = _c_levenberg_marquardt

except Exception:
    pass
