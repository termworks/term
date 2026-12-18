-- Spatial OSC/DCS/output triggers plugin demonstrating coordinate-aware VT interception.
local term = require("term")

-- Match custom OSC 44901 anywhere on the top 3 rows and reply with cursor + line context.
term.on.osc({
  id = "top_bar_osc",
  code = 44901,
  row = { 0, 2 },
  cooldown_ms = 50,
}, function(ev)
  if ev.body == "ping" then
    return {
      handled = true,
      reply = "\27]44901;pong:" .. tostring(ev.col) .. "," .. tostring(ev.row) .. "\7",
    }
  end
  term.ui.toast("OSC 44901 @ (" .. ev.col .. "," .. ev.row .. "): " .. ev.body, { duration_ms = 2000 })
end)

-- Watch live terminal output lines for build failures and raise a warning toast.
term.on.output({
  id = "build_fail_toast",
  pattern = "*ERROR:*",
  cooldown_ms = 2000,
}, function(ev)
  term.ui.toast("Error on row " .. tostring(ev.row), { level = "error", duration_ms = 2500 })
end)
