#!/usr/bin/env python3
"""Full clean scope and deletion boundaries, only inside isolated fixtures."""
from __future__ import annotations
import errno
import importlib.util
import os
from pathlib import Path
import platform
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]


def load_cleaner():
    spec = importlib.util.spec_from_file_location("_ws_clean_tests", ROOT / "tools/clean.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class CleanBoundaries(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.cleaner = load_cleaner()

    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix="ws-clean-test-")
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name).resolve()

    def file(self, name, data=b"generated"):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
        return path

    def cache(self, parent, kind=".ws-run", marker=True):
        project = self.root / parent
        cache = project / kind
        cache.mkdir(parents=True)
        (cache / "payload.lua").write_text("return 42\n")
        if marker:
            (cache / ".ws-build-root").write_text("WS-BUILD-ROOT 1\n" + str(project.resolve()) + "\n")
        return cache

    def test_full_clean_removes_all_platforms_legacy_and_standalone_builds(self):
        for path in ("build/bin/ws", "build/lib/libwsio.dylib", "build/old-sanitize/obj/a.o",
                     "build/macos-arm64/bin/ws", "build/linux-x86_64/bin/ws", "build/linux-arm64/sanitize/bin/ws",
                     "build/examples/demo/current/main.lua", "build/extensions/editor.vsix", "build/report/summary.json",
                     "clib/wsio/build/macos-arm64/lib/libwsio.dylib", "clib/wsio/build-agent/obj/x.o",
                     "clib/wsio/build-agent-sanitize/obj/x.o", "clib/codec/build/lib/libcodec.a"):
            self.file(path)
        kept = [self.file(path, b"source") for path in ("src/main.c", "tools/build.py", "modules/app/main.ws",
                    "lualib/example/native.c", "clib/wsio/src/net.c", "clib/wsio/build-helper.c",
                    "clib/wsio/builder/notes.md", "clib/wsio/build_notes/notes.md", "docs/report.json")]
        removed = self.cleaner.clean_all(self.root)
        self.assertIsInstance(removed, list)
        self.assertTrue(all(isinstance(path, Path) for path in removed))
        self.assertFalse((self.root / "build").exists())
        for path in ("clib/wsio/build", "clib/wsio/build-agent", "clib/wsio/build-agent-sanitize", "clib/codec/build"):
            self.assertFalse((self.root / path).exists())
        self.assertTrue(all(path.read_bytes() == b"source" for path in kept))
        self.assertEqual(self.cleaner.clean_all(self.root), [])

    def test_only_exact_owned_ws_cache_markers_are_removed(self):
        owned = [self.cache("examples/项目 ' " + str(i), kind) for i, kind in enumerate(
                    (".ws-build", ".ws-test", ".ws-gen", ".ws-run"))]
        source = self.file("examples/authored/main.gen.ws", b"generated tool output is authored source")
        unknown = self.cache("examples/no-marker", marker=False)
        wrong = self.cache("examples/wrong-marker")
        (wrong / ".ws-build-root").write_text("WS-BUILD-ROOT 1\n" + str(self.root / "other") + "\n")
        malformed = self.cache("examples/script-marker")
        (malformed / ".ws-build-root").write_text('return os.execute("never")\n')
        linked = self.cache("examples/link-marker", marker=False)
        marker = self.file("marker.txt", ("WS-BUILD-ROOT 1\n" + str(linked.parent) + "\n").encode())
        (linked / ".ws-build-root").symlink_to(marker)
        self.cleaner.clean_all(self.root)
        self.assertTrue(all(not path.exists() for path in owned))
        self.assertTrue(all(path.is_dir() for path in (unknown, wrong, malformed, linked)))
        self.assertTrue(marker.is_file())
        self.assertEqual(source.read_bytes(), b"generated tool output is authored source")

    def test_scan_prunes_private_vendor_dependency_and_unknown_hidden_trees(self):
        kept = [self.cache(prefix + "/project") for prefix in (".git", "vendor", ".codex", ".agents", ".aws",
                                                                "node_modules", "venv", ".scratch")]
        self.cleaner.clean_all(self.root)
        self.assertTrue(all(path.is_dir() for path in kept))

    def test_restart_cache_requires_the_original_project_marker(self):
        project = self.root / "applications/chat"
        cache = project / ".ws-restart/room"
        cache.mkdir(parents=True)
        (cache / ".ws-build-root").write_text("WS-BUILD-ROOT 1\n" + str(project) + "\n")
        (cache / "generated.lua").write_text("return 42")
        wrong = project / ".ws-restart/unowned"
        wrong.mkdir()
        (wrong / ".ws-build-root").write_text("WS-BUILD-ROOT 1\n" + str(wrong.parent) + "\n")
        kept = wrong / "notes.ws"
        kept.write_text("authored source")
        outside = self.cache("outside")
        (project / ".ws-restart/alias").symlink_to(outside, target_is_directory=True)
        self.cleaner.clean_all(self.root)
        self.assertFalse(cache.exists())
        self.assertEqual(kept.read_text(), "authored source")
        self.assertTrue((project / ".ws-restart/alias").is_symlink())
        self.assertTrue((project / ".ws-restart").is_dir())

    def test_empty_restart_container_is_pruned_after_owned_cache_removal(self):
        project = self.root / "application"
        cache = project / ".ws-restart/app"
        cache.mkdir(parents=True)
        (cache / ".ws-build-root").write_text("WS-BUILD-ROOT 1\n" + str(project) + "\n")
        self.cleaner.clean_all(self.root)
        self.assertFalse(cache.parent.exists())

    def test_build_leaf_symlinks_are_unlinked_without_touching_targets(self):
        outside = self.root / "external-source"
        outside.mkdir(); sentinel = outside / "main.ws"; sentinel.write_text("source")
        (self.root / "build").symlink_to(outside, target_is_directory=True)
        package = self.root / "clib/wsio"; package.mkdir(parents=True)
        (package / "build-agent").symlink_to(outside, target_is_directory=True)
        self.cleaner.clean_all(self.root)
        self.assertFalse(os.path.lexists(self.root / "build"))
        self.assertFalse(os.path.lexists(package / "build-agent"))
        self.assertEqual(sentinel.read_text(), "source")

    def test_internal_links_and_source_directory_aliases_are_never_followed(self):
        outside = self.root / "unscanned-source"; outside.mkdir()
        sentinel = outside / "main.ws"; sentinel.write_text("source")
        (self.root / "build").mkdir()
        (self.root / "build/alias").symlink_to(outside, target_is_directory=True)
        # A source directory alias containing a valid marker must not grant
        # recursive cleanup access to a linked directory.
        escaped = self.cache(".outside-hidden")
        (self.root / "source-alias").symlink_to(escaped.parent, target_is_directory=True)
        self.cleaner.clean_all(self.root)
        self.assertEqual(sentinel.read_text(), "source")
        self.assertTrue(escaped.is_dir())
        self.assertTrue((self.root / "source-alias").is_symlink())

    def test_clib_library_directory_symlink_is_not_a_cleanup_root(self):
        outside = self.root / ".third-party-source"
        sentinel = outside / "build/main.c";sentinel.parent.mkdir(parents=True);sentinel.write_text("source")
        (self.root / "clib").mkdir()
        (self.root / "clib/linked").symlink_to(outside, target_is_directory=True)
        self.cleaner.clean_all(self.root)
        self.assertEqual(sentinel.read_text(), "source")
        self.assertTrue((self.root / "clib/linked").is_symlink())

    def test_invalid_build_root_fails_before_deleting_other_planned_outputs(self):
        build = self.file("build", b"ordinary source file")
        cache = self.cache("examples/otherwise-cleanable")
        with self.assertRaises((ValueError, OSError)):
            self.cleaner.clean_all(self.root)
        self.assertEqual(build.read_bytes(), b"ordinary source file")
        self.assertTrue(cache.exists())

    def test_pycache_only_removes_pyc_and_prunes_empty_directories(self):
        self.file("tools/__pycache__/one.cpython-314.pyc")
        authored = self.file("examples/__pycache__/notes.txt", b"keep")
        self.file("examples/__pycache__/two.pyc")
        nested = self.file("examples/__pycache__/nested/three.pyc", b"not a direct cache file")
        self.cleaner.clean_all(self.root)
        self.assertFalse((self.root / "tools/__pycache__").exists())
        self.assertEqual(authored.read_bytes(), b"keep")
        self.assertFalse((self.root / "examples/__pycache__/two.pyc").exists())
        self.assertEqual(nested.read_bytes(), b"not a direct cache file")

    def test_clean_build_is_precise_and_idempotent(self):
        target = self.file("build/custom path's/nested/a.o").parents[1]
        other = self.file("build/linux-arm64/keep.o", b"other platform")
        cache = self.cache("examples/untouched")
        self.cleaner.clean_build("build/custom path's", self.root)
        self.assertFalse(target.exists())
        self.assertEqual(other.read_bytes(), b"other platform")
        self.assertTrue(cache.is_dir())
        self.assertEqual(self.cleaner.clean_build("build/custom path's", self.root), [])

    def test_clean_build_rejects_escape_source_roots_and_link_ancestors(self):
        source = self.file("src/main.c", b"source")
        build = self.root / "build"; build.mkdir()
        (build / "alias").symlink_to(source.parent, target_is_directory=True)
        for path in (".", "src", "build/../src", "../outside", str(self.root / "src"), "build/alias/main.c"):
            with self.subTest(path=path), self.assertRaises((ValueError, OSError)):
                self.cleaner.clean_build(path, self.root)
            self.assertEqual(source.read_bytes(), b"source")
        leaf = build / "leaf"; leaf.symlink_to(source.parent, target_is_directory=True)
        self.cleaner.clean_build("build/leaf", self.root)
        self.assertFalse(os.path.lexists(leaf)); self.assertTrue(source.exists())

    def test_real_io_failure_is_propagated_instead_of_reported_as_success(self):
        self.file("build/custom/a.o")
        with patch("os.rmdir", side_effect=PermissionError(errno.EACCES, "injected denial")):
            with self.assertRaises(OSError):
                self.cleaner.clean_build("build/custom", self.root)
        self.assertTrue((self.root / "build/custom").is_dir())


class MakeCleanIntegration(unittest.TestCase):
    """Exercise the real Make recipes against disposable output trees."""

    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix="ws-make-clean-test-")
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name).resolve()
        (self.root / "tools").mkdir()
        shutil.copyfile(ROOT / "Makefile", self.root / "Makefile")
        shutil.copyfile(ROOT / "tools/clean.py", self.root / "tools/clean.py")
        system = {"Darwin": "macos", "Linux": "linux"}.get(platform.system())
        if system is None:
            self.skipTest("Make supports native macOS and Linux hosts")
        machine = platform.machine().lower()
        machine = {"aarch64": "arm64", "amd64": "x86_64"}.get(machine, machine)
        self.current = "build/" + system + "-" + machine

    def file(self, name, data=b"generated"):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
        return path

    def make(self, *arguments, extra_env=None):
        environment = os.environ.copy()
        for name in ("MAKEFLAGS", "MAKEOVERRIDES", "MFLAGS", "MAKELEVEL",
                     "MAKEFILES", "GNUMAKEFLAGS", "BUILD", "WS_BUILD_DIR",
                     "TARGET_OS", "TARGET_ARCH"):
            environment.pop(name, None)
        environment.update(extra_env or {})
        result = subprocess.run(
            ["make", "--no-print-directory", "PYTHON=" + sys.executable, *arguments],
            cwd=self.root, env=environment, text=True,
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=15,
        )
        self.assertEqual(result.returncode, 0, result.stdout)
        return result.stdout

    def seed(self):
        self.file(self.current + "/bin/ws")
        self.file("build/legacy/obj/a.o")
        self.file("clib/wsio/build-agent/obj/a.o")
        self.file("examples/demo/.ws-run/main.lua")
        self.file("examples/demo/.ws-run/.ws-build-root",
                  ("WS-BUILD-ROOT 1\n" + str(self.root / "examples/demo") + "\n").encode())
        self.file("src/main.c", b"authored source")

    def assert_sources_preserved(self):
        self.assertEqual((self.root / "src/main.c").read_bytes(), b"authored source")
        self.assertTrue((self.root / "Makefile").is_file())
        self.assertTrue((self.root / "tools/clean.py").is_file())

    def assert_other_outputs_preserved(self):
        for name in (self.current + "/bin/ws", "build/legacy/obj/a.o",
                     "clib/wsio/build-agent/obj/a.o", "examples/demo/.ws-run/main.lua"):
            self.assertTrue((self.root / name).is_file(), name)
        self.assert_sources_preserved()

    def test_default_make_clean_removes_all_platform_and_clib_outputs(self):
        self.seed()
        self.make("clean")
        self.assertFalse((self.root / "build").exists())
        self.assertFalse((self.root / "clib/wsio/build-agent").exists())
        self.assertFalse((self.root / "examples/demo/.ws-run").exists())
        self.assert_sources_preserved()

    def test_command_line_build_cleans_only_the_selected_directory(self):
        self.seed()
        self.file("build/custom/obj/a.o")
        self.make("clean", "BUILD=build/custom")
        self.assertFalse((self.root / "build/custom").exists())
        self.assert_other_outputs_preserved()

    def test_environment_build_cleans_only_the_selected_directory(self):
        self.seed()
        self.file("build/custom/obj/a.o")
        self.make("clean", extra_env={"BUILD": "build/custom"})
        self.assertFalse((self.root / "build/custom").exists())
        self.assert_other_outputs_preserved()

    def test_clean_current_keeps_other_platforms_clib_and_source_caches(self):
        self.seed()
        self.make("clean-current")
        self.assertFalse((self.root / self.current).exists())
        for name in ("build/legacy/obj/a.o", "clib/wsio/build-agent/obj/a.o",
                     "examples/demo/.ws-run/main.lua"):
            self.assertTrue((self.root / name).is_file(), name)
        self.assert_sources_preserved()

    def test_clean_all_ignores_an_explicit_build_selection(self):
        self.seed()
        # Even a source directory supplied as BUILD must not become a deletion
        # target for clean-all, which always uses the registered full scope.
        self.make("clean-all", "BUILD=src", extra_env={"BUILD": "build/legacy"})
        self.assertFalse((self.root / "build").exists())
        self.assertFalse((self.root / "clib/wsio/build-agent").exists())
        self.assertFalse((self.root / "examples/demo/.ws-run").exists())
        self.assert_sources_preserved()

    def test_pure_clean_does_not_parse_broken_compiler_dependency_files(self):
        for goal in ("clean", "clean-current", "clean-all"):
            with self.subTest(goal=goal):
                dependency = self.file(self.current + "/obj/runtime.d",
                    b"$(error BROKEN_DEPENDENCY_MUST_NOT_BE_PARSED)\n")
                self.make(goal)
                self.assertFalse(dependency.exists())

    def test_build_paths_with_spaces_and_apostrophes_are_shell_quoted(self):
        self.seed()
        selection = "build/custom path's"
        self.file(selection + "/obj/a.o")
        self.make("clean", "BUILD=" + selection)
        self.assertFalse((self.root / selection).exists())
        self.assert_other_outputs_preserved()
        self.file(selection + "/obj/a.o")
        self.make("clean-current", extra_env={"BUILD": selection})
        self.assertFalse((self.root / selection).exists())
        self.assert_other_outputs_preserved()


if __name__ == "__main__":
    unittest.main()
