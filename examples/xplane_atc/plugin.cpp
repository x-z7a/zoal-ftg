// The example host: X-Plane's own ATC in, zoal_ftg's green lights out.
#include "atc_log.hpp"

#include "zoal_ftg/follow_the_greens.hpp"

#include "XPLMPlugin.h"
#include "XPLMProcessing.h"
#include "XPLMUtilities.h"

#include <cstdio>
#include <optional>
#include <string>

namespace {

constexpr float kPollS = 1.0f;

struct AtcLog {
  atc_log::Tail tail;
  atc_log::Parser parser;
};
std::optional<AtcLog> g_atc;

float poll_atc(float, float, int, void *) {
  // X-Plane holds the log's latest lines in buffers of its own, out of
  // fflush's reach. XPLMDebugString flushes all its logs, not just Log.txt
  // (seen in 12.4.4, undocumented); the empty string adds nothing to that one.
  XPLMDebugString("");
  g_atc->tail.read_into(g_atc->parser);
  if (const auto &route = g_atc->parser.route()) {
    zoal_ftg::set_route(*route);
  } else {
    zoal_ftg::clear_route();
  }
  return kPollS;
}

// <plugin>/<platform>/<name>.xpl -> <plugin>
std::string plugin_root() {
  char path[1024] = {};
  XPLMGetPluginInfo(XPLMGetMyID(), nullptr, path, nullptr, nullptr);
  std::string root(path);
  for (int up = 0; up < 2; ++up) {
    root.erase(root.find_last_of("/\\"));
  }
  return root;
}

} // namespace

PLUGIN_API int XPluginStart(char *name, char *sig, char *desc) {
  // Before any path is asked for: POSIX paths on macOS, not HFS ones.
  XPLMEnableFeature("XPLM_USE_NATIVE_PATHS", 1);
  std::snprintf(name, 256, "zoal-ftg example");
  std::snprintf(sig, 256, "ai.zoal.ftg.example");
  std::snprintf(desc, 256, "Follow the greens for X-Plane's own ATC");
  return 1;
}

PLUGIN_API void XPluginStop() {}

PLUGIN_API int XPluginEnable() {
  zoal_ftg::Options options;
  options.objects_dir = plugin_root() + "/objects";
  zoal_ftg::start(options);
  char system_path[1024] = {};
  XPLMGetSystemPath(system_path);
  // From the top: a clearance given before the plugin was enabled counts.
  g_atc.emplace(AtcLog{atc_log::Tail(std::string(system_path) + "Log_ATC.txt"), {}});
  XPLMRegisterFlightLoopCallback(poll_atc, kPollS, nullptr);
  return 1;
}

PLUGIN_API void XPluginDisable() {
  XPLMUnregisterFlightLoopCallback(poll_atc, nullptr);
  g_atc.reset();
  zoal_ftg::stop();
}

PLUGIN_API void XPluginReceiveMessage(XPLMPluginID, int, void *) {}
