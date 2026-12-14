#include <algorithm>
#include <cctype>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

#include "SolarApp.hpp"

namespace {

void printUsage() {
    std::puts(
        "usage: minicad_solar [--date YYYY-MM-DD] [--speed DAYS] [--focus NAME] [--tour]\n"
        "                     [--screenshot out.bmp] [--record out.mp4] [--textures DIR]\n"
        "\n"
        "  --date YYYY-MM-DD    start on this date (today otherwise)\n"
        "  --speed DAYS         simulated days per second, negative runs backwards (default 5)\n"
        "  --focus NAME         start focused on a body: Sun, Mercury, ... Neptune\n"
        "  --tour               play the guided camera tour\n"
        "  --screenshot FILE    render a few frames, save the window as a BMP and exit\n"
        "  --record FILE        play the tour and record it with ffmpeg\n"
        "  --textures DIR       folder with the 2k_*.jpg planet textures");
}

std::filesystem::path defaultTextureDirectory(const char* program) {
    std::error_code ignored;
    const std::filesystem::path beside = std::filesystem::absolute(program, ignored).parent_path() / "textures";
    if (std::filesystem::is_directory(beside, ignored)) {
        return beside;
    }
    return MINICAD_SOLAR_TEXTURE_DIR;
}

std::optional<int> bodyNamed(std::string_view name) {
    const auto all = minicad::solar::bodies();
    for (std::size_t i = 0; i < all.size(); ++i) {
        const std::string_view candidate = all[i].name;
        if (candidate.size() == name.size() &&
            std::equal(candidate.begin(), candidate.end(), name.begin(),
                       [](char a, char b) {
                           return std::tolower(static_cast<unsigned char>(a)) ==
                                  std::tolower(static_cast<unsigned char>(b));
                       })) {
            return static_cast<int>(i);
        }
    }
    return std::nullopt;
}

}  // namespace

int main(int argc, char** argv) {
    minicad::solar::SolarOptions options;
    options.textureDirectory = defaultTextureDirectory(argv[0]);

    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        const bool hasValue = i + 1 < argc;
        if (arg == "--help" || arg == "-h") {
            printUsage();
            return 0;
        }
        if (arg == "--tour") {
            options.tour = true;
        } else if (arg == "--date" && hasValue) {
            int year = 0;
            int month = 0;
            int day = 0;
            if (std::sscanf(argv[++i], "%d-%d-%d", &year, &month, &day) != 3) {
                std::fprintf(stderr, "minicad_solar: --date expects YYYY-MM-DD\n");
                return 2;
            }
            options.julianDate = minicad::solar::julianDateFromCalendar(year, month, day, 12.0);
        } else if (arg == "--speed" && hasValue) {
            options.daysPerSecond = std::stod(argv[++i]);
        } else if (arg == "--focus" && hasValue) {
            options.focus = bodyNamed(argv[++i]);
            if (!options.focus) {
                std::fprintf(stderr, "minicad_solar: unknown body '%s'\n", argv[i]);
                return 2;
            }
        } else if (arg == "--screenshot" && hasValue) {
            options.screenshotFile = argv[++i];
        } else if (arg == "--record" && hasValue) {
            options.recordFile = argv[++i];
        } else if (arg == "--textures" && hasValue) {
            options.textureDirectory = argv[++i];
        } else {
            std::fprintf(stderr, "minicad_solar: unexpected argument '%s'\n", argv[i]);
            printUsage();
            return 2;
        }
    }

    try {
        minicad::solar::SolarApp app;
        return app.run(options);
    } catch (const std::exception& error) {
        std::fprintf(stderr, "minicad_solar: fatal error: %s\n", error.what());
        return 1;
    }
}
