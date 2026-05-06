"""
系统信息收集工具
"""
import platform
import os
import sys
import subprocess
from typing import Dict, Any, Optional
import psutil


def get_cpu_info() -> Dict[str, Any]:
    """获取CPU信息"""
    info = {
        'processor': platform.processor(),
        'architecture': platform.machine(),
        'cores_physical': psutil.cpu_count(logical=False),
        'cores_logical': psutil.cpu_count(logical=True),
        'frequency_mhz': psutil.cpu_freq().current if psutil.cpu_freq() else None,
    }

    # 尝试获取更详细的CPU信息
    try:
        if platform.system() == 'Linux':
            with open('/proc/cpuinfo', 'r') as f:
                for line in f:
                    if 'model name' in line:
                        info['model_name'] = line.split(':')[1].strip()
                        break
        elif platform.system() == 'Windows':
            result = subprocess.run(['wmic', 'cpu', 'get', 'name'],
                                  capture_output=True, text=True)
            lines = result.stdout.strip().split('\n')
            if len(lines) > 1:
                info['model_name'] = lines[1].strip()
    except:
        pass

    return info


def get_memory_info() -> Dict[str, Any]:
    """获取内存信息"""
    mem = psutil.virtual_memory()
    return {
        'total_gb': mem.total / (1024**3),
        'available_gb': mem.available / (1024**3),
        'used_gb': mem.used / (1024**3),
        'percent': mem.percent,
    }


def get_gpu_info() -> Dict[str, Any]:
    """获取GPU信息"""
    gpu_info = {
        'available': False,
        'devices': [],
    }

    # 尝试CUDA
    try:
        import torch
        if torch.cuda.is_available():
            gpu_info['available'] = True
            gpu_info['backend'] = 'CUDA'
            gpu_info['device_count'] = torch.cuda.device_count()
            for i in range(torch.cuda.device_count()):
                props = torch.cuda.get_device_properties(i)
                gpu_info['devices'].append({
                    'id': i,
                    'name': props.name,
                    'compute_capability': f"{props.major}.{props.minor}",
                    'total_memory_gb': props.total_memory / (1024**3),
                })
    except:
        pass

    # 尝试nvidia-smi
    if not gpu_info['available']:
        try:
            result = subprocess.run(['nvidia-smi', '--query-gpu=name,memory.total',
                                   '--format=csv,noheader'],
                                  capture_output=True, text=True)
            if result.returncode == 0:
                gpu_info['available'] = True
                gpu_info['backend'] = 'NVIDIA'
                for line in result.stdout.strip().split('\n'):
                    parts = line.split(',')
                    if len(parts) == 2:
                        gpu_info['devices'].append({
                            'name': parts[0].strip(),
                            'memory': parts[1].strip(),
                        })
        except:
            pass

    return gpu_info


def get_python_info() -> Dict[str, Any]:
    """获取Python环境信息"""
    return {
        'version': sys.version,
        'implementation': platform.python_implementation(),
        'compiler': platform.python_compiler(),
    }


def get_library_versions() -> Dict[str, str]:
    """获取关键库的版本"""
    versions = {}

    libraries = [
        'numpy', 'scipy', 'torch', 'tensorflow',
        'numba', 'cupy', 'jax', 'mkl',
    ]

    for lib in libraries:
        try:
            module = __import__(lib)
            versions[lib] = getattr(module, '__version__', 'unknown')
        except ImportError:
            versions[lib] = 'not installed'

    return versions


def get_compiler_info() -> Dict[str, Any]:
    """获取编译器信息"""
    info = {}

    # GCC
    try:
        result = subprocess.run(['gcc', '--version'],
                              capture_output=True, text=True)
        if result.returncode == 0:
            info['gcc'] = result.stdout.split('\n')[0]
    except:
        pass

    # Clang
    try:
        result = subprocess.run(['clang', '--version'],
                              capture_output=True, text=True)
        if result.returncode == 0:
            info['clang'] = result.stdout.split('\n')[0]
    except:
        pass

    # MSVC
    try:
        result = subprocess.run(['cl'],
                              capture_output=True, text=True)
        if 'Microsoft' in result.stderr:
            lines = result.stderr.split('\n')
            info['msvc'] = lines[0] if lines else 'unknown'
    except:
        pass

    return info


def get_system_info() -> Dict[str, Any]:
    """
    获取完整的系统信息

    Returns:
        包含系统信息的字典
    """
    return {
        'platform': {
            'system': platform.system(),
            'release': platform.release(),
            'version': platform.version(),
            'machine': platform.machine(),
        },
        'cpu': get_cpu_info(),
        'memory': get_memory_info(),
        'gpu': get_gpu_info(),
        'python': get_python_info(),
        'libraries': get_library_versions(),
        'compilers': get_compiler_info(),
        'environment': {
            'OMP_NUM_THREADS': os.environ.get('OMP_NUM_THREADS', 'not set'),
            'MKL_NUM_THREADS': os.environ.get('MKL_NUM_THREADS', 'not set'),
            'CUDA_VISIBLE_DEVICES': os.environ.get('CUDA_VISIBLE_DEVICES', 'not set'),
        }
    }
