# LibYAML baseline

`yaml-0.2.5.tar.gz` is the official archive from
<https://pyyaml.org/download/libyaml/yaml-0.2.5.tar.gz>.
`0.2.5/` preserves the selected upstream source/header, license, release notes,
and parser example files byte-for-byte. `upstream.lock` records every selected
file and archive SHA-256.

The original commit patch
[`51843fe48257c6b7b6e70cdec1db634f64a40818`](https://github.com/yaml/libyaml/commit/51843fe48257c6b7b6e70cdec1db634f64a40818)
adds an upstream parser nesting limit. `tools/prepare_yaml.py` applies it only
to `build/yaml/`, leaving this baseline unchanged. The ws configuration wrapper
also limits its own AST depth to 32 and its input/expanded data sizes.

LibYAML is statically linked into `ws`; deployment does not need a system
LibYAML installation. See `0.2.5/License` for the upstream MIT license.
