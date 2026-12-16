# In-Band DCS Commands & `--match` Expressions

## In-Band DCS Remote Control

When `allow_remote_control` is `"yes"` or `"password"`, programs running **inside** the PTY (including over SSH) can issue remote control commands in-band without access to the host Unix socket by emitting a Device Control String (DCS) prefixed with **`@term-cmd`**:

![In-Band DCS Wire Frame & Boolean --match Window Selectors](images/rc-dcs-match.png)

```text
ESC P @term-cmd <json> ESC \
```

> **Note**: `term` uses the **`@term-cmd`** prefix (not `@kitty-cmd`). In-band DCS commands are **always rejected** when `allow_remote_control = "socket-only"` or `"no"`.

### Request Format

```json
{
  "cmd": "set-window-title",
  "version": [0, 3, 13],
  "payload": { "title": "deploy-prod" },
  "password": "optional-when-password-mode",
  "no_response": false
}
```

### Reply Format

Unless `"no_response": true` is set, `term` writes a matching DCS reply back to the PTY:

```text
ESC P @term-cmd {"ok":true,"data":...} ESC \
```

On error (unauthorized, invalid JSON, unknown command, or blocked under `socket-only`):

```text
ESC P @term-cmd {"ok":false,"error":"..."} ESC \
```

### Shell Example

```bash
printf '\033P@term-cmd{"cmd":"set-background-opacity","payload":{"opacity":0.85},"no_response":true}\033\\'
```

---

## `--match` / `-m` Query Expression DSL

Commands like `ls`, `get-text`, `send-text`, `set-colors`, `focus-tab`, and `close-window` accept a `--match` (`-m`) filter expression to target specific windows or tabs.

### Grammar

The matcher supports full boolean logic with parentheses, standard precedence (`not` > `and` > `or`), and Thompson NFA regular expressions:

```text
expr  := term ( 'or' term )*
term  := factor ( 'and' factor )*
factor := 'not' factor | '(' expr ')' | atom
atom  := field ':' value
```

### Supported Match Fields

| Field | Syntax | Description |
| --- | --- | --- |
| `id` | `id:<int>` | Exact numeric window/tab ID |
| `pid` | `pid:<int>` | Exact child shell or foreground process PID |
| `title` | `title:<regex>` | Regex match against window title |
| `cwd` | `cwd:<regex>` | Regex match against current working directory |
| `cmdline` / `fg` | `cmdline:<regex>` or `fg:<regex>` | Regex match against foreground process name or command line |
| `state` | `state:<flag>` | Exact state predicate (see below) |
| `var` | `var:<key>` or `var:<key>=<regex>` | Presence or regex match against OSC 1337 user variables |

### `state:` Predicates

| Value | Matches when... |
| --- | --- |
| `focused` | Window currently holds Wayland keyboard focus |
| `unfocused` | Window does not hold keyboard focus |
| `active` | Tab/window is the active slot |
| `inactive` | Tab/window is in the background |
| `alt` | Alternate screen buffer is active (`?47`/`?1047`/`?1049`) |
| `running` | A foreground command is actively running (not idle at prompt) |
| `prompt` | Shell is idle at an OSC 133 prompt |

### Examples

```bash
# Any unfocused window running nvim in /home/user/code
term @ ls -m 'state:unfocused and fg:nvim and cwd:^/home/user/code'

# Windows tagged with user variable env=prod that are not in alt-screen
term @ set-colors -m 'var:env=prod and not state:alt' background=#1f0e0e

# Either PID 4210 or title matching "logs"
term @ get-text -m 'pid:4210 or title:logs'
```
