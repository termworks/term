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

-- Keybindings (keyed map: last write wins, false or "unbind" removes a default).
term.keys["ctrl+shift+r"] = "reload_config"

-- Event hooks (repeatable: accepts a Lua function or a shell command string).
-- term.on.title(function(ev)
--     -- ev = { event, pid, tab_id, title, cwd, cols, rows, focused, ... }
-- end)
