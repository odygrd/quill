import sys
import os
import re


def add_external_fmt(content, header, macro_replace):
    """Make the header include the {fmt} of the application instead of its own content with QUILL_FMT_EXTERNAL."""
    if 'QUILL_FMT_EXTERNAL' in content or not header.endswith('.h'):
        return content

    guard = f"{macro_replace}_{header.upper().replace('.', '_').replace('-', '_')}_"
    match = re.fullmatch(rf'(.*?#define {guard}\n)(.*)(#endif\s*// {guard}\s*)', content, re.DOTALL)
    if match is None:
        sys.exit(f"{header}: the include guard {guard} is needed to add the QUILL_FMT_EXTERNAL switch")

    return f'''{match[1]}
#ifdef QUILL_FMT_EXTERNAL
#  include "quill/bundled/ExternalFmt.h"  // IWYU pragma: export
#  include <fmt/{header}>  // IWYU pragma: export
#else
{match[2]}#endif  // QUILL_FMT_EXTERNAL
{match[3]}'''


def rename(file_path, macro_replace, namespace_replace):
    # Read the source file
    with open(file_path, 'r', encoding='utf-8') as file:
        content = file.read()

    # Use regular expressions to find and replace macros and namespace
    macro_pattern = r'\bFMT_'
    namespace_pattern = r'namespace\s+fmt\b'
    fmt_namespace_detail_pattern = r'namespace\s+fmt_detail\b'
    fmt_detail_pattern = r'\bfmt_detail::'

    updated_content = re.sub(macro_pattern, macro_replace + '_', content)
    updated_content = re.sub(r'fmt::', f'{namespace_replace}::', updated_content)
    updated_content = re.sub(namespace_pattern, f'namespace {namespace_replace}', updated_content)
    updated_content = re.sub(fmt_namespace_detail_pattern, f'namespace {namespace_replace}_detail', updated_content)
    updated_content = re.sub(fmt_detail_pattern, f'{namespace_replace}_detail::', updated_content)

    updated_content = add_external_fmt(updated_content, os.path.basename(file_path), macro_replace)

    # Write the updated content back to the source file
    with open(file_path, 'w', encoding='utf-8', newline='\n') as file:
        file.write(updated_content)


def process_directory(directory, macro_replace, namespace_replace):
    for root, _, files in os.walk(directory):
        for file_name in files:
            if file_name.endswith('.cc') or file_name.endswith('.h'):
                file_path = os.path.join(root, file_name)
                rename(file_path, macro_replace, namespace_replace)
                print(f"Macros, 'fmt::', and 'namespace fmt' replaced successfully in '{file_path}'.")


if __name__ == '__main__':
    if len(sys.argv) != 4:
        print("Usage: python rename_libfmt.py <directory> <macro_replace> <namespace_replace>")
    else:
        directory = sys.argv[1]
        macro_replace = sys.argv[2]
        namespace_replace = sys.argv[3]
        process_directory(directory, macro_replace, namespace_replace)
