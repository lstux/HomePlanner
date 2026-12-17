#!/bin/sh
set -e
if ! getent passwd homeplanner-relay >/dev/null; then
    useradd --system --no-create-home --home-dir /var/lib/homeplanner-relay --shell /usr/sbin/nologin homeplanner-relay
fi
mkdir -p /var/lib/homeplanner-relay
chown homeplanner-relay:homeplanner-relay /var/lib/homeplanner-relay
chmod 0750 /var/lib/homeplanner-relay
if [ -d /run/systemd/system ]; then
    systemctl daemon-reload || true
    # Mise à jour : on redémarre ; première installation : on laisse l'administrateur configurer puis démarrer.
    if systemctl is-active --quiet homeplanner-relay; then systemctl restart homeplanner-relay || true; fi
fi
echo "homeplanner-relay installé. Étapes suivantes : voir /usr/share/doc/homeplanner-relay/README.md"
