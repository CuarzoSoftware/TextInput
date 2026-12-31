# TextInput

<p align="left">
  <a href="https://github.com/CuarzoSoftware/TextInput/blob/main/LICENSE">
    <img src="https://img.shields.io/badge/license-LGPLv2.1-blue.svg" alt="TextInput is released under the LGPLv2.1 license." />
  </a>
</p>

> This project is part of the [Cuarzo Framework](https://cuarzosoftware.github.io/CuarzoSoftware/). Follow the instructions there to build and install it.

The text input service of Cuarzo OS (`cz-text-input`), built on Marco and Kay. Crystals starts it with the rest of the desktop (`cz-text-input.service`).

![The emoji picker, open in a text editor](https://i.imgur.com/QQd8AX3.png)

- **Emoji picker:** Ctrl+Super+Space opens it next to the text cursor, like macOS's, in any app whose text fields support input methods: Cuarzo, GTK and Qt apps, terminals... Type to search, move with the arrow keys, and click emojis to insert them: it stays open until you click elsewhere. Enter inserts the selected one and closes it. Escape and the same shortcut close it too. It isn't shown in password fields.
- **Input method:** runs the one chosen in System Settings › Keyboard, to write in Chinese, Japanese, Korean and other languages: [IBus](https://github.com/ibus/ibus), [Fcitx 5](https://fcitx-im.org) or any other program that uses the `input-method-unstable-v2` Wayland protocol. None by default.

## How it works

The picker is an input method too (`input-method-unstable-v2`), so apps need nothing specific to Cuarzo. That protocol only allows one input method at a time. Crystals keeps the picker's waiting next to the user's, and puts it in use while the picker is open. The picker then gives way by destroying its `zwp_input_method_v2` and creating another one, and the user's input method is back in use.

If the service isn't running, the text fields of Kay show their own emoji picker with the same shortcut.

## Settings

`~/.config/cz-text-input/settings.conf`, written by System Settings. Changes are applied right away.

| Key | Value |
| --- | --- |
| `InputMethod` | `ibus`, `fcitx5`, `custom`, or empty for none |
| `Command` | The command `custom` runs. It must stay in the foreground |

The input method is stopped with the service, and started again if it ends by itself, unless it keeps doing it.

## Building

It's built as part of the Cuarzo meta project (`with_text_input` option).

## License

Released under the GNU Lesser General Public License v2.1. See [LICENSE](LICENSE).
