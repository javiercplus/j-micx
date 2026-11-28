#
# Makefile to build the ImGui + SDL2 + OpenGL3 example + Java Server
#

# Directories
EXE = j-micx
IMGUI_DIR = ./imgui
BUILD_DIR = build
JAVA_DIR = java
CONFIG_DIR = config
BIN_DIR = bin

# Installation paths
PREFIX ?= /usr/local
BINDIR = $(PREFIX)/bin
CONFDIR = $(PREFIX)/share/j-micx

# Java tools (auto-detect javac/keytool from PATH or common JDK locations)
JAVAC ?= $(shell \
  command -v javac 2>/dev/null || \
  ls /usr/lib/jvm/*/bin/javac 2>/dev/null | head -n1 || \
  echo javac)
KEYTOOL ?= $(shell \
  command -v keytool 2>/dev/null || \
  ls /usr/lib/jvm/*/bin/keytool 2>/dev/null | head -n1 || \
  echo keytool)

# Source Paths
SOURCES = src/main.cpp src/AppStyle.cpp src/AppUI.cpp src/DeviceManager.cpp src/ServerManager.cpp src/AdbManager.cpp src/QRCode.cpp src/TrayManager.cpp src/TrayMenu.cpp
SOURCES += $(IMGUI_DIR)/imgui.cpp $(IMGUI_DIR)/imgui_demo.cpp $(IMGUI_DIR)/imgui_draw.cpp $(IMGUI_DIR)/imgui_tables.cpp $(IMGUI_DIR)/imgui_widgets.cpp
SOURCES += $(IMGUI_DIR)/backends/imgui_impl_sdl2.cpp $(IMGUI_DIR)/backends/imgui_impl_opengl3.cpp

OBJS = $(addprefix $(BUILD_DIR)/, $(addsuffix .o, $(basename $(notdir $(SOURCES)))))

UNAME_S := $(shell uname -s)
LINUX_GL_LIBS = -lGL

# Include Paths
CXXFLAGS = -I$(IMGUI_DIR) -I$(IMGUI_DIR)/backends -Iinclude
CXXFLAGS += -g -Wall -Wformat `pkg-config --cflags sdl2`
CXXFLAGS += `pkg-config --cflags libqrencode`
CXXFLAGS += `pkg-config --cflags SDL2_image`

LIBS =

##---------------------------------------------------------------------
## BUILD FLAGS PER PLATFORM
##---------------------------------------------------------------------

ifeq ($(UNAME_S), Linux)
	ECHO_MESSAGE = "Linux"
	LIBS += $(LINUX_GL_LIBS) -ldl `pkg-config --libs sdl2` -lpthread
	LIBS += `pkg-config --libs libqrencode`
	LIBS += `pkg-config --libs SDL2_image`
	LIBS += `pkg-config --libs dbus-1`
	CXXFLAGS += `pkg-config --cflags sdl2`
	CXXFLAGS += `pkg-config --cflags dbus-1`
endif

ifeq ($(UNAME_S), Darwin)
	ECHO_MESSAGE = "Mac OS X"
	LIBS += -framework OpenGL -framework Cocoa -framework IOKit -framework CoreVideo `sdl2-config --libs`
	LIBS += -L/usr/local/lib -L/opt/local/lib
	CXXFLAGS += `sdl2-config --cflags` -I/usr/local/include -I/opt/local/include
endif

##---------------------------------------------------------------------
## BUILD RULES
##---------------------------------------------------------------------

.PHONY: all clean install uninstall setup java_server cpp_server help appimage audiosacre copy_audiosacre

# Default target - build everything
all: $(BIN_DIR)/$(EXE) java_server audiosacre copy_resources copy_java_to_bin copy_audiosacre
	@echo "=============================================="
	@echo "Build complete for $(ECHO_MESSAGE)"
	@echo "=============================================="
	@echo "Executable: $(BIN_DIR)/$(EXE)"
	@echo "Java Server: $(BIN_DIR)/java/HostServer.class"
	@echo "Keystore: $(CONFIG_DIR)/keystore.jks"
	@echo "Resources: $(BIN_DIR)/resources/"
	@echo "Audiosacre: $(BIN_DIR)/audiosacre"
	@echo "=============================================="

# C++ Executable
$(BIN_DIR)/$(EXE): $(OBJS) | $(BIN_DIR)
	$(CXX) -o $@ $(OBJS) $(CXXFLAGS) $(LIBS)

$(BUILD_DIR)/main.o: src/main.cpp include/AppStyle.h include/AppUI.h include/TrayManager.h include/SingleInstance.h | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(BUILD_DIR)/AppStyle.o: src/AppStyle.cpp include/AppStyle.h | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(BUILD_DIR)/AppUI.o: src/AppUI.cpp include/AppUI.h include/AppStyle.h include/QRCode.h | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(BUILD_DIR)/DeviceManager.o: src/DeviceManager.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(BUILD_DIR)/ServerManager.o: src/ServerManager.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(BUILD_DIR)/AdbManager.o: src/AdbManager.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(BUILD_DIR)/QRCode.o: src/QRCode.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(BUILD_DIR)/TrayManager.o: src/TrayManager.cpp include/TrayManager.h include/TrayDBusHelpers.h | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(BUILD_DIR)/TrayMenu.o: src/TrayMenu.cpp include/TrayManager.h include/TrayDBusHelpers.h | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(BUILD_DIR)/imgui.o: $(IMGUI_DIR)/imgui.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(BUILD_DIR)/imgui_demo.o: $(IMGUI_DIR)/imgui_demo.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(BUILD_DIR)/imgui_draw.o: $(IMGUI_DIR)/imgui_draw.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(BUILD_DIR)/imgui_tables.o: $(IMGUI_DIR)/imgui_tables.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(BUILD_DIR)/imgui_widgets.o: $(IMGUI_DIR)/imgui_widgets.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(BUILD_DIR)/imgui_impl_sdl2.o: $(IMGUI_DIR)/backends/imgui_impl_sdl2.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(BUILD_DIR)/imgui_impl_opengl3.o: $(IMGUI_DIR)/backends/imgui_impl_opengl3.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BIN_DIR):
	mkdir -p $(BIN_DIR)

# Copy resources (fonts, etc)
copy_resources: | $(BIN_DIR)
	@echo "Copying resources..."
	mkdir -p $(BIN_DIR)/resources/font
	mkdir -p $(BIN_DIR)/resources/brand
	cp -r resources/font/* $(BIN_DIR)/resources/font/ 2>/dev/null || true
	cp resources/brand/logo.png $(BIN_DIR)/resources/brand/ 2>/dev/null || true
	@echo "Resources copied to $(BIN_DIR)/resources/"

# Copy Java files to bin (for portable execution)
copy_java_to_bin: java_server | $(BIN_DIR)
	@echo "Copying Java files to bin..."
	mkdir -p $(BIN_DIR)/java
	cp $(JAVA_DIR)/*.class $(BIN_DIR)/java/
	@echo "Java files copied to $(BIN_DIR)/java/"

# Build the audiosacre Zig ADB/USB audio client
audiosacre:
	@echo "Building audiosacre (Zig)..."
	cd audiosacre && zig build --summary none
	@echo "audiosacre built."

# Copy audiosacre binary to bin
copy_audiosacre: audiosacre | $(BIN_DIR)
	@echo "Copying audiosacre to bin..."
	cp audiosacre/zig-out/bin/audiosacre $(BIN_DIR)/audiosacre
	chmod +x $(BIN_DIR)/audiosacre
	@echo "audiosacre copied to $(BIN_DIR)/audiosacre"

# Java Servers (TWO SEPARATE SERVERS)
java_server: $(JAVA_DIR)/HostServer.class $(JAVA_DIR)/HostServerPC.class $(CONFIG_DIR)/keystore.jks
	@echo "Java servers build complete."
	@echo "  - HostServer.class: Mic only (original)"
	@echo "  - HostServerPC.class: Mic + PC audio (new)"

$(JAVA_DIR)/HostServer.class: $(JAVA_DIR)/HostServer.java $(JAVA_DIR)/HttpsWsServer.java $(JAVA_DIR)/MicDevices.java
	@echo "Compiling Java server (mic only)..."
	$(JAVAC) -cp $(JAVA_DIR) $(JAVA_DIR)/HttpsWsServer.java $(JAVA_DIR)/MicDevices.java $(JAVA_DIR)/HostServer.java

$(JAVA_DIR)/HostServerPC.class: $(JAVA_DIR)/HostServerPC.java $(JAVA_DIR)/HttpsWsServer.java $(JAVA_DIR)/MicDevices.java
	@echo "Compiling Java server (PC audio sharing)..."
	$(JAVAC) -cp $(JAVA_DIR) $(JAVA_DIR)/HttpsWsServer.java $(JAVA_DIR)/MicDevices.java $(JAVA_DIR)/HostServerPC.java

$(CONFIG_DIR)/keystore.jks: $(CONFIG_DIR)/cert.pem $(CONFIG_DIR)/key.pem
	@echo "Generating Java Keystore (JKS) from PEM..."
	openssl pkcs12 -export -legacy -in $(CONFIG_DIR)/cert.pem -inkey $(CONFIG_DIR)/key.pem -out $(CONFIG_DIR)/keystore.p12 -name jmic -password pass:password
	$(KEYTOOL) -importkeystore -deststorepass password -destkeypass password -destkeystore $(CONFIG_DIR)/keystore.jks -srckeystore $(CONFIG_DIR)/keystore.p12 -srcstoretype PKCS12 -srcstorepass password -alias jmic -noprompt

# Install
install: all
	@echo ""
	@echo "=============================================="
	@echo "Installing to $(PREFIX)..."
	@echo "=============================================="
	mkdir -p $(BINDIR)
	mkdir -p $(CONFDIR)
	cp $(BIN_DIR)/$(EXE) $(BINDIR)/
	cp $(BIN_DIR)/audiosacre $(BINDIR)/audiosacre
	cp $(BIN_DIR)/logica $(BINDIR)/j-micx-setup
	cp $(BIN_DIR)/java/*.class $(CONFDIR)/
	cp $(CONFIG_DIR)/keystore.jks $(CONFDIR)/
	mkdir -p $(CONFDIR)/resources/font
	mkdir -p $(CONFDIR)/resources/brand
	cp -r resources/font/* $(CONFDIR)/resources/font/ 2>/dev/null || true
	cp resources/brand/logo.png $(CONFDIR)/resources/brand/ 2>/dev/null || true
	mkdir -p $(PREFIX)/share/applications
	cp resources/j-micx.desktop $(PREFIX)/share/applications/ 2>/dev/null || true
	mkdir -p $(PREFIX)/share/icons/hicolor/scalable/apps
	cp resources/brand/logo.svg $(PREFIX)/share/icons/hicolor/scalable/apps/j-micx.svg 2>/dev/null || true
	mkdir -p $(PREFIX)/share/icons/hicolor/64x64/apps
	cp resources/brand/logo.png $(PREFIX)/share/icons/hicolor/64x64/apps/j-micx.png 2>/dev/null || true
	mkdir -p $(PREFIX)/share/pixmaps
	cp resources/brand/logo.png $(PREFIX)/share/pixmaps/j-micx.png 2>/dev/null || true
	@echo ""
	@echo "=============================================="
	@echo "Installation complete."
	@echo "=============================================="
	@echo "Run the GUI: $(BINDIR)/$(EXE)"
	@echo "Run the Java server: java -cp $(CONFDIR) HostServer"
	@echo "Setup virtual devices: $(BINDIR)/j-micx-setup"
	@echo "ADB USB audio (audiosacre): $(BINDIR)/audiosacre"
	@echo "=============================================="

# Uninstall
uninstall:
	@echo ""
	@echo "=============================================="
	@echo "Uninstalling from $(PREFIX)..."
	@echo "=============================================="
	rm -f $(BINDIR)/$(EXE)
	rm -f $(BINDIR)/audiosacre
	rm -f $(BINDIR)/j-micx-setup
	rm -rf $(CONFDIR)
	rm -f $(PREFIX)/share/applications/j-micx.desktop
	rm -f $(PREFIX)/share/icons/hicolor/scalable/apps/j-micx.svg
	rm -f $(PREFIX)/share/icons/hicolor/64x64/apps/j-micx.png
	rm -f $(PREFIX)/share/pixmaps/j-micx.png
	@echo ""
	@echo "=============================================="
	@echo "Uninstallation complete."
	@echo "=============================================="

# Clean
clean:
	@echo "Cleaning build artifacts..."
	rm -rf $(BUILD_DIR)
	rm -f $(BIN_DIR)/$(EXE)
	rm -f $(BIN_DIR)/audiosacre
	rm -rf $(BIN_DIR)/java
	rm -rf $(BIN_DIR)/resources
	rm -f $(CONFIG_DIR)/keystore.p12
	rm -f $(CONFIG_DIR)/keystore.jks
	rm -f $(JAVA_DIR)/*.class
	@echo "Clean complete."


# Setup ImGui
setup:
	git clone https://github.com/ocornut/imgui.git

# AppImage
appimage:
	@echo "Building AppImage..."
	chmod +x appimage/build-appimage.sh
	./appimage/build-appimage.sh
	@echo ""
	@echo "AppImage build complete!"
	@echo "Run with: ./J-micx-x86_64.AppImage"

appimage-sharun:
	@echo "Building AppImage (quick-sharun AnyLinux)..."
	chmod +x appimage/build-appimage-sharun.sh
	./appimage/build-appimage-sharun.sh
	@echo ""
	@echo "AppImage build complete!"

# Help
help:
	@echo "=============================================="
	@echo "j-micx Build System"
	@echo "=============================================="
	@echo ""
	@echo "Targets:"
	@echo "  all          - Build C++ executable and Java server (default)"
	@echo "  java_server  - Build only the Java server"
	@echo "  appimage     - Build AppImage package (using linuxdeploy)"
	@echo "  clean        - Remove all build artifacts"
	@echo "  install      - Install to $(PREFIX)"
	@echo "  uninstall    - Remove installed files"
	@echo "  setup        - Clone ImGui repository"
	@echo "  help         - Show this help message"
	@echo ""
	@echo "Variables:"
	@echo "  PREFIX       - Installation prefix (default: /usr/local)"
	@echo ""
	@echo "Examples:"
	@echo "  make                    - Build everything"
	@echo "  make appimage           - Build AppImage package"
	@echo "  make PREFIX=/opt/local  - Build with custom prefix"
	@echo "  make install            - Build and install"
	@echo "  ./J-micx-x86_64.AppImage - Run AppImage"
	@echo "=============================================="
