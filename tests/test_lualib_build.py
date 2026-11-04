#!/usr/bin/env python3
"""Exercise manifest discovery and its incremental build input graph."""
from __future__ import annotations

import copy
import json
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from ws_lualib import catalog_data, discover
from build_lualib import dependencies, publish_transaction


class LibraryManifest(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix="ws-lualib-manifest-")
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name).resolve()
        self.package = self.root / "lualib/demo"
        self.package.mkdir(parents=True)
        (self.package / "api.wd").write_text("local record API\n value: function(): integer\nend\nreturn API\n")
        (self.package / "main.lua").write_text("return {value=function() return 42 end}\n")
        self.manifest = {"format_version": 1, "id": "demo", "exports": [
            {"name": "demo.codec", "kind": "lua", "source": "main.lua", "declaration": "api.wd"}]}

    def save(self, data=None):
        (self.package / "library.json").write_text(json.dumps(data or self.manifest))

    def test_only_explicit_manifests_are_discovered(self):
        self.assertEqual(discover(self.root)["exports"], [])
        self.save()
        result = discover(self.root)
        row = result["exports"][0]
        self.assertEqual(row["sdk_path"], "demo/codec.wd")
        self.assertEqual(row["profiles"], ["server", "test", "run", "gen"])
        self.assertEqual(row["profile_bits"], 15)
        self.assertEqual(row["declaration_text"], (self.package / "api.wd").read_text())
        self.assertEqual(catalog_data(result)["digest"], result["digest"])
        self.assertEqual(result["digest"], discover(self.root)["digest"])

    def test_headers_updates_and_deletion_change_identity(self):
        self.save()
        first = discover(self.root)["digest"]
        header = self.package / "header.h"
        header.write_text("#define VALUE 1\n")
        second = discover(self.root)["digest"]
        header.write_text("#define VALUE 2\n")
        third = discover(self.root)["digest"]
        self.assertEqual(len({first, second, third}), 3)
        header.unlink()
        self.assertEqual(discover(self.root)["digest"], first)
        (self.package / "library.json").unlink()
        self.assertEqual(discover(self.root)["exports"], [])

    def test_reserved_and_unsafe_names_fail(self):
        for name in ("ws.net", "ws.http", "WS.http", "WS.net", "math", "Math.extra", "package", "../escape", "bad/name", "bad..name", "__internal"):
            with self.subTest(name=name):
                data = copy.deepcopy(self.manifest)
                data["exports"][0]["name"] = name
                self.save(data)
                with self.assertRaises(ValueError):
                    discover(self.root)

    def test_case_colliding_names_and_duplicate_ids_fail(self):
        data = copy.deepcopy(self.manifest)
        data["exports"].append({**data["exports"][0], "name": "Demo.Codec"})
        self.save(data)
        with self.assertRaises(ValueError):
            discover(self.root)
        self.save()
        other = self.root / "lualib/other"
        other.mkdir()
        (other / "library.json").write_text(json.dumps({**self.manifest, "id": "DEMO"}))
        with self.assertRaisesRegex(ValueError, "id"):
            discover(self.root)

    def test_unknown_fields_and_invalid_profile_fail(self):
        mutations = [lambda d: d.update(typo=True), lambda d: d.update(format_version=True),
                     lambda d: d["exports"][0].update(profiles=[]),
                     lambda d: d["exports"][0].update(profiles=["server", "server"]),
                     lambda d: d["exports"][0].update(profiles=["production"]),
                     lambda d: d["exports"][0].update(unknown="ignored?"),
                     lambda d: d["exports"][0].update(kind="binary")]
        for mutation in mutations:
            with self.subTest(mutation=mutation):
                data = copy.deepcopy(self.manifest)
                mutation(data)
                self.save(data)
                with self.assertRaises(ValueError):
                    discover(self.root)

    def test_paths_cannot_escape_or_use_symlinks(self):
        outside = self.root / "outside.wd"
        outside.write_text("return {}")
        (self.package / "link.wd").symlink_to(outside)
        for path in ("../../outside.wd", str(outside), "link.wd", "a/../api.wd", "./api.wd", "missing.wd"):
            with self.subTest(path=path):
                data = copy.deepcopy(self.manifest)
                data["exports"][0]["declaration"] = path
                self.save(data)
                with self.assertRaises(ValueError):
                    discover(self.root)

    def test_test_generator_metadata_and_old_declaration_sources_fail(self):
        for name in ("x.test.lua", "x_test.lua", "x.gen.lua", "package.lua", "x.test.ws", "x_test.ws", "x.gen.ws", "x.d.ws"):
            with self.subTest(name=name):
                (self.package / name).write_text("return {}")
                data = copy.deepcopy(self.manifest)
                data["exports"][0].update(source=name, kind="ws" if name.endswith(".ws") else "lua")
                self.save(data)
                with self.assertRaises(ValueError):
                    discover(self.root)

    def test_c_requires_explicit_input_and_real_entry_symbol(self):
        (self.package / "binding.c").write_text("int luaopen_demo(void *p) { return p != 0; }\n")
        data = copy.deepcopy(self.manifest)
        data["exports"][0].pop("source")
        data["exports"][0].update(kind="c", entry="luaopen_demo")
        self.save(data)
        with self.assertRaisesRegex(ValueError, "sources|archives"):
            discover(self.root)
        data["build"] = {"sources": ["binding.c"]}
        self.save(data)
        self.assertEqual(discover(self.root)["exports"][0]["entry"], "luaopen_demo")
        for entry in ("bad symbol", "not_a_luaopen"):
            data["exports"][0]["entry"] = entry
            self.save(data)
            with self.assertRaises(ValueError):
                discover(self.root)

    def test_package_root_is_a_valid_include_directory_only(self):
        self.manifest["build"] = {"include_dirs": ["."]}
        self.save()
        self.assertEqual(discover(self.root)["libraries"][0]["include_dirs"], [self.package.resolve()])
        self.manifest["exports"][0]["source"] = "."
        self.save()
        with self.assertRaises(ValueError):
            discover(self.root)

    def test_thin_archives_are_not_self_contained_inputs(self):
        (self.package / "thin.a").write_bytes(b"!<thin>\n")
        self.manifest["build"] = {"archives": ["thin.a"]}
        self.save()
        with self.assertRaisesRegex(ValueError, "thin archives"):
            discover(self.root)

    def test_dependency_paths_use_make_escaping_instead_of_shell_quotes(self):
        depfile = self.root / "test.d"
        depfile.write_text("/build/quote'\\ path:here/output.o: /source/quote'\\ path.c \\\n /external/header\\ space/price$$.h\n")
        self.assertEqual(dependencies(depfile), [Path("/source/quote' path.c"), Path("/external/header space/price$.h")])

    def test_publication_failure_restores_changed_and_deleted_files(self):
        paths = [self.root / name for name in ("a", "b", "obsolete", ".ready")]
        for path in paths:
            path.write_bytes(b"old")
        created = self.root / "new"
        replace = os.replace
        def fail_once(source, target):
            if Path(target) == paths[3] and Path(source).read_bytes() == b"new":
                raise OSError("injected replace failure")
            return replace(source, target)
        with patch("build_lualib.os.replace", side_effect=fail_once):
            with self.assertRaisesRegex(OSError, "injected"):
                publish_transaction({paths[0]: b"new", paths[1]: b"new", paths[2]: None,
                                     created: b"created", paths[3]: b"new"})
        self.assertTrue(all(path.read_bytes() == b"old" for path in paths))
        self.assertFalse(created.exists())
        self.assertFalse(list(self.root.glob(".ws-lualib-transaction-*")))

    def test_config_is_explicit_opt_in(self):
        self.manifest["exports"][0]["profiles"] = ["config"]
        self.save()
        self.assertEqual(discover(self.root)["exports"][0]["profile_bits"], 16)


if __name__ == "__main__":
    unittest.main()
