#!/usr/bin/env python3
"""Run isolated bounded-codec checks using the selected build's tool Lua."""
from __future__ import annotations

import argparse
import json
from pathlib import Path
import random
import subprocess
import unittest

from build_paths import default_build_dir

ROOT = Path(__file__).resolve().parents[1]
LUA = default_build_dir() / "tools/lua"


class JsonCodec(unittest.TestCase):
    def run_lua(self, arguments, source=None):
        result = subprocess.run(
            [str(LUA), *arguments], cwd=ROOT, input=source, text=True,
            encoding="utf-8", capture_output=True, timeout=30,
        )
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        return result.stdout

    def test_invalid_inputs_resources_and_callback_boundaries(self):
        self.assertIn("JSON_OK", self.run_lua(["tests/test_json.lua"]))

    def test_independent_python_json_round_trip(self):
        rng = random.Random(63016)
        alphabet = "abc中文é😀\0\n\t\\\""

        def value(depth=0):
            kind = rng.randrange(5 if depth >= 5 else 7)
            if kind == 0:
                return None
            if kind == 1:
                return bool(rng.randrange(2))
            if kind == 2:
                return rng.randrange(-(2**63), 2**63)
            if kind == 3:
                return rng.uniform(-1, 1) * 10.0 ** rng.randint(-290, 290)
            if kind == 4:
                return "".join(rng.choice(alphabet) for _ in range(rng.randrange(20)))
            if kind == 5:
                return [value(depth + 1) for _ in range(rng.randrange(6))]
            return {
                "".join(rng.choice(alphabet) for _ in range(rng.randrange(10))): value(depth + 1)
                for _ in range(rng.randrange(6))
            }

        cases = [None, False, [], {}, [None, False, [], {}], 2**63 - 1, -(2**63)]
        cases.extend(value() for _ in range(500))
        inputs = [json.dumps(case, ensure_ascii=bool(index % 2), allow_nan=False) for index, case in enumerate(cases)]
        output = self.run_lua(["-e", '''
local json = assert(loadfile("lualib/json/json.lua"))()
for line in io.lines() do io.write(json.encode(json.decode(line)), "\\n") end
'''], "\n".join(inputs) + "\n")
        lines = output.splitlines()
        self.assertEqual(len(lines), len(cases))
        for case, encoded in zip(cases, lines):
            with self.subTest(encoded=encoded[:100]):
                self.assertEqual(json.loads(encoded), case)

    def test_numeric_locale_does_not_change_json_grammar(self):
        output = self.run_lua(["-e", '''
local json = assert(loadfile("lualib/json/json.lua"))()
local saved = os.setlocale(nil, "numeric")
for _, locale in ipairs({"C", "de_DE.UTF-8", "fr_FR.UTF-8"}) do
   if os.setlocale(locale, "numeric") then
      assert(json.encode(1.25) == "1.25")
      assert(json.decode("1.25") == 1.25)
      assert(json.encode(1.25e100):match("^1%.25[eE]%+?100$"))
   end
end
os.setlocale(saved, "numeric")
print("LOCALE_OK")
'''])
        self.assertIn("LOCALE_OK", output)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--lua", type=Path, default=LUA, help="internal tools/lua interpreter")
    options, remaining = parser.parse_known_args()
    LUA = options.lua.resolve()
    unittest.main(argv=[__file__, *remaining])
