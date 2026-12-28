#include "hge.h"
#include "../../WapMap/legacyText.h"
#include "../../WapMap/platform/platform.h"

#ifdef _WIN32
#include <Windows.h>
#endif
#include <SDL3/SDL.h>
#define SDL_MAIN_HANDLED
#include <SDL3/SDL_main.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>

HGE *hge = nullptr;

static int failures = 0;

#define CHECK(cond) \
    do { if (!(cond)) { printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

static void TestText() {
    // "Zażółć" and "Привет"
    const std::string polish = "Za\xC5\xBC\xC3\xB3\xC5\x82\xC4\x87", russian = "\xD0\x9F\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82";
    CHECK(LegacyText::FromUtf8(polish, 1250) == "Za\xBF\xF3\xB3\xE6");
    CHECK(LegacyText::ToUtf8("Za\xBF\xF3\xB3\xE6", 1250) == polish);
    CHECK(LegacyText::FromUtf8(russian, 1251) == "\xCF\xF0\xE8\xE2\xE5\xF2");
    CHECK(LegacyText::ToUtf8("\xCF\xF0\xE8\xE2\xE5\xF2", 1251) == russian);
    bool substituted = false;
    CHECK(LegacyText::FromUtf8(polish, 1250, &substituted) != polish && !substituted);
    CHECK(LegacyText::FromUtf8("a\xF0\x9F\x98\x80\xC5", 1252, &substituted) == "a??" && substituted);
    CHECK(LegacyText::FromUtf8("", 1250).empty());
    CHECK(LegacyText::IsUtf8(polish + russian) && LegacyText::IsUtf8("") && !LegacyText::IsUtf8("Za\xBF\xF3\xB3\xE6"));

    std::string text;
    for (const std::int32_t code : {0x41, 0xF3, 0x20AC, 0x1F600}) LegacyText::Append(text, code);
    CHECK(text == "A\xC3\xB3\xE2\x82\xAC\xF0\x9F\x98\x80");
    size_t position = 0;
    for (const size_t expected : {1, 3, 6, 10, 10})
        CHECK((position = LegacyText::FollowingCharacter(text, position)) == expected);
    for (const size_t expected : {6, 3, 1, 0, 0})
        CHECK((position = LegacyText::PreviousCharacter(text, position)) == expected);

    LegacyText::mapCodePage = 1250;
    CHECK(LegacyText::MapText(polish, 6) == polish);
    CHECK(!LegacyText::MapText(polish, 5) && !LegacyText::MapText(russian, 100));
    LegacyText::mapCodePage = 0;

    for (const unsigned codePage : {1250u, 1251u, 1252u}) {
        for (int c = 1; c < 256; ++c) {
            const std::string text(1, static_cast<char>(c));
            CHECK(LegacyText::FromUtf8(LegacyText::ToUtf8(text, codePage), codePage) == text);
        }
    }
}

// The paths go to the system as they are.
static void TestPaths() {
#ifdef _WIN32
    if (GetACP() != CP_UTF8) {
        puts("skipped the paths: no manifest or an old Windows");
        return;
    }
    CHECK(!Platform::FromAnsi("a\xF3").compare(0, 1, "a") && Platform::FromAnsi("a\xF3").size() > 2);
#endif
    const std::string name = "Za\xC5\xBC\xC3\xB3\xC5\x82\xC4\x87 \xD0\x9F.tmp";
    const auto path = std::filesystem::temp_directory_path() / std::filesystem::u8path(name);
    const std::string narrow = Platform::NarrowPath(path);
    CHECK(narrow.size() > name.size() && narrow.substr(narrow.size() - name.size()) == name);
    FILE *file = fopen(narrow.c_str(), "w");
    CHECK(file != nullptr);
    if (!file) return;
    fclose(file);
    CHECK(std::filesystem::exists(path) && std::filesystem::path(narrow) == path);
    std::filesystem::remove(path);
}

static void TestClipboardAndCursors() {
    CHECK(Platform::SetClipboardText("CustomLogic 12"));
    CHECK(Platform::GetClipboardText() == "CustomLogic 12");
    CHECK(Platform::SetClipboardText("Za\xC5\xBC\xC3\xB3\xC5\x82\xC4\x87 \xD0\x9F"));
    CHECK(Platform::GetClipboardText() == "Za\xC5\xBC\xC3\xB3\xC5\x82\xC4\x87 \xD0\x9F");
    CHECK(Platform::SetClipboardText(""));
    CHECK(Platform::GetClipboardText().empty());

    for (int i = 0; i < static_cast<int>(Platform::Cursor::Count); ++i) {
        SDL_ClearError();
        Platform::SetCursor(static_cast<Platform::Cursor>(i));
        CHECK(SDL_GetCursor() != nullptr);
        if (i >= static_cast<int>(Platform::Cursor::Hand)) CHECK(SDL_GetCursor() != SDL_GetDefaultCursor());
    }
}

#ifndef _WIN32
namespace fs = std::filesystem;

static std::string Read(const fs::path &path) {
    std::ifstream file(path);
    return {std::istreambuf_iterator<char>(file), {}};
}

static void Script(const fs::path &path, const std::string &content) {
    std::ofstream(path) << "#!/bin/sh\n" << content;
    fs::permissions(path, fs::perms::owner_all);
}

// SDL asks zenity for files when there is no desktop portal, so a script can answer instead of the user.
static void TestPrograms(const fs::path &dir) {
    const fs::path bin = dir / "bin", maps = dir / "my maps";
    fs::create_directories(bin);
    fs::create_directories(maps);
    setenv("PATH", (bin.string() + ":" + getenv("PATH")).c_str(), 1);
    const std::string log = (dir / "log").string();
    const auto answer = [&](const std::string &command) {
        Script(bin / "zenity", "[ \"$1\" = --version ] && { echo 4.0.0; exit 0; }\n"
                               "printf '%s\\n' \"$@\" > '" + log + "'\n" + command + "\n");
    };

    std::string error = "x";
    answer("printf '%s\\n%s\\n' '" + (maps / "a.wwd").string() + "' '" + (maps / "\xC5\x82.wwd").string() + "'");
    const auto opened = Platform::OpenFiles({{"Maps", "wwd"}, {"All", "*"}}, maps, true, &error);
    CHECK(error.empty() && opened.size() == 2);
    CHECK(opened.size() == 2 && opened[1] == maps / "\xC5\x82.wwd");
    CHECK(Read(log).find(maps.string() + "/") != std::string::npos);

    answer("exit 1");
    CHECK(Platform::OpenFiles({{"Maps", "wwd"}}, dir / "missing" / "directory", false, &error).empty() && error.empty());
    CHECK(Read(log).find("missing") == std::string::npos);
    CHECK(!Platform::SaveFile({{"Maps", "wwd"}}, {}, &error) && error.empty());

    answer("echo '" + (maps / "new").string() + "'");
    CHECK(Platform::SaveFile({{"Maps", "wwd"}, {"All", "*"}}, maps) == maps / "new.wwd");
    CHECK(Platform::SaveFile({{"JPEG", "jpg;jpeg"}}, maps / "old.jpg") == maps / "new.jpg");
    CHECK(Read(log).find((maps / "old.jpg").string()) != std::string::npos);
    CHECK(Platform::SaveFile({{"All", "*"}}, maps) == maps / "new");
    answer("echo '" + (maps / "new.txt").string() + "'");
    CHECK(Platform::SaveFile({{"Maps", "wwd"}}, maps) == maps / "new.txt");

    // clicks behind the dialog are forgotten
    SDL_Event click{};
    click.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    SDL_PushEvent(&click);
    Platform::OpenFiles({{"Maps", "wwd"}}, maps, false);
    CHECK(!SDL_HasEvent(SDL_EVENT_MOUSE_BUTTON_DOWN));

    const auto waitFor = [](const std::string &path) {
        for (int i = 0; i < 100 && (!fs::exists(path) || !fs::file_size(path)); ++i) SDL_Delay(20);
        return Read(path);
    };
    fs::remove(log);
    Script(bin / "xdg-open", "printf '%s\\n' \"$@\" > '" + log + "'\n");
    CHECK(Platform::RevealFile(maps / "100%.wwd"));
    CHECK(waitFor(log) == "file://" + dir.string() + "/my%20maps\n");

    const std::string gameLog = (dir / "game").string();
    Script(bin / "wine", "{ pwd; printf '%s\\n' \"$@\"; } > '" + gameLog + ".tmp'; mv '" + gameLog + ".tmp' '" + gameLog + "'\n");
    CHECK(Platform::RunGame(dir / "CLAW.EXE", {"CL:\"" + Platform::GamePath(maps / "a.wwd") + "\"", "-GOD"}));
    std::string windowsPath = "Z:" + (maps / "a.wwd").string();
    for (char &c : windowsPath) if (c == '/') c = '\\';
    CHECK(waitFor(gameLog) == dir.string() + "\n" + (dir / "CLAW.EXE").string() + "\nCL:" + windowsPath + "\n-GOD\n");
}
#endif

int main(int, char **) {
    SDL_SetMainReady();
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        printf("SDL: %s\n", SDL_GetError());
        return 1;
    }
    HGE instance;
    instance.window = SDL_CreateWindow("test", 64, 64, SDL_WINDOW_HIDDEN);
    hge = &instance;

    TestText();
    TestPaths();
    TestClipboardAndCursors();
    CHECK(std::filesystem::is_directory(Platform::ApplicationDirectory()));
#ifndef _WIN32
    const fs::path dir = fs::canonical(fs::temp_directory_path()) / ("wapmap-platform-" + std::to_string(SDL_GetTicksNS()));
    TestPrograms(dir);
    fs::remove_all(dir);
#endif
    SDL_Quit();
    printf(failures ? "%d checks failed\n" : "all passed\n", failures);
    return failures != 0;
}
