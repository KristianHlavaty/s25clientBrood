# Brood Wasteland implementation plan

1. Use the existing Brood environment graphics match option. Select Wasteland art by landscape and map archive. Keep the Greenland wildlife switch separate. Preserve ordinary Wasteland and Winter, the simulation, saves and networking.
2. Draw continuous living ground, flowering spore beds, two ash steppes, sand, ridges, high pasture and plateaus. Keep original lava, stone islands and their animation. Use red ash, dark basalt and subdued green water. Animate individual leaf tips with the trunk anchored. Stagger eight poses over 1.73 to 2.36 seconds according to position. Match terrain fringes, road types and the in-game minimap.
3. Populate the atlas with nine species. Each row has eight idle poses, three growth poses and four falling poses. Keep the original root and shadow registration, woodcutter timing, stump 531 and the decorative non-timber slot 5. Add small flora, field stages, depleted quarry stages and dead trees. Recolor spires and selected existing props.
4. Verify asset loading with the option off, on and off again. Compare PikeAndPoke at matching coordinates. Use a staged clearing to display every tree and run a woodcutter through return with a log. Review terrain seams and animation at native scale.
5. Run `python -B brood/char_wildlife.py` from the source root with NumPy and Pillow. Include `bro_ashfaun0.bmp` through `bro_ashfaun7.bmp` in RTTR/assets/base. Wasteland uses these sheets only with Brood graphics enabled. Greenland retains its separate artwork. The polar bear remains snow-only. Each sheet has six directions with eight movement frames and four collapse frames. Run BroodSwarmRuntimeAssets with RTTR_BROOD_TEST_ROOT pointing to a complete installation.

## Rebuilding and packaging

Run `python brood/char_ground.py` and `python -B brood/char_flora.py` from the source root with NumPy and Pillow. Include all fourteen `ch_*.bmp` files and `char_grow.bmp` in RTTR/assets/base in both runtime and release manifests. The old v30 manifest omits them. The sprite generator requires Node.js and @napi-rs/canvas 0.1.100. The approved designs in archive order are E, H, A, B, F, D, G, I and J. Slot zero is the Cinder palm. The 30-column plant sheet has 96 x 88 cells anchored at (30,68). After the first 135 tree poses come IDs 500 through 559 excluding 528-530 and 547-549, followed by mis1bobs 20 and 22.

The preview uses a standard client. Instrumentation for gameplay captures is separate from the shipping code.

## Quarry

The two granite families use option D and its horizontal reflection. Each starts at state 5. The stonemason reduces the state by one on each visit and removes state 0 on the final visit. Keep the facet coordinates, grain and palette fixed while removing shards. Rebuild with the plant sheet command above. The generator checks both sequences for strict silhouette containment.

## Forest variants

Cells 195 through 869 hold five additional sets of nine species, with 15 poses per species. The first 195 cells retain the original ordering, including the quarry. The sheet must be 2880 by 2552. Update the executable and sheet together.

The coordinate and species select a stable variant for saplings, mature trees, felling, fallen trunks and fog of war. Existing games need no new saved fields. The first design is the original. The other five use fixed seeds and distinct crown, trunk and palette settings. Keep the same seed across poses. The decorative shelf fungus stays non-timber.

## Lobby and terrain variety

The match lobby shares BroodMinimap.h with the in-game minimap. Toggle Brood graphics on a Wasteland map and check the water, pasture, trees and quarry sites. Disabling restores the stock palette. Preselection, Greenland and Winter lobby maps stay stock.

The first pasture, ridge and dune retain their original texture names. Ship ch_coil2, ch_coil3, ch_ridge2, ch_ridge3, ch_ridge4 and ch_dune2 alongside them. The generator appends variants after the original materials to preserve the random sequence. Keep the two dune edge masks on the sandy path. No map data, terrain properties or save format changed.
