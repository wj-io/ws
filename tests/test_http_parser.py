#!/usr/bin/env python3
"""Run pure HTTP parser checks against freshly compiled WS, without sockets."""
from __future__ import annotations

import argparse
from pathlib import Path
import subprocess
import sys
import tempfile

from build_paths import default_binary, default_build_dir

ROOT = Path(__file__).resolve().parents[1]

CHECKS = r'''
local p = assert(loadfile(arg[1]))()
local options = {max_body_bytes=1048576}
local function head(fields, first)
 local lines = {first or "GET /path?x=1 HTTP/1.1"}
 for _, line in ipairs(fields) do lines[#lines+1] = line end
 return p.head(lines, options)
end
for _, host in ipairs({"localhost", "localhost:80", "127.0.0.1", "[::1]", "[2001:db8::1]:443", "[::ffff:192.0.2.1]", "[1:2:3:4:5:6:7:8]"}) do
 local r,e = head({"Host: "..host})
 assert(r and not e, host)
 assert(r.path=="/path" and r.query=="x=1" and r.keep_alive)
end
for _, host in ipairs({"", "x:y", "[:::]", "[1::2::3]", "[1:2:3]", "[1:2:3:4:5:6:7:8::]", "[::ffff:999.1.1.1]", "host:65536", "user@host", "x,y", "[::1]:x"}) do
 local r,e = head({"Host: "..host})
 assert(not r and e.status==400, host)
end
local r = assert(head({"Host: x", "Cookie: a=1", "Cookie: b=2", "X: a", "X: b", "Content-Length: 000005"}))
assert(r.length==5 and r.headers.cookie=="a=1; b=2" and r.headers.x=="a, b" and #r.header_values.x==2)
local _,e = head({"Host: x", "Content-Length: "..string.rep("9",500)})
assert(e.status==413)
_,e = head({"Host: x", "Content-Length: +2"}); assert(e.status==400)
_,e = head({"Host: x", "Transfer-Encoding: chunked", "Content-Length: 0"}); assert(e.status==400)
_,e = head({"Host: x", "Transfer-Encoding: chunked, gzip"}); assert(e.status==501)
_,e = head({"Host: x"}, "CONNECT host:80 HTTP/1.1"); assert(e.status==501)
_,e = head({"Host: x"}, "GET / HTTP/2.0"); assert(e.status==505)
_,e = head({"Host: x"}, "GET http://x/ HTTP/1.1"); assert(e.status==400)
assert(not assert(head({}, "GET / HTTP/1.0")).keep_alive)
assert(assert(head({"Connection: keep-alive"}, "GET / HTTP/1.0")).keep_alive)
for _,line in ipairs({'0', 'A;foo=bar', 'a;foo="a;\\\"b"', 'a ; x = "ok";y=z'}) do
 local n,problem=p.chunk_size(line,10)
 assert(n and not problem,line)
end
for _,line in ipairs({'', '+1', 'g', '1;', '1;x=', '1;x="unterminated', '1;x="x\\', '1;x="a\1"', '1;x="a"junk', '1\tbad'}) do
 local n,problem=p.chunk_size(line,10)
 assert(not n and problem.status==400,line)
end
for _,line in ipairs({'b',string.rep('f',1000)}) do
 local n,problem=p.chunk_size(line,10)
 assert(not n and problem.status==413)
end
assert(p.chunk_size('0000000000000a',10)==10)
assert(p.chunk_size('0',0)==0)
assert(not p.trailer_allowed('content-length') and not p.trailer_allowed('authorization'))
assert(p.trailer_allowed('x-checksum'))
assert(not p.field('Bad : value'))
assert(not p.field(' Folded: value'))
assert(not p.field('Name: a\0b'))
print('HTTP parser checks passed')
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, default=default_binary())
    parser.add_argument("--build", type=Path, default=default_build_dir())
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="ws-http-parser-") as temporary:
        directory = Path(temporary)
        # Compile the actual embedded library with the real, captured frontend.
        # The build helper checks both public contract and every allowed profile
        # without running a listener or loading a business entry point.
        sys.path.insert(0, str(ROOT / "tools"))
        from ws_lualib import discover, catalog_data
        from framework_extensions import discover as framework_discover, catalog_data as framework_data
        from build_ws_language_sdk import render
        from build_lualib import lua_data
        catalog = discover(ROOT)
        framework = framework_discover(ROOT)
        exported = next(item for item in catalog["exports"] if item["name"] == "ws.http")
        declarations = render(catalog, framework)
        request = {"root": str(ROOT), "name": "ws.http", "sdk": {
            name[:-3].replace("/", "."): text for name, text in declarations.items() if name.endswith(".wd")},
            "libraries": catalog_data(catalog), "framework": framework_data(framework),
            "profiles": exported["profiles"], "source_path": exported["source_path"], "source": exported["source_bytes"]}
        input_file = directory / "input.lua"
        input_file.write_text("return " + lua_data(request))
        subprocess.run([str((args.build / "tools/lua").resolve()), str(ROOT / "tools/compile_lualib.lua"),
                        str(ROOT), str(input_file), str(directory)], cwd=ROOT, check=True)
        compiled = (directory / "compiled.lua").read_text()
        # Private parser functions are intentionally not a public ws.* export.
        # Test their freshly generated Lua independently of runtime sockets.
        start = compiled.index("local function token(")
        end = compiled.index("local function integer_option(")
        parser_file = directory / "parser.lua"
        parser_file.write_text(compiled[start:end] + "\nreturn parser\n")
        checks = directory / "checks.lua"
        checks.write_text(CHECKS)
        subprocess.run([str((args.build / "tools/lua").resolve()), str(checks), str(parser_file)],
                       cwd=ROOT, check=True)


if __name__ == "__main__":
    main()
