{ pkgs ? import <nixpkgs> {} }:

# J-micx Development Shell
# Provides all dependencies for building and running j-micx

pkgs.mkShell {
  name = "j-micx-dev";

  # Runtime dependencies - same as flake.nix
  buildInputs = with pkgs; [
    # SDL2
    SDL2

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
    xorg.libxcb

    # Audio - PulseAudio / PipeWire for virtual audio devices
    libpulseaudio
    pipewire
    alsa-lib
    libjack2

    # System libraries
    zlib
    bzip2

    # C/C++ toolchain
    gcc
    gdb
    pkg-config
    gnumake
    cmake

    # Java
    jdk17
    maven

    # OpenSSL for keystore
    openssl

    # Development tools
    git
    clang-tools
    cppcheck
    curl

    # Xvfb for headless testing
    xorg.xvfb-run
  ];

  # Extra libraries for C++ runtime
  inputsFrom = [ pkgs.stdenv.cc.cc.lib ];

  shellHook = ''
    # Set library path for runtime
    export LD_LIBRARY_PATH="${pkgs.lib.makeLibraryPath (with pkgs; [
      SDL2 libGL libglvnd mesa libdrm
      libX11 libXext libXrandr libXcursor libXi libXinerama libXxf86vm
      libpulseaudio pipewire alsa-lib libjack2
      zlib bzip2
    ])}:$LD_LIBRARY_PATH"

    # Add Java to PATH
    export PATH="${pkgs.lib.makeBinPath [ pkgs.jdk17 ]}:$PATH"

    echo "=============================================="
    echo "J-micx Development Environment"
    echo "=============================================="
    echo ""
    echo "Build commands:"
    echo "  make          - Build the project"
    echo "  make clean    - Clean build artifacts"
    echo "  make install  - Install to PREFIX"
    echo ""
    echo "Run the application:"
    echo "  ./bin/j-micx              - Run GUI"
    echo "  xvfb-run ./bin/j-micx     - Run headless"
    echo "  java -cp java:java/*.jar HostServer  - Run Java server"
    echo ""
    echo "Environment:"
    echo "  Java: $(java -version 2>&1 | head -1)"
    echo "  GCC:  $(gcc --version | head -1)"
    echo "  SDL2: $(pkg-config --modversion sdl2)"
    echo "=============================================="
  '';
}
