#!/usr/bin/env python
"""
Test Report Generator

Generates comprehensive test reports for HaLa test suite.
"""
import json
import sys
from pathlib import Path
from datetime import datetime
from typing import Dict, List, Any


class TestReportGenerator:
    """Generate test reports from pytest results."""

    def __init__(self, json_report_path: str):
        """Initialize with path to pytest JSON report."""
        self.json_report_path = Path(json_report_path)
        self.report_data = self._load_report()

    def _load_report(self) -> Dict[str, Any]:
        """Load pytest JSON report."""
        if not self.json_report_path.exists():
            raise FileNotFoundError(f"Report not found: {self.json_report_path}")

        with open(self.json_report_path, 'r') as f:
            return json.load(f)

    def generate_summary(self) -> str:
        """Generate test summary."""
        summary = self.report_data.get('summary', {})

        total = summary.get('total', 0)
        passed = summary.get('passed', 0)
        failed = summary.get('failed', 0)
        skipped = summary.get('skipped', 0)
        errors = summary.get('error', 0)

        duration = self.report_data.get('duration', 0)

        report = f"""
# HaLa Test Suite Report

**Generated:** {datetime.now().strftime('%Y-%m-%d %H:%M:%S')}

## Summary

- **Total Tests:** {total}
- **Passed:** {passed} ({passed/total*100:.1f}%)
- **Failed:** {failed} ({failed/total*100:.1f}%)
- **Skipped:** {skipped} ({skipped/total*100:.1f}%)
- **Errors:** {errors}
- **Duration:** {duration:.2f}s

## Pass Rate

{'✅ PASS' if failed == 0 else '❌ FAIL'} - {passed/total*100:.1f}% pass rate
"""
        return report

    def generate_detailed_report(self) -> str:
        """Generate detailed test report."""
        tests = self.report_data.get('tests', [])

        report = "\n## Detailed Results\n\n"

        # Group by category
        categories = {}
        for test in tests:
            nodeid = test.get('nodeid', '')
            category = nodeid.split('/')[1] if '/' in nodeid else 'other'

            if category not in categories:
                categories[category] = []
            categories[category].append(test)

        # Report by category
        for category, category_tests in sorted(categories.items()):
            report += f"\n### {category.title()}\n\n"

            passed = sum(1 for t in category_tests if t.get('outcome') == 'passed')
            failed = sum(1 for t in category_tests if t.get('outcome') == 'failed')
            skipped = sum(1 for t in category_tests if t.get('outcome') == 'skipped')

            report += f"- Total: {len(category_tests)}\n"
            report += f"- Passed: {passed}\n"
            report += f"- Failed: {failed}\n"
            report += f"- Skipped: {skipped}\n\n"

            # List failed tests
            if failed > 0:
                report += "**Failed Tests:**\n\n"
                for test in category_tests:
                    if test.get('outcome') == 'failed':
                        report += f"- `{test.get('nodeid')}`\n"
                report += "\n"

        return report

    def generate_performance_report(self) -> str:
        """Generate performance report."""
        tests = self.report_data.get('tests', [])

        report = "\n## Performance Analysis\n\n"

        # Find slowest tests
        sorted_tests = sorted(tests, key=lambda t: t.get('duration', 0), reverse=True)
        slowest = sorted_tests[:10]

        report += "### Top 10 Slowest Tests\n\n"
        report += "| Test | Duration |\n"
        report += "|------|----------|\n"

        for test in slowest:
            name = test.get('nodeid', '').split('::')[-1]
            duration = test.get('duration', 0)
            report += f"| {name} | {duration:.3f}s |\n"

        report += "\n"

        return report

    def generate_coverage_report(self) -> str:
        """Generate coverage report summary."""
        # This would parse coverage data if available
        report = "\n## Coverage Summary\n\n"
        report += "Coverage report available in `htmlcov/index.html`\n\n"
        return report

    def generate_full_report(self, output_path: str = None) -> str:
        """Generate full test report."""
        report = self.generate_summary()
        report += self.generate_detailed_report()
        report += self.generate_performance_report()
        report += self.generate_coverage_report()

        if output_path:
            output_file = Path(output_path)
            output_file.write_text(report)
            print(f"Report saved to: {output_path}")

        return report


def main():
    """Main entry point."""
    if len(sys.argv) < 2:
        print("Usage: python generate_test_report.py <json_report_path> [output_path]")
        sys.exit(1)

    json_report = sys.argv[1]
    output_path = sys.argv[2] if len(sys.argv) > 2 else None

    try:
        generator = TestReportGenerator(json_report)
        report = generator.generate_full_report(output_path)

        if not output_path:
            print(report)

    except Exception as e:
        print(f"Error generating report: {e}")
        sys.exit(1)


if __name__ == '__main__':
    main()
