-- term build recipes for oslo make.

local make = oslo.make

local NAME = "term"
local VERSION = (function()
  local tag = oslo.run{ "git", "describe", "--tags", "--abbrev=0", capture = true }
  if tag.ok then
    local v = (tag.out or ""):match("^%s*v?([^%s]+)")
    if v then return v end
  end
  local f = io.open("build.fol", "r")
  if f then
    local text = f:read("*a")
    f:close()
    local v = text:match('version%s*=%s*"([^"]+)"')
    if v then return v end
  end
  return "0.1.0"
end)()
local PREFIX = os.getenv("PREFIX") or (os.getenv("HOME") .. "/.local")
local PROFILE = os.getenv("PROFILE") or "release"

------------------------------------------------------------------ reporting

local function dim(text)
  return oslo.ui.style(text, { dim = true })
end

local function line(label, value)
  print(dim(oslo.ui.pad(label, 8)) .. value)
end

local function grouped(n)
  local text = tostring(math.floor(n))
  local out = text:sub(-3)
  local at = #text - 3
  while at > 0 do
    out = text:sub(math.max(1, at - 2), at) .. "," .. out
    at = at - 3
  end
  return out
end

local function linkage(path)
  local segments = oslo.run{ "readelf", "-l", path, capture = true }
  if not segments.ok then return nil end
  local dynamic = oslo.run{ "readelf", "-d", path, capture = true }
  if (segments.out or ""):find("program interpreter") or (dynamic.out or ""):find("NEEDED") then
    return "dynamic"
  end
  return "static"
end

local function report(path)
  local stat = oslo.fs.stat(path)
  if not stat then return end
  local megabytes = ("%.2f MB"):format(stat.size / 1048576)

  print("")
  print(oslo.ui.title(("%s %s   %s"):format(NAME, VERSION, megabytes)))
  line("binary", path)
  line("size", megabytes .. dim("   " .. grouped(stat.size) .. " bytes"))

  local kind = linkage(path)
  if kind == "static" then
    line("linking", oslo.ui.style("✓ static", { fg = "green" }) ..
                    dim("   no runtime dependencies"))
  elseif kind == "dynamic" then
    line("linking", oslo.ui.style("dynamic", { fg = "yellow" }) ..
                    dim("   needs a matching libc on the target machine"))
  end
  print("")
end

local function need(tool, why)
  assert(oslo.run{ "sh", "-c", "command -v " .. tool, capture = true }.ok, why)
end

local function fol_sources()
  local found = oslo.run{ "find", "build.fol", "src", "test", "-type", "f", "-name", "*.fol", capture = true }
  local files = {}
  for path in (found.out or ""):gmatch("[^\n]+") do
    files[#files + 1] = path
  end
  table.sort(files)
  return files
end

------------------------------------------------------------------ metadata

make.recipe{
  name = "version",
  desc = "what this checkout calls itself",
  run = function() print(("%s v%s"):format(NAME, VERSION)) end,
}

make.recipe{
  name = "release",
  desc = "cut a version: --type patch | minor | major | M.m.p",
  params = { { "--type", desc = "patch | minor | major | M.m.p" } },
  run = function(a)
    need("git-rel", "git-rel is not installed; install it first")
    assert(type(a.type) == "string",
           "which release? make release --type patch|minor|major|M.m.p")
    sh.git("rel", a.type)
  end,
}

make.recipe{
  name = "changelog",
  desc = "regenerate CHANGELOG.md",
  run = function()
    need("git-cliff", "git-cliff is not installed; install it first")
    sh.git("cliff", "-o", "CHANGELOG.md")
  end,
}

------------------------------------------------------------------ configuration

local function project_root()
  local top = oslo.run{ "git", "rev-parse", "--show-toplevel", capture = true }
  local path = top.ok and (top.out or ""):match("^%s*(.-)%s*$") or ""
  if path ~= "" then return path end
  return oslo.sys.pwd()
end

make.recipe{
  name = "configs",
  desc = "install config/ into $XDG_CONFIG_HOME/term",
  params = { { "--dest", desc = "somewhere other than the config directory" } },
  run = function(a)
    local top = project_root()
    local source = top .. "/config"
    if not oslo.fs.stat(source .. "/") then
      print("no config/ in " .. top .. "; nothing to install")
      return
    end
    need("rsync", "rsync is not installed; install it first")

    local dest = a.dest
    if not dest then
      local config = os.getenv("XDG_CONFIG_HOME")
      if not config or config == "" then config = os.getenv("HOME") .. "/.config" end
      dest = config .. "/" .. NAME
    end
    sh.mkdir("-p", dest)

    local synced = 0
    for _, path in ipairs(oslo.fs.glob(source .. "/*")) do
      local name = oslo.path.name(path)
      if oslo.fs.stat(path .. "/") then
        sh.mkdir("-p", dest .. "/" .. name)
        sh.rsync("-a", "--delete", path .. "/", dest .. "/" .. name .. "/")
      else
        sh.rsync("-a", path, dest .. "/" .. name)
      end
      synced = synced + 1
    end
    print(("%d entr%s -> %s"):format(synced, synced == 1 and "y" or "ies", dest))
  end,
}

---------------------------------------------------------------------------- fol

local function pkg_lib_path(pkg_name, soname)
  local res = oslo.run{ "pkg-config", "--variable=libdir", pkg_name, capture = true }
  if res.ok then
    local dir = (res.out or ""):match("^%s*(.-)%s*$")
    if dir ~= "" then
      local full = dir .. "/" .. soname
      if oslo.fs.stat(full) then return full end
    end
  end
  local ldp = os.getenv("LD_LIBRARY_PATH") or ""
  for dir in ldp:gmatch("[^:]+") do
    local full = dir .. "/" .. soname
    if oslo.fs.stat(full) then return full end
  end
  return ""
end

local function ensure_native()
  local cflags_res = oslo.run{
    "pkg-config", "--cflags", "freetype2", "fontconfig", "xkbcommon", "libdrm", "libseat", "libudev", "egl", "glesv2", "gbm",
    capture = true,
  }
  assert(cflags_res.ok, "pkg-config failed for native platform headers")
  local base = { "gcc", "-std=c11", "-O2", "-fPIC", "-Wall", "-Wextra", "-Werror" }
  local lib_defs = {
    { "TERM_LIB_FT", "freetype2", "libfreetype.so.6" },
    { "TERM_LIB_FC", "fontconfig", "libfontconfig.so.1" },
    { "TERM_LIB_HB", "harfbuzz", "libharfbuzz.so.0" },
    { "TERM_LIB_XKB", "xkbcommon", "libxkbcommon.so.0" },
    { "TERM_LIB_DRM", "libdrm", "libdrm.so.2" },
    { "TERM_LIB_SEAT", "libseat", "libseat.so.1" },
    { "TERM_LIB_UDEV", "libudev", "libudev.so.1" },
    { "TERM_LIB_PAM", "pam", "libpam.so.0" },
    { "TERM_LIB_EGL", "egl", "libEGL.so.1" },
    { "TERM_LIB_GLES", "glesv2", "libGLESv2.so.2" },
    { "TERM_LIB_GBM", "gbm", "libgbm.so.1" },
    { "TERM_LIB_Z", "zlib", "libz.so.1" },
    { "TERM_LIB_PNG", "libpng", "libpng16.so.16" },
    { "TERM_LIB_TURBOJPEG", "libturbojpeg", "libturbojpeg.so.0" },
    { "TERM_LIB_SYSTEMD", "libsystemd", "libsystemd.so.0" },
  }
  for _, entry in ipairs(lib_defs) do
    local path = pkg_lib_path(entry[2], entry[3])
    if path == "" and entry[1] == "TERM_LIB_SYSTEMD" then
      path = pkg_lib_path("libudev", entry[3])
    end
    if path ~= "" then
      base[#base + 1] = "-D" .. entry[1] .. '="' .. path .. '"'
    end
  end
  for flag in (cflags_res.out or ""):gmatch("%S+") do
    base[#base + 1] = flag
  end
  local sources = { "native/platform.c", "native/gpu.c", "native/shaders.c", "native/sprites.c", "native/media.c", "native/dbus.c" }
  local objs = {}
  for _, src in ipairs(sources) do
    local obj = src:gsub("%.c$", ".o")
    local cmd = {}
    for _, v in ipairs(base) do cmd[#cmd + 1] = v end
    cmd[#cmd + 1] = "-c"
    cmd[#cmd + 1] = src
    cmd[#cmd + 1] = "-o"
    cmd[#cmd + 1] = obj
    assert(oslo.run(cmd).ok, "failed to compile " .. src)
    objs[#objs + 1] = obj
  end
  local ar_args = { "rcs", "native/libterm_platform.a" }
  for _, obj in ipairs(objs) do ar_args[#ar_args + 1] = obj end
  sh.ar(table.unpack(ar_args))
  for _, obj in ipairs(objs) do sh.rm("-f", obj) end
end

local function ensure_terminfo()
  local src = "share/terminfo/xterm-term.terminfo"
  if not oslo.fs.stat(src) then return end
  local has_tic = oslo.run{ "sh", "-c", "command -v tic", capture = true }
  if not has_tic.ok then return end
  oslo.run{ "tic", "-x", "-o", "share/terminfo", src }
end

make.recipe{
  name = "terminfo",
  desc = "compile share/terminfo/xterm-term.terminfo",
  run = function()
    need("tic", "tic (ncurses) is required to compile xterm-term.terminfo")
    sh.tic("-x", "-o", "share/terminfo", "share/terminfo/xterm-term.terminfo")
    print("compiled -> share/terminfo/x/xterm-term")
  end,
}

local function make_portable(path)
  local has_pe = oslo.run{ "sh", "-c", "command -v patchelf", capture = true }
  if not has_pe.ok then return end
  oslo.run{ "patchelf", "--set-interpreter", "/lib64/ld-linux-x86-64.so.2", "--remove-rpath", path }
end

make.recipe{
  name = "build",
  desc = "the binary",
  run = function()
    ensure_native()
    ensure_terminfo()
    sh.fol("code", "--profile", PROFILE, "build")
    make_portable(".fol/install/bin/" .. NAME)
    report(".fol/install/bin/" .. NAME)
  end,
}
make.alias("b", "build")

make.recipe{
  name = "run",
  desc = "run it: bare words pass through, flags go in --args",
  params = { { "--args", desc = "a quoted argument string, for arguments starting with a dash" } },
  run = function(a)
    ensure_native()
    local argv = { "code", "--profile", PROFILE, "run", "--" }
    for _, word in ipairs(a.rest or {}) do argv[#argv + 1] = word end
    if type(a.args) == "string" then
      for word in a.args:gmatch("%S+") do argv[#argv + 1] = word end
    end
    sh.fol(table.unpack(argv))
  end,
}
make.alias("r", "run")

make.recipe{
  name = "test",
  desc = "the suite",
  run = function()
    ensure_native()
    sh.fol("code", "test")
  end,
}
make.alias("t", "test")

make.recipe{
  name = "check",
  desc = "typecheck and verify proofs without building",
  run = function()
    ensure_native()
    sh.fol("code", "check")
  end,
}
make.alias("vet", "check")

make.recipe{
  name = "fmt",
  desc = "format the sources",
  run = function()
    for _, path in ipairs(fol_sources()) do
      sh.fol("tool", "format", path)
    end
  end,
}

make.recipe{
  name = "fmt-check",
  desc = "fail if anything is unformatted",
  run = function()
    local tmp = oslo.run{ "mktemp", "-d", capture = true }
    assert(tmp.ok, "mktemp failed")
    local dir = (tmp.out or ""):match("^%s*(.-)%s*$")
    local dirty = {}
    for i, path in ipairs(fol_sources()) do
      local copy = dir .. "/" .. tostring(i) .. ".fol"
      sh.cp(path, copy)
      local res = oslo.run{ "fol", "tool", "format", copy, capture = true }
      if not res.ok or (res.out or ""):find("changed=true", 1, true) then
        dirty[#dirty + 1] = path
      end
    end
    sh.rm("-rf", dir)
    assert(#dirty == 0, "unformatted files: " .. table.concat(dirty, ", "))
  end,
}

make.recipe{
  name = "clean",
  desc = "remove every build output",
  run = function()
    oslo.run{ "fol", "tool", "clean" }
    sh.rm("-rf", ".fol", NAME, "native/libterm_platform.a", "native/platform.o", "native/gpu.o", "native/shaders.o", "native/sprites.o", "native/media.o", "native/dbus.o")
  end,
}

make.recipe{ name = "compile", desc = "clean, then build", deps = { "clean", "build" } }
make.alias("c", "compile")

make.recipe{
  name = "install",
  desc = "put the binary, terminfo, and shell integration in $PREFIX",
  deps = { "build" },
  run = function()
    sh.install("-d", PREFIX .. "/bin")
    sh.install("-m", "0755", ".fol/install/bin/" .. NAME, PREFIX .. "/bin/" .. NAME)
    if oslo.fs.stat("share/terminfo/x/xterm-term") then
      sh.install("-d", PREFIX .. "/share/terminfo/x")
      sh.install("-m", "0644", "share/terminfo/x/xterm-term", PREFIX .. "/share/terminfo/x/xterm-term")
    end
    if oslo.fs.stat("share/shell-integration/") then
      sh.install("-d", PREFIX .. "/share/term/shell-integration")
      sh.cp("-r", "share/shell-integration/.", PREFIX .. "/share/term/shell-integration/")
    end
    print("installed -> " .. PREFIX .. "/bin/" .. NAME)
  end,
}

make.recipe{
  name = "uninstall",
  desc = "take it back out of $PREFIX/bin",
  run = function() sh.rm("-f", PREFIX .. "/bin/" .. NAME) end,
}

make.recipe{ name = "verify", desc = "the whole local gate", deps = { "fmt-check", "check", "test" } }
make.alias("v", "verify")
