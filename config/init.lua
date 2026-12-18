-- term configuration (Lua 5.4 via embedded luna)
local term = require("term")

-- Theme (built-in name, custom theme in term.themes, or dark/light pair).
term.theme = { dark = "tokyonight", light = "tokyonight-day" }

-- Font settings.
term.font.family = "monospace"
term.font.size = 15
term.font.features = { "calt", "liga" }

-- Window settings.
term.window.padding = 12
term.window.opacity = 100
term.window.blur = true
term.window.confirm_close = true
term.window.scrollbar = "auto"

-- Cursor settings.
term.cursor.shape = "block"
term.cursor.click_to_move = true

-- Clipboard and selection.
term.clipboard.paste_protection = true
term.clipboard.quote_urls_at_prompt = true
term.selection.copy_on_select = "clipboard"

-- Keybindings (keyed map: accepts action strings, Lua closures, or false to unbind).
term.keys["ctrl+shift+r"] = "reload_config"

-- Dynamic live watchers, context rules, spatial OSC hooks, and kittens live in config/plugins/:
--   term.watch.json("~/.cache/lule/colors.json", function(ev)
--     if ev.data then term.color.apply_wal(ev.data, { derive_selection = true }) end
--   end)
--   term.rules.mux = {
--     match = { in_mux = true },
--     apply = { layout = { inset_cells = { right = 1, bottom = 1 } } },
--   }
--   term.on.osc({ code = 44901, row = { 0, 2 } }, function(ev)
--     return { handled = true, reply = "\27]44901;ack\7" }
--   end)
