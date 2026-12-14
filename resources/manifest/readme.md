# resources/manifest

`app.manifest` is the Windows application manifest embedded into the executable
through `src/Notepad2.rc`:

```
1  RT_MANIFEST  "..\\resources\\manifest\\app.manifest"
```

It enables:

* the Common Controls v6 visual styles,
* `asInvoker` execution (no elevation, no registry writes),
* per-monitor V2 DPI awareness,
* `longPathAware` support for paths longer than `MAX_PATH`.

The manifest is static. It is **not** generated and contains no version tokens,
so builds do not depend on git or a substitution tool. If you need to change
Windows compatibility or DPI behaviour, edit this file directly.
