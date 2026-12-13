/* CoreWindow text editing for the Android game. SPDX-License-Identifier: MIT */
#ifndef PVZ2_GAME_KEYBOARD_H
#define PVZ2_GAME_KEYBOARD_H

#include <algorithm>
#include <string>
#include <string_view>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.System.h>
#include <winrt/Windows.UI.Core.h>
#include <winrt/Windows.UI.Text.Core.h>
#include <winrt/Windows.UI.ViewManagement.h>

namespace game_keyboard {
using namespace winrt::Windows::UI::Text::Core;
using winrt::Windows::UI::Core::CoreWindow;
using winrt::Windows::UI::ViewManagement::IInputPaneControl;
using winrt::Windows::UI::ViewManagement::InputPane;
using winrt::Windows::System::VirtualKey;

class Keyboard {
public:
    ~Keyboard() { close(); }

    void update(game_input_queue &queue, int &request)
    {
        if (request == GAME_KEYBOARD_HIDDEN) {
            close();
            return;
        }
        try {
            if (!mode_) open(request);
            if (pane_control_) {
                const bool shown = pane_control_.Visible();
                if (control_visible_ && !shown) dismiss();
                control_visible_ = shown;
            }
            if (mode_ != request) {
                edit_.InputScope(request == GAME_KEYBOARD_NUMERIC ? CoreTextInputScope::Number : CoreTextInputScope::Text);
                mode_ = request;
            }
            if (!flush(queue)) return;
            if (dismissed_ && queue.count == 0) {
                /* The Android widget finalizes the edit when the keyboard hides. */
                close();
                request = GAME_KEYBOARD_HIDDEN;
            }
        } catch (const winrt::hresult_error &error) {
            xbox_log("game keyboard: WinRT error 0x%08x", static_cast<unsigned>(error.code().value));
            close();
            request = GAME_KEYBOARD_HIDDEN;
        }
    }

    void dismiss() { dismissed_ = true; }
    bool visible() const { return visible_ || control_visible_; }

private:
    CoreTextEditContext edit_{nullptr};
    InputPane pane_{nullptr};
    IInputPaneControl pane_control_{nullptr};
    CoreTextEditContext::TextRequested_revoker text_requested_;
    CoreTextEditContext::TextUpdating_revoker text_updating_;
    CoreTextEditContext::SelectionRequested_revoker selection_requested_;
    CoreTextEditContext::SelectionUpdating_revoker selection_updating_;
    CoreTextEditContext::LayoutRequested_revoker layout_requested_;
    CoreWindow::KeyDown_revoker key_down_;
    InputPane::Showing_revoker showing_;
    InputPane::Hiding_revoker hiding_;
    std::wstring draft_, sent_;
    CoreTextRange selection_{};
    int mode_ = 0;
    bool dismissed_ = false;
    bool visible_ = false;
    bool control_visible_ = false;

    bool valid_range(CoreTextRange range) const
    {
        return range.StartCaretPosition >= 0 && range.EndCaretPosition >= range.StartCaretPosition &&
               static_cast<size_t>(range.EndCaretPosition) <= draft_.size();
    }

    void open(int request)
    {
        auto window = CoreWindow::GetForCurrentThread();
        edit_ = CoreTextServicesManager::GetForCurrentView().CreateEditContext();
        pane_ = InputPane::GetForCurrentView();
        edit_.InputPaneDisplayPolicy(CoreTextInputPaneDisplayPolicy::Manual);
        edit_.InputScope(request == GAME_KEYBOARD_NUMERIC ? CoreTextInputScope::Number : CoreTextInputScope::Text);
        text_requested_ = edit_.TextRequested(winrt::auto_revoke, [this](auto const &, auto const &args) {
            const auto request = args.Request();
            const auto range = request.Range();
            // CoreText can request more context than the draft contains for predictions.
            const auto length = static_cast<int32_t>(draft_.size());
            const auto start = std::clamp(range.StartCaretPosition, 0, length);
            const auto end = std::clamp(range.EndCaretPosition, start, length);
            request.Text(winrt::hstring(std::wstring_view(draft_).substr(start, end - start)));
        });
        text_updating_ = edit_.TextUpdating(winrt::auto_revoke, [this](auto const &, auto const &args) {
            const auto range = args.Range();
            const auto text = args.Text();
            if (!valid_range(range) || draft_.size() - (range.EndCaretPosition - range.StartCaretPosition) + text.size() > 64 ||
                std::wstring_view(text).find(L'\0') != std::wstring_view::npos) {
                args.Result(CoreTextTextUpdatingResult::Failed);
                return;
            }
            draft_.replace(range.StartCaretPosition, range.EndCaretPosition - range.StartCaretPosition, text.c_str(), text.size());
            selection_ = args.NewSelection();
            args.Result(CoreTextTextUpdatingResult::Succeeded);
        });
        selection_requested_ = edit_.SelectionRequested(winrt::auto_revoke, [this](auto const &, auto const &args) {
            args.Request().Selection(selection_);
        });
        selection_updating_ = edit_.SelectionUpdating(winrt::auto_revoke, [this](auto const &, auto const &args) {
            const auto selection = args.Selection();
            if (valid_range(selection)) {
                selection_ = selection;
                args.Result(CoreTextSelectionUpdatingResult::Succeeded);
            } else {
                args.Result(CoreTextSelectionUpdatingResult::Failed);
            }
        });
        layout_requested_ = edit_.LayoutRequested(winrt::auto_revoke, [](auto const &, auto const &args) {
            const auto bounds = CoreWindow::GetForCurrentThread().Bounds();
            const auto layout = args.Request().LayoutBounds();
            layout.ControlBounds(bounds);
            layout.TextBounds(bounds);
        });
        key_down_ = window.KeyDown(winrt::auto_revoke, [this](auto const &, auto const &args) {
            const auto key = args.VirtualKey();
            if (key == VirtualKey::Enter || key == VirtualKey::Escape) {
                dismiss();
                args.Handled(true);
            }
        });
        showing_ = pane_.Showing(winrt::auto_revoke, [this](auto const &, auto const &) { visible_ = true; });
        hiding_ = pane_.Hiding(winrt::auto_revoke, [this](auto const &, auto const &) {
            visible_ = false;
            dismiss();
        });
        mode_ = request;
        edit_.NotifyFocusEnter();
        pane_control_ = pane_.try_as<IInputPaneControl>();
        if (pane_control_) {
            try {
                pane_control_.Visible(true);
                control_visible_ = pane_control_.Visible();
                if (visible()) return;
            } catch (const winrt::hresult_error &) {
                pane_control_ = nullptr;
            }
        }
        xbox_log("game keyboard: input pane request accepted=%d", pane_.TryShow());
    }

    static bool low_surrogate(wchar_t unit) { return unit >= 0xdc00 && unit <= 0xdfff; }

    bool flush(game_input_queue &queue)
    {
        if (draft_ == sent_) return true;
        size_t prefix = 0;
        while (prefix < draft_.size() && prefix < sent_.size() && draft_[prefix] == sent_[prefix]) ++prefix;
        if (prefix && ((prefix < sent_.size() && low_surrogate(sent_[prefix])) ||
                       (prefix < draft_.size() && low_surrogate(draft_[prefix])))) --prefix;
        while (sent_.size() > prefix) {
            if (!game_input_push(&queue, GAME_INPUT_TEXT, GAME_TEXT_DELETE)) return false;
            const size_t units = low_surrogate(sent_.back()) && sent_.size() - prefix >= 2 ? 2 : 1;
            sent_.resize(sent_.size() - units);
        }
        while (sent_.size() < draft_.size()) {
            const size_t offset = sent_.size();
            const bool pair = offset + 1 < draft_.size() && low_surrogate(draft_[offset + 1]);
            const int units = pair ? 2 : 1;
            char encoded[4];
            const int bytes = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, draft_.data() + offset,
                                                 units, encoded, sizeof encoded, nullptr, nullptr);
            if (!bytes) return false;
            auto *event = game_input_push(&queue, GAME_INPUT_TEXT, GAME_TEXT_COMMIT);
            if (!event) return false;
            memcpy(event->text, encoded, bytes);
            sent_.append(draft_, offset, units);
        }
        return true;
    }

    void close() noexcept
    {
        if (!edit_) { dismissed_ = false; return; }
        showing_.revoke();
        hiding_.revoke();
        key_down_.revoke();
        try {
            if (mode_) edit_.NotifyFocusLeave();
            if (pane_control_) pane_control_.Visible(false);
            else if (pane_) pane_.TryHide();
        } catch (const winrt::hresult_error &) {}
        text_requested_.revoke();
        text_updating_.revoke();
        selection_requested_.revoke();
        selection_updating_.revoke();
        layout_requested_.revoke();
        edit_ = nullptr;
        pane_ = nullptr;
        pane_control_ = nullptr;
        mode_ = 0;
        dismissed_ = false;
        visible_ = false;
        control_visible_ = false;
        draft_.clear();
        sent_.clear();
        selection_ = {};
    }
};
}

#endif
