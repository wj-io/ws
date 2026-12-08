# 注册与来源元数据

## extensions/ws-language/UPSTREAM.json

````text
{
  "repository": "https://github.com/teal-language/vscode-teal",
  "commit": "585ee8a44539e8fe2d63314b7cfcc15c6512a69e",
  "files": { "syntaxes/teal.tmLanguage.json": "syntaxes/ws.tmLanguage.json", "LICENSE": "LICENSE.teal" },
  "changes": "Grammar name/scope changed to WS/source.ws; added anchored --ws:gen directive and EmmyLua-style documentation comment rules. Other token scopes retain upstream names.",
  "mechanism_reference": "README.md describes workspace-root tl check invocation; WS uses its own structured ws check protocol and does not depend on tl or the Teal language server."
}

````

## extensions/ws-language/package.json

````text
{
  "name": "ws-language",
  "displayName": "WS Language",
  "description": "WS source navigation, EmmyLua-style documentation, compiler diagnostics and multi-process debugging.",
  "version": "0.6.0-dev",
  "publisher": "ws-framework",
  "license": "UNLICENSED",
  "private": true,
  "engines": {
    "vscode": "^1.85.0"
  },
  "categories": [
    "Programming Languages",
    "Linters",
    "Snippets",
    "Debuggers"
  ],
  "main": "./extension.js",
  "extensionKind": [
    "workspace"
  ],
  "activationEvents": [
    "onLanguage:ws",
    "workspaceContains:**/*.ws",
    "workspaceContains:**/*.wd",
    "onDebug:ws",
    "onCommand:wsLanguage.startDebugListener",
    "onCommand:wsLanguage.stopDebugListener",
    "onCommand:wsLanguage.defaultExecutable"
  ],
  "capabilities": {
    "untrustedWorkspaces": {
      "supported": false
    },
    "virtualWorkspaces": false
  },
  "contributes": {
    "languages": [
      {
        "id": "ws",
        "aliases": [
          "WS",
          "ws"
        ],
        "extensions": [
          ".ws",
          ".wd"
        ],
        "configuration": "./language-configuration.json"
      }
    ],
    "grammars": [
      {
        "language": "ws",
        "scopeName": "source.ws",
        "path": "./syntaxes/ws.tmLanguage.json"
      }
    ],
    "snippets": [
      {
        "language": "ws",
        "path": "./snippets.json"
      }
    ],
    "commands": [
      {
        "command": "wsLanguage.check",
        "title": "WS: Check Current File"
      },
      {
        "command": "wsLanguage.build",
        "title": "WS: Build Project"
      },
      {
        "command": "wsLanguage.defaultExecutable",
        "title": "WS: Resolve Workspace Executable"
      },
      {
        "command": "wsLanguage.startDebugListener",
        "title": "WS: Start Debug Listener"
      },
      {
        "command": "wsLanguage.stopDebugListener",
        "title": "WS: Stop Debug Listener"
      },
      {
        "command": "wsLanguage.runCurrentGenerator",
        "title": "WS: Run Current Generator"
      },
      {
        "command": "wsLanguage.runGenerator",
        "title": "WS: Select and Run Generator"
      },
      {
        "command": "wsLanguage.stopGenerator",
        "title": "WS: Stop Generation"
      }
    ],
    "configuration": {
      "title": "WS Language",
      "properties": {
        "wsLanguage.compilerPath": {
          "type": "string",
          "default": "ws",
          "scope": "machine-overridable",
          "description": "WS executable name on PATH, or absolute/workspace-relative executable path. Used for compilation and default debug launch. Arguments are never interpreted by a shell."
        },
        "wsLanguage.debugSocketPath": {
          "type": "string",
          "default": "",
          "scope": "machine-overridable",
          "description": "Absolute local Unix socket path, at most 103 UTF-8 bytes. Empty honors wsLuaDebug.socketPath, then reuses this host's listener or the default ws-lua-debug UID path. Shared with the optional Lua compatibility extension; stop before changing it."
        },
        "wsLanguage.buildOutput": {
          "type": "string",
          "default": "",
          "description": "Build output directory. Empty uses the compiler default .ws-build inside the project; relative paths resolve from projectRoot."
        },
        "wsLanguage.profile": {
          "type": "string",
          "enum": [
            "server",
            "test",
            "script"
          ],
          "default": "server",
          "description": "Compiler profile. test passes --test; script passes --script for strict standalone scripts with typed I/O. Server stays the default. *.gen.ws checks use --gen unless script is explicitly selected."
        },
        "wsLanguage.generatorTimeoutMs": {
          "type": "integer",
          "default": 30000,
          "minimum": 100,
          "maximum": 3600000,
          "description": "Per-generator execution wall-time budget in milliseconds. Only explicit WS generator commands execute tools; saving checks *.gen.ws with ws check --gen."
        },
        "wsLanguage.generatorMemoryMb": {
          "type": "integer",
          "default": 128,
          "minimum": 16,
          "maximum": 1024,
          "description": "Lua heap limit in MiB only for legacy automatic *.gen.ws scripts. It does not limit external directive command memory or total RSS; ws run commands have their own budgets."
        },
        "wsLanguage.projectRoot": {
          "type": "string",
          "default": "",
          "description": "Directory passed to ws --project. Empty uses the file's workspace folder; relative paths are resolved inside that folder."
        },
        "wsLanguage.checkOnSave": {
          "type": "boolean",
          "default": true,
          "description": "Check a saved local .ws implementation or .wd declaration using the WS compiler."
        },
        "wsLanguage.debounceMs": {
          "type": "integer",
          "default": 500,
          "minimum": 100,
          "maximum": 10000,
          "description": "Delay in milliseconds before automatic saved-file checks; rapid saves are coalesced."
        },
        "wsLanguage.timeoutMs": {
          "type": "integer",
          "default": 30000,
          "minimum": 1000,
          "maximum": 300000,
          "description": "Terminate compiler requests that exceed this duration in milliseconds."
        }
      }
    },
    "debuggers": [
      {
        "type": "ws",
        "label": "WS",
        "languages": [
          "ws"
        ],
        "configurationAttributes": {
          "launch": {
            "required": [
              "wsProgram"
            ],
            "properties": {
              "wsProgram": {
                "type": "string",
                "description": "Trusted WS runtime configuration file (.ws, or .lua for compatibility). Relative to the workspace folder."
              },
              "wsExecutable": {
                "type": "string",
                "description": "WS executable name or path. Defaults to wsLanguage.compilerPath. An explicit relative path resolves from cwd; no shell expansion."
              },
              "cwd": {
                "type": "string",
                "description": "Child process working directory. Defaults to the wsProgram directory; relative paths resolve from the workspace folder."
              },
              "project": {
                "type": "string",
                "description": "Optional business compiler source root, relative to the workspace folder. Supplying it enables prebuild by default. It does not replace wsProgram or modify runtime configuration."
              },
              "buildBeforeLaunch": {
                "type": "boolean",
                "description": "Build business sources before starting. Defaults to true when project is supplied, otherwise false. Explicit true without project uses wsLanguage.projectRoot or the workspace root."
              },
              "buildOutput": {
                "type": "string",
                "description": "Prebuild output root, relative to project. Defaults to wsLanguage.buildOutput or the compiler's project/.ws-build. The runtime configuration source_root must point at this output's current directory."
              }
            }
          },
          "attach": {
            "properties": {},
            "description": "Start the shared listener. Each independent ws --debug-connect process creates its own attach session."
          }
        },
        "configurationSnippets": [
          {
            "label": "WS: Launch runtime",
            "description": "Launch a WS runtime configuration and own its process.",
            "body": {
              "type": "ws",
              "request": "launch",
              "name": "WS: Launch",
              "wsProgram": "${workspaceFolder}/runtime.ws",
              "wsExecutable": "${command:wsLanguage.defaultExecutable}",
              "buildBeforeLaunch": false
            }
          },
          {
            "label": "WS: Accept multiple processes",
            "description": "Start the local listener; processes connect from their terminals.",
            "body": {
              "type": "ws",
              "request": "attach",
              "name": "WS: Listen for processes"
            }
          }
        ]
      }
    ]
  },
  "scripts": {
    "test": "node --test ../../tests/test_ws_language_vscode.js"
  }
}

````

