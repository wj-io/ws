-- Trusted build helper. Compiles captured WS text; never loads a library entry.
local repository, input_file, output_directory = assert(arg[1]), assert(arg[2]), assert(arg[3])
dofile(repository .. '/src/compiler/core_bootstrap.lua').install(repository .. '/src/compiler/core')
for _, name in ipairs({'generator', 'directives'}) do
   package.preload['ws.compiler.' .. name] = assert(loadfile(repository .. '/src/compiler/' .. name .. '.lua', 't'))
end
local frontend = dofile(repository .. '/src/compiler/frontend.lua')
local driver = dofile(repository .. '/src/compiler/driver.lua')
local request = dofile(input_file)
if request.lua_source then
   assert(load(request.lua_source, "@" .. request.source_path, "t")) -- syntax only; no entry execution
end
local function save(name, bytes)
   local file = assert(io.open(output_directory .. '/' .. name, 'wb'))
   assert(file:write(bytes)); assert(file:close())
end
local profiles = request.profiles or {'server'}
local final
for _, profile in ipairs(profiles) do
   local files = {['package.wd'] = 'return { public = true }'}
   local check = 'local type Contract = require(' .. string.format('%q', request.name) .. ')\n'
   if request.source then
      files['__implementation.ws'] = request.source
      check = check .. 'local implementation = require("__implementation")\nlocal checked: Contract = implementation\nreturn checked\n'
   end
   files['__contract.ws'] = check
   local result = frontend.compile({root = request.root, files = files, entries = {'__contract.ws'},
      sdk = request.sdk, libraries = request.libraries, framework = request.framework,
      mode = profile == 'test' and 'test' or 'production',
      options = {profile = (profile == 'server' or profile == 'test') and 'business' or 'run', library_profile = profile}})
   if not result.ok then
      for _, diagnostic in ipairs(result.diagnostics) do
         local file = diagnostic.file == '__implementation.ws' and request.source_path or diagnostic.file
         io.stderr:write(string.format('%s:%d:%d: %s %s: %s\n', file, diagnostic.line or 1,
            diagnostic.column or 1, diagnostic.severity, diagnostic.code, diagnostic.message))
      end
      os.exit(1)
   end
   if final and request.source and final.outputs['__implementation.lua'] ~= result.outputs['__implementation.lua'] then
      error('LUALIB_CONTEXT_DEPENDENT_CODEGEN: library emits different code across profiles')
   end
   final = result
end
if request.source then
   local code = assert(final.outputs['__implementation.lua'])
   assert(load(code, '@' .. request.source_path:gsub('%.ws$', '.lua'), 't')) -- syntax only
   save('compiled.lua', code)
   for _, mapping in ipairs(final.mappings) do
      if mapping.source == '__implementation.ws' then
         save('mapping.json', driver.report_json({generated_to_source = mapping.generated_to_source}))
      end
   end
end
