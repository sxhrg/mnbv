"""
HaLa Internationalization (i18n) Module

This module provides comprehensive internationalization and localization support
for the HaLa project, including:
- Multi-language translation management
- Locale-specific formatting (dates, numbers, currencies)
- Cultural adaptation
- Translation tools and utilities
"""

from .core import I18n, get_translator, set_locale, get_locale
from .loader import TranslationLoader
from .formatter import LocaleFormatter
from .validator import TranslationValidator

__all__ = [
    'I18n',
    'get_translator',
    'set_locale',
    'get_locale',
    'TranslationLoader',
    'LocaleFormatter',
    'TranslationValidator',
]

__version__ = '1.0.0'
