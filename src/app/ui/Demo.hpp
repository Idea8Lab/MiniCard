#pragma once

#include <imgui.h>

#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "minicad/math/Vec.hpp"
#include "minicad/tools/Tool.hpp"

namespace minicad {

struct DemoHost {
    std::function<Vec2(Vec3)> worldToWindow;
    std::function<Vec2(ToolKind)> toolButton;
    std::function<Vec2()> viewportCenter;
    std::function<Vec3(int axis)> gizmoHandle;
    std::function<void()> resetScene;
    std::function<void(Vec3 target, float distance, float yawDegrees, float pitchDegrees)> setCamera;
    std::function<void(const std::string& name, Vec3 color)> styleSelection;
};

struct DemoInput {
    Vec2 mouse;
    bool buttons[3] = {false, false, false};
    float wheel = 0.0f;
    std::vector<std::pair<ImGuiKey, bool>> keyEvents;
    std::string caption;
};

class DemoScript {
public:
    using Target = std::function<Vec2(const DemoHost&)>;

    explicit DemoScript(DemoHost host);

    static std::unique_ptr<DemoScript> makeTour(DemoHost host);
    static std::unique_ptr<DemoScript> makeSolarBuild(DemoHost host);

    DemoScript& caption(std::string text);
    DemoScript& wait(int frames);
    DemoScript& moveTo(Target target, int frames);
    DemoScript& moveToWorld(Vec3 world, int frames);
    DemoScript& moveToTool(ToolKind kind, int frames);
    DemoScript& click(int button = 0);
    DemoScript& drag(Target target, int frames, int button = 0);
    DemoScript& scroll(float amount, int frames);
    DemoScript& key(ImGuiKeyChord chord);
    DemoScript& run(std::function<void(const DemoHost&)> action);

    bool advance();
    const DemoInput& input() const { return input_; }
    bool finished() const { return current_ >= steps_.size(); }

private:
    struct Step {
        int frames = 1;
        std::function<void(DemoScript&)> start;
        std::function<void(DemoScript&, float)> update;
    };

    DemoScript& add(Step step);
    void pressKeys(ImGuiKeyChord chord, bool down);

    DemoHost host_;
    DemoInput input_;
    std::vector<Step> steps_;
    std::size_t current_ = 0;
    int frameInStep_ = 0;
};

class FrameRecorder {
public:
    FrameRecorder(const std::string& outputPath, int width, int height, int fps);
    ~FrameRecorder();

    FrameRecorder(const FrameRecorder&) = delete;
    FrameRecorder& operator=(const FrameRecorder&) = delete;

    void captureFramebuffer(int framebufferWidth, int framebufferHeight);

private:
    std::FILE* pipe_ = nullptr;
    int width_;
    int height_;
    std::vector<unsigned char> source_;
    std::vector<unsigned char> frame_;
};

}  // namespace minicad
