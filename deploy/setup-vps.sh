#!/usr/bin/env bash
# ---------------------------------------------------------------------------
# One-time setup of the VPS: website (nginx) + game server as a service.
# Safe to run again (e.g. after a git pull, to update the website).
#
#   cd /home/ubuntu/ft_minecraft
#   sudo ./deploy/setup-vps.sh
# ---------------------------------------------------------------------------
set -euo pipefail

if [[ "$(id -u)" -ne 0 ]]; then
    echo "Run me with sudo:  sudo ./deploy/setup-vps.sh"
    exit 1
fi

cd "$(dirname "$0")/.."   # repository root
WEB=/var/www/ft_minecraft
GAME_USER=ubuntu

echo "==> 1/4 Installing nginx"
if ! command -v nginx > /dev/null; then
    apt-get update
    apt-get install -y nginx
fi

echo "==> 2/4 Copying the website to $WEB"
./deploy/install-web.sh "$WEB"
# The game server (running as $GAME_USER) must be able to write status.json there
chown -R "$GAME_USER":"$GAME_USER" "$WEB"

echo "==> 3/4 Configuring nginx"
cp deploy/nginx-ft-minecraft.conf /etc/nginx/sites-available/ft_minecraft
ln -sf /etc/nginx/sites-available/ft_minecraft /etc/nginx/sites-enabled/ft_minecraft
rm -f /etc/nginx/sites-enabled/default     # the "Welcome to nginx" page
nginx -t
systemctl enable --now nginx
systemctl reload nginx

# Open the firewall if ufw is active: HTTP/HTTPS for the website, UDP for the game
if command -v ufw > /dev/null && ufw status | grep -q "Status: active"; then
    ufw allow 'Nginx Full'
    ufw allow 1234/udp
fi

echo "==> 4/4 Installing the game server service"
cp deploy/ft-minecraft.service /etc/systemd/system/ft-minecraft.service
systemctl daemon-reload
systemctl enable ft-minecraft   # start on boot

echo
echo "Done. Open this address in a browser: $(hostname -I | awk '{print $1}')"
echo "Start the game server with:  sudo systemctl start ft-minecraft"
echo "(stop any server you started by hand first, see deploy/README.md)"
