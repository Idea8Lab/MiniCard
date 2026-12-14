#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "minicad/edit/CommandStack.hpp"
#include "minicad/edit/WorkPlane.hpp"
#include "minicad/io/Dxf.hpp"
#include "minicad/io/MeshExport.hpp"
#include "minicad/scene/Scene.hpp"
#include "minicad/scene/Selection.hpp"
#include "minicad/tools/Tool.hpp"
#include "minicad/view/OrbitCamera.hpp"
#include "render/Renderer.hpp"
#include "ui/Demo.hpp"

struct GLFWwindow;

namespace minicad {

struct LaunchOptions {
    std::optional<std::filesystem::path> sceneFile;
    std::optional<std::filesystem::path> screenshotFile;
    std::optional<std::string> selectName;
    std::optional<std::filesystem::path> recordFile;
    std::string recordScript = "tour";
    std::filesystem::path textureDirectory;
};

class Application {
public:
    Application();
    ~Application();

    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    int run(const LaunchOptions& options);

private:
    enum class FileDialog { None, Open, SaveAs, ImportDxf, ExportObj, ExportStl, ExportDxf };
    enum class PendingAction { None, NewScene, OpenFile, LoadSample, Quit };

    struct MeshStats {
        EntityId id = kNoEntity;
        std::uint64_t revision = 0;
        Transform transform;
        std::size_t triangles = 0;
        float area = 0.0f;
        float volume = 0.0f;
        bool closed = false;
    };

    bool initWindow(bool recording);
    void initImGui(bool installCallbacks);
    void startRecording(const std::filesystem::path& path, const std::string& script);
    void injectDemoInput();
    void drawDemoOverlay();
    void shutdown();
    void frame();

    ToolContext toolContext();
    void computeViewport();
    void handleViewportInput();
    void handleShortcuts();
    void updateTitle();

    void setTool(ToolKind kind);
    void undo();
    void redo();
    void deleteSelection();
    void duplicateSelection();
    void selectAll();
    void frameSelection();
    void setStandardView(StandardView view);

    void requestAction(PendingAction action);
    void performAction(PendingAction action);
    void openFileDialog(FileDialog dialog);
    void confirmFileDialog();
    void newScene();
    void loadSample();
    void openFile(const std::filesystem::path& path);
    void saveFile(std::filesystem::path path);
    void save();
    void exportFile(const std::filesystem::path& path, ExportFormat format);
    void importDxfFile(const std::filesystem::path& path);
    void exportDxfFile(const std::filesystem::path& path);
    std::vector<Entity> takeImportedEntities(DxfImportResult imported);
    void showError(std::string message);
    void showStatus(std::string message);

    void drawUi();
    void drawMenuBar();
    void drawToolPanel();
    void drawOutliner();
    void drawPropertiesPanel();
    void drawEntityProperties(Entity& entity);
    void drawShapeProperties(Entity& entity);
    void drawTextureCombo(Entity& entity);
    void refreshTextureFiles();
    void drawMeshStats(const Entity& entity);
    void drawStatusBar();
    void drawAxisTriad();
    void drawModals();
    void beginPropertyEdits();
    void commitPropertyEdits();

    GLFWwindow* window_ = nullptr;
    bool imguiReady_ = false;
    float uiScale_ = 1.0f;

    Scene scene_;
    CommandStack history_;
    Selection selection_;
    OrbitCamera camera_;
    WorkPlane workPlane_;
    RenderSettings renderSettings_;
    std::unique_ptr<Renderer> renderer_;
    std::unique_ptr<Tool> tool_;
    Overlay overlay_;

    ViewportRect viewport_;
    bool navigating_ = false;
    int navButton_ = -1;
    bool navMoved_ = false;
    Vec2 navPress_;
    bool leftDown_ = false;
    std::optional<Vec3> cursorWorld_;

    std::filesystem::path currentFile_;
    std::string windowTitle_;
    bool quitConfirmed_ = false;

    std::optional<Entity> editBaseline_;
    std::optional<MeshStats> stats_;

    FileDialog fileDialog_ = FileDialog::None;
    bool openFileDialogPopup_ = false;
    std::string pathInput_;
    PendingAction pendingAction_ = PendingAction::None;
    bool openDiscardPopup_ = false;
    std::string errorMessage_;
    bool openErrorPopup_ = false;
    bool showControls_ = false;

    std::string statusMessage_;
    double statusUntil_ = 0.0;
    float frameMs_ = 0.0f;

    std::optional<std::filesystem::path> screenshotFile_;
    int frameCount_ = 0;

    std::unique_ptr<DemoScript> demo_;
    std::unique_ptr<FrameRecorder> recorder_;
    std::array<Vec2, 7> toolButtonCenters_{};

    std::filesystem::path textureDirectory_;
    std::vector<std::string> textureFiles_;
    Vec2 textureComboCenter_;
    std::map<std::string, Vec2> textureItemCenters_;
};

}  // namespace minicad
