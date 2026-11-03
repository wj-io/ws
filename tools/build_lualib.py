#!/usr/bin/env python3
"""Build explicitly registered static Lua/WS extensions into the one WS binary."""
from build_paths import default_build_dir
import argparse
import hashlib
import json
import os
from pathlib import Path
import shlex
import subprocess
import tempfile

from ws_lualib import ROOT, discover, catalog_data
from framework_extensions import discover as discover_framework, catalog_data as framework_data
import build_ws_language_sdk as sdk_generator


def atomic(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    if path.is_symlink():
        raise ValueError('refusing generated symlink: ' + str(path))
    if path.exists() and path.read_bytes() == data:
        return
    with tempfile.NamedTemporaryFile(dir=path.parent, prefix='.ws-lualib-', delete=False) as file:
        file.write(data)
        temporary = Path(file.name)
    try:
        os.replace(temporary, path)
    finally:
        temporary.unlink(missing_ok=True)


def publish_transaction(updates):
    """Stage every changed file, then publish with .ready as the last marker.

    Exceptions roll back files already replaced. This is not a multi-file
    crash-atomic filesystem transaction: an interrupted make must be retried.
    """
    staged, backups, changed, committed = {}, {}, {}, []
    try:
        for path, data in updates.items():
            path = Path(path)
            if path.is_symlink() or (path.exists() and not path.is_file()):
                raise ValueError('refusing nonregular generated target: ' + str(path))
            previous = path.read_bytes() if path.exists() else None
            if previous == data:
                continue
            path.parent.mkdir(parents=True, exist_ok=True)
            for parent in path.parents:
                if parent.is_symlink():
                    raise ValueError('refusing generated symlink directory: ' + str(parent))
            changed[path] = data
            for content, target, mode in ((data, staged, 0o644), (previous, backups, path.stat().st_mode & 0o777 if previous is not None else 0o644)):
                if content is None:
                    continue
                with tempfile.NamedTemporaryFile(dir=path.parent, prefix='.ws-lualib-transaction-', delete=False) as file:
                    target[path] = Path(file.name)
                    os.fchmod(file.fileno(), mode)
                    file.write(content)
        ordered = sorted(changed, key=lambda path: (4 if path.name == '.ready' else 3 if changed[path] is None else 2 if path.name == 'index.json' else 1, str(path)))
        for path in ordered:
            if changed[path] is None:
                path.unlink()
            else:
                os.replace(staged[path], path)
            committed.append(path)
    except BaseException:
        for path in reversed(committed):
            if path in backups:
                os.replace(backups[path], path)
            else:
                path.unlink(missing_ok=True)
        raise
    finally:
        for path in [*staged.values(), *backups.values()]:
            path.unlink(missing_ok=True)


def lua_data(value):
    if value is None:
        return 'nil'
    if isinstance(value, bool):
        return 'true' if value else 'false'
    if isinstance(value, (int, float)):
        return str(value)
    if isinstance(value, (str, bytes)):
        data = value.encode('utf-8') if isinstance(value, str) else value
        return '"' + ''.join(chr(b) if 32 <= b < 127 and b not in (34, 92) else '\\%03d' % b for b in data) + '"'
    if isinstance(value, list):
        return '{' + ','.join(lua_data(x) for x in value) + '}'
    return '{' + ','.join('[' + lua_data(k) + ']=' + lua_data(v) for k, v in sorted(value.items())) + '}'


def fingerprint(paths):
    return {str(path): hashlib.sha256(path.read_bytes()).hexdigest() if path.is_file() else None for path in sorted(set(paths))}


def c_string(text):
    # Use octal rather than C hex escapes, whose length is not bounded.
    return '"' + ''.join(chr(b) if 32 <= b < 127 and b not in (34, 92) else '\\%03o' % b for b in text.encode()) + '"'


def c_bytes(name, data):
    return 'static const unsigned char ' + name + '[] = {\n' + '\n'.join(
        '  ' + ','.join(str(b) for b in data[i:i+32]) + ',' for i in range(0, len(data), 32)) + ('\n  0,' if not data else '') + '\n};\n'


def dependencies(path):
    """Read a single compiler -MMD rule, using Make escapes, not shell quotes.

    Single/double quotes are ordinary filename bytes in depfiles. Splitting at
    the first ':' is also incorrect for a valid POSIX build path containing it.
    """
    if not path.is_file():
        return []
    text = path.read_text().replace("\\\n", "")
    separator = next((i for i, char in enumerate(text[:-1])
                      if char == ":" and text[i+1].isspace()), None)
    if separator is None:
        raise ValueError('invalid compiler dependency file: ' + str(path))
    names, current, i = [], [], separator + 1
    while i < len(text):
        char = text[i]
        if char == "\\" and i+1 < len(text) and text[i+1] in " \t#:\\":
            i += 1
            current.append(text[i])
        elif char == "$" and i+1 < len(text) and text[i+1] == "$":
            current.append("$")
            i += 1
        elif char.isspace():
            if current:
                names.append(Path(''.join(current)))
                current = []
        else:
            current.append(char)
        i += 1
    if current:
        names.append(Path(''.join(current)))
    return names


def run(command):
    subprocess.run([str(x) for x in command], check=True)


def build(args):
    project = Path(args.root).resolve()
    directory = Path(args.build).resolve()
    state = directory / 'lualib'
    state.mkdir(parents=True, exist_ok=True)
    catalog = discover(project)
    framework = discover_framework(project)
    # Render the current declarations in memory. Failed implementation checks
    # must not publish a new SDK next to the previous runtime registry.
    sdk_output = sdk_generator.render(catalog, framework)
    sdk = {name[:-3].replace('/', '.'): text for name, text in sdk_output.items() if name.endswith('.wd')}
    trusted = catalog_data(catalog)
    lua = directory / 'tools/lua'
    if not lua.is_file():
        raise ValueError('missing build Lua interpreter: ' + str(lua))
    cc = shlex.split(os.environ.get('CC', 'cc'))
    cppflags = shlex.split(os.environ.get('CPPFLAGS', ''))
    cflags = shlex.split(os.environ.get('CFLAGS', '-O2 -g'))
    ldflags = shlex.split(os.environ.get('LDFLAGS', ''))
    environment = {'CC': cc, 'CPPFLAGS': cppflags, 'CFLAGS': cflags, 'LDFLAGS': ldflags, 'AR': os.environ.get('AR', 'ar')}
    compiler_inputs = [ROOT / 'VERSION', ROOT / 'tools/ws_version.py', ROOT / 'src/compiler/frontend.lua', ROOT / 'src/compiler/generator.lua', ROOT / 'src/compiler/directives.lua',
                       ROOT / 'src/compiler/core_bootstrap.lua', ROOT / 'tools/compile_lualib.lua', ROOT / 'tools/build_lualib.py',
                       ROOT / 'tools/ws_lualib.py', ROOT / 'tools/framework_extensions.py',
                       *framework['source_inputs'], ROOT / 'tools/build_ws_language_sdk.py', lua]
    compiler_inputs += [p for p in (ROOT / 'src/compiler/core').rglob('*') if p.is_file()]
    identity = {'catalog': trusted, 'framework': framework_data(framework), 'inputs': {str(path): hashlib.sha256(data).hexdigest() for path, data in catalog['captured'].items()}, 'compiler': fingerprint(compiler_inputs),
                'sdk': {name: hashlib.sha256(text.encode()).hexdigest() for name, text in sorted(sdk.items())}, 'environment': environment}
    identity_hash = hashlib.sha256(json.dumps(identity, sort_keys=True).encode()).hexdigest()
    generated, object_paths, link_flags, c_symbols = [], [], [], set()
    compiled = {}
    dependency_snapshots = []
    for library in catalog['libraries']:
        object_dir = state / 'objects' / library['id']
        object_dir.mkdir(parents=True, exist_ok=True)
        for source in library['sources']:
            source_key = hashlib.sha256(source.relative_to(project).as_posix().encode()).hexdigest()[:16]
            depfile, stamp = object_dir / (source_key + '.d'), object_dir / (source_key + '.json')
            command = cc + cppflags + cflags + library['cflags'] + ['-std=c11', '-D_POSIX_C_SOURCE=200809L', '-D_DARWIN_C_SOURCE',
                      '-I' + str(directory / 'lua/src'), '-I' + str(ROOT / 'src')]
            command += ['-I' + str(include) for include in library['include_dirs']]
            command += ['-c', str(source)]
            source_identity = {'command': command, 'package': catalog['digest'], 'dependencies': fingerprint([source, *dependencies(depfile)])}
            previous = json.loads(stamp.read_text()) if stamp.is_file() else {}
            object_file = Path(previous['object']) if 'object' in previous else None
            if previous.get('identity') != source_identity or object_file is None or not object_file.is_file():
                with tempfile.NamedTemporaryFile(dir=object_dir, prefix='.compile-', suffix='.o', delete=False) as temporary:
                    temporary_object = Path(temporary.name)
                with tempfile.NamedTemporaryFile(dir=object_dir, prefix='.compile-', suffix='.d', delete=False) as temporary:
                    temporary_deps = Path(temporary.name)
                try:
                    before = source_identity['dependencies']
                    run(command + ['-MMD', '-MF', str(temporary_deps), '-o', str(temporary_object)])
                    after = fingerprint([source, *dependencies(temporary_deps)])
                    if fingerprint(Path(name) for name in before) != before:
                        raise ValueError('library C inputs changed during compilation; retry with stable inputs')
                    source_identity['dependencies'] = after
                    key = hashlib.sha256(json.dumps(source_identity, sort_keys=True).encode()).hexdigest()
                    object_file = object_dir / (key + '.o')
                    atomic(object_file, temporary_object.read_bytes())
                    atomic(depfile, temporary_deps.read_bytes())
                    atomic(stamp, (json.dumps({'identity': source_identity, 'object': str(object_file)}, sort_keys=True) + '\n').encode())
                finally:
                    temporary_object.unlink(missing_ok=True)
                    temporary_deps.unlink(missing_ok=True)
            dependency_snapshots.append(source_identity['dependencies'])
            object_paths.append(object_file)
        for archive in library['archives']:
            content = catalog['captured'][archive]
            # Link immutable captured bytes, rather than a mutable input archive
            # which could change after the successful helper invocation.
            archive_file = state / 'archives' / (hashlib.sha256(content).hexdigest() + '.a')
            atomic(archive_file, content)
            object_paths.append(archive_file)
        link_flags += library['ldflags'] + ['-l' + name for name in library['system_libraries']]
    for number, export in enumerate(catalog['exports']):
        prefix = 'ws_lualib_' + str(number)
        source_descriptor = 'NULL'
        if export['kind'] == 'c':
            c_symbols.add(export['entry'])
        # Declarations are checked for every export, including C/Lua ones. The
        # implementation assignment below is additionally checked for WS.
        request = {'root': str(project), 'name': export['name'], 'sdk': sdk, 'libraries': trusted,
                   'framework': framework_data(framework),
                   'profiles': export['profiles'], 'source_path': export['source_path'],
                   'source': export['source_bytes'] if export['kind'] == 'ws' else None,
                   'lua_source': export['source_bytes'] if export['kind'] == 'lua' else None}
        key = hashlib.sha256((identity_hash + '\0' + export['name']).encode()).hexdigest()
        output = state / 'compiled' / key
        compiled_file = output / 'compiled.lua'
        complete = output / '.complete'
        if not complete.is_file() or (export['kind'] == 'ws' and (not compiled_file.is_file() or not (output / 'mapping.json').is_file())):
            output.mkdir(parents=True, exist_ok=True)
            with tempfile.NamedTemporaryFile(dir=state, suffix='.lua', delete=False) as input_file:
                input_file.write(('return ' + lua_data(request) + '\n').encode())
                input_path = Path(input_file.name)
            try:
                run([lua, ROOT / 'tools/compile_lualib.lua', ROOT, input_path, output])
            finally:
                input_path.unlink(missing_ok=True)
            atomic(complete, (key + '\n').encode())
        if export['kind'] != 'c':
            source = export['source_bytes']
            code = compiled_file.read_bytes() if export['kind'] == 'ws' else source
            generated.append(c_bytes(prefix + '_bytes', code))
            original_pointer, original_size, lines_pointer, lines_count = 'NULL', 0, 'NULL', 0
            executable = str(Path(export['source_path']).with_suffix('.lua'))
            if export['kind'] == 'ws':
                lines = json.loads((output / 'mapping.json').read_text())['generated_to_source']
                if len(lines) != code.count(b'\n') + 1 or any(type(n) is not int or n < 0 or n > source.count(b'\n') + 1 for n in lines):
                    raise ValueError('invalid compiler source map for ' + export['name'])
                generated.append(c_bytes(prefix + '_original', source))
                generated.append('static const uint32_t ' + prefix + '_lines[] = {' + ','.join(str(n) for n in lines) + '};\n')
                original_pointer, original_size, lines_pointer, lines_count = prefix + '_original', len(source), prefix + '_lines', len(lines)
            source_descriptor = '&' + prefix + '_source'
            generated.append('static const WsLoaderLibrarySource ' + prefix + '_source = {' + ','.join([
                c_string('@' + executable), c_string(export['source_path']), c_string(executable), prefix + '_bytes', str(len(code)),
                original_pointer, str(original_size), lines_pointer, str(lines_count)]) + '};\n')
        compiled[export['name']] = source_descriptor
    header = ['/* Generated by tools/build_lualib.py. Do not edit. */\n#ifndef WS_LUALIB_REGISTRY_H\n#define WS_LUALIB_REGISTRY_H\n#include "lualib/library.h"\n']
    header += ['extern int ' + symbol + '(lua_State *L);\n' for symbol in sorted(c_symbols)]
    header += generated
    header.append('static const WsLuaLibrary ws_lualib_registry[] = {\n')
    for export in catalog['exports']:
        header.append('  {' + ','.join([c_string(export['name']), str(export['profile_bits']), export['entry'] or 'NULL', compiled[export['name']]]) + '},\n')
    if not catalog['exports']:
        header.append('  {NULL,0,NULL,NULL},\n')
    header.append('};\nstatic const size_t ws_lualib_registry_count = ' + str(len(catalog['exports'])) + ';\n#endif\n')
    header_bytes = ''.join(header).encode()
    response = ('\n'.join(shlex.quote(str(path)) for path in object_paths) + '\n' + '\n'.join(shlex.quote(flag) for flag in link_flags) + '\n').encode()
    # Standard build tools read C/header files directly. Detect observable
    # edits during this invocation; this is not a source-filesystem sandbox or
    # an atomic snapshot of the compiler's system-header search paths.
    if discover(project)['digest'] != catalog['digest']:
        raise ValueError('library inputs changed during build; retry with stable inputs')
    if discover_framework(project)['digest'] != framework['digest']:
        raise ValueError('framework metadata changed during build; retry with stable inputs')
    for snapshot in dependency_snapshots:
        if fingerprint(Path(name) for name in snapshot) != snapshot:
            raise ValueError('library C dependencies changed during build; retry with stable inputs')
    identity['artifacts'] = fingerprint(object_paths)
    identity['header_sha256'] = hashlib.sha256(header_bytes).hexdigest()
    identity['response_sha256'] = hashlib.sha256(response).hexdigest()
    updates = sdk_generator.publish(sdk_output, plan=True) if project == ROOT else {}
    updates.update({directory / 'include/ws_lualib_registry.h': header_bytes,
                    state / 'link.rsp': response,
                    state / 'catalog.json': (json.dumps(trusted, indent=2, sort_keys=True) + '\n').encode(),
                    state / '.ready': (json.dumps(identity, sort_keys=True, indent=2) + '\n').encode()})
    publish_transaction(updates)
    print('WS lualib: %d exports, %d linked objects/archives' % (len(catalog['exports']), len(object_paths)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', default=default_build_dir())
    parser.add_argument('--root', default=str(ROOT), help='project root containing lualib/; defaults to repository')
    args = parser.parse_args()
    try:
        build(args)
    except (ValueError, OSError, subprocess.CalledProcessError) as error:
        parser.exit(1, 'WS lualib build: ' + str(error) + '\n')


if __name__ == '__main__':
    main()
