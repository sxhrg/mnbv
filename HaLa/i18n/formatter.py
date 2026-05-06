"""
Locale-specific formatting for dates, numbers, currencies, and units.
"""

from datetime import datetime, date
from decimal import Decimal
from typing import Optional, Union
import locale as system_locale


class LocaleFormatter:
    """Format dates, numbers, currencies, and units according to locale."""

    def __init__(self, locale: str = 'en'):
        """
        Initialize the locale formatter.

        Args:
            locale: Locale code
        """
        self.locale = locale
        self._locale_settings = self._get_locale_settings(locale)

    def _get_locale_settings(self, locale: str) -> dict:
        """
        Get locale-specific settings.

        Args:
            locale: Locale code

        Returns:
            Dictionary of locale settings
        """
        settings = {
            'en': {
                'decimal_separator': '.',
                'thousands_separator': ',',
                'currency_symbol': '$',
                'currency_position': 'before',
                'date_format': '%m/%d/%Y',
                'time_format': '%I:%M %p',
                'datetime_format': '%m/%d/%Y %I:%M %p',
                'first_day_of_week': 0,  # Sunday
            },
            'zh_CN': {
                'decimal_separator': '.',
                'thousands_separator': ',',
                'currency_symbol': '¥',
                'currency_position': 'before',
                'date_format': '%Y年%m月%d日',
                'time_format': '%H:%M',
                'datetime_format': '%Y年%m月%d日 %H:%M',
                'first_day_of_week': 1,  # Monday
            },
            'zh_TW': {
                'decimal_separator': '.',
                'thousands_separator': ',',
                'currency_symbol': 'NT$',
                'currency_position': 'before',
                'date_format': '%Y年%m月%d日',
                'time_format': '%H:%M',
                'datetime_format': '%Y年%m月%d日 %H:%M',
                'first_day_of_week': 1,
            },
            'ja': {
                'decimal_separator': '.',
                'thousands_separator': ',',
                'currency_symbol': '¥',
                'currency_position': 'before',
                'date_format': '%Y年%m月%d日',
                'time_format': '%H:%M',
                'datetime_format': '%Y年%m月%d日 %H:%M',
                'first_day_of_week': 0,
            },
            'ko': {
                'decimal_separator': '.',
                'thousands_separator': ',',
                'currency_symbol': '₩',
                'currency_position': 'before',
                'date_format': '%Y년 %m월 %d일',
                'time_format': '%H:%M',
                'datetime_format': '%Y년 %m월 %d일 %H:%M',
                'first_day_of_week': 0,
            },
            'de': {
                'decimal_separator': ',',
                'thousands_separator': '.',
                'currency_symbol': '€',
                'currency_position': 'after',
                'date_format': '%d.%m.%Y',
                'time_format': '%H:%M',
                'datetime_format': '%d.%m.%Y %H:%M',
                'first_day_of_week': 1,
            },
            'fr': {
                'decimal_separator': ',',
                'thousands_separator': ' ',
                'currency_symbol': '€',
                'currency_position': 'after',
                'date_format': '%d/%m/%Y',
                'time_format': '%H:%M',
                'datetime_format': '%d/%m/%Y %H:%M',
                'first_day_of_week': 1,
            },
            'es': {
                'decimal_separator': ',',
                'thousands_separator': '.',
                'currency_symbol': '€',
                'currency_position': 'after',
                'date_format': '%d/%m/%Y',
                'time_format': '%H:%M',
                'datetime_format': '%d/%m/%Y %H:%M',
                'first_day_of_week': 1,
            },
            'ru': {
                'decimal_separator': ',',
                'thousands_separator': ' ',
                'currency_symbol': '₽',
                'currency_position': 'after',
                'date_format': '%d.%m.%Y',
                'time_format': '%H:%M',
                'datetime_format': '%d.%m.%Y %H:%M',
                'first_day_of_week': 1,
            },
            'pt': {
                'decimal_separator': ',',
                'thousands_separator': '.',
                'currency_symbol': 'R$',
                'currency_position': 'before',
                'date_format': '%d/%m/%Y',
                'time_format': '%H:%M',
                'datetime_format': '%d/%m/%Y %H:%M',
                'first_day_of_week': 0,
            },
        }

        return settings.get(locale, settings['en'])

    def format_number(self, number: Union[int, float, Decimal],
                     decimals: Optional[int] = None) -> str:
        """
        Format a number according to locale.

        Args:
            number: Number to format
            decimals: Number of decimal places (None for auto)

        Returns:
            Formatted number string
        """
        if decimals is not None:
            number = round(float(number), decimals)
            num_str = f"{number:.{decimals}f}"
        else:
            num_str = str(number)

        # Split into integer and decimal parts
        if '.' in num_str:
            int_part, dec_part = num_str.split('.')
        else:
            int_part, dec_part = num_str, ''

        # Add thousands separators
        int_part = self._add_thousands_separator(int_part)

        # Combine with locale-specific decimal separator
        if dec_part:
            return f"{int_part}{self._locale_settings['decimal_separator']}{dec_part}"
        return int_part

    def _add_thousands_separator(self, num_str: str) -> str:
        """
        Add thousands separator to number string.

        Args:
            num_str: Number string

        Returns:
            Formatted string with separators
        """
        separator = self._locale_settings['thousands_separator']
        result = []
        for i, digit in enumerate(reversed(num_str)):
            if i > 0 and i % 3 == 0:
                result.append(separator)
            result.append(digit)
        return ''.join(reversed(result))

    def format_currency(self, amount: Union[int, float, Decimal],
                       currency: Optional[str] = None,
                       decimals: int = 2) -> str:
        """
        Format currency according to locale.

        Args:
            amount: Amount to format
            currency: Currency symbol override
            decimals: Number of decimal places

        Returns:
            Formatted currency string
        """
        formatted_number = self.format_number(amount, decimals)
        symbol = currency or self._locale_settings['currency_symbol']

        if self._locale_settings['currency_position'] == 'before':
            return f"{symbol}{formatted_number}"
        else:
            return f"{formatted_number} {symbol}"

    def format_date(self, dt: Union[datetime, date],
                   format_str: Optional[str] = None) -> str:
        """
        Format date according to locale.

        Args:
            dt: Date or datetime object
            format_str: Custom format string override

        Returns:
            Formatted date string
        """
        format_str = format_str or self._locale_settings['date_format']
        return dt.strftime(format_str)

    def format_time(self, dt: datetime,
                   format_str: Optional[str] = None) -> str:
        """
        Format time according to locale.

        Args:
            dt: Datetime object
            format_str: Custom format string override

        Returns:
            Formatted time string
        """
        format_str = format_str or self._locale_settings['time_format']
        return dt.strftime(format_str)

    def format_datetime(self, dt: datetime,
                       format_str: Optional[str] = None) -> str:
        """
        Format datetime according to locale.

        Args:
            dt: Datetime object
            format_str: Custom format string override

        Returns:
            Formatted datetime string
        """
        format_str = format_str or self._locale_settings['datetime_format']
        return dt.strftime(format_str)

    def format_percentage(self, value: Union[int, float, Decimal],
                         decimals: int = 1) -> str:
        """
        Format percentage according to locale.

        Args:
            value: Percentage value (e.g., 0.5 for 50%)
            decimals: Number of decimal places

        Returns:
            Formatted percentage string
        """
        percentage = float(value) * 100
        formatted = self.format_number(percentage, decimals)
        return f"{formatted}%"

    def format_file_size(self, size_bytes: int, binary: bool = True) -> str:
        """
        Format file size in human-readable format.

        Args:
            size_bytes: Size in bytes
            binary: Use binary (1024) or decimal (1000) units

        Returns:
            Formatted file size string
        """
        units = ['B', 'KB', 'MB', 'GB', 'TB', 'PB']
        if binary:
            units = ['B', 'KiB', 'MiB', 'GiB', 'TiB', 'PiB']
            divisor = 1024
        else:
            divisor = 1000

        size = float(size_bytes)
        unit_index = 0

        while size >= divisor and unit_index < len(units) - 1:
            size /= divisor
            unit_index += 1

        if unit_index == 0:
            return f"{int(size)} {units[unit_index]}"
        else:
            return f"{self.format_number(size, 2)} {units[unit_index]}"

    def format_distance(self, meters: float, metric: bool = True) -> str:
        """
        Format distance in appropriate units.

        Args:
            meters: Distance in meters
            metric: Use metric (True) or imperial (False) units

        Returns:
            Formatted distance string
        """
        if metric:
            if meters < 1000:
                return f"{self.format_number(meters, 0)} m"
            else:
                km = meters / 1000
                return f"{self.format_number(km, 2)} km"
        else:
            feet = meters * 3.28084
            if feet < 5280:
                return f"{self.format_number(feet, 0)} ft"
            else:
                miles = feet / 5280
                return f"{self.format_number(miles, 2)} mi"

    def get_first_day_of_week(self) -> int:
        """
        Get the first day of week for the locale.

        Returns:
            Day number (0=Sunday, 1=Monday, etc.)
        """
        return self._locale_settings['first_day_of_week']
