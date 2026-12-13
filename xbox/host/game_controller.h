/* Xbox gamepad navigation and touch gestures. SPDX-License-Identifier: MIT */
#ifndef PVZ2_GAME_CONTROLLER_H
#define PVZ2_GAME_CONTROLLER_H

#include <algorithm>
#include <array>
#include <cmath>

namespace game_controller {

struct Point { float x, y; };
struct Prompt { Point point; const char *button; };
struct CardRow { float y; int cards; };
struct ScreenLayout {
    std::array<CardRow, 6> rows{};
    Point sun{-1.0f, -1.0f};
    int row_count = 0;
    bool sampled = false;
    bool continue_button = false;
};

enum Action { None, Shovel, PlantFood, PowerOne, PowerTwo, PowerThree, Pause, FastForward, ActionCount };
enum Setting { Device, Speed, Deadzone, BindB, BindX, BindY, BindLS, BindRS, Rumble, SettingCount };

inline constexpr const char *action_labels[] = {
    "NONE", "SHOVEL", "PLANT FOOD", "POWER 1", "POWER 2", "POWER 3", "PAUSE", "FAST FORWARD"
};
inline constexpr const char *setting_labels[] = {
    "GAMEPAD", "STICK SPEED", "DEADZONE", "B", "X", "Y", "L3", "R3", "RUMBLE"
};

struct Settings {
    int device = 0;
    int speed = 80;
    int deadzone = 25;
    std::array<int, 5> bind{None, Shovel, PlantFood, None, None};
    bool rumble = true;
};

struct Vibration { double low = 0, high = 0; };

class Controller {
public:
    Settings settings;
    bool settings_open = false, changed = false;
    int settings_row = Device;
    bool visible = false, lawn = false, chooser = false, tutorial_choice = false, menu_focus = false;
    bool continue_focus = false;
    Point cursor{0.5f, 0.5f};
    int power = 0;

    void update(game_input_queue &queue, const xbox_pad &pad, bool connected, bool active,
                bool editing, int device_count, int width, int height, double now)
    {
        view_ = queue.view;
        width_ = width;
        height_ = height;
        const float dt = last_ ? static_cast<float>(std::clamp(now - last_, 0.0, 0.05)) : 0;
        last_ = now;
        const uint32_t pressed = was_connected_ && connected ? pad.buttons & ~buttons_ : 0;
        const bool lt = pad.lt >= 0.50f, rt = pad.rt >= 0.50f;
        const bool left_trigger = was_connected_ && connected && lt && !lt_;
        const bool right_trigger = was_connected_ && connected && rt && !rt_;
        buttons_ = pad.buttons;
        was_connected_ = connected;
        lt_ = lt;
        rt_ = rt;

        const bool changed_screen = view_.screen != screen_ || view_.board != board_ || view_.dialog != dialog_ ||
                                    view_.modal != modal_;
        if (changed_screen) {
            cancel(queue, now);
            menu_focus = false;
            dialog_cursor_ = false;
            layout = {};
            if (view_.board != board_) reset_lawn();
            if (view_.screen == GAME_SCREEN_CHOOSER && screen_ != GAME_SCREEN_CHOOSER)
                card_row_ = card_col_ = 0;
            screen_ = view_.screen;
            board_ = view_.board;
            dialog_ = view_.dialog;
            modal_ = view_.modal;
            const int menu = menu_index();
            if (menu >= 0 && saved_focus_[menu]) {
                cursor = menu_points_[menu];
                menu_focus = true;
            }
        }
        const bool in_lawn = screen_ == GAME_SCREEN_LAWN && !modal_;
        const bool in_chooser = screen_ == GAME_SCREEN_CHOOSER && !modal_;
        if (active && !editing && (pressed & XBOX_PAD_MENU) &&
            (settings_open || (!in_lawn && !in_chooser && !view_.board) || settings.device < 0 ||
             (pad.buttons & XBOX_PAD_VIEW))) {
            cancel(queue, now);
            settings_open = !settings_open;
        }
        if (settings_open && active && !editing) {
            cancel(queue, now);
            visible = true;
            edit_settings(pad, pressed & ~XBOX_PAD_MENU, device_count, now);
            return;
        }
        /* Any connected controller can reopen settings after gamepad input is disabled. */
        const bool enabled = connected && active && !editing && settings.device >= 0;
        visible = enabled;
        if (queue.sound.generation != sound_generation_) {
            sound_generation_ = queue.sound.generation;
            if (enabled) vibrate(queue.sound.low / 100.0, queue.sound.high / 100.0, now,
                                 queue.sound.milliseconds / 1000.0);
        }
        if (!enabled) {
            cancel(queue, now);
            armed_ = false;
            return;
        }
        uint32_t edge = armed_ ? pressed : 0;
        armed_ = true;
        if (pickup_gesture_ && (edge || left_trigger || right_trigger)) cancel(queue, now);
        if (changed_screen && in_lawn) vibrate(0.45, 0.42, now, 0.24);
        if (changed_screen && view_.phase >= 6 && view_.board) vibrate(0.40, 0.44, now, 0.32);

        if (power_active_ && (edge & XBOX_PAD_B)) {
            cancel(queue, now);
            power_active_ = false;
            edge &= ~XBOX_PAD_B;
            auto *event = game_input_push(&queue, GAME_INPUT_KEY, GAME_KEY_BACK);
            if (event) event->time = now;
        } else if (power_active_ && now >= power_end_) {
            power_active_ = false;
        }
        const auto right_bind = settings.bind[4];
        if ((edge & XBOX_PAD_RS) && can_probe_dialog() && layout.continue_button && right_bind == None) {
            dialog_cursor_ = !dialog_cursor_;
            cancel(queue, now);
        } else if ((edge & XBOX_PAD_RS) && (in_lawn || in_chooser) && right_bind == None) {
            toggle_selector_ = !toggle_selector_;
            cursor = in_lawn ? tile() : card();
            cancel(queue, now);
        }
        lawn = in_lawn && !toggle_selector_ && !power_active_;
        chooser = in_chooser && !toggle_selector_;
        tutorial_choice = screen_ == GAME_SCREEN_TUTORIAL_CHOICE;
        continue_focus = can_probe_dialog() && layout.continue_button && !dialog_cursor_;
        const auto direction = repeated_direction(pad, lawn || chooser || tutorial_choice, now);
        if (tutorial_choice) choose_tutorial(edge, direction, now);
        else if (continue_focus) {
            cursor = {0.5f, 0.7935f};
            if (edge & XBOX_PAD_A) tap(cursor, now);
        } else if (lawn && view_.tutorial) play_tutorial(edge, direction, now);
        else if (lawn) play_lawn(pad, edge, direction, left_trigger, right_trigger, dt, now);
        else if (chooser) choose_seeds(edge, direction, left_trigger, right_trigger, now);
        else move_pointer(queue, pad, edge, direction, left_trigger, right_trigger, dt, now);
        flush(queue, now);
        if (!queued_) pickup_gesture_ = false;
    }

    bool can_probe_dialog() const
    {
        return modal_ && board_ && screen_ != GAME_SCREEN_TUTORIAL_CHOICE;
    }
    bool can_probe_chooser() const { return screen_ == GAME_SCREEN_CHOOSER && !modal_; }
    bool can_probe_tutorial_sun() const { return lawn && view_.tutorial && view_.tutorial_ready; }
    ScreenLayout layout;

    Point seed_focus() const { return packet(seed_); }
    bool seed_selected() const { return lawn && seed_ >= 0; }
    Point power_button(int index) const { return right(0.54f - index * 0.127f, 0.94f); }
    float marker_width() const
    {
        if (lawn) return tile_step_x();
        if (tutorial_choice || continue_focus) return from_height(0.30f);
        if (menu_focus) return from_height(0.10f);
        return from_height(chooser ? 0.15f : 0.028f);
    }
    float marker_height() const
    {
        if (lawn) return tile_step_y();
        if (tutorial_choice || continue_focus) return 0.09f;
        if (menu_focus) return 0.06f;
        return chooser ? 0.095f : 0.028f;
    }
    Vibration vibration(double time) const
    {
        return settings.rumble && time < rumble_end_ ? rumble_ : Vibration{};
    }

    std::array<Prompt, 12> prompts() const
    {
        if (!visible || settings_open) return {};
        if (tutorial_choice || continue_focus || (menu_focus && screen_ == GAME_SCREEN_TITLE))
            return {{{cursor, "A"}}};
        if (modal_) return {};
        if (chooser) return {{{spot(GAME_SPOT_ROCK, right(0.153f, 0.94f)), "Y"},
                              {spot(GAME_SPOT_RESELECT, left(0.083f, 0.944f)), "X"},
                              {spot(GAME_SPOT_UPGRADE, left(0.571f, 0.382f)), "RB"},
                              {left(0.056f, 0.051f), "LT"},
                              {spot(GAME_SPOT_VIEW_LAWN, right(0.060f, 0.162f)), "RT"}, {pause(), "MENU"}}};
        if (lawn && view_.tutorial)
            return {{{pause(), "MENU"}, {cursor, view_.tutorial_ready ? "A" : nullptr}}};
        if (lawn) return {{{pause(), "MENU"}, {speed(), "LT"},
                            {packet(0), "LB/RB"}, {shovel(), binding_label(Shovel)},
                            {plant_food(), binding_label(PlantFood)}, {cursor, "A"},
                            {power_button(power ? power - 1 : 0), "VIEW"},
                            {spot(GAME_SPOT_LAST_STAND, right(0.613f, 0.055f)),
                             view_.last_stand && settings.bind[3] == None ? "L3" : nullptr}}};
        if (screen_ == GAME_SCREEN_MAP) return {{{map_point(XBOX_PAD_LB), "LB"}, {map_point(XBOX_PAD_RB), "RB"},
            {map_point(XBOX_PAD_X), "X"}, {map_point(XBOX_PAD_Y), "Y"}, {map_point(XBOX_PAD_B), "B"},
            {spot(GAME_SPOT_VASEBREAKER, {0.24f, 0.06f}), view_.spots[GAME_SPOT_VASEBREAKER].present ? "LT" : nullptr},
            {spot(GAME_SPOT_EVENT, {0.154f, 0.884f}), view_.spots[GAME_SPOT_EVENT].present ? "RT" : nullptr}}};
        return {};
    }

private:
    enum Direction { Rest, Up, Down, Left, Right };
    struct Gesture { Point point; double time; unsigned action; };
    std::array<Gesture, 36> gestures_{};
    unsigned queued_ = 0;
    game_input_view view_{};
    game_input_screen screen_ = GAME_SCREEN_UNKNOWN;
    uint64_t board_ = 0, dialog_ = 0;
    int modal_ = 0, width_ = 1, height_ = 1;
    uint32_t buttons_ = 0;
    bool was_connected_ = false, armed_ = false, lt_ = false, rt_ = false;
    bool touching_ = false, finger_ = false, swiping_ = false, toggle_selector_ = false;
    bool pickup_gesture_ = false, dialog_cursor_ = false;
    std::array<bool, 3> saved_focus_{};
    std::array<Point, 3> menu_points_{};
    Point last_point_{};
    double last_ = 0, repeat_at_ = 0;
    Direction direction_ = Rest;
    int row_ = 0, col_ = 0, seed_ = -1, card_row_ = 0, card_col_ = 0;
    bool play_through_ = true;
    float conveyor_y_ = 0.051f;
    bool power_active_ = false, aiming_ = false;
    double power_end_ = 0, aim_end_ = 0, pickup_at_ = 0;
    Point aim_from_{};
    unsigned sound_generation_ = 0;
    Vibration rumble_{};
    double rumble_end_ = 0;

    float from_height(float v) const { return v * height_ / width_; }
    Point left(float x, float y) const { return {from_height(x), y}; }
    Point right(float x, float y) const { return {1.0f - from_height(x), y}; }
    int columns() const { return std::clamp(view_.columns, 1, 10); }
    int rows() const { return std::clamp(view_.rows, 1, 6); }
    int slots() const { return std::clamp(view_.seed_count, 1, 10); }
    float tile_step_x() const { return std::min(0.072f, 0.572f / std::max(1, columns() - 1)); }
    float tile_step_y() const { return std::min(0.153f, 0.725f / std::max(1, rows() - 1)); }
    Point tile() const
    {
        return {0.363f + col_ * tile_step_x(), view_.tutorial ? 0.514f : 0.208f + row_ * tile_step_y()};
    }
    Point packet(int i) const
    {
        if (view_.conveyor && lawn) return left(0.094f, i == seed_ ? conveyor_y_ : 0.051f + i * 0.097f);
        return left(0.095f, 0.162f + i * 0.098f);
    }
    int card_rows() const { return layout.row_count ? layout.row_count : 4; }
    int cards_in_row(int row) const { return layout.row_count ? layout.rows[row].cards : 5; }
    float card_row_y(int row) const { return layout.row_count ? layout.rows[row].y : 0.504f + row * 0.107f; }
    Point card() const
    {
        return card_col_ < 0 ? packet(card_row_) : left(0.270f + card_col_ * 0.165f, card_row_y(card_row_));
    }
    Point spot(unsigned control, Point fallback) const
    {
        const auto &target = view_.spots[control];
        return target.present && target.x >= 0 && target.y >= 0 ? Point{target.x, target.y} : fallback;
    }
    Point pause() const { return spot(GAME_SPOT_PAUSE, right(0.060f, 0.055f)); }
    Point speed() const { return spot(GAME_SPOT_SPEED, right(0.162f, 0.055f)); }
    Point shovel() const { return spot(GAME_SPOT_SHOVEL, {0.95f, 0.94f}); }
    Point plant_food() const { return spot(GAME_SPOT_FOOD, {0.37f, 0.94f}); }
    Point map_point(uint32_t key) const
    {
        switch (key) {
            case XBOX_PAD_B: return spot(GAME_SPOT_BACK, {0.041f, 0.060f});
            case XBOX_PAD_LB: return spot(GAME_SPOT_ALMANAC, {0.102f, 0.048f});
            case XBOX_PAD_RB: return spot(GAME_SPOT_ZEN, {0.30f, 0.060f});
            case XBOX_PAD_X: return spot(GAME_SPOT_TRAVEL_LOG, {0.047f, 0.185f});
            default: return spot(GAME_SPOT_SHOP, {0.953f, 0.060f});
        }
    }
    const char *binding_label(Action action) const
    {
        constexpr const char *labels[] = {"B", "X", "Y", "L3", "R3"};
        for (size_t i = 0; i < settings.bind.size(); ++i)
            if (settings.bind[i] == action) return labels[i];
        return nullptr;
    }

    void reset_lawn()
    {
        row_ = col_ = 0;
        seed_ = -1;
        card_row_ = card_col_ = 0;
        play_through_ = true;
        toggle_selector_ = aiming_ = power_active_ = false;
        power = 0;
    }

    bool touch(game_input_queue &queue, unsigned action, Point point, double time)
    {
        auto *event = game_input_push(&queue, GAME_INPUT_TOUCH, action);
        if (!event) return false;
        event->x = static_cast<int>(std::clamp(point.x, 0.0f, 1.0f) * (width_ - 1));
        event->y = static_cast<int>(std::clamp(point.y, 0.0f, 1.0f) * (height_ - 1));
        event->previous_x = action == GAME_TOUCH_DOWN ? event->x : static_cast<int>(last_point_.x * (width_ - 1));
        event->previous_y = action == GAME_TOUCH_DOWN ? event->y : static_cast<int>(last_point_.y * (height_ - 1));
        event->time = time;
        last_point_ = {std::clamp(point.x, 0.0f, 1.0f), std::clamp(point.y, 0.0f, 1.0f)};
        touching_ = action == GAME_TOUCH_DOWN || action == GAME_TOUCH_MOVE;
        return true;
    }

    void cancel(game_input_queue &queue, double now)
    {
        queued_ = 0;
        finger_ = swiping_ = false;
        pickup_gesture_ = false;
        if (touching_) touch(queue, GAME_TOUCH_CANCEL, last_point_, now);
    }

    void flush(game_input_queue &queue, double now)
    {
        unsigned sent = 0;
        while (sent < queued_ && gestures_[sent].time <= now) {
            const auto &gesture = gestures_[sent];
            if (!touch(queue, gesture.action, gesture.point, now)) break;
            ++sent;
        }
        queued_ -= sent;
        std::move(gestures_.begin() + sent, gestures_.begin() + sent + queued_, gestures_.begin());
    }

    void tap(Point point, double now)
    {
        if (finger_ || swiping_ || queued_ + 2 > gestures_.size()) return;
        if (queued_) now = std::max(now, gestures_[queued_ - 1].time + 0.013);
        gestures_[queued_++] = {point, now, GAME_TOUCH_DOWN};
        gestures_[queued_++] = {point, now + 0.025, GAME_TOUCH_UP};
    }

    void drag(Point from, Point to, double now)
    {
        if (touching_ || queued_) return;
        gestures_[queued_++] = {from, now, GAME_TOUCH_DOWN};
        for (int i = 1; i <= 8; ++i) {
            const float part = i / 8.0f;
            gestures_[queued_++] = {{from.x + (to.x - from.x) * part, from.y + (to.y - from.y) * part},
                                    now + i * 0.024, GAME_TOUCH_MOVE};
        }
        gestures_[queued_++] = {to, now + 0.26, GAME_TOUCH_UP};
    }

    void vibrate(double low, double high, double now, double duration)
    {
        if (now < rumble_end_ && std::max(rumble_.low, rumble_.high) > std::max(low, high)) return;
        rumble_ = {low, high};
        rumble_end_ = now + duration;
    }

    static Direction stick_direction(float x, float y, float threshold)
    {
        if (std::max(std::abs(x), std::abs(y)) < threshold) return Rest;
        if (std::abs(x) >= std::abs(y)) return x < 0 ? Left : Right;
        return y < 0 ? Down : Up;
    }

    Direction repeated_direction(const xbox_pad &pad, bool analog, double now)
    {
        Direction d = Rest;
        if (pad.buttons & XBOX_PAD_UP) d = Up;
        else if (pad.buttons & XBOX_PAD_DOWN) d = Down;
        else if (pad.buttons & XBOX_PAD_LEFT) d = Left;
        else if (pad.buttons & XBOX_PAD_RIGHT) d = Right;
        else if (analog) d = stick_direction(pad.lx, pad.ly, std::max(0.45f, settings.deadzone / 100.0f));
        if (d != direction_) {
            direction_ = d;
            repeat_at_ = now + 0.30;
            return d;
        }
        if (d == Rest || now < repeat_at_) return Rest;
        repeat_at_ = now + 0.105;
        return d;
    }

    void edit_settings(const xbox_pad &pad, uint32_t edge, int devices, double now)
    {
        if (edge & XBOX_PAD_B) { settings_open = false; return; }
        auto direction = repeated_direction(pad, true, now);
        if (direction == Up || direction == Down) {
            settings_row = (settings_row + (direction == Up ? -1 : 1) + SettingCount) % SettingCount;
            return;
        }
        if (direction == Rest && !(edge & XBOX_PAD_A)) return;
        const int delta = direction == Left ? -1 : 1;
        switch (settings_row) {
            case Device: settings.device = (settings.device + delta + devices + 2) % std::max(2, devices + 1) - 1; break;
            case Speed: settings.speed = std::clamp(settings.speed + 10 * delta, 20, 200); break;
            case Deadzone: settings.deadzone = std::clamp(settings.deadzone + 5 * delta, 5, 75); break;
            case Rumble: settings.rumble = !settings.rumble; break;
            default: {
                auto &bind = settings.bind[settings_row - BindB];
                bind = (bind + delta + ActionCount) % ActionCount;
                break;
            }
        }
        changed = true;
    }

    void bank_step(int step)
    {
        if (view_.seed_count <= 0) return;
        if (seed_ < 0) seed_ = step > 0 ? 0 : slots() - 1;
        else seed_ = (seed_ + step + slots()) % slots();
        conveyor_y_ = 0.051f + seed_ * 0.097f;
    }

    void action_on_tile(Action action, double now)
    {
        if (action >= PowerOne && action <= PowerThree) {
            tap(power_button(action - PowerOne), now);
            cursor = tile();
            power = 0;
            power_active_ = true;
            power_end_ = now + 10;
            aiming_ = false;
        } else if (action == Shovel || action == PlantFood) {
            tap(action == Shovel ? shovel() : plant_food(), now);
            tap(tile(), now + 0.11);
        } else if (action == Pause || action == FastForward) {
            tap(action == Pause ? pause() : speed(), now);
        }
        if (action != None) vibrate(action == PlantFood ? 0.55 : 0.23, 0.30, now, 0.12);
    }

    void choose_tutorial(uint32_t edge, Direction direction, double now)
    {
        if (direction == Left) play_through_ = false;
        if (direction == Right) play_through_ = true;
        cursor = {play_through_ ? 0.607f : 0.372f, 0.735f};
        if (edge & XBOX_PAD_A) tap(cursor, now);
    }

    void play_tutorial(uint32_t edge, Direction direction, double now)
    {
        /* The first tutorial opens with a single grass row and expects a drag from the packet. */
        col_ = std::clamp(col_ + (direction == Right) - (direction == Left), 0, columns() - 1);
        seed_ = 0;
        cursor = tile();
        if (edge & XBOX_PAD_MENU) tap(pause(), now);
        if (!view_.tutorial_ready) return;
        if (edge & XBOX_PAD_A) {
            drag(packet(seed_), cursor, now);
        } else if (!queued_ && !touching_ && layout.sun.y >= 0 &&
                   std::abs(layout.sun.x - cursor.x) <= 0.5f * tile_step_x() && now >= pickup_at_) {
            pickup_at_ = now + 0.16;
            pickup_gesture_ = true;
            tap(layout.sun, now);
        }
    }

    void play_lawn(const xbox_pad &pad, uint32_t edge, Direction direction,
                   bool left_trigger, bool right_trigger, float dt, double now)
    {
        const int old_row = row_, old_col = col_;
        row_ = std::clamp(row_ + (direction == Down) - (direction == Up), 0, rows() - 1);
        col_ = std::clamp(col_ + (direction == Right) - (direction == Left), 0, columns() - 1);
        cursor = tile();
        if (aiming_ && (now >= aim_end_ || (!view_.targeting && now > aim_end_ - 7.7))) aiming_ = false;
        const bool moved = old_row != row_ || old_col != col_;
        if (edge & XBOX_PAD_LB) bank_step(-1);
        if (edge & XBOX_PAD_RB) bank_step(1);
        if (view_.conveyor && view_.seed_count > 0 && std::abs(pad.ry) > 0.25f) {
            conveyor_y_ = std::clamp(conveyor_y_ - pad.ry * dt * 0.90f, 0.051f, 0.051f + (slots() - 1) * 0.097f);
            seed_ = static_cast<int>(std::round((conveyor_y_ - 0.051f) / 0.097f));
        } else if (!view_.conveyor) {
            const int step = pad.ry < -0.5f || pad.rx > 0.5f ? 1 : pad.ry > 0.5f || pad.rx < -0.5f ? -1 : 0;
            if (step && (!bank_dir_ || step != bank_dir_ || now >= bank_repeat_)) {
                bank_step(step);
                bank_repeat_ = now + (bank_dir_ == step ? 0.13 : 0.30);
            }
            bank_dir_ = step;
        }
        if (edge & XBOX_PAD_VIEW) { power = power % 3 + 1; vibrate(0.0, 0.12, now, 0.04); }
        if (edge & XBOX_PAD_MENU) action_on_tile(Pause, now);
        if (left_trigger) action_on_tile(FastForward, now);
        if (right_trigger) {
            tap(cursor, now);
            aiming_ = !aiming_;
            if (aiming_) { aim_from_ = cursor; aim_end_ = now + 8; }
            vibrate(0.22, 0.28, now, 0.09);
        }
        constexpr uint32_t binds[] = {XBOX_PAD_B, XBOX_PAD_X, XBOX_PAD_Y, XBOX_PAD_LS, XBOX_PAD_RS};
        for (size_t i = 0; i < settings.bind.size(); ++i)
            if ((edge & binds[i]) && settings.bind[i] != None)
                action_on_tile(static_cast<Action>(settings.bind[i]), now);
        if ((edge & XBOX_PAD_LS) && settings.bind[3] == None && view_.last_stand)
            tap(spot(GAME_SPOT_LAST_STAND, right(0.613f, 0.055f)), now);
        if ((edge & XBOX_PAD_B) && settings.bind[0] == None) {
            if (aiming_) tap(aim_from_, now);
            aiming_ = false;
            seed_ = -1;
            power = 0;
        }
        if (edge & XBOX_PAD_A) {
            if (power) action_on_tile(static_cast<Action>(PowerOne + power - 1), now);
            else {
                const bool plant = !aiming_ && seed_ >= 0 && view_.seed_count > 0;
                if (plant) tap(packet(seed_), now);
                tap(cursor, now + (plant ? 0.11 : 0));
                aiming_ = false;
                vibrate(0.27, 0.19, now, 0.07);
            }
        }
        if (!aiming_ && !power_active_ && !view_.targeting && !power) sweep_tile(moved, now);
    }

    void sweep_tile(bool moved, double now)
    {
        if (moved) pickup_at_ = now;
        if (queued_ || touching_ || now < pickup_at_) return;
        pickup_at_ = now + 0.30;
        pickup_gesture_ = true;
        tap(cursor, now);
        for (int dx : {-1, 1}) for (int dy : {-1, 1})
            tap({cursor.x + dx * tile_step_x() * 0.32f, cursor.y + dy * tile_step_y() * 0.24f}, now);
    }

    int bank_dir_ = 0;
    double bank_repeat_ = 0;

    void choose_seeds(uint32_t edge, Direction direction, bool left_trigger, bool right_trigger, double now)
    {
        if (card_col_ >= 0) {
            card_row_ = std::min(card_row_, card_rows() - 1);
            card_col_ = std::min(card_col_, cards_in_row(card_row_) - 1);
        }
        if (direction == Left) {
            if (card_col_ == 0) card_row_ = std::clamp(static_cast<int>(std::round((card().y - 0.162f) / 0.098f)), 0, 7);
            card_col_ = std::max(-1, card_col_ - 1);
        } else if (direction == Right) {
            if (card_col_ < 0) {
                const float y = card().y;
                card_row_ = 0;
                for (int row = 1; row < card_rows(); ++row)
                    if (std::abs(card_row_y(row) - y) < std::abs(card_row_y(card_row_) - y)) card_row_ = row;
            }
            card_col_ = std::min(cards_in_row(card_row_) - 1, card_col_ + 1);
        } else if (card_col_ < 0) {
            card_row_ = std::clamp(card_row_ + (direction == Down) - (direction == Up), 0, 7);
        } else if (direction == Up && card_row_ == 0) {
            drag(left(0.53f, 0.50f), left(0.53f, 0.66f), now);
        } else if (direction == Down && card_row_ == card_rows() - 1) {
            drag(left(0.53f, 0.86f), left(0.53f, 0.71f), now);
        } else {
            card_row_ = std::clamp(card_row_ + (direction == Down) - (direction == Up), 0, card_rows() - 1);
            card_col_ = std::min(card_col_, cards_in_row(card_row_) - 1);
        }
        if (edge & XBOX_PAD_LB) card_col_ = -1;
        cursor = card();
        if (edge & XBOX_PAD_A) { tap(cursor, now); vibrate(0.18, 0.16, now, 0.06); }
        if (edge & XBOX_PAD_X) tap(spot(GAME_SPOT_RESELECT, left(0.083f, 0.944f)), now);
        if (edge & XBOX_PAD_Y) { tap(spot(GAME_SPOT_ROCK, right(0.153f, 0.94f)), now); vibrate(0.40, 0.38, now, 0.14); }
        if (edge & XBOX_PAD_RB) tap(spot(GAME_SPOT_UPGRADE, left(0.571f, 0.382f)), now);
        if (edge & XBOX_PAD_MENU) tap(pause(), now);
        if (left_trigger) tap(left(view_.last_stand ? 0.269f : 0.056f, 0.051f), now);
        if (right_trigger) tap(spot(GAME_SPOT_VIEW_LAWN, right(0.060f, 0.162f)), now);
    }

    int menu_index() const
    {
        if (screen_ == GAME_SCREEN_TITLE) return modal_ ? 1 : 0;
        return screen_ == GAME_SCREEN_MAP && !modal_ ? 2 : -1;
    }

    bool snap(Direction d)
    {
        constexpr Point title[] = {{0.17f, 0.92f}, {0.50f, 0.81f}, {0.50f, 0.915f}, {0.817f, 0.92f}};
        constexpr Point welcome[] = {{0.50f, 0.316f}, {0.645f, 0.785f}, {0.645f, 0.835f}, {0.50f, 0.915f}};
        const Point map[] = {map_point(XBOX_PAD_B), map_point(XBOX_PAD_LB), map_point(XBOX_PAD_X),
                             map_point(XBOX_PAD_RB), map_point(XBOX_PAD_Y), {0.82f, 0.85f}};
        const Point *points = screen_ == GAME_SCREEN_TITLE ? (modal_ ? welcome : title) :
                              screen_ == GAME_SCREEN_MAP && !modal_ ? map : nullptr;
        if (!points) return false;
        if (d == Rest) return true;
        menu_focus = true;
        const int count = screen_ == GAME_SCREEN_TITLE ? 4 : 6;
        int closest = 0, target = -1;
        float distance = 10, direction_dist = 10;
        for (int i = 0; i < count; ++i) {
            const float dx = points[i].x - cursor.x, dy = points[i].y - cursor.y;
            const float forward = d == Up ? -dy : d == Down ? dy : d == Left ? -dx : dx;
            const float side = std::abs(d == Up || d == Down ? dx : dy);
            const float norm = dx * dx + dy * dy;
            if (norm < distance) { distance = norm; closest = i; }
            if (forward > 0.02f && forward + 2.2f * side < direction_dist) {
                target = i;
                direction_dist = forward + 2.2f * side;
            }
        }
        if (target < 0 && distance < 0.002f) return true;
        cursor = points[target < 0 ? closest : target];
        const int menu = menu_index();
        menu_points_[menu] = cursor;
        saved_focus_[menu] = true;
        return true;
    }

    void move_pointer(game_input_queue &queue, const xbox_pad &pad, uint32_t edge, Direction direction,
                      bool left_trigger, bool right_trigger, float dt, double now)
    {
        const float deadzone = settings.deadzone / 100.0f;
        const float length = std::hypot(pad.lx, pad.ly);
        const float scale = length > deadzone && length > 0 ?
            (std::min(length, 1.0f) - deadzone) / ((1.0f - deadzone) * length) : 0;
        const float speed = settings.speed * 0.01f * dt;
        const bool snapped = snap(direction);
        if (scale > 0 || std::hypot(pad.rx, pad.ry) > 0.30f) menu_focus = false;
        const float dpad_x = snapped ? 0 : 0.42f * ((pad.buttons & XBOX_PAD_RIGHT ? 1 : 0) - (pad.buttons & XBOX_PAD_LEFT ? 1 : 0));
        const float dpad_y = snapped ? 0 : 0.42f * ((pad.buttons & XBOX_PAD_DOWN ? 1 : 0) - (pad.buttons & XBOX_PAD_UP ? 1 : 0));
        cursor.x = std::clamp(cursor.x + from_height((pad.lx * scale + dpad_x) * speed), 0.0f, 1.0f);
        cursor.y = std::clamp(cursor.y + (-pad.ly * scale + dpad_y) * speed, 0.0f, 1.0f);
        if (finger_) {
            if (!(pad.buttons & XBOX_PAD_A)) { if (touch(queue, GAME_TOUCH_UP, cursor, now)) finger_ = false; }
            else if (cursor.x != last_point_.x || cursor.y != last_point_.y) touch(queue, GAME_TOUCH_MOVE, cursor, now);
        } else if ((edge & XBOX_PAD_A) && !queued_ && !swiping_) {
            finger_ = touch(queue, GAME_TOUCH_DOWN, cursor, now);
        }
        if (!finger_ && !queued_) right_stick_swipe(queue, pad, speed, now);
        if (screen_ == GAME_SCREEN_MAP && !modal_) {
            constexpr uint32_t map_buttons[] = {XBOX_PAD_B, XBOX_PAD_LB, XBOX_PAD_RB, XBOX_PAD_X, XBOX_PAD_Y};
            for (uint32_t button : map_buttons) if (edge & button) tap(map_point(button), now);
            if (left_trigger && view_.spots[GAME_SPOT_VASEBREAKER].present)
                tap(spot(GAME_SPOT_VASEBREAKER, {0.24f, 0.06f}), now);
            if (right_trigger && view_.spots[GAME_SPOT_EVENT].present)
                tap(spot(GAME_SPOT_EVENT, {0.154f, 0.884f}), now);
        } else if (edge & XBOX_PAD_B && !power_active_) {
            auto *event = game_input_push(&queue, GAME_INPUT_KEY, GAME_KEY_BACK);
            if (event) event->time = now;
        }
        if ((edge & XBOX_PAD_MENU) && view_.board && !modal_) tap(pause(), now);
    }

    void right_stick_swipe(game_input_queue &queue, const xbox_pad &pad, float distance, double now)
    {
        const bool moving = std::hypot(pad.rx, pad.ry) > 0.30f;
        if (moving && !swiping_ && !touching_) {
            Point start{std::clamp(cursor.x, 0.15f, 0.85f), std::clamp(cursor.y, 0.17f, 0.83f)};
            swiping_ = touch(queue, GAME_TOUCH_DOWN, start, now);
        } else if (moving && swiping_) {
            Point next{std::clamp(last_point_.x + from_height(pad.rx * distance), 0.02f, 0.98f),
                       std::clamp(last_point_.y - pad.ry * distance, 0.02f, 0.98f)};
            touch(queue, GAME_TOUCH_MOVE, next, now);
        } else if (!moving && swiping_) {
            if (touch(queue, GAME_TOUCH_UP, last_point_, now)) swiping_ = false;
        }
    }
};

}
#endif
