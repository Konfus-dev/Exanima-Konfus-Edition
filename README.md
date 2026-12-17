# Exanima custom mods (Hearth Loader workspace)

Our own Exanima mods, all built as Hearth Loader mods (Hearth 0.9.32+, Exanima 0.9.5.2 x64).

    sdk/        hearth_sdk.h from Hearth Loader (MIT, ColtonDev) - the mod interface
    mods/<Mod>/ one Hearth mod each: source, <Mod>.hearth.ini, README
    tools/      helpers that aren't mods (Steam launch wrapper)
    docs/specs/ designs
    build.sh    builds every mod into build/HearthLoader/Mods (as players install them)

Mods: `FemaleDerrin` (Derrin as a woman on an existing save, body only),
`Cruor` (Cruor's liquid blood hosted on Hearth). On/off for each in F10 -> Mods.

Mods follow Hearth's rule: never patch the game directly - use Hearth's pointer hooks,
CALL hooks and code patches, its settings pages, keybinds and messages.

Hearth Loader's full source is next door in `../Hearth_Loader-source`; the downloaded
mod archives we use are in `..`.

## Roadmap

1. Repo, build and installers (Windows + Linux) - `docs/plans/2026-12-17-1-repo-build-install.md`
2. Female Derrin - `docs/plans/2026-12-17-2-female-derrin.md`
3. Cruor on Hearth - `docs/plans/2026-12-17-3-cruor-hearth.md`
4. Multiplayer (Unofficial Exanima Multiplayer Mod, Nexus 24) on Hearth - to be designed after 1-3.
