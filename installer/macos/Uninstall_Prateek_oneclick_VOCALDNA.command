#!/bin/bash
echo "Uninstalling Prateek oneclick VOCALDNA..."
sudo rm -rf \
  "/Library/Audio/Plug-Ins/Components/Prateek oneclick VOCALDNA.component" \
  "/Library/Audio/Plug-Ins/VST3/Prateek oneclick VOCALDNA.vst3" \
  "/Applications/Prateek oneclick VOCALDNA.app" \
  "/Applications/Prateek Audio/Prateek oneclick VOCALDNA User Guide.html"
killall -9 AudioComponentRegistrar 2>/dev/null || true
echo "Prateek oneclick VOCALDNA has been uninstalled."
