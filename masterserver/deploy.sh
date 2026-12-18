#!/usr/bin/env bash
# Deploy the static Linux master server binary to a Debian or Alpine host.
#
# Usage: deploy.sh <debian|alpine> <host[:port]> [user]
#
# Examples:
#   ./deploy.sh alpine 192.168.100.113
#   ./deploy.sh alpine 192.168.100.113:2222
#   ./deploy.sh debian 192.168.100.113:22 root
#
# Assumes SSH key authentication for [user]@host (default user: root, default
# port: 22). Build the binary first with `go build` for linux/amd64; see
# README.md. Set MASTER_BIN to override the binary path, SSH_USER to override
# the default user.
set -euo pipefail

usage() {
	echo "Usage: $0 <debian|alpine> <host[:port]> [user]" >&2
	echo "Example: $0 alpine 192.168.100.113   # port defaults to 22" >&2
	exit 2
}

if [ "$#" -lt 2 ] || [ "$#" -gt 3 ]; then
	usage
fi

distro="$1"
target="$2"
case "$distro" in
	debian|alpine) ;;
	*)
		echo "error: distro must be 'debian' or 'alpine', got '$distro'" >&2
		usage
		;;
esac

if [ -z "$target" ]; then
	usage
fi
if [[ "$target" == *:* ]]; then
	host="${target%:*}"
	port="${target##*:}"
else
	host="$target"
	port=22
fi
if ! [[ "$port" =~ ^[0-9]+$ ]] || [ "$port" -lt 1 ] || [ "$port" -gt 65535 ]; then
	echo "error: invalid port '$port' in '$target'" >&2
	exit 2
fi
if [ -z "$host" ]; then
	echo "error: missing host in '$target'" >&2
	exit 2
fi

user="${3:-${SSH_USER:-root}}"

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd "$script_dir/.." && pwd)"
bin="${MASTER_BIN:-$repo_root/dist/linux/bo1zm-master}"
config="$script_dir/bo1zm-master.conf.example"

if [ "$distro" = "debian" ]; then
	service_file="$script_dir/debian/bo1zm-master.service"
	service_name="bo1zm-master.service"
else
	service_file="$script_dir/alpine/bo1zm-master.initd"
	service_name="bo1zm-master.initd"
fi

for f in "$bin" "$config" "$service_file"; do
	if [ ! -f "$f" ]; then
		echo "error: missing file: $f" >&2
		if [ "$f" = "$bin" ]; then
			echo "Build it first (see README.md cross-compile section):" >&2
			echo "  GOOS=linux GOARCH=amd64 CGO_ENABLED=0 go build -trimpath -ldflags '-s -w' -o ../dist/linux/bo1zm-master ." >&2
		fi
		exit 1
	fi
done

ssh_opts=(-o BatchMode=yes -o StrictHostKeyChecking=accept-new -o ConnectTimeout=10)
scp_opts=(-q -o BatchMode=yes -o StrictHostKeyChecking=accept-new -o ConnectTimeout=10)

echo "Deploying bo1zm-master ($distro) to $user@$host:$port"

remote_tmp="/tmp/bo1zm-master-deploy.$$"
ssh "${ssh_opts[@]}" -p "$port" "$user@$host" "mkdir -p '$remote_tmp'"

cleanup() {
	ssh "${ssh_opts[@]}" -p "$port" "$user@$host" "rm -rf '$remote_tmp'" >/dev/null 2>&1 || true
}
trap cleanup EXIT

scp "${scp_opts[@]}" -P "$port" "$bin" "$user@$host:$remote_tmp/bo1zm-master"
scp "${scp_opts[@]}" -P "$port" "$config" "$user@$host:$remote_tmp/bo1zm-master.conf.example"
scp "${scp_opts[@]}" -P "$port" "$service_file" "$user@$host:$remote_tmp/$service_name"

ssh "${ssh_opts[@]}" -p "$port" "$user@$host" "sh -s -- '$distro' '$remote_tmp'" <<'REMOTE'
set -eu
distro="$1"
tmp="$2"

SUDO=""
if [ "$(id -u)" -ne 0 ]; then
	SUDO="sudo"
fi

$SUDO mkdir -p /opt/bo1zm-master /etc/bo1zm-master

# Replace the binary atomically so a running instance is not corrupted.
$SUDO cp "$tmp/bo1zm-master" /opt/bo1zm-master/bo1zm-master.new
$SUDO chmod 0755 /opt/bo1zm-master/bo1zm-master.new
$SUDO mv /opt/bo1zm-master/bo1zm-master.new /opt/bo1zm-master/bo1zm-master

if [ ! -f /etc/bo1zm-master/bo1zm-master.conf ]; then
	$SUDO cp "$tmp/bo1zm-master.conf.example" /etc/bo1zm-master/bo1zm-master.conf
	$SUDO chmod 0644 /etc/bo1zm-master/bo1zm-master.conf
	echo "Installed default config: /etc/bo1zm-master/bo1zm-master.conf"
else
	echo "Keeping existing config: /etc/bo1zm-master/bo1zm-master.conf"
fi

if [ "$distro" = "debian" ]; then
	$SUDO mkdir -p /etc/systemd/system
	$SUDO cp "$tmp/bo1zm-master.service" /etc/systemd/system/bo1zm-master.service
	$SUDO chmod 0644 /etc/systemd/system/bo1zm-master.service
	$SUDO systemctl daemon-reload
	$SUDO systemctl enable bo1zm-master.service >/dev/null
	$SUDO systemctl restart bo1zm-master.service
	$SUDO systemctl --no-pager --lines=5 status bo1zm-master.service || true
else
	$SUDO mkdir -p /etc/init.d
	$SUDO cp "$tmp/bo1zm-master.initd" /etc/init.d/bo1zm-master
	$SUDO chmod 0755 /etc/init.d/bo1zm-master
	$SUDO rc-update add bo1zm-master default >/dev/null
	if $SUDO rc-service bo1zm-master status >/dev/null 2>&1; then
		$SUDO rc-service bo1zm-master restart
	else
		$SUDO rc-service bo1zm-master start
	fi
	$SUDO rc-service bo1zm-master status || true
fi

rm -rf "$tmp"
REMOTE

echo "Deployed. Health check (if HTTP port is reachable): http://$host:8000/health"
