#!/usr/bin/env python3
"""Package and verify the installed Windows x64 Release SDK."""

import argparse
import hashlib
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile
from zipfile import ZIP_DEFLATED, ZipFile

ROOT = Path(__file__).resolve().parents[1]


def run(*args):
    subprocess.run([str(arg) for arg in args], cwd=ROOT, check=True)


def read_cache(build):
    values = {}
    for line in (build / 'CMakeCache.txt').read_text(encoding='utf-8').splitlines():
        if line and not line.startswith(('#', '//')) and '=' in line:
            key, value = line.split('=', 1)
            values[key.split(':', 1)[0]] = value
    return values


def check_x64(path):
    data = path.read_bytes()
    if data[:2] != b'MZ':
        raise RuntimeError(f'Not a Windows executable: {path}')
    offset = struct.unpack_from('<I', data, 0x3c)[0]
    signature, machine = struct.unpack_from('<4sH', data, offset)
    if signature != b'PE\0\0' or machine != 0x8664:
        raise RuntimeError(f'Not a Windows x64 executable: {path}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('tag', nargs='?', help='version tag, e.g. v0.1 (default: project version + -dev)')
    parser.add_argument('--build-dir', type=Path, default=ROOT / 'out/release-win')
    args = parser.parse_args()
    build = args.build_dir.resolve()
    cache = read_cache(build)
    expected = {'CMAKE_BUILD_TYPE': 'Release', 'CMAKE_GENERATOR': 'Ninja',
                'CMAKE_PROJECT_NAME': 'nxbxml'}
    expected.update({f'NXBXML_BUILD_{option}': 'ON'
                     for option in ('APP', 'STATIC', 'SHARED', 'TESTS')})
    for key, value in expected.items():
        if cache.get(key) != value:
            parser.error(f'{key} must be {value}; configure with --preset release-win')
    if Path(cache['CMAKE_HOME_DIRECTORY']).resolve() != ROOT:
        parser.error('build directory belongs to a different source checkout')
    tag = args.tag or f"v{cache['CMAKE_PROJECT_VERSION']}-dev"
    match = re.fullmatch(r'v([0-9]+(?:\.[0-9]+){1,2})(?:-[0-9A-Za-z][0-9A-Za-z.-]*)?', tag)
    if not match:
        parser.error('expected a version tag such as v0.1 or v1.2.3')
    version_parts = tuple(map(int, match[1].split('.')))
    version_parts += (0,) * (3 - len(version_parts))
    if version_parts != tuple(map(int, cache['CMAKE_PROJECT_VERSION'].split('.'))):
        parser.error('tag version must match the CMake project version')
    name = f'nxbxml-win-x64-{tag[1:]}'
    output = build / 'release-assets'

    # Fresh staging avoids shipping stale build output or local resource samples.
    with tempfile.TemporaryDirectory(prefix='package check ', dir=build) as temporary:
        staging = Path(temporary)
        package = staging / name
        run('cmake', '--install', build, '--config', 'Release', '--prefix', package)
        required = (
            'bin/nxbxml.exe', 'bin/nxbxml.dll', 'lib/nxbxml_static.lib', 'lib/nxbxml.lib',
            'include/nxbxml/nxbxml.h', 'include/nxbxml/nxbxml.hpp', 'include/nxbxml/export.h',
            'lib/cmake/nxbxml/nxbxmlConfig.cmake', 'lib/cmake/nxbxml/nxbxmlConfigVersion.cmake',
            'lib/cmake/nxbxml/nxbxmlTargets.cmake', 'lib/cmake/nxbxml/nxbxmlTargets-release.cmake',
            'README.md', 'BUILDING.md', 'USAGE.md', 'LICENSE', 'docs/library.md',
            'docs/format.md', 'docs/validation.md', 'docs/releases.md',
            'lib/README.md', 'lib/SHA256SUMS', 'share/nxbxml/TinyXML2-LICENSE.txt',
        )
        for relative in required:
            path = package / relative
            if not path.is_file() or not path.stat().st_size:
                raise RuntimeError(f'Missing or empty release file: {relative}')
        for binary in ('bin/nxbxml.exe', 'bin/nxbxml.dll'):
            check_x64(package / binary)
        archive_path = staging / f'{name}.zip'
        with ZipFile(archive_path, 'w', compression=ZIP_DEFLATED) as archive:
            for path in sorted(package.rglob('*')):
                if path.is_file():
                    archive.write(path, path.relative_to(staging).as_posix())

        # Test the actual ZIP after extraction to a different prefix, including
        # imported target paths and allocation/exception ownership across the DLL.
        extracted = staging / 'relocated SDK'
        with ZipFile(archive_path) as archive:
            archive.extractall(extracted)
        prefix = extracted / name
        run(sys.executable, ROOT / 'tests/cli_test.py', prefix / 'bin/nxbxml.exe')
        consumer = staging / 'consumer'
        run('cmake', '-S', ROOT / 'tests/consumer', '-B', consumer, '-G', 'Ninja',
            '-DCMAKE_BUILD_TYPE=Release', f'-DCMAKE_PREFIX_PATH={prefix}',
            f"-DCMAKE_CXX_COMPILER={cache['CMAKE_CXX_COMPILER']}")
        run('cmake', '--build', consumer, '--parallel', '4')
        run('ctest', '--test-dir', consumer, '--output-on-failure', '--no-tests=error')
        output.mkdir(exist_ok=True)
        destination = output / archive_path.name
        shutil.copy2(archive_path, destination)
        digest = hashlib.sha256(destination.read_bytes()).hexdigest()
        (output / 'SHA256SUMS.txt').write_text(
            f'{digest}  {destination.name}\n', encoding='utf-8', newline='\n')
        print(f'Verified release: {destination}', flush=True)


if __name__ == '__main__':
    main()
