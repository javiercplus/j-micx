#!/bin/sh
# Run j-micx with optional Xvfb support

set -e

# Check if DISPLAY is set
if [ -z "$DISPLAY" ]; then
    echo "No DISPLAY found. Trying Xvfb..."
    if command -v Xvfb >/dev/null 2>&1; then
        Xvfb :99 -screen 0 1024x768x24 &
        export DISPLAY=:99
        echo "Xvfb started on :99"
    else
        echo "Error: No DISPLAY and Xvfb not available"
        echo "Install Xvfb or run with an X server"
        exit 1
    fi
fi

# Get the directory where this script is located
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"

# Try to run j-micx
if [ -f "$SCRIPT_DIR/bin/j-micx" ]; then
    exec "$SCRIPT_DIR/bin/j-micx" "$@"
elif [ -f "./result/bin/j-micx" ]; then
    exec ./result/bin/j-micx "$@"
else
    echo "Error: j-micx executable not found"
    echo "Run 'make' or 'nix build' first"
    exit 1
fi
