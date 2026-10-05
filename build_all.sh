#!/bin/bash
set -e
cd "$(dirname "$0")"
echo "############ userland apps ############"
./build_userland.sh terminal userland/terminal
./build_userland.sh filemanager userland/filemanager
