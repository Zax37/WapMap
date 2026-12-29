#include "tools.h"
#include "../WapMap/version.h"
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <streambuf>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace {
    // Only messages may go to the standard output, but code shared with the editor prints there too. So the output is
    // moved to another descriptor, and everything else goes to the standard error.
    class Output : public std::streambuf {
    public:
        Output() {
            std::fflush(stdout);
#ifdef _WIN32
            descriptor = _dup(1);
            _dup2(2, 1);
            _setmode(descriptor, _O_BINARY);
            _setmode(0, _O_BINARY);
#else
            descriptor = dup(1);
            dup2(2, 1);
#endif
        }

    protected:
        std::streamsize xsputn(const char *data, std::streamsize size) override {
            for (std::streamsize done = 0; done < size;) {
                const auto part = static_cast<unsigned>(std::min<std::streamsize>(size - done, 1 << 20));
#ifdef _WIN32
                const auto written = _write(descriptor, data + done, part);
#else
                const auto written = write(descriptor, data + done, part);
#endif
                if (written <= 0) return done;
                done += written;
            }
            return size;
        }

        int overflow(int c) override {
            const char byte = static_cast<char>(c);
            return c == EOF || xsputn(&byte, 1) == 1 ? 0 : EOF;
        }

    private:
        int descriptor;
    };

    std::string ToText(const std::filesystem::path &path) {
        const auto text = path.generic_u8string();
        return {text.begin(), text.end()};
    }

    std::filesystem::path GetProgramDirectory(const char *name) {
#ifdef _WIN32
        wchar_t path[MAX_PATH * 4];
        const DWORD length = GetModuleFileNameW(nullptr, path, static_cast<DWORD>(std::size(path)));
        if (length && length < std::size(path)) return std::filesystem::path(path).parent_path();
#else
        std::error_code error;
        const auto path = std::filesystem::read_symlink("/proc/self/exe", error);
        if (!error) return path.parent_path();
#endif
        std::error_code ignored;
        return std::filesystem::absolute(name, ignored).parent_path();
    }

    std::string FindSettings(const std::filesystem::path &data) {
#ifdef _WIN32
        return ToText(data / "settings.cfg");
#else
        const char *config = std::getenv("XDG_CONFIG_HOME"), *home = std::getenv("HOME");
        return ToText((config && *config == '/' ? std::filesystem::path(config) : std::filesystem::path(home ? home : "/") / ".config") / "wapmap" / "settings.cfg");
#endif
    }

    int ShowHelp(int code) {
        std::cerr << PRODUCT_NAME " " APP_VERSION " as a server of the Model Context Protocol, for AI agents.\n"
                     "It isn't used by hand: an agent starts it and talks to it over the standard input and output.\n\n"
                     "  --data DIRECTORY     where games, lang and brush are; next to the program by default\n"
                     "  --settings FILE      settings.cfg of the editor, with directories of the games\n"
                     "  --game ID=DIRECTORY  directory of a game, for example claw=C:\\Games\\Claw; can be repeated\n"
                     "  --version, --help\n";
        return code;
    }
}

int main(int argc, char **argv) {
#ifdef _WIN32
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
#endif
    Mcp::Workspace::Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string option = argv[i];
        if (option == "--version") {
            std::cout << APP_VERSION << std::endl;
            return 0;
        }
        if (option == "--help" || i + 1 >= argc) return ShowHelp(option == "--help" ? 0 : 1);
        const std::string value = argv[++i];
        const size_t equals = value.find('=');
        if (option == "--data") options.dataDirectory = value;
        else if (option == "--settings") options.settingsFile = value;
        else if (option == "--game" && equals != std::string::npos) options.gamePaths[value.substr(0, equals)] = value.substr(equals + 1);
        else return ShowHelp(1);
    }

    std::filesystem::path data = options.dataDirectory;
    if (options.dataDirectory.empty()) data = GetProgramDirectory(argv[0]);
    if (std::error_code error; !std::filesystem::is_directory(data / "games", error)) {
        std::cerr << "There is no directory \"games\" in " << ToText(data) << ". It comes with the editor; use --data to tell where it is.\n";
        return 1;
    }
    options.dataDirectory = ToText(data);
    if (options.settingsFile.empty()) options.settingsFile = FindSettings(data);

    Output buffer;
    std::ostream output(&buffer);
    Mcp::Workspace workspace(options);
    Mcp::Server server("wapmap", PRODUCT_NAME, APP_VERSION, Mcp::instructions);
    Mcp::AddMapTools(server, workspace);
    Mcp::AddViewTools(server, workspace);
    Mcp::AddObjectTools(server, workspace);
    Mcp::AddTileTools(server, workspace);
    server.Run(std::cin, output);
    return 0;
}
