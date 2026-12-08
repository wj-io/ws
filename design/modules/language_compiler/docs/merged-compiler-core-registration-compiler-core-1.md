# 注册与来源元数据

## src/compiler/core/ORIGIN.json

````text
{
  "schema_version": 1,
  "compiler_core": "ws",
  "core_version": "1.0.0",
  "upstream": {
    "repository": "https://github.com/teal-language/tl",
    "commit": "28b9e8148adf3aaec029c753c96034adcfd86c6b",
    "version": "0.25.0-alpha+dev"
  },
  "files": {
    "LICENSE": {
      "upstream_path": "LICENSE",
      "upstream_sha256": "fd7197574a01768847524cdec0c80bdc3b48c22b2057c854adab6b385b3ee69f"
    },
    "api/v1.lua": {
      "upstream_path": "teal/api/v1.lua",
      "upstream_sha256": "c3acc0667a793e77dd2218b35e0ea5ce674c371edfd579cfae7e93e348ee4a8a"
    },
    "api/v2.lua": {
      "upstream_path": "teal/api/v2.lua",
      "upstream_sha256": "fdf54913cf9691837647fdb72c6ddf697ddf38df66ad866d43a8ccbbfda138e9"
    },
    "ast.lua": {
      "upstream_path": "teal/ast.lua",
      "upstream_sha256": "51746b034f0fcce8b42e485056ccbfe47c50695a215c240b9719e4106ef352d4"
    },
    "attributes.lua": {
      "upstream_path": "teal/attributes.lua",
      "upstream_sha256": "175b80ba13215bcc0e8d0cb654f013f0a4a02f5e99e3e4f009ebd3ba2c4959df"
    },
    "block.lua": {
      "upstream_path": "teal/block.lua",
      "upstream_sha256": "6c17983ded1656a612ff3ef0131f85ea90568aa5fbeb82aa6f9339c740223819"
    },
    "check/check.lua": {
      "upstream_path": "teal/check/check.lua",
      "upstream_sha256": "4e70531c596cdf5489d160ac8e74e8f0259507a6a7af2a4430f72a182f03609b"
    },
    "check/context.lua": {
      "upstream_path": "teal/check/context.lua",
      "upstream_sha256": "efb07b268c16ae611d23581e5972a6e9a3e44b9af45773fa0cc22c0882c1b370"
    },
    "check/node_checker.lua": {
      "upstream_path": "teal/check/node_checker.lua",
      "upstream_sha256": "3e11debd3ddd7da7bad11dcc89077dfec98a10989aa079700a1178969a5f26b1"
    },
    "check/relations.lua": {
      "upstream_path": "teal/check/relations.lua",
      "upstream_sha256": "c48f1390bb65f88980186e8d7fcd6b7f75c064f40914c7d1ceea44a806874d88"
    },
    "check/require_file.lua": {
      "upstream_path": "teal/check/require_file.lua",
      "upstream_sha256": "152a420c269f248322feaa876407827314f14923df599afaa26eff43bb3701c5"
    },
    "check/special_functions.lua": {
      "upstream_path": "teal/check/special_functions.lua",
      "upstream_sha256": "1728314376c95af8841283a612710a1d3e1670833512ce37bcfca3fa00b12fe7"
    },
    "check/type_checker.lua": {
      "upstream_path": "teal/check/type_checker.lua",
      "upstream_sha256": "0f6c41278be329d209bd1ec59d9f1c6c6c35d58e6a37adc315ef9ab1c0171001"
    },
    "check/visitors.lua": {
      "upstream_path": "teal/check/visitors.lua",
      "upstream_sha256": "300028471897f0ca54140828f0e0f740f7c39a4454081f615773cae52943912a"
    },
    "debug.lua": {
      "upstream_path": "teal/debug.lua",
      "upstream_sha256": "9350f341993595881e25c442d542061582de835a5770d59dc34ae31ed22ea6df"
    },
    "default/prelude.wd": {
      "upstream_path": "teal/default/prelude.d.tl",
      "upstream_sha256": "19ed55065acf34c2da28b43b6a61acb9ebcaec0ed16e50d1d9d8d2a9a0ab8a85"
    },
    "default/stdlib.wd": {
      "upstream_path": "teal/default/stdlib.d.tl",
      "upstream_sha256": "214353ac25600bec1675ba9d04a14d9633bac2e73a2137391616ef29110554e1"
    },
    "environment.lua": {
      "upstream_path": "teal/environment.lua",
      "upstream_sha256": "72b0d87911d9b7700136d5341fd1a183d59d09fc2f7aafb800f5ba4c697a3725"
    },
    "errors.lua": {
      "upstream_path": "teal/errors.lua",
      "upstream_sha256": "4edc61925da181feb8fa40d2ae7095a0d045618e31b678eab364811464dba035"
    },
    "facts.lua": {
      "upstream_path": "teal/facts.lua",
      "upstream_sha256": "f95861fdf1bedf3c2ec5dbd454eda4938ddac0874e8755b5e8d03e3a20a64b1e"
    },
    "gen/lua_compat.lua": {
      "upstream_path": "teal/gen/lua_compat.lua",
      "upstream_sha256": "a750f9b120c663c80e3abeeafedd2ccef6f0d65c93c1e5229f8f52f45117d651"
    },
    "gen/lua_generator.lua": {
      "upstream_path": "teal/gen/lua_generator.lua",
      "upstream_sha256": "33807cfb6674a04587e3c9e9e6b1be9ace1efcbef546adb91453b177c8c7e5e4"
    },
    "gen/targets.lua": {
      "upstream_path": "teal/gen/targets.lua",
      "upstream_sha256": "c6d268495df99409b509d8a7a1832bc2e8d04941fd3af2cbd5ed71e1e39a3161"
    },
    "init.lua": {
      "upstream_path": "teal/init.lua",
      "upstream_sha256": "ee1cabf71966296f7e94bd4fdc32103ccdf511f10c980e4b839fdf1e968e3cd9"
    },
    "input.lua": {
      "upstream_path": "teal/input.lua",
      "upstream_sha256": "dd4f3ff646add931732fe35274160faac7026f257b38bd59307780e324cbef18"
    },
    "lexer.lua": {
      "upstream_path": "teal/lexer.lua",
      "upstream_sha256": "eb2f82a2eb6e6472be7f782d73f3113b789cda7326a95176300da7a8e9bc19fa"
    },
    "loader.lua": {
      "upstream_path": "teal/loader.lua",
      "upstream_sha256": "5246b53bc96eefd453f1fad5709997209fda4354260f4dfb7f5f715831be5ac6"
    },
    "macro_eval.lua": {
      "upstream_path": "teal/macro_eval.lua",
      "upstream_sha256": "157846cea82b2425d0f2abbdb8f6abe47ac9e55209c06727de5124cacbfddb49"
    },
    "macroexps.lua": {
      "upstream_path": "teal/macroexps.lua",
      "upstream_sha256": "d7514cd7059edb0ec24345184bc8a6fe15f4ce7e084fe452b4e967ec6eef988f"
    },
    "metamethods.lua": {
      "upstream_path": "teal/metamethods.lua",
      "upstream_sha256": "8df87fc752dbdbd6ff3c7b483a7446c332ee9823b56ae16fa7ccf5a82ea9a5ee"
    },
    "package_loader.lua": {
      "upstream_path": "teal/package_loader.lua",
      "upstream_sha256": "9c259e6109b67e6eda81383b8450f544c06cea37b7a1e402d43ed1e330404926"
    },
    "parser.lua": {
      "upstream_path": "teal/parser.lua",
      "upstream_sha256": "a0f970cbf8397173bb4208280f582e1e319d00b65ae8854a109a2f98947df33a"
    },
    "precompiled/default_env.lua": {
      "upstream_path": "teal/precompiled/default_env.lua",
      "upstream_sha256": "f8cfa15d8eb1a0bf795d27ce60902c908d554a253444ae78826153314b5f8755"
    },
    "reader.lua": {
      "upstream_path": "teal/reader.lua",
      "upstream_sha256": "047ce304b7f735ae3d946b1cbe7d7c07a72b65f873f0fc9800d13e08c021150a"
    },
    "reader_api.lua": {
      "upstream_path": "teal/reader_api.lua",
      "upstream_sha256": "18e6f3dd284b440ed00d8bbbcd45bed0e0ba3688db189ab2300bd1c2b2ce2a9e"
    },
    "traversal.lua": {
      "upstream_path": "teal/traversal.lua",
      "upstream_sha256": "5251b8578f9256c7339c7a3ad0ba99ed47bc4a634a7112551a4fe3f210c7657e"
    },
    "type_errors.lua": {
      "upstream_path": "teal/type_errors.lua",
      "upstream_sha256": "fd2d57e880155cd39bf955a2d5d5a9543270afb462b19ac9786337bf5ad6f9aa"
    },
    "type_reporter.lua": {
      "upstream_path": "teal/type_reporter.lua",
      "upstream_sha256": "85a7d1f93b3a0340ff39c12deb23231e744771e6c84a6b2e03aeaf0196402c50"
    },
    "types.lua": {
      "upstream_path": "teal/types.lua",
      "upstream_sha256": "10209dbf7d63d610d8f4fb7a95a0241fe1d1dbf7524ade51ba114959aa9a42ab"
    },
    "util.lua": {
      "upstream_path": "teal/util.lua",
      "upstream_sha256": "acbe0bec1af405dc5b87eef2b1718c875bcc155fa709d337d3bd045e9d617237"
    },
    "variables.lua": {
      "upstream_path": "teal/variables.lua",
      "upstream_sha256": "d08d5db606fb0805adbff52118c61bfc08ec826a7e92eeaa8ca167b817eb4ace"
    }
  },
  "maintenance_tools": {
    "tools/build_ws_core_stdlib.lua": {
      "upstream_path": "precompiler.lua",
      "upstream_sha256": "1028f9bf987a750ce95070d123a44aa6f8ca475e949611a97c5b382aa4f3bb54"
    }
  }
}

````

## src/compiler/core/block.lua

````text
-- WS compiler core canonical source; provenance and MIT license: ORIGIN.json, LICENSE.
local errors = require("ws.compiler.core.errors")


local block = { Block = { ExpectedContext = {} } }


































































































































local BLOCK_INDEXES = {
   PRAGMA = {
      KEY = 1,
      VALUE = 2,
   },
   IF_BLOCK = {
      COND = 1,
      BODY = 2,
   },
   WHILE = {
      COND = 1,
      BODY = 2,
   },
   FORNUM = {
      VAR = 1,
      FROM = 2,
      TO = 3,
      STEP = 4,
      BODY = 5,
   },
   FORIN = {
      VARS = 1,
      EXPS = 2,
      BODY = 3,
   },
   REPEAT = {
      BODY = 1,
      COND = 2,
   },
   DO = {
      BODY = 1,
   },
   GOTO = {
      LABEL = 1,
   },
   LABEL = {
      NAME = 1,
   },
   RETURN = {
      EXPS = 1,
   },
   FUNCTION = {
      TYPEARGS = 2,
      ARGS = 3,
      RETS = 4,
      BODY = 5,
   },
   LOCAL_FUNCTION = {
      NAME = 1,
      TYPEARGS = 2,
      ARGS = 3,
      RETS = 4,
      BODY = 5,
   },
   GLOBAL_FUNCTION = {
      NAME = 1,
      TYPEARGS = 2,
      ARGS = 3,
      RETS = 4,
      BODY = 5,
   },
   RECORD_FUNCTION = {
      OWNER = 1,
      NAME = 2,
      TYPEARGS = 3,
      ARGS = 4,
      RETS = 5,
      BODY = 6,
   },
   LOCAL_MACRO = {
      NAME = 1,
      TYPEARGS = 2,
      ARGS = 3,
      RETS = 4,
      BODY = 5,
   },
   LOCAL_MACROEXP = {
      NAME = 1,
      EXP = 2,
   },
   LOCAL_DECLARATION = {
      VARS = 1,
      DECL = 2,
      EXPS = 3,
   },
   GLOBAL_DECLARATION = {
      VARS = 1,
      DECL = 2,
      EXPS = 3,
   },
   LOCAL_TYPE = {
      VAR = 1,
      VALUE = 2,
   },
   GLOBAL_TYPE = {
      VAR = 1,
      VALUE = 2,
   },
   ASSIGNMENT = {
      VARS = 1,
      EXPS = 3,
   },
   VARIABLE = {
      ANNOTATION = 1,
   },
   ARGUMENT = {
      TYPE = 1,
   },
   LITERAL_TABLE_ITEM = {
      KEY = 1,
      VALUE = 2,
      TYPED_VALUE = 3,
   },
   OP = {
      E1 = 1,
      E2 = 2,
   },
   PAREN = {
      EXP = 1,
   },
   MACRO_QUOTE = {
      BLOCK = 1,
   },
   MACRO_VAR = {
      NAME = 1,
   },
   MACRO_INVOCATION = {
      MACRO = 1,
      ARGS = 2,
   },
   CAST = {
      TYPE = 1,
   },
   NEWTYPE = {
      TYPEDECL = 1,
   },
   TYPEDECL = {
      TYPE = 1,
   },
   FUNCTION_TYPE = {
      ARGS = 1,
      RETS = 2,
      MACROEXP = 4,
   },
   MACROEXP = {
      ARGS = 1,
      RETS = 2,
      EXP = 3,
   },
   RECORD = {
      ARRAY_TYPE = 1,
      INTERFACES = 2,
      FIELDS = 3,
      META_FIELDS = 4,
      WHERE_CLAUSE = 5,
   },
   INTERFACE = {
      ARRAY_TYPE = 1,
      INTERFACES = 2,
      FIELDS = 3,
   },
   RECORD_BODY = {
      FIELDS = 1,
      META_FIELDS = 2,
   },
   RECORD_FIELD = {
      NAME = 1,
      TYPE = 2,
      VAL = 3,
      METHOD = 4,
      DEFAULT_VAL = 5,
   },
   ARGUMENT_TYPE = {
      NAME = 1,
      TYPE = 2,
      VARARG = 3,
      OPTIONAL = 4,
   },
   TYPEARG = {
      NAME = 1,
      CONSTRAINT = 2,
   },
   GENERIC_TYPE = {
      TYPEARGS = 1,
      BASE = 2,
   },
   NOMINAL_TYPE = {
      NAME = 1,
   },
   ARRAY_TYPE = {
      ELEMENT = 1,
   },
   MAP_TYPE = {
      KEYS = 1,
      VALUES = 2,
   },
}

local BLOCK_KINDS = {
   ["nil"] = true,
   ["string"] = true,
   ["number"] = true,
   ["integer"] = true,
   ["boolean"] = true,
   ["literal_table"] = true,
   ["literal_table_item"] = true,
   ["function"] = true,
   ["expression_list"] = true,
   ["if"] = true,
   ["if_block"] = true,
   ["while"] = true,
   ["fornum"] = true,
   ["forin"] = true,
   ["goto"] = true,
   ["label"] = true,
   ["repeat"] = true,
   ["do"] = true,
   ["break"] = true,
   ["return"] = true,
   ["newtype"] = true,
   ["argument"] = true,
   ["type_identifier"] = true,
   ["variable_list"] = true,
   ["statements"] = true,
   ["assignment"] = true,
   ["argument_list"] = true,
   ["local_function"] = true,
   ["global_function"] = true,
   ["local_type"] = true,
   ["global_type"] = true,
   ["record_function"] = true,
   ["local_declaration"] = true,
   ["global_declaration"] = true,
   ["identifier"] = true,
   ["cast"] = true,
   ["..."] = true,
   [":"] = true,
   [";"] = true,
   ["comment"] = true,
   ["hashbang"] = true,
   ["paren"] = true,
   ["macroexp"] = true,
   ["local_macroexp"] = true,
   ["local_macro"] = true,
   ["macro_quote"] = true,
   ["macro_var"] = true,
   ["macro_invocation"] = true,
   ["interface"] = true,
   ["pragma"] = true,
   ["error_block"] = true,
   ["userdata"] = true,

   ["op_not"] = true,
   ["op_len"] = true,
   ["op_unm"] = true,
   ["op_bnot"] = true,
   ["op_or"] = true,
   ["op_and"] = true,
   ["op_is"] = true,
   ["op_lt"] = true,
   ["op_gt"] = true,
   ["op_le"] = true,
   ["op_ge"] = true,
   ["op_ne"] = true,
   ["op_eq"] = true,
   ["op_bor"] = true,
   ["op_bxor"] = true,
   ["op_band"] = true,
   ["op_shl"] = true,
   ["op_shr"] = true,
   ["op_concat"] = true,
   ["op_add"] = true,
   ["op_sub"] = true,
   ["op_mul"] = true,
   ["op_div"] = true,
   ["op_idiv"] = true,
   ["op_mod"] = true,
   ["op_pow"] = true,
   ["op_as"] = true,
   ["op_funcall"] = true,
   ["op_index"] = true,
   ["op_dot"] = true,
   ["op_colon"] = true,

   ["typeargs"] = true,
   ["type_list"] = true,
   ["generic_type"] = true,
   ["typedecl"] = true,
   ["tuple_type"] = true,
   ["nominal_type"] = true,
   ["map_type"] = true,
   ["array_type"] = true,
   ["union_type"] = true,
   ["argument_type"] = true,
   ["interface_list"] = true,
   ["record_body"] = true,
   ["record_field"] = true,
   ["question"] = true,
}

block.BLOCK_INDEXES = BLOCK_INDEXES
block.BLOCK_KINDS = BLOCK_KINDS

return block

````

