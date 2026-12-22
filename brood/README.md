# Brood Swarm v35

Click a player color in the match lobby to see all 11 colors. An X marks each taken color. The pressed button shows the current color. Hover for names and availability.

Click a portrait in the match lobby or Options to see all 16 faces. Hover to see a name, click to select, or press Escape to cancel. The green button marks the current portrait.

This branch contains the standalone Brood client ported to upstream ae98f3f488e688a8d0826e9306087fd374a3c23e. It includes the five original nations and Brood Swarm. Brood uses Roman gameplay with its own graphics, animations, portraits and building entrances.

On a Greenland, Wasteland or Winter map, the host can enable **Brood environment graphics** under Addons → Change Settings, then select Use and Apply. This optional setting starts off and applies to all nations without changing game rules. Use v35 on all multiplayer computers.

Clone with submodules and follow the platform build instructions in the repository README.

```sh
git clone --branch master --recurse-submodules https://github.com/KristianHlavaty/s25clientBrood.git
```

Disable the upstream updater with `-DRTTR_BUILD_UPDATER=OFF`. Keep the complete data/RTTR tree, including brood-standalone and the addon overrides. Supply your own Settlers II DATA and GFX. Use matching builds on every multiplayer peer. A normal Git build can report a different revision from the packaged release.

To regenerate the eight Greenland wildlife sheets, run `python -B brood/wildlife.py` from the repository root with NumPy and Pillow installed. The generator checks frame boundaries, distinct poses and mirrored directions.

Wasteland includes volcanic terrain, six variants per tree species, directional wildlife and a matching lobby preview. See [Wasteland](WASTELAND.md) for asset generation and packaging.

Winter adds Frostbloom terrain, forests, resources and directional wildlife. See [Frostbloom](FROSTBLOOM.md) for generation instructions and habitat details.

The Windows installer source requires a separately prepared package manifest and payload. See the [changelog](CHANGELOG.md) for the bakery, ship and building placement changes.

The v28 placement trial used in-game summer and winter road loops on flat ground. Winery and Storehouse moved. Tannery and Sawmill were checked without moving them.

## Regression tests

Build Test_simple, Test_integration, Test_lua, Test_network and Test_UI. For the optional packed asset checks, set RTTR_BROOD_TEST_ROOT to an installation containing RTTR and your own DATA and GFX. Set RTTR_BROOD_WORKER_MAPPING and RTTR_BROOD_WORKER_FRAMES to the absolute paths of runtime-mapping.tsv and runtime-frames.tsv in this directory. Run Test_UI from the build directory.

The brood-v26 branch preserves the original November source. Use matching master builds when playing together after this merge.
