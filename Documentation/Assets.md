# Asset layout

Both platforms use a directory named ioquake3 (or the desktop executable's runtime directory), containing baseq3, missionpack and appdata. The first two contain **loose** assets, not PK3 archives. The last contains writable per-game configuration and other user data.

The desktop reference build explicitly opts out of the original PK3 checksum presence check. It still contains the original ZIP code and QVM loader; only QVM generation is disabled and native modules are selected at launch. Use this build for local/non-pure development only. The embedded loose-file filesystem and static VM replacement are later work.

The preparation script does not fetch LFS objects, delete existing game data or modify the tracked ZIPs. It overlays extracted files and preserves appdata. The archive layout is not yet verified against the LFS objects.

Keep commercial game assets private and do not distribute them with firmware or CI artifacts.
