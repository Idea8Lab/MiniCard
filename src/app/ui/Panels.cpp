#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>

#include "ui/Application.hpp"

namespace minicad {

namespace {

constexpr ImGuiWindowFlags kPanelFlags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                                         ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings |
                                         ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoBringToFrontOnFocus;
constexpr ImGuiSliderFlags kClamp = ImGuiSliderFlags_AlwaysClamp;

struct ToolButton {
    ToolKind kind;
    const char* label;
    const char* shortcut;
};

constexpr std::array<ToolButton, 7> kToolButtons{{
    {ToolKind::Select, "Select / Move", "Q"},
    {ToolKind::Polyline, "Polyline", "L"},
    {ToolKind::Box, "Box", "B"},
    {ToolKind::Sphere, "Sphere", "S"},
    {ToolKind::Cylinder, "Cylinder", "C"},
    {ToolKind::Cone, "Cone", "O"},
    {ToolKind::Torus, "Torus", "T"},
}};

struct ControlHelp {
    const char* input;
    const char* action;
};

constexpr std::array<ControlHelp, 17> kControls{{
    {"Left click", "Use the active tool"},
    {"Right drag / Middle drag / Alt+Left drag", "Orbit"},
    {"Shift + orbit drag", "Pan"},
    {"Scroll", "Zoom"},
    {"Right click", "Finish polyline"},
    {"Enter", "Finish polyline"},
    {"Esc", "Cancel tool, then deselect"},
    {"Delete / Backspace", "Delete selection"},
    {"Ctrl+Z / Ctrl+Shift+Z", "Undo / Redo"},
    {"Ctrl+D", "Duplicate selection"},
    {"Ctrl+A", "Select all"},
    {"Q L B S C O T", "Select, Polyline, Box, Sphere, Cylinder, Cone, Torus"},
    {"F", "Frame selection (or whole scene)"},
    {"7 / 1 / 3 / 0", "Top / Front / Right / Isometric view"},
    {"P", "Toggle perspective / orthographic"},
    {"G", "Toggle grid snapping"},
    {"W", "Toggle wireframe"},
}};

ImU32 toColor(Vec4 c) { return ImGui::ColorConvertFloat4ToU32(ImVec4(c.x, c.y, c.z, c.w)); }

void statRow(const char* label, const char* value) {
    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    ImGui::TextDisabled("%s", label);
    ImGui::TableSetColumnIndex(1);
    ImGui::TextUnformatted(value);
}

}  // namespace

void Application::drawUi() {
    drawMenuBar();
    drawToolPanel();
    drawPropertiesPanel();
    drawStatusBar();
    drawAxisTriad();
    drawModals();
    if (demo_) {
        drawDemoOverlay();
    }
}

void Application::drawMenuBar() {
    if (!ImGui::BeginMainMenuBar()) {
        return;
    }

    if (ImGui::BeginMenu("File")) {
        if (ImGui::MenuItem("New", "Ctrl+N")) {
            requestAction(PendingAction::NewScene);
        }
        if (ImGui::MenuItem("Open...", "Ctrl+O")) {
            requestAction(PendingAction::OpenFile);
        }
        if (ImGui::MenuItem("Save", "Ctrl+S")) {
            save();
        }
        if (ImGui::MenuItem("Save As...", "Ctrl+Shift+S")) {
            openFileDialog(FileDialog::SaveAs);
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Import AutoCAD DXF...")) {
            openFileDialog(FileDialog::ImportDxf);
        }
        if (ImGui::BeginMenu("Export")) {
            if (ImGui::MenuItem("AutoCAD DXF (R12)...")) {
                openFileDialog(FileDialog::ExportDxf);
            }
            if (ImGui::MenuItem("Wavefront OBJ...")) {
                openFileDialog(FileDialog::ExportObj);
            }
            if (ImGui::MenuItem("Binary STL...")) {
                openFileDialog(FileDialog::ExportStl);
            }
            ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Load Sample Scene")) {
            requestAction(PendingAction::LoadSample);
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Quit")) {
            glfwSetWindowShouldClose(window_, GLFW_TRUE);
        }
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Edit")) {
        const std::string undoText = history_.canUndo() ? "Undo " + history_.undoLabel() : "Undo";
        const std::string redoText = history_.canRedo() ? "Redo " + history_.redoLabel() : "Redo";
        if (ImGui::MenuItem(undoText.c_str(), "Ctrl+Z", false, history_.canUndo())) {
            undo();
        }
        if (ImGui::MenuItem(redoText.c_str(), "Ctrl+Shift+Z", false, history_.canRedo())) {
            redo();
        }
        ImGui::Separator();
        const bool hasSelection = !selection_.empty();
        if (ImGui::MenuItem("Duplicate", "Ctrl+D", false, hasSelection)) {
            duplicateSelection();
        }
        if (ImGui::MenuItem("Delete", "Del", false, hasSelection)) {
            deleteSelection();
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Select All", "Ctrl+A")) {
            selectAll();
        }
        if (ImGui::MenuItem("Deselect", "Esc", false, hasSelection)) {
            selection_.clear();
        }
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("View")) {
        if (ImGui::MenuItem("Top", "7")) {
            setStandardView(StandardView::Top);
        }
        if (ImGui::MenuItem("Front", "1")) {
            setStandardView(StandardView::Front);
        }
        if (ImGui::MenuItem("Right", "3")) {
            setStandardView(StandardView::Right);
        }
        if (ImGui::MenuItem("Isometric", "0")) {
            setStandardView(StandardView::Iso);
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Frame Selection", "F")) {
            frameSelection();
        }
        ImGui::Separator();
        bool ortho = camera_.projection == Projection::Orthographic;
        if (ImGui::MenuItem("Orthographic", "P", &ortho)) {
            camera_.projection = ortho ? Projection::Orthographic : Projection::Perspective;
        }
        ImGui::MenuItem("Wireframe", "W", &renderSettings_.wireframe);
        ImGui::MenuItem("Grid", nullptr, &renderSettings_.showGrid);
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Help")) {
        ImGui::MenuItem("Controls", nullptr, &showControls_);
        ImGui::EndMenu();
    }

    ImGui::EndMainMenuBar();
}

void Application::drawToolPanel() {
    ImGui::SetNextWindowPos(ImVec2(0.0f, viewport_.y));
    ImGui::SetNextWindowSize(ImVec2(viewport_.x, viewport_.height));
    ImGui::Begin("##tools", nullptr, kPanelFlags);

    ImGui::SeparatorText("Draw");
    if (ImGui::BeginTable("##toolTable", 2, ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn("tool", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("key", ImGuiTableColumnFlags_WidthFixed);
        for (const ToolButton& button : kToolButtons) {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            const bool active = tool_->kind() == button.kind;
            if (ImGui::Selectable(button.label, active, ImGuiSelectableFlags_SpanAllColumns)) {
                setTool(button.kind);
            }
            const ImVec2 min = ImGui::GetItemRectMin();
            const ImVec2 max = ImGui::GetItemRectMax();
            toolButtonCenters_[static_cast<std::size_t>(button.kind)] = {min.x + 40.0f * uiScale_, (min.y + max.y) * 0.5f};
            ImGui::TableSetColumnIndex(1);
            ImGui::TextDisabled("%s", button.shortcut);
        }
        ImGui::EndTable();
    }

    ImGui::SeparatorText("Snapping");
    ImGui::Checkbox("Snap to grid", &workPlane_.snapToGrid);
    ImGui::DragFloat("Grid step", &workPlane_.gridStep, 0.01f, 0.01f, 100.0f, "%.3f", kClamp);
    ImGui::DragFloat("Work plane Z", &workPlane_.elevation, 0.05f, -1000.0f, 1000.0f, "%.3f", kClamp);

    ImGui::SeparatorText("View");
    const float buttonWidth = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x * 3.0f) / 4.0f;
    const std::array<std::pair<const char*, StandardView>, 4> views{{
        {"Top", StandardView::Top},
        {"Front", StandardView::Front},
        {"Right", StandardView::Right},
        {"Iso", StandardView::Iso},
    }};
    for (std::size_t i = 0; i < views.size(); ++i) {
        if (i > 0) {
            ImGui::SameLine();
        }
        if (ImGui::Button(views[i].first, ImVec2(buttonWidth, 0.0f))) {
            setStandardView(views[i].second);
        }
    }
    if (ImGui::Button("Frame selection", ImVec2(-FLT_MIN, 0.0f))) {
        frameSelection();
    }
    bool ortho = camera_.projection == Projection::Orthographic;
    if (ImGui::Checkbox("Orthographic", &ortho)) {
        camera_.projection = ortho ? Projection::Orthographic : Projection::Perspective;
    }
    ImGui::Checkbox("Wireframe", &renderSettings_.wireframe);
    ImGui::Checkbox("Show grid", &renderSettings_.showGrid);

    ImGui::SeparatorText("Scene");
    drawOutliner();

    ImGui::End();
}

void Application::drawOutliner() {
    ImGui::BeginChild("##outliner", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders);
    if (scene_.empty()) {
        ImGui::TextWrapped("The scene is empty. Pick a tool and click in the viewport.");
    }

    const ImGuiIO& io = ImGui::GetIO();
    for (const Entity& listed : scene_.entities()) {
        const EntityId id = listed.id;
        ImGui::PushID(static_cast<int>(id));

        bool visible = listed.visible;
        if (ImGui::Checkbox("##visible", &visible)) {
            Entity before = listed;
            Entity* target = scene_.find(id);
            target->visible = visible;
            history_.record(std::make_unique<ReplaceEntityCommand>(
                std::move(before), *target, (visible ? "Show " : "Hide ") + target->name));
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Toggle visibility");
        }
        ImGui::SameLine();

        const Entity* entity = scene_.find(id);
        const std::string label = entity->name + "##row";
        if (ImGui::Selectable(label.c_str(), selection_.contains(id))) {
            if (io.KeyShift || io.KeyCtrl || io.KeySuper) {
                selection_.toggle(id);
            } else {
                selection_.set(id);
            }
        }
        if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
            selection_.set(id);
            frameSelection();
        }
        ImGui::PopID();
    }
    ImGui::EndChild();
}

void Application::beginPropertyEdits() {
    const auto id = selection_.single();
    const Entity* entity = id ? scene_.find(*id) : nullptr;
    if (entity == nullptr) {
        editBaseline_.reset();
        return;
    }
    if (!editBaseline_ || editBaseline_->id != entity->id || !ImGui::IsAnyItemActive()) {
        editBaseline_ = *entity;
    }
}

void Application::commitPropertyEdits() {
    if (!editBaseline_) {
        return;
    }
    const Entity* entity = scene_.find(editBaseline_->id);
    if (entity == nullptr) {
        editBaseline_.reset();
        return;
    }
    if (!ImGui::IsAnyItemActive() && !entity->sameState(*editBaseline_)) {
        history_.record(std::make_unique<ReplaceEntityCommand>(*editBaseline_, *entity, "Edit " + entity->name));
        editBaseline_ = *entity;
    }
}

void Application::drawPropertiesPanel() {
    const ImGuiIO& io = ImGui::GetIO();
    const float x = viewport_.x + viewport_.width;
    ImGui::SetNextWindowPos(ImVec2(x, viewport_.y));
    ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x - x, viewport_.height));
    ImGui::Begin("##properties", nullptr, kPanelFlags);

    selection_.prune(scene_);
    if (selection_.empty()) {
        editBaseline_.reset();
        ImGui::SeparatorText("Properties");
        ImGui::TextDisabled("Nothing selected.");
        ImGui::Spacing();
        ImGui::Text("Objects: %zu", scene_.size());
        ImGui::Text("Exportable triangles: %zu", exportableTriangleCount(scene_));
        ImGui::Spacing();
        ImGui::TextWrapped("Pick a drawing tool on the left, or click an object to edit it here.");
    } else if (const auto id = selection_.single()) {
        beginPropertyEdits();
        if (Entity* entity = scene_.find(*id)) {
            drawEntityProperties(*entity);
        }
        commitPropertyEdits();
    } else {
        editBaseline_.reset();
        ImGui::SeparatorText("Selection");
        ImGui::Text("%zu objects selected", selection_.size());
        const Aabb bounds = scene_.bounds(selection_.ids());
        const Vec3 size = bounds.size();
        ImGui::Text("Bounds: %.3f x %.3f x %.3f", static_cast<double>(size.x), static_cast<double>(size.y),
                    static_cast<double>(size.z));
        ImGui::Spacing();
        if (ImGui::Button("Duplicate", ImVec2(120.0f * uiScale_, 0.0f))) {
            duplicateSelection();
        }
        ImGui::SameLine();
        if (ImGui::Button("Delete", ImVec2(120.0f * uiScale_, 0.0f))) {
            deleteSelection();
        }
    }

    ImGui::End();
}

void Application::drawEntityProperties(Entity& entity) {
    ImGui::SeparatorText(std::string(shapeKindName(entity.shape())).c_str());
    ImGui::InputText("Name", &entity.name);
    ImGui::Checkbox("Visible", &entity.visible);
    ImGui::ColorEdit3("Color", &entity.color.x);
    if (isSolid(entity.shape())) {
        drawTextureCombo(entity);
    }

    ImGui::SeparatorText("Transform");
    ImGui::DragFloat3("Position", &entity.transform.position.x, 0.02f, 0.0f, 0.0f, "%.3f");
    ImGui::DragFloat3("Rotation", &entity.transform.rotationDegrees.x, 0.5f, -360.0f, 360.0f, "%.1f", kClamp);
    ImGui::DragFloat3("Scale", &entity.transform.scale.x, 0.01f, 0.001f, 1000.0f, "%.3f", kClamp);
    if (ImGui::Button("Reset rotation & scale")) {
        entity.transform.rotationDegrees = {};
        entity.transform.scale = {1.0f, 1.0f, 1.0f};
    }

    ImGui::SeparatorText("Shape");
    drawShapeProperties(entity);

    ImGui::SeparatorText("Measurements");
    drawMeshStats(entity);
}

void Application::refreshTextureFiles() {
    textureFiles_.clear();
    std::error_code error;
    for (const auto& item : std::filesystem::directory_iterator(textureDirectory_, error)) {
        std::string extension = item.path().extension().string();
        std::transform(extension.begin(), extension.end(), extension.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (item.is_regular_file(error) && (extension == ".jpg" || extension == ".jpeg" || extension == ".png")) {
            textureFiles_.push_back(item.path().filename().string());
        }
    }
    std::sort(textureFiles_.begin(), textureFiles_.end());
}

void Application::drawTextureCombo(Entity& entity) {
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    textureComboCenter_ = {corner.x + ImGui::CalcItemWidth() * 0.5f, corner.y + ImGui::GetFrameHeight() * 0.5f};
    const char* preview = entity.texture.empty() ? "None" : entity.texture.c_str();
    if (!ImGui::BeginCombo("Texture", preview, ImGuiComboFlags_HeightLarge)) {
        textureItemCenters_.clear();
        return;
    }
    if (ImGui::IsWindowAppearing()) {
        refreshTextureFiles();
    }
    if (ImGui::Selectable("None", entity.texture.empty())) {
        entity.texture.clear();
    }
    for (const std::string& file : textureFiles_) {
        if (ImGui::Selectable(file.c_str(), entity.texture == file)) {
            entity.texture = file;
        }
        const ImVec2 min = ImGui::GetItemRectMin();
        const ImVec2 max = ImGui::GetItemRectMax();
        textureItemCenters_[file] = {min.x + 60.0f * uiScale_, (min.y + max.y) * 0.5f};
    }
    if (textureFiles_.empty()) {
        ImGui::TextDisabled("No images in %s", textureDirectory_.string().c_str());
    }
    ImGui::EndCombo();
}

void Application::drawShapeProperties(Entity& entity) {
    Shape shape = entity.shape();
    const bool changed = std::visit(
        Overloaded{
            [](BoxShape& s) {
                return ImGui::DragFloat3("Size", &s.size.x, 0.02f, 0.001f, 10000.0f, "%.3f", kClamp);
            },
            [](SphereShape& s) {
                bool c = ImGui::DragFloat("Radius", &s.radius, 0.01f, 0.001f, 10000.0f, "%.3f", kClamp);
                c |= ImGui::SliderInt("Segments", &s.segments, 3, 256, "%d", kClamp);
                c |= ImGui::SliderInt("Rings", &s.rings, 3, 128, "%d", kClamp);
                return c;
            },
            [](CylinderShape& s) {
                bool c = ImGui::DragFloat("Radius", &s.radius, 0.01f, 0.001f, 10000.0f, "%.3f", kClamp);
                c |= ImGui::DragFloat("Height", &s.height, 0.01f, 0.001f, 10000.0f, "%.3f", kClamp);
                c |= ImGui::SliderInt("Segments", &s.segments, 3, 256, "%d", kClamp);
                return c;
            },
            [](ConeShape& s) {
                bool c = ImGui::DragFloat("Radius", &s.radius, 0.01f, 0.001f, 10000.0f, "%.3f", kClamp);
                c |= ImGui::DragFloat("Height", &s.height, 0.01f, 0.001f, 10000.0f, "%.3f", kClamp);
                c |= ImGui::SliderInt("Segments", &s.segments, 3, 256, "%d", kClamp);
                return c;
            },
            [](TorusShape& s) {
                bool c = ImGui::DragFloat("Ring radius", &s.majorRadius, 0.01f, 0.001f, 10000.0f, "%.3f", kClamp);
                c |= ImGui::DragFloat("Tube radius", &s.minorRadius, 0.005f, 0.001f, 10000.0f, "%.3f", kClamp);
                c |= ImGui::SliderInt("Segments", &s.segments, 3, 256, "%d", kClamp);
                c |= ImGui::SliderInt("Sides", &s.sides, 3, 128, "%d", kClamp);
                return c;
            },
            [](PolylineShape& s) {
                bool c = ImGui::Checkbox("Closed", &s.closed);
                ImGui::TextDisabled("Points (local coordinates)");
                const float rowHeight = ImGui::GetFrameHeightWithSpacing();
                const float height = std::min(static_cast<float>(s.points.size()), 8.0f) * rowHeight + 8.0f;
                ImGui::BeginChild("##points", ImVec2(0.0f, height), ImGuiChildFlags_Borders);
                for (std::size_t i = 0; i < s.points.size(); ++i) {
                    ImGui::PushID(static_cast<int>(i));
                    const std::string label = "P" + std::to_string(i + 1);
                    c |= ImGui::DragFloat3(label.c_str(), &s.points[i].x, 0.02f, 0.0f, 0.0f, "%.3f");
                    ImGui::PopID();
                }
                ImGui::EndChild();
                return c;
            },
            [](MeshShape& s) {
                ImGui::Text("Imported mesh: %zu vertices, %zu triangles", s.positions.size(), s.indices.size() / 3);
                ImGui::TextDisabled("Edit it with the transform above");
                return false;
            },
        },
        shape);

    if (changed) {
        entity.setShape(std::move(shape));
    }
}

void Application::drawMeshStats(const Entity& entity) {
    char buffer[96];
    if (!ImGui::BeginTable("##stats", 2, ImGuiTableFlags_SizingStretchProp)) {
        return;
    }

    const Vec3 size = entity.worldBounds().size();
    if (const auto* polyline = std::get_if<PolylineShape>(&entity.shape())) {
        std::snprintf(buffer, sizeof(buffer), "%zu", polyline->points.size());
        statRow("Points", buffer);
        std::snprintf(buffer, sizeof(buffer), "%.4f",
                      static_cast<double>(polylineLength(entity.worldPolylinePoints(), polyline->closed)));
        statRow("Length", buffer);
    } else {
        if (!stats_ || stats_->id != entity.id || stats_->revision != entity.revision() ||
            !(stats_->transform == entity.transform)) {
            const Mesh world = entity.mesh().transformed(entity.transform.matrix());
            stats_ = MeshStats{entity.id,           entity.revision(),  entity.transform, world.triangleCount(),
                               world.surfaceArea(), world.volume(),     world.isClosed()};
        }
        std::snprintf(buffer, sizeof(buffer), "%zu", stats_->triangles);
        statRow("Triangles", buffer);
        std::snprintf(buffer, sizeof(buffer), "%.4f", static_cast<double>(stats_->area));
        statRow("Surface area", buffer);
        std::snprintf(buffer, sizeof(buffer), "%.4f", static_cast<double>(stats_->volume));
        statRow("Volume", buffer);
        statRow("Watertight", stats_->closed ? "yes" : "no");
    }
    std::snprintf(buffer, sizeof(buffer), "%.3f x %.3f x %.3f", static_cast<double>(size.x),
                  static_cast<double>(size.y), static_cast<double>(size.z));
    statRow("World size", buffer);
    ImGui::EndTable();
}

void Application::drawStatusBar() {
    const ImGuiIO& io = ImGui::GetIO();
    const float top = viewport_.y + viewport_.height;
    ImGui::SetNextWindowPos(ImVec2(0.0f, top));
    ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x, io.DisplaySize.y - top));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f * uiScale_, 3.0f * uiScale_));
    ImGui::Begin("##status", nullptr, kPanelFlags | ImGuiWindowFlags_NoScrollbar);

    const bool showMessage = !statusMessage_.empty() && glfwGetTime() < statusUntil_;
    if (showMessage) {
        ImGui::TextColored(ImVec4(0.55f, 0.85f, 0.55f, 1.0f), "%s", statusMessage_.c_str());
    } else {
        ImGui::TextUnformatted(tool_->hint().c_str());
    }

    char right[160];
    if (cursorWorld_) {
        std::snprintf(right, sizeof(right), "X %.3f   Y %.3f   Z %.3f     %zu objects     %.1f ms",
                      static_cast<double>(cursorWorld_->x), static_cast<double>(cursorWorld_->y),
                      static_cast<double>(cursorWorld_->z), scene_.size(), static_cast<double>(frameMs_));
    } else {
        std::snprintf(right, sizeof(right), "%zu objects     %.1f ms", scene_.size(), static_cast<double>(frameMs_));
    }
    const float width = ImGui::CalcTextSize(right).x;
    ImGui::SameLine(std::max(ImGui::GetCursorPosX() + 20.0f, io.DisplaySize.x - width - 12.0f * uiScale_));
    ImGui::TextDisabled("%s", right);

    ImGui::End();
    ImGui::PopStyleVar();
}

void Application::drawAxisTriad() {
    struct AxisMark {
        Vec3 direction;
        Vec4 color;
        const char* label;
        float depth = 0.0f;
        ImVec2 tip;
    };

    const float radius = 34.0f * uiScale_;
    const ImVec2 center(viewport_.x + 56.0f * uiScale_, viewport_.y + viewport_.height - 56.0f * uiScale_);
    const Vec3 right = camera_.right();
    const Vec3 up = camera_.up();
    const Vec3 forward = camera_.forward();

    std::array<AxisMark, 3> axes{{
        {{1, 0, 0}, colors::kAxisX, "X", 0.0f, {}},
        {{0, 1, 0}, colors::kAxisY, "Y", 0.0f, {}},
        {{0, 0, 1}, colors::kAxisZ, "Z", 0.0f, {}},
    }};
    for (AxisMark& axis : axes) {
        axis.depth = dot(axis.direction, forward);
        axis.tip = ImVec2(center.x + dot(axis.direction, right) * radius, center.y - dot(axis.direction, up) * radius);
    }
    std::sort(axes.begin(), axes.end(), [](const AxisMark& a, const AxisMark& b) { return a.depth > b.depth; });

    ImDrawList* draw = ImGui::GetBackgroundDrawList();
    draw->AddCircleFilled(center, radius + 16.0f * uiScale_, IM_COL32(0, 0, 0, 70));
    for (const AxisMark& axis : axes) {
        const ImU32 color = toColor(axis.color);
        draw->AddLine(center, axis.tip, color, 2.0f * uiScale_);
        draw->AddCircleFilled(axis.tip, 8.0f * uiScale_, color);
        const ImVec2 textSize = ImGui::CalcTextSize(axis.label);
        draw->AddText(ImVec2(axis.tip.x - textSize.x * 0.5f, axis.tip.y - textSize.y * 0.5f), IM_COL32(20, 20, 24, 255),
                      axis.label);
    }
}

void Application::drawModals() {
    const char* dialogTitle = "File";
    switch (fileDialog_) {
        case FileDialog::Open:
            dialogTitle = "Open Scene (.minicad or .dxf)";
            break;
        case FileDialog::SaveAs:
            dialogTitle = "Save Scene As";
            break;
        case FileDialog::ExportObj:
            dialogTitle = "Export Wavefront OBJ";
            break;
        case FileDialog::ExportStl:
            dialogTitle = "Export Binary STL";
            break;
        case FileDialog::ImportDxf:
            dialogTitle = "Import AutoCAD DXF";
            break;
        case FileDialog::ExportDxf:
            dialogTitle = "Export AutoCAD DXF";
            break;
        case FileDialog::None:
            break;
    }
    const std::string popupId = std::string(dialogTitle) + "###fileDialog";

    if (openFileDialogPopup_) {
        ImGui::OpenPopup(popupId.c_str());
        openFileDialogPopup_ = false;
    }
    if (ImGui::BeginPopupModal(popupId.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted("File path");
        ImGui::SetNextItemWidth(520.0f * uiScale_);
        if (ImGui::IsWindowAppearing()) {
            ImGui::SetKeyboardFocusHere();
        }
        const bool submitted = ImGui::InputText("##path", &pathInput_, ImGuiInputTextFlags_EnterReturnsTrue);
        std::error_code ignored;
        ImGui::TextDisabled("Relative paths start in %s", std::filesystem::current_path(ignored).string().c_str());
        ImGui::Spacing();
        if (ImGui::Button("OK", ImVec2(110.0f * uiScale_, 0.0f)) || submitted) {
            ImGui::CloseCurrentPopup();
            confirmFileDialog();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(110.0f * uiScale_, 0.0f)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            ImGui::CloseCurrentPopup();
            fileDialog_ = FileDialog::None;
        }
        ImGui::EndPopup();
    }

    if (openDiscardPopup_) {
        ImGui::OpenPopup("Unsaved changes");
        openDiscardPopup_ = false;
    }
    if (ImGui::BeginPopupModal("Unsaved changes", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted("The current scene has unsaved changes.");
        ImGui::TextUnformatted("Discard them and continue?");
        ImGui::Spacing();
        if (ImGui::Button("Discard", ImVec2(110.0f * uiScale_, 0.0f))) {
            ImGui::CloseCurrentPopup();
            performAction(std::exchange(pendingAction_, PendingAction::None));
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(110.0f * uiScale_, 0.0f)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            ImGui::CloseCurrentPopup();
            pendingAction_ = PendingAction::None;
        }
        ImGui::EndPopup();
    }

    if (openErrorPopup_) {
        ImGui::OpenPopup("Error");
        openErrorPopup_ = false;
    }
    if (ImGui::BeginPopupModal("Error", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 36.0f);
        ImGui::TextUnformatted(errorMessage_.c_str());
        ImGui::PopTextWrapPos();
        ImGui::Spacing();
        if (ImGui::Button("OK", ImVec2(110.0f * uiScale_, 0.0f)) || ImGui::IsKeyPressed(ImGuiKey_Enter)) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    if (showControls_) {
        const ImVec2 display = ImGui::GetIO().DisplaySize;
        ImGui::SetNextWindowPos(ImVec2(display.x * 0.5f, display.y * 0.5f), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        if (ImGui::Begin("Controls", &showControls_, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse)) {
            if (ImGui::BeginTable("##controls", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit)) {
                for (const ControlHelp& control : kControls) {
                    statRow(control.input, control.action);
                }
                ImGui::EndTable();
            }
        }
        ImGui::End();
    }
}

void Application::drawDemoOverlay() {
    const DemoInput& input = demo_->input();
    ImDrawList* draw = ImGui::GetForegroundDrawList();

    if (!input.caption.empty()) {
        ImFont* font = ImGui::GetFont();
        const float size = ImGui::GetFontSize() * 1.3f;
        const ImVec2 text = font->CalcTextSizeA(size, FLT_MAX, 0.0f, input.caption.c_str());
        const ImVec2 pos(viewport_.x + (viewport_.width - text.x) * 0.5f, viewport_.y + 18.0f * uiScale_);
        const float padX = 16.0f * uiScale_;
        const float padY = 9.0f * uiScale_;
        draw->AddRectFilled(ImVec2(pos.x - padX, pos.y - padY), ImVec2(pos.x + text.x + padX, pos.y + text.y + padY),
                            IM_COL32(12, 14, 18, 215), 10.0f * uiScale_);
        draw->AddText(font, size, pos, IM_COL32(245, 246, 250, 255), input.caption.c_str());
    }

    const ImVec2 m(input.mouse.x, input.mouse.y);
    if (input.buttons[0] || input.buttons[1]) {
        const ImU32 ring = input.buttons[0] ? IM_COL32(255, 205, 60, 255) : IM_COL32(120, 190, 255, 255);
        draw->AddCircleFilled(m, 15.0f * uiScale_, (ring & 0x00FFFFFFu) | 0x50000000u);
        draw->AddCircle(m, 15.0f * uiScale_, ring, 0, 2.0f * uiScale_);
    }

    const float k = 1.25f * uiScale_;
    const auto at = [&](float x, float y) { return ImVec2(m.x + x * k, m.y + y * k); };
    const ImU32 fill = IM_COL32(255, 255, 255, 255);
    draw->AddTriangleFilled(at(0, 0), at(0, 17), at(12, 12), fill);
    const ImVec2 tail[4] = {at(4, 13), at(7, 20), at(10, 19), at(7, 12)};
    draw->AddConvexPolyFilled(tail, 4, fill);
    const ImVec2 outline[7] = {at(0, 0), at(0, 17), at(4, 13), at(7, 20), at(10, 19), at(7, 12), at(12, 12)};
    draw->AddPolyline(outline, 7, IM_COL32(0, 0, 0, 255), ImDrawFlags_Closed, 1.4f * uiScale_);
}

}  // namespace minicad
