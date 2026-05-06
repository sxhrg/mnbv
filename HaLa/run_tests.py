#!/usr/bin/env python
"""
Test Runner Script for HaLa Test Suite

Provides convenient commands for running different test categories.
"""
import sys
import subprocess
import argparse
from pathlib import Path


def run_command(cmd, description):
    """Run a command and print results."""
    print(f"\n{'='*80}")
    print(f"Running: {description}")
    print(f"Command: {' '.join(cmd)}")
    print(f"{'='*80}\n")

    result = subprocess.run(cmd)
    return result.returncode


def main():
    parser = argparse.ArgumentParser(description='Run HaLa tests')
    parser.add_argument('suite', nargs='?', default='all',
                       choices=['all', 'unit', 'integration', 'e2e', 'performance',
                               'fast', 'slow', 'smoke'],
                       help='Test suite to run')
    parser.add_argument('--coverage', action='store_true',
                       help='Run with coverage reporting')
    parser.add_argument('--parallel', action='store_true',
                       help='Run tests in parallel')
    parser.add_argument('--verbose', '-v', action='store_true',
                       help='Verbose output')
    parser.add_argument('--failfast', '-x', action='store_true',
                       help='Stop on first failure')
    parser.add_argument('--markers', '-m', type=str,
                       help='Run tests matching given mark expression')
    parser.add_argument('--keyword', '-k', type=str,
                       help='Run tests matching given keyword expression')

    args = parser.parse_args()

    # Base pytest command
    cmd = ['pytest']

    # Add verbosity
    if args.verbose:
        cmd.append('-vv')

    # Add fail-fast
    if args.failfast:
        cmd.append('-x')

    # Add parallel execution
    if args.parallel:
        cmd.extend(['-n', 'auto'])

    # Add coverage
    if args.coverage:
        cmd.extend(['--cov=hala', '--cov-report=html', '--cov-report=term'])

    # Add custom markers
    if args.markers:
        cmd.extend(['-m', args.markers])

    # Add keyword filter
    if args.keyword:
        cmd.extend(['-k', args.keyword])

    # Determine test suite
    if args.suite == 'all':
        cmd.append('tests/')
        description = "All tests"
    elif args.suite == 'unit':
        cmd.extend(['-m', 'unit', 'tests/'])
        description = "Unit tests"
    elif args.suite == 'integration':
        cmd.append('tests/integration/')
        description = "Integration tests"
    elif args.suite == 'e2e':
        cmd.append('tests/e2e/')
        description = "End-to-end tests"
    elif args.suite == 'performance':
        cmd.append('tests/performance/')
        description = "Performance tests"
    elif args.suite == 'fast':
        cmd.extend(['-m', 'not slow', 'tests/'])
        description = "Fast tests only"
    elif args.suite == 'slow':
        cmd.extend(['-m', 'slow', 'tests/'])
        description = "Slow tests only"
    elif args.suite == 'smoke':
        cmd.extend(['-m', 'smoke', 'tests/'])
        description = "Smoke tests"

    # Run tests
    return run_command(cmd, description)


if __name__ == '__main__':
    sys.exit(main())
