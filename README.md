# InkLeaf

**InkLeaf** is a lightweight, native EPUB and MOBI e-book reader for **Haiku**, written in C++ using the Haiku Interface, Translation, and Locale Kits.

## Features

- **Formats:** EPUB (OPF, NCX, and EPUB 3 `nav.xhtml`), MOBI / AZW3 (PalmDOC, HUFF/CDIC, KF8 `BOUNDARY`, heading chapters), FB2, and TXT / Markdown.
- **Book View:** Single-page and two-page spread modes, justified text with hyphenation, and inline images.
- **Themes & Typography:** Cream, Sepia, and Night paper themes with adjustable font size.
- **Haiku Integration:** Per-file BFS attributes for reading progress and bookmarks (`InkLeaf:chapter`, `InkLeaf:page`, `InkLeaf:bookmarks`), Tracker MIME types, and drag-and-drop support.
- **Navigation & Library:** Collapsible table of contents, clickable footnotes with Back history, folder-based Library with cached BFS cover thumbnails, full-text search with match highlighting, page slider, and fullscreen focus mode.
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
pkgman install inkleaf-0.7.1-1-x86_64.hpkg
```

## License

MIT License — see `LICENSE`.
