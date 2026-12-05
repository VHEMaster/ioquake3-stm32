# Asset layout

Copy the original game archives from your installation to `datapack/baseq3/`
and, for Team Arena, `datapack/missionpack/`. Keep the `.pk3` filenames.
`Scripts/Prepare-Assets.ps1` extracts the archives in filename order, with
later packs overriding earlier files. See the [setup commands](../README.md#3-prepare-game-data-and-run-on-pc).

The output root is the desktop executable's runtime directory or `ioquake3/`
on the STM32 microSD. It contains loose game files under `baseq3/` and
optionally `missionpack/`. The script preserves the writable `appdata/`
directory and overlays prepared files onto any existing game folders.

Keep commercial game assets private and do not distribute them with firmware or CI artifacts.
