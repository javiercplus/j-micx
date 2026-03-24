{ pkgs ? import <nixpkgs> {} }:

pkgs.mkShell {
  name = "j-micx-dev";

  buildInputs = with pkgs; [
    # C/C++ toolchain
    gcc
    g++
    gdb
    pkg-config
    make
    cmake

    # Libraries - SDL2 y OpenGL
    SDL2
    libGL
    libglvnd
    glu

    # X11 libraries
    libX11
    libXext
    libXrandr
    libXcursor
    libXi
    libXinerama
    libXxf86vm
    libdrm

    # Java
    jdk17
    maven

    # OpenSSL para keystore
    openssl

    # Herramientas de desarrollo
    git
    clang-tools
    cppcheck
    curl

    # Utilidades para testing
    xorg.xvfb-run
  ];

  shellHook = ''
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
