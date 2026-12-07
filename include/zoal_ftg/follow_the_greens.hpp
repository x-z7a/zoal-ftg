#ifndef ZOAL_FTG_FOLLOW_THE_GREENS_HPP
#define ZOAL_FTG_FOLLOW_THE_GREENS_HPP

#include "zoal_ftg/taxi_route.hpp"

#include <string>

// Follow the greens for an X-Plane plugin: give it the taxi route ATC cleared
// and it lights the stretch ahead of the aircraft in green, with a red stop
// bar at the hold short. It runs its own flight loop; there is nothing to tick.
namespace zoal_ftg {

struct Options {
  // The folder holding this library's resources/objects/*.obj, which ship
  // with the host plugin.
  std::string objects_dir;
  // How many lights a second the running pulse steps; 0 for steady greens.
  double pulse_rate = 20.0;
};

// Main thread: from XPluginEnable and XPluginDisable. The host must have
// enabled XPLM_USE_NATIVE_PATHS before start().
void start(const Options &options);
void stop();

// Any thread, between start() and stop(). A route replaces the one lit; the
// same route again changes nothing. The caller decides when the lights go out.
void set_route(TaxiRoute route);
void clear_route();

} // namespace zoal_ftg

#endif // ZOAL_FTG_FOLLOW_THE_GREENS_HPP
