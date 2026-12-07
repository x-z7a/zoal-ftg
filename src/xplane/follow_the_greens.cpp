#include "zoal_ftg/follow_the_greens.hpp"

#include "core/centerlines.hpp"
#include "core/lead_on_lights.hpp"
#include "core/scenery.hpp"

#include "XPLMDataAccess.h"
#include "XPLMGraphics.h"
#include "XPLMInstance.h"
#include "XPLMProcessing.h"
#include "XPLMScenery.h"
#include "XPLMUtilities.h"

#include <chrono>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace zoal_ftg {

namespace {

// How far ahead of the aircraft the route is lit, as real lead-on lights are
// switched in segments ahead of it.
constexpr double kLitAheadM = 400.0;
// Lights are placed again now and then, because the sim's local origin moves
// as the aircraft does and a placed instance does not move with it.
constexpr double kReplaceS = 5.0;
constexpr double kTickS = 0.25;

// The newest set_route() or clear_route() not yet applied: the only state a
// caller on another thread touches.
std::mutex g_inbox_mutex;
bool g_pending = false;
std::optional<TaxiRoute> g_next;

bool g_started = false;
// Options::pulse_rate: lights a second the pulse steps; 0 for steady lights.
double g_pulse_rate = core::kDefaultPulseRate;
// When the running pulse's wave started; below zero before the first.
double g_wave_start = -1.0;
std::string g_system_path;

XPLMObjectRef g_green = nullptr;
XPLMObjectRef g_red = nullptr;
XPLMObjectRef g_flash = nullptr;
XPLMProbeRef g_probe = nullptr;
XPLMDataRef g_lat = nullptr;
XPLMDataRef g_lon = nullptr;
XPLMDataRef g_airport_lights = nullptr;

std::optional<TaxiRoute> g_route;
core::LightPlan g_plan;
double g_along = 0.0;
double g_last_tick = -1.0;
double g_last_placed = -1.0;
// A lit green, with where it was put, so the pulse can be moved onto it each
// frame without probing the terrain.
struct Lamp {
  XPLMInstanceRef instance = nullptr;
  XPLMDrawInfo_t where{};
  float daylight = 1.0f;
};
std::map<std::size_t, Lamp> g_lit;
XPLMInstanceRef g_stop_bar = nullptr;
// The running pulse: one bright lamp of its own, moved from green to green
// during a wave and put out between waves. A lamp switched by an instance
// dataref after placement never showed in the sim, so the pulse moves an
// instance instead.
XPLMInstanceRef g_pulse = nullptr;
std::size_t g_pulse_on = 0;

void log(const std::string &line) {
  XPLMDebugString(("zoal-ftg: " + line + "\n").c_str());
}

double now_s() {
  return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// The one dataref the light objects read, fed per instance: daylight picks
// the day or the night lamp. X-Plane's taxi_g and taxi_r are airport lights,
// off by day.
const char *kInstanceDatarefs[] = {"zoal_ftg/taxi_lights/daylight", nullptr};

float daylight() {
  if (g_airport_lights == nullptr) {
    return 1.0f;
  }
  const float night = XPLMGetDataf(g_airport_lights);
  return night <= 0.0f ? 1.0f : (night >= 1.0f ? 0.0f : 1.0f - night);
}

XPLMDrawInfo_t where_on_ground(const core::Light &light) {
  double x = 0.0, y = 0.0, z = 0.0;
  XPLMWorldToLocal(light.lat_deg, light.lon_deg, 0.0, &x, &y, &z);
  XPLMProbeInfo_t info{};
  info.structSize = sizeof(info);
  if (g_probe != nullptr &&
      XPLMProbeTerrainXYZ(g_probe, static_cast<float>(x), static_cast<float>(y),
                          static_cast<float>(z), &info) == xplm_ProbeHitTerrain) {
    x = info.locationX;
    y = info.locationY;
    z = info.locationZ;
  }
  XPLMDrawInfo_t where{};
  where.structSize = sizeof(where);
  where.x = static_cast<float>(x);
  where.y = static_cast<float>(y);
  where.z = static_cast<float>(z);
  where.heading = static_cast<float>(light.heading_deg);
  return where;
}

void show(Lamp &lamp) {
  const float data[] = {lamp.daylight};
  XPLMInstanceSetPosition(lamp.instance, &lamp.where, data);
}

void place(Lamp &lamp, const core::Light &light) {
  lamp.where = where_on_ground(light);
  lamp.daylight = daylight();
  show(lamp);
}

// The stop bar never pulses.
void place(XPLMInstanceRef instance, const core::Light &light) {
  Lamp lamp{instance};
  place(lamp, light);
}

XPLMInstanceRef make(XPLMObjectRef object) {
  if (object == nullptr) {
    return nullptr;
  }
  return XPLMCreateInstance(object, kInstanceDatarefs);
}

void pulse_out() {
  if (g_pulse != nullptr) {
    XPLMDestroyInstance(g_pulse);
    g_pulse = nullptr;
  }
}

void put_out() {
  pulse_out();
  for (auto &[index, lamp] : g_lit) {
    XPLMDestroyInstance(lamp.instance);
  }
  g_lit.clear();
  if (g_stop_bar != nullptr) {
    XPLMDestroyInstance(g_stop_bar);
    g_stop_bar = nullptr;
  }
}

void light(double now) {
  const auto ahead = core::lights_ahead(g_plan, g_along, kLitAheadM);
  const bool replace = g_last_placed < 0.0 || now - g_last_placed >= kReplaceS;
  std::map<std::size_t, Lamp> lit;
  for (const auto index : ahead) {
    auto found = g_lit.find(index);
    Lamp lamp;
    if (found != g_lit.end()) {
      lamp = found->second;
      g_lit.erase(found);
      if (replace) {
        place(lamp, g_plan.lights[index]);
      }
    } else {
      lamp.instance = make(g_green);
      if (lamp.instance == nullptr) {
        continue;
      }
      place(lamp, g_plan.lights[index]);
    }
    lit.emplace(index, lamp);
  }
  // Behind the aircraft now, or beyond the lit stretch.
  for (auto &[index, lamp] : g_lit) {
    XPLMDestroyInstance(lamp.instance);
  }
  g_lit.swap(lit);

  const bool bar = core::stop_bar_ahead(g_plan, g_along, kLitAheadM);
  if (bar && g_stop_bar == nullptr) {
    g_stop_bar = make(g_red);
    if (g_stop_bar != nullptr) {
      place(g_stop_bar, *g_plan.stop_bar);
    }
  } else if (bar && replace) {
    place(g_stop_bar, *g_plan.stop_bar);
  } else if (!bar && g_stop_bar != nullptr) {
    XPLMDestroyInstance(g_stop_bar);
    g_stop_bar = nullptr;
  }
  if (replace) {
    g_last_placed = now;
  }
}

// Every frame: move the pulse on. g_lit is ordered by index, which is order
// along the route, so its n-th entry is the n-th light ahead. Between waves
// the pulse is put out, and each wave makes it afresh with the sim's light.
void run_pulse(double now) {
  if (g_wave_start < 0.0 || core::pulse_wave_over(g_lit.size(), now - g_wave_start, g_pulse_rate)) {
    g_wave_start = now;
  }
  const auto on = core::pulse_rank(g_lit.size(), now - g_wave_start, g_pulse_rate);
  if (!on || g_flash == nullptr) {
    pulse_out();
    return;
  }
  auto lamp = std::next(g_lit.begin(), static_cast<std::ptrdiff_t>(*on));
  const bool fresh = g_pulse == nullptr;
  if (fresh) {
    g_pulse = make(g_flash);
    if (g_pulse == nullptr) {
      return;
    }
  }
  if (fresh || g_pulse_on != lamp->first) {
    g_pulse_on = lamp->first;
    const float data[] = {lamp->second.daylight};
    XPLMInstanceSetPosition(g_pulse, &lamp->second.where, data);
  }
}

std::string g_objects_dir;
bool g_objects_tried = false;

// The painted centrelines of each airport, read from the apt.dat this sim
// draws it from. Global Airports' file is 380 MB and takes a second or more,
// so it is read on a thread of its own, once per airport; a route is lit as
// given and moved onto the paint when they arrive.
std::mutex g_lines_mutex;
std::map<std::string, std::shared_ptr<const core::Centerlines>> g_lines;
std::vector<std::thread> g_readers;
std::vector<std::string> g_reader_notes;
// The airport the plan was snapped for; empty while it is the line as given.
std::string g_snapped_for;

std::shared_ptr<const core::Centerlines> centerlines_for(const std::string &icao) {
  if (icao.empty()) {
    return nullptr;
  }
  std::lock_guard<std::mutex> lock(g_lines_mutex);
  auto found = g_lines.find(icao);
  if (found != g_lines.end()) {
    return found->second;
  }
  // Marked as asked for, so it is read once.
  g_lines.emplace(icao, nullptr);
  const std::string root = g_system_path;
  g_readers.emplace_back([root, icao] {
    const auto t0 = std::chrono::steady_clock::now();
    const std::string path = core::apt_dat_for_airport(root, icao);
    std::ifstream apt(path, std::ios::binary);
    auto lines = std::make_shared<core::Centerlines>(core::parse_centerlines(apt, icao));
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now() - t0)
                        .count();
    std::lock_guard<std::mutex> lock(g_lines_mutex);
    // The SDK is the main thread's: the line is logged from there.
    g_reader_notes.push_back("read " + std::to_string(lines->segments.size()) +
                             " centreline pieces at " + icao + " from " + path + " in " +
                             std::to_string(ms) + " ms");
    g_lines[icao] = std::move(lines);
  });
  return nullptr;
}

// The plan for the route shown, on the paint when the paint is known.
void plan_current() {
  put_out();
  g_along = 0.0;
  g_last_placed = -1.0;
  g_snapped_for.clear();
  g_plan = {};
  const auto &route = g_route;
  if (!route) {
    return;
  }
  auto points = route->points;
  if (const auto lines = centerlines_for(route->airport)) {
    points = core::snap_to_centerlines(points, *lines);
    g_snapped_for = route->airport;
  }
  g_plan = core::plan_lights(points);
  log("lit a route at " + route->airport + ", " +
      std::to_string(g_plan.lights.size()) + " lights over " +
      std::to_string(static_cast<int>(g_plan.length_m)) + " m" +
      (g_snapped_for.empty() ? " (the line as given; the paint is not read yet)"
                             : " on the painted centreline"));
}

void tick() {
  if (!g_objects_tried) {
    g_objects_tried = true;
    g_green = XPLMLoadObject((g_objects_dir + "taxi_lead_on_green.obj").c_str());
    g_red = XPLMLoadObject((g_objects_dir + "taxi_stop_bar.obj").c_str());
    // Without it the greens are steady; the route still shows.
    g_flash = XPLMLoadObject((g_objects_dir + "taxi_lead_on_pulse.obj").c_str());
    if (g_green == nullptr || g_red == nullptr) {
      log("the light objects are missing from " + g_objects_dir + "; taxi routes are not lit");
    }
  }
  bool pending = false;
  std::optional<TaxiRoute> next;
  {
    std::lock_guard<std::mutex> lock(g_inbox_mutex);
    pending = std::exchange(g_pending, false);
    next.swap(g_next);
  }
  // The same route again changes nothing.
  if (pending && next != g_route) {
    g_route = std::move(next);
    plan_current();
  }
  {
    std::vector<std::string> notes;
    {
      std::lock_guard<std::mutex> lock(g_lines_mutex);
      notes.swap(g_reader_notes);
    }
    for (const auto &note : notes) {
      log(note);
    }
  }
  // The paint arrived for the route already lit: move it onto the paint.
  if (!g_plan.path.empty() && g_snapped_for.empty() && centerlines_for(g_route->airport)) {
    plan_current();
  }
  if (g_plan.path.empty()) {
    return;
  }
  const double now = now_s();
  run_pulse(now);
  if (now - g_last_tick < kTickS) {
    return;
  }
  g_last_tick = now;
  auto along = core::along_route(g_plan, XPLMGetDatad(g_lat), XPLMGetDatad(g_lon), g_along);
  if (!along) {
    // Off the route: nothing ahead of the aircraft to follow.
    put_out();
    return;
  }
  g_along = *along;
  light(now);
}

XPLMFlightLoopID g_flight_loop = nullptr;

float flight_loop(float, float, int, void *) {
  tick();
  return -1.0f; // every frame, for the pulse
}

} // namespace

void start(const Options &options) {
  if (g_started) {
    return;
  }
  // The objects are loaded on the first tick, not here: at plugin start
  // X-Plane has not read its light definitions yet, and refuses every
  // parameterised light ("illegal param light spot_params_bb_day_pm"), so
  // the day lamps and spills never existed. Named lights load either way.
  g_objects_dir = options.objects_dir + "/";
  g_pulse_rate = options.pulse_rate;
  char system_path[1024] = {};
  XPLMGetSystemPath(system_path);
  g_system_path = system_path;
  g_probe = XPLMCreateProbe(xplm_ProbeY);
  g_lat = XPLMFindDataRef("sim/flightmodel/position/latitude");
  g_lon = XPLMFindDataRef("sim/flightmodel/position/longitude");
  g_airport_lights = XPLMFindDataRef("sim/graphics/scenery/airport_light_level");
  // Before the flight model: X-Plane wants instances made and destroyed there.
  XPLMCreateFlightLoop_t loop{};
  loop.structSize = sizeof(loop);
  loop.phase = xplm_FlightLoop_Phase_BeforeFlightModel;
  loop.callbackFunc = flight_loop;
  g_flight_loop = XPLMCreateFlightLoop(&loop);
  XPLMScheduleFlightLoop(g_flight_loop, -1.0f, 1);
  g_started = true;
}

void stop() {
  if (!g_started) {
    return;
  }
  g_started = false;
  XPLMDestroyFlightLoop(g_flight_loop);
  g_flight_loop = nullptr;
  clear_route();
  g_objects_tried = false;
  for (auto &reader : g_readers) {
    reader.join();
  }
  g_readers.clear();
  {
    std::lock_guard<std::mutex> lock(g_lines_mutex);
    g_lines.clear();
    g_reader_notes.clear();
  }
  g_snapped_for.clear();
  put_out();
  g_route.reset();
  g_plan = {};
  if (g_probe != nullptr) {
    XPLMDestroyProbe(g_probe);
    g_probe = nullptr;
  }
  if (g_green != nullptr) {
    XPLMUnloadObject(g_green);
    g_green = nullptr;
  }
  if (g_red != nullptr) {
    XPLMUnloadObject(g_red);
    g_red = nullptr;
  }
  if (g_flash != nullptr) {
    XPLMUnloadObject(g_flash);
    g_flash = nullptr;
  }
}

void set_route(TaxiRoute route) {
  std::lock_guard<std::mutex> lock(g_inbox_mutex);
  g_next = std::move(route);
  g_pending = true;
}

void clear_route() {
  std::lock_guard<std::mutex> lock(g_inbox_mutex);
  g_next.reset();
  g_pending = true;
}

} // namespace zoal_ftg
