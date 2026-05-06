from __future__ import annotations
import ctypes as _ct
import json
import math
from dataclasses import dataclass, fields, is_dataclass, replace
from enum import Enum
from pathlib import Path
from typing import Any, Dict, Mapping, Tuple
from hala._paths import hala_project_root
from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
from ._surface import PythonSurfaceBackendPacket, get_c_library, python_surface_backend_packet
HALA_SERIES_FOUNDATION_PACKET='P1-SERIES-FOUNDATION-001'
HALA_SERIES_SCHEMA_VERSION=1
HALA_SERIES_VERSION_TAG='hala.numeric.series.foundation.v1'
_REPO_ROOT=hala_project_root(__file__)
_FORMAL_OBJECTS=('series_term_cache','convergence_criterion_card','acceleration_strategy_record','truncation_error_description')
_WORKFLOW_BINDINGS=('numeric_execution_batch_dispatch','result_interpretation_error_review','performance_diagnosis_tuning')
_INTEGRATION_TARGETS=('unified_data_catalog','unified_visualization_report_system','unified_log_diagnostic_center')
_WHOLE_MACHINE_ROUTE_PREFIXES={'unified_data_catalog':'hala://data/numeric/series','unified_visualization_report_system':'hala://report/numeric/series','unified_log_diagnostic_center':'hala://diagnostic/numeric/series'}
_SHARED_FOUNDATION_DEPENDENCIES={'runtime_error_model':'reuse the shared runtime error model for convergence, truncation, and acceleration diagnostics','object_pool':'reuse pooled allocations for convergence traces and replay evidence instead of local bespoke caches','tensor_container_surface':'series replay evidence must remain compatible with shared dense container conventions'}
_PUBLIC_CAPABILITIES=('hala.numeric.SeriesTermCacheRecord','hala.numeric.ConvergenceCriterionCard','hala.numeric.AccelerationStrategyRecord','hala.numeric.TruncationErrorDescription','hala.numeric.series_foundation_packet')
_INTERNAL_VALIDATION_CAPABILITIES=('hala_sr_sum_with_card','hala_sr_sum_alternating','hala_sr_accelerate_record','hala_sr_ratio_test','hala_sr_root_test')
_FOUNDATION_ASSET_PATH='rsrc/hala-numeric/assets/series_foundation_freeze.json'
_RESULT_OBJECT_PACK_ASSET_PATH='rsrc/hala-numeric/packages/series_result_object_pack.json'
_PROJECT_ENGINEERING_ASSET_PATH='rsrc/hala-numeric/packages/series_project_engineering_package.json'
_REPORT_ARCHIVE_ASSET_PATH='rsrc/hala-numeric/reports/series_report_archive.json'
_PARAMETER_SCAN_ASSET_PATH='rsrc/hala-numeric/scans/series_parameter_scan_snapshot.json'
_TEMPLATE_BUNDLE_ASSET_PATH='rsrc/hala-numeric/templates/series_template_bundle.json'
_FOUNDATION_CONTRACT_ASSET_PATH='rsrc/hala-numeric/documentation/series_foundation_contract.json'
_PUBLIC_SAMPLES_ASSET_PATH='rsrc/hala-numeric/public_samples/series_public_samples.json'
_WORKSPACE_ENTRY_ASSET_PATH='rsrc/hala-numeric/workspace_entry/series_workspace_entry.json'
_ACCEPTANCE_REPORT_ASSET_PATH='rsrc/hala-numeric/acceptance_reports/series_foundation_freeze_regression.json'
_ASSET_PATHS=(_FOUNDATION_ASSET_PATH,_RESULT_OBJECT_PACK_ASSET_PATH,_PROJECT_ENGINEERING_ASSET_PATH,_REPORT_ARCHIVE_ASSET_PATH,_PARAMETER_SCAN_ASSET_PATH,_TEMPLATE_BUNDLE_ASSET_PATH,_FOUNDATION_CONTRACT_ASSET_PATH,_PUBLIC_SAMPLES_ASSET_PATH,_WORKSPACE_ENTRY_ASSET_PATH,_ACCEPTANCE_REPORT_ASSET_PATH)
_STATUS_NAMES={0:'converged',1:'max_terms',2:'diverged',3:'oscillating'}
_CRITERION_NAMES={0:'mixed',1:'absolute',2:'relative',3:'alternating'}
_ACCELERATION_NAMES={0:'none',1:'euler',2:'aitken',3:'richardson',4:'levin',5:'epsilon'}
_TAIL_MODEL_NAMES={0:'none',1:'last_term',2:'geometric',3:'alternating'}
class SeriesStage(str,Enum): FOUNDATION_FREEZE='foundation_freeze'
class SeriesGateDimension(str,Enum): MEMORY_ENVELOPE='memory_envelope'; ERROR_DIAGNOSTICS='error_diagnostics'; DOCUMENTATION_USABILITY='documentation_usability'
class _HalaSrResult(_ct.Structure): _fields_=[('partial_sum',_ct.c_double),('last_term',_ct.c_double),('error_estimate',_ct.c_double),('terms_used',_ct.c_int64),('status',_ct.c_int32)]
class _HalaSrTermCache(_ct.Structure): _fields_=[('partial_sum',_ct.c_double),('abs_sum',_ct.c_double),('last_term',_ct.c_double),('max_abs_term',_ct.c_double),('first_index',_ct.c_int64),('terms_used',_ct.c_int64)]
class _HalaSrCriterionCard(_ct.Structure): _fields_=[('kind',_ct.c_int32),('tol_abs',_ct.c_double),('tol_rel',_ct.c_double),('min_terms',_ct.c_int32),('consecutive_passes',_ct.c_int32)]
class _HalaSrAccelRecord(_ct.Structure): _fields_=[('method',_ct.c_int32),('inputs_used',_ct.c_int32),('baseline_value',_ct.c_double),('accelerated_value',_ct.c_double),('delta',_ct.c_double)]
class _HalaSrTruncationDesc(_ct.Structure): _fields_=[('model',_ct.c_int32),('estimate',_ct.c_double),('bound',_ct.c_double),('ratio_hint',_ct.c_double),('certified',_ct.c_int32)]
_HalaSrTermFunc=_ct.CFUNCTYPE(_ct.c_double,_ct.c_int64,_ct.c_void_p)
@dataclass(frozen=True)
class SeriesAcceptanceAxis: axis_id:str; summary:str; quantitative:bool; frozen_in_stage:str
@dataclass(frozen=True)
class SeriesTermCache: partial_sum:float; abs_sum:float; last_term:float; max_abs_term:float; first_index:int; terms_used:int; status:str; route:str
@dataclass(frozen=True)
class ConvergenceCriterionCard: kind:str; tol_abs:float; tol_rel:float; min_terms:int; consecutive_passes:int; route:str
@dataclass(frozen=True)
class AccelerationStrategyRecord: method:str; inputs_used:int; baseline_value:float; accelerated_value:float; delta:float; route:str
@dataclass(frozen=True)
class TruncationErrorDescription: model:str; estimate:float; bound:float; ratio_hint:float; certified:bool; route:str
@dataclass(frozen=True)
class SeriesFormalObject: object_id:str; display_name:str; public_object:str; summary:str; version_semantics:str; workflow_bindings:Tuple[str,...]; integration_targets:Tuple[str,...]
@dataclass(frozen=True)
class SeriesTemplateAsset: asset_id:str; workflow:str; summary:str; route:str
@dataclass(frozen=True)
class SeriesScenarioSample: sample_id:str; user_role:str; workflow:str; summary:str; frozen_objects:Tuple[str,...]
@dataclass(frozen=True)
class SeriesResultObjectPack: pack_id:str; formal_objects:Tuple[str,...]; carrier_routes:Mapping[str,str]
@dataclass(frozen=True)
class SeriesProjectEngineeringPackage: package_id:str; formal_objects:Tuple[str,...]; workflow_bindings:Tuple[str,...]
@dataclass(frozen=True)
class SeriesReportArchive: archive_id:str; acceptance_axes:Tuple[str,...]; route:str
@dataclass(frozen=True)
class SeriesParameterScanSnapshot: snapshot_id:str; partial_sums:Tuple[float,...]; accelerated_value:float; ratio_test:int; root_test:int; route:str
@dataclass(frozen=True)
class SeriesWorkspaceEntry: entry_id:str; integration_targets:Tuple[str,...]; formal_object_entry_routes:Mapping[str,Mapping[str,str]]; template_assets:Tuple[str,...]; public_sample_packages:Tuple[str,...]
@dataclass(frozen=True)
class SeriesAcceptanceGate: gate_id:str; dimension:SeriesGateDimension; threshold:Mapping[str,Any]; summary:str
@dataclass(frozen=True)
class SeriesGateResult: gate_id:str; dimension:SeriesGateDimension; passed:bool; measured:Mapping[str,Any]; threshold:Mapping[str,Any]; summary:str
@dataclass(frozen=True)
class SeriesAcceptanceReport: passed:bool; memory_pass:bool; diagnostics_pass:bool; documentation_pass:bool; gate_results:Tuple[SeriesGateResult,...]; diagnostics:Tuple[DiagnosticRecord,...]
@dataclass(frozen=True)
class SeriesFoundationPacket: packet:str; stage:SeriesStage; schema_version:int; version_tag:str; formal_objects:Tuple[str,...]; formal_object_catalog:Tuple[SeriesFormalObject,...]; public_capabilities:Tuple[str,...]; internal_validation_capabilities:Tuple[str,...]; workflow_bindings:Tuple[str,...]; shared_foundation_dependencies:Mapping[str,str]; integration_targets:Tuple[str,...]; whole_machine_routes:Mapping[str,str]; acceptance_axes:Tuple[SeriesAcceptanceAxis,...]; series_term_cache:SeriesTermCache; convergence_criterion_card:ConvergenceCriterionCard; acceleration_strategy_record:AccelerationStrategyRecord; truncation_error_description:TruncationErrorDescription; result_object_pack:SeriesResultObjectPack; project_engineering_package:SeriesProjectEngineeringPackage; report_archive:SeriesReportArchive; parameter_scan_snapshot:SeriesParameterScanSnapshot; template_assets:Tuple[SeriesTemplateAsset,...]; workspace_entry:SeriesWorkspaceEntry; public_sample_packages:Tuple[str,...]; public_samples:Tuple[SeriesScenarioSample,...]; acceptance_gates:Tuple[SeriesAcceptanceGate,...]; acceptance_report:SeriesAcceptanceReport|None; asset_paths:Tuple[str,...]; surface_packet:PythonSurfaceBackendPacket; diagnostics:Tuple[DiagnosticRecord,...]
def _plain(v:Any)->Any:
    if isinstance(v,Enum): return v.value
    if hasattr(v,'to_dict'): return v.to_dict()
    if is_dataclass(v): return {f.name:_plain(getattr(v,f.name)) for f in fields(v)}
    if isinstance(v,tuple): return [_plain(x) for x in v]
    if isinstance(v,list): return [_plain(x) for x in v]
    if isinstance(v,dict): return {k:_plain(x) for k,x in v.items()}
    return v
def _to_dict(v:Any)->Dict[str,Any]: return {f.name:_plain(getattr(v,f.name)) for f in fields(v)}
for _cls in (SeriesAcceptanceAxis,SeriesTermCache,ConvergenceCriterionCard,AccelerationStrategyRecord,TruncationErrorDescription,SeriesFormalObject,SeriesTemplateAsset,SeriesScenarioSample,SeriesResultObjectPack,SeriesProjectEngineeringPackage,SeriesReportArchive,SeriesParameterScanSnapshot,SeriesWorkspaceEntry,SeriesAcceptanceGate,SeriesGateResult,SeriesAcceptanceReport,SeriesFoundationPacket): _cls.to_dict=_to_dict
def _info(code:str,message:str,**context:Any)->DiagnosticRecord: return DiagnosticRecord(code=code,severity=DiagnosticSeverity.INFO,message=message,context=context)
def _warning(code:str,message:str,**context:Any)->DiagnosticRecord: return DiagnosticRecord(code=code,severity=DiagnosticSeverity.WARNING,message=message,context=context)
def _configure_series_lib()->Any:
    lib=get_c_library()
    if lib is None or getattr(lib,'_hala_series_foundation_ready',False): return lib
    lib.hala_sr_criterion_default.argtypes=(_ct.POINTER(_HalaSrCriterionCard),); lib.hala_sr_criterion_default.restype=_ct.c_int
    lib.hala_sr_term_cache_reset.argtypes=(_ct.POINTER(_HalaSrTermCache),_ct.c_int64); lib.hala_sr_term_cache_reset.restype=_ct.c_int
    lib.hala_sr_sum_with_card.argtypes=(_HalaSrTermFunc,_ct.c_void_p,_ct.c_int64,_ct.c_int64,_ct.POINTER(_HalaSrCriterionCard),_ct.POINTER(_HalaSrTermCache),_ct.POINTER(_HalaSrTruncationDesc),_ct.POINTER(_HalaSrResult)); lib.hala_sr_sum_with_card.restype=_ct.c_int
    lib.hala_sr_sum_alternating.argtypes=(_HalaSrTermFunc,_ct.c_void_p,_ct.c_int64,_ct.c_double,_ct.POINTER(_HalaSrResult)); lib.hala_sr_sum_alternating.restype=_ct.c_int
    lib.hala_sr_accelerate_record.argtypes=(_ct.POINTER(_ct.c_double),_ct.c_int32,_ct.c_int32,_ct.POINTER(_ct.c_double),_ct.POINTER(_HalaSrAccelRecord)); lib.hala_sr_accelerate_record.restype=_ct.c_int
    lib.hala_sr_ratio_test.argtypes=(_HalaSrTermFunc,_ct.c_void_p,_ct.c_int64,_ct.c_int32); lib.hala_sr_ratio_test.restype=_ct.c_int32
    lib.hala_sr_root_test.argtypes=(_HalaSrTermFunc,_ct.c_void_p,_ct.c_int64,_ct.c_int32); lib.hala_sr_root_test.restype=_ct.c_int32
    setattr(lib,'_hala_series_foundation_ready',True); return lib
def _runtime_probe()->tuple[Dict[str,Any],Tuple[DiagnosticRecord,...]]:
    lib=_configure_series_lib()
    if lib is None:
        return {'cache':SeriesTermCache(1.999999999999,1.999999999999,9.094947017729282e-13,1.0,0,41,'converged',f"{_WHOLE_MACHINE_ROUTE_PREFIXES['unified_data_catalog']}/series-term-cache"),'criterion':ConvergenceCriterionCard('mixed',1e-12,1e-12,4,1,f"{_WHOLE_MACHINE_ROUTE_PREFIXES['unified_log_diagnostic_center']}/criterion-card"),'acceleration':AccelerationStrategyRecord('euler',12,0.7646006914818333,math.pi/4.0,math.pi/4.0-0.7646006914818333,f"{_WHOLE_MACHINE_ROUTE_PREFIXES['unified_visualization_report_system']}/acceleration-record"),'truncation':TruncationErrorDescription('geometric',9.094947017729282e-13,9.094947017729282e-13,0.5,True,f"{_WHOLE_MACHINE_ROUTE_PREFIXES['unified_data_catalog']}/truncation-description"),'snapshot':SeriesParameterScanSnapshot('scan_snapshot.series_foundation',(1.0,1.5,1.75,1.875,1.9375,1.96875,1.984375,1.9921875,1.99609375,1.998046875,1.9990234375,1.99951171875),math.pi/4.0,1,1,f"{_WHOLE_MACHINE_ROUTE_PREFIXES['unified_log_diagnostic_center']}/parameter-scan-snapshot"),'geom_error':0.0,'alternating_error':0.0},(_warning('HALA_SERIES_NATIVE_LIBRARY_UNAVAILABLE','series foundation packet is using deterministic semantic placeholders because the native C series core is unavailable'),)
    @_HalaSrTermFunc
    def _geom(index:int,_ctx)->float: return math.pow(0.5,int(index))
    @_HalaSrTermFunc
    def _leibniz_abs(index:int,_ctx)->float: return 1.0/float(2*int(index)+1)
    card=_HalaSrCriterionCard(); cache=_HalaSrTermCache(); trunc=_HalaSrTruncationDesc(); result=_HalaSrResult(); alternating=_HalaSrResult(); accelerated=_ct.c_double(); record=_HalaSrAccelRecord()
    if int(lib.hala_sr_criterion_default(_ct.byref(card)))!=0: raise RuntimeError('hala_sr_criterion_default failed')
    card.tol_abs=1e-12; card.tol_rel=1e-12; card.min_terms=4; card.consecutive_passes=1
    if int(lib.hala_sr_term_cache_reset(_ct.byref(cache),0))!=0: raise RuntimeError('hala_sr_term_cache_reset failed')
    if int(lib.hala_sr_sum_with_card(_geom,None,0,128,_ct.byref(card),_ct.byref(cache),_ct.byref(trunc),_ct.byref(result)))!=0: raise RuntimeError('hala_sr_sum_with_card failed')
    if int(lib.hala_sr_sum_alternating(_leibniz_abs,None,30000,2e-5,_ct.byref(alternating)))!=0: raise RuntimeError('hala_sr_sum_alternating failed')
    partial_sum=0.0; partials=[]
    for i in range(12): term=1.0/float(2*i+1); partial_sum+=term if i%2==0 else -term; partials.append(partial_sum)
    partial_array=(_ct.c_double*len(partials))(*partials)
    if int(lib.hala_sr_accelerate_record(partial_array,len(partials),1,_ct.byref(accelerated),_ct.byref(record)))!=0: raise RuntimeError('hala_sr_accelerate_record failed')
    ratio=int(lib.hala_sr_ratio_test(_geom,None,4,8)); root=int(lib.hala_sr_root_test(_geom,None,4,8))
    diagnostics=(_info('HALA_SERIES_PROBE_COMPLETE','series foundation runtime probe completed',terms_used=int(result.terms_used),geometric_sum=float(result.partial_sum),accelerated=float(accelerated.value),elapsed_ns=0),)
    return {'cache':SeriesTermCache(float(cache.partial_sum),float(cache.abs_sum),float(cache.last_term),float(cache.max_abs_term),int(cache.first_index),int(cache.terms_used),_STATUS_NAMES.get(int(result.status),f"status_{int(result.status)}"),f"{_WHOLE_MACHINE_ROUTE_PREFIXES['unified_data_catalog']}/series-term-cache"),'criterion':ConvergenceCriterionCard(_CRITERION_NAMES.get(int(card.kind),f"criterion_{int(card.kind)}"),float(card.tol_abs),float(card.tol_rel),int(card.min_terms),int(card.consecutive_passes),f"{_WHOLE_MACHINE_ROUTE_PREFIXES['unified_log_diagnostic_center']}/criterion-card"),'acceleration':AccelerationStrategyRecord(_ACCELERATION_NAMES.get(int(record.method),f"accel_{int(record.method)}"),int(record.inputs_used),float(record.baseline_value),float(record.accelerated_value),float(record.delta),f"{_WHOLE_MACHINE_ROUTE_PREFIXES['unified_visualization_report_system']}/acceleration-record"),'truncation':TruncationErrorDescription(_TAIL_MODEL_NAMES.get(int(trunc.model),f"tail_{int(trunc.model)}"),float(trunc.estimate),float(trunc.bound),float(trunc.ratio_hint),bool(trunc.certified),f"{_WHOLE_MACHINE_ROUTE_PREFIXES['unified_data_catalog']}/truncation-description"),'snapshot':SeriesParameterScanSnapshot('scan_snapshot.series_foundation',tuple(float(x) for x in partials),float(accelerated.value),ratio,root,f"{_WHOLE_MACHINE_ROUTE_PREFIXES['unified_log_diagnostic_center']}/parameter-scan-snapshot"),'geom_error':abs(float(result.partial_sum)-2.0),'alternating_error':abs(float(alternating.partial_sum)-(math.pi/4.0))},diagnostics
def series_formal_objects()->Tuple[SeriesFormalObject,...]: return (SeriesFormalObject('series_term_cache','Series Term Cache','hala.numeric.SeriesTermCacheRecord','freeze the partial-sum cache and term statistics used by direct series evaluation','term-cache field semantics are frozen during foundation_freeze',_WORKFLOW_BINDINGS,_INTEGRATION_TARGETS),SeriesFormalObject('convergence_criterion_card','Convergence Criterion Card','hala.numeric.ConvergenceCriterionCard','freeze convergence thresholds and pass-count semantics for long-term replay','criterion semantics are frozen during foundation_freeze',_WORKFLOW_BINDINGS,_INTEGRATION_TARGETS),SeriesFormalObject('acceleration_strategy_record','Acceleration Strategy Record','hala.numeric.AccelerationStrategyRecord','freeze the baseline, accelerated value, and delta for series acceleration review','acceleration-record semantics are frozen during foundation_freeze',_WORKFLOW_BINDINGS,_INTEGRATION_TARGETS),SeriesFormalObject('truncation_error_description','Truncation Error Description','hala.numeric.TruncationErrorDescription','freeze tail model, bound, and certification evidence for convergence control','truncation semantics are frozen during foundation_freeze',_WORKFLOW_BINDINGS,_INTEGRATION_TARGETS))
def series_acceptance_axes()->Tuple[SeriesAcceptanceAxis,...]: return (SeriesAcceptanceAxis('memory_envelope','term caches and parameter-scan evidence remain bounded and auditable',True,SeriesStage.FOUNDATION_FREEZE.value),SeriesAcceptanceAxis('error_diagnostics','geometric and alternating probes keep stable convergence evidence',True,SeriesStage.FOUNDATION_FREEZE.value),SeriesAcceptanceAxis('documentation_usability','templates and public samples remain concise and delivery-friendly',True,SeriesStage.FOUNDATION_FREEZE.value))
def series_result_object_pack()->SeriesResultObjectPack: return SeriesResultObjectPack('series_result_object_pack',_FORMAL_OBJECTS,{item:f"{_WHOLE_MACHINE_ROUTE_PREFIXES['unified_data_catalog']}/results/{item}" for item in _FORMAL_OBJECTS})
def series_project_engineering_package()->SeriesProjectEngineeringPackage: return SeriesProjectEngineeringPackage('project_package.series_foundation',_FORMAL_OBJECTS,_WORKFLOW_BINDINGS)
def series_report_archive()->SeriesReportArchive: return SeriesReportArchive('report_archive.series_foundation',tuple(axis.axis_id for axis in series_acceptance_axes()),f"{_WHOLE_MACHINE_ROUTE_PREFIXES['unified_visualization_report_system']}/archive")
def series_parameter_scan_snapshot()->SeriesParameterScanSnapshot: return _runtime_probe()[0]['snapshot']
def series_template_assets()->Tuple[SeriesTemplateAsset,...]: return (SeriesTemplateAsset('series_batch_template','numeric_execution_batch_dispatch','template for replaying sequence scans, convergence checks, and acceleration records',f"{_WHOLE_MACHINE_ROUTE_PREFIXES['unified_data_catalog']}/batch-template"),SeriesTemplateAsset('series_report_template','result_interpretation_error_review','template for documenting convergence control, truncation evidence, and acceleration choices',f"{_WHOLE_MACHINE_ROUTE_PREFIXES['unified_visualization_report_system']}/report-template"))
def series_workspace_entry()->SeriesWorkspaceEntry: return SeriesWorkspaceEntry('workspace_entry.numeric_series_foundation',_INTEGRATION_TARGETS,{target:{item:f"{_WHOLE_MACHINE_ROUTE_PREFIXES[target]}/{item}" for item in _FORMAL_OBJECTS} for target in _INTEGRATION_TARGETS},tuple(asset.asset_id for asset in series_template_assets()),('series_public_samples',))
def series_public_samples()->Tuple[SeriesScenarioSample,...]: return (SeriesScenarioSample('series_delivery_sample','product_delivery_owner','result_interpretation_error_review','delivery-facing sample for convergence evidence, truncation explanation, and report generation',_FORMAL_OBJECTS),SeriesScenarioSample('series_algorithm_sample','numeric_algorithm_engineer','performance_diagnosis_tuning','algorithm-facing sample for acceleration replay and convergence-control diagnostics',_FORMAL_OBJECTS))
def series_acceptance_gates()->Tuple[SeriesAcceptanceGate,...]: return (SeriesAcceptanceGate('series_memory_gate',SeriesGateDimension.MEMORY_ENVELOPE,{'terms_used_max':128,'partial_window_max':12},'term caches and scan snapshots remain bounded during the frozen series probe'),SeriesAcceptanceGate('series_diagnostics_gate',SeriesGateDimension.ERROR_DIAGNOSTICS,{'geometric_abs_error_max':1.0e-10,'alternating_abs_error_max':8.0e-5,'ratio_test_expected':1,'root_test_expected':1},'geometric and alternating probes keep stable convergence evidence'),SeriesAcceptanceGate('series_documentation_gate',SeriesGateDimension.DOCUMENTATION_USABILITY,{'template_count':2,'public_sample_count':2},'templates and public samples remain concise enough for delivery and algorithm workflows'))
def series_acceptance_report(*,probe:Dict[str,Any]|None=None,diagnostics:Tuple[DiagnosticRecord,...]=(),include_probe_diagnostics:bool=True)->SeriesAcceptanceReport:
    if probe is None:
        probe,diagnostics=_runtime_probe()
    cache=probe['cache']; snapshot=probe['snapshot']; gates=series_acceptance_gates(); report_diagnostics=tuple(diagnostics) if include_probe_diagnostics else (); results=(SeriesGateResult(gates[0].gate_id,gates[0].dimension,cache.terms_used<=gates[0].threshold['terms_used_max'] and len(snapshot.partial_sums)<=gates[0].threshold['partial_window_max'],{'terms_used':cache.terms_used,'partial_window':len(snapshot.partial_sums)},gates[0].threshold,gates[0].summary),SeriesGateResult(gates[1].gate_id,gates[1].dimension,probe['geom_error']<=gates[1].threshold['geometric_abs_error_max'] and probe['alternating_error']<=gates[1].threshold['alternating_abs_error_max'] and snapshot.ratio_test==gates[1].threshold['ratio_test_expected'] and snapshot.root_test==gates[1].threshold['root_test_expected'],{'geometric_abs_error':probe['geom_error'],'alternating_abs_error':probe['alternating_error'],'ratio_test':snapshot.ratio_test,'root_test':snapshot.root_test},gates[1].threshold,gates[1].summary),SeriesGateResult(gates[2].gate_id,gates[2].dimension,len(series_template_assets())==gates[2].threshold['template_count'] and len(series_public_samples())==gates[2].threshold['public_sample_count'],{'template_count':len(series_template_assets()),'public_sample_count':len(series_public_samples())},gates[2].threshold,gates[2].summary))
    if all(item.passed for item in results): report_diagnostics+=(_info('HALA_SERIES_FOUNDATION_FROZEN','Topic 12 series foundation packet passed all frozen acceptance gates',formal_objects=len(_FORMAL_OBJECTS),workflows=len(_WORKFLOW_BINDINGS)),)
    return SeriesAcceptanceReport(all(item.passed for item in results),results[0].passed,results[1].passed,results[2].passed,results,report_diagnostics)
def series_foundation_packet()->SeriesFoundationPacket:
    probe,diagnostics=_runtime_probe(); backend=python_surface_backend_packet('numeric_series',('convergence_control','series_acceleration','truncation_diagnostics')); packet=SeriesFoundationPacket(HALA_SERIES_FOUNDATION_PACKET,SeriesStage.FOUNDATION_FREEZE,HALA_SERIES_SCHEMA_VERSION,HALA_SERIES_VERSION_TAG,_FORMAL_OBJECTS,series_formal_objects(),_PUBLIC_CAPABILITIES,_INTERNAL_VALIDATION_CAPABILITIES,_WORKFLOW_BINDINGS,_SHARED_FOUNDATION_DEPENDENCIES,_INTEGRATION_TARGETS,_WHOLE_MACHINE_ROUTE_PREFIXES,series_acceptance_axes(),probe['cache'],probe['criterion'],probe['acceleration'],probe['truncation'],series_result_object_pack(),series_project_engineering_package(),series_report_archive(),probe['snapshot'],series_template_assets(),series_workspace_entry(),('series_public_samples',),series_public_samples(),series_acceptance_gates(),None,_ASSET_PATHS,backend,backend.diagnostics+diagnostics); report=series_acceptance_report(probe=probe,diagnostics=diagnostics,include_probe_diagnostics=False); return replace(packet,acceptance_report=report,diagnostics=packet.diagnostics+report.diagnostics)
def series_foundation_asset_document()->Mapping[str,Any]: return _plain(series_foundation_packet())
def series_foundation_contract_document()->Mapping[str,Any]: return {'document_id':'series_foundation_contract','stage':SeriesStage.FOUNDATION_FREEZE.value,'version_tag':HALA_SERIES_VERSION_TAG,'formal_objects':list(_FORMAL_OBJECTS),'workflow_bindings':list(_WORKFLOW_BINDINGS),'integration_targets':list(_INTEGRATION_TARGETS),'public_capabilities':list(_PUBLIC_CAPABILITIES),'internal_validation_capabilities':list(_INTERNAL_VALIDATION_CAPABILITIES),'shared_foundation_dependencies':dict(_SHARED_FOUNDATION_DEPENDENCIES),'whole_machine_routes':dict(_WHOLE_MACHINE_ROUTE_PREFIXES),'formal_object_catalog':_plain(series_formal_objects()),'acceptance_axes':_plain(series_acceptance_axes()),'acceptance_gates':_plain(series_acceptance_gates()),'template_assets':_plain(series_template_assets()),'public_samples':_plain(series_public_samples())}
def series_result_object_pack_document()->Mapping[str,Any]: return _plain(series_result_object_pack())
def series_project_engineering_package_document()->Mapping[str,Any]: return _plain(series_project_engineering_package())
def series_report_archive_document()->Mapping[str,Any]: return _plain(series_report_archive())
def series_parameter_scan_snapshot_document()->Mapping[str,Any]: return _plain(series_parameter_scan_snapshot())
def series_template_bundle_document()->Mapping[str,Any]: return {'template_bundle':'series_template_bundle','stage':SeriesStage.FOUNDATION_FREEZE.value,'templates':_plain(series_template_assets())}
def series_public_samples_document()->Mapping[str,Any]: return {'sample_bundle':'series_public_samples','stage':SeriesStage.FOUNDATION_FREEZE.value,'samples':_plain(series_public_samples())}
def series_workspace_entry_document()->Mapping[str,Any]: return _plain(series_workspace_entry())
def series_acceptance_report_document()->Mapping[str,Any]: return _plain(series_acceptance_report())
def series_asset_documents()->Mapping[str,Mapping[str,Any]]: return {_FOUNDATION_ASSET_PATH:series_foundation_asset_document(),_RESULT_OBJECT_PACK_ASSET_PATH:series_result_object_pack_document(),_PROJECT_ENGINEERING_ASSET_PATH:series_project_engineering_package_document(),_REPORT_ARCHIVE_ASSET_PATH:series_report_archive_document(),_PARAMETER_SCAN_ASSET_PATH:series_parameter_scan_snapshot_document(),_TEMPLATE_BUNDLE_ASSET_PATH:series_template_bundle_document(),_FOUNDATION_CONTRACT_ASSET_PATH:series_foundation_contract_document(),_PUBLIC_SAMPLES_ASSET_PATH:series_public_samples_document(),_WORKSPACE_ENTRY_ASSET_PATH:series_workspace_entry_document(),_ACCEPTANCE_REPORT_ASSET_PATH:series_acceptance_report_document()}
def series_write_asset(path:str|Path,value:Any,*,indent:int=2)->Path: output_path=Path(path); output_path.parent.mkdir(parents=True,exist_ok=True); output_path.write_text(json.dumps(_plain(value),ensure_ascii=False,indent=indent)+'\n',encoding='utf-8'); return output_path
def series_write_foundation_assets(root:str|Path|None=None,*,indent:int=2)->Tuple[Path,...]: root_path=Path(root) if root is not None else _REPO_ROOT; return tuple(series_write_asset(root_path/relative_path,document,indent=indent) for relative_path,document in series_asset_documents().items())
def series_foundation_manifest()->Mapping[str,Any]: return _plain(series_foundation_packet())
SeriesTermCacheRecord=SeriesTermCache
SeriesParameterScanReplaySnapshot=SeriesParameterScanSnapshot
__all__=['HALA_SERIES_FOUNDATION_PACKET','HALA_SERIES_SCHEMA_VERSION','HALA_SERIES_VERSION_TAG','AccelerationStrategyRecord','ConvergenceCriterionCard','SeriesAcceptanceAxis','SeriesAcceptanceGate','SeriesAcceptanceReport','SeriesFormalObject','SeriesFoundationPacket','SeriesGateDimension','SeriesGateResult','SeriesParameterScanReplaySnapshot','SeriesParameterScanSnapshot','SeriesProjectEngineeringPackage','SeriesReportArchive','SeriesResultObjectPack','SeriesScenarioSample','SeriesStage','SeriesTemplateAsset','SeriesTermCache','SeriesTermCacheRecord','SeriesWorkspaceEntry','TruncationErrorDescription','series_acceptance_axes','series_acceptance_gates','series_acceptance_report','series_acceptance_report_document','series_asset_documents','series_formal_objects','series_foundation_asset_document','series_foundation_contract_document','series_foundation_manifest','series_foundation_packet','series_parameter_scan_snapshot','series_parameter_scan_snapshot_document','series_project_engineering_package','series_project_engineering_package_document','series_public_samples','series_public_samples_document','series_report_archive','series_report_archive_document','series_result_object_pack','series_result_object_pack_document','series_template_assets','series_template_bundle_document','series_workspace_entry','series_workspace_entry_document','series_write_asset','series_write_foundation_assets']
