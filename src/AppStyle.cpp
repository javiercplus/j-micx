#include "AppStyle.h"
#include <SDL.h>
#include <SDL_image.h>
#include <cstdio>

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

    // Material Design spacing
    style.WindowPadding    = ImVec2(16, 16);
    style.FramePadding     = ImVec2(14, 10);
    style.CellPadding      = ImVec2(8, 6);
    style.ItemSpacing      = ImVec2(12, 10);
    style.ItemInnerSpacing = ImVec2(8, 8);
    style.IndentSpacing    = 20;
    style.ScrollbarSize    = 12;
    style.GrabMinSize      = 14;

    // Sharp corners (no rounding)
    style.WindowRounding    = 0;
    style.ChildRounding     = 0;
    style.FrameRounding     = 0;
    style.PopupRounding     = 0;
    style.ScrollbarRounding = 0;
    style.GrabRounding      = 0;
    style.TabRounding       = 0;

    // No borders
    style.WindowBorderSize = 0;
    style.ChildBorderSize  = 0;
    style.PopupBorderSize  = 0;
    style.FrameBorderSize  = 0;
    style.TabBorderSize    = 0;

    // Alignment
    style.WindowTitleAlign = ImVec2(0.5f, 0.5f);
    style.ButtonTextAlign  = ImVec2(0.5f, 0.5f);
}
