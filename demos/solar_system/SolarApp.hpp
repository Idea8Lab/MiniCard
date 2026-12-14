#pragma once

#include <array>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Ephemeris.hpp"
#include "SolarRenderer.hpp"
#include "minicad/view/OrbitCamera.hpp"

struct GLFWwindow;

namespace minicad {
class FrameRecorder;
}

namespace minicad::solar {

struct SolarOptions {
    std::filesystem::path textureDirectory;
    std::optional<double> julianDate;
    std::optional<double> daysPerSecond;
    std::optional<int> focus;
    std::optional<std::filesystem::path> screenshotFile;
    std::optional<std::filesystem::path> recordFile;
    bool tour = false;
};

inline constexpr float kTourTransitionSeconds = 2.6f;

struct TourShot {
    int focus = Sun;
    float distance = 260.0f;
    float pitchDegrees = 30.0f;
    float yawDegreesPerSecond = 4.0f;
    float seconds = 6.0f;
    double daysPerSecond = 1.0;
    const char* caption = "";
    int revealSlot = -1;
    float transitionSeconds = kTourTransitionSeconds;
    float sunPhaseDegrees = -1.0f;
    bool swing = false;
};

class SolarApp {
public:
    SolarApp();
    ~SolarApp();

    SolarApp(const SolarApp&) = delete;
    SolarApp& operator=(const SolarApp&) = delete;

    int run(const SolarOptions& options);

private:
    bool initWindow(bool recording);
    void initImGui(bool installCallbacks);
    void shutdown();

    void frame();
    void startTour();
    void stopTour();
    void advanceTour(float dt);
    void handleInput();
    void updateStates();
    void applyRowLayout();
    void updateCamera(float dt);
    void focusOn(int body, std::optional<float> distance, float seconds);
    float defaultDistance(int body) const;
    float minimumDistance() const;

    void drawPanel();
    void drawLabels();
    void drawCaption();
    FrameView frameView() const;

    GLFWwindow* window_ = nullptr;
    bool imguiReady_ = false;
    std::unique_ptr<SolarRenderer> renderer_;
    OrbitCamera camera_;

    double julianDate_ = kJ2000;
    double daysPerSecond_ = 5.0;
    bool paused_ = false;
    bool showOrbits_ = true;
    bool showLabels_ = true;
    bool showUi_ = true;
    float planetScale_ = 1.0f;
    float cloudDrift_ = 0.0f;

    std::array<BodyState, kBodyCount> states_{};
    std::vector<std::vector<Vec3>> orbits_;

    int focus_ = Sun;
    int hovered_ = -1;
    struct Transition {
        bool active = false;
        float elapsed = 0.0f;
        float seconds = 1.0f;
        Vec3 fromTarget;
        float fromDistance = 1.0f;
        float toDistance = 1.0f;
    } transition_;

    std::vector<TourShot> tour_;
    std::size_t tourShot_ = 0;
    float tourElapsed_ = 0.0f;
    bool tourActive_ = false;
    std::string caption_;

    RevealArray reveal_ = RenderOptions::filledReveal(1.0f);
    float rowAngle_ = 0.0f;
    float swing_ = 1.0f;
    float orbitClose_ = 1.0f;

    std::unique_ptr<FrameRecorder> recorder_;
    std::optional<std::filesystem::path> screenshotFile_;
    long frameCount_ = 0;
};

}  // namespace minicad::solar
