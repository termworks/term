# Zsh ZDOTDIR bootstrap for term shell integration.
if [[ -n "${TERM_ZSH_ZDOTDIR+x}" ]]; then
    export ZDOTDIR="$TERM_ZSH_ZDOTDIR"
    unset TERM_ZSH_ZDOTDIR
else
    unset ZDOTDIR
fi

_term_zdir="${ZDOTDIR:-$HOME}"
if [[ -r "$_term_zdir/.zshenv" ]]; then
    source "$_term_zdir/.zshenv"
fi

if [[ -o interactive && -n "$TERM_RESOURCES_DIR" && -r "$TERM_RESOURCES_DIR/shell-integration/zsh/term-integration.zsh" ]]; then
    autoload -Uz add-zsh-hook
    _term_load_integration() {
        add-zsh-hook -d precmd _term_load_integration
        unfunction _term_load_integration 2>/dev/null
        source "$TERM_RESOURCES_DIR/shell-integration/zsh/term-integration.zsh"
    }
    add-zsh-hook precmd _term_load_integration
fi
unset _term_zdir
