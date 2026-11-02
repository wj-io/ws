-- Development/test-only source loader. Production embeds the core and never
-- calls this module or searches the filesystem for compiler implementation.
local M = {}
local namespace = "ws.compiler.core"

function M.install(root)
   root = root or os.getenv("WS_COMPILER_CORE_ROOT") or "src/compiler/core"
   assert(type(root) == "string" and root ~= "", "WS compiler core root must be a nonempty path")
   local function searcher(name)
      local relative
      if name == namespace then relative = "init.lua"
      elseif name:sub(1, #namespace + 1) == namespace .. "." then
         local suffix = name:sub(#namespace + 2)
         for component in (suffix .. "."):gmatch("(.-)%.") do
            if not component:match("^[%a_][%w_]*$") then error("invalid WS compiler core module name", 0) end
         end
         if suffix == "init" then error("use ws.compiler.core for the compiler root", 0) end
         relative = suffix:gsub("%.", "/") .. ".lua"
         if suffix == "default.prelude" or suffix == "default.stdlib" then
            relative = suffix:gsub("%.", "/") .. ".wd"
            local path = root .. "/" .. relative
            local file, message = io.open(path, "rb")
            if not file then error(message, 0) end
            local text, read_error = file:read("a")
            file:close()
            if not text then error(read_error, 0) end
            return function() return text end, path
         end
      else return nil end
      local path = root .. "/" .. relative
      local loader, message = loadfile(path, "t")
      if not loader then error(message, 0) end
      return loader, path
   end
   table.insert(package.searchers, 2, searcher)
   return searcher
end

return M
