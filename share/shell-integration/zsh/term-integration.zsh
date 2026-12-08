# Zsh shell integration for term (OSC 7, OSC 133 A/B/C/D, cursor, title).
if [[ -n "${_TERM_ZSH_INTEGRATION_LOADED:-}" ]]; then
    return 0
fi
_TERM_ZSH_INTEGRATION_LOADED=1

autoload -Uz add-zsh-hook

_term_urlencode() {
    emulate -L zsh
    local s="$1" out="" i ch
    local LC_ALL=C
    for (( i = 1; i <= ${#s}; i++ )); do
        ch="${s[i]}"
        if [[ "$ch" == [a-zA-Z0-9._~/-] ]]; then
            out+="$ch"
        else
            out+=$(printf '%%%02X' "'$ch")
        fi
    done
    print -rn -- "$out"
}

_term_in_cmd=0

_term_preexec() {
    _term_in_cmd=1
    local cmd="$1"
    local enc="$(_term_urlencode "$cmd")"
    print -rn -- $'\e]133;C;cmdline_url='"${enc}"$'\e\\'
    if [[ "${TERM_SHELL_INTEGRATION:-}" != *no-cursor* ]]; then
        print -rn -- $'\e[1 q'
    fi
    if [[ "${TERM_SHELL_INTEGRATION:-}" != *no-title* ]]; then
        print -rn -- $'\e]0;'"${cmd}"$'\e\\'
    fi
}

_term_precmd() {
    local exit_code=$?
    if (( _term_in_cmd )); then
        print -rn -- $'\e]133;D;'"${exit_code}"$'\e\\'
        _term_in_cmd=0
    fi
    local enc_pwd="$(_term_urlencode "$PWD")"
    print -rn -- $'\e]7;file://'"${HOST:-localhost}${enc_pwd}"$'\e\\'
    if [[ "${TERM_SHELL_INTEGRATION:-}" != *no-cursor* ]]; then
        print -rn -- $'\e[5 q'
    fi
    if [[ "${TERM_SHELL_INTEGRATION:-}" != *no-title* ]]; then
        print -rn -- $'\e]0;'"${PWD/#$HOME/~}"$'\e\\'
    fi
    if [[ "$PROMPT" != *"133;A"* ]]; then
        PROMPT="%{"$'\e]133;A;k=i;cl=line\e\\'"%}${PROMPT}%{"$'\e]133;B\e\\'"%}"
    fi
}

add-zsh-hook preexec _term_preexec
add-zsh-hook precmd _term_precmd
_term_precmd
