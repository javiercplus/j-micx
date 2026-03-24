#include "imgui.h"
#include "imgui_impl_sdl2.h"
#include "imgui_impl_opengl3.h"
#include <stdio.h>
#include <SDL.h>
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

int main(int, char**)
{
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER | SDL_INIT_GAMECONTROLLER) != 0)
    {
        printf("Error: %s\n", SDL_GetError());
        return -1;
    }

#if defined(IMGUI_IMPL_OPENGL_ES2)
    const char* glsl_version = "#version 100";
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#elif defined(__APPLE__)
    const char* glsl_version = "#version 150";
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
#else
    const char* glsl_version = "#version 130";
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#endif

    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    SDL_WindowFlags window_flags = (SDL_WindowFlags)(SDL_WINDOW_OPENGL | SDL_WINDOW_ALLOW_HIGHDPI);
    // Updated window size: 600x600 for better QR display
    SDL_Window* window = SDL_CreateWindow("J-micx Manager", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 600, 600, window_flags);
    if (window == nullptr)
    {
        printf("Error: SDL_CreateWindow(): %s\n", SDL_GetError());
        return -1;
    }

    SDL_GLContext gl_context = SDL_GL_CreateContext(window);
    SDL_GL_MakeCurrent(window, gl_context);
    SDL_GL_SetSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;

    ImGui::StyleColorsDark();

    ImGui_ImplSDL2_InitForOpenGL(window, gl_context);
    ImGui_ImplOpenGL3_Init(glsl_version);

    ImVec4 clear_color = ImVec4(0.45f, 0.55f, 0.60f, 1.00f);

    DeviceManager deviceManager;
    ServerManager serverManager;
    bool scrollToBottom = true;

    bool done = false;
    while (!done)
    {
        SDL_Event event;
        while (SDL_PollEvent(&event))
        {
            ImGui_ImplSDL2_ProcessEvent(&event);
            if (event.type == SDL_QUIT)
                done = true;
            if (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_CLOSE && event.window.windowID == SDL_GetWindowID(window))
                done = true;
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();

        {
            // Full window UI
            ImGui::SetNextWindowPos(ImVec2(0, 0));
            ImGui::SetNextWindowSize(io.DisplaySize);
            ImGuiWindowFlags flags = ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoBringToFrontOnFocus;

            ImGui::Begin("Device Manager", nullptr, flags);

            if (ImGui::BeginTabBar("MainTabs")) {
                if (ImGui::BeginTabItem("Audio Driver")) {
                    ImGui::Spacing();
                    ImGui::TextWrapped("Virtual Audio Configuration");
                    ImGui::Separator();
                    ImGui::Spacing();

                    ImGui::Text("Sink Name:");
                    ImGui::PushItemWidth(-1);
                    ImGui::InputText("##SinkName", deviceManager.getSinkName(), 128);
                    ImGui::PopItemWidth();

                    ImGui::Spacing();

                    ImGui::Text("Source Name:");
                    ImGui::PushItemWidth(-1);
                    ImGui::InputText("##SourceName", deviceManager.getSourceName(), 128);
                    ImGui::PopItemWidth();

                    ImGui::Spacing();
                    ImGui::Separator();
                    ImGui::Spacing();

                    float buttonHeight = 50.0f;
                    if (ImGui::Button(deviceManager.isActive() ? "DRIVER OFF" : "DRIVER ON", ImVec2(-1, buttonHeight)))
                    {
                       deviceManager.toggleDevice();
                    }

                    ImGui::Spacing();

                    ImVec4 statusColor = deviceManager.isActive() ? ImVec4(0, 1, 0, 1) : ImVec4(1, 0, 0, 1);
                    ImGui::TextColored(statusColor, "Status: %s", deviceManager.isActive() ? "ACTIVE" : "INACTIVE");

                     if (deviceManager.isActive()) {
                        ImGui::Spacing();
                        ImGui::Separator();
                        ImGui::Text("IDs:");
                        ImGui::Text("Sink: %d", deviceManager.getNullSinkId());
                        ImGui::Text("Source: %d", deviceManager.getRemapSourceId());
                    }
                    ImGui::EndTabItem();
                }

                if (ImGui::BeginTabItem("Host Server")) {
                    ImGui::Spacing();
                    ImGui::Text("Phone Server Management");
                    ImGui::Separator();
                    ImGui::Spacing();

                    // Two column layout
                    float width = ImGui::GetContentRegionAvail().x;
                    float leftWidth = width * 0.45f;

                    ImGui::Columns(2, "HostServerColumns", false);
                    ImGui::SetColumnWidth(0, leftWidth);

                    // Left column - Controls and status
                    ImGui::Text("Server Control:");
                    ImGui::Spacing();

                    float buttonHeight = 50.0f;
                    float buttonWidth = ImGui::GetColumnWidth() - 20;
                    if (ImGui::Button(serverManager.isRunning() ? "STOP SERVER" : "START SERVER", ImVec2(buttonWidth, buttonHeight))) {
                        if (serverManager.isRunning()) serverManager.stop();
                        else serverManager.start();
                    }

                    ImGui::Spacing();
                    ImVec4 srvColor = serverManager.isRunning() ? ImVec4(0, 1, 0, 1) : ImVec4(1, 1, 0, 1);
                    ImGui::TextColored(srvColor, "Status: %s", serverManager.isRunning() ? "RUNNING" : "STOPPED");

                    if (serverManager.isRunning()) {
                        ImGui::Spacing();
                        ImGui::Separator();
                        
                        // PC Audio Sharing Toggle
                        float toggleHeight = 45.0f;
                        bool sharingAudio = serverManager.isSharingAudio();
                        if (ImGui::Button(sharingAudio ? "STOP PC AUDIO" : "SHARE PC AUDIO", ImVec2(buttonWidth, toggleHeight))) {
                            serverManager.toggleShareAudio();
                        }
                        
                        ImGui::Spacing();
                        ImVec4 audioColor = sharingAudio ? ImVec4(0, 1, 0, 1) : ImVec4(1, 0.5f, 0, 1);
                        ImGui::TextColored(audioColor, "PC Audio: %s", sharingAudio ? "SHARING" : "OFF");
                        ImGui::TextWrapped("Stream PC audio to your phone");
                        
                        ImGui::Spacing();
                        ImGui::Separator();
                        ImGui::Text("Connection Info:");
                        ImGui::Spacing();
                        ImGui::TextColored(ImVec4(0, 1, 1, 1), "URL: %s", serverManager.getServerURL().c_str());
                        ImGui::TextWrapped("Open this URL on your phone browser or scan the QR code");
                        ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "(Accept self-signed certificate warning)");
                    }

                    ImGui::NextColumn();

                    // Right column - QR Code
                    if (serverManager.isRunning()) {
                        ImGui::Text("Scan to Connect:");
                        ImGui::Spacing();

                        // Generate QR code
                        std::string url = serverManager.getServerURL();
                        QRCode qr;
                        if (qr.generate(url)) {
                            // Center QR in column
                            int qrSize = qr.getSize();
                            float moduleSize = 10.0f;
                            float qrPixelSize = qrSize * moduleSize;
                            float availWidth = ImGui::GetContentRegionAvail().x;
                            float offsetX = (availWidth - qrPixelSize) / 2.0f;
                            if (offsetX < 0) offsetX = 0;

                            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + offsetX);

                            // Draw QR code with white background and black modules (standard QR)
                            ImDrawList* drawList = ImGui::GetWindowDrawList();
                            ImVec2 cursorPos = ImGui::GetCursorScreenPos();

                            // Draw WHITE background first
                            drawList->AddRectFilled(
                                ImVec2(cursorPos.x - 8, cursorPos.y - 8),
                                ImVec2(cursorPos.x + qrPixelSize + 8, cursorPos.y + qrPixelSize + 8),
                                IM_COL32(255, 255, 255, 255)
                            );

                            // Draw BLACK QR modules
                            for (int y = 0; y < qrSize; y++) {
                                for (int x = 0; x < qrSize; x++) {
                                    if (qr.getModule(x, y)) {
                                        ImVec2 p1(cursorPos.x + x * moduleSize, cursorPos.y + y * moduleSize);
                                        ImVec2 p2(p1.x + moduleSize, p1.y + moduleSize);
                                        drawList->AddRectFilled(p1, p2, IM_COL32(0, 0, 0, 255));
                                    }
                                }
                            }

                            // Draw border
                            drawList->AddRect(
                                ImVec2(cursorPos.x - 8, cursorPos.y - 8),
                                ImVec2(cursorPos.x + qrPixelSize + 8, cursorPos.y + qrPixelSize + 8),
                                IM_COL32(0, 0, 0, 255),
                                0,
                                0,
                                2.0f
                            );

                            // Move cursor down
                            ImGui::Dummy(ImVec2(qrPixelSize, qrPixelSize));
                        }
                    } else {
                        ImGui::Text("Start server to show QR code");
                        ImGui::Dummy(ImVec2(200, 200));
                    }

                    ImGui::Columns(1);

                    ImGui::Spacing();
                    ImGui::Separator();
                    ImGui::Text("Terminal Log:");

                    // Terminal View
                    float footerHeight = ImGui::GetStyle().ItemSpacing.y + ImGui::GetFrameHeightWithSpacing();
                    ImGui::BeginChild("ScrollingRegion", ImVec2(0, -footerHeight), true, ImGuiWindowFlags_HorizontalScrollbar);

                    const auto& history = serverManager.getHistory();
                    for (const auto& line : history) {
                        ImGui::TextUnformatted(line.c_str());
                    }

                    if (scrollToBottom || ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
                        ImGui::SetScrollHereY(1.0f);
                    scrollToBottom = false;

                    ImGui::EndChild();
                    ImGui::EndTabItem();
                }
                ImGui::EndTabBar();
            }

            ImGui::End();
        }

        ImGui::Render();
        glViewport(0, 0, (int)io.DisplaySize.x, (int)io.DisplaySize.y);
        glClearColor(clear_color.x * clear_color.w, clear_color.y * clear_color.w, clear_color.z * clear_color.w, clear_color.w);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        SDL_GL_SwapWindow(window);
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();

    SDL_GL_DeleteContext(gl_context);
    SDL_DestroyWindow(window);
    SDL_Quit();

    return 0;
}
