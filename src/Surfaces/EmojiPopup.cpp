#include <Surfaces/EmojiPopup.h>
#include <Core/Log.h>
#include <CZ/Core/Events/CZKeyboardKeyEvent.h>
#include <linux/input-event-codes.h>

using namespace CZ;

static bool IsModifier(UInt32 code) noexcept
{
    switch (code)
    {
    case KEY_LEFTCTRL: case KEY_RIGHTCTRL: case KEY_LEFTSHIFT: case KEY_RIGHTSHIFT:
    case KEY_LEFTALT: case KEY_RIGHTALT: case KEY_LEFTMETA: case KEY_RIGHTMETA: case KEY_CAPSLOCK:
        return true;
    default:
        return false;
    }
}

EmojiPopup::EmojiPopup() noexcept
{
    m_method.onActiveChanged.subscribe(this, [this]{ m_method.active() ? show() : hide(); });
    m_method.onUnavailable.subscribe(this, []{ Log(CZWarning, CZLN, "The compositor discarded the emoji picker"); });
    m_method.onKey.subscribe(this, [this](const CZKeyboardKeyEvent &e){
        if (e.isPressed && !IsModifier(e.code) && m_popup)
            m_popup->picker.key(e);
    });
}

void EmojiPopup::show() noexcept
{
    m_method.grabKeyboard();

    if (!m_popup)
    {
        m_popup = std::make_unique<Popup>(m_method);
        m_popup->picker.onDone.subscribe(this, [this]{ m_method.finish(); });
        m_popup->picker.onPicked.subscribe(this, [this](const std::string &emoji){ m_method.commit(emoji); });
    }

    m_popup->picker.reset();
    m_popup->surface.setMapped(true);
}

void EmojiPopup::hide() noexcept
{
    if (m_popup)
        m_popup->surface.setMapped(false);
}
