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
└── Makefile
```

## Requirements

### For the GUI (C++)
- `sdl2`
- `pulseaudio-utils` (for `pactl`)
- OpenGL

### For the Java Server
- JDK 8+
- OpenSSL (for generating keystore)

## Build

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

## Installation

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

## Usage

### GUI Virtual Audio Device
1. Run `./bin/j-micx`
2. Enter virtual device names
3. Toggle devices on/off

### Mic-J Server (Mobile Audio Streaming)
1. Run the Java server
2. Open on mobile: `https://<PC_IP>:8443`
3. Accept the SSL certificate
4. Press "Start" to stream audio

## Cleanup

```bash
make clean
```

## License

DO WHAT THE FUCK YOU WANT TO PUBLIC LICENSE v2 - JavierC (2026)
