#pragma once
#include "draw3d.hpp"

// Support units (tanks, infantry squads, helicopters, jets) and the air-strike bomber, in their faction's colours.
void drawUnit(const Unit& u, float time);
void drawBomber(const Aircraft& a);
