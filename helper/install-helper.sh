#!/bin/sh
# HeySticky Helper for AI Usage (macOS). Paste into Terminal with the Sticky plugged in and on Apps › AI Usage:
#   curl -fsSL https://github.com/TaDuy2005/heysticky/releases/latest/download/install-helper.sh | sh
# Remove it:
#   curl -fsSL https://github.com/TaDuy2005/heysticky/releases/latest/download/install-helper.sh | sh -s uninstall
# It copies heysticky_helper.py to ~/.heysticky, pairs with the Sticky over the USB cable, and starts the helper
# at login (a LaunchAgent). Nothing runs as root.
set -eu
BASE="${HEYSTICKY_BASE:-https://github.com/TaDuy2005/heysticky/releases/latest/download}"
DIR="$HOME/.heysticky"
LABEL=com.heysticky.helper
PLIST="$HOME/Library/LaunchAgents/$LABEL.plist"
PY=/usr/bin/python3
DOMAIN="gui/$(id -u)"

if [ "$(uname)" != Darwin ]; then
  echo "HeySticky Helper runs on macOS for now."
  exit 1
fi

if [ "${1:-}" = uninstall ]; then
  launchctl bootout "$DOMAIN/$LABEL" 2>/dev/null || true
  rm -f "$PLIST"
  rm -rf "$DIR"
  echo "HeySticky Helper removed. To pair again, run the install command with AI Usage open on the Sticky."
  exit 0
fi

if ! "$PY" -c 'import ssl' >/dev/null 2>&1; then
  echo "Python 3 is missing. Run: xcode-select --install"
  echo "When Apple's Command Line Tools are installed, run this command again."
  exit 1
fi

mkdir -p "$DIR"
chmod 700 "$DIR"
curl -fsSL "$BASE/heysticky_helper.py" -o "$DIR/heysticky_helper.py.new"
mv "$DIR/heysticky_helper.py.new" "$DIR/heysticky_helper.py"

launchctl bootout "$DOMAIN/$LABEL" 2>/dev/null || true  # an older copy may hold the port
"$PY" -I "$DIR/heysticky_helper.py" pair

mkdir -p "$HOME/Library/LaunchAgents"
cat > "$PLIST" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>Label</key><string>$LABEL</string>
  <key>ProgramArguments</key>
  <array><string>$PY</string><string>-I</string><string>$DIR/heysticky_helper.py</string><string>run</string></array>
  <key>RunAtLoad</key><true/>
  <key>KeepAlive</key><true/>
  <key>StandardOutPath</key><string>$DIR/helper.log</string>
  <key>StandardErrorPath</key><string>$DIR/helper.log</string>
</dict>
</plist>
EOF
launchctl bootstrap "$DOMAIN" "$PLIST"
echo "HeySticky Helper is running and starts with your Mac."
