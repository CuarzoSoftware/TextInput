#ifndef EMOJIPOPUP_H
#define EMOJIPOPUP_H

#include <CZ/Marco/Extensions/MInputMethod.h>
#include <CZ/Marco/Roles/MInputPopup.h>
#include <CZ/AK/Nodes/AKEmojiPicker.h>
#include <CZ/Core/CZObject.h>
#include <memory>

/**
 * @brief The emojis, next to the cursor of the text field being edited in any app.
 *
 * It's an input method that waits next to the user's (e.g. IBus): Crystals makes it the active one with Ctrl+Super+Space,
 * and takes the turn back with a click elsewhere or the same shortcut. Clicking emojis doesn't close it. It finishes by
 * itself only with Escape or Enter (which inserts the selected one).
 */
class EmojiPopup final : public CZ::CZObject
{
public:
    EmojiPopup() noexcept;

private:
    struct Popup
    {
        Popup(CZ::MInputMethod &method) noexcept : surface(method) {}
        CZ::MInputPopup surface;
        CZ::AKEmojiPicker picker { &surface.content };
    };

    void show() noexcept;
    void hide() noexcept;

    CZ::MInputMethod m_method;
    std::unique_ptr<Popup> m_popup; // Made the first time it's shown
};

#endif // EMOJIPOPUP_H
