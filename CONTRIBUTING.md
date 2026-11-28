# Contributing to j-micx

Thank you for your interest in contributing to **j-micx**! We welcome bug reports, feature suggestions, documentation improvements, and pull requests.

---

## Table of Contents

- [Code of Conduct](#code-of-conduct)
- [Reporting Issues](#reporting-issues)
- [Development Setup](#development-setup)
  - [Prerequisites](#prerequisites)
  - [Cloning the Repository](#cloning-the-repository)
  - [Building](#building)
- [Project Architecture](#project-architecture)
- [Coding Guidelines](#coding-guidelines)
  - [C++ (GUI & Core)](#c-gui--core)
  - [Java (Host Server)](#java-host-server)
  - [Zig (Audiosacre)](#zig-audiosacre)
- [Submitting a Pull Request](#submitting-a-pull-request)
- [License](#license)

---

## Code of Conduct

Please be respectful, constructive, and helpful when interacting with other contributors and users across issues, discussions, and pull requests.

---

## Reporting Issues

Before opening a new issue:
1. Search existing [Issues](https://github.com/javiercplus/j-micx/issues) to see if the bug or feature has already been reported.
2. If reporting a **bug**, please include:
   - Your Linux distribution and desktop environment (e.g. KDE Plasma 6 Wayland, GNOME X11).
   - Audio backend (`pipewire` or `pulseaudio`).
   - App version or git commit hash.
   - Steps to reproduce and terminal/console logs.
3. If requesting a **feature**, clearly explain the problem you are trying to solve and how the proposed change benefits users.

---

## Development Setup

### Prerequisites

To build and run all components of `j-micx`, ensure the following packages are installed:

- **C++ Compiler & Build Tools**:
  - GCC / G++ (supporting C++17)
  - GNU Make
  - `pkg-config`
- **Libraries**:
  - `SDL2` (`sdl2`) and `SDL2_image`
  - `OpenGL` (GL / GLX)
  - `libqrencode`
  - `libdbus-1` (for native StatusNotifierItem / DBusMenu system tray)
- **Audio & Utilities**:
  - `pulseaudio-utils` (`pactl` utility)
  - `ffmpeg`
  - `android-tools` (`adb`) for USB audio forwarding
  - `openssl`
- **Java**:
  - OpenJDK 17 or newer (JDK 8+ minimum)
- **Zig**:
  - **Zig 0.17.1** (required for compiling `audiosacre`)

#### Package Manager Examples

- **Debian / Ubuntu**:
  ```bash
  sudo apt-get install build-essential pkg-config libsdl2-dev libsdl2-image-dev \
      libqrencode-dev libdbus-1-dev libgl1-mesa-dev pulseaudio-utils ffmpeg \
      adb openjdk-17-jdk openssl
  ```

- **Arch Linux**:
  ```bash
  sudo pacman -S base-devel sdl2 sdl2_image qrencode dbus mesa \
      pulseaudio android-tools ffmpeg jdk17-openjdk openssl
  ```

- **Void Linux**:
  ```bash
  sudo xbps-install -S base-devel SDL2-devel SDL2_image-devel qrencode-devel \
      dbus-devel libGL-devel pulseaudio-utils android-tools ffmpeg \
      openjdk17 openssl
  ```

### Cloning the Repository

Clone with submodules to fetch Dear ImGui:

```bash
git clone --recurse-submodules https://github.com/javiercplus/j-micx.git
cd j-micx
```

If you already cloned without submodules:

```bash
git submodule update --init --recursive
```

### Building

To build the entire project (GUI, Java server, and `audiosacre`):

```bash
make -j$(nproc)
```

Run the built executable:

```bash
./bin/j-micx
```

Other useful Makefile targets:

- `make clean`: Clean all compiled objects, binaries, and keystores.
- `make appimage`: Package the application into an AppImage.
- `make install PREFIX=/usr/local`: Install binaries and desktop entry.
- `make uninstall PREFIX=/usr/local`: Uninstall from system.

---

## Project Architecture

```
j-micx/
├── src/               # C++ GUI and system management implementations
│   ├── main.cpp           # Entry point, SDL2 loop, single-instance check
│   ├── AppUI.cpp          # ImGui tabs, rendering, and UI layout
│   ├── AppStyle.cpp       # Visual styles, color palettes, font loaders
│   ├── DeviceManager.cpp  # PulseAudio/PipeWire virtual device loopback
│   ├── ServerManager.cpp  # Java background process lifecycle management
│   ├── AdbManager.cpp     # ADB process & USB audio streaming
│   ├── TrayManager.cpp    # DBus StatusNotifierItem integration
│   ├── TrayMenu.cpp       # DBusMenu protocol implementation
│   └── QRCode.cpp         # QR code texture generation for webhost
├── include/           # C++ header files
├── java/              # Java HTTPS and WebSocket servers for phone streaming
│   ├── HostServer.java    # Mobile microphone receiver (standalone server)
│   ├── HostServerPC.java  # PC audio streaming server
│   ├── HttpsWsServer.java # Unified HTTPS and WSS server on port 8443
│   └── MicDevices.java    # Audio format and loopback device discovery
├── audiosacre/        # Zig-based USB audio streaming daemon using ADB
├── imgui/             # Dear ImGui library (submodule)
├── resources/         # Application icons, fonts, and assets
└── config/            # Generated SSL certificates and keystores
```

---

## Coding Guidelines

### C++ (GUI & Core)

- **Standard**: C++17.
- **File Length Guideline**: To ensure readability and maintainability, keep individual source and header files **under 800 lines**. If a file grows beyond this, extract distinct logic into separate modules (e.g. style helpers, UI components, protocol handlers).
- **Naming**:
  - Classes and Structs: `PascalCase` (e.g. `ServerManager`, `TrayMenu`)
  - Methods and Functions: `camelCase` or `PascalCase` matching module conventions
  - Member variables: `m_member` or `member_`
  - Constants: `UPPER_SNAKE_CASE` or `kCamelCase`
- **Memory & Resource Management**: Use RAII and modern smart pointers where appropriate. Ensure DBus connections, SDL surfaces/textures, and file descriptors are properly closed or freed on exit.
- **Error Handling**: Do not let background process failures crash the main GUI thread; report errors to console and update the UI state.

### Java (Host Server)

- **JDK Compatibility**: Maintain compatibility with JDK 8+ while targeting modern LTS (JDK 17+).
- **Network & Security**: Ensure SSL/TLS and WebSocket handling work consistently across mobile browsers (Chrome, Firefox Mobile, Safari). Keep network listeners clean and properly manage port reuse.
- **Dependencies**: Avoid unnecessary heavy third-party JARs; prefer standard library APIs and lightweight self-contained implementations.

### Zig (Audiosacre)

- Target **Zig 0.17.1**.
- Keep build scripts compatible with Zig 0.17 build system APIs.
- Ensure USB audio streaming operates with minimal latency and gracefully handles device disconnection.

---

## Submitting a Pull Request

1. **Fork and branch**:
   ```bash
   git checkout -b feature/my-new-feature
   ```
2. **Make your changes**:
   - Keep commits focused and logically separated.
   - Test locally with `make clean && make`.
3. **Commit Messages**:
   - Use clear and concise commit messages, optionally following Conventional Commits (e.g. `feat: ...`, `fix: ...`, `docs: ...`, `refactor: ...`).
   - If signing off commits:
     ```bash
     git commit -s -m "feat(ui): add volume slider"
     ```
4. **Push and create PR**:
   - Push your branch to your fork and submit a PR to `main`.
   - Fill out the PR template completely.

---

## License

By contributing to `j-micx`, you agree that your contributions will be licensed under the project's licenses:
- Java components: **BSD 3-Clause License**
- GUI and tools: **WTFPL v2**
