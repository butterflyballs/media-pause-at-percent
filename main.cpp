#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

#include "MediaControl.hpp"

using namespace geode::prelude;

namespace {
    // "50, 80%, 95.5" -> {50, 80, 95.5}
    std::vector<float> parsePercentages(std::string const& text) {
        std::vector<float> result;
        std::string token;
        auto flush = [&] {
            if (!token.empty()) {
                char* end = nullptr;
                float value = std::strtof(token.c_str(), &end);
                if (end != token.c_str() && value > 0.f && value <= 100.f) {
                    result.push_back(value);
                }
                token.clear();
            }
        };
        for (char c : text) {
            if (c == ',' || c == ' ' || c == ';' || c == '%') flush();
            else token += c;
        }
        flush();
        std::sort(result.begin(), result.end());
        result.erase(std::unique(result.begin(), result.end()), result.end());
        return result;
    }

    template <class T>
    T setting(std::string_view key) {
        return Mod::get()->getSettingValue<T>(key);
    }

    media::Method pauseMethod() {
        return setting<std::string>("pause-method") == "Press play/pause key"
            ? media::Method::MediaKey
            : media::Method::PauseWhatsPlaying;
    }
}

$on_mod(Loaded) {
    media::setLogger([](std::string const& message) {
        log::info("{}", message);
    });
}

class $modify(MediaPausePlayLayer, PlayLayer) {
    struct Fields {
        std::vector<float> targets;
        bool inPractice = false;
        bool inStartPos = false;

        float lastPercent = 0.f;
        bool primed = false;            // seen the first frame of this attempt yet?
        bool mediaPaused = false;       // we paused media during this attempt
        bool resumedForMenu = false;    // we un-paused it because the pause menu opened
        bool repauseNextFrame = false;  // pause menu closed, pause media again
    };

    void loadSettings() {
        auto f = m_fields.self();
        f->targets = parsePercentages(setting<std::string>("percentages"));
        f->inPractice = setting<bool>("in-practice");
        f->inStartPos = setting<bool>("in-startpos");
        f->primed = false;
    }

    bool isActive() {
        auto f = m_fields.self();
        if (m_isPlatformer || f->targets.empty()) return false;
        if (m_isPracticeMode && !f->inPractice) return false;
        if ((m_isTestMode || m_startPosObject) && !f->inStartPos) return false;
        return true;
    }

    void pauseMedia() {
        auto f = m_fields.self();
        media::pause(pauseMethod());
        f->mediaPaused = true;
    }

    // Called when the attempt is over: death, restart, quit, or beating the level.
    void attemptEnded() {
        auto f = m_fields.self();
        bool needsResume = f->mediaPaused && !f->resumedForMenu;
        f->mediaPaused = false;
        f->resumedForMenu = false;
        f->repauseNextFrame = false;
        if (needsResume && setting<bool>("unpause-on-death")) {
            media::resumePaused();
        }
    }

    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;
        this->loadSettings();
        return true;
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        auto f = m_fields.self();

        if (f->repauseNextFrame) {
            f->repauseNextFrame = false;
            f->resumedForMenu = false;
            this->pauseMedia();
        }

        float percent = this->getCurrentPercent();

        // First frame after a (re)start: remember where we start so a start position
        // or checkpoint past your mark doesn't count as "reaching" it.
        if (!f->primed) {
            f->lastPercent = percent;
            f->primed = true;
            return;
        }

        if (!this->isActive() || (m_player1 && m_player1->m_isDead)) {
            f->lastPercent = percent;
            return;
        }

        bool reachedMark = false;
        for (float target : f->targets) {
            if (f->lastPercent < target && percent >= target) reachedMark = true;
        }
        f->lastPercent = percent;

        if (reachedMark) {
            log::info("Reached {:.2f}%, pausing media", percent);
            this->pauseMedia();
        }
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        PlayLayer::destroyPlayer(player, object);
        // GD calls this for non-fatal checks too, so only react to real deaths.
        if (player && player->m_isDead && m_fields->mediaPaused) {
            this->attemptEnded();
        }
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        this->attemptEnded();
        this->loadSettings();
    }

    void levelComplete() {
        PlayLayer::levelComplete();
        this->attemptEnded();
    }

    void onQuit() {
        this->attemptEnded();
        PlayLayer::onQuit();
    }

    void pauseGame(bool unfocused) {
        PlayLayer::pauseGame(unfocused);
        auto f = m_fields.self();
        if (f->mediaPaused && !f->resumedForMenu && setting<bool>("unpause-in-menu")) {
            media::resumePaused();
            f->resumedForMenu = true;
            f->repauseNextFrame = false;
        }
    }

    void resume() {
        PlayLayer::resume();
        auto f = m_fields.self();
        // Wait a frame: if you hit Restart in the pause menu, resetLevel() runs
        // right after this and cancels the re-pause.
        if (f->resumedForMenu && f->mediaPaused) {
            f->repauseNextFrame = true;
        }
    }
};
