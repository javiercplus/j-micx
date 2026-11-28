# j-micx AppImage Build

This directory contains the build script for creating a portable AppImage of j-micx.

## Files

- `build-appimage-sharun.sh` - Modern build script using quick-sharun/sharun (SquashFS Type-2, portable glibc, compatible with appimage.github.io catalog)
- `build-appimage.sh` - Legacy build script using linuxdeploy
- `AppDir/` - Temporary AppDir structure (created during build)
- `linuxdeploy-x86_64.AppImage` - linuxdeploy tool (legacy)

## Building

### Automatic (Recommended)

From the project root:

```bash
make appimage
```

### Manual

```bash
cd appimage
./build-appimage.sh
```

## Requirements

### Build-time dependencies

- `linuxdeploy` - Downloaded automatically by the script
- `ImageMagick` OR `python3-pillow` - For resizing the logo icon to 64x64
- Standard build tools (make, gcc, etc.)

### Runtime dependencies (bundled in AppImage)

All runtime dependencies are bundled in the AppImage:
- SDL2
- SDL2_image
- libqrencode
- PulseAudio libraries
- X11 libraries
- OpenGL

## Output

The build creates:
- `j-micx.AppImage` in the project root directory
- Size: ~8-10 MB (includes all dependencies)

## Usage

```bash
# Make executable (if needed)
chmod +x j-micx.AppImage

# Run
./j-micx.AppImage

# Run with AppImage flags
./j-micx.AppImage --appimage-extract    # Extract contents
./j-micx.AppImage --appimage-portable   # Portable mode
```

## Troubleshooting

### Icon not displaying

The logo must be exactly 64x64 pixels. Install ImageMagick or python3-pillow:

```bash
# Arch Linux
sudo pacman -S imagemagick

# Debian/Ubuntu
sudo apt install imagemagick

# Fedora
sudo dnf install ImageMagick
```

### Missing libraries at runtime

If you get errors about missing libraries, the build may not have bundled them correctly. Check the build output for errors.

### AppImage doesn't start

Try running with debug output:

```bash
APPIMAGE_DEBUG=1 ./j-micx.AppImage
```

## Technical Details

The AppImage is created using:
1. **linuxdeploy** - Collects dependencies and creates AppDir
2. **AppImage format** - SquashFS filesystem with embedded runtime

The AppDir structure:
```
AppDir/
├── AppRun              # Entry point script
├── j-micx.desktop      # Desktop integration
├── usr/
│   ├── bin/
│   │   ├── j-micx          # Main executable
│   │   ├── j-micx-setup    # Virtual device setup
│   │   └── j-micx-server   # Java server wrapper
│   ├── lib/            # Bundled libraries
│   └── share/
│       ├── applications/
│       ├── icons/
│       └── j-micx/     # Application data
```

## License

Same as main project - dual license:
- HostServer (Java): BSD 3-Clause
- Rest of project: WTFPL v2
