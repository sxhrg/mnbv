#!/usr/bin/env python3
"""
HaLa跨平台构建脚本
支持Windows/Linux/macOS的完整构建流程
"""

import argparse
import multiprocessing
import os
import platform
import shutil
import subprocess
import sys
from pathlib import Path


class BuildConfig:
    def __init__(self):
        self.root = Path(__file__).resolve().parent.parent
        self.build_dir = self.root / "build"
        self.install_dir = self.root / "install"
        self.system = platform.system()
        self.cpu_count = multiprocessing.cpu_count()

    def get_generator(self):
        if self.system == "Windows":
            if shutil.which("ninja"):
                return "Ninja"
            return "MinGW Makefiles" if shutil.which("gcc") else "Visual Studio 17 2022"
        return "Ninja" if shutil.which("ninja") else "Unix Makefiles"


def run_command(cmd, cwd=None, env=None):
    print(f"Running: {' '.join(str(c) for c in cmd)}")
    result = subprocess.run(cmd, cwd=cwd, env=env, check=False)
    if result.returncode != 0:
        print(f"Command failed with exit code {result.returncode}")
        sys.exit(result.returncode)


def configure(config, args):
    config.build_dir.mkdir(parents=True, exist_ok=True)

    cmake_args = [
        "cmake",
        "-S", str(config.root),
        "-B", str(config.build_dir),
        f"-DCMAKE_BUILD_TYPE={args.config}",
        f"-DCMAKE_INSTALL_PREFIX={config.install_dir}",
        f"-DHALA_BUILD_TESTS={'ON' if args.tests else 'OFF'}",
        f"-DHALA_BUILD_PYTHON={'ON' if args.python else 'OFF'}",
        f"-DHALA_BUILD_RUST={'ON' if args.rust else 'OFF'}",
        f"-DHALA_BUILD_ZIG={'ON' if args.zig else 'OFF'}",
        f"-DHALA_BUILD_SHARED={'ON' if args.shared else 'OFF'}",
        f"-DHALA_ENABLE_AVX2={'ON' if args.avx2 else 'OFF'}",
    ]

    if args.generator:
        cmake_args.extend(["-G", args.generator])
    else:
        generator = config.get_generator()
        cmake_args.extend(["-G", generator])

    if args.vcpkg:
        vcpkg_toolchain = Path(args.vcpkg) / "scripts/buildsystems/vcpkg.cmake"
        if vcpkg_toolchain.exists():
            cmake_args.append(f"-DCMAKE_TOOLCHAIN_FILE={vcpkg_toolchain}")

    run_command(cmake_args)


def build(config, args):
    cmake_args = [
        "cmake",
        "--build", str(config.build_dir),
        "--config", args.config,
        "--parallel", str(args.jobs or config.cpu_count),
    ]

    if args.target:
        cmake_args.extend(["--target", args.target])

    run_command(cmake_args)


def test(config, args):
    ctest_args = [
        "ctest",
        "--test-dir", str(config.build_dir),
        "--build-config", args.config,
        "--output-on-failure",
    ]

    if args.jobs:
        ctest_args.extend(["--parallel", str(args.jobs)])

    run_command(ctest_args)


def install(config, args):
    cmake_args = [
        "cmake",
        "--install", str(config.build_dir),
        "--config", args.config,
    ]

    if args.prefix:
        cmake_args.extend(["--prefix", args.prefix])

    run_command(cmake_args)


def clean(config, args):
    if config.build_dir.exists():
        print(f"Removing {config.build_dir}")
        shutil.rmtree(config.build_dir)

    if args.all and config.install_dir.exists():
        print(f"Removing {config.install_dir}")
        shutil.rmtree(config.install_dir)


def package(config, args):
    if args.wheel:
        run_command([sys.executable, "setup.py", "bdist_wheel"], cwd=config.root)

    if args.installer and config.system == "Windows":
        nsis_script = config.root / "installer" / "windows" / "installer.nsi"
        if nsis_script.exists() and shutil.which("makensis"):
            run_command(["makensis", str(nsis_script)])


def main():
    parser = argparse.ArgumentParser(description="HaLa构建系统")
    parser.add_argument("--config", default="Release", choices=["Debug", "Release", "RelWithDebInfo"],
                        help="构建配置")
    parser.add_argument("--generator", help="CMake生成器")
    parser.add_argument("--jobs", "-j", type=int, help="并行任务数")
    parser.add_argument("--vcpkg", help="vcpkg根目录")
    parser.add_argument("--prefix", help="安装前缀")

    parser.add_argument("--tests", action="store_true", help="构建测试")
    parser.add_argument("--python", action="store_true", help="构建Python绑定")
    parser.add_argument("--rust", action="store_true", help="构建Rust模块")
    parser.add_argument("--zig", action="store_true", help="构建Zig模块")
    parser.add_argument("--shared", action="store_true", default=True, help="构建共享库")
    parser.add_argument("--avx2", action="store_true", help="启用AVX2")

    parser.add_argument("--target", help="构建特定目标")
    parser.add_argument("--wheel", action="store_true", help="打包Python wheel")
    parser.add_argument("--installer", action="store_true", help="创建安装程序")
    parser.add_argument("--all", action="store_true", help="清理所有构建产物")

    subparsers = parser.add_subparsers(dest="command", help="构建命令")
    subparsers.add_parser("configure", help="配置构建")
    subparsers.add_parser("build", help="编译项目")
    subparsers.add_parser("test", help="运行测试")
    subparsers.add_parser("install", help="安装项目")
    subparsers.add_parser("clean", help="清理构建")
    subparsers.add_parser("package", help="打包发布")
    subparsers.add_parser("all", help="完整构建流程")

    args = parser.parse_args()
    config = BuildConfig()

    if not args.command:
        args.command = "all"

    if args.command in ["configure", "all"]:
        configure(config, args)

    if args.command in ["build", "all"]:
        build(config, args)

    if args.command in ["test", "all"] and args.tests:
        test(config, args)

    if args.command == "install":
        install(config, args)

    if args.command == "clean":
        clean(config, args)

    if args.command == "package":
        package(config, args)

    print("Build completed successfully!")


if __name__ == "__main__":
    main()
