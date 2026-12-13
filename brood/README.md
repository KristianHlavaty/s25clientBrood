# Brood Swarm v26

This branch contains the standalone Brood client ported to upstream ae98f3f488e688a8d0826e9306087fd374a3c23e. It includes the five original nations and Brood Swarm. Brood uses Roman gameplay with its own graphics, animations, portraits and building entrances.

Clone with submodules and follow the platform build instructions in the repository README.

```sh
git clone --branch master --recurse-submodules https://github.com/KristianHlavaty/s25clientBrood.git
```

Disable the upstream updater with `-DRTTR_BUILD_UPDATER=OFF`. Keep the complete data/RTTR tree, including brood-standalone and the addon overrides. Supply your own Settlers II DATA and GFX. Use matching builds on every multiplayer peer. A normal Git build can report a different revision from the packaged v26 release.

The Windows installer source requires a separately prepared package manifest and payload. The [v26 changes](CHANGELOG.md) describe the last placement update. Earlier graphics and naval changes are included in the branch.

The original v26 build passed 448 tests and two 20,000-frame multiplayer runs on one PC with mock graphics. Live worker entrance checks remain unconfirmed.

## Regression tests

Build Test_simple, Test_integration, Test_lua, Test_network and Test_UI. For the optional packed asset checks, set RTTR_BROOD_TEST_ROOT to an installation containing RTTR and your own DATA and GFX. Set RTTR_BROOD_WORKER_MAPPING and RTTR_BROOD_WORKER_FRAMES to the absolute paths of runtime-mapping.tsv and runtime-frames.tsv in this directory. Run Test_UI from the build directory.

The brood-v26 branch preserves the original November source. Use matching master builds when playing together after this merge.
