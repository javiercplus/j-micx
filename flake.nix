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

        # J-micx package
        j-micx = pkgs.stdenv.mkDerivation {
          name = "j-micx";
          src = self;

          nativeBuildInputs = with pkgs; [
            pkg-config
            gcc
            gplusplus
            makeWrapper
            jdk17
            openssl
          ];

          buildInputs = with pkgs; [
            SDL2
            libGL
            libglvnd
          ];

          # Download Java dependencies
          preConfigure = ''
            mkdir -p java
            if [ ! -f java/Java-WebSocket-1.5.3.jar ]; then
              curl -sL -o java/Java-WebSocket-1.5.3.jar \
                "https://repo1.maven.org/maven2/org/java-websocket/Java-WebSocket/1.5.3/Java-WebSocket-1.5.3.jar"
            fi
            if [ ! -f java/slf4j-api-1.7.36.jar ]; then
              curl -sL -o java/slf4j-api-1.7.36.jar \
                "https://repo1.maven.org/maven2/org/slf4j/slf4j-api/1.7.36/slf4j-api-1.7.36.jar"
            fi
            if [ ! -f java/slf4j-simple-1.7.36.jar ]; then
              curl -sL -o java/slf4j-simple-1.7.36.jar \
                "https://repo1.maven.org/maven2/org/slf4j/slf4j-simple/1.7.36/slf4j-simple-1.7.36.jar"
            fi
          '';

          # Build using make
          buildPhase = ''
            runHook preBuild
            make all
            runHook postBuild
          '';

          # Install binary, Java files, and config
          installPhase = ''
            runHook preInstall

            mkdir -p $out/bin
            mkdir -p $out/share/j-micx/java
            mkdir -p $out/share/j-micx/config

            # Install main executable
            cp bin/j-micx $out/bin/j-micx
            chmod +x $out/bin/j-micx

            # Install logica script if exists
            if [ -f bin/logica ]; then
              cp bin/logica $out/bin/j-micx-setup
              chmod +x $out/bin/j-micx-setup
            fi

            # Install Java files
            cp java/*.jar $out/share/j-micx/java/
            if [ -f java/HostServer.class ]; then
              cp java/HostServer.class $out/share/j-micx/java/
            fi

            # Install config files
            cp config/cert.pem $out/share/j-micx/config/ 2>/dev/null || true
            cp config/key.pem $out/share/j-micx/config/ 2>/dev/null || true
            cp config/keystore.jks $out/share/j-micx/config/ 2>/dev/null || true

            # Create wrapper script for Java server
            makeWrapper ${pkgs.jdk17}/bin/java $out/bin/j-micx-server \
              --add-args "-cp $out/share/j-micx/java:$out/share/j-micx/java/*.jar HostServer"

            runHook postInstall
          '';

          meta = with pkgs.lib; {
            description = "Audio streaming manager with ImGui GUI and Java WebSocket server";
            mainProgram = "j-micx";
            platforms = platforms.linux;
          };
        };

        # Development shell
        devShell = pkgs.mkShell {
          buildInputs = with pkgs; [
            # C/C++ toolchain
            gcc
            gplusplus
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
            echo "Available commands:"
            echo "  make          - Build the project"
            echo "  make clean    - Clean build artifacts"
            echo "  make install  - Install to PREFIX (default: /usr/local)"
            echo ""
            echo "Run the application:"
            echo "  ./bin/j-micx              - Run GUI"
            echo "  java -cp java:java/*.jar HostServer  - Run Java server"
            echo ""
            echo "Environment:"
            echo "  Java: $(java -version 2>&1 | head -1)"
            echo "  GCC:  $(gcc --version | head -1)"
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
