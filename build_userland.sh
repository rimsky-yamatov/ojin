#!/bin/bash
set -e
cd "$(dirname "$0")"
NAME="$1"
SRC_DIR="$2"
shift 2 || true
EXTRA="$@"
