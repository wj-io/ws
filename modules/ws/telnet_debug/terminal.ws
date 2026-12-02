-- Incremental NVT input. No socket or runtime state belongs to this parser.
local type P = require("types")
local IAC: integer = 255
local MAX_SUBNEGOTIATION: integer = 1024

local function new(): P.Parser
   return {line="", state=0, option_command=0, subnegotiation_bytes=0, pending_cr=false,escape=0,echo=false,history_enabled=false,history_multiline=false,
      history={},history_bytes=0,history_index=1,history_draft=""}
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
   local function redraw()
      event("redraw",parser.line)
   end
   local function remember()
      local line=parser.line
      local verb=line:match("^%s*(%S+)") or ""
      if parser.history_multiline then
         if line == ".end" or line == ".abort" then parser.history_multiline=false end
      elseif verb == "exec" then
         if line:match("^%s*exec%s+%S+%s*$") then parser.history_multiline=true end
      elseif parser.history_enabled and verb ~= "auth" and verb ~= "" and line ~= "history clear" then
         if parser.history[#parser.history] ~= line then
            parser.history[#parser.history+1]=line
            parser.history_bytes=parser.history_bytes+#line
            while #parser.history>100 or parser.history_bytes>65536 do
               parser.history_bytes=parser.history_bytes-#parser.history[1]
               table.remove(parser.history,1)
            end
         end
      end
      parser.history_index=#parser.history+1
      parser.history_draft=""
   end
   local function data(value: integer): boolean
      if parser.escape ~= 0 then
         if parser.escape == 1 and (value == 91 or value == 79) then parser.escape=2;return true end
         parser.escape=0
         if value == 65 or value == 66 then
            if not parser.history_enabled or parser.history_multiline then return true end
            if parser.history_index>#parser.history then parser.history_draft=parser.line end
            local delta: integer = value == 65 and -1 or 1
            parser.history_index=math.max(1,math.min(#parser.history+1,parser.history_index+delta))
            parser.line=parser.history[parser.history_index] or parser.history_draft
            redraw()
         end
         return true
      end
      if value == 27 then parser.escape=1;return true end
      if parser.pending_cr then
         parser.pending_cr = false
         -- A CR already submitted the command; consume its NVT suffix,
         -- even when CRLF/CR-NUL arrives in separate TCP packets.
         if value == 0 or value == 10 then return true end
      end
      if value == 13 or value == 10 then
         parser.pending_cr = value == 13
         remember()
         if parser.echo then event("reply","\r\n") end
         event("line", parser.line)
         parser.line = ""
      elseif value == 8 or value == 127 then
         erase(parser)
         if parser.echo then redraw() end
      elseif value == 21 then
         parser.line = ""
         if parser.echo then redraw() end
      elseif value == 3 then
         parser.line = ""
         parser.history_multiline=false
         parser.history_index=#parser.history+1
         event("abort", "")
      elseif value == 4 then
         event("close", "")
      elseif value == 9 or value >= 32 then
         if #parser.line >= maximum then return false end
         parser.line = parser.line .. string.char(value)
         if parser.echo then event("echo",string.char(value)) end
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
         -- Server echo and suppress-go-ahead enable character-at-a-time clients.
         if parser.option_command == 253 and (value == 1 or value == 3) then
            if value == 1 then parser.echo=true end
         elseif parser.option_command == 254 and value == 1 then parser.echo=false
         elseif parser.option_command == 251 and value == 3 then
            event("reply",string.char(IAC,253,value))
         elseif parser.option_command == 253 then event("reply", string.char(IAC, 252, value))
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
