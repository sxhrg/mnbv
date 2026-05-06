#!/usr/bin/env python3
"""
HaLa Plugin Template Generator

This script generates a basic plugin template for HaLa plugin development.
"""

import os
import sys
import argparse
from datetime import datetime


PLUGIN_TEMPLATE = """#include "plugin_api.h"
#include <cstring>
#include <cstdio>

// {plugin_name} - {description}
// Author: {author}
// License: {license}

// Plugin data structure
struct {plugin_class}Data {{
    int initialized;
    // Add your plugin data here
}};

// Plugin initialization
static HaLaPluginResult HALA_PLUGIN_CALL {plugin_func}_init(HaLaPluginContext* context) {{
    if (!context || !context->host) {{
        return HALA_PLUGIN_ERROR_INVALID_PARAM;
    }}

    // Allocate plugin data
    {plugin_class}Data* data = static_cast<{plugin_class}Data*>(
        context->host->allocate(sizeof({plugin_class}Data))
    );

    if (!data) {{
        return HALA_PLUGIN_ERROR_OUT_OF_MEMORY;
    }}

    // Initialize data
    data->initialized = 1;

    context->plugin_data = data;

    context->host->log_info("{plugin_name} initialized");

    return HALA_PLUGIN_SUCCESS;
}}

// Plugin shutdown
static HaLaPluginResult HALA_PLUGIN_CALL {plugin_func}_shutdown(HaLaPluginContext* context) {{
    if (!context || !context->host) {{
        return HALA_PLUGIN_ERROR_INVALID_PARAM;
    }}

    if (context->plugin_data) {{
        {plugin_class}Data* data = static_cast<{plugin_class}Data*>(context->plugin_data);

        context->host->log_info("{plugin_name} shutting down");

        context->host->deallocate(context->plugin_data);
        context->plugin_data = nullptr;
    }}

    return HALA_PLUGIN_SUCCESS;
}}

// Plugin configuration
static HaLaPluginResult HALA_PLUGIN_CALL {plugin_func}_configure(
    HaLaPluginContext* context,
    const char* key,
    const char* value)
{{
    if (!context || !key || !value) {{
        return HALA_PLUGIN_ERROR_INVALID_PARAM;
    }}

    {plugin_class}Data* data = static_cast<{plugin_class}Data*>(context->plugin_data);
    if (!data) {{
        return HALA_PLUGIN_ERROR_NOT_INITIALIZED;
    }}

    // Handle configuration
    // Add your configuration handling here

    return HALA_PLUGIN_ERROR_NOT_FOUND;
}}

// Plugin metadata
static const HaLaPluginDependency {plugin_func}_dependencies[] = {{
    // Add dependencies here
}};

static const HaLaPluginInfo {plugin_func}_info = {{
    .name = "{plugin_name}",
    .description = "{description}",
    .author = "{author}",
    .license = "{license}",
    .version = {{{version_major}, {version_minor}, {version_patch}}},
    .api_version = {{HALA_PLUGIN_API_VERSION_MAJOR,
                   HALA_PLUGIN_API_VERSION_MINOR,
                   HALA_PLUGIN_API_VERSION_PATCH}},
    .type = HALA_PLUGIN_TYPE_{plugin_type},
    .capabilities = {capabilities},
    .dependencies = {plugin_func}_dependencies,
    .dependency_count = 0
}};

// Plugin interface
static const HaLaPluginInterface {plugin_func}_interface = {{
    .info = {plugin_func}_info,
    .init = {plugin_func}_init,
    .shutdown = {plugin_func}_shutdown,
    .configure = {plugin_func}_configure,
    .reserved = {{0}}
}};

// Plugin entry point
HALA_PLUGIN_API const HaLaPluginInterface* HALA_PLUGIN_CALL hala_plugin_get_interface(void) {{
    return &{plugin_func}_interface;
}}
"""

CMAKE_TEMPLATE = """cmake_minimum_required(VERSION 3.15)
project({plugin_name})

# Plugin library
add_library({plugin_name} SHARED
    {plugin_name}.cpp
)

target_include_directories({plugin_name} PRIVATE
    ${{CMAKE_CURRENT_SOURCE_DIR}}/../..
)

target_compile_features({plugin_name} PRIVATE cxx_std_17)

# Set output name
set_target_properties({plugin_name} PROPERTIES
    PREFIX ""
    OUTPUT_NAME "{plugin_name}"
)

# Define exports for Windows
target_compile_definitions({plugin_name} PRIVATE HALA_PLUGIN_EXPORTS)

# Install
install(TARGETS {plugin_name}
    LIBRARY DESTINATION lib/plugins
    RUNTIME DESTINATION bin/plugins
)
"""

README_TEMPLATE = """# {plugin_name}

{description}

## Information

- **Author**: {author}
- **License**: {license}
- **Version**: {version_major}.{version_minor}.{version_patch}
- **Type**: {plugin_type}

## Building

```bash
mkdir build
cd build
cmake ..
cmake --build .
```

## Installation

Copy the built plugin library to the HaLa plugins directory.

## Configuration

This plugin supports the following configuration options:

- `option1`: Description of option 1
- `option2`: Description of option 2

## Usage

```cpp
// Load the plugin
manager.loadPlugin("./{plugin_name}.dll");

// Configure the plugin
manager.configurePlugin("{plugin_name}", "option1", "value1");
```

## License

{license}

## Author

{author}

Generated on {date}
"""


def to_class_name(name):
    """Convert plugin name to class name (CamelCase)"""
    return ''.join(word.capitalize() for word in name.replace('-', '_').split('_'))


def to_func_name(name):
    """Convert plugin name to function name (snake_case)"""
    return name.replace('-', '_').lower()


def generate_plugin(args):
    """Generate plugin template files"""

    # Create output directory
    output_dir = args.output or args.name
    os.makedirs(output_dir, exist_ok=True)

    # Prepare template variables
    plugin_class = to_class_name(args.name)
    plugin_func = to_func_name(args.name)

    # Parse version
    version_parts = args.version.split('.')
    version_major = version_parts[0] if len(version_parts) > 0 else '1'
    version_minor = version_parts[1] if len(version_parts) > 1 else '0'
    version_patch = version_parts[2] if len(version_parts) > 2 else '0'

    # Determine capabilities
    capabilities = []
    if args.multithreaded:
        capabilities.append('HALA_PLUGIN_CAP_MULTITHREADED')
    if args.gpu:
        capabilities.append('HALA_PLUGIN_CAP_GPU_ACCELERATED')
    if args.network:
        capabilities.append('HALA_PLUGIN_CAP_NETWORK_ACCESS')
    if args.file_access:
        capabilities.append('HALA_PLUGIN_CAP_FILE_ACCESS')

    capabilities_str = ' | '.join(capabilities) if capabilities else 'HALA_PLUGIN_CAP_NONE'

    template_vars = {
        'plugin_name': args.name,
        'plugin_class': plugin_class,
        'plugin_func': plugin_func,
        'description': args.description,
        'author': args.author,
        'license': args.license,
        'version_major': version_major,
        'version_minor': version_minor,
        'version_patch': version_patch,
        'plugin_type': args.type.upper(),
        'capabilities': capabilities_str,
        'date': datetime.now().strftime('%Y-%m-%d')
    }

    # Generate plugin source file
    plugin_file = os.path.join(output_dir, f"{args.name}.cpp")
    with open(plugin_file, 'w') as f:
        f.write(PLUGIN_TEMPLATE.format(**template_vars))
    print(f"Generated: {plugin_file}")

    # Generate CMakeLists.txt
    cmake_file = os.path.join(output_dir, "CMakeLists.txt")
    with open(cmake_file, 'w') as f:
        f.write(CMAKE_TEMPLATE.format(**template_vars))
    print(f"Generated: {cmake_file}")

    # Generate README.md
    readme_file = os.path.join(output_dir, "README.md")
    with open(readme_file, 'w') as f:
        f.write(README_TEMPLATE.format(**template_vars))
    print(f"Generated: {readme_file}")

    print(f"\nPlugin template generated successfully in: {output_dir}")
    print("\nNext steps:")
    print(f"1. cd {output_dir}")
    print("2. Implement your plugin functionality")
    print("3. mkdir build && cd build")
    print("4. cmake ..")
    print("5. cmake --build .")


def main():
    parser = argparse.ArgumentParser(
        description='Generate HaLa plugin template',
        formatter_class=argparse.RawDescriptionHelpFormatter
    )

    parser.add_argument('name', help='Plugin name (e.g., my_plugin)')
    parser.add_argument('-d', '--description', default='A HaLa plugin',
                       help='Plugin description')
    parser.add_argument('-a', '--author', default='Plugin Author',
                       help='Plugin author')
    parser.add_argument('-l', '--license', default='MIT',
                       help='Plugin license')
    parser.add_argument('-v', '--version', default='1.0.0',
                       help='Plugin version (e.g., 1.0.0)')
    parser.add_argument('-t', '--type', default='custom',
                       choices=['algorithm', 'data_format', 'visualization', 'ui', 'custom'],
                       help='Plugin type')
    parser.add_argument('-o', '--output', help='Output directory')
    parser.add_argument('--multithreaded', action='store_true',
                       help='Enable multithreaded capability')
    parser.add_argument('--gpu', action='store_true',
                       help='Enable GPU acceleration capability')
    parser.add_argument('--network', action='store_true',
                       help='Enable network access capability')
    parser.add_argument('--file-access', action='store_true',
                       help='Enable file access capability')

    args = parser.parse_args()

    try:
        generate_plugin(args)
    except Exception as e:
        print(f"Error: {e}", file=sys.stderr)
        return 1

    return 0


if __name__ == '__main__':
    sys.exit(main())
