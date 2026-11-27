{
  description = "J-micx - Audio streaming manager with ImGui GUI and Java WebSocket server";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
    flake-utils.url = "github:numtide/flake-utils";
    imgui = {
      url = "github:ocornut/imgui/v1.90.1";
      flake = false;
    };
  };

  outputs = { self, nixpkgs, flake-utils, imgui }:
    let
      # Fetch Java dependencies at evaluation time
      java-websocket = pkgs: pkgs.fetchurl {
        url = "https://repo1.maven.org/maven2/org/java-websocket/Java-WebSocket/1.5.3/Java-WebSocket-1.5.3.jar";
        sha256 = "0gvsbr49lr8ylv4k8gsnd9wyfc4gs5wr15klrmnyfmxnr4fw4vsd";
      };

      slf4j-api = pkgs: pkgs.fetchurl {
        url = "https://repo1.maven.org/maven2/org/slf4j/slf4j-api/1.7.36/slf4j-api-1.7.36.jar";
        sha256 = "1h512ry8g0nriazg3dqzs6s96502a77drw8vq26nfya97rg5gvyk";
      };

      slf4j-simple = pkgs: pkgs.fetchurl {
        url = "https://repo1.maven.org/maven2/org/slf4j/slf4j-simple/1.7.36/slf4j-simple-1.7.36.jar";
        sha256 = "03y121q18vshi9x1jvx3d85qf41s51qhab8hyjldy96n8gcvwf9g";
      };
    in
    flake-utils.lib.eachDefaultSystem (system:
      let
        pkgs = import nixpkgs { inherit system; };

        # Runtime dependencies - libraries needed at runtime
        runtimeDeps = with pkgs; [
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

          # Audio - PulseAudio / PipeWire for virtual audio devices
          libpulseaudio
          pipewire
          alsa-lib
          libjack2

          # System libraries
          zlib
          bzip2
          libxcb

          # QR Code library
          qrencode

          # System tray (D-Bus StatusNotifierItem)
          dbus

          # ADB USB audio forwarding
          android-tools
        ];

        # Build dependencies
        buildDeps = with pkgs; [
          pkg-config
          gcc
          gnumake
          jdk17
          openssl
          curl
          zig
          gdb
          clang-tools
          cppcheck
        ];
      in
      {
        packages.default = pkgs.stdenv.mkDerivation {
          pname = "j-micx";
          version = "1.0.0";

          src = pkgs.lib.cleanSourceWith {
            src = self;
            filter = path: type:
              let
                relPath = builtins.replaceStrings [ "${self}/" ] [ "" ] path;
              in
              !(builtins.elem relPath [ "result" "result-" "build" "bin" ]) &&
              !(pkgs.lib.hasSuffix ".class" relPath) &&
              !(pkgs.lib.hasSuffix ".o" relPath);
          };

          nativeBuildInputs = buildDeps ++ [ pkgs.makeWrapper ];
          buildInputs = runtimeDeps;

          # Copy ImGui and Java dependencies
          preConfigure = ''
            echo "Setting up ImGui..."
            cp -r ${imgui} imgui

            echo "Setting up Java dependencies..."
            mkdir -p java
            cp ${java-websocket pkgs} java/Java-WebSocket-1.5.3.jar
            cp ${slf4j-api pkgs} java/slf4j-api-1.7.36.jar
            cp ${slf4j-simple pkgs} java/slf4j-simple-1.7.36.jar

            echo "Setup complete."
          '';

          buildPhase = ''
            echo "Building j-micx..."
            make all
          '';

          installPhase = ''
            echo "Installing j-micx..."
            mkdir -p $out/bin
            mkdir -p $out/share/j-micx/java
            mkdir -p $out/share/j-micx/config

            # Install main binary - rename to .bin
            cp bin/j-micx $out/bin/j-micx.bin
            chmod +x $out/bin/j-micx.bin

            # Install audiosacre (ADB USB audio forwarding helper)
            if [ -f bin/audiosacre ]; then
              cp bin/audiosacre $out/bin/audiosacre
              chmod +x $out/bin/audiosacre
            fi

            # Install logica script if exists
            if [ -f bin/logica ]; then
              cp bin/logica $out/bin/j-micx-setup
              chmod +x $out/bin/j-micx-setup
            fi

            # Install Java files
            cp java/*.jar $out/share/j-micx/java/ || true
            if [ -f java/HostServer.class ]; then
              cp java/HostServer.class $out/share/j-micx/java/
            fi

            # Install config files
            cp config/cert.pem $out/share/j-micx/config/ 2>/dev/null || true
            cp config/key.pem $out/share/j-micx/config/ 2>/dev/null || true
            if [ -f config/keystore.jks ]; then
              cp config/keystore.jks $out/share/j-micx/config/
            fi

            # Create wrapper script that uses SYSTEM libraries for GPU drivers
            # This is critical for GLX to work with host GPU drivers
            cat > $out/bin/j-micx << 'EOF'
#!/bin/sh
# J-micx wrapper - uses SYSTEM libraries for GPU drivers and GLX
# Required for proper graphics acceleration
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
export LD_LIBRARY_PATH="/usr/lib:/usr/lib64:/usr/local/lib:/lib:/lib64:/usr/lib/x86_64-linux-gnu:$LD_LIBRARY_PATH"
exec "$SCRIPT_DIR/j-micx.bin" "$@"
EOF
            chmod +x $out/bin/j-micx

            # Create wrapper script for Java server
            cat > $out/bin/j-micx-server << 'EOF'
#!/bin/sh
exec ${pkgs.jdk17}/bin/java -cp "$out/share/j-micx/java:$out/share/j-micx/java/*.jar" HostServer "$@"
EOF
            chmod +x $out/bin/j-micx-server

            echo "Installation complete."
          '';

          meta = with pkgs.lib; {
            description = "Audio streaming manager with ImGui GUI and Java WebSocket server";
            mainProgram = "j-micx";
            platforms = platforms.linux;
            license = licenses.wtfpl;
          };
        };

        apps.default = flake-utils.lib.mkApp {
          drv = self.packages.${system}.default;
          exePath = "/bin/j-micx";
        };

        # Development shell
        devShells.default = pkgs.mkShell {
          nativeBuildInputs = buildDeps;
          buildInputs = runtimeDeps ++ [
            pkgs.stdenv.cc.cc.lib
            pkgs.xvfb-run
          ];

          shellHook = ''
            export LD_LIBRARY_PATH="${pkgs.lib.makeLibraryPath runtimeDeps}:$LD_LIBRARY_PATH"
            export PATH="${pkgs.lib.makeBinPath [ pkgs.jdk17 ]}:$PATH"

            echo "=============================================="
            echo "J-micx Development Environment"
            echo "=============================================="
            echo ""
            echo "Build commands:"
            echo "  make          - Build the project"
            echo "  make clean    - Clean build artifacts"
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
        };
      }
    );
}
