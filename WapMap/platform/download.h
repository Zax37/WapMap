#ifndef H_PLATFORM_DOWNLOAD
#define H_PLATFORM_DOWNLOAD

#include <atomic>
#include <memory>
#include <string>

namespace Platform {
    // Downloads a file in the background. Destroying it cancels the download without waiting.
    // Works only on Windows; elsewhere it always fails.
    class Download {
    public:
        explicit Download(const std::string &url);

        ~Download();

        Download(const Download &) = delete;

        Download &operator=(const Download &) = delete;

        bool IsFinished() const { return state->finished; }

        size_t GetReceivedBytes() const { return state->received; }

        // These two only after it's finished.
        bool IsSuccessful() const { return state->error.empty(); }

        const std::string &GetError() const { return state->error; }

        std::string &GetData() { return state->data; }

        struct State {
            std::atomic<bool> finished{false}, cancelled{false};
            std::atomic<size_t> received{0};
            std::string data, error;
        };

    private:
        std::shared_ptr<State> state;
    };
}

#endif
