// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <boost/filesystem/path.hpp>
#include <string>

namespace libsiedler2 {
class Archiv;
}

namespace rttr::mapGenerator {

/// Save the exact generated preview as a new SWD. Throws std::runtime_error on failure.
boost::filesystem::path saveGeneratedMap(const boost::filesystem::path& directory, const libsiedler2::Archiv& archive,
                                         const std::string& name);

} // namespace rttr::mapGenerator
