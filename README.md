<img width="93" height="93" alt="logo" src="https://github.com/user-attachments/assets/a877376c-78f5-42eb-bcf4-09b03c3b2975" />

# j-micx


### Screenshot

<img width="619" height="596" alt="image" src="https://github.com/user-attachments/assets/98f701b7-d7d6-4951-a172-97ab6fd77464" />

Use your Android phone as a PC microphone over Wi-Fi or USB, and manage virtual PulseAudio/PipeWire audio devices.

## Features

- **Virtual Loopback**: Create virtual microphone/speaker devices for OBS, Reaper, etc.
- **Mic-J Server**: HTTPS/WebSocket server to stream audio from your phone browser to the PC.
- **USB ADB**: Use your Android device as a USB microphone via ADB forwarding (`audiosacre`).
- **System Tray**: Native StatusNotifierItem tray icon with minimize-to-tray and quick controls.

## Requirements

- **GUI (C++)**: SDL2, SDL2_image, OpenGL 3.0, libqrencode, libdbus-1, `pactl` (`pulseaudio-utils`)
- **Java Server**: JDK 8+, OpenSSL, `ffmpeg`
- **USB ADB**: `adb`, **Zig 0.17.1** (required to build `audiosacre`)
- **Build**: GCC/G++, pkg-config, GNU Make

## Build

```bash
git submodule update --init --recursive
make          # builds GUI + Java server + audiosacre (requires Zig 0.17.1)
./bin/j-micx  # run
```

Other targets: `make appimage`, `make install` (`PREFIX=/usr/local`), `make uninstall`, `make clean`, `make help`.

With Nix:

```bash
nix develop
make
# or
nix run
```

## Usage

- **Virtual audio device**: Open `Audio Driver`, set the device names, and toggle **DRIVER ON**.
- **Wi-Fi (Mic-J)**: Open `Host Server`, start the server, scan the QR code or open the URL on your phone, and accept the self-signed certificate.
- **USB (ADB)**: Install AudioSource (F-Droid) on Android, enable USB debugging, open `USB ADB`, and press **START USB AUDIO**. See [ADB.md](ADB.md).

Note: To access Android devices over USB, add your user to the `plugdev` group:

```bash
sudo usermod -aG plugdev $USER
```

## License

- **HostServer (Java)**: BSD 3-Clause License
- **j-micx (GUI, Drivers, Tools)**: [WTFPL-BABE](https://dl.javierc.online/wtfpl-babe/WTFPL-BABE-READ.txt)

Copyright (C) 2026 JavierC
