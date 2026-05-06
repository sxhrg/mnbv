"""
Translation loader for various file formats.

Supports JSON, PO (gettext), and YAML translation files.
"""

import json
import os
from pathlib import Path
from typing import Dict, Any, Optional, List
import re


class TranslationLoader:
    """Load translations from various file formats."""

    def __init__(self, base_path: Optional[str] = None):
        """
        Initialize the translation loader.

        Args:
            base_path: Base directory for translation files
        """
        self.base_path = Path(base_path) if base_path else Path(__file__).parent / 'locales'

    def load_json(self, locale: str) -> Dict[str, Any]:
        """
        Load translations from JSON file.

        Args:
            locale: Locale code

        Returns:
            Dictionary of translations
        """
        file_path = self.base_path / f"{locale}.json"
        if not file_path.exists():
            return {}

        with open(file_path, 'r', encoding='utf-8') as f:
            return json.load(f)

    def load_po(self, locale: str) -> Dict[str, Any]:
        """
        Load translations from PO (gettext) file.

        Args:
            locale: Locale code

        Returns:
            Dictionary of translations
        """
        file_path = self.base_path / f"{locale}.po"
        if not file_path.exists():
            return {}

        translations = {}
        current_msgid = None
        current_msgstr = []

        with open(file_path, 'r', encoding='utf-8') as f:
            for line in f:
                line = line.strip()

                if line.startswith('msgid '):
                    # Save previous entry
                    if current_msgid and current_msgstr:
                        translations[current_msgid] = ''.join(current_msgstr)

                    # Start new entry
                    current_msgid = self._parse_po_string(line[6:])
                    current_msgstr = []

                elif line.startswith('msgstr '):
                    current_msgstr.append(self._parse_po_string(line[7:]))

                elif line.startswith('"') and current_msgstr is not None:
                    # Continuation line
                    current_msgstr.append(self._parse_po_string(line))

            # Save last entry
            if current_msgid and current_msgstr:
                translations[current_msgid] = ''.join(current_msgstr)

        return translations

    def _parse_po_string(self, s: str) -> str:
        """
        Parse a PO file string (remove quotes and unescape).

        Args:
            s: String to parse

        Returns:
            Parsed string
        """
        if s.startswith('"') and s.endswith('"'):
            s = s[1:-1]
        s = s.replace('\\n', '\n')
        s = s.replace('\\t', '\t')
        s = s.replace('\\"', '"')
        s = s.replace('\\\\', '\\')
        return s

    def load_yaml(self, locale: str) -> Dict[str, Any]:
        """
        Load translations from YAML file.

        Args:
            locale: Locale code

        Returns:
            Dictionary of translations
        """
        try:
            import yaml
        except ImportError:
            raise ImportError("PyYAML is required for YAML support. Install with: pip install pyyaml")

        file_path = self.base_path / f"{locale}.yaml"
        if not file_path.exists():
            file_path = self.base_path / f"{locale}.yml"
            if not file_path.exists():
                return {}

        with open(file_path, 'r', encoding='utf-8') as f:
            data = yaml.safe_load(f)
            return data.get(locale, data) if isinstance(data, dict) else {}

    def load_all_formats(self, locale: str) -> Dict[str, Any]:
        """
        Load translations from all available formats and merge them.

        Args:
            locale: Locale code

        Returns:
            Merged dictionary of translations
        """
        translations = {}

        # Load in order of priority: JSON > YAML > PO
        translations.update(self.load_po(locale))
        translations.update(self.load_yaml(locale))
        translations.update(self.load_json(locale))

        return translations

    def save_json(self, locale: str, translations: Dict[str, Any], indent: int = 2):
        """
        Save translations to JSON file.

        Args:
            locale: Locale code
            translations: Dictionary of translations
            indent: JSON indentation level
        """
        file_path = self.base_path / f"{locale}.json"
        file_path.parent.mkdir(parents=True, exist_ok=True)

        with open(file_path, 'w', encoding='utf-8') as f:
            json.dump(translations, f, ensure_ascii=False, indent=indent, sort_keys=True)

    def save_po(self, locale: str, translations: Dict[str, Any]):
        """
        Save translations to PO file.

        Args:
            locale: Locale code
            translations: Dictionary of translations
        """
        file_path = self.base_path / f"{locale}.po"
        file_path.parent.mkdir(parents=True, exist_ok=True)

        with open(file_path, 'w', encoding='utf-8') as f:
            # Write header
            f.write('# HaLa Translation File\n')
            f.write(f'# Language: {locale}\n')
            f.write('msgid ""\n')
            f.write('msgstr ""\n')
            f.write(f'"Language: {locale}\\n"\n')
            f.write('"Content-Type: text/plain; charset=UTF-8\\n"\n\n')

            # Write translations
            for msgid, msgstr in sorted(translations.items()):
                f.write(f'msgid "{self._escape_po_string(msgid)}"\n')
                f.write(f'msgstr "{self._escape_po_string(msgstr)}"\n\n')

    def _escape_po_string(self, s: str) -> str:
        """
        Escape a string for PO file format.

        Args:
            s: String to escape

        Returns:
            Escaped string
        """
        s = s.replace('\\', '\\\\')
        s = s.replace('"', '\\"')
        s = s.replace('\n', '\\n')
        s = s.replace('\t', '\\t')
        return s

    def discover_locales(self) -> List[str]:
        """
        Discover all available locales in the base path.

        Returns:
            List of locale codes
        """
        locales = set()

        if not self.base_path.exists():
            return []

        for file_path in self.base_path.iterdir():
            if file_path.is_file():
                if file_path.suffix in ['.json', '.po', '.yaml', '.yml']:
                    locales.add(file_path.stem)

        return sorted(list(locales))

    def extract_strings_from_code(self, source_dir: str, patterns: Optional[List[str]] = None) -> List[str]:
        """
        Extract translatable strings from source code.

        Args:
            source_dir: Directory to scan
            patterns: Regex patterns to match translation calls

        Returns:
            List of unique translation keys
        """
        if patterns is None:
            patterns = [
                r't\(["\']([^"\']+)["\']\)',  # t('key')
                r'translate\(["\']([^"\']+)["\']\)',  # translate('key')
                r'_\(["\']([^"\']+)["\']\)',  # _('key')
            ]

        keys = set()
        source_path = Path(source_dir)

        for py_file in source_path.rglob('*.py'):
            try:
                with open(py_file, 'r', encoding='utf-8') as f:
                    content = f.read()

                    for pattern in patterns:
                        matches = re.findall(pattern, content)
                        keys.update(matches)
            except Exception:
                continue

        return sorted(list(keys))
