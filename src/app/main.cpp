#include <algorithm>
#include <cctype>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <string>
#include <string_view>

#include "minicad/io/Dxf.hpp"
#include "minicad/io/MeshExport.hpp"
#include "minicad/io/SceneSerializer.hpp"
#include "ui/Application.hpp"

namespace {

std::string lowerExtension(const std::filesystem::path& path) {
    std::string extension = path.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return extension;
}

int convert(const std::filesystem::path& input, const std::filesystem::path& output) {
    minicad::Scene scene;
    if (minicad::hasDxfExtension(input)) {
        minicad::DxfImportResult imported = minicad::importDxf(input);
        std::printf("%s\n", imported.report.summary(imported.entities.size()).c_str());
        for (const std::string& warning : imported.report.warnings) {
            std::fprintf(stderr, "warning: %s\n", warning.c_str());
        }
        for (minicad::Entity& entity : imported.entities) {
            scene.add(std::move(entity));
        }
    } else {
        scene = minicad::loadScene(input);
    }

    const std::string extension = lowerExtension(output);
    if (extension == minicad::kDxfExtension) {
        minicad::exportDxf(output, scene);
    } else if (extension == ".obj") {
        minicad::exportScene(output, scene, minicad::ExportFormat::Obj);
    } else if (extension == ".stl") {
        minicad::exportScene(output, scene, minicad::ExportFormat::Stl);
    } else if (extension == minicad::kSceneExtension) {
        minicad::saveScene(output, scene);
    } else {
        std::fprintf(stderr, "minicad: cannot write '%s': use .minicad, .dxf, .obj or .stl\n", output.string().c_str());
        return 2;
    }
    std::printf("Wrote %zu objects to %s\n", scene.size(), output.string().c_str());
    return 0;
}

std::filesystem::path defaultTextureDirectory(const char* program) {
    std::error_code ignored;
    const std::filesystem::path beside = std::filesystem::absolute(program, ignored).parent_path() / "textures";
    if (std::filesystem::is_directory(beside, ignored)) {
        return beside;
    }
    return MINICAD_TEXTURE_DIR;
}

void printUsage() {
    std::puts(
        "usage: minicad [scene.minicad | drawing.dxf] [--screenshot out.bmp] [--select NAME] [--record demo.mp4]\n"
        "               [--demo tour|solar] [--textures DIR]\n"
        "       minicad --convert INPUT OUTPUT\n"
        "\n"
        "  scene.minicad        open a saved scene (the sample scene loads otherwise)\n"
        "  drawing.dxf          open an AutoCAD DXF drawing\n"
        "  --convert IN OUT     convert without opening a window; IN is .minicad or .dxf,\n"
        "                       OUT is .minicad, .dxf, .obj or .stl\n"
        "  --screenshot FILE    render a few frames, save the window as a BMP and exit\n"
        "  --select NAME        select the object called NAME on startup\n"
        "  --record FILE        play the scripted feature tour and record it with ffmpeg\n"
        "  --demo NAME          script to record: tour (default) or solar, which builds the planets\n"
        "  --textures DIR       folder the Texture list reads images from");
}

}  // namespace

int main(int argc, char** argv) {
    minicad::LaunchOptions options;

    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        const bool hasValue = i + 1 < argc;
        if (arg == "--help" || arg == "-h") {
            printUsage();
            return 0;
        }
        if (arg == "--convert") {
            if (i + 2 >= argc) {
                printUsage();
                return 2;
            }
            try {
                return convert(argv[i + 1], argv[i + 2]);
            } catch (const std::exception& error) {
                std::fprintf(stderr, "minicad: %s\n", error.what());
                return 1;
            }
        }
        if (arg == "--screenshot" && hasValue) {
            options.screenshotFile = argv[++i];
        } else if (arg == "--record" && hasValue) {
            options.recordFile = argv[++i];
        } else if (arg == "--demo" && hasValue) {
            options.recordScript = argv[++i];
        } else if (arg == "--textures" && hasValue) {
            options.textureDirectory = argv[++i];
        } else if (arg == "--select" && hasValue) {
            options.selectName = argv[++i];
        } else if (!arg.starts_with("--") && !options.sceneFile) {
            options.sceneFile = argv[i];
        } else {
            std::fprintf(stderr, "minicad: unexpected argument '%s'\n", argv[i]);
            printUsage();
            return 2;
        }
    }

    if (options.textureDirectory.empty()) {
        options.textureDirectory = defaultTextureDirectory(argv[0]);
    }

    try {
        minicad::Application app;
        return app.run(options);
    } catch (const std::exception& error) {
        std::fprintf(stderr, "minicad: fatal error: %s\n", error.what());
        return 1;
    }
}
