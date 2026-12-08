-- Oslo shell integration module for term (OSC 7, OSC 133 A/B/C/D, cursor, title).

local M = {}

local function urlencode(s)
  return (tostring(s or ""):gsub("([^%w%._~/%-])", function(c)
    return string.format("%%%02X", string.byte(c))
  end))
end

local function has_opt(opt)
  local v = os.getenv("TERM_SHELL_INTEGRATION") or ""
  return v:find(opt, 1, true) ~= nil
end

local function write_seq(s)
  io.stdout:write(s)
  io.stdout:flush()
end

function M.emit_cwd(pwd)
  local dir = pwd or (oslo and oslo.sys and oslo.sys.pwd and oslo.sys.pwd()) or os.getenv("PWD") or ""
  local host = os.getenv("HOSTNAME") or "localhost"
  write_seq("\27]7;file://" .. host .. urlencode(dir) .. "\27\\")
end

function M.prompt_start()
  M.emit_cwd()
  if not has_opt("no-cursor") then write_seq("\27[5 q") end
  if not has_opt("no-title") then
    local dir = (oslo and oslo.sys and oslo.sys.pwd and oslo.sys.pwd()) or os.getenv("PWD") or ""
    write_seq("\27]0;" .. dir .. "\27\\")
  end
  write_seq("\27]133;A;k=i;cl=line\27\\")
end

function M.prompt_end()
  write_seq("\27]133;B\27\\")
end

function M.preexec(cmd)
  write_seq("\27]133;C;cmdline_url=" .. urlencode(cmd) .. "\27\\")
  if not has_opt("no-cursor") then write_seq("\27[1 q") end
  if not has_opt("no-title") then write_seq("\27]0;" .. tostring(cmd or "") .. "\27\\") end
end

function M.postexec(code)
  write_seq("\27]133;D;" .. tostring(code or 0) .. "\27\\")
end

return M
