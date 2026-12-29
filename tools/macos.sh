#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
bin=${1:-$(swift build -c release --scratch-path .build/swift --show-bin-path)}
app="dist/Hex War II.app"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources" .build/HexWar.iconset
cp "$bin/HexWar" "$app/Contents/MacOS/HexWar"
cp "$bin/hexsim" dist/hexsim
cp README.md WESTERN.md BATTLES.md LICENSE "$app/Contents/Resources/"
swift -module-cache-path "$PWD/.build/icon-cache" tools/AppIcon.swift .build/HexWar.iconset
iconutil -c icns .build/HexWar.iconset -o "$app/Contents/Resources/HexWar.icns"
cat > "$app/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
  <key>CFBundleDisplayName</key><string>Hex War II</string>
  <key>CFBundleName</key><string>Hex War II</string>
  <key>CFBundleExecutable</key><string>HexWar</string>
  <key>CFBundleIdentifier</key><string>game.hexwartwo.mac</string>
  <key>CFBundleIconFile</key><string>HexWar</string>
  <key>CFBundleVersion</key><string>2</string>
  <key>CFBundleShortVersionString</key><string>0.2.0</string>
  <key>CFBundlePackageType</key><string>APPL</string>
  <key>LSMinimumSystemVersion</key><string>14.0</string>
  <key>NSHighResolutionCapable</key><true/>
</dict></plist>
PLIST
codesign --force --sign - "$app"
codesign --verify --deep --strict "$app"
ditto -c -k --keepParent "$app" dist/HexWar-macOS.zip
