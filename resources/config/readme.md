# resources/config

`notepad2.ini` is the default portable configuration shipped next to the
executable. The name follows the executable base name (`notepad2.exe` →
`notepad2.ini`); if the executable is renamed, ship the matching `.ini`.
Notepad2-mod is portable: it reads and writes its settings from a local `.ini`
file and does not touch the registry.

Do not add machine-specific paths here. Keep the default file readable and
limited to the options that should ship in a fresh portable build.
