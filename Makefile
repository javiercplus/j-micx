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
PREFIX = /usr/local
BINDIR = $(PREFIX)/bin
CONFDIR = $(PREFIX)/share/j-micx

# Source Paths
SOURCES = src/main.cpp src/DeviceManager.cpp src/ServerManager.cpp
SOURCES += $(IMGUI_DIR)/imgui.cpp $(IMGUI_DIR)/imgui_demo.cpp $(IMGUI_DIR)/imgui_draw.cpp $(IMGUI_DIR)/imgui_tables.cpp $(IMGUI_DIR)/imgui_widgets.cpp
SOURCES += $(IMGUI_DIR)/backends/imgui_impl_sdl2.cpp $(IMGUI_DIR)/backends/imgui_impl_opengl3.cpp

OBJS = $(addprefix $(BUILD_DIR)/, $(addsuffix .o, $(basename $(notdir $(SOURCES)))))

UNAME_S := $(shell uname -s)
LINUX_GL_LIBS = -lGL

# Include Paths
CXXFLAGS = -I$(IMGUI_DIR) -I$(IMGUI_DIR)/backends -Iinclude
CXXFLAGS += -g -Wall -Wformat

LIBS =

##---------------------------------------------------------------------
## BUILD FLAGS PER PLATFORM
##---------------------------------------------------------------------

ifeq ($(UNAME_S), Linux)
	ECHO_MESSAGE = "Linux"
	LIBS += $(LINUX_GL_LIBS) -ldl `pkg-config --libs sdl2` -lpthread
	CXXFLAGS += `pkg-config --cflags sdl2`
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

$(BUILD_DIR)/%.o: src/%.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(BUILD_DIR)/%.o: %.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(BUILD_DIR)/%.o: $(IMGUI_DIR)/%.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(BUILD_DIR)/%.o: $(IMGUI_DIR)/backends/%.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BIN_DIR):
	mkdir -p $(BIN_DIR)

all: java_server $(BIN_DIR)/$(EXE)
	@echo Build complete for $(ECHO_MESSAGE)

$(BIN_DIR)/$(EXE): $(OBJS) | $(BIN_DIR)
	$(CXX) -o $@ $(OBJS) $(CXXFLAGS) $(LIBS)

# --- JAVA SERVER RULES ---
java_server: $(JAVA_DIR)/HostServer.class $(CONFIG_DIR)/keystore.jks

$(JAVA_DIR)/HostServer.class: $(JAVA_DIR)/HostServer.java
	javac -cp $(JAVA_DIR):$(JAVA_DIR)/Java-WebSocket-1.5.3.jar:$(JAVA_DIR)/slf4j-api-1.7.36.jar $(JAVA_DIR)/HostServer.java

$(CONFIG_DIR)/keystore.jks: $(CONFIG_DIR)/cert.pem $(CONFIG_DIR)/key.pem
	@echo "Generating Java Keystore (JKS) from PEM..."
	openssl pkcs12 -export -in $(CONFIG_DIR)/cert.pem -inkey $(CONFIG_DIR)/key.pem -out $(CONFIG_DIR)/keystore.p12 -name jmic -password pass:password
	keytool -importkeystore -deststorepass password -destkeypass password -destkeystore $(CONFIG_DIR)/keystore.jks -srckeystore $(CONFIG_DIR)/keystore.p12 -srcstoretype PKCS12 -srcstorepass password -alias jmic -noprompt

# --- INSTALL / UNINSTALL ---
install: all
	@echo "Installing to $(PREFIX)..."
	mkdir -p $(BINDIR)
	mkdir -p $(CONFDIR)
	cp $(BIN_DIR)/$(EXE) $(BINDIR)/
	cp $(BIN_DIR)/logica $(BINDIR)/j-micx-setup
	cp -r $(JAVA_DIR)/*.jar $(CONFDIR)/
	cp $(JAVA_DIR)/HostServer.class $(CONFDIR)/
	cp $(CONFIG_DIR)/keystore.jks $(CONFDIR)/
	@echo "Installation complete."
	@echo "Run the GUI: $(BINDIR)/$(EXE)"
	@echo "Run the Java server: java -cp $(CONFDIR):$(CONFDIR)/*.jar HostServer"
	@echo "Setup virtual devices: $(BINDIR)/j-micx-setup"

uninstall:
	@echo "Uninstalling from $(PREFIX)..."
	rm -f $(BINDIR)/$(EXE)
	rm -f $(BINDIR)/j-micx-setup
	rm -rf $(CONFDIR)
	@echo "Uninstallation complete."

clean:
	rm -rf $(BUILD_DIR) $(BIN_DIR)/$(EXE) $(CONFIG_DIR)/keystore.p12 $(CONFIG_DIR)/keystore.jks $(JAVA_DIR)/HostServer.class

setup:
	git clone https://github.com/ocornut/imgui.git

.PHONY: all clean install uninstall setup java_server
