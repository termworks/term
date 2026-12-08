# Fish shell integration for term (OSC 7, OSC 133 A/B/C/D, cursor, title).
if not status is-interactive
    exit 0
end
if set -q _TERM_FISH_INTEGRATION_LOADED
    exit 0
end
set -g _TERM_FISH_INTEGRATION_LOADED 1

function _term_emit_cwd --on-variable PWD
    set -l enc (string escape --style=url -- "$PWD" 2>/dev/null; or echo "$PWD")
    printf '\e]7;file://%s%s\e\\' "$hostname" "$enc"
end

function _term_on_prompt --on-event fish_prompt
    _term_emit_cwd
    if not string match -q '*no-cursor*' -- "$TERM_SHELL_INTEGRATION"
        printf '\e[5 q'
    end
    if not string match -q '*no-title*' -- "$TERM_SHELL_INTEGRATION"
        printf '\e]0;%s\e\\' (prompt_pwd)
    end
    printf '\e]133;A;k=i;cl=line\e\\'
end

function _term_on_preexec --on-event fish_preexec
    set -l cmd "$argv[1]"
    set -l enc (string escape --style=url -- "$cmd" 2>/dev/null; or echo "$cmd")
    printf '\e]133;B\e\\\e]133;C;cmdline_url=%s\e\\' "$enc"
    if not string match -q '*no-cursor*' -- "$TERM_SHELL_INTEGRATION"
        printf '\e[1 q'
    end
    if not string match -q '*no-title*' -- "$TERM_SHELL_INTEGRATION"
        printf '\e]0;%s\e\\' "$cmd"
    end
end

function _term_on_postexec --on-event fish_postexec
    printf '\e]133;D;%d\e\\' "$status"
end

_term_emit_cwd
