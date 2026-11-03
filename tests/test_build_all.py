#!/usr/bin/env python3
"""Plans and orchestration boundaries; these tests do not claim real cross-OS builds."""
from __future__ import annotations

import importlib.util
import io
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("_ws_build_all_tests", ROOT / "tools/build_all.py")
builder = importlib.util.module_from_spec(spec)
spec.loader.exec_module(builder)


class BuildAll(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix="ws-build-all space's-")
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name).resolve()
        container = self.root / "tools/container"
        container.mkdir(parents=True)
        shutil.copyfile(ROOT / "tools/container/Containerfile", container / "Containerfile")

    def plan(self, **kwargs):
        kwargs.setdefault("host", "macos-arm64")
        kwargs.setdefault("environment", {})
        return builder.make_plan(self.root, **kwargs)

    def test_default_plan_separates_native_macos_and_real_linux_container(self):
        with patch.object(builder.subprocess, "run", side_effect=AssertionError("plan executed a command")):
            plan = self.plan()
        self.assertEqual([item["platform"] for item in plan["targets"]], ["macos-arm64", "linux-arm64"])
        macos, linux = plan["targets"]
        self.assertEqual(macos["argv"][:4], ["make", "--no-print-directory", "-j4", "native"])
        self.assertIn("BUILD=build/macos-arm64", macos["argv"])
        self.assertIn("BUILD=build/linux-arm64", linux["argv"])
        self.assertEqual(linux["argv"][linux["argv"].index("--platform") + 1], "linux/arm64")
        self.assertEqual(linux["argv"][linux["argv"].index("--volume") + 1], str(self.root) + ":" + str(self.root) + ":rw")
        self.assertEqual(linux["argv"][linux["argv"].index("--workdir") + 1], str(self.root))
        self.assertEqual(linux["argv"][linux["argv"].index("--network") + 1], "none")
        self.assertEqual(linux["argv"][linux["argv"].index("--user") + 1], str(os.getuid()) + ":" + str(os.getgid()))
        self.assertFalse((self.root / "build").exists())

    def test_linux_arch_all_builds_both_real_container_platforms(self):
        plan = self.plan(linux_arch="all", engine="docker", jobs=2)
        self.assertEqual([item["platform"] for item in plan["targets"]],
                         ["macos-arm64", "linux-x86_64", "linux-arm64"])
        self.assertEqual([image["platform"] for image in plan["images"]], ["linux/amd64", "linux/arm64"])
        for target in plan["targets"][1:]:
            self.assertEqual(target["argv"][0], "docker")
            self.assertIn("-j2", target["argv"])

    def test_target_only_modes_and_unsupported_macos_on_linux_are_explicit(self):
        macos = self.plan(target="macos")
        self.assertEqual(len(macos["targets"]), 1)
        self.assertEqual(macos["images"], [])
        linux = self.plan(target="linux", host="linux-arm64")
        self.assertEqual([item["platform"] for item in linux["targets"]], ["linux-arm64"])
        for target in ("all", "macos"):
            with self.subTest(target=target), self.assertRaisesRegex(builder.BuildError, "cannot produce a macOS"):
                self.plan(target=target, host="linux-x86_64")
        with self.assertRaisesRegex(builder.BuildError, "no code was sent"):
            self.plan(host="linux-x86_64", environment={"MACOS_BUILD_HOST": "builder.example"})

    def test_recursive_make_and_generic_flags_do_not_cross_target_boundaries(self):
        environment = {name: "generic value" for name in builder.INHERITED_BUILD_VARIABLES}
        environment.update({"PATH": "/test/bin", "MACOS_CC": "clang", "MACOS_CFLAGS": "-DMACOS -O1",
                            "LINUX_CC": "gcc", "LINUX_CFLAGS": "-DLINUX -O2"})
        clean = builder.clean_environment(environment)
        self.assertTrue(builder.INHERITED_BUILD_VARIABLES.isdisjoint(clean))
        self.assertEqual(clean["PATH"], "/test/bin")
        plan = self.plan(environment=environment)
        macos, linux = [item["argv"] for item in plan["targets"]]
        self.assertIn("CC=clang", macos)
        self.assertIn("CFLAGS=-DMACOS -O1", macos)
        self.assertIn("CC=gcc", linux)
        self.assertIn("CFLAGS=-DLINUX -O2", linux)
        self.assertNotIn("CFLAGS=-DMACOS -O1", linux)
        self.assertFalse(any("generic value" in argument for argument in macos + linux))

    def test_recipe_changes_invalidate_cached_image_without_randomizing_tag(self):
        first = self.plan()["images"][0]
        with (self.root / "tools/container/Containerfile").open("a") as source:
            source.write("\n# recipe revision\n")
        second = self.plan()["images"][0]
        self.assertEqual(first["image"], second["image"])
        self.assertNotEqual(first["recipe_sha256"], second["recipe_sha256"])

    def test_invalid_configuration_is_rejected_before_execution(self):
        for kwargs in ({"jobs": 0}, {"jobs": 1025}, {"jobs": True}, {"linux_arch": "amd64"},
                       {"target": "windows"}, {"engine": "podman --connection other"}):
            with self.subTest(kwargs=kwargs), self.assertRaises(builder.BuildError):
                self.plan(**kwargs)

    def fake_commands(self, plan, *, missing_image=False, wrong_arch=False, fail_linux=False,
                      info_output='{"host":{"security":{"rootless":true}}}'):
        calls = []

        def run(argv, **kwargs):
            calls.append((list(argv), kwargs))
            output = ""
            returncode = 0
            if argv[1:2] == ["info"]:
                output = info_output
            if argv[1:3] == ["image", "inspect"]:
                image = next(item for item in plan["images"] if item["image"] == argv[-1])
                output = json.dumps([{"Config": {"Labels": {"org.ws.builder.recipe-sha256": image["recipe_sha256"]}}}])
                returncode = int(missing_image)
            if "uname" in argv:
                arch = "aarch64" if argv[argv.index("--platform") + 1] == "linux/arm64" else "x86_64"
                output = "Linux " + ("wrong" if wrong_arch else arch) + "\n"
            if fail_linux and "native" in argv and "run" in argv:
                raise builder.BuildError("injected Linux build failure")
            return subprocess.CompletedProcess(argv, returncode, stdout=output)

        return calls, run

    def execute_fake(self, plan, run, engine="/test/podman"):
        with patch.object(builder, "_select_engine", return_value=engine), \
             patch.object(builder, "_command", side_effect=run), \
             patch.object(builder, "validate_artifacts") as validate, redirect_stdout(io.StringIO()):
            builder.execute_plan(plan, {"PATH": "/bin", "MAKEFLAGS": "inherited", "BUILD": "build/macos-arm64"})
        return validate

    def test_cached_container_image_builds_offline_and_preserves_uid_mapping(self):
        plan = self.plan(linux_arch="all")
        calls, run = self.fake_commands(plan)
        validate = self.execute_fake(plan, run)
        self.assertEqual(validate.call_count, 3)
        self.assertFalse(any(argv[1:2] == ["build"] for argv, _ in calls))
        for argv, kwargs in calls:
            self.assertNotIn("MAKEFLAGS", kwargs["environment"])
            self.assertNotIn("BUILD", kwargs["environment"])
            if argv[1:2] == ["run"]:
                self.assertIn("--userns=keep-id", argv)
                self.assertEqual(argv[argv.index("--network") + 1], "none")
        commands = [argv for argv, _ in calls]
        host_make = next(i for i, argv in enumerate(commands) if argv[0] == "make")
        self.assertTrue(all(i < host_make for i, argv in enumerate(commands) if "uname" in argv))

    def test_missing_image_bootstraps_before_any_native_build(self):
        plan = self.plan()
        calls, run = self.fake_commands(plan, missing_image=True)
        self.execute_fake(plan, run)
        commands = [argv for argv, _ in calls]
        bootstrap = next(i for i, argv in enumerate(commands) if argv[1:2] == ["build"])
        native = next(i for i, argv in enumerate(commands) if "native" in argv)
        self.assertLess(bootstrap, native)
        self.assertIn("--platform", commands[bootstrap])

    def test_rootful_podman_preserves_uid_without_unsupported_keep_id(self):
        plan = self.plan()
        calls, run = self.fake_commands(plan, info_output='{"Host":{"Security":{"Rootless":false}}}')
        self.execute_fake(plan, run)
        self.assertEqual(calls[0][0], ["/test/podman", "info", "--format", "json"])
        for argv, _ in calls:
            self.assertNotIn("--userns=keep-id", argv)
            if "native" in argv and "run" in argv:
                self.assertEqual(argv[argv.index("--user") + 1], str(os.getuid()) + ":" + str(os.getgid()))

    def test_unknown_podman_security_and_docker_never_assume_keep_id(self):
        plan = self.plan()
        for output in ("not json", "{}", '{"host":{"security":{"rootless":"true"}}}'):
            with self.subTest(output=output):
                calls, run = self.fake_commands(plan, info_output=output)
                self.execute_fake(plan, run)
                self.assertFalse(any("--userns=keep-id" in argv for argv, _ in calls))
        calls, run = self.fake_commands(plan)
        self.execute_fake(plan, run, engine="/test/docker")
        self.assertEqual(calls[0][0], ["/test/docker", "info"])
        self.assertFalse(any("--userns=keep-id" in argv for argv, _ in calls))
        self.assertTrue(builder._podman_rootless('{"Host":{"Security":{"Rootless":true}}}'))

    def test_unavailable_engine_does_not_fall_back_or_build_macos_only(self):
        plan = self.plan()
        with patch.object(builder, "_select_engine", return_value="/test/podman"), \
             patch.object(builder, "_command", side_effect=builder.BuildError("daemon unavailable")) as run, \
             patch.object(builder, "validate_artifacts") as validate:
            with self.assertRaisesRegex(builder.BuildError, "no fallback"):
                builder.execute_plan(plan, {})
        self.assertEqual(run.call_count, 1)
        validate.assert_not_called()

    def test_wrong_container_architecture_fails_before_native_builds(self):
        plan = self.plan()
        calls, run = self.fake_commands(plan, wrong_arch=True)
        with self.assertRaisesRegex(builder.BuildError, "requested Linux architecture"):
            self.execute_fake(plan, run)
        self.assertFalse(any("native" in argv for argv, _ in calls))

    def test_linux_failure_cannot_report_partial_all_build_as_success(self):
        plan = self.plan()
        calls, run = self.fake_commands(plan, fail_linux=True)
        with self.assertRaisesRegex(builder.BuildError, "Linux build failure"):
            self.execute_fake(plan, run)
        self.assertTrue(any(argv[0] == "make" for argv, _ in calls))

    def write_artifacts(self, target):
        identity = target["platform"]
        header = bytearray(32)
        if identity.startswith("linux-"):
            header[:6] = b"\x7fELF\x02\x01"
            struct.pack_into("<H", header, 18, 183 if identity.endswith("arm64") else 62)
        else:
            header[:4] = b"\xcf\xfa\xed\xfe"
            struct.pack_into("<I", header, 4, 0x0100000C if identity.endswith("arm64") else 0x01000007)
        for field in ("binary", "provider"):
            path = Path(target[field])
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(header)
        (Path(target["build_dir"]) / ".build-platform.json").write_text(json.dumps({"platform": identity}))

    def test_artifact_identity_checks_cpu_format_and_platform_stamp(self):
        plan = self.plan(linux_arch="all")
        for target in plan["targets"]:
            self.write_artifacts(target)
            builder.validate_artifacts(target)
        linux = plan["targets"][1]
        binary = Path(linux["binary"])
        binary.write_bytes(Path(plan["targets"][0]["binary"]).read_bytes())
        with self.assertRaisesRegex(builder.BuildError, "Linux ELF"):
            builder.validate_artifacts(linux)
        self.write_artifacts(linux)
        header = bytearray(binary.read_bytes())
        struct.pack_into("<H", header, 18, 183)
        binary.write_bytes(header)
        with self.assertRaisesRegex(builder.BuildError, "ELF architecture"):
            builder.validate_artifacts(linux)
        self.write_artifacts(linux)
        (Path(linux["build_dir"]) / ".build-platform.json").write_text("[]")
        with self.assertRaisesRegex(builder.BuildError, "platform stamp"):
            builder.validate_artifacts(linux)

    def test_plan_cli_returns_json_without_probing_engine(self):
        environment = os.environ.copy()
        for name in ("BUILD_JOBS", "LINUX_ARCH", "CONTAINER_ENGINE"):
            environment.pop(name, None)
        result = subprocess.run([sys.executable, str(ROOT / "tools/build_all.py"), "--target", "linux",
                                 "--plan", "--engine", "/no/such/container-engine"],
                                text=True, capture_output=True, env=environment, timeout=10)
        self.assertEqual(result.returncode, 0, result.stderr)
        plan = json.loads(result.stdout)
        self.assertEqual(plan["engine"], "/no/such/container-engine")
        self.assertEqual([target["platform"] for target in plan["targets"]], ["linux-arm64"])


class MakeBuildEntrypoints(unittest.TestCase):
    """Run real Make wrapper recipes against a recording stub, never an engine."""

    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix="ws-build-all-make-")
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name).resolve()
        (self.root / "tools").mkdir()
        shutil.copyfile(ROOT / "Makefile", self.root / "Makefile")
        (self.root / "tools/build_all.py").write_text(
            "import json, os, pathlib, sys\n"
            "names = [prefix + '_' + name for prefix in ('MACOS', 'LINUX') "
            "for name in ('CC', 'AR', 'CFLAGS', 'CPPFLAGS', 'LDFLAGS')]\n"
            "pathlib.Path('invocation.json').write_text(json.dumps({"
            "'argv': sys.argv[1:], 'variables': {name: os.environ[name] "
            "for name in names if name in os.environ}}))\n"
        )
        self.record = self.root / "invocation.json"

    def make(self, *arguments, extra_env=None, success=True):
        environment = os.environ.copy()
        for name in (builder.INHERITED_BUILD_VARIABLES |
                     {"BUILD_JOBS", "LINUX_ARCH", "CONTAINER_ENGINE"} |
                     {prefix + "_" + name for prefix in ("MACOS", "LINUX")
                      for name in builder.COMPILER_VARIABLES}):
            environment.pop(name, None)
        environment.update(extra_env or {})
        self.record.unlink(missing_ok=True)
        result = subprocess.run(
            ["make", "--no-print-directory", "PYTHON=" + sys.executable, *arguments],
            cwd=self.root, env=environment, text=True,
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=15,
        )
        if success:
            self.assertEqual(result.returncode, 0, result.stdout)
        else:
            self.assertNotEqual(result.returncode, 0, result.stdout)
        return result

    def invocation(self):
        self.assertTrue(self.record.is_file(), "Make did not invoke the recording stub")
        return json.loads(self.record.read_text())

    def test_all_macos_and_linux_forward_defaults_to_the_requested_target(self):
        for target in ("all", "macos", "linux"):
            with self.subTest(target=target):
                self.make(target)
                self.assertEqual(self.invocation()["argv"],
                    ["--target", target, "--linux-arch", "arm64", "--engine", "auto", "--jobs", "4"])
        self.assertFalse((self.root / "build").exists())

    def test_command_line_selectors_are_forwarded_without_shell_word_splitting(self):
        engine = "/tmp/container engine's CLI"
        self.make("linux", "LINUX_ARCH=all", "BUILD_JOBS=7", "CONTAINER_ENGINE=" + engine)
        self.assertEqual(self.invocation()["argv"],
            ["--target", "linux", "--linux-arch", "all", "--engine", engine, "--jobs", "7"])

    def test_environment_selectors_can_be_overridden_on_the_command_line(self):
        self.make("all", "LINUX_ARCH=x86_64", "BUILD_JOBS=2",
                  extra_env={"LINUX_ARCH": "arm64", "BUILD_JOBS": "8", "CONTAINER_ENGINE": "docker"})
        self.assertEqual(self.invocation()["argv"],
            ["--target", "all", "--linux-arch", "x86_64", "--engine", "docker", "--jobs", "2"])

    def test_build_overrides_are_rejected_before_the_orchestrator_runs(self):
        for target in ("all", "macos", "linux"):
            for origin in ("command-line", "environment"):
                with self.subTest(target=target, origin=origin):
                    arguments = (target, "BUILD=build/custom") if origin == "command-line" else (target,)
                    environment = {"BUILD": "build/custom"} if origin == "environment" else {}
                    result = self.make(*arguments, extra_env=environment, success=False)
                    self.assertIn("uses per-system build directories", result.stdout)
                    self.assertFalse(self.record.exists())
        self.assertFalse((self.root / "build").exists())

    def test_undefined_target_compiler_variables_are_absent_not_empty(self):
        self.make("all")
        self.assertEqual(self.invocation()["variables"], {})

    def test_only_explicit_target_compiler_variables_are_exported_verbatim(self):
        cflags = '-O1 -g -DNAME="text with spaces"'
        self.make("macos", "MACOS_CC=clang", "LINUX_CFLAGS=" + cflags, "LINUX_CPPFLAGS=",
                  extra_env={"MACOS_AR": "llvm-ar", "LINUX_LDFLAGS": "-Lpath with apostrophe's"})
        self.assertEqual(self.invocation()["variables"], {
            "MACOS_CC": "clang", "MACOS_AR": "llvm-ar", "LINUX_CFLAGS": cflags,
            "LINUX_CPPFLAGS": "", "LINUX_LDFLAGS": "-Lpath with apostrophe's",
        })

    def test_ordinary_make_defaults_to_complete_local_build_without_running_it(self):
        # Query Make's parsed state using a separate fixture-only target. This
        # does not need the source/compiler prerequisites of the native build.
        (self.root / "query.mk").write_text(
            ".PHONY: query-default\nquery-default:\n\t@printf '%s\\n' '$(.DEFAULT_GOAL)'\n")
        result = self.make("-f", "Makefile", "-f", "query.mk", "query-default")
        self.assertEqual(result.stdout.strip(), "build")
        self.assertFalse(self.record.exists())
        self.assertFalse((self.root / "build").exists())


if __name__ == "__main__":
    unittest.main()
