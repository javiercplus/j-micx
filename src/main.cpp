#include "imgui.h"
#include "imgui_impl_sdl2.h"
#include "imgui_impl_opengl3.h"
#include <stdio.h>
#include <stdlib.h>
#include <SDL.h>
#include <SDL_image.h>
#if defined(IMGUI_IMPL_OPENGL_ES2)
#include <SDL_opengles2.h>
#else
#include <SDL_opengl.h>
#endif
#include "DeviceManager.h"
#include "ServerManager.h"
#include "AdbManager.h"
#include "QRCode.h"
#include "TrayManager.h"
#include "SingleInstance.h"
#include <vector>
#include <string>
#include <unistd.h>
#include <limits.h>
#include <libgen.h>
#include <signal.h>

#ifdef __GLIBC__
#include <execinfo.h>
#define HAS_BACKTRACE 1
#else
#define HAS_BACKTRACE 0
#endif

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

// Global texture for logo
static GLuint g_logoTexture = 0;

// Graceful exit flag for SIGINT / SIGTERM
static volatile sig_atomic_t g_quitRequested = 0;

static void quitSignalHandler(int /*signum*/) {
    g_quitRequested = 1;
}

// Signal handler for debugging crashes
static void signalHandler(int signum) {
    printf("\n[FATAL] Signal %d received\n", signum);
#if HAS_BACKTRACE
    void* array[32];
    size_t size = backtrace(array, 32);
    printf("[FATAL] Backtrace:\n");
    backtrace_symbols_fd(array, size, STDERR_FILENO);
#else
    printf("[FATAL] Backtrace not available (no execinfo)\n");
#endif
    signal(signum, SIG_DFL);
    raise(signum);
}

// Helper function to install signal handlers
static void installSignalHandlers() {
    signal(SIGABRT, signalHandler);
    signal(SIGSEGV, signalHandler);
    signal(SIGFPE, signalHandler);
    signal(SIGILL, signalHandler);
    signal(SIGINT, quitSignalHandler);
    signal(SIGTERM, quitSignalHandler);
}

// Helper to get the current default PulseAudio sink name
static std::string getDefaultSink() {
    std::string result = "";
    FILE* pipe = popen("pactl get-default-sink 2>/dev/null", "r");
    if (pipe) {
        char buffer[256];
        while (fgets(buffer, sizeof(buffer), pipe) != NULL) {
            result += buffer;
        }
        pclose(pipe);
    }
    if (result.empty()) {
        // Fallback for older pactl versions without get-default-sink
        pipe = popen("pactl info 2>/dev/null | grep 'Default Sink:' | sed 's/.*: //'", "r");
        if (pipe) {
            char buffer[256];
            while (fgets(buffer, sizeof(buffer), pipe) != NULL) {
                result += buffer;
            }
            pclose(pipe);
        }
    }
    // Trim trailing whitespace/newlines
    while (!result.empty() && (result.back() == '\n' || result.back() == '\r' || result.back() == ' ')) {
        result.pop_back();
    }
    return result;
}

// Helper function to load texture from file for ImGui Image
static GLuint LoadTextureFromFile(const char* filename) {
    GLuint image = 0;

    if (!filename || filename[0] == '\0') {
        printf("Warning: Empty filename for texture\n");
        return 0;
    }

    FILE* f = fopen(filename, "rb");
    if (!f) {
        printf("Warning: Texture file does not exist: %s\n", filename);
        return 0;
    }
    fclose(f);

    SDL_Surface* surface = IMG_Load(filename);
    if (surface == NULL) {
        printf("Warning: Could not load texture %s: %s\n", filename, IMG_GetError());
        return 0;
    }

    if (surface->w <= 0 || surface->h <= 0 || surface->w > 8192 || surface->h > 8192) {
        printf("Warning: Invalid texture dimensions %dx%d for %s\n", surface->w, surface->h, filename);
        SDL_FreeSurface(surface);
        return 0;
    }

    // Convert surface to RGBA32 format for consistent OpenGL upload
    // SDL_image can return surfaces in many formats (BGRA, ARGB, RGB24, etc.)
    // and different drivers handle format mismatches differently
    SDL_Surface* rgbaSurface = SDL_ConvertSurfaceFormat(surface, SDL_PIXELFORMAT_RGBA8888, 0);
    SDL_FreeSurface(surface);

    if (!rgbaSurface) {
        printf("Warning: Could not convert texture to RGBA: %s\n", SDL_GetError());
        return 0;
    }

    glGenTextures(1, &image);
    if (image == 0) {
        printf("Warning: glGenTextures failed for %s\n", filename);
        SDL_FreeSurface(rgbaSurface);
        return 0;
    }

    glBindTexture(GL_TEXTURE_2D, image);

    GLenum err = glGetError();
    if (err != GL_NO_ERROR) {
        printf("Warning: OpenGL error after glBindTexture: 0x%x\n", err);
        glDeleteTextures(1, &image);
        SDL_FreeSurface(rgbaSurface);
        return 0;
    }

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, rgbaSurface->w, rgbaSurface->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgbaSurface->pixels);

    err = glGetError();
    if (err != GL_NO_ERROR) {
        printf("Warning: OpenGL error after glTexImage2D: 0x%x for %s\n", err, filename);
        glDeleteTextures(1, &image);
        SDL_FreeSurface(rgbaSurface);
        return 0;
    }

    SDL_FreeSurface(rgbaSurface);
    return image;
}

// Material Dark Color Palette (Purple Accent)
#define COL_BASE        ImVec4(0.1294f, 0.1373f, 0.1608f, 1.0f)    // #212129
#define COL_SURFACE0    ImVec4(0.1804f, 0.1922f, 0.2196f, 1.0f)   // #2e3138
#define COL_SURFACE1    ImVec4(0.2392f, 0.2549f, 0.2902f, 1.0f)   // #3d414a
#define COL_SURFACE2    ImVec4(0.3020f, 0.3216f, 0.3647f, 1.0f)   // #4d525d
#define COL_TEXT        ImVec4(0.9020f, 0.9098f, 0.9333f, 1.0f)   // #e6e8ee
#define COL_SUBTEXT     ImVec4(0.6275f, 0.6510f, 0.6902f, 1.0f)   // #a0a6b0
#define COL_BLUE        ImVec4(0.3294f, 0.5882f, 0.9294f, 1.0f)   // #5496ed (info)
#define COL_LAVENDER    ImVec4(0.6784f, 0.7098f, 0.8392f, 1.0f)   // #adb5d6 (headers)
#define COL_SAPPHIRE    ImVec4(0.2745f, 0.6784f, 0.8784f, 1.0f)   // #46ade0 (links)
#define COL_TEAL        ImVec4(0.3176f, 0.7686f, 0.7294f, 1.0f)   // #51c4ba
#define COL_GREEN       ImVec4(0.3098f, 0.7294f, 0.4392f, 1.0f)   // #4fba70 (success)
#define COL_GREEN_HOVER ImVec4(0.25f, 0.62f, 0.35f, 1.0f)         // Hover darker
#define COL_YELLOW      ImVec4(0.9020f, 0.7686f, 0.3451f, 1.0f)   // #e6c458 (warning)
#define COL_PEACH       ImVec4(0.9020f, 0.6196f, 0.4196f, 1.0f)   // #e69f6b
#define COL_RED         ImVec4(0.8784f, 0.3882f, 0.4392f, 1.0f)   // #e06370 (error)
#define COL_RED_HOVER   ImVec4(0.75f, 0.28f, 0.35f, 1.0f)         // Hover darker
#define COL_PURPLE      ImVec4(0.6196f, 0.4392f, 0.9020f, 1.0f)   // #9e70e6 (primary accent)
#define COL_PURPLE_HOVER ImVec4(0.52f, 0.34f, 0.80f, 1.0f)        // Hover darker
#define COL_PINK        ImVec4(0.8784f, 0.4392f, 0.7294f, 1.0f)   // #e070ba

void SetupMaterialDarkStyle() {
    ImGuiStyle& style = ImGui::GetStyle();
    style = ImGuiStyle();

    // Base colors
    style.Colors[ImGuiCol_WindowBg] = COL_BASE;
    style.Colors[ImGuiCol_PopupBg] = COL_SURFACE0;
    style.Colors[ImGuiCol_Border] = ImVec4(0, 0, 0, 0);
    style.Colors[ImGuiCol_FrameBg] = COL_SURFACE1;
    style.Colors[ImGuiCol_FrameBgHovered] = COL_PURPLE;
    style.Colors[ImGuiCol_FrameBgActive] = COL_PURPLE;
    style.Colors[ImGuiCol_TitleBg] = COL_SURFACE0;
    style.Colors[ImGuiCol_TitleBgActive] = COL_PURPLE;
    style.Colors[ImGuiCol_TitleBgCollapsed] = COL_SURFACE0;
    style.Colors[ImGuiCol_MenuBarBg] = COL_SURFACE0;
    style.Colors[ImGuiCol_ScrollbarBg] = COL_BASE;
    style.Colors[ImGuiCol_ScrollbarGrab] = COL_SURFACE1;
    style.Colors[ImGuiCol_ScrollbarGrabHovered] = COL_PURPLE;
    style.Colors[ImGuiCol_ScrollbarGrabActive] = COL_PURPLE;
    style.Colors[ImGuiCol_CheckMark] = COL_GREEN;
    style.Colors[ImGuiCol_SliderGrab] = COL_PURPLE;
    style.Colors[ImGuiCol_SliderGrabActive] = COL_PINK;
    style.Colors[ImGuiCol_Button] = COL_SURFACE1;
    style.Colors[ImGuiCol_ButtonHovered] = COL_PURPLE;
    style.Colors[ImGuiCol_ButtonActive] = COL_PINK;
    style.Colors[ImGuiCol_Header] = COL_SURFACE1;
    style.Colors[ImGuiCol_HeaderHovered] = COL_PURPLE;
    style.Colors[ImGuiCol_HeaderActive] = COL_PINK;
    style.Colors[ImGuiCol_Separator] = COL_SURFACE1;
    style.Colors[ImGuiCol_SeparatorHovered] = COL_PURPLE;
    style.Colors[ImGuiCol_SeparatorActive] = COL_PINK;
    style.Colors[ImGuiCol_ResizeGrip] = COL_SURFACE1;
    style.Colors[ImGuiCol_ResizeGripHovered] = COL_PURPLE;
    style.Colors[ImGuiCol_ResizeGripActive] = COL_PINK;
    style.Colors[ImGuiCol_Tab] = COL_SURFACE1;
    style.Colors[ImGuiCol_TabHovered] = COL_PURPLE;
    style.Colors[ImGuiCol_TabActive] = COL_PURPLE;
    style.Colors[ImGuiCol_TabUnfocused] = COL_SURFACE0;
    style.Colors[ImGuiCol_TabUnfocusedActive] = COL_SURFACE1;
    style.Colors[ImGuiCol_PlotLines] = COL_BLUE;
    style.Colors[ImGuiCol_PlotLinesHovered] = COL_PINK;
    style.Colors[ImGuiCol_PlotHistogram] = COL_PURPLE;
    style.Colors[ImGuiCol_PlotHistogramHovered] = COL_PINK;
    style.Colors[ImGuiCol_Text] = COL_TEXT;
    style.Colors[ImGuiCol_TextDisabled] = COL_SUBTEXT;
    style.Colors[ImGuiCol_TextSelectedBg] = COL_PURPLE;
    style.Colors[ImGuiCol_NavHighlight] = COL_PURPLE;
    style.Colors[ImGuiCol_NavWindowingHighlight] = COL_PURPLE;
    style.Colors[ImGuiCol_NavWindowingDimBg] = ImVec4(0, 0, 0, 0.5f);
    style.Colors[ImGuiCol_ModalWindowDimBg] = ImVec4(0, 0, 0, 0.6f);

    // Material Design spacing
    style.WindowPadding = ImVec2(16, 16);
    style.FramePadding = ImVec2(14, 10);
    style.CellPadding = ImVec2(8, 6);
    style.ItemSpacing = ImVec2(12, 10);
    style.ItemInnerSpacing = ImVec2(8, 8);
    style.IndentSpacing = 20;
    style.ScrollbarSize = 12;
    style.GrabMinSize = 14;

    // Sharp corners (no rounding)
    style.WindowRounding = 0;
    style.ChildRounding = 0;
    style.FrameRounding = 0;
    style.PopupRounding = 0;
    style.ScrollbarRounding = 0;
    style.GrabRounding = 0;
    style.TabRounding = 0;

    // No borders
    style.WindowBorderSize = 0;
    style.ChildBorderSize = 0;
    style.PopupBorderSize = 0;
    style.FrameBorderSize = 0;
    style.TabBorderSize = 0;

    // Alignment
    style.WindowTitleAlign = ImVec2(0.5f, 0.5f);
    style.ButtonTextAlign = ImVec2(0.5f, 0.5f);
}

int main(int, char**)
{
    // Prevent running multiple instances of j-micx at the same time.
    // If already running (e.g. minimized in the system tray), signal it to show its window.
    SingleInstance singleInstance;
    if (!singleInstance.acquire("j-micx")) {
        printf("[INFO] J-micx Manager is already running. Bringing existing window to front.\n");
        return 0;
    }

    // Install signal handlers for better crash debugging
    installSignalHandlers();

    // Do not inhibit desktop screensaver / screen locking (SDL2 disables it by default for games)
    SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1");
#ifdef SDL_HINT_APP_NAME
    SDL_SetHint(SDL_HINT_APP_NAME, "J-micx Manager");
#endif

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER | SDL_INIT_GAMECONTROLLER) != 0) {
        printf("Error: %s\n", SDL_GetError());
        return -1;
    }

    SDL_EnableScreenSaver();

    // Initialize SDL_image BEFORE loading any images
    int imgFlags = IMG_INIT_PNG;
    if (!(IMG_Init(imgFlags) & imgFlags)) {
        printf("Warning: Could not initialize SDL_image PNG support: %s\n", IMG_GetError());
    }

    // Try to create OpenGL context with fallback for older hardware
    SDL_GLContext gl_context = NULL;
    const char* glsl_version = NULL;
    int gl_major, gl_minor;
    bool gl_es = false;
    SDL_Window* window = NULL;

    // Try OpenGL 3.0 first (most common)
    printf("[INFO] Trying OpenGL 3.0...\n");
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    glsl_version = "#version 130";
    gl_major = 3;
    gl_minor = 0;
    gl_es = false;

    window = SDL_CreateWindow("J-micx Manager",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        600, 580,
        SDL_WINDOW_OPENGL | SDL_WINDOW_ALLOW_HIGHDPI);

    if (window) {
        gl_context = SDL_GL_CreateContext(window);
        if (!gl_context) {
            printf("[INFO] OpenGL 3.0 failed: %s\n", SDL_GetError());
            SDL_DestroyWindow(window);
            window = NULL;
        }
    }

    if (!window) {
        // Fallback to OpenGL 2.1
        printf("[INFO] Trying OpenGL 2.1...\n");
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
        SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
        SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
        glsl_version = "#version 120";
        gl_major = 2;
        gl_minor = 1;
        gl_es = false;

        window = SDL_CreateWindow("J-micx Manager",
            SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
            600, 580,
            SDL_WINDOW_OPENGL | SDL_WINDOW_ALLOW_HIGHDPI);

        if (window) {
            gl_context = SDL_GL_CreateContext(window);
            if (!gl_context) {
                printf("[INFO] OpenGL 2.1 failed: %s\n", SDL_GetError());
                SDL_DestroyWindow(window);
                window = NULL;
            }
        }
    }

    if (!window) {
        // Fallback to OpenGL ES 2.0 (for very old hardware or embedded)
        printf("[INFO] Trying OpenGL ES 2.0...\n");
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
        // ES 2.0 often doesn't support stencil/depth well, reduce requirements
        SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 16);
        SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 0);
        glsl_version = "#version 100";
        gl_major = 2;
        gl_minor = 0;
        gl_es = true;

        window = SDL_CreateWindow("J-micx Manager",
            SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
            600, 580,
            SDL_WINDOW_OPENGL | SDL_WINDOW_ALLOW_HIGHDPI);

        if (window) {
            gl_context = SDL_GL_CreateContext(window);
            if (!gl_context) {
                printf("[INFO] OpenGL ES 2.0 failed: %s\n", SDL_GetError());
                SDL_DestroyWindow(window);
                window = NULL;
            }
        }
    }

    if (!window || !gl_context) {
        printf("Error: Could not create OpenGL context\n");
        printf("Error: %s\n", SDL_GetError());
        IMG_Quit();
        SDL_Quit();
        return -1;
    }

    printf("[INFO] Using OpenGL %d.%d%s with %s\n", gl_major, gl_minor, gl_es ? " ES" : "", glsl_version);

    // Enable vsync (ignore failure - some drivers don't support it)
    if (SDL_GL_SetSwapInterval(1) < 0) {
        printf("[WARN] Vsync not supported by driver: %s\n", SDL_GetError());
    }

    // Get the directory where the executable/AppImage is located
    std::string baseDir = ".";
    
    // Try /proc/self/exe first (Linux)
    char exePath[PATH_MAX];
    ssize_t len = readlink("/proc/self/exe", exePath, sizeof(exePath) - 1);
    if (len != -1) {
        exePath[len] = '\0';
        char* dir = dirname(exePath);
        baseDir = std::string(dir);
        
        bool isAppImage = (baseDir.find("/usr/bin") != std::string::npos || 
                          baseDir.find("/AppDir") != std::string::npos);
        
        if (isAppImage) {
            baseDir = baseDir + "/../share/j-micx";
        } else {
            baseDir = baseDir + "/..";
        }
    } else {
        // Fallback: try argv[0] or current directory
        printf("[WARN] Could not resolve executable path via /proc/self/exe, using relative path\n");
    }
    
    std::string logoPath = baseDir + "/resources/brand/logo.png";
    std::string fontPath = baseDir + "/resources/font/roboto.ttf";

    // Load and set window icon (SDL_image already initialized above)
    SDL_Surface* icon = IMG_Load(logoPath.c_str());
    if (icon) {
        SDL_SetWindowIcon(window, icon);
        SDL_FreeSurface(icon);
        printf("[INFO] Window icon loaded from: %s\n", logoPath.c_str());
    } else {
        printf("[WARN] Could not load window icon: %s (tried: %s)\n", IMG_GetError(), logoPath.c_str());
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;

    // Load fonts BEFORE initializing backends
    ImFont* fontDefault = nullptr;
    ImFont* fontBold = nullptr;

    // Try to load Roboto font
    if (!fontPath.empty()) {
        // Check if font file exists
        FILE* fontFile = fopen(fontPath.c_str(), "rb");
        if (fontFile) {
            fclose(fontFile);
            fontDefault = io.Fonts->AddFontFromFileTTF(fontPath.c_str(), 16.0f);
            fontBold = io.Fonts->AddFontFromFileTTF(fontPath.c_str(), 16.0f);
            printf("[INFO] Font loaded from: %s\n", fontPath.c_str());
        } else {
            printf("[WARN] Font file not found: %s, using default\n", fontPath.c_str());
        }
    }

    // Fallback to default font if Roboto failed
    if (!fontDefault) {
        fontDefault = io.Fonts->AddFontDefault();
        fontBold = fontDefault;
    }

    io.FontDefault = fontDefault;

    // Initialize backends (they will handle font atlas building automatically)
    ImGui_ImplSDL2_InitForOpenGL(window, gl_context);
    ImGui_ImplOpenGL3_Init(glsl_version);

    // Load logo texture for About tab (use absolute path)
    g_logoTexture = 0;
    if (!logoPath.empty()) {
        g_logoTexture = LoadTextureFromFile(logoPath.c_str());
        if (g_logoTexture != 0) {
            printf("[INFO] Logo texture loaded\n");
        }
    }

    // Setup Material Dark style
    SetupMaterialDarkStyle();

    ImVec4 clear_color = COL_BASE;
    DeviceManager deviceManager;
    ServerManager serverManager;
    AdbManager adbManager;
    TrayManager trayManager;
    trayManager.init(logoPath);

    bool scrollToBottom = true;
    bool shareSound = false;
    std::string savedDefaultSink;   // Original default sink, restored when sharing is disabled
    bool defaultSinkSaved = false;
    bool windowHidden = false;
    bool minimizeToTray = true;

    auto hideToTray = [&]() {
        if (!windowHidden && trayManager.isAvailable()) {
            SDL_HideWindow(window);
            windowHidden = true;
            printf("[INFO] Minimized to system tray\n");
        }
    };

    auto showFromTray = [&]() {
        if (windowHidden) {
            SDL_ShowWindow(window);
            SDL_RestoreWindow(window);
            SDL_RaiseWindow(window);
            SDL_GL_MakeCurrent(window, gl_context);
            windowHidden = false;
            printf("[INFO] Restored window from system tray\n");
        } else {
            SDL_RestoreWindow(window);
            SDL_RaiseWindow(window);
        }
    };

    bool done = false;
    while (!done && !g_quitRequested) {
        // Restore window if a second instance was launched
        if (singleInstance.pollShowRequest()) {
            showFromTray();
        }

        // Process D-Bus system tray events (blocks up to 50ms when hidden to keep CPU near 0%)
        trayManager.poll(windowHidden ? 50 : 0);

        TrayAction trayAction;
        while (trayManager.popAction(trayAction)) {
            switch (trayAction) {
                case TrayAction::ToggleWindow:
                    if (windowHidden) showFromTray();
                    else hideToTray();
                    break;
                case TrayAction::ShowWindow:
                    showFromTray();
                    break;
                case TrayAction::HideWindow:
                    hideToTray();
                    break;
                case TrayAction::ToggleDriver:
                    deviceManager.toggleDevice();
                    break;
                case TrayAction::ToggleServer:
                    if (serverManager.isRunning()) {
                        serverManager.stop();
                    } else if (shareSound) {
                        serverManager.startWithPCAudio();
                    } else {
                        serverManager.start();
                    }
                    break;
                case TrayAction::ToggleAdb:
                    if (adbManager.isRunning()) {
                        adbManager.stop();
                    } else {
                        adbManager.start();
                    }
                    break;
                case TrayAction::Quit:
                    done = true;
                    break;
            }
        }

        bool suppressedQuit = false;
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL2_ProcessEvent(&event);
            if (event.type == SDL_WINDOWEVENT &&
                event.window.windowID == SDL_GetWindowID(window)) {
                if (event.window.event == SDL_WINDOWEVENT_CLOSE) {
                    if (trayManager.isAvailable() && minimizeToTray) {
                        hideToTray();
                        suppressedQuit = true;
                        // SDL2 queues SDL_QUIT right after closing the last window
                        SDL_FlushEvent(SDL_QUIT);
                    } else {
                        done = true;
                    }
                } else if (event.window.event == SDL_WINDOWEVENT_MINIMIZED) {
                    if (trayManager.isAvailable() && minimizeToTray) {
                        hideToTray();
                    }
                }
            } else if (event.type == SDL_QUIT && !suppressedQuit) {
                if (trayManager.isAvailable() && minimizeToTray && windowHidden) {
                    // Ignore delayed SDL_QUIT emitted from hiding the only window
                } else {
                    done = true;
                }
            }
        }

        // Sync tray tooltip and context menu labels with live state
        TrayState currentTrayState;
        currentTrayState.windowHidden = windowHidden;
        currentTrayState.driverActive = deviceManager.isActive();
        currentTrayState.serverRunning = serverManager.isRunning();
        currentTrayState.adbRunning = adbManager.isRunning();
        trayManager.updateState(currentTrayState);

        if (done || g_quitRequested) {
            break;
        }

        // Skip OpenGL rendering while minimized to system tray
        // (avoids blocking on Wayland frame callbacks and keeps CPU/GPU idle)
        if (windowHidden) {
            continue;
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();

        // Main window
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(io.DisplaySize);
        ImGuiWindowFlags flags = ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                                 ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar;

        ImGui::Begin("J-micx Manager", nullptr, flags);

        // Header
        ImGui::PushStyleColor(ImGuiCol_Text, COL_LAVENDER);
        ImGui::AlignTextToFramePadding();
        ImGui::Text("J-micx Manager");
        ImGui::PopStyleColor();

        if (trayManager.isAvailable()) {
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8, 4));
            float checkboxW = ImGui::CalcTextSize("Minimize to tray").x + ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x;
            float btnW = ImGui::CalcTextSize("To Tray").x + 16.0f;
            float rightControlsW = checkboxW + ImGui::GetStyle().ItemSpacing.x + btnW;
            float rightX = ImGui::GetWindowContentRegionMax().x - rightControlsW;
            if (rightX > ImGui::GetCursorPosX()) {
                ImGui::SameLine(rightX);
            } else {
                ImGui::SameLine();
            }
            ImGui::Checkbox("Minimize to tray", &minimizeToTray);
            ImGui::SameLine();
            if (ImGui::Button("To Tray", ImVec2(btnW, 0))) {
                hideToTray();
            }
            ImGui::PopStyleVar();
        } else {
            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Text, COL_SUBTEXT);
            ImGui::Text(" |  High Quality Audio Streaming");
            ImGui::PopStyleColor();
        }
        ImGui::Separator();
        ImGui::Spacing();

        // Tabs (no horizontal spacing between tab buttons, 1px vertical divider between tabs)
        ImGui::PushStyleVar(ImGuiStyleVar_ItemInnerSpacing, ImVec2(0.0f, 8.0f));
        if (ImGui::BeginTabBar("MainTabs")) {
            auto drawTabDivider = []() {
                ImVec2 rMin = ImGui::GetItemRectMin();
                ImVec2 rMax = ImGui::GetItemRectMax();
                if (rMax.x > rMin.x && rMax.y > rMin.y) {
                    float y1 = rMin.y + 1.0f;
                    float y2 = rMax.y - ImGui::GetStyle().TabBarBorderSize;
                    ImGui::GetWindowDrawList()->AddRectFilled(
                        ImVec2(rMin.x, y1),
                        ImVec2(rMin.x + 1.0f, y2),
                        ImGui::GetColorU32(COL_BASE));
                }
            };

            // ===== AUDIO DRIVER TAB =====
            if (ImGui::BeginTabItem("Audio Driver")) {
                ImGui::PushStyleVar(ImGuiStyleVar_ItemInnerSpacing, ImVec2(8.0f, 8.0f));
                ImGui::Spacing();

                // Sink Name
                ImGui::Text("Sink Name:");
                ImGui::PushItemWidth(-1);
                ImGui::InputText("##SinkName", deviceManager.getSinkName(), 128);
                ImGui::PopItemWidth();
                ImGui::Spacing();

                // Source Name
                ImGui::Text("Source Name:");
                ImGui::PushItemWidth(-1);
                ImGui::InputText("##SourceName", deviceManager.getSourceName(), 128);
                ImGui::PopItemWidth();
                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();

                // Driver Button
                if (deviceManager.isActive()) {
                    ImGui::PushStyleColor(ImGuiCol_Button, COL_RED);
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, COL_RED_HOVER);
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 1));  // Pure white
                    if (fontBold) ImGui::PushFont(fontBold);
                    if (ImGui::Button("DRIVER OFF", ImVec2(-1, 50))) {
                        deviceManager.toggleDevice();
                    }
                    if (fontBold) ImGui::PopFont();
                    ImGui::PopStyleColor(3);
                } else {
                    ImGui::PushStyleColor(ImGuiCol_Button, COL_GREEN);
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, COL_GREEN_HOVER);
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 1));  // Pure white
                    if (fontBold) ImGui::PushFont(fontBold);
                    if (ImGui::Button("DRIVER ON", ImVec2(-1, 50))) {
                        deviceManager.toggleDevice();
                    }
                    if (fontBold) ImGui::PopFont();
                    ImGui::PopStyleColor(3);
                }
                ImGui::Spacing();

                // Status
                ImGui::Separator();
                ImGui::Spacing();
                if (deviceManager.isActive()) {
                    ImGui::TextColored(COL_GREEN, "Status: ACTIVE");
                    ImGui::SameLine();
                    ImGui::TextColored(COL_SUBTEXT, "|");
                    ImGui::SameLine();
                    ImGui::TextColored(COL_BLUE, "Sink: %d", deviceManager.getNullSinkId());
                    ImGui::SameLine();
                    ImGui::TextColored(COL_SUBTEXT, "|");
                    ImGui::SameLine();
                    ImGui::TextColored(COL_BLUE, "Source: %d", deviceManager.getRemapSourceId());
                } else {
                    ImGui::TextColored(COL_RED, "Status: INACTIVE");
                }

                ImGui::PopStyleVar();
                ImGui::EndTabItem();
            }

            // ===== HOST SERVER TAB =====
            bool hostTabOpen = ImGui::BeginTabItem("Host Server");
            drawTabDivider();
            if (hostTabOpen) {
                ImGui::PushStyleVar(ImGuiStyleVar_ItemInnerSpacing, ImVec2(8.0f, 8.0f));
                ImGui::Spacing();

                // Share Sound Checkbox
                bool prevShareSound = shareSound;
                ImGui::Checkbox("Share PC Audio", &shareSound);
                
                // When Share PC Audio is enabled, set plug-j-sink as default sink
                if (shareSound && !prevShareSound) {
                    // Save the current default sink first so we can restore it when
                    // sharing is turned off. Otherwise plug-j-sink stays as the system
                    // default sink and mic-only mode leaks/loops audio through it.
                    std::string currentDefault = getDefaultSink();
                    if (!currentDefault.empty() && currentDefault != deviceManager.getSinkName()) {
                        savedDefaultSink = currentDefault;
                        defaultSinkSaved = true;
                        printf("[INFO] Saved default sink: %s\n", currentDefault.c_str());
                    } else {
                        defaultSinkSaved = false;
                        savedDefaultSink.clear();
                    }
                    std::string sinkName = deviceManager.getSinkName();
                    std::string cmd = "pactl set-default-sink " + sinkName;
                    system(cmd.c_str());
                    printf("[INFO] Set %s as default sink for PC audio sharing\n", sinkName.c_str());
                }

                // When Share PC Audio is disabled, restore the original default sink
                // so plug-j-sink is NOT left as the default output in mic-only mode.
                if (!shareSound && prevShareSound) {
                    if (defaultSinkSaved && !savedDefaultSink.empty()) {
                        std::string cmd = "pactl set-default-sink " + savedDefaultSink;
                        system(cmd.c_str());
                        printf("[INFO] Restored default sink: %s\n", savedDefaultSink.c_str());
                    } else {
                        printf("[INFO] Share PC Audio disabled\n");
                    }
                    defaultSinkSaved = false;
                    savedDefaultSink.clear();
                }
                
                if (shareSound) {
                    ImGui::TextColored(COL_PINK, "Desktop audio will stream to phone");
                    ImGui::TextColored(COL_GREEN, "(%s set as default output)", deviceManager.getSinkName());
                }
                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();

                // Server Button
                if (serverManager.isRunning()) {
                    ImGui::PushStyleColor(ImGuiCol_Button, COL_RED);
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, COL_RED_HOVER);
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 1));  // Pure white
                    if (fontBold) ImGui::PushFont(fontBold);
                    if (ImGui::Button("STOP SERVER", ImVec2(-1, 50))) {
                        serverManager.stop();
                    }
                    if (fontBold) ImGui::PopFont();
                    ImGui::PopStyleColor(3);
                } else {
                    ImGui::PushStyleColor(ImGuiCol_Button, COL_GREEN);
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, COL_GREEN_HOVER);
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 1));  // Pure white
                    if (fontBold) ImGui::PushFont(fontBold);
                    if (ImGui::Button("START SERVER", ImVec2(-1, 50))) {
                        if (shareSound) {
                            serverManager.startWithPCAudio();
                        } else {
                            serverManager.start();
                        }
                    }
                    if (fontBold) ImGui::PopFont();
                    ImGui::PopStyleColor(3);
                }
                ImGui::Spacing();

                // Status
                ImGui::Separator();
                ImGui::Spacing();
                if (serverManager.isRunning()) {
                    ImGui::TextColored(COL_GREEN, "Status: RUNNING");
                    ImGui::Spacing();
                    ImGui::TextColored(COL_SAPPHIRE, "URL: %s", serverManager.getServerURL().c_str());
                    ImGui::TextWrapped("Open this URL on your phone browser");
                    ImGui::TextColored(COL_SUBTEXT, "(Accept self-signed certificate)");
                } else {
                    ImGui::TextColored(COL_YELLOW, "Status: STOPPED");
                }

                // QR Code
                if (serverManager.isRunning()) {
                    ImGui::Spacing();
                    ImGui::Separator();
                    ImGui::Spacing();
                    ImGui::TextColored(COL_LAVENDER, "Scan to Connect:");
                    ImGui::Spacing();

                    std::string url = serverManager.getServerURL();
                    QRCode qr;
                    if (qr.generate(url)) {
                        int qrSize = qr.getSize();
                        float moduleSize = 10;
                        float qrPixelSize = qrSize * moduleSize;
                        float availWidth = ImGui::GetContentRegionAvail().x;
                        float offsetX = (availWidth - qrPixelSize) / 2;
                        if (offsetX < 0) offsetX = 0;
                        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + offsetX);

                        ImDrawList* drawList = ImGui::GetWindowDrawList();
                        ImVec2 cursorPos = ImGui::GetCursorScreenPos();

                        // White background
                        drawList->AddRectFilled(
                            ImVec2(cursorPos.x - 8, cursorPos.y - 8),
                            ImVec2(cursorPos.x + qrPixelSize + 8, cursorPos.y + qrPixelSize + 8),
                            IM_COL32(255, 255, 255, 255), 0.0f);

                        // Black QR modules
                        for (int y = 0; y < qrSize; y++) {
                            for (int x = 0; x < qrSize; x++) {
                                if (qr.getModule(x, y)) {
                                    ImVec2 p1(cursorPos.x + x * moduleSize, cursorPos.y + y * moduleSize);
                                    ImVec2 p2(p1.x + moduleSize, p1.y + moduleSize);
                                    drawList->AddRectFilled(p1, p2, IM_COL32(0, 0, 0, 255));
                                }
                            }
                        }

                        // Mauve border
                        drawList->AddRect(
                            ImVec2(cursorPos.x - 8, cursorPos.y - 8),
                            ImVec2(cursorPos.x + qrPixelSize + 8, cursorPos.y + qrPixelSize + 8),
                            IM_COL32(203, 166, 247, 255), 0.0f, 0, 3.0f);

                        ImGui::Dummy(ImVec2(qrPixelSize, qrPixelSize));
                    }
                }

                ImGui::PopStyleVar();
                ImGui::EndTabItem();
            }

            // ===== USB ADB TAB =====
            bool adbTabOpen = ImGui::BeginTabItem("USB ADB");
            drawTabDivider();
            if (adbTabOpen) {
                ImGui::PushStyleVar(ImGuiStyleVar_ItemInnerSpacing, ImVec2(8.0f, 8.0f));
                ImGui::Spacing();

                // Dependency status
                if (!adbManager.isAdbAvailable()) {
                    ImGui::TextColored(COL_RED, "adb not found in PATH.");
                    ImGui::TextColored(COL_SUBTEXT, "Install it with: sudo apt install android-tools-adb");
                } else if (!adbManager.isAudiosacreAvailable()) {
                    ImGui::TextColored(COL_RED, "audiosacre command not found in PATH.");
                    ImGui::TextColored(COL_SUBTEXT, "Build it from the audiosacre/ directory with: zig build");
                }

                // Device selection: combo listing detected ADB devices
                static std::vector<AdbDevice> adbDevices;
                static bool adbDevicesLoaded = false;
                if (!adbDevicesLoaded) {
                    adbDevices = adbManager.listDevices();
                    adbDevicesLoaded = true;
                }
                ImGui::TextColored(COL_LAVENDER, "Device:");
                const std::string currentSerial = adbManager.getSerial();
                int currentIdx = 0;
                std::vector<std::string> devLabels;
                devLabels.push_back("Auto (first device)");
                for (const auto& d : adbDevices) {
                    std::string lbl = d.serial;
                    if (d.state != "device") lbl += " (" + d.state + ")";
                    devLabels.push_back(lbl);
                    if (d.serial == currentSerial) currentIdx = (int)devLabels.size() - 1;
                }
                ImGui::PushItemWidth(-1);
                if (ImGui::BeginCombo("##AdbDeviceCombo", devLabels[currentIdx].c_str())) {
                    for (int i = 0; i < (int)devLabels.size(); i++) {
                        bool selected = (i == currentIdx);
                        if (ImGui::Selectable(devLabels[i].c_str(), selected)) {
                            if (i == 0) adbManager.setSerial("");
                            else adbManager.setSerial(adbDevices[i - 1].serial);
                            currentIdx = i;
                        }
                    }
                    ImGui::EndCombo();
                }
                ImGui::PopItemWidth();
                ImGui::SameLine();
                if (ImGui::Button("Refresh")) adbDevicesLoaded = false;
                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();

                // Volume control
                ImGui::TextColored(COL_LAVENDER, "Volume:");
                static int adbVolume = 100;
                if (ImGui::SliderInt("##AdbVolume", &adbVolume, 0, 250, "%d%%")) {
                    adbManager.setVolume(adbVolume);
                }
                ImGui::SameLine();
                if (ImGui::Button("Set", ImVec2(60, 0))) {
                    adbManager.setVolume(adbVolume);
                }
                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();

                // Start/Stop forwarding button
                if (adbManager.isRunning()) {
                    ImGui::PushStyleColor(ImGuiCol_Button, COL_RED);
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, COL_RED_HOVER);
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 1));
                    if (fontBold) ImGui::PushFont(fontBold);
                    if (ImGui::Button("STOP AUDIO", ImVec2(-1, 50))) {
                        adbManager.stop();
                    }
                    if (fontBold) ImGui::PopFont();
                    ImGui::PopStyleColor(3);
                } else {
                    ImGui::PushStyleColor(ImGuiCol_Button, COL_GREEN);
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, COL_GREEN_HOVER);
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 1));
                    if (fontBold) ImGui::PushFont(fontBold);
                    if (ImGui::Button("START USB AUDIO", ImVec2(-1, 50))) {
                        adbManager.start();
                    }
                    if (fontBold) ImGui::PopFont();
                    ImGui::PopStyleColor(3);
                }
                ImGui::Spacing();

                // Status
                ImGui::Separator();
                ImGui::Spacing();
                if (adbManager.isRunning()) {
                    ImGui::TextColored(COL_GREEN, "Status: FORWARDING");
                    ImGui::Spacing();
                    ImGui::TextColored(COL_SAPPHIRE, "PulseAudio Source: %s", adbManager.getSourceName().c_str());
                    ImGui::TextWrapped("Tap the microphone icon on your Android device to start recording.");
                } else {
                    ImGui::TextColored(COL_YELLOW, "Status: STOPPED");
                }
                ImGui::Spacing();

                ImGui::PopStyleVar();
                ImGui::EndTabItem();
            }

            // ===== TERMINAL LOG TAB =====
            bool logTabOpen = ImGui::BeginTabItem("Terminal Log");
            drawTabDivider();
            if (logTabOpen) {
                ImGui::PushStyleVar(ImGuiStyleVar_ItemInnerSpacing, ImVec2(8.0f, 8.0f));
                ImGui::Spacing();
                ImGui::TextColored(COL_LAVENDER, "Output Log:");
                ImGui::Separator();
                ImGui::Spacing();

                float footerHeight = ImGui::GetStyle().ItemSpacing.y + ImGui::GetFrameHeightWithSpacing();
                ImGui::BeginChild("ScrollingRegion", ImVec2(0, -footerHeight), true, ImGuiWindowFlags_HorizontalScrollbar);

                // Server log
                const auto& history = serverManager.getHistory();
                for (size_t si = 0; si < history.size(); si++) {
                    const auto& line = history[si];
                    ImGui::PushID((int)si);
                    if (line.find("READY") != std::string::npos ||
                        line.find("started") != std::string::npos ||
                        line.find("connected") != std::string::npos) {
                        ImGui::TextColored(COL_GREEN, "%s", line.c_str());
                    } else if (line.find("Error") != std::string::npos ||
                               line.find("failed") != std::string::npos) {
                        ImGui::TextColored(COL_RED, "%s", line.c_str());
                    } else if (line.find("disconnected") != std::string::npos ||
                               line.find("closed") != std::string::npos) {
                        ImGui::TextColored(COL_YELLOW, "%s", line.c_str());
                    } else {
                        ImGui::TextUnformatted(line.c_str());
                    }
                    ImGui::PopID();
                }

                // ADB log
                const auto& adbHistory = adbManager.getHistory();
                for (size_t li = 0; li < adbHistory.size(); li++) {
                    const auto& line = adbHistory[li];
                    ImGui::PushID((int)li);
                    if (line.find("[+]") != std::string::npos ||
                        line.find("connected") != std::string::npos ||
                        line.find("Streaming") != std::string::npos ||
                        line.find("granted") != std::string::npos) {
                        ImGui::TextColored(COL_GREEN, "%s", line.c_str());
                    } else if (line.find("Error") != std::string::npos ||
                               line.find("failed") != std::string::npos ||
                               line.find("not found") != std::string::npos) {
                        ImGui::TextColored(COL_RED, "%s", line.c_str());
                    } else if (line.find("Waiting") != std::string::npos ||
                               line.find("WARNING") != std::string::npos ||
                               line.find("ACTION") != std::string::npos) {
                        ImGui::TextColored(COL_YELLOW, "%s", line.c_str());
                    } else {
                        ImGui::TextUnformatted(line.c_str());
                    }
                    ImGui::PopID();
                }

                if (scrollToBottom || ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
                    ImGui::SetScrollHereY(1.0f);
                scrollToBottom = false;

                ImGui::EndChild();

                ImGui::PopStyleVar();
                ImGui::EndTabItem();
            }

            // ===== ABOUT TAB =====
            bool aboutTabOpen = ImGui::BeginTabItem("About");
            drawTabDivider();
            if (aboutTabOpen) {
                ImGui::PushStyleVar(ImGuiStyleVar_ItemInnerSpacing, ImVec2(8.0f, 8.0f));
                ImGui::Spacing();

                ImGui::TextColored(COL_LAVENDER, "Version:");
                ImGui::SameLine();
                ImGui::TextColored(COL_SUBTEXT, "1.3.0");
                ImGui::Separator();
                ImGui::Spacing();

                ImGui::TextColored(COL_LAVENDER, "Author");
                ImGui::PushStyleColor(ImGuiCol_Text, COL_SAPPHIRE);
                ImGui::Text("JavierC");
                ImGui::PopStyleColor();
                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();

                ImGui::TextColored(COL_LAVENDER, "Description");
                ImGui::Spacing();
                ImGui::TextWrapped(
                    "J-micx is a high-quality audio streaming solution that allows you to "
                    "use your phone as a microphone on your PC. It features low latency, "
                    "SSL-encrypted connections, and supports both microphone and PC audio sharing."
                );
                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();

                ImGui::TextColored(COL_LAVENDER, "Licenses");
                ImGui::Spacing();

                // BSD-3-Clause for HostServer
                ImGui::PushStyleColor(ImGuiCol_Header, COL_SURFACE1);
                if (ImGui::CollapsingHeader("HostServer - BSD 3-Clause License")) {
                    ImGui::PushStyleColor(ImGuiCol_Text, COL_SUBTEXT);
                    ImGui::TextWrapped(
                        "Copyright (c) 2026 JavierC. All rights reserved.\n\n"
                        "Redistribution and use in source and binary forms, with or without "
                        "modification, are permitted provided that the following conditions are met:\n\n"
                        "1. Redistributions of source code must retain the above copyright notice, "
                        "this list of conditions and the following disclaimer.\n\n"
                        "2. Redistributions in binary form must reproduce the above copyright notice, "
                        "this list of conditions and the following disclaimer in the documentation "
                        "and/or other materials provided with the distribution.\n\n"
                        "3. Neither the name of the copyright holder nor the names of its contributors "
                        "may be used to endorse or promote products derived from this software without "
                        "specific prior written permission."
                    );
                    ImGui::PopStyleColor();
                }
                ImGui::PopStyleColor();
                ImGui::Spacing();

                // WTFPL for rest of the project
                ImGui::PushStyleColor(ImGuiCol_Header, COL_SURFACE1);
                if (ImGui::CollapsingHeader("j-micx (GUI, Drivers) - WTFPL License")) {
                    ImGui::PushStyleColor(ImGuiCol_Text, COL_SUBTEXT);
                    ImGui::TextWrapped(
                        "            DO WHAT THE FUCK YOU WANT TO PUBLIC LICENSE\n"
                        "                    Version 2, December 2004\n\n"
                        " Copyright (C) 2024 JavierC\n\n"
                        " Everyone is permitted to copy and distribute verbatim or modified\n"
                        " copies of this document, and anyone is free to use this work for\n"
                        " any purpose whatsoever, under the terms of the WTFPL Version 2.\n\n"
                        "            DO WHAT THE FUCK YOU WANT TO PUBLIC LICENSE\n"
                        "   TERMS AND CONDITIONS FOR COPYING, DISTRIBUTION AND USE\n\n"
                        "  0. You just DO WHAT THE FUCK YOU WANT TO."
                    );
                    ImGui::PopStyleColor();
                }
                ImGui::PopStyleColor();
                ImGui::Spacing();

                ImGui::PopStyleVar();
                ImGui::EndTabItem();
            }

            ImGui::EndTabBar();
        }
        ImGui::PopStyleVar();

        ImGui::End();

        // Render
        ImGui::Render();
        int displayW = (int)io.DisplaySize.x;
        int displayH = (int)io.DisplaySize.y;
        if (displayW > 0 && displayH > 0) {
            glViewport(0, 0, displayW, displayH);
            glClearColor(clear_color.x, clear_color.y, clear_color.z, clear_color.w);
            glClear(GL_COLOR_BUFFER_BIT);
            ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        }
        
        // Check for OpenGL errors after rendering
        GLenum err = glGetError();
        if (err != GL_NO_ERROR) {
            printf("[WARN] OpenGL error during render: 0x%x\n", err);
        }
        
        SDL_GL_SwapWindow(window);
    }

    // Cleanly unregister system tray before tearing down SDL/OpenGL
    trayManager.shutdown();

    // If the app exits while Share PC Audio is still on, restore the original
    // default sink so plug-j-sink is not left as the system default output.
    if (defaultSinkSaved && !savedDefaultSink.empty()) {
        std::string cmd = "pactl set-default-sink " + savedDefaultSink;
        system(cmd.c_str());
        printf("[INFO] Restored default sink on exit: %s\n", savedDefaultSink.c_str());
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();

    // Delete logo texture safely
    if (g_logoTexture != 0) {
        glDeleteTextures(1, &g_logoTexture);
        g_logoTexture = 0;
    }

    // Cleanup in reverse order of initialization
    SDL_GL_DeleteContext(gl_context);
    if (window) {
        SDL_DestroyWindow(window);
    }
    IMG_Quit();
    SDL_Quit();

    return 0;
}
