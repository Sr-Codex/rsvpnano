# Third-party licenses (assets vendored in this repository)

Fonts and libraries keep their own licences next to their files (see `third_party/` and `fonts/`).

## Icons8 iOS Glyph

The Lume Nano Rev2 habit selector uses 26 pictograms by [Icons8](https://icons8.com/).
The icon names and pinned hashes are in `tools/colmeia_icons8.json`. PlatformIO stores the
original PNGs in the ignored `.local/icons8/` cache and generates alpha masks in its build
directory for use in the compiled app. The artwork is subject to the [Icons8 license](https://icons8.com/license).

## Phosphor Icons 2.1.1 (MIT)

`assets/icons/phosphor/fill/*.svg` are a subset of `@phosphor-icons/core` 2.1.1 (https://phosphoricons.com), fill weight only.
`src/ui/icons/PhosphorIcons.generated.*` are alpha masks rasterized from them by `tools/generate_phosphor_icons.py`.
`assets/icons/phosphor/regular/*.svg` come from the Regular weight of the same package. The habit selector generator
(`tools/generate_colmeia_phosphor.py`) uses these shapes, combining the user and arrow for positivity and adding a slash to
the ice cream for avoiding snacks. Its toothbrush is original Lume artwork in `assets/icons/habitos/toothbrush-regular.svg`.
Full licence text: `assets/icons/phosphor/LICENSE`.

> MIT License — Copyright (c) 2023 Phosphor Icons

## Fluent Emoji (MIT)

`assets/icons/fluent/*.svg` are unmodified Color-style emoji from https://github.com/microsoft/fluentui-emoji.
`src/ui/icons/EmojiSprites.generated.*` are RGB565 + alpha sprites rasterized from them by
`tools/generate_emoji_sprites.py`. Full licence text: `assets/icons/fluent/LICENSE`.

The habit symbols in `assets/icons/habitos/` are original project artwork. They illustrate the meanings
of the TickTick icon resource names. They share the sprite generator with Fluent Emoji.

> MIT License — Copyright (c) Microsoft Corporation.

## JPEGDEC 1.8.5 (Apache-2.0)

Book covers are decoded with JPEGDEC by Larry Bank (https://github.com/bitbank2/JPEGDEC), fetched at build time from the commit
pinned in `platformio.ini` and not vendored here. Full licence text: `LICENSE` in that repository.
