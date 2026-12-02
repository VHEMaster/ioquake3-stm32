# ioquake3-stm32

Embedded ioquake3 port for STM32H747I-DISCO, with a desktop reference and test build.

## Source layout

- `ThirdParty/`: pinned upstream source dependencies.
- `Libraries/`: static library build definitions and adapters (planned).
- `Platform/`: host and STM32 platform implementations (planned).
- `Applications/`: desktop and STM32 applications (planned).
- `Tests/`, `Benchmarks/`, `Tools/`, `Scripts/`, `Documentation/`: planned development infrastructure.

## Dependencies

Initialize the registered submodules after cloning:

```sh
git submodule update --init
```

The STM32CubeH7 reference checkout will be kept separate from the standalone middleware checkouts; initialize its nested driver submodules selectively when needed.

## SD card layout

```text
/ioquake3/
    appdata/
    baseq3/
    missionpack/
```

`baseq3` and `missionpack` contain extracted game assets supplied by the user. `appdata` is reserved for writable user data. Native static game modules and loose-file-only asset loading are planned; neither has been implemented yet. Commercial game assets are not distributed in this repository.

This is the upstream dependency import stage, not a buildable port yet.
