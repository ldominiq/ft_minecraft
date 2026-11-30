# Deploying on the VPS

Everything below is run **on the VPS**, in `/home/ubuntu/ft_minecraft`.

## First time

```bash
# 1. Get the latest code and rebuild the server
git pull
./build.sh

# 2. Stop the server you started by hand (SIGINT = it saves the world first)
pkill -INT ft_minecraft_server

# 3. Install nginx + website + systemd service
sudo ./deploy/setup-vps.sh

# 4. Start the game server as a service
sudo systemctl start ft-minecraft
```

Website: `http://195.15.253.204/`

## Everyday commands

| What | Command |
|---|---|
| Server status | `sudo systemctl status ft-minecraft` |
| Live logs | `journalctl -u ft-minecraft -f` |
| Restart (after a rebuild) | `sudo systemctl restart ft-minecraft` |
| Stop (saves the world) | `sudo systemctl stop ft-minecraft` |
| Update the website | `sudo ./deploy/setup-vps.sh` |

## Domain name + HTTPS

When the DNS points to the VPS, edit `server_name` in
`/etc/nginx/sites-available/ft_minecraft`, then:

```bash
sudo apt install certbot python3-certbot-nginx
sudo certbot --nginx -d your.domain.com
```
