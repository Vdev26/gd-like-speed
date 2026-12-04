// Like Speed — lets Streamer.bot set Geometry Dash's speed live.
// Streamer.bot writes "<speed> <unixMs>" to %LOCALAPPDATA%\GeometryDash\spidey_speed.txt.
// This mod reads it ~10x a second and eases the game toward that speed while in a level.
#include <Geode/Geode.hpp>
#include <Geode/modify/CCScheduler.hpp>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>

using namespace geode::prelude;

namespace {
    float g_target = 1.f;   // speed requested by Streamer.bot
    float g_current = 1.f;  // speed actually applied (eased)
    float g_poll = 0.f;     // seconds since last file read
    float g_lastPitch = 1.f;

    std::filesystem::path speedFile() {
        const char* local = std::getenv("LOCALAPPDATA");
        if (!local) return {};
        return std::filesystem::path(local) / "GeometryDash" / "spidey_speed.txt";
    }

    long long nowMs() {
        using namespace std::chrono;
        return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
    }

    void readTarget() {
        static auto path = speedFile();
        float target = 1.f;
        if (!path.empty()) {
            std::ifstream in(path);
            float s = 1.f;
            long long t = 0;
            if (in >> s >> t) {
                // Ignore values older than 8s (Streamer.bot closed or stuck) so we never get stuck fast.
                if (nowMs() - t < 8000) target = s;
            }
        }
        if (!(target > 0.f)) target = 1.f;
        g_target = std::clamp(target, 0.5f, 2.f);
    }

    void setMusicPitch(float p) {
        if (std::abs(p - g_lastPitch) < 0.001f) return;
        auto engine = FMODAudioEngine::get();
        if (!engine || !engine->m_globalChannel) return;
        engine->m_globalChannel->setPitch(p);
        g_lastPitch = p;
    }
}

class $modify(LikeSpeedScheduler, CCScheduler) {
    void update(float dt) {
        bool on = Mod::get()->getSettingValue<bool>("enabled");
        auto pl = PlayLayer::get();

        g_poll += dt;
        if (g_poll >= 0.1f) {
            g_poll = 0.f;
            if (on && pl) readTarget();
            else g_target = 1.f;
        }

        // Ease toward the target so speed visibly ramps instead of jumping.
        float step = std::min(1.f, dt * 2.5f);
        g_current += (g_target - g_current) * step;
        if (std::abs(g_target - g_current) < 0.002f) g_current = g_target;

        bool music = Mod::get()->getSettingValue<bool>("speed-music");
        setMusicPitch(music && pl ? g_current : 1.f);

        CCScheduler::update(pl ? dt * g_current : dt);
    }
};
