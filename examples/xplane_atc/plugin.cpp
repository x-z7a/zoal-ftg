// The example host: X-Plane's own ATC in, zoal_ftg's green lights out.
#include "atc_source.hpp"

#include "zoal_ftg/follow_the_greens.hpp"

#include "XPLMPlugin.h"
#include "XPLMProcessing.h"
#include "XPLMUtilities.h"

#include <cstdio>
#include <string>
#include <utility>

namespace {

constexpr float kPollS = 1.0f;

float poll_atc(float, float, int, void *) {
  if (auto route = atc_source::poll()) {
    zoal_ftg::set_route(std::move(*route));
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
  XPLMRegisterFlightLoopCallback(poll_atc, kPollS, nullptr);
  return 1;
}

PLUGIN_API void XPluginDisable() {
  XPLMUnregisterFlightLoopCallback(poll_atc, nullptr);
  zoal_ftg::stop();
}

PLUGIN_API void XPluginReceiveMessage(XPLMPluginID, int, void *) {}
