/* Orrery VR -- visualizer.
 * Copyright (c) 2026 Rene Jensen. MIT licence; see /LICENSE.
 *
 * raygui is a single stb-style header: the implementation appears only where
 * RAYGUI_IMPLEMENTATION is defined, and must appear in exactly one translation
 * unit. It lives alone in this file, compiled as C, so that the project's warning
 * set never has to be relaxed for our own code just to accommodate somebody
 * else's. raygui.h carries extern "C" guards, so the C++ side links against it
 * cleanly.
 */

#define RAYGUI_IMPLEMENTATION
#include "raygui.h"
