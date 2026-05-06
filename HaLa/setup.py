"""
Build HaLa with the top-level CMake graph and optional Rust/Zig extensions.
"""

import os
import shlex
import shutil
import subprocess
import sys
import sysconfig
import tempfile
import time
from pathlib import Path

from setuptools import Extension, find_packages, setup
from setuptools.command.bdist_wheel import (
    WheelFile,
    bdist_wheel as bdist_wheel_orig,
    log,
    safer_name,
    safer_version,
)
from setuptools.command.build import build as build_orig
from setuptools.command.build_ext import build_ext
from setuptools.command.build_py import build_py


class CMakeExtension(Extension):
    def __init__(self, name: str, sourcedir: str = ""):
        super().__init__(name, sources=[])
        self.sourcedir = os.fspath(Path(sourcedir).resolve())


class CMakeBuild(build_ext):
    def build_extension(self, ext):
        ext_fullpath = Path(self.get_ext_fullpath(ext.name)).resolve()
        extdir = ext_fullpath.parent
        extdir.mkdir(parents=True, exist_ok=True)
        self._remove_expected_artifacts(extdir, ext_fullpath.name)
        cfg = "Debug" if self.debug else "Release"

        cmake_executable = self._find_cmake_executable()
        ninja_executable = self._find_ninja_executable()
        pybind11_dir = self._find_pybind11_cmake_dir()
        c_compiler = self._find_cmake_compiler_executable("c")
        cxx_compiler = self._find_cmake_compiler_executable("cxx")
        has_cargo = shutil.which("cargo") is not None
        has_zig = shutil.which("zig") is not None

        build_temp_root = self._resolve_cmake_build_temp_root(
            Path(self.build_temp),
            c_compiler,
            cxx_compiler,
        )
        build_temp_root.mkdir(parents=True, exist_ok=True)
        build_temp = Path(
            tempfile.mkdtemp(
                prefix=f"{ext.name.replace('.', '_')}_",
                dir=os.fspath(build_temp_root),
            )
        )

        # Stage native artifacts in the CMake temp tree and copy them into
        # setuptools' wheel layout only after the native build has completed.
        python_artifact_dir = self._resolve_python_artifact_dir(build_temp)
        python_artifact_dir.mkdir(parents=True, exist_ok=True)
        native_archive_dir = build_temp / "native-archives"
        native_archive_dir.mkdir(parents=True, exist_ok=True)

        # Wheel builds only need the phase-1 runtime/native bridge surface.
        cmake_args = [
            f"-DPYTHON_EXECUTABLE={sys.executable}",
            f"-DPython_EXECUTABLE={sys.executable}",
            f"-DPython3_EXECUTABLE={sys.executable}",
            f"-DCMAKE_BUILD_TYPE={cfg}",
            "-DHALA_BUILD_PYTHON=ON",
            "-DHALA_BUILD_TESTS=OFF",
            "-DHALA_BUILD_SHARED=ON",
            "-DHALA_BUILD_LEGACY_RUNTIME=OFF",
            f"-DHALA_BUILD_RUST={'ON' if has_cargo else 'OFF'}",
            f"-DHALA_BUILD_ZIG={'ON' if has_zig else 'OFF'}",
            f"-DHALA_RUST_PROFILE={'release' if cfg == 'Release' else 'debug'}",
            f"-DHALA_ZIG_OPTIMIZE={'ReleaseFast' if cfg == 'Release' else 'Debug'}",
            *self._cmake_output_args(python_artifact_dir, native_archive_dir),
        ]
        if c_compiler:
            cmake_args.append(f"-DCMAKE_C_COMPILER={c_compiler}")
        if cxx_compiler:
            cmake_args.append(f"-DCMAKE_CXX_COMPILER={cxx_compiler}")

        if pybind11_dir:
            cmake_args.append(f"-Dpybind11_DIR={pybind11_dir}")

        configure_args = []
        requested_generator = os.environ.get("CMAKE_GENERATOR")
        if not requested_generator:
            # Prefer Ninja whenever it is available. The MinGW Makefiles
            # generator has shown flaky configure behavior under pip wheel on
            # Windows with the current CMake/GCC stack, while serialized Ninja
            # builds remain stable in this repo.
            if ninja_executable:
                configure_args.extend(["-G", "Ninja", f"-DCMAKE_MAKE_PROGRAM={ninja_executable}"])
                requested_generator = "Ninja"
            elif self._is_mingw_toolchain(c_compiler, cxx_compiler):
                configure_args.extend(["-G", "MinGW Makefiles"])
                requested_generator = "MinGW Makefiles"
                mingw_make = self._find_mingw_make_executable(c_compiler, cxx_compiler)
                if mingw_make:
                    configure_args.append(f"-DCMAKE_MAKE_PROGRAM={mingw_make}")

        self._reset_cmake_cache_if_generator_mismatch(build_temp, requested_generator)

        build_env = os.environ.copy()
        if c_compiler:
            build_env.setdefault("CC", c_compiler)
        if cxx_compiler:
            build_env.setdefault("CXX", cxx_compiler)

        subprocess.run(
            [cmake_executable, *configure_args, ext.sourcedir, *cmake_args],
            cwd=build_temp,
            check=True,
            env=build_env,
        )
        build_args = [
            "--build",
            ".",
            "--config",
            cfg,
            "--parallel",
            str(self._resolve_build_parallelism(build_temp)),
        ]
        subprocess.run([cmake_executable, *build_args], cwd=build_temp, check=True, env=build_env)

        self._copy_expected_artifacts(build_temp, extdir, ext_fullpath.name)

        if os.environ.get("HALA_MATURIN_DEVELOP") == "1":
            self._try_maturin_develop()

    @staticmethod
    def _resolve_python_artifact_dir(build_temp: Path) -> Path:
        return build_temp / "python-artifacts"

    @staticmethod
    def _cmake_output_args(python_artifact_dir: Path, native_archive_dir: Path):
        args = [
            f"-DCMAKE_LIBRARY_OUTPUT_DIRECTORY={python_artifact_dir}",
            f"-DCMAKE_RUNTIME_OUTPUT_DIRECTORY={python_artifact_dir}",
            f"-DCMAKE_ARCHIVE_OUTPUT_DIRECTORY={native_archive_dir}",
            f"-DHALA_PYTHON_PACKAGE_DIR={python_artifact_dir}",
        ]
        for config in ("DEBUG", "RELEASE", "RELWITHDEBINFO", "MINSIZEREL"):
            archive_dir = native_archive_dir / config.lower()
            args.extend(
                [
                    f"-DCMAKE_LIBRARY_OUTPUT_DIRECTORY_{config}={python_artifact_dir}",
                    f"-DCMAKE_RUNTIME_OUTPUT_DIRECTORY_{config}={python_artifact_dir}",
                    f"-DCMAKE_ARCHIVE_OUTPUT_DIRECTORY_{config}={archive_dir}",
                ]
            )
        return args

    @staticmethod
    def _find_cmake_executable() -> str:
        exe_name = "cmake.exe" if sys.platform == "win32" else "cmake"
        candidates = []

        env_override = os.environ.get("CMAKE_EXECUTABLE")
        if env_override:
            candidates.append(Path(env_override))

        scripts_dir = sysconfig.get_path("scripts")
        if scripts_dir:
            candidates.append(Path(scripts_dir) / exe_name)

        candidates.append(Path(sys.executable).resolve().with_name(exe_name))

        cmake_from_path = shutil.which("cmake")
        if cmake_from_path:
            candidates.append(Path(cmake_from_path))

        try:
            import cmake as cmake_package
        except ImportError:
            cmake_package = None

        if cmake_package is not None:
            cmake_bin_dir = getattr(cmake_package, "CMAKE_BIN_DIR", None)
            if cmake_bin_dir:
                candidates.append(Path(cmake_bin_dir) / exe_name)

        if sys.platform == "win32":
            candidates.extend(
                [
                    Path(r"C:\Program Files\CMake\bin\cmake.exe"),
                    Path(r"C:\Program Files (x86)\CMake\bin\cmake.exe"),
                    Path(r"C:\Program Files\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"),
                    Path(r"C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"),
                    Path(r"C:\Program Files\Microsoft Visual Studio\2022\Professional\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"),
                    Path(r"C:\Program Files\Microsoft Visual Studio\2022\Enterprise\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"),
                ]
            )

        seen = set()
        for candidate in candidates:
            if not candidate:
                continue
            candidate = candidate.resolve()
            if candidate in seen:
                continue
            seen.add(candidate)
            if candidate.exists():
                return os.fspath(candidate)

        raise RuntimeError(
            "CMake executable not found. Install cmake or set CMAKE_EXECUTABLE."
        )

    @staticmethod
    def _reset_cmake_cache_if_generator_mismatch(build_temp: Path, requested_generator: str | None):
        if not requested_generator:
            return

        cache_file = build_temp / "CMakeCache.txt"
        if not cache_file.exists():
            return

        try:
            cache_text = cache_file.read_text(encoding="utf-8", errors="ignore")
        except OSError:
            return

        marker = "CMAKE_GENERATOR:INTERNAL="
        current_generator = None
        for line in cache_text.splitlines():
            if line.startswith(marker):
                current_generator = line[len(marker):].strip()
                break

        if not current_generator or current_generator == requested_generator:
            return

        shutil.rmtree(build_temp, ignore_errors=True)
        build_temp.mkdir(parents=True, exist_ok=True)

    @staticmethod
    def _read_cmake_cache_value(cache_file: Path, key: str) -> str | None:
        if not cache_file.exists():
            return None

        try:
            for line in cache_file.read_text(encoding="utf-8", errors="ignore").splitlines():
                if line.startswith(key):
                    return line.split("=", 1)[1].strip()
        except OSError:
            return None

        return None

    @classmethod
    def _resolve_build_parallelism(cls, build_temp: Path) -> int:
        override = os.environ.get("HALA_CMAKE_BUILD_PARALLEL")
        if override:
            try:
                return max(1, int(override))
            except ValueError:
                pass

        default_jobs = os.cpu_count() or 1
        if sys.platform != "win32":
            return default_jobs

        cache_file = build_temp / "CMakeCache.txt"
        generator = cls._read_cmake_cache_value(cache_file, "CMAKE_GENERATOR:INTERNAL")
        cxx_compiler = cls._read_cmake_cache_value(cache_file, "CMAKE_CXX_COMPILER:FILEPATH")
        if not cxx_compiler:
            cxx_compiler = cls._read_cmake_cache_value(cache_file, "CMAKE_CXX_COMPILER:STRING")
        c_compiler = cls._read_cmake_cache_value(cache_file, "CMAKE_C_COMPILER:FILEPATH")
        if not c_compiler:
            c_compiler = cls._read_cmake_cache_value(cache_file, "CMAKE_C_COMPILER:STRING")
        compiler_path = (cxx_compiler or c_compiler or "").lower()

        # Windows MinGW packaging on this repo has shown response-file and
        # dependency-file races under parallel builds across multiple CMake
        # generators. Keep the installed-wheel lane serial unless explicitly
        # overridden by HALA_CMAKE_BUILD_PARALLEL.
        if cls._is_mingw_toolchain(c_compiler, cxx_compiler):
            return 1

        return default_jobs

    @staticmethod
    def _find_ninja_executable() -> str | None:
        exe_name = "ninja.exe" if sys.platform == "win32" else "ninja"
        candidates = []

        scripts_dir = sysconfig.get_path("scripts")
        if scripts_dir:
            candidates.append(Path(scripts_dir) / exe_name)

        ninja_from_path = shutil.which("ninja")
        if ninja_from_path:
            candidates.append(Path(ninja_from_path))

        seen = set()
        for candidate in candidates:
            if not candidate:
                continue
            candidate = candidate.resolve()
            if candidate in seen:
                continue
            seen.add(candidate)
            if candidate.exists():
                return os.fspath(candidate)

        return None

    @classmethod
    def _resolve_cmake_build_temp_root(
        cls,
        default_root: Path,
        *compiler_paths: str | None,
    ) -> Path:
        override = os.environ.get("HALA_CMAKE_BUILD_ROOT")
        if override:
            return Path(override).expanduser()

        if cls._is_mingw_toolchain(*compiler_paths):
            return Path(__file__).resolve().parent / ".tmp" / "wheel"

        return default_root

    @staticmethod
    def _is_mingw_toolchain(*compiler_paths: str | None) -> bool:
        if sys.platform != "win32":
            return False

        for compiler_path in compiler_paths:
            if not compiler_path:
                continue

            compiler = Path(compiler_path)
            normalized_parts = {part.lower() for part in compiler.parts}
            if any("mingw" in part for part in normalized_parts):
                return True

            if compiler.name.lower() in {"gcc.exe", "g++.exe", "gcc", "g++", "c++.exe", "c++"}:
                sibling_make = compiler.with_name("mingw32-make.exe")
                if sibling_make.exists():
                    return True

        return False

    @classmethod
    def _find_mingw_make_executable(cls, *compiler_paths: str | None) -> str | None:
        for env_var in ("CMAKE_MAKE_PROGRAM", "MAKE"):
            resolved = cls._resolve_executable_override(os.environ.get(env_var))
            if resolved:
                return resolved

        for compiler_path in compiler_paths:
            if not compiler_path:
                continue

            candidate = Path(compiler_path).with_name("mingw32-make.exe")
            if candidate.exists():
                return os.fspath(candidate.resolve())

        resolved = shutil.which("mingw32-make")
        if resolved:
            return os.fspath(Path(resolved).resolve())

        return None

    @staticmethod
    def _resolve_executable_override(value: str | None) -> str | None:
        if not value:
            return None

        try:
            parts = shlex.split(value, posix=os.name != "nt")
        except ValueError:
            parts = [value]
        if not parts:
            return None

        candidate = Path(parts[0])
        if candidate.exists():
            return os.fspath(candidate.resolve())

        resolved = shutil.which(parts[0])
        if resolved:
            return os.fspath(Path(resolved).resolve())

        return None

    @classmethod
    def _find_cmake_compiler_executable(cls, language: str) -> str | None:
        if language == "c":
            env_vars = ("CMAKE_C_COMPILER", "CC")
            executable_names = ("gcc", "clang", "cc", "cl")
        elif language == "cxx":
            env_vars = ("CMAKE_CXX_COMPILER", "CXX")
            executable_names = ("g++", "clang++", "c++", "cl")
        else:
            raise ValueError(f"unsupported compiler language: {language}")

        for env_var in env_vars:
            resolved = cls._resolve_executable_override(os.environ.get(env_var))
            if resolved:
                return resolved

        for executable_name in executable_names:
            resolved = shutil.which(executable_name)
            if resolved:
                return os.fspath(Path(resolved).resolve())

        return None

    @staticmethod
    def _find_pybind11_cmake_dir():
        try:
            import pybind11
        except ImportError:
            return None

        get_cmake_dir = getattr(pybind11, "get_cmake_dir", None)
        if callable(get_cmake_dir):
            return get_cmake_dir()
        return None

    @classmethod
    def _copy_expected_artifacts(cls, build_dir: Path, dest_dir: Path, ext_filename: str):
        module_candidates, rust_candidates, shared_lib_candidates, core_lib_candidates, zig_candidates = (
            cls._expected_artifact_candidates(ext_filename)
        )

        cls._copy_first_match(build_dir, module_candidates, dest_dir, ext_filename)
        cls._copy_first_match(build_dir, shared_lib_candidates, dest_dir)
        cls._copy_first_match(build_dir, core_lib_candidates, dest_dir)
        cls._copy_first_match(build_dir, rust_candidates, dest_dir, f"_hala_rust{cls._ext_suffix()}")
        cls._copy_first_match(build_dir, zig_candidates, dest_dir / "_native")

    @classmethod
    def _remove_expected_artifacts(cls, dest_dir: Path, ext_filename: str):
        module_candidates, rust_candidates, shared_lib_candidates, core_lib_candidates, zig_candidates = (
            cls._expected_artifact_candidates(ext_filename)
        )

        for candidate in (*module_candidates, *shared_lib_candidates, *core_lib_candidates, *rust_candidates):
            try:
                (dest_dir / candidate).unlink()
            except FileNotFoundError:
                pass

        native_dir = dest_dir / "_native"
        for candidate in zig_candidates:
            try:
                (native_dir / candidate).unlink()
            except FileNotFoundError:
                pass

    @classmethod
    def _expected_artifact_candidates(cls, ext_filename: str):
        ext_suffix = cls._ext_suffix()

        module_candidates = [ext_filename]
        if sys.platform == "win32":
            module_candidates.append("_hala_core.pyd")
            rust_candidates = [f"_hala_rust{ext_suffix}", "_hala_rust.dll"]
            shared_lib_candidates = ["hala_c.dll", "libhala_c.dll", "libhala.dll"]
            core_lib_candidates = ["hala_core.dll", "libhala_core.dll"]
            zig_candidates = ["hala_zig.dll"]
        elif sys.platform == "darwin":
            module_candidates.append("_hala_core.so")
            rust_candidates = [f"_hala_rust{ext_suffix}", "lib_hala_rust.dylib"]
            shared_lib_candidates = ["libhala_c.dylib", "libhala.dylib"]
            core_lib_candidates = ["libhala_core.dylib"]
            zig_candidates = ["libhala_zig.dylib"]
        else:
            module_candidates.append("_hala_core.so")
            rust_candidates = [f"_hala_rust{ext_suffix}", "lib_hala_rust.so"]
            shared_lib_candidates = ["libhala_c.so", "libhala.so"]
            core_lib_candidates = ["libhala_core.so"]
            zig_candidates = ["libhala_zig.so"]

        return module_candidates, rust_candidates, shared_lib_candidates, core_lib_candidates, zig_candidates

    @staticmethod
    def _ext_suffix() -> str:
        return sysconfig.get_config_var("EXT_SUFFIX") or (
            ".pyd" if sys.platform == "win32" else ".so"
        )

    @staticmethod
    def _copy_first_match(build_dir: Path, candidate_names, dest_dir: Path, dest_name=None):
        for root, _, files in os.walk(build_dir):
            for candidate in candidate_names:
                if candidate in files:
                    dest_dir.mkdir(parents=True, exist_ok=True)
                    shutil.copy2(Path(root) / candidate, dest_dir / (dest_name or candidate))
                    return True
        return False

    @staticmethod
    def _try_maturin_develop():
        maturin = shutil.which("maturin")
        manifest = Path(__file__).with_name("Cargo.toml")
        if not maturin or not manifest.exists():
            return
        try:
            subprocess.run(
                [
                    maturin,
                    "develop",
                    "--manifest-path",
                    str(manifest),
                    "-p",
                    "hala-py",
                    "--release",
                ],
                check=True,
                capture_output=True,
            )
        except (subprocess.CalledProcessError, FileNotFoundError):
            pass


def _prune_cache_artifacts(root: Path):
    if not root.exists():
        return

    for pattern in ("*.pyc", "*.pyo"):
        for path in root.rglob(pattern):
            try:
                path.unlink()
            except OSError:
                pass

    cache_dirs = sorted(root.rglob("__pycache__"), key=lambda path: len(path.parts), reverse=True)
    for path in cache_dirs:
        shutil.rmtree(path, ignore_errors=True)


def _remove_path_robust(path: Path, attempts: int = 5) -> bool:
    for attempt in range(1, attempts + 1):
        if not path.exists():
            return True

        try:
            if path.is_dir():
                shutil.rmtree(path)
            else:
                path.unlink()
        except OSError:
            pass

        if not path.exists():
            return True

        if sys.platform == "win32":
            try:
                cmd = ["cmd", "/c"]
                if path.is_dir():
                    cmd.extend(["rmdir", "/s", "/q", os.fspath(path)])
                else:
                    cmd.extend(["del", "/f", "/q", os.fspath(path)])
                subprocess.run(
                    cmd,
                    check=False,
                    stdout=subprocess.DEVNULL,
                    stderr=subprocess.DEVNULL,
                )
            except OSError:
                pass

        if not path.exists():
            return True

        time.sleep(0.2 * attempt)

    return not path.exists()


def _copy_runtime_asset_tree(build_lib: Path, package_subdir: str, source_dir: Path):
    if not source_dir.exists():
        return

    target_dir = build_lib / Path(package_subdir)
    target_dir.mkdir(parents=True, exist_ok=True)

    for path in sorted(source_dir.rglob("*")):
        if not path.is_file():
            continue
        if "__pycache__" in path.parts or path.suffix.lower() in {".pyc", ".pyo"}:
            continue

        destination = target_dir / path.relative_to(source_dir)
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(path, destination)


def _copy_source_package_json_tree(build_lib: Path, source_root: Path):
    if not source_root.exists():
        return

    for path in sorted(source_root.rglob("*.json")):
        if not path.is_file():
            continue
        if "__pycache__" in path.parts:
            continue

        destination = build_lib / "hala" / path.relative_to(source_root)
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(path, destination)


def _resource_data_files():
    resource_root = Path("rsrc")
    if not resource_root.exists():
        return []

    purelib_root = Path(sysconfig.get_path("purelib")).resolve()
    data_root = Path(sysconfig.get_path("data")).resolve()
    try:
        # Install shared resources beside the package tree so installed
        # modules that resolve `.../site-packages/rsrc/...` can load them.
        relative_lib_root = Path(os.path.relpath(purelib_root, data_root))
    except ValueError:
        if sys.platform == "win32":
            relative_lib_root = Path("Lib") / "site-packages"
        else:
            version_tag = f"python{sys.version_info.major}.{sys.version_info.minor}"
            relative_lib_root = Path("lib") / version_tag / "site-packages"

    install_root = relative_lib_root / "rsrc"
    grouped_files = {}

    for path in sorted(resource_root.rglob("*")):
        if not path.is_file():
            continue
        if "__pycache__" in path.parts or path.suffix.lower() in {".pyc", ".pyo"}:
            continue
        target_dir = install_root / path.parent.relative_to(resource_root)
        grouped_files.setdefault(os.fspath(target_dir), []).append(os.fspath(path))

    return sorted(grouped_files.items())


def _resolve_setuptools_build_root(default_root: Path) -> Path:
    override = os.environ.get("HALA_SETUPTOOLS_BUILD_ROOT")
    if override:
        return Path(override).expanduser()

    if sys.platform == "win32":
        return Path(__file__).resolve().parent / ".tmp" / "setuptools"

    return default_root


def _new_per_run_build_dir(root: Path, *, prefix: str) -> Path:
    root.mkdir(parents=True, exist_ok=True)
    return Path(tempfile.mkdtemp(prefix=prefix, dir=os.fspath(root)))


class FilteredBuildPy(build_py):
    def build_package_data(self):
        deduped_data_files = []
        seen_destinations = set()

        for package, src_dir, build_dir, filenames in self.data_files:
            unique_filenames = []
            for filename in filenames:
                destination = os.path.normpath(os.path.join(build_dir, filename))
                if destination in seen_destinations:
                    continue
                seen_destinations.add(destination)
                unique_filenames.append(filename)

            deduped_data_files.append((package, src_dir, build_dir, unique_filenames))

        original_data_files = self.data_files
        self.data_files = deduped_data_files
        try:
            super().build_package_data()
        finally:
            self.data_files = original_data_files

    def run(self):
        build_lib = Path(self.build_lib)
        # Ensure the package root exists before setuptools starts copying the
        # pure-Python package tree into build_lib.
        (build_lib / "hala").mkdir(parents=True, exist_ok=True)
        self.force = True
        super().run()
        _copy_source_package_json_tree(build_lib, Path("src") / "hala")
        _copy_runtime_asset_tree(
            build_lib,
            "hala/control/assets",
            Path("rsrc") / "hala-control" / "assets",
        )
        _prune_cache_artifacts(build_lib)


class CleanBuild(build_orig):
    def finalize_options(self):
        shared_build_base = os.environ.get("HALA_SETUPTOOLS_BUILD_BASE")
        if shared_build_base:
            self.build_base = os.fspath(Path(shared_build_base).expanduser())
        else:
            build_root = _resolve_setuptools_build_root(Path(self.build_base or "build"))
            if sys.platform == "win32":
                self.build_base = os.fspath(_new_per_run_build_dir(build_root, prefix="build_"))
            else:
                self.build_base = os.fspath(build_root)
        super().finalize_options()

    def run(self):
        for path_name in ("build_lib", "build_temp", "build_scripts"):
            candidate = getattr(self, path_name, None)
            if not candidate:
                continue
            candidate_path = Path(candidate)
            if candidate_path.exists():
                _remove_path_robust(candidate_path)
        super().run()


class CleanBdistWheel(bdist_wheel_orig):
    def _refresh_bdist_dir(self):
        requested_bdist_dir = Path(
            self.bdist_dir or Path(self.get_finalized_command("bdist").bdist_base) / "wheel"
        )
        bdist_root = _resolve_setuptools_build_root(requested_bdist_dir.parent)
        self.bdist_dir = os.fspath(_new_per_run_build_dir(bdist_root, prefix="bdist_"))

    def finalize_options(self):
        super().finalize_options()
        if sys.platform == "win32":
            self._refresh_bdist_dir()

    def run(self):
        if sys.platform == "win32":
            self._refresh_bdist_dir()

        shared_build_base = os.environ.get("HALA_SETUPTOOLS_BUILD_BASE")
        package_build_lib = None
        bdist_dir = Path(self.bdist_dir or "")
        if bdist_dir.exists():
            if not _remove_path_robust(bdist_dir):
                raise OSError(f"unable to clear stale wheel staging directory: {bdist_dir}")
        # Windows wheel builds in this repo populate a large bdist tree with
        # many package data files. Leaving the temp tree in place is more
        # reliable than failing the build on a late cleanup race.
        self.keep_temp = True
        if sys.platform == "win32" and self.dist_info_dir:
            # PEP 517 wheel builds provide a prepared dist-info directory here,
            # but setuptools can collide with an already-staged dist-info target
            # in this repo's Windows wheel tree. Regenerating from egg-info
            # preserves stable metadata while avoiding that copytree failure.
            self.dist_info_dir = None
        if sys.platform == "win32" and not self.skip_build and os.environ.get("HALA_WHEEL_SPLIT_BUILD") != "1":
            build_env = os.environ.copy()
            build_env["HALA_WHEEL_SPLIT_BUILD"] = "1"
            shared_build_base = build_env.get("HALA_SETUPTOOLS_BUILD_BASE")
            if not shared_build_base:
                shared_build_base = os.fspath(
                    _new_per_run_build_dir(
                        _resolve_setuptools_build_root(Path("build")),
                        prefix="build_",
                    )
                )
                build_env["HALA_SETUPTOOLS_BUILD_BASE"] = shared_build_base
            os.environ["HALA_SETUPTOOLS_BUILD_BASE"] = shared_build_base
            subprocess.run([sys.executable, "setup.py", "build"], check=True, env=build_env)
            self.skip_build = True

        build_scripts = self.reinitialize_command("build_scripts")
        build_scripts.executable = "python"
        build_scripts.force = True

        build_ext = self.reinitialize_command("build_ext")
        build_ext.inplace = False

        if not self.skip_build:
            self.run_command("build")

        if shared_build_base:
            build_command = self.reinitialize_command("build", reinit_subcommands=True)
            build_command.build_base = shared_build_base
            build_command.ensure_finalized()
            package_build_lib = Path(build_command.build_lib)

        install = self.reinitialize_command("install", reinit_subcommands=True)
        install.root = self.bdist_dir
        install.compile = False
        install.skip_build = self.skip_build
        install.warn_dir = False

        install_scripts = self.reinitialize_command("install_scripts")
        install_scripts.no_ep = True

        for key in ("headers", "scripts", "data", "purelib", "platlib"):
            setattr(install, f"install_{key}", os.path.join(self.data_dir, key))

        basedir_observed = ""
        if os.name == "nt":
            basedir_observed = os.path.normpath(os.path.join(self.data_dir, ".."))
            self.install_libbase = self.install_lib = basedir_observed

        setattr(
            install,
            "install_purelib" if self.root_is_pure else "install_platlib",
            basedir_observed,
        )

        log.info(f"installing to {self.bdist_dir}")
        self.run_command("install")

        if package_build_lib:
            built_package_root = package_build_lib / "hala"
            staged_package_root = Path(self.bdist_dir) / "hala"
            if built_package_root.exists():
                if staged_package_root.exists():
                    _remove_path_robust(staged_package_root)
                shutil.copytree(built_package_root, staged_package_root)

        impl_tag, abi_tag, plat_tag = self.get_tag()
        archive_basename = f"{self.wheel_dist_name}-{impl_tag}-{abi_tag}-{plat_tag}"
        if not self.relative:
            archive_root = self.bdist_dir
        else:
            archive_root = os.path.join(
                self.bdist_dir, self._ensure_relative(install.install_base)
            )

        self.set_undefined_options("install_egg_info", ("target", "egginfo_dir"))
        distinfo_dirname = (
            f"{safer_name(self.distribution.get_name())}-"
            f"{safer_version(self.distribution.get_version())}.dist-info"
        )
        distinfo_dir = os.path.join(self.bdist_dir, distinfo_dirname)
        if os.path.exists(distinfo_dir):
            shutil.rmtree(distinfo_dir, ignore_errors=True)
        if self.dist_info_dir:
            log.debug(f"reusing {self.dist_info_dir}")
            shutil.copytree(self.dist_info_dir, distinfo_dir)
            shutil.rmtree(self.egginfo_dir, ignore_errors=True)
        else:
            self.egg2dist(self.egginfo_dir, distinfo_dir)

        self.write_wheelfile(distinfo_dir)

        if not os.path.exists(self.dist_dir):
            os.makedirs(self.dist_dir)

        wheel_path = os.path.join(self.dist_dir, archive_basename + ".whl")
        with WheelFile(wheel_path, "w", self._zip_compression()) as wf:
            wf.write_files(archive_root)

        getattr(self.distribution, "dist_files", []).append(
            ("bdist_wheel", f"{sys.version_info.major}.{sys.version_info.minor}", wheel_path)
        )

        if not self.keep_temp:
            log.info(f"removing {self.bdist_dir}")
            shutil.rmtree(self.bdist_dir, ignore_errors=True)


README = Path("README.md")


setup(
    name="hala",
    version="0.2.0.dev0",
    author="HaLa Contributors",
    description="HaLa - scientific computing platform with C/C++/Rust/Zig acceleration",
    long_description=README.read_text(encoding="utf-8") if README.exists() else "",
    long_description_content_type="text/markdown",
    packages=find_packages(where="src"),
    package_dir={"": "src"},
    package_data={
        "hala": [
            "*.dll",
            "*.so",
            "*.dylib",
            "*.pyd",
            "**/assets/*.json",
            "_native/*.dll",
            "_native/*.so",
            "_native/*.dylib",
            "_native/*.pyd",
        ],
    },
    exclude_package_data={"": ["*.pyc", "*.pyo", "__pycache__/*"]},
    include_package_data=True,
    zip_safe=False,
    ext_modules=[CMakeExtension("hala._hala_core")],
    cmdclass={
        "bdist_wheel": CleanBdistWheel,
        "build": CleanBuild,
        "build_ext": CMakeBuild,
        "build_py": FilteredBuildPy,
    },
    data_files=_resource_data_files(),
    python_requires=">=3.9",
    classifiers=[
        "Development Status :: 2 - Pre-Alpha",
        "Intended Audience :: Science/Research",
        "Programming Language :: Python :: 3",
        "Programming Language :: C",
        "Programming Language :: C++",
        "Programming Language :: Rust",
        "Topic :: Scientific/Engineering",
    ],
)
