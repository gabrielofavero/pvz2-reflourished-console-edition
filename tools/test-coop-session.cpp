/* Silent compile-time checks for controller ownership and edge handling. SPDX-License-Identifier: GPL-2.0-only */
#include "../xbox/host/game_input.h"

constexpr game_controller_sample sample(uint64_t device, unsigned buttons, const game_controller_sample *previous,
                                        bool enabled = true, bool readable = true)
{
    game_controller_sample reading{};
    reading.pad.device = device;
    reading.pad.buttons = buttons;
    reading.active = buttons != 0;
    reading.readable = readable;
    return game_controller_track_sample(reading, previous, enabled);
}

constexpr bool join_requires_new_edge()
{
    constexpr unsigned menu = game_coop_menu_button, a = 1u << GAME_MENU_A;
    game_coop_session session{};
    game_controller_sample pads[] = {sample(10, 0, nullptr), sample(20, 0, nullptr), sample(30, 0, nullptr)};
    const game_controller_roster roster{pads, 3};
    if (game_coop_primary(session, roster, false) != pads || session.primary) return false;
    pads[0] = sample(10, a, &pads[0]);
    if (game_coop_primary(session, roster, false) != pads || session.primary != 10) return false;
    pads[1] = sample(20, menu, &pads[1]);
    if (game_coop_join(session, roster, false)) return false;
    pads[1] = sample(20, menu, &pads[1]);
    if (game_coop_join(session, roster, true)) return false;
    pads[1] = sample(20, 0, &pads[1]);
    pads[1] = sample(20, menu | a, &pads[1]);
    pads[2] = sample(30, menu, &pads[2]);
    const game_controller_sample reordered[] = {pads[2], pads[1], pads[0]};
    if (game_coop_join(session, {reordered, 3}, true) != 20 || game_coop_secondary(session, roster) ||
        game_coop_primary(session, {reordered, 3}, false) != reordered + 2) return false;
    pads[1] = sample(20, a, &pads[1]);
    game_coop_join(session, roster, true);
    if (game_coop_secondary(session, roster)) return false;
    pads[1] = sample(20, 0, &pads[1]);
    game_coop_join(session, roster, false);
    pads[1] = sample(20, a, &pads[1]);
    return game_coop_secondary(session, roster) && pads[1].pressed == a && !game_coop_join(session, roster, true) &&
           game_coop_dropout(session) == 20 && !session.secondary;
}

constexpr bool focus_and_disconnect_are_independent()
{
    constexpr unsigned menu = game_coop_menu_button;
    game_coop_session session{10, 20};
    game_controller_sample pads[] = {sample(10, 0, nullptr), sample(20, 0, nullptr)};
    const game_controller_roster roster{pads, 2};
    pads[1] = sample(20, menu, &pads[1], false);
    if (game_coop_update_connections(session, roster) || session.secondary != 20 ||
        game_coop_secondary(session, roster)) return false;
    pads[1] = sample(20, menu, &pads[1]);
    if (pads[1].pressed || game_coop_secondary(session, roster)) return false;
    pads[0] = sample(10, 0, &pads[0], true, false);
    if (game_coop_update_connections(session, roster) || session.primary_missing) return false;
    pads[1] = sample(20, 0, &pads[1]);
    pads[1] = sample(20, menu, &pads[1]);
    const game_controller_roster without_primary{pads + 1, 1};
    if (!game_coop_update_connections(session, without_primary) ||
        game_coop_update_connections(session, without_primary) ||
        game_coop_primary(session, without_primary, true) || session.primary != 10) return false;
    pads[0] = sample(11, menu, nullptr);
    if (game_coop_primary(session, roster, true)) return false;
    pads[0] = sample(11, 0, &pads[0]);
    pads[0] = sample(11, menu, &pads[0]);
    if (game_coop_primary(session, roster, true) != pads || session.primary != 11 || !session.primary_wait)
        return false;
    pads[0] = sample(11, 0, &pads[0]);
    game_coop_primary(session, roster, true);
    const game_controller_roster primary_only{pads, 1};
    if (game_coop_update_connections(session, primary_only) != game_coop_secondary_lost ||
        game_coop_update_connections(session, primary_only) || session.primary_wait || session.secondary != 20 ||
        !session.secondary_missing || game_coop_secondary(session, primary_only)) return false;
    pads[1] = sample(21, menu, nullptr);
    game_coop_reconnect_secondary(session, roster);
    if (session.secondary != 20 || !session.secondary_missing) return false;
    pads[1] = sample(21, 0, &pads[1]);
    pads[1] = sample(21, menu, &pads[1]);
    game_coop_reconnect_secondary(session, roster);
    if (session.secondary != 21 || session.secondary_missing || game_coop_secondary(session, roster)) return false;
    pads[1] = sample(21, 0, &pads[1]);
    game_coop_join(session, roster, false);
    if (!game_coop_secondary(session, roster)) return false;

    if (game_coop_update_connections(session, primary_only) != game_coop_secondary_lost ||
        game_coop_dropout(session) != 21 || session.secondary || session.secondary_missing) return false;
    return game_coop_update_connections(session, primary_only) == 0;
}

static_assert(join_requires_new_edge());
static_assert(focus_and_disconnect_are_independent());
