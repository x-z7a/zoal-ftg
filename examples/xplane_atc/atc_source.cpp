#include "atc_source.hpp"

namespace atc_source {

// TODO: not implemented. Where X-Plane's ATC text can be read from is still
// open: see README, "Status".
std::optional<zoal_ftg::TaxiRoute> poll() { return std::nullopt; }

} // namespace atc_source
