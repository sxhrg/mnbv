"""
Translation validation and quality checking tools.
"""

from typing import Dict, List, Set, Any, Optional, Tuple
import re
from pathlib import Path


class TranslationValidator:
    """Validate translations for completeness and quality."""

    def __init__(self):
        """Initialize the translation validator."""
        self.issues: List[Dict[str, Any]] = []

    def validate_completeness(self, reference_locale: str,
                            target_locale: str,
                            reference_translations: Dict[str, Any],
                            target_translations: Dict[str, Any]) -> List[Dict[str, Any]]:
        """
        Validate that target locale has all keys from reference locale.

        Args:
            reference_locale: Reference locale code
            target_locale: Target locale code
            reference_translations: Reference translations
            target_translations: Target translations

        Returns:
            List of missing keys with details
        """
        issues = []
        reference_keys = self._flatten_dict(reference_translations)
        target_keys = self._flatten_dict(target_translations)

        missing_keys = set(reference_keys.keys()) - set(target_keys.keys())

        for key in missing_keys:
            issues.append({
                'type': 'missing_translation',
                'locale': target_locale,
                'key': key,
                'reference_value': reference_keys[key],
                'severity': 'error'
            })

        return issues

    def validate_placeholders(self, translations: Dict[str, Any],
                            locale: str) -> List[Dict[str, Any]]:
        """
        Validate that placeholders are consistent.

        Args:
            translations: Translations to validate
            locale: Locale code

        Returns:
            List of placeholder issues
        """
        issues = []
        flat_translations = self._flatten_dict(translations)

        for key, value in flat_translations.items():
            # Find placeholders like {variable}, {0}, etc.
            placeholders = re.findall(r'\{([^}]+)\}', value)

            # Check for duplicate placeholders
            if len(placeholders) != len(set(placeholders)):
                issues.append({
                    'type': 'duplicate_placeholder',
                    'locale': locale,
                    'key': key,
                    'value': value,
                    'severity': 'warning'
                })

            # Check for invalid placeholder names
            for placeholder in placeholders:
                if not re.match(r'^[a-zA-Z0-9_]+$', placeholder):
                    issues.append({
                        'type': 'invalid_placeholder',
                        'locale': locale,
                        'key': key,
                        'placeholder': placeholder,
                        'severity': 'error'
                    })

        return issues

    def validate_formatting(self, translations: Dict[str, Any],
                          locale: str) -> List[Dict[str, Any]]:
        """
        Validate formatting and common issues.

        Args:
            translations: Translations to validate
            locale: Locale code

        Returns:
            List of formatting issues
        """
        issues = []
        flat_translations = self._flatten_dict(translations)

        for key, value in flat_translations.items():
            # Check for leading/trailing whitespace
            if value != value.strip():
                issues.append({
                    'type': 'whitespace_issue',
                    'locale': locale,
                    'key': key,
                    'value': value,
                    'severity': 'warning'
                })

            # Check for double spaces
            if '  ' in value:
                issues.append({
                    'type': 'double_space',
                    'locale': locale,
                    'key': key,
                    'value': value,
                    'severity': 'warning'
                })

            # Check for empty translations
            if not value or value.strip() == '':
                issues.append({
                    'type': 'empty_translation',
                    'locale': locale,
                    'key': key,
                    'severity': 'error'
                })

            # Check for untranslated strings (same as key)
            if value == key:
                issues.append({
                    'type': 'untranslated',
                    'locale': locale,
                    'key': key,
                    'severity': 'warning'
                })

        return issues

    def validate_consistency(self, reference_translations: Dict[str, Any],
                           target_translations: Dict[str, Any],
                           reference_locale: str,
                           target_locale: str) -> List[Dict[str, Any]]:
        """
        Validate consistency between reference and target translations.

        Args:
            reference_translations: Reference translations
            target_translations: Target translations
            reference_locale: Reference locale code
            target_locale: Target locale code

        Returns:
            List of consistency issues
        """
        issues = []
        ref_flat = self._flatten_dict(reference_translations)
        target_flat = self._flatten_dict(target_translations)

        for key in ref_flat.keys():
            if key not in target_flat:
                continue

            ref_value = ref_flat[key]
            target_value = target_flat[key]

            # Check placeholder consistency
            ref_placeholders = set(re.findall(r'\{([^}]+)\}', ref_value))
            target_placeholders = set(re.findall(r'\{([^}]+)\}', target_value))

            if ref_placeholders != target_placeholders:
                issues.append({
                    'type': 'placeholder_mismatch',
                    'locale': target_locale,
                    'key': key,
                    'reference_placeholders': list(ref_placeholders),
                    'target_placeholders': list(target_placeholders),
                    'severity': 'error'
                })

            # Check for HTML tag consistency
            ref_tags = set(re.findall(r'<[^>]+>', ref_value))
            target_tags = set(re.findall(r'<[^>]+>', target_value))

            if ref_tags != target_tags:
                issues.append({
                    'type': 'html_tag_mismatch',
                    'locale': target_locale,
                    'key': key,
                    'reference_tags': list(ref_tags),
                    'target_tags': list(target_tags),
                    'severity': 'warning'
                })

        return issues

    def validate_length(self, reference_translations: Dict[str, Any],
                       target_translations: Dict[str, Any],
                       target_locale: str,
                       threshold: float = 2.0) -> List[Dict[str, Any]]:
        """
        Validate that translations are not excessively longer than reference.

        Args:
            reference_translations: Reference translations
            target_translations: Target translations
            target_locale: Target locale code
            threshold: Maximum length ratio (target/reference)

        Returns:
            List of length issues
        """
        issues = []
        ref_flat = self._flatten_dict(reference_translations)
        target_flat = self._flatten_dict(target_translations)

        for key in ref_flat.keys():
            if key not in target_flat:
                continue

            ref_len = len(ref_flat[key])
            target_len = len(target_flat[key])

            if ref_len > 0 and target_len / ref_len > threshold:
                issues.append({
                    'type': 'excessive_length',
                    'locale': target_locale,
                    'key': key,
                    'reference_length': ref_len,
                    'target_length': target_len,
                    'ratio': target_len / ref_len,
                    'severity': 'warning'
                })

        return issues

    def _flatten_dict(self, d: Dict[str, Any], parent_key: str = '',
                     sep: str = '.') -> Dict[str, str]:
        """
        Flatten nested dictionary to dot notation.

        Args:
            d: Dictionary to flatten
            parent_key: Parent key prefix
            sep: Separator for keys

        Returns:
            Flattened dictionary
        """
        items = []
        for k, v in d.items():
            new_key = f"{parent_key}{sep}{k}" if parent_key else k
            if isinstance(v, dict):
                items.extend(self._flatten_dict(v, new_key, sep=sep).items())
            else:
                items.append((new_key, str(v)))
        return dict(items)

    def calculate_coverage(self, reference_translations: Dict[str, Any],
                          target_translations: Dict[str, Any]) -> float:
        """
        Calculate translation coverage percentage.

        Args:
            reference_translations: Reference translations
            target_translations: Target translations

        Returns:
            Coverage percentage (0-100)
        """
        ref_keys = set(self._flatten_dict(reference_translations).keys())
        target_keys = set(self._flatten_dict(target_translations).keys())

        if not ref_keys:
            return 100.0

        coverage = len(ref_keys & target_keys) / len(ref_keys) * 100
        return round(coverage, 2)

    def generate_report(self, issues: List[Dict[str, Any]]) -> str:
        """
        Generate a human-readable validation report.

        Args:
            issues: List of validation issues

        Returns:
            Formatted report string
        """
        if not issues:
            return "✓ No issues found. All translations are valid."

        report_lines = ["Translation Validation Report", "=" * 50, ""]

        # Group by severity
        errors = [i for i in issues if i.get('severity') == 'error']
        warnings = [i for i in issues if i.get('severity') == 'warning']

        report_lines.append(f"Total Issues: {len(issues)}")
        report_lines.append(f"  Errors: {len(errors)}")
        report_lines.append(f"  Warnings: {len(warnings)}")
        report_lines.append("")

        if errors:
            report_lines.append("ERRORS:")
            report_lines.append("-" * 50)
            for issue in errors:
                report_lines.append(self._format_issue(issue))
                report_lines.append("")

        if warnings:
            report_lines.append("WARNINGS:")
            report_lines.append("-" * 50)
            for issue in warnings:
                report_lines.append(self._format_issue(issue))
                report_lines.append("")

        return "\n".join(report_lines)

    def _format_issue(self, issue: Dict[str, Any]) -> str:
        """
        Format a single issue for display.

        Args:
            issue: Issue dictionary

        Returns:
            Formatted issue string
        """
        issue_type = issue.get('type', 'unknown')
        locale = issue.get('locale', 'unknown')
        key = issue.get('key', 'unknown')

        lines = [f"[{issue_type.upper()}] {locale}: {key}"]

        if 'value' in issue:
            lines.append(f"  Value: {issue['value']}")
        if 'reference_value' in issue:
            lines.append(f"  Reference: {issue['reference_value']}")
        if 'placeholder' in issue:
            lines.append(f"  Placeholder: {issue['placeholder']}")
        if 'reference_placeholders' in issue and 'target_placeholders' in issue:
            lines.append(f"  Reference: {issue['reference_placeholders']}")
            lines.append(f"  Target: {issue['target_placeholders']}")

        return "\n".join(lines)
