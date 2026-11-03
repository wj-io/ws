-- Incremental NVT input. No socket or runtime state belongs to this parser.
local type P = require("types")
local IAC: integer = 255
local MAX_SUBNEGOTIATION: integer = 1024

local function new(): P.Parser
   return {line="", state=0, option_command=0, subnegotiation_bytes=0, pending_cr=false}
end

local function erase(parser: P.Parser)
   local index = #parser.line
   -- Remove the last UTF-8 byte sequence (also works on an incomplete paste).
   while index > 0 do
      local value = string.byte(parser.line, index) or 0
      if value < 128 or value >= 192 then break end
      index = index - 1
   end
   parser.line = string.sub(parser.line, 1, math.max(0, index - 1))
end

local function feed(parser: P.Parser, input: string, maximum: integer): {P.Event}, string | nil
   local events: {P.Event} = {}
   local function event(kind: string, value: string)
      events[#events + 1] = {kind=kind, value=value}
   end
   local function data(value: integer): boolean
      if parser.pending_cr then
         parser.pending_cr = false
         if value == 0 then return true end -- CR NUL is a lone carriage return.
      end
      if value == 13 then
         parser.pending_cr = true
      elseif value == 10 then
         event("line", parser.line)
         parser.line = ""
      elseif value == 8 or value == 127 then
         erase(parser)
      elseif value == 21 then
         parser.line = ""
      elseif value == 3 then
         parser.line = ""
         event("abort", "")
      elseif value == 4 then
         event("close", "")
      elseif value == 9 or value >= 32 then
         if #parser.line >= maximum then return false end
         parser.line = parser.line .. string.char(value)
      end
      return true
   end
   for index = 1, #input do
      local value = string.byte(input, index) or 0
      if parser.state == 0 then
         if value == IAC then parser.state = 1
         elseif not data(value) then return events, "LINE_LIMIT" end
      elseif parser.state == 1 then
         if value == IAC then
            parser.state = 0
            if not data(value) then return events, "LINE_LIMIT" end
         elseif value >= 251 and value <= 254 then
            parser.option_command = value
            parser.state = 2
         elseif value == 250 then
            parser.state = 3
            parser.subnegotiation_bytes = 0
         else
            parser.state = 0
            if value == 247 then erase(parser)
            elseif value == 248 then parser.line = ""
            elseif value == 244 then parser.line = ""; event("abort", "")
            elseif value == 246 then event("alive", "") end
         end
      elseif parser.state == 2 then
         -- No options are enabled. Negative acknowledgements need no reply.
         if parser.option_command == 253 then event("reply", string.char(IAC, 252, value))
         elseif parser.option_command == 251 then event("reply", string.char(IAC, 254, value)) end
         parser.state = 0
      else
         parser.subnegotiation_bytes = parser.subnegotiation_bytes + 1
         if parser.subnegotiation_bytes > MAX_SUBNEGOTIATION then return events, "SUBNEGOTIATION_LIMIT" end
         if parser.state == 3 then
            if value == IAC then parser.state = 4 end
         elseif value == 240 then parser.state = 0
         else parser.state = 3 end
      end
   end
   return events, nil
end

local function encode(text: string, maximum: integer): string, boolean
   local pieces: {string} = {}
   local size: integer
   local truncated: boolean
   local function append(value: string, splittable: boolean): boolean
      if size + #value > maximum then
         truncated = true
         if splittable then
            local count = maximum - size
            -- Do not end the retained prefix in the middle of a UTF-8 codepoint.
            while count > 0 do
               local next_byte = string.byte(value, count + 1) or 0
               if next_byte < 128 or next_byte >= 192 then break end
               count = count - 1
            end
            if count > 0 then pieces[#pieces + 1] = string.sub(value, 1, count) end
         end
         return false
      end
      pieces[#pieces + 1] = value
      size = size + #value
      return true
   end
   local index: integer = 1
   while index <= #text do
      local value = string.byte(text, index) or 0
      local encoded: string
      local splittable: boolean
      if value == 13 then
         if string.byte(text, index + 1) == 10 then encoded = "\r\n"; index = index + 1
         else encoded = "\r\0" end
      elseif value == 10 then encoded = "\r\n"
      elseif value == IAC then encoded = string.char(IAC, IAC)
      elseif value < 32 and value ~= 9 or value == 127 then encoded = string.format("\\x%02x", value)
      else
         -- Keep ordinary output in runs instead of one allocation/table slot
         -- per byte. Stop scanning after the remaining output budget.
         local first = index
         while index <= #text do
            local current = string.byte(text, index) or 0
            if current == 13 or current == 10 or current == IAC or current < 32 and current ~= 9 or current == 127 then break end
            index = index + 1
            if index - first > maximum - size then break end
         end
         encoded = string.sub(text, first, index - 1)
         splittable = true
         index = index - 1
      end
      if not append(encoded, splittable) then break end
      index = index + 1
   end
   return table.concat(pieces), truncated
end

return {new=new, feed=feed, encode=encode}
