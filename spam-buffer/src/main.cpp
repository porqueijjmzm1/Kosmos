// Spam Buffer: evens out wave spam.
//
// While you spam in wave, the mod learns your rhythm: how long you hold and how long you let
// go, from your last few clicks. A click that comes early compared with that rhythm is held
// for a few physics steps (at most the "max delay" setting) so it reaches the game in rhythm.
// A late click goes straight through, since nothing can make it earlier. Nothing else is
// touched: no UI, no other game mode, nothing outside spam.
#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <algorithm>
#include <cstdint>
#include <deque>

using namespace geode::prelude;

namespace {
    // the game runs 240 physics steps a second; every time here is in steps
    constexpr int SPAM_GAP = 24;  // clicks closer together than this (0.1 s) count as spam
    constexpr size_t HISTORY = 4;  // how many recent holds / let-gos set your rhythm

    struct HeldClick {
        bool down;
        int64_t at;  // sent to the game at the start of this step
    };

    int64_t tick = 0;             // player 1's physics steps so far
    bool injecting = false;       // a held click is being sent to the game right now
    int64_t lastClick = -1000;    // when your last click came
    int64_t lastApplied = -1000;  // when the game got (or will get) that click
    std::deque<int> holds;        // your recent press -> release times during spam
    std::deque<int> letGos;       // your recent release -> press times
    std::deque<HeldClick> held;   // clicks waiting for their step

    void forgetRhythm() {
        holds.clear();
        letGos.clear();
    }

    int median(std::deque<int> values) {
        std::sort(values.begin(), values.end());
        return values[values.size() / 2];
    }

    // How many steps to hold this click (0 = it goes through now). A press ends a let-go and
    // a release ends a hold, so each is timed against the usual length of what it ends.
    int delayFor(bool down) {
        int gap = static_cast<int>(tick - lastClick);
        if (gap > SPAM_GAP) {
            forgetRhythm();  // not spam (or a new spam): no rhythm yet
            return 0;
        }
        auto& usual = down ? letGos : holds;
        int delay = 0;
        if (usual.size() >= 2) {
            // one usual length after the previous click reached the game
            int64_t want = lastApplied + median(usual);
            int64_t maxDelay = std::clamp<int64_t>(Mod::get()->getSettingValue<int64_t>("max-delay"), 1, 8);
            delay = static_cast<int>(std::clamp<int64_t>(want - tick, 0, maxDelay));
        }
        usual.push_back(gap);  // your real timing, not the evened one
        if (usual.size() > HISTORY) {
            usual.pop_front();
        }
        return delay;
    }

    void send(GJBaseGameLayer* layer, bool down) {
        injecting = true;
        layer->handleButton(down, 1, true);
        injecting = false;
    }

    // everything still held goes to the game now, in order
    void sendHeld(GJBaseGameLayer* layer) {
        while (!held.empty()) {
            auto click = held.front();
            held.pop_front();
            send(layer, click.down);
        }
    }
}

class $modify(SpamGameLayer, GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        if (injecting || button != 1) {
            GJBaseGameLayer::handleButton(down, button, isPlayer1);
            return;
        }
        auto* level = GameManager::get()->m_playLayer;
        auto* player = level ? level->m_player1 : nullptr;
        bool twoPlayer = level && level->m_level && level->m_level->m_twoPlayerMode;
        bool wave = level && static_cast<GJBaseGameLayer*>(level) == this && player && player->m_isDart && !player->m_isDead &&
            !level->m_isPlatformer && !(twoPlayer && !isPlayer1) && Mod::get()->getSettingValue<bool>("enabled");
        if (!wave) {
            // not wave spam: anything still held goes first, so clicks never swap places
            sendHeld(this);
            forgetRhythm();
            lastClick = lastApplied = tick;
            GJBaseGameLayer::handleButton(down, button, isPlayer1);
            return;
        }
        int delay = delayFor(down);
        if (!held.empty()) {
            delay = std::max(delay, static_cast<int>(held.back().at - tick) + 1);  // after the click before it
        }
        lastClick = tick;
        lastApplied = tick + delay;
        if (delay <= 0) {
            GJBaseGameLayer::handleButton(down, button, isPlayer1);
            return;
        }
        held.push_back({ down, tick + delay });
    }
};

class $modify(SpamPlayerObject, PlayerObject) {
    // once per physics step for each player; player 1's steps are the clock, and held clicks
    // whose step has come are sent before the step runs
    void update(float dt) {
        auto* level = GameManager::get()->m_playLayer;
        if (level && this == level->m_player1) {
            ++tick;
            if (m_isDead) {
                held.clear();
            }
            while (!held.empty() && held.front().at <= tick) {
                auto click = held.front();
                held.pop_front();
                send(level, click.down);
            }
        }
        PlayerObject::update(dt);
    }
};

class $modify(SpamPlayLayer, PlayLayer) {
    void resetLevel() {
        held.clear();
        forgetRhythm();
        lastClick = lastApplied = -1000;
        PlayLayer::resetLevel();
    }

    void onQuit() {
        held.clear();
        forgetRhythm();
        PlayLayer::onQuit();
    }
};
