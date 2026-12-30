#include "Editor.h"

#include <cmath>
#include <cstdlib>
#include <memory>

#include "../midi/MidiDevices.h"
#include "../plugin/Spacelizer.h"
#include "Controls.h"
#include "IPopupMenuControl.h"
#include "Stage.h"

namespace spacelizer {

using namespace ui;

namespace {

struct Tab {
  const char* name;
  std::vector<int> params;
};

const std::vector<Tab>& tabs() {
  static const std::vector<Tab> all = {
      {"GRAINS", {kRate, kDensity, kTimeScatter, kChance, kBurst, kBurstSpread, kLength, kLengthScatter, kVoices}},
      {"NOTES",
       {kChord, kInterval, kIntervalChance, kOctavesDown, kOctavesUp, kOctaveSpread, kChoice, kFit, kScaleRoot, kScale, kLowest, kHighest}},
      {"CLOUD", {kAttack, kRelease, kLevel, kVelocityScatter, kLatch, kSeed}},
      {"MIDI", {kOutputChannel, kInputChannel, kControllers}},
  };
  return all;
}

const char* groupOf(int tab) { return tabs()[tab].name; }

void showTab(IGraphics& graphics, int shown) {
  for (int i = 0; i < static_cast<int>(tabs().size()); i++)
    graphics.ForControlInGroup(groupOf(i), [&](IControl* control) { control->Hide(i != shown); });
}

/** The system's ports, after what is played without one. */
std::vector<PickControl::Option> systemPorts(const Spacelizer& plugin) {
#ifdef APP_API
  std::vector<PickControl::Option> options{{"", "port in Preferences"}};
#else
  std::vector<PickControl::Option> options{{"", "to the DAW"}};
#endif
  const std::vector<std::string> names = midiDeviceNames();
  const std::string chosen = plugin.systemPort();
  const int found = chosen.empty() ? -1 : findMidiDevice(names, chosen);
  for (int i = 0; i < static_cast<int>(names.size()); i++) options.push_back({i == found ? chosen : names[i], names[i]});
  if (!chosen.empty() && found < 0) options.push_back({chosen, chosen + " (missing)"});
  return options;
}

/** The preset that all settings agree with, or nothing. */
std::string chosenPreset(const Spacelizer& plugin) {
  for (const Preset& preset : presets()) {
    bool same = true;
    for (int param = 0; param < kNumParams && same; param++) {
      const double value = presetValue(plugin, preset, param);
      same = value < 0 || std::abs(value - plugin.GetParam(param)->GetNormalized()) < 1e-4;
    }
    if (same) return preset.name;
  }
  return "";
}

void choosePreset(Spacelizer& plugin, const std::string& name) {
  for (const Preset& preset : presets()) {
    if (name != preset.name) continue;
    for (int param = 0; param < kNumParams; param++)
      if (const double value = presetValue(plugin, preset, param); value >= 0) setParam(plugin, param, value);
  }
}

}  // namespace

void layOutEditor(IGraphics& graphics, Spacelizer& plugin) {
  IGraphics* g = &graphics;
  g->LoadFont(kMedium, FONT_MEDIUM_FN);
  g->LoadFont(kSemiBold, FONT_SEMIBOLD_FN);
  g->EnableMouseOver(true);
  g->AttachCornerResizer(EUIResizerMode::Scale, false, faded(kCream, 0.25), faded(kCream, 0.6), kPitchColor);

  // Menus are drawn in the window itself: some hosts don't let a plugin open the system's.
  g->AttachPopupMenuControl(letters(16, kCream));
  if (IPopupMenuControl* menu = g->GetPopupMenuControl()) {
    menu->SetPanelColor(IColor(255, 38, 24, 58));
    menu->SetPanelBorderColor(faded(kCream, 0.25));
    menu->SetCellBackgroundColor(kPitchColor);
    menu->SetItemMouseoverColor(kNight);
    menu->SetItemColor(kCream);
    menu->SetDisabledItemColor(faded(kCream, 0.45));
    menu->SetSeparatorColor(faded(kCream, 0.2));
  }

  const IRECT bounds = g->GetBounds();
  g->AttachPanelBackground(kNight);
  g->AttachControl(new ILambdaControl(
      bounds, [](ILambdaControl* control, IGraphics& g, IRECT& r) { fillBands(g, r, {{kNight, 0}, {kViolet, 0.6f}, {kDusk, 1}}); },
      DEFAULT_ANIMATION_DURATION, false, false, iplug::kNoParameter, true));

  const IRECT inside = bounds.GetPadded(-16);
  const IRECT settings = inside.GetFromRight(330);
  const IRECT play = inside.GetReducedFromRight(330 + 16);

  // Above the stage
  const IRECT header = play.GetFromTop(34);
  g->AttachControl(new ITextControl(header, "SPACELIZER", letters(28, kCream, EAlign::Near, kSemiBold)));
  g->AttachControl(new PickControl(
      header.GetFromRight(300), "PRESET", "",
      [&plugin] {
        std::vector<PickControl::Option> options{{"", "your own"}};
        for (const Preset& preset : presets()) options.push_back({preset.name, preset.name});
        return options;
      },
      [&plugin] { return chosenPreset(plugin); }, [&plugin](const std::string& name) { choosePreset(plugin, name); }));

  const IRECT cards = play.GetFromBottom(92);
  g->AttachControl(new StageControl(IRECT(play.L, header.B + 10, play.R, cards.T - 10), plugin));
  g->AttachControl(new SourceControl(cards.GetReducedFromRight(200 + 12), plugin));
  g->AttachControl(new DensityControl(cards.GetFromRight(200), plugin));

  // The settings
  const auto shown = std::make_shared<int>(0);
  const int count = static_cast<int>(tabs().size());
  for (int i = 0; i < count; i++)
    g->AttachControl(new ButtonControl(
        settings.GetFromTop(34).SubRectHorizontal(count, i).GetHPadded(-2).GetVPadded(-2),
        [shown, i] { return ButtonControl::Look{groupOf(i), *shown == i}; },
        [shown, i, g] {
          *shown = i;
          showTab(*g, i);
        }));

  const IRECT panel = settings.GetReducedFromTop(44);
  g->AttachControl(new IPanelControl(panel, kPanel, false));
  const IRECT rows = panel.GetPadded(-10);
  for (int i = 0; i < count; i++) {
    float y = rows.T;
    const auto next = [&] {
      const IRECT row(rows.L, y, rows.R, y + RowControl::kHeight);
      y = row.B + 4;
      return row;
    };
    if (tabs()[i].params.front() == kOutputChannel)
      g->AttachControl(new PickControl(
                           next(), "OUTPUT", "", [&plugin] { return systemPorts(plugin); }, [&plugin] { return plugin.systemPort(); },
                           [&plugin](const std::string& name) { plugin.chooseSystemPort(name); }),
                       iplug::kNoTag, groupOf(i));
    for (int param : tabs()[i].params) g->AttachControl(new RowControl(next(), param), iplug::kNoTag, groupOf(i));
  }
  g->AttachControl(new HelpControl(rows.GetFromBottom(98)));
  showTab(*g, *shown);
}

}  // namespace spacelizer
