"""
HaLa Python Package Configuration
==================================

Enhanced setup.py with comprehensive build configuration for:
- Python bindings (pybind11)
- C API for FFI
- Type hints generation
- Documentation
- Cross-platform wheel building
"""

import os
import sys
import subprocess
import shutil
from pathlib import Path
from setuptools import setup, Extension, find_packages
from setuptools.command.build_ext import build_ext

class CMakeExtension(Extension):
    """Extension that uses CMake to build"""
    def __init__(self, name, sourcedir=''):
        super().__init__(name, sources=[])
        self.sourcedir = os.path.abspath(sourcedir)


class CMakeBuild(build_ext):
    """Custom build_ext that invokes CMake"""

    def build_extension(self, ext):
        if not isinstance(ext, CMakeExtension):
            super().build_extension(ext)
            return

        extdir = Path(self.get_ext_fullpath(ext.name)).parent.resolve()

        # CMake configuration
        cmake_args = [
            f'-DCMAKE_LIBRARY_OUTPUT_DIRECTORY={extdir}',
            f'-DPYTHON_EXECUTABLE={sys.executable}',
            f'-DCMAKE_BUILD_TYPE={"Debug" if self.debug else "Release"}',
            '-DHALA_BUILD_PYTHON=ON',
            '-DHALA_BUILD_TESTS=OFF',
            '-DHALA_BUILD_SHARED=ON',
        ]

        # Build configuration
        build_args = ['--config', 'Debug' if self.debug else 'Release']

        if sys.platform.startswith('win'):
            cmake_args += ['-DCMAKE_LIBRARY_OUTPUT_DIRECTORY_RELEASE=' + str(extdir)]
            if sys.maxsize > 2**32:
                cmake_args += ['-A', 'x64']
            build_args += ['--', '/m']
        else:
            cmake_args += ['-DCMAKE_BUILD_TYPE=' + ('Debug' if self.debug else 'Release')]
            build_args += ['--', '-j4']

        env = os.environ.copy()
        env['CXXFLAGS'] = f'{env.get("CXXFLAGS", "")} -DVERSION_INFO=\\"{self.distribution.get_version()}\\"'

        # Build directory
        build_temp = Path(self.build_temp)
        build_temp.mkdir(parents=True, exist_ok=True)

        # Configure
        subprocess.check_call(
            ['cmake', ext.sourcedir] + cmake_args,
            cwd=build_temp,
            env=env
        )

        # Build
        subprocess.check_call(
            ['cmake', '--build', '.'] + build_args,
            cwd=build_temp
        )


# Read long description
readme_file = Path(__file__).parent / 'README.md'
long_description = readme_file.read_text(encoding='utf-8') if readme_file.exists() else ''

# Package metadata
setup(
    name='hala',
    version='0.2.0',
    author='HaLa Contributors',
    author_email='hala@example.com',
    description='High-performance scientific computing library',
    long_description=long_description,
    long_description_content_type='text/markdown',
    url='https://github.com/hala-project/hala',

    # Package discovery
    packages=find_packages(where='src'),
    package_dir={'': 'src'},

    # Extensions
    ext_modules=[
        CMakeExtension('hala._hala_core'),
        CMakeExtension('hala._hala_numeric'),
        CMakeExtension('hala._hala_signal'),
        CMakeExtension('hala._hala_ml'),
    ],

    # Build system
    cmdclass={'build_ext': CMakeBuild},

    # Dependencies
    install_requires=[
        'numpy>=1.20.0',
        'scipy>=1.7.0',
    ],

    extras_require={
        'dev': [
            'pytest>=7.0.0',
            'pytest-cov>=3.0.0',
            'black>=22.0.0',
            'mypy>=0.950',
            'pybind11-stubgen>=0.10.0',
        ],
        'docs': [
            'sphinx>=4.0.0',
            'sphinx-rtd-theme>=1.0.0',
            'breathe>=4.30.0',
        ],
        'viz': [
            'matplotlib>=3.5.0',
            'plotly>=5.0.0',
        ],
        'ml': [
            'scikit-learn>=1.0.0',
            'pandas>=1.3.0',
        ],
    },

    # Package data
    package_data={
        'hala': [
            '*.pyi',  # Type stubs
            'py.typed',  # PEP 561 marker
            '*.dll',
            '*.so',
            '*.dylib',
            '*.pyd',
        ],
    },

    # Metadata
    classifiers=[
        'Development Status :: 3 - Alpha',
        'Intended Audience :: Science/Research',
        'Intended Audience :: Developers',
        'License :: OSI Approved :: Apache Software License',
        'Programming Language :: Python :: 3',
        'Programming Language :: Python :: 3.9',
        'Programming Language :: Python :: 3.10',
        'Programming Language :: Python :: 3.11',
        'Programming Language :: Python :: 3.12',
        'Programming Language :: C',
        'Programming Language :: C++',
        'Topic :: Scientific/Engineering',
        'Topic :: Scientific/Engineering :: Mathematics',
        'Topic :: Software Development :: Libraries',
        'Operating System :: OS Independent',
    ],

    python_requires='>=3.9',
    zip_safe=False,

    # Entry points
    entry_points={
        'console_scripts': [
            'hala=hala.cli:main',
        ],
    },

    # Project URLs
    project_urls={
        'Documentation': 'https://hala.readthedocs.io',
        'Source': 'https://github.com/hala-project/hala',
        'Tracker': 'https://github.com/hala-project/hala/issues',
    },
)
