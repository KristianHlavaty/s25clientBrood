// Copyright (C) 2005 - 2021 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "Rect.h"
#include "WineLoader.h"
#include "enum_cast.hpp"
#include "helpers/MultiArray.h"
#include "ogl/glSmartBitmap.h"
#include "resources/ResourceId.h"
#include "gameTypes/BuildingType.h"
#include "gameTypes/Direction.h"
#include "gameTypes/FlagType.h"
#include "gameTypes/GoodTypes.h"
#include "gameTypes/JobTypes.h"
#include "gameTypes/Nation.h"
#include "gameData/AnimalConsts.h"
#include "gameData/Wildlife.h"
#include <boost/filesystem/path.hpp>
#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class ArchiveLoader;
class ArchiveLocator;
class glArchivItem_Bitmap;
class glArchivItem_Bitmap_Player;
class glArchivItem_BitmapBase;
class glArchivItem_Bob;
class glFont;
class glTexturePacker;
class ITexture;
class Log;
class MusicItem;
class RttrConfig;
class SoundEffectItem;
enum class AddonId;

namespace libsiedler2 {
class Archiv;
class ArchivItem;
class ArchivItem_Ini;
class ArchivItem_Palette;
} // namespace libsiedler2

/// Font sizes for which we have glyph sets
enum class FontSize
{
    Small,
    Normal,
    Large
};
constexpr auto maxEnumValue(FontSize)
{
    return FontSize::Large;
}

void addDefaultResourceFolders(const RttrConfig& config, ArchiveLocator& locator,
                               const std::vector<Nation>& usedNations, const std::vector<AddonId>& enabledAddons);

class Loader
{
    /// Struct for storing loaded file entries
    struct FileEntry;

public:
    Loader(Log&, const RttrConfig&);
    ~Loader();

    void initResourceFolders() { initResourceFolders({}, {}); }
    void initResourceFolders(const std::vector<Nation>& usedNations, const std::vector<AddonId>& enabledAddons);

    /// Load general files required also outside of games
    bool loadFilesAtStart();
    bool loadFonts();
    /// Load files required during a game
    bool loadFilesAtGame(const std::string& mapGfxPath, bool isWinterGFX, const std::vector<Nation>& nations,
                         const std::vector<AddonId>& enabledAddons, std::optional<uint64_t> wildlifeMask = std::nullopt,
                         uint16_t extraWildlifeMask = 0, bool zerus = false);
    /// Load all given files with the default palette
    bool loadFiles(const std::vector<std::string>& files);
    bool loadResources(const std::vector<ResourceId>& resources);

    /// Creates archives with empty files for the GUI (for testing purposes)
    void loadDummyGUIFiles();
    void loadDummyMapFiles();
    void loadDummySoundFiles();
    /// Load a file and save it into the loader repo
    bool load(const boost::filesystem::path& path, const libsiedler2::ArchivItem_Palette* palette = nullptr);
    bool load(const ResourceId& resId, const libsiedler2::ArchivItem_Palette* palette = nullptr);
    /// Load a file or directory and its overrides into the archive
    bool load(libsiedler2::Archiv& archive, const boost::filesystem::path& path,
              const libsiedler2::ArchivItem_Palette* palette = nullptr);
    bool load(libsiedler2::Archiv& archive, const ResourceId& resId,
              const libsiedler2::ArchivItem_Palette* palette = nullptr);

    void fillCaches();
    static std::unique_ptr<glArchivItem_Bitmap> extractTexture(const glArchivItem_Bitmap& srcImg, const Rect& rect);
    static std::unique_ptr<libsiedler2::Archiv>
    extractAnimatedTexture(const glArchivItem_Bitmap& srcImg, const Rect& rect, uint8_t startIndex, uint8_t colorCount);

    glArchivItem_Bitmap* getImageN(const ResourceId& file, unsigned nr);
    /// Same as getImageN but returns a ITexture. Note glArchivItem_Bitmap is a ITexture
    ITexture* getTextureN(const ResourceId& file, unsigned nr);
    glArchivItem_Bitmap* getImage(const ResourceId& file, const std::string& name);
    glArchivItem_Bitmap_Player* getPlayerImage(const ResourceId& file, unsigned nr);
    /// Nation-specific working figure art; original resources remain unchanged for other nations.
    glArchivItem_Bitmap_Player* GetWorkImage(Nation nation, const ResourceId& file, unsigned nr);
    glFont* getFont(FontSize);
    libsiedler2::ArchivItem_Palette* getPaletteN(const ResourceId& file, unsigned nr = 0);
    SoundEffectItem* getSoundN(const ResourceId& file, unsigned nr);
    std::string getTextN(const ResourceId& file, unsigned nr);
    libsiedler2::Archiv& getArchive(const ResourceId& file);
    glArchivItem_Bob* getBob(const ResourceId& file);
    glArchivItem_BitmapBase* getNationImageN(Nation nation, unsigned nr);
    glArchivItem_Bitmap* getNationImage(Nation nation, unsigned nr);
    glArchivItem_Bitmap* getNationIcon(Nation nation, BuildingType bld);
    ITexture* getBuildingTex(Nation nation, BuildingType bld);
    glArchivItem_Bitmap_Player* getNationPlayerImage(Nation nation, unsigned nr);
    /// Return the map texture with the given number
    ITexture* getMapTexture(unsigned nr);
    /// Return the more specialized map image. Note: Prefer getMapTexture which also handles (pseudo) player bitmaps
    glArchivItem_Bitmap* getMapImage(unsigned nr);
    glArchivItem_Bitmap* getEnvironmentImage(const ResourceId& file, unsigned nr);
    /// Get the ware symbol texture
    ITexture* getWareTex(GoodType ware);
    /// Get the ware stack texture (lying on ground)
    ITexture* getWareStackTex(GoodType ware);
    /// Get the ware texture when carried by donky
    ITexture* getWareDonkeyTex(GoodType ware);
    /// Get job symbol texture
    ITexture* getJobTex(Job job);
    glArchivItem_Bitmap_Player* getMapPlayerImage(unsigned nr);

    bool isWinterGFX() const { return isWinterGFX_; }

    std::vector<std::unique_ptr<MusicItem>> sng_lst;

    /// Figure animations have 8 frames
    using AnimationSprites = std::array<glSmartBitmap, 8>;
    struct FightSprites
    {
        /// Attack animation
        AnimationSprites attacking;
        // 3 defend animations
        std::array<AnimationSprites, 3> defending;
        /// Sprite for the hit
        glSmartBitmap hit;
    };

    // Brood sheets have a full walk and collapse for each direction. Stock art
    // keeps its original frame count and one undirected corpse (if available).
    static constexpr unsigned broodDeathSteps = 4;
    using AnimalAnimationSprites =
      helpers::EnumArray<std::array<glSmartBitmap, ANIMAL_MAX_ANIMATION_STEPS + broodDeathSteps>, Direction>;
    helpers::EnumArray<AnimalAnimationSprites, Species> animal_cache;
    bool usesBroodWasteland() const { return broodWasteland_; }
    bool usesBroodWinter() const { return broodWinter_; }
    bool usesZerus() const { return extraZerusTrees_ != nullptr; }
    bool usesTreeVariants() const { return usesBroodWasteland() || usesBroodWinter() || usesZerus(); }
    unsigned defaultWildlifeSet() const { return defaultWildlifeSet_; }
    bool usesBroodWildlife() const { return defaultWildlifeSet_ != 0; }
    glSmartBitmap& getAnimalSprite(Species species, Direction dir, unsigned aniFrame, unsigned set = wildlife::setCount)
    {
        if(set < wildlife::setCount && set != defaultWildlifeSet_)
        {
            if(const auto& sprites = extraWildlife_[set][species])
                return (*sprites)[dir][aniFrame];
        }
        return animal_cache[species][dir][aniFrame];
    }
    glSmartBitmap& getDeadAnimalSprite(Species species, Direction dir = Direction::West, unsigned step = broodDeathSteps - 1,
                                       unsigned set = wildlife::setCount)
    {
        if((set < wildlife::setCount ? set : defaultWildlifeSet_) == 0)
            return getAnimalSprite(species, Direction::West, ANIMAL_MAX_ANIMATION_STEPS, 0);
        return getAnimalSprite(species, dir, ANIMAL_MAX_ANIMATION_STEPS + step, set);
    }
    ITexture* getWildlifePreview(unsigned set, Species species, unsigned frame);
    ITexture* getExtraWildlifePreview(unsigned index, unsigned frame);
    glSmartBitmap& getExtraAnimalSprite(unsigned index, Direction dir, unsigned frame)
    {
        return (*optionalAnimals_.at(index))[dir][frame];
    }
    void clearWildlifePreviews();

    glSmartBitmap broodBakeryShell; // Finished walls with empty shelf and unlit oven
    struct BuildingSprites
    {
        glSmartBitmap building, skeleton, door;
    };
    /// Buildings: Nation, Type, Building/Skeleton
    helpers::MultiEnumArray<BuildingSprites, Nation, BuildingType> building_cache;
    /// Flags: Nation, Type, AnimationFrame
    helpers::MultiEnumArray<AnimationSprites, Nation, FlagType> flag_cache;
    /// Military Flags: AnimationFrame
    // AnimationSprites building_flag_cache;
    // A coordinate always selects the same artwork, even after reloading or
    // drawing from fog of war. No simulation randomness or extra save fields.
    static constexpr unsigned treeVariants = 6;
    static unsigned treeHash(unsigned x, unsigned y, unsigned species)
    {
        unsigned key = x * 73856093u ^ y * 19349663u ^ species * 83492791u;
        key ^= key >> 16;
        key *= 0x7feb352du;
        key ^= key >> 15;
        return key;
    }
    static unsigned treeVariant(unsigned x, unsigned y, unsigned species)
    {
        return treeHash(x, y, species) % treeVariants;
    }
    // Six sets of 26 designs, then one short shrub for non-harvestable trees.
    static constexpr unsigned zerusTreeCount = 26 * treeVariants;
    static unsigned zerusTreeRow(unsigned x, unsigned y, unsigned species)
    {
        return species == 5 ? zerusTreeCount : treeHash(x, y, species) % zerusTreeCount;
    }
    // Some Winter maps have almost a single species. Mix the five timber crowns
    // by location, retaining the non-harvestable slot and all simulation types.
    static unsigned winterTree(unsigned x, unsigned y)
    {
        unsigned key = x * 19349663u ^ y * 83492791u ^ 0x7b1d523au;
        key ^= key >> 16;
        key *= 0x846ca68bu;
        key ^= key >> 15;
        const unsigned roll = key % 20;
        return roll < 8 ? 0 : 1 + (roll - 8) / 3;
    }
    using TreePoses = std::array<glSmartBitmap, 15>;
    std::array<TreePoses, 9 * treeVariants> tree_cache;
    TreePoses& treePoses(unsigned type, unsigned x, unsigned y)
    {
        if(usesZerus())
            return treeRow(zerusTreeRow(x, y, type));
        if(usesBroodWinter() && type != 5)
            type = winterTree(x, y);
        const unsigned variant = usesTreeVariants() ? treeVariant(x, y, type) : 0;
        return tree_cache[variant * 9 + type];
    }
    /// Jobs: Nation, Job, Direction, AnimationFrame
    helpers::MultiEnumArray<AnimationSprites, Nation, Job, Direction> bob_jobs_cache;
    helpers::MultiEnumArray<AnimationSprites, Nation, Direction> fat_carrier_cache;
    glSmartBitmap& getBobSprite(Nation nat, Job job, Direction dir, unsigned aniFrame)
    {
        return bob_jobs_cache[nat][job][dir][aniFrame];
    }
    glSmartBitmap& getCarrierBobSprite(Nation nat, bool fat, Direction dir, unsigned aniFrame)
    {
        return fat ? fat_carrier_cache[nat][dir][aniFrame] : bob_jobs_cache[nat][Job::Helper][dir][aniFrame];
    }
    /// Stone: Type, Size
    using GraniteStages = std::array<glSmartBitmap, 6>;
    helpers::EnumArray<GraniteStages, GraniteType> granite_cache;
    static constexpr unsigned zerusQuarryCount = 6;
    static unsigned zerusQuarryRow(unsigned x, unsigned y);
    GraniteStages& graniteStages(GraniteType type, unsigned x, unsigned y);
    /// Grainfield: Type, Size
    helpers::MultiArray<glSmartBitmap, 2, 4> grainfield_cache;
    /// Carrier w/ ware: NormalOrFat, Ware, Direction
    std::array<std::array<helpers::MultiEnumArray<AnimationSprites, GoodType, Direction>, 2>, 2> carrier_cache;
    glSmartBitmap& getCarrierSprite(Nation nation, GoodType ware, bool fat, Direction dir, unsigned aniFrame)
    {
        return carrier_cache[FigureCacheIndex(nation)][fat][ware][dir][aniFrame];
    }
    /// Boundary stones: Nation
    helpers::EnumArray<glSmartBitmap, Nation> boundary_stone_cache;
    /// BoatCarrier: Direction, AnimationFrame
    std::array<std::array<AnimationSprites, 6>, 2> boat_cache;
    glSmartBitmap& getBoatCarrierSprite(Nation nation, Direction dir, unsigned aniFrame)
    {
        return boat_cache[FigureCacheIndex(nation)][rttr::enumCast(dir)][aniFrame];
    }
    /// Donkey: Direction, AnimationFrame
    std::array<AnimationSprites, 6> donkey_cache;
    glSmartBitmap& getDonkeySprite(Direction dir, unsigned aniFrame)
    {
        return donkey_cache[rttr::enumCast(dir)][aniFrame];
    }
    /// Gateway: AnimationFrame
    std::array<glSmartBitmap, 5> gateway_cache;
    /// Fight animations for each nation, soldier type and left/right
    helpers::EnumArray<helpers::MultiArray<FightSprites, NUM_SOLDIER_RANKS, 2>, Nation> fight_cache;

private:
    /// Load all sounds
    bool loadSounds();

    template<typename T>
    bool loadImpl(const T& resIdOrPath, const libsiedler2::ArchivItem_Palette* palette);

    Log& logger_;
    const RttrConfig& config_;
    std::unique_ptr<ArchiveLocator> archiveLocator_;
    std::unique_ptr<ArchiveLoader> archiveLoader_;
    std::map<ResourceId, FileEntry> files_;
    std::vector<glFont> fonts;

    bool broodWasteland_ = false;
    bool broodWinter_ = false;
    std::unique_ptr<TreePoses[]> extraZerusTrees_;
    // The first two designs occupy the standard granite slots.
    std::unique_ptr<std::array<GraniteStages, zerusQuarryCount - 2>> extraZerusQuarries_;
    unsigned treeRowCount() const { return usesZerus() ? zerusTreeCount + 1 : 9 * treeVariants; }
    TreePoses& treeRow(unsigned row)
    {
        return row < tree_cache.size() ? tree_cache[row] : extraZerusTrees_[row - tree_cache.size()];
    }
    unsigned defaultWildlifeSet_ = 0;
    uint64_t wildlifeMask_ = 0;
    std::array<helpers::EnumArray<std::unique_ptr<AnimalAnimationSprites>, Species>, wildlife::setCount> extraWildlife_;
    uint16_t optionalAnimalMask_ = 0;
    std::array<std::unique_ptr<AnimalAnimationSprites>, 10> optionalAnimals_;
    ITexture* previewAnimal(unsigned set, Species species, unsigned frame, std::optional<unsigned> extra);
    struct WildlifePreviews;
    std::unique_ptr<WildlifePreviews> wildlifePreviews_;
    bool isWinterGFX_;
    helpers::EnumArray<libsiedler2::Archiv*, Nation> nation_gfx;
    helpers::EnumArray<libsiedler2::Archiv*, Nation> nationIcons_;
    libsiedler2::Archiv* map_gfx;
    std::vector<std::unique_ptr<glArchivItem_Bitmap>> broodEnvironment_;
    std::map<std::pair<ResourceId, unsigned>, std::unique_ptr<glArchivItem_Bitmap>> broodObjects_;
    std::unique_ptr<glTexturePacker> stp;
    std::unique_ptr<glTexturePacker> wildlifePacker_;
};

///////////////////////////////////////////////////////////////////////////////
Loader& getGlobalLoader();
#define LOADER getGlobalLoader()

// Helper macros for easy access to fonts
#define SmallFont (LOADER.getFont(FontSize::Small))
#define NormalFont (LOADER.getFont(FontSize::Normal))
#define LargeFont (LOADER.getFont(FontSize::Large))
