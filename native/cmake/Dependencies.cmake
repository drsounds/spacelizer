# What the plugin is built from, each at one version that can't change underneath it. To work on one
# of them, point FETCHCONTENT_SOURCE_DIR_<NAME> at a copy.

include(FetchContent)

# Downloads without building: there is no such directory in any of them.
function(spacelizer_fetch name url hash)
  FetchContent_Declare(${name} URL ${url} URL_HASH SHA256=${hash} SOURCE_SUBDIR none ${ARGN})
  FetchContent_MakeAvailable(${name})
  string(TOLOWER ${name} lower)
  set(${lower}_SOURCE_DIR ${${lower}_SOURCE_DIR} PARENT_SCOPE)
endfunction()

# --- iPlug2 is the plugin framework and draws the interface. It wants the SDKs inside itself ---

spacelizer_fetch(iplug2
  https://github.com/iPlug2/iPlug2/archive/04619fa22e87946e4a01a95dff5b0c7fb4d91f2b.tar.gz
  eeba7c81268fc2a4e7f7715124fae774621a6ba4c50144234c88080b5c48e1c7)
set(IPLUG2_DIR ${iplug2_SOURCE_DIR})
set(sdks ${IPLUG2_DIR}/Dependencies/IPlug)

if(SPACELIZER_PLUGIN OR NOT DEFINED SPACELIZER_PLUGIN)
  # VST 3 SDK 3.8.1
  set(vst3 https://github.com/steinbergmedia)
  spacelizer_fetch(vst3_base ${vst3}/vst3_base/archive/fcf9da0bd27a16f7f03773a3a39822f28f5c8477.tar.gz
    3753d45a79b5e324c2843d74a18c8f1117fe0b1118fa9312658aecf6360ec603 SOURCE_DIR ${sdks}/VST3_SDK/base)
  spacelizer_fetch(vst3_pluginterfaces ${vst3}/vst3_pluginterfaces/archive/4f547e8e102b47de4a8b8aaf343c73b700786372.tar.gz
    ee70777eebb8450fc04fae2a6dd452f723d12bfb8222af443b8c1f8a9259089a SOURCE_DIR ${sdks}/VST3_SDK/pluginterfaces)
  spacelizer_fetch(vst3_public_sdk ${vst3}/vst3_public_sdk/archive/586dc5e6c8012c3e4b01c79389375cbe96bdb1da.tar.gz
    71319491b771068b8e2c5374c22830a339677e9d54c4cd33af4a0aa210e4c838 SOURCE_DIR ${sdks}/VST3_SDK/public.sdk)
  # CLAP 1.2.11
  spacelizer_fetch(clap https://github.com/free-audio/clap/archive/refs/tags/1.2.11.tar.gz
    a107b95a7a3e2f5aed661f2774cd0d49e4e7f8e340c33819606a1101aa700a14 SOURCE_DIR ${sdks}/CLAP_SDK)
  spacelizer_fetch(clap_helpers https://github.com/free-audio/clap-helpers/archive/a380c978f429103e08afc1d17e9efbf3e3c96ee2.tar.gz
    e902dd65e6b3996c656ece9dfb09e57d7cc28b118ba482cbdf61a1dbdf27abbf SOURCE_DIR ${sdks}/CLAP_HELPERS)
endif()
