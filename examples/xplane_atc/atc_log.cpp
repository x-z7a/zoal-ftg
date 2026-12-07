#include "atc_log.hpp"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <utility>

namespace atc_log {

namespace {

bool starts_with(const std::string &text, const std::string &prefix) {
  return text.compare(0, prefix.size(), prefix) == 0;
}

// The word after `before`, up to a space or punctuation; empty when absent.
std::string word_after(const std::string &text, const std::string &before) {
  const auto at = text.find(before);
  if (at == std::string::npos) {
    return {};
  }
  const auto start = at + before.size();
  const auto end = text.find_first_of(" ,.", start);
  return text.substr(start, end == std::string::npos ? end : end - start);
}

} // namespace

void Parser::feed(const std::string &line) {
  // "0:01:13.868 D/ATC: <message>"
  const std::string tag = "/ATC: ";
  const auto at = line.find(tag);
  if (at == std::string::npos) {
    return;
  }
  const std::string message = line.substr(at + tag.size());

  if (starts_with(message, "Route change for ")) {
    in_route_ = starts_with(message, "Route change for p=0 ");
    if (in_route_) {
      waypoints_.clear();
    }
    return;
  }
  if (starts_with(message, "  Wpt ")) {
    const auto position = message.rfind("') lon=");
    Waypoint waypoint;
    if (in_route_ && position != std::string::npos &&
        std::sscanf(message.c_str() + position, "') lon=%lf, lat=%lf", &waypoint.lon_deg,
                    &waypoint.lat_deg) == 2) {
      waypoints_.push_back(std::move(waypoint));
    }
    return;
  }
  if (starts_with(message, "    Seg '")) {
    // "Runway - Takeoff @ Aspen-Pitkin County/KASE rwy 15"
    const auto rwy = message.rfind(" rwy ");
    if (in_route_ && !waypoints_.empty() && rwy != std::string::npos) {
      const auto slash = message.rfind('/', rwy);
      if (slash != std::string::npos) {
        waypoints_.back().airport = message.substr(slash + 1, rwy - slash - 1);
      }
    }
    return;
  }
  if (starts_with(message, "Setting assigned runway for p=0 ")) {
    airport_ = word_after(message, ") at ");
    return;
  }
  if (starts_with(message, "Tx CC p=0 ")) {
    hold_short_ = word_after(message, "hold short of runway ");
    return;
  }
  if (starts_with(message, "Created aircraft ") && message.find(" as p=0 ") != std::string::npos) {
    // A new flight.
    *this = Parser();
    return;
  }
  if (!starts_with(message, "p=0 ")) {
    return;
  }
  const auto status = message.find("): Status ");
  if (status != std::string::npos) {
    std::size_t issued = 0;
    if (std::sscanf(message.c_str() + status, "): Status Taxi (%zu points issued", &issued) == 1) {
      issued_ = cleared(issued);
    } else {
      issued_.reset();
      route_.reset();
    }
  } else if (issued_ && message.find("): Action ReadbackDone (Success)") != std::string::npos) {
    route_ = std::move(issued_);
    issued_.reset();
  }
}

std::optional<zoal_ftg::TaxiRoute> Parser::cleared(std::size_t issued) const {
  const std::size_t count = std::min(issued, waypoints_.size());
  if (count < 2) {
    return std::nullopt;
  }
  zoal_ftg::TaxiRoute route;
  route.airport = airport_;
  // The runway taxied to names the field, if there is one.
  for (std::size_t i = count - 1; i < waypoints_.size(); ++i) {
    if (!waypoints_[i].airport.empty()) {
      route.airport = waypoints_[i].airport;
      break;
    }
  }
  for (std::size_t i = 0; i < count; ++i) {
    route.points.push_back({waypoints_[i].lat_deg, waypoints_[i].lon_deg, {}});
  }
  route.points.back().hold_short = hold_short_;
  return route;
}

void Tail::read_into(Parser &parser) {
  std::ifstream file(path_, std::ios::binary | std::ios::ate);
  if (!file) {
    return;
  }
  const auto size = static_cast<std::size_t>(file.tellg());
  if (size < offset_) {
    // Another file by the same name.
    offset_ = 0;
    partial_.clear();
  }
  if (size == offset_) {
    return;
  }
  std::string added(size - offset_, '\0');
  file.seekg(static_cast<std::streamoff>(offset_));
  file.read(added.data(), static_cast<std::streamsize>(added.size()));
  added.resize(static_cast<std::size_t>(file.gcount()));
  offset_ += added.size();
  partial_ += added;

  std::size_t start = 0;
  for (auto end = partial_.find('\n'); end != std::string::npos; end = partial_.find('\n', start)) {
    std::string line = partial_.substr(start, end - start);
    if (!line.empty() && line.back() == '\r') {
      line.pop_back();
    }
    parser.feed(line);
    start = end + 1;
  }
  partial_.erase(0, start);
}

} // namespace atc_log
