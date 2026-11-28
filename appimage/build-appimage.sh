#!/bin/bash
# AppImage build script for j-micx using linuxdeploy
# Includes bundled JRE for complete portability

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

# Copy audiosacre native Zig binary
if [ -f "$PROJECT_DIR/bin/audiosacre" ]; then
    cp "$PROJECT_DIR/bin/audiosacre" "$APPDIR/usr/bin/audiosacre"
    chmod +x "$APPDIR/usr/bin/audiosacre"
fi

# Copy logica script
if [ -f "$PROJECT_DIR/bin/logica" ]; then
    cp "$PROJECT_DIR/bin/logica" "$APPDIR/usr/bin/j-micx-setup"
    chmod +x "$APPDIR/usr/bin/j-micx-setup"
fi

# Copy Java files
cp "$PROJECT_DIR/bin/java/"*.class "$APPDIR/usr/share/j-micx/java/" 2>/dev/null || true

# Bundle JRE (download if not present)
JRE_DIR="$APPIMAGE_DIR/jre"
JRE_AVAILABLE=false
if [ ! -d "$JRE_DIR" ]; then
    echo ""
    echo "Downloading JRE (portable Java)..."
    mkdir -p "$JRE_DIR"

    # Download Eclipse Temurin OpenJDK (portable, no installer needed)
    JRE_URL="https://github.com/adoptium/temurin21-binaries/releases/download/jdk-21.0.2%2B13/OpenJDK21U-jre_x64_linux_hotspot_21.0.2_13.tar.gz"
    curl -L "$JRE_URL" -o "$APPIMAGE_DIR/jre.tar.gz"
    tar xzf "$APPIMAGE_DIR/jre.tar.gz" -C "$JRE_DIR" --strip-components=1
    rm "$APPIMAGE_DIR/jre.tar.gz"

    if [ $? -eq 0 ] && [ -f "$JRE_DIR/bin/java" ]; then
        echo "JRE downloaded and extracted"
        JRE_AVAILABLE=true
    else
        echo "Warning: Could not download JRE, will use system Java"
        rm -rf "$JRE_DIR"
    fi
else
    JRE_AVAILABLE=true
fi

# Copy config files
cp "$PROJECT_DIR/config/"*.pem "$APPDIR/usr/share/j-micx/config/" 2>/dev/null || true
cp "$PROJECT_DIR/config/keystore.jks" "$APPDIR/usr/share/j-micx/config/" 2>/dev/null || true

# Copy resources
cp -r "$PROJECT_DIR/bin/resources/font/"* "$APPDIR/usr/share/j-micx/resources/font/" 2>/dev/null || true
cp "$PROJECT_DIR/resources/brand/logo.png" "$APPDIR/usr/share/j-micx/resources/brand/" 2>/dev/null || true

# Setup icons (Scalable SVG, 64x64 PNG, and AppDir root icons)
echo "Setting up icons..."
mkdir -p "$APPDIR/usr/share/icons/hicolor/scalable/apps"
mkdir -p "$APPDIR/usr/share/icons/hicolor/64x64/apps"

ICON_SRC="$APPDIR/usr/share/icons/hicolor/64x64/apps/j-micx.png"
if command -v convert &> /dev/null; then
    convert "$PROJECT_DIR/resources/brand/logo.png" -resize 64x64\! "$ICON_SRC"
    echo "Icon resized with ImageMagick to 64x64"
elif command -v python3 &> /dev/null; then
    python3 -c "
from PIL import Image
img = Image.open('$PROJECT_DIR/resources/brand/logo.png')
img = img.resize((64, 64), Image.Resampling.LANCZOS)
img.save('$ICON_SRC', 'PNG')
" 2>/dev/null && echo "Icon resized with Pillow to 64x64" || cp -f "$PROJECT_DIR/resources/brand/logo.png" "$ICON_SRC"
else
    cp -f "$PROJECT_DIR/resources/brand/logo.png" "$ICON_SRC"
    echo "Warning: No image tool available, copied standard PNG icon"
fi

# Scalable SVG icon
if [ -f "$PROJECT_DIR/resources/brand/logo.svg" ]; then
    cp -f "$PROJECT_DIR/resources/brand/logo.svg" "$APPDIR/usr/share/icons/hicolor/scalable/apps/j-micx.svg"
    cp -f "$PROJECT_DIR/resources/brand/logo.svg" "$APPDIR/j-micx.svg"
fi

# Root PNG icon and .DirIcon symlink (required by AppImage standard)
cp -f "$PROJECT_DIR/resources/brand/logo.png" "$APPDIR/j-micx.png"
ln -sf j-micx.png "$APPDIR/.DirIcon"

# Copy desktop file
echo "Copying desktop file..."
mkdir -p "$APPDIR/usr/share/applications"
cp -f "$PROJECT_DIR/resources/j-micx.desktop" "$APPDIR/usr/share/applications/j-micx.desktop"
cp -f "$PROJECT_DIR/resources/j-micx.desktop" "$APPDIR/j-micx.desktop"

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
exec java -cp "$JAVA_DIR" HostServer "$@"
EOF
chmod +x "$APPDIR/usr/bin/j-micx-server"

# Create Java wrapper script that uses bundled JRE or falls back to system Java
cat > "$APPDIR/usr/bin/java-wrapper" << 'EOF'
#!/bin/bash
# AppImage runtime establece $APPDIR automáticamente.
# Si no está definida (ej. tras --appimage-extract), la calculamos.
if [ -z "$APPDIR" ]; then
    SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
    APPDIR="$(dirname "$(dirname "$SCRIPT_DIR")")" # Sube desde usr/bin/ a la raíz
fi

JAVA_BIN="$APPDIR/usr/lib/jvm/jre/bin/java"

if [ -f "$JAVA_BIN" ] && [ -x "$JAVA_BIN" ]; then
    export JAVA_HOME="$APPDIR/usr/lib/jvm/jre"
    # Java necesita acceder a sus librerías nativas (libjvm.so, libnet.so, etc.)
    export LD_LIBRARY_PATH="$JAVA_HOME/lib:$JAVA_HOME/lib/server:${LD_LIBRARY_PATH:-}"
    export PATH="$JAVA_HOME/bin:$PATH"
    exec "$JAVA_BIN" "$@"
else
    # Fallback a Java del sistema (solo si está disponible)
    if command -v java >/dev/null 2>&1; then
        exec java "$@"
    else
        echo "ERROR: No se encontró Java empaquetado ni en el sistema." >&2
        exit 1
    fi
fi
EOF
chmod +x "$APPDIR/usr/bin/java-wrapper"

# Download linuxdeploy if not present
LINUXDEPLOY="$APPIMAGE_DIR/linuxdeploy-x86_64.AppImage"
if [ ! -f "$LINUXDEPLOY" ]; then
    echo ""
    echo "Downloading linuxdeploy..."
    curl -L "https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage" \
         -o "$LINUXDEPLOY"
    chmod +x "$LINUXDEPLOY"
fi

# Run linuxdeploy (skip --output appimage if JRE will be bundled and packed by appimagetool)
echo ""
echo "Running linuxdeploy..."
cd "$APPIMAGE_DIR"

LINUXDEPLOY_ARGS=(
    --appdir "$APPDIR"
    --executable "$APPDIR/usr/bin/j-micx"
    --desktop-file="$PROJECT_DIR/resources/j-micx.desktop"
    --icon-file="$APPDIR/usr/share/icons/hicolor/64x64/apps/j-micx.png"
)
if [ "$JRE_AVAILABLE" != true ]; then
    LINUXDEPLOY_ARGS+=(--output appimage)
fi

"$LINUXDEPLOY" "${LINUXDEPLOY_ARGS[@]}"

# Copy JRE to AppDir if available
if [ "$JRE_AVAILABLE" = true ]; then
    echo ""
    echo "Copying JRE to AppDir..."
    mkdir -p "$APPDIR/usr/lib/jvm"
    cp -r "$JRE_DIR" "$APPDIR/usr/lib/jvm/jre"
    rm -rf "$APPDIR/usr/lib/jvm/jre/legal" "$APPDIR/usr/lib/jvm/jre/man"
    echo "JRE copied to AppDir/usr/lib/jvm/jre"
fi

# Ensure .desktop file and icons are clean and compliant with AppImage standards
echo "Verifying desktop file and icon consistency..."
mkdir -p "$APPDIR/usr/share/applications"
cp -f "$PROJECT_DIR/resources/j-micx.desktop" "$APPDIR/usr/share/applications/j-micx.desktop"
cp -f "$PROJECT_DIR/resources/j-micx.desktop" "$APPDIR/j-micx.desktop"

# Remove any duplicate/conflicting .desktop in AppDir root (must be strictly 1 for appdir-lint)
for f in "$APPDIR"/*.desktop; do
    [ -e "$f" ] || continue
    if [ "$(basename "$f")" != "j-micx.desktop" ]; then
        echo "Removing conflicting desktop file: $f"
        rm -f "$f"
    fi
done

# Ensure icons and .DirIcon in AppDir root
if [ -f "$PROJECT_DIR/resources/brand/logo.svg" ]; then
    cp -f "$PROJECT_DIR/resources/brand/logo.svg" "$APPDIR/j-micx.svg"
    cp -f "$PROJECT_DIR/resources/brand/logo.svg" "$APPDIR/usr/share/icons/hicolor/scalable/apps/j-micx.svg"
fi
cp -f "$PROJECT_DIR/resources/brand/logo.png" "$APPDIR/j-micx.png"
cp -f "$PROJECT_DIR/resources/brand/logo.png" "$APPDIR/usr/share/icons/hicolor/64x64/apps/j-micx.png"
ln -sf j-micx.png "$APPDIR/.DirIcon"

# AppDir validation: exactly ONE .desktop file in root
desktop_count=0
for f in "$APPDIR"/*.desktop; do
    [ -e "$f" ] || continue
    desktop_count=$((desktop_count + 1))
done
if [ "$desktop_count" -ne 1 ]; then
    echo "FATAL: AppDir debe tener exactamente UN archivo .desktop en la raiz (encontrados: $desktop_count)" >&2
    exit 1
fi

# Recreate AppImage with appimagetool if JRE was added
APPIMAGETOOL="$APPIMAGE_DIR/appimagetool-x86_64.AppImage"
if [ "$JRE_AVAILABLE" = true ]; then
    if [ ! -f "$APPIMAGETOOL" ]; then
        echo "Downloading appimagetool..."
        curl -fL "https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage" \
             -o "$APPIMAGETOOL" || \
        curl -fL "https://github.com/AppImage/AppImageKit/releases/download/continuous/appimagetool-x86_64.AppImage" \
             -o "$APPIMAGETOOL"
        chmod +x "$APPIMAGETOOL"
    fi

    echo ""
    echo "Recreating AppImage with JRE..."
    # Remove only previous j-micx outputs, never the tools (linuxdeploy/appimagetool)
    rm -f "$APPIMAGE_DIR"/J-micx*.AppImage "$APPIMAGE_DIR"/j-micx*.AppImage

    ARCH=x86_64 "$APPIMAGETOOL" "$APPDIR" "$APPIMAGE_DIR/J-micx-x86_64.AppImage"
fi

# Move/copy single AppImage to project root (ignore tool AppImages in the same dir)
CREATED_APPIMAGE="$(ls -1 "$APPIMAGE_DIR"/J-micx*.AppImage "$APPIMAGE_DIR"/j-micx*.AppImage 2>/dev/null | head -n 1)"
if [ -n "$CREATED_APPIMAGE" ] && [ -f "$CREATED_APPIMAGE" ]; then
    rm -f "$PROJECT_DIR/j-micx.AppImage"
    cp -f "$CREATED_APPIMAGE" "$PROJECT_DIR/J-micx-x86_64.AppImage"
    chmod +x "$PROJECT_DIR/J-micx-x86_64.AppImage"
    echo ""
    echo "=============================================="
    echo "AppImage created successfully!"
    echo "Location: $PROJECT_DIR/J-micx-x86_64.AppImage"
    echo "Size: $(du -h "$PROJECT_DIR/J-micx-x86_64.AppImage" | cut -f1)"
    echo "=============================================="
else
    echo ""
    echo "Warning: AppImage was not created"
    echo "AppDir is ready at: $APPDIR"
fi
