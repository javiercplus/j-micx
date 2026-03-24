#!/bin/sh
# Wrapper para ejecutar j-micx usando las librerías del sistema
# Esto permite usar los drivers de video del sistema anfitrión

set -e

# Directorio del script
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"

# Usar las librerías del sistema para SDL2, GL, X11, etc.
# Esto es necesario para que los drivers de video funcionen
export LD_LIBRARY_PATH="/usr/lib:/usr/lib64:/usr/local/lib:/lib:/lib64"
export LD_LIBRARY_PATH="$LD_LIBRARY_PATH:/usr/lib/x86_64-linux-gnu"

# Si estamos en un build de Nix, usar el binario desde result
if [ -f "$SCRIPT_DIR/../result/bin/j-micx-bin" ]; then
    exec "$SCRIPT_DIR/../result/bin/j-micx-bin" "$@"
elif [ -f "$SCRIPT_DIR/bin/j-micx" ]; then
    # En instalación normal, el binario ya está en PATH
    # pero necesitamos asegurar LD_LIBRARY_PATH
    exec "$SCRIPT_DIR/j-micx-real" "$@"
elif [ -f "./bin/j-micx" ]; then
    # Build local con make
    exec ./bin/j-micx "$@"
else
    echo "Error: j-micx executable not found"
    exit 1
fi
