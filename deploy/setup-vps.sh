#!/usr/bin/env bash
# ---------------------------------------------------------------------------
# One-time setup of the VPS: website (nginx) + game server as a service.
# Safe to run again (e.g. after a git pull, to update the website).
#
#   cd /home/ubuntu/ft_minecraft
#   sudo ./deploy/setup-vps.sh                  # IP only, HTTP
#   sudo ./deploy/setup-vps.sh ton.domaine.com  # domain + HTTPS (certbot)
#
# With a domain, the script also installs certbot and asks Let's Encrypt for
# a free HTTPS certificate (the DNS must already point to this VPS). Certbot
# then renews it automatically every ~60 days.
# ---------------------------------------------------------------------------
set -euo pipefail

if [[ "$(id -u)" -ne 0 ]]; then
    echo "Run me with sudo:  sudo ./deploy/setup-vps.sh"
    exit 1
fi

cd "$(dirname "$0")/.."   # repository root
WEB=/var/www/ft_minecraft
GAME_USER=ubuntu
DOMAIN="${1:-}"
NGINX_SITE=/etc/nginx/sites-available/ft_minecraft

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
# Once certbot has added HTTPS to the nginx config, never overwrite it again
# (that would remove HTTPS). Delete the file by hand if you really want to reset it.
if [[ -f "$NGINX_SITE" ]] && grep -q "managed by Certbot" "$NGINX_SITE"; then
    echo "    HTTPS already configured by certbot, keeping $NGINX_SITE"
else
    cp deploy/nginx-ft-minecraft.conf "$NGINX_SITE"
    if [[ -n "$DOMAIN" ]]; then
        sed -i "s/server_name _;/server_name $DOMAIN;/" "$NGINX_SITE"
    fi
fi
ln -sf "$NGINX_SITE" /etc/nginx/sites-enabled/ft_minecraft
rm -f /etc/nginx/sites-enabled/default     # the "Welcome to nginx" page
nginx -t
systemctl enable --now nginx
systemctl reload nginx

# Open the firewall if ufw is active: HTTP/HTTPS for the website, UDP for the game
if command -v ufw > /dev/null && ufw status | grep -q "Status: active"; then
    ufw allow 'Nginx Full'
    ufw allow 1234/udp
fi

if [[ -n "$DOMAIN" ]] && ! grep -q "managed by Certbot" "$NGINX_SITE"; then
    echo "==> HTTPS certificate for $DOMAIN (certbot will ask for an email)"
    apt-get install -y certbot python3-certbot-nginx
    # --redirect: http:// visitors are sent to https:// automatically
    certbot --nginx -d "$DOMAIN" --redirect
fi

echo "==> 4/4 Installing the game server service"
cp deploy/ft-minecraft.service /etc/systemd/system/ft-minecraft.service
systemctl daemon-reload
systemctl enable ft-minecraft   # start on boot

echo
if [[ -n "$DOMAIN" ]]; then
    echo "Done. Website: $DOMAIN"
else
    echo "Done. Open this address in a browser: $(hostname -I | awk '{print $1}')"
fi
echo "Start the game server with:  sudo systemctl start ft-minecraft"
echo "(stop any server you started by hand first, see deploy/README.md)"
