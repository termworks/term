# Bash shell integration for term (OSC 7, OSC 133 A/B/C/D, cursor, title).
if [ -n "${_TERM_BASH_INTEGRATION_LOADED:-}" ]; then
    return 0
fi
_TERM_BASH_INTEGRATION_LOADED=1

_term_urlencode() {
    local s="$1" out="" i ch hex
    local LC_ALL=C
    for (( i = 0; i < ${#s}; i++ )); do
        ch="${s:i:1}"
        case "$ch" in
            [a-zA-Z0-9._~/-]) out+="$ch" ;;
            *) printf -v hex '%%%02X' "'$ch"; out+="$hex" ;;
        esac
    done
    printf '%s' "$out"
}

_term_in_cmd=0

_term_preexec() {
    if [ -n "${COMP_LINE:-}" ]; then return; fi
    if [ "$_term_in_cmd" -eq 1 ]; then return; fi
    case "$BASH_COMMAND" in
        _term_prompt_cmd*|"") return ;;
    esac
    _term_in_cmd=1
    local enc
    enc=$(_term_urlencode "$BASH_COMMAND")
    printf '\e]133;C;cmdline_url=%s\e\\' "$enc"
    if [[ "${TERM_SHELL_INTEGRATION:-}" != *no-cursor* ]]; then
        printf '\e[1 q'
    fi
    if [[ "${TERM_SHELL_INTEGRATION:-}" != *no-title* ]]; then
        printf '\e]0;%s\e\\' "$BASH_COMMAND"
    fi
}

_term_prompt_cmd() {
    local status=$?
    if [ "$_term_in_cmd" -eq 1 ]; then
        printf '\e]133;D;%d\e\\' "$status"
        _term_in_cmd=0
    fi
    local host enc_pwd
    host="${HOSTNAME:-localhost}"
    enc_pwd=$(_term_urlencode "$PWD")
    printf '\e]7;file://%s%s\e\\' "$host" "$enc_pwd"
    if [[ "${TERM_SHELL_INTEGRATION:-}" != *no-cursor* ]]; then
        printf '\e[5 q'
    fi
    if [[ "${TERM_SHELL_INTEGRATION:-}" != *no-title* ]]; then
        printf '\e]0;%s\e\\' "${PWD/#$HOME/\~}"
    fi
}

if [[ "$PS1" != *"133;A"* ]]; then
    PS1='\[\e]133;A;k=i;cl=line\a\]'"${PS1}"'\[\e]133;B\a\]'
fi

if [[ "${PROMPT_COMMAND:-}" != *"_term_prompt_cmd"* ]]; then
    if [ -n "${PROMPT_COMMAND:-}" ]; then
        PROMPT_COMMAND="_term_prompt_cmd; ${PROMPT_COMMAND}"
    else
        PROMPT_COMMAND="_term_prompt_cmd"
    fi
fi

trap '_term_preexec' DEBUG
