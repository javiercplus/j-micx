{
  description = "J-micx - Audio streaming manager with ImGui GUI and Java WebSocket server";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
    flake-utils.url = "github:numtide/flake-utils";
  };

  outputs = { self, nixpkgs, flake-utils }:
    flake-utils.lib.eachDefaultSystem (system:
      let
        pkgs = nixpkgs.legacyPackages.${system};

        # J-micx package - builds from source using make
        j-micx = pkgs.stdenv.mkDerivation {
          pname = "j-micx";
          version = "1.0.0";

          src = with pkgs; lib.cleanSourceWith {
            src = self;
            filter = path: type:
              let
                relPath = builtins.replaceStrings [ "${self}/" ] [ "" ] path;
              in
              lib.all (x: !lib.hasPrefix x relPath) [ "result" "result-" ] &&
              !(lib.hasSuffix ".class" relPath) &&
              !(lib.hasSuffix ".o" relPath);
          };

          nativeBuildInputs = with pkgs; [
            pkg-config
            gcc
            makeWrapper
            jdk17
            openssl
            curl
          ];

          buildInputs = with pkgs; [
            SDL2
            libGL
            libglvnd
          ];

          # Fetch ImGui and Java dependencies
          preConfigure = ''
            echo "Fetching ImGui..."
            curl -sL "https://github.com/ocornut/imgui/archive/refs/tags/v1.90.1.tar.gz" | tar xz
            mv imgui-1.90.1 imgui

            echo "Fetching Java dependencies..."
            mkdir -p java
            curl -sL -o java/Java-WebSocket-1.5.3.jar \
              "https://repo1.maven.org/maven2/org/java-websocket/Java-WebSocket/1.5.3/Java-WebSocket-1.5.3.jar"
            curl -sL -o java/slf4j-api-1.7.36.jar \
              "https://repo1.maven.org/maven2/org/slf4j/slf4j-api/1.7.36/slf4j-api-1.7.36.jar"
            curl -sL -o java/slf4j-simple-1.7.36.jar \
              "https://repo1.maven.org/maven2/org/slf4j/slf4j-simple/1.7.36/slf4j-simple-1.7.36.jar"

            echo "Dependencies fetched successfully"
          '';

          buildPhase = ''
            echo "Building j-micx..."
            make all
          '';

          installPhase = ''
            mkdir -p $out/bin
            mkdir -p $out/share/j-micx/java
            mkdir -p $out/share/j-micx/config

            cp bin/j-micx $out/bin/j-micx
            chmod +x $out/bin/j-micx

            if [ -f bin/logica ]; then
              cp bin/logica $out/bin/j-micx-setup
              chmod +x $out/bin/j-micx-setup
            fi

            cp java/*.jar $out/share/j-micx/java/
            if [ -f java/HostServer.class ]; then
              cp java/HostServer.class $out/share/j-micx/java/
            fi

            cp config/cert.pem $out/share/j-micx/config/ 2>/dev/null || true
            cp config/key.pem $out/share/j-micx/config/ 2>/dev/null || true
            if [ -f config/keystore.jks ]; then
              cp config/keystore.jks $out/share/j-micx/config/
            fi

            makeWrapper ${pkgs.jdk17}/bin/java $out/bin/j-micx-server \
              --add-args "-cp $out/share/j-micx/java:$out/share/j-micx/java/*.jar HostServer"
          '';

          meta = with pkgs.lib; {
            description = "Audio streaming manager with ImGui GUI and Java WebSocket server";
            mainProgram = "j-micx";
            platforms = platforms.linux;
            license = licenses.wtfpl;
          };
        };

        # Development shell with all dependencies
        devShell = pkgs.mkShell {
          buildInputs = with pkgs; [
            # C/C++ toolchain
            gcc
            gdb
            pkg-config
            make
            cmake

            # Libraries
            SDL2
            libGL
            libglvnd
            glu

            # Java
            jdk17
            maven

            # OpenSSL for keystore generation
            openssl

            # Development tools
            git
            clang-tools
            cppcheck

            # HTTP client for downloading dependencies
            curl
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
            echo "  java -cp java:java/*.jar HostServer  - Run Java server"
            echo ""
            echo "Environment:"
            echo "  Java: $(java -version 2>&1 | head -1)"
            echo "  GCC:  $(gcc --version | head -1)"
            echo "  SDL2: $(pkg-config --modversion sdl2)"
            echo "=============================================="
          '';
        };
      in
      {
        packages.default = j-micx;
        devShells.default = devShell;
        apps.default = {
          type = "app";
          program = "${j-micx}/bin/j-micx";
        };
      }
    );
}
