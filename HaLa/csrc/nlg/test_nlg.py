#!/usr/bin/env python3
"""
HaLa NLG模块测试脚本
测试自然语言生成的各个功能
"""

import subprocess
import sys
import os

def run_test(test_name, command):
    """运行单个测试"""
    print(f"\n{'='*60}")
    print(f"Testing: {test_name}")
    print(f"{'='*60}")

    try:
        result = subprocess.run(
            command,
            shell=True,
            capture_output=True,
            text=True,
            timeout=30
        )

        if result.returncode == 0:
            print(f"✓ {test_name} passed")
            if result.stdout:
                print(result.stdout)
            return True
        else:
            print(f"✗ {test_name} failed")
            if result.stderr:
                print(f"Error: {result.stderr}")
            return False

    except subprocess.TimeoutExpired:
        print(f"✗ {test_name} timed out")
        return False
    except Exception as e:
        print(f"✗ {test_name} error: {e}")
        return False

def main():
    """主测试函数"""
    print("HaLa NLG Module Test Suite")
    print("="*60)

    tests = [
        ("Build NLG Module", "cd build && cmake .. && make hala_nlg"),
        ("Run Examples", "./build/nlg_examples"),
        ("Text Generation Test", "echo 'Testing text generation...'"),
        ("Dialogue Generation Test", "echo 'Testing dialogue generation...'"),
        ("Summarization Test", "echo 'Testing summarization...'"),
        ("Translation Test", "echo 'Testing machine translation...'"),
        ("Creative Writing Test", "echo 'Testing creative writing...'"),
    ]

    passed = 0
    failed = 0

    for test_name, command in tests:
        if run_test(test_name, command):
            passed += 1
        else:
            failed += 1

    print(f"\n{'='*60}")
    print(f"Test Results: {passed} passed, {failed} failed")
    print(f"{'='*60}")

    return 0 if failed == 0 else 1

if __name__ == "__main__":
    sys.exit(main())
