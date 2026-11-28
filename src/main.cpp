#include "imgui.h"
#include "imgui_impl_sdl2.h"
#include "imgui_impl_opengl3.h"
#include "AppStyle.h"
#include "AppUI.h"
#include "DeviceManager.h"
#include "ServerManager.h"
#include "AdbManager.h"
#include "TrayManager.h"
#include "SingleInstance.h"

#include <SDL.h>
#include <SDL_image.h>
#include <cstdio>
#include <cstdlib>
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

static GLuint g_logoTexture = 0;
static volatile sig_atomic_t g_quitRequested = 0;

static void quitSignalHandler(int /*signum*/) {
    g_quitRequested = 1;
}

static void crashSignalHandler(int signum) {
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

static void installSignalHandlers() {
    signal(SIGABRT, crashSignalHandler);
    signal(SIGSEGV, crashSignalHandler);
    signal(SIGFPE, crashSignalHandler);
    signal(SIGILL, crashSignalHandler);
    signal(SIGINT, quitSignalHandler);
    signal(SIGTERM, quitSignalHandler);
}

struct GlWindowContext {
    SDL_Window* window = nullptr;
    SDL_GLContext glContext = nullptr;
    const char* glslVersion = nullptr;
};

static bool tryCreateGlWindow(GlWindowContext& out, int profileMask, int major, int minor,
                              int depthBits, int stencilBits, const char* glsl, const char* label) {
    printf("[INFO] Trying %s...\n", label);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, profileMask);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, major);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, minor);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, depthBits);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, stencilBits);

    SDL_Window* win = SDL_CreateWindow("J-micx Manager",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        600, 580,
        SDL_WINDOW_OPENGL | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!win) return false;

    SDL_GLContext ctx = SDL_GL_CreateContext(win);
    if (!ctx) {
        printf("[INFO] %s failed: %s\n", label, SDL_GetError());
        SDL_DestroyWindow(win);
        return false;
    }

    out.window = win;
    out.glContext = ctx;
    out.glslVersion = glsl;
    printf("[INFO] Using %s with %s\n", label, glsl);
    return true;
}

static std::string resolveBaseDir() {
    // Pick the first candidate that actually contains the bundled resources.
    // (A plain substring check like "/bin" matched the local ./bin build and
    // pointed to a non-existent share/j-micx, so the Roboto font never loaded.)
    auto hasResources = [](const std::string& base) {
        return access((base + "/resources/font/roboto.ttf").c_str(), F_OK) == 0;
    };

    std::vector<std::string> candidates;
    const char* envAppDir = getenv("APPDIR");
    if (envAppDir && *envAppDir) {
        candidates.push_back(std::string(envAppDir) + "/share/j-micx");
        candidates.push_back(std::string(envAppDir) + "/usr/share/j-micx");
    }

    char exePath[PATH_MAX];
    ssize_t len = readlink("/proc/self/exe", exePath, sizeof(exePath) - 1);
    if (len != -1) {
        exePath[len] = '\0';
        std::string dir(dirname(exePath));
        candidates.push_back(dir + "/..");                 // local build: bin/../resources
        candidates.push_back(dir + "/../share/j-micx");    // AppImage / make install
        candidates.push_back(dir);
    }

    for (const auto& c : candidates) {
        if (hasResources(c)) return c;
    }
    printf("[WARN] Could not locate resources directory, using relative path\n");
    return candidates.empty() ? "." : candidates.front();
}

int main(int, char**) {
    // Prevent running multiple instances of j-micx at the same time.
    // If already running (e.g. minimized in the system tray), signal it to show its window.
    SingleInstance singleInstance;
    if (!singleInstance.acquire("j-micx")) {
        printf("[INFO] J-micx Manager is already running. Bringing existing window to front.\n");
        return 0;
    }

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

    int imgFlags = IMG_INIT_PNG;
    if (!(IMG_Init(imgFlags) & imgFlags)) {
        printf("Warning: Could not initialize SDL_image PNG support: %s\n", IMG_GetError());
    }

    // Create OpenGL context with fallback for older hardware
    GlWindowContext glWin;
    bool ok = tryCreateGlWindow(glWin, SDL_GL_CONTEXT_PROFILE_CORE, 3, 0, 24, 8, "#version 130", "OpenGL 3.0") ||
              tryCreateGlWindow(glWin, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY, 2, 1, 24, 8, "#version 120", "OpenGL 2.1") ||
              tryCreateGlWindow(glWin, SDL_GL_CONTEXT_PROFILE_ES, 2, 0, 16, 0, "#version 100", "OpenGL ES 2.0");

    if (!ok) {
        printf("Error: Could not create OpenGL context: %s\n", SDL_GetError());
        IMG_Quit();
        SDL_Quit();
        return -1;
    }

    SDL_Window* window = glWin.window;
    SDL_GLContext glContext = glWin.glContext;

    if (SDL_GL_SetSwapInterval(1) < 0) {
        printf("[WARN] Vsync not supported by driver: %s\n", SDL_GetError());
    }

    std::string baseDir = resolveBaseDir();
    std::string logoPath = baseDir + "/resources/brand/logo.png";
    std::string fontPath = baseDir + "/resources/font/roboto.ttf";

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
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;

    ImFont* fontDefault = nullptr;
    ImFont* fontBold = nullptr;
    if (FILE* fontFile = fopen(fontPath.c_str(), "rb")) {
        fclose(fontFile);
        fontDefault = io.Fonts->AddFontFromFileTTF(fontPath.c_str(), 16.0f);
        fontBold = io.Fonts->AddFontFromFileTTF(fontPath.c_str(), 16.0f);
        printf("[INFO] Font loaded from: %s\n", fontPath.c_str());
    } else {
        printf("[WARN] Font file not found: %s, using default\n", fontPath.c_str());
    }
    if (!fontDefault) {
        fontDefault = io.Fonts->AddFontDefault();
        fontBold = fontDefault;
    }
    io.FontDefault = fontDefault;

    ImGui_ImplSDL2_InitForOpenGL(window, glContext);
    ImGui_ImplOpenGL3_Init(glWin.glslVersion);

    g_logoTexture = LoadTextureFromFile(logoPath.c_str());
    if (g_logoTexture != 0) {
        printf("[INFO] Logo texture loaded\n");
    }

    AppTheme currentTheme = AppTheme::Light;
    bool minimizeToTray = true;
    LoadAppSettings(currentTheme, minimizeToTray);
    SetAppTheme(currentTheme);

    DeviceManager deviceManager;
    ServerManager serverManager;
    AdbManager adbManager;
    TrayManager trayManager;
    trayManager.init(logoPath);

    bool windowHidden = false;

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
            SDL_GL_MakeCurrent(window, glContext);
            windowHidden = false;
            printf("[INFO] Restored window from system tray\n");
        } else {
            SDL_RestoreWindow(window);
            SDL_RaiseWindow(window);
        }
    };

    AppUIContext uiCtx{ deviceManager, serverManager, adbManager, trayManager };
    uiCtx.fontBold = fontBold;
    uiCtx.onHideToTray = hideToTray;
    uiCtx.currentTheme = currentTheme;
    uiCtx.minimizeToTray = minimizeToTray;

    ImVec4 clearColor = COL_BASE;

    // Theme changes are requested mid-frame by the UI but applied before the
    // next NewFrame(), so the style color stack is empty when the style is reset.
    bool themeChangePending = false;
    AppTheme pendingTheme = currentTheme;
    uiCtx.onThemeChange = [&](AppTheme newTheme) {
        pendingTheme = newTheme;
        themeChangePending = true;
    };
    bool done = false;

    while (!done && !g_quitRequested) {
        if (singleInstance.pollShowRequest()) {
            showFromTray();
        }

        trayManager.poll(windowHidden ? 50 : 0);

        TrayAction trayAction;
        while (trayManager.popAction(trayAction)) {
            switch (trayAction) {
                case TrayAction::ToggleWindow:
                    if (windowHidden) showFromTray();
                    else hideToTray();
                    break;
                case TrayAction::ShowWindow:   showFromTray(); break;
                case TrayAction::HideWindow:   hideToTray(); break;
                case TrayAction::ToggleDriver: deviceManager.toggleDevice(); break;
                case TrayAction::ToggleServer:
                    if (serverManager.isRunning()) serverManager.stop();
                    else {
                        serverManager.setSinkName(deviceManager.getSinkName());
                        if (uiCtx.shareSound) serverManager.startWithPCAudio();
                        else serverManager.start();
                    }
                    break;
                case TrayAction::ToggleAdb:
                    if (adbManager.isRunning()) adbManager.stop();
                    else adbManager.start();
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
                    if (trayManager.isAvailable() && uiCtx.minimizeToTray) {
                        hideToTray();
                        suppressedQuit = true;
                        SDL_FlushEvent(SDL_QUIT);
                    } else {
                        done = true;
                    }
                } else if (event.window.event == SDL_WINDOWEVENT_MINIMIZED) {
                    if (trayManager.isAvailable() && uiCtx.minimizeToTray) {
                        hideToTray();
                    }
                }
            } else if (event.type == SDL_QUIT && !suppressedQuit) {
                if (!(trayManager.isAvailable() && uiCtx.minimizeToTray && windowHidden)) {
                    done = true;
                }
            }
        }

        TrayState trayState;
        trayState.windowHidden  = windowHidden;
        trayState.driverActive  = deviceManager.isActive();
        trayState.serverRunning = serverManager.isRunning();
        trayState.adbRunning    = adbManager.isRunning();
        trayManager.updateState(trayState);

        if (done || g_quitRequested) {
            break;
        }

        // Skip OpenGL rendering while minimized to system tray
        if (windowHidden) {
            continue;
        }

        if (themeChangePending) {
            themeChangePending = false;
            uiCtx.currentTheme = pendingTheme;
            SetAppTheme(pendingTheme);
            clearColor = COL_BASE;
            SaveAppSettings(pendingTheme, uiCtx.minimizeToTray);
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();

        renderMainUI(uiCtx, io.DisplaySize);

        ImGui::Render();
        int displayW = static_cast<int>(io.DisplaySize.x);
        int displayH = static_cast<int>(io.DisplaySize.y);
        if (displayW > 0 && displayH > 0) {
            glViewport(0, 0, displayW, displayH);
            glClearColor(clearColor.x, clearColor.y, clearColor.z, clearColor.w);
            glClear(GL_COLOR_BUFFER_BIT);
            ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        }

        GLenum err = glGetError();
        if (err != GL_NO_ERROR) {
            printf("[WARN] OpenGL error during render: 0x%x\n", err);
        }

        SDL_GL_SwapWindow(window);
    }

    trayManager.shutdown();
    restoreDefaultSinkIfSaved(uiCtx);
    SaveAppSettings(uiCtx.currentTheme, uiCtx.minimizeToTray);

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();

    if (g_logoTexture != 0) {
        glDeleteTextures(1, &g_logoTexture);
        g_logoTexture = 0;
    }

    SDL_GL_DeleteContext(glContext);
    if (window) {
        SDL_DestroyWindow(window);
    }
    IMG_Quit();
    SDL_Quit();

    return 0;
}
