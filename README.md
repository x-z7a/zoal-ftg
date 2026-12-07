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

## Status

A route given with `points` is lit, by the code zoal-atc uses. Two parts are
not written, so the example plugin loads but lights nothing:

1. **Routes by name.** X-Plane's ATC says "runway 25 via A, B", not
   coordinates. The library has to find the points over the airport's taxi
   network (apt.dat rows 1201, 1202, 1204). In zoal-atc the console does this
   (`internal/atc/ground/route.go` in the atc repo). Goes in `src/core`, called
   for a route without `points` in `src/xplane/follow_the_greens.cpp`.
2. **Reading X-Plane's ATC** (`examples/xplane_atc/atc_source.cpp`). The SDK
   (4.4.0) has no call for ATC text and `DataRefs.txt` no dataref. To check in
   the sim: whether `Log_ATC.txt` records a taxi clearance given to the user,
   and what the command `sim/developer/dump_atc_state_to_log` writes.

## License

GPLv3 with an X-Plane SDK linking exception, as zoal-atc: see `LICENSE` and
`LICENSE-EXCEPTION`.
