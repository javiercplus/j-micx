#ifndef APP_STYLE_H
#define APP_STYLE_H

#include "imgui.h"
#if defined(IMGUI_IMPL_OPENGL_ES2)
#include <SDL_opengles2.h>
#else
#include <SDL_opengl.h>
#endif

// Material Dark Color Palette (Purple Accent)
#define COL_BASE         ImVec4(0.1294f, 0.1373f, 0.1608f, 1.0f)  // #212129
#define COL_SURFACE0     ImVec4(0.1804f, 0.1922f, 0.2196f, 1.0f)  // #2e3138
#define COL_SURFACE1     ImVec4(0.2392f, 0.2549f, 0.2902f, 1.0f)  // #3d414a
#define COL_SURFACE2     ImVec4(0.3020f, 0.3216f, 0.3647f, 1.0f)  // #4d525d
#define COL_TEXT         ImVec4(0.9020f, 0.9098f, 0.9333f, 1.0f)  // #e6e8ee
#define COL_SUBTEXT      ImVec4(0.6275f, 0.6510f, 0.6902f, 1.0f)  // #a0a6b0
#define COL_BLUE         ImVec4(0.3294f, 0.5882f, 0.9294f, 1.0f)  // #5496ed
#define COL_LAVENDER     ImVec4(0.6784f, 0.7098f, 0.8392f, 1.0f)  // #adb5d6
#define COL_SAPPHIRE     ImVec4(0.2745f, 0.6784f, 0.8784f, 1.0f)  // #46ade0
#define COL_TEAL         ImVec4(0.3176f, 0.7686f, 0.7294f, 1.0f)  // #51c4ba
#define COL_GREEN        ImVec4(0.3098f, 0.7294f, 0.4392f, 1.0f)  // #4fba70
#define COL_GREEN_HOVER  ImVec4(0.25f,   0.62f,   0.35f,   1.0f)
#define COL_YELLOW       ImVec4(0.9020f, 0.7686f, 0.3451f, 1.0f)  // #e6c458
#define COL_PEACH        ImVec4(0.9020f, 0.6196f, 0.4196f, 1.0f)  // #e69f6b
#define COL_RED          ImVec4(0.8784f, 0.3882f, 0.4392f, 1.0f)  // #e06370
#define COL_RED_HOVER    ImVec4(0.75f,   0.28f,   0.35f,   1.0f)
#define COL_PURPLE       ImVec4(0.6196f, 0.4392f, 0.9020f, 1.0f)  // #9e70e6
#define COL_PURPLE_HOVER ImVec4(0.52f,   0.34f,   0.80f,   1.0f)
#define COL_PINK         ImVec4(0.8784f, 0.4392f, 0.7294f, 1.0f)  // #e070ba

void SetupMaterialDarkStyle();
GLuint LoadTextureFromFile(const char* filename);

#endif // APP_STYLE_H
