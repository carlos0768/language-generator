#!/usr/bin/env bash
# Builds LanguageEvolution.app — a real macOS app bundle — from the SwiftPM
# build, then opens it. A proper bundle (Info.plist) makes macOS treat the
# process as a regular foreground app, which a bare `swift run` executable is
# not; use this if the window does not appear when running the scheme.
set -euo pipefail
cd "$(dirname "$0")/.."

CONFIG="${1:-release}"

echo "Building (swift build -c ${CONFIG})..."
swift build -c "${CONFIG}"

BIN_PATH="$(swift build -c "${CONFIG}" --show-bin-path)/LanguageEvolutionApp"
if [[ ! -x "${BIN_PATH}" ]]; then
  echo "error: built binary not found at ${BIN_PATH}" >&2
  exit 1
fi

APP="build-app/LanguageEvolution.app"
rm -rf "${APP}"
mkdir -p "${APP}/Contents/MacOS" "${APP}/Contents/Resources"
cp "${BIN_PATH}" "${APP}/Contents/MacOS/LanguageEvolution"

cat > "${APP}/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>CFBundleName</key><string>Language Evolution</string>
  <key>CFBundleDisplayName</key><string>Language Evolution Simulator</string>
  <key>CFBundleIdentifier</key><string>dev.langsim.LanguageEvolution</string>
  <key>CFBundleExecutable</key><string>LanguageEvolution</string>
  <key>CFBundlePackageType</key><string>APPL</string>
  <key>CFBundleShortVersionString</key><string>0.1.0</string>
  <key>CFBundleVersion</key><string>1</string>
  <key>LSMinimumSystemVersion</key><string>13.0</string>
  <key>NSHighResolutionCapable</key><true/>
  <key>NSPrincipalClass</key><string>NSApplication</string>
</dict>
</plist>
PLIST

# Ad-hoc signature so Gatekeeper is happy with a locally built bundle.
codesign --force -s - "${APP}" 2>/dev/null || true

echo "Built ${APP}"
open "${APP}"
