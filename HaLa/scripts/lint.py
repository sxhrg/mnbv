#!/usr/bin/env python3
"""
HaLa静态分析工具
运行clang-tidy和cppcheck进行代码质量检查
"""

import argparse
import subprocess
import sys
from pathlib import Path


def find_source_files(root_dir, extensions):
    """查找源代码文件"""
    root = Path(root_dir)
    files = []
    for ext in extensions:
        files.extend(root.rglob(f"*{ext}"))
    return [str(f) for f in files]


def run_clang_tidy(files, checks=None, fix=False):
    """运行clang-tidy"""
    if not files:
        print("No files to analyze")
        return True

    if checks is None:
        checks = [
            "readability-*",
            "performance-*",
            "bugprone-*",
            "modernize-*",
            "clang-analyzer-*",
            "-readability-magic-numbers",
            "-readability-identifier-length"
        ]

    checks_str = ",".join(checks)
    cmd = ["clang-tidy", f"--checks={checks_str}"]

    if fix:
        cmd.append("--fix")

    cmd.extend(files)

    print(f"Running clang-tidy on {len(files)} files...")
    result = subprocess.run(cmd, capture_output=True, text=True)

    print(result.stdout)
    if result.stderr:
        print(result.stderr, file=sys.stderr)

    return result.returncode == 0


def run_cppcheck(root_dir, enable=None):
    """运行cppcheck"""
    if enable is None:
        enable = ["warning", "performance", "portability", "style"]

    enable_str = ",".join(enable)
    cmd = [
        "cppcheck",
        f"--enable={enable_str}",
        "--inline-suppr",
        "--suppress=missingIncludeSystem",
        "--quiet",
        "--error-exitcode=1",
        str(root_dir)
    ]

    print(f"Running cppcheck on {root_dir}...")
    result = subprocess.run(cmd, capture_output=True, text=True)

    print(result.stdout)
    if result.stderr:
        print(result.stderr, file=sys.stderr)

    return result.returncode == 0


def main():
    parser = argparse.ArgumentParser(description="HaLa静态分析工具")
    parser.add_argument(
        "--tool",
        choices=["clang-tidy", "cppcheck", "all"],
        default="all",
        help="运行的工具"
    )
    parser.add_argument(
        "--root",
        default="csrc",
        help="源代码根目录"
    )
    parser.add_argument(
        "--fix",
        action="store_true",
        help="自动修复问题 (仅clang-tidy)"
    )
    parser.add_argument(
        "--checks",
        help="clang-tidy检查项 (逗号分隔)"
    )
    parser.add_argument(
        "--enable",
        help="cppcheck启用的检查 (逗号分隔)"
    )

    args = parser.parse_args()

    root_path = Path(args.root)
    if not root_path.exists():
        print(f"Error: Directory '{args.root}' does not exist")
        sys.exit(1)

    success = True

    if args.tool in ["clang-tidy", "all"]:
        files = find_source_files(args.root, [".c", ".cpp", ".h", ".hpp"])
        checks = args.checks.split(",") if args.checks else None
        if not run_clang_tidy(files, checks, args.fix):
            success = False

    if args.tool in ["cppcheck", "all"]:
        enable = args.enable.split(",") if args.enable else None
        if not run_cppcheck(args.root, enable):
            success = False

    if success:
        print("\nStatic analysis completed successfully!")
    else:
        print("\nStatic analysis found issues!")
        sys.exit(1)


if __name__ == "__main__":
    main()
