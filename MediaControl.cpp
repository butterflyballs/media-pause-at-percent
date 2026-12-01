#include "MediaControl.hpp"

#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

#ifdef _WIN32
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <windows.h>
    #include <winrt/base.h>
    #include <winrt/Windows.Foundation.h>
    #include <winrt/Windows.Foundation.Collections.h>
    #include <winrt/Windows.Media.Control.h>
#endif

namespace {
    enum class Command { PauseSmart, PauseKey, Resume };

    std::mutex g_mutex;
    std::condition_variable g_cv;
    std::deque<Command> g_queue;
    bool g_workerStarted = false;
    std::function<void(std::string const&)> g_logger;

    void log(std::string const& message) {
        std::function<void(std::string const&)> logger;
        {
            std::lock_guard lock(g_mutex);
            logger = g_logger;
        }
        if (logger) logger(message);
    }

#ifdef _WIN32
    using namespace winrt::Windows::Media::Control;
    using PlaybackStatus = GlobalSystemMediaTransportControlsSessionPlaybackStatus;

    // Only touched by the worker thread.
    std::vector<GlobalSystemMediaTransportControlsSession> g_pausedSessions;
    bool g_keyPressedForPause = false;

    void pressPlayPauseKey() {
        INPUT inputs[2] = {};
        inputs[0].type = INPUT_KEYBOARD;
        inputs[0].ki.wVk = VK_MEDIA_PLAY_PAUSE;
        inputs[1] = inputs[0];
        inputs[1].ki.dwFlags = KEYEVENTF_KEYUP;
        SendInput(2, inputs, sizeof(INPUT));
    }

    void pauseSmart() {
        auto manager = GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get();
        int paused = 0;
        for (auto const& session : manager.GetSessions()) {
            try {
                auto info = session.GetPlaybackInfo();
                if (!info || info.PlaybackStatus() != PlaybackStatus::Playing) continue;
                if (session.TryPauseAsync().get()) {
                    g_pausedSessions.push_back(session);
                    ++paused;
                    log("Paused " + winrt::to_string(session.SourceAppUserModelId()));
                }
            }
            catch (winrt::hresult_error const& e) {
                log("Couldn't pause a session: " + winrt::to_string(e.message()));
            }
        }
        if (paused == 0) log("Nothing was playing");
    }

    void pauseKey() {
        // The key toggles, so only press it once until we resume.
        if (g_keyPressedForPause) return;
        pressPlayPauseKey();
        g_keyPressedForPause = true;
        log("Pressed the play/pause media key");
    }

    void resume() {
        for (auto& session : g_pausedSessions) {
            try {
                auto info = session.GetPlaybackInfo();
                // Leave it alone if you already un-paused it (or it closed).
                if (info && info.PlaybackStatus() == PlaybackStatus::Paused) {
                    session.TryPlayAsync().get();
                    log("Resumed " + winrt::to_string(session.SourceAppUserModelId()));
                }
            }
            catch (...) {
                // The app was probably closed in the meantime.
            }
        }
        g_pausedSessions.clear();

        if (g_keyPressedForPause) {
            pressPlayPauseKey();
            g_keyPressedForPause = false;
            log("Pressed the play/pause media key to resume");
        }
    }

    void run(Command command) {
        switch (command) {
            case Command::PauseSmart: pauseSmart(); break;
            case Command::PauseKey: pauseKey(); break;
            case Command::Resume: resume(); break;
        }
    }

    void worker() {
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
        while (true) {
            Command command;
            {
                std::unique_lock lock(g_mutex);
                g_cv.wait(lock, [] { return !g_queue.empty(); });
                command = g_queue.front();
                g_queue.pop_front();
            }
            try {
                run(command);
            }
            catch (winrt::hresult_error const& e) {
                log("Media control failed: " + winrt::to_string(e.message()));
            }
            catch (std::exception const& e) {
                log(std::string("Media control failed: ") + e.what());
            }
            catch (...) {
                log("Media control failed with an unknown error");
            }
        }
    }

    void enqueue(Command command) {
        {
            std::lock_guard lock(g_mutex);
            g_queue.push_back(command);
            if (!g_workerStarted) {
                g_workerStarted = true;
                std::thread(worker).detach();
            }
        }
        g_cv.notify_one();
    }
#else
    void enqueue(Command) {
        log("Media control is only supported on Windows");
    }
#endif
}

namespace media {
    void setLogger(std::function<void(std::string const&)> logger) {
        std::lock_guard lock(g_mutex);
        g_logger = std::move(logger);
    }

    void pause(Method method) {
        enqueue(method == Method::MediaKey ? Command::PauseKey : Command::PauseSmart);
    }

    void resumePaused() {
        enqueue(Command::Resume);
    }
}
