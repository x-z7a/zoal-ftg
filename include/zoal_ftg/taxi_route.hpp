#ifndef ZOAL_FTG_TAXI_ROUTE_HPP
#define ZOAL_FTG_TAXI_ROUTE_HPP

#include <string>
#include <vector>

namespace zoal_ftg {

struct RoutePoint {
  double lat_deg = 0.0;
  double lon_deg = 0.0;
  // The runway the aircraft stops before here: a stop bar. Empty for none.
  std::string hold_short;
};

// A taxi route as ATC cleared it.
struct TaxiRoute {
  // ICAO code, as in apt.dat.
  std::string airport;
  // The clearance as said: "runway 25 via A, B" is destination "25" and
  // taxiways {"A", "B"}.
  std::vector<std::string> taxiways;
  std::string destination;
  // The route in order, for an ATC that knows where it runs. Left empty, the
  // route is to be found from the names above (not implemented yet).
  std::vector<RoutePoint> points;
};

inline bool operator==(const RoutePoint &a, const RoutePoint &b) {
  return a.lat_deg == b.lat_deg && a.lon_deg == b.lon_deg && a.hold_short == b.hold_short;
}

inline bool operator==(const TaxiRoute &a, const TaxiRoute &b) {
  return a.airport == b.airport && a.taxiways == b.taxiways && a.destination == b.destination &&
         a.points == b.points;
}

inline bool operator!=(const TaxiRoute &a, const TaxiRoute &b) { return !(a == b); }

} // namespace zoal_ftg

#endif // ZOAL_FTG_TAXI_ROUTE_HPP
