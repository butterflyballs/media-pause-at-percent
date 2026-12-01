#pragma once

#include <functional>
#include <string>

// Controls media playing in OTHER apps (browsers, Spotify, ...).
// All calls return immediately; the work happens on a background thread
// so the game never stutters.
namespace media {
    enum class Method {
        // Ask Windows to pause each app that is currently playing. Safe: never starts playback.
        PauseWhatsPlaying,
        // Simulate the keyboard play/pause media key (toggles).
        MediaKey,
    };

    void setLogger(std::function<void(std::string const&)> logger);

    // Pause media using the given method.
    void pause(Method method);

    // Resume only the media that this mod paused (and that is still paused).
    void resumePaused();
}
