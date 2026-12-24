#!/bin/bash
echo "Uninstalling Prateek VOCAL ALCHEMY..."
sudo rm -rf \
  "/Library/Audio/Plug-Ins/Components/Prateek VOCAL ALCHEMY.component" \
  "/Library/Audio/Plug-Ins/VST3/Prateek VOCAL ALCHEMY.vst3" \
  "/Applications/Prateek VOCAL ALCHEMY.app" \
  "/Applications/Prateek Audio/Prateek VOCAL ALCHEMY User Guide.html"
killall -9 AudioComponentRegistrar 2>/dev/null || true
echo "Prateek VOCAL ALCHEMY has been uninstalled."
