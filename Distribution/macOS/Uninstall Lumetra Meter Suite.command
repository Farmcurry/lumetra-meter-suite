#!/bin/bash
echo "Removing Lumetra Meter Suite - enter your Mac password if asked."
sudo rm -rf "/Library/Audio/Plug-Ins/VST3/Lumetra Meter Suite.vst3" \
            "/Library/Audio/Plug-Ins/Components/Lumetra Meter Suite.component" \
            "/Applications/Lumetra Meter Suite.app"
killall -9 AudioComponentRegistrar 2>/dev/null
echo "Done. (User presets in ~/Library/Application Support/Lumetra were left in place.)"
read -r -p "Press Return to close."
