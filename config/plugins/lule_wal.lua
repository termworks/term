-- Live pywal / lule palette watcher plugin (drop into ~/.config/term/plugin/).
local term = require("term")

local lule_path = term.fs.expand("~/.cache/lule/colors.json")
local wal_path = term.fs.expand("~/.cache/wal/colors.lua")

if term.fs.exists(lule_path) then
  term.watch.json(lule_path, { debounce_ms = 30, immediate = true }, function(data, ev)
    if data then
      term.batch(function()
        term.color.apply_wal(data, { derive_selection = true })
      end)
      term.ui.toast("Applied lule palette", { level = "info", duration_ms = 1800 })
    end
  end)
elseif term.fs.exists(wal_path) then
  term.watch.lua(wal_path, { debounce_ms = 30, immediate = true }, function(data, ev)
    if data then
      term.batch(function()
        term.color.apply_wal(data, { derive_selection = true })
      end)
      term.ui.toast("Applied pywal palette", { level = "info", duration_ms = 1800 })
    end
  end)
end
