# zoal-ftg

Follow the greens for X-Plane 12: a static library that takes the taxi route
ATC cleared and lights it, green lead-on lights on the stretch ahead of the
aircraft and a red stop bar at the hold short. Extracted from zoal-atc.

```cpp
#include "zoal_ftg/follow_the_greens.hpp"

zoal_ftg::start({plugin_root + "/objects"});  // XPluginEnable
zoal_ftg::set_route(route);                   // whenever ATC clears one, any thread
zoal_ftg::clear_route();                      // lights out
zoal_ftg::stop();                             // XPluginDisable
```

The library runs its own flight loop and decides nothing about ATC: the host
says what the route is and when it is over. The host enables
`XPLM_USE_NATIVE_PATHS` and ships `resources/objects/` with its plugin.

## Layout

| path | |
| --- | --- |
| `include/zoal_ftg/` | the public interface, free of the SDK |
| `src/core/` | geometry, apt.dat and scenery lookup; no SDK, tested in `tests/` |
| `src/xplane/` | places the lights in the sim |
| `resources/objects/` | the light objects |
| `examples/xplane_atc/` | the example plugin: X-Plane's own ATC in, greens out |

## Building

```sh
make test            # SDK-free tests
make plugin          # libzoal_ftg.a and the example; fetches the X-Plane SDK into sdk/
make install-plugin  # into ~/X-Plane 12, or XPLANE_PLUGINS_DIR=
```

From another CMake project, set `ZOAL_FTG_XPLANE_SDK`, `add_subdirectory` this
one and link `zoal_ftg::zoal_ftg`.

## The example and X-Plane's ATC

X-Plane offers no SDK call or dataref for its ATC, but it writes
`Log_ATC.txt` as it runs, and with each taxi clearance the route's waypoints.
The example follows that file (`examples/xplane_atc/atc_log.hpp` has the
lines it reads). It lights the waypoints issued once they are read back, and
puts them out when ATC's status for the aircraft is no longer taxi.

The format is undocumented and was read from one clearance, a departure from
KASE in X-Plane 12.4.4. Not seen yet: taxi to a gate, and a clearance that
stops short of a runway to cross. The stop bar goes on the last waypoint issued
when the controller says "hold short of runway"; that this is the holding
point is inferred from that one clearance.

Don't run the example beside zoal-atc: both light routes.

## License

GPLv3 with an X-Plane SDK linking exception, as zoal-atc: see `LICENSE` and
`LICENSE-EXCEPTION`.
