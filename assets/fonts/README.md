# Bundled typefaces

LSAF embeds these static TrueType faces in the application using the target
assembler. The build reads the TTFs directly. It needs no font conversion
tools, network access, installed fonts or external font rasterizer.

| File | Source |
| --- | --- |
| NotoSans-Regular.ttf | Noto Sans 2.015, Fedora google-noto, [Noto Latin, Greek and Cyrillic](https://github.com/notofonts/latin-greek-cyrillic) |
| NotoSansMono-Regular.ttf | Noto Sans Mono 2.014 from the same project and package collection |
| Phosphor.ttf | [Phosphor Regular 2.1.2](https://www.npmjs.com/package/@phosphor-icons/web/v/2.1.2), src/regular/Phosphor.ttf |

The Noto fonts are distributed under the [SIL Open Font License 1.1](OFL.txt).
Keep this notice and the license with redistributed fonts. The framework
embeds the copyright and license text alongside the font data.

Phosphor Regular is distributed under the [MIT license](Phosphor-LICENSE.txt).
LSAF embeds that notice too. The unmodified TTF has SHA-256
`06b91e022b7ee899a63efced879392a74f0bacbda54e4467e9f663220d173a10`.

To reproduce the checked-in icon macros and sample catalog, run
`python3 tools/generate-icons.py /path/to/package/src/regular/style.css`
from the repository root with the stylesheet from the same npm release.
The generator verifies the stylesheet hash. Run `make -j8 test-icons` to
check font resolution against the catalog.
