#!/usr/bin/env python3
"""Run the production/test loading examples and check their expected results."""
from __future__ import annotations

import argparse
from pathlib import Path
import subprocess


ROOT = Path(__file__).resolve().parents[2]
EXAMPLE = "examples/test_loading"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, default=ROOT / "build/bin/ws")
    args = parser.parse_args()
    binary = args.binary.resolve()
    if not binary.is_file():
        parser.error(f"ws binary not found: {binary}; run make first")

    scenarios = [
        ("生产 require 拒绝测试代码", [f"{EXAMPLE}/runtime.lua"], 0,
         ["PRODUCTION_GUARDS_OK", "TEST_SOURCE_FORBIDDEN", "TEST_MODE_REQUIRED"]),
        ("生产入口拒绝测试文件", [f"{EXAMPLE}/bad_entry.lua"], 1,
         ["TEST_SOURCE_FORBIDDEN"]),
        ("启动配置拒绝测试文件", [f"{EXAMPLE}/support/startup_test.lua"], 1,
         ["TEST_SOURCE_FORBIDDEN"]),
        ("启动配置拒绝 ws.test", [f"{EXAMPLE}/bad_config_import.lua"], 1,
         ["TEST_MODE_REQUIRED"]),
        ("配置标准加载器与缓存检查", [f"{EXAMPLE}/config_helpers.lua"], 0,
         ["CONFIG_GUARDS_OK", "PRODUCTION_GUARDS_OK"]),
        ("测试执行器允许同一测试文件", ["test", "--config", f"{EXAMPLE}/ws.test.lua"], 0,
         ["2 passed, 0 failed", "测试模式允许测试助手"]),
        ("基准执行器允许测试助手", ["bench", "--config", f"{EXAMPLE}/ws.test.lua"], 0,
         ["1 passed, 0 failed", "读取测试助手"]),
    ]
    failed = 0
    for label, arguments, expected, markers in scenarios:
        result = subprocess.run([str(binary), *arguments], cwd=ROOT,
                                capture_output=True, text=True, timeout=15, check=False)
        output = result.stdout + result.stderr
        passed = (result.returncode == expected and all(marker in output for marker in markers)
                  and "FORBIDDEN_" not in output)
        print(f"{'PASS' if passed else 'FAIL'}  {label} (exit={result.returncode}, expected={expected})")
        if not passed:
            print(output)
            failed += 1
    print(f"{len(scenarios) - failed}/{len(scenarios)} examples passed")
    return 1 if failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
