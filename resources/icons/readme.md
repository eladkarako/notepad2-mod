# resources/icons

Binary assets embedded into `notepad2.exe` by `src/Notepad2.rc`.

| File | Used as |
| --- | --- |
| `Notepad2.ico` | Application / main window icon (`IDR_MAINWND`). |
| `Run.ico` | Run-tool icon (`IDI_RUN`). |
| `Styles.ico` | Style-scheme icon (`IDI_STYLES`). |
| `Toolbar.bmp` | Default toolbar bitmap. |
| `Toolbar1.bmp`, `Toolbar2.bmp` | Alternative toolbar layouts. |
| `Open.bmp`, `Next.bmp`, `Prev.bmp`, `Pick.bmp`, `Encoding.bmp` | Toolbar button glyphs. |
| `Copy.cur` | Custom copy cursor (`IDC_COPY`). |
| `MenuIcons.bin` | Packed menu icon masks (`IDR_MENUICONS`), enabled only when `MenuIcons=1`. |
| `menu-icons.json` | Pins the Fluent icon source and maps menu commands to icon names. |

The original toolbar, application and cursor assets keep the same dimensions
and colour depth so the toolbar layout does not shift.

`MenuIcons.bin` is generated from
[microsoft/fluentui-system-icons](https://github.com/microsoft/fluentui-system-icons)
(regular style, MIT license) at commit
`acc9fdaa5aa29883ff9acf9b5c944c18d2eb7331`. The checked-in binary is used by
normal builds, so neither Python nor ImageMagick is needed to compile. To
regenerate it after changing `menu-icons.json` or the mapping in
`resources/tools/menu-icons.py`, run the script with Python 3, ImageMagick 7
(`magick` on `PATH` or `MAGICK=...`) and network access:

```bat
python resources\tools\menu-icons.py
```

The script downloads the pinned SVGs into a temporary cache, rasterizes their
alpha masks at 16, 20, 24, 28 and 32 pixels, packbits-compresses the masks and
writes the versioned `NPMI` container. `src/MenuIcons.c` scales the nearest
mask to the window DPI, tints and embosses it into a semi-transparent 32bpp
bitmap, and composites check and radio badges; the icons cover main-menu,
submenu and context-menu entries without touching the toolbar.
