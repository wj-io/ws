#!/usr/bin/env python3
"""Remove known generated outputs without following links or deleting sources."""
from __future__ import annotations

import argparse
from pathlib import Path
import shutil
import stat

ROOT = Path(__file__).resolve().parents[1]
WS_CACHES = {".ws-build", ".ws-test", ".ws-gen", ".ws-run"}
SKIP = {".git", "vendor", "node_modules", "venv", "env"}


def _path(path, root):
    supplied = Path(path)
    if ".." in supplied.parts:
        raise ValueError("clean refuses parent traversal")
    target = root / supplied
    try:
        relative = target.relative_to(root)
    except ValueError as error:
        raise ValueError("clean target is outside the workspace") from error
    if not relative.parts:
        raise ValueError("clean refuses the workspace root")
    current = root
    for part in relative.parts[:-1]:
        current /= part
        if current.is_symlink():
            raise ValueError("clean refuses a symlink ancestor: " + str(current))
        if current.exists() and not current.is_dir():
            raise ValueError("clean ancestor is not a directory: " + str(current))
    return target


def _tree(path):
    if path.exists() and not path.is_symlink() and not path.is_dir():
        raise ValueError("clean target is not a generated directory: " + str(path))


def _owned_cache(path):
    if path.is_symlink() or not path.is_dir():
        return False
    marker = path / ".ws-build-root"
    try:
        metadata = marker.lstat()
    except FileNotFoundError:
        return False
    project = path.parent.parent if path.parent.name == ".ws-restart" else path.parent
    expected = ("WS-BUILD-ROOT 1\n" + str(project) + "\n").encode("utf-8")
    if not stat.S_ISREG(metadata.st_mode) or metadata.st_size != len(expected):
        return False
    with marker.open("rb") as source:
        return source.read(len(expected) + 1) == expected


def _remove(path, removed):
    try:
        metadata = path.lstat()
    except FileNotFoundError:
        return
    if stat.S_ISDIR(metadata.st_mode):
        shutil.rmtree(path)
    else:
        # A selected root link is removed as a link, never resolved to its target.
        path.unlink()
    removed.append(path)


def clean_build(path, root=ROOT):
    """Remove exactly one path inside ROOT/build; missing outputs are harmless."""
    root = Path(root).resolve()
    target = _path(path, root)
    if target.relative_to(root).parts[0] != "build":
        raise ValueError("clean only permits build/ or a subtree of build/")
    _tree(target)
    removed = []
    _remove(target, removed)
    return removed


def clean_all(root=ROOT):
    """Remove registered output locations and owned caches across all platforms."""
    root = Path(root).resolve()
    trees = [root / "build"]
    clib = root / "clib"
    if not clib.is_symlink() and clib.is_dir():
        for library in sorted(clib.iterdir()):
            if library.is_symlink() or not library.is_dir():
                continue
            trees.extend(path for path in sorted(library.iterdir())
                         if (path.name == "build" or path.name.startswith("build-"))
                         and (path.is_symlink() or path.is_dir()))
    tree_set = set(trees)
    caches, python_files, python_dirs, restart_dirs = [], [], [], []

    def scan(directory):
        for item in sorted(directory.iterdir()):
            if item in tree_set or item.is_symlink() or not item.is_dir():
                continue
            if item.name in WS_CACHES:
                if _owned_cache(item):
                    caches.append(item)
                continue
            if item.name == ".ws-restart":
                owned = [child for child in sorted(item.iterdir()) if _owned_cache(child)]
                if owned:
                    caches.extend(owned)
                    restart_dirs.append(item)
                continue
            if item.name == "__pycache__":
                python_dirs.append(item)
                python_files.extend(child for child in sorted(item.iterdir())
                                    if child.suffix == ".pyc" and
                                    (child.is_symlink() or child.is_file()))
                continue
            if item.name not in SKIP and not item.name.startswith("."):
                scan(item)

    scan(root)
    # Check the whole plan before deleting anything. SDK, stubs, HTML and
    # arbitrary --out/--report-dir paths are never inferred from gitignore.
    for path in trees + caches + python_files + python_dirs + restart_dirs:
        _path(path, root)
    for path in trees + caches:
        _tree(path)
    for path in caches:
        if not _owned_cache(path):
            raise ValueError("WS cache ownership changed: " + str(path))
    removed = []
    for path in trees + caches + python_files:
        _path(path, root)
        _remove(path, removed)
    for directory in python_dirs:
        _path(directory, root)
        try:
            empty = not any(directory.iterdir())
        except FileNotFoundError:
            continue
        if empty:
            directory.rmdir()
            removed.append(directory)
    for directory in restart_dirs:
        _path(directory, root)
        if not any(directory.iterdir()):
            directory.rmdir()
            removed.append(directory)
    return removed


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", nargs="?", help="clean exactly this build/ subtree")
    parser.add_argument("--all", action="store_true", help="clean all known generated outputs")
    args = parser.parse_args(argv)
    if args.all == (args.build is not None):
        parser.error("choose --all or a build directory")
    try:
        removed = clean_all() if args.all else clean_build(args.build)
    except (OSError, ValueError) as error:
        parser.exit(1, "WS clean failed: " + str(error) + "\n")
    print("WS clean: removed " + str(len(removed)) + " generated paths")


if __name__ == "__main__":
    main()
