#include "ui/Demo.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <stdexcept>

#include "gl/Gl.hpp"

#if defined(_WIN32)
#define MINICAD_POPEN _popen
#define MINICAD_PCLOSE _pclose
#else
#define MINICAD_POPEN popen
#define MINICAD_PCLOSE pclose
#endif

namespace minicad {

namespace {

float easeInOut(float t) { return t * t * (3.0f - 2.0f * t); }

Vec2 lerp2(Vec2 a, Vec2 b, float t) { return a + (b - a) * t; }

}  // namespace

DemoScript::DemoScript(DemoHost host) : host_(std::move(host)) { input_.mouse = host_.viewportCenter(); }

DemoScript& DemoScript::add(Step step) {
    steps_.push_back(std::move(step));
    return *this;
}

DemoScript& DemoScript::caption(std::string text) {
    return add({1, [text = std::move(text)](DemoScript& s) { s.input_.caption = text; }, nullptr});
}

DemoScript& DemoScript::wait(int frames) { return add({frames, nullptr, nullptr}); }

DemoScript& DemoScript::moveTo(Target target, int frames) {
    auto from = std::make_shared<Vec2>();
    auto to = std::make_shared<Vec2>();
    return add({frames,
                [=](DemoScript& s) {
                    *from = s.input_.mouse;
                    *to = target(s.host_);
                },
                [=](DemoScript& s, float t) { s.input_.mouse = lerp2(*from, *to, easeInOut(t)); }});
}

DemoScript& DemoScript::moveToWorld(Vec3 world, int frames) {
    return moveTo([world](const DemoHost& host) { return host.worldToWindow(world); }, frames);
}

DemoScript& DemoScript::moveToTool(ToolKind kind, int frames) {
    return moveTo([kind](const DemoHost& host) { return host.toolButton(kind); }, frames);
}

DemoScript& DemoScript::click(int button) {
    const auto index = static_cast<std::size_t>(button);
    add({4, [index](DemoScript& s) { s.input_.buttons[index] = true; }, nullptr});
    return add({8, [index](DemoScript& s) { s.input_.buttons[index] = false; }, nullptr});
}

DemoScript& DemoScript::drag(Target target, int frames, int button) {
    const auto index = static_cast<std::size_t>(button);
    add({6, [index](DemoScript& s) { s.input_.buttons[index] = true; }, nullptr});
    moveTo(std::move(target), frames);
    return add({8, [index](DemoScript& s) { s.input_.buttons[index] = false; }, nullptr});
}

DemoScript& DemoScript::scroll(float amount, int frames) {
    const float perFrame = amount / static_cast<float>(std::max(frames, 1));
    return add({frames, nullptr, [perFrame](DemoScript& s, float) { s.input_.wheel = perFrame; }});
}

void DemoScript::pressKeys(ImGuiKeyChord chord, bool down) {
    const bool mac = ImGui::GetIO().ConfigMacOSXBehaviors;
    if ((chord & ImGuiMod_Ctrl) != 0) {
        input_.keyEvents.emplace_back(mac ? ImGuiMod_Super : ImGuiMod_Ctrl, down);
    }
    if ((chord & ImGuiMod_Shift) != 0) {
        input_.keyEvents.emplace_back(ImGuiMod_Shift, down);
    }
    input_.keyEvents.emplace_back(static_cast<ImGuiKey>(chord & ~ImGuiMod_Mask_), down);
}

DemoScript& DemoScript::key(ImGuiKeyChord chord) {
    add({3, [chord](DemoScript& s) { s.pressKeys(chord, true); }, nullptr});
    return add({3, [chord](DemoScript& s) { s.pressKeys(chord, false); }, nullptr});
}

DemoScript& DemoScript::run(std::function<void(const DemoHost&)> action) {
    return add({1, [action = std::move(action)](DemoScript& s) { action(s.host_); }, nullptr});
}

DemoScript& DemoScript::animate(int frames, std::function<void(const DemoHost&, float)> update) {
    return add({frames, nullptr, [update = std::move(update)](DemoScript& s, float t) { update(s.host_, easeInOut(t)); }});
}

DemoScript& DemoScript::cameraTo(std::function<CameraPose(const DemoHost&)> goal, int frames) {
    auto from = std::make_shared<CameraPose>();
    auto to = std::make_shared<CameraPose>();
    return add({frames,
                [=](DemoScript& s) {
                    *from = s.host_.cameraPose();
                    *to = goal(s.host_);
                },
                [=](DemoScript& s, float t) {
                    const float k = easeInOut(t);
                    s.host_.setCamera({lerp(from->target, to->target, k), std::lerp(from->distance, to->distance, k),
                                       std::lerp(from->yawDegrees, to->yawDegrees, k),
                                       std::lerp(from->pitchDegrees, to->pitchDegrees, k)});
                }});
}

bool DemoScript::advance() {
    input_.keyEvents.clear();
    input_.wheel = 0.0f;

    while (current_ < steps_.size()) {
        Step& step = steps_[current_];
        if (frameInStep_ == 0 && step.start) {
            step.start(*this);
        }
        if (step.update) {
            const float t = static_cast<float>(frameInStep_ + 1) / static_cast<float>(std::max(step.frames, 1));
            step.update(*this, std::min(t, 1.0f));
        }
        ++frameInStep_;
        if (frameInStep_ >= step.frames) {
            ++current_;
            frameInStep_ = 0;
        }
        return true;
    }
    return false;
}

std::unique_ptr<DemoScript> DemoScript::makeTour(DemoHost host) {
    auto demo = std::make_unique<DemoScript>(std::move(host));
    auto& s = *demo;
    const auto center = [](const DemoHost& h) { return h.viewportCenter(); };

    s.run([](const DemoHost& h) { h.resetScene(); })
        .moveTo(center, 1)
        .caption("MiniCad: a parametric 3D drawing app in C++20")
        .wait(70);

    s.caption("Box: click a corner, click the opposite corner, pull up the height")
        .moveToTool(ToolKind::Box, 35)
        .click()
        .moveToWorld({-3.0f, -2.0f, 0.0f}, 40)
        .click()
        .moveToWorld({0.0f, 0.5f, 0.0f}, 45)
        .click()
        .moveToWorld({0.0f, 0.5f, 1.5f}, 45)
        .click()
        .wait(30);

    s.caption("Cylinder: center, radius, height")
        .moveToTool(ToolKind::Cylinder, 40)
        .click()
        .moveToWorld({2.5f, 2.0f, 0.0f}, 40)
        .click()
        .moveToWorld({3.5f, 2.0f, 0.0f}, 30)
        .click()
        .moveToWorld({3.5f, 2.0f, 2.5f}, 40)
        .click()
        .wait(30);

    s.caption("Sphere: center and radius, resting on the work plane")
        .moveToTool(ToolKind::Sphere, 40)
        .click()
        .moveToWorld({2.5f, -1.5f, 0.0f}, 40)
        .click()
        .moveToWorld({3.5f, -1.5f, 0.0f}, 30)
        .click()
        .wait(30);

    s.caption("Polyline: click points, click the first point again to close it")
        .moveToTool(ToolKind::Polyline, 40)
        .click();
    for (const Vec3 p : {Vec3{-4.5f, -3.5f, 0}, Vec3{5.0f, -3.5f, 0}, Vec3{5.0f, 4.0f, 0}, Vec3{-4.5f, 4.0f, 0},
                         Vec3{-4.5f, -3.5f, 0}}) {
        s.moveToWorld(p, 32).click();
    }
    s.wait(30);

    s.caption("Select, then drag an arrow to move along that axis (snaps to the grid)")
        .moveToTool(ToolKind::Select, 40)
        .click()
        .moveToWorld({-1.5f, -0.75f, 1.5f}, 45)
        .click()
        .wait(25)
        .moveTo([](const DemoHost& h) { return h.worldToWindow(h.gizmoHandle(1)); }, 35)
        .wait(10)
        .drag([](const DemoHost& h) { return h.worldToWindow(h.gizmoHandle(1) + Vec3{0.0f, 1.5f, 0.0f}); }, 50)
        .wait(20)
        .moveTo([](const DemoHost& h) { return h.worldToWindow(h.gizmoHandle(2)); }, 30)
        .drag([](const DemoHost& h) { return h.worldToWindow(h.gizmoHandle(2) + Vec3{0.0f, 0.0f, 1.0f}); }, 40)
        .wait(30);

    s.caption("Every edit is undoable: Ctrl+Z / Ctrl+Shift+Z")
        .key(ImGuiMod_Ctrl | ImGuiKey_Z)
        .wait(35)
        .key(ImGuiMod_Ctrl | ImGuiKey_Z)
        .wait(35)
        .key(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_Z)
        .wait(35)
        .key(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_Z)
        .wait(35);

    s.caption("Orbit with right-drag, zoom with the scroll wheel")
        .moveTo(center, 30)
        .drag([](const DemoHost& h) { return h.viewportCenter() + Vec2{240.0f, 45.0f}; }, 80, 1)
        .wait(10)
        .scroll(5.0f, 40)
        .wait(20)
        .scroll(-4.0f, 30)
        .wait(30);

    s.caption("Standard views: 7 top, 1 front, 0 isometric, P toggles orthographic")
        .key(ImGuiKey_7)
        .wait(55)
        .key(ImGuiKey_1)
        .wait(55)
        .key(ImGuiKey_0)
        .wait(45);

    s.caption("Save as .minicad; open and export AutoCAD DXF, OBJ or STL").wait(80);
    return demo;
}

std::unique_ptr<DemoScript> DemoScript::makeSolarBuild(DemoHost host) {
    struct Body {
        const char* name;
        float x;
        float radius;
        Vec3 color;
        const char* texture;
        float targetX;
        const char* distance;
    };
    constexpr std::array<Body, 9> kBodies{{
        {"Sun", -12.0f, 2.5f, {1.00f, 0.62f, 0.18f}, "2k_sun.jpg", -12.0f, ""},
        {"Mercury", -8.5f, 0.5f, {0.55f, 0.53f, 0.50f}, "2k_mercury.jpg", -8.5f, ""},
        {"Venus", -7.0f, 0.5f, {0.88f, 0.76f, 0.52f}, "2k_venus_atmosphere.jpg", -7.0f, ""},
        {"Earth", -5.5f, 0.5f, {0.24f, 0.45f, 0.80f}, "2k_earth_daymap.jpg", -5.5f, ""},
        {"Mars", -4.0f, 0.5f, {0.80f, 0.38f, 0.20f}, "2k_mars.jpg", -4.0f, ""},
        {"Jupiter", -1.5f, 1.5f, {0.80f, 0.66f, 0.52f}, "2k_jupiter.jpg", 1.0f, "5.2 AU"},
        {"Saturn", 2.0f, 1.5f, {0.85f, 0.76f, 0.52f}, "2k_saturn.jpg", 5.5f, "9.5 AU"},
        {"Uranus", 5.0f, 1.0f, {0.62f, 0.86f, 0.90f}, "2k_uranus.jpg", 11.0f, "19 AU"},
        {"Neptune", 7.5f, 1.0f, {0.28f, 0.44f, 0.88f}, "2k_neptune.jpg", 16.5f, "30 AU"},
    }};
    const CameraPose rowShot{{-3.0f, 0.0f, 1.0f}, 31.0f, -90.0f, 20.0f};
    const CameraPose spreadShot{{2.5f, 0.0f, 1.0f}, 47.0f, -90.0f, 24.0f};

    auto demo = std::make_unique<DemoScript>(std::move(host));
    auto& s = *demo;
    const auto center = [](const DemoHost& h) { return h.viewportCenter(); };
    const auto pose = [](CameraPose p) { return [p](const DemoHost&) { return p; }; };

    s.run([rowShot](const DemoHost& h) {
         h.resetScene();
         h.setCamera(rowShot);
     })
        .moveTo(center, 1)
        .caption("Building a solar system in MiniCad: start with nine spheres")
        .wait(50)
        .moveToTool(ToolKind::Sphere, 30)
        .click();

    for (const Body& body : kBodies) {
        const Vec3 middle{body.x, 0.0f, 0.0f};
        s.caption(std::string("Sphere tool: ") + body.name + ", click the center, then drag out the radius")
            .moveToWorld(middle, 22)
            .click()
            .wait(6)
            .moveToWorld(middle + Vec3{body.radius, 0.0f, 0.0f}, 26)
            .click()
            .run([name = std::string(body.name), color = body.color](const DemoHost& h) {
                h.styleSelection(name, color);
            })
            .wait(14);
    }

    s.caption("Texture each sphere: select it, then pick an image from the Texture list")
        .moveToTool(ToolKind::Select, 30)
        .click()
        .wait(30);

    for (const Body& body : kBodies) {
        const Vec3 middle{body.x, 0.0f, body.radius};
        const std::string file = body.texture;
        s.caption(std::string(body.name) + ": Texture > " + file)
            .cameraTo(pose({middle, body.radius * 6.5f, -90.0f, 16.0f}), 40)
            .moveToWorld(middle, 20)
            .click()
            .wait(8)
            .moveTo([](const DemoHost& h) { return h.textureCombo(); }, 24)
            .click()
            .wait(12)
            .moveTo([file](const DemoHost& h) { return h.textureItem(file); }, 22)
            .wait(6)
            .click()
            .wait(10)
            .moveToWorld(middle + Vec3{0.0f, 0.0f, body.radius * 1.9f}, 22)
            .click()
            .wait(34);
    }

    s.caption("Nine textured spheres")
        .cameraTo(pose(rowShot), 50)
        .wait(30)
        .caption("Square-root scale: the inner planets fit, the giants need room")
        .cameraTo(pose(spreadShot), 50)
        .wait(10);

    const auto grabX = [](const DemoHost& h) { return lerp(h.selectionCenter(), h.gizmoHandle(0), 0.45f); };
    for (auto body = kBodies.rbegin(); body != kBodies.rend(); ++body) {
        const float offset = body->targetX - body->x;
        if (offset == 0.0f) {
            continue;
        }
        s.caption(std::string(body->name) + ": select it, then drag the X arrow out to " + body->distance)
            .moveToWorld({body->x, 0.0f, body->radius}, 28)
            .click()
            .wait(14)
            .moveTo([grabX](const DemoHost& h) { return h.worldToWindow(grabX(h)); }, 22)
            .wait(10)
            .drag([grabX, offset](const DemoHost& h) { return h.worldToWindow(grabX(h) + Vec3{offset, 0.0f, 0.0f}); },
                  55)
            .wait(16);
    }

    s.caption("Nine spheres at square-root distances. Next: real orbits")
        .moveToWorld({2.5f, 7.0f, 0.0f}, 30)
        .click()
        .moveTo(center, 25)
        .wait(45);
    return demo;
}

FrameRecorder::FrameRecorder(const std::string& outputPath, int width, int height, int fps)
    : width_(width), height_(height) {
    const std::string command = "ffmpeg -y -loglevel error -f rawvideo -pix_fmt rgb24 -s " + std::to_string(width) +
                                "x" + std::to_string(height) + " -r " + std::to_string(fps) +
                                " -i - -c:v libx264 -preset slow -crf 14 -pix_fmt yuv420p \"" + outputPath + "\"";
#if defined(_WIN32)
    pipe_ = MINICAD_POPEN(command.c_str(), "wb");
#else
    pipe_ = MINICAD_POPEN(command.c_str(), "w");
#endif
    if (pipe_ == nullptr) {
        throw std::runtime_error("could not start ffmpeg; is it on PATH?");
    }
    frame_.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 3);
}

FrameRecorder::~FrameRecorder() {
    if (pipe_ != nullptr) {
        MINICAD_PCLOSE(pipe_);
    }
}

void FrameRecorder::captureFramebuffer(int framebufferWidth, int framebufferHeight) {
    const auto fbW = static_cast<std::size_t>(framebufferWidth);
    const auto fbH = static_cast<std::size_t>(framebufferHeight);
    source_.resize(fbW * fbH * 3);
    gl::PixelStorei(gl::kPackAlignment, 1);
    gl::ReadPixels(0, 0, framebufferWidth, framebufferHeight, gl::kRgb, gl::kUnsignedByte, source_.data());

    const auto w = static_cast<std::size_t>(width_);
    const auto h = static_cast<std::size_t>(height_);
    const std::size_t factor = std::max<std::size_t>(1, fbW / w);

    for (std::size_t y = 0; y < h; ++y) {
        for (std::size_t x = 0; x < w; ++x) {
            unsigned sum[3] = {0, 0, 0};
            unsigned count = 0;
            for (std::size_t dy = 0; dy < factor; ++dy) {
                for (std::size_t dx = 0; dx < factor; ++dx) {
                    const std::size_t sx = std::min(x * factor + dx, fbW - 1);
                    const std::size_t syTop = std::min(y * factor + dy, fbH - 1);
                    const std::size_t sy = fbH - 1 - syTop;
                    const unsigned char* px = &source_[(sy * fbW + sx) * 3];
                    sum[0] += px[0];
                    sum[1] += px[1];
                    sum[2] += px[2];
                    ++count;
                }
            }
            unsigned char* out = &frame_[(y * w + x) * 3];
            for (std::size_t c = 0; c < 3; ++c) {
                out[c] = static_cast<unsigned char>(sum[c] / count);
            }
        }
    }
    std::fwrite(frame_.data(), 1, frame_.size(), pipe_);
}

}  // namespace minicad
