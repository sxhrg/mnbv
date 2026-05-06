"""
Tests for HaLa i18n system.
"""

import pytest
import json
from pathlib import Path
from datetime import datetime

from hala.i18n import (
    I18n, get_translator, set_locale, get_locale,
    TranslationLoader, LocaleFormatter, TranslationValidator
)


class TestI18nCore:
    """Test core i18n functionality."""

    def test_initialization(self):
        """Test I18n initialization."""
        i18n = I18n(default_locale='en', fallback_locale='en')
        assert i18n.default_locale == 'en'
        assert i18n.fallback_locale == 'en'
        assert i18n.get_locale() == 'en'

    def test_set_locale(self):
        """Test setting locale."""
        i18n = I18n()
        i18n.set_locale('zh_CN')
        assert i18n.get_locale() == 'zh_CN'

    def test_invalid_locale(self):
        """Test setting invalid locale."""
        i18n = I18n()
        with pytest.raises(ValueError):
            i18n.set_locale('invalid')

    def test_load_translations(self):
        """Test loading translations."""
        i18n = I18n()
        translations = {
            'ui': {
                'button': {
                    'submit': 'Submit'
                }
            }
        }
        i18n.load_translations('en', translations)
        assert i18n.translate('ui.button.submit') == 'Submit'

    def test_translate_simple(self):
        """Test simple translation."""
        i18n = I18n()
        i18n.load_translations('en', {'greeting': 'Hello'})
        assert i18n.translate('greeting') == 'Hello'

    def test_translate_nested(self):
        """Test nested translation."""
        i18n = I18n()
        translations = {
            'ui': {
                'button': {
                    'submit': 'Submit'
                }
            }
        }
        i18n.load_translations('en', translations)
        assert i18n.translate('ui.button.submit') == 'Submit'

    def test_translate_with_placeholder(self):
        """Test translation with placeholder."""
        i18n = I18n()
        i18n.load_translations('en', {
            'greeting': 'Hello, {name}!'
        })
        result = i18n.translate('greeting', name='Alice')
        assert result == 'Hello, Alice!'

    def test_translate_with_multiple_placeholders(self):
        """Test translation with multiple placeholders."""
        i18n = I18n()
        i18n.load_translations('en', {
            'range': 'Value must be between {min} and {max}'
        })
        result = i18n.translate('range', min=1, max=10)
        assert result == 'Value must be between 1 and 10'

    def test_translate_missing_key(self):
        """Test translation with missing key."""
        i18n = I18n()
        result = i18n.translate('missing.key')
        assert result == 'missing.key'

    def test_translate_with_default(self):
        """Test translation with default value."""
        i18n = I18n()
        result = i18n.translate('missing.key', default='Default')
        assert result == 'Default'

    def test_fallback_locale(self):
        """Test fallback to fallback locale."""
        i18n = I18n(fallback_locale='en')
        i18n.load_translations('en', {'key': 'English'})
        i18n.load_translations('zh_CN', {})
        i18n.set_locale('zh_CN')

        result = i18n.translate('key')
        assert result == 'English'

    def test_has_translation(self):
        """Test checking if translation exists."""
        i18n = I18n()
        i18n.load_translations('en', {'key': 'value'})

        assert i18n.has_translation('key')
        assert not i18n.has_translation('missing')

    def test_get_available_locales(self):
        """Test getting available locales."""
        i18n = I18n()
        i18n.load_translations('en', {})
        i18n.load_translations('zh_CN', {})

        locales = i18n.get_available_locales()
        assert 'en' in locales
        assert 'zh_CN' in locales


class TestTranslationLoader:
    """Test translation loader."""

    def test_load_json(self, tmp_path):
        """Test loading JSON file."""
        # Create test file
        test_file = tmp_path / 'en.json'
        test_data = {'key': 'value'}
        with open(test_file, 'w', encoding='utf-8') as f:
            json.dump(test_data, f)

        loader = TranslationLoader(str(tmp_path))
        result = loader.load_json('en')
        assert result == test_data

    def test_load_nonexistent_file(self, tmp_path):
        """Test loading nonexistent file."""
        loader = TranslationLoader(str(tmp_path))
        result = loader.load_json('nonexistent')
        assert result == {}

    def test_discover_locales(self, tmp_path):
        """Test discovering locales."""
        # Create test files
        (tmp_path / 'en.json').write_text('{}')
        (tmp_path / 'zh_CN.json').write_text('{}')
        (tmp_path / 'ja.json').write_text('{}')

        loader = TranslationLoader(str(tmp_path))
        locales = loader.discover_locales()

        assert 'en' in locales
        assert 'zh_CN' in locales
        assert 'ja' in locales


class TestLocaleFormatter:
    """Test locale formatter."""

    def test_format_number_en(self):
        """Test formatting number in English."""
        formatter = LocaleFormatter('en')
        result = formatter.format_number(1234567.89, decimals=2)
        assert result == '1,234,567.89'

    def test_format_number_de(self):
        """Test formatting number in German."""
        formatter = LocaleFormatter('de')
        result = formatter.format_number(1234567.89, decimals=2)
        assert result == '1.234.567,89'

    def test_format_currency_en(self):
        """Test formatting currency in English."""
        formatter = LocaleFormatter('en')
        result = formatter.format_currency(1234.56)
        assert result == '$1,234.56'

    def test_format_currency_zh_cn(self):
        """Test formatting currency in Chinese."""
        formatter = LocaleFormatter('zh_CN')
        result = formatter.format_currency(1234.56)
        assert result == '¥1,234.56'

    def test_format_currency_de(self):
        """Test formatting currency in German."""
        formatter = LocaleFormatter('de')
        result = formatter.format_currency(1234.56)
        assert result == '1.234,56 €'

    def test_format_date_en(self):
        """Test formatting date in English."""
        formatter = LocaleFormatter('en')
        dt = datetime(2024, 4, 20)
        result = formatter.format_date(dt)
        assert result == '04/20/2024'

    def test_format_date_zh_cn(self):
        """Test formatting date in Chinese."""
        formatter = LocaleFormatter('zh_CN')
        dt = datetime(2024, 4, 20)
        result = formatter.format_date(dt)
        assert result == '2024年04月20日'

    def test_format_percentage(self):
        """Test formatting percentage."""
        formatter = LocaleFormatter('en')
        result = formatter.format_percentage(0.5, decimals=1)
        assert result == '50.0%'

    def test_format_file_size(self):
        """Test formatting file size."""
        formatter = LocaleFormatter('en')

        assert formatter.format_file_size(1024) == '1.00 KiB'
        assert formatter.format_file_size(1024 * 1024) == '1.00 MiB'
        assert formatter.format_file_size(1024 * 1024 * 1024) == '1.00 GiB'

    def test_format_distance_metric(self):
        """Test formatting distance in metric."""
        formatter = LocaleFormatter('en')

        assert formatter.format_distance(500, metric=True) == '500 m'
        assert formatter.format_distance(1500, metric=True) == '1.50 km'

    def test_format_distance_imperial(self):
        """Test formatting distance in imperial."""
        formatter = LocaleFormatter('en')

        result = formatter.format_distance(1000, metric=False)
        assert 'ft' in result or 'mi' in result


class TestTranslationValidator:
    """Test translation validator."""

    def test_validate_completeness(self):
        """Test validating completeness."""
        validator = TranslationValidator()

        ref = {'key1': 'value1', 'key2': 'value2'}
        target = {'key1': 'translated1'}

        issues = validator.validate_completeness('en', 'zh_CN', ref, target)
        assert len(issues) == 1
        assert issues[0]['type'] == 'missing_translation'
        assert issues[0]['key'] == 'key2'

    def test_validate_placeholders(self):
        """Test validating placeholders."""
        validator = TranslationValidator()

        translations = {
            'valid': 'Hello {name}',
            'invalid': 'Hello {invalid-name}'
        }

        issues = validator.validate_placeholders(translations, 'en')
        assert len(issues) > 0

    def test_validate_formatting(self):
        """Test validating formatting."""
        validator = TranslationValidator()

        translations = {
            'whitespace': ' text ',
            'double_space': 'text  text',
            'empty': ''
        }

        issues = validator.validate_formatting(translations, 'en')
        assert len(issues) >= 3

    def test_validate_consistency(self):
        """Test validating consistency."""
        validator = TranslationValidator()

        ref = {'greeting': 'Hello {name}'}
        target = {'greeting': 'Bonjour {nom}'}

        issues = validator.validate_consistency(ref, target, 'en', 'fr')
        assert len(issues) > 0
        assert issues[0]['type'] == 'placeholder_mismatch'

    def test_calculate_coverage(self):
        """Test calculating coverage."""
        validator = TranslationValidator()

        ref = {'key1': 'value1', 'key2': 'value2', 'key3': 'value3'}
        target = {'key1': 'translated1', 'key2': 'translated2'}

        coverage = validator.calculate_coverage(ref, target)
        assert coverage == 66.67


class TestGlobalAPI:
    """Test global API functions."""

    def test_get_translator(self):
        """Test getting global translator."""
        t = get_translator()
        assert isinstance(t, I18n)

    def test_set_get_locale(self):
        """Test setting and getting global locale."""
        set_locale('zh_CN')
        assert get_locale() == 'zh_CN'

        # Reset to default
        set_locale('en')


class TestIntegration:
    """Integration tests."""

    def test_full_workflow(self, tmp_path):
        """Test full translation workflow."""
        # Create translation files
        en_file = tmp_path / 'en.json'
        zh_file = tmp_path / 'zh_CN.json'

        en_data = {
            'ui': {
                'button': {
                    'submit': 'Submit',
                    'cancel': 'Cancel'
                }
            },
            'greeting': 'Hello, {name}!'
        }

        zh_data = {
            'ui': {
                'button': {
                    'submit': '提交',
                    'cancel': '取消'
                }
            },
            'greeting': '你好，{name}！'
        }

        with open(en_file, 'w', encoding='utf-8') as f:
            json.dump(en_data, f, ensure_ascii=False)

        with open(zh_file, 'w', encoding='utf-8') as f:
            json.dump(zh_data, f, ensure_ascii=False)

        # Load and use translations
        i18n = I18n()
        i18n.load_from_directory(str(tmp_path))

        # Test English
        i18n.set_locale('en')
        assert i18n.translate('ui.button.submit') == 'Submit'
        assert i18n.translate('greeting', name='Alice') == 'Hello, Alice!'

        # Test Chinese
        i18n.set_locale('zh_CN')
        assert i18n.translate('ui.button.submit') == '提交'
        assert i18n.translate('greeting', name='Alice') == '你好，Alice！'

    def test_with_formatter(self):
        """Test integration with formatter."""
        i18n = I18n()
        i18n.set_locale('zh_CN')

        formatter = LocaleFormatter('zh_CN')

        # Format currency
        amount = formatter.format_currency(1234.56)
        assert '¥' in amount

        # Format date
        dt = datetime(2024, 4, 20)
        date_str = formatter.format_date(dt)
        assert '2024' in date_str
        assert '04' in date_str or '4' in date_str


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
