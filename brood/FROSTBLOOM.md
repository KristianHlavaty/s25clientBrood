# Frostbloom for Winter maps

Enable **Brood environment graphics** in the match settings. The artwork applies to all players on Winter maps. Disabled matches use standard Winter graphics.

## Rebuilding the artwork

The 23 bitmap assets are checked in. To regenerate them from the repository root, install Python with NumPy and Pillow, and Node.js with @napi-rs/canvas available to require. Run the following commands.

```sh
python -B brood/frost_ground.py
python -B brood/frost_flora.py
python -B brood/frost_wildlife.py
```

Package frost0.bmp through frost13.bmp, frost_grow.bmp and bro_icefaun0.bmp through bro_icefaun7.bmp from data/RTTR/assets/base. The flora generator calls frost_trees.cjs and frost_quarry.cjs, checks tree anchors and verifies that quarry stages preserve the remaining stone. The wildlife generator shares the Greenland projection. Atlas rows follow W, NW, NE, E, SE, SW. Columns 0 through 7 cover movement and 8 through 11 cover collapse.

## Wildlife

| Original | Frostbloom |
| --- | --- |
| White rabbit | Lantern mouse |
| Grey rabbit | Frost ant |
| Fox | Crest roadrunner |
| Duck | Ribbon neck |
| Stag | Hoarfrost elk |
| Deer | Rose flamingo |
| Sheep | Masked raccoon |
| Polar bear | Feathered ice T. rex |

The T. rex uses the polar bear slot. Ordinary map loading, random generation and tree spawns omit polar bears. A scenario can place them with SPEC_POLARBEAR on suitable snow. Ducks remain outside the hunter target list. Wildlife sounds and domestic animals are unchanged.
