#!/usr/bin/env python3
"""Isolated runtime-install transactions; never write the user's prefix."""
import hashlib
import json
import os
from pathlib import Path
import shlex
import shutil
import struct
import subprocess
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import install_ws as installer


def native(platform, library=False, tail=b""):
    system, architecture = platform.split("-", 1)
    data = bytearray(64)
    if system == "macos":
        data[:4] = b"\xcf\xfa\xed\xfe"
        struct.pack_into("<III", data, 4, {"arm64": 0x0100000C, "x86_64": 0x01000007}[architecture], 0, 6 if library else 2)
    else:
        data[:7] = b"\x7fELF\x02\x01\x01"
        struct.pack_into("<HH", data, 16, 3 if library else 2, {"arm64": 183, "x86_64": 62}[architecture])
    return bytes(data) + tail


class InstallTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory(prefix="ws-install-unit-")
        self.addCleanup(self.temporary.cleanup)
        self.directory = Path(self.temporary.name).resolve()
        self.root = self.directory / "repository"
        self.build = self.root / "build/native"
        self.prefix = self.directory / "prefix with space's/.local"
        self.version = "1.2.3-dev"
        self.platform = installer.host_platform()
        system, architecture = self.platform.split("-", 1)
        self.suffix = "dylib" if system == "macos" else "so"
        self.write(self.root / "VERSION", self.version + "\n")
        self.stamp = {"schema_version": 1, "platform": self.platform, "target_os": system, "target_arch": architecture}
        self.info = {**self.stamp, "runtime_version": self.version, "vm_build_id": "a" * 64}
        self.compiler = {"language_version": self.version, "build_id": "b" * 64}
        for name, value in ((".build-platform.json", self.stamp), ("build-info.json", self.info), ("compiler-build.json", self.compiler)):
            self.write(self.build / name, json.dumps(value))
        self.binary = self.build / "bin/ws"
        self.write(self.binary, native(self.platform))
        self.binary.chmod(0o755)
        self.library = self.build / ("lib/libwsio." + self.suffix)
        self.write(self.library, native(self.platform, library=True))
        self.write(self.root / "modules/c/counter/module.c", "/* fixture */")
        self.write(self.build / ("modules/c/counter/module." + self.suffix), native(self.platform, library=True))
        for name in ("counter", "telnet_debug"):
            self.write(self.root / "modules/ws" / name / "main.ws", "return {}")
            output = self.build / "modules/ws" / name
            generation = hashlib.sha256(name.encode()).hexdigest()
            selected = ".ws-generations/" + generation
            values = {"main.lua": b"return {}\n", "main.lua.wsmap": b"WSMP1 fixture\n", "package.wd": ("return {module='" + name + "'}\n").encode()}
            manifest = {"schema_version": 1, "language": "ws", "language_version": self.version, "compiler_build_id": self.compiler["build_id"],
                        "build_id": generation, "mode": "production", "outputs": [
                            {"path": path, "bytes": len(value), "sha256": installer.sha(value)} for path, value in values.items()]}
            for path, value in values.items():
                self.write(output / selected / path, value)
            self.write(output / selected / ".ws-build.json", json.dumps(manifest))
            self.write(output / ".ws-build-root", "WS-BUILD-ROOT 1\n" + str(self.root / "modules/ws" / name) + "\n")
            (output / "current").symlink_to(selected)
            self.write(output / ".ws-generations/old-unselected/ignored.lua", "old generation")
        self.versions = patch.object(installer, "program_versions")
        self.versions.start()
        self.addCleanup(self.versions.stop)

    def write(self, path, content):
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(content.encode() if isinstance(content, str) else content)

    def install(self):
        return installer.install(self.build, self.prefix, self.root)

    def upgrade(self):
        self.write(self.binary, native(self.platform, tail=b"new build"))
        self.binary.chmod(0o755)
        self.info["vm_build_id"] = "c" * 64
        self.write(self.build / "build-info.json", json.dumps(self.info))

    def set_version(self, version):
        self.version = version
        self.info["runtime_version"] = version
        self.compiler["language_version"] = version
        self.write(self.root / "VERSION", version + "\n")
        self.write(self.build / "build-info.json", json.dumps(self.info))
        self.write(self.build / "compiler-build.json", json.dumps(self.compiler))
        for name in ("counter", "telnet_debug"):
            path = self.build / "modules/ws" / name / "current/.ws-build.json"
            manifest = json.loads(path.read_text())
            manifest["language_version"] = version
            path.write_text(json.dumps(manifest))

    def test_runtime_is_self_contained_and_same_install_is_idempotent(self):
        self.write(self.build / "obj/private.o", "not a runtime file")
        self.write(self.build / "tools/lua", "not deployed")
        release = self.install()
        manifest = installer.validate_release(release)
        self.assertEqual(manifest["ws_version"], self.version)
        self.assertEqual(manifest["platform"], self.platform)
        self.assertEqual((self.prefix / "bin/ws").readlink().as_posix(), installer.COMMAND_TARGET)
        self.assertEqual(release.name, self.version)
        self.assertTrue(release.is_symlink())
        self.assertEqual(release.readlink().as_posix(), "../.builds/" + manifest["package_digest"])
        self.assertEqual((self.prefix / "share/ws/current").readlink().as_posix(), "releases/" + self.version)
        self.assertEqual((self.prefix / "share/ws/current").resolve(), release.resolve())
        self.assertEqual(release.resolve().name, manifest["package_digest"])
        self.assertEqual(manifest["release_id"], self.version)
        self.assertEqual(manifest["schema_version"], 2)
        self.assertEqual((release / "bin/ws").read_bytes(), self.binary.read_bytes())
        self.assertEqual((release / "VERSION").read_text().strip(), self.version)
        self.assertFalse((release / "obj").exists())
        self.assertFalse((release / "tools").exists())
        self.assertFalse((release / "docs").exists())
        self.assertFalse(any(path.name == "old-unselected" for path in release.rglob("*")))
        self.assertTrue((release / "modules/ws/telnet_debug/current/main.lua.wsmap").is_file())
        before = (release / installer.RELEASE_MANIFEST).stat().st_mtime_ns
        self.assertEqual(self.install(), release)
        self.assertEqual((release / installer.RELEASE_MANIFEST).stat().st_mtime_ns, before)

    def test_upgrade_keeps_old_release_and_switches_one_current_link(self):
        first = self.install()
        first_build = first.resolve()
        self.upgrade()
        second = self.install()
        self.assertEqual(first, second)
        self.assertNotEqual(first_build, second.resolve())
        self.assertTrue((first_build / "bin/ws").is_file())
        self.assertTrue((second / "bin/ws").is_file())
        self.assertEqual((self.prefix / "share/ws/current").resolve(), second.resolve())
        self.assertEqual(list((self.prefix / "share/ws/releases").iterdir()), [second])
        installer.validate_release(first_build)
        installer.validate_release(second)

    def test_full_versions_have_readable_names_and_new_versions_keep_the_previous_alias(self):
        first = self.install()
        first_build = first.resolve()
        self.upgrade()
        complete_version = "2.0.0-" + "a" * 180 + "+metadata.123"
        self.set_version(complete_version)
        second = self.install()
        self.assertEqual(second.name, complete_version)
        self.assertEqual(installer.validate_release(second)["release_id"], complete_version)
        self.assertEqual(len(second.resolve().name), 64)
        self.assertEqual(first.resolve(), first_build)
        self.assertEqual((self.prefix / "share/ws/current").readlink().as_posix(), "releases/" + complete_version)

    def test_legacy_real_release_directories_are_migrated_without_modification(self):
        alias = self.install()
        physical = alias.resolve()
        data_root = self.prefix / "share/ws"
        manifest = installer.validate_release(physical)
        legacy = dict(manifest, schema_version=1, release_id=installer.legacy_release_name(
            manifest["ws_version"], manifest["platform"], manifest["package_digest"]))
        old_directory = data_root / "releases" / legacy["release_id"]
        shutil.copytree(physical, old_directory, symlinks=True)
        (old_directory / installer.RELEASE_MANIFEST).write_bytes(installer.encoded(legacy))
        alias.unlink()
        shutil.rmtree(physical)
        current = data_root / "current"
        current.unlink()
        current.symlink_to("releases/" + old_directory.name)
        installer.validate_release(old_directory)
        before = installer.tree_inventory(old_directory)
        new_alias = self.install()
        self.assertEqual(new_alias.name, self.version)
        self.assertTrue(new_alias.is_symlink())
        self.assertNotEqual(new_alias.resolve(), old_directory)
        self.assertEqual(installer.tree_inventory(old_directory), before)
        installer.validate_release(old_directory)
        self.assertEqual(current.readlink().as_posix(), "releases/" + self.version)

    def test_same_version_activation_failure_restores_its_previous_alias(self):
        alias = self.install()
        previous = alias.resolve()
        self.upgrade()
        real_validate = installer.validate_release
        def validate(directory, expected=None, **arguments):
            if Path(directory) == alias and expected is not None:
                raise ValueError("simulated activation validation failure")
            return real_validate(directory, expected, **arguments)
        with patch.object(installer, "validate_release", side_effect=validate):
            with self.assertRaisesRegex(ValueError, "activation validation"):
                self.install()
        self.assertEqual(alias.resolve(), previous)
        self.assertEqual((self.prefix / "share/ws/current").resolve(), previous)
        self.assertEqual(len(list((self.prefix / "share/ws/.builds").iterdir())), 2)
        installer.validate_release(alias)

    def test_unknown_real_version_entries_and_malformed_aliases_are_not_overwritten(self):
        original = self.install().resolve()
        self.set_version("1.2.4")
        candidate = self.prefix / "share/ws/releases" / self.version
        candidate.mkdir()
        (candidate / "user.txt").write_text("user data")
        with self.assertRaisesRegex(ValueError, "real version"):
            self.install()
        self.assertEqual((candidate / "user.txt").read_text(), "user data")
        shutil.rmtree(candidate)
        candidate.write_text("user file")
        with self.assertRaisesRegex(ValueError, "real version"):
            self.install()
        self.assertEqual(candidate.read_text(), "user file")
        candidate.unlink()
        for selected in ("/outside", "../../outside", "../.builds/short", "../.builds/../releases/other"):
            with self.subTest(selected=selected):
                candidate.symlink_to(selected)
                with self.assertRaisesRegex(ValueError, "unsafe build target"):
                    self.install()
                self.assertEqual(candidate.readlink().as_posix(), selected)
                self.assertEqual((self.prefix / "share/ws/current").resolve(), original)
                candidate.unlink()
        candidate.symlink_to("../.builds/" + original.name)
        with self.assertRaisesRegex(ValueError, "does not match its build version"):
            self.install()
        self.assertEqual(candidate.readlink().as_posix(), "../.builds/" + original.name)

    def test_link_updates_refuse_to_overwrite_ordinary_files(self):
        entry = self.directory / "ordinary-entry"
        entry.write_text("user file")
        with self.assertRaisesRegex(ValueError, "non-symlink"):
            installer.replace_symlink(entry, "target")
        self.assertEqual(entry.read_text(), "user file")

    def test_unknown_entry_or_install_directory_is_never_overwritten(self):
        self.write(self.prefix / "bin/ws", "another program")
        with self.assertRaisesRegex(ValueError, "unrelated command"):
            self.install()
        self.assertEqual((self.prefix / "bin/ws").read_text(), "another program")
        self.assertFalse((self.prefix / "share/ws").exists())
        (self.prefix / "bin/ws").unlink()
        self.write(self.prefix / "share/ws/notes", "user data")
        with self.assertRaisesRegex(ValueError, "unmanaged"):
            self.install()
        self.assertEqual((self.prefix / "share/ws/notes").read_text(), "user data")

    def test_missing_stale_wrong_platform_or_corrupt_inputs_preserve_active_runtime(self):
        first = self.install().resolve()
        old = self.library.read_bytes()
        for problem in ("missing", "wrong native", "stale metadata", "corrupt generation"):
            with self.subTest(problem=problem):
                generation_file = self.build / "modules/ws/counter/current/main.lua"
                data = generation_file.read_bytes()
                if problem == "missing": self.library.unlink()
                elif problem == "wrong native": self.library.write_bytes(b"not a native library")
                elif problem == "stale metadata": self.write(self.build / "build-info.json", json.dumps({**self.info, "runtime_version": "0.0.0"}))
                else: generation_file.write_bytes(b"tampered")
                with self.assertRaises((ValueError, OSError)):
                    self.install()
                self.assertEqual((self.prefix / "share/ws/current").resolve(), first)
                self.library.write_bytes(old)
                self.write(self.build / "build-info.json", json.dumps(self.info))
                generation_file.write_bytes(data)

    def test_source_mutation_and_escaping_generation_links_are_rejected_before_publish(self):
        old = self.library.read_bytes()
        with patch.object(installer, "program_versions", side_effect=lambda *_: self.library.write_bytes(old + b"changed")):
            with self.assertRaisesRegex(ValueError, "changed while capturing"):
                self.install()
        self.assertFalse((self.prefix / "share/ws").exists())
        self.library.write_bytes(old)
        current = self.build / "modules/ws/telnet_debug/current"
        current.unlink()
        current.symlink_to("/outside/generation")
        with self.assertRaisesRegex(ValueError, "local immutable generation"):
            self.install()

    def test_current_switch_failure_keeps_the_previous_runtime(self):
        first = self.install().resolve()
        self.upgrade()
        self.set_version("1.2.4")
        real_replace = os.replace
        def replace(source, destination):
            if Path(destination) == self.prefix / "share/ws/current":
                raise OSError("simulated current switch failure")
            return real_replace(source, destination)
        with patch.object(installer.os, "replace", side_effect=replace):
            with self.assertRaisesRegex(OSError, "simulated"):
                self.install()
        self.assertEqual((self.prefix / "share/ws/current").resolve(), first)
        self.assertEqual((self.prefix / "bin/ws").readlink().as_posix(), installer.COMMAND_TARGET)
        self.assertFalse(list((self.prefix / "share/ws").glob(".current-*")))
        self.assertFalse((self.prefix / "share/ws/releases" / self.version).exists())

    def test_staged_executable_mismatch_never_publishes_or_replaces_current(self):
        first_alias = self.install()
        first = first_alias.resolve()
        self.upgrade()
        with patch.object(installer, "program_versions", side_effect=[None, ValueError("staged executable mismatch")]):
            with self.assertRaisesRegex(ValueError, "staged executable"):
                self.install()
        self.assertEqual((self.prefix / "share/ws/current").resolve(), first)
        self.assertEqual(list((self.prefix / "share/ws/releases").iterdir()), [first_alias])
        self.assertEqual(list((self.prefix / "share/ws/.builds").iterdir()), [first])

    def test_modified_installed_files_or_launcher_are_not_silently_replaced(self):
        release = self.install()
        library = release / ("lib/libwsio." + self.suffix)
        original = library.read_bytes()
        library.write_bytes(b"modified")
        with self.assertRaisesRegex(ValueError, "contents are modified"):
            self.install()
        library.write_bytes(original)
        launcher = self.prefix / "share/ws/launcher"
        launcher.chmod(0o644)
        with self.assertRaisesRegex(ValueError, "permissions are modified"):
            self.install()
        launcher.chmod(0o755)
        launcher.write_text("#!/bin/sh\necho user script\n")
        with self.assertRaisesRegex(ValueError, "unrelated WS launcher"):
            self.install()

    def test_library_program_headers_and_release_names_are_validated(self):
        data = bytearray(native("linux-x86_64", library=True))
        data.extend(b"\0" * 56)
        struct.pack_into("<Q", data, 32, 64)
        struct.pack_into("<HH", data, 54, 56, 1)
        struct.pack_into("<I", data, 64, 3)  # PT_INTERP marks an executable.
        with self.assertRaisesRegex(ValueError, "executable"):
            installer.native_platform(bytes(data), library=True)
        self.assertEqual(installer.native_platform(bytes(data), library=False), "linux-x86_64")
        release = self.install()
        manifest_file = release / installer.RELEASE_MANIFEST
        manifest = json.loads(manifest_file.read_text())
        manifest["ws_version"] = "9.9.9"
        identity = {key: manifest[key] for key in ("ws_version", "platform", "files", "links")}
        manifest["package_digest"] = installer.sha(installer.encoded(identity))
        manifest_file.write_bytes(installer.encoded(manifest))
        with self.assertRaisesRegex(ValueError, "name does not match"):
            installer.validate_release(release)

    def test_launcher_preserves_cwd_and_arguments_and_execs_the_physical_release(self):
        data_root = self.prefix / "share/ws"
        first = data_root / "releases/first"
        self.write(first / "bin/ws", "#!/bin/sh\nexec " + shlex.quote(sys.executable) + " -c 'import json,os,sys; print(json.dumps([os.getcwd(),sys.argv[1:]]))' \"$0\" \"$@\"\n")
        (first / "bin/ws").chmod(0o755)
        (data_root / "current").symlink_to("releases/first")
        launcher = data_root / "launcher"
        self.write(launcher, installer.launcher_content(data_root))
        launcher.chmod(0o755)
        self.prefix.joinpath("bin").mkdir(parents=True)
        (self.prefix / "bin/ws").symlink_to(installer.COMMAND_TARGET)
        cwd = self.directory / "unrelated cwd"
        cwd.mkdir()
        arguments = ["", "file with spaces.ws", "--literal=$PATH", "a'b", "line\nbreak"]
        result = subprocess.run([str(self.prefix / "bin/ws"), *arguments], cwd=cwd, capture_output=True, text=True, check=True)
        working, actual = json.loads(result.stdout)
        self.assertEqual(working, str(cwd))
        self.assertEqual(actual, [str(first / "bin/ws"), *arguments])

    def test_real_version_output_must_match_all_embedded_identities(self):
        self.versions.stop()
        stdout = "ws " + self.version + "\nVMBuildID=" + self.info["vm_build_id"] + "\nLanguageVersion=" + self.version + "\nLanguageCompilerBuildID=" + self.compiler["build_id"] + "\n"
        with patch.object(installer.subprocess, "run", return_value=SimpleNamespace(returncode=0, stdout=stdout)):
            installer.program_versions(self.binary, self.version, self.info, self.compiler)
        for output in (stdout.replace("VMBuildID=", "WrongVMField="), stdout.replace(self.version, "9.9.9"), stdout + "VMBuildID=duplicate\n"):
            with self.subTest(output=output), patch.object(installer.subprocess, "run", return_value=SimpleNamespace(returncode=0, stdout=output)):
                with self.assertRaises(ValueError):
                    installer.program_versions(self.binary, self.version, self.info, self.compiler)


if __name__ == "__main__":
    unittest.main()
