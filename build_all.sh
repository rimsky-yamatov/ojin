#!/bin/bash
set -e
cd "$(dirname "$0")"
echo "############ userland apps ############"
./build_userland.sh terminal userland/terminal
./build_userland.sh filemanager userland/filemanager
./build_userland.sh texteditor userland/texteditor
./build_userland.sh calculator userland/calculator
./build_userland.sh cc userland/cc
./build_userland.sh browser userland/browser

