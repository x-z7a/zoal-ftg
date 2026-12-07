#ifndef ZOAL_FTG_CORE_SCENERY_HPP
#define ZOAL_FTG_CORE_SCENERY_HPP

#include <string>
#include <vector>

// Which scenery pack, and so which apt.dat, this sim draws an airport from.
namespace zoal_ftg::core {

inline constexpr const char *kGlobalAirports = "Global Airports";

// The scenery packs of Custom Scenery/scenery_packs.ini in the order X-Plane
// draws them (first wins): each enabled `SCENERY_PACK <path>` line's path,
// trailing '/' or '\\' removed, '\\' turned to '/'. The `*GLOBAL_AIRPORTS*`
// entry is returned as kGlobalAirports. `SCENERY_PACK_DISABLED` lines, the
// header and blank lines are skipped. Lines may end in "\r\n".
std::vector<std::string> scenery_pack_order(const std::string &ini_text);

// Whether apt.dat text holds the airport: a header row of code 1, 16 or 17
// whose fifth whitespace-separated field is icao (case-insensitive).
bool apt_dat_has_airport(const std::string &apt_text, const std::string &icao);

// The scenery X-Plane draws icao from: the
// folder name (last path component) of the first pack, in
// scenery_pack_order of <xplane_root>/Custom Scenery/scenery_packs.ini,
// whose "Earth nav data/apt.dat" has it, or kGlobalAirports once the
// *GLOBAL_AIRPORTS* entry is reached or no pack has it. A relative pack path
// is under xplane_root; an absolute one is used as it is. A missing or
// unreadable file is a pack without the airport.
std::string scenery_for_airport(const std::string &xplane_root, const std::string &icao);

// The apt.dat X-Plane draws icao from, found as scenery_for_airport finds the
// pack: that pack's "Earth nav data/apt.dat", or Global Airports' under
// <xplane_root>/Global Scenery.
std::string apt_dat_for_airport(const std::string &xplane_root, const std::string &icao);

} // namespace zoal_ftg::core

#endif // ZOAL_FTG_CORE_SCENERY_HPP
