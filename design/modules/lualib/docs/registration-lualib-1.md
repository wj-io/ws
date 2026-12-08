# 注册与来源元数据

## lualib/example/library.json

````text
{
  "format_version": 1,
  "id": "example",
  "build": {
    "sources": ["native.c"]
  },
  "exports": [
    {
      "name": "example.native",
      "kind": "c",
      "entry": "luaopen_example_native",
      "declaration": "native.wd"
    },
    {
      "name": "example.text",
      "kind": "ws",
      "source": "text.ws",
      "declaration": "text.wd"
    },
    {
      "name": "example.compat",
      "kind": "lua",
      "source": "compat.lua",
      "declaration": "compat.wd"
    }
  ]
}

````

