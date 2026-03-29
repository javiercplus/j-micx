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
#include "QRCode.h"
#include <vector>
#include <string>
#include <unistd.h>
#include <linux/limits.h>
#include <libgen.h>

// Global texture for logo
static GLuint g_logoTexture = 0;

// Helper function to load texture from file for ImGui Image
static GLuint LoadTextureFromFile(const char* filename) {
    GLuint image = 0;

    // Load image using SDL_image
    SDL_Surface* surface = IMG_Load(filename);
    if (surface == NULL) {
        printf("Warning: Could not load texture %s: %s\n", filename, IMG_GetError());
        return 0;
    }

    // Create OpenGL texture
    glGenTextures(1, &image);
    glBindTexture(GL_TEXTURE_2D, image);

    // Setup texture parameters
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    // Upload pixels based on surface format
    #if GL_VERSION_ES_CL_1_1 || defined(GL_ES_VERSION_2_0)
        GL_CHECK(glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, surface->w, surface->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, surface->pixels));
    #else
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, surface->w, surface->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, surface->pixels);
    #endif

    SDL_FreeSurface(surface);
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

    // Rounded corners
    style.WindowRounding = 12;
    style.ChildRounding = 12;
    style.FrameRounding = 8;
    style.PopupRounding = 12;
    style.ScrollbarRounding = 8;
    style.GrabRounding = 8;
    style.TabRounding = 8;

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
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER | SDL_INIT_GAMECONTROLLER) != 0) {
        printf("Error: %s\n", SDL_GetError());
        return -1;
    }

    // Try to create OpenGL context with fallback for older hardware
    SDL_GLContext gl_context = NULL;
    const char* glsl_version = NULL;
    int gl_major, gl_minor;
    bool gl_es = false;
    
    // Try OpenGL 3.0 first (most common)
    printf("[INFO] Trying OpenGL 3.0...\n");
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    glsl_version = "#version 130";
    gl_major = 3;
    gl_minor = 0;
    
    SDL_Window* window = SDL_CreateWindow("J-micx Manager",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        600, 580,
        SDL_WINDOW_OPENGL | SDL_WINDOW_ALLOW_HIGHDPI);
    
    if (window) {
        gl_context = SDL_GL_CreateContext(window);
        if (!gl_context) {
            // Fallback to OpenGL 2.1
            printf("[INFO] OpenGL 3.0 failed, trying OpenGL 2.1...\n");
            SDL_GL_DeleteContext(gl_context);
            SDL_DestroyWindow(window);
            window = NULL;
            
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0);
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
            glsl_version = "#version 120";
            gl_major = 2;
            gl_minor = 1;
            
            window = SDL_CreateWindow("J-micx Manager",
                SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                600, 580,
                SDL_WINDOW_OPENGL | SDL_WINDOW_ALLOW_HIGHDPI);
            
            if (window) {
                gl_context = SDL_GL_CreateContext(window);
            }
        }
        
        if (!gl_context) {
            // Fallback to OpenGL ES 2.0 (for very old hardware or embedded)
            printf("[INFO] OpenGL 2.1 failed, trying OpenGL ES 2.0...\n");
            SDL_DestroyWindow(window);
            window = NULL;
            
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0);
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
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
            }
        }
    }
    
    if (!window || !gl_context) {
        printf("Error: Could not create OpenGL context\n");
        printf("Error: %s\n", SDL_GetError());
        SDL_Quit();
        return -1;
    }
    
    printf("[INFO] Using OpenGL %d.%d%s with %s\n", gl_major, gl_minor, gl_es ? " ES" : "", glsl_version);

    // Set remaining OpenGL attributes
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    SDL_GL_SetSwapInterval(1); // Enable vsync

    // Get the directory where the executable/AppImage is located
    char exePath[PATH_MAX];
    ssize_t len = readlink("/proc/self/exe", exePath, sizeof(exePath) - 1);
    std::string baseDir = ".";
    if (len != -1) {
        exePath[len] = '\0';
        char* dir = dirname(exePath);
        baseDir = std::string(dir);
        
        // Check if running from AppImage
        bool isAppImage = (baseDir.find("/usr/bin") != std::string::npos || 
                          baseDir.find("/AppDir") != std::string::npos);
        
        if (isAppImage) {
            // AppImage: /usr/bin -> /usr/share/j-micx
            baseDir = baseDir + "/../share/j-micx";
        } else {
            // Standard: bin -> resources at same level
            baseDir = baseDir + "/..";
        }
    }
    
    std::string logoPath = baseDir + "/resources/brand/logo.png";
    std::string fontPath = baseDir + "/resources/font/roboto.ttf";

    // Load and set window icon
    int imgFlags = IMG_INIT_PNG;
    if (IMG_Init(imgFlags) & imgFlags) {
        SDL_Surface* icon = IMG_Load(logoPath.c_str());
        if (icon) {
            SDL_SetWindowIcon(window, icon);
            SDL_FreeSurface(icon);
            printf("[INFO] Logo loaded from: %s\n", logoPath.c_str());
        } else {
            printf("Warning: Could not load logo.png: %s (tried: %s)\n", IMG_GetError(), logoPath.c_str());
        }
    } else {
        printf("Warning: Could not initialize SDL_image: %s\n", IMG_GetError());
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;

    // Load Roboto font from resources folder (use absolute path)
    io.FontDefault = io.Fonts->AddFontFromFileTTF(fontPath.c_str(), 16.0f);
    if (!io.FontDefault) {
        // Fallback to default if not found
        io.FontDefault = io.Fonts->AddFontDefault();
        printf("Warning: Could not load Roboto font (tried: %s), using default\n", fontPath.c_str());
    }

    // Initialize backends FIRST
    ImGui_ImplSDL2_InitForOpenGL(window, gl_context);
    ImGui_ImplOpenGL3_Init(glsl_version);

    // Load Roboto Bold for buttons after context is initialized
    ImFont* fontBold = io.Fonts->AddFontFromFileTTF(fontPath.c_str(), 16.0f);
    io.Fonts->Build();

    // Load logo texture for About tab (use absolute path)
    g_logoTexture = LoadTextureFromFile(logoPath.c_str());

    // Then setup Material Dark style
    SetupMaterialDarkStyle();

    ImVec4 clear_color = COL_BASE;
    DeviceManager deviceManager;
    ServerManager serverManager;
    bool scrollToBottom = true;
    bool shareSound = false;

    bool done = false;
    while (!done) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL2_ProcessEvent(&event);
            if (event.type == SDL_QUIT) done = true;
            if (event.type == SDL_WINDOWEVENT &&
                event.window.event == SDL_WINDOWEVENT_CLOSE &&
                event.window.windowID == SDL_GetWindowID(window)) {
                done = true;
            }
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
        ImGui::Text("J-micx Manager  |  High Quality Audio Streaming");
        ImGui::PopStyleColor();
        ImGui::Separator();
        ImGui::Spacing();

        // Tabs
        if (ImGui::BeginTabBar("MainTabs")) {

            // ===== AUDIO DRIVER TAB =====
            if (ImGui::BeginTabItem("Audio Driver")) {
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

                // Link Checkbox - enabled by default
                static bool linkDevices = true;
                if (ImGui::Checkbox("Link Sink to Source", &linkDevices)) {
                    deviceManager.setLinkDevices(linkDevices);
                }
                if (linkDevices) {
                    ImGui::SameLine();
                    ImGui::TextColored(COL_GREEN, "(Audio routes to Source)");
                } else {
                    ImGui::SameLine();
                    ImGui::TextColored(COL_YELLOW, "(Independent devices)");
                }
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

                ImGui::EndTabItem();
            }

            // ===== HOST SERVER TAB =====
            if (ImGui::BeginTabItem("Host Server")) {
                ImGui::Spacing();

                // Share Sound Checkbox
                bool prevShareSound = shareSound;
                ImGui::Checkbox("Share PC Audio", &shareSound);
                
                // When Share PC Audio is enabled, set plug-j-sink as default sink
                if (shareSound && !prevShareSound) {
                    // User just enabled Share PC Audio
                    std::string sinkName = deviceManager.getSinkName();
                    std::string cmd = "pactl set-default-sink " + sinkName;
                    system(cmd.c_str());
                    printf("[INFO] Set %s as default sink for PC audio sharing\n", sinkName.c_str());
                }
                
                // When Share PC Audio is disabled, restore original default (optional)
                if (!shareSound && prevShareSound) {
                    // User just disabled Share PC Audio - optionally restore original
                    printf("[INFO] Share PC Audio disabled\n");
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
                            IM_COL32(255, 255, 255, 255), 8);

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
                            IM_COL32(203, 166, 247, 255), 8, 0, 3);

                        ImGui::Dummy(ImVec2(qrPixelSize, qrPixelSize));
                    }
                }

                ImGui::EndTabItem();
            }

            // ===== TERMINAL LOG TAB =====
            if (ImGui::BeginTabItem("Terminal Log")) {
                ImGui::Spacing();
                ImGui::TextColored(COL_LAVENDER, "Server Output Log:");
                ImGui::Separator();
                ImGui::Spacing();

                float footerHeight = ImGui::GetStyle().ItemSpacing.y + ImGui::GetFrameHeightWithSpacing();
                ImGui::BeginChild("ScrollingRegion", ImVec2(0, -footerHeight), true);

                const auto& history = serverManager.getHistory();
                for (const auto& line : history) {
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
                }

                if (scrollToBottom || ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
                    ImGui::SetScrollHereY(1.0f);
                scrollToBottom = false;

                ImGui::EndChild();
                ImGui::EndTabItem();
            }

            // ===== ABOUT TAB =====
            if (ImGui::BeginTabItem("About")) {
                ImGui::Spacing();

                // Display logo (64x64)
                if (g_logoTexture != 0) {
                    ImGui::Image((ImTextureID)(intptr_t)g_logoTexture, ImVec2(64, 64));
                } else {
                    ImGui::Dummy(ImVec2(64, 64));
                }
                ImGui::Spacing();

                ImGui::TextColored(COL_LAVENDER, "J-micx Manager");
                ImGui::SameLine();
                ImGui::TextColored(COL_SUBTEXT, "v1.0.0");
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

                ImGui::EndTabItem();
            }

            ImGui::EndTabBar();
        }

        ImGui::End();

        // Render
        ImGui::Render();
        glViewport(0, 0, (int)io.DisplaySize.x, (int)io.DisplaySize.y);
        glClearColor(clear_color.x, clear_color.y, clear_color.z, clear_color.w);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        SDL_GL_SwapWindow(window);
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();

    // Delete logo texture
    if (g_logoTexture != 0) {
        glDeleteTextures(1, &g_logoTexture);
    }

    SDL_GL_DeleteContext(gl_context);
    SDL_DestroyWindow(window);
    IMG_Quit();
    SDL_Quit();

    return 0;
}
