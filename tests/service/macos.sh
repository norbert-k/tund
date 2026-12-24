#!/bin/sh
# Installs the service on a throwaway Mac and plays a friend's PC. Not meant for your own Mac.
#   sudo tests/service/macos.sh dist/TunD.app/Contents/MacOS/tund-cli
set -eu
cli=$1
here=$(cd "$(dirname "$0")" && pwd)

mkdir -p /usr/local/bin
cat > /usr/local/bin/tailscale <<'EOF'
#!/bin/sh
echo "100.64.1.2  this-mac  me@  macOS  -"
echo "100.64.1.1  friend-pc  friend@  windows  -"
EOF
chmod +x /usr/local/bin/tailscale
ifconfig lo0 alias 100.64.1.1/32
ifconfig lo0 alias 100.64.1.2/32

"$cli" install
result=0
python3 "$here/peer_test.py" || result=1
[ $result = 0 ] || tail -20 /var/log/tund.log

"$cli" install # an update
sleep 3
/bin/launchctl print system/io.github.norbert-k.tund | grep -q 'state = running' ||
    { echo "::error::not running after an update"; result=1; }
"$cli" uninstall
if [ -e "/Library/Application Support/TunD" ] || /bin/launchctl print system/io.github.norbert-k.tund >/dev/null 2>&1; then
    echo "::error::uninstall left something behind"
    result=1
fi
exit $result
