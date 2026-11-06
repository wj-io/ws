-- WS language 0.1: a snapshot-only adapter over the WS compiler core.
-- This module is loaded only by the compiler control VM, never a business VM.
-- Keep core-internal integration here; never install its runtime loader.
local core = require("ws.compiler.core")
local lexer = require("ws.compiler.core.lexer")
local parser = require("ws.compiler.core.parser")
local checker = require("ws.compiler.core.check.check")
local types = require("ws.compiler.core.types")
local compat = require("ws.compiler.core.gen.lua_compat")
local generator = require("ws.compiler.generator")
local directives = require("ws.compiler.directives")
local traversal = require("ws.compiler.core.traversal")

-- Production receives the captured release value from the bundle generator.
-- Direct source loading is for development and resolves VERSION beside this
-- source tree, independently of the caller's working directory. require may
-- pass a module name as its first argument; only the bundle's table is input.
local release_options = ...
local release_version = type(release_options) == "table" and release_options.release_version or nil
local function semantic_version(value)
   if type(value) ~= "string" or #value > 200 then return false end
   local function identifiers(text, prerelease)
      if text == "" or text:sub(1, 1) == "." or text:sub(-1) == "." or text:find("..", 1, true) then return false end
      for part in text:gmatch("[^.]+") do
         if not part:match("^[0-9A-Za-z-]+$") or
            (prerelease and part:match("^[0-9]+$") and #part > 1 and part:sub(1, 1) == "0") then return false end
      end
      return true
   end
   local main, build = value:match("^([^+]+)%+(.+)$")
   if value:find("+", 1, true) and (not build or not identifiers(build, false)) then return false end
   main = main or value
   local base, prerelease = main:match("^([^-]+)%-(.+)$")
   if main:find("-", 1, true) and (not prerelease or not identifiers(prerelease, true)) then return false end
   base = base or main
   local major, minor, patch = base:match("^([0-9]+)%.([0-9]+)%.([0-9]+)$")
   if not major then return false end
   for _, component in ipairs({major, minor, patch}) do
      if #component > 1 and component:sub(1, 1) == "0" then return false end
   end
   return true
end
if release_version == nil then
   local source = debug.getinfo(1, "S").source
   local directory = source:match("^@(.*[/\\])frontend%.lua$")
   assert(directory, "WS release version: source location is unavailable")
   local file, message = io.open(directory .. "../../VERSION", "rb")
   assert(file, "WS release version: " .. tostring(message))
   local text = file:read("a")
   file:close()
   release_version = text and text:gsub("\r\n", "\n"):gsub("\r", "\n"):gsub("\n$", "")
end
assert(semantic_version(release_version), "WS release version: VERSION must contain one semantic version")

local M = { version = release_version, language_version = release_version, profile = "ws-0.1", target = "5.5", compiler_core = "ws", core_version = core.version(), default_initialization = "primitive-zero-v1" }

local admin_token = {} -- never exposed by normal CLI/project compilation

local function sorted_keys(t)
   local keys = {}
   for k in pairs(t) do keys[#keys + 1] = k end
   table.sort(keys)
   return keys
end

local function copy(t)
   local c = {}
   for k, v in pairs(t) do c[k] = v end
   return c
end

local function valid_path(path)
   if type(path) ~= "string" or path == "" or path:find("[%z\1-\31\127\\]") or path:sub(1, 1) == "/" then return false end
   for part in (path .. "/"):gmatch("(.-)/") do
      if part == "" or part == "." or part == ".." then return false end
   end
   return true
end

local function dirname(path) return path:match("^(.*)/[^/]+$") or "" end
local function basename(path) return path:match("([^/]+)$") end
local function is_declaration(path) return path:match("%.wd$") ~= nil end
local function is_metadata(path) return basename(path) == "package.wd" end
local function is_source(path) return not is_metadata(path) and (path:match("%.ws$") ~= nil or is_declaration(path)) end
local function is_canonical_test(path) return path:match("%.test%.w[sd]$") ~= nil end
local function is_test(path) return is_canonical_test(path) or path:match("_test%.w[sd]$") ~= nil end
local function is_gen(path) return path:match("%.gen%.w[sd]$") ~= nil end
local function output_path(path) return path:gsub("%.ws$", ".lua") end
local function line_count(text) local _, n = text:gsub("\n", ""); return n + 1 end

-- Match the runtime's deliberately small package.wd grammar. No load/pcall is
-- used: metadata cannot run code in the compiler, including in failed builds.
local function package_declaration(source)
   local pos, bad = 1, false
   local function space()
      while true do
         local _, e = source:find("^[ \t\r\n]*", pos)
         pos = (e or (pos - 1)) + 1
         if source:sub(pos, pos + 1) ~= "--" then return end
         pos = pos + 2
         if source:sub(pos, pos) == "[" then bad = true; return end
         pos = (source:find("\n", pos, true) or (#source + 1))
      end
   end
   local function char(c)
      space()
      if source:sub(pos, pos) ~= c then return false end
      pos = pos + 1
      return true
   end
   local function word(w)
      space()
      if source:sub(pos, pos + #w - 1) ~= w or source:sub(pos + #w, pos + #w):match("[%w_]") then return false end
      pos = pos + #w
      return true
   end
   local function name()
      space()
      local quote = source:sub(pos, pos)
      if quote ~= '"' and quote ~= "'" then return nil end
      pos = pos + 1
      local finish = source:find(quote, pos, true)
      if not finish then return nil end
      local value = source:sub(pos, finish - 1)
      if value == "" or #value >= 256 or value:find("[%z\1-\32\\#/]" ) then return nil end
      pos = finish + 1
      return value
   end
   if not word("return") or not char("{") then return nil end
   local owner, public
   while true do
      if char("}") then break end
      space()
      local field = source:match("^([%a_][%w_]*)", pos)
      if not field or #field >= 64 then return nil end
      pos = pos + #field
      if not char("=") then return nil end
      if field == "module" and not owner then
         owner = name()
         if not owner then return nil end
      elseif field == "public" and not public then
         if not word("true") then return nil end
         public = true
      else return nil end
      if char("}") then break end
      if not char(",") and not char(";") then return nil end
   end
   char(";")
   space()
   if bad or pos <= #source or ((owner ~= nil) == (public ~= nil)) then return nil end
   return { owner = owner, public = not not public }
end

local function module_path(name)
   if type(name) ~= "string" or #name > 4000 or name:find("[%z\1-\32/\\:]") then return nil end
   local stem, role = name:match("^(.*)(%.test)$")
   if not stem then stem, role = name:match("^(.*)(%.gen)$") end
   local path = stem and (stem:gsub("%.", "/") .. role) or name:gsub("%.", "/")
   return valid_path(path) and path or nil
end

local function literal_name(token)
   if not token or token.kind ~= "string" then return nil end
   local text = token.tk
   local quote = text:sub(1, 1)
   if quote == "'" or quote == '"' then
      local name = text:sub(2, -2)
      -- Escaped/computed import names are intentionally outside the ws profile.
      if name:find("\\", 1, true) then return nil end
      return name
   end
   local opener = text:match("^%[=*%[")
   if opener then return text:sub(#opener + 1, -#opener - 1) end
end

local function has_errors(output)
   for _, d in ipairs(output.diagnostics) do if d.severity == "error" then return true end end
   return false
end

local source_tokens = {variable = true, identifier = true, argument = true,
   integer = true, number = true, string = true, boolean = true, ["nil"] = true, ["..."] = true}
local function capture_origins(ast, path)
   local function origin(node, token)
      return {file = path, line = node.y or 0, end_line = node.yend or node.y or 0,
         column = node.x or 1, end_column = node.xend or node.x or 1,
         token = token or false, multiline = node.kind == "string"}
   end
   traversal.traverse_nodes(nil, ast, {
      allow_missing_cbs = true,
      after = function(_, node) node._ws_origin = origin(node, source_tokens[node.kind]) end,
   }, {allow_missing_cbs = true, after = function(_, typ) typ._ws_origin = origin(typ, false) end})
end

local function mapped_bindings(ast, emitted)
   local bindings, stack = {}, {}
   local scopes = { ["function"] = true, local_function = true, global_function = true,
      record_function = true, fornum = true, forin = true, ["do"] = true,
      ["while"] = true, ["repeat"] = true, if_block = true }
   local visitor = {allow_missing_cbs = true, cbs = {}}
   local function add(name, node, scope, kind)
      local own = emitted.node_ranges[node]
      local range = emitted.node_ranges[scope or ast]
      if not name or name == "..." or not own or not range then return end
      bindings[#bindings + 1] = {name = name, kind = kind,
         generated_start_line = own.first, generated_end_line = range.last,
         source_line = node._ws_origin and node._ws_origin.line or 0}
   end
   for kind in pairs(scopes) do
      visitor.cbs[kind] = {before = function(_, node) stack[#stack + 1] = node end}
   end
   visitor.after = function(_, node)
      if scopes[node.kind] then stack[#stack] = nil end
      local scope = stack[#stack] or ast
      if node.kind == "local_declaration" or node.kind == "global_declaration" then
         for _, var in ipairs(node.vars) do add(var.tk, var, scope, node._ws_origin and "source" or "compiler") end
      elseif node.kind == "argument" then add(node.name and node.name.tk or node.tk, node, scope, "source")
      elseif node.kind == "local_function" then add(node.name.tk, node, scope, "source")
      elseif node.kind == "fornum" then
         add(node.var.tk, node, node, "source")
         if node.fornum_modifies_control_var then add(node.var.tk, node, node, "compiler") end
      elseif node.kind == "forin" then
         for _, var in ipairs(node.vars) do add(var.tk, node, node, "source") end
         if node.forin_modifies_control_var and node.vars[1] then add(node.vars[1].tk, node, node, "compiler") end
      end
   end
   traversal.traverse_nodes(nil, ast, visitor, {allow_missing_cbs = true})
   table.sort(bindings, function(a, b)
      if a.generated_start_line ~= b.generated_start_line then return a.generated_start_line < b.generated_start_line end
      if a.generated_end_line ~= b.generated_end_line then return a.generated_end_line < b.generated_end_line end
      if a.name ~= b.name then return a.name < b.name end
      return a.kind < b.kind
   end)
   local unique, previous = {}, nil
   for _, binding in ipairs(bindings) do
      local key = table.concat({binding.name, binding.kind, binding.generated_start_line, binding.generated_end_line}, "\0")
      if key ~= previous then unique[#unique + 1] = binding; previous = key end
   end
   return unique
end

-- Resolve only aliases of primitive types. Unions, enums, generic variables,
-- records and native handles deliberately have no synthesized construction.
-- The checker resolves nominal aliases before this generation-only pass.
local function primitive_default(t)
   local seen = {}
   while t and not seen[t] do
      seen[t] = true
      if t.typename == "nominal" then t = t.resolved
      elseif t.typename == "typedecl" then t = t.def
      elseif t.typename == "integer" then return "integer", "0"
      elseif t.typename == "number" then return "number", "0.0"
      elseif t.typename == "boolean" then return "boolean", "false"
      elseif t.typename == "string" then return "string", '""'
      else return nil end
   end
end

local function initialize_primitives(ast)
   local visitor = {
      allow_missing_cbs = true,
      after = function(_, node)
         if (node.kind ~= "local_declaration" and node.kind ~= "global_declaration") or node.exps then return end
         local values, changed = {}, false
         for i, var in ipairs(node.vars) do
            local kind, text = primitive_default(node.decltuple and node.decltuple.tuple[i])
            if kind then changed = true end
            values[i] = {
               kind = kind or "nil", tk = text or "nil",
               f = var.f or node.f, x = var.x, y = var.y,
               xend = var.xend, yend = var.yend,
               _ws_origin = var._ws_origin,
            }
         end
         if changed or node.kind == "global_declaration" then
            values.kind, values.tk, values.f = "expression_list", "", node.f
            values.x, values.y, values.xend, values.yend = node.x, node.y, node.xend, node.yend
            node.exps = values
         end
      end,
   }
   traversal.traverse_nodes(nil, ast, visitor, {allow_missing_cbs = true})
end

function M.compile(input)
   local output = {
      ok = false, diagnostics = {}, outputs = {}, dependencies = {}, sources = {}, mappings = {},
      version = M.version, profile = M.profile, target = M.target,
      default_initialization = M.default_initialization,
      source_map_kind = "ws-source-map-v1", compiler_core = M.compiler_core, core_version = M.core_version,
   }
   local seen_diagnostics, seen_dependencies = {}, {}
   local function diagnostic(file, token, code, message, severity)
      local d = {
         file = file or "<project>", line = token and (token.y or token.line) or 1,
         column = token and (token.x or token.column) or 1,
         severity = severity or "error", code = code, message = message,
      }
      local key = table.concat({d.file, d.line, d.column, d.severity, d.code, d.message}, "\0")
      if not seen_diagnostics[key] then seen_diagnostics[key] = true; output.diagnostics[#output.diagnostics + 1] = d end
   end
   local function finish()
      table.sort(output.diagnostics, function(a, b)
         if a.file ~= b.file then return a.file < b.file end
         if a.line ~= b.line then return a.line < b.line end
         if a.column ~= b.column then return a.column < b.column end
         if a.severity ~= b.severity then return a.severity < b.severity end
         if a.code ~= b.code then return a.code < b.code end
         return a.message < b.message
      end)
      table.sort(output.dependencies, function(a, b)
         if a.from ~= b.from then return a.from < b.from end
         if a.to ~= b.to then return a.to < b.to end
         if a.name ~= b.name then return a.name < b.name end
         return tostring(a.type_only) < tostring(b.type_only)
      end)
      local unique_edges, previous = {}, nil
      for _, edge in ipairs(output.dependencies) do
         local key = table.concat({edge.from, edge.to, edge.name, tostring(edge.type_only)}, "\0")
         if key ~= previous then unique_edges[#unique_edges + 1] = edge; previous = key end
      end
      output.dependencies = unique_edges
      output.ok = not has_errors(output)
      if not output.ok then output.outputs, output.mappings = {}, {} end
      return output
   end
   if type(input) ~= "table" or type(input.files) ~= "table" or type(input.entries) ~= "table" or type(input.sdk) ~= "table" then
      diagnostic(nil, nil, "INVALID_COMPILER_INPUT", "files, entries and sdk must be tables")
      return finish()
   end
   if input.options ~= nil and type(input.options) ~= "table" then diagnostic(nil, nil, "INVALID_COMPILER_INPUT", "options must be a table"); return finish() end
   local admin_profile = input.__admin_token == admin_token
   local mode = input.mode or "production"
   local config_profile = input.options and input.options.profile == "config"
   local gen_profile = input.options and input.options.profile == "gen"
   local run_profile = input.options and input.options.profile == "run"
   local tool_profile = gen_profile or run_profile
   if input.options and input.options.profile and input.options.profile ~= "config" and input.options.profile ~= "business" and input.options.profile ~= "gen" and input.options.profile ~= "run" then
      diagnostic(nil, nil, "INVALID_COMPILER_PROFILE", "profile must be business, config, gen or run")
      return finish()
   end
   if admin_profile then output.profile = "ws-admin-dynamic-0.1" end
   if config_profile then output.profile = "ws-config-0.1" end
   if gen_profile then output.profile = "ws-gen-0.1" end
   if run_profile then output.profile = "ws-run-0.1" end
   if tool_profile and mode == "test" then diagnostic(nil,nil,"INVALID_COMPILER_PROFILE","tool and test profiles are mutually exclusive");return finish() end
   if mode ~= "production" and mode ~= "test" then
      diagnostic(nil, nil, "INVALID_COMPILER_MODE", "mode must be production or test")
      return finish()
   end
   if input.options and input.options.target and input.options.target ~= M.target then
      diagnostic(nil, nil, "UNSUPPORTED_LUA_TARGET", "ws language currently targets Lua 5.5 only")
      return finish()
   end
   local files, declarations, tokens, imports, graph, reachable, implementation_roots = {}, {}, {}, {}, {}, {}, {}
   for path, source in pairs(input.files) do
      if not valid_path(path) or path:sub(1, 5) == "@sdk/" or type(source) ~= "string" then
         diagnostic(type(path) == "string" and path or nil, nil, "INVALID_SOURCE_PATH", "snapshot keys must be relative paths and values must be source strings")
      elseif basename(path) == "package.lua" then
         diagnostic(path,nil,"PACKAGE_METADATA_RENAMED","rename package.lua directory metadata to package.wd")
      elseif is_metadata(path) then
         local declaration = package_declaration(source)
         if not declaration then
            diagnostic(path, nil, "INVALID_PACKAGE_DECLARATION", 'expected return { module = "name" } or return { public = true }')
         else
            declaration.directory = dirname(path)
            declaration.path = path
            declarations[declaration.directory] = declaration
            files[path] = source
         end
      elseif path:match("%.d%.ws$") then
         diagnostic(path, nil, "DECLARATION_EXTENSION_RENAMED", "the .d.ws declaration extension was renamed to .wd; rename this file before compiling")
      elseif is_source(path) then files[path] = source
      else diagnostic(path, nil, "UNSUPPORTED_SOURCE_KIND", "the ws compiler snapshot accepts .ws, .wd and package.wd only") end
   end
   for name, source in pairs(input.sdk) do
      if not module_path(name) or type(source) ~= "string" then diagnostic(nil, nil, "INVALID_SDK_MODULE", "SDK keys must be valid module names and values declaration strings") end
   end
   if has_errors(output) then return finish() end
   if run_profile and not declarations[""] then
      files["package.wd"] = "return { public = true }"
      declarations[""] = {public = true, directory = "", path = "package.wd"}
   end

   local function ownership(path)
      if path:sub(1, 5) == "@sdk/" then return { public = true, sdk = true, directory = "" } end
      local directory = dirname(path)
      while true do
         if declarations[directory] then return declarations[directory] end
         if directory == "" then return config_profile and {public = true, directory = ""} or nil end
         directory = dirname(directory)
      end
   end
   local native = { ["ws.module"] = true, ["ws.log"] = true, ["ws.conf"] = true, ["ws.shared"] = true,
      ["ws.net"] = true, ["ws.bytebuf"] = true, ["ws.wcp"] = true, ["ws.admin"] = true, ["ws.test"] = mode == "test" }
   -- Only the immutable build catalog can grant SDK declarations value-import
   -- authority. A project .wd remains type-only even with a matching name.
   local library_profiles = {}
   local active_profile = config_profile and "config" or gen_profile and "gen" or run_profile and "run" or mode == "test" and "test" or "server"
   if input.options and input.options.library_profile then
      local requested = input.options.library_profile
      if requested ~= "server" and requested ~= "test" and requested ~= "run" and requested ~= "gen" and requested ~= "config" then
         diagnostic(nil,nil,"INVALID_LIBRARY_PROFILE","invalid linked implementation profile"); return finish()
      end
      active_profile = requested
   end
   local framework_profiles = {}
   if input.framework ~= nil then
      -- Metadata only identifies factories already implemented in the host.
      -- New pure-C capabilities or WD files do not create Lua require APIs.
      native["ws.net"], native["ws.bytebuf"], native["ws.wcp"] = nil, nil, nil
      if type(input.framework) ~= "table" or input.framework.schema_version ~= 1 or type(input.framework.exports) ~= "table" then
         diagnostic(nil,nil,"INVALID_FRAMEWORK_CATALOG","trusted framework catalog requires schema_version 1 and exports")
         return finish()
      end
      local count = 0
      for _, binding in ipairs(input.framework.exports) do
         if type(binding) ~= "table" or (binding.name ~= "ws.net" and binding.name ~= "ws.bytebuf" and binding.name ~= "ws.wcp") or
            binding.provider_id ~= "wsio" or binding.adapter ~= "wsio-v1" or binding.kind ~= "host-adapter" or
            binding.descriptor_abi ~= 1 or binding.host_abi ~= 1 or type(binding.profiles) ~= "table" or
            framework_profiles[binding.name] ~= nil then
            diagnostic(nil,nil,"INVALID_FRAMEWORK_CATALOG","no implemented host adapter for framework binding")
         else
            local allowed = false
            for _, profile in ipairs(binding.profiles) do
               if profile ~= "server" and profile ~= "test" then diagnostic(nil,nil,"INVALID_FRAMEWORK_CATALOG","wsio-v1 only supports server/test") end
               if profile == active_profile then allowed = true end
            end
            framework_profiles[binding.name] = allowed
            native[binding.name] = allowed
            count = count + 1
            if not input.sdk[binding.name] then diagnostic(nil,nil,"INVALID_FRAMEWORK_CATALOG","framework binding has no captured declaration: " .. binding.name) end
         end
      end
      if count ~= 0 and count ~= 3 then diagnostic(nil,nil,"INVALID_FRAMEWORK_CATALOG","wsio-v1 requires all three host bindings") end
      if has_errors(output) then return finish() end
   end
   if input.libraries ~= nil then
      if type(input.libraries) ~= "table" or input.libraries.schema_version ~= 1 or type(input.libraries.exports) ~= "table" then
         diagnostic(nil,nil,"INVALID_LIBRARY_CATALOG","trusted library catalog requires schema_version 1 and exports")
         return finish()
      end
      for _, library in ipairs(input.libraries.exports) do
         local framework_http = type(library) == "table" and library.name == "ws.http" and
            library.library_id == "http" and library.kind == "ws" and library.source_path == "lualib/http/http.ws" and
            type(library.profiles) == "table" and #library.profiles == 2 and
            library.profiles[1] == "server" and library.profiles[2] == "test"
         if type(library) ~= "table" or not module_path(library.name) or (library.name:match("^ws%.") and not framework_http) or
            type(library.profiles) ~= "table" or library_profiles[library.name] ~= nil then
            diagnostic(nil,nil,"INVALID_LIBRARY_CATALOG","invalid or duplicate linked library export")
         else
            local allowed = false
            for _, profile in ipairs(library.profiles) do if profile == active_profile then allowed = true end end
            library_profiles[library.name] = allowed
            native[library.name] = allowed
            if not input.sdk[library.name] then diagnostic(nil,nil,"INVALID_LIBRARY_CATALOG","linked library has no captured declaration: " .. library.name) end
         end
      end
      if has_errors(output) then return finish() end
   end
   local sdk_path = {}
   for name, source in pairs(input.sdk) do
      local path = "@sdk/" .. name:gsub("%.", "/") .. ".wd"
      sdk_path[name], files[path] = path, source
   end
   local function candidates(prefix, name)
      local stem = (prefix == "" and "" or (prefix .. "/")) .. name
      local one, two = {}, {}
      for _, extension in ipairs({".wd", ".ws"}) do
         if files[stem .. extension] then one[#one + 1] = stem .. extension end
         if files[stem .. "/init" .. extension] then two[#two + 1] = stem .. "/init" .. extension end
      end
      return one, two
   end
   local function resolve(from, import)
      if tool_profile and import.name:match("^ws%.") and not (import.name == "ws.types" and import.type_only) then
         diagnostic(from,import.token,run_profile and "RUN_NATIVE_API_FORBIDDEN" or "GEN_NATIVE_API_FORBIDDEN","the ws.* namespace is reserved in standalone tools; only type-only ws.types is permitted")
         return nil
      end
      if import.name == "ws.test" and (mode ~= "test" or not is_canonical_test(from)) then
         diagnostic(from, import.token, "TEST_MODE_REQUIRED", "ws.test requires a .test.ws caller and the test profile")
         return nil
      end
      if library_profiles[import.name] == false and not import.type_only then
         diagnostic(from,import.token,"LUALIB_PROFILE_FORBIDDEN","linked library " .. import.name .. " is unavailable in " .. active_profile .. " profile")
         return nil
      end
      if framework_profiles[import.name] == false and not import.type_only then
         diagnostic(from,import.token,"FRAMEWORK_PROFILE_FORBIDDEN","framework binding " .. import.name .. " is unavailable in " .. active_profile .. " profile")
         return nil
      end
      if sdk_path[import.name] then
         if library_profiles[import.name] ~= nil and not import.type_only then
            local own = ownership(from)
            local name = module_path(import.name)
            local a,b = candidates(own and own.directory or "",name)
            local c,d = candidates("",name)
            for _, list in ipairs({a,b,c,d}) do
               for _, candidate in ipairs(list) do
                  diagnostic(from,import.token,"LUALIB_NAME_CONFLICT","project source conflicts with linked library " .. import.name .. ": " .. candidate)
                  return nil
               end
            end
         end
         if tool_profile and import.name:match("^ws%.") and import.name ~= "ws.types" then diagnostic(from,import.token,run_profile and "RUN_NATIVE_API_FORBIDDEN" or "GEN_NATIVE_API_FORBIDDEN","standalone tool code cannot import ws business native APIs");return nil end
         if not import.type_only and not native[import.name] then
            diagnostic(from, import.token, "DECLARATION_WITHOUT_IMPLEMENTATION", "SDK module " .. import.name .. " is type-only; use local type ... = require(...)")
            return nil
         end
         return sdk_path[import.name]
      end
      local name = module_path(import.name)
      if not name then diagnostic(from, import.token, "INVALID_IMPORT_NAME", "invalid static module name"); return nil end
      if admin_profile then
         if import.name == "package" or import.name:match("%.package$") then
            diagnostic(from,import.token,"PACKAGE_METADATA_NOT_SCRIPT","package.wd is metadata, not executable code"); return nil
         end
         if is_test(name .. ".ws") then diagnostic(from,import.token,"TEST_SOURCE_FORBIDDEN","admin scripts cannot import test sources"); return nil end
         if is_gen(name .. ".ws") then diagnostic(from,import.token,"GEN_SOURCE_FORBIDDEN","admin scripts cannot import generator sources"); return nil end
         -- A management snippet sees the live target's loader at runtime. Its
         -- immutable source capture is never read or executed by this checker.
         return "@runtime/" .. import.name
      end
      local own = ownership(from)
      local a, b = candidates(own and own.directory or "", name)
      local c, d = candidates("", name)
      if import.name == "package" or import.name:match("%.package$") then diagnostic(from,import.token,"PACKAGE_METADATA_NOT_SCRIPT","package.wd is reserved metadata, not an importable declaration");return nil end
      if import.name:match("%.test$") or import.name:match("%.gen$") then
         local alternate = import.name:gsub("%.", "/")
         local e,f=candidates(own and own.directory or "",alternate);local g,h=candidates("",alternate)
         if #e+#f+#g+#h>0 then diagnostic(from,import.token,"AMBIGUOUS_SOURCE_PATH","role suffix must use a literal .test/.gen filename, not a same-named directory path");return nil end
         b,d={},{}
      end
      local unique = {}
      for _, list in ipairs({a, b, c, d}) do
         if #list > 0 then
            local chosen = list[1]
            unique[chosen:gsub("%.wd$", ".ws")] = list
         end
      end
      local stems = sorted_keys(unique)
      if #stems == 0 then diagnostic(from, import.token, "SOURCE_MISSING", "module '" .. import.name .. "' is absent from the captured .ws/.wd snapshot"); return nil end
      if #stems > 1 then diagnostic(from, import.token, "AMBIGUOUS_SOURCE_PATH", "module '" .. import.name .. "' resolves to several captured paths"); return nil end
      local matches = unique[stems[1]]
      local selected = matches[1]
      -- A project declaration must not hide the actual implementation's
      -- inferred type. Only trusted native SDK modules use declarations as the
      -- authority for a value import; project .wd is a type-only interface.
      if not import.type_only and #matches > 1 then selected = matches[2] end
      local target_owner = ownership(selected)
      if not target_owner then diagnostic(from, import.token, "UNCLASSIFIED_SOURCE", "source has no package.wd ownership: " .. selected); return nil end
      if not target_owner.public and (not own or own.public or own.owner ~= target_owner.owner) then
         diagnostic(from, import.token, "IMPORT_NOT_ALLOWED", "cannot import another module's private source: " .. selected .. "; use ws.module.call")
         return nil
      end
      local implementation = selected:gsub("%.wd$", ".ws")
      if not import.type_only and is_declaration(selected) and not files[implementation] then
         diagnostic(from, import.token, "DECLARATION_WITHOUT_IMPLEMENTATION", "value import has a declaration but no .ws implementation: " .. selected)
         return nil
      end
      if is_gen(selected) or is_gen(implementation) then diagnostic(from,import.token,"GEN_SOURCE_FORBIDDEN",".gen.ws files are explicit tool entries and cannot be imported");return nil end
      if (is_test(selected) or is_test(implementation)) and (mode ~= "test" or not is_canonical_test(from)) then
         diagnostic(from, import.token, "TEST_SOURCE_FORBIDDEN", "only .test.ws sources in test mode may import test files")
         return nil
      end
      if selected ~= implementation and files[implementation] then import.implementation = implementation end
      return selected
   end

   -- Lex the entire captured candidate first. This gate precedes every parser
   -- invocation, so Teal compile-time macros cannot run even through an import.
   for _, path in ipairs(sorted_keys(files)) do
      if is_source(path) then
         local scanned, masked = pcall(directives.scan, files[path])
         if not scanned then diagnostic(path,nil,"GEN_DIRECTIVE_LIMIT",tostring(masked));masked = "" end
         local ts, errors = lexer.lex(masked, path)
         tokens[path], imports[path] = ts, {}
         for _, e in ipairs(errors or {}) do diagnostic(path, e, "SYNTAX_ERROR", e.msg or e.message or "invalid token") end
         for i, token in ipairs(ts) do
            if token.tk == "macro" or token.tk == "macroexp" or token.tk == "!" or token.tk:sub(1, 1) == "`" then
               diagnostic(path, token, "MACRO_FORBIDDEN", "compile-time macros are not enabled in the ws language profile")
            elseif token.tk == "require" and (not ts[i - 1] or (ts[i - 1].tk ~= "." and ts[i - 1].tk ~= ":")) then
               local literal, next_token
               if ts[i + 1] and ts[i + 1].tk == "(" then
                  literal = ts[i + 2]
                  next_token = ts[i + 3]
                  if not next_token or next_token.tk ~= ")" then literal = nil end
               else literal = ts[i + 1] end
               local name = literal_name(literal)
               if not name then
                  diagnostic(path, token, "DYNAMIC_IMPORT_FORBIDDEN", "require must be called directly with one unescaped literal module name; aliases and computed imports are forbidden")
               else
                  local type_only = is_declaration(path) or (ts[i - 1] and ts[i - 1].tk == "=" and ts[i - 3] and ts[i - 3].tk == "type")
                  imports[path][#imports[path] + 1] = { name = name, token = token, type_only = not not type_only }
               end
            end
         end
      end
   end
   if has_errors(output) then return finish() end

   local config_sources = 0
   if config_profile then for path in pairs(input.files) do if is_source(path) then config_sources = config_sources + 1 end end end
   if config_profile and (#input.entries ~= 1 or config_sources ~= 1 or
      type(input.entries[1]) ~= "string" or is_declaration(input.entries[1])) then
      diagnostic(nil, nil, "CONFIG_SINGLE_SOURCE_REQUIRED", "config profile compiles one executable .ws snapshot entry")
      return finish()
   end

   local visit
   visit = function(path)
      if reachable[path] then return end
      reachable[path] = true
      if not files[path] or not is_source(path) then diagnostic(path, nil, "INVALID_ENTRY", "entry must name a captured .ws or .wd source"); return end
      if not ownership(path) then diagnostic(path, nil, "UNCLASSIFIED_SOURCE", "source has no package.wd ownership"); return end
      if is_gen(path) and not tool_profile then diagnostic(path,nil,"GEN_SOURCE_FORBIDDEN",".gen.ws is only accepted by an explicit tool profile");return end
      if tool_profile and is_test(path) then diagnostic(path,nil,"TEST_SOURCE_FORBIDDEN","standalone tool code cannot use test sources");return end
      if mode ~= "test" and is_test(path) then diagnostic(path, nil, "TEST_SOURCE_FORBIDDEN", "test sources are forbidden in production compilation"); return end
      graph[path] = {}
      for _, import in ipairs(imports[path]) do
         if config_profile then
            if library_profiles[import.name] == false and not import.type_only then
               diagnostic(path,import.token,"LUALIB_PROFILE_FORBIDDEN","linked library " .. import.name .. " is unavailable in config profile")
            end
            if framework_profiles[import.name] == false and not import.type_only then
               diagnostic(path,import.token,"FRAMEWORK_PROFILE_FORBIDDEN","framework binding " .. import.name .. " is unavailable in config profile")
            end
            -- Configuration is trusted runtime code. Resolve its imports only
            -- in the protected configuration loader, never in this compiler.
            output.dependencies[#output.dependencies + 1] = {from = path, to = "@runtime/" .. import.name,
               name = import.name, type_only = import.type_only, deferred = true}
         else
         local target = resolve(path, import)
         if target then
            import.target = target
            graph[path][import.name] = target
            local key = table.concat({path, target, import.name, tostring(import.type_only)}, "\0")
            if not seen_dependencies[key] then
               seen_dependencies[key] = true
               output.dependencies[#output.dependencies + 1] = {from = path, to = target, name = import.name, type_only = import.type_only}
            end
            if target:sub(1,9) ~= "@runtime/" then visit(target) end
            if import.implementation then implementation_roots[import.implementation] = true; visit(import.implementation) end
         end
         end
      end
   end
   if #input.entries == 0 then diagnostic(nil, nil, "NO_ENTRY", "at least one .ws entry is required") end
   for _, entry in ipairs(input.entries) do
      if type(entry)=="string" and is_metadata(entry) and files[entry] and input.options and input.options.allow_declaration_entries and not tool_profile and not config_profile then
         -- Metadata has already passed its literal-only parser. Explicit
         -- editor/check requests validate it without making it an entry chunk.
      elseif type(entry) ~= "string" or not valid_path(entry) or not files[entry] or not is_source(entry) or
         (is_declaration(entry) and (run_profile or not (input.options and input.options.allow_declaration_entries))) then
         diagnostic(type(entry) == "string" and entry or nil, nil, "INVALID_ENTRY", "entry must name a captured .ws source; .wd declaration entries require allow_declaration_entries")
      elseif gen_profile and not is_gen(entry) then diagnostic(entry,nil,"GEN_ENTRY_REQUIRED","gen entry must end in .gen.ws")
      else visit(entry) end
   end
   if has_errors(output) then return finish() end

   local generated, generated_maps = {}, {}
   local function new_environment()
      local compiler = core.compiler({gen_target = M.target, gen_compat = "off", feat_arity = "on"})
      local env = compiler.env
      if config_profile then return env end
      for _, name in ipairs(tool_profile and {"package", "debug", "load", "loadfile", "dofile", "_G", "_ENV"} or {"io", "os", "package", "debug", "load", "loadfile", "dofile", "_G", "_ENV"}) do env.globals[name] = nil end
      if tool_profile then
         for library,blocked in pairs({io={"popen"},os={"execute","exit","setlocale","tmpname"}}) do
            local variable=copy(env.globals[library]);variable.t=copy(variable.t);variable.t.def=copy(variable.t.def);variable.t.def.fields=copy(variable.t.def.fields)
            for _,field in ipairs(blocked) do variable.t.def.fields[field]=nil end
            env.globals[library],env.modules[library]=variable,variable.t
         end
      end
      if admin_profile then
         -- Lax dynamic globals must not turn removed capabilities into unknown
         -- globals. Known nil reflects the actual business VM environment.
         for _,name in ipairs({"io","os","package","debug","load","loadfile","dofile","_G","_ENV"}) do
            env.globals[name] = {t=types.a_type({f="@admin",y=1,x=1},"nil",{})}
         end
      end
      -- Upstream's precompiled stdlib is shared; clone this branch before
      -- removing a field, rather than modifying it for later compilations.
      local string_var = copy(env.globals.string)
      string_var.t = copy(string_var.t)
      string_var.t.def = copy(string_var.t.def)
      string_var.t.def.fields = copy(string_var.t.def.fields)
      string_var.t.def.fields.dump = nil
      env.globals.string, env.modules.string = string_var, string_var.t
      return env
   end
   local function check_in_environment(entry)
      local state = {env = new_environment(), loaded = {}, loading = {}}
      local env, current = state.env, nil
      local load_source
      load_source = function(path)
         if state.loaded[path] then return state.loaded[path] end
         if state.loading[path] then return state.loading[path] end
         local circular = {type = types.a_type({f = path, x = 1, y = 1}, "typedecl", {def = types.a_type({f = path, x = 1, y = 1}, "circular_require", {})})}
         state.loading[path] = circular
         local previous = current
         current = path
         local errs = {}
         local ast = parser.parse_program(tokens[path], errs, path, "ws")
         local result
         if #errs == 0 then
            capture_origins(ast, path)
            if admin_profile and path:sub(1,5) ~= "@sdk/" then
               -- Parser nodes contain back-references such as if_parent.
               -- Follow the core's syntactic edges, including nested bodies,
               -- rather than recursively walking every table field.
               traversal.traverse_nodes(nil, ast, {allow_missing_cbs=true,
                  cbs={pragma={before=function(_, node)
                     if node.pkey == "arity" and node.pvalue ~= "on" then
                        diagnostic(path,node,"ADMIN_ARITY_REQUIRED","admin snippets require known function arity checking")
                     end
                  end}},
               }, {allow_missing_cbs=true})
               -- Reuse the core's existing non-emitting arity mechanism after
               -- source origins are captured; original WS bytes/maps stay exact.
               table.insert(ast,1,{kind="pragma",pkey="arity",pvalue="on",y=1,x=1,f=path})
            end
            result = checker.check(ast, env, (config_profile or (admin_profile and path:sub(1,5) ~= "@sdk/")) and (path .. ".lua") or path)
            result.syntax_errors = errs
            compat.apply(result)
         end
         for _, e in ipairs(errs) do diagnostic(path, e, "SYNTAX_ERROR", e.msg or e.message or "invalid syntax") end
         if result then
            for _, e in ipairs(result.type_errors or {}) do diagnostic(path, e, "TYPE_ERROR", e.msg or e.message or "invalid type") end
            if path:sub(1, 5) ~= "@sdk/" then
               for _, e in ipairs(result.warnings or {}) do diagnostic(path, e, "TEAL_" .. (e.tag or "WARNING"):upper(), e.msg or e.message or "compiler warning", "warning") end
               if not is_declaration(path) then
                  -- Attribute/type diagnostics have already run. Declaration
                  -- SDK files remain untouched, as do all declarations with
                  -- any RHS (including explicit nil or a multi-return call).
                  initialize_primitives(result.ast)
                  local code, emitted = generator.generate(result.ast, M.target, {preserve_indent = true, preserve_newlines = true, preserve_hashbang = false, source_file = path})
                  -- Teal can promote `local type T = require(...)` into a
                  -- runtime require when T is later used as a value. Merely
                  -- trusting the source declaration would let ws.types (or a
                  -- declaration-only project module) escape the static gate.
                  local generated_tokens = lexer.lex(code, path)
                  for i, token in ipairs(generated_tokens) do
                     if token.tk == "require" and (not generated_tokens[i - 1] or
                        (generated_tokens[i - 1].tk ~= "." and generated_tokens[i - 1].tk ~= ":")) then
                        local literal = generated_tokens[i + 1]
                        if literal and literal.tk == "(" then literal = generated_tokens[i + 2] end
                        local name = literal_name(literal)
                        local target = name and graph[path] and graph[path][name]
                        if not target and not config_profile then
                           diagnostic(path, nil, "GENERATED_IMPORT_UNDECLARED", "generated Lua contains an import outside the checked dependency graph")
                        elseif target then
                           for _, import in ipairs(imports[path]) do
                              if import.name == name and import.type_only and is_declaration(target) and not native[name] then
                                 diagnostic(path, import.token, "TYPE_ONLY_IMPORT_USED_AS_VALUE", "type-only module '" .. name .. "' is used as a runtime value; import a real .ws implementation separately")
                              end
                           end
                           for _, edge in ipairs(output.dependencies) do
                              if edge.from == path and edge.name == name then edge.type_only = false end
                           end
                        end
                     end
                  end
                  if generated[path] and generated[path] ~= code then
                     diagnostic(path, nil, "CONTEXT_DEPENDENT_CODEGEN", "source generates different Lua under different entry environments; make its type dependencies explicit")
                  end
                  generated[path] = code
                  local inverse = {}
                  for generated_line, source_line in ipairs(emitted.generated_to_source) do
                     if source_line > 0 then
                        local key = tostring(source_line)
                        inverse[key] = inverse[key] or {}
                        inverse[key][#inverse[key] + 1] = generated_line
                     end
                  end
                  generated_maps[path] = {source = path, output = output_path(path), kind = "ws-source-map-v1",
                     schema_version = 1, source_text = files[path], generated_to_source = emitted.generated_to_source,
                     source_to_generated = inverse,
                     bindings = mapped_bindings(result.ast, emitted), ranges = emitted.ranges,
                     source_lines = line_count(files[path]), generated_lines = line_count(code)}
               end
            end
         end
         state.loading[path], state.loaded[path], current = nil, result or circular, previous
         return state.loaded[path]
      end
      env.require_module = function(_, name)
         if config_profile then return types.a_type({f = current, x = 1, y = 1}, "unknown", {}), nil end
         local target = current and graph[current] and graph[current][name]
         if not target then return nil end -- Never fall back to compiler paths or disk.
         if admin_profile and target:sub(1,9) == "@runtime/" then
            return types.a_type({f=current,x=1,y=1},"unknown",{}), target
         end
         local result = load_source(target)
         return result.type, target
      end
      load_source(entry)
   end
   -- An entry can see globals declared by its own requires, never declarations
   -- from a different entry that happens to be checked first. This is stricter
   -- than caching one environment per owner and avoids input-order acceptance.
   local checked_roots = {}
   for _, path in ipairs(input.entries) do
      if reachable[path] and not checked_roots[path] then check_in_environment(path); checked_roots[path] = true end
   end
   for _, path in ipairs(sorted_keys(implementation_roots)) do
      if not checked_roots[path] then check_in_environment(path); checked_roots[path] = true end
   end
   if not has_errors(output) then
      for _, path in ipairs(sorted_keys(generated)) do
         local target = output_path(path)
         if files[target] then diagnostic(path, nil, "OUTPUT_COLLISION", "generated Lua path collides with an input") end
         output.outputs[target] = generated[path]
         output.mappings[#output.mappings + 1] = generated_maps[path]
      end
      for _, declaration in pairs(declarations) do output.outputs[declaration.path] = files[declaration.path] end
   end
   for _, path in ipairs(sorted_keys(reachable)) do
      local own = ownership(path)
      output.sources[#output.sources + 1] = {path = path, declaration = is_declaration(path), sdk = path:sub(1, 5) == "@sdk/", owner = own and own.owner, public = own and own.public or false}
   end
   return finish()
end


-- Internal, non-CLI control-plane entry. Dynamic target globals/project
-- imports have unknown types; SDK declarations and explicit types are checked.
-- Known function arity is checked; dynamic boundaries still cannot provide
-- production type completeness.
function M.compile_admin(request)
   if type(request) ~= "table" or type(request.source) ~= "string" or #request.source > 65536 or
      type(request.name) ~= "string" or #request.name > 512 or not valid_path(request.name) or
      not request.name:match("%.ws$") or request.name:match("%.d%.ws$") or is_test(request.name) or is_gen(request.name) then
      return {ok=false,diagnostics={{file="<admin>",line=1,column=1,severity="error",code="ADMIN_SOURCE_INVALID",message="admin source requires one ordinary relative .ws name and at most 64 KiB"}},outputs={},mappings={}}
   end
   return M.compile({root="/@ws-admin", mode="production", files={
      ["package.wd"]="return { public = true }",[request.name]=request.source},
      entries={request.name},sdk=request.sdk or {},libraries=request.libraries,framework=request.framework,
      __admin_token=admin_token,options={target="5.5"}})
end

return M
