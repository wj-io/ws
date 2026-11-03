#!/usr/bin/env python3
"""Host-separated defaults, exact overrides and native build ownership."""
from __future__ import annotations
import concurrent.futures
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch
from build_paths import host_platform, default_build_dir, default_binary, ensure_build_platform

ROOT = Path(__file__).resolve().parents[1]


class BuildPaths(unittest.TestCase):
    def test_host_aliases_and_other_safe_architectures(self):
        for system, machine, expected in (("Darwin", "arm64", "macos-arm64"),
                ("Darwin", "aarch64", "macos-arm64"), ("Linux", "AMD64", "linux-x86_64"),
                ("Linux", "x86_64", "linux-x86_64"), ("Linux", "aarch64", "linux-arm64"),
                ("Linux", "RISCV64", "linux-riscv64")):
            with self.subTest(system=system, machine=machine):
                self.assertEqual(host_platform(system, machine), expected)
        for system, machine in (("Windows", "AMD64"), ("Linux", "../arm64"), ("Linux", "")):
            with self.assertRaises(ValueError):
                host_platform(system, machine)

    def test_os_and_arch_defaults_never_share_a_directory(self):
        with tempfile.TemporaryDirectory() as tmp, patch.dict(os.environ, {}, clear=True):
            root = Path(tmp).resolve()
            values = []
            for system, machine in (("Darwin", "arm64"), ("Linux", "arm64"), ("Linux", "x86_64")):
                with patch("platform.system", return_value=system), patch("platform.machine", return_value=machine):
                    value = default_build_dir(root)
                    self.assertEqual(value, root / "build" / host_platform(system, machine))
                    self.assertEqual(default_binary(root), value / "bin/ws")
                    values.append(value)
            self.assertEqual(len(set(values)), 3)
            self.assertFalse((root / "build").exists())

    def test_explicit_environment_is_exact_without_appending_host(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp).resolve()
            for override in ("build/custom/sanitize", str(root / "build/space and quote's")):
                with patch.dict(os.environ, {"WS_BUILD_DIR": override}):
                    self.assertEqual(default_build_dir(root), (root / override).resolve())
                    self.assertEqual(default_binary(root), (root / override).resolve() / "bin/ws")
            with patch.dict(os.environ, {"WS_BUILD_DIR": ""}), self.assertRaises(ValueError):
                default_build_dir(root)

    def test_stamp_is_stable_and_rejects_other_platform_without_deletion(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp).resolve(); build = root / "build/custom"
            identity = ensure_build_platform(build, root, system="Linux", machine="arm64")
            stamp = build / ".build-platform.json"
            self.assertEqual(json.loads(stamp.read_text()), identity)
            original = stamp.read_bytes(), stamp.stat().st_mtime_ns
            (build / "kept.o").write_bytes(b"native artifact")
            ensure_build_platform(build, root, system="Linux", machine="aarch64")
            self.assertEqual((stamp.read_bytes(), stamp.stat().st_mtime_ns), original)
            with self.assertRaisesRegex(ValueError, "platform mismatch"):
                ensure_build_platform(build, root, system="Darwin", machine="arm64")
            self.assertEqual((build / "kept.o").read_bytes(), b"native artifact")

    def test_unstamped_natives_and_stamp_symlinks_are_not_adopted(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp).resolve(); build = root / "build/custom"; build.mkdir(parents=True)
            artifact = build / "old.o"; artifact.write_bytes(b"old platform")
            with self.assertRaisesRegex(ValueError, "unstamped native"):
                ensure_build_platform(build, root)
            self.assertFalse((build / ".build-platform.json").exists())
            artifact.unlink()
            external = root / "elsewhere.json"; external.write_text("{}")
            (build / ".build-platform.json").symlink_to(external)
            with self.assertRaisesRegex(ValueError, "platform stamp"):
                ensure_build_platform(build, root)
            self.assertEqual(external.read_text(), "{}")
            with self.assertRaisesRegex(ValueError, "only permits"):
                ensure_build_platform(root / "source", root)

    def test_concurrent_same_platform_claims_preserve_one_complete_stamp(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp).resolve(); build = root / "build/concurrent"
            def claim(_):
                return ensure_build_platform(build, root, system="Linux", machine="x86_64")
            with concurrent.futures.ThreadPoolExecutor(max_workers=6) as executor:
                results = list(executor.map(claim, range(12)))
            self.assertTrue(all(item == results[0] for item in results))
            self.assertEqual(json.loads((build / ".build-platform.json").read_text()), results[0])
            self.assertFalse(list(build.glob(".ws-platform-*")))

    def test_make_prints_match_helper_and_explicit_build(self):
        # Independent Make probes must not inherit parent command-line BUILD
        # through MAKEFLAGS/MAKEOVERRIDES (notably inside make sanitize).
        environment = {key: value for key, value in os.environ.items() if key not in ("BUILD", "WS_BUILD_DIR", "MAKEFLAGS", "MAKEOVERRIDES", "MFLAGS", "TARGET_OS", "TARGET_ARCH")}
        command = ["make", "--no-print-directory", "-s", "print-platform", "print-build-dir", "print-ws-path"]
        output = subprocess.check_output(command, cwd=ROOT, env=environment, text=True).splitlines()
        self.assertEqual(output, [host_platform(), str(ROOT / "build" / host_platform()), str(ROOT / "build" / host_platform() / "bin/ws")])
        output = subprocess.check_output(command + ["BUILD=build/custom-layout"], cwd=ROOT, env=environment, text=True).splitlines()
        self.assertEqual(output[1:], [str(ROOT / "build/custom-layout"), str(ROOT / "build/custom-layout/bin/ws")])

    def test_linux_native_link_plan_uses_so_without_executing_compilers(self):
        environment = {key: value for key, value in os.environ.items()
                       if key not in ("BUILD", "WS_BUILD_DIR", "MAKEFLAGS", "MAKEOVERRIDES", "MFLAGS", "TARGET_OS", "TARGET_ARCH")}
        with tempfile.TemporaryDirectory() as tmp:
            uname = Path(tmp) / "uname"
            for machine, arch in (("aarch64", "arm64"), ("x86_64", "x86_64")):
                uname.write_text('#!/bin/sh\ncase "$1" in\n-s) printf "Linux\\n";;\n-m) printf "' + machine + '\\n";;\n*) exit 2;;\nesac\n')
                uname.chmod(0o755)
                selected = {**environment, "PATH": str(uname.parent) + os.pathsep + environment.get("PATH", "")}
                target = f"build/linux-{arch}/lib/libwsio.so"
                output = subprocess.check_output(["make", "--no-print-directory", "-n", target],
                                                cwd=ROOT, env=selected, text=True)
                self.assertIn("-shared", output)
                self.assertIn(target, output)
                self.assertNotIn("-dynamiclib", output)
                self.assertNotIn(".dylib", output)
                # -n prints plans only; this does not claim Linux execution.

    def test_make_rejects_cross_selectors_and_empty_build(self):
        environment = {key: value for key, value in os.environ.items()
                       if key not in ("BUILD", "WS_BUILD_DIR", "MAKEFLAGS", "MAKEOVERRIDES", "MFLAGS", "TARGET_OS", "TARGET_ARCH")}
        for argument, diagnostic in (("TARGET_OS=linux", "not supported"),
                ("TARGET_ARCH=arm64", "not supported"), ("BUILD=", "must not be empty")):
            result = subprocess.run(["make", "--no-print-directory", "-s", "print-build-dir", argument],
                                    cwd=ROOT, env=environment, capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn(diagnostic, result.stdout + result.stderr)

    def test_make_platform_guard_blocks_native_objects_before_compilation(self):
        environment = {key: value for key, value in os.environ.items()
                       if key not in ("BUILD", "WS_BUILD_DIR", "MAKEFLAGS", "MAKEOVERRIDES", "MFLAGS", "TARGET_OS", "TARGET_ARCH")}
        (ROOT / "build").mkdir(exist_ok=True)
        with tempfile.TemporaryDirectory(prefix="foreign-platform-test-", dir=ROOT / "build") as tmp:
            build = Path(tmp).resolve()
            system = "Linux" if host_platform().startswith("macos-") else "Darwin"
            ensure_build_platform(build, ROOT, system=system, machine="arm64")
            suffix = "dylib" if host_platform().startswith("macos-") else "so"
            target = build / "lib" / ("libwsio." + suffix)
            result = subprocess.run(["make", "--no-print-directory", "BUILD=" + str(build), str(target)],
                                    cwd=ROOT, env=environment, capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("platform mismatch", result.stdout + result.stderr)
            self.assertFalse((build / "obj").exists())
            self.assertFalse((build / "lib").exists())

    def test_cli_ensure_uses_the_same_stamp_contract(self):
        (ROOT / "build").mkdir(exist_ok=True)
        with tempfile.TemporaryDirectory(prefix="platform-guard-test-", dir=ROOT / "build") as tmp:
            build = Path(tmp)
            subprocess.run(["python3", "tools/build_paths.py", "--ensure", str(build)], cwd=ROOT, check=True)
            self.assertEqual(json.loads((build / ".build-platform.json").read_text())["platform"], host_platform())


if __name__ == "__main__":
    unittest.main()
