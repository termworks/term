# Bash rcfile bootstrap for term shell integration.
if [ -r /etc/bash.bashrc ]; then
    . /etc/bash.bashrc
fi
if [ -r "$HOME/.bashrc" ]; then
    . "$HOME/.bashrc"
fi
if [ -n "$TERM_RESOURCES_DIR" ] && [ -r "$TERM_RESOURCES_DIR/shell-integration/bash/term-integration.bash" ]; then
    . "$TERM_RESOURCES_DIR/shell-integration/bash/term-integration.bash"
fi
