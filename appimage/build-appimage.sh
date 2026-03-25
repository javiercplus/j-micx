#!/bin/bash
# AppImage build script for j-micx using linuxdeploy
#
# This script creates a standalone AppImage that includes:
# - j-micx GUI executable
# - Java server files
# - All required dependencies
#
# Requirements:
# - linuxdeploy (https://github.com/linuxdeploy/linuxdeploy)
# - linuxdeploy-plugin-appimage (optional, for AppImage format)

set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"
APPIMAGE_DIR="$PROJECT_DIR/build/appimage"
APPDIR="$APPIMAGE_DIR/AppDir"

echo "=============================================="
echo "j-micx AppImage Build Script"
echo "=============================================="

# Clean previous build
rm -rf "$APPDIR"
mkdir -p "$APPDIR"

# Build the project first
echo ""
echo "Building j-micx..."
cd "$PROJECT_DIR"
make clean
make

# Create AppDir structure
echo ""
echo "Creating AppDir structure..."

# Main directories
mkdir -p "$APPDIR/usr/bin"
mkdir -p "$APPDIR/usr/share/j-micx/java"
mkdir -p "$APPDIR/usr/share/j-micx/config"
mkdir -p "$APPDIR/usr/share/j-micx/resources/font"
mkdir -p "$APPDIR/usr/share/j-micx/resources/brand"
mkdir -p "$APPDIR/usr/share/applications"
mkdir -p "$APPDIR/usr/share/icons/hicolor/64x64/apps"

# Copy main executable
cp "$PROJECT_DIR/bin/j-micx" "$APPDIR/usr/bin/"
chmod +x "$APPDIR/usr/bin/j-micx"

# Copy logica script
if [ -f "$PROJECT_DIR/bin/logica" ]; then
    cp "$PROJECT_DIR/bin/logica" "$APPDIR/usr/bin/j-micx-setup"
    chmod +x "$APPDIR/usr/bin/j-micx-setup"
fi

# Copy Java files
cp "$PROJECT_DIR/bin/java/"*.jar "$APPDIR/usr/share/j-micx/java/" 2>/dev/null || true
cp "$PROJECT_DIR/bin/java/"*.class "$APPDIR/usr/share/j-micx/java/" 2>/dev/null || true

# Copy config files
cp "$PROJECT_DIR/config/"*.pem "$APPDIR/usr/share/j-micx/config/" 2>/dev/null || true
cp "$PROJECT_DIR/config/keystore.jks" "$APPDIR/usr/share/j-micx/config/" 2>/dev/null || true

# Copy resources
cp -r "$PROJECT_DIR/bin/resources/font/"* "$APPDIR/usr/share/j-micx/resources/font/" 2>/dev/null || true
cp "$PROJECT_DIR/resources/brand/logo.png" "$APPDIR/usr/share/j-micx/resources/brand/" 2>/dev/null || true

# Resize logo to 64x64 for icon (required by linuxdeploy)
# Try multiple methods
ICON_SRC="$APPDIR/usr/share/icons/hicolor/64x64/apps/j-micx.png"
if command -v convert &> /dev/null; then
    # Method 1: ImageMagick
    convert "$PROJECT_DIR/resources/brand/logo.png" -resize 64x64\! "$ICON_SRC"
    echo "Icon resized with ImageMagick to 64x64"
elif command -v python3 &> /dev/null; then
    # Method 2: Python PIL/Pillow
    python3 -c "
from PIL import Image
img = Image.open('$PROJECT_DIR/resources/brand/logo.png')
img = img.resize((64, 64), Image.Resampling.LANCZOS)
img.save('$ICON_SRC', 'PNG')
" 2>/dev/null && echo "Icon resized with Pillow to 64x64" || echo "Warning: Pillow not available"
else
    # Method 3: Just copy (will likely fail validation)
    cp "$PROJECT_DIR/resources/brand/logo.png" "$ICON_SRC" 2>/dev/null || true
    echo "Warning: No image tool available, icon may not work"
fi

# Create desktop file
echo "Creating desktop file..."
cat > "$APPDIR/usr/share/applications/j-micx.desktop" << 'EOF'
[Desktop Entry]
Type=Application
Name=j-micx
Comment=Audio streaming manager - Use your phone as a PC microphone
Exec=j-micx
Icon=j-micx
Categories=Audio;Utility;
Keywords=audio;microphone;streaming;phone;
Terminal=false
EOF

# Copy desktop file to AppDir root for linuxdeploy
cp "$APPDIR/usr/share/applications/j-micx.desktop" "$APPDIR/j-micx.desktop"

# Create AppRun script
echo "Creating AppRun script..."
cat > "$APPDIR/AppRun" << 'EOF'
#!/bin/bash
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
export LD_LIBRARY_PATH="$SCRIPT_DIR/usr/lib:$SCRIPT_DIR/usr/lib/x86_64-linux-gnu:$LD_LIBRARY_PATH"
export PATH="$SCRIPT_DIR/usr/bin:$PATH"
export XDG_DATA_DIRS="$SCRIPT_DIR/usr/share:$XDG_DATA_DIRS"

# Run main application
exec "$SCRIPT_DIR/usr/bin/j-micx" "$@"
EOF
chmod +x "$APPDIR/AppRun"

# Create wrapper script for Java server
cat > "$APPDIR/usr/bin/j-micx-server" << 'EOF'
#!/bin/bash
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
JAVA_DIR="$SCRIPT_DIR/../share/j-micx/java"
exec java -cp "$JAVA_DIR:$JAVA_DIR/*.jar" HostServer "$@"
EOF
chmod +x "$APPDIR/usr/bin/j-micx-server"

# Download linuxdeploy if not present
LINUXDEPLOY="$APPIMAGE_DIR/linuxdeploy-x86_64.AppImage"
if [ ! -f "$LINUXDEPLOY" ]; then
    echo ""
    echo "Downloading linuxdeploy..."
    curl -L "https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage" \
         -o "$LINUXDEPLOY"
    chmod +x "$LINUXDEPLOY"
fi

# Run linuxdeploy
echo ""
echo "Running linuxdeploy..."
cd "$APPIMAGE_DIR"

# Deploy dependencies - linuxdeploy auto-detects most libraries
# We only need to specify the main executable and desktop files
"$LINUXDEPLOY" \
    --appdir "$APPDIR" \
    --executable "$APPDIR/usr/bin/j-micx" \
    --desktop-file="$APPDIR/j-micx.desktop" \
    --icon-file="$APPDIR/usr/share/icons/hicolor/64x64/apps/j-micx.png" \
    --output appimage

# Move AppImage to project root
if [ -f "$APPIMAGE_DIR/j-micx-x86_64.AppImage" ]; then
    mv "$APPIMAGE_DIR/j-micx-x86_64.AppImage" "$PROJECT_DIR/j-micx.AppImage"
    echo ""
    echo "=============================================="
    echo "AppImage created successfully!"
    echo "Location: $PROJECT_DIR/j-micx.AppImage"
    echo "=============================================="
else
    echo ""
    echo "Warning: AppImage was not created, but AppDir is ready at:"
    echo "  $APPDIR"
    echo ""
    echo "You can manually create AppImage with:"
    echo "  linuxdeploy --appdir $APPDIR --output appimage"
fi
