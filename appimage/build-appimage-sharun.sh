#!/bin/sh
# j-micx — AnyLinux AppImage (metodo quick-sharun / sharun).
#
# Construye un AppImage 100% portable compatible con appimage.github.io:
# - glibc + ld-linux propios empaquetados por sharun (corre en cualquier distro)
# - Runtime estatico oficial Tipo-2 (pasa check-libc.sh: Self-Contained=true)
# - Compresion gzip (compatible con el montador squashfuse del catalogo)
# - Java 21 portable embebido (Eclipse Temurin) + Audiosacre (Zig)
#
# REGLAS:
#  - Compilar en contenedor Arch Linux (ghcr.io/pkgforge-dev/archlinux:latest).
#  - La app debe estar instalada en /usr ANTES de empaquetar.
#  - quick-sharun hace el deploy automatico de dependencias mediante ldd + strace.
#
# Uso local (en Arch Linux): sh ./appimage/build-appimage-sharun.sh
# En CI lo llama .github/workflows/appimage.yml

set -eux

ARCH="$(uname -m)"
ROOT="$PWD"
OUTPATH="${OUTPATH:-$ROOT/dist}"
CHANNEL="${CHANNEL:-latest}"
OUTNAME="${OUTNAME:-J-micx-$ARCH.AppImage}"
REPO="${GITHUB_REPOSITORY:-javiercplus/j-micx}"
UPINFO="${UPINFO:-gh-releases-zsync|${REPO%/*}|${REPO#*/}|$CHANNEL|$OUTNAME.zsync}"
SHARUN_URL="https://raw.githubusercontent.com/pkgforge-dev/Anylinux-AppImages/refs/heads/main/useful-tools/quick-sharun.sh"
DEBLOAT_URL="https://raw.githubusercontent.com/pkgforge-dev/Anylinux-AppImages/refs/heads/main/useful-tools/get-debloated-pkgs.sh"
ZIG_VER="${ZIG_VER:-0.17.1}"

if [ "$(id -u)" -eq 0 ]; then
    SUDO=""
elif command -v sudo >/dev/null 2>&1; then
    SUDO="sudo"
elif command -v doas >/dev/null 2>&1; then
    SUDO="doas"
else
    SUDO=""
fi

if command -v pacman >/dev/null 2>&1; then
    echo "=== 1/7 Dependencias del sistema (Arch Linux) ==="
    $SUDO pacman -Syu --noconfirm \
        base-devel git curl wget cmake clang ninja patchelf zsync ccache \
        xorg-server-xvfb dbus libglvnd mesa openssl \
        sdl2 sdl2_image qrencode \
        pipewire alsa-lib libpulse jack2
else
    echo "=== 1/7 Dependencias del sistema (Omitido: no es Arch Linux / pacman no disponible) ==="
fi

echo "=== 2/7 Paquetes debloated (Mesa sin LLVM masivo, etc.) ==="
wget --retry-connrefused --tries=30 "$DEBLOAT_URL" -O ./get-debloated-pkgs.sh
chmod +x ./get-debloated-pkgs.sh
./get-debloated-pkgs.sh --add-common --add-mesa --prefer-nano

echo "=== 3/7 Zig y Java 21 (Eclipse Temurin) ==="
TOOL_DIR="/opt"
if [ ! -w "$TOOL_DIR" ]; then
    TOOL_DIR="$ROOT/.toolchain"
fi
mkdir -p "$TOOL_DIR"

if ! command -v zig >/dev/null 2>&1; then
    ZIG_DIR="zig-$ARCH-linux-$ZIG_VER"
    ZIG_TAR="$ZIG_DIR.tar.xz"
    if [ ! -x "$TOOL_DIR/$ZIG_DIR/zig" ]; then
        wget --retry-connrefused --tries=10 -q "https://ziglang.org/download/$ZIG_VER/$ZIG_TAR"
        tar -xf "$ZIG_TAR" -C "$TOOL_DIR"
        rm -f "$ZIG_TAR"
    fi
    export PATH="$TOOL_DIR/$ZIG_DIR:$PATH"
fi
zig version

JDK_DIR="$TOOL_DIR/jdk21"
if [ ! -x "$JDK_DIR/bin/javac" ]; then
    mkdir -p "$JDK_DIR"
    echo "Descargando OpenJDK 21 (Eclipse Temurin)..."
    JDK_URL="https://github.com/adoptium/temurin21-binaries/releases/download/jdk-21.0.2%2B13/OpenJDK21U-jdk_x64_linux_hotspot_21.0.2_13.tar.gz"
    wget --retry-connrefused --tries=10 -q "$JDK_URL" -O jdk.tar.gz
    tar -xzf jdk.tar.gz -C "$JDK_DIR" --strip-components=1
    rm -f jdk.tar.gz
fi
export JAVA_HOME="$JDK_DIR"
export PATH="$JAVA_HOME/bin:$PATH"
java -version
javac -version

echo "=== 4/7 Compilar Audiosacre + Java Server + j-micx ==="
make clean
make -j"$(nproc)" JAVAC="$JAVA_HOME/bin/javac" KEYTOOL="$JAVA_HOME/bin/keytool"

echo "=== 5/7 Instalar todo en /usr (Requisito de quick-sharun) ==="
$SUDO install -Dm755 bin/j-micx /usr/bin/j-micx
if [ -f bin/audiosacre ]; then
    $SUDO install -Dm755 bin/audiosacre /usr/bin/audiosacre
elif [ -f audiosacre/zig-out/bin/audiosacre ]; then
    $SUDO install -Dm755 audiosacre/zig-out/bin/audiosacre /usr/bin/audiosacre
fi

# Instalar datos de j-micx
$SUDO mkdir -p /usr/share/j-micx/java /usr/share/j-micx/config /usr/share/j-micx/resources/font /usr/share/j-micx/resources/brand
$SUDO cp -r java/*.class /usr/share/j-micx/java/
$SUDO cp config/*.pem config/keystore.jks /usr/share/j-micx/config/ 2>/dev/null || true
$SUDO cp -r resources/font/* /usr/share/j-micx/resources/font/ 2>/dev/null || true
$SUDO cp resources/brand/* /usr/share/j-micx/resources/brand/ 2>/dev/null || true

# Iconos para el sistema y AppImage
$SUDO install -Dm644 resources/brand/logo.svg /usr/share/icons/hicolor/scalable/apps/j-micx.svg
$SUDO install -Dm644 resources/brand/logo.png /usr/share/icons/hicolor/64x64/apps/j-micx.png

# Desktop file estandar para el catalogo (Name con mayuscula para aplicaciones GUI)
$SUDO install -Dm644 resources/j-micx.desktop /usr/share/applications/j-micx.desktop

echo "=== 6/7 Deploy con quick-sharun ==="
wget --retry-connrefused --tries=30 "$SHARUN_URL" -O ./quick-sharun
chmod +x ./quick-sharun

export ICON=/usr/share/icons/hicolor/scalable/apps/j-micx.svg
export DESKTOP=/usr/share/applications/j-micx.desktop
export MAIN_BIN=j-micx
export OUTPATH OUTNAME
export ADD_HOOKS="self-updater.hook:fix-namespaces.hook"
export DEPLOY_OPENGL=1 DEPLOY_SDL=1 DEPLOY_PIPEWIRE=1 DEPLOY_PULSE=1
export STRACE_MODE=1
# ANYLINUX_LIB=0 evita interposicion de LD_PRELOAD que rompe subprocesos
export ANYLINUX_LIB=0

BINS="/usr/bin/j-micx"
if [ -x /usr/bin/audiosacre ]; then
    BINS="$BINS /usr/bin/audiosacre"
fi

# shellcheck disable=SC2086
./quick-sharun $BINS

echo "=== 6b/7 Empaquetar Java 21 Portable y datos extra ==="
mkdir -p AppDir/share/j-micx
cp -rn /usr/share/j-micx/. AppDir/share/j-micx/
mkdir -p AppDir/usr/share
ln -sfn ../share/j-micx AppDir/usr/share/j-micx

# Empaquetar el mismo Java 21 usado para compilar (limpiando herramientas de desarrollo para ahorrar espacio)
mkdir -p AppDir/usr/lib/jvm
cp -r "$JDK_DIR" AppDir/usr/lib/jvm/jre
rm -rf AppDir/usr/lib/jvm/jre/jmods AppDir/usr/lib/jvm/jre/include AppDir/usr/lib/jvm/jre/man AppDir/usr/lib/jvm/jre/lib/src.zip AppDir/usr/lib/jvm/jre/legal
rm -f AppDir/usr/lib/jvm/jre/bin/javac AppDir/usr/lib/jvm/jre/bin/javadoc AppDir/usr/lib/jvm/jre/bin/javap \
      AppDir/usr/lib/jvm/jre/bin/jpackage AppDir/usr/lib/jvm/jre/bin/jshell AppDir/usr/lib/jvm/jre/bin/jar \
      AppDir/usr/lib/jvm/jre/bin/jarsigner AppDir/usr/lib/jvm/jre/bin/jdeprscan AppDir/usr/lib/jvm/jre/bin/jdeps \
      AppDir/usr/lib/jvm/jre/bin/jlink AppDir/usr/lib/jvm/jre/bin/jmod AppDir/usr/lib/jvm/jre/bin/jhsdb \
      AppDir/usr/lib/jvm/jre/bin/jdb AppDir/usr/lib/jvm/jre/bin/jconsole AppDir/usr/lib/jvm/jre/bin/jstat*

# Wrapper inteligente para java (JRE autocontenido o fallback al sistema)
cat > AppDir/bin/java-wrapper <<'EOF'
#!/bin/sh
HERE="$(dirname "$(readlink -f "$0")")/.."
JAVA_BIN="$HERE/usr/lib/jvm/jre/bin/java"
if [ -x "$JAVA_BIN" ]; then
    export JAVA_HOME="$HERE/usr/lib/jvm/jre"
    export LD_LIBRARY_PATH="$JAVA_HOME/lib:$JAVA_HOME/lib/server:${LD_LIBRARY_PATH:-}"
    export PATH="$JAVA_HOME/bin:$PATH"
    exec "$JAVA_BIN" "$@"
fi
if command -v java >/dev/null 2>&1; then
    exec java "$@"
fi
echo "ERROR: No se encontro Java embebido ni en el host." >&2
exit 1
EOF
chmod +x AppDir/bin/java-wrapper

# Variables de entorno runtime para evitar conflictos
echo 'GIO_USE_VFS=local' >> AppDir/.env

echo "=== 6c/7 Verificar integridad del loader sharun ==="
_QS_TMPDIR="${TMPDIR:-/tmp}"
_QS_REFDIR="$(mktemp -d)"
tar -xf "$_QS_TMPDIR/sharun+helper-libs-$ARCH.tar" -C "$_QS_REFDIR" sharun
if ! cmp -s "$_QS_REFDIR/sharun" AppDir/sharun; then
    echo "FATAL: AppDir/sharun difiere del loader original (posible sobrescritura hardlink)" >&2
    exit 1
fi
rm -rf "$_QS_REFDIR"
echo "sharun integro."

PACKAGER="${PACKAGER:-squashfs}"

echo "=== 7/7 Empaquetar (PACKAGER=$PACKAGER) ==="
export OUTPATH OUTNAME UPINFO
if [ "$PACKAGER" = "squashfs" ]; then
    # 1. Asegurar que j-micx.desktop esté presente en la raíz de AppDir y en usr/share/applications
    mkdir -p AppDir/usr/share/applications
    if [ -f "$ROOT/resources/j-micx.desktop" ]; then
        cp -f "$ROOT/resources/j-micx.desktop" AppDir/j-micx.desktop
        cp -f "$ROOT/resources/j-micx.desktop" AppDir/usr/share/applications/j-micx.desktop
    elif [ -f /usr/share/applications/j-micx.desktop ]; then
        cp -f /usr/share/applications/j-micx.desktop AppDir/j-micx.desktop
        cp -f /usr/share/applications/j-micx.desktop AppDir/usr/share/applications/j-micx.desktop
    else
        d="$(find AppDir -name 'j-micx.desktop' -type f 2>/dev/null | head -n 1)"
        [ -n "$d" ] || { echo "FATAL: .desktop no desplegado" >&2; exit 1; }
        cp -f "$d" AppDir/j-micx.desktop
        cp -f "$d" AppDir/usr/share/applications/j-micx.desktop
    fi

    # Eliminar cualquier otro archivo .desktop en la raíz para cumplir con appdir-lint (debe haber exactamente 1)
    for f in AppDir/*.desktop; do
        [ -e "$f" ] || continue
        if [ "$(basename "$f")" != "j-micx.desktop" ]; then
            rm -f "$f"
        fi
    done

    # 2. Configurar iconos en la raíz de AppDir y en share/icons
    mkdir -p AppDir/usr/share/icons/hicolor/scalable/apps
    mkdir -p AppDir/usr/share/icons/hicolor/64x64/apps
    if [ -f "$ROOT/resources/brand/logo.svg" ]; then
        cp -f "$ROOT/resources/brand/logo.svg" AppDir/j-micx.svg
        cp -f "$ROOT/resources/brand/logo.svg" AppDir/usr/share/icons/hicolor/scalable/apps/j-micx.svg
    fi
    if [ -f "$ROOT/resources/brand/logo.png" ]; then
        cp -f "$ROOT/resources/brand/logo.png" AppDir/j-micx.png
        cp -f "$ROOT/resources/brand/logo.png" AppDir/usr/share/icons/hicolor/64x64/apps/j-micx.png
        ln -sf j-micx.png AppDir/.DirIcon
    elif [ -f AppDir/j-micx.svg ]; then
        ln -sf j-micx.svg AppDir/.DirIcon
    fi

    # 3. Validación preventiva para el catálogo (appdir-lint)
    desktop_count=0
    for f in AppDir/*.desktop; do
        [ -e "$f" ] || continue
        desktop_count=$((desktop_count + 1))
    done
    if [ "$desktop_count" -ne 1 ]; then
        echo "FATAL: AppDir debe tener exactamente UN archivo .desktop en la raiz (encontrados: $desktop_count)" >&2
        exit 1
    fi

    mkdir -p "$OUTPATH"
    rm -f "$OUTPATH"/*.AppImage "$OUTPATH"/*.zsync

    # Runtime estatico oficial tipo 2
    wget --retry-connrefused --tries=30 -q \
        "https://github.com/AppImage/type2-runtime/releases/download/continuous/runtime-$ARCH" \
        -O ./runtime-classic
    chmod +x ./runtime-classic
    if readelf -lW ./runtime-classic 2>/dev/null | grep -q 'Requesting program interpreter'; then
        echo "FATAL: el runtime descargado es dinamico, se requiere estatico" >&2
        exit 1
    fi

    # appimagetool oficial upstream
    wget --retry-connrefused --tries=30 -q \
        "https://github.com/AppImage/AppImageKit/releases/download/continuous/appimagetool-$ARCH.AppImage" \
        -O ./appimagetool-classic
    chmod +x ./appimagetool-classic

    AI_ARCH="$ARCH"
    if [ "$ARCH" = "aarch64" ]; then
        AI_ARCH="arm_aarch64"
    fi

    # Compresion gzip con bloques 1M (compatible con squashfuse del catalogo de AppImage)
    APPIMAGE_EXTRACT_AND_RUN=1 ARCH="$AI_ARCH" ./appimagetool-classic \
        --mksquashfs-opt -b --mksquashfs-opt 1M \
        --mksquashfs-opt -comp --mksquashfs-opt gzip \
        --runtime-file ./runtime-classic \
        -u "$UPINFO" AppDir "$OUTPATH/$OUTNAME"

    for z in ./*.zsync; do
        [ -e "$z" ] || continue
        mv -f "$z" "$OUTPATH/"
    done
else
    ./quick-sharun --make-appimage
fi

# Smoke test en entorno headless (Xvfb)
export APPIMAGE_EXTRACT_AND_RUN=1
xvfb-run -a ./quick-sharun --simple-test "$OUTPATH"/*.AppImage

echo "=========================================================="
echo "AppImage creado exitosamente:"
echo "$OUTPATH/$OUTNAME"
echo "Listo para publicar en GitHub Releases y catalogar en appimage.github.io"
echo "=========================================================="
