#!/usr/bin/env python
"""
HaLa i18n CLI tool entry point.

This script provides a command-line interface for managing translations.
"""

import sys
from hala.i18n.tools import TranslationCLI


def main():
    """Main entry point for the CLI."""
    cli = TranslationCLI()
    cli.run()


if __name__ == '__main__':
    main()
