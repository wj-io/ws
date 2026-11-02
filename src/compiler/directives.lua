-- Shared by the snapshot front end and the bounded native discovery bridge.
-- This scanner never parses or executes commands. Replacements retain every
-- byte offset and newline; captured sources and source maps keep the original.
local M = {}

local function long_open(source, position)
   if source:byte(position) ~= 91 then return nil end
   local finish = position + 1
   while source:byte(finish) == 61 do finish = finish + 1 end
   if source:byte(finish) == 91 then
      return finish + 1, "]" .. source:sub(position + 1, finish - 1) .. "]"
   end
end

function M.scan(source, collect)
   assert(type(source) == "string", "directive source must be a string")
   if not source:find("--ws:gen", 1, true) then return source, {} end
   local position, line, line_start, state, quote, escaped = 1, 1, true, "normal", nil, false
   local fragments, directives, copied, count = {}, {}, 1, 0
   local size = #source
   while position <= size do
      local byte = source:byte(position)
      if byte == 10 then
         line, line_start = line + 1, true
         if state == "comment" then state = "normal" end
         escaped = false
         position = position + 1
      elseif state == "comment" then
         position = source:find("\n", position, true) or (size + 1)
      elseif state == "short" then
         line_start = false
         if escaped then escaped = false
         elseif byte == 92 then escaped = true
         elseif byte == quote then state, quote = "normal", nil end
         position = position + 1
      else
         local first = position
         if line_start then
            while source:byte(first) == 32 or source:byte(first) == 9 do first = first + 1 end
         end
         local following = source:byte(first + 8)
         if line_start and source:sub(first, first + 7) == "--ws:gen" and
            (not following or following == 32 or following == 9 or following == 10 or following == 13) then
            local finish = source:find("\n", first + 8, true) or (size + 1)
            local command_end = finish - 1
            if source:byte(command_end) == 13 then command_end = command_end - 1 end
            local command_start = first + 8
            while source:byte(command_start) == 32 or source:byte(command_start) == 9 do command_start = command_start + 1 end
            count = count + 1
            if count > 4096 then error("GEN_DIRECTIVE_LIMIT: more than 4096 directives in one source", 0) end
            if collect then directives[#directives + 1] = {line = line, command = source:sub(command_start, command_end)} end
            fragments[#fragments + 1] = source:sub(copied, first - 1)
            fragments[#fragments + 1] = string.rep(" ", finish - first)
            copied, position, line_start = finish, finish, false
         else
            line_start = false
            local open, close
            if byte == 45 and source:byte(position + 1) == 45 then
               open, close = long_open(source, position + 2)
               if not open then state, position = "comment", position + 2 end
            elseif byte == 91 then
               open, close = long_open(source, position)
               if not open then position = position + 1 end
            elseif byte == 34 or byte == 39 or byte == 96 then
               state, quote, escaped, position = "short", byte, false, position + 1
            elseif position == 1 and source:sub(1, 2) == "#!" then state, position = "comment", 3
            else position = source:find("[\n'\"`%[%-]", position + 1) or (size + 1) end
            if open then
               local finish = source:find(close, open, true)
               local next_position = finish and (finish + #close) or (size + 1)
               local _, lines = source:sub(position, next_position - 1):gsub("\n", "")
               line, position = line + lines, next_position
            end
         end
      end
   end
   if copied == 1 then return source, directives end
   fragments[#fragments + 1] = source:sub(copied)
   return table.concat(fragments), directives
end

return M
