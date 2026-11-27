# J-micx Development Shell
#
# Usage:
#   nix develop              # Recommended - uses flake
#   nix-shell                # Requires nixpkgs channel
#   nix-shell --flake .      # Alternative with flake
#
# For the best experience, use: nix develop

{ pkgs ? import <nixpkgs> {} }:

# If nixpkgs is not available, suggest using flakes
let
  hasNixpkgs = builtins.pathExists <nixpkgs>;
in
if hasNixpkgs then
  pkgs.mkShell {
    name = "j-micx-dev";

    buildInputs = with pkgs; [
      # SDL2
      SDL2
      SDL2_image

      # OpenGL / GLX
      libGL
      libglvnd
      mesa
      libdrm

      # X11 libraries
      libX11
      libXext
      libXrandr
      libXcursor
      libXi
      libXinerama
      libXxf86vm
      libxcb

      # Audio - PulseAudio / PipeWire
      libpulseaudio
      pipewire
      alsa-lib
      libjack2

      # System libraries
      zlib
      bzip2

      # QR Code library
      qrencode

      # System tray (D-Bus StatusNotifierItem)
      dbus

      # C/C++ toolchain
      gcc
      gdb
      pkg-config
      gnumake
      cmake

      # Java
      jdk17
      maven

      # OpenSSL
      openssl

      # Dev tools
      git
      clang-tools
      cppcheck
      curl
      xvfb-run
    ];

    inputsFrom = [ pkgs.stdenv.cc.cc.lib ];

    shellHook = ''
      export LD_LIBRARY_PATH="${pkgs.lib.makeLibraryPath (with pkgs; [
        SDL2 SDL2_image libGL libglvnd mesa libdrm
        libX11 libXext libXrandr libXcursor libXi libXinerama libXxf86vm
        libpulseaudio pipewire alsa-lib libjack2
        zlib bzip2
      ])}:$LD_LIBRARY_PATH"
      export PATH="${pkgs.lib.makeBinPath [ pkgs.jdk17 ]}:$PATH"

      echo "=============================================="
      echo "J-micx Development Environment"
      echo "=============================================="
      echo ""
      echo "Build:  make && ./bin/j-micx"
      echo "Headless: xvfb-run ./bin/j-micx"
      echo "Java Server: java -cp java:java/*.jar HostServer"
      echo "=============================================="
    '';
  }
else
  pkgs.mkShell {
    shellHook = ''
      echo "Error: nixpkgs not found in NIX_PATH"
      echo ""
      echo "Use one of these options:"
      echo "  1. nix develop                    # Recommended (uses flakes)"
      echo "  2. nix-shell --flake .            # Alternative with flake"
      echo "  3. nix-channel --add ... nixpkgs  # Setup channels for classic shell"
      echo ""
      exit 1
    '';
  }
