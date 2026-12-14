# Portability

Notepad2-mod ships as a single portable executable. Portability here means:

* **No installation.** Copy `notepad2.exe` anywhere and run it.
* **No registry writes.** Settings live in a local `notepad2.ini` beside the
  executable (or in the user profile only if the user chooses).
* **No system modification.** Do not register file associations, shell
  extensions, or services on startup.
* **No external runtime.** The executable links the C runtime statically.
* **No dependence on the current working directory** for locating its own
  resources; use `GetModuleFileNameW` and derive paths from the executable.

## Rules

* Do not add COM registration, MSI/installer logic, or registry persistence.
* Do not require Visual C++ redistributables: keep `/MT` (static CRT).
* Do not shell out to tools that may be missing at runtime.
* If a feature needs a temporary file, use `GetTempPathW` and delete it.
* Keep the executable self-contained; new external DLLs are a last resort and
  must be justified.
* Configuration defaults belong in `resources/config/notepad2.ini`; runtime
  writes go to the user's own `.ini`, never to the repository copy.
* The configuration file name follows the executable base name: `notepad2.exe`
  uses `notepad2.ini`. Never hard-code a config file name in new code; derive it
  from `GetModuleFileNameW` so renaming the executable keeps them in sync.

## Command line and startup

* Respect `%APPDATA%` only when the user explicitly opts into per-user settings.
* Handle spaces, Unicode and long paths in argv.
* Do not assume the executable directory is writable; fall back gracefully.

## Release shape

* Targets: x86, x64, arm64, Windows only.
* No signing, no zip packaging, no installer generation as part of the build.
  The deliverable is the executable (plus its default config when needed).
