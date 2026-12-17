#pragma once
#include "input_rev5.h"
namespace KeyboardGuide {void begin();void close();void invalidate();void poll();bool input(const BPCInput::Event& event);}
