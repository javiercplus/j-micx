#!/bin/sh
# Wrapper script for nix commands with flakes enabled

NIX_CMD="nix --extra-experimental-features 'nix-command flakes'"

case "$1" in
    run)
        eval "$NIX_CMD run"
        ;;
    develop|dev)
        eval "$NIX_CMD develop"
        ;;
    build)
        eval "$NIX_CMD build"
        ;;
    update)
        eval "$NIX_CMD flake update"
        ;;
    show)
        eval "$NIX_CMD flake show"
        ;;
    check)
        eval "$NIX_CMD flake check"
        ;;
    *)
        echo "Usage: $0 {run|develop|build|update|show|check}"
        echo ""
        echo "Commands:"
        echo "  run      - Run j-micx application"
        echo "  develop  - Enter development shell"
        echo "  build    - Build the package"
        echo "  update   - Update flake.lock"
        echo "  show     - Show flake outputs"
        echo "  check    - Check flake for errors"
        exit 1
        ;;
esac
