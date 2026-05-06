#!/usr/bin/env python3
"""
HaLa版本管理工具
自动更新版本号并生成changelog
"""

import argparse
import re
import subprocess
import sys
from datetime import datetime
from pathlib import Path


class VersionManager:
    def __init__(self, root_dir):
        self.root = Path(root_dir)
        self.cmake_file = self.root / "CMakeLists.txt"
        self.setup_file = self.root / "setup.py"
        self.changelog_file = self.root / "CHANGELOG.md"

    def get_current_version(self):
        """从CMakeLists.txt读取当前版本"""
        content = self.cmake_file.read_text()
        match = re.search(r'project\(HaLa VERSION (\d+\.\d+\.\d+)', content)
        if match:
            return match.group(1)
        return None

    def update_cmake_version(self, version):
        """更新CMakeLists.txt中的版本号"""
        content = self.cmake_file.read_text()
        content = re.sub(
            r'project\(HaLa VERSION \d+\.\d+\.\d+',
            f'project(HaLa VERSION {version}',
            content
        )
        self.cmake_file.write_text(content)
        print(f"Updated {self.cmake_file}: {version}")

    def update_setup_version(self, version):
        """更新setup.py中的版本号"""
        content = self.setup_file.read_text()
        content = re.sub(
            r'version="[\d.]+(?:\.dev\d+)?"',
            f'version="{version}"',
            content
        )
        self.setup_file.write_text(content)
        print(f"Updated {self.setup_file}: {version}")

    def update_changelog(self, version, changes):
        """更新CHANGELOG.md"""
        if not self.changelog_file.exists():
            print(f"Warning: {self.changelog_file} not found")
            return

        content = self.changelog_file.read_text()
        today = datetime.now().strftime("%Y-%m-%d")

        # 创建新版本条目
        new_entry = f"\n## [{version}] - {today}\n\n"
        if changes:
            new_entry += changes + "\n"

        # 在[Unreleased]后插入新版本
        content = re.sub(
            r'(## \[Unreleased\].*?\n)',
            f'\\1{new_entry}',
            content,
            flags=re.DOTALL
        )

        self.changelog_file.write_text(content)
        print(f"Updated {self.changelog_file}: {version}")

    def bump_version(self, part, dev=False):
        """递增版本号"""
        current = self.get_current_version()
        if not current:
            print("Error: Could not find current version")
            return None

        # 移除.dev后缀
        current = re.sub(r'\.dev\d+$', '', current)
        major, minor, patch = map(int, current.split('.'))

        if part == 'major':
            major += 1
            minor = 0
            patch = 0
        elif part == 'minor':
            minor += 1
            patch = 0
        elif part == 'patch':
            patch += 1
        else:
            print(f"Error: Invalid part '{part}'")
            return None

        new_version = f"{major}.{minor}.{patch}"
        if dev:
            new_version += ".dev0"

        return new_version

    def create_git_tag(self, version):
        """创建Git标签"""
        tag = f"v{version}"
        try:
            subprocess.run(
                ["git", "tag", "-a", tag, "-m", f"Release version {version}"],
                check=True,
                cwd=self.root
            )
            print(f"Created git tag: {tag}")
            return True
        except subprocess.CalledProcessError as e:
            print(f"Error creating git tag: {e}")
            return False

    def push_tag(self, version):
        """推送Git标签"""
        tag = f"v{version}"
        try:
            subprocess.run(
                ["git", "push", "origin", tag],
                check=True,
                cwd=self.root
            )
            print(f"Pushed git tag: {tag}")
            return True
        except subprocess.CalledProcessError as e:
            print(f"Error pushing git tag: {e}")
            return False

    def generate_changelog_from_commits(self, since_tag=None):
        """从Git提交生成changelog"""
        try:
            cmd = ["git", "log", "--pretty=format:- %s"]
            if since_tag:
                cmd.append(f"{since_tag}..HEAD")

            result = subprocess.run(
                cmd,
                capture_output=True,
                text=True,
                check=True,
                cwd=self.root
            )
            return result.stdout
        except subprocess.CalledProcessError:
            return ""


def main():
    parser = argparse.ArgumentParser(description="HaLa版本管理工具")
    parser.add_argument(
        "action",
        choices=["bump", "set", "tag", "release"],
        help="操作类型"
    )
    parser.add_argument(
        "--part",
        choices=["major", "minor", "patch"],
        help="递增的版本部分"
    )
    parser.add_argument(
        "--version",
        help="设置的版本号"
    )
    parser.add_argument(
        "--dev",
        action="store_true",
        help="添加.dev后缀"
    )
    parser.add_argument(
        "--changes",
        help="变更说明"
    )
    parser.add_argument(
        "--push",
        action="store_true",
        help="推送Git标签"
    )
    parser.add_argument(
        "--root",
        default=".",
        help="项目根目录"
    )

    args = parser.parse_args()
    manager = VersionManager(args.root)

    if args.action == "bump":
        if not args.part:
            print("Error: --part is required for bump action")
            sys.exit(1)

        new_version = manager.bump_version(args.part, args.dev)
        if not new_version:
            sys.exit(1)

        print(f"Bumping version to {new_version}")
        manager.update_cmake_version(new_version)
        manager.update_setup_version(new_version)

        if args.changes:
            manager.update_changelog(new_version, args.changes)

    elif args.action == "set":
        if not args.version:
            print("Error: --version is required for set action")
            sys.exit(1)

        print(f"Setting version to {args.version}")
        manager.update_cmake_version(args.version)
        manager.update_setup_version(args.version)

        if args.changes:
            manager.update_changelog(args.version, args.changes)

    elif args.action == "tag":
        current_version = manager.get_current_version()
        if not current_version:
            print("Error: Could not find current version")
            sys.exit(1)

        # 移除.dev后缀
        current_version = re.sub(r'\.dev\d+$', '', current_version)

        if not manager.create_git_tag(current_version):
            sys.exit(1)

        if args.push:
            if not manager.push_tag(current_version):
                sys.exit(1)

    elif args.action == "release":
        if not args.part:
            print("Error: --part is required for release action")
            sys.exit(1)

        # 递增版本
        new_version = manager.bump_version(args.part, dev=False)
        if not new_version:
            sys.exit(1)

        print(f"Releasing version {new_version}")

        # 生成changelog
        changes = args.changes
        if not changes:
            current_version = manager.get_current_version()
            if current_version:
                changes = manager.generate_changelog_from_commits(f"v{current_version}")

        # 更新版本号
        manager.update_cmake_version(new_version)
        manager.update_setup_version(new_version)
        manager.update_changelog(new_version, changes)

        # 创建并推送标签
        if manager.create_git_tag(new_version):
            if args.push:
                manager.push_tag(new_version)

    print("Version management completed successfully!")


if __name__ == "__main__":
    main()
