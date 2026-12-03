# The automatic login on the first screen starts the display, and with it Hachi Studio.
# Other screens (Ctrl+Alt+F2...) get an ordinary shell.
if [ "$(tty)" = /dev/tty1 ] && [ -z "${DISPLAY:-}" ]; then
    exec startx /usr/lib/hachi-studio/session -- -nolisten tcp -s 0 -dpms -keeptty \
        >/run/hachi/session.log 2>&1
fi
