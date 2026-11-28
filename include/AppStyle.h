#ifndef APP_STYLE_H
#define APP_STYLE_H

#include "imgui.h"
#if defined(IMGUI_IMPL_OPENGL_ES2)
#include <SDL_opengles2.h>
#else
#include <SDL_opengl.h>
#endif
#include <string>

enum class AppTheme {
    Light = 0,
    Dark = 1
};

// Dynamic theme colors (change automatically with SetAppTheme)
extern ImVec4 COL_BASE;
extern ImVec4 COL_SURFACE0;
extern ImVec4 COL_SURFACE1;
extern ImVec4 COL_SURFACE2;
extern ImVec4 COL_TEXT;
extern ImVec4 COL_SUBTEXT;
extern ImVec4 COL_BLUE;
extern ImVec4 COL_LAVENDER;
extern ImVec4 COL_SAPPHIRE;
extern ImVec4 COL_TEAL;
extern ImVec4 COL_GREEN;
extern ImVec4 COL_GREEN_HOVER;
extern ImVec4 COL_YELLOW;
extern ImVec4 COL_PEACH;
extern ImVec4 COL_RED;
extern ImVec4 COL_RED_HOVER;
extern ImVec4 COL_PURPLE;
extern ImVec4 COL_PURPLE_HOVER;
extern ImVec4 COL_PINK;

void SetupMaterialDarkStyle();
void SetupMaterialLightStyle();
void SetAppTheme(AppTheme theme);
AppTheme GetAppTheme();

void LoadAppSettings(AppTheme& outTheme, bool& outMinimizeToTray);
void SaveAppSettings(AppTheme theme, bool minimizeToTray);

GLuint LoadTextureFromFile(const char* filename);

#endif // APP_STYLE_H
