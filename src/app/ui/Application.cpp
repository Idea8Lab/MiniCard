#include "ui/Application.hpp"

#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <utility>

#include "minicad/io/Dxf.hpp"
#include "minicad/io/SceneSerializer.hpp"
#include "gl/Gl.hpp"
#include "render/Screenshot.hpp"
#include "minicad/tools/SelectTool.hpp"
#include "ui/SampleScene.hpp"

namespace minicad {

namespace {

constexpr float kLeftPanelWidth = 250.0f;
constexpr float kRightPanelWidth = 330.0f;
constexpr float kOrbitRadiansPerPixel = 0.008f;
constexpr float kZoomPerWheelStep = 0.88f;
constexpr float kClickSlopPixels = 4.0f;
constexpr float kFontSize = 15.0f;
constexpr double kStatusSeconds = 4.0;
constexpr int kScreenshotFrame = 8;
constexpr int kRecordFps = 30;
constexpr int kRecordFrameStride = 2;

constexpr std::array<const char*, 6> kFontCandidates{
    "/System/Library/Fonts/Supplemental/Arial.ttf",
    "/Library/Fonts/Arial.ttf",
    "C:/Windows/Fonts/segoeui.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
    "/usr/share/fonts/TTF/DejaVuSans.ttf",
    "/usr/share/fonts/dejavu/DejaVuSans.ttf",
};

void glfwErrorCallback(int code, const char* description) {
    std::fprintf(stderr, "GLFW error %d: %s\n", code, description);
}

std::string stripNumberSuffix(const std::string& name) {
    const auto lastNonDigit = name.find_last_not_of("0123456789");
    if (lastNonDigit != std::string::npos && lastNonDigit + 1 < name.size() && name[lastNonDigit] == ' ') {
        return name.substr(0, lastNonDigit);
    }
    return name;
}

std::filesystem::path expandHome(const std::string& input) {
    if (input.size() >= 1 && input[0] == '~') {
        if (const char* home = std::getenv("HOME")) {
            return std::filesystem::path(home) / std::filesystem::path(input.substr(input.size() > 1 ? 2 : 1));
        }
    }
    return std::filesystem::path(input);
}

void applyStyle(float uiScale) {
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 0.0f;
    style.FrameRounding = 4.0f;
    style.GrabRounding = 4.0f;
    style.PopupRounding = 6.0f;
    style.WindowBorderSize = 0.0f;
    style.FramePadding = ImVec2(8.0f, 5.0f);
    style.ItemSpacing = ImVec2(8.0f, 6.0f);
    style.WindowPadding = ImVec2(12.0f, 10.0f);

    ImVec4* c = style.Colors;
    c[ImGuiCol_WindowBg] = ImVec4(0.085f, 0.09f, 0.10f, 1.0f);
    c[ImGuiCol_ChildBg] = ImVec4(0.07f, 0.075f, 0.085f, 1.0f);
    c[ImGuiCol_PopupBg] = ImVec4(0.10f, 0.105f, 0.12f, 0.98f);
    c[ImGuiCol_MenuBarBg] = ImVec4(0.07f, 0.075f, 0.085f, 1.0f);
    c[ImGuiCol_FrameBg] = ImVec4(0.15f, 0.16f, 0.18f, 1.0f);
    c[ImGuiCol_FrameBgHovered] = ImVec4(0.20f, 0.22f, 0.25f, 1.0f);
    c[ImGuiCol_FrameBgActive] = ImVec4(0.24f, 0.27f, 0.31f, 1.0f);
    c[ImGuiCol_Header] = ImVec4(0.22f, 0.40f, 0.62f, 0.55f);
    c[ImGuiCol_HeaderHovered] = ImVec4(0.26f, 0.46f, 0.72f, 0.70f);
    c[ImGuiCol_HeaderActive] = ImVec4(0.28f, 0.50f, 0.78f, 0.85f);
    c[ImGuiCol_Button] = ImVec4(0.18f, 0.20f, 0.23f, 1.0f);
    c[ImGuiCol_ButtonHovered] = ImVec4(0.26f, 0.46f, 0.72f, 0.80f);
    c[ImGuiCol_ButtonActive] = ImVec4(0.28f, 0.50f, 0.78f, 1.0f);
    c[ImGuiCol_CheckMark] = ImVec4(0.45f, 0.70f, 1.0f, 1.0f);
    c[ImGuiCol_SliderGrab] = ImVec4(0.45f, 0.70f, 1.0f, 1.0f);
    c[ImGuiCol_Separator] = ImVec4(0.22f, 0.23f, 0.26f, 1.0f);
    c[ImGuiCol_Text] = ImVec4(0.90f, 0.91f, 0.93f, 1.0f);
    c[ImGuiCol_TextDisabled] = ImVec4(0.52f, 0.54f, 0.58f, 1.0f);

    if (uiScale != 1.0f) {
        style.ScaleAllSizes(uiScale);
    }
}

}  // namespace

Application::Application() : tool_(makeTool(ToolKind::Select)) {}

Application::~Application() { shutdown(); }

int Application::run(const LaunchOptions& options) {
    const bool recording = options.recordFile.has_value();
    if (!initWindow(recording)) {
        return 1;
    }
    initImGui(!recording);

    try {
        renderer_ = std::make_unique<Renderer>();
        renderer_->init(options.textureDirectory);
        textureDirectory_ = options.textureDirectory;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "minicad: renderer initialisation failed: %s\n", error.what());
        return 1;
    }

    computeViewport();
    if (options.sceneFile) {
        openFile(*options.sceneFile);
    } else {
        loadSample();
    }
    if (options.selectName) {
        for (const Entity& entity : scene_.entities()) {
            if (entity.name == *options.selectName) {
                selection_.set(entity.id);
            }
        }
    }
    screenshotFile_ = options.screenshotFile;
    if (recording) {
        try {
            startRecording(*options.recordFile, options.recordScript);
        } catch (const std::exception& error) {
            std::fprintf(stderr, "minicad: %s\n", error.what());
            return 1;
        }
    }

    while (true) {
        if (glfwWindowShouldClose(window_) != 0) {
            if (quitConfirmed_ || !history_.isDirty()) {
                break;
            }
            glfwSetWindowShouldClose(window_, GLFW_FALSE);
            requestAction(PendingAction::Quit);
        }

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

bool Application::initWindow(bool recording) {
    glfwSetErrorCallback(glfwErrorCallback);
    if (glfwInit() == 0) {
        std::fprintf(stderr, "minicad: failed to initialise GLFW\n");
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

    window_ = recording ? glfwCreateWindow(1280, 800, "MiniCad", nullptr, nullptr)
                        : glfwCreateWindow(1600, 960, "MiniCad", nullptr, nullptr);
    if (window_ == nullptr) {
        std::fprintf(stderr, "minicad: could not create an OpenGL 3.3 core window\n");
        glfwTerminate();
        return false;
    }
    glfwMakeContextCurrent(window_);
    glfwSwapInterval(1);

    std::string missing;
    if (!gl::load(glfwGetProcAddress, missing)) {
        std::fprintf(stderr, "minicad: OpenGL function %s is unavailable\n", missing.c_str());
        return false;
    }
    return true;
}

void Application::initImGui(bool installCallbacks) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;

    float contentScale = 1.0f;
    float unusedY = 1.0f;
    glfwGetWindowContentScale(window_, &contentScale, &unusedY);
    contentScale = std::max(contentScale, 1.0f);

#if defined(__APPLE__)
    uiScale_ = 1.0f;
#else
    uiScale_ = contentScale;
#endif
    applyStyle(uiScale_);

    bool fontLoaded = false;
    for (const char* candidate : kFontCandidates) {
        std::error_code ignored;
        if (std::filesystem::exists(candidate, ignored)) {
            fontLoaded = io.Fonts->AddFontFromFileTTF(candidate, kFontSize * contentScale) != nullptr;
            if (fontLoaded) {
                break;
            }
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

void Application::shutdown() {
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

void Application::frame() {
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    if (demo_) {
        injectDemoInput();
    }
    ImGui::NewFrame();

    computeViewport();
    handleShortcuts();
    handleViewportInput();
    drawUi();
    selection_.prune(scene_);

    overlay_.clear();
    {
        ToolContext ctx = toolContext();
        tool_->buildOverlay(ctx, overlay_);
    }

    ImGui::Render();

    RenderTarget target;
    target.viewport = viewport_;
    int windowWidth = 0;
    int windowHeight = 0;
    glfwGetWindowSize(window_, &windowWidth, &windowHeight);
    target.windowSize = {static_cast<float>(windowWidth), static_cast<float>(windowHeight)};
    glfwGetFramebufferSize(window_, &target.framebufferWidth, &target.framebufferHeight);
    renderer_->render(scene_, selection_, overlay_, camera_, workPlane_, renderSettings_, target);

    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    ++frameCount_;
    if (recorder_ && frameCount_ % kRecordFrameStride == 0) {
        recorder_->captureFramebuffer(target.framebufferWidth, target.framebufferHeight);
    }
    if (screenshotFile_ && frameCount_ == kScreenshotFrame) {
        try {
            saveFramebufferBmp(*screenshotFile_, target.framebufferWidth, target.framebufferHeight);
        } catch (const std::exception& error) {
            std::fprintf(stderr, "minicad: %s\n", error.what());
        }
        quitConfirmed_ = true;
        glfwSetWindowShouldClose(window_, GLFW_TRUE);
    }
    glfwSwapBuffers(window_);

    const float deltaMs = ImGui::GetIO().DeltaTime * 1000.0f;
    frameMs_ = frameMs_ == 0.0f ? deltaMs : frameMs_ * 0.95f + deltaMs * 0.05f;
    updateTitle();
}

ToolContext Application::toolContext() {
    return ToolContext{scene_, history_, selection_, camera_, workPlane_, viewport_.size()};
}

void Application::computeViewport() {
    const ImGuiIO& io = ImGui::GetIO();
    const float menuHeight = ImGui::GetFrameHeight();
    const float statusHeight = ImGui::GetFrameHeight() + 6.0f * uiScale_;
    const float left = kLeftPanelWidth * uiScale_;
    const float right = kRightPanelWidth * uiScale_;

    viewport_.x = left;
    viewport_.y = menuHeight;
    viewport_.width = std::max(1.0f, io.DisplaySize.x - left - right);
    viewport_.height = std::max(1.0f, io.DisplaySize.y - menuHeight - statusHeight);
}

void Application::handleViewportInput() {
    const ImGuiIO& io = ImGui::GetIO();
    const Vec2 mouse{io.MousePos.x, io.MousePos.y};
    const Vec2 local{mouse.x - viewport_.x, mouse.y - viewport_.y};
    const bool hovering = viewport_.contains(mouse) && !io.WantCaptureMouse;
    const bool mouseMoved = io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f;

    ToolContext ctx = toolContext();
    const PointerEvent event{local, io.KeyShift, io.KeyCtrl || io.KeySuper};

    cursorWorld_ = hovering ? workPlane_.pointUnder(ctx.rayAt(local)) : std::nullopt;

    if (hovering && io.MouseWheel != 0.0f) {
        camera_.zoom(std::pow(kZoomPerWheelStep, io.MouseWheel));
    }

    if (!navigating_ && hovering && !leftDown_) {
        int button = -1;
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Middle)) {
            button = ImGuiMouseButton_Middle;
        } else if (ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
            button = ImGuiMouseButton_Right;
        } else if (io.KeyAlt && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            button = ImGuiMouseButton_Left;
        }
        if (button >= 0) {
            navigating_ = true;
            navButton_ = button;
            navMoved_ = false;
            navPress_ = mouse;
        }
    }

    if (navigating_) {
        if (ImGui::IsMouseDown(navButton_)) {
            if (distance(mouse, navPress_) > kClickSlopPixels) {
                navMoved_ = true;
            }
            if (navMoved_ && mouseMoved) {
                if (io.KeyShift) {
                    camera_.pan(io.MouseDelta.x, io.MouseDelta.y, viewport_.height);
                } else {
                    camera_.orbit(-io.MouseDelta.x * kOrbitRadiansPerPixel, io.MouseDelta.y * kOrbitRadiansPerPixel);
                }
            }
        } else {
            if (navButton_ == ImGuiMouseButton_Right && !navMoved_) {
                tool_->confirm(ctx);
            }
            navigating_ = false;
            navButton_ = -1;
        }
        return;
    }

    if (hovering && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        leftDown_ = true;
        tool_->pointerDown(ctx, event);
    }
    if ((hovering || leftDown_) && mouseMoved) {
        tool_->pointerMove(ctx, event);
    }
    if (leftDown_ && ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
        leftDown_ = false;
        tool_->pointerUp(ctx, event);
    }
}

void Application::handleShortcuts() {
    const ImGuiIO& io = ImGui::GetIO();
    if (io.WantTextInput || ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)) {
        return;
    }

    if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_Z) ||
        ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Y)) {
        redo();
    } else if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Z)) {
        undo();
    }
    if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_D)) {
        duplicateSelection();
    }
    if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_A)) {
        selectAll();
    }
    if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_S)) {
        openFileDialog(FileDialog::SaveAs);
    } else if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_S)) {
        save();
    }
    if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_O)) {
        requestAction(PendingAction::OpenFile);
    }
    if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_N)) {
        requestAction(PendingAction::NewScene);
    }

    if (io.KeyCtrl || io.KeySuper || io.KeyAlt || io.WantCaptureKeyboard) {
        return;
    }

    const auto pressed = [](ImGuiKey key) { return ImGui::IsKeyPressed(key, false); };
    ToolContext ctx = toolContext();

    if (pressed(ImGuiKey_Delete) || pressed(ImGuiKey_Backspace)) {
        deleteSelection();
    }
    if (pressed(ImGuiKey_Escape) && !tool_->cancel(ctx)) {
        if (tool_->kind() != ToolKind::Select) {
            setTool(ToolKind::Select);
        } else {
            selection_.clear();
        }
    }
    if (pressed(ImGuiKey_Enter) || pressed(ImGuiKey_KeypadEnter)) {
        tool_->confirm(ctx);
    }

    constexpr std::array<std::pair<ImGuiKey, ToolKind>, 7> kToolKeys{{
        {ImGuiKey_Q, ToolKind::Select},
        {ImGuiKey_L, ToolKind::Polyline},
        {ImGuiKey_B, ToolKind::Box},
        {ImGuiKey_S, ToolKind::Sphere},
        {ImGuiKey_C, ToolKind::Cylinder},
        {ImGuiKey_O, ToolKind::Cone},
        {ImGuiKey_T, ToolKind::Torus},
    }};
    for (const auto& [key, kind] : kToolKeys) {
        if (pressed(key)) {
            setTool(kind);
        }
    }

    if (pressed(ImGuiKey_F)) {
        frameSelection();
    }
    if (pressed(ImGuiKey_G)) {
        workPlane_.snapToGrid = !workPlane_.snapToGrid;
    }
    if (pressed(ImGuiKey_P)) {
        camera_.projection =
            camera_.projection == Projection::Perspective ? Projection::Orthographic : Projection::Perspective;
    }
    if (pressed(ImGuiKey_W)) {
        renderSettings_.wireframe = !renderSettings_.wireframe;
    }
    if (pressed(ImGuiKey_1) || pressed(ImGuiKey_Keypad1)) {
        setStandardView(StandardView::Front);
    }
    if (pressed(ImGuiKey_3) || pressed(ImGuiKey_Keypad3)) {
        setStandardView(StandardView::Right);
    }
    if (pressed(ImGuiKey_7) || pressed(ImGuiKey_Keypad7)) {
        setStandardView(StandardView::Top);
    }
    if (pressed(ImGuiKey_0) || pressed(ImGuiKey_Keypad0)) {
        setStandardView(StandardView::Iso);
    }
}

void Application::updateTitle() {
    const std::string name = currentFile_.empty() ? std::string("Untitled") : currentFile_.filename().string();
    std::string title = name + (history_.isDirty() ? " *" : "") + " - MiniCad";
    if (title != windowTitle_) {
        windowTitle_ = std::move(title);
        glfwSetWindowTitle(window_, windowTitle_.c_str());
    }
}

void Application::setTool(ToolKind kind) {
    ToolContext ctx = toolContext();
    tool_->cancel(ctx);
    if (tool_->kind() != kind) {
        tool_ = makeTool(kind);
    }
}

void Application::undo() {
    ToolContext ctx = toolContext();
    tool_->cancel(ctx);
    if (history_.undo(scene_)) {
        selection_.prune(scene_);
        editBaseline_.reset();
    }
}

void Application::redo() {
    ToolContext ctx = toolContext();
    tool_->cancel(ctx);
    if (history_.redo(scene_)) {
        selection_.prune(scene_);
        editBaseline_.reset();
    }
}

void Application::deleteSelection() {
    selection_.prune(scene_);
    if (selection_.empty()) {
        return;
    }

    std::string label = "Delete " + std::to_string(selection_.size()) + " objects";
    if (const auto id = selection_.single()) {
        label = "Delete " + scene_.find(*id)->name;
    }

    std::vector<std::unique_ptr<Command>> children;
    for (const EntityId id : selection_.ids()) {
        children.push_back(std::make_unique<RemoveEntityCommand>(id));
    }
    history_.execute(std::make_unique<CompositeCommand>(std::move(label), std::move(children)), scene_);
    selection_.clear();
    editBaseline_.reset();
}

void Application::duplicateSelection() {
    selection_.prune(scene_);
    if (selection_.empty()) {
        return;
    }

    const float step = workPlane_.gridStep > 0.0f ? workPlane_.gridStep : 0.5f;
    std::vector<std::unique_ptr<Command>> children;
    std::vector<EntityId> created;
    for (const EntityId id : selection_.ids()) {
        Entity copy = *scene_.find(id);
        copy.id = scene_.reserveId();
        copy.name = scene_.uniqueName(stripNumberSuffix(copy.name));
        copy.transform.position += Vec3{step, step, 0.0f};
        created.push_back(copy.id);

        auto command = std::make_unique<AddEntityCommand>(std::move(copy));
        command->apply(scene_);
        children.push_back(std::move(command));
    }

    const std::string label =
        children.size() == 1 ? "Duplicate " + scene_.find(created.front())->name : "Duplicate objects";
    history_.record(std::make_unique<CompositeCommand>(label, std::move(children)));
    selection_.set(std::move(created));
}

void Application::selectAll() {
    std::vector<EntityId> ids;
    for (const Entity& entity : scene_.entities()) {
        if (entity.visible) {
            ids.push_back(entity.id);
        }
    }
    selection_.set(std::move(ids));
}

void Application::frameSelection() {
    const Aabb bounds = selection_.empty() ? scene_.bounds() : scene_.bounds(selection_.ids());
    camera_.frame(bounds, viewport_.size());
}

void Application::setStandardView(StandardView view) { camera_.setView(view); }

void Application::requestAction(PendingAction action) {
    if (history_.isDirty()) {
        pendingAction_ = action;
        openDiscardPopup_ = true;
        return;
    }
    performAction(action);
}

void Application::performAction(PendingAction action) {
    switch (action) {
        case PendingAction::None:
            break;
        case PendingAction::NewScene:
            newScene();
            break;
        case PendingAction::OpenFile:
            openFileDialog(FileDialog::Open);
            break;
        case PendingAction::LoadSample:
            loadSample();
            break;
        case PendingAction::Quit:
            quitConfirmed_ = true;
            glfwSetWindowShouldClose(window_, GLFW_TRUE);
            break;
    }
}

void Application::openFileDialog(FileDialog dialog) {
    const std::filesystem::path base =
        currentFile_.empty() ? std::filesystem::current_path() / "untitled" : std::filesystem::path(currentFile_)
                                                                                    .replace_extension();
    switch (dialog) {
        case FileDialog::Open:
            pathInput_ = currentFile_.empty() ? (std::filesystem::current_path() / "scene.minicad").string()
                                              : currentFile_.string();
            break;
        case FileDialog::SaveAs:
            pathInput_ = base.string() + std::string(kSceneExtension);
            break;
        case FileDialog::ExportObj:
            pathInput_ = base.string() + ".obj";
            break;
        case FileDialog::ExportStl:
            pathInput_ = base.string() + ".stl";
            break;
        case FileDialog::ImportDxf:
            pathInput_ = (std::filesystem::current_path() / "drawing.dxf").string();
            break;
        case FileDialog::ExportDxf:
            pathInput_ = base.string() + kDxfExtension;
            break;
        case FileDialog::None:
            return;
    }
    fileDialog_ = dialog;
    openFileDialogPopup_ = true;
}

void Application::confirmFileDialog() {
    const std::filesystem::path path = expandHome(pathInput_);
    const FileDialog dialog = std::exchange(fileDialog_, FileDialog::None);
    if (path.empty()) {
        return;
    }
    switch (dialog) {
        case FileDialog::Open:
            openFile(path);
            break;
        case FileDialog::SaveAs:
            saveFile(path);
            break;
        case FileDialog::ExportObj:
            exportFile(path, ExportFormat::Obj);
            break;
        case FileDialog::ExportStl:
            exportFile(path, ExportFormat::Stl);
            break;
        case FileDialog::ImportDxf:
            importDxfFile(path);
            break;
        case FileDialog::ExportDxf:
            exportDxfFile(path);
            break;
        case FileDialog::None:
            break;
    }
}

void Application::newScene() {
    ToolContext ctx = toolContext();
    tool_->cancel(ctx);
    tool_ = makeTool(ToolKind::Select);
    scene_.clear();
    history_.clear();
    selection_.clear();
    editBaseline_.reset();
    stats_.reset();
    currentFile_.clear();
    camera_ = OrbitCamera{};
}

void Application::loadSample() {
    newScene();
    scene_ = makeSampleScene();
    camera_.frame(scene_.bounds(), viewport_.size());
    camera_.zoom(0.85f);
}

void Application::openFile(const std::filesystem::path& path) {
    if (hasDxfExtension(path)) {
        try {
            DxfImportResult imported = importDxf(path);
            const std::string summary = imported.report.summary(imported.entities.size());
            newScene();
            for (Entity& entity : takeImportedEntities(std::move(imported))) {
                scene_.add(std::move(entity));
            }
            frameSelection();
            showStatus(summary);
        } catch (const std::exception& error) {
            showError("Could not open " + path.string() + "\n\n" + error.what());
        }
        return;
    }
    try {
        Scene loaded = loadScene(path);
        newScene();
        scene_ = std::move(loaded);
        currentFile_ = path;
        frameSelection();
        showStatus("Opened " + path.filename().string());
    } catch (const std::exception& error) {
        showError("Could not open " + path.string() + "\n\n" + error.what());
    }
}

void Application::saveFile(std::filesystem::path path) {
    if (path.extension() != kSceneExtension) {
        path += std::string(kSceneExtension);
    }
    try {
        saveScene(path, scene_);
        currentFile_ = path;
        history_.markClean();
        showStatus("Saved " + path.filename().string());
    } catch (const std::exception& error) {
        showError(error.what());
    }
}

void Application::save() {
    if (currentFile_.empty()) {
        openFileDialog(FileDialog::SaveAs);
    } else {
        saveFile(currentFile_);
    }
}

void Application::exportFile(const std::filesystem::path& path, ExportFormat format) {
    try {
        exportScene(path, scene_, format);
        showStatus("Exported " + std::to_string(exportableTriangleCount(scene_)) + " triangles to " +
                   path.filename().string());
    } catch (const std::exception& error) {
        showError(error.what());
    }
}

std::vector<Entity> Application::takeImportedEntities(DxfImportResult imported) {
    for (const std::string& warning : imported.report.warnings) {
        std::fprintf(stderr, "minicad: DXF import: %s\n", warning.c_str());
    }
    std::vector<Entity> entities = std::move(imported.entities);
    std::vector<std::string> names;
    for (Entity& entity : entities) {
        const auto taken = [&](const std::string& name) {
            return std::any_of(scene_.entities().begin(), scene_.entities().end(),
                               [&](const Entity& e) { return e.name == name; }) ||
                   std::find(names.begin(), names.end(), name) != names.end();
        };
        if (taken(entity.name)) {
            const std::string base = entity.name;
            for (int n = 1; taken(entity.name); ++n) {
                entity.name = base + " " + std::to_string(n);
            }
        }
        names.push_back(entity.name);
        entity.id = scene_.reserveId();
    }
    return entities;
}

void Application::importDxfFile(const std::filesystem::path& path) {
    try {
        DxfImportResult imported = importDxf(path);
        const std::string summary = imported.report.summary(imported.entities.size());
        if (imported.entities.empty()) {
            showError("Nothing to import from " + path.filename().string() + "\n\n" + summary);
            return;
        }

        std::vector<std::unique_ptr<Command>> children;
        std::vector<EntityId> created;
        for (Entity& entity : takeImportedEntities(std::move(imported))) {
            created.push_back(entity.id);
            auto command = std::make_unique<AddEntityCommand>(std::move(entity));
            command->apply(scene_);
            children.push_back(std::move(command));
        }
        history_.record(
            std::make_unique<CompositeCommand>("Import " + path.filename().string(), std::move(children)));
        selection_.set(std::move(created));
        frameSelection();
        showStatus(summary);
    } catch (const std::exception& error) {
        showError("Could not import " + path.string() + "\n\n" + error.what());
    }
}

void Application::exportDxfFile(const std::filesystem::path& path) {
    try {
        exportDxf(path, scene_);
        showStatus("Exported " + std::to_string(scene_.size()) + " objects to " + path.filename().string() +
                   " (DXF R12)");
    } catch (const std::exception& error) {
        showError(error.what());
    }
}

void Application::showError(std::string message) {
    errorMessage_ = std::move(message);
    openErrorPopup_ = true;
}

void Application::startRecording(const std::filesystem::path& path, const std::string& script) {
    DemoHost host;
    host.worldToWindow = [this](Vec3 world) {
        const Vec2 local = camera_.project(world, viewport_.size()).value_or(Vec2{viewport_.width, viewport_.height} * 0.5f);
        return Vec2{viewport_.x + local.x, viewport_.y + local.y};
    };
    host.toolButton = [this](ToolKind kind) { return toolButtonCenters_[static_cast<std::size_t>(kind)]; };
    host.viewportCenter = [this] {
        return Vec2{viewport_.x + viewport_.width * 0.5f, viewport_.y + viewport_.height * 0.5f};
    };
    host.gizmoHandle = [this](int axis) {
        const Vec3 origin = scene_.bounds(selection_.ids()).center();
        const float length = camera_.worldUnitsPerPixel(viewport_.height) * SelectTool::kHandleLengthPixels * 0.75f;
        Vec3 direction;
        direction[axis] = 1.0f;
        return origin + direction * length;
    };
    host.selectionCenter = [this] { return scene_.bounds(selection_.ids()).center(); };
    host.cameraPose = [this] {
        return CameraPose{camera_.target, camera_.distance, toDegrees(camera_.yaw), toDegrees(camera_.pitch)};
    };
    host.textureCombo = [this] { return textureComboCenter_; };
    host.textureItem = [this](const std::string& file) {
        const auto it = textureItemCenters_.find(file);
        return it == textureItemCenters_.end() ? textureComboCenter_ : it->second;
    };
    host.resetScene = [this] {
        newScene();
        camera_.target = {0.5f, 0.25f, 0.75f};
        camera_.distance = 17.0f;
    };
    host.setCamera = [this](const CameraPose& pose) {
        camera_.target = pose.target;
        camera_.distance = pose.distance;
        camera_.yaw = toRadians(pose.yawDegrees);
        camera_.pitch = toRadians(pose.pitchDegrees);
    };
    host.styleSelection = [this](const std::string& name, Vec3 color) {
        for (const EntityId id : selection_.ids()) {
            if (Entity* entity = scene_.find(id)) {
                entity->name = name;
                entity->color = color;
            }
        }
    };

    if (script == "solar") {
        demo_ = DemoScript::makeSolarBuild(std::move(host));
    } else if (script == "tour") {
        demo_ = DemoScript::makeTour(std::move(host));
    } else {
        throw std::runtime_error("unknown demo '" + script + "': use tour or solar");
    }
    int width = 0;
    int height = 0;
    glfwGetWindowSize(window_, &width, &height);
    recorder_ = std::make_unique<FrameRecorder>(path.string(), width, height, kRecordFps);
}

void Application::injectDemoInput() {
    if (!demo_->advance()) {
        recorder_.reset();
        demo_.reset();
        quitConfirmed_ = true;
        glfwSetWindowShouldClose(window_, GLFW_TRUE);
        return;
    }
    ImGuiIO& io = ImGui::GetIO();
    const DemoInput& input = demo_->input();
    io.AddMousePosEvent(input.mouse.x, input.mouse.y);
    for (int button = 0; button < 3; ++button) {
        io.AddMouseButtonEvent(button, input.buttons[button]);
    }
    if (input.wheel != 0.0f) {
        io.AddMouseWheelEvent(0.0f, input.wheel);
    }
    for (const auto& [key, down] : input.keyEvents) {
        io.AddKeyEvent(key, down);
    }
}

void Application::showStatus(std::string message) {
    statusMessage_ = std::move(message);
    statusUntil_ = glfwGetTime() + kStatusSeconds;
}

}  // namespace minicad
