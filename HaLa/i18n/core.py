"""
Core i18n functionality for HaLa project.

Provides the main translation engine, locale management, and translation API.
"""

import os
import json
import threading
from typing import Dict, Optional, Any, List
from pathlib import Path


class I18n:
    """Main internationalization class for managing translations."""

    def __init__(self, default_locale: str = 'en', fallback_locale: str = 'en'):
        """
        Initialize the i18n system.

        Args:
            default_locale: Default locale to use
            fallback_locale: Fallback locale when translation is missing
        """
        self.default_locale = default_locale
        self.fallback_locale = fallback_locale
        self._current_locale = default_locale
        self._translations: Dict[str, Dict[str, Any]] = {}
        self._lock = threading.RLock()
        self._locale_data: Dict[str, Dict[str, Any]] = {}

        # Supported locales
        self.supported_locales = [
            'en',      # English
            'zh_CN',   # Chinese Simplified
            'zh_TW',   # Chinese Traditional
            'ja',      # Japanese
            'ko',      # Korean
            'de',      # German
            'fr',      # French
            'es',      # Spanish
            'ru',      # Russian
            'pt',      # Portuguese
        ]

    def load_translations(self, locale: str, translations: Dict[str, Any]):
        """
        Load translations for a specific locale.

        Args:
            locale: Locale code
            translations: Dictionary of translations
        """
        with self._lock:
            if locale not in self._translations:
                self._translations[locale] = {}
            self._translations[locale].update(translations)

    def load_from_file(self, locale: str, file_path: str):
        """
        Load translations from a JSON file.

        Args:
            locale: Locale code
            file_path: Path to translation file
        """
        with open(file_path, 'r', encoding='utf-8') as f:
            translations = json.load(f)
            self.load_translations(locale, translations)

    def load_from_directory(self, directory: str):
        """
        Load all translation files from a directory.

        Args:
            directory: Directory containing translation files
        """
        dir_path = Path(directory)
        for locale_file in dir_path.glob('*.json'):
            locale = locale_file.stem
            if locale in self.supported_locales:
                self.load_from_file(locale, str(locale_file))

    def set_locale(self, locale: str):
        """
        Set the current locale.

        Args:
            locale: Locale code to set
        """
        if locale not in self.supported_locales:
            raise ValueError(f"Unsupported locale: {locale}")
        with self._lock:
            self._current_locale = locale

    def get_locale(self) -> str:
        """Get the current locale."""
        return self._current_locale

    def translate(self, key: str, locale: Optional[str] = None,
                  default: Optional[str] = None, **kwargs) -> str:
        """
        Translate a key to the current or specified locale.

        Args:
            key: Translation key (supports dot notation, e.g., 'ui.button.submit')
            locale: Optional locale override
            default: Default value if translation not found
            **kwargs: Variables for string formatting

        Returns:
            Translated string
        """
        locale = locale or self._current_locale

        with self._lock:
            # Try to get translation from current locale
            translation = self._get_nested_value(
                self._translations.get(locale, {}), key
            )

            # Fallback to fallback locale
            if translation is None and locale != self.fallback_locale:
                translation = self._get_nested_value(
                    self._translations.get(self.fallback_locale, {}), key
                )

            # Use default or key itself
            if translation is None:
                translation = default or key

        # Format with variables
        if kwargs:
            try:
                translation = translation.format(**kwargs)
            except (KeyError, ValueError):
                pass

        return translation

    def _get_nested_value(self, data: Dict[str, Any], key: str) -> Optional[str]:
        """
        Get nested dictionary value using dot notation.

        Args:
            data: Dictionary to search
            key: Dot-separated key path

        Returns:
            Value if found, None otherwise
        """
        keys = key.split('.')
        current = data

        for k in keys:
            if isinstance(current, dict) and k in current:
                current = current[k]
            else:
                return None

        return current if isinstance(current, str) else None

    def has_translation(self, key: str, locale: Optional[str] = None) -> bool:
        """
        Check if a translation exists for a key.

        Args:
            key: Translation key
            locale: Optional locale override

        Returns:
            True if translation exists
        """
        locale = locale or self._current_locale
        with self._lock:
            return self._get_nested_value(
                self._translations.get(locale, {}), key
            ) is not None

    def get_available_locales(self) -> List[str]:
        """Get list of locales with loaded translations."""
        with self._lock:
            return list(self._translations.keys())

    def pluralize(self, key: str, count: int, locale: Optional[str] = None,
                  **kwargs) -> str:
        """
        Get pluralized translation based on count.

        Args:
            key: Base translation key
            count: Count for pluralization
            locale: Optional locale override
            **kwargs: Additional format variables

        Returns:
            Pluralized translation
        """
        locale = locale or self._current_locale

        # Determine plural form based on locale rules
        plural_key = self._get_plural_key(key, count, locale)

        kwargs['count'] = count
        return self.translate(plural_key, locale=locale, **kwargs)

    def _get_plural_key(self, key: str, count: int, locale: str) -> str:
        """
        Determine the correct plural form key based on locale rules.

        Args:
            key: Base key
            count: Count value
            locale: Locale code

        Returns:
            Key with plural suffix
        """
        # Simplified plural rules (can be extended)
        if locale in ['zh_CN', 'zh_TW', 'ja', 'ko']:
            # No plural forms in these languages
            return key
        elif locale in ['ru']:
            # Russian has complex plural rules
            if count % 10 == 1 and count % 100 != 11:
                return f"{key}.one"
            elif count % 10 in [2, 3, 4] and count % 100 not in [12, 13, 14]:
                return f"{key}.few"
            else:
                return f"{key}.many"
        else:
            # English and similar languages
            if count == 1:
                return f"{key}.one"
            else:
                return f"{key}.other"


# Global i18n instance
_global_i18n = I18n()


def get_translator() -> I18n:
    """Get the global i18n instance."""
    return _global_i18n


def set_locale(locale: str):
    """Set the global locale."""
    _global_i18n.set_locale(locale)


def get_locale() -> str:
    """Get the current global locale."""
    return _global_i18n.get_locale()


def t(key: str, **kwargs) -> str:
    """
    Shorthand translation function.

    Args:
        key: Translation key
        **kwargs: Format variables

    Returns:
        Translated string
    """
    return _global_i18n.translate(key, **kwargs)
