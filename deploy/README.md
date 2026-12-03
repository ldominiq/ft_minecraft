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

Prerequisites:
- the DNS record (type `A`) of your domain points to `195.15.253.204`.
  Check it with `dig +short your.domain.com`;
- ports **TCP 80 and 443** are open in your hosting provider's firewall
  (Let's Encrypt connects on port 80 to verify that you own the domain).

Then a single command (it asks for an email for expiry warnings):

```bash
sudo ./deploy/setup-vps.sh your.domain.com
```

The certificate renews automatically. To check that renewal works:

```bash
sudo certbot renew --dry-run
```

Running `setup-vps.sh` again later (to update the website) keeps the HTTPS
config: the script detects that certbot manages it.
