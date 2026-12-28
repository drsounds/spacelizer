#pragma once

#include "IPlug_include_in_plug_hdr.h"

class Spacelizer;

namespace spacelizer {

/** Fills an empty window with the cloud, what it is made of, and the settings. */
void layOutEditor(iplug::igraphics::IGraphics& graphics, Spacelizer& plugin);

}  // namespace spacelizer
