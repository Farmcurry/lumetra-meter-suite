#!/bin/bash
# Installs Lumetra Meter Suite for all users of this Mac:
#   VST3 -> /Library/Audio/Plug-Ins/VST3/
#   AU   -> /Library/Audio/Plug-Ins/Components/   (Logic, GarageBand, ...)
#   App  -> /Applications/
# Asks for your Mac password (administrator) once.
cd "$(dirname "$0")" || exit 1

VST3="Lumetra Meter Suite.vst3"
AU="Lumetra Meter Suite.component"
APP="Lumetra Meter Suite.app"

if [ ! -d "$VST3" ] || [ ! -d "$AU" ]; then
  echo "The plug-in files were not found next to this installer."
  echo "Unzip the whole package first and run the installer from that folder."
  read -r -p "Press Return to close."; exit 1
fi

echo "Installing Lumetra Meter Suite - enter your Mac password if asked."
sudo mkdir -p "/Library/Audio/Plug-Ins/VST3" "/Library/Audio/Plug-Ins/Components" || exit 1
sudo rm -rf "/Library/Audio/Plug-Ins/VST3/$VST3" "/Library/Audio/Plug-Ins/Components/$AU"
sudo cp -R "$VST3" "/Library/Audio/Plug-Ins/VST3/"
sudo cp -R "$AU" "/Library/Audio/Plug-Ins/Components/"
if [ -d "$APP" ]; then
  sudo rm -rf "/Applications/$APP"
  sudo cp -R "$APP" "/Applications/"
fi

# Unsigned (not Apple-notarised) software: remove the download "quarantine" flag
# so macOS lets the DAW load it.
sudo xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/VST3/$VST3" "/Library/Audio/Plug-Ins/Components/$AU" 2>/dev/null
[ -d "/Applications/$APP" ] && sudo xattr -dr com.apple.quarantine "/Applications/$APP" 2>/dev/null

# Make macOS re-scan Audio Units
killall -9 AudioComponentRegistrar 2>/dev/null

echo ""
echo "Done. Restart your DAW and rescan plug-ins."
echo "Logic: Logic Pro > Settings > Plug-in Manager > Reset & Rescan Selection."
read -r -p "Press Return to close."
