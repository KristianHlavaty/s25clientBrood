// Copyright (C) 2005 - 2026 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

///////////////////////////////////////////////////////////////////////////////

#include "Loader.h"
#include "LeatherLoader.h"
#include "ListDir.h"
#include "RttrConfig.h"
#include "Settings.h"
#include "Timer.h"
#include "WineLoader.h"
#include "addons/const_addons.h"
#include "commonDefines.h"
#include "convertSounds.h"
#include "files.h"
#include "helpers/EnumRange.h"
#include "helpers/Range.h"
#include "helpers/containerUtils.h"
#include "ogl/MusicItem.h"
#include "ogl/ProjectedShadow.h"
#include "ogl/SoundEffectItem.h"
#include "ogl/glArchivItem_Bitmap_Player.h"
#include "ogl/glArchivItem_Bitmap_RLE.h"
#include "ogl/glArchivItem_Bitmap_Raw.h"
#include "ogl/glArchivItem_Bob.h"
#include "ogl/glArchivItem_Sound_Wave.h"
#include "ogl/glFont.h"
#include "ogl/glSmartBitmap.h"
#include "ogl/glTexturePacker.h"
#include "resources/ArchiveLoader.h"
#include "resources/ArchiveLocator.h"
#include "resources/ResolvedFile.h"
#include "gameTypes/Direction.h"
#include "gameTypes/DirectionToImgDir.h"
#include "gameData/JobConsts.h"
#include "gameData/MilitaryConsts.h"
#include "gameData/NationConsts.h"
#include "gameData/Wildlife.h"
#include "libsiedler2/ArchivItem_Font.h"
#include "libsiedler2/ArchivItem_Palette.h"
#include "libsiedler2/ArchivItem_PaletteAnimation.h"
#include "libsiedler2/ArchivItem_Text.h"
#include "libsiedler2/ErrorCodes.h"
#include "libsiedler2/PixelBufferBGRA.h"
#include "libsiedler2/PixelBufferPaletted.h"
#include "libsiedler2/libsiedler2.h"
#include "s25util/Log.h"
#include "s25util/StringConversion.h"
#include "s25util/System.h"
#include "s25util/strAlgos.h"
#include <boost/filesystem.hpp>
#include <boost/pointer_cast.hpp>
#include <boost/range/adaptor/map.hpp>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <iomanip>
#include <iterator>
#include <memory>
#include <sstream>
#include <stdexcept>

struct Loader::FileEntry
{
    libsiedler2::Archiv archive;
    /// List of files used to build this archive
    ResolvedFile resolvedFile;
};

template<typename T>
static T convertChecked(libsiedler2::ArchivItem* item)
{
    T res = dynamic_cast<T>(item);
    RTTR_Assert(!item || res);
    return res;
}

struct Loader::WildlifePreviews
{
    using Frames = std::array<std::unique_ptr<glArchivItem_Bitmap_Raw>, ANIMAL_MAX_ANIMATION_STEPS>;
    std::array<helpers::EnumArray<Frames, Species>, wildlife::setCount> frames;
    std::array<helpers::EnumArray<bool, Species>, wildlife::setCount> attempted{};
    std::array<Frames, 10> optionalFrames;
    std::array<bool, 10> optionalAttempted{};
    libsiedler2::Archiv original;
    bool triedOriginal = false;
};

Loader::Loader(Log& logger, const RttrConfig& config)
    : logger_(logger), config_(config), archiveLocator_(std::make_unique<ArchiveLocator>(logger)),
      archiveLoader_(std::make_unique<ArchiveLoader>(logger)), isWinterGFX_(false), nation_gfx(), nationIcons_(),
      map_gfx(nullptr), stp(nullptr)
{}

Loader::~Loader() = default;

void Loader::initResourceFolders(const std::vector<Nation>& usedNations, const std::vector<AddonId>& enabledAddons)
{
    addDefaultResourceFolders(config_, *archiveLocator_, usedNations, enabledAddons);
}

glArchivItem_Bitmap* Loader::getImageN(const ResourceId& file, unsigned nr)
{
    return convertChecked<glArchivItem_Bitmap*>(files_[file].archive[nr]);
}

ITexture* Loader::getTextureN(const ResourceId& file, unsigned nr)
{
    // Static decorations and harvested vines use ITexture, including scripted
    // player images which cannot be downcast to a regular bitmap.
    if(!broodObjects_.empty())
    {
        const auto it = broodObjects_.find({file, nr});
        if(it != broodObjects_.end())
            return it->second.get();
    }
    return convertChecked<ITexture*>(files_[file].archive[nr]);
}

glArchivItem_Bitmap* Loader::getImage(const ResourceId& file, const std::string& name)
{
    return convertChecked<glArchivItem_Bitmap*>(files_[file].archive.find(name));
}

glArchivItem_Bitmap_Player* Loader::getPlayerImage(const ResourceId& file, unsigned nr)
{
    return convertChecked<glArchivItem_Bitmap_Player*>(files_[file].archive[nr]);
}

glArchivItem_Bitmap_Player* Loader::GetWorkImage(Nation nation, const ResourceId& file, unsigned nr)
{
    if(IsBroodNation(nation))
    {
        glArchivItem_Bitmap_Player* sprite = nullptr;
        if(file == ResourceId("rom_bobs")) sprite = getPlayerImage(ResourceId("bro_work"), nr);
        else if(file == ResourceId("wine_bobs")) sprite = getPlayerImage(ResourceId("bro_wine"), nr);
        else if(file == ResourceId("leather_bobs")) sprite = getPlayerImage(ResourceId("bro_leather"), nr);
        else if(file == ResourceId("charburner_bobs")) sprite = getPlayerImage(ResourceId("bro_charburner"), nr);
        if(sprite)
        {
            sprite->EnableProjectedWorkShadow(getPaletteN("pal5"));
            return sprite;
        }
    }
    return getPlayerImage(file, nr);
}

glFont* Loader::getFont(FontSize size)
{
    return fonts.empty() ? nullptr : &fonts[static_cast<unsigned>(size)];
}

libsiedler2::ArchivItem_Palette* Loader::getPaletteN(const ResourceId& file, unsigned nr)
{
    return dynamic_cast<libsiedler2::ArchivItem_Palette*>(files_[file].archive[nr]);
}

SoundEffectItem* Loader::getSoundN(const ResourceId& file, unsigned nr)
{
    return dynamic_cast<SoundEffectItem*>(files_[file].archive[nr]);
}

std::string Loader::getTextN(const ResourceId& file, unsigned nr)
{
    auto* archive = dynamic_cast<libsiedler2::ArchivItem_Text*>(files_[file].archive[nr]);
    return archive ? archive->getText() : "text missing";
}

libsiedler2::Archiv& Loader::getArchive(const ResourceId& file)
{
    RTTR_Assert(helpers::contains(files_, file));
    return files_[file].archive;
}

glArchivItem_Bob* Loader::getBob(const ResourceId& file)
{
    return dynamic_cast<glArchivItem_Bob*>(files_[file].archive.get(0));
}

glArchivItem_BitmapBase* Loader::getNationImageN(Nation nation, unsigned nr)
{
    return dynamic_cast<glArchivItem_BitmapBase*>(nation_gfx[nation]->get(nr));
}

glArchivItem_Bitmap* Loader::getNationImage(Nation nation, unsigned nr)
{
    return checkedCast<glArchivItem_Bitmap*>(getNationImageN(nation, nr));
}

glArchivItem_Bitmap* Loader::getNationIcon(Nation nation, BuildingType bld)
{
    if(bld == BuildingType::Charburner)
        return LOADER.getImageN("charburner", rttr::enumCast(nation) * 8 + 8);
    else
        return convertChecked<glArchivItem_Bitmap*>(nationIcons_[nation]->get(rttr::enumCast(bld)));
}

ITexture* Loader::getBuildingTex(Nation nation, BuildingType bld)
{
    if(bld == BuildingType::Charburner)
    {
        unsigned id = rttr::enumCast(nation) * 8;
        return getImageN("charburner", id + (isWinterGFX_ ? 6 : 1));
    } else
        return checkedCast<ITexture*>(getNationImage(nation, 250 + rttr::enumCast(bld) * 5));
    return nullptr;
}

glArchivItem_Bitmap_Player* Loader::getNationPlayerImage(Nation nation, unsigned nr)
{
    return checkedCast<glArchivItem_Bitmap_Player*>(getNationImageN(nation, nr));
}

glArchivItem_Bitmap* Loader::getMapImage(unsigned nr)
{
    if(nr < broodEnvironment_.size() && broodEnvironment_[nr])
        return broodEnvironment_[nr].get();
    return convertChecked<glArchivItem_Bitmap*>(map_gfx->get(nr));
}

glArchivItem_Bitmap* Loader::getEnvironmentImage(const ResourceId& file, unsigned nr)
{
    const auto it = broodObjects_.find({file, nr});
    return it == broodObjects_.end() ? getImageN(file, nr) : it->second.get();
}

ITexture* Loader::getMapTexture(unsigned nr)
{
    if(nr < broodEnvironment_.size() && broodEnvironment_[nr])
        return broodEnvironment_[nr].get();
    return convertChecked<ITexture*>(map_gfx->get(nr));
}

ITexture* Loader::getWareTex(GoodType ware)
{
    if(wineaddon::isWineAddonGoodType(ware))
        return wineaddon::getWareTex(ware);
    else if(leatheraddon::isLeatherAddonGoodType(ware))
        return leatheraddon::getWareTex(ware);
    else
        return getMapTexture(WARES_TEX_MAP_OFFSET + rttr::enumCast(ware));
}

ITexture* Loader::getWareStackTex(GoodType ware)
{
    if(wineaddon::isWineAddonGoodType(ware))
        return wineaddon::getWareStackTex(ware);
    else if(leatheraddon::isLeatherAddonGoodType(ware))
        return leatheraddon::getWareStackTex(ware);
    else
        return getMapTexture(WARE_STACK_TEX_MAP_OFFSET + rttr::enumCast(ware));
}

ITexture* Loader::getWareDonkeyTex(GoodType ware)
{
    if(wineaddon::isWineAddonGoodType(ware))
        return wineaddon::getWareDonkeyTex(ware);
    if(leatheraddon::isLeatherAddonGoodType(ware))
        return leatheraddon::getWareDonkeyTex(ware);
    else
        return getMapTexture(WARES_DONKEY_TEX_MAP_OFFSET + rttr::enumCast(ware));
}

ITexture* Loader::getJobTex(Job job)
{
    if(wineaddon::isWineAddonJobType(job))
        return wineaddon::getJobTex(job);
    else if(leatheraddon::isLeatherAddonJobType(job))
        return leatheraddon::getJobTex(job);
    else
        return (job == Job::CharBurner) ? getTextureN("io_new", 5) : getMapTexture(2300 + rttr::enumCast(job));
}

glArchivItem_Bitmap_Player* Loader::getMapPlayerImage(unsigned nr)
{
    return convertChecked<glArchivItem_Bitmap_Player*>(map_gfx->get(nr));
}

/**
 *  Load general files required also outside of games
 *
 *  @return @p true on success, @p false on error.
 */
bool Loader::loadFilesAtStart()
{
    namespace res = s25::resources;
    // Palettes
    if(!loadFiles({res::pal5, res::pal6, res::pal7, res::paletti0, res::paletti1, res::paletti8})
       || !load(ResourceId("colors")))
        return false;

    if(!loadFonts())
        return false;

    std::vector<std::string> files = {res::resource,
                                      res::io,                       // Menu graphics
                                      res::setup013, res::setup015}; // Backgrounds for options and free play

    const std::array<bfs::path, 2> loadScreenFolders{config_.expandPath(s25::folders::loadScreens),
                                                     config_.expandPath(s25::folders::loadScreensMissions)};
    for(const std::string& loadScreenId : LOAD_SCREENS)
    {
        const std::string filename = s25util::toUpper(loadScreenId) + ".LBM";
        if(exists(loadScreenFolders[0] / filename))
            files.push_back((loadScreenFolders[0] / filename).string());
        else
            files.push_back((loadScreenFolders[1] / filename).string());
    }

    if(!loadFiles(files))
        return false;

    if(!loadSounds())
        return false;

    return loadResources({"io_new", "client", "languages", "logo", "menu", "rttr"});
}

bool Loader::loadSounds()
{
    if(!load(config_.expandPath(s25::files::soundOrig)))
        return false;
    const Timer timer(true);
    logger_.write(_("Starting sound conversion: "));
    try
    {
        convertSounds(getArchive("sound"), config_.expandPath(s25::files::soundScript));
    } catch(const std::runtime_error& e)
    {
        logger_.write(_("failed: %1%\n")) % e.what();
        return false;
    }
    using namespace std::chrono;
    logger_.write(_("done in %ums\n")) % duration_cast<milliseconds>(timer.getElapsed()).count();

    const bfs::path oggPath = config_.expandPath(s25::folders::sng);
    std::vector<bfs::path> oggFiles = listDir(oggPath, "ogg");

    sng_lst.reserve(oggFiles.size());
    for(const auto& oggFile : oggFiles)
    {
        try
        {
            libsiedler2::Archiv sng = archiveLoader_->loadFileOrDir(oggFile);
            auto music = boost::dynamic_pointer_cast<MusicItem>(sng.release(0));
            if(music)
                sng_lst.emplace_back(std::move(music));
            else
                logger_.write(_("WARNING: Found invalid music item for %1%\n")) % oggFile;
        } catch(const LoadError&)
        {
            return false;
        }
    }

    if(sng_lst.empty())
    {
        logger_.write(_("WARNING: Did not find the music files.\n\tYou have to run the updater once or copy the .ogg "
                        "files manually to %1% or you won't be able to hear the music.\n"))
          % oggPath;
    }

    return true;
}

bool Loader::loadFonts()
{
    if(!load(ResourceId("fonts"), getPaletteN("pal5")))
        return false;
    fonts.clear();
    const auto& loadedFonts = getArchive("fonts");
    for(const auto i : helpers::enumRange<FontSize>())
    {
        const auto* curFont = dynamic_cast<const libsiedler2::ArchivItem_Font*>(loadedFonts[rttr::enumCast(i)]);
        if(!curFont)
        {
            logger_.write(_("Unable to load font at index %1%\n")) % rttr::enumCast(i);
            return false;
        }
        fonts.emplace_back(*curFont);
    }
    return true;
}

void Loader::loadDummyGUIFiles()
{
    // Palettes
    {
        auto palette = std::make_unique<libsiedler2::ArchivItem_Palette>();
        for(const auto i : helpers::range(256))
            palette->set(i, libsiedler2::ColorRGB(42, 137, i));
        files_["pal5"].archive.pushC(*palette);
        // Player color palette
        for(const auto i : helpers::range(128, 128 + libsiedler2::ArchivItem_Bitmap_Player::numPlayerClrs))
            palette->set(i, libsiedler2::ColorRGB(i, i, i));
        files_["colors"].archive.push(std::move(palette));
    }
    // GUI elements
    libsiedler2::Archiv& resource = files_["resource"].archive;
    resource.alloc(57);
    for(const auto id : helpers::range(4u, 36u))
    {
        auto bmp = std::make_unique<glArchivItem_Bitmap_RLE>();
        libsiedler2::PixelBufferBGRA buffer(1, 1);
        bmp->create(buffer);
        resource.set(id, std::move(bmp));
    }
    for(const auto id : helpers::range(36u, 57u))
    {
        auto bmp = std::make_unique<glArchivItem_Bitmap_Raw>();
        libsiedler2::PixelBufferBGRA buffer(1, 1);
        bmp->create(buffer);
        resource.set(id, std::move(bmp));
    }
    libsiedler2::Archiv& io = files_["io"].archive;
    for([[maybe_unused]] const auto id : helpers::range(264u))
    {
        auto bmp = std::make_unique<glArchivItem_Bitmap_Raw>();
        libsiedler2::PixelBufferBGRA buffer(1, 1);
        bmp->create(buffer);
        io.push(std::move(bmp));
    }
    libsiedler2::Archiv& io_new = files_["io_new"].archive;
    for([[maybe_unused]] const auto id : helpers::range(24u))
    {
        auto bmp = std::make_unique<glArchivItem_Bitmap_Raw>();
        libsiedler2::PixelBufferBGRA buffer(1, 1);
        bmp->create(buffer);
        io_new.push(std::move(bmp));
    }
    // Fonts
    auto* palette = getPaletteN("colors");
    libsiedler2::PixelBufferBGRA buffer(15, 16);
    for(const auto i : helpers::enumRange<FontSize>())
    {
        auto font = std::make_unique<libsiedler2::ArchivItem_Font>();
        const auto offset = rttr::enumCast(i) * (helpers::MaxEnumValue_v<FontSize> + 1);
        const unsigned dx = 9 + offset;
        const unsigned dy = 10 + offset;
        font->setDx(dx);
        font->setDy(dy);
        font->alloc(255);
        for(const auto id : helpers::range(0x20u, 255u))
        {
            auto bmp = std::make_unique<glArchivItem_Bitmap_Player>();
            bmp->create(dx, dy, buffer, palette, 0);
            font->set(id, std::move(bmp));
        }
        fonts.emplace_back(*font);
    }
}

void Loader::loadDummyMapFiles()
{
    libsiedler2::Archiv& map = files_["map_0_z"].archive;
    if(!map.empty())
        return;
    const auto pushRange = [&map](unsigned from, unsigned to) {
        map.allocInc(to - map.size() + 1);
        libsiedler2::PixelBufferBGRA buffer(1, 1);
        for(const auto i : helpers::range(from, to + 1))
        {
            auto bmp = std::make_unique<glArchivItem_Bitmap_Raw>();
            bmp->create(buffer);
            map.set(i, std::move(bmp));
        };
    };
    broodWasteland_ = false;
    broodWinter_ = false;
    extraZerusTrees_.reset();
    extraZerusQuarries_.reset();
    defaultWildlifeSet_ = 0;
    wildlifeMask_ = 0;
    optionalAnimalMask_ = 0;
    broodEnvironment_.clear();
    broodObjects_.clear();
    map_gfx = &map;

    // Some ID ranges as found in map_0_z.lst
    pushRange(20, 23);
    pushRange(40, 46);
    pushRange(50, 55);
    pushRange(59, 67);
    pushRange(200, 282);
    pushRange(290, 334);
    pushRange(350, 432);
    pushRange(440, 484);
    pushRange(500, 527);
    pushRange(560, 561);
    pushRange(900, 947); // Figure shadows

    for(const auto j : helpers::range(0, 6))
    {
        libsiedler2::Archiv& bobs = files_[ResourceId("mis" + std::to_string(j) + "bobs")].archive;
        libsiedler2::PixelBufferBGRA buffer(1, 1);
        for([[maybe_unused]] const auto i : helpers::range(0, 11))
        {
            auto bmp = std::make_unique<glArchivItem_Bitmap_Raw>();
            bmp->create(buffer);
            bobs.push(std::move(bmp));
        }
    }
}

void Loader::loadDummySoundFiles()
{
    libsiedler2::Archiv& archive = files_["sound"].archive;
    archive.alloc(116);
    for(const auto id : helpers::range<unsigned>(51u, archive.size()))
    {
        auto snd = std::make_unique<glArchivItem_Sound_Wave>();
        archive.set(id, std::move(snd));
    }
}

namespace {
// Match only known PAL5 leaf, blossom and granite colors. Keep bark, outlines, shadows,
// transparency and any custom colors from user overrides unchanged.
using PaletteRamp = std::array<libsiedler2::ColorRGB, 8>;
constexpr PaletteRamp green = {{{0, 63, 23}, {7, 87, 23}, {15, 111, 19}, {39, 135, 27},
                             {75, 159, 43}, {115, 183, 63}, {155, 207, 87}, {203, 235, 115}}};
constexpr PaletteRamp jungle = {{{12, 39, 17}, {15, 58, 18}, {27, 84, 23}, {46, 111, 22},
                                {78, 136, 25}, {116, 159, 37}, {158, 186, 55}, {205, 217, 96}}};
constexpr PaletteRamp jungleStone = {{{35, 39, 35}, {55, 63, 55}, {87, 86, 74}, {115, 103, 87},
                                     {135, 123, 107}, {159, 147, 131}, {199, 191, 175}, {219, 211, 199}}};
constexpr PaletteRamp winterFoliage = {{{49, 49, 72}, {69, 66, 87}, {87, 91, 112}, {106, 125, 141},
                                       {135, 158, 169}, {170, 192, 204}, {210, 221, 235}, {246, 250, 255}}};
constexpr PaletteRamp plum = {{{52, 28, 54}, {75, 40, 74}, {101, 55, 94}, {129, 72, 108},
                            {157, 94, 117}, {184, 122, 129}, {214, 157, 135}, {235, 193, 148}}};
constexpr PaletteRamp teal = {{{18, 42, 52}, {24, 61, 72}, {35, 83, 89}, {50, 105, 107},
                            {74, 129, 125}, {109, 151, 132}, {151, 174, 136}, {201, 202, 152}}};
constexpr PaletteRamp amber = {{{57, 34, 42}, {81, 47, 49}, {106, 62, 54}, {135, 82, 62},
                             {166, 106, 68}, {192, 137, 83}, {216, 170, 110}, {239, 202, 144}}};

constexpr PaletteRamp graniteGrey = {{{35, 39, 35}, {55, 63, 55}, {79, 87, 79}, {107, 111, 107},
                                   {131, 139, 131}, {159, 163, 159}, {183, 187, 183}, {211, 215, 211}}};
constexpr PaletteRamp graniteSun = {{{99, 87, 75}, {115, 103, 87}, {135, 123, 107}, {159, 147, 131},
                                  {179, 167, 151}, {199, 191, 175}, {219, 211, 199}, {243, 235, 223}}};
constexpr PaletteRamp slate = {{{37, 29, 47}, {59, 49, 73}, {82, 70, 97}, {109, 94, 122},
                             {141, 121, 151}, {166, 149, 176}, {195, 176, 199}, {219, 207, 220}}};
constexpr PaletteRamp roseGold = {{{91, 67, 87}, {119, 87, 102}, {144, 106, 113}, {170, 127, 125},
                                {192, 151, 139}, {216, 177, 152}, {233, 202, 174}, {250, 229, 207}}};

// Retain the yellow grain heads, timber and fruit by mapping only the green leaf ramp.
constexpr PaletteRamp grain = {{{55, 27, 49}, {82, 39, 67}, {110, 53, 78}, {147, 73, 89},
                                {184, 98, 98}, {211, 133, 111}, {235, 169, 123}, {251, 205, 150}}};
constexpr PaletteRamp vine = {{{22, 32, 45}, {31, 54, 68}, {42, 78, 89}, {57, 107, 108},
                               {86, 142, 131}, {131, 171, 148}, {177, 200, 167}, {217, 222, 181}}};
// Shore rocks and mission ruins also use PAL5's olive shades.
constexpr libsiedler2::ColorRGB olive[] = {{19, 51, 0}, {23, 59, 0}, {31, 71, 0}, {39, 79, 0}, {47, 91, 7},
                                           {55, 103, 7}, {67, 115, 11}, {75, 123, 15}, {91, 135, 19}, {103, 147, 23},
                                           {115, 159, 31}, {127, 167, 35}, {139, 179, 43}, {151, 191, 51}, {167, 203, 59}};
static_assert(std::size(olive) <= 2 * teal.size());
constexpr PaletteRamp volcanic = {{{27, 21, 25}, {40, 30, 34}, {58, 38, 41}, {79, 48, 47},
                                   {112, 55, 46}, {149, 67, 45}, {188, 87, 54}, {227, 144, 86}}};
enum class SpriteKind { Foliage, Blossom, Granite, Moss, Spire };

std::unique_ptr<glArchivItem_Bitmap> tintEnvironment(const glArchivItem_Bitmap& source, const PaletteRamp& ramp,
                                                    SpriteKind kind)
{
    libsiedler2::PixelBufferBGRA pixels(source.getWidth(), source.getHeight());
    if(source.print(pixels))
        return nullptr;
    bool changed = false;
    for(auto& pixel : pixels.getPixels())
    {
        if(!pixel.getAlpha())
            continue;
        const libsiedler2::ColorRGB color = pixel;
        const auto replace = [&](const PaletteRamp& from, const PaletteRamp& to) {
            const auto it = std::find(from.begin(), from.end(), color);
            if(it == from.end())
                return false;
            pixel = libsiedler2::ColorBGRA(to[it - from.begin()], pixel.getAlpha());
            changed = true;
            return true;
        };
        if(kind == SpriteKind::Spire)
        {
            const unsigned light = (pixel.getRed() + pixel.getGreen() * 2 + pixel.getBlue()) / 4;
            pixel = libsiedler2::ColorBGRA(ramp[light / 32], pixel.getAlpha());
            changed = true;
        } else if(kind == SpriteKind::Granite)
        {
            if(!replace(graniteGrey, slate))
                replace(graniteSun, roseGold);
        } else if(kind == SpriteKind::Moss)
        {
            if(replace(green, ramp))
                continue;
            const auto shade = std::find(std::begin(olive), std::end(olive), color);
            if(shade == std::end(olive))
                continue;
            pixel = libsiedler2::ColorBGRA(ramp[(shade - std::begin(olive)) / 2], pixel.getAlpha());
            changed = true;
        } else if(!replace(green, ramp) && kind == SpriteKind::Blossom)
        {
            constexpr libsiedler2::ColorRGB blossom[] = {{91, 15, 7}, {135, 0, 0}, {195, 35, 35},
                                                         {223, 99, 99}, {255, 179, 179}};
            const auto petal = std::find(std::begin(blossom), std::end(blossom), color);
            if(petal == std::end(blossom))
                continue;
            pixel = libsiedler2::ColorBGRA(amber[1 + (petal - blossom) * 3 / 2], pixel.getAlpha());
            changed = true;
        }
    }
    if(!changed)
        return nullptr;
    auto result = std::make_unique<glArchivItem_Bitmap_Raw>();
    if(result->create(pixels))
        return nullptr;
    result->setNx(source.getNx());
    result->setNy(source.getNy());
    return result;
}

// RGBA frames include their own contact shadows. Rows follow Direction directly,
// unlike stock MAP sprites which begin with East. Columns 8..11 are the collapse.
constexpr helpers::EnumArray<ResourceId, Species> wildlifeSheets{
  {"bro_faun0", "bro_faun1", "bro_faun2", "bro_faun3", "bro_faun4", "bro_faun5", "bro_faun6", "bro_faun7"}};
constexpr helpers::EnumArray<ResourceId, Species> ashWildlifeSheets{
  {"bro_ashfaun0", "bro_ashfaun1", "bro_ashfaun2", "bro_ashfaun3",
   "bro_ashfaun4", "bro_ashfaun5", "bro_ashfaun6", "bro_ashfaun7"}};
constexpr helpers::EnumArray<ResourceId, Species> frostWildlifeSheets{
  {"bro_icefaun0", "bro_icefaun1", "bro_icefaun2", "bro_icefaun3",
   "bro_icefaun4", "bro_icefaun5", "bro_icefaun6", "bro_icefaun7"}};
constexpr helpers::EnumArray<ResourceId, Species> jungleWildlifeSheets{
  {"bro_jngfaun0", "bro_jngfaun1", "bro_jngfaun2", "bro_jngfaun3",
   "bro_jngfaun4", "bro_jngfaun5", "bro_jngfaun6", "bro_jngfaun7"}};

const ResourceId& wildlifeSheet(unsigned set, Species species)
{
    // The original set at index zero is drawn from the map archive.
    constexpr std::array sheets{&wildlifeSheets, &ashWildlifeSheets, &frostWildlifeSheets, &jungleWildlifeSheets};
    static_assert(sheets.size() + 1 == wildlife::setCount);
    RTTR_Assert(set > 0 && set < wildlife::setCount);
    return (*sheets[set - 1])[species];
}

constexpr std::array<ResourceId, 10> optionalSheets{
  "wild_swan", "wild_moose", "wild_badger", "wild_squir", "wild_wolf",
  "wild_pheas", "wild_bison", "wild_lynx", "wild_hedge", "wild_pea"};

constexpr unsigned wildlifeFrames = ANIMAL_MAX_ANIMATION_STEPS + Loader::broodDeathSteps;
constexpr unsigned wildlifeCell = 64;

void cacheWildlife(const glArchivItem_Bitmap& sheet, Loader::AnimalAnimationSprites& sprites, glTexturePacker& packer)
{
    for(const auto dir : helpers::EnumRange<Direction>{})
    {
        for(unsigned frame = 0; frame < wildlifeFrames; ++frame)
        {
            libsiedler2::PixelBufferBGRA pixels(wildlifeCell, wildlifeCell);
            auto image = std::make_unique<glArchivItem_Bitmap_Raw>();
            if(sheet.print(pixels, nullptr, 0, 0, frame * wildlifeCell, rttr::enumCast(dir) * wildlifeCell,
                           wildlifeCell, wildlifeCell)
               || image->create(pixels))
                throw std::runtime_error("Invalid Brood animal sprite");
            image->setNx(32);
            image->setNy(48);
            auto& sprite = sprites[dir][frame];
            sprite.add(std::move(image));
            packer.add(sprite);
        }
    }
}

void loadBroodEnvironment(libsiedler2::Archiv& map, std::vector<std::unique_ptr<glArchivItem_Bitmap>>& images)
{
    images.resize(562);
    const auto tint = [&](unsigned id, const PaletteRamp& ramp, SpriteKind kind = SpriteKind::Foliage) {
        if(const auto* source = dynamic_cast<const glArchivItem_Bitmap*>(map.get(id)))
            images[id] = tintEnvironment(*source, ramp, kind);
    };
    // Match tree_cache layout, including saplings and falling frames.
    constexpr const PaletteRamp* trees[] = {&plum, &teal, &plum, &teal, &amber, &plum, &amber, &plum, &teal};
    for(unsigned species = 0; species < std::size(trees); ++species)
        for(unsigned frame = 0; frame < 15; ++frame)
            tint(200 + species * 15 + frame, *trees[species],
                 species == 7 ? SpriteKind::Blossom : SpriteKind::Foliage);

    // Two granite shapes, six depletion stages each.
    for(unsigned id = 516; id < 528; ++id)
        tint(id, slate, SpriteKind::Granite);

    // Small mossy rocks and debris use the same green as foliage.
    for(unsigned id = 500; id < 510; ++id)
        tint(id, teal);
    for(unsigned id = 550; id < 556; ++id)
        tint(id, teal);
    tint(559, teal);
    // All felled trees leave the same stump and loose leaves. Keep its separate shadow (631).
    tint(531, plum);
    tint(511, teal, SpriteKind::Moss);
    // Both field varieties include a fifth sprite left on the ground after harvest.
    for(unsigned id = 532; id <= 541; ++id)
        tint(id, grain);
    tint(560, teal);
    tint(561, teal);
    // Nonblocking foliage, cacti, reeds and flowers from MapLoader.
    for(const unsigned id : {510u, 512u, 513u, 514u, 515u, 542u, 543u, 544u, 545u, 546u, 556u, 557u, 558u})
        tint(id, id % 2 ? teal : plum);
}

struct NationResourcesSource
{
    bfs::path buildingsFilePath, iconsFilePath;
};

NationResourcesSource getNationResourcesSource(const Nation nation, bool isWinter, const RttrConfig& config)
{
    const auto shortName = std::string(NationNames[nation], 0, 3);
    auto buildingsFilename = shortName + "_Z.LST";
    auto iconsFilename = shortName + "_ICON.LST";
    if(isWinter)
        buildingsFilename.insert(buildingsFilename.begin(), 'W');
    bfs::path nationFolder;
    // The original ("native") nations use uppercase file names while we use lowercase names for the new ones
    // Especially relevant for case sensitive file systems
    if(rttr::enumCast(nation) < NUM_NATIVE_NATIONS)
    {
        nationFolder = config.expandPath(s25::folders::mbob);
        buildingsFilename = s25util::toUpper(buildingsFilename);
        iconsFilename = s25util::toUpper(iconsFilename);
    } else
    {
        nationFolder = config.expandPath(s25::folders::assetsNations) / NationNames[nation];
        buildingsFilename = s25util::toLower(buildingsFilename);
        iconsFilename = s25util::toLower(iconsFilename);
    }
    NationResourcesSource result;
    result.buildingsFilePath = nationFolder / buildingsFilename;
    result.iconsFilePath = nationFolder / iconsFilename;
    if(rttr::enumCast(nation) >= NUM_NATIVE_NATIONS)
    {
        // A loose archive is a complete source, not an override of a missing .lst file.
        // Keep its resource ID unchanged so global/addon overrides still apply.
        for(auto* path : {&result.buildingsFilePath, &result.iconsFilePath})
        {
            auto loosePath = *path;
            loosePath.replace_extension();
            if(bfs::is_directory(loosePath))
                *path = std::move(loosePath);
        }
    }
    return result;
}
} // namespace

void Loader::clearWildlifePreviews()
{
    wildlifePreviews_.reset();
}

ITexture* Loader::getWildlifePreview(unsigned set, Species species, unsigned frame)
{
    if(set >= wildlife::setCount || rttr::enumCast(species) >= 8)
        return nullptr;
    return previewAnimal(set, species, frame, std::nullopt);
}

ITexture* Loader::getExtraWildlifePreview(unsigned index, unsigned frame)
{
    if(index >= optionalSheets.size())
        return nullptr;
    return previewAnimal(0, Species::Duck, frame, index);
}

ITexture* Loader::previewAnimal(unsigned set, Species species, unsigned frame, std::optional<unsigned> extra)
{
    if(!wildlifePreviews_)
        wildlifePreviews_ = std::make_unique<WildlifePreviews>();
    auto& previews = *wildlifePreviews_;
    const auto& animal = ANIMALCONSTS[species];
    const unsigned steps = !extra && set == 0 ? animal.animation_steps : ANIMAL_MAX_ANIMATION_STEPS;
    auto& frames = extra ? previews.optionalFrames[*extra] : previews.frames[set][species];
    auto& attempted = extra ? previews.optionalAttempted[*extra] : previews.attempted[set][species];
    if(attempted)
        return frames[frame % steps].get();
    attempted = true;

    const auto palette = files_.find("pal5");
    if(palette == files_.end() || !palette->second.resolvedFile)
        return nullptr;
    const auto* pal = getPaletteN("pal5");
    const glArchivItem_Bitmap* sheet = nullptr;
    if(!extra && set == 0)
    {
        // Keep the preview map separate from the current game's map archive.
        if(!previews.triedOriginal)
        {
            previews.triedOriginal = true;
            const auto path = config_.expandPath(s25::folders::data) / "MAP_0_Z.LST";
            if(bfs::exists(path))
                load(previews.original, path, pal);
        }
        if(previews.original.empty())
            return nullptr;
    } else
    {
        const auto& id = extra ? optionalSheets[*extra] : wildlifeSheet(set, species);
        if(!archiveLocator_->resolve(id) || !load(id, pal))
            return nullptr;
        sheet = getImageN(id, 0);
        if(!sheet || sheet->getWidth() != wildlifeFrames * wildlifeCell || sheet->getHeight() != 6 * wildlifeCell)
            return nullptr;
    }
    for(unsigned i = 0; i < steps; ++i)
    {
        const auto* source =
          sheet ? sheet : dynamic_cast<const glArchivItem_Bitmap*>(previews.original.get(animal.walking_id + i));
        if(!source)
            return nullptr;
        const unsigned width = sheet ? wildlifeCell : source->getWidth();
        const unsigned height = sheet ? wildlifeCell : source->getHeight();
        libsiedler2::PixelBufferBGRA pixels(width, height);
        auto image = std::make_unique<glArchivItem_Bitmap_Raw>();
        if(source->print(pixels, nullptr, 0, 0, sheet ? i * wildlifeCell : 0,
                         sheet ? rttr::enumCast(Direction::East) * wildlifeCell : 0, width, height)
           || image->create(pixels))
            return nullptr;
        image->setNx(width / 2);
        image->setNy(sheet ? 39 : height / 2);
        frames[i] = std::move(image);
    }
    return frames[frame % steps].get();
}

/**
 *  Load files required during a game
 *
 *  @param[in] mapGfxPath Path to map gfx files
 *  @param[in] isWinterGFX True iff winter nation files should be loaded
 *  @param[in] nations True entry for each nation to load
 *
 *  @return @p true on success
 */
bool Loader::loadFilesAtGame(const std::string& mapGfxPath, bool isWinterGFX, const std::vector<Nation>& nations,
                             const std::vector<AddonId>& enabledAddons, std::optional<uint64_t> wildlifeMask,
                             uint16_t extraWildlifeMask, bool zerus)
{
    if(std::any_of(nations.begin(), nations.end(), [](Nation nation) { return !IsSupportedNation(nation); }))
        return false;
    initResourceFolders(nations, enabledAddons);

    namespace res = s25::resources;
    std::vector<std::string> files = {res::romBobs,  res::carrier,  res::jobs,     res::boat,
                                      res::bootZ,    res::mis0bobs, res::mis1bobs, res::mis2bobs,
                                      res::mis3bobs, res::mis4bobs, res::mis5bobs};

    const libsiedler2::ArchivItem_Palette* pal5 = getPaletteN("pal5");

    if(!loadFiles(files) || !load(ResourceId("map_new"), pal5))
        return false;

    if(std::find(nations.begin(), nations.end(), Nation::BroodSwarm) != nations.end()
       && !loadResources({"bro_jobs", "bro_carrier", "bro_private", "bro_work", "bro_wine", "bro_leather", "bro_charburner", "bro_boat", "bro_boot"}))
        return false;

    if(std::find(nations.begin(), nations.end(), Nation::BroodSwarm) != nations.end())
    {
        auto& ships = getArchive("bro_boot");
        // Sailing hulls use authored water-contact shadows. Only shipyard
        // construction stages retain the existing projected ground shadow.
        for(unsigned index = 24; index < 30; index += 2)
        {
            const auto* sprite = dynamic_cast<const libsiedler2::baseArchivItem_Bitmap*>(ships.get(index));
            if(sprite)
                ships.set(index + 1, MakeProjectedShadow(*sprite, pal5));
        }
    }

    // load nation building and icon graphics
    nation_gfx = nationIcons_ = {};
    for(Nation nation : nations)
    {
        const auto resourceSource = getNationResourcesSource(nation, isWinterGFX, config_);
        if(!load(resourceSource.buildingsFilePath, pal5) || !load(resourceSource.iconsFilePath, pal5))
            return false;
        nation_gfx[nation] = &files_[ResourceId::make(resourceSource.buildingsFilePath)].archive;
        nationIcons_[nation] = &files_[ResourceId::make(resourceSource.iconsFilePath)].archive;
    }

    // TODO: Move to addon folder and make it overwrite existing file
    if(!loadResources({"charburner", "charburner_bobs"}))
        return false;

    if(!loadResources({"wine_bobs"}))
        return false;

    if(!loadResources({"leather_bobs"}))
        return false;

    const bfs::path mapGFXFile = config_.expandPath(mapGfxPath);
    if(!load(mapGFXFile, pal5))
        return false;
    const auto mapId = ResourceId::make(mapGFXFile);
    map_gfx = &getArchive(mapId);
    broodWasteland_ = false;
    broodWinter_ = false;
    extraZerusTrees_.reset();
    extraZerusQuarries_.reset();
    defaultWildlifeSet_ = 0;
    broodEnvironment_.clear();
    broodObjects_.clear();
    const bool jungleMap = zerus && !isWinterGFX && mapId == "map_0_z";
    const bool brood = !zerus && !isWinterGFX && helpers::contains(enabledAddons, AddonId::BROOD_GRAPHICS);
    const bool frost = !zerus && isWinterGFX && mapId == "map_2_z" && helpers::contains(enabledAddons, AddonId::BROOD_GRAPHICS);
    if(!wildlifeMask)
    {
        if(jungleMap)
            defaultWildlifeSet_ = wildlife::jungleSet;
        else if(frost)
            defaultWildlifeSet_ = 3;
        else if(brood && (mapId == "map_0_z" || mapId == "map_1_z"))
            defaultWildlifeSet_ = mapId == "map_1_z" ? 2 : 1;
    }
    optionalAnimalMask_ = extraWildlifeMask;
    for(unsigned i = 0; i < optionalSheets.size(); ++i)
    {
        if(!(optionalAnimalMask_ & (1u << i)))
            continue;
        if(!load(optionalSheets[i], pal5))
            return false;
        const auto* sheet = getImageN(optionalSheets[i], 0);
        if(!sheet || sheet->getWidth() != wildlifeFrames * wildlifeCell || sheet->getHeight() != 6 * wildlifeCell)
            return false;
    }
    wildlifeMask_ = wildlifeMask.value_or(uint64_t{0xFF} << (8 * defaultWildlifeSet_));
    for(unsigned set = 1; set < wildlife::setCount; ++set)
    {
        for(const auto species : helpers::EnumRange<Species>{})
        {
            if(!(wildlifeMask_ & wildlife::bit(species, set)))
                continue;
            const auto& id = wildlifeSheet(set, species);
            if(!load(id, pal5))
                return false;
            const auto* sheet = getImageN(id, 0);
            if(!sheet || sheet->getWidth() != wildlifeFrames * wildlifeCell || sheet->getHeight() != 6 * wildlifeCell)
            {
                logger_.write("Invalid Brood animal atlas %s\n") % id;
                return false;
            }
        }
    }
    if(brood && mapId == "map_0_z")
    {
        loadBroodEnvironment(*map_gfx, broodEnvironment_);
        // The map and farm caches share these copies. Never modify the source archives.
        const auto addObject = [&](const ResourceId& file, unsigned id, const PaletteRamp& ramp) {
            if(const auto* source = dynamic_cast<const glArchivItem_Bitmap*>(getArchive(file).get(id)))
                if(auto image = tintEnvironment(*source, ramp, SpriteKind::Moss))
                    broodObjects_.emplace(std::make_pair(file, id), std::move(image));
        };
        for(unsigned id : {2u, 4u, 6u})
            addObject("mis2bobs", id, teal);
        addObject("mis5bobs", 4, plum);
        for(auto type : {wineaddon::BobTypes::WINEGROWER_GRAPEFIELDS_ONE, wineaddon::BobTypes::WINEGROWER_GRAPEFIELDS_TWO})
            for(unsigned stage = 0; stage < 5; ++stage)
                addObject("wine_bobs", wineaddon::bobIndex[type] + stage, vine);
    }

    if(jungleMap || frost || (brood && mapId == "map_1_z"))
    {
        const ResourceId sheetId = jungleMap ? ResourceId("zerus_grow") :
                                   frost ? ResourceId("frost_grow") : ResourceId("char_grow");
        // Zerus copies all its cells into owned sprites. Release the large source sheet after slicing.
        libsiedler2::Archiv jungleSheet;
        if(jungleMap ? !load(jungleSheet, sheetId, pal5) : !load(sheetId, pal5))
            return false;
        const auto* sheet = jungleMap ? dynamic_cast<const glArchivItem_Bitmap*>(jungleSheet.get(0))
                                      : getImageN(sheetId, 0);
        // Nine tree rows and 60 props occupy cells 0..194. Extra tree rows follow in groups of 15.
        constexpr unsigned width = 96, height = 88;
        const unsigned columns = jungleMap ? 40 : 30;
        const unsigned rows = jungleMap ? 61 : 29;
        if(!sheet || sheet->getWidth() != columns * width || sheet->getHeight() != rows * height)
            return false;
        if(jungleMap)
            extraZerusTrees_ = std::make_unique<TreePoses[]>(zerusTreeCount + 1 - tree_cache.size());
        const auto& foliage = jungleMap ? jungle : frost ? winterFoliage : amber;
        broodWinter_ = frost;
        broodWasteland_ = !frost && !jungleMap;
        broodEnvironment_.resize(662);
        auto cell = [&](unsigned index, bool quarry = false) {
            libsiedler2::PixelBufferBGRA pixels(width, height);
            auto image = std::make_unique<glArchivItem_Bitmap_Raw>();
            if(sheet->print(pixels, nullptr, 0, 0, index % columns * width, index / columns * height, width, height)
               || image->create(pixels))
                throw std::runtime_error("Invalid Brood plant sheet");
            // The six Zerus formations have wider bases than the trees.
            image->setNx(quarry ? 48 : 30);
            image->setNy(quarry ? 66 : 68);
            return image;
        };
        auto install = [&](unsigned id, unsigned index, unsigned shadow) {
            auto image = cell(index, jungleMap && id >= 516 && id < 528);
            broodEnvironment_[shadow] = MakeProjectedShadow(*image, pal5);
            broodEnvironment_[id] = std::move(image);
        };
        for(unsigned i = 0; i < 135; ++i)
            install(200 + i, i, 350 + i);
        for(unsigned row = 9; row < treeRowCount(); ++row)
        {
            for(unsigned pose = 0; pose < 15; ++pose)
            {
                auto image = cell(195 + (row - 9) * 15 + pose);
                auto& sprite = treeRow(row)[pose];
                sprite.reset();
                sprite.addShadow(MakeProjectedShadow(*image, pal5));
                sprite.add(std::move(image));
            }
        }
        if(jungleMap)
        {
            // A and C are in the usual granite slots. F, G, I and J follow the last shrub pose.
            extraZerusQuarries_ = std::make_unique<std::array<GraniteStages, zerusQuarryCount - 2>>();
            unsigned quarryCell = 2415;
            for(auto& stages : *extraZerusQuarries_)
                for(auto& sprite : stages)
                {
                    auto image = cell(quarryCell++, true);
                    sprite.addShadow(MakeProjectedShadow(*image, pal5));
                    sprite.add(std::move(image));
                }
        }
        unsigned index = 135;
        for(unsigned id = 500; id <= 559; ++id)
        {
            if((id >= 528 && id <= 530) || (id >= 547 && id <= 549))
                continue;
            // Keep the shared atlas layout, but use the map's original fields and shadows in Jungle.
            if(!jungleMap || id < 532 || id > 541)
                install(id, index, id + 100);
            ++index;
        }
        for(unsigned id : {20u, 22u})
        {
            auto image = cell(index++);
            broodObjects_[{ResourceId("mis1bobs"), id + 1}] = MakeProjectedShadow(*image, pal5);
            broodObjects_[{ResourceId("mis1bobs"), id}] = std::move(image);
        }
        for(unsigned id : {560u, 561u})
            if(auto* src = dynamic_cast<glArchivItem_Bitmap*>(map_gfx->get(id)))
                broodEnvironment_[id] = tintEnvironment(*src, foliage, SpriteKind::Moss);
        auto scorch = [&](ResourceId file, unsigned id) {
            if(auto* src = dynamic_cast<glArchivItem_Bitmap*>(getArchive(file).get(id)))
                if(auto image = tintEnvironment(*src, foliage, SpriteKind::Moss))
                    broodObjects_[{file, id}] = std::move(image);
        };
        for(unsigned id = 0; id <= 12; id += 2)
            if(auto* src = dynamic_cast<glArchivItem_Bitmap*>(getArchive("mis1bobs").get(id)))
                if(auto image = tintEnvironment(*src, jungleMap ? jungleStone : frost ? foliage : volcanic,
                                                SpriteKind::Spire))
                    broodObjects_[{ResourceId("mis1bobs"), id}] = std::move(image);
        for(unsigned id : {2u, 4u, 6u})
            scorch("mis2bobs", id);
        scorch("mis5bobs", 4);
        for(auto type : {wineaddon::BobTypes::WINEGROWER_GRAPEFIELDS_ONE, wineaddon::BobTypes::WINEGROWER_GRAPEFIELDS_TWO})
            for(unsigned stage = 0; stage < 5; ++stage)
                scorch("wine_bobs", wineaddon::bobIndex[type] + stage);
    }
    isWinterGFX_ = isWinterGFX;

    return true;
}

unsigned Loader::zerusQuarryRow(unsigned x, unsigned y)
{
    // One predominant formation per 16-tile region. Offset the edges by up to
    // two nodes and allow one in five deposits to draw from the full palette.
    const unsigned local = treeHash(x, y, 91);
    if(local % 5 == 0)
        return (local / 5) % zerusQuarryCount;
    const unsigned regionX = (x + 6 + (local >> 8) % 5) / 16;
    const unsigned regionY = (y + 6 + (local >> 16) % 5) / 16;
    return treeHash(regionX, regionY, 31) % zerusQuarryCount;
}

Loader::GraniteStages& Loader::graniteStages(GraniteType type, unsigned x, unsigned y)
{
    if(!extraZerusQuarries_)
        return granite_cache[type];

    const auto row = zerusQuarryRow(x, y);
    return row < 2 ? granite_cache[static_cast<GraniteType>(row)] : (*extraZerusQuarries_)[row - 2];
}

bool Loader::loadFiles(const std::vector<std::string>& files)
{
    const libsiedler2::ArchivItem_Palette* pal5 = getPaletteN("pal5");
    // load the files
    for(const std::string& curFile : files)
    {
        const bfs::path filePath = config_.expandPath(curFile);
        if(!load(filePath, pal5))
        {
            logger_.write(_("Failed to load %s\n")) % filePath;
            return false;
        }
    }

    return true;
}

bool Loader::loadResources(const std::vector<ResourceId>& resources)
{
    const libsiedler2::ArchivItem_Palette* pal5 = getPaletteN("pal5");
    for(const ResourceId& curResource : resources)
    {
        if(!load(curResource, pal5))
        {
            logger_.write(_("Failed to load %s\n")) % curResource;
            return false;
        }
    }

    return true;
}

void Loader::fillCaches()
{
    broodBakeryShell.reset();
    stp = std::make_unique<glTexturePacker>();

    // Keep extra wildlife out of the much larger global texture packing search.
    wildlifePacker_.reset();

    for(unsigned i = 0; i < optionalSheets.size(); ++i)
    {
        auto& sprites = optionalAnimals_[i];
        sprites.reset();
        if(!(optionalAnimalMask_ & (1u << i)))
            continue;
        if(!wildlifePacker_)
            wildlifePacker_ = std::make_unique<glTexturePacker>();
        sprites = std::make_unique<AnimalAnimationSprites>();
        cacheWildlife(*getImageN(optionalSheets[i], 0), *sprites, *wildlifePacker_);
    }

    // Animals
    for(const auto species : helpers::EnumRange<Species>{})
    {
        auto& sprites = animal_cache[species];
        for(auto& direction : sprites)
            for(auto& frame : direction)
                frame.reset();
        // A custom selection keeps the original sprites for legacy/scripted animals.
        // On default maps the single active set still uses the original cache.
        for(unsigned set = 1; set < wildlife::setCount; ++set)
        {
            auto& extra = extraWildlife_[set][species];
            extra.reset();
            if(!(wildlifeMask_ & wildlife::bit(species, set)))
                continue;
            if(set != defaultWildlifeSet_)
            {
                if(!wildlifePacker_)
                    wildlifePacker_ = std::make_unique<glTexturePacker>();
                extra = std::make_unique<AnimalAnimationSprites>();
            }
            cacheWildlife(*getImageN(wildlifeSheet(set, species), 0), extra ? *extra : sprites,
                          extra ? *wildlifePacker_ : *stp);
        }
        if(usesBroodWildlife())
            continue;

        for(const auto dir : helpers::EnumRange<Direction>{})
        {
            for(const auto aniStep : helpers::range(ANIMALCONSTS[species].animation_steps))
            {
                glSmartBitmap& bmp = getAnimalSprite(Species(species), dir, aniStep);

                bmp.add(getMapImage(ANIMALCONSTS[species].walking_id
                                    + ANIMALCONSTS[species].animation_steps * rttr::enumCast(dir + 3u) + aniStep));

                if(ANIMALCONSTS[species].shadow_id)
                {
                    if(species == Species::Duck)
                        // Ente Sonderfall, da gibts nur einen Schatten fĂ„â€šĂ„Ëťr jede Richtung!
                        bmp.addShadow(getMapImage(ANIMALCONSTS[species].shadow_id));
                    else
                        // ansonsten immer pro Richtung einen Schatten
                        bmp.addShadow(getMapImage(ANIMALCONSTS[species].shadow_id + rttr::enumCast(dir + 3u)));
                }

                stp->add(bmp);
            }
        }

        glSmartBitmap& bmp = getDeadAnimalSprite(species);

        if(ANIMALCONSTS[species].dead_id)
        {
            bmp.add(getMapImage(ANIMALCONSTS[species].dead_id));

            if(ANIMALCONSTS[species].shadow_dead_id)
            {
                bmp.addShadow(getMapImage(ANIMALCONSTS[species].shadow_dead_id));
            }

            stp->add(bmp);
        }
    }

    glArchivItem_Bob* defaultJobs = getBob("jobs");
    if(!defaultJobs)
        throw std::runtime_error("jobs not found");

    for(const auto nation : PLAYABLE_NATIONS)
    {
        if(!nation_gfx[nation])
            continue;
        auto* bobJobs = IsBroodNation(nation) ? getBob(ResourceId("bro_jobs")) : defaultJobs;
        if(!bobJobs)
            throw std::runtime_error("nation jobs not found");
        // BUILDINGS
        for(const auto type : helpers::enumRange<BuildingType>())
        {
            BuildingSprites& sprites = building_cache[nation][type];

            sprites.building.reset();
            sprites.skeleton.reset();
            sprites.door.reset();

            const auto addBuildingShadow = [&](glSmartBitmap& target, libsiedler2::baseArchivItem_Bitmap* image,
                                               libsiedler2::baseArchivItem_Bitmap* legacyShadow) {
                if(IsBroodNation(nation) && image)
                    target.addShadow(MakeProjectedShadow(*image, getPaletteN("pal5")));
                else
                    target.addShadow(legacyShadow);
            };

            if(type == BuildingType::Charburner)
            {
                unsigned id = rttr::enumCast(nation) * 8;

                sprites.building.add(getImageN("charburner", id + (isWinterGFX_ ? 6 : 1)));
                addBuildingShadow(sprites.building, getImageN("charburner", id + (isWinterGFX_ ? 6 : 1)),
                                  getImageN("charburner", id + 2));

                sprites.skeleton.add(getImageN("charburner", id + 3));
                addBuildingShadow(sprites.skeleton, getImageN("charburner", id + 3), getImageN("charburner", id + 4));

                sprites.door.add(getImageN("charburner", id + (isWinterGFX_ ? 7 : 5)));
            } else
            {
                sprites.building.add(getNationImage(nation, 250 + 5 * rttr::enumCast(type)));
                addBuildingShadow(sprites.building, getNationImage(nation, 250 + 5 * rttr::enumCast(type)),
                                  getNationImage(nation, 250 + 5 * rttr::enumCast(type) + 1));
                if(type == BuildingType::Headquarters)
                {
                    // HQ has no skeleton, but we have a tent that can act as an HQ
                    sprites.skeleton.add(getImageN("mis0bobs", 6));
                    addBuildingShadow(sprites.skeleton, getImageN("mis0bobs", 6), getImageN("mis0bobs", 7));
                } else
                {
                    sprites.skeleton.add(getNationImage(nation, 250 + 5 * rttr::enumCast(type) + 2));
                    addBuildingShadow(sprites.skeleton, getNationImage(nation, 250 + 5 * rttr::enumCast(type) + 2),
                                      getNationImage(nation, 250 + 5 * rttr::enumCast(type) + 3));
                }
                sprites.door.add(getNationImage(nation, 250 + 5 * rttr::enumCast(type) + 4));
            }

            if(IsBroodNation(nation) && type == BuildingType::Bakery)
            {
                // Optional extra frame after the Brood ship sprites in each seasonal archive.
                if(auto* shell = dynamic_cast<glArchivItem_Bitmap*>(getNationImageN(nation, 1256)))
                {
                    broodBakeryShell.add(shell);
                    addBuildingShadow(broodBakeryShell, shell, nullptr);
                    stp->add(broodBakeryShell);
                }
            }
            stp->add(sprites.building);
            stp->add(sprites.skeleton);
            stp->add(sprites.door);
        }

        // FLAGS
        for(const auto type : helpers::enumRange<FlagType>())
        {
            for(const auto aniStep : helpers::range(8))
            {
                // Flaggentyp berĂ„â€šĂ„Ëťcksichtigen
                int nr = aniStep + 100 + 20 * rttr::enumCast(type);

                glSmartBitmap& bmp = flag_cache[nation][type][aniStep];

                bmp.reset();

                bmp.add(getNationPlayerImage(nation, nr));
                bmp.addShadow(getNationImage(nation, nr + 10));

                stp->add(bmp);
            }
        }

        // Bobs from jobs.bob.
        for(const auto job : helpers::enumRange<Job>())
        {
            for(Direction dir : helpers::EnumRange<Direction>{})
            {
                for(const auto aniStep : helpers::range(8u))
                {
                    glSmartBitmap& bmp = bob_jobs_cache[nation][job][dir][aniStep];
                    bmp.reset();

                    const auto& spriteData = JOB_SPRITE_CONSTS[Job(job)];
                    const libsiedler2::ImgDir imgDir = toImgDir(dir);

                    if(IsBroodNation(nation) && isSoldier(job))
                    {
                        // A complete Brood sprite replaces both shared worker body and equipment overlay.
                        bmp.add(getPlayerImage(ResourceId("bro_private"), (static_cast<unsigned>(job) - static_cast<unsigned>(Job::Private)) * 48
                                                + static_cast<unsigned>(imgDir) * 8 + aniStep));
                    } else
                    {
                        bmp.add(dynamic_cast<glArchivItem_Bitmap_Player*>(
                          bobJobs->getBody(spriteData.isFat(), imgDir, aniStep)));
                        auto overlay = bobJobs->getOverlay(
                          spriteData.getBobId(IsBroodNation(nation) ? Nation::Romans : nation),
                          spriteData.isFat(), imgDir, aniStep);
                        bmp.add(dynamic_cast<glArchivItem_Bitmap_Player*>(overlay.first), overlay.second);
                    }
                    if(nation == Nation::BroodSwarm)
                        bmp.addShadow(MakeProjectedShadow(*dynamic_cast<glArchivItem_Bitmap_Player*>(bobJobs->getBody(spriteData.isFat(), imgDir, aniStep)), getPaletteN("pal5")));
                    else
                        bmp.addShadow(getMapImage(900 + static_cast<unsigned>(imgDir) * 8 + aniStep));

                    stp->add(bmp);
                }
            }
        }
        // Fat carrier
        for(Direction dir : helpers::EnumRange<Direction>{})
        {
            for(const auto aniStep : helpers::range(8u))
            {
                glSmartBitmap& bmp = fat_carrier_cache[nation][dir][aniStep];
                bmp.reset();

                const libsiedler2::ImgDir imgDir = toImgDir(dir);

                bmp.add(dynamic_cast<glArchivItem_Bitmap_Player*>(bobJobs->getBody(true, imgDir, aniStep)));
                auto overlay = bobJobs->getOverlay(0, true, imgDir, aniStep);
                bmp.add(dynamic_cast<glArchivItem_Bitmap_Player*>(overlay.first), overlay.second);
                if(nation == Nation::BroodSwarm)
                    bmp.addShadow(MakeProjectedShadow(*dynamic_cast<glArchivItem_Bitmap_Player*>(bobJobs->getBody(true, imgDir, aniStep)), getPaletteN("pal5")));
                else
                    bmp.addShadow(getMapImage(900 + static_cast<unsigned>(imgDir) * 8 + aniStep));

                stp->add(bmp);
            }
        }

        {
            glSmartBitmap& bmp = boundary_stone_cache[nation];
            bmp.reset();

            bmp.add(getNationPlayerImage(nation, 0));
            bmp.addShadow(getNationImage(nation, 1));

            stp->add(bmp);
        }

        libsiedler2::Archiv& romBobs = getArchive("rom_bobs");
        const auto getAlternative = [&romBobs](unsigned id, unsigned altId) {
            auto* bmp = convertChecked<glArchivItem_Bitmap_Player*>(romBobs.get(id));
            return bmp ? bmp : convertChecked<glArchivItem_Bitmap_Player*>(romBobs.get(altId));
        };
        // Special handling for non-native nations: Use roman animations if own are missing
        const Nation fallbackNation = rttr::enumCast(nation) < NUM_NATIVE_NATIONS ? nation : Nation::Romans;
        const auto& natFightAnimIds = FIGHT_ANIMATIONS[nation];
        const auto& altNatFightAnimIds = FIGHT_ANIMATIONS[fallbackNation];
        const auto& natHitIds = HIT_SOLDIERS[nation];
        const auto& altNatHitIds = HIT_SOLDIERS[fallbackNation];
        for(const auto rank : helpers::range(NUM_SOLDIER_RANKS))
        {
            for(const auto dir : helpers::range(2))
            {
                FightSprites& sprites = fight_cache[nation][rank][dir];
                const auto& fightAnimIds = natFightAnimIds[rank][dir];
                const auto& altFightAnimIds = altNatFightAnimIds[rank][dir];
                for(const auto aniStep : helpers::range(8u))
                {
                    glSmartBitmap& bmp = sprites.attacking[aniStep];
                    bmp.reset();
                    bmp.add(getAlternative(fightAnimIds.attacking[aniStep], altFightAnimIds.attacking[aniStep]));
                    stp->add(bmp);
                }

                for(const auto i : helpers::range(sprites.defending.size()))
                {
                    for(const auto aniStep : helpers::range(8u))
                    {
                        glSmartBitmap& bmp = sprites.defending[i][aniStep];
                        bmp.reset();
                        bmp.add(
                          getAlternative(fightAnimIds.defending[i][aniStep], altFightAnimIds.defending[i][aniStep]));
                        stp->add(bmp);
                    }
                }
                glSmartBitmap& bmp = sprites.hit;
                bmp.reset();
                // Hit sprites for left/right are consecutive
                bmp.add(getAlternative(natHitIds[rank] + dir, altNatHitIds[rank] + dir));
                stp->add(bmp);
            }
        }
    }

    // BUILDING FLAG ANIMATION (for military buildings)
    /*
        for(const auto aniStep: helpers::range(8))
        {
            glSmartBitmap &bmp = building_flag_cache[aniStep];

            bmp.reset();

            bmp.add(static_cast<glArchivItem_Bitmap_Player *>(getMapTexture(3162+aniStep)));

            int a, b, c, d;
            static_cast<glArchivItem_Bitmap_Player *>(getMapTexture(3162+aniStep))->getVisibleArea(a, b, c, d);
            fprintf(stderr, "%i,%i (%ix%i)\n", a, b, c, d);


            stp->add(bmp);
        }
    */
    // Trees
    for(const auto type : helpers::range(9))
    {
        for(const auto aniStep : helpers::range(15))
        {
            glSmartBitmap& bmp = tree_cache[type][aniStep];

            bmp.reset();

            bmp.add(getMapImage(200 + type * 15 + aniStep));
            bmp.addShadow(getMapImage(350 + type * 15 + aniStep));

            stp->add(bmp);
        }
    }

    if(usesTreeVariants())
    {
        for(unsigned row = 9; row < treeRowCount(); ++row)
            for(auto& sprite : treeRow(row))
                stp->add(sprite);
    }

    // Granite
    for(const auto type : helpers::enumRange<GraniteType>())
    {
        for(const auto size : helpers::range(6))
        {
            glSmartBitmap& bmp = granite_cache[type][size];

            bmp.reset();

            bmp.add(getMapImage(516 + rttr::enumCast(type) * 6 + size));
            bmp.addShadow(getMapImage(616 + rttr::enumCast(type) * 6 + size));

            stp->add(bmp);
        }
    }

    if(extraZerusQuarries_)
        for(auto& stages : *extraZerusQuarries_)
            for(auto& sprite : stages)
                stp->add(sprite);

    // Grainfields
    for(const auto type : helpers::range(2))
    {
        for(const auto size : helpers::range(4))
        {
            glSmartBitmap& bmp = grainfield_cache[type][size];

            bmp.reset();

            bmp.add(getMapImage(532 + type * 5 + size));
            bmp.addShadow(getMapImage(632 + type * 5 + size));

            stp->add(bmp);
        }
    }

    // Donkeys
    for(const auto dir : helpers::EnumRange<Direction>{})
    {
        for(const auto aniStep : helpers::range(8u))
        {
            glSmartBitmap& bmp = getDonkeySprite(dir, aniStep);

            bmp.reset();

            bmp.add(getMapImage(2000 + rttr::enumCast(dir + 3u) * 8 + aniStep));
            bmp.addShadow(getMapImage(2048 + rttr::enumCast(dir) % 3));

            stp->add(bmp);
        }
    }

    // Separate boat-carrier art for Brood.
    for(const auto boatNation : {Nation::Romans, Nation::BroodSwarm})
    {
        if(IsBroodNation(boatNation) && !nation_gfx[boatNation]) continue;
        const ResourceId boatResource = IsBroodNation(boatNation) ? ResourceId("bro_boat") : ResourceId("boat");
        for(const auto dir : helpers::EnumRange<Direction>{})
        {
            for(const auto aniStep : helpers::range(8u))
            {
                glSmartBitmap& bmp = getBoatCarrierSprite(boatNation, dir, aniStep);
                bmp.reset();
                bmp.add(getPlayerImage(boatResource, rttr::enumCast(dir + 3u) * 8 + aniStep));
                if(IsBroodNation(boatNation))
                    bmp.addShadow(MakeProjectedShadow(*getPlayerImage(boatResource, rttr::enumCast(dir + 3u) * 8 + aniStep), getPaletteN("pal5")));
                else
                    bmp.addShadow(getMapImage(2048 + rttr::enumCast(dir) % 3));
                stp->add(bmp);
            }
        }
    }

    wineaddon::fillCache(*stp);

    // carrier_cache[ware][direction][animation_step][fat]
    for(const auto carrierNation : {Nation::Romans, Nation::BroodSwarm})
    {
        if(IsBroodNation(carrierNation) && !nation_gfx[carrierNation])
            continue;
        glArchivItem_Bob* bobCarrier = IsBroodNation(carrierNation) ? getBob(ResourceId("bro_carrier")) : getBob("carrier");
        if(!bobCarrier)
            throw std::runtime_error("carrier not found");

        libsiedler2::Archiv& wine_bob_carrier = getArchive(IsBroodNation(carrierNation) ? ResourceId("bro_wine") : ResourceId("wine_bobs"));
        libsiedler2::Archiv& leather_bob_carrier = getArchive(IsBroodNation(carrierNation) ? ResourceId("bro_leather") : ResourceId("leather_bobs"));

        for(bool fat : {true, false})
        {
            for(const auto ware : helpers::EnumRange<GoodType>{})
            {
                for(Direction dir : helpers::EnumRange<Direction>{})
                {
                    for(const auto aniStep : helpers::range(8u))
                    {
                        glSmartBitmap& bmp = getCarrierSprite(carrierNation, ware, fat, dir, aniStep);
                        bmp.reset();

                        // Japanese shield is missing
                        const unsigned id =
                          rttr::enumCast((ware == GoodType::ShieldJapanese) ? GoodType::ShieldRomans : ware);

                        const libsiedler2::ImgDir imgDir = toImgDir(dir);

                        if(ware == GoodType::Grapes)
                        {
                            const unsigned bodyIdx = static_cast<unsigned>(imgDir) * 8 + aniStep;
                            bmp.add(dynamic_cast<glArchivItem_Bitmap_Player*>(wine_bob_carrier.get(
                              wineaddon::bobIndex[fat ? wineaddon::BobTypes::FAT_CARRIER_CARRYING_GRAPES :
                                                        wineaddon::BobTypes::THIN_CARRIER_CARRYING_GRAPES]
                              + bodyIdx)));
                        } else if(ware == GoodType::Wine)
                        {
                            bmp.add(dynamic_cast<glArchivItem_Bitmap_Player*>(bobCarrier->getBody(fat, imgDir, aniStep)));
                            bmp.add(dynamic_cast<glArchivItem_Bitmap_Player*>(wine_bob_carrier.get(
                              wineaddon::bobIndex[fat ? wineaddon::BobTypes::FAT_CARRIER_CARRYING_WINE :
                                                        wineaddon::BobTypes::THIN_CARRIER_CARRYING_WINE]
                              + static_cast<unsigned>(imgDir))));
                        } else if(leatheraddon::isLeatherAddonGoodType(ware))
                        {
                            const auto carrierEnum = leatheraddon::wareToCarrierBobIndex(ware, fat);
                            const unsigned bodyIdx = static_cast<unsigned>(imgDir) * 8 + aniStep;
                            bmp.add(dynamic_cast<glArchivItem_Bitmap_Player*>(
                              leather_bob_carrier.get(leatheraddon::bobIndex[carrierEnum] + bodyIdx)));
                        } else
                        {
                            bmp.add(dynamic_cast<glArchivItem_Bitmap_Player*>(bobCarrier->getBody(fat, imgDir, aniStep)));
                            auto overlay = bobCarrier->getOverlay(id, fat, imgDir, aniStep);
                            bmp.add(dynamic_cast<glArchivItem_Bitmap_Player*>(overlay.first), overlay.second);
                        }
                        if(carrierNation == Nation::BroodSwarm)
                            bmp.addShadow(MakeProjectedShadow(*dynamic_cast<glArchivItem_Bitmap_Player*>(bobCarrier->getBody(fat, imgDir, aniStep)), getPaletteN("pal5")));
                        else
                            bmp.addShadow(getMapImage(900 + static_cast<unsigned>(imgDir) * 8 + aniStep));

                        stp->add(bmp);
                    }
                }
            }
        }

    }

    // gateway animation :)
    {
        const unsigned char startIndex = 248;
        const unsigned char colorCount = 4;

        libsiedler2::ArchivItem_Palette* palette = getPaletteN("pal5");
        // Cycle the original palette indices first. Quantizing the Brood foliage back
        // into PAL5 would discard its custom colours.
        auto* image = convertChecked<glArchivItem_Bitmap*>(map_gfx->get(561));
        auto* shadow = getMapImage(661);

        if((image) && (shadow) && (palette))
        {
            unsigned short width = image->getWidth();
            unsigned short height = image->getHeight();

            std::vector<unsigned char> buffer(width * height, 254);

            image->print(&buffer.front(), width, height, libsiedler2::TextureFormat::Paletted, palette, 0, 0, 0, 0,
                         width, height);

            for(const auto i : helpers::range(colorCount))
            {
                glSmartBitmap& bmp = gateway_cache[i + 1];

                bmp.reset();

                for(const auto x : helpers::range(width))
                {
                    for(const auto y : helpers::range(height))
                    {
                        if(buffer[y * width + x] >= startIndex && buffer[y * width + x] < startIndex + colorCount)
                        {
                            if(++buffer[y * width + x] >= startIndex + colorCount)
                                buffer[y * width + x] = startIndex;
                        }
                    }
                }

                auto bitmap = std::make_unique<glArchivItem_Bitmap_Raw>();
                bitmap->create(width, height, &buffer.front(), width, height, libsiedler2::TextureFormat::Paletted,
                               palette);
                bitmap->setNx(image->getNx());
                bitmap->setNy(image->getNy());

                std::unique_ptr<glArchivItem_Bitmap> frame = std::move(bitmap);
                if(!broodEnvironment_.empty())
                {
                    if(auto tinted = tintEnvironment(*frame,
                                                     usesZerus()          ? jungle :
                                                     usesBroodWinter()    ? winterFoliage :
                                                     usesBroodWasteland() ? amber :
                                                                            teal,
                                                     SpriteKind::Foliage))
                        frame = std::move(tinted);
                }
                bmp.add(std::move(frame));
                bmp.addShadow(shadow);

                stp->add(bmp);
            }
        } else
        {
            for(const auto i : helpers::range(colorCount))
            {
                glSmartBitmap& bmp = gateway_cache[i + 1];

                bmp.reset();
            }
        }
    }

    if(SETTINGS.video.sharedTextures)
    {
        // generate mega texture
        stp->pack();
        if(wildlifePacker_)
            wildlifePacker_->pack();
    } else
    {
        stp.reset();
        wildlifePacker_.reset();
    }
}

/**
 *  Extrahiert eine Textur aus den Daten.
 */
std::unique_ptr<glArchivItem_Bitmap> Loader::extractTexture(const glArchivItem_Bitmap& srcImg, const Rect& rect)
{
    Extent texSize = rect.getSize();
    if(texSize.x == 0 && rect.right < srcImg.getWidth())
        texSize.x = srcImg.getWidth() - rect.right;
    if(texSize.y == 0 && rect.bottom < srcImg.getHeight())
        texSize.y = srcImg.getHeight() - rect.bottom;
    libsiedler2::PixelBufferPaletted buffer(texSize.x, texSize.y);

    if(int ec = srcImg.print(buffer, nullptr, 0, 0, rect.left, rect.top))
        throw std::runtime_error(std::string("Error loading texture: ") + libsiedler2::getErrorString(ec));

    std::unique_ptr<glArchivItem_Bitmap> bitmap = std::make_unique<glArchivItem_Bitmap_Raw>();
    if(int ec = bitmap->create(buffer, srcImg.getPalette()))
    {
        throw std::runtime_error(std::string("Error loading texture: ") + libsiedler2::getErrorString(ec));
    }
    return bitmap;
}

/**
 *  Extrahiert mehrere (animierte) Texturen aus den Daten.
 */
std::unique_ptr<libsiedler2::Archiv> Loader::extractAnimatedTexture(const glArchivItem_Bitmap& srcImg, const Rect& rect,
                                                                    uint8_t startIndex, uint8_t colorCount)
{
    Extent texSize = rect.getSize();
    if(texSize.x == 0 && rect.right < srcImg.getWidth())
        texSize.x = srcImg.getWidth() - rect.right;
    if(texSize.y == 0 && rect.bottom < srcImg.getHeight())
        texSize.y = srcImg.getHeight() - rect.bottom;
    libsiedler2::PixelBufferPaletted buffer(texSize.x, texSize.y);

    srcImg.print(buffer, nullptr, 0, 0, rect.left, rect.top);

    auto destination = std::make_unique<libsiedler2::Archiv>();
    libsiedler2::ArchivItem_PaletteAnimation anim;
    anim.isActive = true;
    anim.moveUp = false;
    anim.firstClr = startIndex;
    anim.lastClr = startIndex + colorCount - 1u;
    const libsiedler2::ArchivItem_Palette* curPal = nullptr;
    for(const auto i : helpers::range(colorCount))
    {
        auto newPal = (i == 0) ? clone(srcImg.getPalette()) : anim.apply(*curPal);
        auto bitmap = std::make_unique<glArchivItem_Bitmap_Raw>();
        bitmap->setPalette(std::move(newPal));
        if(int ec = bitmap->create(buffer))
            throw std::runtime_error("Error extracting animated texture: " + libsiedler2::getErrorString(ec));
        curPal = bitmap->getPalette();
        destination->push(std::move(bitmap));
    }
    return destination;
}

bool Loader::load(libsiedler2::Archiv& archive, const bfs::path& path, const libsiedler2::ArchivItem_Palette* palette)
{
    try
    {
        archive = archiveLoader_->load(archiveLocator_->resolve(path), palette);
        return true;
    } catch(const LoadError&)
    {
        return false;
    }
}

bool Loader::load(libsiedler2::Archiv& archive, const ResourceId& resId, const libsiedler2::ArchivItem_Palette* palette)
{
    const ResolvedFile resolvedFile = archiveLocator_->resolve(resId);
    if(!resolvedFile)
    {
        logger_.write(_("Failed to resolve resource %1%\n")) % resId;
        return false;
    }
    try
    {
        archive = archiveLoader_->load(resolvedFile, palette);
        return true;
    } catch(const LoadError&)
    {
        return false;
    }
}

template<typename T>
bool Loader::loadImpl(const T& resIdOrPath, const libsiedler2::ArchivItem_Palette* palette)
{
    const auto resolvedFile = archiveLocator_->resolve(resIdOrPath);
    if(!resolvedFile)
    {
        logger_.write(_("Failed to resolve resource %1%\n")) % resIdOrPath;
        return false;
    }
    FileEntry& entry = files_[ResourceId::make(resIdOrPath)];
    // Do we really need to reload or can we reused the loaded version?
    if(entry.resolvedFile != resolvedFile)
    {
        try
        {
            entry.archive = archiveLoader_->load(resolvedFile, palette);
        } catch(const LoadError&)
        {
            return false;
        }
        // Update how we loaded this
        entry.resolvedFile = resolvedFile;
    }
    RTTR_Assert(!entry.archive.empty());
    return true;
}

bool Loader::load(const bfs::path& path, const libsiedler2::ArchivItem_Palette* palette)
{
    return loadImpl(path, palette);
}

bool Loader::load(const ResourceId& resId, const libsiedler2::ArchivItem_Palette* palette)
{
    return loadImpl(resId, palette);
}

void addDefaultResourceFolders(const RttrConfig& config, ArchiveLocator& locator,
                               const std::vector<Nation>& usedNations, const std::vector<AddonId>& enabledAddons)
{
    locator.clear();
    locator.addAssetFolder(config.expandPath(s25::folders::assetsBase));
    for(Nation nation : usedNations)
    {
        const auto overrideFolder = config.expandPath(s25::folders::assetsNations) / NationNames[nation];
        if(bfs::exists(overrideFolder))
            locator.addOverrideFolder(overrideFolder);
    }
    locator.addOverrideFolder(config.expandPath(s25::folders::assetsOverrides));
    for(AddonId addonId : enabledAddons)
    {
        const auto overrideFolder = config.expandPath(s25::folders::assetsAddons)
                                    / s25util::toStringClassic(static_cast<uint32_t>(addonId), true);
        if(bfs::exists(overrideFolder))
            locator.addOverrideFolder(overrideFolder);
    }
    const bfs::path userOverrides = config.expandPath(s25::folders::assetsUserOverrides);
    if(exists(userOverrides))
        locator.addOverrideFolder(userOverrides);
}

Loader& getGlobalLoader()
{
    static Loader loader{LOG, RTTRCONFIG};
    return loader;
}
