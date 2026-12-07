#include "test_support.hpp"
#include "core/scenery.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>

using namespace zoal_ftg::core;
using test::require;

namespace {

void write(const std::filesystem::path &path, const std::string &text) {
  std::filesystem::create_directories(path.parent_path());
  std::ofstream(path, std::ios::binary) << text;
}

void pack_order_reads_enabled_packs() {
  const std::string ini =
      "I\r\n1000 Version\r\nSCENERY\r\n\r\n"
      "SCENERY_PACK Custom Scenery/CYYZ Toronto/\r\n"
      "SCENERY_PACK_DISABLED Custom Scenery/Old KJFK/\r\n"
      "SCENERY_PACK *GLOBAL_AIRPORTS*\r\n"
      "SCENERY_PACK Custom Scenery\\Mesh\\\r\n";
  auto order = scenery_pack_order(ini);
  require(order.size() == 3, "three enabled packs, got " + std::to_string(order.size()));
  require(order[0] == "Custom Scenery/CYYZ Toronto", "first: " + order[0]);
  require(order[1] == kGlobalAirports, "global marker: " + order[1]);
  require(order[2] == "Custom Scenery/Mesh", "backslashes: " + order[2]);
}

void apt_dat_finds_headers() {
  const std::string apt = "I\n1200 Generated\n\n1    569 1 0 CYYZ Toronto Pearson\n100 ...\n"
                          "16 0 0 0 H123 Heliport\n";
  require(apt_dat_has_airport(apt, "cyyz"), "land airport, case-insensitive");
  require(apt_dat_has_airport(apt, "H123"), "heliport header");
  require(!apt_dat_has_airport(apt, "CYUL"), "absent");
  require(!apt_dat_has_airport("100 0 0 0 CYYZ\n", "CYYZ"), "not a header row");
}

void the_first_pack_with_the_airport_wins() {
  const auto root = std::filesystem::temp_directory_path() / "zoal_ftg_scenery_test";
  std::filesystem::remove_all(root);
  write(root / "Custom Scenery/scenery_packs.ini",
        "I\n1000 Version\nSCENERY\n\n"
        "SCENERY_PACK Custom Scenery/Toronto HD/\n"
        "SCENERY_PACK Custom Scenery/Montreal/\n"
        "SCENERY_PACK *GLOBAL_AIRPORTS*\n"
        "SCENERY_PACK Custom Scenery/Ottawa Late/\n");
  write(root / "Custom Scenery/Toronto HD/Earth nav data/apt.dat", "I\n1 569 1 0 CYYZ Pearson\n");
  write(root / "Custom Scenery/Montreal/Earth nav data/apt.dat", "I\n1 118 1 0 CYUL Trudeau\n");
  write(root / "Custom Scenery/Ottawa Late/Earth nav data/apt.dat", "I\n1 374 1 0 CYOW Ottawa\n");
  require(scenery_for_airport(root.string(), "CYYZ") == "Toronto HD", "custom pack");
  require(scenery_for_airport(root.string(), "CYUL") == "Montreal", "second pack");
  require(scenery_for_airport(root.string(), "CYOW") == kGlobalAirports,
          "a pack below the global airports loses to them");
  require(scenery_for_airport(root.string(), "EGLL") == kGlobalAirports, "nobody's: global");
  require(scenery_for_airport((root / "nowhere").string(), "CYYZ") == kGlobalAirports,
          "no ini: global");
  std::filesystem::remove_all(root);
}

} // namespace

int main() {
  pack_order_reads_enabled_packs();
  apt_dat_finds_headers();
  the_first_pack_with_the_airport_wins();
  std::cout << "scenery tests passed\n";
  return 0;
}
