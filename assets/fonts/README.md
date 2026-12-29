# Bundled typefaces

LSAF embeds these static TrueType faces in the application using the target
assembler. The build reads the TTFs directly. It needs no font conversion
tools, network access, installed fonts or external font rasterizer.

| File | Source |
| --- | --- |
| NotoSans-Regular.ttf | Noto Sans 2.015, Fedora google-noto, [Noto Latin, Greek and Cyrillic](https://github.com/notofonts/latin-greek-cyrillic) |
| NotoSansMono-Regular.ttf | Noto Sans Mono 2.014 from the same project and package collection |
| NotoEmoji-Regular.ttf | [Noto Emoji](https://github.com/googlefonts/noto-emoji) 3.006, unmodified static Regular from Fedora google-noto-emoji-fonts |
| TwemojiMozilla.ttf | [Mozilla Twemoji 0.7.0](https://github.com/mozilla/twemoji-colr/releases), unmodified font from Fedora Firefox |
| Phosphor.ttf | [Phosphor Regular 2.1.2](https://www.npmjs.com/package/@phosphor-icons/web/v/2.1.2), src/regular/Phosphor.ttf |

Noto Sans and Mono use the [SIL Open Font License 1.1](OFL.txt).
Noto Emoji has its [own OFL notice](NotoEmoji-OFL.txt). Its SHA-256 is
`24aaa2a20c9c06ffe9bf04284bfd1f14376a329d10122f902abe2770817eb504`.
The build omits the emoji font and its notice unless `EMOJI=mono` is selected.
Keep this notice and the license with redistributed fonts. The framework
embeds the copyright and license text alongside the font data.

With `EMOJI=color`, LSAF embeds Twemoji Mozilla and its [attribution and
license notice](Twemoji-LICENSE.txt). The Twemoji artwork by Twitter and
contributors is licensed under CC BY 4.0. Preserve the attribution when
redistributing it. The font SHA-256 is
`6d90152ee0d29e82fe2a87793af5aa4b7ad13e6538360889e141e81ed299ee8e`.

Phosphor Regular is distributed under the [MIT license](Phosphor-LICENSE.txt).
LSAF embeds that notice too. The unmodified TTF has SHA-256
`06b91e022b7ee899a63efced879392a74f0bacbda54e4467e9f663220d173a10`.

To reproduce the checked-in icon macros and sample catalog, run
`python3 tools/generate-icons.py /path/to/package/src/regular/style.css`
from the repository root with the stylesheet from the same npm release.
The generator verifies the stylesheet hash. Run `make -j8 test-icons` to
check font resolution against the catalog.
