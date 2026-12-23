// SPDX-License-Identifier: GPL-2.0-or-later

#include "mapGenerator/GeneratedMapIO.h"
#include "libsiedler2/ArchivItem_Map.h"
#include "libsiedler2/ArchivItem_Map_Header.h"
#include "libsiedler2/ErrorCodes.h"
#include "libsiedler2/prototypen.h"
#include "s25util/tmpFile.h"
#include <boost/filesystem/operations.hpp>
#include <stdexcept>

namespace rttr::mapGenerator {
namespace {
namespace bfs = boost::filesystem;
using libsiedler2::ArchivItem_Map;
using libsiedler2::MapLayer;

void verifySavedMap(const bfs::path& file, const ArchivItem_Map& source, const std::string& name)
{
    libsiedler2::Archiv loaded;
    if(const int ec = libsiedler2::loader::loadMAP(file, loaded))
        throw std::runtime_error(libsiedler2::getErrorString(ec));
    const auto& map = dynamic_cast<const ArchivItem_Map&>(*loaded[0]);
    const auto& header = map.getHeader();
    const auto& original = source.getHeader();
    if(header.getName() != name || header.getWidth() != original.getWidth() || header.getHeight() != original.getHeight()
       || header.getNumPlayers() != original.getNumPlayers() || header.getGfxSet() != original.getGfxSet())
        throw std::runtime_error("Saved map header differs from the preview.");
    for(unsigned i = 0; i < ArchivItem_Map::NUM_SWD_LAYERS; ++i)
    {
        const auto layer = static_cast<MapLayer>(i);
        if(!map.hasLayer(layer) || map.getLayer(layer) != source.getLayer(layer))
            throw std::runtime_error("Saved map data differs from the preview.");
    }
}
} // namespace

bfs::path saveGeneratedMap(const bfs::path& directory, const libsiedler2::Archiv& archive, const std::string& name)
{
    // SWD names are stored in a 24-byte OEM field, including the terminator.
    constexpr auto allowed = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 -_";
    if(name.empty() || name.size() > 23 || name.front() == ' ' || name.back() == ' '
       || name.find_first_not_of(allowed) != std::string::npos)
        throw std::runtime_error("Use 1-23 letters (A-Z, a-z), digits, internal spaces, - or _.");
    const auto* source = dynamic_cast<const ArchivItem_Map*>(archive[0]);
    if(!source || !source->hasLayer(MapLayer::Altitude))
        throw std::runtime_error("Generate a map before saving.");

    // Keep the preview immutable. The name belongs to the SWD header, not the outer archive item.
    auto header = libsiedler2::clone(source->getHeader());
    header->setName(name);
    const auto nodes = size_t(header->getWidth()) * header->getHeight();
    ArchivItem_Map map;
    map.init(std::move(header));
    for(unsigned i = 0; i < ArchivItem_Map::NUM_SWD_LAYERS; ++i)
    {
        const auto layer = static_cast<MapLayer>(i);
        if(!source->hasLayer(layer) || source->getLayer(layer).size() != nodes)
            throw std::runtime_error("Incomplete generated map.");
        map.getLayer(layer) = source->getLayer(layer);
    }
    map.extraInfo = source->extraInfo;

    bfs::create_directories(directory);
    // GameClient also copies hosted maps by filename to Played. Keep that cache distinct across saves.
    const auto destination = directory / bfs::unique_path(name + "-%%%%%%%%.swd");
    TmpFile temp(".swd");
    if(!temp.isValid())
        throw std::runtime_error("Could not create a temporary map.");
    if(const int ec = map.write(temp.getStream()))
        throw std::runtime_error(libsiedler2::getErrorString(ec));
    temp.close();
    if(!temp.getStream())
        throw std::runtime_error("Could not finish writing the map.");
    verifySavedMap(temp.filePath, *source, name);
    bfs::copy_file(temp.filePath, destination); // Default is fail if the destination already exists.
    return destination;
}

} // namespace rttr::mapGenerator
