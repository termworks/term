-- Interactive Lua kitten: fuzzy command-history picker and quick jump modal.
local term = require("term")

term.actions.pick_recent_command = {
  title = "Pick Recent Command",
  fn = function()
    local prompts = term.screen.prompts()
    local items = {}
    for i = #prompts, 1, -1 do
      local p = prompts[i]
      if p.cmdline and #p.cmdline > 0 then
        items[#items + 1] = {
          label = p.cmdline,
          desc = "exit " .. tostring(p.exit_code or 0),
          value = p.cmdline,
        }
      end
    end
    if #items == 0 then
      term.ui.toast("No recorded OSC 133 commands yet", { level = "info", duration_ms = 1800 })
      return
    end
    term.ui.choose(items, { prompt = "Re-run command:" }, function(choice)
      if choice and choice.value then
        term.screen.write_pty(choice.value .. "\n")
      end
    end)
  end,
}

term.keys["ctrl+shift+g"] = function()
  term.actions.run("pick_recent_command")
end
