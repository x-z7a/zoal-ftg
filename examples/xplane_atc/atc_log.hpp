#ifndef ZOAL_FTG_EXAMPLE_ATC_LOG_HPP
#define ZOAL_FTG_EXAMPLE_ATC_LOG_HPP

#include "zoal_ftg/taxi_route.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// X-Plane's own ATC, read from the Log_ATC.txt it writes as it runs. There is
// no SDK call or dataref for it. The lines about the user's aircraft (p=0):
//
//   Tx CC p=0 121.900: ... runway 15 taxi via A4 and 33, hold short of runway 15
//   Route change for p=0 (N12345)         the route, as waypoints between ==== lines
//   p=0 (N12345): Status Taxi (13 points issued )   cleared to its 13th waypoint
//   p=0 (N12345): Action ReadbackDone (Success)
//
// The format is X-Plane 12.4.4's, and undocumented. No SDK here.
namespace atc_log {

class Parser {
public:
  // One line of the log, without its newline.
  void feed(const std::string &line);
  // The route to light: cleared and read back, until ATC's status for the
  // aircraft is something other than taxi.
  const std::optional<zoal_ftg::TaxiRoute> &route() const { return route_; }

private:
  struct Waypoint {
    double lat_deg = 0.0;
    double lon_deg = 0.0;
    // Of the runway segment leaving it, if that is one.
    std::string airport;
  };

  std::optional<zoal_ftg::TaxiRoute> cleared(std::size_t issued) const;

  bool in_route_ = false;
  std::vector<Waypoint> waypoints_;
  std::string airport_;
  std::string hold_short_;
  // Cleared, not read back yet.
  std::optional<zoal_ftg::TaxiRoute> issued_;
  std::optional<zoal_ftg::TaxiRoute> route_;
};

// Feeds a parser what was added to a file since the last call.
class Tail {
public:
  explicit Tail(std::string path) : path_(std::move(path)) {}
  void read_into(Parser &parser);

private:
  std::string path_;
  std::size_t offset_ = 0;
  std::string partial_;
};

} // namespace atc_log

#endif // ZOAL_FTG_EXAMPLE_ATC_LOG_HPP
