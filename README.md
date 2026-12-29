# InkLeaf

**InkLeaf** is a lightweight, native e-book reader for **Haiku**, written in C++ using the Haiku Interface, Translation, and Locale Kits.

## Features

- **Formats:** EPUB (OPF, NCX, and EPUB 3 `nav.xhtml`), MOBI / AZW3 (PalmDOC, HUFF/CDIC, KF8 `BOUNDARY`, heading-based chapters), FB2 (with embedded Base64 images), and TXT / Markdown.
- **Book View:** Single-page and two-page spread modes, justified text with Polish hyphenation, italic/bold/heading inline styles, bordered HTML tables, and inline images.
- **Typography & Settings:** Dedicated `Settings…` dialog (`Cmd+,`) with Cream, Sepia, and Night themes, font family (`Noto Serif`, `Noto Sans`, `Noto Sans Mono`), font size, line spacing, margins, and optional reopening of the last book on startup.
- **Bookmarks & Export:** Clickable top-corner bookmark ribbons on both spread pages, per-page text snippets stored in BFS attributes (`InkLeaf:chapter`, `InkLeaf:page`, `InkLeaf:bookmarks`, `InkLeaf:bookmark_notes`), a `Bookmarks…` list window (`Cmd+U`), and Markdown (`.md`) export.
- **Navigation & Library:** Collapsible table of contents with hover tooltips, clickable footnotes and Back history (`Cmd+←` and toolbar button), folder-based Library (`Cmd+Y`) with background scanning and cached BFS cover thumbnails (`InkLeaf:cover`), full-text search with UTF-8 match highlighting, bottom-bar page slider, `Close Book` (`Cmd+W`), and focus mode with proportional font scaling and corner exit button.
- **Localization:** Defaults to English and ships translations for **Polish (`pl`)**, **German (`de`)**, **French (`fr`)**, **Italian (`it`)**, **Romanian (`ro`)**, **Greek (`el`)**, **Spanish (`es`)**, and **Portuguese (`pt`)**, selectable directly in `Settings…` or via system locale / `locales/*.catkeys`.

## Shortcuts

| Shortcut | Action |
| --- | --- |
| `Cmd+O` | Open book |
| `Cmd+Y` | Open Library |
| `Cmd+W` | Close book |
| `Cmd+T` | Toggle table of contents |
| `Cmd+D` | Toggle 1 / 2 page view |
| `Cmd+-` / `Cmd++` | Decrease / increase font size |
| `Cmd+M` | Cycle paper theme |
| `Cmd+K` / `Cmd+L` / `Cmd+J` | Cycle font family / line spacing / margins |
| `Cmd+,` | Open Settings |
| `Cmd+F` | Find in book (`Esc` closes search bar) |
| `Cmd+B` / `Cmd+G` / `Cmd+U` | Toggle bookmark / next bookmark / Bookmarks window |
| `Cmd+Enter` | Toggle focus mode (`Esc` or top-right `×` exits) |
| `Cmd+←` | Back in navigation history |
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
pkgman install inkleaf-1.0-1-x86_64.hpkg
```

## License

MIT License — see `LICENSE`.
