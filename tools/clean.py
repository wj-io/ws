#!/usr/bin/env python3
"""Remove a generated build subtree, never the workspace or a source tree."""
from pathlib import Path
import shutil
import sys

root = Path(__file__).resolve().parent.parent
target = (root / sys.argv[1]).resolve()
if root not in target.parents or target == root or target.parts[len(root.parts)] != "build":
    raise SystemExit("clean only permits build/ or a subtree of build/")
shutil.rmtree(target, ignore_errors=True)
