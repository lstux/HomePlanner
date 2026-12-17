#!/bin/sh
set -e
# Désinstallation (pas mise à jour) : on arrête le service. Les foyers (/var/lib/homeplanner-relay) sont conservés.
case "$1" in
    remove|0)
        if [ -d /run/systemd/system ]; then
            systemctl disable --now homeplanner-relay >/dev/null 2>&1 || true
        fi
        ;;
esac
