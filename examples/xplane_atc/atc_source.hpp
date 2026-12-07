#ifndef ZOAL_FTG_EXAMPLE_ATC_SOURCE_HPP
#define ZOAL_FTG_EXAMPLE_ATC_SOURCE_HPP

#include "zoal_ftg/taxi_route.hpp"

#include <optional>

// X-Plane's own ATC, read for the taxi routes it clears the user along.
namespace atc_source {

// The taxi route cleared since the last call, if there was one. Main thread.
std::optional<zoal_ftg::TaxiRoute> poll();

} // namespace atc_source

#endif // ZOAL_FTG_EXAMPLE_ATC_SOURCE_HPP
