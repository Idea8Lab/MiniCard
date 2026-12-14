#include <cstdio>
#include <exception>
#include <string_view>

#include "ui/Application.hpp"

namespace {

void printUsage() {
    std::puts(
        "usage: minicad [scene.minicad] [--screenshot out.bmp] [--select NAME] [--record demo.mp4]\n"
        "\n"
        "  scene.minicad        open a saved scene (the sample scene loads otherwise)\n"
        "  --screenshot FILE    render a few frames, save the window as a BMP and exit\n"
        "  --select NAME        select the object called NAME on startup\n"
        "  --record FILE        play the scripted feature tour and record it with ffmpeg");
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
        if (arg == "--screenshot" && hasValue) {
            options.screenshotFile = argv[++i];
        } else if (arg == "--record" && hasValue) {
            options.recordFile = argv[++i];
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

    try {
        minicad::Application app;
        return app.run(options);
    } catch (const std::exception& error) {
        std::fprintf(stderr, "minicad: fatal error: %s\n", error.what());
        return 1;
    }
}
