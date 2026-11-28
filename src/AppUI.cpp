#include "AppUI.h"
#include "AppStyle.h"
#include "QRCode.h"
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace {

std::string getDefaultSink() {
    std::string result;
    FILE* pipe = popen("pactl get-default-sink 2>/dev/null", "r");
    if (pipe) {
        char buffer[256];
        while (fgets(buffer, sizeof(buffer), pipe) != NULL) {
            result += buffer;
        }
        pclose(pipe);
    }
    if (result.empty()) {
        pipe = popen("pactl info 2>/dev/null | grep 'Default Sink:' | sed 's/.*: //'", "r");
        if (pipe) {
            char buffer[256];
            while (fgets(buffer, sizeof(buffer), pipe) != NULL) {
                result += buffer;
            }
            pclose(pipe);
        }
    }
    while (!result.empty() && (result.back() == '\n' || result.back() == '\r' || result.back() == ' ')) {
        result.pop_back();
    }
    return result;
}

void drawTabDivider() {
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
}

void renderHeader(AppUIContext& ctx) {
    ImGui::PushStyleColor(ImGuiCol_Text, COL_LAVENDER);
    ImGui::AlignTextToFramePadding();
    ImGui::Text("J-micx Manager");
    ImGui::PopStyleColor();

    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8, 4));

    // Calculate width of right-hand controls
    float themeLabelW = ImGui::CalcTextSize("Theme:").x;
    float lightBtnW = ImGui::CalcTextSize("Light").x + 16.0f;
    float darkBtnW = ImGui::CalcTextSize("Dark").x + 16.0f;
    float themeGroupW = themeLabelW + ImGui::GetStyle().ItemSpacing.x + lightBtnW + ImGui::GetStyle().ItemSpacing.x + darkBtnW;

    float checkboxW = 0.0f;
    float toTrayBtnW = 0.0f;
    if (ctx.trayManager.isAvailable()) {
        checkboxW = ImGui::CalcTextSize("Minimize to tray").x +
                    ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x;
        toTrayBtnW = ImGui::CalcTextSize("To Tray").x + 16.0f;
    }

    float totalRightW = themeGroupW;
    if (ctx.trayManager.isAvailable()) {
        totalRightW += ImGui::GetStyle().ItemSpacing.x + checkboxW + ImGui::GetStyle().ItemSpacing.x + toTrayBtnW;
    }

    float rightX = ImGui::GetWindowContentRegionMax().x - totalRightW;
    if (rightX > ImGui::GetCursorPosX()) {
        ImGui::SameLine(rightX);
    } else {
        ImGui::SameLine();
    }

    // Theme Switch [ Light | Dark ]
    ImGui::AlignTextToFramePadding();
    ImGui::PushStyleColor(ImGuiCol_Text, COL_SUBTEXT);
    ImGui::Text("Theme:");
    ImGui::PopStyleColor();
    ImGui::SameLine();

    bool isDark = (ctx.currentTheme == AppTheme::Dark);

    // Light button
    if (!isDark) {
        ImGui::PushStyleColor(ImGuiCol_Button, COL_PURPLE);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, COL_PURPLE_HOVER);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
    } else {
        ImGui::PushStyleColor(ImGuiCol_Button, COL_SURFACE1);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, COL_SURFACE2);
        ImGui::PushStyleColor(ImGuiCol_Text, COL_TEXT);
    }
    if (ImGui::Button("Light", ImVec2(lightBtnW, 0))) {
        if (isDark) {
            ctx.currentTheme = AppTheme::Light;
            if (ctx.onThemeChange) ctx.onThemeChange(AppTheme::Light);
        }
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Switch to Light theme (Default)");
    }
    ImGui::PopStyleColor(3);

    ImGui::SameLine();

    // Dark button
    if (isDark) {
        ImGui::PushStyleColor(ImGuiCol_Button, COL_PURPLE);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, COL_PURPLE_HOVER);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
    } else {
        ImGui::PushStyleColor(ImGuiCol_Button, COL_SURFACE1);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, COL_SURFACE2);
        ImGui::PushStyleColor(ImGuiCol_Text, COL_TEXT);
    }
    if (ImGui::Button("Dark", ImVec2(darkBtnW, 0))) {
        if (!isDark) {
            ctx.currentTheme = AppTheme::Dark;
            if (ctx.onThemeChange) ctx.onThemeChange(AppTheme::Dark);
        }
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Switch to Dark theme");
    }
    ImGui::PopStyleColor(3);

    if (ctx.trayManager.isAvailable()) {
        ImGui::SameLine();
        if (ImGui::Checkbox("Minimize to tray", &ctx.minimizeToTray)) {
            SaveAppSettings(ctx.currentTheme, ctx.minimizeToTray);
        }
        ImGui::SameLine();
        if (ImGui::Button("To Tray", ImVec2(toTrayBtnW, 0)) && ctx.onHideToTray) {
            ctx.onHideToTray();
        }
    } else {
        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Text, COL_SUBTEXT);
        ImGui::Text(" |  High Quality Audio Streaming");
        ImGui::PopStyleColor();
    }
    ImGui::PopStyleVar();

    ImGui::Separator();
    ImGui::Spacing();
}

void renderAudioDriverTab(AppUIContext& ctx) {
    ImGui::Spacing();

    ImGui::Text("Sink Name:");
    ImGui::PushItemWidth(-1);
    ImGui::InputText("##SinkName", ctx.deviceManager.getSinkName(), 128);
    ImGui::PopItemWidth();
    ImGui::Spacing();

    ImGui::Text("Source Name:");
    ImGui::PushItemWidth(-1);
    ImGui::InputText("##SourceName", ctx.deviceManager.getSourceName(), 128);
    ImGui::PopItemWidth();
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    if (ctx.deviceManager.isActive()) {
        ImGui::PushStyleColor(ImGuiCol_Button, COL_RED);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, COL_RED_HOVER);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 1));
        if (ctx.fontBold) ImGui::PushFont(ctx.fontBold);
        if (ImGui::Button("DRIVER OFF", ImVec2(-1, 50))) {
            ctx.deviceManager.toggleDevice();
        }
        if (ctx.fontBold) ImGui::PopFont();
        ImGui::PopStyleColor(3);
    } else {
        ImGui::PushStyleColor(ImGuiCol_Button, COL_GREEN);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, COL_GREEN_HOVER);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 1));
        if (ctx.fontBold) ImGui::PushFont(ctx.fontBold);
        if (ImGui::Button("DRIVER ON", ImVec2(-1, 50))) {
            ctx.deviceManager.toggleDevice();
        }
        if (ctx.fontBold) ImGui::PopFont();
        ImGui::PopStyleColor(3);
    }
    ImGui::Spacing();

    ImGui::Separator();
    ImGui::Spacing();
    if (ctx.deviceManager.isActive()) {
        ImGui::TextColored(COL_GREEN, "Status: ACTIVE");
        ImGui::SameLine();
        ImGui::TextColored(COL_SUBTEXT, "|");
        ImGui::SameLine();
        ImGui::TextColored(COL_BLUE, "Sink: %d", ctx.deviceManager.getNullSinkId());
        ImGui::SameLine();
        ImGui::TextColored(COL_SUBTEXT, "|");
        ImGui::SameLine();
        ImGui::TextColored(COL_BLUE, "Source: %d", ctx.deviceManager.getRemapSourceId());
    } else {
        ImGui::TextColored(COL_RED, "Status: INACTIVE");
    }
}

void renderHostServerTab(AppUIContext& ctx) {
    ImGui::Spacing();

    bool prevShareSound = ctx.shareSound;
    ImGui::Checkbox("Share PC Audio", &ctx.shareSound);

    if (ctx.shareSound && !prevShareSound) {
        std::string currentDefault = getDefaultSink();
        if (!currentDefault.empty() && currentDefault != ctx.deviceManager.getSinkName()) {
            ctx.savedDefaultSink = currentDefault;
            ctx.defaultSinkSaved = true;
            printf("[INFO] Saved default sink: %s\n", currentDefault.c_str());
        } else {
            ctx.defaultSinkSaved = false;
            ctx.savedDefaultSink.clear();
        }
        std::string sinkName = ctx.deviceManager.getSinkName();
        std::string cmd = "pactl set-default-sink " + sinkName;
        system(cmd.c_str());
        printf("[INFO] Set %s as default sink for PC audio sharing\n", sinkName.c_str());
    }

    if (!ctx.shareSound && prevShareSound) {
        restoreDefaultSinkIfSaved(ctx);
    }

    if (ctx.shareSound) {
        ImGui::TextColored(COL_PINK, "Desktop audio will stream to phone");
        ImGui::TextColored(COL_GREEN, "(%s set as default output)", ctx.deviceManager.getSinkName());
    }
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    if (ctx.serverManager.isRunning()) {
        ImGui::PushStyleColor(ImGuiCol_Button, COL_RED);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, COL_RED_HOVER);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 1));
        if (ctx.fontBold) ImGui::PushFont(ctx.fontBold);
        if (ImGui::Button("STOP SERVER", ImVec2(-1, 50))) {
            ctx.serverManager.stop();
        }
        if (ctx.fontBold) ImGui::PopFont();
        ImGui::PopStyleColor(3);
    } else {
        ImGui::PushStyleColor(ImGuiCol_Button, COL_GREEN);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, COL_GREEN_HOVER);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 1));
        if (ctx.fontBold) ImGui::PushFont(ctx.fontBold);
        if (ImGui::Button("START SERVER", ImVec2(-1, 50))) {
            ctx.serverManager.setSinkName(ctx.deviceManager.getSinkName());
            if (ctx.shareSound) {
                ctx.serverManager.startWithPCAudio();
            } else {
                ctx.serverManager.start();
            }
        }
        if (ctx.fontBold) ImGui::PopFont();
        ImGui::PopStyleColor(3);
    }
    ImGui::Spacing();

    ImGui::Separator();
    ImGui::Spacing();
    if (ctx.serverManager.isRunning()) {
        ImGui::TextColored(COL_GREEN, "Status: RUNNING");
        ImGui::Spacing();
        ImGui::TextColored(COL_SAPPHIRE, "URL: %s", ctx.serverManager.getServerURL().c_str());
        ImGui::TextWrapped("Open this URL on your phone browser");
        ImGui::TextColored(COL_SUBTEXT, "(Accept self-signed certificate)");

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();
        ImGui::TextColored(COL_LAVENDER, "Scan to Connect:");
        ImGui::Spacing();

        std::string url = ctx.serverManager.getServerURL();
        QRCode qr;
        if (qr.generate(url)) {
            int qrSize = qr.getSize();
            float moduleSize = 10.0f;
            float qrPixelSize = qrSize * moduleSize;
            float availWidth = ImGui::GetContentRegionAvail().x;
            float offsetX = (availWidth - qrPixelSize) / 2.0f;
            if (offsetX < 0) offsetX = 0;
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + offsetX);

            ImDrawList* drawList = ImGui::GetWindowDrawList();
            ImVec2 cursorPos = ImGui::GetCursorScreenPos();

            drawList->AddRectFilled(
                ImVec2(cursorPos.x - 8, cursorPos.y - 8),
                ImVec2(cursorPos.x + qrPixelSize + 8, cursorPos.y + qrPixelSize + 8),
                IM_COL32(255, 255, 255, 255), 0.0f);

            for (int y = 0; y < qrSize; y++) {
                for (int x = 0; x < qrSize; x++) {
                    if (qr.getModule(x, y)) {
                        ImVec2 p1(cursorPos.x + x * moduleSize, cursorPos.y + y * moduleSize);
                        ImVec2 p2(p1.x + moduleSize, p1.y + moduleSize);
                        drawList->AddRectFilled(p1, p2, IM_COL32(0, 0, 0, 255));
                    }
                }
            }

            drawList->AddRect(
                ImVec2(cursorPos.x - 8, cursorPos.y - 8),
                ImVec2(cursorPos.x + qrPixelSize + 8, cursorPos.y + qrPixelSize + 8),
                IM_COL32(203, 166, 247, 255), 0.0f, 0, 3.0f);

            ImGui::Dummy(ImVec2(qrPixelSize, qrPixelSize));
        }
    } else {
        ImGui::TextColored(COL_YELLOW, "Status: STOPPED");
    }
}

void renderUsbAdbTab(AppUIContext& ctx) {
    ImGui::Spacing();

    if (!ctx.adbManager.isAdbAvailable()) {
        ImGui::TextColored(COL_RED, "adb not found in PATH.");
        ImGui::TextColored(COL_SUBTEXT, "Install it with: sudo apt install android-tools-adb");
    } else if (!ctx.adbManager.isAudiosacreAvailable()) {
        ImGui::TextColored(COL_RED, "audiosacre command not found in PATH.");
        ImGui::TextColored(COL_SUBTEXT, "Build it from the audiosacre/ directory with: zig build");
    }

    static std::vector<AdbDevice> adbDevices;
    static bool adbDevicesLoaded = false;
    if (!adbDevicesLoaded) {
        adbDevices = ctx.adbManager.listDevices();
        adbDevicesLoaded = true;
    }

    ImGui::TextColored(COL_LAVENDER, "Device:");
    const std::string currentSerial = ctx.adbManager.getSerial();
    int currentIdx = 0;
    std::vector<std::string> devLabels;
    devLabels.push_back("Auto (first device)");
    for (const auto& d : adbDevices) {
        std::string lbl = d.serial;
        if (d.state != "device") lbl += " (" + d.state + ")";
        devLabels.push_back(lbl);
        if (d.serial == currentSerial) currentIdx = static_cast<int>(devLabels.size()) - 1;
    }

    ImGui::PushItemWidth(-1);
    if (ImGui::BeginCombo("##AdbDeviceCombo", devLabels[currentIdx].c_str())) {
        for (int i = 0; i < static_cast<int>(devLabels.size()); i++) {
            bool selected = (i == currentIdx);
            if (ImGui::Selectable(devLabels[i].c_str(), selected)) {
                if (i == 0) ctx.adbManager.setSerial("");
                else ctx.adbManager.setSerial(adbDevices[i - 1].serial);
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

    ImGui::TextColored(COL_LAVENDER, "Volume:");
    static int adbVolume = 100;
    if (ImGui::SliderInt("##AdbVolume", &adbVolume, 0, 250, "%d%%")) {
        ctx.adbManager.setVolume(adbVolume);
    }
    ImGui::SameLine();
    if (ImGui::Button("Set", ImVec2(60, 0))) {
        ctx.adbManager.setVolume(adbVolume);
    }
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    if (ctx.adbManager.isRunning()) {
        ImGui::PushStyleColor(ImGuiCol_Button, COL_RED);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, COL_RED_HOVER);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 1));
        if (ctx.fontBold) ImGui::PushFont(ctx.fontBold);
        if (ImGui::Button("STOP AUDIO", ImVec2(-1, 50))) {
            ctx.adbManager.stop();
        }
        if (ctx.fontBold) ImGui::PopFont();
        ImGui::PopStyleColor(3);
    } else {
        ImGui::PushStyleColor(ImGuiCol_Button, COL_GREEN);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, COL_GREEN_HOVER);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 1));
        if (ctx.fontBold) ImGui::PushFont(ctx.fontBold);
        if (ImGui::Button("START USB AUDIO", ImVec2(-1, 50))) {
            ctx.adbManager.start();
        }
        if (ctx.fontBold) ImGui::PopFont();
        ImGui::PopStyleColor(3);
    }
    ImGui::Spacing();

    ImGui::Separator();
    ImGui::Spacing();
    if (ctx.adbManager.isRunning()) {
        ImGui::TextColored(COL_GREEN, "Status: FORWARDING");
        ImGui::Spacing();
        ImGui::TextColored(COL_SAPPHIRE, "PulseAudio Source: %s", ctx.adbManager.getSourceName().c_str());
        ImGui::TextWrapped("Tap the microphone icon on your Android device to start recording.");
    } else {
        ImGui::TextColored(COL_YELLOW, "Status: STOPPED");
    }
    ImGui::Spacing();
}

void renderTerminalLogTab(AppUIContext& ctx) {
    ImGui::Spacing();
    ImGui::TextColored(COL_LAVENDER, "Output Log:");
    ImGui::Separator();
    ImGui::Spacing();

    float footerHeight = ImGui::GetStyle().ItemSpacing.y + ImGui::GetFrameHeightWithSpacing();
    ImGui::BeginChild("ScrollingRegion", ImVec2(0, -footerHeight), true, ImGuiWindowFlags_HorizontalScrollbar);

    const auto& history = ctx.serverManager.getHistory();
    for (size_t si = 0; si < history.size(); si++) {
        const auto& line = history[si];
        ImGui::PushID(static_cast<int>(si));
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

    const auto& adbHistory = ctx.adbManager.getHistory();
    for (size_t li = 0; li < adbHistory.size(); li++) {
        const auto& line = adbHistory[li];
        ImGui::PushID(static_cast<int>(li));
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

    if (ctx.scrollToBottom || ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) {
        ImGui::SetScrollHereY(1.0f);
    }
    ctx.scrollToBottom = false;

    ImGui::EndChild();
}

void renderAboutTab() {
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
}

} // namespace

void restoreDefaultSinkIfSaved(AppUIContext& ctx) {
    if (ctx.defaultSinkSaved && !ctx.savedDefaultSink.empty()) {
        std::string cmd = "pactl set-default-sink " + ctx.savedDefaultSink;
        system(cmd.c_str());
        printf("[INFO] Restored default sink: %s\n", ctx.savedDefaultSink.c_str());
    }
    ctx.defaultSinkSaved = false;
    ctx.savedDefaultSink.clear();
}

void renderMainUI(AppUIContext& ctx, const ImVec2& displaySize) {
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(displaySize);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                             ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar;

    ImGui::Begin("J-micx Manager", nullptr, flags);

    renderHeader(ctx);

    // Tabs (no horizontal spacing between tab buttons, 1px vertical divider between tabs)
    ImGui::PushStyleVar(ImGuiStyleVar_ItemInnerSpacing, ImVec2(0.0f, 8.0f));
    if (ImGui::BeginTabBar("MainTabs")) {
        if (ImGui::BeginTabItem("Audio Driver")) {
            ImGui::PushStyleVar(ImGuiStyleVar_ItemInnerSpacing, ImVec2(8.0f, 8.0f));
            renderAudioDriverTab(ctx);
            ImGui::PopStyleVar();
            ImGui::EndTabItem();
        }

        bool hostTabOpen = ImGui::BeginTabItem("Host Server");
        drawTabDivider();
        if (hostTabOpen) {
            ImGui::PushStyleVar(ImGuiStyleVar_ItemInnerSpacing, ImVec2(8.0f, 8.0f));
            renderHostServerTab(ctx);
            ImGui::PopStyleVar();
            ImGui::EndTabItem();
        }

        bool adbTabOpen = ImGui::BeginTabItem("USB ADB");
        drawTabDivider();
        if (adbTabOpen) {
            ImGui::PushStyleVar(ImGuiStyleVar_ItemInnerSpacing, ImVec2(8.0f, 8.0f));
            renderUsbAdbTab(ctx);
            ImGui::PopStyleVar();
            ImGui::EndTabItem();
        }

        bool logTabOpen = ImGui::BeginTabItem("Terminal Log");
        drawTabDivider();
        if (logTabOpen) {
            ImGui::PushStyleVar(ImGuiStyleVar_ItemInnerSpacing, ImVec2(8.0f, 8.0f));
            renderTerminalLogTab(ctx);
            ImGui::PopStyleVar();
            ImGui::EndTabItem();
        }

        bool aboutTabOpen = ImGui::BeginTabItem("About");
        drawTabDivider();
        if (aboutTabOpen) {
            ImGui::PushStyleVar(ImGuiStyleVar_ItemInnerSpacing, ImVec2(8.0f, 8.0f));
            renderAboutTab();
            ImGui::PopStyleVar();
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }
    ImGui::PopStyleVar();

    ImGui::End();
}
