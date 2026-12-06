#pragma once
#include <stdint.h>

// This exact state machine is used by ESP32 firmware and Windows simulation.
// "Connected" means associated with router and obtained IP, not Internet verified.
class NetworkFlow {
public:
    enum class State { Provisioning, ConnectingSaved, ConnectingCandidate, Saving,
                       Connected, Offline };
    enum Action : uint8_t { None=0, StartAP=1, ConnectSaved=2, SaveCandidate=4,
                            CloseAP=8, CandidateFailed=16 };
    State state = State::Provisioning;
    bool hasSaved = false, apActive = false;
    uint32_t since = 0, retryDelay = 5000;
    static constexpr uint32_t connectTimeout = 20000;

    uint8_t begin(bool saved, uint32_t now) {
        hasSaved = saved; since = now; retryDelay = 5000; apActive = !saved;
        state = saved ? State::ConnectingSaved : State::Provisioning;
        return saved ? ConnectSaved : StartAP;
    }
    uint8_t provision(uint32_t now) {
        // Reconfigure keeps the previous credentials. Erase is a separate action.
        state = State::Provisioning; since = now; apActive = true;
        return StartAP;
    }
    bool submit(uint32_t now) {
        if (state != State::Provisioning) return false;
        state = State::ConnectingCandidate; since = now; return true;
    }
    uint8_t tick(uint32_t now, bool hasIP) {
        const uint32_t elapsed = now - since; // Wrap-safe for millis().
        if (state == State::ConnectingCandidate || state == State::ConnectingSaved) {
            if (hasIP) {
                if (state == State::ConnectingCandidate) {
                    state = State::Saving; return SaveCandidate;
                }
                state = State::Connected; since = now; retryDelay = 5000;
            } else if (elapsed >= connectTimeout) {
                if (state == State::ConnectingCandidate) {
                    state = State::Provisioning; return CandidateFailed;
                }
                state = State::Offline; since = now;
            }
        } else if (state == State::Connected) {
            if (!hasIP) { state = State::Offline; since = now; }
            else if (apActive && elapsed >= 5000) {
                apActive = false; return CloseAP; // Let phone poll success first.
            }
        } else if (state == State::Offline && elapsed >= retryDelay) {
            if (!hasSaved) return provision(now);
            state = State::ConnectingSaved; since = now;
            retryDelay = retryDelay < 30000 ? retryDelay * 2 : 60000;
            return ConnectSaved;
        }
        return None;
    }
    void saved(bool ok, uint32_t now) {
        if (state != State::Saving) return;
        if (ok) { hasSaved = true; state = State::Connected; retryDelay = 5000; }
        else { state = State::Provisioning; }
        since = now;
    }
    const char* name() const {
        switch (state) {
        case State::Provisioning: return "provisioning";
        case State::ConnectingSaved: return "connecting_saved";
        case State::ConnectingCandidate: return "connecting_candidate";
        case State::Saving: return "saving";
        case State::Connected: return "connected";
        default: return "offline";
        }
    }
};
