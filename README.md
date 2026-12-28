# InkLeaf

**InkLeaf** is a lightweight, native EPUB and MOBI e-book reader for **Haiku**, written in C++ using the Haiku Interface, Translation, and Locale Kits.

## Features

- **Formats:** EPUB (OPF, NCX, and EPUB 3 `nav.xhtml`) and MOBI (PalmDOC uncompressed and LZ77, CP1252/UTF-8).
- **Book View:** Single-page and two-page spread modes, justified text with hyphenation, and inline images.
- **Themes & Typography:** Cream, Sepia, and Night paper themes with adjustable font size.
- **Haiku Integration:** Per-file BFS attributes for reading progress and bookmarks (`InkLeaf:chapter`, `InkLeaf:page`, `InkLeaf:bookmarks`), Tracker MIME types, and drag-and-drop support.
- **Navigation & Search:** Collapsible table of contents, recent files list, full-text search, keyboard/mouse/wheel page turns, and fullscreen focus mode.
- **Localization:** Defaults to English; automatically switches to Polish when `pl` is configured as the preferred language (or via `LC_ALL`/`LANG`).

## Shortcuts

| Shortcut | Action |
| --- | --- |
| `Cmd+O` | Open book |
| `Cmd+T` | Toggle table of contents |
| `Cmd+D` | Toggle 1 / 2 page view |
| `Cmd+-` / `Cmd++` | Decrease / increase font size |
| `Cmd+M` | Cycle paper theme |
| `Cmd+F` | Find in book (`Esc` closes search bar) |
| `Cmd+B` / `Cmd+G` | Toggle bookmark / jump to next bookmark |
| `Cmd+Enter` | Toggle fullscreen focus mode (`Esc` exits) |
| `←` / `→`, `Space`, `Page Up` / `Page Down` | Previous / next page |
| `Cmd+Q` | Quit |

## Build & Packaging on Haiku

Install development packages:

```sh
pkgman install devel:libzip devel:libxml2
```

Build the application and `.hpkg` package:

```sh
make
make package
```

Install the generated package:

```sh
pkgman install inkleaf-0.5-1-x86_64.hpkg
```

## License

MIT License — see `LICENSE`.
