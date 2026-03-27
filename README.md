# j-micx

Application for managing virtual audio devices (Microphone & Speaker) and streaming audio from mobile to PC via WiFi.

## Features

- **Virtual Loopback**: Creates virtual audio devices for use with OBS, Reaper, etc.
- **Mic-J Server**: HTTPS/WebSocket server for streaming audio from a mobile browser to PC

## Project Structure

```
j-micx/
├── src/           # C++ source code
├── include/       # Headers
├── java/          # Java Server (Mic-J)
├── config/        # SSL certificates and keystore
├── bin/           # Executables and scripts
├── build/         # Compiled objects
├── imgui/         # Dear ImGui library
├── flake.nix      # Nix flake for reproducible builds
└── Makefile
```

## Requirements

### For the GUI (C++)
- `SDL2` - Simple DirectMedia Layer
- `SDL2_image` - Image loading library (for PNG logo support)
- `pulseaudio-utils` (for `pactl`)
- `OpenGL` - Graphics rendering (3.0, 2.1, or ES 2.0 fallback)
- `libqrencode` - QR code generation

### For the Java Server
- JDK 8+ (included in AppImage)
- OpenSSL (for generating keystore)

### Build Tools
- GCC / G++
- pkg-config
- GNU Make
- CMake (optional)

### Development Tools (Optional)
- GDB (debugging)
- clang-tools (code formatting)
- cppcheck (static analysis)

### OpenGL Compatibility

The application supports multiple OpenGL versions with automatic fallback:
1. **OpenGL 3.0** (default, recommended)
2. **OpenGL 2.1** (for older hardware)
3. **OpenGL ES 2.0** (for embedded/very old hardware)

The application will automatically detect and use the best available OpenGL version.

---

## Build Options

### Option 1: Using Nix (Recommended for portability)

```bash
# Enter development shell with all dependencies
nix develop

# Build the project
make

# Or build and run directly with Nix
nix run

# Install to profile (no sudo needed)
nix profile install .

# Or install with flake
nix profile install github:yourusername/j-micx
```

**Benefits of Nix:**
- Reproducible builds across different systems
- All dependencies managed automatically
- No need for `sudo` with `nix profile install`
- Easy to uninstall: `nix profile remove j-micx`

### Option 2: Using Make (Traditional)

```bash
# Clone ImGui (if not present)
make setup

# Build everything (GUI + Java Server)
make

# Run the GUI
./bin/j-micx

# Or run the Java server only
java -cp java:java/Java-WebSocket-1.5.3.jar:java/slf4j-api-1.7.36.jar:java/slf4j-simple-1.7.36.jar HostServer
```

### Option 3: AppImage (Portable)

```bash
# Build AppImage (requires linuxdeploy - downloaded automatically)
make appimage

# Run the AppImage
./j-micx.AppImage

# Optional: Make executable
chmod +x j-micx.AppImage
```

**Benefits of AppImage:**
- Portable - runs on any Linux distribution
- No installation required
- All dependencies bundled
- Easy to distribute

**Requirements for building:**
- `linuxdeploy` (downloaded automatically by the script)
- `ImageMagick` or `python3-pillow` (for icon resizing)

---

## Installation

### Nix Installation (Recommended)

```bash
# Install to user profile (no sudo required)
nix profile install .

# The binaries will be available in your profile
j-micx          # GUI application
j-micx-server   # Java server wrapper
```

### Traditional Installation

```bash
# Install to system (requires sudo)
sudo make install

# Uninstall
sudo make uninstall
```

After installation:
- GUI: `/usr/local/bin/j-micx`
- Java Server: `java -cp /usr/local/share/j-micx:/usr/local/share/j-micx/*.jar HostServer`
- Setup script: `/usr/local/bin/j-micx-setup` (configures virtual devices)

### AppImage Installation

```bash
# Download or build the AppImage
make appimage

# Make it executable (if needed)
chmod +x j-micx.AppImage

# Run it
./j-micx.AppImage

# Optional: Integrate with desktop
./j-micx.AppImage --appimage-extract-and-run
```

**Note:** AppImage requires `linuxdeploy` to build. The script will download it automatically if not present.

---

## Usage

### GUI Virtual Audio Device
1. Run `./bin/j-micx` or `j-micx`
2. Enter virtual device names
3. Toggle devices on/off

### Mic-J Server (Mobile Audio Streaming)
1. Run the Java server:
   ```bash
   java -cp java:java/*.jar HostServer
   ```
2. Open on mobile: `https://<PC_IP>:8443`
3. Accept the SSL certificate (self-signed)
4. Press "Start" to stream audio

---

## Makefile Targets

| Target | Description |
|--------|-------------|
| `make` or `make all` | Build C++ executable and Java server |
| `make java_server` | Build only the Java server |
| `make appimage` | Build AppImage package (using linuxdeploy) |
| `make clean` | Remove all build artifacts |
| `make install` | Install to PREFIX (default: /usr/local) |
| `make uninstall` | Remove installed files |
| `make setup` | Clone ImGui repository |
| `make help` | Show all available targets |

Variables:
- `PREFIX` - Installation prefix (e.g., `make PREFIX=/opt/local install`)

---

## Cleanup

```bash
make clean
```

---

## Development with Nix

The `flake.nix` provides a complete development environment:

```bash
# Enter the dev shell
nix develop

# Run tests, linting, etc.
cppcheck src/
clang-format -i src/*.cpp

# Build
make
```

The dev shell includes:
- GCC, G++, GDB
- SDL2, SDL2_image, OpenGL libraries
- JDK 17, Maven
- pkg-config, make, cmake
- clang-tools, cppcheck
- libqrencode

---

## License

This project uses dual licensing:

- **HostServer (Java)**: BSD 3-Clause License
- **j-micx (GUI, Drivers, Tools)**: WTFPL v2

Copyright (C) 2026 JavierC
