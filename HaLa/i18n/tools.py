"""
Translation management tools for HaLa i18n system.

Provides utilities for extracting, validating, and managing translations.
"""

import json
import os
import sys
from pathlib import Path
from typing import Dict, List, Set, Any, Optional
import argparse

from .core import I18n, get_translator
from .loader import TranslationLoader
from .validator import TranslationValidator
from .formatter import LocaleFormatter


class TranslationExtractor:
    """Extract translatable strings from source code."""

    def __init__(self, source_dirs: List[str]):
        """
        Initialize the extractor.

        Args:
            source_dirs: List of directories to scan
        """
        self.source_dirs = source_dirs
        self.loader = TranslationLoader()

    def extract(self, output_file: Optional[str] = None) -> Dict[str, str]:
        """
        Extract all translatable strings.

        Args:
            output_file: Optional file to save extracted strings

        Returns:
            Dictionary of extracted strings
        """
        all_keys = set()

        for source_dir in self.source_dirs:
            if os.path.exists(source_dir):
                keys = self.loader.extract_strings_from_code(source_dir)
                all_keys.update(keys)

        # Create template dictionary
        template = {key: key for key in sorted(all_keys)}

        if output_file:
            with open(output_file, 'w', encoding='utf-8') as f:
                json.dump(template, f, ensure_ascii=False, indent=2, sort_keys=True)

        return template


class TranslationCoverageChecker:
    """Check translation coverage across locales."""

    def __init__(self, locales_dir: str):
        """
        Initialize the coverage checker.

        Args:
            locales_dir: Directory containing locale files
        """
        self.locales_dir = Path(locales_dir)
        self.loader = TranslationLoader(locales_dir)
        self.validator = TranslationValidator()

    def check_coverage(self, reference_locale: str = 'en') -> Dict[str, Any]:
        """
        Check translation coverage for all locales.

        Args:
            reference_locale: Reference locale to compare against

        Returns:
            Coverage report dictionary
        """
        # Load reference translations
        ref_translations = self.loader.load_json(reference_locale)
        if not ref_translations:
            return {'error': f'Reference locale {reference_locale} not found'}

        # Discover all locales
        locales = self.loader.discover_locales()
        if reference_locale not in locales:
            return {'error': f'Reference locale {reference_locale} not in available locales'}

        report = {
            'reference_locale': reference_locale,
            'locales': {},
            'summary': {
                'total_locales': len(locales) - 1,  # Exclude reference
                'average_coverage': 0.0,
                'complete_locales': [],
                'incomplete_locales': []
            }
        }

        total_coverage = 0.0

        for locale in locales:
            if locale == reference_locale:
                continue

            target_translations = self.loader.load_json(locale)
            coverage = self.validator.calculate_coverage(
                ref_translations, target_translations
            )

            missing_keys = self.validator.validate_completeness(
                reference_locale, locale, ref_translations, target_translations
            )

            report['locales'][locale] = {
                'coverage': coverage,
                'missing_count': len(missing_keys),
                'missing_keys': [issue['key'] for issue in missing_keys[:10]]  # First 10
            }

            total_coverage += coverage

            if coverage >= 100.0:
                report['summary']['complete_locales'].append(locale)
            else:
                report['summary']['incomplete_locales'].append(locale)

        if report['summary']['total_locales'] > 0:
            report['summary']['average_coverage'] = round(
                total_coverage / report['summary']['total_locales'], 2
            )

        return report

    def generate_coverage_report(self, reference_locale: str = 'en') -> str:
        """
        Generate a human-readable coverage report.

        Args:
            reference_locale: Reference locale

        Returns:
            Formatted report string
        """
        report = self.check_coverage(reference_locale)

        if 'error' in report:
            return f"Error: {report['error']}"

        lines = [
            "Translation Coverage Report",
            "=" * 70,
            "",
            f"Reference Locale: {report['reference_locale']}",
            f"Total Locales: {report['summary']['total_locales']}",
            f"Average Coverage: {report['summary']['average_coverage']}%",
            "",
            f"Complete Locales ({len(report['summary']['complete_locales'])}): " +
            ", ".join(report['summary']['complete_locales']),
            "",
            f"Incomplete Locales ({len(report['summary']['incomplete_locales'])}): " +
            ", ".join(report['summary']['incomplete_locales']),
            "",
            "Detailed Coverage:",
            "-" * 70,
        ]

        for locale, data in sorted(report['locales'].items()):
            status = "✓" if data['coverage'] >= 100.0 else "✗"
            lines.append(
                f"{status} {locale:8s} {data['coverage']:6.2f}% "
                f"({data['missing_count']} missing)"
            )

            if data['missing_keys']:
                lines.append(f"  Missing keys (first 10): {', '.join(data['missing_keys'])}")

        return "\n".join(lines)


class TranslationSynchronizer:
    """Synchronize translations across locales."""

    def __init__(self, locales_dir: str):
        """
        Initialize the synchronizer.

        Args:
            locales_dir: Directory containing locale files
        """
        self.locales_dir = Path(locales_dir)
        self.loader = TranslationLoader(locales_dir)

    def sync_structure(self, reference_locale: str = 'en', dry_run: bool = False):
        """
        Synchronize structure of all locales with reference locale.

        Adds missing keys with placeholder values.

        Args:
            reference_locale: Reference locale
            dry_run: If True, only show what would be changed
        """
        ref_translations = self.loader.load_json(reference_locale)
        if not ref_translations:
            print(f"Error: Reference locale {reference_locale} not found")
            return

        locales = self.loader.discover_locales()

        for locale in locales:
            if locale == reference_locale:
                continue

            target_translations = self.loader.load_json(locale)
            updated = self._sync_dict_structure(
                ref_translations, target_translations, locale
            )

            if updated != target_translations:
                if dry_run:
                    print(f"Would update {locale}")
                else:
                    self.loader.save_json(locale, updated)
                    print(f"Updated {locale}")
            else:
                print(f"No changes needed for {locale}")

    def _sync_dict_structure(self, reference: Dict[str, Any],
                            target: Dict[str, Any],
                            locale: str,
                            path: str = '') -> Dict[str, Any]:
        """
        Recursively sync dictionary structure.

        Args:
            reference: Reference dictionary
            target: Target dictionary to update
            locale: Locale code
            path: Current path in dictionary

        Returns:
            Updated target dictionary
        """
        result = target.copy()

        for key, value in reference.items():
            current_path = f"{path}.{key}" if path else key

            if key not in result:
                # Add missing key with placeholder
                if isinstance(value, dict):
                    result[key] = self._sync_dict_structure(value, {}, locale, current_path)
                else:
                    result[key] = f"[{locale.upper()}] {value}"
                print(f"  Added missing key: {current_path}")

            elif isinstance(value, dict) and isinstance(result[key], dict):
                # Recursively sync nested dictionaries
                result[key] = self._sync_dict_structure(
                    value, result[key], locale, current_path
                )

        return result


class TranslationCLI:
    """Command-line interface for translation management."""

    def __init__(self):
        """Initialize the CLI."""
        self.base_dir = Path(__file__).parent
        self.locales_dir = self.base_dir / 'locales'

    def run(self, args: Optional[List[str]] = None):
        """
        Run the CLI.

        Args:
            args: Command-line arguments
        """
        parser = argparse.ArgumentParser(
            description='HaLa Translation Management Tool'
        )
        subparsers = parser.add_subparsers(dest='command', help='Command to execute')

        # Extract command
        extract_parser = subparsers.add_parser(
            'extract', help='Extract translatable strings from source code'
        )
        extract_parser.add_argument(
            'source_dirs', nargs='+', help='Source directories to scan'
        )
        extract_parser.add_argument(
            '-o', '--output', help='Output file for extracted strings'
        )

        # Validate command
        validate_parser = subparsers.add_parser(
            'validate', help='Validate translations'
        )
        validate_parser.add_argument(
            '-l', '--locale', help='Specific locale to validate'
        )
        validate_parser.add_argument(
            '-r', '--reference', default='en', help='Reference locale (default: en)'
        )

        # Coverage command
        coverage_parser = subparsers.add_parser(
            'coverage', help='Check translation coverage'
        )
        coverage_parser.add_argument(
            '-r', '--reference', default='en', help='Reference locale (default: en)'
        )

        # Sync command
        sync_parser = subparsers.add_parser(
            'sync', help='Synchronize translation structure'
        )
        sync_parser.add_argument(
            '-r', '--reference', default='en', help='Reference locale (default: en)'
        )
        sync_parser.add_argument(
            '--dry-run', action='store_true', help='Show what would be changed'
        )

        # List command
        subparsers.add_parser('list', help='List available locales')

        parsed_args = parser.parse_args(args)

        if not parsed_args.command:
            parser.print_help()
            return

        # Execute command
        if parsed_args.command == 'extract':
            self._extract(parsed_args)
        elif parsed_args.command == 'validate':
            self._validate(parsed_args)
        elif parsed_args.command == 'coverage':
            self._coverage(parsed_args)
        elif parsed_args.command == 'sync':
            self._sync(parsed_args)
        elif parsed_args.command == 'list':
            self._list()

    def _extract(self, args):
        """Execute extract command."""
        extractor = TranslationExtractor(args.source_dirs)
        template = extractor.extract(args.output)
        print(f"Extracted {len(template)} translatable strings")
        if args.output:
            print(f"Saved to {args.output}")

    def _validate(self, args):
        """Execute validate command."""
        validator = TranslationValidator()
        loader = TranslationLoader(str(self.locales_dir))

        ref_translations = loader.load_json(args.reference)
        if not ref_translations:
            print(f"Error: Reference locale {args.reference} not found")
            return

        locales = [args.locale] if args.locale else loader.discover_locales()

        for locale in locales:
            if locale == args.reference:
                continue

            print(f"\nValidating {locale}...")
            target_translations = loader.load_json(locale)

            # Run all validations
            issues = []
            issues.extend(validator.validate_completeness(
                args.reference, locale, ref_translations, target_translations
            ))
            issues.extend(validator.validate_placeholders(target_translations, locale))
            issues.extend(validator.validate_formatting(target_translations, locale))
            issues.extend(validator.validate_consistency(
                ref_translations, target_translations, args.reference, locale
            ))

            if issues:
                print(validator.generate_report(issues))
            else:
                print(f"✓ {locale} is valid")

    def _coverage(self, args):
        """Execute coverage command."""
        checker = TranslationCoverageChecker(str(self.locales_dir))
        report = checker.generate_coverage_report(args.reference)
        print(report)

    def _sync(self, args):
        """Execute sync command."""
        synchronizer = TranslationSynchronizer(str(self.locales_dir))
        synchronizer.sync_structure(args.reference, args.dry_run)

    def _list(self):
        """Execute list command."""
        loader = TranslationLoader(str(self.locales_dir))
        locales = loader.discover_locales()
        print("Available locales:")
        for locale in locales:
            print(f"  - {locale}")


def main():
    """Main entry point for CLI."""
    cli = TranslationCLI()
    cli.run()


if __name__ == '__main__':
    main()
