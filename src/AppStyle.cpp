#include "AppStyle.h"
#include <SDL.h>
#include <SDL_image.h>
#include <cstdio>
#include <cstdlib>
#include <sys/stat.h>
#include <sys/types.h>
#include <string>

// Global dynamic colors used throughout the app
ImVec4 COL_BASE;
ImVec4 COL_SURFACE0;
ImVec4 COL_SURFACE1;
ImVec4 COL_SURFACE2;
ImVec4 COL_TEXT;
ImVec4 COL_SUBTEXT;
ImVec4 COL_BLUE;
ImVec4 COL_LAVENDER;
ImVec4 COL_SAPPHIRE;
ImVec4 COL_TEAL;
ImVec4 COL_GREEN;
ImVec4 COL_GREEN_HOVER;
ImVec4 COL_YELLOW;
ImVec4 COL_PEACH;
ImVec4 COL_RED;
ImVec4 COL_RED_HOVER;
ImVec4 COL_PURPLE;
ImVec4 COL_PURPLE_HOVER;
ImVec4 COL_PINK;

static AppTheme s_currentTheme = AppTheme::Light;

GLuint LoadTextureFromFile(const char* filename) {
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

    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, rgbaSurface->w, rgbaSurface->h, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, rgbaSurface->pixels);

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

void SetupMaterialDarkStyle() {
    COL_BASE         = ImVec4(0.1294f, 0.1373f, 0.1608f, 1.0f);  // #212129
    COL_SURFACE0     = ImVec4(0.1804f, 0.1922f, 0.2196f, 1.0f);  // #2e3138
    COL_SURFACE1     = ImVec4(0.2392f, 0.2549f, 0.2902f, 1.0f);  // #3d414a
    COL_SURFACE2     = ImVec4(0.3020f, 0.3216f, 0.3647f, 1.0f);  // #4d525d
    COL_TEXT         = ImVec4(0.9020f, 0.9098f, 0.9333f, 1.0f);  // #e6e8ee
    COL_SUBTEXT      = ImVec4(0.6275f, 0.6510f, 0.6902f, 1.0f);  // #a0a6b0
    COL_BLUE         = ImVec4(0.3294f, 0.5882f, 0.9294f, 1.0f);  // #5496ed
    COL_LAVENDER     = ImVec4(0.6784f, 0.7098f, 0.8392f, 1.0f);  // #adb5d6
    COL_SAPPHIRE     = ImVec4(0.2745f, 0.6784f, 0.8784f, 1.0f);  // #46ade0
    COL_TEAL         = ImVec4(0.3176f, 0.7686f, 0.7294f, 1.0f);  // #51c4ba
    COL_GREEN        = ImVec4(0.3098f, 0.7294f, 0.4392f, 1.0f);  // #4fba70
    COL_GREEN_HOVER  = ImVec4(0.25f,   0.62f,   0.35f,   1.0f);
    COL_YELLOW       = ImVec4(0.9020f, 0.7686f, 0.3451f, 1.0f);  // #e6c458
    COL_PEACH        = ImVec4(0.9020f, 0.6196f, 0.4196f, 1.0f);  // #e69f6b
    COL_RED          = ImVec4(0.8784f, 0.3882f, 0.4392f, 1.0f);  // #e06370
    COL_RED_HOVER    = ImVec4(0.75f,   0.28f,   0.35f,   1.0f);
    COL_PURPLE       = ImVec4(0.6196f, 0.4392f, 0.9020f, 1.0f);  // #9e70e6
    COL_PURPLE_HOVER = ImVec4(0.52f,   0.34f,   0.80f,   1.0f);
    COL_PINK         = ImVec4(0.8784f, 0.4392f, 0.7294f, 1.0f);  // #e070ba

    ImGuiStyle& style = ImGui::GetStyle();
    style = ImGuiStyle();

    // Base colors
    style.Colors[ImGuiCol_WindowBg]              = COL_BASE;
    style.Colors[ImGuiCol_PopupBg]               = COL_SURFACE0;
    style.Colors[ImGuiCol_Border]                = ImVec4(0, 0, 0, 0);
    style.Colors[ImGuiCol_FrameBg]               = COL_SURFACE1;
    style.Colors[ImGuiCol_FrameBgHovered]        = COL_PURPLE;
    style.Colors[ImGuiCol_FrameBgActive]         = COL_PURPLE;
    style.Colors[ImGuiCol_TitleBg]               = COL_SURFACE0;
    style.Colors[ImGuiCol_TitleBgActive]         = COL_PURPLE;
    style.Colors[ImGuiCol_TitleBgCollapsed]      = COL_SURFACE0;
    style.Colors[ImGuiCol_MenuBarBg]             = COL_SURFACE0;
    style.Colors[ImGuiCol_ScrollbarBg]           = COL_BASE;
    style.Colors[ImGuiCol_ScrollbarGrab]         = COL_SURFACE1;
    style.Colors[ImGuiCol_ScrollbarGrabHovered]  = COL_PURPLE;
    style.Colors[ImGuiCol_ScrollbarGrabActive]   = COL_PURPLE;
    style.Colors[ImGuiCol_CheckMark]             = COL_GREEN;
    style.Colors[ImGuiCol_SliderGrab]            = COL_PURPLE;
    style.Colors[ImGuiCol_SliderGrabActive]      = COL_PINK;
    style.Colors[ImGuiCol_Button]                = COL_SURFACE1;
    style.Colors[ImGuiCol_ButtonHovered]         = COL_PURPLE;
    style.Colors[ImGuiCol_ButtonActive]          = COL_PINK;
    style.Colors[ImGuiCol_Header]                = COL_SURFACE1;
    style.Colors[ImGuiCol_HeaderHovered]         = COL_PURPLE;
    style.Colors[ImGuiCol_HeaderActive]          = COL_PINK;
    style.Colors[ImGuiCol_Separator]             = COL_SURFACE1;
    style.Colors[ImGuiCol_SeparatorHovered]      = COL_PURPLE;
    style.Colors[ImGuiCol_SeparatorActive]       = COL_PINK;
    style.Colors[ImGuiCol_ResizeGrip]            = COL_SURFACE1;
    style.Colors[ImGuiCol_ResizeGripHovered]     = COL_PURPLE;
    style.Colors[ImGuiCol_ResizeGripActive]      = COL_PINK;
    style.Colors[ImGuiCol_Tab]                   = COL_SURFACE1;
    style.Colors[ImGuiCol_TabHovered]            = COL_PURPLE;
    style.Colors[ImGuiCol_TabActive]             = COL_PURPLE;
    style.Colors[ImGuiCol_TabUnfocused]          = COL_SURFACE0;
    style.Colors[ImGuiCol_TabUnfocusedActive]    = COL_SURFACE1;
    style.Colors[ImGuiCol_PlotLines]             = COL_BLUE;
    style.Colors[ImGuiCol_PlotLinesHovered]      = COL_PINK;
    style.Colors[ImGuiCol_PlotHistogram]         = COL_PURPLE;
    style.Colors[ImGuiCol_PlotHistogramHovered]  = COL_PINK;
    style.Colors[ImGuiCol_Text]                  = COL_TEXT;
    style.Colors[ImGuiCol_TextDisabled]          = COL_SUBTEXT;
    style.Colors[ImGuiCol_TextSelectedBg]        = COL_PURPLE;
    style.Colors[ImGuiCol_NavHighlight]          = COL_PURPLE;
    style.Colors[ImGuiCol_NavWindowingHighlight] = COL_PURPLE;
    style.Colors[ImGuiCol_NavWindowingDimBg]     = ImVec4(0, 0, 0, 0.5f);
    style.Colors[ImGuiCol_ModalWindowDimBg]      = ImVec4(0, 0, 0, 0.6f);

    // Spacing
    style.WindowPadding    = ImVec2(16, 16);
    style.FramePadding     = ImVec2(14, 10);
    style.CellPadding      = ImVec2(8, 6);
    style.ItemSpacing      = ImVec2(12, 10);
    style.ItemInnerSpacing = ImVec2(8, 8);
    style.IndentSpacing    = 20;
    style.ScrollbarSize    = 12;
    style.GrabMinSize      = 14;

    // Corner roundings
    style.WindowRounding    = 0;
    style.ChildRounding     = 0;
    style.FrameRounding     = 0;
    style.PopupRounding     = 0;
    style.ScrollbarRounding = 0;
    style.GrabRounding      = 0;
    style.TabRounding       = 0;

    style.WindowBorderSize = 0;
    style.ChildBorderSize  = 0;
}

void SetupMaterialLightStyle() {
    COL_BASE         = ImVec4(0.941f, 0.949f, 0.961f, 1.0f);  // #f0f2f5 soft gray
    COL_SURFACE0     = ImVec4(1.0f,   1.0f,   1.0f,   1.0f);  // #ffffff pure white
    COL_SURFACE1     = ImVec4(0.898f, 0.906f, 0.922f, 1.0f);  // #e5e7eb
    COL_SURFACE2     = ImVec4(0.820f, 0.835f, 0.859f, 1.0f);  // #d1d5db
    COL_TEXT         = ImVec4(0.118f, 0.137f, 0.169f, 1.0f);  // #1e232b dark charcoal
    COL_SUBTEXT      = ImVec4(0.392f, 0.427f, 0.478f, 1.0f);  // #646d7a readable gray
    COL_BLUE         = ImVec4(0.149f, 0.447f, 0.851f, 1.0f);  // #2672d9
    COL_LAVENDER     = ImVec4(0.420f, 0.235f, 0.722f, 1.0f);  // #6b3cb8 deep violet title
    COL_SAPPHIRE     = ImVec4(0.098f, 0.490f, 0.722f, 1.0f);  // #197db8
    COL_TEAL         = ImVec4(0.059f, 0.549f, 0.510f, 1.0f);  // #0f8c82
    COL_GREEN        = ImVec4(0.137f, 0.588f, 0.294f, 1.0f);  // #23964b
    COL_GREEN_HOVER  = ImVec4(0.106f, 0.490f, 0.235f, 1.0f);  // #1b7d3c
    COL_YELLOW       = ImVec4(0.706f, 0.471f, 0.039f, 1.0f);  // #b4780a high contrast amber
    COL_PEACH        = ImVec4(0.784f, 0.392f, 0.157f, 1.0f);  // #c86428
    COL_RED          = ImVec4(0.804f, 0.196f, 0.235f, 1.0f);  // #cd323c
    COL_RED_HOVER    = ImVec4(0.686f, 0.149f, 0.184f, 1.0f);  // #af262f
    COL_PURPLE       = ImVec4(0.518f, 0.298f, 0.839f, 1.0f);  // #844cd6
    COL_PURPLE_HOVER = ImVec4(0.431f, 0.224f, 0.733f, 1.0f);  // #6e39bb
    COL_PINK         = ImVec4(0.765f, 0.220f, 0.588f, 1.0f);  // #c33896

    ImGuiStyle& style = ImGui::GetStyle();
    style = ImGuiStyle();

    // Base colors for Light theme
    style.Colors[ImGuiCol_WindowBg]              = COL_BASE;
    style.Colors[ImGuiCol_PopupBg]               = COL_SURFACE0;
    style.Colors[ImGuiCol_Border]                = COL_SURFACE2;
    style.Colors[ImGuiCol_BorderShadow]          = ImVec4(0, 0, 0, 0);
    style.Colors[ImGuiCol_FrameBg]               = COL_SURFACE0;
    style.Colors[ImGuiCol_FrameBgHovered]        = ImVec4(0.92f, 0.88f, 0.98f, 1.0f);
    style.Colors[ImGuiCol_FrameBgActive]         = ImVec4(0.86f, 0.80f, 0.95f, 1.0f);
    style.Colors[ImGuiCol_TitleBg]               = COL_SURFACE1;
    style.Colors[ImGuiCol_TitleBgActive]         = COL_PURPLE;
    style.Colors[ImGuiCol_TitleBgCollapsed]      = COL_SURFACE1;
    style.Colors[ImGuiCol_MenuBarBg]             = COL_SURFACE0;
    style.Colors[ImGuiCol_ScrollbarBg]           = COL_BASE;
    style.Colors[ImGuiCol_ScrollbarGrab]         = COL_SURFACE2;
    style.Colors[ImGuiCol_ScrollbarGrabHovered]  = COL_PURPLE;
    style.Colors[ImGuiCol_ScrollbarGrabActive]   = COL_PURPLE_HOVER;
    style.Colors[ImGuiCol_CheckMark]             = COL_PURPLE;
    style.Colors[ImGuiCol_SliderGrab]            = COL_PURPLE;
    style.Colors[ImGuiCol_SliderGrabActive]      = COL_PINK;
    style.Colors[ImGuiCol_Button]                = COL_SURFACE1;
    style.Colors[ImGuiCol_ButtonHovered]         = COL_PURPLE;
    style.Colors[ImGuiCol_ButtonActive]          = COL_PURPLE_HOVER;
    style.Colors[ImGuiCol_Header]                = COL_SURFACE1;
    style.Colors[ImGuiCol_HeaderHovered]         = ImVec4(0.90f, 0.86f, 0.96f, 1.0f);
    style.Colors[ImGuiCol_HeaderActive]          = COL_PURPLE;
    style.Colors[ImGuiCol_Separator]             = COL_SURFACE2;
    style.Colors[ImGuiCol_SeparatorHovered]      = COL_PURPLE;
    style.Colors[ImGuiCol_SeparatorActive]       = COL_PINK;
    style.Colors[ImGuiCol_ResizeGrip]            = COL_SURFACE2;
    style.Colors[ImGuiCol_ResizeGripHovered]     = COL_PURPLE;
    style.Colors[ImGuiCol_ResizeGripActive]      = COL_PINK;
    style.Colors[ImGuiCol_Tab]                   = COL_SURFACE1;
    style.Colors[ImGuiCol_TabHovered]            = ImVec4(0.90f, 0.86f, 0.96f, 1.0f);
    style.Colors[ImGuiCol_TabActive]             = COL_SURFACE0;
    style.Colors[ImGuiCol_TabUnfocused]          = COL_SURFACE1;
    style.Colors[ImGuiCol_TabUnfocusedActive]    = COL_SURFACE0;
    style.Colors[ImGuiCol_PlotLines]             = COL_BLUE;
    style.Colors[ImGuiCol_PlotLinesHovered]      = COL_PINK;
    style.Colors[ImGuiCol_PlotHistogram]         = COL_PURPLE;
    style.Colors[ImGuiCol_PlotHistogramHovered]  = COL_PINK;
    style.Colors[ImGuiCol_Text]                  = COL_TEXT;
    style.Colors[ImGuiCol_TextDisabled]          = COL_SUBTEXT;
    style.Colors[ImGuiCol_TextSelectedBg]        = ImVec4(0.85f, 0.80f, 0.95f, 1.0f);
    style.Colors[ImGuiCol_NavHighlight]          = COL_PURPLE;
    style.Colors[ImGuiCol_NavWindowingHighlight] = COL_PURPLE;
    style.Colors[ImGuiCol_NavWindowingDimBg]     = ImVec4(0, 0, 0, 0.2f);
    style.Colors[ImGuiCol_ModalWindowDimBg]      = ImVec4(0, 0, 0, 0.3f);

    // Spacing
    style.WindowPadding    = ImVec2(16, 16);
    style.FramePadding     = ImVec2(14, 10);
    style.CellPadding      = ImVec2(8, 6);
    style.ItemSpacing      = ImVec2(12, 10);
    style.ItemInnerSpacing = ImVec2(8, 8);
    style.IndentSpacing    = 20;
    style.ScrollbarSize    = 12;
    style.GrabMinSize      = 14;

    // Corner roundings
    style.WindowRounding    = 0;
    style.ChildRounding     = 0;
    style.FrameRounding     = 0;
    style.PopupRounding     = 0;
    style.ScrollbarRounding = 0;
    style.GrabRounding      = 0;
    style.TabRounding       = 0;

    style.WindowBorderSize = 0;
    style.ChildBorderSize  = 0;
    style.FrameBorderSize  = 1.0f;
    style.PopupBorderSize  = 1.0f;
    style.TabBorderSize    = 0;
}

void SetAppTheme(AppTheme theme) {
    s_currentTheme = theme;
    if (theme == AppTheme::Dark) {
        SetupMaterialDarkStyle();
    } else {
        SetupMaterialLightStyle();
    }
}

AppTheme GetAppTheme() {
    return s_currentTheme;
}

static std::string GetSettingsDirectory() {
    const char* xdg = getenv("XDG_CONFIG_HOME");
    if (xdg && *xdg) {
        return std::string(xdg) + "/j-micx";
    }
    const char* home = getenv("HOME");
    if (home && *home) {
        return std::string(home) + "/.config/j-micx";
    }
    return ".";
}

static void EnsureDirectory(const std::string& path) {
    size_t pos = 0;
    while ((pos = path.find('/', pos + 1)) != std::string::npos) {
        std::string sub = path.substr(0, pos);
        if (!sub.empty()) {
            mkdir(sub.c_str(), 0755);
        }
    }
    mkdir(path.c_str(), 0755);
}

void LoadAppSettings(AppTheme& outTheme, bool& outMinimizeToTray) {
    outTheme = AppTheme::Light; // Default is Light by specification
    outMinimizeToTray = true;

    std::string path = GetSettingsDirectory() + "/settings.ini";
    FILE* f = fopen(path.c_str(), "r");
    if (!f) return;

    char line[256];
    while (fgets(line, sizeof(line), f)) {
        std::string s(line);
        while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ')) {
            s.pop_back();
        }
        if (s.empty() || s[0] == '#' || s[0] == ';') continue;

        size_t eq = s.find('=');
        if (eq != std::string::npos) {
            std::string key = s.substr(0, eq);
            std::string val = s.substr(eq + 1);
            if (key == "theme") {
                if (val == "dark") outTheme = AppTheme::Dark;
                else outTheme = AppTheme::Light;
            } else if (key == "minimize_to_tray") {
                if (val == "false" || val == "0") outMinimizeToTray = false;
                else outMinimizeToTray = true;
            }
        }
    }
    fclose(f);
}

void SaveAppSettings(AppTheme theme, bool minimizeToTray) {
    std::string dir = GetSettingsDirectory();
    EnsureDirectory(dir);

    std::string path = dir + "/settings.ini";
    FILE* f = fopen(path.c_str(), "w");
    if (!f) return;

    fprintf(f, "# J-micx Configuration\n");
    fprintf(f, "theme=%s\n", (theme == AppTheme::Dark) ? "dark" : "light");
    fprintf(f, "minimize_to_tray=%s\n", minimizeToTray ? "true" : "false");
    fclose(f);
}
