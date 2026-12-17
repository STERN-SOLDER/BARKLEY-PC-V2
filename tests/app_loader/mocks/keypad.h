#pragma once
#include <cassert>
extern unsigned boots,handoffs;
struct KeypadMock {void prepareHandoff(){assert(boots>handoffs);++handoffs;}};
extern KeypadMock Keypad;
