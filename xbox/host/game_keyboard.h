/* CoreWindow text editing for the Android game. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GAME_KEYBOARD_H
#define PVZ2_GAME_KEYBOARD_H

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <winrt/Windows.ApplicationModel.DataTransfer.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.System.h>
#include <winrt/Windows.UI.Core.h>
#include <winrt/Windows.UI.Text.Core.h>
#include <winrt/Windows.UI.ViewManagement.h>

namespace game_keyboard {
using namespace winrt::Windows::UI::Text::Core;
using winrt::Windows::ApplicationModel::DataTransfer::Clipboard;
using winrt::Windows::ApplicationModel::DataTransfer::DataPackage;
using winrt::Windows::ApplicationModel::DataTransfer::StandardDataFormats;
using winrt::Windows::Foundation::AsyncStatus;
using winrt::Windows::UI::Core::CoreWindow;
using winrt::Windows::UI::Core::CoreVirtualKeyStates;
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
            const bool profile_name = request == GAME_KEYBOARD_TEXT && queue.edit_field.profile_name;
            if (pane_ && target_ && target_ != queue.edit_field.widget) {
                close();
                if (!queue.edit_field.widget) {
                    request = GAME_KEYBOARD_HIDDEN;
                    return;
                }
            }
            if (pane_ && profile_name != profile_name_active()) close();
            const auto scope = request == GAME_KEYBOARD_NUMERIC ? CoreTextInputScope::Number : CoreTextInputScope::Text;
            if (!pane_) open(scope, queue.edit_field, profile_name);
            if (pane_control_) {
                const bool shown = pane_control_.Visible();
                if (control_visible_ && !shown) dismiss();
                control_visible_ = shown;
            }
            if (edit_ && scope_ != scope) {
                edit_.InputScope(scope);
                scope_ = scope;
            }
            max_chars_ = target_ ? queue.edit_field.limit : 0;
            if (deferred_insert_) {
                auto text = std::exchange(deferred_insert_, std::nullopt);
                if (deferred_revision_ == revision_) replace_range(deferred_range_, *text);
            }
            finish_paste();
            if (target_ && queue.count == 0) {
                auto accepted = guest_text(queue.edit_field);
                if (accepted != sent_) {
                    if (sent_revision_ == revision_) replace_draft(accepted);
                    sent_ = std::move(accepted);
                }
            }
            if (composing_ && !dismissed_) return;
            if (!flush(queue)) return;
            if (dismissed_ && queue.count == 0 && !paste_) {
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
    bool profile_name_active() const { return pane_ && !edit_; }
    bool visible() const { return visible_ || control_visible_; }

private:
    CoreTextEditContext edit_{nullptr};
    InputPane pane_{nullptr};
    IInputPaneControl pane_control_{nullptr};
    CoreTextEditContext::TextRequested_revoker text_requested_;
    CoreTextEditContext::TextUpdating_revoker text_updating_;
    CoreTextEditContext::SelectionRequested_revoker selection_requested_;
    CoreTextEditContext::SelectionUpdating_revoker selection_updating_;
    CoreTextEditContext::CompositionStarted_revoker composition_started_;
    CoreTextEditContext::CompositionCompleted_revoker composition_completed_;
    CoreTextEditContext::FocusRemoved_revoker focus_removed_;
    CoreTextEditContext::LayoutRequested_revoker layout_requested_;
    CoreWindow::KeyDown_revoker key_down_;
    CoreWindow::CharacterReceived_revoker character_received_;
    InputPane::Showing_revoker showing_;
    InputPane::Hiding_revoker hiding_;
    winrt::Windows::Foundation::IAsyncOperation<winrt::hstring> paste_{nullptr};
    std::wstring draft_, sent_;
    CoreTextRange selection_{};
    CoreTextRange paste_range_{};
    CoreTextRange deferred_range_{};
    std::optional<std::wstring> deferred_insert_;
    std::optional<CoreTextInputScope> scope_;
    uint64_t target_ = 0;
    unsigned revision_ = 0, sent_revision_ = 0, paste_revision_ = 0, deferred_revision_ = 0;
    unsigned untracked_backspaces_ = 0;
    unsigned max_chars_ = 0;
    bool dismissed_ = false;
    bool composing_ = false;
    bool visible_ = false;
    bool control_visible_ = false;

    bool valid_range(CoreTextRange range) const
    {
        return range.StartCaretPosition >= 0 && range.EndCaretPosition >= range.StartCaretPosition &&
               static_cast<size_t>(range.EndCaretPosition) <= draft_.size() &&
               at_character_boundary(range.StartCaretPosition) && at_character_boundary(range.EndCaretPosition);
    }

    void open(CoreTextInputScope scope, const game_edit_field &field, bool profile_name)
    {
        target_ = field.widget;
        max_chars_ = target_ ? field.limit : 0;
        draft_ = sent_ = guest_text(field);
        const auto length = static_cast<int32_t>(draft_.size());
        selection_ = {length, length};
        auto window = CoreWindow::GetForCurrentThread();
        pane_ = InputPane::GetForCurrentView();
        key_down_ = window.KeyDown(winrt::auto_revoke, [this](auto const &sender, auto const &args) {
            const bool control = (sender.GetKeyState(VirtualKey::Control) & CoreVirtualKeyStates::Down) ==
                                 CoreVirtualKeyStates::Down;
            if (handle_key(args.VirtualKey(), control)) args.Handled(true);
        });
        showing_ = pane_.Showing(winrt::auto_revoke, [this](auto const &, auto const &) { visible_ = true; });
        hiding_ = pane_.Hiding(winrt::auto_revoke, [this](auto const &, auto const &) {
            visible_ = false;
            dismiss();
        });
        if (profile_name) {
            // Like Blitz's UWP prompt, show the pane without a CoreText context
            // and take committed characters directly from CoreWindow.
            character_received_ = window.CharacterReceived(winrt::auto_revoke, [this](auto const &, auto const &args) {
                insert_character(args.KeyCode());
                args.Handled(true);
            });
        } else {
            open_core_text(scope);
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
        }
        try {
            xbox_log("game keyboard: input pane request accepted=%d", pane_.TryShow());
        } catch (const winrt::hresult_error &error) {
            if (!profile_name) throw;
            // A physical keyboard can still edit the name if the pane is unavailable.
            xbox_log("game keyboard: profile input pane error 0x%08x", static_cast<unsigned>(error.code().value));
        }
    }

    void open_core_text(CoreTextInputScope scope)
    {
        edit_ = CoreTextServicesManager::GetForCurrentView().CreateEditContext();
        edit_.InputPaneDisplayPolicy(CoreTextInputPaneDisplayPolicy::Manual);
        edit_.InputScope(scope);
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
            if (!valid_range(range)) {
                args.Result(CoreTextTextUpdatingResult::Failed);
                return;
            }
            auto accepted = limited_insert(range, text);
            if (accepted != std::wstring_view(text)) {
                // Apply the clipped or normalized paste outside the CoreText callback.
                deferred_range_ = range;
                deferred_revision_ = revision_;
                deferred_insert_ = std::move(accepted);
                args.Result(CoreTextTextUpdatingResult::Failed);
                return;
            }
            draft_.replace(range.StartCaretPosition, range.EndCaretPosition - range.StartCaretPosition, text.c_str(), text.size());
            ++revision_;
            const auto next = args.NewSelection();
            const auto caret = range.StartCaretPosition + static_cast<int32_t>(text.size());
            selection_ = valid_range(next) ? next : CoreTextRange{caret, caret};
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
        composition_started_ = edit_.CompositionStarted(winrt::auto_revoke, [this](auto const &, auto const &) {
            composing_ = true;
        });
        composition_completed_ = edit_.CompositionCompleted(winrt::auto_revoke, [this](auto const &, auto const &) {
            composing_ = false;
        });
        focus_removed_ = edit_.FocusRemoved(winrt::auto_revoke, [this](auto const &, auto const &) { dismiss(); });
        layout_requested_ = edit_.LayoutRequested(winrt::auto_revoke, [](auto const &, auto const &args) {
            const auto bounds = CoreWindow::GetForCurrentThread().Bounds();
            const auto layout = args.Request().LayoutBounds();
            layout.ControlBounds(bounds);
            layout.TextBounds(bounds);
        });
        scope_ = scope;
        edit_.NotifyFocusEnter();
    }

    static bool low_surrogate(wchar_t unit) { return unit >= 0xdc00 && unit <= 0xdfff; }
    static bool high_surrogate(wchar_t unit) { return unit >= 0xd800 && unit <= 0xdbff; }

    bool at_character_boundary(size_t offset) const
    {
        return offset == 0 || offset == draft_.size() || !low_surrogate(draft_[offset]) ||
               !high_surrogate(draft_[offset - 1]);
    }

    static std::wstring guest_text(const game_edit_field &field)
    {
        std::wstring text;
        if (!field.widget) return text;
        for (unsigned i = 0; i < field.length; ++i) {
            uint32_t scalar = field.text[i];
            if (scalar >= 0x10000 && scalar <= 0x10ffff) {
                scalar -= 0x10000;
                text.push_back(static_cast<wchar_t>(0xd800 + (scalar >> 10)));
                text.push_back(static_cast<wchar_t>(0xdc00 + (scalar & 0x3ff)));
            } else if (scalar && scalar <= 0xffff && (scalar < 0xd800 || scalar > 0xdfff)) {
                text.push_back(static_cast<wchar_t>(scalar));
            }
        }
        return text;
    }

    void replace_range(CoreTextRange range, std::wstring_view text)
    {
        const auto length = static_cast<int32_t>(text.size());
        const auto caret = range.StartCaretPosition + length;
        const auto replaced = range.EndCaretPosition - range.StartCaretPosition;
        if (text.empty()) draft_.erase(range.StartCaretPosition, replaced);
        else draft_.replace(range.StartCaretPosition, replaced, text);
        ++revision_;
        selection_ = {caret, caret};
        if (edit_) edit_.NotifyTextChanged(range, length, selection_);
    }

    void replace_draft(std::wstring_view text)
    {
        if (draft_ != text) replace_range({0, static_cast<int32_t>(draft_.size())}, text);
    }

    std::wstring limited_insert(CoreTextRange range, std::wstring_view source) const
    {
        auto count = [](std::wstring_view text) {
            return static_cast<size_t>(std::count_if(text.begin(), text.end(),
                [](wchar_t unit) { return !low_surrogate(unit); }));
        };
        const auto draft = std::wstring_view(draft_);
        const size_t retained = count(draft.substr(0, range.StartCaretPosition)) +
                                count(draft.substr(range.EndCaretPosition));
        const size_t budget = max_chars_ ? max_chars_ - std::min<size_t>(max_chars_, retained) : source.size();
        std::wstring text;
        size_t scalars = 0;
        for (size_t i = 0; i < source.size() && scalars < budget; ++i) {
            auto unit = source[i];
            if (high_surrogate(unit)) {
                if (i + 1 == source.size() || !low_surrogate(source[i + 1])) continue;
                text.push_back(unit);
                text.push_back(source[++i]);
            } else {
                if (unit == L'\r' && i + 1 < source.size() && source[i + 1] == L'\n') ++i;
                if (unit == L'\r' || unit == L'\n' || unit == L'\t') unit = L' ';
                if (unit < L' ' || unit == 127 || low_surrogate(unit)) continue;
                text.push_back(unit);
            }
            ++scalars;
        }
        return text;
    }

    void insert_character(uint32_t scalar)
    {
        if (scalar < 0x20 || (scalar >= 0x7f && scalar <= 0x9f) ||
            (scalar >= 0xd800 && scalar <= 0xdfff) || scalar > 0x10ffff) return;
        wchar_t units[] = {static_cast<wchar_t>(scalar), 0};
        size_t length = 1;
        if (scalar >= 0x10000) {
            scalar -= 0x10000;
            units[0] = static_cast<wchar_t>(0xd800 + (scalar >> 10));
            units[1] = static_cast<wchar_t>(0xdc00 + (scalar & 0x3ff));
            length = 2;
        }
        const auto text = limited_insert(selection_, std::wstring_view(units, length));
        if (!text.empty()) replace_range(selection_, text);
    }

    bool handle_key(VirtualKey key, bool control)
    {
        if (key == VirtualKey::Enter || key == VirtualKey::Escape) {
            dismiss();
            return true;
        }
        if (key == VirtualKey::Back || key == VirtualKey::Delete) {
            auto range = selection_;
            if (range.StartCaretPosition == range.EndCaretPosition) {
                if (key == VirtualKey::Back && range.StartCaretPosition > 0) {
                    --range.StartCaretPosition;
                    if (!at_character_boundary(range.StartCaretPosition)) --range.StartCaretPosition;
                } else if (key == VirtualKey::Delete && static_cast<size_t>(range.EndCaretPosition) < draft_.size()) {
                    ++range.EndCaretPosition;
                    if (!at_character_boundary(range.EndCaretPosition)) ++range.EndCaretPosition;
                } else if (key == VirtualKey::Back && !target_ && draft_.empty() && sent_.empty()) {
                    ++untracked_backspaces_;
                }
            }
            if (range.StartCaretPosition != range.EndCaretPosition) replace_range(range, {});
            return true;
        }
        if (!control) return false;
        if (key == VirtualKey::A) {
            selection_ = {0, static_cast<int32_t>(draft_.size())};
            if (edit_) edit_.NotifySelectionChanged(selection_);
            return true;
        }
        if (key != VirtualKey::C && key != VirtualKey::X && key != VirtualKey::V) return false;
        try {
            if (key == VirtualKey::V) {
                const auto content = Clipboard::GetContent();
                if (!paste_ && content.Contains(StandardDataFormats::Text())) {
                    paste_range_ = selection_;
                    paste_revision_ = revision_;
                    paste_ = content.GetTextAsync();
                }
            } else if (selection_.StartCaretPosition != selection_.EndCaretPosition) {
                DataPackage data;
                data.SetText(winrt::hstring(std::wstring_view(draft_).substr(selection_.StartCaretPosition,
                    selection_.EndCaretPosition - selection_.StartCaretPosition)));
                Clipboard::SetContent(data);
                if (key == VirtualKey::X) replace_range(selection_, {});
            }
        } catch (const winrt::hresult_error &error) {
            xbox_log("game keyboard clipboard: 0x%08x", static_cast<unsigned>(error.code().value));
        }
        return true;
    }

    void finish_paste()
    {
        if (!paste_ || paste_.Status() == AsyncStatus::Started) return;
        const auto result = std::exchange(paste_, nullptr);
        if (result.Status() != AsyncStatus::Completed || paste_revision_ != revision_) return;
        try {
            const auto text = result.GetResults();
            replace_range(paste_range_, limited_insert(paste_range_, text));
        } catch (const winrt::hresult_error &error) {
            xbox_log("game keyboard paste: 0x%08x", static_cast<unsigned>(error.code().value));
        }
    }

    bool push_backspace(game_input_queue &queue)
    {
        auto *event = game_input_push(&queue, GAME_INPUT_KEY, GAME_KEY_BACKSPACE);
        if (!event) return false;
        event->edit_target = target_;
        event->time = xbox_now_us() / 1000000.0;
        return true;
    }

    bool flush(game_input_queue &queue)
    {
        while (untracked_backspaces_) {
            if (!push_backspace(queue)) return false;
            --untracked_backspaces_;
        }
        if (draft_ == sent_) return true;
        size_t prefix = 0;
        while (prefix < draft_.size() && prefix < sent_.size() && draft_[prefix] == sent_[prefix]) ++prefix;
        if (prefix && ((prefix < sent_.size() && low_surrogate(sent_[prefix])) ||
                       (prefix < draft_.size() && low_surrogate(draft_[prefix])))) --prefix;
        if (sent_.size() > prefix) {
            while (sent_.size() > prefix) {
                if (!push_backspace(queue)) return false;
                sent_revision_ = revision_;
                const size_t units = low_surrogate(sent_.back()) && sent_.size() - prefix >= 2 &&
                                     high_surrogate(sent_[sent_.size() - 2]) ? 2 : 1;
                sent_.resize(sent_.size() - units);
            }
            // Give the native editor a frame to apply deletions before sending replacement text.
            return false;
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
            event->edit_target = target_;
            sent_revision_ = revision_;
            memcpy(event->text, encoded, bytes);
            sent_.append(draft_, offset, units);
        }
        return true;
    }

    void close() noexcept
    {
        if (!pane_) { dismissed_ = false; return; }
        showing_.revoke();
        hiding_.revoke();
        key_down_.revoke();
        character_received_.revoke();
        focus_removed_.revoke();
        paste_ = nullptr;
        deferred_insert_.reset();
        try {
            if (scope_) edit_.NotifyFocusLeave();
            if (pane_control_) pane_control_.Visible(false);
            else if (pane_) pane_.TryHide();
        } catch (const winrt::hresult_error &) {}
        text_requested_.revoke();
        text_updating_.revoke();
        selection_requested_.revoke();
        selection_updating_.revoke();
        composition_started_.revoke();
        composition_completed_.revoke();
        layout_requested_.revoke();
        edit_ = nullptr;
        pane_ = nullptr;
        pane_control_ = nullptr;
        scope_.reset();
        target_ = 0;
        revision_ = sent_revision_ = paste_revision_ = deferred_revision_ = untracked_backspaces_ = max_chars_ = 0;
        dismissed_ = false;
        composing_ = false;
        visible_ = false;
        control_visible_ = false;
        draft_.clear();
        sent_.clear();
        selection_ = {};
    }
};
}

#endif
