#include "atc_log.hpp"
#include "test_support.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

using atc_log::Parser;
using test::near;
using test::require;

namespace {

// A clearance from X-Plane 12.4.4's ATC at KASE, callsign changed: from the
// pilot's request to the read-back, which is the last line.
std::vector<std::string> kase() {
  std::ifstream file(ZOAL_FTG_TEST_DATA "/log_atc_kase.txt");
  std::vector<std::string> lines;
  for (std::string line; std::getline(file, line);) {
    lines.push_back(line);
  }
  require(!lines.empty(), "the log is there");
  return lines;
}

Parser after_kase() {
  Parser parser;
  for (const auto &line : kase()) {
    parser.feed(line);
  }
  return parser;
}

void a_clearance_is_lit_once_read_back() {
  const auto lines = kase();
  Parser parser;
  for (std::size_t i = 0; i + 1 < lines.size(); ++i) {
    parser.feed(lines[i]);
    require(!parser.route(), "not before the read-back");
  }
  parser.feed(lines.back());
  require(parser.route().has_value(), "read back");
  const auto &route = *parser.route();
  require(route.airport == "KASE", "airport: " + route.airport);
  require(route.points.size() == 13, "the points issued, got " + std::to_string(route.points.size()));
  near(route.points.front().lat_deg, 39.222036, 1e-9, "first lat");
  near(route.points.front().lon_deg, -106.865369, 1e-9, "first lon");
  near(route.points.back().lat_deg, 39.228988, 1e-9, "last lat");
  near(route.points.back().lon_deg, -106.871642, 1e-9, "last lon");
  require(route.points.back().hold_short == "15", "stop bar: " + route.points.back().hold_short);
  require(route.points.front().hold_short.empty(), "only at the end");
}

void another_status_or_flight_puts_it_out() {
  auto parser = after_kase();
  parser.feed("0:05:00.000 D/ATC: p=3 (N1): Status Takeoff: 15");
  require(parser.route().has_value(), "another aircraft's status is not ours");
  parser.feed("0:05:00.000 D/ATC: p=0 (N12345): Status Takeoff: 15");
  require(!parser.route(), "taking off");

  parser = after_kase();
  parser.feed("0:09:00.000 I/ATC: Created aircraft 0x77b5fe1800 as p=0 ()");
  require(!parser.route(), "a new flight");
}

void another_aircrafts_route_is_not_ours() {
  Parser parser;
  for (const auto &line : kase()) {
    if (line.find("Status Taxi") != std::string::npos) {
      parser.feed("0:01:20.000 D/ATC: Route change for p=3 (N1)");
      parser.feed("0:01:20.000 D/ATC:   Wpt 0: ('') lon=1.0, lat=2.0");
    }
    parser.feed(line);
  }
  require(parser.route() && parser.route()->points.size() == 13, "ours still");
}

void the_file_is_followed_as_it_grows() {
  const auto path = std::filesystem::temp_directory_path() / "zoal_ftg_atc_log_test.txt";
  std::filesystem::remove(path);
  Parser parser;
  atc_log::Tail tail(path.string());
  tail.read_into(parser); // not there yet
  std::ostringstream text;
  for (const auto &line : kase()) {
    text << line << "\r\n";
  }
  // In pieces that end mid-line.
  const std::string all = text.str();
  for (std::size_t at = 0; at < all.size(); at += 1000) {
    std::ofstream(path, std::ios::binary | std::ios::app) << all.substr(at, 1000);
    tail.read_into(parser);
  }
  require(parser.route() == after_kase().route(), "the same route");
  std::filesystem::remove(path);
}

} // namespace

int main() {
  a_clearance_is_lit_once_read_back();
  another_status_or_flight_puts_it_out();
  another_aircrafts_route_is_not_ours();
  the_file_is_followed_as_it_grows();
  std::cout << "atc_log tests passed\n";
  return 0;
}
