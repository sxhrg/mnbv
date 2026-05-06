#!/usr/bin/env python3
"""
HaLa代码覆盖率报告生成工具
"""

import argparse
import subprocess
import sys
from pathlib import Path


def run_command(cmd, cwd=None):
    """运行命令并返回结果"""
    print(f"Running: {' '.join(cmd)}")
    result = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True)
    if result.returncode != 0:
        print(f"Error: {result.stderr}")
        return False
    return True


def generate_coverage(build_dir, output_dir, exclude_patterns=None):
    """生成代码覆盖率报告"""
    build_path = Path(build_dir)
    output_path = Path(output_dir)
    output_path.mkdir(parents=True, exist_ok=True)

    if exclude_patterns is None:
        exclude_patterns = ['/usr/*', '*/tests/*', '*/build/*']

    # 捕获覆盖率数据
    coverage_file = output_path / "coverage.info"
    if not run_command([
        "lcov",
        "--capture",
        "--directory", str(build_path),
        "--output-file", str(coverage_file)
    ]):
        return False

    # 过滤不需要的文件
    filtered_file = output_path / "coverage_filtered.info"
    cmd = ["lcov", "--remove", str(coverage_file)]
    cmd.extend(exclude_patterns)
    cmd.extend(["--output-file", str(filtered_file)])

    if not run_command(cmd):
        return False

    # 生成HTML报告
    html_dir = output_path / "html"
    if not run_command([
        "genhtml",
        str(filtered_file),
        "--output-directory", str(html_dir),
        "--title", "HaLa Code Coverage",
        "--legend"
    ]):
        return False

    # 显示摘要
    run_command(["lcov", "--list", str(filtered_file)])

    print(f"\nCoverage report generated in: {html_dir}")
    print(f"Open {html_dir / 'index.html'} in a browser to view the report")

    return True


def main():
    parser = argparse.ArgumentParser(description="HaLa代码覆盖率报告生成工具")
    parser.add_argument(
        "--build-dir",
        default="build",
        help="构建目录"
    )
    parser.add_argument(
        "--output-dir",
        default="coverage",
        help="输出目录"
    )
    parser.add_argument(
        "--exclude",
        action="append",
        help="排除的文件模式"
    )

    args = parser.parse_args()

    if not Path(args.build_dir).exists():
        print(f"Error: Build directory '{args.build_dir}' does not exist")
        sys.exit(1)

    if not generate_coverage(args.build_dir, args.output_dir, args.exclude):
        sys.exit(1)


if __name__ == "__main__":
    main()
