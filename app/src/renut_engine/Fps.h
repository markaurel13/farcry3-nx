#pragma once
#include <rex/cvar.h>
#include <rex/ui/imgui_dialog.h>
#include <rex/ui/keybinds.h>
#include "imgui.h"
#include "renut_engine/overlays/app_imgui.h"  // renut-ultimate (port 66)
#include "renut_engine/perf/frame_stats.h"
#include <chrono>
#include <memory>
#include <vector>
#include <string>

inline double cpuMS;
inline double gpuMS;

class FPSCounter {
public:
    std::string name;
    void Tick();
    int AverageCount = 100;
    std::vector<float> frameTimes;
    float averageFps = 0.0f;
    float averageMs = 0.0f;
    std::chrono::steady_clock::time_point lastTick = std::chrono::steady_clock::now();
};

class FPSManager {
public:
    std::vector<std::unique_ptr<FPSCounter>> counters;
    bool showFPS = true;

    FPSCounter* GetCreateCounter(const std::string& name) {
        for (auto& counter : counters) {
            if (counter->name == name) return counter.get();
        }
        auto newCounter = std::make_unique<FPSCounter>();
        newCounter->name = name;
        FPSCounter* ptr = newCounter.get();
        counters.push_back(std::move(newCounter));
        return ptr;
    }
};

class FpsOverlayDialog : public rex::ui::ImGuiDialog {
public:
    explicit FpsOverlayDialog(rex::ui::ImGuiDrawer* drawer) : rex::ui::ImGuiDialog(drawer) {
        rex::ui::RegisterBind("bind_fps_overlay", "F1", "Toggle FPS overlay", [this] {
            if (fpsManager) fpsManager->showFPS = !fpsManager->showFPS;
            });
    }

    ~FpsOverlayDialog() {
        rex::ui::UnregisterBind("bind_fps_overlay");
    }

    FPSManager* fpsManager = nullptr;
    int frameCounter_ = 0;  // avoid global symbol name `flock` colliding with libc flock(2)

    // blur-nx (2026-11-18, #27): only while the counter shows.
    bool WantsFrame() const override { return fpsManager && fpsManager->showFPS; }

    void OnDraw(ImGuiIO& io) override {

        //Limit draw to every 10 frames
        if(frameCounter_ > 120){ frameCounter_ = 0;}
        else{ frameCounter_++; }

        if (!fpsManager || !fpsManager->showFPS) return;
        if (!AppImGuiReady()) return;  // renut-ultimate (port 66)

        const ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoDecoration;

        ImGui::SetNextWindowPos(ImVec2(10.0f, 10.0f), ImGuiCond_Always);
        ImGui::SetNextWindowBgAlpha(0.55f);
        ImGui::Begin("##FPSOverlay", nullptr, flags);

        const auto stats = renut::frame_stats::Get();
        const float fps = static_cast<float>(stats.fps);
        ImVec4 color;
        if (fps < 20.0f) color = ImVec4(1.0f, 0.25f, 0.25f, 1.0f);
        else if (fps < 30.0f) color = ImVec4(1.0f, 0.85f, 0.2f, 1.0f);
        else color = ImVec4(0.25f, 1.0f, 0.35f, 1.0f);

        if (stats.frame_ms > 0.0) {
            ImGui::TextColored(color, "%.1f FPS (%.1f ms)", fps, stats.frame_ms);
        } else {
            ImGui::TextColored(color, "%.1f FPS", fps);
        }
        if (stats.gpu_known) {
            ImGui::Text("GPU: %.1f ms", stats.gpu_ms);
        }
        if (stats.render_thread_known) {
            ImGui::Text("RT:  %.1f ms", stats.render_thread_ms);
        }

        ImGui::End();
    }
};