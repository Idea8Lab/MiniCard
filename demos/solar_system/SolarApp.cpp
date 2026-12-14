#include "SolarApp.hpp"

#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

#include "gl/Gl.hpp"
#include "render/Screenshot.hpp"
#include "ui/Demo.hpp"

namespace minicad::solar {

namespace {

constexpr float kUnitsPerSqrtAu = 20.0f;
constexpr float kSunDisplayRadius = 5.0f;
constexpr float kEarthDisplayRadius = 0.9f;
constexpr float kOverviewDistance = 260.0f;
constexpr float kOrbitRadiansPerPixel = 0.006f;
constexpr float kZoomPerWheelStep = 0.88f;
constexpr float kFocusSeconds = 1.6f;
constexpr float kFontSize = 15.0f;
constexpr int kOrbitSamples = 360;
constexpr int kScreenshotFrame = 10;
constexpr int kRecordWidth = 1280;
constexpr int kRecordHeight = 800;
constexpr int kRecordFps = 30;
constexpr float kCloudDriftRadiansPerDay = 0.35f;
constexpr float kWipeSeconds = 1.1f;
constexpr float kHopSeconds = 1.0f;
constexpr float kHoldSeconds = 0.35f;
constexpr float kWipeShotSeconds = kHopSeconds + kWipeSeconds + kHoldSeconds;
constexpr double kRevealDaysPerSecond = 0.04;
constexpr float kRevealPhase = 50.0f;
constexpr float kRowSeconds = 3.0f;
constexpr float kSwingSeconds = 4.5f;
constexpr float kOrbitCloseSeconds = 1.3f;
constexpr float kSwingShotSeconds = kSwingSeconds + kOrbitCloseSeconds + 0.4f;

constexpr std::array<const char*, 6> kFontCandidates{
    "/System/Library/Fonts/Supplemental/Arial.ttf",
    "/Library/Fonts/Arial.ttf",
    "C:/Windows/Fonts/segoeui.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
    "/usr/share/fonts/TTF/DejaVuSans.ttf",
    "/usr/share/fonts/dejavu/DejaVuSans.ttf",
};

constexpr std::array<ImU32, kBodyCount> kLabelColors{
    IM_COL32(255, 210, 120, 255), IM_COL32(200, 196, 190, 255), IM_COL32(240, 214, 160, 255),
    IM_COL32(130, 185, 255, 255), IM_COL32(245, 140, 95, 255),  IM_COL32(225, 195, 160, 255),
    IM_COL32(235, 215, 160, 255), IM_COL32(160, 225, 240, 255), IM_COL32(120, 160, 255, 255),
};

Vec3 pointAlong(const std::vector<Vec3>& path, std::size_t start, float steps) {
    const std::size_t samples = path.size() - 1;
    const auto whole = static_cast<std::size_t>(steps);
    const Vec3 a = path[(start + whole) % samples];
    const Vec3 b = path[(start + whole + 1) % samples];
    return lerp(a, b, steps - static_cast<float>(whole));
}

std::size_t nearestSample(const std::vector<Vec3>& path, Vec3 point) {
    std::size_t best = 0;
    for (std::size_t i = 1; i + 1 < path.size(); ++i) {
        if (length(path[i] - point) < length(path[best] - point)) {
            best = i;
        }
    }
    return best;
}

std::size_t sampleAtAngle(const std::vector<Vec3>& path, float angle) {
    std::size_t best = 0;
    float bestError = 10.0f;
    for (std::size_t i = 0; i + 1 < path.size(); ++i) {
        const float error = std::abs(std::remainder(std::atan2(path[i].y, path[i].x) - angle, 2.0f * kPi));
        if (error < bestError) {
            bestError = error;
            best = i;
        }
    }
    return best;
}

Vec3 toDisplay(Vec3 au) {
    const float distanceAu = length(au);
    if (distanceAu < 1e-9f) {
        return {};
    }
    return au * (kUnitsPerSqrtAu * std::sqrt(distanceAu) / distanceAu);
}

float smootherStep(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

double nowJulianDate() {
    const auto since = std::chrono::system_clock::now().time_since_epoch();
    return julianDateFromUnixSeconds(std::chrono::duration<double>(since).count());
}

std::string describeRate(double daysPerSecond) {
    const double days = std::abs(daysPerSecond);
    char text[64];
    if (days < 1.0) {
        std::snprintf(text, sizeof(text), "%.1f hours", days * 24.0);
    } else if (days < 14.0) {
        std::snprintf(text, sizeof(text), "%.1f days", days);
    } else if (days < 60.0) {
        std::snprintf(text, sizeof(text), "%.1f weeks", days / 7.0);
    } else if (days < 730.0) {
        std::snprintf(text, sizeof(text), "%.1f months", days / 30.4375);
    } else {
        std::snprintf(text, sizeof(text), "%.1f years", days / 365.25);
    }
    return std::string(daysPerSecond < 0.0 ? "-" : "") + text + " per second";
}

TourShot wipeShot(int focus, int slot, const char* caption, float distance = 0.0f,
                  float phase = kRevealPhase) {
    return {focus,          distance, 14.0f, 0.0f, kWipeShotSeconds, kRevealDaysPerSecond, caption, slot,
            kHopSeconds, phase};
}

std::vector<TourShot> makeTour() {
    return {
        {Sun, kOverviewDistance, 32.0f, 2.0f, kRowSeconds, 0.25,
         "minicad_solar loads the nine textured spheres, still in a row", -1, 0.0f},
        {Sun, kOverviewDistance, 32.0f, 3.0f, kSwingShotSeconds, 0.25,
         "Each planet travels along its real orbit to where it is today", -1, 0.0f, -1.0f, true},
        {Sun, kOverviewDistance, 32.0f, 3.0f, kWipeSeconds + kHoldSeconds, 0.25, "", kStarsSlot, 0.0f},
        wipeShot(Earth, kEarthNightSlot, "Earth night side: 2k_earth_nightmap.jpg", 0.0f, 150.0f),
        wipeShot(Earth, kEarthCloudsSlot, "Earth clouds: 2k_earth_clouds.jpg"),
        wipeShot(Saturn, kSaturnRingSlot, "Saturn's rings: 2k_saturn_ring_alpha.png", 0.0f, 35.0f),
        {Sun, kOverviewDistance, 32.0f, 4.0f, 6.0f, 0.5,
         "The Sun and eight planets, placed by JPL orbital elements for today's date"},
        {Sun, 72.0f, 24.0f, 7.0f, 6.0f, 1.0, "The inner planets: Mercury, Venus, Earth and Mars"},
        {Earth, 5.2f, 14.0f, 9.0f, 7.5f, 0.12, "Earth: day map, city lights on the night side, drifting clouds"},
        {Mars, 4.2f, 10.0f, 9.0f, 5.5f, 0.12, "Mars, tilted 25 degrees, with a day 37 minutes longer than ours"},
        {Jupiter, 16.0f, 8.0f, 6.0f, 6.0f, 0.06, "Jupiter turns once every 9.9 hours"},
        {Saturn, 21.0f, 20.0f, 6.0f, 7.5f, 0.08,
         "Saturn: the rings shadow the planet, and the planet shadows the rings"},
        {Uranus, 9.0f, 12.0f, 7.0f, 5.5f, 0.08, "Uranus rolls along its orbit, tipped 98 degrees"},
        {Neptune, 9.0f, 10.0f, 7.0f, 5.5f, 0.08, "Neptune, 30 times farther from the Sun than Earth"},
        {Sun, 300.0f, 55.0f, 3.0f, 7.0f, 30.0, "Fast-forward: one month of orbits every second"},
    };
}

void glfwErrorCallback(int code, const char* description) {
    std::fprintf(stderr, "GLFW error %d: %s\n", code, description);
}

}  // namespace

SolarApp::SolarApp() = default;

SolarApp::~SolarApp() { shutdown(); }

int SolarApp::run(const SolarOptions& options) {
    const bool recording = options.recordFile.has_value();
    if (!initWindow(recording)) {
        return 1;
    }
    initImGui(!recording);

    try {
        renderer_ = std::make_unique<SolarRenderer>();
        const std::vector<std::string> missing = renderer_->init(options.textureDirectory);
        if (!missing.empty()) {
            std::fprintf(stderr, "minicad_solar: %zu texture(s) missing from %s, using flat colours:", missing.size(),
                         options.textureDirectory.string().c_str());
            for (const std::string& file : missing) {
                std::fprintf(stderr, " %s", file.c_str());
            }
            std::fprintf(stderr, "\n  re-run cmake to download them, or pass --textures DIR\n");
        }
    } catch (const std::exception& error) {
        std::fprintf(stderr, "minicad_solar: renderer initialisation failed: %s\n", error.what());
        return 1;
    }

    julianDate_ = options.julianDate.value_or(nowJulianDate());
    daysPerSecond_ = options.daysPerSecond.value_or(daysPerSecond_);
    camera_.target = {};
    camera_.distance = kOverviewDistance;
    camera_.pitch = toRadians(32.0f);
    camera_.yaw = toRadians(-70.0f);
    updateStates();
    if (options.focus) {
        focusOn(*options.focus, std::nullopt, 0.0f);
    }

    if (options.tour || recording) {
        startTour();
    }
    screenshotFile_ = options.screenshotFile;
    if (recording) {
        try {
            recorder_ = std::make_unique<FrameRecorder>(options.recordFile->string(), kRecordWidth, kRecordHeight,
                                                        kRecordFps);
        } catch (const std::exception& error) {
            std::fprintf(stderr, "minicad_solar: %s\n", error.what());
            return 1;
        }
    }

    while (glfwWindowShouldClose(window_) == 0) {
        glfwPollEvents();
        int width = 0;
        int height = 0;
        glfwGetFramebufferSize(window_, &width, &height);
        if (width == 0 || height == 0) {
            glfwWaitEventsTimeout(0.1);
            continue;
        }
        frame();
    }
    return 0;
}

bool SolarApp::initWindow(bool recording) {
    glfwSetErrorCallback(glfwErrorCallback);
    if (glfwInit() == 0) {
        std::fprintf(stderr, "minicad_solar: failed to initialise GLFW\n");
        return false;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
    glfwWindowHint(GLFW_SAMPLES, 4);
#if defined(__APPLE__)
    glfwWindowHint(GLFW_COCOA_RETINA_FRAMEBUFFER, GLFW_TRUE);
#endif
    if (recording) {
        glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);
    }

    window_ = recording ? glfwCreateWindow(kRecordWidth, kRecordHeight, "Solar System - MiniCad", nullptr, nullptr)
                        : glfwCreateWindow(1600, 960, "Solar System - MiniCad", nullptr, nullptr);
    if (window_ == nullptr) {
        std::fprintf(stderr, "minicad_solar: could not create an OpenGL 3.3 core window\n");
        glfwTerminate();
        return false;
    }
    glfwMakeContextCurrent(window_);
    glfwSwapInterval(1);

    std::string missing;
    if (!gl::load(glfwGetProcAddress, missing)) {
        std::fprintf(stderr, "minicad_solar: OpenGL function %s is unavailable\n", missing.c_str());
        return false;
    }
    return true;
}

void SolarApp::initImGui(bool installCallbacks) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;

    float contentScale = 1.0f;
    float unusedY = 1.0f;
    glfwGetWindowContentScale(window_, &contentScale, &unusedY);
    contentScale = std::max(contentScale, 1.0f);

    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 8.0f;
    style.FrameRounding = 4.0f;
    style.GrabRounding = 4.0f;
    style.WindowBorderSize = 0.0f;
    style.WindowPadding = ImVec2(14.0f, 12.0f);
    style.ItemSpacing = ImVec2(8.0f, 6.0f);
    style.Colors[ImGuiCol_WindowBg] = ImVec4(0.05f, 0.06f, 0.08f, 0.78f);
    style.Colors[ImGuiCol_Button] = ImVec4(0.16f, 0.18f, 0.22f, 1.0f);
    style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.26f, 0.42f, 0.66f, 0.9f);
    style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.28f, 0.48f, 0.76f, 1.0f);
    style.Colors[ImGuiCol_FrameBg] = ImVec4(0.14f, 0.16f, 0.20f, 1.0f);
    style.Colors[ImGuiCol_SliderGrab] = ImVec4(0.45f, 0.70f, 1.0f, 1.0f);
    style.Colors[ImGuiCol_CheckMark] = ImVec4(0.45f, 0.70f, 1.0f, 1.0f);
#if !defined(__APPLE__)
    style.ScaleAllSizes(contentScale);
#endif

    bool fontLoaded = false;
    for (const char* candidate : kFontCandidates) {
        std::error_code ignored;
        if (std::filesystem::exists(candidate, ignored) &&
            io.Fonts->AddFontFromFileTTF(candidate, kFontSize * contentScale) != nullptr) {
            fontLoaded = true;
            break;
        }
    }
    if (!fontLoaded) {
        ImFontConfig config;
        config.SizePixels = 13.0f * contentScale;
        io.Fonts->AddFontDefault(&config);
    }
#if defined(__APPLE__)
    io.FontGlobalScale = 1.0f / contentScale;
#endif

    ImGui_ImplGlfw_InitForOpenGL(window_, installCallbacks);
    ImGui_ImplOpenGL3_Init("#version 330");
    imguiReady_ = true;
}

void SolarApp::shutdown() {
    recorder_.reset();
    renderer_.reset();
    if (imguiReady_) {
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        imguiReady_ = false;
    }
    if (window_ != nullptr) {
        glfwDestroyWindow(window_);
        window_ = nullptr;
        glfwTerminate();
    }
}

void SolarApp::frame() {
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    const bool fixedStep = recorder_ != nullptr || screenshotFile_.has_value();
    const float dt = fixedStep ? 1.0f / static_cast<float>(kRecordFps) : std::min(ImGui::GetIO().DeltaTime, 0.1f);

    if (tourActive_) {
        advanceTour(dt);
    }
    handleInput();
    if (!paused_) {
        julianDate_ += daysPerSecond_ * static_cast<double>(dt);
        cloudDrift_ = std::remainder(cloudDrift_ + kCloudDriftRadiansPerDay * static_cast<float>(daysPerSecond_) * dt,
                                     2.0f * kPi);
    }
    updateStates();
    updateCamera(dt);

    if (showLabels_) {
        drawLabels();
    }
    if (showUi_) {
        drawPanel();
    }
    drawCaption();
    ImGui::Render();

    FrameView view = frameView();
    RenderOptions renderOptions;
    renderOptions.showOrbits = showOrbits_;
    renderOptions.highlightedBody = hovered_;
    renderOptions.cloudDriftRadians = cloudDrift_;
    renderOptions.reveal = reveal_;
    renderer_->draw(states_, orbits_, view, renderOptions);

    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    ++frameCount_;
    if (recorder_) {
        recorder_->captureFramebuffer(view.framebufferWidth, view.framebufferHeight);
    }
    if (screenshotFile_ && frameCount_ == kScreenshotFrame) {
        try {
            saveFramebufferBmp(*screenshotFile_, view.framebufferWidth, view.framebufferHeight);
        } catch (const std::exception& error) {
            std::fprintf(stderr, "minicad_solar: %s\n", error.what());
        }
        glfwSetWindowShouldClose(window_, GLFW_TRUE);
    }
    glfwSwapBuffers(window_);
}

void SolarApp::startTour() {
    tour_ = makeTour();
    tourActive_ = true;
    tourShot_ = 0;
    tourElapsed_ = 0.0f;
    showUi_ = false;

    reveal_.fill(0.0f);
    std::fill_n(reveal_.begin(), kBodyCount, 1.0f);
    rowAngle_ = camera_.yaw + kPi * 0.5f;
    swing_ = 0.0f;
    orbitClose_ = 0.0f;
}

void SolarApp::stopTour() {
    tourActive_ = false;
    caption_.clear();
    showUi_ = true;
    reveal_.fill(1.0f);
    swing_ = 1.0f;
    orbitClose_ = 1.0f;
}

void SolarApp::advanceTour(float dt) {
    if (tourShot_ >= tour_.size()) {
        stopTour();
        if (recorder_) {
            glfwSetWindowShouldClose(window_, GLFW_TRUE);
        }
        return;
    }
    const TourShot& shot = tour_[tourShot_];
    if (tourElapsed_ == 0.0f) {
        const std::optional<float> distance =
            shot.distance > 0.0f ? std::optional<float>(shot.distance) : std::nullopt;
        focusOn(shot.focus, distance, shot.transitionSeconds);
        daysPerSecond_ = shot.daysPerSecond;
        caption_ = shot.caption;
        paused_ = false;
    }
    const float pitchTarget = toRadians(shot.pitchDegrees);
    camera_.pitch += (pitchTarget - camera_.pitch) * std::min(1.0f, dt * 1.2f);
    if (shot.sunPhaseDegrees >= 0.0f) {
        const Vec3 body = states_[static_cast<std::size_t>(shot.focus)].position;
        const float goal = std::atan2(-body.y, -body.x) + toRadians(shot.sunPhaseDegrees);
        camera_.yaw += std::remainder(goal - camera_.yaw, 2.0f * kPi) * std::min(1.0f, dt * 2.5f);
    } else {
        camera_.yaw += toRadians(shot.yawDegreesPerSecond) * dt;
    }

    if (shot.swing) {
        const float elapsed = tourElapsed_ + dt;
        swing_ = smootherStep(elapsed / kSwingSeconds);
        orbitClose_ = smootherStep((elapsed - kSwingSeconds) / kOrbitCloseSeconds);
    }

    if (shot.revealSlot >= 0) {
        const auto slot = static_cast<std::size_t>(shot.revealSlot);
        reveal_[slot] = std::clamp((tourElapsed_ + dt - shot.transitionSeconds) / kWipeSeconds, 0.0f, 1.0f);
    }

    tourElapsed_ += dt;
    if (tourElapsed_ >= shot.seconds) {
        ++tourShot_;
        tourElapsed_ = 0.0f;
    }
}

void SolarApp::handleInput() {
    ImGuiIO& io = ImGui::GetIO();
    if (!io.WantCaptureMouse) {
        if (ImGui::IsMouseDragging(ImGuiMouseButton_Left, 1.0f) || ImGui::IsMouseDragging(ImGuiMouseButton_Right, 1.0f)) {
            camera_.orbit(-io.MouseDelta.x * kOrbitRadiansPerPixel, io.MouseDelta.y * kOrbitRadiansPerPixel);
            if (tourActive_) {
                stopTour();
            }
        }
        if (io.MouseWheel != 0.0f) {
            camera_.distance *= std::pow(kZoomPerWheelStep, io.MouseWheel);
            transition_.toDistance *= std::pow(kZoomPerWheelStep, io.MouseWheel);
        }
    }
    camera_.distance = std::clamp(camera_.distance, minimumDistance(), OrbitCamera::kMaxDistance * 0.2f);

    if (io.WantCaptureKeyboard) {
        return;
    }
    for (int body = 0; body < kBodyCount; ++body) {
        if (ImGui::IsKeyPressed(static_cast<ImGuiKey>(ImGuiKey_0 + body), false)) {
            focusOn(body, std::nullopt, kFocusSeconds);
        }
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Space, false)) {
        paused_ = !paused_;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Period)) {
        daysPerSecond_ *= 2.0;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Comma)) {
        daysPerSecond_ *= 0.5;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_R, false)) {
        daysPerSecond_ = -daysPerSecond_;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_N, false)) {
        julianDate_ = nowJulianDate();
    }
    if (ImGui::IsKeyPressed(ImGuiKey_O, false)) {
        showOrbits_ = !showOrbits_;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_L, false)) {
        showLabels_ = !showLabels_;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_H, false)) {
        showUi_ = !showUi_;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_T, false)) {
        tourActive_ ? stopTour() : startTour();
    }
}

void SolarApp::updateStates() {
    const std::span<const Body> all = bodies();
    orbits_.resize(all.size());
    for (std::size_t i = 0; i < all.size(); ++i) {
        const Body& body = all[i];
        BodyState& state = states_[i];
        state.position = toDisplay(heliocentricPositionAu(body, julianDate_));
        state.radius = i == Sun ? kSunDisplayRadius
                                : kEarthDisplayRadius * planetScale_ *
                                      static_cast<float>(std::sqrt(body.radiusKm / bodies()[Earth].radiusKm));
        state.orientation = bodyOrientation(body, julianDate_);

        std::vector<Vec3>& path = orbits_[i];
        path = orbitPathAu(body, julianDate_, kOrbitSamples);
        for (Vec3& point : path) {
            point = toDisplay(point);
        }
    }
    if (swing_ < 1.0f || orbitClose_ < 1.0f) {
        applyRowLayout();
    }
}

void SolarApp::applyRowLayout() {
    for (std::size_t i = Mercury; i < kBodyCount; ++i) {
        std::vector<Vec3>& path = orbits_[i];
        if (path.size() < 3) {
            continue;
        }
        const std::size_t samples = path.size() - 1;
        const std::size_t start = sampleAtAngle(path, rowAngle_);
        const std::size_t now = nearestSample(path, states_[i].position);
        const auto span = static_cast<float>((now + samples - start) % samples);
        const float travelled = span * swing_;
        const Vec3 offTrack = states_[i].position - path[now];
        states_[i].position = pointAlong(path, start, travelled) + offTrack * swing_;

        const float trail = travelled + (static_cast<float>(samples) - span) * orbitClose_;
        std::vector<Vec3> drawn;
        drawn.reserve(static_cast<std::size_t>(trail) + 2);
        for (std::size_t step = 0; static_cast<float>(step) <= trail; ++step) {
            drawn.push_back(path[(start + step) % samples]);
        }
        drawn.push_back(pointAlong(path, start, trail));
        path = std::move(drawn);
    }
}

void SolarApp::focusOn(int body, std::optional<float> distance, float seconds) {
    focus_ = std::clamp(body, 0, kBodyCount - 1);
    transition_.active = seconds > 0.0f;
    transition_.elapsed = 0.0f;
    transition_.seconds = seconds;
    transition_.fromTarget = camera_.target;
    transition_.fromDistance = camera_.distance;
    transition_.toDistance = distance.value_or(defaultDistance(focus_));
    if (!transition_.active) {
        camera_.target = states_[static_cast<std::size_t>(focus_)].position;
        camera_.distance = transition_.toDistance;
    }
}

float SolarApp::defaultDistance(int body) const {
    if (body == Sun) {
        return kOverviewDistance;
    }
    const float radius = states_[static_cast<std::size_t>(body)].radius;
    return radius * (body == Saturn ? 8.0f : 5.5f);
}

float SolarApp::minimumDistance() const { return states_[static_cast<std::size_t>(focus_)].radius * 1.4f; }

void SolarApp::updateCamera(float dt) {
    const Vec3 goal = states_[static_cast<std::size_t>(focus_)].position;
    if (!transition_.active) {
        camera_.target = goal;
        return;
    }
    transition_.elapsed += dt;
    const float t = smootherStep(transition_.elapsed / transition_.seconds);
    camera_.target = lerp(transition_.fromTarget, goal, t);
    camera_.distance = std::exp(std::lerp(std::log(transition_.fromDistance), std::log(transition_.toDistance), t));
    if (transition_.elapsed >= transition_.seconds) {
        transition_.active = false;
    }
}

FrameView SolarApp::frameView() const {
    FrameView view;
    glfwGetFramebufferSize(window_, &view.framebufferWidth, &view.framebufferHeight);
    const float aspect = static_cast<float>(view.framebufferWidth) / static_cast<float>(std::max(view.framebufferHeight, 1));
    view.view = camera_.viewMatrix();
    view.projection = camera_.projectionMatrix(aspect);
    view.eye = camera_.eye();
    view.cameraRight = camera_.right();
    view.cameraUp = camera_.up();
    return view;
}

void SolarApp::drawLabels() {
    const ImGuiIO& io = ImGui::GetIO();
    const Vec2 viewport{io.DisplaySize.x, io.DisplaySize.y};
    const Vec3 eye = camera_.eye();
    const float pixelsPerUnitAtOne = viewport.y * 0.5f / std::tan(camera_.fovY * 0.5f);
    ImDrawList* draw = ImGui::GetBackgroundDrawList();
    const std::span<const Body> all = bodies();

    int hovered = -1;
    for (std::size_t i = 0; i < all.size(); ++i) {
        const BodyState& state = states_[i];
        const Vec3 toBody = state.position - eye;
        const float depth = dot(toBody, camera_.forward());
        if (depth <= state.radius) {
            continue;
        }
        if (i != Sun) {
            const Vec3 direction = normalize(toBody);
            const float along = dot(states_[Sun].position - eye, direction);
            const Vec3 closest = eye + direction * along;
            if (along > 0.0f && along < length(toBody) &&
                length(closest - states_[Sun].position) < states_[Sun].radius) {
                continue;
            }
        }
        const std::optional<Vec2> screen = camera_.project(state.position, viewport);
        if (!screen) {
            continue;
        }
        const float radiusPixels = state.radius * pixelsPerUnitAtOne / depth;
        if (radiusPixels > viewport.y * 0.3f) {
            continue;
        }
        const ImVec2 anchor{screen->x + radiusPixels * 0.72f + 4.0f, screen->y - radiusPixels * 0.72f - 4.0f};
        const char* name = all[i].name.data();
        const ImVec2 size = ImGui::CalcTextSize(name);
        const ImVec2 textPos{anchor.x + 6.0f, anchor.y - size.y};
        const ImVec2 rectMin{textPos.x - 4.0f, textPos.y - 2.0f};
        const ImVec2 rectMax{textPos.x + size.x + 4.0f, textPos.y + size.y + 2.0f};
        const bool overLabel = !io.WantCaptureMouse && io.MousePos.x >= rectMin.x && io.MousePos.x <= rectMax.x &&
                               io.MousePos.y >= rectMin.y && io.MousePos.y <= rectMax.y;
        const ImU32 color = kLabelColors[i];
        if (overLabel) {
            hovered = static_cast<int>(i);
            draw->AddRectFilled(rectMin, rectMax, IM_COL32(40, 70, 120, 170), 4.0f);
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                focusOn(static_cast<int>(i), std::nullopt, kFocusSeconds);
            }
        }
        draw->AddLine(ImVec2{screen->x + radiusPixels * 0.72f, screen->y - radiusPixels * 0.72f},
                      ImVec2{anchor.x + 4.0f, anchor.y - 2.0f}, (color & 0x00FFFFFFu) | 0x90000000u, 1.0f);
        if (radiusPixels < 2.5f) {
            draw->AddCircleFilled(ImVec2{screen->x, screen->y}, 2.5f, color);
        }
        draw->AddText(ImVec2{textPos.x + 1.0f, textPos.y + 1.0f}, IM_COL32(0, 0, 0, 200), name);
        draw->AddText(textPos, color, name);
    }
    hovered_ = hovered;
}

void SolarApp::drawPanel() {
    ImGui::SetNextWindowPos(ImVec2(16.0f, 16.0f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(330.0f, 0.0f), ImGuiCond_Always);
    ImGui::Begin("Solar System", nullptr,
                 ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
                     ImGuiWindowFlags_NoSavedSettings);

    const CalendarTime time = calendarFromJulianDate(julianDate_);
    ImGui::Text("%04d-%02d-%02d  %02d:%02d UTC", time.year, time.month, time.day, time.hour, time.minute);
    ImGui::TextDisabled("%s%s", describeRate(daysPerSecond_).c_str(), paused_ ? "  (paused)" : "");

    float rate = static_cast<float>(daysPerSecond_);
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::SliderFloat("##rate", &rate, -3650.0f, 3650.0f, "%.3f days/s", ImGuiSliderFlags_Logarithmic)) {
        daysPerSecond_ = static_cast<double>(rate);
    }
    if (ImGui::Button(paused_ ? "Play" : "Pause", ImVec2(70.0f, 0.0f))) {
        paused_ = !paused_;
    }
    ImGui::SameLine();
    if (ImGui::Button("Reverse")) {
        daysPerSecond_ = -daysPerSecond_;
    }
    ImGui::SameLine();
    if (ImGui::Button("Now")) {
        julianDate_ = nowJulianDate();
    }
    ImGui::SameLine();
    if (ImGui::Button(tourActive_ ? "Stop tour" : "Tour")) {
        tourActive_ ? stopTour() : startTour();
    }
    constexpr std::array<std::pair<const char*, double>, 5> kPresets{
        {{"1 h/s", 1.0 / 24.0}, {"1 d/s", 1.0}, {"1 wk/s", 7.0}, {"1 mo/s", 30.4375}, {"1 yr/s", 365.25}}};
    for (std::size_t i = 0; i < kPresets.size(); ++i) {
        if (i > 0) {
            ImGui::SameLine();
        }
        if (ImGui::SmallButton(kPresets[i].first)) {
            daysPerSecond_ = std::copysign(kPresets[i].second, daysPerSecond_);
        }
    }

    ImGui::Separator();
    const std::span<const Body> all = bodies();
    for (std::size_t i = 0; i < all.size(); ++i) {
        if (i % 3 != 0) {
            ImGui::SameLine();
        }
        const bool selected = static_cast<int>(i) == focus_;
        if (selected) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.26f, 0.42f, 0.66f, 1.0f));
        }
        if (ImGui::Button(all[i].name.data(), ImVec2(96.0f, 0.0f))) {
            focusOn(static_cast<int>(i), std::nullopt, kFocusSeconds);
        }
        if (selected) {
            ImGui::PopStyleColor();
        }
    }

    ImGui::Separator();
    ImGui::Checkbox("Orbits", &showOrbits_);
    ImGui::SameLine();
    ImGui::Checkbox("Labels", &showLabels_);
    ImGui::SetNextItemWidth(-90.0f);
    ImGui::SliderFloat("Planet size", &planetScale_, 0.4f, 1.6f, "%.2fx");

    ImGui::Separator();
    const Body& body = all[static_cast<std::size_t>(focus_)];
    ImGui::Text("%s", body.name.data());
    if (ImGui::BeginTable("facts", 2, ImGuiTableFlags_SizingStretchProp)) {
        const auto row = [](const char* label, const char* format, auto... values) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextDisabled("%s", label);
            ImGui::TableNextColumn();
            ImGui::Text(format, values...);
        };
        row("Radius", "%.0f km", body.radiusKm);
        if (body.orbitsSun) {
            const double distanceAu = static_cast<double>(length(heliocentricPositionAu(body, julianDate_)));
            row("From the Sun", "%.3f AU  (%.1f million km)", distanceAu, distanceAu * kKmPerAu / 1e6);
            row("Orbital speed", "%.2f km/s", orbitalSpeedKmPerSecond(body, julianDate_));
            const double year = siderealYearDays(body);
            if (year < 730.0) {
                row("Year", "%.1f days", year);
            } else {
                row("Year", "%.2f Earth years", year / 365.25);
            }
        }
        const double day = rotationPeriodHours(body);
        if (day < 72.0) {
            row("Rotation", "%.2f hours%s", day, body.rotation.degreesPerDay < 0.0 ? " (retrograde)" : "");
        } else {
            row("Rotation", "%.1f days%s", day / 24.0, body.rotation.degreesPerDay < 0.0 ? " (retrograde)" : "");
        }
        row("Axial tilt", "%.2f deg", body.axialTiltDeg);
        ImGui::EndTable();
    }

    ImGui::Separator();
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled(
        "Drag to orbit, scroll to zoom, 0-8 or click a name to focus. Space pause, , . speed, R reverse, T tour, "
        "H hide panel.");
    ImGui::TextDisabled(
        "Positions and spin follow real orbital elements; distances and sizes are square-root scaled to fit.");
    ImGui::TextDisabled("Textures: Solar System Scope (solarsystemscope.com), CC BY 4.0.");
    ImGui::PopTextWrapPos();
    ImGui::End();
}

void SolarApp::drawCaption() {
    if (caption_.empty() && !tourActive_) {
        return;
    }
    const ImGuiIO& io = ImGui::GetIO();
    ImDrawList* draw = ImGui::GetForegroundDrawList();
    ImFont* font = ImGui::GetFont();
    if (!caption_.empty()) {
        const float fontSize = ImGui::GetFontSize() * 1.35f;
        const ImVec2 size = font->CalcTextSizeA(fontSize, io.DisplaySize.x, 0.0f, caption_.c_str());
        const ImVec2 pos{(io.DisplaySize.x - size.x) * 0.5f, io.DisplaySize.y - size.y - 36.0f};
        draw->AddRectFilled(ImVec2{pos.x - 16.0f, pos.y - 9.0f},
                            ImVec2{pos.x + size.x + 16.0f, pos.y + size.y + 9.0f}, IM_COL32(5, 8, 14, 190), 8.0f);
        draw->AddText(font, fontSize, pos, IM_COL32(235, 238, 245, 255), caption_.c_str());
    }

    const CalendarTime time = calendarFromJulianDate(julianDate_);
    char date[32];
    std::snprintf(date, sizeof(date), "%04d-%02d-%02d", time.year, time.month, time.day);
    draw->AddText(font, ImGui::GetFontSize() * 1.1f, ImVec2{20.0f, 18.0f}, IM_COL32(200, 210, 225, 230), date);
}

}  // namespace minicad::solar
