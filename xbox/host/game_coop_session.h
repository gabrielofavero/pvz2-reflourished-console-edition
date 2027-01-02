/* Local controller roles and input edges. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GAME_COOP_SESSION_H
#define PVZ2_GAME_COOP_SESSION_H

#include "game_menu.h"
#include <stddef.h>
#include <vector>

struct game_controller_sample {
    game_menu_pad pad;
    float right_x, left_trigger, right_trigger;
    bool readable, active, armed;
    unsigned pressed, released;
    uint64_t stamp;
};

struct game_controller_roster {
    const game_controller_sample *pads;
    size_t count;

    constexpr const game_controller_sample *find(uint64_t device) const
    {
        if (device)
            for (size_t i = 0; i < count; ++i)
                if (pads[i].pad.device == device) return &pads[i];
        return nullptr;
    }

    template<class Predicate>
    constexpr const game_controller_sample *first(Predicate accepts) const
    {
        const game_controller_sample *result = nullptr;
        for (size_t i = 0; i < count; ++i) {
            const auto &pad = pads[i];
            if (accepts(pad) && (!result || pad.pad.device < result->pad.device)) result = &pad;
        }
        return result;
    }
};

constexpr game_controller_sample game_controller_track_sample(
    game_controller_sample sample, const game_controller_sample *previous, bool enabled)
{
    const bool live = enabled && sample.readable;
    const bool was_armed = previous && previous->armed;
    const unsigned held = was_armed ? previous->pad.buttons : 0;
    sample.pressed = live && was_armed ? sample.pad.buttons & ~held : 0;
    sample.released = live && was_armed ? held & ~sample.pad.buttons : 0;
    sample.armed = live && (was_armed || !sample.active);
    sample.pad.enabled = sample.armed;
    return sample;
}

class game_controller_tracker {
    std::vector<game_controller_sample> current, next;

public:
    void add(game_controller_sample sample, bool enabled)
    {
        const game_controller_roster previous{current.data(), current.size()};
        next.push_back(game_controller_track_sample(sample, previous.find(sample.pad.device), enabled));
    }

    game_controller_roster finish()
    {
        current.swap(next);
        next.clear();
        return {current.data(), current.size()};
    }
};

struct game_coop_session {
    uint64_t primary, secondary;
    bool primary_missing, primary_wait, secondary_wait, secondary_missing;
};

constexpr unsigned game_coop_menu_button = 1u << GAME_MENU_MENU;
constexpr unsigned game_coop_primary_lost = 1u, game_coop_secondary_lost = 2u;

constexpr unsigned game_coop_missing(const game_coop_session &session)
{
    return (session.primary_missing ? game_coop_primary_lost : 0) |
           (session.secondary_missing ? game_coop_secondary_lost : 0);
}

constexpr uint64_t game_coop_dropout(game_coop_session &session)
{
    const auto device = session.secondary;
    session.secondary = 0;
    session.secondary_wait = false;
    session.secondary_missing = false;
    return device;
}

constexpr unsigned game_coop_update_connections(game_coop_session &session, game_controller_roster roster)
{
    const unsigned before = game_coop_missing(session);
    session.primary_missing = session.primary && (session.primary_missing || !roster.find(session.primary));
    session.secondary_missing = session.secondary && (session.secondary_missing || !roster.find(session.secondary));
    return game_coop_missing(session) & ~before;
}

constexpr void game_coop_reconnect_secondary(game_coop_session &session, game_controller_roster roster)
{
    if (!session.secondary_missing || session.primary_missing || session.primary_wait) return;
    const auto *pad = roster.first([&](const auto &candidate) {
        return candidate.pad.device != session.primary && (candidate.pressed & game_coop_menu_button);
    });
    if (!pad) return;
    session.secondary = pad->pad.device;
    session.secondary_missing = false;
    session.secondary_wait = true;
}

// The idle pad supplies solo prompts until the first active controller takes P1.
// A confirmed loss requires a fresh Menu press to recover P1, and consumes it.
constexpr const game_controller_sample *game_coop_primary(
    game_coop_session &session, game_controller_roster roster, bool recovering)
{
    if (!session.primary) {
        const auto *active = roster.first([](const auto &pad) { return pad.armed && pad.active; });
        if (active) session.primary = active->pad.device;
        return active ? active : roster.first([](const auto &pad) { return pad.readable; });
    }
    const auto *pad = session.primary_missing ? nullptr : roster.find(session.primary);
    if (!pad && recovering) {
        pad = roster.first([&](const auto &candidate) {
            return candidate.pad.device != session.secondary && (candidate.pressed & game_coop_menu_button);
        });
        if (pad) {
            session.primary = pad->pad.device;
            session.primary_missing = false;
            session.primary_wait = true;
        }
    }
    if (session.primary_wait && pad && pad->armed && !pad->active) session.primary_wait = false;
    return pad;
}

constexpr uint64_t game_coop_join(game_coop_session &session, game_controller_roster roster, bool eligible)
{
    if (session.secondary) {
        const auto *pad = roster.find(session.secondary);
        if (session.secondary_wait && pad && pad->armed && !pad->active) session.secondary_wait = false;
        return 0;
    }
    const auto *primary = roster.find(session.primary);
    if (!eligible || !primary || !primary->armed || session.primary_wait) return 0;
    const auto *pad = roster.first([&](const auto &candidate) {
        return candidate.pad.device != session.primary && (candidate.pressed & game_coop_menu_button);
    });
    if (!pad) return 0;
    session.secondary = pad->pad.device;
    session.secondary_wait = true;
    return session.secondary;
}

constexpr const game_controller_sample *game_coop_secondary(
    const game_coop_session &session, game_controller_roster roster)
{
    const auto *pad = roster.find(session.secondary);
    return pad && pad->armed && !session.secondary_missing && !session.secondary_wait ? pad : nullptr;
}

#endif
