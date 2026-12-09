-- Context-aware layout and appearance rules for oslo, multiplexers, editors, and SSH.
local term = require("term")

term.rules.oslo_shell = {
  priority = 10,
  match = { shell = "oslo" },
  apply = {
    ["cursor.shape"] = "bar",
  },
}

term.rules.multiplexer_inset = {
  priority = 20,
  match = { in_mux = true },
  apply = {
    ["window.padding"] = 0,
    layout = {
      inset_cells = { top = 0, right = 1, bottom = 1, left = 0 },
    },
  },
  on_enter = function()
    term.ui.overlays.set("mux_badge", {
      kind = "anchored",
      anchor = "bottom_right",
      text = " MUX ",
      fg = "#1a1b26",
      bg = "#7aa2f7",
      visible = true,
    })
  end,
  on_leave = function()
    term.ui.overlays.remove("mux_badge")
  end,
}

term.rules.neovim_focus = {
  priority = 30,
  match = { fg_proc = "nvim" },
  apply = {
    ["window.padding"] = 0,
    ["window.opacity"] = 100,
    ["cursor.shape"] = "block",
  },
}

term.rules.ssh_guard = {
  priority = 25,
  match = { in_ssh = true },
  on_enter = function()
    term.ui.toast("SSH session active", { level = "warn", duration_ms = 2500 })
  end,
}
