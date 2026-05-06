"""
Example usage of HaLa i18n system.

This script demonstrates various features of the i18n system.
"""

from datetime import datetime
from hala.i18n import (
    I18n, get_translator, set_locale, get_locale,
    LocaleFormatter, TranslationValidator, TranslationLoader
)


def example_basic_translation():
    """Example: Basic translation."""
    print("=" * 60)
    print("Example 1: Basic Translation")
    print("=" * 60)

    # Get global translator
    t = get_translator()

    # Load translations
    t.load_from_directory('i18n/locales/')

    # Set locale to Chinese
    set_locale('zh_CN')

    # Translate simple text
    print(f"Submit button: {t.translate('ui.button.submit')}")
    print(f"Cancel button: {t.translate('ui.button.cancel')}")
    print(f"Save button: {t.translate('ui.button.save')}")

    # Switch to Japanese
    set_locale('ja')
    print(f"\nJapanese Submit: {t.translate('ui.button.submit')}")
    print(f"Japanese Cancel: {t.translate('ui.button.cancel')}")

    print()


def example_placeholders():
    """Example: Translation with placeholders."""
    print("=" * 60)
    print("Example 2: Placeholders")
    print("=" * 60)

    t = get_translator()
    t.load_from_directory('i18n/locales/')

    # English
    set_locale('en')
    print(f"English: {t.translate('validation.min_length', min=8)}")
    print(f"English: {t.translate('validation.max_length', max=100)}")

    # Chinese
    set_locale('zh_CN')
    print(f"Chinese: {t.translate('validation.min_length', min=8)}")
    print(f"Chinese: {t.translate('validation.max_length', max=100)}")

    print()


def example_number_formatting():
    """Example: Number formatting."""
    print("=" * 60)
    print("Example 3: Number Formatting")
    print("=" * 60)

    number = 1234567.89

    # English
    formatter_en = LocaleFormatter('en')
    print(f"English: {formatter_en.format_number(number, decimals=2)}")

    # Chinese
    formatter_zh = LocaleFormatter('zh_CN')
    print(f"Chinese: {formatter_zh.format_number(number, decimals=2)}")

    # German
    formatter_de = LocaleFormatter('de')
    print(f"German: {formatter_de.format_number(number, decimals=2)}")

    # French
    formatter_fr = LocaleFormatter('fr')
    print(f"French: {formatter_fr.format_number(number, decimals=2)}")

    print()


def example_currency_formatting():
    """Example: Currency formatting."""
    print("=" * 60)
    print("Example 4: Currency Formatting")
    print("=" * 60)

    amount = 1234.56

    locales = {
        'en': 'English (USD)',
        'zh_CN': 'Chinese (CNY)',
        'ja': 'Japanese (JPY)',
        'de': 'German (EUR)',
        'fr': 'French (EUR)',
    }

    for locale, name in locales.items():
        formatter = LocaleFormatter(locale)
        formatted = formatter.format_currency(amount)
        print(f"{name:20s}: {formatted}")

    print()


def example_date_formatting():
    """Example: Date formatting."""
    print("=" * 60)
    print("Example 5: Date Formatting")
    print("=" * 60)

    dt = datetime(2024, 4, 20, 15, 30)

    locales = {
        'en': 'English',
        'zh_CN': 'Chinese (Simplified)',
        'ja': 'Japanese',
        'ko': 'Korean',
        'de': 'German',
        'fr': 'French',
    }

    for locale, name in locales.items():
        formatter = LocaleFormatter(locale)
        date_str = formatter.format_date(dt)
        time_str = formatter.format_time(dt)
        print(f"{name:25s}: {date_str} {time_str}")

    print()


def example_file_size_formatting():
    """Example: File size formatting."""
    print("=" * 60)
    print("Example 6: File Size Formatting")
    print("=" * 60)

    formatter = LocaleFormatter('en')

    sizes = [
        1024,                    # 1 KB
        1024 * 1024,            # 1 MB
        1024 * 1024 * 100,      # 100 MB
        1024 * 1024 * 1024,     # 1 GB
        1024 * 1024 * 1024 * 5, # 5 GB
    ]

    for size in sizes:
        formatted = formatter.format_file_size(size)
        print(f"{size:15,d} bytes = {formatted}")

    print()


def example_validation():
    """Example: Translation validation."""
    print("=" * 60)
    print("Example 7: Translation Validation")
    print("=" * 60)

    validator = TranslationValidator()
    loader = TranslationLoader('i18n/locales/')

    # Load reference and target translations
    ref_translations = loader.load_json('en')
    target_translations = loader.load_json('zh_CN')

    # Calculate coverage
    coverage = validator.calculate_coverage(ref_translations, target_translations)
    print(f"Translation coverage: {coverage}%")

    # Validate completeness
    issues = validator.validate_completeness(
        'en', 'zh_CN', ref_translations, target_translations
    )

    if issues:
        print(f"\nFound {len(issues)} missing translations:")
        for issue in issues[:5]:  # Show first 5
            print(f"  - {issue['key']}")
    else:
        print("\nAll translations are complete!")

    print()


def example_multiple_locales():
    """Example: Working with multiple locales."""
    print("=" * 60)
    print("Example 8: Multiple Locales")
    print("=" * 60)

    t = get_translator()
    t.load_from_directory('i18n/locales/')

    # Get available locales
    locales = t.get_available_locales()
    print(f"Available locales: {', '.join(locales)}")

    # Translate same key in different locales
    key = 'ui.button.submit'
    print(f"\nTranslation of '{key}':")

    for locale in sorted(locales):
        t.set_locale(locale)
        translation = t.translate(key)
        print(f"  {locale:8s}: {translation}")

    print()


def example_fallback():
    """Example: Fallback mechanism."""
    print("=" * 60)
    print("Example 9: Fallback Mechanism")
    print("=" * 60)

    i18n = I18n(fallback_locale='en')
    i18n.load_from_directory('i18n/locales/')

    # Set to Chinese
    i18n.set_locale('zh_CN')

    # Translate existing key
    existing = i18n.translate('ui.button.submit')
    print(f"Existing key (Chinese): {existing}")

    # Translate non-existing key (should fallback to English)
    nonexistent = i18n.translate('nonexistent.key', default='Fallback value')
    print(f"Non-existing key (fallback): {nonexistent}")

    print()


def example_custom_formatting():
    """Example: Custom date/time formatting."""
    print("=" * 60)
    print("Example 10: Custom Formatting")
    print("=" * 60)

    dt = datetime(2024, 4, 20, 15, 30, 45)
    formatter = LocaleFormatter('en')

    # Custom date formats
    formats = [
        '%Y-%m-%d',
        '%d/%m/%Y',
        '%B %d, %Y',
        '%Y年%m月%d日',
    ]

    print("Custom date formats:")
    for fmt in formats:
        formatted = formatter.format_date(dt, format_str=fmt)
        print(f"  {fmt:20s}: {formatted}")

    # Percentage formatting
    print("\nPercentage formatting:")
    values = [0.1, 0.5, 0.75, 0.999]
    for value in values:
        formatted = formatter.format_percentage(value, decimals=2)
        print(f"  {value:6.3f} = {formatted}")

    print()


def main():
    """Run all examples."""
    print("\n" + "=" * 60)
    print("HaLa i18n System Examples")
    print("=" * 60 + "\n")

    try:
        example_basic_translation()
        example_placeholders()
        example_number_formatting()
        example_currency_formatting()
        example_date_formatting()
        example_file_size_formatting()
        example_validation()
        example_multiple_locales()
        example_fallback()
        example_custom_formatting()

        print("=" * 60)
        print("All examples completed successfully!")
        print("=" * 60)

    except Exception as e:
        print(f"\nError running examples: {e}")
        import traceback
        traceback.print_exc()


if __name__ == '__main__':
    main()
